// SSTour.cpp
// SSCore
//
// Created by Tim DeBenedictis on 12/10/26.
// Copyright © 2026 Southern Stars. All rights reserved.

#include <algorithm>
#include <cmath>

#include "SSTour.hpp"
#include "SSEvent.hpp"

// Computes an object's geometric altitude at a specific time, as seen from the location in coords.
// Leaves coords and the object's ephemeris computed for that time.
// Returns altitude in radians, or -INFINITY when the object has no direction, e.g. outside its ephemeris time range.

static double objectAltitude ( SSCoordinates &coords, SSObjectPtr pObject, SSTime time )
{
    // Compute the object's ephemeris at the required time in the J2000 Equatorial frame.

    coords.setTime ( time );
    pObject->computeEphemeris ( coords );
    SSVector radec = pObject->getDirection();
    if ( radec.isinf() )
        return -INFINITY;

    // Transform J2000 RA/Dec into Az/Alt in the local horizon frame.

    SSSpherical azalt ( coords.transform ( kFundamental, kHorizon, radec ) );
    return azalt.lat;
}

// Finds when an object is at or above minAltitude (radians) around one of its transits (transit),
// clipped to the window from dusk to dawn, as seen from the location in coords.
// Stores the result in interval and returns true if any part of it lies within the window.
// Leaves coords and the object's ephemeris modified.

static bool visibleInterval ( SSCoordinates &coords, SSObjectPtr pObject, SSTime transit, SSTime dusk, SSTime dawn, SSAngle minAltitude, SSTour::Interval &interval )
{
    // The rise and set closest to a transit are the ones just before and after it.
    // An object that never sets below minAltitude is visible all night; one that never rises is not.

    SSTime rise = SSEvent::riseTransitSetSearch ( transit, coords, pObject, SSEvent::kRise, minAltitude );
    if ( rise.jd == -INFINITY )
        return false;

    SSTime set = SSEvent::riseTransitSetSearch ( transit, coords, pObject, SSEvent::kSet, minAltitude );
    if ( rise.jd == INFINITY || set.jd == INFINITY )
    {
        interval = { dusk, dawn };
        return true;
    }

    interval = { rise.jd > dusk.jd ? rise : dusk, set.jd < dawn.jd ? set : dawn };
    return interval.start.jd < interval.end.jd;
}

// Removes a busy interval (busy) from a list of allowed observation start times (starts) for an
// observation lasting durationDays. Starts strictly between busy.start - durationDays and busy.end
// would overlap the busy interval; each allowed range may be split in two or removed.

static void removeBusy ( vector<SSTour::Interval> &starts, const SSTour::Interval &busy, double durationDays )
{
    vector<SSTour::Interval> result;
    for ( const SSTour::Interval &range : starts )
    {
        double before = std::min ( range.end.jd, busy.start.jd - durationDays );
        if ( range.start.jd <= before )
            result.push_back ( { range.start, SSTime ( before, range.end.zone ) } );

        double after = std::max ( range.start.jd, busy.end.jd );
        if ( after <= range.end.jd )
            result.push_back ( { SSTime ( after, range.start.zone ), range.end } );
    }
    starts = result;
}

// Picks the start time closest to target (Julian date) within an allowed range [lo, hi],
// rounded to a whole minute when that keeps it inside the range. Returns a Julian date.

static double pickStart ( double lo, double hi, double target )
{
    double jd = std::min ( std::max ( target, lo ), hi );
    double rounded = round ( jd * SSTime::kMinutesPerDay ) / SSTime::kMinutesPerDay;
    if ( rounded < lo )
        rounded = ceil ( lo * SSTime::kMinutesPerDay ) / SSTime::kMinutesPerDay;
    if ( rounded > hi )
        rounded = floor ( hi * SSTime::kMinutesPerDay ) / SSTime::kMinutesPerDay;
    return rounded >= lo && rounded <= hi ? rounded : jd;
}

// Default constructor makes an empty tour for the current system time, at the default
// SSCoordinates location. Useful only as a placeholder to be replaced by a real tour.

SSTour::SSTour ( void ) : SSTour ( SSCoordinates() )
{
}

// Constructs an empty tour for the observing night containing the time in coords, at the location
// in coords. The tour keeps its own copy of coords. The tour starts after the most recent local noon,
// so after midnight the tour stays in progress; it changes over at noon, not at dawn.
// Set a window with setDuskToDawnWindow() before adding items.

SSTour::SSTour ( const SSCoordinates &coords ) : _coords ( coords )
{
    _noon = _coords.getTime().getLocalNoon();
    _dusk = _dawn = SSTime ( INFINITY, _noon.zone );
}

// Computes the observing window: from dusk, when the Sun (pSun) sets below (sunAltitude) in radians,
// until dawn, when the Sun next rises above it. Returns true if the window exists; otherwise dusk and dawn
// are both INFINITY and returns false. That happens in polar day, when the Sun never gets below sunAltitude.
// In polar night, when the Sun never rises above sunAltitude, the window is from local noon to the next local noon.
// The Sun's ephemeris is changed by this function; you'll need to restore it afterward.

bool SSTour::setDuskToDawnWindow ( SSPlanetPtr pSun, SSAngle sunAltitude )
{
    _dusk = _dawn = SSTime ( INFINITY, _noon.zone );
    if ( pSun == nullptr )
        return false;

    // Dusk is the first sunset after local noon. The search finds the sunset nearest its start,
    // so start it at the following midnight; this includes dusk after midnight in summer at high latitudes.
    // Dawn is the first sunrise after dusk. In polar night the Sun never rises above sunAltitude (-INFINITY),
    // so the window runs from local noon to the next local noon instead.

    SSTime dusk = SSEvent::riseTransitSetSearch ( _noon + 0.5, _coords, pSun, SSEvent::kSet, sunAltitude );
    if ( dusk.jd == -INFINITY )
        dusk = _noon;

    SSTime dawn = dusk;
    if ( std::isfinite ( dusk.jd ) )
    {
        dawn = SSEvent::riseTransitSetSearch ( dusk + 0.5, _coords, pSun, SSEvent::kRise, sunAltitude );
        if ( dawn.jd == -INFINITY )
            dawn = _noon + 1.0;
    }

    // Return false if we can't compute dawn/dusk; otherwise store the dawn/dusk times we computed.

    if ( std::isinf ( dusk.jd ) || std::isinf ( dawn.jd ) || dawn.jd <= dusk.jd )
        return false;

    _dusk = dusk;
    _dawn = dawn;
    return true;
}

// Adds an object (pObject) to the tour if it stays at or above (minAltitude) in radians for at least
// (durationMinutes) within the current dusk-to-dawn window set by the last call to setDuskToDawnWindow().
// A pointer (userData) is stored in the item for the caller's use. Objects already in the tour are skipped.
// Returns true if the object was added; always false when there is no current window.
// The object's ephemeris is changed by this function; you'll need to restore it afterwards.

bool SSTour::addItem ( SSObjectPtr pObject, SSAngle minAltitude, double durationMinutes, void *userData )
{
    if ( pObject == nullptr || std::isinf ( _dusk.jd ) || std::isinf ( _dawn.jd ) )
        return false;

    for ( const Item &item : _items )
        if ( item.object == pObject )
            return false;

    // Now try to find the best observing time, when the object's altitude is highest.
    // First check its altitude at dawn and dusk, the observing window endpoints.

    SSTime bestTime = _dusk;
    double bestAltitude = objectAltitude ( _coords, pObject, _dusk );
    double dawnAltitude = objectAltitude ( _coords, pObject, _dawn );
    if ( dawnAltitude > bestAltitude )
    {
        bestAltitude = dawnAltitude;
        bestTime = _dawn;
    }

    // Now check the object's altitude at its transit time(s).
    // Each transit on the two local days touching the window can contribute one visible interval,
    // e.g. an object setting after dusk and rising again before dawn. A circumpolar object yields
    // the whole window from both transits, so it is kept just once. The object qualifies only if
    // some interval is long enough for the whole observation.

    vector<Interval> visible;
    bool longEnough = false;
    const double durationDays = durationMinutes / SSTime::kMinutesPerDay;
    SSTime nearestTransit = _noon;
    double nearestDistance = INFINITY;
    for ( int day = 0; day <= 1; day++ )
    {
        SSTime transit = SSEvent::riseTransitSetSearchDay ( _noon + double ( day ), _coords, pObject, SSEvent::kTransit, 0.0 );
        if ( ! std::isfinite ( transit.jd ) )
            continue;

        Interval interval;
        if ( visibleInterval ( _coords, pObject, transit, _dusk, _dawn, minAltitude, interval )
        && ( visible.empty() || visible.back().start.jd != interval.start.jd ) )
        {
            visible.push_back ( interval );
            if ( interval.end.jd - interval.start.jd >= durationDays )
                longEnough = true;
        }

        // The closest transit remains useful metadata when the best view is at a boundary.

        double distance = transit.jd < _dusk.jd ? _dusk.jd - transit.jd :
                          transit.jd > _dawn.jd ? transit.jd - _dawn.jd : 0.0;
        if ( distance < nearestDistance )
        {
            nearestDistance = distance;
            nearestTransit = transit;
        }
        if ( transit.jd >= _dusk.jd && transit.jd <= _dawn.jd )
        {
            double altitude = objectAltitude ( _coords, pObject, transit );
            if ( altitude > bestAltitude )
            {
                bestAltitude = altitude;
                bestTime = transit;
            }
        }
    }

    if ( ! longEnough )
        return false;

    _items.push_back ( { pObject, userData, bestTime, nearestTransit, durationMinutes, visible, SSTime ( INFINITY, _noon.zone ) } );
    return true;
}

// Schedules observation start times for each item in the tour, so that no two observations overlap
// and each object stays visible for its whole observing duration. Then sorts the items in scheduled order.
// Items with the least spare visible time are placed first, each at the free time closest
// to its preferred time. You can call schedule() again after adding items or changing their
// durations; all items will then be rescheduled. Any items that could not be scheduled get an
// INFINITY observing time and are sorted last.

void SSTour::schedule ( void )
{
    for ( Item &item : _items )
        item.observingTime = SSTime ( INFINITY, _noon.zone );

    // This lambda returns an item's spare visible time, in days: the total time in its visible
    // intervals long enough for its observation, minus its duration. Negative if none is long enough.

    auto slack = [] ( const Item &item ) {
        const double durationDays = item.durationMinutes / SSTime::kMinutesPerDay;
        double total = 0.0;
        for ( const Interval &interval : item.visible )
            if ( interval.end.jd - interval.start.jd >= durationDays )
                total += interval.end.jd - interval.start.jd;
        return total - durationDays;
    };

    // Place the least flexible objects first, then those preferred earlier.
    // The comparator receives two items and returns true when a has higher priority.
    // Stable ordering keeps the order items were added when both priorities are equal.

    std::stable_sort ( _items.begin(), _items.end(), [&slack] ( const Item &a, const Item &b ) {
        double slackA = slack ( a ), slackB = slack ( b );
        if ( slackA != slackB )
            return slackA < slackB;
        return a.preferredTime.jd < b.preferredTime.jd;
    } );

    // For each item, allowed start times are its visible intervals shortened by its duration,
    // skipping intervals too short for its observation, minus any start that would overlap
    // an observation already scheduled.

    vector<Interval> busy;
    for ( Item &item : _items )
    {
        const double durationDays = item.durationMinutes / SSTime::kMinutesPerDay;
        vector<Interval> starts;
        for ( const Interval &interval : item.visible )
            if ( interval.end.jd - interval.start.jd >= durationDays )
                starts.push_back ( { interval.start, SSTime ( interval.end.jd - durationDays, interval.end.zone ) } );
        for ( const Interval &interval : busy )
            removeBusy ( starts, interval, durationDays );

        // Choose the allowed start closest to the preferred time.

        double bestJD = INFINITY, bestDistance = INFINITY;
        for ( const Interval &range : starts )
        {
            double jd = pickStart ( range.start.jd, range.end.jd, item.preferredTime.jd );
            double distance = fabs ( jd - item.preferredTime.jd );
            if ( distance < bestDistance )
            {
                bestDistance = distance;
                bestJD = jd;
            }
        }
        if ( ! std::isfinite ( bestJD ) )
            continue;

        item.observingTime = SSTime ( bestJD, _noon.zone );
        busy.push_back ( { item.observingTime, SSTime ( bestJD + durationDays, _noon.zone ) } );
    }

    // This comparator returns true when a is observed before b; unscheduled items compare as infinite.

    std::stable_sort ( _items.begin(), _items.end(), [] ( const Item &a, const Item &b ) {
        return a.observingTime.jd < b.observingTime.jd;
    } );
}

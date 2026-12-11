// SSTour.hpp
// SSCore
//
// Created by Tim DeBenedictis on 12/10/26.
// Copyright © 2026 Southern Stars. All rights reserved.
//
// This class builds an observing tour: a schedule of times to observe a set of objects
// during one night, from one location on the Earth's surface.

#ifndef SSTour_hpp
#define SSTour_hpp

#include "SSCoordinates.hpp"
#include "SSPlanet.hpp"

// Build a tour by constructing it with a copy of the observer's coordinates.
// Then call setDuskToDawnWindow(), followed by addItem() for each object you want to add.
// Finally call schedule() to schedule and sort all items.  You can add more items and schedule()
// them again. You can addItem()s in groups, each preceded by its own dusk-to-dawn window.
// Ephemeris computation gotcha: the Sun and every object added are left with their ephemerides
// computed for other times during the night. Callers must recompute them afterward if they need
// them for the current time. Items hold raw object pointers, which must outlive the tour.

class SSTour
{
public:

    // Describes an interval of time when an object is visible.

    struct Interval
    {
        SSTime start;                   // Start of the visibility interval.
        SSTime end;                     // End of the interval; never before start.
    };

    // Describes one object in a tour: how long to observe it, when it's visible, and when it should be observed.
    // Items are added by addItem() and assigned observing times by schedule(). A caller may change an item's
    // durationMinutes after adding it, then call schedule() again.

    struct Item
    {
        SSObjectPtr object;             // The object to observe; never null.
        void *userData;                 // Caller's data for this item, e.g. its display name or source list entry; may be null.
        SSTime preferredTime;           // Best observing time: when the object is highest during its window.
        SSTime transitTime;             // The object's transit nearest its window.
        double durationMinutes;         // How long to observe the object, in minutes; must be positive.
        vector<Interval> visible;       // Times when the object is at or above its minimum altitude within its window.
        SSTime observingTime;           // Scheduled start of observation; INFINITY until scheduled, or if it could not be scheduled.
    };

protected:

    SSCoordinates _coords;              // Observer's location and coordinate settings; its time changes during computations.
    SSTime _noon;                       // Local noon before the observing window; the tour covers the following 24 hours.
    SSTime _dusk;                       // Start of the current window: next dusk after noon; INFINITY if none.
    SSTime _dawn;                       // End of the current window: next dawn after dusk; INFINITY if none.
    vector<Item> _items;                // Objects added to the tour; sorted by observing time after scheduling.

public:

    SSTour ( void );
    SSTour ( const SSCoordinates &coords );

    SSTime getNoon ( void ) { return _noon; }
    SSTime getDusk ( void ) { return _dusk; }
    SSTime getDawn ( void ) { return _dawn; }
    SSSpherical getLocation ( void ) { return _coords.getLocation(); }

    bool setDuskToDawnWindow ( SSPlanetPtr pSun, SSAngle sunAltitude );
    bool addItem ( SSObjectPtr pObject, SSAngle minAltitude, double durationMinutes, void *userData = nullptr );
    void schedule ( void );

    int numItems ( void ) { return (int) _items.size(); }
    Item &getItem ( int i ) { return _items[i]; }
    vector<Item> &getItems ( void ) { return _items; }
};

#endif /* SSTour_hpp */

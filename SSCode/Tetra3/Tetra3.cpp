//  Tetra3.cpp
//  Tetra
//
//  Created by Tim DeBenedictis on 5/30/23.

#include <math.h>
#include <string.h>
#include <algorithm>
#include <chrono>
#include <numeric>
#include <thread>
#include <mutex>
#include <sys/stat.h>

#include "Tetra3.hpp"
#include "SSUtilities.hpp"
#include "svdcmp.h"

// Calculates the binomial cumulative distribution function (CDF) using the formula:
// CDF(k; n, p) = sum(coef * p^i * q^(n-i)) for i = 0 to k
// where k is the number of successes, n is the number of trials, p is the probability of success,
// and q = 1 - p is the probability of failure.
// This implementation assumes k, n, and p are non-negative values.
// Confirmed working successfully 2023-06-05 TCD

double binomialCDF (int k, int n, double p)
{
    if (k < 0) {
        return 0.0;
    }
    if (k >= n) {
        return 1.0;
    }
    double q = 1.0 - p;
    double sum = 0.0;
    for (int i = 0; i <= k; ++i) {
        double coef = std::exp(std::lgamma(n + 1) - std::lgamma(i + 1) - std::lgamma(n - i + 1));
        double term = coef * std::pow(p, i) * std::pow(q, n - i);
        sum += term;
    }
    return sum;
}

void print ( const SSVector vec )
{
    printf ( "%11.8f %11.8f %11.8f\n", vec.x, vec.y, vec.z );
}

void print ( const std::vector<double> vec )
{
    for ( const double &d : vec )
        printf ( "%11.8f ", d );
    printf ( "\n" );
}

void print ( const T3HashCode &code )
{
    for ( const int &i : code )
        printf ( "%3d ", i );
    printf ( "\n" );
}

void print ( const std::vector<SSVector> &vectors )
{
    for ( const SSVector &vec : vectors )
        print ( vec );
    printf ( "\n" );
}

SSVector mean ( const std::vector<SSVector> &vectors )
{
    SSVector sum;
    
    for ( const SSVector &vec : vectors )
        sum = sum.add ( vec );
    
    return sum / (double) vectors.size();
}


void indexDistanceFromCenter ( const std::vector<SSVector> &vectors, std::vector<size_t> &indices )
{
    // find the centroid, or average position, of the star vectors
    SSVector centroid = mean ( vectors );

    std::vector<double> radii;
    for ( SSVector vector : vectors )
        radii.push_back ( vector.distance ( centroid ) );

    // use the radii to uniquely order the pattern's star vectors so they can be
    // matched with the catalog vectors

    indices = std::vector<size_t> ( vectors.size() );
    std::iota ( indices.begin(), indices.end(), 0 );
    std::sort ( indices.begin(), indices.end(),
              [&radii](size_t i, size_t j) { return radii[i] < radii[j]; } );
}

void sortByDistanceFromCenter ( const std::vector<SSVector> &vectors, std::vector<SSVector> &sorted_vectors )
{
    std::vector<size_t> indices;
    indexDistanceFromCenter ( vectors, indices );
    
    sorted_vectors = std::vector<SSVector> ( vectors.size() );
    for (size_t i = 0; i < vectors.size(); ++i)
        sorted_vectors[i] = vectors[indices[i]];
}

// Sort star indices in order of increasing distance from centroid of pattern.

void sortByDistanceFromCenter ( T3Pattern &p, const T3PatternVectors &pv )
{
    std::vector<size_t> indices;
    indexDistanceFromCenter ( pv.vectors, indices );
    std::vector<uint32_t> stars = std::vector<uint32_t> ( &p.stars[0], &p.stars[4] );
    for ( size_t i = 0; i < stars.size(); ++i )
        p.stars[i] = stars[indices[i]];
}

std::vector<T3HashCode> generate_hash_codes ( const std::vector<std::vector<int>> &hash_space )
{
    std::vector<T3HashCode> hash_codes;

    for ( int i0 = 0; i0 < hash_space[0].size() - 1; i0++ )
        for ( int i1 = 0; i1 < hash_space[1].size() - 1; i1++ )
            for ( int i2 = 0; i2 < hash_space[2].size() - 1; i2++ )
                for ( int i3 = 0; i3 < hash_space[3].size() - 1; i3++ )
                    for ( int i4 = 0; i4 < hash_space[4].size() - 1; i4++ )
                    {
                        T3HashCode code;
                        code.push_back ( hash_space[0][i0] );
                        code.push_back ( hash_space[1][i1] );
                        code.push_back ( hash_space[2][i2] );
                        code.push_back ( hash_space[3][i3] );
                        code.push_back ( hash_space[4][i4] );
                        hash_codes.push_back ( code );
                    }
    
    return hash_codes;
}

// Projects source (x,y) as 3D unit vector (X,Y,Z) on unit sphere
// tangent to image plane at X axis; right on image (+x) is -Y;
// down on image (+y) is -Z. Image angular width (fov) in radians;
// image dimensions (width,height) in pixels.

SSVector T3Source::project ( float fov, float width, float height ) const
{
    float scale_factor = tan ( fov / 2.0 ) / ( width / 2.0 );
    float img_center[2] = { width / 2.0f, height / 2.0f };
    SSVector v = { 1.0, 1.0, 1.0 };
    v.y = (img_center[0] - x) * scale_factor;
    v.z = (img_center[1] - y) * scale_factor;
    return v.normalize();
}

// Performs the inverse transformation. Projects 3D unit vector (X,Y,Z) on unit sphere
// tangent to image plane at X axis to (x,y) in 2D image plane. Image angular width (fov)
// in radians; image dimensions (width,height) in pixels.

T3Source T3Source::deproject ( const SSVector &v, float fov, float width, float height )
{
    float scale_factor = tan ( fov / 2.0 ) / ( width / 2.0 );
    float img_center[2] = { width / 2.0f, height / 2.0f };
    float x = img_center[0] - ( v.y / v.x ) / scale_factor;
    float y = img_center[1] - ( v.z / v.x ) / scale_factor;
    return T3Source ( x, y );
}

// Return the semi-major and semi-minor axes of a source, in pixels, calculated from its variances.
// These are the axes of a uniformly bright ellipse with the same variances as the source, and are twice the
// standard deviation of its brightness along each axis. Both are zero if the variances are unknown.

float T3Source::majorAxis ( void ) const
{
    double root = hypot ( (double) xx - yy, 2.0 * xy );
    return sqrt ( 2.0 * ( (double) xx + yy + root ) );
}

float T3Source::minorAxis ( void ) const
{
    double root = hypot ( (double) xx - yy, 2.0 * xy );
    return sqrt ( 2.0 * std::max ( 0.0, (double) xx + yy - root ) );
}

// Returns the ratio of a source's major axis to its minor axis. This is 1 for a circular source, and larger for longer ones.
// A straight line has no minor axis, so its ratio is limited to a very large value instead of infinity.
// Returns zero for a single pixel, which has no axes, or if the variances are unknown.

float T3Source::axisRatio ( void ) const
{
    return majorAxis() / std::max ( minorAxis(), 1.0e-9f );
}

// Returns the direction of a source's major axis, in radians from -pi/2 to +pi/2, from the image's +x axis toward its +y axis.
// Since +y is down, positive angles are clockwise as seen on screen. Opposite directions along the axis are equivalent.
// This is meaningless for sources which are nearly circular; check axisRatio() first.

float T3Source::orientation ( void ) const
{
    return 0.5 * atan2 ( 2.0 * xy, (double) xx - yy );
}

bool T3Results::imageXYtoRADec ( float x, float y, float width, float height, double &ra, double &dec )
{
    if ( fov == 0.0 )
        return false;
    
    SSVector v = T3Source ( x, y ).project ( degtorad ( fov ), width, height );
    SSSpherical sph ( rmat * v );
    ra = sph.lon;
    dec = sph.lat;
    return true;
}

bool T3Results::raDectoImageXY ( double ra, double dec, float width, float height, float &x, float &y )
{
    if ( fov == 0.0 )
        return false;
    
    SSVector v ( SSSpherical ( ra, dec ) );
    v = rmat.transpose() * v;
    if ( v.x <= 0.0 )
        return false;

    T3Source s = T3Source::deproject ( v, degtorad ( fov ), width, height );
    x = s.x; y = s.y;
    return true;
}

void T3Results::setRotationMatrix ( double ra, double dec, double roll )
{
    this->ra = radtodeg ( ra );
    this->dec = radtodeg ( dec );
    this->roll = radtodeg ( roll );
    this->rmat = SSMatrix::rotations ( 3, 0, fabs ( roll ), 1, dec, 2, ra );
    if ( roll < 0.0 )
        this->rmat.negateMiddleRow();
}

// Returns the smallest prime number greater than or equal to (n).

static size_t nextPrime ( size_t n )
{
    for ( n = std::max ( n, (size_t) 2 );; n++ )
    {
        bool prime = true;
        for ( size_t i = 2; i * i <= n && prime; i++ )
            prime = n % i != 0;
        if ( prime )
            return n;
    }
}

// Allocates an empty pattern index with room for the specified number of patterns (max_patterns).
// The index size is a prime number at least twice the number of patterns. Quadratic probing reaches
// more than half the slots in an index of prime size, so it always finds an empty slot.
// With other sizes, probing can loop forever if every slot it can reach is full.

void T3Database::newPatterns ( size_t max_patterns )
{
    patindex = std::vector<uint32_t> ( nextPrime ( max_patterns * _PATTERN_MULT ) );
}

void T3Database::addPattern ( const T3Pattern &pat )
{
    // retrieve the vectors of the stars in the pattern
    T3Pattern p = pat;
    T3PatternVectors pv = getStarPatternVectors ( p );
    pv.computeEdgeRatios();
    p.largest_edge = pv.largestEdge();
    sortByDistanceFromCenter ( p, pv );
    
    // convert edge ratio float to hash code by binning
    
    std::vector<int> hash_code;
    for (size_t i = 0; i < pv.edge_ratios.size(); ++i) {
        int bin = pv.edge_ratios[i] * pattern_bins;
        hash_code.push_back ( bin );
    }
    
    uint32_t hash_index = keyToIndex( hash_code, pattern_bins );
    insertAtIndex ( p, hash_index );
}

// Returns the pattern at the specified slot (i) in the pattern index, or an empty pattern if the slot is empty.

T3Pattern T3Database::getPattern ( size_t i )
{
    i = patindex[i];
    return i == 0 ? T3Pattern() : patterns[i - 1];
}

// Inserts to pattern table with quadratic probing.

void T3Database::insertAtIndex ( const T3Pattern &p, uint32_t index )
{
    size_t max_ind = patindex.size();
    for (unsigned int c = 0;; ++c) {
        unsigned int i = (index + c*c) % max_ind;
        T3Pattern pattern = getPattern ( i );
        if ( pattern.empty() ) { // if the current slot is empty, add the pattern
            patterns.push_back ( p );
            patindex[i] = patterns.size();
            return;
        }
    }
}

// Gets from pattern table with quadratic probing, returns list of all matches.

std::vector<T3Pattern> T3Database::getAtIndex ( uint32_t index )
{
    size_t max_ind = patindex.size();
    std::vector<T3Pattern> found;
    for (unsigned int c = 0;; ++c) {
        unsigned int i = (index + c*c) % max_ind;
        T3Pattern pattern = getPattern ( i );
        if ( pattern.empty() ) {
            return found;
        }
        else {
            found.push_back ( pattern );
        }
    }
}

T3PatternVectors T3Database::getStarPatternVectors ( const T3Pattern &p )
{
    T3PatternVectors pv;
    for ( int i = 0; i < 4; i++ )
    {
        uint32_t index = p.stars[i];
        pv.vectors[i] = getStar ( index ).toVector();
    }
    return pv;
}

size_t T3Database::getStarPatternVectors ( const std::vector<T3Pattern> &patterns, std::vector<T3PatternVectors> &star_vectors )
{
     star_vectors = std::vector<T3PatternVectors> ( patterns.size() );
    
    for ( const T3Pattern &p : patterns )
        star_vectors.push_back ( getStarPatternVectors ( p ) );
    
    return star_vectors.size();
}

// Combines another Tetra database into this database.
void T3Database::combineDatabase ( const T3Database &other )
{
    // Update field of view limits
    if ( other.max_fov > max_fov )
        max_fov = other.max_fov;
    if ( other.min_fov < min_fov )
        min_fov = other.min_fov;
    
    // Update RA range
    if ( other.range_ra[0] < range_ra[0] )
        range_ra[0] = other.range_ra[0];
    if ( other.range_ra[1] > range_ra[1] )
        range_ra[1] = other.range_ra[1];
    
    // Update Dec range
    if ( other.range_dec[0] < range_dec[0] )
        range_dec[0] = other.range_dec[0];
    if ( other.range_dec[1] > range_dec[1] )
        range_dec[1] = other.range_dec[1];
    
    // If star positions in the databases have different epochs, there is no single epoch for the combination.
    if ( stars.empty() )
        epoch = other.epoch;
    else if ( epoch != other.epoch )
        epoch = 0.0;
    
    // Add stars from other database
    int ssize = stars.size();
    for ( int i = 0; i < other.stars.size(); i++ )
        addStar ( other.stars[i] );
    
    // Save copy of patterns in this database. Enlarge pattern index to hold patterns from this and other database.
    vector<T3Pattern> oldPatterns = patterns;
    newPatterns ( patterns.size() + other.patterns.size() );
    
    // Clear this database's pattern vector, then restore saved patterns from this database to new index locations.
    patterns.clear();
    for ( int i = 0; i < oldPatterns.size(); i++ )
        addPattern ( oldPatterns[i] );
    
    // Add patterns from other database, with star indices updated
    for ( int i = 0; i < other.patterns.size(); i++ )
    {
        T3Pattern pat = other.patterns[i];
        for ( int s = 0; s < 4; s++ )
            pat.stars[s] += ssize;
        addPattern ( pat );
    }
    
    // Adding stars cleared the star index, so make it again.
    makeStarCubeIndex();
}

// Creates an empty grid of cubes with the given width (cube_size), in units of the sphere's radius.
// Searches are fastest when cubes are about as wide as the search. Cube numbers must fit in 21 bits,
// so cubes can't be smaller than 0.00001.

T3StarCubeGrid::T3StarCubeGrid ( double cube_size )
{
    _cube_size = std::max ( cube_size, 1.0e-5 );
}

// Returns the cube number along one axis which contains the coordinate (x).
// Limits (x) to the range -1 to +1, because cubes outside the sphere are always empty.

int64_t T3StarCubeGrid::cubeNumber ( double x ) const
{
    return floor ( ( clamp ( x, -1.0, 1.0 ) + 1.0 ) / _cube_size );
}

// Combines cube numbers along the three axes (i,j,k) into a single cube ID.

uint64_t T3StarCubeGrid::cubeID ( int64_t i, int64_t j, int64_t k )
{
    return ( (uint64_t) i << 42 ) | ( (uint64_t) j << 21 ) | (uint64_t) k;
}

// Returns the box of cubes which encloses everything within the straight-line distance (chord) of (center).

T3StarCubeGrid::Box T3StarCubeGrid::getBox ( const SSVector &center, double chord ) const
{
    return { { cubeNumber ( center.x - chord ), cubeNumber ( center.y - chord ), cubeNumber ( center.z - chord ) },
             { cubeNumber ( center.x + chord ), cubeNumber ( center.y + chord ), cubeNumber ( center.z + chord ) } };
}

// Returns true if the grid contains no stars, or false if it contains any.

bool T3StarCubeGrid::empty ( void ) const
{
    return _first.empty();
}

// Returns the number of cubes which contain stars.

size_t T3StarCubeGrid::numCubes ( void ) const
{
    return _first.size();
}

// Returns the number of cubes which must be examined to find all stars
// within the straight-line distance (chord) of the unit vector (center).

double T3StarCubeGrid::numSearchCubes ( const SSVector &center, double chord ) const
{
    Box box = getBox ( center, chord );
    double n = 1.0;
    for ( int i = 0; i < 3; i++ )
        n *= box.max[i] - box.min[i] + 1;
    return n;
}

// Adds the star at (index) in the vector of all stars (stars). Each star must be added only once.

void T3StarCubeGrid::add ( const std::vector<T3Star> &stars, uint32_t index )
{
    if ( index >= _next.size() )
        _next.resize ( stars.size(), kNone );

    const float *xyz = stars[index].xyz;
    auto result = _first.insert ( { cubeID ( cubeNumber ( xyz[0] ), cubeNumber ( xyz[1] ), cubeNumber ( xyz[2] ) ), index } );
    if ( ! result.second )
    {
        _next[index] = result.first->second;
        result.first->second = index;
    }
}

// Finds stars in the grid closer to the unit vector (center) than the straight-line distance (chord).
// The vector of all stars (stars) must be the one used to build the grid.
// Appends star indices to (found) in no particular order. If (found) is null, stops at the first star.
// Returns true if there are any such stars, or false if none.

bool T3StarCubeGrid::search ( const std::vector<T3Star> &stars, const SSVector &center, double chord, std::vector<uint32_t> *found ) const
{
    bool any = false;
    Box box = getBox ( center, chord );
    for ( int64_t i = box.min[0]; i <= box.max[0]; i++ )
        for ( int64_t j = box.min[1]; j <= box.max[1]; j++ )
            for ( int64_t k = box.min[2]; k <= box.max[2]; k++ )
            {
                auto cube = _first.find ( cubeID ( i, j, k ) );
                if ( cube == _first.end() )
                    continue;

                for ( uint32_t index = cube->second; index != kNone; index = _next[index] )
                {
                    const float *xyz = stars[index].xyz;
                    double dx = xyz[0] - center.x, dy = xyz[1] - center.y, dz = xyz[2] - center.z;
                    if ( dx * dx + dy * dy + dz * dz >= chord * chord )
                        continue;

                    any = true;
                    if ( found == nullptr )
                        return true;
                    found->push_back ( index );
                }
            }

    return any;
}

// Returns the straight-line distance between two points on the unit sphere
// which are separated by (angle) in radians, from zero to pi.

static double angleToChord ( double angle )
{
    return 2.0 * sin ( angle / 2.0 );
}

// Returns true if database generator options (opt) are valid, or false if not.

static bool validOptions ( const T3GenerateOptions &opt )
{
    bool valid = opt.max_fov > 0.0 && opt.max_fov < 180.0 && opt.min_fov >= 0.0 && opt.min_fov <= opt.max_fov;
    valid = valid && opt.multiscale_step > 1.0 && std::isfinite ( opt.multiscale_step );
    valid = valid && opt.pattern_stars_per_fov > 0 && opt.verification_stars_per_fov > 0;
    valid = valid && std::isfinite ( opt.star_max_magnitude ) && std::isfinite ( opt.epoch );
    valid = valid && opt.pattern_max_error >= 0.0001 && opt.pattern_max_error <= 0.25;
    valid = valid && opt.field_radius > 0.0 && opt.field_radius * opt.max_fov <= 180.0;
    valid = valid && opt.field_spacing >= 0.01 && std::isfinite ( opt.field_spacing ) && opt.patterns_per_field >= 0;
    valid = valid && opt.range_ra[0] >= 0.0 && opt.range_ra[0] <= 360.0 && opt.range_ra[1] >= 0.0 && opt.range_ra[1] <= 360.0;
    valid = valid && opt.range_dec[0] >= -90.0 && opt.range_dec[1] <= 90.0 && opt.range_dec[0] <= opt.range_dec[1];
    return valid;
}

// Selects catalog stars (stars) which meet the magnitude, right ascension, and declination limits in
// the generator options (opt). Returns their J2000 positions at the requested epoch and magnitudes, brightest first.
// Stars of equal magnitude stay in catalog order, so results are repeatable.

static std::vector<T3Star> selectCatalogStars ( const std::vector<SSStar> &stars, const T3GenerateOptions &opt )
{
    std::vector<T3Star> selected;
    for ( const SSStar &star : stars )
    {
        // Skip stars with invalid positions, and stars which are too faint or have no known magnitude.
        
        float mag = star.getVMagnitude();
        SSVector position = star.getFundamentalPosition();
        if ( ! std::isfinite ( mag ) || mag > opt.star_max_magnitude || position.isinf() || position.isnan() || position.magnitude() == 0.0 )
            continue;

        // Apply space motion if it is known and requested.
        
        SSVector velocity = star.getFundamentalVelocity();
        if ( opt.epoch != 2000.0 && ! velocity.isinf() && ! velocity.isnan() )
            position += velocity * ( opt.epoch - 2000.0 );
        position = position.normalize();

        // Skip stars outside the RA and Dec limits. The RA range crosses 0h if its minimum exceeds its maximum.

        double ra = radtodeg ( atan2pi ( position.y, position.x ) );
        double dec = radtodeg ( asin ( clamp ( position.z, -1.0, 1.0 ) ) );
        bool above = ra >= opt.range_ra[0], below = ra <= opt.range_ra[1];
        if ( opt.range_ra[0] <= opt.range_ra[1] ? ! ( above && below ) : ! ( above || below ) )
            continue;
        if ( dec < opt.range_dec[0] || dec > opt.range_dec[1] )
            continue;

        selected.push_back ( T3Star ( position, mag ) );
    }

    std::stable_sort ( selected.begin(), selected.end(), [] ( const T3Star &a, const T3Star &b ) { return a.mag < b.mag; } );
    return selected;
}

// Returns the field scales, in degrees, at which to make patterns for fields of view
// from (min_fov) to (max_fov) degrees. The ratio between neighboring scales is no larger
// than (step). If the ratio is narrower than sqrt(step), returns only (max_fov).

static std::vector<double> getFieldScales ( double min_fov, double max_fov, double step )
{
    // Each scale solves fields within a factor of about sqrt ( step ) of its own size,
    // so if the whole range is narrower than that, returns only (max_fov).
    // This is the same test ESA's original python code uses.

    double ratio = max_fov / min_fov;
    if ( ratio < sqrt ( step ) )
        return { max_fov };

    int n = ceil ( log ( ratio ) / log ( step ) ) + 1;
    std::vector<double> scales;
    for ( int i = 0; i < n; i++ )
        scales.push_back ( min_fov * pow ( ratio, (double) i / ( n - 1 ) ) );
    return scales;
}

// Creates a grid for finding stars near any position on the celestial sphere. Adds stars from the vector
// of all stars (stars) whose elements in (kept) are true. The grid works best for searches of the given
// radius (chord), a straight-line distance in units of the sphere's radius: cubes are twice that size,
// so a search looks in no more than 8.

static T3StarCubeGrid makeStarCubeGrid ( const std::vector<T3Star> &stars, const std::vector<bool> &kept, double chord )
{
    T3StarCubeGrid grid ( chord * 2.0 );
    for ( size_t i = 0; i < stars.size(); i++ )
        if ( kept[i] )
            grid.add ( stars, i );
    return grid;
}

// Thins out stars to an even density over the sky. Goes through all stars (stars) in order,
// brightest first, and keeps each star which is not closer than (separation) radians to any star already kept.
// On input, (kept) has one element per star, true for stars which must be kept.
// On output, elements for newly-kept stars are also true.

static void keepSeparatedStars ( const std::vector<T3Star> &stars, double separation, std::vector<bool> &kept )
{
    double chord = angleToChord ( separation );
    T3StarCubeGrid grid = makeStarCubeGrid ( stars, kept, chord );

    for ( size_t i = 0; i < stars.size(); i++ )
        if ( ! kept[i] && ! grid.search ( stars, stars[i].toVector(), chord, nullptr ) )
        {
            kept[i] = true;
            grid.add ( stars, i );
        }
}

// Sorts patterns by their star indices, and removes repeated patterns.
// Star indices in each pattern must already be in ascending order.

static void removeDuplicatePatterns ( std::vector<T3Pattern> &patterns )
{
    std::sort ( patterns.begin(), patterns.end(), [] ( const T3Pattern &a, const T3Pattern &b )
        { return std::lexicographical_compare ( a.stars, a.stars + 4, b.stars, b.stars + 4 ); } );
    patterns.erase ( std::unique ( patterns.begin(), patterns.end(), [] ( const T3Pattern &a, const T3Pattern &b )
        { return std::equal ( a.stars, a.stars + 4, b.stars ); } ), patterns.end() );
}

// Makes patterns from the stars in one circle on the sky, and appends them to (patterns).
// Indices of the stars in the circle (indices) must be in ascending order, which is also brightest first.
// Takes combinations in order of their faintest star, so the brightest four stars come first,
// and stops after (max_patterns) patterns, or makes all combinations if (max_patterns) is zero.

static void addFieldPatterns ( const std::vector<uint32_t> &indices, int max_patterns, std::vector<T3Pattern> &patterns )
{
    int count = 0;
    for ( size_t l = 3; l < indices.size(); l++ )
        for ( size_t k = 2; k < l; k++ )
            for ( size_t j = 1; j < k; j++ )
                for ( size_t i = 0; i < j; i++ )
                {
                    patterns.push_back ( T3Pattern ( indices[i], indices[j], indices[k], indices[l] ) );
                    if ( ++count == max_patterns )
                        return;
                }
}

// Makes patterns at one field scale (fov), in degrees, and appends them to (patterns).
// Uses only stars whose elements in (kept) are true. The vector of all stars (stars) must be sorted brightest first.
// Patterns are made in overlapping circles spread evenly over the whole sky, with size, spacing,
// and number of patterns given by the generator options (opt).

static void addScalePatterns ( const std::vector<T3Star> &stars, const std::vector<bool> &kept, double fov, const T3GenerateOptions &opt, std::vector<T3Pattern> &patterns )
{
    // Find circle radius, and number of circles from the area of the whole sky in square degrees.
    
    double chord = angleToChord ( degtorad ( fov * opt.field_radius ) );
    double spacing = fov * opt.field_spacing;
    double ncircles = ceil ( 41253.0 / ( spacing * spacing ) );

    T3StarCubeGrid grid = makeStarCubeGrid ( stars, kept, chord );

    // Neighboring circles often make the same patterns. Remove duplicates whenever the number
    // of patterns doubles, so that they don't use too much memory.

    size_t limit = std::max ( patterns.size() * 2, (size_t) 10000000 );
    std::vector<uint32_t> indices;
    for ( double i = 0; i < ncircles; i++ )
    {
        // Place circle centers on a Fibonacci lattice: evenly spaced in Z,
        // with longitude advancing by the golden angle, in radians.

        double z = 1.0 - 2.0 * ( i + 0.5 ) / ncircles;
        double r = sqrt ( 1.0 - z * z );
        double lon = fmod ( i * 2.399963229728653, M_PI * 2.0 );
        SSVector center ( r * cos ( lon ), r * sin ( lon ), z );

        indices.clear();
        grid.search ( stars, center, chord, &indices );
        std::sort ( indices.begin(), indices.end() );
        addFieldPatterns ( indices, opt.patterns_per_field, patterns );

        if ( patterns.size() >= limit )
        {
            removeDuplicatePatterns ( patterns );
            limit = std::max ( patterns.size() * 2, limit );
        }
    }
}

// Generates a pattern database from the catalog stars (catalog), using the generator options (options).
// Replaces any previous contents of this database. Star selection follows ESA's Python version of Tetra3,
// but patterns are made from only the brightest stars in overlapping circles on the sky,
// not from all combinations of neighboring stars, so the database is much smaller.
// Returns true if successful. Returns false if options are invalid or if no patterns can be made.

bool T3Database::generate ( const std::vector<SSStar> &catalog, const T3GenerateOptions &options )
{
    // Clear this database.
    
    *this = T3Database();
    if ( ! validOptions ( options ) )
        return false;

    // Get usable stars, brightest first. From here on, stars are identified by index in this vector.

    std::vector<T3Star> selected = selectCatalogStars ( catalog, options );
    double minfov = options.min_fov > 0.0 ? options.min_fov : options.max_fov;
    std::vector<double> scales = getFieldScales ( minfov, options.max_fov, options.multiscale_step );
    
    // At each field scale, choose evenly-spaced pattern stars, starting afresh, then make patterns with them.
    // If there is only one scale, space stars for the narrowest field. Remember stars kept at any scale.

    std::vector<bool> kept ( selected.size(), false );
    std::vector<T3Pattern> newpats;
    for ( double fov : scales )
    {
        std::vector<bool> kept_at_fov ( selected.size(), false );
        double separation = 0.6 * ( scales.size() == 1 ? minfov : fov ) / sqrt ( options.pattern_stars_per_fov );
        keepSeparatedStars ( selected, degtorad ( separation ), kept_at_fov );
        for ( size_t i = 0; i < kept.size(); i++ )
            if ( kept_at_fov[i] )
                kept[i] = true;
        
        addScalePatterns ( selected, kept_at_fov, fov, options, newpats );
    }

    // Remove patterns repeated in different circles or scales. Pattern indices are
    // 32-bit integers, and the pattern table has at least twice as many elements as patterns.

    removeDuplicatePatterns ( newpats );
    if ( newpats.size() < 1 || newpats.size() > 0x7FFFFFFF )
        return false;
    
    // Add more closely spaced stars for verifying solutions.

    double separation = 0.6 * minfov / sqrt ( options.verification_stars_per_fov );
    keepSeparatedStars ( selected, degtorad ( separation ), kept );

    // Store metadata. This must be done before adding patterns, which depend on the number of bins.
    
    pattern_size = 4;
    pattern_bins = round ( 1.0 / 4.0 / options.pattern_max_error );
    pattern_max_error = options.pattern_max_error;
    max_fov = options.max_fov;
    min_fov = minfov;
    pattern_stars_per_fov = options.pattern_stars_per_fov;
    verification_stars_per_fov = options.verification_stars_per_fov;
    star_max_magnitude = options.star_max_magnitude;
    epoch = options.epoch;
    std::copy ( options.range_ra, options.range_ra + 2, range_ra );
    std::copy ( options.range_dec, options.range_dec + 2, range_dec );

    // Store only the stars we kept, and save their new indices.
    
    std::vector<uint32_t> newindex ( selected.size(), 0 );
    for ( size_t i = 0; i < selected.size(); i++ )
        if ( kept[i] )
        {
            newindex[i] = stars.size();
            addStar ( selected[i] );
        }

    // Store patterns with new star indices.
    
    newPatterns ( newpats.size() );
    for ( T3Pattern &p : newpats )
    {
        for ( int i = 0; i < 4; i++ )
            p.stars[i] = newindex[ p.stars[i] ];
        addPattern ( p );
    }

    // Index stars by position, for fast searches when solving.

    makeStarCubeIndex();
    loaded = true;
    return true;
}

// Native Tetra3 database files start with a 4-byte tag, then a 4-byte format version number: 0x00MMmmff,
// where MM = major, mm = minor, ff = fix. All numbers in the file are little-endian (Intel/ARM byte order).
// Increase the major version when older code can't read the new format; we only read files with the same major version.
// Increase the minor version for changes which older code can safely ignore, like new data at the end of the file.

static const char *tetra3_db_tag = "T3DB";              // exactly 4 characters!
static const uint32_t tetra3_db_version = 0x00020000;   // version 2.0.0

// Reads optimized version of Tetra3 database from binary data file at path (filename).
// Returns true if successful or false on failure.

bool T3Database::loadOptimized ( const std::string &filename )
{
    // Open file; return error code on failure.
    
    uint32_t version = 0, nstars = 0, npatindex = 0, npatterns = 0;
    bool success = false;
    FILE *fp = fopen ( filename.c_str(), "rb" );
    if ( fp == NULL )
        return false;
    
    // Read and validate file tag and major version number
    
    char tag[4] = { 0 };
    if ( fread ( tag, sizeof ( tag ), 1, fp ) != 1 || memcmp ( tag, tetra3_db_tag, sizeof ( tag ) ) != 0 )
        goto end;
    
    if ( fread ( &version, sizeof ( version ), 1, fp ) != 1 || version >> 16 != tetra3_db_version >> 16 )
        goto end;
    
    // Read metadata
    
    if ( fread ( &nstars, sizeof ( nstars ), 1, fp ) != 1 || nstars < 1 )
        goto end;

    if ( fread ( &npatindex, sizeof ( npatindex ), 1, fp ) != 1 || npatindex < 1 )
        goto end;
    
    if ( fread ( &npatterns, sizeof ( npatterns ), 1, fp ) != 1 || npatterns < 1 )
        goto end;

    if ( fread ( &pattern_size, sizeof ( pattern_size ), 1, fp ) != 1 )
        goto end;

    if ( fread ( &pattern_bins, sizeof ( pattern_bins ), 1, fp ) != 1 )
        goto end;

    if ( fread ( &pattern_max_error, sizeof ( pattern_max_error ), 1, fp ) != 1 )
        goto end;

    if ( fread ( &max_fov, sizeof ( max_fov ), 1, fp ) != 1 )
        goto end;

    if ( fread ( &min_fov, sizeof ( min_fov ), 1, fp ) != 1 )
        goto end;

    if ( fread ( &pattern_stars_per_fov, sizeof ( pattern_stars_per_fov ), 1, fp ) != 1 )
        goto end;

    if ( fread ( &verification_stars_per_fov, sizeof ( verification_stars_per_fov ), 1, fp ) != 1 )
        goto end;

    if ( fread ( &star_max_magnitude, sizeof ( star_max_magnitude ), 1, fp ) != 1 )
        goto end;

    if ( fread ( &epoch, sizeof ( epoch ), 1, fp ) != 1 )
        goto end;

    if ( fread ( range_ra, sizeof ( range_ra ), 1, fp ) != 1 )
        goto end;

    if ( fread ( range_dec, sizeof ( range_dec ), 1, fp ) != 1 )
        goto end;

    // Allocate storage for stars, read stars.
    
    stars = std::vector<T3Star> ( nstars );
    starCubes = T3StarCubeGrid();
    if ( fread ( &stars[0], sizeof ( stars[0] ), nstars, fp ) != nstars )
        goto end;
    
    // Allocate storage for pattern index, read index
    
    patindex = std::vector<uint32_t> ( npatindex );
    if ( fread ( &patindex[0], sizeof ( patindex[0] ), npatindex, fp ) != npatindex )
        goto end;
    
    // Allocate storage for patterns, read patterns.

    patterns = std::vector<T3Pattern> ( npatterns );
    if ( fread ( &patterns[0], sizeof ( patterns[0] ), npatterns, fp ) != npatterns )
        goto end;
    
    // Index stars by position, for fast searches when solving.
    
    makeStarCubeIndex();
    success = true;
    
end:
    
    fclose ( fp );
    loaded = success;
    return success;
}

// Saves optimized version of Tetra3 database to a binary data file

bool T3Database::saveOptimized ( const std::string &filename )
{
    // Open file
    
    bool success = false;
    FILE *fp = fopen ( filename.c_str(), "wb" );
    if ( fp == NULL )
        return false;
    
    // Write file tag and format version number
    
    if ( fwrite ( tetra3_db_tag, 4, 1, fp ) != 1 || fwrite ( &tetra3_db_version, sizeof ( tetra3_db_version ), 1, fp ) != 1 ) {
        fclose ( fp );
        return false;
    }

    // Write metadata
    
    uint32_t nstars = stars.size();
    uint32_t npatterns = patterns.size();
    uint32_t npatindex = patindex.size();

    if ( fwrite ( &nstars, sizeof ( nstars ), 1, fp ) != 1 )
        goto end;

    if ( fwrite ( &npatindex, sizeof ( npatindex ), 1, fp ) != 1 )
        goto end;
    
    if ( fwrite ( &npatterns, sizeof ( npatterns ), 1, fp ) != 1 )
        goto end;

    if ( fwrite ( &pattern_size, sizeof ( pattern_size ), 1, fp ) != 1 )
        goto end;

    if ( fwrite ( &pattern_bins, sizeof ( pattern_bins ), 1, fp ) != 1 )
        goto end;

    if ( fwrite ( &pattern_max_error, sizeof ( pattern_max_error ), 1, fp ) != 1 )
        goto end;

    if ( fwrite ( &max_fov, sizeof ( max_fov ), 1, fp ) != 1 )
        goto end;

    if ( fwrite ( &min_fov, sizeof ( min_fov ), 1, fp ) != 1 )
        goto end;

    if ( fwrite ( &pattern_stars_per_fov, sizeof ( pattern_stars_per_fov ), 1, fp ) != 1 )
        goto end;

    if ( fwrite ( &verification_stars_per_fov, sizeof ( verification_stars_per_fov ), 1, fp ) != 1 )
        goto end;

    if ( fwrite ( &star_max_magnitude, sizeof ( star_max_magnitude ), 1, fp ) != 1 )
        goto end;

    if ( fwrite ( &epoch, sizeof ( epoch ), 1, fp ) != 1 )
        goto end;

    if ( fwrite ( range_ra, sizeof ( range_ra ), 1, fp ) != 1 )
        goto end;

    if ( fwrite ( range_dec, sizeof ( range_dec ), 1, fp ) != 1 )
        goto end;

    // Write stars and patterns
    
    if ( fwrite ( &stars[0], sizeof ( stars[0] ), stars.size(), fp ) != stars.size() )
        goto end;

    if ( fwrite ( &patindex[0], sizeof ( patindex[0] ), patindex.size(), fp ) != patindex.size() )
        goto end;
    
    if ( fwrite ( &patterns[0], sizeof ( patterns[0] ), patterns.size(), fp ) != patterns.size() )
        goto end;

    success = true;
    
end:
    
    fclose ( fp );
    return success;
}

// Get hash index for a given key.
// Note use of 128-bit integer. We need this because we are multiplying a 64-bit integer
// (index) by a 32-bit integer (_MAGIC_RAND) and this can overflow 2^64. This actually
// happens when bin_factor is greater than 64, corresponding to pattern_max_arr < 0.0039!
// Note: bins = 1 / ( 4 * max_err ) and max_err = 1 / ( 4 * bins ) exactly.

uint32_t T3Database::keyToIndex(std::vector<int> key, uint32_t bin_factor)
{
    size_t max_index = patindex.size();
    __uint128_t index = 0, bin_factor_pow_i = 1;
    for (size_t i = 0; i < key.size(); ++i) {
        index += key[i] * bin_factor_pow_i;
        bin_factor_pow_i *= bin_factor;
    }
    
    // Randomise by magic constant and modulo to maximum index
    return (index * _MAGIC_RAND) % max_index;
}

// Get unit vectors from star centroids (pinhole camera).
// Compute list of (i,j,k) vectors given list of (y,x) star centroids and
// an estimate of the image's field-of-view in the x dimension in radians
// by applying the pinhole camera equations.
// Near-clone of SSSource::project().

std::vector<SSVector> Tetra3::computeVectors ( const std::vector<T3Source> &sources, float fov, float width, float height )
{
    float scale_factor = tan(fov / 2.0) / width * 2.0;
    float img_center[2] = { width / 2.0f, height / 2.0f };

    std::vector<SSVector> star_vectors;
    for ( const T3Source &source : sources) {
        
        SSVector v = { 1.0, 1.0, 1.0 };
        v.y = (img_center[0] - source.x) * scale_factor;
        v.z = (img_center[1] - source.y) * scale_factor;
        star_vectors.push_back( v.normalize() );
    }

    return star_vectors;
}

std::vector<T3Pattern> Tetra3::generatePatternsFromCentroids ( const std::vector<T3Source> &star_centroids, int pattern_size )
{
    std::vector<T3Pattern> patterns;
    
    // Iterate over centroids in order of brightness.
    // Break if there aren't enough centroids to make even one pattern

    if ( star_centroids.size() < pattern_size || pattern_size < 3)
        return patterns;
    
    std::vector<int> pattern_indices ( pattern_size + 2 );
    pattern_indices[0] = -1;
    for (unsigned int i = 1; i <= pattern_size; ++i) {
        pattern_indices[i] = i - 1;
    }
    pattern_indices[pattern_size + 1] = star_centroids.size();
    patterns.push_back( T3Pattern ( &pattern_indices[1] ) );
    
    while (pattern_indices[1] < star_centroids.size() - pattern_size) {
        for (unsigned int index_to_change = 1; index_to_change <= pattern_size; ++index_to_change) {
            ++pattern_indices[index_to_change];
            if (pattern_indices[index_to_change] < pattern_indices[index_to_change + 1]) {
                break;
            }
            else {
                pattern_indices[index_to_change] = pattern_indices[index_to_change - 1] + 1;
            }
        }
        patterns.push_back( T3Pattern ( &pattern_indices[1] ) );
    }
                       
    return patterns;
}

// calculate the least-squares rotation matrix from image frame to catalog using singular value decomposition.

SSMatrix Tetra3::findRotationMatrix ( const std::vector<SSVector> &image_vectors, const std::vector<SSVector> &catalog_vectors )
{
    SSMatrix u, v;
    
    double **a = dmatrix ( 3, 3 );
    double **vt = dmatrix ( 3, 3 );
    double *w = dvector ( 3 );

    for ( int i = 0; i < image_vectors.size() && i < catalog_vectors.size(); i++ )
    {
        SSVector u = image_vectors[i], v = catalog_vectors[i];
        a[0][0] += u.x * v.x;    a[0][1] += u.x * v.y;    a[0][2] += u.x * v.z;
        a[1][0] += u.y * v.x;    a[1][1] += u.y * v.y;    a[1][2] += u.y * v.z;
        a[2][0] += u.z * v.x;    a[2][1] += u.z * v.y;    a[2][2] += u.z * v.z;
    }
    
    svdcmp ( a, 3, 3, w, vt );
    
    u = SSMatrix ( a[0][0], a[0][1], a[0][2],
                   a[1][0], a[1][1], a[1][2],
                   a[2][0], a[2][1], a[2][2] );
    
    v = SSMatrix ( vt[0][0], vt[0][1], vt[0][2],
                   vt[1][0], vt[1][1], vt[1][2],
                   vt[2][0], vt[2][1], vt[2][2] ).transpose();
    
    free_dmatrix ( a );
    free_dmatrix ( vt );
    free_dvector ( w );

    // Note we are returning the transpose!  The python code returns the original matrix,
    // but then transposes it later when rotating the star vectors.

    SSMatrix r = u * v;
    return r.transpose();
}

// Orders candidate solutions by false-match probability, then match count, then residual.
// This resolves ambiguity between results with equal match counts.

static bool betterResult ( const T3Results &a, const T3Results &b )
{
    if ( a.prob != b.prob )
        return a.prob < b.prob;
    if ( a.matches != b.matches )
        return a.matches > b.matches;
    return a.rmse < b.rmse;
}

// Get stars within radius radians of the vector.

std::vector<SSVector> Tetra3::getNearbyStarVectors ( T3Database &db, const SSVector &vector, double radius )
{
    return db.getNearbyStarVectors(vector, radius);
}

// Multiplies all elements in a vector of vectors (vecs) by a 3x3 rotation matrix (rmat),
// and return a vector of the rotated input vectors.

std::vector<SSVector> rotateVectors ( SSMatrix rmat, std::vector<SSVector> &vecs )
{
    std::vector<SSVector> rvecs;
    for ( SSVector &vec : vecs )
        rvecs.push_back ( rmat * vec );
    return rvecs;
}

// Solve for the sky location of an image using source locations (centroids) of stars found in the image.
// The pattern database used to attempt solution is (db).
// The image's dimensions in pixels are width (x) and height (y).
// The function returns true if it can successfully solve the image, or false if it fails.
// If successful, details of the solution are returned in the T3Results struct provided.
// Every combination of the args.pattern_checking_stars brightest stars found is checked against the database
// before giving up.

bool Tetra3::solveFromSources ( T3Database &db, const std::vector<T3Source> &sources, float width, float height, const T3Options &args, T3Results &results )
{
    if ( db.numPatterns() < 1 || db.numStars() < 1 )
        return false;
    
    // If no FoV estimate provided, sweep over the database FoV range from widest to narrowest,
    // reducing 10% each step. Try solving at each FoV estimate with 10% allowable FoV error,
    // so there are no gaps between steps, and the last one always reaches the minimum FoV.
    // Choose the solution (if any) with the lowest false-match probability.
    
    if ( args.fov_estimate == 0.0 )
    {
        T3Options opts = args;
        T3Results res = results;
        results.prob = 1.0;

        std::chrono::time_point t0_solve = std::chrono::high_resolution_clock::now();
        for ( float fov = db.max_fov; fov >= db.min_fov; fov *= 0.9 )
        {
            opts.fov_estimate = fov;
            opts.fov_max_error = fov * 0.1;
            if ( solveFromSources ( db, sources, width, height, opts, res ) )
                if ( res.prob < results.prob )
                    results = res;
        }
        
        std::chrono::duration<double> t_solve = std::chrono::high_resolution_clock::now() - t0_solve;
        results.t_solve = t_solve.count() * 1000.0;
        return results.prob <= args.match_threshold ? true : false;
    }
    
    // If no FOV given at all, guess middle of the range for a start
    float fov_initial = degtorad ( args.fov_estimate == 0.0 ? ( db.max_fov + db.min_fov ) / 2.0 : args.fov_estimate );
    float pattern_max_error = args.pattern_max_error == 0.0 ? db.pattern_max_error : args.pattern_max_error;
    float match_radius = args.match_radius;

    std::vector<T3Source> pattern_sources = sources;
    if ( sources.size() > args.pattern_checking_stars )
        pattern_sources = std::vector<T3Source> ( sources.begin(), sources.begin() + args.pattern_checking_stars );

    std::vector<T3Source> verification_sources = sources;
    if ( sources.size() > db.verification_stars_per_fov )
        verification_sources = std::vector<T3Source> ( sources.begin(), sources.begin() + db.verification_stars_per_fov );

    std::vector<T3Pattern> image_patterns = generatePatternsFromCentroids ( pattern_sources, db.pattern_size );

    // If we don't have a field of view estimate, calculate the largest
    // distance in pixels between centroids, for future FOV estimation.
    
    float pattern_largest_distance = 0.0;
    if ( args.fov_estimate == 0.0 )
        for ( int i = 0; i < pattern_sources.size(); i++ )
            for ( int j = i + 1; j < pattern_sources.size(); j++ )
                pattern_largest_distance = std::max ( pattern_largest_distance, pattern_sources[i].distance ( pattern_sources[j] ) );
    
    vector<T3Results> all_results;  // vector of all possible matching solutions
    mutex all_results_mtx;          // for managing concurrent access to all_results from multiple threads
    
    // This internal lambda function does the real work. It tests a single pattern of four sources in the input image
    // and returns true if the pattern results in a sucessful solution. It can be called in parallel, by multiple threads.

    auto solveFromPattern = [&] ( const T3Pattern &pattern ) -> bool
    {
        std::vector<T3Source> image_centroids;
        for ( int i = 0; i < db.pattern_size; i++ )
            image_centroids.push_back ( sources[ pattern.stars[i] ] );
        
        // Compute star vectors using an estimate for the field-of-view in the x dimension
        T3PatternVectors pattern_vectors;
        pattern_vectors.vectors = computeVectors(image_centroids, fov_initial, width, height);
        pattern_vectors.computeEdgeRatios();
        double pattern_largest_edge = pattern_vectors.largestEdge();
        
        // Possible hash codes to look up
        std::vector<std::vector<int>> hash_code_space;
        for (size_t i = 0; i < pattern_vectors.edge_ratios.size(); ++i) {
            double low = (pattern_vectors.edge_ratios[i] - pattern_max_error) * db.pattern_bins;
            double high = (pattern_vectors.edge_ratios[i] + pattern_max_error) * db.pattern_bins;
            int low_index = std::clamp(static_cast<int>(low), 0, db.pattern_bins);
            int high_index = std::min(static_cast<int>(high) + 1, db.pattern_bins);
            std::vector<int> range(high_index - low_index + 1);
            std::iota(range.begin(), range.end(), low_index);
            hash_code_space.push_back(range);
        }
        
        std::vector<T3HashCode> hash_codes = generate_hash_codes(hash_code_space);
        for ( T3HashCode &hash_code : hash_codes )
        {
            uint32_t hash_index = db.keyToIndex(hash_code, db.pattern_bins );
            std::vector<T3Pattern> matches = db.getAtIndex ( hash_index );
         
            if ( matches.size() == 0 )
                continue;

            // Calculate difference to observed pattern and find sufficiencly close ones

            std::vector<size_t> valid_patterns;
            std::vector<T3PatternVectors> catalog_star_vectors;

            for ( size_t i = 0; i < matches.size(); i++ )
            {
                if ( args.fov_estimate == 0.0 )
                {
                    // Calculate actual fov from pattern pixel distance and catalog edge angle
                    
                    double f = pattern_largest_distance / 2.0 / tan ( matches[i].largest_edge / 2.0 );
                    double fov = 2.0 * atan ( width / 2.0 / f );
                }
                else
                {
                    // Calculate actual fov by scaling estimate
                    // If the FOV is incorrect we can skip this immediately

                    double fov = matches[i].largest_edge / pattern_largest_edge * fov_initial;
                    if ( args.fov_max_error != 0.0 && fabs ( radtodeg ( fov ) - args.fov_estimate ) > args.fov_max_error )
                        continue;
                }
                
                T3PatternVectors pv = db.getStarPatternVectors ( matches[i] );
                pv.computeEdgeRatios();
                
                // Calculate difference to observed pattern and find sufficiencly close ones

                double max_edge_error = 0;
                for (size_t j = 0; j < pv.edge_ratios.size(); j++ )
                    max_edge_error = std::max ( max_edge_error, fabs ( pv.edge_ratios[j] - pattern_vectors.edge_ratios[j]));

                if ( max_edge_error < pattern_max_error )
                {
                    valid_patterns.push_back ( i );
                    catalog_star_vectors.push_back ( pv );
                }
            }

            for ( int i = 0; i < valid_patterns.size(); i++ )
            {
                size_t index = valid_patterns[i];
                T3PatternVectors catalog_vectors = catalog_star_vectors[i];
                double fov = catalog_vectors.largestEdge() / pattern_largest_edge * fov_initial;

                // Recalculate vectors and uniquely sort them by distance from centroid
                // so they can be uniqely matched with the catalog vectors
                
                pattern_vectors.vectors = computeVectors(image_centroids, fov, width, height);
                std::vector<SSVector> pattern_sorted_vectors, catalog_sorted_vectors;
                sortByDistanceFromCenter ( pattern_vectors.vectors, pattern_sorted_vectors );
                catalog_sorted_vectors = catalog_vectors.vectors;   // stars in pattern are already sorted by distance from center

                // Use the pattern match to find an estimate for the image's rotation matrix
                
                SSMatrix rotation_matrix = findRotationMatrix ( pattern_sorted_vectors, catalog_sorted_vectors );
                std::vector<SSVector> all_star_vectors = computeVectors ( verification_sources, fov, width, height );
                std::vector<SSVector> rotated_star_vectors = rotateVectors ( rotation_matrix, all_star_vectors );
                
                SSVector image_center_vector = rotation_matrix.col ( 0 );
                double fov_diagonal_rad = fov * hypot ( width, height ) / width / 2.0;
                std::vector<SSVector> nearby_star_vectors = getNearbyStarVectors ( db, image_center_vector, fov_diagonal_rad );
                
                // Match the nearby star vectors to the proposed measured source vectors
                
                double match_sep = args.match_radius * fov;
                std::vector<double> match_separations ( rotated_star_vectors.size() );
                std::vector<SSVector> match_image_sources;   // unit vectors in camera frame, +X = boresight. Offsets from +X scale with tan(FoV/2).
                std::vector<SSVector> match_catalog_stars;   // unit vectors on sphere, relative to catalog RA/Dec.
                std::vector<T3Source> match_image_centroids; // pixel (x,y) of matched stars; re-projected to match_image_sources when FoV changes.

                // for each star in the source image, find the closest catalog star
                
                for ( int i = 0; i < rotated_star_vectors.size(); i++ )
                {
                    int jmatch = 0;
                    match_separations[i] = M_PI;
                    for ( int j = 0; j < nearby_star_vectors.size(); j++ )
                    {
                        double sep = nearby_star_vectors[j].angularSeparation( rotated_star_vectors[i] );
                        if ( sep < match_sep && sep < match_separations[i] )
                        {
                            match_separations[i] = sep;
                            jmatch = j;
                        }
                    }
                
                    // If angular spearation from image source to closest catalog star is less than threshold, we have a match!
                    
                    if ( match_separations[i] < match_sep )
                    {
                        match_image_sources.push_back ( all_star_vectors[i] );
                        match_catalog_stars.push_back ( nearby_star_vectors[jmatch] );
                        match_image_centroids.push_back ( verification_sources[i] );
                    }
                }
                
                // Statistical reasoning for probability that current match is incorrect:
                
                int num_extracted_stars = all_star_vectors.size();
                int num_nearby_catalog_stars = nearby_star_vectors.size();
                int num_star_matches = match_catalog_stars.size();
                
                // Probability that a single star is a mismatch
                double prob_single_star_mismatch = 1.0 - (1.0 - num_nearby_catalog_stars * match_radius * match_radius);
                
                // Two matches can always be made using the degrees of freedom of the pattern
                double prob_mismatch = binomialCDF(num_extracted_stars - (num_star_matches - 2), num_extracted_stars, 1.0 - prob_single_star_mismatch);

                // Refit field of view and rotation to fit match_image_sources onto match_catalog_stars.

                if ( prob_mismatch < args.match_threshold )
                {
                    // The first pass fits and drops wrong neighbours; the second pass refits the rest.

                    for ( int pass = 0; pass < 2; pass++ )
                    {
                        // Calculate means for both coordinate frames.

                        size_t n = match_catalog_stars.size();
                        SSVector image_mean, catalog_mean;
                        for ( size_t i = 0; i < n; i++ )
                        {
                            image_mean += match_image_sources[i];
                            catalog_mean += match_catalog_stars[i];
                        }
                        image_mean /= n;
                        catalog_mean /= n;

                        // Inaccurate FoV scales star offsets in match_image_sources by a common factor k = tan( guessed_fov / 2) / tan( true_fov / 2 )
                        // whereas at the true FoV the image vectors would differ from the catalog only by a rotation.
                        // The spread about the mean ignores rotation and scales with k^2; hence sqrt(catalog spread / image spread) = 1/k.

                        double image_spread = 0.0, catalog_spread = 0.0;
                        for ( size_t i = 0; i < n; i++ )
                        {
                            image_spread += ( match_image_sources[i] - image_mean ) * ( match_image_sources[i] - image_mean );
                            catalog_spread += ( match_catalog_stars[i] - catalog_mean ) * ( match_catalog_stars[i] - catalog_mean );
                        }
                        fov = 2.0 * atan ( tan ( fov / 2.0 ) * sqrt ( catalog_spread / image_spread ) );

                        // Re-project at the new field of view, then re-solve the rotation.
                        // The second pass stops here.

                        match_image_sources = computeVectors ( match_image_centroids, fov, width, height );
                        rotation_matrix = findRotationMatrix ( match_image_sources, match_catalog_stars );
                        if ( pass == 1 )
                            break;

                        // The first pass continues here to prune matched stars that fit poorly after the refit.
                        // Rejects only those matches that are grossly worse than typical (5x median error) and at least 2px offset.

                        std::vector<double> errors;
                        for ( size_t i = 0; i < n; i++ )
                            errors.push_back ( ( rotation_matrix * match_image_sources[i] ).angularSeparation ( match_catalog_stars[i] ) );
                        std::vector<double> sorted = errors;
                        std::nth_element ( sorted.begin(), sorted.begin() + n / 2, sorted.end() );
                        double limit = std::max ( 5.0 * sorted[n / 2], 2.0 * fov / width );

                        for ( size_t i = n; i-- > 0; ) // walk backwards to keep errors[i] aligned
                        {
                            if ( errors[i] > limit && match_catalog_stars.size() > 5 ) // never fit fewer than 5 stars
                            {
                                match_image_centroids.erase ( match_image_centroids.begin() + i );
                                match_image_sources.erase ( match_image_sources.begin() + i );
                                match_catalog_stars.erase ( match_catalog_stars.begin() + i );
                            }
                        }
                    }

                    // Reject a refit field of view outside the caller's tolerance, as the four-star estimate does.

                    if ( args.fov_estimate != 0.0 && args.fov_max_error != 0.0 && fabs ( radtodeg ( fov ) - args.fov_estimate ) > args.fov_max_error )
                        continue;

                    double det = rotation_matrix.determinant();

                    // Residuals calculation
                    double residual = 0.0;
                    rotated_star_vectors = rotateVectors ( rotation_matrix, match_image_sources );
                    for ( int i = 0; i < rotated_star_vectors.size(); i++ )
                    {
                        double angle = rotated_star_vectors[i].angularSeparation ( match_catalog_stars[i] );
                        residual += angle * angle;
                    }
                    residual = sqrt ( residual / rotated_star_vectors.size() ); // radians
                    
                    // extract right ascension, declination, and roll from rotation matrix
                    double ra  = atan2pi ( rotation_matrix.m10, rotation_matrix.m00 );
                    double dec = atan2 ( rotation_matrix.m20, hypot ( rotation_matrix.m21, rotation_matrix.m22 ) );
                    double roll = atan2pi ( rotation_matrix.m21, rotation_matrix.m22 );

                    T3Results result;
                    result.ra  = radtodeg ( ra );
                    result.dec = radtodeg ( dec );
                    result.roll = radtodeg ( roll ) * ( det < 0 ? -1 : 1 );
                    result.fov = radtodeg ( fov );
                    result.matches = match_image_sources.size();
                    result.prob = prob_mismatch;  // does not account for changes due to refit
                    result.rmse = radtodeg ( residual ) * 3600.0;   // arcseconds
                    result.rmat = rotation_matrix;

                    // We found a solution with a false-metch probability below our required threshold.
                    // Add it to the vector of all possible solutions; multiple threads may do this; use mutex to manage access.
                    
                    all_results_mtx.lock();
                    all_results.push_back ( result );
                    all_results_mtx.unlock();
                    
                    // If we're not checking all patterns in the input image source list, we accept the first solution,
                    // so we're done. Otherwise, we'll exhaustively search for more solutions among all patterns in the image.
                    
                    if ( ! args.check_all_patterns )
                        return true;
                }
            }
        }
        
        // We've now searched every pattern in the input image souce list for a solution with false-match
        // probability below the required threhold. Return true if we found any, false if we found none.
        
        return all_results.size() > 0;
    };
    
    // This lambda processes part of vector of patterns, so the entire vector of patterns can be
    // divided among multiple threads that process them in parallel.
    // The "solved" flag indicates when one thread has solved successfully. At that point, all threads can exit.
    
    auto solveFromPatterns = [&] ( const std::vector<T3Pattern> &patterns, int start, int step )
    {
        for ( size_t i = start; i < patterns.size(); i += step )
        {
            std::this_thread::yield();
            solveFromPattern ( patterns[i] );
            if ( ! args.check_all_patterns && all_results.size() > 0 )
                break;
        }
    };
    
    // If no threading specified, process all patterns found in the image synchronously.
    // Otherwise, process them in parallel, divided among the number of threads specified.
    
    std::chrono::time_point t0_solve = std::chrono::high_resolution_clock::now();
    if ( args.num_threads == 0 )
    {
        solveFromPatterns ( image_patterns, 0, 1 );
    }
    else
    {
        int num_threads = args.num_threads;
        std::vector<std::thread> threads;
        for ( int i = 0; i < num_threads; i++ )
            threads.push_back ( std::thread ( solveFromPatterns, image_patterns, i, num_threads ) );
        for ( int i = 0; i < num_threads; i++ )
            threads[i].join();
    }
    
    // Now find the solution with the lowest probability of being a false match
    bool solved = all_results.size() > 0;
    if ( solved )
    {
        results = all_results[0];
        for ( int i = 1; i < all_results.size(); i++ )
            if ( betterResult ( all_results[i], results ) )
                results = all_results[i];
    }

    // Solved or failed in this time
    std::chrono::duration<double> t_solve = std::chrono::high_resolution_clock::now() - t0_solve;
    results.t_solve = t_solve.count() * 1000.0;
    return solved;
}

// Wrapper for the above, attempts to solve sources using all pattern databases loaded into this Tetra3 object.
// All inputs and outputs are same as the above method.

bool Tetra3::solveFromSources ( const std::vector<T3Source> &sources, float width, float height, const T3Options &options, T3Results &results )
{
    for ( int i = 0; i < dbs.size(); i++ )
    {
        T3Database &db = dbs[i];

        // If field of view is known, skip databases on the other side of the 0.7 degree limit between
        // narrow and wide fields. If it is unknown (zero), try every database.

        if ( options.fov_estimate > 0.0 )
        {
            if ( options.fov_estimate < 0.7 && db.max_fov >= 0.7 )
                continue;
            if ( options.fov_estimate > 0.7 && db.max_fov <= 0.7 )
                continue;
        }

        bool solved = solveFromSources ( db, sources, width, height, options, results );
        if ( solved )
            return true;
    }
    
    // Failed to solve with any database
    return false;
}

// Picture the celestial sphere contained inside a "rubik's cube" divided into 256 mini-cubes on each side.
// This has 256*256*256 mini-cubes, most of which will be empty. All stars on the celestial sphere will fall
// within one cube or another. This function sorts all stars in the database into those cubes, replacing any previous
// index, so that getNearbyStarVectors() can search only cubes near the position of interest, instead of all stars.
// Loading, generating, or combining databases calls this. Adding a star with addStar() clears the index,
// and searches then test all stars. Returns the number of cubes which contain stars.

size_t T3Database::makeStarCubeIndex ( void )
{
    starCubes = T3StarCubeGrid ( 2.0 / 256.0 );
    for ( size_t i = 0; i < stars.size(); i++ )
        starCubes.add ( stars, i );
    return starCubes.numCubes();
}

// Returns unit vectors to all stars in the database within an angular distance (radius), in radians, of the unit
// vector (vector), in the order they are stored. Results are the same with or without a star cube index.

std::vector<SSVector> T3Database::getNearbyStarVectors ( const SSVector &vector, double radius )
{
    double cosrad = cos ( radius );
    std::vector<SSVector> nearby_star_vectors;

    // Adds the star at index (i) to the results if it is within the search radius.

    auto addIfNearby = [&] ( size_t i )
    {
        SSVector star_vector = stars[i].toVector();
        if ( star_vector.dotProduct ( vector ) > cosrad )
            nearby_star_vectors.push_back ( star_vector );
    };

    // Search slightly too far with the star cube index, because single-precision star positions
    // are not exactly unit vectors. The test above makes the final decision.

    double chord = angleToChord ( std::min ( radius, M_PI ) ) + 1.0e-5;

    // If we don't have a star cube index, brute-force-search through all stars. Also do this for wide searches:
    // looking up a cube takes much longer than testing a star, so searching many cubes is slower than testing all stars.

    if ( starCubes.empty() || starCubes.numSearchCubes ( vector, chord ) > stars.size() / 16 )
    {
        for ( size_t i = 0; i < stars.size(); i++ )
            addIfNearby ( i );
        return nearby_star_vectors;
    }

    // Otherwise, test only the stars found with the index. Sort them into the order they are stored in the database.

    std::vector<uint32_t> found;
    starCubes.search ( stars, vector, chord, &found );
    std::sort ( found.begin(), found.end() );
    for ( uint32_t i : found )
        addIfNearby ( i );
    return nearby_star_vectors;
}

// Copies the part of an image to be searched for sources into (output), converting to floating point grayscale,
// and adding squares of pixels together if downsampling. The part of the image to copy starts at column (left)
// and row (top), and contains (width) x (height) output pixels, each of (downsample) x (downsample) input pixels.
// T is the input image pixel data type: int8_t, uint8_t, int16_t, uint16_t, int32_t, uint32_t, float, or double.

template <typename T>
static void convertImage ( const T3Image &image, int left, int top, int width, int height, int downsample, std::vector<float> &output )
{
    size_t row_bytes = image.row_bytes ? image.row_bytes : sizeof ( T ) * image.channels * image.width;
    std::vector<double> sums ( width );
    output.resize ( (size_t) width * height );

    // Returns grayscale value of an input pixel, with the same color weights as tetra3.py.
    // Converts to single precision first, as it does.

    auto gray = [&] ( const T *p ) -> float
    {
        return image.channels < 3 ? (float) p[0] : (float) p[0] * 0.299f + (float) p[1] * 0.587f + (float) p[2] * 0.114f;
    };

    for ( int y = 0; y < height; y++ )
    {
        float *out = &output[ (size_t) y * width ];
        std::fill ( sums.begin(), sums.end(), 0.0 );
        for ( int j = 0; j < downsample; j++ )
        {
            size_t row = (size_t) top + (size_t) y * downsample + j;
            const T *in = (const T *) ( (const char *) image.pixels + row * row_bytes ) + (size_t) left * image.channels;
            if ( downsample == 1 )
            {
                for ( int x = 0; x < width; x++, in += image.channels )
                    out[x] = gray ( in );
                continue;
            }

            for ( int x = 0; x < width; x++ )
                for ( int i = 0; i < downsample; i++, in += image.channels )
                    sums[x] += gray ( in );
        }

        if ( downsample > 1 )
            for ( int x = 0; x < width; x++ )
                out[x] = sums[x];
    }
}

// Replaces each pixel in an image with the mean of a square box (size) pixels wide around it; size must be odd.
// Beyond its edges, the image is reflected, so (a b c d) becomes (... b a a b c d d c ...), like SciPy's uniform_filter().
// Keeps running sums, so the time taken does not depend on the box size.
// (input) and (output) both contain (width) x (height) pixels, and must be different vectors.

static void boxMean ( const std::vector<float> &input, int width, int height, int size, std::vector<float> &output )
{
    int half = size / 2;
    output.resize ( input.size() );

    // Converts a row or column number which may be outside the image to the one reflected inside it, from 0 to n - 1.

    auto reflect = [] ( int i, int n ) -> int
    {
        i %= 2 * n;
        if ( i < 0 )
            i += 2 * n;
        return i < n ? i : 2 * n - 1 - i;
    };

    // Sum the pixels in each column of the box around the first row.

    std::vector<double> column_sums ( width, 0.0 );
    for ( int j = -half; j <= half; j++ )
    {
        const float *row = &input[ (size_t) reflect ( j, height ) * width ];
        for ( int x = 0; x < width; x++ )
            column_sums[x] += row[x];
    }

    // This holds column means for one row, plus reflected values beyond each end.

    std::vector<float> padded ( (size_t) width + 2 * half );
    float *means = &padded[half];

    for ( int y = 0; y < height; y++ )
    {
        // Get the mean of each column of the box around this row, then reflect them beyond both ends.

        for ( int x = 0; x < width; x++ )
            means[x] = column_sums[x] / size;
        for ( int i = 1; i <= half; i++ )
        {
            means[ -i ] = means[ reflect ( -i, width ) ];
            means[ width - 1 + i ] = means[ reflect ( width - 1 + i, width ) ];
        }

        // Slide the box along this row.

        float *out = &output[ (size_t) y * width ];
        double sum = 0.0;
        for ( int i = -half; i <= half; i++ )
            sum += means[i];
        out[0] = sum / size;
        for ( int x = 1; x < width; x++ )
        {
            sum += (double) means[ x + half ] - means[ x - half - 1 ];
            out[x] = sum / size;
        }

        // Move the column sums down to the next row.

        const float *add = &input[ (size_t) reflect ( y + half + 1, height ) * width ];
        const float *sub = &input[ (size_t) reflect ( y - half, height ) * width ];
        for ( int x = 0; x < width; x++ )
            column_sums[x] += (double) add[x] - sub[x];
    }
}

// Performs a binary opening on a mask of (width) x (height) pixels, all 0 or 1, using a 3x3 cross:
// keeps only pixels that belong to a complete cross of 1s. Pixels beyond the mask's edges count as 0.

static void openMask ( std::vector<uint8_t> &mask, int width, int height )
{
    // Find centers of complete crosses. These can't be on the edges.

    std::vector<uint8_t> centers ( mask.size(), 0 );
    for ( int y = 1; y < height - 1; y++ )
    {
        const uint8_t *in = &mask[ (size_t) y * width ];
        uint8_t *out = &centers[ (size_t) y * width ];
        for ( int x = 1; x < width - 1; x++ )
            out[x] = in[x] & in[ x - 1 ] & in[ x + 1 ] & in[ x - width ] & in[ x + width ];
    }

    // Draw a cross at each center. There are usually few centers, so skip quickly over empty pixels.

    std::fill ( mask.begin(), mask.end(), 0 );
    for ( int y = 1; y < height - 1; y++ )
    {
        const uint8_t *in = &centers[ (size_t) y * width ];
        const uint8_t *end = in + width;
        for ( const uint8_t *p = in; ( p = (const uint8_t *) memchr ( p, 1, end - p ) ) != NULL; p++ )
        {
            uint8_t *out = &mask[ p - &centers[0] ];
            out[0] = out[-1] = out[1] = out[-width] = out[width] = 1;
        }
    }
}

// A horizontal line of neighboring pixels in a mask, all belonging to the same source.

struct T3PixelRun
{
    int y;          // row number
    int start;      // first column number
    int end;        // last column number, plus one
    int parent;     // index of an earlier run in the same source, or of this run if it is the source's first
};

// Finds all runs of 1s in a mask of (width) x (height) pixels, all 0 or 1, in order from top to bottom and left to right.
// Runs which touch horizontally or vertically, but not only diagonally, are joined into the same source.
// On return, each run's parent is the first run in its source.

static std::vector<T3PixelRun> findPixelRuns ( const std::vector<uint8_t> &mask, int width, int height )
{
    std::vector<T3PixelRun> runs;

    // Returns the first run in the same source as run (i), and shortens the path to it for next time.

    auto findFirst = [&] ( int i ) -> int
    {
        while ( runs[i].parent != i )
        {
            runs[i].parent = runs[ runs[i].parent ].parent;
            i = runs[i].parent;
        }
        return i;
    };

    size_t above = 0, above_end = 0;    // runs in the row above the current one
    for ( int y = 0; y < height; y++ )
    {
        const uint8_t *row = &mask[ (size_t) y * width ], *row_end = row + width;
        size_t row_start = runs.size();
        for ( const uint8_t *p = row; p < row_end && ( p = (const uint8_t *) memchr ( p, 1, row_end - p ) ) != NULL; )
        {
            const uint8_t *q = (const uint8_t *) memchr ( p, 0, row_end - p );
            if ( q == NULL )
                q = row_end;

            int index = runs.size();
            runs.push_back ( { y, (int) ( p - row ), (int) ( q - row ), index } );
            p = q;

            // Join this run to all runs which overlap it in the row above. The last of those
            // may also overlap the next run in this row, so don't skip it.

            while ( above < above_end && runs[above].end <= runs[index].start )
                above++;
            for ( size_t i = above; i < above_end && runs[i].start < runs[index].end; i++ )
            {
                int a = findFirst ( i ), b = findFirst ( index );
                runs[ std::max ( a, b ) ].parent = std::min ( a, b );
            }
        }
        above = row_start;
        above_end = runs.size();
    }

    for ( size_t i = 0; i < runs.size(); i++ )
        runs[i].parent = findFirst ( i );
    return runs;
}

// Finds sources (stars) in an image, and calculates their centroids.
// The image to search is (image); it can be cropped and downsampled as specified in (options).
// Sources are returned in (sources), brightest first, replacing any previous contents. Their (x,y) positions are in pixels
// in the original image; the center of the top left pixel is (0.5,0.5). See T3Source for their brightness and shape.
// This is a translation of get_centroids_from_image() in tetra3.py, and gives the same results with the same options,
// except that when downsampling: source areas and variances, and limits on area, are in original image pixels, not downsampled.
// Returns true if successful, even if there are no sources in the image, or false if the image or options are invalid.
// Floating point images must not contain infinities or NaNs, or values too large for single precision.
// Local median modes are not implemented yet, so they return false.

bool Tetra3::extractSources ( const T3Image &image, const T3ExtractOptions &options, std::vector<T3Source> &sources )
{
    sources.clear();

    // Check for invalid inputs.

    if ( image.pixels == nullptr || image.width < 1 || image.height < 1 || image.channels < 1 || image.channels > 4 )
        return false;
    if ( options.downsample < 1 || options.crop_width < 0 || options.crop_height < 0 || options.centroid_window < 0 )
        return false;
    if ( options.background == kBackgroundLocalMedian )
        return false;

    bool use_noise = options.threshold == 0.0;
    if ( use_noise && options.noise == kNoiseLocalMedian )
        return false;
    if ( options.smooth_size < 0 || ( options.smooth_size > 0 && options.smooth_size % 2 == 0 ) )
        return false;
    bool use_filter = options.background == kBackgroundLocalMean || ( use_noise && options.noise == kNoiseLocalRMS );
    if ( use_filter && ( options.filter_size < 1 || options.filter_size % 2 == 0 ) )
        return false;

    // Calculates which part of one image axis to use, from the full image size (full), size of the part wanted (crop),
    // or zero for everything, and offset of its center from the image center (offset). The size is rounded up to
    // a multiple of the downsampling factor, or of 2 if not downsampling, as in tetra3.py, then limited to the full size.

    auto getCrop = [&] ( int full, int crop, int offset, int &start, int &size )
    {
        start = 0;
        size = full;
        if ( crop < 1 || crop >= full )
            return;
        int divisor = options.downsample > 1 ? options.downsample : 2;
        size = std::min ( (int64_t) full, ( (int64_t) crop + divisor - 1 ) / divisor * divisor );
        double middle = offset + ( full - size ) / 2.0;
        start = std::max ( 0.0, std::min ( nearbyint ( middle ), (double) full - size ) );
    };

    int left = 0, top = 0, width = 0, height = 0;
    getCrop ( image.width, options.crop_width, options.crop_offset_x, left, width );
    getCrop ( image.height, options.crop_height, options.crop_offset_y, top, height );
    if ( width % options.downsample || height % options.downsample )
        return false;
    width /= options.downsample;
    height /= options.downsample;

    // Convert to floating point grayscale. This also crops and downsamples.

    std::vector<float> pixels, box;
    switch ( image.type )
    {
        case kPixelUInt8:
            convertImage<uint8_t> ( image, left, top, width, height, options.downsample, pixels );
            break;
        case kPixelUInt16:
            convertImage<uint16_t> ( image, left, top, width, height, options.downsample, pixels );
            break;
        case kPixelUInt32:
            convertImage<uint32_t> ( image, left, top, width, height, options.downsample, pixels );
            break;
        case kPixelInt8:
            convertImage<int8_t> ( image, left, top, width, height, options.downsample, pixels );
            break;
        case kPixelInt16:
            convertImage<int16_t> ( image, left, top, width, height, options.downsample, pixels );
            break;
        case kPixelInt32:
            convertImage<int32_t> ( image, left, top, width, height, options.downsample, pixels );
            break;
        case kPixelFloat32:
            convertImage<float> ( image, left, top, width, height, options.downsample, pixels );
            break;
        case kPixelFloat64:
            convertImage<double> ( image, left, top, width, height, options.downsample, pixels );
            break;
        default:
            return false;
    }

    // One infinity or NaN would spread through the running sums below. Very large 64-bit values become infinity above.

    if ( image.type == kPixelFloat32 || image.type == kPixelFloat64 )
        for ( float p : pixels )
            if ( ! std::isfinite ( p ) )
                return false;

    // Smooth the image to reduce noise. All later steps use the smoothed image.

    if ( options.smooth_size > 1 )
    {
        boxMean ( pixels, width, height, options.smooth_size, box );
        std::swap ( pixels, box );
    }

    // Subtract background.

    if ( options.background == kBackgroundLocalMean )
    {
        boxMean ( pixels, width, height, options.filter_size, box );
        for ( size_t i = 0; i < pixels.size(); i++ )
            pixels[i] -= box[i];
    }
    else if ( options.background != kBackgroundNone )
    {
        float background = options.background == kBackgroundGlobalMedian ? median ( pixels.data(), pixels.size() )
                         : std::accumulate ( pixels.begin(), pixels.end(), 0.0 ) / pixels.size();
        for ( float &p : pixels )
            p -= background;
    }

    // Make a mask containing 1 where pixels are brighter than the threshold, and 0 elsewhere.

    std::vector<uint8_t> mask ( pixels.size() );
    if ( use_noise && options.noise == kNoiseLocalRMS )
    {
        std::vector<float> squares ( pixels.size() );
        for ( size_t i = 0; i < pixels.size(); i++ )
            squares[i] = pixels[i] * pixels[i];
        boxMean ( squares, width, height, options.filter_size, box );
        for ( size_t i = 0; i < pixels.size(); i++ )
            mask[i] = pixels[i] > sqrtf ( std::max ( box[i], 0.0f ) ) * options.sigma;
    }
    else
    {
        float threshold = options.threshold;
        if ( use_noise && options.noise == kNoiseGlobalRMS )
        {
            double sum = 0.0;
            for ( float p : pixels )
                sum += (double) p * p;
            threshold = sqrt ( sum / pixels.size() ) * options.sigma;
        }
        else if ( use_noise )
        {
            // Median absolute value is the median absolute deviation from zero.

            threshold = mad ( pixels.data(), pixels.size(), 0.0f ) * 1.48 * options.sigma;
        }
        for ( size_t i = 0; i < pixels.size(); i++ )
            mask[i] = pixels[i] > threshold;
    }

    if ( options.binary_open )
        openMask ( mask, width, height );

    // Find sources in the mask. Give each source a number, in order of its first run.
    // Sums for each source are kept here until we know which ones to return. These have the same meanings
    // as in T3Source, but need double precision, and the center of the top left pixel is (0,0).

    struct Blob
    {
        double sum = 0.0, x = 0.0, y = 0.0;
        double xx = 0.0, yy = 0.0, xy = 0.0;
        int area = 0;
    };

    std::vector<T3PixelRun> runs = findPixelRuns ( mask, width, height );
    std::vector<int> blob_index ( runs.size() );
    std::vector<Blob> blobs;
    for ( size_t i = 0; i < runs.size(); i++ )
    {
        if ( runs[i].parent == (int) i )
        {
            blob_index[i] = blobs.size();
            blobs.push_back ( Blob() );
        }
        else
            blob_index[i] = blob_index[ runs[i].parent ];
    }

    // Calculate area, total brightness, and centroid of each source.

    for ( size_t i = 0; i < runs.size(); i++ )
    {
        const T3PixelRun &run = runs[i];
        const float *row = &pixels[ (size_t) run.y * width ];
        Blob &blob = blobs[ blob_index[i] ];
        blob.area += run.end - run.start;
        for ( int x = run.start; x < run.end; x++ )
        {
            blob.sum += row[x];
            blob.x += (double) row[x] * x;
            blob.y += (double) row[x] * run.y;
        }
    }
    for ( Blob &blob : blobs )
    {
        blob.x /= blob.sum;
        blob.y /= blob.sum;
    }

    // Calculate variances around the centroid. Then convert area and variances to pixels of the original image;
    // each downsampled pixel covers (pixel_area) of them.

    int pixel_area = options.downsample * options.downsample;

    for ( size_t i = 0; i < runs.size(); i++ )
    {
        const T3PixelRun &run = runs[i];
        const float *row = &pixels[ (size_t) run.y * width ];
        Blob &blob = blobs[ blob_index[i] ];
        double dy = run.y - blob.y;
        for ( int x = run.start; x < run.end; x++ )
        {
            double dx = x - blob.x;
            blob.xx += dx * dx * row[x];
            blob.yy += dy * dy * row[x];
            blob.xy += dx * dy * row[x];
        }
    }
    for ( Blob &blob : blobs )
    {
        blob.area *= pixel_area;
        blob.xx = std::max ( 0.0, blob.xx / blob.sum ) * pixel_area;
        blob.yy = std::max ( 0.0, blob.yy / blob.sum ) * pixel_area;
        blob.xy = blob.xy / blob.sum * pixel_area;
    }

    // Converts a blob to a source, with its centroid in pixels of the original image,
    // where the center of the top left pixel is (0.5,0.5).

    auto toSource = [&] ( const Blob &blob ) -> T3Source
    {
        T3Source source ( ( blob.x + 0.5 ) * options.downsample + left, ( blob.y + 0.5 ) * options.downsample + top, blob.sum );
        source.area = blob.area;
        source.xx = blob.xx;
        source.yy = blob.yy;
        source.xy = blob.xy;
        return source;
    };

    // Remove sources outside the limits. Also remove any whose total brightness is not positive, because
    // their centroids are meaningless; that can only happen with a negative threshold. If there is an axis ratio limit,
    // remove single pixels too: they have no axes, so their ratio is zero.

    auto rejected = [&] ( const Blob &blob ) -> bool
    {
        if ( options.max_axis_ratio > 0.0 )
        {
            float ratio = toSource ( blob ).axisRatio();
            if ( ratio <= 0.0 || ratio > options.max_axis_ratio )
                return true;
        }
        return ! ( blob.sum > 0.0 )
            || ( options.min_area > 0 && blob.area < options.min_area )
            || ( options.max_area > 0 && blob.area > options.max_area )
            || ( options.min_sum != 0.0 && blob.sum < options.min_sum )
            || ( options.max_sum != 0.0 && blob.sum > options.max_sum );
    };
    blobs.erase ( std::remove_if ( blobs.begin(), blobs.end(), rejected ), blobs.end() );

    // Sort brightest first, and keep only as many as wanted.

    std::stable_sort ( blobs.begin(), blobs.end(), [] ( const Blob &a, const Blob &b ) { return a.sum > b.sum; } );
    if ( options.max_returned > 0 && blobs.size() > (size_t) options.max_returned )
        blobs.resize ( options.max_returned );

    // If wanted, recalculate centroids using all pixels in a square window around each source, moved if needed to fit
    // inside the image. The window can include pixels darker than the background, so its total brightness can be near zero
    // or negative. That can put the new centroid anywhere; if it's outside the window, keep the original one.

    int window = std::min ( options.centroid_window, std::min ( width, height ) );
    if ( window > 0 )
    {
        for ( Blob &blob : blobs )
        {
            int x0 = std::max ( 0, std::min ( (int) floor ( blob.x + 0.5 ) - window / 2, width - window ) );
            int y0 = std::max ( 0, std::min ( (int) floor ( blob.y + 0.5 ) - window / 2, height - window ) );
            double sum = 0.0, sumx = 0.0, sumy = 0.0;
            for ( int y = y0; y < y0 + window; y++ )
            {
                const float *row = &pixels[ (size_t) y * width ];
                for ( int x = x0; x < x0 + window; x++ )
                {
                    sum += row[x];
                    sumx += (double) row[x] * ( x - x0 );
                    sumy += (double) row[x] * ( y - y0 );
                }
            }
            double x = sumx / sum, y = sumy / sum;
            if ( sum > 0.0 && x >= 0.0 && x <= window - 1 && y >= 0.0 && y <= window - 1 )
            {
                blob.x = x0 + x;
                blob.y = y0 + y;
            }
        }
    }

    for ( const Blob &blob : blobs )
        sources.push_back ( toSource ( blob ) );
    return true;
}

// Finds sources in an image, then solves for the image's sky location using all pattern databases loaded into this Tetra3 object.
// See extractSources() for a description of (image) and (extract_options), and solveFromSources() for (options) and (results).
// If (sources) is not null, the sources found in the image are returned there, whether or not the image is solved.
// The time taken to find sources is returned in results.t_extract. Returns true if successful or false on failure.

bool Tetra3::solveFromImage ( const T3Image &image, const T3ExtractOptions &extract_options, const T3Options &options, T3Results &results, std::vector<T3Source> *sources )
{
    std::vector<T3Source> found;
    std::chrono::time_point t0_extract = std::chrono::high_resolution_clock::now();
    bool success = extractSources ( image, extract_options, found );
    std::chrono::duration<double> t_extract = std::chrono::high_resolution_clock::now() - t0_extract;

    // The solver replaces all results, so store the extraction time afterward.

    success = success && solveFromSources ( found, image.width, image.height, options, results );
    results.t_extract = t_extract.count() * 1000.0;
    if ( sources )
        *sources = found;
    return success;
}

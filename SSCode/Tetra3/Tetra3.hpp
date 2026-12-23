//  Tetra3.hpp
//  Tetra
//
//  Created by Tim DeBenedictis on 5/30/23.

#ifndef TETRA3_HPP
#define TETRA3_HPP

#include <iostream>
#include <fstream>
#include <vector>
#include <set>
#include <unordered_map>
#include <algorithm>
#include <iterator>
#include <cmath>

#include "SSMatrix.hpp"
#include "SSStar.hpp"
#include "cnpy.h"

typedef std::vector<int> T3HashCode;

#pragma pack ( push, 1 )

// Defines a catalog star in the database, used in a pattern, or for verification.
// Commented-out fields are not used in the solver, only for database generation.

struct T3Star
{
    float xyz[3];     // (ra,dec) converted to rectangular (cartesian) coordinates
    
    T3Star ( void )
    {
        xyz[0] = xyz[1] = xyz[2] = 0.0;
    }
    
    T3Star ( const SSVector &v )
    {
        xyz[0] = v.x; xyz[1] = v.y; xyz[2] = v.z;
    }
    
    T3Star ( double ra, double dec ) : T3Star ( SSVector ( SSSpherical ( ra, dec ) ) ) { }
};

// Defines a pattern of four stars in a star catalog.

struct T3Pattern
{
    uint32_t stars[4];      // zero-based indices of four stars that make up this pattern
    float   largest_edge;   // largest edge angle in patters in radians
    
    T3Pattern ( void )
    {
        stars[0] = stars[1] = stars[2] = stars[3] = 0;
        largest_edge = 0.0;
    }
    
    T3Pattern ( int i0, int i1, int i2, int i3 ) : T3Pattern()
    {
        stars[0] = i0;
        stars[1] = i1;
        stars[2] = i2;
        stars[3] = i3;
        largest_edge = 0.0;
    }

    T3Pattern ( int indices[4] ) : T3Pattern()
    {
        for ( int i = 0; i < 4; i++ )
            stars[i] = indices[i];
        largest_edge = 0.0;
    }
    
    bool empty ( void ) {
        return stars[0] == 0 && stars[1] == 0 && stars[2] == 0 && stars[3] == 0;
    }
    
    bool contains ( int index ) { return stars[0] == index || stars[1] == index || stars[2] == index || stars[3] == index; }
    bool equals ( const T3Pattern &p ) { return contains ( p.stars[0] ) && contains ( p.stars[1] ) && contains ( p.stars[2] ) && contains ( p.stars[3] ); }

    void print ( void ) { printf ( "%9u %9u %9u %9u\n", stars[0], stars[1], stars[2], stars[3] ); }
};

#pragma pack ( pop )

// Contains geometric information about a patter of four stars.
// Can be known stars in a star catalog, or sources found in an image.

struct T3PatternVectors
{
    std::vector<SSVector> vectors;    // has 4 elements, vectors to stars making the pattern
    std::vector<double> edge_angles;  // has 6 elements, angular distances between stars in patter, sorted smallest to largest, in radians
    std::vector<double> edge_ratios;  // has 5 elements, ratios of edges to largest edge

    T3PatternVectors ( void )
    {
        vectors = std::vector<SSVector> ( 4 );
        edge_angles = std::vector<double> ( 6 );
        edge_ratios = std::vector<double> ( 5 );
    }

    double largestEdge ( void ) { return edge_angles.back(); }

    void computeEdgeRatios ( void )
    {
        int edge = 0;
        for ( int i = 0; i < vectors.size(); i++ )
            for ( int j = i + 1; j < vectors.size(); j++ )
                edge_angles[edge++] = vectors[i].angularSeparation ( vectors[j] );
        
        std::sort ( edge_angles.begin(), edge_angles.end() );
        for ( int i = 0; i < edge_ratios.size(); i++ )
            edge_ratios[i] = edge_angles[i] / edge_angles.back();
    }
};

// Contains centroid information for a source found in an image.

struct T3Source
{
    float x;                // centroid horizontal (x) coordinate in image
    float y;                // centroid vertical (y) coordinate in image
    float z;                // brightness in arbitrary units, but larger is brighter; zero if unknown/undefined.

    T3Source ( void ) { x = y = z = 0.0; }
    T3Source ( float xf, float yf ) { x = xf; y = yf; z = 0.0; }
    T3Source ( float xf, float yf, float zf ) { x = xf; y = yf; z = zf; }
    
    float distance ( const T3Source &s ) { return hypot ( s.x - x, s.y - y ); }
    SSVector project ( float fov, float width, float height ) const;
    static T3Source deproject ( const SSVector &v, float fov, float width, float height );
};

// Arguments to Tetra3::solveFromSources() method.

struct T3Options
{
    float fov_estimate;             // Estimated field of view of the image in degrees, or zero if unknown.
    float fov_max_error;            // Maximum difference in field of view from the estimate allowed for a match in degrees; zero if unknown.
    float pattern_max_error;        // Maximum difference allowed in pattern for a match. If zero, use database pattern_max_error.
    int pattern_checking_stars;     // Number of sources used to create possible patterns to look up in database.
    float match_radius;             // Maximum distance to a star to be considered a match as a fraction of the image field of view.
    float match_threshold;          // Maximum allowed mismatch probability to consider a tested pattern a valid match.
    uint8_t num_threads;            // Number of parallel threads to run; if zero, run synchronously on current thread.
    bool check_all_patterns;        // If true, check all patterns in the image and return the best match, i.e. with lowest false match probability (below match_threshold)
                                    // if false, return after finding the first pattern which matches with a false-match probability below match_threshold; much faster but more likely to give false solutions.
};

// Results of an attempt to solve a set of sources.
// If unsuccessful in finding a match, zero is returned for all fields of this
// struct except prob, t_solve, and t_extract

struct T3Results
{
    float ra = 0.0f;          // Right ascension of centre of image in degrees.
    float dec = 0.0f;         // Declination of centre of image in degrees.
    float roll = 0.0f;        // Rotation of image relative to north celestial pole, negative if image is flipped/inverted.
    float fov = 0.0f;         // Calculated field of view width of the provided image in degrees
    float rmse = 0.0f;        // RMS residual of matched stars in arcseconds.
    int matches = 0;          // Number of stars in the image matched to the database.
    float prob = 1.0;         // Probability that the solution is a mismatch.
    float t_solve = 0.0f;     // Time spent searching for a match in milliseconds.
    float t_extract = 0.0f;   // Time spent extracting star centroids in milliseconds.
    SSMatrix rmat;            // Best-fit rotation matrix for transforming from image frame to RA/Dec frame. Determinant is -1 if image is flipped/inverted.
    
    // Converts (x,y) in image of dimensions (width, height) to (ra,dec) in radians, and vice-versa.
    // T3Results must be initialized; functions return true if successful or false on failure.
    
    bool imageXYtoRADec ( float x, float y, float width, float height, double &ra, double &dec );
    bool raDectoImageXY ( double ra, double dec, float width, float height, float &x, float &y );
    void setRotationMatrix ( double ra, double dec, double roll );
};

// Arguments to T3Database::generate() method. The caller must set max_fov; all other fields have usable defaults.
// The defaults for field_radius, field_spacing, and patterns_per_field were chosen using images 1.26 degrees wide.

struct T3GenerateOptions
{
    float max_fov = 0.0;                    // Widest field of view the database should solve, in degrees; must be more than 0 and less than 180.
    float min_fov = 0.0;                    // Narrowest field of view the database should solve, in degrees; zero means same as max_fov.
    float multiscale_step = 1.5;            // Largest ratio between neighboring field scales; must be greater than 1.
    int pattern_stars_per_fov = 10;         // Approximate number of stars used to make patterns in each field of view.
    int verification_stars_per_fov = 30;    // Approximate number of stars used to verify solutions in each field of view.
    float star_max_magnitude = 7.0;         // Faintest visual magnitude of stars used in the database.
    float pattern_max_error = 0.005;        // Largest edge ratio difference allowed for a pattern match; also sets number of pattern bins.
    float field_radius = 0.42;              // Radius of circles in which patterns are made, as a fraction of the field scale.
    float field_spacing = 0.3;              // Distance between circle centers, as a fraction of the field scale.
    int patterns_per_field = 5;             // Largest number of patterns made in one circle; zero means no limit.
    double epoch = 2000.0;                  // Julian year for star positions; 2000 means no proper motion is applied.
    float range_ra[2] = { 0.0, 360.0 };     // Range of J2000 right ascension (min,max) in degrees, 0 to 360; crosses 0h if min > max.
    float range_dec[2] = { -90.0, 90.0 };   // Range of J2000 declination (min,max) in degrees, -90 to +90.
};

// Sorts stars into a three-dimensional grid of cubes, for quickly finding stars near any position on the celestial sphere.
// The sphere has a radius of 1, and the grid covers coordinates from -1 to +1 on the X, Y, and Z axes. Only cubes containing
// stars use memory, so cubes can be small. The grid stores only star indices, not positions, so every search must be given
// the same vector of stars that was used to build the grid. Used by both the plate solver and the database generator.

class T3StarCubeGrid
{
private:
    double _cube_size;                                  // width of each cube, in units of the sphere's radius
    std::unordered_map<uint64_t,uint32_t> _first;       // maps cube ID to index of star most recently added to that cube
    std::vector<uint32_t> _next;                        // for each star, index of star previously added to same cube, or kNone if none

    static constexpr uint32_t kNone = 0xFFFFFFFF;       // marks the end of a cube's list of stars

    // Range of cube numbers along each axis, inclusive.

    struct Box
    {
        int64_t min[3];     // lowest cube numbers along X, Y, Z
        int64_t max[3];     // highest cube numbers along X, Y, Z
    };

    // Return the position of a star (s) stored as either a double- or single-precision vector.

    static const SSVector &position ( const SSVector &s ) { return s; }
    static SSVector position ( const T3Star &s ) { return SSVector ( s.xyz[0], s.xyz[1], s.xyz[2] ); }

    // Returns the cube number along one axis which contains the coordinate (x).
    // Limits (x) to the range -1 to +1, because cubes outside the sphere are always empty.

    int64_t cubeNumber ( double x ) const { return floor ( ( std::min ( std::max ( x, -1.0 ), 1.0 ) + 1.0 ) / _cube_size ); }

    // Combines cube numbers along the three axes (i,j,k) into a single cube ID.

    static uint64_t cubeID ( int64_t i, int64_t j, int64_t k ) { return ( (uint64_t) i << 42 ) | ( (uint64_t) j << 21 ) | (uint64_t) k; }

    // Returns the box of cubes which encloses everything within the straight-line distance (chord) of (center).

    Box getBox ( const SSVector &center, double chord ) const
    {
        return { { cubeNumber ( center.x - chord ), cubeNumber ( center.y - chord ), cubeNumber ( center.z - chord ) },
                 { cubeNumber ( center.x + chord ), cubeNumber ( center.y + chord ), cubeNumber ( center.z + chord ) } };
    }

public:

    // Creates an empty grid of cubes with the given width (cube_size), in units of the sphere's radius.
    // Searches are fastest when cubes are about as wide as the search. Cube numbers must fit in 21 bits,
    // so cubes can't be smaller than 0.00001.

    T3StarCubeGrid ( double cube_size = 2.0 / 256.0 ) { _cube_size = std::max ( cube_size, 1.0e-5 ); }

    bool empty ( void ) const { return _first.empty(); }        // returns true if grid contains no stars
    size_t numCubes ( void ) const { return _first.size(); }    // returns number of cubes which contain stars

    // Adds the star at (index) in the vector of all stars (stars). Each star must be added only once.

    template <typename Star> void add ( const std::vector<Star> &stars, uint32_t index )
    {
        if ( index >= _next.size() )
            _next.resize ( stars.size(), kNone );

        const SSVector &v = position ( stars[index] );
        auto result = _first.insert ( { cubeID ( cubeNumber ( v.x ), cubeNumber ( v.y ), cubeNumber ( v.z ) ), index } );
        if ( ! result.second )
        {
            _next[index] = result.first->second;
            result.first->second = index;
        }
    }

    // Returns the number of cubes which must be examined to find all stars
    // within the straight-line distance (chord) of the unit vector (center).

    double numSearchCubes ( const SSVector &center, double chord ) const
    {
        Box box = getBox ( center, chord );
        double n = 1.0;
        for ( int i = 0; i < 3; i++ )
            n *= box.max[i] - box.min[i] + 1;
        return n;
    }

    // Finds stars in the grid closer to the unit vector (center) than the straight-line distance (chord).
    // The vector of all stars (stars) must be the one used to build the grid.
    // Appends star indices to (found) in no particular order. If (found) is null, stops at the first star.
    // Returns true if there are any such stars, or false if none.

    template <typename Star> bool search ( const std::vector<Star> &stars, const SSVector &center, double chord, std::vector<uint32_t> *found ) const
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
                        const SSVector &v = position ( stars[index] );
                        double dx = v.x - center.x, dy = v.y - center.y, dz = v.z - center.z;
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
};

// Owns the open pattern file of an on-demand T3Database, and closes it on destruction.
// Can be moved but not copied, so that exactly one owner ever closes the file.
// Converts to and from FILE *, so it can be passed to the C standard library file functions.

struct T3File
{
    FILE *fp = NULL;    // open file, or NULL if none

    T3File ( void ) { }
    ~T3File ( void ) { if ( fp ) fclose ( fp ); }

    T3File ( const T3File &other ) = delete;
    T3File &operator = ( const T3File &other ) = delete;

    // Moving takes over the file from (other), and leaves its file pointer NULL.
    // Move assignment closes any file this object held before.

    T3File ( T3File &&other ) noexcept { std::swap ( fp, other.fp ); }
    T3File &operator = ( T3File &&other ) noexcept { T3File temp ( std::move ( other ) ); std::swap ( fp, temp.fp ); return *this; }

    // Takes ownership of file (f), which may be NULL. Does not close any file already held;
    // the caller must do that first.

    T3File &operator = ( FILE *f ) { fp = f; return *this; }
    operator FILE * ( void ) const { return fp; }
};

// Contains a Tetra3 database of patterns and stars, and associated metadata.
// Can be moved but not copied, because it may own an open pattern file.
// Patterns can be loaded into RAM (faster), or read on-demand from file (slower).
// Currently multi-threaded execution only works when the database is loaded into RAM!

struct T3Database
{
private:
    static constexpr unsigned int _MAGIC_RAND = 2654435761;
    static constexpr unsigned int _PATTERN_MULT = 2;
    
    T3File fp;                          // pattern file, NULL if patterns are loaded into RAM.
    std::vector<T3Star> stars;          // vector of stars
    T3StarCubeGrid starCubes;           // index to stars by position, for fast searches; empty unless makeStarCubeIndex() was called.
    std::vector<T3Pattern> patterns;    // vector of patterns loaded into RAM, empty if fp is valid.
    std::vector<uint32_t> patindex;     // 1-based index to valid patterns in patvec; zeros indicate empty patterns
    size_t pattern_offset = 0;          // offset to first pattern in pattern file, in bytes from start of file
    uint32_t npatterns = 0;             // number of patterns in database
    uint32_t nstars = 0;                // number of stars in database
    bool loaded = false;                // true when database has been completely and successfully loaded.
    
public:

    std::string pattern_mode = "";      // Method used to identify star patterns.
    int pattern_size = 0;               // Number of stars in each pattern.
    int pattern_bins = 0;               // Number of bins per dimension in pattern catalog.
    float pattern_max_error = 0.0;      // Maximum difference allowed in pattern for a match. Default .005.
    float max_fov = 0.0;                // Maximum angle (in degrees) between stars in the same pattern.
    float min_fov = 0.0;                // Minimum FOV considered when the catalogue density is trimmed to size.
    std::string star_catalog = "";      // Name of star catalog used to generate the database.
    int pattern_stars_per_fov = 0;      // Number of stars used for pattern matching in each region of size 'max_fov'. Default 10.
    int verification_stars_per_fov = 0; // Number of stars used for verification of the solution in each region of size 'max_fov'. Default 30.
    float star_max_magnitude = 0.0;     // Dimmest apparent magnitude of stars in database. Default 7.
    bool simplify_pattern = false;      // If set to true, the patterns generated have maximum size of FOV/2 from the centre star, and will be generated much faster.
                                        // If set to false (the default) the maximum separation of all stars in the pattern is FOV.
    float range_ra[2] = { 0.0 };        // only stars within the given right ascension range (min_ra, max_ra) in degrees (0 to 360) will be kept in the database.
    float range_dec[2] = { 0.0 };       // only stars within the give declination range (min_dec, max_dec) in degrees (-90 to 90)will be kept in the database.

    T3Database ( void ) { };
    T3Database ( const T3Database &other ) = delete;
    T3Database &operator = ( const T3Database &other ) = delete;
    T3Database ( T3Database &&other ) noexcept = default;
    T3Database &operator = ( T3Database &&other ) noexcept = default;
    
    void newPatterns ( size_t max_patterns );
    void addPattern ( const T3Pattern &p );
    void addStar ( const T3Star &s ) { stars.push_back ( s ); starCubes = T3StarCubeGrid(); }
    
    size_t numPatterns ( void );
    size_t numStars ( void ) { return stars.size(); }
    
    T3Pattern getPattern ( size_t i );
    T3Star getStar ( size_t i ) { return stars[i]; }
    uint32_t keyToIndex(std::vector<int> key, uint32_t bin_factor);
    std::vector<T3Pattern> getAtIndex ( uint32_t index );
    void insertAtIndex ( const T3Pattern &p, uint32_t index );

    bool loadFromNumPy ( const std::string &path );
    void optimize ( void );
    bool loadOptimized ( const std::string &path, bool loadPatterns = false );
    bool saveOptimized ( const std::string &path );
    bool isLoaded ( void ) { return loaded; }
    void combineDatabase ( const T3Database &other );
    bool generate ( const std::vector<SSStar> &stars, const T3GenerateOptions &options );
    
    T3PatternVectors getStarPatternVectors ( const T3Pattern &pattern );
    size_t getStarPatternVectors ( const std::vector<T3Pattern> &patterns, std::vector<T3PatternVectors> &pattern_vectors );
    
    size_t makeStarCubeIndex ( void );
    std::vector<SSVector> getNearbyStarVectors ( const SSVector &vector, double radius );
};

// The main Tetra3 class which contains routines for loading the database
// and solving an image from a set of sources found in it.

class Tetra3
{
private:
    std::vector<T3Database> dbs;    // Array of multiple pattern and star databases.

    std::vector<SSVector> computeVectors ( const std::vector<T3Source> &sources, float fov, float width, float height );
    std::vector<T3Pattern> generatePatternsFromCentroids ( const std::vector<T3Source> &sources, int pattern_size );
    SSMatrix findRotationMatrix ( const std::vector<SSVector> &image_vectors, const std::vector<SSVector> &catalog_vectors );
    std::vector<SSVector> getNearbyStarVectors ( T3Database &db, const SSVector &vector, double radius );

public:
    
    Tetra3 ( void ) { };
    
    bool loadDatabase ( const std::string &path ) { dbs.push_back ( T3Database() ); return dbs.back().loadFromNumPy( path ); }
    bool loadOptimizedDatabase ( const std::string &path, bool loadPatterns = false ) { dbs.push_back ( T3Database() ); return dbs.back().loadOptimized ( path, loadPatterns ); }
    int numDatabases ( void ) { return dbs.size(); }
    T3Database &getDatabase ( int i ) { return dbs[i]; }
    
    bool solveFromSources ( T3Database &db, const std::vector<T3Source> &sources, float width, float height, const T3Options &options, T3Results &results );
    bool solveFromSources ( const std::vector<T3Source> &sources, float width, float height, const T3Options &options, T3Results &results );
};

#endif // TETRA3_HPP

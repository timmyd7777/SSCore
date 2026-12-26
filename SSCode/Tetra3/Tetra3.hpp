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

typedef std::vector<int> T3HashCode;

#pragma pack ( push, 1 )

// Defines a catalog star in the database, used in a pattern, or for verification.
// Magnitude is not used in the solver, only for database generation.

struct T3Star
{
    float xyz[3];     // (ra,dec) converted to rectangular (cartesian) coordinates
    float mag;        // visual magnitude; infinite if unknown
    
    T3Star ( void )
    {
        xyz[0] = xyz[1] = xyz[2] = 0.0;
        mag = INFINITY;
    }
    
    T3Star ( const SSVector &v, float m = INFINITY )
    {
        xyz[0] = v.x; xyz[1] = v.y; xyz[2] = v.z;
        mag = m;
    }
    
    T3Star ( double ra, double dec, float m = INFINITY ) : T3Star ( SSVector ( SSSpherical ( ra, dec ) ), m ) { }
    
    SSVector toVector ( void ) const { return SSVector ( xyz[0], xyz[1], xyz[2] ); }    // returns star's position as a double-precision vector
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

// Contains the position, brightness, and shape of a light source found in an image.
// The solver only uses the position (x,y), but needs sources sorted by (sum) from brightest to faintest.
// Tetra3::extractSources() fills in all members. They are zero if unknown, as for sources loaded from a centroid file.
// Position, area, and variances are always in pixels of the original image, even if it was downsampled to find sources.

struct T3Source
{
    float x = 0.0f;             // centroid horizontal (x) coordinate in image, in pixels
    float y = 0.0f;             // centroid vertical (y) coordinate in image, in pixels
    float sum = 0.0f;           // total brightness: sum of values of all pixels in the source, minus background; larger sum is brighter.
    int area = 0;               // number of pixels in the source
    float xx = 0.0f;            // brightness-weighted variance of pixel positions in x, in square pixels
    float yy = 0.0f;            // brightness-weighted variance of pixel positions in y, in square pixels
    float xy = 0.0f;            // brightness-weighted covariance of pixel positions in x and y, in square pixels

    T3Source ( void ) { }
    T3Source ( float xf, float yf ) { x = xf; y = yf; }
    T3Source ( float xf, float yf, float sumf ) { x = xf; y = yf; sum = sumf; }
    
    float distance ( const T3Source &s ) { return hypot ( s.x - x, s.y - y ); }
    SSVector project ( float fov, float width, float height ) const;
    static T3Source deproject ( const SSVector &v, float fov, float width, float height );

    float majorAxis ( void ) const;     // semi-major axis of source, in pixels
    float minorAxis ( void ) const;     // semi-minor axis of source, in pixels
    float axisRatio ( void ) const;     // major axis / minor axis: 1 is circular, larger is longer, very large is a straight line; zero for a single pixel
    float orientation ( void ) const;   // angle from +x axis toward +y axis (down) to major axis, in radians from -pi/2 to +pi/2
};

// Describes an image in memory for Tetra3::extractSources(). Does not own or copy the pixels.
// Rows start at the top of the image, pixels in each row start at the left, and color channels are interleaved.
// All pixels are converted to 32-bit floating point, which keeps about 7 significant digits. That can lose detail in
// 32-bit integer and 64-bit images if background pixel values are more than about 100,000 times larger than the noise.

enum T3PixelType
{
    kPixelUInt8 = 8,      // unsigned 8-bit integer
    kPixelUInt16 = 16,    // unsigned 16-bit integer
    kPixelUInt32 = 32,    // unsigned 32-bit integer
    kPixelInt8 = -8,      // signed 8-bit integer
    kPixelInt16 = -16,    // signed 16-bit integer
    kPixelInt32 = -32,    // signed 32-bit integer
    kPixelFloat32 = 320,  // 32-bit floating point
    kPixelFloat64 = 640   // 64-bit floating point
};

struct T3Image
{
    const void *pixels = nullptr;               // first pixel in top row of image
    int width = 0;                              // image width in pixels
    int height = 0;                             // image height in pixels
    int channels = 1;                           // 1 = gray, 2 = gray + alpha, 3 = RGB, 4 = RGBA; alpha is ignored
    T3PixelType type = kPixelUInt8;             // data type of each channel; all use native byte order
    size_t row_bytes = 0;                       // bytes from start of one row to the next; zero means no padding between rows
};

// Ways to calculate the image background, which is subtracted before looking for sources.
// Local modes use a square box around each pixel, T3ExtractOptions::filter_size pixels wide.

enum T3Background
{
    kBackgroundNone = 0,           // don't subtract anything
    kBackgroundLocalMean = 1,      // mean of box around each pixel
    kBackgroundLocalMedian = 2,    // median of box around each pixel; NOT IMPLEMENTED YET
    kBackgroundGlobalMean = 3,     // mean of entire image
    kBackgroundGlobalMedian = 4    // median of entire image
};

// Ways to calculate the image noise, from the image with background subtracted.
// Median modes use the median absolute value, multiplied by 1.48 to estimate the standard deviation.
// Note: median absolute value is median ( | x | ), which is median absolute deviation (MAD) around zero, i.e. mad ( ..., 0.0f )

enum T3Noise
{
    kNoiseLocalRMS = 0,       // root-mean-square of box around each pixel
    kNoiseLocalMedian = 1,    // median absolute value of box around each pixel; NOT IMPLEMENTED YET
    kNoiseGlobalRMS = 2,      // root-mean-square of entire image
    kNoiseGlobalMedian = 3    // median absolute value of entire image
};

// Arguments to Tetra3::extractSources() method. Defaults are the same as in tetra3.py.
// Crop sizes and offsets, and source areas, are in original image pixels.
// smooth_size, filter_size, and centroid_window are in downsampled image pixels.

struct T3ExtractOptions
{
    T3Background background = kBackgroundLocalMean;     // how to calculate the background
    T3Noise noise = kNoiseGlobalRMS;                    // how to calculate the noise
    int smooth_size = 0;            // first replace each pixel with mean of a box this many pixels wide; must be odd, or zero for no smoothing
                                    // 3 finds fainter stars, and helps keep trailed stars as one blob, but makes sources slightly wider
    int filter_size = 25;           // width of box used by local background and noise modes, in pixels; must be odd
    float sigma = 3.0;              // sources must be brighter than background by this many times the noise
    float threshold = 0.0;          // sources must be brighter than background by this pixel value; if zero, use sigma and noise instead
    bool binary_open = true;        // if true, remove bright spots too small to contain a 3x3 pixel cross, like hot pixels and noise
    int min_area = 0;               // reject sources with fewer pixels than this; zero means no limit
    int max_area = 0;               // reject sources with more pixels than this; zero means no limit
    float min_sum = 0.0;            // reject sources with total brightness less than this; zero means no limit
    float max_sum = 0.0;            // reject sources with total brightness more than this; zero means no limit
    float max_axis_ratio = 0.0;     // reject sources with major/minor axis ratio more than this; zero means no limit
    int max_returned = 0;           // return at most this many sources, brightest first; zero means no limit
    int centroid_window = 0;        // if more than zero, recalculate centroids using all pixels in a square box this many pixels wide
    int crop_width = 0;             // width of part of image to search, in pixels; zero means entire width
    int crop_height = 0;            // height of part of image to search, in pixels; zero means entire height
    int crop_offset_x = 0;          // center of part of image to search, in pixels right of image center
    int crop_offset_y = 0;          // center of part of image to search, in pixels below image center
    int downsample = 1;             // sum squares of this many pixels on each side into one, after cropping; 1 means don't downsample
};

// Arguments to T3Database::generate() method. The caller must set max_fov; all other fields have usable defaults.
// The defaults for field_radius, field_spacing, and patterns_per_field were chosen using images 1.26 degrees wide.

struct T3GenerateOptions
{
    float max_fov = 0.0;                    // Widest field of view the database should solve, in degrees; must be more than 0 and less than 180.
    float min_fov = 0.0;                    // Narrowest field of view the database should solve, in degrees; zero means same as max_fov.
    float multiscale_step = 1.5;            // Largest ratio between neighboring field scales; must be greater than 1.
    int pattern_stars_per_fov = 20;         // Approximate number of stars used to make patterns in each field of view.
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

// Sorts stars into a 3D cubic grid, for quickly finding stars near any position on the celestial sphere.
// The sphere has a radius of 1, so the grid covers XYZ coordinates from -1 to +1. Only cubes containing
// stars use memory, so cubes can be small. The grid stores only star indices, not positions, so search()
// must get the same vector of stars that was used to build the grid.
// Used by both the plate solver and the database generator.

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

    int64_t cubeNumber ( double x ) const;
    static uint64_t cubeID ( int64_t i, int64_t j, int64_t k );
    Box getBox ( const SSVector &center, double chord ) const;

public:

    T3StarCubeGrid ( double cube_size = 2.0 / 256.0 );

    bool empty ( void ) const;
    size_t numCubes ( void ) const;
    double numSearchCubes ( const SSVector &center, double chord ) const;

    void add ( const std::vector<T3Star> &stars, uint32_t index );
    bool search ( const std::vector<T3Star> &stars, const SSVector &center, double chord, std::vector<uint32_t> *found ) const;
};

// Contains a Tetra3 database of patterns and stars, and associated metadata.

struct T3Database
{
private:
    static constexpr unsigned int _MAGIC_RAND = 2654435761;
    static constexpr unsigned int _PATTERN_MULT = 2;
    
    std::vector<T3Star> stars;          // vector of stars
    T3StarCubeGrid starCubes;           // index to stars by position, for fast searches; made by makeStarCubeIndex(), cleared by addStar().
    std::vector<T3Pattern> patterns;    // vector of patterns
    std::vector<uint32_t> patindex;     // 1-based index to valid patterns in patvec; zeros indicate empty patterns
    bool loaded = false;                // true when database has been completely and successfully loaded.
    
    size_t makeStarCubeIndex ( void );

public:

    int pattern_size = 0;               // Number of stars in each pattern.
    int pattern_bins = 0;               // Number of bins per dimension in pattern catalog.
    float pattern_max_error = 0.0;      // Maximum difference allowed in pattern for a match. Default .005.
    float max_fov = 0.0;                // Maximum angle (in degrees) between stars in the same pattern.
    float min_fov = 0.0;                // Minimum FOV considered when the catalogue density is trimmed to size.
    int pattern_stars_per_fov = 0;      // Number of stars used for pattern matching in each region of size 'max_fov'. Default 20.
    int verification_stars_per_fov = 0; // Number of stars used for verification of the solution in each region of size 'max_fov'. Default 30.
    float star_max_magnitude = 0.0;     // Dimmest apparent magnitude of stars in database. Default 7.
    double epoch = 0.0;                 // Julian year of star positions, including proper motion; zero if unknown.
    float range_ra[2] = { 0.0 };        // only stars within the given right ascension range (min_ra, max_ra) in degrees (0 to 360) will be kept in the database.
    float range_dec[2] = { 0.0 };       // only stars within the give declination range (min_dec, max_dec) in degrees (-90 to 90)will be kept in the database.

    T3Database ( void ) { };
    
    void newPatterns ( size_t max_patterns );
    void addPattern ( const T3Pattern &p );
    void addStar ( const T3Star &s ) { stars.push_back ( s ); starCubes = T3StarCubeGrid(); }
    
    size_t numPatterns ( void ) { return patterns.size(); }
    size_t numStars ( void ) { return stars.size(); }
    
    T3Pattern getPattern ( size_t i );
    T3Star getStar ( size_t i ) { return stars[i]; }
    uint32_t keyToIndex(std::vector<int> key, uint32_t bin_factor);
    std::vector<T3Pattern> getAtIndex ( uint32_t index );
    void insertAtIndex ( const T3Pattern &p, uint32_t index );

    bool loadOptimized ( const std::string &path );
    bool saveOptimized ( const std::string &path );
    bool isLoaded ( void ) { return loaded; }
    void combineDatabase ( const T3Database &other );
    bool generate ( const std::vector<SSStar> &stars, const T3GenerateOptions &options );
    
    T3PatternVectors getStarPatternVectors ( const T3Pattern &pattern );
    size_t getStarPatternVectors ( const std::vector<T3Pattern> &patterns, std::vector<T3PatternVectors> &pattern_vectors );
    
    std::vector<SSVector> getNearbyStarVectors ( const SSVector &vector, double radius );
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
    
    bool loadOptimizedDatabase ( const std::string &path ) { dbs.push_back ( T3Database() ); return dbs.back().loadOptimized ( path ); }
    int numDatabases ( void ) { return dbs.size(); }
    T3Database &getDatabase ( int i ) { return dbs[i]; }
    
    static bool extractSources ( const T3Image &image, const T3ExtractOptions &options, std::vector<T3Source> &sources );
    bool solveFromImage ( const T3Image &image, const T3ExtractOptions &extract_options, const T3Options &options, T3Results &results, std::vector<T3Source> *sources = nullptr );

    bool solveFromSources ( T3Database &db, const std::vector<T3Source> &sources, float width, float height, const T3Options &options, T3Results &results );
    bool solveFromSources ( const std::vector<T3Source> &sources, float width, float height, const T3Options &options, T3Results &results );
};

#endif // TETRA3_HPP

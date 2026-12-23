//  SSTetraTest.cpp
//
//  Created by Tim DeBenedictis on 11/24/23.
//  Copyright © 2023 Southern Stars. All rights reserved.
//
// This test program takes two command-line arguments:
// 1) the path to the pattern database in .npz format, located in SSCore/SSData/Stars/Tetra3.npz
// 2) the path to a CSV-format star catalog, located in SSCore/SSData/Stars/Brightest.csv
// The second is optional; if absent, the pattern database generator is not tested.
// The expected console output is as follows:
//
// Loaded Tetra3 database with 116537 patterns and 6043 stars
// Solved 66 sources in 6.94012 ms.
// R.A.: 15 41 55.30
// Dec.: +30 05 15.0
// FoV:  23.7801 deg
// Roll: 289.212 deg
//
// Regression tests follow, each printing one line starting with PASS or FAIL.
// The program returns zero if all tests pass. It writes, then deletes, a temporary
// database file (SSTetraTest.tmp) in the current directory.

#include <bitset>
#include "SSMatrix.hpp"
#include "SSStar.hpp"
#include "Tetra3.hpp"

// (x,y) coordinates sources extracted from test image IMG_2023-08-16-20-38-05.png

static const vector<T3Source> sources =
{
    { 422.2053, 1023.395 },
    { 281.8795, 717.26306 },
    { 16.997013, 397.85364 },
    { 301.96262, 257.07523 },
    { 257.723, 130.81393 },
    { 51.945026, 1246.7628 },
    { 553.97327, 1059.6846 },
    { 686.87354, 589.4739 },
    { 520.88165, 200.29431 },
    { 47.36175, 48.079197 },
    { 638.39435, 228.18639 },
    { 238.14902, 572.54694 },
    { 133.90385, 1207.5717 },
    { 601.55334, 665.07666 },
    { 391.38275, 362.40567 },
    { 3.9298568, 711.7092 },
    { 509.51547, 761.1291 },
    { 252.37495, 671.2923 },
    { 66.05293, 745.0243 },
    { 527.5116, 1050.9066 },
    { 414.95157, 680.3477 },
    { 180.20613, 1091.7495 },
    { 309.05966, 385.49396 },
    { 363.34433, 902.1853 },
    { 693.9221, 459.2104 },
    { 492.25372, 421.7162 },
    { 111.76887, 577.5644 },
    { 136.35097, 1166.6543 },
    { 231.51476, 630.458 },
    { 298.34338, 909.7004 },
    { 685.6176, 854.58813 },
    { 626.6023, 264.4852 },
    { 548.761, 589.7871 },
    { 494.89798, 317.44052 },
    { 407.7845, 749.5002 },
    { 175.77464, 1.3097101 },
    { 625.3755, 588.4812 },
    { 716.32, 778.4647 },
    { 512.4454, 687.7868 },
    { 498.4067, 531.715 },
    { 55.375015, 651.53796 },
    { 556.0732, 484.23492 },
    { 316.3822, 940.83386 },
    { 620.3483, 151.55928 },
    { 253.4568, 778.41846 },
    { 483.61166, 728.68823 },
    { 29.697231, 754.6336 },
    { 413.4434, 495.5556 },
    { 301.53394, 898.5347 },
    { 662.64374, 355.62747 },
    { 692.6906, 443.37155 },
    { 668.5518, 650.63855 },
    { 262.32025, 1267.565 },
    { 396.4324, 775.4081 },
    { 229.59746, 892.5005 },
    { 446.70026, 223.4975 },
    { 148.49733, 889.2969 },
    { 513.2085, 478.54318 },
    { 368.49814, 670.64166 },
    { 319.41254, 1032.5724 },
    { 679.5646, 1158.5579 },
    { 104.49749, 194.53372 },
    { 337.4633, 1038.56 },
    { 33.50009, 79.44353 },
    { 92.609924, 481.57355 },
    { 382.47665, 981.4335 }
};

// Size of test image in pixels

static const float kImageWidth = 720.0;
static const float kImageHeight = 1280.0;

// Expected center and width of test image in degrees, and largest allowed differences from them, also in degrees.

static const double kExpectedRA = 235.4804;
static const double kExpectedDec = 30.0842;
static const double kExpectedFoV = 23.78;
static const double kMaxPositionError = 0.1;
static const double kMaxFoVError = 0.1;

// Checks solver output (results) for the test image against its expected position and field of view.
// The test is described by (name), and (solved) is the value returned by the solver.
// Prints a one-line summary and returns true if the solution is correct, or false if not.

static bool checkResults ( const string &name, bool solved, const T3Results &results )
{
    double error = radtodeg ( SSAngularSeparation ( degtorad ( results.ra ), degtorad ( results.dec ), degtorad ( kExpectedRA ), degtorad ( kExpectedDec ) ) );
    bool passed = solved && error < kMaxPositionError && fabs ( results.fov - kExpectedFoV ) < kMaxFoVError;
    cout << ( passed ? "PASS: " : "FAIL: " ) << name;
    if ( solved )
        cout << ": " << error << " deg from expected position, FoV " << results.fov << " deg, " << results.t_solve << " ms";
    else
        cout << ": not solved";
    cout << endl;
    return passed;
}

// Loads two native databases from file (path), then solves the test image using solver options (opts)
// with the first one. Loading the second must not affect the first.
// Returns true if successful or false on failure.

static bool testTwoDatabases ( const string &path, const T3Options &opts )
{
    Tetra3 t3;
    if ( ! t3.loadOptimizedDatabase ( path ) || ! t3.loadOptimizedDatabase ( path ) )
    {
        cout << "FAIL: can't load native database from " << path << endl;
        return false;
    }

    T3Results results;
    bool solved = t3.solveFromSources ( t3.getDatabase ( 0 ), sources, kImageWidth, kImageHeight, opts, results );
    return checkResults ( "first of two native databases", solved, results );
}

// Solves the test image with solver options (opts), but with an unknown field of view,
// using all databases loaded in (t3). Returns true if successful or false on failure.

static bool testUnknownFoV ( Tetra3 &t3, T3Options opts )
{
    opts.fov_estimate = 0.0;
    opts.fov_max_error = 0.0;

    T3Results results;
    bool solved = t3.solveFromSources ( sources, kImageWidth, kImageHeight, opts, results );
    return checkResults ( "unknown field of view", solved, results );
}

// Prints the outcome (passed) of the test described by (name), and returns that outcome.

static bool report ( const string &name, bool passed )
{
    cout << ( passed ? "PASS: " : "FAIL: " ) << name << endl;
    return passed;
}

// Generates a wide-field database from catalog stars (stars) for fields 10 to 90 degrees wide, saves it to a temporary
// file (path), then reloads it, and solves the test image using solver options (opts).
// The generator must also replace the previous contents of a database.
// Returns true if successful or false on failure.

static bool testGenerator ( const vector<SSStar> &stars, const string &path, const T3Options &opts )
{
    T3GenerateOptions gopts;
    gopts.max_fov = 90.0;
    gopts.min_fov = 10.0;

    T3Database db;
    if ( ! report ( "generate wide-field database", db.generate ( stars, gopts ) && db.saveOptimized ( path ) ) )
        return false;
    
    size_t npatterns = db.numPatterns(), nstars = db.numStars();
    cout << "Generated " << npatterns << " patterns and " << nstars << " stars\n";

    Tetra3 t3;
    T3Results results;
    bool solved = t3.loadOptimizedDatabase ( path ) && t3.solveFromSources ( sources, kImageWidth, kImageHeight, opts, results );
    bool passed = checkResults ( "generated database", solved, results );
    
    // Generate again into the loaded database. This must give the same result.
    
    T3Database &reused = t3.getDatabase ( 0 );
    bool same = reused.generate ( stars, gopts ) && reused.numPatterns() == npatterns && reused.numStars() == nstars;
    passed = report ( "generate again into loaded database", same ) && passed;
    
    // Failing to generate must leave the database empty.
    
    T3GenerateOptions badopts;
    bool empty = ! reused.generate ( stars, badopts ) && reused.numPatterns() == 0 && reused.numStars() == 0 && ! reused.isLoaded();
    passed = report ( "invalid options leave database empty", empty ) && passed;

    return passed;
}

// Tests that searches with a star cube grid find exactly the same stars as brute-force searches, for the catalog
// stars (stars), at various radii and positions. Includes positions on the axes, which are at the edges of cubes.
// Tests both the grid itself, and a database with a star cube index.
// Returns true if successful or false on failure.

static bool testStarCubeGrid ( const vector<SSStar> &stars )
{
    // Make identical databases with and without an index. Making the index twice must not add stars twice.

    vector<T3Star> t3stars;
    T3Database plain, indexed;
    T3StarCubeGrid grid ( 0.05 );
    for ( const SSStar &star : stars )
    {
        t3stars.push_back ( T3Star ( star.getFundamentalPosition() ) );
        plain.addStar ( t3stars.back() );
        indexed.addStar ( t3stars.back() );
    }
    for ( size_t i = 0; i < t3stars.size(); i++ )
        grid.add ( t3stars, i );
    indexed.makeStarCubeIndex();
    indexed.makeStarCubeIndex();

    // Search around both ends of each axis, and points spread over the whole sky.

    vector<SSVector> centers = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    for ( int i = 0; i < 100; i++ )
        centers.push_back ( SSVector ( SSSpherical ( i * 2.4, asin ( ( i - 49.5 ) / 50.0 ), 1.0 ) ) );

    bool same = true;
    for ( double radius : { 0.2, 1.0, 5.0, 20.0, 90.0, 180.0 } )   // degrees
        for ( SSVector &center : centers )
        {
            double chord = 2.0 * sin ( degtorad ( radius ) / 2.0 );
            vector<uint32_t> expected, found;
            for ( size_t i = 0; i < t3stars.size(); i++ )
            {
                SSVector d = t3stars[i].toVector() - center;
                if ( d * d < chord * chord )
                    expected.push_back ( i );
            }
            bool any = grid.search ( t3stars, center, chord, &found );
            sort ( found.begin(), found.end() );
            same = same && found == expected && any == ! expected.empty() && any == grid.search ( t3stars, center, chord, nullptr );

            vector<SSVector> v1 = plain.getNearbyStarVectors ( center, degtorad ( radius ) );
            vector<SSVector> v2 = indexed.getNearbyStarVectors ( center, degtorad ( radius ) );
            same = same && v1.size() == v2.size();
            for ( size_t i = 0; same && i < v1.size(); i++ )
                same = v1[i] == v2[i];
        }

    return report ( "star cube grid finds same stars as brute force", same );
}

// Generates a database from the brightest stars in the catalog (stars) with no limit on patterns per circle,
// then compares its pattern count with a brute-force count of all sets of four stars which fit in any one circle.
// Returns true if the counts are the same, or false if not.

static bool testUnlimitedPatterns ( const vector<SSStar> &stars )
{
    T3GenerateOptions gopts;
    gopts.max_fov = 60.0;
    gopts.star_max_magnitude = 3.0;
    gopts.patterns_per_field = 0;
    
    T3Database db;
    db.generate ( stars, gopts );

    // Choose pattern stars, brightest first, by comparing each star to all stars already chosen.

    vector<SSStar> bright;
    for ( const SSStar &star : stars )
        if ( star.getVMagnitude() <= gopts.star_max_magnitude )
            bright.push_back ( star );
    stable_sort ( bright.begin(), bright.end(), [] ( const SSStar &a, const SSStar &b ) { return a.getVMagnitude() < b.getVMagnitude(); } );
    
    vector<SSVector> chosen;
    double separation = degtorad ( 0.6 * gopts.max_fov / sqrt ( gopts.pattern_stars_per_fov ) );
    for ( const SSStar &star : bright )
    {
        SSVector position = star.getFundamentalPosition();
        bool keep = true;
        for ( SSVector &other : chosen )
            keep = keep && position.angularSeparation ( other ) >= separation;
        if ( keep )
            chosen.push_back ( position );
    }
    
    // Find which circles contain each star.

    const int kMaxCircles = 256;
    int ncircles = ceil ( 41253.0 / pow ( gopts.max_fov * gopts.field_spacing, 2.0 ) );
    if ( ncircles > kMaxCircles )
        return report ( "too many circles for brute-force count", false );

    vector<bitset<kMaxCircles>> circles ( chosen.size() );
    for ( int i = 0; i < ncircles; i++ )
    {
        SSVector center ( SSSpherical ( i * 2.399963229728653, asin ( 1.0 - 2.0 * ( i + 0.5 ) / ncircles ), 1.0 ) );
        for ( size_t j = 0; j < chosen.size(); j++ )
            circles[j][i] = center.angularSeparation ( chosen[j] ) < degtorad ( gopts.max_fov * gopts.field_radius );
    }
    
    // Count sets of four stars which have at least one circle in common.

    size_t count = 0;
    for ( size_t i = 0; i < chosen.size(); i++ )
        for ( size_t j = i + 1; j < chosen.size(); j++ )
            for ( size_t k = j + 1; k < chosen.size(); k++ )
                for ( size_t l = k + 1; l < chosen.size(); l++ )
                    if ( ( circles[i] & circles[j] & circles[k] & circles[l] ).any() )
                        count++;
    
    return report ( "unlimited patterns: generated " + to_string ( db.numPatterns() ) + ", brute force " + to_string ( count ), count > 0 && db.numPatterns() == count );
}

// Tests that the generator applies right ascension and declination limits, including an RA range which crosses 0h,
// and proper motion, using catalog stars (stars). Also tests that a database's stars and metadata are the same
// after saving it to a temporary file (path) and reloading it. Returns true if successful or false on failure.

static bool testRangeAndEpoch ( const vector<SSStar> &stars, const string &path )
{
    // Every star must be inside the limits.
    
    T3GenerateOptions gopts;
    gopts.max_fov = 20.0;
    gopts.range_ra[0] = 330.0;
    gopts.range_ra[1] = 30.0;
    gopts.range_dec[0] = -20.0;
    gopts.range_dec[1] = 40.0;
    gopts.epoch = 2025.5;
    
    T3Database db;
    bool inside = db.generate ( stars, gopts ), before = false, after = false;
    for ( size_t i = 0; i < db.numStars(); i++ )
    {
        T3Star star = db.getStar ( i );
        double ra = radtodeg ( atan2 ( star.xyz[1], star.xyz[0] ) ), dec = radtodeg ( asin ( star.xyz[2] ) );
        inside = inside && fabs ( ra ) < 30.001 && dec > -20.001 && dec < 40.001;
        before = before || ra < 0.0;
        after = after || ra > 0.0;
    }
    bool passed = report ( "RA range crossing 0h, and Dec range", inside && before && after );

    // Save and reload database. All metadata must be the same, as must all stars, which are sorted by magnitude.

    T3Database db2;
    bool same = db.saveOptimized ( path ) && db2.loadOptimized ( path );
    same = same && db2.numPatterns() == db.numPatterns() && db2.numStars() == db.numStars();
    same = same && db2.pattern_size == db.pattern_size && db2.pattern_bins == db.pattern_bins && db2.pattern_max_error == db.pattern_max_error;
    same = same && db2.max_fov == gopts.max_fov && db2.min_fov == db.min_fov && db2.star_max_magnitude == gopts.star_max_magnitude;
    same = same && db2.pattern_stars_per_fov == gopts.pattern_stars_per_fov && db2.verification_stars_per_fov == gopts.verification_stars_per_fov;
    same = same && db2.epoch == gopts.epoch && equal ( gopts.range_ra, gopts.range_ra + 2, db2.range_ra ) && equal ( gopts.range_dec, gopts.range_dec + 2, db2.range_dec );
    for ( size_t i = 0; same && i < db.numStars(); i++ )
    {
        T3Star s1 = db.getStar ( i ), s2 = db2.getStar ( i );
        same = equal ( s1.xyz, s1.xyz + 3, s2.xyz ) && s1.mag == s2.mag && s2.mag <= gopts.star_max_magnitude;
        same = same && ( i == 0 || s2.mag >= db2.getStar ( i - 1 ).mag );
    }
    passed = report ( "stars and metadata same after saving and reloading", same ) && passed;

    // Make four stars near the vernal equinox; the brightest moves north by 0.001 radian per year.
    
    vector<SSStar> moving ( 4 );
    for ( int i = 0; i < 4; i++ )
    {
        moving[i].setFundamentalMotion ( SSSpherical ( 0.1 * ( i % 2 ), 0.1 * ( i / 2 ), INFINITY ), SSSpherical ( 0.0, i == 0 ? 0.001 : 0.0, INFINITY ) );
        moving[i].setVMagnitude ( i );
    }
    
    T3GenerateOptions mopts;
    mopts.max_fov = 20.0;
    mopts.epoch = 2010.0;
    bool moved = db.generate ( moving, mopts ) && fabs ( db.getStar ( 0 ).xyz[2] - 0.01 ) < 1.0e-5;
    mopts.epoch = 2000.0;
    moved = moved && db.generate ( moving, mopts ) && db.getStar ( 0 ).xyz[2] == 0.0;
    return report ( "proper motion", moved ) && passed;
}

int main ( int argc, const char *argv[] )
{
    Tetra3 t3 = Tetra3();
    if ( ! t3.loadDatabase ( argv[1] ) )
    {
        cout << "Can't load Tetra3 database from " << argv[1] << endl;
        return -1;
    }
    
    T3Database &t3db = t3.getDatabase ( 0 );
    cout << "Loaded Tetra3 database with " << t3db.numPatterns() << " patterns and " << t3db.numStars() << " stars\n";

    
    // Initialize solver options
    
    T3Options opts;
    opts.fov_estimate = 24.0;
    opts.fov_max_error = 1.0;
    opts.match_radius = 0.01;
    opts.match_threshold = 1.0e-6;
    opts.num_threads = 0;
    opts.pattern_checking_stars = 20;
    opts.pattern_max_error = 0.0;
    opts.check_all_patterns = false;
    
    // solve image
    
    T3Results results;
    if ( ! t3.solveFromSources ( sources, kImageWidth, kImageHeight, opts, results ) )
    {
        cout << "Failed to solve " << sources.size() << " sources in " << results.t_solve << " ms!\n";
        return -2;
    }
    
    cout << "Solved " << sources.size() << " sources in " << results.t_solve << " ms.\n";
    cout << "R.A.: " << SSHourMinSec ( results.ra / 15.0 ).toString() << endl;
    cout << "Dec.: " << SSDegMinSec ( results.dec ).toString() << endl;
    cout << "FoV:  " << results.fov << " deg\n";
    cout << "Roll: " << results.roll << " deg\n";

    // Save the database in native format to a temporary file, then test solving from that file,
    // and solving with an unknown field of view.

    const string tempPath = "SSTetraTest.tmp";
    bool passed = checkResults ( "NumPy database", true, results );
    if ( t3db.saveOptimized ( tempPath ) )
        passed = testTwoDatabases ( tempPath, opts ) && passed;
    else
    {
        cout << "FAIL: can't save native database to " << tempPath << endl;
        passed = false;
    }
    passed = testUnknownFoV ( t3, opts ) && passed;

    // Test pattern database generator if we have a star catalog.
    
    if ( argc > 2 )
    {
        SSObjectVec objects;
        vector<SSStar> stars;
        SSImportObjectsFromCSV ( argv[2], objects );
        for ( size_t i = 0; i < objects.size(); i++ )
            if ( SSGetStarPtr ( objects[i] ) )
                stars.push_back ( *SSGetStarPtr ( objects[i] ) );
        
        cout << "Imported " << stars.size() << " stars from " << argv[2] << endl;
        passed = testGenerator ( stars, tempPath, opts ) && passed;
        passed = testStarCubeGrid ( stars ) && passed;
        passed = testUnlimitedPatterns ( stars ) && passed;
        passed = testRangeAndEpoch ( stars, tempPath ) && passed;
    }
    else
        cout << "No star catalog; skipped database generator tests.\n";

    remove ( tempPath.c_str() );

    return passed ? 0 : -3;
}

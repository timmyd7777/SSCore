//  SSTetraTest.cpp
//
//  Created by Tim DeBenedictis on 11/24/23.
//  Copyright © 2023 Southern Stars. All rights reserved.
//
// This program tests the Tetra3 plate solver and pattern database generator, by solving a list of
// star positions from a test image, first with an estimated field of view, then with an unknown one.
// It takes two command-line arguments, like SSTest:
// 1) the path to the SSData directory
// 2) the path to the output directory
//
// If the output directory contains a pattern database file named Tetra3.dat, the program uses it.
// If not, or if that file is not in the current format, the program generates Tetra3.dat from the
// star catalog Stars/Brightest.csv in the SSData directory. To test the generator again, delete Tetra3.dat.
//
// The expected console output is as follows. The first two lines appear only when generating the database.
//
// Imported 9092 stars from ../../SSData/Stars/Brightest.csv
// Generated Tetra3 database ./Tetra3.dat
// Using Tetra3 database with 37861 patterns and 6307 stars
// Solved 66 sources with estimated field of view in 0.130208 ms.
// R.A.: 15 41 55.11
// Dec.: +30 04 59.1
// FoV:  23.7964 deg
// Roll: 289.213 deg
// Solved 66 sources with unknown field of view in 74.9693 ms.
// R.A.: 15 41 55.11
// Dec.: +30 04 59.1
// FoV:  23.7963 deg
// Roll: 289.213 deg
//
// The program returns zero if successful, or a nonzero value on failure.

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

// Generates a pattern database (db) for fields of view from 10 to 90 degrees wide, from the stars in a
// CSV-format star catalog file (csvPath), then saves the database in native format to another file (dbPath).
// Returns true if successful or false on failure.

static bool generateDatabase ( const string &csvPath, const string &dbPath, T3Database &db )
{
    // Import star catalog, and copy stars into a vector.
    
    SSObjectVec objects;
    if ( SSImportObjectsFromCSV ( csvPath, objects ) < 1 )
    {
        cout << "Can't import stars from " << csvPath << endl;
        return false;
    }
    
    vector<SSStar> stars;
    for ( size_t i = 0; i < objects.size(); i++ )
        if ( SSGetStarPtr ( objects[i] ) )
            stars.push_back ( *SSGetStarPtr ( objects[i] ) );
    cout << "Imported " << stars.size() << " stars from " << csvPath << endl;
    
    // Generate and save database.

    T3GenerateOptions options;
    options.max_fov = 90.0;
    options.min_fov = 10.0;
    if ( ! db.generate ( stars, options ) )
    {
        cout << "Can't generate Tetra3 database\n";
        return false;
    }
    
    if ( ! db.saveOptimized ( dbPath ) )
    {
        cout << "Can't save Tetra3 database to " << dbPath << endl;
        return false;
    }
    
    cout << "Generated Tetra3 database " << dbPath << endl;
    return true;
}

// Prints the solver's output (results) for the test image. The solver's field of view input
// is described by (fov), and (solved) is the value the solver returned.

static void printResults ( const string &fov, bool solved, const T3Results &results )
{
    if ( ! solved )
    {
        cout << "Failed to solve " << sources.size() << " sources with " << fov << " field of view!\n";
        return;
    }
    
    cout << "Solved " << sources.size() << " sources with " << fov << " field of view in " << results.t_solve << " ms.\n";
    cout << "R.A.: " << SSHourMinSec ( results.ra / 15.0 ).toString() << endl;
    cout << "Dec.: " << SSDegMinSec ( results.dec ).toString() << endl;
    cout << "FoV:  " << results.fov << " deg\n";
    cout << "Roll: " << results.roll << " deg\n";
}

int main ( int argc, const char *argv[] )
{
    if ( argc < 3 )
    {
        cout << "Usage: SSTetraTest <inpath> <outpath>" << endl;
        cout << "inpath: path to SSData directory" << endl;
        cout << "outpath: path to output directory" << endl;
        return -1;
    }
    
    // Load database, or generate it if there isn't one we can load. If loading fails,
    // the Tetra3 object still contains an empty database, which we generate into.
    
    string csvPath = string ( argv[1] ) + "/Stars/Brightest.csv";
    string dbPath = string ( argv[2] ) + "/Tetra3.dat";
    Tetra3 t3;
    if ( ! t3.loadOptimizedDatabase ( dbPath ) && ! generateDatabase ( csvPath, dbPath, t3.getDatabase ( 0 ) ) )
        return -2;
    
    T3Database &db = t3.getDatabase ( 0 );
    cout << "Using Tetra3 database with " << db.numPatterns() << " patterns and " << db.numStars() << " stars\n";
    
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
    
    // Solve image with a good estimate of its field of view.
    
    T3Results results;
    bool solved = t3.solveFromSources ( sources, kImageWidth, kImageHeight, opts, results );
    printResults ( "estimated", solved, results );
    if ( ! solved )
        return -3;
    
    // Solve image again with an unknown field of view.
    // Both solutions must have nearly the same center.
    
    opts.fov_estimate = 0.0;
    opts.fov_max_error = 0.0;
    
    T3Results results2;
    solved = t3.solveFromSources ( sources, kImageWidth, kImageHeight, opts, results2 );
    printResults ( "unknown", solved, results2 );
    if ( ! solved )
        return -4;
    
    double error = radtodeg ( SSAngularSeparation ( degtorad ( results.ra ), degtorad ( results.dec ), degtorad ( results2.ra ), degtorad ( results2.dec ) ) );
    if ( error > 0.1 )
    {
        cout << "Solutions differ by " << error << " deg!\n";
        return -5;
    }

    return 0;
}

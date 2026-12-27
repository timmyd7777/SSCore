SSCore
======

**SSCore** is Southern Stars' astronomical core code, data, and telescope control library. It contains routines for astronomical calculations like time conversion, coordinate transformation, orbital mechanics, lunar and planetary position computation. It also contains functions for importing, storing, and combining data from a variety of astronomical catalogs. SSCore now includes code for controlling common amateur astronomical telescope mounts from Meade, Celestron, SkyWatcher, and Orion! The world's largest telescope manufacturer, [Celestron](https://www.celestron.com/), has commercially licensed SSCore for use with its products.

SSCore is written in highly portable, modern C++.  It has been tested on MacOS, iOS, Android, Linux, Windows, and web browsers, via [Emscripten](https://emscripten.org).  It uses common STL types and language features (string, vector, map; operator overloading) and stack-based memory management wherever possible to produce compact, highly efficient, optimized code.

This repository also includes simple test programs which serve as examples of how to use the API. Build environments for MacOS, iOS, Android, Windows, Linux, and Emscripten are included. The iOS version includes a plain C wrapper for the C++ classes which makes them useable from Swift. The Android version contains Java wrappers and JNI code which allows the C++ classes to be called from either a Java- or Kotlin-based Android environment.

For an example of what you can build with SSCore, see [Nanoverse](https://southernstars.com/nanoverse/), Southern Stars' app for animated 3D sky simulation and telescope control. The web version runs in any modern browser at:

[https://southernstars.com/nanoverse/](https://southernstars.com/nanoverse/)

License
-------

SSCore is Copyright © 2020 Southern Stars Group, LLC. All rights reserved.  Southern Stars grants you a license to use the SSCore code for any personal, private, research, or other **non-commercial** purpose.

If you wish to include any part of the SSCore code in a commercial product, please contact Southern Stars Group, LLC (timd@southernstars.com) for a commercial license.

SSCode
------

This directory contains the source code.  Here's an overview of the C++ classes inside the SSCode directory:

- **_SSAngle:_** Classes for converting angular values from radians to degress/hours, minutes, seconds; and vice-versa.
- **_SSConstellation:_** This subclass of SSObject stores information for constellations and asterisms, including the official IAU constellation names, abbreviations, boundaries; and shape/figure data.
- **_SSContour:_** This struct represents the outline of a bright or dark nebula on the celestial sphere as a closed polygon, with the identifiers of the objects it outlines, and an enclosing circle. Includes functions to import contours from CSV files and map deep sky object identifiers to contours.
- **_SSCoordinates:_** This class converts rectangular and spherical coordinates between different astronomical reference frames (fundamental/ICRS, equatorial, ecliptic, galactic, local horizon) at a particular time and geographic location. It also handles precession, nutation, aberration, refraction, and other coordinate-related issues; and is used in ephemeris computation. Includes new expressions for precession, valid for +/- 200,000 years from the present time!
- **_SSEvent:_** This class computes times and circumstances of astronomical events like object rising/transit/setting, satellite passes, moon phases, conjuctions, oppositions, etc.
- **_SSFeature:_** This subclass of SSObject represents planetary surface features as listed in the Gazetteer of Planetary Nomenclature. A subclass SSCity stores additional information for populated locations on Earth's surface from GeoNames.Org.
- **_SSHTM:_** Implements the [Heirarchal Triangular Mesh](http://www.skyserver.org/HTM/Old_default.aspx) scheme for subdividing the sky recursively into trianglar regions, and storing/loading objects in those regions, including loading from asynchronous background threads.
- **_SSIdentifier:_** This class represents object identifiers used in a wide variety of astronomical catalogs with a unified system of 64-bit integers, and contains methods for converting identifiers from string representations ("HR 7001", "NGC 1976", etc.) to 64-bit integers and vice-versa.
- **_SSJPLDEphemeris:_** This class reads JPL's binary DE43x amd 44x series of ephemeris files and computes very fast, sub-arcsecond-accurate lunar and planetary positions from them.
- **_SSPSEphemeris:_** Implements Paul Schlyter's planetary and lunar ephemeris, described [here](http://stjarnhimlen.se/comp/ppcomp.html). This is the simplest way to compute planetary/lunar positions with an accuracy of 1-2 arc minutes; SSCore can use it as a fallback when the JPL DE ephemeris is not available. See note on VSOP2013 below.
- **_SSMatrix:_** Represents a 3x3 matrix, with routines for performing matrix and vector-matrix arithmetic.
- **_SSMoonEphemeris:_** Computes positions for the major moons of Mars, Jupiter, Saturn, Uranus, Neptune, and Pluto. For Earth's Moon, use SSJPLDEphemeris or SSPSEphemeris.
- **_SSMount:_** This class implements communication with common amateur telescope mount controllers over serial port and TCP/IP sockets. Supported protocols include Meade LX-200/Autostar, Celestron NexStar, and SkyWatcher/Orion SynScan. 
- **_SSMountModel:_** This class is a C++ wrapper around the multi-star telescope mount alignment model code originally developed by [Project Pluto](http://www.projectpluto.com). 
- **_SSObject:_** Base class for all types of celestial objects (stars, planets, constellations, etc.) Also includes SSObjectArray, a class for storing a collection of objects and saving/loading them from CSV files, with built-in memory management.
- **_SSOrbit:_** This class stores Keplerian orbital elements, computes position/velocity at a given time from them, and vice-versa.
- **_SSPlanet:_** This subclass of SSObject represents all solar system objects (not just planets, but also moons, asteroids, comets, satellites, etc.)  Includes methods for computing solar system object positions, velocities, magnitudes, sizes, and rotational parameters.
- **_SSSerial:_** This class contains routines for low-level serial (RS-232) communication on MacOS, Windows, and Linux. Currently not supported on iOS or Android. 
- **_SSSocket:_** This class implements basic IPv4 and IPv6 network TCP and UDP socket communication. TCP server sockets are supported, but SSL is not supported. Includes a class for making basic HTTP 1.1 client requests and obtaining location from IP address. 
- **_SSStar:_** This subclass of SSObject represents all objects outside the solar system, including stars, star clusters, nebulae, and galaxies. SSStar has special subclasses for double and variable stars, and for deep sky objects.  Includes utility methods for stellar magnitude computations (absolute <-> apparent magnitude, etc.), Moffat-function stellar image profiles, and spectral type properties. 
- **_SSTime:_** Classes for converting between Julian Dates and calendar dates/times; and between civil (UTC) and dynamic time (TDT).
- **_SSTLE:_** Routines for reading satellite orbital elements in both TLE (Two/Three-Line Element, with Alpha-5 support) and OMM (Orbit Mean-Elements Message) CSV format, and computing satellite position/velocity from them using the SGP, SGP4, and SDP4 orbit models; and vice-versa.
- **_SSTour:_** Builds an observing schedule for a set of celestial objects on a specific night from a given location. It finds dusk and dawn, determines when each object meets its minimum altitude, and schedules observations according to their requested durations.
- **_SSUtilities:_** A few useful string manipulation, angle conversion, and other utility functions that are not present in standard C++11.
- **_SSVector:_** Classes for converting points between spherical and rectangular coordinates, and for performing vector arithmetic operations.
- **_SSView:_** Represents a rectangular field of view of a part of the celestial sphere. Converts converts 3D positions on the celestrial sphere to 2D coordinates in the field of view (and vice versa) using a variety of map projections. Useful for astrometry, or rendering the sky onto a flat image or computer screen.

**VSOP2013 and ELPMPP02**

The **VSOP2013** folder contains C++ code for two classes which implement the [VSOP2013 planetary ephemeris](ftp://ftp.imcce.fr/pub/ephem/planets/vsop2013) and [ELPMPP02 lunar ephemeris](ftp://cyrano-se.obspm.fr/pub/2_lunar_solutions/2_elpmpp02/). These classes can use the original VSOP/ELP ephemeris series data files for full precision. They also contain truncated versions of these ephemeris series, embedded directly in the C++ code. These truncated, embedded versions are up to 100x smaller and faster than the original series, yet provide sub-arcsecond agreement with the full-precision series across their entire timespan, from the years -4000 to +8000.

By default, these classes are compiled to use the embedded series. You can strip out the embedded series by setting `#define VSOP2013_EMBED_SERIES 0` and `#define ELPMPP02_EMBED_SERIES 0` at the top of VSOP2013.hpp and ELPMPP02.hpp, then recompiling. This will make your compiled code several MB smaller. But then you will need to download the VSOP2013 and ELPMPP02 series files, and read them at runtime, to get valid computations.

JPL's DE ephemeris files are much faster than VSOP/ELP, but also much bulkier. JPL DE431 requires a 2.3 GB file to cover the same 12,000-year timespan of VSOP2013. So, by default, SSCore uses DE438 for planetary computations from 1950 to 2050; and uses VSOP/ELP outside those years.  

You can build a version of SSCore without any dependency on VSOP2013 or ELPMPP02. Just remove those source files, then `#define USE_VSOP_ELP 0` at the top of SSPlanet.cpp. The resulting code will use JPL DE438 when available, and fall back to Paul Schlyter's (fast, but not terribly accurate) formulae when DE438 is not available. You can also direct SSCore to use (or not to use) VSOP/ELP at runtime with SSPlanet::useVSOPELP().

**Tetra3 Plate Solver**

This work is a C++ implementation of the [ESA Tetra3](https://github.com/esa/tetra3) lost-in-space algorithm, derived from the original python. This translation includes the solver, a pattern database generator, and the source extractor. Performance-wise, this C++ implementation is roughly 6-10x faster than the original python code, running on the same hardware.

The original [Tetra algorithm](https://digitalcommons.usu.edu/cgi/viewcontent.cgi?article=3655&context=smallsat) was developed by Julian Brown et. al. at MIT. The [code repository](https://github.com/brownj4/Tetra) developed by the original authors contains a C version, but that does not compile or run correctly.

Instead, I used Gustav Pettersson's [python3 version](https://github.com/esa/tetra3) as a starting point. It can create much larger databases, and Gustav provides excellent support.

The matrix singular value decomposition implementation came from [svdfit.c](https://www.ngs.noaa.gov/gps-toolbox/sp3intrp/svdfit.c), part of a NOAA [GPS Toolbox](https://www.ngs.noaa.gov/gps-toolbox/sp3intrp/). That implementation is a slightly modified version of the svdcmp() routine from the time-honored [Numerical Recipes in C](http://www.nrbook.com/) by W.H. Press, et. al. 

The C++ implementation of the binomial cumulative distribution function at the top of `Tetra3.cpp` may have been written by [ChatGPT](https://chat.openai.com).

The **SSCode/Tetra3** directory contains the python code (`tetra3.py`) from which this C++ implementation was derived. The latest official `tetra3.py` has diverged from this since I began the C++ implementation, and I modified the python to read Southern Stars CSV-formatted star catalogs (as present in the **SSData** folder).

The C++ code cannot read pattern databases made by `tetra3.py`. Instead, use `T3Database::generate()` to make a pattern database from a vector of `SSStar`, then call `saveOptimized()` to save it in our native format. This selects pattern database stars the same way Gustav's original python does, but makes only a few patterns from the brightest stars in each of many overlapping circles on the sky (instead of every combination of neighboring stars). This makes much smaller databases.

`Tetra3::extractSources()` finds stars in an image in memory, and returns their centroids, brightness, and shape, brightest first. `Tetra3::solveFromImage()` does that, then solves the image. Both take a `T3Image`, which describes grayscale or color pixels of any common integer or floating point type. The code does not read image files. `T3ExtractOptions` holds the settings used to extract light sources from the image; the defaults are the same as in our `tetra3.py`. The local median background and noise modes are not implemented yet. For trailed or faint stars, try `smooth_size = 3` with `pattern_checking_stars = 30`.

**Coding Style Standards**

I comment copiously, especially function/method parameters and struct/class members. I use lots of whitespace, avoid TABs, and indent using four whitespaces. My braces use ANSI/ISO/BSD style, **_not_** K&R style. I start private member variable names with underscores. Raw pointer variable names start with p. Constants start with k.

Other general rules: functions should only have one return. Never use gotos. Split up functions longer than a page. Use polymorphism and avoid downcasting. Every rule has exceptions.

SSData
------

**SSData** is a collection of data on well-known astronomical objects, compiled and carefully vetted from a variety of modern astronomical catalogs and data sources.  It includes:

- **_Solar System Objects:_** the major planets, dwarf planets (including Pluto!) and their natural satellites, with orbital and physical characteristics from [JPL Solar System Dynamics.](https://ssd.jpl.nasa.gov). Also current asteroid and comet data from the [Minor Planet Center](https://www.minorplanetcenter.net/iau/mpc.html), a selection of satellite TLE files from [CelesTrak](http://www.celestrak.com) and [N2YO](https://www.n2yo.com), and JPL's latest planetary and lunar [ephemeris](https://ssd.jpl.nasa.gov/?planet_eph_export).
- **_Stars:_** the brightest and nearest stars, compiled from NASA's [SKY2000 Master Star Catalog](https://ui.adsabs.harvard.edu/abs/2015yCat.5145....0M/abstract), Hipparcos, [GAIA DR-3](https://www.cosmos.esa.int/web/gaia/dr3), and other sources; with official IAU [star names](http://www.pas.rochester.edu/~emamajek/WGSN/).
- **_Deep Sky Objects:_** the Messier and Caldwell objects, with data from Wolfgang Steinicke's [Revised NGC and IC](http://www.klima-luft.de/steinicke/ngcic/ngcic_e.htm) catalogs, and enhanced using data from a few other sources.
- **_Constellations:_** the 88 IAU-sanctioned constellations, including official IAU [boundary](https://watcheroftheskies.net/constellations/boundaries.html) and [shape](http://mkweb.bcgsc.ca/constellations/) data.

These files are mostly CSV-formatted text.  They can easily be imported into a spreadsheet or edited manually.  SSCore contains routines for reading and writing them as well.

SSTest
------

This directory contains a test program (SSTest.cpp), which hopefully serves as an example of how to use the C++ classes in the SSCode directory.  It also contains build environments for MacOS, iOS, Android, Windows, Linux, and Emscripten.  Building and running instructions for each platform follow.

- **_Android:_** open the **SSTest/Android** project with Android Studio 3.6 or later.  You will also need the Android [NDK](https://developer.android.com/ndk) r20 or later to compile the C++ code. Wait a minute for Gradle sync to complete. Then from the **Build** menu, select **Make Project.** After build completes, go to the **Run** menu and select **Debug 'sstest'**.
- **_MacOS:_** open **SSTest.xcodeproj** in the MacOS directory with Xcode 10 or later. From Xcode's **Product** menu, select **Run**. NOTE: by default, Xcode places the SSTest executable under `~/Library/Developer/Xcode/DerivedData`, so SSTest won't know where to find the `SSData` folder.  To fix this, from Xcode's **File** menu, select **Project Settings...**, then change **Derived Data** to **Project-relative Location** (DerivedData). This puts the `DerivedData` folder, which contains the SSTest executable, into the `SSTest/MacOS` folder adjacent to `SSData`.
- **_iOS:_** open **SSTest.xcodeproj** in the iOS directory with Xcode 10 or later. From Xcode's **Product** menu, select **Run**.  This will launch a test program in the iPhone Simulator.  There is no GUI, just text output which shows how to call the SSCore C++ classes from Swift using a plain-C wrapper (see `ContentView.swift`)
- **_Linux:_** cd to the `Linux` directory; then type `make`.  After build completes, type `./sstest ../../SSData .` The final . tells the `sstest` executable to place file output into the current directory.
- **_Windows:_** open **SSTest.sln** in Visual Studio 2017 or later. From Visual Studio's **Build** menu, select **Build Solution**.  Then from the **Debug** menu, select **Start Debugging** (or **Start Without Debugging** if you have selected a Release configuration.)  The Visual Studio project supports both x86 and x64 builds.
- **_Emscripten:_** cd to the `Emscripten` directory; then type `make run`. You will need to install the [Emscripten build tools](https://emscripten.org/docs/getting_started/downloads.html) version 2.0.8 or later beforehand!  Note, output files from the test run will not be persisted after the test executable quits.

**SSMountTest** is a simple test program for the SSMount telescope mount communication class, and its underlying SSSerial/SSSocket classes. SSMountTest can be compiled for MacOS, Windows, and Linux using the SSTest project (or Makefile) in the respective SSTeast directories for those platforms. SSMountTest.cpp does not build on iOS or Android, but the SSMount class works with socket communication on those mobile platforms.

**SSTetraTest** is a test program for the C++ Tetra3 plate solver. It can be compiled for MacOS, Windows, and Linux. The Tetra3 test executable takes two command-line arguments: the path to the `SSData` directory, and the path to an output directory. It solves star positions from a test image using the pattern database `Tetra3.dat` in the output directory. If there is no such file, the test program generates one from `SSData/Stars/Brightest.csv`. The test program first solves a set of built-in sources previously extracted from an image, first with a known image angular width, then an unknown width. Then the test program extracts stars from two PNG images in the `SSTest` directory and solves them. Those test images were converted from original TIFFs in the [ESA Tetra3](https://github.com/esa/tetra3) repository to PNG, under the Apache License 2.0. The test program reads them with Sean Barrett's public-domain [stb_image](https://github.com/nothings/stb). The C++ Tetra3 code compiles and runs on iOS and Android, but this test program does not yet support mobile platforms. 

Version History
---------------

- **Version 1.0** - 12 Apr 2020: Initial public release.  
- **Version 1.1** - 12 May 2020: Added VSOP2013, ELPMPP02, SSMoonEphemeris, many fixes.  
- **Version 1.2** - 12 Aug 2020: Added SSView and SSHTM. Added rotational elements and planetographic coordinates to SSPlanet. Added magnitude utilities and Moffat functions to SSStar.  
- **Version 1.3** - 24 Nov 2020: Added SSFeature. Numerous fixes to other classes as a result of work on Nanoverse project.  
- **Version 1.5** - 21 Mar 2021: Added Jewish, Moslem, Indian calendars. Handle time zones with IANA names and daylight saving time. More robust angle and time parsing. Handle orbit computations over unlimited date ranges. Fix multi-threading issues; other misc. bug fixes.  
- **Version 1.6** - 25 Apr 2021: Added star spectral properties API. Add indexing and extensible file formats to SSHTM. Add filters to SKY2000, NGCIC, CSV import/export. Add geocentric velocity calculation, star and planet apparent motion calculations. Updated solar system and nearby star data. Misc. bug fixes. 
- **Version 1.7** - 05 Jun 2021: Added color index, rotation period, albedo, taxonomy to SSPlanet; added JPL DASTCOM file import; added Tycho and Tycho-2 star catalog import. Compute binary star separation and position. Import General Catalog of Variable Stars, Washington Double Star catalog. SSHTM can now be sublcassed. Misc. bug fixes. 
- **Version 1.8** - 21 Sep 2022: Added SSSerial, SSSocket, and SSMount for serial and socket-based communication with common amateur telescope mount controllers from Meade, Celestron, SkyWatcher, and Orion. 
- **Version 1.81** - 6 Oct 2022: Added IPv6 support to SSSocket. Added SSHTTP for basic HTTP 1.1 requests. Added SSSyntaMount subclass of SSMount for direct communication with Synta/SkyWatcher mounts. 
- **Version 1.9** - 27 Nov 2023: Added Tetra3 plate solver, test program, and pattern database. Added SSMountModel. Added code for importing GAIA DR3 and 10-pc sample. Misc warnings cleanup and minor fixes. 
- **Version 2.0** - 29 Jul 2026: Updated solar system moon data to include all 461 (!!) known moons. Added dwarf planets. Updated JPL DE438 planetary ephemeris to DE442.  Updated deep sky data with Steinicke's 2026NGC-IC. Added Charles Turner's Milky Way outlines and bright nebula contours. Revised CSV formats for stars, deep sky, and solar system objects. Cleaned up test program. 
- **Version 2.01** - 2 Aug 2026: Added support for the [Alpha-5](https://www.space-track.org/documentation#tle-alpha5) extension to TLE format, and [Celestrak](https://celestrak.org/NORAD/documentation/gp-data-formats.php) OMM CSV format.
- **Version 2.1** - 8 Aug 2026: Added consolidated Satellites.csv file with data for all ~34K satellites from CelesTrak and N2YO data, magnitudes from McCants and SCORE, and amateur radio data from Mineo Wakita (Je9PEL).
- **Version 2.11** - 18 Aug 2026: Added Comets.csv and Asteroids-13.csv file with data for ~4200 comets and ~20000 asteroids to H mag 13 from JPL and the MPC. Reorganized asteroid and comet data; added CSV column headers.
- **Version 2.2** - 25 Nov 2026: Added GCAT satellite data; corrected penumbra calculation and ellipsoidal planet surface visibility; added JUPOS GRS longitude 1964-2027 CSV data; fixed HTM region multithreaded loading and memory leak. Tetra3 plate solver accepts multiple databases and has slightly improved accuracy; add SSCoordinates airmass calculation.
- **Version 2.3** - 15 Dec 2026: Added SSTour for generating an observing schedule customized for a particular night and location, and SSTime::getLocalNoon(). Added SSContour for reading nebula contours. Added Melotte, Cederblad, and Trumpler catalog identifiers; fixed Sh2 and other identifier parsing bugs; added more NGC/IC object names. Improved WDS double star matching; fixed Fomalhaut in nearby-star data. Fixed Windows file path handling.
- **Version 2.4** - in progress: Fixed many telescope connection bugs. Celestron AUX mounts can connect over a serial port using pass-through mode on a NexStar+ hand controller. Synta Direct mounts now use the mount alignment model.  Synta Direct and Celestron AUX mounts now track at the sidereal rate, and make two-leg GoTos that absorb gear backlash. SSSerial::listPorts() now returns port descriptions, and no longer opens the ports. Fixed closing, reopening, and configuring serial ports on Windows. IANA time zones and daylight saving time now work correctly on Windows. Added a pattern database generator to the Tetra3 plate solver, which makes much smaller databases than the original python version. Tetra3 databases are now always loaded into RAM, and store star magnitudes, epoch, and RA/Dec range; removed support for python .npz databases. A Tetra3 object now holds only one database, which can solve a wide range of fields of view; removed support for loading multiple databases. Added a source extractor, which finds stars in images and measures their brightness and shape. Fixed solving with an unknown field of view. Calendar conversion routines now roundtrip correctly to/from JD over 30K year range around J2000.

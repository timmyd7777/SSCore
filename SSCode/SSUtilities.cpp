// SSUtilities.cpp
// SSCore
//
// Created by Tim DeBenedictis on 3/23/20.
// Copyright © 2020 Southern Stars. All rights reserved.

#include <cstdarg>
#include <string.h>
#include <stdlib.h>
#include <limits.h>
#include <time.h>

#ifdef _MSC_VER
#include <windows.h>
#include <direct.h>
#include <icu.h>                    // ICU, built into Windows 10 version 1903 and later
#pragma comment(lib, "icu.lib")
#else
#include <sys/stat.h>
#include <sys/time.h>
#include <dirent.h>
#include <errno.h>
#include <glob.h>
#include <unistd.h>
#endif

#include "SSUtilities.hpp"

// Returns path to current working directory as a string

#ifdef _MSC_VER

string getcwd ( void )
{
    char path[_MAX_PATH] = { 0 };
    _getcwd ( path, _MAX_PATH );
    return string ( path );
}

bool setcwd ( const string &dir )
{
    return _chdir ( dir.c_str() ) == 0;
}

#define S_ISDIR(st_mode) ( st_mode & _S_IFDIR )
#define S_ISREG(st_mode) ( st_mode & _S_IFREG )
#define S_ISLNK(st_mode) ( st_mode & 0 )   // _stat() function does not work with symlinks on Windows; see https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/stat-functions?view=msvc-170

#else

string getcwd(void)
{
    char path[PATH_MAX] = { 0 };
    return ( getcwd ( path, PATH_MAX ) == NULL ? "" : string ( path ) );
}

bool setcwd ( const string &dir )
{
    return chdir ( dir.c_str() ) == 0;
}

#endif

bool isdir ( const string &path )
{
    struct stat st;
    return stat ( path.c_str(), &st ) == 0 && S_ISDIR ( st.st_mode );
}

bool isfile ( const string &path )
{
    struct stat st;
    return stat ( path.c_str(), &st ) == 0 && S_ISREG ( st.st_mode );
}

bool islink ( const string &path )
{
    struct stat st;
    return stat ( path.c_str(), &st ) == 0 && S_ISLNK ( st.st_mode );
}

// Reads into a C++ string (line) from a C FILE pointer (file) opened for reading in binary mode.
// Handles lines endings in LF (Unix/Mac), CRLF (Windows), or CR (Classic MacOS). In all cases,
// dicards line ending characters. Returns true if successful or false on failure (end-of-file, etc.)

bool fgetline ( FILE *file, string &line )
{
    line = "";
    char c = 0;

    while ( true )
    {
        if ( fread ( &c, 1, 1, file ) != 1 )
            return line.empty() ? false : true;
        
        if ( c == '\n' )
            return true;

        if ( c == '\r' )
        {
            if ( fread ( &c, 1, 1, file ) == 1 && c != '\n' )
                fseek ( file, -1, SEEK_CUR );
            return true;
        }
        
        line += c;
    }
}

// Returns a C++ string which has leading and trailing whitespace
// trimmed from the input string (does not modify input string).

string trim ( string str )
{
    auto start = str.find_first_not_of ( " \t\r\n" );
    auto end = str.find_last_not_of ( " \t\r\n" );

    if ( start == string::npos )
        return string ( "" );
    else
        return str.substr ( start, ( end - start ) + 1 );
}

// Returns C++ string constructed from printf()-style input arguments.

string formstr ( const char *fmt, ... )
{
    char buf[1024] = { 0 };

    va_list args;
    va_start ( args, fmt );
    vsnprintf ( buf, sizeof buf, fmt, args );
    va_end ( args );

    return string ( buf );
}

// Robust string comparison function. Returns an integer less than zero if str1 is less than str2;
// zero if str1 equals str2; or an integer greater than zero if str1 equals str2. If n > 0, only
// the first n characters are compared. Performs a case-sensitive comparison if casesens is true;
// performs a case insensitive comparison otherwise.

int compare ( const string &str1, const string &str2, size_t n, bool casesens )
{
    if ( casesens )
    {
        if ( n > 0 )
            return strncmp ( str1.c_str(), str2.c_str(), n );
        else
            return strcmp ( str1.c_str(), str2.c_str() );
    }
    else
    {
#ifdef _MSC_VER
        if ( n > 0 )
            return _strnicmp ( str1.c_str(), str2.c_str(), n );
        else
            return _stricmp ( str1.c_str(), str2.c_str() );
#else
        if ( n > 0 )
            return strncasecmp ( str1.c_str(), str2.c_str(), n );
        else
            return strcasecmp ( str1.c_str(), str2.c_str() );
#endif
    }
}

// Returns a string converted to lower case. Does not modify the input string.

string toLower ( const string &str )
{
    string lower;
    for ( char c : str )
        lower.push_back ( tolower ( c ) );
    return lower;
}

// Returns a string converted to upper case. Does not modify the input string.

string toUpper ( const string &str )
{
    string upper;
    for ( char c : str )
        upper.push_back ( toupper ( c ) );
    return upper;
}

// Tests whether a string contains only numeric characters (digits, '-', '+', '.').
// Returns false for empty strings.

bool isNumeric ( const string &str )
{
    for ( auto it = str.begin(); it != str.end(); it++ )
        if ( ! ( isascii(*it) && ( *it == '-' || *it == '+' || *it == '.' || isdigit ( *it ) ) ) )
            return false;
    
    return str.empty() ? false : true;
}

// Tests whether a string (str) ends with another string (suffix)
// Adapted from https://stackoverflow.com/questions/874134/find-out-if-string-ends-with-another-string-in-c

bool endsWith ( const string &str, const string &suffix )
{
    return str.size() >= suffix.size() && str.compare ( str.size() - suffix.size(), suffix.size(), suffix ) == 0;
}

// Tests whether a string (str) starts with another string (prefix)
// Adapted from https://stackoverflow.com/questions/874134/find-out-if-string-ends-with-another-string-in-c

bool startsWith ( const string& str, const string &prefix )
{
    return str.size() >= prefix.size() && str.compare ( 0, prefix.size(), prefix ) == 0;
}

void replaceAll ( string& str, const std::string& from, const std::string& to)
{
    if ( from.empty() )
        return;
    size_t start_pos = 0;
    while ( ( start_pos = str.find ( from, start_pos ) ) != string::npos )
    {
        str.replace ( start_pos, from.length(), to );
        start_pos += to.length();
    }
}

// Tests whether a string (haystack) contains another string (needle).
// If case sensitivity matters, pass true for (casesens).

bool contains ( const string &haystack, const string &needle, bool casesens ) {
    if ( casesens )
        return haystack.find ( needle ) != string::npos;
    else
        return toUpper ( haystack ).find ( toUpper ( needle ) ) != string::npos;
}

// Given a file path string reference, returns the filename component (after the last slash).
// Both forward slashes and Windows backslashes are treated as directory separators.
// If the path contains no slash, the path is assumed to be a filename and is returned verbatim.

string getFileName ( const string &path )
{
    size_t slash = path.find_last_of ( "/\\" );
    if ( slash == string::npos )
        return path;
    else
        return path.substr ( slash + 1, string::npos );
}

// Given a file path string and a file type extension (".jpg", ".png", ".tif", etc.)
// returns file path changed to that extension. Input path string is not modified.

string setFileExt ( const string &path, const string &ext )
{
    size_t dot = path.rfind ( "." );
    if ( dot == string::npos )
        return path + ext;
    else
        return path.substr ( 0, dot ) + ext;
}

// Returns file type extension (".jpg", ".png", ".tif", etc.) from a file path.

string getFileExt ( const string &path )
{
    size_t dot = path.find_last_of ( '.' );
    if ( dot == string::npos )
        return "";
    else
        return path.substr ( dot, string::npos );
}

// Given a file path string and a vector of file extension strings,
// returns true if the file path ends with any of the extensions or false otherwise.
// File path is internally converted to lower case so extensions must be lowercase.

bool hasFileExt ( const string &path, const vector<string> &exts )
{
    string lowerPath = toLower ( path );
    for ( const std::string &ext : exts )
        if ( endsWith ( lowerPath, ext ) )
            return true;
    
    return false;
}

// Appends file name (name) to an input directory path (path).
// Adds a directory separator between them unless (path) already ends with one.
// The separator is "\" on Windows and "/" elsewhere.
// If (path) is empty, returns (name) unchanged.
// If (name) is empty, returns (path) with trailing separator.
// Returns appended path string; input path is not modified.

string appendPath ( const string &path, const string &name )
{
    string outPath = path; 	// Windows paths often mix both "/" and "\"
    if ( ! outPath.empty() && outPath.back() != '/' && outPath.back() != '\\' )
    {
#ifdef _MSC_VER
        outPath += "\\";
#else
        outPath += "/";
#endif
    }
    outPath += name;
    return outPath;
}

// Lists names of all contents in a directory (dirPath), except the "." and ".." entries.
// Content names are returned in the vector of string (contentPaths), sorted alphabetically.
// Returns zero if successful or nonzero error code on failure.

#ifdef _MSC_VER

int listDirectory ( const string &dirPath, vector<string> &contentPaths, bool prefixPath )
{
    HANDLE hFind;
    WIN32_FIND_DATA fileData;

    hFind = FindFirstFile ( appendPath ( dirPath, "*" ).c_str(), &fileData );
    if ( hFind == INVALID_HANDLE_VALUE )
        return -2;

    do
    {
        if ( strcmp ( fileData.cFileName, "." ) == 0 || strcmp ( fileData.cFileName, ".." ) == 0 )
            continue;

        contentPaths.push_back ( prefixPath ? appendPath ( dirPath, fileData.cFileName ) : fileData.cFileName );
    }
    while ( FindNextFile ( hFind, &fileData ) );
    FindClose ( hFind );

    sort ( contentPaths.begin(), contentPaths.end() );
    return 0;
}

#else

int listDirectory ( const string &dirPath, vector<string> &contentPaths, bool prefixPath )
{
    DIR *dir = opendir ( dirPath.c_str() );
    if ( dir == NULL )
        return -2;

    while ( true )
    {
        struct dirent *entry = readdir ( dir );
        if ( entry == NULL )
            break;

        if ( strcmp ( entry->d_name, "." ) == 0 || strcmp ( entry->d_name, ".." ) == 0 || strcmp ( entry->d_name, ".DS_Store") == 0 )
            continue;

        contentPaths.push_back ( prefixPath ? appendPath ( dirPath, entry->d_name ) : entry->d_name );
    }

    sort ( contentPaths.begin(), contentPaths.end() );
    closedir ( dir );
    return 0;
}

#endif

// Lists all existing files which match a pattern containing wildcard characters * or ?.
// Returns the number of matchine files found, and their paths are appended to the vector of strings (paths).
// Asterisk means match any number of characters, question mark means match a single character.
// For example, if the pattern string is "/dev/tty*", then the following files would match:
// "/dev/ttyS0", "/dev/ttyS1", "/dev/ttyS2", "/dev/ttyUSB0", "/dev/ttyUSB1", etc.
// If the pattern string is "/dev/ttyS?", then the following files would match:
// "/dev/ttyS0", "/dev/ttyS1", "/dev/ttyS2", but not "/dev/ttyUSB0", "/dev/ttyUSB1".
// Microsoft Windows implemented with FindFirstFile(), FindNextFile() is not yet tested as of 2025-03-08!
// See https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-findfirstfilea

int listWildcardFiles ( const string &pattern, vector<string> &paths )
{
#ifdef _MSC_VER
    WIN32_FIND_DATAA findData;
    HANDLE hFind = FindFirstFileA ( pattern.c_str(), &findData );
    if ( hFind == INVALID_HANDLE_VALUE )
        return 0;
    
    do
    {
        paths.push_back ( string ( findData.cFileName ) );
    }
    while ( FindNextFileA ( hFind, &findData ) );
    
    FindClose ( hFind );
    return paths.size();
#else
    glob_t glob_result;

    if ( glob (pattern.c_str(), 0, nullptr, &glob_result ) != 0 )
        return 0;

    for ( int i = 0; i < glob_result.gl_pathc; i++ )
        paths.push_back ( string ( glob_result.gl_pathv[i] ) );

    globfree (&glob_result);
    return paths.size();
#endif
}

// Returns a sanitized version of a string (filename) that contains no filesystem-forbidden characters.
// Control characters and the characters Windows forbids are removed; UTF-8 multi-byte characters are kept.
// See https://stackoverflow.com/questions/1976007/what-characters-are-forbidden-in-windows-and-linux-directory-names
// Returns an empty string if nothing usable remains.

string sanitizeFilename ( const string &filename )
{
    string sanitized = "";
    string forbidden = "<>:\"/\\|?*";

    // Use unsigned char, since UTF-8 multi-byte signed character bytes are negative.
    
    for ( unsigned char c : filename )
        if ( c > 31 && forbidden.find ( c ) == string::npos )
            sanitized += c;

    // Trim leading and trailing spaces and dots: Windows forbids names ending in either,
    // and a leading dot hides a file on macOS and Linux.
    
    size_t first = sanitized.find_first_not_of ( " ." );
    if ( first == string::npos )
        return "";
        
    size_t last = sanitized.find_last_not_of ( " ." );
    return sanitized.substr ( first, last - first + 1 );
}

// Splits a string into a vector of token strings separated by the specified delimiter.
// Two adjacent delimiters generate an empty token string (unlike C's strtok()).
// The original string is not modified.

vector<string> split ( string str, string delim )
{
    vector<string> tokens;
    
    size_t start = 0;
    size_t end = str.find ( delim );
    while ( end != std::string::npos )
    {
        tokens.push_back ( str.substr ( start, end - start ) );
        start = end + delim.length();
        end = str.find ( delim, start );
    }

    tokens.push_back ( str.substr ( start, end ) );
    return tokens;
}

// Splits a string into a vector of token strings separated by the specified delimiter.
// Adjacent delimiters are ignored so tokens can never be empty (as with C's strtok()).
// The original string is not modified.

vector<string> tokenize ( string str, string delim )
{
    std::vector<std::string> tokens;

    size_t start;
    size_t end = 0;
    while ( ( start = str.find_first_not_of ( delim, end ) ) != std::string::npos )
    {
        end = str.find ( delim, start );
        tokens.push_back ( str.substr ( start, end - start )) ;
    }

    return tokens;
}

// Splits a string containing comma-separated values into a vector of field strings.
// Handles quoted fields, commas within fields, and double quotes.
// The original string is not modified.  Based on original code found in:
// https://stackoverflow.com/questions/1120140/how-can-i-read-and-parse-csv-files-in-c

enum CSVState
{
    kCSVUnquotedField,
    kCSVQuotedField,
    kCSVQuotedQuote
};

vector<string> split_csv ( const string &csv )
{
    CSVState state = kCSVUnquotedField;
    vector<string> fields {""};
    size_t i = 0; // index of the current field
    
    for ( char c : csv )
    {
        switch ( state )
        {
            case kCSVUnquotedField:
                switch ( c )
                {
                    case ',': // end of field
                        fields.push_back("");
                        i++;
                        break;
                    case '"':
                        state = kCSVQuotedField;
                        break;
                    default:
                        fields[i].push_back(c);
                        break;
                }
                break;
            case kCSVQuotedField:
                switch ( c )
                {
                    case '"':
                        state = kCSVQuotedQuote;
                        break;
                    default:
                        fields[i].push_back(c);
                        break;
                }
                break;
            case kCSVQuotedQuote:
                switch ( c )
                {
                    case ',': // , after closing quote
                        fields.push_back(""); i++;
                        state = kCSVUnquotedField;
                        break;
                    case '"': // "" -> "
                        fields[i].push_back('"');
                        state = kCSVQuotedField;
                        break;
                    default:  // end of quote
                        state = kCSVUnquotedField;
                        break;
                }
                break;
        }
    }
    
    return fields;
}

// Escapes a string for use as a CSV field.
// If the string contains commas, quotes, CR or LF, it is enclosed in double quotes,
// and embedded double quotes are doubled.

string escape_csv ( string str )
{
    if ( str.find_first_of ( ",\"\r\n" ) == string::npos )
        return str;

    replaceAll ( str, "\"", "\"\"" );
    return "\"" + str + "\"";
}

// Converts string to 32-bit signed integer.
// Avoids throwing exceptions, unlike stoi().
// Returns zero if string cannot be converted.

int strtoint ( string str )
{
    return atoi ( str.c_str() );
}

// Converts string to 64-bit signed integer.
// Avoids throwing exceptions, unlike stoll().
// Returns zero if string cannot be converted.

int64_t strtoint64 ( string str )
{
    return atoll ( str.c_str() );
}

// Converts string to 32-bit single precision floating point value.
// Avoids throwing exceptions, unlike stof().
// Returns zero if string cannot be converted.

float strtofloat ( string str )
{
    return strtof ( str.c_str(), nullptr );
}

// Converts string to 64-bit double precision floating point value.
// Avoids throwing exceptions, unlike stod().
// Returns zero if string cannot be converted.

double strtofloat64 ( string str )
{
    return strtod ( str.c_str(), nullptr );
}

// Converts hexadecimal string to binary data.
// See https://stackoverflow.com/questions/7363774/c-converting-binary-data-to-a-hex-string-and-back

void hexstring_to_binary ( const std::string &source, uint8_t *destination, size_t length )
{
    size_t effective_length = min ( length, source.length() / 2 );
    for( size_t b = 0; b < effective_length; b++)
    {
        unsigned int ui;
        sscanf (source.data() + ( b * 3 ), "%02x", &ui);
        destination[b] = (uint8_t) ui;
    }
}

// Converts binary data to hexadecimal string
// See https://stackoverflow.com/questions/7363774/c-converting-binary-data-to-a-hex-string-and-back

void binary_to_hexstring ( const uint8_t *source, size_t length, std::string& destination )
{
    destination.clear();
    for ( unsigned int i = 0; i < length; i++ )
    {
        char digit[4] = { 0 };
        snprintf(digit, sizeof ( digit ), "%02x ", source[i] );
        destination.append (digit );
    }
}

// Convenience wrapper for binary_to_hexstring() that accepts a void * and returns the hex sting

string hexstring ( const void *data, size_t size )
{
    string hexstr;
    binary_to_hexstring ( (const uint8_t *) data, size, hexstr );
    return hexstr;
}

// Converts a string representing an angle in deg min sec to decimal degrees.
// Works with angle strings in any format (DD MM SS.S, DD MM.M, DD.D, etc.)
// Assumes leading whitespace has been removed from string!
// Returns INFINITY if string cannot be parsed as an angle.

double strtodeg ( string str )
{
    bool valid = false;
    double deg = INFINITY, min = 0.0, sec = 0.0;
    vector<string> tokens = tokenize ( str, " " );

    if ( tokens.size() > 0 )
        valid = sscanf ( tokens[0].c_str(), "%lf", &deg );
    
    if ( tokens.size() > 1 )
        valid = sscanf ( tokens[1].c_str(), "%lf", &min ) && valid;

    if ( tokens.size() > 2 )
        valid = sscanf ( tokens[2].c_str(), "%lf", &sec ) && valid;
    
    if ( ! valid )
        return INFINITY;
    
    deg = fabs ( deg ) + min / 60.0 + sec / 3600.0;
    return str[0] == '-' ? -deg : deg;
}

// Returns arctangent of y / x in radians in the range 0 to 2.0 * M_PI.

double atan2pi ( double y, double x )
{
    if ( y < 0.0 )
        return atan2 ( y, x ) + 2.0 * M_PI;
    else
        return atan2 ( y, x );
}

// Returns arctangent of y / x in degress in the range 0 to 360.

double atan2pideg ( double y, double x )
{
    return radtodeg ( atan2pi ( y, x ) );
}

// Reduces an angle in degrees to the range 0 to 2.0 * M_PI.

double mod2pi ( double rad )
{
    return rad - M_2PI * floor ( rad / M_2PI );
}

// Reduces an angle in degrees to the range -M_PI to +M_PI.

double modpi ( double rad )
{
    rad = mod2pi ( rad );
    
    if ( rad > M_PI )
        rad -= M_2PI;

    return rad;
}

// Reduces an angle in degrees to the range 0 to 360.

double mod360 ( double deg )
{
    return deg - 360 * floor ( deg / 360 );
}

// Reduces an angle in degrees to the range -180 to +180.

double mod180 ( double deg )
{
    deg = mod360 ( deg );
    
    if ( deg > 180 )
        deg -= 360;

    return deg;
}

// Reduces an angle in hours to the range 0 to 24.

double mod24h ( double h )
{
    return h - 24 * floor ( h / 24 );
}

// Replacements for POSIX sleep() and usleep() functions in MSVC/Windows

#ifdef _MSC_VER

unsigned int sleep ( unsigned int secs )
{
    Sleep ( secs * 1000 );
    return 0;
}

// see https://gist.github.com/ngryman/6482577
int usleep ( uint32_t usec )
{
    HANDLE timer;
	LARGE_INTEGER ft;

	ft.QuadPart = -(10 * (__int64) usec);
	timer = CreateWaitableTimer(NULL, TRUE, NULL);
	SetWaitableTimer(timer, &ft, 0, NULL, NULL, 0);
	WaitForSingleObject(timer, INFINITE);
	CloseHandle(timer);

    return 0;
}

#endif

// Sleep the current thread for the specified number of milliseconds.

void msleep ( uint32_t ms )
{
#ifdef _MSC_VER
    Sleep ( ms );
#else
    usleep ( (useconds_t) ms * 1000 );
#endif
}

// Returns unix time (seconds since 1 January 1970) with microsecond precision, always in UTC.
// Time may not increate monotonically because of system clock adjustments (leap seconds, etc.) 
// From https://stackoverflow.com/questions/5404277/porting-clock-gettime-to-windows

double unixtime ( void )
{
#ifdef _MSC_VER
	int64_t wintime = 0;
	GetSystemTimeAsFileTime ( (FILETIME*) &wintime );
	wintime -= 116444736000000000LL;  // 1 Jan 1601 to 1 Jan 1970
	return wintime / 1.0e7;
#else
	struct timeval tv = { 0 };
	gettimeofday ( &tv, nullptr );
	return tv.tv_sec + tv.tv_usec / 1.0e6;
#endif
}

// Returns elapsed seconds since the given start unix time,
// and resets start time to current unix time.
// Returned value may be negative due to system time adjustments!

double unixtime_since ( double &start )
{
	double now = unixtime();
	double since = now - start;
	start = now;
	return since;
}

// Returns a timestamp in seconds with nanosecond precision for performance timing.
// Time increases monotonically and is not affected by system clock adjustments.
// Starting point is undefined, and returned value may reset to zero at local midnight.
// From https://create.stephan-brumme.com/windows-and-linux-code-timing/

double clocksec ( void )
{
#ifdef _MSC_VER
    static LARGE_INTEGER frequency;
    if ( frequency.QuadPart == 0 )
        QueryPerformanceFrequency ( &frequency );
    
    LARGE_INTEGER now;
    QueryPerformanceCounter ( &now );
    return now.QuadPart / double ( frequency.QuadPart );
#else
    struct timespec now;
    clock_gettime ( CLOCK_MONOTONIC, &now );
    return now.tv_sec + now.tv_nsec / 1.0e9;
#endif
}

// Returns elapsed seconds since the given start timestamp,
// and resets start timestamp to current monotonic clock time.

double clocksec_since ( double &start )
{
    double now = clocksec();
    double since = now - start;
    start = now;
    return since;
}

#ifdef _MSC_VER

// On Windows, the C runtime's TZ variable only understands POSIX-style zones ("PST8PDT"), not IANA zone
// names: it parses "Australia/Sydney" as a UTC+0 zone with US daylight saving rules. So on Windows we
// store the IANA zone name here, and get its offset and daylight saving rules from the ICU library
// built into Windows 10 version 1903 and later. An empty name means the system time zone.

static string _timezonename;    // current IANA time zone name, or empty for the system time zone

// Opens an ICU calendar for the current IANA time zone name (_timezonename), set to the given
// unix time (t), in seconds since 1 Jan 1970 UTC. Returns nullptr if the name is empty, or if ICU
// does not recognize it. The caller must close a returned calendar with ucal_close().

static UCalendar *open_timezone_calendar ( time_t t )
{
    if ( _timezonename.empty() )
        return nullptr;

    // IANA names are ASCII, so each character converts directly to a UTF-16 code unit.

    vector<UChar> zoneID ( _timezonename.begin(), _timezonename.end() );
    UErrorCode status = U_ZERO_ERROR;

    // ICU silently uses UTC for an unknown zone name, so first check that it knows this one.

    UChar canonicalID[128] = { 0 };
    UBool isSystemID = false;
    ucal_getCanonicalTimeZoneID ( zoneID.data(), (int32_t) zoneID.size(), canonicalID, 128, &isSystemID, &status );
    if ( U_FAILURE ( status ) || ! isSystemID )
        return nullptr;

    UCalendar *cal = ucal_open ( zoneID.data(), (int32_t) zoneID.size(), nullptr, UCAL_GREGORIAN, &status );
    if ( U_SUCCESS ( status ) )
        ucal_setMillis ( cal, t * 1000.0, &status );

    if ( U_FAILURE ( status ) )
    {
        if ( cal )
            ucal_close ( cal );
        return nullptr;
    }

    return cal;
}

#endif

// Returns current time zone offset in hours east of UTC: the system time zone,
// or the zone set with set_timezonename(), if any.
// This is always standard time, not adjusted for daylight savings;
// see https://www.gnu.org/software/libc/manual/html_node/Time-Zone-Functions.html
// On Windows, falls back to the system time zone if ICU does not recognize the zone name.

double get_timezone ( void )
{
#ifdef _MSC_VER
    UCalendar *cal = open_timezone_calendar ( time ( nullptr ) );
    if ( cal )
    {
        UErrorCode status = U_ZERO_ERROR;
        int32_t offset = ucal_get ( cal, UCAL_ZONE_OFFSET, &status );   // milliseconds east of UTC
        ucal_close ( cal );
        if ( U_SUCCESS ( status ) )
            return offset / 3600000.0;
    }

    return _timezone / -3600.0;
#else
    return ::timezone / -3600.0;
#endif
}

// Returns true if daylight saving time is in effect at the given unix time (t), in seconds
// since 1 Jan 1970 UTC, in the current time zone: the system time zone, or the zone set
// with set_timezonename(), if any. On Windows, falls back to the system time zone's rules
// if ICU does not recognize the zone name.

bool is_dst ( time_t t )
{
#ifdef _MSC_VER
    UCalendar *cal = open_timezone_calendar ( t );
    if ( cal )
    {
        UErrorCode status = U_ZERO_ERROR;
        UBool dst = ucal_inDaylightTime ( cal, &status );
        ucal_close ( cal );
        if ( U_SUCCESS ( status ) )
            return dst != 0;
    }
#endif

    struct tm lt = { 0 };
#ifdef _MSC_VER
    localtime_s ( &lt, &t );
#else
    localtime_r ( &t, &lt );
#endif
    return lt.tm_isdst > 0;
}

// Modifies current system standard time zone offset in hours east of UTC

void set_timezone ( double zone )
{
#ifdef _MSC_VER
    _timezone = zone * -3600.0;
#else
    ::timezone = zone * -3600.0;
#endif
}

// Modifies current time zone to an IANA time zone name ("America/Los_Angeles", "Australia/Sydney", etc.)
// This will modify the current time zone offset and daylight saving time rules.
// If zone name string is empty, sets zone to system time zone.
// On Windows, the name is stored for ICU (see _timezonename), and the C runtime is left on
// the system time zone, since it would misread an IANA name in the TZ variable.

void set_timezonename ( string zonename )
{
#ifdef _MSC_VER
    _timezonename = zonename;
    _putenv_s ( "TZ", "" );
    _tzset();
#else
    if ( zonename.empty() )
        unsetenv ( "TZ" );
    else
        setenv ( "TZ", zonename.c_str(), 1 );
    tzset();
#endif
}

// Returns current IANA time zone name string ("America/Los_Angeles", "Australia/Sydney", etc.)
// An empty string returned means the system is using default time zone.

string get_timezonename ( void )
{
#ifdef _MSC_VER
    return _timezonename;
#else
    char *tz = getenv ( "TZ" );
    return string ( tz ? tz : "" );
#endif
}

// Returns file size in bytes, or zero if file does not exist.

size_t filesize ( const string &path )
{
    struct stat st;
    if ( stat ( path.c_str(), &st ) == 0 )
        return st.st_size;
    else
        return 0;
}

// Returns file modification time in seconds since 1 Jan 1970 UTC,
// or zero if file does not exist.

time_t filetime ( const string &path )
{
    struct stat st;
    if ( stat ( path.c_str(), &st ) == 0 )
        return st.st_mtime;
    else
        return 0;
}

// Returns a string which is the URL-encoded form of the source string (src).
// See https://stackoverflow.com/questions/154536/encode-decode-urls-in-c

string urlEncode ( const string &src )
{
    string dst;
    
    for ( unsigned char c : src )
    {
        if ( ::isalnum ( c ) || c == '-' || c == '_' || c == '.' || c == '~' )
            dst += c;
        else if ( c == ' ' )
            dst += '+';
        else
            dst += formstr ( "%%%02X", c );
    }
        
    return dst;
}

// Returns a string which is the URL-decoded form of the source string (src).
// See https://stackoverflow.com/questions/154536/encode-decode-urls-in-c

string urlDecode ( const string &src )
{
    string dst;
    size_t len = src.length();
    
    for ( int i = 0; i < len; i++ )
    {
        char c = src[i];
        if ( c == '%' && i + 2 < len )
        {
            int ii = 0;
            if ( sscanf ( src.substr ( i + 1, 2 ).c_str(), "%x", &ii ) )
                dst += ii;
            i += 2;
        }
        else if ( c == '+' )
            dst += ' ';
        else
            dst += c;
    }
    
    return dst;
}

// Creates a directory, including parent directories.
// Returns 0 on success.
// Based on https://stackoverflow.com/a/2336245

#ifdef _MSC_VER
#define mkdir(name, mode) _mkdir(name)
#endif

int mkdir_p(const char *dir, mode_t mode)
{
    char tmp[4096];
    char *p = NULL;
    size_t len;

    snprintf(tmp, sizeof(tmp), "%s", dir);
    len = strlen(tmp);
    if (tmp[len - 1] == '/')
        tmp[len - 1] = 0;
    for (p = tmp + 1; *p; p++)
    {
        if (*p == '/')
        {
            *p = 0;
            if (mkdir(tmp, mode) != 0 && errno != EEXIST)
                return -1;
            *p = '/';
        }
    }
    if (mkdir(tmp, mode) != 0 && errno != EEXIST)
        return -1;
    else
        return 0;
}

// Returns minimum value of array of n elements of type T (int, float, double, whatever).
// Returns zero if the array is empty.

template <class T>
T minimum ( const T *pData, size_t n )
{
    if ( n == 0 )
        return T(0);

    T minval = pData[0];
    for ( size_t i = 1; i < n; i++ )
        if ( pData[i] < minval )
            minval = pData[i];

    return minval;
}

// Returns maximum value of array of n elements of type T (int, float, double, whatever).
// Returns zero if the array is empty.

template <class T>
T maximum ( const T *pData, size_t n )
{
    if ( n == 0 )
        return T(0);

    T maxval = pData[0];
    for ( size_t i = 1; i < n; i++ )
        if ( pData[i] > maxval )
            maxval = pData[i];

    return maxval;
}

// Returns arithmetic mean of array of n elements of type T (int, float, double, whatever).
// Returns zero if the array is empty.

template <class T>
T mean ( const T *pData, size_t n )
{
    if ( n == 0 )
        return T(0);

    double sum = 0.0;

    for ( size_t i = 0; i < n; i++ )
        sum += pData[i];

    return T ( sum / n );
}

// Returns standard deviation of array n elements of type T (int, float, double, whatever),
// given the arithmetic mean value (avg) of that array. Returns zero if the array is empty.

template <class T>
T stdev ( const T *pData, size_t n, T avg )
{
    if ( n < 2 )
        return T(0);

    double sum2 = 0.0;
    for ( size_t i = 0; i < n; i++ )
    {
        double d = pData[i] - avg;
        sum2 += d * d;
    }

    return T ( sqrt ( sum2 / ( n - 1 ) ) );
}

// Returns median value of a vector, which must not be empty, and leaves its elements in a different order.
// Only partially sorts the vector, enough to find the middle, so this is much faster than a full sort.

template <class T>
static T median ( vector<T> &data )
{
    // Put the middle element where it would be if sorted, with no larger elements before it.
    
    size_t half = data.size() / 2;
    nth_element ( data.begin(), data.begin() + half, data.end() );
    if ( data.size() & 1 )
        return data[half];

    // For an even number of elements, the other middle element is the largest one before it.
    
    T lower = *max_element ( data.begin(), data.begin() + half );
    return ( lower + data[half] ) / T ( 2 );
}

// Returns median value of array of n elements of type T (int, float, double, whatever).
// If sorted is false, the data are copied and partially sorted internally.
// If sorted is true, the input array is assumed to already be sorted.
// Returns zero if the array is empty.

template <class T>
T median ( const T *pData, size_t n, bool sorted )
{
    if ( n == 0 )
        return T ( 0 );

    if ( sorted )
    {
        if ( n & 1 )
            return pData[n / 2];
        else
            return ( pData[n / 2 - 1] + pData[n / 2] ) / T ( 2 );
    }

    vector<T> data ( pData, pData + n );
    return median ( data );
}

// Returns median absolute deviation (MAD) of an array of n elements of type T (int, float, double, whatever)
// from the specified median (med), or zero if the array is empty.

template <class T>
T mad ( const T *pData, size_t n, T med )
{
    if ( n == 0 )
        return T(0);

    // Use a temporary vector internally because the absolute deviations must be partially sorted.
    vector<T> dev ( n );
    for ( size_t i = 0; i < n; i++ )
        dev[i] = fabs ( pData[i] - med );

    return median ( dev );
}

// Explicit template instantiations.

template int8_t   minimum ( const int8_t   *, size_t );
template uint8_t  minimum ( const uint8_t  *, size_t );
template int16_t  minimum ( const int16_t  *, size_t );
template uint16_t minimum ( const uint16_t *, size_t );
template int32_t  minimum ( const int32_t  *, size_t );
template uint32_t minimum ( const uint32_t *, size_t );
template int64_t  minimum ( const int64_t  *, size_t );
template uint64_t minimum ( const uint64_t *, size_t );
template float    minimum ( const float    *, size_t );
template double   minimum ( const double   *, size_t );

template int8_t   maximum ( const int8_t   *, size_t );
template uint8_t  maximum ( const uint8_t  *, size_t );
template int16_t  maximum ( const int16_t  *, size_t );
template uint16_t maximum ( const uint16_t *, size_t );
template int32_t  maximum ( const int32_t  *, size_t );
template uint32_t maximum ( const uint32_t *, size_t );
template int64_t  maximum ( const int64_t  *, size_t );
template uint64_t maximum ( const uint64_t *, size_t );
template float    maximum ( const float    *, size_t );
template double   maximum ( const double   *, size_t );

template int8_t   mean ( const int8_t   *, size_t );
template uint8_t  mean ( const uint8_t  *, size_t );
template int16_t  mean ( const int16_t  *, size_t );
template uint16_t mean ( const uint16_t *, size_t );
template int32_t  mean ( const int32_t  *, size_t );
template uint32_t mean ( const uint32_t *, size_t );
template int64_t  mean ( const int64_t  *, size_t );
template uint64_t mean ( const uint64_t *, size_t );
template float    mean ( const float    *, size_t );
template double   mean ( const double   *, size_t );

template int8_t   stdev ( const int8_t   *, size_t, int8_t );
template uint8_t  stdev ( const uint8_t  *, size_t, uint8_t );
template int16_t  stdev ( const int16_t  *, size_t, int16_t );
template uint16_t stdev ( const uint16_t *, size_t, uint16_t );
template int32_t  stdev ( const int32_t  *, size_t, int32_t );
template uint32_t stdev ( const uint32_t *, size_t, uint32_t );
template int64_t  stdev ( const int64_t  *, size_t, int64_t );
template uint64_t stdev ( const uint64_t *, size_t, uint64_t );
template float    stdev ( const float    *, size_t, float );
template double   stdev ( const double   *, size_t, double );

template int8_t   median ( const int8_t   *, size_t, bool );
template uint8_t  median ( const uint8_t  *, size_t, bool );
template int16_t  median ( const int16_t  *, size_t, bool );
template uint16_t median ( const uint16_t *, size_t, bool );
template int32_t  median ( const int32_t  *, size_t, bool );
template uint32_t median ( const uint32_t *, size_t, bool );
template int64_t  median ( const int64_t  *, size_t, bool );
template uint64_t median ( const uint64_t *, size_t, bool );
template float    median ( const float    *, size_t, bool );
template double   median ( const double   *, size_t, bool );

template int8_t   mad ( const int8_t   *, size_t, int8_t );
template uint8_t  mad ( const uint8_t  *, size_t, uint8_t );
template int16_t  mad ( const int16_t  *, size_t, int16_t );
template uint16_t mad ( const uint16_t *, size_t, uint16_t );
template int32_t  mad ( const int32_t  *, size_t, int32_t );
template uint32_t mad ( const uint32_t *, size_t, uint32_t );
template int64_t  mad ( const int64_t  *, size_t, int64_t );
template uint64_t mad ( const uint64_t *, size_t, uint64_t );
template float    mad ( const float    *, size_t, float );
template double   mad ( const double   *, size_t, double );

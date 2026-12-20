// SSSerial.cpp
// SSCore
//
// Created by Tim DeBenedictis on 9/12/22.
// Copyright © 2022 Southern Stars. All rights reserved.
//
// This class contains routines for low-level serial (RS-232) communication
// on MacOS, Windows, and Linux. Currently not supported on iOS or Android.

#include "SSSerial.hpp"
#include "SSUtilities.hpp"

#ifdef _MSC_VER

#include <setupapi.h>
#include <algorithm>
#pragma comment ( lib, "setupapi.lib" )

// GUID of the "Ports (COM & LPT)" device setup class: GUID_DEVCLASS_PORTS in devguid.h,
// defined here so this file doesn't need initguid.h.

static const GUID kPortsClassGUID = { 0x4d36e978, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };

// Returns the number in a COM port name (port), for example 3 for "COM3"; used to sort ports by number.

static int comPortNumber ( const string &port )
{
    return atoi ( port.c_str() + 3 );
}

// SSSerial::listPorts() obtains a list of available COM ports, without opening any of them.
// Vectors of port names (like "COM3"), DOS paths (like "\\.\COM3"), and driver descriptions
// (like "Prolific USB-to-Serial Comm Port") are returned in (names), (paths), and (descriptions),
// sorted by port number; each port's name, path, and description are at the same index.
// Descriptions come from SetupAPI, without leading or trailing whitespace; COM ports it doesn't list (such as some virtual ports)
// are found with QueryDosDevice() and have empty descriptions. Returns the number of ports found.

int SSSerial::listPorts ( vector<string> &names, vector<string> &paths, vector<string> &descriptions )
{
    vector<pair<string,string>> ports;  // port name ("COM3") and driver description of each port found
    
    // List present devices in the Ports class, keeping COM ports and skipping LPT ports.
    
    HDEVINFO devs = SetupDiGetClassDevsA ( &kPortsClassGUID, NULL, NULL, DIGCF_PRESENT );
    if ( devs != INVALID_HANDLE_VALUE )
    {
        SP_DEVINFO_DATA info = { 0 };
        info.cbSize = sizeof ( info );
        for ( DWORD i = 0; SetupDiEnumDeviceInfo ( devs, i, &info ); i++ )
        {
            HKEY key = SetupDiOpenDevRegKey ( devs, &info, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ );
            if ( key == INVALID_HANDLE_VALUE )
                continue;
            
            char portName[256] = { 0 };
            DWORD size = sizeof ( portName ) - 1, type = 0;
            LONG result = RegQueryValueExA ( key, "PortName", NULL, &type, (LPBYTE) portName, &size );
            RegCloseKey ( key );
            if ( result != ERROR_SUCCESS || type != REG_SZ || strncmp ( portName, "COM", 3 ) != 0 )
                continue;
            
            char description[256] = { 0 };
            if ( ! SetupDiGetDeviceRegistryPropertyA ( devs, &info, SPDRP_DEVICEDESC, NULL, (PBYTE) description, sizeof ( description ) - 1, NULL ) )
                description[0] = '\0';
            
            ports.push_back ( { string ( portName ), string ( description ) } );
        }
        
        SetupDiDestroyDeviceInfoList ( devs );
    }
    
    // Add COM ports that SetupAPI missed. QueryDosDevice() fails if the buffer is too small, so grow it until it fits.
    
    vector<char> devices ( 65536 );
    DWORD chars = 0;
    while ( ( chars = QueryDosDeviceA ( NULL, devices.data(), (DWORD) devices.size() ) ) == 0
           && GetLastError() == ERROR_INSUFFICIENT_BUFFER && devices.size() < 0x1000000 )
        devices.resize ( devices.size() * 2 );
    
    for ( const char *device = devices.data(); device < devices.data() + chars && *device != '\0'; device += strlen ( device ) + 1 )
    {
        if ( strncmp ( device, "COM", 3 ) != 0 )
            continue;
        
        bool found = false;
        for ( auto &port : ports )
            if ( port.first == device )
                found = true;
        
        if ( ! found )
            ports.push_back ( { string ( device ), string() } );
    }
    
    // Sort by port number, then return names, paths, and descriptions.
    
    std::sort ( ports.begin(), ports.end(), [] ( const pair<string,string> &a, const pair<string,string> &b ) { return comPortNumber ( a.first ) < comPortNumber ( b.first ); } );
    for ( auto &port : ports )
    {
        names.push_back ( port.first );
        paths.push_back ( "\\\\.\\" + port.first );
        descriptions.push_back ( trim ( port.second ) );
    }

    return (int) ports.size();
}

// SSSerial::openPort() opens a serial port with the specified path, in raw mode with no flow control,
// at 9600 baud, no parity, 8 data bits, 1 stop bit, with a one-second read timeout.
// Returns true if successful or false on failure.
// Fails if this object's port is already open; close it first, or use another SSSerial object.

bool SSSerial::openPort ( const string &path )
{
	char	szPort[16] = { 0 };
	HANDLE	hCom;

	// Don't overwrite (and leak) the handle of a port that is already open.

	if ( _port != kError )
		return false;

	// First try to open the serial port with a name such as "\\.\COM1", etc.
	// On failure, try to open just "COM1".

	strcpy_s ( szPort, path.c_str() );
	hCom = CreateFile ( szPort, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL );
	if ( hCom == INVALID_HANDLE_VALUE )
	{
		strcpy_s ( szPort, path.c_str() + 4 );
		hCom = CreateFile ( szPort, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL );
	}

	if ( hCom == INVALID_HANDLE_VALUE )
		return false;

	if ( SetupComm ( hCom, 1024, 1024 ) == FALSE )
	{
		CloseHandle ( hCom );
		return false;
	}

	// Put the port into a known raw state, like the POSIX version does, since Windows keeps
	// whatever settings the driver (or the last program to use the port) left behind:
	// binary mode, no hardware or software flow control, DTR and RTS asserted, no error aborts.

	DCB dcb = { 0 };
	dcb.DCBlength = sizeof ( dcb );
	if ( GetCommState ( hCom, &dcb ) == FALSE )
	{
		CloseHandle ( hCom );
		return false;
	}

	dcb.fBinary = TRUE;
	dcb.fOutxCtsFlow = FALSE;
	dcb.fOutxDsrFlow = FALSE;
	dcb.fDtrControl = DTR_CONTROL_ENABLE;
	dcb.fDsrSensitivity = FALSE;
	dcb.fTXContinueOnXoff = TRUE;
	dcb.fOutX = FALSE;
	dcb.fInX = FALSE;
	dcb.fErrorChar = FALSE;
	dcb.fNull = FALSE;
	dcb.fRtsControl = RTS_CONTROL_ENABLE;
	dcb.fAbortOnError = FALSE;

	if ( SetCommState ( hCom, &dcb ) == FALSE )
	{
		CloseHandle ( hCom );
		return false;
	}

	// Reads return immediately with any bytes already received, or wait up to one second
	// for the first byte; this matches the POSIX version's VMIN = 0, VTIME = 10 settings.

	COMMTIMEOUTS timeouts = { 0 };
	timeouts.ReadIntervalTimeout = MAXDWORD;
	timeouts.ReadTotalTimeoutMultiplier = MAXDWORD;
	timeouts.ReadTotalTimeoutConstant = 1000;	// milliseconds
	if ( SetCommTimeouts ( hCom, &timeouts ) == FALSE )
	{
		CloseHandle ( hCom );
		return false;
	}

	// Default to 9600 baud, no parity, 8 data bits, 1 stop bit, like the POSIX version.

	_port = hCom;
	if ( ! setPortConfig ( k9600Baud, kNoParity, k8DataBits, k1StopBits ) )
	{
		closePort();
		return false;
	}

	return true;
}

// SSSerial::portOpen() returns true if this port is currently open,
// or false if the port is closed (or other error).

bool SSSerial::portOpen ( void ) const
{
    return _port != kError ? true : false;
}

// SSSerial::closePort() closes this serial port, and marks it closed so a second call
// (e.g. from the destructor after an explicit close) does not close a stale handle.
// Returns true if successful, or false if the port was not open or could not be closed.

bool SSSerial::closePort ( void )
{
    if ( _port == kError )
        return false;

    bool success = CloseHandle ( _port ) != FALSE;
    _port = kError;
    return success;
}

// SSSerial::readPort()

int SSSerial::readPort ( void *lpvBuffer, size_t lNumBytes ) const
{
	unsigned long dwNumBytesRead = 0;

    if ( ReadFile ( _port, lpvBuffer, lNumBytes, &dwNumBytesRead, NULL ) )
        return dwNumBytesRead;
    else
        return -1;
}

// SSSerial::writePort()

int SSSerial::writePort ( const void *lpvBuffer, size_t lNumBytes ) const
{
	unsigned long	dwNumBytesWritten = 0;

    if ( WriteFile ( _port, lpvBuffer, lNumBytes, &dwNumBytesWritten, NULL ) )
        return dwNumBytesWritten;
    else
        return -1;
}

// SSSerial::setPortConfig()

bool SSSerial::setPortConfig ( int iBaudRate, int iParity, int iDataBits, float fStopBits )
{
	DCB		dcb;

	if ( GetCommState ( _port, &dcb ) == FALSE )
		return false;

	dcb.BaudRate = iBaudRate;

	// Enable parity checking only when a parity bit is in use.

	dcb.fParity = iParity == kNoParity ? FALSE : TRUE;

	if ( iParity == kEvenParity )
		dcb.Parity = EVENPARITY;
	else if ( iParity == kOddParity )
		dcb.Parity = ODDPARITY;
	else if ( iParity == kNoParity )
		dcb.Parity = NOPARITY;

	dcb.ByteSize = iDataBits;

	if ( fStopBits == k1StopBits )
		dcb.StopBits = ONESTOPBIT;
	else if ( fStopBits == k15StopBits )
		dcb.StopBits = ONE5STOPBITS;
	else if ( fStopBits == k2StopBits )
		dcb.StopBits = TWOSTOPBITS;

	if ( SetCommState ( _port, &dcb ) == FALSE )
		return false;

	return true;
}

// SSSerial::getPortConfig()

bool SSSerial::getPortConfig ( int &iBaudRate, int &iParity, int &iDataBits, float &fStopBits )
{
	DCB	dcb;

    if ( GetCommState ( _port, &dcb ) == FALSE )
    	return false;

	iBaudRate = dcb.BaudRate;

	if ( dcb.Parity == EVENPARITY )
		iParity = kEvenParity;
	else if ( dcb.Parity == ODDPARITY )
		iParity = kOddParity;
	else if ( dcb.Parity == NOPARITY )
		iParity = kNoParity;

   	iDataBits = dcb.ByteSize;

	if ( dcb.StopBits == ONESTOPBIT )
		fStopBits = k1StopBits;
	else if (dcb.StopBits == ONE5STOPBITS)
		fStopBits = k15StopBits;
	else if (dcb.StopBits == TWOSTOPBITS)
		fStopBits = k2StopBits;

	return true;
}

// SSSerial::inputBytes

int SSSerial::inputBytes ( void ) const
{
	COMSTAT			comstat;
	unsigned long	dwError;

	if ( ClearCommError ( _port, &dwError, &comstat ) == FALSE )
	 	return -1;

	return comstat.cbInQue;
}

// SSSerial::outputBytes()

int SSSerial::outputBytes ( void )
{
	COMSTAT			comstat;
	unsigned long	dwError;

	if ( ClearCommError ( _port, &dwError, &comstat ) == FALSE )
	 	return -1;

	return comstat.cbOutQue;
}

#else

#include <sys/ioctl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>

#if defined (__APPLE__)
#include <TargetConditionals.h>
#endif

#if TARGET_OS_OSX
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/serial/IOSerialKeys.h>
#include <IOKit/IOBSD.h>
#endif

#if TARGET_OS_OSX

// Returns the string value of the IOKit registry property (key) of a serial port (service), or an empty string
// if it has none. If (searchParents) is true, also searches the port's parents in the registry, for example
// to find the USB device that a USB serial adapter port belongs to.

static string serialPortProperty ( io_object_t service, CFStringRef key, bool searchParents )
{
    CFTypeRef value = searchParents
        ? IORegistryEntrySearchCFProperty ( service, kIOServicePlane, key, kCFAllocatorDefault, kIORegistryIterateRecursively | kIORegistryIterateParents )
        : IORegistryEntryCreateCFProperty ( service, key, kCFAllocatorDefault, 0 );
    
    string result;
    if ( value != NULL )
    {
        char str[256] = { 0 };
        if ( CFGetTypeID ( value ) == CFStringGetTypeID() && CFStringGetCString ( (CFStringRef) value, str, sizeof ( str ), kCFStringEncodingUTF8 ) )
            result = str;
        CFRelease ( value );
    }
    
    return result;
}

// Finds all available serial ports using IOKit, without opening any of them. Based on Apple Developer sample code.
// (names): vector of strings which will recieve the device names of the serial ports (like "usbserial-1420").
// (paths): vector of strings which will recieve the BSD paths to the serial port device "files" (like "/dev/cu.usbserial-1420").
// (descriptions): vector of strings which will recieve the USB product names of USB serial adapters (like "USB-Serial Controller"),
// without leading or trailing whitespace, or empty strings for other ports (like "Bluetooth-Incoming-Port").
// Each port's name, path, and description are at the same index. The function returns the number of serial ports actually found.

int SSSerial::listPorts ( vector<string> &names, vector<string> &paths, vector<string> &descriptions )
{
    // Create a matching dictionary that specifies an IOService class match.
    // Serial devices are instances of class IOSerialBSDClient.
    
    CFMutableDictionaryRef classesToMatch = IOServiceMatching ( kIOSerialBSDServiceValue );
    if ( classesToMatch == NULL )
        return ( 0 );
     
    // Set the value of the key in the dictionary. Each serial device object has a property
    // with key kIOSerialBSDTypeKey and a value that is one of kIOSerialBSDAllTypes,
    // kIOSerialBSDModemType, or kIOSerialBSDRS232Type.
          
    CFDictionarySetValue ( classesToMatch, CFSTR ( kIOSerialBSDTypeKey ), CFSTR ( kIOSerialBSDAllTypes ) );

    // Look up registered IOService objects that match the dictionary, which this call releases.
    // MACH_PORT_NULL selects the default IOKit port, without IOMasterPort(), which is deprecated.
    
    io_iterator_t iterator = 0;
    if ( IOServiceGetMatchingServices ( MACH_PORT_NULL, classesToMatch, &iterator ) != KERN_SUCCESS )
        return ( 0 );
    
    // Get each serial port's device name and BSD path, and the USB product name of the USB device it belongs to, if any,
    // which newer macOS versions also store under "kUSBProductString". Only keep ports with both a name and a path,
    // so names, paths, and descriptions stay paired.
    
    int n = 0;
    io_object_t service = 0;
    while ( ( service = IOIteratorNext ( iterator ) ) )
    {
        string device = serialPortProperty ( service, CFSTR ( kIOTTYDeviceKey ), false );
        string path = serialPortProperty ( service, CFSTR ( kIOCalloutDeviceKey ), false );
        string product = serialPortProperty ( service, CFSTR ( "USB Product Name" ), true );
        if ( product.empty() )
            product = serialPortProperty ( service, CFSTR ( "kUSBProductString" ), true );
        IOObjectRelease ( service );
        
        if ( device.empty() || path.empty() )
            continue;
        
        names.push_back ( device );
        paths.push_back ( path );
        descriptions.push_back ( trim ( product ) );
        n++;
    }
    
    // Release the iterator previously returned by IOKitLib.
    // Return the number of serial devices found.
    
    IOObjectRelease ( iterator );
    return ( n );
}

#else   // Generic Linux implementation

#include <stdlib.h>
#include <dirent.h>
#include <limits.h>
#include <algorithm>

// Returns the canonical absolute path that (path) resolves to, following symbolic links,
// or an empty string if it doesn't exist.

static string resolvedPath ( const string &path )
{
    char resolved[PATH_MAX] = { 0 };
    return realpath ( path.c_str(), resolved ) ? string ( resolved ) : string();
}

// Returns (path) without its last component, like the dirname command.

static string parentPath ( const string &path )
{
    size_t slash = path.find_last_of ( '/' );
    return slash == string::npos ? string() : path.substr ( 0, slash );
}

// Returns the first line of the text file at (path), without leading or trailing whitespace,
// or an empty string if it can't be read.

static string firstLine ( const string &path )
{
    string line;
    FILE *file = fopen ( path.c_str(), "r" );
    if ( file )
    {
        char buf[256] = { 0 };
        if ( fgets ( buf, sizeof ( buf ), file ) )
            line = buf;
        fclose ( file );
    }
    
    return trim ( line );
}

// Finds available serial ports from sysfs (/sys/class/tty), without opening any of them, as pyserial does.
// Only kinds of tty device that can be serial ports are considered, and only those backed by hardware:
// ttyS devices whose device subsystem is "platform" are placeholders the kernel creates whether or not a port exists.
// (names): vector of strings which will recieve the device names of the serial ports (like "ttyUSB0").
// (paths): vector of strings which will recieve the paths to the serial port device "files" (like "/dev/ttyUSB0").
// (descriptions): vector of strings which will recieve the USB product names of USB serial adapters (like "USB-Serial Controller"),
// without leading or trailing whitespace, or empty strings for other ports (like "ttyS0").
// Each port's name, path, and description are at the same index. Ports are sorted by device name.
// Ports the user lacks permission to open are still listed. The function returns the number of serial ports found.

int SSSerial::listPorts ( vector<string> &names, vector<string> &paths, vector<string> &descriptions )
{
    static const char *prefixes[] = { "ttyS", "ttyUSB", "ttyACM", "ttyAMA", "ttyXRUSB", "rfcomm" };
    const string sysdir = "/sys/class/tty/";
    
    // Collect names of tty devices with real serial hardware behind them.
    
    vector<string> devices;
    DIR *dir = opendir ( sysdir.c_str() );
    if ( dir == NULL )
        return ( 0 );
    
    struct dirent *entry = NULL;
    while ( ( entry = readdir ( dir ) ) != NULL )
    {
        string device = entry->d_name;
        bool candidate = false;
        for ( const char *prefix : prefixes )
            if ( device.compare ( 0, strlen ( prefix ), prefix ) == 0 )
                candidate = true;
        if ( ! candidate )
            continue;
        
        string subsystem = resolvedPath ( sysdir + device + "/device/subsystem" );
        subsystem = subsystem.substr ( subsystem.find_last_of ( '/' ) + 1 );
        if ( subsystem.empty() || subsystem == "platform" )
            continue;
        
        devices.push_back ( device );
    }
    
    closedir ( dir );
    std::sort ( devices.begin(), devices.end() );
    
    // For USB serial adapters, find the USB device's product name: the device link points to the USB interface
    // for ACM devices (subsystem "usb"), or to a child of it for usb-serial drivers (subsystem "usb-serial").
    
    for ( const string &device : devices )
    {
        string devicePath = resolvedPath ( sysdir + device + "/device" );
        string subsystem = resolvedPath ( devicePath + "/subsystem" );
        subsystem = subsystem.substr ( subsystem.find_last_of ( '/' ) + 1 );
        
        string interfacePath;
        if ( subsystem == "usb-serial" )
            interfacePath = parentPath ( devicePath );
        else if ( subsystem == "usb" )
            interfacePath = devicePath;
        
        names.push_back ( device );
        paths.push_back ( "/dev/" + device );
        descriptions.push_back ( interfacePath.empty() ? string() : firstLine ( parentPath ( interfacePath ) + "/product" ) );
    }
    
    return ( (int) devices.size() );
}

#endif // TARGET_OS_OSX

// SSSerial::openPort() opens a serial port with the specified path.
// Returns true if successful or false on failure.
// Fails if this object's port is already open; close it first, or use another SSSerial object.

bool SSSerial::openPort ( const string &path )
{
    int            fileDescriptor = -1;
    struct termios options;

    // Don't overwrite (and leak) the file descriptor of a port that is already open.

    if ( _port != kError )
        return false;

    fileDescriptor = open ( path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK );
    
    // Turn of all status flags.
    
    if ( fcntl ( fileDescriptor, F_SETFL, 0 ) == -1 )
        goto error;
    
    // Get the current serial options into a termios stucture.
    
    if ( tcgetattr ( fileDescriptor, &options ) == -1 )
        goto error;

    // Set raw input and output so the serial driver does not perform
    // any processing on the data that is sent to it.  Ignore modem
    // status lines; enable reciever; hang up on close; set 8 data bits,
    // 1 stop bit, and no parity; set one second timeout.  These options
    // are documented in the man page for termios!
         
    cfmakeraw ( &options );
    
    options.c_cflag = HUPCL | CLOCAL | CREAD | CS8;
    options.c_cc[ VMIN ] = 0;
    options.c_cc[ VTIME ] = 10;

    cfsetspeed ( &options, B9600 );
    
    // Set the options.  Generate an error code on failure.
    
    if ( tcsetattr ( fileDescriptor, TCSANOW, &options ) == -1 )
        goto error;

    // If we succeeded, save the file descriptor to the opened serial port.
    
    _port = fileDescriptor;
    return true;
    
    // On failure, close the serial device driver file descriptor
    // (if it's been opened) and return an error code.
         
error:

    if ( fileDescriptor != -1 )
        close ( fileDescriptor );
    return false;
}

// SSSerial::portOpen() returns true if this port is currently open,
// or false if the port is closed (or other error).

bool SSSerial::portOpen () const {
    return _port != kError ? true : false;
}

// SSSerial::closePort() closes this serial port and marks it closed.
// Returns true if successful, or false if the port was not open or could not be closed.

bool SSSerial::closePort ( void )
{
    if ( _port == kError )
        return false;

    bool success = close ( _port ) == 0;
    _port = kError;
    return success;
}

// SSSerial::readPort() reads up to (size) bytes from serial port into (data) buffer.
// Returns number of bytes read from serial port, or -1 on error.

int SSSerial::readPort ( void *data, size_t size ) const {
    return (int) read ( _port, data, size );
}

// SSSerial::writePort() writes up to (size) bytes from (data) buffer into serial port.
// Returns number of bytes written to serial port, or -1 on error.

int SSSerial::writePort ( const void *data, size_t size ) const {
    return (int) write ( _port, data, size );
}

// SSSerial::inputBytes() returns the number of bytes available to read from the serial port,
// or -1 on error.

int SSSerial::inputBytes () const {
    int bytes = 0;
    
    if ( ioctl ( _port, FIONREAD, &bytes ) == -1 )
        return -1;
    
    return bytes;
}

// SSSerial::outputBytes() returns the number of bytes remaining to be written to serial port,
// or -1 on error.

int SSSerial::outputBytes ( void )
{
    int bytes = 0;
    
    if ( ioctl ( _port, TIOCOUTQ, &bytes ) == -1 )
        return -1;
    
    return bytes;
}

// SSSerial::getPortConfig() obtains this serial port's baud rate, parity, data bits, and stop bits.
// Returns true if successful or false on failure (e.g. if the port is not opened.)

bool SSSerial::getPortConfig ( int &baud, int &parity, int &dataBits, float &stopBits )
{
    struct termios options;
    
    // Get the current serial port control options into a termios struct.
    // Return an error code on failure.
         
    if ( tcgetattr ( _port, &options ) == -1 )
        return false;
    
    // Get the baud rate from the termios structure. Note that we're only
    // using the input speed here; we'll assume this is the same as the output.
    
    baud = (int) cfgetispeed ( &options );

    // Determine the parity options from the parity bit flags in the termios structure.
    
    if ( options.c_cflag & PARENB )
    {
        if ( options.c_cflag & PARODD )
            parity = kOddParity;
        else
            parity = kEvenParity;
    }
    else
    {
        parity = kNoParity;
    }
        
    // Same for the data bit flags.
    
    if ( ( options.c_cflag & CSIZE ) == CS5 )
        dataBits = k5DataBits;
    else if ( ( options.c_cflag & CSIZE ) == CS6 )
        dataBits = k6DataBits;
    else if ( ( options.c_cflag & CSIZE ) == CS7 )
        dataBits = k7DataBits;
    else if ( ( options.c_cflag & CSIZE ) == CS8 )
        dataBits = k8DataBits;
    
    // Now for the stop bit flags. Note that the 1.5 stop bit combination
    // is not supported under MacOS.
    
    if ( options.c_cflag & CSTOPB )
        stopBits = k2StopBits;
    else
        stopBits = k1StopBits;
            
    // Return a successful result code.
    
    return true;
}

// SSSerial::setPortConfig() changes this serial port's baud rate, parity, data bits, and stop bits.
// Returns true if successful or false on failure (e.g. if the port is not opened.)

bool SSSerial::setPortConfig ( int baud, int parity, int dataBits, float stopBits )
{
    struct termios options;
    
    // Get the current serial port control options into a termios struct.
    // Return an error code on failure.
         
    if ( tcgetattr ( _port, &options ) == -1 )
        return false;
    
    // Set the baud rate.
       
    cfsetspeed ( &options, baud );
    
    // Set the partity bit flags in the termios structure by first turning them
    // all off, then turning on those which match the parity specified.
         
    if ( parity == kNoParity )
        options.c_cflag = ( options.c_cflag & ~( PARENB | PARODD ) );
    else if ( parity == kEvenParity )
        options.c_cflag = ( options.c_cflag & ~( PARENB | PARODD ) ) | PARENB;
    else if ( parity == kOddParity )
        options.c_cflag = ( options.c_cflag & ~( PARENB | PARODD ) ) | PARENB | PARODD;
        
    // Same for the data bit flags.
    
    if ( dataBits == k5DataBits )
        options.c_cflag = ( options.c_cflag & ~CSIZE ) | CS5;
    else if ( dataBits == k6DataBits )
        options.c_cflag = ( options.c_cflag & ~CSIZE ) | CS6;
    else if ( dataBits == k7DataBits )
        options.c_cflag = ( options.c_cflag & ~CSIZE ) | CS7;
    else if ( dataBits == k8DataBits )
        options.c_cflag = ( options.c_cflag & ~CSIZE ) | CS8;
    
    // Same for the stop bit flags. Note that 1.5 stop bits
    // is not supported under MacOS.
    
    if ( stopBits == k1StopBits )
        options.c_cflag = ( options.c_cflag & ~CSTOPB );
    else if ( stopBits == k2StopBits )
        options.c_cflag = ( options.c_cflag & ~CSTOPB ) | CSTOPB;

    // Now pass the changed termios options back to the serial driver.
    // Return an error code on failure.
    
    if ( tcsetattr ( _port, TCSANOW, &options ) == -1 )
        return false;
    
    // Return a successful result code if we succeeded.
    
    return true;
}

#endif // ! _WINDOWS

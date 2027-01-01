// Implementation of shim/compat.h.
// It redefines "long" and "export", so it has to come after the C++ headers.
#include <dirent.h>
#include <string>
#include <vector>
#include <algorithm>
#include "compat.h"

#undef fopen
#undef access

static std::string convertpath( const char* name ) {
	std::string path = name;
	std::replace( path.begin(), path.end(), '\\', '/' );
	return path;
}

FILE* compat_fopen( const char* name, const char* mode ) {
	// The C library here has no "t" flag:
	std::string m = mode;
	m.erase( std::remove( m.begin(), m.end(), 't' ), m.end() );
	return fopen( convertpath( name ).c_str(), m.c_str() );
}

int compat_access( const char* name, int mode ) {
	return access( convertpath( name ).c_str(), mode );
}

int filelength( int fd ) {
	struct stat st;
	return fstat( fd, &st ) == 0 ? (int)st.st_size : -1;
}

char* itoa( int value, char* text, int radix ) {
	sprintf( text, radix == 16 ? "%x" : "%d", value );
	return text;
}

char* strlwr( char* text ) {
	for( char* p = text; *p; p++ )
		*p = (char)tolower( (unsigned char)*p );
	return text;
}

char* strupr( char* text ) {
	for( char* p = text; *p; p++ )
		*p = (char)toupper( (unsigned char)*p );
	return text;
}

// The game only ever runs one search at a time.
static std::vector<std::string> Found;
static size_t Foundnext = 0;

// Patterns are always "*.ext":
static bool matches( const char* name, const std::string& pattern ) {
	std::string ext = pattern.substr( pattern.find( '*' )+1 );
	size_t len = strlen( name );
	return ext == ".*" || (len >= ext.size() &&
		strcasecmp( name+len-ext.size(), ext.c_str() ) == 0);
}

static bool lessnocase( const std::string& a, const std::string& b ) {
	return strcasecmp( a.c_str(), b.c_str() ) < 0;
}

int _findfirst( const char* pattern, _finddata_t* data ) {
	std::string path = convertpath( pattern ), dir = ".";
	size_t slash = path.rfind( '/' );
	if( slash != std::string::npos ) {
		dir = path.substr( 0, slash );
		path = path.substr( slash+1 );
	}
	Found.clear();
	Foundnext = 0;
	if( DIR* d = opendir( dir.c_str() ) ) {
		while( dirent* e = readdir( d ) )
			if( e->d_name[0] != '.' && strlen( e->d_name ) < sizeof( data->name ) &&
				matches( e->d_name, path ) )
				Found.push_back( e->d_name );
		closedir( d );
	}
	// Windows returns names in alphabetical order:
	std::sort( Found.begin(), Found.end(), lessnocase );
	return _findnext( 1, data ) == 0 ? 1 : -1;
}

int _findnext( int, _finddata_t* data ) {
	if( Foundnext >= Found.size() )
		return -1;
	strcpy( data->name, Found[Foundnext++].c_str() );
	return 0;
}

int _findclose( int ) {
	Found.clear();
	return 0;
}

// Small MSVC/Win32 compatibility layer for building the game with clang.
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include <time.h>
#include <ctype.h>
#include <unistd.h>
#include <stdint.h>
#include <sys/stat.h>

#define __cdecl
#define strcmpi strcasecmp
#define stricmp strcasecmp

#define _strnicmp strncasecmp
#define export export_ // state_s::export, a keyword in C++

char* strlwr( char* text );
char* strupr( char* text );

// The game builds paths with backslashes ("lev\\x.lev").
FILE* compat_fopen( const char* name, const char* mode );
int compat_access( const char* name, int mode );
#define fopen compat_fopen
#define access compat_access

int filelength( int fd );
char* itoa( int value, char* text, int radix );

// _findfirst family: matching ignores case, as on Windows.
struct _finddata_t {
	char name[260];
};
int _findfirst( const char* pattern, _finddata_t* data );
int _findnext( int handle, _finddata_t* data );
int _findclose( int handle );

// The data files contain 32 bit longs, and the code assumes sizeof(long) == 4.
#define long int

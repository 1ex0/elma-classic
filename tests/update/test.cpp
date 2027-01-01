// Tries port/update.cpp with the server of run.sh. test <want> [file]
//   want: new, none, or a part of the message of the error
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <time.h>
#include "../../port/console.h"
#include "../../port/update.h"

cu64 con_nanosec( void ) {
	struct timespec t;
	clock_gettime( CLOCK_MONOTONIC, &t );
	return t.tv_sec*1000000000ull+t.tv_nsec;
}
int con_random( void*, unsigned char* out, size_t size ) { arc4random_buf( out, size ); return 0; }

static int Calls = 0, Stopat = -1;
static bool progress( int, int ) { return ++Calls != Stopat; }

int main( int argc, char** argv ) {
	newrelease r;
	std::string got;
	if( getenv( "STOP" ) ) Stopat = 1;
	int n = update_check( &r, "elma-test.bin", progress );
	if( n == 0 ) got = "none";
	else if( n < 0 ) got = update_error();
	else {
		FILE* h = fopen( "now.bin", "wb" ); fputs( "old", h ); fclose( h );
		if( !update_download( &r, "now.bin.new", progress ) ) {
			got = update_error();
			if( fopen( "now.bin.new", "rb" ) ) got = "the bad file is still there";
		}
		else {
			got = con_replacefile( "now.bin", "now.bin.new" ) ? "new" : "not replaced";
			if( system( "cmp -s now.bin good.bin && [ ! -e now.bin.old ] && [ ! -e now.bin.new ]" ) ) got = "wrong file";
		}
	}
	bool ok = strstr( got.c_str(), argv[1] ) != NULL;
	printf( "%s: %s\n", ok ? "ok" : "FAILED", got.c_str() );
	return !ok;
}

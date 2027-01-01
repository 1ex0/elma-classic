// Tries port/update.cpp with the server of run.sh. test <want> [quiet]
//   quiet: the check in the background, "new" or "none" and no word about failures
//   want: new, none, or a part of the message of the error
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <time.h>
#include <unistd.h>
#include <thread>
#include "../../port/console.h"
#include "../../port/update.h"

cu64 con_nanosec( void ) {
	struct timespec t;
	clock_gettime( CLOCK_MONOTONIC, &t );
	return t.tv_sec*1000000000ull+t.tv_nsec;
}
int con_random( void*, unsigned char* out, size_t size ) { arc4random_buf( out, size ); return 0; }

bool con_netopen( void ) { return true; }
void con_netclose( void ) {}
static std::thread Thread;
bool con_thread( void (*run)( void ) ) { Thread = std::thread( run ); return true; }
void con_threadwait( void ) { Thread.join(); }

static bool progress( int, int ) { return true; }

int main( int argc, char** argv ) {
	newrelease r;
	std::string got;
	if( argc > 2 && !strcmp( argv[2], "quiet" ) ) {
		update_start( "elma-test.bin" );
		for( int i = 0; i < 100 && update_running(); i++ )
			usleep( 50000 );
		const newrelease* f = update_found();
		got = update_running() ? "still running" : f ? "new" : "none";
		update_finish();
		if( got != argv[1] ) printf( "FAILED in the background: %s\n", got.c_str() );
		return got != argv[1];
	}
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

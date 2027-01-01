// A console without a screen: runs a script of port/console_test.h and films it.
//   film <folder with elma.res, lgr and test/script.txt>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "../console.h"

static cu32 Pixels[SCREENX*SCREENY];

cu32 con_color( int r, int g, int b ) { return (r << 16) | (g << 8) | b; }
bool con_beginframe( confb* fb ) {
	fb->p = Pixels;
	fb->xstep = 1;
	fb->ystep = SCREENX;
	return true;
}
void con_endframe( void ) {}
bool con_running( void ) { return true; }
void con_readpads( gamepad pads[2], contouch* touch ) {
	memset( pads, 0, 2*sizeof( gamepad ) );
	touch->down = 0;
}
cu64 con_nanosec( void ) {
	struct timespec t;
	clock_gettime( CLOCK_MONOTONIC, &t );
	return t.tv_sec*1000000000ull+t.tv_nsec;
}
void con_sleep_ms( int ms ) { usleep( ms*1000 ); }
bool con_audioopen( void ) { return false; }
cs16* con_audiobuffer( void ) { return NULL; }
void con_audioqueue( cs16* buffer, int samples ) {}
int con_audiorate( void ) { return 11025; }
bool con_keyboard( const char* title, int maxlen, char* out, int outsize ) { return false; }
void con_closeall( void ) {}
void con_showerror( const char* text ) { fprintf( stderr, "%s\n", text ); }
const char* con_testdir( void ) { return "test"; }

int main( int argc, char** argv ) {
	if( argc != 2 || chdir( argv[1] ) != 0 )
		return fprintf( stderr, "usage: film <folder>\n" ), 1;
	con_rungame();
}

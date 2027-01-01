// A backend for port/console.cpp that shows and plays nothing: the tools here
// use the game's own code to draw the levels, but never open a window.

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../../../port/console.h"

cu32 con_color( int r, int g, int b ) { return (r << 16) | (g << 8) | b; }
bool con_beginframe( confb* fb ) { return false; }
void con_endframe( void ) {}
bool con_running( void ) { return true; }
void con_readpads( gamepad pads[2], contouch* touch ) {
	pads[0].buttons = pads[1].buttons = 0;
	pads[0].x = pads[0].y = pads[1].x = pads[1].y = 0;
	touch->down = 0;
}
cu64 con_nanosec( void ) { return clock_gettime_nsec_np( CLOCK_MONOTONIC ); }
void con_sleep_ms( int ms ) {}
bool con_audioopen( void ) { return false; }
cs16* con_audiobuffer( void ) { return NULL; }
void con_audioqueue( cs16* buffer, int samples ) {}
int con_audiorate( void ) { return 11025; }
bool con_keyboard( const char* title, int maxlen, char* out, int outsize ) { return false; }
void con_closeall( void ) {}
void con_showerror( const char* text ) { fprintf( stderr, "%s\n", text ); }
const char* con_testdir( void ) { return "."; }

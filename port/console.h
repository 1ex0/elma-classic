// Shared by the console ports (console/switch, vita, 3ds). port/console.cpp holds
// everything that does not depend on the machine. A port implements con_*.
#ifndef PORT_CONSOLE_H
#define PORT_CONSOLE_H

#include <stdint.h>

typedef uint64_t cu64;
typedef uint32_t cu32;
typedef int16_t cs16;

// Buttons by position and meaning, not by the names printed on them. V_A is
// the button that confirms on that console, V_B the one that goes back.
enum {
	V_UP = 1, V_DOWN = 2, V_LEFT = 4, V_RIGHT = 8,
	V_A = 0x10, V_B = 0x20, V_X = 0x40, V_Y = 0x80,
	V_L = 0x100, V_R = 0x200, V_ZL = 0x400, V_ZR = 0x800,
	V_PLUS = 0x1000, V_MINUS = 0x2000, V_LS = 0x4000, V_RS = 0x8000
};

struct gamepad {
	cu32 buttons;  // V_*
	int x, y;      // Left stick, -32767 - 32767, y grows upwards
};

struct contouch {
	int down;
	double x, y;   // In editor pixels, 640x480
};

// The screen: pixel (x,y) is at p[x*xstep + y*ystep].
struct confb {
	cu32* p;
	int xstep, ystep;
};

// ---- What a port has to provide:

cu32 con_color( int r, int g, int b );         // 0 - 255 each
bool con_beginframe( confb* fb );              // false: nothing to draw on
void con_endframe( void );
bool con_running( void );                      // false: the system closes the game
void con_readpads( gamepad pads[2], contouch* touch );
cu64 con_nanosec( void );
void con_sleep_ms( int ms );
bool con_audioopen( void );
// Returns a free buffer for CON_SOUNDMAX stereo samples or NULL:
cs16* con_audiobuffer( void );
void con_audioqueue( cs16* buffer, int samples );
int con_audiorate( void );
// Shows the keyboard of the system. false: cancelled
bool con_keyboard( const char* title, int maxlen, char* out, int outsize );
void con_closeall( void );                     // Before exit
void con_showerror( const char* text );        // Waits for a button
const char* con_testdir( void );               // For the scripted tests

// ---- What console.cpp offers to ports:

#define CON_SOUNDMAX 2560

// Opens the game in the current directory and runs it, never returns:
void con_rungame( void );

// A second screen (3DS) draws itself from these:
extern gamepad Pads[2];
void con_tapkey( int dik );                    // Presses a key for a moment
extern int Conrestart;                         // Set: leave the level, play again

// The editor is open and uses the pointer:
int con_mousemode( void );

#ifdef CON_SECONDSCREEN
// Called after the main picture is ready. front: the picture of the menu or
// editor with pitch bytes per row.
void con_secondscreen( const unsigned char* front, int pitch, const cu32* palette );
#endif

#endif

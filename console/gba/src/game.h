// What the parts of the GBA version offer to each other.
#ifndef GAME_H
#define GAME_H

#include "gba.h"
#include "phys.h"

#define GAMEPACK (*(const pack*)Packdata)

// Keys of the GBA:
enum { K_A = 1, K_B = 2, K_SELECT = 4, K_START = 8, K_RIGHT = 16, K_LEFT = 32,
	K_UP = 64, K_DOWN = 128, K_R = 256, K_L = 512 };

// Cycles of the parts of a frame, only in a build with "make PROFILE=1":
#ifdef PROFILE
extern uint32_t Laps[16];
void lap( int part );
#define LAP( i ) lap( i )
#else
#define LAP( i )
#endif

// main.cpp
extern volatile uint32_t Frames;      // VBlanks since the start
void waitframe( void );
int readkeys( void );                 // Held now
extern int Pressed;                   // Went down since the last call of readkeys
int formattime( int hundredths, char* text );  // "01:23:45", returns the length
int playlevel( int level );           // RUNNING: the player left
int playreplay( void );               // The ride in Ride; 0: the player left

struct ride {                         // Keys of every step, run length coded
	int32_t level, time, runs, steps;
	char player[12];
	struct { uint8_t keys, count; } run[12000];
};
extern ride Ride;

// video.cpp
void video_game( int level );         // Sets everything up, the screen stays black
void video_scene( int rest, int busy ); // Draws the bike, objects: into buffers. rest: 0 - 65535 of a step
void video_show( void );              // After VBlank: buffers to the screen
void video_menu( const packscreen* s ); // A picture with a text layer
void video_fade( int level );         // 0: normal - 16: black
extern int Minimapon, Timeron, Besttime;
// Text on the menu screen:
void text_clear( void );
int text_width( const char* s );
void text_write( int x, int y, const char* s );
void text_center( int y, const char* s );
void text_helmet( int x, int y );     // x < 0: hide
void text_show( void );               // Waits for VBlank

// sound.cpp
void sound_init( void );
void sound_vblank( void );
void sound_engine( int on );
void sound_gas( int gas, int pitch, int friction );  // pitch: 65536 - 131072, friction: 0 - 256
void sound_effect( int sample, int volume );          // 0 - 256
void sound_stop( void );

// save.cpp
#define MAXPLAYERS 8
#define MAXTIMES 5
#define REPLAYS 6
#define REPLAYRUNS 1900
struct player {
	char name[12];
	uint8_t done;                     // Levels that are finished or skipped
	uint8_t skipped[7];               // Bits
};
struct besttimes { uint32_t t[MAXTIMES]; };  // hundredths*16+player, 0: none
struct savedata {
	uint32_t magic;
	uint8_t players, current, sound, minimap, timer, pad[3];
	player p[MAXPLAYERS];
	besttimes best[PACKLEVELS];
};
extern savedata Save;
void save_load( void );
int save_store( void );                        // 0: failed
int save_addtime( int level, int hundredths );  // Place, 0 is the best, -1: none
int replay_info( int slot, int* level, int* time, char* player );  // 0: empty
int replay_store( int slot );                  // 0: too long, -1: failed
int replay_load( int slot );
#ifdef BATTERYLESS
int save_slow( void );                         // save_store would write to the flash now
int save_flash( void );                        // The flash is used, not the SRAM
const char* save_place( void );
#else
static inline int save_flash( void ) { return 0; }
static inline int save_slow( void ) { return 0; }
#endif

// menu.cpp
void menus( void );

#endif

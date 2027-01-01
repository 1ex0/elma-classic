// The physics of the original game, see phys.cpp.
#ifndef PHYS_H
#define PHYS_H

#include <stdint.h>
#include "pack.h"

// The length of a step in the time of the game, and the steps in a second of
// real time are fixed: 182*0.0024/0.0055 = 79.42
#define PHYS_DT 0.0055
#define PHYS_TIMEUNIT (182.0*0.0024)

enum { KEY_GAS = 1, KEY_BRAKE = 2, KEY_VOLTLEFT = 4, KEY_VOLTRIGHT = 8, KEY_TURN = 16 };
enum { RUNNING = 0, DEAD, FINISHED };

struct physwheel { int32_t x, y, vx, vy; double angle; };

// What the rest of the game sees, 16.16 fixed point:
struct physview {
	int32_t x, y, vx, vy;       // The bike
	double angle;
	physwheel left, right;
	int32_t riderx, ridery, ridervx, ridervy;
	int backwards, gravity;     // hatra_f, gravirany
	int voltleft;               // Direction of the last volt
	double volttime, turntime, viewturntime, viewturnfrom;
	int viewbackwards;
	double enginespeed;         // omega of the driven wheel
	double friction;
};

extern unsigned char Active[52];  // Objects that are still there
extern int Apples;                // Eaten so far
extern double Time;               // In the time of the game

// Sounds the last steps asked for:
struct physsound { int id; int volume; };  // WAV_*, 0 - 255
extern physsound Sounds[8];
extern int Soundnum;

void phys_start( const unsigned char* pack, int level );
int phys_step( int keys );        // RUNNING, DEAD, FINISHED
void phys_view( physview* v );
uint32_t phys_hash( void );       // Of all bits of the state
int phys_hundredths( void );      // Time as the game shows it
void phys_error( const char* text );  // To be provided

#endif

// The touch screen of the 3DS port: level map, records and buttons.
#ifndef BOTTOM_H
#define BOTTOM_H
#include "../../port/console.h"

#define BOTX 320
#define BOTY 240

// Draws the whole screen, fb is BOTX x BOTY:
void bottom_draw( confb* fb, const unsigned char* front, int pitch, const cu32* palette );
// Handles the stylus. Returns buttons (V_*) it stands for:
cu32 bottom_touch( int down, int x, int y );

#endif

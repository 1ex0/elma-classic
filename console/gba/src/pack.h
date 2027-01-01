// Layout of the data that tools/bake.cpp makes for the ROM. All positions are
// byte offsets from the start of the pack. Same layout on the host and on the
// ARM7: little endian, doubles aligned to 8.
#ifndef PACK_H
#define PACK_H

#include <stdint.h>

#define PACKLEVELS 54
#define PACKSKIES 3

// A line of the ground as in SZAKASZ.H, and the box a wheel has to be in to
// touch it (16.16 fixed point):
struct packline {
	double x, y, vx, vy, ex, ey, length;
	int32_t x1, y1, x2, y2;
};

struct packobject {
	double x, y;       // y grows upwards
	int32_t type;      // T_* of TOPOL.H
	int32_t food;      // KT_*
	int32_t picture;   // Index of the food animation
	int32_t phase;     // 0 - 1023, of the bobbing
};

struct packlevel {
	char name[32];
	double originx, originy;  // Corner of the grid
	double startx, starty;    // Position of the T_KEZDO object
	uint32_t lines, cells, cellitems, objects;
	int32_t linenum, xdim, ydim, objectnum, apples;

	// Pictures. Pixel of a point: x*24-pixelx, -y*24-pixely
	int32_t pixelx, pixely;
	int32_t tilesx, tilesy;   // Multiples of 4
	// Two layers, behind and before the bike. A map has an uint16_t for every
	// 4x4 tiles, the index of a block of 16 uint16_t tile indexes:
	uint32_t map[2];
	uint32_t blocks;
	uint32_t tiles;           // 64 bytes each, 0 is empty
	int32_t tilenum;
	int32_t sky;
	uint32_t minimap;         // 4 bits per pixel, lines of whole words, 0: ground, 1: sky
	int32_t minix, miniy;     // Size, 2 pixels for a meter
};

struct packsky {
	uint32_t tiles, map;      // 4 bit tiles, 32x20
	int32_t tilenum;
	uint16_t colors[16];
};

struct packpart {             // A piece of the bike
	uint32_t pixels;          // 8 bit tiles
	int32_t size;             // 16, 32 or 64
	int32_t w, h;             // Size of the picture in the middle of it
};

enum { PART_WHEEL, PART_SUSP1, PART_SUSP2, PART_BODY, PART_HEAD, PART_THIGH,
	PART_LEG, PART_TORSO, PART_UPARM, PART_FOREARM, PARTNUM };

struct packanim {
	uint32_t pixels;          // Frames of 32x32, 8 bit tiles
	int32_t frames;
};

enum { ANIM_KILLER, ANIM_EXIT, ANIM_FOOD1, ANIMNUM = ANIM_FOOD1+2 };

struct packglyph {
	uint32_t pixels;          // 1 byte per pixel, 0 - 15
	int8_t w, h, y, pad;
};

struct packscreen {           // 240x160 picture
	uint32_t tiles, map;
	int32_t tilenum;
	uint16_t colors[256];
};

enum { SAMPLE_START, SAMPLE_IDLE, SAMPLE_REV, SAMPLE_GAS, SAMPLE_FRICTION,
	SAMPLE_BUMP, SAMPLE_DEAD, SAMPLE_WIN, SAMPLE_EAT, SAMPLE_TURN, SAMPLE_VOLT,
	SAMPLENUM };

struct packsample {
	uint32_t data;            // int8_t
	int32_t size;
	int32_t volume;           // 8.8
};

struct pack {
	uint32_t magic, size;
	uint16_t bgcolors[256], objcolors[256];
	packlevel levels[PACKLEVELS];
	packsky skies[PACKSKIES];
	packpart parts[PARTNUM];
	packanim anims[ANIMNUM];
	packglyph glyphs[128];
	packscreen title, menu;
	uint32_t helmet;          // Frames of 32x32, 8 bit tiles, in menu colors
	int32_t helmetframes;
	packsample samples[SAMPLENUM];
};

#define PACKMAGIC 0x31414d45

#endif

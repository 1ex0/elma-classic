// Takes the place of ALL.H when the original physics is compiled for the GBA
// (or for the host, to compare): only what LEPTET, BEALLIT, UTKOZES, VEKT2 and
// ADATOK need. Included by phys.cpp only.
#ifndef ALL_GBA_H
#define ALL_GBA_H

#include <stddef.h>
#include <string.h>
#include "trig.h"
#include "pack.h"

void hiba( const char* text1, const char* text2 = NULL, const char* text3 = NULL );

#include "../../../src/VEKT2.H"
#include "../../../src/KOR.H"
#define SCREENZOOM 0.5
#include "../../../src/ADATOK.H"
#include "../../../src/BEALLIT.H"
#include "../../../src/LEPTET.H"
#include "../../../src/UTKOZES.H"
#include "../../../src/UTKOZES2.H"

// The part that runs in every step goes to the fast memory:
#ifdef __arm__
#define FAST __attribute__(( section( ".iwram.text" ), long_call ))
void leptet( motorst*, double, double, int, int, int, int ) FAST;
int vizsgalat( motorst* ) FAST;
void beallit( kor*, vekt2, double, double, int ) FAST;
void beallitvezeto( motorst*, vekt2, vekt2, vekt2, double ) FAST;
int talppontkereses( vekt2, double, vekt2*, vekt2*, vonal**, vonal** ) FAST;
int utkozikesprite( vekt2, double ) FAST;
#endif

extern double K_pi, K_pip2;
enum { T_CEL = 1, T_KAJA, T_HALALOS, T_KEZDO };
enum { KT_NORMAL, KT_UP, KT_DOWN, KT_LEFT, KT_RIGHT };
enum { WAV_UTODES = 1, WAV_TORES, WAV_SIKER, WAV_EVES, WAV_FORDULAS, WAV_UGRAS1, WAV_UGRAS2 };
void startwavegyujto( int wavazonosito, double hangero, int objszam );

// Same fields as in SZAKASZ.H, a line of the pack can be used as it is:
struct vonal {
	vekt2 r, v, egyseg;
	double hossz;
	int32_t x1, y1, x2, y2;
};

class szakaszok {
public:
	void felsorolasreset( vekt2 r );
	vonal* getnext( void );
};
extern szakaszok* Pszak;

struct kerek { int tipus, aktiv; };
class topol {
public:
	kerek* getptrkerek( int index );
};
extern topol* Ptop;

struct state_s { int minibike; };
extern state_s* State;

#endif

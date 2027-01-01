// The same rides on the GBA and on the host, with random keys. The hash covers
// every bit of the state after every step.
#include "phys.h"

#define TESTSTEPS 400

struct physresult {
	uint32_t hash;
	int32_t steps, apples, deaths;
	float x, y;
};

static uint32_t Testrandom;
static uint32_t testrandom( void ) {
	Testrandom = Testrandom*1664525u+1013904223u;
	return Testrandom >> 16;
}

static int testkeys( int keys ) {
	// Mostly gas, a key changes every 16 steps on average:
	if( testrandom() & 15 )
		return keys & ~(KEY_TURN | KEY_VOLTLEFT | KEY_VOLTRIGHT);
	static const unsigned char what[16] = { KEY_GAS, KEY_GAS, KEY_GAS, KEY_GAS, KEY_GAS,
		KEY_GAS, KEY_GAS | KEY_VOLTLEFT, KEY_GAS | KEY_VOLTRIGHT, KEY_VOLTLEFT,
		KEY_VOLTRIGHT, KEY_BRAKE, KEY_BRAKE, KEY_TURN, KEY_GAS | KEY_TURN, 0, KEY_GAS };
	return what[testrandom() & 15];
}

static void physride( const unsigned char* pack, int level, int steps, physresult* r ) {
	Testrandom = level*7919+1;
	r->hash = 2166136261u;
	r->steps = r->apples = r->deaths = 0;
	phys_start( pack, level );
	int keys = 0;
	while( r->steps < steps ) {
		keys = testkeys( keys );
		int state = phys_step( keys );
		r->steps++;
		Soundnum = 0;
		r->hash = (r->hash ^ phys_hash())*16777619u;
		if( state != RUNNING ) {
			r->apples += Apples;
			r->deaths++;
			phys_start( pack, level );
		}
	}
	r->apples += Apples;
	physview v;
	phys_view( &v );
	r->x = v.x/65536.0f;
	r->y = v.y/65536.0f;
}

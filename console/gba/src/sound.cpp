// Mixer: 8 bit, 10512 Hz, so a frame is exactly 176 samples. The states of the
// engine are those of W_HHIGH.CPP: start, idle, revving up, gas with a changing
// pitch.

#include "game.h"

#define FRAMESAMPLES 176
#define TIMERCYCLES 1596

static int8_t Buffer[2][FRAMESAMPLES] __attribute__(( aligned( 4 ) ));
static int16_t Mixed[FRAMESAMPLES];
static int Half = 0;

struct voice {
	const int8_t* data;
	uint32_t pos, size, step;   // 16.16 / whole / 16.16
	int volume, loop;
};

static voice Engine, Before, Friction, Effects[3];
static int Running = 0, State = 0, Gas = 0, Pitch = 65536, Frictionwanted = 0, Fade = 0;
static const packsample* Samples;

static void setvoice( voice* v, int sample, int volume, int loop ) {
	const packsample* s = &Samples[sample];
	v->data = (const int8_t*)Packdata+s->data;
	v->pos = 0;
	v->size = s->size;
	v->step = 65536;
	v->volume = s->volume*volume >> 8;
	v->loop = loop;
}

// The volume goes from v1 to v2 (8.8) during the frame:
IWRAMCODE __attribute__(( noinline )) static void mix( int16_t* d, voice* v, int v1, int v2 ) {
	int left = FRAMESAMPLES;
	int volume = v1 << 8, dv = ((v2-v1) << 8)/FRAMESAMPLES;
	uint32_t whole = v->pos >> 16, part = v->pos & 0xffff, step = v->step;
	const int8_t* data = v->data;
	while( left > 0 ) {
		// As many as surely fit before the end, without a check for each:
		int n = ((v->size-whole) << 14)/((step >> 2)+1);
		if( n < 1 )
			n = 1;
		if( n > left )
			n = left;
		left -= n;
		const int8_t* p = data+whole;
		if( dv == 0 ) {
			int k = volume >> 8;
			do {
				*d++ += *p*k >> 4;
				part += step;
				p += part >> 16;
				part &= 0xffff;
			} while( --n );
		}
		else
			do {
				*d++ += *p*(volume >> 8) >> 4;
				volume += dv;
				part += step;
				p += part >> 16;
				part &= 0xffff;
			} while( --n );
		whole = p-data;
		if( whole >= v->size ) {
			if( !v->loop ) {
				v->data = 0;
				return;
			}
			whole -= v->size;
		}
	}
	v->pos = (whole << 16) | part;
}

IWRAMCODE __attribute__(( noinline )) static void finish( int8_t* d, const int16_t* s ) {
	for( int i = 0; i < FRAMESAMPLES; i++ ) {
		// 1.5 times louder than the original, for the small speaker:
		int v = (s[i]*3) >> 5;
		*d++ = (int8_t)(v > 127 ? 127 : v < -128 ? -128 : v);
	}
}

enum { ST_OFF, ST_START, ST_IDLE, ST_REV, ST_GAS };

static void change( int state, int sample, int loop ) {
	Before = Engine;
	setvoice( &Engine, sample, 256, loop );
	State = state;
	Fade = 1;
}

static void engine( void ) {
	if( !Running )
		return;
	switch( State ) {
		case ST_OFF:
			setvoice( &Engine, SAMPLE_START, 256, 0 );
			State = ST_START;
			break;
		case ST_START:
			if( !Engine.data ) {
				change( ST_IDLE, SAMPLE_IDLE, 1 );
				Fade = 0;
			}
			break;
		case ST_IDLE:
			if( Gas )
				change( ST_REV, SAMPLE_REV, 0 );
			break;
		case ST_REV:
			if( !Engine.data ) {
				change( ST_GAS, SAMPLE_GAS, 1 );
				Fade = 0;
			}
			break;
		case ST_GAS:
			if( !Gas )
				change( ST_IDLE, SAMPLE_IDLE, 1 );
			else {
				// A quarter of the way in every frame, no jumps:
				int step = (int)Engine.step;
				Engine.step = step+((Pitch-step) >> 2);
			}
			break;
	}
	if( Fade ) {
		if( Before.data )
			mix( Mixed, &Before, Before.volume, 0 );
		mix( Mixed, &Engine, 0, Engine.volume );
		Fade = 0;
	}
	else if( Engine.data )
		mix( Mixed, &Engine, Engine.volume, Engine.volume );
}

// From the interrupt, in every frame. The half that starts now was mixed in
// the last frame:
void sound_vblank( void ) {
	if( Half == 0 ) {
		DMACNT( 1 ) = 0;
		DMASAD( 1 ) = (uint32_t)Buffer[0];
		DMADAD( 1 ) = FIFO_A;
		DMACNT( 1 ) = 0xb6000000; // At every request of the FIFO, 4 words
	}
	Half ^= 1;
	uint32_t* m = (uint32_t*)Mixed;
	for( int i = 0; i < FRAMESAMPLES/2; i++ )
		m[i] = 0;
	engine();
	if( Friction.data ) {
		static int now = 0;
		int next = now+((Frictionwanted-now) >> 1);
		if( Frictionwanted < 26 && next < 26 )
			next = 0;
		if( now || next )
			mix( Mixed, &Friction, now*Friction.volume >> 8, next*Friction.volume >> 8 );
		now = next;
	}
	for( int i = 0; i < 3; i++ )
		if( Effects[i].data )
			mix( Mixed, &Effects[i], Effects[i].volume, Effects[i].volume );
	finish( Buffer[Half], Mixed );
}

void sound_init( void ) {
	Samples = GAMEPACK.samples;
	SOUNDCNT_X = 0x80;
	SOUNDCNT_H = 0x0b04; // A: full volume, both sides, timer 0
	SOUNDCNT_L = 0;
	setvoice( &Friction, SAMPLE_FRICTION, 256, 1 );
	TMDATA( 0 ) = 65536-TIMERCYCLES;
	TMCNT( 0 ) = 0x80;
}

void sound_engine( int on ) {
	Running = on && Save.sound;
	State = ST_OFF;
	Gas = Frictionwanted = 0;
	Pitch = 65536;
}

void sound_gas( int gas, int pitch, int friction ) {
	Gas = gas;
	Pitch = pitch;
	Frictionwanted = Save.sound ? friction : 0;
}

void sound_effect( int sample, int volume ) {
	if( !Save.sound )
		return;
	for( int i = 0; i < 3; i++ )
		if( !Effects[i].data ) {
			voice v;
			setvoice( &v, sample, volume, 0 );
			const int8_t* data = v.data;
			v.data = 0;
			Effects[i] = v;
			Effects[i].data = data; // Last: the interrupt looks at it
			return;
		}
}

void sound_stop( void ) {
	sound_engine( 0 );
	for( int i = 0; i < 3; i++ )
		Effects[i].data = 0;
}

// Start, interrupt, and the loop of a game.

#include "game.h"

enum { WAV_UTODES = 1, WAV_TORES, WAV_SIKER, WAV_EVES, WAV_FORDULAS, WAV_UGRAS1, WAV_UGRAS2 };

volatile uint32_t Frames = 0;
volatile uint32_t Shown = 0;          // Pictures of the game so far, for tests
int Pressed = 0;
ride Ride EWRAMBSS;

#ifdef PROFILE
uint32_t Laps[16];
static uint32_t Lapstart;
static uint32_t cycles( void ) {
	uint32_t h = TMDATA( 3 ), l = TMDATA( 2 );
	if( h != TMDATA( 3 ) )
		return cycles();
	return (h << 16) | l;
}
void lap( int part ) {
	uint32_t c = cycles();
	Laps[part] += c-Lapstart;
	Lapstart = cycles();
}
#endif

extern "C" void interrupt( void ); // softfp.s

extern "C" IWRAMCODE void vblank( void ) {
	IF = 1;
	BIOSIF |= 1;
	Frames = Frames+1;
#ifdef PROFILE
	uint32_t c = cycles();
#endif
	sound_vblank();
#ifdef PROFILE
	c = cycles()-c;
	Laps[15] += c;
	Lapstart += c;
#endif
}

void waitframe( void ) {
	// Halts the processor until the next VBlank:
	asm volatile( "mov r0, #1\n mov r1, #1\n swi 4\n" : : : "r0", "r1", "r2", "r3", "cc", "memory" );
}

int readkeys( void ) {
	static int before = 0x3ff;
	int k = ~KEYINPUT & 0x3ff;
	Pressed = k & ~before;
	before = k;
	return k;
}

int formattime( int t, char* d ) {
	int v[3] = { t/6000%100, t/100%60, t%100 };
	for( int i = 0; i < 3; i++ ) {
		d[i*3] = (char)('0'+v[i]/10);
		d[i*3+1] = (char)('0'+v[i]%10);
		d[i*3+2] = i < 2 ? ':' : 0;
	}
	return 8;
}

void phys_error( const char* text ) {
	sound_stop();
	video_menu( &GAMEPACK.menu );
	text_center( 60, "Error" );
	text_center( 80, text );
	text_show();
	video_fade( 0 );
	for( ;; )
		waitframe();
}

static void sounds( void ) {
	static const uint8_t which[8] = { 0, SAMPLE_BUMP, SAMPLE_DEAD, SAMPLE_WIN, SAMPLE_EAT,
		SAMPLE_TURN, SAMPLE_VOLT, SAMPLE_VOLT };
	for( int i = 0; i < Soundnum; i++ )
		sound_effect( which[Sounds[i].id & 7], Sounds[i].volume );
	Soundnum = 0;
}

// 2-exp(-x), x in eighths, 16.16:
struct pitchtable {
	int v[34];
	constexpr pitchtable() : v() {
		double e = 1.0;
		for( int i = 0; i < 34; i++ ) {
			v[i] = (int)((2.0-e)*65536.0);
			e *= 0.8824969025845955;
		}
	}
};
static constexpr pitchtable Pitches;

static void enginesound( int keys ) {
	physview v;
	phys_view( &v );
	int speed = (int)(v.enginespeed*0.2); // omega*0.025 in eighths
	speed = speed < 0 ? -speed : speed;
	double f = v.friction;
	int friction = f >= 1.0 ? 256 : f > 0.0 ? (int)(f*256.0) : 0;
	sound_gas( keys & KEY_GAS, Pitches.v[speed > 33 ? 33 : speed], friction );
}

static void record( int keys ) {
	Ride.steps++;
	if( Ride.runs > 0 ) {
		int last = Ride.runs-1;
		if( Ride.run[last].keys == keys && Ride.run[last].count < 255 ) {
			Ride.run[last].count++;
			return;
		}
	}
	if( Ride.runs < 12000 ) {
		Ride.run[Ride.runs].keys = (uint8_t)keys;
		Ride.run[Ride.runs].count = 1;
		Ride.runs++;
	}
}

// The loop for playing and for replays. The physics has steps of a fixed
// length, 1.3297 of them in a frame of the screen (see phys.h), so it may take
// as long as it needs: what is drawn is always in real time.
#define STEPSPERFRAME 87146  // 16.16: 79.4182/59.7275

static int loop( int level, int replay ) {
	phys_start( Packdata, level );
	Besttime = (int)(Save.best[level].t[0] >> 4);
	video_fade( 16 );
	video_game( level );
	sound_engine( 1 );
	uint32_t owed = 0, last = Frames;
	int run = 0, runpos = 0, fade = 16, state = RUNNING, held = 0;
	for( ;; ) {
		LAP( 0 );
		// Steps:
		uint32_t now = Frames, passed = now-last;
		last = now;
		owed += (passed > 4 ? 4 : passed)*STEPSPERFRAME;
		int k = readkeys();
		if( Pressed & K_SELECT )
			Minimapon = !Minimapon;
		if( (Pressed & K_START) || (replay && (Pressed & K_B)) ) {
			sound_stop();
			return RUNNING;
		}
		int keys = 0;
		if( !replay ) {
			if( k & (K_A | K_UP) ) keys |= KEY_GAS;
			if( k & (K_B | K_DOWN) ) keys |= KEY_BRAKE;
			if( k & K_LEFT ) keys |= KEY_VOLTLEFT;
			if( k & K_RIGHT ) keys |= KEY_VOLTRIGHT;
			if( k & (K_L | K_R) ) keys |= KEY_TURN;
			held |= Pressed & (K_L | K_R);
			if( held )
				keys |= KEY_TURN; // Not to miss a short one
		}
		int steps = 0;
		while( owed >= 65536 && state == RUNNING ) {
			owed -= 65536;
			steps++;
			if( replay ) {
				if( run >= Ride.runs ) {
					sound_stop();
					return DEAD;
				}
				keys = Ride.run[run].keys;
				if( ++runpos >= Ride.run[run].count ) {
					run++;
					runpos = 0;
				}
			}
			else
				record( keys );
			state = phys_step( keys );
			held = 0;
		}
		LAP( 1 );
		sounds();
		enginesound( keys );
		LAP( 2 );
		video_scene( state == RUNNING ? owed : 0, steps > 1 );
		LAP( 9 );
		waitframe();
		LAP( 10 );
		video_show();
		Shown = Shown+1;
		if( fade > 0 ) {
			fade -= 2;
			video_fade( fade );
		}
		if( state != RUNNING ) {
			sound_engine( 0 );
			sound_effect( state == FINISHED ? SAMPLE_WIN : SAMPLE_DEAD, 255 );
			for( int i = 0; i < 60; i++ )
				waitframe();
			return state;
		}
	}
}

int playlevel( int level ) {
	Ride.level = level;
	Ride.runs = Ride.steps = 0;
	for( int i = 0; i < 12; i++ )
		Ride.player[i] = Save.p[Save.current].name[i];
	int state = loop( level, 0 );
	Ride.time = phys_hundredths();
	return state;
}

int playreplay( void ) {
	return loop( Ride.level, 1 ) != RUNNING;
}

int main( void ) {
	WAITCNT = 0x4317; // 3,1 wait states, prefetch
	DISPCNT = 0x80;
	save_load();
	sound_init();
#ifdef PROFILE
	TMCNT( 2 ) = 0x80;
	TMCNT( 3 ) = 0x84;
#endif
	INTHANDLER = interrupt;
	DISPSTAT = 8;
	IE = 1;
	IME = 1;
	menus();
	for( ;; );
}

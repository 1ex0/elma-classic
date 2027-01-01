// Scripted buttons, screenshots and timing for the elma_test builds of the
// console ports. <testdir>/script.txt has lines like 1500:shot:1, 2000:tap:A,
// 3000:down:B, 4000:up:B, 4500:type:abc, 5000:quit:x. Shots and log.txt are
// written to the same directory.
//
// "film:on" writes all following frames to film.raw, with a clock that goes on
// by 1/20 second for each, so a slow emulator makes the same film as a fast
// one. Screens wider than 640 pixels are halved. capture/gif.py reads it.
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>

#undef con_nanosec
#define FILMFRAME 50000000ull
static FILE* Film = NULL;
static cu64 Filmclock = 0, Filmreal = 0;
static int Filmframe = 0;

static cu64 testclock( void ) {
	cu64 now = con_nanosec();
	if( !Film )
		return now;
	// Nothing new to draw for some time:
	if( now-Filmreal > 300000000ull ) {
		Filmreal = now;
		Filmclock += FILMFRAME;
		Filmframe++;
	}
	return Filmclock;
}

static void filmadvance( void ) {
	if( !Film )
		return;
	Filmclock += FILMFRAME;
	Filmreal = con_nanosec();
	Filmframe++;
}

// Frame number, screen, width, height, then 3 bytes for a pixel:
static void filmscreen( confb* fb, int xsize, int ysize, int screen ) {
	static unsigned char row[640*3];
	int step = xsize > 640 ? 2 : 1;
	cu32 head[4] = { (cu32)Filmframe, (cu32)screen, (cu32)(xsize/step), (cu32)(ysize/step) };
	fwrite( head, 4, 4, Film );
	int rs = __builtin_ctz( con_color( 255, 0, 0 )^con_color( 0, 0, 0 ) );
	int gs = __builtin_ctz( con_color( 0, 255, 0 )^con_color( 0, 0, 0 ) );
	int bs = __builtin_ctz( con_color( 0, 0, 255 )^con_color( 0, 0, 0 ) );
	for( int y = 0; y+step <= ysize; y += step ) {
		unsigned char* d = row;
		for( int x = 0; x+step <= xsize; x += step ) {
			int r = 0, g = 0, b = 0;
			for( int j = 0; j < step; j++ )
				for( int i = 0; i < step; i++ ) {
					cu32 c = fb->p[(x+i)*fb->xstep+(y+j)*fb->ystep];
					r += (c >> rs) & 255;
					g += (c >> gs) & 255;
					b += (c >> bs) & 255;
				}
			*d++ = r/(step*step);
			*d++ = g/(step*step);
			*d++ = b/(step*step);
		}
		fwrite( row, 3, xsize/step, Film );
	}
}

static void filmstart( void ) {
	char path[200];
	sprintf( path, "%s/film.raw", con_testdir() );
	Filmclock = Filmreal = con_nanosec();
	Film = fopen( path, "wb" );
}

struct teststep { int ms; char cmd[8]; char arg[16]; };
static teststep Steps[200];
static int Stepcount = 0, Nextstep = 0;
static cu64 Teststart = 0, Testtapuntil = 0;
static cu32 Testtapbutton = 0;
static char Shotname[16] = "";
static FILE* Testlog = NULL;

static void testopen( void ) {
	char path[200];
	sprintf( path, "%s/log.txt", con_testdir() );
	Testlog = fopen( path, "wt" );
	sprintf( path, "%s/script.txt", con_testdir() );
	if( FILE* h = fopen( path, "rt" ) ) {
		char line[80];
		while( Stepcount < 200 && fgets( line, sizeof( line ), h ) ) {
			teststep s = { 0, "", "" };
			if( sscanf( line, "%d:%7[^:]:%15s", &s.ms, s.cmd, s.arg ) >= 2 )
				Steps[Stepcount++] = s;
		}
		fclose( h );
	}
	if( Testlog ) {
		fprintf( Testlog, "start, %d steps\n", Stepcount );
		fflush( Testlog );
	}
	Teststart = testclock();
}

// Shots are kept in memory until the end, the SD card is slow:
static struct { char path[200]; unsigned char* data; int size; } Shots[40];
static char Lastshot[16] = "";
static int Secondshot = 0;
static int Shotcount = 0;

static void testclose( void ) {
	if( Film )
		fclose( Film );
	for( int i = 0; i < Shotcount; i++ )
		if( FILE* h = fopen( Shots[i].path, "wb" ) ) {
			setvbuf( h, NULL, _IONBF, 0 );
			fwrite( Shots[i].data, 1, Shots[i].size, h );
			fclose( h );
		}
	if( Testlog ) {
		fprintf( Testlog, "normal exit\n" );
		fclose( Testlog );
	}
	Testlog = NULL;
}

static cu32 testbutton( const char* name ) {
	static const char* names[] = { "UP", "DOWN", "LEFT", "RIGHT", "A", "B", "X", "Y",
		"L", "R", "ZL", "ZR", "PLUS", "MINUS", "LS", "RS" };
	for( int i = 0; i < 16; i++ )
		if( !strcmp( names[i], name ) )
			return 1u << i;
	return 0;
}

int Testtouchx = 0, Testtouchy = 0; // For the second screen

static void testhook( void ) {
	cu64 now = testclock();
	if( Nextstep < Stepcount && !Testtapbutton &&
			(now-Teststart)/1000000 >= (cu64)Steps[Nextstep].ms ) {
		teststep* s = &Steps[Nextstep++];
		if( !strcmp( s->cmd, "tap" ) ) {
			Testtapbutton = testbutton( s->arg );
			Testtapuntil = now + 80000000ull;
		}
		if( !strcmp( s->cmd, "touch" ) ) // 1000:touch:40,220 until 1100:touch:0,0
			sscanf( s->arg, "%d,%d", &Testtouchx, &Testtouchy );
		if( !strcmp( s->cmd, "down" ) )
			Testbuttons |= testbutton( s->arg );
		if( !strcmp( s->cmd, "up" ) )
			Testbuttons &= ~testbutton( s->arg );
		if( !strcmp( s->cmd, "type" ) )
			for( char* p = s->arg; *p; p++ )
				mk_pushchar( *p );
		if( !strcmp( s->cmd, "film" ) )
			filmstart();
		if( !strcmp( s->cmd, "shot" ) ) {
			strcpy( Shotname, s->arg );
			Dirty = 1;
		}
		if( Testlog ) {
			fprintf( Testlog, "%d ms %s %s: %d frames, %.2f ms per frame, %.2f ms present\n",
				s->ms, s->cmd, s->arg, Frames, Frames ? Framens*1e-6/Frames : 0.0,
				Frames ? Presentns*1e-6/Frames : 0.0 );
			fflush( Testlog );
		}
		Frames = 0;
		Framens = Presentns = 0;
		if( !strcmp( s->cmd, "quit" ) )
			mv_exit();
	}
	Pads[0].buttons |= Testbuttons;
	if( Testtapbutton ) {
		if( now < Testtapuntil )
			Pads[0].buttons |= Testtapbutton;
		else
			Testtapbutton = 0;
	}
}

// The finished picture, as it goes to the screen, in a 32 bit BMP:
static void storeshot( confb* fb, int xsize, int ysize, const char* suffix ) {
	if( Shotcount >= 40 )
		return;
	unsigned char* file = (unsigned char*)malloc( 54+xsize*ysize*4 );
	if( !file )
		return;
	Shots[Shotcount].data = file;
	Shots[Shotcount].size = 54+xsize*ysize*4;
	sprintf( Shots[Shotcount++].path, "%s/%s%s.bmp", con_testdir(), Lastshot, suffix );
	unsigned char head[54] = { 'B', 'M' };
	cu32 v;
	v = 54+xsize*ysize*4; memcpy( head+2, &v, 4 );
	v = 54; memcpy( head+10, &v, 4 );
	v = 40; memcpy( head+14, &v, 4 );
	v = xsize; memcpy( head+18, &v, 4 );
	v = (cu32)-ysize; memcpy( head+22, &v, 4 );
	head[26] = 1; head[28] = 32;
	memcpy( file, head, 54 );
	// Where con_color puts the components:
	cu32 rm = con_color( 255, 0, 0 )^con_color( 0, 0, 0 );
	cu32 gm = con_color( 0, 255, 0 )^con_color( 0, 0, 0 );
	cu32 bm = con_color( 0, 0, 255 )^con_color( 0, 0, 0 );
	int rs = __builtin_ctz( rm ), gs = __builtin_ctz( gm ), bs = __builtin_ctz( bm );
	unsigned char* out = file+54;
	for( int y = 0; y < ysize; y++ )
		for( int x = 0; x < xsize; x++, out += 4 ) {
			cu32 c = fb->p[x*fb->xstep + y*fb->ystep];
			out[0] = c >> bs; out[1] = c >> gs; out[2] = c >> rs; out[3] = 255;
		}
}

static void saveshot( confb* fb ) {
	if( Film )
		filmscreen( fb, SCREENX, SCREENY, 0 );
	if( !Shotname[0] )
		return;
	strcpy( Lastshot, Shotname );
	Shotname[0] = 0;
	storeshot( fb, SCREENX, SCREENY, "" );
	Secondshot = 1;
}

// For the second screen, in the same moment:
void con_testshot( confb* fb, int xsize, int ysize ) {
	if( Film )
		filmscreen( fb, xsize, ysize, 1 );
	if( Secondshot )
		storeshot( fb, xsize, ysize, "b" );
	Secondshot = 0;
}

// For the rest of console.cpp:
#define con_nanosec testclock

// Platform independent half of the console ports: picture scaling, gamepads,
// mixing, timing, text entry and errors. See console.h for the other half.
// It takes the place of W_V, W_DD, W_DI and W_SOUND2 of F_WIN.

// C++ headers first: shim/compat.h redefines "long" and "export".
#include <string>
#include "console.h"
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif
#include "../desktop/F_WIN/W_ALL.H"
#include "../src/STATE.H"
#ifdef PORT_UPDATE
#include "update.h"
#endif

#ifdef ELMA_TESTHOOK
// While a film is made, time only goes on with its frames, see console_test.h:
static cu64 testclock( void );
#define con_nanosec testclock
#endif

int Win_95 = 1;

extern int Jatekfolyik; // LEJATSZO.CPP: a game or replay is running
void di_reset_state( state_s* mut );

// ---------------------------------------------------------------- Display

int Locky0_alul = 0; // If set, y grows from the bottom (KIRAJ320.CPP)

static bool Screenopen = false;
static unsigned char Front[FRONTY][FRONTX];
static unsigned char Back[SCREENY][SCREENX];
static int Frontx = 640, Fronty = 480; // Size of the picture in Front
static cu32 Palette[256];
static unsigned char* Rows[FRONTY];
static int Locked = 0;
static int Dirty = 0; // Front or Palette changed since the last present
static cu64 Lastpresent = 0;

// a*(8-w)/8 + b*w/8 on all four bytes:
static inline cu32 mix( cu32 a, cu32 b, cu32 w ) {
	cu32 rb = (((a & 0xff00ff)*(8-w) + (b & 0xff00ff)*w) >> 3) & 0xff00ff;
	cu32 ga = (((a >> 8) & 0xff00ff)*(8-w) + ((b >> 8) & 0xff00ff)*w) & 0x7f807f8;
	return rb | (ga << 5);
}

// The average of four pixels:
static inline cu32 mix4( cu32 a, cu32 b, cu32 c, cu32 d ) {
	cu32 rb = (a & 0xff00ff) + (b & 0xff00ff) + (c & 0xff00ff) + (d & 0xff00ff);
	cu32 ga = ((a >> 8) & 0xff00ff) + ((b >> 8) & 0xff00ff) +
				((c >> 8) & 0xff00ff) + ((d >> 8) & 0xff00ff);
	return ((rb >> 2) & 0xff00ff) | (((ga >> 2) & 0xff00ff) << 8);
}

static void blackcolumns( confb* fb, int x1, int x2 ) {
	cu32 black = con_color( 0, 0, 0 );
	for( int x = x1; x < x2; x++ )
		for( int y = 0; y < SCREENY; y++ )
			fb->p[x*fb->xstep + y*fb->ystep] = black;
}

// Menus and the editor are 480 rows high. Here they get smoothly scaled to
// the height of the screen, and centered.
static void presentscaled( confb* fb ) {
	int width = Frontx*SCREENY/480 < SCREENX ? Frontx*SCREENY/480 : SCREENX;
	int left = (SCREENX-width)/2;
	blackcolumns( fb, 0, left );
	blackcolumns( fb, left+width, SCREENX );

	#ifdef CON_SECONDSCREEN
	if( con_mousemode() ) {
		// The whole editor is on the second screen, here is a part of it in
		// full size, around the pointer:
		int mx, my;
		getmou( &mx, &my );
		int x1 = mx-SCREENX/2, y1 = my-SCREENY/2;
		x1 = x1 < 0 ? 0 : x1 > 640-SCREENX ? 640-SCREENX : x1;
		y1 = y1 < 0 ? 0 : y1 > 480-SCREENY ? 480-SCREENY : y1;
		for( int x = 0; x < SCREENX; x++ ) {
			cu32* d = fb->p + x*fb->xstep;
			unsigned char* s = &Front[y1][x1+x];
			for( int y = 0; y < SCREENY; y++, d += fb->ystep, s += FRONTX )
				*d = Palette[*s];
		}
		return;
	}
	#endif

	#if SCREENY == 240
	// Exactly half:
	for( int x = 0; x < width; x++ ) {
		cu32* d = fb->p + (left+x)*fb->xstep;
		for( int y = 0; y < SCREENY; y++, d += fb->ystep ) {
			unsigned char *s1 = &Front[y*2][x*2], *s2 = &Front[y*2+1][x*2];
			*d = mix4( Palette[s1[0]], Palette[s1[1]], Palette[s2[0]], Palette[s2[1]] );
		}
	}
	#else
	static cu32 rows[2][SCREENX+8];
	static short srcx[SCREENX];
	static unsigned char weight[SCREENX];
	static int prepared = 0;
	if( prepared != Frontx ) {
		prepared = Frontx;
		for( int x = 0; x < width; x++ ) {
			// (x+0.5)/zoom-0.5, in eighths:
			int pos = (x*2+1)*4*480/SCREENY - 4;
			if( pos < 0 )
				pos = 0;
			if( pos > (Frontx-1)*8 )
				pos = (Frontx-1)*8;
			srcx[x] = (short)(pos >> 3);
			weight[x] = (unsigned char)(pos & 7);
		}
	}
	cu32 *above = rows[0], *below = rows[1];
	int loaded = -1; // Source row in "below"
	for( int y = 0; y < SCREENY; y++ ) {
		int pos = (y*2+1)*4*480/SCREENY - 4;
		if( pos < 0 )
			pos = 0;
		int sy = pos >> 3;
		int next = sy+1 < 480 ? sy+1 : 479;
		while( loaded < next ) {
			loaded++;
			cu32* tmp = above; above = below; below = tmp;
			unsigned char* s = Front[loaded];
			for( int x = 0; x < width; x++ ) {
				unsigned char* p = s+srcx[x];
				below[x] = weight[x] ? mix( Palette[p[0]], Palette[p[1]], weight[x] ) : Palette[p[0]];
			}
			if( loaded == 0 )
				memcpy( above, below, sizeof( rows[0] ) );
		}
		cu32* d = fb->p + left*fb->xstep + y*fb->ystep;
		cu32 w = pos & 7;
		if( sy == next )
			w = 8;
		int x = 0;
		#ifdef __ARM_NEON
		if( fb->xstep == 1 ) {
			uint8x8_t wa = vdup_n_u8( 8-w ), wb = vdup_n_u8( w );
			for( ; x+4 <= width; x += 4 ) {
				uint8x16_t a = vreinterpretq_u8_u32( vld1q_u32( above+x ) );
				uint8x16_t b = vreinterpretq_u8_u32( vld1q_u32( below+x ) );
				uint16x8_t lo = vmlal_u8( vmull_u8( vget_low_u8( a ), wa ), vget_low_u8( b ), wb );
				uint16x8_t hi = vmlal_u8( vmull_u8( vget_high_u8( a ), wa ), vget_high_u8( b ), wb );
				vst1q_u32( d+x, vreinterpretq_u32_u8( vcombine_u8( vshrn_n_u16( lo, 3 ), vshrn_n_u16( hi, 3 ) ) ) );
			}
		}
		#endif
		for( ; x < width; x++ )
			d[x*fb->xstep] = mix( above[x], below[x], w );
	}
	#endif
}

#ifdef ELMA_TESTHOOK
static cu64 Presentns = 0, Framens = 0;
static int Frames = 0;
static void saveshot( confb* fb );
static void filmadvance( void );
#endif

static void present( void ) {
	confb fb;
	if( !con_beginframe( &fb ) )
		return;
	#ifdef ELMA_TESTHOOK
		cu64 start = con_nanosec();
	#endif
	if( Frontx == SCREENX && Fronty == SCREENY ) {
		if( fb.xstep == 1 )
			for( int y = 0; y < SCREENY; y++ ) {
				cu32* d = fb.p + y*fb.ystep;
				unsigned char* s = Front[y];
				for( int x = 0; x < SCREENX; x++ )
					d[x] = Palette[s[x]];
			}
		else
			for( int x = 0; x < SCREENX; x++ ) {
				cu32* d = fb.p + x*fb.xstep;
				unsigned char* s = &Front[0][x];
				for( int y = 0; y < SCREENY; y++, d += fb.ystep, s += FRONTX )
					*d = Palette[*s];
			}
	}
	else
		presentscaled( &fb );
	#ifdef ELMA_TESTHOOK
		Presentns += con_nanosec()-start;
		saveshot( &fb );
	#endif
	#ifdef CON_SECONDSCREEN
		con_secondscreen( &Front[0][0], FRONTX, Palette );
	#endif
	con_endframe();
	cu64 now = con_nanosec();
	#ifdef ELMA_TESTHOOK
		Framens += now-Lastpresent;
		Frames++;
	#endif
	Lastpresent = now;
	Dirty = 0;
	#ifdef ELMA_TESTHOOK
		filmadvance();
	#endif
}

static unsigned char** lock( unsigned char* buffer, int xsize, int ysize ) {
	if( Locked )
		hiba( "lock: already locked!" );
	Locked = 1;
	for( int y = 0; y < ysize; y++ )
		Rows[Locky0_alul ? ysize-1-y : y] = buffer + y*xsize;
	return Rows;
}

static void unlock( void ) {
	if( !Locked )
		hiba( "unlock: not locked!" );
	Locked = 0;
}

unsigned char** lockbackbuffer( int ) {
	return lock( &Back[0][0], SCREENX, SCREENY );
}

void unlockbackbuffer( void ) {
	unlock();
	if( FRONTX == SCREENX )
		memcpy( Front, Back, sizeof( Back ) );
	else
		for( int y = 0; y < SCREENY; y++ )
			memcpy( Front[y], Back[y], SCREENX );
	setfrontsize( SCREENX, SCREENY );
	present();
}

void setfrontsize( int xsize, int ysize ) {
	Frontx = xsize;
	Fronty = ysize;
}

unsigned char** lockfrontbuffer( void ) {
	return lock( &Front[0][0], FRONTX, Fronty );
}

// The editor makes many small changes, mv_check shows them together:
void unlockfrontbuffer( void ) {
	unlock();
	Dirty = 1;
}

ddpal::ddpal( unsigned char* tomb ) {
	cu32* colors = new cu32[256];
	for( int i = 0; i < 256; i++ )
		colors[i] = con_color( (tomb[3*i]<<2) & 0xff,
						(tomb[3*i+1]<<2) & 0xff, (tomb[3*i+2]<<2) & 0xff );
	pddpal = colors;
}

ddpal::~ddpal( void ) {
	delete [] (cu32*)pddpal;
}

void ddpal::set( void ) {
	memcpy( Palette, pddpal, sizeof( Palette ) );
	Dirty = 1;
}

// ---------------------------------------------------------------- Gamepads

gamepad Pads[2];
static contouch Touch;

#define STICK 14000

static cu32 stickbuttons( gamepad* p ) {
	cu32 v = 0;
	if( p->x > STICK )  v |= V_RIGHT;
	if( p->x < -STICK ) v |= V_LEFT;
	if( p->y > STICK )  v |= V_UP;
	if( p->y < -STICK ) v |= V_DOWN;
	return v;
}

#ifdef ELMA_TESTHOOK
static cu32 Testbuttons = 0;
#endif

// ---------------------------------------------------------------- Pointer
// For the editor: left stick or touch screen, A and B are the mouse buttons.

static double Mousex = 320, Mousey = 240;
static int Lmouselent = 0, Rmouselent = 0;
static cu64 Lastmouseuse = 0;

static int mousemode( void );

int con_mousemode( void ) {
	return mousemode();
}

static int mousemode( void ) {
	return !Jatekfolyik && con_nanosec() - Lastmouseuse < 300000000ull;
}

static void updatepointer( void ) {
	static cu64 last = 0;
	cu64 now = con_nanosec();
	double dt = (now-last)*1e-9;
	last = now;
	if( dt > 0.05 )
		dt = 0.05;
	double x = Pads[0].x/32767.0, y = Pads[0].y/32767.0;
	double r = sqrt( x*x + y*y );
	if( r > 0.15 ) {
		// Slow near the center for precise work:
		double speed = 60.0 + 440.0*r*r;
		Mousex += x*speed*dt;
		Mousey -= y*speed*dt;
	}
	Lmouselent = (Pads[0].buttons & (V_A | V_ZR)) != 0;
	Rmouselent = (Pads[0].buttons & (V_B | V_ZL)) != 0;

	if( Touch.down ) {
		Mousex = Touch.x;
		Mousey = Touch.y;
		Lmouselent = 1;
	}
	if( Mousex < 0 )   Mousex = 0;
	if( Mousex > 639 ) Mousex = 639;
	if( Mousey < 0 )   Mousey = 0;
	if( Mousey > 479 ) Mousey = 479;
}

void getmou( int* px, int* py ) {
	Lastmouseuse = con_nanosec();
	*px = (int)Mousex;
	*py = (int)Mousey;
}

void setmou( int x, int y ) {
	Mousex = x;
	Mousey = y;
}

int getbutbmou( void ) {
	Lastmouseuse = con_nanosec();
	mv_check();
	return Lmouselent;
}

int getbutjmou( void ) {
	Lastmouseuse = con_nanosec();
	mv_check();
	return Rmouselent;
}

// ---------------------------------------------------------------- Keyboard
// The game reads a table of 256 DirectInput key codes. During a game the
// buttons press the keys set for that player, in menus the usual keys.

static void showkeyboard( const char* title, int maxlen, bool enter );

static int Tapkey = 0;
static cu64 Tapuntil = 0;

void con_tapkey( int dik ) {
	Tapkey = dik;
	Tapuntil = con_nanosec() + 80000000ull;
}

// Leaves the level and chooses "Play again", the first line of the menu:
int Conrestart = 0;

static void press( BYTE* buffer, int dik ) {
	if( dik > 0 && dik < 256 )
		buffer[dik] = 1;
}

static void gamekeys( BYTE* buffer, gamepad* p, jatekosopciok* keys ) {
	cu32 b = p->buttons | stickbuttons( p );
	if( b & (V_A | V_ZR) )		press( buffer, keys->billgaz );
	if( b & (V_B | V_ZL) )		press( buffer, keys->billfek );
	if( b & (V_RIGHT | V_R) )	press( buffer, keys->billugras1 );
	if( b & (V_LEFT | V_L) )	press( buffer, keys->billugras2 );
	if( b & (V_X | V_Y) )		press( buffer, keys->billfordul );
	if( b & V_MINUS )			press( buffer, keys->billview );
	if( b & V_RS )				press( buffer, keys->billtime );
	if( b & V_LS )				press( buffer, keys->billshowkep );
	if( b & V_PLUS )			press( buffer, DIK_ESCAPE );
}

static void menukeys( BYTE* buffer ) {
	cu32 b = Pads[0].buttons | Pads[1].buttons;
	int mouse = mousemode();
	if( !mouse )
		b |= stickbuttons( &Pads[0] ) | stickbuttons( &Pads[1] );

	// The game has no key repeat. Directions held for 0.35 s start to blink:
	const cu32 repeated = V_UP | V_DOWN | V_LEFT | V_RIGHT | V_L | V_R | V_ZL | V_ZR;
	static cu32 held = 0;
	static cu64 since = 0;
	cu64 now = con_nanosec();
	if( (b & repeated) != held ) {
		held = b & repeated;
		since = now;
	}
	else if( held && now-since > 350000000ull && ((now-since)/25000000ull) & 1 )
		b &= ~repeated;

	if( b & V_UP )		press( buffer, DIK_UP );
	if( b & V_DOWN )	press( buffer, DIK_DOWN );
	if( b & V_LEFT )	press( buffer, DIK_LEFT );
	if( b & V_RIGHT )	press( buffer, DIK_RIGHT );
	if( b & V_PLUS )	press( buffer, DIK_ESCAPE );
	if( b & V_L )		press( buffer, DIK_PRIOR );
	if( b & V_R )		press( buffer, DIK_NEXT );
	if( !mouse ) {
		if( b & V_A )	press( buffer, DIK_RETURN );
		if( b & V_B )	press( buffer, DIK_ESCAPE );
		if( b & V_ZL )	press( buffer, DIK_PRIOR );
		if( b & V_ZR )	press( buffer, DIK_NEXT );
	}
}

void refreshDI( BYTE* buffer ) {
	static int ingame = 0;
	static cu32 waitrelease = 0; // Buttons still held from before a mode change
	static int xheld = 0;
	memset( buffer, 0, 256 );

	if( ingame != (Jatekfolyik > 0) ) {
		ingame = Jatekfolyik > 0;
		waitrelease = 0xffffffff;
		// Unique keys for every action, whatever was set on a PC:
		if( ingame && State )
			di_reset_state( State );
	}
	if( Tapkey ) {
		if( con_nanosec() < Tapuntil )
			press( buffer, Tapkey );
		else
			Tapkey = 0;
	}
	if( Conrestart == 1 ) {
		press( buffer, DIK_ESCAPE );
		if( !ingame )
			Conrestart = 2;
		return;
	}
	if( Conrestart == 2 && !Tapkey ) {
		Conrestart = 0;
		con_tapkey( DIK_RETURN );
		return;
	}
	waitrelease &= Pads[0].buttons | Pads[1].buttons;
	for( int i = 0; i < 2; i++ )
		Pads[i].buttons &= ~waitrelease;

	if( ingame && State ) {
		gamekeys( buffer, &Pads[0], &State->opciok1 );
		gamekeys( buffer, &Pads[1], &State->opciok2 );
		return;
	}
	menukeys( buffer );

	int x = (Pads[0].buttons & V_X) != 0;
	if( x && !xheld ) {
		xheld = 1;
		showkeyboard( "Elasto Mania", 20, false );
		return;
	}
	xheld = x;
}

// Feeds the text from the system keyboard to the game as typed characters.
static void showkeyboard( const char* title, int maxlen, bool enter ) {
	char text[64] = "";
	if( !con_keyboard( title, maxlen, text, sizeof( text ) ) )
		return;
	for( int i = 0; i < maxlen; i++ )
		mk_pushchar( MK_BACKSPACE );
	for( char* p = text; *p; p++ )
		if( *p >= ' ' && *p <= '~' )
			mk_pushchar( *p );
	if( enter && text[0] )
		mk_pushchar( MK_ENTER );
}

void mk_textinput( char* kerdes, int maxhossz ) {
	#ifdef ELMA_TESTHOOK
		return;
	#endif
	showkeyboard( kerdes, maxhossz, true );
}

// ---------------------------------------------------------------- Sound
// The mixer gives 11025 Hz mono, consoles take stereo at a higher rate.

int Mostvoltegynemcurpos = 0; // vanmegwav reads it

#define CHUNK 550 // samples, 1/20 sec

static bool Audio = false;

void CustomMixer( void* buffer1, int byteszam1,
				  void* buffer2, int byteszam2, int bitmod16 );

void initdsound( int ) {
	Audio = con_audioopen();
	Hangenabled = Audio;
}

static int fillsound( cs16* out ) {
	static cs16 in[CHUNK+1]; // in[0] is the last sample of the previous chunk
	static cu32 pos = 0;     // 16.16
	const cu32 step = (11025u << 16)/con_audiorate();
	in[0] = in[CHUNK];
	CustomMixer( in+1, CHUNK*2, NULL, 0, 1 );
	int n = 0;
	for( ; pos < (CHUNK << 16); pos += step, n++ ) {
		int i = pos >> 16, f = (pos & 0xffff) >> 1;
		cs16 s = in[i] + (((in[i+1]-in[i])*f) >> 15);
		out[n*2] = out[n*2+1] = s;
	}
	pos -= CHUNK << 16;
	return n;
}

// Called all the time from mv_check and while drawing, as on Windows.
void hang( void ) {
	if( !Hangenabled || !Audio )
		return;
	while( cs16* out = con_audiobuffer() )
		con_audioqueue( out, fillsound( out ) );
}

void nullazhangot( void ) {
}

// ---------------------------------------------------------------- Main loop

#ifdef ELMA_TESTHOOK
#include "console_test.h"
#endif

void mv_check( int nemkellnyomas ) {
	if( !con_running() ) {
		// Closed from the menu of the system:
		if( State )
			State->save();
		mv_exit();
	}
	hang();
	con_readpads( Pads, &Touch );
	#ifdef ELMA_TESTHOOK
		testhook();
	#endif
	if( mousemode() )
		updatepointer();
	if( Screenopen ) {
		cu64 elapsed = con_nanosec() - Lastpresent;
		if( Dirty && !Locked && elapsed > 1000000000ull/120 )
			present();
		else if( elapsed > 1000000000ull/20 )
			con_sleep_ms( 1 ); // Waiting for input
	}
	mkw_getDIstate();
	if( !nemkellnyomas )
		mkw_setkeydown();
}

// ---------------------------------------------------------------- Timer

static double Startido = 0;

static double now182( void ) {
	return con_nanosec()*0.000000182;
}

double mv_stopperido( void ) {
	return now182() - Startido;
}

void mv_startstopper( void ) {
	Startido = now182();
}

int s_random( int maximum ) {
	return rand()%maximum;
}

// ---------------------------------------------------------------- Exit, errors

static void closeall( void ) {
	#ifdef PORT_UPDATE
		update_finish();
	#endif
	con_closeall();
}

void mv_exit( char* ) {
	#ifdef ELMA_TESTHOOK
		testclose();
	#endif
	closeall();
	exit( 0 );
}

static void fatal( const char* title, char* text1, char* text2, char* text3 ) {
	static int inerror = 0;
	if( inerror )
		exit( 1 );
	inerror = 1;
	std::string text = std::string( title ) + ":\n  " + text1;
	if( text2 )
		text = text + "\n  " + text2;
	if( text3 )
		text = text + "\n  " + text3;
	if( FILE* h = fopen( "error.txt", "wt" ) ) {
		fprintf( h, "%s\n", text.c_str() );
		fclose( h );
	}
	#ifndef ELMA_TESTHOOK
		con_showerror( text.c_str() );
	#endif
	closeall();
	exit( 1 );
}

void hiba( char* text1, char* text2, char* text3 ) {
	fatal( "Internal error", text1, text2, text3 );
}

void uzenet( char* text1, char* text2, char* text3 ) {
	fatal( "Elasto Mania", text1, text2, text3 );
}

// ---------------------------------------------------------------- Main

void con_rungame( void ) {
	#ifdef ELMA_TESTHOOK
		testopen();
	#endif
	if( access( "elma.res", 0 ) != 0 )
		uzenet( "elma.res not found!",
				"Copy elma.res and the lgr folder of the original",
				"game to the folder of this program" );
	mkdir( "rec", 0755 );
	mkdir( "lev", 0755 );

	// Same order as in WinMain:
	void initqopen( void );
	void initmenukep1( void );
	void initmenukep2( void );
	initqopen();
	mk_init();
	Mute = 1;
	initmenukep1();
	Screenopen = true;
	initmenukep2();

	#ifdef PORT_UPDATE
		// An empty file with this name turns the check at the start off:
		if( access( "noupdate.txt", 0 ) != 0 )
			update_start( con_updatefile );
	#endif

	mv_main();
	mv_exit();
}

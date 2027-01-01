// Nintendo 3DS half of the port, on libctru only. See port/console.h.
// The top screen has the game in its native 400x240, the touch screen is
// drawn by bottom.cpp.

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <string>
#include <sys/stat.h>
#include <3ds.h>
#include <malloc.h>
#include "bottom.h"
#include "../../port/update.h"

extern "C" {
	u32 __stacksize__ = 512*1024;
}

#define DATADIR "sdmc:/3ds/elma"

// ---------------------------------------------------------------- Display
// Both screens are stored in columns, from bottom to top.

static bool Gfxopen = false;

cu32 con_color( int r, int g, int b ) {
	return ((cu32)r << 24) | (g << 16) | (b << 8) | 255;
}

static void getfb( gfxScreen_t screen, confb* fb ) {
	fb->p = (cu32*)gfxGetFramebuffer( screen, GFX_LEFT, NULL, NULL ) + 239;
	fb->xstep = 240;
	fb->ystep = -1;
}

bool con_beginframe( confb* fb ) {
	getfb( GFX_TOP, fb );
	return true;
}

void con_secondscreen( const unsigned char* front, int pitch, const cu32* palette ) {
	// 20 times a second is enough here:
	static cu64 last = 0;
	cu64 now = con_nanosec();
	if( now-last < 45000000ull )
		return;
	last = now;
	confb fb;
	getfb( GFX_BOTTOM, &fb );
	bottom_draw( &fb, front, pitch, palette );
	#ifdef ELMA_TESTHOOK
		void con_testshot( confb* fb, int xsize, int ysize );
		con_testshot( &fb, BOTX, BOTY );
	#endif
	gfxFlushBuffers();
	gfxScreenSwapBuffers( GFX_BOTTOM, false );
}

void con_endframe( void ) {
	u16 w, h;
	u8* p = gfxGetFramebuffer( GFX_TOP, GFX_LEFT, &w, &h );
	GSPGPU_FlushDataCache( p, 240*400*4 );
	gfxScreenSwapBuffers( GFX_TOP, false );
	gspWaitForVBlank();
}

// ---------------------------------------------------------------- Input

void con_readpads( gamepad pads[2], contouch* touch ) {
	hidScanInput();
	u32 k = hidKeysHeld();
	static const u32 table[][2] = {
		{ KEY_DUP, V_UP }, { KEY_DDOWN, V_DOWN }, { KEY_DLEFT, V_LEFT }, { KEY_DRIGHT, V_RIGHT },
		{ KEY_A, V_A }, { KEY_B, V_B }, { KEY_X, V_X }, { KEY_Y, V_Y },
		{ KEY_L, V_L }, { KEY_R, V_R }, { KEY_ZL, V_ZL }, { KEY_ZR, V_ZR },
		{ KEY_START, V_PLUS }, { KEY_SELECT, V_MINUS },
		{ KEY_CSTICK_DOWN, V_RS }, { KEY_CSTICK_UP, V_LS } };
	cu32 b = 0;
	for( unsigned i = 0; i < sizeof( table )/sizeof( table[0] ); i++ )
		if( k & table[i][0] )
			b |= table[i][1];
	circlePosition c;
	hidCircleRead( &c );
	touchPosition t;
	hidTouchRead( &t );
	int down = (k & KEY_TOUCH) != 0;
	#ifdef ELMA_TESTHOOK
		extern int Testtouchx, Testtouchy;
		if( Testtouchx ) {
			down = 1;
			t.px = Testtouchx;
			t.py = Testtouchy;
		}
	#endif
	touch->down = 0;
	if( con_mousemode() ) {
		touch->down = down;
		touch->x = t.px*2;
		touch->y = t.py*2;
		bottom_touch( 0, 0, 0 );
	}
	else
		b |= bottom_touch( down, t.px, t.py );
	pads[0].buttons = b;
	pads[0].x = c.dx*210;
	pads[0].y = c.dy*210;
	pads[1].buttons = 0;
	pads[1].x = pads[1].y = 0;
}

bool con_keyboard( const char* title, int maxlen, char* out, int outsize ) {
	SwkbdState kbd;
	swkbdInit( &kbd, SWKBD_TYPE_WESTERN, 2, maxlen );
	swkbdSetHintText( &kbd, title );
	swkbdSetValidation( &kbd, SWKBD_NOTEMPTY_NOTBLANK, 0, 0 );
	return swkbdInputText( &kbd, out, outsize ) == SWKBD_BUTTON_CONFIRM;
}

// ---------------------------------------------------------------- Sound

#define SOUNDBUFFERS 3
#define RATE 22050

static bool Audio = false;
static ndspWaveBuf Waves[SOUNDBUFFERS];
static cs16* Sounddata = NULL;

bool con_audioopen( void ) {
	// Needs the DSP firmware, dumped to sdmc:/3ds/dspfirm.cdc:
	if( R_FAILED( ndspInit() ) )
		return false;
	Sounddata = (cs16*)linearAlloc( SOUNDBUFFERS*CON_SOUNDMAX*4 );
	if( !Sounddata )
		return false;
	ndspSetOutputMode( NDSP_OUTPUT_STEREO );
	ndspChnSetInterp( 0, NDSP_INTERP_LINEAR );
	ndspChnSetRate( 0, RATE );
	ndspChnSetFormat( 0, NDSP_FORMAT_STEREO_PCM16 );
	float volume[12] = { 1.0f, 1.0f };
	ndspChnSetMix( 0, volume );
	memset( Waves, 0, sizeof( Waves ) );
	for( int i = 0; i < SOUNDBUFFERS; i++ ) {
		Waves[i].data_vaddr = Sounddata+i*CON_SOUNDMAX*2;
		Waves[i].status = NDSP_WBUF_DONE;
	}
	Audio = true;
	return true;
}

int con_audiorate( void ) {
	return RATE;
}

cs16* con_audiobuffer( void ) {
	for( int i = 0; i < SOUNDBUFFERS; i++ )
		if( Waves[i].status == NDSP_WBUF_DONE )
			return (cs16*)Waves[i].data_vaddr;
	return NULL;
}

void con_audioqueue( cs16* buffer, int samples ) {
	ndspWaveBuf* w = &Waves[(buffer-Sounddata)/(CON_SOUNDMAX*2)];
	w->nsamples = samples;
	DSP_FlushDataCache( buffer, samples*4 );
	ndspChnWaveBufAdd( 0, w );
}

// ---------------------------------------------------------------- System

bool con_running( void ) {
	return aptMainLoop();
}

cu64 con_nanosec( void ) {
	// SYSCLOCK_ARM11 is 268111856 Hz, 1000000/268112 is exact enough:
	u64 t = svcGetSystemTick();
	return t/268112*1000000 + t%268112*1000000/268112;
}

void con_sleep_ms( int ms ) {
	svcSleepThread( ms*1000000ll );
}

const char* con_testdir( void ) {
	return DATADIR "/test";
}

void con_closeall( void ) {
	if( Audio ) {
		ndspChnWaveBufClear( 0 );
		ndspExit();
		linearFree( Sounddata );
		Audio = false;
	}
	if( Gfxopen )
		gfxExit();
	Gfxopen = false;
}

void con_showerror( const char* text ) {
	errorConf e;
	errorInit( &e, ERROR_TEXT_WORD_WRAP, CFG_LANGUAGE_EN );
	errorText( &e, text );
	errorDisp( &e );
}

// ---------------------------------------------------------------- Update

static std::string Program = DATADIR "/elma.3dsx"; // This file
static u32* Netbuffer = NULL;
static bool Ps = false, Sslc = false; // Services with random numbers

const char* const con_updatefile = "elma-3ds.3dsx";

// mbedtls_hardware_poll of the library ignores errors, so this asks the system itself:
int con_random( void*, unsigned char* out, size_t size ) {
	if( size == 0 )
		return 0;
	memset( out, 0, size );
	return R_SUCCEEDED( Ps ? PS_GenerateRandomBytes( out, size ) : sslcGenerateRandomData( out, size ) ) ? 0 : -1;
}

#define NETSIZE 0x40000

static Thread Updatethread;

static void threadmain( void* run ) {
	((void (*)( void ))run)();
}

bool con_thread( void (*run)( void ) ) {
	// On the same core, it only gets the time the game does not need:
	s32 priority = 0x30;
	svcGetThreadPriority( &priority, CUR_THREAD_HANDLE );
	Updatethread = threadCreate( threadmain, (void*)run, 0x20000, priority < 0x3e ? priority+1 : 0x3f, -2, false );
	return Updatethread != NULL;
}

void con_threadwait( void ) {
	threadJoin( Updatethread, U64_MAX );
	threadFree( Updatethread );
}

// Without this, looking for the server would take long when there is no network:
static bool online( void ) {
	u32 status = 0;
	if( R_FAILED( acInit() ) )
		return false;
	bool ok = R_SUCCEEDED( ACU_GetWifiStatus( &status ) ) && status != 0;
	acExit();
	return ok;
}

bool con_netopen( void ) {
	if( Netbuffer )
		return true;
	if( !online() )
		return false;
	Netbuffer = (u32*)memalign( 0x1000, NETSIZE );
	if( Netbuffer && R_SUCCEEDED( socInit( Netbuffer, NETSIZE ) ) ) {
		Ps = R_SUCCEEDED( psInit() );
		Sslc = !Ps && R_SUCCEEDED( sslcInit( 0 ) );
		return true;
	}
	free( Netbuffer );
	Netbuffer = NULL;
	return false;
}

void con_netclose( void ) {
	if( !Netbuffer )
		return;
	if( Ps )
		psExit();
	if( Sslc )
		sslcExit();
	Ps = Sslc = false;
	socExit();
	free( Netbuffer );
	Netbuffer = NULL;
}

const char* con_updatepath( void ) {
	static std::string path;
	path = Program+".new";
	return path.c_str();
}

bool con_install( void ) {
	return con_replacefile( Program.c_str(), con_updatepath() );
}

bool con_restart( void ) {
	return false; // There is no way to tell the Homebrew Launcher
}

int main( int argc, char** argv ) {
	osSetSpeedupEnable( true ); // New 3DS: 804 MHz
	gfxInit( GSP_RGBA8_OES, GSP_RGBA8_OES, false );
	gfxSet3D( false );
	Gfxopen = true;

	// The data is next to the 3dsx:
	std::string dir = argc > 0 && argv[0] ? argv[0] : "";
	// Only a program on the SD card can be replaced, not one sent by 3dslink:
	if( dir.compare( 0, 6, "sdmc:/" ) == 0 && access( dir.c_str(), F_OK ) == 0 )
		Program = dir;
	size_t slash = dir.rfind( '/' );
	dir = slash == std::string::npos ? "" : dir.substr( 0, slash );
	if( dir.empty() || chdir( dir.c_str() ) != 0 || access( "elma.res", 0 ) != 0 )
		chdir( DATADIR );
	con_rungame();
	return 0;
}

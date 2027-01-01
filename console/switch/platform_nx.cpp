// Nintendo Switch half of the port, on libnx only. See port/console.h.

#include <string>
#include <unistd.h>
#include <sys/stat.h>
#include <switch.h>
#include "../../port/console.h"
#include "../../port/update.h"

// ---------------------------------------------------------------- Display

#define FBX 1280
#define FBY 720

static Framebuffer Fb;
static bool Fbopen = false;

cu32 con_color( int r, int g, int b ) {
	return RGBA8_MAXALPHA( r, g, b );
}

bool con_beginframe( confb* fb ) {
	if( !Fbopen ) {
		framebufferCreate( &Fb, nwindowGetDefault(), FBX, FBY, PIXEL_FORMAT_RGBA_8888, 3 );
		framebufferMakeLinear( &Fb );
		Fbopen = true;
	}
	u32 stride;
	fb->p = (u32*)framebufferBegin( &Fb, &stride );
	fb->xstep = 1;
	fb->ystep = stride/4;
	return fb->p != NULL;
}

void con_endframe( void ) {
	framebufferEnd( &Fb );
}

static void closescreen( void ) {
	if( Fbopen )
		framebufferClose( &Fb );
	Fbopen = false;
}

// ---------------------------------------------------------------- Input

static PadState Nxpads[2];

// For a single Joy-Con held sideways the names stand for what is there from
// the player's point of view.
static u32 translate( u64 k, const u64 (*table)[2], int count ) {
	u32 v = 0;
	for( int i = 0; i < count; i++ )
		if( k & table[i][0] )
			v |= table[i][1];
	return v;
}

static void readpad( PadState* pad, gamepad* p ) {
	static const u64 full[][2] = {
		{ HidNpadButton_Up, V_UP }, { HidNpadButton_Down, V_DOWN },
		{ HidNpadButton_Left, V_LEFT }, { HidNpadButton_Right, V_RIGHT },
		{ HidNpadButton_A, V_A }, { HidNpadButton_B, V_B },
		{ HidNpadButton_X, V_X }, { HidNpadButton_Y, V_Y },
		{ HidNpadButton_L, V_L }, { HidNpadButton_R, V_R },
		{ HidNpadButton_ZL, V_ZL }, { HidNpadButton_ZR, V_ZR },
		{ HidNpadButton_Plus, V_PLUS }, { HidNpadButton_Minus, V_MINUS },
		{ HidNpadButton_StickL, V_LS }, { HidNpadButton_StickR, V_RS } };
	static const u64 joyleft[][2] = {
		{ HidNpadButton_Down, V_A }, { HidNpadButton_Left, V_B },
		{ HidNpadButton_Right, V_X }, { HidNpadButton_Up, V_Y },
		{ HidNpadButton_LeftSL, V_L }, { HidNpadButton_LeftSR, V_R },
		{ HidNpadButton_Minus, V_PLUS }, { HidNpadButton_StickL, V_LS } };
	static const u64 joyright[][2] = {
		{ HidNpadButton_X, V_A }, { HidNpadButton_A, V_B },
		{ HidNpadButton_Y, V_X }, { HidNpadButton_B, V_Y },
		{ HidNpadButton_RightSL, V_L }, { HidNpadButton_RightSR, V_R },
		{ HidNpadButton_Plus, V_PLUS }, { HidNpadButton_StickR, V_LS } };

	padUpdate( pad );
	u64 k = padGetButtons( pad );
	u32 style = padGetStyleSet( pad );
	HidAnalogStickState l = padGetStickPos( pad, 0 );
	HidAnalogStickState r = padGetStickPos( pad, 1 );
	if( style & HidNpadStyleSet_NpadFullCtrl || !style ) {
		p->buttons = translate( k, full, sizeof( full )/sizeof( full[0] ) );
		p->x = l.x; p->y = l.y;
	}
	else if( style & HidNpadStyleTag_NpadJoyLeft ) {
		p->buttons = translate( k, joyleft, sizeof( joyleft )/sizeof( joyleft[0] ) );
		p->x = -l.y; p->y = l.x;
	}
	else {
		p->buttons = translate( k, joyright, sizeof( joyright )/sizeof( joyright[0] ) );
		p->x = r.y; p->y = -r.x;
	}
}

void con_readpads( gamepad pads[2], contouch* touch ) {
	readpad( &Nxpads[0], &pads[0] );
	readpad( &Nxpads[1], &pads[1] );
	HidTouchScreenState t = {0};
	touch->down = hidGetTouchScreenStates( &t, 1 ) && t.count > 0;
	if( touch->down ) {
		touch->x = ((int)t.touches[0].x - (FBX-960)/2)/1.5;
		touch->y = t.touches[0].y/1.5;
	}
}

bool con_keyboard( const char* title, int maxlen, char* out, int outsize ) {
	SwkbdConfig kbd;
	if( R_FAILED( swkbdCreate( &kbd, 0 ) ) )
		return false;
	swkbdConfigMakePresetDefault( &kbd );
	swkbdConfigSetType( &kbd, SwkbdType_QWERTY );
	swkbdConfigSetHeaderText( &kbd, title );
	swkbdConfigSetStringLenMax( &kbd, maxlen );
	swkbdConfigSetReturnButtonFlag( &kbd, 0 );
	Result rc = swkbdShow( &kbd, out, outsize );
	swkbdClose( &kbd );
	return R_SUCCEEDED( rc );
}

// ---------------------------------------------------------------- Sound

#define SOUNDBUFFERS 3
#define SOUNDBYTES 0x3000

static bool Audio = false;
static AudioOutBuffer Sound[SOUNDBUFFERS];
static bool Soundused[SOUNDBUFFERS];
alignas( 0x1000 ) static s16 Sounddata[SOUNDBUFFERS][SOUNDBYTES/2];

bool con_audioopen( void ) {
	if( R_FAILED( audoutInitialize() ) )
		return false;
	if( R_FAILED( audoutStartAudioOut() ) ) {
		audoutExit();
		return false;
	}
	Audio = true;
	return true;
}

int con_audiorate( void ) {
	return 48000;
}

cs16* con_audiobuffer( void ) {
	AudioOutBuffer* released = NULL;
	u32 count = 0;
	while( R_SUCCEEDED( audoutGetReleasedAudioOutBuffer( &released, &count ) ) &&
			count > 0 && released )
		Soundused[released-Sound] = false;
	for( int i = 0; i < SOUNDBUFFERS; i++ )
		if( !Soundused[i] )
			return Sounddata[i];
	return NULL;
}

void con_audioqueue( cs16* out, int samples ) {
	int i = (out-Sounddata[0])/(SOUNDBYTES/2);
	AudioOutBuffer* b = &Sound[i];
	b->next = NULL;
	b->buffer = out;
	b->buffer_size = SOUNDBYTES;
	b->data_size = samples*4;
	b->data_offset = 0;
	armDCacheFlush( out, SOUNDBYTES );
	// Used even if it fails, or the caller would try forever:
	Soundused[i] = true;
	audoutAppendAudioOutBuffer( b );
}

// ---------------------------------------------------------------- System

bool con_running( void ) {
	return appletMainLoop();
}

cu64 con_nanosec( void ) {
	return armTicksToNs( armGetSystemTick() );
}

void con_sleep_ms( int ms ) {
	svcSleepThread( ms*1000000ll );
}

const char* con_testdir( void ) {
	return "sdmc:/switch/elma/test";
}

void con_closeall( void ) {
	appletSetCpuBoostMode( ApmCpuBoostMode_Normal );
	if( Audio ) {
		audoutStopAudioOut();
		audoutExit();
		Audio = false;
	}
	closescreen();
	appletUnlockExit();
}

void con_showerror( const char* text ) {
	closescreen();
	consoleInit( NULL );
	printf( "\n\n  %s\n\n  Press + to exit.\n", text );
	while( appletMainLoop() ) {
		padUpdate( &Nxpads[0] );
		if( padGetButtons( &Nxpads[0] ) & HidNpadButton_Plus )
			break;
		consoleUpdate( NULL );
	}
	consoleExit( NULL );
}

// ---------------------------------------------------------------- Update

static std::string Program = "sdmc:/switch/elma/elma.nro"; // This file
static bool Net = false;

const char* const con_updatefile = "elma-switch.nro";

int con_random( void*, unsigned char* out, size_t size ) {
	randomGet( out, size );
	return 0;
}

static Thread Updatethread;

static void threadmain( void* run ) {
	((void (*)( void ))run)();
}

bool con_thread( void (*run)( void ) ) {
	// The game is on core 0:
	if( R_FAILED( threadCreate( &Updatethread, threadmain, (void*)run, NULL, 0x40000, 0x3b, 1 ) ) )
		return false;
	if( R_SUCCEEDED( threadStart( &Updatethread ) ) )
		return true;
	threadClose( &Updatethread );
	return false;
}

void con_threadwait( void ) {
	threadWaitForExit( &Updatethread );
	threadClose( &Updatethread );
}

// Without this, looking for the server would take long when there is no network:
static bool online( void ) {
	NifmInternetConnectionType type;
	NifmInternetConnectionStatus status;
	u32 bars;
	if( R_FAILED( nifmInitialize( NifmServiceType_User ) ) )
		return false;
	bool ok = R_SUCCEEDED( nifmGetInternetConnectionStatus( &type, &bars, &status ) ) &&
		status == NifmInternetConnectionStatus_Connected;
	nifmExit();
	return ok;
}

bool con_netopen( void ) {
	if( !online() )
		return false;
	if( !Net )
		Net = R_SUCCEEDED( socketInitializeDefault() );
	return Net;
}

void con_netclose( void ) {
	if( Net )
		socketExit();
	Net = false;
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
	if( !envHasNextLoad() )
		return false;
	return R_SUCCEEDED( envSetNextLoad( Program.c_str(), ("\""+Program+"\"").c_str() ) );
}

int main( int argc, char** argv ) {
	appletLockExit(); // Time to save when closed from the HOME menu
	// Everything is drawn by the CPU, the GPU has nothing to do:
	appletSetCpuBoostMode( ApmCpuBoostMode_FastLoad );
	padConfigureInput( 2, HidNpadStyleSet_NpadStandard );
	hidSetNpadJoyHoldType( HidNpadJoyHoldType_Horizontal );
	padInitializeDefault( &Nxpads[0] );
	padInitialize( &Nxpads[1], HidNpadIdType_No2 );
	hidInitializeTouchScreen();

	// The data is next to the nro:
	std::string dir = argc > 0 && argv[0] ? argv[0] : "";
	// Only a program on the SD card can be replaced, not one sent by nxlink:
	if( dir.compare( 0, 6, "sdmc:/" ) == 0 && access( dir.c_str(), F_OK ) == 0 )
		Program = dir;
	size_t slash = dir.rfind( '/' );
	dir = slash == std::string::npos ? "" : dir.substr( 0, slash );
	if( dir.empty() || chdir( dir.c_str() ) != 0 || access( "elma.res", 0 ) != 0 )
		chdir( "sdmc:/switch/elma" );
	con_rungame();
	return 0;
}

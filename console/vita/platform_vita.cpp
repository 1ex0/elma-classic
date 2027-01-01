// PlayStation Vita half of the port, on the system libraries only. See
// port/console.h. The picture is drawn by the CPU straight into the buffers
// of the display; GXM is only there because the system keyboard needs it.

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <psp2/appmgr.h>
#include <psp2/apputil.h>
#include <psp2/audioout.h>
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/gxm.h>
#include <psp2/ime_dialog.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/rng.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/message_dialog.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/power.h>
#include <psp2/sysmodule.h>
#include <psp2/system_param.h>
#include <psp2/touch.h>
#include "../../port/console.h"
#include "../../port/update.h"

extern "C" {
	unsigned int sceUserMainThreadStackSize = 1024*1024;
	int _newlib_heap_size_user = 96*1024*1024;
}

#define DATADIR "ux0:data/elma"

// ---------------------------------------------------------------- Display

#define FBX 960
#define FBY 544
#define PITCH 1024
#define BUFFERS 3

static struct {
	void* data;
	SceGxmSyncObject* sync;
	SceGxmColorSurface surface;
	SceUID uid;
} Fb[BUFFERS];
static int Cur = 0, Shown = BUFFERS-1;

static void flipcallback( const void* data ) {
	SceDisplayFrameBuf f;
	memset( &f, 0, sizeof( f ) );
	f.size = sizeof( f );
	f.base = *(void* const*)data;
	f.pitch = PITCH;
	f.pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8;
	f.width = FBX;
	f.height = FBY;
	sceDisplaySetFrameBuf( &f, SCE_DISPLAY_SETBUF_NEXTFRAME );
	sceDisplayWaitVblankStart();
}

static void openscreen( void ) {
	SceGxmInitializeParams init;
	memset( &init, 0, sizeof( init ) );
	init.displayQueueMaxPendingCount = BUFFERS-1;
	init.displayQueueCallback = flipcallback;
	init.displayQueueCallbackDataSize = sizeof( void* );
	init.parameterBufferSize = SCE_GXM_DEFAULT_PARAMETER_BUFFER_SIZE;
	sceGxmInitialize( &init );
	unsigned size = (PITCH*FBY*4 + 0x3ffff) & ~0x3ffff;
	for( int i = 0; i < BUFFERS; i++ ) {
		Fb[i].uid = sceKernelAllocMemBlock( "elma_screen",
				SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, size, NULL );
		sceKernelGetMemBlockBase( Fb[i].uid, &Fb[i].data );
		sceGxmMapMemory( Fb[i].data, size, (SceGxmMemoryAttribFlags)
				(SCE_GXM_MEMORY_ATTRIB_READ | SCE_GXM_MEMORY_ATTRIB_WRITE) );
		memset( Fb[i].data, 0, size );
		sceGxmColorSurfaceInit( &Fb[i].surface, SCE_GXM_COLOR_FORMAT_A8B8G8R8,
				SCE_GXM_COLOR_SURFACE_LINEAR, SCE_GXM_COLOR_SURFACE_SCALE_NONE,
				SCE_GXM_OUTPUT_REGISTER_SIZE_32BIT, FBX, FBY, PITCH, Fb[i].data );
		sceGxmSyncObjectCreate( &Fb[i].sync );
	}
}

static void flip( void ) {
	sceGxmPadHeartbeat( &Fb[Cur].surface, Fb[Cur].sync );
	sceGxmDisplayQueueAddEntry( Fb[Shown].sync, Fb[Cur].sync, &Fb[Cur].data );
	Shown = Cur;
	Cur = (Cur+1)%BUFFERS;
}

cu32 con_color( int r, int g, int b ) {
	return 0xff000000u | (b << 16) | (g << 8) | r;
}

bool con_beginframe( confb* fb ) {
	fb->p = (cu32*)Fb[Cur].data;
	fb->xstep = 1;
	fb->ystep = PITCH;
	return true;
}

void con_endframe( void ) {
	flip();
}

// ---------------------------------------------------------------- Input

static int Confirm = SCE_CTRL_CROSS, Back = SCE_CTRL_CIRCLE;

void con_readpads( gamepad pads[2], contouch* touch ) {
	SceCtrlData c;
	memset( &c, 0, sizeof( c ) );
	sceCtrlPeekBufferPositive( 0, &c, 1 );
	const unsigned table[][2] = {
		{ SCE_CTRL_UP, V_UP }, { SCE_CTRL_DOWN, V_DOWN },
		{ SCE_CTRL_LEFT, V_LEFT }, { SCE_CTRL_RIGHT, V_RIGHT },
		{ (unsigned)Confirm, V_A }, { (unsigned)Back, V_B },
		{ SCE_CTRL_TRIANGLE, V_X }, { SCE_CTRL_SQUARE, V_Y },
		{ SCE_CTRL_LTRIGGER, V_L }, { SCE_CTRL_RTRIGGER, V_R },
		{ SCE_CTRL_START, V_PLUS }, { SCE_CTRL_SELECT, V_MINUS } };
	cu32 b = 0;
	for( unsigned i = 0; i < sizeof( table )/sizeof( table[0] ); i++ )
		if( c.buttons & table[i][0] )
			b |= table[i][1];
	// The right stick shows and hides things, there are no stick buttons:
	if( c.ry < 40 )  b |= V_RS;
	if( c.ry > 215 ) b |= V_LS;
	pads[0].buttons = b;
	pads[0].x = (c.lx-128)*255;
	pads[0].y = (127-c.ly)*255;
	pads[1].buttons = 0;
	pads[1].x = pads[1].y = 0;

	SceTouchData t;
	memset( &t, 0, sizeof( t ) );
	sceTouchPeek( SCE_TOUCH_PORT_FRONT, &t, 1 );
	touch->down = t.reportNum > 0;
	if( touch->down ) {
		double zoom = FBY/480.0;
		touch->x = (t.report[0].x*0.5 - (FBX-640*zoom)/2)/zoom;
		touch->y = t.report[0].y*0.5/zoom;
	}
}

// Draws the frames under a dialog of the system until it is closed:
static void rundialog( SceCommonDialogStatus (*status)( void ) ) {
	while( status() == SCE_COMMON_DIALOG_STATUS_RUNNING ) {
		memset( Fb[Cur].data, 0, PITCH*FBY*4 );
		SceCommonDialogUpdateParam u;
		memset( &u, 0, sizeof( u ) );
		u.renderTarget.colorSurfaceData = Fb[Cur].data;
		u.renderTarget.surfaceType = SCE_GXM_COLOR_SURFACE_LINEAR;
		u.renderTarget.colorFormat = SCE_GXM_COLOR_FORMAT_A8B8G8R8;
		u.renderTarget.width = FBX;
		u.renderTarget.height = FBY;
		u.renderTarget.strideInPixels = PITCH;
		u.displaySyncObject = Fb[Cur].sync;
		sceCommonDialogUpdate( &u );
		flip();
	}
	// The dialog was drawn by the GPU, wait before the CPU goes on:
	sceGxmDisplayQueueFinish();
}

bool con_keyboard( const char* title, int maxlen, char* out, int outsize ) {
	static SceWChar16 wtitle[64], input[SCE_IME_DIALOG_MAX_TEXT_LENGTH+1], none[1];
	int i;
	for( i = 0; title[i] && i < 63; i++ )
		wtitle[i] = title[i];
	wtitle[i] = 0;
	memset( input, 0, sizeof( input ) );
	SceImeDialogParam p;
	sceImeDialogParamInit( &p );
	p.supportedLanguages = SCE_IME_LANGUAGE_ENGLISH;
	p.languagesForced = SCE_TRUE;
	p.type = SCE_IME_TYPE_BASIC_LATIN;
	p.title = wtitle;
	p.maxTextLength = maxlen;
	p.initialText = none;
	p.inputTextBuffer = input;
	if( sceImeDialogInit( &p ) < 0 )
		return false;
	rundialog( sceImeDialogGetStatus );
	SceImeDialogResult r;
	memset( &r, 0, sizeof( r ) );
	sceImeDialogGetResult( &r );
	sceImeDialogTerm();
	if( r.button != SCE_IME_DIALOG_BUTTON_ENTER )
		return false;
	for( i = 0; input[i] && i < outsize-1; i++ )
		out[i] = input[i] < 128 ? (char)input[i] : '_';
	out[i] = 0;
	return true;
}

// ---------------------------------------------------------------- Sound
// The output function blocks, so a thread feeds it from a ring.

#define GRAIN 512
#define RING 16384 // stereo samples, a power of 2
#define AHEAD 5000

static int Port = -1;
static cs16 Ring[RING*2];
static volatile unsigned Written = 0, Played = 0;
static volatile int Stopsound = 0;
static SceUID Soundthread = -1;

static int soundthread( SceSize, void* ) {
	static cs16 out[2][GRAIN*2];
	int k = 0;
	while( !Stopsound ) {
		unsigned have = Written-Played;
		__sync_synchronize();
		unsigned n = have < GRAIN ? have : GRAIN;
		for( unsigned i = 0; i < n; i++ ) {
			out[k][i*2] = Ring[((Played+i)%RING)*2];
			out[k][i*2+1] = Ring[((Played+i)%RING)*2+1];
		}
		memset( &out[k][n*2], 0, (GRAIN-n)*4 );
		__sync_synchronize();
		Played = Played+n;
		sceAudioOutOutput( Port, out[k] );
		k ^= 1;
	}
	return 0;
}

bool con_audioopen( void ) {
	Port = sceAudioOutOpenPort( SCE_AUDIO_OUT_PORT_TYPE_MAIN, GRAIN, 48000,
				SCE_AUDIO_OUT_MODE_STEREO );
	if( Port < 0 )
		return false;
	Soundthread = sceKernelCreateThread( "elma_sound", soundthread, 0x40, 0x4000, 0, 0, NULL );
	if( Soundthread < 0 )
		return false;
	sceKernelStartThread( Soundthread, 0, NULL );
	return true;
}

int con_audiorate( void ) {
	return 48000;
}

cs16* con_audiobuffer( void ) {
	static cs16 buffer[CON_SOUNDMAX*2];
	return Written-Played < AHEAD ? buffer : NULL;
}

void con_audioqueue( cs16* buffer, int samples ) {
	for( int i = 0; i < samples; i++ ) {
		Ring[((Written+i)%RING)*2] = buffer[i*2];
		Ring[((Written+i)%RING)*2+1] = buffer[i*2+1];
	}
	__sync_synchronize();
	Written = Written+samples;
}

// ---------------------------------------------------------------- System

bool con_running( void ) {
	return true; // The system just stops the program. Everything is saved by then.
}

cu64 con_nanosec( void ) {
	return sceKernelGetProcessTimeWide()*1000;
}

void con_sleep_ms( int ms ) {
	sceKernelDelayThread( ms*1000 );
}

const char* con_testdir( void ) {
	return DATADIR "/test";
}

static bool Restart = false; // The program was updated

void con_closeall( void ) {
	if( Soundthread >= 0 ) {
		Stopsound = 1;
		sceKernelWaitThreadEnd( Soundthread, NULL, NULL );
		sceAudioOutReleasePort( Port );
		Soundthread = -1;
	}
	sceGxmDisplayQueueFinish();
	if( Restart )
		sceAppMgrLoadExec( "app0:eboot.bin", NULL, NULL );
}

void con_showerror( const char* text ) {
	SceMsgDialogParam p;
	SceMsgDialogUserMessageParam m;
	sceMsgDialogParamInit( &p );
	memset( &m, 0, sizeof( m ) );
	m.buttonType = SCE_MSG_DIALOG_BUTTON_TYPE_OK;
	m.msg = (const SceChar8*)text;
	p.mode = SCE_MSG_DIALOG_MODE_USER_MSG;
	p.userMsgParam = &m;
	if( sceMsgDialogInit( &p ) < 0 )
		return;
	rundialog( sceMsgDialogGetStatus );
	sceMsgDialogTerm();
}

// ---------------------------------------------------------------- Update
// An update is only the program, eboot.bin. Packages would need the installer of
// the system, which does not replace what is running.

#ifndef TITLEID
#define TITLEID "ELMA00001"
#endif
#define PROGRAM "ux0:app/" TITLEID "/eboot.bin"

static bool Net = false;

const char* const con_updatefile = "elma-vita-eboot.bin";

int con_random( void*, unsigned char* out, size_t size ) {
	while( size > 0 ) {
		size_t n = size > 64 ? 64 : size; // It gives no more at once
		if( sceKernelGetRandomNumber( out, n ) < 0 )
			return -1;
		out += n;
		size -= n;
	}
	return 0;
}

static SceUID Updatethread = -1;

static int threadmain( SceSize, void* arg ) {
	(*(void (**)( void ))arg)();
	return sceKernelExitThread( 0 );
}

bool con_thread( void (*run)( void ) ) {
	// On another core than the game:
	Updatethread = sceKernelCreateThread( "elma_update", threadmain, 191, 0x40000, 0,
			SCE_KERNEL_CPU_MASK_USER_1, NULL );
	return Updatethread >= 0 && sceKernelStartThread( Updatethread, sizeof( run ), &run ) >= 0;
}

void con_threadwait( void ) {
	sceKernelWaitThreadEnd( Updatethread, NULL, NULL );
	sceKernelDeleteThread( Updatethread );
}

bool con_netopen( void ) {
	static char memory[512*1024];
	if( !Net ) {
		sceSysmoduleLoadModule( SCE_SYSMODULE_NET );
		SceNetInitParam p;
		p.memory = memory;
		p.size = sizeof( memory );
		p.flags = 0;
		int r = sceNetInit( &p );
		if( r < 0 && r != (int)SCE_NET_ERROR_EBUSY )
			return false;
		sceNetCtlInit();
		Net = true;
	}
	int state = 0;
	return sceNetCtlInetGetState( &state ) >= 0 && state == SCE_NETCTL_STATE_CONNECTED;
}

void con_netclose( void ) {
	if( !Net )
		return;
	sceNetCtlTerm();
	sceNetTerm();
	Net = false;
}

const char* con_updatepath( void ) {
	// While app0: is mounted, the folder of the program is read only. The game
	// needs nothing from it after the start:
	static bool writable = false;
	if( !writable )
		writable = sceAppMgrUmount( "app0:" ) >= 0;
	return PROGRAM ".new";
}

bool con_install( void ) {
	return con_replacefile( PROGRAM, con_updatepath() );
}

bool con_restart( void ) {
	return Restart = true;
}

int main( void ) {
	// Everything is drawn by the CPU:
	scePowerSetArmClockFrequency( 444 );
	scePowerSetBusClockFrequency( 222 );

	SceAppUtilInitParam ip;
	SceAppUtilBootParam bp;
	memset( &ip, 0, sizeof( ip ) );
	memset( &bp, 0, sizeof( bp ) );
	sceAppUtilInit( &ip, &bp );
	SceCommonDialogConfigParam cp;
	sceCommonDialogConfigParamInit( &cp );
	sceCommonDialogSetConfigParam( &cp );
	// On Japanese consoles circle confirms:
	int enter = SCE_SYSTEM_PARAM_ENTER_BUTTON_CROSS;
	sceAppUtilSystemParamGetInt( SCE_SYSTEM_PARAM_ID_ENTER_BUTTON, &enter );
	if( enter == SCE_SYSTEM_PARAM_ENTER_BUTTON_CIRCLE ) {
		Confirm = SCE_CTRL_CIRCLE;
		Back = SCE_CTRL_CROSS;
	}

	sceCtrlSetSamplingMode( SCE_CTRL_MODE_ANALOG_WIDE );
	sceTouchSetSamplingState( SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START );
	openscreen();
	mkdir( "ux0:data", 0777 );
	mkdir( DATADIR, 0777 );
	chdir( DATADIR );
	con_rungame();
	return 0;
}

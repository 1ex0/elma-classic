// "Updates" in the options, see update.h.

#include <string>
#include "console.h"
#include "update.h"
#include "version.h"
#include "../desktop/F_WIN/W_ALL.H"
#include "../src/STATE.H"
#include "../src/ABC8.H"
#include "../src/MENUKEP.H"

static szoveglista* Screen = NULL;

static void show( const char* a, const char* b = "", const char* c = "", const char* d = "", const char* e = "" ) {
	const char* t[] = { a, b, c, d, e };
	delete Screen;
	Screen = new szoveglista;
	Screen->addszoveg_kozep( (char*)"Updates", 320, 30 );
	for( int i = 0; i < 5; i++ )
		if( t[i][0] )
			Screen->addszoveg_kozep( (char*)t[i], 320, 130+i*50 );
	Screen->kirajzol();
}

// true: the button that confirms
static bool waitkey( void ) {
	mk_emptychar();
	while( 1 ) {
		if( mk_kbhit() ) {
			int c = mk_getextchar();
			if( c == MK_ESC || c == MK_ENTER )
				return c == MK_ENTER;
		}
		Screen->kirajzol();
	}
}

static const char* Title;

static bool progress( int done, int all ) {
	static int last = -1;
	int percent = all ? (int)(done*100.0/all) : -1;
	if( percent != last && all ) {
		char t[40];
		sprintf( t, "%d %%", percent );
		show( Title, t, "", "Back: cancel" );
	}
	else
		Screen->kirajzol();
	last = percent;
	while( mk_kbhit() )
		if( mk_getextchar() == MK_ESC )
			return false;
	return true;
}

static void install( const newrelease* r ) {
	char t[60];
	Title = "Downloading...";
	show( Title );
	if( !con_netopen() ) {
		show( "There is no network connection." );
		waitkey();
		return;
	}
	if( !update_download( r, con_updatepath(), progress ) ) {
		show( "Nothing was changed:", update_error() );
		waitkey();
		return;
	}
	show( "Installing...", "Do not turn the power off." );
	if( !con_install() ) {
		remove( con_updatepath() );
		show( "The installation failed.", "The old version stays." );
		waitkey();
		return;
	}
	sprintf( t, "Version %s is installed.", r->version );
	bool restart = con_restart();
	show( t, restart ? "The game starts again now." : "The game closes now, start it again." );
	waitkey();
	State->reloadidok();
	State->save();
	State->export();
	con_netclose();
	mv_exit();
}

static bool ask( const newrelease* r ) {
	char have[60], t[60], size[60];
	sprintf( have, "This is version %s.", PORT_VERSION );
	sprintf( t, "Version %s is available.", r->version );
	sprintf( size, "Size: %.1f MB", r->size/1048576.0 );
	show( have, t, size, "Confirm: install it", "Back: not now" );
	return waitkey();
}

static void check( void ) {
	char have[60];
	sprintf( have, "This is version %s.", PORT_VERSION );
	show( have, "Looking for a newer one...", "", "Back: cancel" );
	// The one from the start may still be at it:
	while( update_running() )
		if( !progress( 0, 0 ) ) {
			update_cancel();
			return;
		}
	const newrelease* found = update_found();
	static newrelease r;
	if( found )
		r = *found;
	else {
		if( !con_netopen() ) {
			show( have, "There is no network connection." );
			waitkey();
			return;
		}
		int n = update_check( &r, con_updatefile, progress );
		if( n <= 0 ) {
			if( n == 0 )
				show( have, "There is no newer one." );
			else
				show( have, "The check failed:", update_error() );
			waitkey();
			return;
		}
	}
	if( ask( &r ) )
		install( &r );
}

static void leave( void ) {
	if( !update_running() )
		con_netclose();
	delete Screen;
	Screen = NULL;
	mk_emptychar();
}

static bool Asked = false;

// From the options:
void updatemenu( void ) {
	Asked = true; // No need to ask again in the main menu
	check();
	leave();
}

// The main menu looks here all the time. true: it should call updateoffer
bool updatewaits( void ) {
	return !Asked && update_found() != NULL;
}

// Asks once after every start, only in the main menu:
void updateoffer( void ) {
	Asked = true;
	const newrelease* r = update_found();
	char t[60];
	sprintf( t, "Version %s is available.", r->version );
	show( t );
	// A button that was meant for the menu is not an answer:
	for( cu64 start = con_nanosec(); con_nanosec()-start < 700000000ull; ) {
		Screen->kirajzol();
		while( mk_kbhit() )
			mk_getextchar();
	}
	if( ask( r ) )
		install( r );
	leave();
}

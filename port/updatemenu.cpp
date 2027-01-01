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

static void update( void ) {
	char have[60], t[60], size[60];
	sprintf( have, "This is version %s.", PORT_VERSION );
	show( have, "Looking for a newer one...", "", "Back: cancel" );
	if( !con_netopen() ) {
		show( have, "There is no network connection." );
		waitkey();
		return;
	}
	newrelease r;
	int found = update_check( &r, con_updatefile, progress );
	if( found <= 0 ) {
		if( found == 0 )
			show( have, "There is no newer one." );
		else
			show( have, "The check failed:", update_error() );
		waitkey();
		return;
	}
	sprintf( t, "Version %s is available.", r.version );
	sprintf( size, "Size: %.1f MB", r.size/1048576.0 );
	show( have, t, size, "Confirm: install it", "Back: not now" );
	if( !waitkey() )
		return;
	Title = "Downloading...";
	if( !update_download( &r, con_updatepath(), progress ) ) {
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
	sprintf( t, "Version %s is installed.", r.version );
	bool restart = con_restart();
	show( t, restart ? "The game starts again now." : "The game closes now, start it again." );
	waitkey();
	State->reloadidok();
	State->save();
	State->export();
	con_netclose();
	mv_exit();
}

void updatemenu( void ) {
	update();
	con_netclose();
	delete Screen;
	Screen = NULL;
	mk_emptychar();
}

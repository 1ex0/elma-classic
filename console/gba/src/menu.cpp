// The menus, with the words of the original where they make sense here.

#include "game.h"
#include "../../../port/version.h"

static void copy( char* d, const char* s, int size ) {
	int i = 0;
	for( ; s[i] && i < size-1; i++ )
		d[i] = s[i];
	d[i] = 0;
}

static char* append( char* d, const char* s ) {
	while( *s )
		*d++ = *s++;
	*d = 0;
	return d;
}

static char* number( char* d, int n ) {
	char t[12];
	int i = 0;
	do
		t[i++] = (char)('0'+n%10);
	while( n /= 10 );
	while( i )
		*d++ = t[--i];
	*d = 0;
	return d;
}

static player* me( void ) { return &Save.p[Save.current]; }

static void fadein( void ) {
	for( int i = 14; i >= 0; i -= 2 ) {
		text_show();
		video_fade( i );
	}
}

static void fadeout( void ) {
	for( int i = 2; i <= 16; i += 2 ) {
		text_show();
		video_fade( i );
	}
}

static int Visible = 0;  // The menu picture is on the screen

static void open( void ) {
	if( !Visible ) {
		video_fade( 16 );
		video_menu( &GAMEPACK.menu );
		readkeys();
	}
}

static void opened( void ) {
	if( !Visible )
		fadein();
	Visible = 1;
}

static void close( void ) {
	if( Visible )
		fadeout();
	Visible = 0;
}

// Up and down repeat when they are held:
static int menukeys( void ) {
	static int held = 0;
	int k = readkeys() & (K_UP | K_DOWN | K_LEFT | K_RIGHT), p = Pressed;
	held = k ? held+1 : 0;
	if( held > 18 && held % 4 == 0 )
		p |= k;
	return p;
}

#define ROWH 14

// Returns the chosen row or -1. text fills in the words of a row, the second
// ones go to the right side.
typedef void (*rowtext)( int row, char* left, char* right );

static int choose( const char* title, const char* below, int count, int start, int x, rowtext text ) {
	open();
	int now = start, top = 0, redraw = 1;
	int rows = below ? 7 : 9;
	if( rows > count )
		rows = count;
	int y0 = 30;
	for( ;; ) {
		if( now < top )
			top = now;
		if( now >= top+rows )
			top = now-rows+1;
		if( redraw ) {
			text_clear();
			text_center( 7, title );
			for( int i = 0; i < rows; i++ ) {
				char left[48] = "", right[48] = "";
				text( top+i, left, right );
				text_write( x, y0+i*ROWH, left );
				if( right[0] )
					text_write( 228-text_width( right ), y0+i*ROWH, right );
			}
			if( below )
				text_center( 138, below );
			redraw = 0;
		}
		text_helmet( x < 34 ? 0 : x-34, y0-9+(now-top)*ROWH );
		text_show();
		opened();
		int p = menukeys();
		int before = now;
		if( p & K_UP ) now--;
		if( p & K_DOWN ) now++;
		if( p & (K_L | K_LEFT) ) now -= rows;
		if( p & (K_R | K_RIGHT) ) now += rows;
		if( now < 0 ) now = 0;
		if( now >= count ) now = count-1;
		if( now != before )
			redraw = 1;
		if( p & (K_A | K_START) )
			return now;
		if( p & K_B )
			return -1;
	}
}

static void message( const char* const* lines, int count ) {
	open();
	text_clear();
	text_helmet( -1, 0 );
	for( int i = 0; i < count; i++ )
		text_center( 80-count*8+i*16, lines[i] );
	text_show();
	opened();
	do {
		text_show();
		readkeys();
	} while( !(Pressed & (K_A | K_B | K_START)) );
}

// Writing to the flash chip of the ROM takes up to some seconds, and everything stands still:
static void notice( void ) {
	open();
	text_clear();
	text_helmet( -1, 0 );
	text_center( 64, "Saving..." );
	text_center( 84, "Do not turn the power off" );
	text_show();
	opened();
	sound_stop();
	waitframe();
}

static void failed( void ) {
	static const char* const t[] = { "Saving failed!" };
	message( t, 1 );
}

static void store( void ) {
	if( save_slow() )
		notice();
	if( !save_store() )
		failed();
}

// ---------------------------------------------------------------- Players

static int entername( void ) {
	static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
	const int columns = 13, count = 62;
	char name[12] = "";
	int length = 0, now = 0, redraw = 1;
	open();
	for( ;; ) {
		if( redraw ) {
			text_clear();
			text_center( 7, "Please enter your name:" );
			char shown[16];
			append( append( shown, name ), "_" );
			text_center( 28, shown );
			for( int i = 0; i < count; i++ ) {
				char c[2] = { letters[i], 0 };
				text_write( 18+i%columns*16, 54+i/columns*16, c );
			}
			text_center( 138, "A: add  B: del  START: ok" );
			redraw = 0;
		}
		text_helmet( 18+now%columns*16-22, 54+now/columns*16-9 );
		text_show();
		opened();
		int p = menukeys(), before = now;
		if( p & K_LEFT ) now--;
		if( p & K_RIGHT ) now++;
		if( p & K_UP ) now -= columns;
		if( p & K_DOWN ) now += columns;
		if( now < 0 || now >= count )
			now = before;
		if( (p & K_A) && length < 8 ) {
			name[length++] = letters[now];
			name[length] = 0;
			redraw = 1;
		}
		if( p & K_B ) {
			if( !length && Save.players )
				return 0;
			if( length )
				name[--length] = 0;
			redraw = 1;
		}
		if( (p & K_START) && length ) {
			player* n = &Save.p[Save.players];
			*n = player();
			copy( n->name, name, sizeof( n->name ) );
			Save.current = Save.players++;
			store();
			return 1;
		}
	}
}

static void playerrow( int row, char* left, char* right ) {
	if( row < Save.players ) {
		append( left, Save.p[row].name );
		append( number( right, Save.p[row].done ), " levels" );
	}
	else
		append( left, "New Player" );
}

static void chooseplayer( void ) {
	for( ;; ) {
		if( !Save.players ) {
			if( entername() )
				return;
			continue;
		}
		int n = choose( "Select Player!", 0, Save.players+(Save.players < MAXPLAYERS), Save.current, 70, playerrow );
		if( n < 0 )
			return;
		if( n < Save.players ) {
			Save.current = (uint8_t)n;
			store();
			return;
		}
		if( entername() )
			return;
	}
}

// ---------------------------------------------------------------- Times

static void timesof( int level ) {
	open();
	text_clear();
	text_helmet( -1, 0 );
	char t[60];
	append( append( append( number( t, level+1 ), ". " ), GAMEPACK.levels[level].name ), "" );
	text_center( 7, t );
	const uint32_t* best = Save.best[level].t;
	if( !best[0] )
		text_center( 70, "No best times yet" );
	for( int i = 0; i < MAXTIMES && best[i]; i++ ) {
		number( t, i+1 );
		text_write( 50, 36+i*18, t );
		text_write( 72, 36+i*18, Save.p[best[i] & 15].name );
		formattime( (int)(best[i] >> 4), t );
		text_write( 148, 36+i*18, t );
	}
	text_show();
	opened();
	do {
		text_show();
		readkeys();
	} while( !(Pressed & (K_A | K_B | K_START)) );
}

static void levelrow( int row, char* left, char* right ) {
	append( append( number( left, row+1 ), " " ), GAMEPACK.levels[row].name );
	if( Save.best[row].t[0] )
		formattime( (int)(Save.best[row].t[0] >> 4), right );
	else if( row < me()->done && (me()->skipped[row >> 3] >> (row & 7) & 1) )
		append( right, "skipped" );
}

static int levels( void ) {
	int n = me()->done+1;
	return n > PACKLEVELS ? PACKLEVELS : n;
}

// ---------------------------------------------------------------- Replays

static void replayrow( int row, char* left, char* right ) {
	int level, time;
	char name[12];
	if( !replay_info( row, &level, &time, name ) ) {
		append( left, "(empty)" );
		return;
	}
	append( append( number( left, level+1 ), " " ), name );
	formattime( time, right );
}

static void saveplay( void ) {
	int slot = choose( "Save play to:", 0, REPLAYS, 0, 60, replayrow );
	if( slot < 0 )
		return;
	static const char* const good[] = { "The play is saved." };
	static const char* const bad[] = { "This play is too long", "to be saved." };
	if( save_flash() && Ride.runs <= REPLAYRUNS )
		notice();
	int ok = replay_store( slot );
	if( ok > 0 )
		message( good, 1 );
	else if( ok < 0 )
		failed();
	else
		message( bad, 2 );
}

static void replays( void ) {
	int slot = 0;
	while( (slot = choose( "Select replay file!", 0, REPLAYS, slot, 60, replayrow )) >= 0 )
		if( replay_load( slot ) ) {
			close();
			playreplay();
			video_fade( 16 );
		}
}

// ---------------------------------------------------------------- Play

static int skiplevel( int level ) {
	player* p = me();
	if( level < p->done )
		return 1;
	int skips = 0;
	for( int i = 0; i < level; i++ )
		skips += p->skipped[i >> 3] >> (i & 7) & 1;
	char t1[40], t2[40];
	number( append( t1, "Number of skips allowed: " ), 5 );
	number( append( t2, "Number of skips so far: " ), skips );
	if( skips >= 5 ) {
		const char* const lines[] = { "You already have reached", "the maximum number of skips!" };
		message( lines, 2 );
		return 0;
	}
	const char* const lines[] = { t1, t2, "", "Press A to skip this level" };
	message( lines, 4 );
	if( !(Pressed & K_A) )
		return 0;
	p->skipped[level >> 3] |= 1 << (level & 7);
	p->done++;
	store();
	return 1;
}

static const char* Firstrow;

static void afterrow( int row, char* left, char* right ) {
	static const char* const t[] = { 0, "Play next", "Skip level", "Replay", "Save play", "Best times" };
	append( left, row == 0 ? "Play again" : row == 1 ? Firstrow : t[row+1] );
}

static void play( int level ) {
	for( ;; ) {
		close();
		int state = playlevel( level );
		video_fade( 16 );
		char result[60] = "You Failed to Finish!";
		int won = state == FINISHED;
		if( won ) {
			player* p = me();
			if( level == p->done )
				p->done++;
			p->skipped[level >> 3] &= ~(1 << (level & 7));
			int place = save_addtime( level, Ride.time );
			store();
			char* d = append( result, place == 0 ? "Best time! " : "Finished: " );
			formattime( Ride.time, d );
		}
		int now = won ? 1 : 0, again = 0;
		while( !again ) {
			char title[60];
			append( append( append( number( append( title, "Level " ), level+1 ), ": " ),
				GAMEPACK.levels[level].name ), "" );
			int last = level == PACKLEVELS-1;
			Firstrow = last ? "Main menu" : level < me()->done ? "Play next" : "Skip level";
			now = choose( title, result, 5, now, 85, afterrow );
			switch( now ) {
				case -1: return;
				case 0: again = 1; break;
				case 1:
					if( last )
						return;
					if( skiplevel( level ) ) {
						level++;
						again = 1;
					}
					break;
				case 2:
					close();
					playreplay();
					video_fade( 16 );
					break;
				case 3: saveplay(); break;
				case 4: timesof( level ); break;
			}
		}
	}
}

// ---------------------------------------------------------------- Main

static void optionrow( int row, char* left, char* right ) {
	static const char* const t[] = { "Sound:", "Navigator:", "Timer:" };
	append( left, t[row] );
	append( right, (row == 0 ? Save.sound : row == 1 ? Save.minimap : Save.timer) ? "On" : "Off" );
}

static void options( void ) {
	int n = 0;
	while( (n = choose( "Options", 0, 3, n, 70, optionrow )) >= 0 ) {
		uint8_t* v = n == 0 ? &Save.sound : n == 1 ? &Save.minimap : &Save.timer;
		*v = !*v;
		Minimapon = Save.minimap;
		Timeron = Save.timer;
	}
	store();
}

static void help( void ) {
	static const char* const one[] = { "Eat all the apples, then touch", "the flower. Killers and ground",
		"must not touch your head.", "", "A: gas      B: brake", "Left, Right: rotate the bike",
		"L or R: turn around", "SELECT: navigator   START: leave" };
	message( one, 8 );
	static const char* const two[] = { "Created by Balazs Rozsa", "", "Unofficial GBA port by " PORT_AUTHOR, "Version " PORT_VERSION };
	message( two, 4 );
#ifdef BATTERYLESS
	const char* const three[] = { "Batteryless version.", "The save is in:", save_place() };
	message( three, 3 );
#endif
}

static void mainrow( int row, char* left, char* right ) {
	static const char* const t[] = { "Play", "Replay", "Options", "Help", "Best Times", "Change Player" };
	append( left, t[row] );
}

void menus( void ) {
	Minimapon = Save.minimap;
	Timeron = Save.timer;
	video_fade( 16 );
	video_menu( &GAMEPACK.title );
	text_write( 226-text_width( "Port " PORT_VERSION ), 135, "Port " PORT_VERSION );
	fadein();
	do {
		text_show();
		readkeys();
	} while( !Pressed );
	fadeout();
	chooseplayer();
	int now = 0;
	for( ;; ) {
		int n = choose( "Main Menu", 0, 6, now, 85, mainrow );
		if( n < 0 ) {
			chooseplayer();
			continue;
		}
		now = n;
		switch( n ) {
			case 0: {
				int level = choose( "Select Level!", 0, levels(), levels()-1, 36, levelrow );
				if( level >= 0 )
					play( level );
				break;
			}
			case 1: replays(); break;
			case 2: options(); break;
			case 3: help(); break;
			case 4: {
				int level = 0;
				while( (level = choose( "Best Times", 0, levels(), level, 36, levelrow )) >= 0 )
					timesof( level );
				break;
			}
			case 5: chooseplayer(); break;
		}
	}
}

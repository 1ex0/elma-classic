// The touch screen of the 3DS port. Three faces:
// - in a game: the map of the whole level with the bike and the objects, the
//   best times, and buttons to restart, zoom the map or leave
// - in menus: the player's progress and buttons for the menu
// - in the editor: the editor itself, the top screen shows a part of it big

#include "bottom.h"
#include "../../src/ALL.H"

extern int Jatekfolyik;
extern double Jatekido;
extern "C" const unsigned char default_font_bin[]; // libctru, 8x8, 1 bit

static confb* Fb;

static void box( int x1, int y1, int x2, int y2, cu32 color ) {
	for( int x = x1; x <= x2; x++ ) {
		cu32* d = Fb->p + x*Fb->xstep + y1*Fb->ystep;
		for( int y = y1; y <= y2; y++, d += Fb->ystep )
			*d = color;
	}
}

static void text( int x, int y, const char* s, cu32 color, int zoom = 1 ) {
	for( ; *s; s++, x += 8*zoom ) {
		const unsigned char* g = &default_font_bin[(unsigned char)*s*8];
		for( int gy = 0; gy < 8; gy++ )
			for( int gx = 0; gx < 8; gx++ )
				if( g[gy] & (128 >> gx) ) {
					int px = x+gx*zoom, py = y+gy*zoom;
					if( px >= 0 && py >= 0 && px+zoom <= BOTX && py+zoom <= BOTY )
						box( px, py, px+zoom-1, py+zoom-1, color );
				}
	}
}

static void textright( int x, int y, const char* s, cu32 color, int zoom = 1 ) {
	text( x-(int)strlen( s )*8*zoom, y, s, color, zoom );
}

static void textcenter( int x, int y, const char* s, cu32 color, int zoom = 1 ) {
	text( x-(int)strlen( s )*4*zoom, y, s, color, zoom );
}

// ---------------------------------------------------------------- Buttons

enum { B_RESTART = 1, B_ZOOM, B_NAVI, B_EXIT, B_UP, B_DOWN, B_OK, B_BACK,
	B_PGUP, B_PGDOWN, B_KEYBOARD };

struct button { int id, x1, y1, x2, y2; const char* label; };

static const button Gamebuttons[] = {
	{ B_RESTART, 2, 202, 79, 237, "RESTART" }, { B_ZOOM, 82, 202, 159, 237, "ZOOM" },
	{ B_NAVI, 162, 202, 239, 237, "NAVI" }, { B_EXIT, 242, 202, 317, 237, "EXIT" } };
static const button Menubuttons[] = {
	{ B_BACK, 4, 112, 99, 235, "BACK" },
	{ B_PGUP, 104, 112, 158, 150, "PAGE -" }, { B_UP, 162, 112, 216, 171, "UP" },
	{ B_PGDOWN, 104, 196, 158, 235, "PAGE +" }, { B_DOWN, 162, 176, 216, 235, "DOWN" },
	{ B_KEYBOARD, 104, 154, 158, 192, "ABC" }, { B_OK, 221, 112, 315, 235, "OK" } };

static const button* buttons( int* count ) {
	if( Jatekfolyik ) {
		*count = sizeof( Gamebuttons )/sizeof( button );
		return Gamebuttons;
	}
	*count = sizeof( Menubuttons )/sizeof( button );
	return Menubuttons;
}

static int Pressed = 0;
static int Zoomed = 0;

static void drawbuttons( void ) {
	int count;
	const button* b = buttons( &count );
	for( int i = 0; i < count; i++, b++ ) {
		int down = b->id == Pressed;
		box( b->x1, b->y1, b->x2, b->y2, con_color( 20, 110, 30 ) );
		box( b->x1+1, b->y1+1, b->x2-1, b->y2-1, down ? con_color( 200, 190, 20 ) :
								con_color( 6, 48, 14 ) );
		textcenter( (b->x1+b->x2+1)/2, (b->y1+b->y2)/2-3, b->label,
						down ? con_color( 0, 0, 0 ) : con_color( 255, 240, 40 ) );
	}
}

cu32 bottom_touch( int down, int x, int y ) {
	static int wasdown = 0;
	int first = down && !wasdown;
	wasdown = down;
	if( !down )
		Pressed = 0;
	if( first ) {
		int count;
		const button* b = buttons( &count );
		for( int i = 0; i < count; i++, b++ )
			if( x >= b->x1 && x <= b->x2 && y >= b->y1 && y <= b->y2 )
				Pressed = b->id;
		if( Pressed == B_RESTART )
			Conrestart = 1;
		if( Pressed == B_ZOOM || (Jatekfolyik && !Pressed && y > 20 && y < 150) )
			Zoomed = !Zoomed;
	}
	switch( Pressed ) {
		case B_NAVI: return V_MINUS;
		case B_EXIT: return V_PLUS;
		case B_UP: return V_UP;
		case B_DOWN: return V_DOWN;
		case B_OK: return V_A;
		case B_BACK: return V_B;
		case B_PGUP: return V_L;
		case B_PGDOWN: return V_R;
		case B_KEYBOARD: return V_X;
	}
	return 0;
}

// ---------------------------------------------------------------- Map

#define MAPY1 20
#define MAPY2 150
#define MAPH (MAPY2-MAPY1+1)

struct levelmap {
	unsigned char* air; // 1: air, 0: ground
	int xsize, ysize;
	double scale;       // pixels per meter
};

static levelmap Maps[2]; // Whole level, close view
static double Minx, Miny, Maxx, Maxy;

// Even-odd fill of all polygons but the grass:
static void makemap( levelmap* m, double scale ) {
	m->scale = scale;
	m->xsize = int((Maxx-Minx)*scale)+1;
	m->ysize = int((Maxy-Miny)*scale)+1;
	delete [] m->air;
	m->air = new unsigned char[m->xsize*m->ysize];
	memset( m->air, 0, m->xsize*m->ysize );
	for( int i = 0; i < MAXGYURU; i++ ) {
		gyuru* g = Ptop->ptomb[i];
		if( !g || g->koveto )
			continue;
		for( int j = 0; j < g->pontszam; j++ ) {
			vekt2 a = g->ponttomb[j], b = g->ponttomb[(j+1)%g->pontszam];
			double ax = (a.x-Minx)*scale, ay = (a.y-Miny)*scale;
			double bx = (b.x-Minx)*scale, by = (b.y-Miny)*scale;
			if( ay > by ) {
				double t = ax; ax = bx; bx = t;
				t = ay; ay = by; by = t;
			}
			// Every edge flips what is to the right of it:
			for( int y = int(ceil( ay-0.5 )); y+0.5 < by; y++ ) {
				if( y < 0 || y >= m->ysize )
					continue;
				int x = int(ceil( ax+(bx-ax)*(y+0.5-ay)/(by-ay)-0.5 ));
				if( x < 0 )
					x = 0;
				if( x < m->xsize )
					m->air[y*m->xsize+x] ^= 1;
			}
		}
	}
	for( int y = 0; y < m->ysize; y++ ) {
		unsigned char* s = m->air+y*m->xsize;
		for( int x = 1; x < m->xsize; x++ )
			s[x] ^= s[x-1];
	}
}

static void preparemaps( void ) {
	static topol* forlevel = NULL;
	static double lasttime = 0.0;
	// A level starts when the time jumps back:
	if( forlevel == Ptop && Jatekido >= lasttime ) {
		lasttime = Jatekido;
		return;
	}
	forlevel = Ptop;
	lasttime = Jatekido;
	int first = 1;
	for( int i = 0; i < MAXGYURU; i++ ) {
		gyuru* g = Ptop->ptomb[i];
		if( !g || g->koveto )
			continue;
		for( int j = 0; j < g->pontszam; j++ ) {
			vekt2 a = g->ponttomb[j];
			if( first ) {
				Minx = Maxx = a.x;
				Miny = Maxy = a.y;
				first = 0;
			}
			if( a.x < Minx ) Minx = a.x;
			if( a.x > Maxx ) Maxx = a.x;
			if( a.y < Miny ) Miny = a.y;
			if( a.y > Maxy ) Maxy = a.y;
		}
	}
	Minx -= 1; Miny -= 1; Maxx += 1; Maxy += 1;
	double fitx = (BOTX-4)/(Maxx-Minx), fity = (MAPH-4)/(Maxy-Miny);
	double fit = fitx < fity ? fitx : fity;
	makemap( &Maps[0], fit );
	makemap( &Maps[1], fit > 4.0 ? fit*2.0 : 8.0 );
}

static int Mapx, Mapy; // Screen position of the corner of the map

static void dot( levelmap* m, double x, double y, int r, cu32 color ) {
	int px = Mapx+int((x-Minx)*m->scale), py = Mapy+int((y-Miny)*m->scale);
	int x1 = px-r, x2 = px+r, y1 = py-r, y2 = py+r;
	if( x1 < 0 ) x1 = 0;
	if( x2 >= BOTX ) x2 = BOTX-1;
	if( y1 < MAPY1 ) y1 = MAPY1;
	if( y2 > MAPY2 ) y2 = MAPY2;
	if( x1 <= x2 && y1 <= y2 )
		box( x1, y1, x2, y2, color );
}

static int place( int size, int room, double center ) {
	if( size <= room )
		return (room-size)/2;
	int p = int(room/2-center);
	return p > 0 ? 0 : p < room-size ? room-size : p;
}

static void drawmap( void ) {
	levelmap* m = &Maps[Zoomed];
	double bx = Pmot1->kor1.r.x, by = -Pmot1->kor1.r.y;
	Mapx = place( m->xsize, BOTX, (bx-Minx)*m->scale );
	Mapy = MAPY1+place( m->ysize, MAPH, (by-Miny)*m->scale );
	cu32 ground = con_color( 58, 44, 30 ), air = con_color( 96, 152, 214 );
	for( int x = 0; x < BOTX; x++ ) {
		cu32* d = Fb->p + x*Fb->xstep + MAPY1*Fb->ystep;
		int mx = x-Mapx;
		const unsigned char* s = mx >= 0 && mx < m->xsize ? m->air+mx : NULL;
		for( int y = MAPY1; y <= MAPY2; y++, d += Fb->ystep ) {
			int my = y-Mapy;
			*d = s && my >= 0 && my < m->ysize && s[my*m->xsize] ? air : ground;
		}
	}

	int r = Zoomed ? 2 : 1;
	for( int i = 0; i < MAXKEREK; i++ ) {
		kerek* k = Ptop->kerektomb[i];
		if( !k )
			break;
		double y = Ptop->kerekekfejjellefele ? -k->r.y : k->r.y;
		if( k->tipus == T_HALALOS )
			dot( m, k->r.x, y, r-1, con_color( 20, 20, 20 ) );
		if( k->tipus == T_KAJA && k->aktiv )
			dot( m, k->r.x, y, r, con_color( 235, 30, 30 ) );
		if( k->tipus == T_CEL )
			dot( m, k->r.x, y, r, con_color( 255, 255, 255 ) );
	}
	if( !Single ) {
		dot( m, Pmot2->kor1.r.x, -Pmot2->kor1.r.y, 3, con_color( 0, 0, 0 ) );
		dot( m, Pmot2->kor1.r.x, -Pmot2->kor1.r.y, 2, con_color( 60, 255, 60 ) );
	}
	dot( m, bx, by, 3, con_color( 0, 0, 0 ) );
	dot( m, bx, by, 2, con_color( 255, 240, 40 ) );
}

static void drawgame( void ) {
	cu32 yellow = con_color( 255, 240, 40 ), gray = con_color( 150, 190, 150 );
	preparemaps();
	box( 0, 0, BOTX-1, MAPY1-1, con_color( 4, 30, 10 ) );
	box( 0, MAPY2+1, BOTX-1, BOTY-1, con_color( 4, 30, 10 ) );
	char tmp[80], name[22];
	// The names of the internal levels are not in the level files:
	const char* levelname = Ptop->levelname;
	palyaidok* times = (palyaidok*)Jelenidok;
	if( times >= State->palyakidejei && times < State->palyakidejei+Palyaszam )
		levelname = getleveldescription( times-State->palyakidejei );
	strncpy( name, levelname, 20 );
	name[20] = 0;
	for( char* p = name; *p; p++ )
		if( *p < ' ' )
			*p = 0;
	text( 4, 6, name, yellow );
	ido2string( long(Jatekido*100.0/(182.0*0.0024)), tmp );
	textright( BOTX-4, 6, tmp, con_color( 255, 255, 255 ) );
	int apples = 0;
	for( int i = 0; i < MAXKEREK && Ptop->kerektomb[i]; i++ )
		if( Ptop->kerektomb[i]->tipus == T_KAJA && Ptop->kerektomb[i]->aktiv )
			apples++;
	box( 183, 7, 188, 12, con_color( 235, 30, 30 ) );
	sprintf( tmp, "%d", apples );
	text( 193, 6, tmp, con_color( 255, 255, 255 ) );
	drawmap();

	if( Jelenidok && Jelenidok->idokszama > 0 )
		for( int i = 0; i < 3 && i < Jelenidok->idokszama; i++ ) {
			char t[40];
			ido2string( Jelenidok->idok[i], t );
			sprintf( tmp, "%d. %s  %.14s", i+1, t, Jelenidok->nevek1[i] );
			text( 8, 156+i*14, tmp, i ? gray : yellow );
		}
	else
		text( 8, 156, "No best times yet", gray );
	drawbuttons();
}

// ---------------------------------------------------------------- Menus

static void drawmenu( void ) {
	cu32 yellow = con_color( 255, 240, 40 ), gray = con_color( 150, 190, 150 );
	box( 0, 0, BOTX-1, BOTY-1, con_color( 4, 30, 10 ) );
	textcenter( BOTX/2, 8, "Elasto Mania", yellow, 2 );
	char tmp[80];
	int index = -1;
	if( State )
		for( int i = 0; i < State->jatekosokszama; i++ )
			if( strcmp( State->jatekosok[i].nev, State->jatekosa ) == 0 )
				index = i;
	if( index >= 0 ) {
		jatekos* p = &State->jatekosok[index];
		sprintf( tmp, "Player %s", p->nev );
		text( 8, 34, tmp, con_color( 255, 255, 255 ) );
		sprintf( tmp, "Levels %d of %d", (int)p->sikerespalyakszama, Palyaszam-1 );
		text( 8, 48, tmp, gray );
		// Sum of this player's best times:
		long total = 0;
		int finished = 0;
		for( int i = 0; i < Palyaszam; i++ ) {
			palyaegyfeleidok* t = &State->palyakidejei[i].singleidok;
			for( int j = 0; j < t->idokszama; j++ )
				if( strcmp( t->nevek1[j], p->nev ) == 0 ) {
					total += t->idok[j];
					finished++;
					break;
				}
		}
		if( finished ) {
			char t[40];
			ido2string( total, t, 1 );
			sprintf( tmp, "Total time %s (%d levels)", t, finished );
			text( 8, 62, tmp, gray );
		}
		box( 8, 78, BOTX-9, 87, con_color( 20, 110, 30 ) );
		int w = int((BOTX-20)*double(p->sikerespalyakszama)/(Palyaszam-1));
		if( w > 0 )
			box( 10, 80, 9+w, 85, yellow );
	}
	drawbuttons();
}

// ---------------------------------------------------------------- Editor

static void draweditor( const unsigned char* front, int pitch, const cu32* palette ) {
	for( int x = 0; x < BOTX; x++ ) {
		cu32* d = Fb->p + x*Fb->xstep;
		for( int y = 0; y < BOTY; y++, d += Fb->ystep ) {
			const unsigned char *a = front+y*2*pitch+x*2, *b = a+pitch;
			cu32 c1 = palette[a[0]], c2 = palette[a[1]], c3 = palette[b[0]], c4 = palette[b[1]];
			*d = ((c1 >> 2) & 0x3f3f3f3f) + ((c2 >> 2) & 0x3f3f3f3f) +
				((c3 >> 2) & 0x3f3f3f3f) + ((c4 >> 2) & 0x3f3f3f3f);
		}
	}
}

void bottom_draw( confb* fb, const unsigned char* front, int pitch, const cu32* palette ) {
	Fb = fb;
	if( Jatekfolyik && Ptop )
		drawgame();
	else if( con_mousemode() )
		draweditor( front, pitch, palette );
	else
		drawmenu();
}

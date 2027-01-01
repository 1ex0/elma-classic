// The picture. In a game, from behind to front:
//   BG3  the sky, 4 bit tiles, moves half as fast as the level
//   BG2  the level behind the bike, 8 bit tiles
//   OBJ  objects and the bike, every part of it an affine sprite
//   BG1  pictures in front of the bike
//   OBJ  timer and map
// The tiles of a view are copied from the ROM as they come into sight.
//
// VRAM: 0000 tiles of the level (608), 9800 sky, e800 f000 f800 maps.

#include "game.h"

// 512 sines in 4.12, angles are 65536 to a turn:
struct sinetable {
	int16_t v[512];
	constexpr sinetable() : v() {
		for( int i = 0; i < 512; i++ ) {
			double x = (i <= 256 ? i : i-512)*(3.14159265358979323846/256.0);
			double term = x, sum = x;
			for( int n = 1; n < 14; n++ ) {
				term *= -x*x/((2*n)*(2*n+1));
				sum += term;
			}
			v[i] = (int16_t)(sum*4096.0+(sum < 0 ? -0.5 : 0.5));
		}
	}
};
static constexpr sinetable Sines;
static inline int lsin( int a ) { return Sines.v[((a+64) >> 7) & 511]; }
static inline int lcos( int a ) { return Sines.v[((a+64+16384) >> 7) & 511]; }

static const packlevel* Level;
int Minimapon = 1, Timeron = 1, Besttime = 0;

static uint16_t Oam[512] EWRAMBSS __attribute__(( aligned( 4 ) ));
static int Oamnum;

// ---------------------------------------------------------------- Tiles

#define SLOTS 608
#define COLUMNS 32
#define ROWS 22

static uint16_t Slotof[24576] EWRAMBSS;       // Of every tile of the level
static uint16_t Uses[SLOTS] EWRAMBSS, Freeslots[SLOTS] EWRAMBSS;
static int Freenum;
static uint16_t Cells[2][1024] EWRAMBSS;      // Tile indexes
static uint16_t Maps[2][1024] EWRAMBSS;       // The same as slots, go to VRAM
static uint32_t Uploads[SLOTS] EWRAMBSS;      // tile << 10 | slot
static int Uploadnum;
static int Windowx, Windowy;                  // In tiles
static int Scrollx, Scrolly, Skyx;
static const uint16_t *Levelmap[2], *Blocks;

IWRAMCODE __attribute__(( noinline )) static void setcell( int layer, int x, int y, int tile ) {
	int i = ((y & 31) << 5) | (x & 31);
	int old = Cells[layer][i];
	if( old == tile )
		return;
	if( old ) {
		int s = Slotof[old];
		if( --Uses[s] == 0 ) {
			Freeslots[Freenum++] = (uint16_t)s;
			Slotof[old] = 0;
		}
	}
	Cells[layer][i] = (uint16_t)tile;
	int s = 0;
	if( tile ) {
		s = Slotof[tile];
		if( !s ) {
			if( !Freenum ) { // bake makes sure that this cannot happen
				Cells[layer][i] = 0;
				Maps[layer][i] = 0;
				return;
			}
			s = Freeslots[--Freenum];
			Slotof[tile] = (uint16_t)s;
			Uses[s] = 0;
			Uploads[Uploadnum++] = ((uint32_t)tile << 10) | s;
		}
		Uses[s]++;
	}
	Maps[layer][i] = (uint16_t)s;
}

IWRAMCODE __attribute__(( noinline )) static int tileat( int layer, int x, int y ) {
	if( x < 0 || y < 0 || x >= Level->tilesx || y >= Level->tilesy )
		return 0;
	int b = Levelmap[layer][(y >> 2)*(Level->tilesx >> 2)+(x >> 2)];
	return Blocks[b*16+(y & 3)*4+(x & 3)];
}

static void column( int x, int fill ) {
	for( int l = 0; l < 2; l++ )
		for( int y = Windowy; y < Windowy+ROWS; y++ )
			setcell( l, x, y, fill ? tileat( l, x, y ) : 0 );
}

static void row( int y, int fill ) {
	for( int l = 0; l < 2; l++ )
		for( int x = Windowx; x < Windowx+COLUMNS; x++ )
			setcell( l, x, y, fill ? tileat( l, x, y ) : 0 );
}

static void movewindow( int x, int y ) {
	if( x-Windowx > 16 || Windowx-x > 16 || y-Windowy > 10 || Windowy-y > 10 ) {
		for( int i = 0; i < ROWS; i++ )
			row( Windowy+i, 0 );
		Uploadnum = 0;
		Windowx = x;
		Windowy = y;
		for( int i = 0; i < ROWS; i++ )
			row( Windowy+i, 1 );
		return;
	}
	while( Windowy < y ) {
		row( Windowy, 0 );
		Windowy++;
		row( Windowy+ROWS-1, 1 );
	}
	while( Windowy > y ) {
		row( Windowy+ROWS-1, 0 );
		Windowy--;
		row( Windowy, 1 );
	}
	while( Windowx < x ) {
		column( Windowx, 0 ); // The same place in the ring
		Windowx++;
		column( Windowx+COLUMNS-1, 1 );
	}
	while( Windowx > x ) {
		column( Windowx+COLUMNS-1, 0 );
		Windowx--;
		column( Windowx, 1 );
	}
}

// ---------------------------------------------------------------- Sprites

// Places in the memory of sprites, in units of 32 bytes:
#define OBJ_ANIMS 0                  // 4 of 32
#define OBJ_MINIMAP 128              // 32
#define OBJ_DIGITS 160               // 11 of 2
#define OBJ_PARTS 184

static int Partplace[PARTNUM];
static int Animframe[ANIMNUM], Animshown[ANIMNUM];
static uint32_t Minipixels[256] EWRAMBSS;
static int Minichanged, Minix, Miniy;
// Places of the objects in the picture of the level and in the map:
static int16_t Objectpx[52] EWRAMBSS, Objectpy[52] EWRAMBSS, Objectmx[52] EWRAMBSS, Objectmy[52] EWRAMBSS;

static void sprite( int x, int y, int a0, int a1, int a2, int affine = -1 ) {
	if( Oamnum >= 128 || x >= 240 || y >= 160 || x < -128 || y < -128 )
		return;
	uint16_t* o = &Oam[Oamnum*4];
	o[0] = (uint16_t)(a0 | (y & 255));
	o[1] = (uint16_t)(a1 | (x & 511));
	o[2] = (uint16_t)a2;
	Oamnum++;
}

// Digits like those of DIGIT.CPP, seven lines, with a dark border:
static void makedigits( void ) {
	static const uint8_t on[11] = { 0x77, 0x24, 0x5d, 0x6d, 0x2e, 0x6b, 0x7b, 0x25, 0x7f, 0x6f, 0x80 };
	for( int d = 0; d < 11; d++ ) {
		uint8_t p[16][8];
		for( int i = 0; i < 128; i++ )
			p[0][i] = 0;
		for( int i = 0; i < 4; i++ ) {
			if( on[d] & 1 ) p[1][2+i%3] = 1;
			if( on[d] & 2 ) p[2+i][1] = 1;
			if( on[d] & 4 ) p[2+i][5] = 1;
			if( on[d] & 8 ) p[6][2+i%3] = 1;
			if( on[d] & 16 ) p[7+i][1] = 1;
			if( on[d] & 32 ) p[7+i][5] = 1;
			if( on[d] & 64 ) p[11][2+i%3] = 1;
		}
		if( on[d] & 128 )
			p[4][2] = p[4][3] = p[8][2] = p[8][3] = 1;
		vu32* out = (vu32*)(OBJVRAM+(OBJ_DIGITS+d*2)*32);
		for( int y = 0; y < 16; y++ ) {
			uint32_t w = 0;
			for( int x = 0; x < 8; x++ ) {
				int c = p[y][x];
				for( int j = -1; j <= 1 && !c; j++ )
					for( int i = -1; i <= 1; i++ )
						if( y+j >= 0 && y+j < 16 && x+i >= 0 && x+i < 8 && p[y+j][x+i] == 1 )
							c = 2;
				w |= (uint32_t)c << (x*4);
			}
			out[y] = w;
		}
	}
}

static void drawtime( int x, int t ) {
	char s[12];
	formattime( t, s );
	for( int i = 0; i < 8; i++ ) {
		int c = s[i] == ':' ? 10 : s[i]-'0';
		// 8x16, front
		sprite( x, 4, 0x8000, 0x0000, (OBJ_DIGITS+c*2) | 0xf000 );
		x += s[i] == ':' ? 5 : 7;
	}
}

// ---------------------------------------------------------------- Map

#define MINIW 64
#define MINIH 32

IWRAMCODE __attribute__(( noinline )) static void copymini( int mx, int my ) {
	const uint32_t* m = (const uint32_t*)(Packdata+Level->minimap);
	int pitch = (Level->minix+7) >> 3, h = Level->miniy;
	int first = mx >> 3, shift = (mx & 7)*4;
	for( int y = 0; y < MINIH; y++ ) {
		int yy = my+y;
		int inside = yy >= 0 && yy < h;
		const uint32_t* s = m+yy*pitch;
		uint32_t* d = &Minipixels[(y >> 3)*MINIW+(y & 7)];
		uint32_t now = inside && first >= 0 && first < pitch ? s[first] : 0;
		for( int i = 1; i <= MINIW/8; i++ ) {
			int x = first+i;
			uint32_t next = inside && x >= 0 && x < pitch ? s[x] : 0;
			*d = 0x33333333+(shift ? (now >> shift) | (next << (32-shift)) : now);
			d += 8;
			now = next;
		}
	}
	for( int x = 0; x < MINIW; x++ ) {
		int t = (x >> 3)*8, s = (x & 7)*4;
		uint32_t* a = &Minipixels[t];
		uint32_t* b = &Minipixels[(MINIH/8-1)*MINIW+t+7];
		*a = (*a & ~(15u << s)) | (5u << s);
		*b = (*b & ~(15u << s)) | (5u << s);
	}
	for( int y = 0; y < MINIH; y++ ) {
		uint32_t* a = &Minipixels[(y >> 3)*MINIW+(y & 7)];
		a[0] = (a[0] & ~15u) | 5;
		a[MINIW-8] = (a[MINIW-8] & 0x0fffffff) | 0x50000000;
	}
}

static void minidot( int x, int y, int c ) {
	for( int j = y-1; j <= y+1; j++ )
		for( int i = x-1; i <= x+1; i++ )
			if( i > 0 && j > 0 && i < MINIW-1 && j < MINIH-1 && (i != x || j != y) ) {
				uint32_t* p = &Minipixels[((j >> 3)*(MINIW/8)+(i >> 3))*8+(j & 7)];
				int s = (i & 7)*4;
				*p = (*p & ~(15u << s)) | ((uint32_t)c << s);
			}
}

// ---------------------------------------------------------------- Bike

// Points of the bike are relative to its middle, 1/4096 meter, y upwards:
struct pt { int x, y; };
static inline pt operator+( pt a, pt b ) { pt r = { a.x+b.x, a.y+b.y }; return r; }
static inline pt operator-( pt a, pt b ) { pt r = { a.x-b.x, a.y-b.y }; return r; }
static inline pt scale( pt a, int k ) { pt r = { a.x*k >> 12, a.y*k >> 12 }; return r; }
static inline pt rot90( pt a ) { pt r = { -a.y, a.x }; return r; }

#define M( x ) ((int)((x)*4096.0+((x) < 0 ? -0.5 : 0.5)))

IWRAMCODE __attribute__(( noinline )) static uint32_t root( uint32_t v ) {
	uint32_t r = 0, b = 1u << 30;
	while( b > v )
		b >>= 2;
	while( b ) {
		if( v >= r+b ) {
			v -= r+b;
			r = (r >> 1)+b;
		}
		else
			r >>= 1;
		b >>= 2;
	}
	return r;
}

static inline int length( pt a ) { return (int)root( (uint32_t)(a.x*a.x+a.y*a.y) ); }

static int Middlex, Middley;  // Of the bike on the screen, 1/16 pixel
static int Squeezed;          // While turning: everything is narrower
static int Squeeze, Unsqueeze;
static pt Squeezeto;

struct drawn { int16_t x, y, pa, pb, pc, pd; uint8_t part; };
static drawn Drawn[16];
static int Drawnnum;

// The picture with its middle in c, e: unit vector of its x axis, l: length,
// side: unit vector downwards in the picture, w: half of its height.
IWRAMCODE __attribute__(( noinline )) static void draw( int part, pt c, pt e, int l, pt side, int w ) {
	const packpart* p = &GAMEPACK.parts[part];
	if( Drawnnum >= 16 || l < 64 )
		return;
	// Rows of the matrix from meters to pixels of the picture, 4.12 at 24
	// pixels for a meter:
	int k1 = p->w*((4096*4096)/24)/l, k2 = p->h*((4096*4096)/48)/w;
	pt r1 = { e.x*k1 >> 12, e.y*k1 >> 12 }, r2 = { side.x*k2 >> 12, side.y*k2 >> 12 };
	if( Squeezed ) {
		int d = (c.x*Squeezeto.x+c.y*Squeezeto.y) >> 12;
		c = c-scale( Squeezeto, d*(4096-Squeeze) >> 12 );
		d = (r1.x*Squeezeto.x+r1.y*Squeezeto.y) >> 12;
		r1 = r1+scale( Squeezeto, d*(Unsqueeze-4096) >> 12 );
		d = (r2.x*Squeezeto.x+r2.y*Squeezeto.y) >> 12;
		r2 = r2+scale( Squeezeto, d*(Unsqueeze-4096) >> 12 );
	}
	drawn* o = &Drawn[Drawnnum++];
	o->part = (uint8_t)part;
	o->x = (int16_t)((Middlex+(c.x*384 >> 12)) >> 4);
	o->y = (int16_t)((Middley-(c.y*384 >> 12)) >> 4);
	o->pa = (int16_t)((r1.x+8) >> 4);
	o->pb = (int16_t)((-r1.y+8) >> 4);
	o->pc = (int16_t)((r2.x+8) >> 4);
	o->pd = (int16_t)((-r2.y+8) >> 4);
}

// kidoboz of KIRAJ320.CPP: from a to b, a bit longer at both ends
IWRAMCODE __attribute__(( noinline )) static void drawlimb( int part, pt a, pt b, int w, int beyonda, int beyondb, int mirror ) {
	pt v = b-a;
	int l = length( v );
	if( l < 8 )
		return;
	int k = (1 << 24)/l;
	pt e = { v.x*k >> 12, v.y*k >> 12 };
	pt side = rot90( e );
	if( !mirror )
		side = pt{ -side.x, -side.y };
	int half = (beyondb-beyonda) >> 1;
	pt c = { ((a.x+b.x) >> 1)+(e.x*half >> 12), ((a.y+b.y) >> 1)+(e.y*half >> 12) };
	draw( part, c, e, l+beyonda+beyondb, side, w );
}

// kidobozkerek: a round picture
static void drawround( int part, pt c, int radius, int angle, int mirror ) {
	pt e = { lcos( angle ), lsin( angle ) };
	if( mirror )
		e = pt{ -e.x, -e.y };
	pt side = rot90( e );
	if( !mirror )
		side = pt{ -side.x, -side.y };
	draw( part, c, e, radius*2, side, radius );
}

// ketkormetszete of VEKT2.CPP: the joint of two bones
static pt joint( pt r1, pt r2, int l1, int l2 ) {
	pt v = r2-r1;
	int l = length( v );
	if( l < 16 )
		l = 16;
	if( l >= l1+l2 )
		l = l1+l2-1;
	if( l1 >= l+l2 )
		l1 = l+l2-1;
	if( l2 >= l+l1 )
		l2 = l+l1-1;
	int x = (l1*l1-l2*l2+l*l)/(2*l);
	int m2 = l1*l1-x*x;
	int m = m2 > 0 ? (int)root( (uint32_t)m2 ) : 0;
	int k = (1 << 24)/l;
	pt e = { v.x*k >> 12, v.y*k >> 12 };
	return r1+scale( e, x )+scale( rot90( e ), m );
}

static inline int angleof( double a ) { return (int)(a*10430.378350470453); }

// kibike of KIRAJ320.CPP:
static void drawbike( const physview* v, int rest ) {
	// Where everything is between two steps. dt is 0.0055:
	int dt = rest*360 >> 16;
	#define AHEAD( p, s ) ((p)+(int)((int64_t)(s)*dt >> 16))
	int bx = AHEAD( v->x, v->vx ), by = AHEAD( v->y, v->vy );
	#define REL( px, py, pvx, pvy ) pt{ (AHEAD( px, pvx )-bx) >> 4, (AHEAD( py, pvy )-by) >> 4 }
	pt k1 = REL( v->left.x, v->left.y, v->left.vx, v->left.vy );
	pt k2 = REL( v->right.x, v->right.y, v->right.vx, v->right.vy );
	pt rider = REL( v->riderx, v->ridery, v->ridervx, v->ridervy );
	int back = v->backwards;
	int angle = angleof( v->angle ), a1 = angleof( v->left.angle ), a2 = angleof( v->right.angle );
	Drawnnum = 0;

	double turning = (Time-v->turntime)*(1.0/0.35);
	int turn = turning < 0.999 && turning >= 0.0;
	int squeeze = 4096;
	if( turn )
		squeeze = -lcos( (int)(turning*32768.0) );

	// The wheel that is farther away first:
	int firstnow = 1, secondnow = 1;
	if( turn ) {
		if( (squeeze > 0 && !back) || (squeeze <= 0 && back) )
			firstnow = 0;
		else
			secondnow = 0;
	}
	Squeezed = 0;
	if( firstnow )
		drawround( PART_WHEEL, k1, M( 0.395 ), a1, 0 );
	if( secondnow )
		drawround( PART_WHEEL, k2, M( 0.395 ), a2, 0 );

	pt right = { lcos( angle ), lsin( angle ) };
	pt up = rot90( right );
	if( turn && (squeeze < 200 && squeeze > -200) )
		squeeze = squeeze < 0 ? -200 : 200;
	if( turn ) {
		Squeezed = 1;
		Squeezeto = right;
		Squeeze = squeeze;
		Unsqueeze = (4096*4096)/squeeze;
	}
	pt front = k1, rear = k2;
	if( back ) {
		right = pt{ -right.x, -right.y };
		front = k2;
		rear = k1;
	}

	// 0.0045 meters in the directions of the picture of the body, *2^20:
	pt mi = { (right.x*3840+up.x*2741) >> 12, (right.y*3840+up.y*2741) >> 12 };
	pt mj = rot90( mi );
	if( back )
		mj = pt{ -mj.x, -mj.y };
	#define AT( a, b ) pt{ (mi.x*(a)+mj.x*(b)) >> 8, (mi.y*(a)+mj.y*(b)) >> 8 }

	pt handle = AT( 365-390, 420-292 );
	drawlimb( PART_SUSP1, front, handle, M( 0.06 ), M( 0.05 ), M( 0.03 ), 0 );
	drawlimb( PART_SUSP2, AT( 370-390, 420-520 ), rear, M( 0.06 ), 0, M( 0.1 ), 0 );

	pt e = { mi.x*3641 >> 12, mi.y*3641 >> 12 };       // To length 1: 1/0.0045/2^8
	pt side = { -(mj.x*3641 >> 12), -(mj.y*3641 >> 12) };
	draw( PART_BODY, AT( 48, -6 ), e, M( 350*0.0045 ), side, M( 261*0.0045/2 ) );

	pt hip = rider+AT( 75, -47 );
	pt shoulder = rider+AT( 47, 65 );
	pt neck = rider+AT( 41, 70 );
	pt foot = AT( 346-390, 420-514 );
	pt knee = back ? joint( hip, foot, M( 0.51 ), M( 0.51 ) ) : joint( foot, hip, M( 0.51 ), M( 0.51 ) );

	// szamitfejr of LEPTET.CPP:
	pt side2 = { lcos( angle ), lsin( angle ) };
	pt head = rider+scale( up, M( 0.63 ) );
	head = back ? head+scale( side2, M( 0.09 ) ) : head-scale( side2, M( 0.09 ) );
	drawround( PART_HEAD, head, M( 0.238 ), angle, back );

	// The arm swings in a volt:
	pt hand = handle;
	double swing = (Time-v->volttime)*(1.0/0.4);
	if( swing >= 0.0 && swing < 1.0 ) {
		int s = (int)(swing*4096.0);
		int upwards = (v->voltleft != 0) == (back != 0);
		int limit = upwards ? M( 0.25 ) : M( 0.2 );
		int amount = s < limit ? s*4096/limit : 4096-(s-limit)*4096/(4096-limit);
		int alfa = (upwards ? 28161 : -16689)*amount >> 12;   // 2.7, -1.6
		int longer = 4096+((upwards ? M( -0.3 ) : M( 0.15 ))*amount >> 12);
		if( !back )
			alfa = -alfa;
		pt arm = hand-shoulder;
		int c = lcos( alfa ), sn = lsin( alfa );
		pt turned = { (c*arm.x-sn*arm.y) >> 12, (sn*arm.x+c*arm.y) >> 12 };
		hand = shoulder+scale( turned, longer );
	}
	pt elbow = back ? joint( hand, shoulder, M( 0.3234 ), M( 0.3444 ) ) :
			joint( shoulder, hand, M( 0.3444 ), M( 0.3234 ) );

	drawlimb( PART_THIGH, knee, hip, M( 0.14 ), M( 0.03 ), M( 0.1 ), back );
	drawlimb( PART_LEG, foot, knee, M( 0.21 ), M( 0.03 ), M( 0.03 ), back );
	drawlimb( PART_TORSO, hip, neck, M( 0.2 ), M( 0.1 ), M( 0.05 ), back );
	drawlimb( PART_UPARM, elbow, shoulder, M( 0.11 ), M( 0.08 ), M( 0.1 ), !back );
	drawlimb( PART_FOREARM, hand, elbow, M( 0.076 ), M( 0.08 ), M( 0.1 ), back );

	Squeezed = 0;
	if( !firstnow )
		drawround( PART_WHEEL, k1, M( 0.395 ), a1, 0 );
	if( !secondnow )
		drawround( PART_WHEEL, k2, M( 0.395 ), a2, 0 );
}

// Last drawn is in front, which is the first in the OAM:
static void bikesprites( void ) {
	for( int i = Drawnnum-1; i >= 0; i-- ) {
		const drawn* d = &Drawn[i];
		const packpart* p = &GAMEPACK.parts[d->part];
		// Only those that do not fit when they are turned need a double frame:
		int twice = d->part == PART_SUSP1 || d->part == PART_LEG || d->part == PART_THIGH;
		int half = twice ? p->size : p->size/2;
		int matrix = Drawnnum-1-i, size = p->size == 64 ? 3 : p->size == 32 ? 2 : 1;
		sprite( d->x-half, d->y-half, 0x2100 | (twice ? 0x200 : 0), (matrix << 9) | (size << 14),
			Partplace[d->part] | 0x0800 );
		uint16_t* m = &Oam[matrix*16];
		m[3] = (uint16_t)d->pa;
		m[7] = (uint16_t)d->pb;
		m[11] = (uint16_t)d->pc;
		m[15] = (uint16_t)d->pd;
	}
}

// ---------------------------------------------------------------- A frame

void video_scene( int rest, int busy ) {
	physview v;
	phys_view( &v );
	int dt = rest*360 >> 16;
	int wx = AHEAD( v.x, v.vx ), wy = AHEAD( v.y, v.vy );

	// The bike is at 15% or 85% of the width, baljobbelintez of LEJATSZO.CPP:
	double passed = (Time-v.viewturntime)*2.0;
	int part = passed >= 1.0 ? 65536 : (int)(passed*65536.0);
	if( v.viewbackwards )
		part = 65536-part;
	int left = 36+(part*168 >> 16);
	// Pixels of the level, 1/16:
	int px = (int)(((int64_t)wx*24-Level->pixelx) >> 12);
	int py = (int)((-(int64_t)wy*24-Level->pixely) >> 12);
	Scrollx = (px >> 4)-left;
	Scrolly = (py >> 4)-80;
	Skyx = Scrollx >> 1;
	Middlex = px-(Scrollx << 4);
	Middley = py-(Scrolly << 4);
	LAP( 3 );
	movewindow( Scrollx >> 3, Scrolly >> 3 );
	LAP( 4 );

	Oamnum = 0;
	if( Timeron ) {
		if( Besttime )
			drawtime( 6, Besttime );
		drawtime( 182, phys_hundredths() );
	}

	LAP( 5 );
	// Map, on the side of the bike:
	const packobject* objects = (const packobject*)(Packdata+Level->objects);
	static int counter = 4;
	if( Minimapon ) {
		// The frames with two steps of the physics have no time for it:
		if( ++counter >= 2 && (!busy || counter >= 4) ) {
			counter = 0;
			int bx = px/192, by = py/192;
			Minix = bx-(13+(part*38 >> 16));
			Miniy = by-16;
			copymini( Minix, Miniy );
			for( int i = 0; i < Level->objectnum; i++ ) {
				if( !Active[i] || objects[i].type > 2 )
					continue;
				minidot( Objectmx[i]-Minix, Objectmy[i]-Miniy, objects[i].type == 1 ? 8 : 7 );
			}
			minidot( bx-Minix, by-Miniy, 6 );
			Minichanged = 1;
		}
		sprite( 20+(part*136 >> 16), 126, 0x4000, 0xc000, OBJ_MINIMAP | 0xf000 );
	}

	LAP( 6 );
	drawbike( &v, rest );
	// Matrixes are spread over the first entries, so these are always used:
	bikesprites();
	LAP( 7 );

	for( int i = 0; i < ANIMNUM; i++ )
		Animframe[i] = (int)(Time*(1.0/0.014)) % GAMEPACK.anims[i].frames;
	int wave = (int)(Time*(15.5*10430.378));
	for( int i = 0; i < Level->objectnum; i++ ) {
		const packobject* o = &objects[i];
		if( !Active[i] || o->type == 4 )
			continue;
		int x = Objectpx[i]-Scrollx, y = Objectpy[i]-Scrolly, anim = ANIM_KILLER;
		if( x < -16 || y < -20 || x > 256 || y > 180 )
			continue;
		if( o->type != 3 ) {
			y -= 5*lsin( wave+(o->phase << 6) ) >> 13;
			anim = o->type == 1 ? ANIM_EXIT : ANIM_FOOD1+(o->picture & 1);
		}
		sprite( x-16, y-16, 0x2000, 0x8000, (OBJ_ANIMS+anim*32) | 0x0800 );
	}
	for( int i = Oamnum; i < 128; i++ )
		Oam[i*4] = 0x0200;
}

void video_show( void ) {
	BGHOFS( 1 ) = BGHOFS( 2 ) = (uint16_t)Scrollx;
	BGVOFS( 1 ) = BGVOFS( 2 ) = (uint16_t)Scrolly;
	BGHOFS( 3 ) = (uint16_t)Skyx;
	dmacopy( Oam, 0x07000000, 1024 );
	dmacopy( Maps[0], VRAM+0xe800, 2048 );
	dmacopy( Maps[1], VRAM+0xf000, 2048 );
	const uint8_t* tiles = Packdata+Level->tiles;
	for( int i = 0; i < Uploadnum; i++ )
		dmacopy( tiles+(Uploads[i] >> 10)*64, VRAM+(Uploads[i] & 1023)*64, 64 );
	Uploadnum = 0;
	for( int i = 0; i < ANIMNUM; i++ )
		if( Animframe[i] != Animshown[i] ) {
			Animshown[i] = Animframe[i];
			dmacopy( Packdata+GAMEPACK.anims[i].pixels+Animframe[i]*1024,
				OBJVRAM+(OBJ_ANIMS+i*32)*32, 1024 );
		}
	if( Minichanged ) {
		Minichanged = 0;
		dmacopy( Minipixels, OBJVRAM+OBJ_MINIMAP*32, 1024 );
	}
}

void video_fade( int level ) {
	BLDCNT = 0x00ff;
	BLDY = (uint16_t)level;
}

static void clear( void* p, int bytes ) {
	uint32_t* d = (uint32_t*)p;
	for( int i = 0; i < bytes/4; i++ )
		d[i] = 0;
}

void video_game( int level ) {
	DISPCNT = 0x80;
	Level = &GAMEPACK.levels[level];
	dmacopy( GAMEPACK.bgcolors, 0x05000000, 512 );
	dmacopy( GAMEPACK.objcolors, 0x05000200, 512 );
	const packsky* sky = &GAMEPACK.skies[Level->sky];
	dmacopy( sky->colors, 0x05000000+224*2, 32 );
	dmacopy( Packdata+sky->tiles, VRAM+0x9800, sky->tilenum*32 );
	const uint16_t* skymap = (const uint16_t*)(Packdata+sky->map);
	for( int i = 0; i < 1024; i++ )
		((vu16*)(VRAM+0xf800))[i] = (uint16_t)((i < 640 ? skymap[i] : 0)+192+0xe000);
	for( int i = 0; i < 16; i++ )
		((vu32*)VRAM)[i] = 0;
	// The timer and the map: light, dark, ground, air, frame, bike, food, exit
	static const uint16_t colors[9] = { 0, 0x7fff, 0x0000, 0x2442, 0x6e2a, 0x03e0, 0x03ff, 0x001f, 0x7fff };
	for( int i = 0; i < 9; i++ )
		OBJPAL[240+i] = colors[i];

	makedigits();
	int place = OBJ_PARTS;
	for( int i = 0; i < PARTNUM; i++ ) {
		const packpart* p = &GAMEPACK.parts[i];
		Partplace[i] = place;
		dmacopy( Packdata+p->pixels, OBJVRAM+place*32, p->size*p->size );
		place += p->size*p->size/32;
	}
	for( int i = 0; i < ANIMNUM; i++ )
		Animshown[i] = -1;

	clear( Slotof, sizeof( Slotof ) );
	clear( Uses, sizeof( Uses ) );
	clear( Cells, sizeof( Cells ) );
	clear( Maps, sizeof( Maps ) );
	Freenum = 0;
	for( int i = SLOTS-1; i > 0; i-- )
		Freeslots[Freenum++] = (uint16_t)i;
	Uploadnum = 0;
	Levelmap[0] = (const uint16_t*)(Packdata+Level->map[0]);
	Levelmap[1] = (const uint16_t*)(Packdata+Level->map[1]);
	Blocks = (const uint16_t*)(Packdata+Level->blocks);
	Windowx = Windowy = -1000;
	const packobject* o = (const packobject*)(Packdata+Level->objects);
	for( int i = 0; i < Level->objectnum; i++ ) {
		Objectpx[i] = (int16_t)(o[i].x*24.0-Level->pixelx*(1.0/65536));
		Objectpy[i] = (int16_t)(o[i].y*-24.0-Level->pixely*(1.0/65536));
		Objectmx[i] = Objectpx[i]/12;
		Objectmy[i] = Objectpy[i]/12;
	}

	video_scene( 0, 0 );
	video_show(); // With the screen off this may take long
	BGCNT( 1 ) = 0x1e81;  // 8 bit, map at f000, priority 1
	BGCNT( 2 ) = 0x1d82;  // e800
	BGCNT( 3 ) = 0x1f0b;  // 4 bit, tiles from 8000, map at f800
	BGVOFS( 3 ) = 0;
	waitframe();
	DISPCNT = 0x1e40;     // BG1-3 and sprites, linear sprite memory
}

// ---------------------------------------------------------------- Menus

static uint32_t Canvas[600*8] EWRAMBSS;
static int Helmetx, Helmety;

void video_menu( const packscreen* s ) {
	DISPCNT = 0x80;
	dmacopy( s->colors, 0x05000000, 512 );
	dmacopy( GAMEPACK.objcolors, 0x05000200, 512 );
	// 15 shades of yellow on dark green:
	for( int i = 1; i < 16; i++ ) {
		int r = 2+i*29/15, g = 6+i*25/15, b = 2+i*2/15;
		BGPAL[240+i] = (uint16_t)(r | (g << 5) | (b << 10));
	}
	dmacopy( Packdata+s->tiles, VRAM, s->tilenum*64 );
	const uint16_t* map = (const uint16_t*)(Packdata+s->map);
	vu16 *a = (vu16*)(VRAM+0xf000), *b = (vu16*)(VRAM+0xf800);
	for( int y = 0; y < 20; y++ )
		for( int x = 0; x < 32; x++ ) {
			a[y*32+x] = x < 30 ? map[y*30+x] : 0;
			b[y*32+x] = (uint16_t)(x < 30 ? (192+y*30+x) | 0xf000 : 192);
		}
	BGCNT( 1 ) = 0x1e83;
	BGCNT( 0 ) = 0x1f08;
	for( int i = 0; i < 2; i++ )
		BGHOFS( i ) = BGVOFS( i ) = 0;
	text_clear();
	text_helmet( -1, 0 );
	text_show();
	DISPCNT = 0x1340;
}

void text_clear( void ) {
	clear( Canvas, sizeof( Canvas ) );
}

int text_width( const char* s ) {
	int w = 0;
	for( ; *s; s++ )
		w += *s == ' ' ? 5 : GAMEPACK.glyphs[*s & 127].w;
	return w;
}

void text_write( int x, int y, const char* s ) {
	for( ; *s; s++ ) {
		const packglyph* g = &GAMEPACK.glyphs[*s & 127];
		if( *s == ' ' ) {
			x += 5;
			continue;
		}
		const uint8_t* p = Packdata+g->pixels;
		for( int j = 0; j < g->h; j++ )
			for( int i = 0; i < g->w; i++ ) {
				int c = *p++, px = x+i, py = y+g->y+j;
				if( !c || px < 0 || py < 0 || px >= 240 || py >= 160 )
					continue;
				uint32_t* d = &Canvas[((py >> 3)*30+(px >> 3))*8+(py & 7)];
				int shift = (px & 7)*4;
				if( ((*d >> shift) & 15) < (uint32_t)c )
					*d = (*d & ~(15u << shift)) | ((uint32_t)c << shift);
			}
		x += g->w;
	}
}

void text_center( int y, const char* s ) {
	text_write( 120-text_width( s )/2, y, s );
}

void text_helmet( int x, int y ) {
	Helmetx = x;
	Helmety = y;
}

// Every frame, as the helmet turns around:
void text_show( void ) {
	clear( Oam, 16 );
	for( int i = 0; i < 128; i++ )
		Oam[i*4] = 0x0200;
	if( Helmetx >= 0 ) {
		Oam[0] = (uint16_t)(0x2000 | (Helmety & 255));
		Oam[1] = (uint16_t)(0x8000 | (Helmetx & 511));
		Oam[2] = 0;
	}
	waitframe();
	dmacopy( Oam, 0x07000000, 1024 );
	if( Helmetx >= 0 )
		dmacopy( Packdata+GAMEPACK.helmet+(Frames/2 % GAMEPACK.helmetframes)*1024, OBJVRAM, 1024 );
	dmacopy( Canvas, VRAM+0x9800, sizeof( Canvas ) );
}

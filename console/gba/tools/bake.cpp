// bake <output>
// Run in a folder with elma.res and lgr/default.lgr of the original game.
// Makes the data of the GBA version, see ../src/pack.h. The levels are drawn
// by the game's own code (ecset), once, at 24 pixels for a meter, and cut into
// 8x8 tiles. Lines and objects come from the game's own level loader.

#include <vector>
#include <map>
#include <set>
#include <string>
#include <algorithm>
#include <math.h>
#include "../../../port/shim/compat.h"
#define private public
#define class struct
#include "../../../src/ALL.H"
#undef private
#undef class
#include "../src/pack.h"
using namespace std;

extern anim* Psisak;
void initqopen( void ), initmenukep1( void ), initmenukep2( void );

#define BGCOLORS 223   // The sky and the text have the last two banks
#define OBJCOLORS 239  // The timer has the last bank
#define MARGINX 232    // How far the view can go beyond the lines of a level
#define MARGINY 96

typedef vector<unsigned char> bytes;

static bytes Out;
static pack Head;

static uint32_t add( const void* data, size_t size, int align = 4 ) {
	while( Out.size() % align )
		Out.push_back( 0 );
	uint32_t pos = (uint32_t)Out.size();
	Out.insert( Out.end(), (const unsigned char*)data, (const unsigned char*)data+size );
	return pos;
}

static void fail( const char* text, int value = 0 ) {
	fprintf( stderr, "bake: %s (%d)\n", text, value );
	exit( 1 );
}

// ---------------------------------------------------------------- Colors

struct color { double r, g, b; };  // 0 - 63

static uint16_t gbacolor( color c ) {
	int r = int(c.r/2+0.25), g = int(c.g/2+0.25), b = int(c.b/2+0.25);
	return (uint16_t)(min( r, 31 ) | (min( g, 31 ) << 5) | (min( b, 31 ) << 10));
}

static double distance( color a, color b ) {
	double r = a.r-b.r, g = a.g-b.g, bb = a.b-b.b;
	return r*r*3+g*g*5+bb*bb*2;
}

static color palcolor( const unsigned char* pal, int i ) {
	color c = { (double)pal[i*3], (double)pal[i*3+1], (double)pal[i*3+2] };
	return c;
}

static int nearest( const vector<color>& pal, color c ) {
	int best = 0;
	double bestd = 1e9;
	for( int i = 0; i < (int)pal.size(); i++ ) {
		double d = distance( pal[i], c );
		if( d < bestd ) {
			bestd = d;
			best = i;
		}
	}
	return best;
}

// Picks count colors: median cut, then a few rounds of k-means.
static vector<color> reduce( const map<uint32_t,pair<color,double> >& used, int count ) {
	typedef pair<color,double> item;
	vector<item> all;
	for( map<uint32_t,item>::const_iterator i = used.begin(); i != used.end(); ++i )
		all.push_back( i->second );
	vector<color> pal;
	if( (int)all.size() <= count ) {
		for( size_t i = 0; i < all.size(); i++ )
			pal.push_back( all[i].first );
		return pal;
	}
	vector<vector<item> > boxes( 1, all );
	while( (int)boxes.size() < count ) {
		int best = -1, axis = 0;
		double bestv = 0;
		for( size_t b = 0; b < boxes.size(); b++ )
			for( int a = 0; a < 3; a++ ) {
				double lo = 1e9, hi = -1, w = 0;
				for( size_t i = 0; i < boxes[b].size(); i++ ) {
					double v = (&boxes[b][i].first.r)[a];
					lo = min( lo, v ); hi = max( hi, v ); w += boxes[b][i].second;
				}
				double v = (hi-lo)*(hi-lo)*(a == 1 ? 5 : a ? 2 : 3)*pow( w, 0.3 );
				if( boxes[b].size() > 1 && v > bestv ) {
					bestv = v; best = (int)b; axis = a;
				}
			}
		if( best < 0 )
			break;
		vector<item>& b = boxes[best];
		sort( b.begin(), b.end(), [axis]( const item& x, const item& y ) {
			return (&x.first.r)[axis] < (&y.first.r)[axis]; } );
		double w = 0, half = 0;
		for( size_t i = 0; i < b.size(); i++ )
			w += b[i].second;
		size_t cut = 0;
		while( cut < b.size()-1 && half+b[cut].second <= w/2 )
			half += b[cut++].second;
		cut = max( (size_t)1, min( cut, b.size()-1 ) );
		vector<item> second( b.begin()+cut, b.end() );
		b.resize( cut );
		boxes.push_back( second );
	}
	pal.resize( boxes.size() );
	for( size_t b = 0; b < boxes.size(); b++ ) {
		color s = { 0, 0, 0 };
		double w = 0;
		for( size_t i = 0; i < boxes[b].size(); i++ ) {
			double k = boxes[b][i].second;
			s.r += boxes[b][i].first.r*k; s.g += boxes[b][i].first.g*k; s.b += boxes[b][i].first.b*k;
			w += k;
		}
		s.r /= w; s.g /= w; s.b /= w;
		pal[b] = s;
	}
	for( int round = 0; round < 8; round++ ) {
		vector<color> sum( pal.size(), color{ 0, 0, 0 } );
		vector<double> w( pal.size(), 0.0 );
		for( size_t i = 0; i < all.size(); i++ ) {
			int n = nearest( pal, all[i].first );
			double k = all[i].second;
			sum[n].r += all[i].first.r*k; sum[n].g += all[i].first.g*k; sum[n].b += all[i].first.b*k;
			w[n] += k;
		}
		for( size_t i = 0; i < pal.size(); i++ )
			if( w[i] > 0 )
				pal[i] = color{ sum[i].r/w[i], sum[i].g/w[i], sum[i].b/w[i] };
	}
	return pal;
}

struct histogram {
	map<uint32_t,pair<color,double> > used;
	void count( color c, double weight = 1.0 ) {
		uint32_t key = (int(c.r+0.5) << 16) | (int(c.g+0.5) << 8) | int(c.b+0.5);
		pair<color,double>& p = used[key];
		p.first = c;
		p.second += weight;
	}
};

// ---------------------------------------------------------------- Pictures

struct rgba { color c; int solid; };

struct picture {
	int w, h;
	vector<rgba> p;
	picture( int w_ = 0, int h_ = 0 ) : w( w_ ), h( h_ ), p( w_*h_, rgba{ { 0, 0, 0 }, 0 } ) {}
	rgba& at( int x, int y ) { return p[y*w+x]; }
};

// The average of the covered area:
static picture resize( picture& s, int w, int h ) {
	picture d( w, h );
	for( int y = 0; y < h; y++ )
		for( int x = 0; x < w; x++ ) {
			double x1 = double(x)*s.w/w, x2 = double(x+1)*s.w/w;
			double y1 = double(y)*s.h/h, y2 = double(y+1)*s.h/h;
			double r = 0, g = 0, b = 0, full = 0, empty = 0;
			for( int sy = int(y1); sy < s.h && sy < y2; sy++ )
				for( int sx = int(x1); sx < s.w && sx < x2; sx++ ) {
					double k = (min( y2, sy+1.0 )-max( y1, double(sy) ))*
							(min( x2, sx+1.0 )-max( x1, double(sx) ));
					rgba& p = s.at( sx, sy );
					if( !p.solid ) {
						empty += k;
						continue;
					}
					full += k;
					r += p.c.r*k; g += p.c.g*k; b += p.c.b*k;
				}
			if( full > 0 && full >= empty )
				d.at( x, y ) = rgba{ { r/full, g/full, b/full }, 1 };
		}
	return d;
}

static void blit( picture& d, picture& s, int dx, int dy ) {
	for( int y = 0; y < s.h; y++ )
		for( int x = 0; x < s.w; x++ )
			if( s.at( x, y ).solid && x+dx >= 0 && y+dy >= 0 && x+dx < d.w && y+dy < d.h )
				d.at( x+dx, y+dy ) = s.at( x, y );
}

static picture frompic8( pic8* s, const unsigned char* pal, int clear = -1, int flip = 0 ) {
	picture d( s->getxsize(), s->getysize() );
	for( int y = 0; y < d.h; y++ )
		for( int x = 0; x < d.w; x++ ) {
			int c = s->getptr( flip ? d.h-1-y : y )[x];
			if( c != clear )
				d.at( x, y ) = rgba{ palcolor( pal, c ), 1 };
		}
	return d;
}

static picture fromkiskep( kiskep* s ) {
	picture d( s->xsize, s->ysize );
	for( int y = 0; y < d.h; y++ )
		for( int x = 0; x < d.w; x++ )
			if( s->tomb[y*256+x] != s->lyuk )
				d.at( x, y ) = rgba{ palcolor( Plgr->paltomb, s->tomb[y*256+x] ), 1 };
	return d;
}

// Order of the pixels in the tiles of a sprite:
static bytes tiled( const vector<unsigned char>& p, int w, int h ) {
	bytes d;
	for( int ty = 0; ty < h; ty += 8 )
		for( int tx = 0; tx < w; tx += 8 )
			for( int y = 0; y < 8; y++ )
				for( int x = 0; x < 8; x++ )
					d.push_back( p[(ty+y)*w+tx+x] );
	return d;
}

// ---------------------------------------------------------------- Levels

struct levelimage {
	int w, h;
	vector<short> p[2];  // Behind and before the bike, -1: nothing
};

// The sky is found by drawing everything twice, with two different skies:
static void drawlayer( ecset* e, int x0, int y0, levelimage* im, int layer ) {
	im->p[layer].assign( im->w*im->h, -1 );
	pic8* sky = Plgr->peg;
	static pic8 *a = NULL, *b, *pa, *pb;
	if( !a ) {
		a = new pic8( 2000, 480 ); b = new pic8( 2000, 480 );
		a->fillbox( 1 ); b->fillbox( 2 );
		pa = new pic8( SCREENX, SCREENY ); pb = new pic8( SCREENX, SCREENY );
	}
	if( sky->getxsize() > 2000 || sky->getysize() > 480 )
		fail( "sky is too big" );
	a->ysize = b->ysize = sky->getysize();
	for( int y = 0; y < im->h; y += SCREENY )
		for( int x = 0; x < im->w; x += SCREENX ) {
			int w = min( SCREENX, im->w-x ), h = min( SCREENY, im->h-y );
			vekt2 corner = e->origo + vekt2( (x+x0+0.5)*Aranyrec, (y+y0+0.5)*Aranyrec );
			pa->fillbox( 1 ); pb->fillbox( 2 );
			Plgr->peg = a;
			e->kitesz( 1, pa, corner, 0, 0, w-1, h-1 );
			Plgr->peg = b;
			e->kitesz( 1, pb, corner, 0, 0, w-1, h-1 );
			Plgr->peg = sky;
			for( int j = 0; j < h; j++ )
				for( int i = 0; i < w; i++ ) {
					int c = pa->getptr( j )[i];
					if( c == pb->getptr( j )[i] )
						im->p[layer][(im->h-1-(y+j))*im->w+x+i] = (short)c;
				}
		}
}

// The sizes of textures become multiples of 8, so that their tiles repeat:
static void aligntextures( void ) {
	for( int i = 0; i < Plgr->texturaszam; i++ ) {
		textura* t = &Plgr->texturak[i];
		if( strcmpi( t->nev, "sky" ) == 0 || strcmpi( t->nev, "qgrass" ) == 0 )
			continue;
		picture s = frompic8( t->ppic, Plgr->paltomb );
		picture one( t->origxsize, s.h );
		blit( one, s, 0, 0 );
		int w = max( 8, (one.w+4)/8*8 ), h = max( 8, (one.h+4)/8*8 );
		picture r = resize( one, w, h );
		vector<color> pal;
		for( int c = 0; c < 256; c++ )
			pal.push_back( palcolor( Plgr->paltomb, c ) );
		int times = 600/w+1;
		pic8* d = new pic8( w*times, h );
		for( int y = 0; y < h; y++ )
			for( int x = 0; x < w; x++ ) {
				int c = nearest( pal, r.at( x, y ).c );
				for( int k = 0; k < times; k++ )
					d->ppixel( k*w+x, y, (unsigned char)c );
			}
		delete t->ppic;
		t->ppic = d;
		t->origxsize = w;
	}
}

static int32_t fixed( double x ) { return (int32_t)floor( x*65536.0+0.5 ); }

static map<string,int> Skyindex;

static void bakesky( const char* name ) {
	int n = (int)Skyindex.size();
	if( n >= PACKSKIES )
		fail( "too many skies" );
	Skyindex[name] = n;
	textura* t = &Plgr->texturak[Plgr->gettexturaindex( (char*)name )];
	picture s = frompic8( t->ppic, Plgr->paltomb, -1, 1 );
	picture one( t->origxsize, s.h );
	blit( one, s, 0, 0 );
	// 256 pixels wide, as it has to repeat there; 160 high:
	int times = max( 1, (256+one.w/2)/one.w );
	picture p( 256, 160 );
	if( one.h >= 160 )
		p = resize( one, 256, 160 );
	else {
		picture wide( one.w*times, one.h );
		for( int i = 0; i < times; i++ )
			blit( wide, one, i*one.w, 0 );
		picture r = resize( wide, 256, one.h );
		for( int y = 0; y < 160; y += one.h )
			blit( p, r, 0, y );
	}
	histogram hist;
	for( size_t i = 0; i < p.p.size(); i++ )
		hist.count( p.p[i].c );
	vector<color> pal = reduce( hist.used, 15 );
	packsky* k = &Head.skies[n];
	for( size_t i = 0; i < pal.size(); i++ )
		k->colors[i+1] = gbacolor( pal[i] );
	map<bytes,int> dict;
	bytes tiles;
	vector<uint16_t> cells;
	for( int ty = 0; ty < 20; ty++ )
		for( int tx = 0; tx < 32; tx++ ) {
			bytes b( 32 );
			for( int y = 0; y < 8; y++ )
				for( int x = 0; x < 8; x++ )
					b[y*4+x/2] |= (nearest( pal, p.at( tx*8+x, ty*8+y ).c )+1) << (x & 1 ? 4 : 0);
			if( !dict.count( b ) ) {
				int id = (int)dict.size();
				dict[b] = id;
				tiles.insert( tiles.end(), b.begin(), b.end() );
			}
			cells.push_back( (uint16_t)dict[b] );
		}
	k->tilenum = (int)dict.size();
	k->tiles = add( tiles.data(), tiles.size() );
	k->map = add( cells.data(), cells.size()*2 );
}

static levelimage Images[PACKLEVELS];

static void bakelevel( int index ) {
	char file[20];
	sprintf( file, "QWQUU%03d.LEV", index+1 );
	if( !floadlevel_p( file ) )
		fail( "bad level", index+1 );
	packlevel* l = &Head.levels[index];
	const char* name = getleveldescription( index );
	for( int i = 0; i < 31 && name[i] && name[i] != '\r' && name[i] != '\n'; i++ )
		l->name[i] = name[i];

	// Lines, in the order of the original grid:
	double minx = 1e9, miny = 1e9, maxx = -1e9, maxy = -1e9;
	vector<packline> lines;
	for( int i = 0; i < Pszak->szam; i++ ) {
		vonal* v = &Pszak->tomb[i];
		packline p = { v->r.x, v->r.y, v->v.x, v->v.y, v->egyseg.x, v->egyseg.y, v->hossz };
		double ax = v->r.x, bx = ax+v->v.x, ay = v->r.y, by = ay+v->v.y;
		double reach = 0.402;
		p.x1 = fixed( min( ax, bx )-reach ); p.x2 = fixed( max( ax, bx )+reach );
		p.y1 = fixed( min( ay, by )-reach ); p.y2 = fixed( max( ay, by )+reach );
		lines.push_back( p );
		minx = min( minx, min( ax, bx ) ); maxx = max( maxx, max( ax, bx ) );
		miny = min( miny, min( ay, by ) ); maxy = max( maxy, max( ay, by ) );
	}
	l->linenum = (int)lines.size();
	l->lines = add( lines.data(), lines.size()*sizeof( packline ), 8 );
	l->xdim = Pszak->xdim;
	l->ydim = Pszak->ydim;
	l->originx = Pszak->origo.x;
	l->originy = Pszak->origo.y;
	vector<uint16_t> cells, items;
	for( int i = 0; i < l->xdim*l->ydim; i++ ) {
		cells.push_back( (uint16_t)items.size() );
		for( vonalnode* n = Pszak->tertomb[i]; n; n = n->pnext )
			items.push_back( (uint16_t)(n->pvonal-Pszak->tomb) );
		if( items.size() > 65000 )
			fail( "too many lines", index+1 );
	}
	cells.push_back( (uint16_t)items.size() );
	l->cells = add( cells.data(), cells.size()*2 );
	l->cellitems = add( items.data(), items.size()*2 );

	// Pictures:
	ecset* e = Pecsetalso;
	levelimage* im = &Images[index];
	int x0 = int((minx-e->origo.x)*Arany)-MARGINX, y0 = int((miny-e->origo.y)*Arany)-MARGINY;
	im->w = (int((maxx-minx)*Arany)+2*MARGINX+31)/32*32;
	im->h = (int((maxy-miny)*Arany)+2*MARGINY+31)/32*32;
	if( x0 < 20 || y0 < 20 || x0+im->w > e->maxx-20 || y0+im->h > e->sorszam-20 )
		fail( "the level is too close to the border", index+1 );
	drawlayer( Pecsetalso, x0, y0, im, 0 );
	drawlayer( Pecsetfelso, x0, y0, im, 1 );
	double px = e->origo.x*Arany+x0, py = -(e->origo.y*Arany+y0+im->h);
	l->pixelx = fixed( px );
	l->pixely = fixed( py );
	l->tilesx = im->w/8;
	l->tilesy = im->h/8;
	if( !Skyindex.count( Ptop->bgnev ) )
		bakesky( Ptop->bgnev );
	l->sky = Skyindex[Ptop->bgnev];

	// Map, 2 pixels for a meter: a point is in the air if there is an odd
	// number of lines to the left of it
	l->minix = im->w/12;
	l->miniy = im->h/12;
	int pitch = (l->minix+7)/8*4;
	bytes mini( pitch*l->miniy );
	for( int y = 0; y < l->miniy; y++ ) {
		double wy = -((y+0.5)*12+py)/Arany+1e-7;
		vector<double> cross;
		for( size_t i = 0; i < lines.size(); i++ ) {
			double a = lines[i].y-wy, b = a+lines[i].vy;
			if( (a > 0) != (b > 0) )
				cross.push_back( lines[i].x+lines[i].vx*(a/(a-b)) );
		}
		for( int x = 0; x < l->minix; x++ ) {
			double wx = ((x+0.5)*12+px)/Arany;
			int n = 0;
			for( size_t i = 0; i < cross.size(); i++ )
				n += cross[i] < wx;
			mini[y*pitch+x/2] |= (n & 1) << (x & 1)*4;
		}
	}
	l->minimap = add( mini.data(), mini.size() );

	// Objects, as the game has them while playing:
	Ptop->kereklefejjel();
	Ptop->killerekelore();
	vector<packobject> objects;
	srand( index );
	for( int i = 0; i < MAXKEREK && Ptop->kerektomb[i]; i++ ) {
		kerek* k = Ptop->kerektomb[i];
		packobject o = { k->r.x, k->r.y, k->tipus, k->kajatipus,
			k->foodsorszam % Plgr->foodszam, rand() & 1023 };
		if( k->tipus == T_KAJA )
			l->apples++;
		if( k->tipus == T_KEZDO ) {
			l->startx = k->r.x;
			l->starty = k->r.y;
		}
		objects.push_back( o );
	}
	l->objectnum = (int)objects.size();
	l->objects = add( objects.data(), objects.size()*sizeof( packobject ), 8 );
	Ptop->kerekjolalljon();
}

static int Totaltiles = 0, Worst = 0;

static void baketiles( int index, const vector<int>& tobg ) {
	packlevel* l = &Head.levels[index];
	levelimage* im = &Images[index];
	map<bytes,int> dict;
	bytes tiles( 64, 0 );
	dict[tiles] = 0;
	vector<uint16_t> cells[2], blocks;
	map<vector<uint16_t>,int> blockdict;
	for( int k = 0; k < 2; k++ ) {
		for( int ty = 0; ty < l->tilesy; ty++ )
			for( int tx = 0; tx < l->tilesx; tx++ ) {
				bytes b( 64 );
				for( int y = 0; y < 8; y++ )
					for( int x = 0; x < 8; x++ ) {
						int c = im->p[k][(ty*8+y)*im->w+tx*8+x];
						b[y*8+x] = (unsigned char)(c < 0 ? 0 : tobg[c]);
					}
				map<bytes,int>::iterator i = dict.find( b );
				int id;
				if( i == dict.end() ) {
					id = (int)dict.size();
					dict[b] = id;
					tiles.insert( tiles.end(), b.begin(), b.end() );
				}
				else
					id = i->second;
				cells[k].push_back( (uint16_t)id );
			}
		vector<uint16_t> blockmap;
		for( int by = 0; by < l->tilesy; by += 4 )
			for( int bx = 0; bx < l->tilesx; bx += 4 ) {
				vector<uint16_t> b;
				for( int i = 0; i < 16; i++ )
					b.push_back( cells[k][(by+i/4)*l->tilesx+bx+i%4] );
				if( !blockdict.count( b ) ) {
					int id = (int)blockdict.size();
					blockdict[b] = id;
					blocks.insert( blocks.end(), b.begin(), b.end() );
				}
				blockmap.push_back( (uint16_t)blockdict[b] );
			}
		l->map[k] = add( blockmap.data(), blockmap.size()*2 );
	}
	if( blockdict.size() > 65535 )
		fail( "too many blocks", index+1 );
	l->blocks = add( blocks.data(), blocks.size()*2 );
	if( dict.size() > 65535 )
		fail( "too many tiles", index+1 );
	l->tilenum = (int)dict.size();
	l->tiles = add( tiles.data(), tiles.size() );
	Totaltiles += l->tilenum;

	// How many different tiles a view can have (32x22 with the borders):
	vector<int> count( dict.size() );
	int worst = 0;
	for( int y = 0; y+22 <= l->tilesy; y++ ) {
		fill( count.begin(), count.end(), 0 );
		int n = 0;
		for( int x = 0; x < l->tilesx; x++ ) {
			for( int k = 0; k < 2; k++ )
				for( int j = 0; j < 22; j++ ) {
					int id = cells[k][(y+j)*l->tilesx+x];
					if( id && !count[id]++ )
						n++;
					if( x >= 32 ) {
						id = cells[k][(y+j)*l->tilesx+x-32];
						if( id && !--count[id] )
							n--;
					}
				}
			worst = max( worst, n );
		}
	}
	Worst = max( Worst, worst );
	im->p[0].clear();
	im->p[1].clear();
}

// ---------------------------------------------------------------- Sprites

struct sprite8 { picture p; uint32_t* target; };
static vector<sprite8> Sprites;  // Get their colors together
static histogram Objused;

static void addsprite( picture p, uint32_t* target ) {
	for( size_t i = 0; i < p.p.size(); i++ )
		if( p.p[i].solid )
			Objused.count( p.p[i].c );
	sprite8 s = { p, target };
	Sprites.push_back( s );
}

// The GBA turns a sprite around the corner where its four middle pixels meet, so
// only a picture with an even size has its middle there. Others would wobble.
static void bakepart( int index, picture s, int size, int w, int h ) {
	if( w & 1 || h & 1 )
		fail( "odd size of a part", index );
	picture d( size, size ), r = resize( s, w, h );
	blit( d, r, (size-w)/2, (size-h)/2 );
	packpart* p = &Head.parts[index];
	p->size = size;
	p->w = w;
	p->h = h;
	addsprite( d, &p->pixels );
}

static void bakeparts( void ) {
	// About the sizes KIRAJ320.CPP draws, in pixels of the GBA. They only decide
	// how detailed the pictures are, video.cpp scales them exactly:
	motkepek* m = &Plgr->mkepek1;
	bakepart( PART_WHEEL, fromkiskep( m->pkiskerek ), 32, 20, 20 );
	bakepart( PART_SUSP1, fromkiskep( m->pkiselsorud ), 32, 28, 4 );
	bakepart( PART_SUSP2, fromkiskep( m->pkishatsorud ), 32, 20, 4 );
	bakepart( PART_HEAD, fromkiskep( m->pkisfej ), 16, 12, 12 );
	bakepart( PART_THIGH, fromkiskep( m->pkiscomb ), 16, 14, 8 );
	bakepart( PART_LEG, fromkiskep( m->pkislabszar ), 16, 14, 10 );
	bakepart( PART_TORSO, fromkiskep( m->pkisvezeto ), 32, 18, 10 );
	bakepart( PART_UPARM, fromkiskep( m->pkisfelkar ), 16, 14, 6 );
	bakepart( PART_FOREARM, fromkiskep( m->pkisalkar ), 16, 12, 4 );
	// The body is four pictures there, one here. 350x261 of their pixels:
	picture body( 350, 261 );
	kiskep* k[4] = { m->pkisa, m->pkisb, m->pkisc, m->pkisd };
	kisbox* b[4] = { &KisboxA, &KisboxB, &KisboxC, &KisboxD };
	for( int i = 0; i < 4; i++ ) {
		picture s = fromkiskep( k[i] );
		picture r = resize( s, b[i]->x2-b[i]->x1, b[i]->y2-b[i]->y1 );
		blit( body, r, b[i]->x1-3, b[i]->y1-36 );
	}
	bakepart( PART_BODY, body, 64, 38, 28 );
}

static void bakeanim( packanim* a, anim* s ) {
	a->frames = s->frameszam;
	static vector<uint32_t> offsets;
	offsets.reserve( 100000 );
	for( int i = 0; i < s->frameszam; i++ ) {
		pic8* f = s->getframebyindex( i );
		// They became sprites and cannot be read, so draw them:
		pic8 *one = new pic8( s->Animsize, s->Animsize ), *two = new pic8( s->Animsize, s->Animsize );
		one->fillbox( 1 ); two->fillbox( 2 );
		blt8( one, f ); blt8( two, f );
		picture p( 32, 32 );
		for( int y = 0; y < s->Animsize; y++ )
			for( int x = 0; x < s->Animsize; x++ ) {
				int c = one->gpixel( x, s->Animsize-1-y );
				if( c == two->gpixel( x, s->Animsize-1-y ) )
					p.at( x+6, y+6 ) = rgba{ palcolor( Plgr->paltomb, c ), 1 };
			}
		delete one; delete two;
		offsets.push_back( 0 );
		addsprite( p, i == 0 ? &a->pixels : &offsets.back() );
	}
}

static void bakehelmet( void ) {
	Head.helmetframes = Psisak->frameszam;
	static vector<uint32_t> offsets;
	offsets.reserve( 1000 );
	for( int i = 0; i < Psisak->frameszam; i++ ) {
		pic8* f = Psisak->getframebyindex( i );
		pic8 *one = new pic8( 40, 41 ), *two = new pic8( 40, 41 );
		one->fillbox( 1 ); two->fillbox( 2 );
		blt8( one, f ); blt8( two, f );
		picture p( 40, 40 );
		for( int y = 0; y < 40; y++ )
			for( int x = 0; x < 40; x++ ) {
				int c = one->gpixel( x, 40-y );
				if( c == two->gpixel( x, 40-y ) )
					p.at( x, y ) = rgba{ palcolor( Menupaltomb, c ), 1 };
			}
		picture r = resize( p, 20, 20 ), d( 32, 32 );
		blit( d, r, 6, 6 );
		delete one; delete two;
		offsets.push_back( 0 );
		addsprite( d, i == 0 ? &Head.helmet : &offsets.back() );
	}
}

static void finishsprites( void ) {
	vector<color> pal = reduce( Objused.used, OBJCOLORS );
	for( size_t i = 0; i < pal.size(); i++ )
		Head.objcolors[i+1] = gbacolor( pal[i] );
	for( size_t i = 0; i < Sprites.size(); i++ ) {
		picture& p = Sprites[i].p;
		vector<unsigned char> d( p.w*p.h );
		for( size_t j = 0; j < d.size(); j++ )
			d[j] = (unsigned char)(p.p[j].solid ? nearest( pal, p.p[j].c )+1 : 0);
		bytes t = tiled( d, p.w, p.h );
		*Sprites[i].target = add( t.data(), t.size() );
	}
}

// ---------------------------------------------------------------- Menus

static void bakescreen( packscreen* s, picture p ) {
	histogram hist;
	for( size_t i = 0; i < p.p.size(); i++ )
		hist.count( p.p[i].c );
	vector<color> pal = reduce( hist.used, OBJCOLORS );
	for( size_t i = 0; i < pal.size(); i++ )
		s->colors[i+1] = gbacolor( pal[i] );
	map<bytes,int> dict;
	bytes tiles;
	vector<uint16_t> cells;
	for( int ty = 0; ty < 20; ty++ )
		for( int tx = 0; tx < 30; tx++ ) {
			bytes b( 64 );
			for( int i = 0; i < 64; i++ )
				b[i] = (unsigned char)(nearest( pal, p.at( tx*8+i%8, ty*8+i/8 ).c )+1);
			if( !dict.count( b ) ) {
				int id = (int)dict.size();
				dict[b] = id;
				tiles.insert( tiles.end(), b.begin(), b.end() );
			}
			cells.push_back( (uint16_t)dict[b] );
		}
	s->tilenum = (int)dict.size();
	s->tiles = add( tiles.data(), tiles.size() );
	s->map = add( cells.data(), cells.size()*2 );
}

static void bakemenus( void ) {
	// The title, as in TELJES.CPP:
	pic8* intro = new pic8( "intro.pcx" );
	blt8( intro, intro, 321, 420, 297, 420, 315, 441 );
	blt8( intro, intro, 321+15, 420, 297, 420, 315, 441 );
	blt8( intro, intro, 321+15+16, 432, 88, 458, 98, 468 );
	picture p = frompic8( intro, Menupaltomb, intro->gpixel( 0, 0 ) );
	picture title( 240, 160 ), small = resize( p, 214, 160 );
	for( size_t i = 0; i < title.p.size(); i++ )
		title.p[i].solid = 1;
	blit( title, small, 13, 0 );
	bakescreen( &Head.title, title );

	// The background of the menus is a repeated picture:
	pic8* tile = new pic8( "szoveg1.pcx" );
	picture t = frompic8( tile, Menupaltomb );
	picture half = resize( t, t.w/2, t.h/2 ), menu( 240, 160 );
	for( int y = 0; y < 160; y += half.h )
		for( int x = 0; x < 240; x += half.w )
			blit( menu, half, x, y );
	bakescreen( &Head.menu, menu );

	// The font, as 15 shades of its yellow:
	for( int c = 33; c < 127; c++ ) {
		pic8* g = Pmenuabc->ppsprite[c];
		if( !g )
			continue;
		int w = g->getxsize(), h = g->getysize();
		pic8 *one = new pic8( w, h ), *two = new pic8( w, h );
		one->fillbox( 1 ); two->fillbox( 2 );
		blt8( one, g ); blt8( two, g );
		int dw = (w+1)/2+1, top = (Pmenuabc->ytomb[c]+100)/2-50, dh = (Pmenuabc->ytomb[c]+h+101)/2-50-top;
		bytes d( dw*dh );
		for( int y = 0; y < dh; y++ )
			for( int x = 0; x < dw; x++ ) {
				double sum = 0;
				for( int j = 0; j < 2; j++ )
					for( int i = 0; i < 2; i++ ) {
						int sx = x*2+i, sy = (y+top)*2+j-Pmenuabc->ytomb[c];
						if( sx >= w || sy < 0 || sy >= h )
							continue;
						int v = one->gpixel( sx, sy );
						if( v != two->gpixel( sx, sy ) )
							continue;
						color k = palcolor( Menupaltomb, v );
						sum += (k.r+k.g)/2/60;
					}
				d[y*dw+x] = (unsigned char)min( 15, int(sum/4*15*1.25+0.5) );
			}
		packglyph* o = &Head.glyphs[c];
		o->w = (int8_t)dw; o->h = (int8_t)dh; o->y = (int8_t)top;
		o->pixels = add( d.data(), d.size() );
		delete one; delete two;
	}
}

// ---------------------------------------------------------------- Sounds

#define OUTRATE 10512.0

static void bakesample( int index, wav* w, int from = 0, int to = -1, int loops = 0 ) {
	if( to < 0 )
		to = (int)w->size;
	int peak = 1;
	for( int i = from; i < to; i++ )
		peak = max( peak, abs( w->tomb[i] ) );
	int size = int((to-from)*OUTRATE/11025.0);
	vector<signed char> d( size );
	for( int i = 0; i < size; i++ ) {
		double x = from+double(i)*(to-from)/size;
		int a = int(x), b = a+1 < to ? a+1 : loops ? from : a;
		double v = w->tomb[a]+(w->tomb[b]-w->tomb[a])*(x-a);
		d[i] = (signed char)floor( v*127.0/peak+0.5 );
	}
	// The engine reads a bit after the end:
	for( int i = 0; i < 4; i++ )
		d.push_back( loops ? d[i] : 0 );
	packsample* s = &Head.samples[index];
	s->size = size;
	s->volume = int(peak/127.0+0.5);
	s->data = add( d.data(), d.size() );
}

static void bakesounds( void ) {
	// As in starthanghigh of W_HHIGH.CPP:
	bakesample( SAMPLE_BUMP, new wav( "utodes.wav", 0.25 ) );
	bakesample( SAMPLE_DEAD, new wav( "torik.wav", 0.34 ) );
	bakesample( SAMPLE_WIN, new wav( "siker.wav", 0.8 ) );
	bakesample( SAMPLE_EAT, new wav( "eves.wav", 0.5 ) );
	bakesample( SAMPLE_TURN, new wav( "fordul.wav", 0.3 ) );
	bakesample( SAMPLE_VOLT, new wav( "ugras.wav", 0.34 ) );
	const int mix = 100, i1 = 7526, i2 = 34648, i3 = 38766, i4 = 14490, i5 = 18906;
	wav* friction = new wav( "dorzsol.wav", 0.44 );
	friction->loopol( mix );
	bakesample( SAMPLE_FRICTION, friction, 0, -1, 1 );
	wav *w1 = new wav( "harl.wav", 0.26, 0, i1+mix ), *w2 = new wav( "harl.wav", 0.26, i1, i2 );
	wav *w3 = new wav( "harl.wav", 0.26, i2-mix, i3 ), *w4 = new wav( "harl2.wav", 0.26, i4, i5 );
	w2->loopol( mix );
	w4->loopol( mix );
	w3->vegereilleszt( w4, mix );
	w2->hangero( 0.4 );
	bakesample( SAMPLE_START, w1 );
	bakesample( SAMPLE_IDLE, w2, 0, -1, 1 );
	bakesample( SAMPLE_REV, w3 );
	bakesample( SAMPLE_GAS, w4, 0, -1, 1 );
}

// ----------------------------------------------------------------

int main( int argc, char** argv ) {
	if( argc != 2 )
		fail( "usage: bake <output>" );
	if( access( "elma.res", 0 ) != 0 )
		fail( "no elma.res here" );
	initqopen();
	mk_init();
	Mute = 1;
	initmenukep1();
	initmenukep2();
	State = new state_s;
	State->highquality = 1;
	State->minibike = 0;
	initadatok();
	if( Arany != 24.0 )
		fail( "wrong scale" );
	Out.resize( sizeof( pack ) );

	loadlgrfile( (char*)"default" );
	aligntextures();
	for( int i = 0; i < PACKLEVELS; i++ )
		bakelevel( i );

	histogram hist;
	vector<double> used( 256, 0.0 );
	for( int i = 0; i < PACKLEVELS; i++ )
		for( int k = 0; k < 2; k++ )
			for( size_t j = 0; j < Images[i].p[k].size(); j++ )
				if( Images[i].p[k][j] >= 0 )
					used[Images[i].p[k][j]]++;
	int colors = 0;
	for( int c = 0; c < 256; c++ )
		if( used[c] > 0 ) {
			hist.count( palcolor( Plgr->paltomb, c ), used[c] );
			colors++;
		}
	vector<color> pal = reduce( hist.used, BGCOLORS );
	vector<int> tobg( 256 );
	for( int c = 0; c < 256; c++ )
		tobg[c] = nearest( pal, palcolor( Plgr->paltomb, c ) )+1;
	for( size_t i = 0; i < pal.size(); i++ )
		Head.bgcolors[i+1] = gbacolor( pal[i] );
	for( int i = 0; i < PACKLEVELS; i++ )
		baketiles( i, tobg );

	bakeparts();
	bakeanim( &Head.anims[ANIM_KILLER], Plgr->pkiller );
	bakeanim( &Head.anims[ANIM_EXIT], Plgr->pexit );
	if( Plgr->foodszam > 2 )
		fail( "more than 2 food pictures", Plgr->foodszam );
	for( int i = 0; i < 2; i++ )
		bakeanim( &Head.anims[ANIM_FOOD1+i], Plgr->foodtomb[i < Plgr->foodszam ? i : 0] );
	bakehelmet();
	finishsprites();
	bakemenus();
	bakesounds();

	Head.magic = PACKMAGIC;
	Head.size = (uint32_t)Out.size();
	memcpy( Out.data(), &Head, sizeof( Head ) );
	FILE* h = fopen( argv[1], "wb" );
	if( !h || fwrite( Out.data(), 1, Out.size(), h ) != Out.size() )
		fail( "cannot write the output" );
	fclose( h );
	printf( "%d levels, %d tiles, at most %d in a view, %d colors, %d KB\n", PACKLEVELS,
		Totaltiles, Worst, colors, (int)Out.size()/1024 );
	return 0;
}

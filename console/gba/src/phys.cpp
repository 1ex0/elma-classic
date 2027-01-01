// The physics of the GBA port is the physics of the original: its source files
// are included here unchanged, and calculate in double precision. Only the
// search for lines and objects is new. It skips what cannot touch the bike,
// with whole numbers, so the results are the same to the last bit
// (tools/verify.sh compares them).

#include "all_gba.h"
#include "phys.h"

void hiba( const char* text1, const char* text2, const char* text3 ) { phys_error( text1 ); }

double K_pi = 3.141592, K_pip2 = 3.141592/2;
static state_s Thestate = { 0 };
state_s* State = &Thestate;
static topol Thetopol;
topol* Ptop = &Thetopol;
static szakaszok Theszak;
szakaszok* Pszak = &Theszak;

// Originals:
#include "../../../src/VEKT2.CPP"
#include "../../../src/ADATOK.CPP"
#include "../../../src/UTKOZES.CPP"
#include "../../../src/BEALLIT.CPP"
#include "../../../src/LEPTET.CPP"

static const unsigned char* Pack;
static const packlevel* Level;
static const packobject* Objects;
static const packline* Lines;
static const uint16_t *Cells, *Cellitems;

unsigned char Active[52];
int Apples;
double Time;
physsound Sounds[8];
int Soundnum;

// ---------------------------------------------------------------- Search

// Any double below 32768 to 16.16, rounded towards zero:
static inline int32_t tofixed( double x ) {
	uint64_t u;
	memcpy( &u, &x, 8 );
	uint32_t hi = (uint32_t)(u >> 32);
	int shift = 1023+14-(int)((hi >> 20) & 0x7ff);
	if( shift > 30 )
		return 0;
	uint32_t m = (((hi & 0xfffff) | 0x100000) << 10) | ((uint32_t)u >> 22);
	int32_t v = (int32_t)(m >> shift);
	return (int32_t)hi < 0 ? -v : v;
}

static const uint16_t *Item, *Itemend;
static int32_t Searchx, Searchy;

void szakaszok::felsorolasreset( vekt2 r ) {
	Searchx = tofixed( r.x );
	Searchy = tofixed( r.y );
	r = r-vekt2( Level->originx, Level->originy );
	int x = 0, y = 0;
	if( r.x > 0 )
		x = r.x;
	if( r.y > 0 )
		y = r.y;
	if( x >= Level->xdim )
		x = Level->xdim-1;
	if( y >= Level->ydim )
		y = Level->ydim-1;
	const uint16_t* c = &Cells[Level->xdim*y+x];
	Item = Cellitems+c[0];
	Itemend = Cellitems+c[1];
}

vonal* szakaszok::getnext( void ) {
	while( Item < Itemend ) {
		const packline* l = &Lines[*Item++];
		if( Searchx >= l->x1 && Searchx <= l->x2 && Searchy >= l->y1 && Searchy <= l->y2 )
			return (vonal*)l;
	}
	return NULL;
}

static int32_t Objectx[52], Objecty[52];
static kerek Thekerek;
static int Kereksorszam = -1;

kerek* topol::getptrkerek( int index ) {
	// vizsgalat changes aktiv of this one, utkozikesprite takes it over:
	Kereksorszam = index;
	Thekerek.tipus = Objects[index].type;
	Thekerek.aktiv = Active[index];
	return &Thekerek;
}

static void takeover( void ) {
	if( Kereksorszam >= 0 )
		Active[Kereksorszam] = (unsigned char)Thekerek.aktiv;
	Kereksorszam = -1;
}

// See UTKOZES2.CPP:
int utkozikesprite( vekt2 r, double sugar ) {
	takeover();
	int32_t x = tofixed( r.x ), y = tofixed( r.y );
	for( int i = 0; i < Level->objectnum; i++ ) {
		// 0.9 is more than two radii:
		if( (uint32_t)(x-Objectx[i]+58982) > 2*58982 || (uint32_t)(y-Objecty[i]+58982) > 2*58982 )
			continue;
		if( !Active[i] )
			continue;
		vekt2 diff = r-vekt2( Objects[i].x, Objects[i].y );
		double maxtav = sugar + Objektumsugar;
		if( diff.x*diff.x+diff.y*diff.y < maxtav*maxtav )
			return i;
	}
	return -1;
}

// ---------------------------------------------------------------- Step

struct collected { int id, object; double volume; };
static collected Collected[16];
static int Collectednum;

void startwavegyujto( int wavazonosito, double hangero, int objszam ) {
	if( Collectednum < 16 ) {
		Collected[Collectednum].id = wavazonosito;
		Collected[Collectednum].volume = hangero;
		Collected[Collectednum].object = objszam;
		Collectednum++;
	}
}

static void sound( int id, double volume ) {
	if( Soundnum < 8 ) {
		Sounds[Soundnum].id = id;
		Sounds[Soundnum].volume = (int)(volume*256.0);
		Soundnum++;
	}
}

static double Lastvolt, Turntime, Viewturntime, Viewturnfrom;
static int Voltleft, Turnheld, Viewbackwards;

void phys_start( const unsigned char* pack, int level ) {
	Pack = pack;
	Level = &((const struct pack*)pack)->levels[level];
	Objects = (const packobject*)(pack+Level->objects);
	Lines = (const packline*)(pack+Level->lines);
	Cells = (const uint16_t*)(pack+Level->cells);
	Cellitems = (const uint16_t*)(pack+Level->cellitems);
	initadatok();
	Kereksorszam = -1;
	for( int i = 0; i < Level->objectnum; i++ ) {
		Objectx[i] = tofixed( Objects[i].x );
		Objecty[i] = tofixed( Objects[i].y );
		Active[i] = Objects[i].type != T_KEZDO;
	}
	// As in topol::setallaktiv:
	vekt2 diff = vekt2( Level->startx, Level->starty ) - Pmot1->kor2.r;
	Pmot1->kor1.r = Pmot1->kor1.r + diff;
	Pmot1->kor2.r = Pmot1->kor2.r + diff;
	Pmot1->kor4.r = Pmot1->kor4.r + diff;
	Pmot1->vezetor = Pmot1->vezetor + diff;
	resetleptet( Pmot1 );
	szamitfejr( Pmot1 );
	Time = 0.0;
	Lastvolt = -100.0;
	Turntime = Viewturntime = Viewturnfrom = -1000.0;
	Voltleft = Turnheld = Viewbackwards = 0;
	Apples = 0;
	Soundnum = Collectednum = 0;
}

// belsoresz, spritefeldolgoz and the turning in kulsoresz of LEJATSZO.CPP, for
// one player:
int phys_step( int keys ) {
	int result = RUNNING;

	int turn = (keys & KEY_TURN) != 0;
	if( turn && !Turnheld ) {
		Pmot1->hatra_f = !Pmot1->hatra_f;
		szamitfejr( Pmot1 );
		Turntime = Time;
		sound( WAV_FORDULAS, 0.99 );
	}
	Turnheld = turn;

	int ugrik1 = 0, ugrik2 = 0;
	if( (keys & (KEY_VOLTLEFT | KEY_VOLTRIGHT)) && Time > Lastvolt + Ugroturelem ) {
		if( keys & KEY_VOLTRIGHT ) {
			ugrik1 = 1;
			Voltleft = 1;
			startwavegyujto( WAV_UGRAS1, 0.99, -1 );
		}
		if( keys & KEY_VOLTLEFT ) {
			ugrik2 = 1;
			Voltleft = 0;
			startwavegyujto( WAV_UGRAS2, 0.99, -1 );
		}
		Lastvolt = Time;
	}

	leptet( Pmot1, Time, PHYS_DT, (keys & KEY_GAS) != 0, (keys & KEY_BRAKE) != 0,
		ugrik1, ugrik2 );
	int alive = vizsgalat( Pmot1 );
	takeover();
	if( !alive )
		return DEAD;

	for( int i = 0; i < Collectednum; i++ ) {
		collected* c = &Collected[i];
		if( c->object < 0 ) {
			sound( c->id, c->volume );
			continue;
		}
		const packobject* o = &Objects[c->object];
		if( o->type == T_HALALOS )
			result = DEAD;
		if( o->type == T_KAJA ) {
			Active[c->object] = 0;
			Apples++;
			sound( WAV_EVES, 0.99 );
			switch( o->food ) {
				case KT_UP: Pmot1->gravirany = 0; break;
				case KT_DOWN: Pmot1->gravirany = 1; break;
				case KT_LEFT: Pmot1->gravirany = 2; break;
				case KT_RIGHT: Pmot1->gravirany = 3; break;
			}
		}
		if( o->type == T_CEL && Apples >= Level->apples && result != DEAD )
			result = FINISHED;
	}
	Collectednum = 0;
	if( result == RUNNING )
		Time += PHYS_DT;

	int vb = Pmot1->gravirany == 0 ? !Pmot1->hatra_f : Pmot1->hatra_f;
	if( vb != Viewbackwards ) {
		// See baljobbelintez, a turn of the view takes 0.5:
		double passed = Time-Viewturntime;
		Viewturntime = passed < 0.5 ? Time+passed-0.5 : Time;
		Viewbackwards = vb;
	}
	return result;
}

int phys_hundredths( void ) {
	return (int)(Time*100.0/PHYS_TIMEUNIT);
}

static void wheelview( physwheel* w, kor* k ) {
	w->x = tofixed( k->r.x );
	w->y = tofixed( k->r.y );
	w->vx = tofixed( k->v.x );
	w->vy = tofixed( k->v.y );
	w->angle = k->alfa;
}

void phys_view( physview* v ) {
	motorst* m = Pmot1;
	physwheel w;
	wheelview( &w, &m->kor1 );
	v->x = w.x; v->y = w.y; v->vx = w.vx; v->vy = w.vy;
	v->angle = w.angle;
	wheelview( &v->left, &m->kor2 );
	wheelview( &v->right, &m->kor4 );
	v->riderx = tofixed( m->vezetor.x );
	v->ridery = tofixed( m->vezetor.y );
	v->ridervx = tofixed( m->vezetov.x );
	v->ridervy = tofixed( m->vezetov.y );
	v->backwards = m->hatra_f;
	v->gravity = m->gravirany;
	v->voltleft = Voltleft;
	v->volttime = Lastvolt;
	v->turntime = Turntime;
	v->viewturntime = Viewturntime;
	v->viewturnfrom = Viewturnfrom;
	v->viewbackwards = Viewbackwards;
	v->enginespeed = m->hatra_f ? m->kor2.omega : m->kor4.omega;
	v->friction = kiszamolsurlodast();
}

uint32_t phys_hash( void ) {
	motorst* m = Pmot1;
	double d[22];
	int n = 0;
	kor* k[3] = { &m->kor1, &m->kor2, &m->kor4 };
	for( int i = 0; i < 3; i++ ) {
		d[n++] = k[i]->alfa; d[n++] = k[i]->omega;
		d[n++] = k[i]->r.x; d[n++] = k[i]->r.y;
		d[n++] = k[i]->v.x; d[n++] = k[i]->v.y;
	}
	d[n++] = m->vezetor.x; d[n++] = m->vezetor.y;
	d[n++] = m->vezetov.x; d[n++] = m->vezetov.y;
	uint32_t w[44], h = 2166136261u;
	memcpy( w, d, sizeof( w ) );
	for( int i = 0; i < 44; i++ )
		h = (h ^ w[i])*16777619u;
	return h;
}

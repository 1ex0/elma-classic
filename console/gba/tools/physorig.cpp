// physorig [steps]: the rides of phystest.h with the unchanged game: its own
// level loader, grid, leptet and vizsgalat. Run in the folder of the game.
#include <math.h>
#include "../../../port/shim/compat.h"
#include "../../../src/ALL.H"

void initqopen( void ), initmenukep1( void ), initmenukep2( void );


#define phys_start orig_start
#define phys_step orig_step
#define phys_hash orig_hash
#define phys_view orig_view
#define Apples orig_apples
#define Soundnum orig_soundnum
#include "../src/phystest.h"

int Apples, Soundnum;
static double Lastvolt, Eddig;
static int Turnheld, Needed;

void phys_start( const unsigned char* pack, int level ) {
	char file[20];
	sprintf( file, "QWQUU%03d.LEV", level+1 );
	floadlevel_p( file );
	initadatok();
	Ptop->kereklefejjel();
	Ptop->killerekelore();
	Needed = Ptop->setallaktiv( Pmot1 );
	resetleptet( Pmot1 );
	szamitfejr( Pmot1 );
	resetwavegyujto();
	Eddig = 0.0;
	Lastvolt = -100.0;
	Turnheld = Apples = 0;
}

int phys_step( int keys ) {
	int turn = (keys & KEY_TURN) != 0, u1 = 0, u2 = 0;
	if( turn && !Turnheld ) {
		Pmot1->hatra_f = !Pmot1->hatra_f;
		szamitfejr( Pmot1 );
	}
	Turnheld = turn;
	if( (keys & (KEY_VOLTLEFT | KEY_VOLTRIGHT)) && Eddig > Lastvolt + Ugroturelem ) {
		u1 = (keys & KEY_VOLTRIGHT) != 0;
		u2 = (keys & KEY_VOLTLEFT) != 0;
		Lastvolt = Eddig;
	}
	leptet( Pmot1, Eddig, 0.0055, (keys & KEY_GAS) != 0, (keys & KEY_BRAKE) != 0, u1, u2 );
	if( !vizsgalat( Pmot1 ) ) {
		Ptop->kerekjolalljon();
		return DEAD;
	}
	int id, object, result = RUNNING;
	double volume;
	while( getwavegyujto( &id, &volume, &object ) ) {
		if( object < 0 )
			continue;
		kerek* k = Ptop->kerektomb[object];
		if( k->tipus == T_HALALOS )
			result = DEAD;
		if( k->tipus == T_KAJA ) {
			Apples++;
			switch( k->kajatipus ) {
				case KT_UP: Pmot1->gravirany = 0; break;
				case KT_DOWN: Pmot1->gravirany = 1; break;
				case KT_LEFT: Pmot1->gravirany = 2; break;
				case KT_RIGHT: Pmot1->gravirany = 3; break;
			}
		}
		if( k->tipus == T_CEL && Apples >= Needed && result != DEAD )
			result = FINISHED;
	}
	if( result == RUNNING )
		Eddig += 0.0055;
	else
		Ptop->kerekjolalljon();
	return result;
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

void phys_view( physview* v ) {
	v->x = int32_t( Pmot1->kor1.r.x*65536.0 );
	v->y = int32_t( Pmot1->kor1.r.y*65536.0 );
}

int main( int argc, char** argv ) {
	initqopen();
	mk_init();
	Mute = 1;
	initmenukep1();
	initmenukep2();
	State = new state_s;
	State->highquality = 0;
	State->minibike = 0;
	initadatok();
	for( int i = 0; i < PACKLEVELS; i++ ) {
		physresult r;
		physride( NULL, i, argc > 1 ? atoi( argv[1] ) : TESTSTEPS, &r );
		printf( "%2d %08x steps %d apples %d deaths %d at %.4f %.4f\n", i+1, r.hash, r.steps, r.apples, r.deaths, r.x, r.y );
	}
	return 0;
}

// mkride <ride.txt> <name>: rides level 1 with the keys in ride.txt and writes
// rec/<name>.rec, a state.dat with a player who has all levels, and elma.sav
// with the same for the GBA. Run in a folder with elma.res and lgr/.
//
// ride.txt has a number for every 12 steps of the physics, KEY_* of
// console/gba/src/phys.h. Turning and rotating keys are down for 4 of them.
#include <vector>
#define main physorig_main
#include "../../console/gba/tools/physorig.cpp"
#undef main

static std::vector<unsigned char> Out;
static void put( const void* p, int size ) { Out.insert( Out.end(), (const unsigned char*)p, (const unsigned char*)p+size ); }
static void put32( uint32_t v ) { put( &v, 4 ); }
static uint32_t sumof( size_t from ) { // As in save.cpp
	uint32_t h = 2166136261u;
	for( size_t i = from; i < Out.size(); i++ )
		h = (h ^ Out[i])*16777619u;
	return h;
}

int main( int argc, char** argv ) {
	if( argc != 3 )
		return fprintf( stderr, "usage: mkride <ride.txt> <name>\n" ), 1;
	FILE* h = ::fopen( argv[1], "r" );
	if( !h )
		return fprintf( stderr, "no %s\n", argv[1] ), 1;
	std::vector<int> keys;
	int k;
	while( fscanf( h, "%d", &k ) == 1 )
		for( int i = 0; i < 12; i++ )
			keys.push_back( i < 4 ? k : k & ~(KEY_TURN | KEY_VOLTLEFT | KEY_VOLTRIGHT) );
	fclose( h );

	initqopen();
	mk_init();
	Mute = 1;
	initmenukep1();
	initmenukep2();
	State = new state_s;
	State->highquality = 1;
	State->minibike = 0;
	initadatok();
	Prec1 = new recorder;
	phys_start( NULL, 0 );
	char level[20] = "QWQUU001.LEV";
	Prec1->erase( level );

	hanginfo sound;
	int state = RUNNING;
	size_t step = 0;
	for( ; state == RUNNING && step < keys.size(); step++ ) {
		// jatekosresz and belsoresz of LEJATSZO.CPP:
		int key = keys[step], u1 = 0, u2 = 0, turn = (key & KEY_TURN) != 0;
		if( turn && !Turnheld ) {
			Pmot1->hatra_f = !Pmot1->hatra_f;
			szamitfejr( Pmot1 );
			Prec1->addhang( Eddig, WAV_FORDULAS, 0.99, -1 );
		}
		Turnheld = turn;
		if( (key & (KEY_VOLTLEFT | KEY_VOLTRIGHT)) && Eddig > Lastvolt+Ugroturelem ) {
			u1 = (key & KEY_VOLTRIGHT) != 0;
			u2 = (key & KEY_VOLTLEFT) != 0;
			if( u1 ) startwavegyujto( WAV_UGRAS1, 0.99, -1 );
			if( u2 ) startwavegyujto( WAV_UGRAS2, 0.99, -1 );
			Lastvolt = Eddig;
		}
		leptet( Pmot1, Eddig, 0.0055, (key & KEY_GAS) != 0, (key & KEY_BRAKE) != 0, u1, u2 );
		if( !vizsgalat( Pmot1 ) )
			state = DEAD;
		sound.surlero = kiszamolsurlodast();
		double f = fabs( Pmot1->hatra_f ? Pmot1->kor2.omega : Pmot1->kor4.omega )*0.025;
		sound.frekvencia = 2.0-exp( -(f > 30.0 ? 30.0 : f) );
		sound.gaz = (key & KEY_GAS) != 0;
		Prec1->store( Pmot1, Eddig, &sound );
		int id, object;
		double volume;
		while( getwavegyujto( &id, &volume, &object ) ) {
			Prec1->addhang( Eddig, (char)id, volume, object );
			if( object < 0 )
				continue;
			int type = Ptop->kerektomb[object]->tipus;
			if( type == T_KAJA ) Apples++;
			if( type == T_HALALOS ) state = DEAD;
			if( type == T_CEL && Apples >= Needed && state == RUNNING ) state = FINISHED;
		}
		if( state == RUNNING )
			Eddig += 0.0055;
	}
	int time = (int)(Eddig*100.0/0.4368);
	printf( "%s after %d steps, %d.%02d s, %d apples\n", state == FINISHED ? "finished" : state == DEAD ? "dead" : "not finished",
		(int)step, time/100, time%100, Apples );
	mkdir( "rec", 0755 );
	char name[20];
	sprintf( name, "%s.rec", argv[2] );
	saverecek( name, Ptop->belyeg, 0 );

	// The player, with a best time:
	State->jatekosokszama = 1;
	memset( &State->jatekosok[0], 0, sizeof( jatekos ) );
	strcpy( State->jatekosok[0].nev, "Elma" );
	State->jatekosok[0].sikerespalyakszama = PACKLEVELS-1;
	strcpy( State->jatekosa, "Elma" );
	strcpy( State->jatekosb, "Elma" );
	palyaegyfeleidok* best = &State->palyakidejei[0].singleidok;
	best->idokszama = 1;
	best->idok[0] = time;
	strcpy( best->nevek1[0], "Elma" );
	strcpy( best->nevek2[0], "Elma" );
	State->save();

	// The same for the GBA, see savedata and replayhead in console/gba/src:
	const char player[12] = "Elma";
	put32( 0x314d4c45 );
	unsigned char head[8] = { 1, 0, 1, 1, 1 };
	put( head, 8 );
	unsigned char done[8] = { PACKLEVELS-1 };
	put( player, 12 ); put( done, 8 );
	Out.resize( 12+8*20, 0 );
	put32( time << 4 );
	Out.resize( 12+8*20+54*20, 0 );
	put32( sumof( 0 ) );
	Out.resize( 4096, 0xff );
	std::vector<unsigned char> runs;
	for( size_t i = 0; i < step; i++ )
		if( runs.size() && runs[runs.size()-2] == keys[i] && runs.back() < 255 )
			runs.back()++;
		else {
			runs.push_back( keys[i] );
			runs.push_back( 1 );
		}
	put32( 0x314d4c45 ); put32( 0 ); put32( time ); put32( runs.size()/2 ); put32( step );
	put( player, 12 );
	size_t sumpos = Out.size();
	put32( 0 );
	put( runs.data(), runs.size() );
	uint32_t sum = sumof( sumpos+4 );
	memcpy( &Out[sumpos], &sum, 4 );
	Out.resize( 32768, 0xff );
	h = ::fopen( "elma.sav", "wb" );
	fwrite( Out.data(), 1, Out.size(), h );
	fclose( h );
	return state == FINISHED ? 0 : 1;
}

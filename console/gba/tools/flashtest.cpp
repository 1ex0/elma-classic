// Tries the saves of the batteryless version (src/save.cpp, src/flash.cpp) with
// imitated flash chips: all kinds of commands and sectors, and the power going off
// at many of the writes to the chip, all of the first and the last ones.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include "../src/game.h"
#include "../src/flash.h"

alignas( 4 ) uint8_t Simrom[0x1000000], Simsram[32768];
ride Ride;

struct chip { const char* name; int intel, swapped, sector, topsector; }; // topsector: in the last 128 KB
static chip Chip;
static int Mode, Step, Busy;      // Mode: 0 array, 1 number, 2 status
static long Writes, Cut = -1;
static jmp_buf Off;

static void fail( const char* s ) { printf( "%s: FAILED, %s\n", Chip.name, s ); exit( 1 ); }

static uint16_t* cell( uint32_t at ) { return (uint16_t*)(Simrom+(at & 0xfffffe)); }

uint16_t simread( uint32_t at ) {
	if( Mode == 1 )
		return (at & 2) ? 0x227e : 0x0001;
	if( Busy ) {
		Busy--;
		return Chip.intel ? 0 : *cell( at ) ^ 0x80; // Not ready
	}
	return Mode == 2 ? 0x80 : *cell( at );
}

static void erasesector( uint32_t at, int part ) {
	uint32_t size = at >= 0xfe0000 ? Chip.topsector : Chip.sector;
	if( at < 0xfc0000 ) fail( "erases the game" );
	memset( Simrom+at/size*size, 0xff, part ? size/3 & ~1 : size );
	Busy = 20;
}

static void programcell( uint32_t at, uint16_t v ) {
	if( at < 0xfc0000 ) fail( "writes over the game" );
	if( (*cell( at ) & v) != v ) fail( "programs what is not erased" );
	*cell( at ) &= v;
	Busy = 3;
}

void simwrite( uint32_t at, uint16_t v ) {
	int off = Writes++ == Cut;
	if( Chip.intel >= 0 && Busy && v != 0xff && v != 0xf0 && v != 0x50 ) fail( "a command while it is busy" );
	if( Chip.intel == 1 ) {
		static uint16_t last;
		if( Step == 1 ) { Step = 0; Mode = 2; if( !off ) programcell( at, v ); }
		else if( last == 0x20 && v == 0xd0 ) { Mode = 2; erasesector( at, off ); }
		else if( v == 0xff ) Mode = 0;
		else if( v == 0x90 ) Mode = 1;
		else if( v == 0x40 ) Step = 1;
		last = v;
	}
	else if( Chip.intel == 0 ) {
		// What arrives at the chip:
		uint16_t c = Chip.swapped ? (v & ~3) | (v & 1) << 1 | (v >> 1 & 1) : v;
		if( Step == 3 ) { Step = 0; if( !off ) programcell( at, v ); }
		else if( c == 0xf0 ) Mode = Step = 0;
		else if( (Step == 0 || Step == 4) && at == 0xaaa && c == 0xaa ) Step++;
		else if( (Step == 1 || Step == 5) && at == 0x554 && c == 0x55 ) Step++;
		else if( Step == 2 && at == 0xaaa && c == 0xa0 ) Step = 3;
		else if( Step == 2 && at == 0xaaa && c == 0x80 ) Step = 4;
		else if( Step == 2 && at == 0xaaa && c == 0x90 ) { Mode = 1; Step = 0; }
		else if( Step == 6 && c == 0x30 ) { Step = 0; erasesector( at, off ); }
		else Step = 0;
	}
	if( off ) longjmp( Off, 1 );
}

static void poweron( void ) { Mode = Step = Busy = 0; Cut = -1; save_load(); }

static void makeride( int n ) {
	Ride.level = n % 54; Ride.time = 1000+n; Ride.runs = 1+n*37 % REPLAYRUNS; Ride.steps = n;
	strcpy( Ride.player, "Elma" );
	for( int i = 0; i < Ride.runs; i++ ) { Ride.run[i].keys = (uint8_t)(i*n*31+i); Ride.run[i].count = (uint8_t)(i >> 3); }
}

static int goodride( int slot, int n ) {
	static ride want;
	makeride( n ); want = Ride;
	memset( &Ride, 0, sizeof( Ride ) );
	return replay_load( slot ) && Ride.time == want.time && Ride.runs == want.runs &&
		!memcmp( Ride.run, want.run, want.runs*2 );
}

static void test( chip c ) {
	Chip = c;
	memset( Simrom, 0xff, sizeof( Simrom ) );
	for( int i = 0; i < 0xdc0000; i++ ) Simrom[i] = (uint8_t)(i*7+(i >> 8));
	static uint8_t game[0xdc0000];
	memcpy( game, Simrom, sizeof( game ) );
	memset( Simsram, 0, sizeof( Simsram ) );
	poweron();
	int want = c.intel < 0 ? FLASH_NONE : c.intel ? FLASH_INTEL : c.swapped ? FLASH_SWAPPED : FLASH_AMD;
	if( save_flash() != (want != FLASH_NONE) ) fail( "not found" );
	if( Save.players ) fail( "not empty at first" );
	Save.players = 1; strcpy( Save.p[0].name, "Elma" );
	for( int n = 0; n < 12; n++ ) {
		save_addtime( n, 1600+n );
		if( !save_store() ) fail( "save_store" );
		makeride( n );
		if( replay_store( n % REPLAYS ) != 1 ) fail( "replay_store" );
		poweron();
		if( Save.players != 1 || Save.best[n].t[0]>>4 != 1600+n || !goodride( n % REPLAYS, n ) ) fail( "lost" );
	}
	long before = Writes;
	save_store();
	if( Writes != before ) fail( "writes without a change" );
	if( want == FLASH_NONE ) { printf( "%s: ok\n", c.name ); return; }
	// The power goes off at write k. After it the old or the new one is there:
	static uint8_t start[0x40000];
	memcpy( start, Simrom+0xfc0000, sizeof( start ) );
	Save.best[20].t[0] = 5000 << 4;
	before = Writes;
	save_store();
	long all = Writes-before;
	int olds = 0, news = 0;
	for( long k = 0; k < all; k += k < 400 || k > all-400 ? 1 : 97 ) {
		memcpy( Simrom+0xfc0000, start, sizeof( start ) );
		poweron();
		Save.best[20].t[0] = 5000 << 4;
		Writes = 0; Cut = k;
		if( !setjmp( Off ) ) { save_store(); fail( "no cut" ); }
		poweron();
		if( Save.players != 1 || Save.best[11].t[0]>>4 != 1611 || !goodride( 5, 11 ) ) fail( "lost when the power went off" );
		if( Save.best[20].t[0] ) news++; else olds++;
		// And it can go on:
		Save.best[21].t[0] = 7 << 4;
		if( !save_store() ) fail( "no saving after a power cut" );
		poweron();
		if( Save.best[21].t[0] != 7 << 4 ) fail( "lost after a power cut" );
	}
	if( memcmp( game, Simrom, sizeof( game ) ) ) fail( "the game was changed" );
	printf( "%s: ok, %ld writes, power cuts: %d old save, %d new save\n", c.name, all, olds, news );
}

int main( void ) {
	static const chip chips[] = {
		{ "AMD AA/55, 128 KB", 0, 0, 0x20000, 0x20000 }, { "AMD A9/56, 128 KB", 0, 1, 0x20000, 0x20000 },
		{ "AMD A9/56, 64 KB", 0, 1, 0x10000, 0x10000 }, { "AMD AA/55, 64 KB, 8 KB at the end", 0, 0, 0x10000, 0x2000 },
		{ "Intel, 128 KB", 1, 0, 0x20000, 0x20000 }, { "Intel, 128 KB, 32 KB at the end", 1, 0, 0x20000, 0x8000 },
		{ "no flash, SRAM", -1, 0, 0, 0 } };
	for( const chip& c : chips ) test( c );
}

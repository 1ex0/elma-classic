// Players, best times and replays in the 32 KB of battery backed SRAM. It can
// only be used byte by byte.
//
// The batteryless version has the same 28 KB in EWRAM and writes them to the flash
// chip of the ROM, in turns to two places. So when the power goes off during
// writing, the save before is still there. Without such a chip it uses the SRAM.

#include "game.h"
#include "flash.h"

// Emulators and flash cards look for this:
extern const char Savetype[] __attribute__(( used, aligned( 4 ) )) = "SRAM_V113";

#define MAGIC 0x314d4c45
#define REPLAYPOS 4096
#define REPLAYSIZE 4096

savedata Save EWRAMBSS;

#ifdef BATTERYLESS
#define IMAGESIZE (REPLAYPOS+REPLAYS*REPLAYSIZE)
#define HEADMAGIC 0x31464d45
#ifdef FLASHSIM
extern uint8_t Simrom[], Simsram[];
#undef SRAM
#define SRAM Simsram
#define ROMAT( at ) (Simrom+(at))
#else
#define ROMAT( at ) ((const uint8_t*)0x08000000+(at))
#endif

struct flashhead { uint32_t count, sum, magic; };

static uint8_t Image[IMAGESIZE] __attribute__(( aligned( 4 ) )) EWRAMBSS;
static int Flash, Slot, Changed;
static uint32_t Count;

static uint32_t sumof( const void* p, int size );

static int valid( int slot, flashhead* h ) {
	const uint8_t* p = ROMAT( FLASHSLOT( slot ) );
	*h = *(const flashhead*)p;
	return h->magic == HEADMAGIC && h->sum == (sumof( p+sizeof( *h ), IMAGESIZE ) ^ h->count);
}

static void openflash( void ) {
	Flash = flash_find();
	Slot = 1;
	Count = 0;
	Changed = 0;
	if( !Flash )
		return;
	flashhead h[2];
	int ok0 = valid( 0, &h[0] ), ok1 = valid( 1, &h[1] );
	if( ok0 || ok1 ) {
		Slot = ok0 && ok1 ? (int32_t)(h[1].count-h[0].count) > 0 : ok1;
		Count = h[Slot].count;
	}
	const uint8_t* p = ROMAT( FLASHSLOT( Slot ) )+sizeof( flashhead );
	for( int i = 0; i < IMAGESIZE; i++ )
		Image[i] = ok0 || ok1 ? p[i] : 0xff; // 0xff needs no writing
}

static int commit( void ) {
	if( !Flash || !Changed )
		return 1;
	flashhead h = { Count+1, sumof( Image, IMAGESIZE ) ^ (Count+1), HEADMAGIC };
	if( !flash_write( FLASHSLOT( Slot ^ 1 ), &h, sizeof( h ), Image, IMAGESIZE ) )
		return 0;
	Slot ^= 1;
	Count++;
	Changed = 0;
	return 1;
}

int save_slow( void ) {
	if( !Flash )
		return 0;
	if( Changed )
		return 1;
	const uint8_t* s = (const uint8_t*)&Save;
	for( unsigned i = 0; i < sizeof( Save ); i++ )
		if( s[i] != Image[i] )
			return 1;
	return 0;
}

int save_flash( void ) { return Flash != FLASH_NONE; }

const char* save_place( void ) {
	static const char* const t[] = { "SRAM", "ROM flash, Intel", "ROM flash, AMD A9/56", "ROM flash, AMD AA/55" };
	return t[Flash];
}
#else
static int commit( void ) { return 1; }
#endif

static void sramread( int pos, void* to, int size ) {
	uint8_t* d = (uint8_t*)to;
#ifdef BATTERYLESS
	if( Flash ) {
		for( int i = 0; i < size; i++ )
			d[i] = Image[pos+i];
		return;
	}
#endif
	for( int i = 0; i < size; i++ )
		d[i] = SRAM[pos+i];
}

static void sramwrite( int pos, const void* from, int size ) {
	const uint8_t* s = (const uint8_t*)from;
#ifdef BATTERYLESS
	if( Flash ) {
		for( int i = 0; i < size; i++ )
			if( Image[pos+i] != s[i] ) {
				Image[pos+i] = s[i];
				Changed = 1;
			}
		return;
	}
#endif
	for( int i = 0; i < size; i++ )
		SRAM[pos+i] = s[i];
}

static uint32_t sumof( const void* p, int size ) {
	const uint8_t* s = (const uint8_t*)p;
	uint32_t h = 2166136261u;
	for( int i = 0; i < size; i++ )
		h = (h ^ s[i])*16777619u;
	return h;
}

void save_load( void ) {
	uint32_t sum;
#ifdef BATTERYLESS
	openflash();
#endif
	sramread( 0, &Save, sizeof( Save ) );
	sramread( sizeof( Save ), &sum, 4 );
	if( Save.magic == MAGIC && sum == sumof( &Save, sizeof( Save ) ) && Save.players <= MAXPLAYERS )
		return;
	uint8_t* d = (uint8_t*)&Save;
	for( unsigned i = 0; i < sizeof( Save ); i++ )
		d[i] = 0;
	Save.magic = MAGIC;
	Save.sound = Save.minimap = Save.timer = 1;
}

int save_store( void ) {
	uint32_t sum = sumof( &Save, sizeof( Save ) );
	sramwrite( 0, &Save, sizeof( Save ) );
	sramwrite( sizeof( Save ), &sum, 4 );
	return commit();
}

int save_addtime( int level, int hundredths ) {
	uint32_t* t = Save.best[level].t;
	uint32_t value = ((uint32_t)hundredths << 4) | Save.current;
	for( int i = 0; i < MAXTIMES; i++ )
		if( !t[i] || (int)(t[i] >> 4) > hundredths ) {
			for( int j = MAXTIMES-1; j > i; j-- )
				t[j] = t[j-1];
			t[i] = value;
			return i;
		}
	return -1;
}

struct replayhead { uint32_t magic; int32_t level, time, runs, steps; char player[12]; uint32_t sum; };

static int readhead( int slot, replayhead* h ) {
	sramread( REPLAYPOS+slot*REPLAYSIZE, h, sizeof( *h ) );
	return h->magic == MAGIC && h->level >= 0 && h->level < PACKLEVELS &&
		h->runs > 0 && h->runs <= REPLAYRUNS;
}

int replay_info( int slot, int* level, int* time, char* player ) {
	replayhead h;
	if( !readhead( slot, &h ) )
		return 0;
	*level = h.level;
	*time = h.time;
	for( int i = 0; i < 12; i++ )
		player[i] = h.player[i];
	player[11] = 0;
	return 1;
}

int replay_store( int slot ) {
	if( Ride.runs > REPLAYRUNS )
		return 0;
	replayhead h = { MAGIC, Ride.level, Ride.time, Ride.runs, Ride.steps };
	for( int i = 0; i < 12; i++ )
		h.player[i] = Ride.player[i];
	h.sum = sumof( Ride.run, Ride.runs*2 );
	int pos = REPLAYPOS+slot*REPLAYSIZE;
	sramwrite( pos, &h, sizeof( h ) );
	sramwrite( pos+sizeof( h ), Ride.run, Ride.runs*2 );
	return commit() ? 1 : -1;
}

int replay_load( int slot ) {
	replayhead h;
	if( !readhead( slot, &h ) )
		return 0;
	sramread( REPLAYPOS+slot*REPLAYSIZE+sizeof( h ), Ride.run, h.runs*2 );
	if( sumof( Ride.run, h.runs*2 ) != h.sum )
		return 0;
	Ride.level = h.level;
	Ride.time = h.time;
	Ride.runs = h.runs;
	Ride.steps = h.steps;
	for( int i = 0; i < 12; i++ )
		Ride.player[i] = h.player[i];
	return 1;
}

// The save in the flash chip of the ROM, for cartridges whose SRAM has no
// battery (make BATTERYLESS=1). See "The batteryless version" in README.md.
//
// While the chip works on a command, the ROM can not be read. So everything in
// this file is in EWRAM (see Makefile, which also checks that nothing outside of
// it is called), and interrupts and the sound are off meanwhile.
//
// The commands are writes to the ROM. There are two families, AMD and Intel, and
// many cartridges have the lines D0 and D1 of the AMD ones swapped: 0xaa and 0x55
// must be written as 0xa9 and 0x56. Bits 0 and 1 are the same in all other commands.

#include "flash.h"

#ifdef FLASHSIM                // tools/flashtest.cpp has chips to try it with
uint16_t simread( uint32_t at );
void simwrite( uint32_t at, uint16_t v );
#define READ( at ) simread( at )
#define WRITE( at, v ) simwrite( at, v )
#define BEGIN
#define END
#else
#include "gba.h"
#define READ( at ) (*(vu16*)(0x08000000+(at)))
#define WRITE( at, v ) (*(vu16*)(0x08000000+(at)) = (uint16_t)(v))
#define BEGIN uint16_t ime = IME, waits = WAITCNT; IME = 0; DMACNT( 1 ) = 0; WAITCNT = 3;
#define END WAITCNT = waits; IME = ime;
#endif

// Rounds of a waiting loop, about 400 000 in a second:
#define ERASELIMIT 6000000
#define PROGRAMLIMIT 100000

static int Kind EWRAMVAR;

static void pause( int n ) {
	for( volatile int i = 0; i < n; i++ )
		;
}

static void unlock( int swapped ) {
	WRITE( 0xaaa, swapped ? 0xa9 : 0xaa );
	WRITE( 0x554, swapped ? 0x56 : 0x55 );
}

// A chip that understands the command shows its number in place of the ROM:
static int answers( int kind ) {
	uint16_t a = READ( 0 ), b = READ( 2 );
	int reset = kind == FLASH_INTEL ? 0xff : 0xf0;
	WRITE( 0, reset );
	if( kind == FLASH_INTEL )
		WRITE( 0, 0x90 );
	else {
		unlock( kind == FLASH_SWAPPED );
		WRITE( 0xaaa, 0x90 );
	}
	pause( 100 );
	int changed = READ( 0 ) != a || READ( 2 ) != b;
	WRITE( 0, reset );
	pause( 100 );
	return changed && READ( 0 ) == a && READ( 2 ) == b;
}

int flash_find( void ) {
	BEGIN
	Kind = answers( FLASH_INTEL ) ? FLASH_INTEL : answers( FLASH_SWAPPED ) ? FLASH_SWAPPED :
		answers( FLASH_AMD ) ? FLASH_AMD : FLASH_NONE;
	END
	return Kind;
}

static int intelwait( uint32_t at, int limit ) {
	while( !(READ( at ) & 0x80) )
		if( !--limit )
			break;
	WRITE( at, 0x50 ); // Forget the errors
	WRITE( at, 0xff );
	return limit != 0;
}

static int erase( uint32_t at ) {
	if( Kind == FLASH_INTEL ) {
		WRITE( at, 0xff );
		WRITE( at, 0x60 ); // Unlock the block
		WRITE( at, 0xd0 );
		WRITE( at, 0x20 );
		WRITE( at, 0xd0 );
		return intelwait( at, ERASELIMIT );
	}
	unlock( Kind == FLASH_SWAPPED );
	WRITE( 0xaaa, 0x80 );
	unlock( Kind == FLASH_SWAPPED );
	WRITE( at, 0x30 );
	int limit = ERASELIMIT;
	while( READ( at ) != 0xffff && --limit )
		;
	WRITE( at, 0xf0 );
	return limit != 0;
}

static int program( uint32_t at, uint16_t v ) {
	if( v == 0xffff )
		return 1; // As it is after erasing
	if( Kind == FLASH_INTEL ) {
		WRITE( at, 0x40 );
		WRITE( at, v );
		return intelwait( at, PROGRAMLIMIT );
	}
	unlock( Kind == FLASH_SWAPPED );
	WRITE( 0xaaa, 0xa0 );
	WRITE( at, v );
	int limit = PROGRAMLIMIT;
	while( READ( at ) != v && --limit )
		;
	WRITE( at, 0xf0 );
	return limit != 0;
}

static int writeall( uint32_t at, const uint16_t* head, int headsize, const uint16_t* data, int size ) {
	if( !erase( at ) )
		return 0;
	// Chips with small sectors need more than one:
	for( int i = 0; i < headsize+size; i += 2 )
		if( READ( at+i ) != 0xffff && !erase( at+i ) )
			return 0;
	for( int i = 0; i < size; i += 2 )
		if( !program( at+headsize+i, data[i >> 1] ) )
			return 0;
	// The head makes it valid, so it is the last:
	for( int i = 0; i < headsize; i += 2 )
		if( !program( at+i, head[i >> 1] ) )
			return 0;
	for( int i = 0; i < size; i += 2 )
		if( READ( at+headsize+i ) != data[i >> 1] )
			return 0;
	return 1;
}

int flash_write( uint32_t at, const void* head, int headsize, const void* data, int size ) {
	BEGIN
	int ok = writeall( at, (const uint16_t*)head, headsize, (const uint16_t*)data, size );
	END
	return ok;
}

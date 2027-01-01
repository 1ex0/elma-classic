// The registers of the GBA that are used here.
#ifndef GBA_H
#define GBA_H

#include <stdint.h>

typedef volatile uint16_t vu16;
typedef volatile uint32_t vu32;

#define REG16( a ) (*(vu16*)(0x04000000+(a)))
#define REG32( a ) (*(vu32*)(0x04000000+(a)))

#define DISPCNT REG16( 0 )
#define DISPSTAT REG16( 4 )
#define VCOUNT REG16( 6 )
#define BGCNT( n ) REG16( 8+(n)*2 )
#define BGHOFS( n ) REG16( 0x10+(n)*4 )
#define BGVOFS( n ) REG16( 0x12+(n)*4 )
#define WININ REG16( 0x48 )
#define BLDCNT REG16( 0x50 )
#define BLDALPHA REG16( 0x52 )
#define BLDY REG16( 0x54 )
#define SOUNDCNT_L REG16( 0x80 )
#define SOUNDCNT_H REG16( 0x82 )
#define SOUNDCNT_X REG16( 0x84 )
#define FIFO_A 0x040000a0
#define DMASAD( n ) REG32( 0xb0+(n)*12 )
#define DMADAD( n ) REG32( 0xb4+(n)*12 )
#define DMACNT( n ) REG32( 0xb8+(n)*12 )
#define TMDATA( n ) REG16( 0x100+(n)*4 )
#define TMCNT( n ) REG16( 0x102+(n)*4 )
#define KEYINPUT REG16( 0x130 )
#define IE REG16( 0x200 )
#define IF REG16( 0x202 )
#define WAITCNT REG16( 0x204 )
#define IME REG16( 0x208 )
#define INTHANDLER (*(void (* volatile*)( void ))0x03007ffc)
#define BIOSIF (*(vu16*)0x03007ff8)

#define BGPAL ((vu16*)0x05000000)
#define OBJPAL ((vu16*)0x05000200)
#define VRAM 0x06000000
#define OBJVRAM 0x06010000
#define OAM ((vu16*)0x07000000)
#define SRAM ((volatile uint8_t*)0x0e000000)

#define IWRAMCODE __attribute__(( section( ".iwram.text" ), long_call, target( "arm" ) ))
#ifdef __arm__
#define EWRAMBSS __attribute__(( section( ".sbss" ) ))
#else
#define EWRAMBSS
#endif

static inline void dmacopy( const void* from, uint32_t to, uint32_t bytes ) {
	DMASAD( 3 ) = (uint32_t)(uintptr_t)from;
	DMADAD( 3 ) = to;
	DMACNT( 3 ) = (bytes >> 2) | 0x84000000;
}

// The data of tools/bake.cpp, see pack.s:
extern "C" const unsigned char Packdata[];

#endif

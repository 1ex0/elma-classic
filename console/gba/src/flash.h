#ifndef FLASH_H
#define FLASH_H

#include <stdint.h>

// Two places for the save, the last two 128 KB of 16 MB. The ROM has to end before:
#define FLASHSLOT( n ) (0xfc0000+(n)*0x20000)

enum { FLASH_NONE, FLASH_INTEL, FLASH_SWAPPED, FLASH_AMD };

#ifdef FLASHSIM
#define FARCALL
#define EWRAMVAR
#else
#define FARCALL __attribute__(( long_call ))
#define EWRAMVAR __attribute__(( section( ".sbss" ) ))
#endif

int flash_find( void ) FARCALL;
// Sizes are even. The head is written after the data. 0: failed
int flash_write( uint32_t at, const void* head, int headsize, const void* data, int size ) FARCALL;

#endif

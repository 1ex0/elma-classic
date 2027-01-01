// The rides of phystest.h on the GBA, for tools/verify.sh: the results and the
// time of a step go to the beginning of the external memory.
#include "gba.h"
#include "phystest.h"

void phys_error( const char* text ) { for( ;; ); }

struct output { uint32_t done; uint32_t cycles[PACKLEVELS], worst[PACKLEVELS]; physresult r[PACKLEVELS]; };
#define OUT ((volatile output*)0x02030000)

int main( void ) {
	WAITCNT = 0x4317; // 3,1 wait states and prefetch
	DISPCNT = 0x0403;
	OUT->done = 0;
	for( int i = 0; i < PACKLEVELS; i++ ) {
		TMCNT( 2 ) = 0; TMCNT( 3 ) = 0;
		TMDATA( 2 ) = 0; TMDATA( 3 ) = 0;
		TMCNT( 3 ) = 0x84; TMCNT( 2 ) = 0x80;
		physresult r;
		physride( Packdata, i, TESTSTEPS, &r );
		TMCNT( 2 ) = 0;
		OUT->cycles[i] = (TMDATA( 2 ) | ((uint32_t)TMDATA( 3 ) << 16))/TESTSTEPS;
		volatile uint32_t* d = (volatile uint32_t*)&OUT->r[i];
		for( unsigned j = 0; j < sizeof( r )/4; j++ )
			d[j] = ((uint32_t*)&r)[j];
		OUT->done = i+1;
	}
	for( ;; );
}

extern "C" void vblank( void ) {} // Not used here

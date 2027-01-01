// physhost <pack> [steps]: the rides of phystest.h on this computer
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include "../src/phystest.h"

void phys_error( const char* text ) { fprintf( stderr, "%s\n", text ); exit( 1 ); }

int main( int argc, char** argv ) {
	FILE* h = fopen( argv[1], "rb" );
	fseek( h, 0, SEEK_END );
	std::vector<uint64_t> d( ftell( h )/8+1 );
	fseek( h, 0, SEEK_SET );
	fread( d.data(), 1, d.size()*8, h );
	for( int i = 0; i < PACKLEVELS; i++ ) {
		physresult r;
		physride( (unsigned char*)d.data(), i, argc > 2 ? atoi( argv[2] ) : TESTSTEPS, &r );
		printf( "%2d %08x steps %d apples %d deaths %d at %.4f %.4f\n", i+1, r.hash, r.steps, r.apples, r.deaths, r.x, r.y );
	}
	return 0;
}

// Takes the place of sin and cos of the C library in physorig_sametrig, to see
// whether they are the only difference to the GBA version.
double phys_sin( double x );
double phys_cos( double x );

struct sincospair { double s, c; };
extern "C" {
	double sin( double x ) { return phys_sin( x ); }
	double cos( double x ) { return phys_cos( x ); }
	// clang on a Mac makes one call of a sin and a cos:
	sincospair __sincos_stret( double x ) {
		sincospair r = { phys_sin( x ), phys_cos( x ) };
		return r;
	}
}

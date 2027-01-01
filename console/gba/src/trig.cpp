// The algorithms and constants of fdlibm (Copyright (C) 1993 by Sun
// Microsystems, Inc. Permission to use, copy, modify, and distribute this
// software is freely granted, provided that this notice is preserved.)

#include <stdint.h>
#include <string.h>
#include "trig.h"

static inline uint64_t bits( double x ) { uint64_t u; memcpy( &u, &x, 8 ); return u; }
static inline double fromwords( uint32_t hi, uint32_t lo ) {
	uint64_t u = ((uint64_t)hi << 32) | lo;
	double x;
	memcpy( &x, &u, 8 );
	return x;
}

double phys_fabs( double x ) {
	uint64_t u = bits( x );
	return fromwords( (uint32_t)(u >> 32) & 0x7fffffff, (uint32_t)u );
}

// Exact: correctly rounded to nearest, like the hardware of a PC.
double phys_sqrt( double x ) {
	uint64_t u = bits( x );
	int32_t hi = (int32_t)(u >> 32);
	uint32_t lo = (uint32_t)u;
	if( (hi & 0x7fffffff) < 0x00100000 )
		return 0.0; // 0 or denormal, neither matters here
	int e = (hi >> 20)-1023;
	uint32_t ix0 = (hi & 0xfffff) | 0x100000, ix1 = lo;
	if( e & 1 ) {
		ix0 += ix0 + (ix1 >> 31);
		ix1 += ix1;
	}
	e >>= 1;
	ix0 += ix0 + (ix1 >> 31);
	ix1 += ix1;
	uint32_t q = 0, q1 = 0, s0 = 0, s1 = 0;
	for( uint32_t r = 0x00200000; r; r >>= 1 ) {
		uint32_t t = s0+r;
		if( t <= ix0 ) {
			s0 = t+r;
			ix0 -= t;
			q += r;
		}
		ix0 += ix0 + (ix1 >> 31);
		ix1 += ix1;
	}
	for( uint32_t r = 0x80000000; r; r >>= 1 ) {
		uint32_t t1 = s1+r, t = s0;
		if( t < ix0 || (t == ix0 && t1 <= ix1) ) {
			s1 = t1+r;
			if( (t1 & 0x80000000) && !(s1 & 0x80000000) )
				s0++;
			ix0 -= t;
			if( ix1 < t1 )
				ix0--;
			ix1 -= t1;
			q1 += r;
		}
		ix0 += ix0 + (ix1 >> 31);
		ix1 += ix1;
	}
	if( ix0 | ix1 ) {
		if( q1 == 0xffffffff ) {
			q1 = 0;
			q++;
		}
		else
			q1 += q1 & 1;
	}
	return fromwords( (q >> 1)+0x3fe00000+((uint32_t)e << 20), (q1 >> 1) | (q << 31) );
}

static double k_sin( double x, double y ) {
	double z = x*x, v = z*x;
	double r = 8.33333333332248946124e-03+z*(-1.98412698298579493134e-04+
		z*(2.75573137070700676789e-06+z*(-2.50507602534068634195e-08+
		z*1.58969099521155010221e-10)));
	return x-((z*(0.5*y-v*r)-y)-v*-1.66666666666666324348e-01);
}

static double k_cos( double x, double y ) {
	uint32_t ix = (uint32_t)(bits( x ) >> 32) & 0x7fffffff;
	double z = x*x;
	double r = z*(4.16666666666666019037e-02+z*(-1.38888888888741095749e-03+
		z*(2.48015872894767294178e-05+z*(-2.75573143513906633035e-07+
		z*(2.08757232129817482790e-09+z*-1.13596475577881948265e-11)))));
	if( ix < 0x3FD33333 )
		return 1.0-(0.5*z-(z*r-x*y));
	double qx = ix > 0x3fe90000 ? 0.28125 : fromwords( ix-0x00200000, 0 );
	double hz = 0.5*z-qx;
	return (1.0-qx)-(hz-(z*r-x*y));
}

// x = n*pi/2 + y[0]+y[1]. Good for any angle the bike can reach.
static int reduce( double x, double* y ) {
	double fx = phys_fabs( x );
	int n = (int)(fx*6.36619772367581382433e-01+0.5);
	double fn = n;
	double r = fx-fn*1.57079632673412561417e+00;
	double w = fn*6.07710050650619224932e-11;
	int j = (int)((uint32_t)(bits( fx ) >> 32) >> 20);
	y[0] = r-w;
	if( j-(int)((uint32_t)(bits( y[0] ) >> 52) & 0x7ff) > 16 ) {
		double t = r;
		w = fn*6.07710050630396597660e-11;
		r = t-w;
		w = fn*2.02226624879595063154e-21-((t-r)-w);
		y[0] = r-w;
	}
	y[1] = (r-y[0])-w;
	if( x < 0 ) {
		y[0] = -y[0];
		y[1] = -y[1];
		return -n;
	}
	return n;
}

// The physics asks for the sine and cosine of the same angle again and again,
// so the last two angles are remembered with their results:
struct remembered {
	uint64_t x;
	double s, c;
};
static remembered Last[2] = { { 0, 0.0, 1.0 }, { 0, 0.0, 1.0 } };
static int Lastnext = 0;

static remembered* sincos_of( double x ) {
	uint64_t u = bits( x );
	if( Last[0].x == u )
		return &Last[0];
	if( Last[1].x == u )
		return &Last[1];
	remembered* p = &Last[Lastnext];
	Lastnext ^= 1;
	p->x = u;
	double y[2] = { x, 0.0 };
	int n = 0;
	if( ((uint32_t)(u >> 32) & 0x7fffffff) > 0x3fe921fb )
		n = reduce( x, y );
	double s = k_sin( y[0], y[1] ), c = k_cos( y[0], y[1] );
	switch( n & 3 ) {
		case 0: p->s = s; p->c = c; break;
		case 1: p->s = c; p->c = -s; break;
		case 2: p->s = -s; p->c = -c; break;
		case 3: p->s = -c; p->c = s; break;
	}
	return p;
}

double phys_sin( double x ) { return sincos_of( x )->s; }
double phys_cos( double x ) { return sincos_of( x )->c; }

#ifdef __arm__
// See softfp.s: the sum of two numbers of different signs, when one of them is
// at least 2^30 times bigger.
extern "C" double exactsub( double a, double b ) {
	uint64_t x = bits( a ), y = bits( b );
	if( (x << 1) < (y << 1) ) {
		uint64_t t = x;
		x = y;
		y = t;
	}
	int ex = (int)(x >> 52) & 0x7ff, ey = (int)(y >> 52) & 0x7ff;
	if( ey == 0 || ex-ey > 60 ) // Nothing to take away
		return fromwords( (uint32_t)(x >> 32), (uint32_t)x );
	const uint64_t one = 1ull << 52;
	// 10 more bits below:
	uint64_t mx = ((x & (one-1)) | one) << 10, my = ((y & (one-1)) | one) << 10;
	int shift = ex-ey;
	uint64_t part = my >> shift;
	if( part << shift != my )
		part |= 1;
	mx -= part;
	if( mx < (one << 10) ) {
		mx <<= 1;
		ex--;
	}
	uint32_t low = (uint32_t)mx & 1023;
	mx >>= 10;
	if( low > 512 || (low == 512 && (mx & 1)) )
		mx++; // May carry into the exponent, which is right
	uint64_t r = (x & 0x8000000000000000ull) | ((((uint64_t)ex) << 52)+(mx-one));
	return fromwords( (uint32_t)(r >> 32), (uint32_t)r );
}
#endif

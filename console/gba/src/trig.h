// sin, cos and sqrt for the physics. The same code runs on the GBA and on the
// host, so both give the same bits.
#ifndef TRIG_H
#define TRIG_H
double phys_sin( double x );
double phys_cos( double x );
double phys_sqrt( double x );
double phys_fabs( double x );
#define sin phys_sin
#define cos phys_cos
#define sqrt phys_sqrt
#define fabs phys_fabs
#endif

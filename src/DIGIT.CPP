#include	"all.h"

static int Vonalvizhossz, Vonalfugghossz;

static int Digdx, Kozdx, Koztesdx;

static int Digitxsize, Digitysize;

static int Ketpx, Ketpy1, Ketpy2;

static pic8* Ppic8 = NULL;
static unsigned char* Lookup = NULL;

const double Idod2lszorzo = 100.0/(182.0*0.0024);

// Vonalak vastagsaga. Lookup negal, ezert egy pixelt sem szabad ketszer erinteni:
static const int Vastag = (SCREENZOOM >= 1.5) ? 2 : 1;

static void fugg( int x, int y, int irany ) {
	for( int i = 0; i < Vastag; i++ )
		Ppic8->fuggszegmens_look( x+i*irany, y, Vonalfugghossz, Lookup );
}

static void viz( int x, int y, int irany ) {
	for( int i = 0; i < Vastag; i++ )
		Ppic8->vizszegmens_look( x, y+i*irany, Vonalvizhossz, Lookup );
}

static void kikettospont( int x, int y ) {
	for( int i = 0; i < Vastag+1; i++ ) {
		Ppic8->vizszegmens_look( x+Ketpx, y+Ketpy1+i, Vastag+1, Lookup );
		Ppic8->vizszegmens_look( x+Ketpx, y+Ketpy2+i, Vastag+1, Lookup );
	}
}

static void kiszegmens( int szam, int x, int y ) {
	switch( szam ) {
		case 0:	fugg( x, y+1, -1 ); break;
		case 1:	fugg( x+Vonalvizhossz+1, y+1, 1 ); break;
		case 2:	fugg( x, y+Vonalfugghossz+2, -1 ); break;
		case 3:	fugg( x+Vonalvizhossz+1, y+Vonalfugghossz+2, 1 ); break;
		case 4:	viz( x+1, y, -1 ); break;
		case 5:	viz( x+1, y+Vonalfugghossz+1, 1 ); break;
		case 6:	viz( x+1, y+2*Vonalfugghossz+2, 1 ); break;
		default:
			hiba( "kiszegmens-ben szegmens out of range!" );
	}
}

static void kiegydigit( int c, int x, int y ) {
	switch( c ) {
		case '0':
			kiszegmens( 4, x, y );
			kiszegmens( 0, x, y );
			kiszegmens( 1, x, y );
			kiszegmens( 2, x, y );
			kiszegmens( 3, x, y );
			kiszegmens( 6, x, y );
			break;
		case '1':
			kiszegmens( 1, x, y );
			kiszegmens( 3, x, y );
			break;
		case '2':
			kiszegmens( 4, x, y );
			kiszegmens( 0, x, y );
			kiszegmens( 5, x, y );
			kiszegmens( 3, x, y );
			kiszegmens( 6, x, y );
			break;
		case '3':
			kiszegmens( 4, x, y );
			kiszegmens( 1, x, y );
			kiszegmens( 5, x, y );
			kiszegmens( 3, x, y );
			kiszegmens( 6, x, y );
			break;
		case '4':
			kiszegmens( 1, x, y );
			kiszegmens( 5, x, y );
			kiszegmens( 2, x, y );
			kiszegmens( 3, x, y );
			break;
		case '5':
			kiszegmens( 4, x, y );
			kiszegmens( 1, x, y );
			kiszegmens( 5, x, y );
			kiszegmens( 2, x, y );
			kiszegmens( 6, x, y );
			break;
		case '6':
			kiszegmens( 4, x, y );
			kiszegmens( 0, x, y );
			kiszegmens( 1, x, y );
			kiszegmens( 5, x, y );
			kiszegmens( 2, x, y );
			kiszegmens( 6, x, y );
			break;
		case '7':
			kiszegmens( 1, x, y );
			kiszegmens( 3, x, y );
			kiszegmens( 6, x, y );
			break;
		case '8':
			kiszegmens( 4, x, y );
			kiszegmens( 0, x, y );
			kiszegmens( 1, x, y );
			kiszegmens( 5, x, y );
			kiszegmens( 2, x, y );
			kiszegmens( 3, x, y );
			kiszegmens( 6, x, y );
			break;
		case '9':
			kiszegmens( 4, x, y );
			kiszegmens( 1, x, y );
			kiszegmens( 5, x, y );
			kiszegmens( 2, x, y );
			kiszegmens( 3, x, y );
			kiszegmens( 6, x, y );
			break;
		default:
			hiba( "kiegydigit-ben c out of range!" );
	}
}

static void kiegyszam( char* time, int x, int y ) {
	kiegydigit( time[0], x, y );
	x += Digdx;
	kiegydigit( time[1], x, y );
	kikettospont( x, y );
	x += Kozdx;
	kiegydigit( time[3], x, y );
	x += Digdx;
	kiegydigit( time[4], x, y );
	kikettospont( x, y );
	x += Kozdx;
	kiegydigit( time[6], x, y );
	x += Digdx;
	kiegydigit( time[7], x, y );
}

void kidigit( char* time1, double fogoido, double time2d, pic8* ppic8,
					int kepxsize, int kepysize ) {

	Ppic8 = ppic8;
	Lookup = Plgr->idonegtomb;

	double kepmeretx = SCREENZOOM*kepxsize/SCREENX;
	double kepmerety = kepysize/480.0;

	//unsigned char szin1 = Plgr->idoszin1;
	//unsigned char szin2 = Plgr->idoszin2;

	int xtav = 28*kepmeretx;
	int x = xtav;
	int y = 420*kepmerety;

	Vonalvizhossz = 10*kepmerety,
	Vonalfugghossz = 16*kepmerety;

	Digdx = 16*kepmerety,
	Kozdx = 24*kepmerety,
	Koztesdx = 364*kepmeretx;

	Digitxsize = Digdx*7+Kozdx*4+Koztesdx,
	Digitysize = 2*Vonalfugghossz+5;

	Ketpx  = 17*kepmerety;
	Ketpy1 = 9*kepmerety;
	Ketpy2 = 23*kepmerety;

	long l2 = time2d*Idod2lszorzo;
	char time2[20];
	ido2string( l2, time2 );

	// Elso:
	int xelso = x;
	if( time1[0] != 0 )
		kiegyszam( time1, xelso, y );

	x += Digdx*3+Kozdx*2;

	x += Koztesdx;
	x = kepxsize - (xtav + Digdx*3+Kozdx*3);

	// Masodik:
	kiegyszam( time2, x, y );

	// Kirakjuk meg kozepre fogoido-t is:
	if( fogoido >= 0 ) {
		long lf = fogoido*Idod2lszorzo;
		char fogo[20];
		ido2string( lf, fogo );
		kiegyszam( fogo, (xelso+x)>>1, y );
	}
}



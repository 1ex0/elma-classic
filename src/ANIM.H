
#define MAXANIMFRAME (1000)

class anim {
public:
	int frameszam;
	int Animsize; // Frame-ek merete
	pic8* ppictomb[MAXANIMFRAME];

	// Meg is forditja kepet:
	anim( pic8* nagykep, char* uzenet_filenev, int animsize = 40 );
	~anim( void );
	pic8* getframe( double ido );
	pic8* getframebyindex( int index );

	// Menu sisakjanal egy kis piros vonalat odahuz fole:
	void korrigal( void );
};
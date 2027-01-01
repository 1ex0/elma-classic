
// Kepernyo meretek.
// The game itself is drawn at SCREENX x SCREENY, menus at MENUX x 480 and the
// editor at 640 x 480. The platform layer scales the last two to the screen.
// Other sizes come from the build (ELMA_SCREEN in port/game.cmake). The height
// of the view stays 10 meters as on PC, wide screens see more to the sides.

#ifndef SCREENX
	#define SCREENX    (640)
	#define SCREENY    (480)
#endif

#define SCREENZOOM (SCREENY/480.0)

// Width of a 480 rows high menu in the shape of the screen, rounded up to even:
#define MENUX      ((SCREENX*480+SCREENY*2-1)/(SCREENY*2)*2)

// Menu positions are given for a width of 640:
#define MENUDX ((MENUX-640)/2)

// A buffer that holds any of the three:
#define FRONTX ((SCREENX > MENUX) ? SCREENX : MENUX)
#define FRONTY ((SCREENY > 480) ? SCREENY : 480)

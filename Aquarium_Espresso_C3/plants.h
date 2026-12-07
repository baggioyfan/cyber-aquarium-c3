#ifndef PIXAQ_PLANTS_H
#define PIXAQ_PLANTS_H
// ---------------------------------------------------------------------------
// plants.h — the bed of blades along the floor, drawn procedurally.
//
// The upstream C3 build had no plants at all: on the S3 the aquascape was a
// baked tank photo, and this port dropped those photos (they turned the whole
// panel into a lit slab inside the prism). That left fish floating in a void
// with nothing to give the tank a floor.
//
// So the blades are computed instead of sampled. Each one is a stack of rows;
// every row is shifted horizontally by a sine that depends on its height and
// on time, which is what makes it sway. Cheap: ~600 row evaluations a frame.
//
// Two rules the drawing obeys:
//   - nothing outside the 220x220 centre square: the outer 10 px is what the
//     prism's rim sits on, and a lit edge there gives the illusion away
//   - blades are backdrop, not content: they never mark the dirty rect, and
//     they rewrite their whole band each frame (the sway changes every frame,
//     so a row nothing drew over still needs the new phase)
// ---------------------------------------------------------------------------
#include <Arduino.h>

void plantsInit();                 // seed the blade geometry, once
void plantsStep(float dt);         // advance the sway clock
void plantsDraw(int y0, int y1);   // rewrite the band rows [y0,y1)

// top row of the bed; below this the band is left alone
int  plantsTop();

#endif // PIXAQ_PLANTS_H

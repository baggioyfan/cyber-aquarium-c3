#ifndef PIXAQ_SCENERY_H
#define PIXAQ_SCENERY_H
// ---------------------------------------------------------------------------
// scenery.h — what is standing on the bed, rather than growing in it.
//
// Three things, all procedural, none of them a bitmap: a rock with a coral
// growing off it, and two anemones. They are drawn from inside plantsDraw(),
// after the band is cleared and before the blades go down - which is the only
// place they can go, because plantsDraw memsets its whole band every frame
// (the sway makes every row stale). Going in there also gets the layering for
// free: the blades are painted after the rock, so the bed stands in front of
// it instead of behind it, and that occlusion is most of what reads as depth
// in a tank this shallow.
//
// The palette sits at or below the blades' own (body green 70..96, tips
// 110..135). A prism doubles every reflection, so a decoration that looks
// right on the bench is a lamp inside the cube; these are deliberately dim.
// ---------------------------------------------------------------------------
#include <Arduino.h>

void sceneryDraw(int y0, int y1);   // from plantsDraw, rows [y0, y1)

// --- the anemones, as the behaviour code needs them -------------------------
// A clownfish has a host. The sim steers one down to an anemone and holds it
// there; the anemone leans its tentacles towards the fish in return. The
// numbers stay in scenery.cpp beside the drawing, so there is one copy of them.
int   sceneryAnemoneCount();
float sceneryAnemoneX(int i);       // centre of its foot, px
float sceneryAnemoneY(int i);       // the row a clownfish settles on, just above
                                    // the tentacle tips
// What the tentacles have to lean towards, set once a frame before the bands
// are drawn: s = 0 means nothing is there and the fan does what it always did.
void  sceneryLure(float x, float y, float s);

#endif // PIXAQ_SCENERY_H

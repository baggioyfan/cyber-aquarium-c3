#ifndef PIXAQ_CLIONE_H
#define PIXAQ_CLIONE_H
// ---------------------------------------------------------------------------
// clione.h — the sea angel.
//
// Clione limacina, the naked sea butterfly. It is not a fish and is not drawn
// like one: there is no spine to bend and no tail to beat, only a soft body and
// two wings that row it slowly up through the water. So it does not go through
// the strip renderer at all - it is eight baked frames blitted straight into the
// framebuffer (clione_art.h), picked by the wing clock.
//
// At 40px it still covers about twice the area of the biggest fish sprite, and
// it is the one thing in the tank that is not a photograph, which is why it is
// given the far water and left to drift on its own: a second one would read as
// a swarm. 48px was tried first and read as a hand-sized animal beside 24px
// fish; 40 sits just above the puffer and stops there.
// ---------------------------------------------------------------------------
#include <Arduino.h>

void clioneInit();                 // place it, seed the clock
void clioneStep(float dt);         // wing clock, drift, wandering
void clioneDraw();                 // blit into FB: after the plants, before the fish

#endif // PIXAQ_CLIONE_H

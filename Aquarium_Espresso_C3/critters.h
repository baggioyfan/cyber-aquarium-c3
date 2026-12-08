#ifndef PIXAQ_CRITTERS_H
#define PIXAQ_CRITTERS_H
// ---------------------------------------------------------------------------
// critters.h — the two things in the tank that do not swim.
//
// A shrimp and a crab. Neither has a spine to bend and neither is ever found in
// open water, so neither goes anywhere near the strip renderer: they walk the
// planting, in front of the blades, and are blitted straight into the
// framebuffer like the sea angel is. Two frames each - legs for the shrimp,
// claws for the crab - advancing with distance walked rather than with time, so
// a critter that is standing still is not walking on the spot.
//
// They are also the only things in the tank that live below the fish, which is
// what they are for: the bed was a flat green band with nothing on it.
// ---------------------------------------------------------------------------
#include <Arduino.h>

void crittersInit();               // place them on the bed
void crittersStep(float dt);       // walk, pause, turn at the glass
void crittersDraw();               // blit into FB: after the plants, before the fish

#endif // PIXAQ_CRITTERS_H

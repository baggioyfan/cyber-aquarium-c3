#ifndef PIXAQ_CARDFISH_H
#define PIXAQ_CARDFISH_H
// ---------------------------------------------------------------------------
// cardfish.h — stub for the C3 build.
//
// The S3 build reads a fish.png off an SD card and swims one to three copies
// of it (see the original Aquarium_Espresso for the full story). That decode
// needs a pixel buffer the size of the source picture, which sat in PSRAM -
// and the ESP32-C3 has no PSRAM, so the card feature is compiled out instead
// of risking a 1MB+ heap allocation on a chip with ~330KB to spare.
//
// What the rest of the code needs from this header is only the card sprite
// size; CARDFISH.count stays 0, so no card fish is ever stocked or drawn.
// ---------------------------------------------------------------------------
#include <Arduino.h>
#include "fish_art.h"

extern const RGBA8* CARD_ART;   // always nullptr on this build
static const int CARD_W = 32;
static const int CARD_H = 32;

#endif // PIXAQ_CARDFISH_H

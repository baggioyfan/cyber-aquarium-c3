#include "rig.h"
#include "cardfish.h"
#include "critter_fish_art.h"
#include <esp_heap_caps.h>
#include <string.h>

// ---------------------------------------------------------------------------
// Water layers. A community tank stratifies - that is most of what stops it
// reading as one soup of fish - so each species gets the band it actually uses,
// in panel rows. The swim area runs from SWIM_TOP (30) to SWIM_BOT (205); see
// sim.h. Neighbouring bands overlap a little on purpose.
//
//   guppy        30 .. 118   upper to middle
//   neon tetra  100 .. 185   middle to lower
//
// and the second block, now five:
//
//   striped panchax  30 ..  72   top water
//   green puffer     30 .. 130   upper to middle
//   platy            30 .. 185   anywhere
//   nothobranchius  100 .. 185   middle to lower
//   clown loach     180 .. 205   the bottom
//
// (The black tetra, corydoras, Amano shrimp, silver hatchet, glass catfish and
// sailfin molly used to fill the rest. They were cut: at this sprite size their
// desaturated mattings read as grey smudges against black, not as fish.)
//
// ---------------------------------------------------------------------------
// Sizes come from each photo's own aspect ratio (tools/make_fish.py prints
// them), so the long-finned strains really are taller than the short-tailed
// one. At 24px for a 4.5cm guppy the scale is 5.3 px/cm, which puts a 3cm neon
// tetra at 16px.
const SpeciesCfg NEON = {
  SP_NEON, "NEON TETRA", 20, 3.0f,
  12, 5, 12.0f / 4,
  14.0f, 4.2f, 3.1f,
  { 0, 0.25f, 0.60f, 1.15f, 1.80f },
  8.7f, 0.15f, 0.0f, 100.0f, 185.0f, 0.30f, 0, NEON_ART,
};

const SpeciesCfg GUPPY_STRAINS[5] = {
  { SP_GUPPY, "GUPPY", 2, 4.5f, 24, 13, 24.0f / 4, 9.0f, 2.4f, 2.3f,
    { 0, 0.18f, 0.60f, 1.4f, 2.8f }, 15.2f, 0.55f, 0.0f, 30.0f, 118.0f, 0.38f, 0, GUPPY1_ART },
  { SP_GUPPY, "GUPPY", 2, 4.5f, 24, 12, 24.0f / 4, 9.0f, 2.4f, 2.3f,
    { 0, 0.18f, 0.60f, 1.4f, 2.8f }, 15.0f, 0.55f, 0.0f, 30.0f, 118.0f, 0.38f, 1, GUPPY2_ART },
  { SP_GUPPY, "GUPPY", 2, 4.5f, 24, 12, 24.0f / 4, 9.0f, 2.4f, 2.3f,
    { 0, 0.18f, 0.60f, 1.4f, 2.8f }, 14.3f, 0.55f, 0.0f, 30.0f, 118.0f, 0.38f, 2, GUPPY3_ART },
  { SP_GUPPY, "GUPPY", 1, 4.5f, 24, 10, 24.0f / 4, 9.0f, 2.4f, 2.3f,
    { 0, 0.18f, 0.60f, 1.4f, 2.8f }, 15.6f, 0.55f, 0.0f, 30.0f, 118.0f, 0.38f, 3, GUPPY4_ART },
  { SP_GUPPY, "GUPPY", 1, 4.5f, 24, 13, 24.0f / 4, 9.0f, 2.4f, 2.3f,
    { 0, 0.18f, 0.60f, 1.4f, 2.8f }, 15.3f, 0.55f, 0.0f, 30.0f, 118.0f, 0.38f, 4, GUPPY5_ART },
};

// Once per boot, every guppy in the tank becomes this and stays that way. It
// is authored at the guppy's own 24px width so the bone spacing is unchanged
// and the spine chain carries straight through the swap, but everything else
// says "fried": almost no body wave, no fin flare, and a slow stiff cruise.
const SpeciesCfg EBIFRY = {
  SP_EBI, "EBI FRY", 0, 4.5f,
  24, 9, 24.0f / 4,
  7.0f, 1.6f, 1.2f,
  { 0, 0.05f, 0.15f, 0.35f, 0.70f },
  19.0f, 0.05f, 0.0f, 30.0f, 118.0f, 0.20f, 0, EBIFRY_ART,
};

// The card fish. `count` and `art` are filled in at boot from whatever is on
// the SD card, and stay at 0/nullptr when there is no card - see cardfish.cpp.
//
// It is given the water the fish use rather than a layer of its own: a drawing
// belongs in the middle of the tank where you can see it, not tucked into a
// band. A[] is never read, because the card renderer does not use the spine.
//
// baseSpeed and turnRate are not free choices. Their ratio is the turning
// radius, and for a rigid card that radius is the whole difference between
// coming about and spinning on the spot: at the 11px/s and 1.7rad/s this
// started with, the radius was six pixels - a fifth of the card's own length,
// so it pivoted inside itself and read as a turntable. 17 and 0.70 put it at
// about 24px, three quarters of a body length, which is a sweeping arc you can
// watch it travel through. Slower and it cannot get out of a corner; faster
// and the paper is darting, which paper does not do.
SpeciesCfg CARDFISH = {
  SP_CARD, "CARD FISH", 0, 5.0f,
  CARD_W, CARD_H, (float)CARD_W / (BONES - 1),
  17.0f, 0.70f, 0.85f,
  { 0, 0, 0, 0, 0 },
  0.0f, 0.0f, 0.0f, 48.0f, 158.0f, 0.20f, 0, nullptr,
};

// ---------------------------------------------------------------------------
// The second eight. Sizes are the 5.3 px/cm of the rest, from aquarium-sized
// specimens, but nothing goes past 32px: the strip renderer's per-column
// tables are sized for that (renderer.cpp). The 640x480 bakes are twice these.
//
// How many of each go in, and when, is the stocking in sim.h/makeSim(); the
// `count` here is not read for these.

// Chromobotia macracanthus, a juvenile. A shoaling bottom-dweller that forages
// along the substrate in a group, and is known for its oddities: it lies on
// its side on the bottom "appearing dead", and runs up and down a corner of
// the glass. baseSpeed is the dash, as for the corydoras.
const SpeciesCfg CLOWNLOACH = {
  SP_LOACH, "CLOWN LOACH", 3, 6.0f,
  28, 12, 28.0f / 4,
  24.0f, 3.0f, 2.8f,
  { 0, 0.15f, 0.40f, 0.90f, 1.60f },
  21.1f, 0.20f, 90.0f, 180.0f, 205.0f, 0.25f, 0, LOACH_ART,
};

// Dichotomyctere nigroviridis. Swims like the guppies (upper to middle water),
// but a puffer's body does not bend - it sculls with its tail and hovers on
// fluttering pectorals - so A[] stays near zero until the tail.
const SpeciesCfg PUFFER = {
  SP_PUFFER, "GREEN PUFFER", 1, 5.0f,
  24, 9, 24.0f / 4,
  8.0f, 3.2f, 2.0f,
  { 0, 0.04f, 0.12f, 0.50f, 1.40f },
  18.0f, 0.30f, 0.0f, 30.0f, 130.0f, 0.30f, 0, PUFFER_ART,
};

// Xiphophorus maculatus. Guppy behaviour, but it uses the whole height of the
// tank - "found in all aquarium levels" - and picks at surfaces.
const SpeciesCfg PLATY = {
  SP_PLATY, "PLATY", 2, 5.0f,
  24, 13, 24.0f / 4,
  9.0f, 2.4f, 2.3f,
  { 0, 0.18f, 0.55f, 1.30f, 2.50f },
  16.8f, 0.40f, 0.0f, 30.0f, 185.0f, 0.38f, 0, PLATY_ART,
};

// Aplocheilus lineatus. A top-dwelling killifish that hangs under the surface
// waiting for whatever lands on it: guppy behaviour, but kept to the top of
// the tank and given to holding still.
const SpeciesCfg PANCHAX = {
  SP_PANCHAX, "STRIPED PANCHAX", 1, 8.0f,
  32, 10, 32.0f / 4,
  11.0f, 2.2f, 2.2f,
  { 0, 0.20f, 0.60f, 1.40f, 2.60f },
  24.5f, 0.30f, 0.0f, 30.0f, 72.0f, 0.30f, 0, PANCHAX_ART,
};

// Nothobranchius rachovii, a male. Guppy behaviour, lower down - it "spends
// most of its time in the lower levels" - and quicker.
const SpeciesCfg NOTHO = {
  SP_NOTHO, "NOTHOBRANCHIUS", 1, 5.0f,
  24, 11, 24.0f / 4,
  12.5f, 2.8f, 2.8f,
  { 0, 0.18f, 0.60f, 1.40f, 2.80f },
  18.5f, 0.50f, 0.0f, 100.0f, 185.0f, 0.38f, 0, NOTHO_ART,
};

// --- the three that were drawn, not photographed ---------------------------
//
// Their shapes come from tools/make_critters.py. A sprite drawn by hand has no
// matte to fight, so the only thing to get right is the silhouette: at 24px a
// fish is read by outline and one strong colour, and these three were picked so
// that each adds something the tank does not already have - bars, a fan, a cool
// body.

// Amphiprion ocellaris. Normally a reef fish, but the tank is a look, not a
// biotope, and a white-barred orange body is the one silhouette nobody mistakes.
// Slow for its size and keeps to the middle; it often arrives twice at once,
// because a place can deal two of anything.
const SpeciesCfg CLOWNFISH = {
  SP_CLOWN, "OCELLARIS CLOWN", 2, 8.0f,
  24, 13, 24.0f / 4,
  10.5f, 3.0f, 2.6f,
  { 0, 0.14f, 0.45f, 1.05f, 1.95f },
  17.0f, 0.35f, 45.0f, 45.0f, 145.0f, 0.32f, 0, CLOWN_ART,
};

// Betta splendens, male. The tail is most of the sprite, so the bones have to
// carry a wide amplitude out at the tip or the fan sits there as a rigid
// triangle: A[] climbs faster than any other species here, and fanRipple is
// nearly double, which is what makes the edge of the fin travel.
const SpeciesCfg BETTA = {
  SP_BETTA, "BETTA", 1, 6.5f,
  28, 14, 28.0f / 4,
  7.0f, 2.0f, 1.4f,
  { 0, 0.10f, 0.38f, 0.90f, 1.70f },
  19.6f, 0.60f, 55.0f, 55.0f, 140.0f, 0.22f, 0, BETTA_ART,
};

// Trichopodus trichopterus, blue form. Sculls on its pectorals rather than
// beating a tail, which is the same treatment the puffer gets: almost no bend
// until the very end of the body.
const SpeciesCfg GOURAMI = {
  SP_GOURAMI, "BLUE GOURAMI", 1, 10.0f,
  24, 12, 24.0f / 4,
  9.0f, 2.6f, 2.2f,
  { 0, 0.06f, 0.22f, 0.62f, 1.20f },
  17.0f, 0.40f, 0.0f, 90.0f, 150.0f, 0.28f, 0, GOURAMI_ART,
};

const SpeciesCfg* const NEW_SPECIES[N_NEWSP] = {
  &CLOWNLOACH, &PUFFER, &PLATY, &PANCHAX, &NOTHO,
  &CLOWNFISH, &BETTA, &GOURAMI,
};

Rig RIGS[N_RIGS];

// Per-pixel sprite fetches out of flash thrash the C3's small data cache, so
// the art is copied into RAM once at boot (about 16.5KB - the heap has room).
// The count is the sum of W*H over every rig that has art: 3164 before the
// three drawn fish went in, 992 more for those (312 + 392 + 288).
static RGBA8* sArtRam = nullptr;
bool allocArtRam() {
  const size_t bytes = (size_t)(4156 + 32) * sizeof(RGBA8);
  sArtRam = (RGBA8*)heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL);
  return sArtRam != nullptr;
}

const Rig* rigFor(const SpeciesCfg* cfg) {
  for (int i = 0; i < N_RIGS; i++) if (RIGS[i].cfg == cfg) return &RIGS[i];
  return &RIGS[0];
}

bool buildRigs() {
  RIGS[0].cfg = &NEON;
  RIGS[0].spr = NEON.art;
  for (int i = 0; i < 5; i++) {
    RIGS[i + 1].cfg = &GUPPY_STRAINS[i];
    RIGS[i + 1].spr = GUPPY_STRAINS[i].art;
  }
  RIGS[6].cfg = &EBIFRY;      RIGS[6].spr = EBIFRY.art;
  // C3 build: no SD card, so CARDFISH.art stays nullptr and no card is stocked
  RIGS[7].cfg = &CARDFISH;    RIGS[7].spr = CARDFISH.art;
  for (int i = 0; i < N_NEWSP; i++) {
    RIGS[8 + i].cfg = NEW_SPECIES[i];
    RIGS[8 + i].spr = NEW_SPECIES[i]->art;
  }
  if (sArtRam) {
    size_t off = 0;                    // in RGBA8 elements, not bytes
    for (int i = 0; i < N_RIGS; i++) {
      if (!RIGS[i].spr) continue;
      size_t n = (size_t)RIGS[i].cfg->W * RIGS[i].cfg->H;
      memcpy(sArtRam + off, RIGS[i].spr, n * sizeof(RGBA8));
      RIGS[i].spr = sArtRam + off;
      off += n;
    }
  }
  return true;
}

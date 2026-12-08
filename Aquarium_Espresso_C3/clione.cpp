#include "clione.h"
#include "clione_art.h"
#include "gfx.h"
#include <math.h>

// The band it keeps to. Sea angels are pelagic, so there is no floor to graze
// and no surface to hang under; this is just the open middle of the tank, where
// a 40px pale shape neither crowds the top water nor sits on the planting.
static const float CL_TOP = 50.0f, CL_BOT = 178.0f;
static const float CL_X0 = 12.0f, CL_X1 = FB_W - 12.0f - CLIONE_W;
static const float CL_SPEED = 6.5f;            // px/s, a drift not a swim
static const float CL_BEAT_HZ = 0.85f;         // wingbeats per second at rest
static const float CL_BEAT_MAX = 1.35f;        // ... and flat out

static float gX, gY;                           // top-left of the sprite
static float gTx, gTy;                         // where it is drifting to
static float gBeat;                            // wing clock, in cycles
static float gRetarget;                        // seconds to the next target
static float gRate = CL_BEAT_HZ;               // smoothed beat rate

static inline float rndf(float a, float b) {
  return a + (b - a) * ((float)esp_random() / 4294967296.0f);
}

static void retarget() {
  gTx = rndf(CL_X0, CL_X1);
  gTy = rndf(CL_TOP, CL_BOT);
  gRetarget = rndf(9.0f, 26.0f);
}

void clioneInit() {
  gX = rndf(CL_X0, CL_X1);
  gY = rndf(CL_TOP, CL_BOT);
  gBeat = rndf(0.0f, 1.0f);                    // start mid-stroke, not at frame 0
  retarget();
}

void clioneStep(float dt) {
  // --- where it is going ----------------------------------------------------
  gRetarget -= dt;
  if (gRetarget <= 0.0f) retarget();

  const float dx = gTx - gX, dy = gTy - gY;
  const float d = sqrtf(dx * dx + dy * dy);
  if (d > 0.5f) {
    const float step = fminf(CL_SPEED * dt, d);
    gX += dx / d * step;
    gY += dy / d * step;
  } else {
    gRetarget = 0.0f;                          // arrived: pick somewhere else now
  }

  // The wings work harder when it is actually travelling: a clione rowing
  // across the tank beats faster than one hanging in the water.
  const float want = (d > 24.0f) ? CL_BEAT_MAX : CL_BEAT_HZ;
  gRate += (want - gRate) * fminf(1.0f, dt * 0.8f);
  gBeat += gRate * dt;
  // gBeat counts wingbeat cycles, so the frame index is cycles * 8. Wrapping
  // the cycle count (not the frame index) keeps the argument small and the
  // stroke continuous across the wrap.
  if (gBeat >= 64.0f) gBeat -= 64.0f;
}

void clioneDraw() {
  int fr = (int)(gBeat * CLIONE_FRAMES) % CLIONE_FRAMES;
  if (fr < 0) fr += CLIONE_FRAMES;

  const int ox = (int)lroundf(gX), oy = (int)lroundf(gY);
  if (ox >= FB_W || oy >= FB_H || ox + CLIONE_W <= 0 || oy + CLIONE_H <= 0) return;

  const uint16_t* rgb = CLIONE_RGB[fr];
  const uint8_t*  alp = CLIONE_ALPHA[fr];

  // Row at a time, and rows entirely outside are skipped outright: about four
  // fifths of the frame is empty, so the inner test is on alpha, not on bounds.
  for (int j = 0; j < CLIONE_H; j++) {
    const int py = oy + j;
    if ((unsigned)py >= (unsigned)FB_H) continue;
    const uint16_t* r = rgb + j * CLIONE_W;
    const uint8_t*  a = alp + j * CLIONE_W;
    for (int i = 0; i < CLIONE_W; i++) {
      const uint8_t av = a[i];
      if (av <= 2) continue;                   // below 1/16: invisible on black
      px_blend(ox + i, py, r[i], av);
    }
  }
}

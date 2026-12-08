#pragma GCC optimize("O3")
#include "plants.h"
#include "gfx.h"
#include "fastmath.h"
#include "scenery.h"
#include <string.h>

// ---------------------------------------------------------------------------
// A blade is a column of rows. Nothing here is sampled from a bitmap: the
// shape is a taper, the motion is a sine per row, and the colour is two
// greens - a dim body and a slightly brighter tip.
//
// The palette sits well below the fish - the fish are the light source in the
// prism, the bed only gives the eye a floor - but it has to be bright enough to
// actually be seen. Body green runs 70..96 of 255, tips 110..135: still a
// couple of stops under a lit fish, roughly 3.5x the first pass, which read as
// black on a real panel.
// ---------------------------------------------------------------------------
namespace {

const int P_TOP = 166;              // first row of the bed
const int P_BOT = FB_H - 10;        // last row, inside the prism mask
const int P_X0  = 10;               // left edge inside the mask
const int P_X1  = FB_W - 10;

const int N_BLADE = 11;

struct Blade {
  float    bx;      // base centre column
  int      by;      // base row
  int      h;       // height in rows
  float    w;       // half-width at the base
  float    amp;     // sway amplitude in px at the tip
  float    k;       // wave number along the height
  float    ph;      // phase, so the blades do not move in lockstep
  uint16_t c;       // body colour
  uint16_t cTip;    // tip colour
};

Blade  gB[N_BLADE];
float  gT = 0.0f;
bool   gInited = false;

// Direct store, no dirty mark, and clipped to the safe area: this layer is
// part of the backdrop, so it must never look like content to the pusher.
inline void put(int x, int y, uint16_t c) {
  if ((unsigned)x >= (unsigned)P_X1 || x < P_X0) return;
  FB[y * FB_W + x] = sw16(c);
}

}  // namespace

int plantsTop() { return P_TOP; }

void plantsInit() {
  if (gInited) return;
  gInited = true;

  const float span = (float)(P_X1 - P_X0 - 16);
  for (int i = 0; i < N_BLADE; i++) {
    Blade& b = gB[i];
    // even spacing plus a jitter, so the bed reads as grown rather than planted
    b.bx = (float)P_X0 + 8.0f + span * (float)i / (float)(N_BLADE - 1)
         + (float)(int)(esp_random() % 11) - 5.0f;
    b.by  = P_BOT - 1 - (int)(esp_random() % 4);
    b.h   = 34 + (int)(esp_random() % 30);
    b.w   = 1.6f + (float)(esp_random() % 100) / 100.0f * 1.5f;   // 1.6..3.1
    b.amp = 1.8f + (float)(esp_random() % 100) / 100.0f * 1.8f;   // 1.8..3.6
    b.k   = 0.14f + (float)(esp_random() % 100) / 450.0f;
    b.ph  = (float)(int)(esp_random() % 1024);
    int g = 70 + (int)(esp_random() % 26);
    b.c    = rgb565(8, g, 28);
    b.cTip = rgb565(20, g + 40, 45);
  }
}

void plantsStep(float dt) { gT += dt; }

void plantsDraw(int y0, int y1) {
  int top = y0 > P_TOP ? y0 : P_TOP;
  int bot = y1 < P_BOT ? y1 : P_BOT;
  if (top >= bot) return;

  // The sway moved since the last frame, so every row of the band is stale
  // even if nothing drew over it: clear the band first, then paint it again.
  for (int y = top; y < bot; y++) {
    memset(FB + (size_t)y * FB_W + P_X0, 0, (size_t)(P_X1 - P_X0) * sizeof(uint16_t));
    gDirtyLo[y] = FB_W;              // backdrop, not content
    gDirtyHi[y] = 0;
  }

  // What stands on the bed goes down before the blades do, so the bed grows up
  // in front of it. It has to be here rather than in renderBack: the clear
  // above would take it straight back off.
  sceneryDraw(top, bot);

  const float tSway = gT * 1.5f;
  for (int i = 0; i < N_BLADE; i++) {
    const Blade& b = gB[i];
    int yTop = b.by - b.h;
    if (yTop < top) yTop = top;
    if (b.by < bot) { /* base below this band */ }
    for (int y = b.by; y >= yTop; y--) {
      if (y >= bot) continue;
      const float t = (float)(b.by - y) / (float)b.h;      // 0 base, 1 tip
      // the base is pinned and the tip swings the most - that is what makes it
      // read as a plant rather than a translating rectangle
      const float sway = b.amp * fsin((float)y * b.k + tSway + b.ph) * t;
      const float half = b.w * (1.0f - 0.6f * t);
      const int   cx   = (int)(b.bx + sway + 0.5f);
      const int   n    = (int)(half + 0.5f);
      const uint16_t c = (t > 0.80f) ? b.cTip : b.c;
      for (int x = cx - n; x <= cx + n; x++) put(x, y, c);
    }
  }
}

#include "critters.h"
#include "critter_art.h"
#include "gfx.h"
#include "plants.h"
#include <math.h>

// Where they may stand. Taken from the bed itself at init - the blades start at
// plantsTop() - so that if the bed ever moves the walkers move with it. The
// outer 10 px is masked by the prism rim, so the floor stops short of that.
static const int N_SHRIMP = 2;
static const int N_CRAB = 1;

struct Walker {
  float x, y;        // top-left of the sprite
  float yMin, yMax;  // the rows this one is allowed to stand on
  float dir;         // +1 faces +x
  float speed;
  float walk;        // distance walked, in px; drives the frame
  float pause;       // seconds left standing still
  float hop;         // shrimp: height of the little jerk it does
  float hopT;        // 0 = not hopping
};

static Walker gWalkers[N_SHRIMP + N_CRAB];

static inline float rndf(float a, float b) {
  return a + (b - a) * ((float)esp_random() / 4294967296.0f);
}

static void place(Walker& w, float y0, float y1, float speed) {
  w.x = rndf(8.0f, FB_W - SHRIMP_W - 8.0f);
  w.yMin = y0;
  w.yMax = y1;
  w.y = rndf(y0, y1);
  w.dir = rndf(0.0f, 1.0f) < 0.5f ? -1.0f : 1.0f;
  w.speed = speed * rndf(0.8f, 1.2f);
  w.walk = rndf(0.0f, 2.0f);
  w.pause = rndf(0.5f, 4.0f);
  w.hop = 0.0f;
  w.hopT = 0.0f;
}

void crittersInit() {
  // Shrimp work the top of the bed where the blades are tall. The crab keeps to
  // the floor - and, since it is bound by its own rows rather than by the bed's,
  // it stays there: a crab that drifts up the weeds reads as a spider.
  const float canopyLo = (float)plantsTop() + 4.0f;
  const float floorTop = (float)(FB_H - 11 - (CRAB_H - 1));   // feet on the last lit row
  for (int i = 0; i < N_SHRIMP; i++)
    place(gWalkers[i], canopyLo, canopyLo + 24.0f, 4.5f);
  for (int i = 0; i < N_CRAB; i++)
    place(gWalkers[N_SHRIMP + i], floorTop, floorTop + 1.0f, 3.6f);
}

void crittersStep(float dt) {
  for (int i = 0; i < N_SHRIMP + N_CRAB; i++) {
    Walker& w = gWalkers[i];
    const bool crab = i >= N_SHRIMP;
    const int sw = crab ? CRAB_W : SHRIMP_W;

    w.pause -= dt;

    // Standing still is most of what a shrimp does: it picks at the bed, then
    // moves a body length, then picks again. The crab is not much better.
    if (w.pause > 0.0f) {
      // A shrimp does not hold still, it jerks: one short hop while it is
      // stopped, then nothing until the next stop. Driven off hopT, because a
      // hop that starts from hop == 0 would never get going.
      if (!crab && w.hopT > 0.0f) {
        w.hopT += dt;
        if (w.hopT >= 1.0f) { w.hop = 0.0f; w.hopT = 0.0f; }
        else w.hop = 6.0f * sinf(w.hopT * (float)M_PI);
      }
      continue;
    }

    w.x += w.dir * w.speed * dt;
    w.walk += w.speed * dt;

    // turn at the glass, and now and then for no reason at all
    if (w.x < 10.0f) { w.x = 10.0f; w.dir = 1.0f; w.pause = rndf(0.4f, 1.6f); }
    if (w.x > FB_W - 10.0f - sw) { w.x = FB_W - 10.0f - sw; w.dir = -1.0f; w.pause = rndf(0.4f, 1.6f); }
    if (rndf(0.0f, 1.0f) < dt * (crab ? 0.18f : 0.35f)) {
      w.pause = rndf(1.2f, 5.0f);
      if (!crab && rndf(0.0f, 1.0f) < 0.4f) { w.hopT = 0.001f; }
      // a new line to work along, a few rows off - never out of its own band
      w.y += rndf(-3.0f, 3.0f);
      if (w.y < w.yMin) w.y = w.yMin;
      if (w.y > w.yMax) w.y = w.yMax;
    }
  }
}

void crittersDraw() {
  for (int i = 0; i < N_SHRIMP + N_CRAB; i++) {
    const Walker& w = gWalkers[i];
    const bool crab = i >= N_SHRIMP;
    const int W = crab ? CRAB_W : SHRIMP_W;
    const int H = crab ? CRAB_H : SHRIMP_H;
    const int fr = ((int)w.walk / 2) % 2;

    int ox = (int)lroundf(w.x);
    int oy = (int)lroundf(w.y - (crab ? 0.0f : w.hop));
    if (ox >= FB_W || oy >= FB_H || ox + W <= 0 || oy + H <= 0) continue;

    const RGBA8* spr = crab ? CRAB_ART[fr] : SHRIMP_ART[fr];
    const bool flip = w.dir < 0.0f;

    for (int j = 0; j < H; j++) {
      const int py = oy + j;
      if ((unsigned)py >= (unsigned)FB_H) continue;
      const RGBA8* row = spr + j * W;
      for (int k = 0; k < W; k++) {
        const RGBA8& p = row[flip ? (W - 1 - k) : k];
        if (p.a <= 3) continue;                // 1/64: nothing on black
        const int a = (p.a * 32 + 127) / 255;
        if (a <= 0) continue;
        const uint16_t c = (uint16_t)(((p.r >> 3) << 11) | ((p.g >> 2) << 5) | (p.b >> 3));
        px_blend(ox + k, py, c, a);
      }
    }
  }
}

#pragma GCC optimize("O3")
#include "bubbles.h"
#include "gfx.h"

#include "fastmath.h"
#include <math.h>

// --- geometry ---------------------------------------------------------------
// The backdrops all frame the same tank, so the water line and the sand sit at
// the same rows in every one of them. These match VIEW::horizonY and the sand
// band.
static const float SURF_Y   = 16.0f;    // where a bubble breaks
static const float STONE_Y0 = 206.0f;   // the stone is buried in the sand
static const float STONE_Y1 = 219.0f;
// ... towards one end or the other, never in the middle where the fish are.
// The span is the left one mirrored about the panel: 240 - 74 .. 240 - 20.
// It used to be 246..300, which is a 320-wide panel's right end - on the 240
// panel the stone landed past the edge half the time and blew its whole plume
// outside the glass.
static const float L_X0 = 20.0f,  L_X1 = 74.0f;
static const float R_X0 = 166.0f, R_X1 = 220.0f;

// --- the pump ---------------------------------------------------------------
// A diaphragm pump is a rubber membrane flapping behind a small buffer, so what
// leaves the stone is not a constant stream but a rate that swells and thins a
// couple of times a second.
static const float PUFF_HZ    = 12.0f;  // puffs per second (halved: on a 240px
                                        // panel the original rate read as boiling)
static const float THROB_HZ   = 2.3f;   // the pump's own pulse
static const float THROB_AMT  = 0.42f;

// A fine-pore stone makes a mist of bubbles, not a chain of beads: sub-
// millimetre, which at this scale is well under a pixel across, and slow -
// rise speed falls off fast as they get smaller. There have to be a lot of
// them, so the cap is what the plume can hold at that rate.
static const float R_MIN = 0.34f, R_MAX = 0.78f;

static const int MAX_BUB = 232;
static const int MAX_POP = 32;

struct Stone {
  float x, y;
  float emit;      // puffs owed, counted down
  float throb;     // pump phase
  float lean;      // the column drifts as it climbs, on the tank's own current
  float leanT;
};

// How wide the plume is allowed to get by the time it reaches the surface. A
// stone releases its bubbles within a centimetre or two, and they leave more or
// less straight up; what opens the plume out on the way is that each one takes
// its own path through the water it has already stirred up. So the fan is not a
// property of the stone, it is a property of the climb - which is why every
// lateral term here is scaled by how far up the bubble has got.
static const float FAN_PX = 26.0f;

// --- the water the plume drags with it --------------------------------------
// Peak speed of the chimney, px/s, for a fish small enough to go along with it
// completely. Measured against the fish: a neon tetra cruises at 14px/s, so a
// core this strong is unmistakably something happening *to* the fish rather
// than something it is doing.
static const float LIFT_MAX    = 34.0f;   // scaled with the bubble rise: a
                                         // slower plume drags a weaker chimney
static const float LIFT_SPREAD = 20.0f;  // outward flow where it hits the top
static const float LIFT_CORE   = 5.0f;   // half-width at the stone

static inline float smoothstep(float a, float b, float v) {
  float t = (v - a) / (b - a);
  if (t <= 0) return 0.0f;
  if (t >= 1) return 1.0f;
  return t * t * (3.0f - 2.0f * t);
}

// C3 build: a bubble lives in 16.16 fixed point. There are a couple of hundred
// of them, and in float (soft-float on the C3) just moving and placing them
// cost a quarter of the simulation's time. Only spawn() still uses float.
struct Bubble {
  int32_t x0;      // column centre at the stone
  int32_t y;
  int32_t r0;      // radius at the stone
  int32_t vy;      // px/s
  int32_t fan;     // this one's share of the plume's spread, times FAN_PX
  int32_t wobA;    // the spiral a rising bubble traces: amplitude,
  uint32_t wobK;   // phase per px of climb (2^32 = a turn),
  uint32_t wobP;   // and phase
  uint8_t live;
  // where it is drawn this frame (bubblesStep): 1/16 px, and the row span
  int16_t cxq, cyq, ylo, yhi, hx, hy;
  uint8_t rq, pip;
};

// A burst ring on the surface, flattened hard because the water line is seen
// almost edge-on.
struct Pop {
  float x, t, dur, r1;
  uint8_t live;
};

static Stone  stone;
static Bubble bub[MAX_BUB];
static Pop    pop[MAX_POP];
static int    nextBub = 0, nextPop = 0;
static float  agit = 0.55f;

static inline float frand() { return (float)esp_random() / 4294967296.0f; }
static inline float rrange(float a, float b) { return a + frand() * (b - a); }

static bool bubTables = false;
static void bubbleTables();
static void popTable();

void bubblesInit() {
  if (!bubTables) { bubbleTables(); popTable(); }
  stone.x     = (frand() < 0.5f) ? rrange(L_X0, L_X1) : rrange(R_X0, R_X1);
  stone.y     = rrange(STONE_Y0, STONE_Y1);
  stone.emit  = frand();
  stone.throb = frand() * 6.283f;
  stone.lean  = 0;
  stone.leanT = frand() * 6.283f;
  for (int i = 0; i < MAX_BUB; i++) bub[i].live = 0;
  for (int i = 0; i < MAX_POP; i++) pop[i].live = 0;
  Serial.printf("air stone at x=%.0f\n", stone.x);
}

static void placeBubble(Bubble& b);
static void spawn() {
  Bubble& b = bub[nextBub];
  nextBub = (nextBub + 1 == MAX_BUB) ? 0 : nextBub + 1;

  // Everything leaves the stone within a couple of pixels of the same place.
  b.x0 = (int32_t)((stone.x + rrange(-1.6f, 1.6f)) * 65536.0f);
  b.y  = (int32_t)(stone.y * 65536.0f);
  const float r0 = rrange(R_MIN, R_MAX);
  b.r0 = (int32_t)(r0 * 65536.0f);
  // Bigger ones rise faster: drag goes as the area, buoyancy as the volume.
  // Halved from the upstream rates: over a 190px climb the old speeds crossed
  // the whole tank in 2-3s, which on a 25mm cube reads as fizz rather than a
  // slow plume.
  b.vy = (int32_t)((26.0f + r0 * 22.0f + rrange(-3.0f, 3.0f)) * 65536.0f);
  // Which side of the plume this one ends up on, biased towards the middle so
  // the fan has a dense core and thin edges rather than a hard rim.
  float t = frand() + frand() - 1.0f;
  b.fan = (int32_t)((t * t * t * 0.5f + t * 0.5f) * FAN_PX * 65536.0f);
  // the zigzag - small bubbles wander further per unit of rise than large ones
  b.wobA = (int32_t)(rrange(0.7f, 2.0f) / (0.4f + r0) * 65536.0f);
  b.wobK = phaseQ(rrange(0.070f, 0.150f));
  b.wobP = esp_random();
  b.live = 1;
  placeBubble(b);
}

static void burst(float x) {
  Pop& p = pop[nextPop];
  nextPop = (nextPop + 1 == MAX_POP) ? 0 : nextPop + 1;
  p.x   = x;
  p.t   = 0;
  p.dur = rrange(0.22f, 0.40f);
  p.r1  = rrange(3.5f, 7.0f);
  p.live = 1;
}

static void placeBubble(Bubble& b);

// the stone's depth and the column's lean, this frame, 16.16
static int32_t gStoneY = 0, gLean = 0;

// how far up the climb a bubble is, 0 at the stone .. 65536 at the surface
static inline int32_t climbOf(const Bubble& b) {
  int32_t u = (gStoneY - b.y) / (int32_t)(STONE_Y0 - SURF_Y);
  return u < 0 ? 0 : (u > 65536 ? 65536 : u);
}

void bubblesStep(float dt) {
  // --- the stone emits -------------------------------------------------------
  {
    Stone& st = stone;
    st.throb += dt * (float)(2 * M_PI) * THROB_HZ;
    if (st.throb > (float)(2 * M_PI) * 64) st.throb -= (float)(2 * M_PI) * 64;
    st.leanT += dt * 0.37f;
    if (st.leanT > (float)(2 * M_PI) * 64) st.leanT -= (float)(2 * M_PI) * 64;
    st.lean = fsin(st.leanT) * 3.4f + fsin(st.leanT * 2.3f + 1.1f) * 1.6f;
    gStoneY = (int32_t)(st.y * 65536.0f);        // for the bubbles placed below
    gLean = (int32_t)(st.lean * 65536.0f);

    float rate = PUFF_HZ * (1.0f + THROB_AMT * fsin(st.throb));
    st.emit -= dt * rate;
    while (st.emit <= 0) {
      st.emit += 1.0f;
      spawn();
      if (frand() < 0.70f) spawn();        // a fine stone releases in clouds
      if (frand() < 0.40f) spawn();
      if (frand() < 0.15f) spawn();
    }
  }

  // --- bubbles rise ----------------------------------------------------------
  const int32_t dtQ = (int32_t)(dt * 65536.0f);
  for (int i = 0; i < MAX_BUB; i++) {
    Bubble& b = bub[i];
    if (!b.live) continue;
    // The climb accelerates: the water column above gets shorter, the bubble
    // expands against the falling pressure, buoyancy wins.
    const int32_t u = climbOf(b);                // 0 at the stone, 1 at the top
    const int32_t v = (int32_t)(((int64_t)b.vy * (65536 + ((u * 14418) >> 16))) >> 16);
    b.y -= (int32_t)(((int64_t)v * dtQ) >> 16);              // vy (1 + 0.22u) dt
    if (b.y <= (int32_t)(SURF_Y * 65536.0f)) {
      b.live = 0;
      burst((b.x0 + b.fan + gLean) * (1.0f / 65536.0f));
      // Every burst is a dent in the surface, and the surface is what throws
      // the caustic net. This is the only thing that drives `agit`.
      agit += 0.026f;
      continue;
    }
    placeBubble(b);
  }

  // --- surface rings ---------------------------------------------------------
  for (int i = 0; i < MAX_POP; i++) {
    if (!pop[i].live) continue;
    pop[i].t += dt;
    if (pop[i].t >= pop[i].dur) pop[i].live = 0;
  }

  // The surface would settle in about half a second if the air stopped, so at
  // forty-odd bursts a second it never settles - it breathes with the pump.
  agit -= agit * dt * 2.15f;
  if (agit < 0) agit = 0; else if (agit > 1.0f) agit = 1.0f;
}

float airAgitation() { return agit; }

void airFlowAt(float x, float y, float* vx, float* vy) {
  *vx = 0.0f;
  *vy = 0.0f;

  const float u = (stone.y - y) * (1.0f / (STONE_Y0 - SURF_Y));
  if (u <= 0.0f || u >= 1.06f) return;

  // Same cone the bubbles climb, a little wider: the sleeve of water each
  // bubble drags is bigger than the bubble.
  const float w = LIFT_CORE + FAN_PX * u * u;
  const float dx = x - (stone.x + stone.lean * u * u);
  const float t = dx / w;
  if (t <= -1.0f || t >= 1.0f) return;
  const float rad = 1.0f - t * t;            // soft-edged core

  // The column has to be built before it can carry anything: right at the
  // stone the water has not been accelerated yet, and by the time it reaches
  // the top it is already turning over and running away sideways.
  const float env = smoothstep(0.0f, 0.22f, u)
                  * (1.0f - 0.70f * smoothstep(0.78f, 1.04f, u));

  *vy = -LIFT_MAX * env * rad;
  // ... and that turning-over is what finally throws a fish clear, instead of
  // parking it against the surface
  *vx = LIFT_SPREAD * smoothstep(0.72f, 1.04f, u) * t * rad;
}

// ---------------------------------------------------------------------------
// Drawing. A bubble off a fine stone is smaller than a pixel for most of its
// climb, so there is no shading to do: what lands on the panel is a point of
// light, brightest where the rim of the lens throws back the lamp, softening to
// nothing over the pixel it sits in. The arithmetic below is the same rim model
// a bigger bubble would get - it just never gets wider than a pixel or two.
// ---------------------------------------------------------------------------
// C3 build: no FPU, so the per-pixel sqrt and float maths went to tables.
// Positions are in 1/16 px; D_LUT turns a squared distance (1/256 px^2, /4)
// into a distance in 1/16 px, and BUB_AL holds the rim model above for every
// radius (1/16 px) and distance - the same picture, a lookup per pixel.
static const int BQ = 16;                     // sub-pixel steps
static const int D2_MAX = 64 * 64;            // (4px)^2 in (1/16)^2 units
static uint8_t D_LUT[D2_MAX / 4 + 1];
static const int R_Q_MAX = 24;                // radius up to 1.5px
static uint8_t BUB_AL[R_Q_MAX + 1][64];       // [r16][d16] -> alpha 0..32

static void bubbleTables() {
  for (int i = 0; i <= D2_MAX / 4; i++) {
    int d = (int)(sqrtf((float)(i * 4)) + 0.5f);
    D_LUT[i] = (uint8_t)(d > 63 ? 63 : d);
  }
  for (int rq = 0; rq <= R_Q_MAX; rq++) {
    const float r = rq / (float)BQ, rim = r - 0.28f;
    for (int dq = 0; dq < 64; dq++) {
      const float d = dq / (float)BQ;
      float cov = r + 0.5f - d;
      int al = 0;
      if (cov > 0) {
        if (cov > 1) cov = 1;
        float e = 1.0f - fabsf(d - rim) * 1.15f;
        if (e < 0) e = 0;
        al = (int)(cov * (0.14f + 0.72f * e) * 32.0f + 0.5f);
      }
      BUB_AL[rq][dq] = (uint8_t)al;
    }
  }
  bubTables = true;
}

// The ring, in 16.16 "ring units" (1 = on the ellipse). E_LUT maps the squared
// distance (16.16, /64) straight to the ring profile 1 - |e - 1| * 3.2, x255;
// it is zero from e = 1.3125 out, which is where the table ends.
static const int E2_N = (int)(1.3125f * 1.3125f * 1024.0f) + 2;
static uint8_t E_LUT[E2_N];

static void popTable() {
  for (int i = 0; i < E2_N; i++) {
    const float e = sqrtf(i / 1024.0f);
    float w = 1.0f - fabsf(e - 1.0f) * 3.2f;
    E_LUT[i] = (uint8_t)(w <= 0 ? 0 : (int)(w * 255.0f + 0.5f));
  }
}

static inline void drawPop(const Pop& p, uint16_t col, int y0, int y1) {
  float u  = p.t / p.dur;
  float rx = 1.2f + (p.r1 - 1.2f) * u;
  float ry = rx * 0.30f + 0.6f;
  float a  = (1.0f - u) * (1.0f - u) * 0.60f;
  if (a <= 0.01f) return;

  int ix0 = (int)floorf(p.x - rx - 1),      ix1 = (int)ceilf(p.x + rx + 1);
  int iy0 = (int)floorf(SURF_Y - ry - 1),   iy1 = (int)ceilf(SURF_Y + ry + 1);
  if (ix0 < 0) ix0 = 0;
  if (ix1 > SCR_W) ix1 = SCR_W;
  if (iy0 < y0) iy0 = y0;
  if (iy1 > y1) iy1 = y1;
  if (ix0 >= ix1 || iy0 >= iy1) return;

  const float irx = 1.0f / rx, iry = 1.0f / ry;
  const int32_t stepX = (int32_t)(irx * 65536.0f);
  const int32_t dx0 = (int32_t)(((float)ix0 + 0.5f - p.x) * irx * 65536.0f);
  const int32_t dyStep = (int32_t)(iry * 65536.0f);
  int32_t dy = (int32_t)(((float)iy0 + 0.5f - SURF_Y) * iry * 65536.0f);
  const uint32_t aQ = (uint32_t)(a * 32.0f * 256.0f + 0.5f);   // x 1/256
  for (int y = iy0; y < iy1; y++, dy += dyStep) {
    const int32_t dy8 = dy >> 8;
    const int32_t dy2 = dy8 * dy8;                  // 16.16
    if (dy2 >= (E2_N - 1) * 64) continue;
    uint16_t* row = FB + y * FB_W;
    dirtyRow(y, ix0, ix1);
    int32_t dx = dx0;
    for (int x = ix0; x < ix1; x++, dx += stepX) {
      const int32_t dx8 = dx >> 8;
      const int32_t i = (dx8 * dx8 + dy2) >> 6;
      if (i >= E2_N) continue;
      const uint32_t w = E_LUT[i];
      if (!w) continue;
      const int al = (int)((aQ * w + 32768) >> 16);
      if (al > 0) row[x] = sw16(blend565(sw16(row[x]), col, al));
    }
  }
}

// The float half of drawing a bubble, done once a frame in bubblesStep()
// instead of once per band.
static void placeBubble(Bubble& b) {
  const int32_t u = climbOf(b);
  // it swells as it climbs: r0 (1 + 0.42u)
  const int32_t r = b.r0 + (int32_t)(((int64_t)b.r0 * ((u * 27525) >> 16)) >> 16);
  // The fan and the spiral both open out with the climb, and the whole column
  // leans on the tank's current. u*u rather than u: the plume leaves the sand
  // as a narrow stalk and only spreads properly in the upper half.
  const int32_t u2 = (int32_t)(((int64_t)u * u) >> 16);
  const uint32_t ph = b.wobP + (uint32_t)(((int64_t)b.y * b.wobK) >> 16);
  int32_t wob = (int32_t)(((int64_t)isinQ(ph) * b.wobA) >> 15);
  wob = (int32_t)(((int64_t)wob * (16384 + ((3 * u) >> 2))) >> 16);   // (0.25 + 0.75u)
  const int32_t x = b.x0 + (int32_t)(((int64_t)b.fan * u2) >> 16) + wob
                  + (int32_t)(((int64_t)gLean * u2) >> 16);
  b.cxq = (int16_t)((x + 2048) >> 12);           // 1/16 px
  b.cyq = (int16_t)((b.y + 2048) >> 12);
  int rq = (r + 2048) >> 12;
  if (rq > R_Q_MAX) rq = R_Q_MAX;
  b.rq = (uint8_t)rq;
  const int ext = rq + BQ;
  b.ylo = (int16_t)((b.cyq - ext) >> 4);
  b.yhi = (int16_t)((b.cyq + ext + 15) >> 4);
  b.pip = r >= 62259;                            // 0.95 px
  b.hx = (int16_t)((x - ((r * 22282) >> 16) + 32768) >> 16);     // x - 0.34r
  b.hy = (int16_t)((b.y - ((r * 26214) >> 16) + 32768) >> 16);   // y - 0.40r
}

static inline void drawBubbleQ(const Bubble& b, uint16_t col, uint16_t hi,
                               int y0, int y1) {
  const int cxq = b.cxq, cyq = b.cyq;
  const int ext = b.rq + BQ;
  int ix0 = (cxq - ext) >> 4, ix1 = (cxq + ext + 15) >> 4;
  int iy0 = b.ylo, iy1 = b.yhi;
  if (ix0 < 0) ix0 = 0;
  if (ix1 > SCR_W) ix1 = SCR_W;
  if (iy0 < y0) iy0 = y0;
  if (iy1 > y1) iy1 = y1;
  const uint8_t* T = BUB_AL[b.rq];
  for (int y = iy0; y < iy1; y++) {
    const int dy = y * BQ + BQ / 2 - cyq;
    const int dy2 = dy * dy;
    uint16_t* p = FB + y * FB_W;
    dirtyRow(y, ix0, ix1);
    for (int x = ix0; x < ix1; x++) {
      const int dx = x * BQ + BQ / 2 - cxq;
      const int d2 = dx * dx + dy2;
      if (d2 >= D2_MAX) continue;
      const int al = T[D_LUT[d2 >> 2]];
      if (al > 0) p[x] = sw16(blend565(sw16(p[x]), col, al));
    }
  }
  if (b.pip && b.hy >= y0 && b.hy < y1) px_blend(b.hx, b.hy, hi, 19);
}

void bubblesDraw(int y0, int y1) {
  // No lighting pass on this build: the tank's light is full on everywhere.
  static const uint16_t col = rgb565(202, 236, 255);
  static const uint16_t hi  = rgb565(250, 255, 255);
  for (int i = 0; i < MAX_BUB; i++) {
    const Bubble& b = bub[i];
    if (!b.live || b.yhi <= y0 || b.ylo >= y1) continue;
    drawBubbleQ(b, col, hi, y0, y1);
  }

  if (SURF_Y + 8 < y0 || SURF_Y - 8 >= y1) return;
  const uint16_t pc = rgb565(226, 246, 255);
  for (int i = 0; i < MAX_POP; i++)
    if (pop[i].live) drawPop(pop[i], pc, y0, y1);
}

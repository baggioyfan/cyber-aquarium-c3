#pragma GCC optimize("O3")
#include "scenery.h"
#include "gfx.h"
#include "fastmath.h"

// ---------------------------------------------------------------------------
// Three objects on the bed. Everything is drawn at real size and clipped both
// by the prism mask and by the band the caller is refreshing, so a partial
// refresh (the pusher takes the panel a band at a time) costs a partial draw.
//
// Shapes are the cheap kind: a rock is stacked half-ellipses, a coral is a
// spine with four branches, an anemone is a tapered column with nine tentacles
// stepped in small segments. No sprite, no allocation, nothing to keep in RAM.
// ---------------------------------------------------------------------------

namespace {

const int MASK = 10;                    // prism rim: nothing is lit outside it
const int BED = FB_H - 11;              // where the rock sits

// The bed's own greens are 70..96 with tips at 110..135. These are a stop or
// two under that: they have to be found by the eye, not to compete with it.
const uint16_t C_ROCK_D  = rgb565( 20,  28,  40);
const uint16_t C_ROCK_M  = rgb565( 34,  48,  66);
const uint16_t C_ROCK_L  = rgb565( 48,  66,  88);
const uint16_t C_CORAL   = rgb565(146,  62,  94);
const uint16_t C_CORAL_L = rgb565(190,  94, 128);
const uint16_t C_AN_COL  = rgb565(140,  74, 104);
const uint16_t C_AN_RIM  = rgb565(182, 112, 152);
const uint16_t C_AN_TEN  = rgb565(214, 140, 190);
const uint16_t C_AN_TIP  = rgb565(250, 214, 240);

// The two anemones sit either side of the middle, the rock and its coral to
// the left. Even thirds, so nothing crowds the glass.
const int AN_X[2] = { 122, 208 };
const int AN_W    = 24;                 // foot width
const int RC_X    = 54;                 // rock centre
const int RC_RX   = 20, RC_RY = 14;
const int CO_H    = 30;                 // coral height above the rock

// What a clownfish in the crown looks like from here: where it is, and how
// much of the fan should care. Set once a frame by sceneryLure(), read by
// every anemone drawn in that frame. Single core, so a plain global is enough.
float sLureX = 0.0f, sLureY = 0.0f, sLureS = 0.0f;

// Direct store, no dirty mark: this is backdrop, and the caller has already
// marked every row of the band as stale.
inline void put(int x, int y, uint16_t c, int y0, int y1) {
  if ((unsigned)x >= (unsigned)(FB_W - MASK) || x < MASK) return;
  if (y < y0 || y >= y1) return;
  FB[y * FB_W + x] = sw16(c);
}

// 2 px thick: a 1 px line on 240 with a prism behind it disappears into the
// black at the first reflection.
void seg(int x0, int y0, int x1, int y1, uint16_t c, int b0, int b1) {
  int dx = x1 - x0, dy = y1 - y0;
  int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
  int n = ax > ay ? ax : ay;
  if (n == 0) { put(x0, y0, c, b0, b1); return; }
  for (int i = 0; i <= n; i++) {
    const int x = x0 + dx * i / n, y = y0 + dy * i / n;
    put(x, y, c, b0, b1);
    put(x + 1, y, c, b0, b1);
  }
}

// Half an ellipse, flat side down: the only shape a rock needs.
void blob(int cx, int cy, int rx, int ry, uint16_t c, int b0, int b1) {
  for (int y = cy - ry; y <= cy; y++) {
    const float t = (float)(y - cy) / (float)ry;
    const float k = 1.0f - t * t;
    if (k <= 0.0f) continue;
    const int n = (int)((float)rx * sqrtf(k) + 0.5f);
    for (int x = cx - n; x <= cx + n; x++) put(x, y, c, b0, b1);
  }
}

// A rock, three lumps: a big one, a shoulder to its left, a chip on top. The
// left one is drawn last so its lit face overlaps the big one.
void rock(int b0, int b1) {
  blob(RC_X, BED, RC_RX, RC_RY, C_ROCK_M, b0, b1);
  blob(RC_X - RC_RX + 5, BED, 9, 8, C_ROCK_L, b0, b1);
  blob(RC_X + 4, BED - RC_RY + 1, 7, 5, C_ROCK_L, b0, b1);
  blob(RC_X + RC_RX - 4, BED, 7, 6, C_ROCK_D, b0, b1);
  // the shadow line where the body meets the sand
  for (int x = RC_X - RC_RX + 3; x < RC_X + RC_RX - 3; x++)
    put(x, BED, C_ROCK_D, b0, b1);
}

// A branching coral standing on the rock. Four branches off a slightly curved
// spine, each ending in one short fork - that is enough to read as coral at
// this size, and the alternative (a fan, a brain) turns into a smudge.
void coral(float t, int b0, int b1) {
  const int bx = RC_X - 2, by = BED - RC_RY + 3;
  const float sway = 0.7f * fsin(t * 0.7f);
  seg(bx, by, bx + 2 + (int)sway, by - CO_H, C_CORAL, b0, b1);

  // (height fraction, direction, length)
  static const int8_t BR[4][3] = {
    { 30, -1, 12 }, { 48,  1, 13 }, { 66, -1, 10 }, { 82,  1,  9 },
  };
  for (int i = 0; i < 4; i++) {
    const int fy = CO_H * BR[i][0] / 100;
    const int sx = bx + (2 * BR[i][0]) / 100, sy = by - fy;
    const int len = BR[i][2], dir = BR[i][1];
    const int ex = sx + dir * len, ey = sy - len * 4 / 5;
    seg(sx, sy, ex, ey, C_CORAL, b0, b1);
    // a brighter tip fork, the one thing that catches a reflection and reads
    // as a growing edge
    seg(ex, ey, ex + dir * 3, ey - 4, C_CORAL_L, b0, b1);
    seg(ex, ey, ex - dir * 1, ey - 5, C_CORAL_L, b0, b1);
  }
}

// An anemone: a column that widens to the foot, a lit rim, nine tentacles. The
// tentacles are stepped in ten short segments rather than the three long ones
// the 320-wide original uses, because a 5 px jump on a 240 panel shows as a
// kink and seven kinked lines read as a garden fork.
void anemone(int cx, float t, int b0, int b1) {
  const int w = AN_W;
  const int colH = w * 38 / 100;        // 9 px
  const int topW = w * 92 / 100;        // the column narrows as it rises

  for (int y = BED; y >= BED - colH; y--) {
    const int f = BED - y;                       // 0 at the foot
    const int n = w / 2 - (w - topW) * f / (2 * colH);
    for (int x = cx - n; x <= cx + n; x++) put(x, y, C_AN_COL, b0, b1);
    // the foot is in shadow, the last row of the column is nearly black
    if (y == BED) {
      for (int x = cx - n; x <= cx + n; x++) put(x, y, C_ROCK_D, b0, b1);
    }
  }
  // the oral disc: the rim the tentacles come out of, a touch brighter
  const int ry = BED - colH;
  for (int x = cx - topW / 2 + 1; x <= cx + topW / 2 - 1; x++)
    put(x, ry, C_AN_RIM, b0, b1);
  for (int x = cx - topW / 2 + 3; x <= cx + topW / 2 - 3; x++)
    put(x, ry - 1, C_AN_RIM, b0, b1);

  // Nine tentacles, stepped in ten short segments. Six long ones read as a
  // comb and thirteen short ones fuse into one pink lump: nine is the number
  // where the gaps survive at this size.
  //
  // A clownfish sitting in the crown is the one thing these tentacles react to:
  // `pull` leans the fan towards it sideways, `excite` straightens and livens
  // it - the fan closing round the fish is the whole read, and it costs one
  // distance per anemone per frame.
  float pull = 0.0f, excite = 0.0f;
  if (sLureS > 0.0f) {
    const float lx = sLureX - (float)cx;
    const float ly = sLureY - (float)ry;          // negative: the fish is above
    const float d2 = lx * lx + ly * ly;
    const float reach = 34.0f;
    if (d2 < reach * reach) {
      excite = sLureS * (1.0f - sqrtf(d2) * (1.0f / reach));
      pull = (lx / 12.0f < -1.0f) ? -1.0f : (lx / 12.0f > 1.0f ? 1.0f : lx / 12.0f);
      pull *= excite;
    }
  }
  const int N = 9;
  const int steps = 10;
  const float L = (float)w * 0.88f;
  for (int i = 0; i < N; i++) {
    const float u = ((float)i + 0.5f) / (float)N;
    float x = (float)cx - (float)topW * 0.46f + u * (float)topW * 0.92f;
    float y = (float)(ry - 1);
    // the outermost lean at the root, taken in as the fan closes round a fish
    const float a0 = (u - 0.5f) * 0.85f * (1.0f - 0.45f * excite);
    for (int j = 0; j < steps; j++) {
      const float f = ((float)j + 1.0f) / (float)steps;
      // near vertical at the root, opening out with height, plus a wave that
      // grows towards the tip so the whole fan breathes - and, when a fish is
      // in it, the wave runs harder and the tips lean its way
      const float ang = a0 * (0.35f + 1.05f * f)
                      + 0.34f * (1.0f + 0.9f * excite)
                          * fsin(t + (float)i * 0.9f + f * 2.6f) * f
                      + pull * 0.55f * f;
      const float nx = x + fsin(ang) * (L / (float)steps);
      const float ny = y - fcos(ang) * (L / (float)steps);
      seg((int)x, (int)y, (int)(nx + 0.5f), (int)(ny + 0.5f), C_AN_TEN, b0, b1);
      x = nx; y = ny;
    }
    put((int)(x + 0.5f), (int)(y + 0.5f), C_AN_TIP, b0, b1);
    put((int)(x + 0.5f) + 1, (int)(y + 0.5f), C_AN_TIP, b0, b1);
  }
}

}  // namespace

void sceneryDraw(int y0, int y1) {
  // one clock for the tentacles and the coral; nothing here needs to know how
  // long the last frame was
  const float t = (float)millis() * 0.0018f;

  rock(y0, y1);
  coral(t, y0, y1);
  for (int i = 0; i < 2; i++) anemone(AN_X[i], t * (1.0f + 0.17f * (float)i), y0, y1);
}

void sceneryLure(float x, float y, float s) {
  sLureX = x; sLureY = y; sLureS = s;
}

int sceneryAnemoneCount() { return 2; }

float sceneryAnemoneX(int i) { return (float)AN_X[i & 1]; }

// Where a clownfish settles: the rows its tentacles reach, less a little, so
// the fish sits in the crown with the tips over its belly rather than on top of
// the fan. Derived from the same numbers the drawing uses, so moving the
// anemone moves the fish with it.
float sceneryAnemoneY(int i) {
  (void)i;
  const int colH = AN_W * 38 / 100;
  const float L = (float)AN_W * 0.88f;
  return (float)(BED - colH - (int)(L * 0.95f));
}

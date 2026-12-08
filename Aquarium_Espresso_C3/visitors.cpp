#include "visitors.h"
#include "visitor_art.h"
#include "gfx.h"
#include <math.h>

// A visitor, not a resident. It is not in the stocking list, it does not take
// one of the sixteen places, and most of the time it is simply not there: one
// turns up every few minutes, works the middle water, and drifts off. That is
// the whole reason the tank can hold something this big without getting
// crowded - the seahorse and the octopus are never on screen together, and
// neither is on screen for most of an hour.
//
// Neither goes through the strip renderer, for the same reason the clione does
// not: that renderer needs one axis from nose to tail with a wave travelling
// down it. A seahorse is vertical with a tail curled under it; an octopus has
// seven arms coming off one hub. Both are two baked frames blitted straight
// into the framebuffer.

enum : uint8_t { VK_NONE = 0, VK_SEAHORSE, VK_OCTOPUS };
enum : uint8_t { ST_OFF = 0, ST_ENTER, ST_STAY, ST_LEAVE };

struct Visitor {
  uint8_t kind;
  uint8_t state;
  float x, y;        // top-left of the sprite
  float dir;         // +1 faces +x
  float speed;
  float t;           // seconds in this state
  float dur;         // how long this state lasts
  float baseY;       // bob origin
  float bob;         // bob amplitude
  float clock;       // frame clock
  float jet;         // octopus: seconds of thrust left
  float jetT;        // octopus: seconds until the next thrust
};

static Visitor gV;
static float gWait = 10.0f;   // until the first attempt; then minutes apart

static inline float rndf(float a, float b) {
  return a + (b - a) * ((float)esp_random() / 4294967296.0f);
}

static inline int kindW(uint8_t k) { return k == VK_OCTOPUS ? OCTOPUS_W : SEAHORSE_W; }
static inline int kindH(uint8_t k) { return k == VK_OCTOPUS ? OCTOPUS_H : SEAHORSE_H; }

// The rim of the prism eats the outer 10 px, so that is the edge of the water
// as far as anything visible is concerned.
static const float EDGE = 10.0f;

static void spawn(bool oct) {
  // The seahorse keeps lower and moves less; the octopus works a taller band
  // and can dart. Both get the middle water, clear of the surface and of the
  // planting, so neither reads as stuck to anything.
  gV.kind = oct ? VK_OCTOPUS : VK_SEAHORSE;
  gV.state = ST_ENTER;
  gV.dir = rndf(0.0f, 1.0f) < 0.5f ? 1.0f : -1.0f;
  gV.x = gV.dir > 0.0f ? -(float)kindW(gV.kind) - 2.0f : (float)FB_W + 2.0f;
  gV.baseY = oct ? rndf(96.0f, 152.0f) : rndf(116.0f, 148.0f);
  gV.y = gV.baseY;
  gV.speed = oct ? rndf(7.0f, 9.5f) : rndf(4.5f, 6.0f);
  gV.bob = oct ? 5.0f : 7.0f;
  gV.t = 0.0f;
  // far enough in that it is fully on screen before it starts working the water
  gV.dur = ((float)kindW(gV.kind) + 30.0f) / gV.speed;
  gV.clock = 0.0f;
  gV.jet = 0.0f;
  gV.jetT = rndf(4.0f, 9.0f);
}

void visitorsInit() {
  gV.kind = VK_NONE;
  gV.state = ST_OFF;
  gV.t = 0.0f;
}

const char* visitorName() {
  return gV.kind == VK_OCTOPUS ? "octopus"
       : gV.kind == VK_SEAHORSE ? "seahorse" : "-";
}

int visitorState() { return (int)gV.state; }
void visitorsSummon(int which) {
  if (which < 0) {
    gV.kind = VK_NONE;
    gV.state = ST_OFF;
    gV.t = 0.0f;
    gWait = rndf(90.0f, 240.0f);
    return;
  }
  spawn(which == 2 ? true : which == 1 ? false : rndf(0.0f, 1.0f) < 0.45f);
}
float visitorWait() { return gWait; }

void visitorsStep(float dt) {
  const int W = kindW(gV.kind);

  if (gV.state == ST_OFF) {
    gWait -= dt;
    if (gWait <= 0.0f) spawn(rndf(0.0f, 1.0f) < 0.45f);
    return;
  }

  gV.t += dt;
  gV.clock += dt;

  switch (gV.state) {
    case ST_ENTER:
      gV.x += gV.dir * gV.speed * dt;
      if (gV.t >= gV.dur) {
        gV.state = ST_STAY;
        gV.t = 0.0f;
        gV.dur = rndf(45.0f, 110.0f);
        // stay inside the water before it starts wandering
        if (gV.x < EDGE) gV.x = EDGE;
        if (gV.x > FB_W - EDGE - W) gV.x = FB_W - EDGE - W;
      }
      break;

    case ST_STAY: {
      // The octopus does not cruise, it jets and then coasts: a burst of speed
      // every several seconds, which is also what makes the arms snap.
      float v = gV.speed;
      if (gV.kind == VK_OCTOPUS) {
        if (gV.jet > 0.0f) {
          gV.jet -= dt;
          v *= 3.2f;
        } else {
          gV.jetT -= dt;
          if (gV.jetT <= 0.0f) {
            gV.jet = 0.55f;
            gV.jetT = rndf(4.5f, 10.0f);
          }
        }
      }
      gV.x += gV.dir * v * dt;

      // turn at the glass rather than pushing through it
      if (gV.x < EDGE) { gV.x = EDGE; gV.dir = 1.0f; }
      if (gV.x > FB_W - EDGE - W) { gV.x = FB_W - EDGE - W; gV.dir = -1.0f; }

      if (gV.t >= gV.dur) {
        gV.state = ST_LEAVE;
        gV.t = 0.0f;
        // leave by the near edge, not by swimming back across the whole tank
        gV.dir = (gV.x + W * 0.5f < FB_W * 0.5f) ? -1.0f : 1.0f;
      }
      break;
    }

    case ST_LEAVE:
      gV.x += gV.dir * gV.speed * dt;
      if (gV.x < -(float)W - 4.0f || gV.x > (float)FB_W + 4.0f) {
        gV.kind = VK_NONE;
        gV.state = ST_OFF;
        gV.t = 0.0f;
        gWait = rndf(90.0f, 240.0f);
        return;
      }
      break;
  }

  // the vertical drift, continuous in every state so it never snaps
  gV.y = gV.baseY + gV.bob * sinf(gV.clock * 0.55f);
  if (gV.y < 40.0f) gV.y = 40.0f;
  if (gV.y > (float)FB_H - 40.0f) gV.y = (float)FB_H - 40.0f;
}

void visitorsDraw() {
  if (gV.state == ST_OFF) return;

  const int W = kindW(gV.kind);
  const int H = kindH(gV.kind);
  const int ox = (int)lroundf(gV.x);
  const int oy = (int)lroundf(gV.y);
  if (ox >= FB_W || oy >= FB_H || ox + W <= 0 || oy + H <= 0) return;

  // The seahorse's dorsal fin is the fastest thing on either animal; the
  // octopus's arms lag, and snap when it jets.
  int fr;
  if (gV.kind == VK_SEAHORSE) {
    fr = ((int)(gV.clock * 7.0f)) & 1;
  } else {
    fr = ((int)(gV.clock * (gV.jet > 0.0f ? 5.0f : 2.0f))) & 1;
  }

  const RGBA8* spr = (gV.kind == VK_OCTOPUS) ? OCTOPUS_ART[fr] : SEAHORSE_ART[fr];
  const bool flip = gV.dir < 0.0f;

  for (int j = 0; j < H; j++) {
    const int py = oy + j;
    if ((unsigned)py >= (unsigned)FB_H) continue;
    const RGBA8* row = spr + j * W;
    for (int k = 0; k < W; k++) {
      const int px = ox + k;
      if ((unsigned)px >= (unsigned)FB_W) continue;
      const RGBA8& p = row[flip ? (W - 1 - k) : k];
      if (p.a <= 3) continue;
      const int a = (p.a * 32 + 127) / 255;
      if (a <= 0) continue;
      const uint16_t c = (uint16_t)(((p.r >> 3) << 11) | ((p.g >> 2) << 5) | (p.b >> 3));
      px_blend(px, py, c, a);
    }
  }
}

#include "visitors.h"
#include "visitor_art.h"
#include "gfx.h"
#include "fastmath.h"
#include <math.h>

// A visitor, not a resident. It is not in the stocking list, it does not take
// one of the sixteen places, and most of the time it is simply not there: one
// turns up every few minutes, works the middle water, and drifts off. That is
// the whole reason the tank can hold something this big without getting
// crowded - no two visitors are ever on screen together, and none of them is on
// screen for most of an hour.
//
// Two of them are bitmaps. The seahorse and the octopus are vertical and
// radial, so the strip renderer (which wants one axis from nose to tail with a
// wave down it) cannot draw them; they are two baked frames each, blitted
// straight into the framebuffer. The jellyfish is not a bitmap at all: its bell
// is one closed curve whose width and height move with a single phase, and
// baking that into frames would cost flash to lose the smoothness. It is drawn
// procedurally, a row at a time, in translucent colour.

enum : uint8_t { VK_NONE = 0, VK_SEAHORSE, VK_OCTOPUS, VK_JELLY };
enum : uint8_t { ST_OFF = 0, ST_ENTER, ST_STAY, ST_LEAVE };

struct Visitor {
  uint8_t kind;
  uint8_t state;
  float x, y;        // top-left of the sprite (jellyfish: of its bounding box)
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

// The jellyfish's bounding box. Nothing else here is 22 px wide and 24 tall.
static const int JELLY_W = 22, JELLY_H = 24;

static inline float rndf(float a, float b) {
  return a + (b - a) * ((float)esp_random() / 4294967296.0f);
}

static inline int kindW(uint8_t k) {
  return k == VK_OCTOPUS ? OCTOPUS_W : k == VK_JELLY ? JELLY_W : SEAHORSE_W;
}
static inline int kindH(uint8_t k) {
  return k == VK_OCTOPUS ? OCTOPUS_H : k == VK_JELLY ? JELLY_H : SEAHORSE_H;
}

// The rim of the prism eats the outer 10 px, so that is the edge of the water
// as far as anything visible is concerned.
static const float EDGE = 10.0f;

// ---------------------------------------------------------------------------
// The jellyfish, drawn. Half-transparent on a black tank is a narrow band: too
// faint and it is a smudge, too solid and it stops reading as jelly. The bell
// runs at 11..20 of 32, the arms at 8: a bell you can see the black through,
// with arms that are barely there.
static const uint16_t C_JELLY = rgb565(244, 190, 232);
static const uint16_t C_JELLY_EDGE = rgb565(252, 232, 248);

static void drawJelly(int ox, int oy, float clock) {
  // One phase drives the whole animal: the bell narrows and rises as it
  // contracts, widens and sinks as it relaxes. The thrust the eye reads comes
  // from that, not from the x motion.
  const float pulse = sinf(clock * 2.6f);
  const float bw = 9.7f * (1.0f + 0.10f * pulse);     // bell half-width
  const float bh = 10.4f * (1.0f - 0.13f * pulse);    // bell height

  const int cx = ox + JELLY_W / 2;
  const int top = oy;
  const int bot = top + (int)(bh + 0.5f);

  // The bell. Aurelia is a disc, not a mushroom: wide, shallow, and flat on
  // the crown. The floor of 3 px on n is what makes the crown flat - a pure
  // ellipse collapses to a one-pixel spike up there, which at four times life
  // size is a triangle, not a jellyfish.
  for (int y = 0; y <= (int)bh; y++) {
    const float f = (float)y / bh;
    const float k = sqrtf(1.0f - (1.0f - f) * (1.0f - f) * 0.94f);
    int n = (int)(bw * k + 0.5f);
    if (n < 3) n = 3;
    for (int x = -n; x <= n; x++) {
      const bool rim = (x <= -n + 1 || x >= n - 1);
      px_blend(cx + x, top + y, C_JELLY, rim ? 22 : 15 - 5 * y / (int)(bh + 1));
    }
  }
  // a scalloped rim: three lobes, which is the detail that says jellyfish and
  // not lampshade. The tentacles hang off this line, not off a flat edge.
  {
    int n = (int)(bw * 0.98f + 0.5f);
    if (n < 3) n = 3;
    for (int x = -n; x <= n; x++) {
      const int dy = (int)(1.4f * fcos((float)x * 0.52f) + 0.5f);
      px_blend(cx + x, bot + dy, C_JELLY_EDGE, 21);
      px_blend(cx + x, bot + dy - 1, C_JELLY_EDGE, 14);
    }
  }

  // the fringe: five short tentacles off the rim, each with its own phase
  for (int i = 0; i < 5; i++) {
    const float u = ((float)i + 0.5f) / 5.0f;
    const int x0 = cx - (int)(bw * 0.88f) + (int)(u * bw * 1.76f);
    const int len = 4 + (i * 4) % 3;
    for (int k = 1; k <= len; k++) {
      const int xx = x0 + (int)(1.3f * sinf(clock * 2.1f + (float)i * 1.3f
                                            + (float)k * 0.55f));
      px_blend(xx, bot + k, C_JELLY, 11);
    }
  }

  // three oral arms, longer and fainter, trailing behind the pulse
  for (int i = 0; i < 3; i++) {
    float x = (float)cx - 2.6f + ((float)i + 0.5f) / 3.0f * 5.4f;
    float y = (float)bot;
    for (int k = 0; k < 11; k++) {
      x += sinf(clock * 1.5f + (float)i * 1.6f + (float)k * 0.40f) * 0.85f;
      y += 1.0f;
      px_blend((int)(x + 0.5f), (int)(y + 0.5f), C_JELLY, 9);
    }
  }
}

static void spawn(int kind) {
  if (kind <= 0) {
    // the octopus takes the biggest share, the jellyfish the smallest: it is
    // the one that should feel like an event when it does turn up
    const float r = rndf(0.0f, 1.0f);
    kind = r < 0.40f ? VK_OCTOPUS : r < 0.75f ? VK_SEAHORSE : VK_JELLY;
  }
  // The seahorse keeps lower and moves less; the octopus works a taller band
  // and can dart; the jellyfish comes up from the bottom water. All three get
  // the middle water, clear of the surface and of the planting, so none reads
  // as stuck to anything.
  gV.kind = (uint8_t)kind;
  gV.state = ST_ENTER;
  gV.dir = rndf(0.0f, 1.0f) < 0.5f ? 1.0f : -1.0f;
  gV.x = gV.dir > 0.0f ? -(float)kindW(gV.kind) - 2.0f : (float)FB_W + 2.0f;
  gV.baseY = kind == VK_OCTOPUS ? rndf(96.0f, 152.0f)
           : kind == VK_JELLY  ? rndf(150.0f, 174.0f)
           : rndf(116.0f, 148.0f);
  gV.y = gV.baseY;
  gV.speed = kind == VK_OCTOPUS ? rndf(7.0f, 9.5f)
           : kind == VK_JELLY  ? rndf(3.2f, 4.6f)
           : rndf(4.5f, 6.0f);
  gV.bob = kind == VK_OCTOPUS ? 5.0f : kind == VK_JELLY ? 2.2f : 7.0f;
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
       : gV.kind == VK_SEAHORSE ? "seahorse"
       : gV.kind == VK_JELLY ? "jellyfish" : "-";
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
  spawn(which);
}
float visitorWait() { return gWait; }

void visitorsStep(float dt) {
  const int W = kindW(gV.kind);

  if (gV.state == ST_OFF) {
    gWait -= dt;
    if (gWait <= 0.0f) spawn(0);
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
      } else if (gV.kind == VK_JELLY) {
        // it does not cruise either, it rises: the bell lifts it a little on
        // every contraction, and it drifts up through the middle water until
        // it is near the top, where it turns and works its way across
        const float lift = 0.8f + 1.5f * fmaxf(0.0f, sinf(gV.clock * 2.6f));
        gV.baseY -= lift * dt;
        if (gV.baseY < 62.0f) gV.baseY = 62.0f;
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

  if (gV.kind == VK_JELLY) {
    drawJelly(ox, oy, gV.clock);
    return;
  }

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

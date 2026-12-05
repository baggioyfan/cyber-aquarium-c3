#pragma GCC optimize("O3")
#include "gfx.h"

// Statically allocated: the C3's heap comes up fragmented into a largest
// contiguous block of only ~155KB (measured at the top of setup), which a
// 153,600-byte runtime malloc loses by 2KB once the SPI driver and LGFX have
// taken their share. A .bss array is placed by the linker, so it always fits.
static uint16_t fbMem[FB_W * FB_H] __attribute__((aligned(8)));
uint16_t* FB = fbMem;
const uint16_t* BGPIC = nullptr;

int16_t gDirtyLo[FB_H], gDirtyHi[FB_H];

void fbDirtyAll() {
  for (int y = 0; y < FB_H; y++) { gDirtyLo[y] = 0; gDirtyHi[y] = FB_W; }
}

// The backdrop is the panel at rest: black. This build lives inside a
// beam-splitter cube, so there is no photo behind the fish - anything lit that
// is not the tank's own content shows up as a glowing slab in the glass. So
// this is a plain clear of the spans the last frame touched: no flash read, no
// 1MB binder of baked RGB565 in the image, and the dirty spans are reset as
// before. 0x0000 is black in RGB565 and survives the byte swap unchanged.
void IRAM_ATTR fbBackdrop(int y0, int y1) {
  for (int y = y0; y < y1; y++) {
    int lo = gDirtyLo[y], hi = gDirtyHi[y];
    gDirtyLo[y] = FB_W; gDirtyHi[y] = 0;
    if (hi <= lo) continue;
    if (hi > FB_W) hi = FB_W;
    memset(FB + (size_t)y * FB_W + lo, 0, (size_t)(hi - lo) * sizeof(uint16_t));
  }
}

int gDX0 = 0, gDY0 = 0, gDX1 = 0, gDY1 = 0;
int gClipY0[2] = { 0, 0 }, gClipY1[2] = { FB_H, FB_H };

// ---------------------------------------------------------------------------
// Anti-aliased polygon fill. Two sub-scanlines per pixel row, exact
// horizontal span coverage; that is enough to keep 12px fish and 1px fins from
// crawling, at a fraction of the cost of full supersampling.
//
// C3 build: integer throughout below the vertex setup. Vertices and edge
// slopes go to 16.16 once per call (one float divide per edge, where the old
// version divided per edge per sub-scanline), coverage is counted in 1/256 px,
// and the gradient and colour are stepped in fixed point along the row.
// ---------------------------------------------------------------------------
// One scratch row per core (the C3 only ever uses the first).
static uint16_t covRow2[2][FB_W];

void IRAM_ATTR fillPolyAA(const float* xs, const float* ys, int n, const PolyPaint& p) {
  if (n < 3) return;
  if (n > 16) n = 16;
  const int cid = xPortGetCoreID();
  uint16_t* const covRow = covRow2[cid];
  // vertices to 16.16 first; the box and the edge slopes are integer from here
  int32_t EX[16], EY[16], SL[16];
  for (int i = 0; i < n; i++) {
    EX[i] = (int32_t)(xs[i] * 65536.0f);
    EY[i] = (int32_t)(ys[i] * 65536.0f);
  }
  int32_t ymin = EY[0], ymax = EY[0], xmin = EX[0], xmax = EX[0];
  for (int i = 1; i < n; i++) {
    if (EY[i] < ymin) ymin = EY[i];
    if (EY[i] > ymax) ymax = EY[i];
    if (EX[i] < xmin) xmin = EX[i];
    if (EX[i] > xmax) xmax = EX[i];
  }
  int y0 = ymin >> 16, y1 = (ymax + 0xFFFF) >> 16;     // floor / ceil
  int x0 = xmin >> 16, x1 = (xmax + 0xFFFF) >> 16;
  if (y0 < gClipY0[cid]) y0 = gClipY0[cid];
  if (y1 > gClipY1[cid]) y1 = gClipY1[cid];
  if (x0 < 0) x0 = 0;
  if (x1 > FB_W) x1 = FB_W;
  if (y0 >= y1 || x0 >= x1) return;

  for (int i = 0; i < n; i++) {
    const int j = (i + 1 == n) ? 0 : i + 1;
    const int32_t dy = EY[j] - EY[i];
    if (dy == 0) { SL[i] = 0; continue; }
    int64_t sl = ((int64_t)(EX[j] - EX[i]) << 16) / dy;   // dx/dy, 16.16
    if (sl > 16000LL * 65536) sl = 16000LL * 65536;
    if (sl < -16000LL * 65536) sl = -16000LL * 65536;
    SL[i] = (int32_t)sl;
  }

  // gradient, colour and alpha in fixed point: t in 16.16 (0..1), alpha Q12
  float gdx = p.gx1 - p.gx0, gdy = p.gy1 - p.gy0;
  float glen2 = gdx * gdx + gdy * gdy;
  if (glen2 < 1e-9f) glen2 = 1e-9f;
  const float invGlen2 = 1.0f / glen2;
  const int32_t dtX = (int32_t)(gdx * invGlen2 * 65536.0f);
  const int32_t dtY = (int32_t)(gdy * invGlen2 * 65536.0f);
  int32_t tRow = (int32_t)(((x0 + 0.5f - p.gx0) * gdx + (y0 + 0.5f - p.gy0) * gdy)
                           * invGlen2 * 65536.0f);
  const int r0 = p.r0, g0 = p.g0, b0 = p.b0;
  const int dr = (int)p.r1 - r0, dg = (int)p.g1 - g0, db = (int)p.b1 - b0;
  const int32_t a0I = (int32_t)(p.a0 * 4096.0f + 0.5f);
  const int32_t daI = (int32_t)(p.a1 * 4096.0f + 0.5f) - a0I;
  const uint16_t flat = rgb565(r0, g0, b0);

  const int SUB = 2;
  const int COV_FULL = 256 * SUB;
  const int32_t xLo = x0 << 16, xHi = x1 << 16;
  int32_t cx[16];
  for (int y = y0; y < y1; y++, tRow += dtY) {
    for (int x = x0; x < x1; x++) covRow[x] = 0;
    bool any = false;
    for (int s = 0; s < SUB; s++) {
      const int32_t sy = (y << 16) + ((2 * s + 1) << 14);   // y + (s + 0.5) / 2
      int nc = 0;
      for (int i = 0; i < n && nc < 16; i++) {
        const int j = (i + 1 == n) ? 0 : i + 1;
        const int32_t ay = EY[i], by = EY[j];
        if (ay == by) continue;
        if ((sy >= ay && sy < by) || (sy >= by && sy < ay))
          cx[nc++] = EX[i] + (int32_t)(((int64_t)(sy - ay) * SL[i]) >> 16);
      }
      if (nc < 2) continue;
      for (int a = 1; a < nc; a++) {
        int32_t k = cx[a]; int b = a - 1;
        while (b >= 0 && cx[b] > k) { cx[b + 1] = cx[b]; b--; }
        cx[b + 1] = k;
      }
      for (int a = 0; a + 1 < nc; a += 2) {
        int32_t xa = cx[a], xb = cx[a + 1];
        if (xb <= xLo || xa >= xHi) continue;
        if (xa < xLo) xa = xLo;
        if (xb > xHi) xb = xHi;
        const int32_t a8 = xa >> 8, b8 = xb >> 8;     // 1/256 px
        if (b8 <= a8) continue;
        const int ia = a8 >> 8, ib = (b8 + 255) >> 8;
        any = true;
        if (ib - ia == 1) {
          covRow[ia] += (uint16_t)(b8 - a8);
        } else {
          covRow[ia] += (uint16_t)(((ia + 1) << 8) - a8);
          for (int x = ia + 1; x < ib - 1; x++) covRow[x] += 256;
          covRow[ib - 1] += (uint16_t)(b8 - ((ib - 1) << 8));
        }
      }
    }
    if (!any) continue;
    dirtyRow(y, x0, x1);
    uint16_t* const row = FB + y * FB_W;
    int32_t t = tRow;
    for (int x = x0; x < x1; x++, t += dtX) {
      int cov = covRow[x];
      if (cov <= 1) continue;                        // was cov <= 0.002
      if (cov > COV_FULL) cov = COV_FULL;
      int rr, gg, bb;
      int32_t aI;
      if (p.grad) {
        const int32_t tc = t < 0 ? 0 : (t > 65536 ? 65536 : t);
        rr = r0 + ((dr * tc) >> 16);
        gg = g0 + ((dg * tc) >> 16);
        bb = b0 + ((db * tc) >> 16);
        aI = a0I + (int32_t)(((int64_t)daI * tc) >> 16);
      } else {
        rr = r0; gg = g0; bb = b0; aI = a0I;
      }
      const uint32_t aa = (uint32_t)((aI * cov) >> 9);   // Q12, coverage applied
      if (aa <= 8) continue;                           // was aa <= 0.002
      if (p.additive) {
        const int ar = (int)(((uint32_t)rr * aa * 498u + 0x800000u) >> 24);
        const int ag = (int)(((uint32_t)gg * aa * 1012u + 0x800000u) >> 24);
        const int ab = (int)(((uint32_t)bb * aa * 498u + 0x800000u) >> 24);
        row[x] = sw16(add565(sw16(row[x]), ar, ag, ab));
      } else {
        int al = (int)((aa * 32 + 2048) >> 12);
        if (al > 32) al = 32;
        if (al > 0)
          row[x] = sw16(blend565(sw16(row[x]), p.grad ? rgb565(rr, gg, bb) : flat,
                                 (uint32_t)al));
      }
    }
  }
}

void fillRectAA(float x, float y, float w, float h, uint16_t c, float a) {
  if (w <= 0 || h <= 0 || a <= 0) return;
  const int cid = xPortGetCoreID();
  int ix0 = (int)(x + 4096.0f) - 4096, ix1 = 4096 - (int)(4096.0f - (x + w));
  int iy0 = (int)(y + 4096.0f) - 4096, iy1 = 4096 - (int)(4096.0f - (y + h));
  if (ix0 < 0) ix0 = 0;
  if (iy0 < gClipY0[cid]) iy0 = gClipY0[cid];
  if (ix1 > FB_W) ix1 = FB_W;
  if (iy1 > gClipY1[cid]) iy1 = gClipY1[cid];
  if (ix0 >= ix1 || iy0 >= iy1 || ix1 - ix0 > 32) return;
  // C3 build: the pixel's coverage is (column overlap) x (row overlap), so
  // each is worked out once, in 1/256 px, and the pixels are integer
  int cxq[32];
  const int32_t xa = (int32_t)(x * 256.0f), xb = (int32_t)((x + w) * 256.0f);
  const int32_t ya = (int32_t)(y * 256.0f), yb = (int32_t)((y + h) * 256.0f);
  for (int i = ix0; i < ix1; i++) {
    const int32_t l = xa > (i << 8) ? xa : (i << 8);
    const int32_t r = xb < ((i + 1) << 8) ? xb : ((i + 1) << 8);
    cxq[i - ix0] = r > l ? r - l : 0;
  }
  const int32_t aQ = (int32_t)(a * 32.0f * 256.0f);       // alpha x 32, 1/256
  for (int j = iy0; j < iy1; j++) {
    const int32_t t = ya > (j << 8) ? ya : (j << 8);
    const int32_t bt = yb < ((j + 1) << 8) ? yb : ((j + 1) << 8);
    const int32_t cy = bt - t;
    if (cy <= 0) continue;
    const int32_t ay = (aQ * cy) >> 8;                    // 1/256
    for (int i = ix0; i < ix1; i++) {
      const int cx = cxq[i - ix0];
      if (cx <= 0) continue;
      const int al = (int)((ay * cx + 32768) >> 16);
      if (al > 0) px_blend(i, j, c, al);
    }
  }
}

void lineAA(float x0, float y0, float x1, float y1, float w, uint16_t c, float a) {
  float dx = x1 - x0, dy = y1 - y0;
  float l = sqrtf(dx * dx + dy * dy);
  if (l < 1e-4f) return;
  float nx = -dy / l * w * 0.5f, ny = dx / l * w * 0.5f;
  float xs[4] = { x0 + nx, x1 + nx, x1 - nx, x0 - nx };
  float ys[4] = { y0 + ny, y1 + ny, y1 - ny, y0 - ny };
  PolyPaint p;
  p.r0 = (uint8_t)(((c >> 11) & 0x1F) * 255 / 31);
  p.g0 = (uint8_t)(((c >> 5) & 0x3F) * 255 / 63);
  p.b0 = (uint8_t)((c & 0x1F) * 255 / 31);
  p.a0 = a;
  fillPolyAA(xs, ys, 4, p);
}

void circleOutlineAA(float cx, float cy, float r, float lw, uint16_t c, float a) {
  float ro = r + lw * 0.5f;
  const int cid = xPortGetCoreID();
  int x0 = (int)floorf(cx - ro - 1), x1 = (int)ceilf(cx + ro + 1);
  int y0 = (int)floorf(cy - ro - 1), y1 = (int)ceilf(cy + ro + 1);
  if (x0 < 0) x0 = 0;
  if (y0 < gClipY0[cid]) y0 = gClipY0[cid];
  if (x1 > FB_W) x1 = FB_W;
  if (y1 > gClipY1[cid]) y1 = gClipY1[cid];
  const float half = lw * 0.5f;
  for (int y = y0; y < y1; y++) {
    for (int x = x0; x < x1; x++) {
      // 2x2 samples keep the 1-2px bubble rings from popping
      float cov = 0;
      for (int sy = 0; sy < 2; sy++) {
        for (int sx = 0; sx < 2; sx++) {
          float px = x + 0.25f + sx * 0.5f;
          float py = y + 0.25f + sy * 0.5f;
          float d = sqrtf((px - cx) * (px - cx) + (py - cy) * (py - cy));
          if (fabsf(d - r) <= half) cov += 0.25f;
        }
      }
      if (cov <= 0) continue;
      int al = (int)(a * cov * 32 + 0.5f);
      if (al > 0) px_blend(x, y, c, al);
    }
  }
}

// ---------------------------------------------------------------------------
// 3x5 glyphs: 0-9, 'c', 'm' - the depth rail is the only text in the tank
static const uint8_t GLYPH[12][5] = {
  { 0b111, 0b101, 0b101, 0b101, 0b111 }, // 0
  { 0b010, 0b110, 0b010, 0b010, 0b111 }, // 1
  { 0b111, 0b001, 0b111, 0b100, 0b111 }, // 2
  { 0b111, 0b001, 0b111, 0b001, 0b111 }, // 3
  { 0b101, 0b101, 0b111, 0b001, 0b001 }, // 4
  { 0b111, 0b100, 0b111, 0b001, 0b111 }, // 5
  { 0b111, 0b100, 0b111, 0b101, 0b111 }, // 6
  { 0b111, 0b001, 0b001, 0b010, 0b010 }, // 7
  { 0b111, 0b101, 0b111, 0b101, 0b111 }, // 8
  { 0b111, 0b101, 0b111, 0b001, 0b111 }, // 9
  { 0b000, 0b111, 0b100, 0b100, 0b111 }, // c
  { 0b000, 0b111, 0b111, 0b101, 0b101 }, // m
};

void fb_label(int x, int y, const char* s, uint16_t c, float a) {
  int al = (int)(a * 32 + 0.5f);
  if (al <= 0) return;
  for (const char* p = s; *p; p++) {
    int gi = -1;
    if (*p >= '0' && *p <= '9') gi = *p - '0';
    else if (*p == 'c') gi = 10;
    else if (*p == 'm') gi = 11;
    if (gi >= 0) {
      for (int r = 0; r < 5; r++)
        for (int b = 0; b < 3; b++)
          if (GLYPH[gi][r] & (1 << (2 - b))) px_blend(x + b, y + r, c, al);
    }
    x += 4;
  }
}


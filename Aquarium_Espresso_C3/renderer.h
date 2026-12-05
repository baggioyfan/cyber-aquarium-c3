#ifndef PIXAQ_RENDERER_H
#define PIXAQ_RENDERER_H
// ---------------------------------------------------------------------------
// renderer.h — bent-strip fish renderer + tank environment.
// ---------------------------------------------------------------------------
#include "sim.h"
#include "gfx.h"
#include "lgfx_setup.h"

// compose rows [y0,y1) of the frame into FB; with back = false the backdrop
// and the air line are taken as already done (renderBack)
void renderBand(const Sim& sim, int y0, int y1, bool back = true);

// rows [y0,y1): the backdrop put back where the last frame drew, and the
// bubbles over it - everything that goes behind the fish
void renderBack(int y0, int y1);

#endif // PIXAQ_RENDERER_H

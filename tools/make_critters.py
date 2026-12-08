#!/usr/bin/env python3
"""Bake the new tank critters into a header, and a contact sheet to look at.

The twelve fish in fish_art.cpp came from photo cut-outs that no longer exist
anywhere (the source mattes lived in app/ and are not in git). So these are
drawn instead: vector shapes painted at SUPERSAMPLE x and then box-filtered
down with alpha-weighted colour, which lands them in the same soft register as
the photo sprites at 24px - at this size those read as colour blobs with a
tail anyway, and the shapes matter far more than the pixels.

Two kinds come out of here:

  fish      three swimmers that go through the ordinary strip renderer, so they
            need head-at-+x art and a width divisible by BONES-1 = 4.
  bottom    a shrimp and a crab. Neither swims, so neither goes through the
            spine: each has a couple of frames of legs or claws and is blitted
            straight into the framebuffer, the same way the clione is.

Usage:  make_critters.py <out.h> <out.png>
"""
import sys

from PIL import Image, ImageDraw, ImageFont

SS = 10            # supersample, then box down
FISH = []          # (name, W, H, draw_fn)
BOTTOM = []        # (name, W, H, frames)


# ---------------------------------------------------------------- painting ---
def canvas(W, H):
    return Image.new("RGBA", (W * SS, H * SS), (0, 0, 0, 0))


def ell(base, W, H, cx, cy, rx, ry, col):
    l = Image.new("RGBA", base.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(l)
    d.ellipse([(cx - rx) * W * SS, (cy - ry) * H * SS,
               (cx + rx) * W * SS, (cy + ry) * H * SS], fill=col)
    return Image.alpha_composite(base, l)


def poly(base, W, H, pts, col):
    l = Image.new("RGBA", base.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(l)
    d.polygon([(x * W * SS, y * H * SS) for x, y in pts], fill=col)
    return Image.alpha_composite(base, l)


def stroke(base, W, H, pts, col, w):
    """w is in final sprite pixels; it is scaled to the supersampled canvas."""
    l = Image.new("RGBA", base.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(l)
    d.line([(x * W * SS, y * H * SS) for x, y in pts],
           fill=col, width=max(1, int(round(w * SS))), joint="curve")
    return Image.alpha_composite(base, l)


def dot(base, W, H, cx, cy, r, col):
    return ell(base, W, H, cx, cy, r, r * (H / W) * (W / H), col)


def box_down(img, W, H):
    """Area average with alpha-weighted colour, straight (not premultiplied)."""
    px = img.load()
    out = []
    for y in range(H):
        for x in range(W):
            rs = gs = bs = asum = 0
            for dy in range(SS):
                for dx in range(SS):
                    r, g, b, a = px[x * SS + dx, y * SS + dy]
                    if a == 0:
                        continue
                    rs += r * a
                    gs += g * a
                    bs += b * a
                    asum += a
            if asum == 0:
                out.append((0, 0, 0, 0))
            else:
                n = SS * SS
                out.append((rs // asum, gs // asum, bs // asum, asum // n))
    return out


# ------------------------------------------------------------------ shapes ---
def clownfish(W, H):
    """Amphiprion ocellaris. The white bars are the whole point: they are what
    makes it legible at 24px, where an all-orange fish would just be the platy.
    Two bars, not three - at this width a third one eats the body and the thing
    reads as a barcode."""
    im = canvas(W, H)
    im = poly(im, W, H, [(0.24, 0.50), (0.06, 0.12), (0.02, 0.50), (0.06, 0.88)],
              (26, 12, 8, 255))
    im = poly(im, W, H, [(0.23, 0.50), (0.07, 0.17), (0.04, 0.50), (0.07, 0.83)],
              (240, 112, 28, 255))
    im = poly(im, W, H, [(0.28, 0.26), (0.62, 0.14), (0.48, 0.36)], (204, 74, 14, 255))
    im = ell(im, W, H, 0.52, 0.50, 0.29, 0.35, (255, 124, 32, 255))
    im = ell(im, W, H, 0.46, 0.32, 0.23, 0.10, (198, 64, 10, 110))
    im = ell(im, W, H, 0.56, 0.70, 0.20, 0.10, (255, 200, 134, 130))
    for u, lean, wide in ((0.42, 0.04, 0.05), (0.70, 0.02, 0.038)):
        im = poly(im, W, H, [(u - wide - 0.014, 0.17), (u + lean + wide + 0.014, 0.20),
                             (u + lean + wide + 0.010, 0.84), (u - wide - 0.018, 0.81)],
                  (18, 10, 8, 255))
        im = poly(im, W, H, [(u - wide, 0.19), (u + lean + wide, 0.22),
                             (u + lean + wide, 0.82), (u - wide, 0.79)],
                  (248, 248, 242, 255))
    im = ell(im, W, H, 0.60, 0.66, 0.10, 0.08, (255, 172, 96, 190))
    im = dot(im, W, H, 0.775, 0.41, 0.050, (12, 10, 12, 255))
    im = dot(im, W, H, 0.765, 0.40, 0.019, (255, 255, 255, 220))
    return im


def betta(W, H):
    """Betta splendens, male. Built around the tail: a body-shaped sprite would
    be another tetra, but that fan is unmistakable even at one pixel per fin ray."""
    im = canvas(W, H)
    im = poly(im, W, H, [(0.47, 0.50), (0.12, 0.02), (0.02, 0.28), (0.07, 0.50),
                         (0.02, 0.72), (0.12, 0.98)], (150, 18, 46, 235))
    im = poly(im, W, H, [(0.46, 0.50), (0.15, 0.10), (0.06, 0.31), (0.11, 0.50),
                         (0.06, 0.69), (0.15, 0.90)], (205, 40, 66, 220))
    for k in range(6):
        v = 0.10 + k * 0.16
        im = stroke(im, W, H, [(0.45, 0.50), (0.05 + 0.02 * abs(3 - k), v)],
                    (240, 120, 130, 120), 0.9)
    im = poly(im, W, H, [(0.52, 0.24), (0.36, 0.00), (0.70, 0.08)], (163, 24, 56, 225))
    im = poly(im, W, H, [(0.54, 0.76), (0.34, 1.00), (0.72, 0.92)], (163, 24, 56, 225))
    im = ell(im, W, H, 0.66, 0.50, 0.22, 0.29, (178, 26, 60, 255))
    im = ell(im, W, H, 0.66, 0.62, 0.17, 0.13, (232, 96, 112, 110))
    im = ell(im, W, H, 0.68, 0.36, 0.16, 0.09, (120, 12, 40, 130))
    im = dot(im, W, H, 0.80, 0.41, 0.050, (10, 6, 10, 255))
    im = dot(im, W, H, 0.79, 0.40, 0.018, (255, 250, 250, 230))
    return im


def gourami(W, H):
    """Trichopodus trichopterus, the blue colour form. The only cool-bodied
    thing in the tank besides the neon, which is why it earns a slot."""
    im = canvas(W, H)
    im = poly(im, W, H, [(0.26, 0.50), (0.06, 0.22), (0.02, 0.50), (0.06, 0.78)],
              (28, 74, 118, 240))
    im = poly(im, W, H, [(0.34, 0.20), (0.60, 0.12), (0.50, 0.30)], (40, 110, 160, 235))
    im = ell(im, W, H, 0.50, 0.50, 0.31, 0.32, (66, 150, 205, 255))
    im = ell(im, W, H, 0.48, 0.34, 0.26, 0.11, (24, 84, 138, 150))
    im = ell(im, W, H, 0.54, 0.64, 0.22, 0.11, (140, 205, 232, 120))
    for i in range(7):
        u = 0.28 + i * 0.075
        im = dot(im, W, H, u, 0.44 + 0.06 * (i % 2), 0.022, (196, 236, 250, 150))
        im = dot(im, W, H, u + 0.03, 0.60 - 0.04 * (i % 3), 0.018, (150, 214, 240, 120))
    im = stroke(im, W, H, [(0.60, 0.66), (0.66, 0.86), (0.62, 0.98)],
                (170, 225, 245, 200), 0.9)
    im = dot(im, W, H, 0.755, 0.42, 0.048, (14, 20, 28, 255))
    im = dot(im, W, H, 0.745, 0.41, 0.018, (255, 255, 255, 220))
    return im


def shrimp(W, H, phase):
    """Neocaridina davidi, the red form, standing on the planting. A shrimp is
    not a fish: no spine, a body that hangs in a C, and legs under it doing the
    work. So it is drawn side-on with the abdomen as one thick arc, and the
    animation is the legs, not a wave down the body."""
    im = canvas(W, H)
    # abdomen: one thick arc, tapering into the tail fan
    im = stroke(im, W, H, [(0.70, 0.40), (0.56, 0.44), (0.42, 0.52), (0.30, 0.62)],
                (198, 44, 36, 255), 3.4)
    im = stroke(im, W, H, [(0.70, 0.36), (0.56, 0.40), (0.42, 0.48), (0.32, 0.57)],
                (242, 122, 96, 165), 1.2)
    for k in range(3):
        u = 0.62 - k * 0.11
        im = stroke(im, W, H, [(u, 0.40 + 0.05 * k), (u - 0.02, 0.62 + 0.04 * k)],
                    (150, 28, 24, 110), 0.7)
    # carapace and head
    im = ell(im, W, H, 0.76, 0.42, 0.13, 0.25, (210, 50, 40, 255))
    im = ell(im, W, H, 0.76, 0.34, 0.11, 0.10, (248, 150, 120, 130))
    im = stroke(im, W, H, [(0.86, 0.34), (0.97, 0.20)], (236, 140, 120, 210), 0.9)
    im = stroke(im, W, H, [(0.87, 0.38), (0.99, 0.30)], (236, 140, 120, 170), 0.8)
    im = stroke(im, W, H, [(0.86, 0.42), (0.99, 0.44)], (236, 140, 120, 140), 0.7)
    # tail fan
    im = poly(im, W, H, [(0.32, 0.62), (0.16, 0.54), (0.14, 0.72), (0.30, 0.70)],
              (214, 56, 46, 240))
    im = poly(im, W, H, [(0.32, 0.64), (0.20, 0.60), (0.19, 0.74), (0.31, 0.72)],
              (246, 150, 124, 150))
    # legs: two phases, alternating pairs
    for k in range(4):
        u = 0.62 - k * 0.10
        v = 0.60 + 0.03 * k
        sw = 0.05 if (k + phase) % 2 == 0 else -0.03
        im = stroke(im, W, H, [(u, v), (u - 0.03 + sw, v + 0.30)],
                    (224, 76, 58, 215), 1.2)
    im = dot(im, W, H, 0.83, 0.38, 0.055, (12, 8, 8, 255))
    im = dot(im, W, H, 0.825, 0.375, 0.020, (255, 255, 255, 210))
    return im


def crab(W, H, phase):
    """A small red crab, seen from the front, so the two claws are symmetric and
    the thing reads as a crab rather than as a spider. It sidesteps, which is
    why the two frames are the claws going up and down."""
    im = canvas(W, H)
    for side in (-1, 1):
        for k in range(3):
            u = 0.50 + side * (0.10 + k * 0.10)
            v = 0.56
            lift = 0.05 if (k + phase) % 2 == 0 else 0.0
            im = stroke(im, W, H, [(u, v), (u + side * 0.06, v + 0.20 - lift),
                                   (u + side * 0.10, v + 0.34)],
                        (170, 36, 28, 235), 1.3)
    # claws, held out to the sides at shell height - up above the shell they
    # read as horns, which is what the first pass looked like
    for side in (-1, 1):
        cu = 0.50 + side * 0.38
        cv = 0.46 if phase == 0 else 0.39
        im = stroke(im, W, H, [(0.50 + side * 0.24, 0.48), (cu, cv + 0.06)],
                    (186, 42, 32, 245), 1.6)
        im = ell(im, W, H, cu, cv, 0.11, 0.13, (216, 60, 46, 255))
        im = poly(im, W, H, [(cu - side * 0.02, cv - 0.20),
                             (cu + side * 0.05, cv - 0.13),
                             (cu + side * 0.03, cv - 0.01)],
                  (240, 108, 78, 245))
        im = poly(im, W, H, [(cu + side * 0.02, cv + 0.02),
                             (cu - side * 0.03, cv + 0.12),
                             (cu + side * 0.04, cv + 0.14)],
                  (150, 30, 24, 220))
    # shell
    im = ell(im, W, H, 0.50, 0.48, 0.30, 0.23, (206, 52, 40, 255))
    im = ell(im, W, H, 0.50, 0.41, 0.25, 0.12, (238, 112, 80, 155))
    for u in (0.36, 0.50, 0.64):
        im = dot(im, W, H, u, 0.43, 0.030, (250, 170, 132, 140))
    im = stroke(im, W, H, [(0.30, 0.54), (0.70, 0.54)], (150, 30, 24, 120), 0.8)
    for u in (0.44, 0.56):
        im = stroke(im, W, H, [(u, 0.27), (u, 0.19)], (198, 46, 36, 240), 1.1)
        im = dot(im, W, H, u, 0.175, 0.045, (14, 10, 10, 255))
    return im


# -------------------------------------------------------------------- emit ---
# Two headers, not one: the fish are only ever used by rig.cpp and the walkers
# only by critters.cpp, and `static const ... PROGMEM` in a shared header would
# be a private copy per translation unit - about 5 KB of flash for nothing.
def emit_fish(path, fish):
    L = ["// Generated by tools/make_critters.py - do not edit.",
         "//",
         "// The three fish that were drawn rather than photographed, for the",
         "// strip renderer: head at +x, width divisible by BONES-1 = 4.",
         "#ifndef PIXAQ_CRITTER_FISH_ART_H",
         "#define PIXAQ_CRITTER_FISH_ART_H",
         "#include \"fish_art.h\"",
         ""]
    for name, W, H, px in fish:
        L.append("static const int %s_W = %d, %s_H = %d;" % (name, W, name, H))
    L.append("")
    for name, W, H, px in fish:
        L.append("static const RGBA8 %s_ART[%d] PROGMEM = {" % (name, W * H))
        for i in range(0, len(px), 12):
            L.append("  " + " ".join("{%3d,%3d,%3d,%3d}," % p for p in px[i:i + 12]))
        L.append("};")
        L.append("")
    L.append("#endif // PIXAQ_CRITTER_FISH_ART_H")
    open(path, "w").write("\n".join(L) + "\n")
    return len(L)


def emit_bottom(path, bottom):
    L = ["// Generated by tools/make_critters.py - do not edit.",
         "//",
         "// The two that walk the bed instead of swimming: a shrimp and a crab,",
         "// a couple of frames each, blitted straight to the framebuffer.",
         "#ifndef PIXAQ_CRITTER_ART_H",
         "#define PIXAQ_CRITTER_ART_H",
         "#include \"fish_art.h\"",
         ""]
    for name, W, H, frames in bottom:
        L.append("static const int %s_W = %d, %s_H = %d, %s_FRAMES = %d;"
                 % (name, W, name, H, name, len(frames)))
    L.append("")
    for name, W, H, frames in bottom:
        L.append("static const RGBA8 %s_ART[%d][%d] PROGMEM = {"
                 % (name, len(frames), W * H))
        for f in frames:
            L.append("  {")
            for i in range(0, len(f), 12):
                L.append("  " + " ".join("{%3d,%3d,%3d,%3d}," % p for p in f[i:i + 12]))
            L.append("  },")
        L.append("};")
        L.append("")
    L.append("#endif // PIXAQ_CRITTER_ART_H")
    open(path, "w").write("\n".join(L) + "\n")
    return len(L)


def sheet(path, fish, bottom, zoom=8):
    W, H = 1000, 400
    im = Image.new("RGB", (W, H), (0, 0, 0))
    d = ImageDraw.Draw(im)
    try:
        font = ImageFont.truetype("/System/Library/Fonts/Supplemental/Arial.ttf", 15)
        small = ImageFont.truetype("/System/Library/Fonts/Supplemental/Arial.ttf", 12)
    except Exception:
        font = small = ImageFont.load_default()
    d.text((28, 16), "cyber-aquarium-c3  -  drawn critters, on black", font=font,
           fill=(235, 235, 235))
    d.text((28, 38), "same 8x zoom as the fish sheet; sizes are the real sprite pixels",
           font=small, fill=(140, 140, 140))

    def paste(tile_x, tile_y, w, h, px, za, dy=0):
        img = Image.new("RGBA", (w, h))
        img.putdata([tuple(p) for p in px])
        img = img.resize((w * za, h * za), Image.NEAREST)
        im.paste(img, (tile_x + (228 - w * za) // 2, tile_y + dy), img)
        return img

    def frame(col, ya, w, h, px, label, sub):
        x0 = 28 + col * 244
        d.rectangle([x0, ya, x0 + 228, ya + 150], outline=(44, 44, 44))
        d.text((x0 + 8, ya + 8), sub, font=small, fill=(120, 120, 120))
        paste(x0, ya, w, h, px, zoom, 22)
        d.text((x0 + 74, ya + 128), label, font=small, fill=(225, 225, 225))

    for i, (name, w, h, px) in enumerate(fish):
        frame(i, 62, w, h, px, name.replace("_", " "), "%dx%d px" % (w, h))
    for i, (name, w, h, frames) in enumerate(bottom):
        frame(i, 232, w, h, frames[0], name.replace("_", " "),
              "%dx%d px, %d frames" % (w, h, len(frames)))
    x0 = 28 + 2 * 244
    d.rectangle([x0, 232, x0 + 228, 382], outline=(44, 44, 44))
    d.text((x0 + 8, 240), "walk cycle, 5x", font=small, fill=(120, 120, 120))
    for j, (name, w, h, frames) in enumerate(bottom):
        for k, fr in enumerate(frames):
            img = Image.new("RGBA", (w, h))
            img.putdata([tuple(p) for p in fr])
            img = img.resize((w * 5, h * 5), Image.NEAREST)
            im.paste(img, (x0 + 12 + k * 100, 258 + j * 62), img)
    im.save(path)


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    fish = []
    fish.append(("CLOWN", 24, 13, box_down(clownfish(24, 13), 24, 13)))
    fish.append(("BETTA", 28, 14, box_down(betta(28, 14), 28, 14)))
    fish.append(("GOURAMI", 24, 12, box_down(gourami(24, 12), 24, 12)))
    bottom = []
    bottom.append(("SHRIMP", 20, 11,
                   [box_down(shrimp(20, 11, 0), 20, 11),
                    box_down(shrimp(20, 11, 1), 20, 11)]))
    bottom.append(("CRAB", 18, 11,
                   [box_down(crab(18, 11, 0), 18, 11),
                    box_down(crab(18, 11, 1), 18, 11)]))
    nb = emit_bottom(sys.argv[1], bottom)
    nf = emit_fish(sys.argv[2], fish)
    sheet(sys.argv[3], fish, bottom)
    ram = sum(W * H for _, W, H, _ in fish)
    print("wrote %s (%d lines), %s (%d lines) and %s"
          % (sys.argv[1], nb, sys.argv[2], nf, sys.argv[3]))
    print("fish art %d px -> %.1f KB more sprite RAM" % (ram, ram * 4 / 1024.0))


if __name__ == "__main__":
    main()

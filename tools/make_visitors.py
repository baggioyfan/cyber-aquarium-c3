#!/usr/bin/env python3
"""Bake the two rare visitors - a seahorse and an octopus - and a contact sheet.

Neither can go through the strip renderer. The spine renderer assumes a fish:
one axis from nose to tail, a wave travelling down it, a caudal fin at the far
end. A seahorse is vertical with a coiled tail and a dorsal fin that buzzes; an
octopus has eight arms coming off one hub. Forcing either into the spine gives a
fish lying on its side wearing a costume.

So both are blitted straight into the framebuffer, the same path the clione and
the shrimp already use. Two frames each: the seahorse's dorsal fin and the
octopus's arm tips.

Usage:  make_visitors.py <out.h> <out.png>
"""
import sys

from PIL import Image, ImageDraw, ImageFont

SS = 10            # supersample, then box down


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
    l = Image.new("RGBA", base.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(l)
    d.line([(x * W * SS, y * H * SS) for x, y in pts],
           fill=col, width=max(1, int(round(w * SS))), joint="curve")
    return Image.alpha_composite(base, l)


def taper(base, W, H, pts, col, w0, w1):
    """A stroked limb that narrows: each segment gets its own width. Used for
    the octopus arms, where a constant-width line reads as a starfish."""
    n = len(pts) - 1
    l = Image.new("RGBA", base.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(l)
    for i in range(n):
        w = w0 + (w1 - w0) * (i / max(1.0, n - 1.0))
        a, b = pts[i], pts[i + 1]
        d.line([(a[0] * W * SS, a[1] * H * SS), (b[0] * W * SS, b[1] * H * SS)],
               fill=col, width=max(1, int(round(w * SS))))
        # round the joint, otherwise the taper shows as steps
        d.ellipse([(b[0] * W * SS) - w * SS / 2, (b[1] * H * SS) - w * SS / 2,
                   (b[0] * W * SS) + w * SS / 2, (b[1] * H * SS) + w * SS / 2],
                  fill=col)
    return Image.alpha_composite(base, l)


def dot(base, W, H, cx, cy, r, col):
    l = Image.new("RGBA", base.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(l)
    d.ellipse([(cx - r) * W * SS, (cy - r) * W * SS,
               (cx + r) * W * SS, (cy + r) * W * SS], fill=col)
    return Image.alpha_composite(base, l)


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
def seahorse(W, H, phase):
    """Hippocampus kuda, the yellow form, standing upright and facing +x.

    The silhouette is the whole thing here: coronet, a short tubular snout, a
    neck narrower than the head, a trunk slung forward, and a tail curled under
    it. The first pass gave it a snout as long as its body, which at 18 px wide
    read as a tap; the snout is now about one head long, which is the real
    proportion.
    """
    im = canvas(W, H)
    DARK = (146, 96, 32, 255)
    MID = (212, 154, 54, 255)
    LIGHT = (250, 210, 132, 255)

    # tail: from the bottom of the trunk, down, then curled forward and back
    im = taper(im, W, H, [(0.46, 0.58), (0.56, 0.70), (0.58, 0.82),
                          (0.50, 0.90), (0.38, 0.90), (0.32, 0.84)],
               DARK, 2.6, 1.8)
    im = taper(im, W, H, [(0.32, 0.84), (0.34, 0.77), (0.42, 0.74)],
               MID, 1.8, 1.1)
    im = dot(im, W, H, 0.45, 0.755, 0.030, MID)

    # trunk: an egg standing on its narrow end, belly bulging to +x
    im = ell(im, W, H, 0.41, 0.44, 0.195, 0.150, MID)
    im = ell(im, W, H, 0.47, 0.47, 0.170, 0.135, MID)
    im = ell(im, W, H, 0.50, 0.49, 0.130, 0.105, LIGHT)
    im = ell(im, W, H, 0.51, 0.52, 0.090, 0.065, (255, 228, 168, 120))
    # the back arches away from the belly
    im = taper(im, W, H, [(0.28, 0.34), (0.25, 0.45), (0.31, 0.55)],
               DARK, 2.4, 2.0)

    # the three body rings that survive at this size
    for v in (0.37, 0.45, 0.53):
        im = stroke(im, W, H, [(0.28, v - 0.010), (0.40, v + 0.022), (0.54, v - 0.002)],
                    (144, 94, 30, 150), 1.0)

    # neck: deliberately thinner than both the head and the trunk, and it leans
    im = taper(im, W, H, [(0.40, 0.30), (0.37, 0.23)], MID, 2.0, 2.6)

    # head
    im = ell(im, W, H, 0.40, 0.175, 0.160, 0.105, MID)
    im = ell(im, W, H, 0.41, 0.150, 0.115, 0.068, LIGHT)
    # coronet
    im = poly(im, W, H, [(0.32, 0.092), (0.36, 0.008), (0.44, 0.072)], DARK)
    im = poly(im, W, H, [(0.345, 0.086), (0.365, 0.028), (0.412, 0.076)], MID)
    # snout: short tube, up-tilted, with the mouth at the tip
    im = taper(im, W, H, [(0.52, 0.196), (0.72, 0.168)], MID, 2.4, 1.8)
    im = taper(im, W, H, [(0.72, 0.168), (0.84, 0.158)], MID, 1.8, 1.6)
    im = dot(im, W, H, 0.855, 0.156, 0.026, DARK)
    # eye sits high on the head, on a small bump
    im = dot(im, W, H, 0.435, 0.155, 0.045, DARK)
    im = dot(im, W, H, 0.448, 0.170, 0.030, (16, 10, 6, 255))
    im = dot(im, W, H, 0.455, 0.160, 0.012, (255, 255, 255, 210))

    # dorsal fin, behind the trunk. It is the fastest thing on the animal, so
    # the two frames differ by how far it is fanned out.
    fan = 0.105 if phase == 0 else 0.070
    im = poly(im, W, H, [(0.300, 0.318), (0.300 - fan * 1.7, 0.390),
                         (0.300 - fan * 1.2, 0.462), (0.312, 0.468)],
              (248, 206, 128, 195))
    im = poly(im, W, H, [(0.296, 0.348), (0.296 - fan, 0.396), (0.296, 0.446)],
              (255, 233, 184, 155))
    # pectoral, small, just behind the gill
    im = dot(im, W, H, 0.365, 0.310, 0.048, (238, 186, 104, 155))
    return im


def octopus(W, H, phase):
    """Octopus vulgaris seen head-on, arms fanned out below the mantle.

    Eight arms do not fit across 24 px - at that width they merge into a skirt,
    and a skirt reads as a jellyfish. Seven are drawn instead, thin at the root
    and staggered in length so black shows between them; the eye pair does the
    rest of the recognition work. The first pass had a mantle as wide as the
    arm span and 2.6 px arms, which is exactly the jellyfish it looked like.
    """
    im = canvas(W, H)
    DARK = (110, 50, 78, 255)
    MID = (152, 72, 104, 255)
    LIGHT = (208, 138, 158, 255)

    # arms first, behind the mantle. (root_x, extra_spread, length, tip_lift)
    # The fan is what says octopus: arms that hang straight down read as a
    # skirt no matter how many of them there are.
    arms = ((0.18, -0.06, 0.30, 0.05), (0.27, 0.01, 0.40, -0.03),
            (0.36, 0.05, 0.48, 0.03), (0.50, 0.00, 0.52, -0.04),
            (0.64, -0.05, 0.47, 0.03), (0.73, -0.01, 0.38, -0.03),
            (0.82, 0.06, 0.29, 0.05))
    for i, (rx, spread, ln, lift) in enumerate(arms):
        # each arm lags the next, so the tips are always out of step
        sway = 0.020 if (i + phase) % 2 == 0 else -0.016
        d = rx - 0.50
        p0 = (0.50 + d * 0.62, 0.425)
        p1 = (0.50 + d * 0.95, 0.425 + ln * 0.30)
        p2 = (0.50 + d * 1.24 + spread * 0.5 + sway, 0.425 + ln * 0.68)
        p3 = (0.50 + d * 1.46 + spread + sway * 1.5, 0.425 + ln + lift)
        im = taper(im, W, H, [p0, p1, p2, p3], MID, 2.0, 0.8)
        if i % 2 == 0:
            im = taper(im, W, H, [p1, p2], (204, 126, 148, 120), 1.0, 0.7)

    # mantle: rounded at the top, narrower than the arm span so the animal reads
    # as a bell on a fan rather than as a tower
    im = ell(im, W, H, 0.50, 0.235, 0.180, 0.175, MID)
    im = ell(im, W, H, 0.50, 0.205, 0.142, 0.122, LIGHT)
    im = ell(im, W, H, 0.50, 0.196, 0.086, 0.064, (240, 182, 196, 120))
    # the head narrows under the mantle, and the arms hang off that
    im = ell(im, W, H, 0.50, 0.392, 0.130, 0.055, MID)

    # eyes: big, set wide, bulging past the mantle - that bulge is half of what
    # makes the head read as a cephalopod
    for u in (0.385, 0.615):
        im = dot(im, W, H, u, 0.300, 0.080, (238, 226, 222, 255))
        im = dot(im, W, H, u, 0.300, 0.050, (18, 12, 16, 255))
        im = ell(im, W, H, u, 0.300, 0.040, 0.012, (4, 3, 5, 255))
        im = dot(im, W, H, u - 0.022, 0.278, 0.014, (255, 255, 255, 210))

    # sparse papillae, the bumps that keep an octopus from looking like rubber
    for u, v, r in ((0.42, 0.145, 0.019), (0.58, 0.128, 0.016), (0.63, 0.205, 0.014),
                    (0.36, 0.222, 0.014)):
        im = dot(im, W, H, u, v, r, (208, 124, 148, 150))
    return im


# -------------------------------------------------------------------- emit ---
def emit(path, frames):
    L = ["// Generated by tools/make_visitors.py - do not edit.",
         "//",
         "// The two rare visitors, two frames each, blitted straight to the",
         "// framebuffer: no spine, no strip renderer.",
         "#ifndef PIXAQ_VISITOR_ART_H",
         "#define PIXAQ_VISITOR_ART_H",
         "#include \"fish_art.h\"",
         ""]
    for name, W, H, fr in frames:
        L.append("static const int %s_W = %d, %s_H = %d, %s_FRAMES = %d;"
                 % (name, W, name, H, name, len(fr)))
    L.append("")
    for name, W, H, fr in frames:
        L.append("static const RGBA8 %s_ART[%d][%d] PROGMEM = {"
                 % (name, len(fr), W * H))
        for f in fr:
            L.append("  {")
            for i in range(0, len(f), 12):
                L.append("  " + " ".join("{%3d,%3d,%3d,%3d}," % p for p in f[i:i + 12]))
            L.append("  },")
        L.append("};")
        L.append("")
    L.append("#endif // PIXAQ_VISITOR_ART_H")
    open(path, "w").write("\n".join(L) + "\n")
    return len(L)


def sheet(path, frames, zoom=9):
    W, H = 1000, 400
    im = Image.new("RGB", (W, H), (0, 0, 0))
    d = ImageDraw.Draw(im)
    try:
        font = ImageFont.truetype("/System/Library/Fonts/Supplemental/Arial.ttf", 15)
        small = ImageFont.truetype("/System/Library/Fonts/Supplemental/Arial.ttf", 12)
    except Exception:
        font = small = ImageFont.load_default()
    d.text((28, 14), "cyber-aquarium-c3  -  rare visitors, on black", font=font,
           fill=(235, 235, 235))
    d.text((28, 36), "both frames of each; sizes are the real sprite pixels",
           font=small, fill=(140, 140, 140))
    for i, (name, w, h, fr) in enumerate(frames):
        x0 = 28 + i * 490
        d.rectangle([x0, 62, x0 + 470, 384], outline=(44, 44, 44))
        d.text((x0 + 10, 70), "%s  %dx%d px, %d frames"
               % (name, w, h, len(fr)), font=small, fill=(150, 150, 150))
        for k, f in enumerate(fr):
            img = Image.new("RGBA", (w, h))
            img.putdata([tuple(p) for p in f])
            img = img.resize((w * zoom, h * zoom), Image.NEAREST)
            im.paste(img, (x0 + 30 + k * 225, 96), img)
    im.save(path)


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    frames = []
    frames.append(("SEAHORSE", 18, 28,
                   [box_down(seahorse(18, 28, 0), 18, 28),
                    box_down(seahorse(18, 28, 1), 18, 28)]))
    frames.append(("OCTOPUS", 24, 23,
                   [box_down(octopus(24, 23, 0), 24, 23),
                    box_down(octopus(24, 23, 1), 24, 23)]))
    n = emit(sys.argv[1], frames)
    sheet(sys.argv[2], frames)
    px = sum(W * H * len(f) for _, W, H, f in frames)
    print("wrote %s (%d lines) and %s" % (sys.argv[1], n, sys.argv[2]))
    print("art %d px = %.1f KB flash" % (px, px * 4 / 1024.0))


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Generate Bugdom 2's on-screen touch control sprites.

The buttons are drawn as glossy leaf badges with a golden rim, echoing the
leaf icons of the main menu and the gold-trimmed wooden HUD frames. The stick
nub is an acorn, like the acorn collectibles in the infobar.

Usage:
    python3 tools/MakeTouchSprites.py [output_dir] [--preview preview.png]

Writes one 256x256 RLE-compressed, top-left-origin 32-bit TGA per sprite, in
the order of the TOUCH_SObjType_* enum in Source/Headers/sobjtypes.h.
Requires Pillow.
"""

import math
import os
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

CELL = 256          # final sprite size
SS = 4              # supersampling factor for antialiasing
S = CELL * SS       # working canvas size
C = S / 2           # canvas center

# Order must match TOUCH_SObjType_* in sobjtypes.h
SPRITES = [
    "StickBase",
    "StickNub",
    "Jump",
    "Kick",
    "Pickup",
    "Buddy",
    "Camera",
    "Pause",
    "Fire",
    "Bomb",
    "Back",
]

# (center color, edge color, vein color) for each leaf face
LEAF_GREEN = ((150, 214, 72), (38, 112, 20), (210, 245, 150))
LEAF_RED = ((240, 112, 64), (140, 28, 16), (255, 200, 160))
LEAF_GOLD = ((252, 214, 80), (176, 112, 8), (255, 244, 180))
LEAF_BLUE = ((96, 156, 240), (24, 52, 150), (190, 220, 255))
LEAF_TEAL = ((88, 206, 188), (16, 104, 104), (180, 250, 236))
LEAF_PLUM = ((156, 110, 210), (60, 26, 112), (220, 196, 250))
WOOD = ((196, 140, 82), (92, 52, 22), (236, 196, 140))

GLYPH_FILL = (255, 248, 222, 255)
GLYPH_OUTLINE = (44, 24, 6, 255)


def lerp(a, b, t):
    return a + (b - a) * t


def lerp_color(c0, c1, t):
    return tuple(int(round(lerp(c0[i], c1[i], t))) for i in range(len(c0)))


def blank():
    return Image.new("RGBA", (S, S), (0, 0, 0, 0))


def circle_mask(radius, cx=C, cy=C):
    m = Image.new("L", (S, S), 0)
    ImageDraw.Draw(m).ellipse((cx - radius, cy - radius, cx + radius, cy + radius), fill=255)
    return m


def radial_gradient(inner, outer, radius, cx=C, cy=C, focus=(-0.25, -0.3)):
    """Radial gradient whose bright spot sits up-left, like a lit glossy leaf."""
    img = Image.new("RGBA", (S, S))
    px = img.load()
    fx = cx + focus[0] * radius
    fy = cy + focus[1] * radius
    reach = radius * 1.55
    step = 4
    for y in range(0, S, step):
        for x in range(0, S, step):
            d = math.hypot(x - fx, y - fy) / reach
            t = min(1.0, max(0.0, d)) ** 1.1
            col = lerp_color(inner, outer, t) + (255,)
            for yy in range(y, min(y + step, S)):
                for xx in range(x, min(x + step, S)):
                    px[xx, yy] = col
    return img.filter(ImageFilter.GaussianBlur(step))


def leaf_veins(radius, vein_color, angle_deg=-38):
    """Midrib plus alternating side veins, rotated like a leaf lying diagonally."""
    layer = blank()
    d = ImageDraw.Draw(layer)
    a = math.radians(angle_deg)
    ux, uy = math.cos(a), math.sin(a)          # along the midrib
    vx, vy = -uy, ux                           # across the midrib
    col = vein_color + (70,)
    w = int(radius * 0.035)
    d.line((C - ux * radius, C - uy * radius, C + ux * radius, C + uy * radius), fill=col, width=w)
    for i in range(-4, 5):
        t = i / 4.6
        bx, by = C + ux * radius * t, C + uy * radius * t
        for side in (-1, 1):
            ex = bx + (vx * side * 0.9 + ux * 0.45) * radius * (1 - abs(t) * 0.55)
            ey = by + (vy * side * 0.9 + uy * 0.45) * radius * (1 - abs(t) * 0.55)
            d.line((bx, by, ex, ey), fill=vein_color + (44,), width=max(2, int(w * 0.6)))
    return layer.filter(ImageFilter.GaussianBlur(radius * 0.01))


def gloss(radius):
    """Soft elliptical specular highlight across the top of the badge."""
    layer = blank()
    d = ImageDraw.Draw(layer)
    w = radius * 1.35
    h = radius * 0.8
    top = C - radius * 0.88
    d.ellipse((C - w / 2, top, C + w / 2, top + h), fill=(255, 255, 255, 120))
    layer = layer.filter(ImageFilter.GaussianBlur(radius * 0.08))
    # fade it out toward the bottom of the ellipse
    fade = Image.new("L", (S, S), 0)
    fd = ImageDraw.Draw(fade)
    for i in range(int(h)):
        alpha = int(255 * max(0.0, 1.0 - i / h) ** 1.4)
        fd.line((0, top + i, S, top + i), fill=alpha)
    fade.paste(0, (0, int(top + h), S, S))
    a = ImageChops.multiply(layer.getchannel("A"), fade)
    layer.putalpha(a)
    return layer


def drop_shadow(radius, offset=0.05, blur=0.06, alpha=130):
    layer = blank()
    ImageDraw.Draw(layer).ellipse(
        (C - radius, C - radius + radius * offset * 2, C + radius, C + radius + radius * offset * 2),
        fill=(0, 0, 0, alpha))
    return layer.filter(ImageFilter.GaussianBlur(radius * blur))


def gold_rim(radius, thickness):
    """Beveled golden ring like the gold border of Bugdom 2's wooden HUD frames."""
    layer = blank()
    outer = circle_mask(radius)
    inner = circle_mask(radius - thickness)
    ring = ImageChops.subtract(outer, inner)
    grad = Image.new("RGBA", (S, S))
    gd = ImageDraw.Draw(grad)
    top = C - radius
    for y in range(int(top), int(C + radius) + 1):
        t = (y - top) / (2 * radius)
        # bright on top, deep amber at the bottom, with a mid-band sheen
        if t < 0.45:
            col = lerp_color((255, 236, 150), (222, 162, 48), t / 0.45)
        else:
            col = lerp_color((222, 162, 48), (110, 62, 8), (t - 0.45) / 0.55)
        gd.line((0, y, S, y), fill=col + (255,))
    layer.paste(grad, (0, 0), ring)
    # thin dark inner and outer edges to separate the rim from face and scene
    d = ImageDraw.Draw(layer)
    edge = max(3, int(thickness * 0.14))
    d.ellipse((C - radius, C - radius, C + radius, C + radius), outline=(58, 30, 4, 255), width=edge)
    r2 = radius - thickness
    d.ellipse((C - r2, C - r2, C + r2, C + r2), outline=(70, 38, 6, 220), width=edge)
    return layer


def badge(colors, vein_angle=-38):
    """Glossy leaf badge with a gold rim."""
    inner_c, outer_c, vein_c = colors
    radius = S * 0.455
    rim = S * 0.05
    out = blank()
    out.alpha_composite(drop_shadow(radius))
    face_r = radius - rim * 0.7
    face = radial_gradient(inner_c, outer_c, face_r)
    face.alpha_composite(leaf_veins(face_r, vein_c, vein_angle))
    out.paste(face, (0, 0), circle_mask(face_r))
    out.alpha_composite(gold_rim(radius, rim))
    return out, face_r


def finish_glyph(shape_mask, outline_px):
    """Turn a white-on-black glyph mask into a cream glyph with dark outline and shadow."""
    grown = shape_mask.filter(ImageFilter.MaxFilter(outline_px * 2 + 1))
    layer = blank()
    shadow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    shadow.paste((20, 10, 0, 150), (int(outline_px * 0.6), int(outline_px * 1.1)), grown)
    layer.alpha_composite(shadow.filter(ImageFilter.GaussianBlur(outline_px * 0.6)))
    layer.paste(GLYPH_OUTLINE, (0, 0), grown)
    layer.paste(GLYPH_FILL, (0, 0), shape_mask)
    # gentle top-down shading on the glyph so it feels embossed
    shade = Image.new("L", (S, S), 0)
    sd = ImageDraw.Draw(shade)
    for y in range(S):
        sd.line((0, y, S, y), fill=int(max(0, (y / S - 0.45)) * 70))
    dark = Image.new("RGBA", (S, S), (120, 80, 20, 255))
    dark.putalpha(ImageChops.multiply(shade, shape_mask))
    layer.alpha_composite(dark)
    return layer


def mask():
    return Image.new("L", (S, S), 0)


def poly(d, pts, scale=1.0, dx=0.0, dy=0.0):
    d.polygon([(C + (x + dx) * scale, C + (y + dy) * scale) for x, y in pts], fill=255)


# ---------------------------------------------------------------- glyphs
# Glyph coordinates are relative to the center, in canvas pixels / face radius units.

def glyph_jump(r):
    m = mask()
    d = ImageDraw.Draw(m)
    u = r * 0.62
    # bold up arrow
    poly(d, [(0, -1.0), (0.78, -0.12), (0.32, -0.12), (0.32, 0.38), (-0.32, 0.38), (-0.32, -0.12), (-0.78, -0.12)], u)
    # spring lines underneath
    for i, y in enumerate((0.58, 0.82)):
        w = 0.55 - i * 0.18
        d.rounded_rectangle((C - w * u, C + (y - 0.07) * u, C + w * u, C + (y + 0.07) * u), radius=0.07 * u, fill=255)
    return m


def glyph_kick(r):
    m = mask()
    d = ImageDraw.Draw(m)
    u = r * 0.62
    # sneaker in profile, toe pointing right
    poly(d, [(-0.62, -0.78), (-0.14, -0.78), (-0.08, -0.22), (0.38, -0.06),
             (0.7, 0.08), (0.84, 0.3), (0.8, 0.5), (-0.64, 0.5)], u, dx=-0.12)
    m = m.filter(ImageFilter.GaussianBlur(u * 0.06)).point(lambda v: 255 if v > 128 else 0)
    d = ImageDraw.Draw(m)
    # sole
    d.rounded_rectangle((C - 0.8 * u, C + 0.46 * u, C + 0.76 * u, C + 0.66 * u), radius=0.1 * u, fill=255)
    # laces cut into the instep
    for k in range(3):
        x = C + (-0.04 + k * 0.16) * u
        y = C + (-0.12 + k * 0.06) * u
        d.line((x, y - 0.1 * u, x + 0.1 * u, y + 0.04 * u), fill=0, width=int(0.07 * u))
    # impact burst off the toe (rays start away from the shoe so they read as a hit)
    ox, oy = C + 0.72 * u, C + 0.22 * u
    for ang in (-40, 0, 40):
        a = math.radians(ang)
        d.line((ox + math.cos(a) * 0.3 * u, oy + math.sin(a) * 0.3 * u,
                ox + math.cos(a) * 0.58 * u, oy + math.sin(a) * 0.58 * u), fill=255, width=int(0.12 * u))
    return m


def glyph_pickup(r):
    m = mask()
    d = ImageDraw.Draw(m)
    u = r * 0.62
    # open hand reaching down: palm + four fingers + thumb
    d.rounded_rectangle((C - 0.5 * u, C - 0.15 * u, C + 0.42 * u, C + 0.62 * u), radius=0.25 * u, fill=255)
    fingers = [(-0.43, -0.78), (-0.17, -0.92), (0.09, -0.86), (0.33, -0.66)]
    for fx, top in fingers:
        d.rounded_rectangle((C + (fx - 0.1) * u, C + top * u, C + (fx + 0.1) * u, C + 0.1 * u), radius=0.1 * u, fill=255)
    # thumb angled out to the right
    thumb = Image.new("L", (S, S), 0)
    td = ImageDraw.Draw(thumb)
    td.rounded_rectangle((C + 0.25 * u, C - 0.05 * u, C + 0.47 * u, C + 0.55 * u), radius=0.11 * u, fill=255)
    thumb = thumb.rotate(-38, resample=Image.BICUBIC, center=(C + 0.36 * u, C + 0.45 * u))
    m = ImageChops.lighter(m, thumb)
    return m


def glyph_buddy(r):
    m = mask()
    d = ImageDraw.Draw(m)
    u = r * 0.58
    # buddy bug: round body, head, wings, antennae
    d.ellipse((C - 0.55 * u, C - 0.25 * u, C + 0.55 * u, C + 0.85 * u), fill=255)
    d.ellipse((C - 0.33 * u, C - 0.7 * u, C + 0.33 * u, C - 0.08 * u), fill=255)
    for side in (-1, 1):
        d.line((C + side * 0.12 * u, C - 0.62 * u, C + side * 0.48 * u, C - 1.02 * u), fill=255, width=int(0.1 * u))
        d.ellipse((C + side * 0.48 * u - 0.12 * u, C - 1.12 * u, C + side * 0.48 * u + 0.12 * u, C - 0.88 * u), fill=255)
    # wing split line is cut out so the shape reads as a beetle
    d.line((C, C - 0.08 * u, C, C + 0.85 * u), fill=0, width=int(0.08 * u))
    for side in (-1, 1):
        d.ellipse((C + side * 0.24 * u - 0.1 * u, C + 0.2 * u, C + side * 0.24 * u + 0.1 * u, C + 0.4 * u), fill=0)
    # speed lines to say "launch"
    for k, y in enumerate((0.1, 0.38, 0.66)):
        w = 0.3 if k == 1 else 0.22
        d.rounded_rectangle((C - (0.95 + w) * u, C + (y - 0.05) * u, C - 0.75 * u, C + (y + 0.05) * u), radius=0.05 * u, fill=255)
    return m


def glyph_camera(r):
    m = mask()
    d = ImageDraw.Draw(m)
    u = r * 0.6
    d.rounded_rectangle((C - 0.82 * u, C - 0.42 * u, C + 0.82 * u, C + 0.62 * u), radius=0.2 * u, fill=255)
    d.rounded_rectangle((C - 0.3 * u, C - 0.66 * u, C + 0.3 * u, C - 0.3 * u), radius=0.1 * u, fill=255)
    d.ellipse((C - 0.38 * u, C - 0.24 * u, C + 0.38 * u, C + 0.52 * u), fill=0)
    d.ellipse((C - 0.24 * u, C - 0.1 * u, C + 0.24 * u, C + 0.38 * u), fill=255)
    d.ellipse((C + 0.5 * u, C - 0.3 * u, C + 0.68 * u, C - 0.12 * u), fill=0)
    return m


def glyph_pause(r):
    m = mask()
    d = ImageDraw.Draw(m)
    u = r * 0.55
    for x in (-0.42, 0.42):
        d.rounded_rectangle((C + (x - 0.2) * u, C - 0.72 * u, C + (x + 0.2) * u, C + 0.72 * u), radius=0.1 * u, fill=255)
    return m


def glyph_fire(r):
    m = mask()
    d = ImageDraw.Draw(m)
    u = r * 0.7
    pts = []
    for i in range(16):
        a = -math.pi / 2 + i * math.pi / 8
        rad = 0.95 if i % 2 == 0 else 0.42
        pts.append((math.cos(a) * rad, math.sin(a) * rad))
    poly(d, pts, u)
    return m


def glyph_bomb(r):
    m = mask()
    d = ImageDraw.Draw(m)
    u = r * 0.6
    d.ellipse((C - 0.66 * u, C - 0.42 * u, C + 0.66 * u, C + 0.9 * u), fill=255)
    d.rounded_rectangle((C + 0.08 * u, C - 0.62 * u, C + 0.46 * u, C - 0.28 * u), radius=0.06 * u, fill=255)
    d.arc((C + 0.25 * u, C - 1.1 * u, C + 0.95 * u, C - 0.45 * u), 180, 300, fill=255, width=int(0.1 * u))
    # spark
    sx, sy = C + 0.86 * u, C - 0.92 * u
    for ang in range(0, 360, 45):
        a = math.radians(ang)
        d.line((sx, sy, sx + math.cos(a) * 0.22 * u, sy + math.sin(a) * 0.22 * u), fill=255, width=int(0.07 * u))
    d.ellipse((C - 0.36 * u, C - 0.1 * u, C - 0.12 * u, C + 0.14 * u), fill=0)
    return m


def glyph_back(r):
    m = mask()
    d = ImageDraw.Draw(m)
    u = r * 0.6
    # U-turn arrow pointing left
    d.arc((C - 0.55 * u, C - 0.55 * u, C + 0.85 * u, C + 0.75 * u), 270, 90, fill=255, width=int(0.28 * u))
    d.rectangle((C - 0.25 * u, C + 0.47 * u, C + 0.15 * u, C + 0.75 * u), fill=255)
    poly(d, [(-0.66, -0.41), (0.2, -1.0), (0.2, 0.18)], u)
    return m


# ---------------------------------------------------------------- stick

def stick_base():
    radius = S * 0.47
    out = blank()
    out.alpha_composite(drop_shadow(radius, alpha=90))
    # translucent bark-brown well
    well = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    wd = ImageDraw.Draw(well)
    steps = 60
    for i in range(steps):
        t = i / steps
        rr = radius * (1 - t)
        col = lerp_color((60, 36, 14), (24, 14, 6), t) + (int(lerp(150, 95, t)),)
        wd.ellipse((C - rr, C - rr, C + rr, C + rr), fill=col)
    out.alpha_composite(well)
    out.alpha_composite(gold_rim(radius, S * 0.035))
    # four leaf-shaped direction notches
    notch = mask()
    nd = ImageDraw.Draw(notch)
    for k in range(4):
        a = k * math.pi / 2
        ux, uy = math.cos(a), math.sin(a)
        vx, vy = -uy, ux
        tip = radius * 0.86
        base = radius * 0.66
        half = radius * 0.1
        nd.polygon([
            (C + ux * tip, C + uy * tip),
            (C + ux * base + vx * half, C + uy * base + vy * half),
            (C + ux * base - vx * half, C + uy * base - vy * half),
        ], fill=255)
    notch_layer = blank()
    notch_layer.paste((246, 214, 120, 200), (0, 0), notch)
    out.alpha_composite(notch_layer)
    # faint vine ring
    vine = blank()
    ImageDraw.Draw(vine).ellipse(
        (C - radius * 0.56, C - radius * 0.56, C + radius * 0.56, C + radius * 0.56),
        outline=(150, 200, 90, 90), width=int(S * 0.012))
    out.alpha_composite(vine)
    return out


def stick_nub():
    """A glossy acorn seen from above-front, like the infobar acorn."""
    out = blank()
    r = S * 0.44
    out.alpha_composite(drop_shadow(r * 0.95, alpha=140))
    # nut body
    body = radial_gradient((236, 190, 96), (132, 80, 20), r * 0.9, focus=(-0.3, 0.05))
    body_mask = mask()
    ImageDraw.Draw(body_mask).ellipse((C - r * 0.82, C - r * 0.55, C + r * 0.82, C + r * 0.98), fill=255)
    out.paste(body, (0, 0), body_mask)
    # cap with crosshatch scales
    cap = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    cap_mask = mask()
    ImageDraw.Draw(cap_mask).ellipse((C - r * 0.98, C - r * 0.98, C + r * 0.98, C + r * 0.12), fill=255)
    capfill = radial_gradient((150, 100, 52), (62, 36, 12), r, focus=(-0.2, -0.5))
    hatch = blank()
    hd = ImageDraw.Draw(hatch)
    spacing = r * 0.16
    for i in range(-14, 15):
        o = i * spacing
        hd.line((C + o - r, C - r, C + o + r, C + r), fill=(40, 22, 6, 120), width=int(S * 0.008))
        hd.line((C + o + r, C - r, C + o - r, C + r), fill=(40, 22, 6, 120), width=int(S * 0.008))
    capfill.alpha_composite(hatch)
    cap.paste(capfill, (0, 0), cap_mask)
    out.alpha_composite(cap)
    edge = blank()
    ImageDraw.Draw(edge).arc((C - r * 0.98, C - r * 0.98, C + r * 0.98, C + r * 0.12), 0, 180, fill=(40, 22, 6, 255), width=int(S * 0.014))
    out.alpha_composite(edge)
    # stem
    stem = blank()
    ImageDraw.Draw(stem).rounded_rectangle((C - r * 0.07, C - r * 1.0, C + r * 0.07, C - r * 0.72), radius=r * 0.05, fill=(84, 50, 18, 255))
    out.alpha_composite(stem)
    # highlight on the nut
    hl = blank()
    ImageDraw.Draw(hl).ellipse((C - r * 0.5, C + r * 0.2, C - r * 0.05, C + r * 0.62), fill=(255, 250, 220, 110))
    out.alpha_composite(hl.filter(ImageFilter.GaussianBlur(r * 0.08)))
    out.alpha_composite(gloss(r * 0.9))
    return out


# ---------------------------------------------------------------- assemble

BUTTONS = {
    "Jump": (LEAF_GREEN, glyph_jump, -38),
    "Kick": (LEAF_RED, glyph_kick, 32),
    "Pickup": (LEAF_GOLD, glyph_pickup, -60),
    "Buddy": (LEAF_BLUE, glyph_buddy, 40),
    "Camera": (LEAF_TEAL, glyph_camera, -30),
    "Pause": (WOOD, glyph_pause, 90),
    "Fire": (LEAF_RED, glyph_fire, -45),
    "Bomb": (LEAF_PLUM, glyph_bomb, 35),
    "Back": (WOOD, glyph_back, 90),
}


def make_sprite(name):
    if name == "StickBase":
        img = stick_base()
    elif name == "StickNub":
        img = stick_nub()
    else:
        colors, glyph_fn, vein_angle = BUTTONS[name]
        img, face_r = badge(colors, vein_angle)
        glyph = glyph_fn(face_r)
        img.alpha_composite(finish_glyph(glyph, int(S * 0.016)))
        img.alpha_composite(gloss(face_r))
    return img.resize((CELL, CELL), Image.LANCZOS)


def main(argv):
    out_dir = "Data/Sprites/Touch"
    preview = None
    args = list(argv)
    if "--preview" in args:
        i = args.index("--preview")
        preview = args[i + 1]
        del args[i:i + 2]
    if args:
        out_dir = args[0]
    os.makedirs(out_dir, exist_ok=True)

    images = []
    for index, name in enumerate(SPRITES):
        img = make_sprite(name)
        images.append(img)
        path = os.path.join(out_dir, "%03d.tga" % index)
        img.save(path, compression="tga_rle", orientation=1)
        print("wrote", path, name)

    if preview:
        cols = 6
        rows = (len(images) + cols - 1) // cols
        sheet = Image.new("RGBA", (cols * CELL, rows * CELL), (90, 120, 60, 255))
        for i, img in enumerate(images):
            sheet.alpha_composite(img, ((i % cols) * CELL, (i // cols) * CELL))
        sheet.save(preview)
        print("wrote", preview)


if __name__ == "__main__":
    main(sys.argv[1:])

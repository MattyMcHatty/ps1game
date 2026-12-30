#!/usr/bin/env python3
"""
make_title_logo.py - the title screen's logo, from the 512x512 original.

    py tools/make_title_logo.py

Writes textures/menus/title_logo.png (the whole thing, to look at) and two 8bpp
TIMs that share one palette, because 144 rows do not fit in one free slot:

    title_logo_a.tim   rows 0..127     x512 y0
    title_logo_b.tim   rows 128..143   x64  y484  (unused space in the CLUT band)

>>> RE-RUN THIS IF TITLE_BG_* IN src/title.h EVER CHANGES. <<< The PS1 has no
partial alpha, and shrinking the art four times over makes most of its linework
partly transparent: cut at a threshold the thin circle breaks into dashes. So the
soft edges are blended onto the title's background colour HERE, and only texels
the art does not touch at all are left transparent. The colour is read straight
out of title.h, so there is one copy of it - but the .tim has to be rebuilt.
"""
import os, re, sys
from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SRC  = os.path.join(ROOT, "textures", "Order Of Ninurta Title Logo texture.png")
OUT  = os.path.join(ROOT, "textures", "menus", "title_logo.png")
W, H, SPLIT = 128, 144, 128
CLUT = (672, 500)
MIN_ALPHA = 8          # below this a texel is indistinguishable from background

with open(os.path.join(ROOT, "src", "title.h"), encoding="utf-8") as f:
    hdr = f.read()
bg = tuple(int(re.search(r"#define TITLE_BG_%s\s+(\d+)" % c, hdr).group(1))
           for c in "RGB")

# Premultiplied ("RGBa") for the resize, or the colour hidden under the
# transparent pixels bleeds into the edges.
art = Image.open(SRC).convert("RGBA")
art = art.crop(art.getchannel("A").getbbox()).convert("RGBa")
w   = round(art.width * H / art.height)
assert w <= W
art = art.resize((w, H), Image.LANCZOS).convert("RGBA")

cell = Image.new("RGBA", (W, H), (0, 0, 0, 0))
cell.paste(art, ((W - w) // 2, 0))
flat = Image.new("RGBA", (W, H), bg + (255,))
flat.alpha_composite(cell)
flat.putalpha(cell.getchannel("A").point(lambda a: 255 if a >= MIN_ALPHA else 0))
flat.save(OUT)

# Quantised once, whole, then cut: two separate conversions would give the halves
# two palettes and a visible seam.
sys.path.insert(0, os.path.join(ROOT, "textures"))
import png_to_tim as tim
clut, img_p = tim.build_clut_8bit(flat)
px = tim.build_pixels_8bit(img_p)
for part, y0, y1, vx, vy in (("a", 0, SPLIT, 512, 0), ("b", SPLIT, H, 64, 484)):
    path = OUT.replace(".png", "_%s.tim" % part)
    tim.write_tim(path, 8, px[y0 * W:y1 * W], clut, vx, vy, W, y1 - y0, *CLUT)
    print("wrote", os.path.normpath(path))

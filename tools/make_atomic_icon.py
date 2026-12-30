#!/usr/bin/env python3
"""
make_atomic_icon.py - the Atomic Rounds' icon: the menu, the ammo wheel and the
save point's converter.

    py tools/make_atomic_icon.py

textures/atomic_rnds.png -> textures/atomic_rnds.tim, 64x64 at x656 y256, CLUT
(944,480). The art is 14 colours as supplied, so 4bpp loses nothing.

New Game Plus carries the player through every chapter, so this sits in a slot NO
TIM on the disc touches, and is RESERVED in every chapter map (the Sharur rule in
tools/ADDING_AN_ITEM.txt). Voff 0 and U 64..127 of the x640 page, so it is safe
under a room's 128x128 texture window as well.

The soft edge is blended onto black, there being no partial alpha: the panels it
is drawn on are near black. The credits have their own copy, on their own purple
(make_credits_atomic.py).
"""
import os, struct
from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SRC  = os.path.join(ROOT, "textures", "atomic_rnds.png")
OUT  = os.path.join(ROOT, "textures", "atomic_rnds.tim")
X, Y, CX, CY = 656, 256, 944, 480

art = Image.open(SRC).convert("RGBA")
pal, px = [0], []                        # entry 0 is the transparent one
w, h = art.size
for y in range(h):
    for x in range(w):
        r, g, b, a = art.getpixel((x, y))
        if a < 64:
            px.append(0)
            continue
        r, g, b = (c * a // 255 for c in (r, g, b))
        v = (r >> 3) | (g >> 3) << 5 | (b >> 3) << 10 or 0x8000    # 0x8000: opaque black
        if v not in pal:
            pal.append(v)
        px.append(pal.index(v))
assert len(pal) <= 16, "more than 16 colours: this wants 8bpp"
pal += [0] * (16 - len(pal))

data = bytes(px[i] | px[i + 1] << 4 for i in range(0, len(px), 2))
with open(OUT, "wb") as f:
    f.write(struct.pack("<II", 0x10, 0x08))
    f.write(struct.pack("<IHHHH", 12 + 32, CX, CY, 16, 1) + struct.pack("<16H", *pal))
    f.write(struct.pack("<IHHHH", 12 + len(data), X, Y, w // 4, h) + data)
print("wrote", os.path.normpath(OUT))

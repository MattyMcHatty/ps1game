#!/usr/bin/env python3
"""
make_credits_atomic.py - the Atomic Rounds picture for the credits' unlock page.

    py tools/make_credits_atomic.py

textures/atomic_rnds.png has a soft edge and the PS1 has no partial alpha, so the
edge is blended onto the title's purple here, as make_title_logo.py does with the
logo. >>> RE-RUN IT IF TITLE_BG_* IN src/title.h CHANGES. <<<

The art is 15 colours as supplied, so 4bpp loses nothing. This TIM is the CREDITS'
copy, on a page only free while no room is loaded; the item's own icon, when New
Game Plus is built, is another TIM in a slot no room touches.
"""
import os, re, struct
from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SRC  = os.path.join(ROOT, "textures", "atomic_rnds.png")
OUT  = os.path.join(ROOT, "textures", "menus", "credits_atomic.tim")
X, Y, CX, CY = 704, 64, 672, 32          # src/credits_ovl.c, THE CREDITS' VRAM

with open(os.path.join(ROOT, "src", "title.h"), encoding="utf-8") as f:
    hdr = f.read()
bg = tuple(int(re.search(r"#define TITLE_BG_%s\s+(\d+)" % c, hdr).group(1))
           for c in "RGB")

art = Image.open(SRC).convert("RGBA")
pal, px = [0], []                        # entry 0 is the transparent one
for r, g, b, a in art.getdata():
    if a == 0:
        px.append(0)
        continue
    r, g, b = (bg[i] + ((c - bg[i]) * a + 127) // 255 for i, c in enumerate((r, g, b)))
    v = (r >> 3) | (g >> 3) << 5 | (b >> 3) << 10 or 0x8000    # 0x8000: opaque black
    if v not in pal:
        pal.append(v)
    px.append(pal.index(v))
assert len(pal) <= 16, "more than 16 colours: this wants 8bpp"
pal += [0] * (16 - len(pal))

w, h = art.size
data = bytes(px[i] | px[i + 1] << 4 for i in range(0, len(px), 2))
with open(OUT, "wb") as f:
    f.write(struct.pack("<II", 0x10, 0x08))
    f.write(struct.pack("<IHHHH", 12 + 32, CX, CY, 16, 1) + struct.pack("<16H", *pal))
    f.write(struct.pack("<IHHHH", 12 + len(data), X, Y, w // 4, h) + data)
print("wrote", os.path.normpath(OUT))

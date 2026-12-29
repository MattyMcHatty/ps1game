"""textures/anzu/anzu pillar.tim out of textures/underworld/column.tim.

    py tools/make_anzu_pillar_tim.py

The Anzu Pillars wear the column's art, with two changes: its place in VRAM (x768
y0, CLUT 672,483 - src/caged_pillars.c), and its SEPARATOR LINES FILLED. The sheet
has one see-through row between its slabs, which the pillar's UVs run across (v
1..26 and 40..64), so the first in-game pillar had a slot right through it at 17
and 50, and the edge rows 0 and 64 could show the same. Each takes the slab row
beside it."""
import os, struct
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
d = bytearray(open(os.path.join(ROOT, "textures/underworld/column.tim"), "rb").read())
assert struct.unpack_from("<I", d, 4)[0] == 9, "8bpp with a CLUT expected"
struct.pack_into("<2H", d, 12, 672, 483)
im = 8 + struct.unpack_from("<I", d, 8)[0]
struct.pack_into("<2H", d, im + 4, 768, 0)
w = struct.unpack_from("<H", d, im + 8)[0] * 2
px = im + 12
for row, like in ((0, 1), (17, 16), (50, 51), (64, 63)):
    for x in range(20, 108):
        d[px + row * w + x] = d[px + like * w + x]
open(os.path.join(ROOT, "textures/anzu/anzu pillar.tim"), "wb").write(d)
print("ok")

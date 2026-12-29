"""Re-export the ANZU ENRAGED (the Anzu fight's second stage) from
"blender models/Underworld/Anzu Enraged.blend".

    blender -b "blender models/Underworld/Anzu Enraged.blend" ^
        --python-exit-code 1 -P tools/export_anzu_enraged.py

Then convert the mesh (the skin must already be at textures/anzu/anzu enraged.tim):

    smxlink -tp textures\\anzu -o assets\\bosses\\Anzu\\anzu_enraged.smd ^
            assets\\bosses\\Anzu\\anzu_enraged.smx

tools/export_anzu.py's method (flat shading, clips baked PVA2) and its functions;
read that file for the reasons.

>>> BUT NOT ITS fix_winding(). <<< That needs a CLOSED body, and this one is four
shells with 69 open edges: it reversed 24 good faces and turned one shell inside
out. The blend's own winding is right as it is
(py tools/check_model_winding.py --weld assets/bosses/Anzu/anzu_enraged.smd).

>>> THE NAME: "Anzu Enraged.smx" IS THE USER'S OWN EXPORT, and Windows does not
tell it from anzu_enraged.smx by case but does by the space. Never write it. <<<

THE SCALE is ENRAGED_SCALE below: the blend is 2.59 x 1.90 x 1.30 (wings, height,
depth), so 400 makes it 1037 wide and 760 tall beside pillars of 800. Change it
and re-read the box this prints into src/anzu_enraged.h.

Its origin is AT ITS FEET (lowest vertex y=0), unlike the Emergent's.

THREE CLIPS, made by tools/anim_anzu_enraged.py at 30 fps and baked at 15 (step 2,
the frames that script keys). The bind pose is frame 1 of fly_idle, the clip it
rests on (tools/ANIMATING_A_3D_MODEL.txt mistake 2). Each range stops one step
short of the frame its loop repeats: 29 is 1, the dive's 39 is 23, the
outstretched's 39 is 15. Change a range and re-read the frame numbers in
src/anzu_enraged.h. Then: py tools/gen_anzu_enraged_nocull.py
"""
import bpy, os, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import export_anzu as ea

SMX_OUT = "anzu_enraged"
BIND_ACTION = "fly_idle"
ENRAGED_SCALE = 400.0
CLIPS = [       # (pva basename, blender action, first, last, step)
    ("anzu_enr_idle", "fly_idle",     1, 27, 2),
    ("anzu_enr_dive", "dive",         1, 37, 2),
    ("anzu_enr_out",  "outstretched", 1, 37, 2),
]


def pack32(path):
    """PVA2 -> PVA3: a vertex in one 32-bit word, x 11 bits | y 11 | z 10, each
    from the clip's own least (three int16 and a pad, after the 12-byte header).
    NOTHING IS LOST: the body spans 1280 x 1044 x 820 whole units. It is what makes
    the clips fit: 169 KB as PVA2, of about 175 free. src/anzu_enraged.c reads it."""
    d = open(path, "rb").read()
    assert d[:4] == b"PVA2"
    n = struct.unpack_from("<H", d, 4)[0] * struct.unpack_from("<H", d, 6)[0]
    v = [struct.unpack_from("<hhh", d, 12 + 6 * i) for i in range(n)]
    lo = [min(p[i] for p in v) for i in range(3)]
    for i, bits in enumerate((11, 11, 10)):
        if max(p[i] for p in v) - lo[i] >= 1 << bits:
            raise RuntimeError("%s: axis %d does not fit in %d bits" % (path, i, bits))
    out = b"PVA3" + d[4:12] + struct.pack("<hhhh", *lo, 0) + b"".join(
        struct.pack("<I", (x - lo[0]) | (y - lo[1]) << 11 | (z - lo[2]) << 22)
        for x, y, z in v)
    open(path, "wb").write(out)
    return len(out)


def main():
    sc = bpy.context.scene
    obj = bpy.data.objects[ea.MESH]
    # The blend was saved in edit mode, where a mesh cannot be written to.
    if bpy.context.view_layer.objects.active and bpy.context.object.mode != 'OBJECT':
        bpy.ops.object.mode_set(mode='OBJECT')
    for p in obj.data.polygons:
        p.use_smooth = False
    obj.data.update()
    if BIND_ACTION:
        ea.set_action(obj, BIND_ACTION)
        sc.frame_set(1)
    path = os.path.join(ea.OUT_DIR, SMX_OUT + ".smx")
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_test.smx(filepath=path, exp_scale=ENRAGED_SCALE, exp_tex_size=128,
                            exp_applyModifiers=True, exp_writeNormals=True)
    print("@@@ SMX %s  (%d verts)" % (SMX_OUT, len(obj.data.vertices)))
    for base, action, fs, fe, step in CLIPS:
        ea.set_action(obj, action)
        out = os.path.join(ea.OUT_DIR, base + ".pva")
        ea.pva.export(obj, out, ENRAGED_SCALE, fs, fe, None, True, step=step, pack=True)
        n = pack32(out)
        print("@@@ PVA %-14s %7d bytes" % (base, n))


main()

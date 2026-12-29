"""Re-export the ANZU EMERGENT (the Anzu fight's first stage) and its two clips
from "blender models/Underworld/Anzu Emergent.blend".

    blender -b "blender models/Underworld/Anzu Emergent.blend" -P tools/export_anzu.py

Then convert the mesh (the skin must already be at textures/anzu/anzu emergent.tim):

    smxlink -tp textures\\anzu -o assets\\bosses\\Anzu\\anzu_emergent.smd ^
            assets\\bosses\\Anzu\\anzu_emergent.smx

tools/export_lamashtu.py with the names changed, and for its reasons:

  1. THE .smd's BIND POSE MUST BE FRAME 1 OF THE CLIP IT RESTS ON (dog_idle).
     The SMX exporter applies modifiers, so it bakes whatever pose the armature
     is in at export time (tools/ANIMATING_A_3D_MODEL.txt mistake 2).
  2. EVERY CLIP IS BAKED PACKED, 32 BITS A VERTEX (PVA3, pack32 below).
  3. THE STEP IS PER CLIP (below): the blend is authored at 30 fps.

THE BLEND CAME FROM MESHY (Dec 2026): one 440-vertex mesh `geometry_0`, smooth-
skinned (up to 4 influences) to a 37-bone `purebind_armature` that carries the
FBX import's 90-degree X rotation. Both exporters bake matrix_world, so that
rotation is already in the numbers. Its two
actions, NO NLA: `dog_idle` (1..49, a
true loop - frame 49 is frame 1 and the bake drops it) and `cat_run` (1..23,
whose last frame is NOT the first: it loops by wrapping 23 -> 1).

>>> SCALE IS NOT 100. <<< Meshy exported the lion about one metre long (96 x 58
x 33 PS1 units at the usual 100), a house cat beside a 2.5 m zombie in a 48 m
cage. ANZU_SCALE below makes it ~6.7 m nose to tail and ~4 m to the top of its
mane. Change that ONE number to resize it, re-run both steps, and re-read the
union boxes this prints into src/anzu.h. Doing it here rather than with a GTE
scale also keeps the int16 vertices from being quantised at 1-unit steps on a
60-unit model.

The lion faces -Z (the head is on blender -Y), as Lamashtu does, and its
origin is at its MIDDLE: the feet hang ~205 below it at this scale.
"""
import bpy, os, struct, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_DIR = os.path.join(ROOT, "assets", "bosses", "Anzu")

sys.path.insert(0, os.path.join(ROOT, "tools"))
import io_export_pva as pva
import io_export_smx_v3 as smx
try:
    smx.register()
except Exception:
    pass          # already registered when run inside a configured Blender

MESH = "geometry_0"
# NOT "Anzu Emergent.smx": that is the user's own Blender export, kept as it is.
SMX_OUT = "anzu_emergent"
BIND_ACTION = "dog_idle"

ANZU_SCALE = 700.0

# (pva basename, blender action, first, last, step or sample list). The order is src/anzu.h's
# AnzuClip. ALL FOUR ARE RESIDENT AT ONCE in the Bird Cage, so the rates are what
# makes them fit: step 3 of 30 fps = 10 fps played (6 ticks). The run is the fast
# one and gets 15 (4 ticks): its loop is 23 frames, which no step divides, so it
# is 12 EVEN samples with fractional times instead (a stepped run hitches at the
# wrap). At all 23 frames the four fitted with 8 KB to spare - measured, and too
# little to build a fight in.
# >>> THE FIRST FRAMES ARE CHOSEN SO THE FRAMES THAT MATTER ARE SAMPLED. <<<
#   idle    1..46: the next would be 49, which is frame 1 again.
#   breath  2..44: hits 17, where the hold loop starts; the next would be 47,
#           which is 17 again.
#   slam    2..65: hits 53, where the paws land.
# Move a start or a step and re-read ANZ_BREATH_HOLD and ANZ_SLAM_HIT.
CLIPS = [
    ("anzu_idle",   "dog_idle",     1, 46, 3),
    ("anzu_run",    "cat_run",      1, 23, [1 + 23 * i / 12.0 for i in range(12)]),
    ("anzu_breath", "breath_poise", 2, 44, 3),
    ("anzu_slam",   "rear_slam",    2, 65, 3),
]


def armature_of(obj):
    for m in obj.modifiers:
        if m.type == 'ARMATURE' and m.object:
            return m.object
    return obj.parent


def set_action(obj, action_name):
    """tools/export_lamashtu.py's: the action on the armature, the NLA muted,
    the action's first slot assigned (Blender 4.4+)."""
    arm = armature_of(obj)
    if arm is None:
        raise RuntimeError("no armature drives %s" % obj.name)
    if arm.animation_data is None:
        arm.animation_data_create()
    for t in arm.animation_data.nla_tracks:
        t.mute = True
    arm.animation_data.action = bpy.data.actions[action_name]
    act = arm.animation_data.action
    if hasattr(act, "slots") and len(act.slots):
        arm.animation_data.action_slot = act.slots[0]
    if obj.animation_data:
        obj.animation_data.action = None
    return arm


def fix_winding(obj):
    """>>> DO NOT USE RECALCULATE OUTSIDE ON THIS MESH; THIS IS ITS SAFE FORM. <<<

    Meshy SPLITS THE MESH AT EVERY UV SEAM: 440 vertices but only 219 distinct
    positions, so the lion is 30 OPEN islands (its UV islands), not one closed
    body. Two consequences, both found the hard way (Dec 2026):
      - tools/check_model_winding.py measures volume PER SHELL, which means
        nothing on an open island: it called 10 of the 30 inside-out on a mesh
        whose winding was in fact perfectly consistent. A false alarm here.
      - Blender's Recalculate Outside works one connected piece at a time, so
        on a split mesh it GUESSES per island - and it broke 81 edges of the
        correct mesh. Never run it on this blend.

    The right test, and the right fix, are on the WELDED body (closed and
    manifold: 0 open edges). So: weld a COPY by position, recalculate THAT, and
    reverse every face of the real mesh whose normal disagrees with its welded
    twin. On Meshy's export that reverses 0 faces; it stays as a guard for a
    re-export. Reversing only changes the order of a face's
    corners - no vertex moves or is renumbered - so the .pva clips, which index
    vertices, still line up with the .smd. In memory only; the .blend is never
    saved. Verify with the weld check described in src/anzu.h."""
    import bmesh
    me = obj.data
    bm = bmesh.new()
    bm.from_mesh(me)
    fid = bm.faces.layers.int.new("anz_fid")
    for i, f in enumerate(bm.faces):
        f[fid] = i
    welded = bm.copy()
    wfid = welded.faces.layers.int.get("anz_fid")
    bmesh.ops.remove_doubles(welded, verts=welded.verts, dist=1e-5)
    bmesh.ops.recalc_face_normals(welded, faces=welded.faces)
    bm.faces.ensure_lookup_table()
    flip = []
    for wf in welded.faces:
        f = bm.faces[wf[wfid]]
        if f.normal.dot(wf.normal) < 0:
            flip.append(f)
    if flip:
        bmesh.ops.reverse_faces(bm, faces=flip)
    bm.faces.layers.int.remove(fid)
    bm.to_mesh(me)
    me.update()
    bm.free()
    welded.free()
    print("@@@ WINDING: %d of %d faces reversed to match the welded mesh"
          % (len(flip), len(me.polygons)))


def pack32(path):
    """PVA2 -> PVA3: a vertex in one 32-bit word, x 11 bits | y 11 | z 10, each
    from the clip's own least (three int16 and a pad, after the 12-byte header).
    NOTHING IS LOST: the body spans 1280 x 1044 x 820 whole units. It is what makes
    the clips fit: the Enraged's three were 169 KB as PVA2, of about 175
    free; the Emergent's four 171,648, now 114,464. src/anzu_model.c reads it."""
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
    os.makedirs(OUT_DIR, exist_ok=True)
    obj = bpy.data.objects[MESH]

    # >>> FLAT, NOT SMOOTH. <<< Meshy marks every face smooth, and the SMX
    # exporter then writes shading="S": smxlink emits Gouraud prims with a
    # normal index per corner, stride 36, the colour at +20 and the UVs at +24 -
    # not the flat layout (colour +16, UVs +20, tpage +28) that src/anzu.c and
    # every other model draw read. The draw is unlit and the disc copy has no
    # normals (pack_models.py), so smooth buys nothing and costs 8 bytes a prim.
    # In memory only; the .blend is never saved.
    for p in obj.data.polygons:
        p.use_smooth = False
    obj.data.update()

    fix_winding(obj)

    print("\n@@@ BIND-POSE MESH (frame 1 of %s) at scale %g" % (BIND_ACTION, ANZU_SCALE))
    set_action(obj, BIND_ACTION)
    sc.frame_set(1)
    path = os.path.join(OUT_DIR, SMX_OUT + ".smx")
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_test.smx(filepath=path, exp_scale=ANZU_SCALE, exp_tex_size=128,
                            exp_applyModifiers=True, exp_writeNormals=True)
    print("@@@ SMX %s  (%d verts)" % (SMX_OUT, len(obj.data.vertices)))

    total = 0
    for base, action, fs, fe, step in CLIPS:
        samples = None
        if isinstance(step, list):
            samples, step = step, 2          # 2: the 15 fps the header is stamped
        elif (fe - fs) % step:
            raise RuntimeError("%s: %d..%d is not a whole number of steps of %d"
                               % (base, fs, fe, step))
        set_action(obj, action)
        out = os.path.join(OUT_DIR, base + ".pva")
        n = pva.export(obj, out, ANZU_SCALE, fs, fe, None, True, step=step,
                       pack=True, samples=samples)
        n = pack32(out)
        total += n
        print("@@@ PVA %-12s <- %-10s %3d..%-3d step %d %7d bytes"
              % (base, action, fs, fe, step, n))
    print("\n@@@ TOTAL PVA %d bytes (%.1f KB)" % (total, total / 1024.0))


if __name__ == "__main__":      # tools/export_anzu_enraged.py imports this file
    main()

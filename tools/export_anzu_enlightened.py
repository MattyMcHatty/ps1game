"""Re-export the ANZU ENLIGHTENED (the Anzu fight's third stage) from
"blender models/Underworld/Anzu Enlightened.blend".

    blender -b "blender models/Underworld/Anzu Enlightened.blend" ^
        --python-exit-code 1 -P tools/export_anzu_enlightened.py

Then convert the mesh (the skin must already be at
textures/anzu/anzu enlightened.tim), and find its open sheets:

    smxlink -tp textures\\anzu -o assets\\bosses\\Anzu\\anzu_enlightened.smd ^
            assets\\bosses\\Anzu\\anzu_enlightened.smx
    py tools/gen_anzu_enraged_nocull.py enlightened

tools/export_anzu_enraged.py's method, and tools/export_anzu.py's functions; read
those for the reasons. "Anzu Enlightened.smx", with the space, is the user's own
export: never write it.

THREE CLIPS, made by tools/anim_anzu_enlightened.py at 30 fps and baked at 15 (step
2, the frames that script keys). Each stops one step short of the frame its loop
repeats: float's 41 is 1, and the holds' 55 is 15. The bind pose is frame 1 of
float, which glide and raise start from too. Change a range and re-read the frame
numbers in src/anzu_enlightened.h, and the box and the points this prints.
"""
import bpy, os, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import export_anzu as ea

MESH = "Mesh_0"
SMX_OUT = "anzu_enlightened"
SCALE = 400.0                           # the Enraged's
CLIPS = [       # (pva basename, blender action, first, last, step)
    ("anzu_enl_float", "float", 1, 39, 2),
    ("anzu_enl_glide", "glide", 1, 53, 2),
    ("anzu_enl_raise", "raise", 1, 53, 2),
]
# What the opening's camera looks at: the vertices that lean most on these bones.
POINTS = [("tail", ("Tail_5", "Tail_6")), ("head", ("mixamorig:Head",)), ("halo", ("Halo",)),
          ("staff", ("Staff",)), ("right wing", ("Wing_R_",)), ("body", ("mixamorig:Spine",))]


def main():
    sc = bpy.context.scene
    obj = bpy.data.objects[MESH]
    if bpy.context.view_layer.objects.active and bpy.context.object.mode != 'OBJECT':
        bpy.ops.object.mode_set(mode='OBJECT')
    for p in obj.data.polygons:
        p.use_smooth = False
    obj.data.update()
    # Two hip vertices came out of the rig with no weight (rig_anzu_enlightened.py's
    # chain(), fixed since): they stood still while the body leaned. In memory only.
    loose = [v.index for v in obj.data.vertices if not v.groups]
    if loose:
        obj.vertex_groups["mixamorig:Hips"].add(loose, 1.0, 'REPLACE')
        print("@@@ no weight, given to the hips:", loose)
    ea.set_action(obj, "float")
    sc.frame_set(1)
    path = os.path.join(ea.OUT_DIR, SMX_OUT + ".smx")
    for o in bpy.context.view_layer.objects:
        o.select_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_test.smx(filepath=path, exp_scale=SCALE, exp_tex_size=128,
                            exp_applyModifiers=True, exp_writeNormals=True)
    bone = [obj.vertex_groups[max(v.groups, key=lambda g: g.weight).group].name
            for v in obj.data.vertices]
    print("@@@ SMX %s  (%d verts)" % (SMX_OUT, len(bone)))
    for base, action, fs, fe, step in CLIPS:
        ea.set_action(obj, action)
        out = os.path.join(ea.OUT_DIR, base + ".pva")
        ea.pva.export(obj, out, SCALE, fs, fe, None, True, step=step, pack=True)
        n = ea.pack32(out)
        d = open(out, "rb").read()
        nv, nf = struct.unpack_from("<HH", d, 4)
        lo = struct.unpack_from("<hhh", d, 12)
        w = struct.unpack_from("<%dI" % (nv * nf), d, 20)
        v = [((k & 2047) + lo[0], (k >> 11 & 2047) + lo[1], (k >> 22) + lo[2]) for k in w]
        print("@@@ PVA %-16s %2d frames %6d bytes, box %s" % (
            base, nf, n, [(min(a), max(a)) for a in zip(*v)]))
        if base == CLIPS[0][0]:
            print("@@@    bones", sorted({b: bone.count(b) for b in bone}.items()))
        for name, bones in POINTS:
            q = [v[i] for i in range(nv) if bone[i].startswith(bones)]
            if q: print("@@@    %-10s frame 0 %s" % (name, [(min(a), max(a)) for a in zip(*q)]))


main()

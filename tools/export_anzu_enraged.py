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

NO CLIPS YET. The mesh is exported in the pose the blend is saved in, which is
the user's export's. When there are clips, add rows to CLIPS and set BIND_ACTION
(tools/ANIMATING_A_3D_MODEL.txt mistake 2: the bind pose must be frame 1 of the
clip it rests on).
"""
import bpy, os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import export_anzu as ea

SMX_OUT = "anzu_enraged"
BIND_ACTION = None
ENRAGED_SCALE = 400.0
CLIPS = []      # (pva basename, blender action, first, last, step)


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
        n = ea.pva.export(obj, os.path.join(ea.OUT_DIR, base + ".pva"), ENRAGED_SCALE,
                          fs, fe, None, True, step=step, pack=True)
        print("@@@ PVA %-14s %7d bytes" % (base, n))


main()

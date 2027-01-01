"""Check a rigged FMV Anzu against the game's, clip by clip, from the saved files.

  blender -b --factory-startup -P tools/check_fmv_anzu.py -- Enraged [file.blend] [sheet_dir]

Prints @@ lines; with a sheet_dir, also a picture a clip: the game's model above, the
new one below, five moments across. FAIL lines make it exit 1."""
import bpy, os, subprocess, sys
import numpy as np
from mathutils import Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
a = sys.argv[sys.argv.index("--") + 1:]
name = a[0]
path = a[1] if len(a) > 1 else os.path.join(ROOT, "fmv", "models", "Anzu %s.blend" % name)
sheets = a[2] if len(a) > 2 else None
bad = []


def fail(t):
    bad.append(t)
    print("@@ FAIL", t)


bpy.ops.wm.open_mainfile(filepath=os.path.abspath(path))
sc = bpy.context.scene
new = next(o for o in bpy.data.objects if o.type == 'MESH')
narm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
mine = {x.name: x for x in bpy.data.actions}
for x in mine:
    mine[x].name = "new " + x
with bpy.data.libraries.load(os.path.join(ROOT, "blender models", "Underworld",
                                          "Anzu %s.blend" % name)) as (s, d):
    d.objects = [o for o in s.objects if o not in ("Camera", "Light", "Icosphere")]
    d.actions = list(s.actions)
for o in d.objects:
    sc.collection.objects.link(o)
old = next(o for o in d.objects if o.type == 'MESH')
oarm = next(o for o in d.objects if o.type == 'ARMATURE')
theirs = {x.name: x for x in d.actions}
missing = [x for x in theirs if x not in mine and not x.startswith("rest")]
if missing:
    fail("clips missing: %s" % missing)
if [b.name for b in narm.data.bones] != [b.name for b in oarm.data.bones]:
    fail("bones differ")
sums = [sum(g.weight for g in v.groups) for v in new.data.vertices]
print("@@ %s: %d vertices, %d faces, %d bones, weights sum %.3f..%.3f, images %s" % (
    name, len(sums), len(new.data.polygons), len(narm.data.bones), min(sums), max(sums),
    [(i.name, i.size[0]) for i in new.data.materials[0].node_tree.nodes
     if i.type == 'TEX_IMAGE' for i in [i.image]]))
if min(sums) < .99:
    fail("unweighted vertices")


def use(arm, act):
    arm.animation_data.action = act
    if len(act.slots):
        arm.animation_data.action_slot = act.slots[0]


def verts(o):
    e = o.evaluated_get(bpy.context.evaluated_depsgraph_get())
    me = e.to_mesh()
    c = np.empty(len(me.vertices) * 3, 'f')
    me.vertices.foreach_get("co", c)
    e.to_mesh_clear()
    M = np.array(o.matrix_world)
    return c.reshape(-1, 3) @ M[:3, :3].T + M[:3, 3]


narm.data.pose_position = 'REST'
bpy.context.view_layer.update()
R = verts(new)
size = (R.max(0) - R.min(0)).max()
narm.data.pose_position = 'POSE'
E = np.array([e.vertices[:] for e in new.data.edges])
L0 = np.linalg.norm(R[E[:, 0]] - R[E[:, 1]], axis=1)
# The staff must not bend: the distance of everything on it from its foot and its top.
pole = np.nonzero((R[:, 0] < -.18) & (R[:, 1] < -.10) & ((R[:, 2] < 1.2) | (R[:, 2] > 1.5)))[0] \
    if name == "Enlightened" else []
if len(pole):
    ends = pole[R[pole, 2].argmin()], pole[R[pole, 2].argmax()]
for x in sorted(mine):
    if x not in theirs:
        continue
    use(narm, mine[x])
    use(oarm, theirs[x])
    lo, hi = (int(round(v)) for v in theirs[x].frame_range)
    if tuple(int(round(v)) for v in mine[x].frame_range) != (lo, hi):
        fail(x + ": length differs")
    turn, worst, grow = 0, (0, 0, None), None
    floor, bent = [], 0
    for f in range(lo, hi + 1):
        sc.frame_set(f)
        for b in narm.pose.bones:
            p, q = (A.matrix_world @ A.pose.bones[b.name].matrix for A in (narm, oarm))
            ang = np.degrees(p.to_quaternion().rotation_difference(q.to_quaternion()).angle)
            ang = min(ang, 360 - ang)
            toe = name == "Enraged" and 31 <= int(b.name[-3:]) <= 54 \
                if b.name.startswith("Bone_") else False
            if not toe and ang > turn:
                turn = ang
        P = verts(new)
        g = np.linalg.norm(P[E[:, 0]] - P[E[:, 1]], axis=1) - L0
        grow = g if grow is None else np.maximum(grow, g)
        floor.append((verts(old)[:, 2].min(), P[:, 2].min()))
        for e in ends if len(pole) else ():
            bent = max(bent, abs(np.linalg.norm(P[pole] - P[e], axis=1)
                                 - np.linalg.norm(R[pole] - R[e], axis=1)).max())
        if f == lo:
            first = P
    fl = np.array(floor)
    k = grow.argsort()[::-1][:4]
    print("@@ %-13s %2d-%2d  bones off by %.2f deg at most; lowest point game %.3f..%.3f "
          "new %.3f..%.3f; last/first gap %.4f" % (x, lo, hi, turn, fl[:, 0].min(),
          fl[:, 0].max(), fl[:, 1].min(), fl[:, 1].max(), abs(P - first).max()))
    print("@@     edges stretched over 4%% of body: %d; worst %s" % (
        (grow > .04 * size).sum(),
        ["%.2f at %s" % (grow[i] / size, R[E[i, 0]].round(2).tolist()) for i in k]))
    if len(pole):
        print("@@     staff out of true by %.4f (%d vertices)" % (bent, len(pole)))
        if bent > .002:
            fail(x + ": the staff bends")
    if turn > .5:
        fail(x + ": bones do not follow the game's")
    if not sheets:
        continue
    os.makedirs(sheets, exist_ok=True)
    cam = bpy.data.objects.get("chk") or bpy.data.objects.new("chk", bpy.data.cameras.new("chk"))
    if cam.name not in sc.collection.objects:
        sc.collection.objects.link(cam)
    sc.camera = cam
    sc.render.engine = 'BLENDER_WORKBENCH'
    sc.display.shading.light = 'STUDIO'
    sc.display.shading.color_type = 'TEXTURE'
    sc.render.resolution_x = sc.render.resolution_y = 380
    cam.data.type = 'ORTHO'
    cam.data.ortho_scale = size * 1.25
    shots = []
    for o in (old, new):
        old.hide_render, new.hide_render = o is new, o is old
        for i in range(5):
            f = lo + round((hi - lo) * i / 5)
            sc.frame_set(f)
            v = verts(new)
            mid = Vector(((v.max(0) + v.min(0)) / 2).tolist())
            cam.location = mid + Vector((1, -1.3, .4)).normalized() * 20
            cam.rotation_euler = (mid - cam.location).to_track_quat('-Z', 'Y').to_euler()
            p = os.path.join(sheets, "_%s_%s_%d_%d.png" % (name, x, o is new, i))
            sc.render.filepath = p
            bpy.ops.render.render(write_still=True)
            shots.append(p)
    args = ["ffmpeg", "-v", "error", "-y"]
    for p in shots:
        args += ["-i", p]
    subprocess.run(args + ["-filter_complex", "[0][1][2][3][4]hstack=5[a];[5][6][7][8][9]"
                   "hstack=5[b];[a][b]vstack", os.path.join(sheets, "%s_%s.png" % (name, x))],
                   check=True)
    for p in shots:
        os.remove(p)
print("@@", "FAILED: %d" % len(bad) if bad else "all checks pass")
sys.exit(bool(bad))

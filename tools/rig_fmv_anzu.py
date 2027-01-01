"""Give a high-poly FMV Anzu the skeleton, weights and clips of the game's own.

  blender -b --factory-startup -P tools/rig_fmv_anzu.py -- Enraged [out.blend]

Reads   fmv/models/unrigged/Anzu <Name>.blend        (the model as it arrived)
        blender models/Underworld/Anzu <Name>.blend  (rig and clips; not changed)
Writes  fmv/models/Anzu <Name>.blend, or [out.blend]

The new models stand in other poses than the old, so weights cannot just be copied:
  1. tools/fmv_rig_fit.py poses the old mesh until it lies on the new one.
  2. That pose becomes the new skeleton's rest pose, and weights cross over.
  3. Every clip is baked again, a key a frame, each bone pointing where it did in
     the game. Bones in OWN_SHAPE keep the new mesh's shape and only take the bend.
Everything ends up at the game model's size and place, facing -Y, feet or tail at
the height they had. Check with tools/check_fmv_anzu.py.
"""
import bpy, os, sys
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import fmv_rig_fit as K

# size: new units -> old. skip: one-pose leftovers that are not clips.
CONF = {"Emergent": dict(size=.97, skip=()),
        "Enlightened": dict(size=1.0, skip=()),
        "Enraged": dict(size=2.55, skip=("rest", "rest.001"))}
# Enraged only, in the scaled mesh's units. Its tail is straight and far longer.
TAIL = ("Bone_015", "Bone_014", "Bone_013", "Bone_012", "Bone_011")
TAIL_AT = [(0, -.64, .87), (0, -.26, .67), (0, .13, .46), (0, .51, .39),
           (0, .84, .49), (0, 1.07, .87)]
ANKLE = {"mixamorig:LeftFoot": (.33, -.59, .26), "mixamorig:RightFoot": (-.33, -.59, .26)}
# First bone of each toe -> its claw tip: inner, middle, outer, hind.
TOES = {"Bone_036": (.261, -.851, .02), "Bone_033": (.445, -.851, .0),
        "Bone_039": (.537, -.718, .017), "Bone_042": (.308, -.436, .098),
        "Bone_045": (-.323, -.856, .045), "Bone_048": (-.476, -.847, .087),
        "Bone_051": (-.55, -.72, .03), "Bone_054": (-.28, -.446, .1)}


def meshes():
    return [o for o in bpy.data.objects if o.type == 'MESH' and o.name != 'Icosphere']


def world(o):
    me = o.data
    me.calc_loop_triangles()
    return (np.array([o.matrix_world @ v.co for v in me.vertices]),
            np.array([t.vertices[:] for t in me.loop_triangles]))


def use(arm, act):
    arm.animation_data.action = act
    if len(act.slots):
        arm.animation_data.action_slot = act.slots[0]


def fit(name, rest, tails, parent, names, V, F, W, NV, NF):
    """-> the fitted skeleton, and the bones whose new direction is the design's."""
    n = len(names)
    f = K.Fit(rest, tails, parent, V, F, W)
    bend, shift, marks, own = np.ones(n), np.full(n, .05), [], set()
    shift[0] = 1e-6
    if name == "Enraged":
        ix = names.index
        ch = [ix(b) for b in TAIL]
        at = [np.array(p) for p in TAIL_AT]
        marks = [(j, 'head', p) for j, p in zip(ch, at)]
        marks += [(ix(b), 'head', np.array(p)) for b, p in ANKLE.items()]
        f.lay(ch, at)
        bend[ch], shift[ch] = .02, 1e-4
        f.run(NV, NF, 12, bend * 3e-3, shift, marks, .3, (.5, .3))
    f.run(NV, NF, 15, bend * 1e-3, shift, marks, .003, (.25, .1))
    f.run(NV, NF, 15, bend * 3e-4, shift * .2, (), 0, (.1, .05))
    if name == "Enraged":
        f.lay(ch, at)
        # The flame stands up in both: turn it about the vertical only.
        j = ch[-1]
        d = tails[j] - rest[j][:3, 3]
        f.R[j] = K.rodrigues(np.array([0, 0, np.arctan2(d[0], d[1])])) @ f.R0[j]
        for b, tip in TOES.items():
            j = ix(b)
            a, t = f.P[parent[j]], np.array(tip)
            up = np.array([0, 0, .05])
            f.lay([j, j + 1, j + 2], [a + (t - a) * .3 + up * .3, a + (t - a) * .6 + up,
                                      a + (t - a) * .87 + up, t])
            own |= {j, j + 1, j + 2}
    print("@@ fit: old->new mean %.4f, 95%% %.4f; new->old mean %.4f, 95%% %.4f" % f.score(
        BVHTree.FromPolygons([Vector(v) for v in NV], [tuple(x) for x in NF]), NV))
    return f, own


def weigh(f, NV, NF):
    """New mesh weights: read off the fitted old surface, then smoothed along the
    new one. A loose piece (a spark, a fang) gets one weighting, so it stays rigid."""
    LV = f.skin(f.V, f.W)
    t = LV[f.F]
    ln = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    ln /= np.linalg.norm(ln, axis=1)[:, None] + 1e-12
    vn = np.zeros_like(NV)
    u = NV[NF]
    fn = np.cross(u[:, 1] - u[:, 0], u[:, 2] - u[:, 0])
    for k in range(3):
        np.add.at(vn, NF[:, k], fn)
    vn /= np.linalg.norm(vn, axis=1)[:, None] + 1e-12
    tree = BVHTree.FromPolygons([Vector(v) for v in LV], [tuple(x) for x in f.F])
    W = np.zeros((len(NV), f.n))
    for i, p in enumerate(NV):
        co, _, fi, d = tree.find_nearest(Vector(p))
        if ln[fi] @ vn[i] < 0:                       # the far side of something thin
            for c2, _, f2, d2 in tree.find_nearest_range(Vector(p), d * 1.5 + .01):
                if ln[f2] @ vn[i] > .3:
                    co, fi = c2, f2
                    break
        a, b, c = LV[f.F[fi]]
        m = np.stack([b - a, c - a], 1)
        s = np.clip(np.linalg.lstsq(m, np.array(co) - a, rcond=None)[0], 0, 1)
        bc = np.array([max(0, 1 - s.sum()), s[0], s[1]])
        W[i] = bc / bc.sum() @ f.W[f.F[fi]]
    E = np.unique(np.sort(np.concatenate([NF[:, :2], NF[:, 1:], NF[:, ::2]]), 1), axis=0)
    deg = np.bincount(E.ravel(), minlength=len(NV))[:, None]
    for _ in range(4):
        s = np.zeros_like(W)
        np.add.at(s, E[:, 0], W[E[:, 1]])
        np.add.at(s, E[:, 1], W[E[:, 0]])
        W = .5 * W + .5 * s / np.maximum(deg, 1)
    lab = np.arange(len(NV))
    while True:
        m = np.minimum(lab[E[:, 0]], lab[E[:, 1]])
        new = lab.copy()
        np.minimum.at(new, E[:, 0], m)
        np.minimum.at(new, E[:, 1], m)
        if (new == lab).all():
            break
        lab = new
    for c in np.unique(lab):
        if (lab == c).sum() < 60:
            W[lab == c] = W[lab == c].mean(0)
    low = np.sort(W, 1)[:, -4][:, None]
    W[(W < low) | (W < .02)] = 0
    return W / W.sum(1)[:, None]


def tidy_enlightened(names, V, W):
    """What nearness gets wrong on the Enlightened: things that lie against each other
    but do not move together."""
    M = "mixamorig:"
    ix = names.index
    x, y, z = V.T
    # The open hand hangs by the hip fin: no hip in the hand, no hand in the hip.
    arm = [ix(M + b) for b in ("LeftArm", "LeftForeArm", "LeftHand")]
    rest = [j for j in range(len(names)) if j not in arm]
    low = (x > .18) & (y < -.03) & (z < 1.25)
    mine = low & (W[:, arm].sum(1) > .5)
    W[np.ix_(mine, rest)] = 0
    W[np.ix_(low & ~mine, arm)] = 0
    # Below the wrist it is all hand (the game's few vertices had to share).
    t = np.clip((1.07 - z) / .07, 0, 1)
    for i in np.nonzero(mine & (t > 0))[0]:
        k = W[i].sum()
        W[i] *= (1 - t[i])
        W[i, ix(M + "LeftHand")] += k * t[i]
    # The ring is solid, and the neck feathers through it are not ring.
    h = ix("Halo")
    ring = W[:, h] >= .5
    W[ring] = 0
    W[ring, h] = 1
    W[~ring, h] = 0
    W[staff(V)] = 0
    W[staff(V), ix("Staff")] = 1
    return W / W.sum(1)[:, None]


def staff(V):
    """Shaft, head and foot of the staff, all but what the fist is round."""
    x, y, z = V.T
    return (y < -.10) & (((abs(x + .234) < .03) & (z < 1.2)) | ((x < -.16) & (z < .25))
                         | ((x < -.16) & (z > 1.49)))


def main():
    a = sys.argv[sys.argv.index("--") + 1:]
    name, conf = a[0], CONF[a[0]]
    out = os.path.abspath(a[1]) if len(a) > 1 else \
        os.path.join(ROOT, "fmv", "models", "Anzu %s.blend" % name)
    bpy.ops.wm.open_mainfile(filepath=os.path.join(ROOT, "fmv", "models", "unrigged",
                                                   "Anzu %s.blend" % name))
    new = meshes()[0]
    with bpy.data.libraries.load(os.path.join(ROOT, "blender models", "Underworld",
                                              "Anzu %s.blend" % name)) as (s, d):
        d.objects = [o for o in s.objects if o not in ("Camera", "Light", "Icosphere")]
        d.actions = [x for x in s.actions if x not in conf["skip"]]
    sc = bpy.context.scene
    got = [o for o in d.objects if o]
    for o in got:
        sc.collection.objects.link(o)
    old = next(o for o in got if o.type == 'MESH')
    arm = next(o for o in got if o.type == 'ARMATURE')
    sc.render.fps = 30
    arm.data.pose_position = 'REST'
    bpy.context.view_layer.update()

    bones = arm.data.bones
    names = [b.name for b in bones]
    parent = [names.index(b.parent.name) if b.parent else -1 for b in bones]
    AW = np.array(arm.matrix_world)
    rest = np.array([AW @ np.array(b.matrix_local) for b in bones])
    tails = np.array([arm.matrix_world @ b.tail_local for b in bones])
    V, F = world(old)
    W = np.zeros((len(V), len(names)))
    gn = {g.index: g.name for g in old.vertex_groups}
    for v in old.data.vertices:
        for g in v.groups:
            if gn[g.group] in names:
                W[v.index, names.index(gn[g.group])] = g.weight
    W[W.sum(1) < .01, 0] = 1                         # two strays on the Enlightened
    W /= W.sum(1)[:, None]

    # The new mesh at the old one's size and height.
    M = Matrix.Scale(conf["size"], 4) @ new.matrix_world
    new.data.transform(M)
    new.matrix_world = Matrix.Identity(4)
    bpy.context.view_layer.update()
    NV, _ = world(new)
    lift = V[:, 2].min() - NV[:, 2].min()
    new.data.transform(Matrix.Translation((0, 0, lift)))
    NV, NF = world(new)

    f, own = fit(name, rest, tails, parent, names, V, F, W, NV, NF)
    NW = weigh(f, NV, NF)
    if name == "Enlightened":
        NW = tidy_enlightened(names, NV, NW)

    # Read every clip off the old skeleton while it still has its old rest pose.
    arm.data.pose_position = 'POSE'
    for t in arm.animation_data.nla_tracks:
        t.mute = True
    clips = {}
    for act in d.actions:
        use(arm, act)
        lo, hi = (int(round(x)) for x in act.frame_range)
        fr = []
        for k in range(lo, hi + 1):
            sc.frame_set(k)
            bpy.context.view_layer.update()
            fr.append([AW @ np.array(b.matrix) for b in arm.pose.bones])
        fr = np.array(fr)
        size = np.linalg.norm(fr[:, :, :3, :3], axis=2)
        assert abs(size / np.linalg.norm(rest[:, :3, :3], axis=1) - 1).max() < .01, "scaled bones"
        clips[act.name] = lo, fr

    # The fitted pose becomes the rest pose.
    wi = np.linalg.inv(AW)
    fitted = np.tile(np.eye(4), (len(names), 1, 1))
    fitted[:, :3, :3], fitted[:, :3, 3] = f.R, f.P
    arm.animation_data.action = None
    for o in bpy.context.view_layer.objects:
        o.select_set(o == arm)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode='EDIT')
    eb = arm.data.edit_bones
    for b in eb:
        b.use_connect = False
    for j, nm in enumerate(names):
        L = eb[nm].length
        eb[nm].matrix = Matrix(wi @ fitted[j])
        eb[nm].length = L
    bpy.ops.object.mode_set(mode='OBJECT')
    got_rest = np.array([AW @ np.array(arm.data.bones[x].matrix_local) for x in names])
    assert abs(got_rest - fitted).max() < 1e-3, "rest pose did not take"

    new.name = new.data.name = "Anzu " + name
    new.vertex_groups.clear()
    for j, nm in enumerate(names):
        g = new.vertex_groups.new(name=nm)
        for i in np.nonzero(NW[:, j])[0]:
            g.add([int(i)], float(NW[i, j]), 'REPLACE')
    new.parent = arm
    new.matrix_parent_inverse = arm.matrix_world.inverted()
    new.modifiers.new("Armature", 'ARMATURE').object = arm

    # Bake. D: how far each bone has turned from its rest, in world axes.
    R0, P0 = rest[:, :3, :3], rest[:, :3, 3]
    for b in arm.pose.bones:
        b.rotation_mode = 'QUATERNION'
    for nm, (lo, fr) in clips.items():
        src = bpy.data.actions[nm]
        src.name = "old " + nm
        act = bpy.data.actions.new(nm)
        act.use_fake_user = True
        arm.animation_data.action = act
        prev = {}
        for k, pose in enumerate(fr):
            Do = np.einsum('bij,bkj->bik', pose[:, :3, :3], R0)
            Dn = np.zeros_like(Do)
            m = np.tile(np.eye(4), (len(names), 1, 1))
            for j, p in enumerate(parent):
                if j in own:
                    Q = f.R[j] @ R0[j].T @ (f.R[parent[j]] @ R0[parent[j]].T).T
                    Dn[j] = Dn[p] @ Q @ Do[p].T @ Do[j] @ Q.T
                    m[j, :3, :3] = Dn[j] @ f.R[j]
                else:
                    m[j, :3, :3] = pose[j, :3, :3]
                    Dn[j] = pose[j, :3, :3] @ f.R[j].T
                if p < 0:
                    m[j, :3, 3] = f.P[j] + pose[j, :3, 3] - P0[j]
                else:
                    slide = pose[j, :3, 3] - pose[p, :3, 3] - Do[p] @ (P0[j] - P0[p])
                    m[j, :3, 3] = m[p, :3, 3] + Dn[p] @ (f.P[j] - f.P[p]) + slide
            for j, p in enumerate(parent):
                base = np.linalg.inv(got_rest[j]) @ (
                    got_rest[p] @ np.linalg.inv(m[p]) @ m[j] if p >= 0 else m[j])
                loc, q, _ = Matrix(base).decompose()
                b = arm.pose.bones[names[j]]
                if j in prev and prev[j].dot(q) < 0:
                    q.negate()
                prev[j] = q
                b.location, b.rotation_quaternion, b.scale = loc, q, (1, 1, 1)
                b.keyframe_insert("location", frame=lo + k)
                b.keyframe_insert("rotation_quaternion", frame=lo + k)
        bpy.data.actions.remove(src)
        print("@@ clip %-14s frames %d-%d" % (nm, lo, lo + len(fr) - 1))

    # Nothing of the old model stays but its skeleton.
    me = old.data
    bpy.data.objects.remove(old)
    bpy.data.meshes.remove(me)
    first = sorted(clips)[0]
    use(arm, bpy.data.actions[first])
    sc.frame_start, sc.frame_end = clips[first][0], clips[first][0] + len(clips[first][1]) - 1
    sc.frame_set(sc.frame_start)
    bpy.data.orphans_purge(do_recursive=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=out)
    print("@@ SAVED", out)


main()

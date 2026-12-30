"""Anzu Enlightened: builds the skeleton and the skin weights from scratch.

The auto-rig that came with the model read it as a person: the tail was one leg,
the left hand owned half a wing and the wings had no bones. build() replaces all
of it, inside the same armature object. tools/anim_anzu_enlightened.py calls it,
so the rig and the clip are always made together.

    Hips - Spine - Spine2 - Neck - Head, Halo
           Spine2 - Left/Right Shoulder - Arm - ForeArm - Hand (- Staff, right)
           Spine2 - Wing_<L|R>_Arm - _Inner, _Mid - _MidTip, _Outer - _OuterTip
    Hips - Tail_1 .. Tail_6         (5 and 6 are the fluke)

THE WINGS are modelled folded: up from the back to a peak (the wrist), then
feathers hanging down. So _Arm runs back -> peak, and three fans turn about the
peak. Opening them by different amounts spreads the wing.

THE MESH came split along every UV seam: 1070 vertices for 251 points, and a clip
stores every vertex on every frame. merge() welds them. UVs belong to the face
corners, so the texture does not move.

WEIGHTS go by position. The halo is the exception, and merge() leaves it a
separate piece: it touches the back of
the head, and the head has to turn without it. The right elbow touches the wing
too, but must stay joined: the hidden side of that join is painted brown.
"""
import bmesh, bpy, math
from mathutils import Vector

MESH, ARM = "Mesh_0", "SmartRigArmature"
M = "mixamorig:"
CX = .04                                  # the body's centre line

TAIL = [(.045, -.060, 1.06), (.055, -.062, .90), (.095, -.066, .74),
        (.165, -.055, .58), (.210, -.045, .39), (.172, -.032, .22),
        (.155, -.030, .02)]
WRIST = {1: Vector((.275, .080, 1.715)), -1: Vector((-.264, .100, 1.705))}
ROOT = {1: Vector((.130, .100, 1.420)), -1: Vector((-.070, .120, 1.400))}
# Where each fan of feathers points: its middle, then its tip.
FAN = {1: {"Inner": [(.215, .110, 1.12)],
           "Mid": [(.310, .090, 1.15), (.330, .075, .80)],
           "Outer": [(.400, .065, 1.15), (.450, .045, .70)]},
       -1: {"Inner": [(-.170, .140, 1.13)],
            "Mid": [(-.300, .130, 1.15), (-.335, .090, .75)],
            "Outer": [(-.410, .085, 1.20), (-.470, .045, .95)]}}
FAN_DEG = (-8.0, 2.0, 12.0)               # the fans' angles about the wrist


def bones():
    out = [(M + "Hips", None, (.04, -.05, 1.12), (.04, -.05, 1.20)),
           (M + "Spine", M + "Hips", (.04, -.05, 1.20), (.045, -.045, 1.33)),
           (M + "Spine2", M + "Spine", (.045, -.045, 1.33), (.05, -.025, 1.52)),
           (M + "Neck", M + "Spine2", (.05, -.025, 1.52), (.05, -.030, 1.60)),
           (M + "Head", M + "Neck", (.05, -.030, 1.60), (.05, -.040, 1.76)),
           ("Halo", M + "Neck", (.035, .030, 1.58), (.035, .030, 1.88)),
           (M + "LeftShoulder", M + "Spine2", (.10, -.05, 1.47), (.225, -.06, 1.465)),
           (M + "LeftArm", M + "LeftShoulder", (.225, -.060, 1.465), (.305, -.080, 1.215)),
           (M + "LeftForeArm", M + "LeftArm", (.305, -.080, 1.215), (.303, -.145, .995)),
           (M + "LeftHand", M + "LeftForeArm", (.303, -.145, .995), (.303, -.160, .94)),
           (M + "RightShoulder", M + "Spine2", (.00, .00, 1.42), (-.075, .015, 1.395)),
           (M + "RightArm", M + "RightShoulder", (-.075, .015, 1.395), (-.158, .075, 1.290)),
           (M + "RightForeArm", M + "RightArm", (-.158, .075, 1.290), (-.208, -.130, 1.300)),
           (M + "RightHand", M + "RightForeArm", (-.208, -.130, 1.300), (-.215, -.165, 1.300)),
           ("Staff", M + "RightHand", (-.215, -.146, 1.300), (-.215, -.146, 1.78))]
    for i in range(6):
        out.append(("Tail_%d" % (i + 1), "Tail_%d" % i if i else M + "Hips",
                    TAIL[i], TAIL[i + 1]))
    for s, n in ((1, "Wing_L_"), (-1, "Wing_R_")):
        out.append((n + "Arm", M + "Spine2", ROOT[s], WRIST[s]))
        for fan, pts in FAN[s].items():
            out.append((n + fan, n + "Arm", WRIST[s], pts[0]))
            if len(pts) > 1:
                out.append((n + fan + "Tip", n + fan, pts[0], pts[1]))
    return out


def smooth(a, b, x):
    t = max(0.0, min(1.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def chain(stops, z):
    """Weights down a chain. stops: [(bone, z where it takes over fully)...],
    falling z; blends linearly between neighbours."""
    if z >= stops[0][1]:
        return {stops[0][0]: 1.0}
    for (a, za), (b, zb) in zip(stops, stops[1:]):
        if z >= zb:
            t = (za - z) / (za - zb)
            # The same bone twice in a row: one key, so not {a: 1 - t, b: t}, which
            # left two vertices at exactly z 1.14 with no weight at all.
            return {a: 1.0} if a == b else {a: 1 - t, b: t}
    return {stops[-1][0]: 1.0}


BODY = [(M + "Neck", 1.56), (M + "Spine2", 1.44), (M + "Spine2", 1.36),
        (M + "Spine", 1.25), (M + "Hips", 1.14), (M + "Hips", 1.05)]
for _i in range(6):                       # each bone full at its own middle
    BODY.append(("Tail_%d" % (_i + 1), (TAIL[_i][2] + TAIL[_i + 1][2]) / 2))


def wing(p, s):
    d = s * (p.x - CX)
    v = p - WRIST[s]
    n = "Wing_L_" if s > 0 else "Wing_R_"
    ang = math.degrees(math.atan2(s * v.x, -v.z)) if v.length > 1e-3 else 0
    f = max(0.0, min(2.0, (ang - FAN_DEG[0]) / (FAN_DEG[1] - FAN_DEG[0])))
    fans = {"Inner": max(0, 1 - f), "Mid": 1 - abs(f - 1), "Outer": max(0, f - 1)}
    r = math.hypot(v.x, v.z)
    near = 1 - smooth(.01, .06, r)        # only the peak itself: the arm
    tip = smooth(.35, .75, r)
    w = {n + "Arm": near + (1 - near) * .5 * fans["Inner"],
         n + "Inner": (1 - near) * .5 * fans["Inner"]}
    for k in ("Mid", "Outer"):
        w[n + k] = (1 - near) * fans[k] * (1 - tip)
        w[n + k + "Tip"] = (1 - near) * fans[k] * tip
    root = 1 - smooth(.06, .17, d)        # held by the back
    w = {k: x * (1 - root) for k, x in w.items()}
    w[M + "Spine2"] = root
    return w


def is_halo(p):
    return p.y > .005 and p.z > 1.56 and -.13 < p.x < .19


def weights(p, halo):
    """p: position. halo: every face of this vertex lies wholly in
    the ring."""
    x, y, z = p
    if halo:
        return {"Halo": 1}
    if x < -.10 and y < -.12 and (z > 1.50 or z < .2):
        return {"Staff": 1}
    if x < -.16 and y < -.12 and 1.25 < z < 1.36:
        return {M + "RightHand": 1}
    if z > 1.56 and -.13 < x < .19:
        h = smooth(1.55, 1.64, z)
        return {M + "Head": h, M + "Neck": 1 - h}
    if x < -.13 and z > 1.2 and (y < .05 or (x > -.18 and z < 1.31)):
        return {M + "RightArm": .5, M + "RightForeArm": .5}          # elbow
    if abs(x + .113) < .01 and abs(y + .020) < .01:                  # shoulder
        return {M + "RightArm": .5, M + "RightShoulder": .5}
    if x > .19 and y < .01 and z > .95 and not (x < .22 and z < 1.1):
        if z > 1.5:
            return {M + "LeftArm": .55, M + "LeftShoulder": .45}
        if z > 1.38:
            return {M + "LeftArm": .5, M + "Spine2": .5}
        if z > 1.30:
            return {M + "LeftArm": 1}
        if z > 1.1:
            return {M + "LeftArm": .5, M + "LeftForeArm": .5}
        return {M + "LeftForeArm": .5, M + "LeftHand": .5}
    s = 1 if x > CX else -1
    d = s * (x - CX)
    if d > .06 and (d > .28 and y > .02 or
                    y > .085 and z > 1.05 or y > .05 and d > .20):
        return wing(p, s)
    if .74 < z < 1.08 and (x < -.13 or x > .20):                     # hip fins
        return {M + "Hips": .6, "Tail_1": .4}
    return chain(BODY, z)


def ring_vertices(obj):
    """Per vertex: does every face using it lie wholly in the halo?"""
    me = obj.data
    P = [obj.matrix_world @ v.co for v in me.vertices]
    halo = [True] * len(P)
    for p in me.polygons:
        ring = all(is_halo(P[i]) for i in p.vertices)
        for i in p.vertices:
            halo[i] &= ring
    return halo


def merge(obj):
    """Weld vertices at the same point, the halo and the rest separately. Safe to
    repeat: an already welded mesh has nothing left to merge."""
    me, halo = obj.data, ring_vertices(obj)
    before = len(me.vertices), len(me.polygons)
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.verts.ensure_lookup_table()
    sets = ([v for v in bm.verts if halo[v.index]],
            [v for v in bm.verts if not halo[v.index]])
    for vs in sets:
        bmesh.ops.remove_doubles(bm, verts=vs, dist=1e-5)
    bm.to_mesh(me)
    bm.free()
    me.update()
    print("@@ merge: %d -> %d vertices, %d -> %d faces"
          % (before[0], len(me.vertices), before[1], len(me.polygons)))


def build():
    obj, arm = bpy.data.objects[MESH], bpy.data.objects[ARM]
    if bpy.context.mode != 'OBJECT':
        bpy.ops.object.mode_set(mode='OBJECT')
    # The old skeleton's one-pose action drives bones that no longer exist.
    ad = arm.animation_data
    if ad and ad.action:
        old, ad.action = ad.action, None
        if old.name.startswith("rest"):
            bpy.data.actions.remove(old)

    for o in bpy.context.view_layer.objects:
        o.select_set(o == arm)
    bpy.context.view_layer.objects.active = arm
    wi = arm.matrix_world.inverted()
    bpy.ops.object.mode_set(mode='EDIT')
    eb = arm.data.edit_bones
    for b in list(eb):
        eb.remove(b)
    for name, parent, head, tail in bones():
        b = eb.new(name)
        b.head, b.tail = wi @ Vector(head), wi @ Vector(tail)
        b.parent = eb[parent] if parent else None
        b.use_deform = True
    bpy.ops.object.mode_set(mode='OBJECT')
    for b in arm.pose.bones:
        b.rotation_mode = 'QUATERNION'
        b.matrix_basis.identity()

    merge(obj)
    me = obj.data
    P = [obj.matrix_world @ v.co for v in me.vertices]
    halo = ring_vertices(obj)
    obj.vertex_groups.clear()
    groups = {n: obj.vertex_groups.new(name=n) for n, *_ in bones()}
    for i, p in enumerate(P):
        w = {k: x for k, x in weights(p, halo[i]).items() if x > .01}
        t = sum(w.values())
        for k, x in w.items():
            groups[k].add([i], x / t, 'REPLACE')
    used = {g.group for v in me.vertices for g in v.groups}
    print("@@ rig: %d bones, %d vertices weighted; bones with no vertices: %s"
          % (len(groups), len(P), [g.name for g in obj.vertex_groups
                                   if g.index not in used]))
    return obj, arm

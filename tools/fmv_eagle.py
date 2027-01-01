"""The eagle for the cutscenes: perched, wings folded, a flap, and a beak that opens.

fmv/models/Eagle.blend is modelled in flight, has a skeleton but no clips, and its beak
is one solid wedge. bring() appends it to the open scene, cuts the mouth along the line
painted on the beak, and returns an Eagle whose pose() sets it for a frame. The model
file itself is never changed."""
import bpy, bmesh, math, os
from mathutils import Matrix, Quaternion, Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# The painted mouth, in the model's units: its corner, and the tip of the lower beak.
HINGE, TIP = Vector((0.065, -0.482, 0.696)), Vector((0.065, -0.600, 0.6645))
LEFT = ("Bone_014", "Bone_013", "Bone_012", "Bone_032", "Bone_031", "Bone_034", "Bone_033",
        "Bone_036", "Bone_035")
RIGHT = ("Bone_017", "Bone_016", "Bone_015", "Bone_038", "Bone_037", "Bone_040", "Bone_039",
         "Bone_042", "Bone_041")
# Folded, for the left wing with the body upright: upper arm out and back, so the elbow
# clears the ribs, forearm forward and down, hand and feathers down the flank, outside
# the body. (outward, back, up)
FOLD = ((.38, .72, -.56), (.10, -.62, -.78), (-.06, .42, -.91), (-.12, .50, -.86),
        (-.16, .50, -.85), (-.09, .42, -.90), (-.13, .44, -.89), (-.05, .32, -.94), (-.09, .34, -.94))
# The model's shoulder joints are inside its chest: how far out they are moved, folded
# and open.
OUT = (.065, .035)


def _mouth(obj):
    me = obj.data
    bm = bmesh.new()
    bm.from_mesh(me)
    lay = bm.verts.layers.float.new("jaw")      # first: a new layer drops old references
    bmesh.ops.remove_doubles(bm, verts=[v for v in bm.verts if v.co.y < -.45], dist=1e-5)
    d = (TIP - HINGE).normalized()
    n = Vector((1, 0, 0)).cross(d).normalized()
    if n.z < 0:
        n.negate()
    front = [f for f in bm.faces if min(v.co.y for v in f.verts) < HINGE.y - .004
             and max(v.co.z for v in f.verts) > .64]
    geom = list({v for f in front for v in f.verts} | {e for f in front for e in f.edges}) + front
    # First a cut across at the corner, so the jaw has somewhere to bend.
    r = bmesh.ops.bisect_plane(bm, geom=geom, plane_co=HINGE, plane_no=Vector((0, 1, 0)), dist=1e-6)
    front = [f for f in bm.faces if f.calc_center_median().y < HINGE.y]
    geom = list({v for f in front for v in f.verts} | {e for f in front for e in f.edges}) + front
    r = bmesh.ops.bisect_plane(bm, geom=geom, plane_co=HINGE, plane_no=n, dist=1e-6)
    cut = [e for e in r["geom_cut"] if isinstance(e, bmesh.types.BMEdge)]
    bmesh.ops.split_edges(bm, edges=cut)
    side = {}
    for v in bm.verts:
        h = (v.co - HINGE).dot(n)
        if v.co.y < HINGE.y + 1e-4:
            if h < -1e-5:
                side[v] = -1
            elif h > 1e-5:
                side[v] = 1
    for v in bm.verts:                       # on the cut: whichever half its faces are
        if v.co.y < HINGE.y - 1e-4 and abs((v.co - HINGE).dot(n)) <= 1e-5 and v.link_faces:
            c = sum(((f.calc_center_median() - HINGE).dot(n) for f in v.link_faces))
            side[v] = -1 if c < 0 else 1
    me.materials.append(_flesh())
    idx = len(me.materials) - 1
    uv = bm.loops.layers.uv.active
    for s in (-1, 1):                        # a roof and a floor for the mouth
        rim = [v for v in side if side[v] == s and abs((v.co - HINGE).dot(n)) <= 1e-5]
        c = sum((v.co for v in rim), Vector()) / max(1, len(rim))
        u = Vector((1, 0, 0))
        rim.sort(key=lambda v: math.atan2((v.co - c).dot(d), (v.co - c).dot(u)))
        keep = []
        for v in rim:
            if not keep or (v.co - keep[-1].co).length > 1e-5:
                keep.append(v)
        if len(keep) >= 3:
            f = bm.faces.new([bm.verts.new(v.co - n * s * -.0015) for v in keep])
            for v in f.verts:
                side[v] = s
            f.material_index = idx
            f.smooth = False
    for v, s in side.items():
        if s < 0:
            v[lay] = max(0.0, min(1.0, (HINGE.y - v.co.y) / .012))
    bm.to_mesh(me)
    bm.free()
    obj.shape_key_add(name="Basis")
    key = obj.shape_key_add(name="Beak")
    jaw = me.attributes["jaw"].data
    for i, v in enumerate(me.vertices):
        w = jaw[i].value
        if w > 0:
            m = Matrix.Rotation(math.radians(30 * w), 3, 'X')
            key.data[i].co = HINGE + m @ (v.co - HINGE)
    # New vertices need the head's weights.
    g = obj.vertex_groups.get("Bone_018") or obj.vertex_groups.new(name="Bone_018")
    bare = [i for i, v in enumerate(me.vertices) if sum(e.weight for e in v.groups) < .01]
    head = [v for v in me.vertices if v.co.y < -.46]
    for v in head:                           # the whole beak moves as one with the head
        for e in list(v.groups):
            obj.vertex_groups[e.group].remove([v.index])
    g.add([v.index for v in head] + bare, 1.0, 'REPLACE')
    print("@@ eagle: mouth cut, %d jaw vertices, %d loose" % (sum(x.value > 0 for x in jaw), len(bare)))
    return key


def _flesh():
    m = bpy.data.materials.new("Eagle mouth")
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (.10, .008, .008, 1)
    b.inputs["Roughness"].default_value = .5
    return m


class Eagle:
    def __init__(self, obj, arm, key):
        self.obj, self.arm, self.beak = obj, arm, key
        self.rest = {b.name: b.matrix_local.to_3x3() for b in arm.data.bones}
        self.order = [b.name for b in arm.data.bones]          # parents first
        self.up = {b.name: b.parent.name if b.parent else None for b in arm.data.bones}
        for b in arm.pose.bones:
            b.rotation_mode = 'QUATERNION'
        self.wings = {}
        for s, names in ((1, LEFT), (-1, RIGHT)):
            for name, f in zip(names, FOLD):
                b = arm.data.bones[name]
                e1 = (b.tail_local - b.head_local).normalized()
                e2 = Vector((0, 1, 0))
                e2 = (e2 - e1 * e2.dot(e1)).normalized()
                t1 = Vector((f[0] * s, f[1], f[2])).normalized()
                out = Vector((s, 0, 0))
                t3 = (out - t1 * out.dot(t1)).normalized()     # the wing's top faces out
                t2 = t3.cross(t1) * s
                a = Matrix((e1, e2, e1.cross(e2) * s)).transposed()
                c = Matrix((t1, t2, t3)).transposed()
                self.wings[name] = ((c @ a.inverted()).to_quaternion(), e1, s)

    def _feet(self, D):
        """Halfway between the feet, with the bones turned by D."""
        at, B = {}, self.arm.data.bones
        for n in self.order:
            p = self.up[n]
            at[n] = at[p] + D[p] @ (B[n].head_local - B[p].head_local) if p else B[n].head_local.copy()
        return sum((at[n] + D[n] @ (B[n].tail_local - B[n].head_local) for n in ("Bone_005", "Bone_009")),
                   Vector()) / 2

    def pose(self, frame, spread=0.0, beat=0.0, beak=0.0, look=(0, 0), breath=0.0, lean=0.0,
             fly=0.0):
        """spread: 0 folded .. 1 open. beat: degrees the open wings are raised (+) or
        beaten down (-). beak: 0..1. look: the head's (yaw, pitch) in degrees. All turns
        are about the model's own axes: it faces -Y. fly: 0 perched .. 1 in the air, the
        body level and the legs back; the feet no longer hold it in place."""
        X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))
        rad = math.radians
        body = Quaternion(X, rad((-38 + 10 * spread + lean) * (1 - fly) + 2 * fly))  # upright, for perching
        D = {}
        for n in self.order:
            p = D[self.up[n]] if self.up[n] else Quaternion()
            D[n] = p
            if n == "Bone_000":
                D[n] = body
            elif n == "Bone_001":
                D[n] = Quaternion(X, rad(-breath)) @ p
            elif n == "Bone_018":                              # the head stays level
                D[n] = Quaternion(Z, rad(look[0])) @ Quaternion(X, rad(-look[1] - 4))
            elif n == "Bone_002":                              # tail down the tower
                D[n] = Quaternion(X, rad((-46 + 30 * spread) * (1 - fly) + 4 * fly))
            elif n in ("Bone_007", "Bone_011"):                # legs under the body
                D[n] = Quaternion(X, rad(2 + 62 * fly))
            elif n in ("Bone_006", "Bone_010"):
                D[n] = Quaternion(X, rad(-6 + 76 * fly))
            elif n in ("Bone_005", "Bone_009"):
                D[n] = Quaternion(X, rad(20 + 50 * fly))
            elif n in self.wings:
                fold, e1, s = self.wings[n]
                k = {"Bone_014": .55, "Bone_017": .55, "Bone_013": .9, "Bone_016": .9}.get(n, 1.15)
                wide = Quaternion(Y, rad(-beat * s * k)) @ body.slerp(Quaternion(), .6)
                D[n] = fold.slerp(wide, spread)
        # The body leans but the feet stay where they gripped: move the hips instead.
        feet = self._feet(D)
        if not hasattr(self, "grip"):
            self.grip = feet
        root = self.arm.pose.bones[self.order[0]]
        root.location = self.rest[self.order[0]].inverted() @ ((self.grip - feet) * (1 - fly))
        root.keyframe_insert("location", frame=frame)
        for n in self.order:
            p = self.up[n]
            m = (D[n].to_matrix() @ self.rest[n])
            base = self.rest[p].inverted() @ self.rest[n] if p else self.rest[n]
            par = D[p].to_matrix() @ self.rest[p] if p else Matrix.Identity(3)
            b = self.arm.pose.bones[n]
            q = ((par @ base).inverted() @ m).to_quaternion()
            if hasattr(self, "last") and self.last.get(n) and self.last[n].dot(q) < 0:
                q.negate()
            self.__dict__.setdefault("last", {})[n] = q.copy()
            b.rotation_quaternion = q
            if n in (LEFT[0], RIGHT[0]):
                out = Vector((self.wings[n][2] * (OUT[0] + (OUT[1] - OUT[0]) * spread), 0, 0))
                b.location = (par @ base).inverted() @ out
                b.keyframe_insert("location", frame=frame)
            b.keyframe_insert("rotation_quaternion", frame=frame)
        self.beak.value = beak
        self.beak.keyframe_insert("value", frame=frame)


def bring():
    with bpy.data.libraries.load(os.path.join(ROOT, "fmv", "models", "Eagle.blend")) as (s, d):
        d.objects = ["Mesh_0", "SmartRigArmature"]
    obj, arm = d.objects
    for o in d.objects:
        bpy.context.scene.collection.objects.link(o)
    obj.name, arm.name = "Eagle", "Eagle rig"
    return Eagle(obj, arm, _mouth(obj))

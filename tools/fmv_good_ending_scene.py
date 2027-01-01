"""The good ending FMV's models, in Blender: the three Anzus, the Tablet, the mansion.

  blender -b --factory-startup --python-exit-code 1 -P tools/fmv_good_ending_scene.py [-- --still 30,900 --out DIR]

Writes "blender models/FMV/Good Ending.blend", OVERWRITING it: change this, not that. Its
scenes are "Clouds" (the dome), "Enlightened", "Enraged", "Emergent" and "Tablet" (each
alone, on nothing) and "Mansion". Also build/fmv/goodend/points.npz, the Emergent's
surface for the fire. tools/fmv_good_ending_fx.py puts the pictures together and draws the
light, the fire, the stars and the explosion. Times and places:
tools/fmv_good_ending_timing.py."""
import bpy, math, os, sys
import numpy as np
from mathutils import Matrix, Quaternion, Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import fmv_good_ending_timing as T
import fmv_bad_ending_scene as B
import fmv_intro_scene as I
import fmv_eagle

OUT = os.path.join(ROOT, "build", "fmv", "goodend")
os.makedirs(OUT, exist_ok=True)
B.T, B.OUT = T, OUT                 # its scenes and poses, on this video's clock
I.T.FLASHES = ()                    # no lightning
F = T.frame
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []


# ------------------------------------------------------------------------------ the sky
def orbit(sc, rig):
    """The camera round him, and the lights that go with it."""
    c = sc.camera
    c.rotation_mode = "QUATERNION"
    last = None
    for f in range(sc.frame_start, sc.frame_end + 1):
        p, to, a = T.camera(T.at(f))
        q = (Vector(to) - Vector(p)).to_track_quat("-Z", "Y")
        if last and last.dot(q) < 0:
            q.negate()
        last = q.copy()
        c.location, c.rotation_quaternion = p, q
        c.keyframe_insert("location", frame=f)
        c.keyframe_insert("rotation_quaternion", frame=f)
        if rig:
            rig.rotation_euler = (0, 0, a)
            rig.keyframe_insert("rotation_euler", frame=f)
    B.linear(c)
    if rig:
        B.linear(rig)


def stage(name, span, lights=True):
    sc = B.scene(name, F(span[0]), F(span[1]))
    rig = None
    if lights:
        rig = bpy.data.objects.new(name + " lights", None)
        sc.collection.objects.link(rig)
        for n, e, c, aim, size in (("Key", 2.6, (1, .95, .86), (.45, .8, -.5), .1),
                                   ("Fill", 1.3, (.55, .7, 1), (-.7, .5, -.1), .6),
                                   ("Rim", 2.2, (.7, .85, 1), (-.3, -1, -.5), .1)):
            B.sun(sc, n, e, c, aim, size).parent = rig
    orbit(sc, rig)
    return sc


X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))
# How each one struggles: (bone, about which way, how many degrees, how fast, when)
ARM = "mixamorig:"
SHAKE = {
    "Enlightened": (
        (ARM + "Spine", X, 11, 2.9, 0), (ARM + "Spine", Y, 9, 2.1, 1), (ARM + "Spine2", Z, 16, 2.5, 2), (ARM + "Spine2", X, 9, 4.3, 0),
        (ARM + "Neck", X, 12, 3.7, 1), (ARM + "Head", X, 22, 3.1, 2), (ARM + "Head", Z, 24, 4.1, 0), (ARM + "Head", Y, 12, 3.3, 3),
        (ARM + "LeftArm", Y, 26, 3.3, 0), (ARM + "LeftForeArm", Z, 34, 4.4, 1), (ARM + "LeftArm", X, 20, 2.3, 4),
        (ARM + "RightArm", Y, 15, 2.7, 2), (ARM + "RightForeArm", X, 14, 3.9, 0),
        ("Wing_L_Arm", Y, 15, 3.4, 0), ("Wing_R_Arm", Y, 15, 3.9, 2), ("Wing_L_Outer", Y, 13, 4.9, 1), ("Wing_R_Outer", Y, 13, 4.6, 0),
        ("Tail_1", X, 13, 2.9, 2), ("Tail_2", Y, 15, 3.5, 1), ("Tail_3", X, 15, 3.5, 0), ("Tail_4", Y, 17, 4.1, 2), ("Tail_5", X, 18, 4.3, 1)),
    "Enraged": (
        (ARM + "Spine", X, 13, 2.9, 0), (ARM + "Spine1", Y, 10, 2.3, 1), (ARM + "Spine2", Z, 15, 2.7, 2),
        (ARM + "Neck", X, 12, 3.5, 0), (ARM + "Head", X, 24, 3.3, 2), (ARM + "Head", Z, 22, 4.3, 1),
        (ARM + "LeftArm", Y, 30, 3.1, 0), (ARM + "LeftForeArm", Z, 30, 4.6, 2), (ARM + "RightArm", Y, 30, 3.6, 1), (ARM + "RightForeArm", Z, 30, 4.2, 0),
        (ARM + "LeftUpLeg", X, 24, 3.4, 0), (ARM + "LeftLeg", X, 18, 4.1, 1), (ARM + "RightUpLeg", X, 24, 3.4, 3), (ARM + "RightLeg", X, 18, 4.1, 0),
        ("Bone_015", Z, 12, 2.9, 0), ("Bone_014", X, 12, 3.3, 1), ("Bone_013", Z, 14, 3.7, 2)),
    "Emergent": (
        ("spine2", X, 7, 2.3, 0), ("spine_03", Z, 8, 2.9, 1), ("chest", Y, 8, 2.5, 2), ("neck1", X, 11, 3.3, 0),
        ("head", X, 16, 3.9, 1), ("head", Z, 20, 3.1, 2), ("jaw", X, 9, 5.1, 0),
        ("frontUpr.L", X, 40, 6.4, 0), ("frontUpr.R", X, 40, 6.4, 3.14), ("frontLeg.L_03", X, 26, 6.4, 1.2), ("frontLeg.R_03", X, 26, 6.4, 4.3),
        ("clavicle.L", Z, 9, 3.3, 0), ("clavicle.R", Z, 9, 3.7, 2),
        ("rearUpr.L", X, 7, 3.2, 0), ("rearUpr.R", X, 7, 3.2, 3.14), ("tail1", Z, 15, 3.1, 0), ("tail3", X, 15, 3.9, 1)),
}


def body(name, clips):
    span = T.FORMS[name]
    sc = stage(name, span)
    bpy.context.window.scene = sc
    file = "Anzu " + name
    have = {"Emergent": "purebind_armature"}.get(name, "SmartRigArmature")
    o, arm = B.load(file + ".blend", [file, have])
    acts = {k: next(a for a in reversed(bpy.data.actions) if a.name.split(".")[0] == k) for k in clips}
    o.name, arm.name = file, file + " rig"
    root = bpy.data.objects.new(file + " place", None)
    for x in (o, arm, root):
        sc.collection.objects.link(x)
    table = B.read_clips(sc, arm, acts)
    if name != "Enlightened":                       # its trunk, not its tail, over the middle
        first = T.at(sc.frame_start)
        for n, (loc, q) in B.pose(table, first, T.clips(name, first)).items():
            arm.pose.bones[n].rotation_mode = "QUATERNION"
            arm.pose.bones[n].location, arm.pose.bones[n].rotation_quaternion = loc, q
        bpy.context.view_layer.update()
        trunk = [arm.matrix_world @ b.head for b in arm.pose.bones if b.name.split(":")[-1] in ("Hips", "Spine2", "hips", "chest")]
        mid = sum(trunk, Vector()) / len(trunk)
        arm.location.x -= mid.x
        arm.location.y -= mid.y
    arm.parent = root
    size, yaw = span[3], span[2]
    root.scale = (size,) * 3
    low = {"Emergent": .27 * size}.get(name, 0)
    up = {"Enlightened": 0, "Enraged": .18, "Emergent": T.MIDDLE - .39 * size}[name]   # standing, it is .78 tall
    # The world's ways, as the bones see them.
    look = arm.matrix_basis.to_3x3().normalized().inverted()
    rest = {b.name: b.matrix_local.to_3x3() for b in arm.data.bones}
    turns = [(n, (rest[n].inverted() @ look @ axis).normalized(), math.radians(d), w, p) for n, axis, d, w, p in SHAKE[name]]
    for b in arm.pose.bones:
        b.rotation_mode = "QUATERNION"
    root.rotation_mode = "QUATERNION"
    last = {}

    def put(owner, n, q, f):
        if n in last and last[n].dot(q) < 0:
            q.negate()
        last[n] = q.copy()
        owner.rotation_quaternion = q
        owner.keyframe_insert("rotation_quaternion", frame=f)
        owner.keyframe_insert("location", frame=f)
    for f in range(sc.frame_start, sc.frame_end + 1):
        t = T.at(f)
        k = T.struggle(name, t)
        now = B.pose(table, t, T.clips(name, t))
        for n, axis, d, w, p in turns:
            a = 1.25 * d * k * (.72 * math.sin(w * t * 1.35 + p) + .42 * math.sin(w * t * 2.9 + p * 2.3))
            loc, q = now[n]
            now[n] = (loc, Quaternion(axis, a) @ q)
        for n, (loc, q) in now.items():
            arm.pose.bones[n].location = loc
            put(arm.pose.bones[n], n, q, f)
        # The whole of him thrown about, a little.
        h = k * (.5 if name == "Emergent" else 1)
        root.location = (.05 * h * math.sin(t * 7.1), .05 * h * math.sin(t * 5.7 + 1), low + up + .05 * h * math.sin(t * 6.3 + 2))
        put(root, "root", Quaternion(Z, yaw + .28 * h * math.sin(t * 2.2)) @ Quaternion(Y, .13 * h * math.sin(t * 3.4))
            @ Quaternion(X, .15 * h * math.sin(t * 2.7 + 1)), f)
    B.linear(arm)
    B.linear(root)
    return sc, o, root


def the_tablet():
    sc = stage("Tablet", (T.ENTER, T.TABLET_GONE))
    (o,) = B.load("Tablet of Destinies.blend", ["Mesh_0"])
    o.name = "Tablet of Destinies"
    sc.collection.objects.link(o)
    for p in o.data.polygons:
        p.use_smooth = False
    b = next(x for x in o.data.materials[0].node_tree.nodes if x.type == "BSDF_PRINCIPLED")
    for l in list(b.inputs["Metallic"].links):          # no reflections to be had in the dark
        o.data.materials[0].node_tree.links.remove(l)
    b.inputs["Metallic"].default_value = .15
    base = b.inputs["Base Color"].links[0].from_socket   # a little of its own light
    o.data.materials[0].node_tree.links.new(base, b.inputs["Emission Color"])
    b.inputs["Emission Strength"].default_value = .35
    o.scale = (.36,) * 3
    o.rotation_mode = "QUATERNION"
    last = None
    for f in range(sc.frame_start, sc.frame_end + 1):
        t = T.at(f)
        p, a = T.tablet(min(t, T.TABLET_GONE))
        spin = T._tab(t) * .55                           # turning as it goes, and rocking
        q = Quaternion(Z, a + spin) @ Quaternion(X, .25 * math.sin(t * 2.1)) @ Quaternion(Y, .3 * math.sin(t * 1.6))
        if t > T.CATCH:
            q = q @ Quaternion(Y, 11 * (t - T.CATCH))
        if last and last.dot(q) < 0:
            q.negate()
        last = q.copy()
        o.location, o.rotation_quaternion = p, q
        o.keyframe_insert("location", frame=f)
        o.keyframe_insert("rotation_quaternion", frame=f)
    B.linear(o)
    return sc


def round_sky(sc, join=.30):
    """The clouds picture all the way round, five times. This camera sees every join, so
    the picture's two sides are faded into each other, where the bad ending mirrors them."""
    B.dome(sc, -42, 30)
    o = next(x for x in sc.collection.objects if x.type == "MESH")
    tex = next(x for x in o.data.materials[0].node_tree.nodes if x.type == "TEX_IMAGE")
    w, h = tex.image.size
    px = np.empty(w * h * 4, np.float32)
    tex.image.pixels.foreach_get(px)
    px = px.reshape(h, w, 4)
    n = int(w * join)
    k = np.linspace(0, 1, n, dtype=np.float32)[None, :, None]
    k = k * k * (3 - 2 * k)
    out = px[:, :w - n].copy()
    out[:, :n] = px[:, :n] * k + px[:, w - n:] * (1 - k)
    im = bpy.data.images.new("fmv clouds, joined", w - n, h)
    im.pixels.foreach_set(out.ravel())
    im.update()
    im.pack()
    tex.image, tex.extension = im, "REPEAT"
    uv = o.data.uv_layers[0].data
    for l in o.data.loops:                          # 97 points to a ring of the dome
        uv[l.index].uv = (5 * (l.vertex_index % 97) / 96 + .5, uv[l.index].uv[1])


# -------------------------------------------------------------------------- the mansion
def maths(n, l, op, *ins):
    m = n.new("ShaderNodeMath")
    m.operation = op
    for i, v in enumerate(ins):
        if isinstance(v, (int, float)):
            m.inputs[i].default_value = v
        else:
            l.new(v, m.inputs[i])
    return m.outputs[0]


def blend(n, l, k, a, b, kind="MIX"):
    m = n.new("ShaderNodeMix")
    m.data_type, m.blend_type = "RGBA", kind
    l.new(k, m.inputs[0]) if not isinstance(k, (int, float)) else setattr(m.inputs[0], "default_value", k)
    l.new(a, m.inputs[6])
    l.new(b, m.inputs[7])
    return m


def sunrise(sc, lo, hi):
    """The opening's purple sky, then the clouds picture: lit red, lit yellow, then itself.
    The picture's bright middle is where the sun comes up."""
    w = I.sky(sc, (.042, .011, .092), (.007, .001, .020), (.064, .022, .122), lo, hi, 1)
    nt = w.node_tree
    n, l = nt.nodes, nt.links
    bg = n["Background"]
    night = bg.inputs[0].links[0].from_socket
    way = n.new("ShaderNodeTexCoord").outputs["Generated"]
    flat = Vector((-math.cos(T.SUN), math.sin(T.SUN), 0))
    side = Vector((flat.y, -flat.x, 0)) * -1

    def along(v):
        d = n.new("ShaderNodeVectorMath")
        d.operation = "DOT_PRODUCT"
        l.new(way, d.inputs[0])
        d.inputs[1].default_value = v
        return d.outputs["Value"]
    u = maths(n, l, "ADD", maths(n, l, "DIVIDE", maths(n, l, "ARCTAN2", along(side), along(flat)), math.radians(118)), .5)
    up = maths(n, l, "ARCSINE", along(Z))
    v = maths(n, l, "DIVIDE", maths(n, l, "ADD", up, math.radians(24)), math.radians(66))
    v = maths(n, l, "MINIMUM", maths(n, l, "MAXIMUM", v, .01), .99)
    at = n.new("ShaderNodeCombineXYZ")
    l.new(u, at.inputs[0])
    l.new(v, at.inputs[1])
    img = n.new("ShaderNodeTexImage")
    img.image = bpy.data.images.load(os.path.join(ROOT, "fmv", "models", "fmv clouds.jpg"))
    img.extension, img.interpolation = "MIRROR", "Cubic"
    l.new(at.outputs[0], img.inputs[0])
    bw = n.new("ShaderNodeRGBToBW")
    l.new(img.outputs[0], bw.inputs[0])

    def lit(stops):
        r = n.new("ShaderNodeValToRGB")
        e = r.color_ramp.elements
        while len(e) < len(stops):
            e.new(.5)
        for x, (pos, c) in zip(e, stops):
            x.position, x.color = pos, (*c, 1)
        l.new(bw.outputs[0], r.inputs[0])
        return r.outputs[0]
    red = lit(((.03, (.03, .003, .03)), (.20, (.10, .008, .03)), (.45, (.34, .03, .02)), (.95, (.85, .20, .04))))
    yellow = lit(((.03, (.16, .04, .05)), (.20, (.42, .12, .035)), (.45, (.74, .30, .05)), (.95, (.95, .66, .20))))
    out = night
    deep = n.new("ShaderNodeGamma")                          # by day, deeper than it was painted
    deep.inputs[1].default_value = 1.9
    l.new(img.outputs[0], deep.inputs[0])
    white = n.new("ShaderNodeRGB")
    white.outputs[0].default_value = (.50, .62, .84, 1)
    blue = blend(n, l, 1.0, deep.outputs[0], white.outputs[0], "MULTIPLY").outputs[2]
    for c, which in ((red, 0), (yellow, 1), (blue, 2)):
        m = blend(n, l, 0.0, out, c)
        I.key(m.inputs[0], "default_value", [(f, T.dawn(T.at(f))[which]) for f in range(lo, hi + 1, 5)])
        out = m.outputs[2]
    # The sun, and the light round it.
    d = n.new("ShaderNodeVectorMath")
    d.operation = "DOT_PRODUCT"
    l.new(way, d.inputs[0])
    path = []
    for f in range(lo, hi + 1, 5):
        h = math.radians(T.sun_height(T.at(f)))
        path.append((f, tuple(flat * math.cos(h) + Z * math.sin(h))))
    I.key(d.inputs[1], "default_value", path)
    c = maths(n, l, "MAXIMUM", d.outputs["Value"], 0)
    disc = n.new("ShaderNodeMapRange")
    disc.interpolation_type = "SMOOTHSTEP"
    disc.inputs[1].default_value, disc.inputs[2].default_value, disc.inputs[4].default_value = math.cos(math.radians(2.6)), math.cos(math.radians(2.0)), 1.6
    l.new(c, disc.inputs[0])
    near = maths(n, l, "MULTIPLY", maths(n, l, "POWER", c, 260), .75)
    wide = maths(n, l, "MULTIPLY", maths(n, l, "POWER", c, 22), .32)
    total = maths(n, l, "ADD", maths(n, l, "ADD", disc.outputs[0], near), wide)
    warm = n.new("ShaderNodeMix")
    warm.data_type = "RGBA"
    warm.inputs[6].default_value, warm.inputs[7].default_value = (1, .34, .10, 1), (1, .88, .62, 1)
    I.key(warm.inputs[0], "default_value", [(f, T.dawn(T.at(f))[1]) for f in range(lo, hi + 1, 5)])
    power = n.new("ShaderNodeValue")
    I.key(power.outputs[0], "default_value", [(f, T.ramp(T.at(f), T.MANSION + 6, T.MANSION + 15) * (1 - .25 * T.dawn(T.at(f))[1] - .42 * T.dawn(T.at(f))[2]))
                                              for f in range(lo, hi + 1, 5)])
    add = n.new("ShaderNodeMix")
    add.data_type, add.blend_type, add.clamp_result = "RGBA", "ADD", False
    l.new(maths(n, l, "MULTIPLY", total, power.outputs[0]), add.inputs[0])
    add.clamp_factor = False
    l.new(out, add.inputs[6])
    l.new(warm.outputs[2], add.inputs[7])
    l.new(add.outputs[2], bg.inputs[0])


def eagle(sc, lo, hi):
    bpy.context.window.scene = sc
    e = fmv_eagle.bring()
    size = .92
    e.arm.scale = (size,) * 3
    e.arm.rotation_mode = "XYZ"
    for p in e.obj.data.polygons:
        p.use_smooth = True
    b = next(x for x in e.obj.data.materials[0].node_tree.nodes if x.type == "BSDF_PRINCIPLED")
    b.inputs["Specular IOR Level"].default_value = .3
    for f in range(lo, hi + 1):
        t, s = T.at(f), (f - lo) / T.FPS
        p, fly, nose, bank, way = T.eagle(t)
        opened, beat = T.wings(t)
        calm = 1 - T.ramp(t, T.FLAP - 1, T.FLAP)
        # Its back to the camera, looking out; a small turn of the head now and then.
        yaw = calm * (14 + 12 * math.sin(s * .55))
        cry = T.ramp(t, T.CRY, T.CRY + .3) * (1 - T.ramp(t, T.CRY + 1.1, T.CRY + 1.4))
        crouch = -14 * T.ramp(t, T.LEAP - .9, T.LEAP - .1)
        e.pose(f, opened, beat, cry, (yaw, -3 + 3 * fly), 2 * math.sin(s * 2.1) * calm, crouch, fly=fly)
        bob = -.035 * math.sin(math.radians(beat)) * fly
        e.arm.location = (p[0], p[1], p[2] + bob)
        e.arm.rotation_euler = (math.radians(-nose * fly), math.radians(bank) * fly, math.radians(-90) - way)
        e.arm.keyframe_insert("location", frame=f)
        e.arm.keyframe_insert("rotation_euler", frame=f)
    B.linear(e.arm)
    B.linear(e.obj.data.shape_keys)


def smooth_path():
    """T.PATH as one smooth move, a key a frame: the opening's own way of doing it."""
    I.PATH, I.M0, I.T.END = T.PATH, T.MANSION, T.FADED2
    return I.flight()


def mansion():
    sc = bpy.data.scenes.new("Mansion")
    lo, hi = F(T.MANSION), F(T.FADED2)
    sc.frame_start, sc.frame_end = lo, hi
    I.settings(sc, True)
    sc.render.filepath = os.path.join(OUT, "Mansion", "")
    bpy.context.window.scene = sc
    sunrise(sc, lo, hi)
    h = I.house(sc)
    for v in h.data.vertices:                 # the last of its spike: the eagle does not hide it here
        if v.co.z > 4.06 and abs(v.co.x + .33) < .6 and abs(v.co.y + 2.46) < .6:
            print("@@ spike", [round(x, 2) for x in v.co])
            v.co.z = 4.06
    fr = range(lo, hi + 1, 5)
    day = [(f, T.dawn(T.at(f))) for f in fr]
    for x in h.data.materials[0].node_tree.nodes:            # the lamps are not needed by day
        if x.type == "MAP_RANGE" and abs(x.inputs["To Max"].default_value - 2.2) < .01:
            I.key(x.inputs["To Max"], "default_value", [(f, 2.2 - 1.9 * d[1]) for f, d in day])
        if x.type == "MIX" and x.blend_type == "MULTIPLY":
            I.key(x.inputs[7], "default_value", [(f, (.72 + .28 * d[1], .60 + .30 * d[1], 1 - .25 * d[1] + .15 * d[2], 1)) for f, d in day])
    moon = I.light(sc, "Moon", "SUN", 2.6, (.66, .64, 1.0), (-.75, .45, -.62), size=.03)
    fill = I.light(sc, "Fill", "SUN", 1.5, (.52, .38, 1.0), (.5, -.6, -.45), size=.5)
    I.key(moon.data, "energy", [(f, 2.6 * (1 - .8 * d[0])) for f, d in day])
    I.key(fill.data, "energy", [(f, 1.5 * (1 - d[1])) for f, d in day])
    # Daylight on the side we see, from the sky; and the sun itself, from behind.
    front = I.light(sc, "Sky light", "SUN", 0, (1, .9, .8), (-.85, .35, -.55), size=.7)
    I.key(front.data, "energy", [(f, .5 * d[0] + .9 * d[1] + .9 * d[2]) for f, d in day])
    I.key(front.data, "color", [(f, (1, .55 + .30 * d[1] + .10 * d[2], .45 + .25 * d[1] + .25 * d[2])) for f, d in day])
    s = I.light(sc, "Sun", "SUN", 0, (1, .5, .2), (1, 0, 0), size=.02)
    I.key(s.data, "energy", [(f, 4.5 * T.ramp(T.at(f), T.MANSION + 9, T.MANSION + 20)) for f in fr])
    I.key(s.data, "color", [(f, (1, .42 + .36 * d[1] + .12 * d[2], .16 + .36 * d[1] + .25 * d[2])) for f, d in day])
    s.rotation_mode = "QUATERNION"
    turns = []
    for f in fr:
        h2 = math.radians(max(2, T.sun_height(T.at(f))))
        turns.append((f, Vector((math.cos(T.SUN) * math.cos(h2), -math.sin(T.SUN) * math.cos(h2), -math.sin(h2))).to_track_quat("-Z", "Y")))
    I.key(s, "rotation_quaternion", turns)
    lamp = I.light(sc, "Door lamp", "POINT", 45, (1, .50, .16), (0, 0, -1), (1.15, -2.5, .30), .12)
    I.key(lamp.data, "energy", [(f, 45 * (1 - .9 * d[1])) for f, d in day])
    I.fog(sc, lo, hi)
    vol = next(x for x in bpy.data.objects["Fog"].data.materials[0].node_tree.nodes if x.type == "PRINCIPLED_VOLUME" or "Density" in x.inputs)
    I.key(vol.inputs["Color"], "default_value", [(f, (.42 + .50 * d[0] - .32 * d[2], .26 + .22 * d[0] + .34 * d[1], .72 - .45 * d[0] + .25 * d[1] + .36 * d[2], 1)) for f, d in day])
    I.key(vol.inputs["Emission Color"], "default_value", [(f, (.16 + .34 * d[0] - .38 * d[2], .05 + .06 * d[0] + .12 * d[1] + .10 * d[2], .34 - .24 * d[0] + .04 * d[1] + .36 * d[2], 1)) for f, d in day])
    for x in bpy.data.objects["Fog"].data.materials[0].node_tree.nodes:
        if x.type == "MAP_RANGE":                            # and it thins
            I.key(x.inputs["To Min"], "default_value", [(f, .5 - .30 * d[1]) for f, d in day])
            I.key(x.inputs["To Max"], "default_value", [(f, .005 - .0035 * d[1]) for f, d in day])
    eagle(sc, lo, hi)
    I.light(sc, "Eagle key", "SPOT", 75, (.9, .82, 1), T.HEAD, (4.2, -4.4, 6.4), .2).data.spot_size = .5
    c = I.camera(sc, 30, smooth_path())
    c.data.clip_end = 400
    return sc


bpy.context.preferences.filepaths.save_version = 0
for o in list(bpy.data.objects):
    bpy.data.objects.remove(o)
first = bpy.context.scene
clouds = stage("Clouds", (0, T.SWAPPED), lights=False)
round_sky(clouds)
body("Enlightened", ("float",))
body("Enraged", ("fly_idle", "outstretched"))
lion, lion_mesh, lion_root = body("Emergent", ("rear_slam",))
the_tablet()
mansion()
bpy.data.scenes.remove(first)
bpy.ops.file.pack_all()
out = os.path.join(ROOT, "blender models", "FMV", "Good Ending.blend")
bpy.ops.wm.save_as_mainfile(filepath=out)
print("@@ saved", out)
B.surface(lambda f: lion, lion_mesh, lion_root, F(T.CATCH) - 2, lion.frame_end, 2600, 0)

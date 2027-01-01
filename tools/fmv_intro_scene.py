"""The opening FMV's picture: builds both scenes, saves them, and renders stills.

  blender -b --factory-startup --python-exit-code 1 -P tools/fmv_intro_scene.py -- [--still 300,620 --out DIR]

Writes "blender models/FMV/Intro.blend": scene "Seal" (shot 2) and scene "Mansion"
(shot 3). Frame numbers are the video's own. tools/fmv_intro_finish.py renders them in
parts, adds text and sound, and makes the .STR. Times are in tools/fmv_intro_timing.py.
"""
import bpy, math, os, random, subprocess, sys
import numpy as np
from mathutils import Matrix, Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import fmv_eagle
import fmv_intro_timing as T

RAW = os.path.join(ROOT, "build", "fmv", "intro", "raw")
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
M0 = T.SEAL_OUT
F = T.frame


def settings(sc, volume):
    r = sc.render
    r.resolution_x, r.resolution_y, r.resolution_percentage = 320, 240, 100
    r.fps, r.fps_base = T.FPS, 1
    r.image_settings.file_format, r.image_settings.color_mode = "PNG", "RGB"
    r.filter_size = 1.2
    sc.view_settings.view_transform, sc.view_settings.look = "Standard", "None"
    r.filepath = os.path.join(RAW, "")
    r.engine = "BLENDER_EEVEE"
    e = sc.eevee
    e.taa_render_samples = 48
    e.use_shadows = True
    e.use_raytracing = False
    if volume:
        e.volumetric_tile_size, e.volumetric_samples = "4", 96
        e.volumetric_start, e.volumetric_end = .1, 45


def linear(owner):
    """Straight lines between keys, for everything keyed on this owner's data."""
    act = owner.id_data.animation_data.action
    for layer in act.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                for c in bag.fcurves:
                    for k in c.keyframe_points:
                        k.interpolation = "LINEAR"


def key(owner, path, pairs):
    for f, v in pairs:
        setattr(owner, path, v)
        owner.keyframe_insert(path, frame=f)
    linear(owner)


def flashes(base, peak, lo, hi):
    """(frame, value) for something that jumps with the lightning between two frames."""
    out = {lo: base}
    for t, k in T.FLASHES:
        f = F(t)
        if lo <= f <= hi:
            for d, v in ((-1, 0), (0, 1), (1, .35), (2, .15), (3, .8), (4, .45), (6, .2), (9, .05), (12, 0)):
                if lo <= f + d <= hi:
                    out[f + d] = base + (peak - base) * v * k
    out.setdefault(hi, base)
    return sorted(out.items())


def light(sc, name, kind, energy, colour, aim, loc=(0, 0, 0), size=.02):
    d = bpy.data.lights.new(name, kind)
    d.energy, d.color = energy, colour
    if kind == "SUN":
        d.angle = size
    elif kind == "AREA":
        d.size = size
    else:
        d.shadow_soft_size = size
    o = bpy.data.objects.new(name, d)
    o.location = loc
    o.rotation_euler = (Vector(aim) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    sc.collection.objects.link(o)
    return o


def camera(sc, lens, path):
    c = bpy.data.objects.new("Camera", bpy.data.cameras.new(sc.name + " camera"))
    sc.collection.objects.link(c)
    c.data.lens, c.data.clip_start, c.data.clip_end = lens, .02, 300
    c.rotation_mode = "XYZ"
    for f, pos, yaw, pitch in path:
        c.location, c.rotation_euler = pos, (math.pi / 2 + pitch, 0, yaw)
        c.keyframe_insert("location", frame=f)
        c.keyframe_insert("rotation_euler", frame=f)
    linear(c)
    sc.camera = c
    return c


def nodes(mat):
    mat.use_nodes = True
    return mat.node_tree, mat.node_tree.nodes, mat.node_tree.links


def sky(sc, low, high, cloud, lo, hi, flash):
    """A purple sky with slow clouds, brighter when the lightning goes."""
    w = bpy.data.worlds.new(sc.name + " sky")
    sc.world = w
    nt, n, l = nodes(w)
    bg = n["Background"]
    co = n.new("ShaderNodeTexCoord")
    sep = n.new("ShaderNodeSeparateXYZ")
    l.new(co.outputs["Generated"], sep.inputs[0])
    up = n.new("ShaderNodeMapRange")
    up.inputs["From Min"].default_value, up.inputs["From Max"].default_value = -.15, .55
    l.new(sep.outputs["Z"], up.inputs["Value"])
    grad = n.new("ShaderNodeMix")
    grad.data_type = "RGBA"
    grad.inputs[6].default_value, grad.inputs[7].default_value = (*low, 1), (*high, 1)
    l.new(up.outputs[0], grad.inputs[0])
    mp = n.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (1, 1, 2.6)
    l.new(co.outputs["Generated"], mp.inputs[0])
    noise = n.new("ShaderNodeTexNoise")
    noise.noise_dimensions = "4D"
    noise.inputs["Scale"].default_value, noise.inputs["Detail"].default_value = 2.6, 4
    l.new(mp.outputs[0], noise.inputs["Vector"])
    key(noise.inputs["W"], "default_value", ((lo, 0), (hi, (hi - lo) / 15 * .03)))
    ramp = n.new("ShaderNodeMapRange")
    ramp.inputs["From Min"].default_value, ramp.inputs["From Max"].default_value = .44, .66
    l.new(noise.outputs[0], ramp.inputs["Value"])
    mix = n.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    mix.inputs[7].default_value = (*cloud, 1)
    l.new(ramp.outputs[0], mix.inputs[0])
    l.new(grad.outputs[2], mix.inputs[6])
    l.new(mix.outputs[2], bg.inputs[0])
    key(bg.inputs[1], "default_value", flashes(1, flash, lo, hi))
    return w


def bolt(sc, t, top, bottom, seed, width):
    """A forked bolt far off, there only while the sky is lit."""
    rnd = random.Random(seed)
    cu = bpy.data.curves.new("Bolt", "CURVE")
    cu.dimensions, cu.bevel_depth, cu.bevel_resolution = "3D", width, 1

    def run(a, b, n, spread, r0):
        sp = cu.splines.new("POLY")
        sp.points.add(n)
        pts = []
        for i in range(n + 1):
            u = i / n
            p = a.lerp(b, u) + Vector([rnd.uniform(-spread, spread) * (0 < i) for _ in range(3)])
            sp.points[i].co = (*p, 1)
            sp.points[i].radius = r0 * (1 - .7 * u)
            pts.append(p)
        return pts
    a, b = Vector(top), Vector(bottom)
    size = (a - b).length
    main = run(a, b, 14, size * .035, 1)
    for i in (4, 7, 9):
        d = Vector((rnd.choice((-1, 1)) * size * .22, 0, -size * .2))
        run(main[i], main[i] + d, 6, size * .025, .5)
    m = bpy.data.materials.new("Bolt")
    nt, n, l = nodes(m)
    n.clear()
    e, o = n.new("ShaderNodeEmission"), n.new("ShaderNodeOutputMaterial")
    e.inputs[0].default_value, e.inputs[1].default_value = (.78, .7, 1, 1), 9
    l.new(e.outputs[0], o.inputs[0])
    cu.materials.append(m)
    ob = bpy.data.objects.new("Bolt", cu)
    sc.collection.objects.link(ob)
    f = F(t)
    for k, hide in ((1, True), (f, False), (f + 1, True), (f + 3, False), (f + 5, True)):
        ob.hide_render = hide
        ob.keyframe_insert("hide_render", frame=k)


# ------------------------------------------------------------------ shot 2: the seal
def seal_scene():
    sc = bpy.data.scenes.new("Seal")
    lo, hi = F(T.SEAL_IN), F(T.SEAL_OUT) - 1
    sc.frame_start, sc.frame_end = lo, hi
    settings(sc, False)
    sky(sc, (.004, .001, .009), (.007, .002, .016), (.022, .010, .045), lo, hi, 9)

    # The art is 128 across and ends up filling the screen: enlarge it, then sharpen
    # the edge again, so it is the same drawing with clean lines.
    big = os.path.join(ROOT, "build", "fmv", "intro", "seal_big.png")
    os.makedirs(os.path.dirname(big), exist_ok=True)
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-i",
                    os.path.join(ROOT, "textures", "lamashtu", "seal.png"), "-vf",
                    "alphaextract,scale=2048:2048:flags=bicubic,gblur=sigma=13,format=gray", big], check=True)
    img = bpy.data.images.load(big)
    img.colorspace_settings.name = "Non-Color"
    bpy.context.window.scene = sc
    bpy.ops.mesh.primitive_plane_add(size=4)
    o = bpy.context.object
    o.name = "Seal of Ninurta"
    o.rotation_euler = (math.pi / 2, 0, 0)
    m = bpy.data.materials.new("Seal gold")
    o.data.materials.append(m)
    nt, n, l = nodes(m)
    b = n["Principled BSDF"]
    b.inputs["Base Color"].default_value = (.75, .45, .10, 1)
    b.inputs["Metallic"].default_value, b.inputs["Roughness"].default_value = .8, .4
    b.inputs["Emission Color"].default_value = (1.0, .50, .09, 1)
    tex = n.new("ShaderNodeTexImage")
    tex.image = img
    cut = n.new("ShaderNodeMapRange")
    cut.interpolation_type = "SMOOTHSTEP"
    cut.inputs["From Min"].default_value, cut.inputs["From Max"].default_value = .33, .41
    l.new(tex.outputs[0], cut.inputs["Value"])
    l.new(cut.outputs[0], b.inputs["Alpha"])
    key(b.inputs["Emission Strength"], "default_value",
        ((lo, 0), (F(T.SEAL_IN + 1.2), .05), (F(T.SEAL_FULL), .55), (F(T.SEAL_PASS) - 8, .9),
         (F(T.SEAL_PASS), 1.1)))
    fade = b.inputs["Specular IOR Level"]
    fade.default_value = .2
    flash = light(sc, "Lightning", "SUN", 0, (.75, .78, 1), (.4, 1, -.5))
    key(flash.data, "energy", flashes(0, 5, lo, hi))

    path = []
    p0, p1 = F(T.SEAL_IN), F(T.SEAL_PASS)
    for f in range(lo, hi + 1):
        s = (f - p0) / (p1 - p0)
        d = 14 * (1 - s) ** 1.15 if s < .9 else 14 * .1 ** 1.15 * (1 - (s - .9) / .1)
        path.append((f, (.10 * math.sin(s * 3), -d, -.42 * min(1, max(0, d / 15)) - .12), 0, 0))
    c = camera(sc, 34, path)
    c.data.shift_y = 0
    key(o, "rotation_euler", ((lo, (math.pi / 2, math.radians(-7), 0)), (hi, (math.pi / 2, math.radians(3), 0))))
    return sc


# --------------------------------------------------------------- shot 3: the mansion
# The model is used at ten times its size. The door faces +X, under the tall tower;
# the gate is at the front (-Y); maze, then cliff, at the back (+Y).
EAGLE_AT = (-.325, -2.425, 3.985)
HEAD = (-.05, -2.52, 4.75)
# (seconds into the shot, camera, what it looks at)
PATH = (
    (0.0, (1.2, 12.0, 5.6), (.5, 8.0, 1.2)),
    (3.0, (1.0, 10.8, 5.0), (.2, 6.2, -.3)),
    (6.5, (.6, 7.8, 3.5), (-.3, 3.0, -.5)),
    (9.5, (1.5, 4.9, 2.2), (-1.0, -1.2, .4)),
    (12.5, (3.7, 1.2, 1.3), (-.6, -2.2, .5)),
    (15.0, (4.3, -1.5, .55), (.2, -2.4, .0)),
    (17.3, (4.0, -3.5, .55), (.1, -2.6, .05)),
    (20.0, (1.6, -7.2, 1.3), (-1.4, -2.8, .7)),
    (22.5, (-2.9, -8.6, 2.5), (-1.8, -2.5, 1.0)),
    (25.0, (-7.3, -4.6, 3.3), (-1.8, -2.3, 1.5)),
    (27.3, (-6.6, .6, 4.0), (-1.3, -2.3, 2.4)),
    (29.4, (-2.0, 2.3, 4.6), (-.5, -2.4, 3.9)),
    (31.0, (1.5, .2, 4.95), HEAD),
    (32.6, (2.45, -1.9, 4.85), HEAD),
    (34.2, (2.5, -3.9, 4.8), HEAD),
    (35.8, (2.0, -5.3, 4.0), (1.0, -5.6, 1.6)),
    (37.4, (1.9, -6.7, 2.5), (1.1, -8.0, -1.6)),
    (39.0, (2.9, -9.2, .9), (1.0, -8.5, -1.6)),
    (40.8, (3.3, -11.9, -.9), (.5, -7.0, -.9)),
    (43.5, (1.5, -13.0, -2.35), (-.2, -3.0, 1.0)),
)


def flight():
    """PATH as a smooth move: a key a frame, no corners, turning the short way."""
    lo, hi = F(M0), F(T.END)
    t = np.array([p[0] for p in PATH])
    pos = np.array([p[1] for p in PATH], float)
    d = np.array([p[2] for p in PATH], float) - pos
    yaw = np.unwrap(np.arctan2(-d[:, 0], d[:, 1]))
    pit = np.arctan2(d[:, 2], np.hypot(d[:, 0], d[:, 1]))
    K = np.column_stack((pos, yaw, pit))
    m = np.gradient(K, t, axis=0)                       # a spline through the keys
    m[0] *= .6
    m[-1] = 0
    now = (np.arange(lo - 30, hi + 31) - lo) / T.FPS
    x = np.clip(now, 0, t[-1])
    i = np.clip(np.searchsorted(t, x, "right") - 1, 0, len(t) - 2)
    h = (t[i + 1] - t[i])[:, None]
    u = ((x - t[i]) / h[:, 0])[:, None]
    P = ((2 * u**3 - 3 * u**2 + 1) * K[i] + (u**3 - 2 * u**2 + u) * h * m[i]
         + (-2 * u**3 + 3 * u**2) * K[i + 1] + (u**3 - u**2) * h * m[i + 1])
    P[now < 0] = P[30] + (now[now < 0])[:, None] * m[0]  # already moving at the cut
    g = np.exp(-.5 * (np.arange(-20, 21) / 6) ** 2)
    g /= g.sum()
    Q = np.column_stack([np.convolve(np.pad(P[:, k], 20, "edge"), g, "valid") for k in range(5)])
    # Settled, it still breathes a little nearer.
    for j, n in enumerate(now):
        if n > t[-1] - 1:
            Q[j, 1] += .05 * max(0, n - t[-1] + 1) ** 1.5 / 3
    return [(lo + j - 30, tuple(Q[j, :3]), Q[j, 3], Q[j, 4]) for j in range(30, 30 + hi - lo + 1)]


def house_material(mat):
    nt, n, l = nodes(mat)
    b = next(x for x in n if x.type == "BSDF_PRINCIPLED")
    tex = next(x for x in n if x.type == "TEX_IMAGE")
    for k in ("Metallic", "Roughness", "Emission Color", "Emission Strength", "Normal"):
        for q in list(b.inputs[k].links):
            l.remove(q)
    b.inputs["Metallic"].default_value, b.inputs["Roughness"].default_value = 0, .85
    b.inputs["Specular IOR Level"].default_value = .25
    bump = n.new("ShaderNodeBump")                       # the stones catch the light
    bump.inputs["Strength"].default_value, bump.inputs["Distance"].default_value = .35, .05
    l.new(tex.outputs[0], bump.inputs["Height"])
    l.new(bump.outputs[0], b.inputs["Normal"])
    # The painted windows glow: bright, and far more red than blue.
    sep = n.new("ShaderNodeSeparateColor")
    l.new(tex.outputs[0], sep.inputs[0])
    sub = n.new("ShaderNodeMath")
    sub.operation = "SUBTRACT"
    l.new(sep.outputs[0], sub.inputs[0])
    l.new(sep.outputs[2], sub.inputs[1])
    win = n.new("ShaderNodeMapRange")
    win.inputs["From Min"].default_value, win.inputs["From Max"].default_value = .30, .55
    win.inputs["To Max"].default_value = 2.2
    l.new(sub.outputs[0], win.inputs["Value"])
    b.inputs["Emission Color"].default_value = (1, .50, .12, 1)
    l.new(win.outputs[0], b.inputs["Emission Strength"])
    # A little of the painting's own light, so a hedge in shadow is still a hedge.
    own, both = n.new("ShaderNodeEmission"), n.new("ShaderNodeAddShader")
    tint = n.new("ShaderNodeMix")
    tint.data_type, tint.blend_type = "RGBA", "MULTIPLY"
    tint.inputs[0].default_value = 1
    tint.inputs[7].default_value = (.72, .60, 1, 1)
    l.new(tex.outputs[0], tint.inputs[6])
    l.new(tint.outputs[2], own.inputs[0])
    own.inputs[1].default_value = .16
    end = next(x for x in n if x.type == "OUTPUT_MATERIAL")
    l.new(b.outputs[0], both.inputs[0])
    l.new(own.outputs[0], both.inputs[1])
    l.new(both.outputs[0], end.inputs["Surface"])


def fog(sc, lo, hi):
    bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, 4))
    o = bpy.context.object
    o.name, o.scale = "Fog", (90, 90, 24)
    m = bpy.data.materials.new("Fog")
    o.data.materials.append(m)
    nt, n, l = nodes(m)
    n.clear()
    v, out = n.new("ShaderNodeVolumePrincipled"), n.new("ShaderNodeOutputMaterial")
    l.new(v.outputs[0], out.inputs["Volume"])
    v.inputs["Color"].default_value = (.42, .26, .72, 1)
    v.inputs["Anisotropy"].default_value = .2
    v.inputs["Emission Color"].default_value = (.16, .05, .34, 1)
    geo = n.new("ShaderNodeNewGeometry")
    sep = n.new("ShaderNodeSeparateXYZ")
    l.new(geo.outputs["Position"], sep.inputs[0])
    noise = n.new("ShaderNodeTexNoise")
    noise.noise_dimensions = "4D"
    noise.inputs["Scale"].default_value, noise.inputs["Detail"].default_value = .22, 3
    l.new(geo.outputs["Position"], noise.inputs["Vector"])
    key(noise.inputs["W"], "default_value", ((lo, 0), (hi, 1.6)))
    # Thick below the rock, thinning to a haze over the walls, rolling as it goes.
    roll = n.new("ShaderNodeMath")
    roll.operation = "MULTIPLY_ADD"
    roll.inputs[1].default_value, roll.inputs[2].default_value = -8.0, 4.2
    l.new(noise.outputs[0], roll.inputs[0])
    add = n.new("ShaderNodeMath")
    l.new(sep.outputs["Z"], add.inputs[0])
    l.new(roll.outputs[0], add.inputs[1])
    low = n.new("ShaderNodeMapRange")
    low.interpolation_type = "SMOOTHERSTEP"
    for k, x in zip(("From Min", "From Max", "To Min", "To Max"), (-4.6, -.9, .5, .005)):
        low.inputs[k].default_value = x
    l.new(add.outputs[0], low.inputs["Value"])
    l.new(low.outputs[0], v.inputs["Density"])
    key(v.inputs["Emission Strength"], "default_value", flashes(.025, .12, lo, hi))


def eagle(sc, lo, hi):
    bpy.context.window.scene = sc
    e = fmv_eagle.bring()
    e.arm.location, e.arm.scale = EAGLE_AT, (.92,) * 3
    e.arm.rotation_mode = "XYZ"
    e.arm.rotation_euler = (0, 0, math.radians(42))       # between the door and the gate
    for p in e.obj.data.polygons:
        p.use_smooth = True
    b = next(x for x in e.obj.data.materials[0].node_tree.nodes if x.type == "BSDF_PRINCIPLED")
    b.inputs["Specular IOR Level"].default_value = .3
    at = lambda s: F(M0 + s)
    go = F(T.EAGLE)                                       # two slow beats, 1.5 s each
    wing = {0: (0, 0), 10: (.75, 24), 15: (1, 36), 26: (1, -55), 37: (1, 32), 48: (1, -50),
            56: (.9, 4), 68: (0, 0)}
    beak = {2: 0, 7: 1, 22: 1, 27: 0}

    def val(d, x, i=None):
        ks = sorted(d)
        g = (lambda k: d[k]) if i is None else (lambda k: d[k][i])
        if x <= ks[0]:
            return g(ks[0])
        for p, q in zip(ks, ks[1:]):
            if x <= q:
                u = (x - p) / (q - p)
                u = u * u * (3 - 2 * u)
                return g(p) + (g(q) - g(p)) * u
        return g(ks[-1])
    for f in range(lo, hi + 1):
        s = (f - lo) / T.FPS
        busy = go - 2 <= f <= go + 70
        if not busy and (f - lo) % 3 and f != hi:
            continue
        # Idle: it breathes, and turns its head now and then. It watches the camera by.
        yaw = 16 * math.sin(s * .7) * (1 if math.sin(s * .31) > 0 else .3)
        w = max(0, min(1, (s - 30.3) / .8)) * (1 - max(0, min(1, (s - 35.5) / 1.5)))
        yaw = yaw * (1 - w) + w * (58 - 50 * max(0, min(1, (s - 31.0) / 3.4)))
        x = f - go
        e.pose(f, val(wing, x, 0), val(wing, x, 1), val(beak, x), (yaw, 4 * val(beak, x)),
               2.0 * math.sin(s * 2.1), 0)
    linear(e.obj.data.shape_keys)
    return e


def house(sc):
    with bpy.data.libraries.load(os.path.join(ROOT, "fmv", "models", "Mansion V2.blend")) as (s, d):
        d.objects = ["Mesh_0"]
    h = d.objects[0]
    h.name = "Mansion"
    h.data.transform(Matrix.Scale(10, 4) @ h.matrix_world)
    h.matrix_world = Matrix.Identity(4)
    for v in h.data.vertices:            # the tall tower's roof: no spike, and level, for the eagle
        if v.co.z > 4.06 and abs(v.co.x + .33) < .26 and abs(v.co.y + 2.46) < .42 and not 4.3 < v.co.z < 4.6:
            v.co.z = 4.06
    sc.collection.objects.link(h)
    house_material(h.data.materials[0])
    return h


def mansion_scene():
    sc = bpy.data.scenes.new("Mansion")
    lo, hi = F(M0), F(T.END)
    sc.frame_start, sc.frame_end = lo, hi
    settings(sc, True)
    bpy.context.window.scene = sc
    sky(sc, (.042, .011, .092), (.007, .001, .020), (.064, .022, .122), lo, hi, 2.3)
    house(sc)
    light(sc, "Moon", "SUN", 2.6, (.66, .64, 1.0), (-.75, .45, -.62), size=.03)
    light(sc, "Fill", "SUN", 1.5, (.52, .38, 1.0), (.5, -.6, -.45), size=.5)
    light(sc, "Door lamp", "POINT", 45, (1, .50, .16), (0, 0, -1), (1.15, -2.5, .30), .12)
    bl = light(sc, "Lightning", "SUN", 0, (.80, .80, 1), (.55, .75, -.6))
    key(bl.data, "energy", flashes(0, 8, lo, hi))
    fog(sc, lo, hi)
    e = eagle(sc, lo, hi)
    # A light that is only the eagle's, or it is a dark bird on a dark sky.
    light(sc, "Eagle key", "SPOT", 75, (.85, .80, 1), HEAD, (3.2, -4.4, 6.0), .2).data.spot_size = .55
    light(sc, "Eagle rim", "SPOT", 90, (.60, .35, 1), HEAD, (-2.5, -.2, 6.2), .2).data.spot_size = .55
    camera(sc, 30, flight())
    # Bolts stand where the camera happens to be looking.
    for (t, _), (top, bottom), seed in (
            ((34.5, 0), ((-9, -42, 24), (-6, -42, -3)), 3), ((48.9, 0), ((-34, 9, 24), (-34, 4, -3)), 5),
            ((55.5, 0), ((38, 6, 26), (38, 2, -2)), 8), ((T.LAND + .4, 0), ((9, 34, 27), (6.5, 34, 0)), 11)):
        bolt(sc, t, top, bottom, seed, .13)
    return sc


if __name__ == "__main__":
    bpy.context.preferences.filepaths.save_version = 0
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    first = bpy.context.scene
    scenes = [seal_scene(), mansion_scene()]
    bpy.data.scenes.remove(first)
    bpy.ops.file.pack_all()
    out = os.path.join(ROOT, "blender models", "FMV", "Intro.blend")
    bpy.ops.wm.save_as_mainfile(filepath=out)
    print("@@ saved", out)

    if "--still" in args:
        d = args[args.index("--out") + 1] if "--out" in args else RAW
        for f in args[args.index("--still") + 1].split(","):
            sc = next(s for s in scenes if s.frame_start <= int(f) <= s.frame_end)
            bpy.context.window.scene = sc
            sc.frame_set(int(f))
            sc.render.filepath = os.path.join(d, "still_%04d.png" % int(f))
            bpy.ops.render.render(write_still=True, scene=sc.name)
            print("@@ still", f)

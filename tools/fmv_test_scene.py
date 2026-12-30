"""The 10-second FMV test: builds the scene, saves it, and renders its frames.

    blender -b --factory-startup --python-exit-code 1 -P tools/fmv_test_scene.py -- [--still 20,80,140] [--render]

Writes "blender models/FMV/FMV Test.blend" and build/fmv/test/####.png (frames 1..150).
--still renders only those frames. THE RENDER SETTINGS FOR ANY FMV ARE IN
render_settings(), and tools/FMV_NOTES.txt says why.

    1..60    Sharur over the glowing Seal: a slow camera, fog
    61..105  the Anzu Emergent close up in the dark, two lightning flashes
    106..150 it rears, roars and slams; white, then black. Frame 140 is the hit
"""
import bpy, math, os, random, sys
from mathutils import Matrix, Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MODELS = os.path.join(ROOT, "blender models")
OUT = os.path.join(ROOT, "build", "fmv", "test")
A_END, B_END, END, HIT = 60, 105, 150, 140
S = 3.0                                 # the Anzu's size
LION_Y = 9.0                            # where it stands, behind the Seal

args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []


def render_settings(sc):
    r = sc.render
    r.resolution_x, r.resolution_y, r.resolution_percentage = 320, 240, 100
    r.pixel_aspect_x = r.pixel_aspect_y = 1
    r.fps, r.fps_base = 15, 1
    r.image_settings.file_format = "PNG"
    r.image_settings.color_mode = "RGB"
    r.image_settings.color_depth = "8"
    r.filter_size = 1.2                 # a little sharper: 320 pixels is few
    r.film_transparent = False
    sc.view_settings.view_transform = "Standard"
    sc.view_settings.look = "None"
    r.filepath = os.path.join(OUT, "")
    r.engine = "BLENDER_EEVEE"
    e = sc.eevee
    e.taa_render_samples = 48
    e.use_raytracing = True
    e.use_shadows = True
    e.volumetric_tile_size = "4"
    e.volumetric_samples = 96
    e.volumetric_end = 60


def append(blend, names, actions=()):
    with bpy.data.libraries.load(os.path.join(MODELS, blend)) as (src, dst):
        dst.objects = list(names)
        dst.actions = list(actions)
    for o in dst.objects:
        bpy.context.scene.collection.objects.link(o)
        if o.type == "MESH" and not o.parent:       # its size is in its scale
            o.data.transform(Matrix.Diagonal((*o.scale, 1)))
    return dst.objects


def material(name, colour, metal=0.0, rough=0.4, coat=0.0, emit=None, strength=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    b.inputs["Base Color"].default_value = (*colour, 1)
    b.inputs["Metallic"].default_value = metal
    b.inputs["Roughness"].default_value = rough
    b.inputs["Coat Weight"].default_value = coat
    if emit:
        b.inputs["Emission Color"].default_value = (*emit, 1)
        b.inputs["Emission Strength"].default_value = strength
    return m, b


def key(owner, path, pairs, interp="LINEAR", index=-1):
    for f, v in pairs:
        if index >= 0:
            getattr(owner, path)[index] = v
        else:
            setattr(owner, path, v)
        owner.keyframe_insert(path, frame=f, index=index)
    act = owner.animation_data.action
    for layer in act.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                for c in bag.fcurves:
                    if c.data_path == path:
                        for k in c.keyframe_points:
                            k.interpolation = interp


def light(name, kind, loc, energy, colour, size=1.0, aim=None):
    d = bpy.data.lights.new(name, kind)
    d.energy, d.color = energy, colour
    if kind == "SPOT":
        d.spot_size, d.spot_blend, d.shadow_soft_size = math.radians(size), 0.5, 0.15
    elif kind == "AREA":
        d.size = size
    else:
        d.shadow_soft_size = size
    o = bpy.data.objects.new(name, d)
    o.location = loc
    if aim is not None:
        o.rotation_euler = (Vector(aim) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    bpy.context.scene.collection.objects.link(o)
    return o


def camera(name, lens):
    c = bpy.data.objects.new(name, bpy.data.cameras.new(name))
    c.data.lens, c.data.clip_start, c.data.clip_end = lens, 0.05, 100
    bpy.context.scene.collection.objects.link(c)
    return c


def look(cam, frame, loc, at):
    cam.location = loc
    cam.rotation_mode = "QUATERNION"
    q = (Vector(at) - Vector(loc)).to_track_quat("-Z", "Y")
    cam.rotation_quaternion = q
    cam.keyframe_insert("location", frame=frame)
    cam.keyframe_insert("rotation_quaternion", frame=frame)


# ---------------------------------------------------------------- the set
for o in list(bpy.data.objects):
    bpy.data.objects.remove(o)
sc = bpy.context.scene
sc.name = "FMV Test"
sc.frame_start, sc.frame_end = 1, END
render_settings(sc)

w = bpy.data.worlds.new("Night")
sc.world = w
w.use_nodes = True
w.node_tree.nodes["Background"].inputs[0].default_value = (0.010, 0.014, 0.030, 1)

fog = bpy.data.materials.new("Fog")
fog.use_nodes = True
fog.node_tree.nodes.clear()
v = fog.node_tree.nodes.new("ShaderNodeVolumePrincipled")
v.inputs["Density"].default_value = 0.014
v.inputs["Color"].default_value = (0.7, 0.8, 1, 1)
o = fog.node_tree.nodes.new("ShaderNodeOutputMaterial")
fog.node_tree.links.new(v.outputs[0], o.inputs["Volume"])
bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 6, 6))
bpy.context.object.name = "Fog"
bpy.context.object.scale = (50, 50, 14)
bpy.context.object.data.materials.append(fog)

marble, b = material("Black marble", (0.012, 0.012, 0.016), rough=0.16, coat=0.6)
nt = marble.node_tree
noise = nt.nodes.new("ShaderNodeTexNoise")
noise.inputs["Scale"].default_value = 1.4
noise.inputs["Detail"].default_value = 3
ramp = nt.nodes.new("ShaderNodeMapRange")
ramp.inputs["To Min"].default_value, ramp.inputs["To Max"].default_value = 0.08, 0.34
nt.links.new(noise.outputs[0], ramp.inputs["Value"])
nt.links.new(ramp.outputs[0], b.inputs["Roughness"])
bpy.ops.mesh.primitive_plane_add(size=70, location=(0, 6, 0))
bpy.context.object.name = "Floor"
bpy.context.object.data.materials.append(marble)

stone, _ = material("Pillar", (0.055, 0.06, 0.075), rough=0.3, coat=0.3)
for i in range(12):
    a = math.radians(i * 30 + 15)
    x, y = math.sin(a) * 8.5, 5 + math.cos(a) * 11
    if y < -2 and abs(x) < 6:
        continue
    for r, h, z in ((0.62, 13, 6.5), (0.9, 0.5, 0.25), (0.75, 0.25, 0.62)):
        bpy.ops.mesh.primitive_cylinder_add(vertices=40, radius=r, depth=h, location=(x, y, z))
        p = bpy.context.object
        p.name = "Pillar"
        p.data.polygons.foreach_set("use_smooth", [len(f.vertices) == 4 for f in p.data.polygons])
        p.data.materials.append(stone)

# ---------------------------------------------------------------- the Seal
seal, = append("Catacombs/Seal.blend", ["Plane"])
seal.name = "Seal"
seal.scale = (0.2, 0.2, 0.2)
seal.location = (0, 0, 0.02)
gold, gb = material("Seal glow", (0.8, 0.45, 0.08), metal=1, rough=0.25,
                    emit=(1.0, 0.42, 0.06), strength=1.4)
img = next(n.image for m in seal.data.materials if m and m.node_tree
           for n in m.node_tree.nodes if n.type == "TEX_IMAGE" and "seal" in n.image.name)
nt = gold.node_tree                     # the art's alpha cuts the shape out
tex = nt.nodes.new("ShaderNodeTexImage")
tex.image = img
nt.links.new(tex.outputs["Alpha"], gb.inputs["Alpha"])
seal.data.materials.clear()
seal.data.materials.append(gold)
seal.data.polygons.foreach_set("material_index", [0] * len(seal.data.polygons))
g = gb.inputs["Emission Strength"]
for f, val in ((1, 0.2), (40, 2.2), (60, 2.6), (106, 1.2), (END, 1.2)):
    g.default_value = val
    g.keyframe_insert("default_value", frame=f)

# ---------------------------------------------------------------- Sharur
mace, = append("Underworld/Sharur.blend", ["Cube"])
mace.name = "Sharur"
bev = mace.modifiers.new("Bevel", "BEVEL")
bev.width, bev.segments, bev.limit_method = 0.006, 3, "ANGLE"
bev.harden_normals = True
look_of = {
    "handle": ((0.16, 0.07, 0.04), 0.2, 0.30), "gold": ((1.0, 0.62, 0.18), 1.0, 0.16),
    "ball": ((0.95, 0.58, 0.20), 0.65, 0.30), "red": ((0.6, 0.01, 0.015), 0.1, 0.08)}
for i, m in enumerate(list(mace.data.materials)):
    c, metal, rough = look_of.get(m.name.split(".")[0], ((0.5, 0.5, 0.5), 1, 0.2))
    mace.data.materials[i] = material("Sharur " + m.name, c, metal, rough, 0.5)[0]
mace.scale = (1.5, 1.5, 1.5)
mace.rotation_euler = (math.radians(6), 0, 0)
key(mace, "location", ((1, 0.45), (60, 0.62)), index=2)
key(mace, "rotation_euler", ((1, 0.0), (60, math.radians(120))), index=2)
key(mace, "hide_render", ((1, False), (A_END, False), (A_END + 1, True)), "CONSTANT")

# ---------------------------------------------------------------- the Anzu
arm, lion = append("Underworld/Anzu Emergent.blend", ["purebind_armature", "geometry_0"],
                   ["breath_poise", "rear_slam"])
root = bpy.data.objects.new("Anzu root", None)
sc.collection.objects.link(root)
root.location, root.scale = (0, LION_Y, 205 / 700 * S), (S, S, S)
top = arm
while top.parent:
    top = top.parent
top.parent = root
hide = bpy.data.materials.new("Anzu hide")
hide.use_nodes = True
b = hide.node_tree.nodes["Principled BSDF"]
t = hide.node_tree.nodes.new("ShaderNodeTexImage")
big = bpy.data.images.get("Material_baseColor.png")
if big is None:
    with bpy.data.libraries.load(os.path.join(MODELS, "Underworld/Anzu Emergent.blend")) as (src, dst):
        dst.images = ["Material_baseColor.png"]
    big = dst.images[0]
t.image = big
hide.node_tree.links.new(t.outputs[0], b.inputs["Base Color"])
b.inputs["Roughness"].default_value = 0.34
b.inputs["Coat Weight"].default_value = 0.35
lion.data.materials.clear()
lion.data.materials.append(hide)
lion.data.polygons.foreach_set("use_smooth", [True] * len(lion.data.polygons))
m = lion.modifiers.new("Subsurf", "SUBSURF")
m.levels = m.render_levels = 1

ad = arm.animation_data or arm.animation_data_create()
ad.action = None
for tr in list(ad.nla_tracks):
    ad.nla_tracks.remove(tr)
tr = ad.nla_tracks.new()
tr.name = "FMV"
acts = {a.name.split(".")[0]: a for a in bpy.data.actions if a.name.split(".")[0] in ("breath_poise", "rear_slam")}
s = tr.strips.new("poise", A_END + 1, acts["breath_poise"])
s.scale = (B_END - A_END - 1) / 46
s = tr.strips.new("slam", B_END + 1, acts["rear_slam"])
s.scale = (HIT - B_END - 1) / 52            # its frame 53 lands on HIT
for s in tr.strips:
    if hasattr(s, "action_slot") and s.action_slot is None and len(s.action.slots):
        s.action_slot = s.action.slots[0]
key(lion, "hide_render", ((1, True), (A_END, True), (A_END + 1, False)), "CONSTANT")

# ---------------------------------------------------------------- light
light("Shaft", "SPOT", (0, 0.6, 11), 2600, (0.62, 0.78, 1.0), 20, (0, 0, 0))
light("Mace rim", "AREA", (-1.8, 1.6, 2.4), 160, (0.35, 0.55, 1.0), 1.5, (0, 0, 1.2))
light("Mace key", "AREA", (1.3, -2.2, 2.6), 170, (1.0, 0.72, 0.42), 1.2, (0, 0, 1.2))
k = light("Anzu under", "AREA", (1.9, LION_Y - 3.6, 0.5), 110, (1.0, 0.36, 0.10), 1.6, (0, LION_Y - 0.8, 1.2))
rim = light("Anzu rim", "AREA", (-3.4, LION_Y + 2.6, 4.0), 420, (0.30, 0.50, 1.0), 1.6, (0, LION_Y, 1.2))
for l, e in ((k, 110), (rim, 420)):
    key(l.data, "energy", ((1, 0), (A_END, 0), (A_END + 1, e), (B_END + 1, e * 1.6)), "CONSTANT")
bolt = light("Lightning", "AREA", (5.5, LION_Y + 5, 8), 0, (0.75, 0.85, 1.0), 4, (0, LION_Y - 1, 1))
B = 7000
key(bolt.data, "energy", (
    (1, 0), (78, 0), (79, B), (80, B * .25), (81, B * .8), (83, B * .15), (86, 0),
    (97, 0), (98, B * .7), (100, B * .1), (102, 0), (116, 0), (117, B), (119, B * .2),
    (120, B * .7), (124, 0)))

# ---------------------------------------------------------------- cameras
a = camera("Cam A", 40)
for f, u in ((1, 0), (20, 0.3), (40, 0.65), (60, 1)):
    ang, r = math.radians(-38 + 34 * u), 3.7 - 1.5 * u
    look(a, f, (math.sin(ang) * r, -math.cos(ang) * r, 2.9 - 1.2 * u), (0, 0, 0.8 + 0.4 * u))
c = camera("Cam B", 48)
look(c, 61, (1.25, LION_Y - 4.0, 0.95), (0.05, LION_Y - 1.0, 0.95))
look(c, 105, (0.7, LION_Y - 2.9, 1.05), (0.0, LION_Y - 1.0, 1.05))
d = camera("Cam C", 30)
look(d, 106, (-1.4, LION_Y - 4.0, 0.45), (0, LION_Y - 0.4, 1.15))
look(d, 134, (-1.0, LION_Y - 3.5, 0.35), (0, LION_Y - 0.3, 1.45))
random.seed(4)
for f in range(HIT, HIT + 9):                       # the hit shakes the camera
    j = 0.14 * (1 - (f - HIT) / 9)
    look(d, f, (-0.95 + random.uniform(-j, j), LION_Y - 3.45, 0.45 + random.uniform(-j, j)),
         (random.uniform(-j, j), LION_Y - 0.8, 1.15 + random.uniform(-j, j)))
for f, cam in ((1, a), (A_END + 1, c), (B_END + 1, d)):
    mk = sc.timeline_markers.new(cam.name, frame=f)
    mk.camera = cam
sc.camera = a

# White at the hit, black at the end: the exposure, so it is in the render itself.
vs = sc.view_settings
for f, e in ((1, -8), (14, 0), (HIT - 1, 0), (HIT, 3.2), (HIT + 2, 0.7), (HIT + 4, 0), (END - 1, -9), (END, -10)):
    vs.exposure = e
    sc.keyframe_insert("view_settings.exposure", frame=f)

os.makedirs(OUT, exist_ok=True)
bpy.ops.file.pack_all()
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(MODELS, "FMV", "FMV Test.blend"))
print("@@ saved")

if "--still" in args:
    for f in args[args.index("--still") + 1].split(","):
        sc.frame_set(int(f))
        sc.render.filepath = os.path.join(OUT, "still_%04d" % int(f))
        bpy.ops.render.render(write_still=True)
        print("@@ still", f)
if "--render" in args:
    sc.render.filepath = os.path.join(OUT, "")
    bpy.ops.render.render(animation=True)
    print("@@ rendered")

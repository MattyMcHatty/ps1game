"""The bad ending FMV's models: Anzu and the cloud dome, in Blender.

  blender -b --factory-startup --python-exit-code 1 -P tools/fmv_bad_ending_scene.py

Writes "blender models/FMV/Bad Ending.blend", with one Anzu in three scenes: "Clouds" (the
dome alone), "Sky" and "Space" (him alone, on nothing). Also, into build/fmv/badend/:
points.npz (his surface for every frame, which is what the fire burns on) and earth.npy
(the Earth model's skin, flattened to a map). tools/fmv_bad_ending_fx.py puts the pictures
together and draws the fire, the Earth and the explosions. Times and places:
tools/fmv_bad_ending_timing.py."""
import bpy, math, os, sys
import numpy as np
from mathutils import Euler, Matrix, Quaternion, Vector
from mathutils.bvhtree import BVHTree

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import fmv_bad_ending_timing as T

OUT = os.path.join(ROOT, "build", "fmv", "badend")
MODELS = os.path.join(ROOT, "fmv", "models")
os.makedirs(OUT, exist_ok=True)
SPACE0 = T.frame(T.SPACE)


def scene(name, lo, hi):
    sc = bpy.data.scenes.new(name)
    sc.frame_start, sc.frame_end = lo, hi
    r = sc.render
    r.resolution_x, r.resolution_y, r.resolution_percentage = T.W, T.H, 100
    r.fps, r.fps_base = T.FPS, 1
    r.engine, r.filter_size = "BLENDER_EEVEE", 1.1
    r.film_transparent = name != "Clouds"
    r.image_settings.file_format = "PNG"
    r.image_settings.color_mode = "RGBA" if name != "Clouds" else "RGB"
    r.filepath = os.path.join(OUT, name, "")
    sc.eevee.taa_render_samples = 32
    sc.eevee.use_raytracing = False
    sc.view_settings.view_transform, sc.view_settings.look = "Standard", "None"
    w = bpy.data.worlds.new(name)
    sc.world = w
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0, 0, 0, 1)
    c = bpy.data.objects.new(name + " camera", bpy.data.cameras.new(name + " camera"))
    c.data.sensor_width = 36
    c.data.lens = 36 * T.FOCAL / T.W
    c.data.clip_start, c.data.clip_end = .05, 500
    sc.collection.objects.link(c)
    sc.camera = c
    return sc


def sun(sc, name, energy, colour, aim, angle=.1):
    d = bpy.data.lights.new(name, "SUN")
    d.energy, d.color, d.angle = energy, colour, angle
    o = bpy.data.objects.new(name, d)
    o.rotation_euler = Vector(aim).to_track_quat("-Z", "Y").to_euler()
    sc.collection.objects.link(o)
    return o


def linear(id_data):
    for layer in id_data.animation_data.action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                for c in bag.fcurves:
                    for k in c.keyframe_points:
                        k.interpolation = "LINEAR"


def load(file, names):
    with bpy.data.libraries.load(os.path.join(MODELS, file)) as (s, d):
        d.objects = list(names)
        d.actions = list(s.actions)
    return d.objects


# ---------------------------------------------------------------------- the Earth's skin
def flatten_earth(w=2048, h=1024):
    """The model's texture as a longitude/latitude map. He -Y is the map's middle."""
    path = os.path.join(OUT, "earth.npy")
    if os.path.exists(path):
        return
    (o,) = load("Earth.blend", ["Mesh_0"])
    me = o.data
    tree = BVHTree.FromPolygons([v.co for v in me.vertices], [p.vertices[:] for p in me.polygons])
    img = next(n.image for n in me.materials[0].node_tree.nodes
               if n.type == "TEX_IMAGE" and any(l.to_socket.name == "Base Color" for l in n.outputs[0].links))
    iw, ih = img.size
    px = np.empty(iw * ih * 4, np.float32)
    img.pixels.foreach_get(px)
    px = px.reshape(ih, iw, 4)[:, :, :3]
    uv = me.uv_layers[0].data
    from mathutils.geometry import barycentric_transform
    U = np.zeros((h, w, 2), np.float32)
    polys = [(p.vertices[:], p.loop_start) for p in me.polygons]
    co = [v.co.copy() for v in me.vertices]
    for y in range(h):
        la = math.pi * (.5 - (y + .5) / h)
        cl, sl = math.cos(la), math.sin(la)
        for x in range(w):
            lo = 2 * math.pi * ((x + .5) / w - .5)
            d = Vector((math.sin(lo) * cl, -math.cos(lo) * cl, sl))
            hit = tree.ray_cast(d * 3, -d)
            if hit[0] is None:
                continue
            v, s = polys[hit[2]]
            p = barycentric_transform(hit[0], co[v[0]], co[v[1]], co[v[2]],
                                      *[Vector((*uv[s + k].uv, 0)) for k in range(3)])
            U[y, x] = p[0], p[1]
    xi = np.clip((U[:, :, 0] % 1 * iw).astype(int), 0, iw - 1)
    yi = np.clip((U[:, :, 1] % 1 * ih).astype(int), 0, ih - 1)
    np.save(path, px[yi, xi])
    bpy.data.objects.remove(o)
    print("@@ earth map", w, h)


# --------------------------------------------------------------------------------- Anzu
def bring_anzu():
    o, arm = load("Anzu Enlightened.blend", ["Anzu Enlightened", "SmartRigArmature"])
    o.name, arm.name = "Anzu Enlightened", "Anzu rig"
    acts = {k: next(a for a in bpy.data.actions if a.name.split(".")[0] == k) for k in ("float", "glide", "raise")}
    return o, arm, acts


def read_clips(sc, arm, acts):
    """Every bone's own turn and shift, for every frame of the three clips."""
    out = {}
    arm.animation_data_create()
    for name, act in acts.items():
        arm.animation_data.action = act
        arm.animation_data.action_slot = act.slots[0]
        rows = []
        for f in range(1, int(act.frame_range[1]) + 1):
            sc.frame_set(f)
            rows.append({b.name: b.matrix_basis.decompose()[:2] for b in arm.pose.bones})
        out[name] = rows
    arm.animation_data.action = None
    return out


def pose(table, t, clips=None):
    """The clips' mix at time t: {bone: (shift, turn)}"""
    parts = []
    for clip, f, w in clips or T.clips(t):
        if w > 0:
            rows = table[clip]
            i = min(len(rows) - 1, int(f) - 1)
            j, u = min(len(rows) - 1, i + 1), f - int(f)
            parts.append((rows[i], rows[j], u, w))
    done = {}
    for n in parts[0][0]:
        loc, quat, total = Vector(), None, 0
        for a, b, u, w in parts:
            qa, qb = a[n][1], b[n][1].copy()
            if qa.dot(qb) < 0:
                qb.negate()
            q = qa.slerp(qb, u)
            loc += a[n][0].lerp(b[n][0], u) * w
            total += w
            if quat is None:
                quat = q
            else:
                if quat.dot(q) < 0:
                    q.negate()
                quat = quat.slerp(q, w / total)
        done[n] = (loc / total, quat)
    return done


def place(t):
    """Where he is: a matrix for the whole of him."""
    if t < T.SPACE:
        return Matrix.Translation((0, 0, T.climb(t)))
    x, y, s, yaw, tilt, bank, nose = T.anzu(t)
    d = T.FOCAL / s                      # the camera is at the origin, looking along +Y
    mid = Vector(((x - T.W / 2) / s, d, -(y - T.H / 2) / s))
    turn = Matrix.Rotation(tilt, 4, "Y") @ Matrix.Rotation(yaw, 4, "Z") @ Matrix.Rotation(bank, 4, "Y") @ Matrix.Rotation(nose, 4, "X")
    return Matrix.Translation(mid) @ turn @ Matrix.Translation((0, 0, -1.1))


def animate(arm, root, table):
    last = {}
    for b in arm.pose.bones:
        b.rotation_mode = "QUATERNION"
    root.rotation_mode = "QUATERNION"
    for f in range(1, T.frame(T.OUT_END) + 1):
        t = T.at(f)
        for n, (loc, q) in pose(table, t).items():
            b = arm.pose.bones[n]
            if n in last and last[n].dot(q) < 0:
                q.negate()
            last[n] = q.copy()
            b.location, b.rotation_quaternion = loc, q
            b.keyframe_insert("location", frame=f)
            b.keyframe_insert("rotation_quaternion", frame=f)
        m = place(t)
        root.location, q = m.to_translation(), m.to_quaternion()
        if "root" in last and last["root"].dot(q) < 0:
            q.negate()
        last["root"] = q.copy()
        root.rotation_quaternion = q
        root.keyframe_insert("location", frame=f)
        root.keyframe_insert("rotation_quaternion", frame=f)
    linear(arm)
    linear(root)


def surface(sc_of, o, root, lo, hi, n=2600, staff=700):
    """Points spread over him, and how to put them on the screen, every frame."""
    me = o.data
    rnd = np.random.default_rng(5)
    vg = {g.index: g.name for g in o.vertex_groups}
    main = [max(((g.weight, vg[g.group]) for g in v.groups), default=(0, ""))[1] for v in me.vertices]
    tri = np.array([p.vertices[:3] for p in me.polygons])
    area = np.array([p.area for p in me.polygons])
    rod = np.array([all(main[v] == "Staff" for v in p.vertices) for p in me.polygons])
    pick = np.concatenate([rnd.choice(np.nonzero(k)[0], c, p=area[k] / area[k].sum())
                           for k, c in ((~rod, n), (rod, staff)) if c])
    u, v = rnd.random(n + staff), rnd.random(n + staff)
    flip = u + v > 1
    u[flip], v[flip] = 1 - u[flip], 1 - v[flip]
    bary = np.stack((1 - u - v, u, v), 1)[:, :, None]
    P = np.zeros((hi + 1, n + staff, 3), np.float32)
    M = np.zeros((hi + 1, 4, 4), np.float32)
    tip = np.zeros((hi + 1, 3), np.float32)
    flat = np.empty(len(me.vertices) * 3, np.float32)
    for f in range(lo, hi + 1):
        sc = sc_of(f)
        bpy.context.window.scene = sc
        sc.frame_set(f)
        dg = bpy.context.evaluated_depsgraph_get()
        e = o.evaluated_get(dg)
        m = e.to_mesh()
        m.vertices.foreach_get("co", flat)
        co = np.c_[flat.reshape(-1, 3), np.ones(len(flat) // 3)] @ np.array(root.matrix_world.inverted() @ e.matrix_world).T
        P[f] = (co[tri[pick], :3] * bary).sum(1)
        rodv = P[f][n:] if staff else P[f]
        tip[f] = rodv[np.argsort(-rodv[:, 2])[:60]].mean(0)
        cam = sc.camera.evaluated_get(dg)
        pr = cam.calc_matrix_camera(dg, x=T.W, y=T.H)
        M[f] = np.array(pr @ cam.matrix_world.inverted() @ root.matrix_world)
        e.to_mesh_clear()
    np.savez(os.path.join(OUT, "points.npz"), P=P, M=M, tip=tip, staff=np.arange(n + staff) >= n)
    print("@@ points", P.shape)


# ------------------------------------------------------------------------------- the dome
def dome(sc, low=-15, high=25):
    """fmv clouds.jpg round the inside of a dome: a sixth of the way each, every other
    one mirrored so the joins meet. low, high: its own bottom and top, in degrees."""
    nx, ny, r = 96, 40, 120
    lo, hi = math.radians(low), math.radians(high)
    verts, faces, uvs = [], [], []
    rows = [math.radians(-89)] + [lo + (hi - lo) * j / ny for j in range(ny + 1)] + [math.radians(89)]
    vs = [.004] + [.004 + .992 * j / ny for j in range(ny + 1)] + [.996]
    for la in rows:
        for i in range(nx + 1):
            a = 2 * math.pi * i / nx
            verts.append((r * math.sin(a) * math.cos(la), r * math.cos(a) * math.cos(la), r * math.sin(la) + 1))
    for j in range(len(rows) - 1):
        for i in range(nx):
            k = j * (nx + 1) + i
            faces.append((k, k + 1, k + nx + 2, k + nx + 1))
            for ii, jj in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)):
                u = (6 * ii / nx + .5) % 2                 # straight ahead: the picture's middle
                if ii == i + 1 and u < (6 * i / nx + .5) % 2:
                    u += 2
                uvs.append((u, vs[jj]))
    me = bpy.data.meshes.new("Cloud dome")
    me.from_pydata(verts, [], faces)
    lay = me.uv_layers.new(name="UVMap")
    for i, c in enumerate(uvs):
        lay.data[i].uv = c
    o = bpy.data.objects.new("Cloud dome", me)
    sc.collection.objects.link(o)
    m = bpy.data.materials.new("Clouds")
    me.materials.append(m)
    m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    n.clear()
    img = n.new("ShaderNodeTexImage")
    img.image = bpy.data.images.load(os.path.join(MODELS, "fmv clouds.jpg"))
    img.extension, img.interpolation = "MIRROR", "Cubic"
    e, out = n.new("ShaderNodeEmission"), n.new("ShaderNodeOutputMaterial")
    l.new(img.outputs[0], e.inputs[0])
    l.new(e.outputs[0], out.inputs[0])


def aim(cam, t):
    p, to = T.sky_camera(t)
    return Vector(p), (Vector(to) - Vector(p)).to_track_quat("-Z", "Y")


if __name__ == "__main__":
    bpy.context.preferences.filepaths.save_version = 0
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    first = bpy.context.scene
    flatten_earth()

    clouds = scene("Clouds", 1, SPACE0 - 1)
    sky = scene("Sky", 1, SPACE0 - 1)
    space = scene("Space", SPACE0, T.frame(T.OUT_END))
    bpy.data.scenes.remove(first)
    bpy.context.window.scene = sky

    dome(clouds)
    for sc in (clouds, sky):
        c = sc.camera
        c.rotation_mode = "QUATERNION"
        for f in range(1, SPACE0):
            c.location, c.rotation_quaternion = aim(c, T.at(f))
            c.keyframe_insert("location", frame=f)
            c.keyframe_insert("rotation_quaternion", frame=f)
        linear(c)
    space.camera.rotation_euler = (math.pi / 2, 0, 0)

    o, arm, acts = bring_anzu()
    root = bpy.data.objects.new("Anzu place", None)
    for sc in (sky, space):
        for x in (o, arm, root):
            sc.collection.objects.link(x)
    table = read_clips(sky, arm, acts)
    arm.parent = root
    animate(arm, root, table)

    sun(sky, "Key", 2.6, (1, .95, .86), (.45, .8, -.5))
    sun(sky, "Fill", 1.3, (.55, .7, 1), (-.7, .5, -.1), .6)
    sun(sky, "Rim", 2.2, (.7, .85, 1), (-.3, -1, -.5))
    # In space the sun is behind the Earth: an edge of light from below, and a little blue.
    sun(space, "Sun", 4.0, (.72, .85, 1), (.1, -.75, .55))
    sun(space, "Key", 2.6, (.62, .74, 1), (.5, .8, -.35))
    sun(space, "Fill", 1.5, (.45, .55, 1), (-.8, .6, .1), .6)
    # The fire's own light on him.
    for sc, a, b in ((sky, T.IGNITE, None), (space, T.SPREAD, T.COVERED)):
        d = bpy.data.lights.new("Fire light", "POINT")
        d.color, d.shadow_soft_size = (1, .42, .1), .25
        lamp = bpy.data.objects.new("Fire light", d)
        lamp.parent = root
        sc.collection.objects.link(lamp)
        for f in range(sc.frame_start, sc.frame_end + 1):
            t = T.at(f)
            k = T.ramp(t, a, a + .5) * (1 + .18 * math.sin(f * 2.3) + .12 * math.sin(f * 5.1))
            d.energy = 26 * k * (1 if b is None else (1 - T.ramp(t, T.OUT, T.OUT + 2)) * (1 + .8 * T.ramp(t, a, b)))
            d.keyframe_insert("energy", frame=f)
            down = 0 if b is None else min(1, T.spread(t) / 2.7)
            lamp.location = (-.25, -.45, 2.05 - 1.1 * down)
            lamp.keyframe_insert("location", frame=f)

    bpy.ops.file.pack_all()
    out = os.path.join(ROOT, "blender models", "FMV", "Bad Ending.blend")
    bpy.ops.wm.save_as_mainfile(filepath=out)
    print("@@ saved", out)
    surface(lambda f: sky if f < SPACE0 else space, o, root, T.frame(T.IGNITE) - 2, T.frame(T.OUT_END))

"""Posing, preview and checking helpers for animations written as Python.

Runs INSIDE Blender. A clip is a small script (tools/anim_<boss>_<clip>.py) that
imports this, poses the rig frame by frame and calls finish(). The runbook is
tools/AUTHORING_AN_ANIMATION.txt; tools/anim_anzu_breath.py is the reference.

Everything is in WORLD axes, whatever the bones' own axes are: the bosses face
-Y, X is left/right, Z is up. So pitch() means the same thing on every rig.
"""
import bpy, math, os, shutil, subprocess, sys
from mathutils import Matrix, Vector

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
X, Y, Z = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))


def ease(t):
    """0..1 -> 0..1, slow at both ends."""
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)


def curve(keys, f):
    """Eased value at frame f through [(frame, value), ...], held at the ends."""
    if f <= keys[0][0]:
        return keys[0][1]
    for (f0, v0), (f1, v1) in zip(keys, keys[1:]):
        if f <= f1:
            return v0 + (v1 - v0) * ease((f - f0) / (f1 - f0))
    return keys[-1][1]


class Rig:
    def __init__(self, mesh, armature, base_action, base_frame=1):
        self.obj = bpy.data.objects[mesh]
        self.arm = bpy.data.objects[armature]
        self.pb = self.arm.pose.bones
        self.sc = bpy.context.scene
        if self.arm.animation_data is None:
            self.arm.animation_data_create()
        for t in self.arm.animation_data.nla_tracks:
            t.mute = True
        self.use(bpy.data.actions[base_action])
        self.sc.frame_set(base_frame)
        self._update()
        self.W = self.arm.matrix_world.copy()
        self.Wi = self.W.inverted()
        self.base = {b.name: b.matrix_basis.copy() for b in self.pb}
        self.base_world = {b.name: self.W @ b.matrix for b in self.pb}

    def _update(self):
        bpy.context.view_layer.update()

    def use(self, action):
        ad = self.arm.animation_data
        ad.action = action
        if len(action.slots):
            ad.action_slot = action.slots[0]

    def new_action(self, name):
        """Start clip `name`. Replaces an earlier take of the SAME name only."""
        old = bpy.data.actions.get(name)
        if old:
            bpy.data.actions.remove(old)
        act = bpy.data.actions.new(name)
        act.use_fake_user = True          # or Blender drops it on save
        self.arm.animation_data.action = act
        self.action = act
        return act

    # ---- reading -----------------------------------------------------------
    def head(self, bone):
        """World position of the bone's joint, as posed now."""
        return self.W @ self.pb[bone].head

    def base_head(self, bone):
        return self.base_world[bone].translation.copy()

    # ---- posing ------------------------------------------------------------
    def reset(self):
        """Every bone back to the base pose. Call at the start of each frame."""
        for b in self.pb:
            b.matrix_basis = self.base[b.name]
        self._update()

    def _set_world(self, bone, m):
        self.pb[bone].matrix = self.Wi @ m
        self._update()

    def turn(self, bone, axis, deg):
        """Rotate a bone, and all below it, about a WORLD axis at its joint."""
        m = self.W @ self.pb[bone].matrix
        p = m.translation.copy()
        self._set_world(bone, Matrix.Translation(p)
                        @ Matrix.Rotation(math.radians(deg), 4, axis)
                        @ Matrix.Translation(-p) @ m)

    def pitch(self, bone, deg):
        """+ raises whatever is in FRONT (-Y) of the joint."""
        self.turn(bone, X, -deg)

    def yaw(self, bone, deg):
        self.turn(bone, Z, deg)

    def roll(self, bone, deg):
        self.turn(bone, Y, deg)

    def move(self, bone, delta):
        m = self.W @ self.pb[bone].matrix
        self._set_world(bone, Matrix.Translation(Vector(delta)) @ m)

    def face_as_base(self, bone, pitch=0.0, yaw=0.0):
        """Give a bone its base-pose WORLD orientation (plus an offset) wherever
        its parents have carried it: a head that stays level, a flat paw."""
        m = self.base_world[bone].to_3x3()
        r = (Matrix.Rotation(math.radians(yaw), 3, Z)
             @ Matrix.Rotation(math.radians(-pitch), 3, X) @ m).to_4x4()
        self._set_world(bone, Matrix.Translation(self.head(bone)) @ r)

    def _aim(self, bone, child, direction):
        m = self.W @ self.pb[bone].matrix
        p = m.translation.copy()
        q = (self.head(child) - p).rotation_difference(direction)
        self._set_world(bone, Matrix.Translation(p) @ q.to_matrix().to_4x4()
                        @ Matrix.Translation(-p) @ m)

    def plant(self, upper, lower, end, target, pole, end_pitch=0.0):
        """Two-bone IK: put `end`'s joint at `target`, the middle joint bending
        toward the world direction `pole`, then restore the end's orientation.
        Returns how far short it fell (0 = reached). Leaves plain FK keys, so
        no constraint reaches the exporter."""
        a, b, c = self.head(upper), self.head(lower), self.head(end)
        l1, l2 = (b - a).length, (c - b).length
        d = Vector(target) - a
        dist = max(abs(l1 - l2) + 1e-4, min(d.length, (l1 + l2) * 0.999))
        short = max(0.0, d.length - dist)
        n = d.normalized()
        side = Vector(pole) - n * Vector(pole).dot(n)
        side.normalize()
        ca = (l1 * l1 + dist * dist - l2 * l2) / (2 * l1 * dist)
        ca = max(-1.0, min(1.0, ca))
        self._aim(upper, lower, n * ca + side * math.sqrt(1 - ca * ca))
        self._aim(lower, end, (a + n * dist) - self.head(lower))
        self.face_as_base(end, pitch=end_pitch)
        return short

    def key(self, frame):
        for b in self.pb:
            prev = getattr(self, "_prevq", {}).get(b.name)
            if b.rotation_mode == 'QUATERNION':
                if prev is not None and prev.dot(b.rotation_quaternion) < 0:
                    b.rotation_quaternion.negate()   # no long-way-round spins
                self.__dict__.setdefault("_prevq", {})[b.name] = \
                    b.rotation_quaternion.copy()
                b.keyframe_insert("rotation_quaternion", frame=frame)
            else:
                b.keyframe_insert("rotation_euler", frame=frame)
            b.keyframe_insert("location", frame=frame)
            b.keyframe_insert("scale", frame=frame)

    # ---- checking ----------------------------------------------------------
    def verts(self, frame):
        self.sc.frame_set(frame)
        e = self.obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        me = e.to_mesh()
        out = [self.obj.matrix_world @ v.co for v in me.vertices]
        e.to_mesh_clear()
        return out

    def check(self, start, end, step, scale, floor, planted=(), loop=None):
        """Numbers a still frame hides. `planted`: [(bone, from, to)] joints that
        must not slide. `loop`: (first, last) frames that must be identical."""
        lo = min(((min(v.z for v in self.verts(f)), f)
                  for f in range(start, end + 1)))
        under = (floor - lo[0]) * scale
        print("@@ lowest vertex: %.1f PS1 units %s the floor (frame %d)"
              % (abs(under), "BELOW" if under > 0 else "above", lo[1]))
        for bone, f0, f1 in planted:
            ps = []
            for f in range(f0, f1 + 1):
                self.sc.frame_set(f)
                ps.append(self.W @ self.pb[bone].head)
            print("@@ %-18s slides %.1f units over %d..%d"
                  % (bone, max((p - ps[0]).length for p in ps) * scale, f0, f1))
        if loop:
            a, b = self.verts(loop[0]), self.verts(loop[1])
            print("@@ loop %d -> %d: worst vertex gap %.2f units"
                  % (loop[0], loop[1],
                     max((p - q).length for p, q in zip(a, b)) * scale))
            end = loop[1] - step          # the duplicate end frame never ships
        n = len(range(start, end + 1, step))
        size = 12 + n * len(self.obj.data.vertices) * 6
        print("@@ ships %d frames (%d..%d step %d) = %d bytes (%.1f KB, PVA2)"
              % (n, start, end, step, size, size / 1024.0))

    # ---- preview -----------------------------------------------------------
    def render(self, out_dir, name, start, end, stills, zoom=1.12, size=400):
        """<name>_sheet.png (side view over three-quarter, one column per still)
        and <name>.mp4 (every frame, three-quarter). Needs ffmpeg on PATH."""
        os.makedirs(out_dir, exist_ok=True)
        ff = shutil.which("ffmpeg")
        sc = self.sc
        cam = bpy.data.objects.new("kit_cam", bpy.data.cameras.new("kit_cam"))
        sc.collection.objects.link(cam)
        keep = (sc.camera, sc.render.engine, sc.render.resolution_x,
                sc.render.resolution_y, sc.render.filepath)
        sc.camera, sc.render.engine = cam, 'BLENDER_WORKBENCH'
        sc.display.shading.light = 'FLAT'
        sc.display.shading.color_type = 'TEXTURE'
        sc.render.resolution_x = sc.render.resolution_y = size
        vs = [v for f in stills for v in self.verts(f)]
        mid = Vector([(min(v[i] for v in vs) + max(v[i] for v in vs)) / 2
                      for i in range(3)])
        cam.data.type = 'ORTHO'
        cam.data.ortho_scale = zoom * max(
            max(v[i] for v in vs) - min(v[i] for v in vs) for i in range(3))
        made = []

        def shot(view, d, f):
            cam.location = mid + Vector(d).normalized() * 50 * cam.data.ortho_scale
            cam.data.clip_end = 1000 * cam.data.ortho_scale
            cam.rotation_euler = (mid - cam.location).to_track_quat('-Z', 'Y').to_euler()
            sc.frame_set(f)
            p = os.path.join(out_dir, "_%s_%s_%03d.png" % (name, view, f))
            sc.render.filepath = p
            bpy.ops.render.render(write_still=True)
            made.append(p)
            return p

        rows = [[shot(v, d, f) for f in stills] for v, d in
                (("side", (1, 0, .08)), ("quarter", (1, -1.3, .4)))]
        for f in range(start, end + 1):
            shot("vid", (1, -.7, .25), f)
        if ff:
            n = len(stills)
            args = [ff, "-v", "error", "-y"]
            for p in rows[0] + rows[1]:
                args += ["-i", p]
            fc = ("".join("[%d]" % i for i in range(n)) + "hstack=inputs=%d[a];" % n
                  + "".join("[%d]" % (i + n) for i in range(n))
                  + "hstack=inputs=%d[b];[a][b]vstack" % n)
            subprocess.run(args + ["-filter_complex", fc,
                           os.path.join(out_dir, name + "_sheet.png")], check=True)
            subprocess.run([ff, "-v", "error", "-y", "-framerate",
                            str(sc.render.fps), "-start_number", str(start), "-i",
                            os.path.join(out_dir, "_%s_vid_%%03d.png" % name),
                            "-pix_fmt", "yuv420p",
                            os.path.join(out_dir, name + ".mp4")], check=True)
            for p in set(made):
                os.remove(p)
        else:
            print("@@ no ffmpeg on PATH: loose frames left in", out_dir)
        (sc.camera, sc.render.engine, sc.render.resolution_x,
         sc.render.resolution_y, sc.render.filepath) = keep
        data = cam.data
        bpy.data.objects.remove(cam)
        bpy.data.cameras.remove(data)

    def save(self, start, end, apply=False):
        """Preview copy beside the original, or with apply=True the original.
        Run on a preview blend, it adds the clip to that same preview."""
        self.use(self.action)
        self.sc.frame_start, self.sc.frame_end = start, end
        self.sc.frame_set(start)
        src = bpy.data.filepath
        if apply:
            bpy.ops.wm.save_mainfile()
            print("@@ SAVED INTO", src)
        else:
            stem = os.path.splitext(src)[0]
            out = (stem if stem.endswith(" - preview") else stem + " - preview") + ".blend"
            fp = bpy.context.preferences.filepaths
            keep, fp.save_version = fp.save_version, 0     # no .blend1 litter
            bpy.ops.wm.save_as_mainfile(filepath=out, copy=True)
            fp.save_version = keep
            print("@@ PREVIEW", out)


def options():
    """(--render DIR or None, --apply) from after the `--`."""
    a = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    return (a[a.index("--render") + 1] if "--render" in a else None,
            "--apply" in a)

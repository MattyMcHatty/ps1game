"""Anzu Enraged: `fly_idle`, `dive` and `outstretched`.

    blender -b "blender models/Underworld/Anzu Enraged.blend" ^
        --python-exit-code 1 -P tools/anim_anzu_enraged.py -- --render <dir>

All three are made in ONE run on the ORIGINAL blend and land in one preview
blend, so the later clips cannot drop the earlier ones. --apply (instead) writes
them into the real blend, once the user has approved them.

The dive and the outstretched pose start on frame 1 of fly_idle (wings at the
top of the beat), so both cut from the idle. Played backwards, the lead-in is
the way back to it.

    fly_idle      1..29  one full wingbeat and one bob, a seamless loop
    dive          1..23  wings up behind the back, straightened out, body over
                  23..39 the glide, a seamless loop
    outstretched  1..15  draws in, then throws everything open
                  15..39 the hold, a seamless loop

HOW A POSE IS MADE: every number below is for an UPRIGHT body. `lean` tips the
finished figure over as one piece at the very end, about the chest, so the glide
needs no separate set of directions.
"""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from anim_kit import Rig, X, Y, Z, options
from mathutils import Matrix, Vector

SCALE = 400.0            # tools/export_anzu_enraged.py ENRAGED_SCALE
STEP = 2
TAU = 2 * math.pi
PIVOT = Vector((0, -0.18, 0.90))         # what stays put when the body leans
M = "mixamorig:"

# Left side; the right is its mirror. (inner, outer, upper tips, lower tips)
WING = {1: ("Bone_019", "Bone_018", ("Bone_060", "Bone_059"), ("Bone_062", "Bone_061")),
        -1: ("Bone_017", "Bone_016", ("Bone_056", "Bone_055"), ("Bone_058", "Bone_057"))}
SIDE = {1: "Left", -1: "Right"}
TAIL = ("Bone_015", "Bone_014", "Bone_013", "Bone_012", "Bone_011")

# up*   degrees the wing joint lifts      back*  degrees it sweeps behind
# hand / foot   where the wrist and ankle go (left side), upright
# tail  direction it streams in, tail_w how strongly (0 = as modelled)
IDLE = dict(up1=0, up2=0, up3=0, back1=0, back2=0, back3=0,
            z=0, lean=-8, spine=-4, chest=-3, neck=6, head=4,
            hx=.17, hy=-.50, hz=.86, hand_p=10, hand_y=0, shrug=0,
            fx=.15, fy=-.10, fz=.10, foot_p=-48, foot_y=0,
            tx=.25, ty=.45, tz=-.85, tail_w=.35)

# The wings gathered up behind the back.
BEHIND = dict(IDLE, up1=27, up2=8, up3=4, back1=50, back2=14, back3=4,
              z=.03, lean=6, spine=3, chest=4, neck=2, head=0,
              hx=.18, hy=-.42, hz=.80, fx=.14, fy=-.16, fz=.16, foot_p=-40)
# Straightened out to the sides, body starting to go over.
STRAIGHT = dict(BEHIND, up1=-14, up2=-8, up3=-4, back1=-2, back2=-4, back3=-2,
                z=.05, lean=-28, spine=0, chest=0, neck=14, head=12,
                hx=.24, hy=-.32, hz=.70, fx=.12, fy=-.14, fz=.09, foot_p=-65,
                tx=.08, ty=.35, tz=-1, tail_w=.7)
GLIDE = dict(STRAIGHT, up1=-34, up2=-8, up3=-3, back1=-14, back2=-6, back3=-3,
             z=0, lean=-80, spine=4, chest=5, neck=30, head=32,
             hx=.25, hy=-.24, hz=.64, hand_p=-50, fx=.10, fy=-.12, fz=.06,
             foot_p=-82, tx=.04, ty=.12, tz=-1, tail_w=.9)

# Everything drawn in, then everything thrown open.
TUCK = dict(IDLE, up1=14, up2=22, up3=14, back1=44, back2=6, back3=0,
            z=-.05, lean=-22, spine=-10, chest=-8, neck=-6, head=-8,
            hx=.08, hy=-.42, hz=.84, fx=.12, fy=-.28, fz=.30, foot_p=-30)
SPREAD = dict(IDLE, up1=-12, up2=-10, up3=2, back1=-4, back2=-6, back3=-4,
              z=.05, lean=8, spine=5, chest=8, neck=0, head=2,
              hx=.52, hy=-.32, hz=1.08, hand_p=65, hand_y=80, shrug=14,
              fx=.42, fy=-.20, fz=.16, foot_p=-30, foot_y=18,
              tx=.60, ty=.55, tz=-.60, tail_w=.35)


def track(keys, f):
    """Pose at frame f through [(frame, pose), ...]. Flows through the middle
    keys and stops only where a value turns round (monotone cubic)."""
    if f <= keys[0][0]:
        return dict(keys[0][1])
    if f >= keys[-1][0]:
        return dict(keys[-1][1])
    i = max(n for n, k in enumerate(keys) if k[0] <= f)
    out = {}
    for name in keys[0][1]:
        t = [k[0] for k in keys]
        v = [k[1][name] for k in keys]
        d = [(v[n + 1] - v[n]) / (t[n + 1] - t[n]) for n in range(len(v) - 1)]

        def slope(n):
            if n in (0, len(v) - 1) or d[n - 1] * d[n] <= 0:
                return 0.0
            return 2 * d[n - 1] * d[n] / (d[n - 1] + d[n])
        h = t[i + 1] - t[i]
        u = (f - t[i]) / h
        out[name] = ((2*u**3 - 3*u**2 + 1) * v[i] + (u**3 - 2*u**2 + u) * h * slope(i)
                     + (-2*u**3 + 3*u**2) * v[i + 1] + (u**3 - u**2) * h * slope(i + 1))
    return out


def idle(ph):
    """The idle at phase ph. 0 = wings at the top; the downstroke lifts it."""
    c = lambda lag: math.cos(ph - lag)
    p = dict(IDLE)
    p.update(up1=-18 + 44 * c(0), up2=-2 + 15 * c(.8), up3=-2 + 14 * c(1.3),
             back1=0 + 20 * c(-.3), back2=6 * c(.5), back3=5 * c(1.0))
    p["z"] = -.050 * c(.5)
    p["lean"] += 2.5 * c(.9)
    p["chest"] += 2.5 * c(.4)
    p["head"] -= 3.0 * c(.7)
    p["hz"] += .022 * c(1.2)                 # the limbs trail the bob
    p["hy"] += .012 * c(1.8)
    p["fz"] += .018 * c(1.3)
    p["fy"] += .035 * c(1.7)
    p["foot_p"] += 7 * c(2.1)
    return p


rig = None


def pose(p, wave=0.0, wave_amp=0.0, flutter=0.0):
    r = rig
    r.reset()
    r.pitch(M + "Spine", p["spine"])
    r.pitch(M + "Spine2", p["chest"])
    r.pitch(M + "Neck", p["neck"])
    r.pitch(M + "Head", p["head"])
    short = {}
    for s in (1, -1):
        inner, outer, high, low = WING[s]

        def lift(bone, up, back):
            r.roll(bone, -s * up)
            r.yaw(bone, s * back)
        lift(inner, p["up1"], p["back1"])
        lift(outer, p["up2"], p["back2"])
        for chain in (high, low):
            lift(chain[0], p["up3"] * .6, p["back3"] * .6 + flutter)
            lift(chain[1], p["up3"] * .4, p["back3"] * .4 + flutter)

        n = M + SIDE[s]
        r.roll(n + "Shoulder", -s * p["shrug"])
        short["arm"] = r.plant(n + "Arm", n + "ForeArm", n + "Hand",
                               (s * p["hx"], p["hy"], p["hz"]),
                               (s * .7, .4, -1), end_pitch=p["hand_p"])
        r.yaw(n + "Hand", s * p["hand_y"])
        short["leg"] = r.plant(n + "UpLeg", n + "Leg", n + "Foot",
                               (s * p["fx"], p["fy"], p["fz"]),
                               (s * .35, -1, .1), end_pitch=p["foot_p"])
        r.yaw(n + "Foot", s * p["foot_y"])

    # The tail: part way from as-modelled to `tail`, with a wave down it.
    want = Vector((p["tx"], p["ty"], p["tz"])).normalized()
    for i, b in enumerate(TAIL):
        now = (r.W.to_3x3() @ (r.pb[b].tail - r.pb[b].head)).normalized()
        q = now.rotation_difference(want)
        r.turn(b, q.axis, math.degrees(q.angle) * p["tail_w"])
        r.turn(b, Z, wave_amp * math.sin(wave - .8 * i))
        r.turn(b, X, .5 * wave_amp * math.cos(wave - .8 * i))

    hips = r.W @ r.pb[M + "Hips"].matrix
    r._set_world(M + "Hips", Matrix.Translation(PIVOT + Vector((0, 0, p["z"])))
                 @ Matrix.Rotation(math.radians(-p["lean"]), 4, X)
                 @ Matrix.Translation(-PIVOT) @ hips)
    return short


def clip(name, start, end, hold, poser, stills, out):
    act = rig.new_action(name)
    for f in range(start, end + 1, STEP):
        poser(f)
        rig.key(f)
    act.use_frame_range = True
    act.frame_start, act.frame_end = start, end
    print("@@ ----", name)
    rig.check(start, end, STEP, SCALE, 0, loop=(hold, end))
    ext = [v for f in range(start, end + 1, STEP) for v in rig.verts(f)]
    print("@@ extents, PS1 units:", [(round(min(v[i] for v in ext) * SCALE),
                                      round(max(v[i] for v in ext) * SCALE))
                                     for i in range(3)])
    if out:
        rig.render(out, name, start, end, stills, size=300)


mesh = bpy.data.objects["geometry_0"]
bpy.context.view_layer.objects.active = mesh
if mesh.mode != 'OBJECT':                # the blend is saved in edit mode
    bpy.ops.object.mode_set(mode='OBJECT')
rig = Rig("geometry_0", "SmartRigArmature", "rest", 1)
out, apply = options()
others = [o for o in bpy.context.scene.objects
          if o.type == 'MESH' and o != mesh and not o.hide_render]
for o in others:
    o.hide_render = True                 # a stray Icosphere at the origin

def phase(f, hold, end):
    """The hold's phase: 0 at `hold`, once round by `end`. The lead-in is one turn
    too, so frame 1 is at the idle's phase and the tail joins exactly."""
    return TAU * (f - hold) / ((end - hold) if f >= hold else (hold - 1))


# ---- dive ------------------------------------------------------------------
D_HOLD, D_END = 23, 39
DIVE = [(1, idle(0)), (9, BEHIND), (15, STRAIGHT), (D_HOLD, GLIDE)]


def dive(f):
    p = track(DIVE, f)
    w = max(0.0, min(1.0, (f - 13) / (D_HOLD - 13)))
    ph = phase(f, D_HOLD, D_END)
    p["up1"] += w * 1.5 * math.sin(ph)
    p["z"] += w * .008 * math.sin(ph + .6)
    p["fy"] += w * .008 * math.sin(ph + 1)
    pose(p, ph, 3 + 5 * w, w * 2.0 * math.sin(ph - 1))


clip("dive", 1, D_END, D_HOLD, dive, [1, 5, 9, 13, 15, 17, 19, 23, 31], out)

# ---- outstretched ----------------------------------------------------------
O_HOLD, O_END = 15, 39
OVER = {k: SPREAD[k] + .10 * (SPREAD[k] - TUCK[k]) for k in SPREAD}
OPEN = [(1, idle(0)), (6, TUCK), (11, OVER), (O_HOLD, SPREAD)]


def outstretched(f):
    p = track(OPEN, f)
    w = max(0.0, min(1.0, (f - 9) / (O_HOLD - 9)))
    ph = phase(f, O_HOLD, O_END)
    s = w * math.sin(ph)
    p["z"] += .015 * s
    p["chest"] += 2.0 * s
    p["up1"] += 2.5 * w * math.sin(ph - .5)
    p["head"] += 2.0 * w * math.sin(ph - .9)
    p["hz"] += .012 * w * math.sin(ph - .7)
    pose(p, ph, 3 + 4 * w, w * 1.5 * math.sin(2 * ph))


clip("outstretched", 1, O_END, O_HOLD, outstretched,
     [1, 3, 5, 7, 9, 11, 15, 21, 33], out)

# ---- idle, last so the preview opens on it ---------------------------------
I_END = 29
clip("fly_idle", 1, I_END, 1,
     lambda f: pose(idle(TAU * (f - 1) / (I_END - 1)), TAU * (f - 1) / (I_END - 1), 3),
     [1, 5, 9, 13, 15, 19, 23, 27, 29], out)

for o in others:
    o.hide_render = False
bpy.ops.object.select_all(action='DESELECT')
rig.arm.select_set(True)                 # so the Action Editor shows the clips
bpy.context.view_layer.objects.active = rig.arm
rig.save(1, I_END, apply)

"""Anzu Enlightened: rebuilds the rig, then makes `float`, `raise` and `glide`.

    blender -b "blender models/Underworld/Anzu Enlightened.blend" ^
        --python-exit-code 1 -P tools/anim_anzu_enlightened.py -- --render <dir>

Writes a preview blend beside the original; --apply (instead) saves into the
original, once approved. The blend holds texture mapping fixed by hand (back of
the neck). The script leaves that alone, so never start again from an older copy.

    float   1..41  hovering, wings and arms spread, the tail flapping from the
                   knee down. A seamless loop.
    raise   1..15  the staff goes straight up, the other arm down, tail straight
            15..55 the hold, a seamless loop
    glide   1..15  tips over: left arm ahead, staff back along the body
            15..55 the hold, a seamless loop

ONE CLOCK: he never stops flying, so the wing beat, the bob and the tail run off
the frame number alone, BEAT frames to a cycle, the same in every clip. Frame 1 of
raise and glide IS frame 1 of float, so both cut from the start of its loop. The
way back is the lead-in played backwards, from the hold's first frame. A new clip
must keep to this: a hold is exactly BEAT frames.

HOW A POSE IS MADE: every number is for an UPRIGHT body. `lean` tips the finished
figure over in one piece at the very end, so the glide needs no other directions.
"""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
from anim_kit import Rig, X, Z, curve, options
from mathutils import Matrix, Vector
import rig_anzu_enlightened as skel

SCALE = 400.0                             # as the Enraged; only for the checks
STEP, BEAT = 2, 40
HOLD, LONG = 15, 15 + BEAT
M = "mixamorig:"
TAU = 2 * math.pi
PIVOT = Vector((.04, -.05, 1.15))         # what stays put when the body leans

HEAD_TURN = -50                           # modelled looking to its left: face front
TAIL_LAG = .75                            # each bone trails the one above
BOB = .030

# wing      degrees. The first tips the wing's peak outward (minus: in, toward the
#           neck); the rest swing the inner, middle and outer feathers up and out
#           about the peak, each from the folded pose. The wing is modelled FOLDED:
#           the further these go, and the further apart they are, the more it
#           stretches. 32, 40, 60, 78 was a full spread and deformed too much.
# sweep     how far the wings are carried behind the back
# beat      the wingbeat: (within the wing's own plane, fore and aft). Upright,
#           the first is up and down. Lying flat, the second is.
# l1 l2     where the left upper arm and forearm point; r1 r2 the right
# shl shr   degrees each shoulder lifts
# tail      flap per tail bone, hips to fluke
# straight  0 the tail as modelled, 1 its bones in a line. The flesh lags the bones,
#           so it takes a little over 1 to look straight
# grip      0 the hand turns with the forearm, 1 it stays as modelled round the
#           staff. The two share vertices, so a turned hand bends the staff
FLOAT = dict(wing=(-6, 14, 20, 26), sweep=(8,), beat=(1, 5),
             l1=(1, -.12, -.22), l2=(1, -.40, .22), shl=(6,),
             r1=(-1, -.10, -.22), r2=(-1, -.45, .10), shr=(6,),
             spine=(2, 3), neck=(0, -3), lean=(0,),
             tail=(1, 2, 5, 10, 17, 20), straight=(0,), grip=(0,))
RAISE = dict(FLOAT,
             r1=(-.90, -.30, .60), r2=(-.02, -.15, 1), shr=(14,),
             l1=(.38, -.05, -1), l2=(.25, -.35, -1), shl=(-4,),
             spine=(4, 6), neck=(3, 5),
             tail=(1, 2, 3, 5, 8, 10), straight=(1.35,), grip=(.8,))
GLIDE = dict(FLOAT, wing=(0, 24, 31, 38), sweep=(2,), beat=(.45, 10),
             l1=(.30, -.10, 1), l2=(.02, -.12, 1), shl=(35,),
             r1=(-.55, .05, -1), r2=(-.25, -.30, -1), shr=(-4,),
             spine=(3, 4), neck=(26, 30), lean=(-76,),
             tail=(1, 2, 3, 6, 10, 13), straight=(1.35,), grip=(.8,))


def mix(a, b, t):
    return {k: tuple(x + (y - x) * t for x, y in zip(a[k], b[k])) for k in a}


out, apply = options()
mesh, arm = skel.build()
rest = bpy.data.actions.new("bind")
if arm.animation_data is None:
    arm.animation_data_create()
arm.animation_data.action = rest
for b in arm.pose.bones:
    b.keyframe_insert("rotation_quaternion", frame=1)
r = Rig(skel.MESH, skel.ARM, "bind", 1)


def aim(bone, child, want, via):
    """Point a bone. By way of its float direction, because straight from hanging
    down to straight up has no one way round and the arm would flip."""
    r._aim(bone, child, Vector(via).normalized())
    r._aim(bone, child, Vector(want).normalized())


def pose(f, p):
    ph = TAU * (f - 1) / BEAT
    c = lambda lag=0.0: math.cos(ph - lag)
    r.reset()
    r.move(M + "Hips", (0, 0, -BOB * c(.6)))
    r.pitch(M + "Spine", p["spine"][0] + 1.0 * c(.5))
    r.pitch(M + "Spine2", p["spine"][1] + 1.5 * c(.8))
    r.yaw(M + "Neck", HEAD_TURN * .3)
    r.pitch(M + "Neck", p["neck"][0])
    r.yaw(M + "Head", HEAD_TURN * .7)
    r.pitch(M + "Head", p["neck"][1] - 2.0 * c(1.2))
    r.face_as_base("Halo", pitch=5 + sum(p["neck"]))

    w_arm, inner, mid, outer = p["wing"]
    flat, aft = p["beat"]
    for s, n in ((1, "Wing_L_"), (-1, "Wing_R_")):
        r.yaw(n + "Arm", s * (p["sweep"][0] + aft * c(-.4)))
        r.roll(n + "Arm", s * (w_arm - 3.5 * flat * c()))
        for fan, up, k, lag in (("Inner", inner, .6, .3), ("Mid", mid, .75, .4),
                                ("Outer", outer, .9, .5)):
            # The arm carried them down by w_arm: undo that, then open.
            r.roll(n + fan, -s * (w_arm + up + 7 * flat * k * c(lag)))
            if fan != "Inner":
                r.roll(n + fan + "Tip", -s * (2 + 3 * flat * c(lag + .8)))

    # The arms rise and fall a little behind the body.
    up = .05 * c(1.1)
    for s, side, a, b in ((1, "Left", "l1", "l2"), (-1, "Right", "r1", "r2")):
        n = M + side
        r.roll(n + "Shoulder", -s * p["shl" if s > 0 else "shr"][0])
        lift = Vector((0, 0, up))
        aim(n + "Arm", n + "ForeArm", Vector(p[a]) + lift, Vector(FLOAT[a]) + lift)
        aim(n + "ForeArm", n + "Hand", Vector(p[b]) + 1.5 * lift,
            Vector(FLOAT[b]) + 1.5 * lift)
    hand = r.W @ r.pb[M + "RightHand"].matrix
    q = hand.to_quaternion().slerp(r.base_world[M + "RightHand"].to_quaternion(),
                                   p["grip"][0])
    r._set_world(M + "RightHand",
                 Matrix.Translation(hand.translation) @ q.to_matrix().to_4x4())
    r.face_as_base("Staff")               # along the body, its flat head to the front

    for i, a in enumerate(p["tail"]):
        b = "Tail_%d" % (i + 1)
        if p["straight"][0]:
            now = (r.W.to_3x3() @ (r.pb[b].tail - r.pb[b].head)).normalized()
            q = now.rotation_difference(Vector((0, .04, -1)).normalized())
            r.turn(b, q.axis, math.degrees(q.angle) * p["straight"][0])
        # Undone by the next bone's straightening, so add up what is above it.
        above = min(1, p["straight"][0]) * sum(p["tail"][j] * math.sin(ph - TAIL_LAG * j)
                                       for j in range(i))
        r.pitch(b, above + a * math.sin(ph - TAIL_LAG * i))

    if p["lean"][0]:
        hips = r.W @ r.pb[M + "Hips"].matrix
        r._set_world(M + "Hips", Matrix.Translation(PIVOT)
                     @ Matrix.Rotation(math.radians(-p["lean"][0]), 4, X)
                     @ Matrix.Translation(-PIVOT) @ hips)


base = [mesh.matrix_world @ v.co for v in mesh.data.vertices]


def clip(name, target, keys, hold, end, stills):
    """keys: [(frame, how far from FLOAT to target)...]"""
    act = r.new_action(name)
    for f in range(1, end + 1, STEP):
        pose(f, mix(FLOAT, target, curve(keys, f)))
        r.key(f)
    act.use_frame_range = True
    act.frame_start, act.frame_end = 1, end
    print("@@ ----", name)
    r.check(1, end, STEP, SCALE, 0, loop=(hold, end))
    ext = [v for f in range(1, end + 1, STEP) for v in r.verts(f)]
    print("@@ extents, PS1 units:", [(round(min(v[i] for v in ext) * SCALE),
                                      round(max(v[i] for v in ext) * SCALE))
                                     for i in range(3)])
    # Edges pulled long: a wrongly weighted vertex, or a pose too far, shows here.
    now = r.verts(hold)
    bad = sorted({(round((now[a] - now[b]).length
                         / max(.02, (base[a] - base[b]).length), 1),
                   tuple(round(x, 2) for x in base[a]),
                   tuple(round(x, 2) for x in base[b]))
                  for a, b in (e.vertices for e in mesh.data.edges)}, reverse=True)
    print("@@ most stretched edges:", *bad[:6], sep="\n@@    ")
    if out:
        r.render(out, name, 1, end, stills, size=420)


strays = [o for o in bpy.context.scene.objects
          if o.type == 'MESH' and o != mesh and not o.hide_render]
for o in strays:
    o.hide_render = True                  # the auto-rigger's Icosphere
LEAD = [(1, 0), (11, 1.05), (HOLD, 1)]    # a little past, then settle
SHOW = [1, 5, 9, 15, 25, 35, 45]
clip("raise", RAISE, LEAD, HOLD, LONG, SHOW)
clip("glide", GLIDE, LEAD, HOLD, LONG, SHOW)
# float last, so the preview opens on it
clip("float", FLOAT, [(1, 0)], 1, 1 + BEAT, [1, 9, 17, 25, 33, 41])
for o in strays:
    o.hide_render = False
bpy.data.actions.remove(rest)
bpy.ops.object.select_all(action='DESELECT')
arm.select_set(True)                      # so the Action Editor shows the clips
bpy.context.view_layer.objects.active = arm
r.save(1, 1 + BEAT, apply)

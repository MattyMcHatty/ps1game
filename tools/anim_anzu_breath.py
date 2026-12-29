"""Anzu Emergent: `breath_poise`, the wind-up for its breath attack.

    blender -b "blender models/Underworld/Anzu Emergent.blend" ^
        --python-exit-code 1 -P tools/anim_anzu_breath.py -- --render <dir>

Writes "Anzu Emergent - preview.blend" beside the original. Add --apply (instead)
to write the action into the real blend, once the user has approved it.

A cat about to pounce: front paws reach out low, chest near the floor, rump and
tail up, head level and pointed forward. Starts from frame 1 of dog_idle.
    1..17   drop into the crouch (a small rise first, then a slight overshoot)
    17..47  the hold, a seamless loop: rump wiggle, tail swish, breathing
"""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from anim_kit import Rig, curve, ease, options
from mathutils import Vector

START, HOLD, END, STEP = 1, 17, 47, 2
SCALE = 700.0            # tools/export_anzu.py ANZU_SCALE
FLOOR = -205 / SCALE     # -ANZ_FOOT_OFF: where src/anzu.h puts the paws

HIP_UP = 0.048           # blend units; 0.01 is 7 PS1 units
BODY = -23               # nose-down degrees, spread along the spine
SPINE = -6
CHEST = -2
SHOULDER = 24            # shoulders swing forward so the paws can reach
TAIL = [(-38, "tail_01"), (-14, "tail1"), (-6, "tail2"), (10, "tail3"), (24, "tail4")]
PAW_REACH = {"R": 0.070, "L": 0.030}   # step out; the left starts further on

rig = Rig("geometry_0", "purebind_armature", "dog_idle", 1)
rig.new_action("breath_poise")

worst = {}


def note(leg, short):
    worst[leg] = max(worst.get(leg, 0.0), short)


for f in list(range(START, END, STEP)) + [END]:
    p = curve([(1, 0), (5, -.13), (13, 1.07), (17, 1)], f)
    w = ease((f - 5) / 12)                       # how much of the hold's motion
    ph = 2 * math.pi * (f - HOLD) / (END - HOLD)
    wig = w * math.sin(2 * ph)                   # rump: two wiggles a loop
    breath = w * math.sin(ph)

    rig.reset()
    rig.move("root", (0.012 * wig, 0.012 * p, HIP_UP * p))
    rig.pitch("root", BODY * p)
    rig.yaw("root", 2.0 * wig)
    rig.pitch("spine2", SPINE * p)
    rig.yaw("spine2", -1.5 * wig)
    rig.pitch("chest", CHEST * p + 1.2 * breath)
    # Head: low, level, thrust forward, and still while the rump moves.
    rig.pitch("neck1", 6 * p)
    rig.face_as_base("head", pitch=2 * p + 1.0 * breath)
    rig.pitch("jaw_01", -5 * w - 3 * breath)

    for i, (deg, bone) in enumerate(TAIL):
        rig.pitch(bone, deg * p)
        rig.yaw(bone, 6 * w * math.sin(ph - 0.7 * i))

    # Front paws step out one after the other, then stay put.
    for s, t0 in (("R", 4), ("L", 7)):
        t = ease((f - t0) / 6)
        tgt = rig.base_head("frontHorselink." + s) + Vector(
            (0, -PAW_REACH[s] * t, 0.035 * math.sin(math.pi * t)))
        rig.pitch("clavicle." + s, SHOULDER * p)
        note("front " + s, rig.plant("frontUpr." + s, "frontLeg.%s_03" % s,
             "frontHorselink." + s, tgt, (0, 1, .5)))
    # Hind paws never leave the floor; the hock straightens as the rump lifts.
    for s in "RL":
        foot = rig.base_head("rearFoot." + s)
        shank = rig.base_head("rearHorselink." + s) - foot
        up = shank + Vector((0, -.060 * p, .008 * p))
        hock = foot + up.normalized() * shank.length     # same length: no slide
        note("rear " + s, rig.plant("rearUpr." + s, "rearLwr." + s,
             "rearHorselink." + s, hock, (0, -1, 0)))
        rig._aim("rearHorselink." + s, "rearFoot." + s,
                 foot - rig.head("rearHorselink." + s))
        rig.face_as_base("rearFoot." + s)
    rig.key(f)

print("@@ worst IK shortfall, PS1 units:",
      {k: round(v * SCALE, 1) for k, v in worst.items()})
rig.check(START, END, STEP, SCALE, FLOOR, loop=(HOLD, END), planted=[
    ("frontHorselink.R", HOLD, END), ("frontHorselink.L", HOLD, END),
    ("rearFoot.R", START, END), ("rearFoot.L", START, END)])
out, apply = options()
if out:
    rig.render(out, "breath_poise", START, END, [1, 5, 9, 13, 17, 32])
rig.save(START, END, apply)

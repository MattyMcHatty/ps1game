"""Anzu Emergent: `rear_slam`. It shoves itself up onto its hind legs, roars
with its head and forelegs flailing, and slams its front down.

    blender -b "blender models/Underworld/Anzu Emergent - preview.blend" ^
        --python-exit-code 1 -P tools/anim_anzu_slam.py -- --render <dir>

Run on the PREVIEW blend so it joins the clips already there. --apply (on the
real blend) only once the user has approved it.

Starts and ends on frame 1 of dog_idle, so it cuts to and from the idle.
    1..7    load: the front dips
    7..19   the front paws push off and the body rears up
    19..43  the roar: head thrown side to side, forelegs pawing
    43..47  a last stretch upward
    47..53  the slam. >>> FRAME 53 IS THE HIT. <<<
    53..67  absorb it, then settle back to the idle
"""
import math, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from anim_kit import Rig, curve, ease, options
from mathutils import Matrix, Vector

START, UP, ROAR_END, DROP, HIT, END, STEP = 1, 19, 43, 47, 53, 67, 2
SCALE = 700.0            # tools/export_anzu.py ANZU_SCALE
FLOOR = -205 / SCALE

ROOT_UP, SPINE_UP, CHEST_UP = 44, 10, 8      # degrees reared, along the spine
HIP_BACK, HIP_UP = 0.075, 0.030              # hips shift over the hind feet
HEAD_YAW, HEAD_ROLL = 24, 14                 # the head's thrash
PAW_SWING = 26                               # the forelegs' alternate pawing
THRASHES = 2                                 # whole shakes during the roar

rig = Rig("geometry_0", "purebind_armature", "dog_idle", 1)
rig.new_action("rear_slam")


def falling(keys, f):
    """curve(), but the slam accelerates into the hit instead of easing in."""
    if DROP < f <= HIT:
        a, b = curve(keys, DROP), curve(keys, HIT)
        return a + (b - a) * ((f - DROP) / (HIT - DROP)) ** 2
    return curve(keys, f)


worst = {}
for f in range(START, END + 1, STEP):
    p = falling([(1, 0), (7, -.20), (UP, 1.04), (23, 1), (ROAR_END, 1),
                 (DROP, 1.10), (HIT, -.24), (57, -.20), (END, 0)], f)
    up = max(0.0, p)
    air = falling([(9, 0), (17, 1), (DROP, 1), (HIT, 0)], f)   # paws off floor
    roar = curve([(13, 0), (UP + 2, 1), (ROAR_END, 1), (HIT, 0)], f)
    ph = 2 * math.pi * THRASHES * (f - UP) / (ROAR_END - UP)
    sway = roar * math.sin(ph)
    lag = roar * math.sin(ph - 0.9)
    squash = curve([(DROP + 2, 0), (HIT, 1), (57, .8), (END, 0)], f)

    rig.reset()
    rig.move("root", (0.010 * sway, HIP_BACK * up,
                      HIP_UP * up - .012 * max(0, -p) / .2))
    rig.pitch("root", ROOT_UP * p)
    rig.pitch("spine2", SPINE_UP * p)
    rig.yaw("spine2", 4 * sway)
    rig.pitch("chest", CHEST_UP * p)
    rig.roll("chest", 5 * lag)

    # The head stays roughly level over the reared body, tipped up to roar.
    rig.pitch("neck1", -24 * up)
    rig.yaw("neck1", 8 * sway)
    rig.face_as_base("head", pitch=16 * roar - 10 * squash + 5 * lag,
                     yaw=HEAD_YAW * sway)
    rig.roll("head", HEAD_ROLL * lag)
    rig.pitch("jaw_01", -30 * roar - 10 * squash)

    # Rearing swings the tail at the floor: undo that, and let it whip.
    rig.pitch("tail_01", -(ROOT_UP - 4) * p - 26 * squash)
    for i, b in enumerate(("tail_01", "tail1", "tail2", "tail3")):
        rig.yaw(b, 7 * roar * math.sin(ph - 0.8 * (i + 1)))

    body = (ROOT_UP + SPINE_UP + CHEST_UP) * p
    pole = Matrix.Rotation(math.radians(-body), 3, 'X') @ Vector((0, 1, .5))
    for s, sign in (("R", 1), ("L", -1)):
        upr, lwr, paw = "frontUpr." + s, "frontLeg.%s_03" % s, "frontHorselink." + s
        # This sign turns the head AWAY from the raised paw. Judge it from the
        # FRONT: in a three-quarter view the near paw covers the face either way.
        swing = sign * roar * math.sin(ph + 0.6)
        rig.pitch("clavicle." + s, (8 + 9 * swing) * air)
        # Where the leg would hang if it were free, then blend to the floor.
        rig.pitch(upr, (2 + PAW_SWING * swing) * air)
        rig.pitch(lwr, (-18 + 16 * swing) * air)
        rig.yaw(upr, -sign * 16 * air)                # arms spread, face clear
        tgt = rig.base_head(paw).lerp(rig.head(paw), air)
        short = rig.plant(upr, lwr, paw, tgt, pole,
                          end_pitch=(body * .55 - 14 + 22 * swing) * air)
        if air == 0:
            worst["front " + s] = max(worst.get("front " + s, 0), short)

    for s in "RL":
        foot = rig.base_head("rearFoot." + s)
        shank = rig.base_head("rearHorselink." + s) - foot
        aim = shank + Vector((0, -.020 * up, 0))
        hock = foot + aim.normalized() * shank.length
        short = rig.plant("rearUpr." + s, "rearLwr." + s, "rearHorselink." + s,
                          hock, (0, -1, 0))
        worst["rear " + s] = max(worst.get("rear " + s, 0), short)
        rig._aim("rearHorselink." + s, "rearFoot." + s,
                 foot - rig.head("rearHorselink." + s))
        rig.face_as_base("rearFoot." + s)
    rig.key(f)

print("@@ worst IK shortfall while planted, PS1 units:",
      {k: round(v * SCALE, 1) for k, v in worst.items()})
rig.check(START, END, STEP, SCALE, FLOOR, loop=(START, END), planted=[
    ("frontHorselink.R", START, 9), ("frontHorselink.L", START, 9),
    ("frontHorselink.R", HIT, END), ("frontHorselink.L", HIT, END),
    ("rearFoot.R", START, END), ("rearFoot.L", START, END)])
out, apply = options()
if out:
    rig.render(out, "rear_slam", START, END, [1, 7, 13, 19, 22, 28, 47, 51, 53, 59],
               size=300)
rig.save(START, END, apply)

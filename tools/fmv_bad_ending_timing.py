"""The bad ending FMV's one timeline, in seconds, and where everything is at each moment.
The Blender scene, the effects and the sound all read it, so they cannot drift apart."""
import math

FPS = 15
W, H = 320, 240
FOCAL = 440.0                       # pixels: a 40 degree lens, in both shots

# ---- The sky
WHITE = 3.6                         # white until about here
GLOW, GLOW_FULL = 5.0, 8.7          # he lights up
PUSH, CLOSE = 8.7, 24.8             # the camera goes in
CLOUDS, CLOUDS_FULL = 9.6, 16.5
LINES = ((10.4, "I AM ENLIGHTENED"), (14.5, "WITH THE TABLET OF DESTINIES IN MY HAND"),
         (18.6, "I SHALL REND THE EARTH ASUNDER!"))
LINES_GONE = 23.2
RAISE, RAISED = 24.6, 28.0          # the staff, slowly
SIDE = 25.6                         # cut to the side
IGNITE = 27.9                       # the staff catches
RISE = 29.9                         # he goes up
STRAIGHT = 31.1                     # cut back, and off the top of the screen
# ---- Space
SPACE = 34.4
EMERGE, MEET = 37.6, 44.6           # round the curve of the Earth, to the middle
SPIN, SETTLE = 44.6, 49.2           # up, three turns, and the staff raised
SPREAD, COVERED = 49.9, 54.6        # the fire, down the staff and over him
BEAM = 56.0                         # the light goes down
HIT = 58.0                          # ...and lands: THE MUSIC STARTS. It hits again at
                                    # 4.4 8.8 13.1 17.5 21.8 26.2 30.6 35.0 and 39.3
SWEPT = HIT + 8.5                   # all the Earth is burning
OUT, OUT_END = HIT + 8.8, HIT + 15.0    # the fire goes out, from him downwards
BACK, BACK_END = HIT + 2.0, HIT + 15.0  # the camera draws back, with him still in it
ALONE = HIT + 12.5                  # he has gone: the Earth drifts to the middle
CRACK, CRACKED = HIT + 21.8, HIT + 27.5
BLASTS = HIT + 26.2                 # the first small explosions
CORE = HIT + 30.6                   # the great one
WHITEOUT = HIT + 39.3               # the music's last hit
BLACK = HIT + 41.9
END = HIT + 46.4                    # the music has died away


def frame(t):
    return int(round(t * FPS)) + 1


def at(f):
    return (f - 1) / FPS


LAST = frame(END)


def ramp(t, a, b):
    """0 at a, 1 at b, easing both ends."""
    u = min(1.0, max(0.0, (t - a) / (b - a)))
    return u * u * (3 - 2 * u)


def pull(t):
    """The camera drawing back, 0..1: soon moving, then steady, then a long slowing down."""
    u = min(1.0, max(0.0, (t - BACK) / (BACK_END - BACK)))
    a, b = .10, .45                     # the parts spent starting and stopping
    top = 1 / (1 - (a + b) / 2)
    if u < a:
        return top * u * u / (2 * a)
    if u < 1 - b:
        return top * (u - a / 2)
    return 1 - top * (1 - u) ** 2 / (2 * b)


def mix(a, b, k):
    return a + (b - a) * k


def track(keys, t):
    """A smooth curve through (time, value) keys."""
    if t <= keys[0][0]:
        return keys[0][1]
    if t >= keys[-1][0]:
        return keys[-1][1]
    i = max(k for k in range(len(keys) - 1) if keys[k][0] <= t)

    def slope(j):
        if j == 0 or j == len(keys) - 1:
            return 0.0
        return (keys[j + 1][1] - keys[j - 1][1]) / (keys[j + 1][0] - keys[j - 1][0])
    (t0, v0), (t1, v1) = keys[i], keys[i + 1]
    h, u = t1 - t0, (t - t0) / (t1 - t0)
    return ((2 * u**3 - 3 * u**2 + 1) * v0 + (u**3 - 2 * u**2 + u) * h * slope(i)
            + (-2 * u**3 + 3 * u**2) * v1 + (u**3 - u**2) * h * slope(i + 1))


# ---- The sky's camera and the climb. He is 1.9 units tall, 2.25 with the staff up, at
# the origin, facing -Y.
def climb(t):
    return 0.0 if t < RISE else .34 * (t - RISE) ** 1.75


def sky_camera(t):
    """(position, what it looks at)"""
    if SIDE <= t < STRAIGHT:
        u = (t - SIDE) / (STRAIGHT - SIDE)
        a = math.radians(-46 - 7 * u)                       # his staff's side, from low down
        z = climb(t) * .62
        return ((3.9 * math.sin(a), -3.9 * math.cos(a), .75 + z), (-.1, 0, 1.45 + z))
    k = ramp(t, PUSH, CLOSE)
    d = math.exp(mix(math.log(12.5), math.log(4.1), k))
    z = mix(1.02, 1.22, k)
    return ((0, -d, z), (0, 0, z))


# ---- Space is laid out on the screen. The Earth is a disc; he is placed by where the
# middle of his body (1.1 up) is, and how many pixels a unit of him is.
LIMB, RADIUS = 142.0, 385.0         # the top of the Earth, and its size


def spread(t):
    """How far down him the fire has come: 0 the staff's tip, 2.7 all of him."""
    return 2.7 * min(1.0, max(0.0, (t - SPREAD) / (COVERED - SPREAD))) ** 1.1


def near(t):
    """1 while the camera is close on him, for the fire."""
    return ramp(t, SPIN + 2.6, SPREAD - .1) * (1 - ramp(t, COVERED - .7, BEAM + .1))


def earth(t):
    """(centre x, centre y, radius, latitude and longitude facing us)"""
    k = pull(t)
    r = math.exp(mix(math.log(RADIUS), math.log(97), k))
    c = near(t)
    limb = LIMB + c * (86 - 34 * min(1, spread(t) / 2.7))
    top = mix(limb, 42, k) - 19 * ramp(t, ALONE, ALONE + 7)     # room above it for him
    return W / 2, top + r, r, mix(-13, 24, ramp(t, BACK, HIT + 20)), 15 - .22 * (t - SPACE)


def anzu(t):
    """(x, y, pixels a unit, yaw, tilt on the screen, bank, nose down), angles in radians"""
    cx, cy, r, _, _ = earth(t)
    far = ramp(t, EMERGE, MEET)
    phi = math.radians(mix(-27, 0, (t - EMERGE) / (MEET - EMERGE) if t < MEET else 1))
    lift = track(((EMERGE, -30), (EMERGE + 2.2, 17), (MEET, 34)), t)
    size = mix(27, 42, far)
    x, y = cx + (r + lift) * math.sin(phi), cy - (r + lift) * math.cos(phi)
    yaw, tilt, bank = math.radians(58), phi, math.radians(-30)
    nose = math.radians(20)
    if t >= MEET:
        k = ramp(t, SPIN, SPIN + 3.4)
        x, y, size = W / 2, mix(y, 84, k), mix(size, 47, k)
        turn = (t - SPIN) / (SETTLE - SPIN)
        turn = min(1.0, max(0.0, turn))
        turn = 1 - (1 - turn) ** 1.9 if turn > 0 else 0
        yaw = math.radians(58 + (360 * 3 - 58) * turn)
        bank *= 1 - ramp(t, SPIN, SPIN + 1.6)
        nose *= 1 - ramp(t, SPIN, SPIN + 1.2)
        c = near(t)
        size = math.exp(mix(math.log(size), math.log(178), c))
        down = min(1.0, spread(t) / 2.7)
        focus = mix(2.05, .55, ramp(down, .05, .95))         # what is in the middle
        y = mix(y, 112 + (focus - 1.1) * size, c)
        x = mix(x, 160 + .18 * size * (1 - down), c)
        back = ramp(t, COVERED - .7, BEAM + .1)
        y = mix(y, 78, back * (1 - c))
        if t > BACK:                    # he and the Earth shrink together
            s = r / RADIUS
            y, size = cy - r - (LIMB - 78) * s, size * s
    return x, y, size, yaw, tilt, bank, nose


def clips(t):
    """[(clip, its frame, weight)]. Each starts on float's first frame; 13 frames in, and
    a loop from 15 to 55. They were made at 30 a second."""
    def hold(since, rate):
        return 15 + ((t - since) * 30 * rate) % 40
    idle = 1 + (t * 30 * .6) % 40
    if t < SPACE:
        if t < RAISE:
            return [("float", idle, 1)]
        k = ramp(t, RAISE, RAISED)
        if t < RAISED:
            return [("float", idle, 1 - k), ("raise", 1 + 14 * k, k)]
        return [("raise", hold(RAISED, .5), 1)]
    k = ramp(t, SPIN + .2, SPIN + 2.6)
    return [("glide", hold(EMERGE, .6), 1 - k), ("raise", hold(SPIN, .5), k)]

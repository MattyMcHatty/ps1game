"""The good ending FMV's one timeline, in seconds, and where everything is at each moment.
The Blender scenes, the effects and the sound all read it, so they cannot drift apart."""
import math, random

FPS = 15
W, H = 320, 240
FOCAL = 400.0                       # pixels, for the sky and the stars

# ---- Anzu undone
FADE_IN = 1.8                       # out of the black
ENTER, CIRCLING = 3.2, 5.6          # the Tablet flies in, and is on its circle
WRITHE = 7.5
GLOW, WHITE = 9.5, 13.2             # he lights up, and then is nothing but white
WHITE_FULL = 15.0
SWAP, SWAPPED = 15.4, 18.6          # Enlightened and the sky out, Enraged in
GLOW2, WHITE2, WHITE2_FULL = 21.6, 23.6, 25.2
SWAP2, SWAPPED2 = 25.4, 28.2        # Enraged out (the roar), Emergent in
CATCH = 31.6                        # it catches fire, and the Tablet spins away
TABLET_GONE = CATCH + 1.0
SHAFTS = 34.4                       # light breaks out of it: THE SCREAM starts
EXPLODE = SHAFTS + 5.8              # as the scream's last shout ends
CLEAR, CLEARED = EXPLODE + 1.1, EXPLODE + 3.6   # out of the white: a few particles
FADE, FADED = SHAFTS + 13.1, SHAFTS + 15.3      # the scream has died away
# ---- The mansion
MANSION = FADED + .5                # THE MUSIC starts
SHOWN = MANSION + 3.2
BACK = MANSION + 17.0               # all of it in the picture; now in, and up
PERCH = MANSION + 27.0              # behind the eagle
FLAP = MANSION + 28.6               # two beats where it stands
LEAP = MANSION + 31.2               # and it is off
CRY = MANSION + 35.5                # from a long way away
FADE2, FADED2 = MANSION + 40.0, MANSION + 45.2
WHISPER = FADED2 + 3.0              # his voice, far off, in the black
END = WHISPER + 4.4


def frame(t):
    return int(round(t * FPS)) + 1


def at(f):
    return (f - 1) / FPS


LAST = frame(END)


def ramp(t, a, b):
    """0 at a, 1 at b, easing both ends."""
    u = min(1.0, max(0.0, (t - a) / (b - a)))
    return u * u * (3 - 2 * u)


def mix(a, b, k):
    return a + (b - a) * k


def _turned(speed):
    """A turning speed (turns a second) added up: the angle at any time, in radians."""
    step, n = 1 / 60, int(MANSION * 60) + 120
    out, a = [0.0], 0.0
    for i in range(n):
        a += speed(i * step) * step * 2 * math.pi
        out.append(a)

    def read(t):
        x = min(n - 1, max(0.0, t * 60))
        i = int(x)
        return mix(out[i], out[i + 1], x - i)
    return read


_cam = _turned(lambda t: .012 + .085 * ramp(t, CIRCLING - 2, WRITHE + 2) * (1 - .72 * ramp(t, SWAP2, CATCH)) * (1 - .8 * ramp(t, EXPLODE - 1, CLEARED)))
_tab = _turned(lambda t: .26 + .42 * ramp(t, WRITHE, WHITE_FULL))

MIDDLE = 1.1                        # the middle of whatever he is, above the ground


def camera(t):
    """(position, what it looks at, its angle round him). Angle 0 is in front, at -Y."""
    a = _cam(t)
    d = mix(7.2, 5.5, ramp(t, 0, WRITHE)) + .5 * ramp(t, EXPLODE, FADE)
    p = math.radians(mix(19, 9, ramp(t, 1, GLOW)) - 5 * ramp(t, SWAPPED, CATCH))
    x, y = math.sin(a) * math.cos(p), -math.cos(a) * math.cos(p)
    return ((d * x, d * y, MIDDLE + d * math.sin(p)), (0, 0, MIDDLE), a)


def tablet(t):
    """(where it is, its angle round him), or None."""
    if not ENTER <= t <= TABLET_GONE:
        return None
    a = _tab(min(t, CATCH)) - _tab(CIRCLING) + 5.13     # where that puts it at CATCH: on the left
    r = 1.6
    z = MIDDLE - .05 - .5 * math.cos(a - _cam(t))      # low in front of him, high behind
    k = 1 - ramp(t, ENTER - .6, CIRCLING)       # in from beside the camera, and above
    a -= 1.0 * k
    r += 7.6 * k ** 1.3
    z += 1.6 * k
    if t > CATCH:                               # and straight off, the way it was going
        u = t - CATCH
        go = 5.2 * u + 4 * u * u
        return ((r * math.sin(a) + go * math.cos(a), -r * math.cos(a) + go * math.sin(a), z + .5 * go * u), a + 9 * u)
    return ((r * math.sin(a), -r * math.cos(a), z), a)


def project(p, t):
    """World to screen: (x, y, pixels a unit, depth)."""
    c, to, _ = camera(t)
    f = [to[i] - c[i] for i in range(3)]
    n = math.sqrt(sum(v * v for v in f))
    f = [v / n for v in f]
    n = math.hypot(f[0], f[1])
    r = (f[1] / n, -f[0] / n, 0.0)
    u = (r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0])
    d = [p[i] - c[i] for i in range(3)]
    z = sum(d[i] * f[i] for i in range(3))
    s = FOCAL / z if z > .05 else 0.0
    return W / 2 + s * sum(d[i] * r[i] for i in range(3)), H / 2 - s * sum(d[i] * u[i] for i in range(3)), s, z


# ---- What he is: (first, last second he is drawn), which way he faces, how big
FORMS = {
    "Enlightened": (0.0, SWAPPED, 0.0, 1.0),
    "Enraged": (SWAP, SWAPPED2, _cam(SWAPPED + 1.0), .88),
    "Emergent": (SWAP2, EXPLODE + .7, _cam(CATCH) - .35, 1.4),
}


def there(name, t):
    """How much of him there is, 0..1."""
    if name == "Enlightened":
        return 1 - ramp(t, SWAP, SWAPPED)
    if name == "Enraged":
        return ramp(t, SWAP, SWAPPED) * (1 - ramp(t, SWAP2, SWAPPED2))
    return ramp(t, SWAP2, SWAPPED2)


def light(name, t):
    """(his glow, how white he is), each 0..1."""
    if name == "Enlightened":
        return ramp(t, GLOW, WHITE), ramp(t, WHITE - 1.2, WHITE_FULL)
    if name == "Enraged":
        return ramp(t, GLOW2, WHITE2), ramp(t, WHITE2 - .8, WHITE2_FULL)
    return ramp(t, SHAFTS, EXPLODE - 1), ramp(t, SHAFTS + 1.6, EXPLODE - .2)


def struggle(name, t):
    """How hard he writhes, 0..1."""
    if name == "Enlightened":
        return ramp(t, WRITHE, WRITHE + 2.2) * (.75 + .25 * ramp(t, GLOW, WHITE_FULL))
    return 1.0


def clips(name, t):
    """[(clip, its frame, weight)], the clips at 30 a second."""
    if name == "Enlightened":
        return [("float", 15 + (t * 30 * (.6 + 0)) % 40, 1)]
    if name == "Enraged":
        k = .5 + .5 * math.sin(t * 2.3)
        return [("fly_idle", 1 + (t * 30 * 1.1) % 28, 1 - .55 * k), ("outstretched", 12 + 8 * math.sin(t * 3.1), .55 * k)]
    x = (t * 30 * .9) % 52                      # up on its hind legs: 20 to 46 and back
    return [("rear_slam", 20 + (x if x < 26 else 52 - x), 1)]


# ---- The mansion. (seconds into it, camera, what it looks at). The door faces +X and the
# sun comes up behind the house, at -X.
EAGLE_AT = (-.325, -2.425, 3.985)
HEAD = (-.38, -2.42, 4.55)
PATH = (
    (0.0, (3.5, -2.35, .30), (.9, -2.5, .35)),
    (4.0, (4.6, -2.45, .45), (.8, -2.5, .55)),
    (9.0, (8.2, -3.1, 1.4), (.3, -2.3, 1.1)),
    (14.0, (12.6, -4.0, 2.9), (-.4, -1.7, 1.7)),
    (17.0, (14.0, -4.3, 3.6), (-.6, -1.5, 2.0)),
    (20.0, (12.0, -5.2, 3.9), (-.6, -1.8, 2.8)),
    (24.0, (6.6, -5.4, 4.45), (-.45, -2.2, 4.15)),
    (27.0, (3.4, -4.5, 4.62), (-.33, -2.4, 4.5)),
    (31.5, (3.0, -4.3, 4.6), (-.4, -2.3, 4.72)),
    (35.0, (3.0, -4.25, 4.75), (-6, -.2, 5.5)),
    (41.0, (2.95, -4.2, 4.95), (-9, 1.0, 6.3)),
    (47.0, (2.9, -4.2, 5.05), (-9, 1.0, 6.5)),
)
SUN = math.radians(25)              # to the right of straight behind the house
LOOKS = math.radians(-14)           # where the eagle looks until it goes, from the same


def sun_height(t):
    """Degrees above the horizon."""
    return mix(-9, 13, ramp(t, MANSION + 3, MANSION + 40))


def dawn(t):
    """How far the sky has gone to red, then yellow, then blue, each 0..1."""
    s = t - MANSION
    return ramp(s, 4, 14), ramp(s, 13, 23.5), ramp(s, 23.5, 34)


def _flight():
    """Its way through the air from LEAP, added up: [(x, y, heading)], 60 a second. It
    leaves the way it is facing and comes round towards the sun."""
    x, y, out = EAGLE_AT[0], EAGLE_AT[1], []
    for i in range(60 * 25):
        u = i / 60
        h = mix(LOOKS, SUN + math.radians(3), ramp(u, .2, 4.5)) + .07 * math.sin(u * .7) * min(1, u / 4)
        out.append((x, y, h))
        v = 6.2 * (1 - math.exp(-u / 2.2)) + .1
        x, y = x - v * math.cos(h) / 60, y + v * math.sin(h) / 60
    return out


_way = _flight()


def eagle(t):
    """(where it is, how much it is flying 0..1, how high its nose is, how it banks, its
    heading: 0 is -X, and up from that is towards +Y)"""
    u = t - LEAP
    if u <= 0:
        return EAGLE_AT, 0.0, 0.0, 0.0, LOOKS
    x, y, h = _way[min(len(_way) - 1, int(u * 60))]
    z = EAGLE_AT[2] + .36 * u * math.exp(-u / 3) + .30 * u * min(1, u / 5)
    return (x, y, z), ramp(u, 0, 1.3), 8 * math.exp(-u / 2), 17 * ramp(u, .3, 1.6) * (1 - ramp(u, 3, 5.5)) + 4 * math.sin(u * .7) * min(1, u / 5), h


def wings(t):
    """(how far open 0..1, how high in degrees)"""
    u = t - FLAP
    keys = ((0, 0, 0), (.7, .8, 26), (1.05, 1, 38), (1.75, 1, -52), (2.35, 1, 42), (2.95, 1, -55), (3.5, 1, 40),
            (4.1, 1, -48), (4.65, 1, 34), (5.3, 1, -34), (5.95, 1, 26), (6.7, 1, -14), (7.5, 1, 9), (20, 1, 7))
    if u <= 0:
        return 0.0, 0.0
    for (a, s0, b0), (b, s1, b1) in zip(keys, keys[1:]):
        if u <= b:
            k = ramp(u, a, b)
            return mix(s0, s1, k), mix(b0, b1, k)
    return 1.0, 7.0


if __name__ == "__main__":
    print("%.1f s, %d frames; mansion at %.1f" % (END, LAST, MANSION))
    for i in range(int(ENTER * 5), int(TABLET_GONE * 5) + 1, 1):
        q = tablet(i / 5)
        if q and (i / 5 < CIRCLING + .5 or i / 5 > CATCH - .5):
            print("%.1f tablet at %4.0f %4.0f, %3.0f px a unit, depth %.1f" % (i / 5, *project(q[0], i / 5)))

"""The good ending FMV's effects, and the finished picture.

  <blender>/python/bin/python.exe tools/fmv_good_ending_fx.py <first>-<last>[:step] <folder>

(Blender's own Python, for its numpy.) Takes tools/fmv_good_ending_scene.py's renders and
draws the rest: the stars, the glow and the white, the Tablet's trail, the fire, the shafts
of light, the explosion and what it leaves. Every frame stands on its own. The fire, the
fireballs and the blurs are the bad ending's (tools/fmv_bad_ending_fx.py)."""
import math, os, subprocess, sys
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import fmv_good_ending_timing as T
import fmv_bad_ending_fx as X
from fmv_bad_ending_fx import F32, H, N1, W, XX, YY, blur, burn, heat, over, read_png, smooth, tap

DIR = os.path.join(ROOT, "build", "fmv", "goodend")
WARM = np.array((1, .96, .86), F32)
GREEN = np.array((.42, 1, .62), F32)
CATCH = T.frame(T.CATCH)


class Fire(X.Fire):
    """The Emergent alight: from its chest outwards, in under two seconds."""
    BODY = 2.75                                     # its size when the flames were set: they
    FOCAL, PER = T.FOCAL * T.FORMS["Emergent"][3] / BODY, 190          # shrink and grow with it

    def __init__(self):
        d = np.load(os.path.join(DIR, "points.npz"))
        self.P, self.M, self.rod = d["P"], d["M"], d["staff"]
        for f in range(len(self.M)):
            self.M[f] = self.M[f] @ np.diag((1 / self.BODY,) * 3 + (1,)).astype(F32)
        self.P = self.P * self.BODY
        rest = self.P[CATCH]
        self.cost = np.linalg.norm(rest - np.array((0, rest[:, 1].mean(), 1.2)), axis=1)
        self.cost *= 2.55 / self.cost.max()

    def draw(self, f):
        """Thinner than the bad ending's: what is burning has to be seen struggling."""
        return super().draw(f) * .64

    def same_shot(self, a, b):
        return b >= CATCH - 2

    def amount(self, t):
        return .25 + 2.5 * T.ramp(t, T.CATCH, T.CATCH + 1.7), T.ramp(t, T.CATCH - .1, T.CATCH + .5) * (1 - T.ramp(t, T.EXPLODE, T.EXPLODE + .5))


r = np.random.default_rng(21)
_v = r.standard_normal((1500, 3))
STARS = _v / np.linalg.norm(_v, axis=1, keepdims=True)
STAR_K = .10 + .85 * r.random(1500) ** 3.2
STAR_C = np.array(((.85, .9, 1), (1, .95, .85), (.8, .85, 1)), F32)[r.integers(0, 3, 1500)]
SHAFT = [(r.random() * 6.283, .030 + .060 * r.random(), .25 + 4.1 * (i / 17) ** .8, r.random() * 9, r.choice((-1, 1)) * (.03 + .09 * r.random()))
         for i in range(18)]
SPARK = r.random((420, 5))
# What is left: (which way, how far, when it sways, how big, which colour)
LEFT = [(v / np.linalg.norm(v), .35 + 1.75 * r.random() ** .8, r.random() * 6.28, .7 + .9 * r.random() ** 2, r.random()) for v in r.standard_normal((34, 3))]


def dot(img, x, y, s, c):
    """A soft point of light, added."""
    m = int(3 * s + 2)
    x0, x1, y0, y1 = max(0, int(x) - m), min(W, int(x) + m + 1), max(0, int(y) - m), min(H, int(y) + m + 1)
    if x0 < x1 and y0 < y1:
        gx, gy = np.exp(-((np.arange(x0, x1) - x) / s) ** 2), np.exp(-((np.arange(y0, y1) - y) / s) ** 2)
        img[y0:y1, x0:x1] += (gy[:, None] * gx[None])[..., None].astype(F32) * np.asarray(c, F32)


def stars(t):
    img = np.zeros((H, W, 3), F32)
    c, *_ = T.camera(t)
    for v, k, col in zip(STARS, STAR_K, STAR_C):
        x, y, s, z = T.project([c[i] + v[i] * 100 for i in range(3)], t)
        if z > 0 and -2 < x < W + 2 and -2 < y < H + 2:
            dot(img, x, y, .66 + .28 * k, col * min(1.1, k * 1.5))
    return img


def layer(name, f):
    p = os.path.join(DIR, name, "%04d.png" % f)
    return read_png(p, 4) if os.path.exists(p) else None


def put(img, rgba, k=1.0):
    return img * (1 - rgba[..., 3:] * k) + rgba[..., :3] * k


def the_tablet(f, t):
    """(in front of him?, its picture, its light)"""
    now = T.tablet(t)
    here = layer("Tablet", f)
    if now is None or here is None:
        return None
    me = T.project((0, 0, T.MIDDLE), t)[3]
    light = [np.zeros((H, W, 3), F32), np.zeros((H, W, 3), F32)]
    n = 64
    for i in range(n):                              # where it has just been, by the 90th of a second
        u = t - i * .0105
        q = T.tablet(u)
        if q is None:
            break
        x, y, s, z = T.project(q[0], t)
        if z < .6 or not -60 < x < W + 60:
            continue
        k = (1 - i / n) ** 1.7
        speed = .35 + .65 * T.ramp(t, T.ENTER, T.WHITE_FULL)
        dot(light[int(z < me)], x, y, max(1, s * .17 * (.35 + .65 * k)), GREEN * .085 * k * speed)
    x, y, s, z = T.project(now[0], t)
    if z > .6:
        dot(light[int(z < me)], x, y, s * .42, GREEN * .20)
    here[..., :3] = here[..., :3] * 1.12
    return z < me, here, light


def him(img, name, f, t):
    """One of the three over the picture, with his light, as white and as much there as
    he is now."""
    k = T.there(name, t)
    if k <= 0:
        return img
    a = layer(name, f)
    if a is None:
        return img
    glow, white = T.light(name, t)
    pulse = 1 + .05 * math.sin(t * 3.1)
    al = a[..., 3]
    hal = (blur(al, 5) * .5 + blur(al, 18) * (.75 + .5 * white)) * glow * pulse
    img = over(img, (hal * k)[..., None] * WARM)
    lit = a[..., :3] * (1 + .12 * glow) + .10 * glow * WARM * al[..., None]
    grey = lit.mean(-1, keepdims=True)
    lit = lit + (grey * np.array((1.12, 1.08, 1), F32) - lit) * .2 * glow
    if name == "Emergent":                             # red hot where the fire has hold
        hot = T.ramp(t, T.CATCH + .2, T.CATCH + 1.8)
        lit = lit * (1 - .55 * hot) + .55 * hot * lit.mean(-1, keepdims=True) * np.array((1.5, .50, .12), F32)
    lit = np.clip(lit, 0, 1) * (1 - white) + al[..., None] * white
    return put(img, np.concatenate((lit, a[..., 3:]), -1), k)


def shafts(img, t, x, y):
    c = t - T.SHAFTS
    out = T.ramp(t, T.EXPLODE + .2, T.EXPLODE + .8)
    if c <= 0 or out >= 1:
        return img
    ang, d = np.arctan2(YY - y, XX - x), np.hypot(XX - x, YY - y)
    sheet = np.zeros((H, W), F32)
    for a, wide, when, seed, turn in SHAFT:
        b = c - when
        if b <= 0:
            continue
        reach = 340 * T.ramp(b, 0, .55)
        off = (ang - a - turn * c + math.pi) % (2 * math.pi) - math.pi
        w = wide * (1 + .5 * T.ramp(b, 0, 3))
        flick = .75 + .25 * math.sin(t * 13 + seed) * math.sin(t * 7.3 + seed * 2)
        beam = np.exp(-(off / w) ** 2) * (1 - smooth(d, reach * .55, reach + 8)) * np.exp(-d / 330)
        sheet += beam * smooth(d, 0, 14) * flick * .85
    grain = .82 + .36 * tap(N1, ang * 60 + t * 3, d * .5 - t * 60)
    core = np.exp(-(d / (5 + 34 * T.ramp(t, T.SHAFTS, T.EXPLODE) ** 2)) ** 2) * T.ramp(t, T.SHAFTS, T.EXPLODE - .3) * 1.1
    k = np.clip(sheet * grain, 0, 1.4)[..., None] * np.array((1, .93, .74), F32) + core[..., None] * WARM
    return over(over(img, k * (1 - out)), blur(np.clip(k, 0, 1), 9) * .45 * (1 - out))


def explosion(img, t, x, y, s):
    c = t - T.EXPLODE
    if c < 0 or t > T.CLEARED:
        return img
    d = np.hypot(XX - x, YY - y) / s
    for ang, sp, sz, seed, _ in SPARK:
        q = (.25 + 4.2 * sp) * (1 - math.exp(-c * 2.1)) + .1
        for j in range(5):
            qq = q * (1 - .035 * j)
            px, py = x + math.cos(ang * 6.283) * qq * s, y + math.sin(ang * 6.283) * qq * s + 9 * c * c * sz
            dot(img, px, py, .6 + 1.5 * sz ** 3, heat(np.array((1 - .18 * j) * max(0, 1 - c / 2.6))))
    for k, (dx, dy, lag, size) in enumerate(((0, 0, 0, 1), (.5, .25, .07, .7), (-.5, .15, .11, .75), (.1, -.5, .16, .7))):
        g = (c - lag) / 1.5
        if 0 < g < 1:
            img = X.ball(x + dx * s, y + dy * s, s * 2.9 * (1 - (1 - g) ** 3) * size + 2, .05 + .8 * g, 171 * (k + 1), img, .5)
    ring = 3.8 * c ** .8
    img = over(img, heat(.9 * np.exp(-((d - ring) / (.10 + .12 * ring)) ** 2) * max(0, 1 - c / 1.3)))
    return over(img, (1.2 * np.exp(-(d / (.7 + 3 * c)) ** 2) * max(0, 1 - c / 1.2))[..., None] * WARM)


def left(img, t):
    """A few bright specks, hanging and drifting where it was."""
    c = t - T.EXPLODE
    if c < .3:
        return img
    sheet = np.zeros((H, W, 3), F32)
    out = 1 - math.exp(-c * .9)
    for v, far, sway, size, hue in LEFT:
        q = far * (.25 + .75 * out) + .012 * c
        p = [v[0] * q + .07 * math.sin(c * .7 + sway), v[1] * q + .07 * math.sin(c * .55 + sway * 2),
             T.MIDDLE + v[2] * q * .8 + .05 * math.sin(c * .9 + sway * 3) + .018 * c]
        x, y, s, z = T.project(p, t)
        k = (.62 + .38 * math.sin(c * (1.6 + 1.5 * hue) + sway * 5)) * (1 - .35 * T.ramp(t, T.CLEARED, T.FADED))
        col = np.array((1, .55, .16), F32) * (1 - hue) + np.array((1, .90, .62), F32) * hue
        dot(sheet, x, y, size * s / 62, col * k * 1.25)
        dot(sheet, x, y, size * s / 15, col * k * .16)
    return over(img, sheet)


def undone(f, fire):
    t = T.at(f)
    day = T.there("Enlightened", t)
    img = np.zeros((H, W, 3), F32)
    if day < 1:
        img = stars(t) * (1 - day)
    if day > 0:
        c = read_png(os.path.join(DIR, "Clouds", "%04d.png" % f), 3)
        img = img + np.clip(c, 0, 1) ** np.array((1.9, 1.7, 1.25), F32) * np.array((.74, .80, .92), F32) * day
    tab = the_tablet(f, t)
    if tab:
        img = over(img, tab[2][0])
        if not tab[0]:
            img = put(img, tab[1])
    for name in T.FORMS:
        a, b, *_ = T.FORMS[name]
        if a <= t <= b and not (name == "Emergent" and t > T.EXPLODE + .4):
            img = him(img, name, f, t)
    x, y, s, _ = T.project((0, 0, T.MIDDLE), t)
    if T.CATCH - .2 < t < T.EXPLODE + .6:
        img = burn(img, fire.draw(f), .30)
    if tab:
        if tab[0]:
            img = put(img, tab[1])
        img = over(img, tab[2][1])
    img = shafts(img, t, x, y)
    img = explosion(img, t, x, y, s)
    img = left(img, t)
    white = T.ramp(t, T.EXPLODE + .12, T.EXPLODE + .6) * (1 - T.ramp(t, T.CLEAR, T.CLEARED))
    img = img * (1 - white) + white
    return img * T.ramp(t, 0, T.FADE_IN) * (1 - T.ramp(t, T.FADE, T.FADED))


def mansion(f):
    t = T.at(f)
    if t >= T.FADED2:
        return np.zeros((H, W, 3), F32)
    img = read_png(os.path.join(DIR, "Mansion", "%04d.png" % f), 3)
    glow = np.clip(img - np.array((.42, .42, .5), F32), 0, 1) * np.array((1.5, 1.5, 1.3), F32)
    night = 1 - T.dawn(t)[1]
    img = np.clip(img + blur(glow, 5) * (.14 + .31 * night), 0, 1)
    return img * T.ramp(t, T.MANSION, T.SHOWN) * (1 - T.ramp(t, T.FADE2, T.FADED2))


def main():
    span, folder = sys.argv[1:3]
    span, _, step = span.partition(":")
    a, b = map(int, span.split("-"))
    fire = Fire()
    os.makedirs(folder, exist_ok=True)
    for f in range(a, b + 1, int(step or 1)):
        t = T.at(f)
        img = undone(f, fire) if t < T.FADED else mansion(f) if f >= T.frame(T.MANSION) else np.zeros((H, W, 3), F32)
        raw = (np.clip(img, 0, 1) * 255 + .5).astype(np.uint8).tobytes()
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (W, H),
                        "-i", "-", os.path.join(folder, "%04d.png" % f)], input=raw, check=True)


if __name__ == "__main__":
    main()

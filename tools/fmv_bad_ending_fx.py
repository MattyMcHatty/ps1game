"""The bad ending FMV's effects, and the finished picture (without its text).

  <blender>/python/bin/python.exe tools/fmv_bad_ending_fx.py <first>-<last>[:step] <folder>

(Blender's own Python, for its numpy.) Takes tools/fmv_bad_ending_scene.py's renders and
draws the rest: his glow, the fire, the beam, the Earth, the cracks and the explosions.
Every frame stands on its own, so any can be made alone or in any order."""
import math, os, subprocess, sys
import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import fmv_bad_ending_timing as T
import fmv_europe as EU

DIR = os.path.join(ROOT, "build", "fmv", "badend")
W, H = T.W, T.H
F32 = np.float32


# ---------------------------------------------------------------------------- the basics
def smooth(x, a, b):
    u = np.clip((x - a) / (b - a), 0, 1)
    return u * u * (3 - 2 * u)


def read_png(path, n):
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", path, "-f", "rawvideo", "-pix_fmt",
                          "rgba" if n == 4 else "rgb24", "-"], check=True, capture_output=True).stdout
    a = np.frombuffer(raw, np.uint8).reshape(H, W, n).astype(F32) / 255
    if n == 4:                                 # Blender's .png colours are not yet times
        a[..., :3] *= a[..., 3:]               # their alpha
    return a


def blur(a, s):
    """A Gaussian, by the numbers' own spectrum; the edges carry on outwards."""
    p = int(min(3 * s + 2, 90))
    b = np.pad(a, ((p, p), (p, p)) + ((0, 0),) * (a.ndim - 2), "edge")
    fy, fx = np.fft.fftfreq(b.shape[0]), np.fft.rfftfreq(b.shape[1])
    g = np.exp(-2 * (math.pi * s) ** 2 * (fy[:, None] ** 2 + fx[None] ** 2))
    if a.ndim == 3:
        g = g[:, :, None]
    c = np.fft.irfft2(np.fft.rfft2(b, axes=(0, 1)) * g, s=b.shape[:2], axes=(0, 1))
    return c[p:-p, p:-p].astype(F32)


def cloudy(n, power, seed, low=2):
    """A tiling fractal noise, 0..1, its middle value .5."""
    r = np.random.default_rng(seed)
    f = np.fft.fftfreq(n) * n
    k = np.hypot(f[:, None], f[None])
    k[k < low] = 1e9
    a = np.fft.ifft2(np.fft.fft2(r.standard_normal((n, n))) * k ** -power).real
    a /= a.std()
    return np.clip(.5 + .21 * a, 0, 1).astype(F32)


N1, N2, N3 = cloudy(512, 1.5, 1, 4), cloudy(512, 1.25, 2, 9), cloudy(512, 1.9, 3, 3)


def tap(n, x, y):
    """Read a tiling picture between its dots."""
    h, w = n.shape[:2]
    x0, y0 = np.floor(x), np.floor(y)
    u, v = (x - x0).astype(F32), (y - y0).astype(F32)
    x0, y0 = x0.astype(int), y0.astype(int)
    x1, y1 = (x0 + 1) % w, (y0 + 1) % h
    x0, y0 = x0 % w, y0 % h
    if n.ndim == 3:
        u, v = u[..., None], v[..., None]
    return (n[y0, x0] * (1 - u) + n[y0, x1] * u) * (1 - v) + (n[y1, x0] * (1 - u) + n[y1, x1] * u) * v


def heat(i):
    """How bright fire this hot is: red, orange, yellow, white."""
    return np.stack((np.clip(i * 2.0, 0, 1), np.clip(i * 1.22 - .22, 0, 1) ** 1.1,
                     np.clip(i * 1.15 - .88, 0, 1)), -1).astype(F32)


def over(a, b):
    """Two lights together, without the clipping."""
    return 1 - (1 - np.clip(a, 0, 1)) * (1 - np.clip(b, 0, 1))


YY, XX = np.mgrid[0:H, 0:W].astype(F32)


# --------------------------------------------------------------------------- fire on him
class Fire:
    """Little flames let go all over him and carried up. Each is where he was when it was
    lit, in his own space, so they go with him and with the camera."""
    PER, LIFE = 300, 11                 # lit every frame, and the frames they last
    FOCAL = T.FOCAL

    def __init__(self):
        d = np.load(os.path.join(DIR, "points.npz"))
        self.P, self.M, self.tip, self.rod = d["P"], d["M"], d["tip"], d["staff"]
        t = T.frame(T.SPREAD)
        rest, top = self.P[t], self.tip[t]
        hand = np.array([top[0], top[1], 1.72])
        self.cost = np.where(self.rod, 2.28 - rest[:, 2],
                             .56 + np.linalg.norm(rest - hand, axis=1) * 1.05)
        self.cost *= 2.55 / self.cost.max()

    def same_shot(self, a, b):
        return (a < T.frame(T.SPACE)) == (b < T.frame(T.SPACE))

    def amount(self, t):
        """(how far down the staff and him it is, how strong)"""
        if t < T.SPACE:
            return .34, T.ramp(t, T.IGNITE, T.IGNITE + .5)
        return max(.20, T.spread(t)), T.ramp(t, T.SPREAD - .9, T.SPREAD - .3) * (1 - T.ramp(t, T.OUT + 2.4, T.OUT + 3.4))

    def draw(self, f):
        """(heat on the screen, where the front is)"""
        t = T.at(f)
        sheet = np.zeros((H, W), F32)
        m = self.M[f]
        scale = None
        for age in range(self.LIFE):
            b = f - age
            if b < 1 or b >= len(self.P) or not self.same_shot(b, f):
                continue
            reach, k = self.amount(T.at(b))
            if k <= 0:
                continue
            r = np.random.default_rng(b * 7 + 1)
            lit = np.nonzero(self.cost < reach)[0]
            if not len(lit):
                continue
            n = int(self.PER * max(.10, len(lit) / len(self.cost)) * k)
            if not n:
                continue
            i = lit[r.integers(0, len(lit), n)]
            a = (age + r.random(n)) / T.FPS
            seed = r.random((n, 4))
            p = self.P[b][i].copy()
            p[:, 2] += a * (.55 + .75 * seed[:, 0]) + .5 * a * a
            p[:, 0] += .05 * np.sin(a * 13 + seed[:, 1] * 6.3) + (seed[:, 2] - .5) * .05
            q = np.c_[p, np.ones(n)] @ m.T
            sx, sy = (q[:, 0] / q[:, 3] * .5 + .5) * W, (.5 - q[:, 1] / q[:, 3] * .5) * H
            scale = self.FOCAL / q[:, 3]
            life = a * T.FPS / self.LIFE
            size = np.where(self.rod[i], .062, .088) * (1 - .62 * life) * (.7 + .7 * seed[:, 3]) * scale
            hot = (1 - life) ** 1.25 * .25
            # where the fire has only just arrived it is fiercest
            hot *= 1 + .8 * np.exp(-((reach - self.cost[i]) / .16) ** 2)
            for x, y, s, h in zip(sx, sy, np.maximum(size, .9), hot):
                sy2 = s * 1.7
                x0, x1 = int(max(0, x - 2.4 * s)), int(min(W, x + 2.4 * s + 2))
                y0, y1 = int(max(0, y - 2.4 * sy2)), int(min(H, y + 2.4 * sy2 + 2))
                if x0 >= x1 or y0 >= y1:
                    continue
                gx = np.exp(-((np.arange(x0, x1) - x) / s) ** 2)
                gy = np.exp(-((np.arange(y0, y1) - y) / sy2) ** 2)
                sheet[y0:y1, x0:x1] += (h * gy[:, None] * gx[None]).astype(F32)
        if scale is None:
            return sheet
        sheet = 1.02 * (1 - np.exp(-sheet * .95))
        # Tongues: pulled about by a noise that climbs, and eaten into by another.
        px = float(np.mean(scale))
        g = 2.1 / max(.3, px / 90)
        up = t * px * 1.5
        dx = (tap(N1, XX * g, (YY + up) * g * .6) - .5) * px * .13
        dy = (tap(N1, XX * g + 200, (YY + up) * g * .6) - .5) * px * .22
        y2, x2 = np.clip(YY + dy, 0, H - 1).astype(int), np.clip(XX + dx, 0, W - 1).astype(int)
        sheet = sheet[y2, x2]
        bite = tap(N2, XX * g * .9, (YY + up * 1.25) * g * .5)
        return np.clip(sheet - .08, 0, None) * (.38 + .95 * smooth(bite, .28, .74))


def burn(img, hot, part=.55):
    """Lay fire over a picture."""
    c = heat(np.clip(hot, 0, 1.5))
    k = np.clip(hot * part, 0, .8)[..., None]
    glow = blur(c, 9) * .38 + blur(c, 26) * .32
    return over(over(img * (1 - k), c), glow)


# ------------------------------------------------------------------------------- the sky
def halo(alpha, k):
    a = blur(alpha, 5) * .55 + blur(alpha, 18) * .8
    return (a * k)[..., None] * np.array((1, .97, .88), F32)


def sky(f, fire):
    t = T.at(f)
    him = read_png(os.path.join(DIR, "Sky", "%04d.png" % f), 4)
    a, rgb = him[..., 3], him[..., :3]
    lit = T.ramp(t, T.GLOW, T.GLOW_FULL)
    pulse = lit * (1 + .05 * math.sin(t * 3.1))
    back = np.zeros((H, W, 3), F32)
    k = T.ramp(t, T.CLOUDS, T.CLOUDS_FULL)
    if k > 0:
        c = read_png(os.path.join(DIR, "Clouds", "%04d.png" % f), 3)
        c = np.clip(c, 0, 1) ** np.array((1.9, 1.7, 1.25), F32) * np.array((.74, .80, .92), F32)
        back = c * k
    # His light: on the air behind him, and on him, but never so much that he is lost.
    back = over(back, halo(a, 1.05 * pulse * (1 - .30 * k)))
    own = rgb * (1 + .10 * pulse) + .10 * pulse * np.array((1, .97, .9), F32) * a[..., None]
    grey = own.mean(-1, keepdims=True)
    own = own + (grey * np.array((1.12, 1.08, 1), F32) - own) * .16 * lit
    img = back * (1 - a[..., None]) + np.clip(own, 0, 1)
    if t >= T.IGNITE - .1:
        img = burn(img, fire.draw(f))
    u = min(1, t / T.WHITE)
    white = (1 - u) ** 1.5 if t < T.WHITE else 0
    return img * (1 - white) + white


# ----------------------------------------------------------------------------- the Earth
def polygon(pts, lo, la):
    """Which of these places are inside it."""
    inside = np.zeros(lo.shape, bool)
    for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]):
        if y0 != y1:
            cut = ((la > y0) != (la > y1))
            inside ^= cut & (lo < (x1 - x0) * (la - y0) / (y1 - y0) + x0)
    return inside


def warp_lonlat(lo, la):
    """A little noise in the coasts, so that they are not straight lines."""
    return lo + (tap(N2, lo * 9, la * 9) - .5) * 1.3, la + (tap(N2, lo * 9 + 77, la * 9) - .5) * .9


class Earth:
    MW, MH = 4096, 2048                # its map, longitude -180..180, latitude 90..-90

    def __init__(self):
        path = os.path.join(DIR, "earthmaps.npz")
        if not os.path.exists(path):
            self.make(path)
        d = np.load(path)
        self.day, self.lights, self.crack, self.fine = d["day"], d["lights"], d["crack"], d["fine"]
        r = np.random.default_rng(12)
        self.stars = [(r.integers(0, W), r.integers(-120, H), r.random() ** 3) for _ in range(330)]
        # The small explosions: (when, where on the disc -1..1, size in radii, seed)
        self.blasts = []
        t = T.BLASTS
        while t < T.WHITEOUT - .8:
            a, q = r.random() * 6.283, r.random() ** .5 * .95
            big = (t - T.BLASTS) / (T.WHITEOUT - T.BLASTS)
            self.blasts.append((t, q * math.cos(a), q * math.sin(a), .10 + .13 * r.random() + .16 * big * r.random(),
                                int(r.integers(0, 9999))))
            t += (.27 - .17 * big) * (.5 + r.random())
        self.bits = r.random((520, 5))

    def make(self, path):
        w, h = self.MW, self.MH
        lo, la = np.meshgrid((np.arange(w) + .5) / w * 360 - 180, 90 - (np.arange(h) + .5) / h * 180)
        src = np.load(os.path.join(DIR, "earth.npy"))
        # The model's Greenwich is 76 degrees round from its front.
        day = tap(src, ((lo + 76) % 360) / 360 * src.shape[1] - .5 + src.shape[1] / 2, (90 - la) / 180 * src.shape[0] - .5)
        # Europe, drawn in (tools/fmv_europe.py), over the model's own.
        x, y = warp_lonlat(lo, la)
        land = np.zeros(lo.shape, bool)
        for p in EU.LAND:
            land |= polygon(p, x, y)
        for p in EU.WATER:
            land &= ~polygon(p, x, y)
        L = blur(land.astype(F32), 1.1)
        dry = smooth(33 - la + 6 * (N1[(la * 8).astype(int) % 512, (lo * 8).astype(int) % 512] - .5), -2, 5)
        rough = .7 + .6 * tap(N2, lo * 14, la * 14)
        green = np.stack((.17 + .40 * dry, .27 + .21 * dry, .13 + .15 * dry), -1) * rough[..., None]
        cold = smooth(la, 60, 72)[..., None]
        green = green * (1 - .6 * cold) + cold * .6 * np.array((.62, .68, .72))
        sea = np.array((.020, .055, .15)) * (.8 + .4 * tap(N1, lo * 5, la * 5))[..., None]
        ours = sea * (1 - L[..., None]) + green * L[..., None]
        wisps = smooth(tap(N3, lo * 5 + la * 2, la * 9), .60, .82)[..., None] * .5
        ours = ours * (1 - wisps) + wisps * .8
        box = smooth(lo, -30, -19) * (1 - smooth(lo, 62, 74)) * smooth(la, 6, 20) * (1 - smooth(la, 80, 86))
        day = day * (1 - box[..., None]) + ours * box[..., None]
        # Its cities.
        r = np.random.default_rng(8)
        lights = np.zeros(lo.shape, F32)

        def lamp(clo, cla, size, k):
            cx, cy = (clo + 180) / 360 * w, (90 - cla) / 180 * h
            s = size * w / 360
            sx = s / max(.25, math.cos(math.radians(cla)))
            x0, x1, y0, y1 = int(cx - 3 * sx), int(cx + 3 * sx) + 2, int(cy - 3 * s), int(cy + 3 * s) + 2
            gx, gy = np.arange(x0, x1), np.arange(y0, y1)
            lights[y0:y1, x0:x1] += k * np.exp(-((gy - cy) / s) ** 2)[:, None] * np.exp(-((gx - cx) / sx) ** 2)[None]
        for clo, cla, s in EU.CITIES:
            lamp(clo, cla, .10 + .022 * s, .5 + .09 * s)
            for _ in range(int(5 + s * 7)):            # the towns round it
                d = abs(r.normal()) * (.5 + .28 * s)
                a = r.random() * 6.283
                lamp(clo + d * math.cos(a) * 1.4, cla + d * math.sin(a), .07, .28 + .5 * r.random())
        lights *= np.clip(L * 1.3, 0, 1)
        shore = np.clip(L - blur(L, 5), 0, 1) * (1 - dry * .6)
        lights += shore * .55 * (1 - cold[..., 0]) * box
        # Cracks: how far each place is from the nearest join between plates.
        small_lo, small_la = np.radians(lo[::2, ::2]), np.radians(la[::2, ::2])
        P = np.stack((np.cos(small_la) * np.cos(small_lo), np.cos(small_la) * np.sin(small_lo), np.sin(small_la)), -1).astype(F32)
        Q = P.copy()                                   # by place, not longitude: no pinch at the poles
        for i in range(3):
            P[..., i] += .26 * (tap(N1, Q[..., 0] * 55 + Q[..., 2] * 31 + i * 90, Q[..., 1] * 55 - Q[..., 2] * 43) - .5)

        def joins(n, seed):
            s = np.random.default_rng(seed).standard_normal((n, 3)).astype(F32)
            s /= np.linalg.norm(s, axis=1, keepdims=True)
            a = np.full(P.shape[:2], 9, F32)
            b = a.copy()
            for c in s:
                d = np.sqrt(((P - c) ** 2).sum(-1))
                b = np.where(d < a, a, np.minimum(b, d))
                a = np.minimum(a, d)
            return b - a
        np.savez(path, day=np.clip(day, 0, 1).astype(F32), lights=lights, crack=joins(46, 3), fine=joins(260, 4))
        print("earth's maps made")

    # ---- one frame of it, twice the size and then halved
    def draw(self, t):
        cx, cy, R, lat0, lon0 = T.earth(t)
        S = 2
        x, y = np.meshgrid((np.arange(W * S) + .5) / S, (np.arange(H * S) + .5) / S)
        u, v = ((x - cx) / R).astype(F32), (-(y - cy) / R).astype(F32)
        rr = u * u + v * v
        rad = np.sqrt(rr)
        on = np.clip((1 - rad) * R * S + .5, 0, 1)
        z = np.sqrt(np.clip(1 - rr, 0, 1))
        la0, lo0 = math.radians(lat0), math.radians(lon0)
        # from facing us to the Earth's own north
        n3 = v * math.cos(la0) + z * math.sin(la0)
        fwd = z * math.cos(la0) - v * math.sin(la0)
        lon = np.arctan2(u, fwd) + lo0
        lat = np.arcsin(np.clip(n3, -1, 1))
        mx, my = (lon / (2 * math.pi) + .5) * self.MW - .5, (.5 - lat / math.pi) * self.MH - .5
        day = tap(self.day, mx, my)
        alive = 1 - T.ramp(t, T.HIT + 1, T.HIT + 6)

        # ALIVE: night, under a sun that is just over the top.
        lum = day.mean(-1, keepdims=True)
        night = (day * .5 + lum * .5) * np.array((.30, .50, 1.05), F32) * .95
        dawn = np.exp(-(1 - rad) * 15)[..., None] * np.exp(-(u / .55) ** 2)[..., None]
        ground = night * (.42 + 2.2 * dawn) + np.array((.01, .03, .11), F32)
        ground += np.array((.16, .42, 1.0), F32) * (np.exp(-(1 - rad) * 26) * (.30 + .9 * np.exp(-(u / .5) ** 2)))[..., None]
        lamps = tap(self.lights, mx, my) * np.clip(z * 2.6, .25, 1)
        ground = over(ground, np.clip(lamps, 0, 1.3)[..., None] * np.array((1.0, .80, .48), F32) * .9)

        # BURNING: outwards from where the beam lands, and out again down the screen.
        s = R / T.RADIUS
        dist = np.hypot(x - W / 2, (y - (cy - R + 26 * s)) * 2.0) / (400 * s)
        rough = tap(N1, lon * 110, lat * 110)
        front = 4.1 * max(0, (t - T.HIT) / (T.SWEPT - T.HIT)) ** 1.8
        edge = front - dist + (rough - .5) * .16
        lit = smooth(edge, 0, .03) if t > T.HIT else np.zeros_like(u)
        line = T.mix(-30, H + 30, min(1, max(0, (t - T.OUT) / (T.OUT_END - T.OUT))))
        out = smooth(y + (rough - .5) * 50, line - 9, line + 9) if t > T.OUT else 1.0
        flow = t * 26
        flame = tap(N2, lon * 150 + 9 * np.sin(t), lat * 150 + flow) * .65 + tap(N1, lon * 75 - flow * .3, lat * 90 + flow * .6) * .55
        hot = (.20 + .30 * smooth(flame, .30, .62) + .52 * smooth(flame, .55, .95)) * lit * out
        hot += .75 * np.exp(-(edge / .045) ** 2) * (t > T.HIT) * out * (t < T.SWEPT + 2)
        hot *= (.60 + .40 * z)

        # BLACK, with embers that go cold, where the fire has been.
        cold = smooth(edge, .02, .14) if t > T.HIT else 0
        ash = (.050 + .12 * lum * (.6 + .8 * rough[..., None])) * np.array((1, .93, .9), F32)
        rim = np.exp(-(1 - rad) * 20)[..., None] * np.array((.42, .36, .40), F32) * np.exp(-((u + .25) / .9) ** 2)[..., None] * smooth(v, -.5, .6)[..., None]
        ash = ash + rim
        cool = max(.0, 1 - max(0, t - T.OUT_END) / 6)
        if t > T.OUT:
            ember = smooth(flame, .60, .80) * np.clip(1 - np.abs(y - line + 26) / 90, .10, 1) * (y < line) * .42 * cool
            hot = hot + ember * (1 - out)
        c = np.asarray(cold)[..., None] if t > T.HIT else 0
        ground = ground * (1 - c) + ash * c

        # CRACKS, opening out from one place, then the light inside coming through.
        white = 0.0
        if t > T.CRACK:
            j, k2 = tap(self.crack, mx / 2, my / 2), tap(self.fine, mx / 2, my / 2)
            far = np.hypot(u - .1, v - .25)
            grow = 2.3 * ((t - T.CRACK) / (T.CRACKED - T.CRACK)) ** .8
            here = smooth(grow - far + (rough - .5) * .35, 0, .22)
            power = T.ramp(t, T.CRACK, T.CRACKED) * .55 + T.ramp(t, T.BLASTS, T.CORE + 4) * .8
            wide = (.006 + .030 * power) * here
            gap = 1 - smooth(j, wide * .55, wide + .004)
            thin = (1 - smooth(k2, wide * .22, wide * .5 + .004)) * T.ramp(t, T.CRACK + 2, T.CORE)
            vein = np.maximum(gap, thin * .7) * here
            glow = np.exp(-j / (.010 + .050 * power)) * here * min(1, power)
            ground = ground * (1 - .9 * vein[..., None])
            flick = .85 + .25 * tap(N1, lon * 50, lat * 50 + t * 40)
            hot = hot + (vein * (.55 + .55 * min(1.3, power)) + glow * .40) * flick
            whole = T.ramp(t, T.CORE, T.WHITEOUT - 1.5)
            hot = hot + whole * (.22 + .45 * smooth(flame, .3, .8))

        img = over(ground, heat(hot)) * on[..., None]
        # The air round it: blue, then fire, then hardly any.
        outside = np.clip((rad - 1) * R, 0, None)
        sun = .28 + .72 * np.exp(-(u / .42) ** 2)
        air = (np.exp(-outside / 5) * .62 + np.exp(-outside / 24) * .30) * sun * (1 - on)
        air = air[..., None] * np.array((.25, .55, 1.0), F32) * alive
        peek = np.exp(-outside / 2.6) * np.exp(-(u / .30) ** 2) * (1 - on) * alive
        air = air + peek[..., None] * np.array((.85, .95, 1), F32)
        burning = float(np.mean(lit * on) / np.mean(on)) * .53 if t > T.HIT else 0
        if t > T.OUT:
            burning *= 1 - T.ramp(t, T.OUT + .8, T.OUT + 4)
        ragged = .55 + .9 * tap(N1, np.arctan2(u, v) * 400, outside * 2.0 - t * 70)
        air = air + heat(np.exp(-outside / 15) * 1.0 * burning * ragged) * (1 - on)[..., None]
        img = img + air
        img = img.reshape(H, S, W, S, 3).mean((1, 3)).astype(F32)
        on = on.reshape(H, S, W, S).mean((1, 3)).astype(F32)
        return img, on, (cx, cy, R)

    def sky(self, t, on, cy, R):
        """The stars, which hardly move."""
        s = np.zeros((H, W), F32)
        dy = int((cy - R - T.LIMB) * .35)
        for x, y, b in self.stars:
            if 0 <= y + dy < H:
                s[y + dy, x] = .12 + .75 * b
        return (s * (1 - on))[..., None] * np.array((.85, .9, 1), F32)


def ball(cx, cy, r, age, seed, img, soft=.35):
    """One explosion `age` (0..1) through its life: white, then a rolling fireball, then
    dark smoke and gone."""
    if r < .7:
        return img
    m = r * 1.7
    x0, x1, y0, y1 = int(max(0, cx - m)), int(min(W, cx + m + 1)), int(max(0, cy - m)), int(min(H, cy + m + 1))
    if x0 >= x1 or y0 >= y1:
        return img
    x, y = (XX[y0:y1, x0:x1] - cx) / r, (YY[y0:y1, x0:x1] - cy) / r
    d = np.hypot(x, y)
    g = 46
    n = tap(N1, x * g + seed, y * g + seed * 1.7 - age * 30) * .6 + tap(N2, x * g * 1.3 - seed, y * g * 1.3 + age * 22) * .5
    body = smooth(1.0 - d + (n - .55) * .75, 0, soft)
    hot = body * (1.25 * (1 - age) + .1) * (.28 + .85 * smooth(n, .32, .82) + 1.1 * max(0, 1 - age * 5))
    hide = (body * min(1, (1 - age) * 1.6) * .8)[..., None]
    part = img[y0:y1, x0:x1]
    img[y0:y1, x0:x1] = over(part * (1 - hide), heat(hot * min(1, (1 - age) * 3)))
    return img


def explode(img, t, earth, disc):
    cx, cy, R = disc
    flash = np.zeros((H, W), F32)
    for when, u, v, size, seed in earth.blasts:
        long = 1.0 + size * 3.2
        age = (t - when) / long
        if 0 <= age < 1:
            x, y = cx + u * R, cy - v * R
            r = size * R * (1 - (1 - age) ** 3) * 1.15
            img = ball(x, y, r, age, seed, img)
            if age < .3:
                s = r * 1.6 + 8
                flash += (1 - age / .3) * .55 * np.exp(-((XX - x) ** 2 + (YY - y) ** 2) / s ** 2)
    c = t - T.CORE
    if c > 0:
        # Light getting out through the cracks: shafts from the middle.
        a = np.arctan2(YY - cy, XX - cx)
        d = np.hypot(XX - cx, YY - cy) / R
        rays = smooth(tap(N1, a * 163 / 2 + c * 5, 0 * a + c * 9), .42, .85)
        k = T.ramp(t, T.CORE, T.CORE + 2.5)
        shaft = rays * np.exp(-d * (1.5 - 1.1 * T.ramp(t, T.CORE, T.WHITEOUT))) * k * 1.2
        img = over(img, heat(shaft))
        # Pieces of it thrown out, each with a tail.
        for ang, sp, sz, when, turn in earth.bits:
            b = c - when * 5.5
            if b <= 0:
                continue
            q = (.55 + sp * .9) * b ** .85 * .55 + .25
            for j in range(6):
                qq = q - j * .022 * (1 + sp)
                x, y = cx + math.cos(ang * 6.283) * qq * R, cy + math.sin(ang * 6.283) * qq * R
                s = (.55 + 1.7 * sz ** 3) * (1 - j * .14)
                xi, yi = int(x), int(y)
                if 3 <= xi < W - 4 and 3 <= yi < H - 4:
                    gx = np.exp(-((np.arange(xi - 3, xi + 4) - x) / s) ** 2)
                    gy = np.exp(-((np.arange(yi - 3, yi + 4) - y) / s) ** 2)
                    img[yi - 3:yi + 4, xi - 3:xi + 4] = over(
                        img[yi - 3:yi + 4, xi - 3:xi + 4], heat(1.0 * (1 - j * .17) * gy[:, None] * gx[None]))
        # The blast itself: a ring racing ahead, and the fire, swallowing it.
        ring = 1 + 1.3 * max(0, c - .2) ** .9
        w = .035 + .03 * ring
        img = over(img, heat(.85 * np.exp(-((d - ring) / w) ** 2) * max(0, 1 - ring / 3.8)))
        grow = T.ramp(t, T.CORE + .3, T.WHITEOUT + .4)
        for k2, (dx, dy, lag, sc) in enumerate(((0, 0, 0, 1), (.34, .2, .10, .7), (-.36, .1, .16, .74), (.1, -.38, .22, .7), (-.15, .42, .28, .66))):
            g = max(0, (grow - lag) / (1 - lag))
            if g > 0:
                img = ball(cx + dx * R * (1 + g), cy + dy * R * (1 + g), R * 2.9 * g ** 1.3 * sc + 1, .30 - .12 * g,
                           311 * (k2 + 1) + c * 3, img, .5)
        flash += T.ramp(t, T.CORE + 3.0, T.WHITEOUT + .5) ** 3 * 1.1 * np.exp(-(d / (.45 + 3.2 * T.ramp(t, T.CORE + 1, T.WHITEOUT))) ** 2)
        flash += .9 * max(0, 1 - c / .5) * np.exp(-(d / .8) ** 2)
    img = over(img, flash[..., None] * np.array((1, .90, .72), F32))
    white = T.ramp(t, T.WHITEOUT - 1.4, T.WHITEOUT + .08)
    return img * (1 - white) + white


def beam(img, t, x, y, size, limb, s):
    """The light: round him, then down, then on to the Earth."""
    k = T.ramp(t, T.BEAM - .6, T.BEAM + 1.0) * (1 - T.ramp(t, T.OUT, T.OUT + 1.6))
    if k <= 0:
        return img
    beat = 1 + .10 * math.sin(t * 17) + .06 * math.sin(t * 29)
    r = np.hypot((XX - x) * 1.25, (YY - y)) / (size * 1.25)
    orb = np.exp(-r * r * 1.1) * .42 * k * beat + np.exp(-r * .95) * .30 * k
    land = limb + 30 * s
    reach = y + (land - y) * T.ramp(t, T.BEAM, T.HIT)
    q = np.clip((YY - y) / (land - y), 0, 1)
    half = (13 + 34 * q ** 1.4 + 30 * T.ramp(t, T.HIT, T.HIT + 2) * q) * s
    d = np.abs(XX - x) / half
    streak = tap(N1, (XX - x) / half * 42 + 90, YY * .9 - t * 240)
    col = np.exp(-d * d * 2.2) * (.50 + .75 * streak) + .55 * np.exp(-(d * 3.4) ** 2)
    col *= smooth(YY, y - 10 * s, y + 16 * s) * (1 - smooth(YY, reach - 14 * s, reach + 3 * s)) * beat
    col *= 1 - smooth(YY, land - 26 * s, land + 8 * s) * .8
    at = (1 - smooth(abs(t - T.HIT), 0, .9)) * np.exp(-((XX - x) / (90 * s)) ** 2 - ((YY - land) / (34 * s)) ** 2)
    hot = orb + col * .88 * k + at * 1.1
    c = heat(hot)
    return over(over(img, c), blur(c, 16) * .5)


def space(f, fire, world):
    t = T.at(f)
    img, on, disc = world.draw(t)
    img = np.clip(img, 0, 1)
    img = over(img, world.sky(t, on, disc[1], disc[2]) * (1 - T.ramp(t, T.CORE, T.CORE + 3)))
    img = over(img, blur(np.clip(img - .45, 0, 1), 7) * .9)
    if f <= T.frame(T.OUT_END) and t < T.OUT + 5:
        x, y, size, *_ = T.anzu(t)
        him = read_png(os.path.join(DIR, "Space", "%04d.png" % f), 4)
        a = him[..., 3]
        gone = 1 - T.ramp(t, T.OUT + 2.2, T.OUT + 4.2)
        behind = 1.0
        if t < T.MEET:                                     # until he is round the edge
            behind = 1 - on * (1 - T.ramp(t, T.EMERGE + 2.0, T.EMERGE + 3.6))
        a = a * gone * behind
        # an edge of light on him from his own glow
        img = over(img, blur(a, 7)[..., None] * np.array((.55, .7, 1), F32) * .20 * (1 - T.ramp(t, T.SPREAD, T.COVERED)))
        img = beam(img, t, x, y, size, disc[1] - disc[2], disc[2] / T.RADIUS)
        hot = fire.draw(f) if t > T.SPREAD - .9 else None
        if hot is not None:                                # what is alight is red hot itself
            k = np.clip(blur(hot, 2 + size * .05) * 2.2, 0, 1) * T.ramp(t, T.SPREAD, T.SPREAD + 1)
            k = np.maximum(k, T.ramp(t, T.COVERED - .8, T.COVERED + .6) * (1 - T.ramp(t, T.OUT, T.OUT + 1.8)))[..., None]
            shade = him[..., :3].mean(-1, keepdims=True)
            him[..., :3] = him[..., :3] * (1 - k) + k * shade * np.array((1.25, .46, .10), F32)
        img = img * (1 - a[..., None]) + np.clip(him[..., :3] * 1.15, 0, 1) * (gone * behind if np.isscalar(behind) else gone * behind[..., None])
        if hot is not None:
            if t > T.OUT:
                line = T.mix(-30, H + 30, (t - T.OUT) / (T.OUT_END - T.OUT))
                hot = hot * smooth(YY + 14 * (tap(N1, XX * 3, YY * 3) - .5), line - 8, line + 8)
            img = burn(img, hot, .45)
    if t > T.BLASTS:
        img = explode(img, t, world, disc)
    if t > T.BLACK:
        img = img * 0
    return img


def main():
    span, folder = sys.argv[1:3]
    span, _, step = span.partition(":")
    a, b = map(int, span.split("-"))
    fire, world = Fire(), Earth()
    os.makedirs(folder, exist_ok=True)
    for f in range(a, b + 1, int(step or 1)):
        img = sky(f, fire) if T.at(f) < T.SPACE - 1e-6 else space(f, fire, world)
        raw = (np.clip(img, 0, 1) * 255 + .5).astype(np.uint8).tobytes()
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (W, H),
                        "-i", "-", os.path.join(folder, "%04d.png" % f)], input=raw, check=True)


if __name__ == "__main__":
    main()

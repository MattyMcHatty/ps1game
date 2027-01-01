"""Fit a low-poly rig to a high-poly version of the same creature. Numpy only, runs
in Blender. Used by tools/rig_fmv_anzu.py.

The old mesh is posed by its own skeleton until it lies on the new mesh: each round
pairs points on the two surfaces (near, and facing the same way) and solves for all
the joints at once. Each joint may turn, and may also shift, because proportions
differ; `shift` says how dearly. Landmarks pull a joint to a known place first,
for a limb too far off to find its own way."""
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree


def rodrigues(w):
    a = np.linalg.norm(w)
    if a < 1e-12:
        return np.eye(3)
    k = w / a
    K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
    return np.eye(3) + np.sin(a) * K + (1 - np.cos(a)) * K @ K


def skew(p):
    """M with M @ w == w x p, for an array of points."""
    o = np.zeros(len(p))
    x, y, z = p.T
    return np.stack([np.stack([o, z, -y], 1), np.stack([-z, o, x], 1),
                     np.stack([y, -x, o], 1)], 1)


class Fit:
    def __init__(self, rest, tails, parent, V, F, W):
        self.R0 = rest[:, :3, :3].copy()
        self.P0 = rest[:, :3, 3].copy()
        self.T0, self.parent, self.V, self.F, self.W = tails, parent, V, F, W
        n = self.n = len(parent)
        self.R, self.P = self.R0.copy(), self.P0.copy()
        self.sub = np.zeros((n, n), bool)            # sub[j, b]: b is j or below
        for b in range(n):
            j = b
            while j >= 0:
                self.sub[j, b] = True
                j = parent[j]
        # A spread of points over the old surface, with their weights.
        tri = V[F]
        area = np.linalg.norm(np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]), axis=1)
        rng = np.random.default_rng(1)
        f = rng.choice(len(F), 1500, p=area / area.sum())
        r1, r2 = np.sqrt(rng.random(1500)), rng.random(1500)
        self.bf, self.bc = f, np.stack([1 - r1, r1 * (1 - r2), r1 * r2], 1)
        self.S0 = np.einsum('ij,ijk->ik', self.bc, V[F[f]])
        self.SW = np.einsum('ij,ijk->ik', self.bc, W[F[f]])

    def parts(self, X):
        """Every point as each bone would carry it: (points, bones, 3)."""
        D = np.einsum('bij,bkj->bik', self.R, self.R0)
        return np.einsum('bij,pbj->pbi', D, X[:, None] - self.P0[None]) + self.P[None]

    def skin(self, X, W):
        return np.einsum('pb,pbi->pi', W, self.parts(X))

    def tail(self, b):
        return self.P[b] + self.R[b] @ self.R0[b].T @ (self.T0[b] - self.P0[b])

    def jac(self, X, W):
        """d(point)/d(joint turn, joint shift): (points, 3, 6n)."""
        Q = self.parts(X)
        J = np.zeros((len(X), 3, 6 * self.n))
        for j in range(self.n):
            w = W * self.sub[j]
            s = w.sum(1)
            m = np.einsum('pb,pbi->pi', w, Q) - s[:, None] * self.P[j]
            J[:, :, 6 * j:6 * j + 3] = skew(m)
            J[:, :, 6 * j + 3:6 * j + 6] = s[:, None, None] * np.eye(3)
        return J

    def apply(self, d):
        for j in range(self.n):                      # parents come first
            w, t = d[6 * j:6 * j + 3], d[6 * j + 3:6 * j + 6]
            R, s = rodrigues(w), self.sub[j]
            p = self.P[j].copy()
            self.P[s] = (self.P[s] - p) @ R.T + p + t
            self.R[s] = np.einsum('ij,bjk->bik', R, self.R[s])

    def lay(self, chain, places):
        """Put a chain of bones along `places` (one more than the bones), each
        turned the short way from how its parent carries it."""
        for k, j in enumerate(chain):
            q = self.parent[j]
            D = self.R[q] @ self.R0[q].T
            a = D @ ((self.P0[chain[k + 1]] if k + 1 < len(chain) else self.T0[j]) - self.P0[j])
            b = np.asarray(places[k + 1]) - places[k]
            a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
            v = np.cross(a, b)
            s = np.linalg.norm(v)
            self.R[j] = rodrigues(v / max(s, 1e-12) * np.arctan2(s, a @ b)) @ D @ self.R0[j]
            self.P[j] = places[k]

    def run(self, NV, NF, rounds, bend, shift, marks=(), mark_w=0.0, reach=(.3, .06)):
        """bend, shift: cost of a turn / a shift away from the parent, per bone."""
        tree = BVHTree.FromPolygons([Vector(v) for v in NV], [tuple(f) for f in NF])
        t = NV[NF]
        nn = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
        nn /= np.linalg.norm(nn, axis=1)[:, None] + 1e-12
        nc = t.mean(1)
        pick = np.random.default_rng(2).choice(len(nc), min(4000, len(nc)), replace=False)
        up = (self.SW @ self.sub.T) > 0              # joints each sample answers to
        k = up.sum(1).max()
        js = np.argsort(~up, axis=1, kind='stable')[:, :k]   # padding has zero J
        cols = (js[:, :, None] * 6 + np.arange(6)).reshape(len(js), -1)
        for it in range(rounds):
            d = reach[0] + (reach[1] - reach[0]) * it / max(1, rounds - 1)
            A = np.zeros((6 * self.n,) * 2)
            g = np.zeros(6 * self.n)
            X = self.skin(self.S0, self.SW)
            lv = self.skin(self.V, self.W)[self.F]
            ln = np.cross(lv[:, 1] - lv[:, 0], lv[:, 2] - lv[:, 0])
            ln /= np.linalg.norm(ln, axis=1)[:, None] + 1e-12
            J = self.jac(self.S0, self.SW)
            M = np.zeros((len(X), 3, 3))             # each sample's pull, summed
            h = np.zeros((len(X), 3))

            def add(idx, target, normal, w):
                r = target - X[idx]
                w = w / (1 + (np.linalg.norm(r, axis=1) / (d * .4)) ** 2) / len(r)
                # mostly along the normal, so surfaces may slide into place
                m = w[:, None, None] * (normal[:, :, None] * normal[:, None, :]
                                        + .15 * np.eye(3))
                np.add.at(M, idx, m)
                np.add.at(h, idx, np.einsum('pij,pj->pi', m, r))

            # Nearest point on the other surface that faces the same way, both ways.
            sn = ln[self.bf]
            C = nc[pick]
            D = (C ** 2).sum(1)[:, None] + (X ** 2).sum(1)[None] - 2 * C @ X.T
            D[(nn[pick] @ sn.T) < .3] = 9
            k = D.argmin(0)                          # old -> new
            ok = np.nonzero(D[k, np.arange(len(X))] < d * d)[0]
            add(ok, C[k[ok]], nn[pick][k[ok]], 1.0)
            k = D.argmin(1)                          # new -> old
            ok = D[np.arange(len(k)), k] < d * d
            add(k[ok], C[ok], sn[k[ok]], 1.0)
            # Blender's numpy has no fast BLAS, so never form J.T @ J whole: a point
            # only answers to the few joints above it (cols).
            Jc = J[np.arange(len(X))[:, None], :, cols].transpose(0, 2, 1)
            blk = np.einsum('pia,pij,pjb->pab', Jc, M, Jc, optimize=True)
            N = 6 * self.n
            A += np.bincount((cols[:, :, None] * N + cols[:, None, :]).ravel(),
                             blk.ravel(), N * N).reshape(N, N)
            g += np.bincount(cols.ravel(), np.einsum('pia,pi->pa', Jc, h).ravel(), N)
            # landmarks: (bone, 'head' or 'tail', place)
            for bone, end, place in marks:
                q = self.P[bone] if end == 'head' else self.tail(bone)
                Jm = np.zeros((3, 6 * self.n))
                for j in np.nonzero(self.sub[:, bone])[0]:
                    Jm[:, 6 * j:6 * j + 3] = skew((q - self.P[j])[None])[0]
                    Jm[:, 6 * j + 3:6 * j + 6] = np.eye(3)
                A += mark_w * Jm.T @ Jm
                g += mark_w * Jm.T @ (np.asarray(place) - q)
            # Stay near the old build: the turn and shift of each joint against
            # its parent, measured from the old rest pose.
            for j in range(self.n):
                p = self.parent[j]
                Dp = self.R[p] @ self.R0[p].T if p >= 0 else np.eye(3)
                E = self.R[j] @ self.R0[j].T @ Dp.T
                turn = .5 * np.array([E[2, 1] - E[1, 2], E[0, 2] - E[2, 0], E[1, 0] - E[0, 1]])
                off = self.P[j] - self.P0[j] if p < 0 else \
                    self.P[j] - self.P[p] - Dp @ (self.P0[j] - self.P0[p])
                kb, ks = bend[j], shift[j]
                i = 6 * j
                A[range(i, i + 3), range(i, i + 3)] += kb + 1e-5
                A[range(i + 3, i + 6), range(i + 3, i + 6)] += ks + 1e-5
                g[i:i + 3] -= kb * turn
                g[i + 3:i + 6] -= ks * off
            dx = np.linalg.solve(A, g)
            m = np.abs(dx.reshape(-1, 6)[:, :3]).max()
            self.apply(dx * min(1, .5 / max(m, 1e-9)))
        return self.score(tree, NV)

    def score(self, tree, NV):
        X = self.skin(self.S0, self.SW)
        a = np.array([tree.find_nearest(Vector(x))[3] for x in X])
        mine = BVHTree.FromPolygons([Vector(v) for v in self.skin(self.V, self.W)],
                                    [tuple(f) for f in self.F])
        b = np.array([mine.find_nearest(Vector(x))[3] for x in NV])
        return a.mean(), np.percentile(a, 95), b.mean(), np.percentile(b, 95)

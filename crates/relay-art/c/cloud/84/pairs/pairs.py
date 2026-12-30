# 20 pairs of a heavy and a light mesh, as a maker's own program writes them: pairs.py <folder> [name ..]
# Metres, Z up. Each: name/high_<Part>.npz, name/low.glb (a node and a material a part, normals split where hard, own UVs where it has them), name/pair.json
import sys, os, json, struct
import numpy as np
np.seterr(all='ignore')
rng = np.random.default_rng(84)
def norm(a): return a / np.maximum(np.linalg.norm(a, axis=-1, keepdims=True), 1e-12)
def grid(P, wrap_u=False, wrap_v=False):
    "a surface of rows and columns of points (u, v, 3): faces to the side of du x dv"
    nu, nv = P.shape[:2]; idx = np.arange(nu * nv).reshape(nu, nv)
    if wrap_u: idx = np.concatenate([idx, idx[:1]], 0)
    if wrap_v: idx = np.concatenate([idx, idx[:, :1]], 1)
    a, b, c, d = idx[:-1, :-1].ravel(), idx[1:, :-1].ravel(), idx[1:, 1:].ravel(), idx[:-1, 1:].ravel()
    return P.reshape(-1, 3).astype(float), np.concatenate([np.stack([a, b, c], 1), np.stack([a, c, d], 1)])
def join(*ms):
    V, F, n = [], [], 0
    for v, f in ms: V.append(v); F.append(f + n); n += len(v)
    return np.concatenate(V), np.concatenate(F)
def tidy(V, F):
    k, inv = np.unique(np.round(V / 1e-7).astype(np.int64), axis=0, return_inverse=True); inv = inv.ravel()
    first = np.full(len(k), -1); first[inv[::-1]] = np.arange(len(V))[::-1]
    F = inv[F]; ok = (F[:, 0] != F[:, 1]) & (F[:, 1] != F[:, 2]) & (F[:, 0] != F[:, 2])
    return V[first], F[ok]
def move(m, at=(0, 0, 0), R=None, s=1.):
    v = m[0] * s
    if R is not None: v = v @ np.asarray(R).T
    return v + np.asarray(at, float), m[1]
def rot(axis, deg):
    a = np.radians(deg); c, s = np.cos(a), np.sin(a); i, j = [(1, 2), (2, 0), (0, 1)]['xyz'.index(axis)]
    R = np.eye(3); R[i, i] = R[j, j] = c; R[i, j] = -s; R[j, i] = s; return R
def lathe(prof, n, disp=None, shut=True):
    "r, z from the bottom up, turned round z; disp(a, r, z, along) added to r; ends closed to the axis"
    p = np.asarray(prof, float); a = np.arange(n) / n * 2 * np.pi
    if shut:
        if p[0, 0] > 0: p = np.concatenate([[[0, p[0, 1]]], p])
        if p[-1, 0] > 0: p = np.concatenate([p, [[0, p[-1, 1]]]])
    A, I = np.meshgrid(a, np.arange(len(p)), indexing='ij'); r, z = p[I, 0], p[I, 1]
    if disp is not None: r = np.where(r > 0, r + disp(A, r, z), 0)
    return tidy(*grid(np.stack([r * np.cos(A), r * np.sin(A), z], -1), wrap_u=True))
def fine(prof, step):
    p = np.asarray(prof, float); o = [p[:1]]
    for a, b in zip(p[:-1], p[1:]):
        n = max(1, int(np.ceil(np.linalg.norm(b - a) / step))); t = np.arange(1, n + 1)[:, None] / n; o.append(a + (b - a) * t)
    return np.concatenate(o)
def tube(path, r, n, closed=False, shape=None):
    "round a path of points; shape(i share, angle) times r"
    P = np.asarray(path, float); T = norm(np.roll(P, -1, 0) - np.roll(P, 1, 0)) if closed else norm(np.gradient(P, axis=0))
    up = np.array([0, 0, 1.]) if abs(T[0, 2]) < .9 else np.array([1., 0, 0]); N = []; u = norm(np.cross(T[0], up))
    for t in T: u = norm(u - t * (u @ t)); N.append(u)
    N = np.array(N); B = np.cross(T, N)
    if closed:       # the turn that is left over is spread
        e = N[0] - T[-1] * (N[0] @ T[-1]); tw = np.arctan2(e @ B[-1], e @ N[-1]) * np.arange(len(P)) / len(P)
        N, B = N * np.cos(tw)[:, None] + B * np.sin(tw)[:, None], B * np.cos(tw)[:, None] - N * np.sin(tw)[:, None]
    a = np.arange(n) / n * 2 * np.pi; k = np.ones((len(P), n)) if shape is None else shape(np.arange(len(P))[:, None] / len(P), a[None])
    Q = P[:, None] + r * k[..., None] * (N[:, None] * np.cos(a)[None, :, None] + B[:, None] * np.sin(a)[None, :, None])
    m = grid(Q, wrap_u=closed, wrap_v=True); m = (m[0], m[1][:, ::-1])
    if not closed:
        k0 = len(m[0]); i0 = np.arange(n); i1 = i0 + (len(P) - 1) * n; j = np.roll(np.arange(n), -1)
        m = (np.concatenate([m[0], P[:1], P[-1:]]), np.concatenate([m[1], np.stack([np.full(n, k0), i0, j], 1)[:, ::-1] if True else 0, np.stack([np.full(n, k0 + 1), i1, i1[0] + j], 1)]))
        V, F = m; c = V.mean(0)
    return outward(m)
def outward(m):
    v, f = m; a = v[f]; vol = np.einsum('ij,ij->i', a[:, 0], np.cross(a[:, 1], a[:, 2])).sum()
    return (v, f) if vol >= 0 else (v, f[:, ::-1])
def box(size, at=(0, 0, 0), cut=(1, 1, 1)):
    s = np.asarray(size, float) / 2; ms = []
    for k in range(3):
        i, j = (k + 1) % 3, (k + 2) % 3
        for sg in (-1, 1):
            u, w = np.meshgrid(np.linspace(-s[i], s[i], cut[i] + 1), np.linspace(-s[j], s[j], cut[j] + 1), indexing='ij')
            P = np.zeros(u.shape + (3,)); P[..., k] = sg * s[k]; P[..., i] = u * sg; P[..., j] = w; ms.append(grid(P))
    return move(tidy(*join(*ms)), at)
def nets(f, lo, hi, n):
    "the surface f = 0 (below 0 inside) by surface nets, n cells on the longest side"
    lo, hi = np.asarray(lo, float), np.asarray(hi, float); h = (hi - lo).max() / n; N = np.ceil((hi - lo) / h).astype(int) + 1
    g = [lo[k] + h * np.arange(N[k]) for k in range(3)]; D = np.empty(N, np.float32)
    for i in range(0, N[0], 16):
        X, Y, Z = np.meshgrid(g[0][i:i + 16], g[1], g[2], indexing='ij'); D[i:i + 16] = f(X, Y, Z)
    S = D < 0; cnt = np.zeros(N - 1, np.float32); sm = np.zeros(tuple(N - 1) + (3,), np.float32); C = [(a, b, c) for a in (0, 1) for b in (0, 1) for c in (0, 1)]
    def c_(A, o): return A[o[0]:N[0] - 1 + o[0], o[1]:N[1] - 1 + o[1], o[2]:N[2] - 1 + o[2]]
    for o in C:
        for k in range(3):
            if o[k]: continue
            q = list(o); q[k] = 1; a, b = c_(D, o), c_(D, q); x = c_(S, o) != c_(S, q); t = np.where(x, a / np.where(x, a - b, 1), 0)
            cnt += x
            for w in range(3): sm[..., w] += np.where(x, o[w] + (t if w == k else 0), 0)
    on = cnt > 0; ids = np.full(N - 1, -1); ids[on] = np.arange(on.sum()); I = np.argwhere(on); V = lo + h * (I + sm[on] / cnt[on][:, None]); F = []
    for k in range(3):
        i, j = (k + 1) % 3, (k + 2) % 3; sl = [slice(None)] * 3; sl[k] = slice(0, -1); s2 = list(sl); s2[k] = slice(1, None)
        x = np.argwhere(S[tuple(sl)] != S[tuple(s2)]); x = x[(x[:, i] > 0) & (x[:, j] > 0) & (x[:, i] < N[i] - 1) & (x[:, j] < N[j] - 1)]; ins = S[tuple(x.T)]
        def at(di, dj): q = x.copy(); q[:, i] -= di; q[:, j] -= dj; return ids[tuple(q.T)]
        a, b, c, d = at(1, 1), at(0, 1), at(0, 0), at(1, 0); b, d = np.where(ins, b, d), np.where(ins, d, b); F += [np.stack([a, b, c], 1), np.stack([a, c, d], 1)]
    return V, np.concatenate(F)
# shapes by their distance
def s_box(X, Y, Z, at, s, r=0): q = [np.abs(P - a) - (b / 2 - r) for P, a, b in zip((X, Y, Z), at, s)]; return np.sqrt(sum(np.maximum(p, 0) ** 2 for p in q)) + np.minimum(np.maximum(np.maximum(q[0], q[1]), q[2]), 0) - r
def s_cap(X, Y, Z, a, b, r):
    a, b = np.asarray(a, float), np.asarray(b, float); d = b - a; t = np.clip(((X - a[0]) * d[0] + (Y - a[1]) * d[1] + (Z - a[2]) * d[2]) / (d @ d), 0, 1)
    return np.sqrt((X - a[0] - t * d[0]) ** 2 + (Y - a[1] - t * d[1]) ** 2 + (Z - a[2] - t * d[2]) ** 2) - r
def smin(a, b, k): h = np.clip(.5 + .5 * (b - a) / k, 0, 1); return b * (1 - h) + a * h - k * h * (1 - h)
def fbm(P, size, oct=5, rough=.5, seed=0):
    r = np.random.default_rng(seed); o = np.zeros(P.shape[:-1]); a = 1.; f = 1 / size
    for _ in range(oct):
        for _ in range(5): d = norm(r.normal(size=3)) * f * 2 * np.pi * r.uniform(.7, 1.3); o += a * np.sin(P @ d + r.uniform(0, 6.3)) / 5
        a *= rough; f *= 2.1
    return o
def dome(r, h, at, R=None, n=24):
    p = [(r * np.cos(t), h * np.sin(t)) for t in np.linspace(0, np.pi / 2, n // 3)]; return move(lathe([(r, -h * .6)] + p, n), at, R)
FACE = {'x': rot('y', 90), 'X': rot('y', -90), 'y': rot('x', -90), 'Y': rot('x', 90), 'z': np.eye(3), 'Z': rot('x', 180)}

# ---- the pairs: {part: (high, low, uv or None)}, size of the picture, uv: "auto" or "keep"
def crate():
    b = lambda X, Y, Z: s_box(X, Y, Z, (0, 0, .2), (.4, .4, .4), .010)
    def f(X, Y, Z):
        d = b(X, Y, Z)
        for P in (X, Y): d = np.maximum(d, -(np.abs(((P + .2) % .1) - 0) - .003) + np.maximum(0, .195 - np.maximum(np.abs(X), np.maximum(np.abs(Y), np.abs(Z - .2)))) * 3 - .0) if False else d
        g = np.minimum(np.abs((Z % .1) - .05 + .05), np.abs((Z % .1) - .1)); return np.maximum(d, .0035 - g - np.maximum(.2 - np.maximum(np.abs(X), np.abs(Y)), 0) * -.9 if False else np.where(np.maximum(np.abs(X), np.abs(Y)) > .194, .003 - g, -1))
    hi = [nets(f, (-.21, -.21, -.01), (.21, .21, .41), 230)]
    for w, sg in (('x', 1), ('X', -1)):
        for y in (-.16, .16):
            for z in (.05, .15, .25, .35): hi.append(dome(.011, .006, (sg * .2, y, z), FACE[w]))
    for w, sg in (('y', 1), ('Y', -1)):
        for x in (-.16, .16):
            for z in (.05, .15, .25, .35): hi.append(dome(.011, .006, (x, sg * .2, z), FACE[w]))
    lo = box((.4, .4, .4), (0, 0, .2)); uv = np.zeros((len(lo[1]), 3, 2)); n = norm(np.cross(lo[0][lo[1][:, 1]] - lo[0][lo[1][:, 0]], lo[0][lo[1][:, 2]] - lo[0][lo[1][:, 0]]))
    # a cross unfolded, its hard edges within one piece
    for i, (t, m) in enumerate(zip(lo[1], n)):
        p = lo[0][t] - (0, 0, .2)
        if abs(m[2]) < .5: c = {(1, 0): 1, (0, 1): 2, (-1, 0): 3, (0, -1): 0}[tuple(np.round(m[:2]).astype(int))]; u = p @ (-m[1], m[0], 0); q = np.stack([u + .2 + .4 * c, p[:, 2] + .2 + .4], 1)
        else: s = np.sign(m[2]); q = np.stack([p[:, 0] + .2, p[:, 1] * s + .2 + (.8 if s > 0 else 0)], 1)
        uv[i] = q / 1.6 * .98 + .01
    return {'Crate': (join(*hi), lo, uv)}, 1024, 'keep'
def barrel():
    prof = [(.20 + .05 * (1 - ((z - .35) / .35) ** 2), z) for z in np.linspace(0, .7, 8)]; F = lambda z: .20 + .05 * (1 - ((z - .35) / .35) ** 2)
    st = lambda A, r, z: np.where((z > .001) & (z < .699), F(z) - np.interp(z, *np.array(prof).T[::-1]), 0) + -.006 * np.exp(-((((A * 18 / 2 / np.pi) % 1) - .5) / .06) ** 2) * (z > .001) * (z < .699) + .0003 * np.sin(A * 200 + 6 * np.sin(z * 30))
    hi = lathe(fine(prof, .003), 1400, st); lo = lathe(prof, 14); hh, hl = [], []
    for z in (.08, .24, .46, .62):
        r = F(z) + .004; p = [(r, z - .02), (r + .004, z - .017), (r + .004, z + .017), (r, z + .02)]; q = [(r - .012, z - .02)] + p + [(r - .012, z + .02)]
        hh.append(join(ring(fine(q, .002), 420), *[dome(.006, .004, ((r + .004) * np.cos(a), (r + .004) * np.sin(a), z), rot('z', np.degrees(a)) @ FACE['x']) for a in (.2, .32)]))
        hl.append(ring([(r - .012, z - .02), (r + .004, z - .02), (r + .004, z + .02), (r - .012, z + .02)], 14))
    return {'Staves': (hi, lo, None), 'Hoops': (join(*hh), join(*hl), None)}, 2048, 'auto'
def ring(prof, n, disp=None):
    p = np.asarray(prof, float); a = np.arange(n) / n * 2 * np.pi; A, I = np.meshgrid(a, np.arange(len(p)), indexing='ij'); r, z = p[I, 0], p[I, 1]
    if disp is not None: r = r + disp(A, r, z)
    return outward(grid(np.stack([r * np.cos(A), r * np.sin(A), z], -1), wrap_u=True, wrap_v=True))
def hand():
    fs = [((-.030, 0, .09), (-.0335, -.004, .165), .0085), ((-.011, 0, .095), (-.0115, -.003, .185), .0088), ((.0085, 0, .094), (.0095, -.004, .175), .0086), ((.027, 0, .088), (.0290, -.007, .150), .0078)]
    th = ((-.036, -.006, .035), (-.062, -.022, .095), .0105)
    def f(X, Y, Z):
        d = s_box(X, Y, Z, (-.001, 0, .05), (.080, .028, .095), .013)
        for a, b, r in fs:
            c = s_cap(X, Y, Z, a, b, r)
            for t in (.42, .72): p = np.asarray(a) + (np.asarray(b) - a) * t; c = c + .0011 * np.exp(-((Z - p[2]) / .0012) ** 2) - .0008 * np.exp(-((Z - p[2]) / .006) ** 2)
            d = smin(d, c, .003)
        d = smin(d, s_cap(X, Y, Z, *th), .008); return d + .00035 * np.sin(X * 900 + 3 * np.sin(Z * 200)) * np.sin(Z * 700)
    hi = nets(f, (-.08, -.04, -.005), (.05, .03, .2), 330)
    def cap(a, b, r, n=8):
        a, b = np.asarray(a, float), np.asarray(b, float); d = norm(b - a); return tube([a - d * r * .9, a - d * r * .4, a + (b - a) * .33, a + (b - a) * .66, b, b + d * r * .75, b + d * r * 1.02], r, n, shape=lambda i, t: np.interp(i, np.arange(7) / 7, [.4, .9, 1.06, 1.06, 1.06, .72, .15]) + 0 * t)
    palm = nets(lambda X, Y, Z: s_box(X, Y, Z, (-.001, 0, .05), (.082, .029, .096), .013), (-.055, -.025, -.01), (.055, .025, .11), 15)
    return {'Hand': (hi, join(palm, *[cap(*q) for q in fs + [th]]), None)}, 1024, 'auto'
def sword():
    L = .8
    def blade(nu, nv, deep):
        z = np.linspace(0, 1, nu); w = .025 * (1 - .25 * z) * np.clip((1 - z) * 9, 0.02, 1); q = np.linspace(0, 1, nv, endpoint=False); X, Y = np.empty((nu, nv)), np.empty((nu, nv))
        s = 1 - np.abs(((q * 2) % 1) * 2 - 1); x = np.where(q < .5, (q * 4 - 1), (3 - q * 4)); X = w[:, None] * x[None]; t = .0032 * (1 - np.abs(x))[None] * (w / .025)[:, None]; Zz = z[:, None] * L + 0 * X
        if deep:
            t = t - .0011 * np.clip(1 - (np.abs(X) / .005) ** 4, 0, 1) * (Zz < .55)
            u = Zz / .022; c = u - np.floor(u); k = np.floor(u).astype(int); g = np.minimum(np.abs(np.abs(X) - .010 - .003 * np.where(k % 3 == 0, c, np.where(k % 3 == 1, 1 - c, np.abs(c * 2 - 1)))), np.where(k % 2, np.abs(np.abs(X) - .0105), 1)); t = t - .00035 * np.clip(1.6 - g / .0004, 0, 1) * (Zz > .06) * (Zz < .5) * (c > .12) * (c < .88)
        return outward(tidy(*join(grid(np.stack([X, np.where(q < .5, -t, t), Zz], -1), wrap_v=True), ends(X, np.where(q < .5, -t, t), Zz))))
    def ends(X, Y, Z):
        ms = []
        for i in (0, -1):
            P = np.stack([X[i], Y[i], Z[i]], -1); c = P.mean(0, keepdims=True); n = len(P); f = np.stack([np.arange(n), np.roll(np.arange(n), -1), np.full(n, n)], 1); ms.append((np.concatenate([P, c]), f[:, ::-1] if i else f))
        return join(*ms)
    hb = move(blade(1600, 640, True), (0, 0, .02)); lb = blade(9, 4, False); lb = move(lb, (0, 0, .02))
    g = lambda X, Y, Z: s_box(X, Y, Z, (0, 0, .010 + 0), (.16, .018, .018), .004) + .0008 * np.cos(X * 420) * (np.abs(X) > .03)
    hg = nets(g, (-.085, -.012, -.003), (.085, .012, .023), 420); lg = box((.16, .018, .018), (0, 0, .010))
    a = np.linspace(-.13, .0, 700); hw = tube(np.stack([0 * a, 0 * a, a], 1), .0125, 200, shape=lambda i, t: 1 + .07 * np.abs(np.sin(i * 60 + t)))
    lw = tube([(0, 0, -.13), (0, 0, -.065), (0, 0, 0)], .0131, 8)
    return {'Blade': (hb, lb, None), 'Guard': (hg, lg, None), 'Grip': (hw, lw, None)}, 2048, 'auto'
def jack():
    saw = lambda x: np.abs((x % 1) * 2 - 1)
    hs = lathe(fine([(.018, .10), (.018, .52)], .00035), 360, lambda A, r, z: .0009 * saw(z / .0018 - A / 2 / np.pi) - .0004); ls = lathe([(.018, .10), (.018, .52)], 12)
    hb = lathe(fine([(.09, 0), (.09, .006), (.086, .012), (.040, .10), (.034, .125), (.030, .13)], .003), 400, lambda A, r, z: -.004 * np.clip(np.cos(A * 6) - .55, 0, 1) * (z > .02) * (z < .095) * 2); lb = lathe([(.09, 0), (.09, .010), (.040, .10), (.030, .13)], 16)
    hk = move(lathe(fine([(.03, -.012), (.032, -.010), (.032, .010), (.03, .012)], .0006), 900, lambda A, r, z: .0011 * (np.abs(np.sin(A * 45 + z * 1400)) * np.abs(np.sin(A * 45 - z * 1400)) - .3) * (np.abs(z) < .0098)), (0, 0, .52)); lk = move(lathe([(.032, -.012), (.032, .012)], 12), (0, 0, .52))
    return {'Screw': (hs, ls, None), 'Base': (hb, lb, None), 'Knob': (hk, lk, None)}, 1024, 'auto'
def rope():
    a = np.linspace(0, 2 * np.pi, 1500, endpoint=False); c = lambda a: np.stack([.12 * np.cos(a), .12 * np.sin(a), .022 + 0 * a], 1); hi = []
    for k in range(3):
        t = a * 11 + k * 2 * np.pi / 3; e = np.stack([np.cos(a), np.sin(a), 0 * a], 1); P = c(a) + .0105 * (np.cos(t)[:, None] * e + np.sin(t)[:, None] * np.array([0, 0, 1.])); hi.append(tube(P, .0105, 64, closed=True, shape=lambda i, q: 1 + .05 * np.cos(q * 7 + i * 900)))
    b = np.linspace(0, 2 * np.pi, 28, endpoint=False); return {'Rope': (join(*hi), tube(c(b), .0195, 6, closed=True), None)}, 1024, 'auto'
def wall():
    x = np.linspace(-1.5, 1.5, 1500); z = np.linspace(0, 2.4, 1000); X, Z = np.meshgrid(x, z, indexing='ij'); row = np.floor(Z / .08).astype(int); u = X / .24 + .5 * (row % 2); k = np.floor(u).astype(int)
    e = np.minimum(np.minimum(u % 1, 1 - u % 1) * .24, np.minimum(Z % .08, .08 - Z % .08)); r = np.sin(k * 127.1 + row * 311.7) * 43758.5; r = r - np.floor(r); Y = -(.008 * np.clip((e - .004) / .004, 0, 1) * 1 + .003 * r * (e > .004))
    def slab(P, back):
        nu, nv = P.shape[:2]; Q = P.copy(); Q[..., 1] = back; rim = np.concatenate([P[:, 0], P[-1, 1:], P[-2::-1, -1], P[0, -2:0:-1]]); q = rim.copy(); q[:, 1] = back
        return outward(tidy(*join((grid(P)[0], grid(P)[1]), (grid(Q[::nu - 1, ::nv - 1])[0], grid(Q[::nu - 1, ::nv - 1])[1][:, ::-1]), (lambda m: (m[0], m[1][:, ::-1]))(grid(np.stack([rim, q], 1), wrap_u=True)))))
    hi = slab(np.stack([X, Y, Z], -1), .2)
    # the light one: a slab whose front is made of three strips, so little off the plane that it all shades as one
    xs = np.array([-1.5, -.55, .5, 1.5]); L, M = np.meshgrid(xs, [0, 1.1, 2.4], indexing='ij'); lo = slab(np.stack([L, -.009 + 0 * L, M], -1), .2)
    return {'Bricks': (hi, lo, None)}, 2048, 'auto', {'sharp': 95}
def sign():
    f = lambda X, Y, Z: np.minimum(s_box(X, Y, Z, (0, 0, .1), (.3, .0015, .2), .0005), np.minimum(np.minimum(*[np.abs(np.abs(s_box(X, Y, Z, (0, 0, .1), (w, 1, h), .01)) - 0) - .0015 + 100 * (np.abs(Y) > .0018) for w, h in ((.27, .17), (.2, .1))]), np.minimum(np.abs(np.sqrt((X) ** 2 + (Z - .1) ** 2) - .03), 1) - .003 + 100 * (np.abs(Y + .0008) > .0010)))
    x = np.linspace(-.15, .15, 900); z = np.linspace(0, .2, 600); X, Z = np.meshgrid(x, z, indexing='ij'); q = np.maximum(np.abs(X) - .135, np.abs(Z - .1) - .085); st = lambda d, w: np.clip((w - np.abs(d)) / .0008 + .5, 0, 1)
    front = .0007 * st(q, .002) + .0009 * st(np.hypot(X, Z - .1) - .035, .006) + .0009 * st(np.maximum(np.abs(X) - .004, np.abs(Z - .1) - .02), .0015); back = .0007 * st(np.maximum(np.abs(X) - .11, np.abs(Z - .1) - .06), .003) + .0009 * st(np.abs(X - Z + .1) - .02, .004) * (q < -.01)
    A = np.stack([X, -.00075 - front, Z], -1); B = np.stack([X, .00075 + back, Z], -1); rim = lambda P: np.concatenate([P[:, 0], P[-1, 1:], P[-2::-1, -1], P[0, -2:0:-1]])
    hi = outward(tidy(*join(grid(A), (grid(B)[0], grid(B)[1][:, ::-1]), (lambda m: (m[0], m[1][:, ::-1]))(grid(np.stack([rim(A), rim(B)], 1), wrap_u=True))))); lo = box((.3, .0018, .2), (0, 0, .1)); uv = np.zeros((len(lo[1]), 3, 2)); n = norm(np.cross(lo[0][lo[1][:, 1]] - lo[0][lo[1][:, 0]], lo[0][lo[1][:, 2]] - lo[0][lo[1][:, 0]]))
    # its own places, a pixel of 1024 between the pieces
    for i, (t, m) in enumerate(zip(lo[1], n)):
        p = lo[0][t]; k = 3.0; g = 1 / 1024
        if abs(m[1]) > .5: q = np.stack([(p[:, 0] * -np.sign(m[1]) + .15) * k + .05, p[:, 2] * k * .75 + (.02 if m[1] < 0 else .02 + .45 + g)], 1)
        elif abs(m[2]) > .5: q = np.stack([(p[:, 0] + .15) * k + .05, (p[:, 1] * np.sign(m[2]) + .0009) * k + .94 + (.02 if m[2] > 0 else 0)], 1)
        else: q = np.stack([(p[:, 1] * np.sign(m[0]) + .0009) * k + .02 + (.96 - .02 if m[0] > 0 else 0), p[:, 2] * k * .75 + .02], 1)
        uv[i] = q
    return {'Sign': (hi, lo, uv)}, 1024, 'keep'
def panel():
    hi = [nets(lambda X, Y, Z: s_box(X, Y, Z, (0, 0, .2), (.6, .03, .4), .004), (-.31, -.02, -.01), (.31, .02, .41), 420)]
    for x in np.linspace(-.27, .27, 7):
        for z in (.03, .37): hi.append(move(lathe([(.011, -.004), (.011, .004), (.009, .006)], 6), (x, -.015, z), FACE['Y'])); hi.append(dome(.006, .008, (x, -.015, z), FACE['Y'], 18))
    for z in np.linspace(.12, .28, 9): hi.append(move(box((.2, .02, .006), cut=(1, 1, 1)), (-.12, -.017, z), rot('x', 35)))
    hi.append(move(lathe(fine([(.07, -.005), (.07, .008), (.066, .010), (.058, .010), (.055, .004), (.0, .004)], .002), 200, shut=True), (.14, -.015, .2), FACE['Y'])); hi.append(move(tube([(-.02, 0, 0), (.2, 0, 0)], .006, 24), (-.0, -.018, .09)))
    return {'Panel': (join(*hi), box((.6, .03, .4), (0, 0, .2)), None)}, 1024, 'auto'
def gear():
    n = 24
    def out(m, fillet):
        a = np.linspace(0, 1, m, endpoint=False); k = a * n % 1; r = np.interp(k, [0, .12, .22, .48, .58, .7, 1], [.088, .088, .104, .104, .088, .088, .088]); return a * 2 * np.pi, r
    a, r = out(n * 7 * 12, 0); lo_a = np.sort(np.concatenate([(np.arange(n) + k) / n for k in (.12, .22, .48, .58)])) * 2 * np.pi; lo_r = np.tile([.088, .104, .104, .088], n)
    def gearing(a, r, prof):
        p = np.asarray(prof, float); P = np.stack([np.stack([(r + d) * np.cos(a), (r + d) * np.sin(a), z + 0 * a], -1) for d, z in p], 1); c0 = P[:, :1].copy(); c0[..., :2] *= .25 / 1; c1 = P[:, -1:].copy(); c1[..., :2] *= .25
        return outward(tidy(*grid(np.concatenate([c0, P, c1], 1), wrap_u=True, wrap_v=True)))
    e = [(-.003, 0), (-.0009, .0009), (0, .003), (0, .006), (0, .012), (0, .017), (-.0009, .0191), (-.003, .02)]; hub = [(.030, -.006), (.030, .026)]
    hh = lathe(fine([(.028, -.006), (.030, -.004), (.030, .024), (.028, .026)], .002), 160); keys = [dome(.0045, .003, (.055 * np.cos(t), .055 * np.sin(t), .02), None, 24) for t in np.arange(6) * np.pi / 3]
    return {'Gear': (join(gearing(a, r, e), *keys), gearing(lo_a, lo_r, [(0, 0), (0, .02)]), None), 'Hub': (hh, lathe(hub, 12), None)}, 2048, 'auto'
def shield():
    F = lambda r: .09 * (1 - (r / .3) ** 2); r = np.linspace(0, .3, 420); hf = lathe([(q, F(q) - 0) for q in r[::-1]] [0:0] or [(.3, -.012)] + [(q, F(q)) for q in r[::-1]], 1200, None)
    v = hf[0]; R = np.hypot(v[:, 0], v[:, 1]); up = v[:, 2] > -.0119; bl = .0025 * np.clip(1.5 - np.abs(((np.arctan2(v[:, 1], v[:, 0]) * 8 / 2 / np.pi) % 1) - .5) * R * 60, 0, 1); v[:, 2] += np.where(up, -.002 * np.exp(-((v[:, 0] % .06 - .03) / .0015) ** 2) + 0 * bl, 0)
    hf = (v, hf[1]); q = np.linspace(.3, 0, 6)[:-1]; lf = lathe([(.3, -.012)] + [(x, F(x) + .0005) for x in q] + [(0, F(0))], 16)
    hb = lathe(fine([(.075, F(.075) - .01), (.075, F(.075) + .004), (.062, F(.06) + .006), (.055, F(.05) + .012), (.04, F(.04) + .032), (.02, F(.02) + .042), (0, F(0) + .045)], .0015), 240); hb = join(hb, *[dome(.004, .003, (.068 * np.cos(t), .068 * np.sin(t), F(.068) + .004), None, 16) for t in np.arange(8) * np.pi / 4]); lb = lathe([(.076, F(.075) - .01), (.075, F(.075) + .005), (.056, F(.05) + .012), (.036, F(.036) + .034), (0, F(0) + .046)], 12)
    p = [(.296, -.016), (.306, -.016), (.309, -.012), (.309, .006), (.306, .010), (.288, .014), (.286, .008)]; hr = join(ring(fine(p + p[:1], .0015)[:-1], 720), *[dome(.005, .0035, (.297 * np.cos(t), .297 * np.sin(t), .0125), None, 16) for t in np.arange(32) * np.pi / 16]); lr = ring([(.296, -.016), (.309, -.016), (.309, .010), (.287, .014)], 16)
    return {'Face': (hf, lf, None), 'Boss': (hb, lb, None), 'Rim': (hr, lr, None)}, 2048, 'auto'
def grip():
    h = lathe(fine([(.014, 0), (.0155, .0015), (.0155, .1085), (.014, .11)], .00022), 720, lambda A, r, z: .00020 * (np.abs(np.sin(A * 40 + z * 2600)) * np.abs(np.sin(A * 40 - z * 2600)) - .35) * (z > .003) * (z < .107))
    return {'Grip': (h, lathe([(.0155, 0), (.0155, .11)], 10), None)}, 1024, 'auto'
def column():
    h = lathe(fine([(.36, 0), (.36, .08), (.33, .10), (.345, .13), (.33, .16), (.30, .18), (.27, 2.8), (.30, 2.83), (.31, 2.86), (.30, 2.89), (.36, 2.95), (.36, 3.0)], .008), 1000, lambda A, r, z: -.034 * np.sqrt(np.clip(1 - ((((A * 20 / 2 / np.pi) % 1) - .5) / .42) ** 2, 0, 1)) * np.clip((z - .24) / .05, 0, 1) * np.clip((2.74 - z) / .05, 0, 1))
    return {'Column': (h, lathe([(.36, 0), (.36, .09), (.30, .18), (.27, 2.8), (.31, 2.86), (.36, 2.95), (.36, 3.0)], 12), None)}, 2048, 'auto'
def roof():
    hi = []; r = np.random.default_rng(3)
    for j in range(12):
        for i in range(14):
            w = .145 * r.uniform(.9, 1.02); s = box((w, .30, .012), cut=(6, 10, 1)); v = s[0]; v = v + np.stack([0 * v[:, 0], 0 * v[:, 0], .004 * fbm(v, .08, 3, .5, i * 31 + j)], 1); hi.append(move((v, s[1]), (-.95 + .15 * (i + .5 * (j % 2)), -.85 + .16 * j, .020 + r.uniform(0, .004)), rot('x', -4.5) @ rot('z', r.uniform(-2, 2))))
    h = join(*hi); R = rot('x', 35); lo = box((2.22, 2.08, .03), (0, .03, .015), cut=(3, 3, 1)); return {'Shingles': (move(h, (0, 0, 1), R), move(lo, (0, 0, 1), R), None)}, 2048, 'auto'
def mask():
    def f(X, Y, Z, k=1):
        d = np.sqrt((X / .078) ** 2 + (Y / .085) ** 2 + ((Z - .13) / .115) ** 2) * .08 - .08
        d = smin(d, s_cap(X, Y, Z, (0, -.082, .155), (0, -.103, .115), .009), .014)
        for s in (-1, 1): d = -smin(-d, s_cap(X, Y, Z, (s * .031, -.092, .147), (s * .033, -.090, .145), .0165) * 1., .006); d = smin(d, np.sqrt((X - s * .031) ** 2 + (Y + .064) ** 2 + (Z - .146) ** 2) - .0125, .001)
        m = s_cap(X, Y, Z, (-.024, -.079, .078), (.024, -.079, .078), .0045); d = -smin(-d, m, .003)
        if k: d = d + .0006 * np.sin(X * 260 + 4 * np.sin(Z * 90)) * np.sin(Z * 330) + .0012 * np.exp(-((Z - .195 - .01 * np.sin(X * 60)) / .0014) ** 2) * (Y < 0)
        return d
    b = ((-.09, -.12, 0), (.09, .1, .26)); return {'Face': (nets(f, *b, 280), nets(lambda X, Y, Z: f(X, Y, Z, 0), *b, 30), None)}, 1024, 'auto'
def cup():
    o = [(0, 0), (.030, 0), (.034, .003), (.040, .05), (.042, .095)]; i = [(.039, .095), (.037, .05), (.031, .006), (0, .004)]
    h = tidy(*lathe(fine(o + [(.0412, .0965), (.0398, .0965)] + i, .0009), 640, lambda A, r, z: .0008 * np.clip(1.5 - np.abs(np.abs(z - .06 - .006 * np.sin(A * 9)) - .008) / .0006, 0, 1) * (r > .0385) * (z > .04) * (z < .08) + .00025 * np.sin(z * 2200) * (r < .0385) * (z > .008) * (z < .09), shut=False)); l = tidy(*lathe(o + i, 14, shut=False))
    t = np.linspace(-1.45, 1.45, 90); P = lambda t: np.stack([.040 + .024 * np.cos(t), 0 * t, .050 + .028 * np.sin(t)], 1); hh = tube(P(t), .0048, 60, shape=lambda i, q: 1 - .22 * np.exp(-((np.cos(q)) / .18) ** 2)); lh = tube(P(np.linspace(-1.45, 1.45, 7)), .0050, 6)
    return {'Cup': (h, l, None), 'Handle': (hh, lh, None)}, 1024, 'auto'
def book():
    c = lambda X, Y, Z: np.minimum(np.minimum(s_box(X, Y, Z, (0, 0, .002), (.16, .24, .004), .0015), s_box(X, Y, Z, (0, 0, .040), (.16, .24, .004), .0015)), np.maximum(np.hypot(X + .066, (Z - .021) * .9) - .021, np.maximum(X + .070, np.maximum(np.abs(Y) - .12, .0165 - np.hypot(X + .066, (Z - .021)))))) - .0008 * (np.abs(np.maximum(np.abs(X) - .06, np.abs(Y) - .1)) < .002) * (np.abs(Z - .021) > .02)
    hc = nets(c, (-.095, -.125, -.004), (.085, .125, .046), 460)
    y = [-1, 1]; z = np.linspace(.004, .038, 1200); saw = np.abs(((z / .00017) % 1) * 2 - 1) * .00012; q = np.linspace(-1, 1, 60); rim = np.concatenate([np.stack([q * 0 + .074, q * .115], 1), np.stack([-q * .074, q * 0 + .115], 1), np.stack([q * 0 - .074, -q * .115], 1), np.stack([q * .074, q * 0 - .115], 1)]); P = rim[:, None] * (1 - saw[None, :, None] * 12); hp = grid(np.concatenate([P, np.broadcast_to(z[None, :, None], P.shape[:2] + (1,))], -1), wrap_u=True)
    top = lambda zz, f: (np.array([[-.074, -.115, zz], [.074, -.115, zz], [.074, .115, zz], [-.074, .115, zz]]), np.array([[0, 1, 2], [0, 2, 3]])[:, ::f]); hp = join(hp, top(.004, -1), top(.038, 1)); lp = box((.148, .23, .034), (0, 0, .021))
    s = [(-.066 - .021 * np.sin(t), .021 - .0225 * np.cos(t)) for t in np.linspace(.0, np.pi, 5)]; out = [(.08, 0)] + [(-.066, 0)] + [(a, b) for a, b in s[1:-1]] + [(-.066, .042), (.08, .042), (.08, .038), (-.066, .038), (-.0825, .021), (-.066, .004), (.08, .004)]; O = np.array(out); n = len(O)
    side = grid(np.stack([np.concatenate([O[:, :1], np.full((n, 1), yy), O[:, 1:]], 1) for yy in (-.12, .12)], 1), wrap_u=True); idx = [(0, 1, 10), (0, 10, 11), (1, 2, 10), (2, 3, 9), (2, 9, 10), (3, 4, 9), (4, 8, 9), (4, 5, 8), (5, 6, 7), (5, 7, 8)]; idx = np.array([t for t in idx if max(t) < n]) 
    V = np.concatenate([np.concatenate([O[:, :1], np.full((n, 1), yy), O[:, 1:]], 1) for yy in (-.12, .12)]); lc = outward(tidy(*join(side, (V, np.concatenate([idx[:, ::-1], idx + n]))))); 
    # its own places: the cover in eight pieces by the way it faces, the pages in a corner far too small
    def flat(m, k, at, wide):
        uv = np.zeros((len(m[1]), 3, 2)); a = m[0][m[1]]; nn = norm(np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0])); kind = np.argmax(np.abs(nn), 1) * 2 + (nn[np.arange(len(nn)), np.argmax(np.abs(nn), 1)] > 0); x0 = np.array(at, float); low = 0
        inn = np.abs(a.mean(1)[:, 2] - .021) < .0195; kind = kind + 6 * (inn & (kind != 2) & (kind != 3))
        for g in np.unique(kind):
            t = np.where(kind == g)[0]; ax = (g % 6) // 2; i, j = (ax + 1) % 3, (ax + 2) % 3; p = a[t][..., [i, j]] * [1 if g % 2 else -1, 1]
            if np.ptp(p[..., 0]) < np.ptp(p[..., 1]): p = p[..., ::-1] * [-1, 1]
            p = p - p.reshape(-1, 2).min(0); w = p.reshape(-1, 2).max(0) * k
            if x0[0] + w[0] > at[0] + wide: x0 = np.array([at[0], x0[1] + low + .012]); low = 0
            uv[t] = p * k + x0; x0[0] += w[0] + .012; low = max(low, w[1])
        return uv
    return {'Cover': (hc, lc, flat(lc, 1.30, (.01, .02), .97)), 'Pages': (hp, lp, flat(lp, .16, (.86, .88), .12))}, 1024, 'keep'
def rock():
    a, b = np.linspace(0, np.pi, 420), np.arange(840) / 840 * 2 * np.pi; A, B = np.meshgrid(a, b, indexing='ij'); d = np.stack([np.sin(A) * np.cos(B), np.sin(A) * np.sin(B), np.cos(A)], -1); r = .5 + .16 * fbm(d, 2.2, 6, .40, 5) - .03 * np.abs(fbm(d, .9, 4, .45, 9)); hi = outward(tidy(*grid(d * r[..., None] * [1.2, 1, .8] + [0, 0, .4], wrap_v=True)))
    a, b = np.linspace(0, np.pi, 8), np.arange(12) / 12 * 2 * np.pi; A, B = np.meshgrid(a, b, indexing='ij'); d = np.stack([np.sin(A) * np.cos(B), np.sin(A) * np.sin(B), np.cos(A)], -1); r = .5 + .16 * fbm(d, 2.2, 2, .4, 5); lo = outward(tidy(*grid(d * r[..., None] * [1.2, 1, .8] + [0, 0, .4], wrap_v=True))); return {'Rock': (hi, lo, None)}, 1024, 'auto'
def pipes():
    t = np.linspace(0, 1, 900); A = lambda t: np.stack([.3 * t, 0 * t, .1 + .05 * np.sin(t * 3.1)], 1); B = lambda t: np.stack([.3 * t, .031 + 0 * t, .1 + .05 * np.sin(t * 3.1) + .002], 1)
    s = np.linspace(0, 1, 13); return {'Hose': (tube(A(t), .015, 80, shape=lambda i, q: 1 - .1 * np.abs(np.sin(i * 140)) + 0 * q), tube(A(s), .0148, 10), None), 'Pipe': (join(tube(B(t), .013, 80), *[tube(B(np.linspace(x, x + .02, 5)), .0145, 60) for x in (.1, .5, .9)]), tube(B(s), .0133, 10), None)}, 1024, 'auto'
def plate():
    def top(u, v, fine):
        X = .17 * u * (1 - .12 * v ** 2); Z = .22 * v; Y = -.10 * np.sqrt(np.clip(1 - .75 * u ** 2, 0, 1)) - .02 * np.cos(v * 1.4)
        if fine: k = np.abs(X); Y = Y - .003 * np.clip(1.5 - np.abs(np.hypot(k - .07, Z - .05) - .035) / .002, 0, 1) - .0025 * np.clip(1.5 - np.abs(np.abs(u) - .93) / .012, 0, 1) - .0022 * np.clip(1.5 - np.abs(Z + .03 - .8 * k) / .002, 0, 1) * (k > .012)
        return np.stack([X, Y, Z], -1)
    def two(nu, nv, fine):
        U, V = np.meshgrid(np.linspace(-1, 1, nu), np.linspace(-1, 1, nv), indexing='ij'); P = top(U, V, fine); Q = top(U, V, False) + [0, .006, 0]; rim = lambda P: np.concatenate([P[:, 0], P[-1, 1:], P[-2::-1, -1], P[0, -2:0:-1]])
        return P, Q, U, V, join(grid(P), (grid(Q)[0], grid(Q)[1][:, ::-1]), (lambda m: (m[0], m[1][:, ::-1]))(grid(np.stack([rim(P), rim(Q)], 1), wrap_u=True)))
    hi = outward(tidy(*two(900, 900, True)[4])); nu, nv = 13, 9; P, Q, U, V, m = two(nu, nv, False); nf = (nu - 1) * (nv - 1) * 2; q = np.stack([U, V], -1).reshape(-1, 2); uv = np.zeros((len(m[1]), 3, 2)); f = m[1][:nf]; uv[:nf] = np.stack([np.abs(q[f][..., 0]) * .48 + .01, q[f][..., 1] * .48 + .5], -1); g = m[1][nf:2 * nf] - nu * nv
    uv[nf:2 * nf] = np.stack([q[g][..., 0] * .22 + .75, q[g][..., 1] * .22 + .26], -1); k = m[1][2 * nf:] - 2 * nu * nv; n = 2 * (nu + nv) - 4; h = k // 2; h = np.where(h.max(1, keepdims=True) - h > n // 2, h + n, h) if False else h; w = (h.max(1) - h.min(1)) > n // 2; h[w] = np.where(h[w] < n // 2, h[w] + n, h[w]); uv[2 * nf:] = np.stack([.52 + h / n * .46, .52 + (k % 2) * .008], -1); m = (m[0], np.asarray(m[1]))
    a = m[0][m[1]]; vol = np.einsum('ij,ij->i', a[:, 0], np.cross(a[:, 1], a[:, 2])).sum()
    if vol < 0: m = (m[0], m[1][:, ::-1]); uv = uv[:, ::-1]
    return {'Plate': (hi, m, uv)}, 1024, 'keep'
PAIRS = dict(crate=crate, barrel=barrel, hand=hand, sword=sword, jack=jack, rope=rope, wall=wall, sign=sign, panel=panel, gear=gear, shield=shield, grip=grip, column=column, roof=roof, mask=mask, cup=cup, book=book, rock=rock, pipes=pipes, plate=plate)

def corner_normals(V, F, sharp=50.):
    "by corner: all faces round the point that turn by less than `sharp`, by their angle there"
    a = V[F]; n = norm(np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0])); K = np.unique(np.round(V / 1e-6).astype(np.int64), axis=0, return_inverse=True)[1].ravel()[F]; out = np.zeros((len(F), 3, 3)); by = {}
    ang = np.stack([np.arccos(np.clip(np.einsum('ij,ij->i', norm(a[:, (k + 1) % 3] - a[:, k]), norm(a[:, (k + 2) % 3] - a[:, k])), -1, 1)) for k in range(3)], 1)
    for f in range(len(F)):
        for k in range(3): by.setdefault(K[f, k], []).append((f, ang[f, k]))
    c = np.cos(np.radians(sharp))
    for f in range(len(F)):
        for k in range(3): out[f, k] = norm(sum(n[g] * w for g, w in by[K[f, k]] if n[f] @ n[g] >= c))
    return out
def write_glb(path, parts):
    "parts: name, V, F, normals by corner, uv by corner or None; y up in the file"
    bins, views, acc, meshes, nodes, mats = b'', [], [], [], [], []
    def put(a, kind, comp, target):
        nonlocal bins; bins += b'\0' * (-len(bins) % 4); views.append(dict(buffer=0, byteOffset=len(bins), byteLength=a.nbytes, target=target)); acc.append(dict(bufferView=len(views) - 1, componentType=comp, count=len(a), type=kind)); bins += a.tobytes()
        if kind == 'VEC3' and comp == 5126: acc[-1].update(min=a.min(0).tolist(), max=a.max(0).tolist())
        return len(acc) - 1
    Y = lambda p: np.stack([p[..., 0], p[..., 2], -p[..., 1]], -1)
    for name, V, F, N, U in parts:
        rows = np.concatenate([Y(V[F]).reshape(-1, 3), Y(N).reshape(-1, 3), (np.stack([U[..., 0], 1 - U[..., 1]], -1) if U is not None else np.zeros(F.shape + (2,))).reshape(-1, 2)], 1).astype('<f4'); r, inv = np.unique(rows, axis=0, return_inverse=True); at = dict(POSITION=put(r[:, :3], 'VEC3', 5126, 34962), NORMAL=put(r[:, 3:6], 'VEC3', 5126, 34962))
        if U is not None: at['TEXCOORD_0'] = put(r[:, 6:8], 'VEC2', 5126, 34962)
        meshes.append(dict(name=name, primitives=[dict(attributes=at, indices=put(inv.ravel().astype('<u4'), 'SCALAR', 5125, 34963), material=len(mats))])); mats.append(dict(name=name, pbrMetallicRoughness=dict(baseColorFactor=[.6, .6, .6, 1], metallicFactor=0, roughnessFactor=.6))); nodes.append(dict(mesh=len(nodes), name=name))
    js = json.dumps(dict(asset=dict(version='2.0', generator='pairs.py'), scene=0, scenes=[dict(nodes=list(range(len(nodes))))], nodes=nodes, meshes=meshes, materials=mats, buffers=[dict(byteLength=len(bins))], bufferViews=views, accessors=acc)).encode(); js += b' ' * (-len(js) % 4); bins += b'\0' * (-len(bins) % 4)
    open(path, 'wb').write(struct.pack('<4sII', b'glTF', 2, 28 + len(js) + len(bins)) + struct.pack('<I4s', len(js), b'JSON') + js + struct.pack('<I4s', len(bins), b'BIN\0') + bins)
def recipe(name, parts, size, uv, more):
    S = 'SM_' + name.capitalize(); o = ['a = Asset("%s")' % S] + ['a.add(solid.file("%s/low.glb", only="%s"), "%s")' % (name, p, p) for p in parts]
    mats = ', '.join('"%s": tex.layer(color="grey", rough=.6, metal=0)' % p for p in parts); high = ', '.join('(solid.file("%s/high_%s.npz"), "%s")' % (name, p, p) for p in parts)
    return '\n'.join(o + ['a.texture({%s}, high=[%s], size=%d, grain=0%s).done(sharp=%g)' % (mats, high, size, ', uv="keep"' if uv == 'keep' else '', more.get('sharp', 50))]) + '\n'
if __name__ == '__main__':
    to = sys.argv[1]
    for name in sys.argv[2:] or PAIRS:
        got = PAIRS[name](); parts, size, uv = got[:3]; more = got[3] if len(got) > 3 else {}; os.makedirs(os.path.join(to, name), exist_ok=True); low = []; line = []
        for p, (hi, lo, U) in parts.items():
            np.savez(os.path.join(to, name, 'high_%s.npz' % p), v=hi[0].astype(np.float32), f=hi[1].astype(np.int32)); low.append((p, lo[0], lo[1], corner_normals(*lo, more.get('sharp', 50)), U)); line.append('%s %d on %d' % (p, len(hi[1]), len(lo[1])))
        write_glb(os.path.join(to, name, 'low.glb'), low); open(os.path.join(to, name + '.star'), 'w').write(recipe(name, parts, size, uv, more)); json.dump(dict(parts=list(parts), size=size, uv=uv), open(os.path.join(to, name, 'pair.json'), 'w')); print(name, '; '.join(line), flush=True)

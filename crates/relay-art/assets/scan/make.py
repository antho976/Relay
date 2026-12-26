#!/usr/bin/env python3
"""Makes head.bin, the scanned heads people are made from, out of ICT-FaceKit's light model (MIT, see LICENSE).

  python3 -I make.py <FaceXModel folder> <the cage, see tests/heads.rs: the_cage_for_make_py> <out: head.bin>

What it does: the left half of the head, made even with the right; cut off at the neck where our bodies begin; turned to our axes
(x to its left, y to its back, z up, centimetres, the eye's middle at 3.1, -7.2, 0); its first MODES shapes of identity, the
expressions a face makes here, its teeth, gums and tongue; and for each point where it is on the usual head of `head.cage`,
which is what paint, hair and brows go by. Also, for each slider of a face, which way the scans go for it.
Needs numpy. Takes a minute. Look at what it says at the end."""
import sys, struct
import numpy as np

SRC, CAGE, OUT = sys.argv[1:4]
MODES = 60
def verts(name):
    return np.array([l.split()[1:4] for l in open(f'{SRC}/{name}.obj') if l.startswith('v ')], dtype=np.float64)
n = verts('generic_neutral_mesh')
F = [[int(t.split('/')[0]) - 1 for t in l.split()[1:]] for l in open(f'{SRC}/generic_neutral_mesh.obj') if l.startswith('f ')]
F = np.array([f if len(f) == 4 else f + f[-1:] for f in F])  # the skin has faces of four sides alone

# ---- our axes; the ball's middle
ball = np.arange(21451, 23021)
back = ball[n[ball][:, 2] < 8.6]  # without the clear front
def sphere(p):
    x = np.linalg.lstsq(np.c_[2 * p, np.ones(len(p))], (p ** 2).sum(1), rcond=None)[0]
    return x[:3], np.sqrt(x[3] + x[:3] @ x[:3])
EYE, R = sphere(n[back])
to = lambda p: np.stack([p[:, 0], -(p[:, 2] - EYE[2]) - 7.2, p[:, 1] - EYE[1]], 1)
turn = lambda d: np.stack([d[:, 0], -d[:, 2], d[:, 1]], 1)

# ---- each point's twin on the other side
def near(q, p):
    out = np.empty(len(q), int)
    for k in range(0, len(q), 400): out[k:k + 400] = ((q[k:k + 400, None] - p[None]) ** 2).sum(2).argmin(1)
    return out
twin = np.empty(len(n), int)
for a, b in [(0, 11248), (11248, 13294), (13294, 14062), (14062, 17039), (17039, 21451), (21451, 24591)]:
    twin[a:b] = a + near(n[a:b] * [-1, 1, 1], n[a:b])
M = 24591
even = lambda d: (d[:M] + (d[twin[:M]] * [-1, 1, 1])) / 2
P = to(even(n))
ids = np.stack([turn(even(verts(f'identity{i:03d}') - n)) for i in range(MODES)])
mid = np.abs(P[:, 0]) < 1e-3
P[mid, 0] = 0

# ---- the shapes a face makes here, out of the scans' own
def ex(**k):
    d = np.zeros((M, 3))
    for name, by in k.items():
        for s in (['_L', '_R'] if name not in ('jawOpen', 'mouthFunnel', 'mouthPucker', 'mouthShrugLower', 'mouthShrugUpper', 'mouthClose', 'mouthRollLower', 'mouthRollUpper') else ['']): d += by * turn((verts(name + s) - n)[:M])
    return (d + d[twin[:M]] * [-1, 1, 1]) / 2
shapes = {
    'blink': ex(eyeBlink=1.),
    'smile': ex(mouthSmile=.85, cheekSquint=.45, mouthDimple=.25, eyeSquint=.15),
    'frown': ex(mouthFrown=1., mouthShrugLower=.45),
    'jaw_open': ex(jawOpen=.7),
    'pucker': ex(mouthPucker=1.),
    'brow_up': ex(browInnerUp=.9, browOuterUp=.9),
    'brow_down': ex(browDown=1.),
    'squint': ex(eyeSquint=.8, cheekSquint=.6),
    'sneer': ex(noseSneer=1., mouthUpperUp=.45),
}

# ---- which points and faces: the skin, the mouth's inside, and the eyes' sockets a little way in behind the lids
def edges(f):
    e = np.concatenate([np.stack([f[:, i], f[:, (i + 1) % 4]], 1) for i in range(4)]); e.sort(1)
    return np.unique(e, axis=0, return_counts=True)
def rings(start, faces, most=60):
    r = np.full(M, 999); r[start] = 0
    e, _ = edges(faces)
    for k in range(1, most):
        a, b = r[e[:, 0]], r[e[:, 1]]
        r[e[:, 1][(a == k - 1) & (b > k)]] = k; r[e[:, 0][(b == k - 1) & (a > k)]] = k
    return r
F = F[(F < M).all(1)]
skin = F[(F < 11248).all(1)]
e, c = edges(skin)
rim = np.unique(e[c == 1])
p = n[rim]
lips0 = rim[(p[:, 2] > 9.7) & (np.abs(p[:, 0]) < 2.35) & (p[:, 1] < -2.8)]; lid0 = rim[(p[:, 0] > 0) & (p[:, 1] > 2.8)]
assert len(lips0) == 74 and len(lid0) == 42
rmouth, rlid = rings(lips0, skin), rings(lid0, skin)
bag = F[((F >= 11248) & (F < 13294)).any(1)]
rbag = rings(lips0, bag)
sock = F[((F >= 13294) & (F < 14062)).any(1)]
rsock = rings(np.unique(np.r_[lid0, twin[lid0]]), sock)
sock = sock[(rsock[sock] <= 3).all(1)]
face = np.concatenate([skin, bag, sock])
face = face[(P[face][:, :, 0] >= 0).all(1)]

# ---- cut at the neck, where the cage of our heads ends: points near the cut are brought to it, faces across it are cut
low = lambda p: p[:, 2] - (-16.5 + .85 * np.clip((p[:, 1] + 3.9) / 10, 0, 1))
s = low(P)
e, _ = edges(face)
short = np.full(M, 9.)
np.minimum.at(short, e.ravel(), np.repeat(np.abs(s[e[:, 0]] - s[e[:, 1]]), 2))
for k in np.where((np.abs(s) < 0.42 * np.minimum(short, 1.)) & (P[:, 2] < -10))[0]: P[k, 2] -= s[k]; s[k] = 0
own, cut, faces = {}, {}, []   # a point is one of theirs, or a share of two
pts = []
def pt(a, b=None, t=0.):
    key = a if b is None else (min(a, b), max(a, b))
    if key not in own: own[key] = len(pts); pts.append((a, a if b is None else b, t))
    return own[key]
for f in face:
    v = s[f]
    if (v < -1e-9).all() or (v <= 1e-9).all(): continue
    if (v >= -1e-9).all(): faces.append([pt(x) for x in f]); continue
    out = []
    for i in range(4):
        a, b = f[i], f[(i + 1) % 4]; va, vb = s[a], s[b]
        if va >= -1e-9: out.append(pt(a))
        if (va > 1e-9 and vb < -1e-9) or (va < -1e-9 and vb > 1e-9):
            if a > b: a, b, va, vb = b, a, vb, va
            out.append(pt(a, b, va / (va - vb)))
    out = [x for i, x in enumerate(out) if x != out[i - 1]]
    if len(out) > 2: faces.append(out)
A, B, T = np.array([p[0] for p in pts]), np.array([p[1] for p in pts]), np.array([p[2] for p in pts])[:, None]
take = lambda d: d[A] * (1 - T) + d[B] * T
near_of = np.where(T[:, 0] < .5, A, B)
Q = take(P)
at_rim = np.abs(low(Q)) < 1e-6
# The row over the rim keeps off it: a sliver there folds over when the neck is laid on a body.
l = low(Q); near = ~at_rim & (l < .45) & (Q[:, 2] < -10); Q[near, 2] += .45 - l[near]
N = len(Q)
print(f'{N} points, {len(faces)} faces ({sum(len(f) != 4 for f in faces)} not of four sides), {at_rim.sum()} on the neck\'s rim')

# ---- what each point is: which loop of the lids, the lips, the mouth's inside
RL, RM = rlid[near_of], rmouth[near_of]
# Which lip: told outward along the loops from the one whose corner is plain.
e = np.unique(np.sort(np.array([[f[i], f[(i + 1) % len(f)]] for f in faces for i in range(len(f))]), 1), axis=0)
corner_z = lambda k: Q[RM == k][Q[RM == k][:, 0].argmax()]
upper = np.zeros(N)
on = RM == 14
upper[on] = np.where(Q[on][:, 2] >= corner_z(14)[2] - 1e-6, 1, -1)
for k in list(range(13, -1, -1)) + list(range(15, 26)):
    was = k + 1 if k < 14 else k - 1
    for i in np.where(RM == k)[0]:
        near_by = np.r_[e[e[:, 0] == i][:, 1], e[e[:, 1] == i][:, 0]]
        v = upper[near_by[RM[near_by] == was]]
        upper[i] = (np.sign(v.sum()) if len(v) and v.sum() else 0) or (1 if Q[i, 2] > -7.05 else -1)
bagged = near_of >= 11248
is_bag = (near_of >= 11248) & (near_of < 13294)
is_sock = (near_of >= 13294)
inside = rbag[near_of]
# In the mouth's own box what is over the line goes with the skull.
upper[is_bag] = np.where(Q[is_bag][:, 2] > -7.0, 1, -1)
lip = np.full(N, 3.)
m = (RM < 40) & ~is_bag & ~is_sock
up, dn = m & (upper > 0), m & (upper <= 0)
def beyond(k0, sel):   # how far a point is past the edge of the red, by the loops' own spacing
    edge = Q[(RM == k0) & sel]
    return np.array([np.sqrt(((q - edge) ** 2).sum(1)).min() for q in Q])
bu, bd = beyond(14, up), beyond(12, dn)
lip[up] = np.where(RM[up] <= 14, np.maximum((RM[up] - 7) / 7, 0), np.minimum(1 + 1.4 * bu[up], 3))
lip[dn] = np.where(RM[dn] <= 12, np.maximum((RM[dn] - 6) / 6, 0), np.minimum(1 + 1.4 * bd[dn], 3))
lip[is_bag] = -.5
lid = np.interp(RL, [0, 1, 2, 4, 5, 7.5, 10, 13, 16], [-.3, -.1, 0, .33, .5, 1., 1.6, 2.4, 3.])
lid[is_sock] = -.3; lid[is_bag] = 3

# ---- where it is on the usual head of the cage
cage = {'v': {}, 's': [], 't': [], 'b': [], 'd': {}}
for l in open(CAGE):
    k, *x = l.split()
    if k == 'v': cage['v'][x[0]] = np.array(x[1:], float)
    elif k == 'd': cage['d'][x[0]] = np.array(x[1:], np.float32).reshape(-1, 3)
    else: cage[k].append([float(a) for a in x])
S = np.array(cage['s']); CT = np.array(cage['t'], int); CV = cage['v']
CP, CO = S[:, :3], S[:, 3:]
used = np.unique(CT)
CN = np.zeros_like(CP)
fn = np.cross(CP[CT[:, 1]] - CP[CT[:, 0]], CP[CT[:, 2]] - CP[CT[:, 0]])
for k in range(3): np.add.at(CN, CT[:, k], fn)
CN /= np.maximum(np.linalg.norm(CN, axis=1, keepdims=True), 1e-12)
def normals(q):
    N_ = np.zeros_like(q)
    for f in faces:
        a = np.cross(q[f[1]] - q[f[0]], q[f[2]] - q[f[0]]); N_[f] += a
        if len(f) > 3: N_[f] += np.cross(q[f[2]] - q[f[0]], q[f[3]] - q[f[0]])
    return N_ / np.maximum(np.linalg.norm(N_, axis=1, keepdims=True), 1e-12)
pairs = []
def along(line, k):   # k places evenly along a line of points
    line = np.asarray(line); d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]; t = np.linspace(0, d[-1], k)
    return np.stack([np.interp(t, d, line[:, i]) for i in range(3)], 1)
def match(mine, theirs, k): pairs.extend(zip(along(mine, k), along(theirs, k)))
def loop(sel, frm, to_, over):   # the points of a loop from one end to the other, over or under
    q = Q[sel]
    a, b = q[q[:, 0].argmin()], q[q[:, 0].argmax()]
    line = a + (b - a) * ((q[:, [0]] - a[0]) / (b[0] - a[0]))
    q = q[(q[:, 2] >= line[:, 2] - 1e-9) if over else (q[:, 2] <= line[:, 2] + 1e-9)]
    return q[q[:, 0].argsort()]
for r, k in (('Ea', 2), ('Eb', 4), ('Ed', 7)):
    match(loop(RL == k, 0, 8, True), [CV[f'{r}{i}'] for i in range(9)], 7)
    match(loop(RL == k, 0, 8, False), [CV[f'{r}{i}'] for i in [0] + list(range(15, 7, -1))], 7)
def lipline(k, sel): q = Q[(RM == k) & sel]; return q[q[:, 0].argsort()]
match(lipline(14, up), [CV[f'Ld{i}'] for i in range(6)], 7); match(lipline(12, dn), [CV[f'Ld{i}'] for i in range(10, 4, -1)], 7)
match(lipline(7, up), [CV[f'Lb{i}'] for i in range(6)], 6); match(lipline(6, dn), [CV[f'Lb{i}'] for i in range(10, 4, -1)], 6)
# The middle's own line, from landmark to landmark.
def profile(p):   # points on x = 0 outside, from the neck's front up over the crown to the nape
    p = p[p[:, 0] == 0]
    return p
outside = ~is_bag & ~is_sock & ~((RM < 6))
mine = Q[(Q[:, 0] == 0) & outside]; theirs = CP[used][CP[used][:, 0] == 0]; to_ = CO[used][CP[used][:, 0] == 0]; theirs = theirs[to_[:, 0] >= 0]
def marks(p):
    front = p[p[:, 1] < -6]
    g = {}
    g['tip'] = front[(front[:, 2] < -2) & (front[:, 2] > -5.5)]; g['tip'] = g['tip'][g['tip'][:, 1].argmin()]
    r = front[(front[:, 2] < 2) & (front[:, 2] > -1.8)]; g['root'] = r[r[:, 1].argmax()]
    r = front[(front[:, 2] < 5) & (front[:, 2] > 0.8)]; g['glab'] = r[r[:, 1].argmin()]
    r = front[(front[:, 2] < -9.3) & (front[:, 2] > -12)]; g['chin'] = r[r[:, 1].argmin()]
    g['crown'] = p[p[:, 2].argmax()]; g['nape'] = p[p[:, 1].argmax()]
    r = front[(front[:, 2] < -4) & (front[:, 2] > -5.6)]; g['foot'] = r[r[:, 1].argmax()]
    r = front[(front[:, 2] < -8.2) & (front[:, 2] > -10)]; g['dip'] = r[r[:, 1].argmax()]
    return g
g, h = marks(mine), marks(theirs)
for k in g: print(f'  {k}: scan {g[k].round(2)}, cage {h[k].round(2)}'); pairs.append((g[k], h[k]))
def stretch(p, a, b):
    z = np.array([a[2], b[2]]); q = p[(p[:, 2] <= z.max() + 1e-6) & (p[:, 2] >= z.min() - 1e-6) & (p[:, 1] < -4)]
    return q[q[:, 2].argsort()]
for a, b, k in (('root', 'tip', 6), ('glab', 'root', 4), ('chin', 'dip', 4)): match(stretch(mine, g[a], g[b]), stretch(theirs, h[a], h[b]), k)
# The brow, between hers and his.
lm = {'brow': [3615, 4240, 4114, 2734, 2509], 'wing': 3360}
line = np.array([b[1:] for b in cage['b']]); line = (line[:9] + line[9:]) / 2
q = P[[max(i, twin[i], key=lambda k: P[k, 0]) for i in lm['brow']]]
print('  brow: scan', q.round(2).tolist(), 'cage', line[::2].round(2).tolist())
match(q, line, 5)
# The ear: its ends.
def ear(p, is_): q = p[is_]; return [q[q[:, 2].argmax()], q[q[:, 2].argmin()], q[q[:, 1].argmax()], q[q[:, 0].argmax()], q[q[:, 1].argmin()]]
cs = np.where(CO[:, 2] > .6)[0]; cs = np.intersect1d(cs, used)
# It stands off the skull: what is farther out than a head without ears has it there.
sel = (Q[:, 0] > 7.25 - .10 * np.clip(-2.5 - Q[:, 2], 0, 4)) & (Q[:, 2] > -6.3) & (Q[:, 2] < .30) & (Q[:, 1] > -.75) & (Q[:, 1] < 2.75) & ((Q[:, 2] < -1) | (Q[:, 0] > 7.55))
sel |= (Q[:, 0] > 6.2) & (Q[:, 1] > -.4) & (Q[:, 1] < 1.3) & (Q[:, 2] > -4.6) & (Q[:, 2] < -1.6)
e1, e2 = ear(Q, sel), ear(CP, cs)
print('  ear: scan', np.round(e1, 2).tolist(), 'cage', np.round(e2, 2).tolist())
pairs.extend(zip(e1, e2))
a, b = np.array([p[0] for p in pairs]), np.array([p[1] for p in pairs])
_, one = np.unique(a.round(2), axis=0, return_index=True); a, b = a[one], b[one]
# The other side too, so that the middle stays one.
off = a[:, 0] > 1e-6; a, b = np.r_[a, a[off] * [-1, 1, 1]], np.r_[b, b[off] * [-1, 1, 1]]
def warp(a, d, q, soft):
    k = lambda x, y: np.sqrt(((x[:, None] - y[None]) ** 2).sum(2))
    n_ = len(a); K = np.zeros((n_ + 4, n_ + 4)); K[:n_, :n_] = k(a, a) - soft * np.eye(n_) * -1; K[:n_, n_] = 1; K[n_, :n_] = 1; K[:n_, n_ + 1:] = a; K[n_ + 1:, :n_] = a.T
    w = np.linalg.solve(K, np.r_[d, np.zeros((4, 3))])
    return k(q, a) @ w[:n_] + w[n_] + q @ w[n_ + 1:]
still = Q + warp(a, b - a, Q, .05)
# Then on to its skin, a little at a time, the more freely the nearer.
W = np.zeros(N); np.add.at(W, e.ravel(), 1)
def smooth(d, times):
    for _ in range(times):
        x = np.zeros_like(d); np.add.at(x, e[:, 0], d[e[:, 1]]); np.add.at(x, e[:, 1], d[e[:, 0]]); d = .5 * d + .5 * x / W[:, None]
    return d
ear_ = smooth(sel[:, None].astype(float), 2)[:, 0]
free = ~is_bag & ~is_sock & (RL > 4) & ~((RM < 8)) & (ear_ < .05)
cand = np.setdiff1d(used, np.where(CO[:, 0] < 0)[0])
for k in range(10):
    nn = normals(still); to_ = np.empty_like(still)
    for j in range(0, N, 300):
        x = still[j:j + 300]
        d2 = ((x[:, None] - CP[cand][None]) ** 2).sum(2) + 2.0 * (1 - nn[j:j + 300] @ CN[cand].T)
        i = cand[d2.argmin(1)]; to_[j:j + 300] = x + CN[i] * ((CP[i] - x) * CN[i]).sum(1, keepdims=True) + .3 * ((CP[i] - x) - CN[i] * ((CP[i] - x) * CN[i]).sum(1, keepdims=True))
    d = (to_ - still) * free[:, None]
    miss = np.linalg.norm(d[free], axis=1)
    if k in (0, 9): print(f'  off the cage\'s skin: {miss.mean():.3f} cm, at most {miss.max():.2f}')
    d = np.clip(d, -.8, .8)
    still = still + smooth(d, [40, 30, 20, 15, 10, 8, 6, 4, 2, 1][k]) * .9
    still[Q[:, 0] == 0, 0] = 0
still[at_rim, 2] = Q[at_rim, 2]
nn = normals(still)
def lookup(q, qn, of):
    out = np.empty(len(q), int)
    for j in range(0, len(q), 300):
        d2 = ((q[j:j + 300, None] - CP[of][None]) ** 2).sum(2) + (0 if qn is None else .5 * (1 - qn[j:j + 300] @ CN[of].T)); out[j:j + 300] = of[d2.argmin(1)]
    return out
like = lookup(still, nn, cand)
earish = np.clip(ear_ * 1.6, 0, 1); earish[(RL < 30) | (RM < 30) | bagged] = 0
over = np.stack([lip, lid, earish], 1)

# ---- teeth, gums, tongue: their left halves
def half(a, b):
    f = F[((F >= a) & (F < b)).all(1)]; c = P[f][:, :, 0]
    return f[(c.mean(1) > 0) & (c > -.03).all(1)]
parts = {'upper': half(17039, 19247), 'lower': half(19247, 21451), 'gums': half(14062, 17039)}
extra, xf = [], {}
for k, f in parts.items():
    v, i = np.unique(f, return_inverse=True); extra.append((k, v)); xf[k] = i.reshape(-1, 4)
    print(f'  {k}: {len(v)} points, {len(f)} faces')

# ---- the ball, by who it is: its middle and its size
bv = np.unique(F[((F >= 21451) & (F < 23021)).all(1)]); bv = bv[n[bv][:, 2] < 8.6]
c0, r0 = sphere(P[bv]); d = P[bv] - c0; u = d / np.linalg.norm(d, axis=1, keepdims=True)
sol = np.linalg.pinv(np.c_[np.tile(np.eye(3), (1, 1))[None].repeat(len(bv), 0).reshape(-1, 3), u.reshape(-1, 1)])
eye = np.array([np.r_[c0, r0]] + [sol @ i[bv].reshape(-1) for i in ids])
print('  ball', eye[0].round(3))

# ---- which way the scans go for each slider: how much of it a face shows is how far it lies along what that slider does to the
# cage; asked for so much of it, the likeliest face is taken, the other sliders held. In standard deviations of people.
carried = {k: v[like] for k, v in cage['d'].items()}
tri = np.array([(f[0], f[k], f[k + 1]) for f in faces for k in range(1, len(f) - 1)])
area = np.zeros(N); a = np.linalg.norm(np.cross(Q[tri[:, 1]] - Q[tri[:, 0]], Q[tri[:, 2]] - Q[tri[:, 0]]), axis=1) / 6
for k in range(3): np.add.at(area, tri[:, k], a)
area *= np.clip((Q[:, 2] + 13.5) / 2.5, 0, 1) * ~is_bag * ~is_sock
own_ids = np.stack([take(i) for i in ids])
names = [k for k in carried if k not in ('ears_point', 'eye_fold', 'nose_bend', 'uneven', 'old', 'young')]
G = np.array([np.tensordot(own_ids, carried[k] * area[:, None], ([1, 2], [0, 1])) for k in names])
G /= np.linalg.norm(G, axis=1, keepdims=True)
ways = np.linalg.inv(G @ G.T + .08 * np.eye(len(G))) @ G

# ---- what the jaw turns about: the lower teeth go with it whole
v = extra[1][1]; x, y = P[v][:, 1:], (P + shapes['jaw_open'])[v][:, 1:]
x0, y0 = x.mean(0), y.mean(0); H = (x - x0).T @ (y - y0); jaw = np.arctan2(H[0, 1] - H[1, 0], H[0, 0] + H[1, 1])
rot = np.array([[np.cos(jaw), -np.sin(jaw)], [np.sin(jaw), np.cos(jaw)]])
hinge = np.linalg.solve(np.eye(2) - rot, y0 - rot @ x0)
print('  jaw', jaw.round(3), 'about', hinge.round(2), 'missed by', np.abs((x - hinge) @ rot.T + hinge - y).max().round(3))

# ---- all of it in one file: numbers of 16 bits, each block with the size of its step
out = bytearray(b'HEADS1\0\0')
def u(*x): out.extend(struct.pack(f'<{len(x)}I', *map(int, x)))
def block(d):
    d = np.asarray(d, float).ravel(); step = max(np.abs(d).max(), 1e-9) / 32767
    out.extend(struct.pack('<If', len(d), step)); out.extend(np.round(d / step).astype('<i2').tobytes())
def small(d): d = np.asarray(d).astype(np.uint8).ravel(); u(len(d)); out.extend(d.tobytes()); out.extend(b'\0' * (-len(d) % 4))
def facing(fs):
    flat = [x for f in fs for x in [len(f), *f]]; u(len(fs), len(flat)); out.extend(np.array(flat, '<u2').tobytes()); out.extend(b'\0' * (-2 * len(flat) % 4))
u(N, MODES, len(shapes), len(names))
Q[at_rim, 2] = -16.5 + .85 * np.clip((Q[at_rim, 1] + 3.9) / 10, 0, 1)
facing(faces); block(Q); block(still); block(over)
small(np.minimum(RL, 255)); small(np.minimum(RM, 255)); small(upper > 0); small(is_bag * 1 + is_sock * 2 + at_rim * 4)
for i in own_ids: block(i)
for name, d in shapes.items(): out.extend(name.encode().ljust(16, b'\0')); block(take(d))
for name, w in zip(names, ways): out.extend(name.encode().ljust(16, b'\0')); block(w)
block(eye); block([jaw, *hinge])
# The gums' lower half goes with the lower teeth.
gone = np.linalg.norm(shapes['jaw_open'], axis=1); full = gone[extra[2][1]].max()
fs = {'upper': parts['upper'], 'lower': parts['lower']}
g = parts['gums']; down = gone[g].mean(1) > .3 * full
fs['gum'], fs['tongue'] = g[~down], g[down]
u(len(fs))
for k, f in fs.items():
    v, i = np.unique(f, return_inverse=True)
    out.extend(k.encode().ljust(16, b'\0')); facing([list(dict.fromkeys(x)) for x in i.reshape(-1, 4).tolist()]); block(np.maximum(P[v], [0, -99, -99]))
    for d in ids[:30]: block(d[v])
open(OUT, 'wb').write(out)
print(f'{len(out) / 1e6:.2f} MB')
if len(sys.argv) > 4: np.savez(sys.argv[4], Q=Q, still=still, over=over, faces=np.array(faces, dtype=object), ids=own_ids, is_bag=is_bag, is_sock=is_sock, eye=eye, ways=ways, names=np.array(names), like=like, shapes=np.stack([take(d) for d in shapes.values()]), CP=CP, CO=CO, CT=CT)

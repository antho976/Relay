"""Walks, runs and stands of the 100STYLE dataset (BVH) as one even cycle each, in the words of body.py. Used by make.py."""
import io, zipfile
import numpy as np
from body import *

def bvh(text):
    """Names, parents, offsets, and for each frame the root's place and every joint's turn."""
    head, tail = text.split('MOTION'); names, up, off, stack = [], [], [], []; end = False
    for l in head.splitlines():
        w = l.split()
        if not w: continue
        if w[0] in ('ROOT', 'JOINT'): names.append(w[1]); up.append(stack[-1] if stack else -1); off.append(None); stack.append(len(names) - 1)
        elif w[0] == 'End': names.append(names[-1] + 'End'); up.append(stack[-1]); off.append(None); stack.append(len(names) - 1)
        elif w[0] == 'OFFSET': off[stack[-1]] = [float(x) for x in w[1:4]]
        elif w[0] == '}': stack.pop()
    rows = tail.strip().splitlines(); step = float(rows[1].split()[-1])
    return names, up, np.array(off), step, rows[2:]

# X to its left, Y up, Z ahead, to ours.
to = lambda v: np.stack([v[..., 0], -v[..., 2], v[..., 1]], -1)

def played(text, a, b):
    names, up, off, step, rows = bvh(text)
    D = np.array([[float(x) for x in r.split()] for r in rows[a:b]])
    real = [i for i, n in enumerate(names) if not n.endswith('End')]
    P, Q = np.zeros((len(D), len(names), 3)), np.zeros((len(D), len(names), 4)); Q[..., 0] = 1
    off = to(off) / 100
    for c, i in enumerate(real):
        y, x, z = np.moveaxis(D[:, 3 + 3 * c:6 + 3 * c], -1, 0)
        # Turned about its Y, X and Z, which are our up, left and ahead.
        q = qmul(axis([0, 0, 1], y), qmul(axis([1, 0, 0], x), axis([0, -1, 0], z)))
        if up[i] < 0: P[:, i] = to(D[:, :3]) / 100; Q[:, i] = q
        else: P[:, i] = P[:, up[i]] + turn(Q[:, up[i]], off[i]); Q[:, i] = qmul(Q[:, up[i]], q)
    for i, n in enumerate(names):
        if n.endswith('End'): P[:, i] = P[:, up[i]] + turn(Q[:, up[i]], off[i]); Q[:, i] = Q[:, up[i]]
    return dict(zip(names, range(len(names)))), P, Q, step, off

def smooth(x, n):
    k = np.hanning(n + 2)[1:-1]; k /= k.sum(); p = n // 2
    return np.stack([np.convolve(np.pad(c, p, mode='edge'), k, 'valid')[:len(x)] for c in x.reshape(len(x), -1).T], -1).reshape(x.shape)

SIDE = ['Left', 'Right']
def swung(o, k, chest_turn):
    """An arm by its joints, as `Doll::swung` has it: ahead, out, folded, turned in; from the ways of its upper arm and its forearm."""
    s = SIGN[k]; back = axis([0, 0, 1], -0.45 * chest_turn)
    u, f = turn(back, o['upper'][k]), turn(back, o['fore'][k])
    out = np.degrees(np.arcsin(np.clip(u[:, 0] * s, -1, 1))); ahead = np.degrees(np.arctan2(-u[:, 1], -u[:, 2]))
    q = qmul(axis([1, 0, 0], -ahead), axis([0, 1, 0], -out * s))
    v = turn(inv(q), f); fold = np.degrees(np.arccos(np.clip(-v[:, 2], -1, 1)))
    # Rz(-in s) Rx(-fold) (0, 0, -1): sin fold ahead, turned in.
    in_ = np.degrees(np.arctan2(-v[:, 0] * s, -v[:, 1]))
    return np.stack([ahead, out, fold, in_], -1)

def wrist(k, hand, ahead, out):
    """`Doll::fit` the other way: how a wrist is bent, leant and rolled whose hand is turned so since its arm hung out sideways, palm down."""
    s = SIGN[k]; h, thumb = np.array([s, 0., 0.]), np.array([0., -1., 0.]); palm = np.array([0., 0., -1.])
    q = between(h, ahead); u, v = flat(turn(q, thumb), ahead), flat(-out, ahead)
    easy = qmul(axis_v(ahead, about(u, v, ahead)), q); r = qmul(inv(easy), hand)
    # r = R(h, -roll s) R(palm, dev s) R(thumb, -flex s)
    H = turn(r, h); a = turn(inv(r), h)
    flex = np.degrees(np.arctan2((a * palm).sum(-1), (a * h).sum(-1)))
    dev = np.degrees(np.arcsin(np.clip((a * np.cross(h, thumb) * 0 + a * thumb).sum(-1), -1, 1)))
    left = qmul(r, inv(qmul(axis(palm, dev * s), axis(thumb, -flex * s))))
    roll = -s * 2 * np.degrees(np.arctan2((left[..., 1:] * h).sum(-1), left[..., 0]))
    return np.stack([flex, dev, (roll + 180) % 360 - 180], -1)

def words(I, P, Q, off):
    """Frame by frame, in the heading its hips have over a second and a half: `body` words, its arms by their joints, and its legs."""
    h = Q[:, I['Hips']]; x = turn(h, np.array([1., 0, 0])); yaw = np.unwrap(np.arctan2(x[:, 1], x[:, 0])); yaw = smooth(yaw[:, None], 91)[:, 0]
    back = axis([0, 0, 1], -np.degrees(yaw)); at = smooth(P[:, I['Hips'], :2], 31)
    leg = np.linalg.norm(off[I['LeftKnee']]) + np.linalg.norm(off[I['LeftAnkle']])
    R = lambda v: turn(back, v); q = lambda n: qmul(back, Q[:, I[n]])
    L = lambda n: R(P[:, I[n]] - np.c_[at, 0 * at[:, :1]])
    j = {'hip_l': L('LeftHip'), 'hip_r': L('RightHip')}
    for s, S in zip('lr', SIDE): j['shoulder_' + s], j['elbow_' + s], j['wrist_' + s] = L(S + 'Shoulder'), L(S + 'Elbow'), L(S + 'Wrist')
    floor = 0.
    o = body(j, {'pelvis': q('Hips'), 'chest': q('Chest4'), 'head': q('Head'), 'clav_l': q('LeftCollar'), 'clav_r': q('RightCollar')}, leg, 0.)
    o['upper'] = [unit(j['elbow_' + s] - j['shoulder_' + s]) for s in 'lr']; o['fore'] = [unit(j['wrist_' + s] - j['elbow_' + s]) for s in 'lr']
    turned = o['pelvis'][:, 1] + o['chest'][:, 1]
    o['swung'] = [swung(o, k, turned) for k in (0, 1)]; o['wrist'] = [wrist(k, q(SIDE[k] + 'Wrist'), o['fore'][k], o['out'][k]) for k in (0, 1)]
    o['leg'] = []
    for S in SIDE:
        hip, knee, ankle = L(S + 'Hip'), L(S + 'Knee'), L(S + 'Ankle'); a, b = unit(knee - hip), unit(ankle - knee)
        thigh = np.degrees(np.arctan2(-a[:, 1], -a[:, 2])); shin = np.degrees(np.arctan2(-b[:, 1], -b[:, 2]))
        foot, toe = told(q(S + 'Ankle')), told(q(S + 'Toe'))
        # Heel up above zero, as a foot is told in rig/feet.rs; turned out.
        o['leg'].append({'thigh': thigh, 'knee': thigh - shin, 'tip': foot[:, 0], 'toe': toe[:, 0], 'yaw': foot[:, 1], 'at': (ankle - (j['hip_l'] + j['hip_r']) / 2) / leg})
    o['yaw'], o['way'], o['long'] = yaw, at, leg
    return o

def steps(I, P, step):
    """When each foot is on the ground."""
    out = []
    v = np.linalg.norm(np.gradient(smooth(P[:, I['Hips'], :2], 31), step, axis=0), axis=1)
    for S in SIDE:
        on = np.zeros(len(P), bool)
        for n, low in ((S + 'Toe', None), (S + 'ToeEnd', None), (S + 'Ankle', None)):
            p = smooth(P[:, I[n]], 5); z = p[:, 2] - np.percentile(p[:, 2], 3); s = np.linalg.norm(np.gradient(p, step, axis=0), axis=1)
            on |= (z < .035) & (s < np.maximum(.35 * v, .25))
        # No gap or spot of a frame or two.
        for val in (True, False):
            e = np.flatnonzero(np.diff(np.r_[0, (on == (not val)).astype(int), 0]))
            for a, b in zip(e[::2], e[1::2]):
                if b - a <= 4 and a > 0 and b < len(on): on[a:b] = val
        # The heel is down before the foot is still: from when the ankle is as low as it is over a foot tipped up on its heel, and is
        # no quicker than the body: who shuffles has it as low all the way, but a foot on its way overtakes him.
        p = smooth(P[:, I[S + 'Ankle']], 5); z = p[:, 2] - np.percentile(p[on, 2], 20); s = np.linalg.norm(np.gradient(p[:, :2], step, axis=0), axis=1); still = s < v
        for a in np.flatnonzero(np.diff(on.astype(int)) == 1) + 1:
            while a > 1 and z[a - 1] < .02 and still[a - 1] and z[a - 2] > z[a - 1] - .002: a -= 1; on[a] = True
        out.append(on)
    return out, v

N = 32
# As `taken.rs` reads them: hips 3, pelvis 3, chest 3, head 3, shoulders 4, each arm 7 (joints 4, wrist 3), each leg 4.
def table(o):
    c = [o['hips'], o['pelvis'], o['chest'], o['head'], o['sh'][0], o['sh'][1]]
    for k in (0, 1):
        a = o['swung'][k].copy(); w = o['wrist'][k].copy()
        # An arm all but straight has no telling way to fold: a little of the usual one steadies it.
        f, i = a[:, 2], np.radians(a[:, 3]); x, y = f * np.cos(i) + 5 * np.cos(.35), f * np.sin(i) + 5 * np.sin(.35)
        a[:, 2], n = np.hypot(x, y), np.degrees(np.arctan2(y, x))
        w[:, 2] -= (n - a[:, 3] + 180) % 360 - 180; w[:, 2] = (w[:, 2] + 180) % 360 - 180; a[:, 3] = n
        c += [a, w]
    for l in o['leg']: c.append(np.stack([l['thigh'], l['knee'], l['tip'], l['toe']], -1))
    return np.concatenate(c, 1)

def cycle(I, P, Q, step, off, most=14, whole=True):
    """The even cycle of a walk or run: its left foot lands at 0 and its right half way, out of the strides most like the usual one."""
    o = words(I, P, Q, off); on, v = steps(I, P, step); T = table(o)
    lands = [np.flatnonzero(np.diff(x.astype(int)) == 1) + 1 for x in on]; leaves = [np.flatnonzero(np.diff(x.astype(int)) == -1) + 1 for x in on]
    turnrate = np.abs(np.gradient(o['yaw'], step)); got = []
    for a, b in zip(lands[0][:-1], lands[0][1:]):
        m = lands[1][(lands[1] > a) & (lands[1] < b)]
        if len(m) != 1 or turnrate[a:b].mean() > .9 or b - a > 2.2 / step: continue
        m = m[0]; l = leaves[0][(leaves[0] > a) & (leaves[0] < b)]; r = leaves[1][(leaves[1] > m) & (leaves[1] < b + (b - a) // 2)]
        if len(l) != 1 or len(r) < 1: continue
        t = np.r_[np.linspace(a, m, N // 2 + 1)[:-1], np.linspace(m, b, N // 2 + 1)]
        x = np.stack([np.interp(t, np.arange(a, b + 1), c) for c in T[a:b + 1].T], -1)
        x = x - (x[-1] - x[0]) * (np.arange(N + 1)[:, None] / N - .5)
        way = o['way'][b] - o['way'][a]; goes = np.degrees(np.arctan2(way[0], -way[1]) - o['yaw'][a:b].mean())
        sole = [np.median(o['leg'][k]['at'][x_:y_, 0]) for k, x_, y_ in ((0, a, l[0]), (1, m, r[0]))]
        got.append((x[:N], [np.linalg.norm(way) / o['long'], (b - a) * step, ((l[0] - a) + (r[0] - m)) / 2 / (b - a), sole[0] - sole[1], np.median(o['leg'][0]['yaw'][a:l[0]]) - np.median(o['leg'][1]['yaw'][m:r[0]]), (goes + 180) % 360 - 180, P[a:b, I['Hips'], 2].mean() / o['long']]))
    if len(got) < 4: return None
    X = np.stack([g[0] for g in got]); M = np.array([g[1] for g in got])
    # Angles by the shortest way to the usual one; then those nearest it.
    mid = np.median(X, 0); X[:, :, 3:] = mid[None, :, 3:] + (X[:, :, 3:] - mid[None, :, 3:] + 180) % 360 - 180
    far = (np.abs(X - mid) / (X.std((0, 1)) + 1e-6)).mean((1, 2)) + 4 * np.abs(np.log(M[:, 0] / np.median(M[:, 0])))
    k = np.argsort(far)[:most]
    return X[k].mean(0), np.median(M[k], 0), len(got), X[k]

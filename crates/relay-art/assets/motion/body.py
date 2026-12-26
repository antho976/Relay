"""A recorded body said in the words of `rig/acting/doll.rs` (`Set`): hips in lengths of its leg, all else in degrees, so it fits any body.
Used by make.py. Our axes: x to its left, y to its back, z up; it faces -y. Everything here takes arrays, a row a frame."""
import numpy as np
SIGN = [1., -1.]
unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)
dot = lambda a, b: (a * b).sum(-1, keepdims=True)

# Turns are w, x, y, z.
def qmul(a, b):
    aw, ax, ay, az = np.moveaxis(a, -1, 0); bw, bx, by, bz = np.moveaxis(b, -1, 0)
    return np.stack([aw * bw - ax * bx - ay * by - az * bz, aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw], -1)
inv = lambda q: q * np.array([1., -1., -1., -1.])
def turn(q, v):
    w, u = q[..., :1], q[..., 1:]
    return v + 2 * np.cross(u, np.cross(u, v) + w * v)
def axis(v, deg):
    a = np.radians(np.asarray(deg, float)) / 2; v = np.asarray(v, float)
    return np.concatenate([np.cos(a)[..., None], np.sin(a)[..., None] * np.broadcast_to(v, a.shape + (3,))], -1)
def matq(m):
    """From three columns: where x, y and z go."""
    x, y, z = m; t = x[..., 0] + y[..., 1] + z[..., 2]
    c = [np.stack([1 + t, y[..., 2] - z[..., 1], z[..., 0] - x[..., 2], x[..., 1] - y[..., 0]], -1),
         np.stack([y[..., 2] - z[..., 1], 1 + 2 * x[..., 0] - t, x[..., 1] + y[..., 0], z[..., 0] + x[..., 2]], -1),
         np.stack([z[..., 0] - x[..., 2], x[..., 1] + y[..., 0], 1 + 2 * y[..., 1] - t, y[..., 2] + z[..., 1]], -1),
         np.stack([x[..., 1] - y[..., 0], z[..., 0] + x[..., 2], y[..., 2] + z[..., 1], 1 + 2 * z[..., 2] - t], -1)]
    k = np.argmax(np.stack([np.abs(np.take_along_axis(q, np.full(q.shape[:-1] + (1,), i), -1)[..., 0]) for i, q in enumerate(c)], -1), -1)
    return unit(np.take_along_axis(np.stack(c, -2), k[..., None, None], -2)[..., 0, :])
def between(a, b):
    a, b = np.broadcast_arrays(a, b)
    return unit(np.concatenate([1 + dot(a, b), np.cross(a, b)], -1))

def told(q):
    """A turn as leant ahead, turned to its left, tipped to its left: Rz(turned) Ry(tip) Rx(lean)."""
    x, z = turn(q, np.array([1., 0, 0])), turn(q, np.array([0., 0, 1.])); y = turn(q, np.array([0., 1, 0]))
    return np.degrees(np.stack([np.arctan2(y[..., 2], z[..., 2]), np.arctan2(x[..., 1], x[..., 0]), -np.arcsin(np.clip(x[..., 2], -1, 1))], -1))
def ofs(a):
    return qmul(axis([0, 0, 1], a[..., 1]), qmul(axis([0, 1, 0], a[..., 2]), axis([1, 0, 0], a[..., 0])))

def pole(k, d):
    """`Doll::pole` with the elbow not swung out: where an arm that goes so has it."""
    s = SIGN[k]; d0 = unit(np.array([.22 * s, -.58, -.78])); e = np.array([.24 * s, .72, -.60]); e0 = unit(e - d0 * dot(e, d0))
    e = turn(between(d0, d), e0); u = np.clip((d[..., 2] + .1) / .9, 0, 1); up = u * u * (3 - 2 * u)
    return turn(axis_v(d, 34 * up * s), e)
def axis_v(v, deg):
    a = np.radians(deg) / 2
    return np.concatenate([np.cos(a)[..., None], np.sin(a)[..., None] * v], -1)
flat = lambda v, n: unit(v - n * dot(v, n))
def about(u, v, n): return np.degrees(np.arctan2(dot(np.cross(u, v), n), dot(u, v)))[..., 0]

def aimed(blade, edge):
    b = unit(blade); q = between(np.array([0., 0, 1.]), b)
    return qmul(axis_v(b, about(flat(turn(q, np.array([0., -1, 0])), b), flat(edge, b), b)), q)

def body(j, q, leg, high):
    """j: places of hip_l hip_r shoulder, elbow, wrist of each side (l, r); q: turns since standing straight of pelvis, chest, head, clavicles.
    leg: its length; high: how high the middle of its hips is standing."""
    mid = (j['hip_l'] + j['hip_r']) / 2; o = {}
    o['hips'] = np.stack([mid[:, 0], mid[:, 1], mid[:, 2] - high], -1) / leg
    o['pelvis'] = told(q['pelvis']); o['chest'] = told(qmul(inv(q['pelvis']), q['chest'])); o['head'] = told(q['head'])
    o['sh'], o['arm'], o['way'], o['out'] = [], [], [], []
    for k, s in enumerate('lr'):
        c = turn(qmul(inv(q['chest']), q['clav_' + s]), np.array([SIGN[k], 0., 0.]))
        o['sh'].append(np.degrees(np.stack([np.arcsin(np.clip(c[:, 2], -1, 1)), np.arctan2(-c[:, 1], c[:, 0] * SIGN[k])], -1)))
        a, b, h = j['shoulder_' + s], j['elbow_' + s], j['wrist_' + s]
        long = np.median(np.linalg.norm(b - a, axis=1)) + np.median(np.linalg.norm(h - b, axis=1))
        d = unit(h - a); out = flat(b - a, d)
        az = np.degrees(np.unwrap(np.arctan2(d[:, 0] * SIGN[k], -d[:, 1])))
        o['arm'].append(np.stack([az, np.degrees(np.arcsin(np.clip(d[:, 2], -1, 1))), np.linalg.norm(h - a, axis=1) / long, about(pole(k, d), out, d) * SIGN[k]], -1))
        o['way'].append(d * (np.linalg.norm(h - a, axis=1) / long)[:, None]); o['out'].append(out)
    return o

def mirrored(o):
    """The same done with the other side."""
    m = {}; f = np.array([1., -1, -1]); x = np.array([-1., 1, 1])
    m['hips'] = o['hips'] * x
    for n in ('pelvis', 'chest', 'head'): m[n] = o[n] * f
    for n in ('sh', 'arm'): m[n] = o[n][::-1]
    for n in ('way', 'out'): m[n] = [v * x for v in o[n][::-1]]
    for n in ('blade', 'edge'):
        if n in o: m[n] = o[n] * x
    return m

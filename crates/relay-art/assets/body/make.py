#!/usr/bin/env python3
"""Makes body.bin, the body people are made from below the head, out of MakeHuman's base mesh, its shape targets and its
weights. All three are CC0 1.0: MakeHuman's LICENSE.md section C says so of its assets, every target file repeats it in its
first lines, and the rig's two files hold "license": "CC0" (see LICENSE here). None of its program is used.

  python3 -I make.py <makehuman/data> <out: body.bin>

What it does: the left half of the skin, turned to our axes (x to its left, y to its back, z up, metres), as the mean of the
three peoples it knows, for each sex, three ages, three builds and three weights; where its joints are in each; and which part
of the body holds each point. A big belly beside those. Needs numpy. Takes half a minute.

The file, little endian: "RAB1"; u32 points, faces, joints, parts, shapes; f32 step; faces u16*4; for each point its four parts
u8*4 and shares u8*4; f32*3 the usual one's points, then its joints; for each shape (sex, age, muscle, weight in that order,
the last fastest) i16*3 a point and a joint, how far off the usual one they are; and last a belly, to be added to any of them."""
import sys, struct, json
import numpy as np
SRC, OUT = sys.argv[1:3]
STEP = 2e-5  # what one of an i16 is, in metres
v, faces, groups, g = [], [], {}, None
for l in open(f'{SRC}/3dobjs/base.obj'):
    if l.startswith('v '): v.append([float(x) for x in l.split()[1:4]])
    elif l.startswith('g '): g = l.split()[1]
    elif l.startswith('f '): groups.setdefault(g, []).append([int(t.split('/')[0]) - 1 for t in l.split()[1:]])
v = np.array(v); N = len(v)
to = lambda p: np.stack([p[:, 0], -p[:, 2], p[:, 1]], 1) * 0.1
def target(name, of='macrodetails'):
    d = np.zeros((N, 3))
    for l in open(f'{SRC}/targets/{of}/{name}.target'):
        a = l.split()
        if len(a) == 4 and a[0] != '#': d[int(a[0])] = [float(x) for x in a[1:]]
    return d
shapes = []
for sex in ('female', 'male'):
    for age in ('child', 'young', 'old'):
        race = sum(target(f'{r}-{sex}-{age}') for r in ('african', 'asian', 'caucasian')) / 3
        for m in ('min', 'average', 'max'):
            for w in ('min', 'average', 'max'): shapes.append(to(v + race + target(f'universal-{sex}-{age}-{m}muscle-{w}weight')))
shapes = np.array(shapes)
usual = shapes.mean(0)

# ---- the left half
F = np.array(groups['body'])
x0 = to(v)[:, 0]
F = F[(x0[F] > -1e-4).all(1)]
own = np.unique(F); at = np.full(N, -1); at[own] = np.arange(len(own)); F = at[F]
edges = np.sort(np.stack([F, np.roll(F, -1, 1)], 2).reshape(-1, 2), 1)
u, c = np.unique(edges, axis=0, return_counts=True); rim = np.unique(u[c == 1])
assert np.abs(x0[own][rim]).max() < 1e-3, 'the half is open away from the middle'
for s in list(shapes) + [usual]: s[own[rim], 0] = 0

# A body is smooth here, as under a thin shirt: what stands out at the tip of a breast, and what is between the legs, is evened
# into the skin round it.
near = [set() for _ in own]
for a, b in u: near[a].add(b); near[b].add(a)
def even(those):
    """Each of those as a soap film would lie between the rest."""
    p = usual[own]; those = np.sort(those)
    about = set(those)
    for _ in range(2): about |= {b for a in about for b in near[a]}
    about = np.array(sorted(about)); place = {a: i for i, a in enumerate(about)}; n = len(about)
    L = np.zeros((n, n))
    for i, a in enumerate(about):
        if not near[a] <= place.keys(): continue
        ids = list(near[a]); k = 1 / np.linalg.norm(p[ids] - p[a], axis=1); L[i, i] = -1; L[i, [place[b] for b in ids]] = k / k.sum()
    free = np.isin(about, those); mid = np.isin(those, rim)
    solve = np.linalg.solve(L[np.ix_(free, free)], -L[np.ix_(free, ~free)])
    for s in list(shapes) + [usual]: q = solve @ s[own[about[~free]]]; q[mid, 0] = 0; s[own[those]] = q
belly = to(target('stomach-pregnant-incr', 'stomach')) - to(np.zeros((N, 3)))
w = shapes[9:27].mean(0)[own]  # grown women, all but the young
hip = shapes[9:27].mean(0)[np.unique(np.array(groups['joint-l-upper-leg']))].mean(0)
tip = json.load(open(f'{SRC}/rigs/default.mhskel'))['joints']['breast.L____tail'][0]
for s in list(shapes) + [usual]:
    # As the skin round it goes on: a curved sheet through what is 1.8 to 4.5 cm off.
    p = s[own]; q = p - s[tip]; far = np.sqrt((q[:, [0, 2]] ** 2).sum(1)) + 9 * (np.abs(q[:, 1]) > .035)
    form = lambda q: np.stack([q[:, 0] ** 2, q[:, 0] * q[:, 2], q[:, 2] ** 2, q[:, 0], q[:, 2], np.ones(len(q))], 1)
    round_ = (far > .018) & (far < .045); by = np.linalg.lstsq(form(q[round_]), q[round_][:, 1], rcond=None)[0]
    k = np.clip((.032 - far) / .016, 0, 1); k = k * k * (3 - 2 * k)
    p[:, 1] += k * (form(q) @ by - q[:, 1]); s[own] = p
even(np.where((w[:, 0] < .022) & (w[:, 2] > hip[2] - .11) & (w[:, 2] < hip[2] - .02) & (w[:, 1] < hip[1] + .03))[0])

# ---- its joints: the middles of the small cubes that go with the shape
JOINTS = ['neck', 'head', 'l-shoulder', 'l-elbow', 'l-hand', 'l-upper-leg', 'l-knee', 'l-ankle'] + [f'l-finger-{i}-{j}' for i in range(1, 6) for j in range(1, 5)] + [f'l-toe-{i}-{j}' for i in range(1, 6) for j in range(1, 5) if (i, j) != (1, 4)]
cubes = [np.unique(np.array(groups['joint-' + n])) for n in JOINTS]
joints = lambda p: np.array([p[c].mean(0) for c in cubes])

# ---- what holds each point
PARTS = ['trunk', 'neck', 'head', 'clavicle', 'upperarm', 'lowerarm', 'hand'] + [f'palm{i}' for i in range(2, 6)] + [f'finger{i}-{j}' for i in range(1, 6) for j in range(1, 4)] + ['thigh', 'calf', 'foot'] + [f'toe{i}' for i in range(1, 6)]
def part(b):
    b = b[:-2] if b[-2:] == '.L' else b
    if b.startswith('metacarpal'): return f'palm{int(b[-1]) + 1}'
    if b.startswith('finger'): return b
    if b.startswith('toe'): return b[:4]
    for a, n in (('neck', 'neck'), ('clavicle', 'clavicle'), ('shoulder', 'clavicle'), ('upperarm', 'upperarm'), ('lowerarm', 'lowerarm'), ('wrist', 'hand'), ('upperleg', 'thigh'), ('lowerleg', 'calf'), ('foot', 'foot'), ('spine', 'trunk'), ('pelvis', 'trunk'), ('root', 'trunk'), ('breast', 'trunk')):
        if b.startswith(a): return n
    return 'head'
W = np.zeros((N, len(PARTS)))
rig = json.load(open(f'{SRC}/rigs/default_weights.mhw')); assert rig['license'].startswith('CC0'), rig['license']
for b, pairs in rig['weights'].items():
    # On the middle a point is held by both sides' bones: what is the right one's there is counted as the left's.
    b = b[:-2] + '.L' if b[-2:] == '.R' else b
    for i, w in pairs: W[int(i), PARTS.index(part(b))] += w
W = W[own]; W /= W.sum(1, keepdims=True)
top = np.argsort(-W, 1)[:, :4]; much = np.take_along_axis(W, top, 1); much = np.round(much / much.sum(1, keepdims=True) * 255).astype(int); much[:, 0] += 255 - much.sum(1)

def ints(p):
    q = np.round(p / STEP); assert np.abs(q).max() < 32767, np.abs(p).max(); return q.astype('<i2').tobytes()
import os
with open(OUT, 'wb') as f:
    f.write(b'RAB1' + struct.pack('<5If', len(own), len(F), len(JOINTS), len(PARTS), len(shapes) + 1, STEP))
    f.write(F.astype('<u2').tobytes()); f.write(top.astype('u1').tobytes()); f.write(much.astype('u1').tobytes())
    f.write(struct.pack('<%df' % (3 * len(own)), *usual[own].ravel())); f.write(struct.pack('<%df' % (3 * len(JOINTS)), *joints(usual).ravel()))
    for s in shapes: f.write(ints(s[own] - usual[own])); f.write(ints(joints(s) - joints(usual)))
    f.write(ints(belly[own])); f.write(ints(0 * joints(usual)))
print(len(own), 'points', len(F), 'faces', len(JOINTS), 'joints', len(PARTS), 'parts', len(shapes) + 1, 'shapes', os.path.getsize(OUT) // 1000, 'kB')
print('PARTS', PARTS); print('JOINTS', JOINTS)

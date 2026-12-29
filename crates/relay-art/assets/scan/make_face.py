#!/usr/bin/env python3
"""Makes face.bin, the 52 shapes a face is recorded in (Apple's ARKit, Unreal's Live Link Face) on the heads of head.bin, out of
ICT-FaceKit's light model (MIT, see LICENSE).

  python3 -I make_face.py <FaceXModel folder> <out: face.bin>

What it does: the points of head.bin are found again as make.py found them (its own lines are run), and for each shape it is written
how far each of the left half goes. A shape of one side is its left one, made even with the right; where that reaches over the middle,
what it does to the other side is a list of its own. `eyeBlinkRight` is `eyeBlinkLeft` mirrored, `jawRight` is `jawLeft` mirrored.
And how far the lower teeth go, which are stiff. The tongue's shape is the tool's own (c/human/speak.c): no scan has it.
Needs numpy. Takes half a minute. Look at what it says at the end."""
import os, sys, struct
import numpy as np

SRC, TO = sys.argv[1:3]
own = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'make.py')).read()
own = own[own.index('import sys, struct'):own.index('# ---- what each point is:')].replace('MODES = 60', 'MODES = 1')
sys.argv = ['make.py', SRC, '', '']
exec(own)

# By the names of the files, our names without their side. two: there is a left and a right one, or both together are one of ours.
LEFT = 'browDown browOuterUp cheekSquint eyeBlink eyeLookDown eyeLookIn eyeLookOut eyeLookUp eyeSquint eyeWide mouthDimple mouthFrown ' \
       'mouthLowerDown mouthPress mouthSmile mouthStretch mouthUpperUp noseSneer'.split()
BOTH = 'browInnerUp cheekPuff'.split()
ONE = 'jawForward jawOpen mouthClose mouthFunnel mouthPucker mouthRollLower mouthRollUpper mouthShrugLower mouthShrugUpper'.split()
ASIDE = ['jaw', 'mouth']
moved = lambda name: turn((verts(name) - n)[:M])
flip = lambda d: d[twin[:M]] * [-1, 1, 1]               # what the other side does, as if it were this one
shapes, teeth = [], []
stiff = half = None
def low_teeth(d):                                       # the mean way of the lower teeth
    return d[19247:21451].mean(0)
def put(name, d, over=None):
    a = take(d); a[np.abs(Q[:, 0]) < 1e-9, 0] *= 0 if over is None else 1
    b = None if over is None else take(over)
    shapes.append((name, a, b if b is not None and np.abs(b).max() > .02 else None)); teeth.append((name, low_teeth(d)))
for k in LEFT:
    l, r = moved(k + '_L'), moved(k + '_R')
    # The left one: on its own side, and what of it is on the other side (a right one's, mirrored, on this).
    put(k, (l + flip(r)) / 2, (r + flip(l)) / 2)
for k in BOTH: d = moved(k + '_L') + moved(k + '_R'); put(k, (d + flip(d)) / 2)
for k in ONE: d = moved(k); put(k, (d + flip(d)) / 2)
for k in ASIDE:
    l, r = moved(k + 'Left'), moved(k + 'Right')
    put(k + 'Left', (l + flip(r)) / 2, (r + flip(l)) / 2)

out = bytearray(b'FACES1\0\0')
def u(*x): out.extend(struct.pack(f'<{len(x)}I', *map(int, x)))
def block(d):                                           # only the points that go anywhere: runs of them, each with where it begins
    go = np.abs(d).max(1) > 4e-4
    for i in np.where(~go[1:-1] & (go[:-2] | go[2:]))[0]: go[i + 1] = go[i + 1] or (go[i] and go[i + 2])
    at = np.where(go)[0]
    runs = np.split(at, np.where(np.diff(at) > 1)[0] + 1) if len(at) else []
    step = max(np.abs(d).max(), 1e-9) / 32767
    u(len(runs), len(at)); out.extend(struct.pack('<f', step))
    for r in runs: u(r[0], len(r))
    v = np.round(d[at] / step).astype('<i2').tobytes(); out.extend(v); out.extend(b'\0' * (-len(v) % 4))
u(len(Q), len(shapes))
for (name, a, b), (_, t) in zip(shapes, teeth):
    out.extend(name.encode().ljust(16, b'\0')); u(b is not None); out.extend(struct.pack('<3f', *t))
    block(a)
    if b is not None: block(b)
    print(f'  {name:16} at most {np.linalg.norm(a, axis=1).max():.2f} cm' + ('' if b is None else f', over the middle {np.linalg.norm(b, axis=1).max():.2f}') + f', teeth {t.round(2)}')
open(TO, 'wb').write(out)
print(f'{len(Q)} points, {len(shapes)} shapes, {len(out) / 1e6:.2f} MB')

#!/usr/bin/env python3
"""Makes shoots.bin, the spruce's shoots and boughs, out of the scanned twigs of Poly Haven's fir_sapling_medium (CC0, see LICENSE).

  python3 -I shoots.py <folder of the model> <out: shoots.bin>

What it does: cuts the five best twigs out of the scan's picture, lays them along a stem as they grow, those behind first and darker, into
the places `leafage.rs` has for them (four shoots, two boughs out of the same shoots), and turns the way each needle faces with it.
Two WebP pictures: colour with what is there, and the way. Needs numpy and Pillow. Takes a minute."""
import io, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image

SRC, OUT = Path(sys.argv[1]) / 'textures', Path(sys.argv[2])
rng = np.random.default_rng(5)
rgb = np.asarray(Image.open(SRC / 'fir_sapling_medium_twigs_diff_2k.jpg').convert('RGB')).astype(np.float32) / 255
way = np.asarray(Image.open(SRC / 'fir_sapling_medium_twigs_nor_gl_2k.jpg').convert('RGB')).astype(np.float32) / 127.5 - 1
lin = np.where(rgb <= .04045, rgb / 12.92, ((rgb + .055) / 1.055) ** 2.4)
there = np.clip((rgb.max(2) - .10) / .12, 0, 1)

# Each twig's box in the picture, a five-hundredth of its side; its foot is at the bottom.
BOXES = dict(A=(95, 20, 212, 157), B=(266, 47, 298, 116), C=(326, 19, 471, 187), F=(151, 199, 323, 390), G=(315, 226, 480, 417))
def joined(a):
    """The largest piece of it: what of a neighbour hangs into its box goes."""
    on = a > .3; at = np.where(on, np.arange(a.size).reshape(a.shape) + 1, 0)
    while True:
        p = np.pad(at, 2); new = at
        for dy in range(-2, 3):
            for dx in range(-2, 3): new = np.maximum(new, p[2 + dy:2 + dy + a.shape[0], 2 + dx:2 + dx + a.shape[1]])
        new = np.where(on, new, 0)
        if (new == at).all(): break
        at = new
    n = np.bincount(at.ravel()); n[0] = 0
    p = np.pad(at == n.argmax(), 2)
    return a * np.max([p[2 + dy:2 + dy + a.shape[0], 2 + dx:2 + dx + a.shape[1]] for dy in range(-2, 3) for dx in range(-2, 3)], 0)

def cut(b):
    x0, y0, x1, y1 = [round(v * 4.096) for v in b]
    a = joined(there[y0:y1, x0:x1])
    img = np.dstack([lin[y0:y1, x0:x1] * a[..., None], a, way[y0:y1, x0:x1, 0] * a, way[y0:y1, x0:x1, 1] * a])
    foot = a[-60:].sum(0); at = (foot * np.arange(len(foot))).sum() / max(foot.sum(), 1e-6)
    return img, at
TWIGS = {k: cut(b) for k, b in BOXES.items()}

def halved(img):
    h, w = img.shape[0] // 2 * 2, img.shape[1] // 2 * 2
    i = img[:h, :w]
    return (i[::2, ::2] + i[1::2, ::2] + i[::2, 1::2] + i[1::2, 1::2]) / 4

def lay(on, twig, foot, angle, long, light=1., flip=False, young=0.):
    """One twig from `foot`, `angle` from the right and up the picture, so many pixels long, over what is there."""
    img, at = twig
    k = img.shape[0] / long
    while k > 1.9: img, at, k = halved(img), at / 2, k / 2
    h, w = img.shape[:2]
    # Its own up is along the angle.
    e = np.array([np.cos(angle), -np.sin(angle)]); s = np.array([-e[1], e[0]]) * (-1 if flip else 1)
    ends = np.array([foot + e * a / k + s * b / k for a in (0, h) for b in (-at, w - at)])
    (x0, y0), (x1, y1) = np.maximum(np.floor(ends.min(0)), 0).astype(int), np.minimum(np.ceil(ends.max(0)) + 1, on.shape[1::-1]).astype(int)
    if x1 <= x0 or y1 <= y0: return
    X, Y = np.meshgrid(np.arange(x0, x1) + .5 - foot[0], np.arange(y0, y1) + .5 - foot[1])
    v = h - (X * e[0] + Y * e[1]) * k - .5
    u = at + (X * s[0] + Y * s[1]) * k - .5
    i, j = np.floor(u).astype(int), np.floor(v).astype(int)
    fu, fv = (u - i)[..., None], (v - j)[..., None]
    def g(i, j):
        ok = (i >= 0) & (j >= 0) & (i < w) & (j < h)
        return np.where(ok[..., None], img[np.clip(j, 0, h - 1), np.clip(i, 0, w - 1)], 0)
    p = (g(i, j) * (1 - fu) + g(i + 1, j) * fu) * (1 - fv) + (g(i, j + 1) * (1 - fu) + g(i + 1, j + 1) * fu) * fv
    a = np.clip(p[..., 3:4] * 1.15, 0, 1)
    c = p[..., :3] * light * (1 + young * np.array([.5, .42, .1]))
    # The picture's right and up, turned with it.
    nx, ny = p[..., 4] , p[..., 5]
    wx, wy = nx * s[0] + ny * e[0], -(nx * s[1] + ny * e[1])
    new = np.dstack([c, a[..., 0], wx, wy])
    on[y0:y1, x0:x1] = on[y0:y1, x0:x1] * (1 - a) + new

def stem(on, a, b, r0, r1):
    d = b - a; l = np.hypot(*d); e = d / l
    Y, X = np.mgrid[0:on.shape[0], 0:on.shape[1]]
    q = np.dstack([X + .5 - a[0], Y + .5 - a[1]])
    t = np.clip((q @ e) / l, 0, 1); s = q[..., 0] * -e[1] + q[..., 1] * e[0]
    r = r0 + (r1 - r0) * t
    k = np.clip(r + .5 - np.hypot(s, (q @ e) - t * l), 0, 1)[..., None]
    x = np.clip(s / r, -1, 1)
    c = np.array([.115, .072, .042]) * (1.1 - .5 * x[..., None] ** 2)
    on[:] = on * (1 - k) + k * np.dstack([c, np.ones_like(s), -e[1] * x * .8, -e[0] * x * .8])

def shoot(w, h, n, young, old):
    on = np.zeros((h, w, 6), np.float32)
    mid, foot = h / 2, np.array([4., h / 2])
    bow = rng.uniform(-.02, .02) * h
    at = lambda t: np.array([4 + t * w * .955, mid + bow * np.sin(t * 3)])
    put = []
    for i in range(n):
        t = .03 + .80 * (i + rng.uniform(-.3, .3)) / n
        side = 1 if i % 2 else -1
        a = rng.uniform(.62, .95)
        long = min((h / 2 - 7) / np.sin(a + .16) * (1.06 - .52 * t), w * (.97 - t)) * rng.uniform(.80, 1)
        put.append((rng.uniform(0, 1), t, side * a, long))
    # Shorter ones over the stem, that point at the eye.
    for i in range(n // 2):
        t = .10 + .78 * (i + rng.uniform(0, 1)) / (n // 2)
        put.append((1.2 + rng.uniform(0, .3), t, rng.uniform(-.45, .45), h * rng.uniform(.26, .40)))
    put.sort(key=lambda p: p[0] + (0 if p[0] > 1 else -.3 * p[1]))
    drawn = False
    for z, t, a, long in put:
        if z > 1 and not drawn: stem(on, at(0), at(.9), 4.5, 1.8); drawn = True
        if rng.random() < old * (1 - t): continue
        # Needles are of one length on all of them: the twig is chosen by how long it is to be.
        k = min('ABCFG', key=lambda k: abs(np.log(TWIGS[k][0].shape[0] * .36 / long)) + rng.uniform(0, .25))
        long = TWIGS[k][0].shape[0] * np.clip(long / TWIGS[k][0].shape[0], .30, .44)
        lay(on, TWIGS[k], at(t), a, long, .62 + .38 * min(z, 1.2) / 1.2, rng.random() < .5, young * t * rng.uniform(.3, 1))
    lay(on, TWIGS['C'], at(.74), rng.uniform(-.03, .03), w * .245, 1., False, young)
    return on

def small(on, k):
    while k > 1.9: on, k = halved(on), k / 2
    return on

SIDE = 2048
sheet = np.zeros((SIDE * 3 // 4, SIDE, 6), np.float32)
W, H = SIDE // 2, SIDE * 3 // 16
shoots = [shoot(W, H, n, y, o) for n, y, o in [(28, .5, 0), (30, .9, 0), (25, .6, .08), (21, .25, .28)]]
for k, s in enumerate(shoots): sheet[k // 2 * H:(k // 2 + 1) * H, k % 2 * W:(k % 2 + 1) * W] = s
def upright(s):
    """A shoot as a twig that stands on its foot, its way turned with it."""
    t = np.rot90(s, 1).copy(); t[..., 4], t[..., 5] = -np.rot90(s[..., 5], 1), np.rot90(s[..., 4], 1)
    return t, H / 2
for b in range(2):
    on = np.zeros((SIDE * 3 // 8, W, 6), np.float32); h = on.shape[0]; at = lambda t: np.array([4 + t * W * .95, h / 2.])
    n, put = 19, []
    for i in range(n):
        t = .02 + .82 * (i + rng.uniform(-.2, .2)) / n; a = rng.uniform(.70, .98)
        long = min((h / 2 - 8) / np.sin(a + .1) * (.62 + .44 * min(t * 4, 1)) * (1 - t) ** .5 * 1.1, W * (.98 - t) * 1.1) * rng.uniform(.8, 1)
        put.append((rng.uniform(0, 1), t, (1 if i % 2 else -1) * a, long))
    put.sort()
    for z, t, a, long in put: lay(on, upright(shoots[rng.integers(4)]), at(t), a, long, .6 + .4 * z, rng.random() < .5)
    stem(on, at(0), at(.8), 5, 2)
    for i in range(6): lay(on, upright(shoots[rng.integers(3)]), at(.08 + .11 * i), rng.uniform(-.35, .35), h * .42, 1., rng.random() < .5)
    lay(on, upright(shoots[1]), at(.62), 0., W * .33)
    sheet[2 * H:2 * H + h, b * W:(b + 1) * W] = on
# Nothing over the edge of its place.
for y in (0, H, 2 * H, SIDE * 3 // 4):
    for x in (0, W, SIDE): sheet[max(y - 3, 0):y + 3] = 0; sheet[:, max(x - 2, 0):x + 1 if x else 1] = 0

a = sheet[..., 3:4]
mean = sheet[..., :3].reshape(-1, 3).sum(0) / a.sum()
c = (sheet[..., :3] + mean * .02) / (a + .02)
c = np.where(c <= .0031308, c * 12.92, 1.055 * np.clip(c, 0, 1) ** (1 / 2.4) - .055)
n = sheet[..., 4:6] / np.maximum(a, .02)
byte = lambda x: np.clip(x * 255 + .5, 0, 255).astype(np.uint8)
def webp(a, q):
    b = io.BytesIO(); Image.fromarray(a).save(b, 'WEBP', quality=q, method=6, exact=True); return b.getvalue()
files = [webp(byte(np.dstack([c, a[..., 0]])), 74), webp(byte(np.dstack([n[..., 0], n[..., 1]]).transpose(2, 0, 1).reshape(-1, SIDE) * .5 + .5), 45)]
OUT.write_bytes(b'RASHOOTS' + struct.pack('<3f', *mean) + b''.join(struct.pack('<I', len(f)) + f for f in files))
print([len(f) // 1024 for f in files], 'KB, mean', mean.round(3))
if len(sys.argv) > 3:
    g = np.array([.35, .42, .5]); Image.fromarray(byte(c * a + g * (1 - a))).save(sys.argv[3])

#!/usr/bin/env python3
"""Makes leaves.bin, what is on a fallen leaf, out of a scan of Poly Haven's (CC0, see LICENSE).

  python3 -I leaves.py <folder of the scans> <out: leaves.bin>

What it does: lays eight leaves of leaves_forest_ground flat, each from its foot at the left to
its tip at the right, four by two; the edges are the model's own.
Two WebP pictures: colour and way. Needs numpy and Pillow."""
import io, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image

SRC, OUT = Path(sys.argv[1]), Path(sys.argv[2])
read = lambda p: np.asarray(Image.open(SRC / p).convert('RGB')).astype(np.float32) / 255
def at(img, x, y):
    x, y = np.clip(x - .5, 0, img.shape[1] - 1.01), np.clip(y - .5, 0, img.shape[0] - 1.01)
    i, j = x.astype(int), y.astype(int); fx, fy = (x - i)[..., None], (y - j)[..., None]
    return (img[j, i] * (1 - fx) + img[j, i + 1] * fx) * (1 - fy) + (img[j + 1, i] * (1 - fx) + img[j + 1, i + 1] * fx) * fy
def webp(a, q):
    b = io.BytesIO(); Image.fromarray(np.clip(a * 255 + .5, 0, 255).astype(np.uint8)).save(b, 'WEBP', quality=q, method=6); return b.getvalue()
def turned(n, e):
    """A way of the scan's picture as the leaf's has it, that lies along `e` there (right, down)."""
    n = n * 2 - 1; x, y = n[..., 0], -n[..., 1]
    return np.dstack([x * e[0] + y * e[1], -(x * -e[1] + y * e[0]), n[..., 2]]) * .5 + .5

# Fallen ones: stalk, tip and half how wide, in pixels.
LEAVES = [(1791, 217, 1884, 111, 40), (996, 580, 803, 545, 37), (1613, 930, 1608, 806, 36), (490, 952, 392, 938, 34),
          (786, 816, 867, 816, 33), (1800, 291, 1891, 291, 29), (1378, 822, 1463, 822, 36), (1797, 1120, 1897, 1070, 36)]
c, n = read('leaves_forest_ground/leaves_forest_ground_diff_2k.jpg'), read('leaves_forest_ground/leaves_forest_ground_nor_gl_2k.jpg')
A = 128
col, way = np.zeros((2 * A, 4 * A, 3), np.float32), np.zeros((2 * A, 4 * A, 3), np.float32)
for k, (x0, y0, x1, y1, half) in enumerate(LEAVES):
    d = np.array([x1 - x0, y1 - y0], float); l = np.hypot(*d); e = d / l
    t, s = np.meshgrid((np.arange(A) + .5) / A * l, ((np.arange(A) + .5) / A * 2 - 1) * half)
    x, y = x0 + e[0] * t - e[1] * s, y0 + e[1] * t + e[0] * s
    o = (slice(k // 4 * A, (k // 4 + 1) * A), slice(k % 4 * A, (k % 4 + 1) * A))
    p = at(c, x, y); col[o] = p; way[o] = turned(at(n, x, y), e)
fallen = [webp(col, 88), webp(way, 80)]

files = fallen
OUT.write_bytes(b'RALEAVES' + b''.join(struct.pack('<I', len(f)) + f for f in files))
print([len(f) // 1024 for f in files], 'KB')
if len(sys.argv) > 3:
    ims = [Image.open(io.BytesIO(f)).resize((1024, 512)) for f in files]; s = Image.new('RGB', (2048, 512)); [s.paste(i, (k % 2 * 1024, k // 2 * 512)) for k, i in enumerate(ims)]; s.save(sys.argv[3])

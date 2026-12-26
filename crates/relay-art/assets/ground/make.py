#!/usr/bin/env python3
"""Makes ground.bin, the scanned grounds, barks and rocks that `nature.rs` lays, out of Poly Haven's scans (CC0, see LICENSE).

  python3 -I make.py <folder with <name>/<name>_diff_2k.jpg, _nor_gl_2k.jpg, _rough_2k.jpg> <out: ground.bin>

What it does: for each scan three WebP pictures: its colour; which way its surface leans, along and up, one over the other in grey (its
height is worked out of these again when it is read: that has no steps, as eight bits of height have); its roughness, a quarter as
large. With how many metres it goes across and its mean colour in linear light.
Needs numpy and Pillow. Takes half a minute."""
import io, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image

SRC, OUT = Path(sys.argv[1]), Path(sys.argv[2])
# our word, the scan, metres across, quality of its colour and of its relief
SCANS = [
    ('litter', 'leaves_forest_ground', 1.26, 72, 50),
    ('shingle', 'ganges_river_pebbles', 2.16, 72, 52),
    ('scree', 'river_small_rocks', 2.90, 68, 45),
    ('mud', 'mud_forest', 2.35, 68, 28),
    ('turf', 'withered_grass', 2.00, 66, 38),
    ('crag', 'rock_face_03', 2.70, 70, 50),
    ('hewn', 'rock_boulder_dry', 1.80, 66, 48),
    ('pine bark', 'pine_bark', 2.00, 68, 48),
    ('bark', 'bark_willow_02', 2.15, 66, 45),
    ('cobbles', 'cobblestone_floor_04', 1.50, 70, 52),
]

EVEN = .6

def soft(a, wide):
    """Blurred by so much of its side, round its edges."""
    k = np.fft.fftfreq(a.shape[0])[:, None] ** 2 + np.fft.fftfreq(a.shape[1])[None] ** 2
    return np.fft.ifft2(np.fft.fft2(a) * np.exp(-2 * (np.pi * wide * a.shape[0]) ** 2 * k)).real

def webp(a, q):
    b = io.BytesIO()
    Image.fromarray(a).convert('RGB').save(b, 'WEBP', quality=q, method=6)
    return b.getvalue()

def one(word, name, metres, qc, qn):
    read = lambda k: Image.open(next((SRC / name).glob(f'{name}_{k}_2k.*')))
    c = np.asarray(read('diff').convert('RGB'))
    lin = np.where(c / 255 <= .04045, c / 255 / 12.92, ((c / 255 + .055) / 1.055) ** 2.4)
    n = np.asarray(read('nor_gl').convert('RGB')).astype(np.float32) / 127.5 - 1
    # Light and dark over a third of a metre are the day it was taken on, and tell where it repeats: most of that goes.
    grey = lin @ [.2126, .7152, .0722]
    wide = soft(grey, .16 / metres)
    lin = lin * (np.clip(grey.mean() / wide, .4, 2.5) ** EVEN)[..., None]
    c = (np.where(lin <= .0031308, lin * 12.92, 1.055 * np.clip(lin, 0, 1) ** (1 / 2.4) - .055) * 255 + .5).clip(0, 255).astype(np.uint8)
    z = np.sqrt(np.clip(1 - n[..., 0] ** 2 - n[..., 1] ** 2, .04, 1))
    # The lean as a slope, up to two and a half: a byte of it is finer near level, where most of it is.
    s = np.clip(np.stack([n[..., 0] / z, n[..., 1] / z]), -2.5, 2.5)
    s -= s.mean((1, 2), keepdims=True)
    s = np.sign(s) * (np.abs(s) / 2.5) ** .7
    lean = np.clip(s.reshape(-1, c.shape[1]) * 127.5 + 127.5 + .5, 0, 255).astype(np.uint8)
    r = np.asarray(read('rough').convert('L').resize((512, 512), Image.LANCZOS))
    files = [webp(c, qc), webp(lean, qn), webp(r, 60)]
    print(f'{word:10} {name:24} {[len(f) // 1024 for f in files]} KB, mean {lin.mean((0, 1)).round(3)}, rough {r.mean() / 255:.2f}')
    w = word.encode()
    return struct.pack('<B', len(w)) + w + struct.pack('<5f', metres, *lin.mean((0, 1)), r.mean() / 255) + b''.join(struct.pack('<I', len(f)) + f for f in files)

all_ = [one(*s) for s in SCANS]
data = b'RAGROUND' + struct.pack('<I', len(all_)) + b''.join(all_)
OUT.write_bytes(data)
print(len(data) // 1024, 'KB')

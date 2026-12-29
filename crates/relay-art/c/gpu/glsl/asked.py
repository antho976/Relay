#!/usr/bin/env python3
# asked.py <name> <before.png> <after.png>: how far two pictures are apart, in steps of 65535 where they have sixteen bits.
import struct, sys, zlib
import numpy as np


def read(path):
    b, i, data = open(path, 'rb').read(), 8, b''
    while i < len(b):
        n, kind = struct.unpack('>I4s', b[i:i + 8])
        if kind == b'IHDR':
            w, h, bits, colour = struct.unpack('>IIBB', b[i + 8:i + 18])
        if kind == b'IDAT':
            data += b[i + 8:i + 8 + n]
        i += n + 12
    of = {0: 1, 2: 3, 4: 2, 6: 4}[colour] * bits // 8
    rows, was, out = np.frombuffer(zlib.decompress(data), np.uint8).reshape(h, 1 + w * of), np.zeros(w * of, np.int32), []
    for r in rows:
        x, how = r[1:].astype(np.int32), r[0]
        if how == 2:
            x = x + was & 255
        elif how:
            for k in range(len(x)):
                a, u, c = x[k - of] if k >= of else 0, was[k], was[k - of] if k >= of else 0
                p = a + u - c
                x[k] = x[k] + (a if how == 1 else a + u >> 1 if how == 3 else min((abs(p - a), 0, a), (abs(p - u), 1, u), (abs(p - c), 2, c))[2]) & 255
        out.append(x); was = x
    return np.array(out, np.uint8).view('>u2' if bits == 16 else np.uint8).astype(np.int64)


name, a, b = sys.argv[1], read(sys.argv[2]), read(sys.argv[3])
if a.shape != b.shape:
    sys.exit(f'{name}: {a.shape} and {b.shape}')
d = np.abs(a - b)
print(f'{name:8} ' + (f'the same, all {a.size} numbers' if not d.any() else f'{int((d > 0).sum())} of {a.size} numbers differ, at most {int(d.max())} steps, {d.mean():.4f} on the whole'))

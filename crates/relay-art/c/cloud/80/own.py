"""What the three have in common: noise in space, and a smooth line."""
import numpy as np


def noise(p, size, seed=0):
    """Smooth noise in space, -1 to 1."""
    p = p / size + seed * 17.3
    i = np.floor(p).astype(np.int64)
    t = p - i
    t = t * t * (3 - 2 * t)
    out = 0
    for c in range(8):
        d = np.array([c & 1, c >> 1 & 1, c >> 2])
        h = (i + d) @ np.array([73856093, 19349663, 83492791])
        h = np.sin((h % 1000003) * 12.9898) * 43758.5453
        out = out + (h - np.floor(h)) * np.prod(np.where(d, t, 1 - t), -1)
    return out * 2 - 1


def fbm(p, size, n=4, seed=0):
    return sum(noise(p, size / 2 ** k, seed + k) / 2 ** k for k in range(n)) / 2


def curve(pts, n):
    """n points along a smooth line through some."""
    pts = np.asarray(pts, float)
    t = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))]
    x, m = np.linspace(0, t[-1], n), np.gradient(pts, t, axis=0)
    k = np.clip(np.searchsorted(t, x, "right") - 1, 0, len(t) - 2)
    h = (t[k + 1] - t[k])[:, None]
    u = (x - t[k])[:, None] / h
    return (2 * u**3 - 3 * u**2 + 1) * pts[k] + (u**3 - 2 * u**2 + u) * h * m[k] + (3 * u**2 - 2 * u**3) * pts[k + 1] + (u**3 - u**2) * h * m[k + 1]


def turned(prof, n, relief=None):
    """A closed profile of (r, z), from the axis to the axis, turned round Z; relief(angle, along) moves it out, metres."""
    a, s = np.arange(n) * 2 * np.pi / n, np.arange(len(prof))
    d = np.gradient(prof, axis=0)
    out = np.c_[d[:, 1], -d[:, 0]] / np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-9)
    A, S = np.meshgrid(a, s[1:-1])
    r = prof[1:-1, None] - out[1:-1, None] * (relief(A, S) if relief else np.zeros_like(A))[..., None]
    v = np.stack([r[..., 0] * np.cos(A), r[..., 0] * np.sin(A), r[..., 1]], -1).reshape(-1, 3)
    m, k = len(prof) - 2, np.arange(n)
    i, j = np.meshgrid(np.arange(m - 1), k, indexing="ij")
    q = [(i * n + j).ravel(), (i * n + (j + 1) % n).ravel(), ((i + 1) * n + j).ravel(), ((i + 1) * n + (j + 1) % n).ravel()]
    top, end = len(v), len(v) + 1
    f = np.vstack([np.c_[q[0], q[2], q[1]], np.c_[q[1], q[2], q[3]], np.c_[np.full(n, top), k, (k + 1) % n], np.c_[(m - 1) * n + (k + 1) % n, (m - 1) * n + k, np.full(n, end)]])
    return np.vstack([v, [[0, 0, prof[0, 1]], [0, 0, prof[-1, 1]]]]), f

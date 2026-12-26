#!/usr/bin/env python3
"""Makes motion.bin, the walks, runs and stands bodies go by, out of the 100STYLE recordings (CC BY 4.0, see LICENSE).

  python3 -I make.py <100STYLE.zip> <out: motion.bin>

What it does: of each style named below it plays the BVH files of its walk ahead, its run, its walk back and its stand; says every frame
in the words of `rig/acting/doll.rs` (body.py: hips in lengths of the leg, all else in degrees, so it fits any body); finds when each foot
lands; and keeps one even cycle of N moments, the mean of the strides most like the usual one. How the actor's bones lie as it stands
at its ease is taken out of all. Of a stand it keeps some seconds as they went, led into a loop.
Needs numpy. Takes two minutes. Look at what it says at the end. The sword blows (Touché) are made by blows.py."""
import os, sys, struct, zipfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from walks import *

SRC, OUT = sys.argv[1:3]
STYLES = {'': 'Neutral', 'sneak': 'OnToesCrouched', 'limp': 'LimpRight', 'heavy': 'Heavyset', 'proud': 'Proud', 'drunk': 'Drunk', 'old': 'Old', 'cocky': 'Strutting', 'angry': 'Angry', 'happy': 'Elated', 'sad': 'Depressed'}
# Someone at ease was recorded going slowly, and in a hurry: between the two goes whoever has no style.
BRISK = 'Rushed'
KINDS = {'walk': 'FW', 'run': 'FR', 'back': 'BW'}
LONG, RATE = 9., 8  # of a stand: seconds, moments a second

z = zipfile.ZipFile(SRC)
text = lambda n: z.read('100STYLE/' + n).decode('latin1')
rows = [l.strip().split(',') for l in text('Frame_Cuts.csv').splitlines()]; head = [x.strip() for x in rows[0]]
cuts = {r[0]: r for r in rows}
def one(style, code):
    r = cuts[style]; a, b = int(r[head.index(code + '_START')]), int(r[head.index(code + '_STOP')])
    return played(text(f'{style}/{style}_{code}.bvh'), a, b)

# How the actor stands at ease: bones lie otherwise in it than in ours, whose hips and back are upright then (doll.rs, EASY).
I, P, Q, step, off = one('Neutral', 'ID'); o = words(I, P, Q, off); ease = np.median(table(o), 0); HIGH = np.median(P[:, I['Hips'], 2]) / o['long']
ZERO = np.zeros(38)
ZERO[3], ZERO[6], ZERO[9] = ease[3], ease[6] - 2, ease[9] - 2
ZERO[5], ZERO[8], ZERO[11] = ease[5], ease[8], ease[11]
ZERO[12], ZERO[13], ZERO[14], ZERO[15] = ease[12], ease[13], ease[14], ease[15]
flat_foot = (ease[32] + ease[36]) / 2; ZERO[32] = ZERO[36] = flat_foot; ZERO[33] = ZERO[37] = (ease[33] + ease[37]) / 2
print('at ease', ease.round(1))

out = []
def put(style, kind, m, x):
    x = x - ZERO; step = np.maximum(np.abs(x).max(0), 1e-6) / 32000
    name = lambda s: s.encode().ljust(16, b'\0')
    out.append(name(style) + name(kind) + struct.pack('<I', len(x)) + np.asarray(m, '<f4').tobytes() + step.astype('<f4').tobytes() + np.round(x / step).astype('<i2').tobytes())
for word, style in STYLES.items():
    for kind, code, style in [(k, c, style) for k, c in KINDS.items()] + ([('walk+', 'FW', BRISK), ('run+', 'FR', BRISK)] if not word else []):
        r = cycle(*one(style, code))
        if r is None: print(f'{word or "plain":8s}{kind:6s} no even strides'); continue
        x, m, n, X = r; F = np.fft.rfft(x, axis=0); F[4:] *= np.r_[.9, .8, .6, .4, .2, np.zeros(len(F) - 9)][:, None]; x = np.fft.irfft(F, len(x), 0)
        # Which way a forearm folds is told by it while it is folded; and nobody rolls the hand on it as he goes: that is the gloves'.
        for a in (16, 23):
            w = np.maximum(x[:, a + 2], 1) ** 2; w /= w.sum(); usual, roll = (w * x[:, a + 3]).sum(), (w * x[:, a + 6]).sum()
            x[:, a + 3] = usual + .5 * (x[:, a + 3] - usual) * np.clip(x[:, a + 2] / 40, 0, 1); x[:, a + 6] = roll
        # As he played some, an arm went ahead with the leg of its own side: read as a mistake by whoever sees it, so half a cycle over.
        front = lambda k: x[:, 16 + 7 * k] + .5 * x[:, 18 + 7 * k]
        same = sum(np.corrcoef(front(k), x[:, 30 + 4 * k])[0, 1] for k in (0, 1)) * (1 if kind != 'back' else 0)
        if same > .2: x[:, 16:30] = np.roll(x[:, 16:30], N // 2, 0); x[:, 12:16] = np.roll(x[:, 12:16], N // 2, 0); print(f'{word}: arms half a cycle over ({same:.2f})')
        # In a hurry his arms hang; who runs folds them.
        if kind == 'run' and not word: arms = x[:, 12:30].copy()
        if kind == 'run+': x[:, 12:30] = .75 * arms + .25 * x[:, 12:30]
        leg = o['long']; pace = m[0] / m[1] * leg / np.sqrt(9.81 * leg)
        put(word, kind, [pace, m[0], m[2], m[3], m[4], HIGH - m[6], m[1]], x)
        print(f'{word or "plain":8s}{kind:6s}{n:4d} strides  pace {pace:.2f} ({m[0] / m[1] * leg:.2f} m/s)  long {m[0]:.2f}  stands {m[2]:.2f}  apart {m[3]:.2f}  low {HIGH - m[6]:+.3f}  goes {m[5]:+.0f}  spread {np.abs(X - x).mean((0, 1))[3:16].mean():.1f}')
    I, P, Q, step, off = one(STYLES[word], 'ID'); T = table(words(I, P, Q, off)); T[:, 3:] = np.degrees(np.unwrap(np.radians(T[:, 3:]), axis=0)); n = int(round(LONG / step)); fade = int(round(1.2 / step))
    T[:, 1] -= 0
    if len(T) < n + fade: n = len(T) - fade
    # Where its end is most like its beginning, and one faded into the other.
    k = min(range(0, len(T) - n - fade + 1, 10), key=lambda k: np.abs((T[k:k + fade] - T[k + n:k + n + fade]) / (T.std(0) + 1e-6)).mean())
    w = (lambda u: u * u * (3 - 2 * u))(np.linspace(0, 1, fade))[:, None]; S = T[k:k + n].copy(); S[:fade] = T[k + n:k + n + fade] * (1 - w) + S[:fade] * w
    S = smooth(S, 9); m = int(round(n * step * RATE)); S = np.stack([np.interp(np.arange(m) / m * n, np.arange(n + 1), np.r_[c, c[:1]]) for c in S.T], -1)
    put(word, 'stand', [0, 0, 1, 0, 0, HIGH - P[:, I['Hips'], 2].mean() / o['long'], n * step], S)
    print(f'{word or "plain":8s}stand  {n * step:.1f} s, its hands go {np.ptp(S[:, 16]):.0f} and {np.ptp(S[:, 23]):.0f} degrees, its head turns {np.ptp(S[:, 10]):.0f}')
b = b'RAMOTION' + struct.pack('<I', len(out)) + b''.join(out)
open(OUT, 'wb').write(b); print(len(out), 'cycles,', len(b), 'bytes')

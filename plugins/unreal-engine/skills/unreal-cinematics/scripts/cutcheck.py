#!/usr/bin/env python3
"""Finds the cuts in a film and points at first and last frames that look wrong.

usage: cutcheck.py film.mp4 [folder for picture strips]
Needs ffmpeg and numpy. Runs on the processor, about 12 s for a 4.5 minute 1080p film.

light    the first frame is much darker or brighter than the third: a light, exposure or shadow came late
soft     the first frame has less detail than the third: smear, history or textures not loaded
settles  the picture keeps changing brightness for the next 8 frames: light or exposure still moving
tail     the last frame before the cut differs from four frames earlier: something was switched off too early
Gunfire, lightning, fades and moving titles are flagged too. Look at the strip before calling it a fault."""
import os, subprocess, sys
import numpy as np

W, H, FPS = 320, 180, 30
film = sys.argv[1]
pipe = subprocess.Popen(["ffmpeg", "-v", "error", "-threads", "4", "-i", film, "-vf", f"fps={FPS},scale={W}:{H}",
                         "-pix_fmt", "gray", "-f", "rawvideo", "-"], stdout=subprocess.PIPE)
frames = []
while len(b := pipe.stdout.read(W * H)) == W * H:
    frames.append(np.frombuffer(b, np.uint8).astype(np.int16))
F = np.stack(frames)
D = np.array([np.abs(F[i + 1] - F[i]).mean() for i in range(len(F) - 1)])   # change from frame i to i+1


def detail(i):
    return float(np.abs(np.diff(F[i].reshape(H, W), axis=1)).mean())


# A cut is a change that stands out from the frames around it.
cuts, last = [], -99
for i in range(1, len(D) - 9):
    near = np.r_[D[max(0, i - 6):i], D[i + 1:i + 7]]
    if D[i] > 2 and D[i] > 5 * (np.median(near) + .5) and D[i] == D[max(0, i - 3):i + 4].max() and i - last > 6:
        cuts.append(i + 1)
        last = i

L = np.diff([0] + cuts + [len(F)]) / FPS
print(f"{len(F)} frames, {len(cuts)} cuts. Shots: median {np.median(L):.1f} s, mean {L.mean():.1f}, "
      f"shortest {L.min():.1f}, longest {L.max():.1f}")
for c in cuts:
    m = F[c:c + 9].mean(1)
    s0, s2 = detail(c), detail(c + 2)
    odd = []
    if abs(m[0] - m[2]) > max(2, .12 * m[2]): odd.append(f"light {m[0]:.0f}->{m[2]:.0f}")
    if s0 < .8 * s2: odd.append(f"soft {s0:.1f}->{s2:.1f}")
    if abs(m[2] - m[8]) > max(3, .2 * m[8]): odd.append(f"settles {m[2]:.0f}->{m[8]:.0f}")
    if c > 5:
        a, b = F[c - 5].mean(), F[c - 1].mean()
        if abs(a - b) > max(3, .2 * a): odd.append(f"tail {a:.0f}->{b:.0f}")
    if not odd: continue
    t = c / FPS
    print(f"{int(t) // 60}:{t % 60:05.2f} frame {c}: " + ", ".join(odd))
    if len(sys.argv) > 2:
        os.makedirs(sys.argv[2], exist_ok=True)
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-ss", f"{max(0, (c - 2) / FPS - .001):.4f}", "-i", film, "-vf",
                        f"fps={FPS},scale=640:-2,tile=4x2", "-frames:v", "1", f"{sys.argv[2]}/cut_{c:06d}.png"])

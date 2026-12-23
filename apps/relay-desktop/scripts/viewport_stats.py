#!/usr/bin/env python3
"""Reads the V5_TIMES lines of a stage's window.log between two byte offsets and prints the
Viewport's numbers: the window's own frame time (`frame main`), the frame interval (the gap
between stamps of consecutive frames), the studio's picture time (`viewport` moves / still),
and how many pictures a second. Usage:

    viewport_stats.py WINDOW_LOG START_OFFSET END_OFFSET [LABEL]
"""
import json, re, sys
from statistics import median

log_path, start, end = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
label = sys.argv[4] if len(sys.argv) > 4 else ""
with open(log_path, "rb") as f:
    f.seek(start)
    text = f.read(end - start).decode("utf-8", "replace")

frame_ms, frame_at, moves, still, wide_high = [], [], [], [], []
for line in text.splitlines():
    m = re.match(r"@([0-9.]+) frame main ([0-9.]+)$", line)
    if m:
        frame_at.append(float(m.group(1)))
        frame_ms.append(float(m.group(2)))
        continue
    if '{"viewport"' in line:
        # `@<ms> {"viewport": ...}`: the stamp is milliseconds since the window's first line.
        try:
            d = json.loads(line[line.index("{"):])
        except json.JSONDecodeError:
            continue
        if d.get("viewport") == "moves":
            moves.append(d["ms"])
            wide_high.append((d["wide"], d["high"]))
        elif d.get("viewport") == "still":
            still.append(d["ms"])


def pct(values, p):
    if not values:
        return None
    s = sorted(values)
    k = min(len(s) - 1, max(0, round(p / 100 * (len(s) - 1))))
    return s[k]


def summary(name, values, unit="ms"):
    if not values:
        print(f"  {name}: none")
        return
    print(f"  {name}: n={len(values)} median={median(values):.2f} p95={pct(values, 95):.2f} "
          f"worst={max(values):.2f} {unit}")


# Stamps are milliseconds, so an interval is in milliseconds and the span in seconds.
intervals = [b - a for a, b in zip(frame_at, frame_at[1:])]
span = (frame_at[-1] - frame_at[0]) / 1000 if len(frame_at) > 1 else 0
print(f"== {label}")
summary("window frame, main thread (frame main)", frame_ms)
summary("frame interval (between frame stamps)", intervals)
print(f"  frames over {span:.2f} s: {len(frame_ms)}, frames a second {len(frame_ms) / span:.1f}" if span else
      f"  frames: {len(frame_ms)}")
late = sum(1 for i in intervals if i >= 30)
print(f"  intervals >= 30 ms (a dropped frame): {late}")
summary("studio picture while moving (viewport moves)", moves)
summary("studio picture at rest, to fine (viewport still)", still)
if moves and span:
    print(f"  pictures a second while moving: {len(moves) / span:.1f}")
if wide_high:
    sizes = sorted(set(wide_high), key=lambda x: -x[0] * x[1])
    print(f"  picture sizes used: {', '.join(f'{w}x{h}' for w, h in sizes[:4])}")

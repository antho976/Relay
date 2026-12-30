#!/usr/bin/env python3
"""shots.py <program> <exports> <work> [names ..]: each picture of shots.json by the tool too, from the recipe itself, under the same sun, air and lens as shots.gd,
and both side by side in <work>/sheet-<n>.png: the tool's, Godot's, and where they differ. A line for each: how much of the outline is the same, how bright
each is on the whole, how far their colours are apart where both have the thing (0 to 255). What the tool drew before is kept unless it is named; HOLD=1 keeps that too."""
import concurrent.futures as cf, json, os, subprocess, sys
import numpy as np
from PIL import Image, ImageDraw
HERE = os.path.dirname(os.path.realpath(__file__)); prog, exports, work = map(os.path.realpath, sys.argv[1:4]); only = sys.argv[4:]
shots = [s for s in json.load(open(HERE + "/shots.json")) if not only or s["name"] in only]
SIDE = (480, 360); mine = work + "/tool"; os.makedirs(mine, exist_ok=True)
def ask(s):
    d = f"{exports}/{s['of']}"; out = f"{mine}/{s['name']}.png"
    if os.path.exists(out) and (not only or "HOLD" in os.environ) or not os.path.isdir(d): return
    a = {"size": SIDE, "out": f"shot-{s['name']}.png", "seconds": 60, "noise": .05}
    if s.get("eye"): pass
    else: a["camera"] = {"from": s["from"], "to": s["to"], "lens": s["lens"]}
    if not (s.get("eye") or s.get("own")): a |= {"lights": [{"sun": [.4, -.6, .8], "power": 3, "angle": .53}], "env": "#808080", "tone": "plain"}
    of = s.get("whole", s.get("file"))
    if of: a["of"] = {"of": of} | ({"clip": s["clip"], "time": s["time"]} if "clip" in s else {}) | ({"cards": True} if "cards" in s else {})
    env = os.environ | {"RELAY_ART_GPU": "0", "RELAY_ART_THREADS": "2", "XDG_CACHE_HOME": exports + "/.cache"}
    r = subprocess.run([prog, "--local", "--root", ".", "render", s["of"] + ".star", json.dumps(a)], cwd=d, env=env, capture_output=True, text=True)
    if r.returncode or not os.path.exists(f"{d}/{a['out']}"): print("tool:", s["name"], (r.stdout or r.stderr)[-300:]); return
    os.replace(f"{d}/{a['out']}", out)
with cf.ThreadPoolExecutor(2) as x: list(x.map(ask, shots))
def light(x): return np.where(x <= .04045, x / 12.92, ((x + .055) / 1.055) ** 2.4)
rows = []
for s in shots:
    p, q = f"{mine}/{s['name']}.png", f"{work}/game/shots/{s['name']}.png"
    if not os.path.exists(p): continue
    a = np.asarray(Image.open(p).convert("RGBA").resize(SIDE), float) / 255
    own = s.get("eye") or s.get("own"); back = np.array([.25, .27, .3])
    A = a[..., :3] * a[..., 3:] + (back if own else 128 / 255) * (1 - a[..., 3:]); D = np.zeros_like(A)
    if os.path.exists(q) and (s.get("eye") or s.get("own") or os.path.exists(q[:-4] + "-grey.png")):
        B = np.asarray(Image.open(q).convert("RGB").resize(SIDE), float) / 255
        ma = np.ones(A.shape[:2], bool) if own else a[..., 3] > .5; mb = np.ones_like(ma) if own else ~((B[..., 0] > .8) & (B[..., 1] < .25) & (B[..., 2] > .8))
        if not own: B = np.asarray(Image.open(q[:-4] + "-grey.png").convert("RGB").resize(SIDE), float) / 255
        both = ma & mb; same = both.sum() / max((ma | mb).sum(), 1); D = np.abs(A - B) * both[..., None]
        la, lb = (light(x[both]).mean(0) if both.any() else np.zeros(3) for x in (A, B))
        print(f"{s['name']:14} outline {same:.3f}  light {np.round(la, 3)} {np.round(lb, 3)} x{lb.sum() / max(la.sum(), 1e-6):.2f}  apart {255 * D[both].mean() if both.any() else 0:.1f}")
        B = np.where(mb[..., None], B, back)
    else: B = np.zeros_like(A)
    row = Image.fromarray((np.clip(np.concatenate([A, B, np.clip(D * 2, 0, 1)], 1), 0, 1) * 255).astype(np.uint8)); ImageDraw.Draw(row).text((6, 4), s["name"], fill=(255, 255, 0)); rows.append(row)
for i in range(0, len(rows), 5):
    sheet = Image.new("RGB", (SIDE[0] * 3, SIDE[1] * len(rows[i:i + 5])))
    for k, r in enumerate(rows[i:i + 5]): sheet.paste(r, (0, k * SIDE[1]))
    sheet.save(f"{work}/sheet-{i // 5 + 1}.png")

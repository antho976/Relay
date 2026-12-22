"""Asks a film made by `ue_film` about itself. It looks at <folder>/joints.json, which holds where every joint was in every frame.

    python3 film_look.py at FOLDER --ms 4200 --spot 0.52 0.61     which joint a person means who marked that spot at that moment (ask.review's at_ms and spot)
    python3 film_look.py trail FOLDER --out trail.png [--person Anna] [--joints hand_l hand_r head] [--from 3 --to 8]
                                                                  the paths of hands and head drawn on the film: a dot per frame, red where it stands still
    python3 film_look.py clip FOLDER --person Anna --out anna.json     the movement as the game really played it, blends included, for motion_check.py
    python3 film_look.py face FOLDER --person Anna --out face.json     the face shapes, for face_check.py

Seconds count from the start of the film, as a player shows them. `trail` needs numpy, Pillow and ffmpeg, the others numpy only."""
import argparse, json, os, subprocess, sys, tempfile
import numpy as np

STILL = 1.5         # cm a second: a hand slower than this stands still


def load(folder):
    return json.load(open(os.path.join(folder, "joints.json")))


def pick(film, want):
    names = [n for n in film["people"] if not want or want.lower() in (n + " " + film["people"][n]["class"]).lower()]
    if not names: sys.exit("nobody is called %r; there are: %s" % (want, ", ".join(film["people"]) or "no people"))
    return names


def at(film, frame, spot, people):
    """Joints by how far they are from the spot on the picture, as a share of its height; the nearer to the camera first when two are as close."""
    wide = film["size"][0] / film["size"][1]; eye = np.array(film["camera"][frame][:3]); out = []
    for n in people:
        p = film["people"][n]; k = frame - p["from"]
        if not 0 <= k < len(p["at"]): continue
        for bone, s, v in zip(p["bones"], p["screen"][k], p["at"][k]):
            if s: out.append({"person": n, "joint": bone, "off": float(np.hypot((s[0] - spot[0]) * wide, s[1] - spot[1])), "metres_away": float(np.linalg.norm(np.array(v) - eye) / 100), "world": v})
    return sorted(out, key=lambda j: (round(j["off"], 2), j["metres_away"]))


def quats(q):
    q = np.array(q, float); return q / np.linalg.norm(q, axis=-1, keepdims=True)


def rotate_back(q, v):
    u, w = -q[..., :3], q[..., 3:]; t = 2 * np.cross(u, v); return v + w * t + np.cross(u, t)


def times(a, b):
    """a then seen from: the product conj(a) * b."""
    av, aw, bv, bw = -a[..., :3], a[..., 3:], b[..., :3], b[..., 3:]
    return np.concatenate([aw * bv + bw * av + np.cross(av, bv), aw * bw - (av * bv).sum(-1, keepdims=True)], -1)


def clip(film, name):
    p = film["people"][name]; ix = {b: i for i, b in enumerate(p["bones"])}; pos, rot = np.array(p["at"], float), quats(p["turn"]); bones = {}
    for b, i in ix.items():
        up = ix.get(p["parent"].get(b))
        q, v = (rot[:, i], pos[:, i]) if up is None else (times(rot[:, up], rot[:, i]), rotate_back(rot[:, up], pos[:, i] - pos[:, up]))
        bones[b] = {"p": np.round(v, 3).tolist(), "q": np.round(q, 5).tolist()}
    return {"fps": film["fps"], "loop": False, "bones": bones}


def trail(film, folder, people, joints, a, b, out):
    from PIL import Image, ImageDraw
    # The camera must stand: drawn over one picture, a path across a cut or a camera move means nothing.
    for n, (first, last) in enumerate(film["shots"], 1):
        if first <= a <= last and b > last: print(f"a cut at {(last + 1) / film['fps']:.2f} s: the trail stops there"); b = last
    move = np.linalg.norm(np.array(film["camera"][b][:3]) - np.array(film["camera"][a][:3]))
    if move > 5: print(f"the camera moves {move:.0f} cm in this time: the trail holds its move too")
    with tempfile.TemporaryDirectory() as tmp:
        still = os.path.join(tmp, "f.png")
        subprocess.run(["ffmpeg", "-v", "error", "-i", os.path.join(folder, "film.mp4"), "-vf", f"select=eq(n\\,{b})", "-frames:v", "1", still], check=True)
        im = Image.open(still).convert("RGB")
    d = ImageDraw.Draw(im); W, H = im.size; r = max(2, H // 300)
    colours = [(90, 200, 255), (120, 255, 120), (255, 230, 90), (230, 140, 255), (255, 170, 90), (200, 200, 200)]; k = 0
    for n in people:
        p = film["people"][n]
        for j in joints:
            if j not in p["bones"]: continue
            i = p["bones"].index(j); c = colours[k % len(colours)]; k += 1; before = None
            lo, hi = max(a - p["from"], 0), min(b - p["from"], len(p["at"]) - 1)
            world = np.array([p["at"][f][i] for f in range(lo, hi + 1)], float)
            if len(world) < 2: continue
            v = np.linalg.norm(np.diff(world, axis=0), axis=1) * film["fps"]; v = np.append(v, v[-1])
            for f in range(lo, hi + 1):
                s = p["screen"][f][i]; here = s and (s[0] * W, s[1] * H)
                if here and before: d.line([before, here], fill=c, width=max(1, r // 2))
                if here:
                    still = v[f - lo] < STILL; q = r * 2 if still else r
                    d.ellipse([here[0] - q, here[1] - q, here[0] + q, here[1] + q], fill=(255, 40, 40) if still else c)
                before = here
            if before: d.text((before[0] + 3 * r, before[1] - 5 * r), f"{j} {n}", fill=c, stroke_width=2, stroke_fill=(0, 0, 0))
            print(f"{n} {j}: path {np.linalg.norm(np.diff(world, axis=0), axis=1).sum():.0f} cm, still {100 * np.mean(v < STILL):.0f}% of the time")
    im.save(out)


if __name__ == "__main__":
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("what", choices=["at", "trail", "clip", "face"]); a.add_argument("folder"); a.add_argument("--person", default=""); a.add_argument("--out")
    a.add_argument("--ms", type=float); a.add_argument("--frame", type=int); a.add_argument("--spot", type=float, nargs=2)
    a.add_argument("--joints", nargs="+", default=["hand_l", "hand_r", "head"]); a.add_argument("--from", type=float, default=0, dest="first"); a.add_argument("--to", type=float, dest="last")
    a = a.parse_args(); film = load(a.folder); people = pick(film, a.person); end = len(film["camera"]) - 1; frame = lambda s: int(np.clip(int(s * film["fps"] + 1e-6), 0, end))
    if a.what != "at" and not a.out: sys.exit("--out says where it goes")
    if a.what == "at":
        if a.spot is None or a.ms is None and a.frame is None: sys.exit("say when (--ms or --frame) and where (--spot x y, shares of the picture)")
        f = a.frame if a.frame is not None else frame(a.ms / 1000); near = at(film, f, a.spot, people)[:6]
        print(f"frame {f}, {f / film['fps']:.2f} s")
        for j in near: print(f"  {j['person']} {j['joint']:14} {100 * j['off']:5.1f}% of the picture's height away, {j['metres_away']:.1f} m from the camera, at {j['world']}")
        for fr, who, bone, thing, deep, *_ in film["through"]:
            if abs(fr - f) <= 2 and any(j["joint"] == bone and j["person"] == who for j in near): print(f"  {who} {bone} passes through {thing} here ({deep} cm)")
    elif a.what == "trail": trail(film, a.folder, people, a.joints, frame(a.first), end if a.last is None else frame(a.last), a.out)
    else:
        if len(people) > 1: sys.exit("one person at a time: --person " + " | ".join(people))
        p = film["people"][people[0]]
        if a.what == "face" and not p["face"]: sys.exit(f"{people[0]} has no face shape that moved (a face driven by joints only has none)")
        json.dump(clip(film, people[0]) if a.what == "clip" else {"fps": film["fps"], "curves": p["face"]}, open(a.out, "w"))

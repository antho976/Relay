"""Measures an animation clip the way an animator looks at it, for someone who can't watch it.

    python3 motion_check.py clip.json [clip.json ...]                    one line of numbers per clip
    python3 motion_check.py finished.json --before raw1.json raw2.json   a finished clip against the takes it was made from
    ... --strip out.png                                                  one picture, a band per clip (needs Pillow)
    ... --trail out.png                                                  the paths of both hands and the head, from the front and from the side, red where they stand still
    (a film of the running game: `film_look.py` of unreal-cinematics draws the trail on the picture, and writes a person's clip for this script)

Needs numpy. A clip is JSON: {"fps": 30, "loop": false, "bones": {"pelvis": {"p": [[x,y,z], ...], "q": [[x,y,z,w], ...]}, ...}},
transforms relative to the parent bone, centimetres, z up. A track with one key means the bone doesn't move.
export_from_editor() below writes such files out of an Unreal editor. Bone names are those of the UE5 mannequin: for another
skeleton change PARENT and MAIN, and keep only the bones a viewer reads (no twist or helper bones)."""
import json, sys
import numpy as np

PARENT = dict(pelvis=None, spine_01="pelvis", spine_02="spine_01", spine_03="spine_02", spine_04="spine_03", spine_05="spine_04", neck_01="spine_05", neck_02="neck_01", head="neck_02")
for s in "lr":
    PARENT |= {f"clavicle_{s}": "spine_05", f"upperarm_{s}": f"clavicle_{s}", f"lowerarm_{s}": f"upperarm_{s}", f"hand_{s}": f"lowerarm_{s}",
               f"thigh_{s}": "pelvis", f"calf_{s}": f"thigh_{s}", f"foot_{s}": f"calf_{s}", f"ball_{s}": f"foot_{s}"}
MAIN = [j for j in PARENT if not j.startswith("ball")]
STILL_CM = 1.5                 # cm a second: a hand slower than this stands still
STILL, FROZEN = 1.5, 2.0        # degrees a second: below this one joint counts as still, or the average of all joints as frozen


def matrices(q):
    x, y, z, w = np.moveaxis(q / np.linalg.norm(q, axis=-1, keepdims=True), -1, 0)
    return np.stack([1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), 2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
                     2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)], -1).reshape(q.shape[:-1] + (3, 3))


def angle(a, b):
    return np.degrees(np.arccos(np.clip((np.einsum("...ij,...ij", a, b) - 1) / 2, -1, 1)))


def smooth(v, n=5):
    return np.convolve(np.pad(v, n // 2, mode="edge"), np.ones(n) / n, "valid")


def load(path):
    """Local rotations, and positions in the character's space, per bone."""
    d = json.load(open(path)); b = d["bones"]; T = max(len(v["q"]) for v in b.values())
    full = lambda a: np.repeat(np.array(a, float), T, 0) if len(a) == 1 else np.array(a, float)
    local, turn, place = {}, {}, {}
    for j, p in PARENT.items():
        r, t = matrices(full(b[j]["q"])), full(b[j]["p"]); local[j] = r
        turn[j], place[j] = (r, t) if p is None else (turn[p] @ r, place[p] + np.einsum("tij,tj->ti", turn[p], t))
    return local, place, d["fps"], d.get("loop", False)


def speeds(local, fps, n=5):
    return {j: smooth(angle(local[j][1:], local[j][:-1]) * fps, n) for j in MAIN}


def check(local, place, fps, loop):
    w = speeds(local, fps); body = np.mean(list(w.values()), 0); out = {"sec": len(body) / fps}
    out["still_%"] = 100 * float(np.mean([np.mean(v < STILL) for v in w.values()]))          # share of joints x frames that stand still
    hold = best = at = 0
    for i, v in enumerate(body < FROZEN):
        hold = hold + 1 if v else 0
        if hold > best: best, at = hold, i - hold + 1
    out["freeze_s"], out["freeze_at"] = best / fps, at / fps                                 # longest time in which the whole body is frozen
    out["hips_cm"] = float(np.linalg.norm(np.std(place["pelvis"][:, :2], 0)))                # does the weight move at all?
    v = {s: smooth(np.linalg.norm(np.diff(place[f"hand_{s}"] - place["spine_05"], axis=0), axis=1) * fps) for s in "lr"}
    out["twin_r"] = float(np.corrcoef(v["l"], v["r"])[0, 1]) if min(v["l"].std(), v["r"].std()) > .2 else 0.   # both hands fast and slow together
    k = np.max([np.abs(np.diff(place[f"hand_{s}"], 3, axis=0)).max(1) for s in "lr"], 0)
    out["jerk_max"], out["jerk_at"] = float(k.max()), float((k.argmax() + 1) / fps)          # third difference of a hand, cm per frame cubed
    slide = 0.
    for s in "lr":                                                                           # how far a foot creeps while it should stand
        f = place[f"ball_{s}"]; d = np.linalg.norm(np.diff(f[:, :2], axis=0), axis=1); on = (f[1:, 2] < f[:, 2].min() + 2.5) & (d * fps < 15); run = 0.
        for i in range(len(d)): run = run + d[i] if on[i] else 0.; slide = max(slide, run)
    out["creep_cm"] = slide
    out["seam_deg"] = float(np.mean([angle(local[j][0], local[j][-1]) for j in MAIN])) if loop else 0.
    return out


def pins(takes, fps, seconds):
    """How much faster all takes turn at the frames a constraint pinned than in between. Above 1.5 the model jolts into the pinned pose."""
    v = np.median([np.mean(list(speeds(t[0], fps, 1).values()), 0) for t in takes], 0)
    return {x: float(v[min(int(round(x * fps)), len(v) - 1)] / np.median(v)) for x in seconds}


def strip(clips, path):
    """A row per joint (hips on top, then spine, head, left arm and leg, right arm and leg), a column per frame, white = 60 degrees a second.
    Black band: frozen. White wall from top to bottom: every part moves in the same frames. Slanted steps: one part leads, the others follow."""
    from PIL import Image
    bands = [np.kron(np.uint8(255 * np.clip(np.array([speeds(c[0], c[2])[j] for j in MAIN]) / 60, 0, 1) ** .5), np.ones((8, 6), np.uint8)) for c in clips]; W = max(b.shape[1] for b in bands)
    Image.fromarray(np.vstack([np.vstack([np.pad(b, ((0, 0), (0, W - b.shape[1]))), np.full((6, W), 90, np.uint8)]) for b in bands])).save(path)


def trail(clips, path):
    """A row per clip: seen from the front, then from the side. A dot per frame, so wide gaps are fast, and a red dot stands still for at least 0.3 s.
    A good gesture is a clean arc with wide gaps in the middle; a corner is a jolt, a knot of red is a freeze, one straight line back and forth is a robot."""
    from PIL import Image, ImageDraw
    S, M = 420, 14; out = Image.new("RGB", (2 * S, S * len(clips)), (24, 24, 26)); d = ImageDraw.Draw(out); colour = {"hand_l": (90, 200, 255), "hand_r": (120, 255, 120), "head": (255, 230, 90)}
    for row, (local, place, fps, _) in enumerate(clips):
        pts = {j: place[j] - place["pelvis"].mean(0) for j in colour}; everything = np.concatenate(list(pts.values())); mid = (everything.max(0) + everything.min(0)) / 2
        scale = (S - 2 * M) / max(float((everything.max(0) - everything.min(0)).max()), 20.)                # a clip that hardly moves is not blown up to look lively
        for side, ax in ((0, 0), (1, 1)):                                                                   # x across and z up, then y across: front and side of a UE mannequin
            x0, y0 = side * S + S / 2, row * S + S / 2; d.rectangle([side * S, row * S, (side + 1) * S - 1, (row + 1) * S - 1], outline=(60, 60, 64))
            for j, c in colour.items():
                p = pts[j]; v = np.linalg.norm(np.diff(p, axis=0), axis=1) * fps; still = np.append(v, v[-1]) < STILL_CM; need = max(int(.3 * fps), 1); red = np.zeros(len(p), bool); run = 0
                for i, s in enumerate(still):
                    run = run + 1 if s else 0
                    if run >= need: red[i - run + 1:i + 1] = True
                xy = [(x0 + (a[ax] - mid[ax]) * scale, y0 - (a[2] - mid[2]) * scale) for a in p]; d.line(xy, fill=tuple(k // 2 for k in c))
                for i, (x, y) in enumerate(xy): r = 3 if red[i] else 2; d.ellipse([x - r, y - r, x + r, y + r], fill=(255, 40, 40) if red[i] else c)
                if side == 0: d.text((xy[0][0] + 5, xy[0][1] - 6), j, fill=c)
    out.save(path)


def export_from_editor(asset, path, loop=False, mesh=None):
    """Run inside the Unreal editor's Python (no screen needed): writes an AnimSequence as JSON for this script."""
    import unreal
    seq = unreal.load_asset(asset); A = unreal.AnimPoseExtensions; o = unreal.AnimPoseEvaluationOptions()
    if mesh: o.set_editor_property("optional_skeletal_mesh", unreal.load_asset(mesh))
    fps = 30; end = seq.get_play_length(); bones = {j: {"p": [], "q": []} for j in PARENT}
    for i in range(int(round(end * fps)) + 1):
        pose = A.get_anim_pose_at_time(seq, min(i / fps, end), o)
        for j, b in bones.items():
            t = A.get_bone_pose(pose, j, unreal.AnimPoseSpaces.WORLD if PARENT[j] is None else unreal.AnimPoseSpaces.LOCAL); v, q = t.translation, t.rotation
            b["p"].append([v.x, v.y, v.z]); b["q"].append([q.x, q.y, q.z, q.w])
    json.dump({"fps": fps, "loop": loop, "bones": bones}, open(path, "w"))


if __name__ == "__main__":
    args = sys.argv[1:]; picture = paths = None
    if "--strip" in args: i = args.index("--strip"); picture = args[i + 1]; del args[i:i + 2]
    if "--trail" in args: i = args.index("--trail"); paths = args[i + 1]; del args[i:i + 2]
    i = args.index("--before") if "--before" in args else len(args); main, before = args[:i], args[i + 1:]
    clips = {p: load(p) for p in main + before}; rows = [(p, check(*clips[p])) for p in main]
    if before: ms = [check(*clips[p]) for p in before]; rows.append((f"middle of {len(ms)} takes before", {k: float(np.median([m[k] for m in ms])) for k in ms[0]}))
    print(f"{'clip':34}" + "".join(f"{k:>10}" for k in rows[0][1]))
    for n, m in rows: print(f"{n[-33:]:34}" + "".join(f"{v:10.2f}" for v in m.values()))
    if picture: strip(list(clips.values()), picture)
    if paths: trail(list(clips.values()), paths)

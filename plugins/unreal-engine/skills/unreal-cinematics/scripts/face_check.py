"""Measures a face while it says a line or listens, for someone who can't watch it. Only the standard library.

    python3 face_check.py face.json [more.json ...] [--from 2.0 --to 5.5]

A face is JSON: {"fps": 30, "curves": {"browInnerUp": [0.1, ...], ...}}, values from 0 to 1, as speech-to-face tools write them and as `film_look.py face`
takes them from a film. Names are ARKit's (browInnerUp, jawOpen) or MetaHuman's (CTRL_expressions_browRaiseInL); others are listed but not judged.

Per curve: the average over the line, the lowest and highest value, and how much it moves. A muscle that is high on average and hardly moves is *held*: the
face wears it like a mask. That comes from speech-to-face models, which raise the brows for a whole line. Take the average out and keep the movement:
    new = value - 0.8 * average        for brows, lids and the tilt of the head
The limits are our opinion, from faces a person rejected and then accepted."""
import argparse, json, re, statistics as st

KINDS = [("brow", r"brow"), ("lids", r"eye(wide|squint|blink|lid|upper|lower)|squint|blink"), ("cheeks", r"cheek"), ("smile", r"smile|cornerpull|dimple"), ("head", r"head|neck"),
         ("mouth", r"jawopen|mouth|lip|funnel|pucker")]
HELD_AVERAGE, HELD_RANGE = 0.35, 0.25     # above this on average, and inside this range 80% of the time: a mask
WIDE = 0.75                               # a mouth this wide open in normal talk looks shouted


def kind(name):
    n = name.lower().replace("_", "")
    return next((k for k, p in KINDS if re.search(p, n)), "other")


def look(values):
    v = sorted(values); at = lambda share: v[min(int(share * len(v)), len(v) - 1)]
    return {"average": st.fmean(v), "low": v[0], "high": v[-1], "middle80": at(.9) - at(.1)}


def judge(curves):
    """What to look at first, worst first."""
    facts = {n: look(v) for n, v in curves.items() if v}; says = []
    for n, f in facts.items():
        if kind(n) in ("brow", "lids") and f["average"] > HELD_AVERAGE and f["middle80"] < HELD_RANGE: says.append((f["average"], f"{n} is held: {f['average']:.2f} on average and it moves {f['middle80']:.2f}. Take out most of the average, keep the movement"))
        if kind(n) == "head" and abs(f["average"]) > 4: says.append((abs(f["average"]) / 10, f"{n} leans {f['average']:.1f} all the time (degrees?). Take out the average"))
        if re.search("jawopen", n.lower().replace("_", "")) and f["high"] > WIDE: says.append((f["high"] - .5, f"{n} opens to {f['high']:.2f}. Lower the wide mouths by up to 30%"))
    smile = [n for n in curves if kind(n) == "smile"]
    if smile:
        n = max(smile, key=lambda s: max(curves[s], default=0)); on = [i for i, v in enumerate(curves[n]) if v > .3]
        if on:
            # A smile without the eyes is the one everybody sees as false.
            during = lambda k, p=".": max([st.fmean([curves[c][i] for i in on if i < len(curves[c])] or [0]) for c in curves if kind(c) == k and re.search(p, c, re.I)] or [0.0])
            eyes, cheeks, brow = during("lids", "squint|lower|cheek"), during("cheeks"), during("brow", "inner|raisein")
            if max(eyes, cheeks) < .15: says.append((1.0, f"the smile ({n}) is only in the mouth: cheeks {cheeks:.2f}, lower lids {eyes:.2f} while it lasts. Let both follow it, at about half its height"))
            if brow > .3: says.append((.9, f"the inner brows stay up ({brow:.2f}) during the smile: that reads as worry. Lower them"))
    return facts, [s for _, s in sorted(says, reverse=True)]


if __name__ == "__main__":
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("files", nargs="+"); a.add_argument("--from", type=float, default=0, dest="first"); a.add_argument("--to", type=float, dest="last"); a = a.parse_args()
    for path in a.files:
        d = json.load(open(path)); fps = d.get("fps", 30); cut = slice(int(a.first * fps), None if a.last is None else int(a.last * fps))
        facts, says = judge({n: v[cut] for n, v in d["curves"].items()}); print(f"== {path}")
        print(f"{'curve':34}{'average':>9}{'low':>7}{'high':>7}{'moves':>7}")
        for n, f in sorted(facts.items(), key=lambda i: (kind(i[0]) == "other", -abs(i[1]["average"]))):
            if f["high"] - f["low"] > .02 or abs(f["average"]) > .02: print(f"{n[-33:]:34}{f['average']:9.2f}{f['low']:7.2f}{f['high']:7.2f}{f['middle80']:7.2f}")
        for s in says: print(" !", s)
        if not says: print(" nothing is held, and no smile is in the mouth alone")

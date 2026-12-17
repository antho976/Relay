#!/usr/bin/env python3
"""Can every attack of an enemy be dodged, by whom, and what is left of the opening? No engine, no packages.

    python3 -B dodge_check.py                     # an example enemy
    python3 -B dodge_check.py --example > boss.json
    python3 -B dodge_check.py boss.json --set protect=0.25 cost=30
    python3 -B dodge_check.py boss.json --fps 30  # exit code 1 when an attack can't be dodged

Times are seconds from the first frame of the tell. One attack:
  {"name": "two cuts and a slam", "open": 1.4, "hits": [{"at": 0.8, "for": 0.1}, {"at": 1.3, "for": 0.1}, {"at": 2.3, "for": 0.15}]}
A hit may also say
  "readable": when this hit can be told apart (first hit: 0, later ones: when the hit before it ends)
  "clear": centimetres he has to get away to be missed (left out: only the protected time helps)
  "locks": when the enemy stops turning after him (0.2 s before the hit); only ground made after that counts
"open" is how long the enemy can be hit after his last hit ends.
"""
import argparse, json, sys

DODGE = dict(protect=0.30, starts=0.0, whole=0.60, cost=25.0, distance=350.0, moving=0.35,   # protect: how long nothing hurts him
             stamina=100.0, blow=0.45, latency=0.13)          # blow: press of his own attack until it lands
PLAYERS = {"new": 0.45, "okay": 0.35, "good": 0.28}           # reaction to a tell, as in fight_sim.py
EXAMPLE = [
    dict(name="one wide cut", open=1.0, hits=[dict(at=0.70, **{"for": 0.10})]),
    dict(name="two cuts and a slam", open=1.4, hits=[dict(at=0.80, **{"for": 0.10}), dict(at=1.30, **{"for": 0.10}), dict(at=2.30, **{"for": 0.15})]),
    dict(name="fast stab", open=0.5, hits=[dict(at=0.40, **{"for": 0.07})]),
    dict(name="fire all round, half a second", open=2.0, hits=[dict(at=1.20, clear=500, **{"for": 0.50})]),
]


def ready(attack, fps):
    """The hits in frames, with what was left out filled in."""
    hits, before = [], 0.0
    for h in attack["hits"]:
        end = h["at"] + h.get("for", 0.1)
        hits.append(dict(first=round(h["at"] * fps), last=max(round(end * fps) - 1, round(h["at"] * fps)),
                         readable=h.get("readable", before), clear=h.get("clear"), locks=h.get("locks", h["at"] - 0.2) * fps))
        before = end
    return hits


def missed(hit, frame, since, d, fps):
    """Is he safe from this hit in this frame, `since` frames after he pressed dodge?"""
    if since is None:
        return False
    if d["starts"] * fps <= since < (d["starts"] + d["protect"]) * fps:
        return True
    if hit["clear"] is None:
        return False
    pressed, moving = frame - since, d["moving"] * fps
    gone = lambda at: max(0.0, min(1.0, (at - pressed) / moving)) * d["distance"]
    return gone(frame) - gone(max(hit["locks"], pressed)) >= hit["clear"]


def window(hit, d, fps):
    """Every frame in which one press of dodge gets him through this one hit."""
    reach = int((d["starts"] + max(d["protect"], d["whole"])) * fps) + 1
    return [p for p in range(hit["first"] - reach, hit["last"] + 1)
            if all(f >= p and missed(hit, f, f - p, d, fps) for f in range(hit["first"], hit["last"] + 1))]


def through(hits, d, fps, react):
    """The fewest presses that get him through the whole string, none of them before he could have reacted to it."""
    start = round((hits[0]["readable"] + react + d["latency"]) * fps)
    whole, most = max(1, round(d["whole"] * fps)), int(d["stamina"] // d["cost"]) if d["cost"] else 99
    states = {None: ()}                                        # frames since the last press: the presses so far
    for frame in range(min(0, start), hits[-1]["last"] + 1):
        now = [h for h in hits if h["first"] <= frame <= h["last"]]
        after = {}
        for since, presses in states.items():
            since = None if since is None else since + 1
            choices = [(since, presses)]
            if frame >= start and (since is None or since >= whole) and len(presses) < most:
                choices.append((0, presses + (frame,)))
            for s, p in choices:
                if all(missed(h, frame, s, d, fps) for h in now) and (s not in after or len(p) < len(after[s])):
                    after[s] = p
        states = after
    return min(states.values(), key=len) if states else None


def check(attack, d, fps):
    hits, notes = ready(attack, fps), []
    rows = []
    for n, hit in enumerate(hits, 1):
        presses = window(hit, d, fps)
        late = {who: (presses[-1] / fps - hit["readable"] - d["latency"] - react if presses else None) for who, react in PLAYERS.items()}
        rows.append((n, hit, presses, late))
        if not presses:
            notes.append(f"hit {n} can't be dodged: it hurts for {(hit['last'] - hit['first'] + 1) / fps:.2f} s and nothing in the dodge lasts that long")
        elif late["good"] < 0:
            notes.append(f"hit {n} only by knowing it: the last press that works is {-late['good']:.2f} s before even a good player has reacted")
        elif late["new"] < 0:
            notes.append(f"hit {n} is too fast for a new player, by {-late['new']:.2f} s")
        if presses and len(presses) / fps < 0.1:
            notes.append(f"hit {n}: only {1000 * len(presses) / fps:.0f} ms in which the press works")
    way = {who: through(hits, d, fps, react) for who, react in PLAYERS.items()}
    way["by heart"] = through(hits, d, fps, -1.0)              # he knows the attack and presses before he sees it
    if all(row[2] for row in rows) and way["by heart"] is None:
        notes.append("each hit can be dodged, the string can't: the dodge isn't over in time, or the stamina runs out")
    blows = None
    best = next((way[w] for w in ("okay", "good", "by heart") if way[w]), None)
    if best:
        free = max(hits[-1]["last"] + 1, best[-1] + d["whole"] * fps) / fps
        left = (hits[-1]["last"] + 1) / fps + attack.get("open", 0) - free
        blows = left / d["blow"]
        if blows < 1:
            notes.append(f"nothing to win: {max(left, 0):.2f} s are left of the opening, his blow needs {d['blow']:.2f}")
        if len(best) * d["cost"] > 0.75 * d["stamina"]:
            notes.append(f"dodging it takes {len(best) * d['cost']:.0f} of {d['stamina']:.0f} stamina")
    return rows, way, blows, notes


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("file", nargs="?", help="JSON: a list of attacks")
    a.add_argument("--example", action="store_true", help="print the example as JSON")
    a.add_argument("--set", nargs="*", default=[], metavar="NAME=VALUE", help=", ".join(DODGE))
    a.add_argument("--fps", type=float, default=60)
    o = a.parse_args()
    if o.example:
        print(json.dumps(EXAMPLE, indent=1)); return 0
    d = dict(DODGE)
    for s in o.set:
        k, _, v = s.partition("=")
        if k not in d:
            a.error(f"unknown name {k}; known: {', '.join(d)}")
        d[k] = float(v)
    attacks, bad = json.load(open(o.file)) if o.file else EXAMPLE, 0
    for attack in attacks:
        rows, way, blows, notes = check(attack, d, o.fps)
        bad += any("can't" in n for n in notes)
        print(attack["name"])
        for n, hit, presses, late in rows:
            when = f"press {presses[0] / o.fps:5.2f} to {presses[-1] / o.fps:.2f} s ({1000 * len(presses) / o.fps:.0f} ms)" if presses else "no press works"
            spare = "   to spare: " + ", ".join(f"{who} {t:+.2f}" for who, t in late.items()) if presses else ""
            print(f"  hit {n} at {hit['first'] / o.fps:.2f} s   {when}{spare}")
        print("  whole string: " + ", ".join(f"{who} {f'{len(w)} dodges' if w else 'no'}" for who, w in way.items()) + (f"; then {max(blows, 0):.1f} blows fit into the opening" if blows is not None else ""))
        for note in notes:
            print("  ! " + note)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())

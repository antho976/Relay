#!/usr/bin/env python3
"""What do the checks miss? Sound models, each spoiled in the ways of ways.py, and what `check` says of them that it did not say of the sound one.

    spoil.py <program> <out.json> <model.glb ..> [ways=a,b] [keep=<folder>] [jobs=4] [root=<folder>]
    spoil.py table <out.json> [before.json]      the table: told, unclear, silent
    spoil.py alarms <program> <out.json> <model.glb ..>    all that is said of sound ones, by check

told: a finding that would be looked for, with its place or its part; unclear: something new is said, but not that, or not where, or only to who asks
(`maybe`); silent: not a word. A model that has not what a harm needs is left out of its line. The models are made by sound.star, or fetched (79.md)."""
import collections, json, math, multiprocessing, os, re, subprocess, sys, tempfile, traceback
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ways
from glb import Glb


def asked(program, path):
    r = subprocess.run([program, "--local", "--root", os.path.dirname(path), "check", os.path.basename(path)], capture_output=True, text=True, timeout=300, env={**os.environ, "RELAY_ART_GPU": "0"})
    try: v = json.loads(r.stdout)
    except ValueError: return {"broken": (r.stdout + r.stderr)[-300:]}, []
    l = []
    if v.get("error"): l.append(("error", v["error"], False))
    def one(f, clip=""):
        if isinstance(f, str):
            c, _, m = f.partition(": ")
            l.append((c.replace("ERROR ", ""), m, False))
        else: l.append((f.get("check", "?"), clip + f.get("message", "") + " " + " ".join(f.get("of", [])), False))
    for f in v.get("findings", []): one(f)
    for c in v.get("clips", []):
        for f in c.get("findings", []) if isinstance(c, dict) else []: one(f, c.get("clip", "") + ": ")
    s = v.get("shape", v)
    if s is not v:
        for f in s.get("findings", []): one(f)
    for c in s.get("maybe", "").split(": more=")[0].split(", "):
        if c: l.append((c, "", True))
    return v, l


def judge(sound, now, wants, truth, big, alone):
    # The same words with other numbers are the same thing said again, unless it is what is looked for.
    def bare(m): return re.sub(r"-?\d[\d.e+-]*", "#", m)
    was, alike = {(c, m) for c, m, _ in sound}, {(c, bare(m)[:60]) for c, m, _ in sound}
    new = [(c, m, q) for c, m, q in now if (c, m) not in was and (c in wants or (c, bare(m)[:60]) not in alike)]
    if not new: return "silent", []
    def right(m):
        if any(w.lower() in m.lower() for w in truth["of"]): return True
        for p in re.findall(r"[(\[](-?[\d.e-]+), (-?[\d.e-]+), (-?[\d.e-]+)[)\]]", m):
            for a in truth["at"]:
                if math.dist([float(x) for x in p], a) < .1 * big: return True
            if truth["at"] and all(min(a[k] for a in truth["at"]) - .03 * big < float(p[k]) < max(a[k] for a in truth["at"]) + .03 * big for k in range(3)): return True
        return not truth["at"] and (alone or not truth["of"])
    if any(c in wants and not q and right(m) for c, m, q in new): return "told", [f"{c}: {m}" for c, m, q in new if c in wants and not q]
    return "unclear", [f"{c}: {m}" if not q else f"maybe {c}" for c, m, q in new]


def spoiled(job):
    program, path, only, keep = job
    out, name = {}, os.path.splitext(os.path.basename(path))[0]
    with tempfile.TemporaryDirectory() as d:
        base = None
        for way, ready, harm, sees, wants in ways.WAYS:
            if only and way not in only: continue
            try:
                g = Glb(path)
                x = ready(g)
                if x is None: continue
                if ready is ways.nothing:
                    if base is None: g.write(f"{d}/{name}.glb"); base = asked(program, f"{d}/{name}.glb")[1]
                    sound = base
                else: g.write(f"{d}/{name}.glb"); sound = asked(program, f"{d}/{name}.glb")[1]
                g = Glb(path)
                truth = harm(g, None if ready is ways.nothing else ready(g))
                if truth is None: continue
                at = f"{keep or d}/{name}@{way}.glb" if keep else f"{d}/{name}.glb"
                g.write(at)
                v, now = asked(program, at)
                if keep: now = [(c, m.replace(f"{name}@{way}", name), q) for c, m, q in now]
                if "broken" in v: out[way] = ["BROKEN", [v["broken"]], truth]; continue
                verdict, said = judge(sound, now, wants.split(), truth, ways.big_of(Glb(path)), len(Glb(path).doc.get("materials", [])) < 2)
                out[way] = [verdict, said, truth]
            except Exception: out[way] = ["SCRIPT", [traceback.format_exc()[-600:]], None]
    return name, out


def table(new, old=None):
    names = [w[0] for w in ways.WAYS]
    def of(r, w): return collections.Counter(m[w][0] for m in r.values() if w in m)
    print("| spoiled so | a player sees | models | told | unclear | silent |" + (" told before |" if old else ""))
    print("|---|---|---|---|---|---|" + ("---|" if old else ""))
    all_ = collections.Counter(); was = collections.Counter()
    for w, _, _, sees, _ in ways.WAYS:
        c = of(new, w); n = sum(c.values()); all_ += c
        if old: b = of(old, w); was += b
        bad = {k: v for k, v in c.items() if k not in ("told", "unclear", "silent")}
        if n: print(f"| {w} | {sees} | {n} | {c['told']} | {c['unclear']} | {c['silent']} |" + (f" {b['told']} |" if old else "") + (f" {bad}" if bad else ""))
    print(f"| all | | {sum(all_.values())} | {all_['told']} | {all_['unclear']} | {all_['silent']} |" + (f" {was['told']} |" if old else ""))


def alarm(job):
    program, path = job
    v, l = asked(program, path)
    return path, l if "broken" not in v else [("BROKEN", v["broken"], False)]


def main(a):
    if a[0] == "table": return table(*(json.load(open(p)) for p in a[1:]))
    said = dict(x.split("=", 1) for x in a if re.match(r"(ways|keep|jobs)=", x))
    a = [x for x in a if not re.match(r"(ways|keep|jobs)=", x)]
    alarms = a[0] == "alarms"
    if alarms: a = a[1:]
    program, out, files = os.path.abspath(a[0]), a[1], [os.path.abspath(p) for p in a[2:]]
    with multiprocessing.Pool(int(said.get("jobs", 4))) as pool:
        if alarms:
            r = dict(pool.imap_unordered(alarm, [(program, p) for p in files], 1))
            json.dump(r, open(out, "w"), indent=1)
            n = collections.Counter(c for l in r.values() for c in {(c + " (maybe)" if q else c) for c, _, q in l})
            print(f"{len(r)} files; said of how many:", ", ".join(f"{c} {k}" for c, k in n.most_common()))
            return
        keep = said.get("keep")
        if keep: os.makedirs(keep, exist_ok=True)
        r = dict(pool.imap_unordered(spoiled, [(program, p, set(said["ways"].split(",")) if "ways" in said else None, keep and os.path.abspath(keep)) for p in files], 1))
    json.dump(r, open(out, "w"), indent=1)
    table(r)


if __name__ == "__main__": main(sys.argv[1:])

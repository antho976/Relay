#!/usr/bin/env python3
"""tune.py make|run <work folder> [program] [subject ..]: the good and the spoilt models of subjects/, and how often `eye` is right.

make: writes a recipe for each subject and fault and builds them as .glb. run: asks `eye` of every .glb there, and counts: of the spoilt
ones how many have their own fault among the three told; of the good ones what is told of them at all."""
import concurrent.futures as cf, json, os, re, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__))
TOOL = os.path.join(HERE, "../../../target/relay-art")
SAID = {"blank": "blank", "blotch": "blotches", "wear": "edge lines", "enters": "enters", "twins": "twins", "corners": "corners", "sharp": "sharp", "grain": "ignores form", "smear": "ignores form", "dark": "dark", "even": "one colour"}
MATS = {}
def read(p): return open(p, encoding="utf-8").read()
def call(tool, root, *words):
    r = subprocess.run([tool, "--local", "--root", root, *words], capture_output=True, text=True, env=dict(os.environ, RELAY_ART_GPU="0"))
    try: return json.loads(r.stdout.strip().splitlines()[-1])
    except (IndexError, ValueError): return {"ok": False, "error": (r.stdout + r.stderr)[-600:]}
def make(work, tool, only):
    jobs = []
    for f in sorted(os.listdir(HERE + "/subjects")):
        name, text = f[:-5], read(f"{HERE}/subjects/{f}")
        if only and name not in only: continue
        has = re.search(r"^HAS = (.*)$", text, re.M)
        d = f"{work}/{name}"
        os.makedirs(d, exist_ok=True)
        for fault in ["good"] + eval(has.group(1)):
            open(f"{d}/{fault}.star", "w").write(read(HERE + "/common.star") + "\n" + text + f'\na = Asset("SM_{name}_{fault}")\nmake(a, "{fault}")\npaint(a, MATS, "{fault}", SIZE, UNIT)\n')
            jobs.append((d, fault))
    def one(j): return j, call(tool, j[0], "export", j[1] + ".star", "out")
    with cf.ThreadPoolExecutor(3) as pool:
        for (d, fault), a in pool.map(one, jobs):
            if not a.get("ok"): print("not made:", d, fault, str(a.get("error"))[:400])
def run(work, tool, only):
    right, all_, false, good, rows = {}, {}, {}, 0, []
    files = [(s, f) for s in sorted(os.listdir(work)) if os.path.isdir(f"{work}/{s}/out") and (not only or s in only) for f in sorted(os.listdir(f"{work}/{s}/out")) if f.endswith(".glb") and "_LOD" not in f]
    def one(j): return j, call(tool, work, "eye", f"{j[0]}/out/{j[1]}", "numbers=true")
    with cf.ThreadPoolExecutor(3) as pool:
        for (s, f), a in pool.map(one, files):
            fault = f[:-4].split("_")[-1]
            told = [x["wrong"] for x in a.get("finds", [])] if a.get("ok") else ["ERROR " + str(a)[:200]]
            if fault == "good":
                good += 1
                for t in told: false[t] = false.get(t, 0) + 1
            else:
                all_[fault] = all_.get(fault, 0) + 1
                right[fault] = right.get(fault, 0) + (SAID[fault] in told)
            own = SAID.get(fault)
            num = a.get("numbers", {}).get(own, "").split(" ")[0] if own else ""
            rows.append(f"{s:10} {fault:8} {'ok ' if (own in told or (not own and not told)) else '-- '} {num:8} {told}")
            if os.environ.get("ALL"): rows.append("    " + "  ".join(f"{k}={v.split(' ')[0]}" for k, v in a.get("numbers", {}).items()))
    print("\n".join(rows))
    print("found:", ", ".join(f"{k} {right[k]} of {all_[k]}" for k in sorted(all_)), f"= {sum(right.values())} of {sum(all_.values())}")
    print(f"false on {good} good ones:", false or "none")
if __name__ == "__main__":
    what, work, rest = sys.argv[1], os.path.abspath(sys.argv[2]), sys.argv[3:]
    tool = os.path.abspath(rest.pop(0)) if rest and "/" in rest[0] else TOOL
    {"make": make, "run": run}[what](work, tool, rest)

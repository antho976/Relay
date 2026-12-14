#!/usr/bin/env python3
"""Read Unreal CSV profiles and compare two settings fairly. Standard library only.

  csvperf.py show    run.csv [--skip 10] [--budget 33.3]
  csvperf.py compare --a A1.csv A2.csv A3.csv --b B1.csv B2.csv B3.csv [--skip 10]
  csvperf.py ab      run.csv r.Some.CVar [--settle 60] [--skip 10]

--skip drops warm-up seconds from the start. "compare" calls a difference real only when every A run lies on
the same side of every B run and the gap is larger than the spread inside A and inside B.
"ab" reads a capture made with -csvABTest and compares neighbouring blocks.
"""
import argparse, csv, statistics as st

MAIN = ["FrameTime", "GPUTime", "GameThreadTime", "RenderThreadTime", "RHIThreadTime"]


def load(path, skip):
    with open(path, newline="", errors="replace") as f:
        rows = [r for r in csv.reader(f) if r]
    meta = {}
    if rows and any(c.startswith("[") and c.endswith("]") for c in rows[-1][::2]):
        meta = dict(zip((c.strip("[]").lower() for c in rows[-1][::2]), rows[-1][1::2]))
        rows.pop()
    # A finished capture repeats the complete header at the end. A killed run only has the first one.
    if "hasheaderrowatend" in meta:
        head, rows = rows[-1], rows[1:-1]
    else:
        print(f"! {path}: no closing header, so the run was cut off; late columns are unnamed")
        head, rows = rows[0], rows[1:]
    ft, t, out = head.index("FrameTime"), 0.0, []
    for r in rows:
        d = {}
        for name, v in zip(head, r):
            try:
                d[name] = float(v)
            except ValueError:
                if name == "EVENTS" and v:
                    d[name] = v
        if "FrameTime" not in d:
            continue
        t += d["FrameTime"] / 1000
        if t > skip:
            d["_t"] = t
            out.append(d)
    if not out:
        raise SystemExit(f"{path}: nothing left after --skip {skip}")
    return out, meta


def pct(v, p):
    v = sorted(v)
    return v[min(len(v) - 1, int(p / 100 * len(v)))]


def col(rows, name):
    return [r[name] for r in rows if name in r]


def passes(rows):
    """GPU pass columns. They exist only when the game ran with -csvGpuStats."""
    return sorted({k for r in rows for k in r if k.startswith("GPU/")})


def stats(rows):
    s = {}
    for n in MAIN:
        v = col(rows, n)
        if v:
            s[n + " p50"] = st.median(v)
    f = col(rows, "FrameTime")
    s["FrameTime p95"], s["FrameTime p99"], s["FrameTime max"] = pct(f, 95), pct(f, 99), max(f)
    for n in passes(rows):
        s[n] = st.fmean(r.get(n, 0.0) for r in rows)  # a pass that did not run in a frame counts as 0
    return s


def show(a):
    rows, _ = load(a.file, a.skip)
    s = stats(rows)
    for k, v in s.items():
        if not k.startswith("GPU/"):
            print(f"{k:24}{v:9.2f} ms")
    f = col(rows, "FrameTime")
    print(f"over {a.budget} ms: {100 * sum(x > a.budget for x in f) / len(f):.1f}% of {len(f)} frames")
    for n in ("DynamicResolutionPercentage", "PhysicalUsedMB", "ShadowCacheUsageMB", "RenderTargetPoolSize"):
        v = col(rows, n)
        if v:
            print(f"{n:30}min {min(v):.0f}  median {st.median(v):.0f}  max {max(v):.0f}")
    gpu = sorted(((v, k) for k, v in s.items() if k.startswith("GPU/")), reverse=True)
    print("\nGPU passes, mean ms" if gpu else "\nno GPU pass columns: start the game with -csvGpuStats")
    for v, k in gpu[:20]:
        print(f"  {k[4:]:34}{v:7.2f}")
    med = st.median(f)
    bad = sorted((r for r in rows if r["FrameTime"] > max(2 * med, a.budget)), key=lambda r: -r["FrameTime"])
    print(f"\nhitches (over twice the median and over budget): {len(bad)}")
    for r in bad[:10]:
        print(f"  {r['_t']:7.2f} s {r['FrameTime']:7.1f} ms  GT {r.get('GameThreadTime', 0):.1f} RT {r.get('RenderThreadTime', 0):.1f} "
              f"GPU {r.get('GPUTime', 0):.1f}  PSO misses {r.get('PSO/PSOMisses', 0) + r.get('PSO/PSOComputeMisses', 0):.0f} "
              f"sync load {r.get('Exclusive/GameThread/FlushAsyncLoading', 0):.1f} ms {r.get('EVENTS', '')[:60]}")


def compare(a):
    A = [stats(load(f, a.skip)[0]) for f in a.a]
    B = [stats(load(f, a.skip)[0]) for f in a.b]
    if min(len(A), len(B)) < 2:
        print("! one run per side shows no noise. Use three.")
    keys = [k for k in dict.fromkeys(k for s in A + B for k in s)]
    print(f"{'':34}{'A':>8}{'B':>8}{'B-A':>8}{'noise':>8}  verdict")
    res = []
    for k in keys:
        x, y = [s.get(k, 0.0) for s in A], [s.get(k, 0.0) for s in B]
        noise = max(max(x) - min(x), max(y) - min(y))
        d = st.median(y) - st.median(x)
        apart = max(x) < min(y) or max(y) < min(x)
        real = min(len(x), len(y)) > 1 and apart and abs(d) > noise
        res.append((k, st.median(x), st.median(y), d, noise, "REAL" if real else "-"))
    main = [r for r in res if not r[0].startswith("GPU/")]
    gpu = sorted((r for r in res if r[0].startswith("GPU/")), key=lambda r: -abs(r[3]))[:15]
    for k, x, y, d, n, v in main + gpu:
        print(f"{k:34}{x:8.2f}{y:8.2f}{d:+8.2f}{n:8.2f}  {v}")


def ab(a):
    rows, _ = load(a.file, a.skip)
    name = next((k for k in rows[0] if k.lower() == a.cvar.lower()), None)
    if not name:
        raise SystemExit(f"no column {a.cvar}: was the game started with -csvABTest=\"{a.cvar}=0,1\"?")
    blocks, cur = [], []
    for r in rows:
        if cur and r.get(name) != cur[-1].get(name):
            blocks.append(cur); cur = []
        cur.append(r)
    blocks = [(b[0][name], b[a.settle:]) for b in blocks[1:] if len(b) > a.settle + 10]  # first block may be partial
    vals = sorted({v for v, _ in blocks})
    if len(vals) != 2:
        raise SystemExit(f"need exactly two values with whole blocks, found {vals}")
    print(f"{name}: {vals[0]:g} against {vals[1]:g}, {len(blocks)} blocks, {a.settle} frames dropped after each switch")
    for n in ["GPUTime", "FrameTime", "GameThreadTime", "RenderThreadTime"] + passes(rows):
        m = [(v, st.fmean(r.get(n, 0.0) for r in b)) for v, b in blocks]
        d = [(y - x) if v == vals[0] else (x - y) for (v, x), (w, y) in zip(m, m[1:]) if v != w]
        if len(d) < 4 or (n.startswith("GPU/") and abs(st.median(d)) < 0.05):
            continue
        same = max(sum(x > 0 for x in d), sum(x < 0 for x in d)) / len(d)
        print(f"  {n:34}{st.median(d):+7.2f} ms   {100 * same:3.0f}% of {len(d)} pairs agree  {'REAL' if same >= .85 and len(d) >= 8 else '-'}")


p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
sub = p.add_subparsers(dest="cmd", required=True)
q = sub.add_parser("show"); q.add_argument("file"); q.add_argument("--budget", type=float, default=33.3); q.set_defaults(fn=show)
q2 = sub.add_parser("compare"); q2.add_argument("--a", nargs="+", required=True); q2.add_argument("--b", nargs="+", required=True); q2.set_defaults(fn=compare)
q3 = sub.add_parser("ab"); q3.add_argument("file"); q3.add_argument("cvar"); q3.add_argument("--settle", type=int, default=60); q3.set_defaults(fn=ab)
for x in (q, q2, q3):
    x.add_argument("--skip", type=float, default=10, help="warm-up seconds to drop")
if __name__ == "__main__":
    args = p.parse_args()
    args.fn(args)

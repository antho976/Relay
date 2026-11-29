"""Median / p95 / max over the runs in outputs/leaf-2026-11-28/runs/desktop/*.jsonl."""
import glob, json, os, statistics as st, sys

D = sys.argv[1] if len(sys.argv) > 1 else "outputs/leaf-2026-11-28/runs/desktop"

def q(v):
    v = sorted(x for x in v if x is not None and x >= 0)
    if not v:
        return "n/a"
    return f"{st.median(v):.1f} / {v[round(.95 * (len(v) - 1))]:.1f} / {v[-1]:.1f} (n={len(v)})"

def rows(name):
    p = os.path.join(D, name)
    return [json.loads(l) for l in open(p)] if os.path.exists(p) else []

def show(name, keys):
    r = rows(name)
    if not r:
        return
    print(f"\n## {name} ({len(r)} runs) median / p95 / max")
    for k in keys:
        vals = [x.get(k) if not isinstance(x.get(k), dict) else None for x in r]
        if "." in k:
            a, b = k.split(".")
            vals = [x.get(a, {}).get(b) for x in r]
        print(f"  {k:24s} {q(vals)}")

FR = ["frames", "total_p50", "total_p95", "total_p99", "total_max", "app_p50", "app_p95", "app_max", "up_max", "gpu_p50", "gpu_p95", "over_8ms", "over_16ms", "upload_mb", "max_insts", "cpu_ms", "vmhwm_mb"]
COLD = ["gfx_init_ms", "app_new_ms", "first_frame_ms", "library_frame_ms", "settled_ms", "main_to_settled_ms", "cpu_ms", "vmhwm_mb", "uploaded_mb", "frames", "total_max", "app_max", "up_max"]
for f in ["cold.jsonl", "cold-warmcache.jsonl", "scale165-cold.jsonl", "scale165-cold-warmcache.jsonl"]:
    show(f, COLD)
for f in ["home-scroll.jsonl", "home-scroll-cold.jsonl", "scale165-scroll-home.jsonl", "scale165-scroll-following.jsonl", "scale165-scroll-updates.jsonl"]:
    show(f, ["open_settle_ms", "scroll_cpu_ms", "series"] + FR)
for f in ["space-tabs.jsonl", "scale165-space-tabs.jsonl"]:
    r = rows(f)
    if r:
        allt = [t for x in r for t in x["tab_settle_ms_first_frame_us"]]
        first = [t[1] for t in allt if True]
        print(f"\n## {f} ({len(r)} runs): tab switch settle ms {q([t[1] for t in allt])}; first frame µs {q([t[2] for t in allt])}")
        show(f, FR)
r = rows("series.jsonl")
if r:
    allt = [t for x in r for t in x["open_loaded_ms_settled_ms_first_frame_us"]]
    print(f"\n## series.jsonl: first open loaded ms {q([t[1] for t in allt[::6]])}; reopen loaded ms {q([t[1] for x in r for t in x['open_loaded_ms_settled_ms_first_frame_us'][2:]])}; settled ms {q([t[2] for t in allt])}; first frame µs {q([t[3] for t in allt])}")
    show("series.jsonl", FR)
show("search.jsonl", ["after_typing_settle_ms"] + FR)
r = rows("reader-cold.jsonl")
if r:
    show("reader-cold.jsonl", ["first_page_ms", "blank_frames", "scroll_frames_seen", "peak_rss_mb", "vmhwm_mb"] + ["scroll." + k for k in ["frames", "total_p50", "total_p95", "total_p99", "total_max", "app_p50", "app_p95", "app_max", "up_max", "gpu_p95", "over_8ms", "over_16ms", "upload_mb"]])
show("idle.jsonl", ["frames_drawn", "process_cpu_ms", "secs"])
for l in rows("api.jsonl"):
    print(f"\n## api {l['tag']} n={l['n']}")
    for k, v in l["endpoints"].items():
        print(f"  {k:30s} p50 {v['p50']:7.2f}  p95 {v['p95']:7.2f}  p99 {v['p99']:7.2f}  max {v['max']:7.2f}  {v['codes']} {v['bytes']} B")
for l in rows("gql.jsonl"):
    print("\n## suwayomi manga(id) query:", l)
for l in rows("server-pass.jsonl"):
    print("\n## server pass:", l)

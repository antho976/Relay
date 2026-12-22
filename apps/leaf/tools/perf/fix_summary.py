"""Before/after tables from outputs/leaf-2026-11-28/runs/fixes: medians over runs, p95 across runs."""
import json, os, sys, statistics as st
D = sys.argv[1] if len(sys.argv) > 1 else "outputs/leaf-2026-11-28/runs/fixes"
def rows(n):
    p = os.path.join(D, n)
    return [json.loads(l) for l in open(p) if l.strip()] if os.path.exists(p) else []
def q(v):
    v = sorted(x for x in v if x is not None and x >= 0)
    return "n/a" if not v else f"{st.median(v):.1f} / {v[round(.95 * (len(v) - 1))]:.1f} (n={len(v)})"
lib = rows("library.jsonl")
for data in sorted({r["tag"].split(":", 1)[1] for r in lib}):
    print(f"\n## /v1/library, {data}: median of runs' p50 / their max")
    for b in ["base", "new"]:
        rr = [r for r in lib if r["tag"] == f"{b}:{data}"]
        if not rr: continue
        g = lambda f: [f(r) for r in rr]
        print(f"  {b:4s} p50 {q(g(lambda r: r['library_ms']['p50']))}  p95 {q(g(lambda r: r['library_ms']['p95']))}  server cpu/req {q(g(lambda r: r['server_cpu_ms_per_req']))}"
              f"  suwayomi cpu/req {q(g(lambda r: r['suwayomi_cpu_ms_per_req']))}  status alone p50 {q(g(lambda r: r['status_alone_ms']['p50']))}  during p95 {q(g(lambda r: r['status_during_library_ms']['p95']))}")
for f, keys in [("app-cold.jsonl", ["app_new_ms", "first_frame_ms", "library_frame_ms", "spot_fits_known_ms", "spot_picture_ms", "settled_ms", "cpu_ms", "uploaded_mb"]),
                ("app-following.jsonl", ["open_settle_ms", "scroll_cpu_ms", "upload_mb", "up_max", "total_p95", "total_max", "over_8ms", "over_16ms", "vmhwm_mb", "cpu_ms"]),
                ("app-fonts.jsonl", ["canvas_all_faces_p50_ms", "app_new_ms", "first_serif_text_ms"])]:
    r = rows(f)
    if not r: continue
    print(f"\n## {f}: median / p95 over runs")
    for k in keys:
        print(f"  {k:22s} base {q([x.get(k) for x in r if x['bin'] == 'base']):28s} new {q([x.get(k) for x in r if x['bin'] == 'new'])}")
for l in rows("gql-batch.jsonl"): print("\n## suwayomi direct:", l)
for l in rows("kv-prefix.jsonl"): print("\n## kv prefix:", l)

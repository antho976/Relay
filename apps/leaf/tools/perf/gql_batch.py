"""Suwayomi straight (no proxy): what /v1/library asks of it at 165 series and 55 linked copies
(220 series, alternating the two local ones, 350 and 84 chapters), one request per series as
before vs aliased requests of 40 as now. The query text is leaf-server's own (suwa.rs).
  python3 gql_batch.py SUWA_RS ROUNDS SUWA_PID"""
import json, re, sys, time, urllib.request, statistics as st
src = open(sys.argv[1]).read(); rounds = int(sys.argv[2]); wpid = sys.argv[3]
MF = re.search(r'const MANGA_FIELDS: &str = "([^"]+)"', src).group(1)
CF = re.search(r'const CHAPTER_FIELDS: &str = "([^"]+)"', src).group(1)
U = "http://127.0.0.1:4567/api/graphql"
def cpu():
    f = open(f"/proc/{wpid}/stat").read().rsplit(")", 1)[1].split(); return (int(f[11]) + int(f[12])) * 10
def gql(q, v):
    r = urllib.request.Request(U, data=json.dumps({"query": q, "variables": v}).encode(), headers={"content-type": "application/json"})
    with urllib.request.urlopen(r, timeout=120) as x:
        d = json.loads(x.read()); assert not d.get("errors"), d["errors"]; return d["data"]
ids = [[4, 26][i % 2] for i in range(220)]
one = f"query($id:Int!){{ manga(id:$id){{ {MF} chapters {{ nodes {{ {CF} }} }} }} }}"
def single():
    for i in ids: gql(one, {"id": i})
def batched():
    for c in range(0, len(ids), 40):
        ch = ids[c:c + 40]
        q = "query(" + ",".join(f"$i{i}:Int!" for i in range(len(ch))) + "){ " + " ".join(f"m{i}: manga(id:$i{i}){{ {MF} chapters {{ nodes {{ {CF} }} }} }}" for i in range(len(ch))) + " }"
        d = gql(q, {f"i{i}": v for i, v in enumerate(ch)}); assert len(d) == len(ch)
out = {}
for name, f in [("single", single), ("batched", batched)] * rounds:
    c0 = cpu(); t = time.perf_counter(); f(); ms = (time.perf_counter() - t) * 1e3
    out.setdefault(name, []).append((ms, cpu() - c0))
print(json.dumps({k: {"wall_ms_p50": round(st.median(x[0] for x in v), 1), "wall_ms_max": round(max(x[0] for x in v), 1), "suwayomi_cpu_ms_p50": st.median(x[1] for x in v), "n": len(v)} for k, v in out.items()}))

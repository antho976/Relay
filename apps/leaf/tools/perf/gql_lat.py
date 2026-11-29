# Suwayomi's manga(id) query as leaf-server sends it (suwa.rs MANGA_FIELDS + chapters), timed.
import json, re, sys, time, urllib.request, statistics as st
src = open(sys.argv[1]).read()
def const(name):
    m = re.search(r'const ' + name + r': &str = "(.*?)";', src, re.S); return m.group(1) if m else ""
MF, CF = const("MANGA_FIELDS"), const("CHAPTER_FIELDS")
q = "query($id:Int!){ manga(id:$id){ %s chapters { nodes { %s } } } }" % (MF, CF)
out = {}
for mid in (4, 26):
    lat = []
    for i in range(int(sys.argv[2]) if len(sys.argv) > 2 else 100):
        t = time.perf_counter()
        r = urllib.request.urlopen(urllib.request.Request("http://127.0.0.1:4567/api/graphql", data=json.dumps({"query": q, "variables": {"id": mid}}).encode(), headers={"content-type": "application/json"}), timeout=30).read()
        lat.append((time.perf_counter() - t) * 1e3)
    lat.sort(); d = json.loads(r)
    n = len(((d.get("data") or {}).get("manga") or {}).get("chapters", {}).get("nodes", []))
    out[mid] = {"chapters": n, "bytes": len(r), "p50": round(st.median(lat), 2), "p95": round(lat[int(.95 * (len(lat) - 1))], 2), "err": str(d.get("errors"))[:200] if d.get("errors") else None}
print(json.dumps(out))

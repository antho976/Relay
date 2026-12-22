# Closed-loop latency of leaf-server's hot endpoints (service time, one request at a time).
import json, sys, time, urllib.request, statistics as st
B = "http://127.0.0.1:4580"
N = int(sys.argv[1]) if len(sys.argv) > 1 else 200
tag = sys.argv[2] if len(sys.argv) > 2 else "idle"
def get(p):
    t = time.perf_counter()
    try:
        with urllib.request.urlopen(B + p, timeout=30) as r:
            b = r.read(); code = r.status
    except urllib.error.HTTPError as e:
        b = e.read(); code = e.code
    return (time.perf_counter() - t) * 1e3, code, len(b)
d = json.loads(urllib.request.urlopen(B + "/v1/series/1").read())
ch = [c for c in d["chapters"] if c.get("downloaded")]
cid = ch[0]["id"]
pages = json.loads(urllib.request.urlopen(B + f"/v1/chapters/{cid}/pages").read())
npages = pages["count"] if isinstance(pages, dict) and "count" in pages else len(pages)
eps = ["/v1/status", "/v1/library", "/v1/updates", "/v1/recs", "/v1/events", "/v1/series/1", "/v1/series/2",
       f"/v1/chapters/{cid}/pages", f"/v1/chapters/{cid}/pages/0", f"/v1/chapters/{cid}/thumb", "/v1/series/1/cover"]
out = {"tag": tag, "n": N, "chapter": cid, "pages": npages, "endpoints": {}}
for p in eps:
    get(p)  # warm
    lat = []; codes = set(); size = 0
    for i in range(N):
        q = p if "/pages/0" not in p else p.replace("/pages/0", f"/pages/{i % max(npages,1)}")
        ms, code, sz = get(q); lat.append(ms); codes.add(code); size = sz
    lat.sort()
    out["endpoints"][p] = {"p50": round(st.median(lat), 2), "p95": round(lat[int(.95 * (N - 1))], 2), "p99": round(lat[int(.99 * (N - 1))], 2), "max": round(lat[-1], 2), "codes": sorted(codes), "bytes": size}
print(json.dumps(out))

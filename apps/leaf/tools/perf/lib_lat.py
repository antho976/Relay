"""/v1/library at scale (closed loop, service time): N requests one at a time with leaf-server's and
Suwayomi's CPU across them, then /v1/status alone and while /v1/library runs without a break (the
store lock everything waits on).  python3 lib_lat.py PORT N SERVER_PID SUWA_PID TAG"""
import json, sys, threading, time, urllib.request, statistics as st
port, n, spid, wpid, tag = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3], sys.argv[4], sys.argv[5]
B = f"http://127.0.0.1:{port}"
TCK = 100
def cpu(pid):
    f = open(f"/proc/{pid}/stat").read().rsplit(")", 1)[1].split()
    return (int(f[11]) + int(f[12])) * 1000 / TCK
def get(p):
    t = time.perf_counter()
    with urllib.request.urlopen(B + p, timeout=120) as r:
        b = r.read()
    return (time.perf_counter() - t) * 1e3, b
def q(v):
    v = sorted(v)
    return {"p50": round(st.median(v), 2), "p95": round(v[round(.95 * (len(v) - 1))], 2), "max": round(v[-1], 2)}
_, body = get("/v1/library"); series = len(json.loads(body))
s0, w0 = cpu(spid), cpu(wpid)
lib = [get("/v1/library")[0] for _ in range(n)]
s1, w1 = cpu(spid), cpu(wpid)
alone = [get("/v1/status")[0] for _ in range(200)]
stop = False
def hammer():
    while not stop:
        get("/v1/library")
th = threading.Thread(target=hammer); th.start(); time.sleep(0.2)
during = [get("/v1/status")[0] for _ in range(200)]
stop = True; th.join()
print(json.dumps({"tag": tag, "series": series, "bytes": len(body), "library_ms": q(lib), "server_cpu_ms_per_req": round((s1 - s0) / n, 2),
                  "suwayomi_cpu_ms_per_req": round((w1 - w0) / n, 2), "status_alone_ms": q(alone), "status_during_library_ms": q(during)}))

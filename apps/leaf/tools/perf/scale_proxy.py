"""A proxy in front of the local leaf-server that makes its 2-series library look like N series
(for client-side scale runs only: Home, My space, Following at the owner's size).

Series ids 1..N: id k is a copy of base series ((k-1) % 2) + 1 with its own title, dates, bell,
place and shelf. /v1/series/{k} and /v1/series/{k}/cover answer from the base series; the rest
passes through unchanged.  python3 scale_proxy.py N PORT  (upstream 127.0.0.1:4580)
"""
import json, random, re, sys, urllib.request, urllib.error
from http.server import ThreadingHTTPServer, BaseHTTPRequestHandler

N = int(sys.argv[1]); PORT = int(sys.argv[2]); UP = "http://127.0.0.1:4580"
rng = random.Random(7)
WORDS = "Return Shadow Sword Tower Regression Hunter King Demon Saint Healer Mage Necromancer Player Dungeon Farmer Knight Emperor Blade Archmage Clan".split()

def up(path, method="GET", body=None):
    req = urllib.request.Request(UP + path, data=body, method=method, headers={"content-type": "application/json"})
    try:
        with urllib.request.urlopen(req, timeout=60) as r:
            return r.status, r.headers.get("content-type", "application/json"), r.read()
    except urllib.error.HTTPError as e:
        return e.code, e.headers.get("content-type", "application/json"), e.read()

base = {}
def base_series():
    if not base:
        lib = json.loads(up("/v1/library")[2])
        for s in lib:
            base[s["id"]] = s
    return base

def clone(k):
    b = base_series()
    ids = sorted(b)
    src = dict(b[ids[(k - 1) % len(ids)]])
    r = random.Random(k)
    src["id"] = k
    src["title"] = f"{r.choice(WORDS)} of the {r.choice(WORDS)} {k}"
    day = 86_400_000
    now = 1_795_900_000_000
    src["updated_at"] = now - r.randint(0, 60) * day
    src["added_at"] = src["updated_at"] - r.randint(1, 300) * day
    read = r.random() < 0.55
    src["last_read_at"] = now - r.randint(0, 90) * day if read else 0
    src["read_upto"] = float(r.randint(1, max(2, int(src.get("latest") or 10) - 1))) if read else None
    src["unread"] = max(0, int((src.get("latest") or 10) - (src["read_upto"] or 0)))
    src["bell"] = r.random() < 0.6
    src["shelf"] = r.choice([None, None, None, "plan", "hold"])
    return src

class H(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def log_message(self, *a):
        pass
    def send(self, code, ctype, data):
        self.send_response(code)
        self.send_header("content-type", ctype)
        self.send_header("content-length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)
    def do_GET(self):
        p = self.path
        if p == "/v1/library":
            return self.send(200, "application/json", json.dumps([clone(k) for k in range(1, N + 1)]).encode())
        m = re.fullmatch(r"/v1/series/(\d+)(/cover)?", p)
        if m and int(m.group(1)) > 2:
            k = int(m.group(1)); ids = sorted(base_series()); b = ids[(k - 1) % len(ids)]
            code, ct, data = up(f"/v1/series/{b}" + (m.group(2) or ""))
            if not m.group(2) and code == 200:
                d = json.loads(data); d["series"] = clone(k); data = json.dumps(d).encode()
            return self.send(code, ct, data)
        code, ct, data = up(p)
        self.send(code, ct, data)
    def do_POST(self):
        n = int(self.headers.get("content-length") or 0)
        code, ct, data = up(self.path, "POST", self.rfile.read(n) if n else None)
        self.send(code, ct, data)
    def do_DELETE(self):
        n = int(self.headers.get("content-length") or 0)
        code, ct, data = up(self.path, "DELETE", self.rfile.read(n) if n else None)
        self.send(code, ct, data)

ThreadingHTTPServer(("127.0.0.1", PORT), H).serve_forever()

"""A proxy in front of the local Suwayomi's GraphQL that makes its two followed series look like
many (for server-side scale runs only: /v1/library at the owner's size).

Manga ids from 1000 up stand for a copy of base manga 4 (350 chapters) or 26 (84), by parity:
any GraphQL variable named `id` or `i<n>` holding one is rewritten to its base, and the answer's
manga ids are put back. Everything else passes through. Chapter ids stay the base's.
  python3 suwa_proxy.py PORT [UPSTREAM]   (upstream http://127.0.0.1:4567)
"""
import http.client, json, re, sys, threading
from http.server import ThreadingHTTPServer, BaseHTTPRequestHandler

PORT = int(sys.argv[1]); UP = (sys.argv[2] if len(sys.argv) > 2 else "127.0.0.1:4567").replace("http://", "")
BASE = [4, 26]
VAR = re.compile(r"^(id|i\d+)$")
local = threading.local()

def conn():
    c = getattr(local, "c", None)
    if c is None:
        c = local.c = http.client.HTTPConnection(UP, timeout=120)
    return c

def up(method, path, body, headers):
    for attempt in (0, 1):
        try:
            c = conn(); c.request(method, path, body=body, headers=headers); r = c.getresponse()
            return r.status, r.getheader("content-type", "application/json"), r.read()
        except (http.client.HTTPException, OSError):
            local.c = None
            if attempt:
                raise

class H(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def log_message(self, *a):
        pass
    def send(self, code, ctype, data):
        self.send_response(code); self.send_header("content-type", ctype); self.send_header("content-length", str(len(data))); self.end_headers(); self.wfile.write(data)
    def do_POST(self):
        n = int(self.headers.get("content-length") or 0); body = self.rfile.read(n)
        back = {}
        if self.path.endswith("/api/graphql"):
            q = json.loads(body); v = q.get("variables") or {}
            for k, val in list(v.items()):
                if VAR.match(k) and isinstance(val, int) and val >= 1000:
                    v[k] = BASE[val % 2]; back[k] = val
            body = json.dumps(q).encode()
        code, ct, data = up("POST", self.path, body, {"content-type": "application/json"})
        if back and code == 200:
            d = json.loads(data); dd = d.get("data") or {}
            for k, orig in back.items():
                alias = "manga" if k == "id" else "m" + k[1:]
                if isinstance(dd.get(alias), dict) and "id" in dd[alias]:
                    dd[alias]["id"] = orig
            data = json.dumps(d).encode()
        self.send(code, ct, data)
    def do_GET(self):
        code, ct, data = up("GET", self.path, None, {})
        self.send(code, ct, data)

ThreadingHTTPServer(("127.0.0.1", PORT), H).serve_forever()

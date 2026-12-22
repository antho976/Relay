# A stand-in for the editor's Remote Control server, for what comes back of a script's output. The
# streams are the engine's (Content/Python/unreal_core.py of the PythonScriptPlugin): `sys.stdout`
# outlives a call and keeps a line until its end; each piece it lets go is one entry of the reply, and
# one of nothing but spaces is dropped (PyCore.cpp, ShouldLog). An exception is no entry, only the result.
import http.server, io, json, sys, traceback, types

real, entries = sys.stdout, None


class Logger(io.BufferedIOBase):
    def __init__(self, kind): self.kind = kind
    def writable(self): return True
    def write(self, b):
        text = b.decode()
        if entries is not None and text.strip(): entries.append({"Type": self.kind, "Output": text})
        return len(b)


sys.stdout = io.TextIOWrapper(Logger("Info"), encoding="utf-8", line_buffering=True)
sys.stderr = io.TextIOWrapper(Logger("Error"), encoding="utf-8", line_buffering=True)
sys.modules["unreal"] = types.ModuleType("unreal")
sys.modules["unreal"].Vector = object


class Editor(http.server.BaseHTTPRequestHandler):
    def do_PUT(self):
        global entries
        ask = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        ok, result, entries = True, "None", []
        try:
            exec(compile(ask["parameters"]["PythonCommand"], "<string>", "exec"), {"__name__": "__main__"})
        except SyntaxError as error:
            ok, result = False, "%s: %s (<string>, line %s)" % (type(error).__name__, error.msg, error.lineno)
        except BaseException:
            ok, result = False, traceback.format_exc()
        body = json.dumps({"ReturnValue": ok, "CommandResult": result, "LogOutput": entries}).encode()
        entries = None
        self.send_response(200)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *args): pass


server = http.server.HTTPServer(("127.0.0.1", 0), Editor)
real.write("%d\n" % server.server_port)
real.flush()
server.serve_forever()

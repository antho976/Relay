#!/usr/bin/env python3
"""The wait from asking an agent for a design to seeing it, step by step, on a throwaway engine.

Four journeys: a new screen, a flow of four screens, a change to a picked layer, and a second change
in the same chat. Each is what a person does: `chat.write` to a chat of a project with the Design plugin
on, whose Claude Code is a stand-in that keeps every line it is given and calls nothing. From what it was
given follows what a real agent has still to do before it draws: load the skill (unless the message holds
it), read the picked layers (unless the message holds them). Those calls and the drawing are then made
for real, through the chat's own `relay mcp`, and timed: engine, picture and door together.

What a model does is not run here and is not made up either: its time is worked out from the recorded
turns of the real Claude Code in docs/perf/V5-DESIGN-2026-12-16.md (MODEL below), and printed apart from
what was measured. Bytes stand for tokens (4 bytes a token); a picture is width x height / 750.

    scripts/perf/design-journey.py [--relay target/debug/relay] [--runs 5] [--json FILE]
"""
import argparse, base64, json, os, shutil, signal, socket, statistics, struct, subprocess, sys, tempfile, time, uuid
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# Read off the recorded turns (Haiku 5.5 on the stage, "A real agent's first drawing"): the mean of the
# four default turns' thinking and the low one's; the wait for a round's first word; how fast markup is
# written (1,900 to 2,100 characters in 2.5 to 3.3 s).
MODEL = {"think": {"default": 26.8, "low": 1.0}, "round_s": 1.4, "chars_s": 690}

FAKE = r'''#!/usr/bin/env python3
import json, os, sys, time
if "-p" not in sys.argv:
    print("2.1.358 (Claude Code)"); sys.exit(0)
out = os.environ["JOURNEY_OUT"]
with open(out + "/agent.json", "w") as f:
    json.dump({"env": dict(os.environ), "argv": sys.argv, "cwd": os.getcwd()}, f)
def say(line):
    sys.stdout.write(json.dumps(line) + "\n"); sys.stdout.flush()
begun = False
for raw in sys.stdin:
    line = json.loads(raw)
    with open(out + "/heard.jsonl", "a") as f:
        f.write(json.dumps({"at": time.time(), "line": line}) + "\n")
    if line.get("type") == "control_request":
        say({"type": "control_response", "response": {"subtype": "success", "request_id": line["request_id"], "response": {}}})
    if line.get("type") == "user":
        if not begun:
            say({"type": "system", "subtype": "init", "session_id": "00000000-0000-4000-8000-0000000000bb", "model": "claude-haiku-5-5", "tools": [], "mcp_servers": [{"name": "relay", "status": "connected"}], "cwd": os.getcwd()})
            begun = True
        say({"type": "assistant", "message": {"role": "assistant", "content": [{"type": "text", "text": "ok"}]}, "parent_tool_use_id": None, "session_id": "00000000-0000-4000-8000-0000000000bb"})
        say({"type": "result", "subtype": "success", "is_error": False, "duration_ms": 1, "num_turns": 1, "result": "ok", "session_id": "00000000-0000-4000-8000-0000000000bb", "usage": {"input_tokens": 1, "output_tokens": 1}})
'''


def screen(ident, title, rows, action):
    """A phone screen as the recorded low-effort turn wrote one: about 30 tags, 2,000 characters."""
    items = "\n".join(
        f'''    <row id={ident}-row-{i} name="{name}" w=fill h=64 pad="0 16" gap=12 items=center r=12 fill=#F4F4F2>
      <icon icon={icon} size=20 stroke=#141414/>
      <col gap=2 w=fill><text size=15 weight=600>{name}</text><text size=13 color=#5B5B58>{about}</text></col>
      <text size=15 weight=600>{side}</text>
    </row>''' for i, (icon, name, about, side) in enumerate(rows))
    return f'''<col id={ident} name="{title} · iPhone" w=390 h=844 fill=#fff gap=16 pad="64 24 32" color=#141414>
  <row w=fill items=center justify=space_between>
    <text size=30 weight=700 ls=-0.6>{title}</text>
    <icon icon=settings size=22 stroke=#141414/>
  </row>
  <text w=fill size=15 color=#5B5B58>Everything you asked for since Monday, newest first.</text>
  <input id={ident}-search name="Search" w=fill h=48 r=12 fill=#F4F4F2 placeholder="Search"/>
  <col id={ident}-list name="List" w=fill gap=8>
{items}
  </col>
  <button id={ident}-go name="Button" w=fill h=52 r=12 fill=#141414 color=#fff size=16 weight=600>{action}</button>
</col>'''


def kit(ident, title, rows, action):
    """The same screen from the ready parts, where the message says the design has them."""
    items = "\n".join(f'    <list-row id={ident}-row-{i} icon={icon} title="{name}" sub="{about}" side="{side}"/>' for i, (icon, name, about, side) in enumerate(rows))
    return f'''<phone id={ident} name="{title} · iPhone" title="{title}" icon=settings>
  <text w=fill size=15 color=#5B5B58>Everything you asked for since Monday, newest first.</text>
  <input id={ident}-search w=fill h=48 r=12 fill=#F4F4F2 placeholder=Search/>
  <col id={ident}-list w=fill gap=8>
{items}
  </col>
  <action id={ident}-go label="{action}"/>
</phone>'''


ROWS = [("home", "Rent", "Paid on the 1st", "$1,240"), ("calendar", "Dentist", "Tuesday at 9:30", "$95"), ("star", "Concert", "Two seats, row F", "$148"), ("user", "Gym", "Renews in 6 days", "$42")]
FLOW = [("bills", "Bills", ROWS, "Add a bill"), ("detail", "Rent", ROWS[::-1], "Pay now"), ("done", "Paid", ROWS[1:] + ROWS[:1], "Back to bills"), ("empty", "Archive", ROWS[2:] + ROWS[:2], "Restore")]


def drawn(told, screens):
    """The markup of `screens`, as an agent handed `told` writes it."""
    return "\n".join((kit if "`list-row`" in told else screen)(*one) for one in screens)


def picture_tokens(block):
    data = base64.b64decode(block["data"])
    w, h = struct.unpack(">II", data[16:24]) if data[:8] == b"\x89PNG\r\n\x1a\n" else (0, 0)
    return round(w * h / 750), len(data)


class Mcp:
    """The chat's own tool server, as Claude Code starts it."""

    def __init__(self, relay, agent):
        self.proc = subprocess.Popen([relay, "--instance", "test", "mcp"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env=agent["env"], cwd=agent["cwd"], text=True)
        self.serial = 0
        t = time.perf_counter()
        self.ask("initialize", {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "journey", "version": "0"}})
        self.start_ms = (time.perf_counter() - t) * 1000
        self.proc.stdin.write(json.dumps({"jsonrpc": "2.0", "method": "notifications/initialized"}) + "\n")

    def ask(self, method, params):
        self.serial += 1
        self.proc.stdin.write(json.dumps({"jsonrpc": "2.0", "id": self.serial, "method": method, "params": params}) + "\n")
        self.proc.stdin.flush()
        while True:
            line = self.proc.stdout.readline()
            assert line, "relay mcp ended"
            line = json.loads(line)
            if line.get("id") == self.serial:
                return line["result"]

    def call(self, name, args):
        t = time.perf_counter()
        got = self.ask("tools/call", {"name": name, "arguments": args})
        ms = (time.perf_counter() - t) * 1000
        words = sum(len(b.get("text", "")) for b in got["content"] if b["type"] == "text")
        pictures = [picture_tokens(b) for b in got["content"] if b["type"] == "image"]
        assert not got.get("isError"), got["content"][0].get("text")
        first = next((b["text"] for b in got["content"] if b["type"] == "text"), "{}")
        return {"name": name, "ms": ms, "sent": len(json.dumps(args, ensure_ascii=False)), "back": words, "pictures": len(pictures), "picture_tokens": sum(p[0] for p in pictures), "first": first}


class Stage:
    def __init__(self, relay):
        self.base = Path(tempfile.mkdtemp(prefix="journey-"))
        self.relay = relay
        runtime = self.base / "run"
        runtime.mkdir(mode=0o700)
        self.out = self.base / "out"
        self.out.mkdir()
        env = {k: v for k, v in os.environ.items() if not k.startswith(("RELAY_", "CLAUDE"))}
        env.update(XDG_DATA_HOME=str(self.base / "data"), XDG_CONFIG_HOME=str(self.base / "config"), XDG_CACHE_HOME=str(self.base / "cache"), XDG_RUNTIME_DIR=str(runtime),
                   RELAY_INSTANCE="test", RELAY_BIN=relay, RELAY_LOG="warn", JOURNEY_OUT=str(self.out), HOME=str(self.base / "home"))
        (self.base / "home").mkdir()
        self.log = open(self.base / "engine.log", "w")
        self.engine = subprocess.Popen([relay, "--instance", "test", "serve"], env=env, stdout=self.log, stderr=self.log)
        path = str(runtime / "relay-v4/test.sock")
        until = time.monotonic() + 20
        while True:
            try:
                self.conn = socket.socket(socket.AF_UNIX)
                self.conn.connect(path)
                break
            except OSError:
                assert time.monotonic() < until and self.engine.poll() is None, (self.base / "engine.log").read_text()
                time.sleep(0.02)
        self.file = self.conn.makefile("rwb")
        repo = self.base / "ws" / "app"
        repo.mkdir(parents=True)
        git = dict(env, GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1")
        (repo / "README.md").write_text("# app\n")
        for args in (["init", "-q", "-b", "main"], ["config", "user.name", "journey"], ["config", "user.email", "journey@relay.test"], ["add", "."], ["commit", "-qm", "first"]):
            subprocess.run(["git", "-C", str(repo), *args], check=True, env=git, capture_output=True)
        fake = self.base / "claude"
        fake.write_text(FAKE)
        fake.chmod(0o755)
        self.do("settings.set", {"path": "providers.claude.path", "value": str(fake)})
        ws = self.do("workspace.create", {"path": str(self.base / "ws")})
        self.project = self.do("project.add", {"workspace_id": ws["id"], "path": str(repo)})["id"]
        self.do("plugin.enable", {"plugin_id": "design", "project_id": self.project, "enabled": True})

    def do(self, op, payload):
        self.file.write((json.dumps({"v": 1, "id": str(uuid.uuid4()), "actor": "user", "op": op, "payload": payload}) + "\n").encode())
        self.file.flush()
        while True:
            line = json.loads(self.file.readline())
            if "ok" in line:
                assert line["ok"], f"{op}: {line.get('error')}"
                return line["result"]

    def chat(self):
        return self.do("session.create", {"project_id": self.project, "provider": "claude", "role": "builder"})["name"]

    def write(self, chat, text, about=None):
        """Says `text` in the chat; what its agent was given for it, and how long that took."""
        heard = self.out / "heard.jsonl"
        heard.unlink(missing_ok=True)
        t = time.time()
        self.do("chat.write", {"session": chat, "text": text, **({"about": about} if about else {})})
        until = time.monotonic() + 20
        while True:
            lines = [json.loads(line) for line in heard.read_text().splitlines()] if heard.exists() else []
            if any(line["line"].get("type") == "user" for line in lines):
                break
            assert time.monotonic() < until, "the agent was given nothing"
            time.sleep(0.002)
        said = next(line for line in lines if line["line"].get("type") == "user")
        told = said["line"]["message"]["content"]
        told = told if isinstance(told, str) else "\n".join(block.get("text", "") for block in told)
        effort = next((line["line"]["request"]["settings"]["effortLevel"] for line in lines if line["line"].get("request", {}).get("subtype") == "apply_flag_settings" and line["at"] <= said["at"]), None)
        return told, effort, (said["at"] - t) * 1000

    def cpu(self):
        stat = Path(f"/proc/{self.engine.pid}/stat").read_text().rsplit(")", 1)[1].split()
        return (int(stat[11]) + int(stat[12])) * 1000 / os.sysconf("SC_CLK_TCK")

    def rss(self):
        return int(Path(f"/proc/{self.engine.pid}/statm").read_text().split()[1]) * 4 / 1024

    def end(self):
        self.engine.send_signal(signal.SIGTERM)
        self.engine.wait(10)
        shutil.rmtree(self.base, ignore_errors=True)


def journey(name, stage, mcp, given, draws, picked=None, skill_known=False):
    """The rounds a real agent takes with what it was given, its calls made for real."""
    told, effort, handed = given
    level = "low" if effort == "low" else "default"
    rounds = []
    if "# Relay design canvas" not in told and not skill_known:
        text = (ROOT / "plugins/design/skills/design-canvas/SKILL.md").read_text()
        rounds.append({"name": "load the skill", "ms": 0, "sent": 40, "back": len(text), "pictures": 0, "picture_tokens": 0})
    if picked and f"id={picked[1]}" not in told:
        rounds.append(mcp.call("design.read", {"design_id": picked[0], "nodes": [picked[1]]}))
    for args in draws:
        rounds.append(mcp.call("design.draw", args))
    rounds.append({"name": "the closing words", "ms": 0, "sent": 160, "back": 0, "pictures": 0, "picture_tokens": 0})
    before = [r for r in rounds if r["name"] in ("load the skill", "design.read")]
    first = handed / 1000 + MODEL["think"][level] + (len(before) + 1) * MODEL["round_s"] + sum(r["ms"] / 1000 + r["sent"] / MODEL["chars_s"] for r in before)
    drawn = first + sum(r["ms"] / 1000 + r["sent"] / MODEL["chars_s"] for r in rounds if r["name"] == "design.draw") + (len(draws) - 1) * MODEL["round_s"]
    whole = drawn + MODEL["round_s"] + 160 / MODEL["chars_s"]
    return {"journey": name, "calls": len(rounds) - 1, "effort": level, "handed_ms": handed, "relay_ms": handed + sum(r["ms"] for r in rounds), "draw_ms": sum(r["ms"] for r in rounds if r["name"] == "design.draw"),
            "tokens_out": round(sum(r["sent"] for r in rounds) / 4), "tokens_in": round((len(told) + sum(r["back"] for r in rounds)) / 4) + sum(r["picture_tokens"] for r in rounds), "pictures": sum(r["pictures"] for r in rounds),
            "first_s": first, "drawn_s": drawn, "whole_s": whole, "rounds": [{k: v for k, v in r.items() if k != "first"} for r in rounds]}


def about(design, layer, name):
    # As the window says it: a build that takes `design` is given it, one that does not is told in words.
    return {"label": f"Bills · {name}", "told": f"The person wrote this on the design canvas, with a layer picked: design \"Bills\" (design_id {design}), layer {layer} (frame \"{name}\"). Read it with design.read and change it with design.draw."}


def run(relay):
    stage = Stage(relay)
    try:
        chat = stage.chat()
        out = []
        given = stage.write(chat, "Draw a bills screen for a phone.")
        agent = json.loads((stage.out / "agent.json").read_text())
        mcp = Mcp(relay, agent)
        tools = mcp.ask("tools/list", {})["tools"]
        cpu = stage.cpu()
        out.append(journey("A new screen", stage, mcp, given, [{"title": "Bills", "markup": drawn(given[0], FLOW[:1])}]))
        design = stage.do("design.list", {"project_id": stage.project})["designs"][0]["id"]

        def pick(layer, name):
            told = about(design, layer, name)
            try:
                return stage.write(chat, "Make it green.", {**told, "design": {"design_id": design, "nodes": [layer]}})
            except AssertionError:
                return stage.write(chat, "Make it green.", told)

        out.append(journey("A change to a picked layer", stage, mcp, pick("bills-go", "Button"), [{"design_id": design, "markup": "<row id=bills-go fill=#2EC469/>"}], picked=(design, "bills-go"), skill_known=True))
        out.append(journey("The next change", stage, mcp, pick("bills-row-1", "Dentist"), [{"design_id": design, "markup": "<row id=bills-row-1 fill=#E7F8EE/>"}], picked=(design, "bills-row-1"), skill_known=True))
        # A chat of its own, so the skill is not in it yet.
        other = stage.chat()
        given = stage.write(other, "Draw the bills flow for a phone: the list, one bill, paid, and the archive.")
        mcp_flow = Mcp(relay, json.loads((stage.out / "agent.json").read_text()))
        out.append(journey("A flow of four screens", stage, mcp_flow, given, [{"title": "Bills flow", "markup": drawn(given[0], FLOW)}]))
        for server in (mcp, mcp_flow):
            server.proc.kill()
        return {"journeys": out, "tools_bytes": len(json.dumps(tools)), "draw_tool_bytes": len(json.dumps(next(t for t in tools if t["name"] == "design.draw"))), "mcp_start_ms": mcp.start_ms, "engine_cpu_ms": stage.cpu() - cpu, "engine_mib": stage.rss()}
    finally:
        stage.end()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--relay", default=str(ROOT / "target/debug/relay"))
    ap.add_argument("--runs", type=int, default=5)
    ap.add_argument("--json")
    a = ap.parse_args()
    runs = [run(str(Path(a.relay).resolve())) for _ in range(a.runs)]
    mid = lambda of: statistics.median(of(r) for r in runs)
    print(f"{'':28}{'calls':>6}{'effort':>9}{'relay ms':>10}{'draw ms':>9}{'tok out':>9}{'tok in':>8}{'pics':>6} | worked out: {'first line':>10}{'drawn':>8}{'turn over':>10}")
    for i, one in enumerate(runs[0]["journeys"]):
        at = lambda key: mid(lambda r: r["journeys"][i][key])
        print(f"{one['journey']:28}{one['calls']:6}{one['effort']:>9}{at('relay_ms'):10.0f}{at('draw_ms'):9.0f}{at('tokens_out'):9.0f}{at('tokens_in'):8.0f}{one['pictures']:6} | {'':12}{at('first_s'):9.1f}s{at('drawn_s'):7.1f}s{at('whole_s'):9.1f}s")
    print(f"tools {mid(lambda r: r['tools_bytes']):.0f} B (design.draw {mid(lambda r: r['draw_tool_bytes']):.0f}), relay mcp starts in {mid(lambda r: r['mcp_start_ms']):.0f} ms, engine: {mid(lambda r: r['engine_cpu_ms']):.0f} ms of processor for the four, {mid(lambda r: r['engine_mib']):.0f} MiB held")
    if a.json:
        Path(a.json).write_text(json.dumps(runs, indent=1))


if __name__ == "__main__":
    sys.exit(main())

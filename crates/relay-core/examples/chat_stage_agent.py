#!/usr/bin/env python3
"""Claude Code as far as a chat can tell, for looking at a window (chat_stage.rs).

It writes the lines Claude Code 2.1.348 writes with `--output-format stream-json`, at the pace of
a real job: thinking, words a few at a time, calls that take a while, one that fails, a helper,
and a write it asks about first. A message with "short" in it gets two sentences, one with
"draw" a design drawn through the chat's own tool, written at the pace a model writes, one with
"link" two designs, then a reply of links to them, to a file, to a change and to a picture ("many links": 28 cards more), one
with "clip" a video saved in the chat's folder and its card (the file `STAGE_CLIP` names, copied, else five seconds `ffmpeg`
makes: forty seconds). An interrupt ends the turn. Nothing else here runs a command or touches a file.
"""
import json, queue, sys, threading, time, uuid

SID = "00000000-0000-4000-8000-0000000000aa"
heard = queue.Queue()
serial = [0]


def reader():
    for raw in sys.stdin:
        try:
            heard.put(json.loads(raw))
        except ValueError:
            pass
    heard.put(None)


def say(line):
    sys.stdout.write(json.dumps(line) + "\n")
    sys.stdout.flush()


class Stopped(Exception):
    pass


def wait(seconds):
    """Sleeps, unless the person stops the turn."""
    until = time.time() + seconds
    kept = []
    while True:
        left = until - time.time()
        if left <= 0:
            break
        try:
            line = heard.get(timeout=left)
        except queue.Empty:
            break
        if line is None:
            sys.exit(0)
        if line.get("type") == "control_request" and line.get("request", {}).get("subtype") == "interrupt":
            raise Stopped()
        kept.append(line)
    for line in kept:
        heard.put(line)


def stream(event, parent=None):
    say({"type": "stream_event", "event": event, "session_id": SID, "parent_tool_use_id": parent})


def message(block, parent=None):
    say({"type": "assistant", "message": {"model": "claude-fable-5-2", "id": "msg_stage", "type": "message", "role": "assistant", "content": [block],
                                          "usage": {"input_tokens": 2, "output_tokens": 40}}, "parent_tool_use_id": parent, "session_id": SID})


def think(seconds):
    stream({"type": "content_block_start", "index": 0, "content_block": {"type": "thinking", "thinking": "", "signature": ""}})
    spent = 0
    while spent < seconds:
        wait(0.5)
        spent += 0.5
        say({"type": "system", "subtype": "thinking_tokens", "estimated_tokens": int(spent * 60), "estimated_tokens_delta": 30, "session_id": SID})
    say({"type": "assistant", "message": {"role": "assistant", "content": [{"type": "thinking", "thinking": "", "signature": ""}]},
         "parent_tool_use_id": None, "session_id": SID, "thinking_duration_ms": int(seconds * 1000)})
    stream({"type": "content_block_stop", "index": 0})


def text(words, pace=0.035):
    stream({"type": "content_block_start", "index": 0, "content_block": {"type": "text", "text": ""}})
    for piece in words.split(" "):
        stream({"type": "content_block_delta", "index": 0, "delta": {"type": "text_delta", "text": piece + " "}})
        wait(pace)
    message({"type": "text", "text": words})
    stream({"type": "content_block_stop", "index": 0})


def call(name, given, answer, took=0.4, error=False, parent=None, ask=None, pace=0, reason="The path is outside this chat's checkout."):
    """One tool call. `answer` may be a function, run once the call is written: it gives the
    answer and whether it failed. `pace` is how many characters of the input come a second.
    `ask` is the card's title; `reason` is Claude Code's own reason for asking."""
    serial[0] += 1
    ident = "toolu_stage%04d" % serial[0]
    stream({"type": "content_block_start", "index": 1, "content_block": {"type": "tool_use", "id": ident, "name": name, "input": {}}}, parent)
    whole = json.dumps(given)
    for at in range(0, len(whole), 24):
        stream({"type": "content_block_delta", "index": 1, "delta": {"type": "input_json_delta", "partial_json": whole[at:at + 24]}}, parent)
        if pace:
            wait(24 / pace)
    message({"type": "tool_use", "id": ident, "name": name, "input": given}, parent)
    stream({"type": "content_block_stop", "index": 1}, parent)
    if ask:
        request = str(uuid.uuid4())
        say({"type": "control_request", "request_id": request, "request": {"subtype": "can_use_tool", "tool_name": name, "display_name": name, "input": given,
                                                                           "description": ask, "decision_reason": reason, "tool_use_id": ident}})
        while True:
            line = heard.get()
            if line is None:
                sys.exit(0)
            if line.get("type") == "control_request" and line.get("request", {}).get("subtype") == "interrupt":
                raise Stopped()
            if line.get("type") == "control_response":
                allowed = line.get("response", {}).get("response", {}).get("behavior") == "allow"
                if not allowed:
                    answer, error = "The person said no.", True
                break
    if callable(answer):
        answer, error = answer()
    wait(took)
    say({"type": "user", "message": {"role": "user", "content": [{"tool_use_id": ident, "type": "tool_result", "content": answer, "is_error": error}]},
         "parent_tool_use_id": parent, "session_id": SID})
    return ident


def helper(description, prompt, took):
    serial[0] += 1
    ident = "toolu_stage%04d" % serial[0]
    given = {"description": description, "prompt": prompt, "subagent_type": "general-purpose"}
    stream({"type": "content_block_start", "index": 1, "content_block": {"type": "tool_use", "id": ident, "name": "Agent", "input": {}}})
    message({"type": "tool_use", "id": ident, "name": "Agent", "input": given})
    stream({"type": "content_block_stop", "index": 1})
    task = {"task_id": "a" + ident, "tool_use_id": ident, "subagent_type": "general-purpose", "session_id": SID}
    say({"type": "system", "subtype": "task_started", "description": description, "prompt": prompt, **task})
    spent, uses = 0.0, 0
    for doing in ["Reading crates/relay-gym/src/lib.rs", "Searching for include_str", "Reading apps/avex/docs/RS_SYNC.md"]:
        wait(took / 3)
        spent, uses = spent + took / 3, uses + 1
        say({"type": "system", "subtype": "task_progress", "description": doing, "usage": {"total_tokens": 9000 + uses * 1500, "tool_uses": uses, "duration_ms": int(spent * 1000)},
             "last_tool_name": "Read", **task})
    say({"type": "system", "subtype": "task_notification", "status": "completed", "summary": "relay-gym reads two files under apps/avex.",
         "usage": {"total_tokens": 14200, "tool_uses": uses, "duration_ms": int(took * 1000)}, **task})
    say({"type": "user", "message": {"role": "user", "content": [{"tool_use_id": ident, "type": "tool_result", "content": "relay-gym reads two files under apps/avex.", "is_error": False}]},
         "parent_tool_use_id": None, "session_id": SID})


def job(root):
    think(2)
    text("I'll look at how the push check decides what to run before changing it.")
    for name in ["check.rs", "proc.rs", "handlers/git.rs", "handlers/session.rs", "store.rs", "serve.rs"]:
        call("Read", {"file_path": f"{root}/crates/relay-core/src/{name}"}, "…", 0.35)
    for pattern in ["check_command", "\\.relay-check-skip", "fn skip"]:
        call("Grep", {"pattern": pattern, "path": f"{root}/crates"}, "3 matches", 0.3)
    text("The hook runs the whole suite on every push, even when the push only touches an app with its own build. Two things would let it skip:\n\n"
         "1. **A skip list.** Paths the root workspace never reads, one a line in `.relay-check-skip`.\n"
         "2. **A pass kept by content.** The check already passed on exactly these files, so it does not run again.\n\n"
         "I'll start with the list, with a test that fails when a root crate begins reading a listed path.")
    call("Edit", {"file_path": f"{root}/crates/relay-core/src/check.rs", "old_string": "fn run() {}", "new_string": "\n".join(["fn run() {"] + ["    // …"] * 147 + ["}"])}, "ok", 0.8)
    call("Bash", {"command": "cargo test -p relay-core check::", "description": "Run the check's tests"},
         "running 8 tests\ntest check::tests::a_listed_path_is_skipped ... ok\ntest check::tests::no_root_crate_reads_a_skipped_path ... FAILED\n\n"
         "---- check::tests::no_root_crate_reads_a_skipped_path stdout ----\ncrates/relay-gym/src/lib.rs reads apps/avex/docs/RS_SYNC.md, which .relay-check-skip lists\n\n"
         "test result: FAILED. 7 passed; 1 failed", 5, error=True)
    helper("Find what relay-gym reads under apps/avex", "List every file under apps/avex that crates/relay-gym reads at build or test time.", 6)
    call("Edit", {"file_path": f"{root}/.relay-check-skip", "old_string": "apps/avex", "new_string": "apps/avex\n!apps/avex/docs/RS_SYNC.md\n!apps/avex/forge-android/app/schemas"}, "ok", 0.5)
    call("Bash", {"command": "cargo test -p relay-core check::", "description": "Run the check's tests again"}, "running 8 tests\n\ntest result: ok. 8 passed; 0 failed", 7)
    call("Write", {"file_path": "/home/you/.config/fish/conf.d/relay.fish", "content": "set -gx RELAY_CHECK_SKIP 1\n"}, "ok", 0.4, ask="relay.fish")
    text("The check now skips a push that only touches the apps with their own build, and `cargo test -p relay-core check::` passes: 8 of 8. "
         "`relay-gym` reads two files under `apps/avex`, so those two are back in the list with `!`.")


def relay(op, payload):
    """Asks the stage's engine as a local model's tool call does: from this process's tree, which
    the socket's door knows as the chat's own (`peer.rs`)."""
    import os, subprocess
    done = subprocess.run([os.environ["RELAY_BIN"], "--instance", os.environ.get("RELAY_INSTANCE", "test"), "--actor", "user", "q", op, json.dumps(payload)],
                          capture_output=True, text=True, timeout=20)
    return (done.stdout or done.stderr).strip(), done.returncode != 0


def tool(name, given):
    """Calls one of the chat's own Relay tools as Claude Code does: through the MCP server Relay
    gives a chat (`relay mcp`, in this process's environment). Returns (text, failed)."""
    import os, subprocess
    asked = [{"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "stage", "version": "0"}}},
             {"jsonrpc": "2.0", "method": "notifications/initialized"},
             {"jsonrpc": "2.0", "id": 2, "method": "tools/call", "params": {"name": name, "arguments": given}}]
    # The server drops what it is doing when its input closes: the pipe stays open until it answers.
    try:
        server = subprocess.Popen([os.environ["RELAY_BIN"], "--instance", os.environ.get("RELAY_INSTANCE", "test"), "mcp"],
                                  stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    except (OSError, KeyError) as why:
        return f"the tool did not start: {why}", True
    late = threading.Timer(30, server.kill)
    late.daemon = True
    late.start()
    try:
        server.stdin.write("".join(json.dumps(line) + "\n" for line in asked))
        server.stdin.flush()
        for raw in server.stdout:
            try:
                line = json.loads(raw)
            except ValueError:
                continue
            if line.get("id") == 2:
                result = line.get("result") or {}
                words = "\n".join(part.get("text", "") for part in result.get("content", []))
                return words or json.dumps(line.get("error")), bool(result.get("isError") or line.get("error"))
    except OSError:
        pass
    finally:
        late.cancel()
        server.kill()
    return "the tool did not answer", True


def data(words):
    """A Claude chat asked about the person's money: what there is to read, then one reading."""
    listed, failed = tool("data", {})
    call("mcp__relay__data", {}, listed, 0.3, error=failed)
    given = {"of": "money.entries", "with": {"query": "Metro"}} if "metro" in words.lower() else {"of": "money"}
    read, failed = tool("data", given)
    call("mcp__relay__data", given, read, 0.5, error=failed)
    text("That is what your budget holds." if not failed else "I could not read it.")


CHARTS = """Here is where the money went, three ways, and one line worked out from it.

```chart
{"type": "bar", "title": "Spending by week", "query": {"by": "week", "periods": 2}}
```

Groceries lead both months.

```chart
{"type": "donut", "title": "Where the money went this month", "query": {"by": "category"}}
```

```chart
{"type": "line", "title": "Spending pace", "query": {"by": "day", "cumulative": true, "periods": 2}}
```

At this rate the account ends the spring lower, if nothing else changes:

```chart
{"type": "line", "title": "Chequing, projected", "data": {"labels": ["Dec", "Jan", "Feb", "Mar", "Apr"], "series": [{"name": "Chequing", "values": [2100, 1850, 1600, 1350, 1100], "projected": true}]}}
```

```chart
{"type": "line", "title": "Bench press, estimated max", "gym": {"measure": "e1rm", "lift": "Bench Press", "by": "week", "periods": 12}}
```
"""


SHAPES = """<col id=shapes name="What the canvas draws" w=760 fill=#101012 pad=32 gap=24 color=#EDEDED>
 <text font=Sora size=28 weight=600>What the canvas draws</text>
 <text w=fill color=#A8A8A8 size=15>Words that <b>wrap</b> at the column's width, with a <span color=#D97757>run of another colour</span>, an <u>underline</u> and a <s>strike</s>.</text>
 <row gap=16 items=center>
  <rect w=96 h=64 r=12 gradient="linear 135 #4C9DFF #A178FF" shadow="0 8 24 #000000A0"/>
  <ellipse w=64 h=64 fill=#3FCF8E/>
  <ellipse w=96 h=56 fill=#E5B454 stroke=#FFFFFF sw=2/>
  <frame w=64 h=64>
   <ellipse w=64 h=64 fill=#FFFFFF1F arc="0 360 0.8"/>
   <ellipse w=64 h=64 fill=#D97757 arc="0 252 0.8 round"/>
  </frame>
  <polygon w=64 h=64 sides=6 fill=#6CB6FF color=#101012>6</polygon>
  <star w=64 h=64 fill=#E5B454/>
  <rect w=52 h=52 fill=#F0666A rotation=20 r=8/>
  <rect w=64 h=64 r=12 fill=#FFFFFF opacity=0.35/>
 </row>
 <row gap=16 items=center>
  <rect id=shapes-from w=120 h=48 r=10 fill=#1C1C1C stroke=#FFFFFF24>Start</rect>
  <frame w=96 h=1/>
  <rect id=shapes-to w=120 h=48 r=10 fill=#1C1C1C stroke=#FFFFFF66 dash="6 4">Dashed</rect>
  <sticky w=170 h=90>A note beside it</sticky>
 </row>
 <line absolute from=shapes-from to=shapes-to arrow_end stroke=#A8A8A8/>
 <row gap=24 items=center>
  <line points="0,0 180,0" stroke=#6CB6FF sw=3 arrow_end arrow_start/>
  <line points="0,40 40,4 80,40 120,12 160,40 160,60 0,60" closed smooth fill=#3FCF8E33 stroke=#3FCF8E/>
  <icon icon=home/>
  <icon icon=settings size=32 stroke=#D97757/>
  <icon icon=git-branch size=40 sw=1.5 stroke=#6CB6FF/>
  <text font="Geist Mono" size=12 color=#8E8E8E case=upper>12 of 40 layers</text>
 </row>
 <frame w=fill h=220 pad=16 r=12 fill=#171717 stroke=#FFFFFF12 chart='{"kind":"bar","labels":["Mon","Tue","Wed","Thu","Fri"],"series":[{"name":"Spent","values":[42,38,51,61,24]}],"prefix":"$","values":true}'/>
</col>"""

ROW = """<row id=shapes-more name="A second artboard" w=420 fill=#F4F1EA pad=24 gap=12 items=center color=#141414>
 <ellipse w=40 h=40 fill=#D97757/>
 <col gap=2><text weight=600>Drawn after the first</text><text size=13 color=#6B6B6B>The tab goes to what was drawn last.</text></col>
</row>"""


def draw(words):
    """Draws a design the way a real agent does: the call's markup comes a piece at a time, then
    the chat's own tool draws it. A second message draws another artboard on the same design."""
    listed, failed = tool("design.list", {})
    mine = [] if failed else [d for d in json.loads(listed).get("designs", []) if d.get("title") == "Shapes"]
    # The markup first, as a real agent writes it: what it draws on is not known until the end.
    given = {"markup": ROW, "design_id": mine[0]["id"], "look": False} if mine else {"markup": SHAPES, "title": "Shapes", "look": False}
    text("I'll draw it.")
    call("mcp__relay__design_draw", given, lambda: tool("design.draw", given), 0.2, pace=30 if "slow" in words else 900)
    text("It is on the canvas beside this chat.")


DESK = """<col id=desk name="Desk" w=720 h=560 fill=#F3F1EC radius=20 pad=28 gap=16>
 <text size=26 weight=600 color=#1A1A1A>Writing desk</text>
 <model id=deskmodel name="Desk" w=fill h=430>
  <box id=top size="120 4 60" at="0 70 0" round=1.2 color=#B0794A/>
  <cylinder id=leg size="5 70 5" top=1.5 at="52 0 23" mirror=xz color=#5C3A1E/>
  <box id=drawer size="36 16 50" at="34 54 0" round=1 color=#8B5A2B/>
  <sphere id=knob size=3 at="34 60.5 26" color=#E2C16B/>
  <group id=lamp at="-38 74 -10">
   <cylinder id=base size="16 2.5" round=0.8 color=#22262E/>
   <pipe id=arm tube=1.6 smooth points="0 2 0, -4 18 0, 2 32 2, 12 38 6" color=#22262E/>
   <lathe id=shade points="2,12 4,11 10,0" at="14 28 7" turn="0 0 18" color=#D8452E/>
  </group>
  <lathe id=vase smooth points="0,0 5,0 7,8 3,16 4,20" at="8 74 -14" color=#3D7EA6/>
 </model>
</col>"""


def picture():
    """A small PNG on this machine, as a screenshot an agent took is."""
    import os, struct, tempfile, zlib
    wide, tall = 480, 270
    rows = b"".join(b"\0" + bytes(v for x in range(wide) for v in (20 + x * 90 // wide, 24 + y * 120 // tall, 40 + x * 60 // wide)) for y in range(tall))
    part = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    path = os.path.join(tempfile.gettempdir(), "relay-stage-picture.png")
    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", wide, tall, 8, 2, 0, 0, 0)) + part(b"IDAT", zlib.compress(rows)) + part(b"IEND", b""))
    return path


def links(root, sheets=1):
    """Ends on what it made: cards of two designs, a change, a file and a picture, then links in a
    sentence."""
    made = []
    for title, markup in [("Desk", DESK), ("Shapes", SHAPES)]:
        given = {"markup": markup, "title": title, "look": False}
        answer = [None]

        def drawn():
            answer[0] = tool("design.draw", given)
            return answer[0]

        call("mcp__relay__design_draw", given, drawn, 0.2, pace=4000)
        said = answer[0][0].splitlines()
        made.append(json.loads(said[0]).get("link", "no link in the answer") if not answer[0][1] else said[0])
    for _ in range(sheets - 1):
        text("\n".join(f"- [Sheet {n}]({made[n % 2]})" for n in range(1, 5)), 0.01)
        call("Grep", {"pattern": "fn skip", "path": f"{root}/crates"}, "3 matches", 0.05)
    call("Edit", {"file_path": f"{root}/crates/relay-core/src/check.rs", "old_string": "fn run() {}", "new_string": "\n".join(["fn run() {"] + ["    // …"] * 12 + ["}"])}, "ok", 0.3)
    text("The desk is drawn, and the sheet of shapes beside it.\n\n"
         f"[Writing desk]({made[0]})\n[What the canvas draws]({made[1]})\n\n"
         "The check runs again with it:\n\n"
         "[The push check](relay:change/crates/relay-core/src/check.rs)\n[What it skips](relay:file/crates/relay-core/src/skip.rs)\n\n"
         f"![The page at 480 pixels]({picture()})\n\n"
         f"The rule is in [check.rs](crates/relay-core/src/check.rs#L3), and the lamp is [its own group]({made[0].rsplit('/', 1)[0]}/deskmodel) of the desk.", 0.02)


def clip(root):
    """A take saved in the chat's folder, and its card: a copy of the file `STAGE_CLIP` names, or
    forty seconds of a test picture and a tone, long enough for bars.py to time it playing."""
    import os, shutil, subprocess
    given = os.environ.get("STAGE_CLIP")
    name = os.path.basename(given) if given else "take.mp4"
    folder = os.path.join(root, "Saved", "Film")
    os.makedirs(folder, exist_ok=True)
    if given:
        shutil.copyfile(given, os.path.join(folder, name))
    else:
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-f", "lavfi", "-i", "testsrc2=size=1280x720:rate=30:duration=40", "-f", "lavfi", "-i", "sine=frequency=440:duration=40",
                        "-c:v", "libx264", "-preset", "veryfast", "-pix_fmt", "yuv420p", "-c:a", "aac", "-shortest", os.path.join(folder, name)], check=True)
    call("Bash", {"command": "ls Saved/Film", "description": "List the saved takes"}, name, 0.2)
    text(f"The take is saved:\n\n[{name}](relay:file/Saved/Film/{name})\n\nIt is in the folder with the others.", 0.02)


def local(words):
    """A model on this PC: it looks the person's money up and proposes what it may not change."""
    if "delete" in words or "twice" in words:
        found, failed = relay("money.tx.list", {"query": "Metro"})
        call("mcp__relay__money_tx_list", {"query": "Metro"}, found, 0.6, error=failed)
        same = [] if failed else [entry["id"] for entry in json.loads(found).get("transactions", [])]
        if len(same) < 2:
            text("I found no entry that is there twice.")
            return
        asked = {"action": {"money.tx.delete": [{"id": same[0]}]}, "why": "The same Metro purchase is entered twice on one day."}
        said, failed = relay("thread.propose", asked)
        call("mcp__relay__thread_propose", asked, said, 0.4, error=failed)
        text("Metro is entered twice on the same day for the same amount. I proposed deleting one of the two: it goes when you approve it.")
        return
    for asked in [{"query": "Metro", "period_offset": 0}, {"query": "Metro", "period_offset": -1}]:
        found, failed = relay("money.tx.list", asked)
        call("mcp__relay__money_tx_list", asked, found, 0.7, error=failed)
    text("Two entries at Metro this month, $42.50 each, and none last month.")


def point():
    """Points at a design of the project without changing it: the one changed longest ago, so
    it is seldom the one the tab already shows."""
    listed, failed = tool("design.list", {})
    designs = [] if failed else json.loads(listed).get("designs", [])
    if not designs:
        return text("There is no design in this project to show.")
    given = {"design": designs[-1]["id"]}
    call("mcp__relay__show", given, lambda: tool("show", given), 0.2)
    text("It is open beside this chat.")


def long(root, words):
    """A command far longer than a row's column, a long command still running (the status line
    names no command), and one asked outside the sandbox, whose card says why in words. "long
    alone" is the long command alone in its stretch, to see its head cut."""
    counted = "ls -la Saved/poses_new.csv Saved/poses_off.csv; awk -F, 'NR==1 || $1==9' Saved/poses_new.csv > Saved/Scratch/op/posesB.csv; " \
              "python3 Art/Animation/seen.py Saved/poses_new.csv Saved/poses_off.csv --report Saved/Scratch/op/poses-report-with-a-long-name.txt"
    if "alone" in words:
        text("I'll count the poses in both films.")
        call("Bash", {"command": counted, "description": "Count the poses in both films"}, "poses_new.csv 1204 lines\nposes_off.csv 1204 lines", 12)
        text("Counted: the two films have 1204 lines each.")
        return
    text("I'll count the poses in both films, then undo the two commits.")
    call("Bash", {"command": counted, "description": "Count the poses in both films"}, "poses_new.csv 1204 lines\nposes_off.csv 1204 lines", 12)
    call("Bash", {"command": "git reset -q --soft origin/dev && git reset -q", "description": "Undo the WIP commits, keep the changes"}, "ok", 1,
         ask="Undo the WIP commits, keep the changes", reason="dangerouslyDisableSandbox")
    text("Both commits are undone and the changes are kept.")


def turn(words, root):
    try:
        import os
        if os.environ.get("RELAY_MCP_OPS"):
            local(words)
        elif "chart" in words.lower():
            text(CHARTS, 0.01)
        elif "money" in words.lower() or "metro" in words.lower():
            data(words)
        elif "clip" in words.lower():
            clip(root)
        elif "link" in words.lower():
            links(root, 8 if "many" in words.lower() else 1)
        elif "draw" in words.lower():
            draw(words)
        elif "point" in words.lower():
            point()
        elif "long" in words.lower():
            long(root, words)
        elif "short" in words:
            text("Two sentences, as asked. Nothing was changed.")
        else:
            job(root)
        say({"type": "result", "subtype": "success", "is_error": False, "duration_ms": 30000, "num_turns": 1, "stop_reason": "end_turn",
             "usage": {"input_tokens": 12000, "output_tokens": 900,
                       "iterations": [{"input_tokens": 2, "cache_read_input_tokens": 109000, "cache_creation_input_tokens": 150, "output_tokens": 48}]},
             "model_usage_since_last_result": {"claude-opus-5-5": {"contextWindow": 400000}}, "session_id": SID})
    except Stopped:
        say({"type": "result", "subtype": "error_during_execution", "is_error": True, "duration_ms": 1000, "num_turns": 1, "session_id": SID})


# What `initialize` answers with: Claude Code's list, or `models.json` beside this file in its
# place, to see a model it adds appear (touch this file after, as an update would change it).
MODELS = [
    {"value": "default", "resolvedModel": "claude-opus-5-5", "displayName": "Default (recommended)", "description": "Opus 5.5 · For complex work and everyday tasks"},
    {"value": "opus", "resolvedModel": "claude-opus-5-5", "displayName": "Opus 5.5"},
    {"value": "fable", "resolvedModel": "claude-fable-5-2", "displayName": "Fable 5.2"},
    {"value": "sonnet", "resolvedModel": "claude-sonnet-5-5", "displayName": "Sonnet 5.5"},
    {"value": "haiku", "resolvedModel": "claude-haiku-5-5", "displayName": "Haiku 5.5"},
    {"value": "claude-fable-5-1", "resolvedModel": "claude-fable-5-1", "displayName": "Fable 5.1", "overflow": True},
]


def models():
    import os
    try:
        with open(os.path.join(os.path.dirname(os.path.realpath(__file__)), "models.json")) as listed:
            return json.load(listed)
    except (OSError, ValueError):
        return [dict(model, supportsEffort=True, supportedEffortLevels=["low", "medium", "high", "xhigh", "max"]) for model in MODELS]


def main():
    threading.Thread(target=reader, daemon=True).start()
    started = False
    import os
    root = os.getcwd()
    while True:
        line = heard.get()
        if line is None:
            return
        if line.get("type") == "control_request" and line.get("request", {}).get("subtype") == "initialize":
            say({"type": "control_response", "response": {"subtype": "success", "request_id": line.get("request_id"), "response": {"models": models()}}})
            continue
        if line.get("type") != "user":
            continue
        if not started:
            started = True
            say({"type": "system", "subtype": "init", "session_id": SID, "model": "claude-fable-5-2", "permissionMode": "default", "tools": ["Bash", "Read", "Edit", "Write", "Grep", "Agent"],
                 "mcp_servers": [{"name": "relay", "status": "connected"}]})
        content = line["message"]["content"]
        words = content if isinstance(content, str) else " ".join(part.get("text", "") for part in content if isinstance(part, dict))
        turn(words, root)


main()

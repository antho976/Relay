#!/usr/bin/env python3
"""Claude Code as far as a chat can tell, for looking at a window (chat_stage.rs).

It writes the lines Claude Code 2.1.348 writes with `--output-format stream-json`, at the pace of
a real job: thinking, words a few at a time, calls that take a while, one that fails, a helper,
and a write it asks about first. A message with "short" in it gets two sentences. An interrupt
ends the turn. Nothing here runs a command or touches a file.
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


def call(name, given, answer, took=0.4, error=False, parent=None, ask=None):
    serial[0] += 1
    ident = "toolu_stage%04d" % serial[0]
    stream({"type": "content_block_start", "index": 1, "content_block": {"type": "tool_use", "id": ident, "name": name, "input": {}}}, parent)
    whole = json.dumps(given)
    for at in range(0, len(whole), 24):
        stream({"type": "content_block_delta", "index": 1, "delta": {"type": "input_json_delta", "partial_json": whole[at:at + 24]}}, parent)
    message({"type": "tool_use", "id": ident, "name": name, "input": given}, parent)
    stream({"type": "content_block_stop", "index": 1}, parent)
    if ask:
        request = str(uuid.uuid4())
        say({"type": "control_request", "request_id": request, "request": {"subtype": "can_use_tool", "tool_name": name, "display_name": name, "input": given,
                                                                           "description": ask, "decision_reason": "The path is outside this chat's checkout.", "tool_use_id": ident}})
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


def turn(words, root):
    try:
        import os
        if os.environ.get("RELAY_MCP_OPS"):
            local(words)
        elif "chart" in words.lower():
            text(CHARTS, 0.01)
        elif "money" in words.lower() or "metro" in words.lower():
            data(words)
        elif "short" in words:
            text("Two sentences, as asked. Nothing was changed.")
        else:
            job(root)
        say({"type": "result", "subtype": "success", "is_error": False, "duration_ms": 30000, "num_turns": 1, "stop_reason": "end_turn",
             "usage": {"input_tokens": 12000, "output_tokens": 900}, "session_id": SID})
    except Stopped:
        say({"type": "result", "subtype": "error_during_execution", "is_error": True, "duration_ms": 1000, "num_turns": 1, "session_id": SID})


def main():
    threading.Thread(target=reader, daemon=True).start()
    started = False
    import os
    root = os.getcwd()
    while True:
        line = heard.get()
        if line is None:
            return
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

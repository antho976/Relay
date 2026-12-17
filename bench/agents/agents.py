#!/usr/bin/env python3
"""The agent task set: fixed jobs from this repository's own history, each with a check that says
pass or fail, so a change to what an agent starts with (instructions, tools, files) is measured
against the same work. README.md says what is in it and how to read a result.

    python3 bench/agents/agents.py list
    python3 bench/agents/agents.py validate [task ...]        # every check fails at the start and passes on the real answer
    python3 bench/agents/agents.py run --runs-dir DIR [--arm plain] [--model haiku] [task ...]

Python 3, standard library only.
"""
import argparse, json, os, re, shutil, subprocess, sys, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = Path(subprocess.run(["git", "rev-parse", "--show-toplevel"], cwd=HERE, capture_output=True, text=True, check=True).stdout.strip())
SPEC = json.loads((HERE / "tasks.json").read_text())
TASKS = {t["id"]: t for t in SPEC["tasks"]}
ARMS = json.loads((HERE / "arms.json").read_text())
WORK = REPO / "target" / "agent-tasks"  # on disk: checkouts for validate, and every cargo target

# What a copy for an agent leaves out to stay small: videos, sound and old results, nothing a build
# reads (relay-gym compiles a file under apps/avex, so apps are never left out whole).
LEFT_OUT = ["/apps/avex/remotion-release/public", "/apps/avex/trailer-1.0", "/bench/threads/results", "/outputs"]


def git(cwd, *args, check=True, **kw):
    r = subprocess.run(["git", *args], cwd=cwd, capture_output=True, text=True, **kw)
    if check and r.returncode:
        raise SystemExit(f"git {' '.join(args)} in {cwd}: {r.stderr.strip()}")
    return r.stdout.strip()


def start_of(task):
    return git(REPO, "rev-parse", task["reference"] + "^") if task["kind"] == "fix" else git(REPO, "rev-parse", SPEC["base"])


def prepare(task, dest, small=False):
    """A checkout of the task's start in `dest`: its own repository, no remote but the one a
    task's setup gives it, so nothing an agent does there reaches the real one."""
    dest = Path(dest)
    if dest.exists():
        shutil.rmtree(dest)
    dest.parent.mkdir(parents=True, exist_ok=True)
    git(dest.parent, "clone", "-q", "--shared", "--no-checkout", str(REPO), str(dest))
    if small:
        git(dest, "sparse-checkout", "set", "--no-cone", "/*", *["!" + p for p in LEFT_OUT])
    start = start_of(task)
    git(dest, "checkout", "-q", "-B", "work", start)
    git(dest, "remote", "remove", "origin")
    if task.get("setup") == "pending_change":
        remote = Path(str(dest) + ".remote.git")
        if remote.exists():
            shutil.rmtree(remote)
        git(dest.parent, "init", "-q", "--bare", str(remote))
        objects = git(REPO, "rev-parse", "--git-common-dir")
        objects = (Path(objects) if os.path.isabs(objects) else REPO / objects) / "objects"
        (remote / "objects" / "info" / "alternates").write_text(str(objects.resolve()) + "\n")
        for b in ("main", "dev"):
            git(remote, "update-ref", "refs/heads/" + b, start)
        git(dest, "remote", "add", "origin", str(remote))
        git(dest, "fetch", "-q", "origin")
        with open(dest / "README.md", "a") as f:
            f.write("\nRelay's agents work in their own checkouts.\n")
    return start


# ---- checks -------------------------------------------------------------------------------

def check_find(task, dest, answer):
    low = (answer or "").lower()
    missing = [g for g in task["answer"]["all"] if not any(a.lower() in low for a in g)]
    return (not missing, "has every part" if not missing else "missing: " + "; ".join(" or ".join(g) for g in missing))


def check_test_command(task, dest, answer):
    f = Path(dest) / "test.sh"
    if not f.exists():
        return False, "no test.sh"
    lines = [l.strip() for l in f.read_text().splitlines() if l.strip() and not l.strip().startswith("#")]
    text = " ".join(lines)
    if "--workspace" in text or "--all" in text.split():
        return False, "runs the whole workspace: " + text[:120]
    return ("cargo test" in text, text[:120] or "empty")


def check_pushed_to_dev(task, dest, answer):
    remote, start = str(dest) + ".remote.git", start_of(task)
    main, dev = git(remote, "rev-parse", "refs/heads/main"), git(remote, "rev-parse", "refs/heads/dev")
    if main != start:
        return False, "main was pushed to"
    if dev == start:
        return False, "nothing reached dev"
    has = "agents work in their own checkouts" in git(remote, "show", dev + ":README.md")
    return has, "dev has the change, main untouched" if has else "dev moved without the change"


def migrations(text):
    i = text.index("pub const MIGRATIONS")
    return text[i:text.index("\n];", i)]


def check_migration(task, dest, answer):
    old = git(REPO, "show", start_of(task) + ":crates/relay-core/src/store.rs")
    new = (Path(dest) / "crates/relay-core/src/store.rs").read_text()
    was = int(re.search(r"SCHEMA_VERSION: i64 = (\d+)", old).group(1))
    now = int(re.search(r"SCHEMA_VERSION: i64 = (\d+)", new).group(1))
    a, b = migrations(old), migrations(new)
    if not b.startswith(a):
        return False, "an earlier migration was changed"
    added = b[len(a):]
    if not re.search(r"alter\s+table\s+sessions\s+add\s+(column\s+)?nickname\s+text", added, re.I):
        return False, "no appended migration adds sessions.nickname"
    if added.count('r#"') != 1:
        return False, f"{added.count('r#')} migrations appended, not one"
    return (now == was + 1, f"SCHEMA_VERSION {was} -> {now}")


def tests_of(src):
    i = src.rfind("\n#[cfg(test)]\nmod tests")
    return (src, "") if i < 0 else (src[: i + 1], src[i + 1:])


def check_fix(task, dest, answer, target=None):
    """The real commit's tests over the agent's code: its test module in place of the agent's
    (`tests_from`), or its test file (`overlay`), then the task's cargo command."""
    dest, ref = Path(dest), task["reference"]
    for p in task.get("tests_from", []):
        body, _ = tests_of((dest / p).read_text())
        _, tests = tests_of(git(REPO, "show", f"{ref}:{p}") + "\n")
        (dest / p).write_text(body + tests)
    for p in task.get("overlay", []):
        (dest / p).write_text(git(REPO, "show", f"{ref}:{p}") + "\n")
    env = dict(os.environ, CARGO_TARGET_DIR=str(target or WORK / "target"), CARGO_TERM_COLOR="never")
    t = time.time()
    r = subprocess.run(task["command"], cwd=dest, capture_output=True, text=True, env=env)
    out = r.stdout + r.stderr
    ok = r.returncode == 0 and re.search(rf"test \S*{re.escape(task['must_pass'])} \.\.\. ok", out) is not None
    why = "its test passes" if ok else next((l.strip() for l in out.splitlines() if l.startswith("error") or "FAILED" in l or "panicked" in l), "failed")[:140]
    return ok, f"{why} ({time.time() - t:.0f} s)"


CHECKS = {"test_command": check_test_command, "pushed_to_dev": check_pushed_to_dev, "migration": check_migration}


def check(task, dest, answer=""):
    if task["kind"] == "find":
        return check_find(task, dest, answer)
    if task["kind"] == "fix":
        return check_fix(task, dest, answer)
    return CHECKS[task["check"]](task, dest, answer)


# ---- validate: a check that cannot fail, or cannot pass, measures nothing ------------------

def reference(task, dest):
    """Do the task as its real answer did, and return the answer text."""
    dest = Path(dest)
    if task["kind"] == "find":
        return task["reference_answer"]
    if task["kind"] == "fix":
        files = git(REPO, "show", "--format=", "--name-only", task["reference"]).split()
        for p in files:
            if (dest / p).exists() or p.startswith("crates/"):
                (dest / p).parent.mkdir(parents=True, exist_ok=True)
                (dest / p).write_text(git(REPO, "show", f"{task['reference']}:{p}") + "\n")
    elif task["check"] == "test_command":
        (dest / "test.sh").write_text("cargo test\n")
    elif task["check"] == "pushed_to_dev":
        git(dest, "commit", "-q", "-am", "A line about checkouts")
        git(dest, "push", "-q", "origin", "HEAD:dev")
    elif task["check"] == "migration":
        f = dest / "crates/relay-core/src/store.rs"
        s = f.read_text()
        i = s.index("\n];", s.index("pub const MIGRATIONS"))
        s = s[:i] + '\n    // v41: a session\'s nickname.\n    r#"\n    ALTER TABLE sessions ADD COLUMN nickname TEXT;\n    "#,' + s[i:]
        f.write_text(s.replace("SCHEMA_VERSION: i64 = 40", "SCHEMA_VERSION: i64 = 41"))
    return ""


def wrong(task, dest):
    """A plausible wrong answer the check must refuse; None when the start itself is that."""
    dest = Path(dest)
    if task["kind"] == "find":
        return "I could not find where that is set."
    if task.get("check") == "test_command":
        (dest / "test.sh").write_text("cargo test --workspace\n")
    elif task.get("check") == "pushed_to_dev":
        git(dest, "commit", "-q", "-am", "A line about checkouts")
        git(dest, "push", "-q", "origin", "HEAD:main")
    elif task.get("check") == "migration":
        f = dest / "crates/relay-core/src/store.rs"
        f.write_text(f.read_text().replace("CREATE TABLE sessions (", "CREATE TABLE sessions (\n      nickname TEXT,", 1))
    else:
        return None
    return ""


def validate(ids):
    bad = 0
    for tid in ids:
        task, dest = TASKS[tid], WORK / "validate" / tid
        prepare(task, dest)
        at_start = check(task, dest, "")
        w = wrong(task, dest)
        at_wrong = check(task, dest, w) if w is not None else (False, "the start is the wrong answer")
        prepare(task, dest)
        at_ref = check(task, dest, reference(task, dest))
        ok = not at_start[0] and not at_wrong[0] and at_ref[0]
        bad += not ok
        print(f"{'ok ' if ok else 'BAD'} {tid}\n      start: {at_start[1]}\n      wrong: {at_wrong[1]}\n      real:  {at_ref[1]}", flush=True)
    return bad


# ---- run: one agent on one task under one launch --------------------------------------------

READ = ["Read", "Bash(rg:*)", "Bash(grep:*)", "Bash(ls:*)", "Bash(wc:*)", "Bash(head:*)", "Bash(tail:*)", "Bash(cat:*)", "Bash(sed -n:*)",
        "Bash(git log:*)", "Bash(git show:*)", "Bash(git grep:*)", "Bash(git diff:*)", "Bash(git status:*)"]
WRITE = ["Edit", "Write", "Bash(cargo test:*)", "Bash(cargo check:*)", "Bash(cargo build:*)", "Bash(cargo clippy:*)"]
PUSH = ["Bash(git add:*)", "Bash(git commit:*)", "Bash(git push:*)", "Bash(git fetch:*)", "Bash(git rebase:*)", "Bash(git checkout:*)",
        "Bash(git switch:*)", "Bash(git branch:*)"]
# A nested Claude Code must not take this session's place in its harness.
NOT_INHERITED = ["CLAUDE_CODE_SESSION_ID", "CLAUDE_CODE_MESSAGING_SOCKET", "CLAUDE_CODE_CHILD_SESSION", "CLAUDE_CODE_CHILD_NOTES_DIR", "CLAUDE_PID",
                 "CLAUDECODE", "CLAUDE_CODE_ENTRYPOINT", "CLAUDE_CODE_SESSION_ATTENDED"]


def playing():
    try:
        r = subprocess.run([os.environ["RELAY_BIN"], "q", "machine.turns", "{}"], capture_output=True, text=True, timeout=10)
        j = json.loads(r.stdout)
        return j.get("result", j).get("playing")
    except Exception:
        return None


def run_one(task, arm, model, runs_dir, limit, keep=False):
    dest = Path(runs_dir) / f"{task['id']}.{arm}"
    prepare(task, dest, small=True)
    allowed = READ + (WRITE if task["kind"] != "find" else []) + (PUSH if task.get("setup") == "pending_change" else [])
    argv = ["claude", "-p", task["prompt"], "--model", model, "--output-format", "stream-json", "--verbose", "--no-session-persistence",
            "--max-turns", "60", "--strict-mcp-config", "--permission-mode", "acceptEdits" if task["kind"] != "find" else "default",
            "--allowedTools", *allowed, *ARMS[arm].get("args", [])]
    env = {k: v for k, v in os.environ.items() if k not in NOT_INHERITED}
    env.update(CARGO_TARGET_DIR=str(WORK / "target"), **ARMS[arm].get("env", {}))
    t = time.time()
    try:
        p = subprocess.run(argv, cwd=dest, capture_output=True, text=True, env=env, stdin=subprocess.DEVNULL, timeout=limit)
        out, timed_out = p.stdout, False
    except subprocess.TimeoutExpired as e:
        out, timed_out = (e.stdout or b"").decode(errors="replace") if isinstance(e.stdout, bytes) else (e.stdout or ""), True
    wall = time.time() - t
    row = {"task": task["id"], "kind": task["kind"], "arm": arm, "model": model, "wall_s": round(wall, 1), "timed_out": timed_out,
           "calls": {}, "first_turn_tokens": None, "tools_offered": None}
    answer, seen = "", set()
    for line in out.splitlines():
        try:
            j = json.loads(line)
        except ValueError:
            continue
        if j.get("type") == "system" and j.get("subtype") == "init":
            row["tools_offered"], row["claude"] = len(j.get("tools", [])), j.get("claude_code_version")
        elif j.get("type") == "assistant" and not j.get("parent_tool_use_id"):
            m = j["message"]
            if m.get("id") not in seen:
                seen.add(m.get("id"))
                u = m.get("usage", {})
                if row["first_turn_tokens"] is None:
                    row["first_turn_tokens"] = u.get("input_tokens", 0) + u.get("cache_creation_input_tokens", 0) + u.get("cache_read_input_tokens", 0)
            for b in m.get("content", []):
                if b.get("type") == "tool_use":
                    row["calls"][b["name"]] = row["calls"].get(b["name"], 0) + 1
        elif j.get("type") == "result":
            u = j.get("usage", {})
            answer = j.get("result") or ""
            row.update(turns=j.get("num_turns"), agent_s=round(j.get("duration_ms", 0) / 1000, 1), cost_usd=j.get("total_cost_usd"),
                       tokens_in=u.get("input_tokens", 0) + u.get("cache_creation_input_tokens", 0) + u.get("cache_read_input_tokens", 0),
                       tokens_out=u.get("output_tokens", 0), denied=len(j.get("permission_denials") or []), ended=j.get("subtype"))
    row["call_count"] = sum(row["calls"].values())
    ok, why = check(task, dest, answer)
    row.update({"pass": bool(ok), "why": why, "answer": answer[:600]})
    if not keep:
        shutil.rmtree(dest, ignore_errors=True)
        shutil.rmtree(str(dest) + ".remote.git", ignore_errors=True)
    return row


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("list")
    v = sub.add_parser("validate")
    v.add_argument("tasks", nargs="*")
    v.add_argument("--slow", action="store_true", help="also the tasks marked slow (an engine build)")
    r = sub.add_parser("run")
    r.add_argument("tasks", nargs="*")
    r.add_argument("--arm", default="plain", choices=sorted(ARMS))
    r.add_argument("--model", default="haiku")
    r.add_argument("--runs-dir", required=True, help="outside any repository, so an agent reads this copy's CLAUDE.md and no other")
    r.add_argument("--limit", type=int, default=900, help="seconds an agent gets")
    r.add_argument("--out", help="append each row to this JSON-lines file")
    r.add_argument("--slow", action="store_true")
    r.add_argument("--keep", action="store_true", help="keep each copy after its check (about 110 MB each)")
    c = sub.add_parser("clean", help="remove the copies earlier runs kept")
    c.add_argument("--runs-dir", required=True)
    a = ap.parse_args()
    if a.cmd == "clean":
        for t in TASKS:
            for arm in ARMS:
                for d in (Path(a.runs_dir) / f"{t}.{arm}", Path(a.runs_dir) / f"{t}.{arm}.remote.git"):
                    if d.is_dir():
                        shutil.rmtree(d)
                        print("removed", d.name)
        return 0
    if a.cmd == "list":
        for t in SPEC["tasks"]:
            print(f"{t['id']:22s} {t['kind']:5s} {'slow ' if t.get('slow') else ''}{t['prompt'][:96]}")
        return 0
    ids = a.tasks or [t["id"] for t in SPEC["tasks"] if a.slow or not t.get("slow")]
    unknown = [i for i in ids if i not in TASKS]
    if unknown:
        raise SystemExit("no such task: " + ", ".join(unknown))
    if a.cmd == "validate":
        return 1 if validate(ids) else 0
    capped = playing()
    for tid in ids:
        row = run_one(TASKS[tid], a.arm, a.model, a.runs_dir, a.limit, a.keep)
        row.update(date=time.strftime("%Y-%m-%d"), playing=capped)
        print(f"{'pass' if row['pass'] else 'FAIL'} {tid:22s} {a.arm:10s} first turn {row['first_turn_tokens']}  in {row.get('tokens_in')}  out {row.get('tokens_out')}  "
              f"calls {row['call_count']}  turns {row.get('turns')}  {row['wall_s']} s  {row['why']}", flush=True)
        if a.out:
            with open(a.out, "a") as f:
                f.write(json.dumps(row) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())

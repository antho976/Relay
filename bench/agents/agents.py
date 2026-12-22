#!/usr/bin/env python3
"""The agent task set: fixed jobs from this repository's own history, each with a check that says
pass or fail, so a change to what an agent starts with (instructions, tools, files) is measured
against the same work. README.md says what is in it and how to read a result.

    python3 bench/agents/agents.py list
    python3 bench/agents/agents.py validate [task ...]        # every check fails at the start and passes on the real answer
    python3 bench/agents/agents.py run --runs-dir DIR [--arm plain] [--model haiku] [--effort low] [task ...]
    python3 bench/agents/agents.py compare --runs-dir DIR --out rows.jsonl [--plan]      # the same tasks on each model; spends usage
    python3 bench/agents/agents.py report rows.jsonl                                     # what the rows say, a line for each model

Python 3, standard library only.
"""
import argparse, fcntl, json, os, re, shutil, statistics, subprocess, sys, time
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


def run_one(task, arm, model, runs_dir, limit, keep=False, effort=None):
    dest = Path(runs_dir) / f"{task['id']}.{arm}"
    prepare(task, dest, small=True)
    allowed = READ + (WRITE if task["kind"] != "find" else []) + (PUSH if task.get("setup") == "pending_change" else []) + ARMS[arm].get("allow", [])
    argv = ["claude", "-p", task["prompt"], "--model", model, "--output-format", "stream-json", "--verbose", "--no-session-persistence",
            "--max-turns", "60", "--strict-mcp-config", "--permission-mode", "acceptEdits" if task["kind"] != "find" else "default",
            "--allowedTools", *allowed, *(["--effort", effort] if effort else []), *ARMS[arm].get("args", [])]
    env = {k: v for k, v in os.environ.items() if k not in NOT_INHERITED}
    env.update(CARGO_TARGET_DIR=str(WORK / "target"), **ARMS[arm].get("env", {}))
    t = time.time()
    try:
        p = subprocess.run(argv, cwd=dest, capture_output=True, text=True, env=env, stdin=subprocess.DEVNULL, timeout=limit)
        out, timed_out = p.stdout, False
    except subprocess.TimeoutExpired as e:
        out, timed_out = (e.stdout or b"").decode(errors="replace") if isinstance(e.stdout, bytes) else (e.stdout or ""), True
    wall = time.time() - t
    row = {"task": task["id"], "kind": task["kind"], "arm": arm, "model": model, "effort": effort, "wall_s": round(wall, 1), "timed_out": timed_out,
           "calls": {}, "first_turn_tokens": None, "tools_offered": None}
    answer, seen = "", set()
    for line in out.splitlines():
        try:
            j = json.loads(line)
        except ValueError:
            continue
        if j.get("type") == "system" and j.get("subtype") == "init":
            # The full id an alias stood for that day: rows of "opus" before and after a release are two models.
            row["tools_offered"], row["claude"], row["ran_on"] = len(j.get("tools", [])), j.get("claude_code_version"), j.get("model")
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
                       tokens_out=u.get("output_tokens", 0), denied=len(j.get("permission_denials") or []), ended=j.get("subtype"), error=bool(j.get("is_error")))
    row["call_count"] = sum(row["calls"].values())
    ok, why = check(task, dest, answer)
    row.update({"pass": bool(ok), "why": why, "answer": answer[:600]})
    if not keep:
        shutil.rmtree(dest, ignore_errors=True)
        shutil.rmtree(str(dest) + ".remote.git", ignore_errors=True)
    return row


def append(path, row):
    with open(path, "a") as f:
        f.write(json.dumps(row) + "\n")


def rows_in(path):
    return [json.loads(line) for line in Path(path).read_text().splitlines() if line.strip()] if Path(path).exists() else []


def say(row):
    model = row["model"] + (f"/{row['effort']}" if row.get("effort") else "")
    print(f"{'pass' if row['pass'] else 'FAIL'} {row['task']:22s} {row['arm']:10s} {model:14s} first turn {row['first_turn_tokens']}  in {row.get('tokens_in')}  out {row.get('tokens_out')}  "
          f"calls {row['call_count']}  turns {row.get('turns')}  {row['wall_s']} s  {row['why']}", flush=True)


# ---- compare: the same tasks on each model ---------------------------------------------------

# Dollars for a million tokens (platform.claude.com, Pricing, read 2026-12-21): written to the
# cache for 5 minutes, read from it, out. Haiku's are those of a prompt up to 100,000 tokens.
PRICES = {"fable": (10.0, 0.20, 40.0), "opus": (5.0, 0.20, 20.0), "sonnet": (2.5, 0.10, 10.0), "haiku": (0.125, 0.01, 0.5)}
# A run that says nothing of the model: the account was out of usage or signed out.
NOT_THE_MODEL = re.compile(r"\blimit\b|credit|log ?in|authenticat|overloaded", re.I)


def family(model):
    return next((name for name in PRICES if name in model), None)


def guess(tasks, model):
    """Dollars one run of `tasks` may cost on `model`, from the tokens the first pilot took: a
    tenth of what went in taken as new and the rest as read from the cache. A model that takes
    more turns or thinks more costs more; it is there to choose how much to run, not to bill."""
    taken = {row["task"]: row for row in rows_in(HERE / "results" / "2026-12-15-pilot-haiku.jsonl") if row["arm"] == "plain"}
    write, read, out = PRICES[family(model) or "fable"]
    typical = statistics.median(row["tokens_in"] for row in taken.values())
    total = 0.0
    for task in tasks:
        tokens_in, tokens_out = (taken[task]["tokens_in"], taken[task].get("tokens_out") or 5000) if task in taken else (typical, 5000)
        total += (tokens_in * (0.1 * write + 0.9 * read) + tokens_out * out) / 1e6
    return total


def compare(a, ids):
    """Every task on every model, round after round, so that stopped anywhere each has had as many.
    Rows already in `--out` are not run again: a run stopped by the limit goes on from there."""
    asked = [(model, effort) for model in a.models.split(",") for effort in (a.efforts.split(",") if a.efforts else [None])]
    done = {}
    spent = 0.0
    for row in rows_in(a.out):
        key = (row["task"], row["model"], row.get("effort"), row["arm"])
        done[key] = done.get(key, 0) + 1
        spent += row.get("cost_usd") or 0
    todo = [(tid, model, effort) for n in range(a.runs) for tid in ids for model, effort in asked if done.get((tid, model, effort, a.arm), 0) <= n]
    print(f"{len(ids)} tasks, {a.runs} times each, on {len(asked)} models: {len(todo)} runs to make, {sum(done.values())} made")
    for model, effort in asked:
        left = [tid for tid, m, e in todo if (m, e) == (model, effort)]
        print(f"  {model + (f' at {effort}' if effort else ''):18s} {len(left):3d} runs, about ${guess(left, model):.2f}")
    print(f"It stops once ${a.max_usd:.2f} is spent, counted at API prices (on a plan it is usage, not money); ${spent:.2f} so far in {a.out}.")
    if a.plan:
        return 0
    capped = playing()
    for tid, model, effort in todo:
        if spent >= a.max_usd:
            print(f"Stopped: ${spent:.2f} spent. The same command with a higher --max-usd goes on from here.")
            return 0
        row = run_one(TASKS[tid], a.arm, model, a.runs_dir, a.limit, a.keep, effort)
        if row.get("turns") is None and not row["timed_out"] or row.get("error") and NOT_THE_MODEL.search(row["answer"]):
            print(f"Stopped: Claude Code ended {tid} on {model} without doing it ({row.get('ended') or 'it said nothing'}: {row['answer'][:160]!r}). Nothing was kept of that run; the same command goes on from here.")
            return 1
        row.update(date=time.strftime("%Y-%m-%d"), playing=capped)
        append(a.out, row)
        spent += row.get("cost_usd") or 0
        say(row)
    report(rows_in(a.out))
    return 0


def report(rows):
    """A line for each model, then the tasks it did not always pass. Medians of each task first,
    then their sum, so a model is not judged by the one task it wandered in."""
    groups = {}
    for row in rows:
        name = (row.get("ran_on") or row["model"]).split("[")[0] + (f" \u00b7 {row['effort']}" if row.get("effort") else "") + ("" if row["arm"] == "plain" else f" \u00b7 {row['arm']}")
        groups.setdefault(name, {}).setdefault(row["task"], []).append(row)
    shared = set.intersection(*(set(tasks) for tasks in groups.values())) if groups else set()
    if not shared:
        print("No task was run on all of them.")
        return
    print(f"\n{len(shared)} tasks every one of them ran. Tokens, turns, seconds and dollars are one run of all of them (each task's median).\n")
    print("| Model | Passed | Tokens in | Tokens out | Turns | Seconds | Dollars | Dollars a pass |")
    print("|---|---:|---:|---:|---:|---:|---:|---:|")
    for name, tasks in sorted(groups.items(), key=lambda one: -sum(r["pass"] for t in shared for r in one[1][t]) / sum(len(one[1][t]) for t in shared)):
        every = [row for task in shared for row in tasks[task]]
        total = lambda key: sum(statistics.median(row.get(key) or 0 for row in tasks[task]) for task in shared)
        passed, cost = sum(row["pass"] for row in every), sum(row.get("cost_usd") or 0 for row in every)
        print(f"| {name} | {passed} of {len(every)} | {total('tokens_in'):,.0f} | {total('tokens_out'):,.0f} | {total('turns'):.0f} | {total('wall_s'):.0f} | {total('cost_usd'):.2f} | {f'{cost / passed:.3f}' if passed else 'none passed'} |")
    for name, tasks in groups.items():
        for task in sorted(shared):
            bad = [row for row in tasks[task] if not row["pass"]]
            if bad:
                print(f"\n{name}, {task}: {len(bad)} of {len(tasks[task])} failed. {bad[0]['why']}")
    few = min(len(runs) for tasks in groups.values() for task, runs in tasks.items() if task in shared)
    if few < 3:
        print(f"\nSome tasks ran {few} time{'s' if few > 1 else ''} on a model: a pilot. Three each is the least that tells two models apart.")


def alone():
    """Holds the build folder until this process ends. Every copy builds in one folder, where cargo
    knows a crate by its place in the repository and not by the copy: two runs at once have been
    seen to take each other's test program and pass a check that should fail."""
    WORK.mkdir(parents=True, exist_ok=True)
    lock = open(WORK / "lock", "w")
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        raise SystemExit("another run of agents.py is going on in this repository: wait for it, or stop it")
    return lock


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
    r.add_argument("--effort", choices=["low", "medium", "high", "xhigh", "max"], help="the model's own default when not given")
    r.add_argument("--runs-dir", required=True, help="outside any repository, so an agent reads this copy's CLAUDE.md and no other")
    r.add_argument("--limit", type=int, default=900, help="seconds an agent gets")
    r.add_argument("--out", help="append each row to this JSON-lines file")
    r.add_argument("--slow", action="store_true")
    r.add_argument("--keep", action="store_true", help="keep each copy after its check (about 110 MB each)")
    m = sub.add_parser("compare", help="every task on each model, a few times: spends usage")
    m.add_argument("tasks", nargs="*")
    m.add_argument("--models", default="fable,opus,sonnet,haiku", help="as `claude --model` takes them, with commas; an older one by its full id")
    m.add_argument("--efforts", help="with commas, each on every model; each model's own default when not given")
    m.add_argument("--runs", type=int, default=3, help="times each task is run on each")
    m.add_argument("--max-usd", type=float, default=15.0, help="stop once this much is spent, at API prices")
    m.add_argument("--plan", action="store_true", help="say what would run and about what it costs, and run nothing")
    m.add_argument("--arm", default="plain", choices=sorted(ARMS))
    m.add_argument("--runs-dir", required=True, help="outside any repository")
    m.add_argument("--limit", type=int, default=900, help="seconds an agent gets")
    m.add_argument("--out", required=True, help="the rows, a JSON line each; those in it are not run again")
    m.add_argument("--slow", action="store_true")
    m.add_argument("--keep", action="store_true")
    p = sub.add_parser("report", help="what the rows of a file say")
    p.add_argument("rows")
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
    if a.cmd == "report":
        report(rows_in(a.rows))
        return 0
    ids = a.tasks or [t["id"] for t in SPEC["tasks"] if a.slow or not t.get("slow")]
    unknown = [i for i in ids if i not in TASKS]
    if unknown:
        raise SystemExit("no such task: " + ", ".join(unknown))
    _held = None if getattr(a, "plan", False) else alone()
    if a.cmd == "validate":
        return 1 if validate(ids) else 0
    if a.cmd == "compare":
        return compare(a, ids)
    capped = playing()
    for tid in ids:
        row = run_one(TASKS[tid], a.arm, a.model, a.runs_dir, a.limit, a.keep, a.effort)
        row.update(date=time.strftime("%Y-%m-%d"), playing=capped)
        say(row)
        if a.out:
            append(a.out, row)
    return 0


if __name__ == "__main__":
    sys.exit(main())

#!/usr/bin/env python3
"""The Unreal task set: six small jobs in a small game, each scored by the engine itself, so a change to
the Unreal plugin is measured against the same work before and after. README.md says how to read it.

    python3 bench/unreal/unreal.py setup --at DIR                   # once: builds the game and makes its assets
    python3 bench/unreal/unreal.py validate --at DIR [task ...]     # every check refuses the start and a wrong answer, and takes the real one
    python3 bench/unreal/unreal.py run --at DIR --out rows.jsonl [--arm plugin] [--plugin-ref main] [--runs 3] [--go] [task ...]
    python3 bench/unreal/unreal.py report rows.jsonl

`run` says what it would do and does it only with --go: it starts agents, which spends usage.
Python 3, standard library only.
"""
import argparse, json, os, re, shutil, signal, statistics, subprocess, sys, tempfile, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
sys.path.insert(0, str(HERE.parent / "agents"))
import agents  # what a nested Claude Code may read and must not inherit

TASKS = {t["id"]: t for t in json.loads((HERE / "tasks.json").read_text())["tasks"]}
TARGET, PLUGIN = "BenchEditor", "plugins/unreal-engine"
FLAGS = ["-unattended", "-nopause", "-nosplash", "-nullrhi", "-NoSound", "-stdout", "-FullStdOutLogOutput"]
ARMS = {
    "plugin": "the Unreal plugin as Relay gives it: its rules, its skills and the `unreal` tools",
    "bare": "Claude Code alone, told where the engine is",
}


class Engine:
    def __init__(self, root):
        self.root = Path(root).expanduser().resolve()
        self.build = self.root / "Engine/Build/BatchFiles/Linux/Build.sh"
        self.editor = self.root / "Engine/Binaries/Linux/UnrealEditor-Cmd"
        if not self.build.is_file() or not self.editor.is_file():
            raise SystemExit(f"{self.root} holds no built engine; give --engine or UE_ROOT")

    @staticmethod
    def find():
        found = sorted(Path.home().glob("Applications/UE_5*"), key=lambda p: [int(n) for n in re.findall(r"\d+", p.name)])
        return os.environ.get("UE_ROOT") or (found[-1] if found else "")


def ran(argv, cwd, limit=1800, env=None):
    """Its exit status and everything it said. One that hangs is stopped with all it started. What it says goes
    to a file and not a pipe: the trace server Unreal leaves behind keeps that open long after."""
    with tempfile.TemporaryFile("w+", errors="replace") as out:
        p = subprocess.Popen([str(a) for a in argv], cwd=cwd, env={**os.environ, **(env or {})}, stdin=subprocess.DEVNULL,
                             stdout=out, stderr=subprocess.STDOUT, start_new_session=True)
        try:
            code = p.wait(timeout=limit)
        except subprocess.TimeoutExpired:
            os.killpg(p.pid, signal.SIGKILL)
            p.wait()
            code = 124
        out.seek(0)
        return code, out.read()


def lay_over(source, project):
    """Files of the bench's in the game, with the time of now: one with its own old time is no change to the build
    tool, which then leaves it out."""
    shutil.copytree(source, project, dirs_exist_ok=True, copy_function=shutil.copyfile)


class Bench:
    """The game always stands in the same folder, DIR/project: a build knows its own path, and a
    copy elsewhere would be built from nothing. Each run gets it back from DIR/base, built."""

    def __init__(self, at, engine):
        self.at, self.engine = Path(at).expanduser().resolve(), engine
        self.base, self.project = self.at / "base", self.at / "project"
        self.uproject = self.project / "Bench.uproject"
        near = self.at
        while not near.exists():
            near = near.parent
        if subprocess.run(["git", "rev-parse", "--show-toplevel"], cwd=near, capture_output=True).returncode == 0:
            raise SystemExit(f"{self.at} is in a repository, whose CLAUDE.md an agent would read; choose a folder outside")

    def build(self):
        argv = ["bash", self.engine.build, TARGET, "Linux", "Development", f"-Project={self.uproject}", "-WaitMutex"]
        if "/rm-guard/" in os.environ.get("PATH", ""):
            argv.append("-NoUBA")  # an agent shell's checked rm hangs in the engine's build sandbox
        code, out = ran(argv, self.project)
        return code == 0, next((l.strip() for l in out.splitlines() if re.search(r"error:|ERROR:|error C\d", l)), out.strip()[-200:])

    def tests(self, wanted, env=None):
        """{path: passed} of the automation tests whose path starts so."""
        with tempfile.TemporaryDirectory() as report:
            _, out = ran([self.engine.editor, self.uproject, f"-ExecCmds=Automation RunTests {wanted};Quit", "-TestExit=Automation Test Queue Empty",
                          f"-ReportExportPath={report}", *FLAGS], self.project, env=env)
            index = Path(report, "index.json")
            if not index.exists():
                return {}, "the editor wrote no report: " + (next((l.strip() for l in out.splitlines() if "Error:" in l or "Fatal" in l), out.strip()[-200:]))
            said = json.loads(index.read_text(encoding="utf-8-sig"))
        found = {t["fullTestPath"]: t["state"] == "Success" for t in said.get("tests", [])}
        why = [e["event"]["message"] for t in said.get("tests", []) for e in t.get("entries", []) if e["event"]["type"] == "Error"]
        return found, "; ".join(why[:3])

    def python(self, script):
        """A script in the whole editor, which has a level open where the commandlet has none."""
        run = self.project / "Saved" / "bench_run.py"
        run.parent.mkdir(exist_ok=True)
        run.write_text(f"import unreal\ntry:\n    exec(compile(open({str(script)!r}).read(), {str(script)!r}, 'exec'), {{}})\nfinally:\n    unreal.SystemLibrary.quit_editor()\n")
        _, out = ran([self.engine.editor, self.uproject, f"-ExecutePythonScript={run}", *FLAGS], self.project)
        if "BENCH_MADE" not in out:
            raise SystemExit(f"{script} did not get to its end:\n" + "\n".join([l for l in out.splitlines() if "Error" in l][-15:] or out.splitlines()[-15:]))

    def stop_editors(self):
        """Editors an agent left on this project: nothing else runs on it."""
        mine = []
        for proc in Path("/proc").iterdir():
            try:
                if proc.name.isdigit() and os.path.basename(os.readlink(proc / "exe")).startswith("UnrealEditor") and os.fsencode(self.uproject) in (proc / "cmdline").read_bytes():
                    mine.append(int(proc.name))
            except OSError:
                pass
        for how in (signal.SIGTERM, signal.SIGKILL):
            for pid in mine:
                try:
                    os.kill(pid, how)
                except ProcessLookupError:
                    pass
            until = time.time() + 20
            while time.time() < until and any(Path(f"/proc/{pid}").exists() for pid in mine):
                time.sleep(0.2)

    def reset(self, task=None):
        self.stop_editors()
        if self.project.exists():
            shutil.rmtree(self.project)
        if not self.base.is_dir():
            raise SystemExit(f"nothing is built in {self.at}: run setup first")
        subprocess.run(["cp", "-a", "--reflink=auto", str(self.base), str(self.project)], check=True)
        start = HERE / "start" / (task["id"] if task else "")
        if task and start.is_dir():
            lay_over(start, self.project)
        git = ["git", "-c", "user.name=Bench", "-c", "user.email=bench@localhost"]
        for argv in (["init", "-q", "-b", "main"], ["add", "-A"], ["commit", "-q", "-m", "The game"]):
            subprocess.run([*git, *argv], cwd=self.project, check=True, capture_output=True)

    def setup(self):
        if self.project.exists():
            shutil.rmtree(self.project)
        shutil.copytree(HERE / "fixture", self.project)
        started = time.time()
        ok, why = self.build()
        if not ok:
            raise SystemExit("the game does not build: " + why)
        built = time.time() - started
        self.python(HERE / "make_assets.py")
        if self.base.exists():
            shutil.rmtree(self.base)
        subprocess.run(["cp", "-a", "--reflink=auto", str(self.project), str(self.base)], check=True)
        print(f"ready in {self.at}: built in {built:.0f} s, assets in {time.time() - started - built:.0f} s")

    def check(self, task):
        """Whether the game in DIR/project does what the task asked: built, and asked by tests the agent never saw."""
        self.stop_editors()
        for file, wanted in task.get("keep", []):
            path = self.project / file
            if not path.is_file() or not re.search(wanted, path.read_text()):
                return False, f"{file} lost what it was there for"
        hidden = HERE / "checks" / task["id"]
        if hidden.is_dir():
            lay_over(hidden, self.project / "Source/Bench")
        else:
            shutil.copyfile(hidden.with_suffix(".cpp"), self.project / "Source/Bench/BenchCheck.cpp")
        ok, why = self.build()
        if not ok:
            return False, "does not build: " + why[:160]
        found, why = self.tests(task["tests"])
        if not found:
            return False, why or f"there is no test {task['tests']}"
        if not all(found.values()):
            return False, why[:200] or "a test fails"
        for broken in task.get("broken", []):
            found, _ = self.tests(task["tests"], {"BENCH_BROKEN": broken})
            if not found or all(found.values()):
                return False, f"its test does not notice the rule broken: {broken}"
        return True, "every check holds"

    def answer(self, task):
        """The real answer, made as a person who knows it would."""
        real = HERE / "real" / task["id"]
        for file, was, now in json.loads((real / "edits.json").read_text()) if (real / "edits.json").exists() else []:
            path = self.project / file
            text = path.read_text()
            assert text.count(was) == 1, (task["id"], file, was)
            path.write_text(text.replace(was, now))
        if (real / "Source").is_dir():
            lay_over(real / "Source", self.project / "Source")
        script = {"table-row": "fill_table.py", "tuning": "fill_table.py", "blueprint": "make_lever.py"}.get(task["id"])
        if script:
            ok, why = self.build()
            assert ok, why
            self.python(HERE / "real" / script)

    def wrong(self, task):
        """What looks done and is not; None where the start itself is that."""
        edit = {
            "property": ("Source/Bench/DoorActor.h", "\tfloat Openness = 0.f;", "\tUPROPERTY(EditAnywhere, Category = \"Door\")\n\tfloat OpenSeconds = 0.8f;\n\n\tfloat Openness = 0.f;"),
            "table-row": ("Data/Enemies.csv", "Archer,55,280\n", "Archer,55,280\nBrute,220,260\n"),
            "tuning": ("Source/Bench/Enemy.cpp", "return 18.f;", "return 14.f;"),
        }.get(task["id"])
        if edit:
            path = self.project / edit[0]
            path.write_text(path.read_text().replace(edit[1], edit[2]))
        elif task["id"] == "fix-error":
            (self.project / "Source/Bench/Guard.cpp").write_text('#include "Guard.h"\n\nbool AGuard::ReturnToPost()\n{\n\treturn false;\n}\n')
        elif task["id"] == "test":
            self.answer(task)
            path = self.project / "Source/Bench/DamageTest.cpp"
            path.write_text("".join(l for l in path.read_text().splitlines(True) if "less than no armor" not in l))
        else:
            return False
        return True


def validate(bench, ids):
    """A check that cannot fail, or cannot pass, measures nothing."""
    bad = 0
    for tid in ids:
        task = TASKS[tid]
        bench.reset(task)
        at_start = bench.check(task)
        bench.reset(task)
        at_wrong = bench.check(task) if bench.wrong(task) else (False, "the start is the wrong answer")
        bench.reset(task)
        bench.answer(task)
        at_real = bench.check(task)
        ok = not at_start[0] and not at_wrong[0] and at_real[0]
        bad += not ok
        print(f"{'ok ' if ok else 'BAD'} {tid}\n      start: {at_start[1]}\n      wrong: {at_wrong[1]}\n      real:  {at_real[1]}", flush=True)
    return bad


# ---- run: one agent on one task -------------------------------------------------------------

def plugin_at(ref, into):
    """The plugin as it is here, or as it was at a commit."""
    if not ref:
        return REPO / PLUGIN
    into = Path(into) / "plugin"
    into.mkdir(parents=True)
    tar = subprocess.run(["git", "archive", ref, PLUGIN], cwd=REPO, capture_output=True)
    if tar.returncode:
        raise SystemExit(f"no plugin at {ref}: {tar.stderr.decode().strip()}")
    subprocess.run(["tar", "x", "-C", str(into)], input=tar.stdout, check=True)
    return into / PLUGIN


def arm_args(bench, arm, plugin, relay):
    """What the arm gives the agent, beside the task."""
    engine = bench.engine
    allowed = [*agents.READ, "Edit", "Write", f"Bash(bash {engine.build}:*)", f"Bash({engine.build}:*)", f"Bash({engine.editor}:*)"]
    if arm == "bare":
        return allowed, ["--append-system-prompt", f"The Unreal Engine is in {engine.root}. No window may open on this machine: start the engine with {engine.editor} and -nullrhi."]
    skills = bench.project / ".claude/skills"
    shutil.copytree(plugin / "skills", skills)
    manifest = json.loads((plugin / "plugin.json").read_text())
    server = manifest["mcp_servers"][0]
    text = f"### {manifest['name']} plugin\n\n{(plugin / manifest['instructions']).read_text().strip()}\n\nMCP server `{server['name']}`: {server['description']}\nTools: {', '.join(server['tools'])}"
    config = {"mcpServers": {server["name"]: {"command": str(relay), "args": server["args"], "env": {"UE_ROOT": str(engine.root)}}}}
    return [*allowed, "Skill", "ToolSearch", "mcp__" + server["name"]], ["--append-system-prompt", text, "--mcp-config", json.dumps(config)]


def read(lines, row):
    """What Claude Code's stream says of a run, in the row's words (those of bench/agents)."""
    seen = set()
    for line in lines:
        try:
            j = json.loads(line)
        except ValueError:
            continue
        if j.get("type") == "system" and j.get("subtype") == "init":
            row.update(tools_offered=len(j.get("tools", [])), claude=j.get("claude_code_version"), ran_on=j.get("model"))
        elif j.get("type") == "assistant" and not j.get("parent_tool_use_id"):
            m = j["message"]
            u = m.get("usage", {})
            if m.get("id") not in seen and not seen:
                row["first_turn_tokens"] = u.get("input_tokens", 0) + u.get("cache_creation_input_tokens", 0) + u.get("cache_read_input_tokens", 0)
            seen.add(m.get("id"))
            for b in m.get("content", []):
                if b.get("type") == "tool_use":
                    row["calls"][b["name"]] = row["calls"].get(b["name"], 0) + 1
                    said = json.dumps(b.get("input", {}))
                    row["builds"] += b["name"].endswith("ue_build") or (b["name"] == "Bash" and "Build.sh" in said)
        elif j.get("type") == "result":
            u = j.get("usage", {})
            row.update(turns=j.get("num_turns"), cost_usd=j.get("total_cost_usd"), answer=(j.get("result") or "")[:600], ended=j.get("subtype"),
                       tokens_in=u.get("input_tokens", 0) + u.get("cache_creation_input_tokens", 0) + u.get("cache_read_input_tokens", 0),
                       tokens_out=u.get("output_tokens", 0), denied=len(j.get("permission_denials") or []), error=bool(j.get("is_error")))
    row["call_count"] = sum(row["calls"].values())
    return row


def run_one(bench, task, arm, name, model, effort, plugin, relay, limit, claude="claude"):
    bench.reset(task)
    allowed, args = arm_args(bench, arm, plugin, relay)
    argv = [claude, "-p", task["prompt"], "--model", model, "--output-format", "stream-json", "--verbose", "--no-session-persistence", "--max-turns", "80",
            "--strict-mcp-config", "--permission-mode", "acceptEdits", *(["--effort", effort] if effort else []), *args, "--allowedTools", *allowed]
    # No Relay answers for this agent: it is not one of its sessions.
    env = {k: v for k, v in os.environ.items() if k not in agents.NOT_INHERITED and not k.startswith("RELAY_")}
    env.update(UE_ROOT=str(bench.engine.root), UE_PROJECT=str(bench.uproject))
    started = time.time()
    with tempfile.TemporaryFile("w+") as out:
        p = subprocess.Popen(argv, cwd=bench.project, env=env, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.DEVNULL, text=True, start_new_session=True)
        try:
            p.wait(timeout=limit)
            timed_out = False
        except subprocess.TimeoutExpired:
            os.killpg(p.pid, signal.SIGKILL)
            p.wait()
            timed_out = True
        out.seek(0)
        row = {"task": task["id"], "kind": "live" if task.get("live") else "offline", "arm": name, "model": model, "effort": effort,
               "wall_s": round(time.time() - started, 1), "timed_out": timed_out, "calls": {}, "builds": 0, "first_turn_tokens": None}
        read(out, row)
    row["pass"], row["why"] = bench.check(task)
    return row


def rows_in(path):
    return [json.loads(l) for l in Path(path).read_text().splitlines() if l.strip()] if Path(path).exists() else []


def report(rows):
    """A line for each arm and model over the tasks all of them ran: each task's median, then their sum."""
    groups = {}
    for row in rows:
        groups.setdefault((row["arm"], row.get("ran_on") or row["model"], row.get("effort")), {}).setdefault(row["task"], []).append(row)
    shared = set.intersection(*(set(g) for g in groups.values())) if groups else set()
    if not shared:
        print("No task was run on all of them.")
        return
    print(f"{len(shared)} tasks all of them ran: {', '.join(sorted(shared))}\n")
    print("| Arm | Model | Passed | Tokens in | Tokens out | Calls | Builds | Seconds |\n|---|---|---:|---:|---:|---:|---:|---:|")
    for (arm, model, effort), tasks in sorted(groups.items(), key=str):
        every = [r for t in shared for r in tasks[t]]
        total = lambda key: sum(statistics.median(r.get(key) or 0 for r in tasks[t]) for t in shared)
        print(f"| {arm} | {model}{f' at {effort}' if effort else ''} | {sum(r['pass'] for r in every)} of {len(every)} | {total('tokens_in'):,.0f} | {total('tokens_out'):,.0f} "
              f"| {total('call_count'):.0f} | {total('builds'):.0f} | {total('wall_s'):.0f} |")
    for (arm, model, _), tasks in sorted(groups.items(), key=str):
        for t in sorted(shared):
            for r in tasks[t]:
                if not r["pass"]:
                    print(f"\n{arm}, {model}, {t}: {r['why']}")
    if min(len(tasks[t]) for tasks in groups.values() for t in shared) < 3:
        print("\nFewer than three runs of a task: a pilot, not a result.")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("list")
    for name in ("setup", "validate", "run"):
        c = sub.add_parser(name)
        c.add_argument("--at", required=True, help="a folder outside every repository, on a disk with 2 GB free")
        c.add_argument("--engine", default=str(Engine.find()), help="UE_ROOT, or the newest in ~/Applications")
        if name != "setup":
            c.add_argument("tasks", nargs="*")
            c.add_argument("--offline", action="store_true", help="only the tasks that need no editor of the agent's own")
    c.add_argument("--arm", default="plugin", choices=sorted(ARMS))
    c.add_argument("--plugin-ref", help="the plugin as it was at this commit or branch, to compare a change; as it is here when not given")
    c.add_argument("--relay", default=shutil.which("relay") or str(REPO / "target/release/relay"), help="the relay program whose tools the arm has")
    c.add_argument("--model", default="opus")
    c.add_argument("--effort")
    c.add_argument("--runs", type=int, default=1)
    c.add_argument("--limit", type=int, default=1800, help="seconds an agent gets")
    c.add_argument("--out", required=True)
    c.add_argument("--go", action="store_true", help="really start the agents: this spends usage")
    c = sub.add_parser("report")
    c.add_argument("rows")
    a = ap.parse_args()
    if a.cmd == "list":
        for t in TASKS.values():
            print(f"{t['id']:10s} {'live' if t.get('live') else 'offline':8s} {t['prompt']}")
        return 0
    if a.cmd == "report":
        return report(rows_in(a.rows))
    bench = Bench(a.at, Engine(a.engine))
    if a.cmd == "setup":
        return bench.setup()
    ids = a.tasks or [t["id"] for t in TASKS.values() if not (a.offline and t.get("live"))]
    if set(ids) - set(TASKS):
        raise SystemExit("no such task: " + ", ".join(set(ids) - set(TASKS)))
    if a.cmd == "validate":
        return 1 if validate(bench, ids) else 0
    name = a.arm + (f"@{a.plugin_ref}" if a.plugin_ref and a.arm == "plugin" else "")
    print(f"{len(ids)} tasks, {a.runs} times each, on {a.model}, arm {name}: {ARMS[a.arm]}.\nThe tasks: {', '.join(ids)}. Rows go to {a.out}.")
    if not a.go:
        print("Nothing was started: this spends usage. The same command with --go runs it.")
        return 0
    if a.arm == "plugin" and not Path(a.relay).is_file():
        raise SystemExit(f"no relay program at {a.relay}; give --relay")
    with tempfile.TemporaryDirectory() as tmp:
        plugin = plugin_at(a.plugin_ref, tmp) if a.arm == "plugin" else None
        for _ in range(a.runs):
            for tid in ids:
                row = run_one(bench, TASKS[tid], a.arm, name, a.model, a.effort, plugin, a.relay, a.limit)
                if row.get("turns") is None and not row["timed_out"]:
                    raise SystemExit(f"Claude Code ended {tid} without doing it; is it signed in, and is usage left?")
                row.update(date=time.strftime("%Y-%m-%d"), playing=agents.playing())
                with open(a.out, "a") as f:
                    f.write(json.dumps(row) + "\n")
                print(f"{'pass' if row['pass'] else 'FAIL'} {tid:10s} in {row.get('tokens_in')}  out {row.get('tokens_out')}  calls {row['call_count']}  builds {row['builds']}  {row['wall_s']} s  {row['why']}", flush=True)
    bench.stop_editors()
    return report(rows_in(a.out))


if __name__ == "__main__":
    sys.exit(main())

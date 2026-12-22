#!/usr/bin/env python3
"""The bench itself, against a stand-in for the engine and one for Claude Code: that the game is put back
between runs, that each check refuses what it should, and what a row holds.   python3 bench/unreal/test_unreal.py

The stand-in engine reads the sources and says what the real one would say of these six tasks, no more:
whether the C++ in `fixture/` and `checks/` compiles is for `validate` with a real engine."""
import contextlib, io, json, os, sys, tempfile, unittest
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import unreal

BUILD = '''#!/usr/bin/env python3
import sys
from pathlib import Path
root = Path(next(a for a in sys.argv if a.startswith("-Project="))[9:]).parent
source = root / "Source/Bench"
guard = source / "Guard.cpp"
text = guard.read_text() if guard.exists() else ""
if "AAIController" in text and "AIController.h" not in text:
    sys.exit(print(f"{guard}:5:2: error: unknown type name 'AAIController'") or 6)
if "AIController.h" in text and "AIModule" not in (source / "Bench.Build.cs").read_text():
    sys.exit(print(f"{guard}:3:10: fatal error: 'AIController.h' file not found") or 6)
if "EPathFollowingRequestResult" in text and "PathFollowingComponent.h" not in text:
    sys.exit(print(f"{guard}:12:85: error: no member named 'Failed' in namespace 'EPathFollowingRequestResult'") or 6)
# As the real one: only a file newer than what was made of it is taken in again.
made = root / "Binaries/made"
made.mkdir(parents=True, exist_ok=True)
for p in source.glob("*"):
    if not (made / p.name).exists() or p.stat().st_mtime > (made / p.name).stat().st_mtime:
        (made / p.name).write_text(p.read_text())
(root / "Binaries/built").write_text("".join((made / p.name).read_text() for p in sorted(source.glob("*"))))
print("Result: Succeeded")
'''
EDITOR = '''#!/usr/bin/env python3
import json, os, re, subprocess, sys
from pathlib import Path
# The trace server it leaves behind, with its output still open.
subprocess.Popen(["sleep", "20"], start_new_session=True)
root = Path(sys.argv[1]).parent
code, assets = (root / "Binaries/built").read_text(), root / "Content/Bench"
arg = lambda name: next((a.split("=", 1)[1] for a in sys.argv if a.startswith(name + "=")), "")
if arg("-ExecutePythonScript"):
    script = re.search(r"open\\('([^']+)'", Path(arg("-ExecutePythonScript")).read_text())[1]
    assets.mkdir(parents=True, exist_ok=True)
    if "lever" in script:
        (assets / "BP_Lever.uasset").write_text("3 Glow 800")
    else:
        (assets / "DT_Enemies.uasset").write_text((root / "Data/Enemies.csv").read_text())
    sys.exit(print("BENCH_MADE"))
table = (assets / "DT_Enemies.uasset").read_text()
broken, own = os.environ.get("BENCH_BROKEN", ""), (root / "Source/Bench/DamageTest.cpp")
said = {
    "BenchCheck.Property": "float OpenSeconds = 0.8f" in code and "/ 1.2f" not in code,
    "BenchCheck.Guard": True,
    "BenchCheck.Row": "Brute,220,260" in table,
    "BenchCheck.Tuning": "Mine->BlowDamage" in code and ",14" in table,
    "BenchCheck.Blueprint": (assets / "BP_Lever.uasset").exists(),
}
if own.exists():
    words = {"half": "takes half", "least": "at least 1", "negative": "less than no armor"}
    said["Bench.Damage.Armor"] = not broken or "BENCH_BROKEN" not in code or words[broken] not in own.read_text()
wanted = re.search(r"RunTests ([^;]+);", arg("-ExecCmds"))[1]
tests = [{"fullTestPath": k, "state": "Success" if v else "Fail", "entries": [] if v else [{"event": {"type": "Error", "message": k + " does not hold"}}]} for k, v in said.items()
         if k.startswith(wanted) and (k + '"') in code]
Path(arg("-ReportExportPath"), "index.json").write_text("\\ufeff" + json.dumps({"tests": tests}))
'''
CLAUDE = '''#!/usr/bin/env python3
import json, os, sys
from pathlib import Path
assert "RELAY_SESSION" not in os.environ and Path(".claude/skills/unreal-cpp/SKILL.md").exists()
assert json.loads(sys.argv[sys.argv.index("--mcp-config") + 1])["mcpServers"]["unreal"]["args"] == ["unreal-mcp"]
path = Path("Source/Bench/DoorActor.h"); path.write_text(path.read_text().replace("float Openness = 0.f;", "UPROPERTY(EditAnywhere) float OpenSeconds = 0.8f; float Openness = 0.f;"))
path = Path("Source/Bench/DoorActor.cpp"); path.write_text(path.read_text().replace("1.2f", "OpenSeconds"))
use = lambda n, **i: {"type": "tool_use", "name": n, "input": i}
usage = {"input_tokens": 10, "cache_read_input_tokens": 90, "output_tokens": 5}
for line in ({"type": "system", "subtype": "init", "tools": ["Read"], "model": "claude-x"},
             {"type": "assistant", "message": {"id": "a", "usage": usage, "content": [use("Edit")]}},
             {"type": "assistant", "message": {"id": "b", "usage": usage, "content": [use("mcp__unreal__ue_build"), use("Bash", command="bash /e/Build.sh")]}},
             {"type": "result", "subtype": "success", "num_turns": 3, "total_cost_usd": 0.1, "result": "Done.", "usage": usage}):
    print(json.dumps(line))
'''


class TheBench(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dir = tempfile.TemporaryDirectory()
        at = Path(cls.dir.name)
        for name, text in (("ue/Engine/Build/BatchFiles/Linux/Build.sh", BUILD), ("ue/Engine/Binaries/Linux/UnrealEditor-Cmd", EDITOR), ("claude", CLAUDE)):
            (at / name).parent.mkdir(parents=True, exist_ok=True)
            (at / name).write_text(text)
            (at / name).chmod(0o755)
        cls.claude = at / "claude"
        cls.bench = unreal.Bench(at / "bench", unreal.Engine(at / "ue"))
        # The engine's script is started with bash; the stand-in is Python.
        real = unreal.ran
        unreal.ran = lambda argv, *a, **k: real([sys.executable, *argv[1:]] if argv[0] == "bash" else argv, *a, **k)
        with contextlib.redirect_stdout(io.StringIO()):
            cls.bench.setup()

    def test_every_check_refuses_the_start_and_a_wrong_answer_and_takes_the_real_one(self):
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            bad = unreal.validate(self.bench, list(unreal.TASKS))
        self.assertEqual(bad, 0, said.getvalue())
        self.assertIn("lost what it was there for", said.getvalue())
        self.assertIn("does not notice the rule broken: negative", said.getvalue())

    def test_a_run_is_scored_and_the_game_is_put_back(self):
        os.environ["RELAY_SESSION"] = "1"
        row = unreal.run_one(self.bench, unreal.TASKS["property"], "plugin", "plugin", "x", None, unreal.plugin_at(None, None), "relay", 60, str(self.claude))
        self.assertEqual((row["pass"], row["builds"], row["call_count"], row["tokens_in"], row["first_turn_tokens"], row["ran_on"]), (True, 2, 3, 100, 100, "claude-x"), row)
        self.bench.reset()
        self.assertIn("1.2f", (self.bench.project / "Source/Bench/DoorActor.cpp").read_text())
        self.assertFalse((self.bench.project / ".claude").exists() or (self.bench.project / "Source/Bench/BenchCheck.cpp").exists())
        said = io.StringIO()
        with contextlib.redirect_stdout(said):
            unreal.report([row, {**row, "arm": "plugin@main", "pass": False, "why": "does not build", "tokens_in": 200}])
        self.assertIn("| plugin@main | claude-x | 0 of 1 | 200 | 5 | 3 | 2 |", said.getvalue())
        self.assertIn("a pilot", said.getvalue())

    def test_a_folder_in_a_repository_is_refused(self):
        with self.assertRaises(SystemExit):
            unreal.Bench(unreal.REPO / "target/x", self.bench.engine)


if __name__ == "__main__":
    unittest.main()

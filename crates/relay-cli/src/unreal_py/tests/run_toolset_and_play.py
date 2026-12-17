# Checks toolset.py (finding, describing and calling the engine's tools) and play.py's playtest
# without an engine. Usage: python3 run_toolset_and_play.py   (exit status 0 when every check holds)
import contextlib, io, json, os, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import unreal


def check(cond, what):
    if not cond:
        print("FAIL:", what)
        sys.exit(1)


NUM, STR = {"type": "number"}, {"type": "string"}
REF = {"type": "object", "title": "/Script/Engine.Actor", "properties": {"refPath": STR}}
VEC = {"type": "object", "title": "Vector", "properties": {"x": NUM, "y": NUM, "z": NUM}, "required": ["x", "y", "z"]}


def made(name, description, props, required=(), out=None):
    return {"name": name, "description": description, "inputSchema": {"type": "object", "properties": props, "required": list(required)},
            "outputSchema": {"properties": {"returnValue": out}} if out else {}}


SETS = [
    {"name": "EditorToolset.LevelToolset", "description": "Levels. And more.", "tools": [
        made("EditorToolset.LevelToolset.TraceWorld", "Traces a line.\nMore.", {"start": VEC, "end": VEC, "ignore": {"type": "array", "items": REF}}, ["start", "end"], {"type": "object", "title": "Hit", "properties": {"actor": REF}}),
        made("EditorToolset.LevelToolset.Make", "Makes a level.", {"folder": {"type": "object", "properties": {"path": STR}}}),
        made("EditorToolset.LevelToolset.Label", "Names an actor.", {"actor": REF}, ["actor"], STR)]},
    {"name": "InputToolset.InputToolset", "description": "Keys.", "tools": [
        made("InputToolset.InputToolset.ApplyInput", "Presses keys and holds them.", {"request": {"type": "object", "title": "Ask", "properties": {"seconds": NUM, "mode": {"enum": ["Tap", "Hold"]}}}}, ["request"]),
        made("InputToolset.InputToolset.Shot", "A picture.", {})]},
]
called, waiting, ticks = [], [], []


class Result:
    def __init__(self, value=None, error="", done=True):
        self.value, self.error, self.is_complete = json.dumps({"returnValue": value}), error, done


class ToolsetRegistry:
    @staticmethod
    def is_available(): return True
    @staticmethod
    def is_toolset_registered(_name): return True
    @staticmethod
    def get_all_toolset_json_schemas(): return json.dumps(SETS)
    @staticmethod
    def execute_tool(toolset, tool, args):
        called.append((toolset, tool, json.loads(args)))
        if tool == "TraceWorld":
            return Result({"actor": {"refPath": "/Game/M.M:PersistentLevel.Crate"}, "distance": 5})
        if tool == "Make":
            return Result({"bSuccess": False, "errorMessage": "the folder is read-only"})
        if tool == "Query":
            return Result({"results": [{"ref": "q_7"}] if "text(Play)" in args else []})
        if tool == "Click":
            return Result({"result": "Handled", "handler": {"description": "SButton"}})
        if tool == "Shot":
            return Result({"mimeType": "image/png", "data": "aGk="})
        if tool == "ApplyInput":
            waiting.append(Result({"entries": [{"heldTicks": 9, "handledTicks": 0, "bHasHandler": False}]}, done=False))
            return waiting[-1]
        return Result("Crate")


unreal.ToolsetRegistry = ToolsetRegistry
unreal.register_slate_post_tick_callback = lambda f: ticks.append(f) or f
unreal.unregister_slate_post_tick_callback = lambda f: ticks.remove(f)
COMMON = open(os.path.join(SRC, "common.py")).read()


def run(script, args):
    said = io.StringIO()
    scope = {"ARGS_JSON": json.dumps(args)}
    with contextlib.redirect_stdout(said):
        exec(compile(COMMON + "\n" + open(os.path.join(SRC, script)).read(), script, "exec"), scope)
    return json.loads(said.getvalue().split("RELAY_JSON:", 1)[1])


def toolset(action, **args):
    return run("toolset.py", dict(args, action=action))


found = toolset("find", query="press the keys")["_text"].split("\n")
check(found[0] == "InputToolset.ApplyInput(request: {seconds?: num, mode?: Tap|Hold}): Presses keys and holds them.", "the signature found: %s" % found)
check(toolset("find")["_text"] == "LevelToolset 3, InputToolset 2", "the toolsets and their sizes")
text = toolset("describe", names=["LevelToolset"])["_text"]
check("TraceWorld(start: vec, end: vec, ignore?: ref<Actor>[]) -> Hit: Traces a line." in text, "a toolset described: %s" % text)

out = tempfile.mkdtemp()
say = toolset("call", id=1, out_dir=out, calls=[
    {"tool": "TraceWorld", "args": {"start": [0, 0, 9], "End": [0, 0, 0], "ignore": "/Game/A"}, "as": "hit"},
    {"tool": "LevelToolset.Label", "args": {"actor": "$hit.actor"}}, {"tool": "Shot"}])
check(say["done"] and [r.get("result") for r in say["results"]][1] == "Crate", "three calls in one go: %s" % say)
check(called[0][2] == {"start": {"x": 0, "y": 0, "z": 9}, "end": {"x": 0, "y": 0, "z": 0}, "ignore": [{"refPath": "/Game/A.A"}]}, "arguments in the engine's form: %s" % (called[0],))
check(called[1][2] == {"actor": {"refPath": "/Game/M.M:PersistentLevel.Crate"}}, "an earlier result used: %s" % (called[1],))
check(open(say["_images"][0]["path"]).read() == "hi" and "aGk=" not in json.dumps(say), "the picture is a file, not text")

say = toolset("call", id=2, out_dir=out, calls=[{"tool": "Label", "args": {"actr": "x"}}, {"tool": "Shot"}])
check("'actr'" in say["results"][0]["error"] and "Signature: LevelToolset.Label(actor: ref<Actor>)" in say["results"][0]["error"] and say["skipped"] == 1, "a wrong name says what is right, and the rest waits: %s" % say)
say = toolset("call", id=2, out_dir=out, calls=[{"tool": "LevelToolset.TraceWrld"}])
check("Closest: LevelToolset.TraceWorld" in say["results"][0]["error"], "a wrong tool: %s" % say)

say = toolset("call", id=2, out_dir=out, calls=[{"tool": "Make", "args": {"folder": "/Game/T"}}, {"tool": "Shot"}])
check(called[-1][2] == {"folder": {"path": "/Game/T"}} and say["results"][0]["error"] == "the folder is read-only" and say["skipped"] == 1, "a one-field struct given bare, and a failure inside an answer stops the rest: %s" % say)

say = toolset("call", id=3, out_dir=out, calls=[{"tool": "ApplyInput", "args": {"seconds": 2}}, {"tool": "Shot"}])
check(not say["done"] and called[-1][2] == {"request": {"seconds": 2}}, "a lone struct's fields may be given bare, and a slow call is waited for: %s" % say)
ticks[0](0.1)
check(not toolset("poll")["done"], "still waiting")
waiting[-1].is_complete = True
ticks[0](0.1)
say = toolset("poll")
check(say["done"] and len(say["results"]) == 2 and not ticks, "the rest runs when it is done: %s" % say)


# ---- the playtest
clock = [0.0]
at = [0.0]


class Pawn:
    def get_actor_location(self): return unreal.Vector(at[0], 0, 100)
    def get_velocity(self): return type("V", (), {"length": lambda s: 300.0 if clock[0] > 1 else 0.0})()


playing = [True]
unreal.ObjectIterator, unreal.TextBlock = (lambda which: []), object
unreal.LevelEditorSubsystem, unreal.UnrealEditorSubsystem, unreal.World = "les", "ues", object
unreal.get_editor_subsystem = lambda which: type("S", (), {"is_in_play_in_editor": lambda s: playing[0], "get_game_world": lambda s: "world"})()
unreal.GameplayStatics = type("G", (), {"get_real_time_seconds": staticmethod(lambda w: clock[0]), "get_player_controller": staticmethod(lambda w, i: None), "get_player_pawn": staticmethod(lambda w, i: Pawn())})
run("play.py", {"action": "drive", "every": 0.5, "input": [{"at": 1, "key": ["W", "LeftShift"], "hold": 1}, {"at": 1.2, "click": "Play"}, {"at": 1.3, "click": "Quit"}, {"at": 9, "key": "E"}], "expect": [
    {"that": "speed > 200", "by": 2}, {"that": "x > 1000", "by": 2}, {"that": "z == 100", "when": "always"}, {"that": "x < 3", "when": "always"}, {"that": "x == 5", "at": 4}]})
for step in range(31):
    clock[0], at[0] = step / 10, step / 5
    ticks[0](0.1)
    if step == 20:
        waiting[-1].is_complete = True
report = run("play.py", {"action": "drive_report"})
pressed = [c for c in called if c[1] == "ApplyInput"]
check(pressed[-1][2]["request"]["entries"] == [{"key": {"keyName": "W"}, "value": {"x": 1.0, "y": 0.0, "z": 0.0}}, {"key": {"keyName": "LeftShift"}, "value": {"x": 1.0, "y": 0.0, "z": 0.0}}], "two keys together: %s" % pressed)
check([e["ok"] for e in report["expect"]] == [True, False, True, False, False] and not report["passed"], "what held and what did not: %s" % report["expect"])
check(report["expect"][3]["t"] == 1.5, "the first frame an 'always' broke")
became = {i["pressed"] if isinstance(i["pressed"], str) else "keys": i for i in report["input"]}
check("no handler is bound" in became["keys"]["unhandled"] and "ended before" in became["E"]["error"], "what became of the presses: %s" % became)
check(became["click Play"]["handled_by"] == "SButton" and "text or name 'Quit'" in became["click Quit"]["error"], "a click by text, and one on nothing: %s" % became)
check(report["samples"]["columns"] == ["t", "x", "y", "z", "speed"] and 5 <= len(report["samples"]["rows"]) <= 8 and not ticks, "the samples: %s" % report["samples"])
print("ok")

#!/usr/bin/env python3
"""Stands in for Engine/Build/BatchFiles/Linux/Build.sh in unreal_seed.rs's tests.

It decides what to compile the way UnrealBuildTool does: a file is compiled when its object is
missing, when its command line (absolute paths in it) is another than last time, or when the source
or a header it includes is newer than the object. And it trusts its makefile, which names the
project it was made for: given another project's, it would build that one, which is an error here.
Each compile's arguments are in a response file beside its object, which `ue_build` runs again itself
(unreal_compile.rs). With FAKE_CXX in the environment it really compiles. FAKE_UBT_START and FAKE_UBT_LINK are
milliseconds those take. With a program UnrealEditor running on the project it makes a numbered
hot-reload module, unless told -NoHotReloadFromIDE (and not listening with FAKE_UBT_DEAF).

Three habits of the real one that broke builds on a PC (Unreal 5.9, 21 December 2026):
- it moves the last build's Trace.uba in the person's own folder aside before it waits for its turn, so
  the second of two builds started together finds it gone and dies;
- then it waits for its turn, one build at a time for each engine;
- a file saved less than a second after its object was made counts as unchanged.
"""
import fcntl, glob, hashlib, json, os, re, subprocess, sys, time as clock

target, platform, _ = sys.argv[1:4]
options = sys.argv[4:]
project = next(o.split("=", 1)[1] for o in options if o.startswith("-Project="))
only = [o.split("=", 1)[1] for o in options if o.startswith("-SingleFile=")]
root = os.path.dirname(project)
assert os.path.isfile(project), project

clock.sleep(int(os.environ.get("FAKE_UBT_START", 0)) / 1000)
with open(os.path.join(root, "Saved/ubt-runs") if os.path.isdir(root + "/Saved") else os.devnull, "a") as runs:
    runs.write(" ".join(sys.argv[1:]) + "\n")


def editor_runs():
    for pid in filter(str.isdigit, os.listdir("/proc")):
        try:
            if os.path.basename(os.readlink("/proc/%s/exe" % pid)) == "UnrealEditor" and project.encode() in open("/proc/%s/cmdline" % pid, "rb").read():
                return True
        except OSError:
            pass
    return False


own = os.path.join(os.environ.get("XDG_CONFIG_HOME") or os.path.expanduser("~/.config"), "Epic/UnrealBuildTool")
os.makedirs(own, exist_ok=True)
trace = os.path.join(own, "Trace.uba")
if os.path.exists(trace):
    # A file beside this one makes these moments long enough for two to meet in.
    slow = 0.4 if os.path.exists(os.path.join(os.path.dirname(os.path.abspath(__file__)), "slow-start")) else 0
    clock.sleep(slow)
    try:
        os.replace(trace, os.path.join(own, "Trace-backup.uba"))
    except FileNotFoundError:
        print("Unhandled exception. System.IO.FileNotFoundException: Could not find file '%s'.\n   at EpicGames.Core.Log.BackupLogFile(FileReference outputFile)" % trace)
        sys.exit(134)
    clock.sleep(slow)
turn = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "turn"), "w")
fcntl.flock(turn, fcntl.LOCK_EX)
open(trace, "w").close()
BLIND = 1_000_000_000

build = os.path.join(root, "Intermediate/Build", platform, "x64/UnrealEditor/Development", target)
os.makedirs(build, exist_ok=True)
makefile = os.path.join(build, "Makefile.json")
if os.path.exists(makefile):
    made = json.load(open(makefile))["root"]
    if made != root:
        print("ERROR: the makefile is of %s, this is %s" % (made, root))
        print("Result: Failed (OtherCompilationError)")
        sys.exit(6)
json.dump({"root": root}, open(makefile, "w"))
history_file = os.path.join(build, "ActionHistory.json")
history = json.load(open(history_file)) if os.path.exists(history_file) else {}
time = lambda path: os.stat(path).st_mtime_ns if os.path.exists(path) else None

todo = []
for source in sorted(glob.glob(root + "/Source/**/*.cpp", recursive=True)):
    if only and source not in only:
        continue
    obj = os.path.join(build, os.path.basename(source) + ".o")
    # The word a real one says a precompiled header with, where no compiler minds it.
    arguments = '-c\n-DPCH="-include-pch"\n-I"%s/Source"\n"%s"\n-o "%s"\n' % (root, source, obj)
    command = "%s %s" % (os.environ.get("FAKE_CXX", "cc"), arguments)
    reads = [source] + [os.path.join(root, "Source", h) for h in re.findall(r'#include "([^"]+)"', open(source).read())]
    if time(obj) is None or history.get(obj) != hashlib.sha256(command.encode()).hexdigest() or any((time(r) or 0) > time(obj) + BLIND for r in reads):
        todo.append((source, obj, command, arguments))
numbered = ("-NoHotReloadFromIDE" not in options or "FAKE_UBT_DEAF" in os.environ) and "-NoLink" not in options and editor_runs()
library = os.path.join(root, "Binaries", platform, "libUnrealEditor-Game%s.so" % ("-0001" if numbered else ""))
failed = 0
for n, (source, obj, command, arguments) in enumerate(todo, 1):
    print("[%d/%d] Compile %s" % (n, len(todo), os.path.basename(source)))
    if "FAKE_ERROR" in open(source).read():
        print("%s:1:1: error: FAKE_ERROR" % source)
        failed += 1
        continue
    open(obj + ".rsp", "w").write(arguments)
    if os.environ.get("FAKE_CXX"):
        subprocess.run([os.environ["FAKE_CXX"], "@" + obj + ".rsp"], check=True)
    else:
        open(obj, "w").write(source)
    history[obj] = hashlib.sha256(command.encode()).hexdigest()
json.dump(history, open(history_file, "w"))
if failed:
    print("Result: Failed (OtherCompilationError)")
    sys.exit(6)
objects = glob.glob(build + "/*.o")
if not only and "-NoLink" not in options and (time(library) is None or any(time(o) > time(library) for o in objects)):
    os.makedirs(os.path.dirname(library), exist_ok=True)
    if os.path.exists(library):
        os.remove(library)
    clock.sleep(int(os.environ.get("FAKE_UBT_LINK", 0)) / 1000)
    print("Link " + os.path.basename(library))
    open(library, "w").write("".join(sorted(open(o, errors="replace").read()[:200] for o in objects)))
    json.dump({"BuildId": "e1", "Modules": {"Game": os.path.basename(library)}}, open(os.path.join(os.path.dirname(library), "UnrealEditor.modules"), "w"))
if not todo:
    print("Target is up to date")
print("Result: Succeeded")

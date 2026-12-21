#!/usr/bin/env python3
"""Stands in for Engine/Build/BatchFiles/Linux/Build.sh in unreal_seed.rs's tests.

It decides what to compile the way UnrealBuildTool does: a file is compiled when its object is
missing, when its command line (absolute paths in it) is another than last time, or when the source
or a header it includes is newer than the object. And it trusts its makefile, which names the
project it was made for: given another project's, it would build that one, which is an error here.
With FAKE_CXX in the environment it really compiles.
"""
import glob, hashlib, json, os, re, subprocess, sys

target, platform, _ = sys.argv[1:4]
options = sys.argv[4:]
project = next(o.split("=", 1)[1] for o in options if o.startswith("-Project="))
only = [o.split("=", 1)[1] for o in options if o.startswith("-SingleFile=")]
root = os.path.dirname(project)
assert os.path.isfile(project), project
build = os.path.join(root, "Intermediate/Build", platform, target)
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
    command = "%s -I%s/Source -c %s -o %s" % (os.environ.get("FAKE_CXX", "cc"), root, source, obj)
    reads = [source] + [os.path.join(root, "Source", h) for h in re.findall(r'#include "([^"]+)"', open(source).read())]
    if time(obj) is None or history.get(obj) != hashlib.sha256(command.encode()).hexdigest() or any((time(r) or 0) > time(obj) for r in reads):
        todo.append((source, obj, command))
library = os.path.join(root, "Binaries", platform, "libUnrealEditor-Game.so")
failed = 0
for n, (source, obj, command) in enumerate(todo, 1):
    print("[%d/%d] Compile %s" % (n, len(todo), os.path.basename(source)))
    if "FAKE_ERROR" in open(source).read():
        print("%s:1:1: error: FAKE_ERROR" % source)
        failed += 1
        continue
    if os.environ.get("FAKE_CXX"):
        subprocess.run(command, shell=True, check=True)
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
    print("Link libUnrealEditor-Game.so")
    open(library, "w").write("".join(sorted(open(o, errors="replace").read()[:200] for o in objects)))
    json.dump({"BuildId": "e1", "Modules": {"Game": os.path.basename(library)}}, open(os.path.join(os.path.dirname(library), "UnrealEditor.modules"), "w"))
if not todo:
    print("Target is up to date")
print("Result: Succeeded")

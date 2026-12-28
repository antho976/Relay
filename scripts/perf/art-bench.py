#!/usr/bin/env python3
"""art-bench.py <relay-art> [runs]: relay-art's numbers on this machine (docs/ART.md, "Measuring"), asked of the program itself: each recipe
made with nothing kept, made again by a new process from what is on the disk, a warm call and a warm edit through the daemon, and a small
picture. One JSON line each, the best of the runs (3). Its daemon, cache and files lie in a folder made for the run; the graphics card
is left alone. art-bench.fish builds the program and keeps the lines."""
import datetime, json, os, platform, shutil, subprocess, sys, tempfile, time

program, runs = os.path.realpath(sys.argv[1]), int(sys.argv[2]) if len(sys.argv) > 2 else 3
recipes = os.path.join(os.path.dirname(os.path.realpath(__file__)), "../../crates/relay-art/recipes")
top = tempfile.mkdtemp(prefix="art-bench-")
work = top + "/work"
for d in ("work", "home", "run"): os.makedirs(f"{top}/{d}")
env = {"PATH": "/usr/bin:/bin", "HOME": top + "/home", "XDG_CACHE_HOME": top + "/cache", "XDG_RUNTIME_DIR": top + "/run", "RELAY_ART_GPU": "0"}
for name in ("RELAY_ART_THREADS", "TMPDIR"):
    if name in os.environ: env[name] = os.environ[name]

def ask(*words):
    t = time.perf_counter()
    r = subprocess.run([program, *words], cwd=work, env=env, stdin=subprocess.DEVNULL, capture_output=True, text=True)
    ms = (time.perf_counter() - t) * 1000
    if r.returncode or not r.stdout.startswith("{"): sys.exit(f"{' '.join(words)}: ended with {r.returncode}: {(r.stdout + r.stderr)[-600:]}")
    return ms

def say(step, times, **more): print(json.dumps({"step": step, "ms": round(min(times), 2), "runs": len(times), **more}), flush=True)

cpu = next((l.split(":", 1)[1].strip() for l in open("/proc/cpuinfo") if l.startswith("model name")), "")
print(json.dumps({"machine": platform.machine(), "cpu": cpu, "threads": os.cpu_count(), "date": datetime.datetime.now().astimezone().isoformat(timespec="seconds"), "bytes": os.path.getsize(program)}), flush=True)
try:
    for name in ("home", "textures", "physics"):
        shutil.copy(f"{recipes}/{name}.star", work)
        cold, disk = [], []
        for _ in range(runs):
            shutil.rmtree(top + "/cache", ignore_errors=True)
            cold.append(ask("--local", "build", f"{name}.star"))
            disk.append(ask("--local", "build", f"{name}.star"))
        say("cold", cold, recipe=name)
        say("from_disk", disk, recipe=name)
    ask("build", "home.star")
    say("warm", [ask("build", "home.star") for _ in range(20 * runs)], recipe="home")
    text, edits = open(work + "/home.star").read(), []
    for k in range(runs):      # a new asset beside the others: they are known, it is not
        with open(work + "/home.star", "w") as f: f.write(text + f'\nz = Asset("SM_Bench"); z.add(solid.box((.4, .3, .{k + 21}), bev=.01), "Wood"); z.done("box")\n')
        edits.append(ask("build", "home.star"))
    say("warm_edit", edits, recipe="home")
    say("picture", [ask("render", "home.star", "of=SM_Tap", "size=[320,240]", "samples=16", "light=studio") for _ in range(runs)], recipe="home")
finally:
    subprocess.run([program, "stop", "force=true"], cwd=work, env=env, capture_output=True)
    shutil.rmtree(top)

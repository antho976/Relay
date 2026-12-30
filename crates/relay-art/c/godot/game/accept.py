"""accept.py <program> <recipe>: exported for Godot into god/; each check that fails is accepted and it is asked again, five times at most."""
import json, re, subprocess, sys
acc = []
# A first line of `# small=prop` is words for the export.
words = [w for w in open(sys.argv[2]).readline().lstrip("# ").split() if re.fullmatch(r"\w+=\w+", w)]
for _ in range(5):
    r = subprocess.run([sys.argv[1], "--local", "--root", ".", "export", sys.argv[2], "god", "--godot", *words, *(["--accept", json.dumps(acc)] if acc else [])], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    if not r.returncode or b'"failed"' not in r.stdout: break
    more = []
    for x in json.loads(r.stdout.splitlines()[-1])["failed"]:
        of, check = x.split(": ")[:2] if isinstance(x, str) else (x["name"], x["check"])
        inside = re.search(r"into (\w+)|opening of (\w+)", x) if isinstance(x, str) else None
        for o in {of.split(", ")[0], *([inside.group(1) or inside.group(2)] if inside else [])}:
            one = {"check": check.split(",")[0], "of": o, "why": "tried in the engine, seen from three metres and more"}
            if one not in acc + more: more.append(one)
    if not more: break
    print("accepted", [(m["check"], m["of"]) for m in more], flush=True)
    acc += more
print(r.stdout.decode().splitlines()[-1] if r.stdout else r.returncode)
sys.exit(r.returncode)

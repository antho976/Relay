# flushed.py <the program> <a recipe>: an export under strace. Every file that is given its name was flushed to the drive before, and the folder's
# own names before a manifest speaks of them and at the end: what a power cut leaves is an old file or a new one, whole. Ends 1 if not so.
import os, re, shutil, subprocess, sys, tempfile

program, recipe = map(os.path.abspath, sys.argv[1:3])
d = tempfile.mkdtemp(prefix="flushed-", dir=os.path.dirname(program))
try:
    shutil.copy(recipe, d)
    e = {**os.environ, "XDG_RUNTIME_DIR": d, "XDG_CACHE_HOME": d + "/cache", "RELAY_ART_GPU": "0"}
    subprocess.run(["strace", "-f", "-s", "4096", "-o", d + "/calls", "-e", "trace=openat,open,fsync,rename", program, "--local", "export", os.path.basename(recipe), "out"], cwd=d, env=e, check=True, stdout=subprocess.DEVNULL)
    at, flushed, names, begun, bad, n = {}, set(), set(), {}, [], 0
    for l in open(d + "/calls", errors="replace"):
        pid, s = l.split(None, 1)
        if "<unfinished" in s: begun[pid] = s.split("<unfinished")[0]; continue
        if r := re.match(r"<\.\.\. \w+ resumed>(.*)", s): s = begun.pop(pid, "") + r[1]
        if r := re.search(r'open(?:at)?\(.*?"([^"]*)".*\) += (\d+)', s): at[r[2]] = r[1]; flushed.discard(r[1])
        elif r := re.search(r"fsync\((\d+)\) += 0", s): flushed.add(at.get(r[1])); names.discard(at.get(r[1]))
        elif r := re.search(r'rename\("([^"]*)", "([^"]*)"\) += 0', s):
            n += 1; folder = os.path.dirname(r[2])
            if r[1] not in flushed: bad.append(r[2])
            if r[2].endswith("/manifest.json") and folder in names: bad.append("the names before " + r[2])
            names.add(folder)
    bad += [f"the names in {x}" for x in names]
    print(f"flushed: {n} files given their names, {len(bad)} not on the drive before", *bad[:5], sep="\n  ")
    sys.exit(bool(bad) or n < 5)
finally: shutil.rmtree(d)

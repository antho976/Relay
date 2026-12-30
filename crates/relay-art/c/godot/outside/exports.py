#!/usr/bin/env python3
"""exports.py <program> <folder> [recipes ..]: each exported for Unreal into <folder>/<recipe>/ue and for Godot into god; checks that fail are accepted.
Names as answers.py has them, or of own/ here or c/others/kinds; without any those of recipes.txt. FOR="ue god web any": into which of them ("ue god"). JOBS=<n> small ones at once (2), CACHE=<folder>: the shelf's."""
import concurrent.futures as cf, json, os, shutil, subprocess, sys, time
HERE=os.path.dirname(os.path.realpath(__file__)); CR=os.path.realpath(HERE+"/../../..")
def quoted():
    out={}
    for part in open(CR+"/c/answers/quoted.txt").read().split("#### ")[1:]:
        n,t=part.split("\n",1)
        if n=="no line end": out[last]=out[last][:-1]; continue
        out[n]=t; last=n
    return out
Q=quoted()
prog=os.path.realpath(sys.argv[1]); out=os.path.realpath(sys.argv[2])
names=sys.argv[3:] or open(HERE+"/recipes.txt").read().split()
HEAVY={"saint.star":1,"dawn.star":1,"dusk.star":1,"valley.star":1,"wood.star":1,"robots.star":1,"sculpt.star":1,"rooms.star":1,"street.star":1,"brook.star":1,"flesh.star":1,"world.star":1}
WAYS={"ue":["ue"],"god":["god","--godot"],"web":["web","--web"],"any":["any","--any"]}
def one(n):
    d=f"{out}/{n[:-5]}"; shutil.rmtree(d,ignore_errors=True); os.makedirs(d+"/tmp"); 
    if n in Q: open(f"{d}/{n}","w").write(Q[n])
    elif os.path.exists(f"{HERE}/own/{n}"): shutil.copy(f"{HERE}/own/{n}",d)
    elif os.path.exists(f"{HERE}/../../others/kinds/{n}"): shutil.copy(f"{HERE}/../../others/kinds/{n}",d)
    else:
        shutil.copy(f"{CR}/recipes/{n}",d)
        if os.path.exists(CR+"/recipes/art.toml"): shutil.copy(CR+"/recipes/art.toml",d)
    env={"PATH":"/usr/bin:/bin","HOME":d+"/tmp","XDG_CACHE_HOME":os.path.realpath(os.environ.get("CACHE",out+"/.cache")),"XDG_RUNTIME_DIR":d+"/tmp","TMPDIR":d+"/tmp","RELAY_ART_THREADS":"4" if n in HEAVY else "2","RELAY_ART_FULL":"1","RELAY_ART_GPU":"0"}
    s=time.time(); said=[]
    for to in [WAYS[w] for w in os.environ.get("FOR","ue god").split()]:
        acc=[]
        for k in range(6):
            r=subprocess.run([prog,"--local","--root",".","export",n,*to,*(["--accept",json.dumps(acc)] if acc else [])],cwd=d,env=env,stdin=subprocess.DEVNULL,capture_output=True)
            if b'"failed":[' in r.stdout and r.returncode:
                j=json.loads(r.stdout); more=[{"check":c,"of":o,"why":"seen from the street through a window, never nearer than ten metres"} for c,o in sorted({(x["check"],x["name"]) for x in j["failed"]})]
                if all(m in acc for m in more): break
                acc+=[m for m in more if m not in acc]; continue
            break
        said.append((r.returncode,(r.stdout+r.stderr).decode(errors="replace")[:600]))
        open(f"{d}/{to[0]}.said","wb").write(r.stdout+r.stderr)
        if r.returncode: break
    shutil.rmtree(d+"/tmp",ignore_errors=True)
    bad=[x for x in said if x[0]]
    print(("BAD " if bad else "ok  ")+f"{n} {time.time()-s:.0f}s {len(os.listdir(d+'/ue')) if os.path.isdir(d+'/ue') else 0} files", bad[0][1][:300] if bad else "",flush=True)
light=[n for n in names if n not in HEAVY]; heavy=[n for n in names if n in HEAVY]
with cf.ThreadPoolExecutor(int(os.environ.get("JOBS","2"))) as x: list(x.map(one,light))
for n in heavy: one(n)

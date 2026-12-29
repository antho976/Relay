#!/usr/bin/env python3
"""art-table.py <relay-art's program> <lines.json> [recipes ..]: what the recipes of the repository and an agent's small calls cost, as instructions,
processor time and the most memory held; one JSON line each, a line already there is not measured anew. Each call is a process of its own (--local)
but for `daemon`; caches are new for each recipe. THREADS=<n> (4), REC=<folder>: `perf record` instead, one file a call. `art-table.py show <a.json> <b.json>` prints both."""
import json, os, re, shutil, subprocess, sys, tempfile, time
HERE=os.path.dirname(os.path.realpath(__file__)); RECIPES=HERE+"/../../crates/relay-art/recipes"
SMALL='''a = Asset("SM_Stool")
a.add(solid.cyl(.17, .035).worn(.004), "Seat", at=(0, 0, .43))
for i in range(3):
    c, s = math.cos(i * 2.0944), math.sin(i * 2.0944)
    a.tube([(.1 * c, .1 * s, .43), (.16 * c, .16 * s, 0)], .018, "Leg")
a.texture({"Seat": tex.like("oak", wear=.6), "Leg": tex.like("iron", rust=.2)}, size=1024)
a.done("hull")
render("stool", of="SM_Stool", size=512)
'''
if sys.argv[1]=="show":
    a,b=({(x["recipe"],x["step"]):x for x in map(json.loads,open(p))} for p in sys.argv[2:4])
    print("| recipe | call | Gi before | after | | cpu s before | after | peak MB before | after |\n|---|---|---:|---:|---:|---:|---:|---:|---:|")
    s=[0]*4
    for k in a:
        if k not in b: continue
        x,y=a[k],b[k]; s[0]+=x["gi"]; s[1]+=y["gi"]; s[2]+=x["cpu"]; s[3]+=y["cpu"]
        print(f"| {k[0]} | {k[1]} | {x['gi']:.2f} | {y['gi']:.2f} | {y['gi']/max(x['gi'],1e-9):.0%} | {x['cpu']:.2f} | {y['cpu']:.2f} | {x['mb']} | {y['mb']} |")
    print(f"| all | | {s[0]:.0f} | {s[1]:.0f} | {s[1]/s[0]:.0%} | {s[2]:.0f} | {s[3]:.0f} | | |"); sys.exit()
program,out=os.path.realpath(sys.argv[1]),os.path.realpath(sys.argv[2]); given=sys.argv[3:]
done={(x["recipe"],x["step"]) for x in map(json.loads,open(out))} if os.path.exists(out) else set()
rec=os.environ.get("REC") and os.path.realpath(os.environ["REC"])
def run(recipe,step,words,w,env,must=True):
    st=w+"/../stat"
    pre=["perf","record","-e","cpu-clock:u","-F","199","--user-callchains","-g","-o",f"{rec}/{recipe}-{step}.perf"] if rec else ["perf","stat","-x,","-e","instructions:u,task-clock,page-faults:u,duration_time","-o",st]
    s=time.time(); p=subprocess.Popen(pre+[program,*words],cwd=w,env=env,stdin=subprocess.DEVNULL,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    import threading; e=[b""]; q=threading.Thread(target=lambda: e.__setitem__(0,p.stderr.read())); q.start(); o=p.stdout.read(); q.join(); e=e[0]
    _,end,use=os.wait4(p.pid,0); p.returncode=os.waitstatus_to_exitcode(end); wall=time.time()-s      # use: the most any one process of it held
    if must and p.returncode: print(recipe,step,"ended",p.returncode,(o[-300:]+e[-300:]).decode(errors="replace"),file=sys.stderr)
    if rec: return o,p.returncode
    x=[l.split(",") for l in open(st) if l[0] not in "#\n"]; v=[float(q[0]) if q[0][0].isdigit() else 0 for q in x]
    line={"recipe":recipe,"step":step,"gi":v[0]/1e9,"cpu":v[1]/1e3,"faults":v[2],"wall":round(wall,3),"mb":use.ru_maxrss>>10,"end":p.returncode}
    return o,line
def fresh():
    t=tempfile.mkdtemp(prefix="art-table-")
    for d in ("home","cache","run","tmp","work"): os.makedirs(f"{t}/{d}")
    return t,t+"/work",{"PATH":"/usr/bin:/bin","HOME":t+"/home","XDG_CACHE_HOME":t+"/cache","XDG_RUNTIME_DIR":t+"/run","TMPDIR":t+"/tmp","RELAY_ART_THREADS":os.environ.get("THREADS","4"),"RELAY_ART_GPU":"0"}
def tell(l):
    with open(out,"a") as f: f.write(json.dumps(l)+"\n")
    print(json.dumps(l),flush=True)
def accepted(o,a):
    of=sorted({(x["check"],x["name"]) for x in json.loads(o)["failed"]})
    return a+["--accept",json.dumps([{"check":c,"of":n,"why":"seen from the street through a window, never nearer than ten metres"} for c,n in of])]
def whole(name):
    text=open(f"{RECIPES}/{name}").read(); pic=re.findall(r'(?m)^\s*render\(\s*"([^"]+)"',text)
    asks=[("build",["build",name]),("again",["build",name])]
    if pic: asks.append(("picture",["render",name,"name="+pic[0],"size=[480,270]","samples=16"]))
    asks.append(("export",["export",name,"out"]))
    if all((name,s) in done for s,_ in asks): return
    t,w,env=fresh(); shutil.copy(f"{RECIPES}/{name}",w)
    if os.path.exists(f"{RECIPES}/art.toml"): shutil.copy(f"{RECIPES}/art.toml",w)
    for step,a in asks:
        a=["--local",*a]; o,l=run(name,step,a,w,env,step!="export")
        if step=="export" and b'"failed":[' in o:
            a=accepted(o,a); o,l=run(name,step,a,w,env)
        if rec: continue
        tell(l)
    shutil.rmtree(t)
def small():
    name="small.star"; t,w,env=fresh(); open(w+"/"+name,"w").write(SMALL); L="--local"
    asks=[("spec",[L,"spec"]),("build",[L,"build",name]),("again",[L,"build",name]),("view",[L,"view",name,"SM_Stool"]),("check",[L,"check",name]),("query",[L,"query",name,'{"bbox": "SM_Stool"}']),
          ("daemon",["build",name]),("asked",["build",name]),("picture",[L,"render",name,"name=stool"])]
    for step,a in asks:
        if (name,step) in done: continue
        o,l=run(name,step,a,w,env)
        if rec: continue
        tell(l)
    subprocess.run([program,"stop","force=true"],cwd=w,env=env,capture_output=True); shutil.rmtree(t)
if not given or "small" in given: small()
for n in sorted(os.listdir(RECIPES)):
    if n.endswith(".star") and (not given or n in given or n[:-5] in given): whole(n)

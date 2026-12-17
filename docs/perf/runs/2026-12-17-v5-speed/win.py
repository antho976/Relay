"""win.py TREE OUT: what the window and its engine spend, on TREE's own stage."""
import json, os, subprocess, sys, time
from pathlib import Path
tree, out = Path(sys.argv[1]).resolve(), sys.argv[2]
S=[sys.executable, str(tree/"apps/relay-desktop/scripts/stage.py")]
O=tree/"target/desktop-stage"
def stage(*a):
    d=subprocess.run([*S,*map(str,a)],capture_output=True,text=True,timeout=60); assert d.returncode==0, d.stderr or d.stdout; return d.stdout
def ask(op,p): return json.loads(stage("ask",op,json.dumps(p)))
def pids():
    st=json.loads((O/"state.json").read_text()); win=st["window"]
    # the stage engine: the `chat_stage host` whose runtime is this stage's
    for p in os.listdir("/proc"):
        if p.isdigit():
            try:
                c=open(f"/proc/{p}/cmdline").read().split("\0")
                if len(c)>1 and c[1]=="host" and c[0].endswith("chat_stage") and st["stage_runtime"] in open(f"/proc/{p}/environ").read(): return win,int(p)
            except OSError: pass
def over(secs, do=None):
    win,eng=pids(); runs={}
    ps={n:subprocess.Popen(["perf","stat","-x,","-e","instructions:u,task-clock","-p",str(p),"--","sleep",str(secs)],stderr=subprocess.PIPE,text=True) for n,p in (("window",win),("engine",eng))}
    time.sleep(0.3)
    if do: do()
    for n,p in ps.items():
        e=p.communicate()[1]; r={}
        for l in e.splitlines():
            f=l.split(",")
            if "instructions" in l: r["Mi"]=round(float(f[0])/1e6,1)
            if "task-clock" in l: r["ms"]=round(float(f[0])/(1e6 if float(f[0])>1e6 else 1),1)
        runs[n]=r
    return runs
(O/"state.json").unlink(missing_ok=True)
up=subprocess.Popen([*S,"up","--session-bus","--turns","1000"],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
R={}
try:
    for _ in range(600):
        if (O/"state.json").exists(): break
        time.sleep(.1)
    time.sleep(6)
    R["start"]=json.loads(stage("stat"))
    R["open"]=over(4, lambda: stage("click",120,254))
    time.sleep(3)
    R["rest"]=over(10)
    stage("shot", out+".long.png")
    stage("click",900,920); time.sleep(1)
    R["typing"]=over(6, lambda: stage("type","the quick brown fox jumps over the lazy dog and runs away from it"))
    stage("shot", out+".typed.png")
    names=[s["name"] for s in ask("session.list",{"project_id":1})["result"]["sessions"]]
    chats={c["session"]:c for c in ask("chat.list",{})["result"]["chats"]}
    long=sorted(names,key=lambda n:chats.get(n,{}).get("session_id",1e9))[0]
    R["long"]=long
    R["job_in_long_open"]=over(40, lambda: ask("chat.write",{"session":long,"text":"tidy it"}))
    stage("shot", out+".job.png")
    R["after"]=json.loads(stage("stat"))
finally:
    up.terminate(); up.wait(timeout=30)
Path(out).write_text(json.dumps(R,indent=1)); print(json.dumps(R))

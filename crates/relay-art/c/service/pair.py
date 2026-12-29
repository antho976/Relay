# pair.py <the program> <seconds> [seed]: two agents at once on one folder, each with a recipe of its own that it changes, builds, exports into the same
# place, snaps, shows and asks of, while the daemon is killed again and again. After each kill what lies there is whole and nothing either had put there is
# gone; at the end each file is the one that --local makes, one daemon is there and no half of a file. Ends 1 if not so.
import sys,os,json,socket,subprocess,threading,time,tempfile,shutil,signal,random,struct
prog,secs=os.path.abspath(sys.argv[1]),float(sys.argv[2]); rnd=random.Random(int(sys.argv[3]) if len(sys.argv)>3 else 1)
d=tempfile.mkdtemp(prefix="art-pair-"); root=d+"/work"; os.makedirs(root); os.makedirs(d+"/run"); os.makedirs(d+"/cache")
sock=d+"/run/a.sock"
env={**os.environ,"XDG_CACHE_HOME":d+"/cache","XDG_RUNTIME_DIR":d+"/run","RELAY_ART_GPU":"0","HOME":d,"RELAY_ART_THREADS":"2","RELAY_ART_SOCKET":sock}
def recipe(who,n): return f'a = Asset("SM_{who}")\na.add(solid.box((.4, .3, {(20+n%30)/100}), bev=.02), "Oak")\na.texture({{"Oak": tex.like("wood", kind="oak", wear=.{1+n%8})}}, size=256)\na.done()\n'
bad=[]; done={}; lost=[0]; kills=[0]; over=threading.Event(); quiet=threading.Lock()
def put(p,t):
    open(p+"~","w").write(t); os.replace(p+"~",p)
def whole(p):
    b=open(p,"rb").read(); return len(b)>=12 and b[:4]==b"glTF" and struct.unpack("<I",b[8:12])[0]==len(b)
def daemons():
    out=[]
    for p in os.listdir("/proc"):
        if p.isdigit():
            try:
                a=open(f"/proc/{p}/cmdline","rb").read().split(b"\0"); e=open(f"/proc/{p}/environ","rb").read()
                if d.encode() in e: out.append((int(p),a))
            except OSError: pass
    return out
def call(q,tries=60):
    for i in range(tries):
        r=subprocess.run([prog,"--root",root]+q,env=env,capture_output=True,text=True,timeout=300)
        try: a=json.loads(r.stdout)
        except ValueError: a={"ok":False,"error":{"message":"no JSON: "+(r.stdout+r.stderr)[-300:]}}
        if a.get("ok"): return a
        m=str(a.get("error")); 
        if over.is_set() or not any(w in m for w in ["daemon","closed","serving","connect","ended","stopped","reset","socket","Broken"]): bad.append((q[0],m[:300])); return a
        lost[0]+=1; time.sleep(.02)
    bad.append((q[0],"never answered: "+m[:200])); return a
def agent(who):
    n=0; f=who.lower()+".star"
    while not over.is_set():
        n+=1; put(root+"/"+f,recipe(who,n))
        for q in (["build",f],["export",f,"out"],["snap",f,"label=x"],["show",f],["query",f,'{"bbox":"SM_%s"}'%who]):
            if over.is_set(): break
            call(q); done[(who,q[0])]=done.get((who,q[0]),0)+1
seen=set()
def look(when):
    for rel in ["out/manifest.json",".relay-art/viewport/state.json",".relay-art/snaps.json"]:
        p=root+"/"+rel
        if not os.path.exists(p): continue
        try: v=json.load(open(p))
        except FileNotFoundError: continue
        except ValueError as e: bad.append((when,rel+" is no JSON: "+str(e))); continue
        if rel.startswith("out"):
            now={w for w in ("SM_A","SM_B") if '"%s"'%w in json.dumps(v)}
            if seen-now: bad.append((when,f"manifest lost {seen-now}"))
            seen.update(now)
    if os.path.isdir(root+"/out"):
        for f in os.listdir(root+"/out"):
            if f.endswith(".glb") and f.startswith("SM_"):
                try:
                    if not whole(root+"/out/"+f): bad.append((when,"half a "+f))
                except FileNotFoundError: pass
def killer():
    while not over.is_set():
        time.sleep(rnd.uniform(.03,1.2))
        l=[p for p,a in daemons() if b"serve" in a]
        if len(l)>1: time.sleep(.3); l2=[p for p,a in daemons() if b"serve" in a]; 
        if l:
            try: os.kill(rnd.choice(l),signal.SIGKILL); kills[0]+=1
            except ProcessLookupError: pass
            look("after kill %d"%kills[0])
t=[threading.Thread(target=agent,args=(w,)) for w in "AB"]+[threading.Thread(target=killer)]
[x.start() for x in t]; time.sleep(secs); over.set(); [x.join() for x in t]
for w in "AB":
    a=call(["export",w.lower()+".star","out"]); r=subprocess.run([prog,"--local","--root",root,"export",w.lower()+".star","by"+w],env=env,capture_output=True,text=True)
    if open(f"{root}/out/SM_{w}.glb","rb").read()!=open(f"{root}/by{w}/SM_{w}.glb","rb").read(): bad.append(("end",f"SM_{w} is another"))
look("end")
time.sleep(3)
left=[os.path.join(p,f)[len(d)+1:] for p,_,fs in os.walk(d) for f in fs if ".part-" in f or ".tmp" in f or f.endswith("~")]
serves=[a for p,a in daemons() if b"serve" in a]; workers=[a for p,a in daemons() if b"asks" in a]
print("kills",kills[0],"| calls done",sum(done.values()),"| asked again",lost[0],"| daemons at the end",len(serves),"workers",len(workers),"| halves left",left)
for b in bad[:12]: print("BAD",b)
print(len(bad),"faults")
for p,a in daemons():
    if b"serve" in a: os.kill(p,signal.SIGTERM)
time.sleep(1); shutil.rmtree(d,ignore_errors=True)
sys.exit(1 if bad or left or len(serves)>1 else 0)

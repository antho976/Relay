# days.py <the program> <out folder> <hours> [name=value ..]: six agents at once on one service for hours, in two worktrees, over sockets, the command line and
# MCP: builds, looks, checks, questions, exports, clips, renders, a changed line and all again. Some calls are cut off, some who asked are killed, some lines
# are half a line, some come two at a time. Everything that was asked once and is asked again has to be answered alike, its files the same to the byte.
#   disk=<MB>      the shelf's cap, so that it is always full       swap=<min>  the program is replaced by one built later (its copy), so often
#   kill=<min>     the daemon is killed so often, stop=<min> told to stop by one of the two worktrees, turn=<min> the clock is turned, there and back (as root)
#   end=<n>        so many of what was answered are asked again of a daemon that knows nothing, in a new folder: old where it should be new shows there
#   seed=, threads=, rough=0 (nothing is cut off), quiet=1 (one agent after the other)
# <out>/calls.jsonl has each call, <out>/held.csv the memory, files and threads of each process every five seconds. Ends 1 if anything was wrong.
import sys,os,json,socket,subprocess,threading,time,tempfile,shutil,signal,random,struct,hashlib,re,traceback
import numpy as np
prog,out,hours=os.path.abspath(sys.argv[1]),os.path.abspath(sys.argv[2]),float(sys.argv[3]); say_={k:v for k,v in (a.split("=",1) for a in sys.argv[4:])}
num=lambda k,d=0.: float(say_.get(k,d))
os.makedirs(out,exist_ok=True)
d=tempfile.mkdtemp(prefix="art-days-"); ROOTS=[d+"/one",d+"/two"]; [os.makedirs(p) for p in ROOTS+[d+"/run",d+"/cache",d+"/bin"]]
P=d+"/bin/relay-art"; shutil.copy2(prog,P)
env={**os.environ,"XDG_CACHE_HOME":d+"/cache","XDG_RUNTIME_DIR":d+"/run","RELAY_ART_GPU":"0","HOME":d,"RELAY_ART_FULL":"1","RELAY_ART_SOCKET":d+"/run/a.sock"}
if "disk" in say_: env["RELAY_ART_DISK_MB"]=say_["disk"]
if "threads" in say_: env["RELAY_ART_THREADS"]=say_["threads"]
SOCK=env["RELAY_ART_SOCKET"]; over=threading.Event(); began=time.monotonic(); now=lambda: time.monotonic()-began
lock=threading.Lock(); calls_=open(out+"/calls.jsonl","w",buffering=1); held_=open(out+"/held.csv","w",buffering=1); truth={}; bad=[]; busy={}
def wrong(kind,**k):
    with lock:
        bad.append(kind); open(out+"/wrong.jsonl","a").write(json.dumps({"t":round(now(),1),"kind":kind,**k},default=str)+"\n")
        if len(bad)<=60: print("BAD %.0f s %s"%(now(),kind),json.dumps(k,default=str)[:600],flush=True)

# ---- what they make: each recipe has a few places where a line is changed, and comes back to what it was
def ring(path,v,n=48,k=24):
    u=np.linspace(0,2*np.pi,n,endpoint=False); w=np.linspace(0,2*np.pi,k,endpoint=False); U,W=np.meshgrid(u,w,indexing="ij"); r=.08+.01*np.sin(5*U+v)
    p=np.stack([(.3+r*np.cos(W))*np.cos(U),.1+r*np.sin(W),-(.3+r*np.cos(W))*np.sin(U)],-1).reshape(-1,3).astype("<f4")
    i=np.arange(n)[:,None]; j=np.arange(k)[None]; a,b,c,e=[x.ravel() for x in ((i*k+j),((i+1)%n*k+j),((i+1)%n*k+(j+1)%k),(i*k+(j+1)%k))]; t=np.stack([a,b,c,a,c,e],-1).ravel().astype("<u4")
    data=p.tobytes()+t.tobytes(); js=json.dumps({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":[{"mesh":0,"name":"Own"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1,"material":0}]}],"materials":[{"name":"Clay"}],
     "accessors":[{"bufferView":0,"componentType":5126,"count":len(p),"type":"VEC3","min":p.min(0).tolist(),"max":p.max(0).tolist()},{"bufferView":1,"componentType":5125,"count":len(t),"type":"SCALAR"}],
     "bufferViews":[{"buffer":0,"byteLength":p.nbytes},{"buffer":0,"byteOffset":p.nbytes,"byteLength":t.nbytes}],"buffers":[{"byteLength":len(data)}]}).encode(); js+=b" "*(-len(js)%4)
    put(path,struct.pack("<III",0x46546C67,2,28+len(js)+len(data))+struct.pack("<II",len(js),0x4E4F534A)+js+struct.pack("<II",len(data),0x4E4942)+data)
def put(p,b):
    open(p+"~","wb").write(b if isinstance(b,bytes) else b.encode()); os.replace(p+"~",p)
R={
"stool":('''s = solid.cyl(.17, .04, seg=64).bevel(@.008|.006|.01|.007|.009@)
leg = solid.cyl(.016, .44, seg=20)
a = Asset("SM_Stool")
a.add(s, "Oak", at=(0, 0, .44))
for x, y in [(.12, 0), (-.06, .104), (-.06, -.104)]:
    a.add(leg, "Steel", at=(x, y, .22))
a.texture({"Oak": tex.like("oak", wear=@.4|.5|.6|.3|.2@), "Steel": tex.like("steel", dirt=.3)}, size=512)
a.done(lods=[.5])
''',"SM_Stool"),
"bottle":('''a = Asset("SM_Bottle")
a.add(solid.lathe([(0, 0), (.04, 0), (.042, .01), (.042, @.16|.15|.17|.165|.155@), (.015, .2), (.015, .26), (.012, .26), (.012, .2), (.038, .148), (.038, .012), (0, .012)], seg=48), "Glass")
a.add(solid.cyl(.0118, .03, at=(0, 0, .25)), "Cork")
material("Glass", like="glass", color="#7fa58a")
a.done(lods=[.5])
''',"SM_Bottle"),
"tile":('''tex.tile("T_Brick", tex.like("brick"), size=1024, metres=@2|1|3@)
a = Asset("SM_Barrel")
a.add(solid.lathe([(0, 0), (.22, 0), (.27, .3), (.22, .6), (0, .6)], seg=40), "Oak")
a.texture({"Oak": tex.like("oak", wear=@.4|.5|.6@, dirt=.3)}, size=1024)
a.done()
''',"SM_Barrel"),
"own":('''a = Asset("SM_Own")
a.add(solid.file("own.glb"), "Clay")
a.texture({"Clay": tex.like("clay", wear=.3)}, size=512)
a.done(lods=[.5])
b = Asset("SM_OwnBare")
b.add(solid.file("own.glb").cut(solid.box((.2, .2, .4), at=(.3, 0, 0))), "Steel")
b.done()
''',"SM_Own"),
"kit":('''look("toon", palette="autumn", ink=.01, steps=2)
k = world.pieces("Toon", "townhouse", pieces=["BaseDoor"], texel=256)
a = Asset("SM_Wall"); a.add(world.wall("brick", length=@4|3|5@, height=3, door=True)); a.done(collide="mesh", shatter=shatter(3, seed=1))
''',"SM_Wall"),
"yard":('''g = world.terrain(40, 4, "valley", seed=@4|5|6@, res=129, tris=6000)
l = Asset("SM_Yard"); l.add(g, "Land"); l.done()
c = Asset("SM_Box"); c.box((.5, .5, .5), at=(0, 0, .25), mat="Oak"); box = c.done()
r = Asset("SM_Stone"); r.add(world.rock(.5, "boulder"), mat="Rock"); r.done(tris=1500)
put(box, (0, 0, 3)); put(box, (.1, 0, 4), 20)
p = world.place(l, eye=(9, -8), look=(-1, 3), up=1.7, lens=28)
p.sky("fair", sun=(60, 40))
p.strew(r, n=60, scale=(.3, 1.2), tumble=True, sink=.3)
render("yard", size=(320, 180))
''',"SM_Stone"),
"wolf":('''f = Figure("SK_Wolf")
f.beast("wolf", tris=9000)
f.texture(tex.body(f), size=512)
f.done()
c = f.clip("Look", 1)
c.pose(0, {"body": "rest", "tail": "rest"})
c.pose(.5, {"body": "move down .1", "tail": "curl up @40|50|30@"})
c.pose(1, {"body": "rest", "tail": "rest"})
c.plant(weight=1)
c.spring()
''',"SK_Wolf"),
"mara":('''f = Figure("SK_Mara")
f.human(height=1.70, masc=.2, muscle=.55, age=30)
f.hair("bob", seed=2)
f.twist()
f.shoes("ankle", "Boot")
f.add(cloth.wear("shirt", on=f, fabric="linen", sleeve=.6), "Linen")
f.texture(tex.body(f, skin="#c98f6d", hair="#3a2a20") | {"Boot": tex.like("leather", color="#3b2618", wear=@.4|.5@), "Linen": tex.like("cloth", color="#cfc4a8")}, size=1024)
f.done()
f.clip("Idle", loop=True).idle(@4|5@, stance="relaxed")
''',"SK_Mara"),
"open":('''f = Figure("SK_Hydra")
f.beast("wolf", tris=8000)
h = f.take("neck_01", keep=True)
f.put(h, rot=(0, 0, @38|34@))
f.texture(tex.body(f), size=256).done()
f.clip("Idle", loop=True).idle(2)
''',"SK_Hydra"),
}
HERE=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
for n,a in (("rooms","SM_Chair_worn"),("sculpt","SM_Pot"),("textures","SM_Axe")): R[n]=(open(HERE+"/recipes/%s.star"%n).read(),a)
R["sculpt"]=(R["sculpt"][0].replace("seed=2","seed=@2|3@",1),"SM_Pot")
R["textures"]=(R["textures"][0].replace("wear=.6, dirt=.7","wear=@.6|.5@, dirt=.7"),"SM_Axe")
FIGS={"wolf":"Look","mara":"Idle","open":"Idle"}; VARS={n:max([1]+[len(x.split("|")) for x in re.findall(r"@([^@\n]+)@",t)]) for n,(t,_) in R.items()}; VARS["own"]=4
def text(n,v): return re.sub(r"@([^@\n]+)@",lambda x:(lambda l:l[v%len(l)])(x[1].split("|")),R[n][0])

# ---- ways to ask
class Gone(Exception): pass
def daemons():
    o=[]
    for p in os.listdir("/proc"):
        if not p.isdigit(): continue
        try:
            a=open(f"/proc/{p}/cmdline","rb").read().split(b"\0")
            if len(a)>1 and a[1]==b"serve" and d.encode() in open(f"/proc/{p}/environ","rb").read(): o.append(int(p))
        except OSError: pass
    return o
def connect():
    for i in range(1000):
        s=socket.socket(socket.AF_UNIX)
        try: s.connect(SOCK); return s
        except OSError: s.close()
        if i%100==0:
            p=subprocess.Popen([P,"serve"],env=env,stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,start_new_session=True); threading.Thread(target=p.wait,daemon=True).start()
        time.sleep(.02)
    raise Gone("no daemon")
class Sock:
    def __init__(self,root): self.root,self.s,self.b,self.n=root,None,b"",0
    def send(self,q):
        if not self.s: self.s,self.b=connect(),b""
        self.n+=1; self.s.sendall(json.dumps({**q,"root":self.root,"id":self.n}).encode()+b"\n"); return self.n
    def hear(self,n):
        while b"\n" not in self.b:
            k=self.s.recv(1<<20)
            if not k: self.shut(); raise Gone("closed")
            self.b+=k
        l,self.b=self.b.split(b"\n",1); a=json.loads(l)
        if a.get("id")!=n: wrong("another's answer",asked=n,got=a.get("id"),answer=str(a)[:300])
        return a
    def ask(self,q):
        try: return self.hear(self.send(q))
        except OSError as e: self.shut(); raise Gone(str(e))
    def shut(self):
        if self.s: self.s.close()
        self.s=None
    def cut(self,q,t):
        s=connect(); s.sendall(json.dumps({**q,"root":self.root,"id":0}).encode()+b"\n"); time.sleep(t); s.close()
    def half(self,q): s=connect(); s.sendall(json.dumps({**q,"root":self.root}).encode()[:-9]); time.sleep(.05); s.close()
class Cli(Sock):
    def words(self,q):
        q=dict(q); op=q.pop("op"); f=[q.pop(k) for k in ("recipe","path","a") if k in q][:1]; w=[P,"--root",self.root,op]+f
        if op=="build": return w+q.get("assets",[])
        if op=="query": return w+[json.dumps(q["q"])]
        if op=="where": return w+[str(x) for x in q["point"]]
        if op=="view" and "asset" in q: w.append(q.pop("asset"))
        if op=="diff": w.append(q.pop("b"))
        if op=="export": w.append(q.pop("dir"))
        return w+([json.dumps(q)] if q else [])
    def ask(self,q):
        r=subprocess.run(self.words(q),env=env,capture_output=True)
        try: return json.loads(r.stdout)
        except ValueError: raise Gone("the command line ended with %d: %s"%(r.returncode,(r.stdout+r.stderr)[-300:]))
    def cut(self,q,t): p=subprocess.Popen(self.words(q),env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL); time.sleep(t); p.kill(); p.wait()
class Mcp(Sock):
    p=None
    def up(self):
        self.p=subprocess.Popen([P,"--root",self.root,"mcp"],env=env,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.DEVNULL)
        self.tell("initialize",{"protocolVersion":"2025-06-18"}); self.told()
    def tell(self,m,q): self.n+=1; self.p.stdin.write(json.dumps({"jsonrpc":"2.0","id":self.n,"method":m,"params":q}).encode()+b"\n"); self.p.stdin.flush()
    def told(self):
        while True:
            l=self.p.stdout.readline()
            if not l: self.down(); raise Gone("the MCP server ended")
            a=json.loads(l)
            if "method" in a: continue
            if a.get("id")!=self.n: wrong("another's answer",asked=self.n,got=a.get("id"))
            return a
    def ask(self,q):
        if not self.p: self.up()
        q=dict(q); op=q.pop("op")
        try: self.tell("tools/call",{"name":"art_"+op,"arguments":q})
        except OSError as e: self.down(); raise Gone(str(e))
        a=self.told(); t=a.get("result",{}).get("content",[{}])[0].get("text","")
        try: return json.loads(t)
        except ValueError: return {"ok":not a.get("result",{}).get("isError",True),"text":t,"error":None if "result" in a else a}
    def down(self):
        if self.p: self.p.kill(); self.p.wait(); self.p.stdin.close(); self.p.stdout.close()
        self.p=None
    shut=down
    def cut(self,q,t):
        if not self.p: self.up()
        q=dict(q); op=q.pop("op"); self.tell("tools/call",{"name":"art_"+op,"arguments":q}); time.sleep(t); self.down()

# ---- what is alike
LEAVES={"viewport","time","ms","eval_ms","cached","id","uptime_s","store","skill","seconds_made","age_s"}
def plain(a):
    if isinstance(a,dict): return {k:plain(v) for k,v in a.items() if k not in LEAVES and not k.endswith("_ms")}
    return [plain(x) for x in a] if isinstance(a,list) else a
def files_in(a,root,o):
    if isinstance(a,dict): [files_in(x,root,o) for x in a.values()]
    elif isinstance(a,list): [files_in(x,root,o) for x in a]
    elif isinstance(a,str) and 4<len(a)<300 and "\n" not in a and "." in a:
        p=a if a[0]=="/" else root+"/"+a
        if os.path.isfile(p) and p.startswith(root): o[p[len(root)+1:]]=hashlib.sha256(open(p,"rb").read()).hexdigest()[:16]
def sums(p): return {os.path.relpath(os.path.join(w,f),p):hashlib.sha256(open(os.path.join(w,f),"rb").read()).hexdigest()[:16] for w,_,fs in os.walk(p) for f in fs}
def differs(a,b,at=""):
    if type(a)!=type(b): return [(at,a,b)]
    if isinstance(a,dict): return [x for k in sorted(set(a)|set(b)) for x in (differs(a[k],b[k],at+"/"+k) if k in a and k in b else [(at+"/"+k,a.get(k),b.get(k))])]
    if isinstance(a,list): return [(at,"%d of them"%len(a),"%d"%len(b))] if len(a)!=len(b) else [x for i,(p,q) in enumerate(zip(a,b)) for x in differs(p,q,at+"/%d"%i)]
    return [] if a==b else [(at,a,b)]
# What hangs on what was asked before, by its meaning.
HISTORY={"show","snap"}

class Agent(threading.Thread):
    def __init__(self,name,root,way,recipes,seed): super().__init__(daemon=True); self.name,self.root,self.recipes,self.rnd,self.way=name,ROOTS[root],recipes,random.Random(seed),way(ROOTS[root]); self.at={r:0 for r in recipes}; self.asked=0
    def deps(self,q):
        f=q.get("recipe") or q.get("path") or q.get("a"); l=[f]+(["own.glb"] if f.startswith("own.") else []); return [hashlib.sha256(open(self.root+"/"+x,"rb").read()).hexdigest()[:16] if os.path.exists(self.root+"/"+x) else None for x in l]
    def note(self,**k): calls_.write(json.dumps({"t":round(now(),2),"who":self.name,"way":type(self.way).__name__,**k})+"\n")
    def one(self,q,again=False):
        t=time.monotonic(); busy[self.name]=(t,q)
        for tries in range(8):
            try: a=self.way.ask(q); break
            except Gone as e:
                self.note(op=q["op"],gone=str(e)[:200])
                if over.is_set(): return None
                if not RUDE: wrong("no answer",q=q,why=str(e))
                time.sleep(.05)
        else: wrong("never answered",q=q); return None
        t=time.monotonic()-t; busy.pop(self.name,None); ok=bool(a.get("ok")); why=None if ok else str(a.get("error"))[:400]
        if not ok and why and re.search(r"ended: |stopped the program|closed the conn|did not start|was killed|was ended|not reachable",why):
            self.note(op=q["op"],s=round(t,3),gone=why)
            if not RUDE and not over.is_set(): wrong("ended",q=q,why=why)
            return None if again else self.one(q,True)
        same=None
        if q["op"] not in HISTORY:
            has={}
            files_in(a,self.root,has)
            if q["op"]=="export" and ok: has.update(sums(self.root+"/"+q["dir"]))
            key=json.dumps([q,self.deps(q)],sort_keys=True); is_=[plain(a),has]
            with lock: was=truth.setdefault(key,(is_,self.name))
            same=None if was[0] is is_ else not (l:=differs(was[0],is_))
            if same is False: wrong("not alike",q=q,who=self.name,before=was[1],what=[[x,str(y)[:200],str(z)[:200]] for x,y,z in l[:6]],many=len(l))
        if not ok and a.get("error"): wrong("refused",q=q,why=why)
        self.asked+=1; self.note(op=q["op"],of=q.get("recipe") or q.get("path") or q.get("a"),s=round(t,4),ok=ok,again=again,seen=same is not None,q={k:v for k,v in q.items() if k not in("op","recipe","path")})
        return a
    def do(self,**q):
        if over.is_set(): return
        x=self.rnd.random() if num("rough",1) else 1.
        if x<.03: self.way.cut(q,self.rnd.choice([0,.02,.2,.5,1,3])); self.note(op=q["op"],cut=True)
        elif x<.04: Sock.half(self.way,q)
        elif x<.06 and type(self.way) is Sock:
            try:
                w=self.way; n,k=w.send(q),w.send({"op":"ping"}); a,b=w.hear(n),w.hear(k)
                if not b.get("pong"): wrong("another's answer",q=q,got=str(b)[:200])
            except (OSError,Gone): self.way.shut()
        a=self.one(q)
        if a and self.rnd.random()<.25: self.one(q,True)
        return a
    def step(self):
        n=self.rnd.choice(self.recipes); f=n+".star"; asset=R[n][1]; r=self.rnd.random; self.at[n]=v=(self.at[n]+self.rnd.choice([1,1,1,0]))%VARS[n]
        put(self.root+"/"+f,text(n,v))
        if n=="own": ring(self.root+"/own.glb",v)
        big=n in ("mara","rooms","sculpt","textures")
        self.do(op="build",recipe=f)
        for q in self.rnd.sample([{}, {"from":"below"}, {"overlay":"clay"}, {"overlay":"faults"}, {"near":[0,0,.1],"across":.3}, {"overlay":"parts"}][:5 if n in FIGS else 6],2): self.do(op="view",recipe=f,asset=asset,**q)
        if n in FIGS:
            self.do(op="rig",path=f)
            if r()<.5: self.do(op="film",path=f,clip=FIGS[n],size=200)
        else:
            self.do(op="query",recipe=f,q={"bbox":asset}); self.do(op="check",path=f)
            if r()<.4: self.do(op="query",recipe=f,q={"parts":asset})
            if r()<.3: self.do(op="query",recipe=f,q={"section":[asset,.1]})
        if n=="own": self.do(op="check",path="own.glb"); self.do(op="view",path="own.glb",overlay="all"); self.do(op="query",recipe="own.glb",q={"section":["all",.1]})
        if n in ("yard","rooms"): self.do(op="query",recipe=f,q={"layout":True}); self.do(op="where",recipe=f,point=[0,0,.2])
        if n=="yard" and r()<.5: self.do(op="render",path=f,draft=True,name="yard")
        if r()<(.1 if big else .3): self.do(op="render",path=f,of=[asset],size=160,draft=True)
        if r()<(.15 if big else .4): self.do(op="export",recipe=f,dir="game/%s"%n)
        if r()<.15: self.do(op="review",path=f,asset=asset)
        if r()<.1: self.do(op="snap",path=f,label="one"); self.do(op="show",path=f)
    def run(self):
        while not over.is_set():
            if TURNS:
                with TURNS: self.safe()
            else: self.safe()
        self.way.shut()
    def safe(self):
        try: self.step()
        except Exception:
            if not over.is_set(): wrong("the client",why=traceback.format_exc()[-900:]); self.way.shut(); time.sleep(.2)
RUDE=any(k in say_ for k in ("kill","swap","stop")); TURNS=threading.Lock() if num("quiet") else None

# ---- one who only asks small things: how long he waits for the others
def pulse():
    w=Sock(ROOTS[0]); put(ROOTS[0]+"/tiny.star",'a = Asset("SM_Tiny")\na.box((.1, .1, .1), mat="Oak")\na.done()\n'); k=0
    while not over.is_set():
        k+=1
        for q in ({"op":"ping"},{"op":"query","recipe":"tiny.star","q":{"bbox":"SM_Tiny"}},{"op":"spec","topic":"start"},{"op":"stats"})[:2 if k%5 else 4]:
            t=time.monotonic(); busy["pulse"]=(t,q)
            try: a=w.ask(q); calls_.write(json.dumps({"t":round(now(),2),"who":"pulse","op":q["op"],"s":round(time.monotonic()-t,4),"ok":a.get("ok")})+"\n")
            except Gone: pass
            except Exception as e: wrong("the pulse",why=str(e))
        busy.pop("pulse",None); over.wait(1.)
def proc(p):
    try:
        st=open(f"/proc/{p}/status").read(); g=lambda k:int(re.search(k+r":\s+(\d+)",st)[1]); return g("VmRSS")/1024,g("RssAnon")/1024,g("Threads"),len(os.listdir(f"/proc/{p}/fd")),g("PPid")
    except (OSError,TypeError): return None
def disk():
    n=k=0
    for w,_,fs in os.walk(d+"/cache"):
        for f in fs:
            try: n+=os.stat(w+"/"+f).st_size; k+=1
            except OSError: pass
    return n>>20,k
def watch():
    held_.write("t,daemons,daemon_mb,daemon_threads,daemon_files,workers,workers_mb,worker_mb_most,worker_files_most,worker_threads_most,mcp_mb,mcp_files_most,free_mb,shelf_mb,shelf_files,zombies,longest_wait\n"); k=0; sh=(0,0)
    while not over.is_set():
        all_={}; mem=[0,0,0,0]; mcp=[0,0]; w=[0,0,0,0,0]; z=0
        for p in os.listdir("/proc"):
            if not p.isdigit(): continue
            try:
                e=open(f"/proc/{p}/stat").read()
                a=open(f"/proc/{p}/cmdline","rb").read().split(b"\0")
                if e.rsplit(")",1)[1].split()[0]=="Z" and "relay-art" in e: z+=1
                if len(a)<2 or a[1] not in(b"serve",b"asks") and b"mcp" not in a or d.encode() not in open(f"/proc/{p}/environ","rb").read(): continue
            except OSError: continue
            x=proc(p)
            if not x: continue
            if a[1]==b"serve": mem=[mem[0]+1,mem[1]+x[1],max(mem[2],x[2]),max(mem[3],x[3])]
            elif b"mcp" in a: mcp=[mcp[0]+x[1],max(mcp[1],x[3])]
            else: w=[w[0]+1,w[1]+x[1],max(w[2],x[1]),max(w[3],x[3]),max(w[4],x[2])]
        if k%12==0: sh=disk()
        k+=1; free=int(re.search(r"MemAvailable:\s+(\d+)",open("/proc/meminfo").read())[1])>>10; t=time.monotonic(); l=[(t-b,n,q) for n,(b,q) in list(busy.items())]; far=max(l,default=(0,"",{}))
        held_.write(",".join(str(round(x,1)) for x in (now(),*mem,*w,*mcp,free,*sh,z,far[0]))+"\n")
        if far[0]>600: wrong("waits for ten minutes",who=far[1],q=far[2]); busy.pop(far[1],None)
        over.wait(5.)

# ---- what befalls them
def every(k,what):
    def go():
        while num(k) and not over.wait(num(k)*60*random.uniform(.7,1.3)):
            try: what()
            except Exception: wrong("the "+k,why=traceback.format_exc()[-400:])
    if k in say_: threading.Thread(target=go,daemon=True).start()
def event(**k): calls_.write(json.dumps({"t":round(now(),2),"who":"fate",**k})+"\n"); print("%.0f s"%now(),k,flush=True)
def ping():
    try: w=Sock(ROOTS[0]); a=w.ask({"op":"ping"}); w.shut(); return a
    except Gone: return {}
def swap():
    old=daemons(); shutil.copy(prog,P+".new"); os.replace(P+".new",P); t=time.monotonic(); event(event="swap",old=old)
    while not over.is_set() and time.monotonic()-t<900:
        a=ping()
        if a.get("pid") and a["pid"] not in old: event(event="swapped",new=a["pid"],after=round(time.monotonic()-t,1)); break
        time.sleep(.5)
    else:
        if not over.is_set(): wrong("the old program still answers",after=900)
    # The one before goes once it has done what it was at.
    while set(daemons())&set(old) and not over.is_set() and time.monotonic()-t<1800: time.sleep(1)
    event(event="old one gone",after=round(time.monotonic()-t,1))
def kill():
    l=daemons(); event(event="kill",of=l); [os.kill(p,signal.SIGKILL) for p in l]
def stop():
    old=daemons(); r=subprocess.run([P,"--root",random.choice(ROOTS),"stop"],env=env,capture_output=True,text=True); event(event="stop",old=old,said=r.stdout[:200]); t=time.monotonic()
    while not over.is_set() and set(daemons())&set(old) and time.monotonic()-t<900: time.sleep(.5)
    event(event="stopped",after=round(time.monotonic()-t,1))
def turn():
    by=random.choice([-3600,-600,600,3600]); event(event="clock",by=by); a=time.time(); m=time.monotonic(); time.clock_settime(time.CLOCK_REALTIME,a+by); time.sleep(60)
    time.clock_settime(time.CLOCK_REALTIME,a+time.monotonic()-m); event(event="clock back")

def told(p):
    l=[json.loads(x) for x in open(out+"/calls.jsonl")]; l=[x for x in l if x.get("s") is not None]; o={}
    for x in l: o.setdefault((x["who"]=="pulse" and "small " or "")+x["op"]+(" again" if x.get("again") else ""),[]).append(x["s"])
    print("%.0f s, %d calls, %d faults"%(now(),len(l),len(bad)),file=p)
    for k,s in sorted(o.items()): s.sort(); print("  %-18s %6d  middle %7.3f  of 20 the 19th %7.3f  most %7.2f"%(k,len(s),s[len(s)//2],s[len(s)*19//20],s[-1]),file=p)
A=[Agent("a",0,Mcp,["stool","bottle","tile"],1+num("seed")*10),Agent("b",0,Cli,["mara","wolf"],2+num("seed")*10),Agent("c",0,Sock,["own","yard","own"],3+num("seed")*10),
   Agent("d",1,Sock,["stool","own","kit","bottle"],4+num("seed")*10),Agent("e",1,Mcp,["open","wolf","yard"],5+num("seed")*10),Agent("f",1,Sock,["rooms","sculpt","textures"],6+num("seed")*10)]
connect().close(); random.seed(num("seed"))
for t in A: t.start()
for f in (pulse,watch): threading.Thread(target=f,daemon=True).start()
for k,f in (("swap",swap),("kill",kill),("stop",stop),("turn",turn)): every(k,f)
def ends(*_): over.set()
signal.signal(signal.SIGTERM,ends); signal.signal(signal.SIGINT,ends)
last=0
while not over.wait(1.) and now()<hours*3600:
    if now()-last>300: last=now(); told(sys.stdout); print("  "+open(out+"/held.csv").readlines()[-1].strip(),flush=True)
over.set(); [t.join(120) for t in A]; t_=now()
print("%d calls of the six"%sum(t.asked for t in A))
open(out+"/told.txt","w").write(""); told(open(out+"/told.txt","a"))
# ---- the same of one that knows nothing
if num("end",24):
    for p in daemons(): os.kill(p,signal.SIGTERM)
    time.sleep(1); e2={**env,"XDG_CACHE_HOME":d+"/cache2","RELAY_ART_DISK_MB":"8000"}; k=0; rnd=random.Random(1); l=[(json.loads(x)[0],x) for x in truth]
    l=[q for q in l if q[0]["op"] in("build","view","query","check","rig","export","render")]; rnd.shuffle(l); w=Cli(ROOTS[0]); fresh=d+"/fresh"; os.makedirs(fresh)
    for q,x in l[:int(num("end",24))]:
        deps=json.loads(x)[1]; f=q.get("recipe") or q.get("path"); n=f.split(".")[0]
        for v in range(VARS[n]):
            put(fresh+"/"+n+".star",text(n,v))
            if n=="own": ring(fresh+"/own.glb",v)
            h=[hashlib.sha256(open(fresh+"/"+y,"rb").read()).hexdigest()[:16] for y in [f]+(["own.glb"] if n=="own" else [])]
            if h==deps: break
        else: continue
        w.root=fresh
        # A draft of a figure is of the whole one where that lies on the shelf, and says so where it does not.
        if q.get("draft") and n in FIGS: b=w.words({"op":"build","recipe":f}); b.insert(1,"--local"); subprocess.run(b,env=e2,capture_output=True)
        c=w.words(q); c.insert(1,"--local"); r=subprocess.run(c,env=e2,capture_output=True)
        try: a=json.loads(r.stdout)
        except ValueError: wrong("alone",q=q,why=(r.stdout+r.stderr)[-300:].decode(errors="replace")); continue
        has={}; files_in(a,fresh,has)
        if q["op"]=="export": has.update(sums(fresh+"/"+q["dir"]))
        k+=1; diff=differs(truth[x][0],[plain(a),has])
        if diff: wrong("old, or another's",q=q,who=truth[x][1],what=[[a_,str(b_)[:200],str(c_)[:200]] for a_,b_,c_ in diff[:6]],many=len(diff))
    print("%d asked again of one that knows nothing"%k)
time.sleep(2)
for p in daemons(): os.kill(p,signal.SIGTERM)
time.sleep(1.5); left=daemons()
if left: wrong("still there",of=left)
kinds={k:bad.count(k) for k in set(bad)}; print("faults:",kinds or "none")
shutil.rmtree(d,ignore_errors=True); sys.exit(1 if bad else 0)

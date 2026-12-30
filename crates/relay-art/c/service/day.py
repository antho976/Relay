# day.py <the program> <crates/relay-art> <out.json> [threads]: an agent's day, 200 calls on one daemon: a stool, props, shapes, what fell, a place, a room, a
# person, a changed line and all again. How long each took and what the daemon's processes hold after it. Eight minutes on four threads.
import sys,os,json,socket,subprocess,time,tempfile,shutil,re,signal
prog,here,out=sys.argv[1:4]
d=tempfile.mkdtemp(prefix="art-day-"); root=d+"/work"; os.makedirs(root); os.makedirs(d+"/run"); os.makedirs(d+"/cache")
R=here+"/recipes/"
env={**os.environ,"XDG_CACHE_HOME":d+"/cache","XDG_RUNTIME_DIR":d+"/run","RELAY_ART_GPU":"0","HOME":d}
if len(sys.argv)>4: env["RELAY_ART_THREADS"]=sys.argv[4]
for f in ["textures","modelling","sculpt","physics","brook","rooms"]: shutil.copy(R+f+".star",root)
MARA=open(here+"/c/told/person.txt").read().split("```")[1]
open(root+"/mara.star","w").write(MARA.replace("size=2048","size=1024"))
STOOL='''s = solid.cyl(.17, .04, seg=64).bevel(.008).move((0, 0, .44))
for i in range(3):
    s = s.join(solid.tube([(.13 * math.cos(math.radians(120 * i)), .13 * math.sin(math.radians(120 * i)), 0), (.09 * math.cos(math.radians(120 * i)), .09 * math.sin(math.radians(120 * i)), .44)], .016, seg=20))
a = Asset("SM_Stool")
a.add(s, "Wood")
a.texture({"Wood": tex.like("wood", wear=.4, dirt=.3)}, size=2048)
a.done()
render("stool", of="SM_Stool", size=[800, 800])
'''
open(root+"/stool.star","w").write(STOOL.replace("size=2048","size=1024"))
shutil.copy(R+"art.toml",root)
srv=subprocess.Popen([prog,"serve"],env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
def conn():
    for i in range(400):
        for f in os.listdir(d+"/run"):
            if f.endswith(".sock"):
                try: s=socket.socket(socket.AF_UNIX); s.connect(d+"/run/"+f); return s
                except OSError: pass
        time.sleep(.01)
    raise SystemExit("no daemon")
s=conn(); buf=b""
def ask(q):
    global buf
    s.sendall(json.dumps({**q,"root":root}).encode()+b"\n")
    while b"\n" not in buf:
        k=s.recv(1<<20)
        if not k: raise SystemExit("closed")
        buf+=k
    l,buf=buf.split(b"\n",1); return json.loads(l)
def mem():
    n=0
    for p in os.listdir("/proc"):
        if not p.isdigit(): continue
        try:
            st=open(f"/proc/{p}/stat").read(); pp=int(st.rsplit(")",1)[1].split()[1])
            if int(p)==srv.pid or pp==srv.pid: n+=int(re.search(r"Pss:\s+(\d+)",open(f"/proc/{p}/smaps_rollup").read())[1])
        except (OSError,TypeError): pass
    return n>>10
log=[]
def c(**q):
    t=time.time(); a=ask(q); t=time.time()-t
    log.append({"n":len(log)+1,"s":round(t,4),"mb":mem(),"ok":a.get("ok"),"q":{k:v for k,v in q.items()},"err":None if a.get("ok") else str(a.get("error"))[:200]})
    print(len(log),"%.3f"%t,log[-1]["mb"],json.dumps(q)[:120],log[-1]["err"] or "",flush=True); return a
def edit(f,a,b):
    p=root+"/"+f; t=open(p).read(); assert a in t,(f,a); open(p,"w").write(t.replace(a,b,1))
B=lambda r,*a:c(op="build",recipe=r+".star",assets=list(a))
V=lambda r,a,**k:c(op="view",recipe=r+".star",asset=a,**k)
Q=lambda r,q:c(op="query",recipe=r+".star",q=q)
C=lambda r:c(op="check",path=r+".star")
S=lambda t:c(op="spec",topic=t)
def round_(r,a,n):
    B(r); V(r,a); V(r,a,**{"from":"below"}); V(r,a,overlay="clay"); Q(r,{"bbox":a}); C(r)
S(""); S("start"); S("solids"); S("textures")
# a stool, shaped over some hours
round_("stool","SM_Stool",0)
for i,(x,y) in enumerate([(".17, .04",".18, .04"),("seg=64","seg=72"),("wear=.4","wear=.5"),(".016, seg=20",".018, seg=20"),("dirt=.3","dirt=.2"),(".44)",".46)")]):
    edit("stool.star",x,y); B("stool"); V("stool","SM_Stool"); 
    if i%2: V("stool","SM_Stool",near=[0,0,.45]); Q("stool",{"section":["SM_Stool",.2]})
    if i%3==2: C("stool"); c(op="render",path="stool.star",name="stool",draft=True)
c(op="snap",path="stool.star",label="one"); c(op="review",path="stool.star"); c(op="export",recipe="stool.star",dir="out/stool"); c(op="export",recipe="stool.star",dir="out/stool")
# textured props
S("materials"); B("textures"); 
for a in ["SM_Axe","SM_Crate","SM_Vest"]: V("textures",a); V("textures",a,overlay="normal")
V("textures","T_Brick"); C("textures"); Q("textures",{"parts":"SM_Axe"}); c(op="export",recipe="textures.star",dir="out/tex")
t=open(root+"/textures.star").read()
edit("textures.star","wear=.6, dirt=.7","wear=.5, dirt=.7"); B("textures"); V("textures","T_Plate"); c(op="diff",a="textures.star",b="snap"); c(op="export",recipe="textures.star",dir="out/tex")
# shapes, none painted
S("modelling"); S("sculpt")
B("modelling"); 
for a in ["SM_RopeBridge","SM_Hatch","SM_GearTrain","SM_ChainLamp","SM_Horn"]: V("modelling",a); Q("modelling",{"bbox":a})
B("sculpt"); 
for a in ["SM_Bench","SM_Pot","SM_Candles"]: V("sculpt",a); V("sculpt",a,near=[0,0,.3])
C("sculpt"); C("modelling")
# a layout: things that fell
S("physics"); S("checks"); B("physics")
for i in range(3):
    Q("physics",{"layout":True}); Q("physics",{"physics":True}); Q("physics",{"ray":{"from":[0,0,5],"dir":[0,0,-1]}}); c(op="where",recipe="physics.star",point=[0,0,.7]); Q("physics",{"height":[.2,.1]}); Q("physics",{"clearance":["SM_Table","SM_Goblet"]})
    edit("physics.star",["(1.6, .85, .04)","(1.6, .86, .04)","(1.6, .87, .04)"][i],["(1.6, .86, .04)","(1.6, .87, .04)","(1.6, .88, .04)"][i]); B("physics"); V("physics","SM_Table")
# a place
S("places"); B("brook"); a=json.dumps
for i in range(2):
    Q("brook",{"layout":True}); Q("brook",{"height":[2,2]}); c(op="where",recipe="brook.star",point=[1,1,1]); C("brook")
c(op="render",path="brook.star",draft=True); c(op="render",path="brook.star",draft=True)
B("rooms"); Q("rooms",{"layout":True}); Q("rooms",{"at":[1,1,1]}); 
# a person
S("figures"); S("clips"); B("mara"); V("mara","SK_Mara"); c(op="rig",path="mara.star"); c(op="film",path="mara.star",clip="Idle")
for i in range(3):
    edit("mara.star",["idle(4","idle(5","idle(4.5"][i],["idle(5","idle(4.5","idle(4"][i]); B("mara"); c(op="film",path="mara.star",clip="Idle"); c(op="rig",path="mara.star",clip="Idle")
c(op="render",path="mara.star",name="mara",draft=True); c(op="review",path="mara.star"); c(op="export",recipe="mara.star",dir="out/mara")
# and back to the stool to the end
i=0
while len(log)<199:
    edit("stool.star","wear=.%d"%(5+i%4),"wear=.%d"%(5+(i+1)%4)); i+=1
    B("stool"); V("stool","SM_Stool"); Q("stool",{"bbox":"SM_Stool"}); C("stool")
    if len(log)<199: c(op="show",path="stool.star")
a=c(op="stats")
json.dump(log,open(out,"w"))
srv.send_signal(signal.SIGTERM); srv.wait(); shutil.rmtree(d)
print("all %.1f s"%sum(l["s"] for l in log),"most MB",max(l["mb"] for l in log))

"""design.py TREE OUT: the Design tab on a design of ~2,200 layers: opened, one layer changed 20 times, drawn on slowly."""
import json,os,subprocess,sys,time
from pathlib import Path
tree,out=Path(sys.argv[1]).resolve(),Path(sys.argv[2])
S=[sys.executable,str(tree/"apps/relay-desktop/scripts/stage.py")]; O=tree/"target/desktop-stage"
def stage(*a,i=None):
    d=subprocess.run([*S,*map(str,a)],capture_output=True,text=True,timeout=90,input=i); assert d.returncode==0,d.stderr or d.stdout; return d.stdout
def ask(op,p):
    r=json.loads(stage("ask",op,"-",i=json.dumps(p))); assert r.get("ok",True) and "result" in r,r; return r["result"]
os.environ["V5_TIMES"]="1"
(O/"state.json").unlink(missing_ok=True)
up=subprocess.Popen([*S,"up","--session-bus"],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL); R={}
def over(secs,do):
    win=json.loads((O/"state.json").read_text())["window"]
    p=subprocess.Popen(["perf","stat","-x,","-e","instructions:u","-p",str(win),"--","sleep",str(secs)],stderr=subprocess.PIPE,text=True); time.sleep(.3); do()
    return round(float(p.communicate()[1].split(",")[0])/1e6,1)
def times(skip=[0]):
    t=(O/"window.log").read_text().splitlines(); new=t[skip[0]:]; skip[0]=len(t); r={}
    for l in new:
        if l.endswith(" ms"): k,v=l[:-3].rsplit(" ",1); r.setdefault(k,[]).append(float(v))
    return {k:{"n":len(v),"p50":sorted(v)[len(v)//2],"max":max(v)} for k,v in r.items()}
try:
    while not (O/"state.json").exists(): time.sleep(.1); assert up.poll() is None
    time.sleep(6)
    chats=ask("chat.list",{})["chats"]; chat=next(c for c in chats if c["title"].startswith("Step 1"))
    made=ask("design.create",{"project_id":chat["project_id"],"title":"Big","session":chat["session"]}); d=made["design"]["id"]
    page=ask("design.get",{"design_id":d,"pages_only":True})["nodes"][0]["id"]
    for b in range(51):
        ops=[{"op":"add","node":{"id":f"b{b}","parent":page,"kind":"frame","name":f"Screen {b}","x":(b%10)*450,"y":(b//10)*920,"w":390,"h":844,"layout":"column","gap":12,"padding":[16],"fill":"#101012"}}]
        for r in range(6):
            ops.append({"op":"add","node":{"id":f"b{b}-r{r}","parent":f"b{b}","kind":"frame","layout":"row","gap":8,"padding":[10],"w_sizing":"fill","h_sizing":"hug","radius":10,"fill":"#1C1C20"}})
            ops+= [{"op":"add","node":{"id":f"b{b}-r{r}-{k}","parent":f"b{b}-r{r}","kind":"text","text":f"Row {r} word {k}","font_size":14,"color":"#EDEDED"}} for k in range(4)]
            ops+= [{"op":"add","node":{"id":f"b{b}-r{r}-x{k}","parent":f"b{b}-r{r}","kind":"rect","w":24,"h":24,"radius":6,"fill":"#E07850"}} for k in range(2)]
        ask("design.apply",{"design_id":d,"ops":ops})
    R["layers"]=ask("design.get",{"design_id":d,"pages_only":True})["design"]["nodes"]
    stage("click",120,254); time.sleep(1.5); stage("click",1490,20); time.sleep(1); 
    stage("click",989,62); time.sleep(4); R["open"]=times(); stage("shot",str(out)+".open.png")
    def change():
        for n in range(20): ask("design.apply",{"design_id":d,"ops":[{"op":"update","id":f"b{n}-r2-1","set":{"text":f"Changed {n}"}}]}); time.sleep(.35)
    R["change20_Mi"]=over(12,change); R["change"]=times(); stage("shot",str(out)+".changed.png")
    R["draw_Mi"]=over(40,lambda: ask("chat.write",{"session":chat["session"],"text":"draw slow"})); R["draw"]=times(); stage("shot",str(out)+".drawn.png")
    R["stat"]=json.loads(stage("stat"))
finally: up.terminate(); up.wait(timeout=30)
out.write_text(json.dumps(R,indent=1)); print(json.dumps(R))

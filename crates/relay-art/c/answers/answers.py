#!/usr/bin/env python3
"""answers.py: what the Rust answered, written down, so that every later relay-art in C can still be held against it when the Rust is gone.
  answers.py write <the Rust's program> [names ..]   writes answers/<set>.json (goes on where it stopped; a name given is asked anew)
  answers.py hold <a program> [names ..]             asks that program the same and tells what differs; ends 1 if anything does
A name is a recipe of recipes/ (wood.star), one of quoted.txt (armour-163.star), or `repo` / `quoted` for all of either. JOBS=<n> at once (1),
MINUTES=<n> and it stops, KEEP=1 leaves the files made in target/answers/.
Kept of each: every ask's words and end, and of every file its length and SHA-256. The Rust was asked on ONE thread: it has sums of floats cut among
its threads (PLAN.md, Left to chance). beside.py writes down its own asks the same way (ANSWERS=write|hold, beside.sh)."""
import concurrent.futures as cf, hashlib, json, os, re, shutil, subprocess, sys, tempfile, threading, time
HERE=os.path.dirname(os.path.realpath(__file__)); CRATE=os.path.realpath(HERE+"/../..")
SETS={"repo":HERE+"/repo.json","quoted":HERE+"/quoted.json"}
def quoted():
    out={}
    for part in open(HERE+"/quoted.txt").read().split("#### ")[1:]:
        name,text=part.split("\n",1)
        if name=="no line end": out[last]=out[last][:-1]; continue
        out[name]=text; last=name
    return out
QUOTED=quoted()
def pictures(text): return re.findall(r'(?m)^\s*render\(\s*"([^"]+)"',text)
def asks_of(name):
    a=[["build",name],["export",name,"out"]]
    if name in QUOTED: return a
    text=open(f"{CRATE}/recipes/{name}").read()
    a+=[["export",name,"god","--godot"],["show",name]]
    return a+[["render",name,f"name={p}","size=[240,136]","samples=4"] for p in pictures(text)]
NUM=re.compile(r'("(?:ms|eval_ms|paint_ms|uptime_s|draw_ms|encode_ms|render_ms|memory_mb|in_use_mb|gb|pid|seconds|scene_mb|things)": ?)[-0-9.e+]+')
def plain(s,top):
    s=NUM.sub(r"\1",s.replace(top,"{TOP}"))
    s=re.sub(r'("drawn_by": ?"processor)[^"]*',r"\1",s)
    s=re.sub(r"(?m)^relay-art: \d+ s.*\n","",s)
    s=re.sub(r',\s*"time": ?("[^"]*"|\{[^{}]*\})',"",s)
    return re.sub(r'("(?:key|build|of_build|drawn_as)": ?)"[0-9a-f]{12,64}"',r'\1K',s)
def sha(b): return hashlib.sha256(b).hexdigest()[:24]
def ask(program,name):
    os.makedirs(CRATE+"/target/answers",exist_ok=True)
    t=tempfile.mkdtemp(prefix=name.split(".")[0]+"-",dir=CRATE+"/target/answers"); w=t+"/work"
    for d in ("home","cache","run","tmp","work"): os.makedirs(f"{t}/{d}")
    if name in QUOTED: open(f"{w}/{name}","w").write(QUOTED[name])
    else: shutil.copy(f"{CRATE}/recipes/{name}",w)
    env={"PATH":"/usr/bin:/bin","HOME":t+"/home","XDG_CACHE_HOME":t+"/cache","XDG_RUNTIME_DIR":t+"/run","TMPDIR":t+"/tmp","RELAY_ART_THREADS":"1","RELAY_ART_FULL":"1","RELAY_ART_GPU":"0"}
    said,todo=[],asks_of(name); s=time.time()
    while todo:
        a=todo.pop(0)
        r=subprocess.run([program,"--local",*a],cwd=w,env=env,stdin=subprocess.DEVNULL,capture_output=True)
        if r.returncode<0 or r.returncode in (137,143): raise RuntimeError(f"{name} {a[:2]}: ended by signal ({r.returncode}): {r.stderr[-300:]}")
        if a[0]=="export" and "--accept" not in a and b'"failed":[' in r.stdout:      # refused for its checks: asked again, each accepted
            of=sorted({(x["check"],x["name"]) for x in json.loads(r.stdout)["failed"]})
            todo.insert(0,a+["--accept",json.dumps([{"check":c,"of":o,"why":"seen from the street through a window, never nearer than ten metres"} for c,o in of])])
        o,e=plain(r.stdout.decode(errors="replace"),t),plain(r.stderr.decode(errors="replace"),t)
        said.append({"ask":a,"end":r.returncode,"out":o if len(o)<3000 else [len(o),sha(o.encode()),o[:600]],"err":e[:3000]})
    files={}
    for d,_,fs in os.walk(w):
        if "/.relay-art/snap" in d: continue        # the versions a recipe had (c/since): the C's alone
        for x in fs:
            if "state.json" in x: continue
            q=os.path.join(d,x); b=open(q,"rb").read()
            if x.endswith(".json"):
                b=plain(b.decode(),t).encode()
                if ".last.json" in x: b=re.sub(rb'"[0-9a-f]{64}"',b"S",b)
            k=os.path.relpath(q,w)
            files[re.sub("[0-9a-f]{32}",sha(b),k) if "/viewport/" in k else k]=[len(b),sha(b)]      # called by a key of each program's own
    if not os.environ.get("KEEP"): shutil.rmtree(t)
    return {"said":said,"files":files},time.time()-s
def differ(a,b):
    out=[]
    for x,y in zip(a["said"],b["said"]):
        for k in ("ask","end","out","err"):
            if x[k]==y[k]: continue
            p,q=str(x[k]),str(y[k]); i=next((i for i,(m,n) in enumerate(zip(p,q)) if m!=n),min(len(p),len(q))); i=max(0,i-120)
            out.append(f"{x['ask'][:3]}: {k}\n     then {p[i:i+400]}\n     now  {q[i:i+400]}")
    if len(a["said"])!=len(b["said"]): out.append(f"{len(a['said'])} asks then, {len(b['said'])} now")
    for f in sorted(set(a["files"])|set(b["files"])):
        x,y=a["files"].get(f),b["files"].get(f)
        if x!=y: out.append(f"file {f}: then {x}, now {y}")
    return out
def main():
    if len(sys.argv)<3 or sys.argv[1] not in ("write","hold"): sys.exit(__doc__)
    how,program=sys.argv[1],os.path.realpath(sys.argv[2]); given=sys.argv[3:]
    kept={s:json.load(open(p)) if os.path.exists(p) else {} for s,p in SETS.items()}
    all_={"repo":sorted(f for f in os.listdir(CRATE+"/recipes") if f.endswith(".star")),"quoted":list(QUOTED)}
    todo=[n for g in (given or ["repo","quoted"]) for n in all_.get(g,[g])]
    set_of=lambda n:"quoted" if n in QUOTED else "repo"
    if how=="write": todo=[n for n in todo if n in given or n not in kept[set_of(n)]]
    else:
        none=[n for n in todo if n not in kept[set_of(n)]]
        if none: print(f"never written down: {len(none)}: {' '.join(none[:20])}")
        todo=[n for n in todo if n in kept[set_of(n)]]
    end=time.time()+60*float(os.environ.get("MINUTES","1e9")); lock=threading.Lock(); bad=files=done=0
    def one(n):
        nonlocal bad,files,done
        if time.time()>end: return
        try: got,s=ask(program,n)
        except Exception as e:
            with lock: bad+=1; print(f"BAD {n}: {e}",flush=True)
            return
        with lock:
            done+=1; files+=len(got["files"])
            if how=="write":
                kept[set_of(n)][n]=got; p=SETS[set_of(n)]
                with open(p+".new","w") as f: f.write("{\n"+",\n".join(f"{json.dumps(k)}: {json.dumps(v,ensure_ascii=False,separators=(',',':'))}" for k,v in sorted(kept[set_of(n)].items()))+"\n}\n")
                os.replace(p+".new",p); print(f"{n}: {len(got['said'])} asks, {len(got['files'])} files, {s:.0f} s",flush=True)
            else:
                d=differ(kept[set_of(n)][n],got)
                if d: bad+=1; print(f"UNLIKE {n}: {len(d)}\n   "+"\n   ".join(d[:12]),flush=True)
                else: print(f"alike {n}: {len(got['files'])} files, {s:.0f} s",flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("JOBS","1"))) as x: list(x.map(one,todo))
    print(f"{done} of {len(todo)} recipes, {files} files, {bad} {'not written' if how=='write' else 'unlike'}")
    if how=="hold" and not done: sys.exit("nothing was held")
    sys.exit(bool(bad))
main()

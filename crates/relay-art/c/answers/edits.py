#!/usr/bin/env python3
"""edits.py: what a small change of a recipe costs, and whether what is made of it with a shelf full of the version before is what is made of it with none.
  edits.py cost <program> <out.json> [names ..]   each recipe built, built again, and built after each of five small changes: a colour, a number of a
                                                  paint, a number of a part, one of a clip, one more part. Wall and processor seconds, one ask at a time.
  edits.py same <program> [names ..]              SEED= and MANY= random changes one after another, each built and exported twice: by a daemon that has all
                                                  that was made before, and by a program with an empty shelf. Every word and every file must be alike; 1 if not.
A name is a recipe of recipes/, one of answers/quoted.txt, or a path. THREADS= (4), KEEP=1 leaves the folders, WORK= where they are (target/edits)."""
import hashlib, json, os, random, re, resource, shutil, subprocess, sys, tempfile, time
HERE=os.path.dirname(os.path.realpath(__file__)); CRATE=os.path.realpath(HERE+"/../..")
WORK=os.environ.get("WORK",CRATE+"/target/edits"); THREADS=os.environ.get("THREADS","4")
# Thirty of all kinds: props by solids, by sculpting, by paint; scenes, lands; people, beasts, robots, crowds; what falls.
THIRTY=("c/cloud/23/teapot.star c/cloud/23/drill.star c/cloud/23/owl.star c/cloud/23/satchel.star c/cloud/23/microscope.star recipes/modelling.star recipes/home.star recipes/sculpt.star "
 "recipes/textures.star recipes/world.star recipes/sea.star c/cloud/24/cabin.star c/cloud/24/market.star c/cloud/24/smithy.star recipes/rooms.star recipes/street.star recipes/wood.star "
 "recipes/town.star recipes/physics.star recipes/validate.star recipes/acting.star recipes/robots.star recipes/flesh.star recipes/serpents.star c/cloud/25/guard.star c/cloud/25/thief.star "
 "c/cloud/25/horse.star c/cloud/26/recipes/001.star c/cloud/26/recipes/050.star c/cloud/1/hound.star").split()
def quoted():
    out={}
    for part in open(HERE+"/quoted.txt").read().split("#### ")[1:]:
        name,text=part.split("\n",1)
        if name=="no line end": out[last]=out[last][:-1]; continue
        out[name]=text; last=name
    return out
QUOTED=quoted()
def text_of(name):
    if name in QUOTED: return QUOTED[name]
    for p in (name,f"{CRATE}/{name}",f"{CRATE}/recipes/{name}"):
        if os.path.exists(p): return open(p).read()
    sys.exit(f"no recipe {name}")

# ---- changes
NUM=re.compile(r'(?<![\w.#"])(\d*\.\d+|\d+)(?![\w.])')
COLOR=re.compile(r'"#([0-9a-fA-F]{6})"')
def bare(line):                                     # letters of a text and what follows a # are no numbers: blanked, each at its place
    out,q,i="",None,0
    while i<len(line):
        c=line[i]
        if q:
            if c=="\\": out+="  "; i+=2; continue
            out+=" "; q=None if c==q else q
        elif c in "\"'": q=c; out+=" "
        elif c=="#": return out+" "*(len(line)-i)
        else: out+=c
        i+=1
    return out
def numbers(text,like,dice):
    at,out=0,[]
    for line in text.split("\n"):
        if like(line): out+=[(at+m.start(),m.group()) for m in NUM.finditer(bare(line)) if float(m.group())]
        at+=len(line)+1
    dice.shuffle(out)
    return out
def other(n,dice):
    if "." not in n: return str(int(n)+dice.choice([1,1,2]))
    p=len(n.split(".")[1]); x=float(n)*dice.choice([1.04,.97,1.08,.93])
    y=f"{x:.{p+2}f}"
    return y[1:] if y[0]=="0" else y
def put(text,at,was,now): return text[:at]+now+text[at+len(was):]
def of(text,at):                                    # the model a place is about: the last one begun before it
    l=re.findall(r'(?:Asset|Figure)\(\s*"([^"+]+)"\s*[,)]',text[:at]); return l[-1] if l else None
SHAPES=re.compile(r"\b(solid|forge|world|clay|cloth)\.|\.(box|span|cyl|lathe|tube|loft|sheet|ball|cone|sweep|human|beast|robot|armor|wear)\(")
CLIPS=re.compile(r"\.clip\(|^\s*c\.|\.(idle|walk|strike|keys|reach|fall|run)\(")
def color(text,dice):
    l=list(COLOR.finditer(text)); dice.shuffle(l)
    for m in l:
        c=[int(m.group(1)[i:i+2],16) for i in (0,2,4)]; k=dice.randrange(3); c[k]=(c[k]+23)%256
        yield m.start(),put(text,m.start(),m.group(),'"#%02x%02x%02x"'%tuple(c))
def paint(text,dice):
    for at,n in numbers(text,lambda l:"tex." in l and not SHAPES.search(l.split("tex.")[0]) and "size=" not in l.split("tex.")[0],dice): yield at,put(text,at,n,other(n,dice))
def part(text,dice):
    for at,n in numbers(text,lambda l:SHAPES.search(l) and "tex." not in l and not CLIPS.search(l),dice): yield at,put(text,at,n,other(n,dice))
def clip(text,dice):
    for at,n in numbers(text,lambda l:CLIPS.search(l) and not SHAPES.search(l),dice): yield at,put(text,at,n,other(n,dice))
def more(text,dice):
    l=list(re.finditer(r'^([ \t]*)(\w+) ?= ?(Asset|Figure)\([^\n]*\n',text,re.M)); dice.shuffle(l)
    for m in l:
        v=m.group(2); mats=re.findall(r'\b'+v+r'\.\w+\([^\n]*?"([A-Z]\w+)"\s*[,)]',text[m.end():m.end()+4000])
        mats=[x for x in mats if not x.startswith(("SM_","SK_"))]
        end=re.search(r'^[ \t]*'+v+r'\.(texture|done)\(|\)\.done\(',text[m.end():],re.M)
        if not mats: continue
        yield m.end(),text[:m.end()]+(f'{m.group(1)}{v}.add(solid.box((.03, .04, .05), at=(.01, .02, .03)), "{mats[0]}")\n' if m.group(3)=="Asset" else "")+text[m.end():] if m.group(3)=="Asset" else text[:m.end()+end.start()]+f'{m.group(1)}{v}.add(solid.ball(.02, at=(0, -.2, 1.2)), "{mats[0]}", bone="spine_03")\n'+text[m.end()+end.start():] if end else text
KINDS={"color":color,"paint":paint,"part":part,"clip":clip,"more":more}

# ---- asks
def made(said):                                      # whether a build made what it was asked, be it with findings
    return '"assets":[' in (said if isinstance(said,str) else said.decode(errors="replace"))
class Place:
    def __init__(s,program,name):
        os.makedirs(WORK,exist_ok=True); s.program=program; s.d=tempfile.mkdtemp(prefix=os.path.basename(name).split(".")[0]+"-",dir=WORK); s.file=os.path.basename(name)
        for d in ("home","cache","run","tmp","work"): os.makedirs(f"{s.d}/{d}")
        s.env={"PATH":"/usr/bin:/bin","HOME":s.d+"/home","XDG_CACHE_HOME":s.d+"/cache","XDG_RUNTIME_DIR":s.d+"/run","TMPDIR":s.d+"/tmp","RELAY_ART_THREADS":THREADS,"RELAY_ART_FULL":"1","RELAY_ART_GPU":"0"}
        if os.path.exists(CRATE+"/recipes/art.toml"): shutil.copy(CRATE+"/recipes/art.toml",s.d+"/work")
    def write(s,text): open(f"{s.d}/work/{s.file}","w").write(text)
    def ask(s,*a,local=True):
        u=resource.getrusage(resource.RUSAGE_CHILDREN); t=time.time()
        r=subprocess.run([s.program,*(["--local"] if local else []),*a],cwd=s.d+"/work",env=s.env,stdin=subprocess.DEVNULL,capture_output=True)
        v=resource.getrusage(resource.RUSAGE_CHILDREN)
        r.s=time.time()-t; r.cpu=v.ru_utime+v.ru_stime-u.ru_utime-u.ru_stime
        if r.returncode<0 or r.returncode in (134,137,139): print(f"ENDED {s.file} {a}: {r.returncode} {r.stderr[-400:]}",flush=True)
        return r
    def shelf(s): return sum(os.path.getsize(os.path.join(d,f)) for d,_,fs in os.walk(s.d+"/cache") for f in fs)
    def gone(s):
        subprocess.run([s.program,"stop"],cwd=s.d+"/work",env=s.env,stdin=subprocess.DEVNULL,capture_output=True)
        if not os.environ.get("KEEP"): shutil.rmtree(s.d,ignore_errors=True)
def cost(program,out,names):
    all_=json.load(open(out)) if os.path.exists(out) else {}
    for name in names:
        if name in all_: continue
        text=text_of(name); p=Place(program,name); p.write(text); said={}
        def one(what,*a):
            r=p.ask(*a); said[what]=[round(r.s,2),round(r.cpu,2),r.returncode]; return r
        r=one("first","build",p.file)
        # What it made on the way is on the shelf and all there is: one more, and a full shelf is put back before each change.
        one("again","build",p.file)
        shutil.copytree(p.d+"/cache",p.d+"/full")
        for kind,by in KINDS.items():
            dice=random.Random(name+kind); tried=0
            for at,now in by(text,dice):
                if now==text: continue
                p.write(now); shutil.rmtree(p.d+"/cache"); shutil.copytree(p.d+"/full",p.d+"/cache")
                r=p.ask("build",p.file); tried+=1
                if made(r.stdout):
                    who=of(now,at+1); said[kind]=[round(r.s,2),round(r.cpu,2),r.returncode]; said[kind+"_at"]=[now.count("\n",0,at)+1,who]
                    if who: v=p.ask("view",p.file,who); said[kind+"_view"]=[round(v.s,2),round(v.cpu,2),v.returncode]
                    break
                if tried==5: break
        said["shelf_mb"]=p.shelf()>>20; all_[name]=said; json.dump(all_,open(out,"w"),indent=1); print(name,json.dumps(said),flush=True); p.gone()

# ---- the same both ways
def any_change(text,dice):
    lines=text.split("\n")
    k=dice.choice(["number"]*6+["color"]*2+["paint","part","clip","more","twice","out","note","swap"])
    if k in KINDS: l=[x for _,x in zip(range(6),KINDS[k](text,dice))]; return (k,dice.choice(l)[1]) if l else (k,text)
    if k=="number": l=numbers(text,lambda l:True,dice); return (k,put(text,l[0][0],l[0][1],other(l[0][1],dice))) if l else (k,text)
    calls=[i for i,l in enumerate(lines) if re.match(r"\s*\w+\.\w+\(.*\)\s*$",l) and ".done(" not in l]
    if k=="note": i=dice.randrange(len(lines)); lines.insert(0 if i else 0,"# a line more"); return k,"\n".join(lines)
    if not calls: return k,text
    i=dice.choice(calls)
    if k=="twice": lines.insert(i,lines[i])
    if k=="out": lines.pop(i)
    if k=="swap" and i+1 in calls and lines[i][:len(lines[i])-len(lines[i].lstrip())]==lines[i+1][:len(lines[i+1])-len(lines[i+1].lstrip())]: lines[i],lines[i+1]=lines[i+1],lines[i]
    return k,"\n".join(lines)
TIMES=re.compile(r'"(?:ms|eval_ms|paint_ms|uv_ms|bake_ms|uptime_s|draw_ms|memory_mb|seconds|cached|made|kept)": ?(?:[-0-9.e+]+|true|false),?')
def words(p,b):                                      # but for how long it took, where it lies, the number a daemon gives each ask, and what was accepted before
    return re.sub(r'"accepted_before_passes_now": ?\[[^\]]*\],?',"",re.sub(r',(?=[}\]])',"",re.sub(r',"id": ?\d+(?=\}\s*$)',"",TIMES.sub("",b.decode(errors="replace").replace(p.d,"{}")))))
def answer(p,text,local):
    p.write(text); shutil.rmtree(p.d+"/work/out",ignore_errors=True)
    said=[]
    for a in (["build",p.file],["export",p.file,"out"]):
        r=p.ask(*a,local=local)
        if a[0]=="export" and b'"failed"' in r.stdout:
            try: of_=sorted({(x["check"],x["name"]) for x in json.loads(r.stdout)["failed"]})
            except (ValueError,KeyError,TypeError): of_=[]
            if of_: r=p.ask(*a,"--accept",json.dumps([{"check":c,"of":o,"why":"seen from the street through a window, never nearer than ten metres"} for c,o in of_]),local=local)
        said.append((r.returncode,words(p,r.stdout),TIMES.sub("",re.sub(r"(?m)^relay-art: \d+ s.*\n","",r.stderr.decode(errors="replace").replace(p.d,"{}")))))
    files={}
    for d,_,fs in os.walk(p.d+"/work/out"):
        for f in fs:
            b=open(os.path.join(d,f),"rb").read()
            if f.endswith(".json"): b=re.sub(r'("(?:key|build|of_build|drawn_as|at|time)": ?)"[^"]*"',r"\1K",TIMES.sub("",b.decode().replace(p.d,"{}"))).encode()
            files[os.path.relpath(os.path.join(d,f),p.d)]=(len(b),hashlib.sha256(b).hexdigest()[:20])
    return said,files
def same(program,names):
    seed=int(os.environ.get("SEED","1")); many=int(os.environ.get("MANY","6")); bad=done=refused=0; warm=cold=0.
    for name in names:
        dice=random.Random(f"{seed} {name}"); text=text_of(name); p=Place(program,name); a=answer(p,text,False)
        for i in range(many):
            k,now=any_change(text,dice)
            if now==text: continue
            t=time.time(); a=answer(p,now,False); warm+=time.time()-t
            q=Place(program,name); t=time.time(); b=answer(q,now,True); cold+=time.time()-t; q.gone()
            done+=1; no=not made(a[0][0][1]); refused+=no
            l=[]
            for j,(x,y) in enumerate(zip(a[0],b[0])):
                for w,g,h in zip(("end","out","err"),x,y):
                    if g!=h:
                        g,h=str(g),str(h); z=next((z for z,(m,n) in enumerate(zip(g,h)) if m!=n),min(len(g),len(h))); l.append(f"{['build','export'][j]} {w}: with a shelf {g[max(0,z-80):z+160]!r}, with none {h[max(0,z-80):z+160]!r}")
            for f in sorted(set(a[1])|set(b[1])):
                if a[1].get(f)!=b[1].get(f): l.append(f"file {f}: with a shelf {a[1].get(f)}, with none {b[1].get(f)}")
            if l:
                bad+=1; keep=f"{WORK}/unlike-{seed}-{p.file[:-5]}-{i}"; open(keep+".before.star","w").write(text); open(keep+".star","w").write(now)
                print(f"UNLIKE {name} change {i} ({k}): {len(l)}\n   "+"\n   ".join(l[:8]),flush=True)
            if not no: text=now                    # a refused one is gone back from, as an agent does
        p.gone(); print(f"{name}: {many} changes, {bad} unlike so far, {refused} refused; {warm:.0f} s with a shelf, {cold:.0f} with none",flush=True)
    print(f"{done} changes made both ways, {refused} of them refused alike or not, {bad} unlike"); return bad
def main():
    if len(sys.argv)<3 or sys.argv[1] not in ("cost","same"): sys.exit(__doc__)
    program=os.path.realpath(sys.argv[2])
    if sys.argv[1]=="cost": cost(program,sys.argv[3],sys.argv[4:] or THIRTY)
    else: sys.exit(bool(same(program,sys.argv[3:] or ["validate.star"])))
main()

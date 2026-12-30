#!/usr/bin/env python3
"""peaks.py: how much memory each ask takes at its most, and what holds it then.
  peaks.py <program> [recipe[:ask] ..]          the most each ask held (resident, all its processes), its seconds; a recipe of recipes/ or a path to one,
                                                all of recipes/ if none is named. `ask`: build, view, render or export; all four if not said
  peaks.py lists <program> <recipe:ask> [rows]  of the largest process, which lists held it at that moment, by the calls they were asked from
The second wants a program that remembers those calls, a third slower and a tenth larger (llvm-symbolizer names them):
  art/build.sh <program> clang -O2 -march=x86-64-v3 -g1 -gdwarf-4 -DMEM_PEAK -fno-omit-frame-pointer -Wno-psabi -w
Each recipe begins with an empty shelf of its own and is asked in turn on it, on the processor alone. JOBS=<n> recipes at once (1: they share the
machine), OUT=<file> writes the numbers down as JSON too, AGAINST=<such a file> sets them beside those."""
import collections, concurrent.futures as cf, glob, json, os, re, shutil, subprocess, sys, tempfile, threading, time
CRATE=os.path.realpath(os.path.dirname(os.path.realpath(__file__))+"/../..")

def held(pid):
    """of a process and all it started, in MB, by what is theirs alone"""
    todo,kb=[pid],0
    while todo:
        p=todo.pop()
        try:
            for t in os.listdir(f"/proc/{p}/task"): todo+=[int(x) for x in open(f"/proc/{p}/task/{t}/children").read().split()]
            kb+=sum(int(x) for x in re.findall(r"Rss(?:Anon|Shmem):\s+(\d+)",open(f"/proc/{p}/status").read()))
        except (OSError,ValueError): pass
    return kb/1024
def run(program,args,cwd,env):
    began=time.time(); p=subprocess.Popen([program,"--local",*args],cwd=cwd,env=env,stdin=subprocess.DEVNULL,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    most,end=[0],threading.Event()
    def look():
        while not end.is_set(): most[0]=max(most[0],held(p.pid)); end.wait(.02)
    w=threading.Thread(target=look); w.start(); out=p.communicate()[0]; end.set(); w.join()
    return round(most[0]),round(time.time()-began,1),p.returncode,out.decode(errors="replace")
def path_of(n): return n if n.endswith(".star") else f"{CRATE}/recipes/{n}.star"
def asks(path):
    text,f=open(path).read(),os.path.basename(path); a=[("build",["build",f])]
    m=re.search(r'(?:Asset|Figure)\(\s*"([^"%]+)"',text)
    if m: a.append(("view",["view",f,m[1]]))
    a+=[("render "+r,["render",f,"name="+r,"samples=4","seconds=20"]) for r in re.findall(r'(?m)^\s*render\(\s*"([^"]+)"',text)[:2]]
    return a+[("export",["export",f,"out"])]
def one(program,name,only,told=None):
    path=path_of(name); top=tempfile.mkdtemp(prefix="relay-art-peaks-"); os.makedirs(top+"/w"); shutil.copy(path,top+"/w"); got={}
    env={"PATH":"/usr/bin:/bin","HOME":top,"XDG_CACHE_HOME":top+"/c","XDG_RUNTIME_DIR":top,"TMPDIR":top,"RELAY_ART_GPU":"0"}
    for what,a in asks(path):
        if only and not what.startswith(only): continue
        if told: env["PEAK_TO"]=told
        mb,s,rc,_=run(program,a,top+"/w",env); got[what]={"mb":mb,"s":s,"rc":rc}
        was=AGAINST.get(os.path.basename(name).removesuffix(".star"),{}).get(what)
        print(f"{os.path.basename(name):12} {what:20} {mb:6} MB {s:7} s"+(f"   was {was['mb']:6} MB {was['s']:7} s" if was else "")+(f"   ends {rc}" if rc else ""),flush=True)
    shutil.rmtree(top)
    return got
def lists(program,ask,rows):
    name,_,only=ask.partition(":")
    with tempfile.TemporaryDirectory() as d:
        one(program,name,only or "build",d+"/p")
        files=glob.glob(d+"/p.*")
        if not files: sys.exit("it told nothing: not built with -DMEM_PEAK?")
        l=max((open(f).read().split("\n") for f in files),key=lambda l:int(l[0]))
    print(f"{int(l[0])>>20} MB held")
    got=[(int(x[0]),int(x[1]),x[2:]) for x in (r.split() for r in l[1:]) if len(x)>2]
    at=sorted({p for _,_,c in got for p in c})
    tool=next((t for t in ["llvm-symbolizer",*sorted(glob.glob("/usr/bin/llvm-symbolizer-*"),reverse=True)] if shutil.which(t)),None) or sys.exit("no llvm-symbolizer")
    # The place after a call may be the next line's: one byte back is the call's own.
    said=subprocess.run([tool,"--obj="+program,"--inlines","-s"],input="\n".join(hex(int(p,16)-1) for p in at),capture_output=True,text=True).stdout
    name_of={p:[f"{x[i]}({x[i+1].rsplit(':',1)[0]})" for x in [b.split("\n")] for i in range(0,len(x)-1,2)] for p,b in zip(at,said.split("\n\n"))}
    sums=collections.defaultdict(lambda:[0,0])
    for b,n,c in got:
        k=[w for p in c for w in name_of[p] if not w.startswith("mem_grow")][:5]; s=sums[" < ".join(k)]; s[0]+=b; s[1]+=n
    for k,(b,n) in sorted(sums.items(),key=lambda x:-x[1][0])[:rows]: print(f"{b>>20:7} MB {n:8}  {k}")
AGAINST=json.load(open(os.environ["AGAINST"])) if os.environ.get("AGAINST") else {}
if __name__=="__main__":
    if len(sys.argv)<2 or sys.argv[1].startswith("-"): sys.exit(__doc__)
    if sys.argv[1]=="lists":
        if len(sys.argv)<4: sys.exit(__doc__)
        lists(os.path.realpath(sys.argv[2]),sys.argv[3],int(sys.argv[4]) if len(sys.argv)>4 else 30); sys.exit()
    program=os.path.realpath(sys.argv[1]); names=sys.argv[2:] or sorted(f[:-5] for f in os.listdir(CRATE+"/recipes") if f.endswith(".star")); all_={}
    def go(x):
        n,_,o=x.partition(":"); all_[os.path.basename(n).removesuffix(".star")]=one(program,n,o)
        if os.environ.get("OUT"): json.dump(all_,open(os.environ["OUT"],"w"),indent=1)
    with cf.ThreadPoolExecutor(int(os.environ.get("JOBS","1"))) as x: list(x.map(go,names))

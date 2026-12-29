"""compare.py <folder> <projects> [recipes ..]: what Godot had of each export (ingodot.sh), held against the same model's file for Unreal and the manifest: size, faces, normals,
materials, collision, bones, sockets, ragdoll, clips with their events and loops, and where each bone is in them. Ends 1 where something is not as it was meant."""
import sys, os, json, re
sys.path.insert(0,os.path.dirname(os.path.realpath(__file__))); import glb as G, numpy as np
top,proj=sys.argv[1:3]; only=sys.argv[3:]; n_f=0
bad=0
def say(*a):
    global bad; bad+=1; print(*a)
for n in sorted(os.listdir(proj)):
    if only and n not in only: continue
    P=f"{proj}/{n}"; 
    if not os.path.exists(P+"/dump.jsonl"): say(n,"NO DUMP"); continue
    for l in ("import","again","dump"):
        t=open(f"{P}/{l}.log",errors="replace").read(); seen={}
        for m in re.finditer(r"^(?:SCRIPT |USER )?(?:ERROR|WARNING): (.*)$",t,re.M): k=re.sub(r"[\d.]+","#",m[1])[:150]; seen.setdefault(k,[0,m[1][:260]])[0]+=1
        for k,(c,x) in seen.items(): say(f"{n} {l}: {c} x {x}")
    man=json.load(open(P+"/art/manifest.json")); ents={**{a["asset"]:a for a in man.get("assets",[])},**{a["figure"]:a for a in man.get("figures",[])}}
    godn=set()
    for line in open(P+"/dump.jsonl"):
        o=json.loads(line); f=o["file"]; n_f+=1; w=[]
        if o["kind"]=="NOTHING": say(f"{n}/{f}: does not load"); continue
        if f.endswith(".tres") or not f.endswith(".glb"): continue
        ue=f"{top}/{n}/ue/{f}"
        if not os.path.exists(ue): say(f"{n}/{f}: no file of that name for unreal"); continue
        g=G.Glb(ue); j=g.j; nodes=j["nodes"]; stem=f[:-4]
        if o["root"]!=stem: w.append(f"root is called {o['root']}")
        lo,hi,_=G.shown(g); joints=[x for s in j.get("skins",[]) for x in s["joints"]]
        if o["lo"] and not joints:
            d=max(np.abs(np.array(o["lo"])-lo).max(),np.abs(np.array(o["hi"])-hi).max())
            if d>1e-3: w.append(f"size off by {d:.4f}: {o['lo']} {o['hi']} for {lo} {hi}")
        prims=[q for x in nodes if "mesh" in x and not x.get("name","").startswith("UCX_") for q in j["meshes"][x["mesh"]]["primitives"]]
        surf=[s for m in o["meshes"] for s in m["surfaces"]]
        if len(prims)!=len(surf): w.append(f"{len(surf)} surfaces for {len(prims)}")
        mats=j.get("materials",[])
        for q,s in zip(prims,surf):
            nm=mats[q["material"]]["name"] if "material" in q else None; F=j["accessors"][q["indices"]]["count"]//3
            if s["faces"]!=F: w.append(f"{nm}: {s['faces']} faces for {F}")
            if s["of"] and s["agree"]<.8*s["of"] and "air" not in nm and "Fur" not in nm: w.append(f"{nm}: {s['of']-s['agree']} of {s['of']} faces look away from their normals")
            if "TANGENT" in q["attributes"] and not s["tangents"]: w.append(f"{nm}: tangents lost")
            if ("TEXCOORD_1" in q["attributes"])!=s["uv2"]: w.append(f"{nm}: uv2 {s['uv2']}")
            if s["material"] is None: w.append(f"{nm}: no material")
            else:
                want=ents.get(stem,{}).get("wears",{}).get(nm)
                if want and s["material"][1]!=want: w.append(f"{nm}: wears {s['material']} for {want}")
                if not want and not s["material"][2]==nm: w.append(f"{nm}: wears {s['material']}")
        hulls=[x for x in nodes if x.get("name","").startswith("UCX_")]
        cs=[c for c in o["shapes"] if c["is"]=="ConvexPolygonShape3D" and c["under"]!="PhysicalBone3D"]
        if len(hulls)!=len(cs): w.append(f"{len(cs)} collision shapes for {len(hulls)}: {[c['is']+' '+c['under'] for c in o['shapes']][:4]}")
        for h,c in zip(hulls,cs):
            p=g.acc(j["meshes"][h["mesh"]]["primitives"][0]["attributes"]["POSITION"]); 
        if cs and hulls:
            A=np.concatenate([g.acc(j["meshes"][h["mesh"]]["primitives"][0]["attributes"]["POSITION"]) for h in hulls]); d=max(np.abs(A.min(0)-np.min([c["lo"] for c in cs],0)).max(),np.abs(A.max(0)-np.max([c["hi"] for c in cs],0)).max())
            if d>2e-3: w.append(f"collision off by {d:.4f}")
        if joints:
            up={c:i for i,x in enumerate(nodes) for c in x.get("children",[])}
            want={nodes[i]["name"]:(nodes[up[i]]["name"] if i in up and up[i] in joints else "") for i in joints}; have={b[0]:b[1] for b in o["bones"]}
            if want!=have: w.append(f"bones differ: {sorted(set(want.items())^set(have.items()))[:6]}")
            ms,_=G.pose(g,None,0); at={nodes[i]["name"]:ms[i][:3,3] for i in joints}; d=max(np.abs(at[b[0]]-b[2]).max() for b in o["bones"] if b[0] in at)
            if d>1e-3: w.append(f"bones rest off by {d:.4f}")
            shapes=j["meshes"][0].get("extras",{}).get("targetNames",[]) 
            if shapes!=(o["meshes"][0]["shapes"] if o["meshes"] else []): w.append(f"shapes {shapes[:4]} are {o['meshes'][0]['shapes'][:4]}")
        clips={}; gg=G.Glb(f"{P}/art/{f}"); R=gg.j.get("extras",{}).get("relay",{}); kinds=[x[1] for x in o["nodes"]]
        for what,kind,many in (("sockets","BoneAttachment3D",len(R.get("sockets",[]))),("ragdoll","PhysicalBone3D",len(R.get("ragdoll",[]))),("blend_spaces","AnimationTree",len(R.get("blend_spaces",[])))):
            if kinds.count(kind)!=many: w.append(f"{kinds.count(kind)} {kind} for {many} {what}")
        if R.get("root_motion") and not o.get("root_motion","").endswith(":"+R["root_motion"]): w.append(f"root motion {o.get('root_motion')} for {R['root_motion']}")
        for k in j.get("animations",[]):
            long=max(j["accessors"][s["input"]]["max"][0] for s in k["samplers"]); c=o["clips"].get(k["name"])
            if not c: w.append(f"clip {k['name']} is not there: {list(o['clips'])[:5]}"); continue
            if abs(c["long"]-long)>2e-3: w.append(f"clip {k['name']} is {c['long']:.4f} s for {long:.4f}")
            if c["lost"]: w.append(f"clip {k['name']}: tracks of nothing {c['lost'][:3]}")
            ev=len(k.get("extras",{}).get("events",[]))
            if c["calls"]!=ev: w.append(f"clip {k['name']}: {c['calls']} events for {ev}")
            L=any(q["name"]==k["name"]+"-loop" for q in gg.j.get("animations",[])); 
            if L!=bool(c["loop"]): w.append(f"clip {k['name']}: loop {c['loop']} for {L}")
            loop=next((q.get("loop") if isinstance(q,dict) else None for q in ents.get(stem,{}).get("clips",[]) if isinstance(q,dict) and q.get("name",q.get("clip"))==k["name"]),None)
            if loop is not None and bool(loop)!=bool(c["loop"]): w.append(f"clip {k['name']}: loop {c['loop']} for {loop}")
            names=[b[0] for b in o["bones"]]; ix=[[x["name"] for x in nodes].index(b) for b in names]
            for x,at in c["at"].items():
                ms,_=G.pose(g,k,c["long"]*float(x)); d=max(np.abs(ms[i][:3,3]-a).max() for i,a in zip(ix,at))
                if d>3e-3:
                    r=int(np.argmax([np.abs(ms[i][:3,3]-a).max() for i,a in zip(ix,at)])); w.append(f"clip {k['name']} at {x}: {names[r]} off by {d:.4f}")
        for c in o["clips"]:
            if c not in [k["name"] for k in j.get("animations",[])] : w.append(f"a clip {c} nobody made")
        if w: say(f"{n}/{f}:\n   "+"\n   ".join(w[:14]))
print(n_f,"files,",bad,"wrong"); sys.exit(bool(bad))

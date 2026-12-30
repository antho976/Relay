"""python3 inblender.py <folder> ue <told.jsonl> <recipes ..>: every .glb and .abc of exports.py's folder read by Blender (pip install bpy) and held against the file's own
numbers (glb.py): what is there by its name, where it stands, its bones, clips, how it moves. A line of JSON a file; `wrong` is what is not as the file has it."""
import sys, os, json, tempfile, traceback, math
sys.path.insert(0,os.path.dirname(os.path.realpath(__file__)))
import numpy as np, glb as G
import bpy
from mathutils import Vector
top,kind,res=sys.argv[1:4]
def caught(f):
    sys.stdout.flush(); sys.stderr.flush(); a,b=os.dup(1),os.dup(2); t=tempfile.TemporaryFile(); os.dup2(t.fileno(),1); os.dup2(t.fileno(),2); e=None
    try: f()
    except Exception as x: e=traceback.format_exc()[-700:]
    finally:
        sys.stdout.flush(); sys.stderr.flush(); os.dup2(a,1); os.dup2(b,2); os.close(a); os.close(b)
    t.seek(0); return t.read().decode(errors="replace"),e
def up(v): return [v[0],-v[2],v[1]]            # file (Y up) to Blender (Z up)
def bounds(objs):
    dg=bpy.context.evaluated_depsgraph_get(); lo=np.full(3,1e30); hi=-lo; s=np.zeros(3); n=0
    for o in objs:
        e=o.evaluated_get(dg); m=e.to_mesh(); x=np.empty(len(m.vertices)*3); m.vertices.foreach_get("co",x); x=x.reshape(-1,3)
        if len(x):
            w=np.array(e.matrix_world); x=x@w[:3,:3].T+w[:3,3]
            lo=np.minimum(lo,x.min(0)); hi=np.maximum(hi,x.max(0))
        e.to_mesh_clear()
    return lo,hi
def far(a,b,c,d): return float(max(np.abs(np.array(a)-c).max(),np.abs(np.array(b)-d).max()))
def flip(lo,hi): return np.array([lo[0],-hi[2],lo[1]]),np.array([hi[0],-lo[2],hi[1]])
def one(p):
    r={"file":os.path.relpath(p,top)}; bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.fps=30
    if p.endswith(".abc"):
        said,e=caught(lambda:bpy.ops.wm.alembic_import(filepath=p)); r["said"]=[l for l in said.splitlines() if l.strip()]; r["wrong"]=[e] if e else []
        obs=[o for o in bpy.context.scene.objects]; r["types"]=[(o.type,o.name) for o in obs]
        lo=np.full(3,1e30); hi=-lo; n=0; c=0; attrs=set(); rad=[]
        for o in obs:
            if o.type in("CURVES","CURVE"):
                d=o.data
                if o.type=="CURVES":
                    x=np.empty(len(d.points)*3); d.attributes["position"].data.foreach_get("vector",x); x=x.reshape(-1,3); attrs|={a.name for a in d.attributes}; c+=len(d.curves); n+=len(x)
                    if "radius" in d.attributes: q=np.empty(len(d.points)); d.attributes["radius"].data.foreach_get("value",q); rad+=[float(q.min()),float(q.max())]
                else: x=np.array([q.co[:3] for s in d.splines for q in (s.points if len(s.points) else s.bezier_points)]); c+=len(d.splines); n+=len(x)
                w=np.array(o.matrix_world); x=x@w[:3,:3].T+w[:3,3]; lo=np.minimum(lo,x.min(0)); hi=np.maximum(hi,x.max(0))
        r.update(curves=c,points=n,lo=lo.tolist(),hi=hi.tolist(),attrs=sorted(attrs),radius=rad)
        return r
    g=G.Glb(p); j=g.j; wrong=[]
    said,e=caught(lambda:bpy.ops.import_scene.gltf(filepath=p)); r["said"]=[l for l in said.splitlines() if l.strip()]
    if e: r["wrong"]=[e]; return r
    obs=list(bpy.context.scene.objects); names={o.name for o in obs}
    nodes=j["nodes"]; joints={x for s in j.get("skins",[]) for x in s["joints"]}
    for n in nodes:
        if nodes.index(n) not in joints and n.get("name") not in names: wrong.append(f"node {n.get('name')} is not there: {sorted(names)[:6]}")
    seen=[o for o in obs if o.type=="MESH" and not o.name.startswith("UCX_") and not o.name.endswith("-convcolonly") and o.name!="Icosphere" ]
    arms=[o for o in obs if o.type=="ARMATURE"]
    if joints:
        have={b.name for a in arms for b in a.data.bones}; want={nodes[x]["name"] for x in joints}
        if have!=want: wrong.append(f"bones: {sorted(have^want)[:8]}")
        for x in joints:
            for c in nodes[x].get("children",[]):
                b=arms[0].data.bones.get(nodes[c]["name"])
                if c in joints and b and (not b.parent or b.parent.name!=nodes[x]["name"]): wrong.append(f"{b.name} hangs on {b.parent and b.parent.name}")
    for a in arms: a.data.pose_position="REST"
    for o in seen:                             # and its shapes at rest: a clip's first frame may have some of them on
        if o.data.shape_keys: o.show_only_shape_key=True; o.active_shape_key_index=0
    bpy.context.view_layer.update()
    if any("mesh" in n for n in nodes):
        lo,hi=flip(*G.shown(g)[:2]); a,b=bounds(seen); r["size"]=[round(float(x),4) for x in b-a]; r["low"]=round(float(a[2]),4)
        d=far(a,b,lo,hi); r["off"]=round(d,6)
        if d>1e-3: wrong.append(f"stands off by {d:.4f} m: {a}{b} for {lo}{hi}")
    # names of materials, and what each has
    want=[m.get("name") for m in j.get("materials",[])]; have={m.name for o in seen for m in o.data.materials if m}
    used={want[q["material"]] for n in nodes if "mesh" in n and not n.get("name","").startswith("UCX_") for q in j["meshes"][n["mesh"]]["primitives"] if "material" in q}
    if used!=have: wrong.append(f"materials: {sorted(used^have)[:8]}")
    r["materials"]={}
    for m in bpy.data.materials:
        if m.name not in have or not m.use_nodes: continue
        b=[n for n in m.node_tree.nodes if n.type=="BSDF_PRINCIPLED"]
        if not b: continue
        b=b[0]; r["materials"][m.name]={s.name:("link" if s.is_linked else ([round(x,3) for x in s.default_value] if hasattr(s.default_value,"__len__") else round(s.default_value,3))) for s in b.inputs if s.name in("Base Color","Metallic","Roughness","IOR","Alpha","Normal","Transmission Weight","Coat Weight","Sheen Weight","Emission Color","Emission Strength")}
    ims=[i for i in bpy.data.images if i.type=="IMAGE"]; r["images"]=[(i.name,list(i.size),i.colorspace_settings.name) for i in ims]
    for i in ims:
        if not i.size[0]: wrong.append(f"image {i.name} is empty")
    for o in seen:
        d=o.data; r.setdefault("meshes",[]).append([o.name,len(d.polygons),[u.name for u in d.uv_layers],[(c.name,c.domain,c.data_type) for c in d.color_attributes],[k.name for k in d.shape_keys.key_blocks] if d.shape_keys else []])
        bad=d.validate(verbose=False)
        if bad: wrong.append(f"{o.name}: Blender had to mend the mesh")
    # clips
    an=j.get("animations",[]); acts={a.name:a for a in bpy.data.actions}; r["clips"]={}; F0={}
    if arms and an:
        a=arms[0]; a.data.pose_position="POSE"
        for k in an:
            cand=[x for x in bpy.data.actions if x.name==k["name"] or x.name.startswith(k["name"]+"_")]
            if not cand: wrong.append(f"clip {k['name']} is not there: {sorted(acts)[:6]}"); continue
            long=max(j["accessors"][s["input"]]["max"][0] for s in k["samplers"]); f0,f1=cand[0].frame_range; got=(f1-f0)/30.; F0[k["name"]]=f0
            r["clips"][k["name"]]=[round(long,4),round(got,4)]
            if abs(got-long)>1e-3: wrong.append(f"clip {k['name']} is {got:.4f} s for {long:.4f}")
        look=an if len(an)<5 else [an[0],an[len(an)//2],an[-1]]
        for k in look:
            act=[x for x in bpy.data.actions if x.name==k["name"] or x.name.startswith(k["name"]+"_")]
            for q in a.pose.bones: q.matrix_basis.identity()
            for ad,kind_ in [(a.animation_data,"OBJECT")]+[(o.data.shape_keys.animation_data,"KEY") for o in seen if o.data.shape_keys and o.data.shape_keys.animation_data]:
                if not ad: continue
                for tr in ad.nla_tracks: tr.mute=True
                ad.action=None
                for x in act:
                    sl=[q for q in x.slots if q.target_id_type==kind_]
                    if sl: ad.action=x; ad.action_slot=sl[0]; break
            long=max(j["accessors"][s["input"]]["max"][0] for s in k["samplers"])
            for x in (0.,.37,.8):
                t=round(long*x*30)/30.; fr=t*30; bpy.context.scene.frame_set(int(round(fr))); bpy.context.view_layer.update()
                lo,hi=flip(*G.shown(g,k,t)[:2]); p0,p1=bounds(seen) if seen else (lo,hi); d=far(p0,p1,lo,hi); r["moves_off"]=max(r.get("moves_off",0),round(d,5))
                if d>4e-3: wrong.append(f"{k['name']} at {t:.2f} s is off by {d:.4f} m")
    r["wrong"]=wrong
    return r
with open(res,"w") as f:
    for n in sys.argv[4:]:
        d=f"{top}/{n}/{kind}"
        if not os.path.isdir(d): continue
        for x in sorted(os.listdir(d)):
            if x.endswith((".glb",".abc")):
                try: r=one(f"{d}/{x}")
                except Exception as e: r={"file":f"{n}/{kind}/{x}","said":[],"wrong":["script: "+traceback.format_exc()[-900:]]}
                f.write(json.dumps(r)+"\n"); f.flush()

bad=[r for r in map(json.loads,open(res)) if r["wrong"]]
for r in bad: print(r["file"],*r["wrong"][:4],sep="\n   ")
print(sum(1 for _ in open(res)),"files,",len(bad),"wrong"); sys.stdout.flush(); os._exit(bool(bad))

"""An independent small reader of .glb (numpy only): what the file itself says, for the other programs' readings to be held against."""
import json, struct, numpy as np
CT={5120:np.int8,5121:np.uint8,5122:np.int16,5123:np.uint16,5125:np.uint32,5126:np.float32}; NC={"SCALAR":1,"VEC2":2,"VEC3":3,"VEC4":4,"MAT4":16}
class Glb:
    def __init__(s,path):
        b=open(path,"rb").read(); n=struct.unpack_from("<I",b,12)[0]; s.j=json.loads(b[20:20+n]); s.b=b[28+n:]
    def acc(s,i):
        a=s.j["accessors"][i]; k=NC[a["type"]]; t=CT[a["componentType"]]
        if "bufferView" not in a: x=np.zeros((a["count"],k),t)
        else:
            v=s.j["bufferViews"][a["bufferView"]]; at=v.get("byteOffset",0)+a.get("byteOffset",0); st=v.get("byteStride")
            if st: x=np.stack([np.frombuffer(s.b,t,k,at+st*q) for q in range(a["count"])])
            else: x=np.frombuffer(s.b,t,a["count"]*k,at).reshape(-1,k)
        x=x.copy()
        if "sparse" in a:
            q=a["sparse"]; v=s.j["bufferViews"][q["indices"]["bufferView"]]; ix=np.frombuffer(s.b,CT[q["indices"]["componentType"]],q["count"],v.get("byteOffset",0)+q["indices"].get("byteOffset",0))
            v=s.j["bufferViews"][q["values"]["bufferView"]]; x[ix]=np.frombuffer(s.b,t,q["count"]*k,v.get("byteOffset",0)+q["values"].get("byteOffset",0)).reshape(-1,k)
        return x/np.iinfo(t).max if a.get("normalized") else x
def qm(q):
    x,y,z,w=q; return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
def slerp(a,b,x):
    d=float(np.dot(a,b))
    if d<0: b=-b; d=-d
    if d>.99999: q=a+(b-a)*x
    else: t=np.arccos(min(1,d)); q=(np.sin((1-x)*t)*a+np.sin(x*t)*b)/np.sin(t)
    return q/np.linalg.norm(q)
def pose(g,anim,t):
    """World matrices of all nodes at t of a clip (None: as they stand)."""
    ns=g.j["nodes"]; tr=[[np.array(n.get("translation",[0,0,0.]),float),np.array(n.get("rotation",[0,0,0,1.]),float),np.array(n.get("scale",[1,1,1.]),float)] for n in ns]; w=None
    if anim is not None:
        for c in anim["channels"]:
            s=anim["samplers"][c["sampler"]]; ti=g.acc(s["input"])[:,0]; o=g.acc(s["output"]); p=c["target"]["path"]
            if p=="weights": o=o.reshape(len(ti),-1)
            k=int(np.searchsorted(ti,t,side="right"))-1; k=max(0,min(k,len(ti)-1)); e=min(k+1,len(ti)-1); x=0 if e==k else min(1,max(0,(t-ti[k])/(ti[e]-ti[k])))
            v=slerp(o[k].astype(float),o[e].astype(float),x) if p=="rotation" else o[k]*(1-x)+o[e]*x
            if p=="weights": w=v
            else: tr[c["target"]["node"]][{"translation":0,"rotation":1,"scale":2}[p]]=v
    up={}; 
    for i,n in enumerate(ns):
        for c in n.get("children",[]): up[c]=i
    m={}
    def of(i):
        if i in m: return m[i]
        x=np.eye(4)
        if "matrix" in ns[i]: x=np.array(ns[i]["matrix"],float).reshape(4,4).T
        else: x[:3,:3]=qm(tr[i][1])*tr[i][2]; x[:3,3]=tr[i][0]
        m[i]=of(up[i])@x if i in up else x
        return m[i]
    return [of(i) for i in range(len(ns))],w
def shown(g,anim=None,t=0.):
    """Bounds and mean of all that is seen at t, in the file's own space (Y up)."""
    ms,w=pose(g,anim,t); pts=[]
    for i,n in enumerate(g.j["nodes"]):
        if "mesh" not in n or (n.get("name","").startswith("UCX_") or n.get("name","").endswith("-convcolonly")): continue
        for p in g.j["meshes"][n["mesh"]]["primitives"]:
            x=g.acc(p["attributes"]["POSITION"]).astype(float); use=np.unique(g.acc(p["indices"])[:,0]) if "indices" in p else np.arange(len(x))
            ww=w if w is not None else g.j["meshes"][n["mesh"]].get("weights")
            for k,tg in enumerate(p.get("targets",[])):
                if ww is not None and abs(ww[k])>1e-9: x=x+g.acc(tg["POSITION"])*ww[k]
            x=x[use]
            if "skin" in n:
                s=g.j["skins"][n["skin"]]; ib=g.acc(s["inverseBindMatrices"]).reshape(-1,4,4).transpose(0,2,1).astype(float); J=np.stack([ms[j]@ib[k] for k,j in enumerate(s["joints"])])
                o=np.zeros((len(x),3)); h=np.c_[x,np.ones(len(x))]
                for q in (0,1):
                    if f"JOINTS_{q}" not in p["attributes"]: continue
                    jj=g.acc(p["attributes"][f"JOINTS_{q}"])[use].astype(int); wt=g.acc(p["attributes"][f"WEIGHTS_{q}"])[use].astype(float)
                    for c in range(4): o+=wt[:,c:c+1]*np.einsum("nij,nj->ni",J[jj[:,c]],h)[:,:3]
                x=o
            else: x=(np.c_[x,np.ones(len(x))]@ms[i].T)[:,:3]
            pts.append(x)
    x=np.concatenate(pts) if pts else np.zeros((1,3))
    return x.min(0),x.max(0),x.mean(0)

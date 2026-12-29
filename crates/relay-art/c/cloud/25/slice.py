import json,struct,numpy as np,sys
def load(fn):
    d=open(fn,'rb').read(); n=struct.unpack('<I',d[12:16])[0]; j=json.loads(d[20:20+n]); b=d[28+n:]
    T=[]
    mats=[m['name'] for m in j['materials']]
    for p in j['meshes'][0]['primitives']:
        if mats[p['material']] in('Hair','Mouth','Teeth','Eye'): continue
        def acc(i):
            a=j['accessors'][i]; v=j['bufferViews'][a['bufferView']]
            t={5126:'f4',5125:'u4',5123:'u2'}[a['componentType']]; k={'VEC3':3,'SCALAR':1}[a['type']]
            o=v.get('byteOffset',0)+a.get('byteOffset',0); s=v.get('byteStride',0) or int(t[1])*k
            r=np.ndarray((a['count'],k),'<'+t,b,o,(s,int(t[1])))
            return r
        P=acc(p['attributes']['POSITION']).astype(float); I=acc(p['indices']).ravel().astype(int).reshape(-1,3)
        T.append(P[I])
    T=np.concatenate(T); return np.stack([T[...,0],-T[...,2],T[...,1]],-1)
T=load('/home/user/day/bare.glb')
print('bbox',T.reshape(-1,3).min(0),T.reshape(-1,3).max(0),file=sys.stderr)
def hull(P):
    P=sorted(map(tuple,P)); 
    def half(P):
        h=[]
        for p in P:
            while len(h)>1 and (h[-1][0]-h[-2][0])*(p[1]-h[-2][1])-(h[-1][1]-h[-2][1])*(p[0]-h[-2][0])<=0: h.pop()
            h.append(p)
        return h
    a,b=half(P),half(P[::-1]); return np.array(a[:-1]+b[:-1])
def ring(c,n,keep=lambda p:np.ones(len(p),bool),off=.004,m=48):
    """outermost line round the body where a plane cuts it; closed, first point on +v; axes u,v in the plane"""
    c=np.array(c,float); n=np.array(n,float); n/=np.linalg.norm(n)
    u=np.array([1,0,0.]) if abs(n[0])<.9 else np.array([0,1.,0]); v=np.cross(n,u); v/=np.linalg.norm(v)
    if v[2]<0: v=-v
    s=(T-c)@n; pts=[]
    for a,b in((0,1),(1,2),(2,0)):
        k=(s[:,a]*s[:,b])<0; t=s[k,a]/(s[k,a]-s[k,b]); pts.append(T[k,a]+(T[k,b]-T[k,a])*t[:,None])
    P=np.concatenate(pts); P=P[keep(P)]
    Q=np.stack([(P-c)@u,(P-c)@v],1); H=hull(Q)
    H=np.concatenate([H,H[:1]])
    out=[]
    for i in range(m):
        t=2*np.pi*i/m; d=np.array([np.sin(t),np.cos(t)]); best=0
        for a,b in zip(H[:-1],H[1:]):
            M=np.array([d,a-b]).T
            if abs(np.linalg.det(M))<1e-12: continue
            r,w=np.linalg.solve(M,a)
            if r>0 and -1e-6<=w<=1+1e-6: best=max(best,r)
        out.append(c+(u*d[0]+v*d[1])*(best+off))
    return np.array(out)
def show(name,P): print(f"{name} = [" + ", ".join("(%.3f, %.3f, %.3f)"%tuple(p+0.) for p in P) + "]")
tor=lambda p:p[:,2]>.75
g=ring((0,-.15,1.35),(0,1,0),tor); show('GIRTH',g)
h=ring((0,.48,1.40),(0,1,0),tor,off=.006); show('HIP',np.concatenate([h[33:],h[:16]]))
z=ring((0,0,1.17),(0,0,1),lambda p:(p[:,1]>-.45),off=.006,m=72)
show('BREECH',[p for p in np.roll(z,-0,0)] if 0 else z)
b=ring((.0013,.35,1.35),(1,0,0),lambda p:(p[:,1]>-.3)&(p[:,1]<.95)&(p[:,2]>1.0),off=.005,m=96); show('BACK',b)
t=ring((0,-.05,1.30),(0,0,1),lambda p:(p[:,1]>-.95),off=.012,m=96); show('TRACE',t)
nn=np.array([0,-.62,.78])
show('COLLAR',ring((0,-.80,1.60),nn,lambda p:(p[:,1]>-1.25)&(p[:,1]<-.2)&(p[:,2]>1.05),off=.045))
ax=np.array([0,-1.80+1.36,1.60-2.18]); ax/=np.linalg.norm(ax); hd=lambda p:p[:,1]<-1.2
H0=np.array([0,-1.42,2.10])
show('BROW',ring(H0+ax*.07,ax,lambda p:hd(p)&(p[:,2]<2.24),off=.006))
show('NOSE',ring(H0+ax*.44,ax,hd,off=.006,m=36))
side=np.array([0,ax[2],-ax[1]])
show('CHEEK',ring(H0+ax*.25-0*side,np.cross(ax,[1,0,0]),hd,off=.006,m=72))

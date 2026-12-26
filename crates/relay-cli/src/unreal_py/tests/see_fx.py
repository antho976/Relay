# Draws an effect as Niagara would, with no engine: python3 see_fx.py <export folder> <effect> out.png 460 "[[from],[to],fov]" 1,1.5,2.2 [wall y] ["[place]"]
# (metres as in the recipe, seconds after it began). It takes the lines art_fx.py gives the emitters and the code of the looks in art_fx_looks.py as they
# are, has clang++ make a program of them and plays that: two seconds from an edit to a picture. What it is good for is the shape, the colour
# and the way of what burns. Lamps are only near what the game makes of them, and decals and ribbons are not drawn. DAY=1 is a light sky, COLS=4 how many in a
# row, SKIP=Pall,Dust leaves emitters out. It wants clang++, numpy and PIL, and is no test: nothing runs it but who wants to look.
import sys,os,subprocess,json,re,types,time,tempfile
from PIL import Image
import numpy as np
H=os.path.dirname(os.path.abspath(__file__)); hold=tempfile.TemporaryDirectory(prefix="see-fx-"); W=hold.name; os.makedirs(W+"/f",exist_ok=True)
ex,eff,out,px,cam,times=sys.argv[1:7]; wall=float(sys.argv[7]) if len(sys.argv)>7 else 1e9; at=json.loads(sys.argv[8]) if len(sys.argv)>8 else [0,0,0]; px=int(px); cam=json.loads(cam); times=[float(x) for x in times.split(",")]
T=os.path.join(H,"run_fx.py")
src=open(T).read(); src=src[:src.index("# No engine compiles them")]
argv=sys.argv; sys.argv=[T,W+"/f"]; g={"__file__":T,"__name__":"x"}; exec(compile(src,T,"exec"),g)
f=[e for e in json.load(open(ex+"/manifest.json"))["effects"] if e["effect"]==eff][0]; pics=dict(f["pictures"])
f.update(json.loads(os.environ.get("FACTS","{}")))
f["pictures"]=dict((k,os.path.join(os.path.abspath(ex),v)) for k,v in pics.items())
SH={}
def glb(n):
    b=open(os.path.join(ex,n+".glb"),"rb").read(); l=int.from_bytes(b[12:16],"little"); j=json.loads(b[20:20+l]); B=b[20+l+8:]; P=[];T=[]
    def acc(i):
        c=j["accessors"][i]; v=j["bufferViews"][c["bufferView"]]; k={"SCALAR":1,"VEC3":3}[c["type"]]; t={5126:"f4",5125:"u4",5123:"u2",5121:"u1"}[c["componentType"]]; st=v.get("byteStride") or 0
        o=v.get("byteOffset",0)+c.get("byteOffset",0); sz=np.dtype(t).itemsize*k
        return np.frombuffer(B,t,c["count"]*k,o).reshape(-1,k) if st in(0,sz) else np.lib.stride_tricks.as_strided(np.frombuffer(B,"u1",offset=o),(c["count"],sz),(st,1)).copy().view(t).reshape(-1,k)
    off=0
    for m in j["meshes"][:1]:
        for p in m["primitives"]:
            q=acc(p["attributes"]["POSITION"]); ix=acc(p["indices"]).reshape(-1,3).astype(int)+off; off+=len(q); P.append(q); T.append(ix)
    P=np.concatenate(P)*100; P=np.stack([P[:,0],P[:,2],P[:,1]],1); T=np.concatenate(T); return P[T].astype(np.float32)   # y up, metres -> game: x, y(front is +), z
f["bursts"]=[n for n in f.get("bursts") or [] if os.path.exists(os.path.join(ex,n+".glb"))]
for n in f["bursts"]:
    t=g["Thing"]("/Game/A/"+n,"StaticMesh"); SH[n]=glb(n); lo,hi=SH[n].min((0,1)),SH[n].max((0,1)); v=types.SimpleNamespace(x=float(hi[0]-lo[0])/2,y=float(hi[1]-lo[1])/2,z=float(hi[2]-lo[2])/2)
    t.get_bounds=lambda v=v: types.SimpleNamespace(box_extent=v); t.have["static_materials"]=[]; g["world"]["/Game/A/"+n]=t
a=g["run"]([f]); bad={k:v for k,v in a.items() if k in("failed","wrong") and v}; bad and print(bad)
def hl(r): return {"NiagaraFloat":"float","NiagaraInt32":"int","Vector2f":"float2","Vector2D":"float2","Vector3f":"float3","Vector":"float3","NiagaraPosition":"float3","LinearColor":"float4","Vector4f":"float4","Vector4":"float4","Quat4f":"float4","Quat":"float4"}[r.rsplit(".",1)[-1]]
S=[s for s in g["world"].values() if s.cls=="NiagaraSystem"][0]
z=lambda x: re.sub(r"\b(Particles|Emitter|User|Engine)((?:\.(?:Owner|[A-Z]\w*))+)",lambda m:m.group(0).replace(".","_"),x)
z1=lambda x: re.sub(r"\)\.xxx\b",")*float3(1,1,1)",z(x))
o=open(W+"/a.cpp","w"); w=lambda *x: print(*x,file=o)
w('#include "%s/see_fx.h"\nnamespace H{'%H)
tex={}
def texfile(p):
    if p not in tex:
        i=Image.open(p).convert("RGBA"); fl=W+"/t%d.raw"%len(tex); i.tobytes and open(fl,"wb").write(i.tobytes()); tex[p]=(len(tex),i.width,i.height,fl)
    return tex[p][0]
ty={"UV":"float2","Core":"float4","Main":"float4","Edge":"float4","More":"float4","Coals":"float4","P":"float3","Eye":"float3","N":"float3","Normal":"float3","Hit":"float4","Lean":"float4","Paint":"float4"}
TX=["Flow","Film","Way","Skin","Cells","Threads","Bolts","Signs","Wisps","Puffs","Sides","Shapes"]
mats={}; fns=[]
def mat(path):
    path=path.split(".")[0]
    if path in mats: return mats[path]
    m=g["world"][path]; own=m.have if m.cls!="Material" else {}; look=m
    while look.cls!="Material": look=look.have["parent"]
    name=re.sub(r"\W","_",path.split("/")[-1]); mats[path]=name; n0=look.path.split("/")[-1]; on=g_looks[n0[5:]][0]
    use={}
    for k in g_looks[n0[5:]][1]:
        t=own.get(k); 
        if t is None:
            v=pics.get(k); t=None if v is None else types.SimpleNamespace(path=None,f=f["pictures"][k])
        p=t.f if hasattr(t,"f") else next((q for q in f["pictures"].values() if os.path.basename(q)[:-4]==t.path.split("/")[-1]),None)
        use[k]=texfile(p) if p else -1
    for part in (0,1):
        for e in look.nodes:
            if "code" not in e.have: continue
            d=str(e.have.get("description")); 
            if (part==0)!=(d==n0) or part==1 and d not in("Burns","Glows"): continue
            pins=[x.have["input_name"] for x in e.have["inputs"]]; many=str(e.have["output_type"])[-1]
            ps=[]
            for x in pins: ps.append("const Texture2D&%s,SamplerState %sSampler"%(x,x) if x in TX else "%s %s"%(ty.get(x,"float"),x))
            fns.append("%s %s_%d(%s){\n%s\n}"%("float"+many if many!="1" else "float",name,part,",".join(ps),re.sub(r"\)\.(xxxx|xxx|xx)\b",lambda m:")*mk%d(1)"%len(m.group(1)),re.sub(r"\[(loop|unroll)\]","",e.have["code"]))))
            args=",".join(("TEX[%d],{}"%use[x] if use.get(x,-1)>=0 else "TEX[0],{}") if x in TX else {"UV":"q.UV","Behind":"q.Behind","Ahead":"q.Ahead","Clock":"Engine_Time","Coals":"first","Paint":"q.Main"}.get(x,"q."+x) for x in pins)
            fns.append("static %s call_%s_%d(const Q&q,float4 first){return %s_%d(%s);}"%("float4" if part==0 else "float3",name,part,name,part,args))
    mats[path]=(name,on)
    return mats[path]
looks={"hashlib":__import__("hashlib"),"unreal":g["unreal"]}; exec(compile(open(os.path.dirname(os.path.dirname(T))+"/art_fx_looks.py").read(),"l","exec"),looks); g_looks=looks["FX_LOOKS"]
ty_u={u["name"]:(hl(u["type"]["classStructOrEnum"]["refPath"]),u["defaultValue"]["value"]) for u in S.user}
w("static float Engine_Time=0,Engine_DeltaTime=1/60.f;static float3 Engine_Owner_Position=mk3(%g,%g,%g),Engine_Owner_Velocity=0,Engine_Owner_Scale=mk3(1),Engine_Owner_SystemXAxis=mk3(1,0,0),Engine_Owner_SystemYAxis=mk3(0,1,0),Engine_Owner_SystemZAxis=mk3(0,0,1);"%(at[0]*100,-at[1]*100,at[2]*100))
for n,(t,v) in ty_u.items():
    v=list(v.values()); w("static %s %s=%s;"%(t,z(n),"mk%s(%s)"%(t[-1],",".join("%gf"%x if "." in "%g"%x else "%g"%x for x in v)) if t!="float" else v[0]))
w("struct Q{float4 Main,Core,Edge,More,Hit,Lean;float2 UV;float3 P,Eye;float Behind,Ahead;};static Texture2D TEX[16];")
body=[]; loop=[]
for i,(name,e) in enumerate(S.emitters.items()):
    own={}
    for c,t in g["called"]:
        if c=="AddSetParametersModule" and S.path+"." in t:
            a=json.loads(t)
            if a["moduleLocationRef"]["emitterName"]==name:
                for q in a["parameters"]: own[q["variable"]["name"]]=hl(q["variable"]["type"]["classStructOrEnum"]["refPath"])
    for k,v in {"Particles.Age":"float","Particles.NormalizedAge":"float","Particles.Velocity":"float3","Particles.Position":"float3","Particles.Lifetime":"float","Particles.UniqueID":"int","Particles.Color":"float4","Particles.SpriteSize":"float2","Particles.SpriteRotation":"float","Particles.LightRadius":"float","Particles.SpriteAlignment":"float3","Particles.SpriteFacing":"float3","Particles.DynamicMaterialParameter":"float4","Particles.DynamicMaterialParameter1":"float4","Particles.DynamicMaterialParameter2":"float4","Particles.DynamicMaterialParameter3":"float4","Particles.LightExponent":"float","Particles.Scale":"float3","Particles.MeshOrientation":"float4"}.items(): own.setdefault(k,v)
    S_={"EmitterSpawnScript":[],"EmitterUpdateScript":[],"ParticleSpawnScript":[],"ParticleUpdateScript":[]}; many=0; rate=0
    for k,v in e["in"].items():
        sc,mod,what=k.split("/"); val=v.get("value") or {}
        if "hlslExpression" in val: S_[sc].append("%s=%s;"%(z(what),z1(val["hlslExpression"])))
        elif what=="Spawn Count": many=list(val.values())[0]
        elif what=="SpawnRate": rate=list(val.values())[0]
    w("struct E%d{%s int Emitter_ExecutionState=0;float Emitter_Age=0;"%(i,"".join("%s %s=0;"%(t,z(n)) for n,t in own.items() if n.startswith("Emitter")).replace("float4 ","float4 ")))
    w(" struct Pt{%s};std::vector<Pt>p;int next=0;float owed=0;"%"".join("%s %s=0;"%(t,z(n)) for n,t in own.items() if n.startswith("Particles")))
    R="".join("auto&%s=q.%s;"%(z(n),z(n)) for n in own if n.startswith("Particles"))
    w(" void begin(){%s}\n void tick(float dt,bool first){Emitter_Age+=dt;%s\n  int n=first?%d:0;owed+=%g*dt;while(owed>=1){owed-=1;n++;}\n  for(size_t k=0;k<p.size();){auto&q=p[k];q.Particles_Age+=dt;q.Particles_NormalizedAge=q.Particles_Age/q.Particles_Lifetime;if(q.Particles_Age>q.Particles_Lifetime)p.erase(p.begin()+k);else k++;}\n  size_t had=p.size();for(int k=0;k<n;k++){Pt q;q.Particles_UniqueID=next++;q.Particles_Lifetime=5;q.Particles_Color=mk4(1);q.Particles_Position=Engine_Owner_Position;{%s %s}p.push_back(q);}\n  for(auto&q:p){%s %s}}};static E%d e%d;"%(" ".join(S_["EmitterSpawnScript"])," ".join(S_["EmitterUpdateScript"]),many,rate,R," ".join(S_["ParticleSpawnScript"]),R," ".join(S_["ParticleUpdateScript"]),i,i))
    r=e["renderers"][0]; kind=r["kind"]; body.append((i,name,kind,r))
    loop.append("e%d.tick(dt,k==0);"%i)
skip=set((os.environ.get("SKIP") or "-").split(",")); calls=[]
lights=["for(auto&q:e%d.p){float3 d=q.Particles_Position-at;float r=q.Particles_LightRadius,l=length(d);if(l<r){float s=1-l*l/(r*r);sum+=max(q.Particles_Color.xyz,0.f)*.318f*powf(s,%g)*(way?%s:.35f);}}"%(i,float(r.get("DefaultExponent",8)),"1.f" if n=="Fill" else "saturate(dot(d/max(l,1.f),N))") for i,n,k,r in body if k=="Light"]
draws=[]
for i,n,k,r in body:
    if k=="Mesh" and n not in skip:
        me=r["Meshes"][0]["Mesh"]["refPath"].split(".")[-1]
        if me=="Sphere":
            if "LUMP" not in mats:
                m=g["world"]["/Game/Relay/M_FX_Lump"]; mats["LUMP"]=1; uf=texfile(f["pictures"]["Flow"])
                for e in m.nodes:
                    if "code" not in e.have: continue
                    pins=[x.have["input_name"] for x in e.have["inputs"]]; many=str(e.have["output_type"])[-1]; d=str(e.have["description"]).replace("M_FX_","Skin")
                    fns.append("static float%s L_%s(%s){\n%s\n}\n#undef ON"%(many,d,",".join("const Texture2D&%s,SamplerState %sSampler"%(x,x) if x=="Flow" else "%s %s"%({"P":"float3","N":"float3","Paint":"float3","Coals":"float4"}.get(x,"float"),x) for x in pins),e.have["code"].replace("[loop]","")))
                    fns.append("//PINS %s %s"%(d,pins)); mats[d]=pins
                w("static const int UF=%d;"%uf)
            C=lambda d,**k: "L_%s(%s)"%(d,",".join("TEX[UF],{}" if x=="Flow" else k[x] for x in mats[d]))
            draws.insert(0,"for(auto&t:e%d.p){float4 D=t.Particles_DynamicMaterialParameter;float R=D.x;if(R<.02f)continue;float3 o=t.Particles_Position,c=o-cam;float d=dot(c,VF);if(d<5)continue;float x=(dot(c,VR)/d/fo*.5f+.5f)*NN,y=(.5f-dot(c,VU)/d/fo*.5f)*NN,e=1.3f*R/d/fo*.5f*NN+1;for(int Y=std::max(0,(int)(y-e));Y<std::min(NN,(int)(y+e)+1);Y++)for(int X_=std::max(0,(int)(x-e));X_<std::min(NN,(int)(x+e)+1);X_++){float3 r=normalize(VF+VR*(((X_+.5f)/NN*2-1)*fo)-VU*(((Y+.5f)/NN*2-1)*fo));float m=dot(c,r),h=1.25f*R,q=m*m-dot(c,c)+h*h;if(q<0){if(e<2.2f)q=0;else continue;}float s=sqrtf(q);int j=Y*NN+X_;for(int k=0;k<=16;k++){float a=m-s+2*s*k/16;float3 p=r*a-c;if(length(p)>length(%s+p)&&!(e<2.2f&&k==8))continue;if(a*dot(r,VF)>Z[j])break;float3 N=%s;float4 K=%s;Z[j]=a*dot(r,VF);IM[j]=mk4(K.w*(shine(o+p,N,true)+mk3(.02f,.03f,.045f))+%s,0);break;}}}"%(i,C("Lump",P="p",Size="R",Luck="D.y"),C("Faces",P="p",Luck="D.y"),C("SkinLump",P="p",N="N",Clock="Engine_Time",Paint="t.Particles_Color.xyz",Lot="D.y",Hot="D.z",Ash="D.w"),C("Glows",Coals="K",Paint="t.Particles_Color.xyz")))
        else:
            fl=W+"/m%d.raw"%i; SH[me].tofile(fl); nt=len(SH[me])
            draws.insert(0,"{static std::vector<float>v(%d);FILE*h=fopen(\"%s\",\"rb\");if(fread(v.data(),4,v.size(),h));fclose(h);for(auto&t:e%d.p){float4 Q=t.Particles_MeshOrientation;if(dot(Q,Q)<.1f)Q=mk4(0,0,0,1);for(int k=0;k<%d;k++){float3 p[3];float X[3],Y[3],D[3];bool ok=true;for(int c=0;c<3;c++){float3 a=mk3(v[k*9+c*3],v[k*9+c*3+1],v[k*9+c*3+2]);float3 u=Q.xyz;a=a+2*cross(u,cross(u,a)+Q.w*a);p[c]=t.Particles_Position+a;float3 b=p[c]-cam;D[c]=dot(b,VF);if(D[c]<5)ok=false;X[c]=(dot(b,VR)/D[c]/fo*.5f+.5f)*NN;Y[c]=(.5f-dot(b,VU)/D[c]/fo*.5f)*NN;}if(!ok)continue;float A=(X[1]-X[0])*(Y[2]-Y[0])-(X[2]-X[0])*(Y[1]-Y[0]);if(fabsf(A)<1e-6f)continue;float3 N=normalize(cross(p[2]-p[0],p[1]-p[0]));if(dot(N,cam-p[0])<0)N=-N;float4 C=mk4(-1);for(int y=std::max(0,(int)std::min({Y[0],Y[1],Y[2]}));y<=std::min(NN-1.f,std::max({Y[0],Y[1],Y[2]}));y++)for(int x=std::max(0,(int)std::min({X[0],X[1],X[2]}));x<=std::min(NN-1.f,std::max({X[0],X[1],X[2]}));x++){float a=((X[1]-x-.5f)*(Y[2]-y-.5f)-(X[2]-x-.5f)*(Y[1]-y-.5f))/A,b=((X[2]-x-.5f)*(Y[0]-y-.5f)-(X[0]-x-.5f)*(Y[2]-y-.5f))/A,c=1-a-b;if(a<0||b<0||c<0)continue;float d=a*D[0]+b*D[1]+c*D[2];int j=y*NN+x;if(d>Z[j])continue;if(C.x<0)C=mk4(mk3(.18f,.05f,.03f)*(shine(p[0],N,true)+mk3(.02f,.03f,.045f)),0);Z[j]=d;IM[j]=C;}}}}"%(nt*9,fl,i,nt))
        continue
    if k!="Sprite" or n in skip:
        k not in("Light","Sprite") and print("not drawn:",n,k); continue
    name,on=mat(r["Material"]["refPath"]); lit="lit" in on
    pv=r.get("PivotInUVSpace") or {"x":.5,"y":.5}
    al={"Unaligned":0,"CustomAlignment":1,"VelocityAligned":2}.get(r.get("Alignment","Unaligned"),0); fc=1 if "Custom" in r.get("FacingMode","") else 0
    second="" 
    shade="float4 c=call_%s_0(q,mk4(0));if(!(c.w==c.w))c=mk4(0);float A=saturate(c.w);"%name
    if lit: shade+="float3 L=shine(o,mk3(0,0,1),false)*.6f+mk3(.02f,.03f,.045f);float3 x=c.xyz*L;%s IM[j]=IM[j]*(1-A)+mk4((x%s)*A,0);"%("float3 em=call_%s_1(q,c);"%name if "burns" in on else "","+max(em,mk3(0))" if "burns" in on else "")
    elif "over" in on: shade+="IM[j]=IM[j]*(1-A)+mk4(c.xyz,0);"
    else: shade+="IM[j]+=mk4(max(c.xyz,mk3(0)),0);"
    draws.append("{std::vector<const E%d::Pt*>s;for(auto&q:e%d.p)s.push_back(&q);std::sort(s.begin(),s.end(),[&](auto a,auto b){return length(a->Particles_Position-cam)>length(b->Particles_Position-cam);});for(auto*pp:s){auto&t=*pp;float3 o=t.Particles_Position;float2 sz=t.Particles_SpriteSize;float3 n=normalize(cam-o);%s float3 up=%s;up=normalize(up-n*dot(up,n));float3 ri=cross(up,n)*-1.f;ri=-cross(n,up);ri=dot(ri,VR)<0&&%d==0?-ri:ri;float ra=t.Particles_SpriteRotation*.0174533f;float3 u2=up*cosf(ra)+ri*sinf(ra);ri=ri*cosf(ra)-up*sinf(ra);up=u2;Q q;q.Main=t.Particles_Color;q.Core=t.Particles_DynamicMaterialParameter;q.Edge=t.Particles_DynamicMaterialParameter1;q.More=t.Particles_DynamicMaterialParameter2;q.Hit=q.Lean=t.Particles_DynamicMaterialParameter3;q.Eye=cam-o;card(o,ri,up,n,sz,mk2(%g,%g),q,[&](int j){%s});}}"%(i,i,"n=normalize(t.Particles_SpriteFacing);" if fc else "",["VU","t.Particles_SpriteAlignment","t.Particles_Velocity"][al],fc,pv["x"],pv["y"],shade))
for x in fns: w(x)
w("static const int NN=%d;static float4 IM[NN*NN];static float Z[NN*NN];static float3 cam;static float fo;"%px)
w("static float3 shine(float3 at,float3 N,bool way){float3 sum=mk3(0);%s return sum;}"%"".join(lights))
w("""template<class G> static void card(float3 o,float3 ri,float3 up,float3 n,float2 sz,float2 pv,Q&q,G g){
 int x0=NN,x1=0,y0=NN,y1=0;bool all=false;for(int k=0;k<4;k++){float3 c=o+ri*((k&1)-pv.x)*sz.x-up*((k>>1)-pv.y)*sz.y-cam;float d=dot(c,VF);if(d<1){all=true;break;}float x=(dot(c,VR)/d/fo*.5f+.5f)*NN,y=(.5f-dot(c,VU)/d/fo*.5f)*NN;x0=std::min(x0,(int)floorf(x));x1=std::max(x1,(int)ceilf(x));y0=std::min(y0,(int)floorf(y));y1=std::max(y1,(int)ceilf(y));}
 if(all){x0=y0=0;x1=y1=NN;} x0=std::max(x0,0);y0=std::max(y0,0);x1=std::min(x1,NN);y1=std::min(y1,NN);
 #pragma omp parallel for firstprivate(q) schedule(dynamic,4)
 for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){float3 d=normalize(VF+VR*(((x+.5f)/NN*2-1)*fo)-VU*(((y+.5f)/NN*2-1)*fo));float t=dot(o-cam,n)/dot(d,n);if(t<=1||!(t<1e6f))continue;float3 w=cam+d*t-o;float u=dot(w,ri)/sz.x+pv.x,v=-dot(w,up)/sz.y+pv.y;if(u<0||u>1||v<0||v>1)continue;float a=t*dot(d,VF);int j=y*NN+x;q.UV=mk2(u,v);q.P=w;q.Ahead=a;q.Behind=Z[j];if(a>Z[j]+%g)continue;g(j);}}"""%(400 if f["kind"] in("explosion","orb") else 0))
w("int go(int only){")
for p,(k,tw,th,fl) in tex.items(): w('{FILE*h=fopen("%s","rb");auto*b=(unsigned char*)malloc(%d);if(fread(b,1,%d,h));fclose(h);TEX[%d].w=%d;TEX[%d].h=%d;TEX[%d].d=b;}'%(fl,tw*th*4,tw*th*4,k,tw,k,th,k))
(fr,to,fov)=cam
w("cam=mk3(%g,%g,%g);float3 to=mk3(%g,%g,%g);VF=normalize(to-cam);VR=normalize(cross(mk3(0,0,1),VF));VU=cross(VF,VR);fo=tanf(%g);"%(fr[0]*100,-fr[1]*100,fr[2]*100,to[0]*100,-to[1]*100,to[2]*100,fov*.0174533/2))
w("const float dt=1/60.f;float want[]={%s};int done=0;%s for(int k=0;done<%d;k++){Engine_Time=k*dt+5;%s if((k+1)*dt<want[only]-1e-4f)continue;done=only;"%(",".join("%g"%t for t in times),"".join("e%d.begin();"%i for i,_,_,_ in body),len(times)," ".join(loop)))
w("""for(int y=0;y<NN;y++)for(int x=0;x<NN;x++){int j=y*NN+x;float3 d=normalize(VF+VR*(((x+.5f)/NN*2-1)*fo)-VU*(((y+.5f)/NN*2-1)*fo));float t=1e6f;float3 N=mk3(0,0,1);if(d.z<0)t=-cam.z/d.z;float tw=(%g-cam.y)/d.y;if(tw>0&&tw<t){t=tw;N=mk3(0,-1,0);}
 Z[j]=t*dot(d,VF);float3 at=cam+d*t;float ch=t<1e5f?(((int)floorf(at.x/50)+(int)floorf(at.y/50)+(int)floorf(at.z/50))&1?.16f:.2f):0;IM[j]=mk4(t<1e5f?ch*(shine(at,N,true)+%s):mk3(%s),0);}"""%(-wall*100,"mk3(2.2f)" if os.environ.get("DAY") else "mk3(.02f,.03f,.045f)",".35f,.5f,.8f" if os.environ.get("DAY") else ".006f,.009f,.016f"))
w("\n".join(draws))
w('char nm[99];sprintf(nm,"%s/o%%d.raw",done);FILE*h=fopen(nm,"wb");fwrite(IM,16,NN*NN,h);fclose(h);break;}return 0;}\n}\nint main(int c,char**v){return H::go(atoi(v[1]));}'%W)
o.close(); t0=time.time()
r=subprocess.run(["clang++","-std=c++20","-O2","-ffast-math","-fno-finite-math-only","-w","-ferror-limit=6",W+"/a.cpp","-o",W+"/a"],capture_output=True,text=True)
if r.returncode: print(r.stderr[:3000]); sys.exit(1)
t1=time.time(); from concurrent.futures import ThreadPoolExecutor as TP; list(TP(4).map(lambda i: subprocess.run(["nice","-n","19",W+"/a",str(i)]),range(len(times)))); n=len(times); cols=min(n,int(os.environ.get("COLS","6")))
sheet=Image.new("RGB",(px*cols,px*((n+cols-1)//cols)))
for i in range(n):
    b=np.fromfile(W+"/o%d.raw"%i,np.float32).reshape(px,px,4)[...,:3]*float(os.environ.get("EXPO","1")); b=np.nan_to_num(b).clip(0)
    b=(b*(2.51*b+.03))/(b*(2.43*b+.59)+.14); b=np.where(b<=.0031308,b*12.92,1.055*np.maximum(b,1e-6)**(1/2.4)-.055)
    sheet.paste(Image.fromarray((b.clip(0,1)*255).astype(np.uint8)),(i%cols*px,i//cols*px))
sheet.save(out); print("compiled in %.1f, drawn in %.1f"%(t1-t0,time.time()-t1))

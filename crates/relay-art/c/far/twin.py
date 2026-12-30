# far/twin.py <program> <folder> <name>: the shaders of both engines, held against far/see.c. <program>: far/test.c, built as check.sh builds it; <folder>: what
# relay-art export wrote for Unreal, with the far.impostor or far.turning <name>. Each shader is made C++ of (Unreal's HLSL as run_far.py writes it, Godot's
# GLSL by its words) and asked what it has where the same 20,000 rays go: how much of it, its colour, the way it faces, its roughness, how far behind its card.
# It ends with 1 where one of them says something else, or has a corner of the card elsewhere. Wants clang++, numpy and pillow; about 10 seconds.
import json, os, re, subprocess, sys, tempfile

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.join(HERE, "../../../relay-cli/src/unreal_py/tests")
GODOT = os.path.join(HERE, "../../src/godot")
RAYS, MOMENT = 20000, 3

program, folder, name = sys.argv[1:4]
work = tempfile.TemporaryDirectory()
at = lambda file: os.path.join(work.name, file)
far = next(a["far"] for a in json.load(open(os.path.join(folder, "manifest.json")))["assets"] if a["asset"] == name)
turning, mid, reach = far["is"] == "turning", np.array(far["mid"]), far["reach"]
high, (cell, cell_high), clip = far.get("high", reach), far["cell"], far.get("seconds", 0.0)
moment = MOMENT if turning and clip else 0
number = {"Views": far["views"], "Frames": far.get("frames", 1), "Wide": far["wide"], "Cell": cell, "CellHigh": cell_high, "AllRound": float(bool(far.get("all"))), "Reach": reach, "High": high,
          "Tilt": np.radians(far.get("tilt", 0)), "Speed": 1, "Seconds": clip, "Own": 0, "Clock": (moment + 0.5) / far.get("frames", 1) * clip}
f = lambda x: "(float)%.9g" % x

# ---- the pictures, all as large as the largest, and rays at it from all round
maps = dict((end, np.array(Image.open(os.path.join(folder, "T_%s_%s.png" % (name[3:], end))).convert("RGBA"))) for end in ("BC", "N", "ORM"))
side = max(one.shape[0] for one in maps.values())
for end, one in maps.items():
    maps[end] = one.repeat(side // one.shape[0], 0).repeat(side // one.shape[1], 1)
maps["N"].tofile(at("N_down"))  # an export for Unreal has them green down, and Godot's and see.c's are green up
maps["N"][..., 1] = 255 - maps["N"][..., 1]
for end, one in maps.items():
    one.tofile(at(end))
dice = np.random.default_rng(3)
unit = lambda v: v / np.linalg.norm(v, axis=1)[:, None]
way = dice.normal(size=(RAYS, 3))
way[:, 2] = np.abs(way[:, 2]) * 0.4
eye = mid + unit(way) * reach * np.exp(dice.uniform(np.log(4), np.log(60), RAYS))[:, None]
ray = unit(mid + unit(dice.normal(size=(RAYS, 3))) * dice.uniform(0, 0.95, RAYS)[:, None] * reach - eye)
to = unit(eye - mid)
turn = np.arctan2(eye[:, 0] - mid[0], mid[1] - eye[:, 1])
plane = np.stack([np.sin(turn), -np.cos(turn), 0 * turn], 1) if turning else to
spot = eye + ray * (((mid + (0 if turning else to * reach) - eye) * plane).sum(1) / (ray * plane).sum(1))[:, None]
np.concatenate([eye, spot], 1).astype(np.float32).tofile(at("rays"))
facts = [int(turning), far["views"], far.get("frames", 1), far["wide"], int(bool(far.get("all")))] + list(mid) + [reach, high, cell, cell_high, far.get("tilt", 0), moment]
ran = subprocess.run([program, "see", str(side), at("rays"), at("BC"), at("N"), at("ORM")] + [str(x) for x in facts], capture_output=True)
own = np.frombuffer(ran.stdout, np.float32).reshape(-1, 11)

# ---- HLSL's words for C++, with pictures of numbers: colours in their own light, filtered as a picture that is not made smaller
words = open(os.path.join(TESTS, "see_fx.h")).read()
a, b = words.index("struct Texture2D{"), words.index("#define Texture2DSample(")
words = "#include <type_traits>\n" + words[:a] + """struct Texture2D{int w=1,h=1;const float*d=nullptr;
 float4 at(int x,int y)const{x=std::clamp(x,0,w-1);y=std::clamp(y,0,h-1);const float*p=d+4*(size_t(y)*w+x);return mk4(p[0],p[1],p[2],p[3]);}
 float4 SampleGrad(SamplerState,float2 u,float2,float2)const{if(!d)return mk4(0.f);float x=u.x*w-.5f,y=u.y*h-.5f;int a=floorf(x),b=floorf(y);x-=a;y-=b;return lerp(lerp(at(a,b),at(a+1,b),x),lerp(at(a,b+1),at(a+1,b+1),x),y);}};
""" + words[b:]
subprocess.run([sys.executable, "-B", os.path.join(TESTS, "run_far.py"), work.name], check=True, stdout=subprocess.DEVNULL)
nodes = [json.load(open(os.path.join(at("hlsl"), file))) for file in sorted(os.listdir(at("hlsl"))) if file.startswith("Turn" if turning else "Far")]
node = lambda has: next(one for one in nodes if has in one["code"])
seen, stands, which = node("There ="), node("Corner.x"), node("Begun") if turning else None
MID = "mk3(%s)" % ",".join(f(x) for x in mid)
given = {"Eye": "eye", "Spot": "spot", "Mid": MID, "AlongX": "mk3(1,0,0)", "AlongY": "mk3(0,1,0)", "AlongZ": "mk3(0,0,1)", "Which": "which", "Corner": "corner[k]", "Stands": "mk3(0.f)", "BaseColorMap": "color,{}", "NormalMap": "down,{}", "ORMMap": "orm,{}", "EmissiveMap": "none,{}"}
call = lambda one: ",".join(given[k] if k in given else f(number[k]) for k in one["inputs"])


def function(called, one):
    kinds, code, before = {1: "float", 2: "float2", 3: "float3"}, one["code"], ""
    if code.startswith("struct"):
        before, code = code.split("\n};\n", 1)
        before += "\n};\n"
    takes = ["const Texture2D&%s,SamplerState %sSampler" % (k, k) if v == "picture" else "%s %s" % (kinds[v], k) for k, v in one["inputs"].items()] + ["%s&%s" % (kinds[int(t[-1])], n) for n, t in one["more"]]
    return re.sub(r"\bTexture2D (\w+Map),", r"const Texture2D&\1,", re.sub(r"\bout (float\d) ", r"\1&", "%sfloat3 %s(%s){\n%s\n}\n" % (before, called, ",".join(takes), code)))


# ---- Godot's: the same with GLSL's words, and what a renderer does with it left out
text = open(os.path.join(GODOT, "relay_art_turn.gdshader" if turning else "relay_art_far.gdshader")).read()
text = text[:text.index("\n/// A leaf sends")]  # how it is lit is Godot's
for old, new in ((r"^(shader_type|render_mode|#).*$", ""), (r"^.*(LIGHT_VERTEX|DEPTH|MODEL_MATRIX\[\d\]\.xyz|vec4 screen|mat3 model =|vec3 seen =|mat4 back).*$", ""), (r"mat3\(VIEW_MATRIX\) \* \((mat3\(\w+, \w+, \w+\)|model) \* godots\((.*)\)\)\);", r"\2);"),
                 (r"uniform sampler2D (\w+)[^;]*;", r"static Texture2D \1;"), (r"uniform (\w+) (\w+)\s*(:[^=;]*)?(=[^;]*)?;", r"static \1 \2 \4;"), (r"varying (flat )?(\w+) (\w+);", r"static \2 \3;"), (r"\b(in)?out (\w+) ", r"\2&"),
                 (r"\bvec(\d)\(", r"mk\1("), (r"\bvec(\d)\b", r"float\1"), (r"\bany\((less|greater)Than\((\w+), (mk2\([\d.]+\))\)\)", lambda m: "any2(%s%s%s)" % (m[2], "<" if m[1] == "less" else ">", m[3])),
                 (r"\(back \* mk4\(INV_VIEW_MATRIX\[\d\]\.xyz, [\d.]+\)\)\.xyz", "EYE"), (r"PROJECTION_MATRIX\[3\]\[3\] > 0\.5", "false"), (r"MODEL_MATRIX\[3\]\.xz", "mk2(0.f)"), (r"\batan\(", "atan2("), (r"\bfract\(", "frac("), (r"\bdFd([xy])\(", r"dd\1("),
                 (r"\btextureGrad\((\w+), ", r"\1.SampleGrad({}, "), (r"\btexture\((\w+), (\w+)\)", r"\1.SampleGrad({}, \2, {}, {})"), (r"\b(vertex|fragment)\(\)", r"\1_()")):
    text = re.sub(old, new, text, flags=re.M)
own_words = {"mid": MID, "reach": f(reach), "cell": "mk2(%s,%s)" % (f(cell), f(cell_high)) if turning else f(cell)}
own_words.update({"sides": far["views"], "frames": far.get("frames", 1), "wide": far["wide"], "high": f(high), "tilt": f(number["Tilt"]), "seconds": f(clip)} if turning else {"views": far["views"], "all_round": str(bool(far.get("all"))).lower()})

main = """
static std::vector<float> read(const char*p,bool light){FILE*h=fopen(p,"rb");std::vector<unsigned char>b(size_t(SIDE)*SIDE*4);if(!h||fread(b.data(),1,b.size(),h)!=b.size())exit(2);fclose(h);
 std::vector<float>o(b.size());for(size_t i=0;i<b.size();i++){float x=b[i]/255.f;o[i]=light&&i%%4<3?(x<=.04045f?x/12.92f:powf((x+.055f)/1.055f,2.4f)):x;}return o;}
int go(char**v){auto c=read(v[1],true),n=read(v[2],false),d=read(v[3],false),o=read(v[4],false);Texture2D color{SIDE,SIDE,c.data()},up{SIDE,SIDE,n.data()},down{SIDE,SIDE,d.data()},orm{SIDE,SIDE,o.data()},none;
 G::albedo_texture=color;G::normal_texture=up;G::orm_texture=orm;%s
 FILE*h=fopen(v[5],"rb");float r[6];
 while(fread(r,4,6,h)==6){float3 eye=mk3(r[0],r[1],r[2]),spot=mk3(r[3],r[4],r[5]),which=mk3(0.f),Way=mk3(0.f),Glows=mk3(0.f);float There=0,Shade=0,Rough=0,Metal=0,Behind=0;(void)which;%s
  float3 C=Seen(%s,There,Shade,Rough,Metal,Behind,Way,Glows);
  // Three corners of the card, by both.
  float2 corner[3]={mk2(0,1),mk2(1,1),mk2(0,0)};float3 a[3],b[3];
  G::TIME=%s;G::EYE=mk3(eye.x,eye.z,-eye.y);for(int k=0;k<3;k++){G::UV2=corner[k];G::vertex_();a[k]=mk3(G::VERTEX.x,-G::VERTEX.z,G::VERTEX.y);b[k]=Stand(%s);}
  %s
  G::fragment_();
  // Unreal's stands before all of it and Godot's through its middle, for it says itself how deep it is: one is so much larger as it is nearer.
  float apart=0;for(int k=0;k<3;k++)apart=std::max(apart,length(normalize(a[k]-eye)-normalize(b[k]-eye))*length(a[k]-eye));
  float w[23]={There,C.x,C.y,C.z,Way.x,-Way.y,Way.z,Shade,Rough,Metal,Behind,G::ALPHA,G::ALBEDO.x,G::ALBEDO.y,G::ALBEDO.z,G::NORMAL.x,G::NORMAL.y,G::NORMAL.z,G::AO,G::ROUGHNESS,G::METALLIC,0,apart};fwrite(w,4,23,stdout);}
 return 0;}
}
int main(int,char**v){return H::go(v);}
""" % (" ".join("G::%s=%s;" % kv for kv in own_words.items()), "which=Which(%s);" % call(which) if turning else "", call(seen), f(number["Clock"]), call(stands),
       "{float3 x=a[1]-a[0],y=a[2]-a[0];G::on=mk2(dot(spot-a[0],x)/dot(x,x),1-dot(spot-a[0],y)/dot(y,y));}" if turning else "G::spot=spot;")
cut = words.rindex("}\n\n#define float2(")
with open(at("both.cpp"), "w") as out:
    out.write("#define SIDE %d\n" % side + words[:cut] + "\n" + words[cut + 2:] + (function("Which", which) if turning else "") + function("Seen", seen) + function("Stand", stands) + "#undef float2\n#undef float3\n#undef float4\n#define TAU 6.283185307f\n"
              "namespace G{typedef int int2 __attribute__((ext_vector_type(2)));bool any2(int2 a){return a.x||a.y;}\nstatic float3 EYE,VERTEX,NORMAL,ALBEDO,EMISSION,BACKLIGHT;static float ALPHA,ALPHA_SCISSOR_THRESHOLD,AO,AO_LIGHT_AFFECT,ROUGHNESS,METALLIC,SPECULAR,TIME;static float2 UV2;static float4 INSTANCE_CUSTOM=mk4(0.f);\n" + text + "\n}\n" + main)
subprocess.run(["clang++", "-std=c++20", "-O1", "-w", at("both.cpp"), "-o", at("both")], check=True)
got = np.frombuffer(subprocess.run([at("both")] + [at(x) for x in ("BC", "N", "N_down", "ORM", "rays")], capture_output=True, check=True).stdout, np.float32).reshape(-1, 23)

# ---- what is more than a rounding apart
on, bad = own[:, 0] > 0.02, []
for engine, has, cuts in (("Unreal", got[:, :11], 1.25), ("Godot", got[:, 11:22], 1.0)):
    apart = {"how much": np.abs(has[:, 0] - np.minimum(own[:, 0] * cuts, 1)), "colour": np.abs(has[on, 1:4] - own[on, 1:4]).max(1), "way": np.abs(has[on, 4:7] - own[on, 4:7]).max(1), "rest": np.abs(has[on, 7:10] - own[on, 7:10]).max(1)}
    if engine == "Unreal" and not turning:
        far_ = np.linalg.norm(spot - eye, axis=1)
        deep = (((mid - eye) * to).sum(1) + own[:, 10]) / np.minimum((ray * to).sum(1), -0.05)
        apart["behind, metres"] = np.abs(np.maximum(deep - far_, 0) - has[:, 10] / 100)[on]
    for what, by in apart.items():
        if np.quantile(by, 0.99) > 0.002 or by.max() > 0.06:
            bad.append("%s: %s is %.4f off at most, %.4f for one of a hundred" % (engine, what, by.max(), np.quantile(by, 0.99)))
if got[:, 22].max() > 0.002 * reach:
    bad.append("the corners of the card are up to %.4f m apart" % got[:, 22].max())
if on.sum() < RAYS / 5:
    bad.append("only %d rays of %d meet it" % (on.sum(), RAYS))
print("\n".join(bad) or "%s: %d rays, %d on it: both shaders have what see.c has" % (name, RAYS, on.sum()))
sys.exit(bool(bad))

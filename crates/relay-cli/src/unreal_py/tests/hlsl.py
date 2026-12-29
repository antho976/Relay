# Compiles the HLSL that art_grown.py puts in a material, as the engine would put it in its own shader: each a function
# with its inputs and outputs, a picture with its sampler beside it (HLSLMaterialTranslator.cpp, CustomExpression).
# Usage: python3 hlsl.py <folder with the .json files place_59.py wrote>. It says nothing when they compile; without
# glslangValidator it says so and is content.
import json, os, shutil, subprocess, sys

ENGINE = """#define BRANCH [branch]
#define Texture2DSampleGrad(T, S, U, X, Y) T.SampleGrad(S, U, X, Y)
#define Texture2DSampleLevel(T, S, U, L) T.SampleLevel(S, U, L)
struct FMaterialPixelParameters { float3x3 TangentToWorld; float3 CameraVector; };
struct FViewed { float4x4 ViewToClip; float3 ViewForward; float RenderingReflectionCaptureMask; float RealTimeReflectionCapture; float MaterialTextureDerivativeMultiply; };
static FViewed ResolvedView = (FViewed)0, View = (FViewed)0;
"""
FLOATS = {1: "float", 2: "float2", 3: "float3", 4: "float4", "CMOT_FLOAT1": "float", "CMOT_FLOAT2": "float2", "CMOT_FLOAT3": "float3"}


def function(said):
    """The node as a function, and the call of it with what `main` has by the same names."""
    takes, call = ["FMaterialPixelParameters Parameters"], ["Parameters"]
    for name, kind in said["inputs"].items():
        takes += ["Texture2D %s" % name, "SamplerState %sSampler" % name] if kind == "picture" else ["%s %s" % (FLOATS[kind], name)]
        call += [name, name + "Sampler"] if kind == "picture" else [name]
    takes += ["inout %s %s" % (FLOATS[kind], name) for name, kind in said["more"]]
    call += [name for name, _ in said["more"]]
    # Unreal's compiler takes a struct with functions inside a function, as this has it; glslang then takes the outer one for
    # void, so here it stands before.
    struct, code = said["code"].split("\n};\n", 1) if said["code"].startswith("struct ") else ("", said["code"])
    return "%s%s CustomExpression0(%s)\n{\n%s\n}\n" % (struct + "\n};\n" if struct else "", FLOATS[said["gives"]], ", ".join(takes), code), "CustomExpression0(%s)" % ", ".join(call)


def shader(said):
    """All of it as a pixel's shader with its numbers in a buffer."""
    body, call = function(said)
    pictures = [name for name, kind in said["inputs"].items() if kind == "picture"]
    numbers = ["    %s %s;" % (FLOATS[kind], name) for name, kind in said["inputs"].items() if kind != "picture"]
    out = [ENGINE, "cbuffer Told : register(b0)\n{\n%s\n};" % "\n".join(numbers)]
    out += ["Texture2D %s : register(t%d); SamplerState %sSampler : register(s%d);" % (name, at, name, at) for at, name in enumerate(pictures)]
    out += [body, "float4 main(float4 Where : SV_Position) : SV_Target\n{\n    FMaterialPixelParameters Parameters = (FMaterialPixelParameters)0;"]
    out += ["    %s %s = 0;" % (FLOATS[kind], name) for name, kind in said["more"]]
    out += ["    float3 Got = %s;" % call, "    return float4(Got, 0)%s;\n}" % "".join(" + %s.xxxx" % name if FLOATS[kind] == "float" else " + float4(%s, 0)" % name for name, kind in said["more"])]
    return "\n".join(out)


if __name__ == "__main__":
    tool = shutil.which("glslangValidator")
    if tool is None:
        print("no glslangValidator here, so the HLSL was not compiled")
        sys.exit(0)
    failed = []
    for file in sorted(os.listdir(sys.argv[1])):
        if not file.endswith(".json"):
            continue
        with open(os.path.join(sys.argv[1], file)) as f:
            said = json.load(f)
        text = os.path.join(sys.argv[1], file[:-5] + ".hlsl")
        with open(text, "w") as f:
            f.write(shader(said))
        ran = subprocess.run([tool, "-D", "-V", "-S", "frag", "-e", "main", "-o", text[:-5] + ".spv", text], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if ran.returncode:
            failed.append("%s:\n%s" % (file, ran.stdout.decode()[-3000:]))
    if failed:
        print("\n".join(failed))
        sys.exit(1)

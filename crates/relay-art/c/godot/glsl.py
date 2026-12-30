# godot/glsl.py: every shader for Godot read by a compiler of GLSL ES (as strict about whole numbers as Godot is), a stage at a time with only what Godot has there. It finds what is misspelt, of another
# kind, or not to be had in that stage, without Godot; how it looks is game/run.sh's. Ends with 1 where one is refused. Wants glslangValidator; 2 seconds.
import glob, os, re, subprocess, sys, tempfile

HERE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../src/godot")
ALL = """const float PI = 3.141592653589793, TAU = 6.283185307179586, E = 2.718281828459045;
uniform float TIME; uniform mat4 MODEL_MATRIX, VIEW_MATRIX, INV_VIEW_MATRIX, PROJECTION_MATRIX, INV_PROJECTION_MATRIX; uniform vec2 VIEWPORT_SIZE;
"""
STAGE = {
    "vertex": "uniform mat4 MODELVIEW_MATRIX; uniform mat3 MODEL_NORMAL_MATRIX, MODELVIEW_NORMAL_MATRIX; uniform int INSTANCE_ID, VERTEX_ID; uniform vec4 INSTANCE_CUSTOM;\n"
              "vec3 VERTEX, NORMAL, TANGENT, BINORMAL; vec2 UV, UV2; vec4 COLOR, POSITION, CUSTOM0, CUSTOM1, CUSTOM2, CUSTOM3; float ROUGHNESS, POINT_SIZE;",
    "fragment": "uniform mat4 MODELVIEW_MATRIX; uniform mat3 MODEL_NORMAL_MATRIX; uniform vec3 VERTEX, VIEW, NODE_POSITION_WORLD, CAMERA_POSITION_WORLD; uniform bool FRONT_FACING; uniform vec2 UV, UV2, SCREEN_UV; uniform vec4 COLOR, FRAGCOORD;\n"
                "vec3 NORMAL, TANGENT, BINORMAL, ALBEDO, EMISSION, BACKLIGHT, NORMAL_MAP, LIGHT_VERTEX; vec4 SSS_TRANSMITTANCE_COLOR; float ALPHA, ALPHA_SCISSOR_THRESHOLD, AO, AO_LIGHT_AFFECT, ROUGHNESS, METALLIC, SPECULAR, RIM, CLEARCOAT, CLEARCOAT_ROUGHNESS, SSS_STRENGTH, NORMAL_MAP_DEPTH, DEPTH;",
    "light": "uniform vec3 NORMAL, VIEW, LIGHT, LIGHT_COLOR, ALBEDO, BACKLIGHT; uniform float ATTENUATION, SPECULAR_AMOUNT, METALLIC, ROUGHNESS; uniform bool LIGHT_IS_DIRECTIONAL; uniform vec2 UV, UV2, SCREEN_UV; uniform vec4 FRAGCOORD;\n"
             "vec3 DIFFUSE_LIGHT, SPECULAR_LIGHT; float ALPHA;"}


def without(text, name):
    """The shader with one of its functions gone."""
    at = re.search(r"^void %s\(\) \{" % name, text, re.M)
    if not at:
        return text
    end = text.index("\n}", at.end()) + 2
    return text[:at.start()] + re.sub(r"[^\n]", "", text[at.start():end]) + text[end:]


bad = 0
with tempfile.TemporaryDirectory() as work:
    for path in sys.argv[1:] or sorted(glob.glob(os.path.join(HERE, "*.gdshader"))):
        whole = open(path).read()
        for more in ("", "#define SEEN_THROUGH\n") if "SEEN_THROUGH" in whole else ("",):
            for stage, has in STAGE.items():
                if "void %s()" % stage not in whole:
                    continue
                text = re.sub(r"^(shader_type|render_mode|group_uniforms)\b.*$", "", whole, flags=re.M)
                for other in STAGE:
                    if other != stage:
                        text = without(text, other)
                text = re.sub(r"^(uniform \w+ \w+(?:\[\d+\])?)[^;]*;", r"\1;", text, flags=re.M)
                text = re.sub(r"^varying\s+(flat\s+)?", lambda m: (m[1] or "") + ("out " if stage == "vertex" else "in "), text, flags=re.M)
                file = os.path.join(work, "one." + ("vert" if stage == "vertex" else "frag"))
                with open(file, "w") as out:
                    out.write("#version 320 es\nprecision highp float; precision highp int;\n#define CURRENT_RENDERER 2\n#define RENDERER_COMPATIBILITY 0\n%s%s%s\n#line 1\n%s\nvoid main() { %s(); }\n" % (more, ALL, has, text, stage))
                ran = subprocess.run(["glslangValidator", file], capture_output=True, text=True)
                if ran.returncode:
                    bad += 1
                    print("%s, %s:" % (os.path.basename(path), stage))
                    print("\n".join(l for l in ran.stdout.splitlines() if l.startswith("ERROR"))[:1500])
print("shaders: %s" % ("%d refused" % bad if bad else "each read"))
sys.exit(1 if bad else 0)

# What M_Art_Fur is: a coat of a beast's as relay-art gives it to a game (crates/relay-art/src/groom/pelt.rs and lay.rs). Two
# materials are made of it: `.._Pelt`, the skin's surface a dozen times over itself, each layer farther out, and the strips where
# the coat is long. Runs before import_art.py, which makes it. People's hair is M_Art_Hair, and nothing here is of that.
#
# In both the colour map's alpha times the vertex colour's says what is there (`Cut`), and the picture runs down along the hair.
# On a layer alpha is how high the hair at that place reaches and the vertex's how high the layer is: that is how a coat gets
# thinner outward. The vertex colour is the coat's own, painted from the strands, and darker the deeper a layer lies.

# As sharp as a pixel, however large that is on the picture: hairs stay thin close to, and far away as many are there as cover it:
# hairs finer than a pixel are so much of it, thrown pixel by pixel. Cut there, a lock would be one solid blade.
# The engine throws by the pixel alone, the same for whatever lies one behind the other: five strips that each cover a third of a pixel then
# cover a third of it together, and short fur was bare skin. A maker's own coat is nothing but strips, and each throws by itself.
FUR_THERE = """float Own = lerp(Vertex, 1, Strips), A = There * Own, Wide = max(fwidth(There) * Own, 0.004);
float Fine = saturate(log2(max(length(ddx(UV)), length(ddy(UV))) * Side) * 0.5);
float Seen = lerp(saturate((A - Cut) / Wide + 0.5), saturate(Strips > 0.5 ? There : (A - Cut) / 0.2 + 0.5), Fine);
if (Dyed < 0.5) return Seen;
float2 At = Parameters.SvPosition.xy + 5.588238 * View.StateFrameIndexMod8;
float Own_ = frac(sin(dot(floor(UV * Side / 8), float2(12.9898, 78.233))) * 43758.5453);
return Seen > frac(52.9829189 * frac(dot(At, float2(0.06711056, 0.00583715))) + Own_) ? 1 : 0;"""

# Rough and plain, and lit as the body it lies on: a strip is turned this way and that, and would be one flat blade of light.
# The engine's own way for hair is for strands seen against the light. On a pelt it is a grey film over strips and too strong a
# colour under it, and neither is what relay-art's own picture of the same mesh shows. A strip's back faces out as its front does:
# turned about it would be black against the sky.
# `Loose`: hairs are round, and what a picture of hairs shows as one flat face is turned to every side (evenly over the round of it, each
# bit of hair its own way). Under a sky that is the same light, in the sun a third less: without it strips were a third lighter in the sun
# than the same hairs by the strand, and their shade was right.
# But only round itself: along it a hair faces one way, which its picture says (`Way`, no two alike), and there its light is narrow. Turned along itself by chance as well, every
# bit of every hair shone as the next one did, and a coat had no light that wanders. The engine has no word for it here: its anisotropy is for what is default lit
# (AnisotropyRendering.cpp), and that these strips may not be (see grow_fur).
FUR_FACES = """float X = (Orm.b * 2 - 1) * Strips * Uneven;
if (Loose <= 0) return normalize(float3(X, 0, Face));
float Fine = max(length(ddx(UV)), length(ddy(UV))) * Side;
float2 At = floor(UV * Side / float2(1, 24)) + (Fine > 1 ? 7.31 * View.StateFrameIndexMod8 : 0);
float2 R = frac(sin(float2(dot(At, float2(12.9898, 78.233)), dot(At, float2(39.3461, 11.135)))) * 43758.5453);
float Out = Loose * sqrt(R.x);
return normalize(float3(R.y < 0.5 ? -Out : Out, Way.y / max(Way.z, 0.2), Face * sqrt(saturate(1 - Out * Out))));"""

# A layer's vertices have the coat's colour, as light as it is said (no sRGB). A strip has its own in its picture, and its vertices
# have marks of another kind.
FUR_COLOR = """float3 C = Map * lerp(Vertex, 1, Strips * (1 - Dyed)) * Tint;
float Most = max(max(C.r, C.g), max(C.b, 1e-4));
return Bright * C * pow(Most, Deeper - 1) * pow(C / Most, Richer) * lerp(1, Orm.r, Deep);"""

FUR_CASTS = "return frac(sin(dot(floor(UV * 1024), float2(12.9898, 78.233))) * 43758.5453) < Casts ? Seen : 0;"

# Light goes through a coat from hair to hair and has more of the coat's own colour each time: between strips it is dark and warm. Without it a brown coat was
# a green-grey one in the shade, next to the same hairs by the strand. But a dark hair lets next to none through: as much of its little was a brick red glow
# between the locks of a dark brown coat. So how much is by how light the hair is, and what goes through is not thrown back.
FUR_OPEN = "return saturate(pow(max(Hue.r, max(Hue.g, Hue.b)) / 0.2, Dark));"
FUR_LETS = """float Most = max(max(Hue.r, Hue.g), max(Hue.b, 1e-4));
return Through * Open * Hue * pow(Hue / Most, Warm);"""
FUR_KEEPS = "return Hue * (1 - 0.22 * Through * Open);"

# What the graph has of its own when nobody says otherwise: (name, value).
# A brown bear was a red one by its colours as they are: light that goes from hair to hair is in them already.
A_FUR = (("Cut", 0.5), ("Strips", 0.0), ("Dyed", 0.0), ("Uneven", 0.5), ("Bright", 0.85), ("Richer", -0.35), ("Deep", 0.0), ("Casts", 0.5), ("Side", 1024.0), ("Loose", 0.0), ("Deeper", 1.0), ("Through", 0.0), ("Warm", 0.7), ("Dark", 4.0), ("Inner", 0.0))


def grow_fur(g):
    M, P, S = unreal.MaterialShadingModel, unreal.MaterialProperty, unreal.MaterialSamplerType
    m, new, link = g.m, g.new, g.link
    uv = g.uvs(0)
    own = dict((name, (g.number(name, value), "")) for name, value in A_FUR)
    pictures = []
    for name, path, sampler in (("BaseColorMap", "/Engine/EngineResources/WhiteSquareTexture", S.SAMPLERTYPE_COLOR), ("ORMMap", "/Engine/EngineMaterials/DefaultDiffuse_TC_Masks", S.SAMPLERTYPE_MASKS)):
        pictures.append(new(unreal.MaterialExpressionTextureSampleParameter2D, -900, g.down() + 200, parameter_name=name, texture=load(path, "engine texture"), sampler_type=sampler))
        link(uv, "", pictures[-1], "UVs")
        g.down(), g.down(), g.down()
    color, orm = pictures
    normal = new(unreal.MaterialExpressionTextureSampleParameter2D, -900, g.down() + 200, parameter_name="NormalMap", texture=load("/Engine/EngineMaterials/FlatNormal", "engine texture"), sampler_type=S.SAMPLERTYPE_NORMAL)
    link(uv, "", normal, "UVs")
    g.down(), g.down(), g.down()
    vertex = new(unreal.MaterialExpressionVertexColor, -900, g.down())
    # A maker's own strips stand one behind the other, thrown pixel by pixel, and a ray along the screen (Lumen's) then ends on the next one: a long coat was half
    # as light in the shade as its hairs. It passes by what is leaves (LumenScreenProbeTracing.usf). And leaves let light through (`Through`, below).
    # Not the engine's hair: it takes the root of a colour for what goes from hair to hair, and a brown coat was grey, twice as light and flat.
    m.set_editor_property("shading_model", M.MSM_FROM_MATERIAL_EXPRESSION)
    ways = []
    for way in (M.MSM_DEFAULT_LIT, M.MSM_TWO_SIDED_FOLIAGE):
        ways.append(new(unreal.MaterialExpressionShadingModel, -300, g.down()))
        ways[-1].set_editor_property("shading_model", way)
    either = new(unreal.MaterialExpressionIf, -100, g.down(), const_b=0.5)
    link(own["Dyed"][0], "", either, "A")
    link(ways[1], "", either, "A > B")
    link(ways[1], "", either, "A == B")
    link(ways[0], "", either, "A < B")
    g.onto(either, "", P.MP_SHADING_MODEL)
    m.set_editor_property("dither_opacity_mask", True)
    m.set_editor_property("opacity_mask_clip_value", 0.5)
    seen = g.hlsl(FUR_THERE, 1, "What of the coat is there", There=(color, "A"), Vertex=(vertex, "A"), Cut=own["Cut"], Strips=own["Strips"], UV=(uv, ""), Side=own["Side"], Dyed=own["Dyed"])
    both = new(unreal.MaterialExpressionShadowReplace, 0, g.down())
    link(seen, "", both, "Default")
    link(g.hlsl(FUR_CASTS, 1, "As much shadow as hair throws", UV=(uv, ""), Seen=(seen, ""), Casts=own["Casts"]), "", both, "Shadow")
    g.onto(both, "", P.MP_OPACITY_MASK)
    tint = g.color("Color", (1, 1, 1))
    hue = g.hlsl(FUR_COLOR, 3, "The coat's own colour", Map=(color, "RGB"), Vertex=(vertex, ""), Tint=(tint, ""), Orm=(orm, "RGB"), Bright=own["Bright"], Richer=own["Richer"], Deeper=own["Deeper"], Deep=own["Deep"], Strips=own["Strips"], Dyed=own["Dyed"])
    open_ = g.hlsl(FUR_OPEN, 1, "How much light goes into a hair so dark", Hue=(hue, ""), Dark=own["Dark"])
    g.onto(g.hlsl(FUR_KEEPS, 3, "What is thrown back", Hue=(hue, ""), Through=own["Through"], Open=(open_, "")), "", P.MP_BASE_COLOR)
    g.onto(g.hlsl(FUR_LETS, 3, "What light comes through it", Hue=(hue, ""), Through=own["Through"], Warm=own["Warm"], Open=(open_, "")), "", P.MP_SUBSURFACE_COLOR)
    # A hair has two lights, a white one off its face and one that was inside and has its colour. Metal's is of its own colour: `Inner` is how much of that.
    g.onto(g.hlsl("return Inner * Open;", 1, "What of its shine was inside", Inner=own["Inner"], Open=(open_, "")), "", P.MP_METALLIC)
    g.onto(g.hlsl(FUR_FACES, 3, "Which way it faces", Orm=(orm, "RGB"), Way=(normal, "RGB"), Strips=own["Strips"], Uneven=own["Uneven"], Loose=own["Loose"], UV=(uv, ""), Side=own["Side"], Face=(new(unreal.MaterialExpressionTwoSidedSign, -900, g.down()), "")), "", P.MP_NORMAL)
    g.onto(g.number("Shine", 0.1), "", P.MP_SPECULAR)
    g.onto(orm, "G", P.MP_ROUGHNESS)
    # How deep a hair lies in its own strip is a picture's word for the eye. As occlusion it took the sky from a long coat twice: the engine finds what lies between strips itself.
    g.onto(g.hlsl("return lerp(Orm.r, 1, Dyed);", 1, "What no sky reaches", Orm=(orm, "RGB"), Dyed=own["Dyed"]), "", P.MP_AMBIENT_OCCLUSION)


FURS = {"Fur": grow_fur}

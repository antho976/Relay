# What M_Art_Fur is: a coat of a beast's as relay-art gives it to a game (crates/relay-art/src/groom/pelt.rs and lay.rs). Two
# materials are made of it: `.._Pelt`, the skin's surface a dozen times over itself, each layer farther out, and the strips where
# the coat is long. Runs before import_art.py, which makes it. People's hair is M_Art_Hair, and nothing here is of that.
#
# In both the colour map's alpha times the vertex colour's says what is there (`Cut`), and the picture runs down along the hair.
# On a layer alpha is how high the hair at that place reaches and the vertex's how high the layer is: that is how a coat gets
# thinner outward. The vertex colour is the coat's own, painted from the strands, and darker the deeper a layer lies.

# As sharp as a pixel, however large that is on the picture: hairs stay thin close to, and far away as many are there as cover it.
FUR_THERE = """float A = There * Vertex, Wide = max(fwidth(There) * Vertex, 0.004);
return saturate((A - Cut) / Wide + 0.5);"""

# Which way the hair runs, to its root, in the surface's own space: up along the picture, and into the coat. No two alike: how
# rough a hair is tells it from the next one, and tips it.
FUR_RUNS = """float X = (Orm.b * 2 - 1) * Strips, Own = saturate(Orm.g * Apart * 0.2) - 0.5;
return normalize(float3(X + Own * Uneven, -sqrt(max(0.05, 1 - X * X)), -Lifts + Own * Uneven));"""

# The engine keeps a mesh's colours as sRGB, and gives them as they lie.
FUR_COLOR = """float3 C = Map * pow(max(Vertex, 0), 2.2) * Tint * Bright;
float Most = max(max(C.r, C.g), max(C.b, 1e-4));
return C * pow(C / Most, Richer) * lerp(1, Orm.r, Deep);"""

FUR_CASTS = "return frac(sin(dot(floor(UV * 1024), float2(12.9898, 78.233))) * 43758.5453) < Casts ? Seen : 0;"

# What the graph has of its own when nobody says otherwise: (name, value).
A_FUR = (("Cut", 0.5), ("Strips", 0.0), ("Apart", 4.0), ("Uneven", 0.5), ("Lifts", 0.35), ("Bright", 1.0), ("Richer", 0.25), ("Deep", 0.5), ("Casts", 0.5))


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
    vertex = new(unreal.MaterialExpressionVertexColor, -900, g.down())
    m.set_editor_property("shading_model", M.MSM_HAIR)
    m.set_editor_property("dither_opacity_mask", True)
    m.set_editor_property("opacity_mask_clip_value", 0.5)
    seen = g.hlsl(FUR_THERE, 1, "What of the coat is there", There=(color, "A"), Vertex=(vertex, "A"), Cut=own["Cut"])
    both = new(unreal.MaterialExpressionShadowReplace, 0, g.down())
    link(seen, "", both, "Default")
    link(g.hlsl(FUR_CASTS, 1, "As much shadow as hair throws", UV=(uv, ""), Seen=(seen, ""), Casts=own["Casts"]), "", both, "Shadow")
    g.onto(both, "", P.MP_OPACITY_MASK)
    tint = g.color("Color", (1, 1, 1))
    g.onto(g.hlsl(FUR_COLOR, 3, "The coat's own colour", Map=(color, "RGB"), Vertex=(vertex, ""), Tint=(tint, ""), Orm=(orm, "RGB"), Bright=own["Bright"], Richer=own["Richer"], Deep=own["Deep"]), "", P.MP_BASE_COLOR)
    g.onto(g.hlsl(FUR_RUNS, 3, "Which way the hair runs", Orm=(orm, "RGB"), Strips=own["Strips"], Apart=own["Apart"], Uneven=own["Uneven"], Lifts=own["Lifts"]), "", P.MP_NORMAL)
    for name, value, onto in (("Strays", 0.5, P.MP_METALLIC), ("Shine", 0.15, P.MP_SPECULAR), ("Spread", 0.55, P.MP_ROUGHNESS)):
        g.onto(g.number(name, value), "", onto)
    custom_pins(m, new, link, g.number("Through", 0.05))


FURS = {"Fur": grow_fur}

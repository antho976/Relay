# Eyes. The engine lays what is seen through over the picture by other rules than what is solid: a lamp with a face
# (RectLight) leaves no light on it, and of a room it mirrors a smear, unless the project asks for more. So the clear
# skin of an eye mirrors no room itself where the eye lies behind it: the painted ball under it does, turned as that
# skin is there. unreal_eye.rs measures the skin in the file: a ball, and the bulge before the iris as another.
# Where the skin is no such shape, or stands before nothing, it is a film that mirrors by itself, as well as those can.

# `At` is where the place lies in the model as the file has it, whatever a bone has done since. How that moved is read
# off two neighbouring pixels. Gives the skin's normal in the world; `Lies`: how much of it is over this place;
# `Bend`: how far off in the picture is what light shows there that the skin has bent; `Front`: whether it is the bulge.
EYE_SKIN = """Lies = 0; Front = 0; Bend = 0;
float3 Own = Parameters.TangentToWorld[2], E1 = DDX(At), E2 = DDY(At), F1 = DDX(Parameters.WorldPosition_CamRelative), F2 = DDY(Parameters.WorldPosition_CamRelative);
float3 En = cross(E1, E2), Fn = cross(F1, F2);
float El = dot(En, En), Fl = dot(Fn, Fn);
if (!(El > 0 && Fl > 0)) return Own;
bool Other = distance(At, Ball2.xyz) < distance(At, Ball1.xyz);
float4 Ball = Other ? Ball2 : Ball1, Dome = Other ? Dome2 : Dome1, Ahead = Other ? Ahead2 : Ahead1;
float3 V = Parameters.CameraVector;
float Less = sqrt(sqrt(El / Fl)), Same = 1 / (Less * Less);
float3 Up = En / sqrt(El), UpW = Fn / sqrt(Fl);
float3 To = normalize(E1 * dot(cross(F2, Fn), V) / Fl + E2 * dot(cross(Fn, F1), V) / Fl + Up * dot(UpW, V) * Less);
float3 Q = At - Ball.xyz, C = Dome.xyz - Ball.xyz;
float B1 = dot(Q, To), D1 = B1 * B1 - dot(Q, Q) + Ball.w * Ball.w, B2 = dot(Q - C, To), D2 = B2 * B2 - dot(Q - C, Q - C) + Dome.w * Dome.w;
float3 P1 = Q + To * (sqrt(max(D1, 0)) - B1), P2 = Q + To * (sqrt(max(D2, 0)) - B2);
// Where the one goes over into the other it is hollow and soft.
float Soft = max(0.25 * (1 - Ahead.w), 0.01);
Front = D2 > 0 ? smoothstep(Ahead.w - Soft, Ahead.w + Soft, dot(normalize(P2), Ahead.xyz)) : 0;
float3 On = lerp(P1, P2, Front), N = normalize(lerp(P1 / Ball.w, (P2 - C) / Dome.w, Front));
// Of a mesh that has this material and other eyes than it was measured on, none is near.
Lies = smoothstep(Covers - 0.02, Covers + 0.02, dot(normalize(On), Ahead.xyz)) * (max(D1, D2) > 0 && length(Q) < 1.5 * max(Ball.w, Dome.w));
// Light goes on from there bent, and comes from another place of what lies under it, taken for flat.
float3 In = refract(-To, N, 1 / max(IOR, 1.001));
float Toward = dot(Up, To) < 0 ? -1 : 1, Down = dot(In, Up * Toward);
float3 Off = On + In * (dot(Q - On, Up * Toward) / min(Down, -0.2)) - Q;
Off *= min(1, 0.3 * Dome.w / max(length(Off), 1e-6)) * Lies;
Bend = DDX(UV) * (dot(cross(E2, En), Off) / El) + DDY(UV) * (dot(cross(En, E1), Off) / El);
float3 World = F1 * dot(cross(E2, En), N) / El + F2 * dot(cross(En, E1), N) / El + UpW * dot(Up, N) / Less;
return normalize(lerp(Own, normalize(World), Lies));"""


def eye_skin(new, link, number, uv):
    """The node that says how the clear skin lies over each place of the ball, and the picture's place as that bends it."""
    F = unreal.CustomMaterialOutputType
    # From the points: a pixel knows only where the bones have put it.
    at = new(unreal.MaterialExpressionVertexInterpolator, -2300, 300)
    link(new(unreal.MaterialExpressionPreSkinnedPosition, -2500, 300), "", at, "")
    pins, y = [("At", at, ""), ("UV", uv, ""), ("IOR", number("IOR", 1.336, 5000), ""), ("Covers", number("Covers", -1.0, 5100), "")], 5200
    for name, value in (("Ball", (0.0, 0.0, 0.0, 1.0)), ("Dome", (0.0, 0.0, 0.0, 1.0)), ("Ahead", (0.0, 1.0, 0.0, 0.9))):
        for eye in ("1", "2"):
            pins.append((name + eye, new(unreal.MaterialExpressionVectorParameter, -2300, y, parameter_name=name + eye, default_value=unreal.LinearColor(*value)), "RGBA"))
            y += 200
    names, more = [], []
    for name, _, _ in pins:
        names.append(unreal.CustomInput())
        names[-1].set_editor_property("input_name", name)
    for name, kind_ in (("Lies", F.CMOT_FLOAT1), ("Front", F.CMOT_FLOAT1), ("Bend", F.CMOT_FLOAT2)):
        more.append(unreal.CustomOutput())
        more[-1].set_editor_property("output_name", name)
        more[-1].set_editor_property("output_type", kind_)
    skin = new(unreal.MaterialExpressionCustom, -1900, 300, code=EYE_SKIN, inputs=names, output_type=F.CMOT_FLOAT3, additional_outputs=more, description="The clear skin over it")
    for name, node, pin in pins:
        link(node, pin, skin, name)
    bent = new(unreal.MaterialExpressionAdd, -1200, 0)
    link(uv, "", bent, "A")
    link(skin, "Bend", bent, "B")
    return skin, bent


def eye_ball(m, new, link, number, skin, face, normal, rough):
    """The engine's own way of shading an eye: it shines by the skin's normal, and light falls on what lies under it by its own."""
    P = unreal.MaterialProperty
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_EYE)
    m.set_editor_property("tangent_space_normal", False)

    def between(a, pin, b, other, much, out, y):
        e = new(unreal.MaterialExpressionLinearInterpolate, -200, y)
        for node, from_, onto in ((a, pin, "A"), (b, other, "B"), (much, out, "Alpha")):
            link(node, from_, e, onto)
        return e

    own = new(unreal.MaterialExpressionTransform, -400, 1700, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_TANGENT, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    link(normal[0], normal[1], own, "")
    link(own, "", new(unreal.MaterialExpressionTangentOutput, -100, 1700), "")
    edit.connect_material_property(between(own, "", skin, "", skin, "Lies", 1800), "", P.MP_NORMAL)
    edit.connect_material_property(between(rough, "", number("Wet", 0.05, 1950), "", skin, "Lies", 1950), "", P.MP_ROUGHNESS)
    edit.connect_material_property(between(new(unreal.MaterialExpressionConstant, -400, 2150, r=0.5), "", number("Specular", 0.26, 2150), "", skin, "Lies", 2150), "", P.MP_SPECULAR)
    # A picture of how dark its corners are was made with the clear skin shut over them: by it all of an iris lies in the dark.
    edit.connect_material_property(between(edit.get_material_property_input_node(m, P.MP_AMBIENT_OCCLUSION), "", new(unreal.MaterialExpressionConstant, -400, 2450, r=1.0), "", skin, "Lies", 2450), "", P.MP_AMBIENT_OCCLUSION)
    # The first pin says how much of it is lit by that own normal: all, else light would wander in it and wash its veins out.
    # The second how hollow it is: light that falls in on one side of an iris gathers on the other.
    hollow = new(unreal.MaterialExpressionMultiply, -200, 2300)
    link(skin, "Front", hollow, "A")
    link(number("Hollow", 0.35, 2300), "", hollow, "B")
    custom_pins(m, new, link, new(unreal.MaterialExpressionConstant, -200, 2250, r=1.0), hollow)


def eye_film(m, new, link, number, rough):
    """The clear skin itself: nothing but what it mirrors, laid over the picture. `Backed`: how far behind it, in cm, what
    mirrors the room for it may lie; past that, as at its outline from the side, it does so itself. Lamps it mirrors everywhere:
    the iris lies deep, in the shadow of the lid, where the skin before it is still lit, and there is an eye's bright point."""
    P = unreal.MaterialProperty
    # Added, not laid over with no cover: of that, Substrate shows nothing.
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    m.set_editor_property("translucency_pass", unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF)
    none = new(unreal.MaterialExpressionConstant, -300, 1700, r=0.0)
    edit.connect_material_property(new(unreal.MaterialExpressionConstant, -300, 1600, r=1.0), "", P.MP_OPACITY)
    edit.connect_material_property(none, "", P.MP_METALLIC)
    edit.connect_material_property(new(unreal.MaterialExpressionConstant3Vector, -300, 1800, constant=unreal.LinearColor(0, 0, 0, 1)), "", P.MP_BASE_COLOR)
    edit.connect_material_property(number("Specular", 0.26, 1900), "", P.MP_SPECULAR)
    # The engine weakens the room in a mirror by this pin, and no lamp; Substrate at nought the lamps too, so a little is left.
    alone = custom(new, "return Backed > 0 ? max(0.15, smoothstep(1.0, 1.5, (Behind - Here) / Backed)) : 1;", "Mirrors where nothing does for it", 1900, link,
                   (("Backed", number("Backed", 0.0, 2050), ""), ("Behind", new(unreal.MaterialExpressionSceneDepth, -900, 2200), ""), ("Here", new(unreal.MaterialExpressionPixelDepth, -900, 2350), "")))
    edit.connect_material_property(alone, "", P.MP_AMBIENT_OCCLUSION)
    least = new(unreal.MaterialExpressionMax, -300, 2100, const_b=0.05)
    link(rough, "", least, "A")
    edit.connect_material_property(least, "", P.MP_ROUGHNESS)

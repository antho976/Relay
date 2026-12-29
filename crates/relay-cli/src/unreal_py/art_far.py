# What M_Art_Far and M_Art_Turn are: pictures that stand for a thing far away (relay-art's far.impostor and far.turning).
# Runs before import_art.py, which makes them. The arithmetic is that of crates/relay-art/c/far/see.c, line for line, and of
# the shaders for Godot (relay_art_far.gdshader, relay_art_turn.gdshader): a change to one is a change to all.
#
# In all of it places are the recipe's: metres, z up, y the other way round than here. A copy may be moved, turned and made
# larger, alone, as foliage or one of many. Where it is and where the eye is, in its own space, is worked out at its corners,
# the only place where the engine knows it of one of many, and handed on from there.

# A lamp's shadow is drawn by a view that has the lamp's way and still the camera's place (HackOverrideViewMatrixForShadows).
FAR_EYE = """float3 To = Lamp > 0.5 || ResolvedView.ViewToClip[3][3] > 0.5 ? normalize(Along * float3(-1, 1, -1)) * Reach * 1000 : At * float3(0.01, -0.01, 0.01) - Mid;
return Mid + To;"""

# At rest three pictures stand crossed: the first of them is the one that turns, the others are left out. It stands before all
# of the thing, so that every place of it lies behind by what its depth says.
FAR_SPOT = """float3 To = Eye - Mid;
float Far = max(length(To), Reach * 1.05);
To /= max(length(To), 0.000001);
float3 Right = abs(To.z) > 0.9999 ? float3(1, 0, 0) : normalize(cross(float3(0, 0, 1), To)), Up = cross(To, Right);
float Half = min((Far - Reach) * Reach / sqrt(Far * Far - Reach * Reach), Reach * 2);
float2 C = Corner.x > 1.5 ? float2(0, 0) : (step(0.5, float2(Corner.x, 1 - Corner.y)) * 2 - 1) * Half;
return Mid + To * Reach + Right * C.x + Up * C.y;"""

FAR_HERE = "return P * float3(100, -100, 100);"

FAR_SEEN = """struct FRelayFar
{
    float Views, Cell, All, Reach;
    float3 Mid;
    float4 Color, Orm;
    float3 N, Light;
    // Where the picture that is surest finds it, from the middle, and how sure that is.
    float4 Sure;
    float Surest;
    void Ways(float3 Way, out float3 Right, out float3 Up)
    {
        Right = abs(Way.z) > 0.9999 ? float3(1, 0, 0) : normalize(cross(float3(0, 0, 1), Way));
        Up = cross(Way, Right);
    }
    float2 Fold(float2 P) { return (1 - abs(P.yx)) * float2(P.x < 0 ? -1 : 1, P.y < 0 ? -1 : 1); }
    float3 WayOf(float2 At)
    {
        float2 E = 2 * At / (Views - 1) - 1, P = All > 0.5 ? E : float2(E.x + E.y, E.x - E.y) * 0.5;
        float Z = 1 - abs(P.x) - abs(P.y);
        if (Z < 0 && All > 0.5) P = Fold(P);
        return normalize(float3(P.x, P.y, All > 0.5 ? Z : max(Z, 0)));
    }
    float2 PlaceOf(float3 V)
    {
        if (All < 0.5) V.z = max(V.z, 0);
        float2 P = V.xy / (abs(V.x) + abs(V.y) + abs(V.z));
        if (All > 0.5 && V.z < 0) P = Fold(P);
        float2 E = All > 0.5 ? P : float2(P.x + P.y, P.x - P.y);
        return clamp(E * 0.5 + 0.5, float2(0, 0), float2(1, 1)) * (Views - 1);
    }
    void Look(float2 At, float Much, float3 Eye, float3 Dir, float3 To, float2 Dx, float2 Dy, Texture2D BaseColorMap, SamplerState BaseColorMapSampler, Texture2D NormalMap, SamplerState NormalMapSampler, Texture2D ORMMap, SamplerState ORMMapSampler, Texture2D EmissiveMap, SamplerState EmissiveMapSampler)
    {
        float3 Way = WayOf(At), Right, Up;
        Ways(Way, Right, Up);
        float Slant = min(dot(Dir, Way), -0.05), High = 0;
        float2 Uv = float2(0.5, 0.5);
        float3 P = float3(0, 0, 0);
        for (int Step = 0; Step < 3; Step++)
        {
            P = Eye + Dir * ((dot(Mid - Eye, Way) + High) / Slant) - Mid;
            Uv = float2(0.5 + 0.5 * dot(P, Right) / Reach, 0.5 - 0.5 * dot(P, Up) / Reach);
            if (Step < 2) High = (Texture2DSampleGrad(ORMMap, ORMMapSampler, (At + clamp(Uv, float2(0.002, 0.002), float2(0.998, 0.998))) * Cell, Dx, Dy).a * 2 - 1) * Reach;
        }
        if (Uv.x < 0 || Uv.y < 0 || Uv.x > 1 || Uv.y > 1) return;
        float2 On = (At + Uv) * Cell;
        float4 C = Texture2DSampleGrad(BaseColorMap, BaseColorMapSampler, On, Dx, Dy), O = Texture2DSampleGrad(ORMMap, ORMMapSampler, On, Dx, Dy);
        // Green is down in the pictures this engine gets.
        float2 T = (Texture2DSampleGrad(NormalMap, NormalMapSampler, On, Dx, Dy).xy * 2 - 1) * float2(1, -1);
        // Where its own depth is not the one it was looked up by, the ray went past an edge: that picture knows less of it.
        float More = (O.a * 2 - 1) * Reach - High, Side = dot(Dir, Way), Off = More * sqrt(max(1 - Side * Side, 0)) / (Reach * 0.016);
        // How far out it lies on the way to the eye, not on this picture's own.
        float3 There = P + Way * More;
        O.a = dot(There, To);
        float W = Much * C.a / (1 + Off * Off);
        if (W > Surest) { Surest = W; Sure = float4(There, 1 / (1 + Off * Off)); }
        Color += float4(C.rgb * W, W);
        N += (Right * T.x + Up * T.y + Way * sqrt(max(1 - dot(T, T), 0))) * W;
        Orm += O * W;
        Light += Texture2DSampleGrad(EmissiveMap, EmissiveMapSampler, On, Dx, Dy).rgb * W;
    }
    // How much of it a picture has at a place of the thing.
    float Has(float2 At, float3 P, float2 Dx, float2 Dy, Texture2D BaseColorMap, SamplerState BaseColorMapSampler)
    {
        float3 Way = WayOf(At), Right, Up;
        Ways(Way, Right, Up);
        float2 Uv = float2(0.5 + 0.5 * dot(P, Right) / Reach, 0.5 - 0.5 * dot(P, Up) / Reach);
        return Texture2DSampleGrad(BaseColorMap, BaseColorMapSampler, (At + clamp(Uv, float2(0.002, 0.002), float2(0.998, 0.998))) * Cell, Dx, Dy).a;
    }
};
FRelayFar F;
F.Views = Views; F.Cell = Cell; F.All = AllRound; F.Reach = Reach; F.Mid = Mid;
F.Color = float4(0, 0, 0, 0); F.Orm = float4(0, 0, 0, 0); F.N = float3(0, 0, 0); F.Light = float3(0, 0, 0); F.Sure = float4(0, 0, 0, 0); F.Surest = 0.004;
float3 Dir = normalize(Spot - Eye), To = normalize(Eye - Mid);
float2 At = F.PlaceOf(To), First = min(floor(At), float2(Views - 2, Views - 2)), In = At - First;
// Three of the four round it, by how near each is; what is nearest counts for more than its share.
float3 Much = float3(min(1 - In.x, 1 - In.y), abs(In.x - In.y), min(In.x, In.y));
Much *= Much;
Much /= Much.x + Much.y + Much.z;
float2 Dx = float2(length(ddx(Spot)), 0) / (2 * Reach) * Cell, Dy = float2(0, length(ddy(Spot))) / (2 * Reach) * Cell, Second = First + (In.x > In.y ? float2(1, 0) : float2(0, 1));
F.Look(First, Much.x, Eye, Dir, To, Dx, Dy, BaseColorMap, BaseColorMapSampler, NormalMap, NormalMapSampler, ORMMap, ORMMapSampler, EmissiveMap, EmissiveMapSampler);
F.Look(Second, Much.y, Eye, Dir, To, Dx, Dy, BaseColorMap, BaseColorMapSampler, NormalMap, NormalMapSampler, ORMMap, ORMMapSampler, EmissiveMap, EmissiveMapSampler);
F.Look(First + float2(1, 1), Much.z, Eye, Dir, To, Dx, Dy, BaseColorMap, BaseColorMapSampler, NormalMap, NormalMapSampler, ORMMap, ORMMapSampler, EmissiveMap, EmissiveMapSampler);
float A = max(F.Color.a, 0.0001);
float4 Told = F.Orm / A;
Shade = Told.r; Rough = Told.g; Metal = Told.b;
// What is there is there from all sides: where one picture has nothing at that place, the others only seemed to meet something.
float Seen = F.Surest > 0.004 ? (Much.x * F.Has(First, F.Sure.xyz, Dx, Dy, BaseColorMap, BaseColorMapSampler) + Much.y * F.Has(Second, F.Sure.xyz, Dx, Dy, BaseColorMap, BaseColorMapSampler) + Much.z * F.Has(First + float2(1, 1), F.Sure.xyz, Dx, Dy, BaseColorMap, BaseColorMapSampler)) * min(3 * F.Sure.w, 1) : 0;
// Cut at 0.4 of it, where the instance cuts at a half.
There = saturate(Seen * 1.25);
Glows = F.Light / A;
// Its own ways here, whose y goes the other way.
Way = normalize(AlongX * F.N.x - AlongY * F.N.y + AlongZ * F.N.z + float3(0, 0, 0.00001));
// How far behind the square it is, in this engine's centimetres.
float Deep = (dot(Mid - Eye, To) + Told.a) / min(dot(Dir, To), -0.05);
Behind = max(Deep - length(Spot - Eye), 0) * 100 * length(AlongX);
return F.Color.rgb / A;"""

# One upright card that turns to whoever looks.
TURN_SPOT = """float3 To = Eye - Mid;
float Turn = atan2(To.x, -To.y);
float2 C = Corner.x > 1.5 ? float2(0.5, 0.5) : step(0.5, float2(Corner.x, 1 - Corner.y));
return Mid + float3(cos(Turn), sin(Turn), 0) * (C.x * 2 - 1) * Reach + float3(0, 0, (C.y * 2 - 1) * High);"""

# Which picture: the side that is seen, and the moment. Each copy begins at one of its own, by where it stands.
TURN_WHICH = """float3 To = Eye - Mid;
float Side = fmod(floor(atan2(To.x, -To.y) / 6.2831853 * Views + 0.5 + Views), Views);
float Begun = frac(sin(dot(Stands.xy * 0.01, float2(12.9898, 78.233))) * 43758.5453) + Own;
float Moment = Seconds > 0 ? fmod(floor(frac(Clock * Speed / Seconds + Begun) * Frames), Frames) : 0;
float K = Moment * Views + Side;
return float3(fmod(K, Wide), floor(K / Wide), 0);"""

TURN_SEEN = """float3 To = Eye - Mid;
float Turn = atan2(To.x, -To.y);
float3 Right = float3(cos(Turn), sin(Turn), 0), P = Spot - Mid;
float2 On = float2(0.5 + 0.5 * dot(P, Right) / Reach, 0.5 - 0.5 * P.z / High);
float2 Uv = (floor(Which.xy + 0.5) + clamp(On, float2(0.002, 0.002), float2(0.998, 0.998))) * float2(Cell, CellHigh);
float2 Dx = float2(length(ddx(Spot)), 0) / (2 * Reach) * Cell, Dy = float2(0, length(ddy(Spot))) / (2 * High) * CellHigh;
float4 C = Texture2DSampleGrad(BaseColorMap, BaseColorMapSampler, Uv, Dx, Dy), O = Texture2DSampleGrad(ORMMap, ORMMapSampler, Uv, Dx, Dy);
float2 T = (Texture2DSampleGrad(NormalMap, NormalMapSampler, Uv, Dx, Dy).xy * 2 - 1) * float2(1, -1);
float3 Out = float3(sin(Turn) * cos(Tilt), -cos(Turn) * cos(Tilt), sin(Tilt)), Up = cross(Out, Right);
float3 N = Right * T.x + Up * T.y + Out * sqrt(max(1 - dot(T, T), 0));
There = saturate(C.a * 1.25);
Shade = O.r; Rough = O.g; Metal = O.b;
Glows = Texture2DSampleGrad(EmissiveMap, EmissiveMapSampler, Uv, Dx, Dy).rgb;
Way = normalize(AlongX * N.x - AlongY * N.y + AlongZ * N.z + float3(0, 0, 0.00001));
Behind = 0;
return C.rgb;"""

# What an instance is told, and what stands there when nobody does.
A_FAR = (("Views", 12.0), ("Cell", 0.0833), ("AllRound", 0.0), ("Reach", 1.0))
A_TURN = (("Views", 16.0), ("Frames", 1.0), ("Wide", 16.0), ("Cell", 0.0625), ("CellHigh", 0.0625), ("Seconds", 0.0), ("Speed", 1.0), ("Reach", 1.0), ("High", 1.0), ("Tilt", 0.0))


def far_ways(g):
    """The nodes both have: what is known at the corners, and the means to hand it to the pixels."""
    S, T = unreal.MaterialPositionTransformSource, unreal.MaterialVectorCoordTransformSource
    W = unreal.MaterialVectorCoordTransform

    def inward(node, back=False):
        out = g.new(unreal.MaterialExpressionTransformPosition, -900, g.down(), transform_source_type=S.TRANSFORMPOSSOURCE_INSTANCE if back else S.TRANSFORMPOSSOURCE_WORLD,
                    transform_type=S.TRANSFORMPOSSOURCE_WORLD if back else S.TRANSFORMPOSSOURCE_INSTANCE)
        g.link(node, "", out, "")
        return out

    def turned(node, back=False):
        out = g.new(unreal.MaterialExpressionTransform, -900, g.down(), transform_source_type=T.TRANSFORMSOURCE_INSTANCE if back else T.TRANSFORMSOURCE_WORLD,
                    transform_type=W.TRANSFORM_WORLD if back else W.TRANSFORM_INSTANCE)
        g.link(node, "", out, "")
        return out

    def handed(node):
        out = g.new(unreal.MaterialExpressionVertexInterpolator, -500, g.down())
        g.link(node, "", out, "")
        return out

    def always(x, y, z):
        return g.new(unreal.MaterialExpressionConstant3Vector, -1300, g.down(), constant=unreal.LinearColor(x, y, z, 0))
    return inward, turned, handed, always


def far_graph(g, numbers, spot, seen, says, which=None):
    M, P = unreal.MaterialShadingModel, unreal.MaterialProperty
    inward, turned, handed, always = far_ways(g)
    m = g.m
    own = dict((name, (g.number(name, value), "")) for name, value in numbers)
    own["Mid"] = (g.color("Mid", (0, 0, 0)), "")
    at = inward(g.new(unreal.MaterialExpressionCameraPositionWS, -1300, g.down()))
    along = turned(g.new(unreal.MaterialExpressionCustom, -1300, g.down(), code="return ResolvedView.ViewForward;", inputs=[], output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, description="Which way the view looks"))
    lamp = g.new(unreal.MaterialExpressionShadowReplace, -900, g.down())
    for much, onto in ((0.0, "Default"), (1.0, "Shadow")):
        g.link(g.new(unreal.MaterialExpressionConstant, -1100, g.down(), r=much), "", lamp, onto)
    eye = g.hlsl(FAR_EYE, 3, "The eye, in its own space", At=(at, ""), Along=(along, ""), Lamp=(lamp, ""), Mid=own["Mid"], Reach=own["Reach"])
    corner = g.uvs(1)
    more = {"High": own["High"]} if "High" in own else {}
    stands = g.hlsl(spot, 3, "Where this corner goes", Eye=(eye, ""), Corner=(corner, ""), Mid=own["Mid"], Reach=own["Reach"], **more)
    # From where the mesh has it to there. The first without what is added, or it would chase itself.
    rest = g.new(unreal.MaterialExpressionWorldPosition, -900, g.down(), world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    goes = g.new(unreal.MaterialExpressionSubtract, -300, g.down())
    g.link(inward(g.hlsl(FAR_HERE, 3, "In this engine's own way", P=(stands, "")), back=True), "", goes, "A")
    g.link(rest, "", goes, "B")
    g.onto(goes, "", P.MP_WORLD_POSITION_OFFSET)
    pins = dict(own, Eye=(handed(eye), ""), Spot=(handed(stands), ""), AlongX=(handed(turned(always(1, 0, 0), back=True)), ""), AlongY=(handed(turned(always(0, 1, 0), back=True)), ""), AlongZ=(handed(turned(always(0, 0, 1), back=True)), ""))
    if which:
        clock = dict((name, own[name]) for name in ("Views", "Frames", "Wide", "Seconds", "Speed", "Mid"))
        place = g.new(unreal.MaterialExpressionTruncateLWC, -700, g.down()) if hasattr(unreal, "MaterialExpressionTruncateLWC") else None
        middle = inward(always(0, 0, 0), back=True)
        if place is not None:
            g.link(middle, "", place, "")
        pins["Which"] = (handed(g.hlsl(which, 3, "Which picture of the sheet", Eye=(eye, ""), Clock=(g.new(unreal.MaterialExpressionTime, -900, g.down()), ""), Stands=(place or middle, ""), Own=(g.new(unreal.MaterialExpressionPerInstanceRandom, -900, g.down()), ""), **clock)), "")
        for name in ("Views", "Frames", "Wide", "Seconds", "Speed"):
            del pins[name]
    for name, kind_ in (("BaseColorMap", "color"), ("NormalMap", "normal"), ("ORMMap", "orm"), ("EmissiveMap", "color")):
        pins[name] = (g.picture(name, kind_), "")
    node = g.hlsl(seen, 3, says, (("There", 1), ("Shade", 1), ("Rough", 1), ("Metal", 1), ("Behind", 1), ("Way", 3), ("Glows", 3)), **pins)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("tangent_space_normal", False)
    m.set_editor_property("shading_model", M.MSM_TWO_SIDED_FOLIAGE)
    through = g.number("Through", 0.0)
    g.onto(node, "", P.MP_BASE_COLOR)
    g.onto(node, "There", P.MP_OPACITY_MASK)
    g.onto(node, "Shade", P.MP_AMBIENT_OCCLUSION)
    g.onto(node, "Rough", P.MP_ROUGHNESS)
    g.onto(node, "Metal", P.MP_METALLIC)
    g.onto(node, "Way", P.MP_NORMAL)
    g.onto(node, "Behind", P.MP_PIXEL_DEPTH_OFFSET)
    g.onto(g.times(node, "", through), "", P.MP_SUBSURFACE_COLOR)
    g.onto(g.times(node, "Glows", g.number("Glow", 0.0)), "", P.MP_EMISSIVE_COLOR)
    g.onto(g.number("Shine", 0.5), "", P.MP_SPECULAR)


def grow_far(g):
    far_graph(g, A_FAR, FAR_SPOT, FAR_SEEN, "What three pictures have there")


def grow_turn(g):
    far_graph(g, A_TURN, TURN_SPOT, TURN_SEEN, "What the picture has there", TURN_WHICH)


FARS = {"Far": grow_far, "Turn": grow_turn}

# How much of the screen a thing fills whose half is as large as it is far off, by the engine's reckoning (ComputeBoundsScreenSize)
# for the 90 degrees across and 16 by 9 that a game usually has: near what relay-art's `metres` are of, 1,080 lines and 60 degrees.
SCREEN = 16.0 / 9.0


def stands_far(models):
    """Once all are here: what stands for one mesh becomes its last LOD, so that every copy of it, in a level, as foliage or by
    a rule, changes over by itself; what stands for a body or for many things is said, for a game to place."""
    by = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for facts in models:
        far = facts.get("far")
        at = "%s/%s" % (into, facts["name"])
        if not far or not asset_exists(at):
            continue
        mesh, metres = load(at), float(far["metres"])
        for picture in ("T_%s_BC" % facts["name"][3:],) if facts["name"].startswith("SM_") else ():
            # Made small its leaves would be under the line where it is cut.
            if asset_exists("%s/%s" % (into, picture)):
                holes_kept(load("%s/%s" % (into, picture)), 0.4 if far["is"] in ("impostor", "turning") else 0.5)
        if far["is"] == "whole":
            say("notes", "%s stands for %d things from %.0f m on, 1 draw for %d: Min Draw Distance %.0f on it, and Desired Max Draw Distance %.0f on them" % (facts["name"], len(far["of"]), metres, far["saves"]["draws"][0], metres * 100, metres * 105))
            continue
        whose = far["of"][0]
        near = "%s/%s" % (into, whose)
        one = load(near) if asset_exists(near) else None
        if one is None:
            say("notes", "%s stands for %s, which is not in %s: bring both, and it becomes its last LOD" % (facts["name"], whose, into))
            continue
        if not isinstance(one, unreal.StaticMesh):
            say("notes", "%s stands for %s from %.0f m on: a body has no such LOD, so draw a crowd that far off as one Instanced Static Mesh of it" % (facts["name"], whose, metres))
            continue
        if one.get_editor_property("nanite_settings").get_editor_property("enabled"):
            say("notes", "%s is Nanite, which draws no LOD, so %s is not on it: nanite: false brings it with its LODs and this one last" % (whose, facts["name"]))
            continue
        lods = 1 + next((len(m["lods"]) for m in models if m["name"] == whose), one.get_num_lods() - 1)
        whole = next((m["part"] for m in models if m["name"] == whose), "")
        said = "%s %s %d %s" % (facts["name"], facts["part"], lods, whole)
        if tag(one, "RelayFar") == said and one.get_num_lods() == lods + 1 and not ARGS.get("all"):
            continue
        got = by.set_lod_from_static_mesh(one, lods, mesh, 0, True)  # its slot is there from the second time on
        if got != lods:
            wrong(one, "%s did not become its LOD %d (the engine says %s)" % (facts["name"], lods, got))
            continue
        # Those before it at even steps from near by to there: the engine's own reckoning has some of them only after it.
        last = min(SCREEN * one.get_bounds().sphere_radius / (metres * 100), 0.5)
        if not by.set_lod_screen_sizes(one, [1.0] + [last ** ((k + 1.0) / (lods + 1.0)) for k in range(1, lods + 1)]):
            say("notes", "%s: from how far off each of its LODs is drawn could not be set; its last one is for %.0f m and more" % (whose, metres))
        tag(one, "RelayFar", said)
        touch(one)
        say("notes", "%s is the last LOD of %s, from about %.0f m on: %d triangles for %d, 1 draw for %d" % (facts["name"], whose, metres, far["saves"]["tris"][1], far["saves"]["tris"][0], far["saves"]["draws"][0]))

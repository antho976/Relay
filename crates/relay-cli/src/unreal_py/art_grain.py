# The last millimetre of a painted thing: a scratch, a thread, a pore. relay-art draws a tile of it for each
# material by code, and a painted set has a small picture that says which two of them lie at each place, how much
# of each and which way they run (relay-art's src/tex/grain.rs). All things share the tiles: one texture array a
# project, made here once, and the masters read it by the code below.

GRAIN = "/Game/Relay/T_ArtGrain"
# As grain::Laid::at has it. A pixel is as wide as its corner of the ground is large (what lies aslant is wider one
# way), six tenths of that as many frames see to the rest; where it holds more than a tile can show there is none.
# With `Second` the tiles lie by the second set of UVs, which is in metres (relay-art's `fine`): it is turned another way than the first, whose
# tangents the normal is in, so what leans is turned from the one to the other by how both go over the pixel. With `Rests` what is too fine to be
# seen makes the surface rougher: threads far off are dull, not smooth. Numbers 62 and 63 are the maker's own tiles.
FINE = """const float2 Size[COUNT] = { SIZES };
const float Lean2[COUNT] = { LEANS };
float2 DX = DX1, DY = DY1, From = UV;
float2x2 Round = float2x2(1, 0, 0, 1);
BRANCH if (Second > 0.5)
{
    From = UV2; DX = DX2; DY = DY2;
    float Det = DX1.x * DY1.y - DX1.y * DY1.x;
    float2 U = (DX2 * DY1.y - DY2 * DX1.y) * sign(Det), V = (DY2 * DX1.x - DX2 * DY1.x) * sign(Det);
    U = U / max(length(U), 1e-12);
    float2 W = float2(-U.y, U.x);
    W *= dot(W, V) < 0 ? -1 : 1;
    Round = float2x2(U, W);
}
float Wide = 0.6 * sqrt(abs(DX.x * DY.y - DX.y * DY.x)) * Metres;
float Much = Wide > 0 ? Strength * saturate((LOST - Wide) / (0.5 * LOST)) : 0;
float4 Out = float4(0, 0, 1, 0);
Spread = 0;
BRANCH if (Much > 0 || Rests > 0.5)
{
    float Side, High;
    Map.GetDimensions(Side, High);
    int4 Said = int4(Map.Load(int3(frac(UV) * Side, 0)) * 255 + 0.5);
    float Over = saturate((255 - 255 * Map.SampleLevel(MapSampler, UV, 0).a) / 254);
    float Large = Metres / exp2(0.25 * ((Said.r >> 6 << 2 | Said.g >> 6) - 8));
    float S, C;
    sincos(Said.b * (PI / 254), S, C);
    float2x2 Turn = float2x2(C, S, -S, C);
    float2 At = mul(Turn, From) * Large, X = mul(Turn, DX) * Large, Y = mul(Turn, DY) * Large;
    float4 Two[2] = { (float4)0, (float4)0 };
    float2 Lost = 0;
    for (int Lies = 0; Lies < 2; Lies++)
    {
        int Tile = (Lies ? Said.g : Said.r) & 63;
        BRANCH if (Tile > 0 && Tile <= COUNT && (Lies ? Over > 0.004 : Over < 0.996))
        {
            Two[Lies] = Tiles.SampleGrad(TilesSampler, float3(At / Size[Tile - 1], Tile - 1), X / Size[Tile - 1], Y / Size[Tile - 1]) * 255 - 128;
            Lost[Lies] = Lean2[Tile - 1];
        }
        else if (Tile > 61 && (Lies ? Over > 0.004 : Over < 0.996))
        {
            float2 Own = Tile == 62 ? OwnSize.xy : OwnSize.zw;
            Two[Lies] = (Tile == 62 ? Own1.SampleGrad(TilesSampler, At / Own, X / Own, Y / Own) : Own2.SampleGrad(TilesSampler, At / Own, X / Own, Y / Own)) * 255 - 128;
        }
    }
    float4 Is = lerp(Two[0], Two[1], Over) * Much;
    // A thread or two a pixel: half of what it leans by is seen; by four of them none is.
    if (Rests > 0.5)
        Spread = Strength * Strength * lerp(Lost.x, Lost.y, Over) * saturate(log2(max(Wide, 1e-7) / 0.00012) / 4);
    float2 Lean = float2(Is.r, -Is.g) / 127;
    Lean = float2(Lean.x * C - Lean.y * S, Lean.x * S + Lean.y * C);
    Out = float4(mul(Round, Lean), 1 + Is.b / 128, Is.a / 256);
}
return Out;"""
GRAIN_SETS = ((2, "GrainThirdUVs"), (3, "GrainFourthUVs"))
ROUGHER = "float R = clamp(Rough + Fine.a, 0.03, 1); return pow(R * R * R * R + Spread, 0.25);"
# Where one tile lies: light goes under the skin of a set, and not under the clothes in it.
ONLY = """float Side, High;
Map.GetDimensions(Side, High);
int4 Said = int4(Map.Load(int3(frac(UV) * Side, 0)) * 255 + 0.5);
float Over = saturate((255 - 255 * Map.SampleLevel(MapSampler, UV, 0).a) / 254);
int Is = int(Tile + 0.5);
return Is == 0 ? 1 : (1 - Over) * ((Said.r & 63) == Is ? 1 : 0) + Over * ((Said.g & 63) == Is ? 1 : 0);"""
LEANT = "return normalize(float3(Normal.xy + Fine.xy, Normal.z * sqrt(max(0.05, 1 - dot(Fine.xy, Fine.xy)))));"


def grain_library():
    if not tiles_here:
        tiles_here.append(bring_grain())
    return tiles_here[0]


tiles_here = []  # what this run found or made, once
tiles_new = []  # whether it had to make them from nothing: a master that stood on others has lost them


def bring_grain():
    """The tiles in the game: made the first time, and again when relay-art has drawn others. None without them."""
    said = ARGS.get("grain") or {}
    have = asset_exists(GRAIN)
    if said.get("why") and not have:
        say("notes", said["why"])
    if not said.get("tiles") or not have and not said.get("file"):
        return None
    if have and kind(load(GRAIN)) == "Texture2DArray" and not load(GRAIN).get_editor_property("never_stream"):
        at_once(load(GRAIN), (("never_stream", True),))
        touch(load(GRAIN))
    if have and (tag(load(GRAIN), "RelayGrain") == str(said["library"]) or not said.get("file")):
        return load(GRAIN)
    for file, name in ((said["none"], GRAIN + "_None"), (said["file"], GRAIN)):
        task = unreal.AssetImportTask()
        for key, value in dict(filename=file, destination_path=name.rsplit("/", 1)[0], destination_name=short(name), automated=True, replace_existing=True, save=False).items():
            task.set_editor_property(key, value)
        tools.import_asset_tasks([task])
    if asset_exists(GRAIN + "_None"):
        grain_picture(load(GRAIN + "_None"))
        touch(load(GRAIN + "_None"))
    array = load(GRAIN) if asset_exists(GRAIN) else None
    if kind(array) != "Texture2DArray":
        say("notes", "the fine tiles did not come in as one array of textures, so painted things are without their last millimetre")
        return None
    # How often a tile repeats is said in code, where what streams textures cannot see it: it kept 64 pixels of 512, and threads of half a
    # millimetre became ribs of a whole one. So all of it is always there, 20 MB a game.
    at_once(array, (("srgb", False), ("compression_settings", unreal.TextureCompressionSettings.TC_BC7), ("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD), ("never_stream", True)))
    tag(array, "RelayGrain", str(said["library"]))
    touch(array)
    say("renewed" if have else "new", short(GRAIN))
    if not have:
        tiles_new.append(True)
    return array


def grain_picture(asset, says=None):
    """Numbers and no picture: as they are, in one size, always there."""
    if says and tag(asset, "RelayGrainSays") != json.dumps(says, sort_keys=True):
        tag(asset, "RelayGrainSays", json.dumps(says, sort_keys=True))
        touch(asset)
    want = (("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP), ("srgb", False), ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS),
            ("never_stream", True), ("virtual_texture_streaming", False), ("filter", unreal.TextureFilter.TF_BILINEAR))
    changed = [(key, value) for key, value in want if asset.get_editor_property(key) != value]
    if changed:
        at_once(asset, changed)
        touch(asset)


def grain_of(material, beside, at):
    """For the instance of a painted material: its numbers, and the picture that says what lies where. A picture
    that came beside the model has its numbers with it."""
    said = material.get("grain")
    if not said and material["bare"] and asset_exists(at(beside + "_Grain")):
        said = dict(json.loads(tag(load(at(beside + "_Grain")), "RelayGrainSays") or "{}"), picture=beside + "_Grain")
    if not said or not said.get("picture") or "metres" not in said:
        return {}, {}
    if said.get("set", 1) > 3:
        say("notes", "%s: its fine tiles lie by UV set %d, and only sets 1 to 3 are read here, so it is without them; take a set of UVs it does not use from the model" % (material["name"], said["set"]))
        return {}, {}
    # What is in the game counts, though relay-art may be gone from this machine since.
    grain_library()
    if not asset_exists(GRAIN) or said["library"] > int(tag(load(GRAIN), "RelayGrain") or 0):
        return {}, {}
    numbers, maps = {"GrainMetres": said["metres"], "GrainStrength": said["strength"]}, {"GrainMap": at(said["picture"])}
    if said.get("second"):
        numbers.update(GrainSecond=1.0, GrainRests=1.0 if said.get("rests") else 0.0)
    own = said.get("own") or []
    if own:
        numbers["GrainOwnSize"] = (own[0]["metres"] + own[-1]["metres"])[:4]
        maps.update(("GrainOwn%d" % (n + 1), at(one["picture"])) for n, one in enumerate(own[:2]))
    return numbers, maps


def where_tile(new, link, number, uv):
    """1 where the tile the instance names lies (`SkinTile`), all over for none. None without the tiles."""
    if grain_library() is None:
        return None
    pins = []
    for name in ("UV", "Map", "Tile"):
        pins.append(unreal.CustomInput())
        pins[-1].set_editor_property("input_name", name)
    only = new(unreal.MaterialExpressionCustom, -500, 3400, code=ONLY, inputs=pins, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, description="Where it is skin")
    link(uv, "", only, "UV")
    link(new(unreal.MaterialExpressionTextureObjectParameter, -1500, 3400, parameter_name="GrainMap", texture=load(GRAIN + "_None", "texture"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), "", only, "Map")
    link(number("SkinTile", 0.0, 3550), "", only, "Tile")
    return only


def with_grain(new, link, number, uv, face, normal, rough):
    """The same three with the tiles on them, behind a switch of the instance: off, it costs nothing.
    `normal` is (node, pin). Without the tiles in the project nothing is added."""
    array = grain_library()
    if array is None:
        return face, normal, rough
    T, S, L = unreal.CustomMaterialOutputType, unreal.MaterialSamplerType, -1500
    said = ARGS["grain"]

    def code(text, out, description, y, *names, **more):
        pins = []
        for name in names:
            pins.append(unreal.CustomInput())
            pins[-1].set_editor_property("input_name", name)
        return new(unreal.MaterialExpressionCustom, -500, y, code=text, inputs=pins, output_type=out, description=description, **more)

    text = FINE.replace("COUNT", str(len(said["tiles"]))).replace("LOST", "%.4f" % said["lost"]).replace("SIZES", ", ".join("float2(%.4g, %.4g)" % tuple(t["metres"]) for t in said["tiles"])).replace("LEANS", ", ".join("%.4g" % t.get("leans", 0.0) for t in said["tiles"]))
    spread = unreal.CustomOutput()
    spread.set_editor_property("output_name", "Spread")
    spread.set_editor_property("output_type", T.CMOT_FLOAT1)
    fine = code(text, T.CMOT_FLOAT4, "Fine tiles", 2700, "UV", "UV2", "DX1", "DY1", "DX2", "DY2", "Map", "Tiles", "Own1", "Own2", "OwnSize", "Metres", "Strength", "Second", "Rests", additional_outputs=[spread])
    # The set in metres is the one after those the model has of its own: each further one behind a switch, so only who has it pays for it.
    second = new(unreal.MaterialExpressionTextureCoordinate, -1900, 3300, coordinate_index=1)
    for index, name in GRAIN_SETS:
        further = new(unreal.MaterialExpressionStaticSwitchParameter, -1700, 3200 + 100 * index, parameter_name=name, default_value=False)
        link(new(unreal.MaterialExpressionTextureCoordinate, -1900, 3300 + 100 * index, coordinate_index=index), "", further, "True")
        link(second, "", further, "False")
        second = further
    for of, last, y in ((uv, "1", 2700), (second, "2", 3300)):
        for name, cls, under in (("DX", unreal.MaterialExpressionDDX, 0), ("DY", unreal.MaterialExpressionDDY, 100)):
            change = new(cls, -1100, y + under)
            link(of, "", change, "")
            link(change, "", fine, name + last)
    link(second, "", fine, "UV2")
    link(uv, "", fine, "UV")
    link(new(unreal.MaterialExpressionTextureObjectParameter, L, 2700, parameter_name="GrainMap", texture=load(GRAIN + "_None", "texture"), sampler_type=S.SAMPLERTYPE_LINEAR_COLOR), "", fine, "Map")
    link(new(unreal.MaterialExpressionTextureObjectParameter, L, 2950, parameter_name="GrainTiles", texture=array, sampler_type=S.SAMPLERTYPE_LINEAR_COLOR), "", fine, "Tiles")
    for n in (1, 2):
        link(new(unreal.MaterialExpressionTextureObjectParameter, L, 3300 + 150 * n, parameter_name="GrainOwn%d" % n, texture=load(GRAIN + "_None", "texture"), sampler_type=S.SAMPLERTYPE_LINEAR_COLOR), "", fine, "Own%d" % n)
    link(new(unreal.MaterialExpressionVectorParameter, L, 3750, parameter_name="GrainOwnSize", default_value=unreal.LinearColor(1, 1, 1, 1)), "RGBA", fine, "OwnSize")
    link(number("GrainSecond", 0.0, 3300), "", fine, "Second")
    link(number("GrainRests", 0.0, 3450), "", fine, "Rests")
    link(number("GrainMetres", 1.0, 3000), "", fine, "Metres")
    link(number("GrainStrength", 1.0, 3150), "", fine, "Strength")

    def part(y, **which):
        e = new(unreal.MaterialExpressionComponentMask, -300, y, **dict(dict(r=False, g=False, b=False, a=False), **which))
        link(fine, "", e, "")
        return e

    def switch(on, pin, off, off_pin, y):
        e = new(unreal.MaterialExpressionStaticSwitchParameter, 0, y, parameter_name="Grain", default_value=False)
        link(on, pin, e, "True")
        link(off, off_pin, e, "False")
        return e

    toned = new(unreal.MaterialExpressionMultiply, -150, 2600)
    link(face, "", toned, "A")
    link(part(2600, b=True), "", toned, "B")
    leant = code(LEANT, T.CMOT_FLOAT3, "Leant by the tiles", 2850, "Normal", "Fine")
    link(normal[0], normal[1], leant, "Normal")
    link(fine, "", leant, "Fine")
    held = code(ROUGHER, T.CMOT_FLOAT1, "Rougher by the tiles", 3050, "Rough", "Fine", "Spread")
    link(rough, "", held, "Rough")
    link(fine, "", held, "Fine")
    link(fine, "Spread", held, "Spread")
    return switch(toned, "", face, "", 2600), (switch(leant, "", normal[0], normal[1], 2850), ""), switch(held, "", rough, "", 3050)

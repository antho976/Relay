# The last millimetre of a painted thing: a scratch, a thread, a pore. relay-art draws a tile of it for each
# material by code, and a painted set has a small picture that says which two of them lie at each place, how much
# of each and which way they run (relay-art's src/tex/grain.rs). All things share the tiles: one texture array a
# project, made here once, and the masters read it by the code below.

GRAIN = "/Game/Relay/T_ArtGrain"
# As grain::Laid::at has it. A pixel is as wide as its corner of the ground is large (what lies aslant is wider one
# way), six tenths of that as many frames see to the rest; where it holds more than a tile can show there is none.
FINE = """const float2 Size[COUNT] = { SIZES };
float Wide = 0.6 * sqrt(abs(DX.x * DY.y - DX.y * DY.x)) * Metres;
float Much = Wide > 0 ? Strength * saturate((LOST - Wide) / (0.5 * LOST)) : 0;
float4 Out = float4(0, 0, 1, 0);
BRANCH if (Much > 0)
{
    float Side, High;
    Map.GetDimensions(Side, High);
    int4 Said = int4(Map.Load(int3(frac(UV) * Side, 0)) * 255 + 0.5);
    float Over = saturate((255 - 255 * Map.SampleLevel(MapSampler, UV, 0).a) / 254);
    float Large = Metres / exp2(0.25 * ((Said.r >> 6 << 2 | Said.g >> 6) - 8));
    float S, C;
    sincos(Said.b * (PI / 254), S, C);
    float2x2 Turn = float2x2(C, S, -S, C);
    float2 At = mul(Turn, UV) * Large, X = mul(Turn, DX) * Large, Y = mul(Turn, DY) * Large;
    float4 Two[2] = { (float4)0, (float4)0 };
    for (int Lies = 0; Lies < 2; Lies++)
    {
        int Tile = (Lies ? Said.g : Said.r) & 63;
        BRANCH if (Tile > 0 && Tile <= COUNT && (Lies ? Over > 0.004 : Over < 0.996))
            Two[Lies] = Tiles.SampleGrad(TilesSampler, float3(At / Size[Tile - 1], Tile - 1), X / Size[Tile - 1], Y / Size[Tile - 1]) * 255 - 128;
    }
    float4 Is = lerp(Two[0], Two[1], Over) * Much;
    float2 Lean = float2(Is.r, -Is.g) / 127;
    Out = float4(Lean.x * C - Lean.y * S, Lean.x * S + Lean.y * C, 1 + Is.b / 128, Is.a / 256);
}
return Out;"""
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
    at_once(array, (("srgb", False), ("compression_settings", unreal.TextureCompressionSettings.TC_BC7), ("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)))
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
    # What is in the game counts, though relay-art may be gone from this machine since.
    grain_library()
    if not asset_exists(GRAIN) or said["library"] > int(tag(load(GRAIN), "RelayGrain") or 0):
        return {}, {}
    return {"GrainMetres": said["metres"], "GrainStrength": said["strength"]}, {"GrainMap": at(said["picture"])}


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

    def code(text, out, description, y, *names):
        pins = []
        for name in names:
            pins.append(unreal.CustomInput())
            pins[-1].set_editor_property("input_name", name)
        return new(unreal.MaterialExpressionCustom, -500, y, code=text, inputs=pins, output_type=out, description=description)

    text = FINE.replace("COUNT", str(len(said["tiles"]))).replace("LOST", "%.4f" % said["lost"]).replace("SIZES", ", ".join("float2(%.4g, %.4g)" % tuple(t["metres"]) for t in said["tiles"]))
    fine = code(text, T.CMOT_FLOAT4, "Fine tiles", 2700, "UV", "DX", "DY", "Map", "Tiles", "Metres", "Strength")
    for name, cls, y in (("DX", unreal.MaterialExpressionDDX, 2700), ("DY", unreal.MaterialExpressionDDY, 2800)):
        change = new(cls, -1100, y)
        link(uv, "", change, "")
        link(change, "", fine, name)
    link(uv, "", fine, "UV")
    link(new(unreal.MaterialExpressionTextureObjectParameter, L, 2700, parameter_name="GrainMap", texture=load(GRAIN + "_None", "texture"), sampler_type=S.SAMPLERTYPE_LINEAR_COLOR), "", fine, "Map")
    link(new(unreal.MaterialExpressionTextureObjectParameter, L, 2950, parameter_name="GrainTiles", texture=array, sampler_type=S.SAMPLERTYPE_LINEAR_COLOR), "", fine, "Tiles")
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
    rougher = new(unreal.MaterialExpressionAdd, -200, 3050)
    link(rough, "", rougher, "A")
    link(part(3050, a=True), "", rougher, "B")
    held = new(unreal.MaterialExpressionClamp, -100, 3050, min_default=0.03, max_default=1.0)
    link(rougher, "", held, "")
    return switch(toned, "", face, "", 2600), (switch(leant, "", normal[0], normal[1], 2850), ""), switch(held, "", rough, "", 3050)

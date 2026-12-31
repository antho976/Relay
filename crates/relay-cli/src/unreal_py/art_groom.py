# Hair by the strand: relay-art writes it beside a figure's .glb (crates/relay-art/src/groom/abc.rs), and the engine's own Groom
# draws it, finer than any strip. What comes of it, beside the mesh SK_X:
#   GR_X          the strands, each point with its own width and colour
#   GRB_X         what holds each root to the skin of SK_X
#   MI_X_Groom    how they shine, of M_Art_Groom
#   BP_X          the figure to put in a level: the mesh, its strands on it, and LODSync, which has both change at one distance
#   SK_X_Guides   the guides of what swings, as a mesh on the same bones: from it each guide in GR_X takes its weights, so long
#                 hair goes by the bones its strips go by, in every clip. It is in no level and nothing else needs it
# Strips and strands are never drawn together: the strips of the mesh's first version have a slot of their own, which BP_X alone
# leaves empty (M_Art_Unseen), and the sparser versions' strips the slot `.._Far`. The strands are only drawn at the first. SK_X by
# itself is as ever, with its strips at any distance: a game takes the one or the other.
# Runs before import_art.py, which calls it.

GROOM_PLUGINS = 'Unreal draws hair by the strand with its plugins "Groom" and "Alembic Groom Importer" (Edit, Plugins; in the .uproject HairStrands and AlembicHairImporter; restart). They are off here, so %s has its strips of hair alone, coarser near by. Switch them on and bring it again'

# The engine keeps the roots of colours and gives them back as they are. Hair is darker by itself than a head of it, and what the
# engine's many hairs scatter is reckoned lighter than relay-art draws it: `Richer` and `Bright` were measured against its pictures.
GROOM_COLOR = """float3 C = Kept * Kept * Tint;
float Most = max(max(C.r, C.g), max(C.b, 1e-4));
return saturate(Bright * pow(Most, Deeper) * pow(C / Most, Richer) * (1 - Rooted * pow(1 - saturate(Along), 1.5)));"""
A_GROOM = (("Bright", 1.05), ("Deeper", 1.0), ("Richer", 0.95), ("Rooted", 0.0))

# Which way one hair runs, this much beside the way it is drawn (across 1 along). The engine takes a hair's light out of the sky from one
# single direction, square to the hair and towards the eye: a coat whose hairs all lie towards the eye has it from the ground or from nowhere,
# and was black in patches in the shade. Each hair has its own, another in every frame, or a coat in the shade is salt and pepper.
GROOM_WAY = """float2 Off = frac(Seed * float2(97.13, 57.31) + View.StateFrameIndexMod8 * float2(0.7548777, 0.5698403)) * 2 - 1;
return normalize(float3(Off.x * Loose, 1, Off.y * Loose));"""

# A coat has its layers under the strands, and its file only as many as are wanted over them (groom/abc.rs, `thinned`). The shade
# at their roots is drawn in (`Rooted`) and not reckoned through a grid of its own for every frame.


def grow_groom(g):
    M, P = unreal.MaterialShadingModel, unreal.MaterialProperty
    g.m.set_editor_property("shading_model", M.MSM_HAIR)
    g.m.set_editor_property("two_sided", True)
    own = dict((name, (g.number(name, value), "")) for name, value in A_GROOM)
    hair = g.new(unreal.MaterialExpressionHairAttributes, -900, g.down())
    tint = g.color("Color", (1, 1, 1))
    g.onto(g.hlsl(GROOM_COLOR, 3, "Each strand's own colour", Kept=(hair, "BaseColor"), Tint=(tint, ""), Along=(hair, "U"), **own), "", P.MP_BASE_COLOR)
    g.onto(g.hlsl(GROOM_WAY, 3, "Hairs that do not all lie alike", Seed=(hair, "Seed"), Loose=(g.number("Loose", 0.0), "")), "", P.MP_NORMAL)
    g.onto(g.hlsl("return Rough + Softer * dot(Kept * Kept * Tint, float3(0.2126, 0.7152, 0.0722));", 1, "Light hair hands light on further", Rough=(g.number("Rough", 0.5), ""), Softer=(g.number("Softer", 0.0), ""), Kept=(hair, "BaseColor"), Tint=(tint, "")), "", P.MP_ROUGHNESS)
    g.onto(g.number("Shine", 0.3), "", P.MP_SPECULAR)
    g.onto(g.number("Through", 1.0), "", P.MP_CUSTOM_DATA0)
    edit.set_material_usage(g.m, unreal.MaterialUsage.MATUSAGE_HAIR_STRANDS)


def grow_unseen(g):
    g.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    g.onto(g.number("There", 0.0), "", unreal.MaterialProperty.MP_OPACITY_MASK)


GROOMS = {"Groom": grow_groom, "Unseen": grow_unseen}


def groom_ready():
    """Whether both plugins are there: the one that draws strands, and the one that reads them."""
    on = unreal.PluginBlueprintLibrary.get_enabled_plugin_names() if hasattr(unreal, "PluginBlueprintLibrary") else ["AlembicHairImporter"]
    return hasattr(unreal, "GroomAsset") and hasattr(unreal, "GroomImportOptions") and "AlembicHairImporter" in [str(name) for name in on]


# Some things about hair by the strand are the whole game's to say and no asset's, so they are told and not set. By the engine's own the sky
# lights hair from one side alone, the eye's: up to half again too light in open shade, black where that side is. From all round it is right, and
# four rays a pixel for it look as sixteen do at a third of the time. And its grid for shade has cells of 3 mm: a beast of a bear's size fills
# all there are of them, and every eighth frame a piece of its coat stands without shade. With 8 mm that is gone, and 3 ms with it.
# And hair has its light from Lumen's probes in the world alone, never from its rays along the screen, and those see nothing nearer than the diagonal of their
# grid, 1.8 m. It has a price, seen on a wall in the shade, and is the one of these to be weighed: a hound's white throat over sunlit ground was two fifths as light as Blender's, and with a finer grid three fifths, nearly as light as its strips.
HAIR_ASKS = (
    ("r.HairStrands.SkyLighting.IntegrationType", "1", "or its coat is another colour in the shade than its strips farther off, and black in places"),
    ("r.HairStrands.SkyLighting.SampleCount", "4", "a third of the time that takes"),
    ("r.HairStrands.Voxelization.Virtual.VoxelWorldSize", "0.8", "or a large beast's coat flickers near by"),
    ("r.Lumen.ScreenProbeGather.RadianceCache.ClipmapWorldExtent", "500", "with Lumen, or no light comes back to its coat from ground and walls nearer than 2 m; its price is blotches on walls in the first seconds, two to four times as strong, so look at your own rooms first"),
    ("r.Lumen.ScreenProbeGather.RadianceCache.NumClipmaps", "6", "so that the last one still reaches as far"),
)
HAIR_NOTE = "%s wants of the project what no asset can say, and nothing of it was set. Under [SystemSettings] in Config/DefaultEngine.ini: %s"


def project_leaves_out():
    """Those of `HAIR_ASKS` that the project says nothing about; what the editor has just now may only be its own quality."""
    config, told = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_config_dir()), ""
    for name in os.listdir(config) if os.path.isdir(config) else ():
        if name.startswith("Default") and name.endswith(".ini"):
            with open(os.path.join(config, name), encoding="utf-8", errors="ignore") as lines:
                told += "".join("\n" + line.strip().lower() for line in lines)
    return [ask for ask in HAIR_ASKS if "\n" + ask[0].lower() not in told]


def groom_look(said):
    """What the first groom, the head's or the coat, says of all."""
    first = said["groups"][0]
    shine, wet = first["shine"], first["wet"]
    # `Shine` is of the light that comes back with no colour: under a sky more of it is a grey film over all the hair, and what
    # is under that was made half as light to look right. Judged against a daylight sky, not a studio's lamps.
    values = {"Rough": max(0.12, min(0.8, 0.35 / max(shine, 0.05) ** 0.6 * (1 - 0.45 * wet))), "Shine": min(1.0, 0.09 * shine + 0.5 * wet), "Bright": 1.05, "Richer": 0.95, "Rooted": 0.0}
    if first["coat"]:
        values.update(Rough=0.85, Shine=0.05, Bright=1.05, Richer=0.35, Rooted=0.7)  # a brown bear is a red one otherwise
    if first.get("own"):
        # By a maker's own numbers, and nothing lies under it. Held against Blender's hair shader on balls of dark, brown, grey and white fur, in
        # the sun, across it, under a sky, before a wall, under a roof and by a lamp in a room; the strips farther off (`Loose` of art_fur.py) likewise.
        values.update(Rough=max(0.2, 0.6 - 0.35 * wet), Softer=0.12, Loose=1.0, Shine=min(1.0, 0.25 * shine + 0.4 * wet), Bright=0.8, Deeper=0.737, Richer=0.82, Rooted=0.0)
    return values


def groom_instance(path, said):
    had = load(path) if asset_exists(path) else None
    values = groom_look(said)
    word = json.dumps(values, sort_keys=True)
    if had is not None and had.get_editor_property("parent") is not None:  # without one it holds nothing that somebody changed
        if tag(had, "RelaySays") == word:
            our_parent("Groom")
            answer["unchanged"].append(short(path))
            return had
        # Held against what was set then: a number that is new since is nobody's change.
        was = json.loads(tag(had, "RelayLooks") or "{}")
        if not tag(had, "RelaySays") or was != shown_by(had, {"numbers": was.get("numbers", {}), "maps": {}}):
            say("kept", "%s, which was changed in Unreal" % short(path))
            return had
    mi = had or tools.create_asset(short(path), path.rsplit("/", 1)[0], unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    edit.set_material_instance_parent(mi, our_parent("Groom"))
    for name, value in values.items():
        edit.set_material_instance_scalar_parameter_value(mi, name, value)
    edit.update_material_instance(mi)
    tag(mi, "RelaySays", word)
    tag(mi, "RelayLooks", json.dumps(shown_by(mi, {"numbers": values, "maps": {}})))
    touch(mi)
    answer["renewed" if had else "new"].append(short(path))
    return mi


def read_strands(path, said):
    """The groom asset, made or read anew where it stands: what refers to it keeps hold of it."""
    ask = unreal.AssetImportTask()
    for key, value in dict(filename=said["file"], destination_path=path.rsplit("/", 1)[0], destination_name=short(path), automated=True, save=False, replace_existing=True, options=unreal.GroomImportOptions()).items():
        ask.set_editor_property(key, value)
    tools.import_asset_tasks([ask])
    made = unreal.load_asset(path) if asset_exists(path) else None
    return made if kind(made) == "GroomAsset" and len(made.get_editor_property("hair_groups_info")) == len(said["groups"]) else None


SWING_NODES = ("FGetGroomAssetDataflowNode_v2", "FGroomAssetToCollectionDataflowNode", "FTransferGeometrySkinWeightsDataflowNode", "FDataflowCollectionSetSkinningSkeletalMesh", "FGroomAssetTerminalDataflowNode_v2")
SWING_DEFORMER = "/HairStrands/Deformers/DG_GuidesSkinning"
STIFF = "the strands of %s go with its head alone and do not swing by its bones as its strips do: %s"


def bones_of(mesh):
    names = unreal.SkeletonModifier()
    names.set_skeletal_mesh(mesh)
    return [str(name) for name in names.get_all_bone_names()]


def guide_mesh(mesh, said, folder):
    """The guides as a mesh on the figure's own skeleton."""
    file, skeleton = said["guides"]["file"], mesh.get_editor_property("skeleton")
    name = os.path.splitext(os.path.basename(file))[0]
    path = "%s/%s" % (folder, name)
    if asset_exists(path):
        why = renew(path, name, file)
        if why:
            raise RuntimeError("%s: %s" % (name, why))
        answer["renewed"].append(name)
    else:
        plain = plain_pipeline(skeleton, False)
        plain.get_editor_property("mesh_pipeline").set_editor_property("create_physics_asset", False)
        bring_new(file, folder, plain, {}, {short(package(skeleton)): package(skeleton)})
    return load(path)


def by_its_bones(mesh, groom, said, folder):
    """Each guide of what swings on the bones of the figure's hair. None, or why not."""
    by = unreal.get_editor_subsystem(unreal.DataflowScriptingSubsystem) if hasattr(unreal, "DataflowScriptingSubsystem") else None
    if by is None or not hasattr(unreal, "DataflowBlueprintLibrary") or unreal.load_asset(SWING_DEFORMER) is None:
        return "this engine cannot be told of it by a script; 5.9 can"
    guides = guide_mesh(mesh, said, folder)
    if bones_of(mesh) != bones_of(guides):  # a weight says its bone by its place among them
        return "its guides came with other bones than it has"
    graph = by.set_dataflow_from_template(groom, "")
    if graph is None:
        return "the engine made no graph for it"
    at = {}
    for i, node in enumerate(SWING_NODES):
        at[node] = str(by.add_node(graph, "", node, "", unreal.Vector2D(300 * i, 0)).get_editor_property("path"))
    get, collect, weigh, whose, end = (at[node] for node in SWING_NODES)
    by.set_node_properties(graph, collect, {"CurvesType": "Guides"})
    by.set_node_properties(graph, weigh, {"SkeletalMesh": guides.get_path_name(), "LODIndex": "0"})
    by.set_node_properties(graph, whose, {"SkeletalMesh": mesh.get_path_name(), "LODIndex": "0"})
    for a, b in ((get + ".GroomAsset", collect + ".GroomAsset"), (collect + ".Collection", weigh + ".Collection"), (weigh + ".Collection", whose + ".Collection"), (whose + ".Collection", end + ".GuidesCollection")):
        by.add_link(graph, a, b)
    # Named to it, or it keeps no weights.
    for key in ("BoneIndicesKey", "BoneWeightsKey"):
        by.add_link_with_new_pin(graph, "%s.%s" % (weigh, key), end)
    by.set_dataflow_terminal(groom, end)
    unreal.DataflowBlueprintLibrary.regenerate_asset_from_dataflow(groom)
    physics = list(groom.get_editor_property("hair_groups_physics"))
    for i, one in enumerate(physics):
        solver = one.get_editor_property("solver_settings")
        solver.set_editor_property("enable_deformation", bool(said["groups"][i].get("guides")))
        one.set_editor_property("solver_settings", solver)
        physics[i] = one
    groom.set_editor_property("hair_groups_physics", physics)
    return None


def as_far_as(groom, mesh_lods, mi, said):
    """Its versions are the mesh's: whole at the first, and none where strips take over."""
    groups = []
    for i, _ in enumerate(groom.get_editor_property("hair_groups_info")):
        coat = bool(said["groups"][i]["coat"])
        lods = []
        for at in range(mesh_lods):
            one = unreal.HairLODSettings()
            for key, value in dict(curve_decimation=1.0, vertex_decimation=1.0, angular_threshold=0.0, screen_size=[1.0, 0.5, 0.25, 0.125][min(at, 3)], thickness_scale=1.0, visible=at == 0, geometry_type=unreal.GroomGeometryType.STRANDS).items():
                one.set_editor_property(key, value)
            lods.append(one)
        of = unreal.HairGroupsLOD()
        of.set_editor_property("lods", lods)
        groups.append(of)
    groom.set_editor_property("hair_groups_lod", groups)
    groom.set_editor_property("lod_mode", unreal.GroomLODMode.MANUAL)
    drawn = list(groom.get_editor_property("hair_groups_rendering"))
    for i, one in enumerate(drawn):
        shade = one.get_editor_property("shadow_settings")
        # A coat over layers has its shade drawn in. One of a maker's own hairs has nothing under it: with no grid for its shade it is one flat white.
        shade.set_editor_property("voxelize", not said["groups"][i]["coat"] or bool(said["groups"][i].get("own")))
        if said["groups"][i].get("own"):
            # At half of the engine's own 1 grey fur lit from the side was a quarter too light and white by half: a coat hardly shaded itself. At 4 a bear's
            # long coat in open shade had three quarters of the light that Blender's rays find in the same hairs; at 2 it has five sixths, and in the sun nine tenths.
            shade.set_editor_property("hair_shadow_density", 2.0)
        one.set_editor_property("shadow_settings", shade)
        drawn[i] = one
    groom.set_editor_property("hair_groups_rendering", drawn)
    slot = unreal.HairGroupsMaterial()
    slot.set_editor_property("material", mi)
    groom.set_editor_property("hair_groups_materials", [slot])  # one of no name: all groups are of it


def far_strips(mesh, hairy):
    """Strips of the sparser versions in slots of their own, of the same look; how many versions the mesh has."""
    by = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    many = by.get_lod_count(mesh)
    if many < 2 or not hasattr(by, "set_section_material_slot"):
        return 1
    names = [slot for slot, _ in slots(mesh)]
    for slot in hairy:
        far = slot + "_Far"
        looks_ = dict(slots(mesh))[slot]
        if far not in names:
            by.add_material_slot(mesh, far, looks_ or "")
            touch(mesh)
        elif dict(slots(mesh))[far] != looks_ and looks_:
            put_on(mesh, {far: load(looks_, "material")})
            touch(mesh)
        for lod in range(1, many):
            for section in range(by.get_num_sections(mesh, lod)):
                if by.get_lod_material_slot(mesh, lod, section) == names.index(slot):
                    by.set_section_material_slot(mesh, lod, section, far)
                    touch(mesh)
    return many


def whole_figure(path, mesh, groom, binding, hairy, swings):
    """BP_X, once: afterwards it is the game's own, and only what it is of is looked after."""
    names = [slot for slot, _ in slots(mesh)]
    order, by, lib_ = json.dumps([names, hairy]), unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem), unreal.SubobjectDataBlueprintFunctionLibrary
    leave_out = lambda part_: part_.set_editor_property("override_materials", [our_parent("Unseen") if name in hairy else None for name in names])
    if asset_exists(path):
        bp = load(path)
        # What it leaves out it knows by its place among the slots, and a new file may have others.
        old = tag(bp, "RelaySlots")
        if kind(bp) == "Blueprint" and swings and tag(bp, "RelaySwings") != "yes":  # made before its strands could swing
            for handle in by.k2_gather_subobject_data_for_blueprint(bp):
                part_ = lib_.get_object_for_blueprint(lib_.get_data(handle), bp)
                if kind(part_) == "GroomComponent" and part_.get_editor_property("mesh_deformer") is None:
                    part_.set_editor_property("mesh_deformer", unreal.load_asset(SWING_DEFORMER))
            unreal.BlueprintEditorLibrary.compile_blueprint(bp)
            tag(bp, "RelaySwings", "yes")
            touch(bp)
        if kind(bp) != "Blueprint" or old in ("", order):
            answer["unchanged"].append(short(path))
            return
        for handle in by.k2_gather_subobject_data_for_blueprint(bp):
            part_ = lib_.get_object_for_blueprint(lib_.get_data(handle), bp)
            if kind(part_) == "SkeletalMeshComponent":
                leave_out(part_)
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        tag(bp, "RelaySlots", order)
        touch(bp)
        answer["renewed"].append(short(path))
        return
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", unreal.Actor)
    bp = tools.create_asset(short(path), path.rsplit("/", 1)[0], unreal.Blueprint, factory)
    top = by.k2_gather_subobject_data_for_blueprint(bp)[0]

    def part(cls, name, under):
        ask = unreal.AddNewSubobjectParams()
        for key, value in dict(parent_handle=under, new_class=cls, blueprint_context=bp).items():
            ask.set_editor_property(key, value)
        handle, why = by.add_new_subobject(ask)
        if not lib_.is_handle_valid(handle):
            raise RuntimeError("no %s could be added to %s: %s" % (name, short(path), why))
        by.rename_subobject(handle, name)
        return handle, lib_.get_object_for_blueprint(lib_.get_data(handle), bp)

    body, mesh_ = part(unreal.SkeletalMeshComponent, "Mesh", top)
    mesh_.set_editor_property("skeletal_mesh_asset", mesh)
    leave_out(mesh_)
    _, hair = part(unreal.GroomComponent, "Groom", body)
    hair.set_editor_property("groom_asset", groom)
    hair.set_editor_property("binding_asset", binding)
    if swings:
        hair.set_editor_property("mesh_deformer", unreal.load_asset(SWING_DEFORMER))
    _, together = part(unreal.LODSyncComponent, "LODSync", top)
    pair = []
    for name, how in (("Mesh", unreal.SyncOption.DRIVE), ("Groom", unreal.SyncOption.PASSIVE)):
        one = unreal.ComponentSync()
        one.set_editor_property("name", name)
        one.set_editor_property("sync_option", how)
        pair.append(one)
    together.set_editor_property("components_to_sync", pair)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    tag(bp, "RelaySlots", order)
    tag(bp, "RelaySwings", "yes" if swings else "no")
    touch(bp)
    say("new", short(path))


def strands(mesh, facts, folder):
    """All of it, for a figure that has strands."""
    said = facts.get("strands")
    if not said:
        return
    if not groom_ready():
        say("notes", GROOM_PLUGINS % mesh.get_name())
        return
    plain = facts["name"][3:] if facts["name"].startswith("SK_") else facts["name"]
    at = lambda front: "%s/%s_%s" % (folder, front, plain)
    began = time.time()
    # The layers of a coat are not strips: they stay under the strands.
    is_strips = lambda one: one.get("kind") == "Hair" or one.get("kind") == "Fur" and one.get("Strips", 1.0) > 0
    # A maker's own file says by name which of its materials are the strips of these strands.
    hairy = [m["name"] for m in facts["materials"] if (is_strips(m.get("special") or {}) or m["name"] in said.get("strips", [])) and m["name"] in dict(slots(mesh))]
    many = far_strips(mesh, hairy)
    mi = groom_instance("%s/MI_%s_Groom" % (folder, plain), said)
    path = at("GR")
    had = unreal.load_asset(path) if asset_exists(path) else None
    word = "%s %d %s" % (said["md5"], many, DRAWN["Groom"])
    if had is not None and kind(had) != "GroomAsset":
        say("failed", "%s is there and is a %s: the strands were not brought" % (path, kind(had)))
        return
    fresh = had is None or tag(had, "RelayStrands") != word or bool(ARGS.get("all"))
    groom = had
    if fresh:
        groom = read_strands(path, said)
        if groom is None:
            say("failed", "%s: the engine read no strands out of %s" % (short(path), os.path.basename(said["file"])))
            return
        as_far_as(groom, many, mi, said)
        why = by_its_bones(mesh, groom, said, folder) if said.get("guides") else None
        if why:
            say("notes", STIFF % (mesh.get_name(), why))
        tag(groom, "RelaySwings", "" if why or not said.get("guides") else "yes")
        tag(groom, "RelayStrands", word)
        touch(groom)
    answer["unchanged" if not fresh else "renewed" if had else "new"].append(short(path))
    path = at("GRB")
    binding = unreal.load_asset(path) if asset_exists(path) else None
    held = "%s %s" % (word, facts["part"])
    if binding is None or tag(binding, "RelayStrands") != held or ARGS.get("all"):
        was = binding is not None
        if was:
            # Told of a property, the engine reckons it anew. By its own build() the hair is off the head until the editor is started again.
            binding.set_editor_property("groom", groom)
            binding.set_editor_property("target_skeletal_mesh", mesh)
        else:
            binding = unreal.GroomLibrary.create_new_groom_binding_asset_with_path(path, groom, mesh, 100, None, 0)
        if binding is None:
            say("failed", "%s: the roots of its hair could not be bound to the skin of %s" % (short(path), mesh.get_name()))
            return
        tag(binding, "RelayStrands", held)
        touch(binding)
        answer["renewed" if was else "new"].append(short(path))
    else:
        answer["unchanged"].append(short(path))
    whole_figure(at("BP"), mesh, groom, binding, hairy, tag(groom, "RelaySwings") == "yes")
    checked.setdefault(mesh.get_name(), {})["strands"] = {"strands": said["strands"], "points": said["points"], "file_mb": round(os.path.getsize(said["file"]) / 1e6, 2), "seconds": round(time.time() - began, 1)}
    far = "and its strips from its second version on" if many > 1 else "at every distance (its file has no sparser versions, or this editor cannot part their strips from the first's)"
    asks = project_leaves_out() if had is None and any(group.get("own") for group in said["groups"]) else ()
    if asks:
        say("notes", HAIR_NOTE % ("BP_" + plain, ", ".join("%s=%s (%s)" % ask for ask in asks)))
    say("notes", "BP_%s is %s with its hair by the strand near by %s: put that one in a level. %s alone has strips at every distance. A game that shows it needs the plugin Groom (HairStrands)" % (plain, mesh.get_name(), far, mesh.get_name()))

# What a place needs of run_art.py's stand-in editor, and what is held of it: materials that relay-art's export only
# names (covers, leaves, water, falls, a sky), instances, lights, fog and a level of its own. Names and traps are
# those of UE 5.9.0's sources; as there, what is not listed does not exist.
#   an empty actor has no component, and one is added through the subobject subsystem    SubobjectDataSubsystem.cpp, AddNewSubobject
#   a tag is a name, of 1023 letters at most                                            NameTypes.h, NAME_SIZE
#   shading by one layer of water without its node does not compile                     HLSLMaterialTranslator.cpp
import json, math, os, struct

import stand_in_59 as newer

NAMES_LONG = 1023


def add(g):
    """The classes and names, put among those run_art.py has."""
    Obj, nodes, names, fake = g["Obj"], g["nodes"], g["names"], g["fake"]
    plain = lambda *keys: dict.fromkeys(keys)

    class Part(g["SceneComponent"]):
        """A component with the properties it is said to have, and the setters that are functions there."""
        have = ()

        def __init__(self):
            Obj.__init__(self, at="Town:part%d" % id(self), mobility="STATIC", **plain(*self.have))
            self.said = {}

        def set_mobility(self, how):
            self.mobility = how

    def says(name):
        return lambda self, *what: self.said.__setitem__(name, what)

    class StaticMeshComponent(g["StaticMeshComponent"], Part):
        have = ("static_mesh", "affect_distance_field_lighting", "world_position_offset_disable_distance")

        def __init__(self):
            Part.__init__(self)

        def set_static_mesh(self, mesh):
            assert isinstance(mesh, g["StaticMesh"])
            self.static_mesh = mesh
        set_material, set_cast_shadow, set_collision_enabled = says("material"), says("shadow"), says("collision")

    class InstancedStaticMeshComponent(StaticMeshComponent):
        def __init__(self):
            StaticMeshComponent.__init__(self)
            self.all, self.own, self.wide = [], {}, 0
        set_cull_distances = says("cull")

        def get_instance_count(self):
            return len(self.all)

        def clear_instances(self):
            self.all, self.own = [], {}

        def add_instances(self, transforms, returns, world_space=False, update_navigation=True):
            assert world_space is True and all(isinstance(t.rotation, newer.Quat) for t in transforms)
            self.all += list(transforms)

        def set_num_custom_data_floats(self, n):
            self.wide = n

        def set_custom_data_value(self, at, which, value, now=False):
            assert at < len(self.all) and which < self.wide, "a number there is no room for"
            self.own[at, which] = value
            return True

    class DirectionalLightComponent(Part):
        have = ("light_source_angle", "atmosphere_sun_light", "volumetric_scattering_intensity")
        set_intensity, set_light_color = says("lux"), says("color")

    class SkyLightComponent(Part):
        have = ("real_time_capture", "lower_hemisphere_is_black")
        recapture_sky = says("recaptured")

    class ExponentialHeightFogComponent(Part):
        have = ("fog_density", "fog_height_falloff", "fog_inscattering_luminance", "directional_inscattering_luminance", "directional_inscattering_exponent", "directional_inscattering_start_distance", "fog_max_opacity",
                "start_distance", "fog_cutoff_distance", "enable_volumetric_fog", "volumetric_fog_scattering_distribution", "volumetric_fog_distance", "second_fog_data")

        def __init__(self):
            Part.__init__(self)
            self.second_fog_data = Obj(fog_density=0.0, fog_height_falloff=0.2, fog_height_offset=0.0)

    class LocalFogVolumeComponent(Part):
        have = ("radial_fog_extinction", "height_fog_extinction", "height_fog_falloff", "height_fog_offset", "fog_phase_g", "fog_albedo", "fog_emissive")

    class LocalLightComponent(Part):
        have = ("intensity_units", "attenuation_radius", "cast_shadows", "specular_scale")
        set_intensity, set_light_color = says("candela"), says("color")

    class PointLightComponent(LocalLightComponent):
        have = LocalLightComponent.have + ("source_radius",)

    class RectLightComponent(LocalLightComponent):
        have = LocalLightComponent.have + ("source_width", "source_height")

    class CameraComponent(Part):
        have = ("field_of_view",)

    class Actor(g["Actor"]):
        of = ()

        def __init__(self, at, turn):
            Obj.__init__(self, tags=[])
            self.at, self.turn, self.size, self.label, self.folder = at, turn, newer.Vector(1, 1, 1), type(self).__name__, None
            self.parts = [part() for part in self.of]

        def set_editor_property(self, key, value):
            assert key != "tags" or all(len(str(t)) <= NAMES_LONG for t in value), "a name is no longer than %d letters" % NAMES_LONG
            Obj.set_editor_property(self, key, value)

        def get_path_name(self):
            return "Town:%s.%d" % (self.label, id(self))

        def get_components_by_class(self, cls):
            return [c for c in self.parts if isinstance(c, cls)]

        def set_actor_label(self, label):
            self.label = label

        def set_folder_path(self, path):
            self.folder = path

        def get_actor_location(self):
            return self.at

        def get_actor_rotation(self):
            return self.turn

        def set_actor_location(self, at, sweep, teleport):
            self.at = at

        def set_actor_rotation(self, turn, teleport):
            self.turn = turn

        def set_actor_location_and_rotation(self, at, turn, sweep, teleport):
            self.at, self.turn = at, turn

        def set_actor_scale3d(self, size):
            self.size = size

    kinds = {}
    for name, parts in (("StaticMeshActor", (StaticMeshComponent,)), ("DirectionalLight", (DirectionalLightComponent,)), ("SkyLight", (SkyLightComponent,)), ("ExponentialHeightFog", (ExponentialHeightFogComponent,)),
                        ("LocalFogVolume", (LocalFogVolumeComponent,)), ("CameraActor", (CameraComponent,)), ("SkyAtmosphere", ()), ("PointLight", (PointLightComponent,)), ("RectLight", (RectLightComponent,)), ("PostProcessVolume", ())):
        kinds[name] = type(name, (Actor, g["StaticMeshActor"]) if name == "StaticMeshActor" else (Actor,), {"of": parts})

    # PostProcessVolume.h, Scene.h: each setting beside the one that says it counts.
    set_ = ("auto_exposure_method", "auto_exposure_bias", "auto_exposure_bias_curve", "auto_exposure_min_brightness", "auto_exposure_max_brightness", "auto_exposure_low_percent", "auto_exposure_high_percent",
            "local_exposure_highlight_contrast_scale", "local_exposure_shadow_contrast_scale", "bloom_intensity", "vignette_intensity")

    def volume(self, at, turn):
        Actor.__init__(self, at, turn)
        self.unbound, self.settings = False, Obj(**plain(*(set_ + tuple("override_" + key for key in set_))))
    kinds["PostProcessVolume"].__init__ = volume

    actors, state = g["actors"], g["state"]

    def spawn(cls, at, turn, mesh=None):
        actor = cls(at, turn)
        if mesh is not None:
            actor.parts[0].static_mesh = mesh
        actors.append(actor)
        state["dirty"].add(state.get("map", "/Game/Maps/Town"))
        return actor

    def gather(actor):
        return [Obj(of=actor, valid=True)]

    def add_new(asked):
        c = asked.new_class()
        asked.parent_handle.of.parts.append(c)
        return Obj(of=c, valid=True), ""

    def switched(path, made):
        assert not state["dirty"], "the engine would ask what to do with the changes"
        if made:
            g["keep"](path, g["World"]())
        state["map"], state["levels"] = path, state.get("levels", {})
        state["levels"][state.get("was", "/Game/Maps/Town")] = list(actors)
        state["was"] = path
        actors[:] = state["levels"].get(path, [])
        return True

    def save_level():
        g["saved"].append(state["map"])
        state["dirty"].clear()
        return True

    subs = g["SUBSYSTEMS"]
    subs["actors"].__dict__.update(spawn_actor_from_class=spawn, spawn_actor_from_object=lambda mesh, at, turn: spawn(kinds["StaticMeshActor"], at, turn, mesh), destroy_actor=lambda a: actors.remove(a) or True)
    subs["level"].__dict__.update(new_level=lambda path: switched(path, True), load_level=lambda path: switched(path, False), save_current_level=save_level)
    subs["editor"].__dict__["get_editor_world"] = lambda: Obj(get_outermost=lambda: Obj(get_name=lambda: state.get("map", "/Game/Maps/Town")))
    subs["meshes"].__dict__.update(get_lod_build_settings=lambda mesh, lod: Obj(use_full_precision_u_vs=False), set_lod_build_settings=lambda mesh, lod, build: mesh.__dict__.__setitem__("build", build))
    made = [0]

    def rot_from(x):
        made[0] += 1
        turn = newer.Rotator()
        turn.x = x
        return turn

    fake.__dict__.update(kinds)
    fake.__dict__.update((c.__name__, c) for c in (Actor, StaticMeshComponent, InstancedStaticMeshComponent, DirectionalLightComponent, SkyLightComponent, ExponentialHeightFogComponent, LocalFogVolumeComponent, CameraComponent, LocalLightComponent, PointLightComponent, RectLightComponent))
    fake.__dict__.update(LightUnits=names("CANDELAS", "LUMENS", "EV", "UNITLESS"), AutoExposureMethod=names("AEM_HISTOGRAM", "AEM_BASIC", "AEM_MANUAL"), CSVImportType=names("ECSV_CURVE_FLOAT"), RichCurveInterpMode=names("RCIM_LINEAR"),
                         CSVImportSettings=lambda: Obj(import_type=None, import_curve_interp_mode=None), CSVImportFactory=lambda: Obj(automated_import_settings=None))
    # The curve of the exposure comes in as a file of numbers by a factory of its own.
    fake.__dict__["AssetImportTask"] = lambda: Obj(filename="", destination_path="", destination_name="", automated=False, replace_existing=False, save=False, options=None, factory=None)
    tools, models = fake.AssetToolsHelpers.get_asset_tools(), fake.AssetToolsHelpers.get_asset_tools().import_asset_tasks
    curves = lambda tasks: [g["keep"]("%s/%s" % (t.destination_path, t.destination_name), g["Asset"]()) for t in tasks if t.factory] or models(tasks)
    fake.AssetToolsHelpers.__dict__["get_asset_tools"] = lambda: Obj(import_asset_tasks=curves, create_asset=tools.create_asset)
    fake.Paths.__dict__["project_intermediate_dir"] = lambda: g["STEPS"]
    fake.__dict__.setdefault("SystemLibrary", Obj()).__dict__["get_console_variable_int_value"] = lambda name: 1
    fake.__dict__.update(
        SubobjectDataSubsystem="subobjects", get_engine_subsystem={"subobjects": Obj(k2_gather_subobject_data_for_instance=gather, add_new_subobject=add_new)}.__getitem__,
        SubobjectDataBlueprintFunctionLibrary=Obj(is_handle_valid=lambda h: h.valid, get_data=lambda h: h, get_object=lambda d: d.of), AddNewSubobjectParams=lambda: Obj(parent_handle=None, new_class=None),
        MathLibrary=Obj(make_rot_from_x=rot_from, find_look_at_rotation=lambda a, b: rot_from(newer.Vector(b.x - a.x, b.y - a.y, b.z - a.z))),
        ComponentMobility=names("STATIC", "MOVABLE"), CollisionEnabled=names("NO_COLLISION"), MaterialDomain=names("MD_SURFACE", "MD_DEFERRED_DECAL"), TextureAddress=names("TA_CLAMP", "TA_WRAP"), NaniteShapePreservation=names("NONE", "PRESERVE_AREA"), CustomOutput=lambda: Obj(output_name=None, output_type=None))
    for of, more in (("MaterialShadingModel", ("MSM_SINGLE_LAYER_WATER", "MSM_UNLIT")), ("CustomMaterialOutputType", ("CMOT_FLOAT1", "CMOT_FLOAT3")), ("TextureCompressionSettings", ("TC_HDR",))):
        fake.__dict__[of].__dict__.update((n, n) for n in more)
    fake.MaterialProperty.__dict__.update((n, n) for n in ("MP_WORLD_POSITION_OFFSET", "MP_SPECULAR"))
    fake.__dict__.update(nodes(
        MaterialExpressionDDX=(), MaterialExpressionDDY=(), MaterialExpressionWorldPosition=(), MaterialExpressionTruncateLWC=(), MaterialExpressionVertexNormalWS=(), MaterialExpressionTime=(), MaterialExpressionPerInstanceCustomData=("data_index", "const_default_value"),
        MaterialExpressionConstantBiasScale=("bias", "scale"), MaterialExpressionAppendVector=(), MaterialExpressionTextureObjectParameter=("parameter_name", "texture", "sampler_type"), MaterialExpressionComponentMask=("r", "g", "b", "a"),
        MaterialExpressionSingleLayerWaterMaterialOutput=(), MaterialExpressionTextureCoordinate=("coordinate_index",), MaterialExpressionCustom=("code", "inputs", "output_type", "additional_outputs", "description")))
    # Where a point lay before anything moved it, and a way turned from one space into another (MaterialExpressionLocalPosition.h, MaterialExpressionTransform.h).
    fake.__dict__.update(PositionIncludedOffsets=names("INCLUDE_OFFSETS", "EXCLUDE_OFFSETS"), MaterialVectorCoordTransformSource=names("TRANSFORMSOURCE_TANGENT", "TRANSFORMSOURCE_LOCAL", "TRANSFORMSOURCE_WORLD"),
                         MaterialVectorCoordTransform=names("TRANSFORM_TANGENT", "TRANSFORM_LOCAL", "TRANSFORM_WORLD"))
    fake.__dict__.update(nodes(MaterialExpressionLocalPosition=("included_offsets",), MaterialExpressionTransform=("transform_source_type", "transform_type"), MaterialExpressionConstant3Vector=("constant",)))
    ball = g["keep"]("/Engine/EngineSky/SM_SkySphere", g["StaticMesh"]())
    ball.box = Obj(origin=newer.Vector(), box_extent=newer.Vector(163840., 163840., 163840.))


def look(g):
    """The steps `vale`, `barer_vale`, and what stands in the level after each."""
    Obj, world, actors, state, saved, tags, check, run, near = [g[k] for k in ("Obj", "world", "actors", "state", "saved", "tags", "check", "run", "near")]
    fake, STEPS = g["fake"], g["STEPS"]
    g["begin"](9)
    add(g)
    called = lambda label: [a for a in actors if a.label == label]
    labels = lambda: sorted(a.label for a in actors)
    ours = lambda name: world["/Game/Vale/MI_" + name]
    short = lambda path: path.rsplit("/", 1)[-1]

    # The files alone: what it is, and how to have it. A sky's picture is only brought where it is wanted.
    said = run("vale", place=None)
    check(said["ok"] and "Vale is a place: 2 things, 3 copies and a sky" in " ".join(said["notes"]) and actors == [] and "/Game/Vale/T_Vale_Sky" not in [p for p in world if "Sky" in p and tags[p].get("RelaySays")], said)

    # Its materials: each kind its own graph, with the export's numbers and pictures.
    check([short(ours(n).parent.path) for n in ("Rock", "Fern", "Pool", "Falls")] == ["M_Art_Cover", "M_Art_Plant", "M_Art_Water", "M_Art_Falls"], [ours(n).parent.path for n in ("Rock", "Fern", "Pool", "Falls")])
    rock, fern, pool, falls = [ours(n).values for n in ("Rock", "Fern", "Pool", "Falls")]
    check(rock["BaseMetres"] == 3.2 and rock["Over1From"] == 0.5 and rock["Over2Metres"] == 0.0 and rock["Seed"] == 7.0 and rock["BaseBC"] is world["/Game/Vale/T_Crag_BC"] and rock["Over1N"] is world["/Game/Vale/T_Moss_N"] and "Color" not in rock and "BaseColorMap" not in rock, sorted(rock))
    check((world["/Game/Vale/T_Crag_BC"].srgb, world["/Game/Vale/T_Crag_N"].compression_settings, world["/Game/Vale/T_Crag_ORM"].compression_settings) == (True, "TC_NORMALMAP", "TC_MASKS"), "a tile's pictures as what they are")
    check(near([fern["Through"], fern["Front"], fern["Other"].g], [0.4, 0.6, 0.5]) and fern["Sway"] > 5 and fern["Color"].g > 0 and pool["RippleMetres"] == 4.0 and pool["Absorb"].r > pool["Absorb"].g > 0 and pool["Scatter"].g > 0 and falls["WhiteN"] is world["/Game/Vale/T_Falls_N"], [fern, pool, falls])
    M = lambda way: world["/Game/Relay/M_Art_" + way]
    check((M("Water").shading_model, M("Falls").blend_mode, M("Falls").translucency_lighting_mode, M("Plant").shading_model, M("Cover").tangent_space_normal, M("Cover").used_with_nanite) == ("MSM_SINGLE_LAYER_WATER", "BLEND_TRANSLUCENT", "TLM_SURFACE_PER_PIXEL_LIGHTING", "MSM_TWO_SIDED_FOLIAGE", False, True), "how they are shaded")
    check(all("MP_NORMAL" in M(w).pins for w in ("Cover", "Water", "Falls")) and all(p in M("Plant").pins for p in ("MP_WORLD_POSITION_OFFSET", "MP_OPACITY_MASK", "MP_NORMAL")) and [e.cls.name for e in M("Water").nodes].count("MaterialExpressionSingleLayerWaterMaterialOutput") == 1, "their pins")
    # A shoal's moves its points and says how they face then, by the numbers of the export.
    sea = run("shoal", place=None)
    fish = world["/Game/Sea/MI_Shoal"]
    check(sea["ok"] and "wrong" not in sea and short(fish.parent.path) == "M_Art_Shoal" and near([fish.values[k] for k in ("Beat", "Waves", "Snout", "Middle", "Tail", "Long", "Around", "Drift", "Upright")], [3.9, 1.1, 0.004, 0.003, 0.02, 0.2, -0.4, 0.06, 1.0]), sea)
    check("MP_WORLD_POSITION_OFFSET" in M("Shoal").pins and M("Shoal").pins["MP_NORMAL"][0].cls.name == "MaterialExpressionTransform" and M("Shoal").tangent_space_normal is False and M("Shoal").used_with_nanite, "a shoal swims: %s" % sorted(M("Shoal").pins))
    # Every input of the HLSL is fed and every one that it is fed is read in it.
    for way in ("Cover", "Plant", "Water", "Falls", "Shoal"):
        for e in [e for e in M(way).nodes if e.cls.name == "MaterialExpressionCustom"]:
            pins = [i.input_name for i in e.inputs]
            check(sorted(e.fed) == sorted(pins) and all(p in e.code for p in pins), "%s: %s, fed %s" % (way, pins, sorted(e.fed)))
            os.makedirs(os.path.join(STEPS, "hlsl"), exist_ok=True)
            kinds = {}
            for i in e.inputs:
                kinds[i.input_name] = shaped(e.fed[i.input_name])
            with open(os.path.join(STEPS, "hlsl", way + ".json"), "w") as f:
                json.dump({"code": e.code, "inputs": kinds, "gives": e.output_type, "more": [[o.output_name, o.output_type] for o in e.additional_outputs]}, f)
    mesh = world["/Game/Vale/SM_Fern"]
    check(mesh.nanite_settings.enabled and mesh.nanite_settings.shape_preservation == "PRESERVE_AREA" and not world["/Game/Vale/SM_Pool"].nanite_settings.enabled and world["/Game/Vale/SM_Pool"].build.use_full_precision_u_vs, "leaves keep their mass, water its places")

    # In a level of its own. A fern as small as ferns are stops no feet and is not drawn from afar.
    whole = run("vale", place="/Game/Maps/Vale")
    check(whole["ok"] and state["map"] == "/Game/Maps/Vale" and saved[-1] == "/Game/Maps/Vale" and state["dirty"] == set(), whole)
    check(labels() == sorted(["SM_Rock", "SM_Pool", "Vale_SM_Fern", "Vale_Sun", "Vale_Sky", "Vale_SkyLight", "Vale_Fog", "Vale_Mist_1", "Vale_Eye", "Vale_Look"]), labels())
    many = called("Vale_SM_Fern")[0].parts[0]
    check(many.static_mesh is mesh and [round(t.translation.x, 1) for t in many.all] == [0.0, 100.0, 200.0] and near([many.all[1].scale3d.z, many.all[1].rotation.w], [1.1, 1.0]) and near([many.own[2, 0], many.own[2, 1]], [0.8, 1.05]) and many.said["collision"] == ("NO_COLLISION",) and many.said["cull"] == (22000, 30000), "its copies")
    stone = called("SM_Rock")[0]
    check(near((stone.at.x, stone.at.y, stone.at.z), (500, -300, 20)) and near([stone.turn.q.z, stone.turn.q.w], [0.6, 0.8]) and stone.folder == "Vale", "a rock where the recipe has it")
    sun, fog = called("Vale_Sun")[0], called("Vale_Fog")[0].parts[0]
    check(near([sun.turn.x.x, sun.turn.x.z], [-0.7, -0.5]) and sun.parts[0].said["lux"] == (5.0,) and near([sun.parts[0].said["color"][0].b], [0.6]) and sun.parts[0].atmosphere_sun_light is False, "the sun")
    check(near([fog.fog_density, fog.second_fog_data.fog_density, called("Vale_Fog")[0].at.z], [0.006, 0.08, -190.0]) and fog.enable_volumetric_fog is True, "the fog")
    dome = called("Vale_Sky")[0].parts[0].said["material"][1]
    picture = world["/Game/Vale/T_Vale_Sky"]
    check(short(dome.parent.path) == "M_Art_Sky" and dome.parent.is_sky and dome.values["Sky"] is picture and near([dome.values["Sun"].r], [0.7]) and (picture.compression_settings, picture.srgb, picture.never_stream) == ("TC_HDR", False, True), "the sky")
    eye = called("Vale_Eye")[0]
    check(eye.parts[0].field_of_view == 65.0 and near([eye.turn.x.x, eye.turn.x.y], [1100, -7500]), "the eye")

    again = run("vale", place="/Game/Maps/Vale")
    check(again["ok"] and "the place Vale" in again["unchanged"] and "new" not in again and len(actors) == 10, again)
    # A rock somebody moved stays; what is gone from the recipe goes; new copies come.
    stone.at = newer.Vector(900, 0, 0)
    state["dirty"].clear()
    barer = run("barer_vale", place="/Game/Maps/Vale")
    check(barer["ok"] and stone.at.x == 900 and not called("SM_Pool") and many.get_instance_count() == 2 and "stand where somebody put them" in " ".join(barer["kept"]) and barer["checked"]["Vale"]["removed"] == 1, barer)
    back = run("vale", place="/Game/Maps/Vale", all=True)
    check(back["ok"] and called("SM_Rock")[0].at.x == 500 and called("SM_Pool") and many.get_instance_count() == 3, back)
    # Copies somebody erased.
    del many.all[0]
    kept = run("vale", place="/Game/Maps/Vale")
    check("somebody added or erased" in " ".join(kept["kept"]) and many.get_instance_count() == 2, kept)

    # In the open level, which has a sun of its own and is not saved.
    state["dirty"].clear()
    fake.get_editor_subsystem("level").new_level("/Game/Maps/Mine")
    theirs = fake.DirectionalLight(newer.Vector(), newer.Rotator())
    actors.append(theirs)
    open_ = run("vale", place=True)
    check(open_["ok"] and not called("Vale_Sun") and called("Vale_Sky") and "has its own sun (DirectionalLight)" in " ".join(open_["notes"]) and "/Game/Maps/Mine" not in saved and "/Game/Maps/Mine" in state["dirty"] and "is not saved" in " ".join(open_["notes"]), open_)
    refused = run("vale", place="/Game/Maps/Vale")
    check(not refused["ok"] and "save it first" in refused["failed"][0] and state["map"] == "/Game/Maps/Mine", refused)
    state["dirty"].clear()
    none = run("vale", place=True, scenes=[])
    check("no world.place() is beside these files" in none["failed"][0], none)

    # Marks: a decal over what stands there, no shot hits them, and each of a sheet is one to throw.
    g["begin"](9)
    fake.get_editor_subsystem("level").new_level("/Game/Maps/Wall")
    state["dirty"].clear()
    wall = run("wall", place=True)
    check(wall["ok"] and sorted(labels()) == ["SM_Wall", "SM_Wall_Marks_Blood"] and set(("M_Art_Decal", "MI_Marks_Blood", "MI_Marks_Blood_1", "MI_Marks_Blood_2")) <= set(wall["new"]) and "Sort Triangles" not in " ".join(wall.get("notes", [])), wall)
    (blood,), (stone,) = called("SM_Wall_Marks_Blood"), called("SM_Wall")
    check(blood.parts[0].said.get("collision") == ("NO_COLLISION",) and "collision" not in stone.parts[0].said, "what is hit is the wall")
    whole, second, parent = [world[p] for p in ("/Game/Wall/MI_Marks_Blood", "/Game/Wall/MI_Marks_Blood_2", "/Game/Relay/M_Art_Decal")]
    cell = lambda mi: [getattr(mi.values["Cell"], k) for k in "rgba"]
    check(world["/Game/Wall/SM_Wall_Marks_Blood"].static_materials[0].material_interface is whole and (cell(whole), cell(second)) == ([0.0, 0.0, 1.0, 1.0], [0.5, 0.0, 0.5, 1.0]), "all of a sheet on the mesh, one mark in each of the others")
    check(whole.values["BaseColorMap"] is world["/Game/Wall/T_Blood_BC"] and whole.values["UseRoughnessMap"] == 1.0 and "Emissive" not in whole.values, sorted(whole.values))
    check((parent.material_domain, parent.blend_mode) == ("MD_DEFERRED_DECAL", "BLEND_TRANSLUCENT") and set(parent.pins) >= set(("MP_BASE_COLOR", "MP_OPACITY", "MP_NORMAL", "MP_ROUGHNESS")) and not set(parent.pins) & set(("MP_EMISSIVE_COLOR", "MP_AMBIENT_OCCLUSION")), sorted(parent.pins))
    again = run("wall", place=True)
    check(again["ok"] and "new" not in again and "renewed" not in again, again)


def shaped(e):
    """How many numbers a node gives, or that it is a picture."""
    name = e.cls.name[len("MaterialExpression"):]
    if name == "TextureObjectParameter":
        return "picture"
    if name in ("DDX", "DDY"):
        return shaped(e.fed[""])
    if name == "AppendVector" and all(x.cls.name == "MaterialExpressionTextureCoordinate" for x in e.fed.values()):
        return 4
    if name == "Multiply":
        # As wide as the wider of the two.
        return max(shaped(x) for x in e.fed.values())
    return {"ScalarParameter": 1, "Time": 1, "ComponentMask": 1, "Constant": 1, "TextureCoordinate": 2}.get(name, 3)

# import_art.py in a real editor: a character in, placed in a level and played by a sequence, then in again
# with one clip and one picture changed and a clip more, and all the rest run_art.py does with a stand-in.
#
# The test `what_a_real_editor_makes_of_it` of unreal_art_tests.rs makes a scratch project and starts an editor
# without a window on it:
#   RELAY_UE_ENGINE=/path/to/UE_5.9.0 cargo test -p relay-cli --bin relay what_a_real_editor -- --ignored --nocapture
# It sets RELAY_ART_STEPS (the folder with the steps) and RELAY_ART_PY (unreal_py). By hand, in an editor that has
# a scratch project open: set both in os.environ, then exec this file. It writes to /Game/Man, /Game/Alone,
# /Game/Props, /Game/Skins, /Game/Doll, /Game/Real, /Game/Maps and /Game/Scenes, so never run it in a game.
# What it finds is in <steps>/result.json, line by line: held, and what did not.
import contextlib, io, json, math, os, shutil, struct, traceback, zlib
import unreal

STEPS, SRC = os.environ["RELAY_ART_STEPS"], os.environ["RELAY_ART_PY"]
told = {"engine": unreal.SystemLibrary.get_engine_version(), "held": [], "failed": [], "answers": {}}


words = {"__name__": "__main__"}  # what the importer's scripts name, for their sums


def write():
    with open(os.path.join(STEPS, "result.json"), "w") as out:
        json.dump(told, out, indent=1)


def check(cond, what):
    told["held" if cond else "failed"].append(what)
    write()


def parts():
    """What the tool sends, in its own order, as unreal_art.rs has it: a part added there is tried here too."""
    with open(os.path.join(SRC, "..", "unreal_art.rs")) as rust:
        line = next(l for l in rust if l.startswith("const PY_IMPORT_ART"))
    own = [(piece.split("/")[-1],) for piece in line.split('"') if piece.endswith(".py")]
    assert len(own) > 5 and own[-1] == ("import_art.py",), own
    return [("common.py",), ("..", "rig_frame.py")] + own


def run(step, **more):
    with open(os.path.join(STEPS, step, "plan.json")) as plan:
        plan = json.load(plan)
    for own, source in plan["step"]:
        shutil.copyfile(own, source)
    plan.update(more)
    code = "ARGS_JSON = %r\n%s" % (json.dumps(plan), "\n".join(open(os.path.join(SRC, *at)).read() for at in parts()))
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        exec(compile(code, "import_art.py", "exec"), words)
    answer = json.loads([l for l in out.getvalue().splitlines() if l.startswith("RELAY_JSON:")][-1][len("RELAY_JSON:"):])
    told["answers"][step + ("*" if more else "")] = answer
    write()
    return answer


def top(path):
    """How high the hand is at the end of a clip, in metres above where it rests: which movement is in it."""
    clip = unreal.load_asset(path)
    options = unreal.AnimPoseEvaluationOptions()
    at = lambda t: unreal.AnimPoseExtensions.get_bone_pose(unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, t, options), "hand_r", unreal.AnimPoseSpaces.LOCAL).translation
    return round((at(clip.get_play_length()) - at(0.0)).length() / 100.0, 2)


def tests():
    man = "/Game/Man/"
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    levels.new_level("/Game/Maps/Town")
    first = run("first")
    check(first["ok"], "a first import is whole")
    check(sorted(first.get("new", [])) == ["A_Man_About", "A_Man_Take", "MI_Man", "M_Art", "SK_Man", "SK_Man_PhysicsAsset", "SK_Man_Skeleton", "T_Man_BC", "T_Man_N", "T_Man_ORM"], "it makes these and no more: %s" % first.get("new"))
    check((top(man + "A_Man_Take"), top(man + "A_Man_About")) == (0.4, 0.2), "each movement is in its own clip")
    kept = unreal.InterchangeManager.get_interchange_manager_scripted().get_asset_import_data(unreal.load_asset(man + "SK_Man")).get_pipelines()
    check(len(kept) == 1 and isinstance(kept[0], unreal.InterchangeGenericAssetsPipeline), "no pipeline of Relay's stays in the asset: %s" % kept)
    t = unreal.load_asset(man + "T_Man_N")
    check(t.get_editor_property("compression_settings") == unreal.TextureCompressionSettings.TC_NORMALMAP and not t.get_editor_property("srgb"), "a normal map is one")

    # Another map that has him, and then the one that stays open.
    place = lambda: unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_object(unreal.load_asset(man + "SK_Man"), unreal.Vector(0, 0, 0))
    levels.new_level("/Game/Maps/Hall")
    place()
    levels.save_current_level()
    levels.load_level("/Game/Maps/Town")
    actor = place()
    actor.set_actor_label("Penitent")
    scene = unreal.AssetToolsHelpers.get_asset_tools().create_asset("LS_Rise", "/Game/Scenes", unreal.LevelSequence, unreal.LevelSequenceFactoryNew())
    binding = unreal.MovieSceneSequenceExtensions.add_possessable(scene, actor)
    section = unreal.MovieSceneTrackExtensions.add_section(unreal.MovieSceneBindingExtensions.add_track(binding, unreal.MovieSceneSkeletalAnimationTrack))
    params = section.get_editor_property("params")
    params.set_editor_property("animation", unreal.load_asset(man + "A_Man_Take"))
    section.set_editor_property("params", params)
    unreal.EditorAssetLibrary.save_loaded_asset(scene, False)
    levels.save_current_level()
    shown = lambda: actor.get_components_by_class(unreal.SkeletalMeshComponent)[0].get_skeletal_mesh_asset()

    same = run("same")
    check(same["ok"] and "renewed" not in same and "new" not in same and same.get("saved") == 0, "the same file changes nothing")
    check(same["holds"]["in the open level"] == 1 and same["holds"]["sequences"] == ["/Game/Scenes/LS_Rise"] and same["holds"]["maps"] == ["/Game/Maps/Hall"] and same["holds"]["others"] == 0, "what holds on to it is seen: %s" % same["holds"])
    second = run("second")
    check(second["ok"] and sorted(second.get("renewed", [])) == ["A_Man_About", "T_Man_BC"] and second.get("new") == ["A_Man_Hold"], "one clip and one picture are renewed, and the new clip comes")
    check((top(man + "A_Man_Take"), top(man + "A_Man_About"), top(man + "A_Man_Hold")) == (0.4, 0.35, 0.1), "no clip is in another's place")
    everything = run("second", all=True)
    check(everything["ok"] and (top(man + "A_Man_Take"), top(man + "A_Man_About"), top(man + "A_Man_Hold")) == (0.4, 0.35, 0.1), "nor when all of it is renewed")
    check(shown() == unreal.load_asset(man + "SK_Man") and unreal.MovieSceneTrackExtensions.get_sections(unreal.MovieSceneBindingExtensions.get_tracks(binding)[0])[0].get_editor_property("params").get_editor_property("animation") == unreal.load_asset(man + "A_Man_Take"), "the placed actor and the sequence still have him")
    levels.load_level("/Game/Maps/Town")
    actor = next(a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors() if a.get_actor_label() == "Penitent")
    check(actor.get_components_by_class(unreal.SkeletalMeshComponent)[0].get_skeletal_mesh_asset() is not None, "and has him when the map is loaded again")

    without = run("without")
    check(without["ok"] and "A_Man_About" in " ".join(without.get("gone_from_file", [])) and top(man + "A_Man_About") == 0.35, "a clip gone from the file is named and stays")
    refused = run("another_skeleton")
    check("hand_r hangs from spine_01 there and from lowerarm_r in the file" in " ".join(refused.get("failed", [])) and refused.get("saved") == 0, "bones with other parents are refused")
    check(run("one_more_bone")["ok"], "one more bone is taken")
    actor.get_components_by_class(unreal.SkeletalMeshComponent)[0].set_skeletal_mesh_asset(None)
    check("Penitent" in " ".join(run("first").get("empty_before", [])), "an actor that stood empty before is named")

    # As the engine brings it, with no tool: what the renaming and the materials have to live with.
    with open(os.path.join(STEPS, "alone", "plan.json")) as plan:
        plan = json.load(plan)
    for own, source in plan["step"]:
        shutil.copyfile(own, source)
    task = unreal.AssetImportTask()
    for key, value in dict(filename=plan["step"][0][1], destination_path="/Game/Alone", automated=True, replace_existing=True, save=True).items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    told["engine_names"] = sorted(str(p) for p in task.get_editor_property("imported_object_paths"))
    # Where the engine puts them: a project's own settings may sort them into folders.
    clip = next(p for p in told["engine_names"] if "SK_Man_Anim" in p).split(".")[0]
    two = run("no_more_alone")
    check(two["ok"] and top(clip) == 0.4 and "A_Man_About" in two["new"], "a clip that was alone keeps its asset when there are two: %s" % clip)

    door = run("door")
    check(door["ok"] and door["checked"]["SM_Door"]["collision"] == 1, "a prop comes with its collision")
    wider = run("wider_door")
    check(wider["ok"] and wider.get("renewed", [])[:1] == ["SM_Door"] and wider["checked"]["SM_Door"]["collision"] == 1, "and again, in its new size")

    # Veil, glass, wax, lacquer, velvet, leaf, ember and hair: each has a parent that compiles and is shaded so.
    lamp = run("lamp")
    check(lamp["ok"] and not lamp.get("wrong"), "materials that are more than a surface compile: %s" % lamp.get("wrong"))
    for slot, model in (("Veil", "MSM_TWO_SIDED_FOLIAGE"), ("Glass", "MSM_THIN_TRANSLUCENT"), ("Wax", "MSM_SUBSURFACE_PROFILE"), ("Lacquer", "MSM_CLEAR_COAT"), ("Velvet", "MSM_DEFAULT_LIT"), ("Leaf", "MSM_TWO_SIDED_FOLIAGE"), ("Hair", "MSM_HAIR")):
        parent = unreal.load_asset("/Game/Lamp/MI_" + slot).get_editor_property("parent")
        check(parent.get_editor_property("shading_model") == getattr(unreal.MaterialShadingModel, model), "%s is of %s" % (slot, model))
    check(unreal.load_asset("/Game/Lamp/MI_Wax").get_editor_property("subsurface_profile") is not None and "new" not in run("lamp"), "wax has its profile, and the same file again changes nothing")
    # A parent of an older make, as after a restart: drawn anew where it stands, unless somebody changed it.
    ours, lib = lambda way: unreal.load_asset("/Game/Relay/M_Art_" + way), unreal.EditorAssetLibrary
    for way in ("Glass", "Leaf"):
        lib.set_metadata_tag(ours(way), "RelayDrawn", "1 " + str(lib.get_metadata_tag(ours(way), "RelayDrawn")).split(" ")[1])
        if way == "Leaf":
            next(e for e in unreal.MaterialEditingLibrary.get_material_expressions(ours(way)) if isinstance(e, unreal.MaterialExpressionScalarParameter) and str(e.get_editor_property("parameter_name")) == "Through").set_editor_property("default_value", 0.9)
        lib.save_loaded_asset(ours(way), False)
        read_again(ours(way))
    older = run("lamp")
    check(older["ok"] and not older.get("wrong") and older.get("renewed") == ["M_Art_Glass"] and "M_Art_Leaf is of an older make and was changed in Unreal" in " ".join(older.get("notes", [])), "a parent of an older make is drawn anew, one that somebody changed stays: %s %s" % (older.get("renewed"), older.get("notes")))
    check(unreal.load_asset("/Game/Lamp/MI_Glass").get_editor_property("parent") == ours("Glass") and "renewed" not in run("lamp"), "what is made of it goes along, and that is once")

    # Sparser versions, a socket, the shapes of a face and sixty bones of cloth: in, and again in another size.
    gate = run("gate")
    check(gate["ok"] and unreal.load_asset("/Game/Props/SM_Gate").get_num_lods() == 3, "sparser versions come with their model: %s" % gate.get("wrong"))
    wider = run("wider_gate")
    check(wider["ok"] and "SM_Gate" in wider.get("renewed", []) and unreal.load_asset("/Game/Props/SM_Gate").get_num_lods() == 3 and unreal.load_asset("/Game/Props/SM_Gate").find_socket("Grip") is not None, "and again: %s" % wider.get("wrong"))
    robe = run("robe")
    check(robe["ok"] and robe["checked"]["SK_Robe"]["bones"] == 64 and robe["checked"]["SK_Robe"]["faces"] == 2 and robe["checked"]["A_Robe_Take"]["faces"] == 2, "shapes, a socket and the bones of cloth come, and the clips move the shapes: %s" % robe.get("wrong"))
    other = run("other_robe")
    check(other["ok"] and other["checked"]["SK_Robe"]["faces"] == 3 and other["checked"]["A_Robe_Take"]["faces"] == 3, "and one more shape the second time: %s" % other.get("wrong"))
    # What happens in a clip, once however often it came: a foot that lands, and a blow for a tenth of a second.
    lib, take = unreal.AnimationLibrary, unreal.load_asset("/Game/Robe/A_Robe_Take")
    marks = [(str(m.get_editor_property("marker_name")), round(m.get_editor_property("time"), 2)) for m in lib.get_animation_sync_markers(take)]
    keys = [(round(t, 2), v) for t, v in zip(*lib.get_float_keys(take, "hit"))]
    check(marks == [("foot_l", 0.4)], "a foot that lands is a sync marker: %s" % marks)
    check(keys == [(0.0, 0.0), (0.5, 0.0), (0.5, 1.0), (0.6, 1.0), (0.6, 0.0)], "a blow is a curve that is 1 while it lasts: %s" % keys)
    told["robe_lods"] = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).get_lod_count(unreal.load_asset("/Game/Robe/SK_Robe"))
    check(told["robe_lods"] == 2, "a body has its sparser version")

    # What the engine does without the tool. If this fails, the reason for the pipeline is gone.
    run("first", all=True)
    with open(os.path.join(STEPS, "second", "plan.json")) as plan:
        plan = json.load(plan)
    for own, source in plan["step"]:
        shutil.copyfile(own, source)
    asked = unreal.ImportAssetParameters()
    asked.set_editor_property("is_automated", True)
    unreal.InterchangeManager.get_interchange_manager_scripted().reimport_asset(unreal.load_asset(man + "A_Man_Take"), asked)
    told["reimport_asset_alone_puts_into_Take"] = top(man + "A_Man_Take")


def near(a, b, much=0.02):
    return len(a) == len(b) and all(abs(x - y) <= much for x, y in zip(a, b))


def read_again(asset):
    """From the disk, as after a restart."""
    path = asset.get_path_name()
    unreal.EditorLoadingAndSavingUtils.reload_packages([asset.get_outermost()], unreal.ReloadPackagesInteractionMode.ASSUME_POSITIVE)
    return unreal.load_asset(path)


def dolls():
    """A figure's ragdoll in its physics asset: every number asked of the engine, and what a person changes."""
    first = run("doll")
    by = unreal.get_editor_subsystem(unreal.PhysicsAssetEditorSubsystem)
    asset = read_again(unreal.load_asset("/Game/Doll/SK_Doll").get_editor_property("physics_asset"))
    at = lambda bone: by.find_body_index(asset, bone)
    names = lambda: sorted(str(n) for n in by.get_all_body_names(asset))
    kg = lambda bone: round(by.get_body_mass_override(asset, at(bone)), 2)
    check(first["ok"] and names() == ["hand_r", "pelvis", "spine_01"] and [kg(n) for n in names()] == [1.0, 20.0, 18.0], "the figure's own bodies and weights, and none that the engine guessed: %s" % names())
    box, limb = by.get_box_properties(asset, at("pelvis"), 0), by.get_capsule_properties(asset, at("spine_01"), 0)
    check(near(list(box[0].to_tuple()) + list(box[2:]), [0, -2, 5, 30, 20, 24]) and near(list(limb[0].to_tuple()) + list(limb[2:]), [0, -3.5, 25, 11, 30.41]), "in their shapes and places after a restart: %s, %s" % (box, limb))
    joints = lambda: dict((str(by.get_constraint_bone_names(asset, n)[0]), tuple(round(x, 1) for x in by.get_constraint_angular_limits(asset, n))) for n in range(by.get_constraint_count(asset)))
    check(joints() == {"spine_01": (22.0, 27.5, 28.0), "hand_r": (3.0, 74.0, 10.0)}, "and joints that go as far as the file says: %s" % joints())
    check(not any(by.is_collision_enabled_between(asset, at(a), at(b)) for a, b in (("pelvis", "spine_01"), ("spine_01", "hand_r"), ("pelvis", "hand_r"))), "what lies in each other passes through")
    again = run("doll")
    check(again["ok"] and "SK_Doll_PhysicsAsset" in again["unchanged"] and again["saved"] == 0, "the same file again changes nothing")
    by.set_body_mass_override(asset, at("pelvis"), 33.0)
    scale = lambda bone: round(by.get_body_inertia_tensor_scale(asset, at(bone)).x, 2)
    check([scale(n) for n in names()] == [3.0] * 3, "and bodies the solver can hold: %s" % [scale(n) for n in names()])
    by.set_body_inertia_tensor_scale(asset, at("spine_01"), unreal.Vector(1.5, 1.5, 1.5))
    held, limited = asset.get_constraint_by_bone_names("hand_r", "spine_01"), unreal.AngularConstraintMotion.ACM_LIMITED
    unreal.ConstraintInstanceBlueprintLibrary.set_angular_limits(held, limited, 9.0, limited, 9.0, limited, 9.0)
    del held
    kept = run("doll")
    check(kept["ok"] and kept.get("kept") == ["SK_Doll_PhysicsAsset: hand_r's joint, pelvis, changed in Unreal. all: true puts the figure's own back"], "a body and a joint changed by hand stay: %s" % kept.get("kept"))
    heavier = run("heavier_doll")
    check(heavier["ok"] and (kg("pelvis"), kg("spine_01"), scale("spine_01")) == (33.0, 25.0, 1.5) and joints()["hand_r"] == (9.0, 9.0, 9.0), "and stay when the figure changes elsewhere")
    check(run("armless_doll")["ok"] and names() == ["pelvis", "spine_01"] and list(joints()) == ["spine_01"], "a body the figure has no more goes, with its joint")
    whole = run("doll", all=True)
    check(whole["ok"] and kg("pelvis") == 20.0 and joints()["hand_r"] == (3.0, 74.0, 10.0) and "kept" not in run("doll"), "all: true puts the figure's own back")


def grounds():
    """Land as a real Landscape: where the model of the same land is, value for value, and a person's own work on it."""
    levels, by = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem), unreal.get_editor_subsystem(unreal.LandscapeEditorSubsystem)
    levels.new_level("/Game/Maps/Vale")
    asked = run("vale", landscape=None)
    check(asked["ok"] and not by.get_landscapes() and "landscape: true makes it one" in " ".join(asked["notes"]), "land comes as a model, and says it can be a Landscape")
    first = run("vale")
    check(first["ok"] and first["checked"]["Vale"] == {"points": 253, "size_m": [400.0, 400.0], "high_m": 80.0, "as_the_file": ["Flow", "Grass", "Height", "Rock", "Soil"]}, "a Landscape with the heights and the masks of the files, value for value: %s" % first["checked"].get("Vale"))
    land = by.get_landscapes()[0]
    check(sorted(str(n) for n in land.get_target_layer_names()) == ["Flow", "Grass", "Rock", "Soil"] and all(land.get_target_layer_info(n) is not None for n in land.get_target_layer_names()), "and a layer for each kind of ground")
    # Against the model, whose corners came another way: Interchange turned them, not we.
    model = unreal.load_asset("/Game/Real/SM_Vale").get_static_mesh_description(0)
    corners = [p.to_tuple() for p in (model.get_vertex_position(unreal.VertexID(n)) for n in range(0, model.get_vertex_count(), 7))]
    high = list(by.get_heightmap_data(land, ""))

    def off(across, along):
        """How far the land is from the model's corners, in the middle of them, with the land seen turned about."""
        out = []
        for x, y, z in corners:
            x, y = int(round((x + 20000) / 40000 * 252)), int(round((y + 20000) / 40000 * 252))
            if 0 < x < 252 and 0 < y < 252:
                out.append(abs(high[(252 - y if along else y) * 253 + (252 - x if across else x)] - z))
        return round(sorted(out)[len(out) // 2])
    apart = [off(a, b) for a in (0, 1) for b in (0, 1)]
    told["land_off_its_model_cm"] = apart
    check(apart[0] < 100 and min(apart[1:]) > 500, "it lies where its model lies and not turned or mirrored, in cm: %s" % apart)
    levels.save_current_level()
    levels.load_level("/Game/Maps/Vale")
    land = by.get_landscapes()[0]
    check("the Landscape Vale" in run("vale")["unchanged"], "the same again after a restart changes nothing")

    def raised(layer, much):
        rows = list(by.get_heightmap_data(land, layer))
        for y in range(100, 120):
            for x in range(100, 120):
                rows[y * 253 + x] += much
        by.set_heightmap_data(land, layer, rows)
    spot = 110 * 253 + 110
    here = lambda layer: list(by.get_heightmap_data(land, layer))[spot]
    lowest = str(land.get_edit_layers()[0].get_layer_name())
    land.create_edit_layer("Mine")
    raised("Mine", 500)
    other = run("other_vale")
    check(other["ok"] and "the Landscape Vale" in other["renewed"] and other["checked"]["Vale"]["high_m"] == 60.0 and here("") - here(lowest) > 300, "other land comes under what a person sculpted in a layer above: %.0f cm of it" % (here("") - here(lowest)))
    raised(lowest, 300)
    was = here(lowest)
    kept = run("vale")
    check(kept["ok"] and "sculpted" in " ".join(kept.get("kept", [])) and kept["checked"]["Vale"]["as_the_file"] == ["Flow", "Grass", "Rock", "Soil"], "sculpted in the lowest layer it stays: %s" % kept.get("kept"))
    check(run("vale", all=True, landscape="/Game/Relay/M_Art")["ok"] and abs(here(lowest) - high[spot]) < 1 and land.get_editor_property("landscape_material") == unreal.load_asset("/Game/Relay/M_Art"), "until all is asked for, here in a material of the project's")
    levels.new_level("/Game/Maps/Small")
    small = by.create_landscape(unreal.Vector(), unreal.Rotator(), unreal.Vector(100, 100, 100), unreal.IntPoint(2, 2), 1, 63)
    small.set_editor_property("tags", ["RelayLand Vale"])
    refused = run("vale")
    check(not refused["ok"] and "127 points a side and the file 253" in " ".join(refused["failed"]), "one of another number of points is not taken away unasked: %s" % refused.get("failed"))
    check(run("vale", all=True)["ok"] and [by.get_landscape_resolution(one).x for one in by.get_landscapes()] == [253], "and is when all is asked for")


def laid():
    """A tile laid by relay-art's `fine`: it lies by the second set of UVs, which is in metres, so in full precision."""
    first = run("laid")
    check(first["ok"] and not first.get("wrong"), "a model with a tile laid on it comes in: %s" % first.get("wrong"))
    mesh = unreal.load_asset("/Game/Laid/SM_Laid")
    build = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).get_lod_build_settings(mesh, 0)
    check(build.get_editor_property("use_full_precision_u_vs"), "its UVs are kept in full")
    look, E = mesh.get_material(0), unreal.MaterialEditingLibrary
    number = lambda name: E.get_material_instance_scalar_parameter_value(look, name)
    check(E.get_material_instance_static_switch_parameter_value(look, "Grain") and (number("GrainSecond"), number("GrainRests"), number("GrainMetres")) == (1.0, 1.0, 1.0), "its material lays it so: %s" % [number(n) for n in ("GrainSecond", "GrainRests", "GrainMetres")])
    check(E.get_statistics(look).num_pixel_shader_instructions > 0, "and compiles")
    check("new" not in run("laid"), "and again changes nothing")


def shod():
    """Somebody in boots and gloves comes in whole."""
    first = run("shod")
    figure = first["checked"].get("SK_Shod_PhysicsAsset")
    check(first["ok"] and not first.get("wrong") and figure and (figure["bodies"], figure["joints"]) == (18, 17), "a figure in boots and gloves comes with its ragdoll: %s" % figure)
    read_again(unreal.load_asset("/Game/Real/SK_Shod").get_editor_property("physics_asset"))
    again = run("shod")
    check(again["ok"] and "SK_Shod_PhysicsAsset" in again["unchanged"] and again["saved"] == 0, "and after a restart it is still the file's")
    heels = run("heels")
    check(heels["ok"] and not heels.get("wrong"), "somebody in high heels comes in: %s" % heels.get("wrong"))


class Moving(object):
    """Five of them play their clips, and eighteen are dropped: a level that runs, frame by frame, without a window.
    Python goes on between the frames, and the editor stays open for as long."""
    SAMPLES, SECONDS = 24, 15.0
    # Pitch, roll and yaw, and how high its feet are. One that starts on its head has to start higher.
    DROPS = ((0, 8, 0, 60), (25, 0, 30, 60), (-60, 10, 0, 60), (0, -80, 45, 60), (5, 5, 0, 60), (0, 80, 0, 60), (-10, 0, 0, 60), (12, 0, 90, 60),
             (85, 0, 0, 60), (-85, 0, 20, 60), (40, 40, 0, 60), (-40, -40, 70, 60), (0, 150, 0, 230), (60, 0, 0, 120), (-20, -20, 135, 160), (3, -3, 60, 250),
             (-68, 10, 0, 60), (-52, -20, 0, 60))

    def __init__(self):
        self.levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
        self.levels.new_level("/Game/Maps/Drop")
        actors, mesh, asset = unreal.get_editor_subsystem(unreal.EditorActorSubsystem), unreal.load_asset("/Game/Real/SK_Shod"), unreal.load_asset("/Game/Real/SK_Shod_PhysicsAsset")
        floor = actors.spawn_actor_from_object(unreal.load_asset("/Engine/BasicShapes/Cube"), unreal.Vector(0, 0, -50))
        floor.set_actor_scale3d(unreal.Vector(40, 40, 1))
        for n, clip in enumerate(("Walk", "Run", "Creep", "Idle")):
            one = actors.spawn_actor_from_object(mesh, unreal.Vector(n * 300 - 450, 1000, 0)).skeletal_mesh_component
            one.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_SINGLE_NODE)
            data = one.get_editor_property("animation_data")
            for key, value in (("anim_to_play", unreal.load_asset("/Game/Real/A_Shod_" + clip)), ("saved_play_rate", 0.0)):
                data.set_editor_property(key, value)
            one.set_editor_property("animation_data", data)
            one.set_editor_property("visibility_based_anim_tick_option", unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
        heels = actors.spawn_actor_from_object(unreal.load_asset("/Game/Real/SK_Heels"), unreal.Vector(750, 1000, 0)).skeletal_mesh_component
        heels.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_SINGLE_NODE)
        data = heels.get_editor_property("animation_data")
        for key, value in (("anim_to_play", unreal.load_asset("/Game/Real/A_Heels_Walk")), ("saved_play_rate", 0.0)):
            data.set_editor_property(key, value)
        heels.set_editor_property("animation_data", data)
        heels.set_editor_property("visibility_based_anim_tick_option", unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
        for n, (pitch, roll, yaw, high) in enumerate(self.DROPS):
            one = actors.spawn_actor_from_object(mesh, unreal.Vector(n % 5 * 400 - 800, n // 5 * -400, high), unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw))
            one.set_actor_label("Dropped%d" % n)
            one.skeletal_mesh_component.set_collision_profile_name("Ragdoll")
            # Out of the camera's sight its bones would stand still while its bodies fall.
            one.skeletal_mesh_component.set_editor_property("visibility_based_anim_tick_option", unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
        self.levels.save_current_level()
        with open(os.path.join(STEPS, "shod", "plan.json")) as plan:
            self.said = json.load(plan)["models"][0]["ragdoll"]
        # The joints' frames as they stand in the asset. Read before it runs: they are the editor's.
        by, F = unreal.get_editor_subsystem(unreal.PhysicsAssetEditorSubsystem), unreal.ConstraintFrame
        self.frames = {}
        for n in range(by.get_constraint_count(asset)):
            self.frames[str(by.get_constraint_bone_names(asset, n)[0])] = [words["from_ue"](by.get_constraint_ref_frame(asset, n, frame))[1] for frame in (F.FRAME1, F.FRAME2)]
        self.ticks, self.sample, self.wait, self.last, self.playing = 0, 0, 0, None, None
        self.soles, self.feet, self.falls, self.ends, self.past, self.knees = {}, {}, {}, {}, {}, []
        unreal.EditorPythonScripting.set_keep_python_script_alive(True)
        self.hook = unreal.register_slate_post_tick_callback(self.tick)
        self.levels.editor_play_simulate()

    def tick(self, seconds):
        try:
            over = self.step()
            if over:
                self.verdict()
        except Exception:
            told["failed"].append(traceback.format_exc())
            over = True
        if over:
            unreal.unregister_slate_post_tick_callback(self.hook)
            self.levels.editor_request_end_play()
            end()
            unreal.EditorPythonScripting.set_keep_python_script_alive(False)

    def step(self):
        """One frame; whether it is over."""
        self.ticks += 1
        level = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if level is None:
            if self.ticks > 5000:
                raise Exception("the level never began to run")
            return False
        now = unreal.GameplayStatics.get_time_seconds(level)
        if self.playing is None:
            every = [one.skeletal_mesh_component for one in unreal.GameplayStatics.get_all_actors_of_class(level, unreal.SkeletalMeshActor)]
            clip = lambda one: one.get_editor_property("animation_data").get_editor_property("anim_to_play")
            self.playing, self.fallen = [(clip(one), one) for one in every if clip(one)], [one for one in every if not clip(one)]
            self.ahead = [dict((side, self.shin(one, side)) for side in "lr") for one in self.fallen]
            for one in self.fallen:
                one.set_all_bodies_simulate_physics(True)
                one.set_simulate_physics(True)
            told["kg_as_it_falls"] = round(self.fallen[0].get_mass(), 1)
            self.began = now
            return False
        if now == self.last:
            return False
        self.last = now
        self.stand()
        self.fall(now - self.began)
        return now - self.began > self.SECONDS and self.sample == self.SAMPLES

    def stand(self):
        """The lowest corner of the whole figure as the engine bends it, boots and all."""
        if self.sample == self.SAMPLES:
            return
        if self.wait == 0:
            for clip, one in self.playing:
                one.set_position(clip.get_play_length() * self.sample / self.SAMPLES, False)
            self.wait = 3
            return
        self.wait -= 1
        if self.wait:
            return
        for clip, one in self.playing:
            shape = unreal.GeometryScript_SceneUtils.copy_mesh_from_component(one, unreal.DynamicMesh(), unreal.GeometryScriptCopyMeshFromComponentOptions(), False)[0]
            self.soles.setdefault(clip.get_name(), []).append(round(unreal.GeometryScript_MeshQueries.get_mesh_bounding_box(shape).min.z, 2))
            self.feet.setdefault(clip.get_name(), []).append([self.bone(one, name)[0] for name in ("foot_l", "ball_l")])
        self.sample += 1

    def bone(self, one, name):
        return words["from_ue"](one.get_socket_transform(name, unreal.RelativeTransformSpace.RTS_WORLD))

    def shin(self, one, side):
        """What is ahead of a thigh, in the thigh's own space, by where the toes point before the fall."""
        sub, qrot, dot = words["sub"], words["qrot"], lambda a, b: sum(x * y for x, y in zip(a, b))
        thigh, calf, foot, toes = [self.bone(one, "%s_%s" % (name, side)) for name in ("thigh", "calf", "foot", "ball")]
        down, toe = words["normalize"](sub(calf[0], thigh[0])), sub(toes[0], foot[0])
        ahead = words["normalize"](tuple(t - d * dot(toe, down) for t, d in zip(toe, down)))
        return qrot(words["turn_back"](thigh[1]), ahead)

    def fall(self, t):
        qmul, back, sub = words["qmul"], words["turn_back"], words["sub"]
        for n, one in enumerate(self.fallen):
            at = dict((body["bone"], self.bone(one, body["bone"])) for body in self.said["bodies"])
            self.falls.setdefault(n, []).append((t, at["pelvis"][0], max(place[2] for place, _, _ in at.values())))
            self.ends.setdefault(n, []).append((t, [at[name + side][0] for name in ("hand_", "foot_") for side in "lr"]))
            for side in "lr":
                shin = words["normalize"](sub(at["foot_" + side][0], at["calf_" + side][0]))
                self.knees.append(math.degrees(math.asin(max(-1.0, min(1.0, sum(x * y for x, y in zip(shin, words["qrot"](at["thigh_" + side][1], self.ahead[n][side]))))))))
            for joint in self.said["constraints"]:
                own, up = self.frames[joint["bone"]]
                q = qmul(back(qmul(at[joint["on"]][1], up)), qmul(at[joint["bone"]][1], own))
                q = q if q[3] >= 0 else tuple(-x for x in q)
                long = math.hypot(q[0], q[3])
                twist = (q[0] / long, 0.0, 0.0, q[3] / long)
                swing = qmul(q, back(twist))
                turns = (2 * math.atan2(twist[0], twist[3]), 4 * math.atan2(swing[1], 1 + swing[3]), 4 * math.atan2(swing[2], 1 + swing[3]))
                past = max(abs(math.degrees(turn)) - (joint[way][1] - joint[way][0]) / 2 for way, turn in zip(("twist", "bend", "side"), turns))
                self.past.setdefault(joint["bone"], []).append((t, past, n))

    def verdict(self):
        told["lowest_cm"] = dict((clip, [min(rows), max(rows)]) for clip, rows in sorted(self.soles.items()))
        # Running, both feet leave the ground for a while: there the lowest is what counts, elsewhere every moment.
        # The ankle over the ball while the shoe is flat on the floor, and that the clip was played at all.
        flat = dict((clip, min(rows, key=lambda row: row[0][2])) for clip, rows in self.feet.items())
        up = dict((clip, round(foot[2] - ball[2], 1)) for clip, (foot, ball) in flat.items())
        went = dict((clip, round(max(row[0][1] for row in rows) - min(row[0][1] for row in rows))) for clip, rows in self.feet.items())
        told["heels"] = {"ankle_over_ball_cm": up, "foot_goes_cm": went}
        check(up["A_Heels_Walk"] > up["A_Shod_Walk"] + 4 and went["A_Heels_Walk"] > 30 and max(map(abs, self.soles["A_Heels_Walk"])) < 0.3, "high heels stand the foot up and tread the floor all through the walk: %s %s" % (told["heels"], told["lowest_cm"]["A_Heels_Walk"]))
        check(len(self.soles) == 5 and all(len(rows) == self.SAMPLES and min(rows) > -1.2 and (min(rows) if clip.endswith("Run") else max(rows)) < 1.2 for clip, rows in self.soles.items()), "boots stand on the floor in every clip, lowest and highest in cm: %s" % told["lowest_cm"])
        check(abs(told["kg_as_it_falls"] - sum(body["mass_kg"] for body in self.said["bodies"])) < 0.2, "the figure weighs what its file says: %s kg" % told["kg_as_it_falls"])
        lies = [round(rows[-1][2]) for rows in self.falls.values()]
        moved = [round(max(words["length"](words["sub"](row[1], rows[-1][1])) for row in rows if row[0] > self.SECONDS - 2), 2) for rows in self.falls.values()]
        late = lambda rows: [row[1] for row in rows if row[0] > self.SECONDS - 2]
        thrown = [round(max(words["length"](words["sub"](a, b)) for ends in late(rows) for a, b in zip(ends, rows[-1][1])), 2) for rows in self.ends.values()]
        told["fallen"] = {"highest_joint_cm": lies, "pelvis_moved_in_the_last_2_s_cm": moved, "a_hand_or_foot_cm": thrown}
        check(len(lies) == len(self.DROPS) and max(lies) < 60 and min(rows[-1][1][2] for rows in self.falls.values()) > 0 and max(moved) < 1.0 and max(thrown) < 3.0, "dropped, it falls, lies on the floor and lies still: %s" % told["fallen"])
        rest = dict((bone, max(past for t, past, _ in rows if t > self.SECONDS - 2)) for bone, rows in self.past.items())
        every = [past for rows in self.past.values() for _, past, _ in rows]
        told["past_its_limit_deg"] = {"at_rest": round(max(rest.values()), 1), "in_the_blow": round(max(every), 1), "share_over_2": round(sum(past > 2 for past in every) / float(len(every)), 4), "farthest_at_rest": dict((bone, round(rest[bone], 1)) for bone in sorted(rest, key=rest.get)[-3:])}
        each = [[(t, past) for rows in self.past.values() for t, past, of in rows if of == n] for n in range(len(self.DROPS))]
        told["each_fall"] = [[drop, round(max(past for t, past in rows if t > self.SECONDS - 2), 1), round(sum(past > 2 for _, past in rows) / float(len(rows)), 4)] for drop, rows in zip(self.DROPS, each)]
        check(told["past_its_limit_deg"]["at_rest"] < 3 and told["past_its_limit_deg"]["share_over_2"] < 0.02, "no joint rests past its limits, and few pass them in the blow: %s" % told["past_its_limit_deg"])
        # One fall in which an arm hangs loose is lost among eighteen, so each is held to it too.
        loose = [fall for fall in told["each_fall"] if fall[1] >= 3 or fall[2] >= 0.03]
        check(not loose, "nor in any one fall: %s" % loose)
        speed = lambda a, b: max(words["length"](words["sub"](q, p)) for p, q in zip(a[1], b[1])) / 100 / (b[0] - a[0])
        told["fastest_hand_or_foot_m_s"] = [round(max(speed(a, b) for a, b in zip(rows, rows[1:]) if b[0] > a[0]), 1) for rows in self.ends.values()]
        check(max(told["fastest_hand_or_foot_m_s"]) < 8, "no hand or foot is thrown about, and what falls from a figure's height goes 7 m/s: %s" % told["fastest_hand_or_foot_m_s"])
        told["shin_ahead_of_the_thigh_deg"] = [round(min(self.knees)), round(max(self.knees))]
        check(max(self.knees) < 15 and min(self.knees) < -30, "knees bend backwards and not forwards: %s" % told["shin_ahead_of_the_thigh_deg"])


def red(name):
    """What the skin of a model shows by the picture the engine has: how red its first pixel is, and what they are called."""
    skin = unreal.load_asset("/Game/Skins/SK_" + name).get_editor_property("materials")[0].get_editor_property("material_interface")
    picture = unreal.MaterialEditingLibrary.get_material_instance_texture_parameter_value(skin, "BaseColorMap")
    task, file = unreal.AssetExportTask(), os.path.join(STEPS, "shown.png")
    for key, value in dict(object=picture, filename=file, automated=True, prompt=False, replace_identical=True, exporter=unreal.TextureExporterPNG()).items():
        task.set_editor_property(key, value)
    assert unreal.Exporter.run_asset_export_task(task), picture
    data, at, rows = open(file, "rb").read(), 8, b""
    while at < len(data):
        size, sort = struct.unpack(">I4s", data[at:at + 8])
        rows += data[at + 8:at + 8 + size] if sort == b"IDAT" else b""
        at += 12 + size
    os.remove(file)
    return zlib.decompress(rows)[1], skin.get_name(), picture.get_name()


def skins():
    """Pictures and materials that are called the same in several files: each model shows its own."""
    hero = run("skin_hero")
    check(hero["ok"] and red("Hero") == (90, "MI_Skin", "T_Man_BC"), "the first has the plain names: %s" % (red("Hero"),))
    hag = run("skin_hag")
    check(hag["ok"] and red("Hero")[0] == 90 and red("Hag") == (200, "MI_Skin_Hag", "T_Man_Hag_BC"), "the second its own pictures: %s" % (red("Hag"),))
    same = [run("skin_hero"), run("skin_hag")]
    check(all(one["ok"] and one.get("saved") == 0 and "new" not in one and "renewed" not in one for one in same), "both again change nothing: %s" % [(one.get("new"), one.get("renewed"), one.get("saved")) for one in same])
    new = run("skin_new_hag")
    check(new["ok"] and new.get("renewed") == ["T_Man_Hag_BC"] and (red("Hero")[0], red("Hag")) == (90, (220, "MI_Skin_Hag", "T_Man_Hag_BC")), "and its own is renewed in place: %s" % new.get("renewed"))
    kit = run("skin_kit")
    check(kit["ok"] and red("Ogre") == red("Troll") == red("Hero"), "what is alike to the last pixel is shared")
    new = run("skin_new_hero")
    check(new["ok"] and red("Hero") == (30, "MI_Skin_Hero", "T_Man_Hero_BC") and red("Ogre")[0] == red("Troll")[0] == 90, "until one of them changes alone: %s" % (red("Hero"),))
    new = run("skin_new_kit")
    check(new["ok"] and red("Ogre") == red("Troll") == (140, "MI_Skin", "T_Man_BC") and "new" not in new, "all of them together change it in place: %s" % (red("Troll"),))


def end():
    told["done"] = True
    write()
    print("RELAY_JSON:" + json.dumps({"held": len(told["held"]), "failed": told["failed"]}))


goes_on = None
try:
    few = os.environ.get("RELAY_ART_ONLY") == "skins"  # a minute or two instead of fifteen
    if not few:
        tests()
    skins()
    if few:
        pass
    elif hasattr(unreal, "LandscapeEditorSubsystem"):  # since 5.9
        dolls()
        if os.path.exists(os.path.join(STEPS, "shod")):
            grounds()
            if os.path.exists(os.path.join(STEPS, "laid")):
                laid()
            shod()
            goes_on = Moving()
    else:
        old = run("doll")
        check(old["ok"] and "keeps the bodies the engine guessed" in " ".join(old["notes"]), "an engine without the way for a ragdoll says so and brings the rest: %s" % old["notes"])
        if os.path.exists(os.path.join(STEPS, "vale")):
            check("no way for a script to make a Landscape" in " ".join(run("vale").get("failed", [])), "and for a Landscape")
except Exception:
    told["failed"].append(traceback.format_exc())
if goes_on is None:
    end()

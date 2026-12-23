# import_art.py in a real editor: a character in, placed in a level and played by a sequence, then in again
# with one clip and one picture changed and a clip more, and all the rest run_art.py does with a stand-in.
#
# The test `what_a_real_editor_makes_of_it` of unreal_art_tests.rs makes a scratch project and starts an editor
# without a window on it:
#   RELAY_UE_ENGINE=/path/to/UE_5.9.0 cargo test -p relay-cli --bin relay what_a_real_editor -- --ignored --nocapture
# It sets RELAY_ART_STEPS (the folder with the steps) and RELAY_ART_PY (unreal_py). By hand, in an editor that has
# a scratch project open: set both in os.environ, then exec this file. It writes to /Game/Man, /Game/Alone,
# /Game/Props, /Game/Maps/Town and /Game/Scenes, so never run it in a game.
# What it finds is in <steps>/result.json, line by line: held, and what did not.
import contextlib, io, json, os, shutil, traceback
import unreal

STEPS, SRC = os.environ["RELAY_ART_STEPS"], os.environ["RELAY_ART_PY"]
told = {"engine": unreal.SystemLibrary.get_engine_version(), "held": [], "failed": [], "answers": {}}


def write():
    with open(os.path.join(STEPS, "result.json"), "w") as out:
        json.dump(told, out, indent=1)


def check(cond, what):
    told["held" if cond else "failed"].append(what)
    write()


def run(step, **more):
    with open(os.path.join(STEPS, step, "plan.json")) as plan:
        plan = json.load(plan)
    for own, source in plan["step"]:
        shutil.copyfile(own, source)
    plan.update(more)
    read = lambda *at: open(os.path.join(SRC, *at)).read()
    code = "ARGS_JSON = %r\n%s\n%s\n%s" % (json.dumps(plan), read("common.py"), read("..", "rig_frame.py"), read("import_art.py"))
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        exec(compile(code, "import_art.py", "exec"), {"__name__": "__main__"})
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

    # Veil, glass, wax, lacquer, velvet, leaf and ember: each has a parent that compiles and is shaded so.
    lamp = run("lamp")
    check(lamp["ok"] and not lamp.get("wrong"), "materials that are more than a surface compile: %s" % lamp.get("wrong"))
    for slot, model in (("Veil", "MSM_TWO_SIDED_FOLIAGE"), ("Glass", "MSM_THIN_TRANSLUCENT"), ("Wax", "MSM_SUBSURFACE_PROFILE"), ("Lacquer", "MSM_CLEAR_COAT"), ("Velvet", "MSM_CLOTH"), ("Leaf", "MSM_TWO_SIDED_FOLIAGE")):
        parent = unreal.load_asset("/Game/Lamp/MI_" + slot).get_editor_property("parent")
        check(parent.get_editor_property("shading_model") == getattr(unreal.MaterialShadingModel, model), "%s is of %s" % (slot, model))
    check(unreal.load_asset("/Game/Lamp/MI_Wax").get_editor_property("subsurface_profile") is not None and "new" not in run("lamp"), "wax has its profile, and the same file again changes nothing")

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


try:
    tests()
except Exception:
    told["failed"].append(traceback.format_exc())
told["done"] = True
write()
print("RELAY_JSON:" + json.dumps({"held": len(told["held"]), "failed": told["failed"]}))

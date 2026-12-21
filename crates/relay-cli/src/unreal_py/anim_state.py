# ue_anim with `clips`: where the main joints of every animation are, a few times a second, for
# unreal_compare.rs to hold against the last good state. No level, no pictures.
#   list    - every animation under ARGS["path"], with what its pose is made from (files, their size and time)
#   sample  - pose ARGS["clips"] and write them to ARGS["out"]; stops after ARGS["within_s"] seconds, so
#             the editor answers between two calls, and says how many it did
import os, re, time

KEEP = re.compile(r"pelvis|hips|spine_0[35]|head|upperarm|lowerarm|forearm|hand|(index|thumb|pinky)_03|thigh|calf|shin|foot|ball|toe|tail|gun|weapon", re.I)
SKIP = re.compile(r"twist|correct|^ik_|_ik\b|bicep|tricep|metacarpal|_(in|out|fwd|bck|lat|pec|scap)_", re.I)
PER_SECOND, MOST = 6.0, 40


def on_disk(package):
    """Size and time of a package's file: with the same, its pose is the same."""
    if not package.startswith("/Game/"):
        return package
    path = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), package[6:].split(".")[0] + ".uasset")
    try:
        s = os.stat(path)
        return "%s %d %d" % (package, s.st_size, s.st_mtime_ns)
    except OSError:
        return package


def skeleton_of(data):
    named = str(data.get_tag_value("Skeleton") or "")
    return (named.split("'")[1] if "'" in named else named).split(".")[0]


if ARGS["action"] == "list":
    out, seen = {}, {}
    for data in assets_under(ARGS["path"]):
        if class_name(data) != "AnimSequence":
            continue
        skeleton = skeleton_of(data)
        if skeleton not in seen:
            seen[skeleton] = on_disk(skeleton)
        out[str(data.package_name)] = "%s | %s | %s" % (on_disk(str(data.package_name)).split(" ", 1)[-1], seen[skeleton], on_disk(ARGS["mesh"].split(".")[0]) if ARGS.get("mesh") else "")
    emit({"clips": out})
else:
    began, done = time.time(), {}
    ext, space = unreal.AnimPoseExtensions, unreal.AnimPoseSpaces.WORLD
    options = unreal.AnimPoseEvaluationOptions()
    options.set_editor_property("should_retarget", True)
    if ARGS.get("mesh"):
        options.set_editor_property("optional_skeletal_mesh", load(ARGS["mesh"], "skeletal mesh"))
    for path in ARGS["clips"]:
        if done and time.time() - began > ARGS["within_s"]:
            break
        try:
            anim = load(path, "animation")
            total = anim_length(anim)
            n = max(3, min(MOST, int(round(total * PER_SECOND)) + 1))
            times = [total * i / (n - 1) for i in range(n)]
            if hasattr(ext, "get_anim_pose_at_time_intervals"):
                poses = ext.get_anim_pose_at_time_intervals(anim, times, options)
            else:
                poses = [ext.get_anim_pose_at_time(anim, t, options) for t in times]
            bones = [b for b in (str(b) for b in ext.get_bone_names(poses[0])) if KEEP.search(b) and not SKIP.search(b)]
            at = []
            for pose in poses:
                for b in bones:
                    v = ext.get_bone_pose(pose, b, space).translation
                    # Hundredths of a centimetre, whole numbers: half the file.
                    at += [int(round(v.x * 100)), int(round(v.y * 100)), int(round(v.z * 100))]
            done[path] = {"length": round(total, 4), "bones": bones, "at": at}
        except Exception as error:
            done[path] = {"error": str(error)[:200]}
    with open(ARGS["out"], "w", encoding="utf-8") as f:
        json.dump(done, f, separators=(",", ":"))
    emit({"done": len(done)})

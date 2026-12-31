# A mesh of the game as a .glb for Relay's Design tab, and each clip of its skeleton as one of its
# own with nothing but the movement in it, so twelve clips are not twelve meshes.
import os, time

MOST = 12
registry = unreal.AssetRegistryHelpers.get_asset_registry()


def of_class(name, under="/Game"):
    return list(registry.get_assets(unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath("/Script/Engine", name)], package_paths=[under], recursive_paths=True)) or [])


def skeleton_of(data):
    """The skeleton an asset hangs on, from the registry's entry: /Game/…/SK_Crab."""
    said = str(data.get_tag_value("Skeleton") or "")
    return (said.split("'")[1] if "'" in said else said).split(".")[0]


def near(path, other):
    """How many folders two assets share."""
    count = 0
    for a, b in zip(path.split("/"), other.split("/")):
        if a != b:
            break
        count += 1
    return count


def write(asset, path, options):
    said = unreal.GLTFExporter.export_to_gltf(asset, path, options, set())
    if not os.path.isfile(path):
        why = [str(x) for x in getattr(said, "errors", [])] or [str(x) for x in getattr(said, "warnings", [])]
        raise RuntimeError("%s did not export: %s" % (asset.get_path_name(), "; ".join(why) or "ue_log filter GLTF says why"))


if not hasattr(unreal, "GLTFExporter"):
    raise RuntimeError("the engine's GLTF Exporter plugin is off in this project; turn GLTFExporter on in the .uproject and start the editor again")
asset = load(ARGS["asset"])
asked = ARGS.get("clips")
first = ARGS.get("clip")
if isinstance(asset, unreal.AnimSequence):
    # A clip is shown on the body it was made for: the nearest mesh of its skeleton.
    clip = asset.get_path_name().split(".")[0]
    skeleton = skeleton_of(unreal.AssetRegistryHelpers.create_asset_data(asset)) or asset.get_editor_property("skeleton").get_path_name().split(".")[0]
    bodies = [str(d.package_name) for d in of_class("SkeletalMesh") if skeleton_of(d) == skeleton]
    if not bodies:
        raise RuntimeError("no skeletal mesh in /Game uses the skeleton of %s" % clip)
    bodies.sort(key=lambda p: (-near(p, clip), p))
    asset = load(bodies[0], "mesh")
    first = first or clip
    asked = [clip] + [c for c in asked if c.split(".")[0] != clip] if asked is not None else None
if not isinstance(asset, (unreal.StaticMesh, unreal.SkeletalMesh)):
    raise RuntimeError("%s is a %s; give a static mesh, a skeletal mesh or an animation" % (ARGS["asset"], asset.get_class().get_name()))

package = asset.get_path_name().split(".")[0]
clips, left = [], 0
if isinstance(asset, unreal.SkeletalMesh):
    if asked is None:
        skeleton = asset.get_editor_property("skeleton").get_path_name().split(".")[0]
        found = [d for d in of_class("AnimSequence") if skeleton_of(d) == skeleton and str(d.get_tag_value("AdditiveAnimType") or "AAT_None").endswith("AAT_None")]
        found = sorted((str(d.package_name) for d in found), key=lambda p: (p != (first or "").split(".")[0], -near(p, package), p))
        clips, left = sorted(found[:MOST]), max(0, len(found) - MOST)
    else:
        clips = [c.split(".")[0] for c in asked]
elif asked:
    raise RuntimeError("%s is a static mesh and plays no clips" % package)

folder = ARGS["folder"]
started = time.time()
options = unreal.GLTFExportOptions()
bake = unreal.GLTFMaterialBakeSize()
for key, value in dict(x=1024, y=1024, auto_detect=False).items():
    bake.set_editor_property(key, value)
for key, value in dict(default_material_bake_size=bake, texture_image_format=unreal.GLTFTextureImageFormat.JPEG, texture_image_quality=90).items():
    options.set_editor_property(key, value)
file = os.path.join(folder, "mesh.glb")
write(asset, file, options)
alone = unreal.GLTFExportOptions()
alone.set_editor_property("export_preview_mesh", False)
out = []
for at, path in enumerate(clips):
    sequence = load(path, "animation")
    if not isinstance(sequence, unreal.AnimSequence):
        raise RuntimeError("%s is a %s, not an animation" % (path, sequence.get_class().get_name()))
    to = os.path.join(folder, "clip%d.glb" % at)
    write(sequence, to, alone)
    out.append({"name": sequence.get_name(), "asset": path, "file": to})
names = [c["name"] for c in out]
said = {}
if isinstance(asset, unreal.SkeletalMesh):
    said = {"skeleton": asset.get_editor_property("skeleton").get_path_name().split(".")[0], "bones": len(Skeleton(asset).names), "lods": unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).get_lod_count(asset)}
first = (first or "").split(".")[0].rsplit("/", 1)[-1]
idle = next((n for n in names if "idle" in n.lower()), names[0] if names else None)
emit(dict(said, **{"asset": package, "name": asset.get_name(), "file": file, "clips": out, "left_out": left,
      "clip": first if first in names else idle, "seconds": round(time.time() - started, 2)}))

# Runs import_art.py against a stand-in for the editor whose Interchange finds the parts of a file the way
# the engine's does. Usage: python3 run_art.py <folder>, with the steps that unreal_art_tests.rs writes
# (exit status 0 when all holds). What the stand-in copies, by UE 5.9.0's source (5.8.2 differs where said):
#   ImportInternal                 InterchangeManager.cpp:1770    over an asset of the file's name it is a reimport of it
#   ShouldReimportFactoryNode      InterchangeTaskImportObject.cpp:56   one of its kind, or the same uid, or the same label
#   the uid of a clip, a texture   InterchangeGltfAnimation.cpp:742, GLTFAsset.cpp:224    has its place in the file's list
#   an asset that is there         InterchangeTaskImportObject.cpp:488  skipped; 5.8.2 opens a window first
#   what a reimport switches off   InterchangeGenericMeshPipeline.cpp:209, AnimationPipeline.cpp:243, TexturePipeline.cpp:385
#   what the asset keeps           InterchangeManager.cpp:2306      its node, and every pipeline; a Python one inside an asset of its own
#   what refers to an asset        read from the disk between two frames: not what was saved in this one
# Seen in both real editors by real_import.py, and so put here (2026-12-22): the last two, folders by kind where
# the project's own settings say so, and the slot "-1" of a sparser version with collision in it.
# A property or function that is not listed here does not exist: a wrong name fails as it would there.
import contextlib, hashlib, io, json, math, os, shutil, struct, sys, types

import place_59
import stand_in_59 as newer

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.dirname(HERE)
STEPS = sys.argv[1]
VERSION = [5, 9]


class Obj(object):
    """An object with exactly the properties it is made with."""
    def __init__(self, **have):
        self.__dict__.update(have)

    def get_editor_property(self, key):
        if key not in self.__dict__:
            raise Exception("%s: Failed to find property '%s'" % (type(self).__name__, key))
        return self.__dict__[key]

    def set_editor_property(self, key, value, notify_mode="DEFAULT"):
        self.get_editor_property(key)
        self.__dict__[key] = value
        # A texture is built after every change that is told of; two at a time lose its pixels.
        if notify_mode != "NEVER" and "compression_settings" in self.__dict__:
            builds[id(self)] = builds.get(id(self), 0) + 1


builds = {}  # how often each texture was built by a change of ours, in this run


def V(x, y, z):
    return Obj(x=float(x), y=float(y), z=float(z))


# ---- assets

world, tags, saved = {}, {}, []
state = {"windows": 0, "after": None, "dirty": set(), "unsaved": set()}


class Asset(Obj):
    data, path = None, None

    def get_path_name(self):
        return "%s.%s" % (self.path, self.get_name())

    def get_name(self):
        return self.path.rsplit("/", 1)[1]

    def get_class(self):
        return Obj(get_name=lambda: type(self).__name__)

    def get_outermost(self):
        return Obj(get_name=lambda: self.path)


class StaticMesh(Asset):
    def __init__(self):
        Asset.__init__(self, static_materials=[], nanite_settings=Obj(enabled=False, fallback_target=None, fallback_percent_triangles=0.5, shape_preservation="NONE"), lods=1, hulls=0)

    def get_bounds(self):
        return self.box

    def get_num_lods(self):
        return self.lods

    def get_num_sections(self, lod):
        return len(self.static_materials)

    def set_material(self, at, m):
        self.static_materials[at].material_interface = m

    def find_socket(self, name):
        return self.sockets.get(name)


class SkeletalMesh(Asset):
    def __init__(self):
        Asset.__init__(self, materials=[], skeleton=None, physics_asset=None)
        self.lods = 1

    get_bounds = StaticMesh.get_bounds
    find_socket = StaticMesh.find_socket

    def get_all_morph_target_names(self):
        return self.faces


class AnimSequenceBase(Asset):
    pass


class AnimSequence(AnimSequenceBase):
    def __init__(self):
        AnimSequenceBase.__init__(self, skeleton=None)

    def get_play_length(self):
        return self.long


class Skeleton(Asset):
    def __init__(self):
        Asset.__init__(self, bones={})


class PhysicsAsset(Asset):
    def __init__(self):
        Asset.__init__(self)
        newer.guess(self)


class LandscapeLayerInfoObject(Asset):
    def set_blend_method(self, how):
        self.how = how


class Texture2D(Asset):
    def __init__(self):
        Asset.__init__(self, srgb=True, compression_settings="TC_DEFAULT", virtual_texture_streaming=False, mip_gen_settings="TMGS_FROM_TEXTURE_GROUP", never_stream=False, address_y="TA_WRAP",
                       filter="TF_DEFAULT", lod_group="TEXTUREGROUP_WORLD")


class Texture2DArray(Asset):
    def __init__(self):
        Asset.__init__(self, srgb=True, never_stream=False, compression_settings="TC_DEFAULT", lod_group="TEXTUREGROUP_WORLD")


class Material(Asset):
    def __init__(self):
        Asset.__init__(self, used_with_skeletal_mesh=False, used_with_morph_targets=False, used_with_instanced_static_meshes=False, used_with_nanite=False,
                       material_domain="MD_SURFACE", blend_mode="BLEND_OPAQUE", shading_model="MSM_DEFAULT_LIT", two_sided=False, dither_opacity_mask=False, opacity_mask_clip_value=0.3333, translucency_lighting_mode=None, translucency_pass=None, refraction_method=None, tangent_space_normal=True, is_sky=False, max_world_position_offset_displacement=0.0, blendable_location="BL_SCENE_COLOR_AFTER_TONEMAPPING")
        self.pins, self.nodes, self.use_material_attributes = {}, [], False


class MaterialInstanceConstant(Asset):
    def __init__(self):
        Asset.__init__(self, base_property_overrides=Obj(**dict((k, None) for k in ("override_blend_mode", "blend_mode", "override_two_sided", "two_sided", "override_opacity_mask_clip_value", "opacity_mask_clip_value"))))
        self.parent, self.values = None, {}  # `parent` is a property of the engine's
        self.override_subsurface_profile, self.subsurface_profile = False, None


class SubsurfaceProfile(Asset):
    def __init__(self):
        Asset.__init__(self, settings=Obj(**dict.fromkeys(("enable_burley", "enable_mean_free_path", "surface_albedo", "mean_free_path_color", "mean_free_path_distance", "world_unit_scale")), roughness0=0.75, roughness1=1.3, lobe_mix=0.85))


class LevelSequence(Asset):
    def __init__(self, clip):
        Asset.__init__(self)
        self.section = Obj(params=Obj(animation=clip))
        self.tracks = [MovieSceneSkeletalAnimationTrack(sections=[self.section])]


class MovieSceneSkeletalAnimationTrack(Obj):
    pass


class World(Asset):
    pass


class Expression(Obj):
    """A node of a material's graph, of a class that has these properties and no others."""
    def get_class(self):
        return Obj(get_name=lambda: self.__dict__["cls"].name)

    def get_editor_property(self, key):
        value = Obj.get_editor_property(self, key)
        return Obj(**value.__dict__) if type(value) is Obj else value  # a struct comes as a new one each time


class GraphNode(tuple):
    name = ""


def nodes(**all_):
    out = {}
    for name, have in all_.items():
        out[name] = GraphNode(have)
        out[name].name = name
    return out


def add_node(m, cls, x, y):
    e = Expression(**dict.fromkeys(cls))
    e.__dict__.update(cls=cls, of=m, at=(x, y))
    m.nodes.append(e)
    return e


def clear_nodes(m):
    del m.nodes[:]
    m.pins.clear()


KINDS = dict((c.__name__, c) for c in (StaticMesh, SkeletalMesh, Skeleton, AnimSequence, PhysicsAsset, Texture2D, Texture2DArray, Material, MaterialInstanceConstant, SubsurfaceProfile))


def keep(path, asset):
    asset.path = path
    world[path], tags[path] = asset, {}
    return asset


# ---- the file, as the glTF translator reads it

class File(object):
    def __init__(self, path):
        raw = open(path, "rb").read()
        self.path, self.md5 = path, hashlib.md5(raw).hexdigest()
        self.stem = os.path.basename(path).rsplit(".", 1)[0]
        end = 20 + struct.unpack("<I", raw[12:16])[0] if raw[:4] == b"glTF" else 0
        self.doc = json.loads(raw[20:end]) if end else {"images": [{"name": self.stem}]}
        self.bytes = raw[end + 8:] if end else raw

    def rows(self, at):
        a = self.doc["accessors"][at]
        v = self.doc["bufferViews"][a["bufferView"]]
        wide = {"SCALAR": 1, "VEC3": 3}[a["type"]]
        flat = struct.unpack_from("<%df" % (a["count"] * wide), self.bytes, v["byteOffset"])
        return [flat[n:n + wide] for n in range(0, len(flat), wide)]

    def joints(self):
        nodes, up = self.doc["nodes"], {}
        for at, node in enumerate(nodes):
            for child in node.get("children", []):
                up[child] = at
        ours = self.doc["skins"][0]["joints"]
        return dict((nodes[j]["name"], (nodes[up[j]]["name"] if up.get(j) in ours else None, nodes[j]["translation"])) for j in ours)

    def clip(self, at):
        """{bone: [(second, place)]} of the clip at that place in the list."""
        said = self.doc["animations"][at]
        return dict((self.doc["nodes"][c["target"]["node"]]["name"], list(zip([k[0] for k in self.rows(said["samplers"][c["sampler"]]["input"])], self.rows(said["samplers"][c["sampler"]]["output"])))) for c in said["channels"] if c["target"]["path"] == "translation")


class Node(object):
    def __init__(self, uid, kind_, label, targets=(), asset_name=None, at=None):
        self.uid, self.kind, self.label, self.targets, self.named, self.at = uid, kind_, label, list(targets), asset_name, at
        self.enabled, self.ref, self.sub, self.skeleton = True, None, None, None

    def get_object_class(self):
        return Obj(get_name=lambda: self.kind) if self.kind else None

    def get_target_node_uids(self):
        return self.targets

    def get_display_label(self):
        return self.label

    def set_display_label(self, label):
        self.label = label
        return True

    def get_asset_name(self):
        return self.named or self.label

    def set_asset_name(self, name):
        self.named = name
        return True

    def is_enabled(self):
        return self.enabled

    def set_enabled(self, on):
        self.enabled = on
        return True

    def set_custom_reference_object(self, path):
        self.ref = path.path
        return True

    def get_custom_reference_object(self):
        return self.ref

    def get_custom_sub_path(self):
        return self.sub

    def set_custom_sub_path(self, path):
        self.sub = path
        return True


class Container(object):
    def __init__(self):
        self.translated, self.factory = {}, {}

    def get_nodes(self, cls):
        assert cls is fake.InterchangeFactoryBaseNode
        return list(self.factory)

    def get_factory_node(self, uid):
        return self.factory.get(uid)

    def get_node(self, uid):
        return self.translated.get(uid)


class InterchangePythonPipelineBase(Obj):
    pass


class InterchangePythonPipelineAsset(Obj):
    """What the engine puts a Python pipeline in when it keeps one."""
    def __init__(self, held):
        Obj.__init__(self, python_class=type(held))

    def get_path_name(self):
        return "/Game/Pipelines/%s" % self.python_class.__name__


class InterchangeGenericAssetsPipeline(Obj):
    def __init__(self):
        Obj.__init__(self, asset_type_sub_folders=False, scene_name_sub_folder=False, use_source_name_for_asset=True,
                     common_meshes_properties=Obj(recompute_normals=True, vertex_color_import_option=None),
                     common_skeletal_meshes_and_animations_properties=Obj(skeleton=None, import_only_animations=False),
                     material_pipeline=Obj(import_materials=True, texture_pipeline=Obj(import_textures=True)),
                     mesh_pipeline=Obj(build_nanite=True, create_physics_asset=True))

    def run(self, box, file, reimported):
        doc, common = file.doc, self.common_skeletal_meshes_and_animations_properties
        skeleton, only_clips = common.skeleton, common.import_only_animations
        physics, textures = self.mesh_pipeline.create_physics_asset, self.material_pipeline.texture_pipeline.import_textures
        if isinstance(reimported, SkeletalMesh):
            skeleton, physics = reimported.skeleton, physics and reimported.physics_asset is None
        if isinstance(reimported, AnimSequence):
            skeleton, only_clips = reimported.skeleton, True
        if reimported is not None and not isinstance(reimported, Texture2D):
            textures = False
        put = lambda node: box.factory.__setitem__(node.uid, node)
        if doc.get("skins"):
            root = "\\Scene\\%s_scene_0\\%s_joint_1" % (file.stem, file.stem)
            put(Node("Factory_" + root, "Skeleton", file.stem + "_Skeleton"))
            if skeleton is not None:
                box.factory["Factory_" + root].enabled, box.factory["Factory_" + root].ref = False, skeleton.get_path_name()
            put(Node("Factory_lod", None, "LodData0"))
            mesh = Node("Factory_\\Mesh\\%s_mesh_0" % file.stem, "SkeletalMesh", file.stem)
            mesh.enabled = not only_clips
            put(mesh)
            if physics and not only_clips:
                put(Node("Factory_\\Mesh\\%s_PhysicsAsset" % file.stem, "PhysicsAsset", file.stem + "_PhysicsAsset"))
            clips = doc.get("animations", [])
            for at, clip in enumerate(clips):
                track = "\\SkeletalAnimation\\%s_%d" % (root, at)
                box.translated[track] = Obj(get_display_label=lambda clip=clip: clip["name"])
                node = Node("Factory_" + track, "AnimSequence", file.stem + clip["name"] if len(clips) > 1 else file.stem + ("" if only_clips else "_Anim"), [track], at=at)
                put(node)
            for node in box.factory.values():
                node.skeleton = skeleton
        elif doc.get("meshes"):
            put(Node("Factory_\\Mesh\\%s_mesh_0" % file.stem, "StaticMesh", file.stem))
        if textures:
            for at, image in enumerate(doc.get("images", [])):
                put(Node("Factory_\\Texture\\%s_texture_%d" % (file.stem, at), "Texture2D", image["name"], ["\\Texture\\%s_texture_%d" % (file.stem, at)], asset_name=image["name"], at=at))
                box.translated["\\Texture\\%s_texture_%d" % (file.stem, at)] = Obj(get_display_label=lambda image=image: image["name"])
        if self.material_pipeline.import_materials:
            for at, m in enumerate(doc.get("materials", [])):
                put(Node("Factory_\\Shader\\%s_material_%d" % (file.stem, at), "Material", m["name"], at=at))


class ImportData(object):
    def __init__(self, file, uid, node, pipelines):
        self.file, self.md5, self.node_unique_id, self.node = file.path, file.md5, uid, node
        self.pipelines = [InterchangePythonPipelineAsset(p) if isinstance(p, InterchangePythonPipelineBase) else p for p in pipelines]

    def get_editor_property(self, key):
        assert key == "node_unique_id", key
        return self.node_unique_id

    def get_pipelines(self):
        return list(self.pipelines)

    def set_pipelines(self, pipelines):
        self.pipelines = list(pipelines)

    def get_stored_factory_node(self, uid):
        return self.node if uid == self.node_unique_id else None

    def script_get_first_filename(self):
        return self.file

    def scripted_add_filename(self, path, at, label):
        assert at == 0
        self.file = path


def made_of(asset, file, node):
    """What a factory puts into an asset, new or there already."""
    doc = file.doc
    if isinstance(asset, (StaticMesh, SkeletalMesh)):
        corners = [doc["accessors"][part["attributes"]["POSITION"]] for part in doc["meshes"][0]["primitives"]]
        low, high = [[least(c[end][k] for c in corners) * 100 for k in (0, 2, 1)] for least, end in ((min, "min"), (max, "max"))]
        asset.box = Obj(origin=V(*[(a + b) / 2 for a, b in zip(low, high)]), box_extent=V(*[(b - a) / 2 for a, b in zip(low, high)]))
        key = "static_materials" if isinstance(asset, StaticMesh) else "materials"
        had = dict((s.material_slot_name, s.material_interface) for s in asset.__dict__[key])
        asset.__dict__[key] = [Obj(material_slot_name=m["name"], material_interface=had.get(m["name"])) for m in doc["materials"]]
        asset.hulls = len(doc["meshes"]) - 1
        # As the engine leaves them: its change of axes laid over how each stands.
        asset.sockets = dict((node["name"][7:], Obj(relative_rotation=newer.Rotator(roll=-90, yaw=180), relative_scale=V(-1, 1, 1))) for node in doc["nodes"] if node["name"].startswith("SOCKET_"))
        asset.faces = doc["meshes"][0].get("extras", {}).get("targetNames", [])
    if isinstance(asset, SkeletalMesh):
        skeleton = node.skeleton or world.get(next(n.ref for n in node.box.factory.values() if n.kind == "Skeleton").split(".")[0])
        asset.joints, asset.skeleton = file.joints(), skeleton
        for bone, (up, _) in asset.joints.items():
            state["unsaved"] |= set() if bone in skeleton.bones else {skeleton.path}
            assert skeleton.bones.setdefault(bone, up) == up, "the engine would ask in a window whether to make the skeleton again"
    if isinstance(asset, AnimSequence):
        asset.skeleton = node.skeleton or world[next(n.ref for n in node.box.factory.values() if n.kind == "Skeleton").split(".")[0]]
        asset.keys, asset.rest = file.clip(node.at), file.joints()
        asset.curves = dict.fromkeys(doc["meshes"][0].get("extras", {}).get("targetNames", []), 1.0)
        asset.long = max(k[-1][0] for k in asset.keys.values())
    if isinstance(asset, Texture2D):
        image = doc["images"][node.at]
        view = doc["bufferViews"][image["bufferView"]] if "bufferView" in image else None
        asset.pixels = hashlib.md5(file.bytes[view["byteOffset"]:view["byteOffset"] + view["byteLength"]] if view else file.bytes).hexdigest()


def interchange(folder, path, replace, automated, pipelines, reimport=None, name=""):
    file = File(path)
    if reimport is None and replace:
        there = world.get("%s/%s" % (folder, name or file.stem))
        reimport = there if there is not None and there.data else None
        folder = there.path.rsplit("/", 1)[0] if reimport is not None else folder
    box, came = Container(), []
    for pipeline in pipelines:
        if isinstance(pipeline, InterchangePythonPipelineBase):
            pipeline.scripted_execute_pipeline(box, [], folder)
        else:
            pipeline.run(box, file, reimport)
    for node in list(box.factory.values()):
        node.box = box
        if not node.kind or not node.enabled:
            continue
        at = "%s/%s" % (folder, node.get_asset_name())
        if reimport is not None:
            alike = [n for n in box.factory.values() if n.kind == node.kind]
            stored = reimport.data.node
            if len(alike) == 1:
                fits = type(reimport).__name__ == node.kind
            else:
                fits = stored.kind == node.kind and (stored.uid == node.uid or stored.label == node.label and not stored.sub)
            if not fits:
                continue
            node.label = node.named = reimport.get_name()
            asset = reimport
        elif at in world:
            if not replace:
                state["windows"] += VERSION[1] == 8  # InterchangeTaskImportObject.cpp:482 of 5.8.2 asks, automated or not
                node.ref = world[at].get_path_name()
                continue
            asset = world[at]
        else:
            asset = keep(at, KINDS[node.kind]())
            if node.kind == "StaticMesh":
                asset.nanite_settings.enabled = next(p for p in pipelines if isinstance(p, InterchangeGenericAssetsPipeline)).mesh_pipeline.build_nanite
            if node.kind == "PhysicsAsset":
                world["%s/%s" % (folder, file.stem)].physics_asset = asset
        node.ref = asset.get_path_name()
        made_of(asset, file, node)
        stored = Node(node.uid, node.kind, node.label, node.targets, node.named)
        asset.data = ImportData(file, node.uid, stored, pipelines)
        came.append(asset)
    if state["after"]:
        state["after"](came)
    return came


class Manager(object):
    def get_asset_import_data(self, asset):
        return asset.data

    def reimport_asset(self, asset, p):
        assert p.is_automated
        if asset.data is None:
            return None
        return interchange(asset.path.rsplit("/", 1)[0], asset.data.file, p.replace_existing, True, p.override_pipelines, reimport=asset)


class InterchangePipelineStackOverride(Obj):
    def __init__(self):
        Obj.__init__(self, override_pipelines=[])

    def add_pipeline(self, p):
        if not isinstance(p, (InterchangeGenericAssetsPipeline, InterchangePythonPipelineBase)):
            raise TypeError("Cannot nativize '%s' as 'PipelineBase' (ObjectProperty)" % type(p).__name__)
        self.override_pipelines.append(p)

    def add_python_pipeline(self, p):
        if not isinstance(p, InterchangePythonPipelineBase):
            raise TypeError("Cannot nativize '%s' as 'PipelineBase' (ObjectProperty)" % type(p).__name__)
        self.override_pipelines.append(p)


def import_tasks(tasks):
    for t in tasks:
        if t.options is None:  # a picture that comes from no model: a .dds of many layers is an array
            keep("%s/%s" % (t.destination_path, t.destination_name), Texture2DArray() if t.filename.endswith(".dds") else Texture2D())
            assert os.path.exists(t.filename)
            continue
        interchange(t.destination_path, t.filename, t.replace_existing, t.automated, t.options.override_pipelines, name=t.destination_name)


# ---- the level, and what else refers to assets

class SceneComponent(Obj):
    def get_path_name(self):
        return self.at


class MeshComponent(SceneComponent):
    pass


class StaticMeshComponent(MeshComponent):
    pass


class SkeletalMeshComponent(MeshComponent):
    """Placed in the level, or made by common.py to read a mesh's bones."""
    def set_skeletal_mesh_asset(self, mesh):
        self.mesh = mesh

    def get_skeletal_mesh_asset(self):
        return self.mesh

    def get_num_bones(self):
        return len(self.mesh.joints)

    def get_bone_name(self, at):
        return list(self.mesh.joints)[at]

    def get_parent_bone(self, bone):
        return self.mesh.joints[bone][0] or "None"

    def get_ref_pose_transform(self, at):
        return moved(list(self.mesh.joints.values())[at][1])


def moved(p):
    return Obj(translation=V(p[0] * 100, p[2] * 100, p[1] * 100), rotation=Obj(x=0., y=0., z=0., w=1.), scale3d=V(1, 1, 1))


class Actor(Obj):
    def get_actor_label(self):
        return self.label

    def get_components_by_class(self, cls):
        return [c for c in (self.component,) if isinstance(c, cls)]


class StaticMeshActor(Actor):
    pass


class SkeletalMeshActor(Actor):
    pass


actors, links = [], {}
unread = {}  # file of the project -> what it refers to, saved in this frame: the registry has not read it


def saves(path, *refers):
    """A map or a sequence saved a moment ago."""
    file = os.path.join(STEPS, "Content", path[len("/Game/"):] + ".umap")
    os.makedirs(os.path.dirname(file), exist_ok=True)
    open(file, "w").close()
    unread[file] = (path, refers)


def scan(files):
    for file in files:
        path, refers = unread.pop(file, (None, ()))
        for one in refers:
            links.setdefault(one, []).append(path)


def place(label, asset, clip=None):
    if isinstance(asset, StaticMesh):
        actors.append(StaticMeshActor(label=label, component=StaticMeshComponent(at="Town:" + label, static_mesh=asset)))
    else:
        c = SkeletalMeshComponent(at="Town:" + label, animation_data=Obj(anim_to_play=clip))
        c.mesh = asset
        actors.append(SkeletalMeshActor(label=label, component=c))


def record(asset):
    """What the registry knows of an asset."""
    values = {}
    if asset.data:
        values["AssetImportData"] = json.dumps([{"RelativeFilename": os.path.relpath(asset.data.file, STEPS), "Timestamp": "1", "FileMD5": asset.data.md5}])
    if isinstance(asset, SkeletalMesh):
        values["Skeleton"] = "/Script/Engine.Skeleton'%s'" % asset.skeleton.get_path_name()
    return Obj(package_name=asset.path, asset_name=asset.get_name(), asset_class_path=Obj(asset_name=type(asset).__name__), get_tag_value=values.get, get_asset=lambda: asset)


REGISTRY = Obj(is_loading_assets=lambda: False, wait_for_completion=None,
               get_assets_by_package_name=lambda path: [record(world[str(path)])] if str(path) in world else [],
               get_assets_by_path=lambda path, recursive: [record(a) for p, a in list(world.items()) if p.startswith(path + "/") and not p.startswith("/Engine/")],
               scan_modified_asset_files=scan, get_referencers=lambda path, options: links.get(path, []))


def set_value(mi, name, value):
    mi.values[name] = value
    return True


def save(asset, only_dirty):
    assert not asset.data or all(isinstance(p, InterchangeGenericAssetsPipeline) for p in asset.data.pipelines), "%s would be saved with a pipeline no other session knows" % asset.path
    assert not isinstance(asset, World)
    saved.append(asset.path)
    state["unsaved"].discard(asset.path)
    return True


class Pose(object):
    def __init__(self, clip, t):
        self.local = dict((bone, list(place)) for bone, (_, place) in clip.rest.items())
        for bone, keys in clip.keys.items():
            after = next((k for k in keys if k[0] >= t - 1e-6), keys[-1])
            before = [k for k in keys if k[0] <= t + 1e-6][-1]
            part = 0 if after[0] <= before[0] else (t - before[0]) / (after[0] - before[0])
            self.local[bone] = [a + (b - a) * part for a, b in zip(before[1], after[1])]


def import_lod(mesh, at, path):
    file = File(path)
    mesh.lods = max(mesh.lods, at + 1)
    if any(node["name"].startswith("UCX_") for node in file.doc["nodes"]):  # it is drawn, with a slot of its own
        mesh.static_materials.append(Obj(material_slot_name="-1", material_interface=None))
    return at


meshes = Obj(get_simple_collision_count=lambda m: 0, get_convex_collision_count=lambda m: m.hulls, set_nanite_settings=lambda m, n, now: setattr(m, "nanite_settings", n), import_lod=lambda mesh, at, file: import_lod(mesh, at, file))
meshes.set_lod_screen_sizes = lambda m, sizes: not m.__dict__.update(screens=list(sizes)) and len(sizes) == m.lods
meshes.get_lod_material_slot = lambda m, lod, section: section
meshes.enable_section_cast_shadow = lambda m, throws, lod, section: m.__dict__.setdefault("throws", {}).__setitem__((lod, section), throws)
SUBSYSTEMS = {"level": Obj(is_in_play_in_editor=lambda: False), "meshes": meshes, "actors": Obj(get_all_level_actors=lambda: list(actors)),
              "editor": Obj(get_editor_world=lambda: Obj(get_outermost=lambda: Obj(get_name=lambda: "/Game/Maps/Town")))}
# What a script finds in 5.9 and not in 5.8.
NEWER = {"PhysicsAssetEditorSubsystem": "bodies", "LandscapeEditorSubsystem": "land"}
SUBSYSTEMS["bodies"] = newer.PhysicsAssetEditorSubsystem()
names = lambda *all_: Obj(**dict((n, n) for n in all_))
passes = lambda cls: cls
fake = types.ModuleType("unreal")
fake.__dict__.update(KINDS)
fake.__dict__.update(
    LevelSequence=LevelSequence, World=World, MovieSceneSkeletalAnimationTrack=MovieSceneSkeletalAnimationTrack, AnimSequenceBase=AnimSequenceBase,
    MovieSceneSequenceExtensions=Obj(get_bindings=lambda sequence: [sequence]), MovieSceneBindingExtensions=Obj(get_tracks=lambda binding: binding.tracks), MovieSceneTrackExtensions=Obj(get_sections=lambda track: track.sections),
    MeshComponent=MeshComponent, StaticMeshComponent=StaticMeshComponent, SkeletalMeshComponent=SkeletalMeshComponent, StaticMeshActor=StaticMeshActor, SkeletalMeshActor=SkeletalMeshActor,
    new_object=lambda cls: cls(), load_asset=lambda path: world.get(str(path).split(".")[0]), SoftObjectPath=lambda path: Obj(path=path),
    Paths=Obj(convert_relative_path_to_full=os.path.abspath, project_content_dir=lambda: os.path.join(STEPS, "Content")), InterchangePythonPipelineAsset=InterchangePythonPipelineAsset,
    AnimationLibrary=Obj(get_animation_curve_names=lambda clip, sort: list(clip.curves), get_float_value_at_time=lambda clip, face, t: clip.curves[face] * t / clip.long,
        is_valid_anim_notify_track_name=lambda clip, track: track in clip.__dict__.setdefault("told", {}), add_animation_notify_track=lambda clip, track: clip.told.__setitem__(track, []),
        remove_animation_sync_markers_by_track=lambda clip, track: clip.told[track].clear(), add_animation_sync_marker=lambda clip, marker, t, track: clip.told[track].append((marker, t)),
        does_curve_exist=lambda clip, name, sort: name in clip.told, remove_curve=lambda clip, name: clip.told.pop(name), add_curve=lambda clip, name, sort: clip.told.__setitem__(name, []),
        add_float_curve_keys=lambda clip, name, times, values: clip.told[name].extend(zip(times, values))), RawCurveTrackTypes=names("RCT_FLOAT"),
    SkeletalMeshEditorSubsystem=Obj(import_lod=lambda mesh, at, file: import_lod(mesh, at, file)), uclass=lambda: passes, ufunction=lambda override: passes,
    InterchangePythonPipelineBase=InterchangePythonPipelineBase, InterchangeGenericAssetsPipeline=InterchangeGenericAssetsPipeline, InterchangeFactoryBaseNode="factory nodes",
    InterchangePipelineStackOverride=InterchangePipelineStackOverride, InterchangeManager=Obj(get_interchange_manager_scripted=lambda: MANAGER), InterchangeVertexColorImportOption=names("IVCIO_REPLACE"),
    ImportAssetParameters=lambda: Obj(is_automated=False, replace_existing=True, override_pipelines=[], reimport_asset=None),
    AssetImportTask=lambda: Obj(filename="", destination_path="", destination_name="", automated=False, replace_existing=False, save=False, options=None),
    AssetToolsHelpers=Obj(get_asset_tools=lambda: Obj(import_asset_tasks=import_tasks, create_asset=lambda name, folder, cls, factory: keep("%s/%s" % (folder, name), cls()))),
    AssetRegistryHelpers=Obj(get_asset_registry=lambda: REGISTRY), AssetRegistryDependencyOptions=lambda **k: k,
    EditorAssetLibrary=Obj(get_metadata_tag=lambda a, key: tags[a.path].get(key, ""), set_metadata_tag=lambda a, key, value: tags[a.path].__setitem__(key, value), save_loaded_asset=save),
    EditorLoadingAndSavingUtils=Obj(get_dirty_map_packages=lambda: [Obj(get_name=lambda p=p: p) for p in state["dirty"]], get_dirty_content_packages=lambda: [Obj(get_name=lambda p=p: p) for p in state["unsaved"]]),
    LevelEditorSubsystem="level", StaticMeshEditorSubsystem="meshes", EditorActorSubsystem="actors", UnrealEditorSubsystem="editor", get_editor_subsystem=SUBSYSTEMS.__getitem__,
    MaterialFactoryNew=Obj, MaterialInstanceConstantFactoryNew=Obj, LinearColor=lambda r, g, b, a=1.0: Obj(r=r, g=g, b=b, a=a),
    MaterialShadingModel=names("MSM_DEFAULT_LIT", "MSM_TWO_SIDED_FOLIAGE", "MSM_THIN_TRANSLUCENT", "MSM_SUBSURFACE_PROFILE", "MSM_CLEAR_COAT", "MSM_CLOTH", "MSM_HAIR", "MSM_EYE", "MSM_UNLIT", "MSM_FROM_MATERIAL_EXPRESSION"), TranslucencyLightingMode=names("TLM_SURFACE_PER_PIXEL_LIGHTING"),
    MaterialTranslucencyPass=names("MTP_BEFORE_DOF", "MTP_AFTER_DOF"), RefractionMode=names("RM_2D_OFFSET"), CustomInput=lambda: Obj(input_name=None), CustomOutput=lambda: Obj(output_name=None, output_type=None), CustomMaterialOutputType=names("CMOT_FLOAT1", "CMOT_FLOAT2", "CMOT_FLOAT3", "CMOT_FLOAT4"), SubsurfaceProfileFactory=Obj,
    TextureMipValueMode=names("TMVM_NONE", "TMVM_MIP_BIAS"), MaterialSamplerType=names("SAMPLERTYPE_COLOR", "SAMPLERTYPE_NORMAL", "SAMPLERTYPE_MASKS", "SAMPLERTYPE_LINEAR_COLOR"), BlendMode=names("BLEND_OPAQUE", "BLEND_MASKED", "BLEND_TRANSLUCENT", "BLEND_ADDITIVE"),
    TextureCompressionSettings=names("TC_DEFAULT", "TC_NORMALMAP", "TC_MASKS", "TC_BC7", "TC_VECTOR_DISPLACEMENTMAP"), PropertyAccessChangeNotifyMode=names("ALWAYS", "DEFAULT", "NEVER"), TextureMipGenSettings=names("TMGS_NO_MIPMAPS"), TextureFilter=names("TF_BILINEAR", "TF_NEAREST"), MaterialDomain=names("MD_SURFACE", "MD_POST_PROCESS"), BlendableLocation=names("BL_SCENE_COLOR_AFTER_TONEMAPPING", "BL_SCENE_COLOR_AFTER_DOF"), SceneTextureId=names("PPI_POST_PROCESS_INPUT0", "PPI_BASE_COLOR", "PPI_SPECULAR"), TextureGroup=names("TEXTUREGROUP_WORLD"), NaniteFallbackTarget=names("PERCENT_TRIANGLES"),
    AnimPoseSpaces=names("LOCAL"), AnimPoseEvaluationOptions=lambda: Obj(should_retarget=False, optional_skeletal_mesh=None),
    AnimPoseExtensions=Obj(get_anim_pose_at_time=lambda clip, t, options: Pose(clip, t), get_bone_names=lambda pose: list(pose.local), get_bone_pose=lambda pose, bone, space: moved(pose.local[bone])),
    MaterialEditingLibrary=Obj(
        create_material_expression=add_node, delete_all_material_expressions=clear_nodes, get_material_expressions=lambda m: list(m.nodes), get_material_expression_node_position=lambda e: e.at, connect_material_expressions=lambda a, pin, b, onto: b.__dict__.setdefault("fed", {}).__setitem__(onto, a) or True, connect_material_property=lambda e, pin, onto: e.of.pins.__setitem__(onto, (e, pin)) or True,
        get_material_property_input_node=lambda m, onto: m.pins.get(onto, (None, ""))[0], get_material_property_input_node_output_name=lambda m, onto: m.pins[onto][1], recompile_material=lambda m: None,
        set_material_instance_parent=lambda mi, parent: setattr(mi, "parent", parent), update_material_instance=lambda mi: None,
        set_material_instance_vector_parameter_value=set_value, set_material_instance_scalar_parameter_value=set_value, set_material_instance_texture_parameter_value=set_value,
        get_material_instance_vector_parameter_value=lambda mi, name: mi.values[name], get_material_instance_scalar_parameter_value=lambda mi, name: mi.values[name], get_material_instance_texture_parameter_value=lambda mi, name: mi.values.get(name),
        get_material_instance_static_switch_parameter_value=lambda mi, name: mi.values.get(name, False), set_material_instance_static_switch_parameter_value=set_value,
        get_texture_parameter_names=lambda m: ["Albedo Texture", "Normal"], get_vector_parameter_names=lambda m: ["Tint"], get_scalar_parameter_names=lambda m: ["Roughness Amount"]),
    **nodes(MaterialExpressionTextureCoordinate=("coordinate_index",), MaterialExpressionMultiply=("const_a", "const_b"), MaterialExpressionDivide=("const_a", "const_b"), MaterialExpressionMax=("const_a", "const_b"), MaterialExpressionPower=("const_exponent",),
            MaterialExpressionScalarParameter=("parameter_name", "default_value"), MaterialExpressionVectorParameter=("parameter_name", "default_value"), MaterialExpressionTextureSampleParameter2D=("parameter_name", "texture", "sampler_type", "mip_value_mode", "const_mip_value"),
            MaterialExpressionLinearInterpolate=("const_a", "const_b", "const_alpha"), MaterialExpressionCustom=("code", "inputs", "output_type", "description", "additional_outputs"), MaterialExpressionSceneDepth=(), MaterialExpressionLocalPosition=(), MaterialExpressionNoise=("scale", "levels", "output_min", "output_max", "turbulence", "quality"), MaterialExpressionLandscapeLayerBlend=("layers",),
            MaterialExpressionConstant=("r",), MaterialExpressionConstant2Vector=("r", "g"), MaterialExpressionSubtract=("const_a", "const_b"), MaterialExpressionAppendVector=(), MaterialExpressionMakeMaterialAttributes=(), MaterialExpressionFresnel=("exponent", "base_reflect_fraction"), MaterialExpressionOneMinus=(), MaterialExpressionSquareRoot=(), MaterialExpressionSaturate=(), MaterialExpressionThinTranslucentMaterialOutput=(), MaterialExpressionDDX=(), MaterialExpressionDDY=(), MaterialExpressionAdd=("const_a", "const_b"),
            MaterialExpressionTextureObjectParameter=("parameter_name", "texture", "sampler_type"), MaterialExpressionComponentMask=("r", "g", "b", "a"), MaterialExpressionStaticSwitchParameter=("parameter_name", "default_value"),
            MaterialExpressionVertexInterpolator=(), MaterialExpressionPreSkinnedPosition=(), MaterialExpressionPixelDepth=(), MaterialExpressionTangentOutput=(), MaterialExpressionConstant3Vector=("constant",), MaterialExpressionTransform=("transform_source_type", "transform_type"),
            MaterialExpressionTwoSidedSign=(), MaterialExpressionShadowReplace=(), MaterialExpressionShadingModel=("shading_model",), MaterialExpressionIf=("const_b",), MaterialExpressionSceneTexture=("scene_texture_id",), MaterialExpressionVertexColor=(),
            MaterialExpressionClamp=("min_default", "max_default")),
    MaterialVectorCoordTransformSource=names("TRANSFORMSOURCE_TANGENT"), MaterialVectorCoordTransform=names("TRANSFORM_WORLD"),
    load_module=lambda name: None, Vector=newer.Vector, Quat=newer.Quat, Rotator=newer.Rotator, Transform=newer.Transform, IntPoint=newer.IntPoint, ScopedEditorTransaction=newer.ScopedEditorTransaction,
    AggCollisionShape=newer.AggCollisionShape, ConstraintFrame=newer.ConstraintFrame, AngularConstraintMotion=newer.AngularConstraintMotion, LinearConstraintMotion=newer.LinearConstraintMotion, ConstraintInstanceBlueprintLibrary=newer.ConstraintInstanceBlueprintLibrary,
    LandscapeTargetLayerBlendMethod=names("NONE", "FINAL_WEIGHT_BLENDING"), LandscapeLayerBlendType=names("LB_WEIGHT_BLEND", "LB_ALPHA_BLEND"), LayerBlendInput=lambda: Obj(layer_name=None, blend_type=None, preview_weight=0., const_layer_input=None),
)
MANAGER = Manager()
sys.modules["unreal"] = fake
for path in ("/Engine/EngineResources/WhiteSquareTexture", "/Engine/EngineMaterials/FlatNormal", "/Engine/EngineMaterials/DefaultDiffuse_TC_Masks"):
    keep(path, Texture2D())


near = lambda a, b: all(abs(x - y) < 0.02 for x, y in zip(a, b))


def parts():
    """What the tool sends, in its own order, as unreal_art.rs has it: a part added there is tried here too."""
    with open(os.path.join(SRC, "..", "unreal_art.rs")) as rust:
        line = next(l for l in rust if l.startswith("const PY_IMPORT_ART"))
    own = [(piece.split("/")[-1],) for piece in line.split('"') if piece.endswith(".py")]
    assert len(own) > 5 and own[-1] == ("import_art.py",), own
    return [("common.py",), ("..", "rig_frame.py")] + own


def run(step, **more):
    plan = json.load(open(os.path.join(STEPS, step, "plan.json")))
    for own, source in plan["step"]:
        shutil.copyfile(own, source)
    plan.update(more)
    del saved[:]
    builds.clear()
    code = "ARGS_JSON = %r\n%s" % (json.dumps(plan), "\n".join(open(os.path.join(SRC, *at)).read() for at in parts()))
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        exec(compile(code, "import_art.py", "exec"), {})
    return json.loads([l for l in out.getvalue().splitlines() if l.startswith("RELAY_JSON:")][-1][len("RELAY_JSON:"):])


def check(cond, what):
    if not cond:
        print("FAIL at line %d:" % sys._getframe(1).f_lineno, json.dumps(what, indent=1) if isinstance(what, dict) else what)
        sys.exit(1)


def top(clip):
    """How high the hand is at the end of a clip: which movement is in it."""
    return round(Pose(clip, clip.long).local["hand_r"][1] - clip.rest["hand_r"][1][1], 3)


def begin(version):
    VERSION[1] = version
    for name, key in NEWER.items():
        fake.__dict__.pop(name, None)
        if version >= 9:
            fake.__dict__[name] = key
    fake.MaterialProperty = names("MP_SHADING_MODEL", "MP_BASE_COLOR", "MP_OPACITY", "MP_OPACITY_MASK", "MP_NORMAL", "MP_ROUGHNESS", "MP_METALLIC", "MP_SPECULAR", "MP_AMBIENT_OCCLUSION", "MP_EMISSIVE_COLOR", "MP_SUBSURFACE_COLOR", "MP_MATERIAL_ATTRIBUTES", "MP_REFRACTION",
                                  *(("MP_CUSTOM_DATA0", "MP_CUSTOM_DATA1") if version >= 9 else ()))
    SUBSYSTEMS["land"] = newer.LandscapeEditorSubsystem(keep, LandscapeLayerInfoObject)
    for path in [p for p in world if not p.startswith("/Engine/")]:
        del world[path]
    del actors[:]
    links.clear()
    unread.clear()
    state.update(windows=0, after=None, unsaved=set())
    sys.modules.pop("_relay_state", None)


for version in (8, 9):
    begin(version)
    first = run("first")
    man = "/Game/Man/"
    check(first["ok"] and "lost" not in first and sorted(first["new"]) == ["A_Man_About", "A_Man_Take", "MI_Man", "M_Art", "SK_Man", "SK_Man_PhysicsAsset", "SK_Man_Skeleton", "T_Man_BC", "T_Man_N", "T_Man_ORM"], first)
    check(first["checked"]["SK_Man"]["bones"] == 4 and first["checked"]["A_Man_Take"]["farthest_cm"] < 0.1 and len(saved) == 10, first)
    body, take, about, skin = [world[man + n] for n in ("SK_Man", "A_Man_Take", "A_Man_About", "MI_Man")]
    check((top(take), top(about)) == (0.4, 0.2) and body.materials[0].material_interface is skin and skin.values["BaseColorMap"] is world[man + "T_Man_BC"], "each movement in its own clip, and the painted material on")
    check([(world[man + n].srgb, world[man + n].compression_settings) for n in ("T_Man_BC", "T_Man_N", "T_Man_ORM")] == [(True, "TC_DEFAULT"), (False, "TC_NORMALMAP"), (False, "TC_MASKS")], "pictures as what they are used for")

    # Placed in the open level, played by a sequence, used in another map: all of it is still there after each of these.
    place("Penitent", body, take)
    scene, elsewhere = keep("/Game/Scenes/LS_Rise", LevelSequence(take)), keep("/Game/Maps/Hall", World())
    saves("/Game/Maps/Town", man + "SK_Man")
    saves("/Game/Scenes/LS_Rise", man + "A_Man_Take")
    links.update({man + "SK_Man": ["/Game/Maps/Hall"], man + "A_Man_Take": ["/Game/__ExternalActors__/Maps/Hall/A/BC/123"], man + "T_Man_BC": [man + "MI_Man"]})
    same = run("same")
    check(same["ok"] and "renewed" not in same and "new" not in same and same["saved"] == 0 and same["holds"] == {"in the open level": 1, "maps": ["/Game/Maps/Hall"], "sequences": ["/Game/Scenes/LS_Rise"], "others": 0}, same)

    second = run("second")
    check(second["ok"] and sorted(second["renewed"]) == ["A_Man_About", "T_Man_BC"] and second["new"] == ["A_Man_Hold"] and sorted(second["unchanged"]) == ["A_Man_Take", "MI_Man", "SK_Man", "T_Man_N", "T_Man_ORM"], second)
    check(world[man + "A_Man_About"] is about and world[man + "SK_Man"] is body and scene.section.params.animation is take, "the same assets")
    check((top(take), top(about), top(world[man + "A_Man_Hold"])) == (0.4, 0.35, 0.1), "a clip put before it in the file does not come into another's place")
    check(sorted(saved) == [man + n for n in ("A_Man_About", "A_Man_Hold", "T_Man_BC")] and state["windows"] == 0, saved)

    # Renewed each time, though the list moved: the engine alone would put Hold into Take, the second of two.
    everything = run("second", all=True)
    check(everything["ok"] and (top(take), top(about), top(world[man + "A_Man_Hold"])) == (0.4, 0.35, 0.1) and len(everything["renewed"]) == 7, everything)
    without = run("without", all=True)
    check(without["ok"] and top(take) == 0.4 and top(about) == 0.35 and "A_Man_About is not in SK_Man.glb any more" in without["gone_from_file"][0], without)

    # Bones: other parents are refused before anything is touched, more of them are welcome.
    before = dict((p, a.data.md5) for p, a in world.items() if a.data)
    refused = run("another_skeleton")
    check(not refused["ok"] and "hand_r hangs from spine_01 there and from lowerarm_r in the file" in refused["failed"][0] and "Nothing of the file was imported" in refused["failed"][0], refused)
    check(before == dict((p, a.data.md5) for p, a in world.items() if a.data) and saved == [], "nothing was touched")
    more = run("one_more_bone")
    check(more["ok"] and "gets new bones: finger_r" in " ".join(more["notes"]) and "finger_r" in body.skeleton.bones and "SK_Man" in more["renewed"] and man + "SK_Man_Skeleton" in saved, more)

    # What somebody changed in Unreal stays: a material put on a slot, and a colour.
    run("first")
    smooth = run("smoother")
    check(smooth["ok"] and skin.values["Roughness"] == 0.5 and smooth["renewed"] == ["MI_Man"], smooth)
    skin.values["Color"] = fake.LinearColor(1., 0., 0.)
    kept = run("first", all=True)
    check(kept["ok"] and skin.values["Color"].g == 0. and kept["kept"] == ["MI_Man, which was changed in Unreal"], kept)
    twin = run("twin")
    check(twin["ok"] and world[man + "MI_Man_Twin"].values["Roughness"] == 0.3 and skin.values["Roughness"] == 0.5 and "A_Twin_Take" in twin["new"], twin)
    own = body.materials[0].material_interface = keep("/Game/Own/M_Wax", Material())
    check(run("second", all=True)["ok"] and body.materials[0].material_interface is own, "a material of the person's")

    # Something lets go: it is said first, and nothing is saved.
    def let_go(came):
        actors[0].component.mesh = None
    state["after"] = let_go
    broken = run("first", all=True)
    check(list(broken)[0] == "lost" and broken["lost"] == ["Penitent in the open level no longer shows /Game/Man/SK_Man: it stands empty"] and not broken["ok"] and saved == [] and man + "SK_Man" in broken["not_saved"], broken)
    state["after"] = None
    # The night before: he was gone already when the import began.
    empty = run("first")
    check("Penitent" in empty["empty_before"][0] and "lost" not in empty, empty)
    actors[0].component.mesh = body

    # A movement that is not the file's is found by where the bones are.
    def mixed(came):
        for a in came:
            if a is take:
                a.keys = {"hand_r": [(0., (-.5, .2, .1)), (2., (-.5, .9, .1))]}
    state["after"] = mixed
    wrong = run("first", all=True)
    check("A_Man_Take: at 2.00 s hand_r is 30.0 cm from where the file has it" in wrong["wrong"][0] and saved == [], wrong)
    state["after"] = None
    # Deleted, while a map still names it.
    gone = world.pop(man + "SK_Man")
    back = run("first")
    check("/Game/Man/SK_Man was missing and /Game/Maps/Hall, /Game/Maps/Town still referred to it: it is back" in " ".join(back["notes"]), back)

    # A character brought by the engine's own way: its names stay, and the one clip keeps its asset when there are two.
    plan = json.load(open(os.path.join(STEPS, "alone", "plan.json")))
    for own, source in plan["step"]:
        shutil.copyfile(own, source)
    interchange("/Game/Alone", plan["step"][0][1], True, True, [InterchangeGenericAssetsPipeline()])
    # Into folders by kind, as the settings of a new project have it.
    for path in [p for p in world if p.startswith("/Game/Alone/")]:
        asset = world.pop(path)
        folder = {"Material": "Materials", "Texture2D": "Textures"}.get(type(asset).__name__, "SkeletalMeshes")
        keep("/Game/Alone/SK_Man/%s/%s" % (folder, asset.get_name()), asset)
        asset.data.node.sub = "SK_Man/" + folder
    apart = "/Game/Alone/SK_Man/SkeletalMeshes/"
    alone, painted = world[apart + "SK_Man_Anim"], world["/Game/Alone/SK_Man/Materials/M_Man"]
    world[apart + "SK_Man"].materials[0].material_interface = painted
    two = run("no_more_alone")
    check(two["ok"] and top(alone) == 0.4 and top(world[apart + "A_Man_About"]) == 0.2 and apart + "SK_ManTake" not in world and "/Game/Alone/T_Man_BC" not in world and world[apart + "SK_Man"].materials[0].material_interface is painted, two)

    # A prop whose material the file only names gets the project's, and its collision.
    oak = keep("/Game/Wood/M_Oak", Material())
    door = run("door")
    check(door["ok"] and world["/Game/Props/SM_Door"].static_materials[0].material_interface is oak and door["checked"]["SM_Door"]["collision"] == 1 and "gets /Game/Wood/M_Oak" in door["notes"][0], door)
    wider = run("wider_door")
    check(wider["ok"] and wider["renewed"] == ["SM_Door"] and wider["checked"]["SM_Door"]["size_cm"] == [120., 60., 240.], wider)
    gate = run("gate")
    check(gate["ok"] and world["/Game/Props/SM_Gate"].lods == 3 and run("wider_gate")["ok"], gate)
    check(world["/Game/Props/SM_Gate"].screens == [1.0, 0.5, 0.25], "a far version is for far off, not for three quarters of the screen")
    # Fur as strips: no Nanite, which makes leaves of them; a third of them throws the shadow at every LOD, and the others look as they do.
    pup = run("pup")
    dog = world["/Game/Pup/SM_Pup"]
    check(pup["ok"] and not dog.nanite_settings.enabled and dog.throws == {(0, 2): False, (1, 2): False, (2, 2): False} and pup["checked"]["SM_Pup"]["fur_shadow"] == "a third of its strips throws it" and "notes" not in pup, pup)
    check([one.material_interface for one in dog.static_materials][1:] == [world["/Game/Pup/MI_Fur"]] * 2 and "/Game/Pup/MI_Fur_NoShadow" not in world, [str(one.material_interface) for one in dog.static_materials])
    check("between" not in dog.data.file and dog.data.file.endswith("art/SM_Pup.glb"), dog.data.file)
    alone = run("pup_alone")
    check(alone["ok"] and not world["/Game/PupAlone/SM_Pup"].nanite_settings.enabled and "write(far=" in " ".join(alone["notes"]), alone)
    grip = world["/Game/Props/SM_Gate"].find_socket("Grip")
    turn = grip.relative_rotation.quaternion()
    check(near([turn.x, turn.y, turn.z, abs(turn.w), grip.relative_scale.x], [0, 0, 0, 1, 1]), "what hangs on a socket is neither turned nor mirrored")
    # What is more than a surface gets a parent that is shaded so, its numbers, and no Nanite where it is seen through.
    lamp = run("lamp")
    ours, short = lambda slot: world["/Game/Lamp/MI_" + slot], lambda path: path.rsplit("/", 1)[-1]
    check(lamp["ok"] and "wrong" not in lamp and [short(ours(slot).parent.path) for slot in ("Veil", "Glass", "Wax", "Lacquer", "Velvet", "Leaf", "Ember", "Hair")] == ["M_Art_Sheer", "M_Art_Glass", "M_Art_Skin", "M_Art_Coat", "M_Art_Cloth", "M_Art_Leaf", "M_Art", "M_Art_Hair"], lamp)
    # One picture for many: what of each is which colour is in its points, and plain ones stay as they are.
    crowd = ours("Crowd").parent
    dyes = lambda m: [e for e in m.nodes if e.cls.name == "MaterialExpressionVertexColor"]
    check(short(crowd.path) == "M_Art_Dyed" and len(dyes(crowd)) == 1 and not dyes(world["/Game/Relay/M_Art"]), "a crowd's one picture is dyed by its points")
    veil, pane = world["/Game/Relay/M_Art_Sheer"], world["/Game/Relay/M_Art_Glass"]
    check((veil.blend_mode, veil.translucency_lighting_mode, veil.two_sided, pane.shading_model) == ("BLEND_TRANSLUCENT", "TLM_SURFACE_PER_PIXEL_LIGHTING", True, "MSM_THIN_TRANSLUCENT") and "MP_REFRACTION" in pane.pins and "MP_SUBSURFACE_COLOR" in veil.pins, "how the light is worked out")
    # Glass keeps what it mirrors after the lens and bends by its own thickness; cloth has its shine, which the engine's cloth model has not.
    check((pane.translucency_pass, veil.translucency_pass, pane.refraction_method, world["/Game/Relay/M_Art_Cloth"].shading_model) == ("MTP_AFTER_DOF", "MTP_BEFORE_DOF", "RM_2D_OFFSET", "MSM_DEFAULT_LIT") and sorted(pane.pins["MP_REFRACTION"][0].fed) == ["Behind", "IOR", "Round", "Thick"], "a glass's own way")
    check(ours("Ember").values["Emissive"].r == 6.0 and ours("Veil").values["Color"].a == 0.38 and ours("Glass").values["IOR"] == 1.33 and ours("Glass").values["Tint"].g < 1.0 and ours("Glass").values["Thick"] > 1.0 and [ours("Leaf").values[k] for k in ("Through", "Front")] == [0.5, 1.0] and ours("Lacquer").values["CoatRoughness"] == 0.03, "the numbers")
    # Of hair the normal is which way it runs, tipped by which hair it is; wet, it shines more and lets less through.
    hair, runs = world["/Game/Relay/M_Art_Hair"], None
    runs = hair.pins["MP_NORMAL"][0] if version >= 9 else hair.pins["MP_MATERIAL_ATTRIBUTES"][0].fed["Normal"]
    check((hair.shading_model, hair.two_sided, hair.dither_opacity_mask, sorted(runs.fed)) == ("MSM_HAIR", True, True, ["A", "B"]) and near([ours("Hair").values[k] for k in ("Shine", "Through", "Apart", "Cut")], [0.29, 0.35, 5.0, 0.36]), "hair is shaded as hair: %s" % ours("Hair").values)
    check(hair.pins["MP_OPACITY_MASK"][0].cls.name == "MaterialExpressionShadowReplace" and sorted(hair.pins["MP_OPACITY_MASK"][0].fed) == ["Default", "Shadow"], "hair throws less shadow than a board")
    # 5.8 has no name for the pins of a coat: there they go in with all the others, as one bundle.
    coat = world["/Game/Relay/M_Art_Coat"].pins
    bundle = coat.get("MP_MATERIAL_ATTRIBUTES", (None,))[0]
    check("MP_CUSTOM_DATA1" in coat if version >= 9 else sorted(bundle.fed) == ["AmbientOcclusion", "BaseColor", "ClearCoat", "ClearCoatRoughness", "EmissiveColor", "Metallic", "Normal", "Opacity", "OpacityMask", "Roughness"], "a coat's own pins: %s" % sorted(coat))
    wax = ours("Wax")
    check(wax.override_subsurface_profile and wax.subsurface_profile is world["/Game/Lamp/SSP_Wax"] and near([wax.subsurface_profile.settings.mean_free_path_distance, wax.subsurface_profile.settings.world_unit_scale], [1.119, 0.1]), "how far light wanders in it: %s" % wax.subsurface_profile.settings.__dict__)
    check(world["/Game/Lamp/SM_Lamp"].nanite_settings.enabled is False and "new" not in run("lamp") and saved == [], "and again changes nothing")
    # A glass whose dust is painted: how clear it is comes from the red of its picture, which the plain one is told not to ask.
    jar = run("jar")
    dusty = world["/Game/Jar/MI_M_Jar" if "/Game/Jar/MI_M_Jar" in world else "/Game/Jar/MI_Jar"]
    check(jar["ok"] and "wrong" not in jar and dusty.values["UseClearMap"] == 1.0 and "ClearMap" in dusty.values and "UseClearMap" not in ours("Glass").values, "painted clearness: %s %s" % (jar, dusty.values))
    check([(t.srgb, t.compression_settings) for t in [dusty.values["ClearMap"]]] == [(False, "TC_MASKS")], "its picture is numbers, no colour: %s" % vars(dusty.values["ClearMap"]))
    # Eyes: the ball under the clear skin mirrors by where that lies, and the skin itself hides nothing of it.
    eyes = run("eyes")
    ball, film = world["/Game/Relay/M_Art_Eye"], world["/Game/Relay/M_Art_Cornea"]
    check(eyes["ok"] and "wrong" not in eyes and world["/Game/Eyes/MI_Ball"].parent is ball and world["/Game/Eyes/MI_Skin"].parent is film, eyes)
    check((ball.shading_model, ball.blend_mode, ball.tangent_space_normal, film.blend_mode, film.translucency_lighting_mode) == ("MSM_EYE", "BLEND_OPAQUE", False, "BLEND_ADDITIVE", "TLM_SURFACE_PER_PIXEL_LIGHTING"), "how they are shaded: %s" % [ball.shading_model, film.blend_mode])
    over = next(n for n in ball.nodes if getattr(n, "description", "") == "The clear skin over it")
    check(ball.pins["MP_NORMAL"][0].fed["B"] is over and sorted(over.fed) == sorted(pin.input_name for pin in over.inputs), sorted(over.fed))
    check(getattr(film.pins["MP_SPECULAR"][0], "parameter_name", "") == "Specular" and sorted(film.pins["MP_AMBIENT_OCCLUSION"][0].fed) == ["Backed", "Behind", "Here"], "the film mirrors lamps everywhere, and the room where nothing does for it")
    measured = world["/Game/Eyes/MI_Ball"].values
    check(near([measured["Ball1"].a, measured["Dome1"].a, measured["Dome1"].g], [1.21, 0.78, 0.56]) and world["/Game/Eyes/MI_Skin"].values["Backed"] > 0.4, measured)
    os.makedirs(os.path.join(STEPS, "hlsl"), exist_ok=True)
    with open(os.path.join(STEPS, "hlsl", "eye.json"), "w") as out:
        json.dump({"code": over.code, "gives": 3, "inputs": dict(dict.fromkeys(over.fed, 4), At=3, UV=2, IOR=1, Covers=1), "more": [["Lies", 1], ["Front", 1], ["Bend", 2]]}, out)
    check("new" not in run("eyes") and saved == [], "and again changes nothing")
    # A parent of an older make is drawn anew where it stands; one that somebody changed, or that does not say, stays.
    drawn = lambda way: tags["/Game/Relay/M_Art_" + way]["RelayDrawn"].split(" ")
    tags[pane.path]["RelayDrawn"], tags[veil.path]["RelayDrawn"] = "1 " + drawn("Glass")[1], "1 of another drawing"
    del tags["/Game/Relay/M_Art_Leaf"]["RelayDrawn"]
    was, leaf_was = (dict(veil.pins), len(veil.nodes)), len(world["/Game/Relay/M_Art_Leaf"].nodes)
    older = run("lamp")
    check(older["ok"] and older["renewed"] == ["M_Art_Glass"] and drawn("Glass")[0] == "4" and world[pane.path] is pane and ours("Glass").parent is pane and "MP_REFRACTION" in pane.pins and saved == [pane.path], older)
    check((dict(veil.pins), len(veil.nodes)) == was and len(world["/Game/Relay/M_Art_Leaf"].nodes) == leaf_was and sum("is of an older make" in note for note in older["notes"]) == 2, older)
    # What has a drawn look: a line that no light falls on, a surface without a shine, and light in steps as one material for the whole
    # picture, which whoever changes it keeps; and hard pixels where they are meant.
    toy = run("toy")
    line, flat = world["/Game/Toy/MI_Ink"].parent, world["/Game/Toy/MI_Toy"].parent
    check(toy["ok"] and "wrong" not in toy and (short(line.path), line.shading_model, "MP_EMISSIVE_COLOR" in line.pins) == ("M_Art_Ink", "MSM_UNLIT", True), toy)
    check(short(flat.path) == "M_Art_Toon" and flat.shading_model == "MSM_DEFAULT_LIT" and flat.pins["MP_SPECULAR"][0].default_value == 0.0, [flat.path, flat.pins])
    steps = world["/Game/Relay/M_Art_Steps"]
    laid = steps.pins["MP_EMISSIVE_COLOR"][0]
    check((steps.material_domain, steps.blendable_location, sorted(laid.fed)) == ("MD_POST_PROCESS", "BL_SCENE_COLOR_AFTER_DOF", ["Base", "Dark", "Full", "Seen", "Shine", "Steps"]) and laid.fed["Steps"].default_value == 3.0, laid.__dict__)
    check([i.input_name for i in laid.inputs] == ["Seen", "Base", "Shine", "Steps", "Full", "Dark"] and any("M_Art_Steps" in n for n in toy["notes"]), toy)
    check([world[k].filter for k in world if k.startswith("/Game/Toy/T_")] == ["TF_NEAREST"] * 3, "an old console's pixels are squares: %s" % [k for k in world if "Toy" in k])
    laid.fed["Steps"].default_value = 5.0
    again = run("toy")
    check(again["ok"] and "new" not in again and saved == [] and world["/Game/Relay/M_Art_Steps"] is steps and laid.fed["Steps"].default_value == 5.0, again)
    # The last millimetre. Without relay-art it says so and all else comes in; with it the tiles come once a project, the
    # parent is drawn anew with them behind a switch, and the thing that has the picture turns it on.
    with_tiles = json.load(open(os.path.join(STEPS, "chest", "plan.json")))["grain"]
    chest = run("chest", grain={"why": "relay-art is not installed"})
    wood, mine = world["/Game/Chest/MI_Chest"], world["/Game/Chest/T_Chest_Grain"]
    check(builds[id(mine)] == 1 and max(builds.values()) == 1, "a texture is built once for all that is set on it: %s" % builds)
    plain = world[wood.parent.path]
    drawn = lambda: tags[plain.path]["RelayDrawn"].split(" ")[0]
    check(chest["ok"] and "relay-art is not installed" in chest["notes"] and not wood.values.get("Grain", False) and short(plain.path) == "M_Art" and drawn() == "2", [chest, tags[plain.path]])
    chest = run("chest")
    tiles = world.get("/Game/Relay/T_ArtGrain")
    check(chest["ok"] and "wrong" not in chest and tiles is not None and type(tiles).__name__ == "Texture2DArray" and not tiles.srgb and tiles.compression_settings == "TC_BC7" and tiles.never_stream, chest)
    check(wood.values["Grain"] is True and wood.values["GrainMap"] is mine and (wood.values["GrainMetres"], wood.values["GrainStrength"]) == (0.75, 1.5), wood.values)
    check((mine.srgb, mine.compression_settings, mine.mip_gen_settings, mine.never_stream) == (False, "TC_VECTOR_DISPLACEMENTMAP", "TMGS_NO_MIPMAPS", True), "the picture that says which tile lies where is numbers: %s" % mine.__dict__)
    check(drawn() == "2g1.2" and [n.cls.name for n in plain.nodes].count("MaterialExpressionStaticSwitchParameter") == 5, [tags[plain.path], [n.cls.name for n in plain.nodes]])
    # The code that lays them is compiled by hlsl.py, which the test runs after this.
    fine = next(n for n in plain.nodes if getattr(n, "description", "") == "Fine tiles")
    shapes = dict(UV=2, UV2=2, DX1=2, DY1=2, DX2=2, DY2=2, Map="picture", Tiles="array", Own1="picture", Own2="picture", OwnSize=4, Metres=1, Strength=1, Second=1, Rests=1)
    named = [pin.input_name for pin in fine.inputs]
    check(named == list(shapes), named)
    os.makedirs(os.path.join(STEPS, "hlsl"), exist_ok=True)
    with open(os.path.join(STEPS, "hlsl", "fine.json"), "w") as out:
        json.dump({"code": fine.code, "gives": 4, "inputs": shapes, "more": [["Spread", 1]]}, out)
    check("new" not in run("chest") and saved == [] and not builds, "and again changes nothing")
    # Newer tiles take the older ones' place; and those that are in the game stay in use where relay-art is gone.
    newer_tiles = run("chest", grain=dict(with_tiles, library=2))
    check(newer_tiles["ok"] and "T_ArtGrain" in newer_tiles["renewed"] and tags["/Game/Relay/T_ArtGrain"]["RelayGrain"] == "2" and drawn() == "2g2.2", newer_tiles)
    gone = run("chest", grain={"why": "relay-art is not installed"})
    check(gone["ok"] and saved == [] and wood.values["Grain"] is True and drawn() == "2g2.2" and "relay-art is not installed" not in gone.get("notes", []), gone)
    # Tiles that somebody deleted are made again, and the parent that stood on them is drawn anew: without them it does not compile.
    del world["/Game/Relay/T_ArtGrain"], tags["/Game/Relay/T_ArtGrain"]
    back = run("chest", grain=dict(with_tiles, library=2))
    check(back["ok"] and "T_ArtGrain" in back["new"] and "M_Art" in back.get("renewed", []) and drawn() == "2g2.2", back)
    check("new" not in run("chest", grain=dict(with_tiles, library=2)) and saved == [], "and only once")
    # Without its parent an instance is made anew; a profile that somebody turned keeps what they gave it.
    wax.parent, wax.subsurface_profile.settings.mean_free_path_distance = None, 3.0
    alone = run("lamp")
    check(alone["renewed"] == ["MI_Wax"] and short(wax.parent.path) == "M_Art_Skin" and wax.subsurface_profile.settings.mean_free_path_distance == 3.0 and "SSP_Wax" in " ".join(alone["kept"]), alone)
    # Light goes under the skin of a set and not under the clothes in it: the tile that is skin says where.
    run("lamp", grain=dict(with_tiles, library=2))
    under = wax.parent.pins.get("MP_OPACITY", (None, ""))[0]
    check(under is not None and [getattr(n, "parameter_name", None) for n in wax.parent.nodes].count("SkinTile") == 1, [tags[wax.parent.path], sorted(wax.parent.pins)])
    # A veil that is said to be glass later, and one that is only a colour again.
    other = run("other_lamp")
    check(other["ok"] and short(ours("Veil").parent.path) == "M_Art_Glass" and short(ours("Glass").parent.path) == "M_Art", other)
    robe = run("robe")
    told = [a.told for path, a in world.items() if path.endswith("A_Robe_Take")]
    check(told and told[0]["Relay"] == [("foot_l", 0.4)] and [much for t, much in told[0]["hit"] if 0.5 <= t <= 0.6] == [1.0, 1.0] and told[0]["hit"][0] == (0.0, 0.0), told)
    check(robe["ok"] and robe["checked"]["SK_Robe"]["faces"] == robe["checked"]["A_Robe_Take"]["faces"] == 2 and robe["checked"]["SK_Robe"]["bones"] == 64 and run("other_robe")["ok"], robe)

    def still(came):
        for a in came:
            if isinstance(a, AnimSequence):
                a.curves = {"blink": 1.0}
    state["after"] = still
    check("the face shape fold_01 is not moved at 2.00 s and 1.00 in the file" in " ".join(run("robe", all=True)["wrong"]), "a clip that moves no cloth")
    state["after"] = None
    world["/Game/Props/SM_Door"].data = None
    taken = run("door")
    check("is there already and was not made from SM_Door.glb" in taken["failed"][0] and saved == [], taken)
    check(state["windows"] == 0, "no window opens in 5.8 either")

    # A parent of the project's, by the names it has for things; the next import leaves it that one.
    begin(version)
    stone = keep("/Game/Wood/M_Stone", Material())
    run("first", into="/Game/Two", material="/Game/Wood/M_Stone")
    two_skin = world["/Game/Two/MI_Man"]
    check(two_skin.parent is stone and two_skin.values["Albedo Texture"] is world["/Game/Two/T_Man_BC"] and "Roughness Amount" in two_skin.values and run("smoother", into="/Game/Two", material=None)["ok"] and two_skin.parent is stone and two_skin.values["Roughness Amount"] == 0.5, "the project's parent")

    # Pictures and materials that are called the same in several files: each model shows its own, whoever came first.
    begin(version)
    def red(name):
        """What the skin of a model shows: which picture's bytes, how rough, and where they are."""
        skin = world["/Game/Skins/SK_" + name].materials[0].material_interface
        return skin.values["BaseColorMap"].pixels, skin.values["Roughness"], short(skin.path), short(skin.values["BaseColorMap"].path)
    short = lambda path: path.rsplit("/", 1)[1]
    hero = run("skin_hero")
    a = red("Hero")
    check(hero["ok"] and a[2:] == ("MI_Skin", "T_Man_BC"), hero)
    hag = run("skin_hag")
    b = red("Hag")
    check(hag["ok"] and a == red("Hero") and b[0] != a[0] and b[2:] == ("MI_Skin_Hag", "T_Man_Hag_BC") and "comes as T_Man_Hag_BC" in " ".join(hag["notes"]), hag)
    for again in ("skin_hero", "skin_hag"):
        same = run(again)
        check(same["ok"] and saved == [] and "new" not in same and "renewed" not in same and (a, b) == (red("Hero"), red("Hag")), same)
    new = run("skin_new_hag")
    check(new["ok"] and new["renewed"] == ["T_Man_Hag_BC"] and red("Hero") == a and red("Hag")[0] != b[0] and red("Hag")[1:] == b[1:], new)
    kit = run("skin_kit")
    check(kit["ok"] and red("Ogre") == red("Troll") == a and [n for n in kit["new"] if n.startswith(("T_", "MI_"))] == [], "what is alike to the last pixel is shared")
    new = run("skin_new_hero")
    check(new["ok"] and red("Hero")[0] not in (a[0], b[0]) and red("Hero")[3] == "T_Man_Hero_BC" and red("Ogre") == red("Troll") == a, new)
    new = run("skin_new_kit")
    check(new["ok"] and red("Ogre") == red("Troll") and red("Ogre")[0] != a[0] and red("Ogre")[1:] == (0.4, "MI_Skin", "T_Man_BC") and "T_Man_BC" in new["renewed"] and not [n for n in new.get("new", [])], new)
    check("new" not in run("skin_new_kit") and saved == [], "and again changes nothing")
    begin(version)
    both = run("skin_both")
    check(both["ok"] and red("Hero")[0] == a[0] and red("Hag")[0] == b[0], both)
    # One of the person's own under that name stays, and is not worn by who did not bring it.
    begin(version)
    keep("/Game/Skins/T_Man_BC", Texture2D()).pixels = "mine"
    own = run("skin_hero")
    check(own["ok"] and red("Hero")[0] == a[0] and world["/Game/Skins/T_Man_BC"].pixels == "mine", own)

# A figure's ragdoll, as its export says it, in the mesh's physics asset. An engine that has no way for it says so.
begin(8)
old = run("doll")
check(old["ok"] and "keeps the bodies the engine guessed" in " ".join(old["notes"]) and len(world["/Game/Doll/SK_Doll_PhysicsAsset"].bodies) == 2, old)
begin(9)
doll = run("doll")
flesh, by = world["/Game/Doll/SK_Doll_PhysicsAsset"], SUBSYSTEMS["bodies"]
xyz = lambda v: (v.x, v.y, v.z)
check(doll["ok"] and doll["checked"]["SK_Doll_PhysicsAsset"] == {"bodies": 3, "joints": 2, "kg": 39.0}, doll)
box, spine = by.get_box_properties(flesh, 0, 0), by.get_capsule_properties(flesh, by.find_body_index(flesh, "spine_01"), 0)
# Y is the other way in Unreal; the box has whole sides, the capsule its straight part.
check(near(xyz(box[0]), (0, -2, 5)) and near(box[2:], (30, 20, 24)) and near(xyz(spine[0]), (0, -3.5, 25)) and near(spine[2:], (11, 30.41)), "shapes: %s" % [xyz(box[0]), xyz(spine[0]), spine[2:]])
check(sorted((j.bone, j.on, j.live["motion"], tuple(round(x, 2) for x in j.live["limits"]), tuple(j.live["soft"])) for j in flesh.joints) == [("hand_r", "spine_01", ("ACM_LIMITED",) * 3, (3.0, 74.0, 10.0), (False, False)), ("spine_01", "pelvis", ("ACM_LIMITED",) * 3, (22.0, 27.5, 28.0), (False, False))], "joints")
check(flesh.off == {frozenset(("pelvis", "spine_01")), frozenset(("spine_01", "hand_r")), frozenset(("pelvis", "hand_r"))}, "what passes through what: %s" % flesh.off)
newer.reload(flesh)
again = run("doll")
check(again["ok"] and "renewed" not in again and "kept" not in again and saved == [], again)
# What a person changed stays until the figure's own changes there; what the figure has no more goes, and nothing else.
by.set_body_mass_override(flesh, 0, 33.0)
flesh.bodies[1].inertia = (1.5, 1.5, 1.5)
by.set_constraint_angular_limits(flesh, [j.bone for j in flesh.joints].index("hand_r"), 9.0, 9.0, 9.0)
flesh.bodies.append(newer.Body("root"))
kept = run("doll")
check(kept["ok"] and kept["kept"] == ["SK_Doll_PhysicsAsset: hand_r's joint, pelvis, changed in Unreal. all: true puts the figure's own back"] and saved == [], kept)
heavier = run("heavier_doll")
check(heavier["ok"] and "SK_Doll_PhysicsAsset" in heavier["renewed"] and [b.kg for b in flesh.bodies] == [33.0, 25.0, 1.0, 0.0] and [b.inertia[0] for b in flesh.bodies] == [3.0, 1.5, 3.0, 1.0] and "pelvis" in heavier["kept"][0] and saved == ["/Game/Doll/SK_Doll_PhysicsAsset"], heavier)
check("kept" in run("heavier_doll") and by.get_body_mass_override(flesh, 0) == 33.0, "and is still a person's the time after")
check(run("armless_doll")["ok"] and by.get_all_body_names(flesh) == ["pelvis", "spine_01", "root"] and len(flesh.joints) == 1, "a body the figure has no more")
check(run("doll", all=True)["ok"] and by.get_body_mass_override(flesh, 0) == 20.0 and "hand_r" in by.get_all_body_names(flesh) and "kept" not in run("doll"), "all of the figure's own again")
# One that was there before the tool did this, or is another figure's, is not touched.
tags[flesh.path].pop("RelayBodies")
flesh.bodies[0].kg = 1.0
check("all: true puts the figure's own bodies" in " ".join(run("doll")["notes"]) and flesh.bodies[0].kg == 1.0 and run("doll", all=True)["ok"] and flesh.bodies[0].kg == 20.0, "one of before")

# Land: into the level only when it is asked for, value for value, and a person's own sculpting stays.
begin(9)
field = run("field", landscape=None)
check(field["ok"] and "landscape: true makes it one" in " ".join(field["notes"]) and field["new"] == ["SM_Field", "M_Art", "MI_Oak"] and SUBSYSTEMS["land"].get_landscapes() == [], field)
field = run("field")
(ground,), says = SUBSYSTEMS["land"].get_landscapes(), lambda a: [a.get(k) for k in ("new", "renewed", "unchanged", "kept", "failed")]
check(field["ok"] and field["checked"]["Field"] == {"points": 64, "size_m": [63.0, 63.0], "high_m": 20.0, "as_the_file": ["Flow", "Height", "Rock"]} and (ground.label, xyz(ground.at), xyz(ground.scale)) == ("Field", (-3150., -3150., 1000.), (100., 100., 3.90625)), field)
check(sorted(field["new"]) == ["Flow_LayerInfo", "M_ArtLand", "Rock_LayerInfo", "the Landscape Field"] and [world["/Game/Field/%s_LayerInfo" % n].how for n in ("Flow", "Rock")] == ["NONE", "FINAL_WEIGHT_BLENDING"], field)
check("the Landscape Field" in run("field")["unchanged"], "the same again changes nothing")
ground.at = newer.Vector(500, 0, 1000)
higher = run("other_field")
check(higher["ok"] and "the Landscape Field" in higher["renewed"] and (xyz(ground.at), round(ground.scale.z, 4)) == ((500., 0., 1500.), 5.8594), higher)
ground.values[None] = b"\0" * 8192
kept = run("field")
check(kept["ok"] and "Field: its heights, sculpted" in kept["kept"][0] and ground.values[None] == b"\0" * 8192 and kept["checked"]["Field"]["as_the_file"] == ["Flow", "Rock"], kept)
check(run("field", all=True)["ok"] and ground.values[None] != b"\0" * 8192 and "kept" not in run("field"), "and goes when all is asked for")
check("Give the recipe's world.terrain() a name=" in run("field", lands=[])["failed"][0], "asked for, and none there")
ground.points = 127
other = run("field")
check(not other["ok"] and "127 points a side and the file 64" in other["failed"][0] and run("field", all=True)["ok"] and SUBSYSTEMS["land"].get_landscapes() != [ground], other)
begin(8)
check("no way for a script to make a Landscape" in run("field")["failed"][0], "nor has 5.8 for this")

# The engine's own way back in, as a script does it without the tool: what it is for.
begin(9)
run("first")
plan = json.load(open(os.path.join(STEPS, "second", "plan.json")))
for own, source in plan["step"]:
    shutil.copyfile(own, source)
take = world["/Game/Man/A_Man_Take"]
MANAGER.reimport_asset(take, Obj(is_automated=True, replace_existing=True, override_pipelines=take.data.get_pipelines()))
check(top(take) == 0.1, "reimport_asset alone puts Hold, the second clip now, into Take, the second then")

# A whole place: its materials, and itself in a level.
place_59.look(globals())

# ue_model with `art`: the files of an Art recipe in the game, whole, and again after each change with
# nothing in a level, a sequence or a Blueprint losing hold of them. unreal_art.rs says what the files hold.
#
# Three things of Interchange (the same in UE 5.8.2 and 5.9.0) shape this:
# - an import over an asset of the file's name becomes a reimport of that asset alone. With
#   replace_existing off it does not, and brings what is not there yet;
# - a reimport finds its part of the file by its place in a list, or by its name. Clips move up when one
#   is put before them, and then two parts fit;
# - so a pipeline of ours runs last and leaves only the wanted part switched on. It is a Python class,
#   which no asset can hold, so it is taken out of the import data afterwards.
import hashlib, os, re, time

started = time.time()
if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor():
    raise RuntimeError("the game is being played in the editor, and nothing can be imported then. Stop it first")
lib = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
edit = unreal.MaterialEditingLibrary
registry = unreal.AssetRegistryHelpers.get_asset_registry()
if registry.is_loading_assets():
    registry.wait_for_completion()
manager = unreal.InterchangeManager.get_interchange_manager_scripted()


def just_saved(minutes=15):
    """The registry reads what was saved between two frames of the editor, so of a map saved a moment ago
    it does not know yet what stands in it."""
    out, content = [], unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())
    for folder, _, names in os.walk(content):
        for name in names:
            if name.endswith((".uasset", ".umap")):
                path = os.path.join(folder, name)
                if os.stat(path).st_mtime > started - minutes * 60:
                    out.append(path)
    if out:
        registry.scan_modified_asset_files(out)


just_saved()
into = ARGS["into"].rstrip("/")
PARENT = "/Game/Relay/M_Art"
KINDS = ("StaticMesh", "SkeletalMesh", "Skeleton", "AnimSequence", "PhysicsAsset", "Texture2D", "TextureCube", "Material", "MaterialInstanceConstant")
answer = dict((name, []) for name in ("lost", "empty_before", "wrong", "failed", "new", "renewed", "unchanged", "gone_from_file", "kept", "notes"))
touched = {}   # package -> asset: what this call changed, and nothing else is saved
unsure = set()  # packages a check found something wrong with


def package(asset):
    return asset.get_path_name().split(".")[0]


def short(path):
    return str(path).split(".")[0].rsplit("/", 1)[-1]


def kind(asset):
    return asset.get_class().get_name() if asset else None


def tag(asset, key, value=None):
    if value is None:
        return str(lib.get_metadata_tag(asset, key) or "")
    lib.set_metadata_tag(asset, key, value)


def touch(asset):
    touched[package(asset)] = asset


def say(where, text):
    if text not in answer[where]:
        answer[where].append(text)


def wrong(asset, text):
    unsure.add(package(asset))
    say("wrong", "%s: %s" % (short(package(asset)), text))


def sources(data):
    """The files an asset says it was made from: [(name of the file, MD5)]."""
    try:
        return [(str(one.get("RelativeFilename", "")).replace("\\", "/"), str(one.get("FileMD5", "")).lower()) for one in json.loads(data.get_tag_value("AssetImportData") or "[]")]
    except Exception:
        return []


def first_file(asset):
    data = manager.get_asset_import_data(asset)
    return os.path.normpath(unreal.Paths.convert_relative_path_to_full(str(data.script_get_first_filename()))) if data else None


def entry(path):
    found = registry.get_assets_by_package_name(str(path).split(".")[0])
    return found[0] if found else None


def everything():
    """Every asset of the game as it was when this began. Asked once: a recipe may be fifty files."""
    if not hasattr(everything, "all"):
        roots = set(["/Game", "/" + into.split("/")[1]])
        everything.all = [data for root in sorted(roots) for data in registry.get_assets_by_path(root, recursive=True) or [] if class_name(data) in KINDS]
        everything.of = {}
        for data in everything.all:
            for name, _ in sources(data):
                everything.of.setdefault(os.path.basename(name).lower(), []).append(data)
    return everything


def made_from(file, names):
    """What of the game was made from this file: in the folder asked for, or wherever it was moved to."""
    out = {}
    for data in everything().of.get(os.path.basename(file).lower(), []):
        path = str(data.package_name)
        # Elsewhere there may be another character's, from another file that is called the same.
        if path.rsplit("/", 1)[0] == into or (short(path) in names or tag(load(path), "RelayPicture") in names) and first_file(load(path)) == os.path.normpath(file):
            out[path] = data
    # Two copies in two folders: the one asked for.
    here = set(short(path) for path in out if path.rsplit("/", 1)[0] == into)
    return dict((path, data) for path, data in out.items() if path.rsplit("/", 1)[0] == into or short(path) not in here)


# ---- which part of a file goes where

class Want(object):
    """What the pipeline below leaves switched on. `one`: the part `label` of class `kind`, into the asset
    `name`. Otherwise everything that is not in the game yet, clips under the names of `names`; what is there
    already under another name or in another folder is in `there`."""
    def __init__(self, folder, one=None, names=None, there=None):
        self.folder, self.one, self.names, self.there = folder, one, names or {}, there or {}
        self.ran, self.took, self.error = False, [], None


def sieve(container, want):
    nodes = [container.get_factory_node(uid) for uid in container.get_nodes(unreal.InterchangeFactoryBaseNode)]
    parts = []
    for node in nodes:
        made = node.get_object_class() if node else None
        if made is not None and made.get_name() in KINDS:
            parts.append((node, made.get_name()))

    def labels(node):
        """How the file calls it. The engine puts the file's name before a clip's."""
        out = []
        for uid in node.get_target_node_uids():
            source = container.get_node(uid)
            if source is not None:
                out.append(str(source.get_display_label()))
        return out

    def call(node, name):
        node.set_display_label(name)
        if str(node.get_asset_name()) != name:
            node.set_asset_name(name)

    def hold(node, path):
        """Off, and what needs it finds the asset that is there."""
        node.set_enabled(False)
        # The engine points the skeleton at the one asked for already.
        if node.get_custom_reference_object() is None and asset_exists(path):
            node.set_custom_reference_object(unreal.SoftObjectPath("%s.%s" % (path, short(path))))

    if want.one:
        same = [node for node, made in parts if made == want.one["kind"]]
        fits = [node for node in same if want.one["label"] in labels(node) or str(node.get_asset_name()) == want.one["label"]]
        # A mesh may be called otherwise in the file than its asset; another clip is another movement.
        fits = fits or (same if len(same) == 1 and want.one["kind"] != "AnimSequence" else [])
        for node, made in parts:
            if fits and node == fits[0]:
                call(node, want.one["name"])
                want.took.append(want.one["name"])
            else:
                hold(node, "%s/%s" % (want.folder, node.get_asset_name()))
        return
    for node, made in parts:
        if made == "AnimSequence" or made.startswith("Texture"):
            name = next((want.names[label] for label in labels(node) if label in want.names), None)
            if name:
                call(node, name)
        name = str(node.get_asset_name())
        path = want.there.get(name) or "%s/%s" % (want.folder, name)
        if name in want.there or asset_exists(path):
            hold(node, path)
        elif node.is_enabled():
            want.took.append(name)


state = relay_state()
if not hasattr(state, "ArtSieve"):
    # Once in the life of an editor: a class made again takes the place of the one before it.
    @unreal.uclass()
    class RelayArtSieve(unreal.InterchangePythonPipelineBase):
        @unreal.ufunction(override=True)
        def scripted_execute_pipeline(self, base_node_container, source_datas, content_base_path):
            want = state.want
            want.ran = True
            try:
                state.sieve(base_node_container, want)
            except Exception as error:
                # An import with nothing taken out would put parts into the wrong assets.
                want.error = "%s: %s" % (type(error).__name__, error)
                for uid in base_node_container.get_nodes(unreal.InterchangeFactoryBaseNode):
                    base_node_container.get_factory_node(uid).set_enabled(False)
    state.ArtSieve = RelayArtSieve
state.sieve = sieve


def plain_pipeline(skeleton=None, nanite=True, one=False, worn=False):
    """How a file comes in the first time. The normals are the file's: made anew, as this class does unless
    told, they lose the weighting a recipe gives them. Materials are ours, one parent for all. `one`: a still
    thing and the strips of its hair, two meshes in the file, are one asset. `worn`: its wearer's bodies are what it is pushed by."""
    p = unreal.InterchangeGenericAssetsPipeline()
    for key in ("asset_type_sub_folders", "scene_name_sub_folder"):
        p.set_editor_property(key, False)
    p.set_editor_property("use_source_name_for_asset", True)
    common = p.get_editor_property("common_meshes_properties")
    common.set_editor_property("recompute_normals", False)
    common.set_editor_property("vertex_color_import_option", unreal.InterchangeVertexColorImportOption.IVCIO_REPLACE)
    p.get_editor_property("material_pipeline").set_editor_property("import_materials", False)
    p.get_editor_property("mesh_pipeline").set_editor_property("build_nanite", bool(nanite))
    if worn:
        p.get_editor_property("mesh_pipeline").set_editor_property("create_physics_asset", False)
    if one:
        still = p.get_editor_property("mesh_pipeline")
        try:
            still.set_editor_property("combine_static_meshes_behavior", unreal.InterchangeCombineStaticMeshesBehavior.ALL)
        except AttributeError:  # before 5.9
            still.set_editor_property("combine_static_meshes", True)
    if skeleton is not None:
        p.get_editor_property("common_skeletal_meshes_and_animations_properties").set_editor_property("skeleton", skeleton)
    return p


def stack(pipelines):
    over, ours = unreal.InterchangePipelineStackOverride(), state.ArtSieve()
    for one in pipelines:
        if isinstance(one, unreal.InterchangePythonPipelineAsset):  # the project's own
            over.set_editor_property("override_pipelines", list(over.get_editor_property("override_pipelines")) + [unreal.SoftObjectPath(one.get_path_name())])
        else:
            over.add_pipeline(one)
    over.add_python_pipeline(ours)
    # It keeps their paths alone: held here, none of them is collected before the import reads them.
    state.held = list(pipelines) + [ours]
    return over


def without_ours(asset):
    """Our pipeline out of what the asset keeps for its next reimport, which would miss it in another session.
    The engine keeps a Python one inside an asset of its own (`InterchangeManager.cpp`, OriginalPipelines)."""
    def ours(one):
        if isinstance(one, unreal.InterchangePythonPipelineAsset):
            of = one.get_editor_property("python_class")
            return of is None or "RelayArtSieve" in str(of)
        return isinstance(one, unreal.InterchangePythonPipelineBase)

    data = manager.get_asset_import_data(asset)
    had = list(data.get_pipelines()) if data else []
    stay = [one for one in had if not ours(one)]
    if len(stay) != len(had):
        data.set_pipelines(stay)
    return stay


def renew(path, label, file):
    """One asset from its part of the file, in place. None, or why it did not work."""
    asset = load(path)
    data = manager.get_asset_import_data(asset)
    if data is None:
        return "it was brought by another importer, which this cannot follow"
    pipelines = without_ours(asset) or [plain_pipeline()]
    name = short(path)
    stored = data.get_stored_factory_node(data.get_editor_property("node_unique_id"))
    if stored is not None:
        # The engine takes the part whose label is the one it kept, and compares folders wrongly when there are any.
        if str(stored.get_display_label()) != name:
            stored.set_display_label(name)
        if stored.get_custom_sub_path():
            stored.set_custom_sub_path("")
    was, moved = str(data.script_get_first_filename()), first_file(asset) != os.path.normpath(file) or file in READS
    if moved:
        data.scripted_add_filename(READS.get(file, file), 0, "")
    state.want = want = Want(path.rsplit("/", 1)[0], one={"kind": kind(asset), "label": label, "name": name})
    asked = unreal.ImportAssetParameters()
    asked.set_editor_property("is_automated", True)
    asked.set_editor_property("replace_existing", True)
    asked.set_editor_property("override_pipelines", stack(pipelines).get_editor_property("override_pipelines"))
    came = manager.reimport_asset(asset, asked)
    why = None
    if not want.ran:
        why = "the import never started; ue_log filter Interchange says why"
    elif want.error:
        why = want.error
    elif not want.took:
        why = "the file holds nothing of that name (%s)" % label
    elif not came or not any(one is not None and package(one) == path for one in came):
        why = "the engine did not renew it; ue_log filter Interchange says why"
    if why and moved:
        data.scripted_add_filename(was, 0, "")
    without_ours(asset)
    if why is None:
        made_of(asset, file)
        touch(asset)
    return why


READS = {}      # {a file: the copy of it with its strips parted, which the engine reads in its place and which is gone afterwards}


def made_of(asset, file):
    """An asset names the maker's file, whichever one was read."""
    data = manager.get_asset_import_data(asset) if file in READS else None
    if data is not None:
        data.scripted_add_filename(file, 0, "")


def bring_new(file, folder, pipeline, names=None, there=None):
    """What the file has and the game has not. Returns the assets made."""
    state.want = want = Want(folder, names=names, there=there)
    task = unreal.AssetImportTask()
    for key, value in dict(filename=READS.get(file, file), destination_path=folder, automated=True, replace_existing=False, save=False, options=stack([pipeline])).items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    if not want.ran or want.error:
        raise RuntimeError("%s was not imported: %s" % (os.path.basename(file), want.error or "the import never started; ue_log filter Interchange says why"))
    made = []
    for name in want.took:
        asset = unreal.load_asset("%s/%s" % (folder, name)) if asset_exists("%s/%s" % (folder, name)) else None
        if asset is None:
            say("failed", "%s: the engine did not make it; ue_log filter Interchange says why" % name)
            continue
        without_ours(asset)
        made_of(asset, file)
        touch(asset)
        made.append(asset)
        say("new", name)
    return made


# ---- what holds on to the assets, before and after

def components():
    """Every mesh shown in the open level: what shows it, and which."""
    out = {}
    for actor in actor_subsystem().get_all_level_actors():
        for c in actor.get_components_by_class(unreal.MeshComponent):
            shown, plays = None, None
            if isinstance(c, unreal.StaticMeshComponent):
                shown = c.get_editor_property("static_mesh")
            elif isinstance(c, unreal.SkeletalMeshComponent):
                shown = c.get_skeletal_mesh_asset()
                plays = c.get_editor_property("animation_data").get_editor_property("anim_to_play")
            else:
                continue
            out[c.get_path_name()] = (actor, package(shown) if shown else None, package(plays) if plays else None)
    return out


def sequence_clips(path):
    """The clips a level sequence plays, in order; None where one is missing."""
    out = []
    for binding in unreal.MovieSceneSequenceExtensions.get_bindings(unreal.load_asset(path)):
        for track in unreal.MovieSceneBindingExtensions.get_tracks(binding):
            if isinstance(track, unreal.MovieSceneSkeletalAnimationTrack):
                for section in unreal.MovieSceneTrackExtensions.get_sections(track):
                    clip = section.get_editor_property("params").get_editor_property("animation")
                    out.append(package(clip) if clip else None)
    return out


LINKS = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True,
                                              include_searchable_names=False, include_soft_management_references=False, include_hard_management_references=False)


def referrers(path):
    out = set()
    for one in registry.get_referencers(path, LINKS) or []:
        one = str(one)
        if "/__ExternalActors__/" in one:
            # One file for each actor of a map: /Game/__ExternalActors__/Maps/Town/A/BC/...
            root, rest = one.split("/__ExternalActors__/", 1)
            one = root + "/" + "/".join(rest.split("/")[:-3])
        if not one.startswith("/Script/"):
            out.add(one)
    return out


def dirty_assets():
    return set(p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages())


def beside(hold):
    """The skeletons that got the new bones, and the bodies' physics: changed by the import, and saved with it."""
    now = dirty_assets()
    for asset in list(touched.values()):
        for key in {"SkeletalMesh": ("skeleton", "physics_asset"), "AnimSequence": ("skeleton",)}.get(kind(asset), ()):
            other = asset.get_editor_property(key)
            if other is None or package(other) in touched or package(other) not in now or not package(other).startswith("/Game/"):
                continue  # what is the engine's or a plugin's is never written
            if package(other) in hold.unsaved:
                say("notes", "%s had changes nobody had saved before this import, so it was not saved either: save it yourself" % package(other))
            else:
                touch(other)


class Hold(object):
    """What refers to these assets, asked before anything is touched."""
    def __init__(self, paths):
        self.level, self.map = components(), editor_map_package()
        self.dirty, self.unsaved = dirty_map_packages(), dirty_assets()
        self.by = dict((path, referrers(path)) for path in paths)
        self.kinds = dict((path, class_name(entry(path)) if entry(path) else None) for path in paths)
        self.sequences = {}
        for path in sorted(set(one for by in self.by.values() for one in by)):
            data = entry(path)
            if data is not None and class_name(data) == "LevelSequence" and len(self.sequences) < 40:
                if hasattr(unreal, "MovieSceneSequenceExtensions"):
                    self.sequences[path] = sequence_clips(path)
                else:
                    say("notes", "the plugin SequencerScripting is off, so what %s plays was not read" % path)

    def look(self):
        """What lost its hold, and a line about the rest."""
        ours = set(self.by) | set(touched)
        now, held, empty = components(), 0, []
        for path, (actor, mesh, clip) in self.level.items():
            name = actor.get_actor_label()
            have = now.get(path, (None, None, None))
            for had, has, what in ((mesh, have[1], "shows"), (clip, have[2], "plays")):
                if had in ours and has != had:
                    say("lost", "%s in the open level no longer %s %s%s" % (name, what, had, ": it stands empty" if has is None else ", but %s" % has))
                    unsure.add(had)
            held += mesh in ours or clip in ours
            if mesh is None and isinstance(actor, (unreal.StaticMeshActor, unreal.SkeletalMeshActor)):
                empty.append(name)
        elsewhere = set()
        for path, by in self.by.items():
            data = entry(path)
            # What the file itself made, its materials with it, is no one else's.
            others = set(one for one in by - set(self.by) - {self.map} if one.rsplit("/", 1)[0] != into)
            if self.kinds[path] and (data is None or class_name(data) != self.kinds[path] or unreal.load_asset(path) is None):
                say("lost", "%s is not there any more, and %s refer to it" % (path, ", ".join(sorted(by)) or "nothing known"))
            elif not self.kinds[path] and by and data is not None:
                say("notes", "%s was missing and %s still referred to it: it is back" % (path, ", ".join(sorted(by))))
            elif self.kinds[path]:
                if by - referrers(path):
                    say("lost", "%s no longer refer to %s" % (", ".join(sorted(by - referrers(path))), path))
                elsewhere |= others
        for path, clips in self.sequences.items():
            for at, (had, has) in enumerate(zip(clips, sequence_clips(path))):
                if had is not None and has != had:
                    say("lost", "%s no longer plays %s (its section %d)" % (path, had, at + 1))
                    unsure.add(had)
        if empty:
            say("empty_before", "in the open level these showed no mesh before this import either: %s. If one of them was made of these files, set its mesh again" % ", ".join(sorted(empty)[:20]))
        maps = sorted(one for one in elsewhere if entry(one) is not None and class_name(entry(one)) == "World")
        answer["holds"] = {"in the open level": held, "maps": maps, "sequences": sorted(self.sequences), "others": len(elsewhere) - len(maps) - len(set(self.sequences) & elsewhere)}
        turned = dirty_map_packages() - self.dirty
        if turned:
            # A World Partition level has a file for each actor: a Landscape alone is dozens.
            apart = [one for one in turned if "/__External" in one]
            names = sorted(turned - set(apart)) + (["%d files of actors" % len(apart)] if apart else [])
            say("notes", "%s counts as changed since the import; it was not saved" % ", ".join(names))


# ---- materials and textures

def users(asset):
    """The models a picture or a material of ours is of. Two whose own are alike to the last pixel share one."""
    return json.loads(tag(asset, "RelayFor") or "[]")


def used_by(asset, body, on=True):
    now = users(asset)
    then = sorted(set(now) | {body}) if on else [one for one in now if one != body]
    if then != now:
        tag(asset, "RelayFor", json.dumps(then))
        touch(asset)


def all_change(others, name, body):
    """Whether these other models come in this call too, with a material or a picture of that name that is the same as this
    one's: a kit brought again. Otherwise what they share is not this one's to change."""
    def of(one):
        facts = next((facts for facts in ARGS["models"] if facts["name"] == one), None)
        if facts is None:
            return None
        parts_ = dict((p["name"], p["part"]) for p in facts["pictures"])
        m = next((m for m in facts["materials"] if m["name"] == name), None)
        return [parts_.get(name), m, sorted((p, parts_.get(p)) for p in (m["pictures"].values() if m else ()) if p)]
    return all(of(one) is not None and of(one) == of(body) for one in others)


def own_name(name, body, free):
    """What one model's own is called where the plain name is another's: T_Skin_BC is T_Skin_Hero_BC, MI_Skin is MI_Skin_Hero."""
    end = re.search(r"_(BC|N|ORM|E|MR|AO|Grain)$", name)
    stem, end = (name[:end.start()], end.group(0)) if end else (name, "")
    for more in [body.split("_", 1)[-1], body] + ["%s_%d" % (body, n) for n in range(2, 100)]:
        if free("%s_%s%s" % (stem, more, end)):
            return "%s_%s%s" % (stem, more, end)
    raise RuntimeError("no name is left for %s of %s" % (name, body))


def own_pictures(facts, had, folder):
    """Where each picture of the file is or is to be, in `lies`: {picture: name} of those that come under another name, because
    the plain one is another model's or somebody's own, and those that are there and are this file's to renew."""
    lies.clear()
    body, file, names, mine = facts["name"], facts["file"], {}, {}
    loose = set(p["name"] for p in ARGS["pictures"])
    ours = [p for p, d in had.items() if class_name(d).startswith("Texture")]
    for picture in facts["pictures"]:
        name = picture["name"]
        plain = "%s/%s" % (folder, name)
        # What was brought for it before, under whichever name; from before that was written down, by its name alone.
        at = next((p for p in ours if tag(load(p), "RelayPicture") == name and body in users(load(p))), None) or next((p for p in ours if short(p) == name and users(load(p)) in ([], [body])), None)
        if at is None and asset_exists(plain):
            there = load(plain)
            for_, part = users(there), tag(there, "RelayPart").split(" ")[0]
            if kind(there).startswith("Texture") and for_:
                same = part == picture["part"] and part != ""
                if same or all_change([one for one in for_ if one != body], name, body):
                    used_by(there, body)
                    lies[name] = plain
                    if not same:
                        mine[name] = plain
                    elif name not in answer["unchanged"]:
                        answer["unchanged"].append(name)
                    continue
                used_by(there, body, False)
            elif kind(there).startswith("Texture") and (name in loose or not str(first_file(there)).lower().endswith(".glb") and os.path.dirname(str(first_file(there))) == os.path.dirname(os.path.normpath(file))):
                say("notes", "%s is there from a picture that lies beside %s: it is used as it is" % (plain, os.path.basename(file)))
                lies[name] = plain
                continue
        elif at is not None:
            others = [one for one in users(load(at)) if one != body]
            if not others or tag(load(at), "RelayPart").split(" ")[0] == picture["part"] or all_change(others, name, body):
                lies[name] = mine[name] = at
                continue
            used_by(load(at), body, False)
        if asset_exists(plain):
            names[name] = own_name(name, body, lambda one: not asset_exists("%s/%s" % (folder, one)))
            say("notes", "%s of %s comes as %s: the plain name is another's here" % (name, body, names[name]))
        lies[name] = "%s/%s" % (folder, names.get(name, name))
    return names, mine


def at_once(asset, values):
    """Set together, for one build of the texture. Each on its own starts a build that cuts off the one before, and
    now and then the engine is left with a texture that has no pixels, and says so in its log alone."""
    N = unreal.PropertyAccessChangeNotifyMode
    for n, (key, value) in enumerate(values, 1):
        asset.set_editor_property(key, value, N.ALWAYS if n == len(values) else N.NEVER)


def holes_kept(asset, at):
    """Made small, a picture of needles is half air everywhere, and all of it under the line: far trees would be bare."""
    if not has(asset, "do_scale_mips_for_alpha_coverage") or asset.get_editor_property("do_scale_mips_for_alpha_coverage"):
        return
    at_once(asset, [("alpha_coverage_thresholds", unreal.Vector4(0.0, 0.0, 0.0, at)), ("do_scale_mips_for_alpha_coverage", True)])
    touch(asset)


def texture_as(asset, role, new, says=None):
    """The compression and colour space a picture's use asks for; what already fits stays."""
    if role is None:
        return
    if role == "grain":
        return grain_picture(asset, says)
    if role == "own_tile":
        # A maker's own fine tile: numbers about 128, with smaller copies.
        for key, value in (("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP), ("srgb", False)):
            if asset.get_editor_property(key) != value:
                asset.set_editor_property(key, value)
                touch(asset)
        return
    C = unreal.TextureCompressionSettings
    if role == "sky":
        # Light, and more of it than 1: whole numbers would cut the clouds off at white.
        for key, value in (("compression_settings", unreal.TextureCompressionSettings.TC_HDR), ("srgb", False), ("never_stream", True), ("address_y", unreal.TextureAddress.TA_CLAMP)):
            if asset.get_editor_property(key) != value:
                asset.set_editor_property(key, value)
                touch(asset)
        return
    srgb, now = role in ("color", "glow"), asset.get_editor_property("compression_settings")
    want = {"normal": C.TC_NORMALMAP, "orm": C.TC_MASKS, "linear": C.TC_MASKS}.get(role)
    changed, values = [], []
    if role == "normal" and now != want or role in ("orm", "linear") and now in (C.TC_DEFAULT, C.TC_NORMALMAP):
        values.append(("compression_settings", want))
        changed.append("compression")
    elif srgb and now in (C.TC_NORMALMAP, C.TC_MASKS):
        values.append(("compression_settings", C.TC_DEFAULT))
        changed.append("compression")
    if bool(asset.get_editor_property("srgb")) != srgb:
        values.append(("srgb", srgb))
        changed.append("colour space")
    # A project that makes big pictures virtual gives a sampler of our parent one it cannot read.
    if new and asset.get_editor_property("virtual_texture_streaming"):
        values.append(("virtual_texture_streaming", False))
        changed.append("streaming")
    if changed:
        at_once(asset, values)
        touch(asset)
        if not new:
            say("notes", "%s: %s set for %s" % (short(package(asset)), " and ".join(changed), {"color": "a colour", "glow": "a colour", "normal": "a normal map"}.get(role, "numbers, not a colour")))


lies = {}  # picture -> where it is, when that is another folder: the engine's own importer sorts by kind
SLOTS = {"color": "BaseColorMap", "normal": "NormalMap", "orm": "ORMMap", "glow": "EmissiveMap", "clear": "ClearMap"}


looked_over = set()  # the parents of ours that this run has held against DRAWN
DRAWN = {"": "2", "Sheer": "3", "Glow": "1", "Glass": "4", "Leaf": "3", "Skin": "4", "Coat": "2", "Eye": "1", "Cornea": "1", "Shoal": "1", "Cloth": "3", "Hair": "8", "Fur": "15", "Cover": "7", "Plant": "6", "Water": "3", "Falls": "4", "Sky": "1", "Groom": "7", "Unseen": "1", "Decal": "1", "DecalGlow": "1", "Far": "1", "Turn": "1", "Ink": "1", "Toon": "1", "Swing": "2"}  # raised when a graph changes, so that a game with an older one gets the new
# What the first ones look like that nobody touched, from before they said which they are: plain, Skin, Coat, Leaf and
# Cloth, as every version up to aae45cd94 drew them in 5.9.
FIRST = {"b78f7309cbc012798fc3921196867ee3", "62f4e77df1035767755fd72f7ae70948", "bb4c1975c46e0fe340842ca53569ad60", "404018abf880d8020e7c3db484e6469a", "c7f6c5071cf2332a1d4e993df062ae72"}

# Where on the screen the eye's ray meets what is behind a glass: bent as it goes in, `Thick` cm on, and bent again as
# it comes out, as far as the thing is `Round` (a pane sends it on as it came, a ball turns what is behind it round).
# The engine's own way with an index of refraction does not ask how thick a glass is, and shows in a ball the whole
# picture, small. It counts a shift in units of its own (DistortionCommon.ush), so that is undone in the last line.
BENT = """float3 In = -Parameters.CameraVector, N = Parameters.WorldNormal, Ahead = ResolvedView.ViewForward;
N *= dot(N, In) > 0 ? -1 : 1;
float Glass = max(IOR, 1.001), Size = length(TransformLocalVectorToWorld(Parameters, float3(1, 0, 0)));
float3 Way = refract(In, N, 1 / Glass);
float Steep = max(-dot(N, Way), 0.1);
float3 At = Parameters.WorldPosition_CamRelative, Out = At + Way * Thick * Size * lerp(1 / Steep, Steep, Round);
float3 On = normalize(lerp(In, refract(Way, -(N + 2 * Steep * Way), Glass), Round));
On = normalize(On + Ahead * max(0, 0.2 - dot(On, Ahead)));
Out += On * clamp(Behind - dot(Out, Ahead), 0, 100000) / dot(On, Ahead);
float4 A = mul(float4(At, 1), ResolvedView.TranslatedWorldToClip), B = mul(float4(Out, 1), ResolvedView.TranslatedWorldToClip);
// What is past the edge of the screen nobody drew: the picture turned over at the edge stands for it.
float2 From = A.xy / A.w * 0.5 + 0.5, To = abs(B.xy / B.w * 0.5 + 0.5);
To = clamp(1 - abs(1 - To), 0.002, 0.998);
float Wide = ResolvedView.ViewSizeAndInvSize.x * ResolvedView.ResolutionFractionAndInv.y;
return Thick > 0 ? (To - From) / (0.00023 * Wide * ResolvedView.ViewToClip[0][0]) : 0;"""


DECALS = ("Decal", "DecalGlow")  # what is laid on what is there, by a mesh of its skin or by a DecalActor
SPECKS = "return frac(sin(dot(floor(UV * 2048), float2(12.9898, 78.233))) * 43758.5453) < Casts ? Seen : 0;"


def drawing(m):
    """What stands in a material's graph, as a word: whether somebody changed it since."""
    own = ("parameter_name", "default_value", "code", "const_a", "const_b", "exponent", "base_reflect_fraction")
    # A struct's own word has its place in memory in it, another one after each start.
    word = lambda v: str([round(x, 4) for x in (v.r, v.g, v.b, v.a)]) if hasattr(v, "r") else str(round(v, 4)) if isinstance(v, float) else str(v)
    said = [str(m.get_editor_property(key)) for key in ("blend_mode", "shading_model", "two_sided")]
    for e in edit.get_material_expressions(m):
        said.append(e.get_class().get_name() + str(edit.get_material_expression_node_position(e)) + "".join(word(e.get_editor_property(key)) for key in own if has(e, key)))
    return hashlib.md5("\n".join(sorted(said)).encode()).hexdigest()


def has(thing, key):
    try:
        thing.get_editor_property(key)
        return True
    except Exception:
        return False


def our_parent(way="", dyed=False):
    """M_Art, or the one of ours for what one graph cannot be: `way` is Sheer, Glass, Leaf, Skin, Coat, Cloth or Hair,
    or one of art_grown.py's. `dyed`: many share its picture, and the points of each mesh say what colour it has there."""
    path = PARENT + ("_" + way if way else "") + ("_Dyed" if dyed else "")
    folder, name = path.rsplit("/", 1)
    make = DRAWN.get(way, "") + ("g%d.2" % ARGS["grain"]["library"] if way not in ("Sheer", "Glow", "Glass", "Cornea", "Hair") + DECALS and way not in GROWS and way not in FURS and way not in GROOMS and way not in FARS and grain_library() is not None else "")
    m = load(path, "material") if asset_exists(path) else None
    if m is not None:
        drawn = tag(m, "RelayDrawn").split(" ")
        lost = bool(tiles_new) and "g" in drawn[0]  # its tiles were deleted: it does not compile until it has the new ones
        if make in (drawn[0], drawn[0].split("g")[0]) and not lost or way not in DRAWN or path in looked_over:
            return m
        looked_over.add(path)
        stands = drawing(m)
        if stands not in FIRST and (len(drawn) < 2 or drawn[1] != stands):
            say("notes", "%s is of an older make and %s, so it stays: rename or delete it, and bring a model again, for the new one" % (name, "was changed in Unreal" if len(drawn) > 1 else "does not say whether it was changed in Unreal"))
            return m
        # As we left it: drawn anew where it stands, so that what is made of it goes along.
        m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)  # an empty graph of glass does not compile
        edit.delete_all_material_expressions(m)
        m.set_editor_property("use_material_attributes", False)
        answer["renewed"].append(name)
    else:
        m = tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
        say("new", name)
    P, S = unreal.MaterialProperty, unreal.MaterialSamplerType

    def link(a, pin, b, onto):
        # The engine only answers no, and the pins of a node have other names in 5.8 and 5.9.
        if not edit.connect_material_expressions(a, pin, b, onto):
            say("wrong", "%s: nothing of %s goes into a pin %s of %s in this engine" % (name, a.get_class().get_name(), onto or "at all", b.get_class().get_name()))

    def new(cls, x, y, **have):
        e = edit.create_material_expression(m, cls, x, y)
        for key, value in have.items():
            e.set_editor_property(key, value)
        return e

    def number(name, value, y):
        return new(unreal.MaterialExpressionScalarParameter, -900, y, parameter_name=name, default_value=value)

    if way in GROWS or way in FURS or way in GROOMS or way in FARS:
        (GROWS.get(way) or FURS.get(way) or FARS.get(way) or GROOMS[way])(Graph(m, name, new, link))
        return compiled(m, name, way, make)
    uv = new(unreal.MaterialExpressionTextureCoordinate, -1500, 0)
    tiled = new(unreal.MaterialExpressionMultiply, -1300, 0)
    link(uv, "", tiled, "A")
    link(new(unreal.MaterialExpressionScalarParameter, -1500, 120, parameter_name="Tiling", default_value=1.0), "", tiled, "B")
    if way in DECALS:
        # One mark of the sheet, or all of it: left, top, width and height.
        cell, corner, size, part, whole = [new(cls, x, y, **have) for cls, x, y, have in (
            (unreal.MaterialExpressionVectorParameter, -1700, 250, {"parameter_name": "Cell", "default_value": unreal.LinearColor(0, 0, 1, 1)}), (unreal.MaterialExpressionAppendVector, -1450, 250, {}),
            (unreal.MaterialExpressionAppendVector, -1450, 350, {}), (unreal.MaterialExpressionMultiply, -1200, 150, {}), (unreal.MaterialExpressionAdd, -1050, 150, {}))]
        for a, pin, b, onto in ((cell, "R", corner, "A"), (cell, "G", corner, "B"), (cell, "B", size, "A"), (cell, "A", size, "B"), (tiled, "", part, "A"), (size, "", part, "B"), (part, "", whole, "A"), (corner, "", whole, "B")):
            link(a, pin, b, onto)
        tiled = whole
    if way == "Eye":
        skin, tiled = eye_skin(new, link, number, tiled)

    def picture(name, path, sampler, y):
        e = new(unreal.MaterialExpressionTextureSampleParameter2D, -900, y, parameter_name=name, texture=load(path, "engine texture"), sampler_type=sampler)
        link(tiled, "", e, "UVs")
        return e

    def product(a, pin, b, other, y):
        e = new(unreal.MaterialExpressionMultiply, -500, y)
        link(a, pin, e, "A")
        link(b, other, e, "B")
        return e

    white = "/Engine/EngineResources/WhiteSquareTexture"
    color = picture("BaseColorMap", white, S.SAMPLERTYPE_COLOR, -700)
    tint = new(unreal.MaterialExpressionVectorParameter, -900, -450, parameter_name="Color", default_value=unreal.LinearColor(1, 1, 1, 1))
    face = product(color, "RGB", tint, "", -650)
    if dyed:
        # As light as it is said, with no sRGB: relay-art writes them so and the engine reads them so (art_fur.py's are the same).
        face = product(face, "", new(unreal.MaterialExpressionVertexColor, -700, -800), "", -650)
    seen = product(color, "A", tint, "A", -450)
    if way == "Sheer":
        # Looked at from the side more of the cloth is in the way: what each of so many threads lets by, by all of them.
        side = new(unreal.MaterialExpressionFresnel, -700, -350, exponent=1.0, base_reflect_fraction=0.0)
        slant, least, many, open_, past, shut = [new(cls, x, -350, **have) for cls, x, have in (
            (unreal.MaterialExpressionOneMinus, -600, {}), (unreal.MaterialExpressionMax, -500, {"const_b": 0.08}), (unreal.MaterialExpressionDivide, -400, {"const_a": 1.0}),
            (unreal.MaterialExpressionOneMinus, -400, {}), (unreal.MaterialExpressionPower, -300, {}), (unreal.MaterialExpressionOneMinus, -200, {}))]
        for a, b, onto in ((side, slant, ""), (slant, least, "A"), (least, many, "B"), (seen, open_, ""), (open_, past, "Base"), (many, past, "Exp"), (past, shut, "")):
            link(a, "", b, onto)
        edit.connect_material_property(shut, "", P.MP_OPACITY)
    elif way != "Glass":
        edit.connect_material_property(seen, "", P.MP_OPACITY)
    edit.connect_material_property(seen, "", P.MP_OPACITY_MASK)
    normal = (picture("NormalMap", "/Engine/EngineMaterials/FlatNormal", S.SAMPLERTYPE_NORMAL, -200), "RGB")
    orm = picture("ORMMap", "/Engine/EngineMaterials/DefaultDiffuse_TC_Masks", S.SAMPLERTYPE_MASKS, 100)
    # Without a picture of them the numbers stand alone: the engine has no white one of this kind.
    for pin, called, value, onto, y in (("G", "Roughness", 0.7, P.MP_ROUGHNESS, 350), ("B", "Metallic", 0.0, P.MP_METALLIC, 650), ("R", "Occlusion", 1.0, P.MP_AMBIENT_OCCLUSION, 950)):
        used = new(unreal.MaterialExpressionLinearInterpolate, -650, y, const_a=1.0)
        link(orm, pin, used, "B")
        link(number("Use%sMap" % called, 0.0, y + 150), "", used, "Alpha")
        last = product(used, "", number(called, value, y), "", y)
        if called == "Roughness":
            rough = last
        elif called != "Occlusion" or way not in DECALS:  # a decal that says how dark its corners are is drawn once more for that alone
            edit.connect_material_property(last, "", onto)
    if way != "Decal":  # and so is one that glows
        glow = new(unreal.MaterialExpressionVectorParameter, -900, 1500, parameter_name="Emissive", default_value=unreal.LinearColor(0, 0, 0, 1))
        edit.connect_material_property(product(picture("EmissiveMap", white, S.SAMPLERTYPE_COLOR, 1250), "RGB", glow, "", 1350), "", P.MP_EMISSIVE_COLOR)
    # What is seen through is lit at each pixel by the engine's own rules, and shows no pores.
    if way not in ("Sheer", "Glow", "Glass", "Cornea", "Hair") + DECALS:
        face, normal, rough = with_grain(new, link, number, tiled, face, normal, rough)
    edit.connect_material_property(normal[0], normal[1], P.MP_NORMAL)
    edit.connect_material_property(rough, "", P.MP_ROUGHNESS)
    edit.connect_material_property(face, "", P.MP_BASE_COLOR)
    matte = special_ways(m, way, new, number, link, picture, product, face, orm, tiled, normal)
    if matte is not face:
        edit.connect_material_property(matte, "", P.MP_BASE_COLOR)
    if way == "Eye":
        eye_ball(m, new, link, number, skin, face, normal, rough)
    elif way == "Cornea":
        eye_film(m, new, link, number, rough)
    return compiled(m, name, way, make)


def compiled(m, name, way, make):
    # Else a body, a mesh drawn many times over or a Nanite one shows the engine's checker.
    for use in ("used_with_skeletal_mesh", "used_with_morph_targets", "used_with_instanced_static_meshes", "used_with_nanite"):
        m.set_editor_property(use, True)
    bad = edit.recompile_material(m)
    if way and bad:
        say("wrong", "%s does not compile: %s" % (name, "; ".join(str(b) for b in bad)[:300]))
    if way in DRAWN:
        tag(m, "RelayDrawn", "%s %s" % (make, drawing(m)))
    touch(m)
    return m


def custom(new, code, says, y, link, pins):
    """A node of our own words that gives one number: `pins` are its names, each with the node and the pin it reads."""
    names = []
    for name, _, _ in pins:
        names.append(unreal.CustomInput())
        names[-1].set_editor_property("input_name", name)
    node = new(unreal.MaterialExpressionCustom, -400, y, code=code, inputs=names, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, description=says)
    for name, from_, pin in pins:
        link(from_, pin, node, name)
    return node


def custom_pins(m, new, link, *nodes):
    """Into the two pins that mean another thing in each shading model. Python has a name for them since 5.9
    (SceneTypes.h hides them before): in 5.8 everything goes in as one bundle of attributes, whose pins it can name."""
    P = unreal.MaterialProperty
    if hasattr(P, "MP_CUSTOM_DATA0"):
        for node, pin in zip(nodes, (P.MP_CUSTOM_DATA0, P.MP_CUSTOM_DATA1)):
            edit.connect_material_property(node, "", pin)
        return
    bundle = new(unreal.MaterialExpressionMakeMaterialAttributes, -100, 0)
    for name, pin in (("BaseColor", P.MP_BASE_COLOR), ("Metallic", P.MP_METALLIC), ("Specular", P.MP_SPECULAR), ("Roughness", P.MP_ROUGHNESS), ("EmissiveColor", P.MP_EMISSIVE_COLOR), ("Opacity", P.MP_OPACITY),
                      ("OpacityMask", P.MP_OPACITY_MASK), ("Normal", P.MP_NORMAL), ("SubsurfaceColor", P.MP_SUBSURFACE_COLOR), ("AmbientOcclusion", P.MP_AMBIENT_OCCLUSION)):
        node = edit.get_material_property_input_node(m, pin)
        if node:
            link(node, edit.get_material_property_input_node_output_name(m, pin), bundle, name)
    for node, name in zip(nodes, ("ClearCoat", "ClearCoatRoughness")):
        link(node, "", bundle, name)
    m.set_editor_property("use_material_attributes", True)
    edit.connect_material_property(bundle, "", P.MP_MATERIAL_ATTRIBUTES)


def special_ways(m, way, new, number, link, picture, product, face, orm, uv, normal):
    """How the light is worked out for a material that is more than a surface, and the pins only it has. Gives the
    colour of its matte part: `face`, or that with what lies on it or goes through it."""
    M, P = unreal.MaterialShadingModel, unreal.MaterialProperty

    def color(name, value, y):
        return new(unreal.MaterialExpressionVectorParameter, -900, y, parameter_name=name, default_value=unreal.LinearColor(*(value + [1])))

    def nap(under, value):
        # The short hairs of a cloth take the place of the colour under them, more of it seen from the side: relay-art's
        # own eye does it so. The engine's cloth model has no shine under its hairs, and silk without one is wool.
        hairs, channels = color("Sheen", value, 2100), []
        most = new(unreal.MaterialExpressionMax, -700, 2150)
        both = new(unreal.MaterialExpressionMax, -600, 2150)
        for pin, onto, at in (("R", "A", most), ("G", "B", most), ("B", "B", both)):
            link(hairs, pin, at, onto)
        link(most, "", both, "A")
        some = new(unreal.MaterialExpressionMax, -500, 2250, const_b=0.001)
        link(both, "", some, "A")
        even = new(unreal.MaterialExpressionDivide, -400, 2100)
        link(hairs, "", even, "A")
        link(some, "", even, "B")
        side = new(unreal.MaterialExpressionFresnel, -600, 2350, exponent=3.0, base_reflect_fraction=0.06)
        out = new(unreal.MaterialExpressionLinearInterpolate, -200, 2100)
        for a, onto in ((under, "A"), (even, "B"), (product(both, "", side, "", 2300), "Alpha")):
            link(a, "", out, onto)
        return out

    if way in DECALS:
        m.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        return face
    if way == "Ink":
        # The line round a drawn thing is a shell turned inside out: only its far side is seen, and no light falls on it.
        m.set_editor_property("shading_model", M.MSM_UNLIT)
        edit.connect_material_property(face, "", P.MP_EMISSIVE_COLOR)
    elif way == "Toon":
        # Nothing on it shines. That is its mark too: light is laid in steps on the whole picture (`light_in_steps`), where nothing shines.
        edit.connect_material_property(number("Specular", 0.0, 1700), "", P.MP_SPECULAR)
    if way == "Glow":
        m.set_editor_property("shading_model", M.MSM_UNLIT)
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        m.set_editor_property("translucency_pass", unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF)
        m.set_editor_property("two_sided", True)
    if way in ("Sheer", "Glass"):
        # Translucent and lit at each pixel. A dithered mask would need many frames to settle: speckles in a still.
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
        # Before the lens: a cloth on a figure is as sharp or soft as the figure. Not glass: what is drawn there is
        # bent along with what is behind it, and loses all it mirrors.
        m.set_editor_property("translucency_pass", unreal.MaterialTranslucencyPass.MTP_BEFORE_DOF if way == "Sheer" else unreal.MaterialTranslucencyPass.MTP_AFTER_DOF)
    if way in ("Sheer", "Leaf"):
        m.set_editor_property("two_sided", True)
        # Light on the far side of it is seen on this one, in its colour: `Through` of it. `Front` is what of its own
        # side's light it throws back: the rest of it for a cloth, all for a leaf, which only shines through besides.
        m.set_editor_property("shading_model", M.MSM_TWO_SIDED_FOLIAGE)
        if way == "Sheer":
            face = nap(face, [0.0] * 3)
            edit.connect_material_property(number("Specular", 0.5, 2050), "", P.MP_SPECULAR)
        edit.connect_material_property(product(face, "", number("Through", 0.45, 1750), "", 1700), "", P.MP_SUBSURFACE_COLOR)
        return product(face, "", number("Front", 0.66 if way == "Sheer" else 1.0, 1900), "", 1850)
    if way == "Glass":
        # The node first: without it the engine says at once that this way of shading does not compile.
        out = new(unreal.MaterialExpressionThinTranslucentMaterialOutput, -300, 1700)
        m.set_editor_property("shading_model", M.MSM_THIN_TRANSLUCENT)
        # Near its outline the eye looks along the wall and not through it: there a clear glass has the colour of its edge.
        along = new(unreal.MaterialExpressionFresnel, -700, 1600, exponent=3.0, base_reflect_fraction=0.0)
        edge = new(unreal.MaterialExpressionLinearInterpolate, -500, 1600, const_a=1.0)
        link(color("Edge", [1.0] * 3, 1600), "", edge, "B")
        link(along, "", edge, "Alpha")
        link(product(product(face, "", color("Tint", [1.0] * 3, 1700), "", 1700), "", edge, "", 1650), "", out, "TransmittanceColor")
        solid = new(unreal.MaterialExpressionOneMinus, -500, 1900)
        # Dust and grime are painted as places that are no glass: how clear it is, by the red of a picture that only some have.
        clear = new(unreal.MaterialExpressionLinearInterpolate, -650, 1850, const_a=1.0)
        link(picture("ClearMap", "/Engine/EngineMaterials/DefaultDiffuse_TC_Masks", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, 1850), "R", clear, "B")
        link(number("UseClearMap", 0.0, 2150), "", clear, "Alpha")
        link(product(clear, "", number("Transmission", 1.0, 1900), "", 1900), "", solid, "")  # its only one: 5.8 has no name for it
        # What lies on it: a film of dust and old wipes, thicker towards the outline, too thin to see but where light falls on it.
        film = new(unreal.MaterialExpressionNoise, -700, 2000, scale=0.3, levels=2, output_min=0.55, output_max=1.0, turbulence=False, quality=1)
        link(new(unreal.MaterialExpressionLocalPosition, -900, 2000), "", film, "")  # its first: what it is called depends on what space it is told to be in
        cover = new(unreal.MaterialExpressionAdd, -300, 1900)
        more = new(unreal.MaterialExpressionAdd, -500, 2000, const_b=0.35)
        link(along, "", more, "A")
        link(solid, "", cover, "A")
        link(product(product(film, "", number("Dust", 0.0, 2000), "", 2000), "", more, "", 2000), "", cover, "B")
        edit.connect_material_property(cover, "", P.MP_OPACITY)
        m.set_editor_property("refraction_method", unreal.RefractionMode.RM_2D_OFFSET)
        pins = []
        for name in ("IOR", "Thick", "Round", "Behind"):
            pins.append(unreal.CustomInput())
            pins[-1].set_editor_property("input_name", name)
        bent = new(unreal.MaterialExpressionCustom, -500, 2050, code=BENT, inputs=pins, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT2, description="Seen through its far side")
        for name, value, y in (("IOR", 1.5, 2050), ("Thick", 0.0, 2200), ("Round", 0.0, 2350)):
            link(number(name, value, y), "", bent, name)
        link(new(unreal.MaterialExpressionSceneDepth, -900, 2500), "", bent, "Behind")
        edit.connect_material_property(bent, "", P.MP_REFRACTION)
    elif way == "Skin":
        m.set_editor_property("shading_model", M.MSM_SUBSURFACE_PROFILE)
        # A body and its clothes are one set: this pin says how much light goes under each place.
        only = where_tile(new, link, number, uv)
        if only is not None:
            edit.connect_material_property(only, "", P.MP_OPACITY)
            # On a living body the red that went far comes out as well, which the engine's own way of spreading light leaves out.
            red = new(unreal.MaterialExpressionLinearInterpolate, -300, 1750, const_a=1.0)
            link(color("Flesh", [1.0] * 3, 1700), "", red, "B")
            link(only, "", red, "Alpha")
            return product(face, "", red, "", 1700)
    elif way == "Coat":
        m.set_editor_property("shading_model", M.MSM_CLEAR_COAT)
        custom_pins(m, new, link, number("Coat", 1.0, 1700), number("CoatRoughness", 0.04, 1850))
    elif way == "Cloth":
        return nap(face, [0.6] * 3)
    elif way == "Shoal":
        return product(face, "", swim(Graph(m, "M_Art_Shoal", new, link), normal), "", 1700)
    elif way == "Hair":
        # Strips with a picture of hairs on them: two shines along each hair, light through it. This way of shading reads
        # pins as other things: the normal is which way a hair runs, to its root, and metal is how light strays in it.
        m.set_editor_property("two_sided", True)
        m.set_editor_property("shading_model", M.MSM_HAIR)
        # A hair is finer than a pixel: so many pixels of a hundred as hairs cover, others in each frame, and what smooths
        # the frames makes thin hair of it. A hard edge would make ribbons with holes.
        m.set_editor_property("dither_opacity_mask", True)
        m.set_editor_property("opacity_mask_clip_value", 0.5)
        # Near by a hair in the picture is there or not, as where relay-art cuts it (`Cut`): else each is half gone, and brows
        # and what lies at the hairline are a few pale dots. From afar, where many fall into one pixel, as many as cover it.
        seen = edit.get_material_property_input_node(m, P.MP_OPACITY_MASK)
        past, steep, half_in = [new(cls, x, -300, **have) for cls, x, have in ((unreal.MaterialExpressionSubtract, -700, {}), (unreal.MaterialExpressionMultiply, -600, {"const_b": 2.2}), (unreal.MaterialExpressionAdd, -500, {"const_b": 0.5}))]
        most, full = new(unreal.MaterialExpressionMax, -350, -450), new(unreal.MaterialExpressionSaturate, -250, -450)
        # Afar a small strip, one of a beard, is a pixel of its whole picture with the bare edges in it, and there is less and
        # less hair: so more is made of what is left, the more texels fall into a pixel.
        dx, dy = new(unreal.MaterialExpressionDDX, -900, -620), new(unreal.MaterialExpressionDDY, -900, -560)
        for d in (dx, dy):
            link(uv, "", d, "")
        dense = custom(new, "return Seen * Density * (1 + 0.5 * clamp(0.5 * log2(max(dot(Dx, Dx), dot(Dy, Dy)) * 4194304 + 1e-6) - 1.7, 0, 4.5));", "Afar as much hair as near", -450, link,
                       (("Seen", seen, ""), ("Density", number("Density", 1.4, -300), ""), ("Dx", dx, ""), ("Dy", dy, "")))
        for a, b, onto in ((seen, past, "A"), (number("Cut", 0.36, -200), past, "B"), (past, steep, "A"), (steep, half_in, "A"), (dense, most, "A"), (half_in, most, "B"), (most, full, "")):
            link(a, "", b, onto)
        # A strip stands for hairs with air between them, and light gets through: whole, each would throw the shadow of a board on
        # the next one and on the skin. So many of its specks throw one (`Casts`), the same in each frame.
        # What is far rougher than any hair is the cap under the strips, the roots of all of it: no hair of its own, hardly a
        # shine, and as much of it is there as its picture says. Cut like the others it is a dotted line along a parting.
        matte = custom(new, "return 1 - saturate(Rough * Apart * 2.4 - 7.2);", "Hair or its cap", 2200, link, (("Rough", orm, "G"), ("Apart", number("Apart", 4.2, 1750), "")))
        there = new(unreal.MaterialExpressionLinearInterpolate, -150, -450)
        for a, onto in ((seen, "A"), (full, "B"), (matte, "Alpha")):
            link(a, "", there, onto)
        full = there
        both = new(unreal.MaterialExpressionShadowReplace, 0, -450)
        link(full, "", both, "Default")
        link(custom(new, SPECKS, "As much shadow as hair throws", -300, link, (("Seen", full, ""), ("UV", uv, ""), ("Casts", number("Casts", 0.7, -100), ""))), "", both, "Shadow")
        edit.connect_material_property(both, "", P.MP_OPACITY_MASK)
        # Which hair it is, told by how much rougher it is than the rest, tips it to and fro: so the shine breaks up from hair to hair.
        half = custom(new, "float H = Rough * Apart - 2.5; return H * saturate(3 - 3 * abs(H));", "Hair by its roughness", 1700, link, (("Rough", orm, "G"), ("Apart", number("Apart", 4.2, 1900), "")))
        # How much light from round about gets to a place through the hair before it goes along with the mesh. The engine reckons
        # shadows of lamps alone, and with the sky as bright deep in it as outside, hair is a bundle of flat ribbons.
        second = new(unreal.MaterialExpressionTextureCoordinate, -900, 3300, coordinate_index=1)
        open_ = custom(new, "return lerp(1, Second.x, Open);", "How open it lies", 3300, link, (("Second", second, ""), ("Open", number("Open", 0.0, 3400), "")))
        tipped = product(half, "", number("Uneven", 1.1, 1850), "", 1700)
        # The third channel is how far across the picture it runs on its way down: round and round where there is a curl on it.
        twice = new(unreal.MaterialExpressionMultiply, -1300, 1550, const_b=-2.0)
        link(orm, "B", twice, "A")
        across = new(unreal.MaterialExpressionAdd, -1150, 1550, const_b=1.0)
        link(twice, "", across, "A")
        rest = new(unreal.MaterialExpressionOneMinus, -950, 1600)
        link(product(across, "", across, "", 1600), "", rest, "")
        down = new(unreal.MaterialExpressionSquareRoot, -800, 1600)
        link(rest, "", down, "")
        up = new(unreal.MaterialExpressionMultiply, -650, 1600, const_b=-1.0)
        link(down, "", up, "A")
        flat = new(unreal.MaterialExpressionAppendVector, -500, 1600)
        link(across, "", flat, "A")
        link(up, "", flat, "B")
        runs = new(unreal.MaterialExpressionAppendVector, -300, 1700)
        link(flat, "", runs, "A")
        link(tipped, "", runs, "B")
        edit.connect_material_property(runs, "", P.MP_NORMAL)
        # What goes to and fro between hairs the engine takes by the root of their colour: of dark hair that is far too much, and
        # brown is straw where light falls along it. Less of it, the darker they are; `Strays` is for chestnut.
        strays = custom(new, "return Strays * clamp(pow(max(Hue.r, max(Hue.g, Hue.b)) / 0.09, 0.7), 0.2, 3.0);", "What strays between hairs, by their colour", 2000, link, (("Strays", number("Strays", 0.2, 2000), ""), ("Hue", face, "")))
        edit.connect_material_property(strays, "", P.MP_METALLIC)
        edit.connect_material_property(product(product(matte, "", open_, "", 2150), "", number("Shine", 0.04, 2150), "", 2150), "", P.MP_SPECULAR)
        rough = product(new(unreal.MaterialExpressionScalarParameter, -900, 2300, parameter_name="Spread", default_value=0.8), "", edit.get_material_property_input_node(m, P.MP_ROUGHNESS), "", 2300)
        edit.connect_material_property(rough, "", P.MP_ROUGHNESS)
        # The engine takes the root of the colour for the light that goes about between hairs, and chestnut is grey-brown by it:
        # what a colour has less of than its strongest part it has less of still, and grey and white stay as they are.
        strongest, rather, share, richer = [new(cls, x, 2900, **have) for cls, x, have in ((unreal.MaterialExpressionMax, -900, {}), (unreal.MaterialExpressionMax, -750, {}), (unreal.MaterialExpressionDivide, -600, {}), (unreal.MaterialExpressionPower, -450, {}))]
        parts = []
        for n, one in enumerate("rgb"):
            parts.append(new(unreal.MaterialExpressionComponentMask, -1050, 2900 + 80 * n, **dict(dict(r=False, g=False, b=False, a=False), **{one: True})))
            link(face, "", parts[-1], "")
        some = new(unreal.MaterialExpressionMax, -680, 3000, const_b=0.0001)
        for a, b, onto in ((parts[0], strongest, "A"), (parts[1], strongest, "B"), (strongest, rather, "A"), (parts[2], rather, "B"), (rather, some, "A"), (face, share, "A"), (some, share, "B"), (share, richer, "Base"), (number("Richer", 0.5, 3100), richer, "Exp")):
            link(a, "", b, onto)
        face = product(face, "", richer, "", 2900)
        # What lies deep in the hair is darker, whichever way light comes from.
        deep = new(unreal.MaterialExpressionLinearInterpolate, -300, 2600, const_a=1.0)
        link(orm, "R", deep, "B")
        link(number("Deep", 0.95, 2600), "", deep, "Alpha")
        # And no two hairs are of quite one colour.
        vary = new(unreal.MaterialExpressionAdd, -300, 2750, const_b=1.0)
        link(product(half, "", number("Vary", 0.5, 2750), "", 2750), "", vary, "A")
        # The cap lies under it all: as bright as the strips on it, it is a band with a torn edge along the parting.
        below = new(unreal.MaterialExpressionLinearInterpolate, -300, 2850, const_a=0.6, const_b=1.0)
        link(matte, "", below, "Alpha")
        face = product(product(face, "", below, "", 2800), "", open_, "", 2850)
        edit.connect_material_property(product(product(face, "", deep, "", 2600), "", vary, "", 2700), "", P.MP_BASE_COLOR)
        custom_pins(m, new, link, product(number("Through", 0.5, 2450), "", matte, "", 2450))
    return face


# Of a profile's World Unit Scale, which counts in tenths of a cm. At 0.1 the light goes as far as in relay-art on a smooth
# ball, so wax and marble have that; on a face the engine blurs the light of each pore and wrinkle with it, and draws an
# orange hem along each shadow.
TRUE_SIZE, ON_A_FACE = 0.1, 0.04
# Skin in the same light, relay-art's picture by the engine's: measured on three faces.
FLESH = [1.15, 1.02, 1.0]
# The two shines of a skin, by how rough each is against the picture, and how much of the second. As the engine has them
# (0.75, 1.3, 0.85) nearly all is the dull one: no pore glints, and skin is wax.
SHINES = {"roughness0": 0.75, "roughness1": 1.1, "lobe_mix": 0.5}
THEIRS = {"roughness0": 0.75, "roughness1": 1.3, "lobe_mix": 0.85}


STEPS = """float3 Weigh = float3(0.2126, 0.7152, 0.0722);
if (Shine > 0.004) return Seen;
float Own = max(dot(Base, Weigh), 0.02), Falls = dot(Seen, Weigh) / Own;
// So much light falls on it as shows what is white as white, or less: in so many tones, with a clean edge between two.
float T = saturate(Falls / Full) * Steps - 0.5, K = floor(T), Over = smoothstep(0.45, 0.55, T - K);
float To = lerp(Dark, 1, saturate((K + Over) / max(Steps - 1, 1))) * Full;
return Seen * To / max(Falls, 0.0001);"""


def light_in_steps(steps):
    """Light in steps is of all lamps and shadows together, which a surface does not know: a material for the whole picture, for a Post
    Process Volume. Made once; whoever changes it keeps it."""
    path = PARENT + "_Steps"
    if asset_exists(path):
        return
    folder, name = path.rsplit("/", 1)
    m = tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    m.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_DOF)
    pins = []
    T = unreal.SceneTextureId
    for n, (called, shown) in enumerate((("Seen", T.PPI_POST_PROCESS_INPUT0), ("Base", T.PPI_BASE_COLOR), ("Shine", T.PPI_SPECULAR))):
        e = edit.create_material_expression(m, unreal.MaterialExpressionSceneTexture, -900, 300 * n)
        e.set_editor_property("scene_texture_id", shown)
        cut = edit.create_material_expression(m, unreal.MaterialExpressionComponentMask, -650, 300 * n)
        for key, value in (("r", True), ("g", called != "Shine"), ("b", called != "Shine"), ("a", False)):
            cut.set_editor_property(key, value)
        edit.connect_material_expressions(e, "Color", cut, "")
        pins.append((called, cut))
    for n, (called, value) in enumerate((("Steps", float(steps)), ("Full", 1.0), ("Dark", 0.3))):
        e = edit.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -650, 900 + 150 * n)
        e.set_editor_property("parameter_name", called)
        e.set_editor_property("default_value", value)
        pins.append((called, e))
    names = []
    for called, _ in pins:
        names.append(unreal.CustomInput())
        names[-1].set_editor_property("input_name", called)
    node = edit.create_material_expression(m, unreal.MaterialExpressionCustom, -350, 0)
    for key, value in (("code", STEPS), ("inputs", names), ("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3), ("description", "Light in steps")):
        node.set_editor_property(key, value)
    for called, e in pins:
        if not edit.connect_material_expressions(e, "", node, called):
            say("wrong", "%s: nothing goes into its pin %s in this engine" % (name, called))
    edit.connect_material_property(node, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    bad = edit.recompile_material(m)
    if bad:
        say("wrong", "%s does not compile: %s" % (name, "; ".join(str(b) for b in bad)[:300]))
    touch(m)
    say("new", name)
    say("notes", "%s lays light in steps on what was made in a drawn look: put it into a Post Process Volume with no bounds, under Rendering Features > Post Process Materials. `Full` is how much light is the brightest step" % name)


def squares(asset):
    """Each pixel of it a square, as an old console drew it."""
    if asset.get_editor_property("filter") != unreal.TextureFilter.TF_NEAREST:
        asset.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
        touch(asset)


def profile_for(mi, special):
    """How far light wanders under a skin, wax or marble is an asset of its own: SSP_ beside the instance."""
    path = "%s/SSP_%s" % (package(mi).rsplit("/", 1)[0], short(package(mi))[3:])
    had = asset_exists(path)
    p = load(path, "subsurface profile") if had else tools.create_asset(short(path), path.rsplit("/", 1)[0], unreal.SubsurfaceProfile, unreal.SubsurfaceProfileFactory())
    s = p.get_editor_property("settings")
    skin = [max(0.02, min(1.0, c)) for c in special["under"]]
    # As relay-art's eye has it: each colour as far as it is bright, red the farthest in what is warm.
    far = [special["scatter_cm"] * (0.25 + 0.75 * c) / (1.9 - c + 3.5 * (c - 0.8) ** 2) for c in skin]
    most = max(0.1, min(50.0, max(far)))  # less than a millimetre the engine takes only as a darker colour
    keys = ("surface_albedo", "mean_free_path_color", "mean_free_path_distance", "world_unit_scale")
    shown = lambda more=tuple(SHINES): json.dumps([[round(x, 3) for x in (v.r, v.g, v.b)] if hasattr(v, "r") else round(v, 3) for v in map(s.get_editor_property, keys + more)])
    # One from before its shines were ours to say has the engine's, and a word on the rest.
    ours = lambda: tag(p, "RelayLooks") == shown() or tag(p, "RelayLooks") == shown(()) and [round(s.get_editor_property(key), 3) for key in SHINES] == list(THEIRS.values())
    # One of an older make has no word on it, but a scale nobody would give it.
    if had and (not ours() if tag(p, "RelayLooks") else round(s.get_editor_property("world_unit_scale"), 3) != 1.0):
        say("kept", "%s, which was changed in Unreal" % short(path))
    else:
        for key, value in (("enable_burley", True), ("enable_mean_free_path", True), ("surface_albedo", unreal.LinearColor(*(skin + [1.0]))),
                           ("mean_free_path_color", unreal.LinearColor(*([max(0.001, min(1.0, c / most)) for c in far] + [1.0]))), ("mean_free_path_distance", most), ("world_unit_scale", ON_A_FACE if special.get("SkinTile") else TRUE_SIZE)) + tuple((SHINES if special.get("SkinTile") else THEIRS).items()):
            s.set_editor_property(key, value)
        p.set_editor_property("settings", s)
        s = p.get_editor_property("settings")
        tag(p, "RelayLooks", shown())
        touch(p)
    if not had:
        say("new", short(path))
    mi.set_editor_property("override_subsurface_profile", True)
    mi.set_editor_property("subsurface_profile", p)


def see_through(material):
    """What Nanite does not draw: water in one layer is none of its own either."""
    return material["alpha"] == "BLEND" or (material.get("special") or {}).get("kind") in ("Glass", "Cornea", "Water", "Falls")


def strips(material):
    """Hair as strips with hairs cut out: Nanite joins far strips to few large leaves, where the LODs of the file leave whole ones out."""
    special = material.get("special") or {}
    return special.get("kind") == "Fur" and special.get("Strips", 0) > 0 or special.get("kind") == "Hair"


def fitting(parent):
    """The names a parent of the project's has for what ours calls BaseColorMap, Color and so on."""
    if package(parent).startswith(PARENT):
        return None
    out = {}
    for getter, wanted in ((edit.get_texture_parameter_names, (("BaseColorMap", ("basecolor", "albedo", "diffuse", "color", "colour", "_bc")), ("NormalMap", ("normal",)), ("ORMMap", ("orm", "occlusionroughness", "packed", "rma", "mask")), ("EmissiveMap", ("emissive", "glow")))),
                           (edit.get_vector_parameter_names, (("Color", ("tint", "color", "colour")), ("Emissive", ("emissive", "glow")))),
                           (edit.get_scalar_parameter_names, (("Roughness", ("rough",)), ("Metallic", ("metal",))))):
        names = [str(name) for name in getter(parent)]
        for ours, words in wanted:
            fits = [name for word in words for name in names if word in name.lower().replace(" ", "").replace("_", "") or word in name.lower()]
            free = [name for name in fits if name not in out.values()]
            if free:
                out[ours] = free[0]
    return out


def looks(material, folder):
    """What the file says of a material, as values for the parent's parameters."""
    pictures = dict((as_what, name) for as_what, name in material["pictures"].items() if name)
    at = lambda name: lies.get(name) or "%s/%s" % (folder, name)
    beside = "T_" + material["name"][2:] if material["name"].startswith("M_") else "T_" + material["name"]
    if not pictures:
        # Pictures that lie beside the model instead of in it.
        for as_what, end in (("color", "BC"), ("normal", "N"), ("orm", "ORM"), ("glow", "E")):
            if asset_exists(at("%s_%s" % (beside, end))) and not users(load(at("%s_%s" % (beside, end)))):
                pictures[as_what] = "%s_%s" % (beside, end)
    painted = "orm" in pictures
    bare = material["bare"]
    # The file's words for "not said" are white, wholly rough and wholly metal.
    values = {"Color": material["color"], "Roughness": 0.7 if bare and not painted else material["rough"], "Metallic": 0.0 if bare and not painted else material["metal"], "Emissive": material["glows"] + [1.0],
              "UseRoughnessMap": float(painted), "UseMetallicMap": float(painted), "UseOcclusionMap": float(painted and (material["dark"] or bare))}
    if "clear" in pictures:
        values["UseClearMap"] = 1.0
    if bare and "glow" in pictures:
        values["Emissive"] = [1.0, 1.0, 1.0, 1.0]
    for name, value in (material.get("special") or {}).items():
        if name not in ("kind", "scatter_cm", "under", "maps", "Steps"):
            values[name] = value + [1.0] * (4 - len(value)) if isinstance(value, list) else value
    if (material.get("special") or {}).get("kind") in DECALS:
        del values["UseOcclusionMap"]
        if material["special"]["kind"] == "Decal":
            del values["Emissive"]
    if (material.get("special") or {}).get("kind") == "Hair":
        values["Cut"] = material["cutoff"]
    if (material.get("special") or {}).get("SkinTile"):
        values["Flesh"] = FLESH + [1.0]
    maps = dict((SLOTS[as_what], at(name)) for as_what, name in pictures.items())
    if (material.get("special") or {}).get("kind") in GROWS:
        # Theirs is another graph: what the file says of a plain surface is for a viewer that has no such thing.
        plain_ones = ("Metallic", "Emissive", "UseRoughnessMap", "UseMetallicMap", "UseOcclusionMap") + (() if material["special"]["kind"] == "Plant" else ("Color",)) + (("Roughness",) if material["special"]["kind"] in ("Cover", "Falls") else ())
        values = dict((name, value) for name, value in values.items() if name not in plain_ones)
        maps = dict((name, at(picture)) for name, picture in (material["special"].get("maps") or {}).items())
    elif (material.get("special") or {}).get("kind") in FARS:
        # All of it is in its pictures.
        values = dict((name, value) for name, value in values.items() if name in material["special"])
    elif not see_through(material):
        numbers, lies_where = grain_of(material, beside, at)
        values.update(numbers)
        maps.update(lies_where)
    return values, maps


def instance(material, folder, body, path=None):
    """The instance for one material of the file: made, renewed, or left as somebody changed it."""
    plain = material["name"][2:] if material["name"].startswith("M_") else material["name"]
    path = path or "%s/MI_%s" % (folder, plain)
    values, maps = looks(material, folder)
    had = load(path) if asset_exists(path) else None
    # Its parent deleted, it holds nothing any more that somebody could have changed: made anew.
    orphan = kind(had) == "MaterialInstanceConstant" and had.get_editor_property("parent") is None and bool(tag(had, "RelaySays"))
    if ARGS.get("material"):
        parent = load(ARGS["material"], "material")
    else:
        parent = had.get_editor_property("parent") if kind(had) == "MaterialInstanceConstant" else None
        # One of ours goes with what the material is now; one somebody chose stays.
        if parent is None or package(parent).startswith(PARENT):
            parent = our_parent((material.get("special") or {}).get("kind", ""), bool(material.get("dyed")))
    named = fitting(parent)
    if named is not None:
        for name in sorted(set(maps) - set(named)):
            say("notes", "%s has no parameter for %s; name it in the graph, or leave material out" % (short(package(parent)), name))
        values, maps = [dict((named[k], v) for k, v in of.items() if k in named) for of in (values, maps)]
        if material.get("special"):
            say("notes", "%s should be %s, and how it is shaded is its parent's: %s" % (short(path), {"Sheer": "seen through, lit at each pixel", "Glow": "seen through and unlit", "Glass": "glass", "Leaf": "lit from behind too", "Skin": "of a subsurface profile", "Shoal": "moved by its own material", "Hair": "hair", "Fur": "a coat in layers", "Cover": "laid on by how it faces", "Plant": "lit from behind too, moved by wind", "Water": "water in one layer", "Falls": "falling water", "Far": "of M_Art_Far, which turns its pictures to the eye", "Turn": "of M_Art_Turn, which turns its pictures to the eye", "Coat": "of a clear coat", "Eye": "an eye, which mirrors as the clear skin before it is turned", "Cornea": "a film that mirrors and hides nothing", "Cloth": "of cloth", "Decal": "a decal", "DecalGlow": "a decal that glows", "Ink": "unlit", "Toon": "without a shine"}[material["special"]["kind"]], short(package(parent))))
    said = json.dumps([package(parent), values, maps, material["alpha"], material["cutoff"], material["two_sided"]] + ([material["special"]] if material.get("special") else []) + ([TRUE_SIZE, ON_A_FACE, SHINES] if (material.get("special") or {}).get("kind") == "Skin" else []), sort_keys=True)

    # So with a picture that was gone while it was loaded: it shows the engine's own white, also once the picture is back.
    if kind(had) == "MaterialInstanceConstant" and tag(had, "RelaySays") == said and maps:
        orphan = orphan or any((at or "").startswith("/Engine/") and asset_exists(maps[name]) for name, at in shown_by(had, {"numbers": {}, "maps": maps})["maps"].items())
    others = [one for one in users(had) or [tag(had, "RelayOf")] if one != body] if kind(had) == "MaterialInstanceConstant" else []
    if others and tag(had, "RelaySays") not in ("", said) and not all_change(others, material["name"], body):
        # Another model's material of the same name looks otherwise: each has its own.
        used_by(had, body, False)
        fits_ = lambda one: not asset_exists("%s/%s" % (folder, one)) or users(load("%s/%s" % (folder, one))) == [body] or tag(load("%s/%s" % (folder, one)), "RelayOf") == body
        return instance(material, folder, body, "%s/%s" % (folder, own_name("MI_" + plain, body, fits_)))
    if had is not None:
        mi = had
        if kind(mi) != "MaterialInstanceConstant":
            say("notes", "%s is there and is a %s, so %s got no material of its own" % (path, kind(mi), material["name"]))
            return None
        if tag(mi, "RelaySays") == said and not orphan:
            used_by(mi, body)
            if short(path) not in answer["unchanged"]:
                answer["unchanged"].append(short(path))
            return mi
        if not orphan and (not tag(mi, "RelaySays") or json.loads(tag(mi, "RelayLooks")) != shown_by(mi, json.loads(tag(mi, "RelayLooks")))):
            say("kept", "%s, which was changed in Unreal" % short(path))
            return mi
        answer["renewed"].append(short(path))
    else:
        mi = tools.create_asset(short(path), folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        say("new", short(path))
    edit.set_material_instance_parent(mi, parent)
    for name, value in values.items():
        if isinstance(value, list):
            edit.set_material_instance_vector_parameter_value(mi, name, unreal.LinearColor(*value))
        else:
            edit.set_material_instance_scalar_parameter_value(mi, name, value)
    for name, texture in maps.items():
        if asset_exists(texture):
            edit.set_material_instance_texture_parameter_value(mi, name, load(texture, "texture"))
        else:
            say("wrong", "%s names the picture %s, which is not in the game" % (short(path), texture))
            unsure.add(path)
    if named is None and ("GrainMap" in maps) != edit.get_material_instance_static_switch_parameter_value(mi, "Grain"):
        edit.set_material_instance_static_switch_parameter_value(mi, "Grain", "GrainMap" in maps)
    for index, name in GRAIN_SETS if named is None and "GrainMap" in maps else ():
        on = material["grain"].get("set") == index if material.get("grain") else False
        if on != edit.get_material_instance_static_switch_parameter_value(mi, name):
            edit.set_material_instance_static_switch_parameter_value(mi, name, on)
    over = mi.get_editor_property("base_property_overrides")
    blend = {"MASK": unreal.BlendMode.BLEND_MASKED, "BLEND": unreal.BlendMode.BLEND_TRANSLUCENT}.get(material["alpha"])
    for key, value in (("override_blend_mode", blend is not None), ("blend_mode", blend or unreal.BlendMode.BLEND_OPAQUE), ("override_two_sided", material["two_sided"]), ("two_sided", material["two_sided"]),
                       # Hair has no edge to cut at: its own material thins it.
                       ("override_opacity_mask_clip_value", material["alpha"] == "MASK" and (material.get("special") or {}).get("kind") not in ("Hair", "Fur")), ("opacity_mask_clip_value", material["cutoff"])):
        over.set_editor_property(key, value)
    mi.set_editor_property("base_property_overrides", over)
    if (material.get("special") or {}).get("kind") == "Toon":
        light_in_steps(material["special"]["Steps"])
    if named is None and (material.get("special") or {}).get("kind") == "Skin":
        profile_for(mi, material["special"])
    edit.update_material_instance(mi)
    tag(mi, "RelaySays", said)
    tag(mi, "RelayOf", body)
    used_by(mi, body)
    tag(mi, "RelayLooks", json.dumps(shown_by(mi, {"numbers": values, "maps": maps})))
    touch(mi)
    return mi


def marks():
    """The sheets of marks as materials: MI_Marks_Blood is all of a sheet, for the mesh of a level's marks, and MI_Marks_Blood_1 and on
    one mark each, for a DecalActor or for a game that throws them."""
    lies.clear()
    for sheet in ARGS.get("marks") or []:
        one = {"name": sheet["name"], "bare": True, "color": [1.0] * 4, "rough": 1.0, "metal": 1.0, "glows": [0.0] * 3, "pictures": sheet["pictures"], "dark": False, "two_sided": False, "alpha": "BLEND", "cutoff": 0.5}
        for n, cell in enumerate([sheet["special"]["Cell"]] + sheet["cells"]):
            instance(dict(one, special=dict(sheet["special"], Cell=cell)), into, sheet["name"], "%s/MI_%s%s" % (into, sheet["name"], "_%d" % n if n else ""))


def shown_by(mi, looks):
    """What an instance has now for the parameters of `looks`: whether somebody changed it since."""
    out = {"numbers": {}, "maps": {}}
    for name, value in looks["numbers"].items():
        if isinstance(value, list):
            c = edit.get_material_instance_vector_parameter_value(mi, name)
            out["numbers"][name] = [round(x, 3) for x in (c.r, c.g, c.b, c.a)]
        else:
            out["numbers"][name] = round(edit.get_material_instance_scalar_parameter_value(mi, name), 3)
    for name in looks["maps"]:
        t = edit.get_material_instance_texture_parameter_value(mi, name)
        out["maps"][name] = package(t) if t else None
    return out


def the_projects(name):
    """The project's own material for a slot the file only names: one, and no other of that name."""
    plain = name[2:] if name.startswith("M_") else name
    found = [str(d.package_name) for d in everything().all if class_name(d) in ("Material", "MaterialInstanceConstant") and str(d.asset_name) in (name, "M_" + plain, "MI_" + plain)]
    return found[0] if len(found) == 1 else None


def slots(mesh):
    """[(slot, its material's package)] in the mesh's own order."""
    out = []
    for slot in mesh.get_editor_property("static_materials" if isinstance(mesh, unreal.StaticMesh) else "materials"):
        m = slot.get_editor_property("material_interface")
        out.append((str(slot.get_editor_property("material_slot_name")), package(m) if m else None))
    return out


def put_on(mesh, wanted):
    """{slot: material}, on the mesh itself."""
    if isinstance(mesh, unreal.StaticMesh):
        for at, (slot, now) in enumerate(slots(mesh)):
            if slot in wanted and now != package(wanted[slot]):
                mesh.set_material(at, wanted[slot])
        return
    out = []
    for slot in mesh.get_editor_property("materials"):
        name = str(slot.get_editor_property("material_slot_name"))
        if name in wanted:
            slot.set_editor_property("material_interface", wanted[name])
        out.append(slot)
    mesh.set_editor_property("materials", out)


def dress(mesh, facts, folder, had):
    """Each slot its material: what stood on it stays; a new one gets the project's or an instance of ours."""
    given = ARGS.get("materials") or {}
    said = dict((m["name"], m) for m in facts["materials"])
    wanted, alike = {}, facts.get("unthrown") or {}
    for slot, now in slots(mesh):
        if slot in alike:
            continue
        nothing = now is None or now.startswith("/Engine/EngineMaterials/")
        if slot in given:
            wanted[slot] = load(given[slot], "material")
        elif had.get(slot) and asset_exists(had[slot]) and not had[slot].startswith("/Engine/EngineMaterials/"):
            if now != had[slot]:
                wanted[slot] = load(had[slot], "material")
            if short(had[slot]).startswith("MI_") and slot in said and tag(load(had[slot]), "RelaySays"):
                made = instance(said[slot], had[slot].rsplit("/", 1)[0], facts["name"], had[slot])  # ours: the file's new colours and pictures
                if made is not None and package(made) != had[slot]:
                    wanted[slot] = made
        elif nothing and slot in said:
            own = the_projects(slot) if said[slot]["bare"] and not looks(said[slot], folder)[1] else None
            if own:
                say("notes", "%s has only a name in the file: %s gets %s of the project" % (slot, short(package(mesh)), own))
                wanted[slot] = load(own, "material")
            else:
                made = instance(said[slot], folder, facts["name"])
                if made is not None:
                    wanted[slot] = made
                    if said[slot]["bare"] and looks(said[slot], folder)[1] and (said[slot].get("special") or {}).get("kind") not in DECALS:
                        say("notes", "%s is painted with the pictures beside the model, once a metre; a tile of another size wants that in its Tiling" % made.get_name())
                    if said[slot]["bare"] and not looks(said[slot], folder)[1]:
                        say("notes", "%s has only a name in the file, no picture and no colour: it is plain white. Name the project's own in materials" % slot)
    now = dict(slots(mesh))
    for slot, own in alike.items():
        if slot in now and (own in wanted or now.get(own)):
            wanted[slot] = wanted.get(own) or load(now[own], "material")
    if any(now.get(slot) != package(m) for slot, m in wanted.items()):
        put_on(mesh, wanted)
        touch(mesh)
    clear = [m["name"] for m in facts["materials"] if see_through(m)]
    sheets = [m["name"] for m in facts["materials"] if m["alpha"] == "BLEND" and (m.get("special") or {}).get("kind") not in DECALS + ("Glow",)]
    if sheets and not had:
        # Of the component, not of the mesh: only who places it can say so.
        say("notes", "%s: %s is seen through and lies over itself. Tick Sort Triangles on the component that shows it in the game, or its far folds are drawn over the near ones" % (short(package(mesh)), ", ".join(sheets)))
    if clear and isinstance(mesh, unreal.StaticMesh) and mesh.get_editor_property("nanite_settings").get_editor_property("enabled"):
        # Nanite draws nothing that is seen through, and then the whole mesh by its thinned copy.
        n = mesh.get_editor_property("nanite_settings")
        n.set_editor_property("enabled", False)
        unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_nanite_settings(mesh, n, True)
        touch(mesh)
        say("notes", "%s is without Nanite: %s is seen through. Its own model for that part gives the rest Nanite back" % (short(package(mesh)), ", ".join(clear)))


# ---- skeletons

def tree_of(skeleton):
    """Every bone of a skeleton with its parent, from the meshes made for it."""
    out = {}
    path = skeleton.get_path_name()
    for data in everything().all:
        if class_name(data) == "SkeletalMesh" and path in str(data.get_tag_value("Skeleton") or ""):
            mesh = data.get_asset()
            if mesh is not None:
                for bone, up in Skeleton(mesh).parent.items():
                    out.setdefault(bone, up)
    return out


def fits(facts, skeleton):
    """Why the file's bones do not go on this skeleton, in words; None when they do. The rule is the engine's
    (USkeleton::IsCompatibleMesh), which would ask in a window whether to throw the skeleton away."""
    tree = tree_of(skeleton)
    if not tree:
        say("notes", "no mesh uses %s, so its bones could not be compared before the import" % short(package(skeleton)))
        return None
    bones = dict((bone, up) for bone, up in facts["bones"])
    other = ["%s hangs from %s there and from %s in the file" % (bone, tree[bone] or "nothing", up or "nothing") for bone, up in bones.items() if bone in tree and tree[bone] != up]
    root = next((bone for bone, up in bones.items() if up is None), None)
    if root is not None and root not in tree:
        other.insert(0, "the file's first bone is %s, which it does not have" % root)
    if other:
        return "its bones do not go on %s: %s%s" % (short(package(skeleton)), "; ".join(other[:3]), " (and %d more)" % (len(other) - 3) if len(other) > 3 else "")
    added, gone = [b for b in bones if b not in tree], [b for b in tree if b not in bones]
    if added:
        say("notes", "%s gets new bones: %s" % (short(package(skeleton)), ", ".join(added[:8]) + (" ..." if len(added) > 8 else "")))
    if gone:
        say("notes", "%s keeps bones that are not in the file: %s" % (short(package(skeleton)), ", ".join(gone[:8]) + (" ..." if len(gone) > 8 else "")))
    return None


# ---- one model, from what is there to what the file says

def current(path, part, file_md5):
    """Whether an asset is what this part of the file makes: we said so when we brought it, and nobody has
    imported it from something else since."""
    said = tag(load(path), "RelayPart").split(" ")
    data = entry(path)
    return part is not None and said[0] == part and len(said) == 2 and any(md5 == said[1] for _, md5 in sources(data)) and not ARGS.get("all")


def mark(asset, part, file_md5):
    tag(asset, "RelayPart", "%s %s" % (part or "?", file_md5))


def match_clips(facts, had):
    """{clip of the file: the asset that is it}, and the clips of the game the file has no more."""
    assets = dict((path, data) for path, data in had.items() if class_name(data) == "AnimSequence")
    out, free = {}, dict(assets)
    for clip in facts["clips"]:
        for path in assets:
            if path in free and (tag(load(path), "RelayClip") == clip["name"] or not tag(load(path), "RelayClip") and short(path) in (clip["asset"], clip["engine"], "AS_" + clip["asset"][2:])):
                out[clip["name"]] = path
                del free[path]
                break
    # One the engine named SK_Man_Anim, because it was alone then.
    for path in [p for p in free if short(p) in (facts["name"] + "_Anim", facts["name"]) and not tag(load(p), "RelayClip")]:
        left = [clip for clip in facts["clips"] if clip["name"] not in out]
        near = left if len(left) == 1 and len(facts["clips"]) == 1 else [clip for clip in left if abs(clip["seconds"] - anim_length(load(path))) < 0.05]
        if len(near) == 1:
            out[near[0]["name"]] = path
            del free[path]
        elif left:
            say("notes", "%s was the file's only clip, and which of %s it is cannot be told: it stays as it is" % (short(path), ", ".join(clip["name"] for clip in left)))
    return out, sorted(free)


def model(facts, had):
    file, md5, name = facts["file"], facts["md5"], facts["name"]
    if facts.get("reads"):
        READS[file] = facts["reads"]
    meshes = [p for p, d in had.items() if class_name(d) in ("StaticMesh", "SkeletalMesh")]
    main = next((p for p in meshes if short(p) == name), meshes[0] if len(meshes) == 1 else None)
    folder = main.rsplit("/", 1)[0] if main else into
    if main and folder != into:
        say("notes", "%s lies in %s and is renewed there" % (name, folder))
    want_kind = {"static": "StaticMesh", "skeletal": "SkeletalMesh"}[facts["kind"]]
    path = main or "%s/%s" % (folder, name)
    if asset_exists(path):
        if not main:
            return "%s is there already and was not made from %s. Nothing of the file was imported: give another folder, or move that one away in the editor" % (path, os.path.basename(file))
        if class_name(entry(path)) != want_kind:
            return "%s is a %s and the file now holds a %s. Nothing of the file was imported: what refers to the old one cannot take the new one. Give it another name" % (path, class_name(entry(path)), want_kind)
    on = wearer() if facts["kind"] == "skeletal" or ARGS.get("on") else None
    why = worn_wrong(facts, on) if on else None
    if why:
        return why + ". Nothing of the file was imported"
    skeleton = load(ARGS["skeleton"], "skeleton") if ARGS.get("skeleton") else on
    if skeleton is not None and kind(skeleton) == "SkeletalMesh":
        skeleton = skeleton.get_editor_property("skeleton")
    clips, gone = match_clips(facts, had)
    if facts["bones"]:
        own = load(main).get_editor_property("skeleton") if main else next((load(p).get_editor_property("skeleton") for p in clips.values()), None)
        if own is not None and skeleton is not None and own != skeleton:
            return "%s is on %s, and this call names %s. Nothing of the file was imported: its clips are of the first one. Leave skeleton out, or bring it under another name" % (name, package(own), package(skeleton))
        if own is None and skeleton is None and asset_exists(path + "_Skeleton"):
            own = load(path + "_Skeleton")
        skeleton = skeleton or own
        why = fits(facts, skeleton) if skeleton is not None and on is None else None
        if why:
            return "%s. Nothing of the file was imported. Give the bones back the parents they had and hang new ones below them; or bring it under another name, which makes a skeleton and clips of its own" % why

    todo, fresh = [], main is None
    mesh_had = {}
    if main:
        mesh_had = dict(slots(load(main)))
        todo.append((main, name, facts["part"], None))
    for clip in facts["clips"]:
        if clip["name"] in clips:
            todo.append((clips[clip["name"]], clip["name"], clip["part"], clip["name"]))
        else:
            fresh = True
    renamed, mine = own_pictures(facts, had, folder)
    for picture in facts["pictures"]:
        if picture["name"] in mine:
            todo.append((mine[picture["name"]], picture["name"], picture["part"], None))
        elif not asset_exists(lies[picture["name"]]):
            fresh = True
    for p, d in had.items():
        # Materials the engine made of the file, before this tool did it.
        if class_name(d) in ("Material", "MaterialInstanceConstant") and short(p) in [m["name"] for m in facts["materials"]]:
            todo.append((p, short(p), hashlib.md5(json.dumps(next(m for m in facts["materials"] if m["name"] == short(p)), sort_keys=True).encode()).hexdigest(), None))
    changed = False
    for at, label, part, clip in todo:
        if current(at, part, md5):
            answer["unchanged"].append(short(at))
            continue
        why = renew(at, label, file)
        if why:
            say("failed", "%s: %s" % (short(at), why))
            if at == main:
                return None  # clips of bones that did not come would be wrong
            continue
        mark(load(at), part, md5)
        if clip:
            tag(load(at), "RelayClip", clip)
        changed = changed or at == main
        answer["renewed"].append(short(at))
    made = []
    if fresh:
        engine_named = any(short(p) == clip["engine"] for clip in facts["clips"] for p in [clips.get(clip["name"], "")])
        names = dict((clip["name"], clip["engine"] if engine_named else clip["asset"]) for clip in facts["clips"])
        there = dict((short(p), p) for p in list(had) + [t[0] for t in todo])
        for clip, p in clips.items():
            names[clip] = short(p)
        names.update(renamed)
        there.update((name, p) for name, p in lies.items() if asset_exists(p))
        if main and want_kind == "SkeletalMesh" and load(main).get_editor_property("physics_asset"):
            there[name + "_PhysicsAsset"] = package(load(main).get_editor_property("physics_asset"))
        if skeleton is not None:
            there[name + "_Skeleton"] = package(skeleton)
        # What stands in many copies is Nanite's however small it is.
        nanite = ARGS["nanite"] if ARGS.get("nanite") is not None else (facts["triangles"] >= 10000 and not facts.get("stood_for") or facts.get("strewn")) and not facts.get("far") and not any(see_through(m) or strips(m) for m in facts["materials"])
        if want_kind == "StaticMesh" and ARGS.get("nanite") is None and facts["triangles"] >= 10000 and not facts["lods"] and any(strips(m) for m in facts["materials"]):
            say("notes", "%s has hair as strips, so it is not Nanite, and it has no LODs: write(far=[.5, .2, .05]) gives it some, or all its %d triangles are drawn at any distance" % (name, facts["triangles"]))
        made = bring_new(file, folder, plain_pipeline(skeleton, nanite, facts.get("one"), on is not None), names, there)
        parts = dict((names[clip["name"]], (clip["part"], clip["name"])) for clip in facts["clips"])
        parts.update((short(lies[picture["name"]]), (picture["part"], None)) for picture in facts["pictures"])
        parts[name] = (facts["part"], None)
        for asset in made:
            part, clip = parts.get(asset.get_name(), (None, None))
            mark(asset, part, md5)
            if clip:
                tag(asset, "RelayClip", clip)
                clips[clip] = package(asset)
    for p in gone:
        say("gone_from_file", "%s is not in %s any more. It stays: ue_assets refs says who uses it" % (short(p), os.path.basename(file)))

    fresh_names = set(asset.get_name() for asset in made)
    square = set(name for m in facts["materials"] if m.get("crisp") for name in m["pictures"].values() if name)
    for picture in facts["pictures"]:
        at = lies[picture["name"]]
        if asset_exists(at):
            new = short(at) in fresh_names
            if new or picture["name"] in mine:
                used_by(load(at), facts["name"])
                if tag(load(at), "RelayPicture") != picture["name"]:
                    tag(load(at), "RelayPicture", picture["name"])
            texture_as(load(at), picture["role"], new)
            if picture["name"] in square and new:
                squares(load(at))
            if picture.get("holes"):
                holes_kept(load(at), picture["holes"])
    mesh = unreal.load_asset(path) if asset_exists(path) else None
    if mesh is None:
        say("failed", "%s: the import made no mesh of that name" % name)
        return None
    if name in fresh_names and want_kind == "StaticMesh":
        whole_shadow(mesh, facts)
        grown_mesh(mesh, facts)
    elif name in fresh_names and any((m.get("grain") or {}).get("second") for m in facts["materials"]):
        # Threads by the second set of UVs, in metres (art_grown.py has the same of a still thing).
        by = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
        build = by.get_lod_build_settings(mesh, 0)
        build.set_editor_property("use_full_precision_u_vs", True)
        by.set_lod_build_settings(mesh, 0, build)
    if facts["lods"] and (name in fresh_names or changed):
        sparser(mesh, facts["lods"])
    dress(mesh, facts, folder, mesh_had)
    if want_kind == "StaticMesh" and (name in fresh_names or changed):
        sockets_stand(mesh, facts.get("sockets_stand") or {})
    check_mesh(mesh, facts)
    if name in fresh_names or changed:
        strips_throw(mesh, facts)
    ragdoll(mesh, facts, name in fresh_names)
    strands(mesh, facts, folder)
    swinging(mesh, facts, folder, name in fresh_names or changed)
    worn(mesh, on, facts, folder)
    burning(mesh, facts, folder)
    for clip in facts["clips"]:
        at = clips.get(clip["name"])
        if at and asset_exists(at) and short(at) not in [f.split(":")[0] for f in answer["failed"]]:
            check_clip(load(at), clip, facts, mesh)
            if clip.get("loop"):
                load(at).set_editor_property("loop", True)
            if clip.get("events") and (short(at) in fresh_names or short(at) in answer["renewed"]):
                tell(load(at), clip["events"])
    return None


def tell(clip, events):
    """What the file says happens in a clip, where the game finds it: a foot that lands is a sync marker of its
    bone's name, and all else (hit, a cue) a curve of its name that is 1 while it lasts, a moment for a frame."""
    lib, track, curves = unreal.AnimationLibrary, "Relay", {}
    try:
        if lib.is_valid_anim_notify_track_name(clip, track):
            lib.remove_animation_sync_markers_by_track(clip, track)
        else:
            lib.add_animation_notify_track(clip, track)
        for event in events:
            if event["name"] == "footstep":
                lib.add_animation_sync_marker(clip, event.get("bone") or "footstep", event["t"], track)
            else:
                curves.setdefault(event["name"], []).append((event["t"], event["t"] + max(event.get("long") or 0.0, 0.034)))
        for name, spans in curves.items():
            if lib.does_curve_exist(clip, name, unreal.RawCurveTrackTypes.RCT_FLOAT):
                lib.remove_curve(clip, name)
            lib.add_curve(clip, name, unreal.RawCurveTrackTypes.RCT_FLOAT)
            keys = [(0.0, 0.0)] if spans[0][0] > 0.002 else []
            for a, z in spans:
                keys += [(max(a - 0.001, 0.0), 0.0), (a, 1.0), (z, 1.0), (z + 0.001, 0.0)]
            lib.add_float_curve_keys(clip, name, [t for t, _ in keys], [much for _, much in keys])
        checked[clip.get_name()]["events"] = len(events)
    except Exception as why:
        say("notes", "%s: its events (%s) could not be put on it: %s" % (clip.get_name(), ", ".join(sorted(set(e["name"] for e in events))), why))


def whole_shadow(mesh, facts):
    """Light and ray tracing see the plain copy of a Nanite mesh; thinned out, it stands proud of the surface
    and throws dark drops on it."""
    n = mesh.get_editor_property("nanite_settings")
    if n.get_editor_property("enabled") and facts["triangles"] <= 200000 and not facts.get("strewn"):
        n.set_editor_property("fallback_target", unreal.NaniteFallbackTarget.PERCENT_TRIANGLES)
        n.set_editor_property("fallback_percent_triangles", 1.0)
        unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_nanite_settings(mesh, n, True)


def sparser(mesh, files):
    subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) if isinstance(mesh, unreal.StaticMesh) else unreal.SkeletalMeshEditorSubsystem
    for at, file in enumerate(files):
        if subsystem.import_lod(mesh, at + 1, file) != at + 1:
            wrong(mesh, "its LOD %d did not come from %s" % (at + 1, os.path.basename(file)))
    # A still mesh's the engine puts at .75, .56 and .42 of the screen, where a twentieth of the triangles is seen for what it is; a body's at these.
    if isinstance(mesh, unreal.StaticMesh) and not subsystem.set_lod_screen_sizes(mesh, [0.5 ** at for at in range(1 + len(files))]):
        say("notes", "%s: how large on the screen each of its LODs is drawn could not be set; the engine's own guess is early" % short(package(mesh)))


def strips_throw(mesh, facts):
    """The strips of a coat that were given a slot of their own throw no shadow, at any LOD: a third of them throws the coat's."""
    alike, still = facts.get("unthrown") or {}, isinstance(mesh, unreal.StaticMesh)
    if not alike:
        return
    by = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem if still else unreal.SkeletalMeshEditorSubsystem)
    names, left = [name for name, _ in slots(mesh)], 0
    for lod in range(1 + len(facts["lods"])):
        for section in range(mesh.get_num_sections(lod) if still else by.get_num_sections(mesh, lod)):
            slot = by.get_lod_material_slot(mesh, lod, section)
            if 0 <= slot < len(names) and names[slot] in alike:
                by.enable_section_cast_shadow(mesh, False, lod, section) if still else by.set_section_cast_shadow(mesh, lod, section, False)
                left += 1
    if left:
        touch(mesh)
        checked[mesh.get_name()]["fur_shadow"] = "a third of its strips throws it"


# ---- held against the file

def sockets_stand(mesh, stand):
    """Turns each socket as the file has it. The engine's own import lays its change of axes over them: a socket that is not
    turned at all came out by -90 degrees and mirrored, and so would whatever is hung there."""
    for name, said in stand.items():
        socket = mesh.find_socket(name)
        if socket:
            socket.set_editor_property("relative_rotation", unreal.Quat(*said["turn"]).rotator())
            socket.set_editor_property("relative_scale", unreal.Vector(*said["scale"]))


def check_mesh(mesh, facts):
    bounds = mesh.get_bounds()
    size, low = mul(vec(bounds.box_extent), 2.0), sub(vec(bounds.origin), vec(bounds.box_extent))
    slack = max(1.0, 0.02 * max(facts["size_cm"]))
    if max(abs(a - b) for a, b in zip(size, facts["size_cm"])) > slack:
        times = max(size) / max(max(facts["size_cm"]), 1e-6)
        wrong(mesh, "it is %s cm in the game and %s cm in the file%s" % (rnd(size), rnd(facts["size_cm"]), ", %.4g times as large" % times if times > 1.5 or times < 0.67 else ""))
    elif max(abs(a - b) for a, b in zip(low, facts["low_cm"])) > slack:
        wrong(mesh, "it lies %s cm from where the file has it" % rnd(sub(low, facts["low_cm"])))
    found = {"size_cm": rnd(size)}
    if isinstance(mesh, unreal.StaticMesh):
        sub_ = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        hulls = sub_.get_convex_collision_count(mesh) + sub_.get_simple_collision_count(mesh)
        found["collision"] = hulls
        if facts["hulls"] and hulls < facts["hulls"]:
            wrong(mesh, "%d of the file's %d collision pieces came" % (hulls, facts["hulls"]))
        if mesh.get_num_lods() < 1 + len(facts["lods"]):
            wrong(mesh, "it has %d LODs and the files %d" % (mesh.get_num_lods(), 1 + len(facts["lods"])))
    else:
        bones = Skeleton(mesh)
        found["bones"] = len(bones.names)
        missing = [bone for bone, _ in facts["bones"] if bone not in bones.index]
        if missing:
            wrong(mesh, "%d bones of the file are missing: %s" % (len(missing), ", ".join(missing[:6])))
        if mesh.get_editor_property("skeleton") is None:
            wrong(mesh, "it has no skeleton")
        if facts["morphs"]:
            faces = set(str(n) for n in mesh.get_all_morph_target_names())
            left = [face for face in facts["morphs"] if face not in faces]
            found["faces"] = len(faces)
            if left:
                wrong(mesh, "%d face shapes of the file are missing: %s" % (len(left), ", ".join(left[:6])))
    left = [name for name in facts["sockets"] if mesh.find_socket(name) is None]
    if left:
        wrong(mesh, "sockets of the file are missing: %s" % ", ".join(left[:6]))
    bare = [slot for slot, m in slots(mesh) if m is None or m.startswith("/Engine/EngineMaterials/")]
    if bare:
        wrong(mesh, "no material on %s" % ", ".join(bare))
    unknown = [slot for slot in facts["slots"] if slot not in dict(slots(mesh))]
    if unknown:
        wrong(mesh, "the file's slots %s are not on it" % ", ".join(unknown))
    found["materials"] = dict((slot, short(m) if m else None) for slot, m in slots(mesh))
    checked[mesh.get_name()] = found


def check_clip(clip, said, facts, mesh):
    """Its length, and where the bones are at the first moment, the middle and the last."""
    name, length_ = clip.get_name(), anim_length(clip)
    if abs(length_ - said["seconds"]) > 0.05:
        wrong(clip, "it lasts %.2f s in the game and %.2f s in the file" % (length_, said["seconds"]))
        return
    if mesh.get_editor_property("skeleton") != clip.get_editor_property("skeleton"):
        wrong(clip, "it is of another skeleton than %s" % mesh.get_name())
        return
    skel, far = Skeleton(mesh), (0.0, None, 0.0)
    for pose in said["poses"]:
        stands = skel.component_pose(skel.local_pose(clip, pose["t"], raw=True))
        for bone, at in zip(facts["looked"], pose["at"]):
            if bone in stands:
                d = length(sub(stands[bone][0], at))
                if d > far[0]:
                    far = (d, bone, pose["t"])
    checked[name] = {"seconds": round(length_, 2), "farthest_cm": round(far[0], 2)}
    curves = set(str(c) for c in unreal.AnimationLibrary.get_animation_curve_names(clip, unreal.RawCurveTrackTypes.RCT_FLOAT)) if said["faces"] else set()
    for face, at, much in said["faces"]:
        has = unreal.AnimationLibrary.get_float_value_at_time(clip, face, at) if face in curves else None
        if has is None or abs(has - much) > 0.05:
            wrong(clip, "the face shape %s is %s at %.2f s and %.2f in the file" % (face, "not moved" if has is None else "%.2f" % has, at, much))
    if said["faces"]:
        checked[name]["faces"] = len(said["faces"])
    if far[0] > max(1.0, 0.01 * max(facts["size_cm"] or [0])):
        wrong(clip, "at %.2f s %s is %.1f cm from where the file has it" % (far[2], far[1], far[0]))


# ---- all of it

checked = {}
models, pictures = ARGS["models"], ARGS["pictures"]
founds = {}
for facts in models:
    names = set([facts["name"], facts["name"] + "_Anim"] + [p["name"] for p in facts["pictures"]] + [m["name"] for m in facts["materials"]] + [n for c in facts["clips"] for n in (c["asset"], c["engine"])])
    founds[facts["name"]] = made_from(facts["file"], names)
ahead = set("%s/%s" % (into, n) for facts in models for n in [facts["name"], facts["name"] + "_Skeleton", facts["name"] + "_PhysicsAsset"] + [p["name"] for p in facts["pictures"]] + [c["asset"] for c in facts["clips"]])
ahead |= set("%s/%s" % (into, p["name"]) for p in pictures) | set(p for found in founds.values() for p in found)
open_the_map()
hold = Hold(ahead)

for picture in pictures:
    had = made_from(picture["file"], {picture["name"]})
    at = next(iter(had), "%s/%s" % (into, picture["name"]))
    if asset_exists(at):
        if not had:
            say("failed", "%s is there already and was not made from %s; it was left as it is" % (at, os.path.basename(picture["file"])))
            continue
        if current(at, picture["part"], picture["part"]):
            answer["unchanged"].append(picture["name"])
        else:
            why = renew(at, picture["name"], picture["file"])
            if why:
                say("failed", "%s: %s" % (picture["name"], why))
                continue
            answer["renewed"].append(picture["name"])
            mark(load(at), picture["part"], picture["part"])
        texture_as(load(at), picture["role"], False, picture.get("grain"))
        continue
    for asset in bring_new(picture["file"], into, plain_pipeline()):
        mark(asset, picture["part"], picture["part"])
        texture_as(asset, picture["role"], True, picture.get("grain"))
for facts in models:
    why = model(facts, founds[facts["name"]])
    if why:
        say("failed", "%s: %s" % (facts["name"], why))
marks()
stands_far(models)
lands()
places()
effects()
finish_compiling()
hold.look()
beside(hold)

fine = not unsure and not answer["lost"] or ARGS.get("save_anyway")
saved, unsaved = [], []
for path, asset in sorted(touched.items()):
    (saved if fine and save_asset(asset) else unsaved).append(path)
if fine:
    keep_the_map()
if unsaved:
    answer["not_saved"] = unsaved
    say("notes", "Not saved, because of what is wrong or lost: on the disk they are as they were before. Look; then save_anyway: true, or quit the editor without saving (ue_editor quit, save: false) to have the old ones back" if not fine
        else "The engine could not save these: they are changed in the open editor alone")
effects_awake(saved)
answer["ok"] = not (answer["lost"] or answer["wrong"] or answer["failed"] or unsaved)
answer.update(into=into, checked=checked, saved=len(saved), editor_s=round(time.time() - started, 1),
              show=[{"class": kind(a), "path": p} for p, a in sorted(touched.items()) if kind(a) in ("StaticMesh", "SkeletalMesh")])
order = ["lost", "empty_before", "wrong", "failed", "not_saved", "ok", "into", "new", "renewed", "unchanged", "gone_from_file", "holds", "checked", "kept", "notes", "saved", "editor_s", "show"]
emit(dict((key, answer[key]) for key in order if key in answer and answer[key] not in ([], {})))

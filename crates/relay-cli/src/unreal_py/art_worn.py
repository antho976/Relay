# ue_model with `art` and `on`: what is worn on a body that is in the game already, a MetaHuman's above all.
# It hangs on that body's own skeleton, by its bones' names, and gets none of its own. Three things come of it:
#   SK_X         the outfit
#   SKM_B_X      a copy of the body without what the outfit hides, every LOD of it, by the picture relay_art's
#                write(hides=) put beside the file, in the body's uv: black is hidden. The body itself is never touched
#   BP_X         both in one actor, the outfit led by the body's pose. Which component leads is kept in no asset
#                (LeaderPoseComponent is not saved), so its construction script says it each time.
import struct, zlib


def wearer():
    """The body it is worn on, or None."""
    if not ARGS.get("on"):
        return None
    on = load(ARGS["on"], "mesh")
    if kind(on) != "SkeletalMesh":
        raise RuntimeError("on: %s is a %s, and what is worn goes on a skeletal mesh" % (ARGS["on"], kind(on)))
    return on


def worn_wrong(facts, on):
    """Why the file cannot be worn by that body, in words, or None. Asked before anything is imported."""
    if not facts["bones"]:
        return "it hangs on no bones, so it would stand still while %s walks. Give them to it: body = ra.read(the .glb of that body); piece = piece.hung(body, whole=False) for cloth, piece.hung(body, \"spine_05\") for a plate" % on.get_name()
    body = Skeleton(on)
    strange = [b for b, _ in facts["bones"] if b not in body.index]
    other = ["%s hangs from %s there and from %s in the file" % (b, body.parent[b] or "nothing", up or "nothing") for b, up in facts["bones"] if b in body.index and body.parent[b] != up]
    if strange or other:
        return "its bones are not those of %s: %s. Hang it on that body itself: ue_model {asset: \"%s\", to: \"art/body.glb\"}, body = ra.read(..), piece.hung(body)" % (
            on.get_name(), "; ".join((["it has no %s" % ", ".join(strange[:4])] if strange else []) + other[:3]), package(on))
    return None


def worn_rest(mesh, on):
    """Whether both stand alike at rest: of two bodies with the same bones one may be a head taller."""
    a, b = Skeleton(mesh), Skeleton(on)
    a, b = a.component_pose(a.ref_local), b.component_pose(b.ref_local)
    off = sorted(((length(sub(a[n][0], b[n][0])), n) for n in a if n in b), reverse=True)
    if off and off[0][0] > 0.2:
        wrong(mesh, "it was made for another body than %s: at rest %s stands %.2g cm from where that one has it, and it would sit there wrongly in every pose. Make it on this body: ue_model {asset: \"%s\", to: ..}" % (on.get_name(), off[0][1], off[0][0], package(on)))
    return round(off[0][0], 3) if off else 0


def black_of(file):
    """(wide, high, rows) of a grey or coloured 8 bit PNG, the first channel of each point: the editor's Python has no picture library."""
    data = open(file, "rb").read()
    at, head, packed = 8, None, b""
    while at < len(data):
        size, name = struct.unpack(">I4s", data[at:at + 8])
        if name == b"IHDR":
            head = struct.unpack(">IIBBBBB", data[at + 8:at + 21])
        elif name == b"IDAT":
            packed += data[at + 8:at + 8 + size]
        at += 12 + size
    wide, high, deep, sort, _, _, laced = head
    if deep != 8 or laced or sort not in (0, 2, 4, 6):
        raise RuntimeError("%s is no plain picture of 8 bits a channel; write(hides=) of relay_art makes one that is" % os.path.basename(file))
    each = {0: 1, 2: 3, 4: 2, 6: 4}[sort]
    raw, step, last, rows = zlib.decompress(packed), wide * each, bytearray(wide * each), []
    for y in range(high):
        how, row = raw[y * (step + 1)], bytearray(raw[y * (step + 1) + 1:(y + 1) * (step + 1)])
        if how:
            for i in range(step):
                a, b, c = row[i - each] if i >= each else 0, last[i], last[i - each] if i >= each else 0
                if how == 4:
                    p = a + b - c
                    guess = min((abs(p - a), 0, a), (abs(p - b), 1, b), (abs(p - c), 2, c))[2]
                else:
                    guess = {1: a, 2: b, 3: (a + b) // 2}[how]
                row[i] = (row[i] + guess) & 255
        rows.append(bytes(row[::each]))
        last = row
    return wide, high, rows


def worn_hidden(on, facts, folder):
    """The copy of the body without what is hidden, made or made again; None when there is no picture of it."""
    file = facts.get("hides")
    if not file:
        say("notes", "nothing of %s is hidden under it, and skin may come through where the two lie close: skin = body.under(the pieces), then write(.., hides=skin)" % on.get_name())
        return None
    if not hasattr(unreal, "GeometryScript_AssetUtils"):
        wrong(on, "what lies under the outfit could not be hidden: the engine's GeometryScripting plugin is off in this project. Turn it on in the .uproject and start the editor again")
        return None
    path = "%s/%s_%s" % (folder, on.get_name(), re.sub("^SKM?_", "", facts["name"]))
    part = "%s %s" % (package(on), hashlib.md5(open(file, "rb").read()).hexdigest())
    if asset_exists(path):
        copy = load(path)
        if not tag(copy, "RelayHides"):
            say("failed", "%s is there and is not from here, so nothing was hidden" % path)
            return None
        if tag(copy, "RelayHides") == part and not ARGS.get("all"):
            answer["unchanged"].append(short(path))
            return copy
        answer["renewed"].append(short(path))
    else:
        copy = lib.duplicate_asset(package(on), path)
        say("new", short(path))
    wide, high, rows = black_of(file)
    by, assets, ask = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem), unreal.GeometryScript_AssetUtils, unreal.GeometryScript_MeshQueries
    left = []
    for level in range(by.get_lod_count(on)):
        mesh, read_, write_ = unreal.DynamicMesh(), unreal.GeometryScriptMeshReadLOD(), unreal.GeometryScriptMeshWriteLOD()
        read_.set_editor_property("lod_type", unreal.GeometryScriptLODType.SOURCE_MODEL)
        read_.set_editor_property("lod_index", level)
        write_.set_editor_property("lod_index", level)
        _, came = assets.copy_mesh_from_skeletal_mesh(on, mesh, unreal.GeometryScriptCopyMeshFromAssetOptions(), read_)
        if came != unreal.GeometryScriptOutcomePins.SUCCESS:
            wrong(copy, "LOD %d of %s could not be read, and nothing is hidden in it" % (level, on.get_name()))
            continue
        gone, whole = [], mesh.get_triangle_count()
        for t in range(ask.get_num_triangle_i_ds(mesh)):
            if not ask.is_valid_triangle_id(mesh, t):
                continue
            a, b, c, has = ask.get_triangle_u_vs(mesh, 0, t)
            if not has:
                continue
            # Its middle and a way towards each corner: a sparser LOD has triangles that are half hidden, and they stay.
            m = ((a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3)
            dots = [m] + [(m[0] + (p.x - m[0]) * .7, m[1] + (p.y - m[1]) * .7) for p in (a, b, c)]
            if all(rows[min(int(v % 1.0 * high), high - 1)][min(int(u % 1.0 * wide), wide - 1)] < 26 for u, v in dots):
                gone.append(t)
        if len(gone) == whole:
            gone.pop()  # a LOD without a triangle is none
        unreal.GeometryScript_MeshEdits.delete_triangles_from_mesh(mesh, unreal.GeometryScript_List.convert_array_to_index_list(gone, unreal.GeometryScriptIndexType.TRIANGLE))
        _, went = assets.copy_mesh_to_skeletal_mesh(mesh, copy, unreal.GeometryScriptCopyMeshToAssetOptions(), write_)
        if went != unreal.GeometryScriptOutcomePins.SUCCESS:
            wrong(copy, "LOD %d could not be written without what is hidden" % level)
        left.append("%d of %d" % (whole - len(gone), whole))
    tag(copy, "RelayHides", part)
    touch(copy)
    checked[copy.get_name()] = {"triangles_left": left}
    return copy


def worn_whole(mesh, body, facts, folder):
    """BP_X, once: afterwards it is the game's own."""
    path = "%s/BP_%s" % (folder, re.sub("^SKM?_", "", facts["name"]))
    if asset_exists(path):
        answer["unchanged"].append(short(path))
        return path
    edit_, by, of = unreal.BlueprintEditorLibrary, unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem), unreal.SubobjectDataBlueprintFunctionLibrary
    if not hasattr(edit_, "create_node_from_reference"):
        say("notes", "No Blueprint was made: this Unreal has no way for a script to write its graph, 5.9 has. In your own: the outfit under the body, and Set Leader Pose Component of it, to the body, in the construction script")
        return None
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", unreal.Actor)
    bp = tools.create_asset(short(path), folder, unreal.Blueprint, factory)

    def part(name, under, shows):
        ask = unreal.AddNewSubobjectParams()
        for key, value in dict(parent_handle=under, new_class=unreal.SkeletalMeshComponent, blueprint_context=bp).items():
            ask.set_editor_property(key, value)
        handle, why = by.add_new_subobject(ask)
        if not of.is_handle_valid(handle):
            raise RuntimeError("no %s could be added to %s: %s" % (name, short(path), why))
        by.rename_subobject(handle, name)
        of.get_object_for_blueprint(of.get_data(handle), bp).set_editor_property("skeletal_mesh_asset", shows)
        return handle

    outfit_ = part("Outfit", part("Body", by.k2_gather_subobject_data_for_blueprint(bp)[0], body), mesh)
    # It has no pose of its own to go on with; what of it swings does not while nobody sees it, and begins from the body's pose when seen again.
    of.get_object_for_blueprint(of.get_data(outfit_), bp).set_editor_property("visibility_based_anim_tick_option", unreal.VisibilityBasedAnimTickOption.ONLY_TICK_POSE_WHEN_RENDERED)
    edit_.compile_blueprint(bp)
    graph = edit_.find_graph(bp, "UserConstructionScript")
    leads, outfit, wears = (edit_.create_node_from_reference(graph, what, unreal.Vector2D(x, y)) for what, x, y in (("SkinnedMeshComponent.SetLeaderPoseComponent", 400, 0), ("self.Outfit", 100, 120), ("self.Body", 100, 220)))
    entry = next(iter(n for n in graph.get_graph_nodes() if "FunctionEntry" in kind(n)), None) if hasattr(graph, "get_graph_nodes") else None
    if entry is None:
        entry = next((n for n in (unreal.find_object(graph, "K2Node_FunctionEntry_%d" % i) for i in range(4)) if n), None)
    joined = all(node is not None for node in (leads, outfit, wears, entry)) and all([
        edit_.find_then_pin(entry).try_create_connection(edit_.find_execute_pin(leads)),
        edit_.find_output_pin(outfit, "Outfit").try_create_connection(edit_.find_self_pin(leads)),
        edit_.find_output_pin(wears, "Body").try_create_connection(edit_.find_input_pin(leads, "NewLeaderBoneComponent"))])
    fine_ = edit_.compile_blueprint(bp)
    touch(bp)
    say("new", short(path))
    if not joined or fine_ is False:
        wrong(bp, "its construction script does not say that the body leads the outfit: put Set Leader Pose Component there by hand, target Outfit, new leader Body")
    return path


def worn(mesh, on, facts, folder):
    if on is None:
        return
    off = worn_rest(mesh, on)
    body = worn_hidden(on, facts, folder)
    path = worn_whole(mesh, body or on, facts, folder)
    checked.setdefault(mesh.get_name(), {})["worn_by"] = {"body": package(on), "rest_off_cm": off}
    if path:
        say("notes", "%s is %s in it, moving as one: give clips and animation Blueprints to its component Body alone. On a character of your own: this outfit as a component under its body, Set Leader Pose Component of it to that body%s" % (
            short(path), on.get_name(), ", and %s in the body's place" % body.get_name() if body else ""))

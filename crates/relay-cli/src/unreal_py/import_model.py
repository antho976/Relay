# A model drawn on Relay's Design tab, made (or made again) as a static mesh of the game: one mesh
# with a material instance for each of its colours, all in one folder. What was changed in Unreal
# since is not lost: a mesh whose shape was edited, or that Relay did not make, is refused unless
# `replace`; a colour or a material somebody changed stays as they left it.
import hashlib, time

into, name = ARGS["into"].rstrip("/"), ARGS["name"]
package = into + "/" + name
PARENT = "/Game/Relay/M_DrawnModel"
lib = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
meshes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)


def tag(asset, key, value=None):
    if value is None:
        return str(lib.get_metadata_tag(asset, key) or "")
    lib.set_metadata_tag(asset, key, value)


def shape(mesh):
    """What tells one geometry from another: every corner's place, or 20,000 of them."""
    of = mesh.get_static_mesh_description(0)
    count = of.get_vertex_count()
    said = hashlib.sha1(("%d %d %d" % (mesh.get_num_lods(), count, of.get_triangle_count())).encode())
    for at in range(0, count, max(1, count // 20000)):
        p = of.get_vertex_position(unreal.VertexID(at))
        said.update(("%.2f %.2f %.2f;" % (p.x, p.y, p.z)).encode())
    return said.hexdigest()


def slots(mesh):
    out = {}
    for slot in mesh.get_editor_property("static_materials"):
        m = slot.get_editor_property("material_interface")
        out[str(slot.get_editor_property("material_slot_name"))] = m.get_path_name().split(".")[0] if m else None
    return out


def collision(mesh):
    return "%d %d" % (meshes.get_simple_collision_count(mesh), meshes.get_convex_collision_count(mesh))


def parent():
    """The one material every drawn model's colours are instances of."""
    if asset_exists(PARENT):
        return load(PARENT, "material")
    folder, called = PARENT.rsplit("/", 1)
    made = tools.create_asset(called, folder, unreal.Material, unreal.MaterialFactoryNew())
    edit = unreal.MaterialEditingLibrary
    color = edit.create_material_expression(made, unreal.MaterialExpressionVectorParameter, -400, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    edit.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    for at, (called, value, onto) in enumerate((("Roughness", 0.7, unreal.MaterialProperty.MP_ROUGHNESS), ("Metallic", 0.0, unreal.MaterialProperty.MP_METALLIC))):
        number = edit.create_material_expression(made, unreal.MaterialExpressionScalarParameter, -400, 220 + 120 * at)
        number.set_editor_property("parameter_name", called)
        number.set_editor_property("default_value", value)
        edit.connect_material_property(number, "", onto)
    edit.recompile_material(made)
    save_asset(made)
    return made


def same(a, b):
    return all(abs(x - y) < 0.002 for x, y in zip(a, b))


def paint(slot, linear):
    """The instance for one colour: made, given its new colour, or left as somebody changed it."""
    path = into + "/MI_" + slot[len("M_"):]
    edit = unreal.MaterialEditingLibrary
    if asset_exists(path):
        made = load(path, "material instance")
        if not isinstance(made, unreal.MaterialInstanceConstant):
            raise RuntimeError("%s is there already and is no material instance; give the model another name" % path)
        now = edit.get_material_instance_vector_parameter_value(made, "Color")
        last = tag(made, "RelayColor")
        if not last or not same((now.r, now.g, now.b), [float(n) for n in last.split()]):
            return path, "kept"
        if same([float(n) for n in last.split()], linear):
            return path, "same"
    else:
        made = tools.create_asset(path.rsplit("/", 1)[1], into, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        edit.set_material_instance_parent(made, parent())
    edit.set_material_instance_vector_parameter_value(made, "Color", unreal.LinearColor(linear[0], linear[1], linear[2], 1.0))
    edit.update_material_instance(made)
    tag(made, "RelayColor", "%.5f %.5f %.5f" % tuple(linear))
    save_asset(made)
    return path, "set"


def bring(collides):
    """The file as a mesh of this name in this folder, with no materials of its own."""
    asked = unreal.InterchangeGenericAssetsPipeline()
    asked.set_editor_property("asset_type_sub_folders", False)
    asked.set_editor_property("scene_name_sub_folder", False)
    asked.get_editor_property("material_pipeline").set_editor_property("import_materials", False)
    asked.get_editor_property("material_pipeline").get_editor_property("texture_pipeline").set_editor_property("import_textures", False)
    if not collides:
        asked.get_editor_property("mesh_pipeline").set_editor_property("collision", False)
    over = unreal.InterchangePipelineStackOverride()
    over.add_pipeline(asked)
    task = unreal.AssetImportTask()
    for key, value in dict(filename=ARGS["file"], destination_path=into, destination_name=name, automated=True, replace_existing=True, save=False, options=over).items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    return [str(p) for p in task.get_editor_property("imported_object_paths")]


had, mine, kept = {}, {}, []
collides = True
again = asset_exists(package)
if again:
    old = load(package)
    if not isinstance(old, unreal.StaticMesh):
        raise RuntimeError("%s is there already and is a %s; give another name" % (package, old.get_class().get_name()))
    last = tag(old, "RelayShape")
    had, mine = slots(old), json.loads(tag(old, "RelayMaterials") or "{}")
    if not ARGS.get("replace"):
        if not last:
            raise RuntimeError("%s is there already and was not made from a Relay design. Nothing was changed. Ask the person before you replace it (replace: true), or give another name" % package)
        if last != shape(old):
            raise RuntimeError("%s was edited in Unreal since it last came from Relay, and making it again would lose that. Nothing was changed. Ask the person: replace: true takes the design's shape, another name keeps both" % package)
    if last and tag(old, "RelayCollision") != collision(old):
        collides = False
        kept.append("the collision made for it in Unreal stays, for the shape it had")

started = time.time()
arrived = bring(collides)
mesh = unreal.load_asset(package)
if not isinstance(mesh, unreal.StaticMesh):
    raise RuntimeError("the import made no mesh at %s: %s. ue_log filter Interchange says why" % (package, arrived))
used = {}
for slot, linear in ARGS["colors"].items():
    path, how = paint(slot, linear)
    used[slot] = path
    if how == "kept":
        kept.append("%s keeps the colour it was given in Unreal" % path)
now = slots(mesh)
for at, slot in enumerate(now):
    if had.get(slot) and slot in mine and had[slot] != mine[slot]:
        kept.append("%s keeps %s, which was put on it in Unreal" % (slot, had[slot]))
        mesh.set_material(at, load(had[slot], "material"))
    elif slot in used:
        mesh.set_material(at, load(used[slot], "material"))
tag(mesh, "RelayShape", shape(mesh))
tag(mesh, "RelayMaterials", json.dumps(used))
tag(mesh, "RelayCollision", collision(mesh) if collides else "own")
tag(mesh, "RelayFrom", ARGS["from"])
saved = save_asset(mesh)
bounds = mesh.get_bounds()
emit({"asset": package, "again": again, "saved": saved, "size_cm": rnd(mul(vec(bounds.box_extent), 2.0)), "lowest_z": round(bounds.origin.z - bounds.box_extent.z, 2),
      "triangles": mesh.get_static_mesh_description(0).get_triangle_count(), "collision": meshes.get_convex_collision_count(mesh) + meshes.get_simple_collision_count(mesh),
      "materials": slots(mesh), "kept": kept, "imported": arrived, "seconds": round(time.time() - started, 2)})

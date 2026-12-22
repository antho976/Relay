# Runs import_model.py against a small stand-in for the editor: what somebody changed in Unreal
# is kept, or the import refused. Usage: python3 run_model.py   (exit status 0 when all holds)
import contextlib, io, json, os, sys, types

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.dirname(HERE)
world, imports = {}, []


class Thing(object):
    """An object whose properties are plain attributes."""
    def __init__(self, **have):
        self.__dict__.update(have)

    def get_editor_property(self, key):
        return self.__dict__.setdefault(key, Thing())

    def set_editor_property(self, key, value):
        self.__dict__[key] = value


class Asset(Thing):
    path = None

    def get_path_name(self):
        return self.path + "." + self.path.rsplit("/", 1)[1]

    def get_class(self):
        return Thing(get_name=lambda: type(self).__name__)


class StaticMesh(Asset):
    def get_static_mesh_description(self, lod):
        corners = self.corners
        return Thing(get_vertex_count=lambda: len(corners), get_triangle_count=lambda: 12, get_vertex_position=lambda at: corners[at])

    def get_num_lods(self):
        return 1

    def set_material(self, at, material):
        self.static_materials[at].material_interface = material

    def get_bounds(self):
        return Thing(box_extent=Thing(x=1., y=1., z=1.), origin=Thing(x=0., y=0., z=1.))


class Material(Asset):
    pass


class MaterialInstanceConstant(Asset):
    color = None


def keep(path, asset):
    asset.path, asset.tags = path, getattr(asset, "tags", {})
    world[path] = asset
    return asset


def bring(tasks):
    task = tasks[0]
    path = task.destination_path + "/" + task.destination_name
    mesh = world.get(path) or keep(path, StaticMesh(collision=0))
    mesh.corners = [Thing(x=float(n), y=0., z=shape[0]) for n in range(8)]
    had = dict((s.material_slot_name, s.material_interface) for s in mesh.__dict__.get("static_materials", []))
    mesh.static_materials = [Thing(material_slot_name=slot, material_interface=had.get(slot)) for slot in ("M_Stool_seat", "M_Stool_leg")]
    collides = task.options.pipeline.get_editor_property("mesh_pipeline").__dict__.get("collision", True)
    imports.append(collides)
    if collides:
        mesh.collision = 1
    task.imported_object_paths = [mesh.get_path_name()]


def tell(instance, name, value):
    instance.color = value


fake = types.ModuleType("unreal")
fake.__dict__.update(
    StaticMesh=StaticMesh, Material=Material, MaterialInstanceConstant=MaterialInstanceConstant, VertexID=lambda n: n,
    LinearColor=lambda r, g, b, a: Thing(r=r, g=g, b=b, a=a), AssetImportTask=Thing, InterchangeGenericAssetsPipeline=Thing,
    StaticMeshEditorSubsystem="meshes", MaterialFactoryNew=Thing, MaterialInstanceConstantFactoryNew=Thing,
    MaterialExpressionVectorParameter=0, MaterialExpressionScalarParameter=0, MaterialProperty=Thing(MP_BASE_COLOR=0, MP_ROUGHNESS=1, MP_METALLIC=2),
    load_asset=lambda path: world.get(path.split(".")[0]),
    get_editor_subsystem=lambda which: Thing(get_simple_collision_count=lambda m: 0, get_convex_collision_count=lambda m: m.collision),
    AssetRegistryHelpers=Thing(get_asset_registry=lambda: Thing(get_assets_by_package_name=lambda path: [1] if path in world else [])),
    AssetToolsHelpers=Thing(get_asset_tools=lambda: Thing(import_asset_tasks=bring, create_asset=lambda name, folder, kind, factory: keep(folder + "/" + name, kind()))),
    EditorAssetLibrary=Thing(get_metadata_tag=lambda a, key: a.tags.get(key, ""), set_metadata_tag=lambda a, key, value: a.tags.__setitem__(key, value), save_loaded_asset=lambda a, dirty: True),
    MaterialEditingLibrary=Thing(create_material_expression=lambda *a: Thing(), connect_material_property=lambda *a: True, recompile_material=lambda m: None, update_material_instance=lambda m: None,
                                 set_material_instance_parent=lambda m, p: None, get_material_instance_vector_parameter_value=lambda m, name: m.color, set_material_instance_vector_parameter_value=tell),
)


class Override(Thing):
    def add_pipeline(self, pipeline):
        self.pipeline = pipeline


fake.InterchangePipelineStackOverride = Override
sys.modules["unreal"] = fake
shape = [1.0]


def make(seat=(0.2, 0.1, 0.0), **more):
    args = dict({"file": "stool.glb", "into": "/Game/Props", "name": "SM_Stool", "from": "relay:design/1/stool", "colors": {"M_Stool_seat": list(seat), "M_Stool_leg": [0.0, 0.0, 0.0]}}, **more)
    code = "ARGS_JSON = %r\n%s\n%s" % (json.dumps(args), open(os.path.join(SRC, "common.py")).read(), open(os.path.join(SRC, "import_model.py")).read())
    out = io.StringIO()
    try:
        with contextlib.redirect_stdout(out):
            exec(compile(code, "import_model.py", "exec"), {})
    except RuntimeError as error:
        return str(error)
    return json.loads([l for l in out.getvalue().splitlines() if l.startswith("RELAY_JSON:")][-1][len("RELAY_JSON:"):])


def check(cond, what):
    if not cond:
        print("FAIL:", what)
        sys.exit(1)


first = make()
seat, mesh = world["/Game/Props/MI_Stool_seat"], world["/Game/Props/SM_Stool"]
check(not first["again"] and first["materials"]["M_Stool_seat"] == "/Game/Props/MI_Stool_seat" and first["kept"] == [], first)
# The design's next version, in shape and colour, takes the same asset's place.
shape[0] = 2.0
check(make(seat=(0.0, 0.5, 0.0))["again"] and seat.color.g == 0.5 and mesh is world["/Game/Props/SM_Stool"], "a new version")
# A colour, a material and a collision somebody changed stay, through one more version too.
seat.color = fake.LinearColor(1., 0., 1., 1.)
mesh.static_materials[1].material_interface = keep("/Game/Wood", Material())
mesh.collision = 3
for _ in range(2):
    kept = make(seat=(0.0, 0.0, 0.5))
    check(seat.color.r == 1. and kept["materials"]["M_Stool_leg"] == "/Game/Wood" and mesh.collision == 3 and len(kept["kept"]) == 3, kept)
# A shape somebody edited, and a mesh that is not from a design, are not lost.
before = len(imports)
mesh.corners[3].z = 9.
check("was edited in Unreal" in make() and len(imports) == before, "an edited mesh is refused")
check(make(replace=True)["again"] and mesh.corners[3].z == 2., "unless it is told to")
keep("/Game/Props/SM_Own", StaticMesh(corners=[], static_materials=[], collision=0))
check("was not made from a Relay design" in make(name="SM_Own"), "another's mesh")
keep("/Game/Props/SM_Wood", Material())
check("is a Material" in make(name="SM_Wood"), "another kind of asset")

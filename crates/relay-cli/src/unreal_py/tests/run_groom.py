# Runs art_groom.py against a stand-in for the editor's Groom: python3 run_groom.py (exit status 0 when all holds).
# What the stand-in copies was seen in UE 5.9.0: the import into an asset that is there resets all its settings, a binding is
# built anew where it stands when a property of it is set (its own build() leaves the hair beside the head), and the plugin that reads the file is not told of by any name of Python's.
import json, os, sys, types

SRC = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
world, tags, said_of = {}, {}, {"read": 0, "bound": 0}


class Thing(object):
    """A thing of the engine's with the properties it has been given, and any others it is asked for."""
    def __init__(self, cls, path="", **have):
        self.__dict__.update(cls=cls, path=path, have=have)

    def get_name(self): return self.path.rsplit("/", 1)[-1]
    def get_path_name(self): return "%s.%s" % (self.path, self.get_name())
    def get_class(self): return types.SimpleNamespace(get_name=lambda: self.cls)
    def get_editor_property(self, key): return self.have[key]
    def set_editor_property(self, key, value):
        self.have[key] = value
        said_of["bound"] += self.cls == "GroomBindingAsset" and key == "groom"


class Names(object):
    def __init__(self, at): self.at = at
    def __getattr__(self, key): return key


def kept(cls, path, **have):
    world[path], tags[path] = Thing(cls, path, **have), {}
    return world[path]


def import_asset_tasks(tasks):
    for t in tasks:
        path = "%s/%s" % (t.have["destination_path"], t.have["destination_name"])
        groups = int(open(t.have["filename"]).read())
        had = world.get(path) or kept("GroomAsset", path)
        had.have = {"hair_groups_info": [None] * groups, "hair_groups_rendering": [Thing("Rendering", shadow_settings=Thing("Shadow", voxelize=True)) for _ in range(groups)], "hair_groups_lod": None, "lod_mode": None, "hair_groups_materials": []}
        said_of["read"] += 1


class Sections(object):
    """SkeletalMeshEditorSubsystem, for a mesh whose every version has skin, hair and beard."""
    def get_lod_count(self, mesh): return len(mesh.lods)
    def get_num_sections(self, mesh, lod): return len(mesh.lods[lod])
    def get_lod_material_slot(self, mesh, lod, section): return mesh.lods[lod][section]
    def set_section_material_slot(self, mesh, lod, section, name): mesh.lods[lod][section] = [s for s, _ in mesh.slots].index(name)
    def add_material_slot(self, mesh, name, look): mesh.slots.append((name, look))


class Subobjects(object):
    def k2_gather_subobject_data_for_blueprint(self, bp): return ["top"] + bp.parts
    def add_new_subobject(self, ask):
        bp, part = ask.have["blueprint_context"], Thing(ask.have["new_class"])
        part.under = ask.have["parent_handle"]
        bp.parts.append(part)
        return part, ""
    def rename_subobject(self, handle, name): handle.name = name


def create_asset(name, folder, cls, factory):
    made = kept(cls, "%s/%s" % (folder, name), values={}, parent=None)
    made.parts = []
    return made


fake = types.ModuleType("unreal")
plugins = ["HairStrands", "AlembicHairImporter"]
for cls in ("AssetImportTask", "GroomImportOptions", "HairLODSettings", "HairGroupsLOD", "HairGroupsMaterial", "BlueprintFactory", "AddNewSubobjectParams", "ComponentSync"):
    setattr(fake, cls, (lambda name: lambda: Thing(name))(cls))
for cls in ("Actor", "SkeletalMeshComponent", "GroomComponent", "LODSyncComponent", "Blueprint", "MaterialInstanceConstant", "GroomAsset", "SkeletalMeshEditorSubsystem", "SubobjectDataSubsystem"):
    setattr(fake, cls, cls)
for enum in ("GroomGeometryType", "GroomLODMode", "SyncOption"):
    setattr(fake, enum, Names(enum))
fake.MaterialInstanceConstantFactoryNew = lambda: None
fake.load_asset = world.get
fake.PluginBlueprintLibrary = types.SimpleNamespace(get_enabled_plugin_names=lambda: plugins)
fake.get_editor_subsystem = lambda cls: Sections()
fake.get_engine_subsystem = lambda cls: Subobjects()
fake.SubobjectDataBlueprintFunctionLibrary = types.SimpleNamespace(is_handle_valid=bool, get_data=lambda h: h, get_object_for_blueprint=lambda d, bp: d)
fake.BlueprintEditorLibrary = types.SimpleNamespace(compile_blueprint=lambda bp: None)


def bind(path, groom, mesh, points, source, group):
    said_of["bound"] += 1
    return kept("GroomBindingAsset", path, groom=groom, mesh=mesh)


fake.GroomLibrary = types.SimpleNamespace(create_new_groom_binding_asset_with_path=bind)
fake.Paths = types.SimpleNamespace(project_config_dir=lambda: "nowhere", convert_relative_path_to_full=lambda path: path)


def tag(asset, key, value=None):
    if value is None:
        return tags[asset.path].get(key, "")
    tags[asset.path][key] = value


def fresh():
    g = {"unreal": fake, "json": json, "os": os, "time": __import__("time"), "tag": tag, "ARGS": {}, "checked": {}, "touched": {}, "DRAWN": {"Groom": "2"},
         "answer": dict((name, []) for name in ("failed", "new", "renewed", "unchanged", "kept", "notes")),
         "tools": types.SimpleNamespace(import_asset_tasks=import_asset_tasks, create_asset=create_asset),
         "edit": types.SimpleNamespace(set_material_instance_parent=lambda mi, p: mi.set_editor_property("parent", p), update_material_instance=lambda mi: None,
                                       set_material_instance_scalar_parameter_value=lambda mi, k, v: mi.have["values"].update({k: v})),
         "asset_exists": lambda path: path in world, "load": lambda path, what="": world.get(path) or path, "short": lambda path: str(path).split(".")[0].rsplit("/", 1)[-1],
         "kind": lambda a: getattr(a, "cls", None), "slots": lambda mesh: mesh.slots, "our_parent": lambda way: "M_Art_" + way,
         "put_on": lambda mesh, looks: setattr(mesh, "slots", [(s, looks.get(s, m)) for s, m in mesh.slots]),
         "shown_by": lambda mi, says: {"numbers": dict((k, mi.have["values"].get(k)) for k in says["numbers"]), "maps": {}}}
    g["say"] = lambda where, text: g["answer"][where].append(text)
    g["touch"] = lambda asset: g["touched"].update({asset.path: asset})
    exec(compile(open(os.path.join(SRC, "art_groom.py")).read(), "art_groom.py", "exec"), g)
    return g


def check(cond, what):
    if not cond:
        raise SystemExit("does not hold: %s" % (what,))


here = sys.argv[1]
file = os.path.join(here, "SK_Ada_Groom.abc")
open(file, "w").write("2")
mesh = kept("SkeletalMesh", "/Game/Ada/SK_Ada")
mesh.slots, mesh.lods = [("Ada", "/Game/Ada/MI_Ada"), ("Ada_Hair", "/Game/Ada/MI_Ada_Hair")], [[0, 1], [0, 1], [0, 1]]
group = lambda coat=False, wet=0.0: {"shine": 1.0, "wet": wet, "coat": coat}
facts = {"name": "SK_Ada", "part": "a", "materials": [{"name": "Ada"}, {"name": "Ada_Hair", "special": {"kind": "Hair"}}, {"name": "Ada_Pelt", "special": {"kind": "Fur", "Strips": 0.0}}],
         "strands": {"file": file, "md5": "one", "strands": 3, "points": 9, "groups": [group(), group()]}}


def bring(**more):
    g = fresh()
    g["ARGS"].update(more)
    g["strands"](mesh, facts, "/Game/Ada")
    return g


# Without the plugin that reads the file: nothing is made, and it is said which to switch on.
plugins.remove("AlembicHairImporter")
g = bring()
check(len(world) == 1 and "HairStrands and AlembicHairImporter" in g["answer"]["notes"][0] and mesh.lods[1] == [0, 1], g["answer"])
plugins.append("AlembicHairImporter")

g = bring()
check(g["answer"]["new"] == ["MI_Ada_Groom", "GR_Ada", "GRB_Ada", "BP_Ada"] and not g["answer"]["failed"], g["answer"])
check(g["checked"]["SK_Ada"]["strands"]["file_mb"] == 0.0, "the size is the file's own; what is said beside it need not have one")
groom, figure = world["/Game/Ada/GR_Ada"], world["/Game/Ada/BP_Ada"]
lods = [[one.have["visible"] for one in of.have["lods"]] for of in groom.have["hair_groups_lod"]]
check(lods == [[True, False, False]] * 2, "strands at the first version alone: %s" % lods)
# The sparser versions' strips have a slot of their own, and the first version's are what the figure leaves out.
check([s for s, _ in mesh.slots] == ["Ada", "Ada_Hair", "Ada_Hair_Far"] and mesh.lods == [[0, 1], [0, 2], [0, 2]], (mesh.slots, mesh.lods))
body, hair, together = figure.parts
check(body.have["override_materials"] == [None, "M_Art_Unseen", None] and hair.under is body and hair.have["groom_asset"] is groom and hair.have["binding_asset"] is world["/Game/Ada/GRB_Ada"], body.have)
check([(one.have["name"], one.have["sync_option"]) for one in together.have["components_to_sync"]] == [("Mesh", "DRIVE"), ("Groom", "PASSIVE")], "one distance for both")

# The same again changes nothing; another file is read into the same assets.
before = dict(said_of)
g = bring()
check(g["answer"]["unchanged"] == ["MI_Ada_Groom", "GR_Ada", "GRB_Ada", "BP_Ada"] and said_of == before and not g["touched"], g["answer"])
facts["strands"]["md5"] = "two"
g = bring()
check(g["answer"]["renewed"] == ["GR_Ada", "GRB_Ada"] and world["/Game/Ada/GR_Ada"] is groom and groom.have["hair_groups_lod"] and len(figure.parts) == 3, g["answer"])
# The file has one more material before the hair: what is left out is still the hair.
mesh.slots.insert(0, ("Boots", "/Game/Ada/MI_Boots"))
g = bring()
check(g["answer"]["renewed"] == ["BP_Ada"] and body.have["override_materials"] == [None, None, "M_Art_Unseen", None], g["answer"])
check(bring()["answer"]["renewed"] == [], "once")
# A coat has a number that plain hair has not: that is no change of somebody's.
facts["strands"]["groups"][0] = group(coat=True)
g = bring()
check(g["answer"]["renewed"] == ["MI_Ada_Groom"] and world["/Game/Ada/MI_Ada_Groom"].have["values"]["Rooted"] > 0 and not g["answer"]["kept"] and world["/Game/Ada/MI_Ada_Groom"].have["values"]["Richer"] == 0.35, g["answer"])
# One of a maker's own numbers has its colours as they are, and no shade drawn in at its roots.
facts["strands"]["groups"][0] = dict(group(coat=True), own=True)
own = bring() and world["/Game/Ada/MI_Ada_Groom"].have["values"]
check((own["Rooted"], own["Richer"], own["Rough"], own["Shine"], own["Deeper"], own["Loose"]) == (0.0, 0.82, 0.6, 0.25, 0.737, 1.0), own)
facts["strands"]["groups"][0] = group(coat=True)
bring()
# Another body under the same hair: held anew. What somebody set in the look of it stays.
facts["part"] = "b"
world["/Game/Ada/MI_Ada_Groom"].have["values"]["Shine"] = 0.9
facts["strands"]["groups"][0] = group(wet=1.0)
g = bring()
check(g["answer"]["renewed"] == ["GRB_Ada"] and "changed in Unreal" in g["answer"]["kept"][0], g["answer"])
# A file with fewer groups than it is said to have is not hung on anybody.
open(file, "w").write("1")
g = bring(all=True)
check("read no strands" in g["answer"]["failed"][0], g["answer"])
open(file, "w").write("2")
# A coat: fewer strands and wider, no grid for their shade, and its layers stay under them. Its other hair is as ever.
mesh.slots.append(("Ada_Pelt", "/Game/Ada/MI_Ada_Pelt"))
facts["strands"].update(md5="three", groups=[group(coat=True), group()])
g = bring()
near = [of.have["lods"][0].have for of in groom.have["hair_groups_lod"]]
check(all(n["curve_decimation"] == n["thickness_scale"] == 1.0 for n in near), near)  # which of a coat's strands are left out is said in its file, by the place
check([one.have["shadow_settings"].have["voxelize"] for one in groom.have["hair_groups_rendering"]] == [False, True], "a grid for the hair alone")
out = dict(zip([s for s, _ in mesh.slots], body.have["override_materials"]))
check(out["Ada_Pelt"] is None and out["Ada_Hair"] == "M_Art_Unseen", out)
# A maker's own coat has nothing under it: it gets the grid too, and throws all its own shade.
facts["strands"].update(md5="four", groups=[dict(group(coat=True), own=True), group(coat=True)])
bring()
shades = [one.have["shadow_settings"].have for one in groom.have["hair_groups_rendering"]]
check([s["voxelize"] for s in shades] == [True, False] and shades[0]["hair_shadow_density"] == 2.0 and "hair_shadow_density" not in shades[1], shades)
# How the engine takes light from the sky for it is the project's to say: told with the first of it, not again, and not where it is said.
own = lambda name: next(iter(bring_as(name)["answer"]["notes"]))
def bring_as(name):
    facts["name"] = name
    return bring()
config = os.path.join(here, "Config")
os.makedirs(config)
fake.Paths = types.SimpleNamespace(project_config_dir=lambda: config, convert_relative_path_to_full=lambda path: path)
check("IntegrationType=1" in own("SK_Bea") and "IntegrationType" not in own("SK_Bea"), "told once")
with open(os.path.join(config, "DefaultEngine.ini"), "w") as ini:
    ini.write("[SystemSettings]\nr.HairStrands.SkyLighting.IntegrationType=1\nr.HairStrands.SkyLighting.SampleCount=4\n")
some = own("SK_Cid")
check("IntegrationType" not in some and "VoxelWorldSize=0.8" in some, "only what is left out")
with open(os.path.join(config, "DefaultEngine.ini"), "a") as ini:
    ini.write("r.HairStrands.Voxelization.Virtual.VoxelWorldSize=0.8\nr.Lumen.ScreenProbeGather.RadianceCache.ClipmapWorldExtent=500\nr.Lumen.ScreenProbeGather.RadianceCache.NumClipmaps=6\n")
check("SystemSettings" not in own("SK_Dan"), "it is all said there")
print("strands: all holds")

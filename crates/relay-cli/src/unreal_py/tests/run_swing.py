# Runs art_swing.py against a stand-in for the editor's Dataflow graphs: python3 run_swing.py (exit status 0 when all holds).
# As seen in UE 5.9.0: a graph node's pins are named "<node>.<property>", an asset that is deleted while a mesh refers to it stays, and a
# hull is only there once its asset was loaded again.
import os, re, sys, time, types

SRC = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def check(ok, what=""):
    if not ok:
        raise AssertionError(what)


class Thing(object):
    def __init__(self, at_, **have): self.path, self.have, self.tags = at_, have, {}
    def get_name(self): return self.path.rsplit("/", 1)[-1]
    def get_path_name(self): return self.path
    def get_outermost(self): return self
    def get_editor_property(self, key): return self.have[key]
    def set_editor_property(self, key, value): self.have[key] = value


class V(tuple):
    def __new__(cls, *p): return tuple.__new__(cls, p)
    def __add__(a, b): return V(*(x + y for x, y in zip(a, b)))
    def __sub__(a, b): return V(*(x - y for x, y in zip(a, b)))
    def __mul__(a, k): return V(*(x * k for x in a))
    def length(a): return sum(x * x for x in a) ** .5


world, loaded, log = {}, [], []
answer = dict((k, []) for k in ("wrong", "failed", "new", "renewed", "unchanged", "notes"))


class Graphs(object):
    def create_asset_with_dataflow(self, cls, path, like): world[path] = Thing(path, nodes={}, links=[]); return world[path]
    def get_dataflow_from_asset(self, asset): return asset
    def get_graph_info(self, g, path): return Thing("", nodes=[Thing("", path=n) for n in g.have["nodes"]])
    def remove_nodes(self, g, names):
        for n in names: del g.have["nodes"][n]
        g.have["links"] = []
    def add_node(self, g, path, sort, name, at):
        n = "%s_%d" % (sort, len(g.have["nodes"])); g.have["nodes"][n] = {"Collections": 2} if "Merge" in sort else {"CollectionLods": 1} if "Terminal" in sort else {}; return Thing("", path=n)
    def add_node_pins(self, g, n, many): g.have["nodes"][n]["Collections" if "Merge" in n else "CollectionLods"] += many
    def set_node_properties(self, g, n, said): check(all(isinstance(x, str) for x in said.values()), said); g.have["nodes"][n].update(said)
    def add_link(self, g, a, b):
        for pin in (a, b): check(pin.split(".")[0] in g.have["nodes"], pin)
        m = re.search(r"Collections\[(\d+)\]", b); check(not m or int(m.group(1)) < g.have["nodes"][b.split(".")[0]]["Collections"], b)
        g.have["links"].append((a, b))
    def get_node_info(self, g, n): return Thing("", pins=[Thing("", path=n + p) for p in ([".CollectionLods[%d]" % i for i in range(g.have["nodes"][n]["CollectionLods"])] if "Terminal" in n else (".Collection", ".KinematicVertices3D.StringValue", ".OutputName.StringValue"))])
    def set_dataflow_terminal(self, asset, n): asset.have["end"] = n
    def execute_node_function(self, g, n, what): log.append((what, n))


class Bodies(object):
    def create_physics_asset(self, path, mesh): world[path] = Thing(path, bodies=[], shapes=[]); return world[path]
    def get_body_count(self, a): return len(a.have["bodies"])
    def delete_body(self, a, i): a.have["bodies"].pop(i); a.have["shapes"].clear()
    def find_body_index(self, a, bone): return a.have["bodies"].index(bone) if bone in a.have["bodies"] else -1
    def create_empty_body(self, a, bone): a.have["bodies"].append(bone); return len(a.have["bodies"]) - 1
    def add_convex_to_body(self, a, i, points, at): a.have["shapes"].append((i, points)); return 0
    def add_tapered_capsule_to_body(self, a, i, mid, turn, r0, r1, long): a.have["shapes"].append((i, mid, r0, r1, long)); return 0


class Meshes(object):
    def get_lod_count(self, m): return m.have.get("lods", 1)
    def get_num_sections(self, m, lod): return len(m.have["materials"]) - (lod > 0 and "lods" in m.have)     # the last is too small to be in a farther version
    def get_lod_material_slot(self, m, lod, i): return i
    def add_clothing_data(self, m, data, name): m.have["mesh_clothing_assets"].append(data); return ""
    def remove_clothing_data(self, m, name): m.have["mesh_clothing_assets"] = [c for c in m.have["mesh_clothing_assets"] if c.get_name() != name]; m.have["bound"] = []
    def bind_clothing_data_to_section(self, m, name, lod, section, of): check(lod == of, "a version goes by its own cloth"); m.have["bound"].append(section if not lod else (lod, section)); return ""


back = types.SimpleNamespace(inverse=lambda: types.SimpleNamespace(transform_location=lambda p: p))
systems = {"dataflow": Graphs(), "physics": Bodies(), "mesh": Meshes()}
unreal = types.SimpleNamespace(
    DataflowScriptingSubsystem="dataflow", PhysicsAssetEditorSubsystem="physics", SkeletalMeshEditorSubsystem="mesh", get_editor_subsystem=lambda k: systems[k], load_module=lambda n: None, ChaosClothAsset="cloth",
    ChaosClothAssetToolsBlueprintLibrary=types.SimpleNamespace(create_chaos_clothing_data=lambda m, c, n: (Thing("/" + n), "")), Vector=V, Vector2D=V, Transform=lambda: None,
    DataflowBlueprintLibrary=types.SimpleNamespace(regenerate_asset_from_dataflow=lambda a: log.append(("made", a.get_name(), "PHYS_Coat_Swing" in loaded))), MathLibrary=types.SimpleNamespace(make_rot_from_z=lambda d: d),
    SkeletonModifier=lambda: types.SimpleNamespace(set_skeletal_mesh=lambda m: None, get_bone_transform=lambda b, w: back), ReloadPackagesInteractionMode=types.SimpleNamespace(ASSUME_POSITIVE=1),
    EditorLoadingAndSavingUtils=types.SimpleNamespace(reload_packages=lambda l, how: loaded.extend(a.get_name() for a in l)))


def tag(asset, key, value=None):
    if value is None: return asset.tags.get(key, "")
    asset.tags[key] = value


slots = lambda *names: [Thing("", material_slot_name=n) for n in names]
def bring_new(file, folder, plain, names, there): world[folder + "/SK_Coat_Swing"] = Thing(folder + "/SK_Coat_Swing", materials=slots("Swing_1", "Swing_2", "Swing_3", "Swing_1_far", "Swing_2_far", "Swing_3_far"))
g = dict(unreal=unreal, ARGS={}, answer=answer, checked={}, re=re, os=os, time=time, DRAWN={"Swing": "1"}, package=lambda a: a.path, short=lambda p: p.rsplit("/", 1)[-1], say=lambda k, t: answer[k].append(t), tag=tag,
         wrong=lambda a, t: answer["wrong"].append(t), touch=lambda a: None, asset_exists=lambda p: p in world, load=lambda p, k=None: world[p], renew=lambda *a: None, bring_new=bring_new,
         plain_pipeline=lambda s, n: Thing("", mesh_pipeline=Thing("")), lib=types.SimpleNamespace(delete_asset=lambda p: world.pop(p), save_asset=lambda p: None))
exec(compile(open(os.path.join(SRC, "art_swing.py")).read(), "art_swing.py", "exec"), g)

mesh = world["/Game/SK_Coat"] = Thing("/Game/SK_Coat", materials=slots("Wool", "Belt", "Cloak", "Lining", "Pouch"), skeleton=Thing("/Game/Bones"), mesh_clothing_assets=[Thing("/Hem")], bound=[])
said = {"file": "/x/SK_Coat_Swing.glb", "md5": "a", "most_cm": 85.0, "points": 900, "free": 700,
        "pieces": [{"sim": "Swing_1", "slots": ["Wool"], "stiff": 1.0, "layer": 0}, {"sim": "Swing_2", "slots": ["Cloak", "Lining"], "stiff": .6, "layer": 1}, {"sim": "Swing_3", "slots": ["Pouch"], "stiff": 6, "layer": 2}],
        "shapes": [{"bone": "thigh_l", "p": [[0, 0, 0], [1, 0, 0], [0, 1, 0], [0, 0, 1]]}, {"bone": "arm_l", "a": [0, 0, 10], "b": [0, 0, 0], "r": [4, 3]}, {"bone": "arm_l", "a": [0, 1, 10], "b": [0, 1, 0], "r": [4, 3]}]}
facts = {"name": "SK_Coat", "swing": said}
g["swinging"](mesh, facts, "/Game", True)
cloth, hits = world["/Game/CA_Coat"], world["/Game/PHYS_Coat_Swing"]
check(answer["new"] == ["CA_Coat"] and not answer["wrong"] and not answer["failed"], answer)
check(hits.have["bodies"] == ["thigh_l", "arm_l"] and [s[0] for s in hits.have["shapes"]] == [0, 1, 1] and hits.have["shapes"][1][1:] == (V(0, 0, 5), 4, 3, 10), hits.have)
check(("made", "CA_Coat", True) in log and [w for w in log if w[0] == "made"] == log[-1:] and len([w for w in log if w[0] == "Transfer"]) == 6, "maps first, then the cloth, and its hulls loaded before it: %s" % log)
check(sorted(mesh.have["bound"]) == [0, 2, 3, 4] and [c.get_name() for c in mesh.have["mesh_clothing_assets"]] == ["Hem", "Swing"], "the belt goes with the skin, and a cloth of the game's own stays")
nodes = cloth.have["nodes"]
check([x["SelectedValue"] for x in nodes.values() if "SelectedValue" in x] == ["0", "1", "2"] and any("High=0,WeightMap=\"Loose\"" in x.get("MaxDistance", "") and "Low=85" in x["MaxDistance"] for x in nodes.values()))
fine = [x["SectionIndex"] for x in nodes.values() if x.get("SkeletalMesh") == "/Game/SK_Coat"]
check(fine == ["0", "2", "3", "4"], fine)
before = len(nodes)

# A mesh with five versions: the next three swing too, by the coarser sheets and without what costs most; the last by the skin.
far_ = dict(said, pieces=[dict(p, far=p["sim"] + "_far") for p in said["pieces"]])
mesh.have["lods"] = 5
g["swinging"](mesh, dict(facts, swing=far_), "/Game", True)
n_ = world["/Game/CA_Coat"].have
check(not answer["wrong"] and mesh.have["bound"] == [0, 2, 3, 4, (1, 0), (1, 2), (1, 3), (2, 0), (2, 2), (2, 3), (3, 0), (3, 2), (3, 3)], (answer, mesh.have["bound"]))
check([x["LODIndex"] for x in n_["nodes"].values() if x.get("SkeletalMesh") == "/Game/SK_Coat"] == ["0"] * 4 + ["1"] * 3 + ["2"] * 3 + ["3"] * 3, "each version's own triangles")
check([x["SectionIndex"] for x in n_["nodes"].values() if x.get("SkeletalMesh", "").endswith("_Swing") and x["bImportSimMesh"] == "True"] == ["0", "1", "2", "3", "4", "3", "4", "3", "4"], "the coarser sheets farther off")
check([x for x in n_["links"] if "Terminal" in x[1]][-1][1].endswith("CollectionLods[3]") and len([k for k in n_["nodes"] if "SelfCollisionConfig" in k]) == 1, n_["links"][-3:])
del mesh.have["lods"]
g["swinging"](mesh, facts, "/Game", True)
answer.update((k, []) for k in ("renewed", "unchanged"))

# Nothing new: nothing done. The mesh brought again: the cloth too, into the same asset.
g["swinging"](mesh, facts, "/Game", False)
check(answer["unchanged"] == ["CA_Coat"] and answer["renewed"] == [], answer)
g["swinging"](mesh, facts, "/Game", True)
check(world["/Game/CA_Coat"] is cloth and len(cloth.have["nodes"]) == before and answer["renewed"] == ["CA_Coat"] and [c.get_name() for c in mesh.have["mesh_clothing_assets"]] == ["Hem", "Swing"], answer)
g["swinging"](mesh, dict(facts, swing=dict(said, pieces=[dict(said["pieces"][0], slots=["Felt"])])), "/Game", True)
check("Felt" in answer["wrong"][-1], answer)
# No longer loose.
g["swinging"](mesh, dict(facts, swing=None), "/Game", False)
check([c.get_name() for c in mesh.have["mesh_clothing_assets"]] == ["Hem"] and "is loose any more" in answer["notes"][-1], answer)
many = len(answer["notes"])
g["swinging"](mesh, dict(facts, swing=None), "/Game", False)
check(len(answer["notes"]) == many, "said once")
# One of the game's own by that name, and an editor without the plugins.
del cloth.tags["RelaySwing"]
g["swinging"](mesh, facts, "/Game", True)
check("is not from here" in answer["failed"][-1] and not mesh.have["bound"], answer)
del unreal.ChaosClothAsset
g["swinging"](mesh, facts, "/Game", True)
check("ChaosClothAssetEditor" in answer["notes"][-1], answer)
print("swing: all holds")

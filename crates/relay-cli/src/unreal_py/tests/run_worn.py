# Runs art_worn.py against a stand-in for the editor: python3 run_worn.py <folder> (exit status 0 when all holds).
# What the stand-in copies was seen in UE 5.9.0 with a MetaHuman's body: its uv lie in the second square (u from 1 to 2), a triangle's uv come
# back as three points and whether it has any, and a mesh of the engine's is copied and never written.
import json, os, re, hashlib, struct, sys, types, zlib

SRC = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIR = sys.argv[1]


def check(ok, what=""):
    if not ok:
        raise AssertionError(what)


def png(path, rows, how):
    """A picture of three channels whose rows are packed in the way `how` (0 as they are, 1 by the point before, 2 by the row above, 3 by their mean, 4 by the nearest guess)."""
    packed, last = b"", bytes(len(rows[0]) * 3)
    for row in rows:
        now = bytes(x for x in row for _ in range(3))
        out = bytearray()
        for i, x in enumerate(now):
            a, b, c = now[i - 3] if i > 2 else 0, last[i], last[i - 3] if i > 2 else 0
            p = a + b - c
            guess = [0, a, b, (a + b) // 2, a if abs(p - a) <= abs(p - b) and abs(p - a) <= abs(p - c) else b if abs(p - b) <= abs(p - c) else c][how]
            out.append((x - guess) & 255)
        packed, last = packed + bytes([how]) + bytes(out), now
    part = lambda name, b: struct.pack(">I", len(b)) + name + b + struct.pack(">I", zlib.crc32(name + b))
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", len(rows[0]), len(rows), 8, 2, 0, 0, 0)) + part(b"IDAT", zlib.compress(packed)) + part(b"IEND", b""))


class Mesh(object):
    def __init__(self, path, bones, lods=()): self.path, self.bones, self.lods, self.tags = path, bones, [list(l) for l in lods], {}
    def get_name(self): return self.path.rsplit("/", 1)[-1]


class Skeleton(object):
    def __init__(self, mesh): self.index, self.parent, self.ref_local = dict((b[0], i) for i, b in enumerate(mesh.bones)), dict((b[0], b[1]) for b in mesh.bones), dict((b[0], (b[2],)) for b in mesh.bones)
    def component_pose(self, local): return local


class Any(object):
    """What is set on it is of no matter here."""
    def __init__(self): self.have = {}
    def set_editor_property(self, key, value): self.have[key] = value


class Dynamic(object):
    def get_triangle_count(self): return len(self.tris)


world = {}
def from_(mesh, to, options, lod): to.tris = list(mesh.lods[lod.have["lod_index"]]); return to, "yes"
def to_(mesh, asset, options, lod):
    check(asset.path.startswith("/Game/"), "the engine's own is never written")
    asset.lods[lod.have["lod_index"]] = list(mesh.tris); return mesh, "yes"
def delete(mesh, gone): mesh.tris = [t for i, t in enumerate(mesh.tris) if i not in gone]
P = lambda x, y: types.SimpleNamespace(x=x, y=y)
unreal = types.SimpleNamespace(
    GeometryScript_AssetUtils=types.SimpleNamespace(copy_mesh_from_skeletal_mesh=from_, copy_mesh_to_skeletal_mesh=to_),
    GeometryScript_MeshQueries=types.SimpleNamespace(get_num_triangle_i_ds=lambda m: len(m.tris), is_valid_triangle_id=lambda m, t: True, get_triangle_u_vs=lambda m, s, t: tuple(P(*p) for p in m.tris[t]) + (True,)),
    GeometryScript_MeshEdits=types.SimpleNamespace(delete_triangles_from_mesh=delete), GeometryScript_List=types.SimpleNamespace(convert_array_to_index_list=lambda l, kind: set(l)),
    GeometryScriptIndexType=types.SimpleNamespace(TRIANGLE=0), GeometryScriptLODType=types.SimpleNamespace(SOURCE_MODEL=0), GeometryScriptOutcomePins=types.SimpleNamespace(SUCCESS="yes"),
    DynamicMesh=Dynamic, GeometryScriptMeshReadLOD=Any, GeometryScriptMeshWriteLOD=Any, GeometryScriptCopyMeshFromAssetOptions=Any, GeometryScriptCopyMeshToAssetOptions=Any,
    SkeletalMeshEditorSubsystem=0, get_editor_subsystem=lambda cls: types.SimpleNamespace(get_lod_count=lambda m: len(m.lods)))
def duplicate(a, b): world[b] = Mesh(b, world[a].bones, world[a].lods); return world[b]
def tag(asset, key, value=None):
    if value is None: return asset.tags.get(key, "")
    asset.tags[key] = value
answer = dict((k, []) for k in ("wrong", "failed", "new", "renewed", "unchanged", "notes"))
g = dict(unreal=unreal, ARGS={}, answer=answer, checked={}, re=re, os=os, hashlib=hashlib, Skeleton=Skeleton, package=lambda a: a.path, short=lambda p: p.rsplit("/", 1)[-1], say=lambda k, t: answer[k].append(t),
         wrong=lambda a, t: answer["wrong"].append(t), touch=lambda a: None, tag=tag, asset_exists=lambda p: p in world, load=lambda p, k=None: world[p], kind=lambda a: "SkeletalMesh", lib=types.SimpleNamespace(duplicate_asset=duplicate),
         sub=lambda a, b: tuple(x - y for x, y in zip(a, b)), length=lambda a: sum(x * x for x in a) ** .5)
exec(compile(open(os.path.join(SRC, "art_worn.py")).read(), "art_worn.py", "exec"), g)

# Black on the left half. Whichever way its rows are packed, the same picture.
half = [[0] * 8 + [255] * 8 if y < 8 else [0] * 6 + [200] * 10 for y in range(16)]
for how in range(5):
    png(DIR + "/SK_Coat_Hides.png", half, how)
    check(g["black_of"](DIR + "/SK_Coat_Hides.png")[2] == [bytes(r) for r in half], "packed by %d" % how)

bones = [("root", None, (0, 0, 0)), ("spine", "root", (0, 0, 90))]
left, right, across = ((1.05, .05), (1.2, .05), (1.05, .2)), ((1.7, .1), (1.9, .1), (1.7, .3)), ((1.3, .1), (1.9, .1), (1.3, .3))
body = world["/Plugin/SKM_Body"] = Mesh("/Plugin/SKM_Body", bones, [[left, right, across], [left]])
facts = {"name": "SK_Coat", "hides": DIR + "/SK_Coat_Hides.png", "bones": [["root", None], ["spine", "root"]]}
copy = g["worn_hidden"](body, facts, "/Game/Wear")
check(copy.path == "/Game/Wear/SKM_Body_Coat" and copy.lods == [[right, across], [left]], "what is hidden is gone, what is half hidden stays, and no LOD is left empty: %s" % copy.lods)
check(len(body.lods[0]) == 3 and answer["new"] == ["SKM_Body_Coat"], "the body is as it was")
check(g["worn_hidden"](body, facts, "/Game/Wear") is copy and answer["unchanged"] == ["SKM_Body_Coat"], answer)
# Another outfit's picture: from the whole body again, into the same asset.
png(facts["hides"], [[255] * 16] * 16, 0)
check(g["worn_hidden"](body, facts, "/Game/Wear") is copy and len(copy.lods[0]) == 3 and answer["renewed"] == ["SKM_Body_Coat"], answer)
check(g["worn_hidden"](body, dict(facts, hides=None), "/Game/Wear") is None and "under(" in answer["notes"][-1], answer)

check(g["worn_wrong"](facts, body) is None)
check("hangs on no bones" in g["worn_wrong"](dict(facts, bones=[]), body) and ".hung(body" in g["worn_wrong"](dict(facts, bones=[]), body))
check("has no tail" in g["worn_wrong"](dict(facts, bones=facts["bones"] + [["tail", "spine"]]), body))
check("spine hangs from root there and from nothing" in g["worn_wrong"](dict(facts, bones=[["root", None], ["spine", None]]), body))
check(g["worn_rest"](Mesh("/Game/SK_Coat", bones), body) == 0 and not answer["wrong"], answer)
g["worn_rest"](Mesh("/Game/SK_Coat", [bones[0], ("spine", "root", (0, 0, 97))]), body)
check("made for another body" in answer["wrong"][0] and "spine stands 7 cm" in answer["wrong"][0], answer)
print("worn: all holds")

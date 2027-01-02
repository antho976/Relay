# Runs art_far.py against a stand-in for the editor's graph and its Static Mesh subsystem: python3 run_far.py <folder> (exit
# status 0 when all holds). Into <folder>/hlsl it writes the HLSL of the two materials for hlsl.py.
# What the stand-in copies, by Epic's own pages: an LOD at the first free place is made and any farther one is not, and a slot
# is used again where the material is the same (SetLodFromStaticMesh); as many screen sizes as LODs (SetLodScreenSizes).
import json, os, sys, types

SRC = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
world, tags = {}, {}


class Obj(object):
    def __init__(self, **have): self.__dict__.update(have)
    def get_editor_property(self, key): return self.__dict__[key]
    def set_editor_property(self, key, value): self.__dict__[key] = value


class StaticMesh(Obj):
    def get_num_lods(self): return len(self.lods)
    def get_bounds(self): return Obj(sphere_radius=self.radius)


class Names(object):
    def __getattr__(self, key): return key


class Node(Obj):
    pass


def lod_from(to, at, from_, lod, reuse):
    assert reuse is True and lod == 0
    if at > len(to.lods):
        return -1
    to.lods[at:at + 1] = [from_.lods[0]]
    to.sizes = [1.0] + [0.4 / n for n in range(1, len(to.lods))]
    return at


def sizes_on(mesh, sizes):
    mesh.sizes = list(sizes)
    return len(sizes) == len(mesh.lods)


fake = types.ModuleType("unreal")
for cls in ("CameraPositionWS", "Custom", "TransformPosition", "Transform", "VertexInterpolator", "Constant3Vector", "Constant", "WorldPosition", "Subtract", "TruncateLWC", "Time", "PerInstanceRandom", "ShadowReplace", "Multiply", "ScalarParameter",
            "VectorParameter", "TextureObjectParameter", "TextureCoordinate", "TextureSampleParameter2D", "VertexColor", "ShadingModel", "If", "TwoSidedSign"):
    setattr(fake, "MaterialExpression" + cls, cls)
for enum in ("MaterialPositionTransformSource", "MaterialVectorCoordTransformSource", "MaterialVectorCoordTransform", "WorldPositionIncludedOffsets", "CustomMaterialOutputType", "MaterialShadingModel", "MaterialProperty", "MaterialSamplerType"):
    setattr(fake, enum, Names())
fake.LinearColor = lambda *c: c
fake.CustomInput = fake.CustomOutput = Obj
fake.StaticMesh, fake.StaticMeshEditorSubsystem = StaticMesh, "meshes"
fake.get_editor_subsystem = lambda which: Obj(set_lod_from_static_mesh=lod_from, set_lod_screen_sizes=sizes_on)
answer = {"notes": [], "wrong": []}
touched, holed, ARGS = [], {}, {}


def tag(asset, key, value=None):
    if value is None:
        return tags.get((id(asset), key), "")
    tags[id(asset), key] = value


g = {"unreal": fake, "into": "/Game/A", "ARGS": ARGS, "tag": tag, "asset_exists": lambda path: path in world, "load": lambda path, what="": world.get(path, path), "say": lambda where, text: answer[where].append(text),
     "wrong": lambda asset, text: answer["wrong"].append(text), "touch": touched.append, "holes_kept": lambda asset, at: holed.__setitem__(asset, at), "edit": Obj(connect_material_property=lambda node, pin, onto: pins.__setitem__(onto, (node, pin)) or True)}
for name in ("art_grown.py", "art_far.py", "art_fur.py"):
    exec(compile(open(os.path.join(SRC, name)).read(), name, "exec"), g)


def check(cond, what):
    if not cond:
        raise SystemExit("does not hold: %s" % (what,))


# ---- the graphs

WIDE = {"ScalarParameter": 1, "VectorParameter": 3, "Constant": 1, "Constant3Vector": 3, "Time": 1, "PerInstanceRandom": 1, "ShadowReplace": 1, "TwoSidedSign": 1, "TextureCoordinate": 2, "TextureObjectParameter": "picture"}


def wide(node):
    return int(node.output_type[-1]) if node.cls == "Custom" else wide(node.fed[""][0]) if node.cls == "VertexInterpolator" else WIDE.get(node.cls, 3)


def up(node, seen):
    """All that a node reads, itself among it."""
    if id(node) not in seen:
        seen[id(node)] = node
        for one, _ in node.fed.values():
            up(one, seen)
    return seen


os.makedirs(os.path.join(sys.argv[1], "hlsl"), exist_ok=True)
# A coat: each hair throws its light the way its own picture says, for whatever the engine makes of it is a band that wanders only then.
nodes, pins = [], {}
g["FURS"]["Fur"](g["Graph"](Obj(), "M_Art_Fur", lambda cls, x, y, **have: nodes.append(Node(cls=cls, fed={}, **have)) or nodes[-1], lambda a, pin, b, onto: b.fed.__setitem__(onto, (a, pin))))
faces = pins["MP_NORMAL"][0]
check("Way" in faces.fed and faces.fed["Way"][0].parameter_name == "NormalMap" and faces.fed["Way"][0].sampler_type == "SAMPLERTYPE_NORMAL", "a coat's hairs do not face as their picture says: %s" % sorted(faces.fed))
# What light comes through it, and what of its shine was inside a hair, have the coat's own colour, and a dark hair lets next to none in: a dark brown coat glowed brick red.
lets, inner, keeps = (getattr(pins.get(pin, (None, ""))[0], "fed", {}) for pin in ("MP_SUBSURFACE_COLOR", "MP_METALLIC", "MP_BASE_COLOR"))
check("Hue" in lets and lets["Hue"][0] is keeps.get("Hue", (None,))[0] and lets["Through"][0].parameter_name == "Through" and lets["Warm"][0].parameter_name == "Warm", "what comes through a coat is not of its colour")
check("Inner" in inner and inner["Inner"][0].parameter_name == "Inner" and inner["Inner"][0].default_value == 0, "how much of its light was inside a hair")
check("Open" in lets and all(one.get("Open", (None,))[0] is lets["Open"][0] for one in (inner, keeps)) and lets["Open"][0].fed["Hue"][0] is lets["Hue"][0], "a dark coat lets as much light in as a light one")
if "Open" in lets:
    dark = lets["Open"][0].fed["Dark"][0].default_value
    let = lambda most: eval(g["FUR_OPEN"][len("return "):].rstrip(";"), {"saturate": lambda x: min(max(x, 0), 1), "pow": pow, "max": max, "Hue": Obj(r=most, g=most / 2, b=most / 3), "Dark": dark})
    check(let(0.2) == 1 and let(0.08) < 0.2 and let(0.02) < 0.01, "how much light goes into a hair: %s" % [let(0.2), let(0.08), let(0.02)])
for n, node in enumerate([one for one in nodes if one.cls == "Custom"]):
    inputs = [one.input_name for one in node.inputs]
    check(sorted(inputs) == sorted(node.fed) and all(name in node.code for name in inputs), "%s: every input is fed and read: %s" % (node.description, inputs))
    if wide(node) != 3:
        continue                                # hlsl.py shows a colour
    with open(os.path.join(sys.argv[1], "hlsl", "fur%d.json" % n), "w") as f:
        json.dump({"code": node.code, "inputs": dict((name, 1 if node.fed[name][1] == "A" else 4 if node.fed[name][0].cls == "VertexColor" else wide(node.fed[name][0])) for name in inputs), "gives": node.output_type, "more": []}, f)
for way in ("Far", "Turn"):
    nodes, pins, m = [], {}, Obj()

    def new(cls, x, y, **have):
        nodes.append(Node(cls=cls, fed={}, **have))
        return nodes[-1]
    g["FARS"][way](g["Graph"](m, "M_Art_" + way, new, lambda a, pin, b, onto: b.fed.__setitem__(onto, (a, pin))))
    check(m.tangent_space_normal is False and m.two_sided and m.shading_model == "MSM_TWO_SIDED_FOLIAGE", "how it is shaded")
    check(set(pins) == {"MP_WORLD_POSITION_OFFSET", "MP_BASE_COLOR", "MP_OPACITY_MASK", "MP_AMBIENT_OCCLUSION", "MP_ROUGHNESS", "MP_METALLIC", "MP_NORMAL", "MP_PIXEL_DEPTH_OFFSET", "MP_SUBSURFACE_COLOR", "MP_EMISSIVE_COLOR", "MP_SPECULAR"}, sorted(pins))
    for n, node in enumerate([one for one in nodes if one.cls == "Custom"]):
        inputs = [one.input_name for one in node.inputs]
        check(sorted(inputs) == sorted(node.fed) and all(name in node.code for name in inputs), "%s: every input is fed and read: %s, fed %s" % (node.description, inputs, sorted(node.fed)))
        with open(os.path.join(sys.argv[1], "hlsl", "%s%d.json" % (way, n)), "w") as f:
            json.dump({"code": node.code, "inputs": dict((name, wide(node.fed[name][0])) for name in inputs), "gives": node.output_type, "more": [[o.output_name, o.output_type] for o in node.additional_outputs] if hasattr(node, "additional_outputs") else []}, f)
    # One of many copies is known at its corners alone: nothing that asks for its space is read by a pixel but through what hands it on.
    seen = pins["MP_BASE_COLOR"][0]
    check(seen is pins["MP_NORMAL"][0] is pins["MP_OPACITY_MASK"][0], "one node for all of it")
    for name, (node, _) in seen.fed.items():
        check(node.cls == "VertexInterpolator" or not any(one.cls in ("TransformPosition", "Transform", "PerInstanceRandom", "CameraPositionWS") for one in up(node, {}).values()), "%s is asked for at the pixel" % name)
    names = set(node.parameter_name for node in nodes if hasattr(node, "parameter_name"))
    told = {"Far": {"Mid", "Reach", "Views", "Cell", "Through", "Shine", "Glow", "AllRound"}, "Turn": {"Mid", "Reach", "Views", "Cell", "Through", "Shine", "Glow", "Frames", "Wide", "CellHigh", "Seconds", "High", "Tilt"}}[way]
    check(told <= names, "what unreal_grown.rs tells it has a parameter: %s" % sorted(told - names))

# ---- the meshes


def mesh(name, lods, radius, nanite=False, cls=StaticMesh):
    world["/Game/A/" + name] = cls(name=name, lods=[name] + ["%s_LOD%d" % (name, n + 1) for n in range(lods)], sizes=[1.0] + [0.4] * lods, radius=radius, nanite_settings=Obj(enabled=nanite))
    return world["/Game/A/" + name]


def far(name, of, is_="impostor", metres=80.0):
    mesh(name, 0, 700.0)
    world["/Game/A/T_%s_BC" % name[3:]] = "T_%s_BC" % name[3:]
    return {"name": name, "part": name, "lods": [], "far": {"is": is_, "of": of, "metres": metres, "saves": {"tris": [95000, 2], "draws": [2, 1]}}}


near = lambda name, lods: {"name": name, "part": "a", "lods": ["x"] * lods, "far": None}
oak, rock = mesh("SM_Oak", 3, 700.0), mesh("SM_Rock", 0, 100.0, nanite=True)
mesh("SK_Man", 0, 90.0, cls=Obj)
models = [near("SM_Oak", 3), near("SM_Rock", 0), near("SK_Man", 0), far("SM_Oak_Far", ["SM_Oak"]), far("SM_Rock_Far", ["SM_Rock"]), far("SM_Man_Far", ["SK_Man"], "turning", 30.0), far("SM_Street_Far", [{"asset": "SM_Oak"}] * 3, "whole"), far("SM_Hut_Far", ["SM_Hut"])]
g["stands_far"](models)
check(oak.lods == ["SM_Oak", "SM_Oak_LOD1", "SM_Oak_LOD2", "SM_Oak_LOD3", "SM_Oak_Far"] and touched == [oak] and not answer["wrong"], (oak.lods, answer))
last = 16.0 / 9.0 * 700 / 8000
check(abs(oak.sizes[4] - last) < 1e-6 and oak.sizes[1] < 0.5 and all(a > b * 1.3 for a, b in zip(oak.sizes[1:], oak.sizes[2:])) and oak.sizes[0] == 1.0, "each from nearer than the next: %s" % oak.sizes)
notes = "\n".join(answer["notes"])
for word in ("SM_Oak_Far is the last LOD of SM_Oak, from about 80 m on", "SM_Rock is Nanite", "SM_Man_Far stands for SK_Man from 30 m on: a body has no such LOD", "SM_Street_Far stands for 3 things from 80 m on", "Desired Max Draw Distance 8400", "SM_Hut, which is not in /Game/A"):
    check(word in notes, (word, notes))
check(holed == {"T_Oak_Far_BC": 0.4, "T_Rock_Far_BC": 0.4, "T_Man_Far_BC": 0.4, "T_Street_Far_BC": 0.5, "T_Hut_Far_BC": 0.4}, holed)
# The same again changes nothing; another tree gets it anew, at the same place.
g["stands_far"](models)
check(touched == [oak] and len(oak.lods) == 5, "once")
models[0]["part"] = "b"
g["stands_far"](models)
check(touched == [oak, oak] and len(oak.lods) == 5 and oak.lods[4] == "SM_Oak_Far", oak.lods)
print("far: all holds")

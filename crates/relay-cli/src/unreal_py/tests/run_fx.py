# Runs art_fx_looks.py and art_fx.py against a stand-in for the editor's materials and Niagara tools: python3 run_fx.py
# (exit status 0 when all holds). fx_facts.json is what relay-art's export says of one effect of each kind; a test there
# holds it to that. The stand-in answers as UE 5.9.0's NiagaraToolsets does where it was looked at: what a hidden input
# or an unknown name gets is an error, and a system any tool was asked about does not run until it is loaded again.
import copy, hashlib, json, os, re, sys, types

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.dirname(HERE)
FACTS = json.load(open(os.path.join(HERE, "fx_facts.json")))
world, tags, asleep, asked, called = {}, {}, set(), [], []


class Thing(object):
    def __init__(self, path, cls):
        self.path, self.cls, self.have, self.nodes, self.links, self.outs = path, cls, {}, [], [], {}

    def get_path_name(self): return "%s.%s" % (self.path, self.path.rsplit("/", 1)[-1])
    def get_class(self): return types.SimpleNamespace(get_name=lambda: self.cls)
    def set_editor_property(self, key, value): self.have[key] = value
    def get_editor_property(self, key): return self.have.get(key)


class Any(object):
    """Names of the engine's that nothing here depends on."""
    def __init__(self, name): self.name = name
    def __getattr__(self, key): return Any(self.name + "." + key)
    def __repr__(self): return self.name
    def __call__(self, *a, **k): return Thing(self.name, self.name)


# What each node takes, by its pins' names.
PINS = {"Custom": None, "Subtract": ["A", "B"], "AppendVector": ["A", "B"], "ComponentMask": [""], "EyeAdaptationInverse": ["LightValueInput", "AlphaInput"],
        "Multiply": ["A", "B"], "LinearInterpolate": ["A", "B", "Alpha"], "SceneColor": [""]}


class Lib(object):
    def create_material_expression(m, cls, x, y):
        e = Thing(cls.name, cls.name.split("MaterialExpression")[-1])
        m.nodes.append(e)
        return e

    def connect_material_expressions(a, pin, b, onto):
        pins = PINS.get(b.cls, [])
        if pins is None:
            pins = [p.have["input_name"] for p in b.have["inputs"]]
        if onto not in pins:
            return False
        b.links.append((onto, a))
        return True

    def connect_material_property(e, pin, prop): return True
    def recompile_material(m): return []
    def delete_all_material_expressions(m): m.nodes.clear()
    def delete_material_expression(m, e): m.nodes.remove(e)
    def set_material_instance_parent(mi, parent): mi.have["parent"] = parent
    def set_material_instance_vector_parameter_value(mi, k, v): mi.have[k] = v
    set_material_instance_scalar_parameter_value = set_material_instance_texture_parameter_value = set_material_instance_vector_parameter_value
    def get_material_instance_texture_parameter_value(mi, k): return mi.have.get(k)
    def update_material_instance(mi): pass


# ---- the tools

MODULES = {"EmitterUpdateScript": ["EmitterState"], "ParticleSpawnScript": ["InitializeParticle"], "ParticleUpdateScript": ["ParticleState"], "EmitterSpawnScript": []}


def tool(name, a):
    ref = a.get("system") or a.get("emitterRef", a.get("moduleLocationRef", a.get("stackInputRef", a.get("newRendererLocation", a.get("rendererRef", {}))))).get("system")
    if name == "CreateNiagaraSystem":
        path = "%s/%s" % (a["assetPath"], a["assetName"])
        assert path not in world, "a system cannot be made over another"
        world[path] = Thing(path, "NiagaraSystem")
        world[path].kicks = 0
        world[path].user, world[path].emitters = [], {"Fountain": {"modules": copy.deepcopy(MODULES), "renderers": [{}], "in": {}}}
        return {}
    path = ref["refPath"].split(".")[0]
    s = world[path]
    asked.append(path)
    called.append((name, json.dumps(a)))
    asleep.add(path)
    if name == "AddUserVariables":
        s.user += a["variablesToAdd"]
        return {}
    if name == "GetUserVariables":
        return {"returnValue": {"userVariables": s.user}}
    if name == "GetSystemSummary":
        return {"returnValue": {"emitters": [{"emitterName": n} for n in s.emitters]}}
    if name == "AddEmitter":
        assert a["emitterName"] not in s.emitters
        # What is there compiles as it is, all but the last one that was said.
        for e in s.emitters.values():
            e["whole"] = e.get("whole", True)
        s.emitters[a["emitterName"]] = {"modules": copy.deepcopy(MODULES), "renderers": [{"kind": "Sprite"}], "in": {}, "whole": False}
        return {}
    at = next(v for v in a.values() if isinstance(v, dict) and "emitterName" in v)
    e = s.emitters[at["emitterName"]]
    if name == "RemoveEmitter":
        del s.emitters[at["emitterName"]]
        s.kicks += at["emitterName"] == "Spare"
    elif name == "RemoveRenderer":
        del e["renderers"][at["rendererIndex"]]
    elif name == "AddRenderer":
        e["renderers"].append({"kind": re.search(r"Niagara(\w+)RendererProperties", a["rendererClass"]["refPath"]).group(1)})
    elif name == "SetRendererData":
        have, some = e["renderers"][at["rendererIndex"]], json.loads(a["rendererData"]["propertyValues"])
        assert "InverseExposureBlend" not in some or have.get("bOverrideInverseExposureBlend"), "InverseExposureBlend is disabled by its EditCondition"
        have.update(some)
    elif name == "GetRendererData":
        return {"returnValue": dict(e["renderers"][at["rendererIndex"]], ColorBinding={"bBindingExistsOnSource": e["whole"]})}
    elif name == "GetEmitterInputValues":
        return {"returnValue": [{"moduleName": m, "inputs": [{"name": k.split("/")[2], "value": v} for k, v in e["in"].items() if k.split("/")[1] == m]} for ms in e["modules"].values() for m in ms]}
    elif name == "AddModule":
        made = a["moduleAsset"]["refPath"].rsplit(".", 1)[-1]
        e["modules"][at["scriptName"]].append(made)
        return {"returnValue": {"moduleName": made}}
    elif name == "AddSetParametersModule":
        made = "SetVariables_%032X" % (len(asked) * 7919)
        e["modules"][at["scriptName"]].append(made)
        for p in a["parameters"]:
            e["in"]["%s/%s/%s" % (at["scriptName"], made, p["variable"]["name"])] = None
        return {"returnValue": {"moduleName": made}}
    elif name == "SetStackInputData":
        assert at["moduleName"] in e["modules"][at["scriptName"]], "%s is no module of %s" % (at["moduleName"], at["scriptName"])
        key = "%s/%s/%s" % (at["scriptName"], at["moduleName"], at["inputNameStack"][0])
        assert "%" not in str((a["inputData"].get("value") or {}).get("hlslExpression", "")), "Integer modulo/remainder is not an allowed operation"
        assert not at["moduleName"].startswith("SetVariables") or key in e["in"], key
        if key.endswith("Loop Duration Mode"):
            assert "NewEnumerator1" in json.dumps(e["in"].get(key.replace("Duration Mode", "Behavior"))), "hidden until it is to go once"
        # What stands is said again: that is what has it compiled whole.
        e["whole"] = e["whole"] or e["in"][key] is not None and e["in"][key] != a["inputData"] if key in e["in"] else e["whole"]
        e["in"][key] = a["inputData"]
    else:
        raise AssertionError("no tool " + name)
    return {}


class Registry(object):
    def is_available(): return True

    def execute_tool(box, name, args):
        assert box == "NiagaraToolsets.NiagaraToolset_System"
        try:
            return types.SimpleNamespace(error="", value=json.dumps(tool(name, json.loads(args))))
        except AssertionError as error:
            return types.SimpleNamespace(error=str(error), value="")


def reload_packages(packages):
    for p in packages:
        # A system that was put together runs once it was whole, and an emitter came and went, and it was loaded, twice.
        if p.cls == "NiagaraSystem" and p.kicks >= 2 and all(e["whole"] for e in p.emitters.values()):
            asleep.discard(p.path)
    return True, ""


def spawn(world_, system, at, auto_destroy):
    assert not auto_destroy
    out.append(system.path)
    return types.SimpleNamespace(is_active=lambda: system.path not in asleep, destroy_component=lambda c: out.remove(system.path))


out = []


def duplicate(a, b):
    world[b] = copy.deepcopy(world[a])
    world[b].path = b
    return world[b]


unreal = types.ModuleType("unreal")
unreal.__getattr__ = lambda name: Any(name) if name != "__file__" else None
unreal.Object = Thing
unreal.CustomInput = lambda: Thing("pin", "pin")
unreal.LinearColor = lambda *c: tuple(c)
unreal.get_editor_subsystem = lambda kind: types.SimpleNamespace(get_editor_world=lambda: None)
unreal.NiagaraFunctionLibrary = types.SimpleNamespace(spawn_system_at_location=spawn)
unreal.EditorAssetLibrary = types.SimpleNamespace(save_asset=lambda p, only: True, duplicate_asset=duplicate, delete_asset=lambda p: (world.pop(p), asleep.discard(p)))
engine = {"version": "5.9.0-1+++UE5+Release-5.9", "r.MegaLights.EnableForProject": 1, "r.RayTracing": 1}
cleared = []
unreal.SystemLibrary = types.SimpleNamespace(execute_console_command=lambda world, what: cleared.append((what, len(called))), get_engine_version=lambda: engine["version"], get_console_variable_int_value=lambda name: engine.get(name, 0))
unreal.EditorLoadingAndSavingUtils = types.SimpleNamespace(reload_packages=reload_packages)
unreal.load_package = lambda p: world[p]


def run(effects, plugin=True, **more):
    """One import: what it answers."""
    if plugin:
        unreal.ToolsetRegistry, unreal.NiagaraToolset_System = Registry, object
    else:
        for name in ("ToolsetRegistry", "NiagaraToolset_System"):
            unreal.__dict__.pop(name, None)
        unreal.__getattr__ = None
        del unreal.__getattr__
        unreal.__getattr__ = lambda name: (_ for _ in ()).throw(AttributeError(name)) if name in ("ToolsetRegistry", "NiagaraToolset_System") else Any(name)
    del asked[:]
    answer = dict((k, []) for k in ("new", "renewed", "unchanged", "kept", "failed", "wrong", "notes"))
    touched = {}

    def import_tasks(tasks):
        for t in tasks:
            path = "%s/%s" % (t.have["destination_path"], t.have["destination_name"])
            world[path] = Thing(path, "Texture2D")

    def create(name, folder, cls, factory):
        path = "%s/%s" % (folder, name)
        world[path] = Thing(path, cls.name)
        return world[path]

    words = {"unreal": unreal, "json": json, "os": os, "re": re, "math": __import__("math"), "hashlib": hashlib, "ARGS": dict(more, effects=effects), "answer": answer, "into": "/Game/A", "looked_over": set(), "checked": {},
             "short": lambda p: p.rsplit("/", 1)[-1], "package": lambda a: a.path, "kind": lambda a: a.cls, "asset_exists": lambda p: p in world, "load": lambda p, *a: Thing(p, "Texture2D") if p.startswith("/Engine/") else world[p], "touch": lambda a: touched.__setitem__(a.path, a),
             "say": lambda k, t: answer[k].append(t) if t not in answer[k] else None, "has": lambda m, k: True, "drawing": lambda m: hashlib.md5(repr([n.have.get("code") for n in m.nodes]).encode()).hexdigest(), "shown_by": lambda mi, v: "same",
             "tools": types.SimpleNamespace(create_asset=create, import_asset_tasks=import_tasks), "edit": Lib,
             "SLOTS": {"color": "BaseColorMap", "normal": "NormalMap", "orm": "ORMMap", "glow": "EmissiveMap"}}

    def tag(asset, name, value=None):
        if value is None:
            return tags.get((asset.path, name), "")
        tags[(asset.path, name)] = value
    words["tag"] = tag
    for f in ("art_fx_looks.py", "art_fx.py"):
        exec(compile(open(os.path.join(SRC, f)).read(), f, "exec"), words)
    words["effects"]()
    words["effects_awake"](sorted(touched))
    return answer


def check(cond, what):
    if not cond:
        print("no:", what)
        sys.exit(1)


def files(facts):
    """The facts, with a real file for each picture."""
    out = copy.deepcopy(facts)
    for one in out:
        one["pictures"] = dict((k, os.path.join(sys.argv[1], v)) for k, v in one["pictures"].items())
        for path in one["pictures"].values():
            open(path, "wb").write(os.path.basename(path).encode())
    return out


def declared(code):
    """The names a look's code gives to what it works out."""
    for some in re.findall(r"(?<![\w.])(?:float|int|bool)[234]?\s+([A-Za-z_]\w*\s*(?:=[^;]*)?);", code):
        deep, word = 0, ""
        for c in some + ",":
            deep += c in "([{"
            deep -= c in ")]}"
            if c == "," and not deep:
                yield re.match(r"\s*(\w+)", word).group(1)
                word = ""
            else:
                word += c


# No engine compiles them here, but a name that is given may not be given again, and what is cut out may not ask how far
# off what is behind it is.
looks = {"hashlib": __import__("hashlib"), "unreal": unreal}
exec(compile(open(os.path.join(SRC, "art_fx_looks.py")).read(), "art_fx_looks.py", "exec"), looks)
for look, (on, reads, code, own) in [(look, (list(of) + [""])[:4]) for look, of in looks["FX_LOOKS"].items()]:
    check(bool(own) == ("burns" in on or on in ("decal", "solid")), "M_FX_%s: what burns in it is said by itself" % look)
    names = list(declared(code))
    given = set("X Glow Luck Core Main Edge More UV Behind Ahead P Eye Clock Hit Lean Normal Hot Ash N".split()) | set(reads)
    check(not given & set(names) and (on == "mesh" or names), "M_FX_%s says anew what %s is" % (look, given & set(names)))
    check("leaf" not in on or "Behind" not in code, look)
    check(".Sample(" not in code, "M_FX_%s: a ray that finds it has no pixel beside it; Texture2DSample knows" % look)

for f in FACTS:
    if f["kind"] == "flame":
        check("float4(%s)" % ", ".join("%g" % x for x in f["film_full"]) in looks["FX_LOOKS"]["Flame"][2], "a flame's film is measured by %s" % f["film_full"])
        check("float3(%s)" % ", ".join("%g" % x for x in f["film_full"][:3]) in looks["FX_LOOKS"]["Blaze"][2], "and so is a torn one's")
    if "goes" in f and "Way" in f["pictures"]:
        check("%g" % (2 * f["goes"]) in looks["FX_LOOKS"]["Blaze" if f["kind"] == "flame" else "Blast"][2], "how far a film's picture says it goes is %s" % f["goes"])

all_ = files(FACTS)

# Without the plugin: what can be made is, and it is said what to switch on.
a = run(all_[:1], plugin=False)
check(not a["failed"] and any("NiagaraToolsets" in n for n in a["notes"]) and not any(p.endswith("/NS_Orb") for p in world), a)
check("/Game/Relay/M_FX_Orb" in world and "/Game/Relay/T_FX_Flow" in world, "its looks are there")
world.clear(), tags.clear()

a = run(all_)
check(not a["failed"] and not a["wrong"], a)
check(not any(e.cls == "SceneDepth" for e in world["/Game/Relay/M_FX_Leaf"].nodes), "only what is seen through may read the depth of what is behind it")
# What a look's code reads is handed to it, or made in it: the engine says no to the rest, and nothing here would.
for path in [p for p in world if p.startswith("/Game/Relay/M_FX_")]:
    for e in world[path].nodes:
        if "code" in e.have:
            code, pins = re.sub(r"//.*", "", e.have["code"]), [p.have["input_name"] for p in e.have.get("inputs", [])]
            for name in ("Core", "Main", "Edge", "More", "UV", "Behind", "Ahead", "P", "Eye", "Clock", "Hit", "Lean", "Paint", "Coals", "Flow", "Film"):
                used = re.search(r"(?<![\w.])%s(?!\w)" % name, code)
                check(not used or name in pins or re.search(r"(?:float\d?\s|,\s)%s\s*=" % name, code), "%s reads %s, which nothing gives it" % (path, name))
systems = [p for p in world if world[p].cls == "NiagaraSystem"]
check(sorted(systems) == sorted("/Game/A/NS_" + f["effect"] for f in FACTS), systems)
check(not asleep and not out, "%s would not run, %s was left" % (asleep, out))
for f in FACTS:
    s = world["/Game/A/NS_" + f["effect"]]
    user = set(v["name"] for v in s.user)
    check(set(("User.Color", "User.Core", "User.Edge", "User.Size", "User.Glow", "User.Light")) <= user, user)
    check("Fountain" not in s.emitters and s.emitters, s.emitters.keys())
    lights = 0
    for name, e in s.emitters.items():
        r = e["renderers"]
        check(len(r) == 1, "%s of %s has %d renderers" % (name, f["effect"], len(r)))
        # Beside its lamp a fire has the faint light all it lights gives back, and what goes off the small fires it leaves.
        lights += r[0]["kind"] == "Light" and name not in ("Fill", "Glows")
        wears = [r[0]["Material"]] if "Material" in r[0] else [m["ExplicitMat"] for m in r[0].get("OverrideMaterials", [])]
        check(r[0]["kind"] == "Light" or wears and all(m["refPath"].split(".")[0] in world for m in wears), r[0])
        known = set(k.rsplit("/", 1)[-1] for k in e["in"])
        for key, value in e["in"].items():
            check(value is not None, "%s: %s of %s is never said" % (f["effect"], key, name))
            line = value["value"].get("hlslExpression") if isinstance(value.get("value"), dict) else None
            if line is None:
                continue
            check(not re.search(r"\b(smoothstep|cross)\(", line), "5.9 drops a script with this in it: " + line)
            check(not re.search(r"(?<!\bfrac\()\bfrac\((?!frac\()", line), "on the processor this is under nought where its number is: " + line)
            check(line.count("(") == line.count(")") and "None" not in line and "%" not in line, line)
            check(set(re.findall(r"User\.\w+", line)) <= user, "%s reads %s" % (line, set(re.findall(r"User\.\w+", line)) - user))
            own = set(re.findall(r"(?:Particles|Emitter)\.[A-Z]\w*", line)) - known - set(["Particles." + x for x in ("UniqueID", "Age", "NormalizedAge", "Velocity", "Position", "Lifetime")] + ["Emitter.ExecutionState"])
            check(not own, "%s of %s reads %s, which nothing sets" % (name, f["effect"], own))
    # What is a thing gives no light.
    check(lights == (0 if f["kind"] in ("leaves", "petals", "feathers", "ash", "snow", "rain", "dust", "splash", "water") else 1), "%s has %d lamps" % (f["effect"], lights))

# The same again is nothing to do, and no tool is asked about what is there.
a = run(all_)
check(not a["new"] and not a["renewed"] and not asked, (a, asked[:3]))

# Another colour: only that one is made again, where it stands.
other = files(FACTS)
other[0]["color"] = [0.1, 0.2, 1.0]
was = world["/Game/A/NS_" + FACTS[0]["effect"]]
del called[:]
a = run(other)
check(a["renewed"] == ["NS_" + FACTS[0]["effect"]] and world["/Game/A/NS_" + FACTS[0]["effect"]] is was and not asleep, a)

# And no more of it is said again than what is another: the engine compiles what it is told.
check(not any(name.startswith("Add") and name != "AddUserVariables" and '"Spare"' not in told for name, told in called), sorted(set(name for name, _ in called)))
check(json.dumps([0.1, 0.2, 1.0])[1:-1].split(", ")[0] in "".join(told for name, told in called if name == "AddUserVariables"), "its colour is told")

# What somebody changed stays, and is not asked about: that would stop it in the editor.
was.emitters[next(iter(was.emitters))]["renderers"][0]["SortOrder"] = 3
other[0]["color"] = [1.0, 1.0, 1.0]
a = run(other)
check(len(a["kept"]) == 1 and was.path not in asked and not asleep & set(world), (a, asked[:3]))
check(not any("Relay_" in p for p in world), "the copy that was looked at is gone")
look = world["/Game/Relay/M_FX_Orb"]
look.nodes[0].have["code"] = "somebody's"
a = run(other)
check(look.nodes[0].have["code"] == "somebody's" and "M_FX_Orb" not in a["renewed"], a)
a = run(other, all=True)
check("NS_" + FACTS[0]["effect"] in a["renewed"] and not a["kept"] and not asleep & set(world), a)
check("M_FX_Orb" in a["renewed"] and not any(n.have.get("code") == "somebody's" for n in world["/Game/Relay/M_FX_Orb"].nodes), "with all: true a look is as it was made again")

# One the tools break off in the middle of leaves nothing half made, and is made the next time.
world.pop("/Game/A/NS_" + FACTS[1]["effect"])
whole, tool = tool, lambda name, a: (_ for _ in ()).throw(AssertionError("no more")) if name == "SetRendererData" else whole(name, a)
a = run(other)
check(len(a["failed"]) == 1 and "/Game/A/NS_" + FACTS[1]["effect"] not in world, a)
tool = whole
a = run(other)
check(a["new"] == ["NS_" + FACTS[1]["effect"]] and not a["failed"], a)

# A look somebody deleted is made again, and what wore it wears it again: in the engine it has a hole there.
wet = [f for f in FACTS if f["kind"] == "splash"][0]
for look in ("M_FX_Crown", "M_FX_Drop"):
    world.pop("/Game/Relay/" + look)
    for x in world.values():
        if x.cls == "NiagaraSystem":
            for e in x.emitters.values():
                for r in e["renderers"]:
                    if (r.get("Material") or {}).get("refPath", "").startswith("/Game/Relay/%s." % look):
                        r["Material"] = None
        elif getattr(x.have.get("parent"), "path", "") == "/Game/Relay/" + look:
            x.have["parent"] = None
a = run(files([wet]))
check(sorted(a["new"]) == ["M_FX_Crown", "M_FX_Drop"] and "NS_" + wet["effect"] in a["renewed"] and "MI_FX_" + wet["effect"] in a["renewed"] and not a["kept"], a)
check(all(r[0].get("Material", 1) for r in (e["renderers"] for e in world["/Game/A/NS_" + wet["effect"]].emitters.values())), "no hole is left")
check(world["/Game/A/MI_FX_" + wet["effect"]].have["parent"] is world["/Game/Relay/M_FX_Crown"], "nor in its instance")
# A fire's shadows want MegaLights: said once, and only where they are off.
engine["r.MegaLights.EnableForProject"] = 0
a = run(files([one for one in FACTS if one.get("lights_cd")][:2]), all=True)
check(sum("MegaLights" in n for n in a["notes"]) == 1, a["notes"])
engine["r.MegaLights.EnableForProject"] = 1
check(not any("MegaLights" in n for n in run(files([one for one in FACTS if one.get("lights_cd")][:2]), all=True)["notes"]), "and not where they are on")
# What an explosion bursts flies in what is made for that, with its own pictures: the material a game's things share is not touched.
shared, own = Thing("/Game/Relay/M_Art", "Material"), Thing("/Game/A/MI_Keg", "MaterialInstanceConstant")
own.have.update(parent=shared, BaseColorMap=Thing("/Game/A/T_Keg_BC", "Texture2D"))
world.update({"/Game/Relay/M_Art": shared, "/Game/A/MI_Keg": own})
for name in ("SM_Keg_Torn", "SM_Keg_Lid"):
    world["/Game/A/" + name] = Thing("/Game/A/" + name, "StaticMesh")
    world["/Game/A/" + name].have["static_materials"] = [types.SimpleNamespace(get_editor_property=lambda key: own)]
    world["/Game/A/" + name].get_bounds = lambda: types.SimpleNamespace(box_extent=types.SimpleNamespace(x=30.0, y=30.0, z=45.0))
burst = dict([one for one in FACTS if one["kind"] == "explosion"][0], effect="Keg", bursts=["SM_Keg_Torn", "SM_Keg_Lid"])
del cleared[:], called[:]
a = run(files([burst]))
check(not a["failed"] and not a["wrong"] and "M_FX_Torn" in a["new"] and "MI_FX_Keg_MI_Keg" in a["new"], a)
check(world["/Game/A/MI_FX_Keg_MI_Keg"].have["parent"] is world["/Game/Relay/M_FX_Torn"] and "used_with_niagara_mesh_particles" not in shared.have, "it wears its own")
# All of it is one frame to the editor, which would keep what each call leaves until that is over: 14 GB for this one.
gaps = [b[1] - a_[1] for a_, b in zip(cleared, cleared[1:])]
check(len(cleared) > 8 and all(what == "OBJ GC" for what, _ in cleared) and max(gaps) <= 40, (len(cleared), max(gaps or [0])))
check({"Shell", "Lid"} <= set(world["/Game/A/NS_Keg"].emitters), list(world["/Game/A/NS_Keg"].emitters))
# 5.8 has the plugin and asks for other words: only the materials are made there.
engine["version"] = "5.8.2-1+++UE5+Release-5.8"
a = run(files([one for one in FACTS if one.get("lights_cd")][:1]), all=True)
check(not a["failed"] and any("Unreal 5.9" in n for n in a["notes"]), a)
print("ok")

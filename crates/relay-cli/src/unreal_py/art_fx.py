# A recipe's effects in the game: for each a Niagara system, NS_<name>, made here emitter by emitter, with its colours,
# size, brightness, light and where it goes to as User parameters. art_fx_looks.py has the materials. Runs before
# import_art.py and uses its words.
#
# Unreal's Python has no way into Niagara but one: the plugin NiagaraToolsets (5.9, experimental, off unless switched
# on), whose tools ToolsetRegistry calls by name with JSON. They make a system from a template, add emitters, modules
# and renderers, and set any input to a number, a link or a line of HLSL, which is all that is used here. Without the
# plugin the pictures and materials come, and a note says what is missing. Six things of the engine, found by trying:
# - the tools do not wait for the system to compile, and what they are told meanwhile is left out of it: the emitters said
#   last are white squares, though every line of them is right. A line said again, changed, has it compiled whole (fx_again);
# - a system they made or were asked about, if only to read it, does not start any more, though it compiles without a fault,
#   until an emitter came and went and it was saved and loaded again (effects_awake). So what may be somebody's work is
#   never asked about: a copy of it is (fx_changed);
# - particles that the processor moves know no remainder of whole numbers (%): fmod of floats;
# - and to them the frac of what is under nought is under nought too, so what falls would leave its cube of air by the
#   floor and not come back: fx_round;
# - a value of a renderer whose switch is off is refused: switches are said first, by themselves (Emitter.draw);
# - a system cannot be made over one that is there. It is emptied and filled again, and keeps who refers to it.

FX_CLEARS = 24  # after so many calls
FX_TOOLS = "NiagaraToolsets.NiagaraToolset_System"
FX_KINDS = {"float": ("Niagara.NiagaraFloat", ["value"]), "int": ("Niagara.NiagaraInt32", ["value"]), "bool": ("Niagara.NiagaraBool", ["value"]), "place": ("Niagara.NiagaraPosition", "xyz"),
            "two": ("CoreUObject.Vector2f", "xy"), "three": ("CoreUObject.Vector3f", "xyz"), "four": ("CoreUObject.Vector4f", "xyzw"), "quat": ("CoreUObject.Quat4f", "xyzw"), "color": ("CoreUObject.LinearColor", "rgba")}


def fx_call(tool, **args):
    told = unreal.ToolsetRegistry.execute_tool(FX_TOOLS, tool, json.dumps(args))
    if str(told.error):
        raise RuntimeError("%s: %s" % (tool, str(told.error)[:600]))
    return json.loads(str(told.value) or "null")


def fx_ready():
    """Why Niagara cannot be reached, in words; None when it can."""
    # 5.8 has the plugin too, with other names for what its tools are told.
    if not hasattr(unreal, "ToolsetRegistry") or not hasattr(unreal, "NiagaraToolset_System") or unreal.SystemLibrary.get_engine_version().startswith("5.8"):
        return "this editor's Python has no way into Niagara: it comes with the plugin NiagaraToolsets of Unreal 5.9 (Edit, Plugins, \"Niagara Toolsets\"; restart). Switch it on and bring the recipe again"
    if not unreal.ToolsetRegistry.is_available():
        return "the plugin NiagaraToolsets is on, and its tools do not answer yet; bring the recipe again"
    return None


def at_(path):
    return {"refPath": path}


def value_(kind_, value):
    struct, keys = FX_KINDS[kind_]
    return {"struct": at_("/Script/" + struct), "value": dict(zip(keys, value if isinstance(value, (list, tuple)) else [value] * len(keys)))}


def named_(name, kind_):
    return {"name": name, "type": {"classStructOrEnum": at_("/Script/" + FX_KINDS[kind_][0])}}


def fx_do(system, step, names):
    """One step of what makes a system, as `Emitter` writes them down. `names` is what the engine called the modules so far."""
    how, of, args = step
    me = {"system": at_(system), "emitterName": of}
    if how == "AddUserVariables":
        fx_call(how, system=at_(system), variablesToAdd=args)
    elif how == "AddEmitter":
        fx_call(how, system=at_(system), templateEmitter=at_("/Niagara/DefaultAssets/Templates/Emitters/Minimal.Minimal"), emitterName=of)
    elif how == "AddModule":
        names.append(fx_call(how, moduleLocationRef=dict(me, scriptName=args[0]), moduleAsset=at_("%s.%s" % (args[1], short(args[1]))))["returnValue"]["moduleName"])
    elif how == "AddSetParametersModule":
        names.append(fx_call(how, moduleLocationRef=dict(me, scriptName=args[0]), parameters=args[1])["returnValue"]["moduleName"])
    elif how == "SetStackInputData":
        script, module, what, value = args
        fx_call(how, stackInputRef=dict(me, scriptName=script, moduleName=names[module] if isinstance(module, int) else module, inputNameStack=[what]), inputData=value)
    elif how == "Renderer":
        fx_call("RemoveRenderer", rendererRef=dict(me, rendererIndex=0))
        fx_call("AddRenderer", newRendererLocation=me, rendererClass=at_("/Script/Niagara.Niagara%sRendererProperties" % args))
    else:
        fx_call("SetRendererData", rendererRef=dict(me, rendererIndex=0), rendererData={"propertyValues": args})


def fx_parts(steps, wears):
    """What a system is made of whatever its numbers are, as a word, and each step as one: where only numbers and lines are others,
    those alone are said again, in place, and the engine compiles no more than what they are in. `wears`: its materials, each
    with the word it was made with, for one that was deleted and is there again has left a hole."""
    word = lambda x: hashlib.md5(json.dumps(x, sort_keys=True).encode()).hexdigest()[:10]
    shape = [wears]
    for how, of, args in steps:
        if how == "SetStackInputData" and "Enum" not in args[3]["struct"]["refPath"]:
            args = args[:3]
        elif how == "AddUserVariables":
            args = [(one["name"], one.get("type")) for one in args]
        shape.append((how, of, args))
    return {"shape": word(shape), "said": [word(step) for step in steps]}


def fx_all(system, steps, names):
    """All of them, one after another. This is one frame to the editor, which clears away between frames alone: what each call
    left lying, a copy of the whole system, was kept until all were done, and a large blast's four hundred took 14 GB."""
    for i, step in enumerate(steps):
        fx_do(system, step, names)
        if i % FX_CLEARS == FX_CLEARS - 1:
            fx_clear()


def fx_clear():
    unreal.AutomationUtilsBlueprintLibrary.finish_all_asset_compilation()
    unreal.SystemLibrary.execute_console_command(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(), "OBJ GC")


class Emitter(object):
    """One emitter, from the engine's smallest: `steps` is where it writes down what makes it, for `fx_do`."""
    SPAWN, UPDATE, BORN, FRAME = "EmitterSpawnScript", "EmitterUpdateScript", "ParticleSpawnScript", "ParticleUpdateScript"

    def __init__(self, steps, name):
        self.steps, self.name, self.stays = steps, name, False
        self.step("AddEmitter", None)
        # It goes round by itself for as long as the system does.
        for what, enum, which in (("Life Cycle Mode", "ENiagaraEmitterLifeCycleMode", 1), ("Loop Behavior", "ENiagara_EmitterStateOptions", 0)):
            self.put(self.UPDATE, "EmitterState", what, {"struct": at_("/Script/NiagaraEditor.NiagaraExt_StackInputData_Enum"), "value": {"enum": at_("/Niagara/Enums/%s.%s" % (enum, enum)), "enumName": "%s::NewEnumerator%d" % (enum, which)}})

    def step(self, how, args):
        self.steps.append((how, self.name, args))

    def put(self, script, module, what, value):
        self.step("SetStackInputData", (script, module, what, value))

    def module(self, script, path):
        """Adds one of the engine's modules; which of those that were added it is."""
        self.step("AddModule", (script, path))
        return sum(how in ("AddModule", "AddSetParametersModule") for how, _, _ in self.steps) - 1

    def all_at_once(self, many):
        """So many, at the start, that stay as long as it runs, and go out within a second when it is told to stop."""
        burst = self.module(self.UPDATE, "/Niagara/Modules/Emitter/SpawnBurst_Instantaneous")
        self.put(self.UPDATE, burst, "Spawn Count", value_("int", many))
        # In its first round only. (A round that never ends would burst in every frame: its age stays 0.)
        self.put(self.UPDATE, burst, "UseLoopCountLimit", value_("bool", -1))
        self.stays = True
        return self.frame(("Particles.Lifetime", "float", "Emitter.ExecutionState == 0 ? Particles.Age + 1 : Particles.Lifetime"))

    def at_once(self, many):
        """So many, once, each for as long as it lives; then it is over, and so is the system."""
        burst = self.module(self.UPDATE, "/Niagara/Modules/Emitter/SpawnBurst_Instantaneous")
        self.put(self.UPDATE, burst, "Spawn Count", value_("int", many))
        self.put(self.UPDATE, burst, "UseLoopCountLimit", value_("bool", -1))
        self.put(self.UPDATE, "EmitterState", "Loop Behavior", {"struct": at_("/Script/NiagaraEditor.NiagaraExt_StackInputData_Enum"), "value": {"enum": at_("/Niagara/Enums/ENiagara_EmitterStateOptions.ENiagara_EmitterStateOptions"), "enumName": "ENiagara_EmitterStateOptions::NewEnumerator1"}})
        return self

    def rate(self, a_second):
        self.put(self.UPDATE, self.module(self.UPDATE, "/Niagara/Modules/Emitter/SpawnRate"), "SpawnRate", value_("float", a_second))
        return self

    def set(self, script, *what):
        """Attributes, each (name, kind, a line of HLSL). One cannot read another of the same call."""
        self.step("AddSetParametersModule", (script, [{"variable": named_(name, kind_), "defaultValue": value_(kind_, 0)} for name, kind_, _ in what]))
        made = sum(how in ("AddModule", "AddSetParametersModule") for how, _, _ in self.steps) - 1
        for name, _, line in what:
            self.put(script, made, name, {"struct": at_("/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression"), "value": {"hlslExpression": line}})
        return self

    def born(self, *what):
        return self.set(self.BORN, *what)

    def frame(self, *what):
        return self.set(self.FRAME, *what)

    def draw(self, how, **have):
        """Its renderer. The one it came with draws sprites."""
        if self.stays and how == "Decal":
            self.frame(("Particles.DecalFade", "float", "saturate(Particles.Lifetime - Particles.Age)"))
        elif self.stays:
            self.frame(("Particles.Color", "color", "Particles.Color * float4(%s, saturate(Particles.Lifetime - Particles.Age))" % ("(saturate(Particles.Lifetime - Particles.Age)).xxx" if how == "Light" else "1, 1, 1")))
        if how != "Sprite":
            self.step("Renderer", how)
        for key, value in list(have.items()):
            if isinstance(value, unreal.Object):
                have[key] = at_(value.get_path_name())
        # What only counts when a switch is on, or off, is refused until that is: the switches go first, and one before those.
        first = lambda key, value: 0 if key == "bAllowMegaLights" else 1 if isinstance(value, bool) else 2
        for some in ({key: value for key, value in have.items() if first(key, value) == k} for k in range(3)):
            if some:
                self.step("SetRendererData", json.dumps(some, sort_keys=True))
        return self


# What the lines of HLSL below are put together from. A particle's place is the world's; what an effect says of itself is
# told from the component that has it, along its axes and in its size.
FX_OWNER = "Engine.Owner.Position"
FX_COLORS = [("Particles.Color", "color", "float4(User.Color.rgb, 1)"), ("Particles.DynamicMaterialParameter", "four", "float4(User.Core.rgb, User.Glow)")]


def fx_out(v):
    """A way or an offset of the component's own, in the world."""
    return "(Engine.Owner.SystemXAxis * {0}.x * Engine.Owner.Scale.x + Engine.Owner.SystemYAxis * {0}.y * Engine.Owner.Scale.y + Engine.Owner.SystemZAxis * {0}.z * Engine.Owner.Scale.z)".format(v)


def fx_edge(luck="Particles.Luck"):
    return ("Particles.DynamicMaterialParameter1", "four", "float4(User.Edge.rgb, %s)" % luck)


def fx_more(*numbers):
    return ("Particles.DynamicMaterialParameter2", "four", "float4(%s)" % ", ".join(str(n) for n in numbers))


def fx_round(x):
    """`frac`, over nought for what is under it as well."""
    return "frac(frac(%s) + 1)" % x


def fx_soft(a, b, x):
    """`smoothstep`: with it in a line, 5.9 leaves out all that the script sets and says nothing."""
    t = "saturate(((%s) - %s) / %s)" % (x, a, round(b - a, 6))
    return "(%s * %s * (3.0 - 2.0 * %s))" % (t, t, t)


def fx_cross(a, b):
    """`cross`, which goes the same way."""
    return "(({0}).yzx * ({1}).zxy - ({0}).zxy * ({1}).yzx)".format(a, b)


FX_ANY = "normalize(rand(float3(1, 1, 1)) * 2 - 1 + float3(0.001, 0, 0))"
FX_LUCK = ("Particles.Luck", "float", "rand(1.0)")
FX_SPOT = "(%s.x * Engine.Owner.Scale.x)"


def ue_cm(p):
    """Metres of a recipe, whose front is -Y and whose right is +X, as the game's centimetres."""
    return [round(p[0] * 100, 3), round(-p[1] * 100, 3), round(p[2] * 100, 3)]


class Effect(object):
    def __init__(self, facts, path, looks, shards=()):
        self.f, self.path, self.name, self.looks = facts, path, short(path), looks
        self.system = "%s.%s" % (path, self.name)
        self.cm = facts["size_m"] * 100
        self.shards, self.steps = shards, []

    def user(self, name, kind_, value, about):
        self.steps.append(("AddUserVariables", None, [dict(named_("User." + name, kind_), defaultValue=value_(kind_, value), description=about)]))

    def emitter(self, name):
        return Emitter(self.steps, name)

    def make(self):
        f = self.f
        for name, key, about in (("Color", "color", "What most of it is"), ("Core", "core", "Its hottest part"), ("Edge", "edge", "Its edge, and what is faint")):
            # Leaves have their colours in their picture, and are stained from white.
            self.user(name, "color", [1.0] * 4 if "Shapes" in f["pictures"] else f[key] + [1.0], about)
        self.user("Size", "float", self.cm, {"beam": "How wide, cm", "stream": "How wide, cm", "lightning": "How thick, cm: 4 is as it was drawn", "trail": "How much of the blade leaves it, 0 to 1", "aura": "How thick, cm", "flame": "How high, cm", "water": "How thick, cm", "leaves": "How long one is, cm", "petals": "How long one is, cm", "feathers": "How long one is, cm", "ash": "How long one is, cm", "snow": "How large one is, cm", "rain": "How thick a drop is, cm", "dust": "How large one is, cm"}.get(f["kind"], "How large across, cm"))
        self.user("Glow", "float", f["glow"], "How bright to look at: 1 suits any light")
        self.user("Light", "float", f["light"], "How much it lights what is near: 0 is nothing")
        getattr(self, f["kind"])()
        return self.steps

    # -- what more than one of them has

    def lit(self, of, was, many=1):
        """How bright its lamps are when something of it is `of`, which was `was`: what the render has it light with."""
        c = self.casts()
        whole = max(0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2], 0.02)
        # A light of a particle is told in candela over a square centimetre.
        return "(%g * %s / %g)" % (self.f["lights_cd"] * 10000.0 / many / whole, of, was)

    def casts(self):
        """The colour of that light for the colours it was made with: whiter than what is seen of it."""
        c = [a + (b - a) * 0.12 for a, b in zip(self.f["color"], self.f["core"])]
        c = [a + (b - a) * self.pale() for a, b in zip(c, [0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]] * 3)]
        if self.f["kind"] != "orb":
            return c
        # A light of one colour only takes all others from what it falls on: stone, blood and moss were one red. Its heart is hotter.
        heart = [0.5 + 0.5 * x for x in self.f["core"]]
        return [a + (b - a) * 0.22 for a, b in zip(c, heart)]

    def pale(self):
        """How much whiter: found from the light the render gives, so that a game's own colour is made as pale."""
        c, like = [a + (b - a) * 0.12 for a, b in zip(self.f["color"], self.f["core"])], self.f.get("lights_like")
        whole = max(0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2], 0.02)
        if not like or max(c) - min(c) < 0.02:
            return 0.0
        return round(min(max(1 - (max(like) - min(like)) * whole / (max(c) - min(c)), 0.0), 0.9), 3)

    def lamp(self, name, born, where, much, many=1, life=None, flicker="1", first=None, once=None, soft=None, stands=1, tint=None):
        """What it lights, by a light of each particle: a shadow where the project has MegaLights, and nothing for ray tracing
        or Lumen. `soft`: so near (cm) it grows no brighter. A lamp is a point, and a fire is not: what stands in it and what
        lies under it were drawn white. Three lamps on one place, each dying out by itself, are together 0.8 / (far^2 + soft^2):
        measured beside the render's fire on a bare floor, they were a fourth too bright. `stands`: on so many places, `Particles.Stand` says which, and each gives its share: one
        alone may stand inside of a thing, which then keeps all of it."""
        if soft:
            many = 3 * stands
            born = born + [("Particles.Stand", "float", "floor(fmod(float(Particles.UniqueID), %d.0) / 3.0)" % many)] if stands > 1 else born
        e = self.emitter(name)
        if first:
            first(e)
        if once:
            e.at_once(many)
            born = born + [("Particles.Lifetime", "float", once)]
        elif life is None:
            e.all_at_once(many)
        else:
            e.rate(life[0])
            born = born + [("Particles.Lifetime", "float", life[1])]
        if born:
            e.born(*born)
        for step in where:
            e.frame(*step)
        color = "lerp(lerp(User.Color.rgb, User.Core.rgb, 0.12), dot(lerp(User.Color.rgb, User.Core.rgb, 0.12), float3(0.2126, 0.7152, 0.0722)), %g)" % self.pale()
        if self.f["kind"] == "orb":
            color = "lerp(%s, 0.5 + 0.5 * User.Core.rgb, 0.22)" % color
        if soft:
            of = lambda a, b, c: "(Particles.Which < 0.5 ? %g : Particles.Which < 1.5 ? %g : %g)" % (a, b, c)
            e.frame(("Particles.Which", "float", "fmod(float(Particles.UniqueID), 3.0)"))
            much = "(%s * %s / (%s * %s))" % (of(0.34 / stands, 0.456 / stands, 0.064 / stands), much, soft, soft)
            e.frame(("Particles.LightRadius", "float", "%s * %s" % (of(1.2, 5, 18), soft)))
        else:
            e.frame(("Particles.LightRadius", "float", "min(7 * sqrt(User.Light * %s), 2000)" % much))
        if tint:
            color = "(%s * %s)" % (color, tint)
        e.frame(("Particles.Color", "color", "float4(%s * User.Light * %s * (%s), 1)" % (color, much, flicker)))
        # As bright as it looks, which is the same in any light.
        falls = {"bUseInverseSquaredFalloff": False, "DefaultExponent": 8.0} if soft else {"bUseInverseSquaredFalloff": True}
        e.draw("Light", RadiusScale=1.0, bAffectsTranslucency=True, bAllowMegaLights=True, bMegaLightsCastShadows=True, bOverrideInverseExposureBlend=True, InverseExposureBlend=1.0, **falls)

    def licks(self, name, many, look, film, seconds, tall, born, frame, wild, stands_for="1", once=None, first=None):
        """Small flames off the same film as a large one, each at a moment of its own: `tall` how high each is (cm), `film` the wide, high
        and low of a picture of it. `born` and `frame` say where: `Particles.Off` in the component's own way, `Particles.Up` which way it leans."""
        wide, high, low = film
        # They begin over the bowl of fuel its film was burnt on: what is under them is there to be seen.
        low += 0.10 * high
        e = self.emitter(name)
        e.set(e.SPAWN, *([("Emitter.Begins", "float", fx_round("Engine.Owner.Position.x * 0.0137 + Engine.Owner.Position.y * 0.0171 + 0.31"))]))
        if once:
            e.at_once(many).born(("Particles.Lifetime", "float", once))
        else:
            e.all_at_once(many)
        e.born(FX_LUCK, ("Particles.Other", "float", "rand(1.0)"), ("Particles.Third", "float", "rand(1.0)"), ("Particles.One", "float", "fmod(float(Particles.UniqueID), %d.0)" % many))
        for step in born:
            e.born(*step)
        for step in frame:
            e.frame(*step)
        e.frame(("Particles.Tall", "float", tall))
        e.frame(("Particles.SpriteSize", "two", "float2(%g, %g) * Particles.Tall" % (wide * 1.5, high * 1.15)), ("Particles.SpriteAlignment", "three", "normalize(Particles.Up)"),
                ("Particles.DynamicMaterialParameter3", "four", "float4(User.Wind * %g * saturate(Particles.Tall / 40), 0.42)" % self.f.get("climbs_s", 0.15)),
                ("Particles.Color", "color", "float4(%s, %s)" % ("User.Color.rgb" if self.f["kind"] == "flame" else "%g, %g, %g" % tuple(self.f["fires"]["color"]), stands_for)),
                ("Particles.DynamicMaterialParameter", "four", "float4(%s, User.Glow)" % ("User.Core.rgb" if self.f["kind"] == "flame" else "%g, %g, %g" % tuple(self.f["fires"]["core"]))),
                ("Particles.DynamicMaterialParameter1", "four", "float4(%s, Particles.Luck)" % ("User.Edge.rgb" if self.f["kind"] == "flame" else "%g, %g, %g" % tuple(self.f["fires"]["edge"]))),
                fx_more(fx_round("Engine.Time * lerp(1.1, 1.5, Particles.Other) / %g + Emitter.Begins + Particles.Luck" % seconds), 2.0, round(low / high, 4), "%g * (Particles.Third < 0.5 ? 1 : -1)" % wild))
        e.draw("Sprite", Material=look, FacingMode="FaceCameraPosition", Alignment="CustomAlignment", SortMode="ViewDistance", PivotInUVSpace={"x": 0.5, "y": round(1 - low / high, 4)})

    def shard(self, name, mesh, born, frame, once):
        """One piece of what burst, as it is painted."""
        e = self.emitter(name).at_once(1)
        e.born(FX_LUCK, ("Particles.Lifetime", "float", once))
        for step in born:
            e.born(*step)
        for step in frame:
            e.frame(*step)
        e.frame(("Particles.Color", "color", "float4(1, 1, 1, 1)"))
        path, wears = mesh
        e.draw("Mesh", Meshes=[{"Mesh": at_("%s.%s" % (path, short(path)))}], bOverrideMaterials=True, OverrideMaterials=[{"ExplicitMat": at_(m.get_path_name()) if m is not None else None} for m in wears])

    def lumps(self, name, many, born, frame, size, hot, ash, once=None):
        """Solid pieces, each of its own shape (M_FX_Lump): `size` across from its middle, cm."""
        e = self.emitter(name)
        if once:
            e.at_once(many).born(("Particles.Lifetime", "float", once))
        else:
            e.all_at_once(many)
        e.born(FX_LUCK, ("Particles.Other", "float", "rand(1.0)"), ("Particles.Third", "float", "rand(1.0)"), ("Particles.One", "float", "fmod(float(Particles.UniqueID), %d.0)" % many))
        for step in born:
            e.born(*step)
        for step in frame:
            e.frame(*step)
        e.frame(("Particles.Across", "float", size))
        e.frame(("Particles.Scale", "three", "float3(1, 1, 1) * max(Particles.Across, 0.001) / 50"), ("Particles.Color", "color", "float4(User.Color.rgb * User.Glow, 1)"), ("Particles.DynamicMaterialParameter", "four", "float4(Particles.Across, Particles.Luck, %s, %s)" % (hot, ash)))
        look = package(self.looks["Lump"])
        e.stays = False
        e.draw("Mesh", Meshes=[{"Mesh": at_("/Engine/BasicShapes/Sphere.Sphere")}], bOverrideMaterials=True, OverrideMaterials=[{"ExplicitMat": at_("%s.%s" % (look, short(look)))}])

    def fill(self, at, much, far, once=None, flicker="1", gives=0.13):
        """What the air and all that is lit give back: wide, faint, cooler than the fire, and no shadow of it, so that what is
        near and turned away is dark and not a hole. `far` (cm) is how near it grows no brighter."""
        e = self.emitter("Fill")
        if once:
            e.at_once(1).born(("Particles.Lifetime", "float", once))
        else:
            e.all_at_once(1)
        e.frame(("Particles.Position", "place", at), ("Particles.LightRadius", "float", "7 * " + far))
        e.frame(("Particles.Color", "color", "float4(lerp(float3(0.42, 0.62, 1.0), lerp(User.Color.rgb, User.Core.rgb, 0.4), 0.22) * User.Light * %s * %g / (%s * %s) * (%s), 1)" % (much, gives, far, far, flicker)))
        e.draw("Light", RadiusScale=1.0, bAffectsTranslucency=False, bAllowMegaLights=True, bMegaLightsCastShadows=False, bOverrideInverseExposureBlend=True, InverseExposureBlend=1.0, bUseInverseSquaredFalloff=False, DefaultExponent=4.0, SpecularScale=0.0)

    def star(self, name, where, across, streak, life=None, flicker="1"):
        e = self.emitter(name)
        if life is None:
            e.all_at_once(1)
        else:
            e.rate(life[0]).born(("Particles.Lifetime", "float", life[1]))
        e.born(FX_LUCK)
        for step in where:
            e.frame(*step)
        e.frame(("Particles.SpriteSize", "two", "float2(1, 1) * (%s)" % across), ("Particles.Color", "color", "float4(User.Color.rgb, %s)" % flicker), FX_COLORS[1], fx_edge(), fx_more(self.f["speed"], streak, 0, 0))
        e.draw("Sprite", Material=self.looks["Star"], FacingMode="FaceCamera", Alignment="Unaligned")

    def sparks(self, name, a_second, born, size, drag, push, tail=0.02):
        """Flecks that fly by themselves once they have left: `born` gives them their place and their speed, cm a second."""
        e = self.emitter(name).rate(max(a_second * self.f["sparks"], 0.01))
        e.born(FX_LUCK, ("Particles.Other", "float", "rand(1.0)"), ("Particles.Way", "three", FX_ANY))
        for step in born:
            e.born(*step)
        e.frame(("Particles.Velocity", "three", "Particles.Velocity * saturate(1 - %s * Engine.DeltaTime) + (%s) * Engine.DeltaTime" % (drag, push)))
        e.frame(("Particles.Position", "place", "Particles.Position + Particles.Velocity * Engine.DeltaTime"),
                ("Particles.SpriteSize", "two", "float2(1, 1) * (%s) * (0.35 + 1.3 * Particles.Luck * Particles.Luck * Particles.Luck) * 2 + float2(0, length(Particles.Velocity) * %s)" % (size, tail)),
                ("Particles.Color", "color", "float4(User.Color.rgb, " + fx_soft(0, 0.08, "Particles.NormalizedAge") + " * pow(saturate(1 - Particles.NormalizedAge), 1.2) * (0.6 + 0.4 * sin(Particles.Age * 14 + Particles.Other * 6.28)))"), FX_COLORS[1], fx_edge())
        e.draw("Sprite", Material=self.looks["Spark"], FacingMode="FaceCamera", Alignment="VelocityAligned")

    def way(self, along):
        """HLSL for the place on its way so far along it, from the component."""
        f = self.f
        if f["straight"]:
            return "(User.To * (%s))" % along
        if len(f["way"]) and f.get("bend"):
            return "(User.To * ({0}) - float3(0, 0, 1) * length(User.To) * {1} * 4 * ({0}) * (1 - ({0})))".format(along, round(f["bend"] * 0.25, 4))
        # Round through its places, not from corner to corner.
        spots = [ue_cm(p) for p in f["way"]]
        n = len(spots) - 1
        word = lambda *p: "float3(%s)" % ", ".join("%.4g" % x for x in p)
        goes = [[(b - a) / (2.0 if 0 < i < n else 1.0) for a, b in zip(spots[max(i - 1, 0)], spots[min(i + 1, n)])] for i in range(n + 1)]
        out = word(*spots[-1])
        for i in reversed(range(n)):
            a, b, m, k, u = spots[i], spots[i + 1], goes[i], goes[i + 1], "((%s) * %d - %d)" % (along, n, i)
            two, three = [[3 * (q - p) - 2 * v - w for p, q, v, w in zip(a, b, m, k)], [2 * (p - q) + v + w for p, q, v, w in zip(a, b, m, k)]]
            out = "((%s) < %.5g ? %s + %s * (%s + %s * (%s + %s * %s)) : %s)" % (along, (i + 1.0) / n, word(*a), u, word(*m), u, word(*two), u, word(*three), out)
        return out

    def on_way(self, along, aside=None):
        """The two steps that put a particle there."""
        return [[("Particles.Off", "three", self.way(along))], [("Particles.Position", "place", FX_OWNER + " + " + fx_out("Particles.Off") + (" + " + aside if aside else ""))]]

    def goes(self):
        """Its way as a parameter, where it is a line from the component to a place."""
        if self.f["straight"] or self.f.get("bend"):
            self.user("To", "three", ue_cm(self.f["way"][-1]), "Where it goes to, cm from the component along its own axes")
            return "length(User.To)"
        return "%g" % (self.f["long_m"] * 100)

    # -- the kinds

    def orb(self):
        f, r = self.f, "(User.Size * 0.5 * Engine.Owner.Scale.x)"
        ball = self.emitter("Ball").all_at_once(1)
        ball.frame(("Particles.Position", "place", FX_OWNER), ("Particles.SpriteSize", "two", "float2(1, 1) * 4.4 * " + r), *(FX_COLORS + [fx_edge(round(f["seed"] * 0.618 % 1, 3)), fx_more(r, f["wild"], f["speed"], round(int(f["rings"]) + min(max(f["wisps"], 0) / 2, 0.98), 3))]))
        ball.draw("Sprite", Material=self.looks["Orb"], FacingMode="FaceCameraPosition", Alignment="Unaligned")
        if f.get("draws"):
            # Drawn up to it from a bowl: a thread that thins as it climbs and winds, and drops that go before and after it.
            self.user("From", "three", ue_cm(f["draws"]), "Where it draws something up from, cm from the component along its own axes; its colour is Drawn")
            self.user("Drawn", "color", [0.22, 0.004, 0.003, 1.0], "The colour of what it draws up")
            goes = lambda a: "(User.From * (1 - %s) + float3(cos(%s * 7 - Engine.Time * 1.7), sin(%s * 7 - Engine.Time * 1.7), 0) * %s * 0.20 * sin(%s * 3.14159) * (0.7 + 0.3 * sin(Engine.Time * 0.8)))" % (a, a, a, r, a)
            e = self.emitter("Thread").all_at_once(65)
            e.born(("Particles.Along", "float", "fmod(float(Particles.UniqueID), 65.0) / 64.0"))
            e.frame(("Particles.Off", "three", goes("Particles.Along * 0.80")))
            e.frame(("Particles.Position", "place", FX_OWNER + " + " + fx_out("Particles.Off")), ("Particles.RibbonLinkOrder", "float", "Particles.Along"),
                    ("Particles.RibbonWidth", "float", "%s * (0.035 + 0.24 * exp(-Particles.Along * 14) + 0.030 * sin(Particles.Along * 31 - Engine.Time * 5) * sin(Particles.Along * 13 - Engine.Time * 3)) * (1 - 0.6 * Particles.Along)" % r),
                    ("Particles.Color", "color", "User.Drawn"), FX_COLORS[1], fx_edge("0.3"), fx_more("length(User.From) / (%s * 0.05)" % r, 0.4, 1.0, 0))
            e.draw("Ribbon", Material=self.looks["Flow"], FacingMode="Screen")
            e = self.emitter("Drawn").rate(16)
            e.born(FX_LUCK, ("Particles.Other", "float", "rand(1.0)"), ("Particles.Way", "three", FX_ANY), ("Particles.Lifetime", "float", "lerp(1.0, 2.2, rand(1.0))"))
            e.frame(("Particles.Off", "three", goes("(Particles.NormalizedAge * Particles.NormalizedAge * 0.8)") + " + Particles.Way * %s * 0.13 * sin(Particles.NormalizedAge * 3.14159)" % r))
            e.frame(("Particles.Position", "place", FX_OWNER + " + " + fx_out("Particles.Off")), ("Particles.SpriteSize", "two", "float2(1, 1.3) * %s * (0.012 + 0.05 * Particles.Other * Particles.Other * Particles.Other) * saturate(4 * Particles.NormalizedAge * (1 - Particles.NormalizedAge))" % r),
                    ("Particles.Color", "color", "User.Drawn"), FX_COLORS[1], fx_edge())
            e.draw("Sprite", Material=self.looks["Drop"], FacingMode="FaceCamera", Alignment="Unaligned")
        self.sparks("Sparks", 130, [[("Particles.Position", "place", FX_OWNER + " + Particles.Way * " + r), ("Particles.Lifetime", "float", "lerp(0.7, 2.2, rand(1.0)) / %g" % max(f["speed"], 0.05)),
                                     ("Particles.Velocity", "three", "(Particles.Way * (0.25 + 1.5 * Particles.Other * Particles.Other) + %s * 0.9) * %s * %g" % (fx_cross("Particles.Way", FX_ANY), r, f["speed"]))]],
                    r + " * 0.016", 1.3, "float3(sin(Particles.Age * 3 + Particles.Luck * 6.28), cos(Particles.Age * 2.3 + Particles.Other * 6.28), 0.9) * %s * 0.8" % r)
        # From its whole skin and not from a point in it: six places that go round it, so that no shadow has a hard edge.
        round_ = "(Particles.Stand * 2.39996 + Engine.Time * 0.9)"
        much = self.lit("%s * %s" % (r, r), (self.cm / 2) ** 2)
        self.lamp("Lamp", [], [[("Particles.Up", "float", "(Particles.Stand + 0.5) / 3.0 - 1")], [("Particles.Position", "place", FX_OWNER + " + float3(cos(%s) * sqrt(1 - Particles.Up * Particles.Up), sin(%s) * sqrt(1 - Particles.Up * Particles.Up), Particles.Up) * %s * 0.8" % (round_, round_, r))]],
                  much, soft="(0.9 * %s)" % r, stands=6, flicker="1 + 0.12 * sin(Engine.Time * 9) * sin(Engine.Time * 5.3)")
        self.fill(FX_OWNER + " + float3(0, 0, 2.5) * " + r, much, "(5 * %s)" % r, gives=2.2)

    def body(self, look, many, wide, more):
        """A ribbon along its way."""
        e = self.emitter("Body").all_at_once(many)
        e.born(("Particles.Along", "float", "fmod(float(Particles.UniqueID), %d.0) / %d.0" % (many, many - 1)))
        for step in self.on_way("Particles.Along"):
            e.frame(*step)
        e.frame(("Particles.RibbonWidth", "float", "User.Size * Engine.Owner.Scale.x * %g" % wide), ("Particles.RibbonLinkOrder", "float", "Particles.Along"), *(FX_COLORS + [fx_edge(round(self.f["seed"] * 0.618 % 1, 3)), fx_more(*more)]))
        e.draw("Ribbon", Material=self.looks[look], FacingMode="Screen")

    def aside(self, reach):
        """Off the way by up to so many times its width, square to where it goes."""
        return "Particles.Way * (Particles.Luck * Particles.Luck * %g + 0.15) * User.Size * Engine.Owner.Scale.x" % reach

    def flecks(self, a_second, seconds, reach):
        e = self.emitter("Flecks").rate(max(a_second * self.f["sparks"], 0.01))
        e.born(FX_LUCK, ("Particles.Other", "float", "rand(1.0)"), ("Particles.Way", "three", FX_ANY), ("Particles.Lifetime", "float", "lerp(0.6, 1.5, rand(1.0)) * %g / %g" % (seconds, max(self.f["speed"], 0.05))))
        for step in self.on_way("Particles.NormalizedAge", self.aside(reach)):
            e.frame(*step)
        e.frame(("Particles.SpriteSize", "two", "float2(1, 1) * User.Size * Engine.Owner.Scale.x * (0.02 + 0.06 * Particles.Other * Particles.Other * Particles.Other)"),
                ("Particles.Color", "color", "float4(User.Color.rgb, " + fx_soft(0, 0.1, "Particles.NormalizedAge") + " * " + fx_soft(1, 0.9, "Particles.NormalizedAge") + " * (0.55 + 0.45 * sin(Particles.Age * 17 + Particles.Luck * 40)))"), FX_COLORS[1], fx_edge())
        e.draw("Sprite", Material=self.looks["Spark"], FacingMode="FaceCamera", Alignment="Unaligned")

    def burst(self, a_second, size, up="float3(0, 0, 1)"):
        """What flies off where it strikes."""
        s = "(%s * Engine.Owner.Scale.x)" % size
        self.sparks("Struck", a_second, [[("Particles.Off", "three", self.way("1.0"))], [("Particles.Position", "place", FX_OWNER + " + " + fx_out("Particles.Off")), ("Particles.Lifetime", "float", "lerp(0.35, 1.0, rand(1.0))"),
                                          ("Particles.Velocity", "three", "normalize(Particles.Way + %s * 1.1) * %s * (3 + 16 * Particles.Other * Particles.Other)" % (up, s))]], s + " * 0.022", 1.6, "float3(0, 0, -9) * " + s)

    def struck_up(self):
        """Away from what it strikes: up when it comes from above, else back."""
        a, b = self.f["way"][-2], self.f["way"][-1]
        down = (b[2] - a[2]) / max(math.sqrt(sum((x - y) ** 2 for x, y in zip(a, b))), 1e-6)
        return "float3(0, 0, 1)" if down < -0.35 or not self.f["straight"] else "(-normalize(%s))" % fx_out("User.To")

    def beam(self):
        f, long_ = self.f, self.goes()
        self.body("Beam", 17 if f["straight"] else 33, 2.4, ("%s / max(User.Size, 0.01)" % long_, f["wild"], f["speed"], f["many"]))
        if f["source"]:
            self.star("Source", self.on_way("0.0"), "User.Size * Engine.Owner.Scale.x * 6", 1)
        if f["strike"]:
            self.star("Strike", self.on_way("1.0"), "User.Size * Engine.Owner.Scale.x * 6.5", 0)
            self.burst(70, "User.Size", self.struck_up())
        self.flecks(60, 1.0, 1.2)
        size = "(User.Size * Engine.Owner.Scale.x)"
        self.lamp("Lamps", [("Particles.Along", "float", "0.08 + 0.42 * fmod(float(Particles.UniqueID), 3.0)")], self.on_way("Particles.Along"), self.lit("%s * %s" % (size, long_), self.cm * f["long_m"] * 100, 3), 3)

    def stream(self):
        f, long_ = self.f, self.goes()
        self.body("Stream", 33, 2.0, ("%s / max(User.Size, 0.01)" % long_, f["wild"], f["speed"], f["many"]))
        if f["source"]:
            self.star("Source", self.on_way("0.0"), "User.Size * Engine.Owner.Scale.x * 5", 1)
        self.flecks(80, 2.0, 1.4)
        if f["strike"] and self.struck_up() == "float3(0, 0, 1)" and f["way"][-1][2] < f["way"][0][2]:
            self.star("Strike", self.on_way("1.0"), "User.Size * Engine.Owner.Scale.x * 3.2", 0, flicker="0.5")
            self.burst(30, "User.Size * 0.5")
        size = "(User.Size * Engine.Owner.Scale.x)"
        self.lamp("Lamps", [("Particles.Along", "float", "0.05 + 0.45 * fmod(float(Particles.UniqueID), 3.0)")], self.on_way("Particles.Along"), self.lit("%s * %s" % (size, long_), self.cm * f["long_m"] * 100, 3), 3)

    def lightning(self):
        f, long_ = self.f, self.goes()
        life = (f["rate"] * f["speed"], "0.45")
        beat = "max(max(exp(-9 * Particles.Age), Particles.Age < 0.09 ? 0 : 0.75 * exp(-12 * (Particles.Age - 0.09))), Particles.Age < 0.2 ? 0 : 0.5 * exp(-14 * (Particles.Age - 0.2))) * " + fx_soft(1, 0.8, "Particles.NormalizedAge")
        bolt = self.emitter("Bolt").rate(life[0]).born(FX_LUCK, ("Particles.Lifetime", "float", life[1]))
        for step in self.on_way("0.5"):
            bolt.frame(*step)
        bolt.frame(("Particles.SpriteAlignment", "three", "normalize(%s)" % fx_out("User.To")), ("Particles.SpriteSize", "two", "float2(0.5 * min(User.Size / %g, 3), 1) * length(%s)" % (self.cm, fx_out("User.To"))),
                   ("Particles.Color", "color", "float4(User.Color.rgb, %s)" % beat), FX_COLORS[1], fx_edge(), fx_more("Particles.Luck", 0, 0, 0))
        bolt.draw("Sprite", Material=self.looks["Bolt"], FacingMode="FaceCamera", Alignment="CustomAlignment")
        if f["source"]:
            self.star("Source", self.on_way("0.0"), "User.Size * Engine.Owner.Scale.x * 13", 1, life, beat)
        if f["strike"]:
            self.star("Strike", self.on_way("1.0"), "User.Size * Engine.Owner.Scale.x * 22", 0, life, beat)
            self.burst(60, "User.Size * 3", self.struck_up())
        self.lamp("Lamps", [], self.on_way("0.6"), self.lit("%s * %s" % (long_, long_), (f["long_m"] * 100) ** 2), life=life, flicker=beat)

    def ring(self):
        f, r = self.f, "(User.Size * 0.5 * Engine.Owner.Scale.x)"
        eye = f["facing"] == "eye"
        face = ue_cm(f["facing"]) if not eye else [0, 0, 100]
        up = "normalize(%s)" % fx_out("float3(%g, %g, %g)" % tuple(x / 100 for x in face))
        top = fx_out("float3(0, 0, 1)" if abs(face[2]) < 90 else "float3(0, -1, 0)")
        disc = self.emitter("Disc").all_at_once(1)
        disc.frame(("Particles.Position", "place", FX_OWNER + " + %s * 0.6" % up), ("Particles.SpriteFacing", "three", up), ("Particles.SpriteAlignment", "three", "normalize(%s)" % top), ("Particles.SpriteSize", "two", "float2(1, 1) * 2.12 * " + r), *(FX_COLORS + [fx_edge(0), fx_more(f["wild"], f["speed"], 0, 0)]))
        disc.draw("Sprite", Material=self.looks["Ring"], FacingMode="FaceCamera" if eye else "CustomFacingVector", Alignment="Unaligned" if eye else "CustomAlignment")
        if not eye:
            round_ = self.emitter("Curtain").all_at_once(49).born(("Particles.Along", "float", "fmod(float(Particles.UniqueID), 49.0) / 48.0"))
            side = "normalize(%s)" % top
            round_.frame(("Particles.Position", "place", FX_OWNER + " + (%s * cos(Particles.Along * 6.28318) + %s * sin(Particles.Along * 6.28318)) * %s * 0.99 + %s * %s * 0.24" % (side, fx_cross(up, side), r, up, r)), ("Particles.RibbonFacing", "three", up),
                         ("Particles.RibbonWidth", "float", r + " * 0.48"), ("Particles.RibbonLinkOrder", "float", "Particles.Along"), *(FX_COLORS + [fx_edge(0), fx_more(f["wild"], f["speed"], 0, 0)]))
            round_.draw("Ribbon", Material=self.looks["Curtain"], FacingMode="CustomSideVector")
            self.sparks("Motes", 45, [[("Particles.Position", "place", FX_OWNER + " + (%s * cos(Particles.Luck * 6.28318) + %s * sin(Particles.Luck * 6.28318)) * %s * (Particles.Other < 0.25 ? 3.6 * Particles.Other : 0.96)" % (side, fx_cross(up, side), r)),
                                        ("Particles.Lifetime", "float", "lerp(1.2, 3.2, rand(1.0))"), ("Particles.Velocity", "three", "%s * %s * (0.12 + 0.3 * rand(1.0))" % (up, r))]], r + " * 0.007", 0.2, "Particles.Way * %s * 0.05" % r, 0.01)
        self.lamp("Lamp", [], [[("Particles.Position", "place", FX_OWNER + " + %s * %s * 0.25" % (up, r))]], self.lit("%s * %s" % (r, r), (self.cm / 2) ** 2))

    def shield(self):
        f, r = self.f, "(User.Size * 0.5 * Engine.Owner.Scale.x)"
        self.user("Hit", "three", [0, 0, 0], "Which way out from its middle it was struck last, in the world")
        self.user("HitTime", "float", -100, "When: Get Game Time in Seconds, as it is struck")
        ball = self.emitter("Ball").all_at_once(1)
        ball.frame(("Particles.Position", "place", FX_OWNER), ("Particles.SpriteSize", "two", "float2(1, 1) * 2.24 * " + r), ("Particles.DynamicMaterialParameter3", "four", "float4(User.Hit, Engine.Time - User.HitTime)"),
                   *(FX_COLORS + [fx_edge(round(f["seed"] * 0.618 % 1, 3)), fx_more(r, f["wild"], f["speed"], f["rings"])]))
        ball.draw("Sprite", Material=self.looks["Shield"], FacingMode="FaceCameraPosition", Alignment="Unaligned")
        self.sparks("Sparks", 25, [[("Particles.Position", "place", FX_OWNER + " + Particles.Way * %s * 1.01" % r), ("Particles.Lifetime", "float", "lerp(1.5, 3.5, rand(1.0))"), ("Particles.Velocity", "three", "(%s * 0.1 + float3(0, 0, 0.04)) * %s" % (fx_cross("Particles.Way", FX_ANY), r))]],
                    r + " * 0.004", 0.1, "float3(0, 0, 0)", 0.0)
        self.lamp("Lamp", [], [[("Particles.Position", "place", FX_OWNER)]], self.lit("%s * %s" % (r, r), (self.cm / 2) ** 2))

    def trail(self):
        f = self.f
        self.user("From", "three", [0, 0, 0], "The near end of what leaves it, cm from the component (put it on the weapon's or the hand's socket)")
        self.user("To", "three", [0, 0, round(f.get("long_m", 0.9) * 100, 2)], "Its far end")
        tip = FX_OWNER + " + " + fx_out("User.To")
        e = self.emitter("Trail").rate(120)
        there = fx_soft(0.2, 1.6, "Emitter.Fast / max(length(User.To - User.From), 1)")

        def goes(e):
            # How fast its far end goes: what stands still leaves nothing, and lights nothing.
            e.set(e.SPAWN, ("Emitter.Was", "place", tip), ("Emitter.Fast", "float", "0"))
            e.set(e.UPDATE, ("Emitter.Fast", "float", "lerp(Emitter.Fast, length(%s - Emitter.Was) / max(Engine.DeltaTime, 0.001), 0.5)" % tip))
            e.set(e.UPDATE, ("Emitter.Was", "place", tip))
        goes(e)
        e.born(("Particles.Lifetime", "float", "%g" % f["seconds"]), FX_LUCK, ("Particles.Near", "three", fx_out("lerp(User.To, User.From, saturate(User.Size))")), ("Particles.Far", "three", fx_out("User.To")),
               ("Particles.There", "float", there))
        e.born(("Particles.Position", "place", FX_OWNER + " + (Particles.Near + Particles.Far) * 0.5"), ("Particles.RibbonFacing", "three", "normalize(Particles.Near - Particles.Far)"), ("Particles.RibbonWidth", "float", "length(Particles.Far - Particles.Near)"))
        e.frame(*(FX_COLORS + [fx_edge(round(f["seed"] * 0.618 % 1, 3)), fx_more("Particles.NormalizedAge", "Particles.There", f["many"], 0)]))
        e.draw("Ribbon", Material=self.looks["Trail"], FacingMode="CustomSideVector")
        self.lamp("Lamp", [], [[("Particles.Position", "place", FX_OWNER + " + " + fx_out("(User.From * 0.35 + User.To * 0.65)"))]], self.lit("length(User.To - User.From) * length(User.To - User.From)", 10000.0), flicker=there, first=goes)

    def aura(self):
        f, size = self.f, "(User.Size * Engine.Owner.Scale.x)"
        # Places on the body it is attached to; without one they stay at the component.
        def on_body(e):
            e.module(e.BORN, "/Niagara/Modules/Spawn/Location/V2/SkeletalMeshLocation")
        if f["wisps"] > 0:
            e = self.emitter("Wisps").rate(26 * f["wisps"])
            e.born(FX_LUCK, ("Particles.Lifetime", "float", "lerp(0.9, 1.9, rand(1.0)) / %g" % max(f["speed"], 0.05)), ("Particles.Long", "float", "lerp(2.2, 5.0, rand(1.0))"), ("Particles.Way", "three", "normalize(rand(float3(1, 1, 0)) - float3(0.5, 0.5, 0) + float3(0, 0, 1.6))"))
            on_body(e)
            e.frame(("Particles.Position", "place", "Particles.Position + float3(0, 0, 1) * %s * %g * Engine.DeltaTime" % (size, 2.0 * f["rise"])), ("Particles.SpriteAlignment", "three", "Particles.Way"), ("Particles.SpriteSize", "two", "float2(0.8, 1) * Particles.Long * " + size),
                    ("Particles.Color", "color", "float4(User.Color.rgb, 0.8)"), FX_COLORS[1], fx_edge(), fx_more("Particles.NormalizedAge", 0, 0, 0))
            e.draw("Sprite", Material=self.looks["Wisp"], FacingMode="FaceCamera", Alignment="CustomAlignment", PivotInUVSpace={"x": 0.5, "y": 0.9})
        e = self.emitter("Sparks").rate(max(110 * f["sparks"], 0.01))
        e.born(FX_LUCK, ("Particles.Other", "float", "rand(1.0)"), ("Particles.Lifetime", "float", "lerp(0.6, 1.8, rand(1.0)) / %g" % max(f["speed"], 0.05)), ("Particles.Velocity", "three", "(rand(float3(1, 1, 1)) - float3(0.5, 0.5, 0)) * %s * 2" % size))
        on_body(e)
        e.frame(("Particles.Velocity", "three", "Particles.Velocity + float3(sin(Particles.Age * 4 + Particles.Luck * 6.28), cos(Particles.Age * 3.1 + Particles.Other * 6.28), %g) * %s * 3 * Engine.DeltaTime" % (f["rise"], size)))
        e.frame(("Particles.Position", "place", "Particles.Position + Particles.Velocity * Engine.DeltaTime"), ("Particles.SpriteSize", "two", "float2(1, 1) * %s * (0.03 + 0.1 * pow(Particles.Luck, 3))" % size),
                ("Particles.Color", "color", "float4(User.Color.rgb, " + fx_soft(0, 0.12, "Particles.NormalizedAge") + " * saturate(1 - Particles.NormalizedAge) * (0.6 + 0.4 * sin(Particles.Age * 15 + Particles.Other * 6.28)))"), FX_COLORS[1], fx_edge())
        e.draw("Sprite", Material=self.looks["Spark"], FacingMode="FaceCamera", Alignment="Unaligned")
        self.lamp("Lamp", [], [[("Particles.Position", "place", FX_OWNER + " + float3(0, 0, 90)")]], self.lit("1", 1.0))

    def flame(self):
        f, size = self.f, "(User.Size * Engine.Owner.Scale.x)"
        torn, climbs = f["churn"] > 0, f["climbs_s"]
        wide, high, low = f["card"]
        self.user("Wind", "three", [round(x * y, 2) for x, y in zip(f["wind"], (100, -100, 100))], "The air it is in, cm a second in the world")
        # A torn one is a body and tufts of it that stand round that, each at a moment of its own: seen from any side one is before
        # another, and what goes round is never the same again.
        blaze = "Blaze" in self.looks
        tufts = (2 if f.get("seats") else 3) if blaze else 0
        card = self.emitter("Flame").all_at_once(1 + tufts).born(FX_LUCK)
        # Where in its film it begins goes by where it was put, so that two torches are not one, and its lamp begins there too.
        begins = ("Emitter.Begins", "float", fx_round("Engine.Owner.Position.x * 0.0137 + Engine.Owner.Position.y * 0.0171 + Engine.Owner.Position.z * 0.0093"))
        # What burns at its tip left the wick a little ago, when that was somewhere else.
        card.set(card.SPAWN, ("Emitter.Lean", "three", "float3(0, 0, 0)"), *([begins] if blaze else []))
        card.set(card.UPDATE, ("Emitter.Lean", "three", "lerp(Emitter.Lean, (User.Wind - Engine.Owner.Velocity) * %g, saturate(Engine.DeltaTime / %g))" % (climbs, climbs)))
        more = 2.0
        if blaze:
            card.born(("Particles.One", "float", "fmod(float(Particles.UniqueID), %d.0)" % (1 + tufts)))
            card.born(("Particles.Tuft", "float", "saturate(Particles.One)"), ("Particles.Turn", "float", "Particles.One * %g + %g" % (6.28318 / max(tufts, 1), f["seed"] * 1.7 % 6.28)))
            card.born(("Particles.Off", "three", "float3(cos(Particles.Turn), sin(Particles.Turn), 0) * %g * Particles.Tuft" % (f["base"] * f["wide"] * (0.72 if f["base"] < 0.2 else 0.62))), ("Particles.Much", "float", "lerp(%g, 0.40 + 0.26 * Particles.Luck, Particles.Tuft)" % (1.0 if f["base"] < 0.2 else 0.92)))
            tall = "(%s * Particles.Much)" % size
            card.frame(("Particles.Position", "place", "%s + Particles.Off * %s" % (FX_OWNER, size)), ("Particles.SpriteSize", "two", "float2(%g, %g) * %s" % (wide * more, high, tall)), ("Particles.SpriteAlignment", "three", "float3(0, 0, 1)"),
                       ("Particles.DynamicMaterialParameter3", "four", "float4(Emitter.Lean * min(1, 1.4 * %s / max(length(Emitter.Lean), 0.01)) * Particles.Much, %g)" % (size, (1.26 if f["base"] >= 0.2 else 0.12) if f.get("seats") else 0)),
                       *(FX_COLORS + [fx_edge(), fx_more(fx_round("Engine.Time * %g * lerp(1, 1.17, Particles.Tuft) + Emitter.Begins + Particles.Tuft * (0.2 + 0.6 * Particles.Luck)" % (f["speed"] / f["film"][1])), more, round(low / high, 4), "%g * (fmod(Particles.One, 2.0) < 0.5 ? 1 : -1)" % max(min(f["wild"], 2), 0.05))]))
            card.draw("Sprite", Material=self.looks["Blaze"], FacingMode="FaceCameraPosition", Alignment="CustomAlignment", SortMode="ViewDistance", PivotInUVSpace={"x": 0.5, "y": round(1 - low / high, 4)})
        else:
            card.frame(("Particles.Position", "place", FX_OWNER), ("Particles.SpriteSize", "two", "float2(%g, %g) * %s" % (wide * more, high, size)), ("Particles.DynamicMaterialParameter3", "four", "float4(Emitter.Lean * min(1, 1.4 * %s / max(length(Emitter.Lean), 0.01)), 0)" % size),
                       *(FX_COLORS + [fx_edge(), fx_more(fx_round("Engine.Time * %g + Particles.Luck" % (f["speed"] / f["film"][1])), more, round(low / high, 4), 1 if f["fiery"] else 0)]))
            card.draw("Sprite", Material=self.looks["Flame"], FacingMode="FaceCamera", Alignment="Unaligned", PivotInUVSpace={"x": 0.5, "y": round(1 - low / high, 4)})
        if blaze and f.get("seats"):
            # And off the wood or the cloth itself: from places on it, each leaning the way that faces, the higher on it the smaller.
            # Over logs every second one does: more of them stand before each other and are one wall.
            spots = [(ue_cm(p), [n[0], -n[1], n[2]]) for p, n in (f["seats"][::2] if f["base"] >= 0.2 else f["seats"])]
            of = lambda k: "".join("Particles.One < %d.5 ? float3(%s) : " % (i, ", ".join("%.4g" % x for x in spot[k])) for i, spot in enumerate(spots[:-1])) + "float3(%s)" % ", ".join("%.4g" % x for x in spots[-1][k])
            top = max(max(p[2] for p, _ in spots), 1.0)
            self.licks("Licks", len(spots), self.looks["Blaze"], f["card"], f["film"][1], "%s * lerp(0.30, 0.72, Particles.Luck * Particles.Luck) * lerp(0.5, 1, saturate(1 + Particles.Off.z / %g)) * lerp(1, 0.55, saturate(Particles.Off.z / %g))" % (size, max(-min(p[2] for p, _ in spots), 1.0), top),
                       [[("Particles.Off", "three", of(0)), ("Particles.Face", "three", of(1))]],
                       [[("Particles.Position", "place", FX_OWNER + " + " + fx_out("Particles.Off") + " * User.Size / %g + float3(0, 0, -0.02) * %s" % (self.cm, size)), ("Particles.Up", "three", "float3(0, 0, 1) + %s * float3(0.38, 0.38, 0.1)" % fx_out("Particles.Face"))]],
                       max(min(f["wild"], 2), 0.05), "0.80 + 0.20 * sin(Engine.Time * 2.1 + Particles.Luck * 40)")
        if f.get("coals"):
            # On what is under it and stands in it: a decal from above, whose colour carries how far out it goes.
            round_ = "(%g * %s)" % (f["coals"], size)
            coals = self.emitter("Coals").all_at_once(1)
            coals.frame(("Particles.Position", "place", FX_OWNER + " - float3(0, 0, %g) * %s" % (f["sunk"], size)), ("Particles.DecalSize", "three", "float3(2, 2, 3.4) * %s" % round_),
                        ("Particles.Color", "color", "float4(User.Color.rgb * User.Glow, %s)" % round_))
            coals.draw("Decal", Material=self.looks["Coals"])
            # And charcoal heaped on it, lump by lump: small and grey at the rim, larger, higher and hotter towards the middle.
            self.lumps("Bed", 110, [[("Particles.Turn", "float", "Particles.One * 2.39996"), ("Particles.Far", "float", "sqrt((Particles.One + 0.5 * Particles.Other) / 110.0)")]],
                [[("Particles.Position", "place", FX_OWNER + " + float3(cos(Particles.Turn) * Particles.Far * 0.60, sin(Particles.Turn) * Particles.Far * 0.60, 0.012 + 0.15 * (1 - Particles.Far * Particles.Far) * (0.35 + 0.65 * Particles.Third)) * %s - float3(0, 0, %g) * %s" % (round_, f["sunk"], size))]],
                "%s * (0.020 + 0.072 * Particles.Luck * Particles.Luck * (1 - 0.45 * Particles.Far))" % round_, "saturate(1.25 - Particles.Far) * lerp(0.10, 1, Particles.Other * Particles.Other * (0.8 + 0.2 * sin(Engine.Time * lerp(0.5, 1.3, Particles.Third) + Particles.Luck * 40)))", "saturate(0.35 + 0.6 * Particles.Far)")
        elif torn and "Rag" in self.looks:
            # What it burns on burns itself: a torch's rag, all round, as far down as the fire sits on it.
            wide_ = "(%g * %s)" % (f["base"] * f["wide"] + f["slim"] * 0.5, size)
            rag = self.emitter("Rag").all_at_once(1)
            rag.frame(("Particles.Position", "place", FX_OWNER), ("Particles.DecalSize", "three", "float3(2.6, 2.6, 4) * " + wide_), ("Particles.Color", "color", "float4(User.Color.rgb * User.Glow, %s)" % wide_))
            rag.draw("Decal", Material=self.looks["Rag"])
        if torn and f["smoke"] > 0:
            soot = self.emitter("Soot").all_at_once(1)
            soot.frame(("Particles.Position", "place", FX_OWNER + " + float3(0, 0, 1.55) * " + size), ("Particles.DecalSize", "three", "float3(1.9, 1.9, 3.1) * " + size), ("Particles.Color", "color", "float4(%g, 0, 0, %s)" % (min(f["smoke"] * 2.2, 1), size)))
            soot.draw("Decal", Material=self.looks["Soot"])
        if f["embers"] * f["sparks"] > 0:
            self.sparks("Embers", 45 * f["embers"], [[("Particles.Position", "place", FX_OWNER + " + float3(Particles.Way.xy * %g, 0.15) * %s" % (f["base"] * f["wide"] + f["slim"] * 0.6, size)), ("Particles.Lifetime", "float", "lerp(0.5, 2.0, Particles.Other) / %g" % max(f["speed"], 0.05)),
                                                      ("Particles.Velocity", "three", "float3(Particles.Way.xy * 0.35, lerp(1.4, 3.2, Particles.Luck)) * %s / %g * 0.3" % (size, climbs))]],
                        "%g" % (100 * f["size_m"] ** 0.35 * 0.0018), 1.1, "float3(sin(Particles.Age * 5 + Particles.Luck * 40), cos(Particles.Age * 4.1 + Particles.Other * 40), 0.7) * %s * 2.2 + User.Wind" % size, 0.012)
        if f["smoke"] > 0:
            # Small where it leaves the flame, and close, so that it is one smoke; it widens, slows and is torn as it climbs.
            e = self.emitter("Smoke").rate(8.0 if torn else 9.0)
            e.born(FX_LUCK, ("Particles.Other", "float", "rand(1.0)"), ("Particles.Way", "three", FX_ANY), ("Particles.Lifetime", "float", "lerp(2.2, 3.8, rand(1.0))"), ("Particles.Velocity", "three", "float3(Particles.Way.xy * 0.10, lerp(1.0, 1.35, Particles.Other)) * %s * 1.25" % size))
            e.born(("Particles.Position", "place", FX_OWNER + " + float3(Particles.Way.xy * %g, %g) * %s" % (f["base"] * 0.45, 0.62 if torn else 1.0, size)))
            e.frame(("Particles.Position", "place", "Particles.Position + (Particles.Velocity * lerp(1, 0.55, Particles.NormalizedAge) + User.Wind + float3(sin(Particles.Age * 1.7 + Engine.Time * 0.9), cos(Particles.Age * 1.3 + Engine.Time * 0.7), 0) * %s * 0.20 * Particles.Age + float3(Particles.Way.xy, 0) * %s * 0.24 * Particles.Age) * Engine.DeltaTime" % (size, size)),
                    ("Particles.SpriteSize", "two", "float2(1, 1) * %s * lerp(%g, %g, pow(Particles.NormalizedAge, 0.8)) * lerp(0.75, 1.2, Particles.Other)" % (size, 0.45 + f["base"] * 0.9 if torn else 0.14, 2.3 if torn else 1.3)), *(FX_COLORS + [fx_edge(), fx_more("Particles.NormalizedAge", f["smoke"], 0, 0)]))
            e.draw("Sprite", Material=self.looks["Smoke"], FacingMode="FaceCamera", Alignment="Unaligned")
        # As bright as its film is at the moment, told as the waves that make that up; one without that flickers by itself.
        flicker = "1 + %g * (0.5 * sin(Engine.Time * 14.4 + Particles.Luck * 40) + 0.35 * sin(Engine.Time * 32 + Particles.Luck * 70) + 0.3 * sin(Engine.Time * 52) * sin(Engine.Time * 4.4 + Particles.Luck * 9))" % (f["flicker"] * f["wild"])
        beats = blaze and f.get("beats")
        if beats:
            at = "((Engine.Time * %g + Emitter.Begins) * 6.28318)" % (f["speed"] / f["film"][1])
            flicker = "max(1 + %s, 0.25)" % " + ".join("%g * cos(%s * %d.0 - %g)" % (much, at, many, turn) for many, much, turn in beats)
        # Low and deep in it, over the wood, along its height and at its tips, each place with the colour the fire has there, and each
        # wanders as the flames do: a shadow then has an edge that is as soft as the fire is large.
        turn = "(Particles.Stand * 2.39996 + Particles.Luck * 0.5)"
        sway = "float3(sin(Engine.Time * 7.3 + Particles.Stand * 2.1), cos(Engine.Time * 6.1 + Particles.Stand * 1.3), sin(Engine.Time * 9.7 + Particles.Stand * 0.7)) * 0.045"
        far = f["base"] * f["wide"] * 0.7 + f["slim"] * 0.6
        much = self.lit("%s * %s" % (size, size), self.cm ** 2)
        self.lamp("Lamp", [FX_LUCK], [[("Particles.High", "float", "Particles.Stand / 5.0")], [("Particles.Position", "place", FX_OWNER + " + (float3(cos(%s), sin(%s), 0) * %g * (1 - 0.5 * Particles.High) + float3(0, 0, lerp(%g, 1.05, Particles.High)) + %s) * %s" % (turn, turn, far, 0.22 if torn else 0.4, sway, size))]],
                  much, soft="(0.45 * %s)" % size, stands=6, tint="lerp(float3(1.0, 1.10, 1.35), float3(1.0, 0.80, 0.55), Particles.High)", first=(lambda e: e.set(e.SPAWN, begins)) if beats else None, flicker=flicker)
        if torn:
            self.fill(FX_OWNER + " + float3(0, 0, 1.8) * " + size, much, "(3.0 * %s)" % size)


    # -- what the wind carries, and water

    def flies(self, look, size, turns):
        """So many in a cube of air round the component, which goes with it: what leaves one side comes in at the other."""
        f, w = self.f, self.f["flies"]
        room = f.get("wide_m", 6.0) * 200
        self.user("Wind", "three", [round(x * y, 2) for x, y in zip(w["wind"], (100, -100, 100))], "The air it is in, cm a second in the world")
        self.user("Room", "float", room, "How wide the cube of air is that they fill, cm: put the component on the camera or the player, and it is everywhere")
        e = self.emitter("Air").all_at_once(int(max(1, min(5000, round(w["many"] * 4)))))
        e.born(FX_LUCK, ("Particles.First", "three", "rand(float3(1, 1, 1))"), ("Particles.Other", "three", "rand(float3(1, 1, 1))"))
        e.set(e.SPAWN, ("Emitter.Blown", "three", "float3(0, 0, 0)"))
        e.set(e.UPDATE, ("Emitter.Blown", "three", "Emitter.Blown + User.Wind * Engine.DeltaTime"))
        falls = "%g * (1 + %g * (Particles.Other.x * 2 - 1))" % (w["falls"] * 100, w["unlike"])
        swing = "(Engine.Time * %g + Particles.Other.y * 6.28318)" % (w["swings"] * 6.28318)
        e.frame(("Particles.Swing", "float", "sin%s" % swing), ("Particles.Back", "float", "cos%s" % swing), ("Particles.Yaw", "float", "Particles.Other.z * 6.28318 + Engine.Time * (Particles.Luck - 0.5) * 1.5"),
                ("Particles.Long", "float", "%s * Engine.Owner.Scale.x * (0.6 + 0.75 * Particles.Luck * sqrt(Particles.Luck))" % size))
        e.frame(("Particles.Aside", "three", "float3(-sin(Particles.Yaw), cos(Particles.Yaw), 0)"), ("Particles.Ahead", "three", "float3(cos(Particles.Yaw), sin(Particles.Yaw), 0)"),
                # Some turn over and over, the rest lean as they swing.
                ("Particles.Lean", "float", "Particles.Other.z < %g ? Engine.Time * (4 + 5 * Particles.Luck) + Particles.Other.y * 6.28318 : Particles.Swing * %g" % (w["tumbles"], w["leans"])),
                ("Particles.Off", "three", "Particles.First * User.Room + Emitter.Blown * (0.8 + 0.4 * Particles.Other.x) - float3(0, 0, 1) * Engine.Time * (%s) + float3(sin(Engine.Time * 0.9 + Particles.Luck * 40), sin(Engine.Time * 0.7 + Particles.Other.x * 40), 0.4 * sin(Engine.Time * 1.1 + Particles.Other.z * 40)) * %g" % (falls, w["stirs"] * 100)))
        e.frame(("Particles.Cube", "three", fx_round("(Particles.Off + Particles.Aside * Particles.Swing * Particles.Long * %g - Engine.Owner.Position) / User.Room" % w["aside"]) + " - 0.5"))
        # Out of nothing at the cube's sides.
        e.frame(("Particles.Position", "place", FX_OWNER + " + Particles.Cube * User.Room"), ("Particles.There", "float", "saturate((0.5 - max(max(abs(Particles.Cube.x), abs(Particles.Cube.y)), abs(Particles.Cube.z))) * 10)"))
        if turns:
            e.frame(("Particles.SpriteAlignment", "three", "normalize(Particles.Ahead + float3(0, 0, 1) * Particles.Back * 0.25)"), ("Particles.SpriteFacing", "three", "normalize(float3(0, 0, 1) * cos(Particles.Lean) - Particles.Aside * sin(Particles.Lean))"),
                    ("Particles.SpriteSize", "two", "float2(1, 1) * Particles.Long * Particles.There * %g" % w["card"][0]), ("Particles.Color", "color", "float4(User.Color.rgb, 1)"), FX_COLORS[1], fx_edge())
            e.draw("Sprite", Material=self.looks[look], FacingMode="CustomFacingVector", Alignment="CustomAlignment")
        else:
            e.frame(("Particles.Velocity", "three", "User.Wind - float3(0, 0, 1) * (%s)" % falls),
                    ("Particles.SpriteSize", "two", "float2(Particles.Long, Particles.Long %s)" % ("+ length(Particles.Velocity) * 0.012" if f["kind"] == "rain" else "")),
                    ("Particles.Color", "color", "float4(User.Color.rgb, Particles.There * %g)" % {"snow": 1, "rain": 0.7, "dust": 1}[f["kind"]]), FX_COLORS[1], fx_edge(), fx_more("Particles.Long", int(f["kind"] == "rain"), 0, 0))
            e.draw("Sprite", Material=self.looks[look], FacingMode="FaceCamera", Alignment="VelocityAligned" if f["kind"] == "rain" else "Unaligned")

    def leaves(self):
        self.flies("Leaf", "User.Size", True)
    petals = feathers = ash = leaves

    def snow(self):
        self.flies("Fleck", "User.Size", False)
    rain = dust = snow

    def drops(self, many, born, size, again=None):
        """Drops that fly as thrown things do: `again` seconds each, over and over, or once."""
        e = self.emitter("Drops")
        e.rate(max(many, 0.01)) if again else e.at_once(int(max(many, 1)))
        e.born(FX_LUCK, ("Particles.Other", "float", "rand(1.0)"), ("Particles.Way", "three", FX_ANY), ("Particles.Lifetime", "float", again or "1.0"))
        for step in born:
            e.born(*step)
        e.frame(("Particles.Velocity", "three", "Particles.Velocity - float3(0, 0, 981) * Engine.DeltaTime"))
        e.frame(("Particles.Position", "place", "Particles.Position + Particles.Velocity * Engine.DeltaTime"), ("Particles.SpriteSize", "two", "float2(1, 1 + min(length(Particles.Velocity) * 0.0009, 0.5)) * %s * (0.25 + 1.6 * Particles.Other * Particles.Other * Particles.Other)" % size),
                ("Particles.Color", "color", "float4(User.Color.rgb, " + fx_soft(1, 0.85, "Particles.NormalizedAge") + ")"), FX_COLORS[1], fx_edge())
        e.draw("Sprite", Material=self.looks["Drop"], FacingMode="FaceCamera", Alignment="VelocityAligned")

    def splash(self):
        f, size = self.f, "(User.Size * Engine.Owner.Scale.x)"
        wide, high, low = f["card"]
        crown = self.emitter("Crown").at_once(1).born(FX_LUCK, ("Particles.Lifetime", "float", "%g" % f["lasts_s"]))
        crown.frame(("Particles.Position", "place", FX_OWNER), ("Particles.SpriteSize", "two", "float2(%g, %g) * %s" % (wide, high, size)), *(FX_COLORS + [fx_edge(), fx_more("Particles.NormalizedAge", 0, 0, 0)]))
        crown.draw("Sprite", Material=self.looks["Crown"], FacingMode="FaceCamera", Alignment="Unaligned", PivotInUVSpace={"x": 0.5, "y": round(1 - low / high, 4)})
        self.drops(70 * f["sparks"], [[("Particles.Position", "place", FX_OWNER + " + float3(normalize(Particles.Way.xy + 0.001), 0) * %s * 0.2" % size), ("Particles.Velocity", "three", "(float3(normalize(Particles.Way.xy + 0.001), 0) * lerp(0.8, 2.3, Particles.Luck) * %g + float3(0, 0, 1) * lerp(0.7, 1.35, rand(1.0)) * %g) * 100" % (f["out_ms"], f["up_ms"])),
                                       ("Particles.Lifetime", "float", "%g" % (2.4 * f["up_ms"] / 9.81))]], size + " * 0.02")
        if f["rings"]:
            r = self.emitter("Ripples").at_once(int(f["rings"])).born(FX_LUCK, ("Particles.Lifetime", "float", "%g" % (f["lasts_s"] * 1.3)), ("Particles.Late", "float", "fmod(float(Particles.UniqueID), %d.0) * 0.14" % int(f["rings"])))
            r.frame(("Particles.Position", "place", FX_OWNER + " + float3(0, 0, 0.6)"), ("Particles.SpriteFacing", "three", "float3(0, 0, 1)"), ("Particles.SpriteAlignment", "three", "float3(1, 0, 0)"),
                    ("Particles.SpriteSize", "two", "float2(1, 1) * %s * (0.5 + 3.2 * max(Particles.NormalizedAge - Particles.Late, 0))" % size),
                    ("Particles.Color", "color", "float4(User.Color.rgb, saturate((Particles.NormalizedAge - Particles.Late) * 12) * saturate(1 - Particles.NormalizedAge) * saturate(1 - Particles.NormalizedAge))"), FX_COLORS[1], fx_edge())
            r.draw("Sprite", Material=self.looks["Ripple"], FacingMode="CustomFacingVector", Alignment="CustomAlignment")

    def muzzle(self):
        """Shots, each gone in a twentieth of a second. For one shot at a time: activate it as the gun fires, and take it away after `lasts_s`."""
        f, size = self.f, "(User.Size * Engine.Owner.Scale.x)"
        # Which way it looks is said with it: Unreal's y runs the other way.
        ahead = "float3(0, 1, 0)" if f["facing"] == "eye" else "float3(%g, %g, %g)" % (f["facing"][0], -f["facing"][1], f["facing"][2])
        life, sides = (f["rate"] * f["speed"], "%g" % f["lasts_s"]), max(int(round(5 * f["many"])), 0)
        fades = "saturate(1 - Particles.NormalizedAge) * saturate(1 - Particles.NormalizedAge)"
        # Its tongues: long flecks that lie along their way, one ahead and the rest aside.
        tongues = self.emitter("Tongues").rate(life[0] * (1 + sides))
        tongues.born(FX_LUCK, ("Particles.Lifetime", "float", life[1]), ("Particles.Ahead", "float", "step(fmod(float(Particles.UniqueID), %d.0), 0.5)" % (1 + sides)), ("Particles.Way", "three", FX_ANY))
        tongues.born(("Particles.Goes", "three", fx_out("normalize(%s + (Particles.Way - %s * dot(Particles.Way, %s)) * 1.6 * (1 - Particles.Ahead))" % (ahead, ahead, ahead))), ("Particles.Far", "float", "lerp(0.3 + 0.3 * Particles.Luck, 1.0, Particles.Ahead)"))
        tongues.frame(("Particles.Position", "place", FX_OWNER + " + Particles.Goes * Particles.Far * 0.5 * " + size), ("Particles.SpriteAlignment", "three", "Particles.Goes"),
                      ("Particles.SpriteSize", "two", "float2(0.3, 1.1) * Particles.Far * (0.85 + 0.3 * Particles.NormalizedAge) * " + size),
                      ("Particles.Color", "color", "float4(User.Color.rgb, %s)" % fades), FX_COLORS[1], fx_edge())
        tongues.draw("Sprite", Material=self.looks["Spark"], FacingMode="FaceCamera", Alignment="CustomAlignment")
        at = [[("Particles.Position", "place", FX_OWNER + " + " + fx_out(ahead) + " * 0.06 * " + size)]]
        self.star("Glare", at, size + " * 1.5", 0, life, fades)
        self.sparks("Powder", 26 * life[0], [[("Particles.Position", "place", FX_OWNER), ("Particles.Lifetime", "float", "lerp(0.07, 0.19, rand(1.0))"),
                    ("Particles.Velocity", "three", fx_out("normalize(%s + Particles.Way * 0.4)" % ahead) + " * %s * lerp(6, 26, Particles.Other)" % size)]], size + " * 0.012", 6, "float3(0, 0, 0)", 0.012)
        self.lamp("Lamp", [], at, self.lit("%s * %s" % (size, size), self.cm ** 2), life=life, flicker=fades)

    def explosion(self):
        """Once, by a clock of its own, a second of which is longer the larger it is: every place is worked out from how old it is."""
        f, size, second = self.f, "(User.Size * Engine.Owner.Scale.x)", self.f["second_s"]
        # Put in the middle of a thing that bursts, or on the ground: half as high as that it is over it.
        f["stands"] = round(load(self.shards[0][0]).get_bounds().box_extent.z / 100.0, 3) if self.shards else 0.0
        ground = FX_OWNER + (" - float3(0, 0, %g)" % (f["stands"] * 100) if self.shards else "")
        middle, clock = ground + " + float3(0, 0, %g) * %s" % (f["over"], size), "(Particles.Age / %g)" % second
        self.user("Wind", "three", [round(x * y, 2) for x, y in zip(f["wind"], (100, -100, 100))], "The air it is in, cm a second in the world")
        # Where what is thrown is, and how fast it goes, in the size of all of it: the air slows it, and it falls.
        thrown = lambda t, slows: "(Particles.Way * Particles.Fast * (1 - exp(-%g * (%s))) / %g - float3(0, 0, %g) * (%s) * (%s))" % (slows, t, slows, f["falls"], t, t)
        goes = lambda t, slows: "(Particles.Way * Particles.Fast * exp(-%g * (%s)) - float3(0, 0, %g) * (%s))" % (slows, t, 2 * f["falls"], t)
        # What is one of so many draws its lots from its number: a piece and the smoke behind it are to have the same.
        lot = lambda k: fx_round("sin(Particles.Arm * %g + Emitter.Launch * %g) * 437.585" % (12.9898 + 7.31 * k, 78.233 + 3.7 * k))
        upward = lambda turn, up: "float3(cos(%s) * sqrt(1 - %s * %s), sin(%s) * sqrt(1 - %s * %s), %s)" % (turn, up, up, turn, up, up, up)
        if f["smoke"] > 0:
            wide, high, low = f["card"]
            # Not one cloud but several, one behind another and beside it: the whole of it, those that roll out along the ground, and
            # those that climb out of its top, each at a moment of its own, turned its own way round, and some cooler than others.
            bodies = 6
            cloud = self.emitter("Cloud").at_once(bodies)
            cloud.set(cloud.SPAWN, ("Emitter.Launch", "float", fx_round("Engine.Time * 0.618")))
            cloud.born(("Particles.Arm", "float", "fmod(float(Particles.UniqueID), %d.0)" % bodies))
            cloud.born(("Particles.Luck", "float", lot(5)), ("Particles.Turn", "float", "(Particles.Arm * 2.39996 + Emitter.Launch * 6.28318)"), ("Particles.Main", "float", "step(Particles.Arm, 0.5)"), ("Particles.Tops", "float", "step(3.5, Particles.Arm)"), ("Particles.Lifetime", "float", "%g" % f["lasts_s"]))
            cloud.born(("Particles.Much", "float", "lerp(lerp(0.66, 0.60, Particles.Tops) + 0.16 * Particles.Luck, 1.0, Particles.Main)"), ("Particles.Off", "three", "float3(cos(Particles.Turn), sin(Particles.Turn), 0) * (1 - Particles.Main) * lerp(0.42 + 0.16 * Particles.Luck, 0.20, Particles.Tops) + float3(0, 0, 0.36 + 0.12 * Particles.Luck) * Particles.Tops"))
            cloud.frame(("Particles.Goes", "float", "1 - exp(-3.2 * %s)" % clock))
            cloud.frame(("Particles.Position", "place", middle + " + Particles.Off * Particles.Goes * %s + User.Wind * Particles.Age * 0.6" % size), ("Particles.SpriteSize", "two", "float2(%g, %g) * %s * Particles.Much" % (wide, high, size)),
                        *(FX_COLORS + [fx_edge(), fx_more("saturate(Particles.NormalizedAge * lerp(1.15 - 0.35 * Particles.Luck, 1.0, Particles.Main) - 0.06 * %s)" % fx_soft(0.02, 0.28, "Particles.NormalizedAge"), "%g * (fmod(Particles.Arm, 2.0) < 0.5 ? 1 : -1)" % f["film"][2], "0.10 * " + size, "%s * (0.20 + 0.14 * saturate(%s / 0.5)) * Particles.Much" % (size, clock))]))
            cloud.draw("Sprite", Material=self.looks["Blast"], FacingMode="FaceCameraPosition", Alignment="Unaligned", SortMode="ViewDistance", PivotInUVSpace={"x": 0.5, "y": round(1 - low / high, 4)})
            # And the pall that stands over it when the fire is out: black, dense, let go from the burning place for a second and more, and still climbing long after.
            pall = self.emitter("Pall").at_once(34)
            pall.born(FX_LUCK, ("Particles.Arm", "float", "fmod(float(Particles.UniqueID), 34.0)"), ("Particles.Other", "float", "rand(1.0)"), ("Particles.Way", "three", FX_ANY))
            pall.born(("Particles.Late", "float", "(0.28 + 5.6 * pow(Particles.Arm / 34.0, 1.35)) * %g" % second))
            pall.born(("Particles.Lifetime", "float", "Particles.Late + (4.4 + 1.8 * Particles.Other - 1.2 * Particles.Arm / 34.0) * %g" % second), ("Particles.Less", "float", "1 - 0.40 * Particles.Arm / 34.0"))
            pall.frame(("Particles.Then", "float", "max(Particles.Age - Particles.Late, 0) / %g" % second), ("Particles.Old", "float", "saturate((Particles.Age - Particles.Late) / (Particles.Lifetime - Particles.Late))"))
            pall.frame(("Particles.Climbs", "float", "0.16 + (0.78 - 0.25 * Particles.Arm / 34.0) * (1 - exp(-0.75 * Particles.Then)) + 0.15 * Particles.Then"))
            pall.frame(("Particles.Position", "place", "%s + (float3(Particles.Way.xy, 0) * (0.10 + 0.24 * Particles.Climbs) * Particles.Less + float3(sin(Particles.Climbs * 2.3 + 1) * 0.10, cos(Particles.Climbs * 1.9) * 0.08, Particles.Climbs)) * %s + User.Wind * Particles.Then * %g" % (ground, size, second)),
                       ("Particles.SpriteSize", "two", "float2(1, 1) * %s * (0.24 + 0.30 * Particles.Other + 0.20 * Particles.Then) * (0.60 + 0.45 * Particles.Climbs) * Particles.Less" % size), ("Particles.SpriteRotation", "float", "Particles.Luck * 360 + (Particles.Other - 0.5) * 16 * Particles.Then"),
                       ("Particles.Color", "color", "float4(float3(0.082, 0.076, 0.072) * lerp(0.6, 1.5, Particles.Other), %g * %s * %s)" % (min(1.15 * f["smoke"], 1), fx_soft(0, 0.35, "Particles.Then"), fx_soft(1, 0.55, "Particles.Old"))), FX_COLORS[1], fx_edge(), fx_more("0.5 * Particles.Old", 0, 0, 0))
            pall.draw("Sprite", Material=self.looks["Puff"], FacingMode="FaceCameraPosition", Alignment="Unaligned", SortMode="ViewDistance")
        flash = self.emitter("Flash").at_once(1).born(FX_LUCK, ("Particles.Lifetime", "float", "%g" % min(0.09 * second, 0.12)))
        flash.frame(("Particles.Position", "place", middle), ("Particles.SpriteSize", "two", "float2(2.9, 2.9) * " + size), ("Particles.Color", "color", "float4(lerp(User.Color.rgb, 1, 0.5), 2.2 * (1 - Particles.NormalizedAge))"), FX_COLORS[1], fx_edge())
        flash.draw("Sprite", Material=self.looks["Spark"], FacingMode="FaceCamera", Alignment="Unaligned")
        if f["sparks"] > 0:
            # Hair-thin streaks, few of them long, and what comes down on the ground leaps up again, not as high.
            e = self.emitter("Sparks").at_once(int(max(1, round(340 * f["sparks"]))))
            e.born(FX_LUCK, ("Particles.Other", "float", "rand(1.0)"), ("Particles.Third", "float", "rand(1.0)"), ("Particles.Turn", "float", "rand(1.0) * 6.28318"), ("Particles.Up", "float", "lerp(0.02, 1.0, rand(1.0))"))
            e.born(("Particles.Way", "three", upward("Particles.Turn", "Particles.Up")), ("Particles.Fast", "float", "%g + 3.4 * Particles.Other * Particles.Other" % (1 + 0.8 * f["wild"])), ("Particles.Lifetime", "float", "(0.35 + 1.5 * Particles.Luck * Particles.Luck) * %g" % second))
            e.frame(("Particles.Flown", "three", thrown(clock, 2.6)), ("Particles.Goes", "three", goes(clock, 2.6)))
            e.frame(("Particles.Under", "float", "max(-%g - Particles.Flown.z, 0)" % f["over"] if f["dust"] > 0 else "0.0"))
            e.frame(("Particles.Position", "place", "%s + (Particles.Flown + float3(0, 0, 1) * Particles.Under * (1 + 0.35 * Particles.Third)) * %s" % (middle, size)),
                    ("Particles.Velocity", "three", "Particles.Goes * float3(1, 1, Particles.Under > 0 ? -0.35 * Particles.Third - 0.02 : 1) * %s / %g" % (size, second)))
            e.frame(("Particles.SpriteSize", "two", "float2(1, 1) * %s * (0.0016 + 0.0034 * Particles.Third * Particles.Third * Particles.Third) + float2(0, length(Particles.Velocity) * %g * (0.010 + 0.060 * Particles.Third * Particles.Luck))" % (size, second)),
                    # Some are white, most are orange, and all go out red.
                    ("Particles.Color", "color", "float4(lerp(lerp(User.Color.rgb, User.Core.rgb, Particles.Third * Particles.Third), User.Edge.rgb, Particles.NormalizedAge * Particles.NormalizedAge), 2.2 * pow(saturate(1 - Particles.NormalizedAge), 0.7) * (0.5 + 1.1 * Particles.Luck))"), FX_COLORS[1], fx_edge())
            e.draw("Sprite", Material=self.looks["Spark"], FacingMode="FaceCamera", Alignment="VelocityAligned")
        many = int(round(13 * f["many"]))
        if many:
            # Pieces, and behind each an arm of smoke that stays where it was let go, widens and thins out.
            joints, arm, slows = 14, 0.42, 1.5
            for name in ("Arms", "Pieces") if f["smoke"] > 0 else ("Pieces",):
                e, each = self.emitter(name), joints if name == "Arms" else 1
                e.set(e.SPAWN, ("Emitter.Launch", "float", fx_round("Engine.Time * 0.618")))
                e.at_once(many * each)
                e.born(FX_LUCK, ("Particles.One", "float", "fmod(float(Particles.UniqueID), %d.0)" % (many * each)))
                e.born(("Particles.Arm", "float", "floor(Particles.One / %d.0)" % each), ("Particles.Joint", "float", "fmod(Particles.One, %d.0) / %d.0" % (each, joints)))
                e.born(("Particles.Turn", "float", "(Particles.Arm * %g + %s) * 6.28318" % (5.0 / many, lot(1))), ("Particles.Up", "float", "0.12 + 0.85 * " + lot(2)), ("Particles.Fast", "float", "1.5 + 1.5 * " + lot(3)), ("Particles.Burns", "float", "0.40 + 0.6 * " + lot(4)))
                e.born(("Particles.Way", "three", upward("Particles.Turn", "Particles.Up")), ("Particles.Lifetime", "float", "(Particles.Burns%s) * %g" % (" + %g" % arm if name == "Arms" else "", second)))
                # When what is here was let go.
                e.frame(("Particles.Then", "float", "max(%s - %g * Particles.Joint, 0)" % (clock, arm)))
                e.frame(("Particles.Position", "place", "%s + %s * %s" % (middle, thrown("Particles.Then", slows), size)), ("Particles.Velocity", "three", "%s * %s / %g" % (goes("Particles.Then", slows), size, second)))
                if name == "Arms":
                    e.frame(("Particles.There", "float", "sqrt(saturate(1 - Particles.Then / Particles.Burns)) * saturate(1 - (%s - Particles.Then) / %g) * saturate((%s - %g * Particles.Joint) * 40)" % (clock, arm, clock, arm)),
                            ("Particles.Wide", "float", "%s * 2 * (0.012 + 0.085 * pow(max(%s - Particles.Then, 0), 0.7)) * (0.7 + 0.6 * Particles.Luck)" % (size, clock)))
                    # Each as long as from one to the next, or they are beads on a string.
                    e.frame(("Particles.SpriteSize", "two", "float2(Particles.Wide, Particles.Wide + length(Particles.Velocity) * %g)" % (1.9 * arm * second / joints)), ("Particles.SpriteAlignment", "three", "normalize(Particles.Velocity + float3(0, 0, 0.01))"),
                            ("Particles.Color", "color", "float4(0.10, 0.093, 0.088, %g * Particles.There)" % min(1.05 * f["smoke"], 1)), FX_COLORS[1], fx_edge(), fx_more("Particles.NormalizedAge", 0, 0, 0))
                    e.draw("Sprite", Material=self.looks["Puff"], FacingMode="FaceCamera", Alignment="CustomAlignment")
                else:
                    e.frame(("Particles.SpriteSize", "two", "float2(1, 1) * %s * (0.022 + 0.03 * Particles.Luck) + float2(0, length(Particles.Velocity) * %g)" % (size, 0.03 * second)),
                            ("Particles.Color", "color", "float4(lerp(User.Color.rgb, User.Edge.rgb, Particles.NormalizedAge), 1.2 * (1 - Particles.NormalizedAge))"), FX_COLORS[1], fx_edge())
                    e.draw("Sprite", Material=self.looks["Spark"], FacingMode="FaceCamera", Alignment="VelocityAligned")
        if f["dust"] > 0:
            # What it blows off the ground: a ring that runs out along it and rolls over itself, further some ways than
            # others, and what that leaves behind.
            whole = int(max(1, round(170 * f["dust"])))
            e = self.emitter("Dust").at_once(whole)
            e.born(FX_LUCK, ("Particles.Other", "float", "rand(1.0)"), ("Particles.Turn", "float", "(float(Particles.UniqueID) + 0.7 * rand(1.0)) * %g" % (6.28318 * 0.38197)), ("Particles.Roll", "float", "rand(1.0) * 6.28318"), ("Particles.Ring", "float", "step(rand(1.0), 0.72)"), ("Particles.Lifetime", "float", "%g * lerp(0.6, 1.0, rand(1.0))" % f["lasts_s"]))
            e.born(("Particles.Far", "float", "(1 + 0.13 * sin(Particles.Turn * 3 + %g) + 0.09 * sin(Particles.Turn * 7 + %g)) * lerp(0.25 + 0.75 * sqrt(rand(1.0)), 1, Particles.Ring)" % (f["seed"] * 1.7 % 6.28, f["seed"] * 2.9 % 6.28)))
            e.frame(("Particles.Wide", "float", "%s * (0.17 + 0.17 * Particles.Luck * Particles.Luck) * min(0.55 + 1.5 * %s, 2.4)" % (size, clock)), ("Particles.Tube", "float", "0.022 + 0.055 * (1 - exp(-2.2 * %s))" % clock), ("Particles.Goes", "float", "Particles.Roll + 5 * (1 - exp(-1.6 * %s))" % clock))
            e.frame(("Particles.Out", "float", "(0.16 + 0.92 * (1 - exp(-2.7 * %s))) * Particles.Far + Particles.Tube * cos(Particles.Goes) * Particles.Ring" % clock), ("Particles.Over", "float", "lerp(0.02 + 0.07 * Particles.Other * Particles.Other, Particles.Tube * (0.9 + sin(Particles.Goes) * sqrt(Particles.Other)), Particles.Ring)"))
            e.frame(("Particles.Position", "place", "%s + float3(cos(Particles.Turn) * Particles.Out, sin(Particles.Turn) * Particles.Out, Particles.Over) * %s + float3(0, 0, 0.2) * Particles.Wide + User.Wind * Particles.Age * 0.5" % (ground, size)),
                    ("Particles.SpriteSize", "two", "float2(1.5, 0.85) * Particles.Wide"), ("Particles.Color", "color", "float4(float3(0.6, 0.5, 0.39) * (1 + 0.25 * sin(Particles.Goes) * Particles.Ring), 0.36 * %s * exp(-1.0 * %s) * saturate((1 - Particles.NormalizedAge) * 4))" % (fx_soft(0.02, 0.12, clock), clock)), FX_COLORS[1], fx_edge(), fx_more("Particles.NormalizedAge", 0, 0, 0))
            e.draw("Sprite", Material=self.looks["Puff"], FacingMode="FaceCamera", Alignment="Unaligned")
            # And the ground is black where it went off, for as long as the cloud is there and a while after.
            s = self.emitter("Scorch").at_once(1).born(FX_LUCK, ("Particles.Lifetime", "float", "%g" % (f["lasts_s"] + 20)))
            s.frame(("Particles.Position", "place", ground), ("Particles.DecalSize", "three", "float3(1.5, 1.5, 0.5) * " + size), ("Particles.DecalFade", "float", "saturate((Particles.Lifetime - Particles.Age) / 6) * saturate(%s / 0.12)" % clock),
                    ("Particles.Color", "color", "float4(User.Color.rgb * User.Glow * saturate(1 - %s / 2.5), 0.5 * %s)" % (clock, size)))
            s.draw("Decal", Material=self.looks["Scorch"])
        if f["dust"] > 0 and f["sparks"] > 0:
            # What it threw about and what burns on where it fell: grit that comes down, stays, and small fires.
            self.lumps("Grit", int(max(1, round(130 * f["dust"]))), [[("Particles.Turn", "float", "rand(1.0) * 6.28318"), ("Particles.Up", "float", "lerp(0.15, 0.95, rand(1.0))")],
                [("Particles.Way", "three", upward("Particles.Turn", "Particles.Up")), ("Particles.Fast", "float", "0.5 + 2.6 * Particles.Other * Particles.Other")],
                # When it is down: as if there were no air, near enough.
                [("Particles.Down", "float", "(Particles.Way.z * Particles.Fast + sqrt(Particles.Way.z * Particles.Fast * Particles.Way.z * Particles.Fast + 4 * %g * %g)) / (2 * %g)" % (f["falls"], f["over"], f["falls"]))]],
                [[("Particles.Then", "float", "min(%s, Particles.Down)" % clock)],
                 [("Particles.Position", "place", "%s + float3(Particles.Way.xy * Particles.Fast * Particles.Then * 0.8, max(%g + Particles.Way.z * Particles.Fast * Particles.Then - %g * Particles.Then * Particles.Then, 0.001)) * %s" % (ground, f["over"], f["falls"], size))]],
                "%s * (0.0016 + 0.0105 * Particles.Luck * Particles.Luck * Particles.Luck * Particles.Luck) * saturate((1 - Particles.NormalizedAge) * 12)" % size, "saturate(1.1 - %s / (0.5 + 3 * Particles.Third))" % clock, "0.25", once="%g" % (f["lasts_s"] + 20))
            if "Blaze" in self.looks:
                fires, stays = 8, "%g" % (f["lasts_s"] + 16)
                lies = [[("Particles.Turn", "float", "(Particles.One + 0.6 * Particles.Other) * %g" % (6.28318 * 0.38197)), ("Particles.Far", "float", "0.10 + 0.42 * sqrt((Particles.One + 0.5 * Particles.Third) / %d.0)" % fires)]]
                there = "%s * %s" % (fx_soft(0.15, 0.7, clock), fx_soft(1, 0.7, "Particles.NormalizedAge"))
                where = "%s + float3(cos(Particles.Turn), sin(Particles.Turn), 0) * Particles.Far * %s" % (ground, size)
                self.licks("Fires", fires, self.looks["Blaze"], f["fires"]["card"], f["fires"]["film"][1], "%s * lerp(0.07, 0.24, Particles.Luck * Particles.Luck) * lerp(0.4, 1, %s)" % (size, there), lies,
                           [[("Particles.Position", "place", where), ("Particles.Up", "three", "float3(0, 0, 1)")]], 1.0, there, once=stays)
                glow = "(0.10 * %s)" % size
                e = self.emitter("Glows").at_once(fires).born(FX_LUCK, ("Particles.Lifetime", "float", stays), ("Particles.Other", "float", "0.5"), ("Particles.Third", "float", "0.5"), ("Particles.One", "float", "fmod(float(Particles.UniqueID), %d.0)" % fires))
                e.born(*lies[0])
                e.frame(("Particles.Position", "place", where + " + float3(0, 0, 0.09) * " + size), ("Particles.LightRadius", "float", "15 * " + glow))
                e.frame(("Particles.Color", "color", "float4(float3(1.0, 0.42, 0.10) * User.Light * %g * %s * (1 + 0.25 * sin(Engine.Time * 13 + Particles.Luck * 40) * sin(Engine.Time * 7.7 + Particles.Luck * 9)), 1)" % (self.f["lights_cd"] * 10000.0 * 0.012 / (0.10 * self.cm) ** 2, there)))
                e.draw("Light", RadiusScale=1.0, bAffectsTranslucency=True, bAllowMegaLights=True, bMegaLightsCastShadows=True, bOverrideInverseExposureBlend=True, InverseExposureBlend=1.0, bUseInverseSquaredFalloff=False, DefaultExponent=14.0)
        for k, mesh in enumerate(self.shards):
            # What is left of the thing that went off, whose middle is where the effect is: the shell stays, the rest flies and lies about.
            box, stays = load(mesh[0]).get_bounds(), "%g" % (f["lasts_s"] + 24)
            if k == 0:
                self.shard("Shell", mesh, [], [[("Particles.Position", "place", FX_OWNER + " - float3(0, 0, %g)" % (f["stands"] * 100)), ("Particles.Scale", "three", "float3(1, 1, 1)")]], stays)
                continue
            fast, up, turn = (0.55, 0.97, 0.7) if k == 1 else (0.95 + 0.35 * k, 0.55, 1.1 + 2.2 * k)
            lies = f["stands"] * 100 - 0.55 * min(box.box_extent.x, box.box_extent.y, box.box_extent.z) - 1.0
            fall = "(%g * %s)" % (f["falls"], size)
            rises = "(%g * %s)" % (up * fast * (3.0 if k == 1 else 1.3), size)
            self.shard("Lid" if k == 1 else "Scrap%d" % (k - 1), mesh, [[("Particles.Down", "float", "(%s + sqrt(%s * %s + 4 * %s * %g)) / (2 * %s)" % (rises, rises, rises, fall, max(lies, 1.0), fall))]],
                       [[("Particles.Then", "float", "min(%s, Particles.Down)" % clock)], [("Particles.Left", "float", "Particles.Down - Particles.Then")],
                        [("Particles.Position", "place", "%s + float3(%g * %s * Particles.Then, %g * %s * Particles.Then, %s * Particles.Then - %s * Particles.Then * Particles.Then)" % (FX_OWNER, math.cos(turn) * fast * 0.62, size, math.sin(turn) * fast * 0.62, size, rises, fall)),
                         ("Particles.Scale", "three", "float3(1, 1, 1)"),
                         # It comes down lying as it will lie, having turned over and over until then.
                         ("Particles.MeshOrientation", "quat", "float4(normalize(float3(%g, %g, 0.25)) * sin(Particles.Left * %g + %g), cos(Particles.Left * %g + %g))" % (math.cos(turn * 3), math.sin(turn * 3), 3.4 + 0.7 * k, 0.06 if k == 1 else 0.75, 3.4 + 0.7 * k, 0.06 if k == 1 else 0.75))]], stays)
            if f["smoke"] > 0:
                e = self.emitter("Trail%d" % k).at_once(16).born(FX_LUCK, ("Particles.Other", "float", "rand(1.0)"), ("Particles.One", "float", "fmod(float(Particles.UniqueID), 16.0)"))
                e.born(("Particles.Then", "float", "0.03 + Particles.One * 0.055"), ("Particles.Lifetime", "float", "%g * (2.2 + Particles.Other)" % second))
                e.frame(("Particles.Since", "float", "max(%s - Particles.Then, 0)" % clock))
                e.frame(("Particles.Position", "place", "%s + float3(%g * %s * Particles.Then, %g * %s * Particles.Then, %s * Particles.Then - %s * Particles.Then * Particles.Then + 0.05 * Particles.Since * %s)" % (FX_OWNER, math.cos(turn) * fast * 0.62, size, math.sin(turn) * fast * 0.62, size, rises, fall, size)),
                        ("Particles.SpriteSize", "two", "float2(1, 1) * %s * (0.035 + 0.075 * sqrt(Particles.Since)) * (0.8 + 0.5 * Particles.Luck)" % size), ("Particles.SpriteRotation", "float", "Particles.Luck * 360"),
                        ("Particles.Color", "color", "float4(0.055, 0.050, 0.047, 0.8 * step(Particles.Then, %s) * %s * (1 - Particles.One / 20.0))" % (clock, fx_soft(1, 0.35, "Particles.NormalizedAge"))), FX_COLORS[1], fx_edge(), fx_more("0.6 * Particles.NormalizedAge", 0, 0, 0))
                e.draw("Sprite", Material=self.looks["Puff"], FacingMode="FaceCameraPosition", Alignment="Unaligned", SortMode="ViewDistance")
        # It lights from the cloud's outside, as that grows, and long enough to be seen: what goes off mostly goes off in something.
        turn = "(Particles.Stand * 1.25664 + 0.6)"
        much = self.lit("%s * %s" % (size, size), self.cm ** 2)
        self.lamp("Lamp", [], [[("Particles.Position", "place", "%s + (Particles.Stand > 4.5 ? float3(0, 0, 0.50) : float3(cos(%s) * 0.36, sin(%s) * 0.36, 0.10 + 0.07 * fmod(Particles.Stand, 3.0))) * %s * (0.75 + 0.45 * saturate(%s / 0.5))" % (middle, turn, turn, size, clock))]], much, soft="(0.35 * %s)" % size, stands=6,
                  tint="lerp(1, float3(1, 0.62, 0.36), saturate(%s / 0.7))" % clock,
                  flicker="2.2 * pow(saturate(1 - %s / 0.12), 2) + 0.9 * pow(saturate(1 - %s / 1.9), 2) * (1 + 0.15 * sin(%s * 31))" % (clock, clock, clock), once="%g" % (1.9 * second))
        self.fill(middle + " + float3(0, 0, 0.9) * " + size, much, "(1.6 * %s)" % size, once="%g" % f["lasts_s"], flicker="0.25 + pow(saturate(1 - %s / 2.2), 2)" % clock)

    def water(self):
        f, long_ = self.f, self.goes()
        self.body("Flow", 129, 2.6, ("%s / max(User.Size * 0.5, 0.01)" % long_, f["wild"], f["speed"], 0))
        if f["sparks"] > 0:
            e = self.emitter("Drops").rate(30 * f["sparks"])
            e.born(FX_LUCK, ("Particles.Other", "float", "rand(1.0)"), ("Particles.Way", "three", FX_ANY), ("Particles.Lifetime", "float", "lerp(0.7, 1.6, rand(1.0)) / %g" % max(f["speed"], 0.05)), ("Particles.From", "float", "rand(1.0) * 0.85"))
            for step in self.on_way("Particles.From + 0.15 * Particles.NormalizedAge", "Particles.Way * (0.5 + 1.1 * Particles.Luck * sqrt(Particles.NormalizedAge)) * User.Size * Engine.Owner.Scale.x"):
                e.frame(*step)
            e.frame(("Particles.SpriteSize", "two", "float2(1, 1) * User.Size * Engine.Owner.Scale.x * (0.05 + 0.22 * Particles.Other * Particles.Other * Particles.Other) * sqrt(saturate(4 * Particles.NormalizedAge * (1 - Particles.NormalizedAge)))"), FX_COLORS[0], FX_COLORS[1], fx_edge())
            e.draw("Sprite", Material=self.looks["Drop"], FacingMode="FaceCamera", Alignment="Unaligned")


FX_WEARS = {"leaves": ["Leaf"], "petals": ["Leaf"], "feathers": ["Leaf"], "ash": ["Leaf"], "snow": ["Fleck"], "rain": ["Fleck"], "dust": ["Fleck"], "splash": ["Crown", "Drop", "Ripple"], "muzzle": ["Star", "Spark"], "explosion": ["Blast", "Spark", "Puff", "Scorch", "Lump"], "water": ["Flow", "Drop"], "flame": ["Flame", "Smoke", "Spark", "Coals", "Rag", "Soot", "Lump"], "orb": ["Orb", "Spark", "Flow", "Drop"], "beam": ["Beam", "Star", "Spark"], "stream": ["Stream", "Star", "Spark"], "lightning": ["Bolt", "Star", "Spark"], "ring": ["Ring", "Curtain", "Spark"], "shield": ["Shield", "Spark"], "trail": ["Trail"], "aura": ["Aura", "Wisp", "Spark"]}
FX_OWN = ("Bolts", "Signs", "Cells", "Film", "Way", "Sides", "Shapes", "Burns", "Drift")  # pictures of one effect alone; the rest are the same for all
FX_VERSION = "21"  # raised when what a system is made of changes


def fx_picture(file, own):
    """One picture of numbers: with the effect it is of, or in /Game/Relay when it is the same for all."""
    name = os.path.basename(file)[:-4]
    folder = into if own else FX.rstrip("/")
    path = "%s/%s" % (folder, name)
    with open(file, "rb") as raw:
        md5 = hashlib.md5(raw.read() + b"whole").hexdigest()
    had = load(path) if asset_exists(path) else None
    if path in looked_over:
        return had
    looked_over.add(path)
    if had is not None and tag(had, "RelayPart").split(" ")[0] == md5:
        answer["unchanged"].append(name)
        return had
    task = unreal.AssetImportTask()
    for key, value in dict(filename=file, destination_path=folder, destination_name=name, automated=True, replace_existing=True, save=False).items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    made = load(path, "texture")
    made.set_editor_property("srgb", False)
    made.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    if made.get_editor_property("virtual_texture_streaming"):
        made.set_editor_property("virtual_texture_streaming", False)
    # The engine cannot tell how large a particle stands on the screen, and left a shield with cells of 32 pixels.
    made.set_editor_property("never_stream", True)
    if not name.endswith(("_Threads", "_Flow")):
        for key in ("address_x", "address_y"):
            made.set_editor_property(key, unreal.TextureAddress.TA_CLAMP)
    tag(made, "RelayPart", md5 + " " + md5)
    touch(made)
    answer["new" if had is None else "renewed"].append(name)
    return made


def fx_changed(path):
    """Whether somebody changed a system since it was made here."""
    spare = "%s/Relay_%s_%d" % (into, short(path), os.getpid())
    if unreal.EditorAssetLibrary.duplicate_asset(path, spare) is None:
        return True
    try:
        had, now = tag(load(path), "RelayDrawn").split(" "), fx_digest("%s.%s" % (spare, short(spare))).split(" ")
        # One whose material was deleted has a hole where it was: that is to be mended, and is not what somebody made of it.
        return had[0] != now[0] and not (now[2] == "hole" and had[1:2] == now[1:2])
    finally:
        unreal.EditorAssetLibrary.delete_asset(spare)


def fx_digest(system):
    """What stands in a system, as a word; the same but for its materials; and whether one of those is gone."""
    me, wears = at_(system), []
    said = [fx_call("GetUserVariables", system=me)]
    for one in fx_call("GetSystemSummary", system=me)["returnValue"]["emitters"]:
        of = {"system": me, "emitterName": one["emitterName"]}
        looks = fx_call("GetRendererData", rendererRef=dict(of, rendererIndex=0))["returnValue"]
        looks = json.loads(looks["propertyValues"]) if "propertyValues" in looks else dict(looks)
        if "Material" in looks:
            wears.append((looks.pop("Material") or {}).get("refPath"))
        said += [one, fx_call("GetEmitterInputValues", emitterRef=of), looks]
    # The engine gives each module it makes a number of its own, each struct in memory its place, and says what a
    # renderer finds only once it has compiled.
    word = lambda x: hashlib.md5(re.sub(r"SetVariables_[0-9A-F]+|0x[0-9a-f]+|bBindingExistsOnSource\W+(true|false)", "", json.dumps(x, sort_keys=True).replace(system, "")).encode()).hexdigest()
    return "%s %s %s" % (word([said, wears]), word(said), "whole" if all(wears) else "hole")


def fx_lost(system):
    unreal.AutomationUtilsBlueprintLibrary.finish_all_asset_compilation()
    lost = []
    for one in fx_call("GetSystemSummary", system=at_(system))["returnValue"]["emitters"]:
        has_ = fx_call("GetRendererData", rendererRef={"system": at_(system), "emitterName": one["emitterName"], "rendererIndex": 0})["returnValue"]
        has_ = json.loads(has_["propertyValues"]) if "propertyValues" in has_ else has_
        if not has_.get("ColorBinding", {}).get("bBindingExistsOnSource", True):
            lost.append(one["emitterName"])
    return lost


def effect(facts):
    """One effect: its pictures, its looks, and its system made or filled anew. Why not, in words."""
    facts.setdefault("pictures", {})  # not said of a kind that has none
    kind_, shared = facts["kind"], {}
    pictures = dict((called, fx_picture(file, called in FX_OWN)) for called, file in facts["pictures"].items())
    looks_ = {}
    wears = ["Blaze" if look == "Flame" and "Way" in pictures else look for look in FX_WEARS[kind_] if facts.get("draws") or kind_ != "orb" or look not in ("Flow", "Drop")]
    for look in wears:
        reads = dict((called, pictures.get(called)) for called in FX_LOOKS[look][1])
        looks_[look] = fx_look(look, reads)
        own = [called for called in reads if called in FX_OWN]
        if own or look == "Aura":
            looks_[look] = fx_instance(facts, look, looks_[look], dict((called, pictures[called]) for called in own))
    if kind_ == "explosion" and "Burns" in pictures:
        small = {"Film": pictures["Burns"], "Way": pictures["Drift"]}
        looks_["Blaze"] = fx_instance(facts, "Blaze", fx_look("Blaze", dict(small, Flow=pictures["Flow"])), small, "_Fires")
    shards = fx_shards(facts)
    if kind_ == "aura":
        say("notes", "the flame of %s on the body itself is %s: set it as the Overlay Material of the skeletal mesh component, and attach NS_%s to that component for the wisps and sparks" % (facts["effect"], short(package(looks_["Aura"])), facts["effect"]))
    why = fx_ready()
    if why:
        say("notes", "NS_%s was not made, only its materials (%s): %s" % (facts["effect"], ", ".join(sorted("M_FX_" + look for look in wears)), why))
        return None
    path = "%s/NS_%s" % (into, facts["effect"])
    worn = sorted(package(m) + tag(m, "RelayBorn") for m in list(looks_.values()) + [m for _, wears in shards for m in wears if m is not None])
    said = hashlib.md5(json.dumps([FX_VERSION, dict((k, v) for k, v in facts.items() if k != "pictures"), worn], sort_keys=True).encode()).hexdigest()
    system = "%s.NS_%s" % (path, facts["effect"])
    if asset_exists(path):
        had = load(path)
        if kind(had) != "NiagaraSystem" or not tag(had, "RelaySays"):
            return "%s is there already and was not made by this. Give another folder, or move that one away in the editor" % path
        if tag(had, "RelaySays") == said and not ARGS.get("all"):
            answer["unchanged"].append(short(path))
            return None
        if not ARGS.get("all") and tag(had, "RelaySays") != "half" and fx_changed(path):
            say("kept", "%s, which was changed in Unreal: all: true makes it anew from the recipe" % short(path))
            return None
        fresh, before = False, json.loads(tag(had, "RelayParts") or "{}") if tag(had, "RelaySays") != "half" and not ARGS.get("all") else {}
    else:
        fx_call("CreateNiagaraSystem", assetName=short(path), assetPath=into, templateSystem=at_("/Niagara/DefaultAssets/DefaultSystem.DefaultSystem"))
        for one in fx_call("GetSystemSummary", system=at_(system))["returnValue"]["emitters"]:
            fx_call("RemoveEmitter", emitterRef={"system": at_(system), "emitterName": one["emitterName"]})
        fresh, before = True, {}
    try:
        steps = Effect(dict(facts), path, looks_, shards).make()
        parts = fx_parts(steps, worn)
        if before.get("shape") == parts["shape"]:
            names = parts["names"] = before["names"]
            fx_all(system, [step for step, was, now in zip(steps, before["said"], parts["said"]) if was != now], names)
        else:
            names = parts["names"] = []
            if not fresh:
                for one in fx_call("GetSystemSummary", system=at_(system))["returnValue"]["emitters"]:
                    fx_call("RemoveEmitter", emitterRef={"system": at_(system), "emitterName": one["emitterName"]})
            fx_all(system, steps, names)
    except Exception:
        # Half of one is nobody's work: gone, or made anew next time.
        if fresh:
            unreal.EditorAssetLibrary.delete_asset(path)
        else:
            tag(load(path), "RelaySays", "half")
            tag(load(path), "RelayDrawn", fx_digest(system))
        raise
    made = load(path)
    tag(made, "RelaySays", said)
    tag(made, "RelayParts", json.dumps(parts))
    tag(made, "RelayDrawn", fx_digest(system))
    touch(made)
    say("new" if fresh else "renewed", short(path))
    if facts.get("on"):
        say("notes", "%s goes on %s in the recipe: attach a Niagara component with it to that socket or bone" % (short(path), " and ".join(facts["on"])))
    if facts.get("lights_cd"):
        fx_shadows()
    checked[short(path)] = {"emitters": [one["emitterName"] for one in fx_call("GetSystemSummary", system=at_(system))["returnValue"]["emitters"]], "user": [one["name"] for one in fx_call("GetUserVariables", system=at_(system))["returnValue"]["userVariables"]]}
    return None


def fx_shards(facts):
    """What is left of the thing an explosion bursts, as it stands in the project, its shell first: each with what it wears here."""
    have = ["%s/%s" % (into, name) for name in facts.get("bursts") or []]
    if not have or not asset_exists(have[0]):
        if have:
            say("notes", "%s bursts nothing: %s is not in %s. Bring the whole recipe, models too" % (facts["effect"], short(have[0]), into))
        return []
    return [(path, [fx_worn(facts, slot.get_editor_property("material_interface")) for slot in load(path).get_editor_property("static_materials")]) for path in have if asset_exists(path)]


def fx_worn(facts, m):
    """A thing's material for a particle of it: M_FX_Torn with the thing's own pictures. Its own, told that particles wear it, would be compiled
    again for all that wears it, and a copy of it has all its many forms compiled for a few pieces: that took the editor more memory than there was."""
    if m is None:
        return None
    if kind(m) != "MaterialInstanceConstant":
        say("notes", "%s is no instance: a piece that flies wears it as it is, which takes `Used with Niagara Mesh Particles` ticked in it" % short(package(m)))
        return m
    pictures = dict((as_what, edit.get_material_instance_texture_parameter_value(m, SLOTS[as_what])) for as_what in ("color", "normal", "orm"))
    parent = fx_torn()
    return fx_instance(facts, "Torn", parent, dict((SLOTS[as_what], t) for as_what, t in pictures.items() if t is not None), "_" + short(package(m)))


def fx_torn():
    """M_FX_Torn: a painted piece as a particle, and no more than that takes."""
    path = FX + "M_FX_Torn"
    make = hashlib.md5(repr((FX_WIRED, "Torn 1")).encode()).hexdigest()[:12]
    m = load(path, "material") if asset_exists(path) else None
    if path in looked_over or m is not None and tag(m, "RelayDrawn").split(" ")[0] == make:
        return m
    looked_over.add(path)
    if m is not None:
        edit.delete_all_material_expressions(m)
        answer["renewed"].append("M_FX_Torn")
    else:
        m = tools.create_asset("M_FX_Torn", FX.rstrip("/"), unreal.Material, unreal.MaterialFactoryNew())
        tag(m, "RelayBorn", os.urandom(6).hex())
        say("new", "M_FX_Torn")
    P, S = unreal.MaterialProperty, unreal.MaterialSamplerType
    for key, value in (("used_with_niagara_mesh_particles", True), ("used_with_static_lighting", False), ("two_sided", True)):
        m.set_editor_property(key, value)

    def picture(as_what, engines, sampler, y):
        e = edit.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -500, y)
        for key, value in (("parameter_name", SLOTS[as_what]), ("texture", load(engines, "engine texture")), ("sampler_type", sampler)):
            e.set_editor_property(key, value)
        return e
    orm = picture("orm", "/Engine/EngineMaterials/DefaultDiffuse_TC_Masks", S.SAMPLERTYPE_MASKS, 500)
    for node, pin, to in ((picture("color", "/Engine/EngineResources/WhiteSquareTexture", S.SAMPLERTYPE_COLOR, 0), "RGB", P.MP_BASE_COLOR), (picture("normal", "/Engine/EngineMaterials/FlatNormal", S.SAMPLERTYPE_NORMAL, 250), "RGB", P.MP_NORMAL),
                          (orm, "R", P.MP_AMBIENT_OCCLUSION), (orm, "G", P.MP_ROUGHNESS), (orm, "B", P.MP_METALLIC)):
        edit.connect_material_property(node, pin, to)
    bad = edit.recompile_material(m)
    if bad:
        say("wrong", "M_FX_Torn does not compile: %s" % "; ".join(str(b) for b in bad)[:600])
    tag(m, "RelayDrawn", "%s %s" % (make, drawing(m)))
    touch(m)
    return m


def fx_shadows():
    """A light of a particle casts a shadow by MegaLights alone, and those want ray tracing: said once where the project has them not."""
    has = unreal.SystemLibrary.get_console_variable_int_value
    said = "what stands round an effect here gets no shadow from its light: that takes MegaLights and Support Hardware Ray Tracing, both in Project Settings, Engine, Rendering. The effect itself is set for it"
    if not (has("r.MegaLights.EnableForProject") and has("r.RayTracing")) and said not in answer["notes"]:
        say("notes", said)


def fx_instance(facts, look, parent, pictures, more=""):
    """The look with an effect's own pictures, or an aura's own colours."""
    path = "%s/MI_FX_%s%s" % (into, facts["effect"], more)
    values = {"numbers": {}, "maps": dict((called, package(t)) for called, t in pictures.items())}
    if look == "Aura":
        values["numbers"] = {"Core": facts["core"] + [1.0], "Color": facts["color"] + [1.0], "Edge": facts["edge"] + [1.0], "Glow": facts["glow"], "Thick": facts["size_m"] * 100, "Speed": facts["speed"]}
    said = json.dumps([package(parent), values], sort_keys=True)
    if asset_exists(path):
        mi = load(path)
        if tag(mi, "RelaySays") == said and mi.get_editor_property("parent") is not None:
            answer["unchanged"].append(short(path))
            return mi
        if mi.get_editor_property("parent") is not None and (not tag(mi, "RelaySays") or json.loads(tag(mi, "RelayLooks")) != shown_by(mi, json.loads(tag(mi, "RelayLooks")))):
            say("kept", "%s, which was changed in Unreal" % short(path))
            return mi
        answer["renewed"].append(short(path))
    else:
        mi = tools.create_asset(short(path), into, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        say("new", short(path))
    edit.set_material_instance_parent(mi, parent)
    for name, value in values["numbers"].items():
        if isinstance(value, list):
            edit.set_material_instance_vector_parameter_value(mi, name, unreal.LinearColor(*value))
        else:
            edit.set_material_instance_scalar_parameter_value(mi, name, value)
    for called, t in pictures.items():
        edit.set_material_instance_texture_parameter_value(mi, called, t)
    edit.update_material_instance(mi)
    tag(mi, "RelaySays", said)
    tag(mi, "RelayLooks", json.dumps(shown_by(mi, values)))
    touch(mi)
    return mi


def effects():
    for facts in ARGS.get("effects") or []:
        try:
            why = effect(facts)
        except Exception as error:
            why = str(error)
        if why:
            say("failed", "%s: %s" % (facts["effect"], why))


def fx_again(system, name):
    """Says a line of an emitter's again, which has the engine compile it."""
    of = {"system": at_(system), "emitterName": name}
    for module in fx_call("GetEmitterInputValues", emitterRef=of)["returnValue"]:
        for one in module["inputs"]:
            line = (one["value"].get("value") or {}).get("hlslExpression")
            if one["name"] == "Particles.Color" and line:
                last = dict(moduleName=module["moduleName"], line=line)
    line = last["line"][:-4] if last["line"].endswith(" * 1") else last["line"] + " * 1"
    fx_call("SetStackInputData", stackInputRef=dict(of, scriptName=Emitter.FRAME, moduleName=last["moduleName"], inputNameStack=["Particles.Color"]),
            inputData={"struct": at_("/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression"), "value": {"hlslExpression": line}})


def fx_runs(path):
    """Whether the engine would start it now."""
    world_ = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    one = unreal.NiagaraFunctionLibrary.spawn_system_at_location(world_, load(path), unreal.Vector(0, 0, 0), auto_destroy=False)
    if one is None:
        return False
    runs = one.is_active()
    one.destroy_component(one)
    return runs


def effects_awake(saved):
    """Sees to it that each new system runs. What is said to 5.9.0 while it compiles is left out: the emitters said last
    are white squares, and the system does not start. A line said again mends the one, an emitter that comes and goes,
    a save and a load the other; it takes two rounds."""
    # A picture whose settings were just changed is white in the open editor until it is loaded again.
    pictures = [unreal.load_package(path) for path in saved if short(path).startswith("T_FX_")]
    if pictures:
        unreal.AutomationUtilsBlueprintLibrary.finish_all_asset_compilation()
        unreal.EditorLoadingAndSavingUtils.reload_packages(pictures)
    for path in [path for path in saved if short(path).startswith("NS_")]:
        system = "%s.%s" % (path, short(path))
        for _ in range(5):
            lost = fx_lost(system)
            for name in lost:
                fx_again(system, name)
            spare = []
            Emitter(spare, "Spare")
            for step in spare:
                fx_do(system, step, [])
            fx_call("RemoveEmitter", emitterRef={"system": at_(system), "emitterName": "Spare"})
            unreal.AutomationUtilsBlueprintLibrary.finish_all_asset_compilation()
            tag(load(path), "RelayDrawn", fx_digest(system))
            unreal.EditorAssetLibrary.save_asset(path, False)
            unreal.EditorLoadingAndSavingUtils.reload_packages([unreal.load_package(path)])
            if not lost and fx_runs(path):
                break
        else:
            say("wrong", "%s: the engine %s, and says no more than that. Bring it again, with all: true" % (short(path), "left out what its %s set%s" % (" and ".join(lost), "s" if len(lost) == 1 else "") if lost else "does not start it"))

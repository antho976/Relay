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

FX_TOOLS = "NiagaraToolsets.NiagaraToolset_System"
FX_KINDS = {"float": ("Niagara.NiagaraFloat", ["value"]), "int": ("Niagara.NiagaraInt32", ["value"]), "bool": ("Niagara.NiagaraBool", ["value"]), "place": ("Niagara.NiagaraPosition", "xyz"),
            "two": ("CoreUObject.Vector2f", "xy"), "three": ("CoreUObject.Vector3f", "xyz"), "four": ("CoreUObject.Vector4f", "xyzw"), "color": ("CoreUObject.LinearColor", "rgba")}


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


class Emitter(object):
    """One emitter, from the engine's smallest."""
    SPAWN, UPDATE, BORN, FRAME = "EmitterSpawnScript", "EmitterUpdateScript", "ParticleSpawnScript", "ParticleUpdateScript"

    def __init__(self, system, name):
        self.me = {"system": at_(system), "emitterName": name}
        self.stays = False
        fx_call("AddEmitter", system=at_(system), templateEmitter=at_("/Niagara/DefaultAssets/Templates/Emitters/Minimal.Minimal"), emitterName=name)
        # It goes round by itself for as long as the system does.
        for what, enum, which in (("Life Cycle Mode", "ENiagaraEmitterLifeCycleMode", 1), ("Loop Behavior", "ENiagara_EmitterStateOptions", 0)):
            self.put(self.UPDATE, "EmitterState", what, {"struct": at_("/Script/NiagaraEditor.NiagaraExt_StackInputData_Enum"), "value": {"enum": at_("/Niagara/Enums/%s.%s" % (enum, enum)), "enumName": "%s::NewEnumerator%d" % (enum, which)}})

    def put(self, script, module, what, value):
        fx_call("SetStackInputData", stackInputRef=dict(self.me, scriptName=script, moduleName=module, inputNameStack=[what]), inputData=value)

    def module(self, script, path):
        return fx_call("AddModule", moduleLocationRef=dict(self.me, scriptName=script), moduleAsset=at_("%s.%s" % (path, short(path))))["returnValue"]["moduleName"]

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
        made = fx_call("AddSetParametersModule", moduleLocationRef=dict(self.me, scriptName=script), parameters=[{"variable": named_(name, kind_), "defaultValue": value_(kind_, 0)} for name, kind_, _ in what])["returnValue"]["moduleName"]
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
            fx_call("RemoveRenderer", rendererRef=dict(self.me, rendererIndex=0))
            fx_call("AddRenderer", newRendererLocation=self.me, rendererClass=at_("/Script/Niagara.Niagara%sRendererProperties" % how))
        for key, value in list(have.items()):
            if isinstance(value, unreal.Object):
                have[key] = at_(value.get_path_name())
        # What only counts when a switch is on, or off, is refused until that is: the switches go first, and one before those.
        first = lambda key, value: 0 if key == "bAllowMegaLights" else 1 if isinstance(value, bool) else 2
        for some in ({key: value for key, value in have.items() if first(key, value) == k} for k in range(3)):
            if some:
                fx_call("SetRendererData", rendererRef=dict(self.me, rendererIndex=0), rendererData={"propertyValues": json.dumps(some)})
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
    def __init__(self, facts, path, looks):
        self.f, self.path, self.name, self.looks = facts, path, short(path), looks
        self.system = "%s.%s" % (path, self.name)
        self.cm = facts["size_m"] * 100

    def user(self, name, kind_, value, about):
        fx_call("AddUserVariables", system=at_(self.system), variablesToAdd=[dict(named_("User." + name, kind_), defaultValue=value_(kind_, value), description=about)])

    def emitter(self, name):
        return Emitter(self.system, name)

    def make(self):
        f = self.f
        for name, key, about in (("Color", "color", "What most of it is"), ("Core", "core", "Its hottest part"), ("Edge", "edge", "Its edge, and what is faint")):
            # Leaves have their colours in their picture, and are stained from white.
            self.user(name, "color", [1.0] * 4 if "Shapes" in f["pictures"] else f[key] + [1.0], about)
        self.user("Size", "float", self.cm, {"beam": "How wide, cm", "stream": "How wide, cm", "lightning": "How thick, cm: 4 is as it was drawn", "trail": "How much of the blade leaves it, 0 to 1", "aura": "How thick, cm", "flame": "How high, cm", "water": "How thick, cm", "leaves": "How long one is, cm", "petals": "How long one is, cm", "feathers": "How long one is, cm", "ash": "How long one is, cm", "snow": "How large one is, cm", "rain": "How thick a drop is, cm", "dust": "How large one is, cm"}.get(f["kind"], "How large across, cm"))
        self.user("Glow", "float", f["glow"], "How bright to look at: 1 suits any light")
        self.user("Light", "float", f["light"], "How much it lights what is near: 0 is nothing")
        getattr(self, f["kind"])()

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

    def lamp(self, name, born, where, much, many=1, life=None, flicker="1", first=None, once=None, soft=None, stands=1):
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
        e.frame(("Particles.Color", "color", "float4(%s * User.Light * %s * (%s), 1)" % (color, much, flicker)))
        # As bright as it looks, which is the same in any light.
        falls = {"bUseInverseSquaredFalloff": False, "DefaultExponent": 8.0} if soft else {"bUseInverseSquaredFalloff": True}
        e.draw("Light", RadiusScale=1.0, bAffectsTranslucency=True, bAllowMegaLights=True, bMegaLightsCastShadows=True, bOverrideInverseExposureBlend=True, InverseExposureBlend=1.0, **falls)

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
        ball.frame(("Particles.Position", "place", FX_OWNER), ("Particles.SpriteSize", "two", "float2(1, 1) * 4.4 * " + r), *(FX_COLORS + [fx_edge(round(f["seed"] * 0.618 % 1, 3)), fx_more(r, f["wild"], f["speed"], f["rings"])]))
        ball.draw("Sprite", Material=self.looks["Orb"], FacingMode="FaceCameraPosition", Alignment="Unaligned")
        if f["wisps"] > 0:
            wisps = self.emitter("Wisps").rate(4 * f["wisps"])
            wisps.born(FX_LUCK, ("Particles.Way", "three", "normalize(rand(float3(1, 1, 1)) * 2 - 1 + float3(0, 0, 0.35))"), ("Particles.Lifetime", "float", "lerp(1.3, 2.6, rand(1.0)) / %g" % max(f["speed"], 0.05)), ("Particles.Long", "float", "lerp(1.2, 2.0, rand(1.0))"))
            wisps.frame(("Particles.Position", "place", FX_OWNER + " + Particles.Way * %s * (0.8 + Particles.Long * 0.5)" % r), ("Particles.SpriteAlignment", "three", "Particles.Way"),
                        ("Particles.SpriteSize", "two", "float2(1, 1) * Particles.Long * " + r), *(FX_COLORS + [fx_edge(), fx_more("Particles.NormalizedAge", 0, 0, 0)]))
            wisps.draw("Sprite", Material=self.looks["Wisp"], FacingMode="FaceCamera", Alignment="CustomAlignment")
        self.sparks("Sparks", 130, [[("Particles.Position", "place", FX_OWNER + " + Particles.Way * " + r), ("Particles.Lifetime", "float", "lerp(0.7, 2.2, rand(1.0)) / %g" % max(f["speed"], 0.05)),
                                     ("Particles.Velocity", "three", "(Particles.Way * (0.25 + 1.5 * Particles.Other * Particles.Other) + %s * 0.9) * %s * %g" % (fx_cross("Particles.Way", FX_ANY), r, f["speed"]))]],
                    r + " * 0.016", 1.3, "float3(sin(Particles.Age * 3 + Particles.Luck * 6.28), cos(Particles.Age * 2.3 + Particles.Other * 6.28), 0.9) * %s * 0.8" % r)
        self.lamp("Lamp", [], [[("Particles.Position", "place", FX_OWNER)]], self.lit("%s * %s" % (r, r), (self.cm / 2) ** 2), flicker="1 + 0.12 * sin(Engine.Time * 9) * sin(Engine.Time * 5.3)")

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
        tufts = 3 if blaze else 0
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
                       ("Particles.DynamicMaterialParameter3", "four", "float4(Emitter.Lean * min(1, 1.4 * %s / max(length(Emitter.Lean), 0.01)) * Particles.Much, 0)" % size),
                       *(FX_COLORS + [fx_edge(), fx_more(fx_round("Engine.Time * %g * lerp(1, 1.17, Particles.Tuft) + Emitter.Begins + Particles.Tuft * (0.2 + 0.6 * Particles.Luck)" % (f["speed"] / f["film"][1])), more, round(low / high, 4), "%g * (fmod(Particles.One, 2.0) < 0.5 ? 1 : -1)" % max(min(f["wild"], 2), 0.05))]))
            card.draw("Sprite", Material=self.looks["Blaze"], FacingMode="FaceCameraPosition", Alignment="CustomAlignment", SortMode="ViewDistance", PivotInUVSpace={"x": 0.5, "y": round(1 - low / high, 4)})
        else:
            card.frame(("Particles.Position", "place", FX_OWNER), ("Particles.SpriteSize", "two", "float2(%g, %g) * %s" % (wide * more, high, size)), ("Particles.DynamicMaterialParameter3", "four", "float4(Emitter.Lean * min(1, 1.4 * %s / max(length(Emitter.Lean), 0.01)), 0)" % size),
                       *(FX_COLORS + [fx_edge(), fx_more(fx_round("Engine.Time * %g + Particles.Luck" % (f["speed"] / f["film"][1])), more, round(low / high, 4), 1 if f["fiery"] else 0)]))
            card.draw("Sprite", Material=self.looks["Flame"], FacingMode="FaceCamera", Alignment="Unaligned", PivotInUVSpace={"x": 0.5, "y": round(1 - low / high, 4)})
        if f.get("coals"):
            # On what is under it and stands in it: a decal from above, whose colour carries how far out it goes.
            round_ = "(%g * %s)" % (f["coals"], size)
            coals = self.emitter("Coals").all_at_once(1)
            coals.frame(("Particles.Position", "place", FX_OWNER + " - float3(0, 0, %g) * %s" % (f["sunk"], size)), ("Particles.DecalSize", "three", "float3(2, 2, 3.4) * %s" % round_),
                        ("Particles.Color", "color", "float4(User.Color.rgb * User.Glow, %s)" % round_))
            coals.draw("Decal", Material=self.looks["Coals"])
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
        # Over the wood: half as high it lies nearer to where the light of a fire comes from, and among logs it lit nothing.
        self.lamp("Lamp", [FX_LUCK], [[("Particles.Position", "place", FX_OWNER + " + float3(0, 0, 0.6) * " + size)]], self.lit("%s * %s" % (size, size), self.cm ** 2), soft="(0.45 * %s)" % size,
                  first=(lambda e: e.set(e.SPAWN, begins)) if beats else None, flicker=flicker)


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

    def explosion(self):
        """Once, by a clock of its own, a second of which is longer the larger it is: every place is worked out from how old it is."""
        f, size, second = self.f, "(User.Size * Engine.Owner.Scale.x)", self.f["second_s"]
        middle, clock = FX_OWNER + " + float3(0, 0, %g) * %s" % (f["over"], size), "(Particles.Age / %g)" % second
        self.user("Wind", "three", [round(x * y, 2) for x, y in zip(f["wind"], (100, -100, 100))], "The air it is in, cm a second in the world")
        # Where what is thrown is, and how fast it goes, in the size of all of it: the air slows it, and it falls.
        thrown = lambda t, slows: "(Particles.Way * Particles.Fast * (1 - exp(-%g * (%s))) / %g - float3(0, 0, %g) * (%s) * (%s))" % (slows, t, slows, f["falls"], t, t)
        goes = lambda t, slows: "(Particles.Way * Particles.Fast * exp(-%g * (%s)) - float3(0, 0, %g) * (%s))" % (slows, t, 2 * f["falls"], t)
        # What is one of so many draws its lots from its number: a piece and the smoke behind it are to have the same.
        lot = lambda k: fx_round("sin(Particles.Arm * %g + Emitter.Launch * %g) * 437.585" % (12.9898 + 7.31 * k, 78.233 + 3.7 * k))
        upward = lambda turn, up: "float3(cos(%s) * sqrt(1 - %s * %s), sin(%s) * sqrt(1 - %s * %s), %s)" % (turn, up, up, turn, up, up, up)
        if f["smoke"] > 0:
            wide, high, low = f["card"]
            cloud = self.emitter("Cloud").at_once(1).born(FX_LUCK, ("Particles.Lifetime", "float", "%g" % f["lasts_s"]))
            cloud.frame(("Particles.Position", "place", middle + " + User.Wind * Particles.Age * 0.6"), ("Particles.SpriteSize", "two", "float2(%g, %g) * %s" % (wide, high, size)), *(FX_COLORS + [fx_edge(), fx_more("Particles.NormalizedAge", f["film"][2], "0.10 * " + size, "%s * (0.20 + 0.14 * saturate(%s / 0.5))" % (size, clock))]))
            cloud.draw("Sprite", Material=self.looks["Blast"], FacingMode="FaceCamera", Alignment="Unaligned", PivotInUVSpace={"x": 0.5, "y": round(1 - low / high, 4)})
        flash = self.emitter("Flash").at_once(1).born(FX_LUCK, ("Particles.Lifetime", "float", "%g" % (0.16 * second)))
        flash.frame(("Particles.Position", "place", middle), ("Particles.SpriteSize", "two", "float2(2.2, 2.2) * " + size), ("Particles.Color", "color", "float4(User.Color.rgb, 1.1 * (1 - Particles.NormalizedAge) * (1 - Particles.NormalizedAge))"), FX_COLORS[1], fx_edge())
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
            joints, arm, slows = 14, 0.62, 1.5
            for name in ("Arms", "Pieces") if f["smoke"] > 0 else ("Pieces",):
                e, each = self.emitter(name), joints if name == "Arms" else 1
                e.set(e.SPAWN, ("Emitter.Launch", "float", fx_round("Engine.Time * 0.618")))
                e.at_once(many * each)
                e.born(FX_LUCK, ("Particles.One", "float", "fmod(float(Particles.UniqueID), %d.0)" % (many * each)))
                e.born(("Particles.Arm", "float", "floor(Particles.One / %d.0)" % each), ("Particles.Joint", "float", "fmod(Particles.One, %d.0) / %d.0" % (each, joints)))
                e.born(("Particles.Turn", "float", "(Particles.Arm * %g + %s) * 6.28318" % (5.0 / many, lot(1))), ("Particles.Up", "float", "0.12 + 0.85 * " + lot(2)), ("Particles.Fast", "float", "1.5 + 1.5 * " + lot(3)), ("Particles.Burns", "float", "0.75 + 0.6 * " + lot(4)))
                e.born(("Particles.Way", "three", upward("Particles.Turn", "Particles.Up")), ("Particles.Lifetime", "float", "(Particles.Burns%s) * %g" % (" + %g" % arm if name == "Arms" else "", second)))
                # When what is here was let go.
                e.frame(("Particles.Then", "float", "max(%s - %g * Particles.Joint, 0)" % (clock, arm)))
                e.frame(("Particles.Position", "place", "%s + %s * %s" % (middle, thrown("Particles.Then", slows), size)), ("Particles.Velocity", "three", "%s * %s / %g" % (goes("Particles.Then", slows), size, second)))
                if name == "Arms":
                    e.frame(("Particles.There", "float", "sqrt(saturate(1 - Particles.Then / Particles.Burns)) * saturate(1 - (%s - Particles.Then) / %g) * saturate((%s - %g * Particles.Joint) * 40)" % (clock, arm, clock, arm)),
                            ("Particles.Wide", "float", "%s * 2 * (0.012 + 0.085 * pow(max(%s - Particles.Then, 0), 0.7)) * (0.7 + 0.6 * Particles.Luck)" % (size, clock)))
                    # Each as long as from one to the next, or they are beads on a string.
                    e.frame(("Particles.SpriteSize", "two", "float2(Particles.Wide, Particles.Wide + length(Particles.Velocity) * %g)" % (1.9 * arm * second / joints)), ("Particles.SpriteAlignment", "three", "normalize(Particles.Velocity + float3(0, 0, 0.01))"),
                            ("Particles.Color", "color", "float4(0.55, 0.53, 0.51, %g * Particles.There)" % min(0.75 * f["smoke"], 1)), FX_COLORS[1], fx_edge(), fx_more("Particles.NormalizedAge", 0, 0, 0))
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
            e.frame(("Particles.Position", "place", "%s + float3(cos(Particles.Turn) * Particles.Out, sin(Particles.Turn) * Particles.Out, Particles.Over) * %s + float3(0, 0, 0.2) * Particles.Wide + User.Wind * Particles.Age * 0.5" % (FX_OWNER, size)),
                    ("Particles.SpriteSize", "two", "float2(1.5, 0.85) * Particles.Wide"), ("Particles.Color", "color", "float4(float3(0.6, 0.5, 0.39) * (1 + 0.25 * sin(Particles.Goes) * Particles.Ring), 0.36 * %s * exp(-1.0 * %s) * saturate((1 - Particles.NormalizedAge) * 4))" % (fx_soft(0.02, 0.12, clock), clock)), FX_COLORS[1], fx_edge(), fx_more("Particles.NormalizedAge", 0, 0, 0))
            e.draw("Sprite", Material=self.looks["Puff"], FacingMode="FaceCamera", Alignment="Unaligned")
            # And the ground is black where it went off, for as long as the cloud is there and a while after.
            s = self.emitter("Scorch").at_once(1).born(FX_LUCK, ("Particles.Lifetime", "float", "%g" % (f["lasts_s"] + 20)))
            s.frame(("Particles.Position", "place", FX_OWNER), ("Particles.DecalSize", "three", "float3(1.5, 1.5, 0.5) * " + size), ("Particles.DecalFade", "float", "saturate((Particles.Lifetime - Particles.Age) / 6) * saturate(%s / 0.12)" % clock),
                    ("Particles.Color", "color", "float4(User.Color.rgb * User.Glow * saturate(1 - %s / 2.5), 0.5 * %s)" % (clock, size)))
            s.draw("Decal", Material=self.looks["Scorch"])
        # It lights from the cloud's outside, as that grows: what goes off mostly goes off in something.
        turn = "(Particles.Stand * 2.0944 + 0.6)"
        self.lamp("Lamp", [], [[("Particles.Position", "place", "%s + (Particles.Stand > 2.5 ? float3(0, 0, 0.42) : float3(cos(%s) * 0.36, sin(%s) * 0.36, 0.13)) * %s * (0.75 + 0.45 * saturate(%s / 0.5))" % (middle, turn, turn, size, clock))]], self.lit("%s * %s" % (size, size), self.cm ** 2), soft="(0.35 * %s)" % size, stands=4,
                  flicker="2.0 * pow(saturate(1 - %s / 0.16), 2) + 0.9 * pow(saturate(1 - %s / 1.1), 2)" % (clock, clock), once="%g" % (1.1 * second))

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


FX_WEARS = {"leaves": ["Leaf"], "petals": ["Leaf"], "feathers": ["Leaf"], "ash": ["Leaf"], "snow": ["Fleck"], "rain": ["Fleck"], "dust": ["Fleck"], "splash": ["Crown", "Drop", "Ripple"], "explosion": ["Blast", "Spark", "Puff", "Scorch"], "water": ["Flow", "Drop"], "flame": ["Flame", "Smoke", "Spark", "Coals"], "orb": ["Orb", "Wisp", "Spark"], "beam": ["Beam", "Star", "Spark"], "stream": ["Stream", "Star", "Spark"], "lightning": ["Bolt", "Star", "Spark"], "ring": ["Ring", "Curtain", "Spark"], "shield": ["Shield", "Spark"], "trail": ["Trail"], "aura": ["Aura", "Wisp", "Spark"]}
FX_OWN = ("Bolts", "Signs", "Cells", "Film", "Way", "Sides", "Shapes")  # pictures of one effect alone; the rest are the same for all
FX_VERSION = "14"  # raised when what a system is made of changes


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
    kind_, shared = facts["kind"], {}
    pictures = dict((called, fx_picture(file, called in FX_OWN)) for called, file in facts["pictures"].items())
    looks_ = {}
    wears = ["Blaze" if look == "Flame" and "Way" in pictures else look for look in FX_WEARS[kind_]]
    for look in wears:
        reads = dict((called, pictures.get(called)) for called in FX_LOOKS[look][1])
        looks_[look] = fx_look(look, reads)
        own = [called for called in reads if called in FX_OWN]
        if own or look == "Aura":
            looks_[look] = fx_instance(facts, look, looks_[look], dict((called, pictures[called]) for called in own))
    if kind_ == "aura":
        say("notes", "the flame of %s on the body itself is %s: set it as the Overlay Material of the skeletal mesh component, and attach NS_%s to that component for the wisps and sparks" % (facts["effect"], short(package(looks_["Aura"])), facts["effect"]))
    why = fx_ready()
    if why:
        say("notes", "NS_%s was not made, only its materials (%s): %s" % (facts["effect"], ", ".join(sorted("M_FX_" + look for look in wears)), why))
        return None
    path = "%s/NS_%s" % (into, facts["effect"])
    said = hashlib.md5(json.dumps([FX_VERSION, dict((k, v) for k, v in facts.items() if k != "pictures"), sorted(package(m) + tag(m, "RelayBorn") for m in looks_.values())], sort_keys=True).encode()).hexdigest()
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
        for one in fx_call("GetSystemSummary", system=at_(system))["returnValue"]["emitters"]:
            fx_call("RemoveEmitter", emitterRef={"system": at_(system), "emitterName": one["emitterName"]})
        fresh = False
    else:
        fx_call("CreateNiagaraSystem", assetName=short(path), assetPath=into, templateSystem=at_("/Niagara/DefaultAssets/DefaultSystem.DefaultSystem"))
        for one in fx_call("GetSystemSummary", system=at_(system))["returnValue"]["emitters"]:
            fx_call("RemoveEmitter", emitterRef={"system": at_(system), "emitterName": one["emitterName"]})
        fresh = True
    try:
        Effect(facts, path, looks_).make()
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
    tag(made, "RelayDrawn", fx_digest(system))
    touch(made)
    say("new" if fresh else "renewed", short(path))
    if facts.get("on"):
        say("notes", "%s goes on %s in the recipe: attach a Niagara component with it to that socket or bone" % (short(path), " and ".join(facts["on"])))
    if facts.get("lights_cd"):
        fx_shadows()
    checked[short(path)] = {"emitters": [one["emitterName"] for one in fx_call("GetSystemSummary", system=at_(system))["returnValue"]["emitters"]], "user": [one["name"] for one in fx_call("GetUserVariables", system=at_(system))["returnValue"]["userVariables"]]}
    return None


def fx_shadows():
    """A light of a particle casts a shadow by MegaLights alone, and those want ray tracing: said once where the project has them not."""
    has = unreal.SystemLibrary.get_console_variable_int_value
    said = "what stands round an effect here gets no shadow from its light: that takes MegaLights and Support Hardware Ray Tracing, both in Project Settings, Engine, Rendering. The effect itself is set for it"
    if not (has("r.MegaLights.EnableForProject") and has("r.RayTracing")) and said not in answer["notes"]:
        say("notes", said)


def fx_instance(facts, look, parent, pictures):
    """The look with an effect's own pictures, or an aura's own colours."""
    path = "%s/MI_FX_%s" % (into, facts["effect"])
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
            Emitter(system, "Spare")
            fx_call("RemoveEmitter", emitterRef={"system": at_(system), "emitterName": "Spare"})
            unreal.AutomationUtilsBlueprintLibrary.finish_all_asset_compilation()
            tag(load(path), "RelayDrawn", fx_digest(system))
            unreal.EditorAssetLibrary.save_asset(path, False)
            unreal.EditorLoadingAndSavingUtils.reload_packages([unreal.load_package(path)])
            if not lost and fx_runs(path):
                break
        else:
            say("wrong", "%s: the engine %s, and says no more than that. Bring it again, with all: true" % (short(path), "left out what its %s set%s" % (" and ".join(lost), "s" if len(lost) == 1 else "") if lost else "does not start it"))

"""people.py: what pairs.py joins when it makes people (and beasts, robots, crowds): one function a feature, words and ranges as the guide (told/) gives them.
A feature gets the dice and what stands so far (Made) and puts its lines in; it says False where it cannot be on that body by the guide's own word.
Each list is a word of a feature, so a pair is two functions. A new feature: write one more function with @people(..), nothing else."""
from pairs import Feature, call

FEATURES, BODIES = [], []
def people(on="man", needs=(), share=1):
    """on: the bodies it goes on (words of Made.is_, any of them); needs: every one of these as well."""
    def take(f): FEATURES.append(Feature(f.__name__, f, set(on.split()), set(needs.split() if needs else ()), share)); return f
    return take
def body(share=1):
    def take(f): BODIES.append(Feature(f.__name__, f, set(), set(), share)); return f
    return take

COLOURS = ["#8a5a30", "#2f3a44", "#d9d4ca", "#5a3a2a", "#1c1c20", "#c98f6d", "#7a1f1f", "#4b5140"]
FACES = ["old, very gaunt, broken nose", "young, round, snub nose", "square jaw, heavy brow", "delicate, high cheekbones", "african, full lips", "east asian, soft", "big nose, hooked nose, tired"]
KINDS = {"human": None, "child": None, "elf": None, "dwarf": None, "goblin": None, "orc": None, "ogre": None, "troll": None, "giant": None, "toon": None}
FABRICS = "cotton linen wool silk satin denim twill knit jersey velvet felt tweed gauze chiffon taffeta canvas burlap suede leather".split()
LIKES = {"cotton": "cloth", "linen": "linen", "wool": "wool", "silk": "silk", "satin": "silk", "denim": "denim", "leather": "leather", "suede": "leather", "canvas": "canvas", "velvet": "velvet", "knit": "wool"}
STYLES = "sneak limp tired heavy proud scared drunk old elegant wounded cocky wary angry happy sad pushing wading balancing".split()
STANCES = "relaxed attention fists hips crossed crouch".split()
def cloth_paint(d, fabric): return call("tex.like", LIKES.get(fabric, "cloth"), color=d.one(COLOURS), **d.some(.3, wear=d.num(0, 1), dirt=d.num(0, 1)))

# ---- bodies
def tris(d): return d.one([4000, 6000, 9000, 14000])
@body(5)
def human(d, m):
    kind = d.one(list(KINDS)) if d.may(.5) else "human"
    m.is_ |= {"man", "two", "head", "hands", "legs", "trunk", kind, "skinned", "plain" if kind == "human" else "odd"}
    a = d.some(.3, masc=d.num(0, 1), muscle=d.num(0, 1), weight=d.num(0, 1.6), age=d.whole(8, 90), shoulders=d.num(.85, 1.2), hips=d.num(.85, 1.2), arms=d.num(.9, 1.12), legs=d.num(.9, 1.12),
               head=d.num(.9, 1.3), hands=d.num(.9, 1.3), feet=d.num(.9, 1.3), neck=d.num(.85, 1.2), seed=d.whole(1, 99), face=d.one(FACES))
    if kind == "child": a.pop("age", None)
    if kind == "human" and d.may(.3): a["height"] = d.num(1.45, 2.05)
    m.say(0, call("f.human", *([kind] if kind != "human" else []), tris=tris(d), **a)); m.paint_body = call("tex.body", d.raw("f"), **d.some(.3, skin=d.one(["#c98f6d", "#5a3a28", "#e8c4a8", "#7a9a5a"]), hair="#3a2a20", eyes="#5d6b3f"))
@body(1)
def human_without(d, m):
    w = d.one([["face"], ["head"], ["head", "arms"], "legs", ["arms"]])
    m.is_ |= {"man", "two", "partly", "skinned", "trunk"} | ({"head"} if "head" not in w else set()) | ({"hands"} if "arms" not in w else set()) | ({"legs"} if w != "legs" else set())
    m.say(0, call("f.human", tris=tris(d), without=w, **d.some(.3, masc=d.num(0, 1), muscle=d.num(0, 1), height=d.num(1.5, 2))))
    m.paint_body = "tex.body(f)"
@body(1)
def first_person(d, m):
    m.is_ |= {"arms_only", "hands", "skinned"}; m.say(0, call("f.human", without="body", tris=tris(d))); m.paint_body = "tex.body(f)"
@body(.7)
def skeleton_of_bones(d, m):
    m.is_ |= {"man", "two", "bony", "head", "hands", "legs", "trunk"}
    m.say(0, "f.human(tris=6000)"); m.say(1, call("f.bones", "Bone", tris=36000, **d.some(.4, jaw=.1, head=d.num(.9, 1.2)))); m.paint["Bone"] = call("tex.like", "bone", dirt=d.num(0, 1))
BEASTS = "wolf dog cat lion horse deer boar bear rat dragon cow ox sheep ram goat pig rabbit fox elephant camel bactrian crocodile turtle frog ape raptor wyvern".split()
@body(3)
def beast(d, m):
    k = d.one(BEASTS); m.is_ |= {"beast", "head", "skinned", k} | (set() if k in ("dragon", "wyvern", "raptor", "crocodile", "turtle", "frog", "elephant") else {"furred"}) | ({"four"} if k not in ("raptor", "wyvern", "frog", "turtle", "crocodile") else {"low"}) | ({"winged"} if k in ("dragon", "wyvern") else set())
    m.say(0, call("f.beast", k, tris=d.one([12000, 20000, 36000]), **d.some(.25, bulk=d.num(0, 1), muscle=d.num(0, 1), age=d.num(0, 1), legs=d.num(.85, 1.2), neck=d.num(.85, 1.2), head=d.num(.85, 1.3), ears=d.num(.5, 1.5), tail=d.num(.5, 1.4),
        claws=d.num(0, 1.4), fur=d.num(0, 1.5), horns=d.num(0, 1.3), hair="solid", seed=d.whole(1, 99)))); m.paint_body = "tex.body(f)"
@body(1)
def bird(d, m):
    m.is_ |= {"bird"}; m.say(0, call("f.bird", d.one("sparrow pigeon crow gull parrot hawk eagle owl chicken duck goose swan heron ostrich".split()), tris=d.one([12000, 30000]), **d.some(.2, bulk=d.num(0, 1), neck=d.num(.8, 1.2), beak=d.num(.7, 1.4), crest=d.num(0, 1), puff=d.num(0, 1), tail=d.num(.7, 1.3))))
    m.paint_body = "tex.body(f)"
@body(.6)
def fish(d, m):
    m.is_ |= {"fish"}; m.say(0, call("f.fish", d.one("trout perch koi tuna eel shark dolphin orca whale ray manta octopus jellyfish".split()), size=512, **d.some(.2, bulk=d.num(.6, 1.6), head=d.num(.7, 1.4), fins=d.num(.4, 2), tail=d.num(.5, 2))))
@body(.8)
def serpent(d, m):
    m.is_ |= {"serpent"}; m.say(0, call("f.serpent", d.one("snake python viper rattler cobra worm sandworm tentacle slime".split()), **d.some(.2, seed=d.whole(1, 9)))); m.paint_body = "tex.body(f)"
@body(.8)
def insect(d, m):
    m.is_ |= {"insect"}; k = d.one("ant beetle bee wasp fly moth butterfly dragonfly mantis locust spider tarantula scorpion crab".split()); m.is_.add(k)
    m.say(0, call("f.insect", k, size=512, **d.some(.2, long=d.one([.05, .5, 2.4]), pattern=d.one("plain bands stripes spots saddle".split()), legs=d.num(.8, 1.3), hair=d.num(0, 1), horn=d.num(0, 1), seed=d.whole(1, 9))))
@body(.8)
def robot(d, m):
    k = d.one(["drone", "spider", "humanoid", "mech"]); m.is_ |= {"robot", "robot_" + k} | ({"two", "hands", "legs", "head", "trunk"} if k == "humanoid" else set())
    m.say(0, call("f.robot", k, tris=32000, size=1024, **d.some(.2, paint=d.one("olive sand white navy red".split()), glow="cyan", number="A7", wear=d.num(0, 1), seed=d.whole(1, 9))))
@body(1.2)
def bought(d, m):
    """A body out of a file: one of our own, exported before, as a stranger's."""
    k = d.one(["man", "man_plain", "wolf"]); m.files.add(k); two = k != "wolf"
    m.is_ |= {"file", "head"} | ({"man_file", "two", "hands", "legs", "trunk"} if two else {"four_file"})
    m.say(0, call("f.base", "in/" + k + ".glb", **d.some(.2, clips=False, scale=d.num(.8, 1.3))))
@body(.7)
def capped(d, m):
    m.is_ |= {"two", "hands", "legs", "trunk", "head", "own_body"}
    m.say(0, "f.skeleton(\"biped\", height=1.8, fingers=False)")
    m.say(0, "for a, b, r, r2 in [(\"pelvis\", \"spine_02\", .13, .125), (\"spine_02\", \"spine_04\", .125, .14), (\"spine_04\", \"spine_05\", .14, .14), (\"neck_01\", \"head\", .06, .055)]:\n    f.cap(a, b, r, r2, melt=.05)")
    m.say(0, "f.egg(\"head+0,-.01,.1\", (.08, .1, .12), melt=.03)")
    m.say(0, "for a, b, r, r2 in [(\"clavicle_l\", \"upperarm_l\", .06, .06), (\"upperarm_l\", \"lowerarm_l\", .05, .04), (\"lowerarm_l\", \"hand_l\", .042, .03), (\"thigh_l\", \"calf_l\", .085, .055), (\"calf_l\", \"foot_l\", .055, .036), (\"foot_l+0,.02,-.05\", \"ball_l+0,-.05,.01\", .035, .028)]:\n    f.cap(a, b, r, r2, both=True, melt=.03)")
    m.say(0, "f.egg(\"hand_l+.04,0,-.04\", (.025, .045, .06), rot=(0, -45, 0), both=True)"); m.say(3, "f.grow(tris=9000)"); m.paint["Skin"] = "tex.like(\"leather\")"

# ---- on a body: what grows on it
@people("man beast", needs="skinned")
def maw(d, m): m.say(5, call("f.maw", d.one(["spine_03:.35@0", "spine_02:.5@180"]), **d.some(.3, teeth=d.whole(8, 30), bend=d.whole(0, 48), missing=d.num(0, .4), rows=d.whole(1, 3), turn=90)))
@people("man beast", needs="skinned")
def eye(d, m): m.say(5, call("f.eye", d.one(["spine_03:.9@70", "spine_02:.5@20"]), size=d.num(.03, .07), **d.some(.3, open=d.num(.3, 1), both=True, turn=d.whole(0, 90))))
@people("man beast", needs="head skinned")
def horn(d, m): m.say(5, call("f.horn", *d.one([("temples", "horn"), ("crown", "spike"), ("brow", "horn"), ("spine_05:.4@180", "spike"), ("spine_03:.4@180", "thorn")]), **d.some(.3, long=d.num(.05, .3), bend=d.whole(0, 200), turn=d.whole(0, 180), lean=d.whole(0, 40), uneven=d.num(0, .5))))
@people("man beast", needs="skinned")
def crust(d, m): m.say(5, call("f.crust", d.one([["shoulders"], ["shoulders", "forearms"], ["back"], ["brow"]]) if "man" in m.is_ else d.one(["back", "shoulders"]), d.one(["plates", "scutes", "knobs"]), **d.some(.3, much=d.num(.2, 1), spikes=d.num(0, .6), seed=d.whole(1, 9))))
@people("human child elf dwarf goblin orc ogre troll giant toon")
def fat(d, m): m.say(4, call("f.fat", d.one(["belly", "all", "chins", "seat", "back", ["arms", "thighs"]]), much=d.num(.3, 2), **d.some(.3, sag=d.num(0, 1), folds=d.whole(1, 5))))
@people("man", needs="trunk legs")
def tail_of_flesh(d, m): m.say(5, "f.row(\"tail\", [\"pelvis+0,.1,0\", \"pelvis+0,.4,-.2\", \"pelvis+0,.8,-.3\"], bones=%d, r=(.05, .01), melt=.04)" % d.whole(4, 10)); m.is_.add("rowed")
@people("man beast", needs="skinned")
def tentacles(d, m): m.say(6, "for i in range(%d):\n    f.serpent(\"tentacle\", name=\"arm_%%d\" %% i, parent=\"spine_03\", path=[\"spine_03:.5@%%d\" %% (150 + 30 * i), (.4 * i - .4, .5, 1.6), (.8 * i - .8, .7, 2)], tris=3000)" % d.whole(1, 3)); m.post.append("f.clip(\"Sway\", loop=True).serpent(\"sway\", row=\"arm_0\")")

# ---- skin
@people("man beast", needs="skinned")
def skin_marks(d, m): m.say(10, call("f.skin", d.one(["scar", "cut", "stitches", "warts", "freckles", "veins", "bruises", "boils", "moles"]), at=d.one(["face", "back", "belly", "spine_03:.5@30", "flanks"]), **d.some(.3, much=d.num(.2, 1), seed=d.whole(1, 9))))
@people("man beast bony file", share=1.4)
def stain(d, m): m.say(48, call("f.stain", *d.one([("blood",), ("mud",), ("wet",), ("sweat",), ("grime",), ("dust",), ("snow",), ("frost",)]), **d.some(.4, at=d.one(["all", "feet", ["face", "chest"], "hands"]), much=d.num(.2, 1), dry=d.num(0, 1), size=d.num(.5, 3))))
@people("man", needs="skinned trunk")
def ink(d, m): m.say(10, call("f.ink", *([d.one("sun moon star eye skull serpent wings flames tree cross".split())]), at=d.one(["back", "spine_05:.4@25", "upperarm_l:.5@90"]), **d.some(.3, size=d.num(.05, .25), kind=d.one(["brand", "paint", "tattoo"]), glow=d.num(0, 3), worn=d.num(0, 1))))
@people("man", needs="trunk")
def bandage(d, m): m.say(47, call("f.bandage", at=d.one(["head", "chest", "forearm_l", "knees", "all", "wrists", "eyes"]), **d.some(.3, much=d.num(.3, 1.4), loose=d.num(0, 1)))); m.paint["Bandage"] = "tex.like(\"linen\", dirt=.6)"

# ---- head
CUTS = "buzz crop short tousled swept slick curly afro bob shoulder ringlets long wavy wet bun ponytail pigtails braid braids dreads cornrows mohawk".split()
@people("man man_file", needs="head", share=2)
def hair(d, m):
    if d.may(.15): m.say(15, call("f.hair", d.one("crop short swept curly bob long bun ponytail mohawk".split()), d.one(["#4a3020", "ginger"]), solid=True)); return
    cut = d.one(CUTS); m.say(15, call("f.hair", cut, d.one(["#4a3020", "platinum", "teal", "salt and pepper", "ginger"]), **d.some(.2, length=d.num(.05, .6), beard=d.num(.2, 1), thick=d.num(.4, 2), part=d.num(-1, 1), wet=d.num(0, 1), **({"swing": d.num(0, 2)} if cut in ("long", "wavy", "ponytail", "pigtails", "braid", "braids", "shoulder", "ringlets", "dreads") else {}), wind=(4, 0, 0), float=True, gray=d.num(0, 1), glow=("#40e0ff", .3))))
@people("human elf dwarf orc giant troll ogre goblin", needs="head")
def beard(d, m): m.say(16, call("f.groom", d.one(["beard", "moustache", "goatee", "stubble"]), d.one(["brown", "grey", "red"]), **d.some(.2, length=d.num(.02, .3), curl=d.num(0, 1))))
@people("man man_file bony capped own_body robot_humanoid", needs="head", share=1.5)
def hat(d, m):
    k = d.one("toque fez top brimmed witch beret beanie cap boater crown circlet kerchief".split()); m.say(14, call("f.hat", k, "Felt" if k not in ("crown", "circlet") else "Gold", **d.some(.25, tilt=d.whole(-12, 12), lean=d.whole(-12, 12), trim="Trim", fine=d.num(.4, 1.5))))
    m.paint["Gold" if k in ("crown", "circlet") else "Felt"] = "tex.like(\"%s\")" % ("gold" if k in ("crown", "circlet") else "felt")
@people("man man_file bony own_body", needs="head", share=1.5)
def helmet(d, m): m.say(41, call("f.helmet", d.one("armet bascinet sallet barbute great combat".split()), "Plate", **d.some(.25, open=d.whole(0, 60), trim="Gold", rivets=d.whole(0, 9), roped=.35, border=.01))); m.paint["Plate"] = "tex.like(\"steel\")"
@people("man", needs="head skinned")
def eyes(d, m): m.say(17, call("f.eyes", **d.some(.3, close=True))); m.is_.add("eyed")
@people("man", needs="head skinned")
def face_shape(d, m): m.say(17, call("f.face", d.one("blink smile frown jaw_open pucker brow_up squint sneer".split())))
@people("two beast own_body")
def twist(d, m): m.say(18, call("f.twist", **d.some(.4, count=d.whole(1, 3), bend=False, fingers=True)))

# ---- clothes
@people("man man_file own_body bony", needs="hands legs trunk", share=1.5)
def tight_wear(d, m):
    n = d.one(["Suit", "Mail", "Wool"]); m.say(20, call("f.wear", n, d.one([["spine", "clavicle", "upperarm"], ["spine", "pelvis", "clavicle", "upperarm", "lowerarm", "thigh", "calf"], ["pelvis", "thigh"]]), **d.some(.3, out=d.num(.002, .015), folds=d.num(0, 2), soft=d.whole(0, 4))))
    m.paint[n] = "tex.suit(f)" if n == "Suit" and "skinned" in m.is_ else "tex.like(\"mail\")" if n == "Mail" else "tex.like(\"wool\")"
@people("man man_file own_body bony robot_humanoid", needs="legs", share=1.5)
def shoes(d, m): m.say(d.one([25, 25, 25, 33]), call("f.shoes", d.one("ankle riding combat shoe turnshoe sandal pump bootie dress_boot thigh_boot wedge heeled_sandal".split()), "Boot", **d.some(.15, heel=d.num(.01, .09), slouch=d.num(0, 1), toe=d.one(["round", "almond", "pointed", "square"]), straps=d.whole(0, 5), high=d.num(.1, 1.2), fine=.5))); m.paint["Boot"] = "tex.like(\"leather\", color=\"#3b2618\")"
@people("man man_file own_body bony robot_humanoid", needs="hands")
def gloves(d, m): m.say(42, call("f.gloves", d.one("fitted fingerless work gauntlet mitten".split()), "Glove", **d.some(.2, cuff=d.num(.02, .14), flare=d.num(0, .04), fingers=d.num(.3, 1)))); m.paint["Glove"] = "tex.like(\"leather\")"
def garment(d, m, stage, kinds, more={}):
    kind = d.one(kinds); fabric = d.one(FABRICS); name = kind.split()[-1].title() if " " not in kind else "Uniform"
    a = d.some(.2, sleeve=d.num(.2, 1), leg=d.num(.3, 1), fit=d.one("tight slim loose baggy regular".split()), torn=d.num(.1, 1), folds=d.num(0, 2), wet=d.num(0, 1), seed=d.whole(1, 9), **more)
    if kind in ("jacket", "coat", "robe", "habit", "greatcoat", "shirt") and d.may(.25): a["hood"] = d.one(["up", "down"])
    if " " in kind: a = {}; fabric = None
    v = "c%d" % len(m.lines); m.say(stage, "%s = %s" % (v, call("cloth.wear", kind, on=d.raw("f"), tris=d.one([3000, 6000, 14000]), **({"fabric": fabric} if fabric else {}), **a)))
    m.say(stage, call("f.add", d.raw(v), name, **d.some(.25, swing=d.one([True, False, d.num(0, 2)]), hide=False)))
    if d.may(.2) and " " not in kind: m.say(stage, d.one(["f.add(%s.buttons(), \"Horn\")", "f.add(%s.belt(), \"Belt\")\nf.add(%s.buckle(), \"Brass\")"]).replace("%s", v)); m.paint["Horn"] = "tex.like(\"bone\")"; m.paint["Belt"] = "tex.like(\"leather\")"; m.paint["Brass"] = "tex.like(\"brass\")"
    if fabric: m.paint[name] = cloth_paint(d, fabric)
CLOTHED = "man man_file own_body bony robot_humanoid"
@people(CLOTHED, needs="trunk", share=2)
def upper(d, m): garment(d, m, 29, "shirt tshirt vest bodice tunic".split(), {"pockets": "chest"})
@people(CLOTHED, needs="legs", share=2)
def lower(d, m): garment(d, m, 30, "trousers shorts skirt kilt breeches".split())
@people(CLOTHED, needs="trunk legs", share=2)
def outer(d, m): garment(d, m, 35, ["jacket", "coat", "dress", "gown", "robe", "habit", "cassock", "surcoat", "nightshirt", "greatcoat", "waistcoat", "apron", "shawl", "cowl", "officer's coat", "naval officer's coat", "soldier's coat"])
@people(CLOTHED, needs="trunk head", share=1.5)
def hung(d, m):
    f = d.one(FABRICS); w = d.one([call("cloth.cape", h=d.num(.6, 1.35), on=d.raw("f"), fabric=f, **d.some(.3, flare=d.num(0, 6), rumple=d.num(0, 2))), call("cloth.tabard", d.num(.5, .9), on=d.raw("f"), fabric=f), call("cloth.scarf", on=d.raw("f"), fabric=f),
        call("cloth.hang", d.num(.3, .7), along=["pelvis:.1@-46", "pelvis:.1@0", "pelvis:.1@46"], on=d.raw("f"), fabric=f)] + ([call("cloth.veil", d.num(.4, .9), on=d.raw("f"), fabric="gauze")] if "head" in m.is_ else []))
    m.say(45, call("f.add", d.raw(w), "Hung", **d.some(.6, swing=d.one([True, True, d.num(0, 2)])))); m.paint["Hung"] = cloth_paint(d, f)

# ---- armour and what is carried
@people("man man_file own_body bony", needs="hands legs trunk", share=2)
def armour(d, m):
    p = d.one(["full", "torso", "arms", "legs", "light", ["pauldron", "gorget"], ["cuisse_l", "greave_l"], ["gauntlet", "couter"], ["mask"], ["breastplate", "faulds", "tasset"]])
    m.say(40, call("f.armor", p, "Plate", **d.some(.2, trim="Gold", straps=False, out=d.num(.006, .02), rivets=d.whole(0, 4), flutes=d.whole(0, 7), keel=d.num(0, .015), under=False))); m.paint["Plate"] = d.one(["tex.like(\"steel\")", "tex.like(\"steel\").add(tex.engrave(family=\"lily\"))"]); m.paint["Gold"] = "tex.like(\"gold\")"
@people("man", needs="hands legs trunk head")
def tailored(d, m): m.say(36, d.one(["f.cord(\"Gold\", f.seams(\"waist\"))", "f.panel(\"Bodice\", \"White\", [\"spine_04@0!\", \"spine_03:.5@50\", \"spine_01@52\", \"pelvis:-.9@0!\", \"spine_01@-52\", \"spine_03:.5@-50\"], trim=\"Gold\", layers=2)", "f.strap([\"spine_05@50\", \"spine_01@-50\"], \"Leather\")"])); m.paint["Gold"] = "tex.like(\"gold\")"
WEAPONS = {"axe": "hatchet bearded francisca broad double felling", "mace": "flanged morningstar ball club", "hammer": "war maul lucerne mallet", "spear": "leaf winged pike javelin trident", "halberd": "halberd poleaxe glaive partisan bill",
    "dagger": "rondel stiletto parrying kris bowie karambit", "bow": "longbow flatbow recurve horse", "crossbow": "hunting heavy hand", "staff": "gnarled crook orb crystal crescent quarter", "sword": "arming longsword greatsword falchion sabre rapier dagger seax",
    "gun": "pistol revolver rifle shotgun smg sniper flintlock scifi western pump"}
@people("man man_file bony own_body robot_humanoid arms_only", needs="hands", share=3)
def weapon(d, m):
    k = d.one(list(WEAPONS)); w = call("forge." + k, d.one(WEAPONS[k].split())); m.say(50, "held = " + w); m.say(50, call("forge.hold", d.raw("f"), d.raw("held"), **d.some(.15, hand="left", both=False)))
    if k != "sword": m.more.append(call("forge.paint", d.raw("held")))
    m.is_ |= {"armed", "armed_" + k}
@people("man man_file bony", needs="hands")
def shield(d, m): m.say(51, "guard = " + call("forge.shield", d.one("round heater kite tower buckler".split()))); m.say(51, "forge.hold(f, guard)"); m.more.append("forge.paint(guard)")
@people("man man_file bony", needs="trunk legs")
def at_belt(d, m): m.say(46, d.one(["f.add(forge.scabbard(forge.sword(\"arming\")), at=\"pelvis@95\")", "f.add(forge.pouch(), at=\"pelvis@60\")", "f.add(forge.flask(), at=\"pelvis@-70\")", "f.add(forge.quiver(tilt=-30), at=\"spine_05:.4@180\")", "f.add(solid.box((.08, .03, .12)), \"Brass\", at=\"pelvis@80\", swing=True, bones=1)"]))
@people("two man bony beast file", needs="", share=1)
def chain(d, m):
    m.first.append("orb = Asset(\"SM_Orb\")\norb.add(solid.ball(.05), \"Steel\")\norb.done()")
    if "two" in m.is_: t = d.one(["f.chain(\"hand_r\", holds=orb, strands=3, long=.5)", "f.necklace(holds=orb, long=.6, at=\"neck_01\")", "f.chain(\"pelvis+.12,0,0\", to=\"thigh_l\", long=.4, link=.026)", "f.chain(\"hand_l\", holds=orb, long=.4, rope=.008)"])
    else: t = "f.necklace(holds=orb, at=\"neck_01\")" if d.may() else "f.chain(\"head\", holds=orb, long=.3)"
    if d.may(): m.say(55, t)
    else: m.post.insert(0, t)
@people("two four robot beast", share=.7)
def flag(d, m): m.say(52, call("f.flag", "Silk", at=(0, .3, 2.6), size=(.9, .6), on=d.one(["root", "pelvis", "spine_03" if "robot" not in m.is_ or "two" in m.is_ else "root"]), clip=d.one(["", "Wave"]), **d.some(.3, shape=d.one(["pennant", "swallowtail"]), hang="top", wind=d.num(.3, 3)))); m.paint["Silk"] = "tex.like(\"silk\")"
@people("four", share=2.5)
def saddle(d, m): m.say(40, call("f.saddle", d.one(["riding", "war", "pack"]), **d.some(.25, stirrups=False, bags=False, trim="Brass"))); m.paint["Leather"] = "tex.like(\"leather\")"; m.paint["Blanket"] = "tex.like(\"wool\")"
@people("furred")
def groomed(d, m): m.say(15, call("f.groom", d.one(["fur", "mane"]), d.one(["#6b5a48", "white"]), **d.some(.3, length=d.num(.01, .08), wet=d.num(0, 1), clump=d.num(0, 1))))
@people("beast bird insect serpent robot fish", share=1.5)
def carried(d, m):
    where = "head" if "robot" not in m.is_ else d.one(["root", "hull" if "robot_drone" in m.is_ or "robot_spider" in m.is_ else "pelvis"])
    where = {"serpent": "head"}.get(next(iter(m.is_ & {"serpent"}), ""), where) if "bird" not in m.is_ else "head"
    m.say(46, call("f.add", d.raw(d.one(["solid.box((.1, .1, .05), at=(0, 0, .1))", "solid.ball(.04, at=(0, 0, .1))", "solid.box((.06, .06, .2))"])), *(["Brass"] if True else []), at=where, **d.some(.3, swing=True)) if d.may(.8) else "f.add(solid.box((.1, .1, .05)), \"Brass\", at=(0, 0, 1), bone=\"%s\")" % where); m.paint["Brass"] = "tex.like(\"brass\")"
@people("two man beast own_body bony")
def own_wear(d, m): m.say(37, "f.add(solid.cyl(r=.02, h=.3), \"Oak\", at=\"%s\", bend=%s)" % (d.one(["spine_04:.5@0", "thigh_l:.4@90", "spine_02:.5@180"]), d.one(["True", "False"]))); m.paint["Oak"] = "tex.like(\"oak\")"

# ---- moving
def clip(d, m, name, does, loop=None, start=None):
    m.post.append("f.clip(\"%s\"%s)%s" % (name, ", loop=True" if loop else "", does)); m.clips.append(name); m.is_ |= {"walking"} if name == "Walk" else set()
@people("two four man bony own_body man_file four_file beast", needs="", share=2)
def walk(d, m): clip(d, m, "Walk", "." + call("walk", d.num(.5, 5), **d.some(.25, style=d.one(STYLES), **d.one([{"turn": d.whole(-90, 90)}, {"slope": d.whole(-25, 25)}, {"way": d.one(["left", "back", "right"])}]), kg=d.whole(5, 60))) if "two" in m.is_ else "." + call("walk", d.num(.5, 6), **d.some(.2, **d.one([{"slope": d.whole(-15, 15)}, {"turn": d.whole(-60, 60)}]))), True)
@people("two beast man_file four_file", share=1.5)
def idle(d, m): clip(d, m, "Rest", "." + call("idle", d.whole(2, 5), **(d.some(.4, stance=d.one(STANCES), style=d.one(STYLES[:15])) if "two" in m.is_ else {})), True)
@people("man man_file bony own_body robot_humanoid", needs="hands legs trunk", share=2)
def strike(d, m): clip(d, m, "Hit", "".join("." + call("strike", d.one("slash backhand overhead thrust rising jab punch hook uppercut kick roundhouse knee bash".split()), **d.some(.2, power=d.num(.4, 1.8), hand="hand_l")) for _ in range(d.whole(1, 3))))
@people("four beast")
def beast_act(d, m): clip(d, m, "Act", "." + d.one(["strike(\"bite\")", "strike(\"claw\")", "strike(\"pounce\")", "gesture(\"roar\")", "gesture(\"sit\")", "gesture(\"lie\")", "gesture(\"shake_off\")", "hurt(\"left\")", "fall(\"side\")", "gesture(\"sniff\")", "look(way=60)"]))
@people("two", needs="legs hands trunk", share=2)
def act(d, m): clip(d, m, "Act", "." + d.one(["jump(high=.5, far=1.5)", "hurt(\"left\")", "hurt(\"front\", power=1.8)", "fall(\"back\")", "fall(\"knees\")", "dodge(\"roll\")", "dodge(\"hop\", way=\"left\")", "block(\"high\")", "gesture(\"wave\")", "gesture(\"salute\")", "gesture(\"clap\")", "gesture(\"pray\")", "gesture(\"lift\")", "gesture(\"throw\")", "go(\"kneel\").go(\"stand\")", "go(\"sit\")", "go(\"lie\")", "go(\"crawl\")", "turn(120)"]))
@people("two", needs="legs hands trunk")
def travel(d, m): clip(d, m, "Way", "." + d.one(["stairs(4)", "stairs(4, down=True)", "climb(\"ladder\", rungs=6)", "climb(\"mantle\", high=2.2)", "climb(\"vault\")", "climb(\"hang\")", "climb(\"rope\")", "climb(\"cliff\")", "swim(\"crawl\")", "swim(\"tread\", seconds=2)", "swim(\"dive\")", "fly(\"hover\", seconds=2)", "fly(\"skydive\", seconds=2)", "fly(\"take_off\")"]), None)
@people("two man bony file four own_body beast")
def ragdoll(d, m): clip(d, m, "Fall", (".walk(1.2)" if d.may() else ".idle(1.5)") + "." + call("ragdoll", start=.4, push=(d.num(-1, 1), d.num(-3, 3), .3), **d.some(.3, back=.7, at="spine_03", strong=d.num(.5, 5), fade=d.num(.2, 1.5))))
@people("man", needs="head hands skinned trunk")
def talk(d, m):
    if "eyed" not in m.is_: m.say(17, "f.eyes()"); m.is_.add("eyed")
    clip(d, m, "Talk", "." + d.one(["say(\"Hold the gate!\")", "idle(3).express(\"joy\")", "idle(3).express(\"rage\").blink()", "idle(3).say(\"Who goes there?\", start=.4).express(\"fear\", start=.2, end=2)", "hears(\"Hold the gate!\", at=(0, -1.2, 1.6))"]))
@people("man bony file own_body robot_humanoid arms_only", needs="hands", share=2)
def move_set(d, m): m.post.append(call("f.moves", name="Set_", only=d.pick(["go", "turn", "crouch", "jump", "dodge", "hurt", "dead", "fight", "climb", "swim"], 1), **d.some(.2, style=d.one(STYLES[:15]), root=True, crouch=d.num(.2, .5), walk=d.num(1, 2))) if "arms_only" not in m.is_ else "f.moves()")
@people("man bony own_body", needs="hands legs trunk")
def locomotion(d, m): m.post.append(call("f.locomotion", name="Go_", ways=d.one([1, 4]), **d.some(.3, style=d.one(STYLES[:15]), stance=d.one(["sword", "carry", "two_handed", "bow", "shield"]), run=d.raw("None"), root=True)))
@people("man file bony", needs="hands armed")
def wield(d, m): clip(d, m, "Wield", d.one([".walk(1.4)", ".idle(2)", ""]) + "." + call("wield", d.one("aim hold raise lower fire reload inspect equip holster melee block sprint look tuck clear".split())))
@people("two", needs="hands legs trunk")
def takes(d, m): m.post.append("g = f.clip(\"Pour\")\ng.scene({\"table\": solid.box((1, .5, .04), at=(0, -.62, .78)), \"cup\": solid.cyl(.034, .1, at=(-.14, -.55, .85))})\ng.grip(\"hand_r\", \"cup\", start=.8, end=2.4, to=[(1.5, (-.05, -.42, 1.2)), (2.2, (.05, -.55, .85))])"); m.clips.append("Pour")
@people("two four", needs="", share=1.5)
def retarget(d, m):
    k = "man" if "two" in m.is_ else "wolf"; m.files.add(k); clip(d, m, "Theirs", "." + call("use", "in/%s.glb" % k, clip="Walk", **d.some(.2, feet=False, hands=False)))
@people("two four", needs="walking", share=1.5)
def polish(d, m): m.post.append("f.clip(\"More\").use(clip=\"Walk\")" + "".join(d.pick([".overlap(1)", ".exaggerate(1.4)", ".arcs(1)", ".alive(1)", ".mirror()", ".speed(1.6)", ".reverse()", ".root_motion()", ".jerk(1, every=.3)", ".trim(.1, .7)", ".loop(blend=.2)", ".ease(\"in\", 0, .4)", ".crouch(.2)", ".clean()", ".spring(\"head\")", ".layer(\"Walk\", [\"clavicle_r\"])", ".then(\"Walk\")", ".beat(at=.3)"], 1, 3)))
@people("two four", needs="walking")
def blended(d, m): m.post.append("f.clip(\"Run\", loop=True).walk(%s)\nf.clip(\"Jog\", loop=True).blend(\"Walk\", \"Run\", .5)" % (4 if "two" in m.is_ else 5))
@people("bird fish serpent insect robot", share=4)
def their_moves(d, m):
    does = {"bird": ("bird", "idle walk flap glide perch peck call take_off land dead"), "fish": ("swim", "idle cruise fast turn dart strike dead"), "serpent": ("serpent", "slide crawl idle coil rear sway hop dead strike"), "insect": ("insect", "idle walk strike threaten hurt dead jump"),
        "robot": ("robot", "idle walk attack shut_down")}[next(k for k in ("bird", "fish", "serpent", "insect", "robot") if k in m.is_)]
    words = [w for w in does[1].split() if w != "jump" or m.is_ & {"locust", "mantis", "spider", "tarantula"}]
    for w in d.pick(words, 1, 3): clip(d, m, w.title().replace("_", ""), ".%s(\"%s\"%s)" % (does[0], w, d.one(["", "", ", much=1.6"] + ([", travel=True"] if w in ("walk", "fly", "slide", "flap", "cruise") else []))))

# ---- all of it: looks, crowds, far versions, others beside it
@people("two man beast bird fish serpent insect robot file bony own_body arms_only", share=3)
def with_look(d, m): m.first.insert(0, call("look", d.one("lowpoly painted toon clay paper voxel retro".split()), **d.some(.2, palette=d.one("meadow autumn candy dusk desert frost gameboy noir".split()), detail=d.num(.3, 3), chunky=d.num(0, 1), fps=12)))
@people("two man beast bird robot file", share=1)
def crowd(d, m):
    who = d.one([{}, {}, {"who": {"man": 1, "old woman": 1}}, {"who": {"soldier": 1}, "wear": "army"}, {"who": {"boy": 1, "girl": 1}}]); m.last.append(call("folk.crowd", "Folk", d.whole(2, 3), size=1024, tris=6000, **{**d.some(.3, wear=d.one(["village", "city", "army"]), people=d.one(["european", "african", "asian", "indian", "arab"]), seed=d.whole(1, 9), moves=False), **who}))
@people("man two beast bird robot insect", needs="")
def from_afar(d, m):
    if m.clips and d.may(.8): m.last.append(call("far.turning", d.raw("f"), clip=m.clips[0], sides=8, frames=6, size=1024))
    else: m.last.append(call("far.turning", d.raw("f"), sides=8, size=1024))
@people("man bony file four beast", share=1)
def second_figure(d, m): m.last.append("g = Figure(\"SK_Other\")\n%s\ng.texture(tex.body(g), size=512)\ng.done()\ng.clip(\"Walk\", loop=True).walk(1.4)" % d.one(["g.beast(\"wolf\", tris=12000)", "g.human(\"orc\", tris=6000)", "g.human(tris=6000)\ng.hair(\"bob\")"]))
@people("two man beast bird robot file fish insect serpent")
def placed(d, m): m.last.append("put(f, (0, 0, 0), yaw=30)")
@people("two man beast bird robot file fish insect serpent", share=1.5)
def picture(d, m): m.last.append(call("render", "pic", of=({"of": "SK_X", "clip": m.clips[0]} if m.clips and d.may() else "SK_X"), size=(160, 200), samples=4, **d.some(.3, light=d.one(["soft", "product", "day", "studio"]), floor="#3b332c")))
@people("two man beast bird robot file bony", share=1)
def sheet_of(d, m): m.last.append(call("render", "sheet", set=d.one(["icons", "portraits", "sprites", "doll"]), of=d.raw("[\"SK_X\"]"), size=64))

# ---- the files some of them read, made by the program itself
INPUTS = {
    "man.glb": ("f = Figure(\"SK_Man\")\nf.human(masc=.8, tris=6000)\nf.texture(tex.body(f), size=256)\nf.done()\nf.clip(\"Walk\", loop=True).walk(1.4)\nf.clip(\"Wave\").gesture(\"wave\")\n", "SK_Man.glb"),
    "man_plain.glb": ("f = Figure(\"SK_Plain\")\nf.human(masc=.2, tris=5000)\nf.done(lods=[])\n", "SK_Plain.glb"),
    "wolf.glb": ("f = Figure(\"SK_Wolf\")\nf.beast(\"wolf\", tris=8000)\nf.texture(tex.body(f), size=256)\nf.done()\nf.clip(\"Walk\", loop=True).walk(1.2)\n", "SK_Wolf.glb"),
}

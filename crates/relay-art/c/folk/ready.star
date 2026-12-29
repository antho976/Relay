# What a crowd can be dressed from without a word more: the ready sets of folk.crowd(), in the words anybody has. Run by itself for each crowd
# (said.c), with SET, or NAME and GAITS, set before its first line. Every cloth is painted light, since its colour is laid on for each who wears it.
LINEN, WOOL, HIDE = "#e4ded0", "#d9d4ca", "#cdb9a0"
def linen(**k): return tex.like("linen", color=LINEN, wear=.35, dirt=.3, **k)
def wool(**k): return tex.like("wool", color=WOOL, wear=.4, dirt=.35, **k)
def hide(**k): return tex.like("leather", color=HIDE, wear=.5, dirt=.45, **k)
def cotton(**k): return tex.like("cotton", color=LINEN, wear=.2, dirt=.12, **k)

MAN, WOMAN = {"masc": 1, "height": 1.78, "age": 32}, {"masc": 0, "height": 1.67, "age": 30}
MEN, WOMEN, KIDS = ["man", "old man", "soldier", "boy"], ["woman", "old woman", "girl"], ["boy", "girl"]
SKIN = {"skin": "#d9a88c", "hair": "#8a7a6a", "eyes": "#a9b0ae", "brows": "#5d4938", "under": "#c9c2b6"}

def body(**k):
    p = dict(SKIN)
    p.update(k)
    def dress(f):
        f.texture(tex.body(f, **p), size=1024, dense={"Head": 2.6, "Eye": 1.6})
    return dress
SKINS = ("skin", [
    folk.piece("skin of a man", body(stubble=0), who=["man", "soldier"], on={"masc": .95, "age": 28}),
    folk.piece("skin of a rough man", body(stubble=.55, seed=4), who=["man", "soldier"], on={"masc": 1, "age": 46}),
    folk.piece("skin of a woman", body(lips="#b06a5e", blush=.6, seed=2), who=["woman", "girl"], on={"masc": .05, "age": 26}),
    folk.piece("skin of a boy", body(blush=.7, seed=3), who=["boy", "girl"], on={"masc": .4, "age": 18}),
    folk.piece("skin of an old man", body(stubble=.35, brows="#8d857a", seed=5), who=["old man"], on={"masc": .95, "age": 72}),
    folk.piece("skin of an old woman", body(brows="#8d857a", seed=6), who=["old woman"], on={"masc": .05, "age": 72})])

# ---- hair, all of it light: grey, brown or black is laid on it
def hair(cut, tris=2400, **k):
    def dress(f): f.hair(cut, "white", tris=tris, **k)
    return dress
def beard(kind, tris=1500, **k):
    def dress(f): f.groom(kind, "white", tris=tris, **k)
    return dress
HAIRS = ("hair", [
    folk.piece("short hair", hair("short"), who=MEN, on=MAN),
    folk.piece("cropped hair", hair("crop", tris=1600), who=MEN, on=MAN, share=.7),
    folk.piece("tousled hair", hair("tousled"), who=MEN, on=MAN),
    folk.piece("swept hair", hair("swept"), who=["man", "boy"], on=MAN),
    folk.piece("curly hair", hair("curly"), who=MEN + ["girl"], on=MAN, share=.7),
    "bald",
    folk.piece("shoulder hair", hair("shoulder", tris=3000), who=["man", "woman", "girl"], on=WOMAN, share=.6),
    folk.piece("long hair", hair("long", tris=3400), who=["woman", "girl"], on=WOMAN),
    folk.piece("a bun", hair("bun"), who=["woman", "old woman"], on=WOMAN),
    folk.piece("a ponytail", hair("ponytail", tris=2800), who=["woman", "girl"], on=WOMAN),
    folk.piece("a bob", hair("bob"), who=WOMEN, on=WOMAN),
    folk.piece("wavy hair", hair("wavy", tris=3000), who=["woman", "girl"], on=WOMAN)])
BEARDS = ("beard", [6,
    folk.piece("a beard", beard("beard"), who=["man", "old man", "soldier"], on=MAN, share=2),
    folk.piece("a moustache", beard("moustache", tris=500), who=["man", "old man", "soldier"], on=MAN),
    folk.piece("a goatee", beard("goatee", tris=900), who=["man", "old man"], on=MAN)])
HAIRED = [("bald", k) for k in WOMEN + ["boy"]]

# ---- the village
def wear(kind, mat, of, tris=1800, over=[], **k):
    # Cut over what is worn under it, which is no part of it: only what texture() names is.
    def dress(f):
        for u in over: f.add(cloth.wear(u, on=f, tris=1500), "Under", swing=False)
        f.add(cloth.wear(kind, on=f, tris=tris, **k), mat, swing=False)
        f.texture({mat: of}, size=1024)
    return dress
def shod(kind, **k):
    def dress(f):
        f.shoes(kind, "Boot", fine=.3, laces=False, **k)
        f.texture({"Boot": hide()}, size=512)
    return dress
def hatted(kind, of, **k):
    def dress(f):
        f.hat(kind, "Hat", fine=.35, **k)
        f.texture({"Hat": of}, size=512)
    return dress
EARTH = ["#6b4a30", "#4c3a2a", "#7d6a4c", "#3d3a38", "#5a5a42"]
DYED = ["#7a3a2c", "#3f5168", "#6f6a3a", "#8c6b3a", "#4d5a44", "#6a4458"]
PALE = ["#d8cfba", "#c4b494", "#b3b0a2", "#a59a84"]
def village():
    return {
        "who": {"man": 9, "woman": 9, "old man": 2, "old woman": 2, "boy": 1.5, "girl": 1.5},
        "wear": [SKINS,
            ("shirt", [
                folk.piece("shirt", wear("shirt", "Linen", linen(), tris=2000), who=MEN, on=MAN, colors=PALE),
                folk.piece("rolled shirt", wear("shirt", "Linen", linen(seed=2), tris=2000, sleeve="rolled"), who=MEN, on=MAN, colors=PALE + ["#8f8a6e"]),
                folk.piece("blouse", wear("shirt", "Linen", linen(seed=3), tris=2000, collar=False), who=WOMEN, on=WOMAN, colors=PALE),
                "no blouse"]),
            ("legs", [
                folk.piece("trousers", wear("trousers", "Wool", wool(), tris=1500), who=MEN, on=MAN, colors=EARTH),
                folk.piece("breeches", wear("breeches", "Wool", wool(seed=2), tris=1500), who=MEN, on=MAN, colors=EARTH)]),
            ("feet", [
                folk.piece("boots", shod("ankle"), on=MAN, colors=["#4a3423", "#33261c", "#6a4c30"]),
                folk.piece("turnshoes", shod("turnshoe"), on=MAN, colors=["#5b4029", "#3b2c20"])]),
            ("skirt", [
                folk.piece("skirt", wear("skirt", "Wool", wool(seed=3), tris=1800, leg=.9), who=WOMEN, on=WOMAN, colors=DYED + EARTH[:2]),
                folk.piece("dress", wear("dress", "Wool", wool(seed=4), tris=3000, leg=.9), who=WOMEN, on=WOMAN, colors=DYED)]),
            ("over", [1.5,
                folk.piece("vest", wear("vest", "Wool", wool(seed=5), tris=1500, over=["shirt"]), who=MEN, on=MAN, colors=DYED + EARTH),
                folk.piece("jerkin", wear("jacket", "Hide", hide(), tris=2000, over=["shirt"], sleeve=0, collar=False, pockets=False), who=["man", "old man"], on=MAN, colors=["#6a4a2f", "#4a3626"]),
                folk.piece("coat", wear("coat", "Wool", wool(seed=6), tris=2600, over=["shirt", "trousers"]), who=["man", "old man"], on=MAN, colors=EARTH + ["#3f4a5a"]),
                folk.piece("bodice", wear("bodice", "Wool", wool(seed=7), tris=1300, over=["shirt"]), who=["woman"], on=WOMAN, colors=DYED + ["#3a2c26"]),
                folk.piece("shawl", wear("shawl", "Wool", wool(seed=8), tris=1500), who=["woman", "old woman"], on=WOMAN, colors=DYED + PALE[1:3])]),
            ("apron", [3,
                folk.piece("apron", wear("apron", "Linen", linen(seed=5), tris=1300, over=["skirt"]), who=["woman", "old woman"], on=WOMAN, colors=PALE)]),
            HAIRS, BEARDS,
            ("head", [5,
                folk.piece("straw hat", hatted("brimmed", tex.like("linen", color="#d8cba8", weave="canvas"), tall=.1, brim=.1), who=MEN, on=MAN, colors=["#b89c66", "#9c8352"]),
                folk.piece("felt hat", hatted("brimmed", tex.like("felt", color=WOOL)), who=["man", "old man"], on=MAN, colors=EARTH),
                folk.piece("cap", hatted("beanie", tex.like("knit", color=WOOL)), who=MEN, on=MAN, colors=EARTH + DYED),
                folk.piece("kerchief", hatted("kerchief", linen(seed=6)), who=WOMEN, on=WOMAN, colors=PALE + DYED[:3])])],
        "never": HAIRED + [("no blouse", "skirt"), ("blouse", "dress"), ("no blouse", "bodice"), ("no blouse", "man"), ("bodice", "dress"), ("shawl", "long hair"), ("shawl", "wavy hair"), ("coat", "shoulder hair"), ("coat", "rolled shirt"),
            ("kerchief", "long hair"), ("kerchief", "wavy hair"), ("kerchief", "a ponytail"), ("cap", "curly hair")]}

# ---- a town of today
CITY = ["#2b2f3a", "#5b6470", "#8a8f94", "#d9d6cd", "#7d3b36", "#2f4a46", "#b58a4a", "#46597a", "#6b5a78"]
QUIET = ["#23262c", "#3d4148", "#6e6a62", "#4b3f35", "#2c3a4f", "#7b7466"]
JEANS = ["#33425c", "#1f2734", "#5a6f8c", "#25262a", "#6d6a63"]
def city():
    grown, women, men = ["man", "woman", "old man", "old woman"], WOMEN, ["man", "old man", "boy"]
    def over(kind, mat, of, **k): return wear(kind, mat, of, over=["tshirt"], **k)
    return {
        "who": {"man": 9, "woman": 9, "old man": 2, "old woman": 2, "boy": 1.5, "girl": 1.5},
        "wear": [SKINS,
            ("top", [
                folk.piece("t-shirt", wear("tshirt", "Cotton", cotton(), tris=1500), who=men, on=MAN, colors=CITY),
                folk.piece("top", wear("tshirt", "Cotton", cotton(seed=2), tris=1500), who=women, on=WOMAN, colors=CITY),
                folk.piece("shirt", wear("shirt", "Cotton", cotton(seed=3), tris=2000), who=["man", "old man"], on=MAN, colors=["#d9dde2", "#9fb2c8", "#c9b8a6", "#4a5a6a"]),
                "no top"]),
            ("legs", [
                folk.piece("jeans", wear("trousers", "Denim", tex.like("denim", color=WOOL, wear=.35, dirt=.1), tris=1500), who=men, on=MAN, colors=JEANS),
                folk.piece("slim jeans", wear("trousers", "Denim", tex.like("denim", color=WOOL, wear=.35, dirt=.1, seed=2), tris=1500, fit="slim"), who=women, on=WOMAN, colors=JEANS),
                folk.piece("shorts", wear("shorts", "Cotton", cotton(seed=4), tris=1000), who=["man", "boy", "girl"], on=MAN, colors=QUIET, share=.4),
                folk.piece("skirt", wear("skirt", "Wool", wool(seed=3), tris=1500, leg=.55), who=["woman", "old woman", "girl"], on=WOMAN, colors=CITY[:6], share=.6),
                folk.piece("dress", wear("dress", "Cotton", cotton(seed=5), tris=2600, leg=.6), who=["woman", "old woman", "girl"], on=WOMAN, colors=CITY, share=.6)]),
            ("feet", [
                folk.piece("shoes", shod("shoe"), on=MAN, colors=["#1d1a19", "#4a3022", "#b9b5ac", "#2b3444"], share=2),
                folk.piece("ankle boots", shod("ankle"), on=MAN, colors=["#1d1a19", "#4a3022"])]),
            ("over", [2,
                folk.piece("jacket", over("jacket", "Wool", wool(seed=6), tris=2300), who=["man", "old man", "boy"], on=MAN, colors=QUIET + CITY[4:7]),
                folk.piece("short jacket", over("jacket", "Denim", tex.like("denim", color=WOOL, wear=.3, dirt=.1, seed=3), tris=2300), who=["woman", "girl"], on=WOMAN, colors=JEANS + CITY[4:7]),
                folk.piece("coat", over("coat", "Wool", wool(seed=7), tris=2600), who=["man", "old man"], on=MAN, colors=QUIET),
                folk.piece("long coat", over("coat", "Wool", wool(seed=8), tris=2600), who=["woman", "old woman"], on=WOMAN, colors=QUIET + ["#a0522f", "#b58a4a"])]),
            HAIRS, BEARDS,
            ("head", [8,
                folk.piece("cap", hatted("cap", cotton(seed=6)), who=["man", "boy", "girl"], on=MAN, colors=CITY),
                folk.piece("knit hat", hatted("beanie", tex.like("knit", color=WOOL)), who=grown, on=MAN, colors=CITY)])],
        "never": HAIRED + [("no top", k) for k in men] + [("no top", "slim jeans"), ("no top", "shorts"), ("no top", "skirt"), ("top", "dress"), ("short jacket", "shoulder hair"), ("short jacket", "long hair"), ("short jacket", "wavy hair"), ("long coat", "long hair"), ("long coat", "shoulder hair"), ("coat", "shoulder hair"), ("coat", "long hair"), ("jacket", "long hair"),
            ("cap", "curly hair"), ("cap", "a bun"), ("knit hat", "a bun"), ("knit hat", "a ponytail"), ("knit hat", "curly hair")]}

# ---- soldiers of one lord: the same coat on all of them, and under it each his own
def plated(kind, **k):
    def dress(f):
        f.helmet(kind, "Plate", **k)
        f.texture({"Plate": tex.like("steel", wear=.4, dirt=.25)}, size=512)
    return dress
def army(coat="#7c2a24"):
    def padded(f):
        f.add(cloth.wear("jacket", on=f, tris=2300, fit="slim", pockets=False, collar=.04), "Wool", swing=False)
        f.texture({"Wool": wool(seed=9)}, size=1024)
    def tabard(f):
        f.add(cloth.wear("jacket", on=f, tris=1200), "Under", swing=False)
        t = cloth.wear("tshirt", on=f, tris=2000, sleeve=0, leg=.28)
        f.add(t, "Wool", swing=False)
        f.add(t.belt(w=.045), "Strap", swing=False)
        f.texture({"Wool": wool(seed=10), "Strap": hide(seed=2)}, size=1024)
    def breast(f):
        f.add(cloth.wear("jacket", on=f, tris=1200), "Under", swing=False)
        f.armor(["gorget", "breastplate", "backplate", "pauldron"], "Plate", strap="Strap")
        f.texture({"Plate": tex.like("steel", wear=.45, dirt=.3), "Strap": hide()}, size=1024)
    return {
        "who": {"soldier": 1},
        "wear": [SKINS,
            ("coat", [folk.piece("padded coat", padded, on=MAN, colors=["#8d8066", "#6f6452", "#9a9284", "#5b5145"])]),
            ("legs", [
                folk.piece("hose", wear("trousers", "Wool", wool(), tris=1500, fit="slim"), on=MAN, colors=["#4a4038", "#3a3a3c", "#5e4c36"])]),
            ("feet", [
                folk.piece("tall boots", shod("riding"), on=MAN, colors=["#3a2a1e", "#241c17"]),
                folk.piece("boots", shod("ankle"), on=MAN, colors=["#4a3423", "#33261c"])]),
            ("over", [
                folk.piece("tabard", tabard, on=MAN, colors={"Wool": [coat], "Strap": ["#3a281c", "#2a2019"]}, share=3),
                folk.piece("breastplate", breast, on=MAN)]),
            ("hair", [folk.piece("short hair", hair("short"), on=MAN), folk.piece("cropped hair", hair("crop", tris=1600), on=MAN), "bald"]), BEARDS,
            ("helm", [.6,
                folk.piece("sallet", plated("sallet", open=50), on=MAN),
                folk.piece("barbute", plated("barbute"), on=MAN, share=.5),
                folk.piece("bascinet", plated("bascinet", open=60), on=MAN, share=.6)])],
        "never": [("barbute", "a beard"), ("bascinet", "a beard"), ("barbute", "breastplate")]}

SETS = {"village": village, "city": city, "army": army}
if SET:
    folk.crowd("Ready", 1, moves=False, **SETS[SET]())
else:
    f = Figure(NAME)
    f.human(masc=.5, tris=8000, brows=False)
    f.done(lods=[])
    PACE = {"old": .7, "tired": 1, "heavy": 1.1, "sneak": .7}
    for g in GAITS:
        n = g[:1].upper() + g[1:]
        f.clip("Walk" + n, loop=True).walk(PACE.get(g, 1.25), style=g)
        f.clip("Idle" + n, loop=True).idle(4, style=g)

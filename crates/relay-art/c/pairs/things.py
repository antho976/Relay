#!/usr/bin/env python3
"""things.py: every feature for things and places tried with every other, each with the looks, through the real program and its shelf.
  things.py run <program> <folder>    makes recipes for MINUTES=60 (JOBS=3 at once, SEED=1 the first) and says what came; goes on where that folder stopped
  things.py sort <folder>             what came, a line for each kind of trouble, the most frequent first, with its shortest recipe
  things.py again <program> <recipe>  one recipe once more, as `run` asked it (its first line says how)
  things.py small <program> <recipe>  the same trouble from fewer lines: <recipe> without what it does not need, as <recipe>.small.star
  things.py show <program> <seed>     the recipe a seed stands for
  things.py alone <program> <folder>  each kit by itself in the plain look, twelve to a recipe: many more kinds and options an hour, and what is refused there is refused in every mix
  things.py pairs <folder>            which two features never met without trouble
A recipe is two to four of FEATURES, chosen by the seed, or with MET=<folder> the two that met least often in what was tried there; things made by one are given to the next (stages of a stocked shelf, a decal on a
ruin, a far version of a vehicle in the rain), then the pictures and the export. What a call takes comes from the program itself (its refusals list it).
Asked of each: build, build again, export, export again, a small picture if there is one; one in four through a daemon, one in four again on an empty shelf with
another number of threads. Trouble is
  stop      a signal, a daemon that lost a process, a checker's words        hang     longer than SECONDS=400
  refused   the recipe was not taken: read each, most are natural things     export   its own checks refuse what its own calls made
  unlike    the second answer, or the one from an empty shelf, is another    blank    a refusal without a place or a reason
Everything in it is by the seed: the same seed is the same recipe for one version of this file and of the program's lists."""
import collections, concurrent.futures as cf, hashlib, json, os, random, re, shutil, signal, subprocess, sys, tempfile, threading, time
HERE = os.path.dirname(os.path.realpath(__file__)); TOLD = HERE + "/../told"
SECONDS = float(os.environ.get("SECONDS", "400"))
ART = '[defaults]\nbudget = 8000000\nmax_materials = 40\nsize_max = [4000, 4000, 2000]\ntexels = [1, 1000000]\ntexture_mb = 900\nclose = false\n'

# ---- what the program says its calls take
ASKS = {"like": 'tex.like("zz")', "cover": 'tex.cover("A", "zz")', "vehicle": 'forge.vehicle("zz")', "things": 'room.things("modern", "zz")', "prop": 'world.prop("zz")', "plant": 'world.plant("zz")',
    "rock": 'world.rock(1, "zz")', "tree": 'world.tree("zz")', "terrain": 'world.terrain(10, 1, "zz")', "wall": 'world.wall("zz")', "fence": 'world.fence("zz")', "form": 'solid.form("zz")', "effect": 'effect("A", "zz")',
    "room": 'room.whole("zz")', "noise": 'tex.noise("zz", .1)', "stamp": 'tex.stamp((0, 0, 0), .1, "zz")', "print": 'tex.print("zz")', "section": 'solid.sweep("zz", [(0, 0, 0), (1, 0, 0)])', "ground": 'world.ground("zz")',
    "ornament": 'forge.ornament("zz")', "decal": 'tex.decal("T_A", "zz")', "gun": 'forge.gun("zz")', "material": 'material("A", like="zz")', "stock": 'room.stock("X", "crate", "zz", at=(0, 0, 0))', "robot": 'forge.robot("zz")',
    **{f"goods:{k}": f'room.goods("{k}")' for k in "bakery fruit meat kitchen drink packed workshop desk chemist money house toys music".split()},
    **{f"arm:{k}": f'forge.{k}("zz")' for k in "sword axe mace hammer spear halberd dagger bow shield staff crossbow".split()},
    **{f"mark:{k}": f'tex.decal("T_A", "{k}", like="zz")' for k in "blood oil dirt moss leaves footprint tyre crack bullet burn scratch poster graffiti sigil road line sign leak".split()}}
USUAL = {"goods:money": ["money", "coins", "hoard", "banknotes", "gem"]}          # a family that is a thing too: no refusal lists it
LIST = [re.compile(x + r"((?:[\w \"]+, )+[\w \"]+)") for x in ("one of:? ", "there are the sets ", "there are ", "inds: ", r"\bis ")]
def lists(program):
    out = {}
    with tempfile.TemporaryDirectory() as t:
        def one(k):
            open(f"{t}/{k}.star", "w").write(ASKS[k] + "\n")
            r = subprocess.run([program, "--local", "--root", ".", "build", f"{k}.star"], cwd=t, env=dict(os.environ, RELAY_ART_GPU="0", XDG_CACHE_HOME=t + "/cache"), capture_output=True, text=True)
            said = json.loads(r.stdout or "{}").get("error", "")
            found = next((x[1] for q in LIST if (x := q.search(said))), "")
            return [w for w in (x.strip().strip('"') for x in found.split(",")) if w and not w.startswith(("not ", "and ", "or ")) and w != "zz"] or USUAL.get(k, [])
        with cf.ThreadPoolExecutor(4) as x:
            for k, v in zip(ASKS, x.map(one, ASKS)): out[k] = v
    return out

# ---- a recipe in the making
class Made:
    def __init__(self, r, of):
        self.r, self.of, self.lines, self.n = r, of, [], 0
        self.things, self.put, self.shots, self.level, self.figures, self.place = [], [], [], False, [], None        # assets: (its variable, its name, how large)
    def new(self, w): self.n += 1; return f"{w}{self.n}"
    def say(self, *lines): self.lines += lines
    def pick(self, *a): return self.r.choice(a)
    def a(self, k): return self.r.choice(self.of[k])
    def u(self, lo, hi, n=3): return round(self.r.uniform(lo, hi), n)
    def p(self, share): return self.r.random() < share
    def seed(self): return f"seed={self.r.randint(1, 40)}"
    def some(self, share, *said):
        """Options, each with that share, joined for a call that has something before them."""
        return "".join(", " + s for s in said if self.p(share))
    def color(self): return '"#%02x%02x%02x"' % tuple(self.r.randint(20, 235) for _ in range(3))
def at(m, wide=.3, up=.4): return f"({m.u(-wide, wide)}, {m.u(-wide, wide)}, {m.u(0, up)})"
def turn(m): return m.pick("(0, 0, 0)", "(90, 0, 0)", "(0, 90, 0)", f"({m.u(-90, 90, 0)}, {m.u(-90, 90, 0)}, {m.u(-180, 180, 0)})")

# ---- solids
WORDS = ["Oak", "Iron", "Steel", "Brass", "Stone", "Brick", "Glass", "Cloth", "Leather", "Gold", "Clay", "Plaster", "Marble", "Wax", "Rubber", "Copper"]
def base(m):
    a, s = at(m), m.u(.1, .6)
    return m.pick(
        lambda: f"solid.box(({m.u(.05, .8)}, {m.u(.05, .8)}, {m.u(.02, .8)}), at={a}{m.some(.4, 'bev=.004')}{m.some(.3, 'rot=' + turn(m))})",
        lambda: f"solid.cyl({m.u(.03, .3)}, {m.u(.02, .8)}{m.some(.3, f'r2={m.u(.02, .3)}')}, at={a}, seg={m.pick(12, 24, 48)}{m.some(.3, 'rot=' + turn(m))})",
        lambda: f"solid.ball({m.pick(m.u(.05, .4), f'({m.u(.05, .3)}, {m.u(.05, .3)}, {m.u(.05, .3)})')}, at={a}, seg={m.pick(16, 24, 48)})",
        lambda: f"solid.sheet({m.pick('rr(.6, .4, .08)', 'rect(-.3, -.2, .3, .2)', 'arc(0, 0, .3, 0, 270)', '[(-.3, 0), (.3, 0), (.2, .3), (0, .1), (-.2, .3)]')}, [{m.pick('', 'arc(0, .05, .04, 0, 359)')}], {m.u(.01, .2)}, at={a})",
        lambda: f"solid.lathe({m.pick('[(0, 0), (.2, 0), (.24, .1), (.12, .3), (.16, .42), (0, .42)]', '[(.1, 0), (.2, .02), (.2, .3), (.17, .3), (.17, .05), (.1, .04)]', '[(0, 0), (.12, 0), (.1, .5), (.02, .6), (0, .62)]')}, at={a}, seg={m.pick(16, 32, 64)})",
        lambda: f"solid.tube({m.pick('[(0, 0, 0), (0, 0, .5)]', 'path.spline([(0, 0, 0), (.2, 0, .3), (0, .2, .6)], 16)', 'path.helix(r=.15, h=.4, turns=2)')}, {m.pick(.02, .04, 'lambda t: .05 - .03 * t')}, seg={m.pick(8, 16)}, at={a})",
        lambda: f"solid.surface(lambda u, v: ({s} * cos(u * 6.2832) * (1 + .3 * sin(v * 3)), {s} * sin(u * 6.2832), v * .5), nu=32, nv=8, close_u=True).thicken({m.pick('.01', '-.01', '.03')})",
        lambda: f"solid.mesh([(0, 0, 0), ({s}, 0, 0), (0, {s}, 0), (0, 0, {s})], [(0, 2, 1), (0, 1, 3), (1, 2, 3), (2, 0, 3)])",
        lambda: f"solid.loft([[(x, y, z) for x, y in [(-w, -w), (w, -w), (w, w), (-w, w)]] for w, z in [(.2, 0), (.1, .2), ({m.u(.05, .3)}, .5)]])",
        lambda: f'solid.sweep("{m.a("section")}", {m.pick("[(0, 0, 0), (.6, 0, 0)]", "path.arc(.3, 0, 180)", "path.circle(.3), closed=True", "path.spline([(0, 0, 0), (.3, .1, .2), (.6, 0, 0)], 20)")}, size={m.u(.02, .12)})',
        lambda: f"solid.bolt({m.u(.01, .05)}, {m.u(.05, .3)}, head=\"{m.pick('hex', 'square', 'round', 'socket', 'eye')}\"{m.some(.4, 'thread=.04')})",
        lambda: f"solid.nut({m.u(.01, .08)})", lambda: f"solid.spring({m.u(.03, .1)}, {m.u(.1, .4)}, turns={m.pick(3, 6, 10)})",
        lambda: f"solid.gear({m.pick(8, 14, 24, 40)}, {m.u(.008, .03)}, {m.u(.01, .06)}{m.pick('', ', hole=.02', ', ring=True', ', helix=15')})",
        lambda: f"solid.rope(path.hang((-.4, 0, .5), (.4, 0, .5), slack={m.u(.02, .3)}), {m.u(.006, .03)}{m.some(.3, 'bound=True')})",
        lambda: f"solid.braid([(0, 0, 0), (.2, 0, .3), (.5, .1, .3)], {m.u(.006, .02)})",
        lambda: f"solid.chain(path.hang((-.4, 0, .5), (.4, 0, .5), slack=.2), {m.u(.004, .012)}, how=\"{m.pick('oval', 'round', 'square', 'stud')}\")",
        lambda: f"solid.grille({m.u(.2, .8)}, {m.u(.2, .8)}, {m.u(.04, .1)}, how=\"{m.pick('hex', 'round', 'square', 'diamond', 'slots')}\"{m.some(.4, 'rim=.02')})",
        lambda: f"solid.text(\"{m.pick('Inn', '27', 'A&B', 'MILL')}\", size={m.u(.08, .3)}, t={m.u(.005, .05)}, font=\"{m.pick('serif', 'sans', 'runes')}\"{m.some(.4, 'mid=True')})",
        lambda: "solid.svg(\"M0 0L2 0L2 1C1 2 1 2 0 1Z\", size=.4, t=.05)", lambda: f"solid.openwork({m.u(.2, .5)}, t=.02)",
        lambda: f"solid.thread(.02, {m.u(.05, .2)})", lambda: f"solid.label((.3, .1), r=.05, back=.002)",
        lambda: f"solid.clay().ball((0, 0, .2), .15).limb([(0, 0, .3, .06), (.2, 0, .5, .04), (.3, .1, .4, .02)]).draw([(.02, -.008, [(-.1, -.1, .2), (.1, -.1, .2)])])",
        lambda: f"solid.form(\"{m.a('form')}\"{m.pick('', ', part=' + chr(34) + 'head' + chr(34))}).fit(size={s})",
        lambda: f"world.rock({m.u(.2, .8)}, \"{m.pick('boulder', 'crag', 'layered', 'slab', 'pebble', 'cliff')}\", fine=40, {m.seed()})")()
def small(m): return m.pick(lambda: f"solid.box(({m.u(.03, .3)}, {m.u(.03, .3)}, {m.u(.03, .3)}), at={at(m, .2, .3)})", lambda: f"solid.cyl({m.u(.02, .12)}, 1.5, at={at(m, .2, .3)}, rot={turn(m)})", lambda: f"solid.ball({m.u(.03, .2)}, at={at(m, .2, .3)})",
    lambda: f"solid.text(\"OK\", size=.15, t=.3, mid=True, at=(0, -.2, .2), rot=(90, 0, 0))", lambda: base(m))()
def field(m, deep=0):
    if deep < 2 and m.p(.3): return f"({field(m, deep + 1)} {m.pick('*', '+', '-')} {field(m, deep + 1)})"
    return m.pick(lambda: f"tex.noise(\"{m.a('noise')}\", {m.u(.005, .3)}{m.some(.3, 'warp=.4')}{m.some(.3, m.seed())}{m.some(.2, 'stretch=3')})", lambda: f"tex.edge({m.u(.002, .02)})", lambda: f"tex.cavity({m.u(.002, .03)})", lambda: "tex.ao()",
        lambda: "tex.facing((0, 0, 1)).step(.2, .7)", lambda: f"tex.axis(\"{m.pick('x', 'y', 'z')}\").wave({m.u(.02, .2)})", lambda: f"tex.stamp({at(m)}, {m.u(.05, .3)}, \"{m.a('stamp')}\"{m.pick('', ', dir=(0, 1, 0)')})", lambda: "tex.part()",
        lambda: f"tex.mark(\"{m.pick('broken', 'edge', 'low', 'run', 'use')}\")", lambda: f"tex.ball({at(m)}, {m.u(.05, .5)}).invert()", lambda: "tex.thin()", lambda: "tex.rim()", lambda: "tex.crease()", lambda: "tex.proud()", lambda: "tex.toward((0, 0, 0), (0, 0, .5))",
        lambda: f"tex.printed(\"{m.a('print')}\")", lambda: "tex.marks(on=tex.noise(\"fbm\", .1), shape=\"dot\", size=.01, every=.05)")()
def work(m, body):
    """One step more on a solid."""
    return body + m.pick(lambda: f".cut({small(m)})", lambda: f".cut({small(m)}, {small(m)})", lambda: f".join({small(m)})", lambda: f".keep(solid.box((.5, .5, .5), at=(0, 0, .2)))", lambda: f".add({small(m)})",
        lambda: f".blend({small(m)}, r={m.u(.01, .08)})", lambda: f".bevel({m.u(.001, .02)})", lambda: f".thicken({m.pick('-.01', '-.004')})", lambda: f".dense({m.u(.03, .1)})", lambda: ".smooth()", lambda: f".fewer(tris={m.pick(40, 400, 3000)})",
        lambda: f".bend({m.u(-120, 120, 0)}, axis=\"{m.pick('x', 'y', 'z')}\")", lambda: f".dense(.05).twist({m.u(-180, 180, 0)})", lambda: f".taper({m.u(.1, 1.8)})", lambda: f".rough({m.u(.002, .02)}, {m.u(.05, .3)})", lambda: f".move({at(m)}, {turn(m)}, {m.u(.4, 1.6)})",
        lambda: f".mirror(\"{m.pick('x', 'y', 'z')}\"{m.some(.4, 'weld=True')})", lambda: f".array({m.pick('3, step=(.3, 0, 0)', '(2, 3), step=(.4, .3, 0)', '4, step=(.1, 0, .1), rot=(0, 0, 20), scale=.9')})", lambda: f".around({m.pick(3, 5, 8)}{m.some(.6, f'r={m.u(.1, .5)}')}{m.some(.3, 'rise=.3')})",
        lambda: f".move(scale=.3).along({m.pick('[(0, 0, 0), (1, 0, 0)]', 'path.circle(.5)', 'path.helix(r=.4, h=.5, turns=2)')}, n={m.pick(4, 9)})", lambda: f".move(scale=.15).scatter(solid.box((.8, .8, .1), at=(0, 0, .05)), n={m.pick(5, 20)}, {m.seed()})",
        lambda: f".rivets({m.u(.04, .15)}, r=.006, how=\"{m.pick('dome', 'flat', 'cone', 'pyramid', 'nail', 'hex', 'screw')}\")", lambda: f".inset({m.u(.005, .04)}, deep={m.pick('.01', '-.01')}, side=\"{m.pick('top', 'front', 'all', 'x')}\")", lambda: f".extrude({m.u(.01, .1)}, side=\"{m.pick('top', 'front', '-x')}\")",
        lambda: f".greeble({m.u(.05, .15)}, {m.u(.01, .04)}, side=\"{m.pick('top', 'front', 'all')}\")", lambda: f".grooves(every={m.u(.04, .15)}, axis=\"{m.pick('x', 'y', 'z')}\")", lambda: f".offset({m.pick('.01', '-.005', '.03')})", lambda: f".follow(path.arc(.5, 0, {m.pick(60, 180)}))",
        lambda: ".lattice(lambda x, y, z: (.1 * z * z, 0, .05 * x))", lambda: f".remesh({m.u(.02, .06)})", lambda: f".remesh(voxel={m.u(.01, .03)})", lambda: ".mend()", lambda: f".fit(height={m.u(.2, 1.5)})", lambda: ".trim(0, .25)")()
def carve(m, body):
    """One step of a sculptor on it."""
    return body + m.pick(lambda: f".weather(\"{m.pick('stone', 'wood', 'metal', 'clay')}\", age={m.u(.1, 1)}, {m.seed()})", lambda: ".worn()", lambda: f".chips({m.pick(5, 20, 60)})", lambda: f".snap(({m.u(-.1, .2)}, 0, {m.u(.1, .4)}), ({m.pick(1, 0)}, .2, 1){m.some(.4, 'grain=' + chr(34) + 'x' + chr(34))})",
        lambda: f".drips(n={m.pick(5, 14)}{m.some(.4, 'pool=.05')})", lambda: ".tooled()", lambda: ".pits()", lambda: ".cracks()", lambda: ".dents()", lambda: f".push({field(m)} * .004)", lambda: f".mark(\"low\", {field(m)})", lambda: ".burst()")()

# ---- paint
def stuff(m):
    if m.p(.7): return f"tex.like(\"{m.a('like')}\"{m.some(.3, 'color=' + m.color())}{m.some(.3, f'wear={m.u(0, 1)}')}{m.some(.2, f'dirt={m.u(0, 1)}')}{m.some(.15, 'damp=.6')}{m.some(.1, 'rust=.6')}{m.some(.1, 'scale=.5')})" + (f".add({layer(m)})" if m.p(.35) else "")
    return m.pick(lambda: "[" + ", ".join(layer(m, i) for i in range(m.pick(1, 2, 3))) + "]", lambda: f"tex.mat({layer(m, 0)}, {layer(m)})", lambda: f"tex.hologram({m.color()}{m.some(.4, 'cells=.05')})")()
def layer(m, i=1):
    if i and m.p(.3): return m.pick(lambda: f"tex.print(\"{m.a('print')}\"{m.some(.4, 'words=[' + chr(34) + 'PEACHES' + chr(34) + ']')})", lambda: "tex.age(age=.7, moss=.3)", lambda: "tex.engrave(family=\"rose\")",
        lambda: "tex.seam([(-.2, -.2, .2), (0, -.2, .2), (.2, -.2, .2)])", lambda: "tex.inlay([(-.2, -.2, .2), (.2, -.2, .2)], metal=\"gold\")")()
    return f"tex.layer(color={m.pick(m.color(), f'tex.ramp({field(m)}, [{m.color()}, {m.color()}, {m.color()}])')}, rough={m.pick(m.u(.05, 1), f'.4 + .3 * {field(m)}')}{m.some(.4, 'metal=1')}{m.some(.4, f'height={field(m)} * .001')}{m.some(.8 if i else 0, f'mask={field(m)}.step({m.u(0, .5)}, {m.u(.5, 1)})')}{m.some(.1, 'glow=' + m.color())}{m.some(.08, f'alpha={field(m)}.step(.3, .35)')})"
def finish(m, a, mats, kind=""):
    """How an asset ends: paint, then done()."""
    mats = [x for x in dict.fromkeys(mats)]
    if mats and m.p(.65):
        rest = m.some(.15, 'light=True') + m.some(.12, 'lightmap=True') + m.some(.12, 'uv="box"' if 0 else 'grain=2') + m.some(.12, "out=\"" + m.pick("png", "both", "png16", "dds") + "\"") + m.some(.1, f"over=[{layer(m)}]") + (f", sets={{\"Head\": [\"{mats[0]}\"]}}" if len(mats) > 1 and m.p(.15) else "")
        m.say(f"{a}.texture({{{', '.join(f'{chr(34)}{x}{chr(34)}: {stuff(m)}' for x in mats)}}}, size={m.pick(256, 256, 512)}{rest})")
    elif mats and m.p(.4): m.say(f"tex.cover(\"{mats[0]}\", \"{m.a('cover')}\"{m.some(.3, 'over=[tex.over(' + chr(34) + 'turf' + chr(34) + ', up=(.5, .8))]')}{m.some(.2, 'rain=.7')})")
    elif mats and m.p(.4): m.say(f"material(\"{mats[0]}\", like=\"{m.a('material')}\")")
    if m.p(.12): m.say(f"{a}.used({at(m)}, r=.05)")
    if m.p(.1): m.say(f"{a}.spill(\"Blood\", at=(0, 0, 1), {m.seed()})")
    if m.p(.12): m.say(f"{a}.socket(\"Lamp\", {at(m)})")
    said = [x for x in (m.pick('lods="auto"', "lods=[.5, .2]") if m.p(.35) else "", f'collide="{m.pick("hull", "boxes", "mesh", "none", "convex", "box", "ball", "capsule")}"' if m.p(.5) else "", f"shatter=shatter({m.pick(3, 6, 12)}, seed={m.pick(1, 2)}{m.some(.3, 'mat=' + chr(34) + 'Fracture' + chr(34))})" if m.p(.15) else "", f"tris={m.pick(500, 2000, 8000)}" if m.p(.2) else "", "full=True" if m.p(.05) else "") if x]
    m.say(f"{a}.done({', '.join(said)})")
def asset(m, parts, big=1, name="Thing"):
    a, n = m.new("a"), "SM_" + m.new(name); mats = []
    m.say(f'{a} = Asset("{n}")')
    for expr, mat in parts:
        if mat: m.say(f'{a}.add({expr}, "{mat}")'); mats.append(mat)
        else: m.say(f"{a}.add({expr})")
    finish(m, a, mats); m.things.append((a, n, big))
def own(m, sculpted=False):
    body = base(m)
    for _ in range(m.pick(0, 1, 1, 2, 3)): body = work(m, body)
    if sculpted:
        for _ in range(m.pick(1, 1, 2)): body = carve(m, body)
    return body, m.r.choice(WORDS) + m.pick("", "", "Two")

# ---- features: each says lines, and leaves what it made in m.things
def f_solids(m): asset(m, [own(m) for _ in range(m.pick(1, 2, 3))])
def f_sculpt(m): asset(m, [own(m, True)])
def f_asset(m):
    a, n = m.new("a"), "SM_" + m.new("Bits"); m.say(f'{a} = Asset("{n}")'); mats = []
    for _ in range(m.pick(2, 3, 4)):
        w = m.r.choice(WORDS); mats.append(w)
        m.say(f"{a}." + m.pick(f'box((.4, .3, .2), {at(m)}, "{w}")', f'span((-.2, -.2, 0), (.2, .1, .3), "{w}")', f'sheet(rr(.5, .3, .05), [rect(-.05, -.05, .05, .05)], .03, "{w}", {at(m)})', f'lathe([(0, 0), (.1, 0), (.05, .2), (0, .2)], "{w}", {at(m)})', f'tube([(0, 0, 0), (.2, 0, .3)], .02, "{w}")',
            f'ply(.4, .5, .012, "{w}", bend=lambda x, y: x * x)', f'bolt({at(m)}, r=.02, mat="{w}")', f'loft([[(-.1, -.1, 0), (.1, -.1, 0), (0, .1, 0)], [(-.1, -.1, .4), (.1, -.1, .4), (0, .1, .4)]], "{w}")'))
    finish(m, a, mats); m.things.append((a, n, 1))
KITS = {
    "metalwork": lambda m: m.pick(lambda: f'forge.hinge("{m.pick("strap", "butt", "leaf")}", open={m.pick(0, 60)})', lambda: f'forge.hasp(lock="{m.pick("padlock", "pin", "none")}")', lambda: f'forge.handle("{m.pick("drop", "ring", "bail", "bar", "leather")}")', lambda: "forge.keyhole()", lambda: 'forge.dial(name="PSI")', lambda: "forge.clock()",
        lambda: f'forge.knob("{m.pick("fluted", "knurled", "pointer", "wing")}")', lambda: 'forge.switch("ON")', lambda: 'forge.chimney("onion")', lambda: "forge.burner()", lambda: "forge.cage()", lambda: f'forge.carving("{m.pick("panel", "crest", "rosette", "drop", "frieze", "corner", "leaf")}")', lambda: f'forge.column("{m.pick("round", "vase", "twist", "fluted")}")',
        lambda: 'forge.nameplate("ACME\\nNo 4")', lambda: "forge.strap(path.spline([(0, 0, 0), (.2, 0, .05), (.4, 0, 0)], 12), buckle=.5)", lambda: f"forge.boards((1, 2){m.some(.4, 'battens=2')}{m.some(.3, 'broken=.4')}{m.some(.3, 'worn=.9')}{m.some(.2, 'crooked=.6')})", lambda: f"forge.chest((.6, .4, .3), open={m.pick(0, 60, 110)}{m.some(.4, 'broken=.3')}{m.some(.4, 'lock=' + chr(34) + 'padlock' + chr(34))})",
        lambda: "forge.typebars()", lambda: f'forge.ornament("{m.a("ornament")}")', lambda: "forge.wing()", lambda: "forge.medallion()", lambda: "forge.tassel()", lambda: "forge.quiver()", lambda: "forge.pouch()", lambda: 'forge.scabbard(forge.sword("arming"))', lambda: "forge.flask()", lambda: f'forge.blade("{m.pick("horn", "thorn", "leaf", "flame", "sickle", "feather", "crescent", "spike")}", .3, bend=30)')(),
    "weapons": lambda m: m.pick(lambda: (lambda k: f'forge.{k}("{m.a("arm:" + k)}"{m.some(.4, "dress=" + chr(34) + m.pick("fine", "ornate") + chr(34)) if k not in ("sword",) else ""})')(m.pick(*[k[4:] for k in m.of if k.startswith("arm:") and m.of[k]])), lambda: f'forge.gun("{m.a("gun")}")', lambda: f"forge.staff(\"{m.a('arm:staff')}\")")(),
    "worldkits": lambda m: m.pick(lambda: f'world.wall("{m.a("wall")}", length=4, height=3, age={m.u(0, .9)}{m.some(.4, "door=True")}{m.some(.3, "window=(2.6, 1, 1.2, .9)")}{m.some(.3, "arch=True")}{m.some(.2, "gable=1.5")}, {m.seed()})', lambda: f"world.arch({m.u(1.5, 4)})", lambda: f'world.column("{m.pick("doric", "tuscan", "square", "twisted")}", age={m.u(0, .8)})',
        lambda: f'world.stairs("{m.pick("stone", "wood", "spiral")}", height={m.u(1, 3)})', lambda: f'world.roof("{m.pick("slate", "shingle", "clay")}", age={m.u(0, .8)})', lambda: f'world.floor("{m.pick("flagstone", "cobble", "planks")}")', lambda: f'world.fence("{m.a("fence")}", age={m.u(0, .8)})', lambda: "world.goods()",
        lambda: f'world.prop("{m.a("prop")}", age={m.u(0, .9)}, {m.seed()})', lambda: f'world.sign({m.pick(chr(34) + "BAR" + chr(34), chr(34) + "MOTEL 6" + chr(34), chr(34) + "MILL|HARBOUR 3" + chr(34) + ", post=2.7")})', lambda: f"world.paving(4, kind=\"{m.pick('rings', 'squares', 'flags')}\")", lambda: f"world.kit([world.arch(2), world.column().move((3, 0, 0))])")(),
    "buildings": lambda m: m.pick(lambda: f'world.house("{m.pick("timber", "stone", "brick", "plaster")}", storeys={m.pick(1, 2, 3)}, roof="{m.pick("slate", "shingle", "clay")}", front="{m.pick("gable", "eaves")}"{m.some(.3, "shop=True")}{m.some(.3, "lit=.4")}, {m.seed()})', lambda: f"world.portal({m.u(4, 12, 1)}{m.some(.3, 'open=True')}{m.some(.3, 'point=.5')})", lambda: "world.window(4)", lambda: f'world.tower({m.u(10, 25, 0)}, roof="{m.pick("spire", "crown", "battlements", "flat")}"{m.some(.3, "lit=.3")})',
        lambda: "world.aqueduct(40, 12)", lambda: f'world.pier("{m.pick("pier", "pinnacle")}")', lambda: "world.temple(5)", lambda: "world.castle(40, towers=8)")(),
    "ruins": lambda m: f"world.ruin({m.pick(KITS['worldkits'], KITS['buildings'])(m)}, gone={m.u(.1, .7)}{m.some(.4, 'tilt=6')}{m.some(.4, 'sunk=.4')}{m.some(.3, 'rubble=0')}, {m.seed()})",
    "plants": lambda m: m.pick(lambda: f'world.tree("{m.pick(*[t for t in m.of["tree"] if t != "giant"])}", height={m.u(3, 9, 1)}, tris={m.pick(6000, 15000)}, {m.seed()}{m.some(.2, "heart=.4")}{m.some(.2, "roots=1")}{m.some(.2, "leaves=.3")})', lambda: f'world.plant("{m.a("plant")}", {m.seed()})', lambda: f"world.ivy(solid.box((1, .3, 2), at=(0, 0, 1)), n=4, {m.seed()})")(),
    "furniture": lambda m: (lambda s: m.pick(lambda: f'room.chair("{s}", "{m.pick("chair", "armchair", "stool", "bench", "office")}"', lambda: f'room.sofa("{s}"', lambda: f'room.table("{s}", "{m.pick("dining", "round", "side", "coffee", "counter")}"', lambda: f'room.desk("{s}", "{m.pick("writing", "work")}"', lambda: f'room.shelf("{s}", "{m.pick("bookcase", "wall", "rack")}"', lambda: f'room.cupboard("{s}", "{m.pick("wardrobe", "cabinet", "drawers", "locker", "chest")}", open={m.pick(0, .5, 1)}',
        lambda: f'room.bed("{s}", "{m.pick("double", "single", "bunk", "pallet")}"', lambda: f'room.lamp("{s}", "{m.pick("table", "floor", "ceiling", "wall", "candle", "lantern")}"', lambda: f'room.rug("{s}", "{m.pick("woven", "plain", "round", "hide")}"', lambda: f'room.kitchen("{s}", units=[{", ".join(chr(34) + m.pick("base", "drawers", "sink", "stove", "tall", "fridge", "wall", "hood", "gap") + chr(34) for _ in range(3))}]', lambda: f'room.things("{s}", "{m.a("things")}"')()
        + f", age={m.u(0, .9)}{m.some(.3, 'color=' + m.color())}, {m.seed()}, detail=\"{m.pick('low', 'mid')}\")")(m.pick("modern", "medieval", "worn", "scifi")),
    "roomparts": lambda m: (lambda s: m.pick(lambda: f'room.wall("{s}", "{m.pick("solid", "door", "window")}"{m.some(.4, "of=" + chr(34) + m.pick("timber", "stone", "plaster", "panelled", "brick", "tile", "panel", "papered") + chr(34))}, length={m.pick(2, 4)}, age={m.u(0, .9)})', lambda: f'room.door("{s}", "{m.pick("plank", "bars", "flush", "glazed", "slide")}")', lambda: f'room.window("{s}", "{m.pick("leaded", "barred", "casement", "sash", "slit")}")', lambda: f'room.floor("{s}")', lambda: f'room.ceiling("{s}", z=3)' if 0 else f'room.ceiling("{s}")', lambda: f'room.corner("{s}")')())(m.pick("modern", "medieval", "worn", "scifi")),
    "goods": lambda m: (lambda g: f'room.goods("{g}"{m.some(.6, "state=" + chr(34) + m.r.choice(m.of["states"](g)) + chr(34))}{m.some(.2, "scale=2")}, {m.seed()})')(m.a(m.pick(*[k for k in m.of if k.startswith("goods:")]))),
    "vehicles": lambda m: f'forge.vehicle("{m.a("vehicle")}", state="{m.pick("clean", "dirty", "wrecked")}", tris={m.pick(8000, 20000)}, texture={m.pick(512, 512, 1024)}{m.some(.4, "color=" + m.color())}, {m.seed()})',
    "robots": lambda m: f'forge.robot("{m.a("robot")}", tris=31000)',
    "rails": lambda m: f'forge.rails([(0, 0, 0), (0, 12, 0)], kind="{m.pick("wood", "concrete", "mine")}", state="{m.pick("clean", "dirty", "wrecked")}", texture=512, part=({m.pick("0, 12", "2, 9")}))'}
def kit(k):
    def f(m):
        how, expr = m.r.random(), KITS[k](m); big = {"buildings": 12, "ruins": 10, "vehicles": 6, "plants": 5, "worldkits": 4, "rails": 12, "furniture": 1.6, "robots": 4}.get(k, 1)
        if k in ("furniture", "roomparts", "goods") and how < .55:
            v, n = m.new("b"), m.new("Piece"); m.say(f'{v} = room.build("{n}", {expr}, at={m.pick("(0, 0, 0)", f"[(0, 0, 0), ({big + 1}, 0, 0, 90)]", "None")}, size=512{m.some(.15, "parts=False")}{m.some(.15, "lods=False")})')
            return
        a, n = m.new("a"), "SM_" + m.new("Kit"); kv = m.new("k"); m.say(f"{kv} = {expr}", f'{a} = Asset("{n}")', f"{a}.add({kv}{m.some(.2, f'at={at(m)}, rot=(0, 0, 30)')})")
        mats = []
        if m.p(.25): b, w = own(m); m.say(f'{a}.add({b}, "{w}")'); mats.append(w)
        if m.p(.2) and k not in ("vehicles", "robots", "rails"): m.say(f"{a}.add({KITS[m.pick('metalwork', 'goods', 'worldkits', 'furniture')](m)}, at=({big}, 0, 0))")
        if k in ("furniture", "roomparts", "goods") and m.p(.7): m.say(f"{a}.texture({kv}.paint(){' | {' + chr(34) + mats[0] + chr(34) + ': ' + stuff(m) + '}' if mats else ''}, size=512).done({m.pick('', 'lods=' + chr(34) + 'auto' + chr(34), 'collide=' + chr(34) + 'convex' + chr(34))})")
        elif k == "weapons" and m.p(.6) and not mats: m.say(f"{a}.texture(forge.paint({kv}{f", wear={m.u(0, 1)}" if "gun(" not in expr else ""}), size=512).done({m.pick('', 'lods=[.4, .12]')})")
        elif k in ("metalwork", "worldkits", "plants", "buildings", "ruins") and m.p(.45):
            m.say(f"{a}.texture({{n: tex.like(\"{m.a('like')}\"{m.some(.4, 'color=' + m.color())}) for n in {kv}.mats()}}{' | {' + chr(34) + mats[0] + chr(34) + ': ' + stuff(m) + '}' if mats else ''}, size=512).done({m.pick('', 'lods=' + chr(34) + 'auto' + chr(34), 'collide=' + chr(34) + 'mesh' + chr(34))})")
        elif k in ("vehicles", "robots", "rails"): m.say(f"{a}.done({m.pick('', 'collide=' + chr(34) + 'hull' + chr(34), 'lods=[.5, .2]', 'collide=' + chr(34) + 'convex' + chr(34))})")
        else: finish(m, a, mats)
        m.things.append((a, n, big))
    return f
def f_vehicle(m):
    k = m.a("vehicle"); f, n = m.new("f"), "SK_" + m.new("Car")
    m.say(f'{f} = Figure("{n}")', f'{f}.vehicle("{k}", state="{m.pick("clean", "dirty", "wrecked")}", tris={m.pick(8000, 20000)}, texture={m.pick(512, 1024)}{m.some(.4, "color=" + m.color())}, {m.seed()})'); m.figures.append((f, n))
def f_stock(m):
    on = m.pick(lambda: '"crate"', lambda: '"basket"', lambda: '"bowl"', lambda: '"plate"', lambda: '"pot"', lambda: "(1, .5, .4)", lambda: f'room.shelf("{m.pick("modern", "medieval", "worn", "scifi")}", "{m.pick("bookcase", "wall", "rack")}")', lambda: f'room.table("{m.pick("modern", "medieval", "worn", "scifi")}")', lambda: 'room.cupboard("worn", "cabinet", open=1)')()
    m.say(f'room.stock("{m.new("Shop")}", {on}, "{m.pick(m.a("stock"), m.a(m.pick(*[k for k in m.of if k.startswith("goods:")])))}", at=({m.u(-3, 3)}, {m.u(-3, 3)}, 0), full={m.u(.3, 1)}{m.some(.4, "how=" + chr(34) + m.pick("rows", "loose", "heap") + chr(34))}{m.some(.3, "state=" + chr(34) + "old" + chr(34))}, {m.seed()}, size=512{m.some(.3, "lods=False")})')
def f_wholeroom(m): m.say(f'room.whole("{m.a("room")}", size=(8, 6), {m.seed()}, pictures=512, detail="low"{m.some(.3, "name=" + chr(34) + m.new("Den") + chr(34))})'); m.level = True
def f_pieces(m):
    k = m.new("k"); st = m.pick("castle", "station", "townhouse")
    m.say(f'{k} = world.pieces("{m.new("Keep")}", "{st}", texel=256, pieces="used", age={m.u(0, 1)}, {m.seed()})', f'{k}.build(["####", "####", "#S##", "####"], storeys={m.pick(1, 2)}, doors=[(1, 0, "s")], windows={m.u(0, 1)}, roof="{m.pick("gable", "hip", "flat", "none") if st != "station" else m.pick("flat", "none")}")')
    if m.p(.4) and st != "townhouse":
        a, n = m.new("a"), "SM_" + m.new("Shrine"); b, w = own(m)
        m.say(f'{a} = Asset("{n}")', f'{a}.add({k}.shape("Wall"))', f'{a}.add({b}.move((2, 0, 1)), "{w}")', f"{a}.done()", f'{k}.own("Shrine", {a}, like="Wall")', f'{k}.put("Shrine", (6, 0), side="s")'); m.things.append((a, n, 4))
    m.level = True
def f_bigrock(m):
    a, n = m.new("a"), "SM_" + m.new("Tor"); w = m.new("Cliff"); m.say(f'{a} = Asset("{n}")', f'{a}.add(world.rock({m.u(20, 90, 0)}, "{m.a("rock")}", fine=70, {m.seed()}), "{w}")')
    if m.p(.7): m.say(f'tex.cover("{w}", "{m.a("cover")}"{m.some(.3, "rain=.7")}{m.some(.3, "green=.8")})')
    m.say(f"{a}.done({m.pick('', 'tris=20000', 'lods=' + chr(34) + 'auto' + chr(34), 'collide=' + chr(34) + 'mesh' + chr(34))})"); m.things.append((a, n, 30))
def land(m, roads=False):
    if m.place: return m.place
    a, n, t, w = m.new("a"), "SM_" + m.new("Land"), m.new("land"), m.new("Land"); wide = m.pick(80, 120, 200); streams = m.p(.5)
    opts = (", streams=[(20, 25)]" if streams else "") + m.some(.25, "pools=[(-20, 10, 6)]") + m.some(.3, "pads=[(0, 0, 8)]") + m.some(.2, "lake=1") + m.some(.25, "paths=[[(-30, -30), (0, -10), (30, -25)]]")
    if roads: opts += ', roads=[{"at": [(-%d, -10), (0, 0), (%d, 12)], "kind": "%s"%s}%s]' % (wide * .45, wide * .45, m.pick("asphalt", "street", "cobble", "lane", "gravel", "track", "path", "rail", "wall", "fence"), m.some(.3, '"find": True'), m.some(.5, '{"at": (0, 0), "kind": "%s", "size": %d, "seed": 2}' % (m.pick("town", "square"), m.pick(50, 70))))
    m.say(f'{t} = world.terrain({wide}, {m.u(3, 14, 0)}, "{m.a("terrain")}", {m.seed()}, res=257, tris=8000{opts})', f'{a} = Asset("{n}"); {a}.add({t}, "{w}")')
    m.say(m.pick(f'tex.cover("{w}", "{m.pick("valley", "alpine", "forest", m.a("cover"))}")', f'{a}.texture({{"{w}": tex.like("land", kind="{m.pick("temperate", "alpine", "desert", "coast", "volcanic")}")}}, size=512)'), f"{a}.done({m.pick('', 'collide=' + chr(34) + 'mesh' + chr(34))})")
    p = m.new("p"); m.place = (p, t, a, roads); extra = []
    if roads: r = m.new("a"); extra.append(r); m.say(f'{r} = Asset("SM_{m.new("Roads")}"); {r}.add(world.roads({t}, seed=1)); {r}.done({m.pick("", "lods=" + chr(34) + "auto" + chr(34))})')
    if streams or "pools" in opts or "lake" in opts: r = m.new("a"); extra.append(r); m.say(f'{r} = Asset("SM_{m.new("Water")}"); {r}.add(world.water({t})); {r}.done(collide="none")', *([f'tex.water("Water", like="{m.pick("stream", "turquoise", "milky", "sea", "dark", "swamp")}")'] if m.p(.4) else []))
    m.say(f"{p} = world.place({a}, eye=(0, -{wide // 3}), look=(0, 10){m.some(.4, 'wild=0')}{m.some(.3, 'up=6')})", *[f"{p}.put({x})" for x in extra]); m.level = True
    return m.place
def f_land(m): land(m)
def f_roads(m):
    p = land(m, True)[0]
    if m.things and m.p(.6): a = m.r.choice(m.things)[0]; m.say(f"{p}.town([{a}], lamps={a}, {m.seed()})" if m.p(.5) and "town" in "".join(m.lines[-8:]) else f"{p}.row([{a}, {a}], [(-20, 5), (20, 14)]{m.some(.5, 'wide=9')})")
def f_strewn(m):
    p, _, _, _ = land(m)
    for a, _, big in m.things[-3:] or []: m.say(m.pick(f"{p}.put({a}, at=({m.u(-25, 25, 1)}, {m.u(-15, 25, 1)}){m.some(.4, f'yaw={m.u(-180, 180, 0)}')}{m.some(.3, 'sink=.2')}{m.some(.3, 'lean=.6')})", f"{p}.strew({a}, n={m.pick(5, 40)}, {m.seed()}{m.some(.4, 'scale=(.5, 1.5)')}{m.some(.3, 'clump=.6')}{m.some(.3, 'slope=(0, 30)')}{m.some(.2, 'tumble=True')})"))
def f_weather(m):
    p, _, _, _ = land(m); k = m.pick("fair", "cumulus", "towering", "dawn", "dusk", "torn", "overcast", "storm", "clear", "night")
    m.say(f'{p}.sky("{k}", sun=({m.u(-180, 180, 0)}, {m.u(1, 70, 0)}){m.some(.6, "air=" + chr(34) + m.pick("clear", "soft", "misty", "valley", "sea") + chr(34))}{m.some(.3, "ranges=2")})')
    if m.p(.6): m.say(f"{p}.rain({m.u(.1, 1)})")
    if m.p(.4): m.say(f"{p}.mist((0, 5), r=12)")
    m.shots.append(m.pick("", ', effects=[{"kind": "%s"}]' % m.pick("rain", "snow", "leaves", "dust", "ash")))
def f_cave(m):
    n = m.new("Den"); c = m.new("c")
    m.say(m.pick(f'{c} = cave.natural("{n}", {m.seed()}, long=20, rooms=1, sides={m.pick(0, 1)}, fine=.3{m.some(.3, "water=-1")})', f'{c} = cave.mine("{n}", {m.seed()}, long=20, rooms=1, sides={m.pick(0, 1)}, fine=.3{m.some(.3, "lamps=0")})', f'{c} = cave.dungeon("{n}", plan=["#####", "#C..#", "#.D.#", "#E###"], age={m.u(0, 1)})')); m.level = True
def f_ground(m):
    a, n = m.new("a"), "SM_" + m.new("Patch"); press = m.pick('[{"boot": [(-1, 0), (1, 0)]}]', '[{"cart": [(-1.4, 0), (1.4, .3)]}]', "[solid.ball(.3, at=(0, 0, .2))]", '[{"boot": [(-1, .5, 30)]}, solid.box((.4, .3, .3), at=(.6, 0, .1))]')
    m.say(f'{a} = Asset("{n}"); {a}.add(world.ground("{m.a("ground")}", size=(3, 3), wet={m.u(0, 1)}, pressed={press}{m.some(.4, "water=-.03")}, tris=8000, {m.seed()})); {a}.done(collide="mesh")'); m.things.append((a, n, 3)) if not m.place else None
def f_falls(m):
    a, n = m.new("a"), "SM_" + m.new("Fall"); m.say(f'{a} = Asset("{n}"); {a}.add({m.pick("world.falls(height=8, width=2)", "world.terraces(width=8, run=6, drop=2, n=6)", "world.falls(on=world.stairs(height=2, width=4))", "world.falls(on=world.rock(30, " + chr(34) + "wall" + chr(34) + ", fine=60), width=4)")}); {a}.done(collide="none"{m.some(.3, "lods=[.5]")})'); m.things.append((a, n, 8))
def f_shoal(m): a, n = m.new("a"), "SM_" + m.new("Shoal"); m.say(f'{a} = Asset("{n}"); {a}.add({m.pick("world.shoal(" + chr(34) + "sardine" + chr(34) + ", many=60)", "world.fish(" + chr(34) + "trout" + chr(34) + ")", "forge.insect(" + chr(34) + "beetle" + chr(34) + ")")}); {a}.done()'); m.things.append((a, n, 2))
# what is done with what is there
def one(m):
    if not m.things: m.pick(f_solids, f_asset, kit("goods"), kit("metalwork"))(m)
    return m.r.choice(m.things) if m.things else (f_asset(m), m.things[-1])[1]
def f_stages(m):
    a, n, _ = one(m); k = m.pick("damage", "build", "age", "fire", "season", "open", "fill"); mats = re.findall(r'"([A-Z]\w+)"\)', "\n".join(x for x in m.lines if x.startswith(a + ".add")))
    if k in ("open", "fill") and not mats: k = m.pick("damage", "build", "age", "fire", "season")
    m.say(f'{a}.stages("{k}"{m.some(.5, m.seed())}' + ({"open": f', what="{mats[0] if mats else ""}"{m.some(.5, "slide=(0, .4, 0)")}', "fill": f', what="{mats[0] if mats else ""}"', "damage": m.some(.4, "much=2") + m.some(.3, "rubble=0"), "build": m.some(.5, "steps=3")}.get(k, "")) + (", clip=True" if k in ("damage", "build", "open") and m.p(.4) else "") + ")")
def f_far(m):
    a, n, _ = one(m); f = m.new("Far")
    if m.figures and m.p(.4): x, _ = m.figures[-1]; return m.say(m.pick(f'far.impostor({x}, views=6, size=512)', f'far.turning({x}, sides=4, frames=2, clip="drive", size=512)' if 0 else f"far.cards({x}, size=512)"))
    m.say(m.pick(f"far.impostor({a}, views={m.pick(6, 8)}, size=512{m.some(.3, 'below=True')})", f"far.cards({a}, size=512{m.some(.5, 'top=True')})", f"far.turning({a}, sides=8, size=512)", f'far.whole("SM_{f}", [({a}, (0, 0, 0)), ({a}, (9, 0, 0), 45, 1.2)], size=512)'))
def f_decals(m):
    a, n, big = one(m); k = m.pick(*[x[5:] for x in m.of if x.startswith("mark:") and m.of[x]], "paint", "slime", "mud", "puddle", "writing", "own"); d, t = m.new("d"), "T_" + m.new("Marks")
    like = f', like="{m.a("mark:" + k)}"' if m.of.get("mark:" + k) else ""
    m.say(f'{d} = tex.decal("{t}", "{k}"{like}{", text=" + chr(34) + "HELP" + chr(34) if k in ("writing", "poster") else ""}{", mat=" + stuff(m) if k == "own" else ""}, n={m.pick(1, 4)}, size=512, age={m.u(0, 1)}, {m.seed()})')
    if not m.place: m.say(f"put({a}, (0, 0, 0))")
    m.say(m.pick(f"put({d}, at=(0, -{m.u(.1, 1)}, {m.u(.1, 1)}){m.some(.4, 'turn=30')}{m.some(.3, 'wide=.5')})", f'put({d}, n={m.pick(3, 12)}, where="{m.pick("any", "floor", "wall", "ceiling", "foot", "under")}", on={a})', f"put({d}, along=[(-.4, -.2), (0, 0), (.4, .2)])", f"put({d}, at=(0, 0, 1), way=(0, 0, -1), n=5, round=.4)")); m.level = True
def f_physics(m):
    a, n, big = one(m); g = m.new("s")
    m.say(m.pick(lambda: f"physics.drop({a}, at=(0, 0, {big + 1}), rot=(20, 10, 0))", lambda: f"physics.pile({a}, n={m.pick(3, 8)}, at=(0, 0, 0), {m.seed()})", lambda: f"physics.scatter({a}, n=5, wide={big * 4}{m.some(.4, 'tumble=True')})", lambda: f"put({a}, (0, 0, .5)); physics.settle([{a}], push={{{a}: (1, 0, 0)}})",
        lambda: f'{g} = physics.sim("{m.new("Falls")}", seconds=1.5{m.some(.2, "water=.4")}); {g}.add({a}, at=(0, 0, {big + .5}), rot=(20, 10, 0){m.some(.5, "breaks=3")})' + m.pick("", f'; {g}.blast((0, 0, 0), speed=6)', f'; {g}.rope("{n}", (0, 0, {big}), (0, 0, {big * 3}), rope=.02)', f'; {g}.hinge("{n}", at=(0, 0, 1), axis="y")'))())
def f_ivy(m):
    b, w = own(m); a, n, v = m.new("a"), "SM_" + m.new("Grown"), m.new("s"); m.say(f"{v} = {b}", f'{a} = Asset("{n}")', f'{a}.add({v}, "{w}")', f"{a}.add(world.ivy(on={v}, height={m.u(.3, 1)}, width=.5, n=3))"); finish(m, a, [w]); m.things.append((a, n, 1))
def f_materials(m):
    a, n, _ = one(m); words = [x for x in re.findall(r'"([A-Z][a-zA-Z]+)"', "\n".join(m.lines)) if not x.startswith(("SM_", "SK_", "T_"))]
    for w in m.r.sample(words, min(len(words), m.pick(1, 2))): m.say(m.pick(f'material("{w}", like="{m.a("material")}"{m.some(.2, "coat=.8")}{m.some(.1, "cut=.5")})', f'material("{w}", glow={m.color()}, power=8{m.some(.6, "live=" + chr(34) + m.pick("blink", "strobe", "pulse", "flicker") + chr(34))})', f'material("{w}", glass=1, ior=1.4, depth=.3)', f'tex.cover("{w}", "{m.a("cover")}")'))
def f_tiles(m): m.say(f'tex.tile("T_{m.new("Tile")}", {stuff(m)}, size={m.pick(256, 512)}, metres={m.pick(1, 2, .5)})')
def f_effects(m):
    k = m.a("effect"); e = m.new("Fx"); one(m)
    need = {"beam": "at=[-.6, 0, .5], to=[.6, 0, .8]", "lightning": "at=[-.6, 0, .5], to=[.6, 0, .8]", "stream": "path=[[0, 0, 1.2], [.1, 0, .6], [0, .1, 0]]", "trail": f'on="{m.things[-1][1]}"', "water": "at=[-.6, 0, .5], to=[.6, 0, .8]"}.get(k, "")
    if k == "trail": k, need = "aura", ""
    m.say(f'effect("{e}", "{k}"{", " + need if need else ""}{m.some(.4, "color=" + chr(34) + m.pick("fire", "blood", "holy", "frost", "arcane", "poison", "void") + chr(34)) if k not in ("leaves", "petals", "feathers", "ash", "snow", "rain", "dust", "explosion", "muzzle", "splash") else ""}{m.some(.3, "mood=" + chr(34) + m.pick("calm", "alive", "wild") + chr(34))}, {m.seed()})'); m.shots.append(f', effects="{e}"')
def f_air(m): one(m); m.shots.append(m.pick(', mood="%s"' % m.pick("saint", "hero", "forge", "moonlit", "crypt", "battle"), ", haze=.3", ', motes="%s"' % m.pick("embers", "sparks", "dust", "ash", "snow"), ', rays="%s"' % m.pick("window", "slats", "leaves"), ', smoke={"from": [0, 0, .5], "kind": "%s", "size": 1}' % m.pick("incense", "smoke", "steam", "fire", "torch", "dust"), ', grade="noir", vignette=.6', ', light="%s"' % m.pick("day", "icon", "night", "crypt", "even"), ', sky="%s"' % m.pick("dusk", "storm", "night", "clear"), ', floor="shadow"', ', relief=True', ", halo=True"))
def f_sheet(m):
    one(m); names = ", ".join(f'"{n}"' for _, n, _ in m.things[-3:]); k = m.pick("icons", "cards", "tiles", "map", "icons")
    more = m.some(.3, '"frame": "%s"' % m.pick("square", "circle", "hex", "shield", "diamond")) + m.some(.3, '"outline": True') + m.some(.4, '"pixel": ' + m.pick("8", '"gameboy"', '"pico8"')) + m.some(.2, '"apart": True')
    m.shots.append({"icons": f', set={{"kind": "icons"{more}}}, of=[{names}], size={m.pick(32, 64)}', "cards": f', set="cards", of=[{names}]', "tiles": f', set={{"kind": "tiles", "cell": 1, "grid": "{m.pick("iso", "square", "hex")}"}}, of=[{names}], size=[64, 32]', "map": f', set={{"kind": "map", "style": "{m.pick("drawn", "real", "plan")}"}}, size=128'}[k])
    if k == "map" and not m.level: m.say(f"put({m.things[-1][0]}, (0, 0, 0))")
def f_guide(m):
    t = m.pick(*m.of["guide"]); m.say(*t.rstrip("\n").split("\n")); m.level = True
FEATURES = {"solids": f_solids, "sculpt": f_sculpt, "asset": f_asset, **{k: kit(k) for k in KITS}, "vehicle": f_vehicle, "stock": f_stock, "wholeroom": f_wholeroom, "pieces": f_pieces, "bigrock": f_bigrock, "land": f_land, "roads": f_roads, "cave": f_cave, "ground": f_ground, "falls": f_falls, "shoal": f_shoal,
    "ivy": f_ivy, "guide": f_guide, "strewn": f_strewn, "stages": f_stages, "far": f_far, "decals": f_decals, "physics": f_physics, "materials": f_materials, "tiles": f_tiles, "weather": f_weather, "effects": f_effects, "air": f_air, "sheet": f_sheet}
LATER = "strewn stages far decals physics materials tiles weather effects air sheet".split()          # they work on what the others made
LOOKS = "real lowpoly painted toon clay paper voxel retro".split()
WAYS = ["unreal", "unreal", "godot", "godot", "web", "together", "small"]
def recipe(seed, of, pair=None):
    """A seed's recipe: (text with how it is asked in its first line, that how)."""
    r = random.Random(seed); names = list(FEATURES)
    looks = r.choice(LOOKS); usual = [names[seed * 7919 % len(names)], names[(seed * 7919 // len(names) + seed) % len(names)]]
    want = list(dict.fromkeys((pair or usual) + r.sample(names, r.choice([0, 0, 1, 1, 2]))))
    if "guide" in want: want = ["guide"] + [x for x in want if x in LATER][:2]
    want.sort(key=lambda x: x in LATER); m = Made(r, of); toml = r.random() < .25
    for x in want: FEATURES[x](m)
    if not m.level and not m.place and m.things and m.p(.4): m.say(f"put({m.things[0][0]}, (0, 0, 0))")
    if m.shots:
        given = "".join(m.shots); alone = "set=" in given; own_ = "" if alone or m.place or m.level else (f', of="{m.things[-1][1]}"' if m.things else "")
        said, kept = set(), []
        for s in m.shots:
            k = re.match(r", (\w+)=", s)
            if k and k[1] in said or not s: continue
            kept.append(s); said |= set(re.findall(r", (\w+)=", s))
        m.say(f'render("shot"{own_}{"".join(kept)}{"" if alone else ", size=[96, 64], samples=4"})')
    pal = r.choice(["", "", ', palette="%s"' % r.choice("meadow autumn candy dusk desert frost gameboy noir".split())]) + r.choice(["", "", ", detail=.5", ", chunky=.4", ", seed=3"])
    head = f'look("{looks}"{pal})\n' if looks != "real" and not toml else ""
    how = {"seed": seed, "of": want, "look": looks, "toml": f'\n[look]\nkind = "{looks}"\n' if toml and looks != "real" else "", "way": r.choice(WAYS), "daemon": r.random() < .25, "anew": r.random() < .25, "shot": bool(m.shots)}
    return f"# {json.dumps(how)}\n{head}" + "\n".join(m.lines) + "\n", how

# ---- asking
NUM = re.compile(r'"(?:ms|eval_ms|paint_ms|uptime_s|draw_ms|encode_ms|render_ms|memory_mb|in_use_mb|pid|seconds|gb|made_ms)": ?[-0-9.e+]+')
def files(d):
    out = {}
    for p, _, fs in os.walk(d):
        for f in fs: q = os.path.join(p, f); out[os.path.relpath(q, d)] = hashlib.sha256(open(q, "rb").read()).hexdigest()[:16]
    return out
def stopped(said, err, end):
    if end is None: return "hang"
    text = said + err
    if end < 0 or end in (132, 134, 135, 136, 137, 139) or '"stopped":' in text or "Sanitizer" in text or "runtime error" in text: return "stop"
def plain(s): return re.sub(r"\s+", " ", re.sub(r"[-+]?\d*\.?\d+(?:e-?\d+)?", "N", re.sub(r'"[^"]*"|\b(?:SM|SK|T|M|MI)_\w+', "X", re.sub(r"\S*\.star:[\w:]+ ?", "", s))))[:170]
def ask(program, text, how, keep=None):
    """[(kind, its words made plain, its words)], and what it took."""
    t = tempfile.mkdtemp(prefix="things-"); found, took = [], {}
    def call(*a, shelf="cache", threads="2", daemon=False):
        env = {"PATH": "/usr/bin:/bin", "HOME": t, "XDG_CACHE_HOME": f"{t}/{shelf}", "XDG_RUNTIME_DIR": f"{t}/run", "TMPDIR": f"{t}/tmp", "RELAY_ART_THREADS": threads, "RELAY_ART_GPU": "0", "RELAY_ART_FULL": "1", "ASAN_OPTIONS": "detect_leaks=0", "UBSAN_OPTIONS": "print_stacktrace=1"}
        s = time.time(); p = subprocess.Popen([program, *([] if daemon else ["--local"]), "--root", f"{t}/w", *a], cwd=f"{t}/w", env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, errors="replace", start_new_session=True)
        try: o, e = p.communicate(timeout=SECONDS); end = p.returncode
        except subprocess.TimeoutExpired: os.killpg(p.pid, signal.SIGKILL); o, e = p.communicate(); end = None
        took[" ".join(a[:1]) + str(len(took))] = round(time.time() - s, 1)
        return o, e, end
    def tell(kind, said): found.append((kind, plain(said), said[:900]))
    try:
        for d in ("w", "tmp", "run"): os.makedirs(f"{t}/{d}")
        open(f"{t}/w/x.star", "w").write(text); open(f"{t}/w/art.toml", "w").write(ART + how.get("toml", ""))
        dm = how.get("daemon", False)
        way = {"unreal": [], "godot": ["--godot"], "web": ["--web"], "together": ["--web", "together=All"], "small": ["small=prop"]}[how["way"]]
        def answer(o, e, end, what):
            """The answer as a tree if it is one that says yes; what is wrong with it otherwise."""
            if (k := stopped(o, e, end)): tell(k, f"{what}: " + (("longer than %d s; " % SECONDS if end is None else "") + (re.search(r"(ERROR: \w+Sanitizer[^\n]*|[^\n]*runtime error[^\n]*)", o + e) or [o[-500:] + e[-400:]])[0])); return None
            try: v = json.loads(o)
            except ValueError: tell("blank", f"{what}: no JSON, end {end}: {o[-300:]}{e[-300:]}"); return None
            if isinstance(v.get("error"), dict): d = v["error"]; v["error"] = f'x.star:{(d.get("at") or {}).get("line")}: {d.get("message")} Fix: {d.get("fix")}'
            return v
        o, e, end = call("build", "x.star", daemon=dm); v = answer(o, e, end, "build")
        if v is None: return found, took
        if v.get("error"): tell("refused" if len(v["error"]) > 25 else "blank", v["error"]); return found, took
        o2, e2, end2 = call("build", "x.star", daemon=dm); w = answer(o2, e2, end2, "build again")
        if w is not None and w.get("error"): tell("unlike", "build again is refused: " + w["error"])
        if w is not None and [x.get("tris") for x in v.get("assets", [])] != [x.get("tris") for x in w.get("assets", [])]: tell("unlike", "build again has other triangles")
        a = ["export", "x.star", "out", *way]; o, e, end = call(*a, daemon=dm); v = answer(o, e, end, "export")
        if v is None: return found, took
        if v.get("failed"):
            for x in v["failed"]: tell("export", f'{x.get("check")}: {x.get("says") or json.dumps(x)} ({x.get("name")})')
            acc = json.dumps([{"check": c, "of": n, "why": "seen from the street through a window, never nearer than ten metres"} for c, n in sorted({(x["check"], x["name"]) for x in v["failed"]})])
            a += ["--accept", acc]; o, e, end = call(*a, daemon=dm); v = answer(o, e, end, "export accepted")
            if v is None: return found, took
        if v.get("error") or not v.get("ok"): tell("refused", "export " + how["way"] + ": " + (v.get("error") or o[:500])); return found, took
        one = files(f"{t}/w/out")
        if not one: tell("blank", "export wrote nothing")
        if sum(took.values()) > SECONDS / 4 and not how.get("shot"): return found, took          # so much time gives more finds elsewhere
        a[2] = "out2"; o2, e2, end2 = call(*a, daemon=dm); w = answer(o2, e2, end2, "export again")
        if w is not None:
            two = files(f"{t}/w/out2"); off = sorted(k for k in one.keys() | two.keys() if one.get(k) != two.get(k))
            if w.get("error"): tell("unlike", "export again is refused: " + w["error"])
            elif off: tell("unlike", "export again: " + ", ".join(off[:6]))
        if how.get("anew") and sum(took.values()) < SECONDS / 4:
            a[2] = "out3"; o3, e3, end3 = call(*a, shelf="cache3", threads="1"); w = answer(o3, e3, end3, "export anew")
            if w is not None:
                three = files(f"{t}/w/out3"); off = sorted(k for k in one.keys() | three.keys() if one.get(k) != three.get(k))
                if w.get("error"): tell("unlike", "export on an empty shelf is refused: " + w["error"])
                elif off: tell("unlike", "export on an empty shelf, one thread: " + ", ".join(off[:6]))
        if how.get("shot"):
            for n in re.findall(r'(?m)^render\("(\w+)"', text)[:2]:
                o, e, end = call("render", "x.star", f"name={n}", "seconds=20", daemon=dm); v = answer(o, e, end, "render")
                if v is not None and v.get("error"): tell("refused", "render: " + v["error"])
        if dm: call("stop", "force=true", daemon=True)
        return found, took
    finally:
        if dm_left := how.get("daemon"): subprocess.run([program, "--root", f"{t}/w", "stop", "force=true"], cwd=f"{t}/w", env={"PATH": "/usr/bin:/bin", "HOME": t, "XDG_CACHE_HOME": f"{t}/cache", "XDG_RUNTIME_DIR": f"{t}/run"}, capture_output=True, timeout=60)
        if keep: shutil.rmtree(keep, ignore_errors=True); shutil.move(t, keep)
        else: shutil.rmtree(t, ignore_errors=True)
def guide():
    out = []
    for f in "solids sculpt modelling materials kits stages goods decals rooms caves water generators forge buildings effects physics weapons".split():
        t = open(f"{TOLD}/{f}.txt").read().split("```")
        out += [x.lstrip("\n") for x in t[1::2] if "Asset(" in x and "Figure(" not in x and "photo" not in x and "solid.file" not in x]
    return out
def states(program):
    """What a thing of room.goods() can be, asked when it is wanted."""
    had = {}
    def of(g):
        if g not in had:
            with tempfile.TemporaryDirectory() as t:
                open(t + "/g.star", "w").write(f'room.goods("{g}", state="zz")\n')
                e = json.loads(subprocess.run([program, "--local", "--root", ".", "build", "g.star"], cwd=t, env=dict(os.environ, RELAY_ART_GPU="0", XDG_CACHE_HOME=t + "/cache"), capture_output=True, text=True).stdout).get("error", "")
                had[g] = [w.strip() for w in (re.search(r": an? .*? is (.*), not \"zz\"", e) or ["", "new"])[1].split(",")]
        return had[g]
    return of
def said(program):
    of = lists(program); none = [k for k, v in of.items() if len(v) < 2]; of["states"] = states(program)
    if none: print("no list read for:", " ".join(none), file=sys.stderr)
    of["guide"] = guide(); return of
def alone(program, d, of):
    """A kit after the other, twelve of it as assets of one recipe; what the recipe refuses goes out of it, and it is asked again."""
    end = time.time() + 60 * float(os.environ.get("MINUTES", "60")); seed = int(os.environ.get("SEED", "1")); kinds = [k for k in KITS if re.search(os.environ.get("ONLY", ""), k)]; os.makedirs(d, exist_ok=True)
    def turn(seed):
        k = kinds[seed % len(kinds)]; m = Made(random.Random(f"alone {seed}"), of); many = 3 if k in ("vehicles", "robots", "rails", "buildings", "ruins") else 12
        lines = [f'a = Asset("SM_A{i}"); a.add({KITS[k](m)}); a.done({"collide=" + chr(34) + "mesh" + chr(34) if k in ("worldkits", "buildings", "ruins", "furniture", "roomparts") else ""}{m.pick("", "", (", " if k in ("worldkits", "buildings", "ruins", "furniture", "roomparts") else "") + "lods=" + chr(34) + "auto" + chr(34))})' for i in range(many)]; say = []
        how = {"seed": seed, "of": [k], "look": "real", "toml": "", "way": "unreal", "daemon": False, "anew": False, "shot": True}
        while any(lines):
            found, _ = ask(program, f"# {json.dumps(how)}\n" + "\n".join(lines) + "\n", how); bad = None
            for kind, _, w in found:
                at_ = re.search(r"x\.star:(\d+)", w)
                if kind == "refused" and at_ and 0 <= (bad := int(at_[1]) - 2) < many and lines[bad]: say.append((kind, w[:300], lines[bad])); lines[bad] = ""; break
                bad = None; n = re.search(r"\(SM_A(\d+)\)$", w); say.append((kind, w[:300], lines[int(n[1])] if n else "\n".join(lines)))
            if bad is None: break
        return k, say
    with cf.ThreadPoolExecutor(int(os.environ.get("JOBS", "3"))) as x:
        todo = set()
        while todo or time.time() < end:
            while len(todo) < x._max_workers and time.time() < end: todo.add(x.submit(turn, seed)); seed += 1
            done, todo = cf.wait(todo, return_when=cf.FIRST_COMPLETED)
            with open(f"{d}/alone.txt", "a") as f:
                for t in done:
                    k, say = t.result(); print(k, "good" if not say else "", file=f)
                    for kind, w, line in say: print(f"  {kind}: {w}\n    {line}", file=f)
def how_of(text): return json.loads(text.split("\n", 1)[0][2:])
def main():
    a = sys.argv[1:]
    if not a or a[0] not in ("run", "sort", "again", "small", "show", "pairs", "alone"): sys.exit(__doc__)
    if a[0] == "show": print(recipe(int(a[2]), said(a[1]))[0]); return
    if a[0] in ("run", "again", "small"): program = os.path.realpath(a[1])
    if a[0] == "alone": program = os.path.realpath(a[1]); alone(program, a[2], said(program)); return
    if a[0] == "again":
        text = open(a[2]).read(); found, took = ask(program, text, how_of(text), os.environ.get("KEEP"))
        for k, _, w in found: print(f"{k}: {w}\n")
        print("nothing" if not found else f"{len(found)} found", took); sys.exit(bool(found))
    if a[0] == "small":
        text = open(a[2]).read(); how = how_of(text); first, *body = text.rstrip("\n").split("\n"); kinds = {(k, p) for k, p, _ in ask(program, text, how)[0]}
        want = [x for x in kinds if os.environ.get("ONLY", "") in f"{x[0]}: {x[1]}"]
        if not want: sys.exit("no such trouble here now")
        want = set(want[:1]); print("looks for", want)
        def still(lines, h): return want <= {(k, p) for k, p, _ in ask(program, f"# {json.dumps(h)}\n" + "\n".join(lines) + "\n", h)[0]}
        for h in ({**how, "daemon": False, "anew": False, "shot": False}, {**how, "daemon": False, "anew": False}, {**how, "daemon": False}):
            if still(body, h): how = h; break
        step = max(1, len(body) // 2)
        while True:
            i = 0
            while i < len(body):
                less = body[:i] + body[i + step:]
                if less and still(less, how): body = less
                else: i += step
            if step == 1: break
            step = max(1, step // 2)
        out = a[2].removesuffix(".star") + ".small.star"; open(out, "w").write(f"# {json.dumps(how)}\n" + "\n".join(body) + "\n"); print(open(out).read()); return
    d = a[2] if a[0] == "run" else a[1]; log = f"{d}/log.jsonl"; os.makedirs(d, exist_ok=True)
    had = [json.loads(x) for x in open(log)] if os.path.exists(log) else []
    if a[0] == "run":
        of = said(program); end = time.time() + 60 * float(os.environ.get("MINUTES", "60")); lock = threading.Lock(); done = {x["seed"] for x in had}; seeds = iter(x for x in range(int(os.environ.get("SEED", "1")), 10 ** 9) if x not in done)
        known, met = [f for f in os.environ.get("MET", "").split(":") if f], collections.Counter()
        for f in known:
            for x in open(f + "/log.jsonl"):
                of_ = json.loads(x)["of"]; met.update(tuple(sorted((p, q))) for i, p in enumerate(of_) for q in of_[i + 1:])
        def least():
            names = list(FEATURES); all_ = [(met[tuple(sorted((p, q)))], random.random(), p, q) for i, p in enumerate(names) for q in names[i + 1:] if p != "guide" and q != "guide" or q in LATER or p in LATER]
            _, _, p, q = min(all_); met[tuple(sorted((p, q)))] += 1; return [p, q]
        def worker():
            while time.time() < end:
                with lock: seed = next(seeds); pair = least() if known else None
                text, how = recipe(seed, of, pair); open(f"{d}/{seed}.star", "w").write(text)
                try: found, took = ask(program, text, how)
                except Exception as x: found, took = [("stop", "things.py itself", repr(x))], {}
                with lock:
                    with open(log, "a") as f: f.write(json.dumps({**how, "found": found, "took": took}) + "\n")
                    print(f'{seed} {how["look"]} {"+".join(how["of"])} {how["way"]} {sum(took.values()):.0f} s: ' + ("; ".join(sorted({f"{k}: {p[:90]}" for k, p, _ in found})) or "good"), flush=True)
                if not found: os.unlink(f"{d}/{seed}.star")
        w = [threading.Thread(target=worker) for _ in range(int(os.environ.get("JOBS", "3")))]
        for x in w: x.start()
        for x in w: x.join()
        return
    if a[0] == "sort":
        by = collections.defaultdict(list)
        for x in had:
            for k, p, w in x["found"]: by[k, p].append((x["seed"], w))
        for k in ("stop", "hang", "unlike", "blank", "export", "refused"):
            for (kind, p), v in sorted(by.items(), key=lambda q: -len({s for s, _ in q[1]})):
                if kind != k: continue
                s, w = min(v, key=lambda q: os.path.getsize(f"{d}/{q[0]}.star") if os.path.exists(f"{d}/{q[0]}.star") else 1e9)
                print(f"{kind:8} {len({s for s, _ in v}):4}  {s}.star  {w[:330]}")
        print(f'{len(had)} recipes, {sum(not x["found"] for x in had)} good, {sum(sum(x["took"].values()) for x in had) / 3600:.1f} hours of asking'); return
    good, all_ = collections.Counter(), collections.Counter()
    for x in had:
        fs = x["of"] + ["look:" + x["look"], "way:" + x["way"]]
        for i, p in enumerate(fs):
            for q in fs[i + 1:]: k = tuple(sorted((p, q))); all_[k] += 1; good[k] += not any(f[0] != "refused" for f in x["found"])
    names = list(FEATURES) + ["look:" + x for x in LOOKS]; pairs = [tuple(sorted((p, q))) for i, p in enumerate(names) for q in names[i + 1:] if not (p.startswith("look:") and q.startswith("look:"))]
    print(f"{len(pairs)} pairs: {sum(all_[p] > 0 for p in pairs)} met, {sum(good[p] > 0 for p in pairs)} without trouble at least once"); print("never without:", ", ".join(f"{p}+{q} ({all_[p, q]})" for p, q in pairs if not good[p, q])[:6000])
if __name__ == "__main__": main()

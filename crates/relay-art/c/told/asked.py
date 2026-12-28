#!/usr/bin/env python3
"""asked.py: does what an agent reads (told/*.txt) name what the calls of a recipe take (call/*.c, make/cover.c, and what a picture is asked with:
ask/, fx/, effect/)? names.sh runs it. Said, and an end of 1:
  untold: tree() `lean`      an option that stands in no topic beside its call. Tell it, or say in LEFT why not
  no such: tree(leen=)       a topic gives a call an option it has not, or a word followed by = that no call has
  no longer: ..              a line of LEFT or LATER that is not so any more: take it out (told only, no wrong end)
`asked.py tree rock` shows what world.tree(), world.rock() and every other of those names takes, with what is usual where that stands in the code as a number or a word;
`asked.py usual` lists where a topic's signature says another one. An option counts as told where a line names its call, or in the lines set in under
it, or in a line for all calls of a topic ("All take ..", ".. go with all of them", "On many: .."). Words that are English too (at, on, by) count only as `at=` or inside the call's brackets."""
import glob, json, os, re, subprocess, sys
HERE = os.path.dirname(os.path.realpath(__file__))
C = os.path.dirname(HERE)
# Where a list of calls belongs: how a recipe writes them; a_..: of a value, whatever that is called there.
WHOSE = {"call_SOLIDS": "solid", "call_MODELS": "solid", "call_PATHS": "path", "call_TEXS": "tex", "call_BODIES": "tex", "call_SUITS": "tex", "call_WORLDS": "world", "call_PLACES": "world",
    "call_ROOMS": "room", "call_FORGES": "forge", "call_FORGED": "forge", "forged_ARMS": "forge", "forged_GUNS": "forge", "call_ROBOTS": "forge", "call_CARRIED": "forge", "call_CLOTHS": "cloth", "call_SEWS": "cloth",
    "call_PHYSICS": "physics", "call_ALONES": "", "call_START_FIGURE": "", "call_ASSETS": "a", "ON_FIGURE": "f", "ON_PLACE": "p", "call_ON_SOLID": "a_solid", "ON_CLIP": "a_clip", "ON_SIM": "a_sim", "ON_FIELD": "a_field",
    "ON_MAT": "a_material", "ON_KIT": "a_kit", "ON_PIECE": "a_piece", "ON_SET": "a_set", "ON_XF": "an_xf", "ON_RNG": "an_rng"}
SPACES = {"solid", "path", "tex", "world", "room", "forge", "cloth", "physics", "vec", "math", "json"}
ENGLISH = set("a at b by both of on to up low high long wide deep each every even fit fine half hold how into is just last left like line lines many mark more much name near new off one only open or out over part "
    "path same side size so stand still than that the them then thin this top turn under until wear what when where which with word words way ways as be do go in it no not all any end first from start "
    "cut set run rise fall sink lean bend face hand head foot body bed band border back front high kind ring light dark dry wet age old round flat gap share size step time times top point points".split())
FOR_ALL = re.compile(r"\b(All take|also takes?|goes? with (all|each|every)|go with (all|each|every)|On many)\b")

# ---- the calls, as the compiler reads them
MARK = re.compile(r"""["'()\[\]{},]"""); QUOTED = re.compile(r"""\"(?:[^"\\]|\\.)*\"|'(?:[^'\\]|\\.)*'""", re.S)
def marks(t, i):
    """Brackets and commas from i on, texts and letters stepped over."""
    while m := MARK.search(t, i):
        i = m.end()
        if m[0] in "\"'": i = (q.end() if (q := QUOTED.match(t, m.start())) else i)
        else: yield m[0], m.start()
def closed(t, i):
    """The place after the bracket that closes the one at i."""
    deep = 0
    for c, at in marks(t, i):
        deep += 1 if c in "([{" else -1 if c in ")]}" else 0
        if not deep: return at + 1
    return len(t)
def parts(t):
    """What stands between the commas of the outermost brackets."""
    out, deep, at = [], 0, 0
    for c, i in marks(t, 0):
        if c == ",":
            if not deep: out.append(t[at:i].strip()); at = i + 1
        else: deep += 1 if c in "([{" else -1
    return out + ([t[at:].strip()] if t[at:].strip() else [])
TEXTS = re.compile(r'(\w+)(?:\[\w*\])+ = (?=\{)')
class File:
    def __init__(self, path):
        t = subprocess.run(["clang", "-std=gnu11", "-I.", "-isystem", "other/webp", "-E", "-P", "-w", path], cwd=C, capture_output=True, text=True)
        if t.returncode: sys.exit(f"{path}: {t.stderr[:600]}")
        self.t = t = t.stdout; self.fns = {}; self.lists = {}; self.params = {}; self.natives = {}
        for m in re.finditer(r"^(?:static |const |inline )*[\w ]+?[ *](\w+)\(([^;{}]*)\) \{", t, re.M):
            self.fns.setdefault(m[1], t[m.end() - 1:closed(t, m.end() - 1)])
        for body in self.fns.values(): t = t.replace(body, ";")
        for m in TEXTS.finditer(t):
            body = t[m.end():closed(t, m.end())]
            if re.match(r'\{\s*"[^"]*"\s*[,}]', body): self.lists.setdefault(m[1], re.findall(r'"([^"]*)"', body))
            elif re.match(r'\{\s*\{\s*"', body) and "P_" in body: self.params.setdefault(m[1], [(n, w) for n, w in re.findall(r'\{\s*"([^"]*)"\s*,\s*([^}]*)\}', body)])
        for m in re.finditer(r"const Native (\w+)(?:\[\w*\])? = \{", t):
            body = t[m.end():closed(t, m.end() - 1) - 1]
            self.natives[m[1]] = [parts(p[1:-1]) for p in ([("{" + body + "}")] if body.startswith('"') else parts(body)) if p.startswith("{")]
USUAL = r'\b(?:real|count|flag|text|call_share|call_above|above|ranged|counted|read_|call_one_of|one_of|times|metric|from_0|within_0|call_axis|axis_of|side_of|more)\((?:s, )?(?:real\(|count\()?&?b, "(\w+)", ([-+.\w]+|"[^"]*")\s*[,)]'
def calls():
    files = {p: File(p) for p in sorted(glob.glob("call/*.c", root_dir=C)) + ["make/cover.c"] if not p.endswith("test.c")}
    fns, lists, params = {}, {}, {}
    for f in files.values():
        for to, of in ((fns, f.fns), (lists, f.lists), (params, f.params)):
            for k, v in of.items(): to.setdefault(k, v)
    out, dark = {}, []
    behind = {"tex_over": "make_over", "tex_water": "make_watery", "tex_cover": "make_covering"}
    for path, f in files.items():
        for table, all_ in f.natives.items():
            if table not in WHOSE: dark.append(f"{path}: {table} is a list of calls WHOSE does not know"); continue
            for one in all_:
                name, fn = one[0].strip('"'), behind.get(one[1], one[1]); takes, usual, seen, wait = [], {}, set(), [(fn, {})]; free = False
                given = f.params.get(one[2], []) if one[2] != "call_OPTIONS" else None
                if given is not None:
                    takes = [n for n, w in given if "P_WORDS" not in w and "P_REST" not in w]
                    free = any("P_WORDS" in w for _, w in given)
                while wait:
                    g, handed = wait.pop()
                    if g in seen or len(seen) > 40: continue
                    seen.add(g)
                    body = f.fns.get(g) or fns.get(g)
                    if not body: continue
                    own = {}
                    for m in TEXTS.finditer(body):
                        x = body[m.end():closed(body, m.end())]
                        if re.match(r'\{\s*"', x): own.setdefault(m[1], re.findall(r'"([^"]*)"', x))
                    for m in re.finditer(r"\bstar_bind\(", body):
                        a = parts(body[m.end():closed(body, m.end() - 1) - 1])
                        l = own.get(a[3]) or f.lists.get(a[3]) or lists.get(a[3])
                        # One list or another, as it is asked.
                        if not l: l = [x for k in re.findall(r"[A-Za-z_]\w*", a[3]) for x in own.get(k) or f.lists.get(k) or []] or [x for v in handed.values() for x in v]
                        if l: takes += [x for x in l if x not in takes]
                        else: dark.append(f"{path}: {name}() binds {a[3]}, which is not seen here")
                    for k, v in re.findall(USUAL, body): usual.setdefault(k, v)
                    # What it hands its brackets on to, one step or two.
                    for m in re.finditer(r"\b(\w+)\(", body):
                        if m[1] not in f.fns and m[1] not in fns: continue
                        a = parts(body[m.end():closed(body, m.end() - 1) - 1])
                        if {"a", "b", "&b"} & set(a): wait.append((m[1], {k: own[k] for k in a if k in own}))
                if takes or free: out.setdefault((WHOSE[table], name), {"takes": takes, "usual": usual, "free": free, "at": path})
    # What a picture and an effect are asked with, read out of JSON.
    keys, more = {}, set()
    for p in ("ask/read.c", "ask/mood.c", "fx/ask.c", "effect/read.c", "ask/effect.c"):
        if not os.path.exists(os.path.join(C, p)): continue
        f = File(p)
        for g, body in f.fns.items():
            for m in re.finditer(r"static const char \*const (NAMES|WINDOW|TOP|top)\[\] = \{([^{}]*)\}", body): keys.setdefault(p + " " + g, set()).update(re.findall(r'"(\w+)"', m[2]))
        # What each kind has for its own; which are none of these are the words an option may be.
        for l in f.lists.values(): more.update(l)
        more.update(re.findall(r'"([a-z]\w*)"', f.t))
    return out, keys, more, dark

# ---- the topics
def topics():
    out = {}
    for p in sorted(glob.glob("*.txt", root_dir=HERE)):
        if p not in ("topics.txt", "usage.txt"): out[p[:-4]] = open(os.path.join(HERE, p), encoding="utf-8").read()
    return out
def named(whose, name):
    """How a topic writes that call."""
    if whose == "": return re.compile(rf"(?<![\w.]){name}\b(?=\(|\b)" if len(name) > 4 else rf"(?<![\w.]){name}\(")
    if whose in SPACES: return re.compile(rf"\b{whose}\.(?:\w+, \.|)?{name}\b|(?<=[ (]) ?\.{name}\(")
    if whose in ("a", "f", "p"): return re.compile(rf"\b{whose}\.{name}\b|(?<![\w)])\.{name}\(")
    return re.compile(rf"(?<!\bsolid)(?<!\btex)(?<!\bworld)(?<!\broom)(?<!\bforge)(?<!\bcloth)(?<!\bpath)(?<!\ba)(?<!\bf)\.{name}\b")
def deep(line): return len(line) - len(line.lstrip())
def entries(text, name, how):
    """The lines that tell of a call: those that name it, and what is set in under them."""
    lines, out = text.split("\n"), []
    for i, l in enumerate(lines):
        if name not in l or not how.search(l): continue
        out.append(l)
        for k in range(i + 1, len(lines)):
            if not lines[k].strip() or (deep(lines[k]) <= deep(l) and "\n".join(lines[i:k]).count("(") <= "\n".join(lines[i:k]).count(")")): break
            out.append(lines[k])
    return "\n".join(out)
def for_all(text):
    lines, out = text.split("\n"), []
    for i, l in enumerate(lines):
        if not FOR_ALL.search(l): continue
        out.append(l)
        for k in range(i + 1, len(lines)):
            if deep(lines[k]) <= deep(l): break
            out.append(lines[k])
    return "\n".join(out)
def said(option, where):
    if option not in ENGLISH: return re.search(rf"(?<![\w.]){option}(?!\w)", where) is not None
    return re.search(rf"(?<![\w.]){option}=|[(,\[|] ?{option}(?= ?[,)|\]])|^ *{option}\b|(?<= ){option} \d|\b{option}(?=  )", where, re.M) is not None
def brackets(text):
    """Every call in a text with what stands in its brackets: (who it is of, name, parts)."""
    last, was = "", 0
    for m in re.finditer(r"(?:(\w+|\))(\.)|(?<![\w.])(\.)?)(\w+)\(", text):
        end = closed_text(text, m.end() - 1)
        # solid.nut(..) .thread(..): what is told after it is of the same.
        if m[1]: last, was = m[1], m.end()
        if end: yield m[1] or ("?" + last if m[3] and last in SPACES and text.count("\n", was, m.start()) < 9 else ""), bool(m[2] or m[3]), m[4], parts_text(text[m.end():end - 1]), m.start()
def closed_text(t, i):
    d, k = 0, i
    while k < len(t) and k < i + 1500:
        if t[k] == '"':
            j = t.find('"', k + 1)
            if j < 0: return 0
            k = j
        elif t[k] in "([{": d += 1
        elif t[k] in ")]}":
            d -= 1
            if not d: return k + 1
        k += 1
    return 0
def parts_text(t):
    out, d, at, k = [], 0, 0, 0
    while k < len(t):
        if t[k] == '"': k = max(t.find('"', k + 1), k)
        elif t[k] in "([{": d += 1
        elif t[k] in ")]}": d -= 1
        elif t[k] == "," and not d: out.append(t[at:k].strip()); at = k + 1
        k += 1
    return out + [t[at:].strip()]
def number(x):
    x = {"true": "True", "false": "False"}.get(x, x).strip('"')
    try: return {"True": 1., "False": 0.}[x] if x in ("True", "False") else float(x)
    except ValueError: return x

def fits(all_, of, dot, n):
    """Whose the call may be that a text writes so."""
    for w, m in all_:
        if m == n and (w == of[1:] or w[:2] in ("a_", "an") if of[:1] == "?" else of == w if w in SPACES else not dot if w == "" else (of in (w, "") or of not in SPACES and of not in ("a", "f", "p")) and dot if w in ("a", "f", "p") else dot and of not in SPACES): yield w

def main():
    all_, keys, more, dark = calls(); text = topics(); bad = list(dark)
    if len(sys.argv) > 1 and sys.argv[1] != "usual":
        for (w, n), c in sorted(all_.items()):
            if n in [x.split(".")[-1] for x in sys.argv[1:]]: print(f"{w + '.' if w else ''}{n}({', '.join(o + ('=' + c['usual'][o] if o in c['usual'] else '') for o in c['takes'])}{', ..' if c['free'] else ''})   {c['at']}")
        return 0
    if len(sys.argv) > 1:
        for t, x in text.items():
            out = "".join(p if i % 2 == 0 else "" for i, p in enumerate(x.split("```")))
            for of, dot, n, ps, _ in brackets(out):
                for c in [all_[w, n] for w in fits(all_, of, dot, n)]:
                    for p in ps:
                        k = re.match(r'(\w+)=(-?\d*\.?\d+|True|False|"[^"]*")$', p)
                        if k and k[1] in c["usual"] and number(k[2]) != number(c["usual"][k[1]]) and re.match(r'-?[\d.]|"|true|false', c["usual"][k[1]]): print(f"{t}.txt: {n}({p}), in the code {c['usual'][k[1]]}")
        return 0
    everywhere = "\n".join(text.values())
    options = {o for c in all_.values() for o in c["takes"]} | {k for s in keys.values() for k in s} | more | WORDS
    for t in json.load(open(os.path.join(HERE, "tools.json"), encoding="utf-8")): options |= set(t["inputSchema"]["properties"])
    # What is shown in its place in the brackets needs no name.
    shown = {}
    for t, x in text.items():
        for of, dot, n, ps, _ in brackets(x):
            k = 0
            while k < len(ps) and ps[k] and not re.match(r"\w+ ?=(?!=)", ps[k]): k += 1
            for w in fits(all_, of, dot, n): shown[w, n] = max(shown.get((w, n), 0), k)
    untold, every = {}, {t: for_all(x) for t, x in text.items()}
    for (w, n), c in all_.items():
        how = named(w, n); where = "\n".join(entries(x, n, how) + "\n" + (every[t] if how.search(x) else "") + (x if n in ABOUT.get(t, "").split() else "") for t, x in text.items() if n in x)
        for o in c["takes"][shown.get((w, n), 0):]:
            if not said(o, where): untold.setdefault((w, n), []).append(o)
    for who, names in keys.items():
        for o in sorted(names):
            if not said(o, everywhere): untold.setdefault(("", who), []).append(o)
    left = {}
    for l in LEFT.strip().split("\n") + LATER.strip().split("\n"):
        if not l.strip(): continue
        who, _, rest = l.partition(":"); os_ = rest.split(" # ")[0].split()
        for o in os_: left[(who.strip(), o)] = False
    for (w, n), os_ in sorted(untold.items()):
        shown = f"{w}.{n}" if w else n
        miss = []
        for o in os_:
            hit = next((k for k in ((shown, o), (f"{w}.*", o)) if k in left), None)
            if hit: left[hit] = True
            else: miss.append(o)
        if miss: bad.append(f"untold: {shown}() " + " ".join(f"`{o}`" for o in miss))
    for t, x in text.items():
        for of, dot, n, ps, at in brackets(x):
            may = [all_[w, n] for w in fits(all_, of, dot, n)]
            if not may or any(c["free"] for c in may): continue
            takes = {o for c in may for o in c["takes"]}
            for p in ps:
                k = re.match(r"(\w+) ?=(?!=)", p)
                if k and k[1] not in takes: bad.append(f"no such: {t}.txt:{x[:at].count(chr(10)) + 1}: {n}({k[1]}=)")
        for m in re.finditer(r"(?<![\w.\"/&?-])([a-z]\w*)=(?!=)", x):
            if m[1] not in options: bad.append(f"no such: {t}.txt:{x[:m.start()].count(chr(10)) + 1}: {m[1]}=")
    print("\n".join(bad)) if bad else None
    stale = {}
    for (who, o), hit in left.items():
        if not hit: stale.setdefault(who, []).append(o)
    if stale: print("no longer: told now, or no option; take them out of LEFT and LATER: " + "; ".join(f"{who}: {' '.join(o)}" for who, o in stale.items()))
    print(f"asked: {len(all_)} calls, {sum(len(c['takes']) for c in all_.values())} options, {len(left)} of them left out on purpose or not looked at yet") if not bad else None
    return bool(bad)
# A topic that is all about a call or two: what stands anywhere in it is told of them.
ABOUT = {"materials": "material", "sky": "sky", "covers": "cover"}
# Words before = that are no option of a call.
WORDS = set("x y z slides turns stones".split())
# Not told on purpose, and why. `who: option option  # why`; tree.* for all calls of one kind.
LEFT = """
room.*: style kind  # room.<thing>(style, kind, ..), said once for all
a.span: seg  # core.txt has it of a.box, whose span is one
material: emit  # another word for glow
world.water: width at low pool seed  # over steps, which world.falls(on=steps) says; a land's has none of them
solid.*: m  # at and rot in one, xf(..): core.txt says it of a.loft
a_solid.move: m  # the same
a_kit.move: m
solid.sheet: bev seg  # as an Asset's, core.txt
solid.lathe: rim inside sharp  # as an Asset's
solid.loft: cap wear  # as an Asset's
solid.tube: bend cap closed  # as an Asset's
solid.scatter: density by seed turn lean sink overlap  # as a solid's own scatter, one line above it
solid.blend: of r fine tris  # a.blend(b, ..) with all of them in one list
a.*: grain uv wear_all offset uvscale  # core.txt: every shape takes them
a.sheet: back  # refused by every sheet: the call looks at it for none
"""
# Not told and not looked at yet: a gap to close, of the topics from figures on. Take a line out when its topic has it.
LATER = """
ask/read.c world: fall
a_clip.aim: fade
a_clip.alive: much seed start end fade
a_clip.arcs: much bones start end fade
a_clip.beat: at
a_clip.blink: end seed
a_clip.block: seconds hold power stance style seed start
a_clip.climb: wide travel
a_clip.copy: fade much
a_clip.cue: long bone
a_clip.dodge: seconds hold power stance style seed start
a_clip.ease: much
a_clip.exaggerate: bones start end fade
a_clip.express: fade seed
a_clip.eyes: end fade seed
a_clip.fall: side seconds hold power stance style seed start
a_clip.fly: seconds start stop travel
a_clip.gesture: way up seconds seed start
a_clip.grip: at axis kind roll flip reach leave
a_clip.hand: fade much both
a_clip.hurt: seconds hold stance style seed start
a_clip.idle: hold power style start
a_clip.jump: way seconds hold stance style seed start
a_clip.look: seconds hold power stance style seed start
a_clip.overlap: bones start end fade
a_clip.plant: fade
a_clip.ragdoll: seconds strong
a_clip.say: end
a_clip.stairs: start stop travel
a_clip.stance: seconds hold style start
a_clip.strike: far high seconds hold power stance style seed
a_clip.swim: seconds start stop travel
a_clip.then: fade
a_clip.touch: fade
a_sim.add: mass made_of
a_sim.ball: axis limits motor snaps until
a_sim.ground: rot name breaks push spin start mass made_of
a_sim.rope: snaps until name
a_sim.slide: body at to axis limits motor snaps until
a_sim.weld: body at to axis limits motor snaps until
a_solid.ball: cut mark
a_solid.draw: mark
a_solid.flap: join cut mark both
a_solid.frill: tris
a_solid.limb: cut mark both seed
a_solid.row: turn
a_solid.strokes: mark
a_solid.tufts: high long n along spread curl patchy within where seed mark
an_rng.choice: items
an_rng.gauss: mu sigma
an_rng.randint: a b
an_rng.uniform: a b
an_xf.then_after: inner
cloth.band: floor tris
cloth.cape: at
cloth.curtain: at
cloth.cushion: at
cloth.drape: floor tris
cloth.frill: floor tris
cloth.pillow: at
cloth.puff: along tris
cloth.scarf: at
cloth.skirt: floor tris
cloth.tabard: from at
cloth.veil: at
cloth.wear: ease long open cuts hold collar placket torn flaps lapels fly yoke loops pieces fit plain at
f.add: wear_all uv uvscale wear_all
f.at: place
f.cap: rot
f.chain: mat holds_at bones mass made_of name swing mat spread holds_at bones mass made_of name swing
f.cord: fine on
f.crust: kind long both seed mat
f.eye: turn seed ball flesh
f.eyes: mat
f.fat: both
f.groom: root streaks gray glow wet shine vary high part back wave curl clump frizz layers fringe wisps stand knot tied under lines reach way wind float swing bones mat seed
f.gun: length barrel grip seed detail clips size lods
f.hair: mat tris streaks gray wet shine vary high part back wave curl clump frizz layers fringe wisps stand knot tied under where lines reach float swing bones
f.hat: fine
f.helmet: step head fine hide
f.horn: uneven seed mat
f.human: hunch
f.ink: seed
f.locomotion: starts turns jump seed
f.maw: wide deep long bend both seed flesh fang
f.necklace: link rope mat holds_at bones mass made_of at name swing at to link rope mat strands spread holds_at bones mass made_of name swing
f.panel: fine on
f.plate: every strap under
f.skin: both seed
f.stain: turn both seed
forge.arrow: dress detail long
forge.axe: detail long wrap
forge.blade: at fine
forge.boards: head
forge.bow: detail long
forge.cage: wire
forge.carving: high back fine
forge.chest: thick worn head seed
forge.clock: name deep font
forge.crossbow: dress detail long
forge.dagger: dress detail long wide
forge.dial: deep font
forge.gun: length barrel stock finish wear seed fit detail action
forge.halberd: dress detail long wide
forge.hammer: dress detail long head face haft wrap
forge.handle: head
forge.hasp: wide thick head
forge.hinge: head
forge.keyhole: tall thick
forge.knob: minor sweep high font
forge.mace: dress detail long head haft wrap
forge.medallion: fine
forge.nameplate: tall head font
forge.ornament: high fine
forge.paint: gun
forge.quiver: long tilt seed
forge.shield: dress detail wide
forge.spear: dress detail long wide haft wrap
forge.staff: dress detail long
forge.strap: thick
forge.switch: r font
forge.sword: wide
forge.tassel: fine
forge.vehicle: color second seed tris texture clips
forge.wing: high fine
forge.wire: sag
physics.drop: n on wide tumble spin floor mass made_of seed kind
physics.pile: rot tumble push spin floor mass made_of seed kind
physics.scatter: rot push spin floor mass made_of seed kind
physics.settle: n at on wide rot tumble spin floor mass made_of seed kind
solid.adopt: loose skin cell at rot
tex.engrave: up dir
tex.ornament: border centre line size wide gap round high seed at across up dir along family
solid.openwork: fill centre wide gap round high seed
"""
if __name__ == "__main__": sys.exit(main())

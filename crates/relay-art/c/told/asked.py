#!/usr/bin/env python3
"""asked.py: does what an agent reads (told/*.txt) name what the calls of a recipe take (call/*.c, kit/calls.c, make/cover.c, and what a picture is asked with:
ask/, fx/, effect/, sheet2d/)? names.sh runs it. Said, and an end of 1:
  untold: tree() `lean`      an option that stands in no topic beside its call. Tell it, or say in LEFT why not
  no such: tree(leen=)       a topic gives a call an option it has not, or a word followed by = that no call has
  no longer: ..              a line of LEFT or LATER that is not so any more: take it out (told only, no wrong end)
`asked.py tree rock` shows what world.tree(), world.rock() and every other of those names takes, with what is usual where that stands in the code as a number or a word;
`asked.py usual` lists where a topic's signature says another one. An option counts as told where a line names its call, or in the lines set in under
it, or in a line for all calls of a topic ("All take ..", ".. go with all of them", "On many: .."), in a line EVERY gives to several calls, or beside the call AS says it is like. Words that are English too (at, on, by) count only as `at=` or inside the call's brackets."""
import glob, json, os, re, subprocess, sys
HERE = os.path.dirname(os.path.realpath(__file__))
C = os.path.dirname(HERE)
# Where a list of calls belongs: how a recipe writes them; a_..: of a value, whatever that is called there.
WHOSE = {"call_SOLIDS": "solid", "call_MODELS": "solid", "comb_CALLS": "solid", "call_PATHS": "path", "call_TEXS": "tex", "call_BODIES": "tex", "call_SUITS": "tex", "call_WORLDS": "world", "call_PLACES": "world",
    "call_ROOMS": "room", "call_CAVES": "cave", "call_FORGES": "forge", "call_FORGED": "forge", "forged_ARMS": "forge", "forged_GUNS": "forge", "call_ROBOTS": "forge", "call_INSECTS": "forge", "call_FISHES": "world", "call_CARRIED": "forge", "call_CLOTHS": "cloth", "call_SEWS": "cloth",
    "call_PHYSICS": "physics", "call_FARS": "far", "folk_CALLS": "folk", "call_ALONES": "", "TURNS": "", "call_START_FIGURE": "", "call_ASSETS": "a", "ON_FIGURE": "f", "ON_PLACE": "p", "call_ON_SOLID": "a_solid", "ON_CLIP": "a_clip", "ON_SIM": "a_sim", "ON_FIELD": "a_field",
    "ON_MAT": "a_material", "ON_KIT": "a_kit", "ON_PIECE": "a_piece", "ON_GOODS": "a_piece", "ON_EDIT": "an_edit", "ON_CAVE": "a_cave", "ON_DUNGEON": "a_dungeon", "ON_SET": "a_set", "ON_PIECES": "k", "ON_XF": "an_xf", "ON_RNG": "an_rng"}
SPACES = {"far", "cave", "solid", "path", "tex", "world", "room", "forge", "cloth", "physics", "folk", "vec", "math", "json"}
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
        t = subprocess.run(["clang", "-std=gnu11", "-I.", "-isystem", "other/webp", "-E", "-P", "-w", "--embed-dir=" + os.path.dirname(path), path], cwd=C, capture_output=True, text=True)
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
    files = {p: File(p) for p in sorted(glob.glob("call/*.c", root_dir=C)) + ["kit/calls.c", "make/cover.c", "folk/said.c", "comb/said.c"] if not p.endswith("test.c")}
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
    for p in ("ask/read.c", "ask/mood.c", "fx/ask.c", "effect/read.c", "ask/effect.c", "sheet2d/read.c"):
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
        if p not in ("topics.txt", "usage.txt", "ways.txt", "python.txt", "heaps.txt", "start.txt"): out[p[:-4]] = open(os.path.join(HERE, p), encoding="utf-8").read()
    return out
def named(whose, name):
    """How a topic writes that call."""
    if whose == "": return re.compile(rf"(?<![\w.]){name}\b(?=\(|\b)" if len(name) > 4 else rf"(?<![\w.]){name}\(")
    if whose in SPACES: return re.compile(rf"\b{whose}\.(?:\w+, \.|)?{name}\b|(?<=[ (]) ?\.{name}\(")
    if whose in ("a", "f", "p"): return re.compile(rf"\b{whose}\.{name}\b|(?<![\w)])\.{name}\(")
    # strike("bite") alone too, where what goes before it is said once.
    if whose == "a_clip": return re.compile(rf"(?<!\b[apf])\.{name}\b|(?<![\w.]){name}\(")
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
def shared(topic, text, whose, name):
    """The lines a topic has for several calls at once (EVERY), where this is one of them."""
    out = []
    for t, line, names in EVERY:
        if t != topic or not {name, whose + "." + name} & set(names.split()): continue
        lines = text.split("\n")
        for i, l in enumerate(lines):
            if line not in l: continue
            out.append(l)
            for k in range(i + 1, len(lines)):
                if deep(lines[k]) <= deep(l): break
                out.append(lines[k])
    return "\n".join(out)
def said(option, where):
    if option not in ENGLISH: return re.search(rf"(?<![\w.]){option}(?!\w)", where) is not None
    return re.search(rf"(?<![\w.]){option}=|[(,\[|;] ?{option}(?= ?[,)|\]]| \()|[,;] {option} (?=-?\.?\d)|^ *{option}\b|(?<= ){option} \.?\d|(?<=  ){option}, |\b{option}(?=  )", where, re.M) is not None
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
    bad += [f"no such line: {t}.txt has none with {line!r}, which EVERY says it has for {names}" for t, line, names in EVERY if line not in text[t]]
    for a, b in AS.items(): shown[a] = max(shown.get(a, 0), shown.get(b, 0)) if a[0] == "a_sim" else shown.get(a, 0)
    untold, every = {}, {t: for_all(x) for t, x in text.items()}
    for (w, n), c in all_.items():
        how = named(w, n); where = "\n".join(entries(x, n, how) + "\n" + (every[t] if how.search(x) else "") + (x if n in ABOUT.get(t, "").split() else "") for t, x in text.items() if n in x)
        where += "\n" + "\n".join(shared(t, x, w, n) for t, x in text.items())
        if (w, n) in AS: where += "\n" + "\n".join(entries(x, AS[w, n][1], named(*AS[w, n])) for x in text.values())
        if n in FROZEN.get(w, "").split(): continue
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
    # heaps.txt tells of two calls of a maker's own Python: every option of theirs, and none that they have not.
    x = open(os.path.join(HERE, "heaps.txt"), encoding="utf-8").read(); own = set(re.findall(r"(\w+)=", " ".join(re.findall(r"^def [a-z]\w*\((.*)\):", open(os.path.join(HERE, "../door/heap.py"), encoding="utf-8").read(), re.M))))
    bad += [f"not told: heaps.txt: {o}=" for o in sorted(own) if not re.search(rf"\b{o}\b", x)] + [f"no such: heaps.txt: {o}=" for o in sorted(set(re.findall(r"(?<!\w)([a-z]\w*)=(?!=)", x)) - own)]
    print("\n".join(bad)) if bad else None
    stale = {}
    for (who, o), hit in left.items():
        if not hit: stale.setdefault(who, []).append(o)
    if stale: print("no longer: told now, or no option; take them out of LEFT and LATER: " + "; ".join(f"{who}: {' '.join(o)}" for who, o in stale.items()))
    print(f"asked: {len(all_)} calls, {sum(len(c['takes']) for c in all_.values())} options, {len(left)} of them left out on purpose or not looked at yet") if not bad else None
    return bool(bad)
# A topic that is all about a call or two: what stands anywhere in it is told of them.
ABOUT = {"materials": "material", "sky": "sky", "covers": "cover", "hair": "hair groom"}
# (topic, words of a line in it, the calls that line and what is set in under it is for). A line that goes is named.
EVERY = [
    ("acting", "ACTS  All take", "idle look strike block dodge jump hurt fall gesture stance"),
    ("acting", "All take start=", "express say eyes blink"), ("acting", "POLISH  ", "overlap exaggerate arcs alive ease copy"),
    ("moving", "loop=True: ", "stairs climb swim fly"), ("moving", "Else once, ", "stairs climb swim fly"), ("moving", "CLIMB  ", "climb"),
    ("clay", "these take join=", "ball limb flap meld"), ("clay", "both=True (its", "ball limb flap"), ("sculpt", "On clay too", "limb draw strokes tufts"), ("adopt", "skin=True", "adopt"),
    ("forms", "bulk muscle age", "solid.form"), ("forms", "step from brow", "solid.form"), ("forms", "masc muscle", "solid.form"), ("forms", "Birds: ", "solid.form"), ("forms", "fish shark: ", "solid.form"),
    ("figures", "the other side too", "maw eye horn crust"),
    ("forge", "high= times", "ornament wing medallion tassel blade"), ("forge", "head= of", "hinge hasp handle keyhole"), ("forge", "font= sans", "dial clock knob switch nameplate"),
    ("physics", "Mass comes", "add drop pile physics.scatter settle chain necklace"), ("physics", "  All take seed=", "drop pile physics.scatter settle"),
    ("physics", "holds_at=", "chain necklace"),
]
# What is told of the second is so of the first, and the topic says so.
AS = {("f", "armor"): ("f", "plate"), ("f", "plate"): ("f", "armor"), ("a_solid", "tufts"): ("a_solid", "strokes"), ("tex", "ornament"): ("tex", "engrave"), ("solid", "openwork"): ("tex", "engrave"),
    ("forge", "vehicle"): ("f", "vehicle"), ("a_sim", "slide"): ("a_sim", "hinge"), ("a_sim", "ball"): ("a_sim", "hinge"), ("a_sim", "weld"): ("a_sim", "hinge"),
    ("a_clip", "run"): ("a_clip", "walk")}
# Words before = that are no option of a call.
WORDS = set("x y z slides turns stones v f c tri weights locks sheets".split())  # v, f, c, tri: what np.savez writes; locks, sheets: m.strands takes them among its **options
# Ready-made things, frozen on 30 Dec 2026 (relay-art is a workbench): their pages show how each begins, and a wrong kind or option is answered by the program with
# every one there is. Only that nothing false is told of them is held here.
FROZEN = {"a_clip": "bird insect robot serpent swim",
    "a_set": "at",
    "cave": "dungeon mine natural",
    "f": "armor bird cord fish gun helmet insect panel plate ring robot row serpent wear",
    "folk": "crowd kind piece",
    "forge": "arrow axe bow crossbow dagger fitting flask gun halberd hammer insect mace moving paint pouch quiver rails robot scabbard shield spear staff sword",
    "k": "build put spread",
    "p": "town",
    "room": "bed build ceiling chair corner cupboard desk door floor goods kitchen lamp rug shelf sofa stock table things wall whole window",
    "solid": "label openwork",
    "tex": "body engrave inlay ornament print printed suit",
    "world": "aqueduct castle fish house paving pieces pier portal roads ruin shoal rock sign tree goods temple tower window"}
# Not told on purpose, and why. `who: option option  # why`; tree.* for all calls of one kind.
LEFT = """
solid.settled: fabric rough thick finer floor gap friction gravity points time scale up only at rot  # the words of `relay-art settle`, told above it; the last three as every file
path.taut: gap closed way step  # those of `relay-art taut`: the tool tells them
physics.pile: breaks  # physics.drop alone takes it: the others let down gently
physics.scatter: breaks
physics.settle: breaks
a_clip.attack: kind at hand far high seconds hold power stance style seed start  # another word for strike
material: emit strips  # another word for glow; m.strands says strips itself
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
an_rng.uniform: a b
an_rng.randint: a b
an_rng.gauss: mu sigma
an_rng.choice: items
a_sim.ground: breaks start  # refused: it does not move
cloth.tabard: from  # another word for top
f.add: shape uvscale wear_all  # the first, always in its place; the rest as every shape, core.txt
f.cap: rot  # taken and not read: a bar has its two ends
an_xf.then_after: inner  # shapes and kits have at, rot and .move()
a.sheet: back  # refused by every sheet: the call looks at it for none
"""
# Not told and not looked at yet: a gap to close. Take a line out when its topic has it.
LATER = """
"""
if __name__ == "__main__": sys.exit(main())

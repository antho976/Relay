"""whys.py: who works in a Mem of its own and hands out a reason does not hand out one that lies in there. Every function that closes one it opened, and gives both that
and its caller's place for a reason to another, or returns the reason another gave it that had that, keeps the reason (MEM_KEEP with its root), says it over (`*why = say(m, "%s", *why)`), or is in FINE, with why it is fine. A
reason read after its memory is gone is right most times, empty at others, and seldom seen by a checker: nobody tries every mistake. `list`: tells all it looked at."""
import glob, re, sys
FINE = {
    "adopt/adopt_read": "its words are said in the caller's",
    "ask/viewed_read_by": "no() and read_in say in f.m, the caller's",
    "door/mesh_in": "floats_of says it in m, the caller's",
    "fig/bodied": "its words are said in the caller's",
    "glove/glove_make": "its words are said in the caller's",
    "glove/glove_sewn": "its words are said in the caller's",
    "groom/groom_grow": "its words are said in the caller's",
    "make/make_figure_lies": "what was left out is read into the caller's",
    "make/make_figure_all": "what was left out is read into the caller's",
    "make/make_looked": "all of it is said over, each word of the struct",
    "make/make_recipe": "make_wrong() says it over, in the caller's",
    "motion/clean_apply": "its words are said in the caller's",
    "motion/turning_length": "its words are fixed",
    "orn/openwork_made": "an OrnWrong holds its letters itself",
    "physics/phys_level": "its words are said in the caller's",
    "review/subject_of": "its words are said in the caller's",
    "shoe/shoe_make": "its words are fixed",
    "clay/clay_made": "its words are said in w.say, the caller's",
    "crack/crack_dent": "its words are said in the caller's",
    "crack/torn_off": "its words are said in the caller's",
    "delaunay/delaunay_sheet": "its words are fixed",
    "edit/edit_list": "its words are said in the caller's",
    "edit/edit_places": "its words are said in the caller's",
    "far/afar_whole": "that is no reason but which texels are whose",
    "make/make_staged": "its words are fixed",
    "others/abroad_glb": "its words are fixed",
    "ready/ready_hulls": "its words are fixed",
    "solid/strewn": "its words are said in h->say, the caller's",
    "solid/stroked": "its words are said in h->say, the caller's",
    "solid/solid_burst": "its words are said in the caller's",
    "solid/sculpt_run": "its words are said in w.say, the caller's",
    "solid/worked": "its words are said in w->say, the caller's",
    "solid/solid_spill": "its words are fixed",
    "solid/made_of": "its words are said in the caller's",
}
REASON = re.compile(r"(?:const char \*\*|Why \*|(?:\w+Wrong|\w*Notes) \*)(\w+)$")
CALL = re.compile(r"\b(\w+)\(((?:[^()]|\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\))*)\)")


def calls(text):
    for c in CALL.finditer(text):
        yield c.group(1), [x.strip() for x in c.group(2).split(",")], c.start()
        yield from ((n, a, c.start() + len(c.group(1)) + 1 + k) for n, a, k in calls(c.group(2)))


bad, seen, used = 0, 0, set()
for f in sorted(glob.glob("*/*.c")):
    if re.search(r"/(test|fuzz)|^other/", f): continue
    for m in re.finditer(r"^[A-Za-z_][^\n;{}=]*?\b(\w+)\(([^\n]*)\) \{(?:([^\n]*)\}$|(.*?)^\})", open(f, encoding="utf-8").read(), re.M | re.S):
        name, text = m.group(1), m.group(3) or m.group(4) or ""
        outs = [x.group(1) for x in map(REASON.search, m.group(2).split(", ")) if x]
        gives = re.match(r"(?:static )?(?:Why|const char \*) ?\w+\(", m.group(0))
        for own in set(re.findall(r"mem_open\(&(\w+)\)", text)) if outs or gives else ():
            if "mem_close(" not in text: continue
            # Under its other name, and whatever holds it.
            its = {"&" + own} | set(re.findall(r"\*(\w+) = &%s\b" % own, text))
            its |= {"&" + x for x, of in re.findall(r"\b(\w+) = (?:\(\w+\))?\{([^;]*)\};", text) if re.search(r"(?<!\w)(%s)\b" % "|".join(map(re.escape, its)), of)}
            given = {(c, x) for c, a, at in calls(text) if c not in ("mem_keep", "MEM_KEEP") and its & set(a) for x in a}
            back = {(c, v) for c, a, at in calls(text) if its & set(a) for v in re.findall(r"\b(\w+) = [^;]*$", text[:at][-300:]) if re.search(r"return %s;" % v, text)} if gives else set()
            for why in [*outs, *(f"={v}" for v in {v for c, v in back})]:
                to = [c for c, x in given if x == why] + [c for c, v in back if "=" + v == why]
                if not to: continue
                seen += 1
                star, why = ("", why[1:]) if why[0] == "=" else (r"\*", why)
                kept = re.search(r"MEM_ROOT\(%s%s\)" % (star, why), text) or re.search(r"%s%s = [^;]*\"[^\"]*%%s[^;]*%s%s\b" % (star, why, star, why), text)
                at = f"{f.split('/')[0]}/{name}"
                used.add(at)
                if len(sys.argv) > 1: print(f"{f} {name}: {', '.join(to)}: {'kept or said over' if kept else FINE.get(at, 'NOBODY KNOWS')}")
                elif not kept and at not in FINE: print(f"{f}: {name} closes {own}, and the reason {to[0]} gives it may lie in there: keep it, say it over, or say in whys.py why it is fine"); bad = 1
for x in FINE.keys() - used: print(f"whys.py: {x} is not there any more"); bad = 1
if not bad: print(f"whys: {seen}, each outlives its memory")
sys.exit(bad)

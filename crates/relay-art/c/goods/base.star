# What all goods are written with. A good is a function of `o` (its words: state, seed, color, label, rng) that gives back `g`: parts, each with its
# material, and how those are painted. Metres; it stands on z = 0 round the origin, its front to -Y. Nothing is painted by where it is in the
# asset, only by marks, noise and its own form: goods are put down anywhere, by the dozen, in one asset.
n = tex.noise
layer = tex.layer
def new(o): return {"parts": [], "paint": {}, "stuff": {}, "o": o}
def put_(g, solid_, mat, paint=None, at=(0, 0, 0), rot=(0, 0, 0)):
    g["parts"].append((solid_, mat, at, rot))
    if paint != None and mat not in g["paint"]: g["paint"][mat] = paint
    return g
def glass(g, name, color="#eef4f2", depth=.03, rough=.03): g["stuff"][name] = {"glass": 1, "ior": 1.5, "depth": depth, "color": color, "rough": rough}
def stuff(g, name, **k): g["stuff"][name] = k
def is_(o, *states): return o["state"] in states
def years(o): return {"new": (.12, .08, .1), "used": (.5, .35, .4), "old": (.85, .7, .9)}.get(o["state"], (.2, .15, .2))
def like(o, name, color=None, kind=None, more=0, **k):
    w, d, a = years(o)
    if color != None: k["color"] = color
    if kind != None: k["kind"] = kind
    return [tex.like(name, wear=min(1, w + more), dirt=min(1, d + more), age=min(1, a + more), seed=1 + (o["seed"] if seed == None else seed) % 50, **k)]
def pick(o, list_): return list_[int(o["rng"].random() * 7919) % len(list_)]
def own(o, usual): return o["color"] if o["color"] != None else usual
def words(o, *usual):
    l = o["label"]
    if l == None: return list(usual)
    l = [l] if type(l) == "string" else list(l)
    return l + list(usual)[len(l):]
def age_of(o): return {"new": 0, "used": .3, "old": .9, "rotten": .8}.get(o["state"], 0)
# A label's paper and what is on it.
def printed(o, kind, size, words_=[], inks=None, paper="#efe8d8", rough=.55, fold=0, bare=False, seed=None, **k):
    top = tex.print(kind, words=words_, inks=inks or [], size=size, fold=fold, seed=1 + (o["seed"] if seed == None else seed), age=age_of(o), rough=rough, **k)
    fray = [layer(color="#5a4630", mask=n("fbm", .05, rough=.7, seed=3).step(.62, .8) * (.35 if is_(o, "old", "rotten") else 0))] if is_(o, "old", "rotten") else []
    return ([] if bare else [layer(color=paper, rough=min(1, rough + .1), metal=0)]) + [top] + fray
def paper(o, color="#efe6d2", rough=.8): return [layer(color=tex.ramp(n("fbm", .02, rough=.7), [color, color, "#d8c9a4" if is_(o, "old") else color]), rough=rough, height=n("fbm", .002, rough=.7) * .00003)]
# A shape turned round z.
def turned(prof, seg=28, at=(0, 0, 0), **k): return solid.lathe(prof, seg=seg, at=at, **k)
def bar(pts, r, seg=10, **k): return solid.tube(pts, r, seg=seg, **k)
def ring(r, t, z=0, seg=28, side=8): return solid.tube([(r * cos(2 * pi * i / seg), r * sin(2 * pi * i / seg), z) for i in range(seg)], t, seg=side, closed=True)
def wrapped(size, r, at=(0, 0, 0)): return solid.label((min(size[0], 2 * pi * (r if type(r) != "tuple" else max(r)) * .998), size[1]), r=r, at=at)
def mm(*pts): return [(x * .001, y * .001) for x, y in pts]
def m3(*pts): return [tuple([v * .001 for v in p]) for p in pts]
# What went off: brown and sunk, then mould on it.
def rot_(o, much=.5, color="#2b1a0c"):
    if not is_(o, "rotten"): return []
    s = o["seed"]
    bad = (n("fbm", .035, rough=.62, warp=.4, seed=s + 3) + tex.mark("bad") * .35).step(.62 - much * .3, .74 - much * .2)
    return [layer(color=tex.ramp(n("fbm", .01, rough=.7, seed=s), [color, "#4a2f14"]), rough=.75, mask=bad),
        layer(color=tex.ramp(n("fbm", .004, rough=.8, seed=s + 1), ["#5d6f58", "#a9b79c", "#e6e9da"]), rough=1, height=n("fbm", .0016, rough=.8) * .0009,
              mask=(n("fbm", .022, rough=.7, warp=.3, seed=s + 8) + bad * .12).step(.60, .68) * bad)]
def plate_(outer, t=.001, **k): return solid.sheet(outer, holes=k.pop("holes", []), t=t, **k)
def clay(fine): return solid.clay(fine=fine)
# Teeth went in here: a wide bite of small ones.
def bite(c, at, way, r=.017, mark="bite"):
    l = max(vec.length(way), 1e-6)
    x, y, z = way[0] / l, way[1] / l, way[2] / l
    side = vec.norm(vec.cross((x, y, z), (0, 0, 1) if abs(z) < .8 else (1, 0, 0)))
    c = c.ball(at, r, cut=True, join=0, mark=mark)
    for i in range(7):
        a = (i - 3) * .42
        p = tuple([at[k] - (x, y, z)[k] * r * .72 * cos(a) + side[k] * r * .80 * sin(a) for k in range(3)])
        c = c.ball(p, r * .36, cut=True, join=.0004, mark=mark)
    return c
def flesh(mark, colors, size=.004, rough=.4, high=.0004): return layer(color=tex.ramp(n("fbm", size, rough=.7), colors), rough=rough, height=n("fbm", size * .7, rough=.7) * high, fill=1, mask=tex.mark(mark).step(.4, .6))
KINDS = {}
def kind(name, fn, family, states=["new"], high=.1): KINDS[name] = {"fn": fn, "family": family, "states": states}

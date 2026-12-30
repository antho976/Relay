# ---- what turns, runs through or holds. The middle of what turns is the origin, z its axle.
def ring_(r0, r1, z0, z1, n=64): return solid.lathe([(r0, z0), (r1, z0), (r1, z1), (r0, z1), (r0, z0)], seg=n, sharp=0)
def wheel_(o):
    r = min(o.w, o.d) / 2; h = o.h; rim = r * o.rim; hub = r * o.hub; hole = hub * .45; k = (o.w / 2 / r, o.d / 2 / r, 1); parts = [("rim", ring_(r - rim, r, -h * .5, h * .5)), ("hub", ring_(hole, hub, -h * .5, h * .5, 32))]
    if hub >= r - rim: return "its hub and its rim leave nothing between them"
    if o.spokes == 0: parts.append(("spokes", ring_(hub * .9, r - rim * .9, -h * .14, h * .14)))
    b = min(h * .42, 2 * pi * hub / max(o.spokes, 1) * .7)
    for i in range(o.spokes): a = 2 * pi * i / o.spokes; parts.append(("spokes", bar_((hub * .8 * sin(a), hub * .8 * cos(a), 0), ((r - rim * .8) * sin(a), (r - rim * .8) * cos(a), 0), h * .5, b, .8)))
    return [(n, s.move(scale=k)) for n, s in parts] if k != (1, 1, 1) else parts, [seat_("axle", (0, 0, h / 2), UP, None, (hole, hole)), seat_("back", (0, 0, -h / 2), DOWN, None, (hole, hole)), seat_("hub", (0, 0, h / 2), UP, None, (hub, hub)), seat_("rim", (0, 0, 0), UP, None, (o.w / 2, o.d / 2)), seat_("tread", (0, -o.d / 2, 0), FRONT, UP, (o.w * .1, h / 2))]
kind("wheel", wheel_, (.60, .60, .07), [("spokes", 8, 0, 60), ("hub", .22, .05, .8), ("rim", .12, .02, .6)], None, ["rim", "hub", "spokes"], words=["handwheel", ("disc", {"spokes": 0})])
def tyre_(o):
    r = o.w / 2; hole = r * o.hole; h = o.h / 2; t = o.wall; c = o.round * min(h, r - hole) * .8; g = h * .18
    if t * 2 > r - hole or t > h * .8: return "its wall is %g thick, more than fits between %g and %g" % (t, hole, r)
    line = [(hole, -h * .72), (mix(hole, r, .5), -h)] + ([(r - c * (1 - sin(a)), -h + c * (1 - cos(a))) for a in [pi / 2 * i / 6 for i in range(7)]] if c > 0 else [(r, -h)])
    n = o.grooves; w_ = h - c; mid = []
    for i in range(n): m = -w_ + 2 * w_ * (i + .5) / n; e = w_ / n * .28; mid += [(r, m - e), (r - t * .35, m - e), (r - t * .35, m + e), (r, m + e)]
    outer = line + mid + [(x, -z) for x, z in line[::-1]]
    q = [(hole, h * .72 - t), (mix(hole, r, .5), h - t)] + ([(r - t - max(c - t, 0) * (1 - sin(a)), h - t - max(c - t, 0) * (1 - cos(a))) for a in [pi / 2 * i / 6 for i in range(7)]] if c > t else [(r - t, h - t)])
    inside = q + [(x, -z) for x, z in q[::-1]]
    prof = outer + inside; body = solid.lathe(prof + [prof[0]], seg=64, sharp=0)
    return [("tyre", body)], [seat_("hole", (0, 0, 0), UP, None, (hole, hole)), seat_("side", (0, -mix(hole, r, .5), h), UP, None, (r * .1, (r - hole) * .3)), seat_("tread", (0, -r, 0), FRONT, UP, (r * .1, h * .8))]
kind("tyre", tyre_, (.64, .64, .21), [("hole", .62, .1, .95), ("round", .35, 0, 1), ("grooves", 3, 0, 12)], .014, fit=lambda u, w: tuple([v * w[0] / u[0] / .625 for v in u]), words=["tire"])
def gear_(o):
    m = o.w / (o.teeth + 2); r = o.w / 2 - m * 2.3
    if o.w * o.hole / 2 >= r * .96: return "its hole leaves no teeth"
    return [("gear", solid.gear(o.teeth, m, o.h, hole=o.w * o.hole / 2, spokes=o.spokes).move((0, 0, -o.h / 2)))], [seat_("axle", (0, 0, o.h / 2), UP, None, (o.w * o.hole / 2, o.w * o.hole / 2)), seat_("back", (0, 0, -o.h / 2), DOWN, None, (o.w * o.hole / 2, o.w * o.hole / 2)), seat_("tooth", (0, -o.w / 2 + m, 0), FRONT, UP, (m, o.h / 2))]
kind("gear", gear_, (.12, .12, .02), [("teeth", 18, 6, 200), ("hole", .16, .02, .85), ("spokes", 0, 0, 12)], fit=lambda u, w: tuple([v * w[0] / u[0] / .16 for v in u]), words=["cog", "cogwheel", "sprocket"])
def pipe_(o):
    r = min(o.w, o.d) / 2; pts = [tuple(p) for p in o.path] if o.path else [(0, 0, 0), (0, 0, o.h)]
    if o.path: r = (o.asked if type(o.asked) == "float" else min(o.asked[0], o.asked[1]) if o.asked else .06) / 2
    f = r * 1.7 if o.flange > 0 else r; bend = 0
    if not o.path and o.bend > 0:
        r = o.w / 2 / (1.7 if o.flange > 0 else 1); f = o.w / 2; a = radians(o.bend); up = o.h - (r if o.bend > 60 else 0); reach = max(o.d - f, f); pts = [(0, 0, 0), (0, 0, up - (0 if o.bend >= 89 else reach / tan(a))), (0, reach, up)] if o.bend < 90 else [(0, 0, 0), (0, 0, up), (0, reach, up - reach * tan(a - pi / 2) * .9)]
        if pts[1][2] <= r: return "with this size it has no room to bend: make it higher or not as deep"
    elif not o.path and o.flange > 0: r = r / 1.7
    if o.wall >= r * .95: return "its wall is %g thick, more than fits in it, %g wide" % (o.wall, r * 2)
    if len(pts) > 2: pts = [tuple(p) for p in path.round(pts, r * 3)]
    a, b = vec.norm(vec.sub(pts[0], pts[1])), vec.norm(vec.sub(pts[-1], pts[-2])); long_ = [vec.add(pts[0], vec.mul(a, r))] + pts + [vec.add(pts[-1], vec.mul(b, r))]
    parts = [("pipe", solid.sweep("round", pts, size=r * 2, seg=32))]; hole = solid.sweep("round", long_, size=(r - o.wall) * 2, seg=32); t = o.flange * r * .8
    if o.flange > 0:
        for p, w in ((pts[0], a), (pts[-1], b)): parts.append(("flanges", solid.sweep("round", [p, vec.add(p, vec.mul(w, -t))], size=r * 3.4, seg=40)))
    return [(n, s.cut(hole)) for n, s in parts], [seat_("end", pts[-1], b, None, (f, f)), seat_("base", pts[0], a, None, (f, f)), seat_("mouth", pts[-1], b, None, (r - o.wall, r - o.wall)), seat_("middle", path.even(pts, n=3)[1], vec.norm(vec.sub(path.even(pts, n=9)[5], path.even(pts, n=9)[4])), None, (r, r))]
kind("pipe", pipe_, (.06, .24, .36), [("bend", 90., 0, 150), ("flange", 0., 0, 1)], .005, ["pipe", "flanges"], ["path"], fit_not, words=["tube", "duct", "elbow"])
KINDS["pipe"]["fit"] = lambda u, w: tuple([v * w[0] / u[0] for v in u])
def valve_(o):
    r = o.w / 2 / max(o.wheel, 1); h = o.h; z = h / 2; q = o.d - r; ww = r * 2 * o.wheel; parts = [("body", solid.lathe([(0, 0), (r, 0), (r, h * .1)] + soft_([(r * .62, h * .1), (r * .62, h * .22), (r * .92, h * .38), (r * .96, h * .5), (r * .92, h * .62), (r * .62, h * .78), (r * .62, h * .9)], 26) + [(r, h * .9), (r, h), (0, h)], seg=40, sharp=0))]
    hw = min(ww, h) / 2; parts.append(("stem", solid.cyl(r * .52, q * .5, at=(0, q * .25 + r * .4, z), rot=(-90, 0, 0), seg=24))); parts.append(("stem", solid.cyl(r * .16, q * .62, at=(0, q * .69, z), rot=(-90, 0, 0), seg=16)))
    turn = lambda s: s.move((0, q - q * .07, z), (-90, 0, 0)); parts.append(("wheel", turn(ring_(hw * .84, hw, -q * .07, q * .07, 40)))); parts.append(("wheel", turn(solid.cyl(hw * .24, q * .14, seg=16))))
    for i in range(o.spokes): a = 2 * pi * i / max(o.spokes, 1); parts.append(("wheel", turn(bar_((0, 0, 0), (hw * .9 * cos(a), hw * .9 * sin(a), 0), q * .07, hw * .16))))
    hole = solid.cyl(r * .55, h * 1.2, at=(0, 0, z), seg=32); parts[0] = ("body", parts[0][1].cut(hole)); parts[1] = ("stem", parts[1][1].cut(hole))
    return parts, [seat_("end", (0, 0, h), UP, None, (r, r)), seat_("base", (0, 0, 0), DOWN, None, (r, r)), seat_("wheel", (0, q, z), BACK, UP, (hw, hw))]
kind("valve", valve_, (.09, .19, .16), [("wheel", 1.2, .4, 2), ("spokes", 4, 1, 8)], None, ["body", "stem", "wheel"], words=["tap", "faucet"])
def spring_(o):
    t = o.wire * o.w * .5; r = o.w / 2 - t / 2
    if o.turns * t > (o.h - t) * .98: return "%d turns of a wire %g thick are %g high even touching, more than fits in %g: fewer `turns`, or a thinner `wire`" % (o.turns, t, (o.turns + 1) * t, o.h)
    return [("spring", solid.spring(r, o.h - t, turns=o.turns, wire=t, r2=r * o.taper).move((0, 0, 0)))], [seat_("end", (0, 0, o.h), UP, None, (o.w / 2 * o.taper, o.w / 2 * o.taper)), seat_("base", (0, 0, 0), DOWN, None, (o.w / 2, o.w / 2))]
kind("spring", spring_, (.05, .05, .11), [("turns", 7, 1, 60), ("wire", .2, .03, .8), ("taper", 1., .2, 1)], words=["coil"])
def chain_(o):
    line = [tuple(p) for p in o.path] if o.path else [(0, 0, 0), (0, 0, o.h)]; w = o.w if not o.path or type(o.asked) != "float" else o.asked; t = w * o.wire; l = w * o.long
    a, b = vec.norm(vec.sub(line[0], line[1])), vec.norm(vec.sub(line[-1], line[-2])); all_ = path.length(line)
    if l > all_ * .99: return "one link is %g long, and all of it only %g" % (l, all_)
    links = solid.chain(line, t, length=l, width=w)
    return [("chain", links if o.path else links.move((0, 0, 0), (0, 0, 45)))], [seat_("end", line[-1], b, None, (w / 2, t / 2)), seat_("base", line[0], a, None, (w / 2, t / 2))]
kind("chain", chain_, (.03, .03, .30), [("wire", .27, .05, .31), ("long", 1.5, 1.1, 4)], takes=["path"], fit=fit_not, loose=True, words=["links"])
def hinge_(o):
    # Two leaves flat on z = 0, its pin along y between them; open turns the left one up.
    w, d, h, t = o.w, o.d, o.h, o.wall; r = h / 2; n = o.knuckles; g = d * .006; parts = []
    if t > h * .7: return "its leaves are %g thick, more than fits in %g" % (t, h)
    def lift(s): return s.move((0, 0, -r)).move((0, 0, r), (0, -o.open, 0)) if o.open else s
    holes = []; k = o.holes
    for sx in (-1, 1):
        leaf = box_(min(sx * w / 2, 0), max(sx * w / 2, 0), -d / 2, d / 2, 0, t).cut(solid.cyl(r * 1.08, d * 2, at=(0, 0, r), rot=(90, 0, 0), seg=24))
        name = "left leaf" if sx > 0 else "right leaf"
        for i in range(k):
            y = -d / 2 + d * (i + .5) / k; x = sx * mix(r, w / 2, .56 + (0 if k < 3 else .14 if i % 2 else -.14)); a = min(w * .045, d / max(k, 1) * .2)
            leaf = leaf.cut(solid.lathe([(0, -t), (a, -t), (a, t * .4), (a * 2, t * 1.01), (a * 2, t * 2), (0, t * 2)], at=(x, y, 0), seg=20)); holes.append((x, y, sx, a))
        for i in range(n):
            if (i % 2 == 0) != (sx < 0): continue
            y0, y1 = -d / 2 + d * i / n + g, -d / 2 + d * (i + 1) / n - g
            leaf = leaf.join(solid.cyl(r, y1 - y0, at=(0, (y0 + y1) / 2, r), rot=(90, 0, 0), seg=24), box_(min(0, sx * r * 1.4), max(0, sx * r * 1.4), y0, y1, 0, t))
        for i in range(n):
            if (i % 2 == 0) == (sx < 0): continue
            leaf = leaf.cut(box_(min(0, sx * r * 1.45), max(0, sx * r * 1.45), -d / 2 + d * i / n - (g if i else 0), -d / 2 + d * (i + 1) / n + (g if i < n - 1 else 0), -t, h * 2))
        leaf = leaf.cut(solid.cyl(r * .5, d * 2, at=(0, 0, r), rot=(90, 0, 0), seg=16)); parts.append((name, lift(leaf) if sx > 0 else leaf))
    parts.append(("pin", solid.cyl(r * .52, d, at=(0, 0, r), rot=(90, 0, 0), seg=16)))
    a = radians(o.open); up = lambda x, z: (x * cos(a) - (z - r) * sin(a), r + x * sin(a) + (z - r) * cos(a)); m = mix(r, w / 2, .5); q = up(m, t); l = [seat_("right leaf", (-m, 0, t), UP, None, (w * .2, d / 2)), seat_("left leaf", (q[0], 0, q[1]), (-sin(a), 0, cos(a)), BACK, (w * .2, d / 2)), seat_("base", (0, 0, 0), DOWN, None, (w / 2, d / 2)), seat_("pin", (0, d / 2, r), BACK, UP, (r * .52, r * .52))]
    for x, y, sx, b in holes:
        p = up(x, t) if sx > 0 else (x, t); l.append(seat_("hole", (p[0], y, p[1]), (-sin(a), 0, cos(a)) if sx > 0 else UP, BACK, (b, b)))
    return parts, l
kind("hinge", hinge_, (.075, .10, .010), [("knuckles", 5, 2, 15), ("open", 0., 0, 175), ("holes", 3, 0, 8)], .0028, ["left leaf", "right leaf", "pin"], fit=fit_y)
def latch_(o):
    # A bolt that slides to the left (+x) into its keeper; slid: how far it is out, 0 to 1.
    w, d, h, t = o.w, o.d, o.h, o.wall; r = min(d * .2, (h - t) * .42); z = t + r; e = w * .72; out = w * .24 * o.slid; x0 = -w / 2
    if t > h * .5: return "its plate is %g thick, more than fits in %g" % (t, h)
    parts = [("plate", box_(x0, x0 + e, -d / 2, d / 2, 0, t)), ("keeper", box_(w / 2 - w * .16, w / 2, -d / 2, d / 2, 0, t))]
    loop = lambda x, b, name: (name, box_(x - b / 2, x + b / 2, -r * 1.9, r * 1.9, t * .5, min(z + r * 1.4, h)).cut(solid.cyl(r * 1.08, w, at=(x, 0, z), rot=(0, 90, 0), seg=20)))
    parts += [loop(x0 + e * .60, w * .08, "plate"), loop(x0 + e * .90, w * .08, "plate"), loop(w / 2 - w * .08, w * .09, "keeper")]; a, b = x0 + w * .02 + out, x0 + e * .98 + out
    parts.append(("bolt", solid.cyl(r, b - a, at=((a + b) / 2, 0, z), rot=(0, 90, 0), seg=20))); m = x0 + e * .12 + out
    parts.append(("bolt", solid.cyl(r * .5, h - z, at=(m, 0, (h + z) / 2), seg=16)))
    return parts, [seat_("knob", (m, 0, h), UP, None, (r * .5, r * .5)), seat_("plate", (x0 + e / 2, 0, t), UP, None, (e / 2, d / 2)), seat_("keeper", (w / 2 - w * .08, 0, t), UP, None, (w * .08, d / 2)), seat_("base", (0, 0, 0), DOWN, None, (w / 2, d / 2)), seat_("end", (b, 0, z), LEFT, UP, (r, r))]
kind("latch", latch_, (.13, .045, .024), [("slid", 1., 0, 1)], .0025, ["plate", "bolt", "keeper"], fit=lambda u, w: tuple([v * min(1, (w[0] or w[1]) * .9 / u[0]) for v in u]), loose=True, words=["bolt lock", "deadbolt"])
def buckle_(o):
    w, d, h = o.w, o.d, o.h; t = min(w, d) * o.thick; r = o.round * min(w, d) / 2; f = solid.sheet(corners_(w, d, r), [corners_(w - 2 * t, d - 2 * t, max(r - t, r * .25))], h * .62, bev=0); parts = [("frame", f)]; x = -w * o.bar / 2
    if o.bar > 0: parts.append(("frame", box_(x - t * .4, x + t * .4, -d / 2 + t * .5, d / 2 - t * .5, h * .06, h * .56)))
    else: x = -w / 2 + t / 2
    p = t * .62; parts.append(("prong", solid.sweep("round", path.spline([(x - t * .55, 0, h * .3), (x, 0, h - p / 2), (x + t * .9, 0, h * .62 + p * .1), (w / 2 - t, 0, h * .62 + p * .2), (w / 2 - t * .1, 0, h * .62 + p * .3)], 20), size=p, seg=10, up=BACK)))
    return parts, [seat_("bar", (x, 0, h * .3), RIGHT, UP, (d / 2 - t, h * .3)), seat_("end", (w / 2, 0, h * .3), LEFT, UP, (d / 2, h * .3)), seat_("base", (0, 0, 0), DOWN, None, (w / 2, d / 2))]
kind("buckle", buckle_, (.05, .046, .009), [("round", .35, 0, 1), ("thick", .12, .04, .4), ("bar", 0., 0, .9)], None, ["frame", "prong"], fit=lambda u, w: tuple([v * (w[0] or w[1]) * 1.32 / u[1] for v in u]), loose=True, words=["clasp"])
def screw_(o):
    # Its shank goes below z = 0, into what it holds; its head stands on it.
    r = o.w / 2; s = r * o.shank; hh = r * {"flat": .5, "round": .8, "hex": .75, "square": .75, "socket": 1.0}[o.how]; l = o.h - hh
    if l <= s: return "with a head %g wide, %g is too short for it" % (o.w, o.h)
    if o.how == "flat": head = solid.lathe([(0, -hh), (s, -hh), (r, 0), (0, 0)], seg=32).cut(box_(-r * 1.2, r * 1.2, -r * .12, r * .12, -hh * .4, hh)); hh = 0; l = o.h
    elif o.how == "round": head = solid.lathe([(0, 0), (r, 0)] + [(r * cos(pi / 2 * i / 8), hh * sin(pi / 2 * i / 8)) for i in range(1, 8)] + [(0, hh)], seg=32, sharp=0).cut(box_(-r * 1.2, r * 1.2, -r * .12, r * .12, hh * .55, hh * 2))
    elif o.how == "socket": head = solid.cyl(r, hh, at=(0, 0, hh / 2), seg=32).cut(solid.cyl(r * .52, hh, at=(0, 0, hh * .95), seg=6))
    else: n = 6 if o.how == "hex" else 4; head = solid.cyl(r, hh, at=(0, 0, hh / 2), rot=(0, 0, 0 if n == 6 else 45), seg=n)
    shaft = solid.cyl(s, l, at=(0, 0, -l / 2), seg=24); parts = [("head", head)]
    if o.thread > 0:
        a = (l - s) * o.thread; p = max(s * .5, a / 60); shaft = solid.lathe([(0, 0), (s, 0), (s, -(l - a - s * .4)), (s * .84, -(l - a)), (s * .8, -(l - s * .9)), (s * .2, -l), (0, -l)][::-1], seg=24, sharp=0)
        parts.append(("thread", solid.thread(s, a, p, deep=s * .24).move((0, 0, -(l - a * .02) + s * .6))))
    parts.insert(1, ("shank", shaft))
    return parts, [seat_("head", (0, 0, hh), UP, None, (r, r)), seat_("base", (0, 0, 0), DOWN, None, (s, s)), seat_("tip", (0, 0, -l), DOWN, None, (s * .2, s * .2))]
kind("screw", screw_, (.012, .012, .045), [("how", "flat", ["flat", "round", "hex", "square", "socket"]), ("shank", .5, .2, .95), ("thread", .7, 0, 1)], None, ["head", "shank", "thread"], fit=lambda u, w: tuple([v * w[0] * 1.95 / u[0] for v in u]), words=[("bolt", {"how": "hex"}), ("nail", {"size": (.008, .008, .07), "thread": 0., "shank": .4})])

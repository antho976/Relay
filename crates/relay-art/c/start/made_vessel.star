# ---- hollow, round to square: neck its mouth's width, shoulder how high its body goes, round how softly it runs, square its section
def necked(o, foot, lip=.10, liph=.03):
    f = foot; m = o.neck; s = o.shoulder; rd = o.round; zb = s * (.03 + .47 * rd); zs = max(s * (1 - .42 * rd), zb); zn = min(s + (1 - s) * (.35 + .25 * rd), 1 - liph * 1.5)
    line = [(mix(f, 1, sin(t * pi / 2)), zb * (1 - cos(t * pi / 2)) if rd > .05 else zb * t) for t in steps_(8 if rd > .05 else 1)]
    if zs > zb + .001: line += [(1, zs)]
    line += [(mix(mix(1, m, t), m + (1 - m) * (1 + cos(pi * t)) / 2, clamp(rd * 1.6, 0, 1)), mix(zs, zn, t)) for t in steps_(12 if rd > .02 else 1)[1:]]
    l = min(1, m * (1 + lip)); z = 1 - liph
    if l > m + .002: line += [(m, z - liph * .35), (l, z)]
    line += [(l if l > m + .002 else m, 1)]
    return [(r, q * o.h) for r, q in line], zn
def vessel_seats(o, line, inside, side, tall):
    ax, ay = o.w / 2, o.d / 2; r = line[-1][0]; i = inside[-1]; f = inside[0]
    return [seat_("mouth", (0, 0, o.h), UP, None, (i[0] * ax - i[2], i[0] * ay - i[2])), seat_("rim", (0, 0, o.h), UP, None, (r * ax, r * ay)),
        seat_("inside", (0, 0, o.wall), UP, None, (f[0] * ax - f[2], f[0] * ay - f[2])), seat_("base", (0, 0, 0), DOWN, None, (line[0][0] * ax, line[0][0] * ay))] + sides_(line, side, o.w, o.d, tall)
def thin_(o): return "its walls are %g thick, more than fits in %g by %g" % (o.wall, o.w, o.d) if o.wall > min(o.w, o.d) * .4 or o.wall > o.h * .6 else None
# One's own line instead: (r, z) in metres from the foot up the outside to the lip; how wide and high it is then follows from it.
def own_line(o):
    p = [(r, z - o.profile[0][1]) for r, z in o.profile]; w = max([r for r, _ in p]); h = p[-1][1]
    if len(p) < 2 or h <= 0 or w <= 0: return "its profile goes from the foot up its outside to the lip, [(r, z), ..]"
    return struct(w=w * 2, d=w * 2 * o.d / o.w, h=h, wall=o.wall), [(max(r / w, .01), z) for r, z in p]
def bottle_(foot, lip, liph):
    def fn(o):
        if o.profile:
            g = own_line(o)
            if type(g) == "string": return g
            o_, line = g; neck = o_.h * .9; side = o_.h * .4
        else: o_ = o; line, zn = necked(o, foot, lip, liph); neck = o.h * (zn + 1 - liph) / 2; side = o.h * o.shoulder * .5
        if thin_(o_): return thin_(o_)
        body, inside = shell_(line, o_.wall, o_.w, o_.d, o.square); r = at_height(line, neck)[0]
        return [("body", body)], vessel_seats(o_, line, inside, side, side * .7) + [seat_("neck", (0, 0, neck), UP, None, (r * o_.w / 2, r * o_.d / 2))]
    return fn
def cup_(o):
    if o.profile:
        g = own_line(o)
        if type(g) == "string": return g
        o_, line = g
    else: o_ = o; line = [(o.foot + (1 - o.foot) * mix(t, sin(t * pi / 2), o.round), o.h * (mix(t, 1 - cos(t * pi / 2), o.round) if o.round > 0 else t)) for t in steps_(14 if o.round > .02 else 1)]
    if thin_(o_): return thin_(o_)
    body, inside = shell_(line, o_.wall, o_.w, o_.d, o.square)
    return [("body", body)], vessel_seats(o_, line, inside, o_.h * .52, o_.h * .33)
ROUND, SQUARE = lambda v: ("round", v, 0, 1), ("square", 0., 0, 1)
kind("bottle", bottle_(.9, .16, .035), (.075, .075, .30), [("neck", .36, .08, 1), ("shoulder", .62, .1, .95), ROUND(.35), SQUARE], .003, takes=["profile"], words=["flask", "vial", "phial"])
kind("jar", bottle_(.86, .06, .06), (.11, .11, .14), [("neck", .78, .08, 1), ("shoulder", .8, .1, .95), ROUND(.35), SQUARE], .004, takes=["profile"], words=["pot", "urn", "canister"])
kind("vase", bottle_(.5, .22, .02), (.16, .16, .30), [("neck", .42, .08, 1), ("shoulder", .66, .1, .95), ROUND(.9), SQUARE], .006, takes=["profile"], words=["amphora"])
kind("cup", cup_, (.08, .08, .095), [("foot", .8, .05, 1), ROUND(.25), SQUARE], .004, takes=["profile"], words=["mug", "beaker", "tumbler", ("glass", {"size": (.07, .07, .12), "foot": .85, "round": .1})])
kind("bucket", cup_, (.29, .29, .28), [("foot", .72, .05, 1), ROUND(0.), SQUARE], .004, takes=["profile"], words=["pail", ("tub", {"size": (.62, .62, .34), "foot": .86})])
kind("bowl", cup_, (.18, .18, .075), [("foot", .36, .05, 1), ROUND(1.), SQUARE], .005, takes=["profile"], words=["dish", ("plate", {"size": (.25, .25, .025), "foot": .6, "round": .5}), ("basin", {"size": (.40, .40, .14)})])

# ---- what goes on them. `sunk`: on a place its foot goes in a little, so that no gap shows where that is round.
def lid_(o):
    if o.wall > o.h * .9: return "it is %g high and its wall %g thick" % (o.h, o.wall)
    line = [(1, 0), (1, o.h * mix(1, .28, o.dome) if o.dome > 0 else o.h - o.wall * 0)]; e = line[-1][1]
    if o.dome > 0: line += [(cos(t * pi / 2), e + (o.h - e) * sin(t * pi / 2)) for t in steps_(10)[1:-1]]
    else: line = [(1, 0), (1, o.h)]
    ax, ay = o.w / 2, o.d / 2; sec = section_(48, o.square); ring = lambda r, z, off=0: [(x * max(r * ax - off, ax * .004), y * max(r * ay - off, ay * .004), z) for x, y in sec]
    t = o.wall; loops = [ring(1, 0)] + [ring(r, z) for r, z in line[1:]]
    under = [(r, z - t, 0) if i else (r, z, 0) for i, (r, z) in enumerate(line)]
    # Hollow below where it is high enough for it.
    if o.h > t * 1.5:
        inner = [ring(1, 0, t), ring(1, max(e - t, t * .05), t)] + ([ring(max(r - t / ax, .01), z - t) for r, z in line[2:]] if o.dome > 0 else [])
        body = solid.loft(inner[::-1] + loops)
    else: body = solid.loft(loops)
    parts = [("lid", body)]; k = .82
    if o.plug > 0: parts.append(("plug", solid.loft([ring(k, -o.plug * o.w), ring(k, max(e - t * .5, t * .4))])))
    return parts, [seat_("top", (0, 0, o.h), UP, None, (ax * .22, ay * .22)), seat_("base", (0, 0, 0), DOWN, None, (ax, ay)), seat_("front", (0, -ay, e / 2), FRONT, UP, (ax * .4, e / 2))]
kind("lid", lid_, (.08, .08, .018), [("dome", .6, 0, 1), ("plug", 0., 0, 1), SQUARE], .003, ["lid", "plug"], fit=lambda u, w: tuple([v * 1.03 for v in fit_over(u, w)]), words=["cap", "cover"])
def handle_(o):
    # A bow from (0, -d/2, 0) out to z = h and back in at (0, d/2, 0): x its width, `thick` through it.
    t = o.h * o.thick; e = o.d / 2 - t / 2; hi = o.h - t / 2; p = 2 / max(1 - (1 - o.round) * .8, .05); path_ = [(0, -e, -o.sunk)] if o.sunk else []
    for i in range(25):
        a = pi * i / 24; c, s = cos(a), sin(a); path_.append((0, -(1 if c > 0 else -1) * pow(abs(c), 2 / p) * e, pow(max(s, 0), 2 / p) * hi))
    if o.sunk: path_.append((0, e, -o.sunk))
    sec = [(x * o.w / 2, y * t / 2) for x, y in section_(16, 1 - o.round)]
    return [("handle", solid.sweep([(y, x) for x, y in sec][::-1], path.even(path_, n=40), up=LEFT))], [seat_("end", (0, 0, o.h), UP, None, (o.w / 2, o.d * .3)), seat_("low", (0, -e, 0), DOWN, None, (o.w / 2, t / 2)), seat_("high", (0, e, 0), DOWN, None, (o.w / 2, t / 2))]
kind("handle", handle_, (.014, .085, .036), [("round", .75, 0, 1), ("thick", .24, .05, .6)], fit=fit_y, words=["ear", "pull", "grab"])
def bail_(o):
    # From the left end over to the right one, both at z = 0.
    t = o.d / 2.6 if o.grip > 0 or o.asked == None else o.d; e = o.w / 2; path_ = [(e * cos(pi * i / 32), 0, (o.h - (o.d if o.grip > 0 else t) / 2) * sin(pi * i / 32)) for i in range(33)]
    loops = [solid.sweep("round", [(e, 0, 0)] + path_[1:-1] + [(-e, 0, 0)], size=t, seg=12)]
    if o.grip > 0: a = int(16 - o.grip * 14); loops.append(solid.sweep("round", path_[a:33 - a], size=t * 2.6, seg=20))
    return [("wire", loops[0])] + ([("grip", loops[1])] if len(loops) > 1 else []), [seat_("top", (0, 0, o.h), UP, None, (e * .3, t / 2)), seat_("left end", (e, 0, 0), DOWN, None, (t / 2, t / 2)), seat_("right end", (-e, 0, 0), DOWN, None, (t / 2, t / 2))]
kind("bail", bail_, (.28, .020, .15), [("grip", .3, 0, .9)], parts=["wire", "grip"], fit=lambda u, w: (w[0], u[1] * w[0] / u[0], u[2] * w[0] / u[0]), words=["bucket handle"])
def knob_(o):
    n = o.neck; z = 1 - o.round * .999; line = [(n * 1.25, -o.sunk / o.h), (n * 1.25, .06), (n, .14), (n, .34)]; a, b = .34, 1
    line += [(mix(n, 1, sin(t * pi / 2)), a + .30 * (1 - cos(t * pi / 2))) for t in steps_(6)[1:]] if o.round > .02 else [(1, .40)]
    m = line[-1][1]; line += [(cos(t * pi / 2), m + (1 - m) * sin(t * pi / 2)) for t in steps_(8)[1:-1]] + [(.02, 1)] if o.round > .5 else [(1, 1 - .25 * o.round), (1 - .35 * o.round, 1)] if o.round > .02 else [(1, 1)]
    sec = section_(32, o.square)
    return [("knob", solid.loft([[(x * r * o.w / 2, y * r * o.d / 2, z * o.h) for x, y in sec] for r, z in line]))], [seat_("end", (0, 0, o.h), UP, None, (o.w * .2, o.d * .2)), seat_("neck", (0, 0, o.h * .24), UP, None, (n * o.w / 2, n * o.d / 2)), seat_("base", (0, 0, 0), DOWN, None, (n * o.w / 2, n * o.d / 2))]
kind("knob", knob_, (.034, .034, .034), [("neck", .45, .1, 1), ROUND(.8), SQUARE], fit=lambda u, w: u, words=["pommel", "finial"])
def spout_(o):
    # Out along z, then up y; the middle of its root is the origin.
    r = o.w / 2; way = (0, 1, 0); path_ = []
    for _ in range(4):          # its rim leans, and has to end in the box
        e = max(o.d - r - r * o.taper * way[2], r * .1); top = max(o.h - r * o.taper * way[1], o.h * .1)
        path_ = path.even([(0, e * pow(t, 1 + o.bend * 2.2), top * mix(t, sin(t * pi / 2), clamp(o.bend / .6, 0, 1))) for t in steps_(24)], n=28); way = vec.norm(vec.sub(path_[-1], path_[-2]))
    k = lambda t: mix(1, o.taper, t); hole = lambda t: max(mix(1, o.taper, t) - o.wall / r, .1)
    if o.wall > r * o.taper * .8: return "its walls are %g thick, more than fits in it: %g wide at its mouth" % (o.wall, r * 2 * o.taper)
    more = vec.add(path_[-1], vec.mul(way, r)); long_ = [(0, 0, -r)] + path_[1:] + [more]
    body = solid.sweep("round", ([(0, 0, -o.sunk)] if o.sunk else []) + path_, size=o.w, scale=k, seg=24, up=LEFT).cut(solid.sweep("round", long_, size=o.w, scale=hole, seg=24, up=LEFT))
    return [("spout", body)], [seat_("mouth", path_[-1], way, (0, 0, 1) if abs(way[2]) < .8 else (0, 1, 0), (r * o.taper - o.wall, r * o.taper - o.wall)), seat_("base", (0, 0, 0), DOWN, None, (r, r))]
kind("spout", spout_, (.034, .075, .085), [("bend", .6, 0, 1), ("taper", .6, .2, 1.5)], .003, fit=lambda u, w: tuple([v * (w[0] or w[1]) * .4 / u[0] for v in u]), words=["nozzle"])

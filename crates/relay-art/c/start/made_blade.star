# ---- what is held: a blade, and what goes on below it. Each hangs on the last: guard on the blade's "shoulder", grip on the guard's "end", knob on the grip's.
def blade_(o):
    # Its edges look to the left and the right (two) or one to the right, its flat to the front. taper: how wide it still is where its point begins.
    w, t, h = o.w, o.d, o.h; p = clamp(o.point, .02, .95); two = o.edges == 2; loops = []
    at_ = lambda u: mix(1, o.taper, min(u / (1 - p), 1)) * max(1 - pow(max((u - 1 + p) / p, 0), 1.55), .012)          # how wide it is there
    for i in range(17):
        u = i / 8 * (1 - p) if i <= 8 else 1 - p + (i - 8) / 8 * p; q = max((u - 1 + p) / p, 0); x = at_(u); f = mix(1, .62, u) * max(min(1, (1 - q) * 2.2 + .06), .06); hw = w / 2 * x; ht = t / 2 * f; g = o.groove * .5 * hw * (1 - clamp((u - .62) / .12, 0, 1)); deep = ht * (.45 if o.groove > 0 and u < .74 else 1)
        c = o.curve * h * u * u + (0 if two else w / 2 * (1 - x))
        if two: s = [(-hw, 0), (-g - .12 * hw, -ht), (-g, -deep), (g, -deep), (g + .12 * hw, -ht), (hw, 0), (g + .12 * hw, ht), (g, deep), (-g, deep), (-g - .12 * hw, ht)] if o.groove > 0 else [(-hw, 0), (0, -ht), (hw, 0), (0, ht)]
        else: m = hw * .1; s = [(-hw, 0), (m, -ht), (m + .1 * hw, -deep), (m + g * 1.2 + .15 * hw, -deep), (m + g * 1.2 + .25 * hw, -ht), (hw, -ht), (hw, ht), (m + g * 1.2 + .25 * hw, ht), (m + g * 1.2 + .15 * hw, deep), (m + .1 * hw, deep), (m, ht)] if o.groove > 0 else [(-hw, 0), (m, -ht), (hw, -ht), (hw, ht), (m, ht)]
        loops.append([(a + c, b, u * h) for a, b in s])
    at = lambda u: o.curve * h * u * u
    return [("blade", solid.loft(loops))], [seat_("shoulder", (0, 0, 0), DOWN, None, (w / 2, t / 2)), seat_("tip", (at(1) + (0 if two else w * .49), 0, h), UP), seat_("front", (at(.4) + (0 if two else w * .2), -t * .41, h * .4), FRONT, UP, (w * .3, h * .3)), seat_("back", (at(.4) + (0 if two else w * .2), t * .41, h * .4), BACK, UP, (w * .3, h * .3)),
        seat_("right edge", (at(.4) + (0 if two else w / 2 * (1 - at_(.4))) - w / 2 * at_(.4), 0, h * .4), RIGHT, UP, (0, h * .4)), seat_("left edge", (at(.4) + w / 2 * (at_(.4) if two else 1), 0, h * .4), LEFT, UP, (0, h * .4))]
kind("blade", blade_, (.05, .0055, .78), [("taper", .62, .02, 1.6), ("point", .16, .02, .95), ("curve", 0., -.4, .4), ("groove", 0., 0, .9), ("edges", 2, 1, 2)], fit=fit_not, words=["sword", ("knife", {"size": (.032, .003, .17), "edges": 1, "point": .4, "taper": .95})])
def oval_(o, wide, n=24, m=16, square=0):
    # A bar with an oval section, `wide(t)` times as wide as the box at t of its length.
    sec = section_(m, square); return [[(x * o.w / 2 * wide(t), y * o.d / 2 * wide(t), t * o.h) for x, y in sec] for t in steps_(n)]
def grip_(o):
    f = lambda t: mix(mix(.82, 1, sin(pi * clamp(t, 0, 1))), 1, 1 - o.swell) if o.swell >= 0 else 1
    k = o.ridges; g = lambda t: f(t) * (1 - (.09 * (.5 - .5 * cos(2 * pi * k * t)) if k else 0))
    return [("grip", solid.loft(oval_(o, g, max(16, k * 6), 24, o.square)))], [seat_("end", (0, 0, o.h), UP, None, (o.w / 2 * g(1), o.d / 2 * g(1))), seat_("base", (0, 0, 0), DOWN, None, (o.w / 2 * g(0), o.d / 2 * g(0))), seat_("middle", (0, 0, o.h / 2), UP, None, (o.w / 2 * g(.5), o.d / 2 * g(.5)))]
kind("grip", grip_, (.030, .024, .10), [("swell", .6, 0, 1), ("ridges", 0, 0, 40), SQUARE], fit=lambda u, w: (clamp(w[0] * .2, .6 * u[0], 1.4 * u[0]), u[1] * clamp(w[0] * .2, .6 * u[0], 1.4 * u[0]) / u[0], u[2]), words=["hilt"])
def haft_(o):
    f = lambda t: mix(1 + .0, 1, t) * (o.taper if t >= 1 else mix(1, o.taper, t)) * (mix(1, 1 - .28 * o.swell, sin(pi * clamp(t / .5, 0, 1))) if t < .5 else 1)
    c = lambda t: o.curve * o.h * (sin(2 * pi * t) * .5); l = oval_(o, f, 32, 20, o.square)
    l = [[(x + c(i / 32), y, z) for x, y, z in r] for i, r in enumerate(l)]
    s = lambda name, t, out: seat_(name, (c(t), 0, t * o.h), out, None, (o.w / 2 * f(t), o.d / 2 * f(t)))
    return [("haft", solid.loft(l))], [s("end", 1, UP), s("base", 0, DOWN), s("head", .9, UP), s("middle", .5, UP)]
kind("haft", haft_, (.036, .028, .75), [("taper", .85, .3, 1.5), ("swell", .5, 0, 1), ("curve", 0., -.2, .2), SQUARE], fit=lambda u, w: (w[0] or w[1], w[1] or w[0], u[2] * (w[0] or w[1]) / u[0]), words=["shaft", "stick", ("pole", {"size": (.04, .04, 2.4), "taper": 1., "swell": 0.}), ("staff", {"size": (.035, .035, 1.7), "swell": .2})])
def guard_(o):
    w, d, h = o.w / 2, o.d / 2, o.h
    if o.how == "disc" and o.asked == None: w, d, h = w * .45, w * .42, h * .5
    if o.how == "disc": body = solid.loft([[(x * w, y * d, z) for x, y in section_(48, o.square)] for z in (0, h)])
    else:
        loops = []
        for i in range(25):
            u = i / 12 - 1; a = abs(u); k = mix(1, o.taper, a) * (1 - .22 * sin(pi * a) * (1 if o.taper > .5 else 0)); z = -o.lean * w * a * a; y = d * k; e = h / 2 * mix(1, .8, a)
            loops.append([(u * w, -y, z + h / 2 - e), (u * w, y, z + h / 2 - e), (u * w, y, z + h / 2 + e), (u * w, -y, z + h / 2 + e)])
        body = solid.loft(loops)
    lift = lambda a: -o.lean * w * a * a if o.how == "bar" else 0
    return [("guard", body)], [seat_("end", (0, 0, h), UP, None, (w, d)), seat_("base", (0, 0, 0), DOWN, None, (w, d)), seat_("left end", (w, 0, lift(1) + h / 2), LEFT, UP, (d * o.taper, h * .4)), seat_("right end", (-w, 0, lift(1) + h / 2), RIGHT, UP, (d * o.taper, h * .4))]
kind("guard", guard_, (.18, .026, .014), [("how", "bar", ["bar", "disc"]), ("lean", 0., -1, 1), ("taper", .7, .1, 2), SQUARE], fit=lambda u, w: (w[0] * 3.6, max(w[1] * 4, w[0] * .5), w[0] * .28), words=["crossguard", "quillon"])

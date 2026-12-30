# ---- what floats, flies and drives: its front, the bow, to -y
def hull_(o):
    # Sections across, one after another from the bow to the stern; hollow: the same, `wall` smaller, is taken out from above.
    w, d, h, t = o.w, o.d, o.h, o.wall; n = 24; m = 12; full = 1 / (1.25 + 1.5 * o.bow); p = mix(1.05, 2.8, o.round)
    if t * 2.5 > min(w, h): return "its skin is %g thick, more than fits in %g by %g" % (t, w, h)
    broad = [1]
    def shape(u):       # half as wide as the box, how high its keel and its rail are, at u from the bow (0) to the stern (1)
        a = clamp(u / (1 - full + .25), 0, 1); b = sin(a * pi / 2); b = pow(b, 1 + .5 * o.bow); s = clamp((u - .55) / .45, 0, 1); b *= mix(1, o.stern, s * s * (3 - 2 * s)) / broad[0]
        keel = (.42 * o.sheer + .28) * h * pow(1 - clamp(u / .3, 0, 1), 2.2) + h * .10 * pow(clamp((u - .75) / .25, 0, 1), 2) * (1 if o.stern < 1 else 0)
        return max(b, .02), keel, h * (1 - .30 * o.sheer * (1 - pow(abs(1 - u / .62), 1.8) if u < .62 else 1 - pow((u - .62) / .38, 2) * .45))
    broad = [max([shape(i / n)[0] for i in range(n + 1)])]
    def body(shrink, y0, y1, more):
        loops = []
        for i in range(n + 1):
            y = mix(y0, y1, pow(i / n, 1.6)); b, k, r = shape((y + d / 2) / d); hw = max(b * w / 2 - shrink, w * .004); k += shrink; q = []
            for j in range(-m, m + 1): a = j / m * pi / 2; c = sin(a); x = pow(abs(c), 2 / p) * (1 if c > 0 else -1); q.append((hw * x, y, r - (r - k) * pow(max(cos(a), 0), 2 / p)))
            if more: q = [(q[0][0], y, h * 1.5)] + q + [(q[-1][0], y, h * 1.5)]
            loops.append(q)
        return solid.loft(loops)
    whole = body(0, -d / 2, d / 2, False).cut(body(t, -d / 2 + t * (1.5 + 2 * o.bow), d / 2 - t, True)); b0, k0, r0 = shape(0); bm, km, rm = shape(.55); b1, k1, r1 = shape(1); parts = [("hull", whole)]
    for i in range(o.seats):
        u = .34 + .46 * (i + .5) / o.seats; b, k, r = shape(u); y = -d / 2 + u * d; z = mix(k, r, .66); parts.append(("seats", box_(-b * w / 2 * .985, b * w / 2 * .985, y - d * .03, y + d * .03, z - t * .8, z).keep(body(t * .4, -d / 2 + t, d / 2 - t, True))))
    return parts, [seat_("bow", (0, -d / 2, (k0 + r0) / 2), FRONT, UP, (b0 * w / 2, (r0 - k0) / 2)), seat_("stern", (0, d / 2, (k1 + r1) / 2), BACK, UP, (b1 * w / 2 * .8, (r1 - k1) / 2)), seat_("keel", (0, d * .05, km), DOWN, BACK, (0, d * .3)), seat_("base", (0, d * .05, km), DOWN, BACK, (0, d * .3)), seat_("inside", (0, d * .05, km + t), UP, None, (bm * w * .25, d * .3)), seat_("mouth", (0, d * .05, rm), UP, None, (bm * w / 2 - t, d * .4)),
        seat_("left side", (bm * w / 2, d * .05, rm - (rm - km) * .12), LEFT, UP, (d * .3, (rm - km) * .1)), seat_("right side", (-bm * w / 2, d * .05, rm - (rm - km) * .12), RIGHT, UP, (d * .3, (rm - km) * .1)), seat_("left rail", (bm * w / 2 - t / 2, d * .05, rm), UP, BACK, (t / 2, d * .3)), seat_("right rail", (-bm * w / 2 + t / 2, d * .05, rm), UP, BACK, (t / 2, d * .3))]
kind("hull", hull_, (1.5, 4.2, .75), [("bow", .5, 0, 1), ("stern", .72, .03, 1), ("round", .55, 0, 1), ("sheer", .5, 0, 1), ("seats", 0, 0, 12)], .03, ["hull", "seats"], fit=fit_not, words=["boat", ("canoe", {"size": (.85, 4.6, .42), "stern": .03})])
def wing_(o):
    # It grows up z from its root; its front edge looks to -x, its upper side to +y. The other one is this one's .mirror().
    w, d, h = o.w, o.d, o.h; loops = []; n = 22
    foil = lambda x: 5 * .5 / .5 * (.2969 * sqrt(x) - .126 * x - .3516 * x * x + .2843 * x * x * x - .1036 * x * x * x * x); top = max([foil(i / 40) for i in range(41)]); xs = [(1 - cos(pi * i / n)) / 2 for i in range(n + 1)]
    for u in [i / 10 * .9 for i in range(10)] + ([.9 + .1 * sin(1.42 * i / 10) / sin(1.42) for i in range(11)] if o.tip > 0 else [.95, 1]):
        e = 1 if u < .9 or o.tip == 0 else sqrt(max(1 - pow((u - .9) / .1 * .9887, 2), 0)) * o.tip + (1 - o.tip); c = w * mix(1, o.taper, u) * max(e, .04); x0 = -w / 2 + o.sweep * (w - w * o.taper) * u + (w * mix(1, o.taper, u) - c) * .5; k = d / 2 * mix(1, o.taper, u) * max(e, .04)
        loops.append([(x0 + c * x, -k * foil(x) / top, u * h) for x in xs] + [(x0 + c * x, k * foil(x) / top, u * h) for x in xs[::-1][1:-1]])
    m = lambda u: -w / 2 + o.sweep * (w - w * o.taper) * u; c = lambda u: w * mix(1, o.taper, u); lean = (m(1) + c(1) * .4 - m(0) - c(0) * .4)
    return [("wing", solid.loft(loops))], [seat_("end", (m(1) + c(1) * .4, 0, h), UP, None, (c(1) * .4, d * o.taper * .4)), seat_("base", (-w * .1, 0, 0), DOWN, None, (w / 2, d / 2)), seat_("top", (m(.5) + c(.5) * .32, d / 2 * mix(1, o.taper, .5), h / 2), BACK, (lean, 0, h), (c(.5) * .2, h * .3)), seat_("under", (m(.5) + c(.5) * .32, -d / 2 * mix(1, o.taper, .5), h / 2), FRONT, (lean, 0, h), (c(.5) * .2, h * .3)),
        seat_("front edge", (m(.5), 0, h / 2), RIGHT, (m(1) - m(0), 0, h), (0, h * .4)), seat_("back edge", (m(.5) + c(.5), 0, h / 2), LEFT, (m(1) + c(1) - m(0) - c(0), 0, h), (0, h * .4))]
kind("wing", wing_, (1.1, .13, 3.2), [("taper", .55, .05, 1.2), ("sweep", .4, 0, 4), ("tip", .6, 0, 1)], fit=lambda u, w: (w[0] * 1.6, w[0] * 1.6 * u[1] / u[0], w[0] * 1.6 * u[2] / u[0]), words=["fin", "rudder", "vane"])
def cabin_(o):
    # Open below; windows: how much of its height they take, 0 for none.
    w, d, h, t = o.w, o.d, o.h, o.wall; r = max(o.round * min(w, d) * .3, min(w, d) * .01); k = tan(radians(o.lean)) * h
    if t * 3 > min(w, d, h): return "its walls are %g thick, more than fits in %g by %g by %g" % (t, w, d, h)
    if k * 1.35 > d * .8: return "leaning %g degrees its front and back meet: %g is too short for that" % (o.lean, d)
    def shell(s, z0, z1):
        loops = []; top = max(o.round * h * .22, h * .004)
        for z in [z0] + [z1 - top * (1 - sin(a)) for a in [pi / 2 * i / 7 for i in range(8)]]:
            q = clamp((z - (z1 - top)) / top, 0, 1); i = top * (1 - sqrt(max(1 - q * q, 0))) * .9; f = (z - s * 0) / h; y0, y1 = -d / 2 + k * f + s + i, d / 2 - k * .35 * f - s - i; x = w / 2 * (1 - .10 * f * o.round) - s - i
            loops.append([(px, py + (y0 + y1) / 2, z) for px, py in corners_(x * 2, y1 - y0, max(r - s, r * .3), 7)])
        return solid.loft(loops)
    body = shell(0, 0, h).cut(shell(t, -h, h - t)); zt = h * .84; zb = zt - h * o.windows * .75; parts = []; holes = []; at = lambda z: (-d / 2 + k * z / h, d / 2 - k * .35 * z / h); post = max(t * 1.6, w * .05); glass = None
    if o.windows > 0:
        (a0, b0), (a1, b1) = at(zb), at(zt); m = mix(a0, b0, .56); wx = w / 2 - post - r * .5
        sides = [[(a0 + post * 1.3 + r * .4, zb), (m - post / 2, zb), (m - post / 2, zt), (a1 + post * 1.3 + r * .4, zt)], [(m + post / 2, zb), (b0 - post - r * .4, zb), (b1 - post - r * .4, zt), (m + post / 2, zt)]]
        for s in sides:
            if s[1][0] - s[0][0] > t and s[2][0] - s[3][0] > t: holes.append(across_(s, -w, w))
        holes += [box_(-wx, wx, -d, -d * .02 + (a1 + d / 2) * .5, zb, zt), box_(-wx * .85, wx * .85, d * .1, d, zb + (zt - zb) * .1, zt)]; cut = holes[0].join(*holes[1:]); body = body.cut(cut)
        if o.part == "glass": parts.append(("glass", shell(t * .35, 0, h).cut(shell(t * .65, -h, h - t)).keep(cut)))
    x = w / 2 * (1 - .05 * o.round); z = zb * .5 if o.windows > 0 else h / 2; a, b = at(z)
    return parts + [("shell", body)], [seat_("front", (0, a, z), (0, -h, k), UP, (w * .4, z * .8)), seat_("back", (0, b, z), (0, h, k * .35), UP, (w * .4, z * .8)), seat_("left side", (x, 0, z), LEFT, UP, (d * .35, z * .8)), seat_("right side", (-x, 0, z), RIGHT, UP, (d * .35, z * .8)), seat_("roof", (0, k * .325, h), UP, None, (w * .35, (d - k * 1.35) * .35)), seat_("base", (0, 0, 0), DOWN, None, (w / 2, d / 2)), seat_("inside", (0, k * .325, h - t), DOWN, None, (w * .35, (d - k * 1.35) * .35)), seat_("windscreen", (0, at((zb + zt) / 2)[0], (zb + zt) / 2), (0, -h, k), UP, (w / 2 - post - r * .5, (zt - zb) / 2))]
kind("cabin", cabin_, (1.5, 2.3, 1.2), [("lean", 24., 0, 60), ("round", .4, 0, 1), ("windows", .55, 0, 1)], .04, ["shell", "glass"], fit=fit_not, words=["cockpit", "cab"])

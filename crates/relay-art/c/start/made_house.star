# ---- what a wall has, and what stands or lies on walls. Fronts to -y, standing on z = 0.
# The outline of an opening w wide and h high, its foot on z = 0: arch 0 straight, 1 half round, more than that pointed.
def gate_(w, h, arch, n=20):
    if arch < .01: return [(-w / 2, 0), (w / 2, 0), (w / 2, h), (-w / 2, h)]
    rise = min(arch * w / 2, h * .98); z = h - rise; out = [(-w / 2, 0), (w / 2, 0)]
    if arch <= 1: return out + [(w / 2 * cos(pi * i / n), z + rise * sin(pi * i / n)) for i in range(n + 1)]
    c = (rise * rise - w * w / 4) / w; r = w / 2 + c; a = asin(min(rise / r, 1)); side = [(r * cos(a * i / (n / 2)) - c, z + r * sin(a * i / (n / 2))) for i in range(n // 2)]
    return out + side + [(0, h)] + [(-x, q) for x, q in side[::-1]]
def door_(o):
    w, d, h = o.w, o.d, o.h; f = o.frame * w; lw, lh = w - 2 * f, h - f; parts = []; t = d if f == 0 else d * .55; y = d / 2 - t; g = w * .004 if f > 0 else 0
    if lh <= lw * o.arch / 2: return "it is not high enough for its arch"
    leaf = standing(gate_(lw - 2 * g, lh - g, o.arch), y, y + t); m = lw * .13; top = lh - (o.arch * lw / 2 if o.arch else 0)
    for i in range(o.panels):
        z0, z1 = lh * .05 + m * .4 + (top - m - lh * .05) * i / o.panels, (lh * .05 + (top - m - lh * .05) * (i + 1) / o.panels) - m * .15
        for yy in (y, y + t): leaf = leaf.cut(box_(-lw / 2 + m, lw / 2 - m, yy - t * .22, yy + t * .22, z0, z1)) if z1 > z0 else leaf
    parts.append(("leaf", leaf))
    if f > 0: a, b = gate_(w, h, o.arch), gate_(lw, lh, o.arch); parts.append(("frame", standing([(-w / 2, 0), (-lw / 2, 0)] + b[2:][::-1] + [(lw / 2, 0), (w / 2, 0)] + a[2:], -d / 2, d / 2)))
    hx = lw / 2; hy = y + t
    return parts, [seat_("handle", (-lw / 2 + m * .5, y, h * .48), FRONT, UP, (m * .4, h * .06)), seat_("front", (0, y, lh / 2), FRONT, UP, (lw / 2, lh / 2)), seat_("back", (0, hy, lh / 2), BACK, UP, (lw / 2, lh / 2)), seat_("top hinge", (hx, hy, top - h * .1), BACK, UP, (0, h * .025)), seat_("low hinge", (hx, hy, h * .12), BACK, UP, (0, h * .025)), seat_("base", (0, 0, 0), DOWN, None, (w / 2, d / 2)), seat_("top", (0, 0, h), UP, None, (w / 2, d / 2))]
kind("door", door_, (.90, .045, 2.05), [("panels", 2, 0, 8), ("arch", 0., 0, 2), ("frame", 0., 0, .3)], None, ["leaf", "frame"], fit=fit_over, loose=True, words=["gate", "hatch"])
def window_(o):
    w, d, h, t = o.w, o.d, o.h, o.wall; s = t * 1.2 if o.sill else 0; hh = h - s; iw, ih = w - 2 * t, hh - 2 * t; b = t * .45; parts = []
    if iw <= t or ih <= t: return "its frame is %g wide, more than fits in %g by %g" % (t, w, h)
    if o.arch and hh <= o.arch * w / 2 + t: return "it is not high enough for its arch"
    fw = w - (t if o.sill else 0); iw = fw - 2 * t; a, q = gate_(fw, hh, o.arch), [(x, z + t) for x, z in gate_(iw, ih, o.arch)]; lift = lambda l, k: [(x, z + k) for x, z in l]
    y0, y1 = (-d / 2 + d * .3 if o.sill else -d / 2), d / 2; m = (y0 + y1) / 2
    parts.append(("frame", standing(lift(a, s), y0, y1, [lift(q, s)]))); hold = standing(lift([(x * (1 + t / iw), (z - t) * (1 + t / ih) + t * .5) for x, z in q], s), m - b * .6, m + b * .6)
    for i in range(1, o.across): x = -iw / 2 + iw * i / o.across; parts.append(("bars", box_(x - b / 2, x + b / 2, m - b * .6, m + b * .6, s, h).keep(hold)))
    for i in range(1, o.up): z = s + t + ih * i / o.up; parts.append(("bars", box_(-w / 2, w / 2, m - b * .6, m + b * .6, z - b / 2, z + b / 2).keep(hold)))
    if o.sill: parts.append(("sill", box_(-w / 2, w / 2, -d / 2, d / 2, 0, s)))
    if o.part == "glass": parts.append(("glass", standing(lift([(x * (1 + t * .3 / iw), z) for x, z in q], s), m - b * .1, m + b * .1)))
    return parts, [seat_("front", (0, m, s + hh / 2), FRONT, UP, (iw / 2, ih / 2)), seat_("back", (0, m, s + hh / 2), BACK, UP, (iw / 2, ih / 2)), seat_("base", (0, 0, 0), DOWN, None, (w / 2, d / 2)), seat_("top", (0, 0, h), UP, None, (fw / 2, d / 2)), seat_("sill", (0, y0 * .5 - d / 4, s), UP, None, (w / 2, d * .15)), seat_("left", (fw / 2, 0, s + hh / 2), LEFT, UP, (d / 2, hh / 2)), seat_("right", (-fw / 2, 0, s + hh / 2), RIGHT, UP, (d / 2, hh / 2))]
kind("window", window_, (1.0, .14, 1.3), [("across", 2, 1, 12), ("up", 3, 1, 12), ("arch", 0., 0, 2), ("sill", 1, 0, 1)], .055, ["frame", "bars", "sill", "glass"], fit=fit_over, words=["casement"])
def arch_(o):
    w, d, h, t = o.w, o.d, o.h, o.wall; iw = w - 2 * t
    if iw <= w * .02 or h <= t * 1.1: return "with legs %g thick there is no opening left in %g by %g" % (t, w, h)
    round_ = min(o.arch, (h - t) * 1.98 / iw)          # a low one, as a bridge, is as round as it is high
    a, b = gate_(w, h, 0 if o.block else round_ * iw / w if round_ <= 1 else round_), gate_(iw, h - t, round_); spring = h - t - round_ * iw / 2
    parts = [("arch", standing([(-w / 2, 0), (-iw / 2, 0)] + b[2:][::-1] + [(iw / 2, 0), (w / 2, 0)] + a[2:], -d / 2, d / 2))]
    if o.key > 0: k = t * .55 * o.key; e = d * .5 * (1 + .2 * o.key); parts += [("key", solid.loft([[(-k * .7, -d / 2 * .999, h - t * 1.08), (k * .7, -d / 2 * .999, h - t * 1.08), (k * .7, d / 2 * .999, h - t * 1.08), (-k * .7, d / 2 * .999, h - t * 1.08)], [(-k, -d / 2, h), (k, -d / 2, h), (k, d / 2, h), (-k, d / 2, h)]]))]
    return parts, [seat_("top", (0, 0, h), UP, None, (w / 2 if o.block else t * .5, d / 2)), seat_("key", (0, -d / 2, h - t / 2), FRONT, UP, (t * .4, t / 2)), seat_("opening", (0, 0, 0), UP, None, (iw / 2, d / 2)), seat_("under", (0, 0, h - t), DOWN, None, (t * .4, d / 2)), seat_("left foot", (w / 2 - t / 2, 0, 0), DOWN, None, (t / 2, d / 2)), seat_("right foot", (-w / 2 + t / 2, 0, 0), DOWN, None, (t / 2, d / 2)), seat_("left spring", (iw / 2, 0, spring), RIGHT, UP, (d / 2, 0)), seat_("right spring", (-iw / 2, 0, spring), LEFT, UP, (d / 2, 0))]
kind("arch", arch_, (2.4, .5, 2.8), [("arch", 1., 0, 2.4), ("block", 0, 0, 1), ("key", 0., 0, 1)], .42, ["arch", "key"], fit=fit_over, words=["archway", "portal", ("bridge", {"size": (7., 2.4, 2.2)})])
def column_(o):
    w, d, h = o.w, o.d, o.h; b, c = h * o.base, h * o.head; q = 1 if b > 0 or c > 0 else 0; r = .76 if q else 1; parts = []; z0, z1 = b, h - c; k = o.taper; sec = section_(48, o.square)
    ring = lambda f, z: [(x * f * w / 2, y * f * d / 2, z) for x, y in sec]; half = lambda t: r * mix(1, k, pow(t, 1.6))
    if z1 <= z0: return "its foot and its head leave no height for a shaft"
    shaft = solid.loft([ring(half(t), mix(z0 - b * .1, z1 + c * .1, t)) for t in steps_(10)])
    for i in range(o.flutes): a = 2 * pi * (i + .5) / o.flutes; f = pi / o.flutes * .36; shaft = shaft.cut(solid.loft([[(half(t) * w / 2 * (cos(a) + f * cos(2 * pi * j / 10)), half(t) * d / 2 * (sin(a) + f * sin(2 * pi * j / 10)), mix(z0, z1, mix(.04, .96, t))) for j in range(10)] for t in steps_(6)]))
    parts.append(("shaft", shaft))
    if b > 0: parts += [("base", box_(-w / 2, w / 2, -d / 2, d / 2, 0, b * .4)), ("base", solid.loft([ring(*q) for q in [(.92 + .065 * sin(pi * i / 14), b * mix(.38, .70, .5 - .5 * cos(pi * i / 14))) for i in range(15)] + [(mix(r, .87, 1 - sin(pi / 2 * i / 6)), b * mix(.72, 1, 1 - cos(pi / 2 * i / 6))) for i in range(7)]]))]
    if c > 0: parts += [("head", solid.loft([ring(*q) for q in [(r * k, z1 - c * .02), (r * k, z1 + c * .02)] + [(r * k * (1.005 + .07 * sin(pi * i / 8)), z1 + c * mix(.02, .20, i / 8)) for i in range(9)] + [(mix(r * k, .97, sin(pi / 2 * i / 7)), z1 + c * mix(.28, .62, 1 - cos(pi / 2 * i / 7))) for i in range(8)]])), ("head", box_(-w / 2, w / 2, -d / 2, d / 2, z1 + c * .6, h))]
    e = w / 2 if c > 0 else w / 2 * k * r
    return parts, [seat_("top", (0, 0, h), UP, None, (e, e * d / w)), seat_("base", (0, 0, 0), DOWN, None, (w / 2, d / 2)), seat_("shaft", (0, 0, h / 2), UP, None, (half(.5) * w / 2, half(.5) * d / 2)), seat_("front", (0, -half(.5) * d / 2, h / 2), FRONT, UP, (half(.5) * w * .3, h * .3)), seat_("head", (0, 0, z1), UP, None, (half(1) * w / 2, half(1) * d / 2))]
kind("column", column_, (.55, .55, 3.0), [("taper", .84, .2, 1.5), ("flutes", 0, 0, 40), ("base", .09, 0, .4), ("head", .10, 0, .4), SQUARE], None, ["base", "shaft", "head"], words=["pillar", ("pedestal", {"size": (.45, .45, .95), "taper": .95}), ("post", {"size": (.12, .12, 1.2), "base": 0., "head": 0., "taper": 1.})])
def stair_(o):
    # Up from the front to the back: a column of it for each step, laid point to point, since all inner corners lie on one line, which no outline likes.
    w, d, h, t = o.w, o.d, o.h, o.wall; n = o.steps; rise, go = h / n, d / n; y0 = -d / 2; nose = o.nose * go * .2; lip = min(t * .6, rise * .5)
    e = t * hypot(d, h) / d + rise; foot = y0 + e * d / h; under = lambda y: max((y - foot) * h / d, 0) if o.open else 0
    ys = [(y0 + i * go, i) for i in range(n)] + [(d / 2, n)]; pts = []; tris = []
    if o.open and foot < d / 2: ys = sorted([y for y in ys if y[1] == n or abs(y[0] - foot) > go * .02] + [(foot, -1)])
    def at(y, z): pts.extend([(-w / 2, y, z), (w / 2, y, z)]); return len(pts) - 2
    def cap(a, b, c): tris.append((a, c, b)); tris.append((a + 1, b + 1, c + 1))
    def side(a, b): tris.append((a, b + 1, b)); tris.append((a, a + 1, b + 1))
    left = []; high = 0          # the points where the next column begins, from below
    for k, (y, i) in enumerate(ys):
        low = at(y, under(y)); here_ = [low]
        if k:                    # the column before this line ends here, as high as it is
            top_ = here_[0] if under(y) >= high - 1e-9 else at(y, high); fan = left + [top_]
            here_.append(top_)
            for a, b in zip(fan[:-1], fan[1:]): cap(low, b, a)
            side(low, left[0]); side(left[-1], top_)
        if i >= 0 and i < n:
            z = (i + 1) * rise; high = z
            if nose and i: a, b, c, f = at(y, z - lip), at(y - nose, z - lip), at(y - nose, z), at(y, z); side(here_[-1], a); side(a, b); side(b, c); side(c, f); cap(a, f, b); cap(b, f, c); here_ += [a, f]
            else: a = at(y, z); side(here_[-1], a); here_.append(a)
        left = here_
    side(left[-1], left[0])
    a = (0, d, h)
    return [("stair", solid.mesh(pts, tris))], [seat_("top", (0, d / 2, h), UP, None, (w / 2, go / 2)), seat_("base", (0, 0, 0), DOWN, None, (w / 2, d / 2)), seat_("foot", (0, y0, 0), FRONT, UP, (w / 2, rise / 2)), seat_("left side", (w / 2, 0, h / 2 + rise * .5), UP, a, (0, d / 2)), seat_("right side", (-w / 2, 0, h / 2 + rise * .5), UP, a, (0, d / 2))] + [seat_("step", (0, y0 + (i + .5) * go, (i + 1) * rise), UP, None, (w / 2, go / 2)) for i in range(min(n, 40))]
kind("stair", stair_, (1.0, 2.8, 1.9), [("steps", 11, 1, 200), ("open", 0, 0, 1), ("nose", 0., 0, 1)], .12, words=["stairs", "steps", "staircase"])
def roof_(o):
    # Its ridge runs along x; ridge: how far from the front it is, 0 to 1 (1: a lean-to, high at the back); hip: how far its ends lean in.
    w, d, h, t = o.w, o.d, o.h, o.wall; y = -d / 2 + d * clamp(o.ridge, .02, .98); run = max(y + d / 2, d / 2 - y); s = h / run; vert = t * sqrt(1 + s * s)
    if vert >= h * .9: return "it is %g thick, more than fits in a height of %g" % (t, h)
    def hall(w, y0, y1, top, foot, over, hip):
        x = w / 2 * (1 - hip); e = max(w * .0004, 1e-5); X = w / 2 + over; x = max(x, e) + over
        return solid.loft([[(-X, y0, foot), (X, y0, foot), (X, y1, foot), (-X, y1, foot)], [(-x, y - e, top), (x, y - e, top), (x, y + e, top), (-x, y + e, top)]])
    a, b = (y + d / 2) * vert / h if o.ridge > .03 else -d, (d / 2 - y) * vert / h if o.ridge < .97 else -d; open_ = o.hip < .01; k = vert / h * o.hip * w / 2 if not open_ else 0
    inner = hall(w - 2 * k, -d / 2 + a, d / 2 - b, h - vert, 0, w * .5 if open_ else 0, 0 if open_ else 1 - (w / 2 * (1 - o.hip)) / (w / 2 - k) if w / 2 > k else 0).join(box_(-w / 2 - (w if open_ else -k), w / 2 + (w if open_ else -k), -d / 2 + a, d / 2 - b, -h * .2, 1e-4 * h))
    f = lambda y0, sy: (0, sy * h, abs(y - y0)); g = lambda y0: (0, (y + y0) / 2, h / 2); rx = w / 2 * (1 - o.hip)
    l = [seat_("ridge", (0, y, h), UP, None, (rx, 0)), seat_("base", (0, 0, 0), DOWN, None, (w / 2, d / 2)), seat_("front slope", g(-d / 2), f(-d / 2, -1), UP, (w / 2 * (1 - o.hip / 2), hypot(y + d / 2, h) / 2)), seat_("back slope", g(d / 2), f(d / 2, 1), UP, (w / 2 * (1 - o.hip / 2), hypot(d / 2 - y, h) / 2)),
        seat_("left end", ((w / 2 + rx) / 2, y, h / 2), (h, 0, w / 2 - rx), UP, (d / 4, h / 2)), seat_("right end", (-(w / 2 + rx) / 2, y, h / 2), (-h, 0, w / 2 - rx), UP, (d / 4, h / 2)), seat_("eaves", (0, -d / 2, 0), FRONT, UP, (w / 2, t / 2)), seat_("inside", (0, y, h - vert), DOWN, None, (rx, 0))]
    return [("roof", hall(w, -d / 2, d / 2, h, 0, 0, o.hip).cut(inner))], l
kind("roof", roof_, (5.0, 4.0, 1.8), [("ridge", .5, 0, 1), ("hip", 0., 0, 1)], .12, words=["gable", ("lean-to", {"ridge": 1.})])

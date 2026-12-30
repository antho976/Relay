# ---- worn and soft
def strap_(o):
    # Flat, along y, its point at the far end; round= bends all of it into a band.
    w, d, t = o.w, o.d, o.h; r = w / 2; k = max(o.point * w * .9, 1e-4); m = 10
    if o.path:
        w = o.asked if type(o.asked) == "float" else o.asked[0] if o.asked else w; t = w * o.h / o.w if type(o.asked) != "tuple" else o.asked[2]; p = [tuple(q) for q in o.path]
        return [("strap", solid.sweep([(-w / 2, -t / 2), (w / 2, -t / 2), (w / 2, t / 2), (-w / 2, t / 2)], p))], [seat_("end", p[-1], vec.norm(vec.sub(p[-1], p[-2])), None, (w / 2, t / 2)), seat_("base", p[0], vec.norm(vec.sub(p[0], p[1])), None, (w / 2, t / 2))]
    line = [(-r, 0), (r, 0), (r, d - k)] + [(r * cos(pi * i / m), d - k + k * sin(pi * i / m)) for i in range(1, m)] + [(-r, d - k)]; gap = w * .8
    if k + gap * o.holes > d: return "%d holes do not fit in %g: fewer `holes`, 0 for none" % (o.holes, d)
    holes = [[(w * .07 * cos(2 * pi * j / 12), d - k - gap * (i + .3) + w * .07 * sin(2 * pi * j / 12)) for j in range(12)] for i in range(o.holes)]
    return [("strap", solid.sheet(line, holes, t, bev=0))], [seat_("end", (0, d, t / 2), BACK, UP, (r, t / 2)), seat_("base", (0, 0, t / 2), FRONT, UP, (r, t / 2)), seat_("middle", (0, d / 2, t), UP, None, (r, d / 2)), seat_("under", (0, d / 2, 0), DOWN, BACK, (r, d / 2))] + [seat_("hole", (0, d - k - gap * (i + .3), t), UP, None, (w * .07, w * .07)) for i in range(o.holes)]
kind("strap", strap_, (.035, .60, .0035), [("holes", 5, 0, 60), ("point", .6, 0, 1)], takes=["path"], fit=lambda u, w: tuple([v * w[0] * 2 / u[0] for v in u]) if w[0] else u, words=["band", ("belt", {"size": (.035, 1., .0035)}), ("ribbon", {"size": (.025, .6, .001), "holes": 0, "point": 0.})])
def pouch_(o):
    w, d, h, t = o.w, o.d, o.h, o.wall; y1 = d / 2; loops = []; full = o.full; hb = h * (.96 if o.flap > 0 else 1); sq = .55; most_ = max([(mix(.55, 1, sqrt(1 - pow(1 - f / .28, 2))) if f < .28 else 1) * mix(1, .55, pow(clamp((f - .35) / .65, 0, 1), 1.5) * full) * mix(.9, 1, sin(pi * f)) for f in steps_(14)]); deep = (d - (t * 1.15 if o.flap > 0 else 0)) / most_
    if t * 3 > d: return "its leather is %g thick, more than fits in %g" % (t, d)
    def bag(s, z0, z1, over):
        q = []
        for i in range(17):
            u = i / 16; z = mix(z0, z1, u * mix(u, 1, .45)); f = max(z - s, 0) / hb; b = mix(.55, 1, sqrt(max(1 - pow(1 - clamp(f / .28, 0, 1), 2), 0))) * mix(1, .55, pow(clamp((f - .35) / .65, 0, 1), 1.5) * full + 0); yy = mix(.9, 1, sin(pi * clamp(f, 0, 1))); hx = w / 2 * mix(.80, 1, sqrt(max(1 - pow(1 - clamp(f / .22, 0, 1), 2), 0))) * mix(1, .88, clamp(f, 0, 1)) - s; dy = deep * b * yy - s * 2
            q.append([(x * hx, y1 - s - dy / 2 + y * dy / 2, z) for x, y in section_(40, sq)])
        return solid.loft(q)
    top = bag(0, 0, hb, 0); parts = [("bag", top.cut(bag(t, t, hb * 1.05, 0)))]; front = lambda f: y1 - deep * (mix(1, .55, pow(clamp((f - .35) / .65, 0, 1), 1.5) * full)) * mix(.9, 1, sin(pi * clamp(f, 0, 1)))
    seats = [seat_("mouth", (0, (front(1) + y1) / 2, hb), UP, None, (w * .44 - t, (y1 - front(1)) / 2 - t)), seat_("back", (0, y1, h * .5), BACK, UP, (w * .4, h * .4)), seat_("front", (0, front(.4), h * .4), FRONT, UP, (w * .4, h * .3)), seat_("base", (0, y1 - d * .3, 0), DOWN, None, (w * .35, d * .2))]
    if o.flap > 0:
        end = h * (1 - o.flap); line = [(y1 - t * .5, hb * .86), (y1 - t * .4, hb), (mix(y1, front(1), .15), h - t * .55), (mix(y1, front(1), .85), h - t * .55), (front(1) - t * .75, hb * 1.004)] + [(front(z / hb) - t * .62, z) for z in [mix(hb, end, i / 7) for i in range(1, 8)]]; line = path.spline([(0, y, z) for y, z in line], 26); mm_ = []; n = len(line); hw = w * .47
        for i, p in enumerate(line):
            u = i / (n - 1); a = line[max(i - 1, 0)]; b = line[min(i + 1, n - 1)]; v = vec.norm(vec.sub(b, a)); s = (0, -v[2], v[1]); e = clamp((u - .72) / .28, 0, 1); x = hw * (1 - .55 * e * e) * (1 if u > .1 else .98)
            mm_.append([vec.add(p, (sx * x, s[1] * k * t / 2, s[2] * k * t / 2)) for sx, k in ((-1, 1), (1, 1), (1, -1), (-1, -1))])
        parts.append(("flap", solid.loft(mm_))); seats.append(seat_("flap", (0, front(end / hb) - t * 1.12, end + h * .05), FRONT, UP, (w * .2, h * .05)))
    return parts, seats
kind("pouch", pouch_, (.13, .06, .14), [("full", .6, 0, 1), ("flap", .55, 0, .95)], .003, ["bag", "flap"], fit=fit_not, loose=True, words=["bag", "purse", ("satchel", {"size": (.34, .11, .27), "full": .3}), ("sack", {"size": (.42, .28, .60), "flap": 0., "full": 1.})])
def shoe_(o):
    # The left one, its toe to -y. Rings lie flat, one above another: the sole, the upper drawn back from the toe, the shaft up the leg.
    w, d, h, t = o.w, o.d, o.h, o.wall; low = min(d * .36, h * .8); s = o.sole * h * .5; heel = o.heel * d * .30; n = 48; zv = max(low, s + heel * .55 + d * .20)
    if h - s < d * .12: return "it is too low for its length: %g high and %g long" % (h, d)
    def foot(y):         # the sole's half width at y (0 toe, 1 heel), and how far its middle lies to the inner side
        a = mix(.62, 1, o.toe) ; f = pow(sin(pi * clamp(mix(.0, .5, pow(clamp(y / .34, 0, 1), a * .62)), 0, 1)), .92) if y < .34 else mix(1, .66, sin(clamp((y - .34) / .3, 0, 1) * pi / 2)) if y < .64 else .66 * mix(1.0, 1.1, sin(clamp((y - .64) / .2, 0, 1) * pi / 2)) * (1 if y < .84 else sqrt(max(1 - pow((y - .84) / .16, 2), 0)))
        return max(f, 0) * w / 2, -.055 * w * sin(pi * clamp((y - .1) / .8, 0, 1))
    ys = [(1 - cos(pi * i / (n // 2))) / 2 for i in range(n // 2 + 1)]
    def ring(y0, y1, z, slim, off, arch=0):      # one ring between two ends of the foot
        l = []
        for sx in (1, -1):
            for q in (ys[:-1] if sx > 0 else ys[::-1][:-1]):
                y = mix(y0, y1, q); f, c = foot(y); e = sqrt(max(1 - pow(2 * q - 1, 2), 0)); a = f if y0 < .02 else min(f, w / 2 * .98 * pow(e, .55)); a = max((a - off) * slim, w * .006 * (1 + e)); yy = -d / 2 + y * d; yy += off * (1 if q < .5 else -1) * abs(2 * q - 1)
                l.append((sx * a + c, yy, z + arch * pow(clamp((y - .30) / .45, 0, 1), 1.6)))
        return l
    lift = heel; parts = []; body = [ring(0, 1, 0, .97, 0, lift), ring(0, 1, s * .5, 1, 0, lift), ring(0, 1, s, 1, 0, lift)]; parts.append(("sole", solid.loft(body)))
    if heel > 0: parts.append(("sole", solid.loft([ring(.74, .985, 0, .86, 0), ring(.70, .99, lift * 1.02 + s * .3, .94, 0)])))
    cy = d / 2 - d * .195; rx, ry = min(w * .40, d * .16), d * .185
    def oval(x, y, off, wide): r = hypot(x / (w * .33), (y - cy) / ry); r = max(r, 1e-6); return (x / (w * .33) / r * (rx * wide - off), cy + (y - cy) / r * wide - off * (y - cy) / r / ry)
    def upper(off, first, top):
        l = []
        for i in range(15):
            u = i / 14; z = mix(first, zv, u); y0 = .012 + .50 * pow(u, 1.25); k = 1 if u < .15 else mix(1, .86, (u - .15) / .85); q = clamp((u - .25) / .75, 0, 1); q = q * q * (3 - 2 * q); z = max(z - (off * 1.7 * (1 - q) if u > 0 else 0), first + (zv - first) * u * .05); r = ring(y0, mix(.985, .965, u), z, k * .97, off, lift * (1 - u))
            l.append([(mix(x, o_[0], q), mix(y, o_[1], q), zz) for (x, y, zz), o_ in [(p, oval(p[0], p[1], off, 1)) for p in r]])
        if top > zv + .001:
            m = max(2, int((top - zv) / (d * .08)))
            for i in range(1, m + 1): u = i / m; l.append([(p[0], p[1], mix(zv, top, u)) for p in [oval(x, y, off, 1 + .16 * u * clamp((top - zv) / d, 0, 1)) for x, y, _ in l[14]]])
        return l
    a = upper(0, s * .98, h); b = upper(t, s + t * .5, h * 1.001 + .0); parts.append(("upper", solid.loft([[(x, y, z - s * .5) for x, y, z in a[0]]] + a).cut(solid.loft(b + [[(x, y, h * 1.2) for x, y, _ in b[-1]]]))))
    e = a[-1]; ex = max([p[0] for p in e]); y0, y1 = min([p[1] for p in e]), max([p[1] for p in e])
    return parts, [seat_("mouth", (0, (y0 + y1) / 2, max(h, zv)), UP, None, (ex - t, (y1 - y0) / 2 - t)), seat_("base", (0, 0, 0), DOWN, None, (w / 2, d / 2)), seat_("toe", (0, -d / 2, s), FRONT, UP, (w * .2, s)), seat_("heel", (0, d / 2 - d * .01, s + lift + d * .06), BACK, UP, (w * .2, d * .05)), seat_("inside", (0, d * .05, s + t + lift * .4), UP, None, (w * .25, d * .35)), seat_("front", (0, (-d / 2 + y0) / 2, mix(s, zv, .62)), (0, -.6, .8), UP, (w * .25, d * .1))]
kind("shoe", shoe_, (.105, .285, .13), [("toe", .5, 0, 1), ("heel", .15, 0, 1), ("sole", .22, .05, 1)], .004, ["sole", "upper"], fit=fit_not, words=["slipper", ("boot", {"size": (.105, .285, .30), "heel": .3})])
def hat_(o):
    # Hollow, its brim's lowest edge on z = 0; crown: how wide the head of it is.
    w, d, h, t = o.w, o.d, o.h, o.wall; c = min(o.crown, 1 - t / min(w, d) * 2); z0 = h * .5 * o.curl; k = o.dome; line = []; ax, ay = w / 2, d / 2; brim = 1 - c
    if t * 3 > min(w, d) * c or t > h * .4: return "its felt is %g thick, more than fits in %g by %g by %g" % (t, w, d, h)
    if o.point: top = [(mix(c, .02, pow(u, 1 - .25 * k)), mix(z0, h, u)) for u in steps_(16)]
    else: e = mix(.40, 1, k); top = [(c, z0), (c * mix(.98, 1, k), mix(z0, h, 1 - e * .62 - .02))] + [(max(c * mix(.96, 1, k) * pow(max(cos(a), 0), mix(.35, .75, k)), .02), mix(mix(z0, h, 1 - e * .60), h, sin(a))) for a in [pi / 2 * i / 10 for i in range(1, 11)]]
    # The brim's own dip at the front and the back, where it curls up at its sides.
    sec = section_(64); bend = lambda x, y, r: o.curl * h * .5 * (abs(x) * abs(x) * 2 - 1) * pow(clamp((r - c) / max(brim, .01), 0, 1), 1.5)
    ring = lambda r, z, off=0, dz=0: [(x * max(r * ax - off, ax * .008), y * max(r * ay - off, ay * .008), z + dz + bend(x, y, r)) for x, y in sec]
    over = [ring(mix(1, c, u), z0, 0, t) for u in steps_(6)[:-1]] if brim > .02 else []; over += [ring(r, z, 0, t if i == 0 else 0) for i, (r, z) in enumerate(top)]; under = [ring(mix(1, c, u), z0) for u in steps_(6)[:-1]] if brim > .02 else []
    s = lambda i: clamp((top[i][0] - top[min(i + 1, len(top) - 1)][0]) / max(top[min(i + 1, len(top) - 1)][1] - top[i][1], 1e-6) * ax, 0, 8); inside = [ring(c, z0, t)]
    for i in range(1, len(top)):
        r, z = top[i]; f = s(i - 1); q = 1 / sqrt(1 + f * f)
        if z - t * f * q > z0 + t and r * min(ax, ay) - t * q > min(ax, ay) * .012: inside.append(ring(r, z - t * f * q, t * q))
    body = solid.loft(over[::-1] + under + inside) if under else solid.loft(over[::-1] + inside)
    return [("hat", body)], [seat_("top", (0, 0, h), UP, None, (c * ax * .3, c * ay * .3)), seat_("band", (0, 0, z0 + (h - z0) * .12), UP, None, (at_height(top, z0 + (h - z0) * .12)[0] * ax, at_height(top, z0 + (h - z0) * .12)[0] * ay)), seat_("inside", (0, 0, z0), DOWN, None, (c * ax - t, c * ay - t)), seat_("front", (0, -c * ay, z0 + (h - z0) * .3), FRONT, UP, (c * ax * .4, h * .15)), seat_("brim", (0, -mix(c, 1, .5) * ay, z0 + t), UP, None, (c * ax * .3, brim * ay * .4))]
kind("hat", hat_, (.36, .40, .15), [("crown", .50, .1, 1), ("dome", .35, 0, 1), ("curl", 0., 0, 1), ("point", 0, 0, 1)], .004, takes=[], fit=lambda u, w: tuple([v * w[0] / (u[0] * .5) for v in u]), words=[])
def helmet_(o):
    # A shell to the neck, open below; face: how much is cut away before it; ridge: how high it stands along the middle; flare: how far it goes out at the neck.
    w, d, h, t = o.w, o.d, o.h, o.wall; ax, ay = w / 2, d / 2; fl = o.flare * .22; top = mix(2.4, 1.25, o.point)
    if t * 3 > min(w, d): return "its shell is %g thick, more than fits in %g by %g" % (t, w, d)
    def f_(u):
        q = clamp((u - .36) / .64, 0, 1); a = pow(max(1 - pow(q, top), 0), 1 / 1.9); return a * (1 - fl) * mix(1, .93, clamp((.36 - u) / .36, 0, 1)) + fl * pow(clamp((.30 - u) / .30, 0, 1), 1.6)
    most_ = max([f_(i / 40) for i in range(40)]); f = lambda u: f_(u) / most_          # how wide at u of its height, 1 the crown
    us = [i / 10 * .36 for i in range(10)] + [.36 + .64 * sin(pi / 2 * i / 14) for i in range(14)] + [.9995]
    ring = lambda u, off, down: [(x * max(f(u) * ax - off, ax * .01) , y * max(f(u) * ay - off, ay * .01), u * h - down) for x, y in section_(56)]
    out = solid.loft([ring(u, 0, 0) for u in us]); ins = solid.loft([[(x, y, -h * .2) for x, y, _ in ring(0, t, 0)]] + [ring(u, t, t * clamp((u - .4) / .5, 0, 1)) for u in us]); body = out.cut(ins); parts = []
    if o.face > 0: z1 = h * mix(.36, .60, o.face); z0 = -h * .1 if o.face > .35 else h * .30; hw = w * mix(.26, .40, o.face); c = min(hw * .4, (z1 - z0) * .5); body = body.cut(solid.sheet([(x, z - (z0 + z1) / 2) for x, z in [(-hw, z0), (hw, z0), (hw, z1 - c), (hw * .75, z1), (-hw * .75, z1), (-hw, z1 - c)]], [], d, at=(0, -d * .08, (z0 + z1) / 2), rot=(90, 0, 0), bev=0))
    parts.append(("shell", body))
    if o.ridge > 0:
        r = o.ridge * h * .22; g = w * .022; line = [(0, -f(u) * ay, u * h) for u in us[11:-1]] + [(0, 0, h)] + [(0, f(u) * ay, u * h) for u in us[4:-1][::-1]]; n = len(line); loops = []
        for i, p in enumerate(line): v = vec.norm(vec.sub(line[min(i + 1, n - 1)], line[max(i - 1, 0)])); s = (0, -v[2], v[1]); e = r * pow(sin(pi * clamp(i / (n - 1), .02, .98)), .6); loops.append([(sx * g * m, p[1] + s[1] * q, p[2] + s[2] * q) for sx, m, q in ((-1, 1, -t * .5), (1, 1, -t * .5), (1, .45, e), (-1, .45, e))])
        parts.append(("ridge", solid.loft(loops)))
    z = .42; return parts, [seat_("top", (0, 0, h), UP, None, (ax * .3, ay * .3)), seat_("inside", (0, 0, 0), DOWN, None, (ax * .8 - t, ay * .8 - t)), seat_("left side", (f(z) * ax, 0, z * h), LEFT, UP, (ay * .4, h * .2)), seat_("right side", (-f(z) * ax, 0, z * h), RIGHT, UP, (ay * .4, h * .2)), seat_("back", (0, f(.2) * ay, .2 * h), BACK, UP, (ax * .4, h * .1)), seat_("front", (0, -f(.66) * ay, .66 * h), (0, -1, .55), UP, (ax * .4, h * .08)), seat_("face", (0, -f(.4) * ay, h * mix(.3, .36, o.face)), FRONT, UP, (w * mix(.26, .40, o.face), h * .2))]
kind("helmet", helmet_, (.24, .29, .28), [("face", .5, 0, 1), ("ridge", 0., 0, 1), ("flare", .2, 0, 1), ("point", 0., 0, 1)], .003, ["shell", "ridge"], fit=lambda u, w: tuple([v * w[0] / u[0] for v in u]), words=["helm"])

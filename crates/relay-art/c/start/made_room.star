# ---- furniture: standing on its feet, its front to -y
def feet_(l): return [seat_(n, p, DOWN) for n, p in l]
def chair_(o):
    w, d, h, t = o.w, o.d, o.h, o.wall; z = h * o.seat if o.back or o.arms else h; g = min(t * 1.7, w * .2); k = tan(radians(o.lean)); up = h - z; y1 = d / 2 - (k * up if o.back else 0); sp = o.splay * z
    if z <= t * 2 or up <= t and (o.back or o.arms): return "its seat is %g high and %g thick, in a height of %g" % (z, t, h)
    if y1 - d * .1 < -d / 2 + g + sp: return "its back leans %g and its legs stand %g out, and nothing is left of its seat: more depth, or less `lean` or `splay`" % (o.lean, o.splay)
    x = w / 2 - g * .53; parts = [("seat", box_(-w / 2, w / 2, -d / 2 + sp, y1, z - t, z))]; feet = []; yb = y1 - g / 2
    for side, sx in (("left", 1), ("right", -1)):
        for end, y in (("front", -d / 2 + g / 2), ("back", yb)):
            a = (sx * (x - sp), y + (sp if end == "front" else 0), z - t * .5); b = (sx * x, y, 0)
            parts.append(("legs", level_(a, b, g, g, .8))); feet.append((end + " " + side + " foot", b))
        if o.back: parts.append(("back", level_((sx * x, yb, z - t * .55), (sx * x, yb + k * (up + t * .5), h), g * .97, g * .97, .9)))
        if o.arms: parts += [("arms", box_(min(sx * w / 2, sx * (w / 2 - g)), max(sx * w / 2, sx * (w / 2 - g)), -d / 2 + sp + g * .3, yb + k * up * .42, z + up * .42, z + up * .42 + t)), ("arms", box_(min(sx * w / 2, sx * (w / 2 - g)) + (0 if sx > 0 else g * .1), max(sx * w / 2, sx * (w / 2 - g)) - (g * .1 if sx > 0 else 0), -d / 2 + sp + g * .4, -d / 2 + sp + g * 1.4, z - t * .5, z + up * .42 + t * .5))]
    at = lambda q: yb + k * (up * q); l = [seat_("seat", (0, (y1 - d / 2 + sp) / 2, z), UP, None, (w / 2, (y1 + d / 2 - sp) / 2)), seat_("base", (0, 0, 0), DOWN, None, (w / 2, d / 2))]
    if o.back:
        for i in range(o.back):
            q1 = 1 - i * .8 / o.back; q0 = q1 - .8 / o.back * (.62 if o.back > 1 else .9); e = t * .45
            parts.append(("back", solid.loft([[(-x, at(q) - e, z + up * q), (x, at(q) - e, z + up * q), (x, at(q) + e, z + up * q), (-x, at(q) + e, z + up * q)] for q in (q0, q1)])))
        l += [seat_("back", (0, at(.6) - t * .45, z + up * .6), (0, -1, k), UP, (w / 2, up * .4)), seat_("top", (0, at(1), h), UP, None, (w / 2, g / 2))]
    if o.arms: l += [seat_("left arm", (x, 0, z + up * .42 + t), UP, None, (g / 2, d * .4)), seat_("right arm", (-x, 0, z + up * .42 + t), UP, None, (g / 2, d * .4))]
    return parts, l + feet_(feet)
kind("chair", chair_, (.45, .50, .90), [("seat", .5, .1, .95), ("lean", 9., 0, 45), ("back", 3, 0, 9), ("arms", 0, 0, 1), ("splay", 0., 0, .4)], .022, ["seat", "legs", "back", "arms"], fit=fit_not, words=["seat", ("stool", {"size": (.36, .36, .45), "back": 0, "lean": 0.}), ("bench", {"size": (1.3, .36, .45), "back": 0, "lean": 0.}), ("armchair", {"size": (.62, .60, .92), "arms": 1}), ("throne", {"size": (.75, .68, 1.6), "arms": 1, "lean": 3., "seat": .3})])
def table_(o):
    w, d, h, t = o.w, o.d, o.h, o.wall; m = min(w, d); g = min(t * 2, m * .2); r = o.round * m / 2; n = o.legs; z = h - t; a = o.apron * h
    if h <= t * 2: return "its top is %g thick, in a height of %g" % (t, h)
    parts = [("top", solid.sheet(corners_(w, d, r, 12), [], t, at=(0, 0, z), bev=0))]; feet = []; ins = g * .8 + r * .3; ex, ey = w / 2 - ins - g / 2, d / 2 - ins - g / 2; sp = o.splay * z
    if n == 1:
        q = m * .3; parts += [("legs", solid.lathe([(0, 0), (q, 0), (q, t), (g, t * 2.2), (g * .8, h * .5), (g, z - t), (q * .7, z), (0, z)], seg=40, sharp=0))]; feet = [("foot", (0, 0, 0))]
    else:
        pos = [(ex, -ey), (ex, ey), (-ex, ey), (-ex, -ey)] if n == 4 else [(ex * cos(2 * pi * i / n - pi / 2), ey * sin(2 * pi * i / n - pi / 2)) for i in range(n)]
        for i, (x, y) in enumerate(pos): l = max(hypot(x, y), 1e-9); b = (x + sp * x / l, y + sp * y / l, 0); parts.append(("legs", level_((x, y, z + t * .5), b, g, g, .75))); feet.append(("front left foot" if n == 4 and i == 0 else "back left foot" if n == 4 and i == 1 else "back right foot" if n == 4 and i == 2 else "front right foot" if n == 4 else "foot", b))
        if a > 0:
            b = t * .8
            for s in (-1, 1): parts += [("apron", box_(-ex, ex, s * ey - b / 2, s * ey + b / 2, z - a, z + t * .5)), ("apron", box_(s * ex - b / 2, s * ex + b / 2, -ey, ey, z - a, z + t * .5))] if n == 4 else []
    return parts, [seat_("top", (0, 0, h), UP, None, (w / 2, d / 2)), seat_("under", (0, 0, z), DOWN, None, (ex, ey)), seat_("front", (0, -d / 2, h - t / 2), FRONT, UP, (w / 2 - r, t / 2)), seat_("base", (0, 0, 0), DOWN, None, (w / 2, d / 2))] + feet_(feet)
kind("table", table_, (1.4, .8, .75), [("legs", 4, 1, 12), ("round", 0., 0, 1), ("apron", .11, 0, .5), ("splay", 0., 0, .4)], .032, ["top", "legs", "apron"], fit=fit_not, words=["desk", ("workbench", {"size": (1.6, .7, .9)}), ("counter", {"size": (2., .6, 1.05), "apron": .4}), ("nightstand", {"size": (.45, .4, .55), "apron": .3})])
def lamp_(o):
    w, d, h = o.w, o.d, o.h; r = w / 2; ky = d / w; t = o.wall; sh = h * o.shade; z = h - sh; b = r * o.base; s = max(w * .02, .002); q = min(z * .12, b * .4)
    if t > r * o.top * .6: return "its shade is %g thick, more than fits in it" % t
    turn = lambda p: solid.lathe(p, seg=48); round_ = lambda x: x.move(scale=(1, ky, 1)) if ky != 1 else x
    shade = turn([(r, z), (r * o.top, h), (r * o.top - t, h), (r - t, z), (r, z)]); parts = [("base", turn([(0, 0), (b, 0), (b, q * .45), (b * .8, q), (0, q)])), ("stem", solid.cyl(s, z + sh * .42, at=(0, 0, (z + sh * .42) / 2), seg=16)), ("shade", shade)]
    zz = z + sh * .7; rr_ = mix(r, r * o.top, .7) - t * .5
    for i in range(3): a = 2 * pi * i / 3; parts.append(("stem", bar_((0, 0, z + sh * .4), (rr_ * cos(a), rr_ * sin(a), zz), s * .8, s * .8, round=True, n=12)))
    return [(n, round_(p)) for n, p in parts], [seat_("bulb", (0, 0, z + sh * .42), UP, None, (s, s)), seat_("base", (0, 0, 0), DOWN, None, (b, b * ky)), seat_("neck", (0, 0, z * .5), UP, None, (s, s)), seat_("shade", (0, -mix(r, r * o.top, .5) * ky, z + sh / 2), (0, -sh, r * (1 - o.top)), UP, (r * .5, sh / 2)), seat_("top", (0, 0, h), UP, None, (r * o.top - t, (r * o.top - t) * ky)), seat_("switch", (0, -b * ky * .9, q * .7), (0, -.45, .9), BACK, (b * .1, b * .1))]
kind("lamp", lamp_, (.28, .28, .48), [("shade", .42, .1, .9), ("top", .62, .05, 1), ("base", .62, .1, 1)], .002, ["base", "stem", "shade"], fit=fit_not, words=["light"])

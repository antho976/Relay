# ---- boxes: straight walls, the corners round if asked
def walls_(w, d, h, t, r, k=1):
    # k: its foot as a share of its mouth.
    s = (r > .001); a = corners_(w, d, r); b = corners_(w - 2 * t, d - 2 * t, max(r - t, r * .3) if s else 0); f = lambda l, x, z: [(p[0] * x, p[1] * x, z) for p in l]; at = lambda z: mix(k, 1, z / h)
    return solid.loft([f(a, k, 0), f(a, 1, h), f(b, 1, h), f(b, (at(t) * w - 2 * t) / (w - 2 * t), t)])
def box_seats(w, d, h, t, k=1):
    m = mix(k, 1, .5); e = (1 - k) / 2; x, y = w / 2 * m, d / 2 * m
    return [seat_("mouth", (0, 0, h), UP, None, (w / 2 - t, d / 2 - t)), seat_("rim", (0, 0, h), UP, None, (w / 2, d / 2)), seat_("inside", (0, 0, t), UP, None, (w / 2 * k - t, d / 2 * k - t)), seat_("base", (0, 0, 0), DOWN, None, (w / 2 * k, d / 2 * k)),
        seat_("front", (0, -y, h / 2), (0, -h, -e * d), UP, (x, h / 2)), seat_("back", (0, y, h / 2), (0, h, -e * d), UP, (x, h / 2)), seat_("left", (x, 0, h / 2), (h, 0, -e * w), UP, (y, h / 2)), seat_("right", (-x, 0, h / 2), (-h, 0, -e * w), UP, (y, h / 2)),
        seat_("back edge", (0, d / 2, h), BACK, UP, (w / 2, 0))]
def boxed(o):
    if o.wall > min(o.w, o.d) * .4 or o.wall > o.h * .9: return "its walls are %g thick, more than fits in %g by %g by %g" % (o.wall, o.w, o.d, o.h)
    return [("box", walls_(o.w, o.d, o.h, o.wall, o.round * min(o.w, o.d) / 2, o.foot))], box_seats(o.w, o.d, o.h, o.wall, o.foot)
kind("box", boxed, (.32, .22, .16), [("round", 0., 0, 1), ("foot", 1., .3, 1)], .008, words=["case", "bin", "container", "coffer", ("tray", {"size": (.42, .30, .05)})])
def crate_(o):
    w, d, h, t = o.w, o.d, o.h, o.wall; n = o.slats; k = h / n; g = min(k, w * .2) * o.gap; p = t * 2.2; parts = []; b = w / max(int(w / k + .5), 2)
    if t * 5 > min(w, d): return "its boards are %g thick, more than fits in %g by %g" % (t, w, d)
    for x in (-1, 1):
        for y in (-1, 1): parts.append(("posts", box_(min(x * (w / 2 - t), x * (w / 2 - t - p)), max(x * (w / 2 - t), x * (w / 2 - t - p)), min(y * (d / 2 - t), y * (d / 2 - t - p)), max(y * (d / 2 - t), y * (d / 2 - t - p)), t * .5, h - t * .5)))
    for i in range(n):
        z0, z1 = i * k + (g / 2 if i else 0), (i + 1) * k - (g / 2 if i < n - 1 else 0)
        for s in (-1, 1):
            parts.append(("slats", box_(-w / 2, w / 2, min(s * d / 2, s * (d / 2 - t)), max(s * d / 2, s * (d / 2 - t)), z0, z1))); parts.append(("slats", box_(min(s * w / 2, s * (w / 2 - t)), max(s * w / 2, s * (w / 2 - t)), -d / 2 + t * .5, d / 2 - t * .5, z0, z1)))
    m = int(w / b + .5)
    for z, name in [(t * .12, "floor")] + ([(h - t * 1.12, "lid")] if o.lid else []):
        for i in range(m): parts.append((name, box_(-w / 2 + t * .5 + i * (w - t) / m + g * .4, -w / 2 + t * .5 + (i + 1) * (w - t) / m - g * .4, -d / 2 + t * .5, d / 2 - t * .5, z, z + t)))
    return parts, box_seats(w, d, h, t)
kind("crate", crate_, (.60, .40, .36), [("slats", 3, 1, 12), ("gap", .16, 0, .8), ("lid", 0, 0, 1)], .015, ["slats", "posts", "floor", "lid"], words=["pallet box"])
def drawer_(o):
    w, d, h, t = o.w, o.d, o.h, o.wall; l = o.lip * h * .5
    if t * 3 + l * 2 > min(w, h): return "its walls are %g thick, more than fits in %g by %g" % (t, w, h)
    tray = walls_(w - 2 * l, d - t, h - 2 * l, t, 0).move((0, t / 2 - t * .25, l)); s = box_seats(w - 2 * l, d - t, h - 2 * l, t)
    keep = {q[0]: (q[0], (q[1][0], q[1][1] + t * .25, q[1][2] + l), q[2], q[3], q[4]) for q in s}
    return [("tray", tray.move((0, t * .25, 0))), ("front", box_(-w / 2, w / 2, -d / 2, -d / 2 + t * 1.2, 0, h))], [seat_("front", (0, -d / 2, h / 2), FRONT, UP, (w / 2, h / 2))] + [(n, vec.add(keep[n][1], (0, t * .25, 0)), keep[n][2], keep[n][3], keep[n][4]) for n in ("mouth", "inside", "left", "right", "back")]
kind("drawer", drawer_, (.40, .36, .13), [("lip", .12, 0, .8)], .012, ["tray", "front"])
def book_(o):
    # Lying, its spine to the right (-x), what one reads first on top.
    w, d, h, t = o.w, o.d, o.h, o.wall; r = o.round * h * .45; lip = o.lip * w * .1
    if t * 3 > h: return "its boards are %g thick, more than fits in %g" % (t, h)
    arc_ = lambda e: [(-w / 2 + r + e - r * sin(pi * i / 12), h - e - (h - 2 * e) * i / 12) for i in range(13)] if r > 1e-6 else [(-w / 2 + e, h - e), (-w / 2 + e, e)]
    outer = ([(w / 2, 0)] + arc_(0)[::-1] + [(w / 2, h), (w / 2, h - t)] + arc_(t) + [(w / 2, t)])[::-1]
    cover = standing(outer, -d / 2, d / 2); fore = min(lip * .5 + r * .5, w * .1)
    inside = [(w / 2 - lip - (fore * sin(pi * i / 8) if r else 0), mix(t * .8, h - t * .8, i / 8)) for i in range(9)] + arc_(t * .8)
    pages = standing(inside, -d / 2 + lip, d / 2 - lip)
    return [("cover", cover), ("pages", pages)], [seat_("front", (r / 2, 0, h), UP, BACK, (w / 2 - r / 2, d / 2)), seat_("back", (r / 2, 0, 0), DOWN, BACK, (w / 2 - r / 2, d / 2)), seat_("spine", (-w / 2, 0, h / 2), RIGHT, BACK, (h / 2, d / 2)), seat_("pages", (w / 2 - lip, 0, h / 2), LEFT, BACK, (h / 2 - t, d / 2 - lip))]
kind("book", book_, (.15, .22, .032), [("round", .5, 0, 1), ("lip", .25, 0, 1)], .003, ["cover", "pages"], words=["tome", "ledger", "notebook"])

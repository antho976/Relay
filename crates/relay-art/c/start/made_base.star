# What all start shapes are written with. A kind is a function of `o`: w d h (how large, x y z in metres), wall, part and its sliders. It gives back
# (parts, places): parts (name, solid), which are made one skin; places seat_(..). Or a text: why it cannot be.
# All of them alike: the box it fills is `size`; it stands on z = 0, where it hangs on another thing, and grows up z away from it, its front to -Y; what
# turns has its axle's middle at the origin. Edges stay sharp and nothing is bevelled, so that whoever goes on chooses which to round. Walls are as thick as they say.
KINDS = {}
ALIAS = {}
ROOTED = ["lid", "handle", "knob", "spout"]
AS = {}          # what is usual of a kind called by another word: a stool is a chair with no back
UP, DOWN, FRONT, BACK, LEFT, RIGHT = (0, 0, 1), (0, 0, -1), (0, -1, 0), (0, 1, 0), (1, 0, 0), (-1, 0, 0)
# s: sliders, (name, usual, least, most) or (name, usual, [words]). fit(o's usual size, how wide the place is) is its size when it hangs on one.
def fit_over(u, w):
    x = w[0] or w[1]; y = w[1] or w[0]
    return (x, y, u[2] * sqrt(x * y / (u[0] * u[1])))
def fit_x(u, w): k = (w[0] or w[1]) / u[0]; return tuple([v * k for v in u])
def fit_y(u, w): k = (w[1] or w[0]) / u[1]; return tuple([v * k for v in u])
def fit_not(u, w): return u
def kind(name, fn, size, s=[], wall=None, parts=[], takes=[], fit=fit_over, loose=False, words=[]):
    KINDS[name] = {"fn": fn, "size": size, "s": s, "wall": wall, "parts": parts, "takes": takes, "fit": fit, "loose": loose}
    for w in words:
        if type(w) == "tuple": ALIAS[w[0]] = name; AS[w[0]] = w[1]
        else: ALIAS[w] = name
# at: where; out: away from the thing; up: which way is up it; wide: half as wide as it is there, across and up.
def seat_(name, at, out=UP, up=None, wide=(0, 0)): return (name, at, out, up or (BACK if abs(out[2]) > .9 else UP), wide)
def made_(name, w):
    k = KINDS[name]; u = w.pop("usual") or k["size"]; z = w.pop("size"); wide = w.pop("wide"); part = w.pop("part"); w["asked"] = z
    if z == None: z = u if wide == None else k["fit"](u, wide)
    elif type(z) == "float": z = tuple([v * z / max(u) for v in u])
    if k["wall"] != None:
        if w["wall"] == None: w["wall"] = min(k["wall"] * max(z) / max(u), min(z) * .3)
    o = struct(w=z[0], d=z[1], h=z[2], size=z, sunk=0 if wide == None else .1 * min(z), part=part, **w)
    g = k["fn"](o)
    if type(g) == "string": return g
    parts = [p[1] for p in g[0] if part == None or p[0] == part]
    if not parts: return "as it is said here it has no %s" % part
    of = parts[0]
    if len(parts) > 1: of = of.add(*parts[1:]) if k["loose"] else of.join(*parts[1:])
    # Hung on another it stands a hair in it: two skins on one plane join into slivers. Who puts out a root of its own (sunk) does not need it.
    if wide == None or name in ROOTED: return {"of": of, "seats": g[1]}
    e = min(.02 * min(z), .002); return {"of": of.move((0, 0, -e)), "seats": [(n, vec.sub(at, (0, 0, e)), out, up, half) for n, at, out, up, half in g[1]]}

# ---- lines
def mix(a, b, t): return a + (b - a) * t
def clamp(x, a, b): return max(a, min(b, x))
def steps_(n): return [i / n for i in range(n + 1)]
# A round (square = 0) to square (1) section, n points of it, the widest at 1.
def section_(n, square=0):
    p = 2 / max(1 - square * .86, .05); out = []
    for i in range(n):
        a = 2 * pi * i / n; c, s = cos(a), sin(a); k = pow(pow(abs(c), p) + pow(abs(s), p), -1 / p); out.append((c * k, s * k))
    return out
# A box's section with round corners: always as many points, four of them where there is no roundness.
def corners_(w, d, r, n=5):
    if r <= 1e-6: return [(-w / 2, -d / 2), (w / 2, -d / 2), (w / 2, d / 2), (-w / 2, d / 2)]
    r = min(r, min(w, d) / 2 * .999); out = []
    for cx, cy, a in [(w / 2 - r, d / 2 - r, 0), (-w / 2 + r, d / 2 - r, 90), (-w / 2 + r, -d / 2 + r, 180), (w / 2 - r, -d / 2 + r, 270)]:
        for i in range(n + 1): b = radians(a + 90 * i / n); out.append((cx + r * cos(b), cy + r * sin(b)))
    return out
# The inner side of an outer line [(r, z)] from its foot to its lip: for each point (r there, z of the inner one, how far in it is).
def inner_(line, t):
    out = []; n = len(line)
    for i in range(n):
        a = line[max(i - 1, 0)]; b = line[min(i + 1, n - 1)]; p = line[i]
        u = vec.norm((p[0] - a[0], p[1] - a[1], 0)) if i else None; v = vec.norm((b[0] - p[0], b[1] - p[1], 0)) if i < n - 1 else None
        u = u or v; v = v or u; m = vec.norm(vec.add(u, v)); k = 1 / max(m[0] * u[0] + m[1] * u[1], .5)
        out.append((p[0], p[1] + m[0] * t * k, m[1] * t * k))
    return out
# A hollow body of rings: `line` its outer side (r, z) from foot to lip, r 1 where it is as wide as the box; its floor and its walls t thick.
def shell_(line, t, w, d, square=0, n=48, sec=None):
    sec = sec or section_(n, square); ax, ay = w / 2, d / 2; line_m = [(r * (ax + ay) / 2, z) for r, z in line]; h = line[-1][1]
    ring = lambda r, z, off: [(x * max(r * ax - off, ax * .004), y * max(r * ay - off, ay * .004), z) for x, y in sec]
    loops = [ring(r, z, 0) for r, z in line]; inside = [(line[i][0], z, off) for i, (_, z, off) in enumerate(inner_(line_m, t))]
    inside[-1] = (inside[-1][0], h, max(inside[-1][2], t * .5)); keep = [p for p in inside if p[1] > t * 1.02 and p[1] <= h]
    low = [p for p in inside if p[1] <= t * 1.02]; a = low[-1] if low else inside[0]; b = keep[0]; f = clamp((t - a[1]) / max(b[1] - a[1], 1e-9), 0, 1)
    keep = [(mix(a[0], b[0], f), t, mix(a[2], b[2], f))] + keep
    loops += [ring(*p) for p in keep[::-1]]
    return solid.loft(loops), keep
# A profile [(r, z)] with its corners drawn round, n points of it.
def soft_(line, n=20): return [(max(q[1], 0), q[2]) for q in path.spline([(0, r, z) for r, z in line], n)]
# How wide it is at a height, as a share of the box, and how it leans there.
def at_height(line, z):
    for i in range(1, len(line)):
        if line[i][1] >= z and line[i][1] > line[i - 1][1]:
            f = clamp((z - line[i - 1][1]) / (line[i][1] - line[i - 1][1]), 0, 1); return mix(line[i - 1][0], line[i][0], f), (line[i][0] - line[i - 1][0]) / (line[i][1] - line[i - 1][1])
    return line[-1][0], 0
# Its four sides at a height; `tall`: half as high as what may be hung there.
def sides_(line, z, w, d, tall):
    r, lean = at_height(line, z); x, y = r * w / 2, r * d / 2
    return [seat_("front", (0, -y, z), (0, -1, -lean * d / 2), UP, (x * .6, tall)), seat_("back", (0, y, z), (0, 1, -lean * d / 2), UP, (x * .6, tall)),
        seat_("left", (x, 0, z), (1, 0, -lean * w / 2), UP, (y * .6, tall)), seat_("right", (-x, 0, z), (-1, 0, -lean * w / 2), UP, (y * .6, tall))]
def box_(x0, x1, y0, y1, z0, z1): return solid.box((x1 - x0, y1 - y0, z1 - z0), at=((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
# A flat outline (x, z) as thick as it goes from y0 to y1, standing with its face to the front.
def standing(outer, y0, y1, holes=[]): return solid.sheet(outer, holes, y1 - y0, bev=0, at=(0, y1, 0), rot=(90, 0, 0))
# One (y, z) outline from x0 to x1.
def across_(outer, x0, x1, holes=[]): return solid.sheet(outer, holes, x1 - x0, bev=0, m=xf((x0, 0, 0), (90, 0, 90)))
# A bar from a to b, square or round, w by d where it begins and k times that where it ends.
def bar_(a, b, w, d=None, k=1, round=False, n=20):
    d = d or w; z = vec.norm(vec.sub(b, a)); x = vec.norm(vec.sub((1, 0, 0), vec.mul(z, z[0]))) if abs(z[0]) < .9 else vec.norm(vec.sub((0, 1, 0), vec.mul(z, z[1]))); y = vec.cross(z, x)
    sec = section_(n) if round else [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    ring = lambda c, f: [vec.add(c, vec.add(vec.mul(x, p[0] * w / 2 * f), vec.mul(y, p[1] * d / 2 * f))) for p in sec]
    return solid.loft([ring(a, 1), ring(b, k)])
def level_(a, b, w, d, k=1, round=False, n=20):          # the same, its ends cut level: a leg
    sec = section_(n) if round else [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    return solid.loft([[(a[0] + x * w / 2, a[1] + y * d / 2, a[2]) for x, y in sec], [(b[0] + x * w / 2 * k, b[1] + y * d / 2 * k, b[2]) for x, y in sec]])

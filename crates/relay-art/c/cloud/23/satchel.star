# A worn leather satchel: every panel is one strip of leather laid on a function of the place.
W, H, R = .165, .235, .035                       # half width, height, round of the lower corners
T = .0026                                         # the leather

def bulge(x, z):
    k = max(0, 1 - math.pow(abs(x) / W, 2.4))
    s = math.sin(pi * min(1, max(0, (z + .015) / (H + .05))))
    slack = .0026 * math.sin(31 * x + 9) * math.sin(17 * z + 2) + .0016 * math.sin(67 * x + 40 * z) * math.sin(52 * z + 1.3)
    return .040 + .020 * k * math.pow(s, .7) + slack * k

def lean(p):                                       # years of hanging from one shoulder: the whole bag gives a little
    x, y, z = p
    q = z / H
    return (x + .006 * q * q, y + .010 * q * q - .004 * q * math.sin(9 * x + 1), z - .007 * q * math.pow(abs(x - .02) / W, 2) - .0025 * q * math.sin(24 * x))

def half(z):                                       # how wide a panel is at height z
    if z >= R:
        return W
    return W - R + math.sqrt(max(0, R * R - (R - z) * (R - z)))

def sub(a, b): return vec.sub(a, b)

def skin(place, wide, vs, t=T, n=28):
    """a strip of leather t thick on place(s, v), s across in metres, wide(v) to each side"""
    loops = []
    for v in vs:
        w = wide(v)
        def at(s, o):
            p = place(s, v)
            e = .0005
            nn = vec.norm(vec.cross(sub(place(s + e, v), place(s - e, v)), sub(place(s, v + e), place(s, v - e))))
            return lean(vec.add(p, vec.mul(nn, o)))
        r = t / 2
        loop = []
        for i in range(n + 1):
            loop.append(at(-(w - r) + 2 * (w - r) * i / n, r))
        for a in (45, 0, -45):
            loop.append(at(w - r + r * math.cos(math.radians(a)), r * math.sin(math.radians(a))))
        for i in range(n + 1):
            loop.append(at((w - r) - 2 * (w - r) * i / n, -r))
        for a in (225, 180, 135):
            loop.append(at(-(w - r) + r * math.cos(math.radians(a)), r * math.sin(math.radians(a))))
        loops.append(loop)
    return solid.loft(loops)

def steps(a, b, n): return [a + (b - a) * i / n for i in range(n + 1)]
def low(n=8): return [R * (1 - math.cos(math.radians(90 * i / n))) for i in range(n)]   # close where the corner turns

front = skin(lambda s, z: (s, -bulge(s, z), z), half, low() + steps(R, H, 24))
back = skin(lambda s, z: (-s, bulge(s, z) * .35 + .026, z), half, low() + steps(R, H, 24))

# the gusset: a U between them, 4 mm inside their edge, folded in towards the top
IN = .004
def u_path(v):                                     # v metres along the U, 0 at the left top
    w, r = W - IN, R - IN
    a = H - R
    b = a + r * pi / 2
    c = b + 2 * (W - R)
    if v <= a: return (-w, H - v, -1, 0)
    if v <= b:
        t = (v - a) / r
        return (-(W - R) - r * math.cos(t), R - r * math.sin(t), -math.cos(t), -math.sin(t))
    if v <= c: return (-(W - R) + (v - b), IN, 0, -1)
    if v <= c + r * pi / 2:
        t = pi / 2 - (v - c) / r
        return ((W - R) + r * math.cos(t), R - r * math.sin(t), math.cos(t), -math.sin(t))
    return (w, R + v - c - r * pi / 2, 1, 0)
ULEN = 2 * (H - R) + (R - IN) * pi + 2 * (W - R)
def gus(s, v):
    x, z, nx, nz = u_path(v)
    f = -bulge(x, z)                               # from the front panel to the back one, wherever they bulge to
    b = bulge(x, z) * .35 + .026
    y = (f + b) / 2 + s / .0395 * (b - f) / 2
    k = math.cos(min(1, abs(s) / .038) * pi / 2)
    fold = .020 * math.pow(max(0, z / H), 1.6) * k
    return (x - nx * fold, y, z - nz * fold)
gusset = skin(gus, lambda v: .0395, steps(0, ULEN, 110), n=20)

# the flap: from the back panel over the top and down the front
FLAP = .150                                        # how far down the front
TOPR = .016
def flap_p(s, v):                                  # v: 0 on the back, 5 cm down
    k = max(0, 1 - math.pow(abs(s) / W, 2.4))
    yb = .040 + .004
    yf = -(.043 + .004)
    crown = .010 * k + .004
    if v < .05: return (s, bulge(s, H) * .35 + .026 + .0035, H - .05 + v)
    v2 = v - .05
    span = .120
    if v2 < span:
        t = v2 / span
        a = t * pi
        y0 = bulge(s, H) * .35 + .026 + .0035
        y1 = -bulge(s, H - .010) - .0045
        return (s, (y0 + y1) / 2 + (y0 - y1) / 2 * math.cos(a), H - .010 * t + (.024 + crown * .4) * math.pow(math.sin(a), .8))
    z = H - .010 - (v2 - span)
    d = (v2 - span) / FLAP                          # its corners have curled
    return (s, -bulge(s, z) - .0045 - .011 * math.pow(abs(s) / W, 5) * math.pow(d, 3), z)
VEND = .05 + .120 + FLAP
def flap_w(v):
    d = VEND - v
    r = .045
    w = W + .004
    if d >= r: return w
    return w - r + math.sqrt(max(0, r * r - (r - d) * (r - d)))
flap = skin(flap_p, flap_w, steps(0, .05, 3) + steps(.052, .168, 26) + steps(.171, VEND - .045, 14) + [VEND - .045 * (1 - math.sin(math.radians(90 * i / 9))) for i in range(1, 10)], t=.003)

a = Asset("SM_Satchel")
a.add(front, "Leather")
a.add(back, "Leather")
a.add(gusset, "Leather")
a.add(flap, "Leather")

def off(place, s, v, o):                           # a point o metres out of a panel
    e = .0005
    nn = vec.norm(vec.cross(sub(place(s + e, v), place(s - e, v)), sub(place(s, v + e), place(s, v - e))))
    return lean(vec.add(place(s, v), vec.mul(nn, o)))

# two straps over the flap's edge, to buckles
zf = H - .010 - FLAP
for x in (-.088, .088):
    pts = [off(flap_p, x, v, -.0032) for v in steps(.112, VEND - .002, 14)]
    pts += [lean((x, -bulge(x, z) - .0040, z)) for z in (zf - .012, zf - .025, zf - .045, zf - .058)]
    a.add(forge.strap(path.spline(pts), wide=.024, ends="rivets", buckle=.66, out=(0, -1, .3)))
top = off(flap_p, 0, .110, -.001)
a.add(forge.handle("leather", wide=.11).move(at=top, rot=(-90, 0, 0)), mats={"Steel": "Brass"})

# the shoulder strap: from a ring on each side down to the ground and round behind
for k in (-1, 1):
    x, y, z = lean((k * (W - .004), 0, H - .035))
    a.add(solid.box((.0035, .024, .05), bev=.001).move(at=(x + k * .002, y, z - .012)), "Leather")
    a.add(solid.tube(path.round([(x + k * .005, y - .014, z + .012), (x + k * .005, y + .014, z + .012), (x + k * .020, y + .014, z + .024), (x + k * .020, y - .014, z + .024)], .005), .0019, closed=True, seg=12), "Brass")
xl, yl, zl = lean((-W - .017, 0, H - .011))
xr, yr, zr = lean((W + .017, 0, H - .011))
FL = .0018
way = path.spline([(xl, yl, zl), (xl - .016, yl, zl - .010), (xl - .024, .002, .14), (xl - .030, .008, .05), (xl - .048, .030, .008), (xl - .066, .075, FL), (xl - .02, .135, FL), (-.08, .15, FL),
       (.08, .145, FL), (.2, .15, FL), (.285, .10, FL), (.30, .02, FL), (.262, -.035, FL), (.215, -.022, .020), (xr + .024, -.006, .09), (xr + .016, yr, zr - .010), (xr, yr, zr)], 120)
def strip(pts, w, t):                              # flat on the ground, flat to the bag where it hangs
    loops = []
    m = len(pts)
    for i in range(m):
        d = vec.norm(sub(pts[min(m - 1, i + 1)], pts[max(0, i - 1)]))
        k = min(1, max(0, 1 - pts[i][2] / .07))
        k = k * k * (3 - 2 * k)
        side = -1 if pts[i][0] < 0 else 1
        o = vec.norm(vec.lerp((side, 0, .25), (0, 0, 1), k))
        o = vec.norm(sub(o, vec.mul(d, vec.dot(o, d))))
        r = vec.cross(d, o)
        q = []
        for u, h in rr(w, t, t * .42, seg=2):
            q.append(vec.add(pts[i], vec.add(vec.mul(r, u), vec.mul(o, h))))
        loops.append(q)
    return solid.loft(loops), loops
ribbon, edge = strip(way, .026, .0030)
a.add(ribbon, "Strap")
hang = [vec.add(p, (.0034, 0, 0)) for p in way[len(way) - 22:len(way) - 2]]
a.add(forge.strap(hang, wide=.0245, ends="rivets", buckle=.45, out=(1, 0, .1)))
for x, y, z, k in ((xl, yl, zl, -1), (xr, yr, zr, 1)):    # its ends folded round the rings
    a.add(solid.cyl(.0052, .026, at=(x, y, z), rot=(90, 0, 0), seg=24), "Strap")
rim_f = [lean((x, -bulge(x, z) - .0015, z)) for x, z in
         [(-W + .007, z) for z in steps(H - .01, R, 6)] + [(-W + .016, .013), (-W + R, .007)] + [(x, .007) for x in steps(-W + R + .03, W - R - .03, 7)] + [(W - R, .007), (W - .016, .013)] + [(W - .007, z) for z in steps(R, H - .01, 6)]]
rim_b = [lean((x, bulge(x, z) * .35 + .0275, z)) for x, z in
         [(-W + .007, z) for z in steps(H - .06, R, 5)] + [(-W + .016, .013), (-W + R, .007)] + [(x, .007) for x in steps(-W + R + .03, W - R - .03, 7)] + [(W - R, .007), (W - .016, .013)] + [(W - .007, z) for z in steps(R, H - .06, 5)]]
rim_l = [off(flap_p, s, v, -.0015) for s, v in
         [(-W + .003, v) for v in steps(.004, VEND - .045, 22)] + [(-W + .017, VEND - .017), (-W + .041, VEND - .007)] + [(x, VEND - .007) for x in steps(-W + .07, W - .07, 6)] + [(W - .041, VEND - .007), (W - .017, VEND - .017)] + [(W - .003, v) for v in steps(VEND - .045, .004, 22)]]
n = tex.noise
fold = (tex.axis("z") - (H - .03)).step(0, .03)
hide = tex.like("leather", color="#6b3f22", wear=.6, dirt=.5, age=.7).add(
    tex.layer(color="#4a2a16", rough=.75, height=-.0005, mask=n("cracks", .016, rough=.6, stretch=2.5, seed=4).step(.80, .97) * fold * n("fbm", .05, seed=7).step(.35, .6)),
    tex.layer(color="#a47448", rough=.7, mask=tex.max(n("fbm", .02, rough=.75, warp=.4, seed=8).step(.5, .72) * tex.edge(.006) * .8, n("scratches", .05, seed=3).step(.72, .95) * n("fbm", .07, seed=12).step(.45, .65) * .7)),
    tex.seam(rim_f, thread="#b39a6b", rows=[0]), tex.seam(rim_b, thread="#b39a6b", rows=[0]), tex.seam(rim_l, thread="#b39a6b", rows=[0]))
strap = tex.like("leather", color="#54301a", wear=.65, dirt=.4)
a.used([top], r=.05)
a.texture({"Leather": hide, "Strap": strap, "Brass": tex.like("brass", age=.6, wear=.3), "Thread": tex.like("cotton", color="#b39a6b", dirt=.4)}, size=2048)
a.done()
render("satchel", of="SM_Satchel", light="product", floor="#8b8378", size=760, camera=[{"name": "a", "turn": 25, "tilt": 18}, {"name": "b", "turn": 62, "tilt": 14}, {"name": "c", "turn": 200, "tilt": 22}, {"name": "d", "on": [-.088, -.06, .12], "near": .075, "turn": 20, "tilt": 10}])

# A port of game-test's Art/Home/build_home.py (dev at 0beed68), first assets: the shell, the
# door, the window, the radiator and the kitchen. Same calls, same numbers, same order, so each
# asset can be compared with Blender's build of it. Room: x from the front door (0) to the
# window (7.0), y from the kitchen wall (0) to the sofa wall (5.3), z up, metres.

L, W, H = 7.0, 5.3, 2.70
WY = W / 2
PI = math.pi

def notched(w, h, x1, x2, top, r, pad = 0):
    """A wall outline with a doorway cut up from the floor."""
    return [(-pad, 0), (x1, 0)] + arc(x1 + r, top - r, r, 180, 90) + arc(x2 - r, top - r, r, 90, 0) + [(x2, 0), (w + pad, 0), (w + pad, h), (-pad, h)]

# ================================================================ the shell

def Shell():
    a = Asset("SM_Shell")
    a.sheet(rect(-.25, 0, W + .25, H), [rr(3.2, 1.45, .28, 12, WY, 1.475)], .35, "Concrete", at = (L, 0, 0), rot = (90, 0, 90), bev = .006, offset = False)
    a.span((-.25, -.25, H), (L + .35, W + .25, H + .25), "Concrete", bev = 0, offset = False, grain = "y")
    for x in (1.0, 2.6, 4.2, 5.8):
        a.box((.16, W + .02, .15), (x, W / 2, H - .07), "Concrete", bev = .007, grain = "y")
    a.sheet(rect(-.2, 0, L, H), [], .2, "Plaster", at = (0, 0, 0), rot = (90, 0, 0), bev = 0, offset = False)
    a.sheet(notched(L, H, 1.05, 1.95, 2.1, .09, .0), [], .2, "Plaster", at = (0, W + .2, 0), rot = (90, 0, 0), bev = .004, offset = False)
    a.sheet(notched(W, H, 3.25, 4.15, 2.1, .09, .2), [], .2, "Plaster", at = (-.2, 0, 0), rot = (90, 0, 90), bev = .004, offset = False)
    a.span((1.0, W + .2, 0), (2.0, W + .25, 2.2), "Dark", bev = 0)
    a.done("mesh", ao = 0)

def FloorMain():
    a = Asset("SM_Floor")
    a.span((0, 0, -.2), (L, W, 0), "Floor", bev = 0, offset = False)
    a.done("mesh", ao = 0)

def Skirting():
    a = Asset("SM_Skirting")
    p = [(0, 0), (.013, 0), (.013, .062), (.010, .070), (.004, .074), (0, .075)]
    def run(x1, y1, x2, y2):
        n = vec.norm((-(y2 - y1), x2 - x1, 0))
        a.loft([[vec.add((x, y, v), vec.mul(n, u)) for u, v in p] for x, y in ((x1, y1), (x2, y2))], "SkirtPaint")
    run(3.56, 0, L, 0)
    run(L, 0, L, W)
    run(L, W, 2.02, W)
    run(.98, W, 0, W)
    run(0, W, 0, 4.22)
    run(0, 3.18, 0, 0)
    run(0, 0, .42, 0)
    a.done("mesh", ao = 0)

def ring(x, top, r, foot = 0.0, n = 8):
    """The path of a door opening from one foot to the other."""
    return [(-x, foot)] + arc(-x + r, top - r, r, 180, 90, n) + arc(x - r, top - r, r, 90, 0, n) + [(x, foot)]

def band(inner, outer):
    return inner + outer[::-1]

JAMB, JTOP, STOP = .437, 2.087, .025
LEAF_Y0, LEAF_Y1, STOP_Y = -.004, .040, .0435
HINGE = (-.439, -.012)

def DoorFrame():
    a = Asset("SM_DoorFrame")
    R = (90, 0, 0)
    jamb, stop = ring(JAMB, JTOP, .08), ring(JAMB - STOP, JTOP - STOP, .055)
    for y in (.0, .214):
        a.sheet(band(jamb, ring(.505, 2.155, .13)), [], .014, "SteelPaint", at = (0, y, 0), rot = R, bev = .002)
    a.sheet(band(jamb, ring(.464, 2.114, .10, -.01)), [], .204, "SteelPaint", at = (0, .202, 0), rot = R, bev = 0)
    a.sheet(band(stop, ring(JAMB + .006, JTOP + .006, .084)), [], .20 - STOP_Y, "SteelPaint", at = (0, .20, 0), rot = R, bev = .003)
    q = ring(JAMB - STOP + .011, JTOP - STOP + .011, .064, .016)
    a.tube([(x, STOP_Y + .0005, z) for x, z in q], .0046, "Rubber", seg = 8)
    a.span((-.455, -.012, -.01), (.455, .214, .012), "Steel", bev = .004)
    a.sheet([(STOP_Y, .008), (.074, .008), (.074, .026), (.064, .034), (STOP_Y + .004, .034), (STOP_Y, .030)], [], 2 * JAMB, "Steel", at = (-JAMB, 0, 0), rot = (90, 0, 90), bev = .0015)
    a.tube([(-JAMB + .01, STOP_Y + .0005, .0245), (JAMB - .01, STOP_Y + .0005, .0245)], .0042, "Rubber", seg = 8)
    a.box((.0025, .030, .16), (JAMB, .019, 1.05), "Steel", bev = .0008)
    a.box((.003, .014, .030), (JAMB - .0002, .019, 1.05), "Dark", bev = .0005)
    a.box((.003, .014, .034), (JAMB - .0002, .019, 1.20), "Dark", bev = .0005)
    for s in (-1, 1):
        for z in (.18, .78, 1.42, 1.96):
            a.bolt((s * (JAMB - STOP), .12, z), (0, -90 * s, 0), .0052)
    for z in (.25, 1.05, 1.85):
        a.box((.030, .004, .090), (-.452, -.0150, z), "Steel", bev = .001)
    a.done("mesh")

def DoorLeaf():
    a = Asset("SM_DoorLeaf")
    ox, oy = HINGE
    x0 = -JAMB + .004 - ox
    w, h, z0 = 2 * (JAMB - .004), JTOP - .004 - .0165, .0165
    cx, cy = x0 + w / 2, (LEAF_Y0 + LEAF_Y1) / 2 - oy
    lock = x0 + w - .066
    o = [(0, 0), (w, 0)] + arc(w - .076, h - .076, .076, 0, 90) + arc(.076, h - .076, .076, 90, 180)
    a.sheet(o, [], LEAF_Y1 - LEAF_Y0, "DoorPaint", at = (x0, LEAF_Y1 - oy, z0), rot = (90, 0, 0), bev = .0025, grain = "y")
    a.box((w - .03, .020, .010), (cx, cy + .006, z0 - .0005), "Rubber", bev = .002)
    for s in (-1, 1):
        f = cy + s * .022
        for cz, hh in ((1.42, 1.02), (.46, .62)):
            a.tube([(x, f - s * .0005, z) for x, z in rr(.62, hh, .10, 10, cx, cz)], .0062, "DoorPaint", seg = 10, closed = True)
        a.sheet(rr(.052, .20, .026, 8), [], .006, "Steel", at = (lock, f + (.006 if s > 0 else 0), 1.02), rot = (90, 0, 0), bev = .0015)
        a.lathe([(0, 0), (.013, 0), (.013, .030), (.010, .034), (0, .034)], "Steel", at = (lock, f + s * .005, 1.05), rot = (-90 * s, 0, 0), seg = 20)
        a.tube([(lock, f + s * .005, 1.05), (lock, f + s * .044, 1.05), (lock - .11, f + s * .048, 1.048)], .0085, "Steel", seg = 14, bend = .022)
        a.lathe([(0, 0), (.016, 0), (.016, .010), (.013, .013), (0, .013)], "Steel", at = (lock, f, 1.20), rot = (-90 * s, 0, 0), seg = 24)
        a.lathe([(0, 0), (.013, 0), (.013, .004), (.008, .006), (.0065, .003), (0, .003)], "Steel", at = (cx, f, 1.56), rot = (-90 * s, 0, 0), seg = 24)
    a.sheet(rr(.10, .10, .02), [], .003, "Print31", at = (cx, cy + .025, 1.72), rot = (90, 0, 180), bev = .0005, offset = False)
    a.box((.002, .026, .22), (x0 + w + .0002, cy, 1.10), "Steel", bev = .0006)
    a.box((.004, .012, .026), (x0 + w + .0008, cy, 1.05), "Steel", bev = .001)
    for z in (.25, 1.05, 1.85):
        for k in (-1, 0, 1):
            a.lathe([(0, -.0165), (.0072, -.0165), (.0080, -.0157), (.0080, .0157), (.0072, .0165), (0, .0165)], "Steel", at = (0, 0, z + k * .0335), seg = 18)
        a.lathe([(0, 0), (.005, 0), (.005, .003), (.003, .005), (0, .005)], "Steel", at = (0, 0, z + .050), seg = 14)
        a.box((.034, .003, .090), (.021, cy - .0225, z), "Steel", bev = .0008)
    a.hull((w, .046, h - .01), (cx, cy, z0 + h / 2))
    a.done("boxes")

def WindowFrame():
    a = Asset("SM_WindowFrame")
    R = (90, 0, 90)
    a.sheet(rr(3.2, 1.45, .28, 14), [rr(3.09, 1.34, .225, 14)], .09, "BlackSteel", at = (0, 0, 0), rot = R, bev = .004)
    a.sheet(rr(3.09, 1.34, .225, 14), [rr(3.076, 1.326, .218, 14)], .02, "Rubber", at = (.035, 0, 0), rot = R, bev = .002)
    a.box((.075, .055, 1.36), (.045, -.62, 0), "BlackSteel", bev = .005)
    a.box((.022, .075, 1.36), (-.006, -.62, 0), "BlackSteel", bev = .004)
    s = rr(.88, 1.30, .20, 12, -1.085, 0)
    s2 = rr(.80, 1.22, .165, 12, -1.085, 0)
    a.sheet(s, [s2], .045, "BlackSteel", at = (.0, 0, 0), rot = R, bev = .004)
    a.sheet(rr(.030, .12, .015, 8, -.672, -.05), [], .010, "Steel", at = (-.010, 0, 0), rot = R, bev = .002)
    a.tube([(-.008, -.672, -.05), (-.040, -.672, -.05), (-.044, -.672, .07)], .0075, "Steel", bend = .016, seg = 14)
    for y in [-1.45 + .2 * i for i in range(15)]:
        for z in (-.6975, .6975):
            a.bolt((-.0005, y if abs(y) < 1.3 else math.copysign(1.3, y), z), (0, -90, 0), .0052, "BlackSteel")
    a.done("mesh")

def WindowGlass():
    a = Asset("SM_WindowGlass")
    a.sheet(rr(3.08, 1.33, .22, 14), [], .006, "WindowGlass", rot = (90, 0, 90), bev = 0, offset = False)
    a.done("mesh", ao = 0)

def Sill():
    a = Asset("SM_Sill")
    a.sheet(rr(.40, 2.70, .035, 6), [], .030, "Walnut", bev = .004, grain = "y")
    for y in (-.9, 0, .9):
        a.sheet([(-.16, 0), (0, -.14), (0, 0)], [], .005, "BlackSteel", at = (.03, y, 0), rot = (90, 0, 0), bev = .001)
    a.done("mesh")

def Radiator():
    a = Asset("SM_Radiator")
    n = 16
    p = .058
    for i in range(n):
        y = (i - (n - 1) / 2) * p
        a.sheet(rr(.13, .56, .045, 8), [rr(.026, .40, .013, 6, -.028, 0), rr(.026, .40, .013, 6, .028, 0)], .044, "RadiatorPaint", at = (0, y + .022, .37), rot = (90, 0, 0), bev = .010, seg = 3)
        for z in (.135, .605):
            a.lathe([(0, 0), (.021, 0), (.021, p), (0, p)], "RadiatorPaint", at = (0, y - p / 2, z), rot = (-90, 0, 0), seg = 16)
    for s in (-1, 1):
        a.box((.11, .03, .09), (0, s * .38, .045), "RadiatorPaint", bev = .006)
    e = n / 2 * p
    a.lathe([(0, 0), (.017, 0), (.017, .03), (.022, .032), (.022, .05), (.012, .054), (.012, .08), (0, .08)], "Copper", at = (0, e, .135), rot = (-90, 0, 0), seg = 20)
    a.lathe([(0, 0), (.021, 0), (.024, .008), (.024, .045), (.019, .055), (0, .056)], "Plastic", at = (0, e + .065, .15), seg = 24, rim = (1, 3))
    a.tube([(0, e + .065, .14), (0, e + .065, -.0)], .008, "Copper", seg = 14)
    a.tube([(0, -e, .135), (0, -e - .05, .135), (0, -e - .05, 0)], .008, "Copper", seg = 14, bend = .02)
    a.hull((.14, n * p, .60), (0, 0, .33))
    a.done("boxes")

KW = .60
HOB = [(-.14, .18, .075), (.13, .18, .09), (-.14, .42, .09), (.13, .42, .075)]

def Kitchen():
    a = Asset("SM_Kitchen")
    n = 4
    w = KW * n
    a.span((0, .0, 0), (w, .53, .10), "BlackSteel", bev = .002)
    for i in range(n + 1):
        x = min(max(i * KW, .009), w - .009)
        a.span((x - .009, .004, .10), (x + .009, .575, .885), "SteelPaint", bev = .001)
    a.span((0, .004, .10), (w, .57, .118), "SteelPaint", bev = .001)
    a.span((0, .0, .10), (w, .006, .885), "SteelPaint", bev = 0)
    a.span((.0, .55, .868), (w, .572, .885), "SteelPaint", bev = .001)
    a.span((2 * KW + .01, .01, .47), (3 * KW - .01, .52, .486), "Walnut", bev = .001)
    sx = 1.5 * KW
    a.tube([(sx, .30, .72), (sx, .30, .52), (sx + .07, .30, .50), (sx + .07, .30, .62), (sx + .07, .02, .62)], .020, "Plastic", bend = .035, seg = 16)
    a.lathe([(0, 0), (.030, 0), (.030, .03), (0, .03)], "Plastic", at = (sx, .30, .62), seg = 20)
    for dx in (-.06, -.10):
        a.tube([(sx + dx, .05, .86), (sx + dx, .08, .5), (sx + dx - .02, .03, .4)], .006, "Conduit", bend = .08)
    bowl = lambda g, z: flat(rr(.44 - g, .38 - g, .06, 8, sx, .30), z)
    a.sheet(rr(w + .016, .615, .006, 3, w / 2, .3075), [[(x, y) for x, y, _ in bowl(0, 0)]], .030, "Stainless", at = (0, 0, .885), bev = .003)
    a.loft([bowl(0, .915), bowl(.006, .911), bowl(.016, .90), bowl(.026, .76), bowl(.05, .738), bowl(.10, .730), bowl(.30, .727)], "Stainless", cap = (False, True), wear = (0,))
    a.lathe([(.036, .0), (.036, .0025), (.030, .003), (.026, -.004), (.0, -.005)], "Chrome", at = (sx, .30, .729), seg = 32)
    a.span((-.008, 0, .915), (w + .008, .012, .955), "Stainless", bev = .002)
    for i in range(6):
        a.sheet(rr(.006, .26, .003, 4), [], .0012, "Stainless", at = (sx + .28 + i * .028, .31, .9145), bev = .0005)
    ox = 3.5 * KW
    cav = lambda g: [(x, z) for x, z in rr(.50 - g, .42 - g, .03, 6, ox, .40)]
    a.sheet(rr(.594, .60, .012, 5, ox, .42), [cav(0)], .02, "BlackSteel", at = (0, .575, 0), rot = (90, 0, 0), bev = .0015)
    a.loft([[(x, .57, z) for x, z in cav(0)], [(x, .10, z) for x, z in cav(.02)]], "OvenEnamel", cap = (False, True))
    for z in (.32, .46):
        for k in range(13):
            a.tube([(ox - .22 + k * .0367, .12, z), (ox - .22 + k * .0367, .54, z)], .0022, "Chrome", seg = 8)
        for y in (.12, .54):
            a.tube([(ox - .235, y, z - .003), (ox + .235, y, z - .003)], .003, "Chrome", seg = 8)
    a.sheet(rr(.594, .145, .012, 5, ox, .80), [], .022, "Stainless", at = (0, .597, 0), rot = (90, 0, 0), bev = .0025)
    a.sheet(rr(.56, .50, .03, 8, ox, .305), [], .006, "BlackGlass", at = (0, 0, .9145), bev = .002, offset = False)
    for x, y, r in HOB:
        a.lathe([(r + .003, .0063), (r + .006, .0066), (r + .009, .0063)], "Steel", at = (ox + x, y, .9142), seg = 48)
    a.clear_hulls()
    a.hull((w, .57, .10), (w / 2, .285, .05))
    a.done("mesh", ao = .08)

def front(a, w, h, at, pull = True):
    """A pressed steel front with a rolled edge and a finger pull along its top."""
    a.sheet(rr(w, h, .018, 6), [], .019, "CabinetPaint", at = at, rot = (90, 0, 0), bev = .0035, seg = 3)
    if pull:
        a.sheet(rr(.16, .022, .011, 6), [], .016, "BlackSteel", at = (at[0], at[1] + .016, at[2] + h / 2 - .045), rot = (90, 0, 0), bev = .003)

def KDoor():
    a = Asset("SM_KDoor")
    front(a, .594, .765, (.30, .019, .3825))
    a.span((.02, -.0005, .02), (.58, 0, .745), "SteelPaint", bev = 0)
    for z in (.10, .66):
        a.box((.05, .012, .045), (.035, -.006, z), "Steel", bev = .003)
    a.hull((.594, .02, .765), (.30, .01, .3825))
    a.done("boxes")

def KDrawer():
    for name, h in (("SM_KDrawerS", .225), ("SM_KDrawerL", .300)):
        a = Asset(name)
        front(a, .594, h - .006, (0, .019, h / 2))
        d, iw, sh = .50, .52, h - .075
        a.span((-iw / 2, -d, .03), (iw / 2, 0, .036), "Walnut", bev = 0, grain = "y")
        for s in (-1, 1):
            a.box((.012, d, sh), (s * (iw / 2 - .006), -d / 2, .03 + sh / 2), "SteelPaint", bev = .001)
            a.box((.006, d, .02), (s * (iw / 2 + .008), -d / 2, .06), "Steel", bev = .001)
        a.box((iw, .012, sh), (0, -d + .006, .03 + sh / 2), "SteelPaint", bev = .001)
        a.box((iw, .012, sh), (0, -.006, .03 + sh / 2), "SteelPaint", bev = .001)
        a.hull((.594, .02, h - .006), (0, .01, h / 2))
        a.hull((iw, d, .02), (0, -d / 2, .026))
        for s in (-1, 1):
            a.hull((.02, d, sh), (s * (iw / 2 - .006), -d / 2, .03 + sh / 2))
        a.hull((iw, .02, sh), (0, -d + .006, .03 + sh / 2))
        a.done("boxes")

def OvenDoor():
    a = Asset("SM_OvenDoor")
    a.sheet(rr(.594, .60, .014, 6, 0, .30), [rr(.44, .30, .035, 8, 0, .29)], .024, "Stainless", at = (0, .024, 0), rot = (90, 0, 0), bev = .003)
    a.sheet(rr(.46, .32, .035, 8, 0, .29), [], .006, "OvenGlass", at = (0, .014, 0), rot = (90, 0, 0), bev = 0)
    for s in (-1, 1):
        a.tube([(s * .22, .02, .535), (s * .22, .058, .535)], .008, "Steel", seg = 14)
    a.tube([(-.25, .058, .535), (.25, .058, .535)], .0095, "Steel", seg = 18)
    a.hull((.594, .026, .60), (0, .012, .30))
    a.hull((.5, .02, .02), (0, .058, .535))
    a.done("boxes")

def Knob():
    a = Asset("SM_Knob")
    a.lathe([(0, .024), (.0155, .024), (.0175, .022), (.019, .006), (.022, .004), (.022, 0), (0, 0)], "BlackSteel", seg = 36, rim = (1, 3))
    a.box((.004, .034, .012), (0, 0, .026), "Steel", bev = .0012)
    a.done("hull")

def HobRing():
    a = Asset("SM_HobRing")
    for k in range(7):
        r = .016 + k * .0105
        a.lathe([(r, 0), (r + .0018, .0007), (r + .0052, .0007), (r + .007, 0)], "Coil", seg = 56, offset = False)
    a.done("hull", ao = 0)

def Tap():
    a = Asset("SM_Tap")
    a.lathe([(0, 0), (.026, 0), (.026, .004), (.022, .009), (.0185, .012), (.0185, .085), (.016, .092), (0, .092)], "Chrome", seg = 36, rim = (1,))
    a.tube([(0, 0, .085), (0, 0, .30), (0, .10, .375), (0, .19, .30), (0, .192, .245)], .0115, "Chrome", seg = 22, bend = .10)
    a.lathe([(0, 0), (.0135, 0), (.0135, .026), (.0115, .028), (0, .028)], "Chrome", at = (0, .192, .222), seg = 28)
    a.lathe([(0, -.0005), (.0095, -.0005)], "Dark", at = (0, .192, .222), seg = 20)
    a.done("hull")
    b = Asset("SM_TapLever")
    b.lathe([(0, 0), (.0125, 0), (.0125, .022), (.010, .026), (0, .026)], "Chrome", rot = (0, 90, 0), seg = 24)
    b.tube([(.016, 0, 0), (.020, 0, .02), (.034, 0, .088)], lambda t: .0055 - .0015 * t, "Chrome", seg = 14, bend = .01)
    b.done("hull")

def Water():
    a = Asset("SM_Stream")
    a.lathe([(.0088, 0), (.0078, -.03), (.0070, -.10), (.0064, -.2), (.0062, -.36), (.0075, -.385), (.018, -.397), (.034, -.400)], "Water", seg = 18, uv = "wrap")
    a.done("hull", ao = 0)
    a = Asset("SM_SinkWater")
    a.sheet(rr(.415, .355, .055, 8), [], .001, "WaterPool", bev = 0, offset = False)
    a.done("hull", ao = 0)

def Splashback():
    a = Asset("SM_Splashback")
    a.span((0, 0, 0), (2.46, .009, .60), "Tile", bev = 0, offset = False)
    a.span((-.004, 0, 0), (0, .012, .60), "Steel", bev = 0)
    a.span((2.46, 0, 0), (2.464, .012, .60), "Steel", bev = 0)
    a.done("mesh", ao = 0)

def KShelf():
    a = Asset("SM_KShelf")
    w = 2.40
    a.sheet(rr(w, .235, .012, 5), [], .030, "Walnut", at = (0, .1205, 0), bev = .0035)
    for x in (-1.0, 0, 1.0):
        a.tube([(x, .004, -.12), (x, .004, .004), (x, .215, .004)], .0055, "BlackSteel", bend = .012, at = (0, 0, -.008))
        a.tube([(x, .004, -.11), (x, .20, -.004)], .004, "BlackSteel", at = (0, 0, -.008))
    a.box((w - .12, .016, .010), (0, .16, -.005), "Steel", bev = .001)
    a.box((w - .14, .010, .002), (0, .16, -.0105), "Strip", bev = 0)
    a.hull((w, .235, .03), (0, .1205, .015))
    a.done("boxes")

for build in (Shell, FloorMain, Skirting, DoorFrame, DoorLeaf, WindowFrame, WindowGlass, Sill, Radiator, Kitchen, KDoor, KDrawer, OvenDoor, Knob, HobRing, Tap, Water, Splashback, KShelf):
    build()

# The room, as game-test's Art/Home/room.py places these assets.
kx = lambda i: 1.12 + i * .6
for m, at, yaw in (("SM_Shell", (0, 0, 0), 0), ("SM_Floor", (0, 0, 0), 0), ("SM_Skirting", (0, 0, 0), 0),
                   ("SM_DoorFrame", (0, 3.70, 0), 90), ("SM_DoorFrame", (1.5, W, 0), 0), ("SM_WindowFrame", (7.20, WY, 1.475), 0), ("SM_Sill", (6.99, WY, .752), 0), ("SM_Radiator", (6.895, WY, 0), 0),
                   ("SM_Kitchen", (1.12, 0, 0), 0), ("SM_Splashback", (1.10, 0, .955), 0), ("SM_KShelf", (2.35, 0, 1.57), 0), ("SM_Tap", (2.02, .072, .915), 0)):
    put(m, at, yaw)
put("SM_WindowGlass", (7.245, WY, 1.475), shadow = False)
put("SM_DoorLeaf", (-HINGE[1], 3.70 + HINGE[0], 0), 90, "Hinge", label = "FRONT DOOR")
put("SM_DoorLeaf", (1.5 + HINGE[0], W + HINGE[1], 0), 0, "Hinge", label = "BEDROOM DOOR")
put("SM_KDrawerL", (kx(.5), .576, .105), 0, "Hinge", label = "DRAWER")
put("SM_KDrawerS", (kx(.5), .576, .408), 0, "Hinge", label = "DRAWER")
put("SM_KDrawerS", (kx(.5), .576, .636), 0, "Hinge", label = "DRAWER")
for i in (1, 2):
    put("SM_KDoor", (kx(i) + .002, .576, .105), 0, "Hinge", label = "CUPBOARD")
put("SM_OvenDoor", (kx(3.5), .577, .118), 0, "Hinge", label = "OVEN")
put("SM_TapLever", (2.0385, .072, .985), 0, "Switch", label = "TAP")
for i, (x, y, r) in enumerate(HOB):
    put("SM_Knob", (kx(3.5) - .195 + i * .13, .5975, .80), 0, "Switch", rot = (-90, 0, 0), label = "HOB")
    put("SM_HobRing", (kx(3.5) + x, y, .9208), 0, "Device", scale = r / .09)
put("SM_Stream", (2.02, .264, 1.136), 0, "Water")

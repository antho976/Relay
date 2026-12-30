# A lamp made of a trumpet and a kneeling pawn
a = Asset("SM_PawnLamp")
# a chess pawn that kneels: its round head bowed, body bent over one knee, turned ebony that has learned to bend
c = solid.clay(fine=.0009)
c = c.meld(solid.lathe([(0, 0), (.050, 0), (.052, .003), (.052, .010), (.048, .014), (.044, .016), (.044, .021), (.040, .025), (0, .025)], seg=96), join=0)
# the knee on the ground, shin behind, the other foot set down, thigh level
c = c.limb([(.016, .036, .034, .0085), (.017, .010, .034, .0100), (.018, -.014, .036, .0110), (.012, .004, .060, .0135), (.004, .016, .080, .0170)], join=.006)
c = c.limb([(-.018, -.026, .030, .0080, .0065), (-.018, -.020, .038, .0085), (-.018, -.020, .062, .0100), (-.016, -.022, .070, .0115), (-.008, .004, .076, .0150)], join=.006)
c = c.ball((-.018, -.029, .029), (.0085, .0150, .0055), join=.004).ball((.016, .042, .031), (.0075, .012, .006), join=.004)
# trunk: a pawn's waist and flare, bowed forward
c = c.limb([(-.001, .014, .076, .0215), (0, .013, .092, .0165), (0, .008, .112, .0150), (0, -.002, .132, .0195), (0, -.008, .146, .0215)], join=.008)
NK, HD = (0, -.014, .157), (0, -.026, .178)
col = xf(NK, (30, 0, 0))
c = c.meld(solid.lathe([(0, -.005), (.021, -.005), (.0245, -.002), (.0245, .001), (.0205, .004), (.0135, .006), (0, .006)], seg=72), m=col, join=.0015)
c = c.ball(HD, .0198, join=.003)
# arms raised: both hands hold the trumpet on its shoulder
def P(s, u, v=0):
    # along the horn s, up from it u, side v; the horn leans
    m = xf((.018, .010, .200), (0, -38, 74))
    return m.point((s, v, u))
G1, G2 = P(.062, -.006), P(.012, -.046)
print(G1, G2)
c = c.limb([(.017, -.004, .146, .0085), (.038, .008, .150, .0080), (.048, .030, .176, .0068), G1 + (.0056,)], join=.006).ball(G1, (.0085, .0080, .0085), join=.004)
c = c.limb([(-.017, -.002, .146, .0085), (-.036, .004, .148, .0080), (-.030, .024, .166, .0068), G2 + (.0056,)], join=.006).ball(G2, (.0085, .0080, .0085), join=.004)
a.add(c, "Ebony")
a.lathe([(0, -.012), (.060, -.012), (.0625, -.009), (.0625, -.002), (.058, .001), (0, .001)], "Walnut", seg=96)
# the trumpet: bell up and forward, tube loops back; the lamp shines from the bell
bell = path.spline([P(-.075, .0), P(.02, 0), P(.14, 0)], 40)
def rb(t):
    return .0058 + .0012 * t + .058 * pow(t, 9) + .010 * pow(t, 3.2)
loops = []
ax = vec.norm(vec.sub(P(1, 0), P(0, 0)))
s1 = vec.norm(vec.cross(ax, (0, 0, 1)))
s2 = vec.cross(s1, ax)
def ring(p, r, n=80):
    return [vec.add(p, vec.add(vec.mul(s1, r * cos(2 * pi * j / n)), vec.mul(s2, r * sin(2 * pi * j / n)))) for j in range(n)]
T = [k / 60 for k in range(61)]
T = [1 - pow(1 - t, 1.8) for t in T]
A0, A1 = P(-.075, 0), P(.150, 0)
for t in T:
    loops.append(ring(vec.lerp(A0, A1, t), rb(t)))
loops.append(ring(vec.lerp(A0, A1, 1.004), rb(1) + .0008))
for t in reversed(T[8:]):
    loops.append(ring(vec.lerp(A0, A1, t), rb(t) - .0012))
a.loft(loops, "Brass", cap=(True, True))
a.tube(ring(vec.lerp(A0, A1, 1.0), rb(1) + .0004, 72), .0013, "Brass", seg=10, closed=True)
# loops of tube and three valves
tube = [P(-.074, 0), P(-.094, -.004), P(-.104, -.020), P(-.094, -.036), P(-.070, -.040), P(.030, -.040), P(.046, -.036), P(.052, -.026), P(.046, -.016), P(.030, -.012)]
a.tube(path.spline(tube, 70), .0054, "Brass", seg=20)
for k in range(3):
    b = [P(-.030 + k * .0165, u, .004) for u in (-.052, .014)]
    a.tube(b, .0074, "Brass", seg=36)
    for (u, r) in [(-.053, .0082), (.014, .0082)]:
        a.tube([P(-.030 + k * .0165, u - .002, .004), P(-.030 + k * .0165, u + .002, .004)], r, "Brass", seg=36)
    a.tube([P(-.030 + k * .0165, .014, .004), P(-.030 + k * .0165, .024, .004)], .0016, "Steel", seg=12)
    a.tube([P(-.030 + k * .0165, .024, .004), P(-.030 + k * .0165, .0258, .004)], .0052, "Pearl", seg=28)
for s in (-.055, .055):
    a.tube([P(s, -.006), P(s, -.036)], .0016, "Brass", seg=10)
# bulb in the bell, flex from the mouthpiece end down the pawn's back to the foot
B0 = vec.lerp(A0, A1, .90)
def bl(t):
    return vec.add(B0, vec.mul(ax, .040 * t))
a.loft([ring(bl(t), max(.0004, .0150 * pow(sin(pi * min(1, .12 + .88 * t)), .62)), 36) for t in [k / 14 for k in range(15)]], "Bulb")
a.tube([vec.lerp(A0, A1, .84), B0, bl(.05)], .0075, "Brass", seg=24)
a.tube(path.spline([P(-.103, -.018), (.04, .062, .14), (.030, .055, .08), (.045, .048, .02), (.055, .075, -.008), (.10, .115, -.010), (.17, .10, -.0098)], 60), .0019, "Flex", seg=10)
a.texture({"Ebony": tex.like("walnut", color="#2a1710", wear=.5, dirt=.35), "Walnut": tex.like("walnut", wear=.4, dirt=.4), "Brass": tex.like("brass", kind="polished", wear=.35, dirt=.4) if False else tex.like("brass", wear=.3, dirt=.4, age=.3), "Steel": tex.like("steel"), "Pearl": tex.like("porcelain", color="#f2ece4"), "Flex": tex.like("cloth", color="#6d2a1c")}, size=2048)
a.done(tris=70000)
material("Bulb", glow="#ffd394", power=9)
render("lamp", of="SM_PawnLamp", light="product", floor="#7d7a75", size=(900, 1000), camera=[{"name": "whole", "turn": 34, "tilt": 8}, {"name": "near", "turn": -30, "tilt": 6, "on": (0, 0, .15), "near": .07}])

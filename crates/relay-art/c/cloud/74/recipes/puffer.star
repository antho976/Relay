# 65. A pufferfish covered in keys of coral.
n = tex.noise
rng = Rng("puffer")
c = solid.clay(fine=.0022)
c = c.ball((0, 0, .20), (.105, .115, .100)).limb([(0, .09, .205, .045, .042), (0, .15, .205, .020, .022)], up=(0, 0, 1), join=.04)
c = c.ball((0, -.112, .195), (.034, .022, .022), join=.02, mark="lip").ball((0, -.134, .195), (.018, .016, .007), cut=True, join=.004, mark="mouth")
c = c.ball((.074, -.072, .235), .026, both=True, join=.010).ball((.083, -.078, .240), .0195, both=True, join=.002, mark="eye")
c = c.flap([(0, .145, .222), (0, .215, .250), (0, .225, .205), (0, .215, .160), (0, .145, .190)], .007, join=.01)
c = c.flap([(0, .07, .292), (0, .115, .335), (0, .135, .300), (0, .105, .270)], .007, join=.01)
c = c.flap([(.098, -.005, .220), (.150, .035, .245), (.165, .045, .205), (.145, .035, .170), (.098, -.005, .190)], .007, both=True, join=.01)
for i in range(5):
    c = c.draw([(.006, -.003, [(0, .15, .198 + .006 * (i - 2) + .006), (0, .213, .205 + .020 * (i - 2))])]) if False else c
c = c.strokes((.004, .007), (-.0009, .0010), 0, n=6000, seed=3)
a = Asset("SM_KeyPuffer")
a.add(c, "Fish")
# a key: ring bow, stem, bit; grown of coral
def key(seed, L):
    k = solid.clay(fine=.0008)
    r = L * .20
    ring = path.circle(r, n=22)
    k = k.limb([(p[0], 0, L + r * .8 + p[1], L * .062) for p in ring + ring[:1]], join=.001)
    if seed % 3 == 1:
        for q in range(3):
            b = radians(90 + q * 120)
            k = k.ball((r * 1.05 * cos(b), 0, L + r * .8 + r * 1.05 * sin(b)), L * .10, join=.002)
    k = k.limb([(0, 0, -.004, L * .075), (0, 0, L * .4, L * .055), (0, 0, L * .85, L * .06)], join=.002)
    k = k.limb([(0, 0, L * .82, L * .09), (0, 0, L * .86, L * .09)], join=.002)
    if seed % 3 == 0: k = k.meld(solid.box((L * .24, L * .07, L * .10), at=(L * .13, 0, L * .20)), join=.001).meld(solid.box((L * .17, L * .07, L * .07), at=(L * .11, 0, L * .36)), join=.001)
    elif seed % 3 == 1: k = k.meld(solid.box((L * .26, L * .07, L * .24), at=(L * .13, 0, L * .27)).cut(solid.box((L * .10, 1, L * .07), at=(L * .2, 0, L * .27))), join=.001)
    else: k = k.meld(solid.box((L * .20, L * .07, L * .06), at=(L * .12, 0, L * .18)), join=.001).meld(solid.box((L * .20, L * .07, L * .06), at=(L * .12, 0, L * .30)), join=.001).meld(solid.box((L * .20, L * .07, L * .06), at=(L * .12, 0, L * .42)), join=.001)
    return k.strokes((.0015, .0022), (-.0007, -.0003), 0, n=900, seed=seed)
keys = [key(i, .050) for i in range(3)]
body = solid.ball((.104, .114, .099), at=(0, 0, .20), seg=48)
where = tex.min(tex.axis("y").step(-.086, -.060), tex.axis("y").step(.108, .092))
s = solid.scatter(keys, on=body, density=3600, gap=.026, by=where, turn=360, lean=10, scale=(.75, 1.15), sink=.001, seed=4)
a.add(s, "Coral")
a.texture({"Fish": [tex.layer(color=tex.ramp(n("fbm", .06, rough=.6) * .6 + tex.axis("z").step(.12, .28) * .5, ["#efe2b8", "#d9b45a", "#7a5a26"]), rough=.28), tex.layer(color="#3a2a16", mask=n("spots", .022, share=.5).step(.42, .55) * tex.axis("z").step(.20, .25)),
       tex.layer(color="#d98f7a", mask=tex.mark("lip"), rough=.2), tex.layer(color="#3a1212", mask=tex.mark("mouth")), tex.layer(color="#3f9a8a", rough=.04, mask=tex.mark("eye")),
       tex.layer(color="#060608", rough=.02, mask=tex.mark("eye") * tex.max(tex.stamp((.098, -.090, .244), .017, "disc", dir=(-.8, .6, 0)), tex.stamp((-.098, -.090, .244), .017, "disc", dir=(.8, .6, 0))))],
   "Coral": [tex.layer(color=tex.ramp(tex.part() * .7 + n("fbm", .02) * .3, ["#b53a2e", "#e06a4a", "#f2a58a"]), rough=.6), tex.layer(color="#fbe6d8", mask=tex.proud(.004) * .6)]}, size=4096).done()
render("pic", of="SM_KeyPuffer", light="product", size=[1000, 850], floor={"color": "#4d6470", "z": 0}, camera={"turn": -34, "tilt": 8})

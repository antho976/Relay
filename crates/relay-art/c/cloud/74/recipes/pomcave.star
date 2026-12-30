# 20. A cave that is the inside of a pomegranate: a split shell four metres high, walls of juicy seeds, pale membranes, a path in.
n = tex.noise
rng = Rng("pom")
outer = solid.ball((2.4, 2.4, 2.1), at=(0, 0, 1.7), seg=72)
inner = solid.ball((2.12, 2.12, 1.84), at=(0, 0, 1.7), seg=72)
mouth = solid.clay(fine=.03).limb([(0, -3.2, 1.3, 1.25, 1.3), (0, -1.6, 1.4, 1.0, 1.25), (0, -.6, 1.6, .6, .8)], up=(0, 0, 1)).limb([(-.4, -2.6, 2.6, .5), (-.2, -1.6, 3.6, .25)], join=.3)
mouth = mouth.rough(.10, .5, seed=3)
shell = outer.cut(inner).cut(mouth)
crown = []
for i in range(7):
    q = i * 360 / 7.0
    crown.append(solid.clay(fine=.02).limb([(.30, 0, 3.7, .17, .07), (.42, 0, 4.05, .15, .05), (.62, 0, 4.35, .03, .02)], up=(1, 0, 0)).move(rot=(0, 0, q)))
a = Asset("SM_PomegranateCave")
a.add(shell.weather("clay", age=.35, seed=4), "Rind", inside="Pith")
for c in crown: a.add(c, "Rind")
a.add(solid.ball((2.0, 2.0, .7), at=(0, 0, .15), seg=48).keep(solid.box((6, 6, 2), at=(0, 0, 1.25 - .55))).rough(.03, .3), "Pith")
walls = []
for q in (28, 88, 152, 210, 330):
    w = solid.clay(fine=.03).flap([(0, 0, 3.45), (1.3, .1, 3.1), (2.1, 0, 1.9), (1.95, .1, .9), (1.55, 0, .3), (1.25, .1, .9), (1.0, -.05, 1.7), (.55, .05, 2.6)], .05)
    walls.append(w.move(rot=(0, 0, q)))
for w in walls: a.add(w, "Membrane")
seed = solid.lathe([(0, -.15), (.055, -.12), (.10, -.03), (.115, .05), (.085, .12), (0, .145)], seg=10)
core = solid.ball((.035, .035, .08), seg=6)
wallface = inner.cut(mouth.move(at=(0, 0, 0))).cut(solid.box((6, 6, 1.6), at=(0, 0, -.2)))
gs = seed.scatter(wallface.mirror("x") if False else wallface, density=26, gap=.19, seed=5, turn=360, lean=18, scale=(.8, 1.25), sink=.0)
a.add(gs, "Aril")
fl = seed.scatter(solid.box((3.2, 3.2, .1), at=(0, -.2, .74)), density=4, gap=.2, seed=9, lean=80, align=0, slope=(0, 30), scale=(.8, 1.1))
a.add(fl, "Aril")
a.texture({"Rind": [tex.layer(color=tex.ramp(n("fbm", .9, rough=.65, warp=.4) * .7 + n("fbm", .05, rough=.7, seed=2) * .4 - .05, ["#5d1a18", "#9a2f25", "#c56a3a"]), rough=.5, height=n("fbm", .03) * .002),
     tex.layer(color="#6a4a2a", rough=.8, mask=n("spots", .05, share=.3).step(.5, .7))],
   "Pith": tex.layer(color=tex.ramp(n("fbm", .3, rough=.7), ["#c9a46a", "#ead9a8", "#f0e6c8"]), rough=.7, height=n("fbm", .05, rough=.7) * .006),
   "Membrane": tex.layer(color=tex.ramp(n("veins", .3, warp=.4), ["#e8d9a6", "#c98f62"]), rough=.45),
   "Aril": tex.layer(color=tex.ramp(tex.part() * .5 + n("fbm", .1) * .5, ["#5f0613", "#a50f24", "#d8354a"]), rough=.08)}, size=4096)
a.done(collide="mesh")
material("Aril", soft=.05, coat=1, coat_rough=.04)
material("Membrane", soft=.03)
render("pic", of=["SM_PomegranateCave", {"of": "SM_PomegranateCave", "at": (0, 0, -900), "seen": False}] if False else "SM_PomegranateCave", light="product", size=[1000, 850], floor="#6d675f", camera={"turn": 14, "tilt": 6},
       lights=[{"area": (-5, -7, 7), "to": (0, 0, 1.5), "size": 3, "power": 1500}, {"ball": (0, .3, 2.6), "r": .1, "power": 160, "color": "#ffd2a0"}, {"area": (6, -4, 4), "to": (0, 0, 2), "size": 4, "power": 500}])

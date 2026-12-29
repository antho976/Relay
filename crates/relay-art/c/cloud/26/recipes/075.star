# 75. An ore vein with crystals sticking out of the rock
a = Asset("SM_OreVein")
rk = world.rock((1.6, 1.0, 1.1), "crag", seed=3)
a.add(rk, "Rock")
s = rk
r = Rng("o")
for i in range(5):
    p = s.on((r.uniform(-.5, .5), -.8, r.uniform(.3, .8)), way=(0, 1, 0))
    a.add(world.plant("crystal", height=r.uniform(.16, .34), width=.16, seed=i), at=p.at, rot=(r.uniform(50, 80), r.uniform(-25, 25), 0))
v = tex.noise("veins", size=.35, warp=.4)
a.texture({"Rock": tex.like("granite", dirt=.5).add(tex.layer(color="#c99a3a", metal=1, rough=.35, mask=v.step(.8, .92)))}, size=2048).done()
material("Crystal", like="gem", color="#3ab0ff", glow="#1a70ff", power=.6)
render("r", of="SM_OreVein", light="crypt", background="#15161a", floor="#2c2824", size=[1000, 800], camera={"turn": -15, "tilt": 10})

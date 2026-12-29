# 40. A swarm of bats
a = Asset("SM_Bat")
b = solid.clay(fine=.002).ball((0, 0, 0), (.018, .016, .032)).ball((0, -.006, .036), .014, join=.006).limb([(.008, 0, .045, .005), (.013, 0, .062, .001)], join=.002, both=True)
a.add(b, "Fur")
WING = [(.008, .024), (.05, .06), (.09, .066), (.20, .03), (.165, .012), (.14, -.035), (.115, -.008), (.085, -.05), (.06, -.012), (.03, -.03), (.008, -.02)]
for k in [1, -1]:
    a.add(solid.sheet([(x * k, z) for (x, z) in WING][::k], [], .0015).move(rot=(90, 0, 0)).move(rot=(0, 0, 12 * k)), "Wing")
    a.add(solid.sweep("round", [(.008 * k, 0, .024), (.05 * k, 0, .061), (.09 * k, .008, .067), (.20 * k, .03, .03)], size=.0025), "Fur")
a.texture({"Fur": tex.like("suede", color="#2a2018"), "Wing": tex.like("leather", color="#3a2622")}, size=1024).done(tris=3000)
r = Rng("bats")
for i in range(60):
    put(a, (r.uniform(-3, 3), r.uniform(-1, 4), r.uniform(1, 4)), yaw=r.uniform(-60, 60))
render("r", light="moon", background="#7d88a8", size=[1000, 700], camera={"from": (0, -4, 1), "to": (0, 1, 2.6)})

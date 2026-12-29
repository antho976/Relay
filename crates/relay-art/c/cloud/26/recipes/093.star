# 93. An army's tent camp: campfire, weapon racks, a palisade
t = Asset("SM_Tent"); t.add(world.prop("tent", size=2.6)); t.texture({"Canvas": tex.like("canvas", color="#b8a884", dirt=.5), "Rope": tex.like("rope"), "Wood": tex.like("oak")}, size=2048).done()
p1 = Asset("SM_Palisade")
r = Rng("p")
for i in range(18):
    h = r.uniform(2.5, 2.9)
    p1.add(solid.cyl(.11, h, at=(0, 0, h / 2), seg=16).add(solid.cyl(.11, .35, r2=.01, at=(0, 0, h + .175), seg=16)), "Log", at=(.225 * i, r.uniform(-.03, .03), 0), rot=(r.uniform(-2, 2), r.uniform(-2, 2), 0))
p1.texture({"Log": tex.like("bark", kind="pine")}, size=2048).done(collide="box")
k = Asset("SM_Rack")
k.add(solid.box((.07, .07, 1.3), at=(-.8, 0, .65), bev=.004).mirror("x").add(solid.box((1.7, .06, .06), at=(0, 0, 1.15), bev=.004)).add(solid.box((1.7, .06, .06), at=(0, 0, .35), bev=.004)), "Oak")
sp = forge.spear("leaf")
for i in range(5):
    k.add(sp, at=(-.6 + .3 * i, -.08, .95), rot=(-6, 0, 0))
k.texture({"Oak": tex.like("oak")} | forge.paint(sp), size=2048).done()
fr = Asset("SM_Campfire")
for i in range(6):
    fr.add(solid.cyl(.05, .7, seg=16).rough(.006, .05), "Log", at=(.12 * cos(i * 1.05), .12 * sin(i * 1.05), .22), rot=(0, 50, i * 60))
fr.add(solid.ball((.11, .09, .08), seg=16).rough(.015, .08).around(11, r=.5), "Rock", at=(0, 0, .04))
fr.texture({"Log": tex.like("bark"), "Rock": tex.like("granite")}, size=1024).done()
render("r", of=["SM_Campfire", {"of": "SM_Tent", "at": (-2.6, 2.2, 0), "yaw": -25}, {"of": "SM_Tent", "at": (1.6, 3.2, 0), "yaw": 15}, {"of": "SM_Rack", "at": (2.8, .6, 0), "yaw": -30}] + [{"of": "SM_Palisade", "at": (-8 + 4.05 * i, 6.5, 0)} for i in range(4)], effects={"kind": "flame", "like": "campfire", "at": "SM_Campfire"}, sky="dusk", floor="#4a4a35", size=[1200, 700], camera={"from": [-1, -6, 1.8], "to": [0, 2, 1.2], "lens": 26})

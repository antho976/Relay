# 68. Barrels, crates and sacks that break into pieces when hit
for (k, n) in [("barrel", 14), ("crate", 12), ("sack", 6)]:
    a = Asset("SM_" + k.capitalize())
    a.add(world.prop(k))
    a.texture({"barrel": {"Wood": tex.like("oak", wear=.5), "Iron": tex.like("iron", rust=.4), "Fracture": tex.like("pine")}, "crate": {"Wood": tex.like("pine"), "Iron": tex.like("iron", rust=.4), "Fracture": tex.like("pine")}, "sack": {"Sack": tex.like("canvas", color="#9a8258"), "Rope": tex.like("rope"), "Fracture": tex.like("canvas", color="#7a6540")}}[k], size=1024)
    a.done(shatter=shatter(n))
s = physics.sim("Smash")
s.add("SM_Barrel", at=(-1, 0, 1.6), rot=(25, 10, 0), breaks=3)
s.add("SM_Crate", at=(0, 0, 1.8), rot=(20, 30, 0), breaks=3)
s.add("SM_Sack", at=(1, 0, 1.2), breaks=3)
render("r", of=["SM_Barrel", {"of": "SM_Crate", "at": (1, 0, 0)}, {"of": "SM_Sack", "at": (2, 0, 0)}], light="soft", background="#2a2622", floor="#3a3630", size=[1000, 600])
render("smash", of={"of": "Smash", "clip": "Smash", "time": 1.2}, mats={"Fracture": {"color": "#b08a5a", "rough": .8, "metal": 0}}, light="soft", background="#2a2622", floor="#3a3630", size=[1000, 600])

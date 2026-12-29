# A hooded thief climbing a wall.
f = Figure("SK_Thief")
f.human(height=1.74, masc=.75, muscle=.6, weight=.35, age=27, seed=9, face="gaunt, narrow, hooked nose, high cheekbones")
f.hair("buzz", "black")
f.twist(fingers=True)
f.shoes("turnshoe", "Shoe", high=.5)
f.gloves("fingerless", "Glove")
f.add(cloth.wear("trousers", on=f, fabric="wool", fit="regular", plain=True), "Hose")
f.wear("Shirt", ["upperarm", "lowerarm", "clavicle"], out=.007, folds=2, fabric="linen")
f.wear("Jerkin", ["spine", "clavicle", "neck"], out=.016, folds=1, fabric="leather", seams=f.seams("princess", "side"))
f.strap("waist", "Strap", w=.035, turn=0)
f.add(cloth.wear("cowl", on=f, fabric="wool", hood="up", sleeve=.12, ease=.04), "Hood")
f.add(forge.pouch(.10, .10), at="pelvis@-60")
f.add(forge.scabbard(forge.sword("dagger"), hang="frog"), at="pelvis@110")
f.texture(tex.body(f, skin="#c2906e", stubble=.5) | {
    "Shoe": tex.like("leather", color="#33261c", wear=.6), "Glove": tex.like("leather", color="#3c2c20", wear=.6),
    "Hose": tex.like("wool", color="#2f3230", dirt=.4), 
    "Shirt": tex.like("linen", color="#6d6a5a", dirt=.4),
    "Jerkin": tex.like("leather", color="#4a3524", wear=.5, dirt=.4), "Strap": tex.like("leather", color="#2c1d13", wear=.5),
    "Metal": tex.like("brass", wear=.6),
    "Hood": tex.like("wool", color="#3a4238", dirt=.4),
}, size=2048)
f.eyes()
f.done()
f.clip("Climb", loop=True).climb("cliff")
w = Asset("SM_Wall")
w.add(world.wall("rubble", length=3.2, height=3.4, age=.6, seed=4))
w.texture({"Stone": tex.like("limestone", moss=.3, dirt=.4), "Mortar": tex.like("plaster", dirt=.5)}, size=2048)
w.done()
render("thief", of=[{"of": "SK_Thief", "clip": "Climb", "time": .6, "scene": False}, {"of": "SM_Wall", "at": (-1.7, -.61, -.6)}], light="soft", floor="#4b4f52", background="#2c3338", size=[800, 1200],
       camera=[{"name": "whole", "from": (1.9, 3.0, 1.9), "to": (0, -.2, 1.05), "lens": 50}, {"name": "side", "from": (3.4, .3, 1.3), "to": (0, -.2, 1.05), "lens": 50}, {"name": "face", "from": (1.0, -.05, 1.75), "to": (0.02, -.25, 1.62), "lens": 60}])

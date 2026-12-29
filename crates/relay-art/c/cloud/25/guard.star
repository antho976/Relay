# An armoured guard at rest: halberd grounded in his right hand, visor up, weight on one leg.
f = Figure("SK_Guard")
f.human(height=1.83, masc=1, muscle=.65, weight=.6, age=44, seed=12, face="broad, square jaw, heavy brow, broken nose, tired")
f.hair("short", "brown", beard=.5)
f.twist(fingers=True)
f.wear("Mail", ["spine", "pelvis", "clavicle", "upperarm", "lowerarm", "neck", "thigh", "calf"], out=.004)
f.armor("full", "Plate", trim="Brass", without=["helm", "tasset"])
f.helmet("sallet", "Plate", trim="Brass", open=60)
f.strap("waist", "Strap", w=.04)
f.add(cloth.tabard(.72, on=f, w=.36, top="chest", fabric="felt"), "Tabard", swing=.3, hide=False)
pole = forge.halberd("halberd", dress="fine", long=2.05)
f.socket("pole", "root", at=(-.42, -.20, .57), rot=(0, 0, -90))
f.add(pole, at="pole")
f.grip("hand_r", "pole", at=(0, 0, .62))
f.hand("hand_l", "relaxed")
f.texture(tex.body(f, skin="#c08a68", stubble=.5) | forge.paint(pole, wear=.5) | {
    "Mail": tex.like("mail"), "Strap": tex.like("leather", color="#3b2618"), "Brass": tex.like("brass", wear=.5),
    "Plate": tex.like("steel", kind="plate", wear=.4, dirt=.1, age=.1),
    "Tabard": tex.like("wool", color="#6e1f1c", dirt=.35, wear=.4).add(tex.layer(color="#c9a552", mask=tex.stamp((0, -.22, 1.05), .09, "cross"))),
}, size=2048)
f.eyes()
f.done()
f.clip("Rest", loop=True).idle(6, stance="relaxed")
render("guard", of={"of": "SK_Guard", "clip": "Rest"}, light="soft", floor="#4b4a47", background="#2f2e2c", size=[800, 1200],
       camera=[{"name": "whole", "turn": -25, "tilt": 4}, {"name": "face", "on": "head", "near": .2, "turn": -25}, {"name": "back", "turn": 160, "tilt": 6}])

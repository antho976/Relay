# A tired old fisherman: roll-neck jersey, oilskin apron, turned-down boots, knit cap, a coil of rope and a lamp.
f = Figure("SK_Fisher")
f.human(height=1.72, masc=.95, muscle=.45, weight=.6, age=72, seed=3,
        face="old, gaunt, big nose, hooded eyes, deep-set eyes, thin lips")
f.skin(["spots", "veins", "blotches"], much=.4)
f.hat("beanie", "Cap", tall=.13)
f.hair("short", "silver", beard=.8, frizz=.4, length=.03)
f.twist(fingers=True)
f.shoes("riding", "Rubber", high=.8, loose=.012, cuff=.07, heel=.02, tuck=True)
f.add(cloth.wear("shirt", on=f, fabric="knit", fit="regular", plain=True, sleeve="long", neck=.55), "Jersey", hide=False)
f.add(cloth.wear("trousers", on=f, fabric="canvas", fit="regular", loops=False), "Canvas")
ap = cloth.wear("apron", on=f, fabric="wool", leg=.75)
f.add(ap, "Oilskin", hide=False)
coil = solid.rope(path.helix(.115, .05, 6), r=.0085).move(rot=(0, 90, 0), at=(-.025, 0, -.115))
f.socket("grip_l", "hand_l")
f.add(coil, "Rope", at="grip_l")
# the lamp hangs from its bail, the bail's middle at the origin
f.socket("grip_r", "hand_r")
iron = solid.tube(path.arc(.062, 0, 180), .0028, seg=10).move(rot=(90, 0, 0), at=(0, 0, -.062))
iron = iron.add(solid.lathe([(0, 0), (.055, 0), (.058, .012), (.05, .035), (.03, .042), (0, .042)], at=(0, 0, -.27)))
iron = iron.add(solid.lathe([(0, .07), (.022, .066), (.03, .045), (.048, .035), (.05, .02), (.036, .006), (0, 0)], at=(0, 0, -.12)))
iron = iron.add(solid.cyl(.0025, .13, at=(.047, 0, -.175), seg=10).around(4))
iron = iron.add(solid.tube(path.circle(.047), .0025, closed=True, at=(0, 0, -.175), seg=8))
f.add(iron, "Iron", at="grip_r", swing=True, bones=1)
f.add(solid.lathe([(.024, 0), (.036, .03), (.036, .06), (.022, .11)], at=(0, 0, -.228), seg=32).thicken(.002), "Glass", at="grip_r", swing=True, bones=1)
f.grip("hand_r")
f.grip("hand_l")
f.texture(tex.body(f, skin="#b9805f", eyes="#6f8fa0", stubble=.3) | {
    "Rubber": tex.like("rubber", color="#2b2f2a", wear=.5, dirt=.5),
    "Oilskin": tex.like("cloth", color="#b5862f", weave="canvas", wear=.6, dirt=.5),
    "Canvas": tex.like("cloth", color="#4a4438", weave="canvas", wear=.5, dirt=.5),
    "Jersey": tex.like("knit", color="#26384c", wear=.4, dirt=.3),
    "Cap": tex.like("knit", color="#7a2d24", wear=.4, dirt=.3),
    "Rope": tex.like("rope", dirt=.5),
    "Iron": tex.like("iron", rust=.4, wear=.4),
}, size=2048)
material("Glass", like="glass")
f.eyes()
f.done()
f.clip("Idle", loop=True).idle(5, style="tired")
render("fisher", of={"of": "SK_Fisher", "clip": "Idle"}, light="soft", floor="#4b4f52", background="#2c3338", size=[800, 1200],
       camera=[{"name": "whole", "turn": -25, "tilt": 4}, {"name": "face", "on": "head", "near": .17, "turn": -25}, {"name": "back", "turn": 160, "tilt": 6}])

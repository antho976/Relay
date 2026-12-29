# A girl in a raincoat: hood up, buttoned, wet, red rubber boots.
f = Figure("SK_Girl")
f.human("child", height=1.28, masc=.1, age=6, seed=5, face="soft, slightly round, slightly snub nose")
f.twist(fingers=True)
f.shoes("riding", "Boot", high=.7, loose=.012, heel=.012, straps=0)
f.add(cloth.wear("trousers", on=f, fabric="denim", fit="slim"), "Denim")
f.add(cloth.wear("shirt", on=f, fabric="knit", plain=True, neck=.5, sleeve=.75), "Jumper")
c = cloth.wear("coat", on=f, fabric="canvas", leg=.35, hood="up", pockets=["hip"], flaps=True, lapels=False, collar=False, open=0, fit="loose", stiff=1.3)
f.add(c, "Raincoat", hide=False)
f.hair("bob", "chestnut", fringe=.7, cut="ear", thick=.7, high=.004, wisps=0)
for p in ["spine_05:.4@0", "spine_04:.2@0", "spine_02:.6@0", "spine_01:.2@0"]:
    f.add(solid.cyl(.011, .004).bevel(.0012), "Horn", at=p, sink=-.003)
f.texture(tex.body(f, skin="#e0ac8b", eyes="#6a4a2c", freckles=.25, blush=.5) | {
    "Boot": tex.like("rubber", color="#a3241d", wear=.2, damp=.5),
    "Denim": tex.like("denim", color="#33466b", wear=.3),
    "Jumper": tex.like("knit", color="#d8d0bd"),
    "Raincoat": tex.like("rubber", color="#e2b21c", wear=.05, dirt=0, age=0, rough=.3),
    "Horn": tex.like("plastic", color="#2a2320"),
}, size=2048)
f.eyes()
f.done()
f.clip("Idle", loop=True).idle(5, style="happy")
f.clip("Smile", loop=True).idle(5, style="happy").express("smile", start=0, end=5, much=.5)
render("girl", of={"of": "SK_Girl", "clip": "Smile", "time": 2}, light="soft", floor="#59636b", background="#7f8d97", size=[800, 1200],
       camera=[{"name": "whole", "turn": -25, "tilt": 4}, {"name": "face", "on": "head", "near": .17, "turn": -25}, {"name": "back", "turn": 160, "tilt": 6}])

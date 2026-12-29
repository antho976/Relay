# 73. A signpost with arms to villages, names written on it
a = Asset("SM_Signpost")
a.add(solid.cyl(.065, 2.6, r2=.05, at=(0, 0, 1.3), seg=24).weather("wood", grain="z"), "Post")
r = Rng("s")
for i, (n, yaw, d) in enumerate([("OAKFORD", 10, 1), ("GRIMHOLD  3 mi", -35, -1), ("THE OLD MILL", 40, 1)]):
    L = .95
    b = solid.sheet([(0, -.075), (L, -.075), (L + .10, 0), (L, .075), (0, .075)], [], .028, rot=(90, 0, 0), at=(0, .014, 0)).weather("wood", grain="x", age=.5)
    t = solid.text(n, size=.068, t=.02, align="left").move(rot=(90, 0, 0), at=(.09, -.008, -.03))
    if d < 0:
        b = solid.sheet([(0, -.075), (-L, -.075), (-L - .10, 0), (-L, .075), (0, .075)], [], .028, rot=(90, 0, 0), at=(0, .014, 0)).weather("wood", grain="x", age=.5)
        t = t.move(at=(-L - .03, 0, 0))
    a.add(b.cut(t), "Board", at=(0, -.075, 2.3 - .24 * i), rot=(0, r.uniform(-4, 4), yaw * .3), inside="Cut")
a.texture({"Post": tex.like("oak", age=.8, moss=.3), "Board": tex.like("wood", kind="weathered"), "Cut": tex.layer(color="#1c140e", rough=.9)}, size=2048).done()
render("r", of="SM_Signpost", light="day", background="#55606a", floor="#4a5a3a", size=[1000, 1000])

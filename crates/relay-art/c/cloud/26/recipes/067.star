# 67. A set of keys: iron, silver, gold, skeleton key
def key(n, bow, bits, mat):
    a = Asset("SM_Key_" + n)
    s = solid.cyl(.0032, .07, at=(0, 0, .035), seg=32).join(solid.lathe([(.003, 0), (.0055, .002), (.0055, .005), (.003, .007), (.003, 0)], seg=32, at=(0, 0, .055)))
    b = solid.sheet([(0, 0), (.017, 0), (.017, .018), (0, .018)], [], .0025, rot=(90, 0, 0), at=(0, .00125, .003))
    for (x, z, w, h) in bits:
        b = b.cut(solid.box((w, .01, h), at=(x, 0, z)))
    a.add(s.join(b).add(bow).bevel(.0004), mat)
    a.texture({mat: tex.like({"Iron": "iron", "Silver": "silver", "Gold": "gold", "Bone": "bone"}[mat], wear=.5, dirt=.4)}, size=1024).done()
key("Iron", solid.tube(path.circle(.013, n=48), .0024, closed=True, rot=(90, 0, 0), at=(0, 0, .084)), [(.012, .012, .012, .003)], "Iron")
key("Silver", solid.tube(path.circle(.0075, n=40), .002, closed=True, rot=(90, 0, 0), at=(0, 0, .086)).add(solid.tube(path.circle(.0075, n=40), .002, closed=True, rot=(90, 0, 0), at=(.009, 0, .076))).add(solid.tube(path.circle(.0075, n=40), .002, closed=True, rot=(90, 0, 0), at=(-.009, 0, .076))), [(.012, .007, .012, .002), (.012, .014, .012, .002)], "Silver")
key("Gold", solid.openwork(.034, .003, border=["line"], size=.02, line=.0014, rot=(90, 0, 0), at=(0, .0015, .087)), [(.008, .012, .003, .014)], "Gold")
key("Skeleton", solid.form("skull").fit(height=.024).move(at=(0, 0, .068)), [(.013, .012, .004, .01)], "Bone")
render("r", of=[{"of": "SM_Key_" + n, "at": (.05 * i, 0, 0)} for i, n in enumerate(["Iron", "Silver", "Gold", "Skeleton"])], light="studio", background="#2a2c32", size=[1000, 700])

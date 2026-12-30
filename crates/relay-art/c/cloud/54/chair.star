# one block: legs drawn down, a back drawn up, slats between, a cushion set in, rounded where it is touched
W, D, T = .46, .44, .05
e = solid.box((W, D, T), at=(0, 0, .45)).edit()
e = e.slice([-W/2 + .05, W/2 - .05], way="x").slice([-D/2 + .05, D/2 - .05], way="y")
e = e.extrude("bottom", by=.425, size=.62, each=True, n=3, name="leg", near=[(x, y, .425) for x in (-.2, .2) for y in (-.19, .19)])
e = e.extrude("top", by=.42, n=5, near=[(x, .19, .475) for x in (-.2, .2)], each=True, way=(0, .18, 1), size=.75, name="post")
for z in (.66, .82):
    e = e.pick("post.side", "l", near=(-.17, .24, z), facing="x").pick("post.side", "r", near=(.17, .24, z), facing="-x").bridge("l", "r", seg=6, name="slat")
e = e.inset("top", .03, near=(0, 0, .475), name="pad").bevel("sharp", .005, seg=2, but=["pad.rim", "pad.ring"])
e = e.extrude("pad", by=.02, size=.96, n=1, name="cushion").inside(["cushion", "cushion.side"])
a = Asset("SM_Seat")
a.add(e, "Oak", inside="Leather")
a.texture(size=1024, mats={"Oak": "oak", "Leather": "leather"})
a.done()

# 19. A mermaid: a body without its legs, a tail of its own bones melted to the hips (2)
f = Figure("SK_Mermaid")
f.human(height=1.7, masc=.05, muscle=.45, age=24, without="legs")
f.hair("long", "red")
P = path.even([(0, .01, .86), (0, .035, .68), (0, .065, .48), (0, .07, .30), (0, .04, .15), (0, -.02, .05)], n=11)
R = [.135, .136, .130, .120, .106, .090, .074, .060, .048, .038, .028]
for i in range(11):
    f.bone("tail_%d" % (i + 1), "tail_%d" % i if i else "pelvis", at=P[i])
for i in range(10):
    f.cap("tail_%d" % (i + 1), "tail_%d" % (i + 2), R[i], R[i + 1], melt=.05)
f.wear("Scale", ["pelvis"] + ["tail_%d" % (i + 1) for i in range(11)], out=.004, soft=2)
fin = solid.sheet([(0, .05), (.10, .03), (.26, -.12), (.38, -.30), (.22, -.24), (.07, -.16), (0, -.12), (-.07, -.16), (-.22, -.24), (-.38, -.30), (-.26, -.12), (-.10, .03)], [], .008).bevel(.003)
f.add(fin, "Scale", at=(0, -.02, .10), rot=(35, 0, 0), bone="tail_11")
f.texture(tex.body(f) | {"Scale": tex.like("leather", color="#1f7a74", rough=.25).add(tex.layer(height=tex.noise("cells", size=.02) * .002))}, size=2048)
f.done()
c = f.clip("Swim", 2, loop=True)
for i in range(10):
    c.keys("tail_%d" % (i + 1), [(0, (4, 0, 0)), (1, (-4, 0, 0)), (2, (4, 0, 0))])
c.overlap(bones=["tail_%d" % (i + 1) for i in range(10)])
render("r", of={"of": "SK_Mermaid", "clip": "Swim", "time": .2}, light="soft", background="#12323a", size=[700, 1000])

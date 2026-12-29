# 22. A fairy with see-through wings, the size of a hand
f = Figure("SK_Fairy")
f.human("elf", height=1.62, masc=.05, muscle=.3, age=20)
f.hair("bun", "ginger")
f.add(cloth.wear("dress", on=f, fabric="silk", leg=.3), "Petal")
W = path.spline([(0, .02, .02), (.18, .10, .30), (.52, .18, .48), (.62, .18, .30), (.38, .14, .02), (.10, .06, -.02)], closed=True)
L = path.spline([(0, .02, -.02), (.22, .08, -.06), (.42, .14, -.30), (.34, .14, -.48), (.14, .08, -.26)], closed=True)
for k in [1, -1]:
    for o in [W, L]:
        f.add(solid.sheet([(k * p[0], p[2]) for p in o], [], .004, rot=(90, 0, 0)).move(rot=(0, 0, k * 20)), "Wing", at="spine_05+0,.07,.02", bone="spine_05")
material("Wing", like="veil", color="#bfe8d8", sheer=.75)
f.texture(tex.body(f) | {"Petal": tex.like("silk", color="#d777a0")}, size=2048)
f.done()
render("r", of={"of": "SK_Fairy", "scale": .1}, light="soft", background="#1f3326", size=[700, 900])

# 49. A spell book whose pages turn
f = Figure("SK_SpellBook")
f.bone("root"); f.bone("cover_l", "root", at=(-.012, 0, .01)); f.bone("cover_r", "root", at=(.012, 0, .01))
W, H = .17, .24
def cover(k):
    return solid.box((W + .008, H + .012, .005), at=(k * (W / 2 + .014), 0, .0025), bev=.0015)
f.add(cover(-1), "Leather", bone="cover_l"); f.add(cover(1), "Leather", bone="cover_r")
f.add(solid.box((.03, H + .012, .005), at=(0, 0, .0025), bev=.0015), "Leather", bone="root")
def block(k):
    return solid.surface(lambda u, v: (k * (.002 + W * u), H * (v - .5), .006 + .020 * pow(sin(pi * pow(u, .45)), .8) * (1 - .35 * u) + .004), nu=30, nv=2).thicken(-.016 if k > 0 else .016)
f.add(solid.box((W, H, .018), at=(-W / 2 - .003, 0, .014), bev=.002), "Paper", bone="cover_l")
f.add(solid.box((W, H, .018), at=(W / 2 + .003, 0, .014), bev=.002), "Paper", bone="cover_r")
N = 6
for i in range(N):
    f.bone("page_%d" % (i + 1), "root" if i == 0 else "page_%d" % i, at=(.001 + W / N * i, 0, .0245))
for i in range(N):
    f.add(solid.box((W / N + .0002, H - .004, .0004), at=(.001 + W / N * (i + .5), 0, .0248)), "Page", bone="page_%d" % (i + 1))
ink = tex.layer(color="#2a1a10", mask=tex.noise("scratches", size=.004).step(.6, .8) * tex.axis("y").wave(.012).step(.4, .7))
paper = tex.like("paper", color="#dcc99a", age=.7)
f.texture({"Leather": tex.like("leather", color="#3a1520", wear=.5).add(tex.engrave(family="star", how="raised", metal="gold")), "Paper": paper, "Page": paper.add(ink)}, size=2048)
f.done()
c = f.clip("Turn", 1.2)
for i in range(N):
    b = "page_%d" % (i + 1)
    if i == 0:
        c.keys(b, [(0, (0, -2, 0)), (.3, (0, -40, 0)), (.6, (0, -90, 0)), (.9, (0, -140, 0)), (1.2, (0, -178, 0))])
    else:
        c.keys(b, [(0, (0, 0, 0)), (.35, (0, 9, 0)), (.8, (0, 6, 0)), (1.2, (0, 0, 0))])
render("r", of={"of": "SK_SpellBook", "clip": "Turn", "time": .5}, light="soft", background="#2a2622", floor="#4a3a2a", size=[1000, 800], camera={"turn": -20, "tilt": 35})

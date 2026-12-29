# 59. A treasure map on old paper, rolled and unrolled
W, H = .46, .32
def sheet(roll):
    return solid.surface(lambda u, v: ((u - .5) * W, (v - .5) * H, .004 * sin(5 * u) * sin(4 * v) + .002), nu=60, nv=40).thicken(.0006)
n = tex.noise
P = tex.like("paper", color="#cfae74", age=.9, dirt=.6)
ink = "#3a2412"
def route(pts):
    return path.spline(pts, 40)
coast = route([(-.17, -.05, .006), (-.13, .06, .006), (-.05, .10, .006), (.03, .07, .006), (.11, .10, .006), (.17, .03, .006), (.13, -.07, .006), (.04, -.10, .006), (-.06, -.08, .006), (-.13, -.10, .006), (-.17, -.05, .006)])
way = route([(-.12, -.04, .006), (-.06, .02, .006), (.0, .01, .006), (.05, -.04, .006), (.10, .02, .006)])
def X(x, y, s):
    return tex.stamp((x, y, .003), s, "cross", up=(1, 1, .006), dir=(0, 0, -1))
m = Asset("SM_MapOpen")
m.add(sheet(0), "Map")
m.texture({"Map": P.add(tex.layer(color=ink, mask=tex.line(coast).step(.0016, .0008)), tex.layer(color="#8a2a18", mask=tex.line(way).step(.002, .001) * tex.line(way, "along").wave(.016).step(.4, .6)), tex.layer(color="#a01a10", mask=X(.10, .02, .022)),
   tex.layer(color=ink, mask=tex.stamp((-.17, .11, .003), .05, "star", dir=(0, 0, -1))))}, size=2048).done()
r = Asset("SM_MapRolled")
roll = solid.surface(lambda u, v: ((v - .5) * H, (.011 + .010 * u) * cos(2 * pi * 3 * u), (.011 + .010 * u) * sin(2 * pi * 3 * u)), nu=160, nv=6).thicken(.0006)
r.add(roll, "Map")
r.add(solid.rope(path.helix(.0225, .012, 2.5), .0014).move(at=(-.006, 0, .006), rot=(0, 90, .006)), "Cord")
r.texture({"Map": P, "Cord": tex.like("silk", color="#8a1a1a")}, size=1024).done()
render("r", of=["SM_MapOpen", {"of": "SM_MapRolled", "at": (0, -.24, .022)}], light="soft", background="#2a2622", floor="#4a3a2a", size=[1000, 900], camera={"turn": -10, "tilt": 55})

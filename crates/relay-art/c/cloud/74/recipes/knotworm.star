# 28. A worm that knits itself into a knot.
n = tex.noise
rows = []
# knitted row: stocking stitch as one curve, three rows, then the head rises
def loop(i, row):
    t = i / 8.0
    u = 2 * pi * t
    return (.055 * t + .018 * sin(2 * u), -.014 * cos(2 * u) , .062 * row - .040 * cos(u) + .04)
pts = []
W = 5
for row in range(4):
    seq = [loop(i, row) for i in range(0, W * 8 + 1)]
    if row % 2: seq = seq[::-1]
    pts += seq
    x = seq[-1][0]
    s = 1 if row % 2 == 0 else -1
    if row < 3: pts += [(x + s * .030, 0, .062 * row + .02), (x + s * .030, 0, .062 * row + .045)]
x, y, z = pts[-1]
pts += [(x - .03, -.02, z + .03), (x - .05, -.05, z + .075), (x - .04, -.10, z + .10), (x - .01, -.135, z + .085)]
line = path.even(path.spline(pts, 900), every=.0035)
N = len(line)
def rr_(t):
    s = t * N
    ring = .00055 * (1 if int(s) % 3 == 0 else 0)
    b = .0098
    if s < 25: b = .003 + .0068 * s / 25.0
    if N - s < 12: b = .0098 * sqrt(max(N - s, .6) / 12.0)
    if N - s > 26 and N - s < 40: b = b * 1.18
    return b - ring
body = solid.tube(line, rr_, seg=20)
a = Asset("SM_KnitWorm")
a.add(body, "Worm")
a.texture({"Worm": [tex.layer(color=tex.ramp(n("fbm", .05, rough=.6) * .6 + n("fbm", .006, rough=.7, seed=2) * .4, ["#7e3b36", "#b4635a", "#d8968a"]), rough=.18, height=n("fbm", .003) * .0001),
     tex.layer(color="#4a1f22", rough=.25, mask=tex.facing((0, 0, 1)).step(.2, .9) * .6)]}, size=2048).done()
material("Worm", soft=.004)
render("pic", of="SM_KnitWorm", light="product", size=[1000, 900], floor="#4b4138", camera={"turn": 22, "tilt": 22})

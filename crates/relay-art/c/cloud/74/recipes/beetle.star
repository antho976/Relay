# 17. A beetle with a cracked porcelain body, mended with gold.
n = tex.noise
def crk(seed): return n("cells", .05, seed=seed, warp=.25)
a = Asset("SM_KintsugiBeetle")
c = solid.clay(fine=.0008)
el = solid.clay(fine=.0008)
# wing cases
el = el.ball((0, .035, .035), (.038, .058, .030)).limb([(0, -.01, .03, .034, .024), (0, .06, .034, .036, .025), (0, .09, .022, .016, .010)], join=.02)
el = el.draw([(.0026, -.0022, [(0, -.018, .06), (0, .03, .068), (0, .085, .045)])], taper=.1, mark="line")
for i in range(4):
    x = .008 + i * .0075
    el = el.draw([(.0016, -.0011, [(x, -.012, .06), (x * 1.08, .04, .064), (x * .6, .086, .04)])], both=True, mark="line")
el = el.ball((0, -.036, .031), (.031, .020, .023), join=.002).ball((0, -.060, .026), (.018, .014, .013), join=.002)
gold = (crk(3)).step(.9, .97)
a.add(el, "China")
legs = solid.clay(fine=.0007)
for y0, y1, y2, x2 in [(-.032, -.060, -.085, .078), (.0, .004, .012, .095), (.030, .062, .100, .086)]:
    legs = legs.limb([(.018, y0, .022, .0045), (.050, y1 * .6 + y0 * .4, .040, .0038), (.066, y1, .036, .003), (x2, y2, .004, .0018), (x2 + .012, y2 * 1.08, .0015, .0012), (x2 + .018, y2 * 1.12, .003, .0007)], both=True, join=.002)
    legs = legs.ball((.052, y1 * .6 + y0 * .4, .040), .0046, both=True, join=.002).ball((.067, y1, .036), .0036, both=True, join=.002)
legs = legs.limb([(.006, -.070, .028, .002), (.016, -.088, .040, .0012), (.034, -.104, .044, .0009), (.040, -.112, .040, .0022)], both=True, join=.001)
legs = legs.limb([(.007, -.070, .022, .0034), (.012, -.084, .020, .0026), (.004, -.094, .020, .0008)], both=True, join=.001)
a.add(legs, "Gold")
a.add(solid.ball(.0045, at=(.0145, -.064, .029)), "Eye"); a.add(solid.ball(.0045, at=(-.0145, -.064, .029)), "Eye")
line = n("cracks", .045, seed=5, warp=.15)
flower = n("spots", .014, share=.35, seed=2)
a.texture({"China": [tex.layer(color="#e9e6dc", rough=.10), tex.layer(color=tex.ramp(n("fbm", .006), ["#1d3f86", "#3563b0"]), mask=flower.step(.4, .5)),
     tex.layer(color="#3a4a78", rough=.2, mask=tex.mark("line") * .8), tex.layer(color="#e6b64a", metal=.8, rough=.38, height=.0004, mask=line.step(.11, .05))],
  "Gold": tex.like("gold", wear=.3), "Eye": tex.layer(color="#0c0d12", rough=.05)}, size=2048).done()
render("pic", of="SM_KintsugiBeetle", light="product", size=[1000, 800], floor={"color": "#58524a", "z": 0}, camera={"turn": -38, "tilt": 32})

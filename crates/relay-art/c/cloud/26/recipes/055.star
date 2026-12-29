# 55. Health, mana, stamina potions: glass, liquid inside to be seen, glowing
def potion(name, prof, inner, col):
    a = Asset("SM_Potion_" + name)
    a.lathe(prof, "Glass", seg=96)
    a.lathe(inner, "Liquid_" + name, seg=96)
    z = prof[-1][1]
    a.add(solid.cyl(.0115, .024, r2=.0125, at=(0, 0, max([p[1] for p in prof]) + .002), seg=32).weather("wood"), "Cork")
    a.texture({"Cork": tex.like("cork")}, size=512)
    a.done(collide="hull")
    material("Liquid_" + name, like="gem", color=col, ior=1.33, glow=col, power=.5)
material("Glass", like="glass")
o = path.spline([(.001, 0), (.030, .001), (.042, .02), (.043, .045), (.030, .070), (.0145, .085), (.013, .105), (.017, .112)], 48, fair=True)
i = [(.0135, .108), (.0105, .104), (.0115, .086), (.027, .069), (.0400, .045), (.039, .021), (.028, .004), (.001, .004)]
l = [(.001, .0045), (.0278, .0045), (.0388, .0212), (.0397, .045), (.0335, .060), (.001, .060)]
for n, c in [("Health", "#d01424"), ("Mana", "#1a4ae0"), ("Stamina", "#38b02a")]:
    potion(n, list(o) + i, l, c)
render("r", of=["SM_Potion_Health", {"of": "SM_Potion_Mana", "at": (.11, 0, 0)}, {"of": "SM_Potion_Stamina", "at": (.22, 0, 0)}], light="product", background="#2a2c32", floor="#4a3a2a", size=[1000, 600], camera={"turn": 0, "tilt": 8})

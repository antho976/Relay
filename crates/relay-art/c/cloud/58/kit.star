k = world.pieces("Keep", "castle", pieces="used")
s = k.shape("Wall")
a = Asset("SM_Keep_Muddy")
a.add(s, "Stone")
a.texture({"Stone": tex.like("limestone").add(
    tex.layer(color="#4a4034", rough=.9, metal=0, mask=tex.cause("rain", scale=5) * .6),
    tex.layer(color="#4b3a29", rough=.95, metal=0, mask=tex.cause("splash", scale=5)),
    tex.paint(tex.strokes([[(1, -.4, 1.2), (2.4, -.4, 2.4)], [(2.4, -.4, 1.2), (1, -.4, 2.4)]], wide=[.12, .16, .1], lasts=.7), "#7a1f1a", wet=.2, thick=.0004))}, size=1024)
a.done(collide="boxes")
k.own("Muddy", a, like="Wall")
k.build(["##", "##"])

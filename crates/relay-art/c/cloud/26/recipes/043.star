# 43. The same sword in five rarities, from rusty to legendary
looks = [("Common", dict(guard="cross", pommel="disc"), dict(trim="iron", wear=.9, dirt=.9, age=1, leather="#4a3a2a")), ("Uncommon", dict(guard="cross", pommel="wheel"), dict(trim="steel", wear=.4, leather="#2f4a2a")),
         ("Rare", dict(guard="flared", pommel="wheel"), dict(trim="silver", wear=.2, leather="#20305f")), ("Epic", dict(guard="flared", pommel="lobed"), dict(trim="silver", engrave="star", wear=.1, leather="#4a1f5f")),
         ("Legendary", dict(guard="flared", pommel="lobed"), dict(trim="gold", engrave="sun", wear=0, dirt=0, leather="#7a1a1a"))]
for i, (n, k, t) in enumerate(looks):
    a = Asset("SM_Sword_" + n)
    s = forge.sword("arming", **k)
    a.add(s)
    p = forge.paint(s, **t)
    if n == "Common": p = p | {"Blade": tex.like("steel", rust=.9, wear=.9, dirt=.9)}
    a.texture(p, size=2048)
    a.done(lods=[.4])
render("r", of=[{"of": "SM_Sword_" + l[0], "at": (.26 * i, 0, 0)} for i, l in enumerate(looks)], light="soft", background="#8a8f96", size=[1100, 900])

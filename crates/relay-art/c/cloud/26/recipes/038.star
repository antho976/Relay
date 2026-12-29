# 38. A gargoyle that sits as a statue and wakes up
f = Figure("SK_Gargoyle")
f.human("goblin", height=1.5, muscle=.8, face="heavy brow, gaunt")
f.horn("temples", "horn", bend=80)
f.horn("hands", "claw"); f.horn("feet", "claw")
f.bone("wing_01_l", "spine_05", at="spine_05+.08,.10,.05"); f.bone("wing_02_l", "wing_01_l", at="spine_05+.55,.25,.45")
f.bone("wing_01_r", "spine_05", at="spine_05+-.08,.10,.05"); f.bone("wing_02_r", "wing_01_r", at="spine_05+-.55,.25,.45")
z = f.at("spine_05")[2]
def wing(k):
    c = solid.clay(fine=.008)
    rim = [(.08 * k, .10, z + .05), (.55 * k, .25, z + .45), (1.2 * k, .32, z + .2), (1.0 * k, .3, z - .1), (.95 * k, .3, z - .45), (.6 * k, .25, z - .25), (.5 * k, .24, z - .55), (.25 * k, .18, z - .3), (.12 * k, .12, z - .25)]
    c = c.flap(rim, .012)
    for e in [(1.2 * k, .32, z + .2), (.95 * k, .3, z - .45), (.5 * k, .24, z - .55)]:
        c = c.limb([(.55 * k, .25, z + .45, .022), (e[0], e[1], e[2], .010)], join=.02)
    return c.limb([(.08 * k, .10, z + .05, .035), (.55 * k, .25, z + .45, .026)], join=.02)
f.add(wing(1), "Wing", bone="wing_01_l"); f.add(wing(-1), "Wing", bone="wing_01_r")
f.twist()
stone = tex.like("limestone", moss=.35, age=.7, color="#8b8a82")
f.texture({"Skin": stone, "Head": stone, "Wing": stone, "Horn": stone, "Eye": tex.like("limestone", color="#6b6a64"), "Mouth": stone, "Teeth": stone}, size=2048)
f.done()
c = f.clip("Wake")
c.go("heels", hold=1.5)
c.go("stand")
render("r", of=[{"of": "SK_Gargoyle", "clip": "Wake", "time": 1.8}, {"of": "SK_Gargoyle", "clip": "Wake", "time": 5, "at": (2.6, 0, 0)}], light="moon", background="#1b2030", floor="#33352f", size=[1100, 900])

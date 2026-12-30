k = Figure("SK_Head")
k.human(masc=.8, age=45, brows=False, face="heavy brow", tris=30000)
k.texture(tex.body(k, skin="#c98f6d", eyes="#5a4a30", brows="#b57f60"))
for x in (-1, 1):
    arch = [(x * .012, -.112, 1.6515), (x * .03, -.108, 1.657), (x * .049, -.098, 1.661), (x * .065, -.083, 1.649)]
    comb = [(x * .012, -.112, 1.650), (x * .016, -.110, 1.659), (x * .036, -.105, 1.662), (x * .055, -.092, 1.659), (x * .068, -.08, 1.645)]
    k.add(solid.comb(k, "hair", .0085, how="strands", n=420, by=1.25 - tex.line(arch, "off") / .0042, lines=comb, lift=24, fall=.1, stiff=.45, lock=.003, wide=.00022, uneven=.35, frizz=.12, clump=.25, color="#2a1c12", tris=16000), "Brow", bone="head")
k.done()

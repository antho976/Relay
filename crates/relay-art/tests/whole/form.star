# Forms to begin from: one that is made elsewhere and brought into a pose, its places asked, and one of steps alone, turned inside a clay.
f = solid.form("rat", pose="sit", turn={"head": (3, 0, 12)}).move((0, .3, 0))
c = solid.clay(fine=.004).meld(f, join=0).ball(f.place("chest"), .008, join=.01)
c = c.meld(solid.form("skull", height=.1, jaw=.4), at=f.place("withers"), rot=(0, 0, 20), join=.003)
a = Asset("SM_Form")
a.add(c, "Bronze")
a.texture({"Bronze": [tex.layer(color="#5a4630", metal=1, rough=.4), tex.layer(color="#e0c040", mask=tex.mark("eye")), tex.layer(color="#f4f0e0", mask=tex.mark("teeth"))]}, size=128).done(tris=3000)

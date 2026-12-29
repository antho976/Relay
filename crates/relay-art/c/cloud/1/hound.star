f = solid.form("hound", pose="sit", height=.62, muzzle=1.05, lips=.8, stop=.65, bulk=.55, turn={"head": (3, 0, 12)})
at = f.place
c = solid.clay().meld(f, join=0)
skin = []
for s, k in [("_l", 1), ("_r", -1)]:
    # A heavier lip.
    c = c.ball(at("muzzle_side" + s, (-.010 * k, -.010, -.004)), (.012, .030, .018), join=.02)
    skin += [
        (.0035, -.0018, [at("eye" + s, (-.006 * k, -.014, -.008)), at("eye" + s, (.001 * k, -.001, -.014)), at("eye" + s, (.003 * k, .014, -.008))]),    # the lid sags
        (.005, -.0018, [at("eye" + s, (-.022 * k, -.002, .026)), at("eye" + s, (-.012 * k, .012, .030)), at("eye" + s, (-.006 * k, .028, .026))]),      # brow
        (.007, -.003, [at("lip" + s, (0, .004, .016)), at("lip" + s, (0, .014, .000)), at("lip" + s, (0, .018, -.020))]),                              # behind the lip
        (.016, .005, [at("throat", (.018 * k, .010, .06)), at("throat", (.022 * k, .006, 0)), at("chest", (.020 * k, .010, .05))]),                    # loose skin of the throat
        (.010, .0035, [at("neck" + s, (0, -.01, .06)), at("neck" + s, (0, .01, 0)), at("shoulder" + s, (-.02 * k, .02, .06))]),                       # from ear to shoulder
        (.0022, -.0011, [at("muzzle_side" + s, (0, -.022, .002)), at("muzzle_side" + s, (0, .004, .004))]),                                            # rows of whiskers
        (.0022, -.0011, [at("muzzle_side" + s, (0, -.022, -.007)), at("muzzle_side" + s, (0, .004, -.005))])]
c = c.draw(skin).strokes((.0012, .003), (-.0005, .0004), (.010, .022), n=9000, along=(0, .35, -1), spread=18, seed=3)
a = Asset("SM_Hound")
a.add(c, "Coat")
a.done(tris=150000)

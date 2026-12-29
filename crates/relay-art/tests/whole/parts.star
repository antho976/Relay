# Parts of a body set into plain clay: on the skin, by their joints, on both sides; and a breed by a form's sliders.
P = solid.form
s = (solid.clay(fine=.0035).limb([(0, .09, 0, .030), (0, 0, .01, .040), (0, -.05, 0, .034)])
    .set(P("hound", part="muzzle", lips=.8, tall=1.2), (0, -.07, .025), (0, -.15, .005))
    .set(P("hound", part="eye"), (.020, -.075, .022), (0, -.15, .005), both=True)
    .set(P("hound", part="foreleg"), [(.02, .03, .0), (.022, .05, -.06), (.022, .045, -.13), (.022, .01, -.15)], both=True, size=.016)
    .meld(P("rat", height=.02, stout=1, tall=1.4, low=1), at=(0, .02, .05)))
a = Asset("SM_Parts")
a.add(s, "Bronze")
a.texture({"Bronze": [tex.layer(color="#5a4630", metal=1, rough=.4), tex.layer(color="#e0c040", mask=tex.mark("eye"))]}, size=64).done(tris=3000)

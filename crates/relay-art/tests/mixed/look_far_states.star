# Farther versions of it in the same look: what one is told of its materials is not told to the next.
look("toon")
b = Asset("SM_InkedFar")
b.add(solid.spring(.041, .345, turns=3), "Marble")
b.add(solid.ball(.146, at=(-.091, -.137, .224), seg=48), "Steel")
b.add(solid.box((.2, .2, .1), at=(.2, .2, .3), bev=.01), "Brick")
b.texture({"Marble": tex.like("cushion"), "Steel": tex.like("asphalt"), "Brick": tex.hologram("#9fbfd6", cells=.05)}, size=256)
b.done(lods="auto")
b.stages("damage", seed=17)

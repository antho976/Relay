# Models a recipe reads.
a = Asset("SM_Read")
a.add(solid.file("crate.glb").cut(solid.box((.3, .3, .3), at=(.3, .2, .4))), "Clay")
a.add(solid.file("crate.glb", only="Steel", at=(0, 1, 0)), "Steel")
a.done(lods=[.5])
a = Asset("SM_ReadPainted")
a.add(solid.file("./crate.glb"), "Clay")
a.texture({"Clay": tex.like("clay")}, size=128, high=solid.file("crate.glb").smooth()).done()

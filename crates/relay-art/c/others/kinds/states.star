a = Asset("SM_Crate"); a.add(world.prop("crate")); a.done(collide="mesh")
a.stages("damage", clip=True)

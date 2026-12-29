# Props that stand open at their seams, or hold a shell that faces inward, break too.
a = Asset("SM_Cask"); a.add(world.prop("barrel")); a.done(collide="box", shatter=shatter(4))
b = Asset("SM_Sack"); b.add(world.prop("sack")); b.done(collide="box", shatter=shatter(3))

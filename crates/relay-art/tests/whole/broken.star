# Props that stand open at their seams, or hold a shell that faces inward, break too.
a = Asset("SM_Crate"); a.add(world.prop("crate")); a.done(collide="box", shatter=shatter(2))
b = Asset("SM_Sack"); b.add(world.prop("sack")); b.done(collide="box", shatter=shatter(2))

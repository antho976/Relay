# A room that breaks: half a room is no block one stands on.
a = Asset("SM_House"); a.add(world.wall("brick", length=4, height=3, door=True)); a.done(collide="mesh", shatter=shatter(3, seed=1))
b = Asset("SM_Room"); b.add(solid.box((4,4,3), at=(0,0,1.5)).cut(solid.box((3.6,3.6,2.8), at=(0,0,1.5)), solid.box((1,8,2), at=(0,0,1)))  , "Stone"); b.done(collide="mesh", shatter=shatter(3, seed=1))

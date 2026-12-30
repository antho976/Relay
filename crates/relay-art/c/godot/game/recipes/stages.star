a = Asset("SM_Box"); a.box((.8, .6, .5), at=(0, 0, .25), mat="Oak", bev=.01); a.done(collide="mesh")
a.stages("damage", clip=True)

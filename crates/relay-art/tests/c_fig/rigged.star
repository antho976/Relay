# Bones found in shapes of one's own (c/bones), with all that may stand on them.
# ---
def body():
    return [solid.box((.3, .8, .25), at=(0, 0, .6))] + [solid.tube([(x*.1, y*.3, .55), (x*.16, y*.36, .28), (x*.13, y*.3, .02)], .04) for x in [-1, 1] for y in [-1, 1]] + [solid.tube([(0, -.35, .65), (0, -.6, .95), (0, -.85, .9)], .05)]
f = Figure("SK_Soft")
for s in body(): f.add(s, "Hide")
f.add(solid.ball(.03, at=(.05, -.75, .97)), "Horn")
f.rig(bones={"leg": 3}, hard=["Horn"], at={"tail": [(0, .38, .65), (0, .4, .66)]})
f.bone("lid", "body_01", at=(0, 0, .73)).socket("top", "lid")
f.add(solid.box((.1, .1, .02), at=(0, 0, .73)), "Horn", bone="lid")
f.twist()
c = f.clip("Nod", 1, loop=True)
c.keys("head_01", [(0, (0, 0, 0)), (.5, (20, 0, 0)), (1, (0, 0, 0))])
f.done(lods=[.5])
# ---
def body():
    return [solid.box((.3, .8, .25), at=(0, 0, .6))] + [solid.tube([(x*.1, y*.3, .55), (x*.16, y*.36, .28), (x*.13, y*.3, .02)], .04) for x in [-1, 1] for y in [-1, 1]] + [solid.tube([(0, -.35, .65), (0, -.6, .95), (0, -.85, .9)], .05)]
g = Figure("SK_Stiff")
for s in body(): g.add(s, "Metal")
g.rig(hard=True)
g.done(lods=[])

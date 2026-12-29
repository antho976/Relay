# An owl carved out of one block of lime wood, oiled and handled.
c = solid.clay(unit=.001, seen="front", at=(200, 340))        # pixels of a front view, one is a millimetre; depth to who looks

def two(x, y, d=None):                                        # a place and its mirror image
    return [(x, y), (400 - x, y)] if d == None else [(x, y, d), (400 - x, y, d)]

# the block it stands on, the body, the head
c = c.limb([(200, 300, -4, 40, 36), (200, 262, 0, 55, 47), (200, 215, 2, 62, 50), (200, 172, 0, 56, 46), (200, 140, 2, 50, 44)], join=10)
c = c.ball((200, 112, 4), (58, 47, 44), join=12)
c = c.limb([(200, 270, -36, 28, 11), (200, 298, -45, 24, 8), (200, 322, -52, 21, 6)], join=8)       # tail, down the back to the block
for k in (0, 1):
    c = c.limb([two(166, 82, 8)[k] + (18, 17), two(157, 66, 12)[k] + (11, 10), two(148, 47, 10)[k] + (3.5, 3.5)], join=10)     # ear tufts
    c = c.ball(two(178, 112, 38)[k], (25, 27, 13), rot=(0, -20 if k == 0 else 20, 0), join=6)                             # the disc round each eye
    c = c.ball(two(177, 112, 56)[k], (18.5, 19.5, 10), rot=(0, -20 if k == 0 else 20, 0), join=1.5, cut=True)
    c = c.ball(two(178, 112, 43)[k], (12.5, 12.5, 10), join=.6, mark="eye")
    c = c.limb([two(196, 106, 54)[k] + (4, 5), two(182, 90, 48)[k] + (6.5, 6), two(168, 81, 36)[k] + (6.5, 6), two(158, 68, 19)[k] + (4, 4)], join=5)  # brow
    c = c.limb([two(150, 166, 2)[k] + (13, 28), two(142, 210, -2)[k] + (13, 38), two(147, 255, -10)[k] + (11, 32), two(158, 296, -26)[k] + (6, 14), two(170, 306, -36)[k] + (3, 5)], join=6)  # folded wing
    for x, d in ((172, 40), (183, 45), (194, 41)):                                                    # toes over the block's edge
        c = c.limb([two(x + 3, 303, d - 14)[k] + (6, 6), two(x, 306, d)[k] + (6.2, 6), two(x - 1, 315, d + 10)[k] + (5, 5), two(x - 1, 323, d + 12)[k] + (2.4, 2.6)], join=2)
c = c.limb([(200, 103, 49, 7, 6), (200, 113, 54, 8, 7), (200, 126, 53, 5.2, 6), (200, 137, 46, 2, 3)], join=2)   # beak

block = solid.lathe([(0, 0), (.060, 0), (.0635, .003), (.0620, .016), (.0630, .025), (.0590, .0295), (0, .0310)], seg=96).rough(.0016, .03, seed=4)
c = c.meld(block, join=1.5, mark="block")

# drawn with the V tool from the front: feathers of the breast, rays of the face
cuts = []
for row in range(8):
    y = 158 + 16 * row
    half = [30, 34, 37, 38, 37, 34, 29, 22][row]
    n = int(half / 9.5)
    for i in range(-n, n + 1):
        x = 200 + 19 * i + (9.5 if row % 2 else 0)
        if abs(x - 200) > half + 3: continue
        cuts.append((2.3, -2.0, [(x - 9.5, y - 7), (x - 7, y + 2), (x, y + 8), (x + 7, y + 2), (x + 9.5, y - 7)]))
        cuts.append((.7, -.6, [(x, y - 7), (x, y + 4)]))
for k in (0, 1):
    ex = 177 if k == 0 else 223
    for i in range(26):
        t = 2 * pi * i / 26
        cuts.append((.9, -.8, [(ex + 15.5 * math.cos(t), 112 + 15.5 * math.sin(t)), (ex + 23.5 * math.cos(t), 112 + 25 * math.sin(t))]))
    cuts.append((1.2, -1.05, [(ex + 1 + 5.2 * math.cos(2 * pi * i / 16), 112 + 5.2 * math.sin(2 * pi * i / 16)) for i in range(17)]))
for i in range(-3, 4):
    cuts.append((1.1, -.95, [(200 + 5 * i, 92 - abs(i)), (200 + 8 * i, 78), (200 + 10 * i, 68 + abs(i))]))
c = c.draw(cuts, taper=.6)

# and from its left: the wing, near and far side alike
s = solid.clay(unit=.001, seen="left", at=(200, 340)).meld(c, join=0)
F = -1                                                        # which way the front looks in that picture
wing = []
for row in range(4):                                          # small feathers of the shoulder
    y = 172 + 15 * row
    for i in range(-2, 3):
        x = 200 + 13 * i + (6.5 if row % 2 else 0)
        wing.append((2.3, -2.0, [(x - 6.5, y - 6), (x - 5, y + 3), (x, y + 8), (x + 5, y + 3), (x + 6.5, y - 6)]))
for i in range(6):                                            # the long ones, down to the tip
    wing.append((2.1, -1.85, [(200 + F * (26 - 10 * i), 236), (200 + F * (20 - 9 * i), 262), (200 + F * (2 - 6 * i), 292), (200 + F * (-22 - 3 * i), 312 - i)]))
s = s.draw(wing, taper=.5, both=True)
b = solid.clay(unit=.001, seen="back", at=(200, 340)).meld(s, join=0)
nape = []
for row in range(9):
    y = 96 + 17 * row
    for i in range(-2, 3):
        x = 200 + 18 * i + (9 if row % 2 else 0)
        if abs(x - 200) > 40: continue
        nape.append((2.3, -2.0, [(x - 9, y - 7), (x - 7, y + 2), (x, y + 9), (x + 7, y + 2), (x + 9, y - 7)]))
for i in range(-2, 3):
    nape.append((1.9, -1.7, [(200 + 6 * i, 262), (200 + 8 * i, 290), (200 + 8 * i, 326)]))
b = b.draw(nape, taper=.6)
owl = b.strokes((4, 8), (-.95, -.5), (9, 18), along=(0, 1, 0), spread=30, seed=3).cracks(.05, .0016, share=.12, grain="z", seed=6)

a = Asset("SM_Owl")
a.add(owl.cut(solid.box((.3, .3, .05), at=(0, 0, -.0235))).move(at=(0, 0, -.0015)), "Lime")
n = tex.noise
wood = tex.like("wood", kind="walnut", color="#a8763f", scale=.7, wear=.45, dirt=.35, age=.35, boards=0).add(
    tex.layer(color="#4a2b14", rough=.75, mask=tex.cavity(.0025).step(.25, .9) * .75),
    tex.layer(color="#c79557", rough=.38, mask=tex.proud(.010) * n("fbm", .03, seed=5).step(.3, .7) * .6),
    tex.layer(color="#2c190c", rough=.35, mask=tex.mark("eye") * .75))
a.texture({"Lime": wood}, size=2048)
a.done(tris=50000)
render("owl", of="SM_Owl", light="product", floor="#7b756b", size=[640, 860], camera=[{"name": "a", "turn": 0, "tilt": 6}, {"name": "b", "turn": 40, "tilt": 12}, {"name": "c", "turn": 140, "tilt": 12}, {"name": "d", "on": [0, -.04, .225], "near": .06, "turn": 22, "tilt": 8}])

# A whole character from a concept picture in one file: porcelain suit with gold seams, mask, shoulder plates,
# scarf, front panel, a veil in the wind, chains that swing, a sword held in her hand, an idle clip and the picture.
#   relay-art build crates/relay-art/recipes/saint.star
#   relay-art render crates/relay-art/recipes/saint.star            # about 40 s the first time, most of it cloth and paint
#   relay-art render crates/relay-art/recipes/saint.star '{"draft": true}'      # to place lights by

# ---- her body and what she wears, from the skin outward
f = Figure("SK_Saint")
f.human(height=1.78, masc=.05, muscle=.4, weight=.32, tris=16000)
SUIT = ["spine", "pelvis", "clavicle", "upperarm", "lowerarm", "hand", "thigh", "calf", "foot", "ball", "neck", "index", "middle", "ring", "pinky", "thumb"]
f.wear("Suit", SUIT, out=.004)
f.plate("Hood", "Hood", along=["head+0,.005,.12"], over=["head", "neck_02"], hold="head", arc=360, reach=(0, 150), out=.006, thick=.002, rim=0, stiff=1)
f.plate("Visor", "Mask", trim="Gold", along=["head+0,0,.108"], over="head", hold="head", face=(0, -1, 0), arc=112, reach=(30, 150), wide=[.45, .8, 1, .95, .75, .45], out=.006, thick=.003, rim=.0022, stiff=1, above=["Hood"], round=.05, bulge=.006)
f.plate("pauldron", "GoldWork", trim="Gold", lames=1, reach=(0, .36), rim=.003)
f.add(cloth.scarf(on=f, h=.45, w=.95), "Scarf")
f.add(cloth.tabard(.95, on=f, w=.17), "Cloth", bone="pelvis", swing=True)
f.add(cloth.cape(1.35, on=f, fabric="silk", flare=1, wind=(1.6, 1.6, 0)), "Veil", bone="spine_05")
f.add(solid.openwork(.066, .006, border=["line"], centre="sun", size=.03, line=.003), "Gold", at="spine_04:.55@0", bone="spine_05")
f.add(solid.ball(.011), "Gold", at="spine_04:.55@0", bone="spine_05")
f.add(solid.openwork([(-.034, .012), (.034, .012), (0, -.05)], .003, border=["line"], size=.02, line=.0018), "Gold", at="spine_04:.12@38", bone="spine_05", both=True, bend=True)
f.add(solid.box((.02, .006, .02), rot=(0, 45, 0), bev=.001), "Gold", at="head+.074,-.035,.105", bone="head", both=True)
for k in range(3):
    f.chain(at="upperarm_r:.%d@%d" % (30 + 3 * k, 70 + 16 * k), long=.13 + .04 * (k % 2), link=.012, mat="Gold", name="Arm%d" % k)
for k in range(3):
    f.chain(at="spine_04:-.35@%d" % (k * 14 - 14), long=.12 + .05 * (k % 2), link=.014, mat="Gold", name="Drop%d" % k)

# ---- the sword, and the hand closed on it
f.socket("grip_r", "hand_r")
f.add(solid.cyl(.0135, .19).join(solid.ball(.022, at=(0, 0, -.105))).join(solid.box((.03, .17, .022), at=(0, 0, .1), bev=.006)), "Gold", at="grip_r")
f.add(solid.box((.009, .042, .74), at=(0, 0, .48), bev=.003), "Blade", at="grip_r")
f.grip("hand_r")

# ---- paint: gold lines run along seams and along places on her
WHITE = "#f3eee4"
f.texture(tex.body(f) | {
    "Suit": tex.like("porcelain", color=WHITE, wear=0, dirt=.15, age=0).add(tex.inlay(f.seams("bodice", "sleeves", "thigh", "collar", "cuff", "elbow") + f.line(["spine_01:.2@16", "spine_01@58", "pelvis@80"], both=True), wide=.0048)),
    "Hood": tex.like("porcelain", color=WHITE, wear=0, dirt=0, age=0).add(tex.inlay(f.seams("crown", "ears"), wide=.0036)),
    "Mask": tex.like("porcelain", color="#f7f3ea", wear=0, dirt=0, age=0).add(tex.inlay(f.line(["head+0,-.09,.2", "head+.012,-.1,.15", "head+.03,-.09,.12"], both=True) + f.line(["head+0,-.1,.06", "head+.014,-.1,.035", "head+.0,-.09,.0"], both=True), wide=.0026)),
    "Scarf": tex.like("cloth", color="#efe8da", dirt=.1),
    "Cloth": tex.like("cloth", color="#efe9dc", dirt=.1).add(tex.engrave("plain", border=["line", "vine", "line"], size=.1, line=.002, wide=.022)),
    "Veil": tex.like("cloth", color="#efe9dc", dirt=.1).add(tex.engrave("filigree", border=["line", "leaves", "line"], size=.3, line=.0022, wide=.02)),
    "Blade": tex.like("steel", wear=.1),
    "Gold": tex.like("gold", wear=.1, dirt=.25),
    "GoldWork": tex.like("gold", wear=.1, dirt=.35).add(tex.engrave("filigree", border=["line", "beads"], metal="gold", size=.05, line=.0016, wide=.012, high=1)),
}, size=4096)
f.done()

# ---- she stands, her head a little down and aside on top of what the idle does, and what hangs on her hangs
f.clip("Stand", loop=True).idle(6, stance="relaxed").key(0, "head", (8, 0, 6), add=True).key(0, "neck_02", (3, 0, 4), add=True)

# ---- the picture: cliffs out of focus behind her, a warm light on her back, a thin halo, embers
for k, (w, h, seed) in enumerate([(2.2, 6.5, 3), (1.7, 6.5, 8)]):
    c = Asset("SM_Cliff%d" % k)
    c.add(world.rock((w, 1.6, h), kind="cliff", seed=seed, rough=.8), "Rock")
    c.texture({"Rock": tex.like("stone", color="#6d6152")}, size=2048).done()
render("Mist", of=[{"of": "SK_Saint", "clip": "Stand", "time": 1.6}, {"of": "SM_Cliff0", "at": [-1.15, 3.6, -1.6]}, {"of": "SM_Cliff1", "at": [2.55, 4.4, -1.6], "yaw": 40}],
  light="none", background={"mood": "clouds", "color": "#b4c2b6", "dark": "#3f4138", "power": .85}, haze={"much": .05, "color": "#b2bcae", "ahead": .5, "uneven": .7},
  camera={"from": [-.85, -3.3, 1.38], "to": [.0, 0, 1.23], "lens": 100, "fstop": 2.0, "focus": [0, -.1, 1.4]}, size=[620, 1040], samples=128, tone="agx", bloom=.4, vignette=.4, exposure=.0, grade={"contrast": .2, "warm": .12},
  lights=[{"area": [-1.0, -1.0, 3.0], "to": [0, 0, 1.5], "size": .9, "power": 60, "color": "#fff4dc"}, {"area": [1.0, 1.4, 2.4], "to": [0, 0, 1.4], "size": .7, "power": 120, "color": "#ffd29a"}, {"area": [-1.5, 1.1, 1.9], "to": [0, 0, 1.2], "size": .7, "power": 90, "color": "#ffdba6"}, {"area": [2.0, -1.8, 1.2], "to": [0, 0, 1.1], "size": 1.4, "power": 8, "color": "#bcd0c8"}, {"area": [0, 2.0, 5.5], "to": [0, 4.0, .8], "size": 2.0, "power": 160, "color": "#e8dcc0"}],
  motes=[{"kind": "embers", "many": 340, "size": .55, "blur": .5, "glow": 1.6}], halo={"at": "head+0,.12,.10", "r": .215, "width": 1.3, "color": "#ff9c36", "power": 9})
material("Veil", like="silk", sheer=.45)

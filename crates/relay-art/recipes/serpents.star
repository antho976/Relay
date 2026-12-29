# Long bodies on many bones: snakes, a sandworm, a worm, a tentacle, a kraken, a slime, a man's tail: art_spec("serpents").
#   relay-art build crates/relay-art/recipes/serpents.star
#   relay-art film crates/relay-art/recipes/serpents.star '{"figure": "SK_Viper", "clip": "Fight", "frames": 8, "views": ["60/20"]}'

def one(name, kind, coat, **how):
    f = Figure(name).serpent(kind, **how)
    f.texture(tex.body(f, coat=coat), size=2048)
    return f

v = one("SK_Viper", "viper", "adder")
v.clip("Slide").serpent("slide")
v.clip("Idle").serpent("idle")
v.clip("Fight").serpent("coil", seconds=2).serpent("strike", to=(0, -.3, .1))
v.clip("Dead").serpent("dead")

c = one("SK_Cobra", "cobra", "olive")
c.clip("Rear").serpent("rear")
c.clip("Slide").serpent("slide", path=[(0, 0, 0), (0, -1, 0), (1, -1.6, 0), (1.4, -2.8, 0)])

r = one("SK_Rattler", "rattler", "diamond")
r.clip("Rattle").serpent("coil", much=1.5)

w = one("SK_Sandworm", "sandworm", "sand")
w.clip("Rise").serpent("rise").serpent("bite")
w.clip("Breach").serpent("breach")

e = one("SK_Worm", "worm", "earth")
e.clip("Crawl").serpent("crawl")

t = one("SK_Tentacle", "tentacle", "red")
t.clip("Sway").serpent("sway")
t.clip("Wrap").serpent("wrap", to=(0, -.45, .8), r=.09, hold=.6)
t.clip("Slam").serpent("slam")

s = one("SK_Slime", "slime", "green")
s.clip("Hop").serpent("hop")
s.clip("Lunge").serpent("lunge")
s.clip("Melt").serpent("melt")

# Eight arms on one body: each row is its own, and moves by its own seed.
k = Figure("SK_Kraken").bone("root").bone("middle", "root", (0, 0, .5))
for i in range(8):
    x, y = sin((i + .5) * pi / 4), cos((i + .5) * pi / 4)
    k.serpent("tentacle", name="arm_%d" % i, parent="middle", tris=4000, path=[(x * a, y * a, z) for a, z in [(.18, .5), (.75, .5), (1.5, .2), (2.2, .1), (2.8, .3)]])
k.egg((0, .1, 1), (.40, .46, .62), rot=(-14, 0, 0), bone="middle", mat="Tentacle")
k.egg((0, -.02, .5), (.42, .42, .26), bone="middle", mat="Tentacle", melt=.2)
for side in [-1, 1]: k.egg((side * .30, -.24, .66), .13, bone="middle", mat="Tentacle", melt=.08)
k.grow()
k.texture(tex.body(k, coat="purple"), size=2048)
sway = k.clip("Sway")
for i in range(8): sway.serpent("sway", row="arm_%d" % i, seed=i)
grab = k.clip("Grab")
for i in range(8): grab.serpent("sway", row="arm_%d" % i, seed=i, seconds=3)
grab.serpent("wrap", row="arm_3", to=(.6, -1.6, .7), r=.12, start=.4, end=2.9)

# A tail melted into a body, on ten bones.
m = Figure("SK_Imp").human(height=1.5)
m.row("tail", ["pelvis@180", (0, .32, .7), (0, .55, .42), (0, .85, .45), (0, 1.05, .8)], bones=10, r=(.05, .011), melt=.05).grow()
m.done(tris=60000, lods=[.5, .2])
m.clip("Idle").idle().serpent("sway", row="tail")

# 31. A fire elemental: a body made of flames
f = Figure("SK_FireElemental")
f.human("ogre", height=2.4, muscle=.8, weight=.3)
f.texture({"Skin": tex.mat(tex.layer(color="#1a0904", rough=.9, glow=tex.ramp(tex.noise("fbm", size=.25, warp=.6, rough=.7), ["#1a0300", "#c23a06", "#ffb02e"])))}, size=1024)
f.done()
f.clip("Idle", loop=True).idle(4, stance="two_handed")
effect("Burn", "aura", color="fire", size=.45, rise=3, wisps=3)
render("r", of={"of": "SK_FireElemental", "clip": "Idle"}, effects=["Burn", {"kind": "flame", "at": "head+0,0,.15", "like": "campfire", "size": .9}, {"kind": "flame", "at": "hand_l", "like": "torch"}, {"kind": "flame", "at": "hand_r", "like": "torch"}], light="none", background="#0c0a0c", floor="#2c2824", size=[800, 1000], motes="embers")

b = Figure("SK_Crow"); b.bird("crow"); b.texture(tex.body(b, coat="hooded"), size=1024); b.done(lods=[.5]); b.clip("Flap", loop=True).bird("flap"); b.clip("Peck").bird("peck")
s = Figure("SK_Spider"); s.insect("spider", long=.4, pattern="hourglass", size=1024); s.done(lods=[.5]); s.clip("Walk", loop=True).insect("walk")
w = Figure("SK_Fox"); w.beast("fox"); w.texture(tex.body(w, coat="red"), size=1024); w.done(lods=[.4]); w.clip("Trot", loop=True).walk(1.8)

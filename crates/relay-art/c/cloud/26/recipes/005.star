# 5. A goblin: small, green, big nose, big ears, bad teeth
f = Figure("SK_Goblin")
f.human("goblin", masc=.8, muscle=.35, age=40, face="big nose, hooked nose, gaunt", seed=4)
f.twist()
f.skin("warts", at="face", much=.5)
f.add(cloth.wear("shorts", on=f, fabric="burlap", torn=.6), "Rag")
f.add(cloth.wear("vest", on=f, fabric="leather", torn=.4), "Hide")
f.eyes()
f.texture(tex.body(f, skin="#6d8a3c", eyes="#d8b024") | {"Rag": tex.like("canvas", color="#5b4a33", dirt=.8), "Hide": tex.like("leather", color="#3d2a1b", wear=.8)}, size=2048)
f.done()
c = f.clip("Snarl", 2)
c.idle(2, style="wary"); c.express("disgust", much=1.5); 
render("r", of={"of": "SK_Goblin", "clip": "Snarl", "time": 1}, light="hero", background="#2a2622", size=[700, 700], camera=[{"name": "whole", "turn": -20}, {"name": "face", "on": "head", "near": .2, "turn": -25}])

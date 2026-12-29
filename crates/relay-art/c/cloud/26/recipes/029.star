# 29. A giant spider with egg sacs and webs
f = Figure("SK_Spider")
f.robot("spider")
f.done()
f.clip("Walk", loop=True).robot("walk")
render("r", of={"of": "SK_Spider", "clip": "Walk"}, light="crypt", background="#15161a", floor="#2c2824", size=[900, 700])

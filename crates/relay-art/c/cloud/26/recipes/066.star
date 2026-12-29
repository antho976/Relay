# 66. A crystal ball with mist that moves inside
a = Asset("SM_CrystalBall")
a.add(solid.ball(.09, at=(0, 0, .135), seg=128), "Ball")
a.add(solid.lathe([(0, 0), (.075, 0), (.08, .012), (.055, .03), (.05, .04), (.062, .055), (.052, .06), (0, .045)], seg=96), "Brass")
a.texture({"Brass": tex.like("brass", age=.6)}, size=1024).done()
material("Ball", like="glass")
render("r", of="SM_CrystalBall", smoke={"from": [0, 0, .09], "kind": "magic", "size": .1, "color": "#a060ff"}, light="crypt", background="#15161a", floor="#3a2430", size=[800, 800])

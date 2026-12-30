d = Asset("SM_Drum")
prof = [(0, 0), (.285, 0), (.29, .012), (.285, .02), (.28, .03), (.28, .28), (.29, .295), (.28, .31), (.28, .57), (.29, .585), (.28, .6), (.28, .85), (.285, .86), (.29, .868), (.285, .88), (.272, .88), (.27, .865), (0, .865)]
d.lathe(prof, "Paint", seg=96)
d.lathe([(0, .865), (.035, .865), (.035, .885), (.03, .89), (0, .89)], "Cap", at=(.17, 0, 0), seg=32)
steel = tex.like("steel", kind="plate", wear=.5, rust=.35)
gone = tex.max(tex.cause("edges", much=.7), tex.cause("splash", much=.25) * .9)
skin = tex.mat(
  tex.layer(color=tex.ramp(tex.noise("fbm", .4, rough=.6), ["#9c3f22", "#b04a27", "#a8452a"]), rough=.42, metal=0),
  tex.layer(color="#c98a6a", mask=tex.cause("sun", much=.6) * .6, rough=.6),
  tex.paint(tex.strokes([(-.2, -.2, .75), (.2, -.2, .75)], wide=.11, uneven=.2, lasts=.95), "#d8d0bd", thick=.0002),
  tex.layer(color="#d8d0bd", rough=.5, mask=tex.stamp((0, -.29, .45), .09, text="WASH 7", soft=.001)),
).where((tex.noise("fbm", .05, rough=.75) - gone * .9).step(.02, .06), thick=.00025)
dirt = [
  tex.paint(tex.strokes(at=[(.1, -.27, .84), (-.15, -.24, .84), (.03, -.279, .57)], run=.35, wide=[.012, .016, .006], soft=.8, lasts=.6, much=.6), "#5a2a14", rough=.8),
  tex.layer(color="#4a3524", rough=.9, metal=0, mask=tex.cause("rain") * .55),
  tex.layer(color="#6b5a45", rough=.95, metal=0, mask=tex.cause("dust") * .8),
  tex.layer(color="#4b3a29", rough=.95, metal=0, mask=tex.cause("splash", much=.35)),
  tex.layer(color="#1d1610", rough=.9, metal=0, mask=tex.cause("hollow") * .8),
]
d.texture({"Paint": steel.add(skin, dirt), "Cap": steel.add(tex.layer(color="#1d1610", mask=tex.cause("joints")))}, size=2048)
d.done()

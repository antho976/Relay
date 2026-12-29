# 65. Candles with melted wax, three lengths, lit and unlit
for i, h in enumerate([.06, .12, .18]):
    a = Asset("SM_Candle%d" % (i + 1))
    a.add(solid.lathe([(0, 0), (.022, 0), (.022, h - .004), (.018, h), (.012, h - .005), (0, h - .007)], seg=96).worn(.0015, seed=i + 1).drips(n=12, r=.0035, pool=.02, seed=i + 1), "Wax")
    a.add(solid.tube([(0, 0, h - .008), (.0005, 0, h + .006), (.002, 0, h + .011)], .0009, seg=8), "Wick")
    a.texture({"Wax": tex.like("wax"), "Wick": tex.layer(color="#14100c", rough=.95)}, size=1024).done()
material("Wax", like="wax")
render("r", of=["SM_Candle1", {"of": "SM_Candle2", "at": (.08, 0, 0)}, {"of": "SM_Candle3", "at": (.16, 0, 0)}], effects=[{"kind": "flame", "at": [.002, 0, .071], "like": "candle"}, {"kind": "flame", "at": [.162, 0, .191], "like": "candle"}], light="crypt", background="#15161a", floor="#2c2420", size=[900, 700])

material("Pane", like="glass"); material("Red", like="glass", color="#b01020", depth=.02)
material("Veil", like="veil"); material("Velvet", like="velvet", color="#401060"); material("Wax", like="wax")
material("Paint", like="lacquer", color="#902010"); material("Neon", like="neon", color="#20ff80", power=8); material("Leaf", cut=.5, two_sided=True, color="#308020")
a = Asset("SM_Balls")
for i, n in enumerate(["Pane", "Red", "Veil", "Velvet", "Wax", "Paint", "Neon", "Leaf", "Gold", "Oak"]):
    a.add(solid.ball(.05, at=(.12 * (i % 5), 0, .06 + .12 * (i // 5))), n)
a.done()

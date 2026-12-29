# 52. A torch you hold, a flame that flickers and gives light
a = Asset("SM_Torch")
a.add(solid.lathe([(0, 0), (.014, 0), (.017, .2), (.022, .42), (0, .42)], seg=32).weather("wood"), "Wood")
a.add(solid.rope(path.helix(.027, .11, 7), .008).move(at=(0, 0, .37)), "Rag")
a.add(solid.lathe([(0, .36), (.026, .36), (.032, .44), (.02, .50), (0, .505)], seg=32).rough(.004, .02), "Rag")
a.texture({"Wood": tex.like("oak", wear=.6), "Rag": tex.like("canvas", color="#2a2018", dirt=.9)}, size=1024).done()
render("r", of="SM_Torch", effects={"kind": "flame", "at": "Rag", "like": "torch"}, light="none", background="#0c0a0c", size=[600, 1000])

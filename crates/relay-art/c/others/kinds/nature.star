t = Asset("SM_Tree"); t.add(world.tree("oak", height=4, seed=3)); t.done(lods="auto")
far.impostor(t, size=1024, views=8)
far.cards(t, name="SM_Tree_Cards", size=512)

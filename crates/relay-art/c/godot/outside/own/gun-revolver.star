f = Figure("SK_Revolver")
f.gun("revolver", grip="ivory", size=512)
f.clip("Empty", .4).key(0, "hammer", rot=(0, 0, 0)).key(.2, "hammer", rot=(20, 0, 0))

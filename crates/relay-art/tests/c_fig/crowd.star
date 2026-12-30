# Two of a crowd, and the same two in another vest: `crowd` of c/fig/test.c.
# ---
f = Figure("SK_Small")
f.bone("root")
f.bone("head", "root", (0, 0, .4))
f.cap("root", "head", .08, .07)
f.grow(.03, tris=300)
f.done()
# ---
def w(kind, mat, color):
    def dress(f):
        f.add(cloth.wear(kind, on=f, tris=600), mat, swing=False)
        f.texture({mat: tex.like("wool", color=color)}, size=256)
    return dress
folk.crowd("A", 2, seed=2, tris=2000, size=1024, moves=False, who=[folk.kind("man")], wear=[
    ("skin", folk.piece("skin", lambda f: f.texture(tex.body(f), size=256))),
    ("top", folk.piece("vest", w("vest", "Felt", "#d9d4ca"), colors=["#a03020", "#2f3a44"]))])
# ---
def w(kind, mat, color):
    def dress(f):
        f.add(cloth.wear(kind, on=f, tris=600), mat, swing=False)
        f.texture({mat: tex.like("wool", color=color)}, size=256)
    return dress
folk.crowd("A", 2, seed=2, tris=2000, size=1024, moves=False, who=[folk.kind("man")], wear=[
    ("skin", folk.piece("skin", lambda f: f.texture(tex.body(f), size=256))),
    ("top", folk.piece("vest", w("vest", "Felt", "#8090a0"), colors=["#a03020", "#2f3a44"]))])

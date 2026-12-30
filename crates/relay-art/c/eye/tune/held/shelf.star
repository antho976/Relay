UNIT, SIZE = .07, 1024
MATS = {"Walnut": ["walnut", "#6b4a32", "#452f20", "#99724f"], "Cloth": ["cloth", "#7a3a34", "#51241f", "#ad6a60"], "Paper": ["paper", "#d6cbb0", "#a99e84", "#efe7d2"]}
HAS = ["blotch", "wear", "dark", "even", "blank", "sharp"]
def make(a, fault):
    b = 0 if fault == "sharp" else .003
    if fault == "blank":
        a.add(solid.box((.8, .3, 1.2), at=(0, 0, .6), bev=.004), "Walnut")
        a.add(solid.box((.02, .02, .1), at=(.03, -.16, .6), bev=.003), "Cloth")
        return
    for x in (-.4, .4):
        a.add(solid.box((.025, .28, 1.2), at=(x, 0, .6), bev=b), "Walnut")
    for z in (.03, .4, .78, 1.18):
        a.add(solid.box((.8, .27, .025), at=(0, 0, z), bev=b), "Walnut")
    a.add(solid.box((.8, .012, 1.17), at=(0, .135, .6), bev=0), "Walnut")
    r = Rng("books")
    for z in (.0425, .4125, .7925):
        x = -.37
        for i in range(30):
            if x > .33:
                break
            w, h, d = r.uniform(.02, .05), r.uniform(.2, .3), r.uniform(.15, .2)
            a.add(solid.box((w, d, h), at=(x + w / 2, -.02, z + h / 2), bev=min(b, .002)), "Cloth" if r.random() < .6 else "Paper")
            x += w + r.uniform(.001, .004)

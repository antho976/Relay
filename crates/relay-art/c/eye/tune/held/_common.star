# The same faults made in other ways, on other things: never looked at while `eye` was tuned, so that what tune.py counts of them is honest.
n = tex.noise
def paint(asset, mats, fault, size, unit):
    out = {}
    names = sorted(mats.keys())
    for k, name in enumerate(names):
        kind, color, low, high = mats[name]
        if fault == "blotch":  # cloud over cloud of nearly one size, laid over the ready stuff
            m = tex.like(kind, color=color, wear=0, dirt=0, age=0, seed=k + 5).add(tex.layer(color=tex.ramp(n("fbm", unit * 1.3, octaves=1, seed=k + 21), [low, color, high]), rough=.5, metal=0, grain="none", mask=.94))
        elif fault == "wear":  # a painted bright band of even width
            m = tex.mat(tex.layer(color=tex.ramp(n("fbm", unit * 2, rough=.7, seed=k + 2), [color, low]), rough=.7, metal=0), tex.layer(color=high, rough=.45, mask=tex.edge(unit * .16).step(.2, .5)))
        elif fault == "dark":  # colours chosen near black
            m = tex.like(kind, color=["#0e0d0c", "#12100e", "#0c0d10", "#15120f"][k % 4], wear=0, dirt=.2, seed=k + 1)
        elif fault == "even":  # everything of one ready stuff in one colour, clean
            m = tex.mat(tex.layer(color="#9b9890", rough=.5 + n("fbm", unit, seed=k) * .1, metal=0, grain="none"))
        elif fault == "blank":
            m = tex.mat(tex.layer(color=tex.ramp(n("fbm", unit * 3, seed=k), [color, color]), rough=.5, metal=0, grain="none"))
        elif fault == "enters":
            m = tex.mat(tex.layer(color=tex.ramp(n("fbm", unit, rough=.65, seed=k), [low, color, high]), rough=.6, metal=0, grain="none"))
        elif fault == "grain" and kind in ("oak", "pine", "walnut", "wood", "weathered"):  # laid along one way of the world, whatever way the piece runs
            f = n("fbm", unit * .25, rough=.55, seed=8) + (tex.axis("x") + tex.axis("z") * 14) * (1 / (unit * 5))
            m = tex.mat(tex.layer(color=tex.ramp(f.wave(1), [low, color, high]), rough=.6, metal=0, grain="none"))
        else:
            m = tex.like(kind, color=color, wear=.35, dirt=.45, age=.4, seed=k + 11)
        out[name] = m
    asset.texture(out, size=size)
    asset.done(collide="none")

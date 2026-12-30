# Good and spoilt models to tune `eye` by: each subject whole, and once with each fault a judge names, and nothing else changed.
# tune.py puts this before each subject (subjects/*.star) and FAULT, SEED behind them.
n = tex.noise
def paint(asset, mats, fault, size, unit):
    """mats: name -> [kind, colour, dark colour, light colour]. unit: metres that one of its marks may well be."""
    out = {}
    for k, name in enumerate(sorted(mats.keys())):
        kind, color, low, high = mats[name]
        if fault == "blotch":  # one soft size over all, and nothing finer
            m = tex.mat(tex.layer(color=tex.ramp(n("smooth", unit, seed=k + 3), [low, color, high]), rough=.55 + n("smooth", unit, seed=k + 9) * .2, metal=0, grain="none"))
        elif fault == "wear":  # as it was, and the same line on every edge
            m = tex.like(kind, color=color, wear=0, dirt=.15).add(tex.layer(color=high, rough=.4, metal=0, grain="none", mask=tex.rim(unit * .11).step(.05, .3)))
        elif fault == "dark":
            m = tex.like(kind, color=color, wear=.15, dirt=.3).add(tex.layer(color="#1c1a19", multiply=True, mask=.93))
        elif fault == "even":
            m = tex.mat(tex.layer(color=tex.ramp(n("fbm", unit, rough=.7, seed=k), ["#857460", "#8c7a65"]), rough=.6, metal=0, grain="none"))
        elif fault == "enters":
            m = tex.like(kind, color=color, wear=0, dirt=0, age=0, seed=k + 1)
        elif fault == "blank":
            m = tex.mat(tex.layer(color=color, rough=.6, metal=0, grain="none"))
        elif fault == "grain" and kind in ("oak", "pine", "walnut", "wood", "weathered"):  # rings across every piece that stands
            f = tex.axis("z") * (1 / (unit * .35)) + n("fbm", unit * 2, rough=.6, seed=2) * 1.1
            m = tex.mat(tex.layer(color=tex.ramp(f.wave(1), [low, color, high]), rough=.6, metal=0, grain="none"))
        else:
            m = tex.like(kind, color=color, wear=.4, dirt=.4, age=.3, seed=k + 1)
        out[name] = m
    asset.texture(out, size=size)
    asset.done(collide="none")

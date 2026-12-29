# What lives in the sea: figures that swim, one that hangs still, and shoals whose material moves them.
# relay-art film recipes/sea.star figure=SK_Shark clip=Strike 'views=["front","side"]'

def swimmer(name, kind, clips, **more):
    f = Figure("SK_" + name)
    f.fish(kind, **more)
    for clip, how in clips:
        c = f.clip(clip, loop=clip in ("Idle", "Cruise", "Fast"))
        c.swim(clip.lower(), **how)

swimmer("Trout", "trout", [("Idle", {}), ("Cruise", {}), ("Dart", {"turn": 60})], coat="rainbow")
swimmer("Shark", "shark", [("Cruise", {}), ("Turn", {"turn": 90}), ("Strike", {})])
swimmer("Manta", "manta", [("Cruise", {})])
swimmer("Octopus", "octopus", [("Idle", {}), ("Crawl", {}), ("Fast", {})])
swimmer("Jelly", "jellyfish", [("Cruise", {})], coat="nettle", tail=1.4)

a = Asset("SM_Tuna")
a.add(world.fish("tuna"))
a.done()

for name, kind, many, form in (("Sardines", "sardine", 800, "ball"), ("Rays", "manta", 24, "ring"), ("Reef", "angelfish", 40, "school")):
    a = Asset("SM_" + name)
    a.add(world.shoal(kind, many=many, form=form))
    a.done()

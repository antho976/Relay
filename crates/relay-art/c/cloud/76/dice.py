"""The forty things, written down before the dice were thrown, and the twelve the dice took (seed: the day)."""
import random
THINGS = """an old hand-cranked coffee grinder of wood and brass
a cast-iron sewing machine, black with worn gold flowers
a bench vise with a scarred anvil face
a pair of rusted pliers, half open
a wooden smoothing plane with its iron
a brass ship's sextant in good order
a blow torch from the 1950s, brass with a soot-black nozzle
a claw hammer with a taped handle
a typewriter with round glass keys
a bakelite rotary telephone, its cord coiled
a wind-up alarm clock with two bells
a paraffin storm lantern, dented
an accordion half drawn out
a cello leaning on nothing, its bow beside it
a pair of worn leather boxing gloves tied together
a roller skate from the 1970s
a fire extinguisher, scuffed, with its hose
a fire hydrant in chipped red paint
a parking meter bent by a car
a petrol pump from the 1930s
a gumball machine half full
a child's wooden rocking horse, paint worn where hands go
a folding garden chair with striped canvas
a barber's chair of chrome and cracked red leather
a dentist's lamp on its jointed arm
a bird cage of bent wire, its door open
a mousetrap, set
a potted cactus in a cracked terracotta pot
a wicker picnic basket with its lid ajar
a cast-iron wood stove with a pot on it
a moped from the 1970s
a railway handcar with its rocking beam
a rowing boat hauled ashore, one oar in it
a one-man submarine of riveted steel
a hot air balloon's basket with burner and sandbags
a small electric forklift
a ploughshare drawn by hand, wood and iron
a diving helmet of copper and brass
a clockwork beetle the size of a shoe
an alien seed pod split open, wet inside""".splitlines()
if __name__ == "__main__":
    assert len(THINGS) == 40
    for i, k in enumerate(sorted(random.Random(20261230).sample(range(40), 12)), 1):
        print(i, THINGS[k])

# 74: a hundred odd living things, plants and places; thirty of them made by hand

Before the guide was read I wrote `ideas.txt`: a hundred, none from a list. Dice: `random.seed(74); sorted(random.sample(range(1, 101), 30))`. Made with solids, clay, curves,
meshes, textures and materials alone: no `Figure`, `forge`, `world`, `cloth`, `room`, `goods`, `vehicle`, `kit`, `folk`, `effect`, and by my own choice no `solid.form` (a ready animal).
All thirty were made once with the program as it was, each obstacle written down as it came, ten gaps closed, then twenty made again. `recipes/` holds all thirty
as they are now; `all.jpg` shows them, `then_now.jpg` seven of them before (above) and after (below), `spare.jpg` one body of clay with tufts, without `spare=` and with it.
The ten that stayed as first made are shown from their first small drafts.

## The thirty
| | idea | first time: what stood in the way | now |
|---|---|---|---|
| snail | 1. a snail whose shell is a chapel | whorls melted into one lump; eye stalks like beads | whorls apart, stalks smooth; the steeple still stands on a thin pin |
| teacups | 6. a tree that grows teacups | leaves by a formula of u and v; saucers hung in the air, for the picture's floor lies at the lowest root | leaves are strips on their twigs; the saucers lie |
| bonefish | 15. a fish that wears its bones outside | nothing | as first made |
| pine | 16. a pine tree growing upside down from a floating stone | twigs and aimed sprigs by own sums; needles BLACK, 0 pixels a metre for 1,800 sprigs | boughs, twigs and sprigs by `path.grow` and `path.at`; green |
| beetle | 17. a beetle with a cracked porcelain body, mended with gold | lines of 2 mm on white not seen, gold black on one side | lines have a mark and a colour, gold lighter |
| pomcave | 20. a cave that is the inside of a pomegranate | nothing in the form; 54 pixels a metre on 1,200 seeds | as first made: a closed body is cut into other pieces at each turn, and does not share |
| crow | 22. a crow with a lantern in its open ribs | wing feathers of clay drowned in the body, lantern burnt out, black eye on black | feathers are strips laid on the skin with `s.on()`; the wing is still dark on dark |
| seahorse | 24. a seahorse made of twisted roots | strands round a line: a frame with `vec.cross` by hand | `path.at(.., turn, off)`; a fin of leaves down the back |
| knotworm | 28. a worm that knits itself into a knot | list of radii to a function by hand, open nose | as first made |
| frog | 30. a frog with a pitcher plant for a mouth | loft sections along a bent line by hand; strokes over the eyes | sections from `path.at`, eyes spared; the lid is a plain tongue |
| coralhand | 31. a coral that grew in the shape of a hand | my eye: fingers too short; branches off lines by hand | branches off branches by `path.grow` twice |
| volcano | 35. a volcano no bigger than a stool, with a rim of moss | `.dense(.006)` refused with a count that was wrong for it; moss filled the crater | `where=` on the rim, `spare="lava"`; moss still in clumps |
| thorncage | 36. a bird cage grown from living thorns | 200 thorns turned onto their way by own `atan2`; petals by own rings | `path.at(.., out, turn, off)`; petals are strips |
| walrus | 40. a walrus with candles for tusks | brow over the eye, flames inside the wax | both seen; whiskers still a brush |
| mangrove | 41. a mangrove that walks on stilts through a puddle | leaves black in the build, 0 pixels a metre, though the quick picture showed them green; mud through the water | green, 4,097 pixels a metre, a crown |
| crocisle | 45. an island that is the back of a crocodile | 145 s of making; small on a slab of sea | less sea, eyes with pupils; the sea's edge is still a slab |
| owl | 54. an owl with an hourglass for a belly | wings of clay ragged and full of holes, strokes over eyes and beak | wings, tail are strips laid on the body, eyes spared |
| squid | 57. a squid in a bell jar with roots | nothing | as first made |
| fernrail | 58. a fern that unrolls into a stair rail | 124 pinnae aimed by hand cost most of the hour; 14 false "loose ends" | one call each; hangs under the rail, where a hand would go |
| lizard | 59. a three-legged lizard with a sail of leaves | eyes drowned by strokes; 8 false "loose ends" | eyes spared, sail with rims and ribs |
| puffer | 65. a pufferfish covered in keys of coral | nothing | as first made |
| labyrinth | 66. a stump whose rings are a labyrinth | nothing | as first made |
| peacock | 68. a peacock with a tail of hands | 36 hands turned by hand; tail thin | 75 hands, barbs, wings, in fewer sums |
| termite | 79. a termite mound cathedral | `scatter(gap=0)` refused | as first made |
| lamprey | 80. a lamprey vase with lilies | petals and stamens turned by hand | strips on `xf(way=)` |
| glacier | 87. a glacier cut open with a mammoth's leg in it | nothing | as first made |
| nautilus | 90. a nautilus with a spiral garden stair in its chambers | stair ended a third of the way (my own loop) | stair to the mouth, gardens; beds of earth still cross the walls |
| elk | 96. a six-legged elk with moss saddles | strokes narrower than `fine` refused (well said) | as first made |
| bulbstorm | 97. a bulb split open with a storm in it | 17 false "loose ends" | as first made |
| mantis | 99. a praying mantis of green blades of grass | `blade()` and `bundle()`: 45 lines of own mesh | 12 lines; feet on the ground |

## The gaps, by how many of the thirty they held up
| | gap | held up | what is there now |
|---|---|---|---|
| 1 | a leaf, petal, feather, fin was a formula of u and v, or a mesh by hand | 13 | `solid.strip(line, wide, fold, cup, twist, wave)` |
| 2 | a number along a line: lambdas with `sin(pi * ..)`, lists turned to functions | 9 | `curve([.01, .03, .004])`, for `r=`, `wide=`, `scale=`, `long=`; tubes take lists and (x, y, z, r) |
| 3 | twigs off a line, and off those | 9 | `path.grow(way, n, long, r, out, turn, rise)`; `solid.tube` and `clay.limb` take many lines |
| 4 | a part set on a line, or turned onto a way: `atan2` by hand | 8 | `path.at(way, t, out, turn, off)`, `xf(at, to= or way=)`, and `at=` takes any xf |
| 5 | pupils: two stamps, one by hand on the other side | 6 | `tex.stamp(.., both=True)` |
| 6 | feathers, scales strewn along a skin | 5 | `s.scatter(on, along=, lift=)`; `gap=0` is none |
| 7 | strokes and tufts run over eyes and beaks; `where=tex.mark("eye").invert()` did nothing, for clay's marks were not there yet | 5 | `spare="eye"`; and `where=` knows the marks |
| 8 | root to tip, middle to rim: no field for it on a thousand copies | 5 | `tex.mark("along")`, `tex.mark("across")` on strips |
| 9 | false "an end stops 2 mm from .." on tips of leaves, roots, whiskers | 3 (39 ends) | what thins out to a point is a tip; 18 others, stems of one thickness that do stop 1 to 2 mm short, are still told |
| 10 | a thousand small equal pieces: no pixel for any, so black, and only a build said so | 3, two black | they share places in the picture, up to six for each form |

Beside the ten: `.dense()` names `.remesh(edge)` where it refuses; `xf(to=)` was first a way and sent a crow's tail into the air, so a place is `to=` and a way is `way=`.

## Where I wanted my own code
The puddle's rings, the knitted line, the labyrinth's gates, the nautilus' spiral: sums, and the language did them well. For leaves, aiming and twigs it was only work; gone now.

## Met besides, and what is left
- A closed small body (a seed, a berry) is cut into other pieces wherever it is turned, so a thousand do not share: 54 pixels a metre in the pomegranate. `paint/uv.c` would have to cut one and lay the rest by it.
- `s.on()` made the whole body again for each ray: 52 of them for the owl's wings ran past the 60 s a recipe may take. MENDED (20 rays 4.0 s, now 0.37). But it still stops the recipe when a ray misses; inside a loop over a wing one has to know the body's end.
- Nothing says that an eye lies under a brow, or a flame inside wax. Only the picture shows it.
- A picture's floor lies at the lowest point: roots 2 cm under the ground lift all else into the air. `floor={"color": .., "z": 0}` helps, and is easy to miss.
- A kit of pieces under a toon or retro look stopped the program (it did before this branch too). MENDED, `make/looked.c`: a list grown in another memory than its own.
- Tufts as thick as moss on a small ring take minutes: 5,200 on the volcano's rim 269 s, 2,400 of them 107 s (beside other work on four cores).

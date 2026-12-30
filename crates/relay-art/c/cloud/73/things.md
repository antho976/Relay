# 73: a hundred odd things by hand

A hundred things no list has, written down before the guide was read; thirty of them drawn by `random.Random(73).sample(range(100), 30)` and made without one ready generator (no `Figure`, `forge`, `world`, `cloth`, `room`, `goods`, `vehicle`, `kit`, `folk`, `effect`): solids, sculpt, clay, curves, meshes, textures and materials alone. The recipes lie in `recipes/`.

## The gaps, by how many of the thirty they held up

| | What was in the way | Things | Now |
|---|---|---|---|
| 1 | Findings that are no fault: triangles "with no area" that were only small, or two in a hundred thousand; "off the middle" of studs round a dial; "seg=" said of a sheet, which has none | 22 | mended in `check/`, `forge/loose.c`: small faces are no longer told as having no area, fewer than one in 2,000 are let be, off the middle wants all to have slid one way, and `coarse` names what makes that thing rounder |
| 2 | One solid put there many times (keys, links, petals, gears, forks) is laid out, baked and painted each for itself: little is left for each | 12 | new: `a.texture(.., alike=True or ["Key"])`. One to four of each shape are painted, the rest show those |
| 3 | Frames: a thing that looks along a way, or stands on a line. `atan2` by hand in 8 recipes, own frame functions in 9 | 11 | new: `xf(at, x=, y=, z=)`, `.x .y .z` of any xf, `path.frames(pts, n or every)` |
| 4 | The wall of what is turned (cup, bottle, bell, shade): its outline there and back by hand | 9 | new: `wall=` on `a.lathe` and `solid.lathe`; below 0 it grows outward |
| 5 | `s.on(..)` took 27 ms a ray on a solid of 150,000 triangles, and stopped the recipe where it met nothing | 7 | a tree is kept from the second ask on: 200 rays at 121,776 triangles took 14.5 s and take 0.8; 1,000 ran past 55 s and take 1.1; new: `miss=None` |
| 6 | "Over budget" named the three largest single solids, not the line that put 190 there | 7 | mended: `solid at line 55, 190 of them, 81262 (.fewer(tris=266))` |
| 7 | Loose things (keys in a drawer, gears in a glass, coins, hay): places thrown by dice stick through walls or hang in the air | 6 | widened: `physics.pile`, `drop` and `scatter` take solids and answer `[(which, xf), ..]`, `on=` what they fall into. Kept on the shelf |
| 8 | `m=xf(..)` was refused by half of an asset's shapes | 5 | mended: box, sheet, lathe, tube, bolt, hull and ply take it |
| 9 | A sheet with walls under 3 mm did not close: its own unasked bevel is wider than the wall. One whose outline crosses itself was taken without a word and refused 20 lines on | 4 | mended: the bevel gives way to the wall; a warning names the crossing and where it is |
| 10 | Reasons that were not the reason: a list refused as "should be a list or tuple, not list" when the memory was full | 1 | mended in `star/host.c` |
| | **Not mended** | | |
| 11 | A part comes out through another (keys through a drawer's front, a pawn's hand beside its horn): no finding says so | 5 | |
| 12 | Text: how wide it comes is not known before, and a stamp 0.2 mm under a thin label lands on its back, both without a word | 4 | |
| 13 | "Unfastened" advises `forge`, whatever the thing is | 9 | |
| 14 | `thicken()` on a bent skin folds where its bend is tighter than the wall, and goes the other way for the other order of u and v; no word | 3 | |
| 15 | `done(tris=)` thins only what is sculpted; a prop of many solids has to be thinned line by line | 5 | the message of 6 says by how much |
| 16 | The memory running out (13.4 GB, killed twice) names no line. It was clay teeth without `fine=`, put there 37 times | 1 | |
| 17 | A material's name decides against what is said: "Amber" with `glass=1` is drawn clouded | 1 | `render/material.c`, not mine to touch |
| 18 | A box between two points that lean (`a.span` is upright only) | 3 | `xf(x=)` makes it one line |

## What it came to

The thirty hold 2,675 lines and 3.92 million triangles, all within 200,000 each. It took 245 calls of the tool and 100 minutes of its time, 51 of the calls refused or stopped.

| | Before | After |
|---|---|---|
| Hourglass: recipe, build, pixels a metre | 89 lines, 45 s, 499 | 60 lines, 25 s, 7,453 |
| Oil can with a tail of files, pixels a metre | 1,890, 259,096 triangles | 4,340, 196,070 triangles |
| Safe full of hay (1,250 rays) | never done, stopped after 290 s | 34 s |
| Clock: keys in its drawer | 64, two through the front | 96, all inside |

![thirty](thirty.jpg)

The hourglass before and after; the ring of a medal of `recipes/saint.star` before and after: its hole was closed over, and nobody was told.

![hourglass](hourglass_before_after.jpg)

![ring](ring_before_after.jpg)

`74.md` came upon some of the same, on its own branch.

## The thirty

| | Lines | Triangles | Pixels a metre | Still wrong |
|---|---|---|---|---|
| 3. a crane built from cutlery | 111 | 112,574 | 1504 | the knives of the jib are white and flat and hardly read as knives |
| 4. a throne of roots and radios | 142 | 197,368 | 475 | from afar the bark looks like camouflage |
| 8. a typewriter whose keys are teeth | 94 | 103,968 | 1747 | the maker's name is hidden behind the bone |
| 10. a birdcage shaped like a lighthouse | 101 | 99,586 | 1570 | the red bands hide the bird |
| 15. a diving helmet used as a flower pot | 108 | 188,078 | 1361 | some bolts are all black: they show the one that lay in the dirt |
| 16. a grandfather clock with a birdhouse on top and a drawer of keys | 114 | 139,836 | 566 | the glass of the trunk is nearly black |
| 24. a scale that weighs a feather against a moon | 89 | 147,940 | 2862 | the feather is stiff and sticks out of its pan |
| 26. a hand mirror framed by a biting eel | 79 | 92,660 | 4750 | jaw and tail run into each other where it bites |
| 33. a music box with a cactus instead of a dancer | 98 | 66,378 | 2603 | the skirt is as regular as folded paper |
| 36. an hourglass filled with tiny gears | 60 | 198,208 | 7453 | the heap shows through the glass foot |
| 39. a fire hydrant wearing a stone wig | 76 | 174,222 | 955 | the wig breaks up into spots on its crown |
| 46. a submarine made from a pickle jar | 101 | 96,190 | 4114 | a brass hoop lies over the last letters of the label |
| 52. a chandelier of upside down wine bottles and bicycle chain | 82 | 197,464 | 1837 | bulbs and bottle necks run into one light |
| 53. a camera on three crab legs | 94 | 138,050 | 2120 | the bellows hardly show their folds |
| 54. a book bound in brick, half open, with stairs going down inside | 108 | 129,458 | 391 | the print is too small to read, the stones inside are smeared |
| 55. a table held up by a stack of teacups | 81 | 161,518 | 1039 | the edge of the top has corners, the crackle on the cups is too large |
| 56. a mask made of a split pumpkin and piano keys | 85 | 96,510 | 3372 | the teeth hang before the mouth, not in it |
| 58. a lamp made of a trumpet and a kneeling pawn | 69 | 99,388 | 3718 | it has no face and no fingers |
| 60. a key with a whole castle for its bit | 83 | 69,932 | 10993 | the castle is so small that it is lost from afar |
| 62. a snow globe with a volcano inside | 98 | 188,818 | 5257 | the crater's rim is ragged where the skin was thickened |
| 63. a windmill whose sails are playing cards | 112 | 76,916 | 1152 | the clubs on the cards came out as lilies |
| 64. a spinning top made of a stack of coins | 68 | 141,200 | 4215 | the letters on the top coins are blots |
| 65. a shield that is a giant button sewn with rope | 63 | 124,686 | 1190 | the planks hardly show as planks |
| 67. a telephone in a block of ice | 92 | 88,188 | 4325 | black patches where the ice bends the telephone's picture |
| 71. a perfume bottle with a dragon's tail wound round it for a stopper | 91 | 100,552 | 5145 | the dragon's head cannot be found from the front |
| 72. a weather vane with a frying pan and an egg | 69 | 125,048 | 3505 | the hen stands beside the post, not on it |
| 73. a gallows for a coat, that is a coat stand like a gibbet of antlers | 69 | 156,346 | 844 | the antlers look a little like branches |
| 76. a safe with a porthole door and a hay stuffing coming out | 96 | 168,749 | 249 | under the straw the heap is as smooth as mud |
| 95. a metronome with an axe for a pendulum | 71 | 49,058 | 3630 | the notches stick out and are not cut in; dirt blots its figures |
| 98. an oil can with a peacock's tail of files | 71 | 196,070 | 4340 | the nut at the neck is larger than meant |

## The hundred

As they were written, before the guide was read. Bold: made.

1. a clock made of bones, its pendulum a jaw
2. a suitcase that is also an aquarium
3. **a crane built from cutlery**
4. **a throne of roots and radios**
5. a lantern whose cage is a ribcage with a candle for a heart
6. a teapot shaped like a snail, the spout its neck
7. a chess set where the knight is a kettle
8. **a typewriter whose keys are teeth**
9. a violin with a lobster claw for a scroll
10. **a birdcage shaped like a lighthouse**
11. a gramophone whose horn is a giant lily
12. a wheelbarrow made from half a wine barrel and a tricycle
13. a crown of melted candles
14. a bathtub on four chicken feet
15. **a diving helmet used as a flower pot**
16. **a grandfather clock with a birdhouse on top and a drawer of keys**
17. a walking stick that is a closed umbrella that is a telescope
18. a sewing machine that sews chain
19. a pocket watch the size of a manhole cover, open, with a town for its works
20. an accordion between two gravestones
21. a mailbox made from an old outboard motor
22. a boot with a door, windows and a chimney
23. a stove shaped like a sitting toad
24. **a scale that weighs a feather against a moon**
25. a ship in a light bulb
26. **a hand mirror framed by a biting eel**
27. a bicycle whose wheels are cheese wheels
28. a street lamp bent over and tied in a knot
29. a guillotine for baguettes
30. a cannon that is a rolled carpet
31. a chair whose back is a giant comb
32. a padlock with a keyhole shaped like a man and a moustache for a shackle
33. **a music box with a cactus instead of a dancer**
34. a samovar with six arms holding cups
35. a helmet made from a turtle shell and spoons
36. **an hourglass filled with tiny gears**
37. a bell cast as a pear, with a leaf to pull
38. a radio carved into a loaf of bread
39. **a fire hydrant wearing a stone wig**
40. a globe that is peeled like an orange
41. a harp strung on a moose antler
42. a pistol made of plumbing pipe that shoots corks
43. a dentist's lamp made from sunflowers of brass
44. a coffin with roller skates
45. a vending machine for eggs, made of wood and rope
46. **a submarine made from a pickle jar**
47. a set of bagpipes made of a teapot
48. a sundial on the back of a stone tortoise
49. a stapler with crocodile jaws
50. a barometer in the shape of a church organ
51. a rocking horse that is a rocking anvil
52. **a chandelier of upside down wine bottles and bicycle chain**
53. **a camera on three crab legs**
54. **a book bound in brick, half open, with stairs going down inside**
55. **a table held up by a stack of teacups**
56. **a mask made of a split pumpkin and piano keys**
57. a cash register that is a beehive
58. **a lamp made of a trumpet and a kneeling pawn**
59. a pair of scissors with swan necks for handles
60. **a key with a whole castle for its bit**
61. an anchor made of driftwood and telephone receivers
62. **a snow globe with a volcano inside**
63. **a windmill whose sails are playing cards**
64. **a spinning top made of a stack of coins**
65. **a shield that is a giant button sewn with rope**
66. a jewellery box like a clam with drawers in the shell
67. **a telephone in a block of ice**
68. a bird feeder made of a film projector
69. a drum with a manhole cover for a skin
70. a totem of three toasters
71. **a perfume bottle with a dragon's tail wound round it for a stopper**
72. **a weather vane with a frying pan and an egg**
73. **a gallows for a coat, that is a coat stand like a gibbet of antlers**
74. a boat made of a grand piano's lid and oil drums
75. a pepper mill in the shape of a lighthouse with a spiral of barnacles
76. **a safe with a porthole door and a hay stuffing coming out**
77. an alarm clock with ladder legs climbing out of a soup tin
78. a well whose bucket is a skull and whose roof is an open book
79. a street organ with a cannon's wheels
80. a fountain pen that is a rocket with fins
81. a toolbox whose handle is a sleeping cat of iron
82. a trophy cup with ears that are real ears
83. a sledge made of whale ribs and tennis rackets
84. a cuckoo clock in a tree stump with an axe still in it
85. a mousetrap made as a small theatre with a curtain
86. an umbrella stand made from an elephant's trunk of clay pipe
87. a hot air balloon whose basket is a colander
88. a mortar and pestle carved from a meteorite with gold in the cracks
89. a park bench made of a giant zip
90. a periscope growing out of a flower bulb
91. a set of false teeth as a bear trap
92. a kneeling stool with a cushion of nails
93. a wine press driven by a ship's wheel
94. a rope bridge winch made of a spool and two giant forks
95. **a metronome with an axe for a pendulum**
96. a saddle on a cannon barrel
97. a lava lamp in a rusty rocket stage
98. **an oil can with a peacock's tail of files**
99. a doorknocker of a moth holding a ring
100. a candlestick that is a stack of dice in a claw

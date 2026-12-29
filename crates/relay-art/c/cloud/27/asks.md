# A hundred asks: shooters, science fiction, modern day

Written before `spec`, `c/told/` or any other part of the guide was read, only `CLOUD.md`.

Each was then taken through the tool as an agent would, up to a picture, and judged by the picture: **83 good, 16 made but poor, 1 not possible**. 17 of the good ones
are so only since the ten gaps below were mended; the number in brackets says which.

1. Light that changes: `material(live="blink"|"strobe"|"pulse"|"flicker"|[(second, how bright)], every=, late=)`
2. A picture of your own on a thing: `tex.picture(path, at, size, glow=)`
3. Letters painted on, round a barrel or over a dent: `tex.stamp(at, size, text=)`
4. A gun's flash: `effect("Flash", "muzzle")`
5. Holograms and shield nets: `tex.hologram(color, line=, cells=)`
6. Wire fences: `world.fence("chainlink"|"barbed")`
7. A helmet of today: `f.helmet("combat")`
8. What goes on a gun, by itself: `forge.fitting("scope"|"reddot"|"silencer"|"foregrip"|"bipod"|"torch")`
9. Breaking from where it was hit: `shatter(n, at=)`
10. A sheet with round ends (`rr()` with r half its side) cuts and joins; it was refused as "not closed"

## Weapons and what they fire
1. A pump shotgun, realistic, with a worn wooden stock. **Good**: `f.gun("shotgun")`, the stock worn
2. An assault rifle with a red dot you can actually look through. **Good**: `fit=["reddot"]`, one looks through it
3. A sniper rifle where the bolt moves and a shell comes out. **Good**: clips "fire", "reload" and "inspect"
4. The same rifle in five rarities, white to orange, each fancier than the last. **Good**: colour and fittings by rarity; fancier parts are up to the recipe
5. A rocket launcher with the rocket as its own piece. **Good**: launcher and rocket apart
6. A minigun whose barrels spin. **Good**: built by hand from solids, the barrels on a bone
7. A sci-fi hand cannon with glowing parts that pulse. **Good**: **mended (1)**: `live="pulse"`
8. A silencer, a flashlight, a laser sight and a long scope, each to clip on a gun. **Good**: **mended (8)**: `forge.fitting()`; the laser sight is still built by hand
9. A frag grenade with a pin that pulls out. **Good**: the pin and the lever on bones
10. A smoke grenade and the smoke it makes. **Good**: smoke by `smoke=` in a picture; for a game it is an effect
11. A claymore on its little legs. **Good**: **mended (3)**: letters painted round its face
12. A sticky bomb with a blinking light and a countdown on it. **Poor**: the light blinks now (1); the number stands still: there is no counting display, a game has to write it
13. A combat knife, a tactical axe and a police baton. **Good**
14. Bullets in every caliber, loose, in a box and in a belt. **Good**: loose and in a belt; the box is 19
15. A bow for a sci-fi game that folds out. **Poor**: `forge.bow()` knows bows of wood and horn: no riser, no cams, and none folds
16. An energy sword with a glowing blade. **Good**
17. A riot shield with a window you see through. **Good**: by hand
18. A muzzle flash, tracers and an impact with sparks. **Good**: **mended (4)**: `effect("Flash", "muzzle")`; tracer a beam, impact a small explosion

## Loot, pickups and gear
19. An ammo crate that opens, with the ammo inside. **Good**
20. A loot chest that opens with light coming out, Destiny style. **Good**
21. A weapon vending machine like in Borderlands, with a lit screen. **Good**: the screen is written with solid.text(); a picture works now too (2)
22. A medkit, a syringe and a bandage. **Good**
23. A shield battery that glows with how full it is. **Good**: three heights, three parts: one that fills is a bone or your game
24. A keycard, and the reader on the wall that goes red to green. **Good**: **mended (1)**: two lamps by steps of time; your game switches them on a card
25. Dog tags on a chain. **Good**
26. A backpack in three sizes with straps that look right. **Good**: the straps by hand
27. A military radio with an antenna and a small screen. **Good**
28. A gas mask you can wear, with glass eyes. **Poor**: no gas mask: `f.mask()` gives a half mask, filters and round eye glasses have to be hung on it by hand and sit badly
29. Night vision goggles that flip up on a helmet. **Good**: **mended (7)**: on the combat helmet, the goggles by hand on a bone that flips
30. An airdrop crate with a parachute. **Good**: the parachute stands still, no cloth sim of it
31. An engram, a glowing many-sided gem that turns in the air. **Poor**: glass over a bright core washes out to a ball: the facets are not seen. It turns

## People and who you fight
32. A modern soldier with plate carrier, pouches and helmet. **Poor**: helmet, camouflage, boots and gloves are right (7); the plate carrier is a flat patch with pouches that hardly shows: nothing makes a vest with plates, straps and MOLLE
33. A SWAT officer with a shield. **Poor**: helmet (7), pads and gloves; the shield in the hand is a knight's, vest as in 32
34. A space marine in heavy powered armour. **Poor**: a blue knight: `f.armor()` is of 1400, there is no thick powered plate, no big pauldron, no backpack
35. A hazmat suit with a clear visor. **Good**
36. A space suit with a gold visor. **Good**
37. A bandit with a mask, mismatched armour and spikes. **Good**: mask fair
38. A hacker girl in a hoodie with neon hair. **Poor**: a jacket with a hood that is open in front, no pullover hoodie with a pouch; the hair is right
39. An office worker in a suit, a doctor in a coat, a mechanic in overalls. **Good**: the overalls are trousers with braces
40. An alien soldier with four arms. **Good**: the lower arms are plain and have no fingers of their own
41. A small drone that hovers and shoots. **Good**
42. A robot soldier, lean, with one red eye. **Good**: a red bar, not one round eye
43. A big walking mech you can climb into. **Good**
44. A robot dog like the real ones. **Good**: built by hand with legs that step: `f.robot()` has no four-legged one
45. An android with half its face missing and metal under it. **Poor**: a metal plate on the cheek; skin cannot be cut open to show what lies under it
46. A sentry turret that folds out of its box and tracks you. **Good**: a clip opens it, one turns it; following you is the game's
47. A sniper in a ghillie suit. **Poor**: hood and jacket; the strips and leaves of a ghillie are not there, `cloth` has no such fringe over a body
48. A cloak like a Destiny Hunter's that moves when they run. **Good**
49. A soldier taking cover, reloading, throwing a grenade. **Good**: the clips are right (cover, reload, throw)
50. A dead body that falls right on stairs, a ragdoll. **Good**: it lies over the steps as they are

## Science fiction things
51. A hologram map on a table. **Good**: **mended (5)**: `tex.hologram()`
52. A holographic person standing on a projector, flickering. **Good**: **mended (5, 1)**; a Figure needs `.add(tex.layer(alpha=1))`, see 27.md
53. A sliding sci-fi door with lights that opens in two halves. **Good**
54. An airlock with two doors and a wheel to turn. **Good**: the second door is the same again
55. A force field that ripples across a doorway. **Poor**: a net of cells that flickers (5); it does not ripple, nothing paints a wave that runs
56. A stasis pod with someone inside behind frosted glass. **Good**: a dim shape behind the glass: `rough=.22`; `like="frosted"` hides all
57. A cockpit with buttons, sticks and screens, seen from the pilot's seat. **Poor**: four lit screens and a dark tub: no stick, no buttons, no seat belts, and nothing says how to look from the seat
58. A small fighter ship with landing gear that folds. **Good**: the gear folds in its clip
59. A big space station seen from far away with lit windows. **Good**
60. A reactor core with spinning rings and a glowing middle. **Good**
61. A teleporter pad that lights up. **Good**
62. A portal you see another place through. **Not possible**: a flat picture in a ring (2), the same from every side; a real one is made in the engine
63. A server room with racks and blinking lights. **Good**
64. A control desk with working-looking screens that show graphs. **Good**: **mended (2)**: your picture of a graph on each screen, lit
65. Alien plants that glow at night. **Good**
66. An alien egg that opens, wet and gross. **Good**: fair
67. A crashed spaceship half buried in sand. **Good**
68. A planet with clouds and rings for the sky. **Good**: as a thing, not as a sky
69. A gravity lift, a beam of light that carries you up. **Good**: fair
70. A hover bike with no wheels. **Good**: by hand, plain
71. A space colony greenhouse dome with plants inside. **Good**: the glass must be a shell: a solid ball of it is black
72. A corridor of a space ship with pipes, vents and floor lights. **Good**

## Modern day, streets and rooms
73. A neon sign that flickers and says OPEN. **Good**: **mended (1)**: `material("Neon", like="neon", live="flicker")`
74. A burning car with smoke and fire. **Good**
75. A police car with lights that flash. **Good**: the light bar by hand; the two take turns
76. A pickup truck with a machine gun on the back. **Good**: the gun by hand
77. A shot-up car with broken windows and flat tyres. **Poor**: a wreck, burnt or crashed: no bullet holes, no flat tyres
78. A traffic light that changes, a stop sign and a street lamp. **Good**: **mended (1)**: by steps of time
79. A gas station at night with pumps and a shop. **Good**
80. A subway station with a platform and tiles. **Good**
81. A chain-link fence with a hole cut in it and barbed wire on top. **Good**: **mended (6)**: `world.fence("chainlink")`, cut like any solid
82. A concrete barrier, sandbags and a tank trap. **Good**
83. A dumpster with a lid that opens, trash bags around it. **Good**
84. An ATM, a parking meter and a fire hydrant. **Good**: the meter is plain
85. A soda machine that lights up, with cans behind the glass. **Good**
86. A laptop that opens with a screen that's on. **Good**: **mended (2)**
87. A smartphone with a cracked screen. **Good**: **mended (2)**: the cracks are painted over the lit picture
88. An office with desks, chairs, monitors and a whiteboard. **Poor**: `room.whole("office")` is a detective's of 1950: wood, a tube screen, no row of desks, no whiteboard
89. A shipping container with doors that open, in five colours, stacked in a yard. **Good**
90. An elevator that opens, with buttons and a floor number. **Good**
91. A window that breaks into shards when shot. **Good**: **mended (9)**: `shatter(at=)`, small pieces round the hit
92. A wall that breaks open with bricks and rebar sticking out. **Good**
93. A red barrel that explodes. **Good**
94. A billboard with an ad on it that I choose the picture for. **Good**: **mended (2)**: `tex.picture()`
95. A security camera that turns side to side. **Good**
96. A rooftop with vents, a water tank and satellite dishes. **Good**
97. A swimming pool with real looking water. **Poor**: the pool is right; its water stays dark and streaked even with `ripple=.12`, one does not see the tiles through it, and `world.water()` makes none without land
98. A bombed out city street with rubble and a crater. **Poor**: ruins, a wreck and smoke; the houses are old ones with shutters: no modern block, no kerb, no lane markings
99. A shooting range with targets that pop up and fall when hit. **Good**: the targets fall in a clip
100. A flag on a pole that waves, with my own logo on it. **Good**: **mended (2)**: your logo; it waves by bones, not by wind

## The worst that is left, for shooters first
1. Modern gear on a body: a plate carrier with pouches (32, 33), powered armour (34), a gas mask (28), a ghillie suit (47), a hoodie (38). `f.armor()` is of 1400.
2. Modern buildings and rooms: blocks with flat roofs and big panes, kerbs and lane markings (98), an office of today (88).
3. Damage by bullets: holes in metal and glass, flat tyres (77), skin torn open over metal (45).
4. Things that run over a surface: a ripple (55), a display that counts (12), still water in a basin (97).
5. A cockpit worth looking at from inside (57).

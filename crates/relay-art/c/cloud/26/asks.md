# 100 asks for a fantasy role playing game, and what came of them

The asks stood in this file before any of the tool's guide was read (commit d487f05). Then each was taken through the tool as an agent would, to a picture:
`recipes/001.star` to `100.star`, `relay-art render recipes/001.star name=r`. The first word is the verdict with the tool as it was on art-c-cloud2, the
second with this branch. **good**: could go into a game, or needs only taste. **poor**: made, and one sees what is wrong. **no**: refused, or not to be had.
Two turned good by asking otherwise and not by a mending: 80 and 92.

|      | good | poor | no |
|------|------|------|----|
| before | 63 | 25 | 12 |
| now    | 80 | 17 | 3 |

"As 16" is one fault that spoilt six asks: the guide said `tex.stamp(.., dir=p.out)`, and a stamp pressed the way the skin looks paints nothing and says nothing.


## People
1. A knight in full plate armour with a helmet whose visor opens and shuts
   **good**: `f.armor("full")`, the armet's visor is a bone with its own clip
2. An old wizard with a long white beard, a robe to the floor and a pointed hat
   **poor, now good**: a "dress" stood in for the robe and showed his shoulders; now `cloth.wear("robe")`. The hat (`f.hat("witch")`) is refused at export: one sees through its band over the brow
3. A dwarf blacksmith with a leather apron and burnt arms
   **good**: apron, burnt skin by `f.stain`, beard
4. An elf archer with long pointed ears, a quiver on the back and a hood
   **poor, now good**: the guide knew the quiver at the belt only; `tilt=-30, at="spine_05:.4@180"` and an `f.strap()` put it on the back. Said there now
5. A goblin: small, green, big nose, big ears, bad teeth
   **good**: kind "goblin", ragged vest and shorts
6. A troll or ogre three times as big as a man, fat belly, tusks, a club
   **no, now good**: trousers on a body of 5.2 m were refused ("a step of 0.01 m is too small"). The cloth's grid grows with the body now. The export still wants `accept=` for 11 mm of cloth in the seat: the limit is 3 mm for a giant too
7. A skeleton warrior: only bones, rusty sword, bits of armour
   **no, now good**: no skeleton at all. Now `f.bones()`: armour, trousers and helmet still fit the body it had. A breastplate over trousers is refused at export (they poke through), so he wears shoulder and arm pieces
8. A zombie peasant in torn clothes
   **poor**: dead skin, wounds and blood are good; `torn=1` hardly tears a shirt: nicks at the hem, no holes
9. A vampire lord with a cape with a high collar
   **poor**: cape hangs well, but `cloth.cape` has no stiff high collar: a low fold stands behind the neck
10. A necromancer in a hood where you can't see the face, only two glowing eyes
   **good**: black cowl and robe, two glowing eyes
11. A barmaid carrying three mugs
   **good, now poor**: the three mugs hang at the hand, the fingers do not go through the handles: no hold for a thing that is no weapon but by `f.grip` alone
12. A king on his throne, with crown, ermine cloak and sceptre
   **poor**: robe, cape, crown, sceptre, throne; sitting down the knees come through a long robe, whose cloth does not give way to `c.go("sit")`; the ermine is a white scarf
13. A plague doctor with the beak mask
   **good**: beak by clay, coat, cowl, hat
14. A bard who plays a lute
   **poor**: clothes and lute good; the hands do not find neck and strings of a thing worn on the chest: `c.grip()` takes only what stands in a scene
15. A kid beggar sitting on the ground holding out a hand
   **good**: sits, one hand held out, patched shirt
16. A town guard with halberd and a tabard with the town's coat of arms
   **poor, now good**: the coat of arms was not there: no lion, and `tex.stamp(dir=p.out)` as the guide said it paints nothing
17. A paladin whose armour glows with golden runes
   **good**: engraved borders that glow. A cape over full plate was not done after ten minutes, so he has none
18. An orc warlord with war paint, shoulder spikes and a two-handed axe
   **good**: war paint, spiked shoulder plates, axe in both hands
19. A mermaid or naga: human on top, a long tail below
   **no, now good**: no body without legs. Now `f.human(without="legs")`, a tail of its own bones, `f.wear("Scale", ..)` over it
20. A centaur
   **poor**: a man's trunk can be put on a horse, whose own head is still there: a beast has no `without=`. Belongs to number 34
21. A minotaur
   **no, now poor**: kinds "ogre" and "troll" fail with `without="head"`; a plain man with a clay bull's head works. The head is stiff, has no mouth, and the axe goes through a horn
22. A fairy with see-through wings, the size of a hand
   **good**: full size, `scale=` in the level. Wings of `solid.sheet`: a clay flap thinner than its grid comes out as a comb, without a word
23. A witch riding a broom
   **poor**: rides, hat and dress good; the hands reach the stick only when `c.grip()` folds her over it; the hat as in 2

## Creatures
24. A mimic: a chest that opens and has teeth and a tongue
   **poor, now good**: teeth, tongue, lid on a hinge; its eyes were painted by a stamp that did nothing (as 16)
25. A dragon that breathes fire, and lies asleep on a pile of gold
   **good**: stream of fire from the mouth, a clip that lies down on 5000 coins
26. A ghost you can see through that floats and fades out at the bottom
   **poor, now good**: a sheer figure with a picture was cut out hard at half; now it fades
27. A stone golem with moss and glowing cracks
   **good**: rocks on a biped, glowing cracks
28. A living tree (treant) that walks
   **good**: bark body, crown of leaves, walks
29. A giant spider with egg sacs and webs
   **no**: only the spider robot; legs and body of a real one by hand. Belongs to number 32
30. A slime you can see through with a skull inside
   **good**: glass clay, skull inside, bubbles
31. A fire elemental: a body made of flames
   **good**: effect "flames" on a figure of ember
32. A griffin
   **poor**: a lion with a mane; `wings=1` gives it none here and an eagle's head does not go on it. Belongs to numbers 30 and 34
33. A three-headed dog
   **poor**: three heads that move, but the two added ones are clay without a coat. Belongs to number 34
34. A hydra with five heads that move apart from each other
   **no**: one neck is all a beast has, .6 of the usual the shortest. Belongs to number 33
35. A floating eye monster with small eyes on stalks
   **good**: the best of the creatures: `f.egg`, `f.eye`, `f.maw`, stalks of bones
36. A phoenix
   **good**: eagle of ember, flames along the wings
37. A unicorn with a horn that shines
   **good**: `f.horn` that glows; the coat looks rough near
38. A gargoyle that sits as a statue and wakes up
   **good**: stone man with wings, a clip from crouch to flight
39. A horse with armour and saddle that a knight rides, with a gallop
   **no**: no plate, saddle or bridle fits a beast ("it finds hardly any of spine_03"). Belongs to number 34
40. A swarm of bats
   **good**: 60 of them from one asset; wings of `solid.sheet`
41. A pet: a tiny dragon that sits on the shoulder
   **good**: kind "dragon" of 25 cm beside the head; that it goes with the shoulder is for the engine (a socket)

## Weapons, armour, things you hold
42. A magic sword with runes that light up along the blade
   **good**: runes along the blade that glow; one after the other by a material number in the engine
43. The same sword in five rarities, from rusty to legendary
   **poor, now good**: `forge.paint` took every weapon but a sword. Now trim, leather, engraving, wear, rust; `trim="gold"` gilds guard and pommel
44. A wizard's staff with a crystal that floats above it
   **good**: gnarled staff, crystal floats and turns
45. A bow whose string pulls back with an arrow on it
   **good**: `forge.moving(forge.bow())` with an arrow on it
46. A shield with a lion painted on it, dented and scratched
   **no, now good**: no lion to be had but by drawing its outline. Now `tex.stamp(.., "lion")` and eleven more
47. A flail with a chain that swings
   **good**: chain and head swing by springs
48. A crossbow that loads
   **good**: string, nut and bolt move
49. A spell book whose pages turn
   **good**: the leaf bends as it turns; what is written on it stays plain
50. A set of armour in pieces: helmet, chest, gloves, boots, legs, that go on any character
   **good**: the same pieces on a tall man and a dwarf
51. A ring and an amulet with gems, seen close in the inventory
   **good**: cut stone in claws; band and stone, no fine work on the band
52. A torch you hold, with a flame that flickers and gives light
   **good**: flame and light
53. A round Viking shield and a bearded axe
   **good**: painted boards that peel, bearded axe
54. A dagger that drips poison
   **good**: lay it flat for `a.spill()`: on a blade that stands the runs fall past it to the grip

## Items and props
55. Health, mana and stamina potions: glass bottles, liquid inside that you can see and that glows
   **good**: glass, liquid with a surface, cork
56. A treasure chest that opens, full of gold and gems
   **good**: `forge.chest`, lid on a hinge, coins and gems
57. A pile of gold coins, and single coins with a king's head
   **poor, now good**: bare discs before; now crown and lily struck on them. A king's head in profile has to be your own outline
58. A set of 20 inventory icons all in the same style
   **poor**: eight weapons in one picture, each by its own size; nothing that frames them alike. Belongs to number 49
59. A treasure map on old paper, rolled up and unrolled
   **poor, now good**: lines and cross were painted by stamps that did nothing (as 16); drawn now, flat and rolled
60. A wax-sealed letter
   **good**: folded paper, wax with a star pressed in
61. A quest board with notes pinned on it
   **good**: roof, boards, notes with pins; no writing on the notes
62. A cauldron with green bubbling liquid and steam
   **good**: bubbles and steam
63. An alchemist's table full of glass things, herbs, candles, a skull
   **good**: `room.table` with its things and `room.things("glassware")`
64. An anvil, forge with glowing coals and bellows that move
   **poor**: anvil good; coals are one glowing slab of pink, bellows two boards with no leather between (cloth between two moving parts is not to be had)
65. Candles with melted wax, in three lengths, lit and unlit
   **good**: three lengths, runs of wax, two flames
66. A crystal ball with mist that moves inside
   **poor**: ball and foot good; smoke inside glass is not seen in the picture
67. A set of keys: iron, silver, gold, skeleton key
   **good**: four keys, the skull one the best
68. Barrels, crates, sacks that break into pieces when hit
   **no, now good**: `shatter()` refused barrel, crate, sack, chest and cart ("a part is not closed"). They break now
69. A cart full of hay and a broken wheel next to it
   **good**: cart, hay, broken wheel
70. A gallows and a pillory in the town square
   **good**: platform, noose, pillory
71. Banners and flags of four factions that wave in the wind
   **poor, now good**: cloth waves; the four emblems were not there (as 16 and 46)
72. A lootable corpse, a skeleton lying in chains against a wall
   **no, now good**: as 7: `f.bones()`, sat against the wall by `c.go("sit")`
73. A signpost with arms that point to villages, with the names written on it
   **good**: carved letters; measure them, a long name runs off the board without a word
74. A set of herbs and mushrooms to gather, some glow
   **good**: fern, mushrooms that glow, flowers, moss: small choice of kinds
75. An ore vein with crystals sticking out of the rock
   **good**: rock, veins, crystals

## Places and buildings
76. A tavern inside: bar, tables, fireplace, stairs, mugs, candles
   **good**: `room.whole("tavern")`: fire, tables, mugs, banner; no stairs in it
77. A village well with a rope that goes down with a bucket
   **good**: rope and bucket go down by a clip
78. A medieval village with ten houses that are all different
   **good**: ten houses of `world.house` on a green
79. A castle with walls you can walk on, towers, a gate with a drawbridge and a portcullis that go up and down
   **good**: castle of `world.castle`; bridge and portcullis are by hand, each a bone
80. A market with stalls: fish, bread, cloth, weapons
   **no, now good**: four stalls with every loaf and fish in them took 8.5 GB and were killed; goods as one asset each, put many times, are done in two minutes
81. A dungeon cell with bars, straw and a door that opens
   **good**: `room.whole("cell")`
82. A spiral staircase in a tower
   **good**: cut open to see it; steps stand well
83. A ruined temple with broken pillars, overgrown with ivy
   **good**: `world.ruin`, ivy
84. A wizard's tower that leans, with a round window and books everywhere
   **good**: leans, lit windows; the books inside are `room` shelves
85. A windmill whose sails turn, and a water mill whose wheel turns
   **good**: both turn
86. A graveyard at night with tilted stones, a crypt, dead trees and fog
   **good**: night, bent stones, dead trees; fog is thin
87. An elven city in the trees with bridges between them
   **poor**: trees good, houses are cones on plates, bridges thin lines. Belongs to number 40
88. A dwarven hall underground with giant statues and lava
   **poor**: hall and lava good, the giant statues are lumps in the dark: a human made as stone loses its face
89. A stone circle that lights up at night
   **poor, now good**: signs on the stones were painted by stamps that did nothing (as 16); they glow now
90. A cathedral with stained glass windows that throw colours on the floor
   **poor**: light falls through in colour, but a window has one colour of glass only, and there are slits over the arches
91. A harbour with a wooden sailing ship
   **good**: ship under sail, sea, sunset, pier
92. A secret door behind a bookcase that slides open
   **no, now good**: a room's piece goes in no Figure ("add() needs `mat`"); it slides as a physics clip, `s.slide()`
93. A tent camp of an army with campfire, weapon racks and a palisade
   **poor**: tents and fire good; the palisade is red and thin as reeds
94. A floating island with a waterfall that falls off the edge
   **good**: trees, turf, fall

## Magic, traps and moves
95. A portal: a ring of stone with swirling energy in it
   **good**: ring with glowing cracks, effect "portal"
96. Magic effects: a fireball, a healing circle on the ground, a lightning strike
   **good**: fireball, circle, bolt
97. Traps: spikes that shoot out of the floor, a swinging blade, a pressure plate
   **good**: spikes, blade and plate each with a clip
98. Fighting moves for one-handed sword and shield: three attacks in a chain, block, get hit, die
   **good**: `c.strike`, `c.block`, `c.hit`, `c.fall`; the shield hides the man in all three pictures
99. A mage casting a spell with both hands, and a bard's bow to the crowd
   **good**: both hands with a glow between; the bow
100. A dialogue scene: a merchant who talks to me with lips that move, and hands me a sword
   **good**: `c.say()` moves the lips, the sword is held out

## What came back most

- **A beast is whole or nothing** (20, 32, 33, 34, 39): no `without=`, one neck, no plate, saddle or bridle, no wings on a lion. Numbers 30, 33 and 34.
- **Hands and things that are no weapon** (11, 14, 23): `forge.hold` knows weapons, `c.grip()` what stands in a scene. A lute on the chest, three mugs, reins: by hand and trial.
- **Nothing said where nothing was done**: a stamp pressed the wrong way (16, 24, 46, 59, 71, 89), a clay flap thinner than its grid (22, 40), smoke inside glass (66), letters
  past the end of their board (73). Each cost more time than a refusal would have.
- **Tears** (8): `torn=1` is a frayed hem. Holes, strips and one sleeve gone are what a zombie, a beggar and a corpse need.
- **Cloth between two things that move** (64, 90): bellows, a tent flap on a pole; and glass of many colours in one window.
- **Time**: a cape over full plate was not done after ten minutes (17); clothes in five layers take two to five minutes (4, 12). One body in armour takes 4 to 6 GB.

## The ten that were mended

1. What is seen through fades by its picture and is not cut out (26). 2. `solid.form("skeleton")` and `f.bones()` (7, 72). 3. `forge.paint` for swords, their fittings by `trim=` (43).
4. `forge.hold` and `forge.grips` for swords (7, 100). 5. `f.human(without="legs")` (19). 6. `shatter()` for the ready props (68). 7. robe, habit, cassock, tunic, surcoat, nightshirt (2, 12).
8. Twelve charges for `tex.stamp` (16, 46, 57, 71). 9. Clothes on giants (6). 10. The guide: the way of a stamp, a quiver on the back (4, 16, 24, 59, 89).

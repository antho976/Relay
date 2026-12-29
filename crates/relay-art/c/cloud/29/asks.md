# 29: a hundred asks, small games, puzzle, racing, sport, strategy

Written before the guide was opened (`asks-first.txt`, pushed first), then each taken through the tool as an agent would, to a picture and the checks of the export. **Good**: worth using. **Poor**: made, but not what was asked, or not worth a place in a game. **Refused**: the picture is fair to good, the export says no. Nothing had to be given up before there was a picture.

| | good | poor | refused |
|---|---|---|---|
| as the tool was | 67 | 21 | 12 |
| after the ten mendings | 70 | 18 | 12 |

(15, 34 and 46 became good. 59 and 64 now look right, and are refused for their shirts.) Seven asks are larger than class "default" allows (31, 50, 54, 67, 72, 97, 100): the refusal says so and `class` ends it, so it is not counted.

## The ten that were mended
| | Before | Seen in | Now |
|---|---|---|---|
| 1 | a number on a fallen shirt painted nothing and said nothing | 59 | `f.ink(text="7", on="Shirt", at="spine_04@180")` |
| 2 | a number on a car door lay on its side; on a drum only a strip of it came | 34, 35 | `at="door_front_l+0,.6,-.08@90"`, whole and upright |
| 3 | `"%02d" % 7`, `"{:.2f}"` and every other width were refused | any set with numbered names | as Python has them |
| 4 | a sword from the forge could be neither held nor painted | 76 | `forge.hold(f, forge.sword("arming"))`, `forge.paint(sword)` |
| 5 | a door or a machine that stands was told "a body breathes" | 13 | said only of what has a spine, neck or head |
| 6 | a gear that turned by whole teeth "does not meet its start" | 15 | it goes by the wheel's looks, and the refusal says which turn would do |
| 7 | `render(of=f)`, `{"of": f}` and `put(f, ..)` refused the thing itself | first tries, all over | the thing or its name |
| 8 | a ball in physics was a lump with flat sides, and stopped | 7, 22 | a ball: 1.7 m where it was 0.35 |
| 9 | a flag had to be keyed bone by bone, and tore | 46 | `f.flag("Silk", at=(0, 0, 3))`, pennant, swallowtail, hung banner |
| 10 | only axes, bows and shields went into a hand | 64 | any solid: `forge.hold(f, bat, mats="Ash", at=.., both=..)`, or `{"Frame": a, "String": b}` |

## The worst that is left, most asks first
1. **Clothes tear** in 17 of the hundred: a tee with shorts in nearly any lively clip, and any dressed person at `done(tris=20000)` or under. 45000 helps and does not cure. Asks 14, 33, 37, 40, 49, 57, 58, 59, 61, 63, 64, 68, 70, 71, 75, 82, 87.
2. **Nobody sits, rides or kicks a ball by a call**: no driver's or rider's pose, and the only kick is a fighter's. Asks 32, 33, 40, 49, 57, 61, 70.
3. **Nothing can be shown, hidden or scaled in a clip**: no sand that runs out, no slime that squashes, no face that changes. Asks 23, 29, 85.
4. **No race car**: `car` is one saloon, there is no formula car or kart, and `second=` does not show on it. Asks 32, 33, 35.
5. **`bone="body"`** is read as "with the skin" where the figure has a bone of that name, and a toy's or a box's first bone is called so (`fig/body.c:287` and `:289` ask for the word before the bone). Asks 20, 23.
6. **Few triangles**: at 1500 to 2000 a person is refused for folds and holes. Asks 14, 37, 82.
7. **Thin cards**: 0.3 mm, as cards are, is under the least size, said as "check the units". Ask 4.
8. **Light behind glass** in a dark case is grey noise. The trophy case beside ask 76.

## All of them
### Small and puzzle games

1. Make eight chess sets, each with its own theme, all 32 pieces and the board: **good**, 104 pieces in eight themes, a board each, 129 s; the knights are thin seen from the front
2. A set of dominoes, all 28, with the right dots: **good**
3. A pair of dice with rounded corners and pips that are sunk in: **good**
4. A deck of 52 playing cards I can hold as a fan in a hand: **refused**, 52 cards and a fan; every card is under the least thickness (0.3 mm), and the hand does not hold the fan, it stands in it
5. A wooden jigsaw puzzle, 48 pieces that really fit in each other: **good**, 48 that fit; no picture can be printed across them
6. A Rubik's style cube where every layer can turn: **good**, every layer turns
7. A marble run with ramps, loops and a marble that rolls down it: **poor**, the ramps are good, the marble died on the first bend. now: it rolls on, and still has not the speed for the whole loop
8. A puzzle box that opens in three steps: **good**
9. A set of 12 match three gems, each a different shape and color, shiny and see-through: **good**, see-through, twelve cuts
10. An isometric tile set for a farm game, 12 tiles, drawn as 2D pictures from the 3D: **good**, drawn from the side at one scale
11. Pipes for a pipe puzzle, straight, corner, T, cross, that line up on a grid: **good**
12. A light puzzle, a mirror on a stand that turns, a laser emitter and a crystal that catches the beam: **good**, the beam is a glowing rod
13. A pressure plate that goes down when you stand on it and a door that slides open: **good**, it was told a door should breathe. now: quiet
14. A cute hero for a phone game, big head, under 2000 triangles and one small texture: **poor**, `human("toon", head=1.4)` is hardly big-headed, the face and the hands go at 2000 triangles, the hair hangs in rags, and it is refused
15. A row of gears that turn each other at the right speed: **refused**, a good picture; one turn of a gear was no loop. now: passes with six spokes, and with five the refusal says how far to turn
16. A combination lock with 4 wheels with numbers that turn: **good**
17. A pinball table with flippers, bumpers, a plunger and a ball: **good**
18. A tiny island diorama with a house, a tree and a dock that fits in your hand: **good**
19. A snow globe with a little village in it: **good**, the glass is noisy in draft
20. A bobble head cat that wobbles when you tap it: **poor**, a cat on a spring, but the toy look must be modelled by hand, and `bone="body"` is refused
21. A set of 26 letter blocks, A to Z, wood, for a word game: **good**
22. Bowling pins and a ball, and the pins fall over: **good**; now: the ball reaches the pins at its speed
23. A cute slime with a happy, sad and angry face that bounces: **poor**, three faces as three figures; no squash and stretch, no change of face in a clip
24. A claw machine full of plush toys, the claw opens and closes: **good**
25. A board game board with a path of 40 squares, 4 pawns and a stack of cards: **good**
26. A balance scale that tips depending on what's on it: **good**
27. Candy pieces to match, 6 kinds, plus the striped and the wrapped special ones: **good**
28. A coin that spins, a heart, a star and a key as pickups, with the same look: **good**
29. An hourglass where the sand runs down: **refused**, the sand can only move, not shrink, so it goes through the glass
30. A wind up toy robot that walks and has a key turning on its back: **good**

### Racing

31. A race track with tyre walls, curbs, a start line and a pit lane: **poor**, all there, but tyres, kerbs and pit lane are laid by hand, and the ground is a flat slab
32. A formula style race car with open wheels, wings and a driver in it: **poor**, no such car; made of solids it is a toy, and the driver does not fit in it
33. A go kart with a driver who turns the wheel: **poor**, the kart is fine; the driver is bent by hand, his clothes tear, refused
34. A rally car covered in mud with number stickers: **poor**, good mud; the number lay on its side. now good: a 12, upright on the door
35. The same car in 10 paint jobs with different numbers and stripes: **poor**, tried with four of the ten; the colors are right, the stripes of `second=` do not show and the numbers lay down. now: numbers right, stripes still not
36. A wheel change, car on jacks, wheel off, wheel on: **good**
37. A grandstand full of people that cheer: **refused**, a good stand; the cheering people's shirts tear
38. A start gantry with five red lights that go on one by one: **good**
39. A pit garage with tools, tyres stacked, a fuel rig and screens on the wall: **good**
40. A motorbike that leans in corners with a rider hanging off: **poor**, the bike leans, the rider sits beside his seat
41. A looping and a corkscrew piece for a toy car track: **good**
42. Track pieces that snap together, straight, corner, hill, jump, banked corner: **good**, they snap to a grid
43. A cartoon kart with big wheels and an exhaust that shakes: **good**
44. A car with damage in four levels, clean, scratched, dented, wrecked: **poor**, clean, dirty and wrecked; there is no dented one
45. A hover racer with glowing engines, wipeout style: **good**
46. A finish line banner with a checkered flag that waves: **refused**, the banner is good, the flag tore in eight places. now good: `f.flag`, waving, passes
47. A podium with three steps, a trophy and a champagne bottle: **good**
48. A speed boat and buoys for a water race: **good**
49. A horse with a jockey galloping: **poor**, the horse gallops very well; the jockey hovers over it, holds no reins, and is refused
50. A low poly city street circuit with barriers and street lamps: **good**
51. A dashboard with a speedometer where the needle moves: **good**
52. Skid marks and rubber marbles on the road in a corner: **poor**, made, hardly seen: a mark on the road is a thin decal
53. A drag strip with a christmas tree light and a dragster with a parachute out behind: **good**, the parachute is a stiff bowl

### Sport

54. A football stadium with goals, nets, stands and floodlights: **good**
55. A football, a basketball, a tennis ball, a baseball and a rugby ball with the right seams: **good**, the seams of the baseball are the best of it
56. A goal net that moves when the ball hits it: **refused**, looks right, the net is "drawn out to 17 times"
57. A football player kicking a ball: **poor**, it is a fighter's kick, at a man's height
58. A goalkeeper diving to the left: **refused**, a good dive; the shirt tears
59. Two teams of players with different kits and numbers 1 to 11 on the back: **poor**, the kits are good; the numbers did not come, nor did a word. now: 1, 7 and 11 on their backs, and refused for the shirts at 16000 triangles
60. A basketball hoop, the net swings when the ball goes in: **good**
61. A basketball player doing a dunk: **poor**, he jumps and reaches; the ball is not in his hand
62. A boxing ring with ropes and two boxers in guard: **good**
63. A boxer that throws a jab, a hook and an uppercut and gets knocked out: **refused**, jab, hook, uppercut and the fall are good; the shirt tears
64. A tennis player serving, with racket: **poor**, the racket had to be hung on the hand by hand. now: held in one line, a fair smash; there is no serve, and one tear in the shirt refuses it
65. A golf course hole with bunker, green, flag and a pond: **poor**, land, oaks and sky are very good; green, bunker and flag are laid by hand, and in every try the ground or a tree hid the bunker and the pond (it says so, and what would show them)
66. A golf bag with 8 different clubs: **good**
67. A hockey rink with boards, glass and the lines on the ice: **good**
68. A goalie in full hockey gear with mask, pads and stick: **poor**, made of boxes on a man; no goalie's stance, the stick goes through a pad
69. A skateboard park with half pipe, rails and stairs: **good**
70. A skateboarder doing an ollie: **poor**, he jumps, the board does not come with him
71. A skier going down with poles, bending his knees: **refused**, a fair picture; the shirt tears
72. A swimming pool with 8 lanes and a diving board that bends: **good**
73. A bow for archery with target and arrows stuck in it: **good**
74. A gym with a bench press, squat rack, dumbbells from 5 to 50 and a cable machine: **good**
75. A guy doing a bench press rep, the bar moves with his hands: **refused**, the bar moves with his hands; the shorts tear, and his feet are in the floor
76. A sprite sheet of a little knight walking and hitting in 8 directions for a 2D game: **good**, one sheet of 1024 with its .json; two sheets of one figure are at two scales unless the camera is given. now: with a sword from the forge in its hand
77. A pool table with 15 balls racked, numbered, and a cue: **good**
78. A dart board with the numbers and three darts: **good**

### Strategy, tycoon, tower defence

79. A tower in five building stages, from pegs in the ground to finished: **good**
80. A tower defence set, arrow, cannon, ice and fire tower, each in 3 upgrade levels: **good**, twelve, told apart
81. Hex tiles for a strategy map, grass, forest, mountain, water, desert, that fit together: **good**
82. An army of 50 little soldiers in formation, cheap enough to draw 1000 of them: **refused**, 50 good ones; not cheap, and refused at 1500 triangles each
83. A castle that can be broken wall by wall: **good**
84. A catapult that fires: **good**
85. A farm that goes from seeds to ready to harvest in 5 stages: **good**, five models, not one that grows
86. A windmill that turns and a water mill with a river: **good**
87. A worker that chops a tree, one that mines and one that carries a sack: **poor**, chop is good; mining is the same chop, and a sack is held with straight arms
88. A gold mine, a lumber camp, a barracks and a farm seen from above, easy to tell apart: **good**
89. The same village for 3 factions, humans, orcs and elves: **good**
90. Round player portraits for 8 characters, same light and same frame, for the menu: **good**
91. A factory with conveyor belts, a machine arm that moves and boxes on the belt: **good**
92. An app icon for my phone game, a happy fox face: **good**, as a face of clay; the fox of the beasts looks at one with two black balls
93. A train with tracks that curve and a station for a tycoon game: **good**, a wagon must be `collide="mesh"`
94. A theme park with a ferris wheel and a roller coaster that run: **good**
95. A space station made of modules I can add to each other: **good**
96. A world map as a table with little mountains and cities on it, like a war room: **good**
97. A battleship, a submarine and an aircraft carrier for a sea battle on a grid: **refused**, good to look at; the battleship's hull is an open loft and is refused, said as "torn"
98. Resource icons, wood, stone, gold, food, all in the same style, with see-through background: **good**
99. A house that upgrades from tent to hut to house to mansion on the same plot: **good**
100. A night version and a winter version of the same little town: **good**, few windows are lit at night

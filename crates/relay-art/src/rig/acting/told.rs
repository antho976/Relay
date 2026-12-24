//! What an agent reads before it has a body act: `art_spec("acting")`.

pub const ACTING: &str = r#"Hands that hold, and a body that acts. One line each, sized to the body and its weight, with wind-up, weight shift, follow-through
and settle in it. Acts written one after another on a clip are one performance; a clip needs no length. All of it goes on from what is
there (after a walk that stops), and c.reach(), c.layer(), c.keys(add=True) still lie on top.

HANDS   f.grip("hand_r")     closed on what hangs at that hand (f.add(sword, "Steel", at="grip_r")) in EVERY clip: its handle brought into
    the palm, each finger bent until its skin is on the surface. f.grip("hand_l", "grip_r"): the other hand on the same thing, and it stays
    on it through every blow. Found by size and shape: power, pistol, hook, pinch, tripod, ball, flat; kind= forces one.
    at=(x, y, z), axis=(0, 0, 1): where on it, which way its handle goes (socket's axes). roll=, flip=True, seat=False (leave it there)
  f.hand("hand_l", "fist", both=True)     a hand that holds nothing: relaxed open fist point claw flat salute hip thumb_up pray cup spread
  c.scene({"cup": solid}) then c.grip("hand_r", "cup", start=.8, end=2.3, to=[(1.5, (x, y, z)), (2.2, (x, y, z), (rx, ry, rz))])
    goes there, has it at start, puts its MIDDLE at each place of `to`, lets go at end; the body leans or crouches as it must.
    No `to`: the hand stays on it (rail, handle). carry=True: it goes where the arm goes. A second c.grip() by the other hand that
    starts before the first ends is a hand-over. art_rig's `did` has skin_off_mm a finger and on_the_bone, the attach transform for the game
  c.hand("hand_r", "point", start, end)     fingers alone, for a while
ACTS   all take seconds= hold= power= stance= style= seed= start="Idle" (how that clip begins)
  c.idle(6)     breath, weight shifts, small looks; loops; another each seed      c.stance("crossed")   how it stands from here on
  c.look(way=60, up=10) or look(at=(x, y, z))     eyes, head, chest, in that order
  c.strike("slash")     slash backhand overhead thrust rising | jab punch hook uppercut kick roundhouse knee bash. at=(x, y, z) is hit there:
    it steps in or back, turns and bends as it must; hand="hand_l"; several in a row are a combo. The hit is an event
  c.block("high")  high right left low arms shield     c.dodge("roll", way="left", far=2)  hop step roll duck slip
  c.jump(high=.5, far=2)     real gravity; part="start" | "loop" | "land"     c.hurt("left", power=1)  below .7 a flinch, 2 thrown back; kind="head"
  c.fall("back")  back front side knees
  c.gesture("wave")     wave point bow nod shake shrug cheer clap beckon salute pray talk think laugh cast throw pick place lift set_down push pull drink
    stretch taunt shoot reload loose (an arrow, stance="bow"). at=, hand=, count=, hold=
    "lift": something wide off the floor with both hands (power= how heavy, 1 a full crate), ends in stance="carry"; c.walk(stance="carry", kg=) goes on
    with it; "set_down" begins there. at= its middle. Events grab and release, one a hand
  Stances: relaxed attention sword two_handed shield fists aim hips crossed carry crouch bow shoulder (a sack or a body over it).  Styles, for a stand, a walk, a run, any act:
    sneak limp tired heavy proud scared drunk old elegant wounded cocky wary angry happy sad
    and of work: pushing (hands on what is before it at its chest) wading (thigh-deep) balancing (along a beam, one foot before the other)
  c.walk(1.4, way="left", style="tired", stance="sword")     way: front_left left back_left back .. or degrees: feet that way, face ahead
  On four legs: idle look hurt fall, strike("bite" | "claw"), strike("pounce", far=, high=), gesture("howl" | "roar" | "sit" | "lie" | "shake_off" | "sniff");
    walk() trots, and gallops above about 1.6 * sqrt(9.81 * leg) m/s
FACE   f.eyes()  before done(): eye bones, and all face shapes on a human(). Then acts blink, wince and look by themselves
  c.express("anger", start, end, much=1)     joy smile smirk sad anger fear surprise disgust pain effort doubt tired
  c.say("Hold the GATE!", start)  or say(sounds=[(0, "HH"), (.08, "AH"), ..])     c.eyes(at="hand_r")   c.blink(much=1)
POLISH   on the clip so far, or start=, end=, fade=, bones=[..]; on brought-in and keyed clips too
  c.overlap(1)     nothing arrives at once      c.exaggerate(1.3)     c.arcs()   kinks out of a hand's way    c.alive()   a hold never dead
  c.beat(stop=.07)     hit-stop at its hit       c.ease("in", 0, .4)   slow start in the same time    c.cue("whoosh", .3)   told to the game
  c.copy("Guard", at=0, bones=["spine_01"], start, end)     a pose of an earlier clip (a pose library is a clip, or a file's by use())
  f.clip("Jog", loop=True).blend("Walk", "Run", .5)     feet in step       c.then("Idle")   led over; a foot that must stand elsewhere steps
    A loop on its spot (idle, guard) is only led into: the clip ends as that one begins and the game goes on with it. whole=True plays it through
A SET   f.locomotion(walk=1.4, run=4, ways=8, stance=, style=, name="Sword_", root=False)     Idle, Walk and Run and _FL _L _BL _B _BR _R _FR
  in step, _Start _Stop, Turn_L90 .. R180, Jump_Start _Loop _Land; manifest.json `blend_spaces` has each one's speed and direction
IN THE GAME   manifest.json and the .glb have each clip's `events`: footstep (with its bone), hit, takeoff, land, hold_<thing>, your cues;
  the Unreal importer makes feet sync markers and the rest curves that are 1 while they last
JUDGE   art_build's findings first: anticipation, settle, arc, twins, line, weight, balance, held, jump, slide, expect. Then
  art_rig(path, figure, clip, timing=True)     a dozen lines: when each part starts, peaks, stops
  art_film(path, figure, clip, views=["40", "side"])     onion=True: keys over each other; trails=["grip_r.tip"]: a blade's swoosh;
    near="hand_r" | "head": close up; views front side top back solid, 40 degrees round, "60/-30" from below too
```
f = Figure("SK_Guard")
f.human(masc=.8, muscle=.6, tris=9000)
f.socket("grip_r", "hand_r")
f.add(solid.cyl(.014, .2).join(solid.box((.03, .2, .03), at=(0, 0, .1))).join(solid.box((.02, .05, .85), at=(0, 0, .52))), "Steel", at="grip_r")
f.grip("hand_r")
f.eyes()
f.done()
f.clip("Guard", loop=True).idle(4, stance="sword")
c = f.clip("Combo")
c.strike("slash", start="Guard").strike("backhand").strike("overhead")
c.beat(stop=.06)
f.clip("Hurt").hurt("left").then("Guard")
s = f.clip("Order", 2.5)
s.idle(2.5)
s.say("Hold the GATE!", start=.3)
s.express("anger", start=.2, end=2)

m = Figure("SK_Maid")
m.human(masc=.1, tris=9000)
m.done()
g = m.clip("Pour")
g.scene({"table": solid.box((1, .5, .04), at=(0, -.62, .78)), "cup": solid.cyl(.036, .1, at=(-.14, -.55, .85))})
g.grip("hand_r", "cup", start=.8, end=2.4, to=[(1.5, (-.05, -.42, 1.2)), (2.2, (.05, -.55, .85))])
```"#;

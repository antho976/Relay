//! What an agent reads before it takes a body where the floor is not flat: `art_spec("moving")`.

pub const MOVING: &str = r#"Getting about where the floor is not flat, or not there. One line each, sized to the body (a child, a giant, in boots), on any two legs with hands.
What it goes on (stairs, ladder, ledge, wall, pier) is made with it and stands in that clip's scene: seen in art_film, checked, in no file.
loop=True: round and round ON ITS SPOT; the game moves it by `goes` (metres a loop, art_rig and manifest.json), or travel=True and its own root does.
Else once, root and all, from standing to standing; start="Idle", stop="Idle": as those clips begin. One after another on a clip they go on from each other.

SLOPES   c.walk(1.4, slope=15)     degrees it rises ahead, below zero down; slope=(0, 15) rises to its left. A run too, and turn=, path=, start=, stop=
  c.scene({"curb": solid.box(...), "rubble": "art/rubble.glb"}) then c.walk(1.3, cycles=4, over=True)     over what stands there, each foot
    on it at its slant; over="curb": only that. It goes over the ground, once: no loop. A person steps up some .25 m; what is higher is climbed
STAIRS   c.stairs(6, rise=.17, tread=.29)     down=True  by=2 (two at a time; not told, as many as its feet are long for: a giant)  rail="r"
  wide=  speed= (m/s along; quick, it runs)     a loop is two feet's steps of an endless flight
CLIMB   c.climb("ladder", rungs=10, rung=.3)     and off at the top; way="down". In a loop: two rungs
  c.climb("mantle", high=2.2)     onto a ledge: from hip height up; it jumps if it must. In pieces:
  c.climb("hang", high=2.3)  jumps up and hangs (seconds= long in all), or a loop of hanging     c.climb("pull_up")     c.climb("drop")   down from it onto its feet
  c.climb("shimmy", way="left")     loop: along the ledge, hand over hand
  c.climb("rope", way="down")     loop: up or down one that hangs, hand over hand, the feet shut on it; speed=
  c.climb("cliff", way="down")     loop: up or down a face by what sticks out of it, one limb at a time, no two holds alike; speed= seed=
  c.climb("vault", high=.95, deep=.25, speed=3.6)     over a wall at a run, a hand on top. It begins and ends as a walk(speed) clip at a run begins
WATER   c.swim("tread" | "crawl" | "breast" | "under", speed=)     loops; the surface is at the chin of one who stands there
  c.swim("dive", high=.5)     once, from an edge so high over the water, into "under"
AIR   c.fly("hover")  c.fly("forward", speed=, bank=20, arms="back" | "ahead")  c.fly("glide")  "fall" (flailing; power=)  "skydive"  "parachute"     loops
  c.fly("flap")     for a body with bones wing_01_l, wing_02_l .. and _r: they beat, the tip after the root, the body rising on each
  c.fly("take_off", high=1.2) and c.fly("land", high=1.2)     once, from standing into "hover" and out of it. After take_off, land needs no `high`
  On four legs with wings (beast("dragon")): hover flap glide(bank=20) loops, take_off and land once; its feet are drawn up in them.
ALSO   on hands and knees c.go("crawl"); quiet c.walk(1, style="sneak"); arms full stance="carry", a body over the shoulder stance="shoulder", kg= how heavy that is (without a stance: a pack on its back); c.gesture("push" | "pull")
  along with something heavy c.walk(.7, style="pushing"); through water to its thighs style="wading"; along a beam style="balancing"
EVENTS   footstep and grab (with the bone), jump, splash, flap.  art_rig's `did`: when a hand has hold, how high, how fast
JUDGE   `touch` says a foot or a knee in a step, a hand or a foot beside what it holds. A body that hangs, swims or flies is asked for no balance.
  A hand that has to climb puts what it carries over the shoulder onto the back first, some 1.5 s, and takes it again after, where the move begins
  and ends standing; a drop, a vault and a loop have it there from the first frame, and after a hang it stays there
```
f = Figure("SK_Scout")
f.human(masc=.7, tris=9000)
f.done()
f.clip("Idle", loop=True).idle(4)
f.clip("StairsUp", loop=True).stairs()
f.clip("UpHill", loop=True).walk(1.3, slope=15)
f.clip("Mantle").climb("mantle", high=2, start="Idle", stop="Idle")
c = f.clip("HangAndUp")
c.climb("hang", start="Idle").climb("pull_up", stop="Idle")
f.clip("Crawl", loop=True).swim("crawl")
f.clip("Bank", loop=True).fly("forward", bank=25)
```"#;

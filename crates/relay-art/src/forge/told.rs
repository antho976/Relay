//! What `art_spec("forge")` says.

pub const SPEC: &str = r#"Swords, scabbards, hinges, hasps, handles, keyhole plates, and what holds one part to another. Each is a kit: a.add(kit)
or f.add(kit, at=...) puts in all its materials; mats={"Iron": "Black"} renames them, kit.move(at=, rot=, scale=) moves it whole. What you do not
paint looks like its stuff (steel, iron, brass, leather, linen). Fittings lie on a wall that looks to -Y, their back at y=0: .move(rot=(0,0,180)) for the
other side, rot=(-90,0,0) for one lying on top.
forge.sword(kind)     arming longsword greatsword falchion sabre rapier dagger seax. Origin where the blade leaves the guard, point up +Z,
  edges to +X and -X, its flats to -Y and +Y: a line engraved on one is along=[(0, -.01, .08), (0, -.01, .5)] on "Blade".
  f.add(sword, at="grip_r") and f.grip("hand_r"): a fist round its handle, under the guard; f.grip("hand_l", "grip_r") goes below that
  long wide thick m   section= diamond fuller hollow lens single   fuller=.6 how far up it goes   taper=.62 its width at the point   point=.085 m
  ground=.004 the edge's facet   curve=.04 (sabres)   guard= cross flared ring disc none, across= lean=   grip= m   wrap= wire leather cord wood
  pommel= wheel pear ball disc lobed cap, knob= its radius   (Blade Steel Grip Wire Brass)
forge.scabbard(sword, hang="hanger")   wood and leather to that sword's own shape, throat and chape of metal, the sword in it (holds=False: empty; Scabbard Brass Strap Thread)
  hang= hanger (two straps to the belt) frog none   tilt=40 degrees (a frog 22)   belt=.045 the belt's height it goes round   drop=.075 m below it
  f.add(forge.scabbard(s), at="pelvis@95") hangs it from the belt there: plumb in every clip, on a bone of its own
forge.pouch(wide, tall, shut="buckle"|"button")   forge.flask(r)   forge.quiver(arrows=12)   leather, hung over the belt the same way (Leather Brass Thread; Wood Feather)
Ornament in the round, bevelled, keeled, sharp at its edge (Metal, Gem): x right, y up, z out, so f.add(it, "Bronze", at="spine_04@0", both=, sink=) sets it on what is worn there
forge.ornament(kind, size=.14)   blades round a stone: crest (tall: a hat's front) wings wing horns pauldron (sweeps one way: at="upperarm_l:.05@60", both=True)
  clasp (a long point down: belt, belly) thorns flames star crescent   gem= oval round drop kite none   many= blades a side   lift= degrees its tips stand out more
forge.wing(long, many=11, rows=3, open=1, of="feather"|"sickle", pair=False)   feather by feather, x out, its root at the origin; open=0 folded: a staff, a back, a helm
forge.blade(kind, long)   one of them: horn thorn leaf flame sickle feather crescent spike   wide= high= m   turn= where it starts, 0 up, 90 right   bend= degrees it turns
  on its way   lift=(root, tip) degrees out   twist=   barbs= thorns on it   mirror=True its other half too   Your own: outline=[(x, y), ..], spine=[(x, y, z), ..], or both
forge.medallion(size=.06, chains=3, drop=, crescent=True, gem)   a star in a disc, a crescent under it, chains with stars at their ends: at="pelvis@75" hangs it (Metal Gem)
forge.tassel(size=.08)   under its bead; hangs the same way, or f.hat(sides=forge.tassel()) (Thread Bead)
forge.hinge(kind)     strap (a long leaf with a spade end) butt leaf; long= wide= thick= open=60 degrees knuckles=5. The pin along X at z=0.
forge.hasp(long)      its tongue from a hinge at z=long down over a staple at the origin; lock= padlock pin none; open=40 lifts it
forge.handle(kind)    drop ring bail (stands up: a lantern, a pail) bar (fixed) leather (padded, sewn, on brackets: a case; Steel Leather Thread); wide= from eye to eye, bar= its radius, open= degrees
forge.keyhole(wide)   (all fittings: Iron, and Brass for pins and trim) a shield with a raised rim and a hole a key goes through: put something dark behind it
  head= of what holds them: beaten (a round hammered nail) dome rose square slot (a screw) hex flat
forge.dial(r, name, scale=(0, 100, 10), reads=63)   strokes and numbers behind glass, a needle (Case Face Ink Needle Glass); minor=5 strokes between, sweep=270
forge.clock(r=.08, time=(10, 9))   a clock's face: bezel, ring of hours (numbers="roman"|"plain"), hands, domed glass (Brass Face Ink Needle Glass)
forge.knob(kind, r, name, scale=(0, 10, 1), reads=3)   fluted knurled pointer wing; its scale and name printed on the panel, clear of it (Knob White)
forge.switch(name, up=True)   a toggle (Steel White)      dials, knobs and switches look to -Y from a panel at y=0
forge.chimney("onion", r=.055, high=.13)   a lamp's glass (tube globe), its lips beads, in a gallery at z=0 with springs that lean on it and a ring over it
  (Glass Brass)   prongs=4   cap=False without the ring   thick= m
forge.burner(r=.03, flame=.03, knob=.06)   what that stands on: collar, cup, wick, flame, the rod and the small knob that turns the wick (-Y) (Brass Wick Flame)
forge.cage(r=.075, high=.17, bars=4, rings=1, foot=, top=)   the guard round the glass: two hoops, bars riveted to them (Brass)
forge.carving(kind, size=.14)   carved in wood, cut in relief: panel (scrolls and acanthus) crest (for a top) rosette drop frieze corner leaf; on a board that looks to -Y (Wood)
forge.column(kind, high=.16, r=)   turned, on a square block and under one: round vase twist fluted (Wood)
forge.typebars(r=.085, many=42)   a typewriter's basket: slotted half round, bars with type on their ends, a felt rest; fanned out to -Y (Steel Bright Felt)
forge.nameplate(text, wide=.08)   a maker's plate, "\n" between its lines: printed clear of its rivets, no wear over what is to be read (Brass Ink)
forge.strap(pts, wide=.03, ends="loops")   along a line of points (path.spline(..)): its ends folded round the rings whose middles the line ends in
  (ring=.0025 their thickness) and sewn, or ends="rivets" plain; buckle=.5 how far along; out=(0,0,1) where its flat side looks (Strap Brass Thread)
  of="webbing" woven cotton with a round selvedge, a radio's or a rifle's (Webbing Steel Thread): tex.like("webbing")
  on=: what it is fastened to, a solid or the asset so far. A staple is riveted on at each end, the strap folded round it and sewn. sag=.03 it hangs
forge.boards((w, h))  boards side by side, each a part with its own grain, end grain at its ends (Wood; Iron: nails): a door, a crate's side, a table's top
  many=   along="x"|"z"   thick= m   gap=.0015   battens=2 nailed across the back   worn=.45   broken=.3 a share broken through, splintered   seed=
forge.chest((w, d, h))  of such boards, bound in iron, on runners, its front to -Y (Wood Iron Brass)   lid= round flat   rise= m   bands=3   boards= high
  lock= padlock pin key none   handles=   open= degrees   broken=   only="body" | "lid": the lid on a bone at (0, d/2, .028 + h)
forge.wire(pts, on, r=.0025, ends="eyes")   a bail, a guard, a rail (Iron): its ends are brought to the surface of `on` and joined to it: an eye with
  the wire hooked through, "collars", "solder" or "plain". on=a: the asset so far. Draw it roughly to there, within 0.1 m
forge.fasten(a, b, kind)   the fasteners that hold solid a on solid b, both already where they are: one in each corner of a's face, a little in
  from its edge, the rest evenly between; one row down a narrow band; where a only crosses b (laths, a fence), there; none where it would hold nothing.
  kind= rivets nails screws bolts roses studs stitches, or weld: a bead all along where a stands on b or comes out of it
  every= m apart   r= a head's radius   inset= m in from the edge   at=[(x,y,z), ..] only there. An error says how far apart they are if they do not touch.
```
wood = solid.box((.8, .45, .4), at=(0, 0, .2), bev=.004)
band = solid.box((.05, .004, .4), at=(.25, -.227, .2), bev=.001)
a = Asset("SM_Chest")
a.add(wood, "Oak"); a.add(band, "Iron"); a.add(forge.fasten(band, wood, "nails", every=.07), "Iron")
a.add(forge.hasp(.08).move(at=(0, -.225, .28)), mats={"Iron": "Iron"})
a.texture({"Oak": tex.like("wood"), "Iron": tex.like("iron"), "Brass": tex.like("brass")})
a.done()
```"#;

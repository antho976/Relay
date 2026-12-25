//! What `art_spec("weapons")` says.

pub const SPEC: &str = r##"Weapons beside the swords of art_spec("forge"), each a kit in one call: a.add(kit) puts in all its materials, mats={"Wood": "Oak"} renames them,
kit.move(at=, rot=, scale=) moves it whole. The hand that holds it is at the origin; up +Z; it strikes and shoots to +X, so its broad side looks to -Y.
```
axe = forge.axe("bearded", dress="fine")
a = Asset("SM_Axe")
a.add(axe)
a.texture(forge.paint(axe, wear=.4), size=2048)
a.done(lods=[.4, .12])
```
Every one takes a kind and: dress="plain"|"fine"|"ornate" (iron and bare wood; collars, langets, brass; gold let into steel, carving, stones), detail=1 times its
triangles (.3 for a hand far off, 2 for a close shot), and what is named here, metres, each with its kind's own usual:
forge.axe(kind)       hatchet bearded francisca broad double felling   long edge (its height) reach (haft to edge) thick (the haft) ground (its bevel)
                      poll= flat hammer spike none   top= none cap spike
forge.mace(kind)      flanged morningstar ball club   long head (its radius) thick flanges=7 (or rows of studs)
forge.hammer(kind)    war maul lucerne mallet   long head (its length) face beak thick   top= none cap spike
forge.spear(kind)     leaf winged pike javelin trident   long blade wide thick   foot= spike cap
forge.halberd(kind)   halberd poleaxe glaive partisan bill   long blade wide spike thick   foot= spike cap
  all of these: haft= wood iron   wrap= leather cord wire none
forge.dagger(kind)    rondel stiletto parrying kris bowie karambit   long wide thick across (its guard) grip   wrap= wood leather cord wire
forge.bow(kind)       longbow flatbow recurve horse   long brace (string to grip) wide   draw=0..1 stands drawn   arrow= none or a kind of arrow   wrap= leather cord none
forge.arrow(kind)     bodkin broadhead barbed blunt fire bolt   long thick vane   its nock at the origin, its point up
forge.crossbow(kind)  hunting heavy (a windlass) hand   long span (tip to tip) cocked=1|0   bolt= bolt none   prod= steel wood
forge.staff(kind)     gnarled crook orb crystal crescent quarter   long thick stone (its radius)   haft= wrap=
forge.shield(kind)    round heater kite tower buckler   wide tall bow (how far its edge lies behind) thick boss   face= wood steel   rim= iron leather none
                      its middle at the origin, its face to -Y, a bar behind or straps; arm= is half the breadth of the arm those go round (bare .033, in
                      plates .047), and hold() finds it by itself
Materials, those it has any of: Blade (forged) Edge (ground bright) Steel Iron Wood Grip Brass Wire Thread String Feather Horn Gem Cloth Block (wood whose grain goes its
own way: a mallet's head, a wooden prod); a shield: Face Back Wood Strap.

forge.paint(kit, wear=, dirt=, age=, trim=, wood=, leather=, ...)   all of them painted by its kind and dress: a dict for texture(), so | {"Grip": ...} goes over it.
  trim= brass gold silver bronze copper iron steel   wood= oak pine walnut ash mahogany weathered or "#hex"   leather="#hex"   seed=
  a shield: color="#641714", second="#bfac82", field= plain halves quarters cross chevron bands rays
  engrave= acanthus sun lily rose knot star moon cross, or False; ornate ones have it unasked   gem="#3f9ed8", glow="#60c8ff", power=2.5: the stone and its light
forge.grips(kit)      {"grip_r": ((x, y, z), (rx, ry, rz)), "grip_l": .., "tip": ..}: where hands hold it, z along what they close on; also nock rest muzzle strike edge
  cast forearm_l
forge.hold(f, kit)    in a Figure's hand, once it has a body: a socket there, the grip in its palm, the edge or the point to the front, the fingers closed on it, a second
  hand too on what takes two. hand="right"|"left" (a bow and a shield: left), both=False one hand alone, mats= as add(). It is painted with the rest: f.texture(...)
forge.moving(kit)     {"string_up": (x, y, z), ..}: its moving parts and where they turn (a bow's string is a chain, string_up_1 .. string_up, that lies on its limb
  until it is drawn off it); forge.moving(kit, "trigger") is that part alone as a kit, its pivot at the origin
forge.rig(f, kit)     all of it on a Figure of its own: a bone for each moving part, limbs that bend, sockets of the names above, its clips: a bow's Draw and Loose, a
  crossbow's Shoot and Wind, a crescent staff's Turn (clips=False: none). Any weapon goes: one with nothing that moves has its sockets.
```
bow = forge.bow("recurve", dress="ornate", arrow="broadhead")
f = Figure("SK_Bow")
forge.rig(f, bow)
f.texture(forge.paint(bow, trim="silver"), size=2048)
f.done(lods=[.4])
```
In a game: 5,000 to 25,000 triangles as they come, the richest poles 39,000; done(lods=[.4, .12]) for sparser ones; collide="hull" (one simple body) is the usual."##;

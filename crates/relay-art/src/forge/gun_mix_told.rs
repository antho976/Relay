//! What `art_spec("gunparts")` says.

pub const SPEC: &str = r#"Guns in parts: any body, barrel, magazine, stock and grip of any of the eight kinds go together (32,768 ways).

f = Figure("SK_Drop")
f.gun("sniper", parts={"barrel": "shotgun", "magazine": "revolver", "stock": "flintlock", "grip": "pistol"}, wear="worn", still="SM_Drop")

is one gun put together: the body is of the kind said first, each part of the kind parts= says, one left out of the body's own; parts={} is a
kind in its own parts. It is painted, moves, has sockets, levels of detail and still= as f.gun() has (art_spec("guns")), and forge.gun(..) takes
the same words as a kit. Without parts= and part= a gun is the whole one it always was.

f = Figure("SK_Barrel_Sniper")
f.gun("sniper", part="barrel", still="SM_Barrel_Sniper")

is one part alone, for a game to put together: "body", "barrel", "magazine", "stock" or "grip". All of a kind, or all there are:
for k in ["pistol", "revolver", "rifle", "shotgun", "smg", "sniper", "flintlock", "scifi"]:
    for p in ["body", "barrel", "magazine", "stock", "grip"]:
        Figure("SK_%s_%s" % (p, k)).gun(k, part=p, still="SM_%s_%s" % (p, k))
Joints: a part's origin is its joint. A body has a socket for each, joint_barrel joint_magazine joint_stock joint_grip, and its own origin on the
  last. Hang a part there with no offset, no turn and scale 1: all have the gun's own axes, muzzle to -Y, up +Z. From its joint a barrel goes to
  -Y, a stock to +Y, a magazine and a grip to -Z. Both sides of a joint have the same face for every kind; a tenon goes into the body.
  The hand goes to grip_main on the grip; muzzle, mount_muzzle, mount_under, mount_side, grip_off are on the barrel; finger, eject, aim, mount_sight on the body.
Moves: a body its slide, bolt, hammer, lever, vent and trigger; a magazine comes out down its joint; the revolver's is a cylinder that turns on by a
  chamber in Fire. Reload is 2.1 s for every body and every magazine, so the two clips played together fit. A barrel (but for a bipod), a stock and a grip have no clips.
Not as on the whole one: all load by the magazine, so a shotgun does not break open and a revolver's cylinder does not swing out; a pistol's
  barrel stays still while its slide goes; a flintlock's rod stays in its pipes, its magazine is a powder flask, a shotgun's a box of shells; one looks through a disc behind a flintlock's lock.
Whole guns have none of this: collars, plates, sights on feet, lamps that light only what is beside them (material("Glow", ..) says another).
Words: length and barrel= are the barrel's (what its kind takes), stock= any of the five looks (left out, the kind's own), grip= for every part (left
  out, each has its own kind's: a revolver's grip is of wood on any gun). fit: scope reddot go on the body, silencer foregrip torch bipod on the
  barrel, longmag on the magazine, sling on a gun put together; each where that part's kind takes it.
Triangles at detail game: 12,000 to 26,000 for a gun put together, 19,000 as a rule; a body 5,000 to 10,000, each other part 1,400 to 7,000.
Two hands: with a rifle's, shotgun's, smg's, sniper's or scifi barrel the other hand is on that; with a short one it goes round the first.
"#;

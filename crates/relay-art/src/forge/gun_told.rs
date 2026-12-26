//! What `art_spec("guns")` says.

pub const SPEC: &str = r#"Guns for games: how they look outside and how they visibly move. No brands, nothing inside.

f = Figure("SK_Rifle")
f.gun("rifle", stock="skeleton", finish="tan", fit=["reddot", "foregrip"], wear="worn", still="SM_Rifle")

is a whole one: painted, every moving part on its own bone, clips Fire, Reload and Inspect, named points, levels of
detail; still= adds the same gun at rest as an asset with box collision. All words may be left out.
  kind     pistol revolver rifle shotgun smg sniper flintlock scifi western pump
           a shotgun breaks open, two barrels side by side; a pump is the one with a tube under its barrel and a fore-end that slides
           (f.gun("pump"), or f.gun("shotgun", action="pump"))
           a revolver swings its cylinder out: barrel ribbed (as it comes: a vented rib, a lug below), heavy, or plain and slender;
           a western is the old single-action one: round barrel, the ejector's housing beside it, a loading gate, a curved smooth grip
  length   short usual long               barrel  plain heavy fluted ribbed octagon (pistol: plain ribbed; flintlock, western: plain octagon)
  stock    none fixed skeleton wire classic (long ones and scifi)        grip  polymer rubber wood ivory
  finish   black blued steel tan olive white gold    wear  new used worn old, or 0 to 1    seed  another wear, same gun
  fit      pistol: reddot silencer torch longmag   revolver: scope reddot   shotgun: reddot sling   pump: reddot sling longmag   smg: rifle's but foregrip, bipod
           rifle, sniper: scope reddot silencer foregrip torch sling longmag bipod   scifi: scope reddot foregrip torch sling longmag
           a sniper has ["scope", "bipod"] when fit is left out, fit=[] is bare; one of scope and reddot, one of foregrip and bipod
  detail   game (under 25,000 triangles) high (several times that, round close up) low
  clips    ["fire", "reload", "inspect"]   size  pixels of its pictures, 1024 (those for one hand) or 2048   lods  [.5, .2]
Bones (the root is "gun"): trigger on all; pistol slide barrel hammer magazine; revolver crane cylinder shells hammer; western gate cylinder rod hammer; rifle, smg, sniper
  bolt magazine; shotgun barrel (it breaks open) lever shells; pump pump bolt shell round; flintlock hammer frizzen rod; scifi bolt vent magazine; a bipod is its own.
Sockets: grip_main grip_off (the other hand) muzzle eject aim mount_sight mount_muzzle mount_under mount_side sling_front sling_back, those it has.
More clips are keys on those bones: f.clip("Empty", .4).key("slide", 0).key("slide", .1, at=(0, .036, 0)); a part moves back along +Y.
Its origin is where the right hand closes on the grip; muzzle to -Y, up +Z, its left to +X.

g = forge.gun("revolver", grip="ivory")   the same as a kit that does not move: a.add(g); a.texture(forge.paint(g)); a.done()
In a hand, on a figure with a body: f.socket("grip_r", "hand_r"); f.add(g, at="grip_r"); f.grip("hand_r", kind="pistol", axis=(0, .3, .95),
roll=50); its texture() takes forge.paint(g)'s materials beside its own. In a game, hang SK_ at the hand by its origin.
Materials: Steel Bright Polymer Wood Rubber Ivory Brass Glass Mark Dot Glow Dark Shell Strap Grip Barrel Gear Alloy, those it has. Glass, Dot and Glow stay
materials of their own, so a game can see through the one and light the others.
"#;

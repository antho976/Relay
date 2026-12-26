//! What `art_spec("guns")` says.

pub const SPEC: &str = r#"Guns for games: how they look outside and how they visibly move. No brands, nothing inside.

f = Figure("SK_Rifle")
f.gun("rifle", stock="skeleton", finish="tan", fit=["reddot", "foregrip"], wear="worn", still="SM_Rifle")

is a whole one: painted, every moving part on its own bone, clips Fire, Reload and Inspect, named points, levels of
detail; still= adds the same gun at rest as an asset with box collision. All words may be left out.
  kind     pistol revolver rifle shotgun smg sniper flintlock scifi
  length   short usual long               barrel  plain heavy fluted ribbed octagon (pistol: plain ribbed; flintlock: plain octagon)
  stock    none fixed skeleton wire classic (long ones and scifi)        grip  polymer rubber wood ivory
  finish   black blued steel tan olive white gold    wear  new used worn old, or 0 to 1    seed  another wear, same gun
  fit      pistol: reddot silencer torch longmag   revolver: scope reddot   shotgun: reddot sling   smg: rifle's but foregrip, bipod
           rifle, sniper: scope reddot silencer foregrip torch sling longmag bipod   scifi: scope reddot foregrip torch sling longmag
           a sniper has ["scope", "bipod"] when fit is left out, fit=[] is bare; one of scope and reddot, one of foregrip and bipod
  detail   game (under 25,000 triangles) high (several times that, round close up) low
  clips    ["fire", "reload", "inspect"]   size  pixels of its pictures, 2048 (the three for one hand) or 4096; half costs a quarter   lods  [.5, .2]
Bones (the root is "gun"): trigger on all; pistol slide barrel hammer magazine; revolver crane cylinder shells ejector hammer; rifle, smg, sniper
  bolt magazine; shotgun barrel (it breaks open) lever shells; flintlock hammer frizzen rod; scifi bolt vent magazine; a bipod is its own.
Sockets: grip_main grip_off (the other hand) finger (on the trigger) thumb thumb_off muzzle eject aim mount_sight mount_muzzle mount_under mount_side sling_front sling_back, those it has.
More clips are keys on those bones: f.clip("Empty", .4).key("slide", 0).key("slide", .1, at=(0, .036, 0)); a part moves back along +Y.
Its origin is where the right hand closes on the grip; muzzle to -Y, up +Z, its left to +X.

g = forge.gun("revolver", grip="ivory")   the same as a kit that does not move: a.add(g); a.texture(forge.paint(g)); a.done()
In a hand, on a figure with a body: f.socket("grip_r", "hand_r"); f.add(g, at="grip_r"); f.grip("hand_r", g); f.grip("hand_l", g). The first has
its grip, the finger on the trigger and the barrel straight ahead; the other what is ahead of it (a flintlock is for one hand). stance("aim")
then has its eye behind the sights (the aim point), a stock in the shoulder and the barrel level. Its texture() takes forge.paint(g)'s materials
beside its own, marks and engraving with them. In a game, hang SK_ at the hand by its origin.
Its numbers and signs are made up, by the seed; wear leaves soot at the muzzle.
Swap its barrel, magazine, stock and grip for those of another kind, or make one part alone: art_spec("gunparts").
Materials: Steel Bright Polymer Wood Rubber Ivory Brass Glass Lens Mark Dot Glow Dark Shell Strap Grip Barrel Gear Stone, those it has. Glass, Dot and Glow stay
materials of their own, so a game can see through the one and light the others.
"#;

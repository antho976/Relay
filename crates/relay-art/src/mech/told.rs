//! `art_spec("robots")`.

pub const SPEC: &str = r##"Robots ready made: bones, armour, joints, rams, hoses, lights, worn paint and what they do. Front is -Y, up is +Z.

f = Figure("SK_Walker")
f.robot("mech", paint="olive", number="07")
f.done(lods=[.5, .2])
f.clip("Idle", loop=True).robot("idle")
f.clip("Walk", loop=True).robot("walk")
f.clip("Attack").robot("attack")
f.clip("ShutDown").robot("shut_down")

f.robot(kind, height, paint, trim, mark, glow, wear=.35, dirt=.35, number="07", legs=8, tris, size, seed=1)    comes first on its figure
  "drone"     .36 m high, 52,000 triangles: four ducted rotors that tilt, a camera on a gimbal, a gun to either side of it, legs that fold
  "spider"    .90 m, 130,000: legs=4, 6 or 8 of coxa, femur, tibia and clawed foot, jaws, an abdomen on two rams
  "humanoid"  1.90 m, 72,000: Unreal's mannequin bones, so its clips and retargeting fit; fingers
  "mech"      8 m, 118,000: legs bent back like a bird's, a gun on each arm, twelve missiles in two pods, a turret, a seat under glass
  height in metres makes the whole larger or smaller. tris is about how many triangles: the small work goes first (bolts, slots, hoses' sides).
  paint, trim, mark: olive sand white grey navy red yellow orange black teal, or a colour "#8a6b4f". A paint brings a trim and marks that go with it.
  glow: cyan amber red green white violet, or a colour. wear and dirt 0 to 1. number: up to 4 letters painted on it, "" for none.
  size of its pictures in pixels (2048 for a drone, 4096 for the others), seed for other chips and dirt.
c.robot(act, speed, seconds, much=1, travel=False)    in a clip
  "idle" and "walk" go round; "attack" and "shut_down" start from idle, and shut_down ends lying or kneeling with its lights out.
  speed is for "walk", metres a second (its own when left out), travel=True goes there; a drone's walk is flight. much is how large it all is.
  Feet stand where they are put, on level ground. Its rams and hoses follow in every clip, also in one written by hand with c.key("turret", ...).
  Attack marks each shot, bite or blow as an event, for the game's sound and sparks.

Bones to turn yourself, or to hang things on with f.add(solid, mat, at="turret"):
  drone     hull gimbal eye gun_l barrel_l rotor_front_l duct_front_l gear_front_l ...
  spider    hull head jaw_l abdomen, coxa_1_l femur_1_l tibia_1_l foot_1_l (1 is the front pair)
  humanoid  the mannequin's: pelvis spine_01.. neck_01 head upperarm_l lowerarm_l hand_l thigh_l calf_l foot_l ball_l
  mech      pelvis torso cockpit turret, arm_l gun_l barrel_l pod_l hatch_l missile_1_l, thigh_l calf_l shank_l foot_l toe_in_l toe_out_l toe_back_l
  piston_* are the two ends of a ram, hose_* lie along a hose and light_* are what glows: leave them to it.
For the game: every armour part is stiff on one bone; manifest.json has a box for each bone that has much on it (figures[].collision), and events.
forge.robot(kind, height, number, legs, tris) is one standing still, for an Asset: scrap, a statue, one in a hangar.
  a = Asset("SM_Wreck"); a.add(forge.robot("humanoid")); a.done("hull")    materials Armor Trim Frame Steel Rubber Dark Mark Lens Glass Visor Glow
"##;

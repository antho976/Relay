//! What `art_spec("vehicles")` says.

pub const SPEC: &str = r##"A vehicle whole in one call: body, glass, cabin, wheels, all that moves on a bone of its own, paint, clips, sparser versions.
```
f = Figure("SK_Car")
f.vehicle("car", state="dirty", color="#23415f")
```
f.vehicle(kind, state="clean", color=None, second=None, seed=1, tris=None, texture=2048, clips=True)   first on a Figure: it makes the bones
  kind: car, pickup, truck, motorbike, armoured, rowboat, ship, hovercraft, spaceship     state: clean, dirty, wrecked
  color: its paint; second: stripes, box, underwater body. seed: how it was wrecked, where the dirt lies
  tris: about how many triangles, 4000 to 400000 (55000 to 116000 unless said)
  texture: its pictures' size, or False for plain colours. f.texture(...) or material(...) after it say something else
  clips=False leaves the ready clips out; a wreck has none. f.done(lods=[.5, .25, .12]) is what it does by itself
a.add(forge.vehicle("car", state="wrecked"))   the same standing still in an Asset, then a.done(collide="hull")
It faces -y, stands on z = 0, its left is +x, in metres. All its names, bones and points: art_query(recipe, {"figure": "SK_Car"}).
Bones, *_l and *_r for left and right:
  car, pickup: chassis bonnet tailgate steering door_front_* door_rear_* hub_front_* wheel_front_* hub_rear_* wheel_rear_*
  truck: chassis cab steering door_* cargo_door_* hub_* wheel_*     armoured: chassis turret gun ramp hatch_* hub_* wheel_*
  motorbike: chassis fork slider wheel_front swingarm wheel_rear stand
  rowboat: hull rowlock_* oar_* rudder     hovercraft: hull door_* steering throttle propeller_* vane_1_* .. vane_3_* radar searchlight
  ship: hull helm rudder capstan yard_fore_lower .. yard_mizzen_topgallant jib_1 .. jib_3 spanker port_1_* .. port_7_* gun_1_* .. gun_7_* cabin_door_* anchor_*; shapes sails_slack flags_1 flags_2, for c.face()
  spaceship: hull canopy stick throttle flap_* rudder_* nozzle_* gear_front gear_* gear_door_*
  hub_* steers (turn z) and springs (move z); wheel_* on it rolls (turn x). Points: seat_*, hand_*, pilot, muzzle, waterline, ...
Clips: drive, suspension, steer, open_doors, open_bonnet, open_tailgate, open_cargo, tip_cab, aim, open_hatches, lower_ramp, raise_stand,
  row, sail, brace_yards, open_ports, open_canopy, raise_gear. More of your own: c = f.clip("turn", 1); c.key(1, "turret", rot=(0, 0, 90))
A passenger: a human Figure whose clip sits on the point seat_1_l. Parked in a level: put(f, at, yaw)."##;

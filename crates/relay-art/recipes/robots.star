# Four robots, each with its bones, paint and clips: art_spec("robots").
#   relay-art build crates/relay-art/recipes/robots.star
#   relay-art film crates/relay-art/recipes/robots.star '{"figure": "SK_Mech", "clip": "Walk", "frames": 8, "views": ["40"]}'

def robot(name, kind, **how):
    f = Figure(name)
    f.robot(kind, **how)
    f.done(lods=[.5, .2])
    f.clip("Idle", loop=True).robot("idle")
    f.clip("Walk", loop=True).robot("walk")
    f.clip("Attack").robot("attack")
    f.clip("ShutDown").robot("shut_down")

robot("SK_Drone", "drone", number="24")
robot("SK_Spider", "spider", number="31")
robot("SK_Android", "humanoid", number="09")
robot("SK_Mech", "mech", number="07")

# One that no longer moves, for a yard.
a = Asset("SM_Hulk")
a.add(forge.robot("humanoid", tris=24000))
a.done("hull")

//! A recipe of a place, made up of a seed: a land, what stands on it, an eye and a sky.
pub fn made_up_place(seed: u32) -> String {
    let mut dice = seed.wrapping_mul(0x9e37_79b9) ^ 0x51f3;
    let mut roll = |n: usize| { dice = dice.wrapping_mul(1664525).wrapping_add(1013904223); (dice >> 8) as usize % n };
    let mut t = String::new();
    let kind = ["hills", "valley", "mountains", "hills", "dunes", "canyon", "island"][roll(7)];
    let size = [60, 180, 320, 480, 900][roll(5)];
    let water = ["", ", streams=[(3, 9)]", ", streams=[[(-30, -20), (0, 4), (30, 12)]], paths=[[(-20, 8), (20, 9)]]", ", pools=[(6, 7, 5)]", ", lake=.3", ", paths=[[(0, 0), (9, 9)]]"][roll(6)];
    let plan = if roll(8) == 0 { ", plan=[[0, 1], [.5, .2]]" } else { "" };
    t += &format!("land = Asset(\"SM_Land\")\nland.add(world.terrain({size}, {}, \"{kind}\", seed={}, res=65{water}{plan}), \"Ground\")\nland.done()\n", [6, 40, 160][roll(3)], roll(99));
    t += ["", "tex.cover(\"Ground\", \"valley\")\n", "tex.cover(\"Ground\", \"forest\")\n", "tex.cover(\"Ground\", \"alpine\")\n", "tex.cover(\"Ground\", \"valley\")\ntex.cover(\"Stone\", \"mossy rock\")\n"][roll(5)];
    let mut one = |t: &mut String, name: &str, what: &str| { *t += &format!("{name} = Asset(\"SM_{name}\")\n{name}.add({what})\n{name}.done()\n") };
    one(&mut t, "Oak", &format!("world.tree(\"{}\", height={}, seed=3)", ["oak", "pine", "birch", "bush", "dead"][roll(5)], [3, 6, 15][roll(3)]));
    one(&mut t, "Rock", ["world.rock(1.5, \"boulder\"), \"Stone\"", "world.rock((3, 2, 1), \"slab\"), \"NearPebble\"", "world.rock(9, \"cliff\"), \"Rock\""][roll(3)]);
    one(&mut t, "HouseA", "world.house(\"timber\", seed=1)");
    one(&mut t, "HouseB", "world.house(\"stone\", seed=2)");
    one(&mut t, "Steps", &format!("world.stairs(\"{}\", height={}, width={}, run=3), \"Stone\"", ["stone", "stone", "wood"][roll(3)], [1, 2, 6][roll(3)], [1, 2, 5][roll(3)]));
    one(&mut t, "Gate", "world.ruin(world.wall(\"ashlar\", length=8, height=6, thick=1, door=(4, 2, 3), arch=True), gone=.3)");
    let eye = [(0, -20), (10, -40), (-3, 2)][roll(3)];
    t += &format!("p = world.place(land, eye={eye:?}, look=({}, {}), up={}, wild={})\n", roll(60) as i32 - 30, 60 + roll(30), [2, 2, 9, 60][roll(4)], [1., 1., 0.4, 2., 0.][roll(5)]);
    for _ in 0..roll(9) {
        t += &match roll(10) {
            0 => format!("p.put(Oak, at=({}, {}))\n", roll(40), roll(40)),
            1 | 2 => format!("p.put(Gate, at=({}, {}), yaw={})\n", roll(20), roll(30), roll(90)),
            3 | 4 => format!("p.put(Steps, at=({}, {}), yaw={})\n", roll(20), roll(20), roll(360)),
            5 => format!("p.put(Rock, at=({}, {}){})\n", roll(40), roll(40), ["", ", z=2", ", z=1"][roll(3)]),
            6 | 7 => format!("p.row([HouseA, HouseB], [(0, {}), ({}, {})], wide={}, side=\"{}\"{})\n", -(roll(30) as i32), roll(20), 20 + roll(90), [3, 5, 8][roll(3)], ["both", "both", "left", "right"][roll(4)], ["", ", bend=-15", ", bend=0", ", bend=40"][roll(4)]),
            8 => format!("p.strew({{Oak: 2, Rock: 1}}, n={}{})\n", 5 + roll(90), ["", ", clump=.4", ", sight=Gate"][roll(3)]),
            _ => format!("p.strew(Rock, per_m2=.01{})\n", ["", ", near={\"water\": 3}", ", on=[Rock]"][roll(3)]),
        }
    }
    if roll(3) > 0 { t += &format!("p.sky(\"{}\"{})\n", ["cumulus", "night", "dusk", "torn", "dawn"][roll(5)], ["", ", sun=(40, 12)", ", sun=(-60, 30), stars=.5"][roll(3)]) }
    if roll(3) == 0 { t += &format!("p.rain({})\n", [0.2, 0.4, 0.9][roll(3)]) }
    t
}

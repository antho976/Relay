//! Recipes of places with everything a thing can be put by and strewn by, wild=0 so that only that is there.

pub fn more(seed: u32) -> String {
    let mut dice = seed.wrapping_mul(0x9e37_79b9) ^ 0x1d3f;
    let mut roll = |n: usize| { dice = dice.wrapping_mul(1664525).wrapping_add(1013904223); (dice >> 8) as usize % n };
    let mut t = String::new();
    let size = [40, 90, 300][roll(3)];
    let wet = roll(2) == 0;
    t += &format!("land = Asset(\"SM_Land\")\nland.add(world.terrain({size}, {}, \"{}\", seed={}, res=65{}), \"Ground\")\nland.done()\n", [4, 20, 130][roll(3)], ["hills", "valley", "mountains", "dunes"][roll(4)], roll(99),
        if wet { ", streams=[[(-15, -10), (0, 4), (15, 9)]], paths=[[(-12, 8), (14, -9)]]" } else { "" });
    t += ["", "tex.cover(\"Ground\", \"valley\")\n", "tex.cover(\"Ground\", \"alpine\")\n"][roll(3)];
    let mut one = |t: &mut String, name: &str, what: &str| { *t += &format!("{name} = Asset(\"SM_{name}\")\n{name}.add({what})\n{name}.done()\n") };
    one(&mut t, "Tree", &format!("world.tree(\"{}\", height={}, seed=3)", ["oak", "pine", "bush"][roll(3)], [2, 5, 9][roll(3)]));
    one(&mut t, "Rock", ["world.rock(1.5, \"boulder\"), \"Stone\"", "world.rock((3, 2, .4), \"slab\"), \"Stone\"", "world.rock(4, \"cliff\"), \"Stone\""][roll(3)]);
    one(&mut t, "Box", ["solid.box((1, 2, .5)), \"Wood\"", "solid.box((3, .4, 2)).move(at=(1, 0, .6)), \"Wood\"", "solid.box((.6, .5, .04)), \"Wood\""][roll(3)]);
    one(&mut t, "Moss", "world.plant(\"moss\", height=.03, width=.4, seed=2), \"Moss\"");
    one(&mut t, "Grass", "world.plant(\"grass\", height=.3, width=.3, n=12, seed=2), \"Grass\"");
    one(&mut t, "House", "world.house(\"timber\", seed=1)");
    one(&mut t, "Steps", "world.stairs(\"stone\", height=1, width=2, run=2), \"Stone\"");
    one(&mut t, "Run", "world.water(world.stairs(\"stone\", height=1, width=2, run=2), width=.6, at=1, low=.3, seed=5)");
    if roll(4) == 0 { one(&mut t, "Tower", "world.rock((14, 14, 25), \"tower\", hollow={\"width\": 4, \"height\": 5, \"depth\": 5}), \"Stone\"") }
    let tower = t.contains("SM_Tower");
    let eye = ["eye=(0, -14), look=(0, 20), up=2", "eye=(3, -10, 6), look=(1, 30, 2), lens=20", "eye=(-9, 2), look=(9, 0), lens=60"][roll(3)];
    let none = roll(12) == 0;
    t += &format!("p = world.place(land, {}wild=0)\n", if none { String::new() } else { format!("{eye}, ") });
    if !none && roll(2) == 0 { t += &format!("p.sky(\"{}\", sun=({}, {}){})\n", ["cumulus", "night", "dusk", "clear"][roll(4)], roll(300) as i32 - 150, [2, 8, 19, 40][roll(4)], ["", ", air=\"valley\"", ", air=\"valley\", hold=True"][roll(3)]) }
    if roll(3) > 0 { t += "p.put(Rock, at=(3, 6))\n" }
    let names = ["Tree", "Rock", "Box", "Moss", "Grass", "Steps"];
    for _ in 0..1 + roll(7) {
        let (a, b) = (names[roll(6)], names[roll(6)]);
        let (x, y) = (roll(30) as i32 - 15, roll(30) as i32 - 12);
        t += &match roll(16) {
            0 => format!("p.put({a}, at=({x}, {y}), yaw={}, sink=.1)\n", roll(360)),
            1 => format!("p.put({a}, at=({x}, {y}), rot=({}, {}, {}))\n", roll(60), roll(40), roll(360)),
            2 => format!("p.put({a}, at=({x}, {y}), lean=.{}, yaw={})\n", 1 + roll(9), roll(90)),
            3 if !none => format!("p.put({a}, x=.{}, far={}, z={})\n", 1 + roll(9), 4 + roll(20), roll(9)),
            4 => format!("p.put({a}, at=(3, 6), on=Rock)\n"),
            5 => "p.put(Steps, at=(-4, 2), yaw=33)\np.put(Run, same=Steps)\n".into(),
            6 => format!("p.row([House, Box], [(-12, {y}), (0, 3), (12, {})], wide={}, gap=.{}, bend=0)\n", y / 2, [0, 5, 7][roll(3)], roll(9)),
            7 => format!("p.row([Box, Rock], [(-14, {y}), (14, {x})], every={}, wide={}, side=\"{}\")\n", 2 + roll(4), roll(4), ["both", "left", "right"][roll(3)]),
            8 => format!("p.mist(({x}, {y}), r={}, much=.4{})\n", 2 + roll(9), ["", ", z=3"][roll(2)]),
            9 if tower => format!("p.put(Tower, at=(6, 18), yaw={})\np.put(Box, into=Tower)\n", roll(360)),
            _ => {
                let mut o = format!("p.strew({}, {}", [format!("{a}"), format!("{{{a}: 3, {}: 1}}", if a == b { "House" } else { b })][roll(2)], [format!("n={}", 5 + roll(300)), format!("per_m2=.{}", 1 + roll(9)), "per_m2=.05".into()][roll(3)]);
                let mut may = |x: usize, w: String| { if roll(x) == 0 { o += ", "; o += &w } };
                may(4, "clump=.7".into()); may(6, "patch=4".into()); may(4, "keep=1.5".into()); may(3, "slope=(0, 70)".into()); may(8, "height=(0, 6)".into());
                may(3, "tilt=.8".into()); may(6, "tumble=True".into()); may(4, "sink=.05".into()); may(3, "tint=.3".into()); may(3, "scale=(.4, 1.6)".into());
                may(4, "far=(0, 25)".into()); may(4, "thin=8".into()); may(4, "near={Rock: 3}".into()); may(4, "off={Rock: 1}".into());
                may(if wet { 3 } else { 40 }, "near=(\"water\", 4)".into()); may(if wet { 4 } else { 40 }, "off=(\"path\", 1)".into());
                may(4, "on=Rock".into()); may(6, "sight=Rock".into()); may(9, "seed=8".into());
                if o.matches("near=").count() > 1 { o = o.replace(", near=(\"water\", 4)", "") }
                if o.matches("off=").count() > 1 { o = o.replace(", off=(\"path\", 1)", "") }
                o + ")\n"
            }
        };
    }
    t
}

//! What one reads who never wrote a recipe: a person and a prop from an empty file to a picture, and what each other
//! topic is for and costs to read.

pub const START: &str = r##"From an empty file to a picture. Copy one, build it, then change a line at a time: what did not change is not built again.

A person: body, hair, clothes from the skin out, paint, a clip, a picture. This order; each line is optional.
```
f = Figure("SK_Mara")                                    # figures are SK_, props SM_
f.human(height=1.70, masc=.2, muscle=.55, age=30)         # skeleton and skin; art_spec("figures") has its sliders
f.hair("bob", seed=2)
f.twist()                                                 # limbs keep their shape when they bend
f.shoes("ankle", "Boot")                                  # before trousers: these go in or over them
f.add(cloth.wear("trousers", on=f, fabric="canvas"), "Canvas")
f.add(cloth.wear("shirt", on=f, fabric="linen", sleeve=.6), "Linen")
f.texture(tex.body(f, skin="#c98f6d", hair="#3a2a20") | {"Boot": tex.like("leather", color="#3b2618", wear=.4), "Canvas": tex.like("cloth", color="#4b5140", dirt=.2), "Linen": tex.like("cloth", color="#cfc4a8", dirt=.15)}, size=2048)
f.done()                                                  # clips come after it
f.clip("Idle", loop=True).idle(4, stance="relaxed")
render("mara", of={"of": "SK_Mara", "clip": "Idle"}, light="soft", floor="#3b332c", background="#2a2622", size=[800, 1200],
       camera=[{"name": "whole", "turn": -20, "tilt": 4}, {"name": "face", "on": "head", "near": .25, "turn": -25}])
```
A prop: solids joined and cut, sculpted a little, painted.
```
a = Asset("SM_Stool")
seat = solid.cyl(.17, .04, at=(0, 0, .44), seg=64).weather("wood", age=.4)
a.add(seat, "Oak")
for i in range(3):
    t = math.radians(i * 120)
    a.add(solid.tube([(.10 * math.cos(t), .10 * math.sin(t), .425), (.17 * math.cos(t), .17 * math.sin(t), 0)], .016, seg=20), "Oak")
a.texture({"Oak": tex.like("wood", kind="oak", wear=.4, dirt=.3)}, size=2048)
a.done()
render("stool", of="SM_Stool", light="product", floor="#7d7a75")
```
Then: relay-art build x.star    each line of the answer is an asset or a clip; an error says line, column and what to write
      relay-art render x.star name=mara draft=true    small and quick; without draft the finished one
      relay-art film x.star clip=Idle    the move in clay, before anything is painted
A beast: f.beast("wolf") in place of human() and clothes; tex.body(f) paints its Fur too.
What costs first-timers a round: metres everywhere (a lock of hair is .01, not 1); clothes in the order they are put on; a cape
or a sash hangs with f.add(.., swing=True), a skirt does so by itself; f.gloves(..) before f.grip(..); a face or a hand is judged
close, camera={"on": "head", "near": .2}; texture size 1024 while you work, 4096 at the end.
check before export, which writes nothing while a check fails: each finding ends in the word to write."##;

/// Each topic, what it is for, in the order one needs them.
const FOR: &[(&str, &str)] = &[
    ("start", "a first person or prop, whole"), ("solids", "cuts, bevels, bends, files, fewer triangles, broken pieces"), ("modelling", "rope, chain, sweeps, copies, bolts, gears, text"),
    ("sculpt", "any prop seen close: worn, chipped, cracked"), ("generators", "rocks, land, trees, walls, roofs, barrels"), ("buildings", "portals, tracery, temples, ruins"), ("figures", "people, beasts, anything with bones"),
    ("life", "a bird, a fish, a spider, a skeleton"), ("cloth", "clothes, blankets, curtains, pillows"), ("sewing", "pleats, ruffles, puffed sleeves, trims"), ("hair", "hair, beards, brows, fur"), ("armour", "plates that fit a body, ornament on anything"), ("forge", "swords, hinges, handles, rivets, welds"), ("weapons", "axes, bows, staffs, shields"),
    ("guns", "pistols to rifles, that move"), ("gunparts", "guns of mixed parts"), ("robots", "drone, spider, humanoid, mech"), ("vehicles", "cars, boats, ships"), ("rooms", "furniture, whole rooms"), ("textures", "painted maps"), ("materials", "glass, silk, skin, glow"),
    ("clips", "animation and looking at it"), ("acting", "grips, fights, idles, faces, walk sets"), ("moving", "slopes, stairs, climbing, water, air"), ("physics", "heaps, falls, breaking, chains, ragdolls"),
    ("render", "finished pictures"), ("atmosphere", "haze, smoke, fire"), ("effects", "orbs, beams, lightning, trails"), ("sky", "weather, clouds, sun"), ("places", "forests, fields: copies without number"), ("covers", "moss, snow, grass on what is there"), ("water", "streams, falls, pools, the sea"), ("review", "is it like the picture, is it done"), ("show", "in front of the person"), ("checks", "art.toml, accepting a finding"), ("layout", "a level's things"), ("perf", "what costs time"),
];

/// A topic's tokens, about: code-like English has under four characters to one.
pub fn tokens(text: &str) -> usize { (text.len() as f64 / 370.).ceil() as usize * 100 }

/// A line of all topics with what each costs to read.
pub fn topics() -> String {
    FOR.iter().map(|(n, what)| format!("{n} ({what}) {}", tokens(crate::spec::topic(n).unwrap_or_default()))).collect::<Vec<_>>().join(", ")
}

#[cfg(test)]
mod tests {
    #[test]
    fn every_topic_is_told_of_with_what_it_costs() {
        let core = crate::spec::topic("core").unwrap();
        for t in crate::spec::TOPICS.replace(" or ", ", ").split(", ").filter(|t| *t != "core") {
            assert!(super::FOR.iter().any(|f| f.0 == t.trim()) && core.contains(&format!("{} (", t.trim())), "{t}");
        }
        assert!(!core.contains("{topics}") && super::tokens(core) <= 1500 && super::tokens(super::START) <= 1300, "{} {}", super::tokens(core), super::tokens(super::START));
    }
}

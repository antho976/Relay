//! What things are made of: how heavy, how grippy, how springy. Told by the words in a material's
//! name, so `OldGold_Trim` weighs as gold does.

/// A stuff: kilograms a cubic metre, how it grips and springs, and how much a round thing of it is
/// held back as it rolls (a share of its own radius).
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Stuff { pub name: &'static str, pub density: f64, pub friction: f64, pub bounce: f64, pub roll: f64, pub thick: f64 }

const fn s(name: &'static str, density: f64, friction: f64, bounce: f64, roll: f64, thick: f64) -> Stuff { Stuff { name, density, friction, bounce, roll, thick } }

/// What a thing of no known stuff is: about as heavy as hard wood.
pub const UNKNOWN: Stuff = s("unknown", 900., 0.5, 0.15, 0.02, 0.003);

/// `thick`: how thick an open sheet of it is taken to be.
const ALL: [Stuff; 35] = [
    s("steel", 7850., 0.5, 0.25, 0.006, 0.0015), s("iron", 7300., 0.55, 0.2, 0.008, 0.002), s("gold", 19300., 0.45, 0.12, 0.01, 0.0005), s("silver", 10490., 0.45, 0.15, 0.01, 0.0008),
    s("brass", 8500., 0.42, 0.25, 0.007, 0.001), s("bronze", 8800., 0.42, 0.25, 0.007, 0.0015), s("copper", 8960., 0.45, 0.18, 0.008, 0.001), s("lead", 11340., 0.55, 0.04, 0.03, 0.002),
    s("aluminium", 2700., 0.45, 0.25, 0.008, 0.0015), s("tin", 7290., 0.45, 0.15, 0.01, 0.0006), s("stone", 2600., 0.65, 0.12, 0.012, 0.02), s("brick", 1900., 0.7, 0.08, 0.02, 0.02),
    s("wood", 680., 0.5, 0.22, 0.015, 0.01), s("glass", 2500., 0.35, 0.15, 0.006, 0.003), s("crystal", 2650., 0.4, 0.15, 0.008, 0.003), s("clay", 1900., 0.55, 0.1, 0.012, 0.005),
    s("bone", 1500., 0.5, 0.18, 0.03, 0.004), s("cloth", 350., 0.6, 0., 0.15, 0.001), s("leather", 900., 0.6, 0.08, 0.06, 0.002), s("rope", 600., 0.65, 0.02, 0.12, 0.008),
    s("paper", 750., 0.4, 0.05, 0.05, 0.0002), s("straw", 120., 0.6, 0.03, 0.2, 0.003), s("rubber", 1150., 0.9, 0.7, 0.02, 0.003), s("plastic", 1050., 0.38, 0.4, 0.01, 0.002),
    s("foam", 60., 0.6, 0.2, 0.08, 0.01), s("flesh", 1010., 0.6, 0.04, 0.12, 0.01), s("hair", 400., 0.5, 0., 0.2, 0.001), s("fruit", 850., 0.5, 0.15, 0.03, 0.002),
    s("bread", 350., 0.6, 0.08, 0.08, 0.005), s("wax", 920., 0.45, 0.1, 0.02, 0.003), s("earth", 1600., 0.75, 0.02, 0.1, 0.05), s("ice", 917., 0.06, 0.1, 0.005, 0.01),
    s("snow", 350., 0.4, 0., 0.15, 0.03), s("coal", 1350., 0.6, 0.08, 0.05, 0.005), s("leaf", 500., 0.5, 0., 0.2, 0.0003),
];

/// Words that mean one of them, the surer first.
const WORDS: [(&str, &[&str]); 35] = [
    ("gold", &["gold", "gilt", "gild"]), ("silver", &["silver", "platin"]), ("brass", &["brass"]), ("bronze", &["bronze"]), ("copper", &["copper"]), ("iron", &["iron", "rust"]),
    ("lead", &["pewter"]), ("aluminium", &["alumin"]), ("tin", &["tinplate"]), ("steel", &["steel", "metal", "chrome", "blade", "armor", "armour", "mail", "chain"]),
    ("rubber", &["rubber", "tyre", "tire"]), ("foam", &["foam", "sponge", "cushion", "pillow", "mattress"]), ("plastic", &["plastic", "vinyl", "nylon", "acrylic"]),
    ("brick", &["brick"]), ("clay", &["clay", "ceramic", "porcelain", "terracotta", "pottery", "earthenware"]), ("glass", &["glass", "bottle", "window"]),
    ("crystal", &["crystal", "gem", "ruby", "emerald", "sapphire", "diamond", "amethyst", "quartz", "jewel", "pearl"]), ("stone", &["stone", "rock", "granite", "marble", "slate", "concrete", "plaster", "basalt", "obsidian", "rubble", "cement"]),
    ("bone", &["bone", "skull", "ivory", "horn", "antler", "tooth", "teeth", "skeleton"]), ("leather", &["leather", "hide", "strap", "belt"]), ("rope", &["rope", "cord", "twine", "string"]),
    ("paper", &["paper", "book", "page", "parchment", "card", "scroll"]), ("straw", &["straw", "hay", "thatch", "wicker"]), ("wood", &["wood", "oak", "pine", "walnut", "mahogany", "plank", "timber", "bark", "birch", "ebony", "log"]),
    ("cloth", &["cloth", "fabric", "linen", "velvet", "silk", "wool", "cotton", "felt", "canvas", "carpet", "curtain", "veil", "robe", "satin", "burlap"]), ("hair", &["hair", "fur", "mane", "feather"]),
    ("flesh", &["flesh", "skin", "meat", "fish", "body"]), ("fruit", &["fruit", "apple", "orange", "pumpkin", "melon", "potato", "vegetable"]), ("bread", &["bread", "cheese", "cake"]), ("wax", &["wax", "candle", "soap"]),
    ("ice", &["ice"]), ("snow", &["snow"]), ("coal", &["coal", "ember", "ash"]), ("leaf", &["leaf", "leaves", "grass", "petal", "flower"]), ("earth", &["earth", "soil", "dirt", "mud", "sand", "gravel", "clod"]),
];

/// The words `made_of=` takes.
pub fn names() -> Vec<&'static str> { ALL.iter().map(|s| s.name).collect() }

pub fn named(name: &str) -> Option<Stuff> { ALL.iter().find(|s| s.name == name).copied() }

/// The stuff a material's name speaks of.
pub fn of(name: &str) -> Option<Stuff> {
    let low = name.to_lowercase();
    if let Some(s) = named(&low) { return Some(s) }
    // Short words only whole: "ice" is not in "device", nor "ash" in "washer".
    let whole: Vec<String> = {
        let mut out = vec![String::new()];
        let mut last = ' ';
        for c in name.chars() {
            if !c.is_alphabetic() || c.is_uppercase() && last.is_lowercase() { out.push(String::new()) }
            if c.is_alphabetic() { out.last_mut().expect("one").extend(c.to_lowercase()) }
            last = c;
        }
        out
    };
    let has = |w: &str| if w.len() <= 4 { whole.iter().any(|x| x == w || x.strip_suffix('s') == Some(w) || w.len() == 4 && x.starts_with(w)) } else { low.contains(w) };
    if whole.iter().any(|w| w == "lead") { return named("lead") }
    WORDS.iter().find(|(_, words)| words.iter().any(|w| has(w))).and_then(|(n, _)| named(n))
}

#[cfg(test)]
mod tests {
    #[test]
    fn a_material_is_told_by_the_words_in_its_name() {
        for (n, want) in [("OldGold_Trim", "gold"), ("BlackSteel", "steel"), ("MI_Oak_Planks", "wood"), ("Limestone", "stone"), ("Porcelain", "clay"), ("Ice", "ice"), ("Candle", "wax"), ("lead", "lead"), ("LeatherStraps", "leather")] {
            assert_eq!(super::of(n).map(|s| s.name), Some(want), "{n}");
        }
        for n in ["Device", "Washer", "Dark", "M1", "Leader"] { assert_eq!(super::of(n), None, "{n}") }
        for (n, _) in super::WORDS { assert!(super::named(n).is_some(), "{n}") }
    }
}

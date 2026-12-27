//! `c/world` beside `src/world`: every shape the repository's recipes ask of it, and made-up ones of every kind with every word it can
//! be given, impossible ones too. N=, SEED= as in the other parts' tests.

#[path = "c_solid/both.rs"]
#[allow(dead_code)]
mod solids;
#[path = "c_solid/sculpted.rs"]
#[allow(dead_code)]
mod sculpted;
#[path = "c_world/both.rs"]
#[allow(dead_code)]
mod both;
use both::Rng;
use rayon::prelude::*;
use relay_art::engine::Engine;
use relay_art::model::Op;
use relay_art::recipe::{Shape, Solid};
use relay_art::world::*;
use std::collections::BTreeMap;

fn tell(done: Vec<(String, String, Result<usize, String>)>) {
    let mut by: BTreeMap<String, [usize; 3]> = BTreeMap::new();
    let mut bad: BTreeMap<String, Vec<String>> = BTreeMap::new();
    for (kind, name, r) in done {
        match r { Ok(n) => { let k = by.entry(kind).or_default(); *k = [k[0] + 1, k[1] + n, k[2] + (n == 0) as usize] } Err(e) => bad.entry(kind).or_default().push(format!("{name}: {e}")) }
    }
    println!("shapes, numbers alike, given up by the Rust: {by:?}");
    for (k, l) in &bad { println!("== {k}: {} part", l.len()); l.iter().take(3).for_each(|e| println!("  {}", e.chars().take(900).collect::<String>())); }
    assert!(bad.is_empty());
}
fn named(g: &Grown) -> String { let s = format!("{:?}", g.what); s.split('(').next().unwrap().to_string() }

/// All that is grown in a shape and in what it is made of.
fn found(s: &Shape, out: &mut Vec<Grown>) {
    if let Shape::Solid(o) = s { if let Solid::Model(m) = &**o { if let Op::Grown(g) = &**m { out.push(g.clone()) } } }
    solids::below(s).into_iter().for_each(|s| found(s, out));
}
#[test]
fn recipes() {
    let all = every();
    tell(all.par_iter().map(|g| (named(g), "a recipe's".into(), both::grown(g, 1))).collect());
}
/// SPEED=1 THREADS=n: seconds of each kind, one shape after another, the least of three.
#[test]
fn speed() {
    if std::env::var_os("SPEED").is_none() { return }
    let threads: u32 = std::env::var("THREADS").ok().and_then(|n| n.parse().ok()).unwrap_or(1);
    let mut of = std::collections::BTreeMap::<String, [f64; 2]>::new();
    let pool = rayon::ThreadPoolBuilder::new().num_threads(threads as usize).build().unwrap();
    for g in every() { let t = pool.install(|| both::seconds(&g, threads)); let o = of.entry(named(&g)).or_default(); (0..2).for_each(|i| o[i] += t[i]); if std::env::var_os("EACH").is_some() { println!("{:.1} ms, in C {:.1}: {:.200}", t[0] * 1e3, t[1] * 1e3, format!("{g:?}")) } }
    for (k, t) in of { println!("{k}: {:.3} s in Rust, {:.3} s in C, {:.0} %", t[0], t[1], t[1] / t[0] * 100.) }
}
fn every() -> Vec<Grown> {
    let e = Engine::default();
    let only = std::env::var("RECIPE").unwrap_or_default();
    let kind = std::env::var("KIND").unwrap_or_default();
    let mut all: Vec<Grown> = Vec::new();
    for f in std::fs::read_dir("recipes").unwrap().map(|f| f.unwrap().path()) {
        let file = f.file_name().unwrap().to_str().unwrap().to_string();
        if !file.ends_with(".star") || !file.contains(&only) { continue }
        let Ok(r) = e.recipe(&file, &std::fs::read_to_string(&f).unwrap()) else { println!("{file} is not read"); continue };
        for a in &r.assets { for p in &a.parts { found(&p.shape, &mut all) } }
    }
    let mut seen = std::collections::HashSet::new();
    all.retain(|g| named(g).contains(&kind) && seen.insert(format!("{g:?}")));
    all
}

struct Made(Rng);
impl Made {
    fn real(&mut self, a: f64, b: f64) -> f64 { a + (b - a) * self.0.f() as f64 }
    fn upto(&mut self, n: usize) -> usize { self.0.next() as usize % n }
    fn may(&mut self, share: f64) -> bool { (self.0.f() as f64) < share }
    fn one<'a>(&mut self, of: &[&'a str]) -> &'a str { of[self.upto(of.len())] }
    /// Mostly a likely one; now and then one that is none, but not 0: the Rust lays stones without end there.
    fn size(&mut self, a: f64, b: f64) -> f64 { match self.upto(60) { 0 => a * 0.03, 1 => -self.real(a, b), 2 => a * 0.1, 3 => b * 2.5, _ => self.real(a, b) } }
    fn part(&mut self) -> f64 { match self.upto(8) { 0 => 0., 1 => 1., _ => self.real(0., 1.) } }
    fn seed(&mut self) -> u64 { match self.upto(6) { 0 => 0, 1 => u64::MAX - self.0.next() as u64, _ => self.0.next() as u64 % 500 } }
    fn level(&mut self) -> u8 { [0, 0, 0, 1, 1, 2, 3][self.upto(7)] }
}
fn made(what: &str, n: u32, make: impl Fn(&mut Made) -> (Kind, u8) + Sync) {
    let n: u32 = std::env::var("N").ok().and_then(|n| n.parse().ok()).unwrap_or(n);
    let seed: Option<u32> = std::env::var("SEED").ok().and_then(|n| n.parse().ok());
    let done = (0..n).into_par_iter().filter(|i| seed.is_none_or(|s| *i == s)).map(|i| {
        let mut m = Made(Rng(i.wrapping_mul(2_654_435_761) | 1));
        let (k, parts) = make(&mut m);
        let level = m.level();
        let mut all = 0;
        for part in 0..parts { match both::grown(&Grown { what: k.clone(), part, level }, [1, 4][i as usize % 2]) { Ok(n) => all += n, Err(e) => return (what.to_string(), format!("made up {i}, part {part}"), Err(e)) } }
        (what.to_string(), String::new(), Ok(all))
    }).collect();
    tell(done);
}

#[test]
fn kits() {
    made("kit", 1500, |m| {
        let (what, kinds): (&str, &[&str]) = [("wall", &kit::WALLS[..]), ("arch", &[""]), ("column", &kit::COLUMNS), ("stairs", &kit::STAIRS), ("roof", &kit::ROOFS), ("floor", &kit::FLOORS), ("fence", &kit::FENCES), ("wall", &kit::WALLS)][m.upto(8)];
        let kind = m.one(kinds);
        let size = match what { "floor" => [m.size(0.5, 6.), m.size(0.5, 6.), m.size(0.03, 0.3)], "column" => [m.size(0.2, 1.4), m.size(0.2, 1.4), m.size(0.8, 7.)], "fence" => [m.size(0.5, 7.), m.size(0.04, 0.2), m.size(0.5, 2.2)], "wall" => [m.size(0.6, 8.), m.size(0.1, 0.9), m.size(0.8, 5.)], _ => [m.size(0.6, 6.), m.size(0.3, 5.), m.size(0.5, 5.)] };
        let open = (0..if what == "wall" { m.upto(4) } else { 0 }).map(|_| [m.real(0., size[0].abs().max(0.1)), m.size(0.4, 1.6), m.size(0.5, 2.4), if m.may(0.5) { 0. } else { m.real(0., 1.5) }]).collect();
        let k = kit::Kit { what: what.into(), kind: kind.into(), size, seed: m.seed(), age: m.part(), n: if m.may(0.7) { 0 } else { m.upto(30) as u32 }, open, round: m.may(0.4), gable: if m.may(0.7) { 0. } else { m.real(0., size[2].abs()) }, end: m.may(0.5), grime: if m.may(0.5) { 0. } else { m.part() }, foot: m.may(0.5) };
        let parts = kit::mats(what, kind).len() as u8;
        (Kind::Kit(k), parts)
    });
}

#[test]
fn trees() {
    made("tree", 260, |m| {
        let kind = m.one(&tree::KINDS);
        let mut own = tree::Own::default();
        if m.may(0.5) {
            if m.may(0.6) { own.crown = Some(m.one(&tree::CROWNS).into()) }
            if m.may(0.5) { own.leaf = Some(m.one(&tree::LEAVES).into()) }
            if m.may(0.4) { own.clear = Some(m.real(0., 0.85)) }
            if m.may(0.4) { own.twist = Some(m.real(0., 3.)) }
            if m.may(0.4) { own.roots = Some(m.real(0., 1.)) }
            if m.may(0.3) { own.gnarl = Some(m.real(0., 3.)) }
            if m.may(0.3) { own.thick = Some(m.real(0.3, 3.)) }
            if m.may(0.4) { own.heart = Some(m.part()) }
        }
        let high = if kind == "bush" { m.real(0.3, 4.) } else { m.real(1.5, 30.) };
        let parts = if own.heart.is_some() { 3 } else { 2 };
        (Kind::Tree(tree::Tree { kind: kind.into(), high, wide: high * m.real(0.2, 1.4), seed: m.seed(), leaves: m.real(0., 1.6), lean: if m.may(0.6) { [0.; 2] } else { [m.real(-2., 2.), m.real(-2., 2.)] }, own, tris: if m.may(0.5) { None } else { Some(m.upto(150_000) as u32) } }), parts)
    });
}

fn body(m: &mut Made) -> Shape {
    let size = [m.real(0.5, 5.), m.real(0.2, 4.), m.real(0.5, 6.)];
    let on = Shape::Box { size, bev: if m.may(0.5) { 0. } else { 0.03 }, seg: 1 };
    if m.may(0.5) { on } else { Shape::Solid(Box::new(Solid::Model(Box::new(Op::Grown(Grown { what: Kind::Kit(kit::Kit { what: "wall".into(), kind: "ashlar".into(), size: [size[0], 0.4, size[2]], seed: m.seed(), age: m.part(), n: 0, open: vec![[size[0] / 2., 0.9, 1.6, 0.]], round: true, gable: 0., end: false, grime: 0., foot: false }), part: 0, level: 1 }))))) }
}
#[test]
fn plants() {
    made("plant", 1600, |m| {
        let kind = m.one(&["grass", "reed", "fern", "ivy", "meadow", "roots", "stump", "mushroom", "crystal", "flowers", "moss", "litter", "log", "snag", "vines", "rootfall"]);
        let on = if kind == "ivy" && !m.may(0.05) { Some(body(m)) } else { None };
        let n = match kind { "grass" | "reed" | "meadow" | "moss" | "litter" => m.upto(400), "ivy" => 1 + m.upto(9), "roots" | "stump" => m.upto(12), _ => m.upto(24) } as u32;
        (Kind::Plant(plant::Plant { kind: kind.into(), high: m.size(0.1, 3.), wide: m.size(0.1, 3.), n, seed: m.seed(), on, at: if m.may(0.7) { None } else { Some([m.real(-1., 1.), m.real(-2., 0.), 0.]) } }), if matches!(kind, "ivy" | "meadow" | "mushroom" | "flowers" | "litter" | "log" | "snag" | "vines") { 2 } else { 1 })
    });
}

#[test]
fn props() {
    made("prop", 900, |m| {
        let what = m.one(&["barrel", "crate", "chest", "bucket", "book", "bottle", "pot", "ladder", "sack", "cart", "tent", "lamp", "sign"]);
        let kind = match what { "bottle" => m.one(&prop::BOTTLES), "pot" => m.one(&prop::POTS), "sign" => m.one(&["OPEN", "BAR 24", "NOODLES!", "A-Z.", "X", " ", "QUICKLY JUMP", "0123456789", "FGWVH", "é?a"]), _ => "" };
        let base = match what { "barrel" => [0.6, 0.6, 0.9], "crate" => [0.7, 0.5, 0.5], "chest" => [0.9, 0.5, 0.55], "bucket" => [0.3, 0.3, 0.33], "book" => [0.16, 0.24, 0.05], "bottle" => [0.08, 0.08, 0.3], "pot" => [0.3, 0.3, 0.4], "ladder" => [0.45, 0.07, 3.], "sack" => [0.46, 0.4, 0.62], "cart" => [1.3, 2.6, 1.1], "tent" => [2.4, 3., 1.9], "lamp" => [0.46, 0.46, 3.6], _ => [1.6, 0.2, 0.6] };
        let odd = m.may(0.2);
        let size = base.map(|b| b * if odd { m.size(0.2, 3.) } else { m.real(0.7, 1.4) });
        (Kind::Prop(prop::Prop { what: what.into(), kind: kind.into(), size, seed: m.seed(), age: m.part() }), prop::mats(what).len() as u8)
    });
}

#[test]
fn rocks() {
    made("rock", 90, |m| {
        let big = m.real(0.1, 12.);
        (Kind::Rock(rock::Rock { size: std::array::from_fn(|_| big * m.real(0.3, 1.)), kind: m.one(&rock::KINDS).into(), seed: m.seed(), rough: m.part(), fine: [8, 24, 48, 90, 500][if m.may(0.02) { 4 } else { m.upto(4) }] }), 1)
    });
    made("massif", 60, |m| {
        let kind = m.one(&massif::KINDS);
        let size = massif::usual(kind).map(|x| x * m.real(0.6, 1.4));
        let hollows = (0..m.upto(3)).map(|_| [m.real(-180., 180.), m.real(0., size[2] * 0.5), m.real(3., 14.), m.real(3., 16.), m.real(4., 20.)]).collect();
        (Kind::Massif(massif::Massif { size, kind: kind.into(), seed: m.seed(), rough: m.part(), beds: m.real(0., 2.), bed: if m.may(0.6) { 0. } else { m.real(1., 9.) }, scree: if m.may(0.5) { massif::scree(kind) } else { m.part() * 0.5 }, hollows, fine: 24 + m.upto(90) as u32 }), 1)
    });
}

fn a_land(m: &mut Made, marked: bool) -> land::Land {
    let size = m.real(60., 900.);
    let half = size / 2.;
    let res = [33, 65, 100, 129, 200, 257, 257, 513][m.upto(if marked { 7 } else { 8 })];
    let least = size / res as f64 * 2.6;
    let at = |m: &mut Made, k: f64| [m.real(-half * k, half * k), m.real(-half * k, half * k)];
    let mut marks = course::Marks::default();
    if marked {
        for _ in 0..1 + m.upto(2) { let n = [1, 2, 3, 5][m.upto(4)]; let w = m.real(least * 0.95, least * 5.); marks.streams.push(course::Stream { at: (0..n).map(|_| at(m, 0.95)).collect(), width: w, depth: m.real(0.1, w * 0.3), falls: if m.may(0.5) { None } else { Some(m.upto(9) as u32) }, stones: [0., 1., 1., 0.3, 2.5][m.upto(5)] }) }
        for _ in 0..m.upto(3) { marks.pools.push(course::Pool { at: at(m, 0.9), r: m.real(least * 0.5, least * 6.), depth: m.real(0.2, 6.) }) }
        for _ in 0..m.upto(3) { let n = 1 + m.upto(4); marks.paths.push(course::Path { at: (0..n).map(|_| at(m, 1.)).collect(), width: m.real(least, least * 3.) }) }
        if m.may(0.3) { marks.lake = Some(m.real(0., 20.)) }
    }
    let plan = if m.may(0.2) { let n = 2 + m.upto(7); Some((n as u32, (0..n * n).map(|_| m.part() as f32).collect())) } else { None };
    let pads = (0..m.upto(3)).map(|_| { let p = at(m, 0.8); [p[0], p[1], m.real(2., 40.), m.real(0., 40.)] }).collect();
    land::Land { size, high: m.real(3., size * 0.5), kind: m.one(&land::KINDS).into(), seed: m.seed(), res, erode: [1., 1., 0., 0.4, 3.][m.upto(5)], plan, pads, marks, tris: [200, 3000, 20_000, 60_000][m.upto(4)] }
}
#[test]
fn lands() {
    made("land", 60, |m| (Kind::Land(a_land(m, false)), 1));
    made("land with water", 60, |m| (Kind::Land(a_land(m, true)), 1));
}
#[test]
fn waters() {
    made("a land's", 90, |m| (Kind::Water(Box::new(water::Water::Of(a_land(m, true)))), 3));
    made("falls", 160, |m| {
        let high = m.real(1., 60.);
        let on = if m.may(0.5) { None } else { let big = m.real(1., 1.6) * high; Some(Shape::Solid(Box::new(Solid::Model(Box::new(Op::Grown(Grown { what: Kind::Rock(rock::Rock { size: [big, big * 0.8, big], kind: m.one(&rock::KINDS).into(), seed: m.seed(), rough: m.part(), fine: 24 }), part: 0, level: 0 })))))) };
        (Kind::Water(Box::new(water::Water::Falls(water::Falls { high, wide: m.real(0.2, high * 0.5), seed: m.seed(), on, face: m.real(-180., 180.), low: if m.may(0.7) { 0. } else { m.real(-1., high * 0.3) }, out: m.real(0., 4.) }))), 1)
    });
    made("terraces", 120, |m| (Kind::Water(Box::new(water::Water::Terraces(water::Terraces { wide: m.size(2., 40.), drop: m.real(0., 12.), run: m.size(2., 40.), n: m.upto(30) as u32, size: m.real(0.5, 6.), seed: m.seed() }))), 3));
    made("steps", 300, |m| {
        let size = [m.real(1., 8.), m.real(0.5, 9.), m.real(0.2, 6.)];
        (Kind::Water(Box::new(water::Water::Down(water::Down { size, n: m.upto(16) as u32, wide: m.real(0.1, size[0]), at: m.real(0., size[0]), low: m.real(0., 2.), pool: if m.may(0.5) { None } else { Some(m.real(0., size[2])) }, seed: m.seed() }))), 2)
    });
}

#[test]
fn houses() {
    made("house", 400, |m| {
        let odd = m.may(0.1);
        let size = [5.6, 8., 2.7].map(|x| x * if odd { m.real(0.3, 3.) } else { m.real(0.7, 1.6) });
        (Kind::House(house::House { kind: m.one(&house::KINDS).into(), roof: m.one(&["slate", "shingle", "clay"]).into(), front: m.one(&house::FRONTS).into(), size, storeys: 1 + m.upto(5) as u32, jetty: if m.may(0.4) { 0. } else { m.real(0., 0.7) }, ridge: m.real(0.5, 5.), lit: m.part(), shop: m.may(0.4), age: m.part(), seed: m.seed() }), 8)
    });
}

#[test]
fn gothics() {
    for (what, many) in [("portal", 90), ("window", 120), ("temple", 40), ("pier", 60), ("pinnacle", 60)] {
        made(what, many, |m| {
            let size = [m.real(0.5, 20.), m.real(0.2, 6.), m.real(1., 40.)];
            let small = what == "temple";
            (Kind::Gothic(gothic::Gothic { what: what.into(), size: if small { [size[0], size[1] * 5., size[2]] } else { size }, seed: m.seed(), orders: m.upto(if small { 5 } else { 8 }) as u32, lights: m.upto(9) as u32, petals: m.upto(20) as u32, point: m.real(0.3, 1.6), ring: m.may(0.6), gable: m.may(0.7), piers: m.may(0.7), wall: if m.may(0.5) { 0. } else { m.real(0., 4.) }, open: m.may(0.5) }), gothic::mats(what).len() as u8)
        });
    }
}

#[test]
fn pavings() {
    for kind in paving::KINDS {
        made(kind, 150, |m| {
            let slab = m.real(0.4, 2.);
            (Kind::Paving(paving::Paving { kind: kind.into(), size: [m.real(1., 16.), m.real(1., 16.), m.real(0.03, 0.4)], slab, line: slab * m.real(0.05, 0.3), drains: m.upto(4) as u32, age: m.part(), seed: m.seed() }), 4)
        });
    }
}

#[test]
fn castles() {
    let new = |m: &mut Made, what: &str, size: [f64; 3], n: u32| castle::Castle { what: what.into(), size, seed: m.seed(), n, roof: m.one(&castle::ROOFS).into(), root: if m.may(0.5) { 0. } else { m.real(0., 20.) }, tiers: m.upto(4) as u32, point: m.real(0.4, 1.5), lit: m.part(), on: None };
    made("tower", 100, |m| { let (size, n) = ([m.real(2., 20.), 0., m.real(4., 70.)], 3 + m.upto(12) as u32); (Kind::Castle(Box::new(new(m, "tower", size, n))), 5) });
    made("aqueduct", 60, |m| { let (size, n) = ([m.real(20., 200.), m.real(2., 9.), m.real(5., 50.)], m.upto(14) as u32); (Kind::Castle(Box::new(new(m, "aqueduct", size, n))), 5) });
    made("castle", 24, |m| { let (size, n) = ([m.real(30., 200.), m.real(30., 200.), m.real(20., 160.)], m.upto(34) as u32); (Kind::Castle(Box::new(new(m, "castle", size, n))), 5) });
}

fn shape(what: Kind, part: u8) -> relay_art::recipe::Shape {
    relay_art::recipe::Shape::Solid(Box::new(relay_art::recipe::Solid::Model(Box::new(relay_art::model::Op::Grown(Grown { what, part, level: 0 })))))
}
#[test]
fn ruins() {
    made("ruin", 60, |m| {
        let (seed, size) = (m.seed(), [m.real(1., 8.), m.real(0.6, 4.), m.real(2., 12.)]);
        let gothic = |what: &str| Kind::Gothic(gothic::Gothic { what: what.into(), size, seed, orders: 3, lights: 4, petals: 8, point: 1., ring: true, gable: true, piers: true, wall: 0., open: false });
        let what = m.one(&["portal", "window", "temple", "pier", "tower"]);
        let mut of: Vec<_> = if what == "tower" { (0..5).map(|k| shape(Kind::Castle(Box::new(castle::Castle { what: "tower".into(), size, seed, n: 8, roof: "battlements".into(), root: 0., tiers: 2, point: 1., lit: 0.2, on: None })), k)).collect() } else { (0..gothic::mats(what).len() as u8).map(|k| shape(gothic(what), k)).collect() };
        if m.may(0.3) { of.push(shape(Kind::House(house::House { kind: "stone".into(), roof: "slate".into(), front: "gable".into(), size: [5., 6., 2.5], storeys: 2, jetty: 0., ridge: 2., lit: 0., shop: false, age: 0.2, seed }), 0)) }
        let n = of.len();
        (Kind::Ruin(ruin::Ruin { brittle: (0..n).map(|k| k == 2).collect(), of, heap: m.upto(n) as u8, seed: m.seed(), gone: if m.may(0.1) { 0. } else { m.real(0.02, 1.) }, bites: m.upto(8) as u32, tilt: [m.real(-20., 20.), m.real(-20., 20.)], sunk: m.real(0., 2.), rubble: m.real(0., 2.), stone: m.real(0.2, 0.9) }), n as u8)
    });
}

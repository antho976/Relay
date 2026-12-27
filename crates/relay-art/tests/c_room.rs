//! `c/room` beside `src/world/room`: every piece of furniture and of a room, of every kind in every style, part by part, with what its parts
//! are of, where they lie and what of it moves; those of the repository's recipes, and made-up ones. N=, SEED= as in the other parts' tests.

#[path = "c_solid/both.rs"]
#[allow(dead_code)]
mod solids;
#[path = "c_solid/sculpted.rs"]
#[allow(dead_code)]
mod sculpted;
#[path = "c_world/both.rs"]
#[allow(dead_code)]
mod both;
#[path = "c_room/pieces.rs"]
#[allow(dead_code)]
mod pieces;
#[path = "c_room/painted.rs"]
#[allow(dead_code)]
mod painted;
use pieces::*;
use rayon::prelude::*;
use relay_art::world::room::{cook, light, seat, shell, shop::Only, small, soft, store, table, Piece, STYLES};
use std::collections::BTreeMap;

fn tell(done: Vec<(String, String, Result<usize, String>)>) {
    let (mut by, mut bad): (BTreeMap<String, [usize; 3]>, BTreeMap<String, Vec<String>>) = Default::default();
    for (kind, name, r) in done {
        match r { Ok(n) => { let k = by.entry(kind).or_default(); *k = [k[0] + 1, k[1] + n, k[2] + (n == 0) as usize] } Err(e) => bad.entry(kind).or_default().push(format!("{name}: {e}")) }
    }
    println!("shapes, numbers alike, given up by the Rust: {:?} of {} kinds", by.values().fold([0; 3], |a, b| [a[0] + b[0], a[1] + b[1], a[2] + b[2]]), by.len());
    for (k, l) in &bad { println!("== {k}: {}", l.len()); l.iter().take(1).for_each(|e| println!("  {}", e.chars().take(700).collect::<String>())); }
    assert!(bad.is_empty());
}
/// Every kind of every thing there is.
fn all() -> Vec<(&'static str, &'static str)> {
    let mut v = Vec::new();
    for (what, kinds) in [("seat", &seat::KINDS[..]), ("table", &table::TABLES), ("desk", &table::DESKS), ("shelf", &store::SHELVES), ("cupboard", &store::CUPBOARDS), ("bed", &soft::BEDS), ("rug", &soft::RUGS), ("lamp", &light::KINDS), ("things", &small::KINDS), ("wall", &shell::WALLS), ("floor", &shell::FLOORS), ("ceiling", &shell::CEILINGS), ("door", &shell::DOORS), ("window", &shell::WINDOWS), ("corner", &shell::MADE), ("kitchen", &["run"])] { v.extend(kinds.iter().map(|k| (what, *k))) }
    v
}
fn usual(what: &str, kind: &str, style: &str) -> [f64; 3] {
    match what { "seat" => seat::usual(kind, style), "table" | "desk" => table::usual(what, kind, style), "shelf" | "cupboard" => store::usual(what, kind, style), "bed" | "rug" => soft::usual(what, kind, style), "things" => small::usual(kind), "floor" | "ceiling" => [2., 2., 0.2], "wall" | "door" | "window" | "corner" => [2., shell::THICK, 3.], _ => light::usual(kind, style) }
}
struct Made(both::Rng);
impl Made {
    fn real(&mut self, a: f64, b: f64) -> f64 { a + (b - a) * self.0.f() as f64 }
    fn upto(&mut self, n: usize) -> usize { self.0.next() as usize % n }
    fn may(&mut self, share: f64) -> bool { (self.0.f() as f64) < share }
    fn share(&mut self) -> f64 { match self.upto(5) { 0 => 0., 1 => 1., _ => self.real(0., 1.) } }
}
fn piece(m: &mut Made, what: &str, kind: &str, style: &str, plain: bool) -> Piece {
    let mut with: Vec<String> = Vec::new();
    match what {
        "kitchen" => { with = if plain { cook::usual_run(style) } else { (0..1 + m.upto(6)).map(|_| cook::UNITS[m.upto(9)].to_string()).collect() } }
        "wall" | "corner" => {
            with.push(if plain { shell::usual("wall", style).into() } else { shell::MADE[m.upto(7)].into() });
            if kind == "door" { with.push(shell::DOORS[m.upto(5)].into()) }
            if kind == "window" { with.push(shell::WINDOWS[m.upto(5)].into()) }
        }
        _ => {}
    }
    let mut size = if what == "kitchen" { cook::size(&with, style) } else { usual(what, kind, style) };
    if !plain { for s in &mut size { *s *= m.real(0.72, 1.35) } if ["wall", "floor", "ceiling"].contains(&what) { size[0] = (1 + m.upto(8)) as f64 * 0.5; if what != "wall" { size[1] = (1 + m.upto(8)) as f64 * 0.5 } } }
    let share = |m: &mut Made, u: f64| if plain { u } else { m.share() };
    Piece { what: what.into(), kind: kind.into(), style: style.into(), size, n: if plain || m.may(0.5) { 0 } else { m.upto(9) as u32 }, open: share(m, 0.), fill: share(m, 0.6), age: share(m, 0.3), seed: if plain { 1 } else { m.upto(400) as u64 }, with, only: if plain { Only::All } else { match m.upto(4) { 0 => Only::Still, 1 => Only::Mover(m.upto(3) as u8), _ => Only::All } }, detail: if plain { 0 } else { [0, 0, 0, 1, 2][m.upto(5)] } }
}
fn run(n: u32) {
    let (n, seed): (u32, Option<u32>) = (std::env::var("N").ok().and_then(|n| n.parse().ok()).unwrap_or(n), std::env::var("SEED").ok().and_then(|n| n.parse().ok()));
    let only = std::env::var("KIND").unwrap_or_default();
    let every: Vec<_> = all().into_iter().flat_map(|(a, b)| STYLES.map(|s| (a, b, s))).filter(|(a, b, _)| format!("{a} {b}").contains(&only)).collect();
    let jobs: Vec<_> = (0..n).filter(|i| seed.is_none_or(|s| *i == s)).flat_map(|i| every.iter().enumerate().map(move |(k, w)| (i, k, *w))).collect();
    tell(jobs.par_iter().map(|&(i, k, (what, kind, style))| {
        let mut m = Made(both::Rng((i * 1000 + k as u32).wrapping_mul(2_654_435_761) | 1));
        let p = piece(&mut m, what, kind, style, i == 0);
        let level = if i == 0 { 0 } else { [0, 0, 1, 2, 3][m.upto(5)] };
        (format!("{what} {kind}"), format!("{style} {i}"), pieces::piece(&p, level))
    }).collect());
}
#[test]
fn usual_ones() { run(1) }
#[test]
fn made_up() { run(6) }

/// Every stuff in every style, on what it may be on, new and old.
#[test]
fn paints() {
    const NAMES: [&str; 84] = ["Glass", "Liquid", "Ink", "Straw", "Bubble", "Bottle", "Water", "Wax", "Flame", "Bulb", "Frosted", "Glow", "Drape", "Shade", "Rug", "Hide", "Blanket", "Accent", "Banner", "Fire", "Ember", "Crystal", "Lacquer", "Wood", "Trim", "Painted", "Panel", "Tin", "Enamel", "Dark", "Gloss", "Rubber", "Iron", "Steel", "Brass", "Pewter", "Cloth", "Leather", "Linen", "Sacking", "Ticking", "Foam", "Stone", "Rock", "Mortar", "Plaster", "Flag", "Brick", "Lead", "Floor", "Concrete", "Panelfloor", "Skirt", "Tile", "Trimtile", "Ceil", "Soot", "Clay", "Ceramic", "Paper", "Charred", "Ash", "Broth", "Wick", "Fringe", "Screen", "Crust", "Print", "Leaf", "Soil", "Brassleaf", "Beige", "Keys", "Canvas", "Books", "rug", "", "Nothing", "Books", "Tile", "Rug", "Rug", "Screen", "Plaster"];
    let jobs: Vec<_> = (0..12u32).flat_map(|i| NAMES.iter().enumerate().flat_map(move |(k, n)| STYLES.into_iter().chain(["none"]).map(move |s| (i, k as u32, *n, s)))).collect();
    tell(jobs.par_iter().map(|&(i, k, name, style)| {
        let mut m = Made(both::Rng((i * 5000 + k * 7 + style.len() as u32).wrapping_mul(2_654_435_761) | 1));
        let c = |m: &mut Made| if i > 1 && m.may(0.3) { Some([m.share(), m.share(), m.share()]) } else { None };
        let kind = ["wall", "floor", "ceiling", "corner", "dining", "round", "coffee", "woven", "plain", "hide", "tank", "chair"][if i < 12 { (i as usize + k as usize) % 12 } else { m.upto(12) }];
        let l = relay_art::world::room::paint::Looks { style: style.into(), color: c(&mut m), cloth: c(&mut m), glow: c(&mut m), age: if i == 0 { 0. } else { m.real(-0.2, 1.2) }, seed: m.upto(1000) as u32, half: [m.real(0.1, 2.), m.real(0.1, 2.)], kind: kind.into() };
        (name.to_string(), String::new(), painted::painted(name, &l))
    }).collect());
}
#[test]
fn wholes() {
    let jobs: Vec<_> = relay_art::world::room::plan::WHOLE.into_iter().flat_map(|k| (0..6u64).map(move |i| (k, i))).collect();
    tell(jobs.par_iter().map(|&(kind, i)| {
        let least = relay_art::world::room::plan::usual(kind);
        (kind.to_string(), String::new(), painted::whole(kind, [least[0] + 2. * (i % 3) as f64, least[1] + 2. * (i / 2) as f64], 1 + i * 37))
    }).collect());
}

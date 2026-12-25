//! Furniture and rooms (`room.*` in a recipe, `crate::star_room`): what one sits, lies, eats and works on, what
//! things are kept in, lamps, rugs and kitchens in four styles, and the walls, floors, doors and windows of whole
//! rooms on a grid. Each piece is joined as it would be, board by board ([`shop`]); what opens is a part of its own
//! with its origin on its hinge ([`shop::Mover`]).

pub(crate) mod carpet;
pub(crate) mod case;
pub(crate) mod cook;
pub(crate) mod finish;
pub(crate) mod light;
pub(crate) mod paint;
pub(crate) mod plan;
pub(crate) mod scene;
pub(crate) mod seat;
pub(crate) mod shell;
pub(crate) mod shop;
pub(crate) mod small;
pub(crate) mod soft;
pub(crate) mod store;
pub(crate) mod table;
pub mod told;

use relay_mesh::math::D3;
use relay_mesh::Mesh;
use serde::Serialize;
use shop::{Mover, Only, Shop};
use std::sync::{Arc, Mutex, OnceLock};

pub const STYLES: [&str; 4] = ["medieval", "modern", "worn", "scifi"];

/// One piece, as large as it is asked for.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Piece {
    /// `seat`, `table`, `desk`, `shelf`, `cupboard`, `bed`, `lamp`, `rug`, `kitchen` or a piece of a room.
    pub what: String,
    pub kind: String,
    pub style: String,
    pub size: D3,
    /// Seats, shelves, drawers, candles: how many; 0 for as many as its size asks.
    pub n: u32,
    /// How far its doors and drawers are open, 0 to 1.
    pub open: f64,
    /// How full it is.
    pub fill: f64,
    pub age: f64,
    pub seed: u64,
    /// A kitchen's units.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub with: Vec<String>,
    pub only: Only,
    /// How much is left out of it from the start: 0 nothing.
    pub detail: u8,
}

fn build(p: &Piece, level: u8) -> Shop {
    let large = p.size.iter().copied().fold(0f64, f64::max);
    let mut s = Shop::new(p.seed, (p.detail + level).min(4), p.only, p.open, large * 8e-6);
    fill(&mut s, p);
    s
}

/// Puts all of a piece on a workbench.
fn fill(s: &mut Shop, p: &Piece) {
    s.cut = cut_of(p);
    match p.what.as_str() {
        "seat" => seat::seat(s, p),
        "table" | "desk" => table::table(s, p),
        "shelf" | "cupboard" => store::store(s, p),
        "bed" => soft::bed(s, p),
        "rug" => soft::rug(s, p),
        "lamp" => light::lamp(s, p),
        "things" => small::things(s, p),
        "wall" => shell::wall(s, p),
        "floor" => shell::floor(s, p),
        "ceiling" => shell::ceiling(s, p),
        "door" => shell::door(s, p),
        "window" => shell::window(s, p),
        "corner" => shell::corner(s, p),
        _ => cook::kitchen(s, p),
    }
}

/// How its boards are planed.
fn cut_of(p: &Piece) -> crate::world::kit::Cut {
    use crate::world::kit::Cut;
    let a = p.age;
    if matches!(p.with.first().map(String::as_str), Some("stone" | "flagstone" | "timber")) { return Cut { bevel: 0.012 + 0.006 * a, rough: 0.006 + 0.004 * a, bulge: 0.010, grain: 0, knock: 0.06 + 0.16 * a } }
    match p.style.as_str() {
        "medieval" => Cut { bevel: 0.0032 + 0.002 * a, rough: 0.0010 + 0.0012 * a, bulge: 0., grain: 0, knock: 0.05 + 0.25 * a },
        "worn" => Cut { bevel: 0.0022, rough: 0.0007 + 0.0008 * a, bulge: 0., grain: 0, knock: 0.05 + 0.25 * a },
        _ => Cut { bevel: 0.0012, rough: 0., bulge: 0., grain: 0, knock: 0. },
    }
}

/// The stuffs of a piece, a part for each board of what has a grain.
pub fn mats(p: &Piece) -> Vec<(u8, &'static str)> { build(p, 0).names() }

/// All of a piece: each part's number, its stuff and what moves it, where that lies, and what moves.
pub struct Whole { pub parts: Vec<(u8, &'static str, Option<u8>)>, lies: Vec<[D3; 2]>, pub movers: Vec<Mover> }

impl Whole {
    /// The corners of all of it, or of one thing that moves.
    pub fn reach(&self, mover: Option<u8>) -> [D3; 2] {
        self.parts.iter().zip(&self.lies).filter(|(p, _)| mover.is_none() || p.2 == mover).fold([[f64::MAX; 3], [f64::MIN; 3]], |b, (_, c)| [std::array::from_fn(|k| b[0][k].min(c[0][k])), std::array::from_fn(|k| b[1][k].max(c[1][k]))])
    }
}

pub fn split(p: &Piece) -> Whole {
    let s = build(&Piece { only: Only::All, ..p.clone() }, 0);
    let parts = s.moved();
    let lies = parts.iter().map(|q| s.lies(q.0)).collect();
    Whole { parts, lies, movers: s.movers }
}

/// The same piece asked for part by part is made once.
type Made = Arc<OnceLock<Vec<Mutex<Option<Mesh>>>>>;
static LAST: Mutex<Vec<(String, u8, Made)>> = Mutex::new(Vec::new());
const KEPT: usize = 12;

/// Runs `f` on threads of its own. Others wait for what it makes, and one of the shared threads that waits inside its own
/// work may be given a part of the same piece to make, which would then wait for itself.
fn aside<T: Send>(f: impl FnOnce() -> T + Send) -> T {
    static POOL: OnceLock<Option<rayon::ThreadPool>> = OnceLock::new();
    let pool = crate::threads::once(&POOL, || rayon::ThreadPoolBuilder::new().num_threads(2).build().ok());
    std::thread::scope(|s| match s.spawn(|| match pool { Some(p) => p.install(f), None => f() }).join() { Ok(v) => v, Err(e) => std::panic::resume_unwind(e) })
}

pub fn make(p: &Piece, part: u8, level: u8) -> Result<Mesh, String> {
    let key = serde_json::to_string(p).map_err(|e| e.to_string())?;
    let made = {
        let mut l = LAST.lock().unwrap_or_else(|e| e.into_inner());
        match l.iter().position(|x| x.0 == key && x.1 == level) {
            Some(i) => l[i].2.clone(),
            None => { if l.len() >= KEPT { l.remove(0); } let m = Made::default(); l.push((key, level, m.clone())); m }
        }
    };
    let all = made.get_or_init(|| aside(|| {
        let mut s = build(p, level);
        let have: Vec<u8> = s.names().iter().map(|n| n.0).collect();
        (0..shop::MOST as u8).map(|i| Mutex::new(have.contains(&i).then(|| s.w.lent(i as usize)))).collect()
    }));
    // Each is asked for once; when it is again, it is made again.
    let one = all.get(part as usize).and_then(|m| m.lock().unwrap_or_else(|e| e.into_inner()).take());
    match one { Some(m) => Ok(m), None => { let s = build(p, level); if s.names().iter().any(|n| n.0 == part) { Ok(s.mesh(part)) } else { Ok(Mesh::from_triangles(Vec::new(), &[])) } } }
}

#[cfg(test)]
mod sound {
    use super::*;
    use crate::star_room::plain;

    /// The pieces of each part that hang together by their corners: their points.
    fn lumps(s: &Shop) -> Vec<(&'static str, Vec<[f64; 3]>)> {
        let mut out = Vec::new();
        for (i, mat) in s.names() {
            let part = &s.w.parts[i as usize];
            let mut ids: std::collections::HashMap<[i64; 3], usize> = Default::default();
            let mut of: Vec<usize> = Vec::new();
            let at: Vec<usize> = part.p.iter().map(|p| *ids.entry(std::array::from_fn(|k| (f64::from(p[k]) * 2e4).round() as i64)).or_insert_with(|| { of.push(of.len()); of.len() - 1 })).collect();
            fn root(of: &mut [usize], mut i: usize) -> usize { while of[i] != i { of[i] = of[of[i]]; i = of[i] } i }
            for t in &part.tris { for k in 1..3 { let (a, b) = (root(&mut of, at[t[0] as usize]), root(&mut of, at[t[k] as usize])); of[a] = b } }
            let mut by: std::collections::BTreeMap<usize, Vec<[f64; 3]>> = Default::default();
            for (p, a) in part.p.iter().zip(&at) { let r = root(&mut of, *a); by.entry(r).or_default().push(p.map(f64::from)) }
            out.extend(by.into_values().filter(|v| v.len() > 3).map(|v| (mat, v)));
        }
        out
    }

    fn reach(v: &[[f64; 3]]) -> [[f64; 3]; 2] { v.iter().fold([[f64::MAX; 3], [f64::MIN; 3]], |b, p| [std::array::from_fn(|k| b[0][k].min(p[k])), std::array::from_fn(|k| b[1][k].max(p[k]))]) }

    #[test]
    fn nothing_of_a_piece_hangs_in_the_air() {
        let mut bad = Vec::new();
        for style in STYLES {
            for (what, kinds) in [("seat", &seat::KINDS[..]), ("table", &table::TABLES), ("desk", &table::DESKS), ("shelf", &store::SHELVES), ("cupboard", &store::CUPBOARDS), ("bed", &soft::BEDS), ("lamp", &light::KINDS), ("things", &small::KINDS)] {
                for kind in kinds {
                    if matches!(*kind, "straw" | "view") { continue }
                    let p = plain(what, kind, style);
                    let l: Vec<_> = lumps(&build(&p, 0)).into_iter().map(|(m, v)| (m, reach(&v))).collect();
                    let touch = |a: &[[f64; 3]; 2], b: &[[f64; 3]; 2]| (0..3).all(|k| a[0][k] - 0.003 < b[1][k] && b[0][k] - 0.003 < a[1][k]);
                    // From what stands on the floor, lies on the wall behind it or hangs from the ceiling, to all it holds.
                    let mut held: Vec<bool> = l.iter().map(|(_, b)| b[0][2] < 0.006 || b[1][1] > -0.006 && p.size[1] < 0.5 || b[1][2] > p.size[2] - 0.006).collect();
                    let mut next: Vec<usize> = (0..l.len()).filter(|i| held[*i]).collect();
                    while let Some(i) = next.pop() { for j in 0..l.len() { if !held[j] && touch(&l[i].1, &l[j].1) { held[j] = true; next.push(j) } } }
                    // Straw that sticks out of a seam goes back into it, past where its lump is told apart.
                    for (i, (m, b)) in l.iter().enumerate().filter(|x| x.1.0 != "Straw") { if held[i] { continue }
                        // How far it is from the next thing that is held.
                        let far = l.iter().zip(&held).filter(|x| *x.1).map(|((_, a), _)| (0..3).map(|k| (a[0][k] - b[1][k]).max(b[0][k] - a[1][k]).max(0.)).fold(0f64, f64::max)).fold(f64::MAX, f64::min);
                        bad.push(format!("{style} {what} {kind}: {m} at {:.3?}, {:.1} mm off", std::array::from_fn::<f64, 3, _>(|k| (b[0][k] + b[1][k]) / 2.), far * 1e3));
                    }
                }
            }
        }
        assert!(bad.is_empty(), "{} hang in the air:\n{}", bad.len(), bad.join("\n"));
    }

    #[test]
    fn no_piece_has_more_than_twelve_materials() {
        let mut all: Vec<Piece> = Vec::new();
        for style in STYLES {
            for (what, kinds) in [("seat", &seat::KINDS[..]), ("table", &table::TABLES), ("desk", &table::DESKS), ("shelf", &store::SHELVES), ("cupboard", &store::CUPBOARDS), ("bed", &soft::BEDS), ("lamp", &light::KINDS), ("things", &small::KINDS)] {
                all.extend(kinds.iter().map(|kind| plain(what, kind, style)));
            }
            // A kitchen as it comes, and one with one of each unit there is.
            for with in [cook::usual_run(style), cook::UNITS.map(String::from).to_vec()] { let size = cook::size(&with, style); all.push(Piece { what: "kitchen".into(), kind: "run".into(), size, with, ..plain("things", "supper", style) }) }
        }
        let bad: Vec<String> = all.iter().filter_map(|p| {
            let s = build(p, 0);
            let of: std::collections::BTreeSet<&str> = s.names().into_iter().map(|m| m.1).collect();
            (of.len() > 12).then(|| format!("{} {} {}: {} ({})", p.style, p.what, p.kind, of.len(), of.into_iter().collect::<Vec<_>>().join(", ")))
        }).collect();
        assert!(bad.is_empty(), "more than 12 materials:\n{}", bad.join("\n"));
    }

    #[test]
    fn no_book_is_in_another() {
        // Seen from the front each is a shape without hollows: two are apart when a line parts them.
        fn deep(a: &[[f64; 2]], b: &[[f64; 2]]) -> f64 {
            let mut least = f64::MAX;
            for k in 0..90 {
                let (c, s) = (std::f64::consts::PI * f64::from(k) / 90.).sin_cos();
                let along = |v: &[[f64; 2]]| v.iter().map(|q| q[0] * s + q[1] * c).fold([f64::MAX, f64::MIN], |r, x| [r[0].min(x), r[1].max(x)]);
                let (p, q) = (along(a), along(b));
                least = least.min((p[1] - q[0]).min(q[1] - p[0]));
            }
            least
        }
        let mut bad = Vec::new();
        for style in STYLES {
            for kind in store::SHELVES {
                for seed in 1..9 {
                    let p = Piece { seed, fill: 0.85, ..plain("shelf", kind, style) };
                    let books: Vec<_> = lumps(&build(&p, 0)).into_iter().filter(|(m, v)| *m == "Books" && { let r = reach(v); r[1][2] - r[0][2] > 0.10 }).map(|(_, v)| v).collect();
                    let flat: Vec<Vec<[f64; 2]>> = books.iter().map(|v| v.iter().map(|p| [p[0], p[2]]).collect()).collect();
                    for i in 0..flat.len() { for j in 0..i {
                        let (a, b) = (reach(&books[i]), reach(&books[j]));
                        if !(0..3).all(|k| a[0][k] + 0.004 < b[1][k] && b[0][k] + 0.004 < a[1][k]) { continue }
                        let d = deep(&flat[i], &flat[j]);
                        if d > 0.004 { bad.push(format!("{style} {kind} seed {seed}: {:.1} mm at {:.2?}", d * 1e3, a[0])) }
                    } }
                }
            }
        }
        assert!(bad.is_empty(), "{} books are in others:\n{}", bad.len(), bad[..bad.len().min(30)].join("\n"));
    }
}

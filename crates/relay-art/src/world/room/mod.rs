//! Furniture and rooms (`room.*` in a recipe, `crate::star_room`): what one sits, lies, eats and works on, what
//! things are kept in, lamps, rugs and kitchens in four styles, and the walls, floors, doors and windows of whole
//! rooms on a grid. Each piece is joined as it would be, board by board ([`shop`]); what opens is a part of its own
//! with its origin on its hinge ([`shop::Mover`]).

pub(crate) mod carpet;
pub(crate) mod cook;
pub(crate) mod light;
pub(crate) mod paint;
pub(crate) mod plan;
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
    let pool = POOL.get_or_init(|| rayon::ThreadPoolBuilder::new().num_threads(2).build().ok());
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

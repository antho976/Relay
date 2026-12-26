//! Shoes and boots made on the body that wears them: `f.shoes(...)`. A smooth foot, the last
//! ([`last`]), is measured off the body's own; the upper is one sheet over it ([`sheet`]), stood on a
//! sole of its own ([`sole`]), sewn, laced and buckled ([`super::fitted::trim`]). The left one is measured and the
//! right one is it turned over, wherever the body is the same on both sides.
//!
//! A sole goes under a foot, so the whole body stands higher by as much ([`make`]): the
//! ground stays at 0. Until all is made and painted everything is where it was barefoot, and the
//! shoes reach below 0; [`Figure::raised`](crate::rig::Figure::raised) then lifts it all at once.
//!
//! A shoe with a high heel is made on the flat foot too, with what it stands on laid out flat under it
//! ([`post`]). As it is raised, the foot, the shoe and all that is near them are bent together into how a
//! foot stands in it ([`Arch`]). No bone turns for that: with its foot bone at rest a shoe stands flat on
//! heel and ball, in any clip, of this body or another's.

mod arch;
mod details;
mod last;
mod post;
mod sandal;
mod sheet;
mod sole;

pub use arch::Arch;
pub use post::SHAPES;

use super::fitted::{ease, least, trim, Bits, Fitted, Mats, Of, Over};
use super::math::Trs;
use super::Figure;
use crate::recipe::ShoesRecipe;
use last::{Foot, Last};
use post::{Shape, Stand};
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};
use sheet::{Sheet, Top};
use std::sync::Arc;

/// What a kind is before a word of it is said again. Lengths are those of a foot of 26.5 cm.
#[derive(Clone, Copy)]
pub struct Kind {
    pub name: &'static str,
    /// Other names it goes by.
    pub also: &'static [&'static str],
    /// How far up the leg it goes: 0 is the ankle, 1 the knee.
    high: f32,
    sole: f32,
    heel: f32,
    toe: &'static str,
    room: [f32; 2],
    loose: f32,
    slouch: f32,
    welt: f32,
    laces: bool,
    straps: u32,
    cap: bool,
    lugs: bool,
    cut: Cut,
    /// How it is in a high heel.
    heeled: Heeled,
    /// Its materials when none are said: sole, laces, metal.
    of: [&'static str; 3],
}

/// What a kind is when its heel is so high that the foot stands up in it.
#[derive(Clone, Copy)]
struct Heeled {
    shape: Shape,
    /// How thick what is under the ball is besides the sole.
    platform: f32,
    /// How near to the foot its last is, 0 as an ordinary one, 1 as thin leather is drawn over a foot.
    slim: f32,
}

const LOW: Heeled = Heeled { shape: Shape::Stacked, platform: 0., slim: 0. };

/// How its upper is pieced together.
#[derive(Clone, Copy, PartialEq)]
enum Cut {
    /// Quarters over the vamp, open in front.
    Laced,
    /// Elastic let in at the sides.
    Gusset,
    /// A vamp and a leg, a strip up the back and a band round the top.
    Tall,
    /// One soft piece, a flap over the instep.
    Turned,
    /// One thin piece that ends under the ankle and over the toes.
    Court,
    /// A smooth leg, shut by a zip on its inner side.
    Sleek,
    /// Nothing but straps.
    Open,
}

pub const KINDS: &[Kind] = &[
    Kind { name: "ankle", also: &["boot", "chelsea"], high: 0.20, sole: 0.009, heel: 0.027, toe: "round", room: [0.0055, 0.0075], loose: 0., slouch: 0., welt: 0.0034, laces: false, straps: 0, cap: false, lugs: false, cut: Cut::Gusset, heeled: LOW, of: ["BlackRubber", "BlackCloth", "Brass"] },
    Kind { name: "riding", also: &["knee", "tall"], high: 0.80, sole: 0.008, heel: 0.030, toe: "round", room: [0.0075, 0.0065], loose: 0.001, slouch: 0., welt: 0.0036, laces: false, straps: 0, cap: false, lugs: false, cut: Cut::Tall, heeled: LOW, of: ["BlackLeather", "BlackCloth", "Brass"] },
    Kind { name: "combat", also: &["work", "army"], high: 0.42, sole: 0.0165, heel: 0.036, toe: "round", room: [0.0065, 0.008], loose: 0., slouch: 0., welt: 0.0052, laces: true, straps: 0, cap: true, lugs: true, cut: Cut::Laced, heeled: LOW, of: ["BlackRubber", "BlackCloth", "Steel"] },
    Kind { name: "shoe", also: &["low", "derby"], high: -0.05, sole: 0.0085, heel: 0.025, toe: "round", room: [0.0045, 0.006], loose: 0., slouch: 0., welt: 0.0036, laces: true, straps: 0, cap: true, lugs: false, cut: Cut::Laced, heeled: LOW, of: ["BlackLeather", "BlackCloth", "Brass"] },
    Kind { name: "turnshoe", also: &["medieval", "poulaine"], high: 0.10, sole: 0.0045, heel: 0.0055, toe: "pointed", room: [0.0060, 0.008], loose: 0.001, slouch: 0.12, welt: 0.0006, laces: false, straps: 1, cap: false, lugs: false, cut: Cut::Turned, heeled: LOW, of: ["", "", "Brass"] },
    Kind { name: "sandal", also: &["strapped"], high: 0.16, sole: 0.012, heel: 0.012, toe: "round", room: [0.0045, 0.006], loose: 0., slouch: 0., welt: 0.0018, laces: false, straps: 3, cap: false, lugs: false, cut: Cut::Open, heeled: LOW, of: ["", "", "Brass"] },
    Kind { name: "pump", also: &["court", "stiletto", "heels"], high: 0., sole: 0.0042, heel: 0.095, toe: "pointed", room: [0.0030, 0.0030], loose: 0., slouch: 0., welt: 0., laces: false, straps: 0, cap: false, lugs: false, cut: Cut::Court, heeled: Heeled { shape: Shape::Stiletto, platform: 0., slim: 1. }, of: ["BlackLeather", "BlackCloth", "Brass"] },
    Kind { name: "bootie", also: &["heeled", "heeled_ankle"], high: 0.24, sole: 0.0050, heel: 0.085, toe: "almond", room: [0.0032, 0.0045], loose: 0., slouch: 0., welt: 0., laces: false, straps: 0, cap: false, lugs: false, cut: Cut::Sleek, heeled: Heeled { shape: Shape::Block, platform: 0., slim: 0.85 }, of: ["BlackRubber", "BlackCloth", "Steel"] },
    Kind { name: "dress_boot", also: &["heeled_knee"], high: 0.88, sole: 0.0050, heel: 0.090, toe: "almond", room: [0.0032, 0.0040], loose: 0., slouch: 0., welt: 0., laces: false, straps: 0, cap: false, lugs: false, cut: Cut::Sleek, heeled: Heeled { shape: Shape::Cone, platform: 0., slim: 0.85 }, of: ["BlackRubber", "BlackCloth", "Steel"] },
    Kind { name: "thigh_boot", also: &["thigh", "overknee"], high: 1.5, sole: 0.0050, heel: 0.100, toe: "almond", room: [0.0030, 0.0030], loose: 0., slouch: 0., welt: 0., laces: false, straps: 0, cap: false, lugs: false, cut: Cut::Sleek, heeled: Heeled { shape: Shape::Stiletto, platform: 0., slim: 0.9 }, of: ["BlackRubber", "BlackCloth", "Steel"] },
    Kind { name: "heeled_sandal", also: &["strappy", "high_sandal"], high: 0.16, sole: 0.0055, heel: 0.095, toe: "almond", room: [0.0030, 0.0030], loose: 0., slouch: 0., welt: 0.0004, laces: false, straps: 3, cap: false, lugs: false, cut: Cut::Open, heeled: Heeled { shape: Shape::Stiletto, platform: 0., slim: 0.7 }, of: ["BlackLeather", "", "Brass"] },
    Kind { name: "wedge", also: &["wedges"], high: 0., sole: 0.0050, heel: 0.085, toe: "almond", room: [0.0032, 0.0035], loose: 0., slouch: 0., welt: 0.0010, laces: false, straps: 0, cap: false, lugs: false, cut: Cut::Court, heeled: Heeled { shape: Shape::Wedge, platform: 0.018, slim: 0.8 }, of: ["BlackRubber", "BlackCloth", "Brass"] },
];

/// How much higher than its ball a heel is, of a foot of 26.5 cm, before the foot stands up in it: a
/// lower one is a boot's, which a foot lies nearly flat in.
const HIGH: f32 = 0.034;

/// The shapes a toe can have.
pub const TOES: &[&str] = &["round", "almond", "pointed", "square"];

pub fn kind(name: &str) -> Option<&'static Kind> {
    KINDS.iter().find(|k| k.name == name || k.also.contains(&name))
}

/// How far up the leg a pair goes that lies on it like a glove, or stands it up on a high heel; none for others.
pub fn close(r: &ShoesRecipe) -> Option<f32> {
    let w = kind(&r.kind)?;
    let post = r.heel.map_or(w.heel, |x| x as f32) - r.sole.map_or(w.sole, |x| x as f32) - r.platform.map_or(0., |x| x as f32);
    (w.heeled.slim > 0. || post > HIGH).then_some(r.high.map_or(w.high, |x| x as f32).max(0.))
}

impl Kind {
    /// Whether the foot in it is seen.
    pub fn open(&self) -> bool { self.cut == Cut::Open }

    /// Whether it is one with a high heel, which no word of it says besides.
    pub fn tall(&self) -> bool { self.heel - self.sole > HIGH }

    /// Whether it ends under the ankle and over the toes, with nothing to fold, lace or shut.
    pub fn court(&self) -> bool { self.cut == Cut::Court }
}

/// A shoe's measures for one foot, metres.
#[derive(Clone)]
pub struct Design {
    cut: Cut,
    pub sole: f32,
    pub heel: f32,
    /// Its heel is a block of its own under a waist that is off the floor; else the sole is flat.
    pub block: bool,
    pub spring: f32,
    /// How far it goes on past the toes.
    pub ahead: f32,
    /// Where the toe's rounding begins between the ball and the tip, how sudden it is, and how full its upper side.
    pub toe: [f32; 3],
    /// How much narrower the outer and the inner side are at the tip.
    pub taper: [f32; 2],
    pub lean: f32,
    pub room: [f32; 2],
    pub loose: f32,
    pub slouch: f32,
    pub welt: f32,
    pub stitch: bool,
    pub lugs: f32,
    pub draw: f32,
    /// How it stands on a high heel, when it does; it is then made on the flat foot and bent by that.
    pub stand: Option<Stand>,
    pub slim: f32,
    laces: bool,
    straps: u32,
    cap: bool,
    cuff: f32,
    fine: f32,
    thick: f32,
}

impl Design {
    fn new(r: &ShoesRecipe, w: &Kind, k: f32) -> Design {
        let of = |x: Option<f64>, d: f32| x.map_or(d * k, |x| x as f32);
        let lugs = r.lugs.unwrap_or(w.lugs);
        let sole = of(r.sole, w.sole);
        // A bare foot is flat, and so is what it stands on, but for a high heel.
        let heel = if w.cut == Cut::Open && !w.tall() { sole } else { of(r.heel, w.heel).max(sole) };
        let (ahead, toe, taper, lean) = match r.toe.as_deref().unwrap_or(w.toe) {
            "pointed" => (if w.cut == Cut::Turned { 0.020 } else { 0.026 }, [0.02, 1.55, 0.20], [0.42, 0.34], 0.14),
            "almond" => (0.017, [0.10, 1.85, 0.36], [0.34, 0.22], 0.17),
            "square" => (0.011, [0.62, 3.4, 1.15], [0.20, 0.10], 0.14),
            _ => (0.0105, [0.18, 2.3, 0.62], [0.22, 0.10], 0.20),
        };
        let slouch = r.slouch.map_or(w.slouch, |x| x as f32);
        // Elastic is for what ends over the ankle: higher up it is a boot with a leg.
        let cut = if w.cut == Cut::Gusset && r.high.is_some_and(|h| h > 0.34) { Cut::Tall } else { w.cut };
        Design {
            cut, sole, heel, block: heel > sole + 0.0045 * k, spring: match w.cut { Cut::Open => 0., Cut::Turned => 0.003, _ => 0.0075 } * k,
            ahead: ahead * k + r.ahead.map_or(0., |x| x as f32), toe, taper, lean,
            room: w.room.map(|x| x * k), loose: of(r.loose, w.loose) + 0.006 * k * slouch, slouch,
            welt: w.welt * k, stitch: r.stitch, lugs: if lugs { (0.0052 * k).min(sole * 0.5) } else { 0. }, draw: 1., stand: None, slim: w.heeled.slim,
            laces: r.laces.unwrap_or(w.laces), straps: r.straps.unwrap_or(w.straps), cap: r.cap.unwrap_or(w.cap), cuff: r.cuff.map_or(0., |x| x as f32),
            fine: 0.0088 * k / (r.fine as f32).clamp(0.3, 3.).sqrt(), thick: if w.cut == Cut::Turned { 0.0024 } else { 0.0030 - 0.0014 * w.heeled.slim } * k,
        }
    }

    /// It on a high heel, when it is one on this foot, flat on its floor.
    fn stood(&self, r: &ShoesRecipe, w: &Kind, foot: &Foot) -> Result<Design, String> {
        let k = foot.k;
        let shape = r.shape.as_deref().and_then(|n| SHAPES.iter().find(|s| s.0 == n)).map_or(w.heeled.shape, |s| s.1);
        let platform = r.platform.map_or(w.heeled.platform * k, |x| x as f32);
        let drop = self.heel - self.sole - platform;
        if w.cut == Cut::Open && !w.tall() || drop <= HIGH * k {
            // What only a high heel has does not go unsaid.
            let word = if r.shape.is_some() { "shape" } else if r.platform.is_some() { "platform" } else if w.tall() { "heel" } else { return Ok(self.clone()) };
            return Err(format!("`{word}` is of a high heel, which is one that is {:.3} m or more over what is under the ball of this foot: say heel={:.3} or more, or {}", HIGH * k, ((self.sole + platform + HIGH * k) * 1000.).ceil() / 1000. + 0.001, if w.tall() { if w.open() { "take the flat one: sandal" } else { "take a flat kind: shoe, ankle, riding" } } else { "leave it out" }));
        }
        if r.lift.is_some() { return Err("a high heel says by itself how much higher the body stands: leave `lift` out, or say heel= and platform=".into()) }
        let arch = Arch::new(foot, drop, 0.13).map_err(|most| {
            let most = ((most + self.sole + platform) * 1000.).floor() / 1000.;
            format!("this foot, {:.3} m long, cannot stand in a heel of {:.3} m: at most heel={most:.3}, or a platform={:.3} under the ball", foot.long, self.heel, ((self.heel - most + platform) * 1000.).ceil() / 1000.)
        })?;
        let floor = platform - arch.lowest(self.sole);
        let stand = Stand { shape, arch, floor, platform, covered: self.welt < 0.002 * k && shape != Shape::Stacked };
        Ok(Design { heel: self.sole, block: false, spring: 0., stand: Some(stand), ..self.clone() })
    }
}

/// One shoe on one foot, for what goes over it and into it.
struct Shoe {
    last: Arc<Last>,
    foot: Foot,
    /// The other one: what is nearer to it is none of this one's.
    other: Option<Foot>,
    top: Top,
    ends: [f32; 2],
    thick: f32,
    open: bool,
    /// It is drawn over the foot like a glove.
    slim: bool,
    court: bool,
    /// Its bones: calf, foot and ball.
    bones: [Option<usize>; 3],
}

/// The bones of a leg by the names every body here has: calf, foot and ball, and all that hang on the thigh.
fn leg(f: &Figure, side: &str) -> ([Option<usize>; 3], Vec<bool>) {
    let find = |n: &str| f.joints.iter().position(|j| super::moved::plain(&j.name) == format!("{n}_{side}"));
    let b = ["calf", "foot", "ball"].map(find);
    let on = (0..f.joints.len()).map(|j| b[0].is_some_and(|c| super::motion::under(f, j, c)) || find("thigh").is_some_and(|t| super::motion::under(f, j, t))).collect();
    (b, on)
}

/// The most of a thigh boot that goes with the other thigh: what keeps its edge on the skin.
const SHARED: f32 = 0.08;

/// How high up a leg its skin is its own, 1 at the knee and 2 at the hip: over that the other thigh has some of it.
fn parted(f: &Figure, g: &[Trs], body: &Figure, side: &str) -> f32 {
    let at = |n: &str, s: &str| f.joints.iter().position(|j| super::moved::plain(&j.name) == format!("{n}_{s}"));
    let (Some(own), Some(other), Some(knee)) = (at("thigh", side), at("thigh", if side == "l" { "r" } else { "l" }), at("calf", side)) else { return f32::MAX };
    let of = |h: &super::Hang, t: usize| h.iter().filter(|x| super::motion::under(f, x.0 as usize, t)).map(|x| x.1).sum::<f32>();
    // From the lowest corner of a face that has any of it: all of that face goes along.
    let shared: Vec<bool> = body.skin.iter().map(|h| of(h, other) > SHARED && of(h, own) >= of(h, other)).collect();
    let low = body.mesh.tris().filter(|t| t.iter().any(|v| shared[*v as usize]) && t.iter().all(|v| of(&body.skin[*v as usize], own) >= of(&body.skin[*v as usize], other))).flatten().map(|v| body.mesh.positions[v as usize][2]).fold(f32::MAX, f32::min);
    if low == f32::MAX { return low }
    1. + (low - 0.01 * g[own].t[2] - g[knee].t[2]) / (g[own].t[2] - g[knee].t[2]).max(1e-3)
}

/// The shoes `r` says, over `skins`: the body's own first, then what is worn under them; and how much
/// higher a body stands in them, on what arches if they are high. `slot`: the number of a material.
pub fn make(r: &ShoesRecipe, f: &Figure, g: &[Trs], skins: &[&Figure], slot: &mut dyn FnMut(&str) -> u32) -> Result<(Vec<Fitted>, f32, Vec<Arch>), String> {
    let w = kind(&r.kind).ok_or_else(|| format!("no kind of shoe named {}", r.kind))?;
    let mut feet: Vec<(&str, Foot, [Option<usize>; 3])> = Vec::new();
    // Of itself a boot ends under where two short thighs are one skin: higher up it would have to go with both of them.
    let high = r.high.map_or_else(|| ["l", "r"].iter().fold(w.high, |h, s| h.min(skins.first().map_or(f32::MAX, |b| parted(f, g, b, s)).max(1.12))), |x| x as f32);
    for side in ["l", "r"] {
        let (b, on) = leg(f, side);
        if b[0].is_none() || b[1].is_none() { return Err(format!("it goes by the bones calf_{side}, foot_{side} and ball_{side}, and there is no {}", if b[0].is_none() { "calf" } else { "foot" })) }
        // The right leg of a body that is the same on both sides is the left one turned over.
        let same = feet.first().filter(|x| (0..3).all(|i| match (x.2[i], b[i]) { (Some(a), Some(b)) => len(sub([-g[a].t[0], g[a].t[1], g[a].t[2]], g[b].t)) < 0.0015, (None, None) => true, _ => false }));
        let foot = match same { Some(l) => l.1.over(), None => {
            let mut foot = Foot::new(f, g, b, &on, skins)?;
            if high > 1. {
                let Some(t) = f.joints.iter().position(|j| super::moved::plain(&j.name) == format!("thigh_{side}")) else { return Err(format!("high={high} goes over the knee, by the bone thigh_{side}, which there is not: say high=1 or less")) };
                foot.up(g[t].t, high - 1., &on, skins);
            }
            foot
        } };
        feet.push((side, foot, b));
    }
    let k = feet.iter().map(|x| x.1.k).sum::<f32>() / feet.len() as f32;
    let d = Design::new(r, w, k);
    let ds = feet.iter().map(|x| d.stood(r, w, &x.1)).collect::<Result<Vec<_>, _>>()?;
    let arches: Vec<Arch> = ds.iter().filter_map(|d| d.stand.as_ref()).map(|s| s.arch.clone()).collect();
    // The foot is let a little into a boot's heel and stands a little over a thin sole; in a high one it lies on it.
    let on = if arches.is_empty() { r.lift.map_or(d.sole * 0.55 + d.heel * 0.45, |x| x as f32) } else { d.sole };
    // Two feet that are not quite alike stand on one floor.
    let lift = ds.iter().filter_map(|d| d.stand.as_ref()).map(|s| s.floor).reduce(f32::max).unwrap_or(on);
    // A body that was grown by hand may stand a little over the floor, or in it: in its shoes it stands on it.
    let floor = feet.iter().map(|x| x.1.world([0.; 3])[2]).fold(f32::MAX, f32::min);
    let up = if floor.abs() > 0.0002 * k { lift - floor } else { lift };
    feet.iter_mut().for_each(|x| x.1.raise(on));
    let all: Vec<Foot> = feet.iter().map(|x| x.1.clone()).collect();
    let mut out = Vec::new();
    let mut first: Option<(Bits, Arc<Last>, Top, [f32; 2])> = None;
    for (n, ((side, foot, bones), mut d)) in feet.into_iter().zip(ds).enumerate() {
        if let Some(s) = &mut d.stand { s.floor = lift }
        if first.as_ref().is_none_or(|x| !x.1.foot.twin(&foot)) {
            let last = Last::new(foot.clone(), &d);
            let top = Top::new(&last, &d, high);
            let mut o = Bits::default();
            let ends = if d.cut == Cut::Open { sandal::make(&mut o, &last, &d, high, &all, skins)?; [last.y0, last.y1] } else { closed(&mut o, &last, &d, top) };
            first = Some((o, Arc::new(last), top, ends));
        }
        let Some((o, last, top, ends)) = &first else { continue };
        let mats = Mats {
            own: &r.mat, trim: r.trim.as_deref(), lining: r.lining.as_deref(), sole: said(&r.under, w.of[0]), heel: r.post.as_deref().or_else(|| if d.stand.as_ref().is_some_and(|s| s.covered) { None } else { said(&r.under, w.of[0]) }), lace: said(&r.lace, w.of[1]),
            metal: said(&r.metal, w.of[2]), thread: said(&r.thread, "CreamThread"),
        };
        let mesh = o.mesh(o.at.iter().map(|p| foot.world(*p)).collect(), foot.flipped(), &mats, slot);
        let hang = weights(o, *top, f, &foot, bones, skins, [d.cut == Cut::Open, d.cut == Cut::Court, d.slim > 0.]);
        let tucks = !matches!(d.cut, Cut::Open | Cut::Court) && r.tuck.unwrap_or(top.front > foot.ankle[2] + 0.30 * (foot.knee[2] - foot.ankle[2]));
        let on = Shoe { last: last.clone(), other: all.get(1 - n).cloned(), foot, top: *top, ends: *ends, thick: d.thick, open: d.cut == Cut::Open, slim: d.slim > 0. && d.cut != Cut::Open, court: d.cut == Cut::Court, bones };
        out.push(Fitted { name: format!("{}_{side}", r.kind), mesh, hang, after: r.after, tucks, hide: r.hide, on: Box::new(on) });
    }
    Ok((out, up, arches))
}

/// A material that was said, or what its kind has; none for that of the whole.
pub(super) fn said<'a>(x: &'a Option<String>, usual: &'a str) -> Option<&'a str> {
    x.as_deref().or(Some(usual).filter(|u| !u.is_empty()))
}

/// Where laces begin, as a share of a shoe's length.
const THROAT: f32 = 0.615;

impl Top {
    fn new(l: &Last, d: &Design, high: f32) -> Top {
        let f = &l.foot;
        let k = f.k;
        let z = f.height(high);
        let low = 1. - ease((high - 0.02) / 0.10);
        // A low one is higher over the instep than at the sides, under the ankle's bones; a tall one higher in front.
        let tall = ease((high - 0.45) / 0.3);
        let front = z + (0.016 * low + 0.014 * tall) * k;
        let back = z + (0.002 * low - 0.012 * tall) * k;
        // Laces need some way up the instep, which on a long foot under a short leg is above that.
        let front = if d.laces { front.max(details::up(l, THROAT, 0.046 * k)) } else { front };
        if d.cut == Cut::Court {
            // Over the roots of the toes in front; behind as high as holds it on.
            return Top { front: details::up(l, 0.765, 0.) + high * k * 0.2, back: l.seat(l.y0) + (0.056 + high * 0.2) * k, dip: 0.0085 * k };
        }
        Top { front, back, dip: (0.011 * low + 0.003) * k }
    }
}

/// A closed shoe: its upper with what is sewn on it, on its sole.
fn closed(o: &mut Bits, l: &Last, d: &Design, top: Top) -> [f32; 2] {
    let k = l.foot.k;
    let ll = l.y1 - l.y0;
    let y = |s: f32| l.y0 + ll * s;
    let mut s = Sheet::new(l, top, d.fine);
    let line: Vec<V3> = s.foot.iter().map(|v| s.pts[*v as usize].p).collect();
    let (mut hi, mut lo) = (f32::MIN, f32::MAX);
    s.top.iter().for_each(|v| { let p = s.pts[*v as usize].p; hi = hi.max(p[1]); lo = lo.min(p[1]) });
    let axis = |z: f32| l.foot.axis(z)[1];
    // How far to a side of the middle of its front a place is; far behind it, where there is no front.
    let aside = |p: V3| (p[0] - l.middle(p[1], p[2])).abs() + (axis(p[2]) - 0.004 * k - p[1]).max(0.) * 6.;
    let behind = |p: V3| (p[0] - l.middle(p[1], p[2])).abs() + (p[1] - axis(p[2]) + 0.020 * k).max(0.) * 6.;
    let over = |p: V3| p[2] - l.seat(p[1]);
    let edge = |c: f32| top.at(c);
    let below = |p: V3| { let c = (p[1] - lo) / (hi - lo).max(1e-4); edge(c) - p[2] };
    let mut seams: Vec<Seam> = Vec::new();
    let sew = 0.0024 * k;
    // ---- a cap over the toes, a strip or a counter behind
    let cap = |p: V3| p[1] - y(0.795) + 2.6 * p[0] * p[0] / k;
    let counter = |p: V3| least(y(0.245) - 0.32 * (over(p) - 0.02 * k) - p[1], 0.056 * k - over(p) - 0.25 * (p[1] - l.y0), 0.018 * k);
    let gap = |p: V3| 0.0075 * k + 0.05 * (p[2] - l.foot.ankle[2]).clamp(0., 0.12 * k);
    let quarter = |p: V3| {
        // Its front edge goes from the sole up and forwards to the throat.
        let e = y(0.44) + ll * 0.175 * ease(over(p) / (0.060 * k)) - p[1];
        least(e, aside(p) - gap(p), 0.006 * k)
    };
    let throat = y(THROAT);
    let vamp = |p: V3| p[1] - (axis(p[2]) + 0.012 * k) - 1.15 * (over(p) - 0.050 * k) + 0.012 * k;
    let strip = |p: V3| 0.0105 * k - behind(p);
    let band = |p: V3| if below(p) > 0.09 * k { -0.05 * k } else { 0.042 * k - below(p) };
    // Elastic at the sides, from the top down to over the sole, wider above.
    let gusset = |p: V3| { let c = p[1] - axis(p[2]) - 0.004 * k; let w = 0.012 * k + 0.10 * (over(p) - 0.052 * k).max(0.); least(w - c.abs(), over(p) - 0.052 * k, 0.012 * k) };
    // A soft shoe's leg goes over its instep from the inner side, and shuts on the outer one.
    let flap = |p: V3| {
        let c = l.foot.axis(p[2]);
        let a = (p[0] - c[0]).atan2(p[1] - c[1]);
        let e = y(0.46) + ll * 0.15 * ease(over(p) / (0.060 * k)) - p[1];
        least(e, (0.75 - a).min(a + 1.9) * 0.045 * k, 0.006 * k)
    };
    // A zip up the inner side, from the waist of the foot to under the top.
    let beside = |p: V3| {
        let c = l.foot.axis(p[2]);
        let across = (p[1] - c[1] + 0.004 * k).abs() + (p[0] - c[0]).max(0.) * 6.;
        least(0.0052 * k - across, least(p[2] - l.foot.ankle[2] + 0.004 * k, below(p) - 0.0042 * k, 0.002 * k), 0.002 * k)
    };
    let zip = |p: V3| beside(p) - 0.0026 * k;
    let laced = d.laces;
    match d.cut {
        Cut::Laced => {
            if d.cap { s.piece(l, &cap, 0.0013 * k, Some(Of::Trim)); seams.push(Seam(&cap, 2)); }
            s.piece(l, &quarter, 0.0015 * k, None);
            seams.push(Seam(&quarter, 2));
            s.piece(l, &counter, 0.0012 * k, Some(Of::Trim));
            seams.push(Seam(&counter, 1));
        }
        Cut::Gusset => {
            s.of.iter_mut().for_each(|x| *x = Of::Elastic);
            let g = |p: V3| -gusset(p);
            s.piece(l, &g, 0.0014 * k, Some(Of::Upper));
            if d.stitch { s.line(&g, sew).into_iter().for_each(|w| seam(o, w, k)) }
            if d.cap { s.piece(l, &cap, 0.0013 * k, Some(Of::Trim)); seams.push(Seam(&cap, 2)); }
            s.piece(l, &counter, 0.0012 * k, Some(Of::Trim));
            seams.push(Seam(&counter, 1));
        }
        Cut::Tall => {
            s.piece(l, &vamp, 0.0013 * k, None);
            seams.push(Seam(&vamp, 2));
            if d.cap { s.piece(l, &cap, 0.0013 * k, Some(Of::Trim)); seams.push(Seam(&cap, 2)); }
            s.piece(l, &strip, 0.0012 * k, Some(Of::Trim));
            seams.push(Seam(&strip, 1));
            if d.cuff <= 0. { s.piece(l, &band, 0.0012 * k, Some(Of::Trim)); seams.push(Seam(&band, 1)); }
        }
        Cut::Turned => {
            s.piece(l, &flap, 0.0016 * k, None);
            seams.push(Seam(&flap, 1));
        }
        Cut::Court => { if d.cap { s.piece(l, &cap, 0.0011 * k, Some(Of::Trim)); seams.push(Seam(&cap, 1)); } }
        Cut::Sleek => {
            s.hold(l, &|p| p[1] - axis(p[2]) + 0.004 * k);
            s.piece(l, &zip, 0.0007 * k, Some(Of::Metal));
            seams.push(Seam(&beside, 1));
            if d.cap { s.piece(l, &cap, 0.0011 * k, Some(Of::Trim)); seams.push(Seam(&cap, 1)); }
        }
        Cut::Open => {}
    }
    if d.stitch && matches!(d.cut, Cut::Court | Cut::Sleek) { for w in s.line(&below, 0.0030 * k) { seam(o, w, k) } }
    if d.stitch { for Seam(g, n) in &seams { for i in 0..*n { for w in s.line(*g, sew * (1. + i as f32 * 1.1)) { seam(o, w, k) } } } }
    let deep = (0.055 * k).min((top.back - l.seat(l.y0)) * 0.6);
    s.onto(l, o, d.thick, deep, Of::Upper, Of::Lining);
    match &d.stand {
        None => sole::make(o, l, d, line),
        Some(s) => {
            if d.welt > 0.0015 * k { sole::make(o, l, d, line.clone()) } else { post::thin(o, l, d, line.clone()) }
            post::make(o, l, d, s, line);
        }
    }
    let ends = [lo, hi];
    if laced { details::laces(o, l, top, throat, &gap, if d.cut == Cut::Laced { 0.0015 * k } else { 0.0003 * k }) }
    if d.cuff > 0. { details::cuff(o, l, top, ends, d.cuff.min((top.back - l.foot.ankle[2]).max(0.02 * k)), 0.0030 * k, d.stitch) }
    if d.cut == Cut::Gusset && d.cuff <= 0. { details::tab(o, l, top, false, 0.0014 * k); details::tab(o, l, top, true, 0.0014 * k) }
    straps(o, l, d, top);
    ends
}

/// Its straps: the first round the ankle, the last near the top, the others between.
fn straps(o: &mut Bits, l: &Last, d: &Design, top: Top) {
    if d.straps == 0 { return }
    let k = l.foot.k;
    let w = details::front(l, top.front);
    let axis = l.foot.axis(top.back);
    let wide = 0.0165 * k;
    let last = (top.front.min(top.back) - 0.024 * k - d.cuff).max(l.foot.ankle[2]);
    for i in 0..d.straps {
        let t = if d.straps == 1 { 0. } else { i as f32 / (d.straps - 1) as f32 };
        let low = l.foot.ankle[2] + 0.014 * k;
        let tall = last > low + 0.012 * k;
        if tall {
            let z = low + (last - low) * t;
            let f = l.meet(l.foot.axis(z + 0.010 * k * (1. - t)), |r| { let c = l.foot.axis(z + 0.010 * k * (1. - t)); [c[0], c[1] + r, c[2]] }, 0.16 * k);
            let b = l.meet(l.foot.axis(z - 0.006 * k * (1. - t)), |r| { let c = l.foot.axis(z - 0.006 * k * (1. - t)); [c[0], c[1] - r, c[2]] }, 0.16 * k);
            trim::strap(o, k, &details::Ring::new(l, f, b).track(None), wide, 0.0044 * k, true, d.stitch);
        } else {
            // Over the instep, from the sole on one side to the sole on the other, beside each other all the way.
            let ahead = 0.030 * i as f32 * k;
            let s = w.long() - 0.018 * k - ahead;
            if i > 0 && s < 0.03 * k { return }
            let (p, _) = w.at(s);
            let b = [axis[0], axis[1] - 0.012 * k + ahead, l.seat(axis[1] + ahead) + 0.004 * k];
            trim::strap(o, k, &details::Ring::new(l, p, b).track(Some([-1.75, 1.75])), wide, 0.0044 * k, true, d.stitch);
        }
    }
}

/// A line on the sheet to sew along, and how many rows of stitches go along it.
struct Seam<'a>(&'a dyn Fn(V3) -> f32, usize);

fn seam(o: &mut Bits, way: Vec<(V3, V3)>, k: f32) {
    trim::stitches(o, &way, 0.0031 * k, 0.0015 * k, 0.00048 * k, 0.);
}

/// How much of a place on a shoe hangs on the calf, the foot and its toes.
fn share(foot: &Foot, p: V3, toes: bool, low: bool) -> [f32; 3] {
    let k = foot.k;
    let b = if toes { ease((p[1] - foot.ball[1]) / (0.052 * k) + 0.5) } else { 0. };
    let c = if low { 0. } else { ease((p[2] - foot.ankle[2] - 0.30 * (p[1] - foot.ankle[1]) + 0.014 * k) / (0.085 * k)) };
    [c, (1. - c) * (1. - b), (1. - c) * b]
}

/// How much of a place on a closed one goes as the skin beside it does: near its top edge, and over the knee all of it.
fn edged(foot: &Foot, top: Top, edge: [f32; 2], high: bool, p: V3) -> f32 {
    let k = foot.k;
    if high && p[2] > foot.knee[2] - 0.14 * k { return ease((p[2] - foot.knee[2]) / (0.10 * k) + 1.4) }
    edge[0] * ease(1. - (top.at(0.5 + 0.5 * ((p[1] - foot.axis(p[2])[1]) / (0.05 * k)).clamp(-1., 1.)) - p[2]) / (edge[1] * k))
}

/// What each point hangs on. The toes bend at the ball over a few centimetres and the leg over the
/// ankle; near its top edge it goes with the skin beside it, so that the leg stays in it.
fn weights(o: &Bits, top: Top, f: &Figure, foot: &Foot, [calf, ankle, ball]: [Option<usize>; 3], skins: &[&Figure], [open, court, slim]: [bool; 3]) -> Vec<Vec<(u16, f32)>> {
    let (calf, ankle) = (calf.unwrap_or(0) as u16, ankle.unwrap_or(0) as u16);
    let own = |p: V3, low: f32| share(foot, p, ball.is_some(), low > 0.5 || court);
    let high = top.front.min(top.back) > foot.knee[2];
    // A low one goes with the foot, and the skin in it does too ([`Over::holds`]).
    // One that lies on the leg goes all as that does at its edge.
    let edge = if slim { [1., 0.150] } else { [0.85, 0.040] };
    // How much of it goes as the skin does: over the knee all of it.
    let with = |p: V3, low: f32| if low > 0.5 { 0. } else if open { 1. } else if court { 0. } else { edged(foot, top, edge, high, p) };
    let some: Vec<usize> = (0..o.at.len()).filter(|i| with(o.by[*i], o.low[*i]) > 0.).collect();
    let mut skin: Vec<Option<Vec<(u16, f32)>>> = vec![None; o.at.len()];
    let all: Vec<Option<u16>> = (0..f.joints.len() as u16).map(Some).collect();
    if let Some(u) = skins.first() {
        // Of this leg only: the other foot may be nearer than this one's side is, and over the knee a hand.
        let thigh = f.joints.get(calf as usize).and_then(|j| j.parent);
        let hip = thigh.and_then(|t| f.joints[t].parent);
        let on = |j: usize| thigh.is_none_or(|t| super::motion::under(f, j, t)) || high && Some(j) == hip;
        let got = super::grow::copied_of(&some.iter().map(|i| foot.world(o.by[*i])).collect::<Vec<_>>(), u, &all, &on);
        // Short thighs share their skin with each other a long way down, and a long arm's hand hangs by: of the other leg a boot takes
        // no more than keeps its edge on the skin, and of a hand nothing. The rest is its own thigh's.
        let own = |j: usize| thigh.is_none_or(|t| super::motion::under(f, j, t));
        let other = |j: usize| f.joints[j].parent == hip && f.joints[j].name.trim_end_matches(['l', 'r', 'L', 'R']) == thigh.map_or("", |t| f.joints[t].name.trim_end_matches(['l', 'r', 'L', 'R']));
        let trunk = |j: usize| hip.is_some_and(|h| super::motion::under(f, h, j)) || f.joints[j].parent == hip && !other(j);
        some.iter().zip(got).for_each(|(i, mut w)| {
            if let Some(t) = thigh {
                let mut left = 0.;
                for x in &mut w { let most = if own(x.0 as usize) || trunk(x.0 as usize) { 1. } else if other(x.0 as usize) { SHARED } else { 0. }; left += (x.1 - most).max(0.); x.1 = x.1.min(most) }
                w.retain(|x| x.1 > 0.);
                if left > 0. { match w.iter_mut().find(|x| x.0 as usize == t) { Some(x) => x.1 += left, None => w.push((t as u16, left)) } }
            }
            skin[*i] = Some(w)
        });
    }
    (0..o.at.len()).map(|i| {
        let w = own(o.by[i], o.low[i]);
        let mut out: Vec<(u16, f32)> = vec![(calf, w[0]), (ankle, w[1])];
        if let Some(b) = ball { out.push((b as u16, w[2])) }
        if let Some(s) = &skin[i] {
            let t = with(o.by[i], o.low[i]);
            out.iter_mut().for_each(|x| x.1 *= 1. - t);
            for (b, x) in s { match out.iter_mut().find(|y| y.0 == *b) { Some(y) => y.1 += x * t, None => out.push((*b, x * t)) } }
        }
        out.retain(|x| x.1 > 1e-4);
        out
    }).collect()
}

impl Shoe {
    /// How far below its top edge a place on the body is, if it is this leg's.
    fn below(&self, p: V3) -> Option<f32> {
        let q = self.foot.local(p);
        let own = |f: &Foot, q: V3| { let c = f.axis(q[2].max(f.ankle[2])); (q[0] - c[0]).hypot((q[1] - c[1]) * 0.5) };
        if self.other.as_ref().is_some_and(|o| own(o, o.local(p)) < own(&self.foot, q)) { return None }
        // Beside a high one a long arm's hand may hang as low.
        let c = self.foot.axis(q[2]);
        if q[2] > self.foot.ankle[2] + 0.16 * self.foot.k && (q[0] - c[0]).hypot(q[1] - c[1]) > self.foot.reach(q[2], 0.19) { return None }
        let c = (q[1] - self.ends[0]) / (self.ends[1] - self.ends[0]).max(1e-4);
        Some(self.top.at(c) - q[2])
    }

}

impl Over for Shoe {
    fn hides(&self, p: V3) -> bool {
        let k = self.foot.k;
        if self.open { return false }
        let deep = if self.slim { 0.012 } else { 0.026 };
        // Ahead of its opening all of a foot is in a low one.
        let toes = || self.court && { let q = self.foot.local(p); q[1] > self.ends[1] + 0.012 * k && self.last.f(q) < 0.004 * k };
        self.below(p).is_some_and(|d| d > deep * k || toes())
    }

    /// In to the leather's inner side, from a little over its edge on: all of it in one drawn over the foot, in a roomy one
    /// what stands out further than it does, a bone or a ball.
    fn pressed(&self, p: V3) -> V3 {
        let k = self.foot.k;
        // Leather is as thick on a giant, whose skin has larger faces: they need more room beside it, and from farther over its edge.
        let great = (k - 1.3).max(0.);
        let band = 0.008 * k + 0.07 * great;
        let Some(d) = self.below(p).filter(|d| !self.open && *d > -band) else { return p };
        let mut q = self.foot.local(p);
        let s = ease((d + band) / (band + 0.001 * k));
        let over = self.last.f(q) + (self.thick + 0.0008 * k + 0.0016 * great) * s;
        if over <= 0. { return p }
        let (_, n) = self.last.on(q);
        q = sub(q, mul(n, over * s));
        self.foot.world(q)
    }

    fn holds(&self, p: V3) -> Option<(Vec<(u16, f32)>, f32)> {
        let k = self.foot.k;
        let d = self.below(p).filter(|d| !self.open && *d > -0.045 * k)?;
        let q = self.foot.local(p);
        // In a closed one it hangs on what the leather there does.
        if !self.court {
            if self.slim || self.top.front.min(self.top.back) > self.foot.knee[2] - 0.14 * k { return None }
            let much = (1. - edged(&self.foot, self.top, [0.85, 0.040], false, q)) * ease(d / (0.012 * k) + 1.);
            let w = share(&self.foot, q, self.bones[2].is_some(), false);
            return Some((self.bones.iter().zip(w).filter(|x| x.1 > 0.).filter_map(|(b, w)| Some(((*b)? as u16, w))).collect(), much)).filter(|x| x.1 > 0.)
        }
        // The instep over its opening is the foot's own.
        let much = ease((d + 0.045 * k) / (0.046 * k)) * (1. - ease((self.last.f(q) - 0.004 * k) / (0.010 * k)));
        let w = share(&self.foot, q, self.bones[2].is_some(), true);
        Some((self.bones.iter().zip(w).filter(|x| x.1 > 0.).filter_map(|(b, w)| Some(((*b)? as u16, w))).collect(), much)).filter(|x| x.1 > 0.)
    }

    /// Into the shaft, and a little full above it.
    fn tucked(&self, p: V3) -> V3 {
        let k = self.foot.k;
        let long = 0.12 * k;
        let Some(d) = self.below(p).filter(|d| *d > -long) else { return p };
        let q = self.foot.local(p);
        let c = self.foot.axis(q[2]);
        let way = [q[0] - c[0], q[1] - c[1], 0.];
        let r = way[0].hypot(way[1]);
        if r < 1e-4 { return p }
        let rim = [c[0], c[1], q[2].min(self.top.at((q[1] - self.ends[0]) / (self.ends[1] - self.ends[0]).max(1e-4)))];
        let u = mul(way, 1. / r);
        let inn = self.last.meet(rim, |x| add(rim, mul(u, x)), self.foot.reach(rim[2], 0.16));
        let room = (dot(sub(inn, rim), u) - self.thick - 0.0035 * k).max(0.012 * k);
        let up = (-d / long).clamp(0., 1.);
        let s = 1. - ease((up - 0.06) / 0.94);
        // What was further out than the shaft is wide is drawn in to it, thick cloth in its layers.
        let want = room - 0.004 * k * (1. - (-(r - room).max(0.) / (0.02 * k)).exp());
        let full = 0.010 * k * (up * std::f32::consts::PI).sin().max(0.) * (1. - up);
        let to = if r > want { r + (want + (r - room).clamp(0., 0.0012 * k) - r) * s } else { r } + full * ease((r - want) / (0.01 * k));
        self.foot.world([c[0] + u[0] * to, c[1] + u[1] * to, q[2]])
    }

    /// Out from the leg, and in front up along the instep, where a hem lies on a shoe.
    fn cleared(&self, p: V3) -> V3 {
        let k = self.foot.k;
        let Some(d) = self.below(p).filter(|d| *d > -0.08 * k) else { return p };
        let q = self.foot.local(p);
        let c = self.foot.axis(q[2]);
        let r = unit([q[0] - c[0], q[1] - c[1], 0.]);
        // In front the tongue stands up under it, and comes nearer as the shin goes forward over the foot.
        let front = r[1].max(0.).powi(2);
        let reach = (0.03 + 0.05 * front) * k;
        if d < -reach { return p }
        let clear = (0.0068 + 0.005 * front) * k;
        let f = self.last.f(q);
        if f > clear + 0.004 * k { return p }
        let way = unit([r[0], r[1], 0.9 * r[1].max(0.)]);
        let (mut a, mut b) = (0., 0.08 * k);
        for _ in 0..12 { let m = (a + b) / 2.; if self.last.f(add(q, mul(way, m))) > clear { b = m } else { a = m } }
        // It comes in from nothing where the cloth is nearly clear by itself.
        let soft = if f > clear { 0.25 * k * (1. - (f - clear) / (0.004 * k)).powi(2) * 0.004 } else { 0.001 * k };
        self.foot.world(add(q, mul(way, (b + soft) * ease((d + reach) / ((0.03 + 0.03 * front) * k)))))
    }

    /// Where there is cloth as high on the leg, and further
    /// down too. What stands off the shoe, a strap or a bow, goes as soon as it is under the hem.
    fn under(&self, p: V3, over: &relay_mesh::bvh::Bvh) -> bool {
        let k = self.foot.k;
        let q = self.foot.local(p);
        let c = self.foot.axis(q[2]);
        let r = unit([q[0] - c[0], q[1] - c[1], 0.]);
        let more = if self.last.f(q) > 0.0040 * k { 0.002 * k } else { 0.016 * k };
        let out = self.foot.way(r);
        [0., more].iter().all(|z| over.ray(self.foot.world([c[0], c[1], q[2] - z]), out, 0.2 * k).is_some())
    }
}


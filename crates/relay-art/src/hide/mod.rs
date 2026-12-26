//! A skin's own detail: pores, the lines of joints and faces, veins, scars, warts, a skin drawn
//! tight round a hole (`f.skin(...)`). It is worked out on the finished figure, whoever made its
//! body, and painted into its pictures (`tex::field::Field::Hide`), so it costs no triangle, moves
//! with the skin in every clip, and changing it makes no body again.

pub mod coats;
pub mod ground;
pub mod ink;
pub mod lines;
pub mod marks;
pub mod motifs;
pub mod places;
pub mod stain;
pub mod veins;

use crate::recipe::{BoneRecipe, Span, Spot as At};
use crate::rig::human::build::HumanRecipe;
use crate::rig::{Figure, Hang};
use ground::{Foot, Ground};
use lines::Lines;
use marks::{chance, ease, flat, mix, on, smooth, Dot, Here, Line, Marks, Spot, Stroke};
use places::{of_face, Where, WORDS};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::Mesh;
use serde::Serialize;
use std::collections::BTreeMap;

/// `f.skin(...)`: the whole skin when it has no kind, one thing on it when it has.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct HideRecipe {
    pub kind: Option<String>,
    pub at: Vec<String>,
    pub much: f64,
    /// Metres across: of one wart, of a scar's band.
    pub size: Option<f64>,
    /// Metres round a place it reaches, and long.
    pub reach: Option<f64>,
    pub long: Option<f64>,
    /// Degrees from across the limb.
    pub turn: f64,
    pub both: bool,
    pub seed: u32,
    /// Of the whole skin: years, and how much of each it has.
    pub age: Option<f64>,
    pub pores: Option<f64>,
    pub wrinkles: Option<f64>,
    pub veins: Option<f64>,
    /// The materials that are skin, when they are not the body's own.
    pub on: Vec<String>,
    #[serde(skip)]
    pub span: Span,
}

impl HideRecipe {
    /// One mark at one place, the rest of it as usual.
    pub fn one(kind: &str, at: &str, much: f64, both: bool, seed: u32, span: Span) -> HideRecipe {
        HideRecipe { kind: Some(kind.into()), at: vec![at.into()], much, size: None, reach: None, long: None, turn: 0., both, seed, age: None, pores: None, wrinkles: None, veins: None, on: Vec::new(), span }
    }
}

/// One kind of small thing: what it is drawn as, how many a square metre, how wide in millimetres, and how tall for its width.
struct Small {
    name: &'static str,
    spot: Spot,
    many: f32,
    wide: [f32; 2],
    tall: f32,
}

const fn small(name: &'static str, spot: Spot, many: f32, wide: [f32; 2], tall: f32) -> Small {
    Small { name, spot, many, wide, tall }
}

const SMALL: [Small; 11] = [
    small("freckles", Spot::Freckle, 9000., [0.9, 2.8], 0.),
    small("moles", Spot::Mole, 26., [1.4, 4.2], 0.12),
    small("spots", Spot::Freckle, 420., [3., 9.], 0.),
    small("warts", Spot::Wart, 520., [2.5, 11.], 0.26),
    small("pits", Spot::Pit, 1600., [2.0, 6.], 0.30),
    small("boils", Spot::Boil, 320., [2.5, 7.], 0.20),
    small("sores", Spot::Sore, 260., [9., 26.], 0.05),
    small("bumps", Spot::Bump, 26_000., [1.2, 3.2], 0.13),
    small("blotches", Spot::Blotch, 190., [14., 55.], 0.),
    small("pale", Spot::Pale, 150., [14., 60.], 0.),
    small("bruises", Spot::Bruise, 9., [25., 75.], 0.),
];

/// What a figure is told of that has marks and no paint.
pub const UNPAINTED: &str = "skin(), stain() and ink() are painted by texture(), and it has none: nothing of them is there";

/// Everything `skin()` can put on a skin.
pub const KINDS: [&str; 21] = [
    "pores", "wrinkles", "veins", "sag", "drawn", "scar", "cut", "stitches", "stretchmarks", "cords", "freckles", "moles", "spots", "warts", "pits", "boils", "sores", "bumps", "blotches", "pale", "bruises",
];

/// Kinds that are one thing at one place, rather than many over some of it.
pub fn is_one(kind: &str) -> bool {
    matches!(kind, "scar" | "cut" | "stitches" | "drawn")
}

/// The materials that are a figure's skin, when it has one to work into: `human()`'s own, those a
/// call names, or all its body is made of once it asked for any.
pub fn skins(r: &crate::recipe::FigureRecipe, f: &Figure) -> Vec<String> {
    let named: Vec<String> = r.hides.iter().flat_map(|h| h.on.clone()).collect();
    if !named.is_empty() { return named }
    if r.human.is_some() { return ["Skin", "Head"].map(String::from).to_vec() }
    if r.hides.is_empty() && r.inks.iter().all(|h| !h.on.is_empty()) { return Vec::new() }
    let (slot, part) = (f.mesh.u32s("mat").unwrap_or_default(), f.mesh.u32s("part").unwrap_or_default());
    let mut has = vec![false; f.mats.len()];
    slot.iter().enumerate().filter(|(i, _)| part.get(*i).is_none_or(|p| *p == 0)).for_each(|(_, s)| if let Some(h) = has.get_mut(*s as usize) { *h = true });
    f.mats.iter().zip(has).filter(|(_, h)| *h).map(|(m, _)| m.clone()).collect()
}

/// How far lines have come at an age: 0 until twenty, 1 at seventy.
fn lined(age: f64) -> f32 {
    ((age - 22.) / 50.).clamp(0., 1.25) as f32
}

/// The figure's bones as a recipe would say them, for places on them.
fn said(f: &Figure) -> Vec<BoneRecipe> {
    let g = crate::rig::globals(&f.joints, &f.rest());
    f.joints.iter().zip(&g).map(|(j, g)| BoneRecipe { name: j.name.clone(), parent: j.parent.map(|p| f.joints[p].name.clone()), at: At::At(g.t.map(f64::from)), rot: [0.; 3], socket: false, span: Span::default() }).collect()
}

/// Where a word or a place on a bone is.
struct Found<'a> {
    of: Where<'a>,
    /// The middle of it, on the skin.
    mid: Option<Foot>,
}

struct Work<'a> {
    g: &'a Ground<'a>,
    bones: Vec<BoneRecipe>,
    strokes: Vec<Stroke>,
    dots: Vec<Dot>,
    /// Pores and grain at each point of the mesh, when it is not as usual.
    pores: Vec<f32>,
}

/// What the skin of a figure is made of, or whose place in the recipe is wrong and why. `is` says
/// which faces of `mesh` are skin.
pub fn made(f: &Figure, mesh: &Mesh, hangs: &[Hang], human: Option<&HumanRecipe>, all: &[HideRecipe], key: [u8; 32], is: impl Fn(usize) -> bool) -> Result<Marks, (Span, String)> {
    let face = face(f, human);
    let g = Ground::new(f, mesh, hangs, face, is);
    if g.is_empty() { return Ok(Marks::new(key, &[], Vec::new())) }
    let mut w = Work { g: &g, bones: said(f), strokes: Vec::new(), dots: Vec::new(), pores: vec![1.; mesh.positions.len()] };
    // The whole of it first, as the last call without a kind said it; a body made by human() has one unasked.
    let whole = all.iter().rfind(|h| h.kind.is_none());
    // An ogre's hide has more on it unasked, less where a call says otherwise.
    let own: Vec<HideRecipe> = human.map_or(&[][..], |h| crate::rig::human::brute::hide(&h.kind)).iter().filter(|x| all.iter().all(|a| a.kind.as_deref() != Some(x.0))).map(|(kind, at, much)| HideRecipe::one(kind, at, *much, false, 7, Span::default())).collect();
    let age = whole.and_then(|h| h.age).or(human.map(|h| h.age));
    if let Some(age) = age {
        let say = |x: Option<f64>, usual: f64| x.unwrap_or(usual) as f32;
        let seed = whole.map_or(1, |h| h.seed);
        // A brute's thick hide creases early.
        let own_kind = human.is_some_and(|h| crate::rig::human::brute::of(&h.kind).is_some());
        let old = if own_kind { lined(age).max(0.75) } else { lined(age) };
        let much = say(whole.and_then(|h| h.wrinkles), if own_kind { 1.3 } else { 1. });
        w.pores.iter_mut().for_each(|p| *p = say(whole.and_then(|h| h.pores), if age < 14. { 0.35 } else { 1. }));
        if much > 0. {
            let l = Lines { g: &g, old, much, seed, at: &[] };
            type Lays<'x> = &'x (dyn Fn(&mut Vec<Stroke>) + Sync);
            let some: [Lays; 4] = [&|o| l.joints(o), &|o| l.face(o), &|o| l.fine(o, true), &|o| l.fine(o, false)];
            let made: Vec<Vec<Stroke>> = some.par_iter().map(|f| { let mut o = Vec::new(); f(&mut o); o }).collect();
            made.into_iter().for_each(|m| w.strokes.extend(m));
        }
        // They stand out on lean, strong and old hands.
        let (lean, strong, masc) = human.map_or((0.5, 0.5, 0.5), |h| (1. - h.weight.min(1.), h.muscle, h.masc));
        let usual = if age < 14. { 0. } else { (0.10 + 0.35 * old as f64 + 0.35 * (lean - 0.4) + 0.3 * (strong - 0.5) + 0.15 * masc).clamp(0., 1.) };
        let much = say(whole.and_then(|h| h.veins), usual);
        if much > 0.02 { veins::usual(&g, much, seed, &mut w.strokes) }
        if whole.is_some_and(|h| h.age.is_some()) || human.is_some() {
            // Years in the sun: a few spots on hands and brow.
            let sun = ((age - 48.) / 30.).clamp(0., 1.) as f32;
            if sun > 0. { for p in ["hands", "brow", "forearms", "scalp"] { w.many(&SMALL[2], &Where::Word(p), 0.8 * sun, None, seed ^ 0x50) } }
        }
    }
    if let Some(b) = human.and_then(|h| h.bones().ok().map(|b| (h, b))) {
        let bones = crate::rig::human::body::Bones(&b.1);
        let much = whole.and_then(|h| h.wrinkles).unwrap_or(1.) as f32;
        if much > 0. {
            let toes = crate::rig::human::foot::Frame::new(b.0, &bones, crate::rig::human::body::scale(&bones));
            for s in [1f32, -1.] {
                let rows: Vec<[V3; 4]> = toes.toes().map(|t| t.map(|p| [p[0] * s, p[1], p[2]])).collect();
                Lines { g: &g, old: lined(whole.and_then(|h| h.age).unwrap_or(b.0.age)), much, seed: whole.map_or(1, |h| h.seed), at: &[] }.toes(&rows, &mut w.strokes);
            }
        }
        for (i, n) in crate::rig::human::hand::nails(b.0, &bones).into_iter().chain(crate::rig::human::foot::nails(b.0, &bones)).enumerate() {
            for s in [1f32, -1.] {
                let over = |v: V3| [v[0] * s, v[1], v[2]];
                let Some(f) = g.out(over(n.at), over(n.up), 0.05 * g.s) else { continue };
                w.dots.push(Dot { spot: Spot::Nail, at: f.at, up: flat(add(f.up, over(n.up)), flat(over(n.way), f.up)), way: flat(over(n.way), f.up), long: n.long / n.wide, r: n.wide, tall: 0.00042 * g.s * (n.wide / 0.0057).sqrt(), seed: 0x4a + i as u32 });
            }
        }
    }
    for h in own.iter().chain(all) {
        let Some(kind) = h.kind.as_deref() else { continue };
        let wrong = |m: String| (h.span.clone(), m);
        let found = w.find(h).map_err(wrong)?;
        for (i, at) in found.iter().enumerate() { w.put(h, kind, at, h.seed.wrapping_add(i as u32 * 101), &found).map_err(wrong)? }
    }
    let Work { strokes, dots, pores, .. } = w;
    let brute = human.is_some_and(|h| crate::rig::human::brute::of(&h.kind).is_some());
    Ok(Marks::new(key, &strokes, dots).with(&g, pores, if brute { 1. } else { 0.28 }, age.map_or(0.3, lined)))
}

/// Where the face of a figure is, if it has one.
pub fn face(f: &Figure, human: Option<&HumanRecipe>) -> Option<crate::rig::human::head::Face> {
    match human { Some(h) => crate::rig::human::face(h).ok(), None => guessed(f) }
}

/// Where a face is on a head nobody made here: by its bone, and how high it stands over that.
fn guessed(f: &Figure) -> Option<crate::rig::human::head::Face> {
    let head = f.joint("head")?;
    let at = crate::rig::globals(&f.joints, &f.rest())[head].t;
    let top = f.mesh.positions.iter().zip(&f.skin).filter(|(_, h)| h.iter().any(|(j, w)| *j as usize == head && *w > 0.6)).map(|(p, _)| p[2]).fold(at[2], f32::max);
    let h = HumanRecipe::of("human")?;
    let own = crate::rig::human::face(&h).ok()?;
    let k = (top - at[2]) / 23.2 / own.cm;
    if !(0.2..20.).contains(&k) { return None }
    let b = h.bones().ok()?;
    let from = b.iter().find(|b| b.0 == "head")?.2;
    let to = |p: V3| add(at, mul(sub(p, from), k));
    Some(crate::rig::human::head::Face { at: to(own.at), cm: own.cm * k, eye: to(own.eye), ball: own.ball * k, lid: own.lid * k, mouth: own.mouth.map(to), nose: to(own.nose), cheek: to(own.cheek), ear: to(own.ear), chin: to(own.chin), brow: own.brow.iter().map(|p| to(*p)).collect(), hinge: to(own.hinge), ..own })
}

impl<'a> Work<'a> {
    /// The places a call names, each other side's too when it says both.
    fn find<'h>(&self, h: &'h HideRecipe) -> Result<Vec<Found<'h>>, String> {
        let mut out = Vec::new();
        for at in &h.at {
            if let Some(w) = WORDS.iter().find(|w| *w == at) {
                if of_face(w) && self.g.face.is_none() { return Err(format!("skin() at {at:?}: this body has no head to have that on")) }
                let one = is_one(h.kind.as_deref().unwrap_or("")).then(|| self.middle(w)).flatten();
                if let Some(m) = one.filter(|m| h.both && m.at[0].abs() > 0.02 * self.g.s) {
                    let o = self.g.near([-m.at[0], m.at[1], m.at[2]], 0.05 * self.g.s);
                    out.push(Found { of: Where::Word(w), mid: o });
                }
                out.push(Found { of: Where::Word(w), mid: one });
                continue;
            }
            let look = crate::star_lines::look(&self.bones, at).map_err(|e| format!("skin() `at`: {e}"))?.map(|x| x as f32);
            let r = h.reach.map_or(0.09 * self.g.s, |r| r as f32);
            let mut one = |x: f32| {
                let (from, way) = ([look[0] * x, look[1], look[2]], [look[3] * x, look[4], look[5]]);
                let (foot, rim) = self.g.out(from, way, 0.8 * self.g.s).map(|f| (f, 0.)).or_else(|| self.g.hole(from, way)).or_else(|| self.g.near(from, 0.3 * self.g.s).map(|f| (f, 0.))).ok_or_else(|| format!("skin() at {at:?}: there is no skin there"))?;
                out.push(Found { of: Where::Round { at: foot.at, up: foot.up, r, rim }, mid: Some(foot) });
                Ok::<(), String>(())
            };
            one(1.)?;
            if h.both && (look[0].abs() > 1e-4 || look[3].abs() > 1e-3) { one(-1.)? }
        }
        Ok(out)
    }

    /// The middle of what a word says, on its left side when it has two.
    fn middle(&self, w: &str) -> Option<Foot> {
        let all: Vec<(Foot, f32)> = (0..6000).into_par_iter().map(|k| { let f = self.g.any(0x31d, k); let h = self.g.hang(&f); let x = places::word(self.g, w, &f, &h); (f, x * x * x) }).filter(|x| x.1 > 0.02).collect();
        let sum = |k: &dyn Fn(&Foot) -> f32| all.iter().map(|(f, w)| k(f) * w).sum::<f32>();
        let n = sum(&|_| 1.).max(1e-9);
        // On both sides and little between: the left one.
        let apart = sum(&|f| f32::from(f.at[0].abs() > 0.035 * self.g.s)) / n > 0.8;
        let left = |f: &Foot| f32::from(!apart || f.at[0] > 0.);
        let m = sum(&left).max(1e-9);
        self.g.near(std::array::from_fn(|i| sum(&|f| f.at[i] * left(f)) / m), 0.5 * self.g.s)
    }

    /// Many small ones over a place, none on another.
    fn many(&mut self, k: &Small, at: &Where, much: f32, size: Option<f64>, seed: u32) {
        let g = self.g;
        let s = g.s;
        let much = much.max(0.);
        // Twice as large, four times fewer.
        let wide = size.map_or(k.wide.map(|w| w * 1e-3 * s), |w| [w as f32 * 0.35, w as f32]);
        let less = (k.wide[1] * 1e-3 * s / wide[1]).powi(2).min(60.);
        let many = k.many / (s * s) * less * much * 2.;
        let own = |i: u32, j: u32| chance(seed ^ 0x9d07, i * 16 + j);
        let place = |i: u32| -> Option<(Foot, f32)> {
            let f = match at {
                Where::Word(_) => g.any(seed, i),
                Where::Round { at, up, r, rim } => {
                    let a = flat(if up[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }, *up);
                    let (turn, off) = (own(i, 0) * std::f32::consts::TAU, (rim * rim + own(i, 1) * r * (r + 2. * rim)).sqrt());
                    g.near(on(on(*at, a, off * turn.cos()), cross(*up, a), off * turn.sin()), (r + rim) * 1.2)?
                }
            };
            let on = at.on(g, &f, &g.hang(&f));
            (own(i, 2) < on).then_some((f, on))
        };
        let n = match at { Where::Word(_) => many * g.area(), Where::Round { r, rim, .. } => (many * std::f32::consts::PI * r * (r + 2. * rim)).max(1.) }.clamp(0., 300_000.).round() as u32;
        let mut found: Vec<(u32, Foot, f32)> = (0..n).into_par_iter().filter_map(|i| place(i).map(|(f, w)| (i, f, w))).collect();
        // A place that is named has one at least, in its middle and as large as it has room for.
        let mut whole = false;
        if let (true, Where::Round { at, r, rim: 0., .. }) = (many > 0. && found.len() < 2, at) {
            if let Some(f) = g.near(*at, 0.05 * s) { (found, whole) = (vec![(0, f, 1.)], 2. * r <= wide[1] * 1.6) }
        }
        // Those that would lie on each other do not, unless they are flat.
        let mut there: BTreeMap<[i32; 3], Vec<(V3, f32)>> = BTreeMap::new();
        let side = wide[1].max(1e-4);
        for (i, f, w) in found {
            let u = own(i, 3);
            let r = (wide[0] + (wide[1] - wide[0]) * if whole { 1. } else { u * u * u }) / 2. * (0.6 + 0.4 * w);
            let bx = f.at.map(|x| (x / side).floor() as i32);
            let flat_ = matches!(k.spot, Spot::Freckle | Spot::Blotch | Spot::Pale | Spot::Bruise);
            if !flat_ {
                let hit = (-1..=1).any(|a| (-1..=1).any(|b| (-1..=1).any(|c| there.get(&[bx[0] + a, bx[1] + b, bx[2] + c]).is_some_and(|v| v.iter().any(|(p, q)| len(sub(*p, f.at)) < (r + q) * 0.92)))));
                if hit { continue }
                there.entry(bx).or_default().push((f.at, r));
            }
            let turn = own(i, 4) * std::f32::consts::TAU;
            let a = g.across(&f);
            let way = add(mul(a, turn.cos()), mul(cross(f.up, a), turn.sin()));
            let tall = if flat_ { (0.35 + 0.65 * own(i, 5)) * (0.5 + much).min(1.) } else { r * 2. * k.tall * (0.7 + 0.6 * own(i, 5)) };
            self.dots.push(Dot { spot: k.spot, at: f.at, up: f.up, way: flat(way, f.up), long: 1. + 0.35 * own(i, 6), r, tall, seed: seed ^ i.wrapping_mul(2_654_435_761) });
        }
    }

    /// A line over the skin both ways from a place, `turn` degrees from across the limb.
    fn both_ways(&self, f: &Foot, turn: f32, long: f32, seed: u32) -> Vec<V3> {
        let a = self.g.across(f);
        let t = turn.to_radians();
        let way = add(mul(a, t.cos()), mul(cross(f.up, a), t.sin()));
        let step = (long / 14.).clamp(0.001 * self.g.s, 0.01 * self.g.s);
        let walk = |back: f32| {
            let (mut at, mut d) = (*f, mul(way, back));
            let mut l = Vec::new();
            for k in 0..(long / 2. / step).ceil() as u32 {
                let bend = 0.16 * (chance(seed, k + if back > 0. { 50 } else { 90 }) - 0.5);
                d = unit(add(d, mul(cross(at.up, d), bend)));
                let Some(n) = self.g.step(&at, d, step) else { break };
                d = flat(d, n.up);
                at = n;
                l.push(at.at);
            }
            l
        };
        let mut l = walk(-1.);
        l.reverse();
        l.push(f.at);
        l.extend(walk(1.));
        l
    }

    fn put(&mut self, h: &HideRecipe, kind: &str, at: &Found, seed: u32, all: &[Found]) -> Result<(), String> {
        let g = self.g;
        let (s, much) = (g.s, h.much as f32);
        let mm = 1e-3 * s;
        if let Some(k) = SMALL.iter().find(|k| k.name == kind) {
            self.many(k, &at.of, much, h.size, seed);
            return Ok(());
        }
        let long = |usual: f32| h.long.map_or(usual * s, |l| l as f32);
        let wide = |usual: f32| h.size.map_or(usual * mm, |w| w as f32 / 2.);
        match kind {
            "pores" => {
                for (v, p) in g.mesh.positions.iter().enumerate() {
                    if let Some(f) = g.near(*p, 1e-4) { let on = at.of.on(g, &f, &g.hang(&f)); self.pores[v] += (much * 3. - self.pores[v]) * on }
                }
            }
            // One call: each place it names is one of theirs.
            "wrinkles" if std::ptr::eq(at, &all[0]) => {
                let at: Vec<Where> = all.iter().map(|f| f.of).collect();
                let l = Lines { g, old: 0.35 + 1.1 * much, much: 0.4 + 1.1 * much, seed, at: &at };
                l.joints(&mut self.strokes);
                l.face(&mut self.strokes);
                l.fine(&mut self.strokes, true);
                l.fine(&mut self.strokes, false);
            }
            "wrinkles" => {}
            "veins" => veins::at(g, &at.of, much, h.long.map(|l| l as f32), h.size.map(|w| w as f32), seed, &mut self.strokes),
            "sag" | "stretchmarks" | "cords" => {
                // How many, how long and wide in millimetres, how deep, and whether they run along the limb.
                let (line, many, l, w, deep, up) = match kind { "sag" => (Line::Fold, 260., 75., 2.6, 1.5, false), "cords" => (Line::Cord, 130., 90., 3.2, 1.6, true), _ => (Line::Scar, 900., 26., 1.1, -0.12, true) };
                let n = (many * 2. * much / (s * s) * g.area()).min(60_000.) as u32;
                let (l, w) = (long(l * 1e-3), wide(w));
                let more: Vec<Stroke> = (0..n).into_par_iter().filter_map(|i| {
                    let f = g.any(seed, i);
                    let own = |k: u32| chance(seed ^ 0x5a9, i * 8 + k);
                    let on = at.of.on(g, &f, &g.hang(&f));
                    if own(0) > on { return None }
                    let turn = if up { 90. } else { 0. } + (own(1) - 0.5) * 26.;
                    let mut p = self.both_ways(&f, turn, l * (0.5 + own(2)), seed ^ i);
                    if p.len() < 4 { return None }
                    // What sags hangs lowest in its middle.
                    if !up {
                        let m = p.len() as f32 - 1.;
                        let drop: Vec<V3> = p.iter().enumerate().map(|(k, q)| { let t = k as f32 / m * 2. - 1.; [q[0], q[1], q[2] - 0.16 * l * (1. - t * t)] }).collect();
                        p = g.lay(&drop, 0.05 * s);
                    }
                    (p.len() > 3).then(|| Stroke::new(line, smooth(&p, 2), w * (0.6 + 0.8 * own(3)), deep * mm * (0.4 + 0.6 * much) * on * (0.5 + own(4)) * h.size.map_or(1., |x| x as f32 / 2. / (2.6 * mm)), seed ^ i))
                }).collect();
                self.strokes.extend(more);
            }
            "scar" | "cut" | "stitches" => {
                let Some(f) = &at.mid else { return Err(format!("skin({kind:?}): there is no skin at that place")) };
                let l = self.both_ways(f, h.turn as f32, long(0.07), seed);
                if l.len() < 4 { return Err(format!("skin({kind:?}): there is not that much skin at that place; a smaller long=")) }
                let l = smooth(&l, 3);
                let (line, w, deep) = match kind { "cut" => (Line::Cut, wide(1.3), 1.1 * (0.4 + 1.2 * much)), "scar" => (Line::Scar, wide(2.0), 0.35 * (0.3 + 1.4 * much)), _ => (Line::Cut, wide(0.8), 0.7) };
                self.strokes.push(Stroke::new(line, l.clone(), w, deep * mm, seed));
                if kind == "stitches" { self.sewn(&l, w, seed) }
            }
            "drawn" => {
                let Some(f) = &at.mid else { return Err("skin(\"drawn\"): there is no skin at that place".into()) };
                // Round a mouth that is cut there, from its own edge.
                let open = self.g.near(f.at, 3. * s).map_or(0., |n| len(sub(n.at, f.at)));
                let cut = open > 0.004 * s;
                let hole = h.size.map_or(0.02 * s, |w| w as f32 / 2.).max(open);
                let far = h.reach.map_or((hole * 2.2).min(hole * 0.6 + 0.07 * s), |r| r as f32);
                self.drawn(f, hole, cut, far, much, seed);
            }
            _ => return Err(format!("skin() has no kind {kind:?}")),
        }
        Ok(())
    }

    /// Thread through both sides of a cut, with the skin dented where it goes in.
    fn sewn(&mut self, l: &[V3], wide: f32, seed: u32) {
        let mm = 1e-3 * self.g.s;
        let apart = 7. * mm;
        let mut left = apart * 0.5;
        for (k, w) in l.windows(2).enumerate() {
            let d = len(sub(w[1], w[0]));
            left -= d;
            if left > 0. { continue }
            left += apart;
            let Some(f) = self.g.near(mix(w[0], w[1], 0.5), 0.01) else { continue };
            let j = chance(seed ^ 0x7e, k as u32) - 0.5;
            let side = unit(add(cross(f.up, flat(sub(w[1], w[0]), f.up)), mul(flat(sub(w[1], w[0]), f.up), 0.3 * j)));
            let half = wide + (3.6 + 1.2 * j) * mm;
            let bar: Vec<V3> = [-1f32, -0.5, 0., 0.5, 1.].iter().filter_map(|t| self.g.near(on(f.at, side, t * half), 0.01)).map(|f| f.at).collect();
            if bar.len() < 3 { continue }
            for e in [bar[0], bar[bar.len() - 1]] {
                self.dots.push(Dot { spot: Spot::Pit, at: e, up: f.up, way: side, long: 1.2, r: 1.1 * mm, tall: 0.45 * mm, seed: seed ^ k as u32 });
            }
            self.strokes.push(Stroke::even(Line::Thread, bar, 0.42 * mm, 0.75 * mm, seed ^ k as u32));
        }
    }

    /// Skin drawn together toward a hole: long folds out from its edge, that fork and fade.
    fn drawn(&mut self, f: &Foot, hole: f32, cut: bool, far: f32, much: f32, seed: u32) {
        let g = self.g;
        let a = flat(if f.up[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }, f.up);
        let b = cross(f.up, a);
        // About as many as fit round it, deep ones first and finer ones between.
        for (round, (apart, wide, deep, long)) in [(0.16f32, 0.034f32, 0.022f32, 1f32), (0.075, 0.016, 0.010, 0.6), (0.032, 0.006, 0.0035, 0.34)].into_iter().enumerate() {
            let n = (std::f32::consts::TAU / apart).round() as u32;
            let lines: Vec<Vec<Stroke>> = (0..n).into_par_iter().map(|i| {
                let own = |k: u32| chance(seed ^ (round as u32 * 977 + 5), i * 8 + k);
                let t = (i as f32 + 0.7 * (own(0) - 0.5)) / n as f32 * std::f32::consts::TAU;
                let out = add(mul(a, t.cos()), mul(b, t.sin()));
                let edge = |r: f32| g.near(on(f.at, out, r), (hole * 1.5).max(0.01)).filter(|p| { let d = sub(p.at, on(f.at, out, r)); !cut || len(flat_by(d, f.up)) < 0.04 * hole + 0.6 * dot(d, f.up).abs() });
                // A cut one's edge is where skin is first met on the way out from its middle.
                let Some(mut at) = (if cut { (1..80).find_map(|k| edge(k as f32 * 0.04 * hole)) } else { edge(hole * (1. + 0.12 * own(1))) }) else { return Vec::new() };
                let mut d = out;
                let long = far * long * (0.45 + 0.75 * own(2));
                let step = (hole * 0.12).clamp(0.0015, 0.02);
                let mut l = vec![at.at];
                for k in 0..(long / step) as u32 {
                    // Outward, wandering a little.
                    let way = flat(sub(at.at, f.at), at.up);
                    d = unit(add(mul(d, 0.6), mul(way, 0.4)));
                    d = unit(add(d, mul(cross(at.up, d), 0.35 * (chance(seed ^ i, k + 300 * round as u32) - 0.5))));
                    let Some(next) = g.step(&at, d, step) else { break };
                    at = next;
                    l.push(at.at);
                }
                if l.len() < 4 { return Vec::new() }
                let l = smooth(&l, 2);
                let m = l.len() as f32 - 1.;
                let size = (hole * 0.6 + 0.02 * g.s).min(hole * 1.6);
                let at_ = |k: usize| k as f32 / m;
                vec![Stroke { line: Line::Crease, wide: (0..l.len()).map(|k| size * wide * (1. - 0.55 * at_(k))).collect(), deep: (0..l.len()).map(|k| size * deep * much * 2. * (0.6 + 0.8 * own(3)) * (1. - at_(k)).powf(0.8) * ease(at_(k) * 14. + 0.35)).collect(), at: l, seed: seed ^ i }]
            }).collect();
            self.strokes.extend(lines.into_iter().flatten());
        }
    }
}

/// What of `d` lies across `up`.
fn flat_by(d: V3, up: V3) -> V3 {
    sub(d, mul(up, dot(d, up)))
}

/// How coarsely pores lie at a place of the body, 0 to 1, and how much its skin shows the small fields between its lines.
fn usual(g: &Ground, f: &Foot) -> [f32; 2] {
    let hang = g.hang(f);
    let w = |n: &str| places::word(g, n, f, &hang);
    let face = w("face");
    let pore = 0.16 + 0.10 * w("trunk") + face * 0.30 + w("nose") * 0.75 + w("cheeks") * 0.42 + w("chin") * 0.35 + w("brow") * 0.20 - w("eyes") * 0.25;
    let grain = 0.45 + 0.75 * w("hands") + 0.7 * w("joints") + 0.35 * w("neck") - 0.15 * face;
    let bare = (1. - 0.85 * w("palms") - 0.85 * w("soles")).max(0.);
    [(pore * bare).clamp(0., 1.2), (grain * (0.3 + 0.7 * bare)).clamp(0., 1.3)]
}

impl Marks {
    /// With what the skin is at each point of the mesh. `thick`: 1 for a beast's or an ogre's hide, little for a person's skin.
    fn with(mut self, g: &Ground, pores: Vec<f32>, thick: f32, old: f32) -> Marks {
        self.s = g.s;
        self.skin = g.each(Here::default(), |f| {
            let [a, b] = usual(g, f);
            let ([worn, fair, flush, wet], bends) = zones(g, f, thick);
            // Skin that is much bent lies in folds, and thick skin everywhere but where it is soft.
            // On a person's arm those folds, a centimetre apart, look like an elephant's.
            let folded = thick * thick * (0.25 + 0.55 * worn + 0.45 * bends - 0.35 * fair) + (1. - thick) * 0.30 * bends * (0.3 + 0.7 * old);
            let netted = thick * (0.55 + 0.45 * worn) + (1. - thick) * (0.10 + 0.35 * bends + 0.25 * old);
            let way = g.on_face(f.at, f.up).map_or_else(|| g.across(f), |x| x.0);
            Here { is: [a, b, worn * thick, fair * thick, flush * thick, wet, folded.clamp(0., 1.), netted.clamp(0., 1.)], way }
        });
        self.skin.iter_mut().zip(pores).for_each(|(h, k)| { h.is[0] *= k; h.is[1] *= 0.4 + 0.6 * k.min(1.5) });
        self
    }
}

/// The zones a skin has with nothing said: worn, fair, red with blood, wet; and how much it bends there.
fn zones(g: &Ground, f: &Foot, thick: f32) -> ([f32; 4], f32) {
    let hang = g.hang(f);
    let w = |n: &str| places::word(g, n, f, &hang);
    let side = if f.at[0] < 0. { -1. } else { 1. };
    // The outside of an arm looks away from the body, up and back; of a leg away and ahead.
    let (arms, legs) = (w("arms"), w("legs"));
    let arm = ease(0.45 + 0.75 * (0.65 * f.up[2] + 0.55 * f.up[0] * side + 0.45 * f.up[1]));
    let leg = ease(0.45 + 0.75 * (0.75 * f.up[0] * side - 0.35 * f.up[1]));
    let most = |l: &[f32]| l.iter().copied().fold(0f32, f32::max);
    let (elbows, knees, knuckles, lips, nose) = (w("elbows"), w("knees"), w("knuckles"), w("lips"), w("nose"));
    // On a thick hide its blood is at the nose's tip and fades from there: as much on all of the nose is a patch with a rim.
    let rosy = if thick > 0.9 { 0.74 } else { 1. };
    let bends = most(&[w("joints"), elbows, knees, knuckles, w("neck") * 0.7]);
    let worn = most(&[w("back"), w("shoulders"), w("nape"), 0.8 * w("scalp"), 0.7 * w("brow"), elbows, knees, knuckles, 0.75 * arms * arm, 0.6 * legs * leg, 0.6 * w("hands"), 0.6 * w("feet")]);
    let fair = most(&[w("belly"), 0.6 * w("chest"), w("palms"), w("soles"), 0.75 * arms * (1. - arm), 0.55 * legs * (1. - leg), 0.5 * w("neck") * (1. - w("nape"))]);
    let flush = most(&[0.8 * elbows, 0.8 * knees, knuckles, 0.8 * w("toes"), w("ears"), rosy * if thick > 0.9 { nose.powi(3) } else { 0.9 * nose }, 0.6 * w("cheeks"), lips, 0.7 * w("eyes"), 0.35 * w("belly")]);
    let wet = most(&[lips * lips, 0.7 * rosy * nose * nose, 0.6 * w("eyes").powi(3), 0.35 * w("brow"), 0.25 * w("nape"), 0.08 * w("chest")]);
    ([worn.min(1.), fair.min(1.), flush.min(1.), wet.min(1.)], bends.min(1.))
}

/// Whether a place on the skin is nearer one side of something than its radius: for the sides of a hole.
pub fn within(p: V3, at: V3, up: V3, r: f32) -> bool {
    let d = sub(p, at);
    let h = dot(d, up);
    dot(d, d) - h * h < r * r && h.abs() < r
}

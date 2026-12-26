//! Paint for a face made from the cage. The mesh carries where each of its points is on the usual
//! head (`mark:face.x`, `.y`, `.z`, in centimetres) and how far it is over the lips, lids and ears, so what
//! is said here once lies right on every face: zones of colour, folds that come with age, and
//! hairs drawn one by one.

use super::field::{Batch, Field, Kind, Pattern, Scene};
use super::skin::Looks;
use super::{Layer, Paint, Rgb};
use super::noise::{hash, unit as share};
use crate::rig::human::bust::ease;
use crate::rig::human::build::HumanRecipe;
use crate::rig::human::growth;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use serde::Serialize;
use std::sync::{Arc, Mutex};

/// The marks a caged head's mesh has: its place on the usual head, then what [`Visage::Lip`], [`Visage::Lid`] and [`Visage::Ear`] are.
pub const MARKS: [&str; 6] = ["face.x", "face.y", "face.z", "face.lip", "face.lid", "face.ear"];

/// The same as the layers of a mesh are named.
pub const LAYERS: [&str; 6] = ["mark:face.x", "mark:face.y", "mark:face.z", "mark:face.lip", "mark:face.lid", "mark:face.ear"];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub enum Visage {
    /// Soft eggs on the usual head, on both sides: middle, half sizes, how much. The sum, to 1.
    Eggs(Vec<[f64; 7]>),
    /// 0 on the line between the lips, 1 where their red ends, to 3 away from them.
    Lip,
    /// 0 on the edge of the lids that touches the eye, .33 its front, 1 the fold, to 3; plus 10 on the lower one.
    Lid,
    Ear,
    /// How thick hair grows.
    Brow(f64),
    Beard,
    Scalp,
    /// Drawn one by one: 1 on it.
    Drawn(Drawn),
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
pub enum What {
    Brow,
    Stubble,
    Scalp,
    Moles,
}

/// Strokes on the skin: what, how much of it, of whom.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Drawn {
    pub what: What,
    pub much: f64,
    pub long: f64,
    pub masc: f64,
    pub seed: u32,
    /// The head's centimetre in metres.
    pub cm: f64,
}

/// `n`: the way out of the skin it lies on.
struct Stroke { a: V3, b: V3, wide: [f32; 2], much: f32, n: V3 }

/// Strokes and, for each small block of space, those that come near it.
struct Strokes { all: Vec<Stroke>, lo: V3, n: [usize; 3], from: Vec<u32>, of: Vec<u32> }

const BLOCK: f32 = 0.2;

impl Strokes {
    fn new(all: Vec<Stroke>) -> Strokes {
        let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
        let round = |s: &Stroke| { let m = s.wide[0].max(s.wide[1]) * 0.5 + 0.16; [std::array::from_fn::<f32, 3, _>(|k| s.a[k].min(s.b[k]) - m), std::array::from_fn(|k| s.a[k].max(s.b[k]) + m)] };
        for s in &all { let [a, b] = round(s); (0..3).for_each(|k| { lo[k] = lo[k].min(a[k]); hi[k] = hi[k].max(b[k]) }) }
        if all.is_empty() { return Strokes { all, lo: [0.; 3], n: [0; 3], from: vec![0], of: Vec::new() } }
        let n: [usize; 3] = std::array::from_fn(|k| ((hi[k] - lo[k]) / BLOCK) as usize + 1);
        let each = |s: &Stroke, f: &mut dyn FnMut(usize)| {
            let [a, b] = round(s);
            let c = |p: V3| -> [usize; 3] { std::array::from_fn(|k| (((p[k] - lo[k]) / BLOCK) as usize).min(n[k] - 1)) };
            let (a, b) = (c(a), c(b));
            for z in a[2]..=b[2] { for y in a[1]..=b[1] { for x in a[0]..=b[0] { f((z * n[1] + y) * n[0] + x) } } }
        };
        let mut from = vec![0u32; n[0] * n[1] * n[2] + 1];
        all.iter().for_each(|s| each(s, &mut |c| from[c + 1] += 1));
        (1..from.len()).for_each(|i| from[i] += from[i - 1]);
        let (mut next, mut of) = (from.clone(), vec![0u32; from[from.len() - 1] as usize]);
        all.iter().enumerate().for_each(|(i, s)| each(s, &mut |c| { of[next[c] as usize] = i as u32; next[c] += 1 }));
        Strokes { all, lo, n, from, of }
    }

    /// `px`: centimetres a pixel.
    fn at(&self, q: V3, px: f32) -> f32 {
        let c: [i64; 3] = std::array::from_fn(|k| ((q[k] - self.lo[k]) / BLOCK).floor() as i64);
        if (0..3).any(|k| c[k] < 0 || c[k] >= self.n[k] as i64) { return 0. }
        let c = (c[2] as usize * self.n[1] + c[1] as usize) * self.n[0] + c[0] as usize;
        let mut free = 1f32;
        for i in &self.of[self.from[c] as usize..self.from[c + 1] as usize] {
            let s = &self.all[*i as usize];
            let (d, v) = (sub(s.b, s.a), sub(q, s.a));
            let t = (dot(v, d) / dot(d, d).max(1e-9)).clamp(0., 1.);
            // Few triangles cut across the round of the skin: what lies over or under them is on them.
            let w = sub(v, mul(d, t));
            let off = len(sub(w, mul(s.n, dot(w, s.n) * 0.97)));
            let wide = s.wide[0] + (s.wide[1] - s.wide[0]) * t;
            // A hair thinner than a pixel covers a share of it.
            let r = (wide / 2.).max(px * 0.5);
            let on = ((r + px * 0.5 - off) / px).clamp(0., 1.) * (wide / 2. / r) * s.much;
            free *= 1. - on.min(1.);
        }
        1. - free
    }
}

impl Drawn {
    fn strokes(&self) -> Strokes {
        let g = growth::ground();
        let (much, masc, long, seed) = (self.much as f32, self.masc as f32, self.long as f32, self.seed);
        let die = |i: i32, k: i32| share(hash(i, k, 5, seed));
        // Laid flat on the skin from its root, `turn` off the way it should go.
        let laid = |n: V3, way: V3, turn: f32| -> V3 {
            let d = unit(sub(way, mul(n, dot(way, n))));
            let (s, c) = turn.sin_cos();
            add(mul(d, c), mul(cross(n, d), s))
        };
        let mut all = Vec::new();
        match self.what {
            What::Brow => {
                for side in [1f32, -1.] {
                    let many = (640. * much * (0.7 + 0.5 * masc)) as i32;
                    for i in 0..many {
                        let i = i + if side < 0. { 5000 } else { 0 };
                        // More of them toward the middle of its length, fewest at its ends.
                        let t = (die(i, 1) + 0.25 * (die(i, 2) - 0.5)).clamp(0., 1.);
                        let u = die(i, 3) * 2. - 1.;
                        let u = u * (0.75 + 0.35 * die(i, 4));
                        let up = [0., -0.12, 1.];
                        // Its beginning is loose: hairs thin out toward the nose.
                        if die(i, 9) > 0.25 + 0.75 * ease(t / 0.16 + 0.1 * die(i, 10)) { continue }
                        let root = add(growth::brow_at(t, masc), mul(up, u * growth::brow_wide(t, masc)));
                        let on = unit(sub(growth::brow_at(t + 0.04, masc), growth::brow_at(t - 0.04, masc)));
                        // Up beside the nose, then along; those over the line bend down to it and those under it up.
                        let rise = 0.80 * (1. - ease(t / 0.36)) - 0.10 - 0.52 * u * ease(t / 0.3) + 0.35 * (die(i, 5) - 0.5);
                        let l = (0.62 + 0.38 * ease(t / 0.4) - 0.25 * ease((t - 0.7) / 0.3)) * (0.75 + 0.5 * die(i, 6)) * (0.85 + 0.2 * masc) * long;
                        let step = |r: f32, l: f32| add(mul(on, r.cos() * l), mul(up, r.sin() * l));
                        let a = root;
                        let b = add(a, step(rise, l * 0.5));
                        let c = add(b, step(rise - 0.28 - 0.1 * u, l * 0.5));
                        let n = g.out(b);
                        let [a, b, c, n] = [g.front(a), g.front(b), g.front(c), n].map(|p| [p[0] * side, p[1], p[2]]);
                        let w = 0.019 * (0.75 + 0.5 * die(i, 7));
                        let m = 0.60 + 0.40 * die(i, 8);
                        all.push(Stroke { a, b, wide: [w, w * 0.9], much: m, n });
                        all.push(Stroke { a: b, b: c, wide: [w * 0.9, w * 0.3], much: m, n });
                    }
                }
            }
            What::Stubble | What::Scalp => {
                let head = self.what == What::Scalp;
                let thick = |q: V3, o: V3| if head { growth::scalp(q, o[2]) } else { growth::beard(q, o[0], o[2]) };
                for (q, n, i) in g.strewn(if head { 110. } else { 85. } * much.min(1.), seed, &thick) {
                    let l = long * (0.6 + 0.8 * die(i, 11));
                    let d = laid(n, growth::way(q, head), 0.9 * (crate::groom::luck(seed, i as u32, 12) - 0.5));
                    let w = if head { 0.014 } else { 0.021 } * (0.75 + 0.5 * die(i, 13));
                    all.push(Stroke { a: q, b: add(q, mul(d, l)), wide: [w, w * 0.45], much: 0.7 + 0.3 * die(i, 14), n });
                }
            }
            What::Moles => {
                for (q, n, i) in g.strewn(0.10 * much, seed, &|q, o| if q[2] < 5. && q[2] > -15. && q[1] < 2. && o[0] > 1.4 && o[1] > 2.2 { 0.22 } else { 0. }) {
                    let w = 0.055 + 0.15 * die(i, 21).powi(5);
                    all.push(Stroke { a: q, b: add(q, [0.01, 0., 0.02]), wide: [w; 2], much: 0.28 + 0.52 * die(i, 22).powi(2), n });
                }
            }
        }
        Strokes::new(all)
    }

    /// Drawn once for those that ask again.
    fn kept(&self) -> Arc<Strokes> {
        static KEPT: Mutex<Vec<(Drawn, Arc<Strokes>)>> = Mutex::new(Vec::new());
        let find = |k: &[(Drawn, Arc<Strokes>)]| k.iter().find(|x| x.0 == *self).map(|x| x.1.clone());
        let hold = || KEPT.lock().unwrap_or_else(|e| e.into_inner());
        if let Some(s) = find(&hold()) { return s }
        // Never made with the lock held: they grow on many threads, and one that waits for the others takes up
        // another piece of the picture meanwhile, which asks for the same lock and would wait for itself.
        let made = Arc::new(self.strokes());
        let mut kept = hold();
        if let Some(s) = find(&kept) { return s }
        kept.insert(0, (self.clone(), made.clone()));
        kept.truncate(12);
        made
    }
}

impl Visage {
    /// Its strokes made before many threads ask for them at once.
    pub fn ready(&self) {
        if let Visage::Drawn(d) = self { d.kept(); }
    }

    pub fn run(&self, b: &Batch, s: &Scene, out: &mut [f32]) {
        out.fill(0.);
        let mut has: [&[f32]; 6] = [&[]; 6];
        for (h, n) in has.iter_mut().zip(MARKS) {
            let Some((_, v)) = s.marks.iter().find(|m| m.0 == n) else { return };
            *h = v;
        }
        let read = |i: usize, k: usize| -> f32 { let (c, w) = &b.of[i]; (0..3).map(|j| has[k][c[j] as usize] * w[j]).sum() };
        let place = |i: usize| -> V3 { [read(i, 0), read(i, 1), read(i, 2)] };
        // A long triangle cuts under the round of the temple by more than a brow is wide there: what is drawn on the skin is
        // asked for at the skin over the place.
        let on_brow = |i: usize| -> V3 { let q = place(i); if q[1] < -3.5 && q[2] > 0. && q[2] < 4.5 { growth::ground().onto(q) } else { q } };
        match self {
            Visage::Eggs(eggs) => out.iter_mut().enumerate().for_each(|(i, o)| {
                let q = place(i);
                let q = [q[0].abs(), q[1], q[2]];
                *o = eggs.iter().map(|e| { let d: f32 = (0..3).map(|k| ((q[k] - e[k] as f32) / e[k + 3] as f32).powi(2)).sum(); if d < 1. { (1. - d) * (1. - d) * e[6] as f32 } else { 0. } }).sum::<f32>().clamp(0., 1.);
            }),
            Visage::Lip => out.iter_mut().enumerate().for_each(|(i, o)| *o = read(i, 3)),
            Visage::Lid => out.iter_mut().enumerate().for_each(|(i, o)| { let q = place(i); *o = read(i, 4) + if q[2] < 0.05 * (q[0].abs() - 3.2) - 0.05 { 10. } else { 0. } }),
            Visage::Ear => out.iter_mut().enumerate().for_each(|(i, o)| *o = read(i, 5)),
            Visage::Brow(masc) => out.iter_mut().enumerate().for_each(|(i, o)| *o = growth::brow(place(i), *masc as f32)),
            Visage::Beard => out.iter_mut().enumerate().for_each(|(i, o)| *o = growth::beard(place(i), read(i, 3), read(i, 5))),
            Visage::Scalp => out.iter_mut().enumerate().for_each(|(i, o)| *o = growth::scalp(place(i), read(i, 5))),
            Visage::Drawn(d) => {
                let strokes = d.kept();
                let px = b.px / d.cm as f32;
                out.iter_mut().enumerate().for_each(|(i, o)| *o = strokes.at(if d.what == What::Brow { on_brow(i) } else { place(i) }, px));
            }
        }
    }
}

fn to(c: Rgb, d: Rgb, t: f64) -> Rgb {
    std::array::from_fn(|k| c[k] + (d[k] - c[k]) * t)
}

/// The coats of a face over its plain skin. `cm`: its centimetre in metres.
pub fn face(r: &HumanRecipe, k: &Looks, cm: f64, skin: Vec<Layer>) -> Vec<Layer> {
    let mut coats = skin;
    let (masc, old, young) = (r.masc, r.old() as f64, r.young() as f64);
    let c = k.skin;
    let light = 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
    let red = c[0] > c[1] * 1.12;
    let pale = ((light - 0.12) / 0.4).clamp(0., 1.);
    // Blood reddens pale skin and deepens dark skin; of no red skin (a goblin's) the hue is kept.
    let blood = if red { [c[0] * 0.93, c[1] * (0.60 - 0.08 * pale), c[2] * (0.58 - 0.06 * pale)] } else { [c[0] * 0.95, c[1] * 0.62, c[2] * 0.66] };
    let on = |v: Visage| Field::Visage(Box::new(v));
    let eggs = |e: &[[f64; 7]]| on(Visage::Eggs(e.to_vec()));
    let one = |c: Rgb| Some(Paint::One(c));
    // Each person has moles and blotches of their own.
    let seed = k.seed.wrapping_mul(97).wrapping_add(r.own().wrapping_mul(7919));
    let n = |kind: Kind, size: f64, s: u32| Field::noise(kind, size, seed.wrapping_add(s));
    let drawn = |what: What, much: f64, long: f64, s: u32| on(Visage::Drawn(Drawn { what, much, long, masc: if matches!(what, What::Brow) { growth::brow_of(r) as f64 } else { masc }, seed: seed.wrapping_add(s), cm }));
    let mut put = |l: Layer| coats.push(l);
    let tint = |mask: Field, by: f64| Layer { color: one(blood), mask: Some(mask * by), ..Default::default() };
    let shade = |c: Rgb, mask: Field| Layer { color: one(c), multiply: true, mask: Some(mask), ..Default::default() };

    // ---- the zones of a face: red where blood is near, yellow over bone, blue and brown round the eyes
    // The nose is red at its tip and wings and pales up its bridge: its colour runs out into the cheek, or it would sit there like a cap.
    // A hide is coarser: its nose is a nose of its own, and its pores are holes.
    let hide = crate::rig::human::brute::of(&r.kind).is_some();
    let nose = if hide { [[0., -11.1, -4.0, 1.7, 1.8, 1.5, 0.62], [1.7, -9.9, -4.0, 1.1, 1.5, 1.2, 0.62]] } else { [[0., -11.1, -4.1, 2.3, 2.4, 1.9, 0.34], [1.7, -9.9, -4.1, 1.8, 2.0, 1.7, 0.40]] };
    let warm = eggs(&[nose[0], nose[1], [4.3, -7.9, -3.2, 2.9, 3.0, 2.4, 0.62], [7.4, 0.8, -1.0, 1.9, 3.2, 4.0, 1.0], [0., -9.6, -10.2, 1.9, 1.8, 1.4, 0.35], [0.95, -10., -5.4, 1.2, 1.4, 0.9, 0.35], [2.4, -9.2, -6.2, 3.0, 2.2, 2.6, 0.30], [3.3, -8.8, 0.8, 2.2, 1.6, 0.8, 0.05], [0., -9.6, 1.6, 1.4, 1.6, 1.4, 0.22]]);
    let patchy = n(Kind::Fbm, 0.016, 201) * 0.38 + n(Kind::Fbm, 0.0035, 202) * 0.16 + Field::Num(0.30);
    // On a hide that is no colour of flesh so much blood would be a painted patch.
    let rosy = if hide { 0.20 } else { 1. };
    put(tint(warm.clone() * patchy, (0.35 + 0.75 * k.blush) * rosy));
    let over_bone = eggs(&[[0., -9., 5.2, 6.4, 5., 3.6, 0.8], [0.5, -10.4, -0.9, 1.6, 2.4, 2.4, 0.30], [0., -9.5, -8.6, 2.6, 2., 0.9, 0.5], [3.4, -8.7, 2.1, 2.8, 2., 1.0, 0.4]]);
    put(Layer { color: one(if red { to(c, [0.93, 0.80, 0.60].map(|x: f64| x * (light / 0.35).min(1.)), 0.30) } else { to(c, [1.; 3], 0.08) }), mask: Some(over_bone * 0.45), ..Default::default() });
    put(shade([0.80, 0.70, 0.76], eggs(&[[2.7, -8.8, -1.30, 2.0, 1.4, 0.85, 0.9], [1.6, -8.5, -0.25, 0.8, 1.2, 0.9, 0.9], [4.6, -7.8, -0.9, 1.3, 1.6, 0.8, 0.5]]) * (0.50 + 0.25 * old - 0.25 * young)));
    put(shade([0.88, 0.74, 0.72], on(Visage::Lid).step(3., 0.8) * 0.06));
    // Broken blotches everywhere, small and faint: no face is one colour.
    put(tint(n(Kind::Fbm, 0.011, 203).step(0.45, 0.85) * on(Visage::Lip).step(1., 1.4), 0.09));
    put(shade([0.86, 0.80, 0.74], n(Kind::Fbm, 0.0022, 204).step(0.52, 0.80) * 0.045));
    put(Layer { color: one(to(c, [1.; 3], 0.14)), mask: Some(n(Kind::Fbm, 0.0034, 205).step(0.58, 0.85) * 0.035), ..Default::default() });
    // Under the cheeks little blood is near: jaw, chin's sides and the temples are cooler and greyer, the forehead yellower than they are.
    put(shade(to([0.86, 0.93, 0.90], [1.; 3], 0.35 * pale), eggs(&[[4.6, -6.2, -8.0, 3.6, 4.6, 3.4, 0.9], [0., -9., -11.6, 3.6, 3., 2.0, 0.6], [6.2, -5.0, 2.6, 2.6, 3.4, 3.0, 0.7]]) * (n(Kind::Fbm, 0.014, 219) * 0.5 + Field::Num(0.45)) * 0.75));
    if old > 0. {
        // Fine veins on cheek and nose, and the spots of many summers.
        let veins = Field::Noise(Pattern { octaves: 3, seed: seed.wrapping_add(206), ..Pattern::new(Kind::Ridge, 0.0045) }).step(0.86, 0.97);
        put(Layer { color: one([c[0] * 0.86, c[1] * 0.36, c[2] * 0.36]), mask: Some(warm.clone() * veins * (0.5 * old.min(1.))), ..Default::default() });
        put(shade([0.72, 0.56, 0.44], Field::Noise(Pattern { share: 0.22, seed: seed.wrapping_add(207), ..Pattern::new(Kind::Spots, 0.0075) }).step(0.1, 0.6) * eggs(&[[4.5, -6., 3.5, 4., 6., 5., 1.], [0., -8., 6.5, 6., 6., 4., 1.]]) * (0.55 * old.min(1.))));
    }
    if k.freckles > 0. {
        let sun = eggs(&[[3.4, -8.6, -2.6, 3.8, 3.4, 2.6, 1.], [0., -10.6, -2.6, 2.6, 2.6, 3., 1.], [0., -9., 4.6, 6., 4., 3.6, 0.45], [4., -7., -7., 3., 3., 3., 0.25]]);
        for (size, by, s) in [(0.0022, 0.45, 31), (0.0036, 0.6, 32), (0.0058, 0.4, 33)] {
            put(shade([0.62, 0.42, 0.28], Field::Noise(Pattern { share: (0.55 * k.freckles).min(0.8), seed: k.seed + s, ..Pattern::new(Kind::Spots, size) }).step(0.05, 0.5) * sun.clone().step(0., 0.55) * by));
        }
    }
    put(Layer { height: Some(Field::Num(1.2e-4)), fill: 0., ..shade([0.42, 0.28, 0.22], drawn(What::Moles, 1. - 0.6 * young, 0., 208)) });

    // ---- pores where they are large, a net of fine lines elsewhere; the lines of its age are the skin's own (`crate::hide`)
    let open = eggs(&[[0.6, -10.9, -3.4, 1.9, 2., 2.4, 1.], [2.9, -8.9, -3.2, 2.1, 2., 2.2, 0.9], [0., -9.6, -10.0, 2.2, 1.8, 1.6, 0.6], [0., -9.4, 4., 4.5, 3., 3.2, 0.5]]) * (1. - 0.75 * young);
    let pores = Field::Noise(Pattern { share: if hide { 0.60 } else { 0.48 }, seed: seed.wrapping_add(209), ..Pattern::new(Kind::Spots, 0.00082) }).step(0.05, 0.8);
    let bare = on(Visage::Lip).step(1.05, 1.3);
    put(Layer { height: Some(n(Kind::Cracks, 0.0008, 217).step(0.02, 0.35) * 1.6e-5), fill: 0., mask: Some(bare.clone()), ..Default::default() });
    put(Layer { height: Some(pores.clone() * -1.5e-4), fill: 0., mask: Some(open.clone() * bare), ..Default::default() });
    // No darker as a whole for them: what lies between is as much lighter.
    put(shade([0.66, 0.50, 0.44], open.clone() * pores * if hide { 0.30 + 0.16 * masc } else { 0.17 + 0.10 * masc }));
    if !hide { put(Layer { color: one(to(c, [1.; 3], 0.10)), mask: Some(open * (0.16 + 0.10 * masc)), ..Default::default() }); }

    // ---- where it shines and where it is dull
    let oil = eggs(&[[0., -9.3, 4., 4.2, 3., 3.4, 0.7], [0., -11., -3., 1.7, 2., 3.4, 1.], [3.9, -8.3, -1.9, 2., 2., 1.3, 0.55], [0., -9.6, -10.2, 1.7, 1.8, 1.3, 0.5]]);
    put(Layer { rough: Some(Field::Num((if rosy < 1. { 0.52 } else { 0.34 - 0.07 * (light / 0.35).min(1.) } + 0.25 * (k.rough - 0.5)).clamp(0.1, 1.))), mask: Some(oil * (n(Kind::Fbm, 0.004, 211) * 0.4 + Field::Num(0.6)) * (0.88 + 0.10 * masc - 0.4 * young)), ..Default::default() });
    put(Layer { rough: Some(Field::Num((0.62 + 0.25 * (k.rough - 0.5)).clamp(0.1, 1.))), mask: Some(eggs(&[[5.4, -5.6, -5.4, 3., 4., 3.6, 0.7]]) * 0.8), ..Default::default() });

    // ---- beard, scalp and brows, hair by hair over their own shade
    let hair = |mask: Field, c: Rgb| Layer { color: one(c), rough: Some(Field::Num(0.5)), height: Some(Field::Num(6e-5)), mask: Some(mask), ..Default::default() };
    // A child's brows are thin.
    let thick = growth::brow_of(r) as f64;
    let shaved = if r.age > 16. { ((masc - 0.45) / 0.55).clamp(0., 1.) } else { 0. };
    let blue = [0.66, 0.69, 0.74];
    if shaved > 0. || k.stubble > 0. {
        let dark = 1. - (0.2126 * k.hair[0] + 0.7152 * k.hair[1] + 0.0722 * k.hair[2]).sqrt();
        put(shade(to([1.; 3], blue, 0.4 + 0.8 * dark), on(Visage::Beard) * (0.28 * shaved + 0.80 * k.stubble).min(0.9)));
        put(hair(drawn(What::Stubble, (0.10 * shaved + 1.25 * k.stubble).min(1.), 0.04 + 0.16 * k.stubble, 212) * (0.35 + 0.9 * k.stubble).min(0.95), to(k.hair, c, 0.12)));
    }
    if k.scalp > 0. {
        put(shade(to([1.; 3], k.hair, 0.86), on(Visage::Scalp) * (0.95 * k.scalp)));
        put(hair(drawn(What::Scalp, (0.35 + 0.65 * k.scalp).min(1.), 0.12 + 0.20 * k.scalp, 213) * (0.9 * k.scalp).min(0.9), k.hair));
    }
    let brown = k.brows.unwrap_or(k.hair);
    put(shade(to([1.; 3], brown, 0.60), on(Visage::Brow(thick)) * if k.fine_brows { 0.46 } else { 0.40 } * growth::brow_full(r) as f64));
    if !k.fine_brows { put(hair(drawn(What::Brow, growth::brow_full(r) as f64, 1., 214) * 0.94, brown.map(|x| x * 0.85))) }

    // ---- lips: a soft edge, a pale line over it, creases down them, dark between
    let lips = k.lips.unwrap_or_else(|| if red { [c[0] * (0.80 - 0.08 * masc), c[1] * (0.60 - 0.06 * pale - 0.05 * masc), c[2] * (0.70 - 0.06 * pale - 0.06 * masc)] } else {
        let own = if rosy < 1. { [c[0] * 0.66, c[1] * 0.42, c[2] * 0.52] } else { [c[0] * 0.80, c[1] * 0.58, c[2] * 0.62] };
        // A brute's are bare and thick: the flesh of its mouth goes on out over them.
        if crate::rig::human::brute::of(&r.kind).is_some() { to(own, [0.30, 0.072, 0.060].map(|x: f64| x * (0.45 + 2.2 * light).min(1.)), 0.30) } else { own }
    });
    let lip = || on(Visage::Lip);
    let corners = eggs(&[[2.72, -9.1, -7.08, 0.85, 1.1, 0.7, 1.]]);
    let creases = Field::Noise(Pattern { stretch: [1., 5., 7.], octaves: 3, seed: k.seed + 46, ..Pattern::new(Kind::Fbm, 0.0015) });
    put(Layer { color: one(to(c, [1.; 3], 0.16)), mask: Some(lip().step(1.02, 1.16) * lip().step(1.5, 1.2) * 0.07), ..Default::default() });
    let much = if k.lips.is_some() { 0.92 } else { 0.62 + 0.22 * (1. - masc) };
    put(Layer { color: Some(Paint::Ramp(creases.clone() * 0.8 + n(Kind::Fbm, 0.006, 215) * 0.2, vec![lips.map(|x| x * 0.62), lips, to(lips, [1., 0.85, 0.82], 0.10)])), rough: Some(creases.clone() * -0.12 + Field::Num(0.35)), height: Some(creases.step(0.25, 0.6) * 1.5e-4), mask: Some((lip() + n(Kind::Fbm, 0.0024, 218) * 0.34 + corners.clone() * 0.55).step(1.34, 0.92) * (n(Kind::Fbm, 0.0028, 216) * 0.20 + Field::Num(0.84)) * much), fill: 0.6, ..Default::default() });
    // The dark between them is no red: what light gets in there goes round in flesh and comes out red by itself.
    put(shade([0.26, 0.19, 0.20], lip().step(0.24, 0.0) * 0.80));
    put(shade([0.62, 0.50, 0.48], eggs(&[[2.74, -9.0, -7.09, 0.62, 1.2, 0.36, 1.]]) * 0.75));

    // ---- the nostrils go dark inside
    // Scanned ones are real hollows, dark by themselves, and lie lower.
    let (hole, deep) = if crate::rig::human::scan::scanned(r) { ([0.80, -9.7, -4.25, 0.5, 0.95, 0.5, 1.], [0.34, 0.15, 0.12]) } else { ([0.80, -10.15, -3.95, 0.62, 0.95, 0.78, 1.], [0.10, 0.045, 0.04]) };
    put(shade(deep, eggs(&[hole]).step(0.12, 0.62) * 0.95));

    // ---- the lids: their wet edge, the line the lashes stand in, and the fold
    let lid = || on(Visage::Lid);
    let upper = || lid().step(5.1, 5.);
    let rim = lid().step(0.24, 0.08) + lid().step(10.24, 10.08) * lid().step(5., 5.1);
    put(Layer { color: one(if red { to(to(c, blood, 0.25), [0.40, 0.29, 0.26], 0.5) } else { blood }), rough: Some(Field::Num(0.05)), mask: Some(rim * 0.5), ..Default::default() });
    // Behind the edge the lid's lining is the white of the eye going on, redder toward the nose.
    let corner = eggs(&[[1.75, -7.7, -0.1, 0.75, 1.4, 0.8, 1.]]).step(0., 0.7);
    put(Layer { color: Some(Paint::Ramp(corner, vec![[0.31, 0.24, 0.215], [0.42, 0.215, 0.185]])), rough: Some(Field::Num(0.14)), mask: Some((lid().step(0.10, -0.04) + lid().step(10.10, 9.96) * lid().step(5., 5.1)).step(0., 1.)), ..Default::default() });
    put(shade([0.30, 0.21, 0.19], lid().step(0.22, 0.42) * lid().step(0.95, 0.55) * upper() * (0.78 - 0.25 * masc)));
    // Between that and the lashes the edge is thin skin, redder than the cheek and no paler.
    put(tint(lid().step(0.75, 0.30) * lid().step(0.05, 0.25) + lid().step(10.9, 10.35) * lid().step(5., 5.1), 0.08));
    put(shade([0.46, 0.34, 0.31], lid().step(10.22, 10.38) * lid().step(10.62, 10.42) * lid().step(5., 5.1) * (0.40 - 0.12 * masc)));
    // Light goes round in so thin a fold and comes out red: the lid is browner and cooler to make up for it.
    put(shade([0.74, 0.86, 0.92], lid().step(0.35, 0.75) * lid().step(2.3, 1.2) * upper() * 0.40));
    put(shade([0.56, 0.59, 0.62], lid().step(0.80, 0.98) * lid().step(1.35, 1.04) * upper() * (0.42 * (1. - 0.85 * r.face("eye_fold").clamp(0., 1.) as f64))));
    coats
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Many threads that paint the same face at once all get its strokes, and none waits for itself.
    #[test]
    fn strokes_are_made_while_many_threads_ask_for_them() {
        use rayon::prelude::*;
        let (say, done) = std::sync::mpsc::channel();
        std::thread::spawn(move || {
            let pool = rayon::ThreadPoolBuilder::new().num_threads(4).build().expect("a pool");
            pool.install(|| (0..12).for_each(|seed| {
                let d = Drawn { what: What::Stubble, much: 0.5, long: 0.5, masc: 1., seed: 9000 + seed, cm: 0.01 };
                let all: Vec<usize> = (0..256).into_par_iter().map(|_| d.kept().all.len()).collect();
                assert!(all[0] > 0 && all.iter().all(|n| *n == all[0]));
                say.send(seed).expect("somebody waits");
            }));
        });
        // Each by itself: on a busy machine all of them take minutes, one that waits for itself never comes.
        for seed in 0..12 {
            assert_eq!(done.recv_timeout(std::time::Duration::from_secs(180)).expect("the strokes are made, and not waited for without end"), seed);
        }
    }
}

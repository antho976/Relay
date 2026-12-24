//! `tex.suit(f, ..)`: a close suit of two tones, cut by curves that flow over the body. The curves are places on it, so they
//! lie the same on any body; which side of the nearest of them a place is says its tone, and how far off it is where a rib,
//! a stud or a stitch goes.

use crate::recipe::FigureRecipe;
use crate::star_lines::{other, Look};
use crate::star_tex::MatValue;
use crate::starlib::*;
use crate::tex::field::{Field, Kind, LineIs};
use crate::tex::way::{On, Way};
use crate::tex::{mats, Layer, Mat, Paint, Rgb};
use starlark::environment::GlobalsBuilder;
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::values::tuple::UnpackTuple;
use starlark::values::Value;
use starlark_map::small_map::SmallMap;

type Args<'v> = UnpackTuple<Value<'v>>;
type Kw<'v> = SmallMap<String, Value<'v>>;
/// Bone, how far along it, degrees round it, metres up from there on a body 1.8 m tall, and whether it is a point.
type P = (&'static str, f64, f64, f64, bool);

/// How a patch lies: on both sides of the body each by itself, or once, its left half drawn and the right its mirror image.
enum Patch { Both(&'static [P]), One(&'static [P]) }
use Patch::*;

const fn p(bone: &'static str, along: f64, round: f64, up: f64) -> P { (bone, along, round, up, false) }
const fn t(bone: &'static str, along: f64, round: f64, up: f64) -> P { (bone, along, round, up, true) }

/// The patches there are. Each is closed; its points (`t`) are the thorns.
const PATCHES: &[(&str, &[Patch])] = &[
    ("chest", &[One(&[
        p("neck_01", 0., 0., -0.012), t("spine_05", 0., 62., 0.062), p("spine_05", 0., 50., 0.012), t("spine_04", 0., 86., 0.022), p("spine_04", 0., 50., -0.03),
        t("spine_03", 0., 80., 0.0), p("spine_03", 0., 40., -0.03), p("spine_02", 0., 33., -0.01), t("spine_01", 0., 74., 0.03), p("spine_01", 0., 36., -0.01), p("pelvis", 0., 26., 0.0), t("pelvis", 0., 0., -0.085),
    ])]),
    ("back", &[One(&[
        t("neck_01", 0., 180., 0.03), p("spine_05", 0., 160., 0.03), t("spine_05", 0., 122., 0.04), p("spine_04", 0., 158., -0.01), t("spine_03", 0., 128., 0.), p("spine_02", 0., 166., 0.), p("spine_01", 0., 160., 0.), t("pelvis", 0., 128., 0.03), t("pelvis", 0., 180., -0.05),
    ])]),
    ("shoulders", &[Both(&[t("upperarm_l", -0.1, 20., 0.), p("upperarm_l", 0.12, 40., 0.), t("upperarm_l", 0.62, 84., 0.), p("upperarm_l", 0.2, 124., 0.), t("upperarm_l", -0.1, 150., 0.), p("upperarm_l", -0.12, 90., 0.)])]),
    ("forearms", &[Both(&[
        t("upperarm_l", 0.66, 100., 0.), p("upperarm_l", 0.95, 62., 0.), p("lowerarm_l", 0.14, 26., 0.), t("lowerarm_l", 0.1, -24., 0.), p("lowerarm_l", 0.42, -30., 0.), p("lowerarm_l", 0.78, -48., 0.), t("lowerarm_l", 1.02, -40., 0.),
        p("lowerarm_l", 0.98, 60., 0.), t("lowerarm_l", 1.06, 90., 0.), p("lowerarm_l", 0.98, 130., 0.), t("lowerarm_l", 0.98, 208., 0.), p("lowerarm_l", 0.6, 196., 0.), t("lowerarm_l", 0.2, 196., 0.), p("lowerarm_l", 0.12, 150., 0.), p("upperarm_l", 0.94, 134., 0.),
    ])]),
    ("knees", &[Both(&[
        t("thigh_l", 0.5, 40., 0.), p("thigh_l", 0.78, 50., 0.), p("thigh_l", 0.95, 62., 0.), t("calf_l", 0.04, 104., 0.), p("calf_l", 0.12, 52., 0.), t("calf_l", 0.42, 6., 0.), p("calf_l", 0.12, -44., 0.), t("calf_l", 0.02, -92., 0.), p("thigh_l", 0.95, -52., 0.), p("thigh_l", 0.8, -22., 0.),
    ])]),
    ("shins", &[Both(&[
        t("calf_l", 0.1, 92., 0.), p("calf_l", 0.28, 50., 0.), t("calf_l", 0.24, 0., 0.), p("calf_l", 0.34, -44., 0.), t("calf_l", 0.2, -96., 0.), p("calf_l", 0.5, -100., 0.), p("calf_l", 0.76, -120., 0.), t("calf_l", 1.04, -150., 0.),
        p("calf_l", 1.02, -60., 0.), p("calf_l", 1.02, 0., 0.), p("calf_l", 1.02, 60., 0.), t("calf_l", 1.04, 150., 0.), p("calf_l", 0.76, 124., 0.), p("calf_l", 0.46, 104., 0.),
    ])]),
    ("legs", &[Both(&[
        t("thigh_l", 0.46, 46., 0.), p("thigh_l", 0.76, 50., 0.), p("thigh_l", 0.95, 60., 0.), t("calf_l", 0.04, 108., 0.), p("calf_l", 0.14, 62., 0.), p("calf_l", 0.3, 54., 0.), t("calf_l", 0.36, 112., 0.), p("calf_l", 0.52, 66., 0.), p("calf_l", 0.78, 84., 0.), t("calf_l", 1.04, 140., 0.),
        p("calf_l", 1.03, 60., 0.), p("calf_l", 1.03, 0., 0.), p("calf_l", 1.03, -60., 0.), t("calf_l", 1.04, -140., 0.), p("calf_l", 0.78, -80., 0.), p("calf_l", 0.5, -58., 0.), t("calf_l", 0.3, -112., 0.), p("calf_l", 0.24, -54., 0.), t("calf_l", 0.02, -100., 0.), p("thigh_l", 0.94, -52., 0.), p("thigh_l", 0.78, -22., 0.),
    ])]),
    ("thighs", &[Both(&[t("thigh_l", 0.02, 118., 0.), p("thigh_l", 0.2, 64., 0.), p("thigh_l", 0.4, 60., 0.), t("thigh_l", 0.86, 96., 0.), p("thigh_l", 0.5, 104., 0.), p("thigh_l", 0.26, 112., 0.)])]),
    ("hips", &[Both(&[t("pelvis", 0., 40., 0.075), p("pelvis", 0., 70., 0.05), t("pelvis", 0., 132., 0.08), p("thigh_l", 0.06, 104., 0.), t("thigh_l", 0.3, 82., 0.), p("thigh_l", 0.06, 60., 0.)])]),
];
const SETS: &[(&str, &[&str])] = &[("usual", &["chest", "back", "forearms", "legs"]), ("all", &["chest", "back", "shoulders", "forearms", "hips", "thighs", "legs"])];
const LIKE: &[(&str, f64, f64)] = &[("rubber", 0.42, 0.), ("knit", 0.72, 0.00012), ("leather", 0.5, 0.00016), ("scales", 0.4, 0.0003), ("metal", 0.3, 0.)];

fn names() -> String { PATCHES.iter().map(|x| x.0).collect::<Vec<_>>().join(", ") }

/// A closed line with its inside on its right as one looks at it: for one round a limb, the side the limb ends on.
fn inward(mut l: Vec<Look>) -> Vec<Look> {
    let n = l.len();
    let at = |q: &Look| [0, 1, 2].map(|k| q[k] + q[k + 3] * 0.12);
    let out = |q: &Look| [q[3], q[4], q[5]];
    let cross = |a: [f64; 3], b: [f64; 3]| [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
    let mid = l.iter().fold([0.; 3], |s, q| { let p = at(q); [0, 1, 2].map(|k| s[k] + p[k] / n as f64) });
    let mut turned = [0f64; 3];
    // How much of what is inside of it lies right of it.
    let right: f64 = l.windows(2).map(|w| {
        let (a, b) = (at(&w[0]), at(&w[1]));
        let s = cross([0, 1, 2].map(|k| b[k] - a[k]), out(&w[0]));
        turned = [0, 1, 2].map(|k| turned[k] + s[k]);
        (0..3).map(|k| s[k] * (mid[k] - a[k])).sum::<f64>()
    }).sum();
    // One that looks out all round goes round a limb: arms end outward, legs downward.
    let looks = l.iter().fold([0.; 3], |s, q| { let o = out(q); [0, 1, 2].map(|k| s[k] + o[k] / n as f64) });
    let ring = looks.iter().map(|x| x * x).sum::<f64>().sqrt() < 0.3;
    if if ring { turned[0] * mid[0].signum() - turned[2] } else { right } < 0. { l.reverse() }
    l
}

fn patch(f: &FigureRecipe, name: &str, thorns: f64) -> anyhow::Result<Vec<Vec<Look>>> {
    let Some((_, all)) = PATCHES.iter().find(|x| x.0 == name) else {
        let known: Vec<&str> = PATCHES.iter().map(|x| x.0).chain(SETS.iter().map(|s| s.0)).collect();
        anyhow::bail!("suit() `light_on` has no {name:?}{}: there are {}; or a closed line of your own, f.line([..])", nearest(name, &known).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default(), names())
    };
    let tall = crate::star_plate::size(f);
    let mut out = Vec::new();
    for one in *all {
        let (said, half) = match one { Both(p) => (*p, false), One(p) => (*p, true) };
        // Thorns are drawn in or out along the line between those beside them.
        let n = said.len();
        let place = |i: usize| -> (P, bool) {
            let q = said[i];
            if !q.4 || thorns >= 1. || (half && (i == 0 || i == n - 1)) { return (q, q.4 && thorns > 0.02) }
            let (a, b) = (said[(i + n - 1) % n], said[(i + 1) % n]);
            if a.0 != q.0 || b.0 != q.0 { return (q, thorns > 0.02) }
            let to = |x: f64, y: f64, z: f64| z + ((x + y) / 2. - z) * (1. - thorns);
            ((q.0, to(a.1, b.1, q.1), to(a.2, b.2, q.2), to(a.3, b.3, q.3), true), thorns > 0.02)
        };
        let word = |(q, sharp): (P, bool), side: f64| format!("{}:{}+0,0,{}@{}{}", q.0, q.1, q.3 * tall, q.2 * side, if sharp { "!" } else { "" });
        let mut places: Vec<String> = (0..n).map(|i| word(place(i), 1.)).collect();
        // The middle of the body looks to its left at 90 degrees: the other half is at as many less than none.
        // Behind, 180 and more degrees round: the way from the one half to the other is not by the front.
        if half { let behind = said[0].2 > 90.; places.extend((1..n - 1).rev().map(|i| { let (mut q, sharp) = place(i); if behind { q.2 -= 360. } word((q, sharp), -1.) })) }
        let mut l: Vec<Look> = crate::star_panel::drawn(f, &places, true, "suit()")?.into_iter().map(|x| x.0).collect();
        // Laid out flat, degrees by height, one sees which way round it was drawn: its inside is to be on its right.
        let flat = |i: usize| -> anyhow::Result<[f64; 2]> {
            let q = said[i];
            let arm = q.0.contains("arm");
            Ok([q.2, if arm { -q.1 - if q.0.starts_with("lower") { 1. } else { 0. } } else { crate::star_lines::place(&f.bones, &format!("{}:{}+0,0,{}@0", q.0, q.1, q.3 * tall), 0)?.at[2] }])
        };
        let mut round: Vec<[f64; 2]> = (0..n).map(flat).collect::<anyhow::Result<_>>()?;
        if half { let mid = if said[0].2 > 90. { 360. } else { 0. }; let o: Vec<[f64; 2]> = round.iter().rev().map(|q| [mid - q[0], q[1]]).collect(); round.extend(o) }
        let left: f64 = (0..round.len()).map(|i| { let (a, b) = (round[i], round[(i + 1) % round.len()]); a[0] * b[1] - b[0] * a[1] }).sum();
        if left > 0. { l.reverse() }
        if !half { let mut o = other(&l); o.reverse(); out.push(o) }
        out.push(l);
    }
    Ok(out)
}

/// The lines of the suit: those of its arms by themselves, for an arm hangs nearer to the side than to its own cut.
struct Cut { body: Way, arms: Way, arm: Field }

impl Cut {
    fn of(&self, make: impl Fn(Way) -> Field) -> Field { make(self.arms.clone()) * self.arm.clone() + make(self.body.clone()) * self.arm.clone().turned() }
    fn new(f: &FigureRecipe, body: Vec<Vec<Look>>, arms: Vec<Vec<Look>>) -> anyhow::Result<Cut> {
        let at = |s: &str| -> anyhow::Result<[f64; 3]> { Ok(crate::star_lines::place(&f.bones, s, 0)?.at) };
        let far = |l: Vec<Vec<[f64; 3]>>| Field::Line { points: Way(l.into_iter().map(|l| l.into_iter().map(On::Near).collect()).collect()), is: LineIs::Off };
        let arm = [1., -1.].map(|s| -> anyhow::Result<Vec<[f64; 3]>> { ["upperarm_l:.22", "lowerarm_l", "hand_l"].iter().map(|b| at(b).map(|p| [p[0] * s, p[1], p[2]])).collect() }).into_iter().collect::<anyhow::Result<Vec<_>>>()?;
        let back = ["pelvis", "spine_03", "neck_01"].iter().map(|b| at(b)).collect::<anyhow::Result<Vec<_>>>()?;
        Ok(Cut { body: way(body), arms: way(arms), arm: (far(vec![back]) + far(arm) * -2.4).step(-0.004, 0.004) })
    }
}

fn way(l: Vec<Vec<Look>>) -> Way { Way(l.into_iter().map(|l| l.into_iter().map(|[a, b, c, d, e, f]| On::Out([a, b, c], [d, e, f])).collect()).collect()) }

/// What the suit is made of.
struct Suit {
    light: Rgb,
    dark: Rgb,
    trim: Option<Rgb>,
    rough: [f64; 2],
    weave: [f64; 2],
    metal: bool,
    raise: f64,
    ribs: f64,
    studs: f64,
    fade: f64,
    wear: f64,
    seed: u32,
}

/// How far off nothing.
fn away(f: Field) -> Field { f.curve(&[[-1., 1.], [0., 0.], [1., 1.]]) }

fn layers(s: &Suit, cut: &Cut, soft: Option<Way>) -> Vec<Layer> {
    let side = cut.of(|points| Field::Line { points, is: LineIs::Side });
    let far = cut.of(|points| Field::Line { points, is: LineIs::Off });
    let noise = |k: Kind, size: f64, seed: u32| Field::noise(k, size, s.seed.wrapping_mul(97).wrapping_add(seed));
    let num = Field::Num;
    let shade = |c: Rgb, k: f64| c.map(|x| (x * k).min(1.));
    let mut v = Vec::new();
    // The dark tone, with a slow change of shade and its weave.
    v.push(Layer { color: Some(Paint::Ramp(noise(Kind::Fbm, 0.09, 3), vec![shade(s.dark, 0.86), shade(s.dark, 1.16)])), rough: Some(noise(Kind::Fbm, 0.02, 5) * 0.12 + num(s.rough[1] - 0.06)), metal: Some(num(0.)), ..Default::default() });
    if s.weave[1] > 0. { v.push(Layer { height: Some(noise(Kind::Fbm, 0.0021, 7) * s.weave[1]), ..Default::default() }) }
    // Stretched where the body bends: long shallow drags across.
    v.push(Layer { height: Some(noise(Kind::Fbm, 0.035, 11) * 0.0007), ..Default::default() });
    // Ribs beside the cut, each lying as it does, fewer and lower as they go away from it; here and there, not all along.
    if s.ribs > 0. {
        let every = 0.0085;
        let there = noise(Kind::Fbm, 0.16, 17).step(0.47, 0.56);
        for k in 0..5 {
            let at = -(0.012 + every * k as f64);
            let off = away(side.clone() + num(-at));
            let on = off.clone().step(every * 0.42, every * 0.1) * there.clone();
            v.push(Layer { color: Some(Paint::One(shade(s.dark, 1.5))), rough: Some(num(s.rough[1] * 0.7)), height: Some(num(0.0011 * s.ribs * (1. - k as f64 * 0.13))), mask: Some(on), ..Default::default() });
        }
    }
    // The light tone: a piece of its own thickness laid on, its edge rounded over.
    let inside = side.clone().step(-0.0003, 0.0005) * far.clone().step(0.42, 0.38);
    let light = match &soft { Some(w) => { let off = Field::Line { points: w.clone(), is: LineIs::Side }; inside.clone() * off.step(s.fade * 0.5, -s.fade * 0.5).max(Field::Line { points: w.clone(), is: LineIs::Off }.step(0.3, 0.32)) } None => inside.clone() };
    v.push(Layer { height: Some(side.clone().step(-0.0004, 0.0016) * far.clone().step(0.42, 0.38) * s.raise), ..Default::default() });
    v.push(Layer { color: Some(Paint::Ramp(noise(Kind::Fbm, 0.07, 23), vec![shade(s.light, 0.9), shade(s.light, 1.04)])), rough: Some(noise(Kind::Fbm, 0.03, 29) * 0.1 + num(s.rough[0] - 0.05)), metal: s.metal.then_some(num(1.)), mask: Some(light.clone()), ..Default::default() });
    // Pressed in along its edge, and stitched there.
    v.push(Layer { height: Some(away(side.clone() + num(-0.0062)).step(0.0011, 0.0003) * (-s.raise * 0.55)), ..Default::default() });
    v.push(Layer { color: Some(Paint::One(shade(s.light, 0.62))), mask: Some(away(side.clone() + num(-0.0062)).step(0.0012, 0.0004) * 0.55 * light.clone()), ..Default::default() });
    // The gap round it, dark, and a fine cord in that when it is asked for.
    v.push(Layer { color: Some(Paint::One(shade(s.dark, 0.35))), rough: Some(num(0.85)), height: Some(num(-0.0005)), mask: Some(away(side.clone() + num(0.0011)).step(0.0014, 0.0007) * 0.9), ..Default::default() });
    if let Some(c) = s.trim {
        let off = away(side.clone() + num(0.0016));
        v.push(Layer { color: Some(Paint::One(c)), rough: Some(num(0.24)), metal: Some(num(1.)), height: Some(off.clone().step(0.0013, 0.).pow(0.6) * 0.0009), mask: Some(off.step(0.0014, 0.0009)), ..Default::default() });
    }
    // Small raised studs in rows on the dark, following the cut.
    if s.studs > 0. {
        let there = noise(Kind::Fbm, 0.2, 41).step(0.5, 0.58);
        let size = 0.0042 * s.studs;
        for by in [0.0165, 0.0255] {
            let row = cut.of(|points| Field::Stitch { points, long: size, gap: size * 1.35, wide: size, off: -by });
            let on = if s.ribs > 0. { row * there.clone().turned() } else { row };
            v.push(Layer { color: Some(Paint::One(shade(s.dark, 0.5))), mask: Some(on.clone().step(0., 0.2) * 0.6), ..Default::default() });
            v.push(Layer { color: Some(Paint::One(shade(s.dark, 1.9))), rough: Some(num(0.3)), height: Some(on.clone() * (size * 0.42)), mask: Some(on.step(0.12, 0.45)), ..Default::default() });
        }
    }
    // Rubbed on what stands out, and dirt where it does not.
    if s.wear > 0. {
        v.push(Layer { color: Some(Paint::One([0.32, 0.28, 0.24])), mask: Some(Field::Cavity(0.004).step(0.5, 0.9) * noise(Kind::Fbm, 0.05, 47) * (0.5 * s.wear)), multiply: true, ..Default::default() });
        v.push(Layer { rough: Some(num(0.7)), mask: Some(noise(Kind::Fbm, 0.028, 53).step(0.55, 0.8) * (0.35 * s.wear)), ..Default::default() });
    }
    v
}

#[starlark_module]
pub fn suits(builder: &mut GlobalsBuilder) {
    /// A close suit of two tones for what `f.wear("Suit", ..)` or `cloth.wear` lays on a body: `light` pieces cut by flowing curves with thorns into `dark`, the same on both sides, over arms, body and legs. `light_on=` which: "usual", "all", or names of chest back shoulders forearms hips thighs legs knees shins, and closed lines of your own, f.line([.. , the first again]). `thorns` 0 to 1 how long its points, `ribs` and `studs` 0 to 2 beside the cuts, `fade` metres over which the light goes out at the wrists (0: a hard edge), `edge` metres it stands up, `trim` a cord of metal in the gap, like= rubber knit leather metal, `wear` 0 to 1.
    fn suit<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<MatValue> {
        let b = bind("suit", &["on", "light", "dark", "light_on", "thorns", "ribs", "studs", "fade", "edge", "trim", "like", "wear", "seed"], 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        let f = crate::star_figure::on(b.get("on").expect("required"), eval, |f, _| Ok(f.clone()))?;
        let share = |n: &str, d: f64, most: f64| b.f64(n, d).and_then(|v| if (0. ..=most).contains(&v) { Ok(v) } else { anyhow::bail!("{} is from 0 to {most}, not {v}", b.what(n)) });
        let col = |n: &str, d: &str| -> anyhow::Result<Rgb> { match b.get(n) { Some(v) => crate::star_tex::color(v, heap, &b.what(n)), None => mats::hex(d).ok_or_else(|| anyhow::anyhow!("a colour")) } };
        let thorns = share("thorns", 1., 1.)?;
        let (mut cut, mut arms): (Vec<Vec<Look>>, Vec<Vec<Look>>) = Default::default();
        let said = match b.get("light_on") { None => vec![heap.alloc("usual")], Some(v) if v.unpack_str().is_some() => vec![v], Some(v) => list(v, heap, &b.what("light_on"))? };
        let mut own = Vec::new();
        for v in said {
            match v.unpack_str() {
                Some(s) => for n in SETS.iter().find(|x| x.0 == s).map_or(vec![s], |x| x.1.to_vec()) { let l = patch(&f, n, thorns)?; if matches!(n, "forearms" | "shoulders") { arms.extend(l) } else { cut.extend(l) } },
                None => own.push(v),
            }
        }
        for v in own {
            for l in crate::star_tex::lines(v, heap, &b.what("light_on"))?.0 {
                let l: Vec<Look> = l.into_iter().map(|p| match p { On::Out(a, d) => Ok([a[0], a[1], a[2], d[0], d[1], d[2]]), On::Near(p) => anyhow::bail!("{}: {p:?} says no way out of the body: f.line([\"spine_04@0\", ..]) does", b.what("light_on")) }).collect::<anyhow::Result<_>>()?;
                let gap = l.first().zip(l.last()).map_or(1., |(a, b)| (0..6).map(|k| (a[k] - b[k]).abs()).sum::<f64>());
                if gap > 0.02 { anyhow::bail!("{}: a line of your own is closed: its first place said again at its end", b.what("light_on")) }
                let l = inward(l);
                arms.push(l.clone());
                cut.push(l);
            }
        }
        if cut.is_empty() && arms.is_empty() { anyhow::bail!("{} should name a piece at least: {}", b.what("light_on"), names()) }
        let like = b.string("like", "rubber")?;
        let Some((_, rough, weave)) = LIKE.iter().find(|l| l.0 == like).copied() else { let all: Vec<&str> = LIKE.iter().map(|l| l.0).collect(); anyhow::bail!("{} is one of {}, not {like:?}", b.what("like"), all.join(", ")) };
        let fade = share("fade", 0., 0.3)?;
        // Out over the hand and gone before it: two rings, the light on the body's side of them.
        let soft = (fade > 0.).then(|| -> anyhow::Result<Way> {
            let mut l = Vec::new();
            for bone in ["lowerarm_l", "calf_l"] { let r = inward(crate::star_lines::ring(&crate::star_lines::place(&f.bones, &format!("{bone}:.9@0"), 0)?, 0., 0.)); let mut o = other(&r); o.reverse(); l.push(r); l.push(o); }
            Ok(way(l))
        }).transpose()?;
        let s = Suit {
            light: col("light", "#e4dccb")?, dark: col("dark", "#232327")?, trim: b.get("trim").filter(|v| !v.is_none()).map(|v| crate::star_tex::color(v, heap, &b.what("trim"))).transpose()?,
            rough: [rough, rough + 0.06], weave: [0., weave], metal: like == "metal", raise: share("edge", 0.0012, 0.006)?, ribs: share("ribs", 1., 2.)?, studs: share("studs", 1., 2.)?, fade, wear: share("wear", 0.3, 1.)?, seed: b.uint("seed", 1, 0)?,
        };
        Ok(MatValue(Mat { layers: layers(&s, &Cut::new(&f, cut, arms)?, soft) }))
    }
}

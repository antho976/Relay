//! A beast made whole in one call, by the same means as a person is (`rig/human`): bones, a skin
//! over an anatomy, a head with lids, lips and teeth, weights, and shapes for its face. All of it
//! is made in heights at the withers and brought to size at the end. `kinds.rs` has the kinds,
//! `build.rs` their sliders, `body.rs` and `head.rs` the flesh, `mouth.rs` what is cut open.

pub mod bits;
pub mod body;
pub mod build;
pub mod coat;
pub mod hang;
pub mod head;
pub mod kinds;
pub mod more;
pub mod motion;
pub mod mouth;
pub mod nap;
pub mod strewn;
pub mod tufts;
pub mod wing;

use super::grow::Form;
use super::human::body::Make;
use super::human::field::{Field, Part, Piece, Shape, What};
use super::human::skin::{Room, Skin};
use super::human::{kept, largest, mirror_apart, Group, Human, More};
use build::{place, BeastRecipe, Plan};
use head::{ease, Head};
use kinds::Foot;
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use std::sync::Arc;

pub fn beast(b: &BeastRecipe, more: &[More]) -> Result<Arc<Human>, String> {
    kept(format!("beast {}", serde_json::to_string(&(b, more)).map_err(|e| e.to_string())?), || make(b, more))
}

/// The same, made anew whatever is kept.
pub fn made(b: &BeastRecipe) -> Result<Human, String> {
    make(b, &[])
}

/// The share of the triangles that a long coat's locks have.
const FUR: f32 = 0.45;
/// And how much of them a mane and the hair of a tail may have.
const MANE: f32 = 0.30;

/// Where its skin is cut into parts that are meshed more finely.
struct Cuts {
    neck: V3,
    ahead: V3,
    /// Under this nothing is of the head.
    low: f32,
    /// 0 on two legs.
    fore: f32,
    hind: f32,
}

impl Cuts {
    /// The neck is cut that share of the way along its last bone, and what hangs before it lower than that share of its height is the breast's.
    fn new(p: &Plan, [share, under]: [f32; 2]) -> Cuts {
        let neck = body::neck_line(p);
        let n = neck.len();
        let (a, b) = (neck[n - 2], neck[n - 1]);
        let low = |j: &[f32; 3], k: &[f32; 3]| k[1] + (j[1] - k[1]) * 0.35;
        Cuts { neck: lerp(a, b, share), low: lerp(a, b, share)[2] * under, ahead: unit(sub(b, a)), fore: if p.four() { low(&p.fore[3], &p.fore[4]) } else { 0. }, hind: if p.flat() { p.hind[2][1] + 0.05 } else { low(&p.hind[2], &p.hind[3]) } }
    }

    /// How far a place is toward the head from the cut across the neck.
    fn at_neck(&self, p: V3) -> f32 {
        if p[2] < self.low { return -1. }
        // A head carried bent hangs its chin back under the cut: what is well before the neck is of the head all the same.
        dot(sub(p, self.neck), self.ahead).max(self.neck[1] - 0.17 - p[1])
    }

    /// How far under the cut across a leg, before or behind.
    fn at_foot(&self, p: V3, fore: bool) -> f32 {
        if self.fore <= 0. { return if fore { -1. } else { self.hind - p[2] } }
        if (p[1] < 0.) == fore { if fore { self.fore } else { self.hind }.max(0.) - p[2] } else { -1. }
    }
}

fn make(r: &BeastRecipe, more: &[More]) -> Result<Human, String> {
    let p = r.plan()?;
    let h = Head::new(&p);
    let mut names: Vec<String> = p.bones().into_iter().map(|b| b.0).collect();
    let mut m = Make { pieces: Vec::new(), part: Part::Trunk };
    let claws = body::pieces(&p, &h, &mut m);
    head::skull(&h, &mut m);
    body::coat(&p, &h, &mut m);
    head::pieces(&h, p.kind.horns, p.horns, &mut m);
    let size = 1. / r.height as f32;
    let mut stuff: Vec<(usize, String)> = Vec::new();
    for x in more {
        let bone = names.iter().position(|n| *n == x.bone).unwrap_or_else(|| { names.push(x.bone.clone()); names.len() - 1 });
        let form = match x.bar {
            Some([a, b]) => Form::Bar { a: mul(a, size), b: mul(b, size), ra: x.r[0] * size, rb: x.r[1] * size },
            None => Form::Egg { at: mul(x.at, size), r: mul(x.r, size), turn: x.turn },
        };
        if let Some(mat) = &x.mat { stuff.push((m.pieces.len(), mat.clone())) }
        m.pieces.push(Piece::new(Shape::Lump(form), if x.hollow { What::Take(x.melt * size) } else { What::Join(x.melt * size) }, Part::Own(bone as u16)));
    }
    super::human::twinned(more, "a beast's")?;
    // All it stands on is flat, coat and pads too.
    m.pieces.push(Piece::new(Shape::Lump(Form::Egg { at: [0., 0., -0.5], r: [20., 20., 0.5], turn: [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]] }), What::Take(0.004), Part::Trunk));
    let f = Field::new(m.pieces);
    // ---- each part of the left half in its own grid
    let (cell, hc, nc) = (0.0058f32, 0.0062 * h.long, 0.0026);
    // Without a share its neck is not cut: head and body in one grid, fine enough for the head and slower for it.
    let joined = |share: Option<[f32; 2]>| -> Result<(Cuts, Skin), String> {
        let mut c = Cuts::new(&p, share.unwrap_or([0.35, 0.5]));
        let cell = if share.is_some() { cell } else { (hc * 1.25).clamp(0.0032, 0.0045) };
        let (lo, hi) = f.bounds();
        let std = [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]];
        let room = |lo: V3, hi: V3, cell: f32| Room { at: [-2. * cell, lo[1], lo[2]], axes: std, size: [hi[0] + 2. * cell, hi[1] - lo[1], hi[2] - lo[2]], cell };
        let (hlo, hhi) = f.round(|p| matches!(p, Part::Head | Part::Ear));
        // A large head on short legs hangs lower than most.
        c.low = c.low.min(hlo[2] - 0.03);
        // A tail that hangs past the cut behind its legs is the trunk's, all of it.
        let hangs = f.round(|x| x == Part::Tail).0[2] < c.hind;
        let at_foot = |q: V3, fore: bool| if hangs && !fore && q[2] < c.hind + 0.05 && f.from_part(q, |x| x == Part::Tail) < f.from_part(q, |x| x == Part::Leg) { -1. } else { c.at_foot(q, fore) };
        let foot = |j: &[f32; 3], tip: &[f32; 3], top: f32, back: f32| {
            let at = place(j[0], 0., j[2]);
            let long = (tip[0] - j[0]).max(0.05);
            room([0., at[1] - long * 1.9, -0.01], [at[0] + 0.13, at[1] + back + long * 1.3, top + 4. * nc], nc)
        };
        // The head's, and as much more round the neck as a thick one needs.
        let over = |more: f32| room([0., hlo[1] - 2. * hc, (c.neck[2] - 0.30 - more).min(hlo[2])], [hhi[0].max(0.) + 3. * hc + more, c.neck[1] + 0.30 + more, hhi[2] + 3. * hc + more], hc);
        let crown = |top: &mut Skin| {
            top.keep(&|p| p[0], hc * 0.3);
            top.keep(&|p| c.at_neck(p) - hc * 0.6, hc * 0.25);
            largest(top, h.p(0., 1., 0.));
        };
        let mut rooms = vec![
            room([0., lo[1], if c.fore > 0. { c.fore.min(c.hind) } else { c.hind }.min(p.tail.iter().map(|t| t[1] - 1.5 * t[2]).fold(f32::MAX, f32::min)) - 4. * cell], hi, cell),
            if share.is_some() { over(0.) } else { room([0.; 3], [cell; 3], cell) },
            foot(&p.hind[3], &p.hind[4], c.hind, if p.flat() { p.hind[3][0] - p.hind[2][0] } else if p.four() { 0. } else { 0.10 }),
        ];
        if p.four() { rooms.push(foot(&p.fore[4], &p.fore[5], c.fore, 0.)) }
        let mut skins: Vec<Skin> = rooms.par_iter().map(|r| Skin::of(&f, r)).collect();
        let mut parts = skins.drain(..);
        let mut next = || parts.next().unwrap_or_default();
        let (mut skin, mut top, mut hind, mut fore) = (next(), next(), next(), next());
        rayon::join(|| {
            skin.keep(&|p| p[0], cell * 0.3);
            if share.is_some() { skin.keep(&|p| -c.at_neck(p) - cell * 0.6, cell * 0.25) }
            skin.keep(&|p| -at_foot(p, true).max(at_foot(p, false)) - cell * 0.5, cell * 0.25);
            largest(&mut skin, p.at("spine_02"));
        }, || {
            rayon::join(|| if share.is_some() { crown(&mut top) }, || for (x, is) in [(&mut fore, true), (&mut hind, false)].into_iter().filter(|x| !x.1 || p.four()) {
                x.keep(&|p| p[0], nc * 0.3);
                x.keep(&|p| at_foot(p, is) - nc * 0.6, nc * 0.25);
                let j = if is { p.fore[4] } else { p.hind[3] };
                largest(x, place(j[0], j[1], j[2]));
            });
        });
        if share.is_some() && skin.sew(&top, &|p| c.at_neck(p), cell * 1.5).is_err() {
            top = Skin::of(&f, &over(0.30));
            crown(&mut top);
            skin.sew(&top, &|p| c.at_neck(p), cell * 1.5).map_err(|e| format!("neck: {e}"))?;
        }
        if p.four() { skin.sew(&fore, &|p| at_foot(p, true), cell * 1.5).map_err(|e| format!("foreleg: {e}"))? }
        skin.sew(&hind, &|p| at_foot(p, false), cell * 1.5).map_err(|e| format!("hind leg: {e}"))?;
        // Whole but for the middle, where its other half goes on.
        if let Some((a, _)) = skin.rims().into_iter().find(|(a, b)| skin.at[*a as usize][0].max(skin.at[*b as usize][0]) > cell * 0.1) {
            let q = mul(skin.at[a as usize], 1. / size);
            return Err(format!("its skin has a hole near ({:.2}, {:.2}, {:.2}): two parts run into each other. Bring legs=, neck=, head= or bulk= nearer to the kind's usual", q[0], q[1], q[2]));
        }
        Ok((c, skin))
    };
    // Where a head hangs so that the rim of one part misses the other's, the neck is cut a little further on, and at last not at all.
    let (c, mut skin) = joined(Some([0.35, 0.5])).or_else(|_| joined(Some([0.55, 0.5]))).or_else(|_| joined(None))?;
    // ---- even triangles, as many as were asked for
    let l = h.long;
    let mut spots: Vec<(V3, f32, f32)> = vec![(h.eye(), h.ball() * 1.15, 0.0095 * l), (h.p(0.02, h.of.nose[0], h.of.nose[1]), 0.05 * l, 0.014 * l), (h.p(h.of.nostril[2], h.of.nostril[0], h.of.nostril[1]), if h.of.nostril[3] > 0. { 2.2 * h.of.nostril[3] * l } else { 0. }, if h.of.nostril[3] > 0. { 0.0062 * l } else { 1. }), (h.p(0., 0.45, 0.), 0.45 * l, 0.050 * l)];
    for i in 0..=8 {
        // Along the lips.
        let t = h.corner() + (h.front() - h.corner()) * i as f32 / 8.;
        spots.push((h.p(h.outline(t)[2] * 0.92, t, h.lips_at(t)), 0.035 * l, 0.018 * l));
    }
    for i in 0..=if h.of.ear_size[0] > 0. { 4 } else { -1 } {
        let t = i as f32 / 4.;
        spots.push((add(h.ear_root(), mul(h.ear_axes()[0], h.ear_long() * t)), h.of.ear_size[1] * l * 1.1, 0.0165 * l));
    }
    if p.arms() && !p.four() { let j = p.fore[4]; spots.push((place(j[0], j[1], j[2]), 0.09, 0.0085)) }
    for (j, tip) in [(p.fore[4], p.fore[5]), (p.hind[3], p.hind[4])].into_iter().skip(usize::from(!p.four())) {
        spots.push((place((j[0] + tip[0]) / 2., 0.02, j[2]), if p.four() { 0.05 } else { 0.09 }, match p.foot { Foot::Hoof { .. } => 0.012, Foot::Cloven { .. } => 0.0072, Foot::Paw { toe, .. } => (toe * 0.48).min(0.0088), _ => 0.0088 }));
    }
    for j in p.fore[2..4].iter().chain(&p.hind[1..3]) { spots.push((place(j[0], j[1], j[2]), 0.04, 0.0155)) }
    for t in &p.tail { spots.push((place(t[0], t[1], 0.), t[2], (t[2] * 0.45).clamp(0.004, 0.03))) }
    let sizes = |q: V3| {
        let q = [q[0].abs(), q[1], q[2]];
        let mut s = 0.030f32;
        for (at, r, size) in &spots { s = s.min(size + 0.20 * (len(sub(q, *at)) - r).max(0.)) }
        s.min(0.010 + 0.3 * f.from_part(q, |x| matches!(x, Part::Own(_))).max(0.))
    };
    // Eyes, teeth, claws have their own triangles, whatever the skin is asked for.
    // On a small one no lock is seen for itself.
    let hairy = !r.strands && r.height > 0.25 && p.coat.iter().any(|c| c.2 > 0.011);
    let (few, long) = if r.strands { (0., 0.) } else { tufts::of_mane(&p, r.tris as f32 * MANE) };
    // Horns and wings are as fine as the rest is.
    let fine = (r.tris as f32 / 36_000.).sqrt().clamp(0.45, 1.5);
    let some = |n: f32, least: usize| ((n * fine).round() as usize).max(least);
    let hard = if p.horns > 0. { p.kind.horns.iter().map(|x| 280. * fine * fine * (1. + 0.4 * x.tines.len() as f32) * if x.root[2] < 1e-4 { 1. } else { 2. }).sum::<f32>() + p.kind.crest.map_or(0., |c| c.many as f32 * 60.) } else { 0. } + if p.wing.is_some() { 7300. * fine * fine } else { 0. };
    let want = (r.tris as f32 * if hairy { 1. - FUR } else { 1. } - if matches!(p.foot, Foot::Paw { .. }) { 3800. } else { 2850. } - long - hard).max(0.3 * r.tris as f32).max(3000.) / 2.;
    let by = (skin.count(&sizes) / want).sqrt();
    skin.even(&f, &|p| sizes(p) * by, 9, &Default::default(), false);
    // What was moved to that line left the skin by a hair or more: back onto it, or a row of dents goes round the neck.
    let (_, on) = skin.score(&|p| if p[2] > c.low { c.at_neck(p) } else { f32::NAN }, 0.35 * sizes(c.neck) * by);
    skin.at.par_iter_mut().zip(&on).filter(|x| *x.1).for_each(|(p, _)| { let q = f.onto(*p, 0.0008, 0.02); *p = [if p[0] == 0. { 0. } else { q[0] }, q[1], q[2]] });
    // The horn of a hoof parts from the hair along an edge that falls to its heel.
    let rim = |q: V3| -> f32 {
        let fore = q[1] < 0.;
        let (j, on) = if fore { (Plan::along(&p.fore[1..], 3.62), p.fore[4]) } else { (Plan::along(&p.hind, 3.62), p.hind[3]) };
        let _ = on;
        j[2] - q[2] - 0.32 * (q[1] - j[1])
    };
    let hoofed = matches!(p.foot, Foot::Hoof { .. } | Foot::Cloven { .. });
    if hoofed { skin.score(&|q| if q[2] < 0.12 { rim(q) } else { -0.05 }, 0.003) }
    else { (Vec::new(), Vec::new()) };
    skin.at.iter_mut().for_each(|p| if p[2] < 0.002 { p[2] = p[2].max(0.) });
    let mut marks = mouth::eyes(&mut skin, &h);
    let gums = mouth::open(&mut skin, &h, &mut marks)?;
    // ---- what it hangs on, how it faces, and what moves it
    let up: Vec<V3> = skin.at.par_iter().map(|p| unit(f.slope(*p, 0.0008))).collect();
    let half = skin.tris.len();
    let wet = std::mem::take(&mut marks.wet);
    let twin = skin.mirror();
    let n = marks.lip.len();
    let of = |v: usize| if v < n { v } else { twin[v] as usize };
    let bones = hang::bones(&p, &names);
    let mut hang = hang::hang(&f, &p, &h, &bones, &skin.at);
    let knees = [p.fore[3][1], p.hind[2][1]];
    // On the head only the flesh an ear turns in: from the ear to the skull, and to a neck that begins right behind it, in no step.
    let round_ear = |q: V3| if h.ear_long() > 0. { 0.9 * ease(1.5 - len(sub([q[0].abs(), q[1], q[2]], h.ear_root())) / (0.42 * h.ear_long().min(0.40 * h.long) + 0.02)) } else { 0. };
    hang::even(&mut hang, &skin.tris, &skin.at.iter().map(|q| if c.at_neck(*q) > -0.02 { round_ear(*q) } else { ease((q[2] - knees[usize::from(q[1] > 0.)]) / 0.10 - 0.3) }).collect::<Vec<_>>());
    let id = |n: &str| names.iter().position(|x| x == n).unwrap_or(0) as u16;
    let (skull, jaw) = (id("head"), id("jaw"));
    let part = |j: f32| vec![(skull, 1. - j), (jaw, j)];
    let mut goes: Vec<f32> = skin.at.par_iter().map(|p| { let on = c.at_neck(*p); if on > 0. { h.of_jaw(*p) * ease(on / 0.03) } else { 0. } }).collect();
    for (v, w) in hang.iter_mut().enumerate() {
        let k = of(v);
        if let Some(j) = marks.inside[k] { goes[v] = j; *w = part(j) }
        else if marks.lip[k] != 0 {
            let on = 0.5 * ease((h.of_place(skin.at[v])[1] - h.corner()) / 0.14);
            goes[v] = if marks.lip[k] > 0 { 0.5 + on } else { 0.5 - on };
            *w = part(goes[v]);
        } else if marks.lid[k].is_some() { goes[v] = 0.; *w = part(0.) }
    }
    let mats: Vec<String> = skin.tris.par_iter().enumerate().map(|(t, v)| {
        let q = mul(v.iter().fold([0.; 3], |s, v| add(s, skin.at[*v as usize])), 1. / 3.);
        if wet.get(t % half).copied().unwrap_or(false) { return "Mouth".to_string() }
        let own = stuff.iter().filter_map(|(i, mat)| match &f.pieces[*i].shape { Shape::Lump(x) => Some((x.far(q).abs(), mat)), _ => None }).min_by(|a, b| a.0.total_cmp(&b.0));
        if let Some((d, mat)) = own.filter(|(d, _)| *d < 0.004) {
            if d < f.from_part(q, |x| !matches!(x, Part::Own(_))).abs() { return mat.clone() }
        }
        if hoofed && q[2] < 0.12 && rim(q) > 0. { "Hoof".into() } else if c.at_neck(q) > 0. { "Head".into() } else { "Skin".into() }
    }).collect();
    let moves = |at: &[V3], lid: &(dyn Fn(usize) -> Option<V3> + Sync), jaw: &(dyn Fn(usize) -> f32 + Sync), ears: bool| -> Vec<(String, Vec<V3>)> {
        r.shapes.iter().map(|n| (n.clone(), at.par_iter().enumerate().map(|(v, p)| {
            let ear = if ears { ease((head::up_ear(&h, *p) + 0.08) / 0.38) * ease((0.046 - f.from_part([p[0].abs(), p[1], p[2]], |x| x == Part::Ear)) / 0.040) } else { 0. };
            head::moved(&h, n, *p, lid(v), jaw(v), ear)
        }).collect())).collect()
    };
    // Below the neck nothing of the face moves.
    let on_head: Vec<V3> = skin.at.iter().map(|p| if c.at_neck(*p) > -0.02 { *p } else { [0., 1e3, 0.] }).collect();
    let mut skin_moves = moves(&on_head, &|v| marks.lid[of(v)], &|v| goes[v], true);
    skin_moves.iter_mut().filter(|m| m.0 == "jaw_open").for_each(|m| crate::rig::human::unfold::unfold(&skin.at, &skin.tris, |t| mats[t] != "Mouth", &mut m.1));
    let mirrored = |v: usize, p: V3| if v >= n { [-p[0], p[1], p[2]] } else { p };
    let up: Vec<V3> = (0..skin.at.len()).map(|v| { let k = of(v); if marks.lip[k] != 0 || marks.inside[k].is_some() || marks.lid[k].is_some() { [0.; 3] } else { mirrored(v, up[k]) } }).collect();
    let mut out = Human { parts: vec![Group { at: skin.at, tris: skin.tris, mats, hang, moves: skin_moves, up, still: Vec::new() }], names: names.clone() };
    // ---- what is not skin
    let mut aside = |s: Skin, mat: &str, both: bool, on: &[(u16, f32)], jaw: f32| {
        let mut s = s;
        let k = s.at.len();
        if both { mirror_apart(&mut s); }
        // What hangs on a left bone on this side hangs on the right one on the other.
        let other = |b: u16| names[b as usize].strip_suffix("_l").and_then(|x| names.iter().position(|n| *n == format!("{x}_r"))).map_or(b, |i| i as u16);
        let hang = (0..s.at.len()).map(|v| on.iter().map(|(b, w)| (if v < k { *b } else { other(*b) }, *w)).collect()).collect();
        let moves = r.shapes.iter().map(|n| (n.clone(), s.at.iter().map(|p| if n == "jaw_open" && jaw > 0. { head::moved(&h, n, *p, None, jaw, 0.) } else { [0.; 3] }).collect())).collect();
        out.parts.push(Group { mats: vec![mat.into(); s.tris.len()], hang, moves, up: vec![[0.; 3]; s.at.len()], at: s.at, tris: s.tris, still: Vec::new() });
    };
    aside(eyeball(&h), "Eye", true, &[(skull, 1.)], 0.);
    let (upper, lower, tongue) = mouth::teeth(&h, &gums);
    aside(upper, "Teeth", true, &[(skull, 1.)], 0.);
    aside(lower, "Teeth", true, &[(jaw, 1.)], 1.);
    aside(tongue, "Mouth", false, &[(jaw, 1.)], 1.);
    let whiskers = bits::whiskers(&f, &h, r.seed, some(5., 3));
    if let Some([_, toe, claw]) = p.foot.toes().filter(|_| p.claws > 0.) {
        // What draws its claws in shows no more than their points.
        let toe = toe * (claw / 0.020).clamp(0.35, 1.);
        for (fore, bone) in [(true, if p.four() { "foretoe_l" } else { "middle_01_l" }), (false, "ball_l")] {
            let mut s = Skin::default();
            for x in claws.iter().filter(|x| x.fore == fore) {
                let (way, long) = (unit(x.way), claw * p.claws * x.long + if p.skull.ear_size[0] > 0. { 0.32 * toe } else { 0. });
                // One that digs has claws as thick as a finger.
                let toe = if p.skull.ear_size[0] > 0. { toe.max(0.52 * claw) } else { toe };
                // Up and over, its point just off the floor.
                let fall = -(way[2] + (x.at[2] - 0.004) / long).max(0.05);
                let bend = if fore && !p.four() { [0., 0.45, -0.25] } else { [0., 0., if x.long > 1.2 { fall * 0.62 } else { fall }] };
                bits::join(&mut s, bits::spike(x.at, way, bend, long, [toe * 0.36 * x.thick, toe * 0.52 * x.thick], some(7., 4), some(10., 6)));
            }
            if !s.at.is_empty() { aside(s, "Claw", true, &[(id(bone), 1.)], 0.) }
        }
    }
    // ---- horns, spines, wings
    // Those alike in where they stand together: in pairs or in the middle, on the skull or how much on the jaw.
    let mut horns: Vec<(bool, f32, Skin)> = Vec::new();
    for x in p.kind.horns.iter().filter(|_| p.horns > 0.) {
        let r = [x.thick * l * p.horns.sqrt(); 2];
        let way = unit(h.way(x.way[0], x.way[1], x.way[2]));
        // In the bone the head has for it.
        let at = sub(h.p(x.root[2], x.root[0], x.root[1]), mul(way, 0.3 * r[0]));
        let (middle, chin) = (x.root[2] < 1e-4, (h.of_jaw(at) * 10.).round() / 10.);
        let k = horns.iter().position(|g| g.0 == middle && g.1 == chin).unwrap_or_else(|| { horns.push((middle, chin, Skin::default())); horns.len() - 1 });
        let s = bits::spike(at, way, h.way(x.bend[0], x.bend[1], x.bend[2]), x.long * l * p.horns, r, some(12., 5), some(10., 6));
        bits::join(&mut horns[k].2, s);
        let whole = x.long * l * p.horns;
        for (t, to, long) in x.tines {
            // From inside the beam, so thick as it is there.
            let bend = h.way(x.bend[0], x.bend[1], x.bend[2]);
            let on = add(at, add(mul(way, whole * t), mul(bend, whole * t * t)));
            let thick = r[0] * (1. - t.powf(1.6)).max(0.3) * 0.72;
            let to = unit(h.way(to[0], to[1], to[2]));
            bits::join(&mut horns[k].2, bits::spike(on, to, h.way(0., 0.05, 0.35), whole * long, [thick; 2], some(6., 3), some(8., 5)));
        }
    }
    for (middle, chin, s) in horns { aside(s, "Horn", !middle, &[(skull, 1. - chin), (jaw, chin)], chin) }
    // ---- hair long enough to have a shape
    let hide = coat::Hide::new(r)?;
    let all = Skin { at: out.parts[0].at.clone(), tris: out.parts[0].tris.clone() };
    let locks = |of: &dyn Fn() -> Option<tufts::Locks>| if r.strands { None } else { of() };
    for (locks, mat) in [(locks(&|| if hairy { tufts::fur(&f, &h, &hide, &p, &bones, &all, r.tris as f32 * FUR, r.seed) } else { None }), "Fur"), (locks(&|| tufts::mane(&f, &h, &p, &bones, few, r.seed)), "Hair")] {
        if let Some(l) = locks {
            // On the face it goes with the skin under it.
            let on: Vec<V3> = l.skin.at.iter().map(|p| if c.at_neck(*p) > -0.02 { *p } else { [0., 1e3, 0.] }).collect();
            let jaw = |v: usize| { let on = c.at_neck(l.skin.at[v]); if on > 0. { h.of_jaw(l.skin.at[v]) * ease(on / 0.03) } else { 0. } };
            let moves = moves(&on, &|_| None, &jaw, true);
            out.parts.push(Group { mats: vec![mat.into(); l.skin.tris.len()], hang: l.hang, moves, up: l.up, at: l.skin.at, tris: l.skin.tris, still: Vec::new() });
        }
    }
    // Each whisker goes with the lip it stands in.
    if !whiskers.0.at.is_empty() {
        let (mut s, roots) = whiskers;
        mirror_apart(&mut s);
        let root: Vec<V3> = roots.iter().copied().chain(roots.iter().map(|q| [-q[0], q[1], q[2]])).collect();
        let moves = r.shapes.iter().map(|n| (n.clone(), root.par_iter().map(|q| head::moved(&h, n, *q, None, h.of_jaw(*q), 0.)).collect())).collect();
        out.parts.push(Group { mats: vec!["Whisker".into(); s.tris.len()], hang: root.iter().map(|q| part(h.of_jaw(*q))).collect(), moves, up: vec![[0.; 3]; s.at.len()], at: s.at, tris: s.tris, still: Vec::new() });
    }
    // What hangs as the skin beside it does, or on bones by name.
    let mut hung = |s: Skin, mat: &str, both: bool, hang: Vec<Vec<(u16, f32)>>| {
        let mut s = s;
        let mut hang = hang;
        if both {
            mirror_apart(&mut s);
            let other: Vec<u16> = (0..names.len()).map(|b| names[b].strip_suffix("_l").and_then(|x| names.iter().position(|n| *n == format!("{x}_r"))).unwrap_or(b) as u16).collect();
            hang.extend(hang.clone().into_iter().map(|w| w.into_iter().map(|(b, x)| (other[b as usize], x)).collect()));
        }
        let moves = r.shapes.iter().map(|n| (n.clone(), vec![[0.; 3]; s.at.len()])).collect();
        out.parts.push(Group { mats: vec![mat.into(); s.tris.len()], hang, moves, up: vec![[0.; 3]; s.at.len()], at: s.at, tris: s.tris, still: Vec::new() });
    };
    if let Some(c) = p.kind.crest.filter(|_| p.horns > 0.) {
        let on = body::top_line(&p);
        let far: Vec<f32> = on.iter().scan((0f32, on[0].0), |s, x| { s.0 += len(sub(x.0, s.1)); s.1 = x.0; Some(s.0) }).collect();
        let whole = far[far.len() - 1];
        let mut s = Skin::default();
        let mut hang: Vec<Vec<(u16, f32)>> = Vec::new();
        for i in 0..c.many {
            let t = i as f32 / (c.many - 1) as f32;
            let x = (c.from + (c.to - c.from) * t) * whole;
            let k = far.windows(2).position(|w| x <= w[1]).unwrap_or(far.len() - 2);
            let e = ((x - far[k]) / (far[k + 1] - far[k]).max(1e-6)).clamp(0., 1.);
            let (at, over) = (lerp(on[k].0, on[k + 1].0, e), unit(lerp(on[k].1, on[k + 1].1, e)));
            // Out to the skin.
            let mut z = 0f32;
            while z < 0.6 && f.at(add(at, mul(over, z))) < 0. { z += 0.004 }
            let root = add(at, mul(over, z - 0.012));
            let back = unit(cross([1., 0., 0.], over));
            let back = if back[1] < 0. && over[2] > 0.3 { mul(back, -1.) } else { back };
            // Highest over the neck and the withers, small at both ends.
            let high = c.high * p.horns * (0.30 + 0.70 * (t * std::f32::consts::PI).sin().max(0.).powf(0.7)) * if i % 2 == 0 { 1. } else { 0.72 };
            let one = bits::spike(root, unit(add(over, mul(back, 0.55))), mul(back, 0.45), high + 0.012, [high * 0.13 + 0.003, high * 0.36 + 0.006], 4, 6);
            // Each goes whole with the skin at its root.
            let w = hang::hang(&f, &p, &h, &bones, &[root]).remove(0);
            hang.extend(vec![w; one.at.len()]);
            bits::join(&mut s, one);
        }
        hung(s, "Horn", false, hang);
    }
    if let Some(w) = &p.wing {
        let by_name = |of: Vec<Vec<(String, f32)>>| -> Vec<Vec<(u16, f32)>> { of.into_iter().map(|w| { let mut all: Vec<(u16, f32)> = Vec::new(); for (n, x) in w.into_iter().filter(|x| x.1 > 1e-3) { let b = id(&n); match all.iter_mut().find(|y| y.0 == b) { Some(y) => y.1 += x, None => all.push((b, x)) } } all }).collect() };
        // A little inside the flank, so that no gap opens as it breathes.
        let on = w.side(&|q| { let s = f.onto(q, 0.002, 0.08); sub(s, mul(unit(f.slope(s, 0.002)), 0.010)) });
        let held = hang::hang(&f, &p, &h, &bones, &on);
        let side: Vec<(V3, Vec<(String, f32)>)> = on.iter().zip(held).map(|(p, w)| (*p, w.into_iter().map(|(b, x)| (names[b as usize].clone(), x)).collect())).collect();
        let fingers = w.fingers(fine);
        hung(fingers.skin, "Skin", true, by_name(fingers.hang));
        let sheet = w.sheet(&side, fine);
        hung(sheet.skin, "Membrane", true, by_name(sheet.hang));
        let (at, way, bend) = w.claw();
        let s = bits::spike(at, way, bend, 0.085 * r.wings as f32, [0.014, 0.020], 5, 8);
        let hang = vec![vec![(id("wing_02_l"), 1.)]; s.at.len()];
        hung(s, "Claw", true, hang);
    }
    // ---- to its size
    let k = r.height as f32;
    for g in &mut out.parts {
        g.at.par_iter_mut().for_each(|p| *p = mul(*p, k));
        for (_, m) in &mut g.moves { m.par_iter_mut().for_each(|p| *p = mul(*p, k)) }
    }
    Ok(out)
}

/// The left eye's ball, turned to where it looks.
fn eyeball(h: &Head) -> Skin {
    let mut s = super::human::head::ball([0.; 3], h.ball());
    let [side, over, look] = h.eye_axes();
    let at = h.eye();
    debug_assert!(dot(cross(look, side), over) > 0.);
    s.at.iter_mut().for_each(|p| *p = add(at, add(mul(side, p[0]), add(mul(look, -p[1]), mul(over, p[2])))));
    s
}

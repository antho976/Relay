//! What `art_review` looks for in one thing, beside what `check` already says: what a player would
//! see and no number of the recipe shows. Each finding is measured where it can be seen: from
//! fourteen sides, in the poses of the clips, at the size the thing has in the game.

use super::body::{sprinkle, Body, Kind, Stand};
use super::cut::far;
use super::measure::{box_of, cm, mm, near, swept};
use super::see::{self, eye, Cam, Light, Photo, Seen, NONE};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::Mesh;
use serde_json::{json, Value};
use std::collections::BTreeMap;

/// Something wrong with it.
#[derive(Debug, Clone)]
pub struct Found {
    pub check: String,
    /// How much a player sees of it: 100 and over ruins it.
    pub worth: f32,
    /// It keeps the thing from being done.
    pub stops: bool,
    pub part: String,
    pub text: String,
    pub fix: String,
    /// Where to look, and when.
    pub at: Option<V3>,
    pub near: f32,
    pub time: Option<(String, f32)>,
    /// The side it is seen best from.
    pub way: Option<(f32, f32)>,
}

impl Found {
    fn new(check: &str, worth: f32, part: impl Into<String>, text: impl Into<String>, fix: impl Into<String>) -> Found {
        Found { check: check.into(), worth, stops: false, part: part.into(), text: text.into(), fix: fix.into(), at: None, near: 0., time: None, way: None }
    }

    fn seen(mut self, r: &Round, s: &Stand, tris: &[(u32, u32)]) -> Found {
        let (at, near) = middle(s, tris);
        let of: std::collections::HashSet<u32> = tris.iter().map(|t| t.0).collect();
        self.way = (0..ABOVE).map(|i| (r.views[i].1.tri.iter().filter(|t| of.contains(t)).count(), i)).max_by_key(|x| (x.0, ABOVE - x.1)).filter(|x| x.0 > 0).map(|x| SIDES[x.1]);
        (self.at, self.near) = (Some(at), near);
        self
    }

    fn at(mut self, p: V3, near: f32) -> Found {
        (self.at, self.near) = (Some(p), near);
        self
    }
}

/// The sides it is looked at from: all round, from above and from below.
const SIDES: [(f32, f32); 14] = [(0., 4.), (45., 12.), (90., 4.), (135., 12.), (180., 4.), (-135., 12.), (-90., 4.), (-45., 12.), (20., 50.), (140., 50.), (-100., 50.), (30., -35.), (150., -35.), (-90., -35.)];

/// Of them those a player has: what lies on the ground is not looked at from under it.
const ABOVE: usize = 11;

/// It from all sides, as which triangle is at each pixel.
pub struct Round {
    views: Vec<(Cam, Seen)>,
    /// Pixels each triangle was seen by, from above the ground; and whether it was from anywhere.
    pub px: Vec<u32>,
    any: Vec<bool>,
    pub all: u32,
}

const PX: usize = 300;

impl Round {
    pub fn of(s: &Stand) -> Round {
        let views: Vec<(Cam, Seen)> = SIDES.par_iter().map(|(turn, tilt)| {
            let c = eye(s, *turn, *tilt, [PX, PX], 0.94);
            let g = see::seen(s, &c, [PX, PX], None, None);
            (c, g)
        }).collect();
        let mut px = vec![0u32; s.mesh.faces()];
        views[..ABOVE].iter().flat_map(|v| &v.1.tri).filter(|t| **t != NONE).for_each(|t| px[*t as usize] += 1);
        let mut any: Vec<bool> = px.iter().map(|p| *p > 0).collect();
        views[ABOVE..].iter().flat_map(|v| &v.1.tri).filter(|t| **t != NONE).for_each(|t| any[*t as usize] = true);
        let all = px.iter().sum();
        Round { views, px, any, all }
    }

    /// What is behind glass, or cloth one sees through, is seen: a flame in its lantern.
    fn through(&mut self, b: &Body, s: &Stand) {
        let (mats, slot) = (b.materials(), s.mesh.u32s("mat").unwrap_or(&[]));
        let clear: Vec<bool> = mats.iter().map(|m| m.glass > 0. || m.alpha < 0.99 || m.holes != crate::render::material::Holes::None).collect();
        let solid = |t: u32| !slot.get(t as usize).is_some_and(|m| clear.get(*m as usize) == Some(&true));
        if !clear.contains(&true) { return }
        let more: Vec<Seen> = self.views.par_iter().map(|(c, _)| see::seen(s, c, [PX, PX], Some(&solid), None)).collect();
        more.iter().flat_map(|v| &v.tri).filter(|t| **t != NONE).for_each(|t| self.any[*t as usize] = true);
    }

    fn share(&self, b: &Body, part: usize) -> f32 {
        b.parts[part].tris.iter().map(|t| self.px[*t as usize]).sum::<u32>() as f32 / self.all.max(1) as f32
    }
}

/// All that is found of one body; `lods` its sparser versions, the nearest first.
pub fn look(b: &Body, lods: &[Mesh], platform: Option<&Platform>) -> Result<(Vec<Found>, Value), String> {
    let st = b.stand(None)?;
    let mut round = Round::of(&st);
    round.through(b, &st);
    let jobs: Vec<Box<dyn Fn() -> Vec<Found> + Sync + Send + '_>> = vec![
        Box::new(|| behind(b, &st, &round)),
        Box::new(|| fights(b, &st, &round)),
        Box::new(|| broken(b, &st, &round)),
        Box::new(|| texels(b, &st, &round)),
        Box::new(|| flat(b, &st, &round)),
        Box::new(|| hidden(b, &st, &round)),
        Box::new(|| buried(b, &st, &round)),
        Box::new(|| sized(b, &st)),
        Box::new(|| sparser(b, &st, lods)),
        Box::new(|| moving(b, &st, &round)),
        Box::new(|| told_apart(b, &st, &round)),
        Box::new(|| mirrored(b, &st, &round)),
    ];
    let mut out: Vec<Found> = jobs.par_iter().map(|j| j()).collect::<Vec<_>>().into_iter().flatten().collect();
    let cost = Cost::of(b);
    if let Some(p) = platform { out.extend(p.over(b, &cost)) }
    Ok((out, cost.said()))
}

/// The middle of what is seen of some triangles: where the most of them are, and how far round it they go.
fn middle(s: &Stand, tris: &[(u32, u32)]) -> (V3, f32) {
    let mid = |t: u32| { let [a, b, c] = s.tri(t as usize); mul(add(add(a, b), c), 1. / 3.) };
    let n: u32 = tris.iter().map(|t| t.1).sum::<u32>().max(1);
    let m = tris.iter().fold([0.; 3], |a, (t, w)| add(a, mul(mid(*t), *w as f32 / n as f32)));
    // On the thing itself: the mean of a ring is in its hole.
    let on = tris.iter().map(|(t, _)| mid(*t)).min_by(|a, b| len(sub(*a, m)).total_cmp(&len(sub(*b, m)))).unwrap_or(m);
    let mut d: Vec<f32> = tris.iter().map(|(t, _)| len(sub(mid(*t), on))).collect();
    d.sort_by(f32::total_cmp);
    (on, d.get(d.len() * 3 / 4).copied().unwrap_or(0.))
}

/// Holes: the back of a surface is seen, which a game does not draw.
fn behind(b: &Body, s: &Stand, r: &Round) -> Vec<Found> {
    let mut back: BTreeMap<usize, BTreeMap<u32, u32>> = BTreeMap::new();
    for (c, g) in &r.views[..ABOVE] {
        for (i, t) in g.tri.iter().enumerate().filter(|t| *t.1 != NONE) {
            let [p, q, w] = s.tri(*t as usize);
            let n = cross(sub(q, p), sub(w, p));
            let d = c.ray(((i % g.w) as f32 + 0.5) / g.w as f32, ((i / g.w) as f32 + 0.5) / g.h as f32).1;
            if dot(n, d) > 0.02 * len(n) { *back.entry(b.part[*t as usize] as usize).or_default().entry(*t).or_default() += 1 }
        }
    }
    // What one sees through is drawn from both sides, and hair is as a rule.
    let mats = b.materials();
    let slot = s.mesh.u32s("mat").unwrap_or(&[]);
    let two = |p: usize| b.parts[p].mat.to_lowercase().contains("hair") || b.parts[p].tris.first().and_then(|t| mats.get(slot.get(*t as usize).copied().unwrap_or(0) as usize)).is_some_and(|m| m.glass > 0. || m.alpha < 0.99 || m.holes != crate::render::material::Holes::None);
    back.into_iter().filter(|(p, _)| !two(*p)).filter_map(|(p, tris)| {
        let n: u32 = tris.values().sum();
        let share = n as f32 / r.all.max(1) as f32;
        // Between two pixels at an outline a sliver of a far side is seen: that is no hole.
        let own = n as f32 / b.parts[p].tris.iter().map(|t| r.px[*t as usize]).sum::<u32>().max(1) as f32;
        if share < 0.002 || n < 200 || own < 0.02 { return None }
        let all: Vec<(u32, u32)> = tris.into_iter().collect();
        let name = &b.parts[p].name;
        let whole = own > 0.6;
        Some(Found { stops: true, ..Found::new("back_faces", 60. + share * 800., name, if whole { format!("{name} is inside out: a game shows its inside and not its outside") } else { format!("the inside of {name} is seen ({}% of what shows of it): a game draws nothing there", (own * 100.).round()) }, if whole { "turn its faces: the loops of a loft in the other order, no negative scale; or a two-sided material in the engine" } else { "close it: .thicken(.004), or a cap; a two-sided material costs more and lights wrongly" }) }.seen(r, s, &all))
    }).collect()
}

/// Two parts with a face in the same place: they flicker through each other as the camera moves.
fn fights(b: &Body, s: &Stand, r: &Round) -> Vec<Found> {
    if b.parts.len() < 2 { return Vec::new() }
    let shown: Vec<u32> = (0..s.mesh.faces() as u32).filter(|t| r.px[*t as usize] > 0).collect();
    let tris = s.tris(&shown);
    let area: f32 = tris.iter().map(|t| len(cross(sub(t[1], t[0]), sub(t[2], t[0]))) / 2.).sum();
    let points = sprinkle(&tris, 24_000);
    if points.is_empty() { return Vec::new() }
    let each = area / points.len() as f32;
    // Every part by itself, so that a point does not meet its own.
    let trees: Vec<Option<Bvh>> = b.parts.par_iter().map(|p| (!p.tris.is_empty()).then(|| Bvh::new(s.tris(&p.tris)))).collect();
    let boxes: Vec<(V3, V3)> = b.parts.iter().map(|p| box_of(s, &p.tris)).collect();
    let size = b.size().max(1e-3);
    let thin = (size * 1.5e-5).clamp(2e-5, 1e-3);
    let hits: Vec<(usize, usize, V3, u32)> = points.par_iter().with_min_len(128).filter_map(|(p, n, i)| {
        let t = shown[*i as usize];
        let own = b.part[t as usize] as usize;
        for (o, tree) in trees.iter().enumerate() {
            let Some(tree) = tree.as_ref().filter(|_| o != own && b.parts[o].mat != b.parts[own].mat) else { continue };
            if (0..3).any(|k| p[k] < boxes[o].0[k] - thin || p[k] > boxes[o].1[k] + thin) { continue }
            let Some((_, _, u)) = tree.nearest(*p, thin) else { continue };
            let [a, c, d] = tree.triangles()[u as usize];
            if dot(unit(cross(sub(c, a), sub(d, a))), *n) > 0.9999 { return Some((own.min(o), own.max(o), *p, t)) }
        }
        None
    }).collect();
    let mut by: BTreeMap<(usize, usize), Vec<(V3, u32)>> = BTreeMap::new();
    hits.into_iter().for_each(|(x, y, p, t)| by.entry((x, y)).or_default().push((p, t)));
    by.into_iter().filter_map(|((x, y), at)| {
        // Each place was met from both parts, if both show.
        let cm2 = at.len() as f32 * each * 1e4 / 2.;
        if at.len() < 6 || cm2 < (size * size * 1e4 * 0.0004).max(0.05) { return None }
        let few: Vec<(u32, u32)> = at.iter().map(|a| (a.1, 1)).collect();
        let (m, n) = (&b.parts[x].name, &b.parts[y].name);
        Some(Found { stops: true, ..Found::new("z_fight", 45. + (cm2 / (size * size * 1e4) * 900.).min(50.), n, format!("{m} and {n} have {} cm2 of face in the same place: they flicker", near(cm2, 10.)), format!("move or grow {n} by 1 mm there, or cut {m} away under it")) }.seen(r, s, &few))
    }).collect()
}

/// Faces lit as if they faced another way: dark smears and dents that are not there.
fn broken(b: &Body, s: &Stand, r: &Round) -> Vec<Found> {
    let Some(n) = s.mesh.v3s("normal") else { return Vec::new() };
    let mut bad: BTreeMap<usize, Vec<(u32, u32)>> = BTreeMap::new();
    for (t, px) in r.px.iter().enumerate().filter(|x| *x.1 > 2) {
        let [p, q, w] = s.tri(t);
        let f = unit(cross(sub(q, p), sub(w, p)));
        let mean = unit((0..3).fold([0.; 3], |a, k| add(a, n[t * 3 + k])));
        // One corner that is off is a rounding; the whole face being off is a smear.
        if dot(f, mean) < 0.72 && (0..3).any(|k| dot(f, n[t * 3 + k]) < 0.4) { bad.entry(b.part[t] as usize).or_default().push((t as u32, *px)) }
    }
    bad.into_iter().filter_map(|(p, tris)| {
        let px: u32 = tris.iter().map(|t| t.1).sum();
        let own = px as f32 / b.parts[p].tris.iter().map(|t| r.px[*t as usize]).sum::<u32>().max(1) as f32;
        let share = px as f32 / r.all.max(1) as f32;
        if share < 0.006 || own < 0.03 || b.parts[p].mat.to_lowercase().contains("hair") { return None }
        let name = &b.parts[p].name;
        Some(Found::new("shading", 12. + share * 400., name, format!("{}% of {name} is lit as if it faced another way: smears where long thin triangles meet a curve", (own * 100.).round()), "a small bevel on its edges (bev=), done(sharp=35), or more even triangles: .remesh() before done()").seen(r, s, &tris))
    }).collect()
}

/// Its pictures, and where on them each corner is.
fn uvs<'a>(b: &Body, s: &'a Stand) -> Option<(&'a [[f32; 2]], f32)> {
    if !b.painted() { return None }
    let size = b.materials().iter().filter_map(|m| m.color_map.as_ref()).map(|l| l.size().0).max()? as f32;
    s.mesh.v2s("uv").map(|u| (u, size))
}

/// Pixels a metre a triangle has.
fn per_metre(s: &Stand, uv: &[[f32; 2]], size: f32, t: usize) -> Option<f32> {
    let [a, b, c] = s.tri(t);
    let area = len(cross(sub(b, a), sub(c, a)));
    let u: [[f32; 2]; 3] = std::array::from_fn(|k| uv[t * 3 + k]);
    let on = ((u[1][0] - u[0][0]) * (u[2][1] - u[0][1]) - (u[2][0] - u[0][0]) * (u[1][1] - u[0][1])).abs();
    (area > 1e-12 && on > 0.).then(|| (on / area).sqrt() * size)
}

fn median(mut v: Vec<(f32, u32)>) -> Option<f32> {
    v.sort_by(|a, b| a.0.total_cmp(&b.0));
    let all: u64 = v.iter().map(|x| x.1 as u64).sum();
    let mut run = 0u64;
    v.iter().find(|x| { run += x.1 as u64; run * 2 >= all.max(1) }).map(|x| x.0)
}

/// One part blurred beside the others.
fn texels(b: &Body, s: &Stand, r: &Round) -> Vec<Found> {
    let Some((uv, size)) = uvs(b, s) else { return Vec::new() };
    let of = |tris: &mut dyn Iterator<Item = usize>| median(tris.filter(|t| r.px[*t] > 0).filter_map(|t| per_metre(s, uv, size, t).map(|d| (d, r.px[t]))).collect());
    let Some(all) = of(&mut (0..s.mesh.faces())) else { return Vec::new() };
    (0..b.parts.len()).filter_map(|p| {
        let share = r.share(b, p);
        let own = of(&mut b.parts[p].tris.iter().map(|t| *t as usize))?;
        if share < 0.02 || own > all / 2.6 { return None }
        let shown: Vec<(u32, u32)> = b.parts[p].tris.iter().filter(|t| r.px[**t as usize] > 0).map(|t| (*t, r.px[*t as usize])).collect();
        let name = &b.parts[p].name;
        Some(Found::new("texel_uneven", 8. + share * 60. * (all / own).ln(), name, format!("{name} has {} pixels a metre where the rest has {}: it is blurred beside it", own.round(), all.round()), "give it more of the picture (texture(.., size=2048), or its own asset), or smaller surfaces that nobody sees").seen(r, s, &shown))
    }).collect()
}

/// What the light and the paint make of it: all alike, or nothing painted at all.
fn flat(b: &Body, s: &Stand, r: &Round) -> Vec<Found> {
    let Some((uv, _)) = uvs(b, s) else { return Vec::new() };
    let mats = b.materials();
    let slot = s.mesh.u32s("mat").unwrap_or(&[]);
    let mut by: BTreeMap<&str, (f32, f32, f32, f32, f32, u32)> = BTreeMap::new();
    for (t, px) in r.px.iter().enumerate().filter(|x| *x.1 > 0) {
        let Some(m) = mats.get(slot.get(t).copied().unwrap_or(0) as usize) else { continue };
        let at = std::array::from_fn(|k| (uv[t * 3][k] + uv[t * 3 + 1][k] + uv[t * 3 + 2][k]) / 3.);
        let l = m.read(at, [1.; 3], m.ior, 0.02, f32::MAX);
        let rough = l.surface.alpha.sqrt();
        let light = l.surface.color.iter().sum::<f32>() / 3.;
        let w = *px as f32;
        let e = by.entry(b.parts[b.part[t] as usize].mat.as_str()).or_default();
        *e = (e.0 + rough * w, e.1 + rough * rough * w, e.2 + light * w, e.3 + light * light * w, e.4 + w, e.5 + px);
    }
    let stuff: Vec<(&str, f32, f32, f32, f32)> = by.into_iter().filter(|(_, e)| e.5 as f32 > r.all as f32 * 0.03).map(|(n, e)| { let (a, c) = (e.0 / e.4, e.2 / e.4); (n, a, (e.1 / e.4 - a * a).max(0.).sqrt(), c, (e.3 / e.4 - c * c).max(0.).sqrt()) }).collect();
    let mut out = Vec::new();
    let (lo, hi) = stuff.iter().fold((1f32, 0f32), |x, s| (x.0.min(s.1), x.1.max(s.1)));
    if stuff.len() >= 3 && hi - lo < 0.07 {
        out.push(Found::new("one_shine", 22., "", format!("all {} materials are about as rough ({:.2} to {:.2}): they catch the light alike, like one plastic", stuff.len(), lo, hi), "give each its own: metal rough=.3, leather .55, cloth .85"));
    }
    for (n, _, dr, c, dc) in &stuff {
        if *dr < 0.004 && *dc < 0.006 * c.max(0.05) {
            out.push(Found::new("flat_paint", 14., *n, format!("{n} is one flat colour and shine all over"), format!("tex.like(\"...\") for {n}, or wear=, dirt= and a noise in its colour")));
        }
    }
    out
}

/// Parts nobody can see.
fn hidden(b: &Body, s: &Stand, r: &Round) -> Vec<Found> {
    let all = s.mesh.faces().max(1);
    let mut lost: Vec<(usize, usize)> = (0..b.parts.len()).filter(|p| b.parts[*p].kind != Kind::Own && b.parts[*p].tris.iter().all(|t| !r.any[*t as usize])).map(|p| (b.parts[p].tris.len(), p)).filter(|x| x.0 > 0).collect();
    lost.sort_by(|a, b| b.cmp(a));
    let n: usize = lost.iter().map(|x| x.0).sum();
    if n < 300 || n * 20 < all { return Vec::new() }
    let names: Vec<&str> = lost.iter().take(3).map(|x| b.parts[x.1].name.as_str()).collect();
    vec![Found::new("never_seen", 6. + 20. * n as f32 / all as f32, names[0], format!("{} cannot be seen from any side: {n} triangles of {all}", names.join(", ")), "leave out what is inside, unless it opens; or make it larger if it was meant to show")]
}

/// Armour on a figure that lies half under the cloth or the skin it was put on, and comes through in patches.
fn buried(b: &Body, s: &Stand, r: &Round) -> Vec<Found> {
    if b.figure.is_none() { return Vec::new() }
    let k = (b.height() / 1.75).clamp(0.05, 50.);
    // Hair hangs over what it likes.
    let over = |p: usize| b.parts[p].kind != Kind::Solid && !["hair", "lash", "brow", "beard", "fur", "mane"].iter().any(|w| b.parts[p].mat.to_lowercase().contains(w));
    let cover: Vec<u32> = (0..b.parts.len()).filter(|p| over(*p)).flat_map(|p| b.parts[p].tris.iter().copied()).collect();
    if cover.is_empty() { return Vec::new() }
    let tree = Bvh::new(s.tris(&cover));
    let skin = Bvh::new(s.tris(&(0..b.parts.len()).filter(|p| over(*p) && b.parts[*p].kind == Kind::Own).flat_map(|p| b.parts[p].tris.iter().copied()).collect::<Vec<_>>()));
    // How far above the skin a place is, and whether a face there looks away from the body: the
    // lining of a plate looks at it.
    let above = |at: V3, n: V3| skin.nearest(at, 0.12 * k).map_or((1., true), |(d, q, t)| {
        let [a, b, c] = skin.triangles()[t as usize];
        let up = cross(sub(b, a), sub(c, a));
        (if dot(up, sub(at, q)) < 0. { -d } else { d }, dot(up, n) > 0.)
    });
    (0..b.parts.len()).into_par_iter().filter(|p| b.parts[*p].kind == Kind::Solid && !b.parts[*p].tris.is_empty()).filter_map(|p| {
        let tris = s.tris(&b.parts[p].tris);
        let own = Bvh::new(tris.clone());
        let (mut under, mut out, mut on) = (Vec::<f32>::new(), Vec::<(u32, u32)>::new(), Vec::<u32>::new());
        let mut by: BTreeMap<u32, u32> = BTreeMap::new();
        for (at, n, i) in sprinkle(&tris, 1200) {
            let (high, away) = above(at, n);
            if !away { continue }
            let from = add(at, mul(n, 2e-4 * k));
            // Its own lining, or the inside of it, is not what is meant to show.
            let lid = tree.ray(from, n, 0.12 * k);
            if own.ray(from, n, 0.12 * k).is_some_and(|h| lid.is_none_or(|l| h.t < l.t)) { continue }
            match lid {
                Some(l) => { under.push(tree.nearest(at, l.t).map_or(l.t, |n| n.0)); *by.entry(b.part[cover[l.tri as usize] as usize]).or_default() += 1 }
                // Deeper in the body than any lid is near.
                None if high < 0. => under.push(-high),
                None => { out.push((b.parts[p].tris[i as usize], 1)); on.extend(tree.ray(at, mul(n, -1.), 0.08 * k).map(|h| b.part[cover[h.tri as usize] as usize])) }
            }
        }
        let share = under.len() as f32 / (under.len() + out.len()).max(1) as f32;
        let lid = by.iter().max_by_key(|x| x.1)?.0;
        // What comes out at a hem has nothing of the cloth beneath it: a hilt under a coat. This has
        // it above in one place and beneath in another, so it goes through it.
        let through = on.iter().filter(|o| *o == lid).count();
        if !(0.45..0.97).contains(&share) || out.len() < 12 || through * 2 < out.len() || r.share(b, p) < 0.001 { return None }
        under.sort_by(f32::total_cmp);
        let deep = under[under.len() * 9 / 10];
        let lid = &b.parts[*lid as usize].name;
        let (lo, hi) = box_of(s, &b.parts[p].tris);
        let large = (0..3).map(|c| hi[c] - lo[c]).fold(0f32, f32::max) > 0.1 * b.height();
        let name = &b.parts[p].name;
        let by = mm(deep + 0.003 * k).ceil();
        let mut shown: Vec<(u32, u32)> = out.iter().map(|o| (o.0, r.px[o.0 as usize])).filter(|o| o.1 > 0).collect();
        shown.sort_unstable();
        shown.dedup();
        if shown.is_empty() { return None }
        Some(Found { stops: large && share > 0.55, ..Found::new("buried", 30. + 50. * share * if large { 1. } else { 0.4 }, name, format!("{}% of {name} is under {lid}, most of it within {} mm: it comes through in patches", (share * 100.).round(), mm(deep).ceil()), format!("worn over {lid}: make {name} about {by} mm larger all round, or move it out; worn under it: smaller, and {lid} fitted after it")) }.seen(r, s, &shown))
    }).collect()
}

/// How long things of a name are, in metres: the longest side, generously. The last word of a name says what it is.
const SIZES: &[(&str, f32, f32)] = &[
    ("cup", 0.05, 0.22), ("mug", 0.06, 0.2), ("glass", 0.05, 0.3), ("goblet", 0.08, 0.4), ("chalice", 0.1, 0.5), ("bottle", 0.08, 0.6), ("plate", 0.1, 0.6), ("bowl", 0.06, 0.7), ("spoon", 0.08, 0.6), ("fork", 0.1, 0.4),
    ("knife", 0.08, 0.6), ("pan", 0.12, 0.9), ("kettle", 0.12, 0.5), ("teapot", 0.1, 0.45), ("jug", 0.1, 0.6), ("key", 0.02, 0.3), ("coin", 0.01, 0.08), ("book", 0.08, 0.6), ("candle", 0.03, 0.6), ("lantern", 0.12, 1.),
    ("lamp", 0.12, 2.6), ("chair", 0.5, 1.6), ("stool", 0.25, 1.2), ("table", 0.35, 4.5), ("desk", 0.6, 3.), ("bed", 0.9, 3.), ("sofa", 1., 4.), ("bench", 0.5, 4.), ("door", 1.4, 5.), ("window", 0.3, 4.),
    ("sword", 0.5, 2.4), ("dagger", 0.15, 0.6), ("axe", 0.25, 1.9), ("hammer", 0.15, 2.), ("shield", 0.25, 1.8), ("helmet", 0.18, 0.7), ("helm", 0.18, 0.8), ("bow", 0.6, 2.4), ("arrow", 0.3, 1.3), ("spear", 1., 4.), ("staff", 0.8, 3.),
    ("pistol", 0.1, 0.5), ("rifle", 0.5, 1.7), ("crate", 0.2, 2.5), ("barrel", 0.3, 1.8), ("chest", 0.2, 2.), ("bucket", 0.12, 0.7), ("basket", 0.1, 1.2), ("ladder", 0.8, 10.), ("tree", 1., 60.), ("car", 2., 8.), ("wheel", 0.1, 3.),
    ("knob", 0.01, 0.15), ("tap", 0.05, 0.6), ("coffin", 1., 3.), ("throne", 0.9, 5.), ("ring", 0.01, 0.06), ("crown", 0.1, 0.5), ("pillow", 0.2, 1.1), ("broom", 0.6, 2.), ("vase", 0.06, 1.5), ("phone", 0.05, 0.35), ("potion", 0.04, 0.35), ("dog", 0.2, 2.), ("cat", 0.2, 1.1), ("horse", 1.2, 3.6),
];

/// The words of a name: `SM_HobRing_02` is hob, ring.
fn words(name: &str) -> Vec<String> {
    let mut out: Vec<String> = Vec::new();
    let mut last = ' ';
    for c in name.chars() {
        if !c.is_alphabetic() { last = ' '; continue }
        if last == ' ' || (c.is_uppercase() && last.is_lowercase()) { out.push(String::new()) }
        if let Some(w) = out.last_mut() { w.extend(c.to_lowercase()) }
        last = c;
    }
    out.into_iter().filter(|w| !matches!(w.as_str(), "sm" | "sk" | "s" | "a" | "b" | "c" | "l" | "r" | "small" | "large" | "big" | "old" | "new" | "broken" | "left" | "right")).collect()
}

/// A cup half a metre tall, and a thing that turns about a place outside itself.
fn sized(b: &Body, s: &Stand) -> Vec<Found> {
    let mut out = Vec::new();
    let (lo, hi) = s.mesh.bounds().unwrap_or_default();
    let size = b.size();
    if b.figure.as_ref().is_none_or(|f| f.joints.len() < 2) {
        let w = words(&b.name);
        // Only a name that is it and what it is made of: a table lamp is no table, an oven door no door.
        let made = |w: &String| ["wood", "wooden", "iron", "steel", "gold", "golden", "silver", "bronze", "copper", "stone", "clay", "tin", "leather", "oak", "marble", "bone", "rusty", "worn", "fancy", "plain", "round", "square", "tall", "short", "long", "simple", "royal", "holy", "magic", "cursed"].contains(&w.as_str());
        if let Some((n, a, z)) = w.split_last().filter(|(_, first)| first.iter().all(made)).and_then(|(w, _)| SIZES.iter().find(|s| s.0 == w)) {
            if size < *a || size > *z {
                let to = if size < *a { a } else { z };
                out.push(Found { stops: size > z * 2. || size < a / 2., ..Found::new("real_size", 50., "", format!("it is {} cm at its longest; a {n} is {} to {} cm", cm(size), cm(*a), cm(*z)), format!("scale it by about {}, or name it for what it is", near(to * 0.8 / size.max(1e-6), 100.))) });
            }
        }
        let out_by = (0..3).map(|k| (lo[k]).max(-hi[k]).max(0.)).fold(0f32, f32::max);
        if out_by > size * 0.25 {
            out.push(Found::new("pivot_off", 24., "", format!("its pivot is {} cm outside it: it turns and is placed about an empty point", cm(out_by)), "build it round 0, 0, 0 (its base at z=0), or .at(..) it back"));
        }
    }
    out
}

/// A sparser version that has not the outline of the full one, at the size it is swapped in.
fn sparser(b: &Body, s: &Stand, lods: &[Mesh]) -> Vec<Found> {
    lods.iter().enumerate().filter_map(|(i, m)| {
        let px = (512usize >> (i + 1)).max(48);
        let l = Stand { mesh: m.clone(), bones: Vec::new() };
        let worst = [0f32, 45., 90., 180.].par_iter().map(|turn| {
            let cam = eye(s, *turn, 8., [px, px], 0.94);
            let g = see::seen(s, &cam, [px, px], None, None);
            let (a, c): (Vec<bool>, Vec<bool>) = (g.tri.iter().map(|t| *t != NONE).collect(), see::seen(&l, &cam, [px, px], None, None).tri.iter().map(|t| *t != NONE).collect());
            // How deep into what differs one can go: a lost pixel along an edge is nothing.
            let (da, _) = far(&c, px, px);
            let (dc, _) = far(&a, px, px);
            let i = (0..px * px).max_by(|x, y| { let d = |i: usize| if a[i] && !c[i] { da[i] } else if c[i] && !a[i] { dc[i] } else { 0. }; d(*x).total_cmp(&d(*y)) }).unwrap_or(0);
            let lost = a[i] && !c[i];
            let d = if lost { da[i] } else if c[i] && !a[i] { dc[i] } else { 0. };
            let odd = a.iter().zip(&c).filter(|(a, c)| a != c).count() as f32 / a.iter().filter(|a| **a).count().max(1) as f32;
            (d, lost, if lost { g.tri[i] } else { NONE }, odd)
        }).collect::<Vec<_>>().into_iter().max_by(|a, b| a.0.total_cmp(&b.0))?;
        if worst.0 < 3.2 && worst.3 < 0.08 { return None }
        let part = if worst.2 == NONE { String::new() } else { b.parts[b.part[worst.2 as usize] as usize].name.clone() };
        let at = (worst.2 != NONE).then(|| middle(s, &[(worst.2, 1)]).0);
        let what = if worst.1 { format!("{part} is gone from its outline by {} pixels", worst.0.round()) } else { format!("its outline is another by {} pixels", worst.0.round()) };
        Some(Found { at, near: b.size() * 0.12, ..Found::new("lod_outline", 14. + worst.0 * 2., part, format!("LOD{} ({} triangles) at {px} pixels: {what}, so it is seen to jump", i + 1, m.faces()), "more triangles for that LOD: done(lods=[.5, .25]), or fewer LODs") })
    }).collect()
}

/// What of a figure goes into or comes off something as it moves that did not at rest.
fn moving(b: &Body, s: &Stand, r: &Round) -> Vec<Found> {
    let Some(f) = b.figure.as_ref().filter(|f| !f.clips.is_empty()) else { return Vec::new() };
    let solid: Vec<usize> = (0..b.parts.len()).filter(|p| b.parts[*p].kind == Kind::Solid && !b.parts[*p].tris.is_empty() && r.share(b, *p) > 0.001).collect();
    let boxes: Vec<(V3, V3)> = b.parts.iter().map(|p| box_of(s, &p.tris)).collect();
    let k = (b.height() / 1.75).clamp(0.05, 50.);
    // Two parts that one bone holds never move against each other.
    let mut pairs: Vec<(usize, usize)> = Vec::new();
    for (i, a) in solid.iter().enumerate() {
        for c in &solid[i + 1..] {
            if b.parts[*a].bone.is_some() && b.parts[*a].bone == b.parts[*c].bone { continue }
            pairs.push((*a, *c));
        }
    }
    // Far apart at rest they may still meet, as a plate on an arm and one on the chest do.
    pairs.retain(|(a, c)| (0..3).all(|x| boxes[*a].0[x] - 0.35 * k < boxes[*c].1[x] && boxes[*c].0[x] - 0.35 * k < boxes[*a].1[x]));
    pairs.truncate(60);
    let most = (60 / f.clips.len().max(1)).clamp(6, 14);
    let mut out: Vec<Found> = pairs.par_iter().filter_map(|(a, c)| {
        let rest = { let (x, y) = (super::measure::Side::of(b, s, &[*a], 400), super::measure::Side::of(b, s, &[*c], 400)); super::measure::gap(&x, &y).map(|g| (g.min, g.sunk))? };
        let worst = f.clips.iter().filter_map(|clip| swept(b, clip, &[*a], &[*c], most, 400).map(|w| (clip.name.clone(), w))).min_by(|x, y| x.1.least.total_cmp(&y.1.least))?;
        let (clip, w) = worst;
        // What already is in the other at rest was put so; only what goes deeper is a fault.
        let deeper = rest.0.min(0.) - w.least;
        if w.least > -0.004 * k || deeper < 0.006 * k { return None }
        let (x, y) = (&b.parts[*a].name, &b.parts[*c].name);
        Some(Found { time: Some((clip.clone(), w.time)), stops: deeper > 0.03 * k, ..Found::new("through", 25. + mm(deeper) as f32 * 1.2, x, format!("{x} goes {} mm into {y} in {clip} at {} s", mm(-w.least), near(w.time, 100.)), format!("less turn of that joint there, hang {x} on the bone {y} is on, or make it smaller where they meet")) }.at(w.gap.at, 0.12 * k))
    }).collect();
    out.sort_by(|a, b| b.worth.total_cmp(&a.worth));
    out.truncate(4);
    // ---- what is let go of by what it lay on.
    let under: Vec<usize> = (0..b.parts.len()).filter(|p| b.parts[*p].kind != Kind::Solid).collect();
    let off: Vec<Found> = solid.par_iter().filter_map(|a| {
        if under.is_empty() { return None }
        let (x, y) = (super::measure::Side::of(b, s, &[*a], 300), super::measure::Side::of(b, s, &under, 10));
        let rest = super::measure::gap(&x, &y)?;
        if rest.min > 0.004 * k { return None }
        let worst = f.clips.iter().flat_map(|c| super::measure::times(c, most.min(8)).into_iter().map(move |t| (c, t))).filter_map(|(c, t)| {
            let p = b.stand(Some((&c.name, t))).ok()?;
            let g = super::measure::gap(&super::measure::Side::of(b, &p, &[*a], 300), &super::measure::Side::of(b, &p, &under, 10))?;
            Some((g.min, c.name.clone(), t, g.at))
        }).max_by(|x, y| x.0.total_cmp(&y.0))?;
        if worst.0 < 0.025 * k { return None }
        let name = &b.parts[*a].name;
        Some(Found { time: Some((worst.1.clone(), worst.2)), ..Found::new("comes_off", 30. + cm(worst.0) as f32 * 4., name, format!("{name} hangs {} cm clear of what it lay on, in {} at {} s", cm(worst.0), worst.1, near(worst.2, 100.)), format!("bone= the bone that moves what is under it: f.add({name}, .., bone=..)")) }.at(worst.3, 0.15 * k))
    }).collect();
    out.extend(off);
    out
}

/// At the size it has in the game, a part that melts into its neighbour.
fn told_apart(b: &Body, s: &Stand, r: &Round) -> Vec<Found> {
    if !b.painted() || b.parts.len() < 2 { return Vec::new() }
    const H: usize = 128;
    let cam = eye(s, 25., 10., [H, H], 0.94);
    let g = see::seen(s, &cam, [H, H], None, None);
    let shot = see::photo(b, s, &cam, [H, H], 2, Light::default());
    let lab: Vec<_> = shot.rgba.iter().map(|c| super::cut::lab([c[0], c[1], c[2]])).collect();
    let part = |i: usize| (g.tri[i] != NONE).then(|| b.part[g.tri[i] as usize] as usize);
    let all: Vec<usize> = (0..H * H).filter(|i| g.tri[*i] != NONE).collect();
    let mut l: Vec<f32> = all.iter().map(|i| lab[*i][0]).collect();
    l.sort_by(f32::total_cmp);
    let mut out = Vec::new();
    if l.len() > 100 {
        let (lo, hi) = (l[l.len() / 20], l[l.len() * 19 / 20]);
        let tint = super::compare::main_colours(&all.iter().map(|i| lab[*i]).collect::<Vec<_>>(), 4).len();
        if hi - lo < 0.13 && tint < 2 {
            out.push(Found::new("one_tone", 16., "", format!("small, as in the game, it is one tone: its lightest and darkest are {}% apart", ((hi - lo) * 100.).round()), "a lighter or darker material on the part that matters most, or dirt= in the creases"));
        }
    }
    // Along the line between two parts of other stuff.
    let mut by: BTreeMap<(usize, usize), (f32, u32)> = BTreeMap::new();
    for i in 0..H * (H - 1) {
        for j in [i + 1, i + H] {
            if j % H == 0 && j == i + 1 { continue }
            let (Some(p), Some(q)) = (part(i), part(j)) else { continue };
            if p == q || b.parts[p].mat == b.parts[q].mat { continue }
            let d = (0..3).map(|k| (lab[i][k] - lab[j][k]).powi(2)).sum::<f32>().sqrt();
            let e = by.entry((p.min(q), p.max(q))).or_default();
            *e = (e.0 + d, e.1 + 1);
        }
    }
    for ((p, q), (d, n)) in by {
        if n < 16 || d / n as f32 > 0.035 || r.share(b, p).min(r.share(b, q)) < 0.05 { continue }
        let (x, y) = (&b.parts[p].name, &b.parts[q].name);
        out.push(Found::new("melts", 10., x, format!("small, as in the game, {x} cannot be told from {y}: the same tone where they meet"), format!("make {x} lighter or darker, or put an edge between them")));
    }
    out
}

/// Writing that is seen the wrong way round. Only pictures that hold writing say so (`text`, `logo` in a material's name).
fn mirrored(b: &Body, s: &Stand, r: &Round) -> Vec<Found> {
    let Some(uv) = s.mesh.v2s("uv") else { return Vec::new() };
    let writes = |m: &str| { let w = words(m); ["text", "label", "logo", "sign", "letters", "decal", "poster", "writing", "cover"].iter().any(|k| w.iter().any(|x| x == k)) };
    (0..b.parts.len()).filter(|p| writes(&b.parts[*p].mat)).filter_map(|p| {
        let (mut wrong, mut all) = (0u32, 0u32);
        for t in &b.parts[p].tris {
            let k = *t as usize * 3;
            let px = r.px[*t as usize];
            // glTF's v goes down: a picture seen the right way round turns the other way there.
            let turn = (uv[k + 1][0] - uv[k][0]) * (uv[k + 2][1] - uv[k][1]) - (uv[k + 2][0] - uv[k][0]) * (uv[k + 1][1] - uv[k][1]);
            all += px;
            if turn > 0. { wrong += px }
        }
        if all < 60 || wrong * 2 < all { return None }
        let all: Vec<(u32, u32)> = b.parts[p].tris.iter().map(|t| (*t, r.px[*t as usize])).filter(|t| t.1 > 0).collect();
        let name = &b.parts[p].name;
        Some(Found { stops: true, ..Found::new("mirrored", 55., name, format!("{name} ({}) shows its picture the wrong way round: writing on it is mirrored", b.parts[p].mat), "turn it round instead of mirroring it") }.seen(r, s, &all))
    }).collect()
}

// ------------------------------------------------------------------ what it costs

pub struct Cost {
    pub tris: usize,
    pub draws: usize,
    pub mb: f32,
    pub figure: bool,
}

impl Cost {
    fn of(b: &Body) -> Cost {
        let mb = if b.painted() {
            // As a card holds them, packed: a byte a pixel, and a third more for the smaller copies.
            b.materials().iter().map(|m| [m.color_map.as_ref(), m.orm_map.as_ref(), m.normal_map.as_ref().map(|n| &n.0), m.emit_map.as_ref()].into_iter().flatten().map(|l| { let (w, h) = l.size(); (w * h) as f32 * 4. / 3. / 1048576. }).sum::<f32>()).sum()
        } else { 0. };
        Cost { tris: b.mesh.faces(), draws: b.mats.len().max(1), mb, figure: b.figure.as_ref().is_some_and(|f| f.joints.len() > 1) }
    }

    fn said(&self) -> Value {
        let mut v = json!({"tris": self.tris, "draw_calls": self.draws});
        if self.mb > 0. { v["texture_mb"] = json!(near(self.mb, 10.)) }
        v
    }
}

/// What one thing may cost on a machine: a prop, and a figure.
pub struct Platform {
    pub name: &'static str,
    prop: (usize, usize, f32),
    figure: (usize, usize, f32),
}

pub const PLATFORMS: [Platform; 4] = [
    Platform { name: "mobile", prop: (5_000, 2, 3.), figure: (18_000, 3, 6.) },
    Platform { name: "switch", prop: (15_000, 3, 8.), figure: (40_000, 5, 16.) },
    Platform { name: "console", prop: (80_000, 6, 24.), figure: (120_000, 10, 64.) },
    Platform { name: "pc", prop: (150_000, 8, 48.), figure: (200_000, 12, 96.) },
];

impl Platform {
    pub fn by(name: &str) -> Result<&'static Platform, String> {
        PLATFORMS.iter().find(|p| p.name == name).ok_or_else(|| format!("platform is {}, not {name:?}", PLATFORMS.iter().map(|p| p.name).collect::<Vec<_>>().join(", ")))
    }

    fn over(&self, b: &Body, c: &Cost) -> Vec<Found> {
        let (tris, draws, mb) = if c.figure { self.figure } else { self.prop };
        let kind = if c.figure { "figure" } else { "prop" };
        let mut out = Vec::new();
        let mut say = |text: String, fix: &str, by: f32| out.push(Found { stops: by > 1.5, ..Found::new("platform", 25. + 10. * by.min(5.), "", text, fix) });
        if c.tris > tris {
            let most = b.parts.iter().max_by_key(|p| p.tris.len()).map_or(String::new(), |p| format!(", {} of them {}", p.tris.len(), p.name));
            say(format!("{} triangles{most}; a {kind} on {} has {tris}", c.tris, self.name), "done(tris=) with that number, and lods", c.tris as f32 / tris as f32);
        }
        if c.draws > draws { say(format!("{} materials, each a draw call; a {kind} on {} has {draws}", c.draws, self.name), "texture() it: one picture holds them all", c.draws as f32 / draws as f32) }
        if c.mb > mb { say(format!("{} MB of pictures; a {kind} on {} has {mb}", near(c.mb, 10.), self.name), "texture(.., size=) half as large is a quarter of it", c.mb / mb) }
        out
    }
}

/// A photograph of where a finding is, near enough to see it.
pub fn close_up(b: &Body, f: &Found, w: usize) -> Option<(Photo, [f32; 2])> {
    let at = f.at?;
    let st = b.stand(f.time.as_ref().map(|(c, t)| (c.as_str(), *t))).ok()?;
    let r = (f.near * 1.5).clamp(b.size() * 0.06, b.size() * 0.45);
    // From the side it can be seen best: the way there most of it is free.
    let tris: Vec<[V3; 3]> = (0..st.mesh.faces()).map(|t| st.tri(t)).collect();
    let tree = Bvh::new(tris);
    let best = SIDES[..11].iter().enumerate().map(|(i, (turn, tilt))| {
        let (t, p) = (turn.to_radians(), tilt.to_radians());
        let d = [t.sin() * p.cos(), -t.cos() * p.cos(), p.sin()];
        let free = [[0.; 3], [r * 0.2, 0., 0.], [-r * 0.2, 0., 0.], [0., r * 0.2, 0.], [0., 0., r * 0.2], [0., 0., -r * 0.2]].iter().filter(|o| {
            let from = add(add(at, **o), mul(d, b.size() * 3.));
            tree.ray(from, mul(d, -1.), b.size() * 6.).is_some_and(|h| h.t > b.size() * 3. - r * 0.35)
        }).count();
        (free * 100 + 20 + usize::from(f.way == Some((*turn, *tilt))) * 350 - i, *turn, *tilt)
    }).max_by_key(|x| x.0)?;
    let corners = (0..8).map(move |i| add(at, std::array::from_fn(|k| if i >> k & 1 == 0 { -r * 0.6 } else { r * 0.6 })));
    let cam = see::around(corners, &crate::render::eye::View { turn: best.1, tilt: best.2, flat: true, fill: 1., ..Default::default() }, [w, w]);
    let p = see::photo(b, &st, &cam, [w, w], 2, Light::default());
    Some((p, cam.see(at)))
}

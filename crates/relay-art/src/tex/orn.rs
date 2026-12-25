//! Ornament on a surface: which panels a design is asked for on, each drawn once ([`crate::ornament`])
//! for as fine as the picture can show, and kept, so a change of colour draws none again.

use super::bake::Model;
use super::field::Scene;
use super::way::Laid;
use crate::cache::{Key, Lru};
use crate::ornament::{draw, ink::Drawn, motif, Design, Panel, LAID, SEWN};
use relay_mesh::math::{dot, sub, V3};
use serde::Serialize;
use std::collections::BTreeMap;
use std::sync::{Arc, Mutex, OnceLock};

type P3 = [f64; 3];

/// Where on a model.
#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Place {
    /// On every flat piece by itself: an armour plate, a cloth from hem to hem, a side of a box.
    Panels,
    /// On a panel of its own laid on the surface at a point.
    At { at: P3, up: P3, dir: Option<P3>, size: [f64; 2], round: bool },
    /// Along a line on the surface, as wide as its bands are.
    Along(super::way::Way),
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Set {
    pub design: Design,
    pub place: Place,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Is {
    /// 1 on a line.
    Mask,
    /// How high it stands: 1 on the crest of a full line.
    Crest,
    /// Metres off the nearest line, less than 0 in it.
    Off,
    /// 1 where the ground is cut down round it: its bands and its field.
    Ground,
}

/// A set found on the model: its pictures by panel.
#[derive(Debug, Default)]
pub struct Found {
    /// By their number in the model's [`Sheets`].
    pub panels: BTreeMap<u32, Arc<Drawn>>,
    pub one: Option<Arc<Drawn>>,
    /// A panel of its own: its middle and its ways across, up and out.
    pub at: Option<(V3, [V3; 3])>,
}

fn kept() -> &'static Mutex<Lru<Drawn>> {
    static KEPT: OnceLock<Mutex<Lru<Drawn>>> = OnceLock::new();
    KEPT.get_or_init(|| Mutex::new(Lru::new(192 << 20)))
}

/// Drawn, or as it was drawn before on the same panel.
pub fn made(d: &Design, cell: f32, tris: &[[[f32; 2]; 3]], ring: bool, seams: &[[[f32; 2]; 2]], make: impl FnOnce() -> Option<Drawn>) -> Option<Arc<Drawn>> {
    let mut h = blake3::Hasher::new();
    h.update(serde_json::to_string(d).ok()?.as_bytes());
    h.update(&cell.to_le_bytes());
    h.update(&[u8::from(ring)]);
    tris.iter().flatten().flatten().chain(seams.iter().flatten().flatten()).for_each(|x| { h.update(&x.to_le_bytes()); });
    h.update(&seams.len().to_le_bytes());
    let key: Key = h.finalize().into();
    if let Some(d) = kept().lock().unwrap_or_else(|e| e.into_inner()).get(&key) { return Some(d) }
    let out = Arc::new(make()?);
    kept().lock().unwrap_or_else(|e| e.into_inner()).put(key, out.clone(), out.bytes());
    Some(out)
}

/// As fine as a line needs and no finer than a pixel shows.
fn cell(d: &Design, px: f32) -> f32 {
    (d.line as f32 / 4.).max(px * 0.6).min(d.line as f32)
}

/// The ones with a place of their own.
pub fn placed(s: &Set, px: f32, lines: &[Laid], stands: impl FnOnce(&P3, &P3, &Option<P3>) -> Option<(V3, [V3; 3])>) -> Found {
    let d = &s.design;
    let c = cell(d, px);
    match &s.place {
        Place::Panels => Found::default(),
        Place::At { at, up, dir, size, round } => {
            let [w, h] = size.map(|x| x as f32);
            let one = made(d, c, &[[[w, h], [f32::from(*round), 0.], [0.; 2]]], false, &[], || Some(draw(d, &if *round { Panel::round(w, h) } else { Panel::rect(w, h) }, c)));
            Found { at: stands(at, up, dir), one, ..Default::default() }
        }
        Place::Along(points) => {
            let Some(l) = lines.iter().find(|l| l.is(points)).map(Laid::long).filter(|l| *l > d.wide as f32) else { return Found::default() };
            Found { one: made(d, c, &[[[l, 0.]; 3]], true, &[], || Some(strip(d, l, c))), ..Default::default() }
        }
    }
}

/// A band by itself from 0 to `long`: the first of its borders that is no line, between two rails if there is a line too.
fn strip(d: &Design, long: f32, cell: f32) -> Drawn {
    let half = d.line as f32 / 2.;
    let wide = d.wide as f32;
    let line = |y: f32| -> Vec<[f32; 2]> { vec![[0., y], [long, y]] };
    let rails = d.border.iter().any(|b| b == "line");
    let kind = d.border.iter().find(|b| *b != "line");
    let mut s = Vec::new();
    if rails || kind.is_none() {
        for y in [wide / 2. - half, half - wide / 2.] { s.extend(motif::band("line", &line(y), false, half * 2., half, d.seed)) }
    }
    if let Some(k) = kind {
        s.extend(motif::band(k, &line(0.), false, wide - if rails { half * 7. } else { 0. }, half, d.seed));
    }
    let cell = cell.max(long / 12_000.);
    let mut out = Drawn::new([0., -wide / 2. - half * 6.], [long, wide / 2. + half * 6.], cell, half * 8.);
    out.draw(&s, half, half * 1.3);
    let (w, lo, c) = (out.n[0], out.lo, out.cell);
    out.ground.iter_mut().enumerate().for_each(|(i, g)| *g = (wide / 2. - (lo[1] + (i / w) as f32 * c).abs()).clamp(-half * 8., half * 8.));
    out
}

/// Which flat piece each face of a model is on, and where on it its corners are, in metres.
pub struct Sheets {
    pub id: Vec<u32>,
    pub at: Vec<[f32; 2]>,
    /// Those that go all the way round something.
    ring: std::collections::BTreeSet<u32>,
    /// The part of it one belongs to, and which of that's lames it is.
    of: BTreeMap<u32, (u32, u32)>,
    /// Edges at which one goes on in another it is sewn to.
    seams: BTreeMap<u32, Vec<[[f32; 2]; 2]>>,
    /// Of those in lames the middle of each face, its area, and how much of it is seen.
    shown: BTreeMap<u32, Vec<([f32; 2], f32, f32)>>,
}

impl Sheets {
    /// By what its points know of it (a plate, a cloth); else by the plane it lies in; else as it was unrolled.
    pub fn new(model: &Model) -> Sheets {
        let (mesh, layout) = (model.mesh, model.layout);
        let n = mesh.faces();
        let on: Vec<bool> = layout.piece.iter().map(|p| *p != u32::MAX).collect();
        let strips = mesh.v3s(crate::ornament::STRIP);
        let on: Vec<bool> = on.iter().enumerate().map(|(f, on)| *on && strips.is_none_or(|s| s[f * 3][2] < 0.5)).collect();
        let mut out = Sheets { id: vec![u32::MAX; n], at: layout.flat.clone(), ring: Default::default(), of: Default::default(), seams: Default::default(), shown: Default::default() };
        let (part, leaf, seen) = (mesh.u32s("part"), mesh.u32s(super::bake::LEAF), mesh.f32s(super::uv::SEEN));
        let mut next = 0u32;
        if let Some(s) = strips {
            let mut names: BTreeMap<(u32, i32), u32> = BTreeMap::new();
            for f in (0..n).filter(|f| on[*f] && s[f * 3][2] < -0.5) {
                let id = *names.entry((part.map_or(0, |p| p[f]), s[f * 3][2].round() as i32)).or_insert_with(|| { next += 1; next - 1 });
                out.id[f] = id;
                if let Some(l) = leaf { out.of.entry(id).or_insert((part.map_or(0, |p| p[f]), l[f])); }
                (0..3).for_each(|c| out.at[f * 3 + c] = [s[f * 3 + c][0], s[f * 3 + c][1]]);
                if let Some(x) = seen { out.shown.entry(id).or_default().push(([0, 1].map(|k| (0..3).map(|c| s[f * 3 + c][k]).sum::<f32>() / 3.), mesh.face_area(f), x[f])) }
            }
        }
        if let [Some(u), Some(w), Some(k)] = LAID.map(|n| mesh.f32s(n)) {
            let mut names: BTreeMap<(u32, u32), u32> = BTreeMap::new();
            for f in (0..n).filter(|f| on[*f] && out.id[*f] == u32::MAX).collect::<Vec<_>>() {
                let v = mesh.face_verts(f);
                let own = k[v[0] as usize].round();
                if own < 1. || v.iter().any(|v| k[*v as usize].round() != own) { continue }
                let id = *names.entry((part.map_or(0, |p| p[f]), own as u32)).or_insert_with(|| { next += 1; next - 1 });
                out.id[f] = id;
                (0..3).for_each(|c| out.at[f * 3 + c] = [u[v[c] as usize], w[v[c] as usize]]);
                if k[v[0] as usize] - own > 0.1 { out.ring.insert(id); }
            }
        }
        // Faces that lie in one plane.
        let twin = super::uv::twins(mesh, &on);
        if let Some(s) = strips {
            for f in (0..n).filter(|f| on[*f] && s[f * 3][2] < -0.5 && (s[f * 3][2].abs().fract() - SEWN).abs() < 0.1) {
                for k in 0..3 {
                    let t = twin[f * 3 + k];
                    if t == u32::MAX || out.id[t as usize / 3] == out.id[f] || out.id[t as usize / 3] == u32::MAX { continue }
                    out.seams.entry(out.id[f]).or_default().push([out.at[f * 3 + k], out.at[f * 3 + (k + 1) % 3]]);
                }
            }
        }
        // The upper edge of a lame is under the one above it: a border along it would be seen as crumbs in the joint.
        if let (Some(s), Some(leaf)) = (strips, leaf) {
            for f in (0..n).filter(|f| on[*f] && s[f * 3][2] < -0.5 && leaf[*f] > 1 && s[f * 3][2].fract() == 0.) {
                for k in 0..3 {
                    let t = twin[f * 3 + k];
                    if t != u32::MAX && out.id[t as usize / 3] == out.id[f] { continue }
                    let [a, b, c] = [0, 1, 2].map(|i| out.at[f * 3 + (k + i) % 3]);
                    let e = [b[0] - a[0], b[1] - a[1]];
                    let (off, long) = (e[0] * (c[1] - a[1]) - e[1] * (c[0] - a[0]), e[0].hypot(e[1]).max(1e-9));
                    // Which way is out over that edge, upward.
                    if -e[0] * off.signum() / long > 0.7 { out.seams.entry(out.id[f]).or_default().push([a, b]) }
                }
            }
        }
        let way: Vec<V3> = (0..n).map(|f| mesh.face_normal(f)).collect();
        for f in 0..n {
            if !on[f] || out.id[f] != u32::MAX { continue }
            let (mut faces, mut todo) = (vec![f], vec![f]);
            out.id[f] = next;
            while let Some(g) = todo.pop() {
                for t in twin[g * 3..g * 3 + 3].iter().filter(|t| **t != u32::MAX) {
                    let o = *t as usize / 3;
                    if out.id[o] == u32::MAX && dot(way[o], way[f]) > 0.9999 { out.id[o] = next; faces.push(o); todo.push(o) }
                }
            }
            let area: f32 = faces.iter().map(|f| mesh.face_area(*f)).sum();
            let long = faces.iter().flat_map(|f| mesh.face_verts(*f)).map(|v| mesh.positions[*v as usize]).fold(([f32::MAX; 3], [f32::MIN; 3]), |(l, h), p| (std::array::from_fn(|k| l[k].min(p[k])), std::array::from_fn(|k| h[k].max(p[k]))));
            let long = relay_mesh::math::len(sub(long.1, long.0));
            // One face of something round is no plane of its own; one with a thin bevel round it is.
            let bends = faces.len() < 3 && faces.iter().flat_map(|f| twin[f * 3..f * 3 + 3].iter().map(move |t| (*f, *t))).any(|(f, t)| {
                let o = t as usize / 3;
                t != u32::MAX && !faces.contains(&o) && dot(way[o], way[f]) > 0.8 && mesh.face_area(o) > area * 0.2
            });
            // Nor are a few faces of a light helmet that happen to lie level, with others as large bending away all round them.
            let bends = bends || {
                let mut round = std::collections::BTreeSet::new();
                let (mut soft, mut whole) = (0f32, 0f32);
                for f in &faces { for k in 0..3 {
                    let t = twin[f * 3 + k];
                    let o = t as usize / 3;
                    if t != u32::MAX && out.id[o] == next { continue }
                    let l = relay_mesh::math::len(sub(mesh.positions[mesh.face_verts(*f)[(k + 1) % 3] as usize], mesh.positions[mesh.face_verts(*f)[k] as usize]));
                    whole += l;
                    if t != u32::MAX && dot(way[o], way[*f]) > 0.8 { soft += l; round.insert(o); }
                } }
                soft > whole * 0.6 && round.iter().map(|o| mesh.face_area(*o)).sum::<f32>() > area * 0.4
            };
            if area < long * long * 0.02 || bends {
                faces.iter().for_each(|f| out.id[*f] = u32::MAX - 1);
                continue;
            }
            // Up the model is up; on what lies level, +Y is.
            let z = way[f];
            let up = if z[2].abs() > 0.999 { [0., 1., 0.] } else { [0., 0., 1.] };
            let x = relay_mesh::math::unit(relay_mesh::math::cross(up, z));
            let y = relay_mesh::math::cross(z, x);
            for f in faces { (0..3).for_each(|c| { let p = mesh.positions[mesh.face_verts(f)[c] as usize]; out.at[f * 3 + c] = [dot(p, x), dot(p, y)]; }) }
            next += 1;
        }
        // And the rest by its piece.
        for f in 0..n { if out.id[f] == u32::MAX - 1 { out.id[f] = next + layout.piece[f] } }
        out
    }
}

/// The panels of a model whose material is painted with this design.
pub fn panels(s: &Set, mesh: &relay_mesh::Mesh, sheets: &Sheets, uses: &[bool], px: f32) -> Found {
    use rayon::prelude::*;
    let mat = mesh.u32s("mat");
    let mut of: BTreeMap<u32, Vec<[[f32; 2]; 3]>> = BTreeMap::new();
    for f in 0..mesh.faces() {
        if sheets.id[f] == u32::MAX || !uses.get(mat.map_or(0, |m| m[f]) as usize).copied().unwrap_or(false) { continue }
        of.entry(sheets.id[f]).or_default().push([0, 1, 2].map(|k| sheets.at[f * 3 + k]));
    }
    let c = cell(&s.design, px);
    let least = s.design.line as f32 * 5.;
    let all: Vec<_> = of.into_iter().collect();
    // In ranks: by how much of its stuff's greatest panel each is, and how roomy.
    use crate::ornament::rank;
    let ranks: Vec<(f32, f32, rank::Is)> = {
        let area = |t: &[[[f32; 2]; 3]]| t.iter().map(|[a, b, c]| ((b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])).abs() / 2.).sum::<f32>();
        let one: Vec<(f32, f32)> = all.par_iter().map(|(id, t)| { let ring = sheets.ring.contains(id); (area(t), if s.design.family.is_none() { 0. } else { Panel::sewn(t, ring, sheets.seams.get(id).map_or(&[][..], |s| s)).map_or(0., |p| p.heart().1) }) }).collect();
        let (a, d) = one.iter().fold((1e-9f32, 1e-9f32), |(a, d), x| (a.max(x.0), d.max(x.1)));
        // Which of its piece's lames each is.
        let mut pieces: BTreeMap<u32, Vec<usize>> = BTreeMap::new();
        all.iter().enumerate().for_each(|(k, (id, _))| if let Some((part, _)) = sheets.of.get(id) { pieces.entry(*part).or_default().push(k) });
        let mut is = vec![rank::Is::Main; all.len()];
        for l in pieces.values() {
            let own: Vec<(u32, f32)> = l.iter().map(|k| (sheets.of[&all[*k].0].1, one[*k].0)).collect();
            l.iter().zip(rank::which(&own)).for_each(|(k, w)| is[*k] = w);
        }
        one.iter().zip(is).map(|(x, is)| (x.0 / a, x.1 / d, is)).collect()
    };
    let panels = all.into_par_iter().enumerate().filter_map(|(k, (id, tris))| {
        let ring = sheets.ring.contains(&id);
        let seams = sheets.seams.get(&id).map_or(&[][..], |s| s);
        // A strip no wider than a few lines (a cloth's thickness, a bevel) has nothing on it.
        let (lo, hi) = tris.iter().flatten().fold(([f32::MAX; 2], [f32::MIN; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
        if (hi[0] - lo[0]).min(hi[1] - lo[1]) < least { return None }
        let own = match ranks.get(k) {
            Some((share, room, is)) => match Panel::sewn(&tris, ring, seams) { Some(p) => Some(rank::of(&s.design, &p, *share, *room, *is)?), None => None },
            None => None,
        };
        // What would stand in its middle, where that is mostly under another plate, is left out: half a rose at the edge of a knee is none.
        let mut own = own;
        if let (Some(d), Some(p)) = (&mut own, sheets.shown.get(&id)) {
            if d.centre.is_some() && d.fill.is_none() {
                let at = Panel::sewn(&tris, ring, seams).map_or([0.; 2], |p| p.heart().0);
                let (mut a, mut b) = (0f32, 0f32);
                let most = p.iter().map(|x| x.2).fold(1e-6, f32::max);
                for (_, w, seen) in p.iter().filter(|x| (x.0[0] - at[0]).hypot(x.0[1] - at[1]) < 0.02) { a += w * seen / most; b += w }
                if b > 0. && a / b < 0.75 { d.centre = None }
            }
        }
        let design = own.as_ref().unwrap_or(&s.design);
        let d = made(design, c, &tris, ring, seams, || Panel::sewn(&tris, ring, seams).filter(|p| p.heart().1 > least / 2.).map(|p| draw(design, &p, c)))?;
        Some((id, d))
    }).collect();
    Found { panels, ..Default::default() }
}

impl Is {
    fn of(self, d: &Drawn, p: [f32; 2], px: f32) -> f32 {
        match self {
            Is::Crest => d.crest(p),
            Is::Off => d.off(p),
            Is::Ground => { let t = (0.5 + d.ground(p) / px.max(d.cell)).clamp(0., 1.); t * t * (3. - 2. * t) }
            Is::Mask => { let t = (0.5 - d.off(p) / px.max(d.cell)).clamp(0., 1.); t * t * (3. - 2. * t) }
        }
    }

    pub fn none(self) -> f32 { if self == Is::Off { 1. } else { 0. } }
}

/// The set's number at each place of a batch.
pub fn run(s: &Set, is: Is, b: &super::field::Batch, scene: &Scene, out: &mut [f32]) {
    out.fill(is.none());
    let Some((_, f)) = scene.sets.iter().find(|x| x.0 == *s) else { return };
    match (&s.place, &f.one) {
        (Place::Panels, _) => {
            let mut last: Option<(u32, Option<&Arc<Drawn>>)> = None;
            for (o, (id, p)) in out.iter_mut().zip(&b.lay) {
                let d = match last { Some((k, d)) if k == *id => d, _ => { let d = f.panels.get(id); last = Some((*id, d)); d } };
                if let Some(d) = d { *o = is.of(d, *p, b.px) }
            }
        }
        (Place::At { size, .. }, Some(d)) => {
            let Some((at, [x, y, z])) = f.at else { return };
            let deep = size[0].max(size[1]) as f32 * 0.6;
            for (i, o) in out.iter_mut().enumerate() {
                let e = sub(b.p[i], at);
                if dot(e, z).abs() < deep && dot(b.n[i], z) > 0.1 { *o = is.of(d, [dot(e, x), dot(e, y)], b.px) }
            }
        }
        (Place::Along(points), Some(d)) => {
            scene.line(points, b, |i, off, along, side| out[i] = is.of(d, [along, off * side], b.px));
        }
        _ => {}
    }
}

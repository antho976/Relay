//! Things worn that swing as a body moves (docs/ART.md, "Cloth that swings"). What swings is worked
//! out over each clip with the cloth solver, against the body as it moves; then a few bones are put
//! in, moved and weighted so that skin on them follows what the cloth did. A game plays that as it
//! plays the rest of the clip. The bones hang in chains from the body, so an engine that moves
//! cloth itself can take them over.

use super::fit::{Wish, MOST};
use super::math::{between, norm, qmul, turn, Trs, Q};
use super::{blend, globals, hang, hang_on, Clip, Figure, Hang, Joint};
use crate::cache::{Key, Lru};
use crate::cloth::solve::{len as len64, narrow, wide, Tie, V};
use crate::cloth::{pattern::Pattern, sway};
use crate::recipe::{Fabric, Swing};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, Xf, V3};
use relay_mesh::Mesh;
use serde::Serialize;
use std::sync::Arc;

/// Points of the cloth are about this far apart while it swings: finer folds go along with them.
const STEP: f32 = 0.03;
/// Points this far apart fold with the bends between them this much stiffer than the cloth's own, or it would crumple.
const STIFF: f64 = 1000.;
/// This far above the thighs' own joints a raised thigh bulges: from there a garment gives way to
/// it, and swings from just above them down.
const ABOVE: f32 = 0.08;
/// Times a second the body is put in its pose for the cloth.
const RATE: f32 = 120.;
/// So far for its length, and twice as far as the others, a lock of hair is told of; and so far it is an error: it is level with its root.
const WILD: [f32; 2] = [0.7, 1.];
/// Cloth whose lower end is up by this much of its height as a clip begins may have been thrown there on the way into its first pose.
const THROWN: f32 = 0.2;
/// A lock that does so is let swing so much less, so many times at most; so does one whose loop's end is so far from its start, millimetres.
const CLOSER: (f64, usize) = (0.5, 3);
const UNMET: f32 = 12.;
/// Bones are added until the cloth is this near to where it went, on average, or there are as many as may be.
const NEAR: f32 = 0.003;
/// How much a point's shares are held to those round it: as if it were so far off, squared, with others.
const HOLD: f64 = 3e-3;
/// How often the bones are asked to go out where they have the cloth in the body.
const PUSHES: usize = 4;
/// How far down what swings it goes over from the body's bones to its own; and in clips that fold it over
/// the lap, where the crease at the hip is the body's and no bone of the cloth's turns so sharply.
const OVER: f32 = 0.03;
const DEEP_OVER: f32 = 0.06;
/// The same for a garment round the hips in those clips, measured from where it starts to hang.
const LAP_OVER: f32 = 0.08;
/// How much it counts that each bone by itself has the points on it where they went, against that all of them together do. Only
/// together, bones that part widely may cancel out at each point, and the next point has other shares of them: there it tore.
const ALONE: f32 = 0.3;
/// So far over where it swings a garment is still kept out of the body in its clips, how often that is asked, and how deep it may be in.
const WAISTBAND: f32 = 0.12;
const CLEARS: usize = 5;
const SHALLOW: f64 = 0.015;
/// How much a pose it is in the body in counts there against one it is not.
const IN_IT: f64 = 20.;
/// Most bones for one garment unless the recipe says. The bones are moved so many times over to where they fit best in each frame: 6, and 20 with `care`.
const BONES: usize = 32;
/// The same for one that folds over knees and lies on the floor.
const DEEP_BONES: usize = 64;
/// How far under the hips a garment that swings hangs by the waist as much as it ever does, and how
/// much that is: the rest by its own weights, so a coat's front still goes some way with the thigh.
const WAIST: f32 = 0.15;
const BY_WAIST: f32 = 0.6;
/// How far out from a sheet that swings what swings over it is kept, past its thickness: the folds
/// finer than the sheet's points stand off it by about this.
const LIFT: f32 = 0.01;

/// How many times larger than a person a body is that is so by much: its cloth is then made and moved
/// as a person's is, at that share of the size. 1 for all others.
pub(super) fn big(f: &Figure) -> f32 {
    let k = super::motion::scale_of(&globals(&f.joints, &f.rest()));
    if k > 1.35 { k } else { 1. }
}

/// What swung, each clip of each thing, by all it was worked out from: an edit simulates again only
/// what it touches. The runs are on disk too, where there is a folder for it: they are what takes long.
pub struct Kept(std::sync::Mutex<Lru<Run>>, std::sync::Mutex<Lru<Fit>>, Option<std::path::PathBuf>, std::sync::atomic::AtomicU64);

impl Default for Kept {
    fn default() -> Kept { Kept::on(None) }
}

impl Swung {
    /// Whether all of it is in what is written of it.
    pub fn whole_on_disk(&self) -> bool { self.skins.iter().all(|s| s.0.whole_on_disk()) }
}

impl Kept {
    pub fn on(disk: Option<std::path::PathBuf>) -> Kept { Kept(std::sync::Mutex::new(Lru::new(384 << 20)), std::sync::Mutex::new(Lru::new(96 << 20)), disk, Default::default()) }

    /// How many times a clip of something that swings was simulated.
    pub fn made(&self) -> u64 { self.3.load(std::sync::atomic::Ordering::Relaxed) }
}

/// The bones fitted to one thing in every clip, and what is said and asked of how it swung.
struct Fit { made: Boned, at: Vec<Arc<Vec<Vec<V3>>>>, swings: Vec<f32>, gap: f32 }

fn feed(h: &mut blake3::Hasher, x: impl IntoIterator<Item = f32>) {
    let mut buf = Vec::with_capacity(1 << 12);
    for x in x {
        buf.extend_from_slice(&x.to_le_bytes());
        if buf.len() >= 1 << 12 { h.update(&buf); buf.clear() }
    }
    h.update(&buf).update(&(buf.len() as u64).to_le_bytes());
}

fn feed_mesh(h: &mut blake3::Hasher, m: &Mesh) {
    h.update(&(m.vertices() as u64).to_le_bytes()).update(&(m.faces() as u64).to_le_bytes());
    feed(h, m.positions.iter().flatten().copied());
    m.corner_verts.iter().for_each(|v| { h.update(&v.to_le_bytes()); });
}

fn feed_skin(h: &mut blake3::Hasher, skin: &[Hang]) {
    skin.iter().flatten().for_each(|(j, x)| { h.update(&j.to_le_bytes()).update(&x.to_le_bytes()); });
}

fn feed_poses<'a>(h: &mut blake3::Hasher, of: impl IntoIterator<Item = &'a Trs>) {
    feed(h, of.into_iter().flat_map(|t| t.t.into_iter().chain(t.r).chain(t.s)));
}

impl Sway {
    /// All of it but its name, on these joints.
    fn key(&self, joints: &[Joint]) -> Key {
        let mut h = blake3::Hasher::new();
        for j in joints { h.update(&(j.name.len() as u32).to_le_bytes()).update(j.name.as_bytes()).update(&(j.parent.map_or(u64::MAX, |p| p as u64)).to_le_bytes()); }
        feed_poses(&mut h, joints.iter().map(|j| &j.rest));
        h.update(serde_json::to_string(&self.swing).expect("swing").as_bytes());
        feed_mesh(&mut h, &self.wall.mesh);
        feed_skin(&mut h, &self.wall.skin);
        match &self.kind {
            Kind::Sheet { fabric, sheet, whole, thick, with, free, place, round, open, size, folded } => {
                h.update(format!("{fabric:?} {round} {open} {folded}").as_bytes());
                feed_mesh(&mut h, &sheet.mesh);
                feed_skin(&mut h, &sheet.skin);
                feed_mesh(&mut h, whole);
                feed(&mut h, free.iter().copied().chain(place.iter().flatten().copied()).chain(*size).chain([*thick]));
                with.iter().for_each(|w| { h.update(&(w.len() as u32).to_le_bytes()); w.iter().for_each(|(k, x)| { h.update(&k.to_le_bytes()).update(&x.to_le_bytes()); }) });
            }
            Kind::Rope { nodes, thick, holder } => {
                h.update(&holder.to_le_bytes());
                feed(&mut h, nodes.iter().flatten().copied().chain(thick.iter().copied()));
            }
        }
        *h.finalize().as_bytes()
    }
}

/// What a clip is to what swings in it: its poses, what stands round it and the wind it goes against.
fn clip_key(c: &Clip, wind: V3) -> Key {
    let mut h = blake3::Hasher::new();
    feed(&mut h, wind.into_iter().chain([c.fps, c.looped as u32 as f32, c.stage.floor.unwrap_or(f32::NAN)]));
    feed_poses(&mut h, c.frames.iter().flatten());
    c.stage.things.iter().for_each(|t| feed_mesh(&mut h, &t.mesh));
    *h.finalize().as_bytes()
}

/// Something on a body that swings, before it does: kept with the body, for each clip to move.
#[derive(Debug, Clone, serde::Serialize, serde::Deserialize)]
pub struct Sway {
    pub name: String,
    pub swing: Swing,
    pub kind: Kind,
    /// What it lies on, sparser, held by the same bones.
    pub wall: Figure,
}

impl Sway {
    /// It moved with what holds it, when that is one of `with`: a chain brought into a hand.
    pub fn goes(&mut self, by: &Trs, with: &[bool]) {
        let on = |j: u16| with.get(j as usize).copied().unwrap_or(false);
        match &mut self.kind {
            Kind::Rope { nodes, holder, .. } if on(*holder) => nodes.iter_mut().for_each(|p| *p = by.point(*p)),
            Kind::Sheet { sheet, whole, .. } if sheet.skin.iter().all(|h| on(h[0].0)) => {
                for m in [&mut sheet.mesh, whole] { m.positions = std::sync::Arc::new(m.positions.iter().map(|p| by.point(*p)).collect()) }
            }
            _ => {}
        }
    }
}

#[derive(Debug, Clone, serde::Serialize, serde::Deserialize)]
pub enum Kind {
    Sheet {
        fabric: Fabric,
        /// The cloth at rest and what each of its points hangs on when it is stiff.
        sheet: Box<Figure>,
        /// The cloth as it fell, and which points of the sheet each of its own goes along with, by what share.
        #[serde(with = "crate::shelf::as_mesh")] whole: Mesh,
        thick: f32,
        with: Vec<Vec<(u32, f32)>>,
        /// How far each point may go; 0 where it is held.
        free: Vec<f32>,
        /// Where round it each point is, and how far down, both 0 to 1; `round` when the first meets the last.
        place: Vec<[f32; 2]>,
        round: bool,
        /// It does not go all the way round, as a coat does not: its first and last are far apart along it.
        open: bool,
        /// How long it hangs and how far round it is.
        size: [f32; 2],
        /// It is sewn in folds that go along with the sheet: layers over one place of it all alike.
        folded: bool,
    },
    /// Hair, a strap, a tail: points along its middle, from where it is held, and how thick it is there.
    Rope { nodes: Vec<V3>, thick: Vec<f32>, holder: u16 },
}

/// Bones put in for one thing that swings, from the body out.
#[derive(Debug, Clone, Serialize, serde::Deserialize)]
pub struct Chain {
    pub of: String,
    pub parent: String,
    pub bones: Vec<String>,
    /// How thick what hangs on it is, for a spring bone's own collision, in metres.
    pub radius: f32,
}

/// What came of it.
#[derive(Debug, Clone, Serialize, serde::Deserialize)]
pub struct Said {
    pub of: String,
    pub bones: usize,
    /// How far the skin on the bones is from where the cloth went, in millimetres: on average, and at most.
    pub off_mm: [f32; 2],
    /// The same where it lies on a limb, in clips that take the body down: there it would show.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub on_limbs_mm: Option<[f32; 2]>,
    /// How far the cloth goes from where it would be if it were stiff, at most.
    pub swings_mm: f32,
    /// How far a loop's end was from its start before the two were brought together.
    pub loop_mm: f32,
    /// Of a line of bones, how long it is and how far it swings in each clip, metres: kept on disk with the rest, not for who asks.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub line: Option<(f32, Vec<f32>)>,
    pub ms: f32,
}

/// What the clips of a figure make of everything that swings on it.
#[derive(Debug, Clone, Default, serde::Serialize, serde::Deserialize)]
pub struct Swung {
    pub joints: Vec<Joint>,
    /// The new joints' poses: a clip, a frame.
    pub clips: Vec<Vec<Vec<Trs>>>,
    /// The sheets with their new weights, how much of each point's are new, and how thick they are; 0 for a rope.
    skins: Vec<(Figure, Vec<f32>, f32)>,
    pub chains: Vec<Chain>,
    #[serde(with = "crate::shelf::as_json")] pub said: Vec<Said>,
    /// Of the figure and each of its sparser versions, the faces that would only ever come through.
    pub gone: Vec<Vec<usize>>,
    /// Of which sparser versions ([`super::mend::laid`]).
    pub laid: [u8; 32],
}

// ------------------------------------------------------------------ before it moves

/// A sheet's points about `step` apart, evenly: each stands for those nearest it, and three that
/// meet are a triangle. Gives which points were kept, and by which of them every point goes,
/// measured along the cloth: two sides of a fold are near each other and yet far apart.
fn even(at: &[V3], tris: &[[u32; 3]], step: f32) -> Even {
    let mut near: Vec<Vec<(u32, f32)>> = vec![Vec::new(); at.len()];
    let mut sides: std::collections::HashMap<[u32; 2], u32> = std::collections::HashMap::new();
    for t in tris {
        for k in 0..3 {
            let (a, b) = (t[k], t[(k + 1) % 3]);
            let d = len(sub(at[a as usize], at[b as usize]));
            near[a as usize].push((b, d));
            near[b as usize].push((a, d));
            *sides.entry([a.min(b), a.max(b)]).or_default() += 1;
        }
    }
    let mut rim = vec![false; at.len()];
    sides.iter().filter(|e| *e.1 == 1).for_each(|(e, _)| e.iter().for_each(|v| rim[*v as usize] = true));
    let (mut far, mut of) = (vec![f32::MAX; at.len()], vec![u32::MAX; at.len()]);
    let mut kept: Vec<u32> = Vec::new();
    // Its edge first, so that it keeps its outline.
    for edge in [true, false] {
        for v in (0..at.len()).filter(|v| rim[*v] == edge && !near[*v].is_empty()) {
            if far[v] < step * if edge { 1. } else { 0.9 } { continue }
            let k = kept.len() as u32;
            kept.push(v as u32);
            (far[v], of[v]) = (0., k);
            let mut todo = std::collections::VecDeque::from([v]);
            while let Some(v) = todo.pop_front() {
                for (n, d) in &near[v] {
                    let (n, d) = (*n as usize, far[v] + d);
                    if d < far[n] {
                        (far[n], of[n]) = (d, k);
                        todo.push_back(n);
                    }
                }
            }
        }
    }
    let mut seen = std::collections::HashSet::new();
    let mut with: Vec<Vec<(u32, f32)>> = vec![Vec::new(); at.len()];
    let reach = step * 1.7;
    let mut far = vec![f32::MAX; at.len()];
    for (k, v) in kept.iter().enumerate() {
        let mut todo = std::collections::VecDeque::from([*v as usize]);
        let mut met = vec![*v as usize];
        far[*v as usize] = 0.;
        while let Some(v) = todo.pop_front() {
            for (n, d) in &near[v] {
                let (n, d) = (*n as usize, far[v] + d);
                if d < far[n] && d < reach {
                    if far[n] == f32::MAX { met.push(n) }
                    far[n] = d;
                    todo.push_back(n);
                }
            }
        }
        for m in met {
            with[m].push((k as u32, (1. - far[m] / reach).powi(2)));
            far[m] = f32::MAX;
        }
    }
    with.iter_mut().for_each(|w| { let s = w.iter().map(|x| x.1).sum::<f32>().max(1e-9); w.iter_mut().for_each(|x| x.1 /= s) });
    let out = tris.iter().filter_map(|t| {
        let f = t.map(|v| of[v as usize]);
        if f[0] == f[1] || f[1] == f[2] || f[2] == f[0] { return None }
        let mut s = f;
        s.sort_unstable();
        seen.insert(s).then_some(f)
    }).collect();
    Even { kept, tris: out, with }
}

/// A sheet of few points for one of many.
struct Even {
    kept: Vec<u32>,
    tris: Vec<[u32; 3]>,
    with: Vec<Vec<(u32, f32)>>,
}

/// What a body is to something that swings on it: its outside without the arms (`all` of them, or
/// from the elbow), of few enough triangles to be looked at a hundred times a second.
/// Parts put on the body (those with a number in its `loose` layer) are left out when they are further
/// off than the cloth goes, whole: a gem on a chest is nothing to a panel at the hips, and one moved
/// there would have it swing all over again. `cloth`: its points, and how far each may go.
pub(crate) fn wall(under: &Figure, f: &Figure, all: bool, cloth: &[(V3, f32)]) -> Figure {
    let far = |of: &[u32]| -> Option<Figure> {
        let tris: Vec<[u32; 3]> = under.mesh.tris().collect();
        let mut near = vec![false; of.iter().max().map_or(0, |m| *m as usize + 1)];
        near[0] = true;
        for (t, k) in tris.iter().zip(of) {
            if near[*k as usize] { continue }
            near[*k as usize] = t.iter().any(|v| { let p = under.mesh.positions[*v as usize]; cloth.iter().any(|(q, free)| len(sub(p, *q)) < free * 0.5 + sway::REACH) });
        }
        near.contains(&false).then(|| under.with_faces(|t| near[of[t] as usize]))
    };
    let less = under.mesh.u32s("loose").and_then(far);
    let under = less.as_ref().unwrap_or(under);
    let names: Vec<String> = f.joints.iter().map(|j| super::moved::plain(&j.name)).collect();
    let mut arm = crate::cloth::wear::arm_bones(f, &names);
    if !all {
        arm.iter_mut().zip(&names).for_each(|(a, n)| *a &= !n.starts_with("upperarm"));
    }
    let of_arm = |v: u32| under.skin[v as usize].iter().filter(|(j, _)| arm[*j as usize]).map(|x| x.1).sum::<f32>();
    let seen: std::collections::HashSet<[u32; 3]> = super::dress::seen(under).into_iter().collect();
    // Plates are thin and lie over each other: cloth between an inner side and an outer one is pushed
    // by both, and a cape climbs up her neck. So one skin round all of it, which goes as they go.
    if under.mesh.u32s("plate").is_some_and(|p| p.iter().any(|p| *p > 0)) {
        let tris: Vec<[u32; 3]> = under.mesh.tris().collect();
        let shown = under.with_faces(|t| seen.contains(&tris[t]));
        if let Ok(m) = crate::cloth::wear::wrapped(&shown.mesh.triangulate(), 0., None) {
            let everyone: Vec<Option<u16>> = (0..f.joints.len() as u16).map(Some).collect();
            let skin = super::grow::copied(&m.positions, &shown, &everyone).into_iter().map(|w| super::hang_on(w, 4)).collect();
            return wall(&Figure { mesh: m, skin, joints: under.joints.clone(), ..Default::default() }, f, all, cloth);
        }
    }
    let tris: Vec<[u32; 3]> = under.mesh.tris().collect();
    let own = under.with_faces(|t| seen.contains(&tris[t]) && tris[t].iter().map(|v| of_arm(*v)).sum::<f32>() < 1.5);
    let mut own = Figure { mesh: Mesh::from_triangles(own.mesh.positions.to_vec(), &own.mesh.tris().collect::<Vec<_>>()), skin: own.skin, ..Default::default() };
    if own.mesh.faces() > 9000 {
        own = own.fewer(9000).unwrap_or(own);
    }
    own
}

/// A mesh whose sides below `under` are no longer than `most`: what lies flat at rest is made of few
/// large triangles, and those would show as it folds.
pub fn finer(m: Mesh, most: f32, under: f32) -> Mesh {
    let mut m = m.triangulate();
    for _ in 0..6 {
        let e = relay_mesh::Edges::new(&m);
        let at = &m.positions;
        let long: Vec<bool> = e.verts.iter().map(|v| { let [a, b] = v.map(|v| at[v as usize]); len(sub(a, b)) > most && a[2].min(b[2]) < under }).collect();
        if !long.contains(&true) { break }
        let mut at = at.to_vec();
        let new: Vec<u32> = e.verts.iter().zip(&long).map(|(v, l)| if *l { let [a, b] = v.map(|v| at[v as usize]); at.push(relay_mesh::math::lerp(a, b, 0.5)); at.len() as u32 - 1 } else { u32::MAX }).collect();
        let (mut tris, mut of) = (Vec::new(), Vec::new());
        // Each new corner by the two old ones it is between, the same twice when it is one of them.
        let mut from: Vec<[u32; 2]> = Vec::new();
        for f in 0..m.faces() {
            let o = f as u32 * 3;
            // The corners round the triangle with those put in between them.
            let mut round: Vec<(u32, [u32; 2])> = Vec::with_capacity(6);
            let mut mid = [None; 3];
            for k in 0..3u32 {
                round.push((m.corner_verts[(o + k) as usize], [o + k; 2]));
                let n = new[e.corner_edge[(o + k) as usize] as usize];
                if n != u32::MAX { mid[k as usize] = Some(round.len()); round.push((n, [o + k, o + (k + 1) % 3])) }
            }
            let sets: Vec<[usize; 3]> = match (round.len(), mid) {
                (3, _) => vec![[0, 1, 2]],
                (6, _) => vec![[0, 1, 5], [1, 2, 3], [3, 4, 5], [1, 3, 5]],
                // One side cut: from there to the corner across.
                (4, _) => { let i = mid.iter().flatten().next().copied().unwrap_or(0); vec![[i, (i + 1) % 4, (i + 2) % 4], [i, (i + 2) % 4, (i + 3) % 4]] }
                // Two: the corner between them, and the rest across its shorter way.
                _ => {
                    let c = (0..5).find(|i| round[*i].1[0] == round[*i].1[1] && [1, 4].iter().all(|k| { let r = round[(i + k) % 5].1; r[0] != r[1] })).unwrap_or(0);
                    let p = |k: usize| at[round[(c + k) % 5].0 as usize];
                    let i = |k: usize| (c + k) % 5;
                    let mut s = vec![[i(0), i(1), i(4)]];
                    if len(sub(p(1), p(3))) < len(sub(p(4), p(2))) { s.extend([[i(1), i(2), i(3)], [i(1), i(3), i(4)]]) } else { s.extend([[i(1), i(2), i(4)], [i(2), i(3), i(4)]]) }
                    s
                }
            };
            for s in sets {
                tris.push(s.map(|i| round[i].0));
                from.extend(s.map(|i| round[i].1));
                of.push(f as u32);
            }
        }
        let mut o = Mesh::from_triangles(at, &tris);
        for l in &m.layers {
            let data = match (l.domain, &l.data) {
                (relay_mesh::Domain::Face, d) => d.gather(&of),
                (relay_mesh::Domain::Corner, relay_mesh::Data::V2(v)) => relay_mesh::Data::V2(std::sync::Arc::new(from.iter().map(|[a, b]| std::array::from_fn(|k| (v[*a as usize][k] + v[*b as usize][k]) / 2.)).collect())),
                (relay_mesh::Domain::Corner, d) => d.gather(&from.iter().map(|f| f[0]).collect::<Vec<_>>()),
                (relay_mesh::Domain::Point, relay_mesh::Data::F32(v)) => relay_mesh::Data::F32(std::sync::Arc::new(v.iter().copied().chain(e.verts.iter().zip(&long).filter(|x| *x.1).map(|(p, _)| v[p[0] as usize].min(v[p[1] as usize]))).collect())),
                _ => continue,
            };
            o.set_layer(&l.name, l.domain, data);
        }
        m = o;
    }
    m
}

/// How high a garment starts to hang free: at the hips.
pub fn hips(sewn: &crate::cloth::Sewn, f: &Figure) -> (f32, V3) {
    let g = globals(&f.joints, &f.rest());
    let hips: Vec<V3> = ["thigh_l", "thigh_r"].iter().filter_map(|n| f.joints.iter().position(|j| super::moved::plain(&j.name) == *n)).map(|j| g[j].t).collect();
    let body: Vec<V3> = sewn.points.iter().filter(|p| !p.1).map(|p| p.0).collect();
    let (low, high) = body.iter().fold((f32::MAX, f32::MIN), |(l, h), p| (l.min(p[2]), h.max(p[2])));
    match hips.len() {
        2 => ((hips[0][2] + hips[1][2]) / 2. + ABOVE * big(f), mul(add(hips[0], hips[1]), 0.5)),
        _ => (high - (high - low) * 0.3, mul(body.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / body.len().max(1) as f32)),
    }
}

/// Where round it each point of a garment is, followed along the cloth from its back: of one open at
/// the front the two edges are then its two ends, however they hang over each other. And whether it is open.
fn opened(mut place: Vec<[f32; 2]>, tris: &[[u32; 3]], free: &[f32]) -> (Vec<[f32; 2]>, bool) {
    let near = super::dress::round(tris, place.len());
    let Some(first) = (0..place.len()).filter(|i| free[*i] > 0.).min_by(|a, b| (place[*a][0] - 0.5).abs().total_cmp(&(place[*b][0] - 0.5).abs())) else { return (place, false) };
    let mut met = vec![false; place.len()];
    met[first] = true;
    let mut todo = std::collections::VecDeque::from([first]);
    while let Some(i) = todo.pop_front() {
        for n in near[i].iter().map(|n| *n as usize).filter(|n| free[*n] > 0.) {
            if std::mem::replace(&mut met[n], true) { continue }
            place[n][0] += (place[i][0] - place[n][0]).round();
            todo.push_back(n);
        }
    }
    let shut = tris.iter().any(|t| (0..3).any(|k| { let (a, b) = (t[k] as usize, t[(k + 1) % 3] as usize); free[a] > 0. && free[b] > 0. && (place[a][0] - place[b][0]).abs() > 0.5 }));
    if shut { place.iter_mut().for_each(|p| p[0] = p[0].rem_euclid(1.)) }
    (place, !shut)
}

/// Whether it goes as a garment does, round the body and free from the hips down; what was sewn on a line
/// anywhere else hangs from that.
pub fn falls(s: &crate::cloth::Sewn, f: &Figure) -> bool {
    let Some(r) = &s.ride else { return true };
    let few = few(s, r);
    let top = r.held.iter().map(|v| r.at[*v as usize][2]).fold(f32::MIN, f32::max);
    let low = r.at.iter().map(|p| p[2]).fold(f32::MAX, f32::min);
    let (from, middle) = hips(&few, f);
    let mid = r.held.iter().map(|v| r.at[*v as usize][0]).sum::<f32>() / r.held.len().max(1) as f32;
    r.round && !r.arm && (mid - middle[0]).abs() < 0.03 && top > from - 0.02 && from - low > (ABOVE + 0.08) * big(f)
}

/// Cloth sewn in folds as the sheet they stand on, and those folds on it: the sheet's points are few enough as they are.
fn few(s: &crate::cloth::Sewn, r: &crate::cloth::sew::Ride) -> crate::cloth::Sewn {
    crate::cloth::Sewn { points: r.at.iter().map(|p| (*p, r.arm)).collect(), tris: r.tris.clone(), held: r.held.clone(), fabric: s.fabric, t: s.t, ..Default::default() }
}

fn folds(s: &crate::cloth::Sewn, r: &crate::cloth::sew::Ride) -> (Even, Mesh) {
    let even = Even { kept: (0..r.at.len() as u32).collect(), tris: r.tris.clone(), with: r.with() };
    (even, Mesh::from_triangles(s.points.iter().map(|p| p.0).collect(), &s.tris))
}

/// A garment, by the sheet it fell as and its points' weights. What is under the hips swings.
pub fn garment(name: &str, swing: Swing, fabric: Fabric, sewn: &crate::cloth::Sewn, w: &[Vec<(u16, f32)>], (under, still): (&Figure, &Figure), f: &Figure) -> Result<Sway, String> {
    let is = sewn.ride.is_some();
    let (own, folded) = sewn.ride.as_ref().map(|r| (few(sewn, r), folds(sewn, r))).unzip();
    let sewn = own.as_ref().unwrap_or(sewn);
    let at: Vec<V3> = sewn.points.iter().map(|p| p.0).collect();
    let (from, middle) = hips(sewn, f);
    if ["trousers", "shorts"].contains(&name) {
        return Err(format!("{name} go with the legs in them: nothing of them hangs free to swing"));
    }
    let k = big(f);
    let deep = from - sewn.points.iter().filter(|p| !p.1).map(|p| p.0[2]).fold(f32::MAX, f32::min);
    if deep < (ABOVE + 0.08) * k {
        return Err(format!("the {name} ends at the hips: nothing of it hangs free to swing"));
    }
    let (Even { kept, tris, with }, whole) = match folded { Some(x) => x, None => (even(&at, &sewn.tris, STEP * k), Mesh::from_triangles(at.clone(), &sewn.tris)) };
    let pts: Vec<V3> = kept.iter().map(|v| at[*v as usize]).collect();
    let free: Vec<f32> = kept.iter().map(|v| if sewn.points[*v as usize].1 { 0. } else { { let d = (from - at[*v as usize][2]).max(0.); if d <= 0. { 0. } else { 1e-4 + (d - ABOVE * k + 0.02 * k).max(0.) * 0.8 * swing.amount as f32 } } }).collect();
    let place: Vec<[f32; 2]> = pts.iter().map(|p| [((p[0] - middle[0]).atan2(middle[1] - p[1]) / std::f32::consts::TAU).rem_euclid(1.), ((from - p[2]) / deep).clamp(0., 1.)]).collect();
    let (place, open) = opened(place, &tris, &free);
    let broad = pts.iter().zip(&free).filter(|(_, f)| **f > 0.).map(|(p, _)| (p[0] - middle[0]).hypot(p[1] - middle[1])).fold((0f32, 0f32), |s, x| (s.0 + x, s.1 + 1.));
    // Where it would hang stiffly: by the waist, more so further down. By its own weights alone, which
    // follow the legs as trousers do, the back of a skirt would be taken forward through the body
    // by the leg that steps forward; the legs push it where they go.
    let mut waist: Vec<(u16, f32)> = Vec::new();
    // Of the band just over the hips: the sleeves and the shoulders are held too, and a skirt that hung by those went with the hands.
    let band = |v: u32, wide: f32| { let p = &sewn.points[v as usize]; !p.1 && p.0[2] >= from && p.0[2] < from + wide * k };
    let wide = [0.06, 0.15, f32::MAX].into_iter().find(|w| kept.iter().any(|v| band(*v, *w))).unwrap_or(f32::MAX);
    for v in kept.iter().filter(|v| band(**v, wide)) {
        for (j, x) in &w[*v as usize] {
            match waist.iter_mut().find(|a| a.0 == *j) { Some(a) => a.1 += x, None => waist.push((*j, *x)) }
        }
    }
    let skin: Vec<Hang> = kept.iter().map(|v| {
        let own = &w[*v as usize];
        let s = ((from - at[*v as usize][2]) / (WAIST * k)).clamp(0., 1.) * BY_WAIST;
        if s <= 0. || waist.is_empty() || sewn.points[*v as usize].1 { return hang(own.clone()) }
        let sum = waist.iter().map(|x| x.1).sum::<f32>().max(1e-9);
        let mut all: Vec<(u16, f32)> = own.iter().map(|x| (x.0, x.1 * (1. - s))).collect();
        for (j, x) in &waist {
            match all.iter_mut().find(|a| a.0 == *j) { Some(a) => a.1 += x / sum * s, None => all.push((*j, x / sum * s)) }
        }
        hang_on(all, 4)
    }).collect();
    let reach: Vec<(V3, f32)> = pts.iter().copied().zip(free.iter().copied()).collect();
    Ok(Sway { name: name.into(), swing, kind: Kind::Sheet { fabric, sheet: Box::new(Figure { mesh: Mesh::from_triangles(pts, &tris), skin, ..Default::default() }), whole, thick: sewn.t, with, free, place, round: true, open, size: [deep, broad.0 / broad.1.max(1.) * std::f32::consts::TAU], folded: is }, wall: wall(if still.mesh.faces() > 0 { still } else { under }, f, true, &reach) })
}

/// A cloth held at its pins by a bone, or by the body under them: a cape, a banner, an apron.
pub fn hung(name: &str, swing: Swing, fabric: Fabric, p: &crate::cloth::Sewn, w: &[Vec<(u16, f32)>], under: &Figure, f: &Figure) -> Result<Sway, String> {
    let is = p.ride.is_some();
    let (own, folded) = p.ride.as_ref().map(|r| (few(p, r), folds(p, r))).unzip();
    let p = own.as_ref().unwrap_or(p);
    let at: Vec<V3> = p.points.iter().map(|p| p.0).collect();
    if p.held.is_empty() {
        return Err("cloth swings from where it is pinned: give it pin=\"top\"".into());
    }
    let (Even { mut kept, tris, with }, whole) = match folded { Some(x) => x, None => (even(&at, &p.tris, STEP * big(f)), Mesh::from_triangles(at.clone(), &p.tris)) };
    // Where it is held stays held: the nearest that were kept.
    let mut held: Vec<usize> = p.held.iter().filter_map(|h| (0..kept.len()).min_by(|a, b| len(sub(at[kept[*a] as usize], at[*h as usize])).total_cmp(&len(sub(at[kept[*b] as usize], at[*h as usize]))))).collect();
    held.sort_unstable();
    held.dedup();
    if let ([one], [k]) = (&p.held[..], &held[..]) {
        kept[*k] = *one;
    }
    let pts: Vec<V3> = kept.iter().map(|v| at[*v as usize]).collect();
    // How far along the cloth each is from there.
    let mut far = vec![f32::MAX; pts.len()];
    held.iter().for_each(|h| far[*h] = 0.);
    for _ in 0..200 {
        let mut any = false;
        for t in &tris {
            for k in 0..3 {
                let (a, b) = (t[k] as usize, t[(k + 1) % 3] as usize);
                let d = len(sub(pts[a], pts[b]));
                if far[a] + d < far[b] - 1e-6 { far[b] = far[a] + d; any = true }
                if far[b] + d < far[a] - 1e-6 { far[a] = far[b] + d; any = true }
            }
        }
        if !any { break }
    }
    let long = far.iter().copied().filter(|x| *x < f32::MAX).fold(0.01, f32::max);
    let ends = held.iter().flat_map(|a| held.iter().map(move |b| (*a, *b))).max_by(|a, b| len(sub(pts[a.0], pts[a.1])).total_cmp(&len(sub(pts[b.0], pts[b.1])))).unwrap_or((held[0], held[0]));
    let (o, across) = (pts[ends.0], sub(pts[ends.1], pts[ends.0]));
    let broad = pts.iter().map(|p| dot(sub(*p, o), unit(across))).fold((f32::MAX, f32::MIN), |s, x| (s.0.min(x), s.1.max(x)));
    let place = pts.iter().zip(&far).map(|(p, d)| [if len(across) < 0.02 { 0.5 } else { (dot(sub(*p, o), unit(across)) - broad.0) / (broad.1 - broad.0).max(1e-3) }, (d / long).min(1.)]).collect();
    let free: Vec<f32> = far.iter().map(|d| if *d == f32::MAX { 0. } else { d * 1.33 * swing.amount.max(0.5) as f32 }).collect();
    if free.iter().all(|f| *f <= 0.) {
        return Err("it is held all over, so nothing of it hangs free to swing: pin one side of it only (pin=\"top\"), or leave out swing=".into());
    }
    let skin = kept.iter().map(|v| hang(w[*v as usize].clone())).collect();
    let reach: Vec<(V3, f32)> = pts.iter().copied().zip(free.iter().copied()).collect();
    Ok(Sway { name: name.into(), swing, kind: Kind::Sheet { fabric, sheet: Box::new(Figure { mesh: Mesh::from_triangles(pts, &tris), skin, ..Default::default() }), whole, thick: p.t, with, free, place, round: false, open: true, size: [long, if len(across) < 0.02 { 0. } else { broad.1 - broad.0 }], folded: is }, wall: wall(under, f, false, &reach) })
}

/// A line of bones through points given, how thick what goes by it is at each, over a wall made for all of its kind.
pub(crate) fn line_of(name: &str, swing: Swing, nodes: Vec<V3>, thick: Vec<f32>, holder: u16, wall: Figure) -> Sway {
    Sway { name: name.into(), swing, kind: Kind::Rope { nodes, thick, holder }, wall }
}

/// Anything else that hangs from a bone: its middle, from where it is nearest to that bone or `from`.
pub fn rope(name: &str, swing: Swing, m: &Mesh, holder: u16, from: V3, under: &Figure, f: &Figure) -> Result<Sway, String> {
    let near = |p: V3| len(sub(p, from));
    let (least, most) = m.positions.iter().map(|p| near(*p)).fold((f32::MAX, 0f32), |s, d| (s.0.min(d), s.1.max(d)));
    // How far along it each point is: over its own surface, and where it is in pieces from piece to piece.
    let m = m.weld(1e-4);
    let mut far: Vec<f32> = m.positions.iter().map(|p| if near(*p) < least + (most - least) * 0.08 { near(*p) - least } else { f32::MAX }).collect();
    let mut side: Vec<Vec<(u32, f32)>> = vec![Vec::new(); m.vertices()];
    for t in 0..m.faces() {
        let v = m.face_verts(t);
        for (k, a) in v.iter().enumerate() {
            let b = v[(k + 1) % v.len()];
            let d = len(sub(m.positions[*a as usize], m.positions[b as usize]));
            side[*a as usize].push((b, d));
            side[b as usize].push((*a, d));
        }
    }
    let mut todo: std::collections::VecDeque<usize> = (0..far.len()).filter(|v| far[*v] < f32::MAX).collect();
    loop {
        while let Some(v) = todo.pop_front() {
            for (n, d) in &side[v] {
                if far[v] + d < far[*n as usize] - 1e-6 { far[*n as usize] = far[v] + d; todo.push_back(*n as usize) }
            }
        }
        // The next piece goes on from the point of what is done that it is nearest to.
        let Some((v, d)) = (0..far.len()).filter(|v| far[*v] == f32::MAX).map(|v| (v, (0..far.len()).step_by((far.len() / 400).max(1)).filter(|o| far[*o] < f32::MAX).map(|o| far[o] + len(sub(m.positions[v], m.positions[o]))).fold(f32::MAX, f32::min))).min_by(|a, b| a.1.total_cmp(&b.1)) else { break };
        far[v] = if d < f32::MAX { d } else { 0. };
        todo.push_back(v);
    }
    let long = far.iter().copied().fold(0., f32::max);
    if long < 0.03 {
        return Err(format!("{name} is {:.0} mm long: too short to swing", long * 1000.));
    }
    let n = if swing.bones > 0 { swing.bones as usize } else { ((long / 0.08).round() as usize).clamp(1, 6) };
    let mut sum = vec![([0f32; 3], 0f32); n + 1];
    for (p, d) in m.positions.iter().zip(&far) {
        let k = (d / long * n as f32).round() as usize;
        sum[k.min(n)] = (add(sum[k.min(n)].0, *p), sum[k.min(n)].1 + 1.);
    }
    let mut nodes: Vec<V3> = Vec::new();
    let mut thick = Vec::new();
    for (k, (s, c)) in sum.iter().enumerate().filter(|x| x.1.1 > 0.) {
        let q = mul(*s, 1. / c);
        let own: Vec<f32> = m.positions.iter().zip(&far).filter(|(_, d)| (**d / long * n as f32).round() as usize == k).map(|(p, _)| len(sub(*p, q))).collect();
        nodes.push(q);
        thick.push(own.iter().sum::<f32>() / own.len().max(1) as f32);
    }
    if nodes.len() < 2 {
        return Err(format!("{name} has no length to swing along"));
    }
    let reach: Vec<(V3, f32)> = nodes.iter().scan((nodes[0], 0f32), |s, p| { *s = (*p, s.1 + len(sub(*p, s.0))); Some((*p, s.1 * 1.5)) }).collect();
    Ok(Sway { name: name.into(), swing, kind: Kind::Rope { nodes, thick, holder }, wall: wall(under, f, false, &reach) })
}

/// A bone's thickness as something for cloth to lie on: a capsule from the bone to `to`, metres, in the figure at rest.
#[derive(Debug, Clone, Serialize)]
pub struct Limb {
    pub bone: String,
    pub from: V3,
    pub to: V3,
    pub radius: f32,
}

/// What an engine that moves the chains itself needs to keep them out of: the trunk and the legs,
/// each as thick as the skin on it is.
pub fn limbs(f: &Figure) -> Vec<Limb> {
    let swing = f.mesh.u32s("swing");
    let mut on: Vec<Vec<V3>> = vec![Vec::new(); f.joints.len()];
    let mut met = vec![false; f.skin.len()];
    for t in (0..f.mesh.faces()).filter(|t| swing.is_none_or(|s| s[*t] == 0)) {
        for v in f.mesh.face_verts(t).iter().map(|v| *v as usize) {
            if !std::mem::replace(&mut met[v], true) { on[f.skin[v][0].0 as usize].push(f.mesh.positions[v]) }
        }
    }
    let kept = |n: &str| ["pelvis", "spine", "thigh", "calf"].iter().any(|k| n.starts_with(k)) && !n.contains("twist");
    f.lines(&vec![false; f.joints.len()]).into_iter().filter_map(|(j, l)| {
        let bone = &f.joints[j as usize].name;
        if !kept(&super::moved::plain(bone)) || on[j as usize].len() < 12 { return None }
        // To the child that goes on the way it goes: the longest that is no other limb's start, or the first.
        let next = f.joints.iter().enumerate().filter(|(_, c)| c.parent == Some(j as usize)).position(|(_, c)| ["spine", "neck", "calf", "foot"].iter().any(|k| super::moved::plain(&c.name).starts_with(k))).unwrap_or(0);
        let [from, to] = *l.get(next).or(l.first())?;
        let d = sub(to, from);
        let mut far: Vec<f32> = on[j as usize].iter().map(|p| { let x = (dot(sub(*p, from), d) / dot(d, d).max(1e-9)).clamp(0., 1.); len(sub(*p, add(from, mul(d, x)))) }).collect();
        far.sort_unstable_by(f32::total_cmp);
        let mm = |p: V3| p.map(|x| (x * 1e3).round() / 1e3);
        Some(Limb { bone: bone.clone(), from: mm(from), to: mm(to), radius: (far[far.len() * 3 / 5] * 1e3).round() / 1e3 })
    }).collect()
}

/// How far each line goes in a clip for its length, and as it is, the lines of one groom together and the stillest first; the last is which it was.
fn locks(said: &[Said], clip: usize) -> std::collections::BTreeMap<&str, Vec<(f32, f32, usize)>> {
    let mut of: std::collections::BTreeMap<&str, Vec<(f32, f32, usize)>> = Default::default();
    for (i, s) in said.iter().enumerate() { if let Some((long, by)) = &s.line { if let Some(x) = by.get(clip) { of.entry(&s.of).or_default().push((x / long.max(1e-3), *x, i)) } } }
    of.retain(|_, l| l.len() > 2);
    of.values_mut().for_each(|l| l.sort_by(|a, b| a.0.total_cmp(&b.0)));
    of
}

/// Whether one that goes so far for its length stands out from the usual one.
fn apart(one: f32, usual: f32) -> bool { one >= WILD[0] && one >= 2. * usual }

/// A lock that goes much further in a clip than the rest of the same hair: it stands up out of it like a wing.
pub fn wild(f: &Figure, clip: usize) -> Vec<crate::check::Finding> {
    let mut out = Vec::new();
    for (name, lines) in locks(&f.swung, clip) {
        let (most, mid) = (lines[lines.len() - 1], lines[(lines.len() - 1) / 2]);
        if !apart(most.0, mid.0) { continue }
        out.push(crate::check::Finding {
            check: "swing", severity: if most.0 > WILD[1] { crate::check::Severity::Error } else { crate::check::Severity::Warning },
            message: format!("a lock of the {name} swings {:.0} mm out of place, the others about {:.0}: it stands out of the hair by itself", most.1 * 1e3, mid.1 * 1e3),
            fix: "look at the clip; swing=.4 on the hair holds it closer, swing=False keeps it still".into(), of: vec![name.into()], at: None,
        });
    }
    out
}

// ------------------------------------------------------------------ as it moves

/// Every clip's poses of what swings, and the bones that carry them.
/// `quick`: for a draft, once round a loop and weighed once: it hangs as it will, and its loop may jump a little.
pub fn swung(f: &Figure, sways: &[Sway], clips: &[Clip], kept: &Kept, quick: bool) -> Swung {
    let k = big(f);
    if k == 1. { return swung_at(f, sways, clips, 1., kept, quick) }
    // One much larger than a person is made and moved at a person's size, and brought back.
    let small = |f: &Figure| f.turned(0., 1. / k);
    let of: Vec<Sway> = sways.iter().map(|s| smaller(s, 1. / k)).collect();
    let mut own = small(&Figure { clips: clips.to_vec(), ..f.clone() });
    let clips = std::mem::take(&mut own.clips);
    let mut out = swung_at(&own, &of, &clips, k, kept, quick);
    let grow = |t: &mut Trs| t.t = mul(t.t, k);
    out.joints.iter_mut().for_each(|j| grow(&mut j.rest));
    out.clips.iter_mut().flatten().flatten().for_each(grow);
    for (skin, _, thick) in &mut out.skins {
        skin.mesh.positions = std::sync::Arc::new(skin.mesh.positions.iter().map(|p| mul(*p, k)).collect());
        *thick *= k;
    }
    out.chains.iter_mut().for_each(|c| c.radius *= k);
    let mm = |x: f32| (x * k * 10.).round() / 10.;
    out.said.iter_mut().for_each(|s| { s.off_mm = s.off_mm.map(mm); s.on_limbs_mm = s.on_limbs_mm.map(|o| o.map(mm)); (s.swings_mm, s.loop_mm) = (mm(s.swings_mm), mm(s.loop_mm)); if let Some((l, by)) = &mut s.line { *l *= k; by.iter_mut().for_each(|x| *x *= k) } });
    out
}

/// The same, and a lock that would leap out of its hair, caught on a collar as the head turns, or would never come back to where its loop
/// began, is held closer than the rest: by itself, as one who looked at the clip would hold all of it.
fn swung_at(f: &Figure, sways: &[Sway], clips: &[Clip], k: f32, kept: &Kept, quick: bool) -> Swung {
    let mut out = swung_so(f, sways, clips, k, kept, quick);
    if quick { return out }
    let mut held: Vec<Sway> = Vec::new();
    for _ in 0..CLOSER.1 {
        let mut some = std::collections::BTreeSet::new();
        for c in 0..clips.len() {
            for l in locks(&out.said, c).values() {
                let mid = l[(l.len() - 1) / 2].0;
                some.extend(l.iter().filter(|x| apart(x.0, mid) || out.said[x.2].loop_mm > UNMET).map(|x| x.2));
            }
        }
        if some.is_empty() { break }
        if held.is_empty() { held = sways.to_vec() }
        some.iter().for_each(|i| held[*i].swing.amount *= CLOSER.0);
        out = swung_so(f, &held, clips, k, kept, quick);
    }
    out
}

/// What swings, at another size.
fn smaller(s: &Sway, k: f32) -> Sway {
    let mut s = s.clone();
    let mesh = |m: &mut Mesh| m.positions = std::sync::Arc::new(m.positions.iter().map(|p| mul(*p, k)).collect());
    mesh(&mut s.wall.mesh);
    match &mut s.kind {
        Kind::Sheet { sheet, whole, thick, free, size, .. } => {
            mesh(&mut sheet.mesh);
            mesh(whole);
            *thick *= k;
            free.iter_mut().for_each(|f| *f *= k);
            size.iter_mut().for_each(|f| *f *= k);
        }
        Kind::Rope { nodes, thick, .. } => {
            nodes.iter_mut().for_each(|p| *p = mul(*p, k));
            thick.iter_mut().for_each(|t| *t *= k);
        }
    }
    s
}

/// Whether a clip takes a body down: its hips by more than a quarter of its legs, or a thigh to where a
/// seat has it; or it stands among things. Its cloth then meets the floor and is folded over knees, and
/// is worked out with more care.
pub(super) fn deep(f: &Figure, c: &Clip) -> bool {
    let rest = globals(&f.joints, &f.rest());
    let find = |n: String| f.joints.iter().position(|j| super::moved::plain(&j.name) == n);
    let legs: Vec<[usize; 3]> = ["_l", "_r"].iter().filter_map(|s| Some([find(format!("thigh{s}"))?, find(format!("calf{s}"))?, find(format!("foot{s}"))?])).collect();
    if !c.stage.things.is_empty() { return true }
    let long = legs.first().map_or(1., |[a, b, z]| len(sub(rest[*a].t, rest[*b].t)) + len(sub(rest[*b].t, rest[*z].t)));
    c.frames.iter().step_by(3).any(|p| {
        let g = globals(&f.joints, p);
        legs.iter().any(|[a, b, _]| rest[*a].t[2] - g[*a].t[2] > long * 0.25 || super::math::degrees(between(sub(rest[*b].t, rest[*a].t), sub(g[*b].t, g[*a].t))) > 82.)
    })
}

/// The same for a body `k` times smaller than it is, all as it is told to.
fn swung_so(f: &Figure, sways: &[Sway], clips: &[Clip], k: f32, kept: &Kept, quick: bool) -> Swung {
    let mut clock = crate::now::clock("swing");
    let care = clips.iter().any(|c| deep(f, c));
    let mut out = Swung { clips: clips.iter().map(|c| vec![Vec::new(); c.frames.len()]).collect(), ..Default::default() };
    // Sheets that swung, for those put on over them: where they were made, their triangles facing
    // out, and where they went.
    let mut done: Vec<Done> = Vec::new();
    // The wind of its own way that each goes against, read off its feet.
    let winds: Vec<V3> = clips.par_iter().map(|c| super::motion::stands(f, c, false).1).collect();
    let of_clip: Vec<Key> = clips.par_iter().zip(&winds).map(|(c, w)| clip_key(c, *w)).collect();
    let held = |k: &Key| kept.1.lock().unwrap_or_else(|e| e.into_inner()).get(k);
    for s in sways {
        let t = std::time::Instant::now();
        let own = s.key(&f.joints);
        let keys: Vec<Key> = (0..clips.len()).map(|c| {
            let mut h = blake3::Hasher::new();
            h.update(&own).update(&of_clip[c]).update(&k.to_le_bytes()).update(&[care as u8 + if quick { 2 } else { 0 }]);
            done.iter().for_each(|d| { h.update(&d.keys[c]).update(&d.lift.to_le_bytes()); });
            *h.finalize().as_bytes()
        }).collect();
        let all = { let mut h = blake3::Hasher::new(); keys.iter().for_each(|k| { h.update(k); }); *h.finalize().as_bytes() };
        // What swung before it and is under it, as it went in each clip: it lies on that as on the body.
        let fit = held(&all).unwrap_or_else(|| {
            let runs: Vec<Arc<Run>> = (0..clips.len()).into_par_iter().map(|c| {
                if let Some(r) = kept.0.lock().unwrap_or_else(|e| e.into_inner()).get(&keys[c]) { return r }
                if let Some(r) = kept.2.as_deref().and_then(|d| crate::shelf::words(d, "swings", &keys[c])).and_then(|w| Run::again(&w, clips[c].frames.iter().map(|p| f.moves(p)).collect())) {
                    let r = Arc::new(r);
                    kept.0.lock().unwrap_or_else(|e| e.into_inner()).put(keys[c], r.clone(), r.bytes());
                    return r;
                }
                let from = std::time::Instant::now();
                let over: Vec<Over> = done.iter().map(|d| Over { rest: &d.rest, tris: &d.tris, at: &d.fit.at[c], lift: d.lift }).collect();
                let r = Arc::new(run(f, s, &clips[c], &over, winds[c], k, [care, quick]));
                kept.0.lock().unwrap_or_else(|e| e.into_inner()).put(keys[c], r.clone(), r.bytes());
                kept.3.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
                if let Some(d) = kept.2.as_deref().filter(|_| crate::shelf::long(from)) { crate::shelf::put_words(d, "swings", &keys[c], &r.words()) }
                r
            }).collect();
            clock.at("runs");
            let made = match &s.kind {
                Kind::Sheet { whole, .. } => kept.2.as_deref().and_then(|d| crate::shelf::words(d, "swings", &all)).and_then(|w| Boned::again(&w, whole)).unwrap_or_else(|| {
                    let from = std::time::Instant::now();
                    let b = sheet(f, s, &runs, quick);
                    if let Some(d) = kept.2.as_deref().filter(|_| crate::shelf::long(from)) { crate::shelf::put_words(d, "swings", &all, &b.words()) }
                    b
                }),
                Kind::Rope { .. } => line(f, s, &runs),
            };
            let most = |of: &dyn Fn(&Run) -> f32| runs.iter().map(|r| of(r)).fold(0., f32::max);
            let fit = Arc::new(Fit { swings: runs.iter().map(|r| r.swings).collect(), gap: most(&|r| r.gap), at: runs.iter().map(|r| r.at.clone()).collect(), made });
            kept.1.lock().unwrap_or_else(|e| e.into_inner()).put(all, fit.clone(), fit.bytes());
            fit
        });
        clock.at("its bones");
        let mut made = fit.made.clone();
        // Onto what is there: joints after the figure's own and those of what swung before it.
        let base = f.joints.len() + out.joints.len();
        let mut names: std::collections::HashSet<String> = f.joints.iter().chain(&out.joints).map(|j| j.name.clone()).collect();
        let mut stem = s.name.clone();
        let mut n = 1;
        while names.iter().any(|x| x.starts_with(&format!("{stem}_0"))) { n += 1; stem = format!("{}{n}", s.name); }
        let to = |j: usize| if j < f.joints.len() { j } else { j - f.joints.len() + base };
        for (j, (col, row)) in made.joints.iter_mut().zip(&made.names) {
            j.name = format!("{stem}_{:02}_{:02}", col + 1, row + 1);
            names.insert(j.name.clone());
            j.parent = j.parent.map(to);
        }
        made.skin.skin.iter_mut().flatten().filter(|w| w.1 > 0.).for_each(|w| w.0 = to(w.0 as usize) as u16);
        for col in 0..=made.names.iter().map(|n| n.0).max().unwrap_or(0) {
            let own: Vec<usize> = (0..made.names.len()).filter(|i| made.names[*i].0 == col).collect();
            let Some(p) = own.first().and_then(|i| made.joints[*i].parent) else { continue };
            out.chains.push(Chain { of: s.name.clone(), parent: f.joints.get(p).map(|j| j.name.clone()).unwrap_or_default(), bones: own.iter().map(|i| made.joints[*i].name.clone()).collect(), radius: (made.radius * 1e3).round() / 1e3 });
        }
        for (o, m) in out.clips.iter_mut().zip(made.clips) {
            o.iter_mut().zip(m).for_each(|(o, m)| o.extend(m));
        }
        out.joints.extend(made.joints);
        out.said.push(Said { of: s.name.clone(), bones: made.names.len(), off_mm: made.off.map(|x| (x * 1e4).round() / 10.), on_limbs_mm: made.on.map(|on| on.map(|x| (x * 1e4).round() / 10.)), swings_mm: (fit.swings.iter().copied().fold(0., f32::max) * 1e3).round(), line: match &s.kind { Kind::Rope { nodes, .. } => Some((nodes.windows(2).map(|w| len(sub(w[1], w[0]))).sum(), fit.swings.clone())), _ => None }, loop_mm: (fit.gap * 1e4).round() / 10., ms: t.elapsed().as_secs_f32() * 1e3 });
        out.skins.push((made.skin, made.new, match &s.kind { Kind::Sheet { thick, .. } => *thick, Kind::Rope { .. } => 0. }));
        if let Kind::Sheet { sheet, thick, .. } = &s.kind {
            // Out by its thickness and by how far its finer folds stand off the sheet it swung as.
            done.push(Done { rest: sheet.mesh.positions.to_vec(), tris: outward(&sheet.mesh, &s.wall.mesh), keys, fit, lift: thick + LIFT });
        }
    }
    out
}

/// A sheet's triangles, turned so that they face away from what it lies on.
fn outward(sheet: &Mesh, on: &Mesh) -> Vec<[u32; 3]> {
    let tris: Vec<[u32; 3]> = sheet.tris().collect();
    let tree = relay_mesh::bvh::Bvh::of(on);
    let at = &sheet.positions;
    let out: f32 = tris.iter().filter_map(|t| {
        let [a, b, c] = t.map(|v| at[v as usize]);
        let mid = mul(add(add(a, b), c), 1. / 3.);
        let (_, q, _) = tree.nearest(mid, 0.2)?;
        Some(dot(cross(sub(b, a), sub(c, a)), sub(mid, q)).signum())
    }).sum();
    if out < 0. { tris.into_iter().map(|t| [t[0], t[2], t[1]]).collect() } else { tris }
}

/// A sheet that swung: as it was made, its triangles facing out, where it went in each clip (and what
/// that was worked out from), and how far out it is met.
struct Done { rest: Vec<V3>, tris: Vec<[u32; 3]>, keys: Vec<Key>, fit: Arc<Fit>, lift: f32 }

/// A sheet that swung under another: as it was made, and where it was at each frame of a clip.
struct Over<'a> {
    rest: &'a [V3],
    tris: &'a [[u32; 3]],
    at: &'a [Vec<V3>],
    lift: f32,
}

impl Over<'_> {
    /// Where its outer side is when the sheet is at `at`.
    fn outside(&self, at: Vec<V3>) -> Vec<V3> {
        let mut n = vec![[0f32; 3]; at.len()];
        for t in self.tris {
            let [a, b, c] = t.map(|v| at[v as usize]);
            let d = cross(sub(b, a), sub(c, a));
            t.iter().for_each(|v| n[*v as usize] = add(n[*v as usize], d));
        }
        at.into_iter().zip(n).map(|(p, n)| if dot(n, n) > 0. { add(p, mul(unit(n), self.lift)) } else { p }).collect()
    }
}

impl Swung {
    /// Puts the bones in a figure, or a sparser version of it, and hangs on them what swings.
    pub fn onto(&self, f: &mut Figure) {
        f.joints.extend(self.joints.iter().cloned());
        for (c, own) in f.clips.iter_mut().zip(&self.clips) {
            c.frames.iter_mut().zip(own).for_each(|(f, o)| f.extend(o));
        }
        let Some(of) = f.mesh.u32s("swing").map(<[u32]>::to_vec) else { return };
        let to: Vec<Option<u16>> = (0..f.joints.len()).map(|j| Some(j as u16)).collect();
        let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
        for (k, (skin, new, thick)) in self.skins.iter().enumerate() {
            let on: Vec<[u32; 3]> = tris.iter().zip(&of).filter(|(_, s)| **s == k as u32 + 1).map(|x| *x.0).collect();
            let mut own: Vec<u32> = on.iter().flatten().copied().collect();
            own.sort_unstable();
            own.dedup();
            let at: Vec<V3> = own.iter().map(|v| f.mesh.positions[*v as usize]).collect();
            let own_of = |v: u32| own.binary_search(&v).unwrap_or(0) as u32;
            // Points on the edge of a picture are there twice: one place, one point.
            let mut place: std::collections::HashMap<[u32; 3], u32> = std::collections::HashMap::new();
            let one: Vec<u32> = at.iter().enumerate().map(|(i, p)| *place.entry(p.map(f32::to_bits)).or_insert(i as u32)).collect();
            let m = Mesh::from_triangles(at.clone(), &on.iter().map(|t| t.map(|v| one[own_of(v) as usize])).collect::<Vec<_>>());
            // How much of it swings, by the same way.
            let share = Figure { mesh: skin.mesh.clone(), skin: new.iter().map(|x| hang(vec![(0, *x), (1, 1. - x)])).collect(), ..Default::default() };
            let (got, share) = if *thick > 0. { (super::dress::sewn_on(&m, skin, *thick), super::dress::sewn_on(&m, &share, *thick)) } else { (super::grow::copied(&at, skin, &to), super::grow::copied(&at, &share, &[Some(0), Some(1)])) };
            for ((v, w), s) in own.into_iter().zip(got).zip(share) {
                let v = v as usize;
                let s = s.iter().find(|x| x.0 == 0).map_or(0., |x| x.1).clamp(0., 1.);
                let mut all: Vec<(u16, f32)> = f.skin[v].iter().filter(|x| x.1 > 0.).map(|x| (x.0, x.1 * (1. - s))).collect();
                for (j, x) in w {
                    match all.iter_mut().find(|a| a.0 == j) { Some(a) => a.1 += x * s, None => all.push((j, x * s)) }
                }
                f.skin[v] = hang_on(all.into_iter().filter(|x| x.1 > 0.004).collect(), 4);
            }
        }
        f.chains.extend(self.chains.iter().cloned());
        f.swung.extend(self.said.iter().cloned());
    }
}

/// One clip: where each point went at each frame, and how the body's bones stood.
struct Run {
    at: Arc<Vec<Vec<V3>>>,
    by: Vec<Vec<Xf>>,
    /// What it lay on at each, and how near.
    wall: Vec<Vec<V3>>,
    near: Vec<f64>,
    /// How much each point's place counts at each frame: more where it lies on a limb, which would show through it. None where all count alike.
    counts: Vec<Vec<f32>>,
    /// How high the floor is, for clips that go down to it.
    floor: Option<f64>,
    looped: bool,
    /// Some clip of the figure goes down.
    care: bool,
    /// This one does.
    deep: bool,
    /// How far a loop's end was from its start, and how far it swung.
    gap: f32,
    swings: f32,
}

impl Run {
    /// The same where what lies on a limb may stray too: in the lap it is in the crease that it lies on one.
    fn asks(&self, i: usize) -> [&[f32]; 2] { [self.counts(i), if self.deep { &[] } else { self.counts(i) }] }

    fn counts(&self, i: usize) -> &[f32] { self.counts.get(i).map_or(&[], |c| c) }

    /// All of it to the last bit, but the body's bones: those its clip has.
    fn words(&self) -> Vec<Vec<u32>> {
        let two = |x: f64| { let b = x.to_bits(); [b as u32, (b >> 32) as u32] };
        let places = |all: &[Vec<V3>]| [all.iter().map(|x| x.len() as u32).collect(), all.iter().flatten().flatten().map(|x| x.to_bits()).collect()];
        let ([a, b], [c, d]) = (places(&self.at), places(&self.wall));
        let [lo, hi] = two(self.floor.unwrap_or(0.));
        vec![a, b, c, d, self.near.iter().flat_map(|x| two(*x)).collect(), self.counts.iter().map(|x| x.len() as u32).collect(), self.counts.iter().flatten().map(|x| x.to_bits()).collect(),
            vec![self.floor.is_some() as u32, lo, hi, self.looped as u32, self.care as u32, self.gap.to_bits(), self.swings.to_bits(), self.deep as u32]]
    }

    fn again(w: &[Vec<u32>], by: Vec<Vec<Xf>>) -> Option<Run> {
        let [a, b, c, d, near, many, counts, rest] = w else { return None };
        let f = |x: &u32| f32::from_bits(*x);
        let two = |lo: u32, hi: u32| f64::from_bits(lo as u64 | (hi as u64) << 32);
        let places = |many: &[u32], all: &[u32]| -> Option<Vec<Vec<V3>>> {
            let mut all = all.as_chunks::<3>().0;
            many.iter().map(|n| { let (x, more) = all.split_at_checked(*n as usize)?; all = more; Some(x.iter().map(|p| [f(&p[0]), f(&p[1]), f(&p[2])]).collect()) }).collect()
        };
        let mut left = &counts[..];
        let counts = many.iter().map(|n| { let (x, more) = left.split_at_checked(*n as usize)?; left = more; Some(x.iter().map(f).collect()) }).collect::<Option<Vec<Vec<f32>>>>()?;
        let [has, lo, hi, looped, care, gap, swings, deep] = rest[..] else { return None };
        let at = places(a, b)?;
        if at.len() != by.len() { return None }
        Some(Run { at: Arc::new(at), by, wall: places(c, d)?, near: near.as_chunks::<2>().0.iter().map(|x| two(x[0], x[1])).collect(), counts, floor: (has > 0).then(|| two(lo, hi)), looped: looped > 0, care: care > 0, deep: deep > 0, gap: f(&gap), swings: f(&swings) })
    }

    fn bytes(&self) -> usize {
        (self.at.iter().chain(&self.wall).map(Vec::len).sum::<usize>()) * 12 + self.by.iter().map(Vec::len).sum::<usize>() * size_of::<Xf>() + self.counts.iter().map(Vec::len).sum::<usize>() * 4
    }
}

impl Fit {
    fn bytes(&self) -> usize {
        self.at.iter().flat_map(|a| a.iter()).map(Vec::len).sum::<usize>() * 12 + self.made.clips.iter().flatten().map(Vec::len).sum::<usize>() * size_of::<Trs>() + self.made.skin.mesh.bytes() + self.made.skin.skin.len() * size_of::<Hang>()
    }
}

/// Nothing of `f` but its joints may count here, or [`Kept`] would give what is no longer so.
/// `k`: how many times larger than this the body is; `care`: it goes down in some clip.
fn run(f: &Figure, s: &Sway, c: &Clip, over: &[Over], wind: V3, k: f32, [care, quick]: [bool; 2]) -> Run {
    let per = (if quick { RATE / 2. } else { RATE } / c.fps).round().max(1.) as usize;
    let rate = c.fps * per as f32;
    let n = c.frames.len();
    let last = (n - 1) * per;
    // A clip read from a file does not say it loops; one that ends as it starts does.
    let looped = c.looped || n > 8 && c.frames[0].iter().zip(&c.frames[n - 1]).enumerate().all(|(j, (a, b))| a.r.iter().zip(&b.r).map(|(a, b)| a * b).sum::<f32>().abs() > 0.9998 && (f.joints[j].parent.is_none() || len(sub(a.t, b.t)) < 0.01));
    let by: Vec<Vec<Xf>> = c.frames.iter().map(|p| f.moves(p)).collect();
    let (rest, holds): (Vec<V3>, Vec<Hang>) = match &s.kind {
        Kind::Sheet { sheet, .. } => (sheet.mesh.positions.to_vec(), sheet.skin.clone()),
        Kind::Rope { nodes, holder, .. } => (nodes.clone(), vec![hang(vec![(*holder, 1.)]); nodes.len()]),
    };
    let holder = holds.iter().max_by(|a, b| a[0].1.total_cmp(&b[0].1)).map_or(0, |h| h[0].0) as usize;
    let rope = matches!(s.kind, Kind::Rope { .. });
    let moment = |pose: &[Trs]| -> sway::Moment {
        let by = f.moves(pose);
        let to = |at: &[V3], skin: &[Hang]| at.iter().zip(skin).map(|(p, h)| blend(&by, h).point(*p)).collect();
        // A rope lies at rest as it was made; its weight is felt as its holder leans.
        let down = [0., 0., -9.81 / k];
        let lean = |v: V3| { let m = by[holder]; sub(m.point(v), m.point([0.; 3])) };
        sway::Moment { stiff: to(&rest, &holds), wall: to(&s.wall.mesh.positions, &s.wall.skin), down: wide(if rope { sub(down, lean(down)) } else { down }) }
    };
    // What swung under it, where it was between two frames, or on the way from rest into the first.
    let under = |m: &mut sway::Moment, frame: f32, from_rest: Option<f32>| for o in over {
        let pick = |k: usize| &o.at[k.min(o.at.len() - 1)];
        let at: Vec<V3> = match from_rest {
            Some(x) => o.rest.iter().zip(pick(0)).map(|(a, b)| relay_mesh::math::lerp(*a, *b, x)).collect(),
            None => { let (k, x) = (frame.floor() as usize, frame.fract()); pick(k).iter().zip(pick(k + 1)).map(|(a, b)| relay_mesh::math::lerp(*a, *b, x)).collect() }
        };
        m.wall.extend(o.outside(at));
    };
    // What stands round it in the clip, which does not move.
    let round: Vec<V3> = if care { c.stage.things.iter().flat_map(|t| t.mesh.positions.iter().map(|p| mul(*p, 1. / k)).collect::<Vec<_>>()).collect() } else { Vec::new() };
    let under = |m: &mut sway::Moment, frame: f32, from_rest: Option<f32>| { under(m, frame, from_rest); m.wall.extend(&round) };
    let own: Vec<sway::Moment> = (0..=last).into_par_iter().map(|i| { let mut m = moment(&c.at(i as f32 / rate)); under(&mut m, i as f32 / per as f32, None); m }).collect();
    let still = f.rest();
    // From how it hangs at rest into the first pose, and a while there.
    let (into, wait) = ((rate * if care { 1.2 } else { 0.5 }) as usize, (rate * if looped { 0.1 } else if care { 1.4 } else { 0.8 }) as usize);
    let first = |into: usize| -> Vec<sway::Moment> { (0..=into).into_par_iter().map(|i| { let x = i as f32 / into as f32; let x = x * x * (3. - 2. * x); let mut m = moment(&still.iter().zip(&c.frames[0]).map(|(a, b)| a.mix(b, x)).collect::<Vec<_>>()); under(&mut m, 0., Some(x)); m }).collect() };
    let body = match &s.kind {
        Kind::Sheet { fabric, sheet, .. } => {
            let tris: Vec<[u32; 3]> = sheet.mesh.tris().collect();
            let sides = tris.iter().map(|t| std::array::from_fn(|k| len(sub(rest[t[k] as usize], rest[t[(k + 1) % 3] as usize])) as f64)).collect();
            Pattern { at: rest.iter().map(|p| wide(*p)).collect(), flat: vec![[[0.; 2]; 3]; tris.len()], tris, sides: Some(sides), ..Default::default() }.body(&Fabric { bend: fabric.bend * STIFF, ..*fabric }, STEP as f64, 0.)
        }
        Kind::Rope { .. } => crate::cloth::solve::Body { ties: (1..rest.len()).map(|i| Tie { v: [i as u32 - 1, i as u32], rest: len(sub(rest[i], rest[i - 1])) as f64, k: 1e6 }).collect(), mass: vec![0.05; rest.len()], ..Default::default() },
    };
    let amount = s.swing.amount;
    let along: Vec<f32> = rest.windows(2).scan(0., |s, w| { *s += len(sub(w[1], w[0])); Some(*s) }).collect();
    let free: Vec<f64> = match &s.kind {
        // A knee that comes up goes further from where the cloth would hang than the cloth is let go for a
        // walk: held to that it would be drawn into the knee.
        Kind::Sheet { free, .. } => free.iter().map(|x| *x as f64 * if care { 2. } else { 1. }).collect(),
        Kind::Rope { .. } => std::iter::once(0.).chain(along.iter().map(|d| *d as f64 * 1.5)).collect(),
    };
    // As near to what it lies on as it was at rest.
    // The body's faces, then those of each sheet under it, by where each point is in a moment's wall.
    let mut tris: Vec<[u32; 3]> = s.wall.mesh.tris().collect();
    let mut made: Vec<V3> = s.wall.mesh.positions.to_vec();
    for o in over {
        let base = made.len() as u32;
        tris.extend(o.tris.iter().map(|t| t.map(|v| v + base)));
        made.extend(o.outside(o.rest.to_vec()));
    }
    if care {
        let mut base = made.len() as u32;
        for t in &c.stage.things {
            tris.extend(t.mesh.tris().map(|t| t.map(|v| v + base)));
            base += t.mesh.vertices() as u32;
        }
        made.extend(&round);
    }
    let tree = relay_mesh::bvh::Bvh::new(tris.iter().map(|t| t.map(|v| made[v as usize])).collect());
    let gap: Vec<f64> = rest.iter().enumerate().map(|(i, p)| {
        let own = match &s.kind { Kind::Sheet { .. } => 0.009, Kind::Rope { thick, .. } => thick[i] };
        let Some((d, q, t)) = tree.nearest(*p, own) else {
            // A lock that goes under a hood is further in than it is thick: there it stays, and is not driven out through the cloth. In is where
            // most ways out come to a back.
            let back = |way: V3| tree.ray(*p, way, 0.6).is_some_and(|h| { let [a, b, c] = tree.triangles()[h.tri as usize]; dot(cross(sub(b, a), sub(c, a)), way) > 0. });
            let ways = [[1., 0., 0.], [-1., 0., 0.], [0., 1., 0.], [0., -1., 0.], [0., 0., 1.], [0., 0., -1.]];
            let deep = if rope && ways.into_iter().filter(|w| back(*w)).count() > 3 { tree.nearest(*p, sway::REACH).map(|n| -n.0 as f64) } else { None };
            return deep.unwrap_or(own as f64);
        };
        let [a, b, c] = tree.triangles()[t as usize];
        // Folded over a knee, cloth as near the skin as it may be at rest would show it between its points.
        let least = if care && !rope { 0.007 } else { 0.002 };
        if dot(sub(*p, q), cross(sub(b, a), sub(c, a))) > 0. { d.max(least) as f64 } else if rope { -d as f64 } else if care { least as f64 } else { 0.002 }
    }).collect();
    // A chain goes through the air for long; a broad thing on a line of bones (a tabard, a banner) is slowed by it as cloth is.
    let air = match &s.kind { Kind::Sheet { .. } => 4., Kind::Rope { thick, .. } => 1.5 + 30. * (thick.iter().sum::<f32>() / thick.len().max(1) as f32 - 0.02).clamp(0., 0.1) as f64 };
    // What is stiffer than its cloth is drawn back to how it was made.
    let (back, spring) = if rope { (0., 40. / amount) } else if amount < 1. { ((1. / amount - 1.) * 10., 0.) } else { (0., 0.) };
    let loose = sway::Loose { body: &body, free: &free, back, spring, gap: &gap, wall: &tris, wind: [(wind[0] / k) as f64, (wind[1] / k) as f64, 0.], floor: c.stage.floor.filter(|_| care).map(|z| (z / k) as f64), care, blow: k as f64, air, rate: rate as f64, steps: if quick { 8 } else { 5 } };
    let settled = |into: usize| -> (Vec<V>, Vec<V>) {
        let first = first(into);
        let mut x: Vec<V> = first[0].stiff.iter().map(|p| wide(*p)).collect();
        let mut v: Vec<V> = vec![[0.; 3]; x.len()];
        let mut before: Vec<&sway::Moment> = first.iter().collect();
        before.extend((0..wait).map(|_| &own[0]));
        before.push(&own[0]);
        sway::sway(&loose, &mut x, &mut v, &before);
        (x, v)
    };
    let (mut x, mut v) = settled(into);
    // The lowest points of a sheet, and how high it is.
    let (low, high): (Vec<usize>, f32) = {
        let (lo, hi) = rest.iter().fold((f32::MAX, f32::MIN), |(l, h), p| (l.min(p[2]), h.max(p[2])));
        ((0..rest.len()).filter(|i| free[*i] > 0. && rest[*i][2] < lo + 0.15 * (hi - lo)).collect(), (hi - lo).max(0.05))
    };
    if !rope {
        // A cape that a shoulder plate threw over the other shoulder as the arm came down lies there for good: how far its lowest points are
        // up from where it would hang, of how high it is. Brought there slower it hangs, and of all tries the one that hangs best is it.
        let up = |x: &[V]| low.iter().map(|i| x[*i][2] as f32 - own[0].stiff[*i][2]).sum::<f32>() / low.len().max(1) as f32 / high;
        let mut least = up(&x);
        for slower in [2, 4] {
            if least < THROWN { break }
            let (a, b) = settled(into * slower);
            if up(&a) < least { least = up(&a); (x, v) = (a, b) }
        }
    }
    let all: Vec<&sway::Moment> = own.iter().collect();
    let mut at = sway::sway(&loose, &mut x, &mut v, &all);
    let mut gap = 0f32;
    if quick && looped && last > 0 {
        // The second time round, as it goes on from the first; its end does not quite meet its start.
        let gone = crate::cloth::solve::sub(wide(own[last].stiff[0]), wide(own[0].stiff[0]));
        if len64(gone) > 0.05 { x.iter_mut().for_each(|p| *p = [p[0] - gone[0], p[1] - gone[1], p[2]]) }
        at = sway::sway(&loose, &mut x, &mut v, &all);
    } else if looped && last > 0 {
        // Round and round until it comes back to where it was; what is left is spread over the loop.
        let went = |a: &[V], b: &[V]| (a.iter().zip(b).map(|(a, b)| { let d = len64(crate::cloth::solve::sub(*a, *b)); d * d }).sum::<f64>() / a.len() as f64).sqrt() as f32;
        // One that goes somewhere starts again from where it began.
        let gone = crate::cloth::solve::sub(wide(own[last].stiff[0]), wide(own[0].stiff[0]));
        let gone = if len64(gone) > 0.05 { [gone[0], gone[1], 0.] } else { [0.; 3] };
        let most = ((8. / c.length().max(0.2)).ceil() as usize).clamp(3, 12);
        let back = |x: &mut [V]| x.iter_mut().for_each(|p| *p = crate::cloth::solve::sub(*p, gone));
        // The time round before this one, when this one went on from where it ended.
        let mut before: Option<Vec<Vec<V>>> = None;
        let mut mixed = false;
        for k in 0..most {
            back(&mut x);
            let from: Vec<(V, V)> = x.iter().copied().zip(v.iter().copied()).collect();
            let was = std::mem::replace(&mut at, sway::sway(&loose, &mut x, &mut v, &all));
            before = (!mixed).then_some(was);
            gap = went(&at[last], &from.iter().map(|p| crate::cloth::solve::add(p.0, gone)).collect::<Vec<_>>());
            if gap < 0.002 || k + 1 == most { break }
            // What swings one way in one round and the other way in the next never meets itself; from between the two it does.
            if k > 1 {
                let half = |a: &mut V, b: V| *a = std::array::from_fn(|i| (a[i] + b[i]) / 2.);
                x.iter_mut().zip(&from).for_each(|(a, b)| half(a, crate::cloth::solve::add(b.0, gone)));
                v.iter_mut().zip(&from).for_each(|(a, b)| half(a, b.1));
                mixed = true;
            }
        }
        // The end of one time round is the start of the next: two of them, one going over into the other.
        let next = match before {
            Some(before) => std::mem::replace(&mut at, before),
            None => { back(&mut x); sway::sway(&loose, &mut x, &mut v, &all) }
        };
        at = (0..=last).map(|i| {
            let s = i as f64 / last as f64;
            let s = s * s * (3. - 2. * s);
            next[i].iter().zip(&at[i]).map(|(a, b)| std::array::from_fn(|k| a[k] + (b[k] - a[k]) * s)).collect()
        }).collect();
    }
    if looped && last > 0 {
        // What a collar puts out of its way in the one moment and not in the next is shown elsewhere in the last than in the first, though it swung
        // round: the last of the loop goes over to where the first is.
        let gone = crate::cloth::solve::sub(wide(own[last].stiff[0]), wide(own[0].stiff[0]));
        let gone = if len64(gone) > 0.05 { [gone[0], gone[1], 0.] } else { [0.; 3] };
        let left: Vec<V> = at[0].iter().zip(&at[last]).map(|(a, b)| crate::cloth::solve::sub(crate::cloth::solve::add(*a, gone), *b)).collect();
        let m = ((rate * 0.4) as usize).clamp(1, last);
        for i in last - m..=last {
            let s = (i + m - last) as f64 / m as f64;
            let s = s * s * (3. - 2. * s);
            at[i].iter_mut().zip(&left).for_each(|(x, d)| *x = std::array::from_fn(|k| x[k] + d[k] * s));
        }
    }
    let at: Vec<Vec<V3>> = at.into_iter().step_by(per).map(|x| x.into_iter().map(narrow).collect()).collect();
    if !rope && !care && s.swing.amount > 0.3 {
        // Thrown over a shoulder in the clip itself, it stays up for all of it: held closer it hangs.
        let thrown = |x: &mut dyn Iterator<Item = f32>| { let (n, all) = x.fold((0., 0.), |(n, all), x| (n + 1., all + x)); all / f32::max(n, 1.) };
        let up = |at: &[Vec<V3>], stiff: &dyn Fn(usize) -> Vec<V3>| thrown(&mut at.iter().enumerate().step_by(4).flat_map(|(i, x)| { let o = stiff(i); low.iter().map(|k| x[*k][2] - o[*k][2]).collect::<Vec<_>>() })) / high;
        let stiff = |i: usize| own[(i * per).min(last)].stiff.clone();
        let was = up(&at, &stiff);
        if was > THROWN {
            let closer = Sway { swing: Swing { amount: s.swing.amount * CLOSER.0, ..s.swing }, ..s.clone() };
            let r = run(f, &closer, c, over, wind, k, [care, quick]);
            if up(&r.at, &stiff) < was { return r }
        }
    }
    let swings = at.iter().zip(own.iter().step_by(per)).flat_map(|(a, o)| a.iter().zip(&o.stiff).map(|(a, b)| len(sub(*a, *b)))).fold(0., f32::max);
    let (near, floor) = (loose.gap.to_vec(), loose.floor);
    let wall: Vec<Vec<V3>> = own.into_iter().step_by(per).map(|o| o.wall).collect();
    let counts = if rope { Vec::new() } else {
        at.par_chunks(24).zip(wall.par_chunks(24)).flat_map_iter(|(at, wall)| {
            let mut under = sway::Wall::new(&wall[0], &tris);
            at.iter().zip(wall).map(|(x, wall)| {
                under.goes(wall);
                x.iter().map(|p| if care && under.pinched(*p) { 0.04 } else { under.far(*p, 0.06).map_or(1., |d| 1. + 7. * (-(d / 0.02).powi(2)).exp()) }).collect()
            }).collect::<Vec<_>>()
        }).collect()
    };
    Run { at: Arc::new(at), by, wall, near, counts, floor, looped, care, deep: deep(f, c), gap, swings }
}

/// The bones of one thing that swings, their parents counted from the figure's own on.
#[derive(Clone)]
struct Boned {
    joints: Vec<Joint>,
    names: Vec<(usize, usize)>,
    clips: Vec<Vec<Vec<Trs>>>,
    skin: Figure,
    new: Vec<f32>,
    off: [f32; 2],
    /// The same where it lies on limbs.
    on: Option<[f32; 2]>,
    radius: f32,
}

impl Boned {
    /// All of it to the last bit, but the sheet itself and the bones' names, which are given where they are put in.
    fn words(&self) -> Vec<Vec<u32>> {
        let all = |t: &Trs| t.t.into_iter().chain(t.r).chain(t.s).map(f32::to_bits).collect::<Vec<_>>();
        let (off, on) = (self.off.map(f32::to_bits), self.on.unwrap_or_default().map(f32::to_bits));
        vec![
            self.joints.iter().flat_map(|j| std::iter::once(j.parent.map_or(0, |p| p as u32 + 1)).chain(all(&j.rest))).collect(),
            self.names.iter().flat_map(|n| [n.0 as u32, n.1 as u32]).collect(),
            self.clips.iter().map(|c| c.len() as u32).collect(),
            self.clips.iter().flatten().flatten().flat_map(all).collect(),
            self.skin.skin.iter().flatten().flat_map(|(j, x)| [*j as u32, x.to_bits()]).collect(),
            self.new.iter().map(|x| x.to_bits()).collect(),
            vec![off[0], off[1], self.on.is_some() as u32, on[0], on[1], self.radius.to_bits()],
        ]
    }

    /// The same read back, for the sheet it was fitted to. None when it is not whole.
    fn again(w: &[Vec<u32>], whole: &Mesh) -> Option<Boned> {
        let [joints, names, counts, clips, skin, new, rest] = w else { return None };
        let f = |x: u32| f32::from_bits(x);
        let trs = |w: &[u32; 10]| Trs { t: [f(w[0]), f(w[1]), f(w[2])], r: [f(w[3]), f(w[4]), f(w[5]), f(w[6])], s: [f(w[7]), f(w[8]), f(w[9])] };
        let joints: Vec<Joint> = joints.as_chunks::<11>().0.iter().map(|w| Some(Joint { name: String::new(), parent: w[0].checked_sub(1).map(|p| p as usize), rest: trs(w[1..].try_into().ok()?) })).collect::<Option<_>>()?;
        let names: Vec<(usize, usize)> = names.as_chunks::<2>().0.iter().map(|n| (n[0] as usize, n[1] as usize)).collect();
        let mut poses = clips.as_chunks::<10>().0.chunks_exact(joints.len().max(1));
        let clips: Vec<Vec<Vec<Trs>>> = counts.iter().map(|n| (0..*n).map(|_| Some(poses.next()?.iter().map(trs).collect())).collect::<Option<_>>()).collect::<Option<_>>()?;
        let skin: Vec<Hang> = skin.as_chunks::<2>().0.as_chunks::<{ super::HANGS }>().0.iter().map(|h| h.map(|[j, x]| (j as u16, f(x)))).collect();
        let [a, b, on, c, d, radius] = rest[..] else { return None };
        if names.len() != joints.len() || skin.len() != whole.vertices() || new.len() != skin.len() { return None }
        Some(Boned { joints, names, clips, skin: Figure { mesh: whole.clone(), skin, ..Default::default() }, new: new.iter().map(|x| f(*x)).collect(), off: [f(a), f(b)], on: (on > 0).then(|| [f(c), f(d)]), radius: f(radius) })
    }
}

/// The new bones' places from their parents', whose moves are the body's or among their own.
fn local(f: &Figure, rest: &[Trs], joints: &[Joint], spots: &[Trs], by: &[Xf], own: &[Trs]) -> Vec<Trs> {
    let g: Vec<Trs> = own.iter().zip(spots).map(|(m, s)| m.then(s)).collect();
    joints.iter().zip(&g).map(|(j, g0)| {
        let p = j.parent.unwrap_or(0);
        if p < f.joints.len() { g0.from(&Trs::of(&by[p].then_after(&rest[p].xf()))) } else { g0.from(&g[p - f.joints.len()]) }
    }).collect()
}

/// A rope's bones: one from each of its points to the next.
fn line(f: &Figure, s: &Sway, runs: &[Arc<Run>]) -> Boned {
    let Kind::Rope { nodes, thick, holder } = &s.kind else { unreachable!("only a rope") };
    let n = nodes.len() - 1;
    let rest = globals(&f.joints, &f.rest());
    let spots: Vec<Trs> = nodes[..n].iter().map(|p| Trs::at(*p)).collect();
    let joints: Vec<Joint> = (0..n).map(|k| Joint { name: String::new(), parent: Some(if k == 0 { *holder as usize } else { f.joints.len() + k - 1 }), rest: if k == 0 { spots[0].from(&rest[*holder as usize]) } else { spots[k].from(&spots[k - 1]) } }).collect();
    let clips = runs.iter().map(|r| r.at.iter().zip(&r.by).map(|(x, by)| {
        let mut q = Trs::of(&by[*holder as usize]).r;
        let own: Vec<Trs> = (0..n).map(|k| {
            let was = turn(q, sub(nodes[k + 1], nodes[k]));
            q = norm(qmul(between(was, sub(x[k + 1], x[k])), q));
            Trs { t: sub(x[k], turn(q, nodes[k])), r: q, s: [1.; 3] }
        }).collect();
        local(f, &rest, &joints, &spots, by, &own)
    }).collect()).collect();
    // A thin strip along it, each end's points on both its bones, to copy weights from.
    let mut at = Vec::new();
    let mut skin = Vec::new();
    let mut tris = Vec::new();
    let own = |k: usize| (f.joints.len() + k) as u16;
    for (k, w) in nodes.windows(2).enumerate() {
        for (i, x) in [0., 0.25, 0.75, 1.].into_iter().enumerate() {
            let d = unit(sub(w[1], w[0]));
            let aside = mul(unit(cross(d, if d[0].abs() < 0.7 { [1., 0., 0.] } else { [0., 1., 0.] })), 5e-4);
            for q in [aside, mul(aside, -1.)] {
                at.push(add(relay_mesh::math::lerp(w[0], w[1], x), q));
                skin.push(hang(match i { 0 if k > 0 => vec![(own(k - 1), 0.5), (own(k), 0.5)], 3 if k + 1 < n => vec![(own(k), 0.5), (own(k + 1), 0.5)], _ => vec![(own(k), 1.)] }));
            }
        }
        let o = k as u32 * 8;
        tris.extend([0, 2, 4].into_iter().flat_map(|i| [[o + i, o + i + 1, o + i + 2], [o + i + 1, o + i + 3, o + i + 2]]));
    }
    // Its very end stays where it is fixed.
    let new = (0..at.len()).map(|i| if i < 2 { 0. } else { 1. }).collect();
    Boned { joints, names: (0..n).map(|k| (0, k)).collect(), clips, skin: Figure { mesh: Mesh::from_triangles(at, &tris), skin, ..Default::default() }, new, off: [0.; 2], on: None, radius: thick.iter().sum::<f32>() / thick.len() as f32 }
}

/// The turn that takes `a`, a sum of outer products, nearest to one (Mueller 2016), from a guess.
fn turned(a: &[[f64; 3]; 3], from: Q) -> Q {
    let mut q = from.map(|x| x as f64);
    let cross = |a: [f64; 3], b: [f64; 3]| [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
    for _ in 0..30 {
        let r = rows(q);
        let (mut w, mut d) = ([0f64; 3], 0f64);
        for k in 0..3 {
            let (c, e) = ([r[0][k], r[1][k], r[2][k]], [a[0][k], a[1][k], a[2][k]]);
            let x = cross(c, e);
            (0..3).for_each(|i| w[i] += x[i]);
            d += c[0] * e[0] + c[1] * e[1] + c[2] * e[2];
        }
        let by = w.map(|x| x / (d.abs() + 1e-12));
        let l = (by[0] * by[0] + by[1] * by[1] + by[2] * by[2]).sqrt();
        if l < 1e-7 { break }
        let (s, c) = (l / 2.).sin_cos();
        let t = [by[0] / l * s, by[1] / l * s, by[2] / l * s, c];
        q = [t[3] * q[0] + t[0] * q[3] + t[1] * q[2] - t[2] * q[1], t[3] * q[1] - t[0] * q[2] + t[1] * q[3] + t[2] * q[0], t[3] * q[2] + t[0] * q[1] - t[1] * q[0] + t[2] * q[3], t[3] * q[3] - t[0] * q[0] - t[1] * q[1] - t[2] * q[2]];
        let l = q.iter().map(|x| x * x).sum::<f64>().sqrt();
        q = q.map(|x| x / l);
    }
    q.map(|x| x as f32)
}

fn rows(q: [f64; 4]) -> [[f64; 3]; 3] {
    let [x, y, z, w] = q;
    [[1. - 2. * (y * y + z * z), 2. * (x * y - z * w), 2. * (x * z + y * w)], [2. * (x * y + z * w), 1. - 2. * (x * x + z * z), 2. * (y * z - x * w)], [2. * (x * z - y * w), 2. * (y * z + x * w), 1. - 2. * (x * x + y * y)]]
}

/// How much each point has a say in where the bones go: one far from where the rest have it is in a fold
/// that no bone is for, and the bones would draw a spike out of the cloth after it.
/// What lies on a limb is asked for all the same, or the limb would come through.
fn strays(now: &[V3], x: &[V3], limbs: &[f32]) -> Vec<f32> {
    let far: Vec<f32> = now.iter().zip(x).map(|(a, b)| { let d = sub(*a, *b); dot(d, d) }).collect();
    let usual = (far.iter().sum::<f32>() / far.len().max(1) as f32 * 6.).max(0.02 * 0.02);
    far.into_iter().enumerate().map(|(i, d)| if limbs.get(i).is_some_and(|c| *c > 2.) { 1. } else { 1. / (1. + d / usual) }).collect()
}

/// A sheet's points and the bones they may hang on, being fitted.
struct Fitted {
    /// Each bone's middle, the one it hangs from, and the points on it with their shares.
    middle: Vec<V3>,
    above: Vec<Option<usize>>,
    w: Vec<Vec<(u16, f32)>>,
    body: usize,
}

impl Fitted {
    /// The bones' moves that bring the points nearest to `x`, a few times over from `own`.
    /// `counts`: how much each point does, all alike when empty.
    #[allow(clippy::too_many_arguments)]
    fn solve(&self, rest: &[V3], x: &[V3], by: &[Xf], holder: usize, own: &mut [Trs], times: usize, [counts, limbs]: [&[f32]; 2]) {
        let much = |i: usize| counts.get(i).copied().unwrap_or(1.);
        let mut on: Vec<Vec<(usize, f32)>> = vec![Vec::new(); own.len()];
        for (i, w) in self.w.iter().enumerate() {
            w.iter().filter(|(b, _)| *b as usize >= self.body).for_each(|(b, k)| on[*b as usize - self.body].push((i, *k)));
        }
        let mut now: Vec<V3> = rest.iter().zip(&self.w).map(|(p, w)| w.iter().fold([0.; 3], |s, (b, k)| add(s, mul(if (*b as usize) < self.body { by[*b as usize].point(*p) } else { own[*b as usize - self.body].point(*p) }, *k)))).collect();
        for _ in 0..times {
            let alike = strays(&now, x, limbs);
            let much = |i: usize| much(i) * alike[i];
            for b in 0..own.len() {
                let was = own[b];
                let above = self.above[b].map_or_else(|| Trs::of(&by[holder]), |a| own[a]);
                // Held a little to what it hangs from, for one with hardly any points on it.
                let c = self.middle[b];
                let sum: f32 = on[b].iter().map(|(i, k)| (k + ALONE) * k * much(*i)).sum();
                let hold = sum * 0.01 + 1e-3;
                let (mut p0, mut q0) = (mul(c, hold), mul(above.point(c), hold));
                let goal: Vec<V3> = on[b].iter().map(|(i, k)| add(sub(x[*i], now[*i]), mul(was.point(rest[*i]), *k))).collect();
                for ((i, k), g) in on[b].iter().zip(&goal) {
                    p0 = add(p0, mul(rest[*i], (k + ALONE) * k * much(*i)));
                    q0 = add(q0, mul(add(*g, mul(x[*i], ALONE)), *k * much(*i)));
                }
                (p0, q0) = (mul(p0, 1. / (sum + hold)), mul(q0, 1. / (sum + hold)));
                let mut a = [[0f64; 3]; 3];
                let mut put = |p: V3, q: V3| (0..3).for_each(|r| (0..3).for_each(|c| a[r][c] += q[r] as f64 * p[c] as f64));
                for ((i, k), g) in on[b].iter().zip(&goal) {
                    put(mul(sub(rest[*i], p0), *k * much(*i)), sub(add(*g, mul(x[*i], ALONE)), mul(q0, k + ALONE)));
                }
                for e in [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]] {
                    let e = mul(e, 0.06 * hold.sqrt());
                    put(e, turn(above.r, e));
                }
                let r = turned(&a, was.r);
                let new = Trs { t: sub(q0, turn(r, p0)), r, s: [1.; 3] };
                for (i, k) in &on[b] {
                    now[*i] = add(now[*i], mul(sub(new.point(rest[*i]), was.point(rest[*i])), *k));
                }
                own[b] = new;
            }
        }
    }

    fn at(&self, rest: &[V3], by: &[Xf], own: &[Trs]) -> Vec<V3> {
        rest.par_iter().zip(&self.w).with_min_len(1024).map(|(p, w)| w.iter().fold([0.; 3], |s, (b, k)| add(s, mul(if (*b as usize) < self.body { by[*b as usize].point(*p) } else { own[*b as usize - self.body].point(*p) }, *k)))).collect()
    }
}

fn sheet(f: &Figure, s: &Sway, runs: &[Arc<Run>], quick: bool) -> Boned {
    let Kind::Sheet { sheet, place, free, round, open, size, .. } = &s.kind else { unreachable!("only a sheet") };
    // Folded over knees and lying on a floor it takes more of them.
    let care = runs.iter().any(|r| r.care);
    let most = if s.swing.bones > 0 { s.swing.bones as usize } else if care { DEEP_BONES } else { BONES };
    // Few bones first, then more until it is near enough.
    let rows = |step: f32| ((size[0] / step).round() as usize).clamp(1, 5);
    let cols = |step: f32| if *round { ((size[1] / step).round() as usize).clamp(4, 24) } else { ((size[1] / step).round() as usize).clamp(1, 12) };
    let steps: &[(f32, f32)] = if care { &[(0.14, 0.24), (0.1, 0.16)] } else { &[(0.22, 0.24), (0.14, 0.24), (0.1, 0.24), (0.1, 0.16)] };
    // More than there may be are as many as there may be: a little taller, and it had half as many as one a little shorter.
    let mut tries: Vec<(usize, usize)> = steps.iter().map(|(c, r)| (cols(*c), rows(*r))).map(|(c, r)| (c.min(most / r), r)).filter(|(c, _)| *c >= if *round { 4 } else { 1 }).collect();
    tries.dedup();
    if tries.is_empty() {
        let r = rows(0.3).min(most);
        tries.push(((most / r).max(1), r));
    }
    if quick { tries.drain(..tries.len() - 1); }
    let mut best: Option<Weighed> = None;
    for (c, r) in tries {
        let b = weighed(f, sheet, (free, if care { DEEP_OVER } else { OVER }, size[0]), place, [*round, *open], [c, r], (runs, if quick { 3 } else { 16 }));
        let done = b.off < NEAR;
        if best.as_ref().is_none_or(|o| b.off < o.off * 0.92 || done) {
            best = Some(b);
        }
        if done { break }
    }
    boned(f, s, best.expect("one was tried"), runs)
}

/// A sheet's weights on so many chains of so many bones, and how near the poses they were fitted to are.
struct Weighed {
    fit: Fitted,
    n: [usize; 2],
    /// Where round it each chain is.
    col: Vec<f32>,
    holder: usize,
    new: Vec<f32>,
    off: f32,
}

/// The best shares of what a point may hang on, from those it has and held to them.
fn settle(w: &mut [(u16, f32)], wish: &Wish, hold: f64) {
    let sum: f32 = w.iter().map(|x| x.1).sum::<f32>().max(1e-6);
    let mut had = [0f64; MOST];
    had.iter_mut().zip(w.iter()).for_each(|(o, x)| *o = (x.1 / sum) as f64);
    w.iter_mut().zip(wish.best(&had, hold)).for_each(|(x, g)| x.1 = g as f32);
}

/// A sheet on `n[0]` chains of `n[1]` bones.
/// `over`: how far down it, of what may swing, it goes over from the body's bones to those of its own; `long`: how long it hangs.
fn weighed(f: &Figure, sheet: &Figure, (free, over, long): (&[f32], f32, f32), place: &[[f32; 2]], [round, open]: [bool; 2], n: [usize; 2], (runs, passes): (&[Arc<Run>], usize)) -> Weighed {
    let rest = &sheet.mesh.positions[..];
    let body = f.joints.len();
    let bones = n[0] * n[1];
    // Chains evenly over what hangs.
    let mut across: Vec<f32> = place.iter().zip(free).filter(|(_, f)| **f > 0.).map(|(p, _)| p[0]).collect();
    across.sort_by(f32::total_cmp);
    let col: Vec<f32> = (0..n[0]).map(|k| across[((k as f32 + 0.5) / n[0] as f32 * across.len() as f32) as usize]).collect();
    let side = |a: f32, b: f32| { let d = (a - b).abs(); if open { d } else { d.min(1. - d) } };
    let row = |r: usize| r as f32 / n[1] as f32;
    let far = |i: usize, b: usize| -> f32 {
        let (c, r) = (b / n[1], b % n[1]);
        let x = side(place[i][0], col[c]) * n[0] as f32;
        let y = (place[i][1] - (row(r) + 0.5 / n[1] as f32)) * n[1] as f32;
        x.hypot(y)
    };
    let own: Vec<Vec<(u16, f32)>> = sheet.skin.iter().map(|h| h.iter().filter(|x| x.1 > 0.01).take(4).copied().collect()).collect();
    // How much of a point may hang on new bones: none where it is held. A garment folded over the lap parts from the body at the hips already: from there down it goes over.
    let deep = round && runs.iter().any(|r| r.care);
    let new: Vec<f32> = free.iter().zip(place).map(|(f, p)| if *f <= 0. { 0. } else { (if deep { p[1] * long / LAP_OVER } else { f / over }).min(1.) }).collect();
    let first: Vec<Vec<(u16, f32)>> = (0..rest.len()).into_par_iter().map(|i| {
        let down = (place[i][1] * n[1] as f32 * 2.).min(1.) * new[i];
        let mut w: Vec<(u16, f32)> = own[i].iter().map(|x| (x.0, x.1 * (1. - down))).collect();
        let hats: Vec<(usize, f32)> = (0..bones).map(|b| (b, (1. - far(i, b) * 0.7).max(0.).powi(2))).filter(|x| x.1 > 0.).collect();
        let sum: f32 = hats.iter().map(|x| x.1).sum::<f32>().max(1e-9);
        w.extend(hats.into_iter().map(|(b, x)| ((body + b) as u16, x / sum * down)));
        w.retain(|x| x.1 > 0.);
        if w.is_empty() { own[i].clone() } else { w }
    }).collect();
    let middle: Vec<V3> = (0..bones).map(|b| {
        let s = first.iter().zip(rest).fold(([0f32; 3], 1e-9f32), |s, (w, p)| w.iter().find(|x| x.0 as usize == body + b).map_or(s, |x| (add(s.0, mul(*p, x.1)), s.1 + x.1)));
        mul(s.0, 1. / s.1)
    }).collect();
    // The body's bone they all hang from: the one that holds most of where the free part starts.
    let mut votes = vec![0f32; body];
    for (h, f) in sheet.skin.iter().zip(free).filter(|(_, f)| **f < 0.06) {
        h.iter().for_each(|x| votes[x.0 as usize] += x.1 * if *f > 0. { 4. } else { 1. });
    }
    // What hangs round both legs hangs from what they hang from.
    let mut holder = (0..body).max_by(|a, b| votes[*a].total_cmp(&votes[*b]).then(b.cmp(a))).unwrap_or(0);
    if round {
        while super::moved::plain(&f.joints[holder].name).starts_with("thigh") { holder = f.joints[holder].parent.unwrap_or(0) }
    }
    let above: Vec<Option<usize>> = (0..bones).map(|b| (b % n[1] > 0).then(|| b - 1)).collect();
    let mut fit = Fitted { middle, above, w: first, body };
    let care = runs.iter().any(|r| r.care);
    // Poses to weigh by, spread over the clips.
    let all: Vec<(usize, usize)> = runs.iter().enumerate().flat_map(|(c, r)| (0..r.at.len()).map(move |i| (c, i))).collect();
    let some: Vec<(usize, usize)> = all.iter().step_by((all.len() / if care { 96 } else { 56 }).max(1)).copied().collect();
    let start = |by: &[Xf]| vec![Trs::of(&by[holder]); bones];
    let mut moved: Vec<Vec<Trs>> = some.iter().map(|(c, i)| start(&runs[*c].by[*i])).collect();
    let near = super::dress::round(&sheet.mesh.tris().collect::<Vec<_>>(), rest.len());
    let loose: Vec<usize> = (0..rest.len()).filter(|i| free[*i] > 0.).collect();
    for pass in 0..passes {
        moved.par_iter_mut().zip(&some).for_each(|(own, (c, i))| fit.solve(rest, &runs[*c].at[*i], &runs[*c].by[*i], holder, own, if pass == 0 { 12 } else if care { 10 } else { 4 }, runs[*c].asks(*i)));
        let alike: Vec<Vec<f32>> = moved.par_iter().zip(&some).map(|(own, (c, i))| strays(&fit.at(rest, &runs[*c].by[*i], own), &runs[*c].at[*i], runs[*c].asks(*i)[1])).collect();
        let w: Vec<Vec<(u16, f32)>> = loose.par_iter().map(|&i| {
            let mut from: Vec<(u16, f32)> = own[i].iter().map(|x| (x.0, 0.)).collect();
            let mut on: Vec<usize> = (0..bones).collect();
            on.sort_by(|a, b| far(i, *a).total_cmp(&far(i, *b)));
            from.extend(on.iter().take(MOST - from.len()).map(|b| ((body + b) as u16, 0.)));
            // Held a little to what is round it: points that each go by themselves crumple between them.
            for x in near[i].iter().flat_map(|n| &fit.w[*n as usize]) {
                if let Some(y) = from.iter_mut().find(|y| y.0 == x.0) { y.1 += x.1 }
            }
            let mut wish = Wish { alone: ALONE as f64, ..Wish::new(from.len()) };
            for ((m, (c, p)), alike) in moved.iter().zip(&some).zip(&alike) {
                let r = &runs[*c];
                let off: Vec<V3> = from.iter().map(|(b, _)| sub(if (*b as usize) < body { r.by[*p][*b as usize].point(rest[i]) } else { m[*b as usize - body].point(rest[i]) }, r.at[*p][i])).collect();
                wish.place(&off, r.counts(*p).get(i).map_or(1., |x| *x as f64) * alike[i] as f64);
            }
            let all = from.clone();
            settle(&mut from, &wish, some.len() as f64 * HOLD);
            // Then with the four it has most of.
            from = super::dress::most(from, 4);
            let few = wish.of(&from.iter().filter_map(|x| all.iter().position(|a| a.0 == x.0)).collect::<Vec<_>>());
            settle(&mut from, &few, some.len() as f64 * HOLD * 0.3);
            // Where it starts to hang it goes over from the body's own.
            let k = new[i];
            let mut out: Vec<(u16, f32)> = from.into_iter().filter(|x| x.1 > 0.).map(|x| (x.0, x.1 * k)).collect();
            if k < 1. {
                for x in &own[i] {
                    match out.iter_mut().find(|y| y.0 == x.0) { Some(y) => y.1 += x.1 * (1. - k), None => out.push((x.0, x.1 * (1. - k))) }
                }
            }
            out
        }).collect();
        loose.iter().zip(w).for_each(|(i, w)| fit.w[*i] = w);
        // Neighbours alike, so nothing creases between them.
        let keep: Vec<f32> = free.iter().map(|f| if *f > 0. { 30. } else { 1e6 }).collect();
        fit.w = super::dress::held(&near, std::mem::take(&mut fit.w), &keep, 3);
        fit.w.iter_mut().for_each(|w| *w = super::dress::four(std::mem::take(w)));
    }
    let (sum, count) = moved.iter().zip(&some).map(|(own, (c, i))| {
        let got = fit.at(rest, &runs[*c].by[*i], own);
        loose.iter().map(|v| { let d = sub(got[*v], runs[*c].at[*i][*v]); dot(d, d) as f64 }).sum::<f64>()
    }).fold((0f64, 0usize), |s, x| (s.0 + x, s.1 + loose.len()));
    Weighed { fit, n, col, holder, new, off: (sum / count.max(1) as f64).sqrt() as f32 }
}

/// How the body's bones, its own and the wall's points stand in a pose.
type Stood<'a> = (&'a [Xf], &'a [Trs], &'a [V3]);

/// The shares of a garment round the hips made to keep it out of the body in its clips, from a little over where it starts to
/// hang: nothing simulated holds it off there, and what a lean to the side does to a waist no pose it was cut for has.
/// Only what is in by little: what is in deep is in a fold, and has no way out that its neighbours share. Gives what was changed.
fn cleared(near: &[Vec<u32>], rest: &[V3], fit: &mut Fitted, new: &[f32], poses: &[Stood], (tris, still): (&[[u32; 3]], &[V3])) -> std::collections::BTreeSet<usize> {
    let body = fit.body;
    let put = |v: usize, b: u16, p: &Stood| if (b as usize) < body { p.0[b as usize].point(rest[v]) } else { p.1[b as usize - body].point(rest[v]) };
    let mut done = std::collections::BTreeSet::new();
    // What swings and what is within a hand's width of it along the cloth: no sleeve that hangs beside it.
    let mut far: Vec<f32> = new.iter().map(|n| if *n > 0. { 0. } else { f32::MAX }).collect();
    let mut todo: std::collections::VecDeque<usize> = (0..rest.len()).filter(|v| new[*v] > 0.).collect();
    while let Some(v) = todo.pop_front() {
        for n in near[v].iter().map(|n| *n as usize) {
            let d = far[v] + len(sub(rest[v], rest[n]));
            if d < far[n] && d < WAISTBAND { far[n] = d; todo.push_back(n) }
        }
    }
    let mut look: Vec<usize> = (0..rest.len()).filter(|v| far[*v] < f32::MAX).collect();
    // As far off as it lay, up to what keeps two layers apart.
    let gap: Vec<f64> = sway::Wall::new(still, tris).off(&look.iter().map(|v| wide(rest[*v])).collect::<Vec<_>>()).into_iter().map(|d| d.clamp(0.0005, 0.004)).collect();
    let gap: std::collections::HashMap<usize, f64> = look.iter().copied().zip(gap).collect();
    let some: Vec<&Stood> = poses.iter().step_by(poses.len().div_ceil(480).max(1)).collect();
    for _ in 0..CLEARS {
        // Each point in each pose it is in the body in, and where it is to be.
        let w = &fit.w;
        let out: Vec<(usize, u32, V3)> = some.par_chunks(24).enumerate().flat_map_iter(|(c, some)| {
            let mut under = sway::Wall::new(some[0].2, tris);
            let mut out = Vec::new();
            for (i, p) in some.iter().enumerate() {
                under.goes(p.2);
                let at: Vec<V> = look.iter().map(|v| wide(w[*v].iter().fold([0.; 3], |s, (b, k)| add(s, mul(put(*v, *b, p), *k))))).collect();
                let to = under.clear(&at, &|i| gap[&look[i]]);
                out.extend(look.iter().zip(at.iter().zip(&to)).filter(|(_, (a, b))| { let d = len64(crate::cloth::solve::sub(**a, **b)); d > 2e-4 && d < SHALLOW }).map(|(v, (_, b))| (*v, (c * 24 + i) as u32, narrow(*b))));
            }
            out
        }).collect();
        if out.is_empty() { break }
        let mut of: std::collections::BTreeMap<usize, Vec<(u32, V3)>> = std::collections::BTreeMap::new();
        out.into_iter().for_each(|(v, p, to)| of.entry(v).or_default().push((p, to)));
        let of: Vec<(usize, Vec<(u32, V3)>)> = of.into_iter().collect();
        let got: Vec<Vec<(u16, f32)>> = of.par_iter().map(|(v, to)| {
            let mut from = w[*v].clone();
            for x in near[*v].iter().chain(near[*v].iter().flat_map(|n| &near[*n as usize])).flat_map(|n| &w[*n as usize]) {
                if from.len() < MOST && from.iter().all(|y| y.0 != x.0) { from.push((x.0, 0.)) }
            }
            let mut wish = Wish { alone: 0.005, ..Wish::new(from.len()) };
            let mut to = to.iter().peekable();
            for (i, p) in some.iter().enumerate() {
                let each: Vec<V3> = from.iter().map(|x| put(*v, x.0, p)).collect();
                let (goal, much) = match to.next_if(|t| t.0 as usize == i) { Some(t) => (t.1, IN_IT), None => (each.iter().zip(&from).fold([0.; 3], |s, (e, x)| add(s, mul(*e, x.1))), 1.) };
                wish.place(&each.iter().map(|e| sub(*e, goal)).collect::<Vec<_>>(), much);
            }
            let (all, hold) = (from.clone(), some.len() as f64 * 1e-7);
            settle(&mut from, &wish, hold);
            from = super::dress::most(from, 4);
            let few = wish.of(&from.iter().filter_map(|x| all.iter().position(|a| a.0 == x.0)).collect::<Vec<_>>());
            settle(&mut from, &few, hold);
            from.retain(|x| x.1 > 1e-3);
            super::dress::most(from, 4)
        }).collect();
        look = of.iter().map(|x| x.0).collect();
        done.extend(&look);
        look.iter().zip(got).for_each(|(v, w)| fit.w[*v] = w);
    }
    done
}

/// The bones of a sheet that was weighed, moved through every clip.
fn boned(f: &Figure, s: &Sway, w: Weighed, runs: &[Arc<Run>]) -> Boned {
    let Kind::Sheet { sheet, whole, with, free, place, round: around, open, folded, .. } = &s.kind else { unreachable!("only a sheet") };
    let (wall, open) = (&s.wall, *open);
    let Weighed { fit, n, col, holder, new, .. } = w;
    let rest = &sheet.mesh.positions[..];
    let (body, bones) = (f.joints.len(), n[0] * n[1]);
    let side = |a: f32, b: f32| { let d = (a - b).abs(); if open { d } else { d.min(1. - d) } };
    let row = |r: usize| r as f32 / n[1] as f32;
    let start = |by: &[Xf]| vec![Trs::of(&by[holder]); bones];
    let loose: Vec<usize> = (0..rest.len()).filter(|i| free[*i] > 0.).collect();
    let spots: Vec<Trs> = (0..bones).map(|b| {
        // At its top: between its middle and that of the one above, or where the cloth starts to hang.
        let c = b / n[1];
        let (want, r) = ([col[c], row(b % n[1])], b % n[1]);
        let mut s = ([0f32; 3], 1e-9f32);
        for (p, q) in place.iter().zip(rest) {
            let d = (side(p[0], want[0]) * n[0] as f32).hypot((p[1] - want[1]) * n[1] as f32 * 2.);
            let k = (1. - d).max(0.);
            s = (add(s.0, mul(*q, k)), s.1 + k);
        }
        Trs::at(if s.1 > 1e-6 { mul(s.0, 1. / s.1) } else { let up = if r > 0 { fit.middle[b - 1] } else { fit.middle[b] }; mul(add(fit.middle[b], up), 0.5) })
    }).collect();
    let g = globals(&f.joints, &f.rest());
    let joints: Vec<Joint> = (0..bones).map(|b| match fit.above[b] {
        Some(a) => Joint { name: String::new(), parent: Some(body + a), rest: spots[b].from(&spots[a]) },
        None => Joint { name: String::new(), parent: Some(holder), rest: spots[b].from(&g[holder]) },
    }).collect();
    // The cloth as it fell on the same bones.
    let all = |of: &dyn Fn(usize) -> Vec<(u16, f32)>| -> Vec<Vec<(u16, f32)>> {
        with.iter().map(|w| {
            let mut out: Vec<(u16, f32)> = Vec::new();
            for (k, x) in w {
                for (b, y) in of(*k as usize) {
                    match out.iter_mut().find(|o| o.0 == b) { Some(o) => o.1 += x * y, None => out.push((b, x * y)) }
                }
            }
            out
        }).collect()
    };
    // Evened out over it: by the few points it was moved by it would go in steps.
    let beside = super::dress::round(&whole.tris().collect::<Vec<_>>(), whole.vertices());
    let keep: Vec<f32> = with.iter().map(|w| if w.iter().all(|(k, _)| free[*k as usize] > 0.) { 0.1 } else { 1e6 }).collect();
    let fine = super::dress::held(&beside, all(&|k| fit.w[k].clone()), &keep, if *folded { 0 } else { 6 }).into_iter().map(super::dress::four).collect();
    let mut full = Fitted { middle: Vec::new(), above: Vec::new(), w: fine, body };
    let mut new: Vec<f32> = with.iter().map(|w| (w.iter().map(|(k, x)| x * new[*k as usize]).sum::<f32>() * 4.).min(1.)).collect();
    let every = &whole.positions[..];
    // How near the body each of its points may come: as it lay, less a little.
    let gap: Vec<f64> = with.iter().map(|w| { let x = |f: &dyn Fn(usize) -> f64| w.iter().map(|(k, x)| f(*k as usize) * *x as f64).sum::<f64>(); if x(&|k| free[k] as f64) > 0.01 { x(&|k| runs.first().map_or(0.003, |r| r.near[k])).min(0.008) } else { -1. } }).collect();
    let walls: Vec<[u32; 3]> = wall.mesh.tris().collect();
    type Fit = (Vec<Vec<Trs>>, f64, f32, [f64; 3], Vec<Vec<Trs>>);
    let made: Vec<Fit> = runs.par_iter().map(|r| {
        let mut own = start(&r.by[0]);
        fit.solve(rest, &r.at[0], &r.by[0], holder, &mut own, 20, r.asks(0));
        let (mut all, mut sum, mut worst, mut on, mut moves) = (Vec::new(), 0f64, 0f32, [0f64; 3], Vec::new());
        let mut under = sway::Wall::new(&r.wall[0], &walls);
        // Each frame from the one before, so a bone with little to go by does not jump. A loop goes
        // round twice: its first frame then comes from its last.
        for round in 0..if r.looped { 2 } else { 1 } {
            (all, sum, worst, on, moves) = (Vec::with_capacity(r.at.len()), 0., 0., [0.; 3], Vec::with_capacity(r.at.len()));
            for (n_of, ((x, by), wall)) in r.at.iter().zip(&r.by).zip(&r.wall).enumerate() {
                fit.solve(rest, x, by, holder, &mut own, if r.care { 20 } else { 6 }, r.asks(n_of));
                let mut got = fit.at(rest, by, &own);
                // Where the few bones have it in the body the cloth is asked to be further out.
                if round > 0 || !r.looped {
                    under.goes(wall);
                    let mut goal = x.clone();
                    for _ in 0..PUSHES {
                        let at: Vec<V> = full.at(every, by, &own).into_iter().map(wide).collect();
                        let mut out = under.clear(&at, &|i| gap[i]);
                        if let Some(z) = r.floor { out.iter_mut().zip(&gap).filter(|(_, g)| **g >= 0.).for_each(|(p, _)| p[2] = p[2].max(z + 0.002)) }
                        let mut push = vec![[0f32; 3]; goal.len()];
                        for ((a, b), w) in at.iter().zip(&out).zip(with) {
                            let d = sub(narrow(*b), narrow(*a));
                            if dot(d, d) > 1e-7 {
                                w.iter().filter(|(_, x)| *x > 0.15).for_each(|(k, _)| if dot(d, d) > dot(push[*k as usize], push[*k as usize]) { push[*k as usize] = d });
                            }
                        }
                        if push.iter().all(|d| *d == [0.; 3]) { break }
                        goal.iter_mut().zip(push).for_each(|(g, d)| *g = add(*g, mul(d, 1.2)));
                        fit.solve(rest, &goal, by, holder, &mut own, 4, r.asks(n_of));
                        got = fit.at(rest, by, &own);
                    }
                }
                for i in &loose {
                    let d = len(sub(got[*i], x[*i]));
                    (sum, worst) = (sum + (d * d) as f64, worst.max(d));
                    if r.counts(n_of).get(*i).is_some_and(|c| *c > 4.) { on = [on[0] + (d * d) as f64, on[1].max(d as f64), on[2] + 1.] }
                }
                all.push(local(f, &g, &joints, &spots, by, &own));
                moves.push(own.clone());
            }
        }
        if r.looped && all.len() > 1 {
            let last = all.len() - 1;
            all[last] = all[0].clone();
        }
        (all, sum, worst, on, moves)
    }).collect();
    // The bones took it out of the body as far as they go; over the hips the body's own still have it in there by a little.
    if *around && !*folded {
        let poses: Vec<Stood> = runs.iter().zip(&made).flat_map(|(r, m)| r.by.iter().zip(&r.wall).zip(&m.4).map(|((by, wall), own)| (&by[..], &own[..], &wall[..]))).collect();
        for v in cleared(&beside, every, &mut full, &new, &poses, (&walls, &wall.mesh.positions)) { new[v] = 1. }
    }
    let count = loose.len() * runs.iter().map(|r| r.at.len()).sum::<usize>();
    let (sum, worst) = made.iter().fold((0f64, 0f32), |s, m| (s.0 + m.1, s.1.max(m.2)));
    let on = made.iter().fold([0f64; 3], |s, m| [s[0] + m.3[0], s[1].max(m.3[1]), s[2] + m.3[2]]);
    let on = (on[2] > 0.).then(|| [(on[0] / on[2]).sqrt() as f32, on[1] as f32]);
    let clips = made.into_iter().map(|m| m.0).collect();
    let skin: Vec<Hang> = full.w.iter().map(|w| hang(w.clone())).collect();
    let skin = Figure { mesh: whole.clone(), skin, ..Default::default() };
    Boned { joints, names: (0..bones).map(|b| (b / n[1], b % n[1])).collect(), clips, skin, new, off: [(sum / count.max(1) as f64).sqrt() as f32, worst], on, radius: 0.02 }
}

/// The bones put in for what swings.
pub fn added(f: &Figure) -> Vec<bool> {
    let names: std::collections::HashSet<&str> = f.chains.iter().flat_map(|c| c.bones.iter().map(String::as_str)).collect();
    f.joints.iter().map(|j| names.contains(j.name.as_str())).collect()
}


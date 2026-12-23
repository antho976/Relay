//! Pictures of a figure: standing, and a strip of a clip's frames at one scale, since a move
//! cannot be judged from one still. The floor is drawn, and on asking the bones and the paths
//! they take.

use super::{globals, Clip, Figure};
use crate::gltf::palette;
use crate::view::{Sheet, GROUND};
use relay_mesh::math::V3;
use rayon::prelude::*;
use relay_solid::{draw, panes, Camera, Shot, Sight};
use std::collections::HashMap;

#[derive(Debug, Clone, Copy, PartialEq, Eq, serde::Deserialize, serde::Serialize, Default)]
#[serde(rename_all = "lowercase")]
pub enum Paint {
    #[default]
    Materials,
    /// Each point in the colours of the bones that hold it, mixed as they are.
    Weights,
    /// The body faint, its bones drawn over it.
    Bones,
}

pub struct Ask<'a> {
    pub paint: Paint,
    pub views: Vec<Sight>,
    /// Pixels of one picture's longer side.
    pub cell: u32,
    pub times: Vec<f32>,
    /// Bones whose way through the whole clip is drawn on the flat views.
    pub trails: Vec<usize>,
    /// Keep the body in the middle where it travels.
    pub follow: bool,
    pub only: Option<&'a [usize]>,
    /// The far end of what each trail's bone holds, from the bone that carries it: its way is drawn as a band.
    pub tips: Vec<Option<(usize, V3)>>,
    /// All the times in one picture, the last solid and those before it fainter the older they are.
    pub onion: bool,
    /// Close up: only what is so near a bone, in metres, the bone in the middle.
    pub near: Option<(usize, f32)>,
    /// How many seconds the lens is open: what moves meanwhile is blurred.
    pub open: f32,
}

/// The view named, or three-quarter from `turn` degrees.
pub fn sight(name: &str) -> Option<Sight> {
    Some(match name {
        "front" => Sight::Front,
        "side" => Sight::Side,
        "top" => Sight::Top,
        "solid" | "three-quarter" => Sight::Solid(Camera { turn: 35., tilt: 15. }),
        "back" => Sight::Solid(Camera { turn: 180., tilt: 10. }),
        // How far round, and how high: "60/-30" from below.
        t => match t.split_once('/') {
            Some((a, b)) => Sight::Solid(Camera { turn: a.trim().parse().ok()?, tilt: b.trim().parse::<f32>().ok()?.clamp(-89., 89.) }),
            None => Sight::Solid(Camera { turn: t.parse().ok()?, tilt: 15. }),
        },
    })
}

fn up(p: V3) -> V3 {
    [p[0], p[2], -p[1]]
}

fn color(f: &Figure, paint: Paint) -> (Vec<[u8; 4]>, Vec<[u8; 4]>) {
    let mats = (0..f.mats.len().max(1)).map(|i| {
        let base = f.look.materials.get(i).and_then(|m| m["pbrMetallicRoughness"]["baseColorFactor"].as_array()).map(|a| std::array::from_fn::<f32, 3, _>(|k| a.get(k).and_then(|x| x.as_f64()).unwrap_or(0.8) as f32));
        let textured = f.look.materials.get(i).is_some_and(|m| m["pbrMetallicRoughness"]["baseColorTexture"].is_object());
        let c = base.filter(|_| !textured).unwrap_or_else(|| palette(crate::seed_of(f.mats.get(i).map_or("", |s| s))));
        // Linear to what a screen shows, and never too dark to see a shape in.
        let c = c.map(|x| (x.clamp(0., 1.).powf(1. / 2.2) * 215. + 40.) as u8);
        [c[0], c[1], c[2], 255]
    }).collect();
    let points = if paint == Paint::Weights {
        f.skin.iter().map(|h| {
            let mut c = [0f32; 3];
            for (j, w) in h {
                let p = palette(*j as u64 * 7 + 3);
                (0..3).for_each(|k| c[k] += p[k] * w);
            }
            [(c[0] * 255.) as u8, (c[1] * 255.) as u8, (c[2] * 255.) as u8, 255]
        }).collect()
    } else {
        Vec::new()
    };
    (mats, points)
}

/// The figure's triangles ready to draw: what each drawn corner is of the mesh.
struct Drawn {
    of: Vec<(u32, u32)>,
    color: Vec<[u8; 4]>,
    tris: Vec<[u32; 3]>,
}

impl Drawn {
    fn new(f: &Figure, paint: Paint) -> Drawn {
        let (mats, points) = color(f, paint);
        let m = &f.mesh;
        let (n, slot) = (m.v3s("normal"), m.u32s("mat"));
        let mut seen = HashMap::with_capacity(m.corners());
        let mut out = Drawn { of: Vec::new(), color: Vec::new(), tris: Vec::with_capacity(m.faces()) };
        for t in 0..m.faces() {
            let s = slot.map_or(0, |s| s[t]);
            out.tris.push(std::array::from_fn(|k| {
                let c = t * 3 + k;
                let v = m.corner_verts[c];
                *seen.entry((v, n.map_or([0; 3], |n| n[c].map(f32::to_bits)), s)).or_insert_with(|| {
                    out.of.push((v, c as u32));
                    out.color.push(match paint {
                        Paint::Weights => points[v as usize],
                        Paint::Bones => [92, 97, 106, 255],
                        Paint::Materials => mats[(s as usize).min(mats.len() - 1)],
                    });
                    out.of.len() as u32 - 1
                })
            }));
        }
        out
    }
}

impl Drawn {
    /// The body once for each moment, the last as it is and the others fainter the older they are; what stands round it once.
    fn over(self, shots: &[Moment], own: usize) -> Drawn {
        let n = shots.len();
        let mut out = Drawn { of: self.of.clone(), color: Vec::new(), tris: Vec::new() };
        for i in 0..n {
            let base = (i * own) as u32;
            // Older ones sink into the ground of the picture, and go blue.
            let k = if i + 1 == n { 1. } else { 0.30 + 0.38 * i as f32 / (n - 1) as f32 };
            out.color.extend(self.color[..own].iter().map(|c| { let far = [70f32, 92., 132.]; std::array::from_fn(|j| if j == 3 { 255 } else { (c[j] as f32 * k + far[j] * (1. - k)) as u8 }) }));
            out.tris.extend(self.tris.iter().filter(|t| t.iter().all(|v| (*v as usize) < own)).map(|t| t.map(|v| v + base)));
        }
        let shift = ((n - 1) * own) as u32;
        out.color.extend(&self.color[own..]);
        out.tris.extend(self.tris.iter().filter(|t| t.iter().any(|v| (*v as usize) >= own)).map(|t| t.map(|v| v + shift)));
        out
    }
}

/// Every moment's corners after each other, and what stands round the body after them all; the rest is the last's.
fn laid(shots: Vec<Moment>, own: usize) -> Moment {
    let (mut at, mut faces) = (Vec::new(), Vec::new());
    for s in &shots { at.extend(&s.0[..own]); faces.extend(&s.1[..own]) }
    let last = shots.into_iter().next_back().expect("a moment");
    at.extend(&last.0[own..]);
    faces.extend(&last.1[own..]);
    (at, faces, last.2, last.3)
}

/// A corner's place, its way out and its colour.
type Corner = (V3, V3, [u8; 4]);

/// The middle of what a bone and those on it carry, from that bone, and how far round that is, a little to spare.
fn room(f: &Figure, j: usize) -> (V3, f32) {
    let rest = globals(&f.joints, &f.rest());
    // Of a hand that holds something, the hand: a sword would have it far off.
    let held = |k: usize| f.holds.iter().filter_map(|h| h.on.as_ref()).any(|o| o.joint != j && super::motion::under(f, o.joint, j) && super::motion::under(f, k, o.joint));
    let holds = f.holds.iter().any(|h| h.hand.joint == j && h.on.is_some());
    let own: Vec<V3> = f.skin.iter().zip(f.mesh.positions.iter()).filter(|(h, _)| super::motion::under(f, h[0].0 as usize, j) && !held(h[0].0 as usize)).map(|(_, p)| *p).collect();
    let (mut lo, mut hi) = (rest[j].t, rest[j].t);
    if let Some(p) = own.first() { (lo, hi) = (*p, *p) }
    for p in &own { for k in 0..3 { lo[k] = lo[k].min(p[k]); hi[k] = hi[k].max(p[k]) } }
    let r = (0..3).map(|k| hi[k] - lo[k]).fold(0f32, f32::max) * if holds { 0.75 } else { 0.56 };
    // One that carries the whole body, or nothing, is looked at from as near as a hand is.
    let size = super::motion::scale_of(&rest);
    (super::math::Trs::HERE.from(&rest[j]).point(relay_mesh::math::lerp(lo, hi, 0.5)), if own.is_empty() { 0.14 * size } else { r.max(0.02 * size) })
}

/// What stands round the body in a clip, flat and grey: its corners, one for all that look one way there, and its triangles.
fn around(stage: &super::stage::Stage, of: &mut Vec<usize>) -> (Vec<Corner>, Vec<[u32; 3]>) {
    use relay_mesh::math::{cross, sub, unit};
    let (mut corners, mut tris): (Vec<Corner>, Vec<[u32; 3]>) = Default::default();
    for (k, t) in stage.things.iter().enumerate() {
        let c = 118 + (k as u8 % 4) * 16;
        let c = if t.name == "the water" { [70, 130, 190, 255] } else { [c, c + 4, c + 10, 255] };
        let mut seen: HashMap<([u32; 3], [i32; 3]), u32> = HashMap::new();
        for v in t.mesh.tris() {
            let p = v.map(|v| t.mesh.positions[v as usize]);
            let n = unit(cross(sub(p[1], p[0]), sub(p[2], p[0])));
            tris.push(p.map(|p| *seen.entry((p.map(f32::to_bits), n.map(|x| (x * 50.).round() as i32))).or_insert_with(|| {
                corners.push((p, n, c));
                of.push(k);
                corners.len() as u32 - 1
            })));
        }
    }
    (corners, tris)
}

fn line(s: &mut Sheet, clip: [u32; 4], a: [f32; 2], b: [f32; 2], c: [u8; 3], wide: f32) {
    let n = ((b[0] - a[0]).abs().max((b[1] - a[1]).abs()) * 2.).ceil().clamp(1., 8000.);
    let r = (wide / 2.).max(0.5);
    for i in 0..=n as u32 {
        let t = i as f32 / n;
        let (x, y) = (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t);
        for py in (y - r).round() as i64..=(y + r - 1.).round() as i64 {
            for px in (x - r).round() as i64..=(x + r - 1.).round() as i64 {
                if px >= clip[0] as i64 && py >= clip[1] as i64 && px < (clip[0] + clip[2]) as i64 && py < (clip[1] + clip[3]) as i64 {
                    let d = (py as usize * s.width as usize + px as usize) * 4;
                    s.rgba[d..d + 3].copy_from_slice(&c);
                }
            }
        }
    }
}

/// `0.40` in the corner of a picture, in letters 3 by 5.
fn stamp(s: &mut Sheet, x: u32, y: u32, text: &str) {
    const D: [u16; 10] = [0o75557, 0o26227, 0o71747, 0o71717, 0o55711, 0o74717, 0o74757, 0o71111, 0o75757, 0o75717];
    let k = 2;
    let mut at = x;
    for ch in text.chars() {
        let bits = match ch { '.' => 0o00002, 's' => 0o03217, c => D[c.to_digit(10).unwrap_or(0) as usize] };
        for row in 0..5u32 {
            for col in 0..3u32 {
                if bits >> ((4 - row) * 3 + (2 - col)) & 1 == 1 {
                    for (dx, dy) in [(0, 0), (1, 0), (0, 1), (1, 1)] {
                        let (px, py) = (at + col * k + dx, y + row * k + dy);
                        if px < s.width && py < s.height {
                            let d = ((py * s.width + px) * 4) as usize;
                            s.rgba[d..d + 3].copy_from_slice(&[235, 236, 240]);
                        }
                    }
                }
            }
        }
        at += 4 * k;
    }
}

/// Points, their normals, the bones, and how far the body has gone.
type Moment = (Vec<V3>, Vec<V3>, Vec<super::math::Trs>, V3);

/// The way of a hand and of what it holds through a clip: a band between the two, or a thread, solid enough to see from anywhere.
fn band(a: &[V3], b: Option<&[V3]>, wide: f32, color: [u8; 4]) -> (Vec<Corner>, Vec<[u32; 3]>) {
    use relay_mesh::math::{add, cross, mul, sub, unit};
    let (mut corners, mut tris): (Vec<Corner>, Vec<[u32; 3]>) = Default::default();
    let pale = |k: f32| -> [u8; 4] { std::array::from_fn(|i| if i == 3 { 255 } else { (color[i] as f32 * k + 58. * (1. - k)) as u8 }) };
    let n = a.len().saturating_sub(1).max(1) as f32;
    for i in 1..a.len() {
        let (p, q) = (a[i - 1], a[i]);
        let c = pale(0.45 + 0.55 * i as f32 / n);
        let mut quad = |v: [V3; 4], c: [u8; 4]| {
            let w = unit(cross(sub(v[1], v[0]), sub(v[3], v[0])));
            for side in [1f32, -1.] {
                let k = corners.len() as u32;
                corners.extend(v.map(|p| (p, mul(w, side), c)));
                tris.extend(if side > 0. { [[k, k + 1, k + 2], [k, k + 2, k + 3]] } else { [[k + 2, k + 1, k], [k + 3, k + 2, k]] });
            }
        };
        if let Some(b) = b { quad([p, q, b[i], b[i - 1]], pale(0.25 + 0.35 * i as f32 / n)); }
        for (p, q) in std::iter::once((p, q)).chain(b.map(|b| (b[i - 1], b[i]))) {
            let along = unit(sub(q, p));
            // Where it stands still a piece of nothing, so that each frame has as many.
            let x = unit(cross(along, if along[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }));
            let y = cross(along, x);
            for w in [x, y] { let w = mul(w, wide); quad([sub(p, w), sub(q, w), add(q, w), add(p, w)], c) }
        }
    }
    (corners, tris)
}

/// The most pictures one of a lens open for a while is made of.
const MOMENTS: usize = 32;

/// Each view as the mean of `n` pictures, one after another in time.
fn over_time(n: usize, views: &[Sight], sizes: &[(u32, u32)], wide: u32, mesh: impl Fn(usize) -> relay_solid::Mesh + Sync) -> Vec<Vec<u8>> {
    // In light, not in a screen's numbers: half white over black is brighter than half its number.
    let light: Vec<f32> = (0..256).map(|c| crate::render::material::to_linear(c as f32 / 255.)).collect();
    let one = |k: usize| -> Vec<Vec<u8>> {
        let mesh = mesh(k);
        views.iter().zip(sizes).map(|(v, (_, h))| {
            let mut own: Vec<u8> = GROUND.iter().copied().cycle().take((wide * h * 4) as usize).collect();
            let pic = draw(&mesh, &Shot { size: [wide as f32, *h as f32], part: [0, 0, wide, *h], sight: *v, lit: None, bgra: false });
            crate::view::blit(&mut own, wide, &pic.pixels, pic.width, pic.height, 0, 0);
            own
        }).collect()
    };
    // A few at a time, each added in its turn: all of them at once would be gigabytes.
    let mut all: Vec<Vec<f32>> = sizes.iter().map(|(_, h)| vec![0.; (wide * h * 4) as usize]).collect();
    let few: Vec<usize> = (0..n).collect();
    for ks in few.chunks(rayon::current_num_threads().clamp(1, 8)) {
        let some: Vec<Vec<Vec<u8>>> = ks.par_iter().with_max_len(1).map(|k| one(*k)).collect();
        for (v, sum) in all.iter_mut().enumerate() { sum.par_chunks_mut(1 << 16).enumerate().for_each(|(at, sum)| for p in &some { for (s, c) in sum.iter_mut().zip(&p[v][at << 16..]) { *s += light[*c as usize] } }) }
    }
    all.into_iter().map(|sum| sum.into_iter().enumerate().map(|(i, s)| if i % 4 == 3 { 255 } else { (crate::render::material::to_srgb(s / n as f32) * 255. + 0.5) as u8 }).collect()).collect()
}

/// The strip: a column a time, a row a view.
pub fn strip(f: &Figure, clip: Option<&Clip>, ask: &Ask) -> Sheet {
    // A clip that stays on its spot goes up its own stairs here, and water and slopes are drawn.
    let shown = clip.and_then(|c| super::roam::shown(f, c));
    let clip = shown.as_ref().or(clip);
    let mut drawn = Drawn::new(f, ask.paint);
    let mut thing: Vec<usize> = Vec::new();
    let mut round = clip.map(|c| around(&c.stage, &mut thing)).unwrap_or_default();
    let mut swept: Vec<usize> = Vec::new();
    // Trails as things in the picture, where a line laid on it would not say how far away they are.
    let solid = ask.views.iter().any(|v| matches!(v, Sight::Solid(_)));
    if let Some(c) = clip.filter(|_| ask.near.is_none() && !ask.follow && (solid || ask.tips.iter().any(Option::is_some))) {
        let g: Vec<_> = c.frames.iter().map(|p| globals(&f.joints, p)).collect();
        for (k, &j) in ask.trails.iter().enumerate() {
            let c = palette(k as u64 * 5 + 11).map(|x| (x * 255.) as u8);
            let a: Vec<V3> = g.iter().map(|g| g[j].t).collect();
            let b: Option<Vec<V3>> = ask.tips.get(k).copied().flatten().map(|(t, p)| g.iter().map(|g| g[t].point(p)).collect());
            let size = super::motion::scale_of(&globals(&f.joints, &f.rest()));
            let (corners, tris) = band(&a, b.as_deref(), 0.004 * size, [c[0], c[1], c[2], 255]);
            let first = round.0.len() as u32;
            round.0.extend(corners);
            // Which frame each piece of it is of: a strip shows only what was swept just before.
            let each = tris.len() / (a.len() - 1).max(1);
            swept.extend((0..tris.len()).map(|i| i / each.max(1) + 1));
            round.1.extend(tris.into_iter().map(|t| t.map(|v| v + first)));
        }
    }
    let own = drawn.of.len() as u32;
    drawn.color.extend(round.0.iter().map(|r| r.2));
    drawn.tris.extend(round.1.iter().map(|t| t.map(|v| v + own)));
    let rest = super::holds::standing(f);
    let pose = |t: f32| clip.map_or_else(|| rest.clone(), |c| c.at(t));
    let around = |t: f32, off: f32| clip.map_or_else(|| (rest.clone(), t), |c| if off == 0. { (c.at(t), t) } else { c.near(t, off) });
    let amounts = |t: f32| clip.filter(|c| !c.morphs.is_empty()).map(|c| c.morphs[((t * c.fps).round() as usize).min(c.morphs.len() - 1)].clone()).unwrap_or_default();
    // Where the body is, from the bone that carries it.
    let body = f.joints.iter().position(|j| { let n = j.name.to_lowercase(); n.contains("pelvis") || n.contains("hips") }).unwrap_or(0);
    let start = globals(&f.joints, &pose(0.))[body].t;
    let (near, middle) = match ask.near { Some((j, r)) => { let (m, own) = room(f, j); (Some((j, if r > 0. { r } else { own })), m) } None => (None, [0.; 3]) };
    let away = |g: &[super::math::Trs]| if let Some((j, _)) = near { g[j].point(middle) } else if ask.follow { [g[body].t[0] - start[0], g[body].t[1] - start[1], 0.] } else { [0.; 3] };
    let drawn_of = drawn.of.clone();
    let moment = |t: f32, off: f32| -> Moment {
        let (p, t) = around(t, off);
        let m = f.posed_mesh(&p, &amounts(t));
        let g = globals(&f.joints, &p);
        let off = away(&g);
        let n = m.v3s("normal");
        // What a hand carries is where it has it then.
        let gone = clip.map_or(Vec::new(), |c| super::grab::moved(c, t));
        let to = |i: usize| thing.get(i).and_then(|k| gone.iter().find(|g| g.0 == *k)).map(|g| g.1);
        let at = drawn_of.iter().map(|(v, _)| m.positions[*v as usize]).chain(round.0.iter().enumerate().map(|(i, r)| to(i).map_or(r.0, |g| g.point(r.0)))).map(|p| up(relay_mesh::math::sub(p, off))).collect();
        let faces = drawn_of.iter().map(|(_, c)| n.map_or([0., 0., 1.], |n| n[*c as usize])).chain(round.0.iter().enumerate().map(|(i, r)| to(i).map_or(r.1, |g| super::math::turn(g.r, r.1)))).map(up).collect();
        (at, faces, g, off)
    };
    let shots: Vec<Moment> = ask.times.iter().map(|&t| moment(t, 0.)).collect();
    let shots = if ask.onion && shots.len() > 1 { drawn = drawn.over(&shots, own as usize); vec![laid(shots, own as usize)] } else { shots };
    let count = shots.len();
    let trails: Vec<Vec<V3>> = ask.trails.iter().map(|&j| clip.map_or(Vec::new(), |c| c.frames.iter().map(|p| { let g = globals(&f.joints, p); up(relay_mesh::math::sub(g[j].t, away(&g))) }).collect())).collect();
    // One room for them all, the floor in it.
    let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
    let mut grow = |p: &V3| (0..3).for_each(|k| { lo[k] = lo[k].min(p[k]); hi[k] = hi[k].max(p[k]); });
    for (at, _, g, off) in &shots {
        at.iter().for_each(&mut grow);
        if at.is_empty() || ask.paint == Paint::Bones {
            g.iter().for_each(|b| grow(&up(relay_mesh::math::sub(b.t, *off))));
        }
    }
    trails.iter().flatten().for_each(&mut grow);
    if let Some((_, r)) = near { (lo, hi) = ([-r; 3], [r; 3]) }
    let tall = (hi[1] - lo[1]).max(0.01);
    if ask.near.is_none() && lo[1] > 0. && lo[1] < tall {
        lo[1] = 0.;
    }
    if lo[0] > hi[0] {
        (lo, hi) = ([-1.; 3], [1.; 3]);
    }
    // A picture is as wide as what it shows, so a tall body wastes no pixels.
    let shape = |s: Sight| -> (u32, u32) {
        let d = [hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]].map(|x| x.max(0.01));
        let (w, h) = match s { Sight::Front => (d[0], d[1]), Sight::Side => (d[2], d[1]), Sight::Top => (d[0], d[2]), _ => (d[0].hypot(d[2]), d[1] * 1.15) };
        let big = w.max(h);
        (((w / big).max(0.42) * ask.cell as f32) as u32, ((h / big).max(0.42) * ask.cell as f32) as u32)
    };
    let sizes: Vec<(u32, u32)> = ask.views.iter().map(|v| shape(*v)).collect();
    let wide = sizes.iter().map(|s| s.0).max().unwrap_or(64);
    // A long strip breaks into rows: nothing past what a model is shown at full size.
    let across = ((1536 / (wide + 2)).max(1) as usize).min(count.max(1));
    let rows = count.div_ceil(across).max(1);
    // One moment alone has its views side by side.
    let beside = count == 1;
    let deep: u32 = if beside { sizes.iter().map(|s| s.1 + 2).max().unwrap_or(64) } else { sizes.iter().map(|s| s.1 + 2).sum() };
    let across = if beside { ask.views.len() } else { across };
    let (width, height) = (across as u32 * (wide + 2), rows as u32 * deep);
    let mut s = Sheet { width, height, rgba: GROUND.iter().copied().cycle().take((width * height * 4) as usize).collect(), panes: Vec::new() };
    for (i, (at, faces, g, off)) in shots.into_iter().enumerate() {
        let (mut cx, ry) = ((i % across) as u32 * (wide + 2), (i / across) as u32 * deep);
        s.panes.push(crate::view::PaneInfo { view: String::new(), across: None, up: None, area: [cx, ry, wide, deep] });
        let empty = at.is_empty();
        // Close up, what is further off would only stand in the way.
        let bands = drawn.tris.len() - swept.len();
        let now = |k: usize| -> bool { let Some(c) = clip else { return true }; ask.onion || k < bands || { let t = swept[k - bands] as f32 / c.fps; t <= ask.times[i] + 0.5 / c.fps && t > ask.times[i] - 0.4 } };
        let tris: Vec<[u32; 3]> = near.map_or_else(|| drawn.tris.iter().enumerate().filter(|(k, _)| now(*k)).map(|(_, t)| *t).collect(), |(_, r)| drawn.tris.iter().filter(|t| { let p = t.map(|v| at[v as usize]); (0..3).all(|k| p.iter().any(|q| q[k] < r) && p.iter().any(|q| q[k] > -r)) }).copied().collect());
        // With the lens open for a while: as many pictures as anything goes pixels meanwhile, their light evened out.
        let blurred: Option<Vec<Vec<u8>>> = (ask.open > 0. && !ask.onion && !empty && clip.is_some()).then(|| {
            let t = ask.times[i];
            let ends = [-0.5, 0.5].map(|k| moment(t, ask.open * k).0);
            let pixel = (0..3).map(|k| hi[k] - lo[k]).fold(0.01, f32::max) / ask.cell as f32;
            let far = at.iter().zip(ends[0].iter().zip(&ends[1])).map(|(m, (a, b))| { let d = |a: &V3, b: &V3| relay_mesh::math::len(relay_mesh::math::sub(*a, *b)); d(a, m) + d(m, b) }).fold(0f32, f32::max) / pixel;
            let n = (far / 1.2).ceil().min(MOMENTS as f32) as usize;
            (n > 1).then(|| over_time(n, &ask.views, &sizes, wide, |k| {
                let (at, faces, ..) = moment(t, ask.open * ((k as f32 + 0.5) / n as f32 - 0.5));
                relay_solid::Mesh::new(&Default::default(), Some(relay_solid::File::plain(at, &faces, drawn.color.clone(), tris.clone()))).framed(lo, hi)
            }))
        }).flatten();
        let file = if empty { relay_solid::File::plain(vec![lo, hi, lo], &[[0., 1., 0.]; 3], vec![[0; 4]; 3], vec![[0, 1, 2]]) } else { relay_solid::File::plain(at, &faces, drawn.color.clone(), tris) };
        let mesh = relay_solid::Mesh::new(&Default::default(), Some(file)).framed(lo, hi);
        let mut y = ry;
        for (row, (&v, &(_, h))) in ask.views.iter().zip(&sizes).enumerate() {
            let size = [wide as f32, h as f32];
            if let Some(b) = &blurred {
                crate::view::blit(&mut s.rgba, width, &b[row], wide, h, cx, y);
            } else if !empty {
                let pic = draw(&mesh, &Shot { size, part: [0, 0, wide, h], sight: v, lit: None, bgra: false });
                crate::view::blit(&mut s.rgba, width, &pic.pixels, pic.width, pic.height, cx, y);
            }
            let area = [cx, y, wide, h];
            if let Some(p) = panes(&mesh, size, v).first().filter(|_| !matches!(v, Sight::Solid(_))) {
                let put = |q: V3| {
                    let (u, w) = match v { Sight::Side => (hi[2] - q[2], hi[1] - q[1]), Sight::Top => (q[0] - lo[0], q[2] - lo[2]), _ => (q[0] - lo[0], hi[1] - q[1]) };
                    [cx as f32 + p.drawn[0] + u / p.across.max(1e-9) * p.drawn[2], y as f32 + p.drawn[1] + w / p.up.max(1e-9) * p.drawn[3]]
                };
                if v != Sight::Top && ask.near.is_none() {
                    let f = put([lo[0], 0., lo[2]])[1];
                    line(&mut s, area, [cx as f32, f], [(cx + wide) as f32, f], [120, 126, 136], 1.);
                }
                for (k, t) in trails.iter().enumerate() {
                    let c = palette(k as u64 * 5 + 11).map(|x| (x * 255.) as u8);
                    t.windows(2).for_each(|w| line(&mut s, area, put(w[0]), put(w[1]), c, 1.));
                    if let Some(j) = ask.trails.get(k) {
                        let q = put(up(relay_mesh::math::sub(g[*j].t, off)));
                        line(&mut s, area, q, q, [255, 255, 255], 5.);
                    }
                }
                if ask.paint == Paint::Bones || empty {
                    for (j, b) in f.joints.iter().enumerate() {
                        if ask.only.is_some_and(|o| !o.contains(&j)) {
                            continue;
                        }
                        let q = put(up(relay_mesh::math::sub(b.parent.map_or(g[j].t, |p| g[p].t), off)));
                        let r = put(up(relay_mesh::math::sub(g[j].t, off)));
                        // Left warm, right cold, the middle light.
                        let c = match (super::check::twin(&b.name).is_some(), super::check::is_left(&b.name)) { (true, true) => [240, 150, 80], (true, false) => [90, 170, 245], _ => [225, 228, 232] };
                        line(&mut s, area, q, r, c, 2.);
                        line(&mut s, area, r, r, c, 4.);
                    }
                }
            }
            if beside { cx += wide + 2 } else { y += h + 2 }
        }
        if clip.is_some() {
            stamp(&mut s, if beside { 4 } else { cx + 4 }, ry + 4, &format!("{:.2}s", if ask.onion { ask.times.last().copied().unwrap_or(0.) } else { ask.times[i] }));
        }
    }
    s
}

//! Pictures of a figure: standing, and a strip of a clip's frames at one scale, since a move
//! cannot be judged from one still. The floor is drawn, and on asking the bones and the paths
//! they take.

use super::{globals, Clip, Figure};
use crate::gltf::palette;
use crate::view::{Sheet, GROUND};
use relay_mesh::math::V3;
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
}

/// The view named, or three-quarter from `turn` degrees.
pub fn sight(name: &str) -> Option<Sight> {
    Some(match name {
        "front" => Sight::Front,
        "side" => Sight::Side,
        "top" => Sight::Top,
        "solid" | "three-quarter" => Sight::Solid(Camera { turn: 35., tilt: 15. }),
        "back" => Sight::Solid(Camera { turn: 180., tilt: 10. }),
        t => Sight::Solid(Camera { turn: t.parse().ok()?, tilt: 15. }),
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

/// A corner's place, its way out and its colour.
type Corner = (V3, V3, [u8; 4]);

/// What stands round the body in a clip, flat and grey: its corners, one for all that look one way there, and its triangles.
fn around(stage: &super::stage::Stage) -> (Vec<Corner>, Vec<[u32; 3]>) {
    use relay_mesh::math::{cross, sub, unit};
    let (mut corners, mut tris): (Vec<Corner>, Vec<[u32; 3]>) = Default::default();
    for (k, t) in stage.things.iter().enumerate() {
        let c = 118 + (k as u8 % 4) * 16;
        let mut seen: HashMap<([u32; 3], [i32; 3]), u32> = HashMap::new();
        for v in t.mesh.tris() {
            let p = v.map(|v| t.mesh.positions[v as usize]);
            let n = unit(cross(sub(p[1], p[0]), sub(p[2], p[0])));
            tris.push(p.map(|p| *seen.entry((p.map(f32::to_bits), n.map(|x| (x * 50.).round() as i32))).or_insert_with(|| {
                corners.push((p, n, [c, c + 4, c + 10, 255]));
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

/// The strip: a column a time, a row a view.
pub fn strip(f: &Figure, clip: Option<&Clip>, ask: &Ask) -> Sheet {
    let mut drawn = Drawn::new(f, ask.paint);
    let round = clip.map(|c| around(&c.stage)).unwrap_or_default();
    let own = drawn.of.len() as u32;
    drawn.color.extend(round.0.iter().map(|r| r.2));
    drawn.tris.extend(round.1.iter().map(|t| t.map(|v| v + own)));
    let rest = f.rest();
    let pose = |t: f32| clip.map_or_else(|| rest.clone(), |c| c.at(t));
    let amounts = |t: f32| clip.filter(|c| !c.morphs.is_empty()).map(|c| c.morphs[((t * c.fps).round() as usize).min(c.morphs.len() - 1)].clone()).unwrap_or_default();
    // Where the body is, from the bone that carries it.
    let body = f.joints.iter().position(|j| { let n = j.name.to_lowercase(); n.contains("pelvis") || n.contains("hips") }).unwrap_or(0);
    let start = globals(&f.joints, &pose(0.))[body].t;
    let away = |g: &[super::math::Trs]| if ask.follow { [g[body].t[0] - start[0], g[body].t[1] - start[1], 0.] } else { [0.; 3] };
    let shots: Vec<Moment> = ask.times.iter().map(|&t| {
        let p = pose(t);
        let m = f.posed_mesh(&p, &amounts(t));
        let g = globals(&f.joints, &p);
        let off = away(&g);
        let n = m.v3s("normal");
        let at = drawn.of.iter().map(|(v, _)| m.positions[*v as usize]).chain(round.0.iter().map(|r| r.0)).map(|p| up(relay_mesh::math::sub(p, off))).collect();
        let faces = drawn.of.iter().map(|(_, c)| n.map_or([0., 0., 1.], |n| n[*c as usize])).chain(round.0.iter().map(|r| r.1)).map(up).collect();
        (at, faces, g, off)
    }).collect();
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
    let tall = (hi[1] - lo[1]).max(0.01);
    if lo[1] > 0. && lo[1] < tall {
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
    let across = ((1536 / (wide + 2)).max(1) as usize).min(ask.times.len().max(1));
    let rows = ask.times.len().div_ceil(across).max(1);
    // One moment alone has its views side by side.
    let beside = ask.times.len() == 1;
    let deep: u32 = if beside { sizes.iter().map(|s| s.1 + 2).max().unwrap_or(64) } else { sizes.iter().map(|s| s.1 + 2).sum() };
    let across = if beside { ask.views.len() } else { across };
    let (width, height) = (across as u32 * (wide + 2), rows as u32 * deep);
    let mut s = Sheet { width, height, rgba: GROUND.iter().copied().cycle().take((width * height * 4) as usize).collect(), panes: Vec::new() };
    for (i, (at, faces, g, off)) in shots.into_iter().enumerate() {
        let (mut cx, ry) = ((i % across) as u32 * (wide + 2), (i / across) as u32 * deep);
        s.panes.push(crate::view::PaneInfo { view: String::new(), across: None, up: None, area: [cx, ry, wide, deep] });
        let empty = at.is_empty();
        let file = if empty { relay_solid::File::plain(vec![lo, hi, lo], &[[0., 1., 0.]; 3], vec![[0; 4]; 3], vec![[0, 1, 2]]) } else { relay_solid::File::plain(at, &faces, drawn.color.clone(), drawn.tris.clone()) };
        let mesh = relay_solid::Mesh::new(&Default::default(), Some(file)).framed(lo, hi);
        let mut y = ry;
        for (&v, &(_, h)) in ask.views.iter().zip(&sizes) {
            let size = [wide as f32, h as f32];
            if !empty {
                let pic = draw(&mesh, &Shot { size, part: [0, 0, wide, h], sight: v, lit: None, bgra: false });
                crate::view::blit(&mut s.rgba, width, &pic.pixels, pic.width, pic.height, cx, y);
            }
            let area = [cx, y, wide, h];
            if let Some(p) = panes(&mesh, size, v).first().filter(|_| !matches!(v, Sight::Solid(_))) {
                let put = |q: V3| {
                    let (u, w) = match v { Sight::Side => (hi[2] - q[2], hi[1] - q[1]), Sight::Top => (q[0] - lo[0], q[2] - lo[2]), _ => (q[0] - lo[0], hi[1] - q[1]) };
                    [cx as f32 + p.drawn[0] + u / p.across.max(1e-9) * p.drawn[2], y as f32 + p.drawn[1] + w / p.up.max(1e-9) * p.drawn[3]]
                };
                if v != Sight::Top {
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
            stamp(&mut s, if beside { 4 } else { cx + 4 }, ry + 4, &format!("{:.2}s", ask.times[i]));
        }
    }
    s
}

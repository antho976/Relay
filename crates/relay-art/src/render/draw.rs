//! From what is asked for to a picture and what is to be said of it: things posed and put in
//! their places, the camera fitted to them, lamps set round them, and one picture or a sheet drawn.

use super::ask::{Ask, Back, Floor, ThingAsk};
use super::light::World;
use super::material::{to_srgb, Material};
use super::relief::Relief;
use super::mood::{self, Spot};
use super::scene::{Catch, Scene, Thing};
use super::shoot::{develop, Film, Print, Shot};
use super::trace::Rules;
use super::volume::Air;
use crate::rig::Figure;
use rayon::prelude::*;
use relay_mesh::math::{add, dot, len, mul, sub, unit, Xf, V3};
use relay_mesh::{Data, Domain, Mesh};
use serde_json::{json, Value};
use std::sync::Arc;
use std::time::{Duration, Instant};

/// Something to draw, read and made of what it is made of.
pub struct Given {
    pub figure: Arc<Figure>,
    pub mats: Vec<Material>,
    pub ask: ThingAsk,
    /// Where a recipe puts it, before the ask's own place.
    pub put: Xf,
}

/// One picture of a sheet: how the subject is turned and the time of its clips.
#[derive(Debug, Clone, Copy)]
struct Cell {
    turn: f32,
    frame: u32,
    time: f32,
}

pub struct Drawn {
    pub print: Print,
    pub glow: Option<Print>,
    pub relief: Option<Relief>,
    /// What the pictures of a sheet are and where, for a game to cut them out by.
    pub sheet: Option<Value>,
    /// A film's pictures, when one was asked for; `print` is then its first.
    pub film: Vec<Print>,
    pub report: Value,
}

impl Given {
    fn clip<'a>(&'a self, ask: &'a Ask) -> Result<Option<&'a crate::rig::Clip>, String> {
        let sheet = ask.sheet.as_ref();
        let whole = sheet.and_then(|s| s.clip.as_deref()).or(ask.video.as_ref().and_then(|v| v.clip.as_deref()));
        match (&self.ask.clip, whole) {
            (Some(c), _) => self.figure.need(Some(c)).map(Some),
            // A sheet's clip moves all that have it; what has none stands still.
            (None, Some(c)) => Ok(self.figure.clip(c)),
            (None, None) if sheet.is_some_and(|s| s.frames > 1) && !self.figure.clips.is_empty() => self.figure.need(None).map(Some),
            // A film of one that moves shows it moving, unless it is only turned round.
            (None, None) if ask.video.as_ref().is_some_and(|v| v.turn.is_none()) && !self.figure.clips.is_empty() => self.figure.need(None).map(Some),
            _ => Ok(None),
        }
        .map_err(|e| format!("{}: {e}", self.figure.name))
    }

    fn mesh(&self, clip: Option<&crate::rig::Clip>, cell: &Cell) -> Mesh {
        let Some(c) = clip else { return self.figure.mesh.clone() };
        let t = self.ask.time + cell.time;
        let long = c.length();
        let t = if round_again(c) && long > 0. && t > long { t.rem_euclid(long) } else { t.clamp(0., long) };
        // Face shapes change by frame as bones do.
        let at = t * c.fps;
        let i = (at as usize).min(c.morphs.len().saturating_sub(1));
        let amounts = match (c.morphs.get(i), c.morphs.get(i + 1)) {
            (Some(a), Some(b)) => a.iter().zip(b).map(|(a, b)| a + (b - a) * (at - i as f32).clamp(0., 1.)).collect(),
            (Some(a), None) => a.clone(),
            _ => Vec::new(),
        };
        self.figure.posed_mesh(&c.at(t), &amounts)
    }

    fn place(&self, cell: &Cell) -> Xf {
        let d = |v: V3| v.map(|x| x as f64);
        Xf::rotate(2, cell.turn as f64).then_after(&Xf::at_rot(d(self.ask.at), d(self.ask.rot))).then_after(&Xf::scale([self.ask.scale as f64; 3])).then_after(&self.put)
    }
}

/// The top of something, given its triangles' corners, and how far it reaches. Seen from above: what is
/// too thin to stand anything on, as the chain a censer hangs by, is not its top.
fn top(points: &[V3]) -> Option<(V3, Option<f32>)> {
    const N: usize = 24;
    let (lo, hi) = points.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |a, p| (std::array::from_fn(|k| a.0[k].min(p[k])), std::array::from_fn(|k| a.1[k].max(p[k]))));
    if points.is_empty() || lo.iter().chain(&hi).any(|x| !x.is_finite()) {
        return None;
    }
    let size = sub(hi, lo);
    let step = [size[0], size[1]].map(|s| s.max(1e-9) / N as f32);
    let mut high = vec![f32::MIN; N * N];
    for t in points.as_chunks::<3>().0 {
        let [a, b, c] = t.map(|p| [(p[0] - lo[0]) / step[0] - 0.5, (p[1] - lo[1]) / step[1] - 0.5, p[2]]);
        let turn = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
        if turn.abs() < 1e-9 {
            continue;
        }
        let range = |k: usize| (a[k].min(b[k]).min(c[k]).ceil().max(0.) as usize, (a[k].max(b[k]).max(c[k]).floor().max(-1.) + 1.).min(N as f32) as usize);
        for y in range(1).0..range(1).1 {
            for x in range(0).0..range(0).1 {
                let (px, py) = (x as f32, y as f32);
                let v = ((b[0] - a[0]) * (py - a[1]) - (b[1] - a[1]) * (px - a[0])) / turn;
                let u = ((px - a[0]) * (c[1] - a[1]) - (py - a[1]) * (c[0] - a[0])) / turn;
                if u >= -1e-4 && v >= -1e-4 && u + v <= 1.0002 {
                    let h = &mut high[y * N + x];
                    *h = h.max(a[2] + (b[2] - a[2]) * u + (c[2] - a[2]) * v);
                }
            }
        }
    }
    // Where it is three places wide both ways, and how high it is all over that.
    let flat: Vec<(usize, usize, f32)> = (0..(N - 2) * (N - 2)).map(|i| (i % (N - 2), i / (N - 2))).map(|(x, y)| (x, y, (0..9).map(|k| high[(y + k / 3) * N + x + k % 3]).fold(f32::MAX, f32::min))).filter(|f| f.2 > f32::MIN).collect();
    let best = flat.iter().map(|f| f.2).fold(f32::MIN, f32::max);
    let at = if flat.is_empty() {
        let near: Vec<&V3> = points.iter().filter(|p| p[2] >= hi[2] - size[2] * 0.12).collect();
        let k = 1. / near.len().max(1) as f32;
        [near.iter().map(|p| p[0]).sum::<f32>() * k, near.iter().map(|p| p[1]).sum::<f32>() * k, hi[2]]
    } else {
        // The middle of what is highest.
        let near: Vec<_> = flat.iter().filter(|f| f.2 >= best - (best - lo[2]) * 0.12).collect();
        let k = 1. / near.len() as f32;
        [lo[0] + (near.iter().map(|f| f.0 as f32).sum::<f32>() * k + 1.5) * step[0], lo[1] + (near.iter().map(|f| f.1 as f32).sum::<f32>() * k + 1.5) * step[1], best]
    };
    Some((at, Some(len(size) / 2.)))
}

/// The corners of what bears a name: a thing, or what of it is of a material, as it is in the file or
/// as the recipe called it before it was painted.
fn part_of(name: &str, g: &Given, clip: Option<&crate::rig::Clip>, cell: &Cell) -> Option<Vec<V3>> {
    let xf = g.place(cell);
    let whole = g.ask.of == name || g.figure.name == name;
    let own = |i: Option<usize>, layer: &'static str| i.map(|i| (layer, i as u32));
    let pick = own(g.mats.iter().position(|m| m.name == name), "mat").or_else(|| own(g.figure.named.iter().position(|n| n == name), "named")).or_else(|| own(g.figure.parts.iter().position(|n| n == name), "part"));
    if !whole && pick.is_none() {
        return None;
    }
    let m = g.mesh(clip, cell);
    let faces = pick.filter(|_| !whole).map(|(layer, i)| (m.u32s(layer), i));
    let points: Vec<V3> = m.corner_verts.iter().enumerate().filter(|(c, _)| faces.is_none_or(|(of, i)| of.map_or(0, |f| f[c / 3]) == i)).map(|(_, v)| xf.point(m.positions[*v as usize])).collect();
    (!points.is_empty()).then_some(points)
}

/// What the camera is told to fill the picture with, of all that is in it.
fn close(s: &Spot, near: Option<f32>, tall: f32, given: &[Given], clips: &[Option<&crate::rig::Clip>], cells: &[Cell], points: &[V3]) -> Result<Vec<V3>, String> {
    let mut out: Vec<V3> = Vec::new();
    for c in cells {
        let own = match s { Spot::Of(n, _) => given.iter().zip(clips).find_map(|(g, clip)| part_of(n, g, *clip, c)), Spot::At(_) => None };
        match (own, near) {
            (Some(own), None) => out.extend(own),
            // So far round the middle of it, whatever is there.
            (own, near) => {
                let r = near.unwrap_or(tall * 0.12);
                let p = match own {
                    Some(own) => { let (lo, hi) = own.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|k| a[k].min(p[k])), std::array::from_fn(|k| b[k].max(p[k])))); mul(add(lo, hi), 0.5) }
                    None => placed(s, given, clips, c)?.0,
                };
                let there: Vec<V3> = points.iter().filter(|q| len(sub(**q, p)) < r).copied().collect();
                if there.len() < 12 {
                    out.extend((0..6).map(|k| { let mut q = p; q[k / 2] += if k % 2 == 0 { r } else { -r }; q }));
                }
                out.extend(there);
            }
        }
    }
    Ok(out)
}

/// Where a named part of the picture is: the top of a thing or of what is made of a material, or a bone.
fn find(name: &str, given: &[Given], clips: &[Option<&crate::rig::Clip>], cell: &Cell) -> Result<(V3, Option<f32>), String> {
    let mut all: Vec<&str> = Vec::new();
    for (g, clip) in given.iter().zip(clips) {
        if let Some(p) = part_of(name, g, *clip, cell).and_then(|p| top(&p)) {
            return Ok(p);
        }
        // A bone, or a place on it as a recipe says one: `head+0,.1,.12`, `spine_04:.5@0`. It goes with the bone.
        if let Some(j) = g.figure.joint(name.split(['+', ':', '@']).next().unwrap_or(name)) {
            let pose = clip.map_or_else(|| g.figure.rest(), |c| c.at(g.ask.time + cell.time));
            let now = crate::rig::globals(&g.figure.joints, &pose)[j];
            let xf = g.place(cell);
            if g.figure.joints[j].name == name {
                return Ok((xf.point(now.t), None));
            }
            let rest = crate::rig::globals(&g.figure.joints, &g.figure.rest());
            let bones = crate::rig::mount::bones(&g.figure, &rest);
            let at = if name.contains('@') {
                crate::rig::mount::point(&bones, &relay_mesh::bvh::Bvh::of(&g.figure.mesh), name)?.0
            } else {
                let [x, y, z, ..] = crate::star_lines::look(&bones, name).map_err(|e| e.to_string())?;
                [x as f32, y as f32, z as f32]
            };
            return Ok((xf.point(now.point(crate::rig::math::Trs::at(at).from(&rest[j]).t)), None));
        }
        all.push(&g.figure.name);
        all.extend(g.mats.iter().map(|m| m.name.as_str()));
        all.extend(g.figure.joints.iter().map(|j| j.name.as_str()));
    }
    Err(match crate::starlib::nearest(name, &all) {
        Some(n) => format!("nothing in the picture is named {name:?}; did you mean {n:?}?"),
        None => format!("nothing in the picture is named {name:?}; a thing, a material or a bone is, or say a place [x, y, z]: {}", all.iter().take(30).copied().collect::<Vec<_>>().join(", ")),
    })
}

/// A place, and how far what is there reaches when it is a thing.
fn placed(s: &Spot, given: &[Given], clips: &[Option<&crate::rig::Clip>], cell: &Cell) -> Result<(V3, Option<f32>), String> {
    match s {
        Spot::At(p) => Ok((*p, None)),
        Spot::Of(n, off) => find(n, given, clips, cell).map(|(p, r)| (add(p, *off), r)),
    }
}

/// Where a halo goes when it is not said: behind a figure's head, or behind the top of anything else.
fn halo_place(h: &mood::HaloAsk, given: &[Given], clips: &[Option<&crate::rig::Clip>], cell: &Cell, tall: f32) -> Result<(V3, f32), String> {
    let r = h.r.unwrap_or(tall * 0.155);
    if let Some(s) = &h.at {
        return Ok((placed(s, given, clips, cell)?.0, r));
    }
    for g in given.iter().filter(|g| g.ask.seen) {
        for n in ["head", "Head", "mixamorig:Head", "DEF-spine.006", "neck_01"] {
            if g.figure.joint(n).is_some() {
                let p = find(n, std::slice::from_ref(g), &clips[..1], cell)?.0;
                return Ok((add(p, [0., tall * 0.055, tall * 0.045]), r));
            }
        }
    }
    let g = given.iter().find(|g| g.ask.seen).ok_or("nothing in the picture is seen")?;
    let p = find(&g.ask.of, given, clips, cell)?.0;
    Ok((add(p, [0., tall * 0.07, -tall * 0.09]), r))
}

/// Whether a clip ends as it began; files do not say which of theirs do.
fn round_again(c: &crate::rig::Clip) -> bool {
    let (Some(a), Some(b)) = (c.frames.first(), c.frames.last()) else { return false };
    c.looped || c.frames.len() > 2 && a.iter().zip(b).all(|(a, b)| {
        let same: f32 = a.r.iter().zip(&b.r).map(|(a, b)| a * b).sum();
        len(sub(a.t, b.t)) < 2e-3 && same.abs() > 0.9998
    })
}

pub(super) fn round(x: f32, by: f32) -> f64 {
    (x as f64 * by as f64).round() / by as f64
}

/// Draws it. `world` is what the ask's own surroundings are, read; `floor` what a solid floor is made of.
pub fn draw(given: &[Given], ask: &Ask, world: Option<World>, floor: Option<Material>) -> Result<Drawn, String> {
    let start = Instant::now();
    let clips = given.iter().map(|g| g.clip(ask)).collect::<Result<Vec<_>, _>>()?;
    let lead = clips.iter().flatten().next().copied();
    let film = ask.video.as_ref().map(|v| -> Result<Vec<Cell>, String> {
        if let Some(c) = v.clip.as_deref().filter(|_| lead.is_none()) {
            return Err(format!("video has clip {c:?}, and nothing in the picture has one of that name"));
        }
        let long = lead.map(|c| c.length()).filter(|l| *l > 0.);
        // What moves is shown as long as it lasts, twice when it goes round; what does not is turned round.
        let seconds = v.seconds.unwrap_or_else(|| match lead { Some(c) if long.is_some() => c.length() * if round_again(c) && c.length() < 3. { 2. } else { 1. }, _ => 4. });
        let n = (seconds * v.fps).round().max(1.) as usize;
        if n > 1800 {
            return Err(format!("video is {n} pictures; 1800 are the most: fewer seconds, or a lower fps"));
        }
        let turn = v.turn.unwrap_or(if long.is_none() && ask.mood.smoke.is_empty() { 360. } else { 0. });
        Ok((0..n).map(|i| Cell { turn: turn * i as f32 / n as f32, frame: i as u32, time: i as f32 / v.fps }).collect())
    }).transpose()?;
    let cells: Vec<Cell> = match &ask.sheet {
        _ if film.is_some() => film.unwrap_or_default(),
        None => vec![Cell { turn: 0., frame: 0, time: 0. }],
        Some(s) => {
            let named = s.clip.as_deref();
            if let Some(c) = named.filter(|_| lead.is_none()) {
                let has: Vec<&str> = given.iter().flat_map(|g| &g.figure.clips).map(|c| c.name.as_str()).collect();
                return Err(if has.is_empty() { format!("sheet has clip {c:?}, and nothing in the picture has clips") } else { format!("no clip named {c}; there are {}", has.join(", ")) });
            }
            if s.frames > 1 && lead.is_none() {
                return Err("sheet has frames, and nothing in the picture has a clip".into());
            }
            // The last frame of one that goes round is its first: it is not drawn twice.
            let (long, parts) = lead.map_or((0., 1.), |c| (c.length(), if round_again(c) { s.frames as f32 } else { (s.frames - 1).max(1) as f32 }));
            s.turns.iter().flat_map(|t| (0..s.frames).map(move |f| Cell { turn: *t, frame: f, time: long * f as f32 / parts })).collect()
        }
    };

    // Everything that is ever in the picture fits it, and all of a sheet is drawn at one scale.
    let points: Vec<V3> = cells.par_iter().flat_map_iter(|c| {
        given.iter().zip(&clips).filter(|(g, _)| g.ask.seen).flat_map(|(g, clip)| {
            let (m, xf) = (g.mesh(*clip, c), g.place(c));
            // Only what faces are made of: a stray point is not seen.
            let mut used = vec![false; m.positions.len()];
            m.corner_verts.iter().for_each(|v| used[*v as usize] = true);
            m.positions.iter().zip(used).filter(|(_, u)| *u).map(|(p, _)| xf.point(*p)).collect::<Vec<_>>()
        }).collect::<Vec<_>>()
    }).collect();
    if points.is_empty() {
        return Err("nothing in the picture is seen: every part of `of` is empty or has seen=False".into());
    }
    if points.iter().flatten().any(|x| !x.is_finite()) {
        return Err("a point of what is drawn is not a number".into());
    }
    let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
    points.iter().for_each(|p| (0..3).for_each(|k| (lo[k], hi[k]) = (lo[k].min(p[k]), hi[k].max(p[k]))));
    let mid = mul(add(lo, hi), 0.5);
    let r = points.iter().map(|p| len(sub(*p, mid))).fold(0f32, f32::max).max(1e-5);
    let mut camera = ask.camera.clone();
    for (k, s) in ask.camera.named.iter().enumerate() {
        let at = s.as_ref().map(|s| placed(s, given, &clips, &cells[0])).transpose()?.map(|p| p.0);
        let to = if k == 0 { &mut camera.to } else { &mut camera.focus };
        *to = to.or(at);
    }
    let eye = match &camera.on {
        None => camera.fit(ask.size, points.iter().copied(), mid, r),
        Some(s) => {
            let some = close(s, camera.near, hi[2] - lo[2], given, &clips, &cells, &points)?;
            let (lo, hi) = some.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|k| a[k].min(p[k])), std::array::from_fn(|k| b[k].max(p[k]))));
            let mid = mul(add(lo, hi), 0.5);
            let r = some.iter().map(|p| len(sub(*p, mid))).fold(0f32, f32::max).max(1e-5);
            camera.fit(ask.size, some.iter().copied(), mid, r)
        }
    };
    // How far off along the view it begins and ends, for its depth.
    let span = points.iter().map(|p| dot(sub(eye.at, *p), eye.back)).fold([f32::MAX, f32::MIN], |a, z| [a[0].min(z), a[1].max(z)]);
    drop(points);
    let tall = hi[2] - lo[2];
    // A quick look has its air found coarsely.
    let fine = if ask.draft { 0.45 } else { 1. };
    let steps: Vec<Vec<usize>> = ask.mood.smoke.iter().map(|s| { let mut t: Vec<usize> = cells.iter().map(|c| s.step(c.time)).collect(); t.sort_unstable(); t.dedup(); t }).collect();
    let clouds: Vec<Vec<Arc<crate::fluid::Cloud>>> = ask.mood.smoke.iter().zip(&steps).map(|(s, t)| s.plume(if ask.draft { 0.5 } else { 1. }).at(t)).collect();

    let (mut lights, set) = ask.light.lights(mid, r, eye.back);
    lights.extend(ask.lights.iter().map(|l| l.light(mid)));
    lights.extend(ask.mood.rays.iter().map(|x| x.light(mid, r, eye.back)));
    let world = Arc::new(world.unwrap_or(set));
    let ground = ask.floor_z.unwrap_or(lo[2]);
    let catch = matches!(ask.floor, Floor::Shadow(_)).then_some(Catch { z: ground - r * 1e-4, color: 0.3 });
    let paper = match (&ask.floor, floor) {
        (Floor::Solid { curve, .. }, Some(m)) => Some((paper(ground - r * 1e-4, mid, r, eye.back, *curve), [m])),
        _ => None,
    };
    let exposure = ask.exposure.exp2();
    let rules = Rules {
        depth: ask.depth, caustics: ask.caustics, clamp: 6. / exposure, world: ask.back == Back::World,
        behind: match ask.back { Back::Color(c) => c, _ => [0.4; 3] },
    };
    let shadow = if let Floor::Shadow(k) = ask.floor { k } else { 0. };
    let end = start + Duration::from_secs_f32(ask.seconds.unwrap_or(120.));

    let mut notes: Vec<String> = Vec::new();
    let tris: usize = given.iter().map(|g| g.figure.mesh.faces()).sum();
    // Small pictures are drawn many at once; as many as their triangles leave room for.
    let once = (256_000_000 / (tris * 260 + ask.size[0] as usize * ask.size[1] as usize * 140 + 1)).clamp(1, rayon::current_num_threads());
    let mut drawn: Vec<(Print, Option<Print>, Option<Relief>, Said)> = Vec::with_capacity(cells.len());
    for (i, some) in cells.chunks(once).enumerate() {
        let left = cells.len().div_ceil(once) - i;
        let until = Instant::now() + end.saturating_duration_since(Instant::now()) / left as u32;
        let made: Vec<_> = some.par_iter().with_max_len(1).map(|c| {
            let meshes: Vec<Mesh> = given.iter().zip(&clips).map(|(g, clip)| g.mesh(*clip, c)).collect();
            let mut things: Vec<Thing> = given.iter().zip(&meshes).map(|(g, m)| Thing { mesh: m, mats: &g.mats, xf: g.place(c), seen: g.ask.seen, subject: true }).collect();
            if let Some((m, mats)) = &paper {
                things.push(Thing { mesh: m, mats, xf: Xf::IDENTITY, seen: true, subject: false });
            }
            let ring = ask.mood.halo.as_ref().map(|h| halo_place(h, given, &clips, c, tall).map(|(at, r)| { let (m, mat) = mood::halo(h, at, r); (m, [mat], at) })).transpose()?;
            if let Some((m, mats, _)) = &ring {
                things.push(Thing { mesh: m, mats, xf: Xf::IDENTITY, seen: true, subject: false });
            }
            let mut lights = lights.clone();
            let puffs = ask.mood.smoke.iter().enumerate().map(|(i, s)| {
                let k = steps[i].binary_search(&s.step(c.time)).expect("each cell's step is among them");
                let (at, own) = placed(&s.from, given, &clips, c)?;
                Ok(s.puff(clouds[i][k].clone(), at, own.map_or(r, |o| o.min(r))))
            }).collect::<Result<Vec<_>, String>>()?;
            let unseen: Vec<String> = puffs.iter().enumerate().filter(|(_, p)| [0., 0.5, 1.].iter().all(|k| eye.see(add(p.at, [0., 0., p.size * k])).iter().any(|x| !(0. ..=1.).contains(x)))).map(|(i, p)| format!("smoke[{i}] is outside the picture: it starts at [{:.2}, {:.2}, {:.2}] and goes up {:.2} m; `from` a place in view, or `off`", p.at[0], p.at[1], p.at[2], p.size)).collect();
            let air = Air::new(mood::thin(&ask.mood, mid, r, ground, eye.back), puffs, fine);
            lights.extend(air.lamps().into_iter().take(26usize.saturating_sub(lights.len())));
            let mut scene = Scene::new(&things, lights, world.clone(), catch);
            scene.notes.extend(unseen);
            let shot = Shot { size: ask.size, samples: ask.samples, noise: ask.noise, until: Some(until), seed: ask.seed, rules, exposure, clean: ask.denoise };
            if !air.is_empty() {
                scene.air = Some(Box::new(air));
                scene.light_air(&eye, ask.size, &rules, ask.seed);
            }
            if !ask.exact {
                super::pool::fill(&mut scene, &eye, &shot, mid, r);
            }
            let mut film = develop(&scene, &eye, &shot, ask.glow);
            let bytes = scene.bytes();
            let relief = ask.relief.map(|_| Relief::of(&scene, &eye, ask.size, ask.seed, span));
            if let Some(b) = &ask.mood.behind {
                let on = ring.as_ref().map_or_else(|| add(mid, mul(eye.up, r * 0.3)), |r| r.2);
                b.under(&mut film, eye.see(on));
            }
            for m in &ask.mood.motes {
                m.over(&mut film, &scene, &eye, mid, r, c.time);
            }
            drop(scene.tris);
            if ask.bloom > 0. {
                film.bloom(ask.bloom, exposure);
            }
            let mut print = film.print(ask.tone, exposure, if let Back::Color(c) = ask.back { Some(c) } else { None }, shadow);
            if ask.mood.grade.is_some() || ask.mood.vignette > 0. {
                mood::finish(&mut print, ask.mood.grade.as_ref(), ask.mood.vignette);
            }
            let said = Said::of(&film, &print, exposure, bytes);
            Ok((print, ask.glow.then(|| film.glow()), relief, said, scene.notes))
        }).collect::<Result<_, String>>()?;
        for (p, g, r, s, n) in made {
            notes.extend(n);
            drawn.push((p, g, r, s));
        }
    }
    notes.sort();
    notes.dedup();

    let all = Said::all(drawn.iter().map(|d| &d.3), ask.size);
    let mut report = all.told(ask);
    report["render_ms"] = json!(round(start.elapsed().as_secs_f32() * 1e3, 10.));
    report["tris"] = json!(tris);
    if !notes.is_empty() {
        report["notes"] = json!(notes);
    }
    if ask.relief.is_some() {
        report["depth_span"] = json!(span.map(|z| round(z, 1e4)));
    }
    if let Some(v) = &ask.video {
        report["frames"] = json!(cells.len());
        report["seconds"] = json!(round(cells.len() as f32 / v.fps, 100.));
        if let Some(c) = lead {
            report["clip"] = json!(c.name);
        }
        let film: Vec<Print> = drawn.into_iter().map(|d| d.0).collect();
        return Ok(Drawn { print: film[0].clone(), glow: None, relief: None, sheet: None, film, report });
    }
    let Some(s) = &ask.sheet else {
        let (print, glow, relief, _) = drawn.remove(0);
        return Ok(Drawn { print, glow, relief, sheet: None, film: Vec::new(), report });
    };
    // A row a way round, its frames along it; ways alone in rows about as many as they are long.
    let (n, [w, h], gap) = (cells.len(), ask.size.map(|s| s as usize), s.gap as usize);
    let cols = s.cols.unwrap_or(if s.frames > 1 { s.frames } else if n <= 16 && n * w <= 4096 { n as u32 } else { (n as f32).sqrt().ceil() as u32 }).min(n as u32) as usize;
    let whole = [cols * (w + gap) - gap, n.div_ceil(cols) * (h + gap) - gap];
    if whole.iter().any(|x| *x > 16384) || whole[0] * whole[1] > 80_000_000 {
        return Err(format!("the sheet would be {} by {} pixels; 16384 a side and 80 million in all is the most: a smaller size, fewer frames or other cols", whole[0], whole[1]));
    }
    let mut sheet = Print::empty(whole);
    let mut glows = ask.glow.then(|| Print::empty(whole));
    let mut reliefs = ask.relief.map(|_| Relief::empty(whole));
    let mut told = Vec::new();
    for (i, (c, (p, g, r, _))) in cells.iter().zip(&drawn).enumerate() {
        let (x, y) = (i % cols * (w + gap), i / cols * (h + gap));
        sheet.put(p, x, y);
        if let (Some(all), Some(g)) = (&mut glows, g) {
            all.put(g, x, y);
        }
        if let (Some(all), Some(r)) = (&mut reliefs, r) {
            all.put(r, x, y);
        }
        let mut v = json!({"x": x, "y": y, "turn": round(c.turn, 100.), "frame": c.frame});
        if lead.is_some() {
            v["time"] = json!(round(c.time, 1000.));
        }
        told.push(v);
    }
    let pivot = eye.see([0.; 3]);
    let mut v = json!({"size": whole, "cell": [w, h], "pivot": [round(pivot[0] * w as f32, 10.), round(pivot[1] * h as f32, 10.)], "turns": s.turns.len(), "frames": s.frames, "cells": told});
    if eye.flat {
        v["pixels_per_metre"] = json!(round(w as f32 / (2. * eye.half[0]), 100.));
    }
    if let Some(c) = lead {
        (v["clip"], v["loop"]) = (json!(c.name), json!(round_again(c)));
        let parts = if round_again(c) { s.frames } else { s.frames.saturating_sub(1) };
        if c.length() > 0. && parts > 0 {
            v["fps"] = json!(round(parts as f32 / c.length(), 100.));
        }
    }
    Ok(Drawn { print: sheet, glow: glows, relief: reliefs, sheet: Some(v), film: Vec::new(), report })
}

/// A sheet of paper as a studio has it: flat under the subject, curving up behind it, too wide to see the end of.
fn paper(z: f32, mid: V3, r: f32, back: V3, curve: bool) -> Mesh {
    let flat = back[0].hypot(back[1]);
    let to = if flat < 1e-3 { [0., -1., 0.] } else { unit([back[0], back[1], 0.]) };
    let side = [-to[1], to[0], 0.];
    // Forward and up along the paper, from behind the camera to over the subject.
    let mut line: Vec<([f32; 2], [f32; 2])> = vec![([60., 0.], [0., 1.])];
    if curve {
        let (start, bend) = (-4.5, 4.);
        line.extend((0..=24).map(|i| {
            let (s, c) = (i as f32 / 24. * std::f32::consts::FRAC_PI_2).sin_cos();
            ([start - bend * s, bend * (1. - c)], [s, c])
        }));
        line.push(([start - bend, 40.], [1., 0.]));
    } else {
        line.push(([-400., 0.], [0., 1.]));
    }
    let at = |q: [f32; 2], x: f32| add([mid[0], mid[1], z], add(add(mul(to, q[0] * r), mul(side, x * r)), [0., 0., q[1] * r]));
    let wide = if curve { 60. } else { 400. };
    let points: Vec<V3> = line.iter().flat_map(|(q, _)| [at(*q, -wide), at(*q, wide)]).collect();
    let ways: Vec<V3> = line.iter().map(|(_, n)| unit(add(mul(to, n[0]), [0., 0., n[1]]))).collect();
    let tris: Vec<[u32; 3]> = (0..line.len() as u32 - 1).flat_map(|i| [[i * 2, i * 2 + 1, i * 2 + 2], [i * 2 + 1, i * 2 + 3, i * 2 + 2]]).collect();
    let mut m = Mesh::from_triangles(points, &tris);
    let n: Vec<V3> = tris.iter().flatten().map(|v| ways[*v as usize / 2]).collect();
    m.set_layer("normal", Domain::Corner, Data::V3(Arc::new(n)));
    // One metre of paper is one of its picture.
    let uv: Vec<[f32; 2]> = tris.iter().flatten().map(|v| {
        let i = *v as usize;
        let along: f32 = line[..i / 2 + 1].windows(2).map(|w| (w[0].0[0] - w[1].0[0]).hypot(w[0].0[1] - w[1].0[1])).sum();
        [if i.is_multiple_of(2) { -wide * r } else { wide * r }, along * r]
    }).collect();
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    m
}

// ------------------------------------------------------------------ what is said of a picture

/// What is measured of one picture, so that it need not be looked at to know if it came out.
#[derive(Debug, Clone, Default)]
struct Said {
    samples: f32,
    top: u32,
    noise: f32,
    worst: (f32, [u32; 2]),
    done: bool,
    late: bool,
    /// Pixels of the subject, of all.
    seen: f32,
    all: f32,
    /// Those with no detail left: white, black.
    blown: f32,
    dark: f32,
    bright: f32,
    /// Where it is, in pixels, the last ones in it.
    area: Option<[u32; 4]>,
    /// The sides it is cut by: left, top, right, bottom; and those its shadow is.
    cut: [bool; 4],
    shade: [bool; 4],
    bytes: usize,
}

/// Sets that are dark because they are to be.
const DARK: &[&str] = &["night", "hero", "forge", "moon", "crypt"];
const SIDES: [&str; 4] = ["left", "top", "right", "bottom"];

impl Said {
    fn of(f: &Film, p: &Print, exposure: f32, bytes: usize) -> Said {
        let [w, h] = f.size;
        let mut s = Said { samples: f.mean, top: f.top, noise: f.noise, worst: f.worst, done: f.done, late: f.late, all: (w * h) as f32, bytes, ..Default::default() };
        for i in 0..w * h {
            let (x, y, k) = (i % w, i / w, f.subject[i]);
            let on = [x == 0, y == 0, x + 1 == w, y + 1 == h];
            let [lit, bare] = f.shade[i];
            if bare > 0. && lit < bare * 0.75 {
                (0..4).filter(|e| on[*e]).for_each(|e| s.shade[e] = true);
            }
            if k <= 0. {
                continue;
            }
            s.seen += k;
            if k > 0.5 {
                let a = s.area.get_or_insert([x as u32, y as u32, x as u32, y as u32]);
                *a = [a[0].min(x as u32), a[1].min(y as u32), a[2].max(x as u32), a[3].max(y as u32)];
                (0..4).filter(|e| on[*e]).for_each(|e| s.cut[e] = true);
            }
            let q = p.px[i];
            let c = [q[0], q[1], q[2]].map(|c| to_srgb(c / q[3].max(1e-4)));
            // White from light and not white of itself: what is over what a screen shows.
            s.blown += if c[0].min(c[1]).min(c[2]) > 0.985 && f.light[i][1] * exposure > 1.3 { k } else { 0. };
            s.dark += if q[3] > 0.5 && c[0].max(c[1]).max(c[2]) < 0.035 { k } else { 0. };
            s.bright += (c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722).min(1.) * k;
        }
        s
    }

    /// Many pictures as one; the area is where any has something, in the picture's own pixels.
    fn all<'a>(list: impl Iterator<Item = &'a Said>, _size: [u32; 2]) -> Said {
        let list: Vec<&Said> = list.collect();
        let n = list.len().max(1) as f32;
        let mut s = Said { done: true, ..Default::default() };
        for x in list {
            s.samples += x.samples / n;
            s.top = s.top.max(x.top);
            s.noise += x.noise * x.noise / n;
            if x.worst.0 > s.worst.0 {
                s.worst = x.worst;
            }
            s.done &= x.done;
            s.late |= x.late;
            (s.seen, s.all, s.blown, s.dark, s.bright) = (s.seen + x.seen, s.all + x.all, s.blown + x.blown, s.dark + x.dark, s.bright + x.bright);
            s.area = match (s.area, x.area) {
                (Some(a), Some(b)) => Some([a[0].min(b[0]), a[1].min(b[1]), a[2].max(b[2]), a[3].max(b[3])]),
                (a, b) => a.or(b),
            };
            (0..4).for_each(|k| (s.cut[k], s.shade[k]) = (s.cut[k] || x.cut[k], s.shade[k] || x.shade[k]));
            s.bytes = s.bytes.max(x.bytes);
        }
        s.noise = s.noise.sqrt();
        s
    }

    fn told(&self, ask: &Ask) -> Value {
        let part = |x: f32| round(100. * x / self.seen.max(1e-6), 10.);
        let sides = |s: &[bool; 4]| SIDES.iter().zip(s).filter(|(_, on)| **on).map(|(s, _)| *s).collect::<Vec<_>>();
        let coverage = 100. * self.seen / self.all.max(1.);
        let mut find: Vec<String> = Vec::new();
        let cut = sides(&self.cut);
        if self.seen <= 0. {
            find.push("the subject is not in the picture: leave out camera from and to, and it is fitted".into());
        } else {
            if !cut.is_empty() {
                find.push(format!("the subject is cut by the {} of the picture: a smaller camera fill, or leave out from, to and across", cut.join(" and ")));
            } else if coverage < 4. {
                find.push(format!("the subject is {coverage:.1}% of the picture: a longer lens, a larger fill, or a size nearer its shape"));
            }
            if part(self.blown) > 4. {
                find.push(format!("{}% of the subject is burnt out to white: exposure -0.5, or a lower light power", part(self.blown)));
            }
            let bright = self.bright / self.seen;
            if bright < 0.16 && part(self.dark) <= 50. && !DARK.contains(&ask.light.preset.as_str()) {
                find.push(format!("it is dark (brightness {bright:.2} of 1): exposure +0.7, unless what it is made of is"));
            }
            if part(self.dark) > 50. && !DARK.contains(&ask.light.preset.as_str()) {
                find.push(format!("{}% of the subject is black: exposure +0.7, or a light nearer the camera", part(self.dark)));
            }
        }
        let shade = sides(&self.shade);
        if matches!(ask.floor, Floor::Shadow(_)) && !shade.is_empty() && ask.back == Back::Clear {
            find.push(format!("the shadow runs out of the picture at the {}: seen only where this is laid over something else, and then: a light from higher up, a smaller camera fill, or a floor of its own (floor={{\"shadow\": 0.8, \"mat\": \"#3b2a1c\"}})", shade.join(" and ")));
        }
        if !self.done && self.noise > ask.noise * 1.5 {
            find.push(format!("it is noisy still ({:.3} where {} was asked, worst at pixel {:?}): more {}", self.noise, ask.noise, self.worst.1, if self.late { "seconds" } else { "samples" }));
        }
        json!({
            "samples": {"mean": round(self.samples, 1.), "most": self.top}, "noise": round(self.noise, 1e4), "noise_worst": {"noise": round(self.worst.0, 1e4), "at": self.worst.1},
            "stopped_by": if self.late { "time" } else if self.done { "clean" } else { "samples" },
            "subject": {"covers": round(coverage, 10.), "box": self.area, "brightness": round(self.bright / self.seen.max(1e-6), 100.), "white": part(self.blown), "black": part(self.dark)},
            "findings": find, "scene_mb": round(self.bytes as f32 / 1e6, 10.),
        })
    }
}


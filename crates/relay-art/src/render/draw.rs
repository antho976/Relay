//! From what is asked for to a picture and what is to be said of it: things posed and put in
//! their places, the camera fitted to them, lamps set round them, and one picture or a sheet drawn.

use super::ask::{Ask, Back, Floor, ThingAsk};
use super::light::World;
use super::material::{to_srgb, Material};
use super::relief::Relief;
use super::scene::{Catch, Scene, Thing};
use super::shoot::{develop, Film, Print, Shot};
use super::trace::Rules;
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
    pub report: Value,
}

impl Given {
    fn clip<'a>(&'a self, ask: &'a Ask) -> Result<Option<&'a crate::rig::Clip>, String> {
        let sheet = ask.sheet.as_ref();
        let whole = sheet.and_then(|s| s.clip.as_deref());
        match (&self.ask.clip, whole) {
            (Some(c), _) => self.figure.need(Some(c)).map(Some),
            // A sheet's clip moves all that have it; what has none stands still.
            (None, Some(c)) => Ok(self.figure.clip(c)),
            (None, None) if sheet.is_some_and(|s| s.frames > 1) && !self.figure.clips.is_empty() => self.figure.need(None).map(Some),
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

/// Whether a clip ends as it began; files do not say which of theirs do.
fn round_again(c: &crate::rig::Clip) -> bool {
    let (Some(a), Some(b)) = (c.frames.first(), c.frames.last()) else { return false };
    c.looped || c.frames.len() > 2 && a.iter().zip(b).all(|(a, b)| {
        let same: f32 = a.r.iter().zip(&b.r).map(|(a, b)| a * b).sum();
        len(sub(a.t, b.t)) < 2e-3 && same.abs() > 0.9998
    })
}

fn round(x: f32, by: f32) -> f64 {
    (x as f64 * by as f64).round() / by as f64
}

/// Draws it. `world` is what the ask's own surroundings are, read; `floor` what a solid floor is made of.
pub fn draw(given: &[Given], ask: &Ask, world: Option<World>, floor: Option<Material>) -> Result<Drawn, String> {
    let start = Instant::now();
    let clips = given.iter().map(|g| g.clip(ask)).collect::<Result<Vec<_>, _>>()?;
    let lead = clips.iter().flatten().next().copied();
    let cells: Vec<Cell> = match &ask.sheet {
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
    let eye = ask.camera.fit(ask.size, points.iter().copied(), mid, r);
    // How far off along the view it begins and ends, for its depth.
    let span = points.iter().map(|p| dot(sub(eye.at, *p), eye.back)).fold([f32::MAX, f32::MIN], |a, z| [a[0].min(z), a[1].max(z)]);
    drop(points);

    let (mut lights, set) = ask.light.lights(mid, r, eye.back);
    lights.extend(ask.lights.iter().map(|l| l.light(mid)));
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
            let mut scene = Scene::new(&things, lights.clone(), world.clone(), catch);
            let shot = Shot { size: ask.size, samples: ask.samples, noise: ask.noise, until: Some(until), seed: ask.seed, rules, exposure, clean: ask.denoise };
            if !ask.exact {
                super::pool::fill(&mut scene, &eye, &shot, mid, r);
            }
            let mut film = develop(&scene, &eye, &shot, ask.glow);
            let bytes = scene.bytes();
            let relief = ask.relief.map(|_| Relief::of(&scene, &eye, ask.size, ask.seed, span));
            drop(scene.tris);
            if ask.bloom > 0. {
                film.bloom(ask.bloom, exposure);
            }
            let print = film.print(ask.tone, exposure, if let Back::Color(c) = ask.back { Some(c) } else { None }, shadow);
            let said = Said::of(&film, &print, exposure, bytes);
            (print, ask.glow.then(|| film.glow()), relief, said, scene.notes)
        }).collect();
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
    let Some(s) = &ask.sheet else {
        let (print, glow, relief, _) = drawn.remove(0);
        return Ok(Drawn { print, glow, relief, sheet: None, report });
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
    Ok(Drawn { print: sheet, glow: glows, relief: reliefs, sheet: Some(v), report })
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
            if bright < 0.16 && part(self.dark) <= 50. && ask.light.preset != "night" {
                find.push(format!("it is dark (brightness {bright:.2} of 1): exposure +0.7, unless what it is made of is"));
            }
            if part(self.dark) > 50. && ask.light.preset != "night" {
                find.push(format!("{}% of the subject is black: exposure +0.7, or a light nearer the camera", part(self.dark)));
            }
        }
        let shade = sides(&self.shade);
        if matches!(ask.floor, Floor::Shadow(_)) && !shade.is_empty() && ask.back == Back::Clear {
            find.push(format!("the shadow is cut by the {} of the picture: a smaller camera fill leaves room for it", shade.join(" and ")));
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


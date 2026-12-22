//! The rough film of a script (`relay story cut`): grey figures where the people are, the planned
//! cuts, quick voices, the words under it. It is drawn as subtitles: every figure is a shape in an
//! .ass file, which ffmpeg draws, words and all. Nothing moves between a cut and the next voice, so each such
//! stretch is drawn once and held. The person says yes to it, or changes a line, before anything
//! is acted.

use crate::story::{wav_seconds, Camera, Line, Person, Story, V3};
use anyhow::{anyhow, bail, ensure, Context, Result};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::Duration;

const WIDE: f32 = 960.0;
const HIGH: f32 = 540.0;
/// Nobody's middle is nearer than this to what the camera looks along, in cm.
const CLEAR: f32 = 34.0;
const RATE: u32 = 22_050;

fn add(a: V3, b: V3) -> V3 { [a[0] + b[0], a[1] + b[1], a[2] + b[2]] }
fn sub(a: V3, b: V3) -> V3 { [a[0] - b[0], a[1] - b[1], a[2] - b[2]] }
fn mul(a: V3, k: f32) -> V3 { a.map(|x| x * k) }
fn dot(a: V3, b: V3) -> f32 { a[0] * b[0] + a[1] * b[1] + a[2] * b[2] }
fn cross(a: V3, b: V3) -> V3 { [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]] }
fn unit(a: V3) -> V3 { mul(a, 1.0 / dot(a, a).sqrt().max(1e-6)) }
fn flat(a: V3) -> V3 { unit([a[0], a[1], 0.0]) }
fn way(yaw: f32) -> V3 { [yaw.to_radians().cos(), yaw.to_radians().sin(), 0.0] }

// ------------------------------------------------------------------ where the camera stands

impl Person {
    fn eyes(&self) -> V3 { add(self.at, [0.0, 0.0, if self.sits { 0.70 * self.tall } else { 0.93 * self.tall }]) }
}

impl Story {
    /// The side of the talk all cameras stay on: a line runs through the first two who speak to
    /// each other, and a camera across it would swap who looks left.
    fn line_side(&self) -> V3 {
        let pair = self.lines.iter().find_map(|l| Some((self.person(&l.who)?, self.person(&l.to).filter(|p| p.name != l.who)?)));
        let along = match (pair, self.people.as_slice()) { (Some((a, b)), _) => sub(b.at, a.at), (None, [a, b, ..]) => sub(b.at, a.at), (None, [a]) => cross([0.0, 0.0, 1.0], way(a.yaw)), _ => [1.0, 0.0, 0.0] };
        let side = cross([0.0, 0.0, 1.0], flat(along));
        // Where more of them look, so that most faces are seen.
        let to = self.people.iter().fold([0.0; 3], |sum, p| add(sum, way(p.yaw)));
        if dot(side, to) < 0.0 { mul(side, -1.0) } else { side }
    }

    /// Who stands or sits between a camera and the person it is for.
    fn in_the_way(&self, camera: &Camera, subject: &str) -> Option<&Person> {
        let to = self.person(subject)?.eyes();
        self.people.iter().filter(|p| !p.name.eq_ignore_ascii_case(subject)).find(|p| {
            (0..=20).any(|i| {
                let on = add(camera.at, mul(sub(to, camera.at), i as f32 / 20.0));
                let beside = ((on[0] - p.at[0]).powi(2) + (on[1] - p.at[1]).powi(2)).sqrt();
                beside < CLEAR && on[2] < p.eyes()[2] + 14.0
            })
        })
    }

    /// Shots of a person in which somebody else hides that person.
    pub fn hidden(&self) -> Vec<String> {
        self.shots.iter().filter_map(|s| {
            let who = s.see.split_whitespace().next()?;
            self.person(who)?;
            Some(format!("shot {} ({}): {} is in the way", s.n, s.see, self.in_the_way(&self.sight(&s.see).ok()?, who)?.name))
        }).collect()
    }

    /// What `see` means as a camera: a name given in the script, `wide`, a person (`Anna`, `Anna medium`), over a
    /// shoulder (`over Anna`, `over Anna at Ben`), or a thing.
    pub fn sight(&self, see: &str) -> Result<Camera> {
        if let Some((_, c)) = self.cameras.iter().find(|(n, _)| n.eq_ignore_ascii_case(see.trim())) { return Ok(c.clone()) }
        let words: Vec<&str> = see.split_whitespace().collect();
        let side = self.line_side();
        let who = |name: &str| self.person(name).ok_or_else(|| anyhow!("nobody and nothing here is called {name}; see takes wide, a person, `Anna medium`, `over Anna at Ben`, a thing or a camera: {}",
            self.people.iter().map(|p| &p.name).chain(self.things.iter().map(|t| &t.name)).chain(self.cameras.keys()).cloned().collect::<Vec<_>>().join(", ")));
        let looks_at = |p: &Person| flat(way(p.yaw));
        Ok(match words.as_slice() {
            ["wide"] | ["both"] | ["all"] => {
                let all: Vec<V3> = self.people.iter().flat_map(|p| [p.at, p.eyes()]).collect();
                if all.is_empty() { return Ok(Camera { at: mul(side, 400.0), looks: [0.0, 0.0, 100.0], fov: 45.0 }) }
                let mid = mul(all.iter().fold([0.0; 3], |a, b| add(a, *b)), 1.0 / all.len() as f32);
                // Near enough that the nearest still fits, heads and words included.
                let near = all.iter().map(|p| { let d = sub(*p, mid); let across = (dot(d, d) - dot(d, side).powi(2) - d[2] * d[2]).max(0.0).sqrt() + 45.0; dot(d, side) + (across / 0.42).max((d[2].abs() + 25.0) / 0.21) }).fold(150.0, f32::max);
                // Round the line's side a little, when that is where nobody hides another.
                let from = |turn: f32| { let (s, c) = turn.to_radians().sin_cos(); [side[0] * c - side[1] * s, side[0] * s + side[1] * c, 0.0] };
                let camera = |turn: f32| Camera { at: add(add(mid, mul(from(turn), near)), [0.0, 0.0, 30.0 + 0.16 * near]), looks: add(mid, [0.0, 0.0, 5.0]), fov: 48.0 };
                let apart = |c: &Camera| {
                    let eye = Eye::new(c);
                    let seen: Vec<f32> = self.people.iter().filter_map(|p| Some(eye.see(p.eyes())?.0[0])).collect();
                    seen.iter().enumerate().flat_map(|(i, a)| seen[..i].iter().map(move |b| (a - b).abs())).fold(f32::MAX, f32::min).min(90.0)
                };
                [0.0, 25.0, -25.0, 45.0, -45.0].map(camera).into_iter().fold(None, |best: Option<(f32, Camera)>, c| { let a = apart(&c); if best.as_ref().is_none_or(|b| a > b.0 + 10.0) { Some((a, c)) } else { best } }).expect("five places").1
            }
            ["over", a, rest @ ..] => {
                let a = who(a)?;
                let b = match rest { ["at", b] => who(b)?, [] => self.people.iter().filter(|p| p.name != a.name).max_by(|p, q| dot(looks_at(a), flat(sub(p.at, a.at))).total_cmp(&dot(looks_at(a), flat(sub(q.at, a.at))))).ok_or_else(|| anyhow!("nobody else is there"))?, _ => bail!("`over Anna at Ben`") };
                let to = flat(sub(b.at, a.at));
                Camera { at: add(add(a.eyes(), mul(to, -75.0)), add(mul(side, 38.0), [0.0, 0.0, 12.0])), looks: b.eyes(), fov: 34.0 }
            }
            [name] if self.person(name).is_none() => {
                let t = self.things.iter().find(|t| t.name.eq_ignore_ascii_case(name)).ok_or_else(|| who(name).unwrap_err())?;
                let (mid, big) = (add(t.at, [0.0, 0.0, t.size[2] / 2.0]), t.size.iter().copied().fold(0.0, f32::max));
                Camera { at: add(add(mid, mul(side, 1.6 * big + 25.0)), [0.0, 0.0, 0.9 * big + 15.0]), looks: mid, fov: 40.0 }
            }
            [name, size @ ..] => {
                let p = who(name)?;
                let away = match size { [] | ["close"] => 140.0, ["medium"] => 210.0, ["full"] => 380.0, _ => bail!("{name} close, medium or full") };
                let drop = if away > 300.0 { 60.0 } else if away > 200.0 { 12.0 } else { 7.0 };
                // From the front, a third round to our side of the line; nearer to it or farther, when somebody is in the way.
                let camera = |turn: f32| Camera { at: add(p.eyes(), mul(flat(add(mul(looks_at(p), 0.85), mul(side, turn))), away)), looks: add(p.eyes(), [0.0, 0.0, -drop]), fov: 32.0 };
                [0.55, 0.3, 0.9, 0.1, 1.6, 3.0].map(camera).into_iter().find(|c| self.in_the_way(c, &p.name).is_none()).unwrap_or_else(|| camera(0.55))
            }
            [] => bail!("see what?"),
        })
    }
}

// ------------------------------------------------------------------ what it sees

struct Eye { at: V3, fwd: V3, right: V3, up: V3, k: f32 }

impl Eye {
    fn new(c: &Camera) -> Eye {
        let fwd = unit(sub(c.looks, c.at));
        // Unreal's hand: x ahead, y to the right, z up.
        let right = unit(cross([0.0, 0.0, 1.0], fwd));
        Eye { at: c.at, fwd, right, up: cross(fwd, right), k: WIDE / 2.0 / (c.fov.to_radians() / 2.0).tan() }
    }

    fn see(&self, p: V3) -> Option<([f32; 2], f32)> {
        let d = sub(p, self.at);
        let z = dot(d, self.fwd);
        (z > 12.0).then(|| ([WIDE / 2.0 + self.k * dot(d, self.right) / z, HIGH / 2.0 - self.k * dot(d, self.up) / z], z))
    }
}

/// A shape on the screen: how far, its outline, its grey.
struct Shape { far: f32, points: Vec<[f32; 2]>, grey: [u8; 3] }

fn shade(base: [u8; 3], by: f32) -> [u8; 3] { base.map(|c| (c as f32 * by).clamp(0.0, 255.0) as u8) }

/// A limb: two circles and what lies between them.
fn limb(eye: &Eye, a: V3, b: V3, r: (f32, f32), base: [u8; 3]) -> Option<Shape> {
    let ((p, zp), (q, zq)) = (eye.see(a)?, eye.see(b)?);
    let (ra, rb) = (eye.k * r.0 / zp, eye.k * r.1 / zq);
    let turn = (q[1] - p[1]).atan2(q[0] - p[0]);
    let arc = |mid: [f32; 2], r: f32, from: f32| (0..=12).map(move |i| { let t = from + std::f32::consts::PI * i as f32 / 12.0; [mid[0] + r * t.cos(), mid[1] + r * t.sin()] });
    let points = arc(q, rb, turn - std::f32::consts::FRAC_PI_2).chain(arc(p, ra, turn + std::f32::consts::FRAC_PI_2)).collect();
    // Light from above: what lies flat is brighter than what stands.
    let lies = 1.0 - unit(sub(b, a))[2].abs();
    Some(Shape { far: (zp + zq) / 2.0, points, grey: shade(base, 0.86 + 0.14 * lies) })
}

fn figure(eye: &Eye, p: &Person, yaw: f32, speaks: bool, out: &mut Vec<Shape>) {
    let (f, k) = (way(p.yaw), p.tall / 172.0);
    let right = cross([0.0, 0.0, 1.0], f);
    let at = |ahead: f32, side: f32, up: f32| add(p.at, mul(add(add(mul(f, ahead), mul(right, side)), [0.0, 0.0, up]), k));
    let base = if speaks { [236, 178, 104] } else { [158, 164, 172] };
    let (hip, seat) = if p.sits { (52.0, true) } else { (92.0, false) };
    let mut limbs = vec![(at(0.0, 0.0, hip), at(2.0, 0.0, hip + 44.0), (14.0, 17.0)), (at(2.0, 0.0, hip + 46.0), at(3.0, 0.0, hip + 58.0), (6.0, 5.5))];
    for s in [-1.0, 1.0] {
        let shoulder = at(2.0, 18.0 * s, hip + 46.0);
        if seat {
            limbs.push((at(2.0, 9.0 * s, 50.0), at(42.0, 11.0 * s, 50.0), (8.5, 6.5)));
            limbs.push((at(42.0, 11.0 * s, 50.0), at(42.0, 11.0 * s, 8.0), (6.0, 4.5)));
            limbs.push((shoulder, at(10.0, 25.0 * s, 78.0), (5.5, 4.5)));
            limbs.push((at(10.0, 25.0 * s, 78.0), at(36.0, 15.0 * s, 79.0), (4.5, 3.5)));
        } else {
            limbs.push((at(0.0, 9.0 * s, 90.0), at(3.0, 10.0 * s, 48.0), (8.5, 6.5)));
            limbs.push((at(3.0, 10.0 * s, 48.0), at(-2.0, 11.0 * s, 8.0), (6.0, 4.5)));
            limbs.push((shoulder, at(1.0, 24.0 * s, 108.0), (5.5, 4.5)));
            limbs.push((at(1.0, 24.0 * s, 108.0), at(10.0, 24.0 * s, 84.0), (4.5, 3.5)));
        }
    }
    out.extend(limbs.into_iter().filter_map(|(a, b, r)| limb(eye, a, b, (r.0 * k, r.1 * k), base)));
    // The head turns to whom it talks or listens; a nose and a brow say where that is.
    let (g, mid) = (way(yaw), at(4.0, 0.0, hip + 69.0));
    let beside = cross([0.0, 0.0, 1.0], g);
    out.extend(limb(eye, add(mid, [0.0, 0.0, -4.0 * k]), add(mid, [0.0, 0.0, 5.0 * k]), (8.2 * k, 9.4 * k), base));
    let on = |ahead: f32, side: f32, up: f32| add(mid, mul(add(add(mul(g, ahead), mul(beside, side)), [0.0, 0.0, up]), k));
    if dot(g, sub(eye.at, mid)) > 0.0 {
        let dark = shade(base, 0.45);
        for (a, b, r) in [(on(9.6, -4.6, 3.0), on(10.2, -2.0, 3.0), 0.9), (on(10.2, 2.0, 3.0), on(9.6, 4.6, 3.0), 0.9), (on(8.6, -2.6, -5.6), on(8.6, 2.6, -5.6), if speaks { 1.5 } else { 0.6 })] { out.extend(limb(eye, a, b, (r * k, r * k), dark)); }
    }
    out.extend(limb(eye, on(8.5, 0.0, 1.0), on(12.0, 0.0, -2.0), (1.3 * k, 1.8 * k), shade(base, 0.8)));
}

fn block(eye: &Eye, at: V3, size: V3, base: [u8; 3], out: &mut Vec<Shape>) {
    let corner = |i: usize| [at[0] + size[0] * (i & 1) as f32 - size[0] / 2.0, at[1] + size[1] * (i >> 1 & 1) as f32 - size[1] / 2.0, at[2] + size[2] * (i >> 2 & 1) as f32];
    let mid = eye.see(add(at, [0.0, 0.0, size[2] / 2.0])).map_or(0.0, |m| m.1);
    for (n, face, light) in [([0.0, 0.0, 1.0], [4, 5, 7, 6], 1.0), ([1.0, 0.0, 0.0], [1, 3, 7, 5], 0.78), ([-1.0, 0.0, 0.0], [0, 2, 6, 4], 0.78), ([0.0, 1.0, 0.0], [2, 3, 7, 6], 0.64), ([0.0, -1.0, 0.0], [0, 1, 5, 4], 0.64)] {
        if dot(n, sub(eye.at, corner(face[0]))) <= 0.0 { continue }
        let points: Option<Vec<[f32; 2]>> = face.iter().map(|&i| eye.see(corner(i)).map(|s| s.0)).collect();
        if let Some(points) = points { out.push(Shape { far: mid, points, grey: shade(base, light) }); }
    }
}

/// The picture of one stretch in which the camera stands and one person or nobody speaks.
fn picture(story: &Story, camera: &Camera, line: Option<&Line>) -> Vec<Shape> {
    let eye = Eye::new(camera);
    let mut shapes = Vec::new();
    // The floor: all under where it meets the wall.
    let level = eye.see(add(add(eye.at, mul(flat(eye.fwd), 900.0)), [0.0, 0.0, -eye.at[2]])).map_or(HIGH, |s| s.0[1]).clamp(0.0, HIGH);
    shapes.push(Shape { far: f32::MAX, points: vec![[0.0, level], [WIDE, level], [WIDE, HIGH], [0.0, HIGH]], grey: [66, 68, 74] });
    let mut things: Vec<Shape> = Vec::new();
    let mut bodies: Vec<Shape> = Vec::new();
    // The lowest first: what stands on a table is drawn after it. Each in a colour of its own.
    let mut order: Vec<usize> = (0..story.things.len()).collect();
    order.sort_by(|&a, &b| story.things[a].at[2].total_cmp(&story.things[b].at[2]));
    for i in order { block(&eye, story.things[i].at, story.things[i].size, [[112, 104, 96], [120, 74, 62], [74, 102, 92], [98, 86, 128], [128, 116, 70]][i % 5], &mut things); }
    for p in &story.people {
        let speaks = line.is_some_and(|l| l.who.eq_ignore_ascii_case(&p.name));
        let to = line.and_then(|l| if speaks { l.get("looks").or(Some(&l.to)) } else { Some(&l.who) }).and_then(|n| story.person(n).map(|q| q.at).or(story.things.iter().find(|t| t.name.eq_ignore_ascii_case(n)).map(|t| t.at)));
        let yaw = to.filter(|_| line.is_some_and(|l| !l.is_beat())).map_or(p.yaw, |to| { let d = sub(to, p.at); if d[0].abs() + d[1].abs() < 1.0 { p.yaw } else { d[1].atan2(d[0]).to_degrees() } });
        // The one we look past stands very near.
        if dot(sub(p.eyes(), eye.at), eye.fwd) > 0.0 { figure(&eye, p, yaw, speaks, &mut bodies); }
    }
    // Hands and heads over a table are drawn after it, whoever is farther: it can only hide what is under its top.
    for t in &story.things {
        let (top, far) = (t.at[2] + t.size[2], eye.see(add(t.at, [0.0, 0.0, t.size[2] / 2.0])).map_or(0.0, |m| m.1));
        if eye.at[2] <= top { continue }
        let line_of_top = eye.see(add(t.at, [0.0, 0.0, top - t.at[2]])).map(|s| s.0[1]);
        for b in bodies.iter_mut().filter(|b| b.far > far) {
            let lowest = b.points.iter().map(|p| p[1]).fold(0.0, f32::max);
            if line_of_top.is_some_and(|y| lowest < y + 6.0) { b.far = far - 1.0 + 1e-3 * (b.far - far).min(500.0); }
        }
    }
    shapes.extend(things);
    shapes.extend(bodies);
    shapes.sort_by(|a, b| b.far.total_cmp(&a.far));
    shapes
}

// ------------------------------------------------------------------ the film

fn stamp(t: f32) -> String {
    let c = (t.max(0.0) * 100.0).round() as u32;
    format!("{}:{:02}:{:02}.{:02}", c / 360_000, c / 6_000 % 60, c / 100 % 60, c % 100)
}

fn plain(text: &str) -> String { text.replace('\\', "/").replace('{', "(").replace('}', ")").replace('\n', " ") }

/// How long a stretch stands in the file that is drawn, one frame each.
const STILL: f32 = 0.1;

/// Every moment at which the picture changes: a cut, a voice that begins or ends.
fn marks(story: &Story) -> Vec<f32> {
    let end = story.seconds();
    let mut marks: Vec<f32> = [0.0, end].into_iter().chain(story.shots.iter().map(|s| s.from)).chain(story.lines.iter().flat_map(|l| [l.start, l.end])).filter(|t| (0.0..=end).contains(t)).collect();
    marks.sort_by(f32::total_cmp);
    marks.dedup_by(|b, a| *b - *a < 0.02);
    marks
}

fn subtitles(story: &Story, marks: &[f32]) -> Result<String> {
    let mut out = format!("[Script Info]\nScriptType: v4.00+\nPlayResX: {WIDE}\nPlayResY: {HIGH}\nWrapStyle: 0\n\n[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, OutlineColour, BackColour, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV\n\
        Style: Shape,Sans,20,&H00FFFFFF,&H00000000,&H00000000,1,0,0,7,0,0,0\nStyle: Said,Sans,25,&H00FFFFFF,&H00101010,&H00000000,1,2,0,2,90,90,26\nStyle: Does,Sans,19,&H00A8D8F0,&H00101010,&H00000000,1,1.5,0,8,60,60,34\nStyle: Shot,Sans,15,&H00B0B0B0,&H00101010,&H00000000,1,1,0,7,12,12,9\n\n\
        [Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n");
    let mut say = |layer: u32, n: usize, style: &str, text: &str| out += &format!("Dialogue: {layer},{},{},{style},,0,0,0,,{text}\n", stamp(n as f32 * STILL), stamp((n + 1) as f32 * STILL));
    for (i, w) in marks.windows(2).enumerate() {
        let mid = (w[0] + w[1]) / 2.0;
        let heard = |l: &&Line| (l.start..l.end).contains(&mid);
        let shot = story.shots.iter().rev().find(|s| s.from <= mid).context("a film has shots")?;
        let line = story.lines.iter().rev().find(heard);
        for (n, s) in picture(story, &story.sight(&shot.see)?, line).iter().enumerate() {
            let [r, g, b] = s.grey;
            let mut path = String::new();
            for (k, p) in s.points.iter().enumerate() { path += &format!("{}{:.0} {:.0} ", ["m ", "l ", ""][k.min(2)], p[0].clamp(-4000.0, 4000.0), p[1].clamp(-4000.0, 4000.0)); }
            say(n as u32, i, "Shape", &format!("{{\\an7\\pos(0,0)\\bord0.8\\3c&H282624&\\1c&H{b:02X}{g:02X}{r:02X}&\\p1}}{}", path.trim()));
        }
        say(900, i, "Shot", &plain(&format!("{}  {}", shot.n, shot.see)));
        for l in story.lines.iter().filter(heard) {
            let does: Vec<&str> = [if l.is_beat() { Some(l.text.as_str()) } else { None }, l.get("does"), l.get("hands")].into_iter().flatten().collect();
            if !does.is_empty() { say(901, i, "Does", &plain(&format!("({}{})", if l.is_beat() { String::new() } else { format!("{}: ", l.who) }, does.join("; ")))); }
            if !l.is_beat() { say(902, i, "Said", &format!("{{\\fs14\\c&HB0B0B0&}}{}  {}\\N{{\\r}}{}", l.id, plain(&l.who), plain(&l.text))); }
        }
    }
    Ok(out)
}

/// How each line is heard: its take, a quick voice of this machine, or a murmur with the rhythm of its words.
fn voice(story: &Story, line: &Line, dir: &Path, quick: bool) -> Result<(PathBuf, &'static str, f32)> {
    if let Some(take) = &line.take { return Ok((take.clone(), "take", 1.0)) }
    let n = story.people.iter().position(|p| p.name.eq_ignore_ascii_case(&line.who)).unwrap_or(0);
    let short = story.people.get(n).is_some_and(|p| p.tall < 168.0);
    let (path, room) = (dir.join(format!("{}.wav", line.id.replace(|c: char| !c.is_ascii_alphanumeric(), "_"))), line.end - line.start);
    if quick {
        let kind = ["m3", "f2", "f4", "m7", "m1", "f5"][if short { [1, 2, 5][n % 3] } else { [0, 3, 4][n % 3] }];
        let mut command = Command::new("espeak-ng");
        command.args(["-v", &format!("en-us+{kind}"), "-s", "165", "-p", if short { "62" } else { "34" }, "-w"]).arg(&path).arg("--").arg(&line.text);
        if relay_core::proc::output_with_timeout(&mut command, Duration::from_secs(20)).ok().flatten().is_some_and(|o| o.status.success()) {
            // Said in the time the script gives it, within what still sounds like speech.
            let long = std::fs::read(&path).ok().and_then(|raw| wav_seconds(&raw)).unwrap_or(room);
            return Ok((path, "quick voice", (long / room).clamp(0.7, 1.6)));
        }
    }
    std::fs::write(&path, murmur(&line.text, room, if short { 205.0 } else { 118.0 } * (1.0 + 0.06 * n as f32)))?;
    Ok((path, "murmur", 1.0))
}

/// A hum that rises and falls with every syllable, as long as the line.
fn murmur(text: &str, seconds: f32, pitch: f32) -> Vec<u8> {
    let total = text.chars().count().max(1) as f32;
    let mut loud = vec![0f32; (seconds * RATE as f32) as usize];
    let (mut at, mut began, mut was) = (0f32, 0f32, false);
    for c in text.chars().chain([' ']) {
        let sounds = "aeiouyAEIOUY".contains(c);
        if sounds && !was { began = at; }
        if !sounds && was {
            let (a, b) = ((began / total * loud.len() as f32) as usize, (((at + 1.2) / total * loud.len() as f32) as usize).min(loud.len()));
            let long = (b - a) as f32;
            for (i, l) in loud[a..b].iter_mut().enumerate() { *l = (std::f32::consts::PI * i as f32 / long).sin(); }
        }
        (at, was) = (at + 1.0, sounds);
    }
    let long = loud.len().max(1) as f32;
    let mut turn = 0f32;
    let pcm: Vec<u8> = loud.iter().enumerate().flat_map(|(i, l)| {
        // The voice falls toward the end, as a sentence does.
        turn += pitch * (1.08 - 0.2 * i as f32 / long + 0.05 * l) / RATE as f32;
        let t = std::f32::consts::TAU * turn;
        ((l * (0.6 * t.sin() + 0.3 * (2.0 * t).sin() + 0.15 * (3.0 * t).sin()) * 6500.0) as i16).to_le_bytes()
    }).collect();
    let mut out = Vec::with_capacity(44 + pcm.len());
    out.extend(b"RIFF");
    out.extend((36 + pcm.len() as u32).to_le_bytes());
    out.extend(b"WAVEfmt \x10\0\0\0\x01\0\x01\0");
    out.extend(RATE.to_le_bytes());
    out.extend((RATE * 2).to_le_bytes());
    out.extend(b"\x02\0\x10\0data");
    out.extend((pcm.len() as u32).to_le_bytes());
    out.extend(pcm);
    out
}

fn ran(command: &mut Command) -> Result<()> {
    let ran = relay_core::proc::output_with_timeout(command, Duration::from_secs(300)).context("running ffmpeg")?.ok_or_else(|| anyhow!("ffmpeg did not finish"))?;
    ensure!(ran.status.success(), "ffmpeg: {}", String::from_utf8_lossy(&ran.stderr).trim());
    Ok(())
}

/// Makes the film; answers how its lines are voiced.
pub fn film(story: &Story, out: &Path) -> Result<String> {
    ensure!(!story.people.is_empty(), "nobody is in the scene: `person Anna: at 0 0, faces 0, sits`");
    let dir = std::env::temp_dir().join(format!("relay-story-{}", uuid::Uuid::new_v4().simple()));
    std::fs::create_dir(&dir)?;
    let made = make(story, out, &dir);
    let _ = std::fs::remove_dir_all(&dir);
    made
}

fn make(story: &Story, out: &Path, dir: &Path) -> Result<String> {
    let marks = marks(story);
    std::fs::write(dir.join("cut.ass"), subtitles(story, &marks)?)?;
    let count = marks.len() - 1;
    let draw = |first: usize, many: usize| {
        let mut draw = Command::new("ffmpeg");
        // Run in the folder: a path in a filter would need its own escaping.
        draw.current_dir(dir).args(["-y", "-v", "error", "-f", "lavfi", "-i", &format!("color=c=0x2c2e33:s={WIDE}x{HIGH}:r={:.0}", 1.0 / STILL), "-frames:v", &many.to_string()])
            .args(["-vf", &format!("setpts=PTS+{:.2}/TB,ass=cut.ass", first as f32 * STILL), "-start_number", &(first + 1).to_string(), "%d.ppm"]);
        ran(&mut draw)
    };
    let stills: String = marks.windows(2).enumerate().map(|(i, w)| format!("file {}.ppm\nduration {:.4}\n", i + 1, w[1] - w[0])).collect();
    // The last one is named twice, or its time is not kept.
    std::fs::write(dir.join("stills.txt"), format!("{stills}file {count}.ppm\n"))?;
    let quick = Command::new("espeak-ng").arg("--version").output().is_ok_and(|o| o.status.success());
    let spoken: Vec<&Line> = story.lines.iter().filter(|l| !l.is_beat()).collect();
    // The voices while it draws, each in a process of its own.
    let (drawn, voices) = std::thread::scope(|s| {
        let (draw, each) = (&draw, count.div_ceil(3));
        let drawn: Vec<_> = (0..count).step_by(each).map(|first| s.spawn(move || draw(first, each.min(count - first)))).collect();
        let voices: Vec<_> = spoken.chunks(spoken.len().div_ceil(4).max(1)).map(|some| s.spawn(move || some.iter().map(|l| voice(story, l, dir, quick)).collect::<Result<Vec<_>>>())).collect();
        let voices = voices.into_iter().map(|t| t.join().expect("voices some lines")).collect::<Result<Vec<_>>>();
        (drawn.into_iter().try_for_each(|t| t.join().expect("draws")), voices)
    });
    drawn?;
    let voices: Vec<_> = voices?.into_iter().flatten().collect();
    let mut command = Command::new("ffmpeg");
    let long = story.seconds();
    command.current_dir(dir).args(["-y", "-v", "error", "-f", "concat", "-i", "stills.txt"]);
    for (path, ..) in &voices { command.arg("-i").arg(path.canonicalize()?); }
    let mut graph = "[0:v]format=yuv420p,fps=24[v]".to_string();
    for (i, (l, (_, _, tempo))) in spoken.iter().zip(&voices).enumerate() {
        graph += &format!(";[{}:a]aresample=44100,aformat=channel_layouts=mono,atempo={tempo:.3},adelay={:.0}:all=1[a{i}]", i + 1, l.start * 1000.0);
    }
    if !voices.is_empty() {
        graph += &format!(";{}amix=inputs={}:normalize=0,apad[a]", (0..voices.len()).map(|i| format!("[a{i}]")).collect::<String>(), voices.len());
    }
    let there = std::path::absolute(out)?;
    command.args(["-filter_complex", &graph, "-map", "[v]"]);
    if !voices.is_empty() { command.args(["-map", "[a]", "-c:a", "aac", "-b:a", "96k"]); }
    command.args(["-t", &format!("{long:.3}"), "-c:v", "libx264", "-preset", "ultrafast", "-tune", "stillimage", "-crf", "20", "-pix_fmt", "yuv420p", "-movflags", "+faststart"]).arg(&there);
    ran(&mut command)?;
    let many = |kind: &str| voices.iter().filter(|v| v.1 == kind).count();
    Ok([("take", ""), ("quick voice", ""), ("murmur", ", for want of espeak-ng")].iter().filter(|(k, _)| many(k) > 0).map(|(k, why)| format!("{} {k}{}{why}", many(k), if many(k) > 1 { "s" } else { "" })).collect::<Vec<_>>().join(", "))
}

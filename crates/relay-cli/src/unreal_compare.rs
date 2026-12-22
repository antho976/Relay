//! Two versions of the same movement held against each other, for `ue_anim`: two films of `ue_film`
//! (what moved, by how much, which faults went and which came, and both pictures of one face or hand
//! side by side), and every clip of the game against its last good state. The films need no editor.

use crate::unreal_motion::{angle, faces, groups, judge, len, limb, line, runs, side, sub, Film, Finding, Limb, Person, SEEN_PX};
use anyhow::{anyhow, bail, ensure, Context, Result};
use serde::{Deserialize, Serialize};
use serde_json::{json, Value};
use std::collections::BTreeMap;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::Duration;

/// Less than this between two versions is the engine's own noise.
const MOVED_CM: f32 = 0.5;
const MOVED_FACE: f32 = 0.1;

fn folder(root: &Path, name: &str) -> Result<PathBuf> {
    let films = root.join("Saved/Relay/Film");
    let own = if name.contains('/') { root.join(name) } else { films.join(name) };
    if own.join("joints.json").is_file() { return Ok(own) }
    let mut there: Vec<(std::time::SystemTime, String)> = std::fs::read_dir(&films).into_iter().flatten().flatten()
        .filter(|e| e.path().join("joints.json").is_file()).filter_map(|e| Some((e.metadata().ok()?.modified().ok()?, e.file_name().to_string_lossy().into_owned()))).collect();
    there.sort_by(|a, b| b.cmp(a));
    let names: Vec<String> = there.into_iter().take(8).map(|t| t.1).collect();
    bail!("no film at {}; the newest here: {}", own.display(), if names.is_empty() { "none, ue_film makes them".into() } else { names.join(", ") })
}

/// `ue_anim` with `films`: one is judged again or looked at, two are compared.
pub fn films(root: &Path, args: &Value) -> Result<Value> {
    let names: Vec<&str> = args["films"].as_array().into_iter().flatten().filter_map(Value::as_str).collect();
    ensure!((1..=2).contains(&names.len()), "films takes one film or two");
    let folders = names.iter().map(|n| folder(root, n)).collect::<Result<Vec<_>>>()?;
    // Two big files, read side by side.
    let films = std::thread::scope(|s| folders.iter().map(|f| s.spawn(|| Film::read(f))).collect::<Vec<_>>().into_iter().map(|t| t.join().expect("reads a file")).collect::<Result<Vec<_>>>())?;
    let part = args["part"].as_str().map(Part::read).transpose()?;
    let who = args["person"].as_str();
    let first = &films[0];
    let people: Vec<String> = first.people.keys().filter(|n| who.is_none_or(|w| format!("{n} {}", first.people[*n].class).to_lowercase().contains(&w.to_lowercase()))).cloned().collect();
    ensure!(!people.is_empty(), "nobody called {:?} in the film; there are: {}", who.unwrap_or(""), first.people.keys().cloned().collect::<Vec<_>>().join(", "));
    if args["faces"] == true {
        ensure!(films.len() == 1, "faces takes one film");
        return Ok(json!({"faces": faces(first, &people), "read": "each spoken line: average (lowest to highest) of the 16 strongest curves"}));
    }
    let mut times: Vec<f32> = args["times"].as_array().into_iter().flatten().filter_map(Value::as_f64).map(|t| t as f32).collect();
    let mut answer = match films.as_slice() {
        [a, b] => {
            let (answer, worst) = compare(a, b, &people, part);
            if times.is_empty() { times = worst; }
            answer
        }
        _ if part.is_some() => json!({}),
        _ => Value::Object(crate::unreal_motion::answer(first, &judge(first))),
    };
    if let Some(part) = part {
        if times.is_empty() && films.len() == 1 { bail!("times is needed with one film: the seconds to look at") }
        if !times.is_empty() {
            ensure!(who.is_some() || people.len() == 1, "person is needed for a picture: {}", people.join(", "));
            let sheet = sheet(&films, &folders, &people[0], part, &times)?;
            answer["picture"] = json!(sheet.1);
            answer["_images"] = json!([{"label": sheet.1, "path": sheet.0}]);
        }
    }
    Ok(answer)
}

// ------------------------------------------------------------------ two films

#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Part { Face, Hands, Left, Right, Feet, Body }

impl Part {
    fn name(self) -> &'static str {
        match self { Part::Face => "face", Part::Hands => "hands", Part::Left => "left hand", Part::Right => "right hand", Part::Feet => "feet", Part::Body => "body" }
    }

    fn read(s: &str) -> Result<Part> {
        Ok(match s { "face" => Part::Face, "hands" => Part::Hands, "left hand" => Part::Left, "right hand" => Part::Right, "feet" => Part::Feet, "body" => Part::Body, _ => bail!("part is face, hands, left hand, right hand, feet or body") })
    }

    fn holds(self, bone: &str) -> bool {
        let (l, s) = (limb(bone), side(bone));
        match self {
            Part::Face => l == Limb::Head && !bone.to_ascii_lowercase().contains("neck"),
            Part::Hands => l == Limb::Hand,
            Part::Left => l == Limb::Hand && s == 'l',
            Part::Right => l == Limb::Hand && s == 'r',
            Part::Feet => l == Limb::Foot,
            Part::Body => true,
        }
    }

    /// cm shown round its joints.
    fn margin(self) -> f32 { match self { Part::Face => 16.0, Part::Body => 25.0, Part::Feet => 12.0, _ => 9.0 } }
}

/// Which frame of `b` is the same moment as each of `a`'s: shot by shot when both have as many, so a
/// line that got longer does not make everything after it look moved.
fn moments(a: &Film, b: &Film) -> (Vec<Option<usize>>, bool) {
    let by_shot = a.shots.len() == b.shots.len() && a.shots.len() > 1;
    let end = b.camera.len();
    let pair = |k: usize| {
        if by_shot {
            let n = a.shots.iter().position(|s| (s[0]..=s[1]).contains(&k))?;
            let at = b.shots[n][0] + k - a.shots[n][0];
            return (at <= b.shots[n][1]).then_some(at);
        }
        let at = ((a.second(k) - b.from) * b.fps).round();
        (at >= 0.0 && (at as usize) < end).then_some(at as usize)
    };
    ((0..a.camera.len()).map(pair).collect(), by_shot)
}

/// The second person of a pair: by name, or the one of its class in the same place among them.
fn same<'a>(a: &Film, b: &'a Film, name: &str) -> Option<&'a Person> {
    if let Some(p) = b.people.get(name) { return Some(p) }
    let class = &a.people[name].class;
    let nth = a.people.iter().filter(|(_, p)| p.class == *class).position(|(n, _)| n == name)?;
    b.people.values().filter(|p| p.class == *class).nth(nth)
}

fn compare(a: &Film, b: &Film, people: &[String], part: Option<Part>) -> (Value, Vec<f32>) {
    let (pairs, by_shot) = moments(a, b);
    let mut moved: Vec<(f32, String, f32)> = Vec::new();
    for name in people {
        let p = &a.people[name];
        let Some(q) = same(a, b, name) else { moved.push((f32::MAX, format!("{name} is not in the second film"), 0.0)); continue };
        moved.extend(person(a, p, q, &pairs, name, part));
    }
    moved.sort_by(|x, y| y.0.total_cmp(&x.0));
    let worst = worst_times(&moved);
    let cuts: Vec<String> = if by_shot {
        let starts = |f: &Film| f.shots.iter().map(|s| f.second(s[0])).collect::<Vec<_>>();
        starts(a).into_iter().zip(starts(b)).enumerate().filter(|(_, (x, y))| (x - y).abs() > 1.5 / a.fps).map(|(n, (x, y))| format!("shot {} begins at {y:.2} s, was {x:.2}", n + 1)).take(6).collect()
    } else if a.shots.len() != b.shots.len() { vec![format!("{} shots, was {}: compared by the second", b.shots.len(), a.shots.len())] } else { Vec::new() };
    let (was, now) = (judge(a).findings, judge(b).findings);
    let (was, now) = (seen(&was, people), seen(&now, people));
    let twin = |f: &Finding, all: &[(Finding, Vec<Finding>)]| all.iter().find(|(g, _)| g.kind == f.kind && g.who == f.who && g.part == f.part && g.thing == f.thing).map(|g| g.0.clone());
    let say = |film: &Film, g: &(Finding, Vec<Finding>)| line(film, &g.0, &g.1.iter().collect::<Vec<_>>());
    let gone: Vec<String> = was.iter().filter(|g| twin(&g.0, &now).is_none()).map(|g| say(a, g)).take(12).collect();
    let new: Vec<String> = now.iter().filter(|g| twin(&g.0, &was).is_none()).map(|g| say(b, g)).take(12).collect();
    let changed: Vec<String> = now.iter().filter_map(|g| { let old = twin(&g.0, &was)?; ((old.off - g.0.off).abs() > 0.2 * old.off.max(g.0.off)).then(|| format!("{}, was {:.1}", say(b, g), old.off)) }).take(12).collect();
    let mut out = serde_json::Map::new();
    let lines: Vec<&String> = moved.iter().take(20).map(|m| &m.1).collect();
    out.insert("moved".into(), if lines.is_empty() { json!(format!("nothing by more than {MOVED_CM} cm")) } else { json!(lines) });
    for (key, list) in [("cuts", cuts), ("faults_gone", gone), ("faults_new", new), ("faults_changed", changed)] {
        if !list.is_empty() { out.insert(key.into(), json!(list)); }
    }
    (Value::Object(out), worst)
}

/// The seconds of the biggest changes, at most three and none within half a second of another.
fn worst_times(moved: &[(f32, String, f32)]) -> Vec<f32> {
    let mut out: Vec<f32> = Vec::new();
    for m in moved.iter().filter(|m| m.0 < f32::MAX) {
        if out.len() < 3 && out.iter().all(|t| (t - m.2).abs() > 0.5) { out.push(m.2); }
    }
    out
}

fn seen(all: &[Finding], people: &[String]) -> Vec<(Finding, Vec<Finding>)> {
    groups(all).into_iter().filter(|(f, _)| f.px >= SEEN_PX && (f.part.is_empty() || people.contains(&f.who))).map(|(f, more)| (f.clone(), more.into_iter().cloned().collect())).collect()
}

/// What of one person moved: how many cm at most, its line, and when.
fn person(film: &Film, p: &Person, q: &Person, pairs: &[Option<usize>], name: &str, part: Option<Part>) -> Vec<(f32, String, f32)> {
    let twins: Vec<(usize, usize)> = p.bones.iter().enumerate().filter_map(|(i, b)| Some((i, q.index(b)?))).collect();
    // Each frame of the person that both films have.
    let frames: Vec<(usize, usize)> = (0..p.frames()).filter_map(|k| Some((k, pairs.get(k + p.from).copied().flatten()?.checked_sub(q.from).filter(|m| *m < q.frames())?))).collect();
    struct Moved { what: String, joint: String, cm: f32, at: usize, span: (usize, usize), px: f32 }
    let mut out: Vec<Moved> = Vec::new();
    for (l, s, what) in [(Limb::Trunk, ' ', "body"), (Limb::Head, ' ', "head"), (Limb::Hand, 'l', "left hand"), (Limb::Hand, 'r', "right hand"), (Limb::Foot, 'l', "left foot"), (Limb::Foot, 'r', "right foot")] {
        let joints: Vec<(usize, usize)> = twins.iter().copied().filter(|(i, _)| limb(&p.bones[*i]) == l && side(&p.bones[*i]) == s && part.is_none_or(|w| w.holds(&p.bones[*i]))).collect();
        let apart: Vec<(f32, usize)> = frames.iter().map(|&(k, m)| joints.iter().map(|&(i, j)| (len(sub(p.at[k][i], q.at[m][j])), i)).fold((0.0, 0), |a, b| if b.0 > a.0 { b } else { a })).collect();
        let Some(at) = (0..apart.len()).max_by(|&x, &y| apart[x].0.total_cmp(&apart[y].0)) else { continue };
        let (cm, joint) = apart[at];
        if cm < MOVED_CM { continue }
        let span = runs(apart.iter().map(|d| d.0 > MOVED_CM), 5, 1).into_iter().find(|r| (r.0..=r.1).contains(&at)).unwrap_or((at, at));
        let k = frames[at].0;
        let px = if p.on_screen(k, joint) { cm * film.px_per_cm(k + p.from, p.at[k][joint]) } else { 0.0 };
        out.push(Moved { what: what.into(), joint: p.bones[joint].clone(), cm, at: k, span: (frames[span.0].0, frames[span.1].0), px });
    }
    let when = |k: usize| film.second(k + p.from);
    let mut said: Vec<(f32, String, f32)> = Vec::new();
    // A body that stands elsewhere is one thing that moved, not six.
    let (least, most) = out.iter().fold((f32::MAX, 0f32), |(l, m), x| (l.min(x.cm), m.max(x.cm)));
    if out.len() == 6 && most - least < 0.25 * most {
        let x = &out[0];
        said.push((most, format!("{name}, the whole person: {most:.1} cm, {:.2} to {:.2} s", when(x.span.0), when(x.span.1)), when(x.at)));
    } else {
        said.extend(out.iter().map(|x| (x.cm, format!("{name} {}: up to {:.1} cm ({}) at {:.2} s{}, {:.2} to {:.2} s", x.what, x.cm, x.joint, when(x.at), if x.px > 0.0 { format!(", {:.0} px", x.px) } else { ", not in the picture".into() }, when(x.span.0), when(x.span.1)), when(x.at))));
    }
    if part.is_none_or(|w| matches!(w, Part::Face | Part::Body)) {
        if let Some(&(i, j)) = twins.iter().find(|(i, _)| p.bones[*i].eq_ignore_ascii_case("head")) {
            let turned = frames.iter().map(|&(k, m)| (angle(p.turn[k][i], q.turn[m][j]), k)).fold((0.0, 0), |a, b| if b.0 > a.0 { b } else { a });
            if turned.0 > 2.0 { said.push((turned.0 / 4.0, format!("{name} head: turned by up to {:.0} degrees at {:.2} s", turned.0, when(turned.1)), when(turned.1))); }
        }
        let mut curves: Vec<(f32, &str, usize)> = p.face.iter().filter_map(|(n, v)| {
            let w = q.face.get(n)?;
            let (d, k) = frames.iter().map(|&(k, m)| ((v.get(k).unwrap_or(&0.0) - w.get(m).unwrap_or(&0.0)).abs(), k)).fold((0.0, 0), |a, b| if b.0 > a.0 { b } else { a });
            (d > MOVED_FACE).then_some((d, n.strip_prefix("CTRL_expressions_").unwrap_or(n), k))
        }).collect();
        curves.sort_by(|x, y| y.0.total_cmp(&x.0));
        if let Some(top) = curves.first() {
            let named: Vec<String> = curves.iter().take(5).map(|c| format!("{} by {:.2} at {:.2} s", c.1, c.0, when(c.2))).collect();
            said.push((top.0, format!("{name} face: {}{}", named.join(", "), if curves.len() > 5 { format!(" and {} more", curves.len() - 5) } else { String::new() }), when(top.2)));
        }
    }
    said
}

// ------------------------------------------------------------------ the pictures

/// Where a part is in the picture of a frame: its middle and half its side, in pixels.
pub fn place(film: &Film, p: &Person, k: usize, part: Part) -> Option<([f32; 2], f32)> {
    let here: Vec<(usize, [f32; 2])> = (0..p.bones.len()).filter(|&i| part.holds(&p.bones[i])).filter_map(|i| p.screen.get(k)?[i].map(|s| (i, [s[0] * film.size[0], s[1] * film.size[1]]))).collect();
    let inside = |s: &[f32; 2]| s[0] >= 0.0 && s[1] >= 0.0 && s[0] <= film.size[0] && s[1] <= film.size[1];
    if !here.iter().any(|h| inside(&h.1)) { return None }
    let px = film.px_per_cm(k + p.from, p.at[k][here[0].0]);
    let (mut low, mut high) = ([f32::MAX; 2], [f32::MIN; 2]);
    for (_, s) in &here { for i in 0..2 { low[i] = low[i].min(s[i]); high[i] = high[i].max(s[i]); } }
    let mut mid = [(low[0] + high[0]) / 2.0, (low[1] + high[1]) / 2.0];
    // The joint of a head is where it sits on the neck; the face is over it.
    if part == Part::Face { mid[1] -= 7.0 * px; }
    Some((mid, ((high[0] - low[0]).max(high[1] - low[1]) / 2.0 + part.margin() * px).max(24.0)))
}

/// One picture: a row a time, the films side by side, cut to the part at its own size.
fn sheet(films: &[Film], folders: &[PathBuf], who: &str, part: Part, times: &[f32]) -> Result<(PathBuf, String)> {
    ensure!(times.len() <= 4, "at most 4 times in one picture");
    let people: Vec<&Person> = match films {
        [a, b] => vec![&a.people[who], same(a, b, who).ok_or_else(|| anyhow!("{who} is not in the second film"))?],
        _ => vec![&films[0].people[who]],
    };
    let pairs = films.get(1).map(|b| moments(&films[0], b).0);
    let mut cuts: Vec<(usize, usize, [f32; 2], f32)> = Vec::new();
    let mut half = 0f32;
    for &t in times {
        let k = ((t - films[0].from) * films[0].fps).round().max(0.0) as usize;
        for (n, (film, p)) in films.iter().zip(&people).enumerate() {
            let frame = if n == 0 { Some(k) } else { pairs.as_ref().and_then(|p| p.get(k).copied().flatten()) };
            let frame = frame.filter(|f| *f < film.camera.len()).ok_or_else(|| anyhow!("{t} s is not in {} film", if n == 0 { "the" } else { "the second" }))?;
            let own = frame.checked_sub(p.from).filter(|f| *f < p.frames()).ok_or_else(|| anyhow!("{who} is not there at {t} s"))?;
            let Some((mid, r)) = place(film, p, own, part) else {
                let shown = runs((0..p.frames()).map(|f| place(film, p, f, part).is_some()), 2, 3);
                bail!("{who}'s {} is not in the picture at {t} s; it is at {}", part.name(), shown.iter().take(8).map(|(a, b)| format!("{:.1} to {:.1}", film.second(a + p.from), film.second(b + p.from))).collect::<Vec<_>>().join(", "));
            };
            half = half.max(r);
            cuts.push((n, frame, mid, r));
        }
    }
    let side = (2.0 * half).clamp(300.0, 560.0) as u32;
    let made = std::thread::scope(|s| cuts.iter().map(|&(n, frame, mid, _)| {
        let (film, folder) = (&films[n], &folders[n]);
        s.spawn(move || cut_out(&folder.join("film.mp4"), film, frame, mid, half, side))
    }).collect::<Vec<_>>().into_iter().map(|t| t.join().expect("cuts a picture")).collect::<Result<Vec<_>>>())?;
    let (cols, gap) = (films.len() as u32, 6);
    let mut out = image::RgbImage::from_pixel(cols * side + (cols - 1) * gap, times.len() as u32 * side + (times.len() as u32 - 1) * gap, image::Rgb([255, 0, 160]));
    for (i, one) in made.iter().enumerate() {
        let i = i as u32;
        image::imageops::replace(&mut out, one, ((i % cols) * (side + gap)) as i64, ((i / cols) * (side + gap)) as i64);
    }
    let last = folders.last().expect("a film");
    let path = last.join(format!("{who}-{}-{}.png", part.name().replace(' ', "-"), times.iter().map(|t| format!("{t:.2}")).collect::<Vec<_>>().join("-")));
    out.save(&path).with_context(|| format!("writing {}", path.display()))?;
    let rows: Vec<String> = times.iter().map(|t| format!("{t:.2} s")).collect();
    Ok((path, format!("{who}, {}: rows {}{}", part.name(), rows.join(", "), if cols == 2 { "; left the first film, right the second" } else { "" })))
}

fn cut_out(film: &Path, of: &Film, frame: usize, mid: [f32; 2], half: f32, side: u32) -> Result<image::RgbImage> {
    // Just before it, so that rounding never gives its neighbour. The cut may lie past the edge: padded first.
    let at = ((frame as f32 - 0.5) / of.fps).max(0.0);
    let (r, pad) = (half.round() as i64, half.round() as i64 + 2);
    let (x, y) = (mid[0].clamp(0.0, of.size[0]).round() as i64, mid[1].clamp(0.0, of.size[1]).round() as i64);
    let filter = format!("format=rgb24,pad=iw+{0}:ih+{0}:{pad}:{pad},crop={1}:{1}:{x2}:{y2},scale={side}:{side}:flags=lanczos", 2 * pad, 2 * r, x2 = x - r + pad, y2 = y - r + pad);
    let mut command = Command::new("ffmpeg");
    command.args(["-v", "error", "-ss", &format!("{at:.4}"), "-i"]).arg(film).args(["-frames:v", "1", "-vf", &filter, "-f", "rawvideo", "-pix_fmt", "rgb24", "-"]);
    let ran = relay_core::proc::output_with_timeout(&mut command, Duration::from_secs(60)).context("running ffmpeg")?.ok_or_else(|| anyhow!("ffmpeg did not finish"))?;
    image::RgbImage::from_raw(side, side, ran.stdout).ok_or_else(|| anyhow!("no picture at {at:.2} s of {}: {}", film.display(), String::from_utf8_lossy(&ran.stderr).trim()))
}

// ------------------------------------------------------------------ since the last film

/// `ue_film`'s `since_last`: `new` held against `old`, the film made before it. Only the seconds and
/// the bodies both films cover count: a body that `people` left out of one film is not missing from
/// it. Bodies are matched by name, not by class and place as `same` does for `ue_anim`: among several
/// bodies of one class, a missing one would otherwise be paired with its neighbour. Bodies missing or
/// new come first, then the faults that are new, then the biggest moves.
pub fn since(old_name: &str, new_name: &str, old: &Film, new: &Film) -> Value {
    let (lo, hi) = (old.from.max(new.from), old.second(old.camera.len()).min(new.second(new.camera.len())));
    let inside = |film: &Film, frame: usize| (lo..=hi).contains(&film.second(frame));
    let covers = |film: &Film, p: &Person| (0..p.frames()).any(|k| inside(film, k + p.from));
    let mut bodies: Vec<String> = Vec::new();
    let mut both: Vec<(&String, &Person, &Person)> = Vec::new();
    for (name, p) in old.people.iter().filter(|(_, p)| covers(old, p)) {
        match new.people.get(name) {
            Some(q) if covers(new, q) => both.push((name, p, q)),
            _ if new.passed_over.contains(name) => {}
            _ => bodies.push(format!("{name} is missing: in {old_name}, not in {new_name}")),
        }
    }
    for name in new.people.iter().filter(|(_, p)| covers(new, p)).map(|(n, _)| n) {
        match old.people.get(name) {
            Some(q) if covers(old, q) => {}
            _ if old.passed_over.contains(name) => {}
            _ => bodies.push(format!("{name} is new: in {new_name}, not in {old_name}")),
        }
    }
    // Frames of the older film that fall in the seconds both cover, and their frames in the newer.
    let (pairs, _) = moments(old, new);
    let pairs: Vec<Option<usize>> = pairs.into_iter().enumerate().map(|(k, at)| at.filter(|_| inside(old, k))).collect();
    let mut moved: Vec<(f32, String)> = both.iter().flat_map(|(name, p, q)| person(old, p, q, &pairs, name, None)).map(|m| (m.0, m.1)).collect();
    moved.sort_by(|x, y| y.0.total_cmp(&x.0));
    // Faults of the bodies the newer film has, in the seconds both cover.
    let names: Vec<String> = new.people.iter().filter(|(_, p)| covers(new, p)).map(|(n, _)| n.clone()).collect();
    let within = |judged: Vec<Finding>, film: &Film| -> Vec<Finding> { judged.into_iter().filter(|f| inside(film, f.at)).collect() };
    let was = seen(&within(judge(old).findings, old), &names);
    let now = seen(&within(judge(new).findings, new), &names);
    let fresh: Vec<String> = now.iter().filter(|g| !was.iter().any(|w| w.0.kind == g.0.kind && w.0.who == g.0.who && w.0.part == g.0.part && w.0.thing == g.0.thing))
        .map(|g| line(new, &g.0, &g.1.iter().collect::<Vec<_>>())).collect();
    let mut out = serde_json::Map::new();
    out.insert("against".into(), json!(old_name));
    out.insert("seconds".into(), json!(format!("{lo:.2} to {hi:.2} s")));
    out.insert("bodies".into(), if bodies.is_empty() { json!("none missing or new") } else { json!(bodies) });
    if !fresh.is_empty() {
        let mut shown: Vec<String> = fresh.iter().take(SINCE_FAULTS).cloned().collect();
        if fresh.len() > SINCE_FAULTS { shown.push(format!("and {} more", fresh.len() - SINCE_FAULTS)); }
        out.insert("faults_new".into(), json!(shown));
    } else {
        out.insert("faults_new".into(), json!("none"));
    }
    let lines: Vec<&String> = moved.iter().take(SINCE_MOVES).map(|m| &m.1).collect();
    out.insert("moved".into(), if lines.is_empty() { json!(format!("nothing by more than {MOVED_CM} cm")) } else { json!(lines) });
    out.insert("pictures".into(), json!(format!("ue_anim with films [\"{old_name}\", \"{new_name}\"] shows both pictures")));
    Value::Object(out)
}

/// Lines of `since`: the faults new, and the biggest moves.
const SINCE_FAULTS: usize = 3;
const SINCE_MOVES: usize = 3;

// ------------------------------------------------------------------ every clip

#[derive(Serialize, Deserialize, Clone, Default)]
struct Clip {
    /// What its pose was made from: the same files give the same pose.
    #[serde(default)]
    key: String,
    #[serde(default)]
    length: f32,
    #[serde(default)]
    bones: Vec<String>,
    /// x y z of each bone, sample after sample, in hundredths of a cm.
    #[serde(default)]
    at: Vec<i32>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    error: Option<String>,
}

type Clips = BTreeMap<String, Clip>;

fn read(path: &Path) -> Clips {
    std::fs::read(path).ok().and_then(|raw| serde_json::from_slice(&raw).ok()).unwrap_or_default()
}

fn write(path: &Path, clips: &Clips) -> Result<()> {
    let part = path.with_extension("part");
    std::fs::write(&part, serde_json::to_vec(clips)?)?;
    Ok(std::fs::rename(part, path)?)
}

/// `ue_anim` with `clips`: which animations are no longer what they were. `ask` runs `anim_state.py`.
pub fn clips(root: &Path, main: Option<&Path>, args: &Value, ask: impl Fn(Value) -> Result<Value>) -> Result<Value> {
    let path = args["clips"].as_str().unwrap_or("/Game");
    let dir = root.join("Saved/Relay/Clips");
    std::fs::create_dir_all(&dir)?;
    let mesh = &args["mesh"];
    // Another body is another state.
    let tag = mesh.as_str().map_or(String::new(), |m| format!("-{}", m.rsplit('/').next().unwrap_or(m).split('.').next().unwrap_or(m)));
    let (good_at, now_at) = (dir.join(format!("good{tag}.json")), dir.join(format!("now{tag}.json")));
    let listed = ask(json!({"action": "list", "path": path, "mesh": mesh}))?;
    let keys: BTreeMap<String, String> = serde_json::from_value(listed["clips"].clone())?;
    ensure!(!keys.is_empty(), "no animation under {path}");
    // A worktree starts from the good state of the main checkout, its poses included.
    let (from, borrowed) = match main.map(|m| m.join("Saved/Relay/Clips").join(format!("good{tag}.json"))) { Some(m) if !good_at.exists() && m.exists() => (m, true), _ => (good_at.clone(), false) };
    let mut good = read(&from);
    let mut now = read(&now_at);
    let known = |clip: &Clip, key: &str| clip.key == key && clip.error.is_none();
    now.retain(|name, clip| !name.starts_with(path) || keys.get(name).is_some_and(|key| known(clip, key)));
    for (name, key) in &keys {
        if let Some(clip) = good.get(name).filter(|clip| known(clip, key)) { now.entry(name.clone()).or_insert_with(|| clip.clone()); }
    }
    let mut left: Vec<&String> = keys.keys().filter(|name| !now.contains_key(*name)).collect();
    let (posed, part) = (left.len(), dir.join(format!("part-{}.json", std::process::id())));
    while !left.is_empty() {
        let done = ask(json!({"action": "sample", "clips": left, "mesh": mesh, "out": part, "within_s": 5}))?["done"].as_u64().unwrap_or(0) as usize;
        ensure!(done > 0, "the editor posed no animation of {}", left.len());
        let made = read(&part);
        for name in left.drain(..done.min(left.len())) {
            let mut clip = made.get(name).cloned().unwrap_or_default();
            clip.key = keys[name].clone();
            now.insert(name.clone(), clip);
        }
    }
    let _ = std::fs::remove_file(&part);
    if posed > 0 { write(&now_at, &now)?; }
    let of = |name: &str| name.rsplit('/').next().unwrap_or(name).to_string();
    let mine: Clips = now.iter().filter(|(n, _)| keys.contains_key(*n)).map(|(n, c)| (n.clone(), c.clone())).collect();
    let failed: Vec<String> = mine.iter().filter_map(|(n, c)| Some(format!("{}: {}", of(n), c.error.as_ref()?))).collect();
    let had = good.keys().any(|n| n.starts_with(path));
    let mut answer = json!({"clips": keys.len(), "posed_now": posed});
    if had {
        let mut moved: Vec<(f32, String)> = mine.iter().filter_map(|(n, c)| { let (cm, how) = apart(good.get(n)?, c)?; Some((cm, format!("{n}: {how}"))) }).collect();
        moved.sort_by(|a, b| b.0.total_cmp(&a.0));
        let new: Vec<String> = mine.keys().filter(|n| !good.contains_key(*n)).map(|n| of(n)).collect();
        let gone: Vec<String> = good.keys().filter(|n| n.starts_with(path) && !keys.contains_key(*n)).map(|n| of(n)).collect();
        answer["moved"] = if moved.is_empty() { json!("none") } else { json!(moved.iter().take(30).map(|m| &m.1).collect::<Vec<_>>()) };
        if moved.len() > 30 { answer["moved_in_all"] = json!(moved.len()); }
        for (key, list) in [("new", new), ("gone", gone)] { if !list.is_empty() { answer[key] = json!(list.iter().take(30).collect::<Vec<_>>()); } }
        if borrowed { answer["against"] = json!("the main checkout's good state"); }
    }
    if !failed.is_empty() { answer["not_posed"] = json!(failed.iter().take(10).collect::<Vec<_>>()); }
    if !had || args["keep"] == true {
        good.retain(|n, _| !n.starts_with(path) || keys.contains_key(n));
        good.extend(mine.into_iter().filter(|(_, c)| c.error.is_none()));
        write(&good_at, &good)?;
        answer["kept"] = json!(if had { "this is the good state now" } else { "there was no good state: this is it now" });
    }
    Ok(answer)
}

/// How far a clip is from what it was, and how to say it; None when it is the same.
fn apart(was: &Clip, now: &Clip) -> Option<(f32, String)> {
    if was.key == now.key || was.error.is_some() || now.error.is_some() { return None }
    let longer = ((was.length - now.length).abs() > 0.01).then(|| format!("{:.2} s long, was {:.2}", now.length, was.length));
    let (n, m) = (was.at.len() / 3 / was.bones.len().max(1), now.at.len() / 3 / now.bones.len().max(1));
    let at = |c: &Clip, sample: usize, bone: usize| { let i = 3 * (sample * c.bones.len() + bone); [0, 1, 2].map(|x| c.at.get(i + x).map_or(0.0, |v| *v as f32 / 100.0)) };
    let mut worst: (f32, usize, usize) = (0.0, 0, 0);
    if n > 0 && m > 0 {
        for (i, bone) in was.bones.iter().enumerate() {
            let Some(j) = now.bones.iter().position(|b| b == bone) else { continue };
            for s in 0..n {
                // The same share of the clip, when it got longer.
                let t = if n > 1 { (s * (m - 1) + (n - 1) / 2) / (n - 1) } else { 0 };
                let d = len(sub(at(was, s, i), at(now, t, j)));
                if d > worst.0 { worst = (d, s, i); }
            }
        }
    }
    let (cm, s, i) = worst;
    if cm < 0.3 && longer.is_none() { return None }
    let moved = (cm >= 0.3).then(|| format!("up to {cm:.1} cm ({}) at {:.2} s", was.bones[i], was.length * s as f32 / (n.max(2) - 1) as f32));
    Some((cm, moved.into_iter().chain(longer).collect::<Vec<_>>().join("; ")))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::unreal_motion::tests::filmed;
    use std::io::Write;

    /// The film of a stand-in game: grey, with a white spot where Mara's right hand is.
    fn picture(folder: &Path) -> bool {
        let film = Film::read(folder).unwrap();
        let (w, h) = (film.size[0] as usize, film.size[1] as usize);
        let Ok(mut ffmpeg) = Command::new("ffmpeg").args(["-v", "error", "-f", "rawvideo", "-pix_fmt", "gray", "-s", &format!("{w}x{h}"), "-r", "30", "-i", "-", "-pix_fmt", "yuv420p", "-preset", "ultrafast"]).arg(folder.join("film.mp4")).stdin(std::process::Stdio::piped()).spawn() else { eprintln!("no ffmpeg; skipping"); return false };
        let mara = &film.people["Mara"];
        let hand = mara.index("hand_r").unwrap();
        let mut pipe = ffmpeg.stdin.take().unwrap();
        for joints in mara.screen.iter().take(mara.frames()) {
            let mut gray = vec![60u8; w * h];
            if let Some(s) = joints[hand] {
                let (x, y) = ((s[0] * w as f32) as i64, (s[1] * h as f32) as i64);
                for (dx, dy) in (-6..=6).flat_map(|dx| (-6..=6).map(move |dy| (dx, dy))) {
                    if (0..w as i64).contains(&(x + dx)) && (0..h as i64).contains(&(y + dy)) { gray[(y + dy) as usize * w + (x + dx) as usize] = 255; }
                }
            }
            pipe.write_all(&gray).unwrap();
        }
        drop(pipe);
        ffmpeg.wait().unwrap().success()
    }

    #[test]
    fn two_films_say_what_moved_and_show_it() {
        let root = tempfile::tempdir().unwrap();
        let at = |n: &str| root.path().join("Saved/Relay/Film").join(n);
        std::fs::create_dir_all(at("a")).unwrap();
        std::fs::create_dir_all(at("b")).unwrap();
        if filmed(&at("a"), &["--seconds", "4"]).is_none() || filmed(&at("b"), &["--seconds", "4", "--shift", "8"]).is_none() { return }
        let same = films(root.path(), &json!({"films": ["a", "a"]})).unwrap();
        assert!(same["moved"].as_str().unwrap().starts_with("nothing") && same["faults_new"].is_null() && same["faults_gone"].is_null(), "{same}");
        let said = films(root.path(), &json!({"films": ["a", "b"]})).unwrap();
        let moved = said["moved"].as_array().unwrap();
        assert_eq!(moved.len(), 1, "{said}");
        assert!(moved[0].as_str().unwrap().starts_with("Mara right hand: up to 8.0 cm (") && moved[0].as_str().unwrap().contains("3.00 to 3."), "{said}");
        assert!(said.to_string().len() < 1_200, "{}", said.to_string().len());

        if !picture(&at("a")) || !picture(&at("b")) { return }
        let said = films(root.path(), &json!({"films": ["a", "b"], "person": "mara", "part": "right hand"})).unwrap();
        let sheet = image::open(said["_images"][0]["path"].as_str().unwrap()).unwrap().to_rgb8();
        let side = sheet.height();
        assert_eq!(sheet.width(), 2 * side + 6, "one row, two films: {said}");
        for left in [0, side + 6] {
            let white: Vec<(u32, u32)> = (0..side).flat_map(|y| (0..side).map(move |x| (x, y))).filter(|(x, y)| sheet.get_pixel(left + x, *y)[0] > 200).collect();
            assert!(!white.is_empty(), "the hand is in both");
            let (x, y) = (white.iter().map(|w| w.0).sum::<u32>() / white.len() as u32, white.iter().map(|w| w.1).sum::<u32>() / white.len() as u32);
            assert!(x > side / 8 && x < side * 7 / 8 && y > side / 8 && y < side * 7 / 8, "and not at its edge: {x} {y} of {side}");
        }
        let error = films(root.path(), &json!({"films": ["c"]})).unwrap_err().to_string();
        assert!(error.contains("the newest here: ") && error.contains('a'), "{error}");
        let lines = films(root.path(), &json!({"films": ["a"], "faces": true, "person": "Elias"})).unwrap();
        assert!(lines["faces"]["Elias"][0].as_str().unwrap().contains("browRaiseInL 0.9"), "{lines}");
    }

    #[test]
    fn a_shot_that_got_longer_does_not_move_the_next() {
        let film = |shots: Vec<[usize; 2]>| Film { fps: 30.0, from: 0.0, size: [1280.0, 720.0], camera: vec![[0.0; 7]; shots.last().unwrap()[1] + 1], shots, people: BTreeMap::new(), through: Vec::new(), things: Vec::new(), loose: Vec::new(), unchecked: vec![], passed_over: vec![] };
        let (pairs, by_shot) = moments(&film(vec![[0, 9], [10, 19]]), &film(vec![[0, 14], [15, 20]]));
        assert!(by_shot);
        assert_eq!((pairs[9], pairs[10], pairs[15], pairs[16]), (Some(9), Some(15), Some(20), None));
    }

    /// A stand-in for the editor: every clip has one bone, at the height its key says.
    #[test]
    fn only_clips_that_changed_are_posed_and_only_those_that_moved_are_listed() {
        let root = tempfile::tempdir().unwrap();
        let asked = std::cell::RefCell::new(0);
        let state = |heights: Vec<(&'static str, i32, &'static str)>| {
            let asked = &asked;
            move |ask: Value| -> Result<Value> {
                if ask["action"] == "list" { return Ok(json!({"clips": heights.iter().map(|h| (format!("/Game/A/{}", h.0), json!(h.2))).collect::<serde_json::Map<_, _>>()})) }
                // Two at a time, as an editor that runs out of seconds.
                let these: Vec<&str> = ask["clips"].as_array().unwrap().iter().take(2).filter_map(Value::as_str).collect();
                *asked.borrow_mut() += these.len();
                let made: serde_json::Map<String, Value> = these.iter().map(|n| { let h = heights.iter().find(|h| n.ends_with(h.0)).unwrap(); (n.to_string(), json!({"length": 1.0, "bones": ["hand_r"], "at": [0, 0, 100, 0, 0, h.1, 0, 0, 100]})) }).collect();
                std::fs::write(ask["out"].as_str().unwrap(), serde_json::to_vec(&made)?)?;
                Ok(json!({"done": these.len()}))
            }
        };
        let run = |heights, extra: Value| { let mut args = json!({"clips": "/Game/A"}); args.as_object_mut().unwrap().extend(extra.as_object().unwrap().clone()); clips(root.path(), None, &args, state(heights)).unwrap() };
        let first = run(vec![("Walk", 100, "w1"), ("Run", 100, "r1"), ("Sit", 100, "s1")], json!({}));
        assert!(first["kept"].as_str().unwrap().contains("no good state") && *asked.borrow() == 3, "{first}");
        let same = run(vec![("Walk", 100, "w1"), ("Run", 100, "r1"), ("Sit", 100, "s1")], json!({}));
        assert!(same["moved"] == "none" && *asked.borrow() == 3, "nothing is posed twice: {same}");
        // Run moved by 4 cm, Sit was saved again and is the same, Walk went and Jump came.
        let after = run(vec![("Run", 500, "r2"), ("Sit", 100, "s2"), ("Jump", 100, "j1")], json!({}));
        assert_eq!(after["moved"], json!(["/Game/A/Run: up to 4.0 cm (hand_r) at 0.50 s"]), "{after}");
        assert_eq!((&after["new"], &after["gone"], &after["posed_now"]), (&json!(["Jump"]), &json!(["Walk"]), &json!(3)));
        assert!(run(vec![("Run", 500, "r2"), ("Sit", 100, "s2"), ("Jump", 100, "j1")], json!({"keep": true}))["kept"].is_string());
        let kept = run(vec![("Run", 500, "r2"), ("Sit", 100, "s2"), ("Jump", 100, "j1")], json!({}));
        assert!(kept["moved"] == "none" && kept["new"].is_null() && kept["posed_now"] == 0, "{kept}");
    }

    /// What two long films and a game full of clips cost: `cargo test -p relay-cli --bin relay two_long -- --ignored --nocapture`
    #[test]
    #[ignore]
    fn two_long_films_and_three_hundred_clips() {
        let root = tempfile::tempdir().unwrap();
        let at = |n: &str| root.path().join("Saved/Relay/Film").join(n);
        std::thread::scope(|s| for (n, more) in [("a", "0"), ("b", "8")] { let dir = at(n); s.spawn(move || { std::fs::create_dir_all(&dir).unwrap(); filmed(&dir, &["--seconds", "70", "--shift", more]).unwrap(); picture(&dir) }); });
        let t = std::time::Instant::now();
        let said = films(root.path(), &json!({"films": ["a", "b"]})).unwrap();
        println!("two films of 70 s compared in {:.0} ms, {} bytes: {said}", t.elapsed().as_secs_f32() * 1e3, said.to_string().len());
        let t = std::time::Instant::now();
        let said = films(root.path(), &json!({"films": ["a", "b"], "person": "Mara", "part": "right hand"})).unwrap();
        let (w, h) = image::image_dimensions(said["_images"][0]["path"].as_str().unwrap()).unwrap();
        println!("with the picture {:.0} ms, {w} x {h}, about {} tokens: {}", t.elapsed().as_secs_f32() * 1e3, w.div_ceil(28) * h.div_ceil(28), said["picture"]);
        let clip = |n: usize, key: &str| json!({"length": 6.0, "bones": (0..32).map(|b| format!("bone_{b}")).collect::<Vec<_>>(), "at": (0..36 * 32 * 3).map(|i| i * 7 % 9000 + if key == "2" && n == 7 { 200 } else { 0 }).collect::<Vec<_>>()});
        for key in ["1", "2", "2"] {
            let t = std::time::Instant::now();
            let said = clips(root.path(), None, &json!({"clips": "/Game"}), |ask| {
                if ask["action"] == "list" { return Ok(json!({"clips": (0..300).map(|n| (format!("/Game/A{n}"), json!(key))).collect::<serde_json::Map<_, _>>()})) }
                let these = ask["clips"].as_array().unwrap();
                std::fs::write(ask["out"].as_str().unwrap(), serde_json::to_vec(&these.iter().map(|c| (c.as_str().unwrap().into(), clip(c.as_str().unwrap()[7..].parse().unwrap(), key))).collect::<serde_json::Map<_, _>>())?)?;
                Ok(json!({"done": these.len()}))
            }).unwrap();
            println!("300 clips in {:.0} ms with the stand-in's making of them: {said}", t.elapsed().as_secs_f32() * 1e3);
        }
    }
}

//! Close-ups for `ue_film`: the film's own frames, cut at their full size to the hand, the foot or
//! the held thing where a finding is at its worst, and to every hand that holds something. A finger
//! on the wrong side of a grip is right in every number, and too small to see in a whole frame.

use crate::unreal_accepted::Accepted;
use crate::unreal_compare::{place, Part};
use crate::unreal_motion::{groups, len, limb, part_name, side, sub, Film, Finding, Judged, Limb, Person, SEEN_PX, V3};
use anyhow::{Context, Result};
use serde_json::{json, Value};
use std::path::{Path, PathBuf};

const FINDINGS: usize = 5;
const HANDS: usize = 4;
const ACCEPTED: usize = 2;
/// A smaller cut is enlarged to this long side, but never past three times: that shows no more.
const SIDE: u32 = 360;

/// One picture to cut.
struct Cut {
    who: String,
    part: String,
    frame: usize,
    /// Its middle and half its side, and the point it is about, in pixels of the frame.
    mid: [f32; 2],
    half: f32,
    point: [f32; 2],
    says: Vec<String>,
}

/// What was made, for the answer.
#[derive(Default)]
pub struct Made {
    lines: Vec<String>,
    /// What could not be cut.
    pub notes: Vec<String>,
    unseen: Vec<String>,
}

fn part_of(limb_: Limb, side_: char) -> Option<Part> {
    Some(match (limb_, side_) {
        (Limb::Hand, 'l') => Part::Left,
        (Limb::Hand, 'r') => Part::Right,
        (Limb::Head, _) => Part::Face,
        _ => return None,
    })
}

fn inside(film: &Film, p: [f32; 2]) -> bool { (0.0..=film.size[0]).contains(&p[0]) && (0.0..=film.size[1]).contains(&p[1]) }

/// A joint in the picture, in pixels.
fn joint(film: &Film, p: &Person, k: usize, i: usize) -> Option<[f32; 2]> {
    p.screen.get(k)?.get(i).copied().flatten().map(|s| [s[0] * film.size[0], s[1] * film.size[1]]).filter(|s| inside(film, *s))
}

/// The joint a finding is about, in the picture: the finger its words name, that of its part, or
/// another of the same limb where that one is past the edge.
fn worst_joint(film: &Film, p: &Person, k: usize, f: &Finding) -> Option<usize> {
    let first = named_joint(p, f)?;
    let same = |j: &usize| limb(&p.bones[*j]) == limb(&p.bones[first]) && side(&p.bones[*j]) == side(&p.bones[first]);
    std::iter::once(first).chain((0..p.bones.len()).filter(same)).find(|&j| joint(film, p, k, j).is_some())
}

fn named_joint(p: &Person, f: &Finding) -> Option<usize> {
    let named = f.words.strip_prefix('(').and_then(|w| w.split_once(')')).and_then(|(b, _)| p.index(b));
    let s = if f.part.starts_with("left") { 'l' } else if f.part.starts_with("right") { 'r' } else { ' ' };
    named.or_else(|| p.index(&f.part)).or_else(|| match f.part.rsplit(' ').next()? {
        "hand" => p.joint(Limb::Hand, s),
        "foot" => p.joint(Limb::Foot, s),
        // The elbow: the joint that should bend.
        "arm" => p.parent.get(&p.bones[p.joint(Limb::Hand, s)?])?.as_deref().and_then(|b| p.index(b)),
        "face" | "eyes" => p.bones.iter().position(|b| b.to_ascii_lowercase().contains("head")),
        _ => None,
    })
}

/// A box in pixels round points, as a middle and half a side with `room` pixels to spare.
fn round(points: &[[f32; 2]], room: f32) -> ([f32; 2], f32) {
    let (mut low, mut high) = (points[0], points[0]);
    for p in points { for i in 0..2 { low[i] = low[i].min(p[i]); high[i] = high[i].max(p[i]); } }
    ([(low[0] + high[0]) / 2.0, (low[1] + high[1]) / 2.0], (high[0] - low[0]).max(high[1] - low[1]) / 2.0 + room)
}

/// The cut round one joint: a hand or a face as `ue_anim` cuts it, else a hand's length and more round it.
fn around(film: &Film, p: &Person, k: usize, i: usize) -> Option<([f32; 2], f32, [f32; 2])> {
    let point = joint(film, p, k, i)?;
    let bone = &p.bones[i];
    if let Some((mid, half)) = part_of(limb(bone), side(bone)).and_then(|part| place(film, p, k, part)) { return Some((mid, half, point)) }
    // As much as shows the limb, on a giant too.
    let long = (0..p.bones.len()).filter(|&j| p.parent.get(&p.bones[j]).and_then(|u| u.as_deref()) == Some(bone) || p.parent.get(bone).and_then(|u| u.as_deref()) == Some(&p.bones[j])).map(|j| len(sub(p.at[k][j], p.at[k][i]))).fold(0f32, f32::max);
    Some((point, (0.6 * long).max(22.0) * film.px_per_cm(k + p.from, p.at[k][i]), point))
}

/// The same with the thing the hand holds, as much of it as the picture shows.
fn with_item(film: &Film, p: &Person, k: usize, hand: usize, item: &str) -> Option<([f32; 2], f32, [f32; 2])> {
    let (mid, half, point) = around(film, p, k, hand)?;
    let (a, b) = p.items.get(item)?.line(k)?;
    let mut points = vec![[mid[0] - half, mid[1] - half], [mid[0] + half, mid[1] + half]];
    points.extend([a, b].iter().filter_map(|e| film.project(k + p.from, *e)).filter(|e| inside(film, *e)));
    let (mid, half) = round(&points, 0.0);
    Some((mid, half, point))
}

fn of_finding(film: &Film, f: &Finding) -> Option<([f32; 2], f32, [f32; 2])> {
    let Some(p) = film.people.get(&f.who) else {
        // A thing that hangs in the air.
        let l = film.loose.iter().find(|l| l.0 == f.at && l.1 == f.who)?;
        let at: V3 = [l.4, l.5, l.6];
        let point = film.project(f.at, at).filter(|s| inside(film, *s))?;
        return Some((point, 18.0 * film.px_per_cm(f.at, at), point));
    };
    let k = f.at.checked_sub(p.from).filter(|k| *k < p.frames())?;
    let i = worst_joint(film, p, k, f)?;
    let item = (f.kind == "held").then(|| p.items.keys().filter(|n| f.words.starts_with(n.as_str())).max_by_key(|n| n.len())).flatten();
    let Some(item) = item else { return around(film, p, k, i) };
    let (mid, half, _) = with_item(film, p, k, i, item)?;
    // What it goes into: the bone of the body, or the end of it away from the hand.
    let (a, b) = p.items[item].line(k)?;
    let far = if len(sub(a, p.at[k][i])) > len(sub(b, p.at[k][i])) { a } else { b };
    let point = p.index(&f.thing).and_then(|j| joint(film, p, k, j)).or_else(|| film.project(f.at, far).filter(|s| inside(film, *s)));
    Some((mid, half, point.unwrap_or(mid)))
}

/// The frame in which a joint is seen largest and well inside the picture, of those `may`.
fn best_seen(film: &Film, p: &Person, i: usize, may: impl Fn(usize) -> bool) -> Option<usize> {
    (0..p.frames()).filter(|k| may(*k)).filter_map(|k| {
        let at = joint(film, p, k, i)?;
        let edge = (0..2).map(|n| at[n].min(film.size[n] - at[n]) / film.size[n]).fold(f32::MAX, f32::min);
        Some((k, film.px_per_cm(k + p.from, p.at[k][i]) * (0.3 + edge.min(0.15) / 0.15)))
    }).max_by(|a, b| a.1.total_cmp(&b.1)).map(|b| b.0)
}

fn pick(film: &Film, judged: &Judged, accepted: &[Accepted]) -> (Vec<Cut>, Vec<String>) {
    let (mut cuts, mut unseen): (Vec<Cut>, Vec<String>) = (Vec::new(), Vec::new());
    let near = (film.fps * 0.5) as usize;
    for (f, _) in groups(&judged.findings) {
        if f.px < SEEN_PX || f.kind == "lifeless" { continue }
        // Its finding says the rest.
        let says = match f.words.split_once(" goes ") {
            Some((item, _)) if f.kind == "held" => format!("{item} into {}", f.thing),
            _ if f.thing.is_empty() => f.kind.to_string(),
            _ => format!("{} {}", f.kind, f.thing),
        };
        // Two faults of one hand at one time are one picture.
        if let Some(c) = cuts.iter_mut().find(|c| c.who == f.who && c.part == f.part && c.frame.abs_diff(f.at) <= near) {
            c.says.push(says);
            continue;
        }
        if cuts.len() == FINDINGS { continue }
        let Some((mid, half, point)) = of_finding(film, f) else { continue };
        cuts.push(Cut { who: f.who.clone(), part: f.part.clone(), frame: f.at, mid, half, point, says: vec![says] });
    }
    let mut skins: Vec<(&str, usize)> = Vec::new();
    for a in accepted {
        let Some((who, p)) = a.who.as_ref().and_then(|w| Some((w, film.people.get(w)?))) else { continue };
        // The bone comes last; a twist bone is not filmed, and its limb is.
        let Some(i) = a.of.last().and_then(|b| p.index(b).or_else(|| p.joint(limb(b), side(b)))) else { continue };
        if skins.len() == ACCEPTED || skins.contains(&(who, i)) { continue }
        skins.push((who, i));
        let what = format!("{} at {}, let through at export", a.of.first().map_or("", String::as_str), p.bones[i]);
        match best_seen(film, p, i, |_| true).and_then(|k| Some((k, around(film, p, k, i)?))) {
            Some((k, (mid, half, point))) => cuts.push(Cut { who: who.clone(), part: p.bones[i].clone(), frame: k + p.from, mid, half, point, says: vec![format!("{what}, where it is seen largest")] }),
            None => unseen.push(format!("{who}: {what}")),
        }
    }
    let mut hands = 0;
    for (who, p) in &film.people {
        for (item, held) in &p.items {
            for bone in held.hands() {
                let Some(i) = p.joint(Limb::Hand, side(bone)).or_else(|| p.index(bone)) else { continue };
                let part = part_name(Limb::Hand, side(bone));
                let shown = |k: usize| held.line(k).is_some();
                if cuts.iter().any(|c| c.who == *who && c.part == part && c.frame.checked_sub(p.from).is_some_and(shown)) { continue }
                let Some((k, (mid, half, point))) = best_seen(film, p, i, shown).and_then(|k| Some((k, around(film, p, k, i)?))) else {
                    unseen.push(format!("{who} {part} with {item}"));
                    continue;
                };
                if hands == HANDS { continue }
                hands += 1;
                cuts.push(Cut { who: who.clone(), part, frame: k + p.from, mid, half, point, says: vec![format!("holds {item}")] });
            }
        }
    }
    (cuts, unseen)
}

fn plain(name: &str) -> String {
    name.chars().map(|c| if c.is_ascii_alphanumeric() { c } else { '-' }).collect()
}

/// Four ticks that point at the place and leave it clear.
fn mark(picture: &mut image::RgbImage, at: [f32; 2]) {
    let (w, h) = (picture.width() as i32, picture.height() as i32);
    let (x, y) = (at[0] as i32, at[1] as i32);
    let (off, long, wide) = (w.min(h) / 9, w.min(h) / 22, w.min(h) / 400);
    for d in off..off + long {
        for t in -1 - wide..=1 + wide {
            for (px, py) in [(x + d, y + t), (x - d, y + t), (x + t, y + d), (x + t, y - d)] {
                if (0..w).contains(&px) && (0..h).contains(&py) { picture.put_pixel(px as u32, py as u32, if t.abs() <= wide { image::Rgb([255, 40, 160]) } else { image::Rgb([20, 0, 12]) }); }
            }
        }
    }
}

/// Cuts one out of its frame; its size in the frame, and how much it was enlarged.
fn cut(c: &Cut, film: &Film, frame: &Path, to: &Path) -> Result<([u32; 2], f32)> {
    let whole = image::open(frame).with_context(|| format!("reading {}", frame.display()))?.into_rgb8();
    let (w, h) = whole.dimensions();
    // The engine may have drawn another size than was asked.
    let scale = w as f32 / film.size[0];
    let half = (c.half * scale).clamp(48.0, 512.0);
    // What of the square lies in the frame: a hand at its edge is not shown small beside what is past it.
    let span = |mid: f32, most: u32| {
        let low = (mid * scale - half).clamp(0.0, (most as f32 - 48.0).max(0.0));
        (low as u32, ((mid * scale + half).clamp(low + 48.0, most.max(48) as f32) - low) as u32)
    };
    let ((x, wide), (y, high)) = (span(c.mid[0], w), span(c.mid[1], h));
    let mut out = image::imageops::crop_imm(&whole, x, y, wide, high).to_image();
    let larger = (SIDE as f32 / wide.max(high) as f32).clamp(1.0, 3.0);
    if larger > 1.0 {
        let to = |n: u32| (n as f32 * larger).round() as u32;
        out = image::imageops::resize(&out, to(wide), to(high), image::imageops::FilterType::CatmullRom);
    }
    mark(&mut out, [(c.point[0] * scale - x as f32) * larger, (c.point[1] * scale - y as f32) * larger]);
    out.save(to).with_context(|| format!("writing {}", to.display()))?;
    Ok(([wide, high], larger))
}

/// Cuts them into `closeups/` of the film's folder, while its frames are there.
pub fn make(film: &Film, judged: &Judged, accepted: &[Accepted], frames: &[PathBuf], out: &Path) -> Result<Made> {
    let (cuts, unseen) = pick(film, judged, accepted);
    let folder = out.join("closeups");
    if !cuts.is_empty() { std::fs::create_dir_all(&folder)?; }
    let cut_out: Vec<Result<String>> = std::thread::scope(|s| cuts.iter().enumerate().map(|(n, c)| {
        let folder = &folder;
        s.spawn(move || -> Result<String> {
            let frame = frames.get(c.frame).with_context(|| format!("frame {} was not drawn", c.frame))?;
            let name = format!("{}-{}{}-{:.2}s.png", n + 1, plain(&c.who), if c.part.is_empty() { String::new() } else { format!("-{}", plain(&c.part)) }, film.second(c.frame));
            let ([wide, high], larger) = cut(c, film, frame, &folder.join(&name))?;
            Ok(format!("{name}: {} ({wide}x{high}{})", c.says.join("; "), if larger > 1.0 { format!(", shown {larger:.1}x") } else { String::new() }))
        })
    }).collect::<Vec<_>>().into_iter().map(|t| t.join().expect("cuts a picture")).collect());
    let mut made = Made { unseen, ..Made::default() };
    for one in cut_out {
        match one { Ok(line) => made.lines.push(line), Err(error) => made.notes.push(format!("a close-up is missing: {error:#}")) }
    }
    Ok(made)
}

impl Made {
    pub fn said(self, out: &Path) -> Option<Value> {
        if self.lines.is_empty() && self.unseen.is_empty() { return None }
        let mut v = json!({});
        if !self.lines.is_empty() {
            v["in"] = json!(out.join("closeups"));
            v["open_each"] = json!(self.lines);
            v["ask"] = json!("is every finger on the thing, the thumb on its own side, the foot on the floor, the cloth whole?");
        }
        if !self.unseen.is_empty() { v["never_in_the_picture"] = json!(self.unseen); }
        Some(v)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// The close-ups of a film that is on this disk, from its own frames, to look at:
    /// `FILM=<folder with joints.json> FRAMES=<its frames> OUT=<folder> cargo test -p relay-cli --bin relay of_a_real_film -- --ignored --nocapture`
    #[test]
    #[ignore]
    fn of_a_real_film() {
        let at = |k: &str| PathBuf::from(std::env::var(k).unwrap());
        let film = Film::read(&at("FILM")).unwrap();
        let mut frames: Vec<PathBuf> = std::fs::read_dir(at("FRAMES")).unwrap().flatten().map(|e| e.path()).collect();
        frames.sort();
        let begun = std::time::Instant::now();
        let made = make(&film, &crate::unreal_motion::judge(&film), &[], &frames, &at("OUT")).unwrap();
        println!("{} ms, {:#}", begun.elapsed().as_millis(), made.said(&at("OUT")).unwrap());
    }
}

//! A face that acts: feelings that come and go, blinks by themselves, a mouth that says a text, and
//! eyes that go first. All of it is face shapes over time (`f.face()`) and two eye bones (`f.eyes()`),
//! laid over whatever the body does, so a clip of the body needs to know nothing of it.

use super::acting::{Dice, Play, What};
use super::math::{axis, inv, norm, qmul, turn, Trs};
use super::moved::plain;
use super::{globals, Clip, Figure, Joint};
use relay_mesh::math::{add, len, mul, sub, V3};
use serde::Serialize;
use serde_json::json;

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum How { Express, Say, Blink, Eyes }

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Face {
    pub how: How,
    /// A feeling, or what it says.
    #[serde(skip_serializing_if = "String::is_empty")]
    pub text: String,
    pub start: f64,
    pub end: Option<f64>,
    pub fade: f64,
    pub much: f64,
    pub seed: u64,
    /// What the eyes are on: a place or a bone.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub at: Option<crate::recipe::Spot>,
    /// Sounds and when each begins, in place of a text.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub sounds: Vec<(f64, String)>,
}

/// Feelings, as shapes of a face.
pub const FEELINGS: [(&str, &[(&str, f32)]); 12] = [
    ("joy", &[("smile", 1.), ("squint", 0.4), ("brow_up", 0.15)]),
    ("smile", &[("smile", 0.6), ("squint", 0.15)]),
    ("smirk", &[("smile_r", 0.75), ("squint", 0.2), ("brow_up", 0.1)]),
    ("sad", &[("frown", 0.85), ("brow_up", 0.45), ("blink", 0.18)]),
    ("anger", &[("brow_down", 1.), ("squint", 0.35), ("sneer", 0.35), ("frown", 0.4)]),
    ("fear", &[("brow_up", 1.), ("jaw_open", 0.2), ("frown", 0.35)]),
    ("surprise", &[("brow_up", 1.), ("jaw_open", 0.42), ("pucker", 0.2)]),
    ("disgust", &[("sneer", 1.), ("squint", 0.45), ("brow_down", 0.45), ("frown", 0.4)]),
    ("pain", &[("squint", 0.9), ("brow_down", 0.85), ("sneer", 0.7), ("jaw_open", 0.16)]),
    ("effort", &[("brow_down", 0.7), ("squint", 0.45), ("sneer", 0.5), ("jaw_open", 0.12)]),
    ("doubt", &[("brow_down", 0.4), ("squint", 0.3), ("pucker", 0.3)]),
    ("tired", &[("blink", 0.32), ("frown", 0.3), ("jaw_open", 0.05)]),
];

/// The mouth's shapes for the sounds of speech: jaw, pucker, smile, upper lip.
const MOUTHS: [(&str, [f32; 4], f32); 14] = [
    ("rest", [0., 0., 0., 0.], 0.10),
    ("aa", [0.62, 0., 0.10, 0.05], 0.125),
    ("eh", [0.36, 0., 0.34, 0.08], 0.11),
    ("ih", [0.20, 0., 0.45, 0.05], 0.09),
    ("oh", [0.44, 0.60, 0., 0.], 0.13),
    ("oo", [0.18, 0.95, 0., 0.], 0.12),
    ("er", [0.22, 0.42, 0., 0.05], 0.10),
    ("mbp", [0., 0.12, 0., 0.], 0.075),
    ("fv", [0.07, 0., 0.05, 0.32], 0.085),
    ("l", [0.24, 0., 0.12, 0.05], 0.065),
    ("tdn", [0.13, 0., 0.14, 0.05], 0.06),
    ("sz", [0.06, 0., 0.36, 0.10], 0.09),
    ("sh", [0.10, 0.62, 0., 0.12], 0.10),
    ("kg", [0.20, 0., 0.08, 0.], 0.065),
];

fn mouth(name: &str) -> Option<usize> { MOUTHS.iter().position(|m| m.0 == name) }

/// The mouth of a sound told as the ARPAbet has it, or as one of ours.
pub fn sound(s: &str) -> Option<&'static str> {
    let low = s.trim().trim_end_matches(|c: char| c.is_ascii_digit()).to_lowercase();
    if let Some(m) = mouth(&low) { return Some(MOUTHS[m].0) }
    Some(match low.as_str() {
        "" | "sil" | "sp" | "pau" | "_" => "rest",
        "ao" | "ah" | "a" | "ay" | "aw" | "hh" | "h" => "aa",
        "ae" | "ey" | "e" => "eh",
        "iy" | "y" | "i" => "ih",
        "ow" | "oy" | "o" => "oh",
        "uw" | "uh" | "w" | "u" => "oo",
        "r" => "er",
        "m" | "b" | "p" => "mbp",
        "f" | "v" => "fv",
        "t" | "d" | "n" | "th" | "dh" | "dx" => "tdn",
        "s" | "z" => "sz",
        "ch" | "jh" | "zh" => "sh",
        "k" | "g" | "ng" | "x" | "q" | "c" => "kg",
        _ => return None,
    })
}

/// A text as mouths and how long each takes, in the time of plain speech; one that begins a word is said harder.
fn spell(text: &str) -> Vec<(usize, f32, f32)> {
    const PAIRS: [(&str, &[&str]); 30] = [
        ("tion", &["sh", "er", "tdn"]), ("ough", &["oh"]), ("igh", &["aa", "ih"]), ("eau", &["oh"]), ("sch", &["sh"]),
        ("th", &["tdn"]), ("sh", &["sh"]), ("ch", &["sh"]), ("ph", &["fv"]), ("wh", &["oo"]), ("ck", &["kg"]), ("ng", &["kg"]), ("qu", &["kg", "oo"]),
        ("ee", &["ih"]), ("ea", &["ih"]), ("ie", &["ih"]), ("oo", &["oo"]), ("ou", &["aa", "oo"]), ("ow", &["aa", "oo"]), ("oa", &["oh"]), ("oi", &["oh", "ih"]), ("oy", &["oh", "ih"]),
        ("ai", &["eh", "ih"]), ("ay", &["eh", "ih"]), ("ey", &["eh", "ih"]), ("au", &["oh"]), ("aw", &["oh"]), ("er", &["er"]), ("ir", &["er"]), ("ur", &["er"]),
    ];
    let mut out: Vec<(usize, f32, f32)> = Vec::new();
    let mut push = |m: &str, k: f32, hard: f32| if let Some(i) = mouth(m) { out.push((i, MOUTHS[i].2 * k, hard)) };
    let low = text.to_lowercase();
    for (word, own) in low.split_inclusive(char::is_whitespace).zip(text.split_inclusive(char::is_whitespace)) {
        let loud = own.chars().filter(|c| c.is_alphabetic()).count() > 1 && own.chars().filter(|c| c.is_alphabetic()).all(char::is_uppercase);
        let letters: Vec<char> = word.chars().filter(|c| c.is_alphanumeric()).collect();
        let small = letters.len() < 4;
        let mut hard = if loud { 1.35 } else if small { 0.75 } else { 1.12 };
        let mut i = 0;
        while i < letters.len() {
            let left: String = letters[i..].iter().take(4).collect();
            let end = i + 1 == letters.len();
            if let Some((p, m)) = PAIRS.iter().find(|(p, _)| left.starts_with(p)) {
                m.iter().for_each(|m| push(m, if m.len() == 2 && m.starts_with(['a', 'e', 'i', 'o']) { hard } else { 1. }, hard));
                if m.iter().any(|m| m.starts_with(['a', 'e', 'i', 'o'])) { hard = 0.8 }
                i += p.chars().count();
                continue;
            }
            // A last e is not said, and two alike are one.
            let c = letters[i];
            i += 1;
            if c == 'e' && end && letters.len() > 2 || i > 1 && letters[i - 2] == c { continue }
            let m = match c {
                'a' | 'à' | 'â' | 'ä' => "aa", 'e' | 'é' | 'è' | 'ê' => "eh", 'i' | 'y' | 'î' => "ih", 'o' | 'ô' | 'ö' => "oh", 'u' | 'ù' | 'û' | 'ü' | 'w' => "oo",
                'm' | 'b' | 'p' => "mbp", 'f' | 'v' => "fv", 'l' => "l", 't' | 'd' | 'n' => "tdn", 's' | 'z' | 'c' | 'ç' => "sz", 'j' => "sh", 'r' => "er",
                '0'..='9' => { ["oh", "aa", "oo", "ih", "oh", "aa", "ih", "eh", "eh", "aa"][c as usize - '0' as usize] }
                _ => "kg",
            };
            let open = matches!(m, "aa" | "eh" | "ih" | "oh" | "oo");
            push(m, if open { hard.max(0.8) } else { 1. }, hard);
            if open { hard = 0.8 }
        }
        let stop = word.trim_end();
        if stop.ends_with(['.', '!', '?', ':', ';', '…']) { push("rest", 3.8, 1.) } else if stop.ends_with([',', '-', '–', '—']) { push("rest", 2.2, 1.) }
    }
    out
}

/// How long a text takes to say.
pub fn seconds(text: &str) -> f64 { spell(text).iter().map(|s| s.1 as f64).sum::<f64>() + 0.25 }

fn quick(x: f32) -> f32 { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) }

/// A shape by its name, or its two sides.
pub(super) fn shapes(f: &Figure, name: &str) -> Vec<usize> {
    let at = |n: &str| f.morphs.iter().position(|m| m.name == n);
    at(name).map(|i| vec![i]).unwrap_or_else(|| ["_l", "_r"].iter().filter_map(|s| at(&format!("{name}{s}"))).collect())
}

fn none(f: &Figure, want: &str) -> String {
    let has = f.morphs.iter().map(|m| m.name.as_str()).collect::<Vec<_>>();
    format!("the face has no shape for {want}{}: f.eyes() gives a human() all of them, and f.face(\"jaw_open\", pulls) makes one on another body", if has.is_empty() { String::new() } else { format!(" (it has {})", has.join(", ")) })
}

pub(super) fn raise(c: &mut Clip, i: usize, shape: usize, much: f32) {
    if let Some(m) = c.morphs.get_mut(i).and_then(|m| m.get_mut(shape)) { *m = m.max(much.clamp(0., 1.)) }
}

/// One blink at a time: shut in 0.07 s, open again in twice that.
fn blink(f: &Figure, c: &mut Clip, at: f64, much: f32) {
    let lids = shapes(f, "blink");
    let n = c.frames.len();
    let whole = c.length() as f64;
    for i in 0..n {
        let mut t = i as f64 / c.fps as f64 - at;
        if c.looped { t = (t + whole / 2.).rem_euclid(whole) - whole / 2. }
        let v = if t < 0. { quick((t / 0.075) as f32 + 1.) } else if t < 0.03 { 1. } else { quick(1. - ((t - 0.03) / 0.15) as f32) } * much;
        if v > 0. { lids.iter().for_each(|l| raise(c, i, *l, v)) }
    }
}

/// Blinks by themselves: some seventeen a minute, never evenly, now and then two; and with a quick turn of the head.
fn blinks(f: &Figure, c: &mut Clip, from: f64, to: f64, much: f64, seed: u64) -> usize {
    let mut dice = Dice::new(seed ^ 0xB11);
    let head = f.joints.iter().position(|j| plain(&j.name) == "head");
    let turns: Vec<f64> = head.map_or(Vec::new(), |h| {
        let q: Vec<_> = c.frames.iter().map(|p| globals(&f.joints, p)[h].r).collect();
        let speed: Vec<f32> = q.windows(2).map(|w| super::math::degrees(qmul(w[1], inv(w[0]))) * c.fps).collect();
        (1..speed.len().saturating_sub(1)).filter(|i| speed[*i] > 110. && speed[*i] >= speed[i - 1] && speed[*i] > speed[i + 1]).map(|i| i as f64 / c.fps as f64).collect()
    });
    let mut done: Vec<f64> = Vec::new();
    let mut t = from + dice.within(0.5, 2.2) as f64 / much.max(0.05);
    while t < to - 0.12 {
        done.push(t);
        if dice.roll() < 0.12 { done.push(t + 0.27) }
        t += (1.3 - 3.2 * (1. - dice.roll().min(0.93)).ln() as f64).min(7.5) / much.max(0.05);
    }
    for t in turns.into_iter().filter(|t| (from..to).contains(t)) { if done.iter().all(|d| (d - t).abs() > 0.7) { done.push(t) } }
    done.iter().for_each(|t| blink(f, c, *t, 1.));
    done.len()
}

/// A feeling's shapes come up in `fade`, live a little, and go.
fn feel(f: &Figure, c: &mut Clip, name: &str, much: f32, [from, to]: [f64; 2], fade: f64, seed: u64) -> bool {
    let Some((_, parts)) = FEELINGS.iter().find(|x| x.0 == name) else { return false };
    let whole = c.length() as f64;
    let mut dice = Dice::new(seed ^ 0xFACE);
    let mut any = false;
    for (k, (shape, by)) in parts.iter().enumerate() {
        // The brows first, then the mouth; no two on one frame.
        let late = if shape.starts_with("brow") || *shape == "squint" { 0. } else { 0.05 } + 0.02 * k as f64;
        let (p, q) = (dice.roll() * std::f32::consts::TAU, dice.within(0.35, 0.6));
        for s in shapes(f, shape) {
            any = true;
            for i in 0..c.frames.len() {
                let t = i as f64 / c.fps as f64;
                let on = if from <= 0. { 1. } else { quick(((t - from - late) / fade) as f32) };
                let off = if to >= whole { 1. } else { quick(((to + fade - t) / (fade * 1.5)) as f32) };
                let lives = if c.looped { 1. } else { 1. - 0.08 * (0.5 + 0.5 * (t as f32 * q * std::f32::consts::TAU + p).sin()) };
                raise(c, i, s, by * much * on * off * lives);
            }
        }
    }
    any
}

/// The mouth through a list of sounds: each led into before it is heard, and none quite reached where they are quick.
fn speak(f: &Figure, c: &mut Clip, said: &[(f64, f64, usize, f32)], much: f32) -> Result<(), String> {
    let of = [shapes(f, "jaw_open"), shapes(f, "pucker"), shapes(f, "smile"), shapes(f, "sneer")];
    if of[0].is_empty() { return Err(none(f, "a mouth that speaks (jaw_open)")) }
    let (Some(a), Some(z)) = (said.first(), said.last()) else { return Ok(()) };
    for i in 0..c.frames.len() {
        let t = i as f64 / c.fps as f64;
        if t < a.0 - 0.15 || t > z.1 + 0.2 { continue }
        // Lips are there some 50 ms before the sound.
        let t = t + 0.05;
        let (mut v, mut w, mut shut) = ([0f32; 4], 0f32, 0f32);
        for (from, to, m, hard) in said {
            let (mid, half) = ((from + to) / 2., (to - from) / 2. + 0.045);
            let x = ((t - mid) / half) as f32;
            if x.abs() >= 1.6 { continue }
            let g = (-x * x * 1.7).exp();
            // Lips that must meet do, whatever is round them.
            if MOUTHS[*m].0 == "mbp" { shut = shut.max(quick(1.35 - x.abs())) }
            (0..4).for_each(|k| v[k] += g * MOUTHS[*m].1[k] * if k == 0 { *hard } else { hard.min(1.1) });
            w += g;
        }
        let edge = quick(((t - a.0 + 0.1) / 0.1) as f32) * quick(((z.1 + 0.15 - t) / 0.15) as f32);
        for k in 0..4 {
            let x = v[k] / w.max(0.6) * edge * if k == 0 { 1. - 0.96 * shut } else { 1. - 0.3 * shut };
            of[k].iter().for_each(|s| raise(c, i, *s, x * much));
        }
    }
    Ok(())
}

/// The eye bones a figure has.
fn eyes(f: &Figure) -> Vec<usize> { ["eye_l", "eye_r"].iter().filter_map(|n| f.joints.iter().position(|j| plain(&j.name) == *n)).collect() }

/// Eyes that go where the head will be a moment later, and stay on what they look at while it catches up; or on a place.
fn aim(f: &Figure, c: &mut Clip, at: Option<&crate::recipe::Spot>, [from, to]: [f64; 2], fade: f64, much: f32, seed: u64) -> Result<(), String> {
    let all = eyes(f);
    let Some(head) = all.first().and_then(|e| f.joints[*e].parent) else { return Err("the body has no eye bones: f.eyes() gives a human() two, and mat= names what they are made of on another".into()) };
    let rest = globals(&f.joints, &f.rest());
    let (n, whole) = (c.frames.len(), c.length() as f64);
    let ahead = |g: &[Trs]| turn(qmul(g[head].r, inv(rest[head].r)), [0., -1., 0.]);
    let g: Vec<Vec<Trs>> = c.frames.iter().map(|p| globals(&f.joints, p)).collect();
    let mut dice = Dice::new(seed ^ 0xE7E5);
    // Small jumps about what is looked at, a few a second.
    let mut darts = vec![[0f32; 2]; n];
    let mut k = 0;
    while k < n {
        let hold = (dice.within(0.35, 1.6) * c.fps) as usize + 1;
        let d = [dice.within(-1.6, 1.6), dice.within(-1., 1.)];
        darts[k..(k + hold).min(n)].iter_mut().for_each(|x| *x = d);
        k += hold;
    }
    if c.looped { darts[n - 1] = darts[0] }
    for i in 0..n {
        let t = i as f64 / c.fps as f64;
        let on = if from <= 0. { 1. } else { quick(((t - from) / fade) as f32 + 0.5) } * if to >= whole { 1. } else { quick(((to - t) / fade) as f32 + 0.5) } * much;
        // Thrown about, the eyes stay in the middle.
        let on = c.tossed.iter().fold(on, |on, w| on * quick((w[0] - t as f32).max(t as f32 - w[1]) / 0.2));
        if on <= 0. { continue }
        let back = inv(qmul(g[i][head].r, inv(rest[head].r)));
        let want = |j: usize| -> Result<V3, String> { match at {
            Some(crate::recipe::Spot::At(p)) => Ok(sub(p.map(|x| x as f32), g[i][j].t)),
            Some(crate::recipe::Spot::On(b)) => Ok(sub(super::motion::place(f, &g[i], &rest, b)?, g[i][j].t)),
            // Where the head will face in a sixth of a second.
            None => { let k = i + (0.17 * c.fps).round() as usize; Ok(ahead(&g[if k < n { k } else if c.looped { k - (n - 1) } else { n - 1 }])) }
        } };
        for &j in &all {
            let d = turn(back, want(j)?);
            if len(d) < 1e-5 { continue }
            let yaw = d[0].atan2(-d[1]).to_degrees();
            let up = d[2].atan2(d[0].hypot(d[1])).to_degrees();
            // As far as an eye goes with ease; what is behind the head is not looked at.
            let soft = |x: f32, most: f32| most * (x / most).tanh();
            let (yaw, up) = if yaw.abs() > 100. { (0., 0.) } else { (soft(yaw, 34.) + darts[i][0], soft(up, 24.) + darts[i][1]) };
            let q = qmul(axis([0., 0., 1.], (yaw * on).to_radians()), axis([1., 0., 0.], (-up * on).to_radians()));
            c.frames[i][j].r = norm(qmul(f.joints[j].rest.r, qmul(inv(rest[j].r), qmul(q, rest[j].r))));
        }
    }
    Ok(())
}

pub fn act(f: &Figure, c: &mut Clip, a: &Face) -> Result<(), String> {
    let whole = c.length() as f64;
    if a.start > whole { return Err(format!("it starts at {} s and the clip is {whole:.2} s long", a.start)) }
    let span = [a.start, a.end.unwrap_or(f64::MAX)];
    if c.morphs.is_empty() && !f.morphs.is_empty() { c.morphs = vec![vec![0.; f.morphs.len()]; c.frames.len()] }
    match a.how {
        How::Express => if !feel(f, c, &a.text, a.much as f32, span, a.fade.max(0.02), a.seed) { return Err(none(f, &a.text)) },
        How::Blink => {
            if shapes(f, "blink").is_empty() { return Err(none(f, "a blink")) }
            blinks(f, c, a.start, span[1].min(whole), a.much, a.seed);
        }
        How::Eyes => aim(f, c, a.at.as_ref(), span, a.fade.max(0.02), a.much as f32, a.seed)?,
        How::Say => {
            let mut said = Vec::new();
            if a.sounds.is_empty() {
                let all = spell(&a.text);
                let long: f32 = all.iter().map(|s| s.1).sum();
                let k = a.end.map_or(1., |e| ((e - a.start) as f32 / long.max(0.01)).max(0.05));
                let mut t = a.start + 0.05;
                for (m, d, hard) in all { said.push((t, t + (d * k) as f64, m, hard)); t += (d * k) as f64 }
            } else {
                for (i, (t, s)) in a.sounds.iter().enumerate() {
                    let m = sound(s).and_then(mouth).ok_or_else(|| format!("say() has no mouth for the sound {s:?}: use the ARPAbet (\"AA\", \"M\", \"SH\") or {}", MOUTHS.map(|m| m.0).join(", ")))?;
                    let end = a.sounds.get(i + 1).map_or(t + MOUTHS[m].2 as f64, |n| n.0.min(t + 0.4));
                    said.push((a.start + t, a.start + end, m, 1.));
                }
            }
            let end = said.last().map_or(a.start, |s| s.1);
            if end > whole + 0.3 && !c.looped { c.notes.push(format!("say() goes on until {end:.1} s and the clip ends at {whole:.1} s: end= says it quicker, or give the clip {:.1} s", end + 0.3)) }
            speak(f, c, &said, a.much as f32)?;
            nods(f, c, &said);
            c.did.push(json!({"say": {"from": (a.start * 100.).round() / 100., "to": (end * 100.).round() / 100.}}));
        }
    }
    Ok(())
}

/// The head and the brows go along with what is said harder.
fn nods(f: &Figure, c: &mut Clip, said: &[(f64, f64, usize, f32)]) {
    let Some(head) = f.joints.iter().position(|j| plain(&j.name) == "head") else { return };
    let rest = globals(&f.joints, &f.rest());
    let brows = shapes(f, "brow_up");
    let mut beats: Vec<(f64, f32)> = Vec::new();
    for s in said.iter().filter(|s| s.3 > 1.) { if beats.last().is_none_or(|b| s.0 - b.0 > 0.45) { beats.push((s.0, s.3 - 0.85)) } }
    for (i, p) in c.frames.iter_mut().enumerate() {
        let t = i as f64 / c.fps as f64;
        let v: f32 = beats.iter().map(|(at, k)| { let x = ((t - at) / 0.16) as f32; k * (-x * x).exp() }).sum();
        if v < 1e-3 { continue }
        super::act::give(&rest, p, head, axis([1., 0., 0.], (6. * v.min(1.)).to_radians()));
        if let Some(m) = c.morphs.get_mut(i) { brows.iter().for_each(|b| m[*b] = m[*b].max((v * 0.5).min(0.5))) }
    }
}

/// What a performance does to a face that can: it blinks, its eyes lead, and it feels what is done to it.
pub fn lives(f: &Figure, c: &mut Clip, plays: &[Play], did: &[serde_json::Value], begin: f64) {
    let whole = c.length() as f64;
    if !f.morphs.is_empty() {
        if c.morphs.is_empty() { c.morphs = vec![vec![0.; f.morphs.len()]; c.frames.len()] }
        for (p, d) in plays.iter().zip(did) {
            let (a, z) = (begin + d["from"].as_f64().unwrap_or(0.), begin + d["to"].as_f64().unwrap_or(whole));
            let hit = c.events.iter().map(|e| e.t as f64).filter(|t| (a..z).contains(t)).fold(f64::MAX, f64::min);
            let (name, much, from, to, fade) = match (p.what, p.kind.as_str()) {
                (What::Hit, _) => ("pain", 0.7 * p.power as f32, a.max(0.02), a + 0.35 + 0.25 * p.power, 0.07),
                (What::Strike, _) if hit < z => ("effort", 0.5 + 0.35 * p.power as f32, (hit - 0.22).max(a).max(0.02), hit + 0.18, 0.12),
                (What::Block, _) => ("effort", 0.6, a + 0.05, z - 0.2, 0.12),
                (What::Fall, _) => ("pain", 0.8, a + 0.03, a + 0.9, 0.1),
                (What::Gesture, "laugh" | "cheer") => ("joy", 1., a + 0.05, z - 0.25, 0.2),
                (What::Gesture, "wave" | "clap") => ("smile", 0.9, a + 0.05, z - 0.2, 0.25),
                (What::Gesture, "taunt") => ("smirk", 0.9, a + 0.1, z - 0.2, 0.2),
                (What::Gesture, "push" | "pull" | "throw") => ("effort", 0.8, a + 0.15, z - 0.3, 0.2),
                (What::Gesture, "think") => ("doubt", 0.9, a + 0.2, z - 0.3, 0.25),
                _ => continue,
            };
            if to > from { feel(f, c, name, much.min(1.), [from, to], fade, p.seed); }
            if p.what == What::Fall {
                // The eyes close, and stay so.
                let lids = shapes(f, "blink");
                for i in 0..c.frames.len() { let v = quick(((i as f64 / c.fps as f64 - a - 0.75) / 0.5) as f32) * 0.92; if v > 0. { lids.iter().for_each(|l| raise(c, i, *l, v)) } }
            }
        }
        if !shapes(f, "blink").is_empty() && !plays.iter().any(|p| p.what == What::Fall) && whole - begin > 0.9 { blinks(f, c, begin, whole, 1., plays[0].seed); }
    }
    if !eyes(f).is_empty() && !plays.iter().any(|p| p.what == What::Fall) { let _ = aim(f, c, None, [begin, f64::MAX], 0.1, 1., plays[0].seed); }
}

/// Two eye bones found in what a figure's eyes are made of, each at the middle of its ball, and the eyes hung on them.
pub fn add_eyes(f: &mut Figure, mat: &str) -> Result<(), String> {
    if !eyes(f).is_empty() { return Ok(()) }
    let head = f.joints.iter().position(|j| plain(&j.name) == "head").ok_or("eyes() needs a head bone")?;
    let slot = f.mats.iter().position(|m| m == mat).ok_or_else(|| format!("eyes(): nothing is made of {mat}; say what they are of with mat=: {}", f.mats.join(", ")))? as u32;
    let g = globals(&f.joints, &f.rest());
    let mats = f.mesh.u32s("mat").map(<[u32]>::to_vec).unwrap_or_default();
    let mut verts: Vec<u32> = (0..f.mesh.faces()).filter(|t| mats.get(*t) == Some(&slot)).flat_map(|t| f.mesh.face_verts(t).to_vec()).collect();
    verts.sort_unstable();
    verts.dedup();
    let mut skin = f.skin.clone();
    for (side, name) in ["eye_l", "eye_r"].iter().enumerate() {
        let own: Vec<u32> = verts.iter().copied().filter(|v| (f.mesh.positions[*v as usize][0] > g[head].t[0]) == (side == 0)).collect();
        let at: Vec<V3> = own.iter().map(|v| f.mesh.positions[*v as usize]).collect();
        let t = ball(&at).ok_or("eyes(): there is no ball on each side of the head")?;
        let joint = f.joints.len();
        f.joints.push(Joint { name: (*name).into(), parent: Some(head), rest: Trs::at(t).from(&g[head]) });
        for v in own { skin[v as usize] = std::array::from_fn(|k| if k == 0 { (joint as u16, 1.) } else { (0, 0.) }) }
    }
    f.skin = skin;
    Ok(())
}

/// The middle of the ball that points lie on, by least squares.
fn ball(p: &[V3]) -> Option<V3> {
    if p.len() < 6 { return None }
    let mid = mul(p.iter().fold([0f32; 3], |a, b| add(a, *b)), 1. / p.len() as f32);
    let (mut a, mut b) = ([[0f64; 4]; 4], [0f64; 4]);
    for q in p {
        let q = sub(*q, mid).map(|x| x as f64 * 100.);
        let row = [2. * q[0], 2. * q[1], 2. * q[2], 1.];
        let r = q[0] * q[0] + q[1] * q[1] + q[2] * q[2];
        for i in 0..4 { b[i] += row[i] * r; for j in 0..4 { a[i][j] += row[i] * row[j] } }
    }
    for i in 0..4 {
        let k = (i..4).max_by(|x, y| a[*x][i].abs().total_cmp(&a[*y][i].abs()))?;
        if a[k][i].abs() < 1e-9 { return Some(mid) }
        a.swap(i, k);
        b.swap(i, k);
        for r in 0..4 { if r != i { let m = a[r][i] / a[i][i]; for c in 0..4 { a[r][c] -= m * a[i][c] } b[r] -= m * b[i]; } }
    }
    let c: V3 = std::array::from_fn(|i| (b[i] / a[i][i] / 100.) as f32);
    let far = p.iter().map(|q| len(sub(*q, mid))).fold(0f32, f32::max);
    // What is nearly flat has a middle far off: then its own will do.
    Some(if len(c) < 1.5 * far { add(mid, c) } else { mid })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_text_is_said_in_the_time_it_takes_and_its_lips_meet() {
        let m = |t: &str| spell(t).iter().map(|s| MOUTHS[s.0].0).collect::<Vec<_>>();
        assert_eq!(m("mama"), ["mbp", "aa", "mbp", "aa"]);
        assert_eq!(m("shoe"), ["sh", "oh"]);
        assert!((1.2..3.2).contains(&seconds("Hold the gate, they are coming!")), "{}", seconds("Hold the gate, they are coming!"));
        assert_eq!((sound("AA1"), sound("m"), sound("??")), (Some("aa"), Some("mbp"), None));
        assert!(spell("").is_empty() && spell("... !?").iter().all(|s| MOUTHS[s.0].0 == "rest"));
    }

    #[test]
    fn a_ball_is_found_from_its_front() {
        let p: Vec<V3> = (0..60).map(|i| { let (a, b) = (0.2 + 0.02 * i as f32, i as f32 * 0.7); [0.03 + 0.012 * a.sin() * b.cos(), -0.1 - 0.012 * a.cos(), 1.6 + 0.012 * a.sin() * b.sin()] }).collect();
        assert!(len(sub(ball(&p).unwrap(), [0.03, -0.1, 1.6])) < 1e-4);
    }
}

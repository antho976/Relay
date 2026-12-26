//! Movement taken from people: the walks, runs and stands of the 100STYLE recordings and the sword fighting of Touché, as
//! `assets/motion/make.py` packs them (CC BY 4.0, see `assets/motion/LICENSE`): one even cycle of each, said in angles and in lengths
//! of the leg, so it fits any body. A walk is laid by the laws of `stride.rs`, which know every speed, load, hill and heel; what a
//! person does otherwise than those say at the speed it was recorded at is added to them here.

use std::sync::OnceLock;

/// What a cycle has at each moment: hips left, back, up; pelvis, chest, head; each shoulder; each arm by its joints and its wrist;
/// each leg's thigh, knee, foot and toes.
pub const WIDE: usize = 38;
/// Moments of a cycle.
pub const N: usize = 32;

pub const HIPS: usize = 0;
pub const PELVIS: usize = 3;
pub const CHEST: usize = 6;
pub const HEAD: usize = 9;
pub const SHOULDER: usize = 12;
pub const ARM: usize = 16;
pub const LEG: usize = 30;

/// Who is to be named wherever a game has any of it.
pub const CREDIT: [&str; 2] = [
    "100STYLE (Ian Mason, Sebastian Starke, Taku Komura: Real-Time Style Modelling of Human Locomotion via Feature-Wise Transformations and Local Motion Phases, 2022), https://doi.org/10.5281/zenodo.8127870, CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/), changed",
    "Touché sword fighting recordings (Javier Dehesa, Andrew Vidler, Christof Lutteroth, Julian Padget: Touché: Data-Driven Interactive Sword Fighting in Virtual Reality, CHI 2020), https://researchdata.bath.ac.uk/754, CC BY 4.0 (https://creativecommons.org/licenses/by/4.0/), changed",
];

/// A cycle without what goes quicker than a body does: all of its first three waves and less and less of the next four.
pub fn smooth(at: &[[f32; WIDE]]) -> Vec<[f32; WIDE]> {
    let n = at.len();
    let wave = |k: usize, i: usize| (std::f32::consts::TAU * ((k * i) % n) as f32 / n as f32).sin_cos();
    let mut o = vec![[0.; WIDE]; n];
    for (k, much) in [1., 1., 1., 1., 0.85, 0.6, 0.3, 0.1].into_iter().enumerate() {
        let (mut s, mut c) = ([0f32; WIDE], [0f32; WIDE]);
        for (i, r) in at.iter().enumerate() { let (y, x) = wave(k, i); for j in 0..WIDE { s[j] += r[j] * y; c[j] += r[j] * x } }
        let by = much * if k == 0 { 1. } else { 2. } / n as f32;
        for (i, r) in o.iter_mut().enumerate() { let (y, x) = wave(k, i); for j in 0..WIDE { r[j] += by * (s[j] * y + c[j] * x) } }
    }
    o
}

/// One even cycle of a walk or a run: the left foot lands at 0, the right one half way.
#[derive(Clone)]
pub struct Cycle {
    pub style: String,
    /// "walk", "run", "back", or "stand"; "walk+" and "run+" are in a hurry.
    pub kind: String,
    /// How fast it was gone, as [`super::stride::pace`] has it, and how far, in legs.
    pub pace: f32,
    pub long: f32,
    /// The share of it a foot stands; how far apart the feet are put down, in legs; how far they are turned out; how much lower than
    /// standing its hips are, in legs.
    pub stand: f32,
    pub apart: f32,
    pub toes: f32,
    pub low: f32,
    seconds: f32,
    at: Vec<[f32; WIDE]>,
}

/// How a cycle told by its moments is `u` of the way through: with no corner at any of them.
pub fn between(at: &[[f32; WIDE]], u: f64) -> [f32; WIDE] {
    let n = at.len();
    let t = u.rem_euclid(1.) * n as f64;
    let (i, x) = (t as usize % n, t.fract() as f32);
    let p = [n - 1, 0, 1, 2].map(|k| &at[(i + k) % n]);
    let (x2, x3) = (x * x, x * x * x);
    std::array::from_fn(|k| 0.5 * (2. * p[1][k] + (p[2][k] - p[0][k]) * x + (2. * p[0][k] - 5. * p[1][k] + 4. * p[2][k] - p[3][k]) * x2 + (3. * (p[1][k] - p[2][k]) + p[3][k] - p[0][k]) * x3))
}

impl Cycle {
    pub fn get(&self, u: f64) -> [f32; WIDE] { between(&self.at, u) }

    pub fn seconds(&self) -> f32 { self.seconds }
}

static FILE: &[u8] = include_bytes!("../../assets/motion/motion.bin");

/// Everything in the file; nothing of it when it cannot be read, and then all goes by the laws alone.
fn all() -> &'static Vec<Cycle> {
    static ALL: OnceLock<Vec<Cycle>> = OnceLock::new();
    ALL.get_or_init(|| read(FILE).unwrap_or_default())
}

fn read(b: &[u8]) -> Option<Vec<Cycle>> {
    let mut b = b.strip_prefix(b"RAMOTION")?;
    let mut take = |n: usize| -> Option<&[u8]> { let (a, z) = b.split_at_checked(n)?; b = z; Some(a) };
    let whole = |b: &[u8]| u32::from_le_bytes([b[0], b[1], b[2], b[3]]) as usize;
    let many = whole(take(4)?);
    let mut out = Vec::with_capacity(many);
    for _ in 0..many {
        let mut name = || -> Option<String> { Some(String::from_utf8_lossy(take(16)?).trim_end_matches('\0').into()) };
        let (style, kind) = (name()?, name()?);
        let n = whole(take(4)?);
        let mut num = |n: usize| -> Option<Vec<f32>> { Some(take(4 * n)?.as_chunks::<4>().0.iter().map(|b| f32::from_le_bytes(*b)).collect()) };
        let (m, step) = (num(7)?, num(WIDE)?);
        let at: Vec<[f32; WIDE]> = take(2 * n * WIDE)?.as_chunks::<{ 2 * WIDE }>().0.iter().map(|r| std::array::from_fn(|k| i16::from_le_bytes([r[2 * k], r[2 * k + 1]]) as f32 * step[k])).collect();
        out.push(Cycle { style, kind, pace: m[0], long: m[1], stand: m[2], apart: m[3], toes: m[4], low: m[5], seconds: m[6], at });
    }
    Some(out)
}

/// The cycle of a style that is gone so; none for one nobody was recorded in.
pub fn of(style: &str, kind: &str) -> Option<&'static Cycle> { all().iter().find(|c| c.style == style && c.kind == kind) }

fn quick(x: f32) -> f32 { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) }

/// What a body that stands never stops doing: some seconds of a recorded stand, from another place each time, that meet themselves at the
/// end and are nothing at the start.
pub struct Sway { c: Option<&'static Cycle>, from: f64, long: f64, slow: f64, zero: [f32; WIDE] }

impl Sway {
    /// `long` seconds of it from `from` (0 to 1) of the way through the recording, `slow` times slower than a man.
    pub fn new(style: &str, from: f32, long: f64, slow: f64) -> Sway {
        let mut s = Sway { c: of(style, "stand").or_else(|| of("", "stand")), from: from as f64, long, slow, zero: [0.; WIDE] };
        s.zero = s.raw(0.);
        s
    }

    fn raw(&self, t: f64) -> [f32; WIDE] {
        let Some(c) = self.c else { return [0.; WIDE] };
        let at = |t: f64| c.get(self.from + t / self.slow / c.seconds as f64);
        let fade = (0.3 * self.long).min(1.5 * self.slow);
        let x = at(t);
        if t >= fade { return x }
        let (y, u) = (at(t + self.long), quick((t / fade) as f32));
        std::array::from_fn(|k| y[k] + (x[k] - y[k]) * u)
    }

    /// How far each is from where it was at the start, `t` seconds into it.
    pub fn at(&self, t: f64) -> [f32; WIDE] { let x = self.raw(if t >= self.long { 0. } else { t }); std::array::from_fn(|k| (x[k] - self.zero[k]).clamp(-7., 7.)) }
}

/// The cycle that goes for a pace: where the plain one was recorded at two, the one between them.
pub fn at_pace(style: &str, kind: &str, pace: f64) -> Option<Cycle> {
    let a = of(style, kind)?;
    let Some(b) = of(style, &format!("{kind}+")) else { return Some(a.clone()) };
    let u = ((pace as f32 - a.pace) / (b.pace - a.pace)).clamp(0., 1.);
    let mix = |a: f32, b: f32| a + (b - a) * u;
    let at = a.at.iter().zip(&b.at).map(|(p, q)| std::array::from_fn(|k| p[k] + ((q[k] - p[k] + 540.).rem_euclid(360.) - 180.) * u)).collect();
    Some(Cycle { style: a.style.clone(), kind: a.kind.clone(), pace: mix(a.pace, b.pace), long: mix(a.long, b.long), stand: mix(a.stand, b.stand), apart: mix(a.apart, b.apart), toes: mix(a.toes, b.toes), low: mix(a.low, b.low), seconds: mix(a.seconds, b.seconds), at })
}

/// Says in a clip whose recordings it goes by, for whoever ships it: 0 for walks, runs and stands, 1 for the sword.
pub fn owe(c: &mut super::Clip, which: usize) {
    let v = serde_json::json!({"recorded": CREDIT[which]});
    if !c.did.contains(&v) { c.did.push(v) }
}

/// Whom a figure's clips are owed to, for its file and its export to say.
pub fn owed(f: &super::Figure) -> Vec<&'static str> {
    CREDIT.into_iter().filter(|w| f.clips.iter().flat_map(|c| &c.did).any(|d| d["recorded"] == *w)).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_cycle_is_whole_and_meets_itself() {
        assert!(all().len() > 20, "{} cycles", all().len());
        for c in all().iter().filter(|c| c.kind != "stand") {
            let what = format!("{} {}", c.style, c.kind);
            assert_eq!(c.at.len(), N, "{what}");
            assert!((0.05..2.5).contains(&c.pace) && (0.2..0.8).contains(&c.stand), "{what}: {} {}", c.pace, c.stand);
            // No jump anywhere, the last moment to the first among them: 1.3 s in 32 steps.
            for i in 0..N { let (a, b) = (c.get(i as f64 / N as f64), c.get((i + 1) as f64 / N as f64)); for k in PELVIS..WIDE { assert!((a[k] - b[k]).abs() < 45., "{what}: {k} goes {} to {} at {i}", a[k], b[k]) } }
        }
        for k in ["walk", "run", "back", "stand"] { assert!(of("", k).is_some(), "no plain {k}") }
    }
}

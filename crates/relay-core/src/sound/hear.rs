//! What a sound is, told without ears (`sound.check`; docs/SOUND.md): measured on its samples, no
//! model and no program. Everything is judged against what the sound was meant to be
//! ([`Want`]): wind hums as a moan does, and only one of them is wrong for it.
//!
//! - **Hum**: 64 ms frames at 16 kHz, every 16 ms; the autocorrelation's peak at a pitch of 75 to
//!   1000 Hz, normalised by the window's own. A voiced sound repeats itself (over 0.5), air does
//!   not. The peak must stand out of a dip before it: rumble falls slowly from lag 0 and would
//!   otherwise read as a pitch at the edge of the search.
//! - **Hits**: the level in 10 ms windows, every 5 ms. A hit is louder within 20 ms by [`RISE`] dB
//!   than anything of the 130 ms before that, whole or above 2 kHz (a strike over a ringing tail).
//!   A rustle's ups and downs and a swell are not: neither leaves its recent past behind so fast.
//! - **Parts**: stretches of sound with quiet between them, for what has no attack (two breaths).
//! - **Loudness and peak** are the videos' own BS.1770 (`video::audio::measure`).

use crate::video::beats::fft;
use crate::video::media::Pcm;
use std::f64::consts::PI;

/// The rate a sound is decoded at to be heard.
pub const RATE: u32 = 48_000;
/// The rate its pitch is looked for at.
const SLOW: usize = 16_000;
const FRAME: usize = 1024;
const HOP: usize = 256;
/// How much louder than its recent past a hit is, dB.
const RISE: f64 = 9.0;
/// How much of itself a pitch still is after two periods.
const HOLDS: f64 = 0.38;
/// The level's step, seconds.
const STEP: f64 = 0.005;
/// Quieter than this under its loudest, a moment is not judged for pitch, dB.
const JUDGED: f64 = 20.0;

/// How much of a sound repeats itself as a voice does.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Hum {
    /// Of its loud moments, 0 to 1.
    pub share: f64,
    /// The pitch in the middle of them, Hz.
    pub hz: f64,
    /// How far the pitch wanders: half of the moments lie within this much of `hz`, 0 to 1.
    pub spread: f64,
}

/// One clear frequency: a beep, a sine, a whistle.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Tone {
    /// Of its loud moments, those with one frequency that holds most of what is heard.
    pub share: f64,
    pub hz: f64,
    pub spread: f64,
}

/// Where the end meets the start, played round.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Seam {
    /// The level's step across it, dB, and the usual step between two moments of the sound.
    pub step_db: f64,
    pub usual_db: f64,
    /// How far the sound's colour changes across it, dB on average over its bands, and usually.
    pub colour_db: f64,
    pub usual_colour_db: f64,
    /// The jump from the last sample to the first, of full scale, and the largest usual one.
    pub jump: f64,
    pub usual_jump: f64,
}

/// What was measured.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Heard {
    pub seconds: f64,
    pub channels: usize,
    /// Nothing in it, or next to nothing.
    pub silent: bool,
    /// Its loudest 10 ms, dBFS.
    pub loudest_db: f64,
    /// Runs of samples stuck at the top.
    pub clipped: usize,
    /// Quiet before it begins and after it has ended, seconds.
    pub lead_s: f64,
    pub tail_s: f64,
    /// Its last 15 ms and its first 5 ms, dB under its loudest.
    pub end_db: f64,
    pub start_db: f64,
    /// Its quietest tenth, dBFS.
    pub floor_db: f64,
    pub hum: Hum,
    pub tone: Tone,
    /// Where each hit falls, seconds, and how loud under the loudest, dB.
    pub hits: Vec<(f64, f64)>,
    /// Where each part starts and ends, seconds.
    pub parts: Vec<(f64, f64)>,
    /// Of a stereo sound: how much is lost when it is mixed to one channel, dB, and whether the
    /// two channels are one and the same.
    pub mono_loss_db: Option<f64>,
    pub twin: bool,
    pub seam: Seam,
}

fn db(power: f64) -> f64 {
    if power <= 1e-20 { -200.0 } else { 10.0 * power.log10() }
}

fn median(mut v: Vec<f64>) -> f64 {
    if v.is_empty() {
        return 0.0;
    }
    v.sort_by(f64::total_cmp);
    v[v.len() / 2]
}

/// The sine and cosine tables, and the raised-cosine window, of an `n`-point transform.
struct Lens {
    cos: Vec<f64>,
    sin: Vec<f64>,
}

impl Lens {
    fn new(n: usize) -> Lens {
        let turn = |k: usize| 2.0 * PI * k as f64 / n as f64;
        Lens { cos: (0..n).map(|k| turn(k).cos()).collect(), sin: (0..n).map(|k| turn(k).sin()).collect() }
    }
}

fn hann(n: usize) -> Vec<f64> {
    (0..n).map(|k| 0.5 - 0.5 * (2.0 * PI * k as f64 / n as f64).cos()).collect()
}

/// The sound in one channel; the louder channel where the two cancel each other out.
fn mono(pcm: &Pcm) -> Vec<f64> {
    let ch = pcm.channels.max(1);
    let mixed: Vec<f64> = pcm.samples.chunks_exact(ch).map(|f| f.iter().map(|s| *s as f64).sum::<f64>() / ch as f64).collect();
    if ch < 2 {
        return mixed;
    }
    let power = |c: usize| pcm.samples.iter().skip(c).step_by(ch).map(|s| (*s as f64).powi(2)).sum::<f64>();
    let loudest = (0..ch).max_by(|a, b| power(*a).total_cmp(&power(*b))).unwrap_or(0);
    if mixed.iter().map(|s| s * s).sum::<f64>() < power(loudest) * 0.1 {
        return pcm.samples.iter().skip(loudest).step_by(ch).map(|s| *s as f64).collect();
    }
    mixed
}

/// `x` at 48 kHz as 16 kHz, what lies above 7 kHz taken out first.
fn slower(x: &[f64]) -> Vec<f64> {
    const HALF: isize = 48;
    let cut = 7000.0 / RATE as f64;
    let taps: Vec<f64> = (-HALF..=HALF).map(|k| {
        let sinc = if k == 0 { 2.0 * cut } else { (2.0 * PI * cut * k as f64).sin() / (PI * k as f64) };
        sinc * (0.54 + 0.46 * (PI * k as f64 / HALF as f64).cos())
    }).collect();
    (0..x.len() / 3).map(|i| {
        let centre = (i * 3) as isize;
        taps.iter().enumerate().map(|(k, tap)| {
            let at = centre + k as isize - HALF;
            if at >= 0 && (at as usize) < x.len() { x[at as usize] * tap } else { 0.0 }
        }).sum()
    }).collect()
}

/// The power in windows of `width` seconds, one every [`STEP`], in dB; window `i` ends at
/// `i * STEP + width`. A sound shorter than a window is one window.
fn levels(x: &[f64], width: f64) -> Vec<f64> {
    let (step, wide) = ((STEP * RATE as f64) as usize, (width * RATE as f64) as usize);
    let mut sums = Vec::with_capacity(x.len() + 1);
    let mut total = 0.0;
    sums.push(0.0);
    for s in x {
        total += s * s;
        sums.push(total);
    }
    let last = x.len().saturating_sub(wide) / step;
    (0..=last).map(|i| {
        let (a, b) = (i * step, (i * step + wide).min(x.len()));
        db((sums[b] - sums[a]).max(0.0) / (b - a).max(1) as f64)
    }).collect()
}

/// `x` without what lies under `hz` (two one-pole sections).
fn above(x: &[f64], hz: f64) -> Vec<f64> {
    let k = (-2.0 * PI * hz / RATE as f64).exp();
    let mut out = x.to_vec();
    for _ in 0..2 {
        let (mut was_in, mut was_out) = (0.0, 0.0);
        for s in &mut out {
            let y = k * (was_out + *s - was_in);
            was_in = *s;
            was_out = y;
            *s = y;
        }
    }
    out
}

/// Where the level in `l` leaves its recent past behind, as (step, level): the 130 ms that ended
/// 20 ms before are all `rise` dB quieter, and it is not `under` dB below `top`. Out of silence a
/// sound that swells climbs as fast as a hit, in dB, so what is 28 dB down counts as no quieter.
fn rises(l: &[f64], top: f64, rise: f64, under: f64) -> Vec<(usize, f64)> {
    let (near, far) = ((0.020 / STEP) as usize, (0.150 / STEP) as usize);
    let mut out: Vec<(usize, f64)> = Vec::new();
    let mut inside = false;
    for t in 0..l.len() {
        // Before the sound there is silence: one that starts loud starts with a hit.
        let (before, under) = if t < near { (-200.0, 12.0) } else { (l[t.saturating_sub(far)..=t - near].iter().copied().fold(-200.0, f64::max), under) };
        let is = l[t] >= top - under && l[t] >= before.max(top - 28.0) + rise;
        if is && !inside {
            let loud = l[t..(t + (0.060 / STEP) as usize).min(l.len())].iter().copied().fold(-200.0, f64::max);
            out.push((t, loud));
        }
        inside = is;
    }
    out
}

fn hits(x: &[f64]) -> Vec<(f64, f64)> {
    let whole = levels(x, 0.010);
    let top = whole.iter().copied().fold(-200.0, f64::max);
    let high = levels(&above(x, 2000.0), 0.010);
    let high_top = high.iter().copied().fold(-200.0, f64::max);
    let mut found = rises(&whole, top, RISE, 24.0);
    // Above 2 kHz, where a strike over a ringing or rumbling body still shows: a clearer rise is
    // asked for, and highs that are part of what is heard at all.
    if high_top > top - 40.0 {
        found.extend(rises(&high, high_top, RISE + 5.0, 14.0).into_iter().map(|(t, l)| (t, whole[t].max(l))));
    }
    found.sort_by_key(|(t, _)| *t);
    let mut out: Vec<(usize, f64)> = Vec::new();
    for (t, l) in found {
        match out.last_mut() {
            // One strike's own body: a click, then what it set ringing.
            Some((at, loud)) if (t - *at) as f64 * STEP < 0.080 => *loud = loud.max(l),
            _ => out.push((t, l)),
        }
    }
    // Window `t` first sees a hit at its own end.
    out.into_iter().map(|(t, l)| (((t as f64 * STEP + 0.005) * 1000.0).round() / 1000.0, l - top)).collect()
}

fn parts(x: &[f64]) -> Vec<(f64, f64)> {
    let l = levels(x, 0.040);
    let top = l.iter().copied().fold(-200.0, f64::max);
    let mut out: Vec<(usize, usize, f64)> = Vec::new();
    for (t, v) in l.iter().enumerate().filter(|(_, v)| **v >= top - 24.0) {
        match out.last_mut() {
            Some((_, end, loud)) if ((t - *end) as f64) * STEP < 0.120 => {
                *end = t;
                *loud = loud.max(*v);
            }
            _ => out.push((t, t, *v)),
        }
    }
    let r = |s: f64| (s * 1000.0).round() / 1000.0;
    out.into_iter().filter(|(a, b, loud)| *loud >= top - 15.0 && (b - a) as f64 * STEP >= 0.030)
        .map(|(a, b, _)| (r(a as f64 * STEP + 0.02), r(b as f64 * STEP + 0.02))).collect()
}

/// The pitch of each loud frame, `None` where there is none, and its one clear frequency.
fn pitches(slow: &[f64]) -> (Hum, Tone) {
    let n = FRAME * 2;
    let lens = Lens::new(n);
    let window = hann(FRAME);
    // What the window does to a repeating sound, taken out of the answer.
    let own: Vec<f64> = {
        let (mut re, mut im) = (vec![0.0; n], vec![0.0; n]);
        re[..FRAME].copy_from_slice(&window);
        fft(&mut re, &mut im, &lens.cos, &lens.sin);
        let mut power: Vec<f64> = re.iter().zip(&im).map(|(a, b)| a * a + b * b).collect();
        let mut im = vec![0.0; n];
        fft(&mut power, &mut im, &lens.cos, &lens.sin);
        power.iter().map(|v| v / power[0].max(1e-20)).collect()
    };
    let bin = SLOW as f64 / n as f64;
    let (low, high) = ((70.0 / bin).ceil() as usize, (6000.0 / bin) as usize);
    let (short, long) = (SLOW / 1000, SLOW / 75);
    let frames = slow.len().div_ceil(HOP).max(1);
    let mut seen: Vec<(f64, Option<f64>, Option<f64>)> = Vec::with_capacity(frames);
    let (mut re, mut im) = (vec![0.0; n], vec![0.0; n]);
    for f in 0..frames {
        for k in 0..n {
            re[k] = if k < FRAME { slow.get(f * HOP + k).copied().unwrap_or(0.0) * window[k] } else { 0.0 };
            im[k] = 0.0;
        }
        fft(&mut re, &mut im, &lens.cos, &lens.sin);
        let mut power: Vec<f64> = re.iter().zip(&im).map(|(a, b)| a * a + b * b).collect();
        let at = |b: usize| b.min(n - b);
        for (b, p) in power.iter_mut().enumerate() {
            if at(b) < low || at(b) > high {
                *p = 0.0;
            }
        }
        let whole: f64 = power[..n / 2].iter().sum();
        // One frequency: what lies within three bins (24 Hz) of the strongest.
        let strongest = (low..=high).max_by(|a, b| power[*a].total_cmp(&power[*b])).unwrap_or(low);
        let near: f64 = power[strongest.saturating_sub(3)..=(strongest + 3).min(n / 2 - 1)].iter().sum();
        let tone = (whole > 0.0 && near > 0.6 * whole).then(|| {
            let weighted: f64 = (strongest.saturating_sub(3)..=(strongest + 3).min(n / 2 - 1)).map(|b| b as f64 * power[b]).sum();
            weighted / near * bin
        });
        let mut im = vec![0.0; n];
        fft(&mut power, &mut im, &lens.cos, &lens.sin);
        let zero = power[0].max(1e-20);
        let ac = |lag: usize| power[lag] / zero / (own[lag] + 1e-6);
        // The best peak, then the shortest lag nearly as good: a sound repeats at twice its period too.
        let mut peaks: Vec<(usize, f64)> = Vec::new();
        let mut dip = f64::MAX;
        for lag in 2..=long {
            let v = ac(lag);
            dip = dip.min(v);
            if lag >= short && v > 0.5 && v > ac(lag - 1) && v >= ac(lag + 1) && v - dip > 0.25 {
                peaks.push((lag, v));
            }
        }
        let best = peaks.iter().map(|(_, v)| *v).fold(0.0, f64::max);
        // And again at twice its period: a narrow band of low noise repeats once and is lost.
        let holds = |lag: usize| (2 * lag - lag / 8..=2 * lag + lag / 8).map(ac).fold(0.0, f64::max) > HOLDS;
        let pitch = peaks.iter().find(|(_, v)| *v >= best * 0.9).filter(|(lag, _)| holds(*lag)).map(|(lag, _)| SLOW as f64 / *lag as f64);
        seen.push((db(whole), pitch, tone));
    }
    let top = seen.iter().map(|(l, ..)| *l).fold(-200.0, f64::max);
    seen.retain(|(l, ..)| *l >= top - JUDGED);
    let sum = |of: Vec<f64>| {
        let hz = median(of.clone());
        let spread = median(of.iter().map(|v| (v / hz.max(1.0) - 1.0).abs()).collect());
        (of.len() as f64 / seen.len().max(1) as f64, hz, spread)
    };
    let (share, hz, spread) = sum(seen.iter().filter_map(|(_, p, _)| *p).collect());
    let (tone_share, tone_hz, tone_spread) = sum(seen.iter().filter_map(|(.., t)| *t).collect());
    (Hum { share, hz, spread }, Tone { share: tone_share, hz: tone_hz, spread: tone_spread })
}

/// The power in 18 bands from 60 Hz to 16 kHz of `x` from `from`, 4096 samples, in dB.
fn colour(x: &[f64], from: usize, lens: &Lens, window: &[f64]) -> Vec<f64> {
    let n = window.len();
    let mut re: Vec<f64> = (0..n).map(|k| x.get(from + k).copied().unwrap_or(0.0) * window[k]).collect();
    let mut im = vec![0.0; n];
    fft(&mut re, &mut im, &lens.cos, &lens.sin);
    let edge = |b: usize| ((60.0 * (16_000.0f64 / 60.0).powf(b as f64 / 18.0)) / (RATE as f64 / n as f64)) as usize;
    (0..18).map(|b| {
        let (lo, hi) = (edge(b), edge(b + 1).max(edge(b) + 1));
        db((lo..hi).map(|k| re[k] * re[k] + im[k] * im[k]).sum::<f64>() / (n * n) as f64).max(-90.0)
    }).collect()
}

fn seam(x: &[f64]) -> Seam {
    const N: usize = 4096;
    const SPAN: usize = 4 * N;
    if x.len() < SPAN * 3 {
        return Seam::default();
    }
    let (lens, window) = (Lens::new(N), hann(N));
    // A third of a second at a time, four looks averaged: what the sound is there, not one moment.
    let look = |from: usize| -> Vec<f64> {
        let all: Vec<Vec<f64>> = (0..4).map(|k| colour(x, from + k * N, &lens, &window)).collect();
        (0..18).map(|b| all.iter().map(|c| c[b]).sum::<f64>() / 4.0).collect()
    };
    let level = |from: usize| db(x[from..from + SPAN].iter().map(|s| s * s).sum::<f64>() / SPAN as f64);
    let apart = |a: &[f64], b: &[f64]| a.iter().zip(b).map(|(a, b)| (a - b).abs()).sum::<f64>() / a.len() as f64;
    let last = x.len() - SPAN;
    let count = (x.len() / SPAN).min(40);
    let spots: Vec<usize> = (0..count).map(|i| i * last / count.max(2).saturating_sub(1)).map(|s| s.min(last)).collect();
    let usual: Vec<f64> = spots.iter().filter(|s| **s + 2 * SPAN <= x.len()).map(|s| (level(s + SPAN) - level(*s)).abs()).collect();
    let usual_colour: Vec<f64> = spots.iter().filter(|s| **s + 2 * SPAN <= x.len()).map(|s| apart(&look(*s), &look(s + SPAN))).collect();
    let steps: Vec<f64> = x[..SPAN].windows(2).chain(x[last..].windows(2)).map(|w| (w[1] - w[0]).abs()).collect();
    Seam {
        step_db: (level(0) - level(last)).abs(),
        usual_db: median(usual),
        colour_db: apart(&look(last), &look(0)),
        usual_colour_db: median(usual_colour),
        jump: (x[0] - x[x.len() - 1]).abs(),
        usual_jump: steps.into_iter().fold(0.0, f64::max),
    }
}

/// Runs of three or more samples at the top of the scale, all channels.
fn clipped(pcm: &Pcm) -> usize {
    let ch = pcm.channels.max(1);
    let mut runs = 0;
    for c in 0..ch {
        let mut run = 0;
        for s in pcm.samples.iter().skip(c).step_by(ch) {
            run = if s.abs() >= 0.9985 { run + 1 } else { 0 };
            runs += usize::from(run == 3);
        }
    }
    runs
}

/// Measure `pcm`, decoded at [`RATE`].
pub fn hear(pcm: &Pcm) -> Heard {
    let x = mono(pcm);
    let l = levels(&x, 0.010);
    let loudest_db = l.iter().copied().fold(-200.0, f64::max);
    let mut heard = Heard { seconds: pcm.seconds(), channels: pcm.channels, loudest_db, silent: loudest_db < -55.0, ..Default::default() };
    if heard.silent {
        return heard;
    }
    heard.clipped = clipped(pcm);
    let sounding = |v: &f64| *v >= (loudest_db - 40.0).max(-65.0);
    let r3 = |v: f64| (v * 1000.0).round() / 1000.0;
    heard.lead_s = r3(l.iter().position(sounding).map_or(0.0, |t| if t == 0 { 0.0 } else { t as f64 * STEP + 0.005 }));
    heard.tail_s = r3(l.iter().rposition(sounding).map_or(0.0, |t| (heard.seconds - t as f64 * STEP - 0.010).max(0.0)));
    let power = |x: &[f64]| db(x.iter().map(|s| s * s).sum::<f64>() / x.len().max(1) as f64);
    heard.end_db = power(&x[x.len().saturating_sub(720)..]) - loudest_db;
    heard.start_db = power(&x[..x.len().min(240)]) - loudest_db;
    let mut sorted = l.clone();
    sorted.sort_by(f64::total_cmp);
    heard.floor_db = sorted[sorted.len() / 10];
    (heard.hum, heard.tone) = pitches(&slower(&x));
    heard.hits = hits(&x);
    heard.parts = parts(&x);
    heard.seam = seam(&x);
    if pcm.channels == 2 {
        let (mut both, mut mid, mut side) = (0f64, 0f64, 0f64);
        for f in pcm.samples.as_chunks::<2>().0 {
            let (a, b) = (f[0] as f64, f[1] as f64);
            both += (a * a + b * b) / 2.0;
            mid += ((a + b) / 2.0).powi(2);
            side += ((a - b) / 2.0).powi(2);
        }
        heard.mono_loss_db = Some((db(both) - db(mid)).max(0.0));
        heard.twin = side < both * 1e-5;
    }
    heard
}

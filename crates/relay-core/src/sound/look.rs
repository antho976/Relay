//! A sound as a picture (`sound.check`'s `picture`): what an agent looks at, since it cannot
//! listen. Time runs to the right with marks; the upper part is the spectrum (dark is quiet), from
//! 30 Hz to 16 kHz on a scale that gives each octave the same height, with Hz marks; the strip
//! under it is the level. Hits are thin lines through both.
//!
//! How it reads: level stripes one over the other are a voice or a pitch, an even haze is air, an
//! upright edge is a hit.

use super::hear::{Heard, RATE};
use crate::video::beats::fft;
use crate::video::media::Pcm;
use crate::video::sheet::{draw_text, text_width, Rgba};
use std::f64::consts::PI;

const LEFT: u32 = 56;
const TOP: u32 = 34;
const TALL: u32 = 384;
const STRIP: u32 = 72;
const GAP: u32 = 10;
const FOOT: u32 = 26;
const LOW: f64 = 30.0;
const HIGH: f64 = 16_000.0;
const GROUND: [u8; 4] = [16, 18, 22, 255];
const INK: [u8; 4] = [222, 226, 232, 255];
const FAINT: [u8; 4] = [222, 226, 232, 46];
const HIT: [u8; 4] = [120, 220, 255, 170];

/// Quiet to loud, 0 to 1: black, violet, orange, white, each step lighter than the last.
fn heat(v: f64) -> [u8; 4] {
    const STOPS: [[f64; 3]; 5] = [[8.0, 9.0, 14.0], [66.0, 22.0, 104.0], [178.0, 48.0, 90.0], [246.0, 140.0, 40.0], [252.0, 250.0, 200.0]];
    let at = v.clamp(0.0, 1.0) * 4.0;
    let (i, f) = ((at as usize).min(3), at - (at as usize).min(3) as f64);
    let mix = |c: usize| (STOPS[i][c] + (STOPS[i + 1][c] - STOPS[i][c]) * f) as u8;
    [mix(0), mix(1), mix(2), 255]
}

/// The step between time marks: 5 to 12 of them.
fn mark(seconds: f64) -> f64 {
    [0.05, 0.1, 0.2, 0.25, 0.5, 1.0, 2.0, 5.0, 10.0, 20.0, 30.0, 60.0].into_iter().find(|s| seconds / s <= 12.0).unwrap_or(120.0)
}

/// `pcm`, decoded at [`RATE`], drawn with `title` over it.
pub fn draw(pcm: &Pcm, heard: &Heard, title: &str) -> Rgba {
    let (ch, frames) = (pcm.channels.max(1), pcm.frames());
    let wide = ((pcm.seconds() * 60.0) as u32).clamp(720, 1200);
    let mut out = Rgba::new(LEFT + wide + 14, TOP + TALL + GAP + STRIP + FOOT, GROUND);
    draw_text(&mut out, &title.chars().take(((wide + LEFT) / 12) as usize - 2).collect::<String>(), 8, 10, 2, INK);
    if frames == 0 {
        return out;
    }
    let at = |i: usize| pcm.samples[i * ch..(i + 1) * ch].iter().map(|s| *s as f64).sum::<f64>() / ch as f64;
    const N: usize = 4096;
    // A short window for what is short: a hit's edge stays an edge.
    let span = if pcm.seconds() < 4.0 { 1536 } else { N };
    let turn = |k: usize| 2.0 * PI * k as f64 / N as f64;
    let (cos, sin): (Vec<f64>, Vec<f64>) = (0..N).map(|k| (turn(k).cos(), turn(k).sin())).unzip();
    let window: Vec<f64> = (0..span).map(|k| 0.5 - 0.5 * (2.0 * PI * k as f64 / span as f64).cos()).collect();
    let hz = |y: f64| LOW * (HIGH / LOW).powf(1.0 - y / TALL as f64);
    let row = |hz: f64| ((1.0 - (hz / LOW).ln() / (HIGH / LOW).ln()) * TALL as f64) as u32;
    let mut cells = vec![-200f64; (wide * TALL) as usize];
    let (mut re, mut im) = (vec![0f64; N], vec![0f64; N]);
    for x in 0..wide {
        let centre = (x as f64 + 0.5) / wide as f64 * frames as f64;
        let from = centre as isize - span as isize / 2;
        for k in 0..N {
            let i = from + k as isize;
            re[k] = if k < span && i >= 0 && (i as usize) < frames { at(i as usize) * window[k] } else { 0.0 };
            im[k] = 0.0;
        }
        fft(&mut re, &mut im, &cos, &sin);
        for y in 0..TALL {
            let bin = |y: f64| hz(y) * N as f64 / RATE as f64;
            let (hi, lo) = (bin(y as f64), bin(y as f64 + 1.0));
            let (a, b) = (lo.round() as usize, (hi.round() as usize).max(lo.round() as usize));
            let most = (a..=b.min(N / 2 - 1)).map(|b| re[b] * re[b] + im[b] * im[b]).fold(0.0, f64::max);
            // Highs are weak in nearly every sound: 3 dB an octave gives them back.
            cells[(y * wide + x) as usize] = 10.0 * most.max(1e-20).log10() + 3.0 * (hz(y as f64) / 1000.0).log2();
        }
    }
    let most = cells.iter().copied().fold(-200.0, f64::max);
    for y in 0..TALL {
        for x in 0..wide {
            out.blend(LEFT + x, TOP + y, heat(1.0 + (cells[(y * wide + x) as usize] - most) / 70.0));
        }
    }
    for (f, name) in [(50.0, "50"), (100.0, "100"), (200.0, "200"), (500.0, "500"), (1000.0, "1K"), (2000.0, "2K"), (5000.0, "5K"), (10_000.0, "10K")] {
        let y = TOP + row(f);
        out.fill(LEFT, y, wide, 1, FAINT);
        draw_text(&mut out, name, LEFT - 6 - text_width(name, 2), y - 7, 2, INK);
    }
    // The level, 60 dB tall.
    let base = TOP + TALL + GAP + STRIP;
    for x in 0..wide {
        let (a, b) = ((x as usize * frames) / wide as usize, ((x as usize + 1) * frames / wide as usize).min(frames));
        let peak = (a..b.max(a + 1)).map(|i| at(i.min(frames - 1)).abs()).fold(0.0, f64::max);
        let tall = ((1.0 + 20.0 * peak.max(1e-6).log10() / 60.0).clamp(0.0, 1.0) * STRIP as f64) as u32;
        out.fill(LEFT + x, base - tall, 1, tall, [126, 200, 150, 255]);
    }
    draw_text(&mut out, "DB", 20, base - STRIP + 2, 2, INK);
    let x_at = |s: f64| LEFT + ((s / pcm.seconds()) * wide as f64).clamp(0.0, wide as f64 - 1.0) as u32;
    let step = mark(pcm.seconds());
    let mut k = 0;
    while k as f64 * step < pcm.seconds() {
        let s = k as f64 * step;
        let text = if step < 0.1 || step == 0.25 { format!("{s:.2}s") } else if step < 1.0 { format!("{s:.1}s") } else { format!("{s:.0}s") };
        out.fill(x_at(s), base, 1, 6, INK);
        draw_text(&mut out, &text, x_at(s) + 3, base + 8, 2, INK);
        k += 1;
    }
    for (s, _) in heard.hits.iter().take(80) {
        out.fill(x_at(*s), TOP, 1, TALL + GAP + STRIP, HIT);
    }
    out
}

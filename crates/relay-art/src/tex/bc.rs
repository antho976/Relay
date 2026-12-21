//! Pictures as a graphics card holds them: BC7 for colour and ORM, BC5 for normals, a byte a pixel
//! each, with their smaller copies, in a `.dds`. A game that reads them (Godot by itself, an engine
//! of one's own) has nothing left to compress when it starts or imports, and gets what was measured
//! here.
//!
//! Every 4 by 4 pixels are 16 bytes that say a few colours and which of them each pixel is. BC7 has
//! eight ways to write them; four are tried here, the ones that matter for pictures with nothing
//! clear in them, and the one nearest to the pixels is kept:
//!
//! - 6: one line of 16 colours, for all that is smooth;
//! - 5: one channel by itself, the other two on a line, for ORM, whose channels go their own ways;
//! - 1 and 3: two lines, the block cut in two by one of 64 patterns, for borders between colours.

use rayon::prelude::*;

/// Four by four pixels, each channel by itself so that sums run as one.
type Block = [[f32; 16]; 3];

/// What a file is of, which decides how it is packed and how its smaller copies are made.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Of {
    /// Colour for the eye: averaged as light, marked sRGB.
    Color,
    /// Numbers: averaged as they are.
    Data,
    /// Directions: averaged and made as long as one again; the card finds the third number.
    Normal,
}

// ------------------------------------------------------------------ one line of colours

const TWO: [u32; 4] = [0, 21, 43, 64];
const THREE: [u32; 8] = [0, 9, 18, 27, 37, 46, 55, 64];
const FOUR: [u32; 16] = [0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64];

/// How a line's ends are written: bits a channel, and the one bit more that all of an end's channels
/// share, if there is one.
#[derive(Clone, Copy)]
struct Ends {
    bits: u32,
    last: Last,
}

#[derive(Clone, Copy, PartialEq)]
enum Last {
    None,
    /// One for both ends.
    Both,
    /// One each.
    Each,
}

#[derive(Clone, Copy, Default)]
struct Line {
    /// As written, without the shared bits, and those.
    ends: [[u32; 3]; 2],
    last: [u32; 2],
    at: [u8; 16],
    err: f32,
}

fn mixed(a: u32, b: u32, w: u32) -> u32 {
    ((64 - w) * a + w * b + 32) >> 6
}

/// `bits` wide made 8 wide, its top bits again below.
fn wide(v: u32, bits: u32) -> u32 {
    if bits == 8 { v } else { v << (8 - bits) | v >> (2 * bits - 8) }
}

impl Ends {
    /// The nearest that can be written to an end, with its shared bit as said.
    fn near(self, x: f32, last: u32) -> u32 {
        let top = (1u32 << self.bits) - 1;
        let more = u32::from(self.last != Last::None);
        let all = self.bits + more;
        // Of the values there are, every other one has this last bit.
        let v = x * ((1u32 << all) - 1) as f32 / 255.;
        if more == 0 { (v + 0.5).clamp(0., top as f32) as u32 } else { ((v - last as f32) / 2. + 0.5).clamp(0., top as f32) as u32 }
    }

    fn whole(self, v: u32, last: u32) -> u32 {
        if self.last == Last::None { wide(v, self.bits) } else { wide(v << 1 | last, self.bits + 1) }
    }
}

/// The middle of the pixels in `on` and the way they spread most.
fn spread(px: &Block, on: u16) -> ([f32; 3], [f32; 3], f32) {
    let n = on.count_ones().max(1) as f32;
    let w: [f32; 16] = std::array::from_fn(|i| (on >> i & 1) as f32);
    let mid: [f32; 3] = std::array::from_fn(|k| px[k].iter().zip(&w).map(|(x, w)| x * w).sum::<f32>() / n);
    let d: Block = std::array::from_fn(|k| std::array::from_fn(|i| (px[k][i] - mid[k]) * w[i]));
    let by = |a: usize, b: usize| d[a].iter().zip(&d[b]).map(|(x, y)| x * y).sum::<f32>();
    let c = [[by(0, 0), by(0, 1), by(0, 2)], [by(0, 1), by(1, 1), by(1, 2)], [by(0, 2), by(1, 2), by(2, 2)]];
    let all = c[0][0] + c[1][1] + c[2][2];
    // From the channel that spreads most, a few steps towards the way that is longest.
    let mut v = c[(0..3).fold(0, |m, k| if c[k][k] > c[m][m] { k } else { m })];
    for _ in 0..4 {
        let t: [f32; 3] = std::array::from_fn(|r| c[r][0] * v[0] + c[r][1] * v[1] + c[r][2] * v[2]);
        let l = t[0].abs().max(t[1].abs()).max(t[2].abs());
        if l < 1e-9 {
            break;
        }
        v = t.map(|x| x / l);
    }
    let l = (v[0] * v[0] + v[1] * v[1] + v[2] * v[2]).sqrt();
    if l < 1e-9 {
        return (mid, [0.; 3], 0.);
    }
    let v = v.map(|x| x / l);
    let along: f32 = (0..3).map(|r| v[r] * (c[r][0] * v[0] + c[r][1] * v[1] + c[r][2] * v[2])).sum();
    // What a line through them all would still be off by.
    (mid, v, (all - along).max(0.))
}

/// The nearest of a line's colours for each pixel, and how far off they are in all.
fn choose(px: &Block, on: u16, a: [u32; 3], b: [u32; 3], w: &[u32]) -> ([u8; 16], f32) {
    let (mut at, mut best) = ([0u8; 16], [f32::MAX; 16]);
    for (j, w) in w.iter().enumerate() {
        let c: [f32; 3] = std::array::from_fn(|k| mixed(a[k], b[k], *w) as f32);
        let off: [f32; 16] = std::array::from_fn(|i| {
            let d = [px[0][i] - c[0], px[1][i] - c[1], px[2][i] - c[2]];
            d[0] * d[0] + d[1] * d[1] + d[2] * d[2]
        });
        for ((at, best), off) in at.iter_mut().zip(&mut best).zip(off) {
            (*at, *best) = if off < *best { (j as u8, off) } else { (*at, *best) };
        }
    }
    (at, best.iter().enumerate().map(|(i, e)| if on >> i & 1 == 1 { *e } else { 0. }).sum())
}

/// The line through the pixels in `on` that is least off, as it can be written.
fn line(px: &Block, on: u16, how: Ends, w: &[u32]) -> Line {
    let (mid, way, _) = spread(px, on);
    let (mut lo, mut hi) = (f32::MAX, f32::MIN);
    for i in (0..16).filter(|i| on >> i & 1 == 1) {
        let t = (0..3).map(|k| (px[k][i] - mid[k]) * way[k]).sum::<f32>();
        (lo, hi) = (lo.min(t), hi.max(t));
    }
    let mut ends: [[f32; 3]; 2] = [lo, hi].map(|t| std::array::from_fn(|k| (mid[k] + way[k] * t).clamp(0., 255.)));
    let mut best = Line { err: f32::MAX, ..Default::default() };
    let lasts: &[[u32; 2]] = match how.last { Last::None => &[[0, 0]], Last::Both => &[[0, 0], [1, 1]], Last::Each => &[[0, 0], [0, 1], [1, 0], [1, 1]] };
    for round in 0..3 {
        let mut made = Line { err: f32::MAX, ..Default::default() };
        for last in lasts {
            let e: [[u32; 3]; 2] = std::array::from_fn(|s| ends[s].map(|x| how.near(x, last[s])));
            let full: [[u32; 3]; 2] = std::array::from_fn(|s| e[s].map(|x| how.whole(x, last[s])));
            let (at, err) = choose(px, on, full[0], full[1], w);
            if err < made.err {
                made = Line { ends: e, last: *last, at, err };
            }
        }
        let better = made.err < best.err * 0.999;
        if made.err < best.err {
            best = made;
        }
        if round == 2 || !better || best.err <= 0. {
            break;
        }
        // Given which colour each pixel took, the ends that would have been best for them.
        let (mut aa, mut ab, mut bb) = (0f32, 0f32, 0f32);
        let (mut ax, mut bx) = ([0f32; 3], [0f32; 3]);
        for i in (0..16).filter(|i| on >> i & 1 == 1) {
            let b = w[best.at[i] as usize] as f32 / 64.;
            let a = 1. - b;
            (aa, ab, bb) = (aa + a * a, ab + a * b, bb + b * b);
            for ((ax, bx), px) in ax.iter_mut().zip(&mut bx).zip(px) {
                *ax += a * px[i];
                *bx += b * px[i];
            }
        }
        let det = aa * bb - ab * ab;
        if det.abs() < 1e-6 {
            break;
        }
        ends = [std::array::from_fn(|k| ((ax[k] * bb - bx[k] * ab) / det).clamp(0., 255.)), std::array::from_fn(|k| ((bx[k] * aa - ax[k] * ab) / det).clamp(0., 255.))];
    }
    best
}

// ------------------------------------------------------------------ BC7

/// The bits of a block, lowest first.
#[derive(Default)]
struct Bits {
    v: u128,
    n: u32,
}

impl Bits {
    fn put(&mut self, v: u32, bits: u32) {
        self.v |= (v as u128) << self.n;
        self.n += bits;
    }
}

/// Which pixels of a block are the second line's, first pixel lowest, for each of the 64 cuts.
const CUTS: [u16; 64] = [
    0xcccc, 0x8888, 0xeeee, 0xecc8, 0xc880, 0xfeec, 0xfec8, 0xec80, 0xc800, 0xffec, 0xfe80, 0xe800, 0xffe8, 0xff00, 0xfff0, 0xf000, 0xf710, 0x008e, 0x7100, 0x08ce, 0x008c, 0x7310, 0x3100, 0x8cce, 0x088c, 0x3110, 0x6666, 0x366c, 0x17e8, 0x0ff0, 0x718e, 0x399c,
    0xaaaa, 0xf0f0, 0x5a5a, 0x33cc, 0x3c3c, 0x55aa, 0x9696, 0xa55a, 0x73ce, 0x13c8, 0x324c, 0x3bdc, 0x6996, 0xc33c, 0x9966, 0x0660, 0x0272, 0x04e4, 0x4e40, 0x2720, 0xc936, 0x936c, 0x39c6, 0x639c, 0x9336, 0x9cc6, 0x817e, 0xe718, 0xccf0, 0x0fcc, 0x7744, 0xee22,
];
/// The pixel of the second line that is written a bit short, for each cut; the first line's is pixel 0.
const SHORT: [u8; 64] = [
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 2, 8, 2, 2, 8, 8, 15, 2, 8, 2, 2, 8, 8, 2, 2, 15, 15, 6, 8, 2, 8, 15, 15, 2, 8, 2, 2, 2, 15, 15, 6, 6, 2, 6, 8, 15, 15, 2, 2, 15, 15, 15, 15, 15, 2, 2, 15,
];

/// Turns a line round where the pixel written short needs the bit it does not have.
fn turned(l: &mut Line, on: u16, short: usize, top: u8) {
    if l.at[short] > top / 2 {
        l.ends.swap(0, 1);
        l.last.swap(0, 1);
        (0..16).filter(|i| on >> i & 1 == 1).for_each(|i| l.at[i] = top - l.at[i]);
    }
}

/// How far off a block may be, in all, before two lines are tried: under half a step a pixel.
const GOOD: f32 = 16. * 3. * 0.5;

/// A block of a picture with nothing clear in it.
pub fn bc7(px: &Block) -> [u8; 16] {
    const ALL: u16 = 0xffff;
    // One line. What is solid is written with its bit more set, as clearness has no other way to be whole.
    let mut six = line(px, ALL, Ends { bits: 7, last: Last::Each }, &FOUR);
    // An end without that bit is 254 in 255 there; no picture for colour shows it, but it counts a little.
    let clear = |l: &Line| (2 - l.last[0] - l.last[1]) as f32 * 2.;
    six.err += clear(&six);
    let mut out = Bits::default();
    let mut least = six.err;
    if least > GOOD {
        // One channel by itself.
        let mut five: Option<(usize, Line, [u32; 2], [u8; 16])> = None;
        for k in 0..3 {
            let (lo, hi) = px[k].iter().fold((f32::MAX, f32::MIN), |a, x| (a.0.min(*x), a.1.max(*x)));
            let mut alone = *px;
            alone[k] = [255.; 16];
            let l = line(&alone, ALL, Ends { bits: 7, last: Last::None }, &TWO);
            if l.err >= least {
                continue;
            }
            let one: Block = [px[k], [0.; 16], [0.; 16]];
            let (a, b) = (lo.round() as u32, hi.round() as u32);
            let mut best = ([a, b], [0u8; 16], f32::MAX);
            // Its four values, with the ends drawn in by as much as serves the middle ones.
            for (i, j) in [(0, 0), (1, 0), (0, 1), (1, 1), (2, 2), (3, 3)] {
                let part = (hi - lo) / 24.;
                let e = [((lo + part * i as f32).round() as u32).min(255), (hi - part * j as f32).round().max(0.) as u32];
                let (at, err) = choose(&one, ALL, [e[0], 0, 0], [e[1], 0, 0], &TWO);
                if err < best.2 {
                    best = (e, at, err);
                }
            }
            if l.err + best.2 < least {
                least = l.err + best.2;
                five = Some((k, l, best.0, best.1));
            }
        }
        // Two lines: the cuts that leave least off either, tried in full.
        let mut left: Vec<(f32, usize)> = CUTS.iter().enumerate().map(|(i, c)| (spread(px, *c).2 + spread(px, !*c).2, i)).collect();
        left.sort_by(|a, b| a.0.total_cmp(&b.0));
        let mut two: Option<(usize, bool, [Line; 2])> = None;
        for (rest, i) in left.into_iter().take(2) {
            if rest >= least {
                break;
            }
            for fine in [false, true] {
                let (how, w): (Ends, &[u32]) = if fine { (Ends { bits: 7, last: Last::Each }, &TWO) } else { (Ends { bits: 6, last: Last::Both }, &THREE) };
                let a = line(px, !CUTS[i], how, w);
                if a.err >= least {
                    continue;
                }
                let b = line(px, CUTS[i], how, w);
                if a.err + b.err < least {
                    least = a.err + b.err;
                    two = Some((i, fine, [a, b]));
                }
            }
        }
        if let Some((cut, fine, mut l)) = two {
            let (top, wide) = if fine { (3, 7) } else { (7, 6) };
            let short = SHORT[cut] as usize;
            turned(&mut l[0], !CUTS[cut], 0, top);
            turned(&mut l[1], CUTS[cut], short, top);
            if fine { out.put(8, 4) } else { out.put(2, 2) }
            out.put(cut as u32, 6);
            for k in 0..3 {
                for e in l.iter().flat_map(|l| l.ends) {
                    out.put(e[k], wide);
                }
            }
            if fine { l.iter().flat_map(|l| l.last).for_each(|b| out.put(b, 1)) } else { l.iter().for_each(|l| out.put(l.last[0], 1)) }
            let bits = if fine { 2 } else { 3 };
            for (i, both) in l[0].at.iter().zip(&l[1].at).enumerate() {
                let v = if CUTS[cut] >> i & 1 == 1 { both.1 } else { both.0 };
                out.put(*v as u32, if i == 0 || i == short { bits - 1 } else { bits });
            }
            return out.v.to_le_bytes();
        }
        if let Some((k, mut l, mut own, mut at)) = five {
            turned(&mut l, ALL, 0, 3);
            if at[0] > 1 {
                own.swap(0, 1);
                at.iter_mut().for_each(|a| *a = 3 - *a);
            }
            out.put(32, 6);
            // Which channel changed places with clearness.
            out.put(k as u32 + 1, 2);
            for c in 0..3 {
                l.ends.iter().for_each(|e| out.put(e[c], 7));
            }
            own.iter().for_each(|e| out.put(*e, 8));
            for at in [&l.at, &at] {
                at.iter().enumerate().for_each(|(i, a)| out.put(*a as u32, if i == 0 { 1 } else { 2 }));
            }
            return out.v.to_le_bytes();
        }
    }
    turned(&mut six, ALL, 0, 15);
    out.put(64, 7);
    for k in 0..3 {
        six.ends.iter().for_each(|e| out.put(e[k], 7));
    }
    out.put(127, 7);
    out.put(127, 7);
    six.last.iter().for_each(|b| out.put(*b, 1));
    six.at.iter().enumerate().for_each(|(i, a)| out.put(*a as u32, if i == 0 { 3 } else { 4 }));
    out.v.to_le_bytes()
}

// ------------------------------------------------------------------ BC5

/// One channel: two ends and six numbers between them.
fn bc4(px: &[f32; 16]) -> [u8; 8] {
    let (lo, hi) = px.iter().fold((f32::MAX, f32::MIN), |a, x| (a.0.min(*x), a.1.max(*x)));
    let (lo, hi) = (lo.round() as i32, hi.round() as i32);
    let mut best = (f32::MAX, [hi, lo], [0u8; 16]);
    // The ends are the best more often than not; drawn in a little, the numbers between fall better.
    let far = ((hi - lo) / 10).clamp(1, 6);
    for a in (hi - far..=hi).rev() {
        for b in lo..=lo + far {
            if a <= b {
                continue;
            }
            let of: [f32; 8] = std::array::from_fn(|i| match i { 0 => a as f32, 1 => b as f32, i => ((8 - i) as f32 * a as f32 + (i - 1) as f32 * b as f32) / 7. });
            let (mut at, mut off) = ([0u8; 16], [f32::MAX; 16]);
            for (j, v) in of.iter().enumerate() {
                for ((at, off), x) in at.iter_mut().zip(&mut off).zip(px) {
                    let d = (x - v) * (x - v);
                    (*at, *off) = if d < *off { (j as u8, d) } else { (*at, *off) };
                }
            }
            let err = off.iter().sum::<f32>();
            if err < best.0 {
                best = (err, [a, b], at);
            }
        }
    }
    // All of one value: both ends are it, and every pixel the first.
    let mut out = Bits::default();
    out.put(best.1[0] as u32, 8);
    out.put(best.1[1] as u32, 8);
    best.2.iter().for_each(|i| out.put(*i as u32, 3));
    out.v.to_le_bytes()[..8].try_into().expect("eight of sixteen")
}

/// Red and green, each by itself.
pub fn bc5(px: &Block) -> [u8; 16] {
    let mut out = [0; 16];
    out[..8].copy_from_slice(&bc4(&px[0]));
    out[8..].copy_from_slice(&bc4(&px[1]));
    out
}

// ------------------------------------------------------------------ a file

/// A square picture at half the side; its pixels are as they are written, 0 to 255, and are averaged
/// as what they mean.
fn half(px: &[[f32; 3]], side: usize, of: Of) -> Vec<[f32; 3]> {
    let light = |x: f32| if x <= 10.314_75 { x / 3294.6 } else { ((x / 255. + 0.055) / 1.055).powf(2.4) };
    let h = side / 2;
    (0..h * h).into_par_iter().with_min_len(1024).map(|i| {
        let (x, y) = (i % h * 2, i / h * 2);
        let four = [y * side + x, y * side + x + 1, (y + 1) * side + x, (y + 1) * side + x + 1].map(|i| match of {
            Of::Color => px[i].map(light),
            Of::Data => px[i],
            Of::Normal => px[i].map(|x| x / 127.5 - 1.),
        });
        let m: [f32; 3] = std::array::from_fn(|k| four.iter().map(|p| p[k]).sum::<f32>() / 4.);
        match of {
            Of::Color => m.map(|x| super::paint::seen(x) * 255.),
            Of::Data => m,
            Of::Normal => {
                let l = (m[0] * m[0] + m[1] * m[1] + m[2] * m[2]).sqrt();
                if l > 1e-6 { m.map(|x| x / l * 127.5 + 127.5) } else { [127.5, 127.5, 255.] }
            }
        }
    }).collect()
}

/// A square picture packed, with all its smaller copies, as a `.dds`. Its pixels are from 0 to 255,
/// finer than whole ones where the picture is; its side is a power of two.
pub fn dds(mut px: Vec<[f32; 3]>, side: usize, of: Of) -> Vec<u8> {
    let levels = side.ilog2() + 1;
    let mut out = head(side as u32, levels, match of { Of::Color => 99, Of::Data => 98, Of::Normal => 83 });
    for level in 0..levels {
        let n = side >> level;
        if level > 0 {
            px = half(&px, n * 2, of);
        }
        let across = n.div_ceil(4);
        let blocks: Vec<[u8; 16]> = (0..across * across).into_par_iter().with_min_len(64).map(|b| {
            let mut block: Block = [[0.; 16]; 3];
            let [r, g, blue] = &mut block;
            for (i, ((r, g), blue)) in r.iter_mut().zip(g).zip(blue).enumerate() {
                // The last sizes are smaller than a block: what is past their edge is their edge.
                let (x, y) = ((b % across * 4 + i % 4).min(n - 1), (b / across * 4 + i / 4).min(n - 1));
                [*r, *g, *blue] = px[y * n + x];
            }
            if of == Of::Normal { bc5(&block) } else { bc7(&block) }
        }).collect();
        out.extend(blocks.iter().flatten());
    }
    out
}

/// A `.dds` head for a square picture of a format as Direct3D 10 numbers them, a byte a pixel.
fn head(side: u32, levels: u32, format: u32) -> Vec<u8> {
    let mut h = [0u32; 37];
    h[0] = u32::from_le_bytes(*b"DDS ");
    h[1] = 124;
    // Which of what follows is said: size, format, copies and the first one's bytes.
    h[2] = 0x1 | 0x2 | 0x4 | 0x1000 | 0x2_0000 | 0x8_0000;
    (h[3], h[4], h[5], h[7]) = (side, side, side * side, levels);
    (h[19], h[20], h[21]) = (32, 0x4, u32::from_le_bytes(*b"DX10"));
    h[27] = 0x1000 | 0x8 | 0x40_0000;
    // Of two dimensions, one of it.
    (h[32], h[33], h[35]) = (format, 3, 1);
    h.iter().flat_map(|x| x.to_le_bytes()).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    struct Read(u128, u32);

    impl Read {
        fn take(&mut self, n: u32) -> u32 {
            let v = (self.0 >> self.1) as u32 & ((1u32 << n) - 1);
            self.1 += n;
            v
        }
    }

    /// The four ways of BC7 written above, read by the format's own rules; which way, and the pixels.
    fn read7(b: &[u8]) -> (u32, [[f32; 4]; 16]) {
        let v = u128::from_le_bytes(b.try_into().unwrap());
        let way = v.trailing_zeros();
        let mut r = Read(v, way + 1);
        let (lines, bits, wide, w): (usize, u32, u32, &[u32]) = match way { 1 => (2, 3, 6, &THREE), 3 => (2, 2, 7, &TWO), 5 => (1, 2, 7, &TWO), 6 => (1, 4, 7, &FOUR), w => panic!("way {w}") };
        let cut = if lines == 2 { r.take(6) as usize } else { 0 };
        let turn = if way == 5 { r.take(2) as usize } else { 0 };
        let mut e = [[255u32; 4]; 4];
        for k in 0..if way == 6 { 4 } else { 3 } {
            e.iter_mut().take(lines * 2).for_each(|e| e[k] = r.take(wide));
        }
        match way {
            1 => { let p = [r.take(1), r.take(1)]; e.iter_mut().enumerate().for_each(|(i, e)| (0..3).for_each(|k| e[k] = super::wide(e[k] << 1 | p[i / 2], 7))) }
            3 | 6 => { let (n, k) = if way == 3 { (4, 3) } else { (2, 4) }; for e in e.iter_mut().take(n) { let p = r.take(1); (0..k).for_each(|k| e[k] = e[k] << 1 | p); } }
            _ => { e.iter_mut().take(2).for_each(|e| (0..3).for_each(|k| e[k] = super::wide(e[k], 7))); e[0][3] = r.take(8); e[1][3] = r.take(8); }
        }
        let which = |i: usize| if lines == 2 { (CUTS[cut] >> i & 1) as usize } else { 0 };
        let at = |r: &mut Read| -> [u32; 16] { std::array::from_fn(|i| r.take(if i == 0 || lines == 2 && i == SHORT[cut] as usize { bits - 1 } else { bits })) };
        let one = at(&mut r);
        let two = if way == 5 { at(&mut r) } else { one };
        assert_eq!(r.1, 128);
        (way, std::array::from_fn(|i| {
            let s = which(i) * 2;
            let mut p: [f32; 4] = std::array::from_fn(|k| mixed(e[s][k], e[s + 1][k], w[if k == 3 { two[i] } else { one[i] } as usize]) as f32);
            if turn > 0 { p.swap(3, turn - 1) }
            p
        }))
    }

    fn off(px: &Block) -> (u32, f32) {
        let (way, p) = read7(&bc7(px));
        assert!(p.iter().all(|p| p[3] >= 254.), "nothing is clear");
        (way, (0..16).map(|i| (0..3).map(|k| (p[i][k] - px[k][i]).powi(2)).sum::<f32>()).sum::<f32>() / 48.)
    }

    #[test]
    fn each_kind_of_block_comes_back_as_it_was() {
        // Smooth: one line.
        assert!(matches!(off(&std::array::from_fn(|k| std::array::from_fn(|i| 40. + (i * (k + 3)) as f32))), (6, e) if e < 0.5));
        // One colour.
        assert!(off(&[[137.; 16], [22.; 16], [251.; 16]]).1 < 1.);
        // Two colours that go their own ways on either side of a border: two lines.
        let (way, e) = off(&std::array::from_fn(|k| std::array::from_fn(|i| if i % 4 < 2 { [200., 40., 30.][k] + i as f32 * 2. } else { [20., 60. + i as f32 * 3., 180.][k] })));
        assert!((way == 1 || way == 3) && e < 6., "{way} {e}");
        // Occlusion that has nothing to do with roughness: it is written by itself.
        let (way, e) = off(&[std::array::from_fn(|i| [255., 200., 145., 90.][i * 7 % 4]), std::array::from_fn(|i| 90. + (i / 4) as f32 * 20.), [0.; 16]]);
        assert!(way == 5 && e < 6., "{way} {e}");
        // Every cut's short pixel is written right.
        for c in CUTS {
            for turn in [false, true] {
                let e = off(&std::array::from_fn(|k| std::array::from_fn(|i| if (c >> i & 1 == 1) != turn { [230., 20., 60.][k] - (i % 3) as f32 * 9. } else { [10., 120., 240.][k] - (i % 2) as f32 * 9. }))).1;
                assert!(e < 25., "{c:#x} {e}");
            }
        }
    }

    #[test]
    fn a_file_has_its_head_and_every_smaller_copy() {
        let side = 64;
        let px: Vec<[f32; 3]> = (0..side * side).map(|i| if (i % side + i / side) % 2 == 0 { [255.; 3] } else { [0.; 3] }).collect();
        let f = dds(px.clone(), side, Of::Color);
        let word = |i: usize| u32::from_le_bytes(f[i * 4..][..4].try_into().unwrap());
        assert_eq!((word(3), word(4), word(7), word(32)), (64, 64, 7, 99));
        assert_eq!(f.len(), 148 + 16 * (256 + 64 + 16 + 4 + 1 + 1 + 1));
        // Half black and half white is half the light, which is 188 as written, and not 128.
        let (_, p) = read7(&f[f.len() - 16..]);
        assert!((p[0][0] - 188.).abs() < 2., "{:?}", p[0]);
        let (_, p) = read7(&dds(px.clone(), side, Of::Data)[f.len() - 16..]);
        assert!((p[0][0] - 127.5).abs() < 2., "{:?}", p[0]);
        assert_eq!(f, rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap().install(|| dds(px, side, Of::Color)));
        // Two ways that lean apart are, together, one that stands as long as either.
        let n: Vec<[f32; 3]> = (0..side * side).map(|i| if i % 2 == 0 { [127.5 + 90., 127.5, 217.6] } else { [127.5 - 90., 127.5, 217.6] }).collect();
        let f = dds(n, side, Of::Normal);
        let last = &f[f.len() - 16..];
        assert!(last[0].abs_diff(128) < 2 && last[8].abs_diff(128) < 2, "{last:?}");
    }

    #[test]
    fn a_slope_in_a_normal_map_is_finer_than_a_byte() {
        let px: Block = [std::array::from_fn(|i| 100. + i as f32 * 0.2), [128.; 16], [0.; 16]];
        let b = bc5(&px);
        let mut r = Read(u64::from_le_bytes(b[..8].try_into().unwrap()) as u128, 16);
        let (hi, lo) = (b[0] as f32, b[1] as f32);
        let e: f32 = (0..16).map(|i| { let j = r.take(3); let v = match j { 0 => hi, 1 => lo, j => ((8 - j) as f32 * hi + (j - 1) as f32 * lo) / 7. }; (v - px[0][i]).abs() }).fold(0., f32::max);
        assert!(hi > lo && e < 0.35, "{e}");
    }
}

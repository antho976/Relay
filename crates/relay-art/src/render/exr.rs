//! OpenEXR pictures, for skies: one part, in lines or tiles, of half, float or whole numbers, packed not at all or by
//! RLE, ZIP, PIZ or PXR24 (<https://openexr.com/en/latest/OpenEXRFileLayout.html>). The kinds that throw detail away
//! as a JPEG does (B44, DWA) are refused by name: whoever has one can save it again.

use rayon::prelude::*;
use relay_mesh::math::V3;

/// Kept at up to this many across: a larger one is averaged down as it is read.
const WIDEST: usize = 4096;

#[derive(Clone, Copy, PartialEq)]
enum Kind {
    Whole,
    Half,
    Float,
}

impl Kind {
    fn bytes(self) -> usize {
        if self == Kind::Half { 2 } else { 4 }
    }
}

struct Channel {
    name: String,
    kind: Kind,
}

/// A picture as OpenEXR: red, green and blue as halves, sixteen lines a block, zipped.
pub fn write(wide: usize, high: usize, px: &[V3]) -> Vec<u8> {
    const LINES: usize = 16;
    let blocks: Vec<Vec<u8>> = px.par_chunks(wide * LINES).map(|rows| {
        let mut raw = Vec::with_capacity(rows.len() * 6);
        for row in rows.chunks(wide) {
            // The channels go by the alphabet.
            for c in [2, 1, 0] { raw.extend(row.iter().flat_map(|p| to_half(p[c]).to_le_bytes())) }
        }
        // Low and high bytes apart, and each as how much more it is than the last: that is what packs.
        let mut apart: Vec<u8> = raw.iter().step_by(2).chain(raw.iter().skip(1).step_by(2)).copied().collect();
        (1..apart.len()).rev().for_each(|i| apart[i] = apart[i].wrapping_sub(apart[i - 1]).wrapping_add(128));
        let small = miniz_oxide::deflate::compress_to_vec_zlib(&apart, 4);
        if small.len() < raw.len() { small } else { raw }
    }).collect();
    let mut b = vec![0x76, 0x2f, 0x31, 0x01, 2, 0, 0, 0];
    let mut say = |name: &str, kind: &str, v: &[u8]| {
        b.extend(name.bytes().chain([0]).chain(kind.bytes()).chain([0]).chain((v.len() as i32).to_le_bytes()));
        b.extend(v);
    };
    let mut channels: Vec<u8> = ["B", "G", "R"].iter().flat_map(|c| [c.as_bytes()[0], 0].into_iter().chain([1i32, 0, 1, 1].into_iter().flat_map(i32::to_le_bytes))).collect();
    channels.push(0);
    let window: Vec<u8> = [0, 0, wide as i32 - 1, high as i32 - 1].iter().flat_map(|x: &i32| x.to_le_bytes()).collect();
    say("channels", "chlist", &channels);
    say("compression", "compression", &[3]);
    say("dataWindow", "box2i", &window);
    say("displayWindow", "box2i", &window);
    say("lineOrder", "lineOrder", &[0]);
    say("pixelAspectRatio", "float", &1f32.to_le_bytes());
    say("screenWindowCenter", "v2f", &[0; 8]);
    say("screenWindowWidth", "float", &1f32.to_le_bytes());
    b.push(0);
    let mut at = b.len() + blocks.len() * 8;
    for block in &blocks {
        b.extend((at as u64).to_le_bytes());
        at += 8 + block.len();
    }
    for (i, block) in blocks.iter().enumerate() {
        b.extend(((i * LINES) as i32).to_le_bytes());
        b.extend((block.len() as i32).to_le_bytes());
        b.extend(block);
    }
    b
}

fn to_half(x: f32) -> u16 {
    // Light: never less than none, and no more than a half holds.
    let x = if x > 0. { x.min(65504.) } else { return 0 };
    let b = x.to_bits();
    let e = (b >> 23) as i32 - 112;
    if e >= 1 { ((b + 0x1000 - (112 << 23)) >> 13).min(0x7bff) as u16 } else { (x * 16_777_216.).round() as u16 }
}

/// Bytes, read from the front.
struct Read<'a>(&'a [u8]);

impl<'a> Read<'a> {
    fn some(&mut self, n: usize) -> Option<&'a [u8]> {
        let (a, b) = self.0.split_at_checked(n)?;
        self.0 = b;
        Some(a)
    }

    fn u32(&mut self) -> Option<u32> {
        self.some(4).map(|b| u32::from_le_bytes([b[0], b[1], b[2], b[3]]))
    }

    fn u16(&mut self) -> Option<u16> {
        self.some(2).map(|b| u16::from_le_bytes([b[0], b[1]]))
    }

    /// A name and the nothing that ends it.
    fn text(&mut self) -> Option<&'a str> {
        let n = self.0.iter().position(|b| *b == 0)?;
        let t = self.some(n + 1)?;
        std::str::from_utf8(&t[..n]).ok()
    }
}

/// How a picture is cut up, and into what.
struct Plan {
    channels: Vec<Channel>,
    /// Which of them are red, green and blue.
    rgb: [usize; 3],
    pack: u8,
    wide: usize,
    high: usize,
    top: i64,
    /// Across and down, of a tile; of a picture in lines all across.
    cut: [usize; 2],
    tiled: bool,
}

pub fn is(bytes: &[u8]) -> bool {
    bytes.starts_with(&[0x76, 0x2f, 0x31, 0x01])
}

/// How wide it is, how high, and its light, row by row from the top.
pub fn read(bytes: &[u8]) -> Result<(usize, usize, Vec<V3>), String> {
    let short = || "an .exr that is cut short or broken".to_string();
    let mut r = Read(bytes);
    let (plan, table) = head(&mut r).ok_or_else(short)??;
    let less = plan.wide.div_ceil(WIDEST);
    let (w, h) = (plan.wide / less, plan.high / less);
    if h == 0 {
        return Err(format!("an .exr of {} by {}", plan.wide, plan.high));
    }
    let mut px = vec![[0f32; 3]; w * h];
    let share = 1. / (less * less) as f32;
    // So many at once as there are threads to unpack them, and no more kept than that.
    for some in table.chunks(rayon::current_num_threads() * 4) {
        let made: Vec<_> = some.par_iter().enumerate().map(|(i, at)| block(&plan, bytes, *at).map(|b| (i, b))).collect::<Option<_>>().ok_or_else(short)?;
        for (_, (x0, y0, across, light)) in made {
            for (i, c) in light.iter().enumerate() {
                let (x, y) = ((x0 + i % across) / less, (y0 + i / across) / less);
                if x < w && y < h {
                    (0..3).for_each(|k| px[y * w + x][k] += c[k] * share);
                }
            }
        }
    }
    Ok((w, h, px))
}

/// Nothing where it is cut short; what it is that is not read, where that is so. With it, where each block begins.
#[allow(clippy::type_complexity)]
fn head(r: &mut Read) -> Option<Result<(Plan, Vec<u64>), String>> {
    r.u32()?;
    let flags = r.u32()?;
    if flags & 0x1800 != 0 {
        return Some(Err("an .exr of several parts, or a deep one: save it as one flat picture".into()));
    }
    let tiled = flags & 0x200 != 0;
    let (mut channels, mut pack, mut window, mut tile) = (Vec::new(), None, None, None);
    let mut thin = false;
    loop {
        let name = r.text()?;
        if name.is_empty() {
            break;
        }
        r.text()?;
        let long = r.u32()? as usize;
        let mut v = Read(r.some(long)?);
        match name {
            "channels" => while let Some(name) = v.text().filter(|n| !n.is_empty()) {
                let kind = match v.u32()? { 0 => Kind::Whole, 1 => Kind::Half, 2 => Kind::Float, _ => return None };
                v.u32()?;
                thin |= [v.u32()?, v.u32()?] != [1, 1];
                channels.push(Channel { name: name.into(), kind });
            },
            "compression" => pack = Some(v.some(1)?[0]),
            "dataWindow" => window = Some([v.u32()? as i32 as i64, v.u32()? as i32 as i64, v.u32()? as i32 as i64, v.u32()? as i32 as i64]),
            "tiles" => tile = Some([v.u32()? as usize, v.u32()? as usize]),
            _ => {}
        }
    }
    let (pack, [x0, y0, x1, y1]) = (pack?, window?);
    if thin {
        return Some(Err("an .exr with colours at fewer places than its light (YC): save it as RGB".into()));
    }
    let lines = match pack {
        0..=2 => 1,
        3 | 5 => 16,
        4 => 32,
        _ => return Some(Err(format!("an .exr packed as {}, which is not read: save it as ZIP or PIZ", ["B44", "B44A", "DWAA", "DWAB"].get(pack as usize - 6).unwrap_or(&"something newer")))),
    };
    let (wide, high) = (x1 - x0 + 1, y1 - y0 + 1);
    if wide < 1 || high < 1 || wide.checked_mul(high)? > 1 << 28 {
        return Some(Err(format!("an .exr of {wide} by {high}")));
    }
    // By their own names, or as the first layer that has them; a grey one is all three.
    let find = |c: &str| channels.iter().position(|x: &Channel| x.name == c).or_else(|| channels.iter().position(|x| x.name.rsplit_once('.').is_some_and(|n| n.1 == c)));
    let rgb = match (find("R"), find("G"), find("B"), find("Y")) {
        (Some(r), Some(g), Some(b), _) => [r, g, b],
        (.., Some(y)) => [y; 3],
        _ => return Some(Err(format!("an .exr with no R, G and B, only {}", channels.iter().map(|c| c.name.as_str()).collect::<Vec<_>>().join(", ")))),
    };
    let (wide, high) = (wide as usize, high as usize);
    let cut = if tiled { tile.filter(|t| t[0] > 0 && t[1] > 0)? } else { [wide, lines] };
    // Of a tiled one with smaller copies of itself the whole one comes first.
    let many = wide.div_ceil(cut[0]) * high.div_ceil(cut[1]);
    let table = r.some(many.checked_mul(8)?)?.as_chunks::<8>().0.iter().map(|b| u64::from_le_bytes(*b)).collect();
    Some(Ok((Plan { channels, rgb, pack, wide, high, top: y0, cut, tiled }, table)))
}

/// A block that begins at `at`: its first column and row, how wide it is, and its light.
fn block(p: &Plan, bytes: &[u8], at: u64) -> Option<(usize, usize, usize, Vec<V3>)> {
    let mut r = Read(bytes.get(usize::try_from(at).ok()?..)?);
    let (x, y) = if p.tiled {
        let at = [r.u32()? as usize, r.u32()? as usize];
        if [r.u32()?, r.u32()?] != [0, 0] {
            return None;
        }
        (at[0].checked_mul(p.cut[0])?, at[1].checked_mul(p.cut[1])?)
    } else { (0, usize::try_from(r.u32()? as i32 as i64 - p.top).ok()?) };
    if x >= p.wide || y >= p.high {
        return None;
    }
    let (w, h) = (p.cut[0].min(p.wide - x), p.cut[1].min(p.high - y));
    let long = r.u32()? as usize;
    let data = r.some(long)?;
    let row: usize = p.channels.iter().map(|c| c.kind.bytes() * w).sum();
    let all = row * h;
    let plain: std::borrow::Cow<[u8]> = match p.pack {
        // What would not get smaller is left as it is.
        _ if data.len() == all => data.into(),
        1 => spread(runs(data, all)?).into(),
        2 | 3 => spread(inflated(data, all)?).into(),
        4 => piz(p, data, w, h)?.into(),
        5 => pxr24(p, &inflated(data, all)?, w, h)?.into(),
        _ => return None,
    };
    if plain.len() != all {
        return None;
    }
    let mut from = vec![0; p.channels.len()];
    p.channels.iter().zip(&mut from).fold(0, |a, (c, f)| { *f = a; a + c.kind.bytes() * w });
    let mut out = vec![[0f32; 3]; w * h];
    for (y, line) in plain.chunks(row).enumerate() {
        for k in 0..3 {
            let c = p.rgb[k];
            let v = &line[from[c]..from[c] + p.channels[c].kind.bytes() * w];
            for (x, o) in out[y * w..(y + 1) * w].iter_mut().enumerate() {
                let four = || [v[x * 4], v[x * 4 + 1], v[x * 4 + 2], v[x * 4 + 3]];
                let l = match p.channels[c].kind {
                    Kind::Half => half(u16::from_le_bytes([v[x * 2], v[x * 2 + 1]])),
                    Kind::Float => f32::from_le_bytes(four()),
                    Kind::Whole => u32::from_le_bytes(four()) as f32,
                };
                // Light is never less than none, and a sun too bright for its numbers is as bright as they go.
                o[k] = if l > 0. { l.min(1e7) } else { 0. };
            }
        }
    }
    Some((x, y, w, out))
}

fn half(h: u16) -> f32 {
    let (sign, e, m) = ((h as u32 & 0x8000) << 16, h as u32 >> 10 & 31, h as u32 & 0x3ff);
    match e {
        0 => f32::from_bits(sign | (m as f32 * f32::powi(2., -24)).to_bits()),
        31 => f32::from_bits(sign | 0x7f80_0000 | m << 13),
        _ => f32::from_bits(sign | (e + 112) << 23 | m << 13),
    }
}

fn inflated(data: &[u8], most: usize) -> Option<Vec<u8>> {
    miniz_oxide::inflate::decompress_to_vec_zlib_with_limit(data, most).ok()
}

fn runs(data: &[u8], most: usize) -> Option<Vec<u8>> {
    let (mut r, mut out) = (Read(data), Vec::with_capacity(most));
    while !r.0.is_empty() {
        let n = r.some(1)?[0] as i8 as isize;
        if n < 0 { out.extend_from_slice(r.some(-n as usize)?) } else { let b = r.some(1)?[0]; out.resize(out.len() + n as usize + 1, b) }
        if out.len() > most {
            return None;
        }
    }
    Some(out)
}

/// Bytes kept as how far each is from the one before, the even ones first and the odd ones after.
fn spread(mut v: Vec<u8>) -> Vec<u8> {
    for i in 1..v.len() {
        v[i] = v[i].wrapping_add(v[i - 1]).wrapping_sub(128);
    }
    let (a, b) = v.split_at(v.len().div_ceil(2));
    (0..v.len()).map(|i| if i % 2 == 0 { a[i / 2] } else { b[i / 2] }).collect()
}

/// Each number as how far it is from the one to its left, its high bytes together; of a float only three are kept.
fn pxr24(p: &Plan, v: &[u8], w: usize, h: usize) -> Option<Vec<u8>> {
    let (mut r, mut out) = (Read(v), Vec::new());
    for _ in 0..h {
        for c in &p.channels {
            let (n, up) = match c.kind { Kind::Half => (2, 0), Kind::Float => (3, 8), Kind::Whole => (4, 0) };
            let part = r.some(n * w)?;
            let mut now = 0u32;
            for x in 0..w {
                now = now.wrapping_add((0..n).fold(0u32, |a, k| a << 8 | part[k * w + x] as u32) << up);
                out.extend_from_slice(&now.to_le_bytes()[..c.kind.bytes()]);
            }
        }
    }
    Some(out)
}

// ------------------------------------------------------------------ PIZ

/// Few numbers instead of many, waves over them, and the most common ones in the fewest bits.
fn piz(p: &Plan, data: &[u8], w: usize, h: usize) -> Option<Vec<u8>> {
    let mut r = Read(data);
    let (low, high) = (r.u16()? as usize, r.u16()? as usize);
    let mut there = [0u8; 8192];
    if low <= high {
        there.get_mut(low..=high)?.copy_from_slice(r.some(high - low + 1)?);
    }
    // 0 is always there.
    let mut names: Vec<u16> = (0..=u16::MAX).filter(|i| *i == 0 || there[*i as usize >> 3] >> (i & 7) & 1 == 1).collect();
    let most = names.len() - 1;
    names.resize(65536, 0);
    let long = r.u32()? as usize;
    let words: usize = p.channels.iter().map(|c| c.kind.bytes() / 2 * w * h).sum();
    let mut v = common(r.some(long)?, words)?;
    let mut at = 0;
    for c in &p.channels {
        let n = c.kind.bytes() / 2;
        for j in 0..n {
            waves(&mut v[at + j..at + n * w * h], [w, h], [n, n * w], most < 1 << 14);
        }
        at += n * w * h;
    }
    // Channel after channel, and wanted line after line.
    let mut out = Vec::with_capacity(words * 2);
    for y in 0..h {
        let mut at = 0;
        for c in &p.channels {
            let n = c.kind.bytes() / 2 * w;
            v[at + y * n..at + (y + 1) * n].iter().for_each(|x| out.extend_from_slice(&names[*x as usize].to_le_bytes()));
            at += n * h;
        }
    }
    Some(out)
}

/// Numbers in as many bits as they are rare (Huffman), the last of them a run of the one before.
fn common(data: &[u8], many: usize) -> Option<Vec<u16>> {
    if data.is_empty() {
        return (many == 0).then(Vec::new);
    }
    let mut r = Read(data);
    let (first, last) = (r.u32()? as usize, r.u32()? as usize);
    r.u32()?;
    let bits = r.u32()? as usize;
    r.u32()?;
    if first > last || last > 65536 {
        return None;
    }
    // How many bits each has, six at a time, with runs of those that have none.
    let mut long = vec![0u8; 65537];
    let mut b = Bits { of: r.0, at: 0 };
    let mut i = first;
    while i <= last {
        let l = b.next(6)?;
        let none = match l { 63 => b.next(8)? as usize + 6, 59..=62 => l as usize - 57, _ => 0 };
        if none == 0 {
            long[i] = l as u8;
        }
        i += none.max(1);
    }
    let from = b.at.div_ceil(8);
    let mut count = [0u64; 59];
    long.iter().for_each(|l| count[*l as usize] += 1);
    let (mut starts, mut c) = ([0u64; 59], 0u64);
    for l in (1..59).rev() {
        (starts[l], c) = (c, (c + count[l]) >> 1);
    }
    // Those of up to so many bits are looked up at once, the few longer ones among those as long.
    const SHORT: usize = 14;
    let mut table = vec![(0u8, 0u32); 1 << SHORT];
    let mut rare: std::collections::HashMap<(u8, u64), u32> = Default::default();
    for (i, l) in long.iter().enumerate().filter(|l| *l.1 > 0) {
        let code = starts[*l as usize];
        starts[*l as usize] += 1;
        if *l as usize <= SHORT {
            let up = SHORT - *l as usize;
            table.get_mut((code << up) as usize..((code + 1) << up) as usize)?.fill((*l, i as u32));
        } else {
            rare.insert((*l, code), i as u32);
        }
    }
    let data = r.0.get(from..)?;
    if bits > data.len() * 8 {
        return None;
    }
    let mut b = Bits { of: data, at: 0 };
    let mut out: Vec<u16> = Vec::with_capacity(many);
    while b.at < bits {
        let (l, s) = table[b.peek(SHORT) as usize];
        let s = if l > 0 { b.at += l as usize; s } else {
            let (l, s) = (SHORT + 1..59).find_map(|l| rare.get(&(l as u8, b.peek(l))).map(|s| (l, *s)))?;
            b.at += l;
            s
        };
        if s as usize == last {
            let (n, v) = (b.next(8)? as usize, *out.last()?);
            out.resize(out.len() + n, v);
        } else {
            out.push(s as u16);
        }
        if out.len() > many {
            return None;
        }
    }
    (out.len() == many).then_some(out)
}

/// Bits, the highest of each byte first.
struct Bits<'a> {
    of: &'a [u8],
    at: usize,
}

impl Bits<'_> {
    /// The next `n`, up to 58, with nothing past the end.
    fn peek(&self, n: usize) -> u64 {
        let first = self.at / 8;
        let v = (0..9).fold(0u128, |a, k| a << 8 | *self.of.get(first + k).unwrap_or(&0) as u128);
        (v >> (72 - self.at % 8 - n)) as u64 & ((1 << n) - 1)
    }

    fn next(&mut self, n: usize) -> Option<u64> {
        let v = self.peek(n);
        self.at += n;
        (self.at <= self.of.len() * 8).then_some(v)
    }
}

/// Undoes the waves (Haar's) of `n` numbers across and down that lie `by` apart, from the widest to the finest.
fn waves(v: &mut [u16], n: [usize; 2], by: [usize; 2], few: bool) {
    let two = |l: u16, h: u16| -> (u16, u16) {
        if few {
            let (l, h) = (l as i16 as i32, h as i16 as i32);
            let a = l + (h & 1) + (h >> 1);
            (a as u16, (a - h) as u16)
        } else {
            let b = l.wrapping_sub(h >> 1);
            (h.wrapping_add(b).wrapping_sub(0x8000), b)
        }
    };
    let least = n[0].min(n[1]);
    let mut p = if least == 0 { 0 } else { 1 << least.ilog2() };
    while p > 1 {
        let half = p / 2;
        let (dx, dy) = (by[0] * half, by[1] * half);
        let ends = |n: usize| (0..n / p).map(|i| i * p);
        for y in ends(n[1]) {
            for x in ends(n[0]) {
                let i = x * by[0] + y * by[1];
                let (a, c) = two(v[i], v[i + dy]);
                let (b, d) = two(v[i + dx], v[i + dx + dy]);
                (v[i], v[i + dx]) = two(a, b);
                (v[i + dy], v[i + dx + dy]) = two(c, d);
            }
            if n[0] & half > 0 {
                let i = n[0] / p * p * by[0] + y * by[1];
                (v[i], v[i + dy]) = two(v[i], v[i + dy]);
            }
        }
        if n[1] & half > 0 {
            for x in ends(n[0]) {
                let i = x * by[0] + n[1] / p * p * by[1];
                (v[i], v[i + dx]) = two(v[i], v[i + dx]);
            }
        }
        p = half;
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn file(name: &str) -> Vec<u8> {
        std::fs::read(format!("{}/tests/exr/{name}.exr", env!("CARGO_MANIFEST_DIR"))).unwrap()
    }

    /// The same picture as Blender and OpenEXR's own tools wrote it, in each way it is packed, in lines and in tiles.
    #[test]
    fn each_kind_gives_the_picture_it_was_made_from() {
        for (name, off) in [("none16", 1e-3), ("rle16", 1e-3), ("zips32", 0.), ("zip16", 1e-3), ("piz16", 1e-3), ("piz32", 0.), ("pxr2432", 1e-4), ("tiled16", 1e-3), ("mips32", 0.)] {
            let (w, h, px) = read(&file(name)).unwrap_or_else(|e| panic!("{name}: {e}"));
            assert_eq!((w, h), (24, 34), "{name}");
            for (i, c) in px.iter().enumerate() {
                let (x, y) = (i % w, i / w);
                let want = [x as f32 / 24., y as f32 / 34. * 4., if (x, y) == (11, 5) { 900. } else { ((x * 7 + y * 13) % 16) as f32 / 16. }];
                assert!((0..3).all(|k| (c[k] - want[k]).abs() <= want[k] * off + 1e-7), "{name} at {x}, {y}: {c:?}, not {want:?}");
            }
        }
    }

    /// One cut short anywhere, or with any byte of it wrong, is an error or another picture, and never a crash.
    #[test]
    fn a_broken_one_is_told_of() {
        for name in ["rle16", "zip16", "piz16", "pxr2432", "tiled16"] {
            let whole = file(name);
            for n in (0..whole.len()).step_by(7) {
                assert!(read(&whole[..n]).is_err(), "{name} cut at {n}");
            }
            for i in 4..whole.len() {
                let mut b = whole.clone();
                b[i] ^= 0x5b;
                let _ = read(&b);
            }
        }
        let mut b = file("zip16");
        let at = b.windows(12).position(|w| w == b"compression\0").unwrap() + 12 + 12 + 4;
        b[at] = 8;
        assert!(read(&b).unwrap_err().contains("DWAA"));
        b[5] = 0x10;
        assert!(read(&b).unwrap_err().contains("several parts"));
    }

    #[test]
    fn half_a_number_is_the_number() {
        for (h, f) in [(0x0000, 0.), (0x3c00, 1.), (0xc000, -2.), (0x7bff, 65504.), (0x0001, 5.960_464_5e-8), (0x03ff, 6.097_555e-5), (0x0400, 6.103_515_6e-5), (0x3555, 0.333_251_95)] {
            assert_eq!(half(h), f, "{h:#x}");
        }
        assert!(half(0x7c00).is_infinite() && half(0x7e00).is_nan());
    }

    #[test]
    fn a_written_picture_reads_back() {
        let px: Vec<V3> = (0..70 * 35).map(|i| [(i % 70) as f32 * 0.31, 3e-6 * (i / 70) as f32, if i % 9 == 0 { 9e4 } else { 0.7 }]).collect();
        let (w, h, back) = read(&write(70, 35, &px)).unwrap();
        assert_eq!((w, h), (70, 35));
        for (a, b) in px.iter().zip(&back) {
            assert!((0..3).all(|k| (a[k].min(65504.) - b[k]).abs() <= a[k] * 1e-3 + 6e-8), "{a:?} {b:?}");
        }
    }
}

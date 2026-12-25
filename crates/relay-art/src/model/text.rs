//! Letters, runes and drawn outlines as flat shapes to give a thickness: two fonts of the open font
//! licence (a serif and a sans), the elder runes by their strokes, and the path of an SVG.

use crate::recipe::Shape;
use manifold_rust::cross_section::CrossSection;
use manifold_rust::linalg::Vec2;

pub type P = [f64; 2];

pub const FONTS: [&str; 3] = ["serif", "sans", "runes"];
const SERIF: &[u8] = include_bytes!("../../assets/fonts/serif.ttf");
const SANS: &[u8] = include_bytes!("../../assets/fonts/sans.ttf");

/// An outline being followed, its curves cut into short straight steps.
struct Pen {
    all: Vec<Vec<P>>,
    at: P,
    /// How far off a curve its steps may lie.
    near: f64,
}

impl Pen {
    fn new(near: f64) -> Pen { Pen { all: Vec::new(), at: [0.; 2], near } }

    fn to(&mut self, p: P) {
        if self.all.is_empty() { self.all.push(vec![self.at]) }
        self.all.last_mut().expect("begun").push(p);
        self.at = p;
    }

    fn start(&mut self, p: P) { self.all.push(vec![p]); self.at = p }

    fn cubic(&mut self, b: P, c: P, d: P) {
        let a = self.at;
        let off = |p: P, q: P, r: P| (p[0] - 2. * q[0] + r[0]).hypot(p[1] - 2. * q[1] + r[1]);
        let n = ((off(a, b, c).max(off(b, c, d)) * 0.75 / self.near).sqrt().ceil() as usize).clamp(1, 64);
        for i in 1..=n {
            let t = i as f64 / n as f64;
            let u = 1. - t;
            self.to(std::array::from_fn(|k| u * u * u * a[k] + 3. * u * u * t * b[k] + 3. * u * t * t * c[k] + t * t * t * d[k]));
        }
    }

    fn quad(&mut self, b: P, c: P) {
        let a = self.at;
        self.cubic(std::array::from_fn(|k| a[k] + (b[k] - a[k]) * 2. / 3.), std::array::from_fn(|k| c[k] + (b[k] - c[k]) * 2. / 3.), c);
    }

    /// An SVG's arc: radii, its turn in degrees, the long way or not, which side, and its end.
    fn arc(&mut self, rx: f64, ry: f64, turn: f64, large: bool, sweep: bool, to: P) {
        let a = self.at;
        let (mut rx, mut ry) = (rx.abs(), ry.abs());
        if rx < 1e-12 || ry < 1e-12 || a == to { return self.to(to) }
        let (s, c) = turn.to_radians().sin_cos();
        let (dx, dy) = ((a[0] - to[0]) / 2., (a[1] - to[1]) / 2.);
        let (x, y) = (c * dx + s * dy, -s * dx + c * dy);
        let l = (x / rx).powi(2) + (y / ry).powi(2);
        if l > 1. { (rx, ry) = (rx * l.sqrt(), ry * l.sqrt()) }
        let k = (((rx * ry).powi(2) - (rx * y).powi(2) - (ry * x).powi(2)) / ((rx * y).powi(2) + (ry * x).powi(2)).max(1e-300)).max(0.).sqrt() * if large == sweep { -1. } else { 1. };
        let (cx, cy) = (k * rx * y / ry, -k * ry * x / rx);
        let mid = [c * cx - s * cy + (a[0] + to[0]) / 2., s * cx + c * cy + (a[1] + to[1]) / 2.];
        let from = ((y - cy) / ry).atan2((x - cx) / rx);
        let mut by = ((-y - cy) / ry).atan2((-x - cx) / rx) - from;
        if sweep && by < 0. { by += std::f64::consts::TAU }
        if !sweep && by > 0. { by -= std::f64::consts::TAU }
        let n = ((by.abs() * (rx.max(ry) / self.near / 8.).sqrt()).ceil() as usize).clamp(2, 128);
        for i in 1..=n {
            let (sn, cs) = (from + by * i as f64 / n as f64).sin_cos();
            let (x, y) = (rx * cs, ry * sn);
            self.to(if i == n { to } else { [mid[0] + c * x - s * y, mid[1] + s * x + c * y] });
        }
    }
}

impl ttf_parser::OutlineBuilder for Pen {
    fn move_to(&mut self, x: f32, y: f32) { self.start([x as f64, y as f64]) }
    fn line_to(&mut self, x: f32, y: f32) { self.to([x as f64, y as f64]) }
    fn quad_to(&mut self, a: f32, b: f32, x: f32, y: f32) { self.quad([a as f64, b as f64], [x as f64, y as f64]) }
    fn curve_to(&mut self, a: f32, b: f32, c: f32, d: f32, x: f32, y: f32) { self.cubic([a as f64, b as f64], [c as f64, d as f64], [x as f64, y as f64]) }
    fn close(&mut self) {}
}

/// Outlines, turned over if they go the wrong way round, as shapes each with its holes.
pub fn regions(mut loops: Vec<Vec<P>>) -> Vec<(Vec<P>, Vec<Vec<P>>)> {
    loops.retain(|l| l.len() > 2 && l.iter().flatten().all(|x| x.is_finite()));
    if loops.iter().map(|l| relay_mesh::tri::signed_area2(l)).sum::<f64>() < 0. { loops.iter_mut().for_each(|l| l.reverse()) }
    let to = |l: &Vec<P>| l.iter().map(|p| Vec2::new(p[0], p[1])).collect::<Vec<_>>();
    CrossSection::new(loops.iter().map(to).collect()).decompose().iter().filter_map(|c| {
        let mut l: Vec<Vec<P>> = c.to_polygons().iter().map(|l| l.iter().map(|p| [p.x, p.y]).collect()).collect();
        l.sort_by(|a, b| relay_mesh::tri::signed_area2(b).total_cmp(&relay_mesh::tri::signed_area2(a)));
        (!l.is_empty()).then(|| (l.remove(0), l))
    }).collect()
}

/// Shapes as slabs `t` thick from z = 0 up, one solid.
pub fn slab(regions: Vec<(Vec<P>, Vec<Vec<P>>)>, t: f64, bev: f64) -> Shape {
    let of: Vec<Shape> = regions.into_iter().map(|(outer, holes)| Shape::Sheet { outer, holes, t, bev, seg: 1 }).collect();
    if of.len() == 1 { return of.into_iter().next().expect("one") }
    let at = (0..of.len() as u32).map(|i| (i, relay_mesh::math::Xf::IDENTITY)).collect();
    super::solid(super::Op::Copies { of, at })
}

/// Glass tubes bent along the outlines, as neon signs are made: `r` thick, their middle `z` off the board, no corner sharper than glass bends.
pub fn tubes(regions: Vec<Letter>, r: f64, z: f64) -> Shape {
    let bent = |l: Vec<P>| -> Option<Shape> {
        let far = |a: P, b: P| (a[0] - b[0]).hypot(a[1] - b[1]);
        let mut p: Vec<P> = Vec::new();
        for q in l { if p.last().is_none_or(|o| far(*o, q) > r * 0.9) { p.push(q) } }
        while p.len() > 1 && far(p[0], p[p.len() - 1]) <= r * 0.9 { p.pop(); }
        if p.len() < 3 { return None }
        let n = p.len();
        let mut pts = Vec::new();
        for i in 0..n {
            let (a, b, c) = (p[(i + n - 1) % n], p[i], p[(i + 1) % n]);
            let (d, e) = (far(a, b), far(b, c));
            let turn = ((b[0] - a[0]) * (c[0] - b[0]) + (b[1] - a[1]) * (c[1] - b[1])) / (d * e);
            if turn > 0.93 { pts.push([b[0], b[1], z]); continue }
            let (f, g) = ((2.4 * r / d).min(0.45), (2.4 * r / e).min(0.45));
            let (s, t) = ([b[0] + (a[0] - b[0]) * f, b[1] + (a[1] - b[1]) * f], [b[0] + (c[0] - b[0]) * g, b[1] + (c[1] - b[1]) * g]);
            for k in 0..=4 { let u = k as f64 / 4.; let [x, y] = [0, 1].map(|k| s[k] * (1. - u) * (1. - u) + 2. * b[k] * u * (1. - u) + t[k] * u * u); pts.push([x, y, z]) }
        }
        let radii = vec![r; pts.len()];
        Some(Shape::Tube { pts, radii, seg: 10, cap: false, closed: true })
    };
    let of: Vec<Shape> = regions.into_iter().flat_map(|(outer, holes)| std::iter::once(outer).chain(holes)).filter_map(bent).collect();
    let at = (0..of.len() as u32).map(|i| (i, relay_mesh::math::Xf::IDENTITY)).collect();
    super::solid(super::Op::Copies { of, at })
}

const FUTHARK: &str = "ᚠᚢᚦᚨᚱᚲᚷᚹᚺᚾᛁᛃᛇᛈᛉᛊᛏᛒᛖᛗᛚᛜᛞᛟ";
type Stroke = [f64; 4];
/// Each rune's strokes, in a height of 1.
const RUNES: [&[Stroke]; 24] = [
    &[[0., 0., 0., 1.], [0., 0.42, 0.42, 0.7], [0., 0.68, 0.48, 1.]],
    &[[0., 0., 0., 1.], [0., 1., 0.45, 0.7], [0.45, 0.7, 0.45, 0.]],
    &[[0., 0., 0., 1.], [0., 0.78, 0.38, 0.5], [0.38, 0.5, 0., 0.22]],
    &[[0., 0., 0., 1.], [0., 1., 0.42, 0.74], [0., 0.7, 0.42, 0.44]],
    &[[0., 0., 0., 1.], [0., 1., 0.42, 0.76], [0.42, 0.76, 0., 0.5], [0., 0.5, 0.46, 0.]],
    &[[0.38, 0.82, 0., 0.5], [0., 0.5, 0.38, 0.18]],
    &[[0., 0., 0.62, 1.], [0., 1., 0.62, 0.]],
    &[[0., 0., 0., 1.], [0., 1., 0.4, 0.76], [0.4, 0.76, 0., 0.52]],
    &[[0., 0., 0., 1.], [0.5, 0., 0.5, 1.], [0., 0.66, 0.5, 0.36]],
    &[[0.25, 0., 0.25, 1.], [0., 0.64, 0.5, 0.38]],
    &[[0., 0., 0., 1.]],
    &[[0.32, 0.96, 0., 0.7], [0., 0.7, 0.32, 0.44], [0.2, 0.56, 0.52, 0.3], [0.52, 0.3, 0.2, 0.04]],
    &[[0.26, 0., 0.26, 1.], [0.26, 1., 0.52, 0.78], [0.26, 0., 0., 0.22]],
    &[[0., 0., 0., 1.], [0., 1., 0.24, 0.74], [0.24, 0.74, 0.48, 1.], [0., 0., 0.24, 0.26], [0.24, 0.26, 0.48, 0.]],
    &[[0.32, 0., 0.32, 1.], [0.32, 0.52, 0., 0.96], [0.32, 0.52, 0.64, 0.96]],
    &[[0.4, 1., 0., 0.68], [0., 0.68, 0.4, 0.34], [0.4, 0.34, 0., 0.]],
    &[[0.32, 0., 0.32, 1.], [0.32, 1., 0., 0.7], [0.32, 1., 0.64, 0.7]],
    &[[0., 0., 0., 1.], [0., 1., 0.4, 0.75], [0.4, 0.75, 0., 0.5], [0., 0.5, 0.4, 0.25], [0.4, 0.25, 0., 0.]],
    &[[0., 0., 0., 1.], [0.6, 0., 0.6, 1.], [0., 1., 0.3, 0.7], [0.3, 0.7, 0.6, 1.]],
    &[[0., 0., 0., 1.], [0.6, 0., 0.6, 1.], [0., 1., 0.6, 0.54], [0.6, 1., 0., 0.54]],
    &[[0., 0., 0., 1.], [0., 1., 0.4, 0.7]],
    &[[0.32, 0.84, 0., 0.5], [0., 0.5, 0.32, 0.16], [0.32, 0.16, 0.64, 0.5], [0.64, 0.5, 0.32, 0.84]],
    &[[0., 0., 0., 1.], [0.62, 0., 0.62, 1.], [0., 1., 0.62, 0.], [0., 0., 0.62, 1.]],
    &[[0.3, 1., 0., 0.66], [0.3, 1., 0.6, 0.66], [0., 0.66, 0.6, 0.], [0.6, 0.66, 0., 0.]],
];

/// The runes a text is written in: runes as they are, letters by their sound.
fn runes(text: &str) -> Vec<Option<usize>> {
    let c: Vec<char> = text.to_lowercase().chars().collect();
    let mut out = Vec::new();
    let mut i = 0;
    while i < c.len() {
        if let Some(k) = FUTHARK.chars().position(|r| r == c[i]) { out.push(Some(k)); i += 1; continue }
        let two = |a: char, b: char| c[i] == a && c.get(i + 1) == Some(&b);
        if two('t', 'h') { out.push(Some(2)); i += 2; continue }
        if two('n', 'g') { out.push(Some(21)); i += 2; continue }
        out.push(match c[i] {
            'f' => Some(0), 'u' | 'ü' => Some(1), 'þ' => Some(2), 'a' | 'ä' | 'å' => Some(3), 'r' => Some(4), 'k' | 'c' | 'q' => Some(5), 'g' => Some(6), 'w' | 'v' => Some(7), 'h' => Some(8),
            'n' => Some(9), 'i' => Some(10), 'j' | 'y' => Some(11), 'ï' => Some(12), 'p' => Some(13), 'z' | 'x' => Some(14), 's' => Some(15), 't' => Some(16), 'b' => Some(17), 'e' => Some(18),
            'm' => Some(19), 'l' => Some(20), 'd' | 'ð' => Some(22), 'o' | 'ö' | 'ø' => Some(23), _ => None,
        });
        i += 1;
    }
    out
}

/// About y = 0 by the height of its capitals, so that a full stop stays low and a Q's tail hangs out.
pub fn middle(mut l: Vec<Letter>, size: f64) -> Vec<Letter> {
    l.iter_mut().for_each(|(o, h)| o.iter_mut().chain(h.iter_mut().flatten()).for_each(|p| p[1] -= size / 2.));
    l
}

/// An outline and the holes in it.
pub type Letter = (Vec<P>, Vec<Vec<P>>);

/// A text's outlines, capitals `size` high; `align` 0 starts at x = 0, 0.5 is about it, 1 ends there. The first line stands on y = 0.
pub fn text(text: &str, size: f64, font: &str, spacing: f64, align: f64, wide: f64) -> Result<Vec<Letter>, String> {
    let mut all: Vec<Vec<P>> = Vec::new();
    let mut put = |line: Vec<Vec<P>>, end: f64, row: usize, high: f64| all.extend(line.into_iter().map(|l| l.into_iter().map(|p| [p[0] - end * align, p[1] - row as f64 * high]).collect()));
    if font == "runes" {
        for (row, l) in text.lines().enumerate() {
            let (mut x, mut line) = (0., Vec::new());
            let w = size * wide;
            for r in runes(l) {
                let Some(r) = r else { x += size * 0.4 * spacing; continue };
                let far = RUNES[r].iter().flat_map(|s| [s[0], s[2]]).fold(0., f64::max) * size;
                for s in RUNES[r] {
                    let (a, b) = ([x + s[0] * size, s[1] * size], [x + s[2] * size, s[3] * size]);
                    let l = (b[0] - a[0]).hypot(b[1] - a[1]).max(1e-12);
                    let d = [(b[0] - a[0]) / l * w / 2., (b[1] - a[1]) / l * w / 2.];
                    let (a, b) = ([a[0] - d[0], a[1] - d[1]], [b[0] + d[0], b[1] + d[1]]);
                    line.push(vec![[a[0] + d[1], a[1] - d[0]], [b[0] + d[1], b[1] - d[0]], [b[0] - d[1], b[1] + d[0]], [a[0] - d[1], a[1] + d[0]]]);
                }
                x += far + size * 0.3 * spacing;
            }
            put(line, (x - size * 0.3 * spacing).max(0.), row, size * 1.5);
        }
    } else {
        let face = ttf_parser::Face::parse(if font == "sans" { SANS } else { SERIF }, 0).map_err(|e| e.to_string())?;
        let cap = face.capital_height().unwrap_or(700).max(1) as f64;
        let k = size / cap;
        for (row, l) in text.lines().enumerate() {
            let (mut x, mut line) = (0., Vec::new());
            for c in l.chars() {
                let Some(g) = face.glyph_index(c) else { return Err(format!("the {font} font has no {c:?}; it has the letters of western Europe{}", if FUTHARK.contains(c) { ", and font=\"runes\" the runes" } else { "" })) };
                let mut pen = Pen::new(cap * 0.004);
                face.outline_glyph(g, &mut pen);
                line.extend(pen.all.into_iter().map(|l| l.into_iter().map(|p| [x + p[0] * k, p[1] * k]).collect::<Vec<P>>()));
                x += face.glyph_hor_advance(g).unwrap_or(500) as f64 * k + size * 0.05 * (spacing - 1.) * 2.;
            }
            put(line, x, row, size * 1.7);
        }
        // A font's outlines go clockwise.
        if all.iter().map(|l| relay_mesh::tri::signed_area2(l)).sum::<f64>() < 0. { all.iter_mut().for_each(|l| l.reverse()) }
    }
    let out = regions(all);
    if out.is_empty() { return Err("there is nothing to write".into()) }
    Ok(out)
}

/// An SVG path's outlines, up being up, `size` along the longer side when asked, about the middle.
pub fn svg(d: &str, size: Option<f64>) -> Result<Vec<Vec<P>>, String> {
    let near = {
        // The scale of its numbers tells how fine its curves are to be.
        let most = d.split(|c: char| !(c.is_ascii_digit() || c == '.')).filter_map(|x| x.parse::<f64>().ok()).fold(1e-9, f64::max);
        most * 1e-3
    };
    let mut pen = Pen::new(near);
    let b = d.as_bytes();
    let mut i = 0;
    let bad = |i: usize, what: &str| format!("the path goes wrong at character {i} ({what}): {:?}", &d[d.floor_char_boundary(i.saturating_sub(8))..d.ceil_char_boundary((i + 8).min(d.len()))]);
    let skip = |i: &mut usize| while *i < b.len() && (b[*i].is_ascii_whitespace() || b[*i] == b',') { *i += 1 };
    let number = |i: &mut usize| -> Option<f64> {
        skip(i);
        let from = *i;
        if *i < b.len() && (b[*i] == b'-' || b[*i] == b'+') { *i += 1 }
        let mut dot = false;
        while *i < b.len() && (b[*i].is_ascii_digit() || (b[*i] == b'.' && !dot)) { dot |= b[*i] == b'.'; *i += 1 }
        if *i < b.len() && (b[*i] == b'e' || b[*i] == b'E') { *i += 1; if *i < b.len() && (b[*i] == b'-' || b[*i] == b'+') { *i += 1 } while *i < b.len() && b[*i].is_ascii_digit() { *i += 1 } }
        d[from..*i].parse().ok()
    };
    let flag = |i: &mut usize| -> Option<bool> { skip(i); let c = *b.get(*i)?; *i += 1; match c { b'0' => Some(false), b'1' => Some(true), _ => None } };
    let (mut cmd, mut start, mut hand): (u8, P, Option<(u8, P)>) = (0, [0.; 2], None);
    loop {
        skip(&mut i);
        if i >= b.len() { break }
        if b[i].is_ascii_alphabetic() { cmd = b[i]; i += 1 } else if cmd == 0 || matches!(cmd, b'z' | b'Z') { return Err(bad(i, "a letter such as M or L should come first")) }
        let from = if cmd.is_ascii_lowercase() { pen.at } else { [0.; 2] };
        let at = i;
        let mut n = |c: usize| number(&mut i).map(|x| x + from[c]).ok_or_else(|| bad(at, "a number is missing"));
        let was = hand.take();
        match cmd.to_ascii_uppercase() {
            b'M' => { let p = [n(0)?, n(1)?]; pen.start(p); start = p; cmd = if cmd == b'm' { b'l' } else { b'L' } }
            b'L' => { let p = [n(0)?, n(1)?]; pen.to(p) }
            b'H' => { let p = [n(0)?, pen.at[1]]; pen.to(p) }
            b'V' => { let p = [pen.at[0], n(1)?]; pen.to(p) }
            b'C' => { let (p, q, r) = ([n(0)?, n(1)?], [n(0)?, n(1)?], [n(0)?, n(1)?]); pen.cubic(p, q, r); hand = Some((b'C', q)) }
            b'S' => { let p = match was { Some((b'C', h)) => [2. * pen.at[0] - h[0], 2. * pen.at[1] - h[1]], _ => pen.at }; let (q, r) = ([n(0)?, n(1)?], [n(0)?, n(1)?]); pen.cubic(p, q, r); hand = Some((b'C', q)) }
            b'Q' => { let (p, q) = ([n(0)?, n(1)?], [n(0)?, n(1)?]); pen.quad(p, q); hand = Some((b'Q', p)) }
            b'T' => { let p = match was { Some((b'Q', h)) => [2. * pen.at[0] - h[0], 2. * pen.at[1] - h[1]], _ => pen.at }; let q = [n(0)?, n(1)?]; pen.quad(p, q); hand = Some((b'Q', p)) }
            b'A' => {
                let what = || bad(at, "an arc is rx ry turn large sweep x y");
                let (rx, ry, t) = (number(&mut i).ok_or_else(what)?, number(&mut i).ok_or_else(what)?, number(&mut i).ok_or_else(what)?);
                let (l, s) = (flag(&mut i).ok_or_else(what)?, flag(&mut i).ok_or_else(what)?);
                let p = [number(&mut i).ok_or_else(what)? + from[0], number(&mut i).ok_or_else(what)? + from[1]];
                pen.arc(rx, ry, t, l, s, p);
            }
            b'Z' => { pen.at = start }
            c => return Err(bad(at, &format!("{:?} is no command of a path", c as char))),
        }
    }
    let mut out: Vec<Vec<P>> = pen.all.into_iter().filter(|l| l.len() > 2).map(|l| l.into_iter().map(|p| [p[0], -p[1]]).collect()).collect();
    if out.is_empty() { return Err("the path has no outline of three points or more".into()) }
    if let Some(s) = size {
        let (lo, hi) = out.iter().flatten().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
        let k = s / (hi[0] - lo[0]).max(hi[1] - lo[1]).max(1e-12);
        out.iter_mut().flatten().for_each(|p| *p = std::array::from_fn(|c| (p[c] - (lo[c] + hi[c]) / 2.) * k));
    }
    Ok(out)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn an_svg_path_is_read() {
        let area = |d: &str| svg(d, None).unwrap().iter().map(|l| relay_mesh::tri::signed_area2(l).abs() / 2.).sum::<f64>();
        assert!((area("M0 0h10v10H0z") - 100.).abs() < 1e-9);
        assert!((area("M0,0 10,0 10,10 0,10Z") - 100.).abs() < 1e-9);
        assert!((area("M-5 0a5 5 0 1 0 10 0a5 5 0 1 0-10 0") - 78.54).abs() < 0.3);
        assert!((area("M0 0C0 5.523 4.477 10 10 10L10 0Z") - 78.54).abs() < 0.3);
        assert!(svg("L", None).is_err() && svg("M0 0 L 1", None).is_err() && svg("", None).is_err() && svg("M0 0é", None).is_err());
    }

    #[test]
    fn letters_have_their_holes() {
        let r = text("Bo i", 0.1, "serif", 1., 0., 0.12).unwrap();
        assert_eq!(r.len(), 4, "B, o, and i with its dot");
        assert_eq!(r.iter().map(|r| r.1.len()).sum::<usize>(), 3);
        assert!(text("ᚠuthark", 0.1, "runes", 1., 0.5, 0.12).unwrap().len() >= 6);
        assert!(text("字", 0.1, "sans", 1., 0., 0.1).is_err() && text(" ", 0.1, "sans", 1., 0., 0.1).is_err());
    }
}

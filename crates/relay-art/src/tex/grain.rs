//! What a painted picture is too coarse for: the last millimetre. A library of fine tiles, one or
//! more for each ready material, laid over every painted set by true metres; and for each set one
//! small picture ([`Kind::Grain`](super::Kind::Grain)) that says which of them lies where, and which
//! way its grain runs. The tiles are drawn by code, the same bytes always, and a game holds them
//! once for all its models ([`tile_png`]). A tile's numbers are middling everywhere, so from afar it
//! is not there: its smaller copies are flat.
//!
//! A pixel of the set's picture is four bytes:
//!   red    a tile's number (six bits), over them the two high bits of the size step
//!   green  the number of the tile that lies over the first, and the step's two low bits
//!   blue   the way the grain runs, 0 to 255 over half a turn, from u towards v (v goes down)
//!   alpha  255 where only the first lies, 1 where only the other
//! 0 is no tile. The step `s` is how much closer the pixels lie here than in the whole set, times
//! how large the stuff was asked to be: 2 to the ((s - 8) / 4).

mod plot;
mod tiles;

use super::bake::NONE;
use super::field::Frame;
use plot::Plot;
use rayon::prelude::*;
use relay_mesh::math::{dot, V3};
use relay_mesh::Mesh;
use std::sync::OnceLock;

/// Pixels a tile's side.
pub const SIDE: usize = 512;
/// Said in every file that uses the tiles. A tile keeps its number for ever; new ones go to the end. One
/// more when any of them is drawn otherwise: a game with the older ones is given the new.
pub const LIBRARY: u32 = 9;
/// A pixel wider than this, in metres, sees nothing of any tile.
pub const LOST: f32 = 0.006;

/// Which way a tile's grain is laid on a piece.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Run {
    /// Along the part, as wood grows.
    Part,
    /// Along the piece it is cut from: cloth, and metal that was drawn or ground.
    Piece,
    /// It has none.
    Any,
}

pub struct Tile {
    pub name: &'static str,
    /// Millimetres of its picture, along the grain and across it.
    pub size: [f32; 2],
    pub run: Run,
    draw: fn(&mut Plot),
}

const fn t(name: &'static str, size: [f32; 2], run: Run, draw: fn(&mut Plot)) -> Tile {
    Tile { name, size, run, draw }
}

/// Where what is under a coat is looked for, in pixels.
const BESIDE: [[i32; 2]; 17] = [[0, 0], [5, 0], [-5, 0], [0, 5], [0, -5], [14, 14], [-14, 14], [14, -14], [-14, -14], [40, 0], [-40, 0], [0, 40], [0, -40], [80, 80], [-80, 80], [80, -80], [-80, -80]];

/// All there are. The number of one is its place here and one more.
pub const TILES: [Tile; 53] = [
    t("oak", [110., 50.], Run::Part, tiles::oak),
    t("finewood", [80., 40.], Run::Part, tiles::fine_wood),
    t("pine", [120., 50.], Run::Part, tiles::pine),
    t("weathered", [110., 55.], Run::Part, tiles::weathered_wood),
    t("endgrain", [45., 45.], Run::Any, tiles::endgrain),
    t("bark", [90., 60.], Run::Part, tiles::bark),
    t("brushed", [100., 50.], Run::Piece, tiles::brushed),
    t("polished", [60., 60.], Run::Any, tiles::polished),
    t("forged", [60., 60.], Run::Any, tiles::forged),
    t("cast", [60., 60.], Run::Any, tiles::cast),
    t("tarnish", [60., 60.], Run::Any, tiles::tarnish),
    t("rust", [45., 45.], Run::Any, tiles::rust),
    t("verdigris", [45., 45.], Run::Any, tiles::verdigris),
    t("leather", [60., 60.], Run::Piece, tiles::leather),
    t("suede", [40., 40.], Run::Any, tiles::suede),
    t("linen", [44., 44.], Run::Piece, tiles::linen),
    t("cotton", [32., 32.], Run::Piece, tiles::cotton),
    t("canvas", [35., 35.], Run::Piece, tiles::canvas),
    t("twill", [42., 42.], Run::Piece, tiles::twill),
    t("denim", [45., 45.], Run::Piece, tiles::denim),
    t("wool", [44., 44.], Run::Piece, tiles::wool),
    t("felt", [50., 50.], Run::Any, tiles::felt),
    t("satin", [32., 32.], Run::Piece, tiles::satin),
    t("velvet", [40., 40.], Run::Piece, tiles::velvet),
    t("knit", [50., 48.], Run::Piece, tiles::knit),
    t("rope", [80., 40.], Run::Part, tiles::rope),
    t("hair", [90., 40.], Run::Part, tiles::hair),
    t("skin", [40., 40.], Run::Any, tiles::skin),
    t("bone", [70., 45.], Run::Part, tiles::bone),
    t("leaf", [40., 40.], Run::Any, tiles::leaf),
    t("moss", [50., 50.], Run::Any, tiles::moss),
    t("limestone", [60., 60.], Run::Any, tiles::limestone),
    t("sandstone", [50., 50.], Run::Any, tiles::sandstone),
    t("granite", [60., 60.], Run::Any, tiles::granite),
    t("marble", [60., 60.], Run::Any, tiles::marble),
    t("slate", [80., 60.], Run::Part, tiles::slate),
    t("concrete", [70., 70.], Run::Any, tiles::concrete),
    t("plaster", [80., 60.], Run::Any, tiles::plaster),
    t("brick", [70., 60.], Run::Part, tiles::brick),
    t("earth", [60., 60.], Run::Any, tiles::earth),
    t("clay", [80., 50.], Run::Any, tiles::clay),
    t("snow", [40., 40.], Run::Any, tiles::snow),
    t("paint", [90., 60.], Run::Piece, tiles::paint),
    t("plastic", [50., 50.], Run::Any, tiles::plastic),
    t("rubber", [50., 50.], Run::Any, tiles::rubber),
    t("wax", [50., 50.], Run::Any, tiles::wax),
    t("glaze", [50., 50.], Run::Any, tiles::glaze),
    t("dirt", [50., 50.], Run::Any, tiles::dirt),
    t("mail", [43.2, 41.6], Run::Piece, tiles::mail),
    t("matted", [20., 20.], Run::Any, tiles::matted),
    t("sprayed", [60., 60.], Run::Any, tiles::sprayed),
    t("silk", [32., 32.], Run::Piece, tiles::silk),
    t("machined", [44., 22.], Run::Piece, tiles::ground),
];

/// The number of a tile by its name; "none" is 0.
pub fn number(name: &str) -> Option<u8> {
    if name == "none" { return Some(0) }
    TILES.iter().position(|t| t.name == name).map(|i| i as u8 + 1)
}

pub fn names() -> Vec<&'static str> {
    TILES.iter().map(|t| t.name).chain(["none"]).collect()
}

/// A tile drawn: its picture and each half as large, down to one pixel.
/// Red and green lean the surface (green up), blue is its tone and alpha its roughness; 128 is nothing.
pub struct Drawn {
    /// Metres along the grain and across.
    pub size: [f32; 2],
    copies: Vec<Vec<[u8; 4]>>,
}

static DRAWN: [OnceLock<Drawn>; TILES.len()] = [const { OnceLock::new() }; TILES.len()];

/// A tile by its number, drawn when it is first asked for.
pub fn drawn(number: u8) -> Option<&'static Drawn> {
    let i = (number as usize).checked_sub(1).filter(|i| *i < TILES.len())?;
    Some(crate::threads::once(&DRAWN[i], || draw(i)))
}

/// Draws those that are not yet, side by side.
pub fn ready(numbers: &[u8]) {
    numbers.par_iter().for_each(|n| { drawn(*n); });
}

fn draw(i: usize) -> Drawn {
    let t = &TILES[i];
    let size = t.size.map(|x| x * plot::MM);
    let mut p = Plot::new(size, 7919 * (i as u32 + 1));
    (t.draw)(&mut p);
    // Nothing broader than an eighth of it stays, or a wall of them would show their edges as a pattern.
    let broad = size[0].min(size[1]) / 8.;
    let (mut h, mut tone, mut rough) = (std::mem::take(&mut p.h), std::mem::take(&mut p.tone), std::mem::take(&mut p.rough));
    for a in [&mut h, &mut tone, &mut rough] { p.fine(a, broad) }
    // As much over the middle as under it, so that from afar it changes nothing.
    for a in [&mut tone, &mut rough] {
        for _ in 0..3 {
            let mid = a.iter().map(|x| x.clamp(-0.49, 0.49) as f64).sum::<f64>() / a.len() as f64;
            a.iter_mut().for_each(|x| *x -= mid as f32);
        }
    }
    let px = p.px();
    let byte = |x: f32, by: f32| (128.5 + x * by).clamp(1., 255.) as u8;
    let lean: Vec<[f32; 2]> = (0..SIDE * SIDE).map(|i| {
        let (x, y) = (i % SIDE, i / SIDE);
        let at = |dx: usize, dy: usize| h[(y + dy) % SIDE * SIDE + (x + dx) % SIDE];
        let lean = [(at(SIDE - 1, 0) - at(1, 0)) / (2. * px[0]), (at(0, 1) - at(0, SIDE - 1)) / (2. * px[1])];
        let l = (1. + lean[0] * lean[0] + lean[1] * lean[1]).sqrt();
        lean.map(|x| x / l)
    }).collect();
    // Steep one way and gentle the other, it would lean as a whole.
    let whole = lean.iter().fold([0f64; 2], |a, l| [a[0] + l[0] as f64, a[1] + l[1] as f64]).map(|x| (x / lean.len() as f64) as f32);
    let first: Vec<[u8; 4]> = lean.iter().enumerate().map(|(i, l)| [byte(l[0] - whole[0], 127.), byte(l[1] - whole[1], 127.), byte(tone[i], 256.), byte(rough[i], 256.)]).collect();
    let mut copies = vec![first];
    let mut n = SIDE;
    while n > 1 {
        let (from, half) = (copies.last().expect("the first is there"), n / 2);
        copies.push((0..half * half).map(|i| {
            let (x, y) = (i % half * 2, i / half * 2);
            std::array::from_fn(|k| ([(0, 0), (1, 0), (0, 1), (1, 1)].map(|(a, b)| from[(y + b) * n + x + a][k] as u32).iter().sum::<u32>() as f32 / 4. + 0.5) as u8)
        }).collect());
        n = half;
    }
    Drawn { size, copies }
}

/// A tile as a file: red and green lean the surface (green up), blue is tone, alpha roughness, 128 nothing.
pub fn tile_png(number: u8) -> Option<Vec<u8>> {
    let d = drawn(number)?;
    Some(super::paint::png(d.copies[0].as_flattened(), SIDE, png::ColorType::Rgba))
}

/// The same drawn again, whatever is there already.
pub fn anew(number: u8) -> Option<Vec<u8>> {
    let i = (number as usize).checked_sub(1).filter(|i| *i < TILES.len())?;
    Some(draw(i).copies.concat().concat())
}

impl Drawn {
    /// It and each half as large, the largest first.
    pub fn copies(&self) -> &[Vec<[u8; 4]>] {
        &self.copies
    }

    /// What it adds at a place, in tiles, seen by a pixel `wide` metres across: how far the surface
    /// leans along the grain and across it (down), tone and roughness, all round 0.
    fn at(&self, p: [f32; 2], wide: f32) -> [f32; 4] {
        let px = (self.size[0] * self.size[1]).sqrt() / SIDE as f32;
        let small = (wide / px).max(1.).log2().min(self.copies.len() as f32 - 1.);
        let (k, t) = (small as usize, small.fract());
        let a = self.pixel(k, p);
        if t < 0.02 { return a }
        let b = self.pixel(k + 1, p);
        std::array::from_fn(|i| a[i] + (b[i] - a[i]) * t)
    }

    fn pixel(&self, copy: usize, p: [f32; 2]) -> [f32; 4] {
        let copy = copy.min(self.copies.len() - 1);
        let (n, c) = (SIDE >> copy, &self.copies[copy]);
        let (x, y) = ((p[0] - p[0].floor()) * n as f32 - 0.5, (p[1] - p[1].floor()) * n as f32 - 0.5);
        let (i, j) = (x.floor(), y.floor());
        let (u, v) = (x - i, y - j);
        let q = |a: i32, b: i32| c[(j as i32 + b).rem_euclid(n as i32) as usize * n + (i as i32 + a).rem_euclid(n as i32) as usize];
        let (a, b, d, e) = (q(0, 0), q(1, 0), q(0, 1), q(1, 1));
        let m: [f32; 4] = std::array::from_fn(|k| (a[k] as f32 * (1. - u) + b[k] as f32 * u) * (1. - v) + (d[k] as f32 * (1. - u) + e[k] as f32 * u) * v - 128.);
        [m[0] / 127., -m[1] / 127., m[2] / 256., m[3] / 256.]
    }
}

// ------------------------------------------------------------------ on a painted set

/// What the tiles add at a place: how far the surface leans, in the frame of its normal map (green
/// up), what its colour is multiplied by, and what goes on its roughness.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Fine {
    pub lean: [f32; 2],
    pub tone: f32,
    pub rough: f32,
    /// The two tiles that lie there, how much of the second, and how near it is seen.
    is: [u8; 2],
    over: f32,
    near: f32,
}

impl Fine {
    /// How much of a place is of one tile, 0 to 1: less from so far off that no tile is seen.
    pub fn share(&self, of: u8) -> f32 {
        self.near * ((1. - self.over) * f32::from(self.is[0] == of) + self.over * f32::from(self.is[1] == of))
    }
}

/// The tiles as they lie on one set.
pub struct Laid {
    side: usize,
    px: Vec<[u8; 4]>,
    /// Metres the whole picture goes across.
    pub metres: f32,
    pub strength: f32,
}

impl std::fmt::Debug for Laid {
    fn fmt(&self, f: &mut std::fmt::Formatter) -> std::fmt::Result {
        write!(f, "Laid({} px, {} m, {})", self.side, self.metres, self.strength)
    }
}

impl Laid {
    /// From the set's picture; the tiles it names are drawn.
    pub fn new(png: &[u8], metres: f32, strength: f32) -> Option<Laid> {
        let (side, px) = pixels(png)?;
        let mut used = [false; 64];
        px.iter().for_each(|p| (used[(p[0] & 63) as usize], used[(p[1] & 63) as usize]) = (true, true));
        ready(&(1..64).filter(|n| used[*n as usize]).collect::<Vec<u8>>());
        Some(Laid { side, px, metres, strength })
    }

    /// How many pixels a side has, and what they say.
    pub fn parts(&self) -> (usize, &[[u8; 4]]) {
        (self.side, &self.px)
    }

    pub fn bytes(&self) -> usize {
        self.px.len() * 4
    }

    /// The number of the tile that lies at a place, from however far it is seen; where that is one of `coats` (a bit each)
    /// what is under it, which shows beside it; 0 for none.
    pub fn number_at(&self, uv: [f32; 2], coats: u64) -> u8 {
        let at = uv.map(|x| (((x - x.floor()) * self.side as f32) as usize).min(self.side - 1));
        for [x, y] in BESIDE {
            let q = [(at[0] as i32 + x).rem_euclid(self.side as i32) as usize, (at[1] as i32 + y).rem_euclid(self.side as i32) as usize];
            let p = self.px[q[1] * self.side + q[0]];
            let two = if p[3] >= 128 { [p[0] & 63, p[1] & 63] } else { [p[1] & 63, p[0] & 63] };
            if let Some(n) = two.into_iter().find(|n| *n > 0 && coats >> n & 1 == 0) { return n }
        }
        0
    }

    /// What is added at a place of the painted picture seen by a pixel `wide` metres across. The
    /// whole of what a renderer needs: the game's material does the same (`import_art.py`, GRAIN).
    pub fn at(&self, uv: [f32; 2], wide: f32) -> Option<Fine> {
        // Fades where a pixel holds more than a tile can show.
        let seen = ((LOST - wide) / (LOST * 0.5)).clamp(0., 1.);
        let much = self.strength * seen;
        if much <= 0. { return None }
        let n = self.side as f32;
        let (x, y) = ((uv[0] - uv[0].floor()) * n, (uv[1] - uv[1].floor()) * n);
        let near = |x: f32| (x as usize).min(self.side - 1);
        let p = self.px[near(y) * self.side + near(x)];
        let (one, two) = (p[0] & 63, p[1] & 63);
        if one | two == 0 { return None }
        // How much of the second lies over the first: softly, between the pixels.
        let over = {
            let (x, y) = (x - 0.5, y - 0.5);
            let (i, j) = (x.floor(), y.floor());
            let (u, v) = (x - i, y - j);
            let q = |a: i32, b: i32| self.px[(j as i32 + b).rem_euclid(self.side as i32) as usize * self.side + (i as i32 + a).rem_euclid(self.side as i32) as usize][3] as f32;
            let a = (q(0, 0) * (1. - u) + q(1, 0) * u) * (1. - v) + (q(0, 1) * (1. - u) + q(1, 1) * u) * v;
            ((255. - a) / 254.).clamp(0., 1.)
        };
        // Metres on the surface, turned the way the grain runs.
        let step = (p[0] >> 6 << 2 | p[1] >> 6) as f32;
        let size = self.metres / ((step - 8.) / 4.).exp2();
        let (s, c) = (p[2] as f32 / 254. * std::f32::consts::PI).sin_cos();
        let m = [uv[0] * size, uv[1] * size];
        let m = [m[0] * c + m[1] * s, m[1] * c - m[0] * s];
        let of = |k: u8| drawn(k).map_or([0.; 4], |t| t.at([m[0] / t.size[0], m[1] / t.size[1]], wide));
        let a = if over < 0.996 { of(one) } else { [0.; 4] };
        let b = if over > 0.004 { of(two) } else { [0.; 4] };
        let g: [f32; 4] = std::array::from_fn(|k| (a[k] + (b[k] - a[k]) * over) * much);
        // Back into the picture's frame; its rows go down, and green goes up.
        Some(Fine { lean: [g[0] * c - g[1] * s, -(g[0] * s + g[1] * c)], tone: 1. + 2. * g[2], rough: g[3], is: [one, two], over, near: seen })
    }
}

/// What has to be said beside the picture: how many metres across it is, how strong its tiles are, and which
/// library their numbers are of.
pub fn words(metres: f32, strength: f32) -> serde_json::Value {
    let round = |x: f32, by: f64| (x as f64 * by).round() / by;
    serde_json::json!({"metres": round(metres, 1e5), "strength": round(strength, 1e3), "library": LIBRARY})
}

/// The picture as a file of its own, with its words in it.
pub fn file(png: &[u8], metres: f32, strength: f32) -> Vec<u8> {
    let Some((side, px)) = pixels(png) else { return png.to_vec() };
    let mut out = Vec::new();
    let mut e = png::Encoder::new(&mut out, side as u32, side as u32);
    e.set_color(png::ColorType::Rgba);
    e.set_depth(png::BitDepth::Eight);
    e.set_compression(png::Compression::Fast);
    e.add_text_chunk("relay_grain".into(), words(metres, strength).to_string()).and_then(|()| e.write_header()?.write_image_data(px.as_flattened())).expect("a picture in memory");
    out
}

/// The set's picture as its four bytes a pixel.
pub fn pixels(png: &[u8]) -> Option<(usize, Vec<[u8; 4]>)> {
    let mut r = png::Decoder::new(std::io::Cursor::new(png)).read_info().ok()?;
    let mut buf = vec![0; r.output_buffer_size()?];
    let i = r.next_frame(&mut buf).ok()?;
    (i.color_type == png::ColorType::Rgba && i.bit_depth == png::BitDepth::Eight && i.width == i.height).then(|| (i.width as usize, buf[..i.buffer_size()].as_chunks::<4>().0.to_vec()))
}

// ------------------------------------------------------------------ painting it

/// How the grain lies on each piece of a layout.
pub struct Runs {
    /// By piece: the way it runs along the part (first), along the piece itself, and along the one solid it is on, as a machine
    /// would go over that; 0 to 255 over half a turn.
    turn: Vec<[u8; 3]>,
    /// By face of wood: whether its grain runs across the rest of its piece's, where one piece is folded round a corner.
    across: Vec<bool>,
    /// By piece: how much closer its pixels lie than in the whole set.
    close: Vec<f32>,
    /// By face: how much the part's long way comes out of it there: 1 where wood was sawn across, and on a turned shoulder some of it.
    end: Vec<f32>,
    /// Where a smooth side was cut to be laid out: that edge in the layout, and the face's third corner.
    cuts: Vec<[[f32; 2]; 3]>,
}

/// `density`: the whole set's pixels a metre; `metres`: metres a pixel on each face.
pub fn runs(m: &Mesh, layout: &super::uv::Layout, frames: &[Frame], planks: &super::planks::Planks, density: f32, metres: &[f32]) -> Runs {
    let count = layout.piece.iter().filter(|p| **p != NONE).max().map_or(0, |p| *p as usize + 1);
    let part = m.u32s("part");
    let (solid, ways_of) = solids(m, layout);
    let mut lies = vec![Lie::default(); count];
    let (mut turn, mut close) = (vec![[[0f64; 2]; 3]; count], vec![(0f64, 0f64); count]);
    let mut box_ = vec![[f32::MAX, f32::MAX, f32::MIN, f32::MIN]; count];
    let mut end = vec![0f32; m.faces()];
    let sawn = |x: f32| { let t = ((x.abs() - 0.62) / 0.30).clamp(0., 1.); t * t * (3. - 2. * t) };
    let mut ways: Vec<Option<[f64; 2]>> = vec![None; m.faces()];
    for f in (0..m.faces()).filter(|f| layout.piece[*f] != NONE) {
        let k = layout.piece[f] as usize;
        let uv = [0, 1, 2].map(|c| layout.uv[f * 3 + c]);
        for u in uv { let b = &mut box_[k]; *b = [b[0].min(u[0]), b[1].min(u[1]), b[2].max(u[0]), b[3].max(u[1])] }
        let area = m.face_area(f) as f64;
        close[k].0 += area;
        close[k].1 += area * (1. / metres[f].max(1e-9) / density.max(1e-9)) as f64;
        lies[k].add(m, f, uv, area, solid[f]);
        let Some(axes) = frames.get(part.map_or(0, |p| p[f] as usize)).map(|f| f.axes) else { continue };
        let v = m.face_verts(f);
        let v = [0, 1, 2].map(|k| m.positions[v[k] as usize]);
        let (e, g): (V3, V3) = (std::array::from_fn(|i| v[1][i] - v[0][i]), std::array::from_fn(|i| v[2][i] - v[0][i]));
        let n = relay_mesh::math::unit(relay_mesh::math::cross(e, g));
        end[f] = sawn(dot(n, axes[0]));
        // Wood says itself which way it runs on each side, and where it was sawn across.
        let mut axes = axes;
        let wood = planks.get(f as u32).is_some();
        if let Some(p) = planks.get(f as u32) {
            axes = p.axes_at(std::array::from_fn(|i| (v[0][i] + v[1][i] + v[2][i]) / 3.));
            if p.along(n) == p.axes[1] { axes = [axes[1], axes[2], axes[0]] }
            end[f] = if p.cut { sawn(dot(n, axes[0])) } else { 0. };
        }
        // Where the axis, laid flat on the face, goes in the picture: its shares of two sides there.
        let (d, h) = ([uv[1][0] - uv[0][0], uv[1][1] - uv[0][1]], [uv[2][0] - uv[0][0], uv[2][1] - uv[0][1]]);
        for (i, (axis, turn)) in axes.iter().zip(&mut turn[k]).enumerate() {
            let (ee, eg, gg, ea, ga) = (dot(e, e), dot(e, g), dot(g, g), dot(e, *axis), dot(g, *axis));
            let det = ee * gg - eg * eg;
            if det <= 1e-20 { continue }
            let (a, b) = ((ea * gg - ga * eg) / det, (ga * ee - ea * eg) / det);
            // In the picture v goes down, in the layout up.
            let (x, y) = ((a * d[0] + b * h[0]) as f64, -(a * d[1] + b * h[1]) as f64);
            let l = x * x + y * y;
            if l < 1e-18 { continue }
            if wood && i == 0 { ways[f] = Some([(x * x - y * y) / l, 2. * x * y / l]) }
            // Twice the angle: a way and its opposite are one grain.
            let w = area * (1. - dot(n, *axis).powi(2) as f64).max(0.);
            turn[0] += w * (x * x - y * y) / l;
            turn[1] += w * 2. * x * y / l;
        }
    }
    // Twice the angle again: a quarter turn is the opposite way.
    let across = ways.iter().enumerate().map(|(f, w)| w.is_some_and(|w| { let t = turn[layout.piece[f] as usize][0]; let l = t[0].hypot(t[1]); l > 1e-20 && (w[0] * t[0] + w[1] * t[1]) / l < -0.5 })).collect();
    let byte = |a: f64| ((a / std::f64::consts::PI).rem_euclid(1.) * 254. + 0.5) as u8 % 254;
    Runs {
        turn: turn.iter().zip(&box_).zip(&close).zip(&lies).map(|(((t, b), (area, _)), lie)| {
            let long = |t: &[f64; 2]| t[0].hypot(t[1]) / area.max(1e-20);
            let of = |t: &[f64; 2]| byte(0.5 * t[1].atan2(t[0]));
            let part = if long(&t[0]) > 1e-9 { of(&t[0]) } else { 0 };
            // Cloth, leather and brushed metal follow the part as well, so that a piece goes on as the one beside it; on a
            // cap, which the long way comes out of on every side, one of the others.
            let best = if long(&t[0]) > 0.45 { Some(&t[0]) } else { t.iter().max_by(|a, b| long(a).total_cmp(&long(b))).filter(|t| long(t) > 0.1) };
            let piece = best.map_or(if b[3] - b[1] > (b[2] - b[0]) * 1.02 { 127 } else { 0 }, of);
            [part, piece, lie.way(&ways_of).map_or(piece, byte)]
        }).collect(),
        across,
        close: close.iter().map(|(a, d)| if *a > 0. { (d / a) as f32 } else { 1. }).collect(),
        end,
        cuts: cuts(m, layout),
    }
}

/// A solid smaller than this, in metres, was finished by itself: no two screws' heads have their lines the same way.
const SMALL: f32 = 0.013;
/// So near one of the model's own ways, a solid's long way is that one: what is cut out of it does not turn the machine it is on.
const SQUARE: f32 = 0.90;

/// Which solid each face is of (what hangs together, however many of them one part is), and for each the ways a machine goes
/// over it, the first one first. One that is small has its own.
fn solids(m: &Mesh, layout: &super::uv::Layout) -> (Vec<u32>, Vec<Result<[V3; 3], f64>>) {
    // By place, not by number: a hard edge may have its points twice.
    let mut ids: std::collections::HashMap<[u32; 3], u32> = std::collections::HashMap::with_capacity(m.positions.len());
    let at: Vec<u32> = m.positions.iter().map(|p| { let n = ids.len() as u32; *ids.entry(p.map(|x| (x + 0.).to_bits())).or_insert(n) }).collect();
    let mut up: Vec<u32> = (0..ids.len() as u32).collect();
    fn root(up: &mut [u32], mut x: u32) -> u32 { while up[x as usize] != x { up[x as usize] = up[up[x as usize] as usize]; x = up[x as usize] } x }
    for f in 0..m.faces() { let v = m.face_verts(f); for k in 1..v.len() { let (a, b) = (root(&mut up, at[v[0] as usize]), root(&mut up, at[v[k] as usize])); up[a.max(b) as usize] = a.min(b) } }
    let mut number = vec![NONE; ids.len()];
    let (mut of, mut sums): (Vec<u32>, Vec<Spread>) = (vec![NONE; m.faces()], Vec::new());
    for f in (0..m.faces()).filter(|f| layout.piece[*f] != NONE) {
        let v = m.face_verts(f);
        let r = root(&mut up, at[v[0] as usize]) as usize;
        if number[r] == NONE { number[r] = sums.len() as u32; sums.push(Spread::default()) }
        of[f] = number[r];
        sums[number[r] as usize].add([0, 1, 2].map(|k| m.positions[v[k] as usize]), m.face_area(f) as f64);
    }
    let ways = sums.iter().enumerate().map(|(i, s)| {
        if s.long() < SMALL { return Err(super::noise::unit(super::noise::hash(i as i32, 17, 3, 91)) as f64 * std::f64::consts::PI) }
        let (mut axes, stretch) = s.ways();
        // Twice as long as broad or less, or nearly along one of the model's ways: along that.
        let k = (0..3).max_by(|a, b| axes[0][*a].abs().total_cmp(&axes[0][*b].abs())).unwrap_or(0);
        if axes[0][k].abs() > SQUARE || stretch < 4. {
            axes = [0, 1, 2].map(|i| std::array::from_fn(|x| f32::from(x == (k + i) % 3)));
        }
        Ok(axes)
    }).collect();
    (of, ways)
}

/// How a surface lies about its middle.
#[derive(Clone, Copy)]
struct Spread { w: f64, at: [f64; 3], by: [f64; 6], lo: V3, hi: V3 }

impl Default for Spread { fn default() -> Spread { Spread { w: 0., at: [0.; 3], by: [0.; 6], lo: [f32::MAX; 3], hi: [f32::MIN; 3] } } }

impl Spread {
    fn add(&mut self, t: [V3; 3], area: f64) {
        for k in 0..3 {
            let p: [f64; 3] = std::array::from_fn(|i| (t[k][i] as f64 + t[(k + 1) % 3][i] as f64) / 2.);
            let w = area / 3.;
            self.w += w;
            for i in 0..3 { self.at[i] += w * p[i]; self.lo[i] = self.lo[i].min(t[k][i]); self.hi[i] = self.hi[i].max(t[k][i]) }
            for (i, (x, y)) in [(0, 0), (1, 1), (2, 2), (0, 1), (0, 2), (1, 2)].into_iter().enumerate() { self.by[i] += w * p[x] * p[y] }
        }
    }

    fn long(&self) -> f32 { (0..3).map(|i| self.hi[i] - self.lo[i]).fold(0., f32::max) }

    /// Its three ways, the longest first, and how many times as wide it lies along that as along the next (as squares).
    fn ways(&self) -> ([V3; 3], f64) {
        let w = self.w.max(1e-20);
        let at = self.at.map(|x| x / w);
        let c = |k: usize, x: usize, y: usize| self.by[k] / w - at[x] * at[y];
        let m = [[c(0, 0, 0), c(3, 0, 1), c(4, 0, 2)], [c(3, 0, 1), c(1, 1, 1), c(5, 1, 2)], [c(4, 0, 2), c(5, 1, 2), c(2, 2, 2)]];
        let axes = super::paint::ways(m);
        let along = |a: V3| (0..3).flat_map(|i| (0..3).map(move |j| (i, j))).map(|(i, j)| m[i][j] * a[i] as f64 * a[j] as f64).sum::<f64>();
        (axes, along(axes[0]) / along(axes[1]).max(1e-20))
    }
}

/// How one piece of a layout lies in the picture and on its solid.
#[derive(Clone, Copy, Default)]
struct Lie { area: f64, at: [f64; 2], by: [f64; 3], solid: Option<u32>, turn: [[[f64; 2]; 3]; 3] }

impl Lie {
    fn add(&mut self, m: &Mesh, f: usize, uv: [[f32; 2]; 3], area: f64, solid: u32) {
        self.solid = Some(solid);
        self.area += area;
        for k in 0..3 {
            // v goes down in the picture.
            let p = [0, 1].map(|i| (uv[k][i] as f64 + uv[(k + 1) % 3][i] as f64) / 2. * if i == 1 { -1. } else { 1. });
            let w = area / 3.;
            (0..2).for_each(|i| self.at[i] += w * p[i]);
            for (i, (x, y)) in [(0, 0), (1, 1), (0, 1)].into_iter().enumerate() { self.by[i] += w * p[x] * p[y] }
        }
        // Where each of the model's own ways goes in the picture, as products of two: any other way is a sum of them.
        let v = m.face_verts(f);
        let v = [0, 1, 2].map(|k| m.positions[v[k] as usize]);
        let (e, g): (V3, V3) = (std::array::from_fn(|i| v[1][i] - v[0][i]), std::array::from_fn(|i| v[2][i] - v[0][i]));
        let (d, h) = ([uv[1][0] - uv[0][0], uv[1][1] - uv[0][1]], [uv[2][0] - uv[0][0], uv[2][1] - uv[0][1]]);
        let (ee, eg, gg) = (dot(e, e) as f64, dot(e, g) as f64, dot(g, g) as f64);
        let det = ee * gg - eg * eg;
        if det <= 1e-24 { return }
        let to: [[f64; 2]; 3] = std::array::from_fn(|i| {
            let (ea, ga) = (e[i] as f64, g[i] as f64);
            let (a, b) = ((ea * gg - ga * eg) / det, (ga * ee - ea * eg) / det);
            [a * d[0] as f64 + b * h[0] as f64, -(a * d[1] as f64 + b * h[1] as f64)]
        });
        let l = to.iter().flatten().map(|x| x * x).sum::<f64>().max(1e-30);
        for i in 0..3 { for j in 0..3 {
            self.turn[i][j][0] += area * (to[i][0] * to[j][0] - to[i][1] * to[j][1]) / l;
            self.turn[i][j][1] += area * (to[i][0] * to[j][1] + to[i][1] * to[j][0]) / l;
        } }
    }

    /// The way its lines go, an angle in the picture: down a strip, else along its solid; of one that is small, its own.
    fn way(&self, solids: &[Result<[V3; 3], f64>]) -> Option<f64> {
        let axes = match solids.get(self.solid? as usize)? { Err(own) => return Some(*own), Ok(a) => a };
        let w = self.area.max(1e-20);
        let at = self.at.map(|x| x / w);
        let (a, b, c) = (self.by[0] / w - at[0] * at[0], self.by[1] / w - at[1] * at[1], self.by[2] / w - at[0] * at[1]);
        let (mid, off) = ((a + b) / 2., ((a - b) / 2.).hypot(c));
        // Four times as long as broad: the band of a guard, a rim, a rib. A belt goes round it.
        if mid + off > 16. * (mid - off).max(1e-20) { return Some(0.5 * (2. * c).atan2(a - b)) }
        axes.iter().find_map(|x| {
            let t: [f64; 2] = std::array::from_fn(|k| (0..3).flat_map(|i| (0..3).map(move |j| (i, j))).map(|(i, j)| self.turn[i][j][k] * x[i] as f64 * x[j] as f64).sum());
            (t[0].hypot(t[1]) / w > 0.12).then(|| 0.5 * t[1].atan2(t[0]))
        })
    }
}

fn cuts(m: &Mesh, layout: &super::uv::Layout) -> Vec<[[f32; 2]; 3]> {
    let mat = m.u32s("mat");
    let mut edges: Vec<([u32; 2], u32)> = (0..m.faces()).filter(|f| layout.piece[*f] != NONE).flat_map(|f| {
        let v = m.face_verts(f);
        [0, 1, 2].map(|c| { let (a, b) = (v[c], v[(c + 1) % 3]); ([a.min(b), a.max(b)], (f * 3 + c) as u32) })
    }).collect();
    edges.par_sort_unstable();
    let mut out = Vec::new();
    for two in edges.chunk_by(|a, b| a.0 == b.0).filter(|e| e.len() == 2) {
        let [f, g] = [0, 1].map(|k| two[k].1 as usize / 3);
        if layout.piece[f] == layout.piece[g] || mat.is_some_and(|m| m[f] != m[g]) || dot(m.face_normal(f), m.face_normal(g)) < 0.7 { continue }
        out.extend(two.iter().map(|(_, at)| { let (f, c) = (*at as usize / 3 * 3, *at as usize % 3); [0, 1, 2].map(|k| layout.uv[f + (c + k) % 3]) }));
    }
    out
}

/// Whether a tile is long lines, which a cut through them shows: pores, cells and threads hide one.
fn streaks(t: u8) -> bool {
    TILES.get((t as usize).wrapping_sub(1)).is_some_and(|t| t.run == Run::Part || machined(t))
}

/// Metal gone over by a machine: each solid the way that went over it, however many are one part.
fn machined(t: &Tile) -> bool { matches!(t.name, "brushed" | "machined") }

/// What the coats leave at one looked-at pixel: up to two tiles, and how much of it is the first's.
#[derive(Clone, Copy, Default)]
pub struct Mark {
    pub tile: [u8; 2],
    pub much: u8,
}

impl Mark {
    /// The two that have most of a place.
    pub fn of(all: impl Iterator<Item = (u8, f32)>) -> Mark {
        let mut two = [(0u8, 0f32); 2];
        for a in all {
            if a.1 > two[0].1 { two = [a, two[0]] } else if a.1 > two[1].1 { two[1] = a }
        }
        let sum = two[0].1 + two[1].1;
        Mark { tile: [two[0].0, two[1].0], much: if sum > 0. { (two[0].1 / sum * 255. + 0.5) as u8 } else { 255 } }
    }
}

/// Which pixels are looked at: a quarter of them, four to a pixel of the small picture.
#[inline]
pub fn looked(x: usize) -> bool {
    x % 4 % 2 == 1
}

/// The small picture of a set, four of its pixels to one: `marks` are of the looked-at pixels, half the side.
/// `mats`: which material a face wears, and how large each was asked to be.
#[allow(clippy::too_many_arguments)]
pub fn compose(marks: &[Mark], faces: &[u32], side: usize, runs: &Runs, piece: &[u32], slot: impl Fn(u32) -> (usize, f32) + Sync, margin: usize, tile: bool) -> Vec<u8> {
    let n = side / 4;
    // By material: the tile that lies on most of it is the first everywhere, so that what is said of
    // the other blends without a break.
    let many = |at: usize| faces[(at / (side / 2) * 2 + 1) * side + at % (side / 2) * 2 + 1];
    let mut most: Vec<[u64; 64]> = Vec::new();
    for (at, m) in marks.iter().enumerate() {
        let f = many(at);
        if f == NONE { continue }
        let k = slot(f).0;
        if most.len() <= k { most.resize(k + 1, [0; 64]) }
        most[k][m.tile[0] as usize & 63] += m.much as u64;
        most[k][m.tile[1] as usize & 63] += 255 - m.much as u64;
    }
    let first: Vec<u8> = most.iter().map(|m| (0..64).max_by_key(|i| (m[*i], 63 - i)).unwrap_or(0) as u8).collect();
    let mut on = vec![NONE; n * n];
    let mut out = vec![[0u8, 0, 0, 255]; n * n];
    out.par_chunks_mut(n).zip(on.par_chunks_mut(n)).enumerate().for_each(|(y, (row, on))| {
        for (x, (o, on)) in row.iter_mut().zip(on).enumerate() {
            let four = [(0, 0), (1, 0), (0, 1), (1, 1)].map(|(a, b)| (y * 2 + b) * (side / 2) + x * 2 + a);
            // One piece speaks for a pixel: the one that has most of it.
            let f = four.map(many);
            let Some(best) = (0..4).filter(|i| f[*i] != NONE).max_by_key(|i| (f.iter().filter(|g| **g != NONE && piece[**g as usize] == piece[f[*i] as usize]).count(), 4 - i)) else { continue };
            let face = f[best];
            let own = piece[face as usize] as usize;
            let (k, large) = slot(face);
            let base = first[k];
            let mut sums = [(0u8, 0u32); 8];
            let mut all = 0u32;
            for at in (0..4).filter(|i| f[*i] != NONE && piece[f[*i] as usize] as usize == own).map(|i| four[i]) {
                let m = marks[at];
                for (t, w) in [(m.tile[0], m.much as u32), (m.tile[1], 255 - m.much as u32)] {
                    if w == 0 { continue }
                    all += w;
                    if let Some(s) = sums.iter_mut().find(|s| s.1 == 0 || s.0 == t) { *s = (t, s.1 + w) }
                }
            }
            let own_much = sums.iter().find(|s| s.1 > 0 && s.0 == base).map_or(0, |s| s.1);
            let other = sums.iter().filter(|s| s.1 > 0 && s.0 != base).max_by_key(|s| (s.1, s.0)).map_or(base, |s| s.0);
            let ends = runs.end[face as usize];
            let wood = |t: u8| (1..=4).contains(&t);
            let sawn = |t: u8| if ends > 0.5 && wood(t) { 5 } else { t };
            let turn = runs.turn.get(own).copied().unwrap_or([0; 3]);
            let turn = match TILES.get((base as usize).wrapping_sub(1)) { Some(t) if machined(t) => turn[2], Some(t) if t.run == Run::Part => if runs.across[face as usize] { ((turn[0] as u16 + 127) % 254) as u8 } else { turn[0] }, _ => turn[1] };
            let step = (8. + 4. * (runs.close.get(own).copied().unwrap_or(1.) * large).max(1e-6).log2()).round().clamp(0., 15.) as u8;
            let mut much = if all == 0 { 1. } else { own_much as f32 / all as f32 };
            // Round a turned shoulder threads go over into dots by degrees: a line there is where two pictures meet.
            let (mut base, mut other) = (base, other);
            if wood(base) && ends > 0.02 && (much > 0.6 || wood(other)) { (other, much) = (5, 1. - ends) } else { (base, other) = (sawn(base), sawn(other)) }
            *o = [base | step >> 2 << 6, other | (step & 3) << 6, turn, (1. + 254. * much + 0.5) as u8];
            *on = (y * n + x) as u32;
        }
    });
    if !tile {
        // Every piece begins its tiles anew, so long lines would be cut off where a smooth side was cut: there
        // they fade to nothing within a pixel, and what is painted, which goes on, carries the eye over.
        let mut fade: Vec<usize> = Vec::new();
        for [a, b, c] in &runs.cuts {
            let at = |p: &[f32; 2]| [p[0] * n as f32, (1. - p[1]) * n as f32];
            let (a, b, c) = (at(a), at(b), at(c));
            let (long, into) = ((b[0] - a[0]).hypot(b[1] - a[1]), [c[0] - (a[0] + b[0]) / 2., c[1] - (a[1] + b[1]) / 2.]);
            let into = into.map(|x| x * 0.45 / into[0].hypot(into[1]).max(1e-6));
            let steps = (long * 2.).ceil().max(1.);
            for k in 0..=steps as usize {
                let p = [0, 1].map(|i| a[i] + (b[i] - a[i]) * k as f32 / steps + into[i]);
                let (x, y) = (p[0].max(0.) as usize, p[1].max(0.) as usize);
                if x < n && y < n && on[y * n + x] != NONE { fade.push(y * n + x) }
            }
        }
        fade.sort_unstable();
        fade.dedup();
        for i in fade.iter().copied().filter(|i| streaks(out[*i][0] & 63) && out[*i][3] > 127).collect::<Vec<_>>() {
            let (x, y) = (i % n, i / n);
            let own = out[i];
            // What little else lies beside it would show in the fading.
            for at in (y.saturating_sub(1)..(y + 2).min(n)).flat_map(|y| (x.saturating_sub(1)..(x + 2).min(n)).map(move |x| y * n + x)) {
                let o = &mut out[at];
                if o[3] > 200 && o[0] == own[0] && o[2] == own[2] { o[1] &= 0xC0 }
            }
            out[i][1] &= 0xC0;
            out[i][3] = 1;
        }
        let from = super::paint::spread(&on, n, margin / 4 + 3);
        let had = out.clone();
        out.iter_mut().zip(&from).for_each(|(o, f)| if *f != NONE { *o = had[*f as usize] });
        // Where a pixel holds nothing over its first tile, it says what its neighbours have there: read
        // alone, a pixel beside a stain must know which stain it shades into.
        let had = out.clone();
        for (i, o) in out.iter_mut().enumerate().filter(|(_, o)| (o[0] & 63) == (o[1] & 63)) {
            let (x, y) = (i % n, i / n);
            let near = [(-1i32, 0i32), (1, 0), (0, -1), (0, 1), (-1, -1), (1, -1), (-1, 1), (1, 1)].into_iter().filter_map(|(a, b)| {
                let (x, y) = (x as i32 + a, y as i32 + b);
                (x >= 0 && y >= 0 && x < n as i32 && y < n as i32).then(|| had[y as usize * n + x as usize])
            }).filter(|p| p[0] == o[0] && p[2] == o[2] && (p[1] & 63) != (p[0] & 63)).min_by_key(|p| p[3]);
            if let Some(p) = near { o[1] = p[1] }
        }
    }
    super::paint::png(out.as_flattened(), n, png::ColorType::Rgba)
}

// ------------------------------------------------------------------ as files, for a game

/// All of them as one DDS: four bytes a pixel, each with its smaller copies, one after another.
fn array() -> Vec<u8> {
    let copies = SIDE.trailing_zeros() + 1;
    let mut out = b"DDS ".to_vec();
    // Its own size, what is said, height, width, bytes a row, depth, copies; eleven words of nothing.
    let mut words = vec![124u32, 0x2_100F, SIDE as u32, SIDE as u32, SIDE as u32 * 4, 0, copies];
    words.extend([0; 11]);
    // A format of the newer header; a texture with copies; then that header: RGBA8, flat, no flags, how many.
    words.extend([32, 4, u32::from_le_bytes(*b"DX10"), 0, 0, 0, 0, 0, 0x40_1008, 0, 0, 0, 0, 28, 3, 0, TILES.len() as u32, 0]);
    words.iter().for_each(|w| out.extend(w.to_le_bytes()));
    for n in 1..=TILES.len() as u8 {
        drawn(n).into_iter().flat_map(|d| &d.copies).for_each(|c| out.extend(c.as_flattened()));
    }
    out
}

impl crate::service::Service {
    /// The tiles as a game takes them: one array of textures with its smaller copies, a list of what is in it
    /// with their true sizes, and a set's picture that names none. `pictures`: each as a picture too.
    pub(crate) fn op_grain(root: &std::path::Path, req: &serde_json::Value) -> Result<serde_json::Value, serde_json::Value> {
        use crate::service::{fail, inside, write_atomic};
        use serde_json::json;
        let start = std::time::Instant::now();
        let dir = req["dir"].as_str().ok_or_else(|| fail("grain needs dir, inside the worktree"))?.trim_end_matches('/');
        inside(root, dir)?;
        ready(&(1..=TILES.len() as u8).collect::<Vec<u8>>());
        let png = |i: usize| format!("T_ArtGrain_{:02}_{}.png", i + 1, TILES[i].name);
        let mut files: Vec<(String, Vec<u8>)> = if req["pictures"] == true { (0..TILES.len()).into_par_iter().map(|i| (png(i), tile_png(i as u8 + 1).unwrap_or_default())).collect() } else { Vec::new() };
        files.push(("T_ArtGrain.dds".into(), array()));
        files.push(("T_ArtGrain_None.png".into(), super::paint::png(&[0, 0, 0, 255].repeat(16), 4, png::ColorType::Rgba)));
        let list = json!({"library": LIBRARY, "side": SIDE, "lost": LOST, "file": "T_ArtGrain.dds", "none": "T_ArtGrain_None.png",
            "tiles": TILES.iter().enumerate().map(|(i, t)| json!({"number": i + 1, "name": t.name, "metres": t.size.map(|x| (x as f64).round() / 1000.)})).collect::<Vec<_>>()});
        files.push(("grain.json".into(), serde_json::to_vec_pretty(&list).unwrap_or_default()));
        for (p, b) in &files {
            write_atomic(&inside(root, &format!("{dir}/{p}"))?, b).map_err(|e| fail(format!("{p}: {e}")))?;
        }
        Ok(json!({"ok": true, "dir": dir, "tiles": TILES.len(), "library": LIBRARY, "ms": start.elapsed().as_millis() as u64}))
    }
}

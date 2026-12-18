//! A mesh pictured.

use crate::file::Texture;
use crate::mesh::Mesh;
use crate::shadow::LIGHT;
use crate::{add, ceil, cross, dot, mul, share, sub, threads, unit, V3};
use relay_bus::design::model::{Model, ModelView};
use std::sync::OnceLock;

/// How far off the 3D view stands, in the model's reaches.
const AWAY: f32 = 5.5;
/// How high a band of the picture is, in its pixels.
const BAND: usize = 16;
/// Samples each way in a pixel: four of them smooth an edge.
const BY: usize = 2;
const NONE: u32 = u32::MAX;

/// Where the 3D view stands: degrees turned round the model (0 is its front) and looking down.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Camera {
    pub turn: f32,
    pub tilt: f32,
}

impl Default for Camera {
    fn default() -> Camera {
        Camera { turn: 30., tilt: 20. }
    }
}

impl Camera {
    /// Where a model says it is seen from.
    pub fn of(model: &Model) -> Camera {
        let first = Camera::default();
        Camera { turn: model.turn.map_or(first.turn, |n| n as f32), tilt: model.tilt.map_or(first.tilt, |n| n as f32).clamp(-89., 89.) }
    }
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Sight {
    Solid(Camera),
    /// Front, side and top on one sheet, at one scale.
    Flat,
    Front,
    /// From its right.
    Side,
    Top,
}

impl Sight {
    /// How a model is first shown.
    pub fn of(model: &Model) -> Sight {
        match model.view.unwrap_or_default() {
            ModelView::Solid => Sight::Solid(Camera::of(model)),
            ModelView::Flat => Sight::Flat,
            ModelView::Front => Sight::Front,
            ModelView::Side => Sight::Side,
            ModelView::Top => Sight::Top,
        }
    }
}

/// What to draw: the part `[x, y, width, height]` of a picture of `size` pixels.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Shot {
    pub size: [f32; 2],
    pub part: [u32; 4],
    pub sight: Sight,
    /// A part shown as picked, and in what colour.
    pub lit: Option<(u16, [u8; 3])>,
    /// Blue first, as the v5 window's toolkit holds a picture.
    pub bgra: bool,
}

/// Four bytes a pixel, the colour not multiplied by its alpha; nothing where nothing is drawn.
pub struct Picture {
    pub width: u32,
    pub height: u32,
    pub pixels: Vec<u8>,
}

/// One view of a picture, and for a flat one where its sizes go.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Pane {
    pub sight: Sight,
    /// Left, top, width and height, in pixels.
    pub area: [f32; 4],
    /// Where the model is inside it, when it is flat.
    pub drawn: [f32; 4],
    /// How wide and how high that is, in the model's units.
    pub across: f32,
    pub up: f32,
    /// The size its words are written in.
    pub text: f32,
}

impl Pane {
    pub fn name(&self) -> &'static str {
        match self.sight {
            Sight::Front => "Front",
            Sight::Side => "Side",
            Sight::Top => "Top",
            _ => "",
        }
    }

    /// What is written under a flat view: `Front  120 × 74.5`.
    pub fn says(&self) -> String {
        let said = |n: f32| {
            let places = match n { 100.0.. => 0, 10.0.. => 1, 1.0.. => 2, _ => 3 };
            let text = format!("{n:.places$}");
            if text.contains('.') { text.trim_end_matches('0').trim_end_matches('.').to_string() } else { text }
        };
        format!("{}  {} × {}", self.name(), said(self.across), said(self.up))
    }
}

/// Where each view of a picture is.
pub fn panes(mesh: &Mesh, size: [f32; 2], sight: Sight) -> Vec<Pane> {
    let [wide, high] = size;
    let one = |sight| Pane { sight, area: [0., 0., wide, high], drawn: [0.; 4], across: 0., up: 0., text: 0. };
    if let Sight::Solid(_) = sight {
        return vec![one(sight)];
    }
    let [w, h, d] = mesh.size().map(|n| n.max(mesh.reach * 1e-3));
    let face = |sight| match sight { Sight::Side => [d, h], Sight::Top => [w, d], _ => [w, h] };
    // Room round each view for its name and sizes.
    let gap = wide.min(high) * 0.1;
    let (front, side, top) = ((Sight::Front, 0usize, 0usize), (Sight::Side, 1, 0), (Sight::Top, 2, 0));
    let sheets: Vec<Vec<(Sight, usize, usize)>> = match sight {
        Sight::Flat => vec![
            // The top over the front and the side beside it, as a drawing is laid out; or the
            // three in a row or in a column, whichever shows them largest.
            vec![(Sight::Top, 0, 0), (Sight::Front, 0, 1), (Sight::Side, 1, 1)],
            vec![front, side, top],
            vec![(Sight::Front, 0, 0), (Sight::Side, 0, 1), (Sight::Top, 0, 2)],
        ],
        one => vec![vec![(one, 0, 0)]],
    };
    let measured = sheets.into_iter().map(|cells| {
        let (mut cols, mut rows) = (vec![0f32; 3], vec![0f32; 3]);
        for (sight, col, row) in &cells {
            let [across, up] = face(*sight);
            (cols[*col], rows[*row]) = (cols[*col].max(across), rows[*row].max(up));
        }
        let count = |of: &[f32]| of.iter().filter(|n| **n > 0.).count() as f32;
        let scale = ((wide - gap * 2. * count(&cols)) / cols.iter().sum::<f32>()).min((high - gap * 2. * count(&rows)) / rows.iter().sum::<f32>());
        (cells, cols, rows, scale.max(0.))
    });
    let Some((cells, cols, rows, scale)) = measured.reduce(|best, next| if next.3 > best.3 * 1.04 { next } else { best }) else { return Vec::new() };
    let track = |of: &[f32], all: f32| {
        let count = of.iter().filter(|n| **n > 0.).count() as f32;
        let mut at = (all - of.iter().sum::<f32>() * scale - gap * 2. * count) / 2.;
        of.iter().map(|n| { let here = at; at += n * scale + gap * 2.; (here, n * scale + gap * 2.) }).collect::<Vec<_>>()
    };
    let (cols, rows) = (track(&cols, wide), track(&rows, high));
    cells.into_iter().map(|(sight, col, row)| {
        let [across, up] = face(sight);
        let ((x, w), (y, h)) = (cols[col], rows[row]);
        Pane { sight, area: [x, y, w, h], drawn: [x + (w - across * scale) / 2., y + (h - up * scale) / 2., across * scale, up * scale], across, up, text: gap * 0.36 }
    }).collect()
}

/// From where a pane is seen, and where that puts a point in the picture.
struct Eye {
    right: V3,
    up: V3,
    back: V3,
    middle: V3,
    /// 1 over how far off it stands; 0 for a flat view.
    near: f32,
    reach: f32,
    scale: f32,
    x: f32,
    y: f32,
}

impl Eye {
    fn new(mesh: &Mesh, pane: &Pane) -> Eye {
        let (right, up, back): (V3, V3, V3) = match pane.sight {
            Sight::Solid(Camera { turn, tilt }) => {
                let ((st, ct), (sp, cp)) = (turn.to_radians().sin_cos(), tilt.clamp(-89.9, 89.9).to_radians().sin_cos());
                ([ct, 0., -st], [-st * sp, cp, -ct * sp], [st * cp, sp, ct * cp])
            }
            Sight::Side => ([0., 0., -1.], [0., 1., 0.], [1., 0., 0.]),
            Sight::Top => ([1., 0., 0.], [0., 0., -1.], [0., 1., 0.]),
            _ => ([1., 0., 0.], [0., 1., 0.], [0., 0., 1.]),
        };
        let [x, y, w, h] = pane.area;
        // A flat view is to its sizes, which are those it has standing still.
        let middle = if let Sight::Solid(_) = pane.sight { mesh.middle } else { let (low, high) = mesh.bounds(); mul(add(low, high), 0.5) };
        let mut eye = Eye { right, up, back, middle, near: 0., reach: mesh.reach, scale: 1., x: 0., y: 0. };
        if let Sight::Solid(_) = pane.sight {
            eye.near = 1. / (mesh.reach * AWAY);
            // It is fitted by the round it makes when turned, so turning it changes no size.
            let (low, high) = mesh.room;
            let (mut wide, mut top, mut foot) = (1e-9f32, f32::MAX, f32::MIN);
            for i in 0..24 {
                let (sin, cos) = (i as f32 / 24. * std::f32::consts::TAU).sin_cos();
                for level in [low[1], high[1]] {
                    let [px, py, _] = eye.see([mesh.middle[0] + sin * mesh.round, level, mesh.middle[2] + cos * mesh.round]);
                    (wide, top, foot) = (wide.max(px.abs()), top.min(py), foot.max(py));
                }
            }
            eye.scale = (w * 0.45 / wide).min(h * 0.9 / (foot - top).max(1e-9));
            (eye.x, eye.y) = (x + w / 2., y + h / 2. - (foot + top) / 2. * eye.scale);
        } else {
            eye.scale = pane.drawn[2] / pane.across.max(1e-9);
            (eye.x, eye.y) = (pane.drawn[0] + pane.drawn[2] / 2., pane.drawn[1] + pane.drawn[3] / 2.);
        }
        eye
    }

    /// Across, down, and how near: the last is even across the picture, so it can be drawn
    /// between corners, and above 0.
    fn see(&self, p: V3) -> V3 {
        let by = sub(p, self.middle);
        let (x, y, z) = (dot(by, self.right), dot(by, self.up), dot(by, self.back));
        let near = if self.near > 0. { 1. / (1. - z * self.near) } else { 1. };
        [self.x + x * near * self.scale, self.y - y * near * self.scale, if self.near > 0. { near } else { 1. + z / self.reach * 0.5 }]
    }

    /// What a row of pixels shows of the floor under the model: where its first pixel does, left
    /// to right, and how far on each next one is. The whole row is as far off as its first.
    fn floor(&self, x: f32, y: f32, level: f32) -> Option<([f32; 2], [f32; 2])> {
        let (x, y) = ((x - self.x) / self.scale, (self.y - y) / self.scale);
        let z = (level - self.middle[1] - self.up[1] * y) / (self.back[1] - self.up[1] * y * self.near);
        let far = 1. - z * self.near;
        if !z.is_finite() || far <= 0.1 {
            return None;
        }
        let at = add(add(mul(self.right, x * far), mul(self.up, y * far)), mul(self.back, z));
        let step = mul(self.right, far / self.scale);
        Some(([at[0] + self.middle[0], at[2] + self.middle[2]], [step[0], step[2]]))
    }
}

/// Light in the amounts it is added in, for each of a colour's 256 steps.
fn linear() -> &'static [f32; 256] {
    static STEPS: OnceLock<[f32; 256]> = OnceLock::new();
    STEPS.get_or_init(|| std::array::from_fn(|i| { let n = i as f32 / 255.; if n <= 0.04045 { n / 12.92 } else { ((n + 0.055) / 1.055).powf(2.4) } }))
}

/// And back, in 4096 steps.
fn screen() -> &'static [u8; 4097] {
    static STEPS: OnceLock<Box<[u8; 4097]>> = OnceLock::new();
    STEPS.get_or_init(|| Box::new(std::array::from_fn(|i| { let n = i as f32 / 4096.; ((if n <= 0.003_130_8 { n * 12.92 } else { 1.055 * n.powf(1. / 2.4) - 0.055 }) * 255. + 0.5) as u8 })))
}

/// The picture `shot` asks for.
pub fn draw(mesh: &Mesh, shot: &Shot) -> Picture {
    let [left, top, width, height] = shot.part;
    let mut out = Picture { width, height, pixels: vec![0; width as usize * height as usize * 4] };
    if mesh.made.corners.is_empty() || out.pixels.is_empty() {
        return out;
    }
    for pane in panes(mesh, shot.size, shot.sight) {
        let mut eye = Eye::new(mesh, &pane);
        eye.x -= left as f32;
        eye.y -= top as f32;
        let cut = |at: f32, from: u32, most: u32| (at - from as f32).clamp(0., most as f32).round() as usize;
        let [x, y, w, h] = pane.area;
        let within = [cut(x, left, width), cut(y, top, height), cut(x + w, left, width), cut(y + h, top, height)];
        if within[0] < within[2] && within[1] < within[3] {
            paint(mesh, &eye, shot, within, &mut out.pixels, width as usize);
        }
    }
    out
}

/// What a thread draws a band in.
struct Band {
    near: Vec<f32>,
    face: Vec<u32>,
    /// The samples of each row anything was drawn on: the rest is not looked at, nor cleared.
    spans: Vec<(u32, u32)>,
}

fn paint(mesh: &Mesh, eye: &Eye, shot: &Shot, [x0, y0, x1, y1]: [usize; 4], out: &mut [u8], width: usize) {
    let flat = eye.near == 0.;
    // Every corner in samples, from the corner of what is drawn.
    let mut seen = vec![[0f32; 3]; mesh.at.len()];
    let chunk = mesh.at.len().div_ceil(threads()).max(4096);
    share(seen.chunks_mut(chunk).zip(mesh.at.chunks(chunk)).collect(), || (), |_, (seen, at)| {
        for (seen, p) in seen.iter_mut().zip(at) {
            let [x, y, near] = eye.see(*p);
            *seen = [(x - x0 as f32) * BY as f32, (y - y0 as f32) * BY as f32, near];
        }
    });
    let (wide, high) = ((x1 - x0) * BY, (y1 - y0) * BY);
    let bands = (y1 - y0).div_ceil(BAND);
    // Which triangles each band has, found by several threads and kept in the order of the mesh.
    // A flat view's bands reach one sample past their edges, for the lines between two.
    let (each, over) = (BAND * BY, usize::from(flat) as f32);
    let chunk = mesh.made.corners.len().div_ceil(threads()).max(4096);
    let mut found: Vec<Vec<Vec<u32>>> = Vec::new();
    found.resize_with(mesh.made.corners.len().div_ceil(chunk), || vec![Vec::new(); bands]);
    share(found.iter_mut().zip(mesh.made.corners.chunks(chunk)).enumerate().collect(), || (), |_, (at, (found, corners))| {
        for (i, corners) in corners.iter().enumerate() {
            let i = at * chunk + i;
            let [a, b, c] = corners.map(|i| seen[i as usize]);
            // In depth, a corner at or behind the eye is on no side of the picture: its triangle
            // is left out, as a camera's near plane cuts it.
            if !flat && !before_eye(a, b, c) {
                continue;
            }
            let area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
            // Down the picture is up in numbers, so what faces the person goes round backwards.
            if area == 0. || (area > 0. && !mesh.made.pieces[usize::from(mesh.made.piece[i])].open) {
                continue;
            }
            let (left, right) = (a[0].min(b[0]).min(c[0]), a[0].max(b[0]).max(c[0]));
            let (low, high_) = (a[1].min(b[1]).min(c[1]), a[1].max(b[1]).max(c[1]));
            // One that no sample's middle is in has nothing to draw.
            if right < 0.5 || left > wide as f32 || high_ < 0.5 - over || low > high as f32 + over || ceil(low - 0.5) >= ceil(high_ - 0.5) || ceil(left - 0.5) >= ceil(right - 0.5) {
                continue;
            }
            let first = ((low - over).max(0.) as usize / each).min(bands - 1);
            let last = ((high_ + over).max(0.) as usize / each).min(bands - 1);
            for band in &mut found[first..=last] {
                band.push(i as u32);
            }
        }
    });
    let mut rows: Vec<(usize, &mut [u8])> = out[y0 * width * 4..y1 * width * 4].chunks_mut(BAND * width * 4).enumerate().collect();
    // The middle first: it takes longest, and no thread is left with it at the end.
    rows.sort_by_key(|(at, _)| at.abs_diff(bands / 2));
    let look = Look::new(mesh, eye, shot, &seen);
    let count = each + 2 * usize::from(flat);
    share(rows, || Band { near: vec![0.; count * wide], face: vec![NONE; count * wide], spans: vec![(u32::MAX, 0); count] }, |band, (at, rows)| {
        for (row, span) in band.spans.iter_mut().enumerate() {
            let (start, end) = std::mem::replace(span, (u32::MAX, 0));
            if start < end {
                let line = row * wide;
                band.near[line + start as usize..line + end as usize].fill(0.);
                band.face[line + start as usize..line + end as usize].fill(NONE);
            }
        }
        let first = (at * each) as i32 - i32::from(flat);
        for i in found.iter().flat_map(|found| &found[at]) {
            let corners = mesh.made.corners[*i as usize].map(|i| seen[i as usize]);
            cover(corners, *i, band, wide, first, count);
        }
        for (row, pixels) in rows.chunks_mut(width * 4).enumerate() {
            look.row(band, at * BAND + row, row * BY + usize::from(flat), wide, &mut pixels[x0 * 4..x1 * 4], (x0, y0));
        }
    });
}

/// Whether a triangle seen in depth is wholly before the eye: each corner's nearness (1 over its
/// share of the way off) neither past it, nor on it, nor so far either way that the picture is
/// all of the triangle or none.
fn before_eye(a: V3, b: V3, c: V3) -> bool {
    [a, b, c].iter().all(|p| (1e-3..1e3).contains(&p[2]))
}

/// Writes a triangle over the samples of a band it is nearest at.
fn cover(corners: [V3; 3], face: u32, band: &mut Band, wide: usize, first: i32, count: usize) {
    rows(corners, wide, first, count, |row, start, end, near, across| {
        let span = &mut band.spans[row];
        *span = (span.0.min(start as u32), span.1.max(end as u32));
        let (start, end) = (row * wide + start, row * wide + end);
        for (i, (had, of)) in band.near[start..end].iter_mut().zip(&mut band.face[start..end]).enumerate() {
            let here = near + i as i32 as f32 * across;
            let nearer = here > *had;
            *had = if nearer { here } else { *had };
            *of = if nearer { face } else { *of };
        }
    });
}

/// The samples whose middles a triangle covers, row by row: the row from `first`, of `count`,
/// where its samples start and end, its third number at the first of them and how much that
/// changes from one to the next. No sample on an edge two triangles share is given by both, nor
/// by neither.
pub(crate) fn rows([a, b, c]: [V3; 3], wide: usize, first: i32, count: usize, mut each: impl FnMut(usize, usize, usize, f32, f32)) {
    let by = 1. / ((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]));
    let (nb, nc) = ((b[2] - a[2]) * by, (c[2] - a[2]) * by);
    let across = nb * (c[1] - a[1]) - nc * (b[1] - a[1]);
    let down = nc * (b[0] - a[0]) - nb * (c[0] - a[0]);
    // An edge is the same numbers whichever of its two triangles it is worked out for.
    let edge = |p: V3, q: V3| { let (p, q) = if (p[1], p[0]) <= (q[1], q[0]) { (p, q) } else { (q, p) }; (p[1], q[1], p[0], (q[0] - p[0]) / (q[1] - p[1])) };
    let edges = [edge(a, b), edge(b, c), edge(c, a)];
    let (low, high) = (a[1].min(b[1]).min(c[1]), a[1].max(b[1]).max(c[1]));
    let from = ceil(low - 0.5).saturating_sub(first).max(0) as usize;
    let until = (ceil(high - 0.5).saturating_sub(first).max(0) as usize).min(count);
    for row in from..until {
        let y = (row as i32 + first) as f32 + 0.5;
        let (mut left, mut right) = (f32::MAX, f32::MIN);
        for (top, foot, x, slope) in edges {
            if top <= y && y < foot {
                let x = x + (y - top) * slope;
                (left, right) = (left.min(x), right.max(x));
            }
        }
        let start = ceil(left - 0.5).max(0) as usize;
        let end = (ceil(right - 0.5).max(0) as usize).min(wide);
        if start < end {
            each(row, start, end, a[2] + (y - a[1]) * down + (start as f32 + 0.5 - a[0]) * across, across);
        }
    }
}

/// How what a sample shows is lit.
struct Look<'a> {
    mesh: &'a Mesh,
    eye: &'a Eye,
    seen: &'a [V3],
    shadows: Option<&'a crate::shadow::Shadows>,
    /// The light a flat view has, from over the person's left shoulder.
    flat: V3,
    shine: V3,
    lit: Option<(u16, [f32; 3])>,
    floor: f32,
    level: f32,
    bgra: bool,
}

/// A triangle made ready to be lit, kept while the samples beside each other are its own.
#[derive(Default)]
struct Face<'a> {
    of: Option<u32>,
    corners: [V3; 3],
    at: [V3; 3],
    facing: [V3; 3],
    color: [V3; 3],
    plain: bool,
    uv: Option<([[f32; 2]; 3], usize, &'a Texture)>,
    by: f32,
    turned: bool,
}

impl<'a> Look<'a> {
    fn new(mesh: &'a Mesh, eye: &'a Eye, shot: &Shot, seen: &'a [V3]) -> Look<'a> {
        let flat = eye.near == 0.;
        Look {
            mesh, eye, seen, shadows: (!flat).then(|| mesh.shadows()),
            flat: unit(add(add(mul(eye.right, -0.4), mul(eye.up, 0.6)), mul(eye.back, 0.8))),
            shine: unit(add(LIGHT, eye.back)),
            lit: shot.lit.map(|(part, color)| (part, color.map(|n| linear()[usize::from(n)]))),
            // The floor goes as it is seen from its edge, and is not there from below.
            floor: if flat { 0. } else { (eye.back[1] * 5.).clamp(0., 1.) * 0.5 },
            level: mesh.bounds().0[1],
            bgra: shot.bgra,
        }
    }

    fn face(&self, held: &mut Face<'a>, of: u32) {
        if held.of == Some(of) {
            return;
        }
        let mesh = self.mesh;
        let corners = mesh.made.corners[of as usize].map(|i| i as usize);
        let [a, b, c] = corners.map(|i| self.seen[i]);
        let area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
        let piece = &mesh.made.pieces[usize::from(mesh.made.piece[of as usize])];
        let colors = corners.map(|i| mesh.made.color[i]);
        held.of = Some(of);
        held.corners = [a, b, c];
        held.at = corners.map(|i| mesh.at[i]);
        held.facing = corners.map(|i| mesh.facing[i].map(|n| f32::from(n) / 32767.));
        held.color = colors.map(|c| [c[0], c[1], c[2]].map(|n| linear()[usize::from(n)]));
        held.plain = colors[0] == colors[1] && colors[1] == colors[2];
        if let Some((_, tint)) = self.lit.filter(|(part, _)| *part == piece.part) {
            held.color = held.color.map(|c| std::array::from_fn(|k| c[k] * 0.2 + tint[k] * 0.8));
        }
        held.uv = piece.texture.and_then(|texture| mesh.made.textures.get(usize::from(texture))).map(|texture| {
            let uv = corners.map(|i| mesh.made.uv[i]);
            let (u, v) = ([uv[1][0] - uv[0][0], uv[1][1] - uv[0][1]], [uv[2][0] - uv[0][0], uv[2][1] - uv[0][1]]);
            (uv, texture.level(((u[0] * v[1] - u[1] * v[0]) / area).abs() * (BY * BY) as f32), texture)
        });
        held.by = 1. / area;
        held.turned = area > 0.;
    }

    /// The colour of a triangle at a place, as light.
    fn light(&self, face: &Face<'_>, x: f32, y: f32) -> V3 {
        let [a, b, c] = face.corners;
        let v = ((x - a[0]) * (c[1] - a[1]) - (y - a[1]) * (c[0] - a[0])) * face.by;
        let w = ((b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0])) * face.by;
        // At its edge a pixel's middle can be outside it: the nearest of it is what is seen.
        let mut share = [(1. - v - w).max(0.), v.max(0.), w.max(0.)];
        if self.eye.near > 0. {
            share = [share[0] * a[2], share[1] * b[2], share[2] * c[2]];
        }
        let all = 1. / (share[0] + share[1] + share[2]);
        share = share.map(|n| n * all);
        let mix = |of: &[V3; 3]| -> V3 { std::array::from_fn(|k| of[0][k] * share[0] + of[1][k] * share[1] + of[2][k] * share[2]) };
        let mut facing = unit(mix(&face.facing));
        if face.turned {
            facing = mul(facing, -1.);
        }
        let mut color = if face.plain { face.color[0] } else { mix(&face.color) };
        if let Some((uv, level, texture)) = &face.uv {
            let uv = std::array::from_fn(|k| uv[0][k] * share[0] + uv[1][k] * share[1] + uv[2][k] * share[2]);
            let seen = texture.color(uv, *level);
            let steps = linear();
            color = std::array::from_fn(|k| color[k] * steps[seen[k] as usize]);
        }
        let Some(shadows) = self.shadows else { return mul(color, 0.74 + 0.26 * dot(facing, self.flat).max(0.)) };
        let toward = dot(facing, LIGHT);
        let key = if toward > 0. { toward * shadows.light(mix(&face.at), toward) } else { 0. };
        // The sky over it, the floor's light under it, a little from where the person stands.
        let light = 0.34 + 0.16 * facing[1] + 0.14 * dot(facing, self.eye.back).max(0.) + 0.62 * key;
        let shine = if key > 0. { dot(facing, self.shine).max(0.).powi(32) * 0.1 * key } else { 0. };
        color.map(|n| n * light + shine)
    }

    /// Whether a line is drawn between two samples of a flat view, on the first's side.
    fn line(&self, band: &Band, here: usize, there: usize) -> bool {
        let (a, b) = (band.face[here], band.face[there]);
        if a == b {
            return false;
        }
        if b == NONE || self.mesh.made.piece[a as usize] != self.mesh.made.piece[b as usize] || (band.near[here] - band.near[there]).abs() > 0.015 {
            return true;
        }
        let mesh = self.mesh;
        let [a, b] = [a, b].map(|of| mesh.made.corners[of as usize].map(|i| i as usize));
        let way = |[a, b, c]: [usize; 3]| unit(cross(sub(mesh.at[b], mesh.at[a]), sub(mesh.at[c], mesh.at[a])));
        // Two that meet at a corner lit as one are a curve cut coarsely, not an edge.
        dot(way(a), way(b)).abs() < 0.8 && !a.iter().any(|i| b.iter().any(|j| i == j || (mesh.facing[*i] == mesh.facing[*j] && mesh.at[*i] == mesh.at[*j])))
    }

    /// One row of pixels from the samples it has. `y`: the row of the picture; `line`: the first
    /// of its rows in the band.
    fn row(&self, band: &Band, y: usize, line: usize, wide: usize, out: &mut [u8], (left, top): (usize, usize)) {
        let flat = self.shadows.is_none();
        let steps = screen();
        let mut face = Face::default();
        // The pixels with something of the model, and those with some of its shadow on the floor:
        // nothing else of the row is there.
        let spans = [band.spans[line], band.spans[line + 1]];
        let (from, until) = (spans[0].0.min(spans[1].0) as usize / BY, (spans[0].1.max(spans[1].1) as usize).div_ceil(BY));
        let shade = self.shadows.filter(|_| self.floor > 0.).and_then(|shadows| {
            let (first, step) = self.eye.floor(left as f32 + 0.5, (y + top) as f32 + 0.5, self.level)?;
            shadows.across(first, step, out.len() / 4).map(|(from, until, row)| (from, until, row, shadows))
        });
        let (first, last) = match &shade {
            Some((start, end, ..)) if from < until => (from.min(*start), until.max(*end)),
            Some((start, end, ..)) => (*start, *end),
            None => (from, until),
        };
        if first >= last {
            return;
        }
        for (x, pixel) in out.as_chunks_mut::<4>().0.iter_mut().enumerate().take(last).skip(first) {
            let at = line * wide + x * BY;
            let samples = [at, at + 1, at + wide, at + wide + 1];
            let faces = samples.map(|sample| band.face[sample]);
            let (mut sum, mut covered) = ([0f32; 3], 0f32);
            let middle = ((x as f32 + 0.5) * BY as f32, (y as f32 + 0.5) * BY as f32);
            let whole = faces.iter().all(|face| *face == faces[0]);
            if whole && faces[0] != NONE && !flat {
                self.face(&mut face, faces[0]);
                (sum, covered) = (self.light(&face, middle.0, middle.1), 1.);
            } else if !whole || faces[0] != NONE {
                let mut done = [NONE; 4];
                let each = 1. / samples.len() as f32;
                let mut lit = [[0f32; 3]; 4];
                for (i, sample) in samples.iter().enumerate() {
                    let of = band.face[*sample];
                    if of == NONE {
                        continue;
                    }
                    let held = match done[..i].iter().position(|had| *had == of) {
                        Some(had) => lit[had],
                        None => {
                            self.face(&mut face, of);
                            self.light(&face, middle.0, middle.1)
                        }
                    };
                    (done[i], lit[i]) = (of, held);
                    let mut here = each;
                    if flat {
                        let column = sample % wide;
                        let lined = (column > 0 && self.line(band, *sample, sample - 1)) || (column + 1 < wide && self.line(band, *sample, sample + 1))
                            || self.line(band, *sample, sample - wide) || self.line(band, *sample, sample + wide);
                        here *= if lined { 0.16 } else { 1. };
                    }
                    sum = add(sum, mul(held, here));
                    covered += each;
                }
            }
            let mut alpha = covered;
            if covered < 1. && self.floor > 0. {
                if let Some((_, _, row, shadows)) = shade.as_ref().filter(|(start, end, ..)| (*start..*end).contains(&x)) {
                    alpha += (1. - covered) * shadows.floor(row, x) * self.floor;
                }
            }
            if alpha <= 0. {
                continue;
            }
            let color = sum.map(|n| steps[((n / alpha).clamp(0., 1.) * 4096.) as usize]);
            let last = (alpha * 255. + 0.5) as u8;
            *pixel = if self.bgra { [color[2], color[1], color[0], last] } else { [color[0], color[1], color[2], last] };
        }
    }
}

/// The part a picture of `size` shows at `x` and `y`.
pub fn pick(mesh: &Mesh, size: [f32; 2], sight: Sight, x: f32, y: f32) -> Option<u16> {
    let pane = panes(mesh, size, sight).into_iter().find(|p| x >= p.area[0] && y >= p.area[1] && x < p.area[0] + p.area[2] && y < p.area[1] + p.area[3])?;
    let eye = Eye::new(mesh, &pane);
    let seen: Vec<V3> = mesh.at.iter().map(|p| eye.see(*p)).collect();
    let mut nearest = (0., None);
    for (i, corners) in mesh.made.corners.iter().enumerate() {
        let [a, b, c] = corners.map(|i| seen[i as usize]);
        let area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
        let piece = &mesh.made.pieces[usize::from(mesh.made.piece[i])];
        if area == 0. || (area > 0. && !piece.open) || (eye.near > 0. && !before_eye(a, b, c)) {
            continue;
        }
        let v = ((x - a[0]) * (c[1] - a[1]) - (y - a[1]) * (c[0] - a[0])) / area;
        let w = ((b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0])) / area;
        let near = a[2] + (b[2] - a[2]) * v + (c[2] - a[2]) * w;
        if v >= 0. && w >= 0. && v + w <= 1. && near > nearest.0 {
            nearest = (near, Some(piece.part));
        }
    }
    nearest.1
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    fn mesh(parts: serde_json::Value) -> Mesh {
        Mesh::new(&serde_json::from_value(json!({"parts": parts})).unwrap(), None)
    }

    fn shot(sight: Sight, [width, height]: [u32; 2]) -> Shot {
        Shot { size: [width as f32, height as f32], part: [0, 0, width, height], sight, lit: None, bgra: false }
    }

    fn at(picture: &Picture, x: u32, y: u32) -> [u8; 4] {
        picture.pixels.as_chunks::<4>().0[(y * picture.width + x) as usize]
    }

    #[test]
    fn a_flat_view_is_to_scale_and_a_point_on_it_is_its_part() {
        let two = mesh(json!([{"shape": "box", "id": "red", "size": [40, 10, 20], "color": "#F00"}, {"shape": "box", "id": "blue", "size": [10, 10, 10], "at": [0, 10, 0], "color": "#00F"}]));
        let all = panes(&two, [600., 400.], Sight::Flat);
        assert_eq!(all.iter().map(Pane::name).collect::<Vec<_>>(), ["Top", "Front", "Side"]);
        for pane in &all {
            let [x, y, w, h] = pane.drawn;
            assert!((w / pane.across - h / pane.up).abs() < 1e-3 && (w / pane.across - all[0].drawn[2] / 40.).abs() < 1e-3, "one scale");
            assert!(pane.says().starts_with(pane.name()) && pane.text > 8.);
            assert!(x >= pane.text && y >= pane.text && x + w <= 600. && y + h <= 400.);
        }
        assert_eq!(all[1].says(), "Front  40 × 20");
        let picture = draw(&two, &shot(Sight::Flat, [600, 400]));
        let front = all[1].drawn;
        let (middle, foot, head) = ((front[0] + front[2] / 2.) as u32, (front[1] + front[3] * 0.75) as u32, (front[1] + front[3] * 0.25) as u32);
        let (red, blue) = (at(&picture, middle, foot), at(&picture, middle, head));
        assert!(red[0] > 200 && red[2] < 30 && red[3] == 255, "{red:?}");
        assert!(blue[2] > 200 && blue[0] < 30, "{blue:?}");
        assert_eq!(at(&picture, front[0] as u32 + 4, head), [0; 4]);
        for (y, id) in [(foot, "red"), (head, "blue")] {
            let part = pick(&two, [600., 400.], Sight::Flat, middle as f32, y as f32).unwrap();
            assert_eq!(two.part(part).unwrap().id.as_deref(), Some(id));
        }
        assert_eq!(pick(&two, [600., 400.], Sight::Flat, 1., 1.), None);
    }

    #[test]
    fn a_picture_has_no_holes_and_a_part_of_it_is_that_part() {
        let ball = mesh(json!([{"shape": "sphere", "size": [10, 10, 10], "color": "#FFF"}]));
        for sight in [Sight::Solid(Camera::default()), Sight::Front] {
            let whole = draw(&ball, &shot(sight, [300, 300]));
            // Every row of a ball is one run of pixels that are all there.
            for y in 0..300 {
                let solid: Vec<u32> = (0..300).filter(|x| at(&whole, *x, y)[3] == 255).collect();
                assert!(solid.is_empty() || solid.len() as u32 == solid[solid.len() - 1] - solid[0] + 1, "row {y} has a hole");
            }
            let part = draw(&ball, &Shot { part: [120, 37, 90, 101], ..shot(sight, [300, 300]) });
            let off = (0..101).flat_map(|y| (0..90).map(move |x| (x, y))).filter(|(x, y)| {
                at(&part, *x, *y).iter().zip(at(&whole, x + 120, y + 37)).any(|(a, b)| a.abs_diff(b) > 3)
            }).count();
            // Where a corner falls on a sample's middle, either side of it is right.
            assert!(off < 12, "{off} pixels of a part are not the whole's");
        }
    }

    #[test]
    fn turning_changes_no_size_and_nothing_is_drawn_of_nothing() {
        let wide = mesh(json!([{"shape": "box", "size": [60, 5, 5]}]));
        let pane = |turn| panes(&wide, [400., 300.], Sight::Solid(Camera { turn, tilt: 20. }))[0];
        assert!((Eye::new(&wide, &pane(0.)).scale - Eye::new(&wide, &pane(90.)).scale).abs() < 1e-4);
        let none = mesh(json!([]));
        assert!(draw(&none, &shot(Sight::Flat, [40, 40])).pixels.iter().all(|n| *n == 0));
        assert_eq!(draw(&wide, &shot(Sight::Front, [0, 9])).pixels.len(), 0);
        // Seen edge on and from straight above, it still ends.
        for tilt in [-90., 0., 90.] {
            draw(&wide, &shot(Sight::Solid(Camera { turn: 90., tilt }), [64, 64]));
        }
    }

    #[test]
    fn a_files_picture_is_on_its_surface() {
        let file = crate::read(&crate::file::tests::square(), &crate::file::tests::two).unwrap();
        let card = Mesh::new(&Model::default(), Some(file));
        let picture = draw(&card, &shot(Sight::Front, [200, 200]));
        let (left, right) = (at(&picture, 85, 100), at(&picture, 115, 100));
        assert!(left[0] > 150 && left[0] > left[2] * 2 && right[2] > 150 && right[2] > right[0] * 2, "{left:?} {right:?}");
        let turned = draw(&card, &Shot { bgra: true, ..shot(Sight::Front, [200, 200]) });
        assert_eq!(at(&turned, 85, 100), [left[2], left[1], left[0], left[3]]);
        // Its picture said to repeat ten billion times across: each sample between such corners
        // was looked up past the 256 steps of a colour. Such a corner is read as at none.
        let mut far = crate::file::tests::square();
        let json = u32::from_le_bytes(far[12..16].try_into().unwrap()) as usize;
        let uv = 12 + 8 + json + 8 + 48;
        for (i, n) in [0f32, 1., 1e10, 1., 1e10, 0., 0., 0.].into_iter().enumerate() {
            far[uv + i * 4..uv + i * 4 + 4].copy_from_slice(&n.to_le_bytes());
        }
        let file = crate::read(&far, &crate::file::tests::two).unwrap();
        assert_eq!((file.uv[0], file.uv[1], file.uv[2]), ([0., 1.], [0., 0.], [0., 0.]));
        let card = Mesh::new(&Model::default(), Some(file));
        for sight in [Sight::Front, Sight::Solid(Camera::default())] {
            assert!(draw(&card, &shot(sight, [200, 200])).pixels.iter().any(|n| *n > 0));
        }
    }

    #[test]
    fn a_corner_at_or_behind_the_eye_takes_its_triangles_out() {
        // A card with its picture on it, seen in depth, one corner pulled past the eye or onto it.
        // Turned round there, a triangle shares its corners out to a sample by weights past 0
        // and 1, which can look its picture up anywhere: it is left out, and the rest is drawn.
        for (by, tilt) in [(2., 0.), (1., 0.), (3., 10.), (1.5, -20.)] {
            let file = crate::read(&crate::file::tests::square(), &crate::file::tests::two).unwrap();
            let mut card = Mesh::new(&Model::default(), Some(file));
            // Seen from behind too, so a triangle turned round is drawn, not passed over.
            std::sync::Arc::get_mut(&mut card.made).unwrap().pieces[0].open = true;
            let sight = Sight::Solid(Camera { turn: 0., tilt });
            let eye = Eye::new(&card, &panes(&card, [200., 200.], sight)[0]);
            let past = add(card.at[1], mul(eye.back, by / eye.near));
            card.at[1] = past;
            let picture = draw(&card, &shot(sight, [200, 200]));
            // The other triangle is drawn as it was.
            assert!(picture.pixels.iter().any(|n| *n > 0), "{by} {tilt}");
            pick(&card, [200., 200.], sight, 100., 100.);
        }
    }
}

//! A page's area rasterized with tiny-skia, the way `apps/relay-desktop/src/canvas.rs` paints it
//! on screen, from the same shared helpers (`relay_client::design`).
//!
//! What it leaves out or draws short of v4's canvas:
//! - a blur, a blend and frosted glass (`blur`, `blend`, `backdrop_blur`): the node is drawn plain;
//! - inset shadows are not drawn; an outer shadow's spread grows boxes (frames, rects, stickies,
//!   pictures) only, and a shadow's offset is not turned with a turned parent;
//! - a border with a different weight on each side is drawn square, without its corners' rounding;
//! - a run's `rise` is not drawn; words wrap and space as cosmic-text shapes them, which can
//!   differ by a pixel or a break from Pango's;
//! - a picture that is SVG, unreadable or not there is a quiet grey box (counted in
//!   `Drawn::placeholders`), as is a 3D model whose file does not read, and an icon whose path does not read is one too;
//! - motion ([`Shot::poses`]): a mover's blur is not drawn, and a trimmed line is drawn solid
//!   up to its trim, without its dashes or its arrowheads.

use crate::fonts::Fonts;
use relay_bus::design::{parse_color, GradientKind, ImageFit, Node, NodeKind, Pose, Shadow, StrokeCap, TextAlign};
use relay_client::design::color::{fill_of, ground_of, text_color, text_on, CANVAS, STROKE};
use relay_client::design::layout::{sticky_inner, Placed};
use relay_client::design::shapes::{self, Seg};
use relay_client::design::{boxes, icons, Rect, Scene};
use std::collections::HashMap;
use std::path::Path;
use tiny_skia::{
    FillRule, FilterQuality, GradientStop, LineCap, LineJoin, LinearGradient, Mask, Paint, PathBuilder, Pattern, Pixmap, Point, RadialGradient, Shader, SpreadMode, Stroke,
    StrokeDash, SweepGradient, Transform,
};

/// One picture: the design, where its nodes stand, and the part of the page to draw.
pub struct Shot<'a> {
    pub scene: &'a Scene,
    pub placed: &'a Placed,
    pub fonts: &'a Fonts,
    pub page: &'a str,
    /// The part of the page pictured, in page px.
    pub area: Rect,
    /// Picture px per page px.
    pub scale: f64,
    /// Where an image's `src` is.
    pub assets: &'a Path,
    /// Each mover as it is at the time pictured (`motion::Clocks::poses`); `None` at rest.
    pub poses: Option<&'a HashMap<String, Pose>>,
    /// That time, which a model in one of its clips is seen at.
    pub at_ms: Option<f64>,
}

pub struct Drawn {
    pub pixmap: tiny_skia::Pixmap,
    /// Image nodes drawn as a grey box: no file, or a kind not read.
    pub placeholders: usize,
}

impl Drawn {
    /// As an agent is sent it: small, since it goes up a wire with every turn after.
    pub fn png(self) -> Result<Vec<u8>, String> {
        let (w, h) = (self.pixmap.width(), self.pixmap.height());
        let rgba = self.pixmap.take_demultiplied();
        // Flat colours and words, most of what a design is, pack smaller unfiltered and in two
        // thirds of the time; a photo, a gradient or a soft shadow packs smaller filtered.
        let pixels = rgba.as_chunks::<4>().0;
        let runs = pixels.windows(2).filter(|pair| pair[0] == pair[1]).count();
        let filter = if runs * 10 >= pixels.len() * 9 { png::Filter::NoFilter } else { png::Filter::Adaptive };
        write(w, h, rgba, png::Compression::Balanced, filter)
    }
}

/// `rgba` as a PNG made in the least time: for a tile on this machine, read once or twice.
pub(crate) fn quick_png(w: u32, h: u32, rgba: Vec<u8>) -> Result<Vec<u8>, String> {
    write(w, h, rgba, png::Compression::Fastest, png::Filter::Up)
}

fn write(w: u32, h: u32, rgba: Vec<u8>, pack: png::Compression, filter: png::Filter) -> Result<Vec<u8>, String> {
    let mut out = Vec::new();
    let mut encoder = png::Encoder::new(&mut out, w, h);
    encoder.set_depth(png::BitDepth::Eight);
    encoder.set_compression(pack);
    encoder.set_filter(filter);
    // A page is painted on a ground: its picture is opaque, and three channels are written.
    let pixels = rgba.as_chunks::<4>().0;
    let rgba = if pixels.iter().all(|pixel| pixel[3] == 255) {
        encoder.set_color(png::ColorType::Rgb);
        let mut rgb = Vec::with_capacity(pixels.len() * 3);
        pixels.iter().for_each(|pixel| rgb.extend_from_slice(&pixel[..3]));
        rgb
    } else {
        encoder.set_color(png::ColorType::Rgba);
        rgba
    };
    encoder.write_header().and_then(|mut writer| writer.write_image_data(&rgba)).map_err(|e| e.to_string())?;
    Ok(out)
}

/// `shot`'s area as a picture `w` by `h` px. One past four times the most the engine draws is a
/// size gone wrong somewhere, and is refused rather than asked of the memory.
pub fn picture(shot: &Shot, (w, h): (u32, u32)) -> Result<Drawn, String> {
    if f64::from(w) * f64::from(h) > 4. * boxes::MAX_AREA_PX {
        return Err(format!("the picture would be {w} × {h} px, more than this draws"));
    }
    let mut pixmap = Pixmap::new(w.max(1), h.max(1)).ok_or("the picture has no size")?;
    let ground = shot.scene.node(shot.page).and_then(fill_of).unwrap_or_else(|| CANVAS.into());
    pixmap.fill(ink(&ground, 1.).or_else(|| ink(CANVAS, 1.)).unwrap_or(tiny_skia::Color::BLACK));
    let s = if shot.scale.is_finite() && shot.scale > 0. { shot.scale as f32 } else { 1. };
    let base = Transform::from_row(s, 0., 0., s, -shot.area.x as f32 * s, -shot.area.y as f32 * s);
    if !base.is_finite() {
        return Err("the area to draw is not a number".into());
    }
    let mut painter = Painter { shot, pix: pixmap, placeholders: 0, alone: false };
    for child in shot.scene.children(shot.page) {
        painter.node(child, 1., base, None);
    }
    Ok(Drawn { pixmap: painter.pix, placeholders: painter.placeholders })
}

/// One layer of `shot`'s page on nothing, `alone` without what is inside it.
pub fn layer(shot: &Shot, id: &str, alone: bool, (w, h): (u32, u32)) -> Result<Drawn, String> {
    let pixmap = Pixmap::new(w.max(1), h.max(1)).ok_or("the picture has no size")?;
    let s = shot.scale as f32;
    let mut painter = Painter { shot, pix: pixmap, placeholders: 0, alone };
    painter.node(id, 1., Transform::from_row(s, 0., 0., s, -shot.area.x as f32 * s, -shot.area.y as f32 * s), None);
    Ok(Drawn { pixmap: painter.pix, placeholders: painter.placeholders })
}

/// A colour of the design as tiny-skia's, at a share of its own strength; `None` when it does
/// not read or is wholly clear.
fn ink(hex: &str, alpha: f32) -> Option<tiny_skia::Color> {
    let [r, g, b, a] = parse_color(hex)?;
    let a = f32::from(a) / 255. * alpha.clamp(0., 1.);
    if a <= 0. {
        return None;
    }
    tiny_skia::Color::from_rgba(f32::from(r) / 255., f32::from(g) / 255., f32::from(b) / 255., a)
}

fn solid(color: tiny_skia::Color) -> Paint<'static> {
    let mut paint = Paint::default();
    paint.set_color(color);
    paint.anti_alias = true;
    paint
}

/// What stands in for a picture that is not there: a quiet grey.
fn absent(alpha: f32) -> Option<tiny_skia::Color> {
    ink("#8C8C8C", 0.25 * alpha)
}

fn finite(r: &Rect) -> bool {
    [r.x, r.y, r.w, r.h].iter().all(|v| v.is_finite()) && r.w >= 0. && r.h >= 0.
}

/// A box with rounded corners (top left, top right, bottom right, bottom left).
fn rounded(r: &Rect, radii: [f64; 4]) -> Option<tiny_skia::Path> {
    if !finite(r) || r.w <= 0. || r.h <= 0. {
        return None;
    }
    let most = r.w.min(r.h) / 2.;
    let [tl, tr, br, bl] = radii.map(|v| if v.is_finite() { v.clamp(0., most) as f32 } else { 0. });
    let (x, y, w, h) = (r.x as f32, r.y as f32, r.w as f32, r.h as f32);
    if tl + tr + br + bl <= 0. {
        return tiny_skia::Rect::from_xywh(x, y, w, h).map(PathBuilder::from_rect);
    }
    // A quarter circle as one cubic: its handles this share of the radius along.
    const K: f32 = 0.552_284_8;
    let mut pb = PathBuilder::new();
    pb.move_to(x + tl, y);
    pb.line_to(x + w - tr, y);
    pb.cubic_to(x + w - tr + tr * K, y, x + w, y + tr - tr * K, x + w, y + tr);
    pb.line_to(x + w, y + h - br);
    pb.cubic_to(x + w, y + h - br + br * K, x + w - br + br * K, y + h, x + w - br, y + h);
    pb.line_to(x + bl, y + h);
    pb.cubic_to(x + bl - bl * K, y + h, x, y + h - bl + bl * K, x, y + h - bl);
    pb.line_to(x, y + tl);
    pb.cubic_to(x, y + tl - tl * K, x + tl - tl * K, y, x + tl, y);
    pb.close();
    pb.finish()
}

/// How long `path` is, its curves walked in sixteen steps each.
fn length(path: &tiny_skia::Path) -> f32 {
    use tiny_skia::PathSegment as S;
    let (mut total, mut at, mut start) = (0., Point::zero(), Point::zero());
    let mut walk = |from: Point, at_t: &dyn Fn(f32) -> Point| {
        let mut last = from;
        for step in 1..=16 {
            let next = at_t(step as f32 / 16.);
            total += last.distance(next);
            last = next;
        }
        last
    };
    for segment in path.segments() {
        at = match segment {
            S::MoveTo(to) => {
                start = to;
                to
            }
            S::LineTo(to) => walk(at, &|u| Point::from_xy(at.x + (to.x - at.x) * u, at.y + (to.y - at.y) * u)),
            S::QuadTo(by, to) => walk(at, &|u| {
                let v = 1. - u;
                Point::from_xy(v * v * at.x + 2. * v * u * by.x + u * u * to.x, v * v * at.y + 2. * v * u * by.y + u * u * to.y)
            }),
            S::CubicTo(a, b, to) => walk(at, &|u| {
                let v = 1. - u;
                let (p, q, r, s) = (v * v * v, 3. * v * v * u, 3. * v * u * u, u * u * u);
                Point::from_xy(p * at.x + q * a.x + r * b.x + s * to.x, p * at.y + q * a.y + r * b.y + s * to.y)
            }),
            S::Close => walk(at, &|u| Point::from_xy(at.x + (start.x - at.x) * u, at.y + (start.y - at.y) * u)),
        };
    }
    total
}

fn polygon(points: &[(f64, f64)]) -> Option<tiny_skia::Path> {
    if points.len() < 3 {
        return None;
    }
    let mut pb = PathBuilder::new();
    pb.move_to(points[0].0 as f32, points[0].1 as f32);
    for p in &points[1..] {
        pb.line_to(p.0 as f32, p.1 as f32);
    }
    pb.close();
    pb.finish()
}

/// Blurs `data` (one byte a pixel, `w` wide) inside `[x0, x1) x [y0, y1)` by three box passes
/// each way, which comes close to a Gaussian of `sigma` px.
fn blur(data: &mut [u8], w: usize, (x0, y0, x1, y1): (usize, usize, usize, usize), sigma: f32) {
    let radius = ((((4. * sigma * sigma + 1.).sqrt() - 1.) / 2.).round() as usize).min(400);
    if radius == 0 || x1 <= x0 || y1 <= y0 {
        return;
    }
    let mut line = Vec::new();
    let pass = |line: &mut Vec<u32>, get: &mut dyn FnMut(usize) -> u8, len: usize, put: &mut dyn FnMut(usize, u8)| {
        line.clear();
        line.extend((0..len).map(|i| u32::from(get(i))));
        let span = (2 * radius + 1) as u32;
        let mut sum: u32 = line.iter().take(radius + 1).sum();
        for i in 0..len {
            put(i, (sum / span) as u8);
            if i + radius + 1 < len {
                sum += line[i + radius + 1];
            }
            if i >= radius {
                sum -= line[i - radius];
            }
        }
    };
    for _ in 0..3 {
        for y in y0..y1 {
            let row = y * w;
            let mut copy: Vec<u8> = data[row + x0..row + x1].to_vec();
            pass(&mut line, &mut |i| copy[i], x1 - x0, &mut |i, v| data[row + x0 + i] = v);
            copy.clear();
        }
        for x in x0..x1 {
            let column: Vec<u8> = (y0..y1).map(|y| data[y * w + x]).collect();
            pass(&mut line, &mut |i| column[i], y1 - y0, &mut |i, v| data[(y0 + i) * w + x] = v);
        }
    }
}

struct Painter<'a> {
    shot: &'a Shot<'a>,
    pix: Pixmap,
    placeholders: usize,
    /// Only the first layer's own paint.
    alone: bool,
}

impl Painter<'_> {
    fn scale(&self) -> f32 {
        self.shot.scale as f32
    }

    fn fill(&mut self, path: &tiny_skia::Path, paint: &Paint, t: Transform, clip: Option<&Mask>) {
        self.pix.fill_path(path, paint, FillRule::Winding, t, clip);
    }

    fn node(&mut self, id: &str, alpha: f32, parent: Transform, clip: Option<&Mask>) {
        let shot = self.shot;
        let Some(n) = shot.scene.node(id).filter(|n| !n.is_hidden()) else { return };
        let Some(r) = shot.placed.rect(id).filter(finite) else { return };
        // A mover at the time pictured: its looks in place of its own, and it with all it
        // holds moved, then turned and scaled about its origin.
        let pose = shot.poses.and_then(|poses| poses.get(id));
        let dressed = pose.and_then(|pose| pose.dress(n));
        let n = dressed.as_ref().unwrap_or(n);
        let parent = match pose.filter(|pose| pose.moves()) {
            Some(pose) if pose.scale_x == 0. || pose.scale_y == 0. => return,
            Some(pose) => {
                let (ox, oy) = (r.x + pose.origin[0] * r.w, r.y + pose.origin[1] * r.h);
                let moved = Transform::from_translate((ox + pose.dx) as f32, (oy + pose.dy) as f32)
                    .pre_rotate(pose.rotate as f32)
                    .pre_scale(pose.scale_x as f32, pose.scale_y as f32)
                    .pre_translate(-ox as f32, -oy as f32);
                parent.pre_concat(moved)
            }
            None => parent,
        };
        let alpha = alpha * n.opacity.unwrap_or(1.).clamp(0., 1.) as f32;
        if alpha.is_nan() || alpha <= 0. {
            return;
        }
        let turn = shapes::rotation(n);
        let t = if turn.is_finite() && turn != 0. { parent.pre_concat(Transform::from_rotate_at(turn as f32, r.cx() as f32, r.cy() as f32)) } else { parent };
        if !t.is_finite() {
            return;
        }
        let radii = |n: &Node| match n.kind {
            NodeKind::Ellipse => [r.w.min(r.h) / 2.; 4],
            _ => shapes::corner_radii(n, &r),
        };
        match n.kind {
            NodeKind::Page => {}
            NodeKind::Group => self.children(id, alpha, t, clip),
            NodeKind::Frame => {
                let radii = radii(n);
                self.shadows(n, &r, Some(radii), rounded(&r, radii).as_ref(), alpha, t, clip);
                if let Some(path) = rounded(&r, radii) {
                    if let Some(paint) = self.ground(n, &r, alpha) {
                        self.fill(&path, &paint, t, clip);
                    }
                    if n.clip != Some(false) {
                        // What a frame holds is cut to its rounded corners.
                        let mut mask = match clip {
                            Some(clip) => clip.clone(),
                            None => {
                                let Some(mut m) = Mask::new(self.pix.width(), self.pix.height()) else { return };
                                m.data_mut().fill(255);
                                m
                            }
                        };
                        mask.intersect_path(&path, FillRule::Winding, true, t);
                        self.model(n, &r, alpha, t, Some(&mask));
                        self.children(id, alpha, t, Some(&mask));
                    } else {
                        self.model(n, &r, alpha, t, clip);
                        self.children(id, alpha, t, clip);
                    }
                } else if n.clip == Some(false) {
                    self.children(id, alpha, t, clip);
                }
                // Its border lies over what it holds.
                self.border(n, &r, radii, alpha, t, clip);
            }
            NodeKind::Ellipse if shapes::arc(n).is_some() => {
                self.ring(n, &r, alpha, t, clip);
                self.label(n, &r, alpha, t, clip);
            }
            NodeKind::Rect | NodeKind::Sticky | NodeKind::Ellipse | NodeKind::Polygon => {
                let (path, boxed) = match n.kind {
                    NodeKind::Polygon => (polygon(&shapes::node_polygon(n, &r)), None),
                    NodeKind::Ellipse => (tiny_skia::Rect::from_xywh(r.x as f32, r.y as f32, r.w as f32, r.h as f32).and_then(PathBuilder::from_oval), None),
                    _ => (rounded(&r, radii(n)), Some(radii(n))),
                };
                if let Some(path) = path {
                    self.shadows(n, &r, boxed, Some(&path), alpha, t, clip);
                    if let Some(paint) = self.ground(n, &r, alpha) {
                        self.fill(&path, &paint, t, clip);
                    }
                    match boxed {
                        Some(radii) => self.border(n, &r, radii, alpha, t, clip),
                        None => self.outline(n, &path, alpha, t, clip),
                    }
                }
                if n.kind == NodeKind::Sticky {
                    let inner = sticky_inner(&r);
                    self.words(n, &inner, shot.placed.wrap_width(n, &r), alpha, t, clip);
                } else {
                    self.label(n, &r, alpha, t, clip);
                }
            }
            NodeKind::Icon => self.icon(n, &r, alpha, t, clip),
            NodeKind::Text => {
                if let Some(color) = n.fill.as_deref().and_then(|f| ink(f, alpha)) {
                    if let Some(path) = rounded(&r, [0.; 4]) {
                        self.fill(&path, &solid(color), t, clip);
                    }
                }
                self.text_shadows(n, &r, alpha, t, clip);
                self.words(n, &r, shot.placed.wrap_width(n, &r), alpha, t, clip);
            }
            NodeKind::Line | NodeKind::Path => self.line(n, &r, alpha, t, clip),
            NodeKind::Image => self.image(n, &r, radii(n), alpha, t, clip),
        }
    }

    fn children(&mut self, id: &str, alpha: f32, t: Transform, clip: Option<&Mask>) {
        if self.alone { return; }
        for child in self.shot.scene.children(id) {
            self.node(child, alpha, t, clip);
        }
    }

    /// What a node is filled with: its gradient, else its fill.
    fn ground(&self, n: &Node, r: &Rect, alpha: f32) -> Option<Paint<'static>> {
        let shader = match &n.gradient {
            Some(g) if g.stops.len() >= 2 => {
                let mut stops = g.stops.clone();
                stops.sort_by(|a, b| a.at.total_cmp(&b.at));
                let list: Vec<GradientStop> = stops.iter().map(|s| GradientStop::new(s.at.clamp(0., 1.) as f32, ink(&s.color, alpha).unwrap_or(tiny_skia::Color::TRANSPARENT))).collect();
                let (sx, sy) = g.center_or_middle();
                let (cx, cy) = ((r.x + r.w * sx) as f32, (r.y + r.h * sy) as f32);
                let shader = match g.kind {
                    GradientKind::Linear => {
                        // As CSS reads it: 180 runs top to bottom, the line long enough to reach the far corners.
                        let a = g.angle.unwrap_or(180.).to_radians();
                        let (dx, dy) = (a.sin(), -a.cos());
                        let half = (r.w * dx.abs() + r.h * dy.abs()) / 2.;
                        let (mx, my) = (r.cx(), r.cy());
                        let start = Point::from_xy((mx - dx * half) as f32, (my - dy * half) as f32);
                        let end = Point::from_xy((mx + dx * half) as f32, (my + dy * half) as f32);
                        LinearGradient::new(start, end, list, SpreadMode::Pad, Transform::identity())
                    }
                    GradientKind::Radial => {
                        let reach = g.radius.unwrap_or(1.).clamp(0.05, 4.);
                        let (rx, ry) = ((r.w / 2. * reach).max(0.01) as f32, (r.h / 2. * reach).max(0.01) as f32);
                        RadialGradient::new(Point::zero(), 0., Point::zero(), 1., list, SpreadMode::Pad, Transform::from_row(rx, 0., 0., ry, cx, cy))
                    }
                    GradientKind::Conic => {
                        // A sweep starts at 3 o'clock; a conic gradient at 12, turned by its angle.
                        let turn = (g.angle.unwrap_or(0.) - 90.) as f32;
                        SweepGradient::new(Point::zero(), 0., 360., list, SpreadMode::Pad, Transform::from_translate(cx, cy).pre_rotate(turn))
                    }
                };
                match shader {
                    Some(shader) => shader,
                    None => Shader::SolidColor(ink(&ground_of(n)?, alpha)?),
                }
            }
            Some(_) => Shader::SolidColor(ink(&ground_of(n)?, alpha)?),
            None => Shader::SolidColor(ink(&fill_of(n)?, alpha)?),
        };
        Some(Paint { shader, anti_alias: true, ..Paint::default() })
    }

    /// A stroke `width` page px wide, with the node's own ends, joins and dashes.
    fn pen(&self, n: &Node, width: f64, cap: LineCap) -> Option<Stroke> {
        if !width.is_finite() || width <= 0. {
            return None;
        }
        let line_cap = match n.stroke_cap {
            Some(StrokeCap::Butt) => LineCap::Butt,
            Some(StrokeCap::Round) => LineCap::Round,
            Some(StrokeCap::Square) => LineCap::Square,
            None => cap,
        };
        let line_join = if line_cap == LineCap::Round { LineJoin::Round } else { LineJoin::Miter };
        let dash = n.dash.as_ref().filter(|d| !d.is_empty() && d.iter().all(|p| p.is_finite() && *p >= 0.) && d.iter().sum::<f64>() > 0.).and_then(|d| {
            let mut parts: Vec<f32> = d.iter().map(|p| *p as f32).collect();
            if parts.len() % 2 == 1 {
                parts.extend(parts.clone());
            }
            StrokeDash::new(parts, 0.)
        });
        Some(Stroke { width: width as f32, line_cap, line_join, dash, ..Stroke::default() })
    }

    /// A box's border, inside its edge.
    fn border(&mut self, n: &Node, r: &Rect, radii: [f64; 4], alpha: f32, t: Transform, clip: Option<&Mask>) {
        let Some(color) = n.stroke.as_deref().and_then(|s| ink(s, alpha)) else { return };
        let paint = solid(color);
        if let Some(sides) = n.stroke_widths.as_ref().filter(|s| s.len() >= 4 && !s[..4].windows(2).all(|w| w[0] == w[1])) {
            // A weight of its own on each side: four bars inside the box.
            let [top, right, bottom, left] = [sides[0], sides[1], sides[2], sides[3]].map(|v| if v.is_finite() { v.clamp(0., r.w.min(r.h)) } else { 0. });
            for bar in [Rect::new(r.x, r.y, r.w, top), Rect::new(r.right() - right, r.y, right, r.h), Rect::new(r.x, r.bottom() - bottom, r.w, bottom), Rect::new(r.x, r.y, left, r.h)] {
                if let Some(path) = rounded(&bar, [0.; 4]) {
                    self.fill(&path, &paint, t, clip);
                }
            }
            return;
        }
        let width = n.stroke_widths.as_ref().and_then(|s| s.first().copied()).or(n.stroke_width).unwrap_or(1.);
        let Some(stroke) = self.pen(n, width.min(r.w.min(r.h) / 2.), LineCap::Butt) else { return };
        let half = width.min(r.w.min(r.h) / 2.) / 2.;
        let inner = Rect::new(r.x + half, r.y + half, r.w - 2. * half, r.h - 2. * half);
        if let Some(path) = rounded(&inner, radii.map(|v| (v - half).max(0.))) {
            self.pix.stroke_path(&path, &paint, &stroke, t, clip);
        }
    }

    /// A shape's stroke, on its edge.
    fn outline(&mut self, n: &Node, path: &tiny_skia::Path, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let Some(color) = n.stroke.as_deref().and_then(|s| ink(s, alpha)) else { return };
        if let Some(stroke) = self.pen(n, n.stroke_width.unwrap_or(1.), LineCap::Butt) {
            self.pix.stroke_path(path, &solid(color), &stroke, t, clip);
        }
    }

    /// A node's outer shadows: its shape's mask, moved, grown when it is a box, blurred and
    /// laid down in the shadow's colour.
    #[allow(clippy::too_many_arguments)]
    fn shadows(&mut self, n: &Node, r: &Rect, boxed: Option<[f64; 4]>, path: Option<&tiny_skia::Path>, alpha: f32, t: Transform, clip: Option<&Mask>) {
        for shadow in shapes::effective_shadows(n).iter().filter(|s| !s.inset) {
            let grown = match boxed {
                Some(radii) if shadow.spread.is_finite() && shadow.spread != 0. => {
                    let s = shadow.spread.max(-r.w.min(r.h) / 2.);
                    rounded(&r.inflate(s), radii.map(|v| if v > 0. { (v + s).max(0.) } else { 0. }))
                }
                _ => path.cloned(),
            };
            if let Some(grown) = grown {
                self.cast(&grown, shadow, alpha, t, clip);
            }
        }
    }

    /// A text's glow or shadow: its words' outlines cast.
    fn text_shadows(&mut self, n: &Node, r: &Rect, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let list = shapes::effective_shadows(n);
        if list.is_empty() {
            return;
        }
        let Some(shaped) = self.shot.fonts.shape(n, self.shot.placed.wrap_width(n, r)) else { return };
        let mut pb = PathBuilder::new();
        let box_w = self.shot.placed.wrap_width(n, r).unwrap_or(r.w) as f32;
        for line in &shaped.lines {
            let dx = shift(n.align, box_w, line.w);
            for (_, path) in &line.paths {
                if let Some(moved) = path.clone().transform(Transform::from_translate(r.x as f32 + dx, r.y as f32)) {
                    pb.push_path(&moved);
                }
            }
        }
        let Some(all) = pb.finish() else { return };
        for shadow in list.iter().filter(|s| !s.inset) {
            self.cast(&all, shadow, alpha, t, clip);
        }
    }

    fn cast(&mut self, path: &tiny_skia::Path, shadow: &Shadow, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let Some(color) = ink(&shadow.color, alpha) else { return };
        let s = self.scale();
        let (ox, oy) = (shadow.x as f32 * s, shadow.y as f32 * s);
        if !(ox.is_finite() && oy.is_finite()) {
            return;
        }
        let moved = t.post_translate(ox, oy);
        let (w, h) = (self.pix.width(), self.pix.height());
        let sigma = (shadow.blur.clamp(0., 200.) as f32 / 2.) * s;
        let Some(bounds) = path.clone().transform(moved).map(|p| p.bounds()) else { return };
        let reach = sigma * 3. + 2.;
        let x0 = (bounds.left() - reach).floor().clamp(0., w as f32) as usize;
        let y0 = (bounds.top() - reach).floor().clamp(0., h as f32) as usize;
        let x1 = (bounds.right() + reach).ceil().clamp(0., w as f32) as usize;
        let y1 = (bounds.bottom() + reach).ceil().clamp(0., h as f32) as usize;
        if x1 <= x0 || y1 <= y0 {
            return;
        }
        let Some(mut mask) = Mask::new(w, h) else { return };
        mask.fill_path(path, FillRule::Winding, true, moved);
        blur(mask.data_mut(), w as usize, (x0, y0, x1, y1), sigma);
        if let Some(clip) = clip {
            for (m, c) in mask.data_mut().iter_mut().zip(clip.data()) {
                *m = ((u16::from(*m) * u16::from(*c) + 127) / 255) as u8;
            }
        }
        if let Some(area) = tiny_skia::Rect::from_xywh(x0 as f32, y0 as f32, (x1 - x0) as f32, (y1 - y0) as f32) {
            self.pix.fill_rect(area, &solid(color), Transform::identity(), Some(&mask));
        }
    }

    /// An ellipse's arc: a slice of a pie, or a stretch of a ring.
    fn ring(&mut self, n: &Node, r: &Rect, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let Some((start, sweep, inner)) = shapes::arc(n) else { return };
        let Some(paint) = self.ground(n, r, alpha) else { return };
        let around = |share: f64, degrees: f64| {
            let turn = degrees.to_radians();
            (r.cx() + r.w / 2. * share * turn.sin(), r.cy() - r.h / 2. * share * turn.cos())
        };
        let steps = ((sweep.abs() / 3.).ceil() as usize).clamp(2, 720);
        let along = |step: usize| start + sweep * step as f64 / steps as f64;
        let mut outline: Vec<(f64, f64)> = (0..=steps).map(|step| around(1., along(step))).collect();
        if inner > 0. {
            outline.extend((0..=steps).rev().map(|step| around(inner, along(step))));
        } else {
            outline.push((r.cx(), r.cy()));
        }
        let mut pb = PathBuilder::new();
        if let Some(path) = polygon(&outline) {
            pb.push_path(&path);
        }
        // A ring's round ends are half discs past where it stops.
        if inner > 0. && n.arc.as_ref().and_then(|arc| arc.cap) == Some(StrokeCap::Round) && sweep.abs() < 360. {
            let (middle, half) = ((1. + inner) / 2., (1. - inner) / 2.);
            for end in [start, start + sweep] {
                let (x, y) = around(middle, end);
                if let Some(disc) = tiny_skia::Rect::from_xywh((x - r.w / 2. * half) as f32, (y - r.h / 2. * half) as f32, (r.w * half) as f32, (r.h * half) as f32).and_then(PathBuilder::from_oval) {
                    pb.push_path(&disc);
                }
            }
        }
        if let Some(path) = pb.finish() {
            self.fill(&path, &paint, t, clip);
        }
    }

    /// A line or a drawing: its fill when it closes, its stroke, its arrowheads.
    fn line(&mut self, n: &Node, r: &Rect, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let shot = self.shot;
        let mut pb = PathBuilder::new();
        let f = |v: f64| v as f32;
        if shapes::routed(n) {
            // A connector runs wherever its ends are.
            let (points, curved) = shapes::line_points(shot.scene, shot.placed, n);
            let Some(first) = points.first() else { return };
            pb.move_to(f(first.0), f(first.1));
            match (curved, points.as_slice()) {
                (true, [_, a, b, end]) => pb.cubic_to(f(a.0), f(a.1), f(b.0), f(b.1), f(end.0), f(end.1)),
                _ => points[1..].iter().for_each(|to| pb.line_to(f(to.0), f(to.1))),
            }
        } else {
            let Some((start, pieces)) = shapes::path_segments(n, (r.x, r.y)) else { return };
            pb.move_to(f(start.0), f(start.1));
            for piece in pieces {
                match piece {
                    Seg::Line(to) => pb.line_to(f(to.0), f(to.1)),
                    Seg::Quad(by, to) => pb.quad_to(f(by.0), f(by.1), f(to.0), f(to.1)),
                    Seg::Cubic(a, b, to) => pb.cubic_to(f(a.0), f(a.1), f(b.0), f(b.1), f(to.0), f(to.1)),
                }
            }
        }
        let Some(path) = pb.finish() else { return };
        let color = ink(n.stroke.as_deref().unwrap_or(STROKE), alpha);
        for shadow in shapes::effective_shadows(n).iter().filter(|s| !s.inset) {
            if let Some(outline) = self.pen(n, shapes::line_width(n), LineCap::Round).and_then(|pen| path.stroke(&pen, 1.)) {
                self.cast(&outline, shadow, alpha, t, clip);
            }
        }
        if let Some(fill) = n.fill.as_deref().filter(|_| shapes::fillable_line(n) && shapes::closed_shape(n)).and_then(|c| ink(c, alpha)) {
            self.fill(&path, &solid(fill), t, clip);
        }
        let Some(color) = color else { return };
        if n.stroke_width.is_some_and(|width| width <= 0.) {
            return;
        }
        // A line being drawn on: the share of its length its pose gives.
        let trim = shot.poses.and_then(|poses| poses.get(&n.id)).and_then(|pose| pose.trim).filter(|trim| *trim < 1.);
        if let Some(trim) = trim {
            let drawn = length(&path) * trim.max(0.) as f32;
            if let Some(mut pen) = self.pen(n, shapes::line_width(n), LineCap::Round).filter(|_| drawn > 0.) {
                pen.dash = StrokeDash::new(vec![drawn, length(&path) + 1.], 0.);
                self.pix.stroke_path(&path, &solid(color), &pen, t, clip);
            }
            return;
        }
        if let Some(pen) = self.pen(n, shapes::line_width(n), if n.dash.is_some() { LineCap::Butt } else { LineCap::Round }) {
            self.pix.stroke_path(&path, &solid(color), &pen, t, clip);
        }
        for head in shapes::arrowheads(shot.scene, shot.placed, n, r) {
            if let Some(path) = polygon(&head) {
                self.fill(&path, &solid(color), t, clip);
            }
        }
    }

    /// An icon: its outline on the 24-unit grid, scaled to its box and stroked in its colour.
    fn icon(&mut self, n: &Node, r: &Rect, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let data = n.icon_path.as_deref().or_else(|| n.icon.as_deref().and_then(icons::path)).unwrap_or_default();
        let color = ink(&n.stroke.clone().unwrap_or_else(|| text_color(self.shot.scene, n)), alpha);
        let Ok(bez) = kurbo::BezPath::from_svg(data) else {
            if let (Some(path), Some(grey)) = (rounded(r, [0.; 4]), absent(alpha)) {
                self.fill(&path, &solid(grey), t, clip);
            }
            return;
        };
        let weight = n.stroke_width.unwrap_or(2.);
        let scale = (r.w.min(r.h) / 24.).max(0.01);
        let (left, top) = (r.cx() - 12. * scale, r.cy() - 12. * scale);
        let at = |p: kurbo::Point| ((left + p.x * scale) as f32, (top + p.y * scale) as f32);
        let mut pb = PathBuilder::new();
        for el in bez.iter() {
            match el {
                kurbo::PathEl::MoveTo(p) => {
                    let (x, y) = at(p);
                    pb.move_to(x, y);
                }
                kurbo::PathEl::LineTo(p) => {
                    let (x, y) = at(p);
                    pb.line_to(x, y);
                }
                kurbo::PathEl::QuadTo(a, p) => {
                    let ((ax, ay), (x, y)) = (at(a), at(p));
                    pb.quad_to(ax, ay, x, y);
                }
                kurbo::PathEl::CurveTo(a, b, p) => {
                    let ((ax, ay), (bx, by), (x, y)) = (at(a), at(b), at(p));
                    pb.cubic_to(ax, ay, bx, by, x, y);
                }
                kurbo::PathEl::ClosePath => pb.close(),
            }
        }
        let (Some(path), Some(color)) = (pb.finish(), color) else { return };
        if let Some(pen) = self.pen(n, weight * scale, LineCap::Round) {
            self.pix.stroke_path(&path, &solid(color), &pen, t, clip);
        }
    }

    /// A frame's 3D object, as its `view` says it is first seen.
    fn model(&mut self, n: &Node, r: &Rect, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let Some(model) = n.model.as_deref() else { return };
        // Read once for every picture drawn of it, and posed for this one.
        let (kept, read) = crate::keep::model(self.shot.assets, model);
        if !read {
            self.placeholders += 1;
            if let (Some(frame), Some(grey)) = (rounded(r, [0.; 4]), absent(alpha)) {
                self.fill(&frame, &solid(grey), t, clip);
            }
        }
        let posed = kept.pose(model, (self.shot.at_ms.unwrap_or(0.) / 1e3) as f32);
        let mesh = posed.as_ref().unwrap_or(&kept);
        // Straight, only what the picture shows of it is drawn; turned, all of it, up to a side.
        let straight = t.kx == 0. && t.ky == 0. && t.sx > 0. && t.sy > 0.;
        let scale = if straight { t.sx } else { self.scale().min(2048. / (r.w.max(r.h) as f32).max(1.)) };
        let size = [r.w as f32 * scale, r.h as f32 * scale];
        let (left, top) = if straight { ((r.x as f32 * t.sx + t.tx).round(), (r.y as f32 * t.sy + t.ty).round()) } else { (0., 0.) };
        let most = if straight { [self.pix.width() as f32, self.pix.height() as f32] } else { [f32::MAX; 2] };
        let within = |at: f32, side: f32, most: f32| ((-at).max(0.), (most - at).min(side).max(0.));
        let ((x0, x1), (y0, y1)) = (within(left, size[0], most[0]), within(top, size[1], most[1]));
        if x1 - x0 < 1. || y1 - y0 < 1. {
            return;
        }
        let sight = relay_solid::Sight::of(model);
        let part = [x0 as u32, y0 as u32, (x1 - x0).ceil() as u32, (y1 - y0).ceil() as u32];
        let mut drawn = relay_solid::draw(mesh, &relay_solid::Shot { size, part, sight, lit: None, bgra: false });
        for px in drawn.pixels.as_chunks_mut::<4>().0 {
            let a = u16::from(px[3]);
            for c in &mut px[..3] {
                *c = ((u16::from(*c) * a + 127) / 255) as u8;
            }
        }
        let Some(pic) = tiny_skia::IntSize::from_wh(drawn.width, drawn.height).and_then(|size| Pixmap::from_vec(drawn.pixels, size)) else { return };
        let paint = tiny_skia::PixmapPaint { opacity: alpha, quality: if straight { FilterQuality::Nearest } else { FilterQuality::Bilinear }, ..Default::default() };
        let place = if straight { Transform::from_translate(left + part[0] as f32, top + part[1] as f32) } else { t.pre_translate(r.x as f32, r.y as f32).pre_scale(1. / scale, 1. / scale) };
        self.pix.draw_pixmap(0, 0, pic.as_ref(), &paint, place, clip);
        // Under each flat view, what it is and how large.
        let by = 1. / f64::from(scale);
        for pane in relay_solid::panes(mesh, size, sight).iter().filter(|pane| !pane.name().is_empty()) {
            let [x, y, w, h] = pane.drawn.map(f64::from);
            let mut label = Node::new(NodeKind::Text);
            (label.text, label.font_size, label.color, label.align) = (Some(pane.says()), Some(f64::from(pane.text) * by), Some(text_on(self.shot.scene, &n.id).into()), Some(TextAlign::Center));
            let room = f64::from(pane.area[2]).max(w) * by;
            let under = Rect::new(r.x + (x + w / 2.) * by - room / 2., r.y + (y + h + f64::from(pane.text) * 0.5) * by, room, f64::from(pane.text) * by * 1.4);
            self.words(&label, &under, Some(room), alpha * 0.7, t, clip);
        }
    }

    /// A picture in its box, as its `fit` says, cut to the box's corners; a quiet box when it
    /// is not there or not read. Decoded once for every picture drawn of it.
    fn image(&mut self, n: &Node, r: &Rect, radii: [f64; 4], alpha: f32, t: Transform, clip: Option<&Mask>) {
        let Some(frame) = rounded(r, radii) else { return };
        self.shadows(n, r, Some(radii), Some(&frame), alpha, t, clip);
        let read = n.src.as_deref().filter(|src| !src.to_ascii_lowercase().ends_with(".svg")).and_then(|src| crate::keep::picture(&self.shot.assets.join(src)));
        let Some(kept) = read else {
            self.placeholders += 1;
            if let Some(grey) = absent(alpha) {
                self.fill(&frame, &solid(grey), t, clip);
            }
            return;
        };
        let pic: &Pixmap = &kept;
        let (wide, tall) = (f64::from(pic.width()), f64::from(pic.height()));
        let drawn = match n.fit.unwrap_or(ImageFit::Cover) {
            ImageFit::Cover => Some((r.w / wide).max(r.h / tall)),
            ImageFit::Contain => Some((r.w / wide).min(r.h / tall)),
            ImageFit::Stretch => None,
        }
        .map_or(*r, |share| Rect::new(r.cx() - wide * share / 2., r.cy() - tall * share / 2., wide * share, tall * share));
        if !finite(&drawn) || drawn.w <= 0. || drawn.h <= 0. {
            return;
        }
        let place = Transform::from_row((drawn.w / wide) as f32, 0., 0., (drawn.h / tall) as f32, drawn.x as f32, drawn.y as f32);
        let paint = Paint { shader: Pattern::new(pic.as_ref(), SpreadMode::Pad, FilterQuality::Bicubic, alpha, place), anti_alias: true, ..Paint::default() };
        // Contain leaves bars of the box empty: only where the picture is gets painted.
        let cut = match rounded(&drawn, [0.; 4]) {
            Some(inside) if n.fit == Some(ImageFit::Contain) => {
                let Some(mut mask) = Mask::new(self.pix.width(), self.pix.height()) else { return };
                mask.fill_path(&inside, FillRule::Winding, true, t);
                if let Some(clip) = clip {
                    for (m, c) in mask.data_mut().iter_mut().zip(clip.data()) {
                        *m = ((u16::from(*m) * u16::from(*c) + 127) / 255) as u8;
                    }
                }
                Some(mask)
            }
            _ => None,
        };
        self.pix.fill_path(&frame, &paint, FillRule::Winding, t, cut.as_ref().or(clip));
    }

    /// A shape's words, centred in it both ways.
    fn label(&mut self, n: &Node, r: &Rect, alpha: f32, t: Transform, clip: Option<&Mask>) {
        if let Some(inner) = shapes::label_box(n, r, self.shot.fonts) {
            let mut centred = n.clone();
            centred.align = Some(n.align.unwrap_or(TextAlign::Center));
            self.words(&centred, &inner, Some(inner.w), alpha, t, clip);
        }
    }

    /// A node's words in `r`, wrapped where the layout wrapped them: each line `line` px under
    /// the last from the box's top, aligned within the wrap width.
    fn words(&mut self, n: &Node, r: &Rect, wrap: Option<f64>, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let Some(shaped) = self.shot.fonts.shape(n, wrap) else { return };
        let own = text_color(self.shot.scene, n);
        let box_w = wrap.unwrap_or(r.w) as f32;
        for line in &shaped.lines {
            let at = t.pre_translate(r.x as f32 + shift(n.align, box_w, line.w), r.y as f32);
            let color_of = |meta: usize| ink(meta.checked_sub(1).and_then(|i| shaped.colors.get(i)).cloned().flatten().as_deref().unwrap_or(&own), alpha);
            for (meta, path) in &line.paths {
                if let Some(color) = color_of(*meta) {
                    self.pix.fill_path(path, &solid(color), FillRule::Winding, at, clip);
                }
            }
            for ([x, y, w, h], meta) in &line.marks {
                if let (Some(color), Some(bar)) = (color_of(*meta), tiny_skia::Rect::from_xywh(*x, *y, *w, *h)) {
                    self.pix.fill_rect(bar, &solid(color), at, clip);
                }
            }
        }
    }
}

/// How far a line of `line_w` px moves right to sit as `align` says in `box_w` px.
fn shift(align: Option<TextAlign>, box_w: f32, line_w: f32) -> f32 {
    let room = (box_w - line_w).max(0.);
    match align {
        Some(TextAlign::Center) => room / 2.,
        Some(TextAlign::Right) => room,
        _ => 0.,
    }
}

#[cfg(test)]
#[path = "paint_tests.rs"]
mod tests;

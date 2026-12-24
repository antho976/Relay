//! A page's area rasterized with tiny-skia, the way `apps/relay-desktop/src/canvas.rs` paints it
//! on screen, from the same shared helpers (`relay_client::design`).
//!
//! What it leaves out or draws short of v4's canvas:
//! - words wrap and space as cosmic-text shapes them, which can differ by a pixel or a break from
//!   Pango's; the "…" of a cut line that runs right to left is in the colour of the text's first words;
//! - a picture that is unreadable or not there is a quiet grey box (counted in
//!   `Drawn::placeholders`), as is a 3D model whose file does not read, and an icon whose path does not read is one too.
//!
//! Its parts: `effects` (shadows, blur, blend, frosted glass) and `strokes` (borders, outlines,
//! lines and their pens).

pub(crate) mod effects;
mod strokes;

use crate::fonts::Fonts;
use relay_bus::design::{parse_color, Gradient, GradientKind, ImageFit, Node, NodeKind, Pose, StrokeAlign, TextAlign};
use relay_client::design::color::{fill_of, ground_of, text_color, text_on, CANVAS};
use relay_client::design::layout::{sticky_inner, Placed};
use relay_client::design::shapes;
use relay_client::design::{boxes, icons, Rect, Scene};
use std::collections::HashMap;
use std::path::Path;
use tiny_skia::{
    FillRule, FilterQuality, GradientStop, LinearGradient, Mask, Paint, PathBuilder, Pattern, Pixmap, Point, RadialGradient, Shader, SpreadMode, SweepGradient, Transform,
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

/// What frame `id` holds alone, on nothing, cut to its rounded corners. Its own ground is under
/// it only where something in it mixes with that.
pub fn held(shot: &Shot, id: &str, (w, h): (u32, u32)) -> Result<Drawn, String> {
    let pixmap = Pixmap::new(w.max(1), h.max(1)).ok_or("the picture has no size")?;
    let s = shot.scale as f32;
    let t = Transform::from_row(s, 0., 0., s, -shot.area.x as f32 * s, -shot.area.y as f32 * s);
    let mut painter = Painter { shot, pix: pixmap, placeholders: 0, alone: false };
    let frame = shot.scene.node(id).zip(shot.placed.rect(id)).and_then(|(n, r)| Some((n, r, painter.shape(n, &r)?)));
    if let Some((n, r, path)) = frame {
        if let Some(ground) = painter.ground(n, &r, 1.).filter(|_| painter.mixes(id)) {
            painter.fill(&path, &ground, t, None);
        }
        if let Some(mask) = painter.inside(&path, t, None) {
            painter.children(id, 1., t, Some(&mask));
        }
    }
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
    cornered(r, radii.map(|v| if v.is_finite() { v.clamp(0., most) } else { 0. }).map(|v| (v, v)))
}

/// A box whose corners (in the same order) are each a quarter of an ellipse so far across and down.
fn cornered(r: &Rect, corners: [(f64, f64); 4]) -> Option<tiny_skia::Path> {
    if !finite(r) || r.w <= 0. || r.h <= 0. {
        return None;
    }
    let (x, y, w, h) = (r.x as f32, r.y as f32, r.w as f32, r.h as f32);
    let [tl, tr, br, bl] = corners.map(|(across, down)| if across > 0. && down > 0. { (across as f32, down as f32) } else { (0., 0.) });
    if [tl, tr, br, bl].iter().all(|c| c.0 <= 0.) {
        return tiny_skia::Rect::from_xywh(x, y, w, h).map(PathBuilder::from_rect);
    }
    // A quarter circle as one cubic: its handles this share of the radius along.
    const K: f32 = 1. - 0.552_284_8;
    let mut pb = PathBuilder::new();
    pb.move_to(x + tl.0, y);
    pb.line_to(x + w - tr.0, y);
    pb.cubic_to(x + w - tr.0 * K, y, x + w, y + tr.1 * K, x + w, y + tr.1);
    pb.line_to(x + w, y + h - br.1);
    pb.cubic_to(x + w, y + h - br.1 * K, x + w - br.0 * K, y + h, x + w - br.0, y + h);
    pb.line_to(x + bl.0, y + h);
    pb.cubic_to(x + bl.0 * K, y + h, x, y + h - bl.1 * K, x, y + h - bl.1);
    pb.line_to(x, y + tl.1);
    pb.cubic_to(x, y + tl.1 * K, x + tl.0 * K, y, x + tl.0, y);
    pb.close();
    pb.finish()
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

/// A gradient over the box `r`; `None` with fewer than two stops, or where it has no size.
fn shade(g: &Gradient, r: &Rect, alpha: f32) -> Option<Shader<'static>> {
    if g.stops.len() < 2 {
        return None;
    }
    let mut stops = g.stops.clone();
    stops.sort_by(|a, b| a.at.total_cmp(&b.at));
    let list: Vec<GradientStop> = stops.iter().map(|s| GradientStop::new(s.at.clamp(0., 1.) as f32, ink(&s.color, alpha).unwrap_or(tiny_skia::Color::TRANSPARENT))).collect();
    let (sx, sy) = g.center_or_middle();
    let (cx, cy) = ((r.x + r.w * sx) as f32, (r.y + r.h * sy) as f32);
    match g.kind {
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
            let reach = g.radius_or_edges();
            let (rx, ry) = ((r.w / 2. * reach).max(0.5) as f32, (r.h / 2. * reach).max(0.5) as f32);
            RadialGradient::new(Point::zero(), 0., Point::zero(), 1., list, SpreadMode::Pad, Transform::from_row(rx, 0., 0., ry, cx, cy))
        }
        GradientKind::Conic => {
            // A sweep starts at 3 o'clock; a conic gradient at 12, turned by its angle.
            let turn = (g.angle.unwrap_or(0.) - 90.) as f32;
            SweepGradient::new(Point::zero(), 0., 360., list, SpreadMode::Pad, Transform::from_translate(cx, cy).pre_rotate(turn))
        }
    }
}

/// `t` with what it draws mirrored about `r`'s centre as `n` is flipped.
fn flipped(n: &Node, r: &Rect, t: Transform) -> Transform {
    let way = |flip: Option<bool>| if flip == Some(true) { -1. } else { 1. };
    let (cx, cy) = (r.cx() as f32, r.cy() as f32);
    t.pre_translate(cx, cy).pre_scale(way(n.flip_x), way(n.flip_y)).pre_translate(-cx, -cy)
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
        let own = n.opacity.unwrap_or(1.).clamp(0., 1.) as f32;
        let alpha = alpha * own;
        if alpha.is_nan() || alpha <= 0. {
            return;
        }
        let turn = shapes::rotation(n);
        let t = if turn.is_finite() && turn != 0. { parent.pre_concat(Transform::from_rotate_at(turn as f32, r.cx() as f32, r.cy() as f32)) } else { parent };
        if !t.is_finite() {
            return;
        }
        if effects::frost(n).is_some() && !self.alone {
            if let Some(path) = self.shape(n, &r) {
                self.glass(n, &path, alpha, t, clip);
            }
        }
        // One piece first: what mixes or is softened, what fades with layers inside (or each would
        // show through the one over it), and what holds a layer that mixes with what is in here.
        let holds = !self.alone && !shot.scene.children(id).is_empty();
        let soft = n.blur.is_some_and(|b| b.is_finite() && b > 0.);
        if !self.alone && (soft || effects::mode(n) != tiny_skia::BlendMode::SourceOver || (own < 1. && holds) || self.mixes(id)) {
            return self.apart(n, &r, alpha, (parent, t), clip);
        }
        self.looks(n, &r, alpha, t, clip);
    }

    /// The outline of a frame, a shape or a picture in its box.
    fn shape(&self, n: &Node, r: &Rect) -> Option<tiny_skia::Path> {
        match n.kind {
            NodeKind::Ellipse if shapes::arc(n).is_some() => self.ring(n, r),
            NodeKind::Ellipse => tiny_skia::Rect::from_xywh(r.x as f32, r.y as f32, r.w as f32, r.h as f32).and_then(PathBuilder::from_oval),
            NodeKind::Polygon => polygon(&shapes::node_polygon(n, r)),
            _ => rounded(r, shapes::corner_radii(n, r)),
        }
    }

    /// `n` in its box `r`, and what it holds.
    fn looks(&mut self, n: &Node, r: &Rect, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let (shot, id, r) = (self.shot, n.id.as_str(), *r);
        match n.kind {
            NodeKind::Page => {}
            NodeKind::Group => self.children(id, alpha, t, clip),
            NodeKind::Frame => {
                let radii = shapes::corner_radii(n, &r);
                if let Some(path) = self.shape(n, &r) {
                    self.shadows(n, &r, Some(radii), Some(&path), alpha, t, clip);
                    if let Some(paint) = self.ground(n, &r, alpha) {
                        self.fill(&path, &paint, t, clip);
                    }
                    self.inner_shadows(n, &r, Some(radii), &path, alpha, t, clip);
                    // What a frame holds is cut to its rounded corners.
                    let mask = if n.clip != Some(false) {
                        let Some(mask) = self.inside(&path, t, clip) else { return };
                        Some(mask)
                    } else {
                        None
                    };
                    let clip = mask.as_ref().or(clip);
                    self.model(n, &r, alpha, t, clip);
                    self.children(id, alpha, t, clip);
                } else if n.clip == Some(false) {
                    self.children(id, alpha, t, clip);
                }
                // Its border lies over what it holds.
                self.border(n, &r, alpha, t, clip);
            }
            NodeKind::Rect | NodeKind::Sticky | NodeKind::Ellipse | NodeKind::Polygon => {
                let boxed = matches!(n.kind, NodeKind::Rect | NodeKind::Sticky).then(|| shapes::corner_radii(n, &r));
                if let Some(path) = self.shape(n, &r) {
                    self.shadows(n, &r, boxed, Some(&path), alpha, t, clip);
                    if let Some(paint) = self.ground(n, &r, alpha) {
                        self.fill(&path, &paint, t, clip);
                    }
                    self.inner_shadows(n, &r, boxed, &path, alpha, t, clip);
                    match boxed {
                        Some(_) => self.border(n, &r, alpha, t, clip),
                        None => self.outline(n, &r, &path, alpha, t, clip),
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
                self.letters(n, &r, alpha, t, clip);
            }
            NodeKind::Line | NodeKind::Path => self.line(n, &r, alpha, t, clip),
            NodeKind::Image => self.image(n, &r, alpha, t, clip),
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
            Some(g) => match shade(g, r, alpha) {
                Some(shader) => shader,
                None => Shader::SolidColor(ink(&ground_of(n)?, alpha)?),
            },
            None => Shader::SolidColor(ink(&fill_of(n)?, alpha)?),
        };
        Some(Paint { shader, anti_alias: true, ..Paint::default() })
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
        let scale = (r.w.min(r.h) / 24.).max(0.01) as f32;
        let mut pb = PathBuilder::new();
        let f = |p: kurbo::Point| (p.x as f32, p.y as f32);
        for el in bez.iter() {
            match el {
                kurbo::PathEl::MoveTo(p) => pb.move_to(f(p).0, f(p).1),
                kurbo::PathEl::LineTo(p) => pb.line_to(f(p).0, f(p).1),
                kurbo::PathEl::QuadTo(a, p) => pb.quad_to(f(a).0, f(a).1, f(p).0, f(p).1),
                kurbo::PathEl::CurveTo(a, b, p) => pb.cubic_to(f(a).0, f(a).1, f(b).0, f(b).1, f(p).0, f(p).1),
                kurbo::PathEl::ClosePath => pb.close(),
            }
        }
        // Weight and dashes in the icon's own grid, so they keep its proportions.
        let (Some(path), Some(color), Some(pen)) = (pb.finish(), color, strokes::pen(n, n.stroke_width.unwrap_or(2.))) else { return };
        let on = |t: Transform| t.pre_translate(r.cx() as f32 - 12. * scale, r.cy() as f32 - 12. * scale).pre_scale(scale, scale);
        // Its shadows fall where the light puts them, whichever way it is flipped.
        let shadows = shapes::effective_shadows(n);
        if !shadows.is_empty() {
            let lines = match &pen.dash {
                Some(dash) => path.dash(dash, 1.).and_then(|path| path.stroke(&pen, 1.)),
                None => path.stroke(&pen, scale),
            };
            if let Some(cast) = lines.and_then(|lines| lines.transform(on(flipped(n, r, Transform::identity())))) {
                for shadow in &shadows {
                    self.cast(&cast, None, shadow, alpha, t, clip);
                }
            }
        }
        self.pix.stroke_path(&path, &solid(color), &pen, on(flipped(n, r, t)), clip);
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

    /// A picture in its box, as its `fit` says, cut to the box's corners, its inner shadows and its
    /// border over it; a quiet box when it is not there or not read. Decoded once for every
    /// picture drawn of it. Flipped, only the picture is: its corners and shadows stay.
    fn image(&mut self, n: &Node, r: &Rect, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let radii = shapes::corner_radii(n, r);
        let Some(frame) = rounded(r, radii) else { return };
        self.shadows(n, r, Some(radii), Some(&frame), alpha, t, clip);
        self.picture(n, r, &frame, alpha, t, clip);
        self.inner_shadows(n, r, Some(radii), &frame, alpha, t, clip);
        self.border(n, r, alpha, t, clip);
    }

    fn picture(&mut self, n: &Node, r: &Rect, frame: &tiny_skia::Path, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let path = n.src.as_deref().map(|src| self.shot.assets.join(src));
        let vector = path.as_deref().filter(|p| p.extension().is_some_and(|e| e.eq_ignore_ascii_case("svg"))).and_then(crate::keep::vector);
        let pixels = path.as_deref().filter(|_| vector.is_none()).and_then(crate::keep::picture);
        let natural = match (&vector, &pixels) {
            (Some(tree), _) => Some((f64::from(tree.size().width()), f64::from(tree.size().height()))),
            (None, Some(pic)) => Some((f64::from(pic.width()), f64::from(pic.height()))),
            _ => None,
        };
        let Some((wide, tall)) = natural else {
            self.placeholders += 1;
            if let Some(grey) = absent(alpha) {
                self.fill(frame, &solid(grey), t, clip);
            }
            return;
        };
        let drawn = shapes::picture_box(n, r, wide, tall);
        if !finite(&drawn) || drawn.w <= 0. || drawn.h <= 0. {
            return;
        }
        // A vector picture is drawn at the size it is seen at, within a side.
        let made = vector.and_then(|tree| {
            let scale = f64::from(self.scale()).min(4096. / drawn.w.max(drawn.h));
            let mut pic = Pixmap::new((drawn.w * scale).ceil().max(1.) as u32, (drawn.h * scale).ceil().max(1.) as u32)?;
            let fit = Transform::from_scale(pic.width() as f32 / tree.size().width(), pic.height() as f32 / tree.size().height());
            resvg::render(&tree, fit, &mut pic.as_mut());
            Some(pic)
        });
        let Some(pic) = made.as_ref().or(pixels.as_deref()) else { return };
        // Toned: a copy, made once for every picture drawn of it.
        let toned = n.adjust.as_ref().and_then(relay_bus::design::Adjust::matrix).map(|matrix| match (&path, &made) {
            (Some(path), None) => crate::keep::toned(path, pic, &matrix),
            _ => std::sync::Arc::new(effects::toned(pic, &matrix)),
        });
        let pic = toned.as_deref().unwrap_or(pic);
        let place = flipped(n, r, Transform::identity()).pre_concat(Transform::from_row((drawn.w / f64::from(pic.width())) as f32, 0., 0., (drawn.h / f64::from(pic.height())) as f32, drawn.x as f32, drawn.y as f32));
        let paint = Paint { shader: Pattern::new(pic.as_ref(), SpreadMode::Pad, FilterQuality::Bicubic, alpha, place), anti_alias: true, ..Paint::default() };
        // Contain leaves bars of the box empty: only where the picture is gets painted.
        let cut = rounded(&drawn, [0.; 4]).filter(|_| n.fit == Some(ImageFit::Contain)).and_then(|inside| self.inside(&inside, t, clip));
        self.pix.fill_path(frame, &paint, FillRule::Winding, t, cut.as_ref().or(clip));
    }

    /// A shape's words, centred in it both ways.
    fn label(&mut self, n: &Node, r: &Rect, alpha: f32, t: Transform, clip: Option<&Mask>) {
        if let Some(inner) = shapes::label_box(n, r, self.shot.fonts) {
            let mut centred = n.clone();
            centred.align = Some(n.align.unwrap_or(TextAlign::Center));
            self.words(&centred, &inner, Some(inner.w), alpha, t, clip);
        }
    }

    /// A text's words, and the outline round them its `stroke` asks for: outside the letters unless
    /// `stroke_align` says, so that letters too clear to see (`color` #00000000) are hollow.
    fn letters(&mut self, n: &Node, r: &Rect, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let wrap = self.shot.placed.wrap_width(n, r);
        let width = n.stroke_width.unwrap_or(1.);
        let color = n.stroke.as_deref().and_then(|s| ink(s, alpha)).filter(|_| width > 0.);
        let Some((color, all)) = color.and_then(|color| Some((color, self.outlines(n, r)?))) else {
            return self.words(n, r, wrap, alpha, t, clip);
        };
        let place = n.stroke_align.unwrap_or(StrokeAlign::Outside);
        self.words(n, r, wrap, alpha, t, clip);
        self.along(n, &all, width, place, &solid(color), t, clip);
    }

    /// A node's words in `r`, wrapped where the layout wrapped them: each line `line` px under
    /// the last from the box's top, aligned within the wrap width.
    fn words(&mut self, n: &Node, r: &Rect, wrap: Option<f64>, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let Some(shaped) = self.shot.fonts.shape(n, wrap) else { return };
        let own = text_color(self.shot.scene, n);
        let box_w = wrap.unwrap_or(r.w) as f32;
        let gradient = n.gradient.as_ref().filter(|_| n.kind == NodeKind::Text).and_then(|g| shade(g, &Rect::new(0., 0., r.w, r.h), alpha));
        for line in &shaped.lines {
            let at = t.pre_translate(r.x as f32 + shift(n.align, box_w, line.w), r.y as f32);
            // The gradient lies over the text's box, wherever in it this line starts.
            let gradient = gradient.clone().map(|mut shader| {
                shader.transform(Transform::from_translate(-shift(n.align, box_w, line.w), 0.));
                shader
            });
            let of_run = |meta: usize| meta.checked_sub(1).and_then(|i| shaped.colors.get(i)).cloned().flatten();
            // A run's own colour, else the text's gradient over all of its words, else its colour.
            let paint_of = |meta: usize| {
                Some(match (of_run(meta), &gradient) {
                    (None, Some(shader)) => Paint { shader: shader.clone(), anti_alias: true, ..Paint::default() },
                    (run, _) => solid(ink(run.as_deref().unwrap_or(&own), alpha)?),
                })
            };
            for (meta, path) in &line.paths {
                if let Some(paint) = paint_of(*meta) {
                    self.pix.fill_path(path, &paint, FillRule::Winding, at, clip);
                }
            }
            for glyph in &line.pictures {
                // A glyph that is a picture (an emoji), at the size it is seen at.
                let Some((pic, left, top)) = self.shot.fonts.glyph(glyph, self.shot.scale as f32) else { continue };
                let by = 1. / self.shot.scale as f32;
                let paint = tiny_skia::PixmapPaint { opacity: alpha, quality: FilterQuality::Bilinear, ..Default::default() };
                self.pix.draw_pixmap(0, 0, pic.as_ref(), &paint, at.pre_translate(glyph.x + left * by, glyph.y - top * by).pre_scale(by, by), clip);
            }
            for ([x, y, w, h], meta) in &line.marks {
                if let (Some(paint), Some(bar)) = (paint_of(*meta), tiny_skia::Rect::from_xywh(*x, *y, *w, *h)) {
                    self.pix.fill_rect(bar, &paint, at, clip);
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

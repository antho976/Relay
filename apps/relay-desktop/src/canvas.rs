//! A design's page painted on a GPUI canvas (docs/V5.md, step 7).
//!
//! Where every node stands is decided by the code v4's canvas and the engine share
//! (`relay_client::design::layout`), with words measured by this window's own fonts; this file
//! only paints: boxes as quads, shapes, lines and icons as paths, words as shaped text.
//!
//! What it paints short of v4's canvas, each for want of it in the toolkit's painter:
//! a blur, a blend and frosted glass are left out (the node is drawn plain); a gradient is its
//! first and last colour along its angle, and a radial or conic one its middle colour; a frame
//! clips to its box, not to its rounded corners; only shapes turn (a turned frame or text is
//! drawn upright); a run of text keeps the size of the text it is in; letters are not spaced;
//! shadows are cast by boxes and circles only; a text cut after two lines or more ends without
//! its "…" (one cut to a single line has it).

use gpui::{
    App, Background, BorderStyle, Bounds, BoxShadow, ContentMask, Corners, Edges, FontStyle, FontWeight, Hsla, LineCap, LineJoin, PathBuilder, PathStyle,
    Pixels, Point, RenderImage, Rgba, SharedString, StrikethroughStyle, StrokeOptions, TextAlign as Align, TextRun, UnderlineStyle, Window, WindowTextSystem,
    WrappedLine, font, linear_color_stop, linear_gradient, point, px, quad, size,
};
use crate::solids::Solids;
use relay_bus::design::{GradientKind, ImageFit, Node, NodeKind, StrokeCap, TextAlign, parse_color, path_data};
use relay_client::design::color::{fill_of, ground_of, text_color, text_on};
use relay_client::design::layout::{Measure, Placed, sticky_inner};
use relay_client::design::shapes::{self, Seg};
use relay_client::design::{Camera, Rect, Scene, icons, text};
use std::cell::RefCell;
use std::collections::HashMap;
use std::hash::{Hash, Hasher};
use std::rc::Rc;
use std::sync::Arc;

/// A colour of the design as the painter's, at a share of its own strength.
pub fn ink(hex: &str, alpha: f32) -> Hsla {
    let [r, g, b, a] = parse_color(hex).unwrap_or([0, 0, 0, 0]);
    Rgba { r: f32::from(r) / 255., g: f32::from(g) / 255., b: f32::from(b) / 255., a: f32::from(a) / 255. * alpha }.into()
}

/// What stands in for a picture that is not there or an icon that cannot be drawn: a quiet box.
fn absent(alpha: f32) -> Hsla {
    Hsla::from(gpui::rgb(crate::theme::INK3)).opacity(0.2 * alpha)
}

/// The words of `n` shaped at `zoom`, wrapped at `wrap` page pixels, with the height of one of
/// their lines; `None` for no words.
fn shaped(fonts: &WindowTextSystem, n: &Node, color: Hsla, wrap: Option<f64>, zoom: f32) -> Option<(Vec<WrappedLine>, Pixels)> {
    let (words, starts) = text::shown(n);
    let size = n.font_size.unwrap_or(16.) as f32;
    let line = px(n.line_height.unwrap_or(1.3) as f32 * size * zoom);
    if words.is_empty() {
        return None;
    }
    let face = |family: Option<&str>, weight: Option<u16>, italic: Option<bool>| {
        let mut face = font(SharedString::from(family.unwrap_or("Geist").to_string()));
        face.weight = FontWeight(f32::from(weight.unwrap_or(400)));
        if italic == Some(true) {
            face.style = FontStyle::Italic;
        }
        face
    };
    let marked = |underline: Option<bool>, strike: Option<bool>, color: Hsla| {
        let thick = px((size * zoom / 14.).max(1.));
        (
            (underline == Some(true)).then_some(UnderlineStyle { thickness: thick, color: Some(color), wavy: false }),
            (strike == Some(true)).then_some(StrikethroughStyle { thickness: thick, color: Some(color) }),
        )
    };
    let plain = |len: usize| {
        let (underline, strikethrough) = marked(n.underline, n.strike, color);
        TextRun { len, font: face(n.font.as_deref(), n.font_weight, n.italic), color, background_color: None, underline, strikethrough }
    };
    // Each run's own look over its stretch, the text's own between them.
    let mut runs = Vec::new();
    let mut at = 0;
    for (start, end, run) in text::run_bytes(n, &starts) {
        let (start, end) = (start as usize, (end as usize).min(words.len()));
        if start < at || end <= start {
            continue;
        }
        if start > at {
            runs.push(plain(start - at));
        }
        let own = run.color.as_deref().map_or(color, |own| ink(own, color.a));
        let (underline, strikethrough) = marked(run.underline.or(n.underline), run.strike.or(n.strike), own);
        runs.push(TextRun {
            len: end - start,
            font: face(run.font.as_deref().or(n.font.as_deref()), run.font_weight.or(n.font_weight), run.italic.or(n.italic)),
            color: own,
            background_color: None,
            underline,
            strikethrough,
        });
        at = end;
    }
    if at < words.len() {
        runs.push(plain(words.len() - at));
    }
    // One line allowed and more words than fit in it: cut with "…", as every canvas shows it.
    if let (Some(1), Some(room)) = (n.max_lines, wrap) {
        let mut wrapper = fonts.line_wrapper(face(n.font.as_deref(), n.font_weight, n.italic), px(size * zoom));
        let (cut, runs) = wrapper.truncate_line(words.into(), px(room as f32 * zoom), "\u{2026}", &runs, gpui::TruncateFrom::End);
        let lines = fonts.shape_text(cut, px(size * zoom), &runs, None, None).ok()?;
        return Some((lines.into_iter().collect(), line));
    }
    let lines = fonts.shape_text(words.into(), px(size * zoom), &runs, wrap.map(|wrap| px(wrap as f32 * zoom)), n.max_lines.map(usize::from)).ok()?;
    Some((lines.into_iter().collect(), line))
}

/// The most answers [`Fonts`] keeps: past that, the words of designs no longer shown and of
/// every edit made to a text along the way are let go.
const SIZES: usize = 8192;

/// This window's fonts as what the layout measures words with, each answer kept, up to [`SIZES`].
pub struct Fonts {
    system: Rc<WindowTextSystem>,
    sizes: RefCell<HashMap<u64, (f64, f64)>>,
}

impl Fonts {
    pub fn new(window: &Window) -> Fonts {
        Fonts { system: window.text_system().clone(), sizes: RefCell::new(HashMap::new()) }
    }
}

impl Measure for Fonts {
    fn measure(&self, n: &Node, wrap: Option<f64>) -> (f64, f64) {
        let mut hasher = std::collections::hash_map::DefaultHasher::new();
        (n.text.as_deref(), n.font.as_deref(), n.font_size.map(f64::to_bits), n.font_weight, n.italic, n.line_height.map(f64::to_bits), n.max_lines, wrap.map(f64::to_bits)).hash(&mut hasher);
        format!("{:?}{:?}", n.text_case, n.runs).hash(&mut hasher);
        let key = hasher.finish();
        if let Some(size) = self.sizes.borrow().get(&key) {
            return *size;
        }
        let line = n.line_height.unwrap_or(1.3) * n.font_size.unwrap_or(16.);
        let size = match shaped(&self.system, n, Hsla::default(), wrap, 1.) {
            Some((lines, _)) => {
                let wide = lines.iter().map(|line| f64::from(f32::from(line.width()))).fold(0., f64::max);
                let rows: usize = lines.iter().map(|line| line.wrap_boundaries.len() + 1).sum();
                (wide.ceil() + 1., rows as f64 * line)
            }
            None => (2., line),
        };
        let mut sizes = self.sizes.borrow_mut();
        if sizes.len() >= SIZES {
            *sizes = HashMap::new();
        }
        sizes.insert(key, size);
        size
    }
}

/// A picture a design shows, by the name `design.asset.add` gave it.
pub enum Picture {
    Ready(Arc<RenderImage>, (f64, f64)),
    Missing,
}

/// One paint of a page: the design, where its nodes stand, and the view onto it.
pub struct Paint<'a> {
    pub scene: &'a Scene,
    pub placed: &'a Placed,
    pub fonts: &'a Fonts,
    pub camera: Camera,
    /// The canvas's own corner in the window.
    pub origin: Point<Pixels>,
    /// The part of the page in view.
    pub view: Rect,
    pub pictures: &'a HashMap<String, Picture>,
    /// The 3D models, and the part picked of one: its node and its name.
    pub solids: &'a RefCell<Solids>,
    pub part: Option<(&'a str, &'a str)>,
}

impl Paint<'_> {
    fn zoom(&self) -> f32 {
        self.camera.zoom as f32
    }

    fn at(&self, x: f64, y: f64) -> Point<Pixels> {
        let (x, y) = self.camera.to_screen(x, y);
        point(self.origin.x + px(x as f32), self.origin.y + px(y as f32))
    }

    fn len(&self, page: f64) -> Pixels {
        px(page as f32 * self.zoom())
    }

    /// A page box on the screen.
    pub fn bounds(&self, r: &Rect) -> Bounds<Pixels> {
        Bounds::new(self.at(r.x, r.y), size(self.len(r.w), self.len(r.h)))
    }

    fn corners(&self, n: &Node, r: &Rect) -> Corners<Pixels> {
        let [top_left, top_right, bottom_right, bottom_left] = match n.kind {
            // A circle is a box rounded all the way.
            NodeKind::Ellipse => [r.w.min(r.h) / 2.; 4],
            _ => shapes::corner_radii(n, r),
        }.map(|radius| self.len(radius));
        Corners { top_left, top_right, bottom_right, bottom_left }
    }

    /// What a node is filled with.
    fn ground(&self, n: &Node, alpha: f32) -> Option<Background> {
        match &n.gradient {
            Some(gradient) if gradient.stops.len() >= 2 && gradient.kind == GradientKind::Linear => {
                let mut stops = gradient.stops.clone();
                stops.sort_by(|a, b| a.at.total_cmp(&b.at));
                let (first, last) = (&stops[0], &stops[stops.len() - 1]);
                Some(linear_gradient(gradient.angle.unwrap_or(180.) as f32, linear_color_stop(ink(&first.color, alpha), first.at as f32), linear_color_stop(ink(&last.color, alpha), last.at as f32)))
            }
            Some(_) => ground_of(n).map(|middle| ink(&middle, alpha).into()),
            None => fill_of(n).map(|fill| ink(&fill, alpha).into()),
        }
    }

    fn shadows(&self, n: &Node, alpha: f32, inset: bool) -> Vec<BoxShadow> {
        shapes::effective_shadows(n).iter().filter(|shadow| shadow.inset == inset).map(|shadow| BoxShadow {
            color: ink(&shadow.color, alpha),
            offset: point(self.len(shadow.x), self.len(shadow.y)),
            blur_radius: self.len(shadow.blur),
            spread_radius: self.len(shadow.spread),
            inset,
        }).collect()
    }

    /// A node's border: its weight on each side, its colour, and whether it is dashed.
    fn border(&self, n: &Node, alpha: f32) -> Option<(Edges<Pixels>, Hsla, BorderStyle)> {
        let stroke = n.stroke.as_deref()?;
        let [top, right, bottom, left] = match &n.stroke_widths {
            Some(sides) => [sides[0], sides[1], sides[2], sides[3]],
            None => [n.stroke_width.unwrap_or(1.); 4],
        }.map(|side| self.len(side.max(0.)));
        let style = if n.dash.is_some() { BorderStyle::Dashed } else { BorderStyle::Solid };
        Some((Edges { top, right, bottom, left }, ink(stroke, alpha), style))
    }

    /// Every top node of `page`, bottom first.
    pub fn page(&self, page: &str, window: &mut Window, cx: &mut App) {
        for child in self.scene.children(page) {
            self.node(child, 1., window, cx);
        }
    }

    fn node(&self, id: &str, alpha: f32, window: &mut Window, cx: &mut App) {
        let Some(n) = self.scene.node(id).filter(|n| !n.is_hidden()) else { return };
        let Some(r) = self.placed.rect(id) else { return };
        let alpha = alpha * n.opacity.unwrap_or(1.).clamp(0., 1.) as f32;
        if alpha <= 0. {
            return;
        }
        let clips = n.kind == NodeKind::Frame && n.clip != Some(false);
        let turn = shapes::rotation(n);
        // What is out of view is passed over, unless what it holds may reach into view.
        let connector = n.kind == NodeKind::Line && (n.from.is_some() || n.to.is_some());
        let reach = shapes::shadow_reach(n) + shapes::cap_reach(n, &r) + shapes::arrow_size(n).max(n.stroke_width.unwrap_or(2.) * 2.) + 16.;
        if (!n.kind.holds_children() || clips) && !connector && !self.view.intersects(&shapes::rotated_bounds(&r, turn).inflate(reach)) {
            return;
        }
        let bounds = self.bounds(&r);
        match n.kind {
            NodeKind::Page => {}
            NodeKind::Group => self.children(id, alpha, window, cx),
            NodeKind::Frame => {
                let corners = self.corners(n, &r);
                window.paint_drop_shadows(bounds, corners, &self.shadows(n, alpha, false));
                if let Some(ground) = self.ground(n, alpha) {
                    window.paint_quad(quad(bounds, corners, ground, px(0.), Hsla::default(), BorderStyle::Solid));
                }
                window.paint_inset_shadows(bounds, corners, &self.shadows(n, alpha, true));
                if clips {
                    window.with_content_mask(Some(ContentMask { bounds }), |window| {
                        self.model(n, &r, bounds, alpha, window, cx);
                        self.children(id, alpha, window, cx);
                    });
                } else {
                    self.model(n, &r, bounds, alpha, window, cx);
                    self.children(id, alpha, window, cx);
                }
                // Its border lies over what it holds.
                if let Some((widths, color, style)) = self.border(n, alpha) {
                    window.paint_quad(quad(bounds, corners, Hsla::default(), widths, color, style));
                }
            }
            NodeKind::Ellipse if shapes::arc(n).is_some() => {
                self.ring(n, &r, alpha, window);
                self.label(n, &r, alpha, window, cx);
            }
            NodeKind::Rect | NodeKind::Sticky | NodeKind::Ellipse if turn == 0. && (n.kind != NodeKind::Ellipse || (r.w - r.h).abs() < 0.01) => {
                let corners = self.corners(n, &r);
                window.paint_drop_shadows(bounds, corners, &self.shadows(n, alpha, false));
                let (widths, color, style) = self.border(n, alpha).unwrap_or((Edges::all(px(0.)), Hsla::default(), BorderStyle::Solid));
                window.paint_quad(quad(bounds, corners, self.ground(n, alpha).unwrap_or_else(|| Hsla::default().into()), widths, color, style));
                window.paint_inset_shadows(bounds, corners, &self.shadows(n, alpha, true));
                if n.kind == NodeKind::Sticky {
                    self.words(n, &sticky_inner(&r), self.placed.wrap_width(n, &r), alpha, window, cx);
                } else {
                    self.label(n, &r, alpha, window, cx);
                }
            }
            NodeKind::Rect | NodeKind::Sticky | NodeKind::Ellipse | NodeKind::Polygon => {
                let outline: Vec<(f64, f64)> = match n.kind {
                    NodeKind::Polygon => shapes::node_polygon(n, &r),
                    NodeKind::Ellipse => (0..64).map(|step| {
                        let turn = f64::from(step) / 64. * std::f64::consts::TAU;
                        (r.cx() + r.w / 2. * turn.cos(), r.cy() + r.h / 2. * turn.sin())
                    }).collect(),
                    _ => r.corners().to_vec(),
                };
                let outline: Vec<Point<Pixels>> = outline.into_iter().map(|(x, y)| shapes::rotate(x, y, r.cx(), r.cy(), turn)).map(|(x, y)| self.at(x, y)).collect();
                self.shape(n, &outline, alpha, window);
                self.label(n, &r, alpha, window, cx);
            }
            NodeKind::Icon => self.icon(n, &r, alpha, window),
            NodeKind::Text => {
                if let Some(fill) = &n.fill {
                    window.paint_quad(gpui::fill(bounds, ink(fill, alpha)));
                }
                self.words(n, &r, self.placed.wrap_width(n, &r), alpha, window, cx);
            }
            NodeKind::Line | NodeKind::Path => self.line(n, &r, alpha, window),
            NodeKind::Image => self.picture(n, &r, alpha, window),
        }
    }

    /// A frame's 3D object, under what the frame holds, with its sizes written by a flat view.
    fn model(&self, n: &Node, r: &Rect, bounds: Bounds<Pixels>, alpha: f32, window: &mut Window, cx: &mut App) {
        let Some(model) = n.model.as_deref() else { return };
        let [_, red, green, blue] = crate::theme::accent().to_be_bytes();
        let part = self.part.filter(|(of, _)| *of == n.id).map(|(_, part)| part);
        let panes = match self.solids.borrow_mut().paint(&n.id, model, part, [red, green, blue], bounds, window) {
            Ok(panes) => panes,
            // Its file is not there.
            Err(()) => return window.paint_quad(quad(bounds, self.corners(n, r), absent(alpha), px(0.), Hsla::default(), BorderStyle::Solid)),
        };
        let by = 1. / f64::from(self.zoom());
        for pane in panes {
            let [x, y, w, h] = pane.drawn.map(f64::from);
            let (text, room) = (f64::from(pane.text), f64::from(pane.area[2]).max(w) * by);
            let mut label = Node::new(NodeKind::Text);
            (label.text, label.font_size, label.align) = (Some(pane.says()), Some(text * by), Some(TextAlign::Center));
            label.color = Some(text_on(self.scene, &n.id).into());
            self.words(&label, &Rect::new(r.x + (x + w / 2.) * by - room / 2., r.y + (y + h + text * 0.5) * by, room, text * by * 1.4), Some(room), alpha * 0.7, window, cx);
        }
    }

    fn children(&self, id: &str, alpha: f32, window: &mut Window, cx: &mut App) {
        for child in self.scene.children(id) {
            self.node(child, alpha, window, cx);
        }
    }

    /// A closed outline filled and, when the node says so, stroked.
    fn shape(&self, n: &Node, outline: &[Point<Pixels>], alpha: f32, window: &mut Window) {
        if outline.len() < 3 {
            return;
        }
        if let Some(ground) = self.ground(n, alpha) {
            let mut path = PathBuilder::fill();
            path.add_polygon(outline, true);
            if let Ok(path) = path.build() {
                window.paint_path(path, ground);
            }
        }
        if let Some(stroke) = n.stroke.as_deref() {
            let width = self.len(n.stroke_width.unwrap_or(1.));
            if width > px(0.) {
                let mut path = self.pen(n, width, LineCap::Butt);
                path.add_polygon(outline, true);
                if let Ok(path) = path.build() {
                    window.paint_path(path, ink(stroke, alpha));
                }
            }
        }
    }

    /// A stroke of `width` with the node's own ends, joins and dashes.
    fn pen(&self, n: &Node, width: Pixels, cap: LineCap) -> PathBuilder {
        let line_cap = match n.stroke_cap {
            Some(StrokeCap::Butt) => LineCap::Butt,
            Some(StrokeCap::Round) => LineCap::Round,
            Some(StrokeCap::Square) => LineCap::Square,
            None => cap,
        };
        let line_join = if line_cap == LineCap::Round { LineJoin::Round } else { LineJoin::Miter };
        let pen = PathBuilder::stroke(width).with_style(PathStyle::Stroke(StrokeOptions { line_width: f32::from(width), line_cap, line_join, ..Default::default() }));
        match &n.dash {
            Some(dash) if !dash.is_empty() => pen.dash_array(&dash.iter().map(|part| self.len(*part)).collect::<Vec<_>>()),
            _ => pen,
        }
    }

    /// An ellipse's arc: a slice of a pie, or a stretch of a ring.
    fn ring(&self, n: &Node, r: &Rect, alpha: f32, window: &mut Window) {
        let Some((start, sweep, inner)) = shapes::arc(n) else { return };
        let Some(ground) = self.ground(n, alpha) else { return };
        let around = |share: f64, degrees: f64| {
            let turn = degrees.to_radians();
            self.at(r.cx() + r.w / 2. * share * turn.sin(), r.cy() - r.h / 2. * share * turn.cos())
        };
        let steps = ((sweep.abs() / 3.).ceil() as usize).max(2);
        let along = |step: usize| start + sweep * step as f64 / steps as f64;
        let mut outline: Vec<Point<Pixels>> = (0..=steps).map(|step| around(1., along(step))).collect();
        if inner > 0. {
            outline.extend((0..=steps).rev().map(|step| around(inner, along(step))));
        } else {
            outline.push(self.at(r.cx(), r.cy()));
        }
        let mut path = PathBuilder::fill();
        path.add_polygon(&outline, true);
        // A ring's round ends are half discs past where it stops.
        if inner > 0. && n.arc.as_ref().and_then(|arc| arc.cap) == Some(StrokeCap::Round) && sweep.abs() < 360. {
            let (middle, half) = ((1. + inner) / 2., (1. - inner) / 2.);
            for end in [start, start + sweep] {
                let turn = end.to_radians();
                let (x, y) = (r.cx() + r.w / 2. * middle * turn.sin(), r.cy() - r.h / 2. * middle * turn.cos());
                let disc: Vec<Point<Pixels>> = (0..24).map(|step| {
                    let around = f64::from(step) / 24. * std::f64::consts::TAU;
                    self.at(x + r.w / 2. * half * around.cos(), y + r.h / 2. * half * around.sin())
                }).collect();
                path.add_polygon(&disc, true);
            }
        }
        if let Ok(path) = path.build() {
            window.paint_path(path, ground);
        }
    }

    /// A line or a drawing: its fill when it closes, its stroke, its arrowheads.
    fn line(&self, n: &Node, r: &Rect, alpha: f32, window: &mut Window) {
        let color = ink(n.stroke.as_deref().unwrap_or(relay_client::design::color::STROKE), alpha);
        let width = self.len(shapes::line_width(n));
        let trace = |path: &mut PathBuilder| {
            if shapes::routed(n) {
                // A connector runs wherever its ends are.
                let (points, curved) = shapes::line_points(self.scene, self.placed, n);
                let Some(first) = points.first() else { return };
                path.move_to(self.at(first.0, first.1));
                match (curved, points.as_slice()) {
                    (true, [_, a, b, end]) => path.cubic_bezier_to(self.at(end.0, end.1), self.at(a.0, a.1), self.at(b.0, b.1)),
                    _ => points[1..].iter().for_each(|to| path.line_to(self.at(to.0, to.1))),
                }
                return;
            }
            let Some((start, pieces)) = shapes::path_segments(n, (r.x, r.y)) else { return };
            path.move_to(self.at(start.0, start.1));
            for piece in pieces {
                match piece {
                    Seg::Line(to) => path.line_to(self.at(to.0, to.1)),
                    Seg::Quad(by, to) => path.curve_to(self.at(to.0, to.1), self.at(by.0, by.1)),
                    Seg::Cubic(a, b, to) => path.cubic_bezier_to(self.at(to.0, to.1), self.at(a.0, a.1), self.at(b.0, b.1)),
                }
            }
        };
        if let Some(fill) = n.fill.as_deref().filter(|_| shapes::fillable_line(n) && shapes::closed_shape(n)) {
            let mut path = PathBuilder::fill();
            trace(&mut path);
            if let Ok(path) = path.build() {
                window.paint_path(path, ink(fill, alpha));
            }
        }
        if n.stroke_width.is_some_and(|width| width <= 0.) {
            return;
        }
        let mut path = self.pen(n, width, if n.dash.is_some() { LineCap::Butt } else { LineCap::Round });
        trace(&mut path);
        if let Ok(path) = path.build() {
            window.paint_path(path, color);
        }
        for head in shapes::arrowheads(self.scene, self.placed, n, r) {
            let mut path = PathBuilder::fill();
            path.add_polygon(&head.map(|(x, y)| self.at(x, y)), true);
            if let Ok(path) = path.build() {
                window.paint_path(path, color);
            }
        }
    }

    /// An icon: its outline on the 24-unit grid, scaled to its box and stroked in its colour.
    fn icon(&self, n: &Node, r: &Rect, alpha: f32, window: &mut Window) {
        let data = n.icon_path.as_deref().or_else(|| n.icon.as_deref().and_then(icons::path)).unwrap_or_default();
        let color = ink(&n.stroke.clone().unwrap_or_else(|| text_color(self.scene, n)), alpha);
        let Ok(commands) = path_data::parse(data) else {
            return window.paint_quad(gpui::fill(self.bounds(r), absent(alpha)));
        };
        let weight = n.stroke_width.unwrap_or(2.);
        let scale = (r.w.min(r.h) / 24.).max(0.01);
        if weight <= 0. || commands.is_empty() {
            return;
        }
        let (left, top) = (r.cx() - 12. * scale, r.cy() - 12. * scale);
        let at = |x: f64, y: f64| self.at(left + x * scale, top + y * scale);
        let mut path = self.pen(n, self.len(weight * scale), LineCap::Round);
        // Where the pen is, where its stretch began, and the last curve's far handle.
        let (mut pen, mut start, mut handle) = ((0., 0.), (0., 0.), None::<(f64, f64)>);
        for command in &commands {
            let (a, relative) = (&command.args, command.command.is_ascii_lowercase());
            let to = |x: f64, y: f64| if relative { (pen.0 + x, pen.1 + y) } else { (x, y) };
            let mut next_handle = None;
            match command.command.to_ascii_lowercase() {
                'm' => {
                    pen = to(a[0], a[1]);
                    start = pen;
                    path.move_to(at(pen.0, pen.1));
                }
                'l' => {
                    pen = to(a[0], a[1]);
                    path.line_to(at(pen.0, pen.1));
                }
                'h' => {
                    pen = (if relative { pen.0 + a[0] } else { a[0] }, pen.1);
                    path.line_to(at(pen.0, pen.1));
                }
                'v' => {
                    pen = (pen.0, if relative { pen.1 + a[0] } else { a[0] });
                    path.line_to(at(pen.0, pen.1));
                }
                'c' | 's' => {
                    let smooth = command.command.eq_ignore_ascii_case(&'s');
                    let first = if smooth { handle.map_or(pen, |handle| (2. * pen.0 - handle.0, 2. * pen.1 - handle.1)) } else { to(a[0], a[1]) };
                    let rest = if smooth { 0 } else { 2 };
                    let (second, end) = (to(a[rest], a[rest + 1]), to(a[rest + 2], a[rest + 3]));
                    path.cubic_bezier_to(at(end.0, end.1), at(first.0, first.1), at(second.0, second.1));
                    (pen, next_handle) = (end, Some(second));
                }
                'q' | 't' => {
                    let smooth = command.command.eq_ignore_ascii_case(&'t');
                    let by = if smooth { handle.map_or(pen, |handle| (2. * pen.0 - handle.0, 2. * pen.1 - handle.1)) } else { to(a[0], a[1]) };
                    let rest = if smooth { 0 } else { 2 };
                    let end = to(a[rest], a[rest + 1]);
                    path.curve_to(at(end.0, end.1), at(by.0, by.1));
                    (pen, next_handle) = (end, Some(by));
                }
                'a' => {
                    let end = to(a[5], a[6]);
                    path.arc_to(point(self.len(a[0] * scale), self.len(a[1] * scale)), px(a[2] as f32), a[3] != 0., a[4] != 0., at(end.0, end.1));
                    pen = end;
                }
                _ => {
                    path.close();
                    pen = start;
                }
            }
            handle = next_handle;
        }
        if let Ok(path) = path.build() {
            window.paint_path(path, color);
        }
    }

    /// A picture in its box, as its `fit` says; a quiet box until it is read, or when it is
    /// not there.
    fn picture(&self, n: &Node, r: &Rect, alpha: f32, window: &mut Window) {
        let (bounds, corners) = (self.bounds(r), self.corners(n, r));
        let Some(Picture::Ready(image, (wide, tall))) = n.src.as_deref().and_then(|src| self.pictures.get(src)) else {
            return window.paint_quad(quad(bounds, corners, absent(alpha), px(0.), Hsla::default(), BorderStyle::Solid));
        };
        let share = match n.fit.unwrap_or(ImageFit::Cover) {
            ImageFit::Cover => Some((r.w / wide).max(r.h / tall)),
            ImageFit::Contain => Some((r.w / wide).min(r.h / tall)),
            ImageFit::Stretch => None,
        };
        let drawn = match share {
            Some(share) => Rect::new(r.cx() - wide * share / 2., r.cy() - tall * share / 2., wide * share, tall * share),
            None => *r,
        };
        let _ = window.paint_image(bounds, self.bounds(&drawn), corners, image.clone(), 0, false);
    }

    /// A shape's words, centred in it both ways.
    fn label(&self, n: &Node, r: &Rect, alpha: f32, window: &mut Window, cx: &mut App) {
        if let Some(inner) = shapes::label_box(n, r, self.fonts) {
            let mut centred = n.clone();
            centred.align = Some(n.align.unwrap_or(TextAlign::Center));
            self.words(&centred, &inner, Some(inner.w), alpha, window, cx);
        }
    }

    /// A node's words in `r`, wrapped where the layout wrapped them.
    fn words(&self, n: &Node, r: &Rect, wrap: Option<f64>, alpha: f32, window: &mut Window, cx: &mut App) {
        let color = ink(&text_color(self.scene, n), alpha);
        let Some((lines, line)) = shaped(&self.fonts.system, n, color, wrap, self.zoom()) else { return };
        let align = match n.align {
            Some(TextAlign::Center) => Align::Center,
            Some(TextAlign::Right) => Align::Right,
            _ => Align::Left,
        };
        let bounds = self.bounds(r);
        let mut top = bounds.origin.y;
        for words in &lines {
            let _ = words.paint(point(bounds.origin.x, top), line, align, Some(bounds), window, cx);
            top += line * (words.wrap_boundaries.len() + 1) as f32;
        }
    }
}

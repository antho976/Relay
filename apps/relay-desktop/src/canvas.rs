//! A design's page painted on a GPUI canvas (docs/V5.md, step 7).
//!
//! Where every node stands is decided by the code v4's canvas and the engine share
//! (`relay_client::design::layout`), with words measured by this window's own fonts; this file
//! paints: boxes as quads, shapes, lines and icons as paths, words as shaped text. What the
//! toolkit's painter lacks is in the files beside it: `canvas/gradient.rs` (any gradient),
//! `canvas/outline.rs` (shapes as points, and frames' rounded corners), `canvas/words.rs` (words
//! of several sizes, spaced letters, right to left, "…" after several lines), `canvas/pictured.rs`
//! (blur, blends, frosted glass, turned frames, shadows of odd shapes: such a layer is drawn by
//! the engine's renderer off the window's thread), `canvas/stand.rs` (what stands for one until
//! its first picture) and `canvas/corners.rs` (what a frame holds, cut to its rounded corners).
//!
//! What it paints short of the engine's renderer (`relay_draw::paint`):
//!
//! - Until a layer's picture is made, a few frames after it comes into view, turned words are bars
//!   and a turned or faded photo is coarse squares, and a 3D model is not there, as one by itself is
//!   not until its first picture; a layer that need not be turned, softened or
//!   mixed is painted plain (a gradient on a shape as its middle colour, a see-through box without
//!   its shadow, a corner cut in steps). After a zoom or an edit the last picture is stretched in
//!   its place.
//! - Where a strong shadow runs into a frame's rounded corner, the corner's picture and the shadow
//!   beside it can differ by a shade.
//! - In a layer drawn as a picture, a 3D model's picked part is not lit, and two models whose clips
//!   play at different times are seen at the first one's.
//! - While a line with words of its own is drawn on, they stand in the middle of what is drawn of it
//!   (`motion::posed_picture`).
//! - Words are cut and spaced by the toolkit's shaper: a line can differ from the engine's by a
//!   pixel or a break.

mod corners;
mod gradient;
mod outline;
mod pictured;
mod stand;
mod words;

use crate::solids::Solids;
use gpui::{
    App, Background, BorderStyle, Bounds, BoxShadow, ContentMask, Corners, Edges, FillOptions, FillRule, Hsla, LineCap, LineJoin, PathBuilder, PathStyle, Pixels,
    Point, RenderImage, Rgba, StrikethroughStyle, StrokeOptions, TextAlign as Align, TextRun, UnderlineStyle, Window, WindowTextSystem, WrappedLine, point, px,
    quad, size,
};
use gradient::Shades;
use outline::{Cut, Fitted, Points, fit};
use pictured::{Pictured, Seen, Way};
use relay_bus::design::{Gradient, Node, NodeKind, StrokeCap, StrokeJoin, TextAlign, parse_color};
use relay_client::design::color::{STROKE, fill_of, ground_of, text_color, text_on};
use relay_client::design::layout::{Measure, Placed, sticky_inner};
use relay_client::design::shapes::{self, Seg};
use relay_client::design::{Camera, Rect, Scene, icons, text};
use std::cell::{Cell, RefCell};
use std::collections::HashMap;
use std::hash::{Hash, Hasher};
use std::rc::Rc;
use std::sync::Arc;
use words::{Laid, Row, face};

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

/// The most answers [`Fonts`] keeps, and the most texts it holds laid: past that, the words of
/// designs no longer shown and of every edit made to a text along the way are let go.
const SIZES: usize = 8192;
const LAID: usize = 1024;

/// This window's fonts as what the layout measures words with, each answer kept, up to [`SIZES`].
/// With them, what was made to paint a design and is kept from one frame to the next.
pub struct Fonts {
    system: Rc<WindowTextSystem>,
    sizes: RefCell<HashMap<u64, (f64, f64)>>,
    laid: RefCell<HashMap<u64, Option<Rc<Laid>>>>,
    rows: RefCell<HashMap<u64, Option<Rc<Vec<Row>>>>>,
    shades: RefCell<Shades>,
    pictured: Rc<RefCell<Pictured>>,
    /// What shows of a frame that is painted in strips, while it is (`corners.rs`).
    seen: Cell<Option<Bounds<Pixels>>>,
}

/// What decides how `n`'s words are laid in `wrap` page px.
fn said(n: &Node, wrap: Option<f64>) -> u64 {
    let mut hasher = std::collections::hash_map::DefaultHasher::new();
    (n.text.as_deref(), n.font.as_deref(), n.font_size.map(f64::to_bits), n.font_weight, n.italic, n.line_height.map(f64::to_bits), n.max_lines, wrap.map(f64::to_bits)).hash(&mut hasher);
    (n.letter_spacing.map(f64::to_bits), n.underline, n.strike).hash(&mut hasher);
    format!("{:?}{:?}", n.text_case, n.runs).hash(&mut hasher);
    hasher.finish()
}

impl Fonts {
    pub fn new(window: &Window) -> Fonts {
        Fonts { system: window.text_system().clone(), sizes: RefCell::default(), laid: RefCell::default(), rows: RefCell::default(), shades: RefCell::default(), pictured: Rc::default(), seen: Cell::new(None) }
    }

    /// `n`'s words laid as `canvas/words.rs` lays them, once for every frame that paints them.
    fn laid(&self, n: &Node, wrap: Option<f64>) -> Option<Rc<Laid>> {
        let key = said(n, wrap);
        if let Some(laid) = self.laid.borrow().get(&key) {
            return laid.clone();
        }
        let made = words::lay(&self.system, n, wrap).map(Rc::new);
        let mut laid = self.laid.borrow_mut();
        if laid.len() >= LAID {
            *laid = HashMap::new();
        }
        laid.insert(key, made.clone());
        made
    }
}

impl Fonts {
    /// The lines this window breaks `n`'s words into in `wrap` page px, found once; `None` for a
    /// text that is one line as it is written.
    fn rows(&self, n: &Node, wrap: Option<f64>) -> Option<Rc<Vec<Row>>> {
        let key = said(n, wrap);
        if let Some(rows) = self.rows.borrow().get(&key) {
            return rows.clone();
        }
        let words = text::shown(n).0;
        let mut rows = Vec::new();
        if words::needed(n) {
            rows = self.laid(n, wrap).map(|laid| laid.rows.clone()).unwrap_or_default();
        } else if let Some((lines, _)) = shaped(&self.system, n, Hsla::default(), wrap, 1.) {
            let mut from = 0;
            for line in &lines {
                let starts = line.wrap_boundaries.iter().filter_map(|at| line.unwrapped_layout.runs.get(at.run_ix)?.glyphs.get(at.glyph_ix).map(|glyph| glyph.index));
                let mut ends: Vec<usize> = starts.chain([line.text.len()]).collect();
                // One line cut to fit is what is left of the words, and "…".
                let dots = !words[from..].starts_with(line.text.as_ref());
                if dots {
                    ends = vec![line.text.trim_end_matches('\u{2026}').len()];
                }
                let mut start = 0;
                for end in ends {
                    rows.push(Row { from: from + start, to: from + end, dots, way: None });
                    start = end;
                }
                from += line.text.len() + 1;
            }
        }
        let made = Some(rows).filter(|rows| rows.len() > 1 || rows.iter().any(|row| row.dots || row.to < words.len())).map(Rc::new);
        let mut rows = self.rows.borrow_mut();
        if rows.len() >= LAID {
            *rows = HashMap::new();
        }
        rows.insert(key, made.clone());
        made
    }
}

impl Measure for Fonts {
    fn measure(&self, n: &Node, wrap: Option<f64>) -> (f64, f64) {
        let key = said(n, wrap);
        if let Some(size) = self.sizes.borrow().get(&key) {
            return *size;
        }
        let line = n.line_height.unwrap_or(1.3) * n.font_size.unwrap_or(16.);
        let laid = if words::needed(n) { self.laid(n, wrap) } else { None };
        let size = match laid.is_none().then(|| shaped(&self.system, n, Hsla::default(), wrap, 1.)).flatten() {
            _ if laid.is_some() => {
                let (wide, rows) = laid.map_or((0., 1), |laid| laid.size());
                (wide.ceil() + 1., rows as f64 * line)
            }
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

/// What a layer's ground is painted with.
enum Ground<'a> {
    Clear,
    Flat(Background),
    /// A gradient the toolkit has no paint for.
    Shade(&'a Gradient),
}

/// Radii in page px as the toolkit has a box's corners.
fn corners([top_left, top_right, bottom_right, bottom_left]: [f64; 4], zoom: f64) -> Corners<Pixels> {
    let of = |radius: f64| px((radius * zoom) as f32);
    Corners { top_left: of(top_left), top_right: of(top_right), bottom_right: of(bottom_right), bottom_left: of(bottom_left) }
}

/// A closed outline, or several: what is inside them, whichever way they run round it.
fn filled(outlines: &[Vec<Point<Pixels>>]) -> Option<gpui::Path> {
    let mut path = PathBuilder::fill().with_style(PathStyle::Fill(FillOptions { fill_rule: FillRule::NonZero }));
    outlines.iter().filter(|outline| outline.len() > 2).for_each(|outline| path.add_polygon(outline, true));
    path.build().ok()
}

/// `points` with `first` px off its start and `last` off its end, along it.
fn shortened(mut points: Points, first: f64, last: f64) -> Points {
    for by in [last, first] {
        let mut left = by;
        while left > 0. && points.len() > 1 {
            let (end, before) = (points[points.len() - 1], points[points.len() - 2]);
            let long = (end.0 - before.0).hypot(end.1 - before.1);
            points.pop();
            if long > left {
                points.push((end.0 + (before.0 - end.0) * left / long, end.1 + (before.1 - end.1) * left / long));
                break;
            }
            left -= long;
        }
        points.reverse();
    }
    points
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

    fn corners(&self, radii: [f64; 4]) -> Corners<Pixels> {
        corners(radii, self.camera.zoom)
    }

    /// The corners of `n`'s box as it is painted: a circle is a box rounded all the way.
    fn radii(n: &Node, r: &Rect) -> [f64; 4] {
        if n.kind == NodeKind::Ellipse { [r.w.min(r.h) / 2.; 4] } else { shapes::corner_radii(n, r) }
    }

    /// What `n`, its box `r` turned by `turn`, is filled with, where that is painted on `on`.
    fn ground<'a>(&self, n: &'a Node, r: &Rect, turn: f64, on: &Rect, alpha: f32) -> Ground<'a> {
        let flat = match &n.gradient {
            Some(gradient) if gradient.stops.len() >= 2 => {
                return gradient::linear(gradient, r, turn, on, alpha).filter(|_| gradient::plain(gradient)).map_or(Ground::Shade(gradient), Ground::Flat);
            }
            Some(_) => ground_of(n),
            None => fill_of(n),
        };
        flat.map_or(Ground::Clear, |fill| Ground::Flat(ink(&fill, alpha).into()))
    }

    /// Whether `n`'s own ground hides whatever is under it.
    fn covers(n: &Node) -> bool {
        let solid = |color: &str| parse_color(color).is_some_and(|color| color[3] == 255);
        match &n.gradient {
            Some(gradient) => gradient.stops.iter().all(|stop| solid(&stop.color)),
            None => fill_of(n).is_some_and(|fill| solid(&fill)),
        }
    }

    /// A box's shadows, those it casts or those inside its edge.
    fn shadows(&self, n: &Node, r: &Rect, alpha: f32, inset: bool, cuts: &[Cut], window: &mut Window) {
        let list = shapes::effective_shadows(n);
        if !list.iter().any(|shadow| shadow.inset == inset) {
            return;
        }
        // A box seen through shows no shadow through itself, which the toolkit's do.
        if !inset && !Self::covers(n) {
            self.pictured(Way::Shadow, n, r, alpha, cuts, window);
            return;
        }
        let radii = Self::radii(n, r);
        for shadow in list.iter().filter(|shadow| shadow.inset == inset) {
            // Its corners are as much rounder as it is larger.
            let grown = if inset { 0. } else { shadow.spread };
            let cast = r.inflate(grown);
            // The toolkit's blur is how far a Gaussian deviates: half of what a design calls one.
            let one = BoxShadow {
                color: ink(&shadow.color, alpha),
                offset: point(self.len(shadow.x), self.len(shadow.y)),
                blur_radius: self.len(shadow.blur / 2.),
                spread_radius: self.len(shadow.spread - grown),
                inset,
            };
            if inset {
                window.paint_inset_shadows(self.bounds(r), self.corners(radii), &[one]);
            } else if cast.w > 0. && cast.h > 0. {
                window.paint_drop_shadows(self.bounds(&cast), self.corners(radii.map(|radius| if radius > 0. { (radius + grown).max(0.) } else { 0. })), &[one]);
            }
        }
    }

    /// `r` with its corners rounded by `radii` as the frames it is in leave it.
    fn fitted(r: &Rect, radii: [f64; 4], cuts: &[Cut]) -> Fitted {
        if cuts.iter().any(|cut| outline::reaches(r, cut)) { fit(r, radii, cuts) } else { Fitted { rect: *r, radii, whole: *r, pokes: false } }
    }

    /// A box's ground, cut to the rounded corners of the frames it is in.
    fn fill(&self, n: &Node, r: &Rect, alpha: f32, cuts: &[Cut], window: &mut Window) {
        let radii = Self::radii(n, r);
        let mut left = Self::fitted(r, radii, cuts);
        if left.pokes {
            left = Fitted { rect: *r, radii, whole: *r, pokes: true };
        }
        if left.rect.w <= 0. || left.rect.h <= 0. {
            return;
        }
        let (bounds, corners) = (self.bounds(&left.whole), self.corners(left.radii));
        let mask = (left.whole != left.rect).then(|| self.mask(&left.rect, window));
        window.with_content_mask(mask, |window| match self.ground(n, r, 0., &left.whole, alpha) {
            Ground::Clear => {}
            Ground::Flat(_) if left.pokes => self.shape(n, r, vec![outline::rounded(r, radii, self.camera.zoom)], 0., alpha, cuts, window),
            Ground::Flat(ground) => window.paint_quad(quad(bounds, corners, ground, px(0.), Hsla::default(), BorderStyle::Solid)),
            Ground::Shade(gradient) => {
                let (image, place) = self.fonts.shades.borrow_mut().picture(gradient, r, &left.whole, alpha, self.camera.zoom * f64::from(window.scale_factor()));
                let _ = window.paint_image(bounds, self.bounds(&place), corners, image, 0, false);
            }
        });
    }

    /// A box's border, inside its edge or as `stroke_align` says.
    fn border(&self, n: &Node, r: &Rect, alpha: f32, cuts: &[Cut], window: &mut Window) {
        if n.stroke_gradient.is_some() {
            self.pictured(Way::Border, n, r, alpha, cuts, window);
            return;
        }
        let Some(stroke) = n.stroke.as_deref() else { return };
        let (r, radii) = &shapes::border_box(n, r);
        let (radii, least) = (if n.kind == NodeKind::Ellipse { Self::radii(n, r) } else { *radii }, r.w.min(r.h));
        let sides = n.stroke_widths.unwrap_or([n.stroke_width.unwrap_or(1.); 4]).map(|side| side.clamp(0., least.max(0.)));
        if n.dash.is_some() && sides[0] > 0. && sides.iter().all(|side| *side == sides[0]) {
            // Along the middle of the border, in the pattern the design says.
            let half = sides[0] / 2.;
            let along = Rect::new(r.x + half, r.y + half, (r.w - sides[0]).max(0.01), (r.h - sides[0]).max(0.01));
            let mut outline = outline::rounded(&along, radii.map(|radius| (radius - half).max(0.)), self.camera.zoom);
            // From where its top is straight, as the engine starts its pattern.
            let top = outline.iter().position(|(_, y)| *y - along.y < 1e-6).unwrap_or(0);
            outline.rotate_left(top);
            return self.stroke(&[self.points(&outline)], self.pen(n, sides[0], 1., None), ink(stroke, alpha), window);
        }
        let mut left = Self::fitted(r, radii, cuts);
        if left.pokes {
            left = Fitted { rect: *r, radii, whole: *r, pokes: false };
        }
        // A side the frame cut off is not there to have a border.
        let there = |own: f64, now: f64, side: f64| if (own - now).abs() <= 0.51 { self.len(side) } else { px(0.) };
        let widths = Edges {
            top: there(r.y, left.rect.y, sides[0]),
            right: there(r.right(), left.rect.right(), sides[1]),
            bottom: there(r.bottom(), left.rect.bottom(), sides[2]),
            left: there(r.x, left.rect.x, sides[3]),
        };
        let style = if n.dash.is_some() { BorderStyle::Dashed } else { BorderStyle::Solid };
        window.paint_quad(quad(self.bounds(&left.rect), self.corners(left.radii), Hsla::default(), widths, ink(stroke, alpha), style));
    }

    /// What shows through a page box: whole screen px, as the box itself is painted, where the
    /// toolkit would let a part of one more through.
    fn mask(&self, r: &Rect, window: &Window) -> ContentMask<Pixels> {
        let bounds = self.bounds(r);
        ContentMask { bounds: Bounds::from_corners(window.pixel_snap_point(bounds.origin), window.pixel_snap_point(bounds.bottom_right())) }
    }

    /// Every top node of `page`, bottom first.
    pub fn page(&self, page: &str, window: &mut Window, cx: &mut App) {
        self.fonts.pictured.borrow_mut().begin(self.scene, page);
        for child in self.scene.children(page) {
            self.node(child, 1., &[], window, cx);
        }
        self.fonts.shades.borrow_mut().end();
        pictured::run(&self.fonts.pictured, self, window, cx);
    }

    /// How far past its box a node may paint.
    fn reach(&self, n: &Node, r: &Rect) -> f64 {
        shapes::shadow_reach(n) + shapes::cap_reach(n, r) + shapes::arrow_size(n).max(n.stroke_width.unwrap_or(2.) * 2.) + n.blur.unwrap_or(0.) * 2. + 16.
    }

    /// Paints a node and what it holds; `cuts` are the frames with rounded corners it is in.
    fn node(&self, id: &str, held: f32, cuts: &[Cut], window: &mut Window, cx: &mut App) {
        let Some(n) = self.scene.node(id).filter(|n| !n.is_hidden()) else { return };
        let Some(r) = self.placed.rect(id) else { return };
        let own = n.opacity.unwrap_or(1.).clamp(0., 1.) as f32;
        let alpha = held * own;
        if alpha <= 0. {
            return;
        }
        let clips = n.kind == NodeKind::Frame && n.clip != Some(false);
        let turn = shapes::rotation(n);
        // What is out of view is passed over, unless what it holds may reach into view.
        let connector = n.kind == NodeKind::Line && (n.from.is_some() || n.to.is_some() || n.text.is_some());
        if (!n.kind.holds_children() || clips) && !connector {
            let around = shapes::rotated_bounds(&r, turn).inflate(self.reach(n, &r));
            if !self.view.intersects(&around) || !self.bounds(&around).intersects(&window.content_mask().bounds) {
                return;
            }
        }
        let way = self.way(n, &r, turn, own, alpha);
        if let Some(way @ (Way::Layer | Way::Over)) = way {
            match self.pictured(way, n, &r, if way == Way::Over { 1. } else { held }, cuts, window) {
                Seen::Painted => return,
                Seen::Waits if Self::odd(n, turn, alpha) => return self.stand(id, held, cuts, window, cx),
                Seen::Waits => {}
            }
        }
        // Behind glass, what is under it is painted with its own ground.
        let glass = |window: &mut Window| way == Some(Way::Glass) && self.pictured(Way::Glass, n, &r, 1., cuts, window) == Seen::Painted;
        let bounds = self.bounds(&r);
        match n.kind {
            NodeKind::Page => {}
            NodeKind::Group => self.children(id, alpha, cuts, window, cx),
            NodeKind::Frame => {
                self.shadows(n, &r, alpha, false, cuts, window);
                if !glass(window) {
                    self.fill(n, &r, alpha, cuts, window);
                    self.shadows(n, &r, alpha, true, cuts, window);
                }
                if clips {
                    let left = Self::fitted(&r, Self::radii(n, &r), cuts);
                    let mut all = cuts.to_vec();
                    if left.radii != [0.; 4] {
                        all.push(if left.pokes { Cut { rect: r, radii: Self::radii(n, &r) } } else { Cut { rect: left.rect, radii: left.radii } });
                    }
                    window.with_content_mask(Some(self.mask(&r, window)), |window| {
                        self.model(n, &r, bounds, alpha, &all, window, cx);
                        self.held(n, &r, alpha, &all, window, cx);
                    });
                } else {
                    self.model(n, &r, bounds, alpha, cuts, window, cx);
                    self.children(id, alpha, cuts, window, cx);
                }
                // Its border lies over what it holds.
                self.border(n, &r, alpha, cuts, window);
            }
            NodeKind::Rect | NodeKind::Sticky | NodeKind::Ellipse if turn == 0. && shapes::arc(n).is_none() && (n.kind != NodeKind::Ellipse || (r.w - r.h).abs() < 0.01) => {
                self.shadows(n, &r, alpha, false, cuts, window);
                if glass(window) {
                    return;
                }
                self.fill(n, &r, alpha, cuts, window);
                self.shadows(n, &r, alpha, true, cuts, window);
                self.border(n, &r, alpha, cuts, window);
                if n.kind == NodeKind::Sticky {
                    self.words(n, &sticky_inner(&r), self.placed.wrap_width(n, &r), alpha, window, cx);
                } else {
                    self.label(n, &r, alpha, window, cx);
                }
            }
            NodeKind::Rect | NodeKind::Sticky | NodeKind::Ellipse | NodeKind::Polygon => {
                if !glass(window) {
                    let zoom = self.camera.zoom;
                    let outlines = match n.kind {
                        NodeKind::Polygon => vec![shapes::node_polygon(n, &r)],
                        NodeKind::Ellipse if shapes::arc(n).is_some() => outline::ring(n, &r, zoom),
                        NodeKind::Ellipse => vec![outline::ellipse(&r, zoom)],
                        _ => vec![outline::rounded(&r, Self::radii(n, &r), zoom)],
                    };
                    let turned = |outline: Points| outline.into_iter().map(|(x, y)| shapes::rotate(x, y, r.cx(), r.cy(), turn)).collect::<Points>();
                    let outlines: Vec<Points> = outlines.into_iter().map(turned).collect();
                    self.shape(n, &r, outlines.clone(), turn, alpha, cuts, window);
                    self.edge(n, &outlines, n.stroke.as_deref(), n.stroke_width.unwrap_or(1.), alpha, window);
                }
                self.label(n, &r, alpha, window, cx);
            }
            NodeKind::Icon => self.icon(n, &r, turn, alpha, window),
            NodeKind::Text => {
                if let Some(fill) = &n.fill {
                    window.paint_quad(gpui::fill(bounds, ink(fill, alpha)));
                }
                self.words(n, &r, self.placed.wrap_width(n, &r), alpha, window, cx);
            }
            NodeKind::Line | NodeKind::Path => self.line(n, &r, turn, alpha, cuts, window, cx),
            NodeKind::Image => {
                self.shadows(n, &r, alpha, false, cuts, window);
                self.picture(n, &r, alpha, cuts, window);
                self.shadows(n, &r, alpha, true, cuts, window);
                self.border(n, &r, alpha, cuts, window);
            }
        }
    }

    /// A frame's 3D object, under what the frame holds, with its sizes written by a flat view.
    #[allow(clippy::too_many_arguments)]
    fn model(&self, n: &Node, r: &Rect, bounds: Bounds<Pixels>, alpha: f32, cuts: &[Cut], window: &mut Window, cx: &mut App) {
        let Some(model) = n.model.as_deref() else { return };
        let [_, red, green, blue] = crate::theme::accent().to_be_bytes();
        // Its picture, cut to the corners it reaches.
        let cut = |place: Bounds<Pixels>| {
            let of = |at: Pixels, from: Pixels| f64::from(f32::from(at - from)) / self.camera.zoom;
            let (x, y) = (of(place.origin.x, self.origin.x) + self.camera.x, of(place.origin.y, self.origin.y) + self.camera.y);
            let left = fit(&Rect::new(x, y, of(place.size.width, px(0.)), of(place.size.height, px(0.))), [0.; 4], cuts);
            (self.bounds(&left.rect), self.corners(left.radii))
        };
        let seen = self.fonts.seen.get().unwrap_or_else(|| window.content_mask().bounds);
        let part = self.part.filter(|(of, _)| *of == n.id).map(|(_, part)| part);
        let panes = match self.solids.borrow_mut().paint(&n.id, model, part, [red, green, blue], bounds, seen, &cut, window) {
            Ok(panes) => panes,
            // Its file is not there.
            Err(()) => return window.paint_quad(quad(bounds, self.corners(Self::radii(n, r)), absent(alpha), px(0.), Hsla::default(), BorderStyle::Solid)),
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

    fn children(&self, id: &str, alpha: f32, cuts: &[Cut], window: &mut Window, cx: &mut App) {
        for child in self.scene.children(id) {
            self.node(child, alpha, cuts, window, cx);
        }
    }

    fn points(&self, outline: &[(f64, f64)]) -> Vec<Point<Pixels>> {
        outline.iter().map(|(x, y)| self.at(*x, *y)).collect()
    }

    /// What is inside `outlines` filled as `n` is, its box `r` turned by `turn`, less what passes a
    /// rounded corner of a frame it is in.
    #[allow(clippy::too_many_arguments)]
    fn shape(&self, n: &Node, r: &Rect, mut outlines: Vec<Points>, turn: f64, alpha: f32, cuts: &[Cut], window: &mut Window) {
        for cut in cuts {
            let Some(reach) = Rect::around(outlines.iter().flatten().copied()) else { return };
            if outline::reaches(&reach, cut) {
                let edge = outline::rounded(&cut.rect, cut.radii, self.camera.zoom);
                outlines.iter_mut().for_each(|outline| *outline = outline::clip(outline, &edge));
            }
        }
        let Some(on) = Rect::around(outlines.iter().flatten().copied()) else { return };
        // A line with nothing said of its box is as large as its points are.
        let r = if r.w > 0. && r.h > 0. { r } else { &on };
        let ground = match self.ground(n, r, turn, &on, alpha) {
            Ground::Clear => return,
            Ground::Flat(ground) => ground,
            // Until its picture is there, or where it cannot have one.
            Ground::Shade(gradient) => gradient::linear(gradient, r, turn, &on, alpha).unwrap_or_else(|| ground_of(n).map_or_else(Hsla::default, |middle| ink(&middle, alpha)).into()),
        };
        if let Some(path) = filled(&outlines.iter().map(|outline| self.points(outline)).collect::<Vec<_>>()) {
            window.paint_path(path, ground);
        }
    }

    /// A closed shape's stroke, inside its edge as a box's border is, or as `stroke_align` says.
    fn edge(&self, n: &Node, outlines: &[Points], stroke: Option<&str>, width: f64, alpha: f32, window: &mut Window) {
        let Some(stroke) = stroke.filter(|_| width > 0.) else { return };
        let by = width / 2. - shapes::stroke_out(n, width);
        let along: Vec<Vec<Point<Pixels>>> = outlines.iter().map(|outline| self.points(&outline::inset(outline, by))).collect();
        // Inside the edge a corner's join is hidden; past it, it is the one the design says.
        let join = (by >= width / 2.).then_some(LineJoin::Miter);
        self.stroke(&along, self.pen(n, width, 1., join), ink(stroke, alpha), window);
    }

    /// Closed `outlines` in the stroke `pen`.
    fn stroke(&self, outlines: &[Vec<Point<Pixels>>], mut pen: PathBuilder, color: Hsla, window: &mut Window) {
        outlines.iter().filter(|outline| outline.len() > 1).for_each(|outline| pen.add_polygon(outline, true));
        if let Ok(path) = pen.build() {
            window.paint_path(path, color);
        }
    }

    /// A stroke `width` px wide with the node's own ends, corners and dashes, which are `by` page px
    /// each: its ends round unless it says, but for dashes, flat so their gaps stay open, and its
    /// corners round, or as `join` has them.
    fn pen(&self, n: &Node, width: f64, by: f64, join: Option<LineJoin>) -> PathBuilder {
        let dots = n.dash.as_ref().is_some_and(|dash| dash.iter().step_by(2).any(|part| *part == 0.));
        let line_cap = match n.stroke_cap {
            Some(StrokeCap::Butt) => LineCap::Butt,
            Some(StrokeCap::Round) => LineCap::Round,
            Some(StrokeCap::Square) => LineCap::Square,
            None if n.dash.is_some() && !dots => LineCap::Butt,
            None => LineCap::Round,
        };
        let line_join = join.unwrap_or(match n.stroke_join {
            Some(StrokeJoin::Miter) => LineJoin::Miter,
            Some(StrokeJoin::Bevel) => LineJoin::Bevel,
            Some(StrokeJoin::Round) | None => LineJoin::Round,
        });
        // What runs inside a sharp point is as long as the point is.
        let miter_limit = if join.is_some() { 20. } else { 4. };
        let pen = PathBuilder::stroke(self.len(width)).with_style(PathStyle::Stroke(StrokeOptions { line_width: f32::from(self.len(width)), line_cap, line_join, miter_limit }));
        match &n.dash {
            // A dot has no length to run: the least that does.
            Some(dash) if dash.iter().sum::<f64>() > 0. => pen.dash_array(&dash.iter().enumerate().map(|(at, part)| self.len(if at % 2 == 0 { part.max(0.01) } else { *part } * by)).collect::<Vec<_>>()),
            _ => pen,
        }
    }

    /// A line or a drawing: its fill when it has an inside, its stroke, its arrowheads.
    #[allow(clippy::too_many_arguments)]
    fn line(&self, n: &Node, r: &Rect, turn: f64, alpha: f32, cuts: &[Cut], window: &mut Window, cx: &mut App) {
        let turned = |(x, y): (f64, f64)| shapes::rotate(x, y, r.cx(), r.cy(), turn);
        let at = |p: (f64, f64)| { let (x, y) = turned(p); self.at(x, y) };
        let closed = shapes::closed_shape(n);
        let flat = || shapes::stroke_outline(n, r).into_iter().map(turned).collect::<Points>();
        if shapes::fillable_line(n) && (n.fill.is_some() || n.gradient.is_some()) {
            self.shape(n, r, vec![flat()], turn, alpha, cuts, window);
        }
        // Its words, in the gap it leaves for them.
        let label = shapes::line_label(self.scene, self.placed, n, r, self.fonts);
        if let Some(label) = &label {
            let words = Node { align: Some(n.align.unwrap_or(TextAlign::Center)), ..n.clone() };
            self.words(&words, &label.rect, None, alpha, window, cx);
        }
        let width = n.stroke_width.unwrap_or(2.);
        let stroke = n.stroke.as_deref().unwrap_or(STROKE);
        if width <= 0. {
            return;
        }
        if closed {
            return self.edge(n, &[flat()], Some(stroke), width, alpha, window);
        }
        let color = ink(stroke, alpha);
        let heads = shapes::arrowheads(self.scene, self.placed, n, r);
        let mut path = self.pen(n, shapes::line_width(n), 1., None);
        // Under a head the line stops short of the tip, or its own end would show past it.
        let trimmed = |points: Points| {
            let long: f64 = points.windows(2).map(|pair| (pair[1].0 - pair[0].0).hypot(pair[1].1 - pair[0].1)).sum();
            let (first, last) = shapes::heads_back(n);
            if long > first + last { shortened(points, first, last) } else { points }
        };
        let straight = |points: Points, path: &mut PathBuilder| {
            let Some(first) = points.first() else { return };
            path.move_to(at(*first));
            points[1..].iter().for_each(|to| path.line_to(at(*to)));
        };
        if let Some(gap) = label.and_then(|label| label.gap) {
            shapes::line_runs(self.scene, self.placed, n, r, &gap, None).into_iter().for_each(|run| straight(run, &mut path));
        } else if shapes::routed(n) {
            // A connector runs wherever its ends are.
            let (points, curved) = shapes::line_points(self.scene, self.placed, n);
            match (curved, points.as_slice()) {
                (true, [first, a, b, end]) if heads.is_empty() => {
                    path.move_to(at(*first));
                    path.cubic_bezier_to(at(*end), at(*a), at(*b));
                }
                (true, [_, _, _, _]) => straight(trimmed(shapes::flatten_curve(&points)), &mut path),
                _ => straight(if heads.is_empty() { points } else { trimmed(points) }, &mut path),
            }
        } else if !heads.is_empty() {
            straight(trimmed(shapes::stroke_outline(n, r)), &mut path);
        } else {
            let Some((start, pieces)) = shapes::path_segments(n, (r.x, r.y)) else { return };
            path.move_to(at(start));
            for piece in pieces {
                match piece {
                    Seg::Line(to) => path.line_to(at(to)),
                    Seg::Quad(by, to) => path.curve_to(at(to), at(by)),
                    Seg::Cubic(a, b, to) => path.cubic_bezier_to(at(to), at(a), at(b)),
                }
            }
        }
        if let Ok(path) = path.build() {
            window.paint_path(path, color);
        }
        for head in heads {
            if let Some(path) = filled(&[head.outline.into_iter().map(at).collect()]) {
                window.paint_path(path, color);
            }
        }
    }

    /// An icon: its outline on the 24-unit grid, scaled to its box and stroked in its colour.
    fn icon(&self, n: &Node, r: &Rect, turn: f64, alpha: f32, window: &mut Window) {
        let data = n.icon_path.as_deref().or_else(|| n.icon.as_deref().and_then(icons::path)).unwrap_or_default();
        let color = ink(&n.stroke.clone().unwrap_or_else(|| text_color(self.scene, n)), alpha);
        let Ok(outline) = kurbo::BezPath::from_svg(data) else {
            return window.paint_quad(gpui::fill(self.bounds(r), absent(alpha)));
        };
        let weight = n.stroke_width.unwrap_or(2.);
        let scale = (r.w.min(r.h) / 24.).max(0.01);
        if weight <= 0. {
            return;
        }
        let (left, top) = (r.cx() - 12. * scale, r.cy() - 12. * scale);
        let at = |p: kurbo::Point| {
            let (x, y) = shapes::flipped(n, r, (left + p.x * scale, top + p.y * scale));
            let (x, y) = shapes::rotate(x, y, r.cx(), r.cy(), turn);
            self.at(x, y)
        };
        // Its weight and dashes are in its own grid, so they keep its proportions.
        let mut path = self.pen(n, weight * scale, scale, None);
        for piece in outline.iter() {
            match piece {
                kurbo::PathEl::MoveTo(to) => path.move_to(at(to)),
                kurbo::PathEl::LineTo(to) => path.line_to(at(to)),
                kurbo::PathEl::QuadTo(by, to) => path.curve_to(at(to), at(by)),
                kurbo::PathEl::CurveTo(a, b, to) => path.cubic_bezier_to(at(to), at(a), at(b)),
                kurbo::PathEl::ClosePath => path.close(),
            }
        }
        if let Ok(path) = path.build() {
            window.paint_path(path, color);
        }
    }

    /// A picture in its box, as its `fit` says; a quiet box until it is read, or when it is
    /// not there.
    fn picture(&self, n: &Node, r: &Rect, alpha: f32, cuts: &[Cut], window: &mut Window) {
        let radii = Self::radii(n, r);
        let Some(Picture::Ready(image, (wide, tall))) = n.src.as_deref().and_then(|src| self.pictures.get(src)) else {
            return window.paint_quad(quad(self.bounds(r), self.corners(radii), absent(alpha), px(0.), Hsla::default(), BorderStyle::Solid));
        };
        let drawn = shapes::picture_box(n, r, *wide, *tall);
        let mut left = Self::fitted(r, radii, cuts);
        if left.pokes {
            left = Fitted { rect: *r, radii, whole: *r, pokes: false };
        }
        // Of a picture that leaves bars of the box empty, only a corner it reaches is round.
        let shown = fit(&drawn, [0.; 4], &[Cut { rect: left.rect, radii: left.radii }]);
        let _ = window.paint_image(self.bounds(&shown.rect), self.bounds(&drawn), self.corners(shown.radii), image.clone(), 0, false);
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
        let bounds = self.bounds(r);
        if words::needed(n) {
            if let Some(laid) = self.fonts.laid(n, wrap) {
                let own = |own: Option<&str>| own.map_or(color, |own| ink(own, color.a));
                laid.paint(bounds.origin, self.zoom(), n.align, wrap.unwrap_or(r.w) as f32, &own, window);
            }
            return;
        }
        let Some((lines, line)) = shaped(&self.fonts.system, n, color, wrap, self.zoom()) else { return };
        let align = match n.align {
            Some(TextAlign::Center) => Align::Center,
            Some(TextAlign::Right) => Align::Right,
            _ => Align::Left,
        };
        let mut top = bounds.origin.y;
        for words in &lines {
            let _ = words.paint(point(bounds.origin.x, top), line, align, Some(bounds), window, cx);
            top += line * (words.wrap_boundaries.len() + 1) as f32;
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_line_under_a_head_stops_short_of_its_tip() {
        let line = vec![(0., 0.), (10., 0.), (10., 10.)];
        assert_eq!(shortened(line.clone(), 0., 4.), [(0., 0.), (10., 0.), (10., 6.)]);
        assert_eq!(shortened(line.clone(), 2., 12.), [(2., 0.), (8., 0.)]);
        assert_eq!(shortened(line.clone(), 0., 0.), line);
    }

    #[test]
    fn words_are_measured_again_when_what_says_how_wide_they_are_changes() {
        let mut n = Node::new(NodeKind::Text);
        n.text = Some("Sign in".into());
        let was = said(&n, None);
        assert_eq!(said(&n, None), was);
        assert_ne!(said(&n, Some(40.)), was);
        n.letter_spacing = Some(0.4);
        assert_ne!(said(&n, None), was);
    }
}

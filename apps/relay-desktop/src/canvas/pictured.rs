//! Layers drawn as pictures: what the toolkit's painter has no way to paint, drawn off the
//! window's thread by the renderer that answers `design.render` (`relay_draw`), at the size it
//! has on the screen, and painted in its place.
//!
//! Which layers, [`Paint::way`] says: only those that need it. One is drawn when it is in view,
//! and again when it, what it holds or what it sits in changes, or the zoom does; the last
//! picture is stretched in its place until the next is there. One batch is made at a time, handed
//! over after [`BATCH`] with what it has by then; a layer out of view holds no picture; and
//! [`IDLE`] after the last one is drawn the renderer lets go of the fonts and files it read.

use super::outline::{self, Cut, fit};
use super::{Paint, corners, gradient};
use crate::solids::Stance;
use gpui::{App, Bounds, RenderImage, Window, px, size};
use relay_bus::design::{Blend, Node, NodeKind, StrokeAlign};
use relay_client::design::bounds::painted_bounds;
use relay_client::design::layout::Placed;
use relay_client::design::{Rect, Scene, shapes};
use relay_draw::paint::{Shot, layer, picture};
use std::cell::RefCell;
use std::collections::{HashMap, HashSet};
use std::path::PathBuf;
use std::rc::Rc;
use std::sync::Arc;
use std::time::{Duration, Instant};

/// Up to this many px a layer is drawn whole, so moving the page draws nothing again; over it,
/// what is in view and this share of the view more on each side.
const WHOLE: f64 = 1_500_000.;
const ROUND: f64 = 0.125;
/// What a batch has made by then is handed over: the rest is asked for again.
const BATCH: Duration = Duration::from_millis(30);
/// The most px drawn round a picture for what is soft past its edge.
const PAD: f64 = 256.;
/// How long after the last picture what the renderer read is kept for the next.
const IDLE: Duration = Duration::from_secs(4);

/// What of a layer is drawn as a picture.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub enum Way {
    /// It and what it holds, on nothing.
    Layer,
    /// It and what it holds on what is under it: it mixes with that.
    Over,
    /// Its own ground on what is under it, seen blurred through it; what it holds is painted on top.
    Glass,
    /// Its border alone, in a gradient; it lies over what it holds.
    Border,
    /// The shadow it casts alone, round a box that is seen through.
    Shadow,
    /// What a frame holds in one of its rounded corners, cut to it (`corners.rs`).
    Corner(u8),
    /// No picture: only which of a frame's corners are crossed is kept.
    Round,
}

/// Whether a layer could be painted from a picture.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Seen {
    Painted,
    /// Its picture is being made, the first one.
    Waits,
}

/// What a picture is of: another is made when any of it is another.
#[derive(Clone, Debug, PartialEq)]
struct Want {
    /// The part of the page it shows, from the corner of the layer's box, and how large that box was.
    area: Rect,
    of: (f64, f64),
    sides: (u32, u32),
    /// Its px a page px.
    scale: f64,
    alpha: f32,
    /// The change of the design after which nothing in it changed.
    version: u64,
    /// The 3D models in it, as the person has them.
    models: Vec<(String, Stance)>,
}

impl Want {
    fn alike(&self, other: &Want) -> bool {
        (self.of, self.scale, self.alpha, self.version, &self.models) == (other.of, other.scale, other.alpha, other.version, &other.models)
    }
}

struct Held {
    version: u64,
    /// What it paints, from its box's corner, as found at a version and a size of that box.
    paints: Option<(u64, (f64, f64), Option<Rect>)>,
    /// The 3D models in it, found likewise.
    models: Option<(u64, Rc<Inside>)>,
    /// Which of its corners what it holds passes, found likewise.
    crossed: Option<(u64, (f64, f64), u8)>,
    drawn: Option<(Want, Arc<RenderImage>)>,
    wants: Option<Want>,
    /// The last frame that painted it.
    frame: u64,
}

type Key = (Way, String);

/// The 3D models a picture shows: those of the layer itself first, so many, then those it mixes with.
struct Inside {
    own: usize,
    all: Vec<String>,
}

#[derive(Default)]
pub struct Pictured {
    held: HashMap<Key, Held>,
    /// The design as the last frame had it.
    seen: Scene,
    page: String,
    changes: u64,
    frame: u64,
    busy: bool,
    batches: u64,
}

/// A batch of pictures to make: a copy of the design, which shares all of it, so it is made on
/// any thread.
struct Work {
    scene: Scene,
    placed: Placed,
    page: String,
    assets: PathBuf,
    list: Vec<(Key, Want, Rect)>,
}

type Made = Vec<(Key, Want, Arc<RenderImage>)>;

fn models(scene: &Scene, id: &str, found: &mut Vec<String>) {
    let Some(n) = scene.node(id).filter(|n| !n.is_hidden()) else { return };
    if n.model.is_some() {
        found.push(id.to_string());
    }
    scene.children(id).iter().for_each(|child| models(scene, child, found));
}

/// The artboard, or other top layer, that `id` is in.
fn top<'a>(scene: &'a Scene, page: &str, mut id: &'a str) -> &'a str {
    while let Some(parent) = scene.parent(id).filter(|parent| *parent != page) {
        id = parent;
    }
    id
}

/// The most any of what `id` holds is blurred, its shadows with it.
fn softest(scene: &Scene, id: &str) -> f64 {
    scene.children(id).iter().filter_map(|child| Some((child, scene.node(child).filter(|n| !n.is_hidden())?))).map(|(child, n)| {
        let cast = shapes::effective_shadows(n).iter().map(|shadow| shadow.blur).fold(0., f64::max);
        n.blur.unwrap_or(0.).max(frost(n).unwrap_or(0.)).max(cast).max(softest(scene, child))
    }).fold(0., f64::max)
}

/// How far glass blurs what is under `n`, as only a frame, rect or ellipse does.
fn frost(n: &Node) -> Option<f64> {
    n.backdrop_blur.filter(|blur| *blur > 0. && matches!(n.kind, NodeKind::Frame | NodeKind::Rect | NodeKind::Ellipse))
}

/// `scene` with nothing over `id`, nor what does not reach into `area`; for `glass`, the layer
/// without what it holds, nor a frame's border, which lies over that.
fn under(scene: &Scene, placed: &Placed, fonts: &relay_draw::fonts::Fonts, id: &str, area: &Rect, glass: bool) -> Scene {
    let mut cut = scene.clone();
    // Clear rather than taken out: a line may run to one of them.
    let clear = |cut: &mut Scene, id: &str| if let Some(n) = cut.node_mut(id) { n.opacity = Some(0.) };
    if glass {
        scene.children(id).iter().for_each(|child| clear(&mut cut, child));
        if let Some(n) = cut.node_mut(id).filter(|n| n.kind == NodeKind::Frame) {
            (n.stroke, n.stroke_gradient) = (None, None);
        }
    }
    let mut at = id;
    while let Some(parent) = scene.parent(at) {
        let mut over = false;
        for near in scene.children(parent) {
            if near == at {
                over = true;
            } else if over || painted_bounds(scene, placed, fonts, near).is_none_or(|reach| !reach.intersects(area)) {
                clear(&mut cut, near);
            }
        }
        at = parent;
    }
    cut
}

impl Work {
    /// As many of its pictures as [`BATCH`] has time for, at least one.
    fn make(&self) -> Made {
        let began = Instant::now();
        let fonts = relay_draw::fonts::Fonts::new(&self.scene);
        let mut made = Vec::new();
        for ((way, id), want, r) in &self.list {
            if let Some(image) = self.draw(*way, id, want, r, &fonts) {
                made.push(((*way, id.clone()), want.clone(), image));
            }
            if began.elapsed() > BATCH {
                break;
            }
        }
        crate::times::say(|| format!("pictured {} of {} in {:.1} ms", made.len(), self.list.len(), began.elapsed().as_secs_f64() * 1e3));
        made
    }

    fn draw(&self, way: Way, id: &str, want: &Want, r: &Rect, fonts: &relay_draw::fonts::Fonts) -> Option<Arc<RenderImage>> {
        let n = self.scene.node(id)?;
        // What is just outside the glass runs in under it, and what is soft into a corner.
        let around = if matches!(way, Way::Corner(_)) { softest(&self.scene, id) } else { frost(n).filter(|_| matches!(way, Way::Glass | Way::Over)).unwrap_or(0.) };
        let pad = if around > 0. { (around * 1.5 * want.scale).ceil().min(PAD) as u32 + 2 } else { 0 };
        let area = want.area.translate(r.x, r.y).inflate(f64::from(pad) / want.scale);
        let (wide, tall) = (want.sides.0 + 2 * pad, want.sides.1 + 2 * pad);
        let scene = match way {
            Way::Layer | Way::Corner(_) | Way::Round => None,
            Way::Over | Way::Glass => Some(under(&self.scene, &self.placed, fonts, id, &area, way == Way::Glass)),
            Way::Border | Way::Shadow => {
                let mut cut = self.scene.clone();
                let n = cut.node_mut(id)?;
                (n.fill, n.gradient, n.text, n.src, n.model) = (Some("#00000000".into()), None, None, None, None);
                (n.opacity, n.blend, n.blur, n.backdrop_blur) = (None, None, None, None);
                if way == Way::Border {
                    (n.shadow, n.shadows) = (None, None);
                } else {
                    (n.stroke, n.stroke_gradient) = (None, None);
                    n.shadows = Some(shapes::effective_shadows(n).iter().filter(|shadow| !shadow.inset).cloned().collect());
                }
                Some(cut)
            }
        };
        // A model as the person turned it, at the step of its clip it is seen at.
        let scene = if want.models.is_empty() { scene } else {
            let mut cut = scene.unwrap_or_else(|| self.scene.clone());
            for (id, stance) in &want.models {
                if let Some(model) = cut.node_mut(id).and_then(|n| n.model.as_mut()) {
                    stance.set(model);
                }
            }
            Some(cut)
        };
        let at_ms = want.models.iter().map(|(_, stance)| stance.at_ms()).find(|at| *at > 0.);
        let shot = Shot { scene: scene.as_ref().unwrap_or(&self.scene), placed: &self.placed, fonts, page: &self.page, area, scale: want.scale, assets: &self.assets, poses: None, at_ms };
        let drawn = match way {
            Way::Layer | Way::Border | Way::Shadow => layer(&shot, id, way != Way::Layer, (wide, tall)),
            Way::Over | Way::Glass => picture(&shot, (wide, tall)),
            Way::Corner(_) | Way::Round => relay_draw::paint::held(&shot, id, (wide, tall)),
        }.ok()?;
        let whole = image::RgbaImage::from_raw(wide, tall, drawn.pixmap.take_demultiplied())?;
        let mut pixels = if pad > 0 { image::imageops::crop_imm(&whole, pad, pad, want.sides.0, want.sides.1).to_image() } else { whole };
        // The painter takes blue first.
        let share = (want.alpha.clamp(0., 1.) * 255.).round() as u16;
        for pixel in pixels.as_chunks_mut::<4>().0 {
            pixel.swap(0, 2);
            pixel[3] = ((u16::from(pixel[3]) * share + 127) / 255) as u8;
        }
        Some(Arc::new(RenderImage::new(vec![image::Frame::new(pixels)])))
    }
}

impl Pictured {
    /// What is held of a layer this frame paints.
    fn entry(&mut self, key: Key) -> &mut Held {
        let (frame, version) = (self.frame, self.changes);
        let held = self.held.entry(key).or_insert_with(|| Held { version, paints: None, models: None, crossed: None, drawn: None, wants: None, frame });
        held.frame = frame;
        held
    }

    /// A frame of `page` begins: what an edit since the last one touched is no longer as drawn.
    pub fn begin(&mut self, scene: &Scene, page: &str) {
        self.frame += 1;
        let elsewhere = self.page != page;
        let changed = scene.changed(&self.seen);
        if changed.is_empty() && !elsewhere {
            return;
        }
        self.changes += 1;
        if !self.held.is_empty() {
            // Read from the start, or another design: what is not as it was then is not stretched
            // in the new one's place.
            if elsewhere || changed.len() >= scene.len() {
                let seen = &self.seen;
                self.held.retain(|(_, id), _| !elsewhere && scene.node(id).is_some_and(|n| seen.node(id) == Some(n)));
            }
            // The changed ones and all that holds them.
            let mut touched: HashSet<&str> = HashSet::new();
            for id in &changed {
                let mut at = Some(*id);
                while let Some(id) = at.filter(|id| touched.insert(id)) {
                    at = scene.parent(id);
                }
            }
            for ((way, id), held) in &mut self.held {
                let mut at = Some(id.as_str());
                let mut stale = touched.contains(id.as_str());
                // What it sits in: its words may take their colour from there.
                while let Some(id) = at.filter(|_| !stale) {
                    stale = changed.contains(id);
                    let parent = scene.parent(id);
                    // On what is under it: whatever its artboard holds.
                    stale |= matches!(way, Way::Over | Way::Glass) && parent == Some(page) && touched.contains(id);
                    at = parent;
                }
                // A connector runs where the nodes it joins are.
                for end in scene.node(id).iter().flat_map(|n| [&n.from, &n.to]).flatten() {
                    let mut at = Some(end.as_str());
                    while let Some(id) = at.filter(|_| !stale) {
                        stale = changed.contains(id);
                        at = scene.parent(id);
                    }
                }
                if stale {
                    held.version = self.changes;
                }
            }
        }
        (self.seen, self.page) = (scene.clone(), page.to_string());
    }

    /// The frame is painted: what it did not show is let go, and what is to be drawn next.
    fn end(&mut self, paint: &Paint) -> Option<Work> {
        let frame = self.frame;
        self.held.retain(|_, held| held.frame == frame);
        if self.busy {
            return None;
        }
        let mut list: Vec<(Key, Want, Rect)> = self.held.iter().filter_map(|(key, held)| {
            let want = held.wants.as_ref().filter(|want| held.drawn.as_ref().is_none_or(|(had, _)| had != *want))?;
            Some((key.clone(), want.clone(), paint.placed.rect(&key.1)?))
        }).collect();
        if list.is_empty() {
            return None;
        }
        // What has none yet first, the smallest before the others: most are there with the first batch.
        list.sort_by_cached_key(|(key, want, _)| (self.held.get(key).is_some_and(|held| held.drawn.is_some()), u64::from(want.sides.0) * u64::from(want.sides.1)));
        self.busy = true;
        let mut scene = paint.scene.clone();
        let mut done = HashSet::new();
        for ((way, id), want, r) in &list {
            let area = want.area.translate(r.x, r.y);
            match way {
                Way::Border | Way::Shadow | Way::Round => {}
                Way::Over | Way::Glass => paint.break_words(top(paint.scene, &self.page, id), &area, &mut scene, &mut done),
                Way::Layer | Way::Corner(_) => paint.break_words(id, &area, &mut scene, &mut done),
            }
        }
        Some(Work { scene, placed: paint.placed.clone(), page: self.page.clone(), assets: paint.solids.borrow().assets.clone(), list })
    }

    /// A batch is made. What went out of view meanwhile is dropped with its picture.
    fn made(&mut self, made: Made) {
        self.busy = false;
        self.batches += 1;
        for (key, want, image) in made {
            if let Some(held) = self.held.get_mut(&key) {
                held.drawn = Some((want, image));
            }
        }
    }
}

/// Makes what the frame just painted asked for, off the window's thread, and has the view that
/// painted it drawn again when it is there.
pub fn run(held: &Rc<RefCell<Pictured>>, paint: &Paint, window: &Window, cx: &App) {
    let Some(work) = held.borrow_mut().end(paint) else { return };
    let (held, view) = (Rc::downgrade(held), window.current_view());
    cx.spawn(async move |cx| {
        let made = cx.background_executor().spawn(async move { work.make() }).await;
        let Some(here) = held.upgrade() else { return let_go() };
        here.borrow_mut().made(made);
        let batches = here.borrow().batches;
        drop(here);
        cx.update(|cx| cx.notify(view));
        cx.background_executor().timer(IDLE).await;
        if held.upgrade().is_none_or(|held| held.borrow().batches == batches && !held.borrow().busy) {
            cx.background_executor().spawn(async { let_go() }).await;
        }
    }).detach();
}

/// Gives back what the renderer keeps from one picture for the next.
fn let_go() {
    relay_draw::let_go();
    crate::design::give_back();
}

impl Paint<'_> {
    /// Breaks the words of `id` and what it holds in `scene` where this window breaks them: the
    /// engine's fonts are its own, and its lines would end elsewhere than the ones laid out for.
    fn break_words(&self, id: &str, area: &Rect, scene: &mut Scene, done: &mut HashSet<String>) {
        let (Some(n), Some(r)) = (self.scene.node(id).filter(|n| !n.is_hidden()), self.placed.rect(id)) else { return };
        if n.text.as_deref().is_some_and(|text| !text.is_empty()) && !matches!(n.kind, NodeKind::Line | NodeKind::Path) && !done.contains(id) {
            done.insert(id.to_string());
            let wrap = match n.kind {
                NodeKind::Text | NodeKind::Sticky => self.placed.wrap_width(n, &r),
                _ => shapes::label_box(n, &r, self.fonts).map(|inner| inner.w),
            };
            if let Some(rows) = self.fonts.rows(n, wrap) && let Some(n) = scene.node_mut(id) {
                *n = super::words::broken(n, &rows);
            }
        }
        let clips = n.kind == NodeKind::Frame && n.clip != Some(false) && shapes::rotation(n) == 0.;
        if !clips || r.intersects(area) {
            self.scene.children(id).iter().for_each(|child| self.break_words(child, area, scene, done));
        }
    }

    /// How `n`, turned by `turn` and `own` as strong as it is, is drawn as a picture; `None` for
    /// one the toolkit paints.
    pub(super) fn way(&self, n: &Node, r: &Rect, turn: f64, own: f32, alpha: f32) -> Option<Way> {
        let some = |v: Option<f64>| v.is_some_and(|v| v > 0.);
        let (glass, soft) = (frost(n).is_some(), some(n.blur));
        let faded = own < 1. && n.kind.holds_children() && !self.scene.children(&n.id).is_empty();
        let round = n.kind == NodeKind::Ellipse && shapes::arc(n).is_none() && (r.w - r.h).abs() < 0.01;
        if n.blend.is_some_and(|blend| blend != Blend::Normal) || (glass && (turn != 0. || soft || faded || shapes::arc(n).is_some())) {
            return Some(Way::Over);
        }
        let casts = || !shapes::effective_shadows(n).is_empty();
        // A gradient there is a paint for on a box alone.
        let hard = n.gradient.as_ref().is_some_and(|gradient| gradient.stops.len() > 1 && !gradient::plain(gradient));
        let edge = n.stroke_gradient.is_some();
        let words = n.text.as_deref().is_some_and(|text| !text.is_empty());
        // A stroke beside a rounded point can be wider than the point is round, and its line would cross itself.
        let tight = n.kind == NodeKind::Polygon && some(n.radius) && n.stroke.is_some() && n.stroke_align != Some(StrokeAlign::Center);
        let layer = soft || faded || match n.kind {
            NodeKind::Page => false,
            NodeKind::Group | NodeKind::Frame => turn != 0.,
            // Letters outlined or in a gradient are the engine's.
            NodeKind::Text => turn != 0. || casts() || n.gradient.is_some() || n.stroke.is_some(),
            NodeKind::Image => n.adjust.is_some() || turn != 0. || alpha < 1. || edge || n.flip_x == Some(true) || n.flip_y == Some(true) || n.src.as_deref().is_some_and(|src| src.ends_with(".svg")),
            NodeKind::Rect | NodeKind::Sticky => edge || (turn != 0. && (words || hard || casts())),
            NodeKind::Ellipse if round && turn == 0. => edge,
            NodeKind::Ellipse | NodeKind::Polygon => edge || tight || hard || casts() || (turn != 0. && words),
            NodeKind::Line | NodeKind::Path => edge || hard || casts() || (turn != 0. && words),
            NodeKind::Icon => casts(),
        };
        if layer { Some(Way::Layer) } else { glass.then_some(Way::Glass) }
    }

    /// Which rounded corners of frame `n` something it holds passes, a bit each: found once, and
    /// again when it changes.
    pub(super) fn crossed(&self, n: &Node, r: &Rect) -> u8 {
        let (key, of) = ((Way::Round, n.id.clone()), (r.w, r.h));
        let (version, had) = {
            let mut all = self.fonts.pictured.borrow_mut();
            let held = all.entry(key.clone());
            (held.version, held.crossed)
        };
        if let Some((.., bits)) = had.filter(|(at, was, _)| (*at, *was) == (version, of)) {
            return bits;
        }
        let bits = self.crosses(n, r);
        self.fonts.pictured.borrow_mut().entry(key).crossed = Some((version, of, bits));
        bits
    }

    /// Paints layer `n` in its box `r` from its picture, and asks for the one it should have.
    pub(super) fn pictured(&self, way: Way, n: &Node, r: &Rect, alpha: f32, cuts: &[Cut], window: &mut Window) -> Seen {
        let mut all = self.fonts.pictured.borrow_mut();
        let page = if matches!(way, Way::Over | Way::Glass) { all.page.clone() } else { String::new() };
        let held = all.entry((way, n.id.clone()));
        let version = held.version;
        let inside = match &held.models {
            Some((at, models)) if *at == version => models.clone(),
            _ => {
                let mut found = Inside { own: 0, all: Vec::new() };
                if !matches!(way, Way::Border | Way::Shadow | Way::Round | Way::Glass) {
                    models(self.scene, &n.id, &mut found.all);
                    found.own = found.all.len();
                }
                if matches!(way, Way::Over | Way::Glass) {
                    models(self.scene, top(self.scene, &page, &n.id), &mut found.all);
                }
                held.models.insert((version, Rc::new(found))).1.clone()
            }
        };
        let models = if inside.all.is_empty() { Vec::new() } else {
            let mut solids = self.solids.borrow_mut();
            inside.all.iter().enumerate().filter_map(|(at, id)| Some((at, id, self.scene.node(id)?.model.as_deref()?))).map(|(at, id, model)| {
                // Painted by no one else, one in here is still there to be turned, played and picked at.
                if at < inside.own && matches!(way, Way::Layer | Way::Over) {
                    solids.rest(id, model);
                }
                (id.clone(), solids.stance(id, model))
            }).collect()
        };
        let of = (r.w, r.h);
        let paints = match (way, held.paints) {
            (Way::Glass | Way::Border, _) => Some(Rect::new(0., 0., r.w, r.h).inflate(shapes::border_reach(n))),
            // A pixel more all round: what shows of it is cut where the plain paint ends.
            (Way::Corner(k), _) => Some(outline::square(&Cut { rect: *r, radii: Self::radii(n, r) }, usize::from(k)).translate(-r.x, -r.y).inflate(1. / self.camera.zoom)),
            (Way::Shadow, _) => Some(Rect::new(0., 0., r.w, r.h).inflate(shapes::shadow_reach(n))),
            (_, Some((version, was, paints))) if (version, was) == (held.version, of) => paints,
            _ => {
                let paints = painted_bounds(self.scene, self.placed, self.fonts, &n.id).map(|paints| paints.translate(-r.x, -r.y));
                held.paints = Some((held.version, of, paints));
                paints
            }
        };
        let view = self.view.translate(-r.x, -r.y);
        let Some(paints) = paints.filter(|paints| paints.w > 0. && paints.h > 0. && paints.intersects(&view)) else { return Seen::Painted };
        let dense = f64::from(window.scale_factor());
        let scale = self.camera.zoom * dense;
        let within = |outer: Rect| {
            let (x, y) = (paints.x.max(outer.x), paints.y.max(outer.y));
            Rect::new(x, y, (paints.right().min(outer.right()) - x).max(0.), (paints.bottom().min(outer.bottom()) - y).max(0.))
        };
        let area = if paints.w * paints.h * scale * scale <= WHOLE { paints } else { within(Rect::new(view.x - view.w * ROUND, view.y - view.h * ROUND, view.w * (1. + 2. * ROUND), view.h * (1. + 2. * ROUND))) };
        let sides = ((area.w * scale).ceil().max(1.), (area.h * scale).ceil().max(1.));
        let want = Want { area: Rect::new(area.x, area.y, sides.0 / scale, sides.1 / scale), of, sides: (sides.0 as u32, sides.1 as u32), scale, alpha, version: held.version, models };
        // One of a part stands until what is in view passes it.
        let seen = within(view);
        if !held.wants.as_ref().is_some_and(|wants| wants.alike(&want) && wants.area.inflate(1. / scale).contains_rect(&seen)) {
            held.wants = Some(want);
        }
        let Some((had, image)) = &held.drawn else { return Seen::Waits };
        // Where the picture held goes now: in its place at this zoom, else stretched to it.
        let by = (r.w / had.of.0.max(1e-6), r.h / had.of.1.max(1e-6));
        let place = Rect::new(r.x + had.area.x * by.0, r.y + had.area.y * by.1, had.area.w * by.0, had.area.h * by.1);
        let mut on = self.bounds(&place);
        if had.scale == scale && had.of == of {
            on = Bounds::new(on.origin.map(|at| px(((f64::from(f32::from(at)) * dense).round() / dense) as f32)), size(px((f64::from(had.sides.0) / dense) as f32), px((f64::from(had.sides.1) / dense) as f32)));
        }
        // What it stands on is in it already where it mixes with that.
        let cuts = if matches!(way, Way::Over | Way::Glass) { &[] } else { cuts };
        let fitted = fit(&place, [0.; 4], cuts);
        let shown = if fitted.rect == place { on } else { self.bounds(&fitted.rect) };
        let _ = window.paint_image(shown, on, corners(fitted.radii, self.camera.zoom), image.clone(), 0, false);
        Seen::Painted
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use relay_client::design::layout::{Estimate, place};
    use serde_json::{Value, json};

    fn page(nodes: Value) -> (Scene, Placed) {
        let mut all = vec![json!({"id": "p", "kind": "page", "fill": "#FFFFFF"})];
        all.extend(nodes.as_array().unwrap().iter().cloned());
        let scene = Scene::new(serde_json::from_value(Value::Array(all)).unwrap());
        let placed = place(&scene, "p", &Estimate);
        (scene, placed)
    }

    fn want(area: Rect, of: (f64, f64)) -> Want {
        Want { area, of, sides: (area.w as u32, area.h as u32), scale: 1., alpha: 1., version: 0, models: Vec::new() }
    }

    fn draw(way: Way, id: &str, (scene, placed): &(Scene, Placed), area: Rect, alpha: f32) -> image::RgbaImage {
        let r = placed.rect(id).unwrap();
        let want = Want { alpha, ..want(area, (r.w, r.h)) };
        let work = Work { scene: scene.clone(), placed: placed.clone(), page: "p".into(), assets: PathBuf::new(), list: vec![((way, id.into()), want.clone(), r)] };
        let made = work.make();
        assert_eq!((made.len(), &made[0].1), (1, &want));
        image::RgbaImage::from_raw(area.w as u32, area.h as u32, made[0].2.as_bytes(0).unwrap().to_vec()).unwrap()
    }

    #[test]
    fn a_layer_is_drawn_on_nothing_and_as_strong_as_what_holds_it() {
        let turned = page(json!([{"id": "f", "parent": "p", "kind": "frame", "x": 100, "y": 100, "w": 40, "h": 40, "fill": "#FF0000", "rotation": 45}]));
        let drawn = draw(Way::Layer, "f", &turned, Rect::new(-10., -10., 60., 60.), 0.5);
        // Blue first. Its corner is up at the top; where it stood unturned is clear.
        assert_eq!((drawn.get_pixel(30, 30).0, drawn.get_pixel(30, 5).0, drawn.get_pixel(12, 12).0[3]), ([0, 0, 255, 128], [0, 0, 255, 128], 0));
    }

    #[test]
    fn a_layer_that_mixes_is_drawn_on_what_is_under_it_and_on_nothing_over_it() {
        let mixed = page(json!([
            {"id": "f", "parent": "p", "kind": "frame", "x": 0, "y": 0, "w": 100, "h": 100, "fill": "#00FF00"},
            {"id": "m", "parent": "f", "kind": "rect", "x": 10, "y": 10, "w": 20, "h": 20, "fill": "#FF0000", "blend": "multiply"},
            {"id": "over", "parent": "f", "kind": "rect", "x": 10, "y": 10, "w": 20, "h": 20, "fill": "#0000FF"},
            {"id": "g", "parent": "p", "kind": "rect", "x": 0, "y": 0, "w": 100, "h": 100, "fill": "#123456"}
        ]));
        let drawn = draw(Way::Over, "m", &mixed, Rect::new(-10., -10., 30., 30.), 1.);
        assert_eq!((drawn.get_pixel(5, 5).0, drawn.get_pixel(20, 20).0), ([0, 255, 0, 255], [0, 0, 0, 255]));
    }

    #[test]
    fn glass_is_drawn_without_what_it_holds_and_a_border_without_what_it_is_round() {
        let glass = page(json!([
            {"id": "left", "parent": "p", "kind": "rect", "x": 0, "y": 0, "w": 50, "h": 60, "fill": "#000000"},
            {"id": "g", "parent": "p", "kind": "frame", "x": 30, "y": 10, "w": 40, "h": 40, "fill": "#FFFFFF00", "backdrop_blur": 20, "stroke": "#FF0000", "stroke_width": 4},
            {"id": "in", "parent": "g", "kind": "rect", "x": 0, "y": 0, "w": 40, "h": 40, "fill": "#0000FF"}
        ]));
        let drawn = draw(Way::Glass, "g", &glass, Rect::new(0., 0., 40., 40.), 1.);
        let [b, g, r, _] = drawn.get_pixel(20, 20).0;
        assert!(b == g && g == r && (90..165).contains(&b), "half black, half white, softened: {b} {g} {r}");
        assert!(drawn.get_pixel(1, 20).0[0] < b && drawn.get_pixel(38, 20).0[0] > b);
        let ringed = page(json!([{"id": "b", "parent": "p", "kind": "frame", "x": 0, "y": 0, "w": 40, "h": 40, "stroke_width": 4,
            "stroke_gradient": {"stops": [{"at": 0, "color": "#FF0000"}, {"at": 1, "color": "#0000FF"}]}}]));
        let drawn = draw(Way::Border, "b", &ringed, Rect::new(0., 0., 40., 40.), 1.);
        let cast = page(json!([{"id": "c", "parent": "p", "kind": "rect", "x": 0, "y": 0, "w": 40, "h": 40, "radius": 20, "fill": "#00FF0044",
            "shadows": [{"x": 0, "y": 0, "blur": 0, "spread": 5, "color": "#0000FF"}, {"x": 0, "y": 0, "blur": 4, "color": "#FF0000", "inset": true}]}]));
        let shadow = draw(Way::Shadow, "c", &cast, Rect::new(-5., -5., 50., 50.), 1.);
        assert_eq!((shadow.get_pixel(25, 2).0, shadow.get_pixel(25, 25).0[3]), ([255, 0, 0, 255], 0));
        assert!(shadow.get_pixel(9, 9).0[3] > 200, "round the box's corner, not in a square's");
        assert!(drawn.get_pixel(20, 1).0[2] > 240 && drawn.get_pixel(20, 38).0[0] > 240 && drawn.get_pixel(20, 20).0[3] == 0);
    }

    #[test]
    fn only_what_a_change_reaches_is_drawn_again() {
        let nodes = |fill: &str, under: &str| json!([
            {"id": "a", "parent": "p", "kind": "frame", "w": 100, "h": 100, "fill": under},
            {"id": "turned", "parent": "a", "kind": "frame", "w": 10, "h": 10, "rotation": 5},
            {"id": "in", "parent": "turned", "kind": "rect", "w": 5, "h": 5, "fill": fill},
            {"id": "beside", "parent": "a", "kind": "rect", "w": 5, "h": 5, "fill": "#111111"},
            {"id": "glass", "parent": "a", "kind": "rect", "w": 5, "h": 5, "backdrop_blur": 4},
            {"id": "b", "parent": "p", "kind": "frame", "w": 100, "h": 100, "rotation": 5}
        ]);
        let (mut scene, _) = page(nodes("#222222", "#333333"));
        let mut all = Pictured::default();
        all.begin(&scene, "p");
        for (way, id) in [(Way::Layer, "turned"), (Way::Glass, "glass"), (Way::Layer, "b")] {
            all.held.insert((way, id.into()), Held { version: all.changes, paints: None, models: None, crossed: None, drawn: None, wants: None, frame: 0 });
        }
        let stale = |all: &mut Pictured, scene: &Scene| {
            all.begin(scene, "p");
            let mut ids: Vec<String> = all.held.iter().filter(|(_, held)| held.version == all.changes).map(|((_, id), _)| id.clone()).collect();
            all.held.values_mut().for_each(|held| held.version = 0);
            ids.sort();
            ids.join(" ")
        };
        let set = |scene: &mut Scene, id: &str| scene.node_mut(id).unwrap().fill = Some("#ABCDEF".into());
        all.held.values_mut().for_each(|held| held.version = 0);
        assert_eq!(stale(&mut all, &scene), "", "the same page again");
        set(&mut scene, "in");
        assert_eq!(stale(&mut all, &scene), "glass turned", "what holds it, and glass on the same artboard");
        set(&mut scene, "beside");
        assert_eq!(stale(&mut all, &scene), "glass");
        set(&mut scene, "a");
        assert_eq!(stale(&mut all, &scene), "glass turned", "what they sit in");
        set(&mut scene, "b");
        assert_eq!(stale(&mut all, &scene), "b");
        // Another design with a layer of the same name: its picture is not this one's.
        let (other, _) = page(json!([{"id": "b", "parent": "p", "kind": "frame", "w": 7, "h": 7, "rotation": 5}]));
        all.begin(&other, "p");
        assert!(all.held.is_empty());
    }
}

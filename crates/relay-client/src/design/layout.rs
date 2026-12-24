//! Where every node of a page lands: auto layout (row, column, wrap and grid), hugging text, stickies
//! that grow to their words, groups as big as their children, pins, absolute children, min and
//! max sizes, and scrolling frames. The canvas measures text (Pango); this decides everything
//! else, so a frame an agent wrote as `layout: column` lays out the same on every redraw.
//!
//! A pass works top down: a node's size first (once a pass, however many ancestors ask), then
//! its box, then its children's. Sizes stay within `MAX_COORD` and boxes within
//! [`PLACED_LIMIT`], so whatever an agent nests or lines up, paint (in `f32`), hit testing and
//! Pango agree on where it is.

use super::geom::Rect;
use super::number::fmt;
use super::scene::Scene;
use super::shards::Shards;
use relay_bus::design::{follow_axis, Column, Items, Justify, Layout, Node, NodeKind, Pin, Sizing, MAX_COORD};
use rustc_hash::{FxHashMap, FxHashSet};
use std::cell::{Cell, RefCell};
use std::collections::HashMap;
use std::hash::BuildHasher;
use std::ops::Range;

/// How far from the page's origin a box is placed, either way: 2^22 px, where an `f32` still
/// holds half a pixel. Paint draws in `f32` and hit testing works in `f64`, so a box an agent
/// nested or lined up past it is placed at it, and both agree where it is (B110). A box's size
/// stops at twice this.
pub const PLACED_LIMIT: f64 = 4_194_304.0;

/// Inner margin of a sticky's text.
pub const STICKY_PAD: f64 = 16.0;
/// Size a sticky starts at.
pub const STICKY_SIZE: f64 = 200.0;
/// Slack when a wrap line is checked for room, so a line that fits exactly is not broken by
/// rounding.
const SLACK: f64 = 1e-6;

/// How deep a pass goes: a design nests [`relay_bus::design::MAX_DEPTH`] deep, and one an older
/// Relay stored deeper is placed down to here, what is further in left unplaced (so not drawn,
/// hit or bounded either: every walk after goes by what is placed). Followed, each level was
/// frames of the stack, which a chain of thousands ran past.
pub const WALK: usize = relay_bus::design::MAX_DEPTH + 8;

/// Measures a text or sticky's words: their size when wrapped at `wrap` px (or unwrapped).
pub trait Measure {
    fn measure(&self, node: &Node, wrap: Option<f64>) -> (f64, f64);
}

/// A column of a grid that names no `columns` is one of so many.
const COLUMNS: usize = 2;

/// How far under the middle of its line a letter's baseline is, as a share of its size: half of
/// what a face reaches above the baseline less what it reaches below. Geist's; the faces a
/// machine has are within a hundredth or two of it, so every canvas can share it.
pub const BASELINE_EM: f64 = 0.355;

/// How far below the top of a text's words its first line's baseline is. Every painter sets a
/// line's letters in the middle of its height, on the baseline of the largest.
pub fn baseline(n: &Node) -> f64 {
    let size = n.font_size.unwrap_or(16.0);
    let first = n.text.as_deref().unwrap_or("").chars().take_while(|c| *c != '\n').count() as u32;
    let runs = || n.runs.iter().flatten().filter(|run| run.start < first);
    let covered: u32 = runs().map(|run| run.end.min(first) - run.start).sum();
    let own = if covered < first || first == 0 { size } else { 0.0 };
    let largest = runs().map(|run| run.font_size.unwrap_or(size)).fold(own, f64::max);
    size * n.line_height.unwrap_or(1.3) / 2.0 + largest * BASELINE_EM
}

/// Words measured without fonts, where no painter is at hand (the engine's contrast flags for
/// design.apply): each character [`ESTIMATE_EM`] of the letter size wide plus the letter
/// spacing, lines `line_height` apart, a line wrapped where the next character would pass
/// `wrap`, at most `max_lines` of them. Close enough to say what lies under a text's centre;
/// not a measure to report sizes from.
pub struct Estimate;

/// A character's width as a share of the letter size, about Geist's average.
pub const ESTIMATE_EM: f64 = 0.55;

impl Measure for Estimate {
    fn measure(&self, n: &Node, wrap: Option<f64>) -> (f64, f64) {
        let size = n.font_size.unwrap_or(16.0);
        let advance = (size * ESTIMATE_EM + n.letter_spacing.unwrap_or(0.0)).max(0.1);
        let (mut w, mut lines) = (0.0_f64, 0.0_f64);
        for line in n.text.as_deref().unwrap_or("").split('\n') {
            let chars = line.chars().count() as f64;
            match wrap {
                Some(room) if chars * advance > room + SLACK && room >= advance => {
                    let per = (room / advance).floor();
                    (w, lines) = (w.max(per * advance), lines + (chars / per).ceil());
                }
                _ => (w, lines) = (w.max(chars * advance), lines + 1.0),
            }
        }
        let lines = n.max_lines.map_or(lines, |most| lines.min(f64::from(most))).max(1.0);
        (w, lines * size * n.line_height.unwrap_or(1.3))
    }
}

/// The width rule a node follows when it names none: a text without a width hugs its words
/// (`Node::w_rule`, which the engine shares).
pub fn w_sizing(n: &Node) -> Sizing {
    n.w_rule()
}

/// The height rule a node follows when it names none: a text hugs its lines (`Node::h_rule`).
pub fn h_sizing(n: &Node) -> Sizing {
    n.h_rule()
}

/// Every placed node's box in page coordinates.
#[derive(Debug, Default, Clone)]
pub struct Placed {
    pub rects: Shards<Rect>,
    /// Where a group's children count their `x`/`y` from: its parent's origin plus its own
    /// `x`/`y` (or where a layout put it). Its box in `rects` is its children's bounds instead.
    pub origins: FxHashMap<String, (f64, f64)>,
    /// Where a scrolled frame's children count their `x`/`y` from: its corner less its offset.
    /// Only frames scrolled away from the start.
    pub content_origin: FxHashMap<String, (f64, f64)>,
    /// Every scrolling frame placed, scrolled or not.
    pub scrolls: FxHashMap<String, Scrolled>,
    /// The width a hugging text was wrapped at because a column stretched it: [`wrap_width`]
    /// alone would draw it on one line (TM-7). Read through [`Placed::wrap_width`].
    pub wraps: Shards<f64>,
}

/// A scrolling frame as placed: how far its content is scrolled, and the box its content spans
/// from the frame's corner (at least the frame), unscrolled, in page coordinates.
#[derive(Debug, Default, Clone, Copy, PartialEq)]
pub struct Scrolled {
    pub offset: (f64, f64),
    pub content: Rect,
}

impl Placed {
    /// Take out what is held of `id`.
    fn forget(&mut self, id: &str) {
        self.rects.remove(id);
        self.origins.remove(id);
        self.content_origin.remove(id);
        self.scrolls.remove(id);
        self.wraps.remove(id);
    }

    pub fn rect(&self, id: &str) -> Option<Rect> {
        self.rects.get(id).copied()
    }

    /// The page point `id`'s children count their `x`/`y` from: a scrolled frame's content
    /// corner, a group's own point (not its children's bounds), any other node's box corner,
    /// `(0, 0)` for what is not placed (a page).
    pub fn origin(&self, id: &str) -> (f64, f64) {
        self.content_origin.get(id).copied().unwrap_or_else(|| self.point(id))
    }

    /// The page point `id`'s own `x`/`y` put it at: a group's own point, any other node's box
    /// corner, `(0, 0)` for what is not placed. Unlike [`Placed::origin`], a scrolled frame's
    /// own corner.
    pub fn point(&self, id: &str) -> (f64, f64) {
        self.origins.get(id).copied().or_else(|| self.rect(id).map(|r| (r.x, r.y))).unwrap_or((0.0, 0.0))
    }

    /// Where a text's or sticky's words wrap in its placed box `rect`: the width layout
    /// measured them at, so paint and the text editor wrap them as layout did.
    pub fn wrap_width(&self, n: &Node, rect: &Rect) -> Option<f64> {
        self.wraps.get(n.id.as_str()).copied().or_else(|| wrap_width(n, rect))
    }
}

/// The box a sticky's words are drawn and typed in: its own, inset by [`STICKY_PAD`] all round.
pub fn sticky_inner(r: &Rect) -> Rect {
    Rect::new(r.x + STICKY_PAD, r.y + STICKY_PAD, (r.w - 2.0 * STICKY_PAD).max(1.0), (r.h - 2.0 * STICKY_PAD).max(1.0))
}

/// Where a text's words wrap, given its placed box: `None` while it hugs them, unless a min or
/// max width bounds it (it was measured at its box then). A hugging text a column stretches
/// wraps too, which only [`Placed::wrap_width`] knows.
pub fn wrap_width(n: &Node, rect: &Rect) -> Option<f64> {
    match n.kind {
        NodeKind::Sticky => Some((rect.w - 2.0 * STICKY_PAD).max(1.0)),
        NodeKind::Text if w_sizing(n) != Sizing::Hug || n.min_w.is_some() || n.max_w.is_some() => Some(rect.w.max(1.0)),
        _ => None,
    }
}

/// A node's own size wherever it is, laid out or hidden (layout places neither a hidden node
/// nor anything inside one): as a page sizes a free child, a hugging text its measured words,
/// a group its shown children's bounds. Flip mirrors a hidden layer with it (B22).
pub fn natural_size(scene: &Scene, id: &str, measure: &dyn Measure) -> (f64, f64) {
    let Some(n) = scene.node(id) else {
        return (0.0, 0.0);
    };
    Pass::new(scene, measure, &|_| None).size(&n.id, None)
}

/// How a frame is drawn against how it is stored, which is what its pinned children follow:
/// its stored `w`/`h` and its placed size. They differ when a layout fills, stretches or hugs
/// it, or a min or max bounds it.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Fit {
    pub stored: (f64, f64),
    pub placed: (f64, f64),
}

/// The fit pinned children of `parent` follow: `None` for a page, a group (pins do not reach
/// through one) or what is not placed.
pub fn fit_of(scene: &Scene, placed: &Placed, parent: &str) -> Option<Fit> {
    let p = scene.node(parent).filter(|p| p.kind == NodeKind::Frame)?;
    let r = placed.rect(parent)?;
    Some(Fit { stored: (p.w, p.h), placed: (r.w, r.h) })
}

/// What a stretching pin (`left_right`, `top_bottom` or `scale`) does to `ids`, or to the free
/// children of those that are frames, that their author most likely did not mean: in a frame
/// layout draws at another size than it stores (it fills, stretches or hugs), the node keeps its
/// stored distances to the frame's edges, so it is drawn past the frame's drawn edge, or to
/// nothing. One sentence each, with the sizes and the fix, in `ids`' order.
pub fn pin_traps(scene: &Scene, placed: &Placed, ids: &[String]) -> Vec<String> {
    let mut seen = std::collections::HashSet::new();
    let mut out = Vec::new();
    let candidates = ids.iter().flat_map(|id| std::iter::once(id.as_str()).chain(scene.children(id).iter().map(String::as_str)));
    for id in candidates {
        if !seen.insert(id) {
            continue;
        }
        let Some(n) = scene.node(id).filter(|n| n.is_pinned() && !is_laid(scene, id)) else { continue };
        let Some(parent) = scene.parent(id) else { continue };
        let (Some(fit), Some(r), Some(pr)) = (fit_of(scene, placed, parent), placed.rect(id), placed.rect(parent)) else { continue };
        let (pin_x, pin_y) = n.pins();
        let axes = [
            (pin_x, "pin_x", "w", "wide", fit.stored.0, fit.placed.0, n.w, r.w, r.x - pr.x, pr.right() - r.right(), "left"),
            (pin_y, "pin_y", "h", "tall", fit.stored.1, fit.placed.1, n.h, r.h, r.y - pr.y, pr.bottom() - r.bottom(), "top"),
        ];
        for (pin, field, size, long, stored, drawn, own, now, before, after, start) in axes {
            if !pin.stretches() || (stored - drawn).abs() <= SLACK || (own - now).abs() <= SLACK {
                continue;
            }
            let past = (-before).max(-after);
            if past <= SLACK && now >= 1.0 {
                continue;
            }
            let how = if pin == Pin::Scale { "scale" } else if field == "pin_x" { "left_right" } else { "top_bottom" };
            let what = if now < 1.0 { "so it is drawn to nothing".to_string() } else { format!("so it runs {} px past {parent}'s edge", fmt(past)) };
            out.push(format!(
                "{id} is drawn {} px {long}, not its {size} {}: it is pinned {how} ({field}) in {parent}, which stores {size} {} but layout draws {} {long}, {what}; give {parent} {size} {}, or pin {id} {start}",
                fmt(now), fmt(own), fmt(stored), fmt(drawn), fmt(drawn)
            ));
        }
    }
    out
}

/// The stored `x`/`y`/`w`/`h` that put `n` at `rel` (its placed box less its parent's origin)
/// in a parent drawn as `fit`: where it sits while the parent is at its stored size. `rel`
/// itself with no fit, or for a node pinned left and top.
pub fn unpinned(n: &Node, fit: Option<Fit>, rel: Rect) -> Rect {
    let Some(fit) = fit else {
        return rel;
    };
    let (px, py) = n.pins();
    let (x, w) = follow_axis(px, rel.x, rel.w, fit.placed.0, fit.stored.0);
    let (y, h) = follow_axis(py, rel.y, rel.h, fit.placed.1, fit.stored.1);
    Rect::new(x, y, w, h)
}

/// How far `n`'s stored `x`/`y` move for it to show `dx`/`dy` further in a parent drawn as
/// `fit`: as far, except along a `scale` pin, which moves `stored / placed` as far.
pub fn stored_shift(n: &Node, fit: Option<Fit>, dx: f64, dy: f64) -> (f64, f64) {
    let Some(fit) = fit else {
        return (dx, dy);
    };
    let (px, py) = n.pins();
    let along = |pin: Pin, d: f64, stored: f64, placed: f64| {
        if pin == Pin::Scale && stored > 0.0 && placed > 0.0 {
            d * stored / placed
        } else {
            d
        }
    };
    (along(px, dx, fit.stored.0, fit.placed.0), along(py, dy, fit.stored.1, fit.placed.1))
}

/// Whether `id` is placed by its parent's auto layout, so its own `x`/`y` mean nothing: the
/// parent lays out its children and `id` is not `absolute`.
pub fn is_laid(scene: &Scene, id: &str) -> bool {
    scene.node(id).is_some_and(|n| !n.is_absolute())
        && scene.parent(id).and_then(|p| scene.node(p)).is_some_and(|p| p.layout_mode() != Layout::None)
}

/// The lines a wrap layout breaks children `widths` wide into, `gap` apart: a new line when the
/// next would pass `room`; a child wider than `room` sits alone on its line; with no `room`, one
/// line.
pub fn break_lines(widths: &[f64], room: Option<f64>, gap: f64) -> Vec<Range<usize>> {
    let mut lines = Vec::new();
    let (mut start, mut used) = (0, 0.0);
    for (i, &w) in widths.iter().enumerate() {
        if i > start && room.is_some_and(|room| used + gap + w > room + SLACK) {
            lines.push(start..i);
            (start, used) = (i, w);
        } else {
            used += if i > start { gap + w } else { w };
        }
    }
    if start < widths.len() {
        lines.push(start..widths.len());
    }
    lines
}

/// Where children of `parent` dropped at page point `p` go, as the index `move` takes: among
/// all its children but `moving`, hidden ones included (the engine counts them, B20), the place
/// of the first one the layout shows after `p`: right of it in a row, below it in a column, on
/// a later line or right of it on the same line in a wrap or a grid. Hidden and absolute children are
/// passed over; with none after `p`, or a parent without auto layout, the end.
pub fn drop_index(scene: &Scene, placed: &Placed, parent: &str, moving: &[String], p: (f64, f64)) -> u32 {
    let mode = scene.node(parent).map_or(Layout::None, Node::layout_mode);
    let rest: Vec<&String> = scene.children(parent).iter().filter(|c| !moving.contains(c)).collect();
    for (i, c) in rest.iter().enumerate() {
        if scene.node(c).is_some_and(Node::is_absolute) {
            continue;
        }
        let Some(r) = placed.rect(c) else {
            continue;
        };
        let after = match mode {
            Layout::Row => p.0 < r.cx(),
            Layout::Column => p.1 < r.cy(),
            Layout::Wrap | Layout::Grid => p.1 < r.y || (p.1 <= r.bottom() && p.0 < r.cx()),
            Layout::None => false,
        };
        if after {
            return i as u32;
        }
    }
    rest.len() as u32
}

/// A size asked of a pass: the node, and the width offered it (only a filling one reads it).
/// A node, the width offered it, and the rules it is measured under ([`As`]).
type SizeKey<'a> = (&'a str, Option<u64>, As);

/// The rules a size is asked under, besides the node's own: stretched across a column (its width
/// read as filling), or measured as it hugs along an axis it fills, where the laid-out parent
/// hugs that axis and so offers no room to fill (a menu's items in a menu that hugs them).
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq, Hash)]
struct As {
    stretch: bool,
    hug_w: bool,
    hug_h: bool,
}

/// One `place`: the scene, the measure, what is placed so far, and every size already worked
/// out. A size depends only on the node, the width offered it and the scene, none of which
/// change during a pass, so each is measured once however many ancestors ask (B45).
struct Pass<'a> {
    scene: &'a Scene,
    measure: &'a dyn Measure,
    /// How far the canvas has scrolled a frame (none for a still picture).
    offsets: &'a dyn Fn(&str) -> Option<(f64, f64)>,
    placed: Placed,
    sizes: RefCell<FxHashMap<SizeKey<'a>, (f64, f64)>>,
    /// Each group's children's bounds, worked out once a pass.
    bounds: RefCell<FxHashMap<&'a str, Option<Rect>>>,
    /// How many levels in the walk is, placing or measuring: [`WALK`] at most.
    deep: Cell<usize>,
}

/// Place every node of `page`, every scrolling frame at its start: the design as a still
/// picture shows it (export, thumbnails, `design.render`).
pub fn place(scene: &Scene, page: &str, measure: &dyn Measure) -> Placed {
    run(scene, page, measure, &|_| None)
}

/// Place every node of `page` with scrolling frames scrolled by `offsets` (the canvas's view,
/// frame id to `(x, y)` px), each held within what its content overflows. The offsets are view
/// state: layout is otherwise the same, and children move with their frame's content.
pub fn place_scrolled<S: BuildHasher>(scene: &Scene, page: &str, measure: &dyn Measure, offsets: &HashMap<String, (f64, f64), S>) -> Placed {
    run(scene, page, measure, &|id| offsets.get(id).copied())
}

fn run(scene: &Scene, page: &str, measure: &dyn Measure, offsets: &dyn Fn(&str) -> Option<(f64, f64)>) -> Placed {
    let mut pass = Pass::new(scene, measure, offsets);
    pass.placed.rects.insert(page, Rect::default());
    for child in scene.children(page) {
        pass.free_child(child, (0.0, 0.0), None);
    }
    pass.placed
}

/// [`place`] for a scene made by edits of `before`, which `placed` places: only the nodes
/// straight on the page that hold something the edits touched are laid out again, since nothing
/// on a page moves what stands beside it. The same boxes as a pass over the whole page.
pub fn place_again(scene: &Scene, page: &str, measure: &dyn Measure, before: &Scene, placed: &Placed) -> Placed {
    // The node straight on the page that holds `id`, in `of`.
    fn top<'s>(of: &'s Scene, page: &str, id: &str) -> Option<&'s str> {
        let mut at = of.node(id)?;
        loop {
            let parent = at.parent.as_deref()?;
            if parent == page {
                return Some(&at.id);
            }
            at = of.node(parent)?;
        }
    }
    let mut again: FxHashSet<&str> = FxHashSet::default();
    for id in scene.changed(before) {
        if id != page {
            again.extend(top(before, page, id).into_iter().chain(top(scene, page, id)));
        }
    }
    let no = |_: &str| None;
    let mut pass = Pass::new(scene, measure, &no);
    pass.placed = placed.clone();
    for id in &again {
        for held in if before.parent(id) == Some(page) { before.subtree(id) } else { Vec::new() } {
            pass.placed.forget(&held);
        }
    }
    for child in scene.children(page) {
        if again.contains(child.as_str()) {
            pass.free_child(child, (0.0, 0.0), None);
        }
    }
    pass.placed
}

impl<'a> Pass<'a> {
    fn new(scene: &'a Scene, measure: &'a dyn Measure, offsets: &'a dyn Fn(&str) -> Option<(f64, f64)>) -> Self {
        Pass { scene, measure, offsets, placed: Placed::default(), sizes: RefCell::default(), bounds: RefCell::default(), deep: Cell::new(0) }
    }

    /// `work` a level further in, or `past` when the walk is [`WALK`] deep already.
    fn deeper<T>(&self, past: impl FnOnce() -> T, work: impl FnOnce() -> T) -> T {
        let deep = self.deep.get();
        if deep >= WALK {
            return past();
        }
        self.deep.set(deep + 1);
        let done = work();
        self.deep.set(deep);
        done
    }

    fn visible(&self, id: &str) -> Option<&'a Node> {
        self.scene.node(id).filter(|n| !n.is_hidden())
    }

    /// The children `id` lays out: those shown and not `absolute`.
    fn flow(&self, id: &str) -> Vec<&'a str> {
        self.scene.children(id).iter().filter(|c| self.visible(c).is_some_and(|n| !n.is_absolute())).map(String::as_str).collect()
    }

    /// A node's own size, given the width a laid-out parent offers it.
    fn size(&self, id: &'a str, offered: Option<f64>) -> (f64, f64) {
        self.size_as(id, offered, As::default())
    }

    /// A node's size when a column stretches it `width` wide: as a filling width reads it,
    /// whatever its own width rule, keeping its height rule (B23).
    fn stretched(&self, id: &'a str, width: f64) -> (f64, f64) {
        self.size_as(id, Some(width), As { stretch: true, ..As::default() })
    }

    /// A node's size, worked out once a pass.
    fn size_as(&self, id: &'a str, offered: Option<f64>, rules: As) -> (f64, f64) {
        let Some(n) = self.scene.node(id) else {
            return (0.0, 0.0);
        };
        let ws = match w_sizing(n) {
            _ if rules.stretch => Sizing::Fill,
            Sizing::Fill if rules.hug_w => Sizing::Hug,
            ws => ws,
        };
        let hs = match h_sizing(n) {
            Sizing::Fill if rules.hug_h => Sizing::Hug,
            hs => hs,
        };
        // Only a filling width reads what is offered: every other offer is the same question.
        let offered = offered.filter(|_| ws == Sizing::Fill);
        // Rules that change nothing for this node ask the same question as none.
        let rules = As { stretch: rules.stretch && w_sizing(n) != Sizing::Fill, hug_w: ws != w_sizing(n) && !rules.stretch, hug_h: hs != h_sizing(n) };
        let key = (id, offered.map(f64::to_bits), rules);
        if let Some(size) = self.sizes.borrow().get(&key) {
            return *size;
        }
        // Past the deepest level a walk goes, its own size: what is inside it is not measured.
        let size = self.deeper(|| (n.w.clamp(0.0, MAX_COORD), n.h.clamp(0.0, MAX_COORD)), || self.size_of(n, ws, hs, offered));
        self.sizes.borrow_mut().insert(key, size);
        size
    }

    /// A node's size under width rule `ws` and height rule `hs`, offered `offered` px across:
    /// its kind's rule, then its min and max, and no more than `MAX_COORD` (B111: however many
    /// children a frame hugs, what it offers a text to wrap at stays within what Pango's 32-bit
    /// units hold).
    fn size_of(&self, n: &'a Node, ws: Sizing, hs: Sizing, offered: Option<f64>) -> (f64, f64) {
        let (w, h) = match n.kind {
            // A group is as big as its children, whatever its own `w`/`h` or sizing say (B2).
            NodeKind::Group => return self.group_bounds(n).map_or((0.0, 0.0), |b| (b.w, b.h)),
            NodeKind::Text => self.text_size(n, ws, hs, offered),
            NodeKind::Sticky => self.sticky_size(n, ws, hs, offered),
            NodeKind::Frame if n.layout_mode() != Layout::None => self.frame_size(n, ws, hs, offered),
            // A filling width takes what is offered; nothing offers one outside a layout.
            _ => (if ws == Sizing::Fill { offered.unwrap_or(n.w) } else { n.w }, n.h),
        };
        let w = n.clamp_w(w).clamp(0.0, MAX_COORD);
        // A height that follows the width, whatever decided that.
        (w, n.height_at(w).unwrap_or_else(|| n.clamp_h(h).clamp(0.0, MAX_COORD)))
    }

    /// A text's words measured wrapped at `wrap` px (never past `MAX_COORD`), or unwrapped.
    fn words(&self, n: &Node, wrap: Option<f64>) -> (f64, f64) {
        self.measure.measure(n, wrap.map(|w| w.min(MAX_COORD)))
    }

    /// A text: its words wrapped at its width (unwrapped while it hugs them, up to `max_w`), as
    /// tall as its lines unless its height is its own.
    fn text_size(&self, n: &Node, ws: Sizing, hs: Sizing, offered: Option<f64>) -> (f64, f64) {
        let (w, lines) = match ws {
            Sizing::Hug => {
                let (mw, mh) = self.words(n, None);
                match n.max_w.filter(|max| mw > *max) {
                    // Past its widest it wraps there: a chat bubble's text.
                    Some(max) => (max, self.words(n, Some(max)).1),
                    None => (mw, mh),
                }
            }
            Sizing::Fixed => {
                let w = n.clamp_w(n.w);
                (w, self.words(n, Some(w)).1)
            }
            // A filling text that no width is offered yet (a row shares its room only after
            // measuring) measures at its own `w`, or unwrapped; the row wraps it at its share.
            Sizing::Fill => match offered.or((n.w > 0.0).then_some(n.w)).map(|w| n.clamp_w(w)) {
                Some(w) => (w, self.words(n, Some(w)).1),
                None => self.words(n, None),
            },
        };
        (w, if hs == Sizing::Hug { lines } else { n.h })
    }

    /// A sticky: as wide as it says (or as it fills, or its words while it hugs), and as tall
    /// as it says, growing to fit its words; hugging, exactly as tall as they are (B119).
    fn sticky_size(&self, n: &Node, ws: Sizing, hs: Sizing, offered: Option<f64>) -> (f64, f64) {
        let pad = 2.0 * STICKY_PAD;
        let own = if n.w > 0.0 { n.w } else { STICKY_SIZE };
        let w = n.clamp_w(match ws {
            Sizing::Fill => offered.unwrap_or(own),
            Sizing::Hug => self.words(n, None).0 + pad,
            Sizing::Fixed => own,
        });
        let words = self.words(n, Some((w - pad).max(1.0))).1 + pad;
        let h = if hs == Sizing::Hug { words } else { (if n.h > 0.0 { n.h } else { STICKY_SIZE }).max(words) };
        (w, h)
    }

    /// A laid-out frame: its width first (its own, what is offered, or what its children take
    /// while it hugs, within its min and max), then its children laid at that width, its
    /// height hugging what they take.
    fn frame_size(&self, n: &'a Node, ws: Sizing, hs: Sizing, offered: Option<f64>) -> (f64, f64) {
        let (hug_w, hug_h) = (ws == Sizing::Hug, hs == Sizing::Hug);
        let own = match ws {
            Sizing::Fixed => Some(n.w),
            Sizing::Fill => offered.or((n.w > 0.0).then_some(n.w)),
            Sizing::Hug => None,
        };
        if !hug_w && !hug_h {
            // A box of its own size: what is inside does not change it.
            return (own.unwrap_or(n.w), n.h);
        }
        let [pt, pr, pb, pl] = n.padding_edges();
        let inner = |w: f64| (w - pl - pr).max(0.0);
        // A wrap that hugs its width breaks its lines at its max_w (one line without).
        let room = own.or(n.max_w.filter(|_| n.layout_mode() == Layout::Wrap));
        let (content_w, mut content_h) = self.content(n, room.map(|w| inner(n.clamp_w(w))));
        let mut w = own.unwrap_or(n.w);
        if hug_w {
            let hugged = content_w + pl + pr;
            w = n.clamp_w(hugged).min(MAX_COORD);
            if w != hugged {
                // Past its min or max it is laid out again at the width it takes, so what wraps
                // or fills in it reflows there and its height follows.
                content_h = self.content(n, Some(inner(w))).1;
            }
        }
        (w, if hug_h { content_h + pt + pb } else { n.h })
    }

    /// What a laid-out frame's children take across and down when laid in `room` px of inner
    /// width (none while the frame hugs it).
    fn content(&self, n: &'a Node, room: Option<f64>) -> (f64, f64) {
        let kids = self.flow(&n.id);
        let gap = n.gap.unwrap_or(0.0);
        if n.layout_mode() == Layout::Wrap {
            let lines = self.wrap_lines(n, &kids, room);
            let wide = lines.iter().map(|l| l.along).fold(0.0, f64::max);
            let rows = n.row_gap.unwrap_or(gap) * lines.len().saturating_sub(1) as f64;
            return (wide.max(0.0), (lines.iter().map(|l| l.depth).sum::<f64>() + rows).max(0.0));
        }
        if n.layout_mode() == Layout::Grid {
            let grid = self.grid(n, &kids, room);
            let rows = n.row_gap.unwrap_or(gap) * grid.rows.len().saturating_sub(1) as f64;
            let across = grid.widths.iter().sum::<f64>() + gap * (grid.widths.len() - 1) as f64;
            return (across.max(0.0), (grid.rows.iter().map(|row| row.depth).sum::<f64>() + rows).max(0.0));
        }
        let row = n.layout_mode() == Layout::Row;
        let (main, cross) = if row { (room, None) } else { (None, room) };
        let slots = self.line_sizes(n, &kids, main, cross, row, false);
        let along = (slots.iter().map(|s| s.main).sum::<f64>() + gap * slots.len().saturating_sub(1) as f64).max(0.0);
        let across = depth_of(&slots);
        if row {
            (along, across)
        } else {
            (across, along)
        }
    }

    /// A wrap layout's lines in `room` px (none: one line). Children break onto lines by what
    /// a row measures them at (a filling one by its own `w`, within its min and max, which
    /// makes `min_w` and `fill` a grid that reflows), then each line is laid as a row: fills
    /// share its room, and it is as tall as its tallest child, stretched ones taking that.
    fn wrap_lines(&self, n: &Node, kids: &[&'a str], room: Option<f64>) -> Vec<Line> {
        let scene = self.scene;
        let gap = n.gap.unwrap_or(0.0);
        let basis: Vec<f64> = kids
            .iter()
            .map(|&c| match scene.node(c) {
                Some(k) if k.kind != NodeKind::Group && w_sizing(k) == Sizing::Fill => k.clamp_w(k.w),
                _ => self.size(c, None).0,
            })
            .collect();
        break_lines(&basis, room, gap)
            .into_iter()
            .map(|range| {
                let line = &kids[range.clone()];
                let mut slots = self.line_sizes(n, line, room, None, true, false);
                let depth = depth_of(&slots);
                for (s, &c) in slots.iter_mut().zip(line).filter(|(s, _)| s.stretch) {
                    s.cross = scene.node(c).map_or(depth, |k| k.clamp_h(depth));
                }
                let along = slots.iter().map(|s| s.main).sum::<f64>() + gap * (line.len() - 1) as f64;
                Line { range, slots, along, depth }
            })
            .collect()
    }

    /// A grid's columns and rows in `room` px of inner width (none while the frame hugs it).
    /// Children fill it row by row, one whose span passes the last column starting the next. A
    /// column of px is that; one that hugs is as wide as the widest child in it, within the room;
    /// shares divide what is left, or while the frame hugs are each as wide as the neediest of
    /// them asks for a share. A child is measured at its cell's width where it fills it, and a
    /// row is as tall as its tallest.
    fn grid(&self, n: &Node, kids: &[&'a str], room: Option<f64>) -> Grid {
        let scene = self.scene;
        let gap = n.gap.unwrap_or(0.0);
        let columns = n.columns.as_ref().map_or_else(|| vec![Column::Share(1.0); COLUMNS], |columns| columns.each());
        let mut lines: Vec<Vec<(usize, Range<usize>)>> = Vec::new();
        let mut at = columns.len();
        for (i, &c) in kids.iter().enumerate() {
            let span = scene.node(c).and_then(|k| k.col_span).map_or(1, usize::from).clamp(1, columns.len());
            if at + span > columns.len() {
                lines.push(Vec::new());
                at = 0;
            }
            lines.last_mut().expect("the first child starts a row").push((i, at..at + span));
            at += span;
        }
        let hugged = As { stretch: false, hug_w: true, hug_h: true };
        // What a column takes of its own accord, and whether what it holds widens it.
        let asks = |column: &Column| matches!(column, Column::Hug) || (room.is_none() && matches!(column, Column::Share(_)));
        let mut widths: Vec<f64> = columns.iter().map(|column| if let Column::Px(px) = column { *px } else { 0.0 }).collect();
        let share = |c: usize| if let Column::Share(share) = columns[c] { share } else { 0.0 };
        if columns.iter().any(asks) {
            // Children of one column first, then those that span several, which share out what
            // their columns are short of.
            let mut cells: Vec<&(usize, Range<usize>)> = lines.iter().flatten().collect();
            cells.sort_by_key(|(_, span)| span.len());
            for (i, span) in cells {
                let open: Vec<usize> = span.clone().filter(|&c| asks(&columns[c])).collect();
                // Where a frame has its width, a share it spans takes what it needs.
                if open.is_empty() || (room.is_some() && span.clone().any(|c| share(c) > 0.0)) {
                    continue;
                }
                let has = widths[span.clone()].iter().sum::<f64>() + gap * (span.len() - 1) as f64;
                let short = self.size_as(kids[*i], None, hugged).0 - has;
                if short <= 0.0 {
                    continue;
                }
                let part = |c: usize| if share(c) > 0.0 { share(c) } else { 1.0 };
                let parts: f64 = open.iter().map(|&c| part(c)).sum();
                for c in open {
                    widths[c] += short * part(c) / parts;
                }
                // The shares of a frame that hugs stay in proportion.
                let each = (0..widths.len()).filter(|&c| share(c) > 0.0).map(|c| widths[c] / share(c)).fold(0.0, f64::max);
                for (c, width) in widths.iter_mut().enumerate().filter(|(c, _)| share(*c) > 0.0) {
                    *width = (each * share(c)).min(MAX_COORD);
                }
            }
        }
        if let Some(room) = room {
            let px = |column: &Column| if let Column::Px(px) = column { *px } else { 0.0 };
            let mut left = room - gap * (columns.len() - 1) as f64 - columns.iter().map(px).sum::<f64>();
            for (width, _) in widths.iter_mut().zip(&columns).filter(|(_, column)| matches!(column, Column::Hug)) {
                *width = width.min(left.max(0.0));
                left -= *width;
            }
            let shares: f64 = (0..widths.len()).map(share).sum();
            for (c, width) in widths.iter_mut().enumerate().filter(|(c, _)| share(*c) > 0.0) {
                *width = left.max(0.0) / shares * share(c);
            }
        }
        let rows = lines
            .into_iter()
            .map(|line| {
                let mut cells: Vec<GridCell> = line
                    .into_iter()
                    .map(|(i, span)| {
                        let k = scene.node(kids[i]).expect("laid children exist");
                        let place = k.stands(n);
                        let group = k.kind == NodeKind::Group;
                        let room = widths[span.clone()].iter().sum::<f64>() + gap * (span.len() - 1) as f64;
                        let wide = !group && (place == Items::Stretch || w_sizing(k) == Sizing::Fill);
                        let rules = As { stretch: wide, hug_w: false, hug_h: true };
                        let (w, h) = self.size_as(kids[i], wide.then_some(room), rules);
                        let stretch = !group && (place == Items::Stretch || h_sizing(k) == Sizing::Fill);
                        let base = if place == Items::Baseline && !stretch { self.base_of(kids[i], w, h) } else { 0.0 };
                        GridCell { child: i, start: span.start, room, wide, slot: Slot { main: w, cross: h, fill: false, stretch, place, base } }
                    })
                    .collect();
                let depth = depth_of(cells.iter().map(|cell| &cell.slot));
                for cell in cells.iter_mut().filter(|cell| cell.slot.stretch) {
                    cell.slot.cross = scene.node(kids[cell.child]).map_or(depth, |k| k.clamp_h(depth));
                }
                GridRow { cells, depth }
            })
            .collect();
        Grid { widths, rows }
    }

    /// How far below its top the line a child `w` by `h` stands on is, where a line of layout
    /// stands on one baseline: the first words' in it, else its bottom edge.
    fn base_of(&self, id: &'a str, w: f64, h: f64) -> f64 {
        self.words_at(id, w, h).unwrap_or(h)
    }

    /// How far below the top of `id`, `w` by `h` px, the baseline of the first words in it is:
    /// a text's, a note's, a label's, or those of the first child with any of a frame that lays
    /// its children out.
    fn words_at(&self, id: &'a str, w: f64, h: f64) -> Option<f64> {
        let n = self.scene.node(id)?;
        match n.kind {
            NodeKind::Text => Some(baseline(n)),
            NodeKind::Sticky => Some(STICKY_PAD + baseline(n)),
            NodeKind::Rect | NodeKind::Ellipse | NodeKind::Polygon if n.text.as_deref().is_some_and(|t| !t.is_empty()) => {
                let [top, right, bottom, left] = n.label_inset(w);
                let tall = self.words(n, Some((w - left - right).max(1.0))).1;
                Some(top + (h - top - bottom - tall) / 2.0 + baseline(n))
            }
            NodeKind::Frame if n.layout_mode() != Layout::None => self.deeper(
                || None,
                || self.spots(n, Rect::new(0.0, 0.0, w, h)).into_iter().find_map(|spot| Some(spot.rect.y + self.words_at(spot.id, spot.rect.w, spot.rect.h)?)),
            ),
            _ => None,
        }
    }

    /// One line of auto layout: each child's length along it and depth across. Filling
    /// children share what `main` leaves, each within its min and max; stretched ones take
    /// `cross`, measured at it across a column (B23); a group does neither (B2). Without
    /// `main` or `cross` (a frame that hugs), each takes its own, one that fills measured as it
    /// would hug. `hugs_main`: the frame hugs along the line, so `main` is what its children
    /// take, and those that fill keep what they measured unless a min or max gave it more or
    /// less room.
    fn line_sizes(&self, n: &Node, kids: &[&'a str], main: Option<f64>, cross: Option<f64>, row: bool, hugs_main: bool) -> Vec<Slot> {
        let mut slots = self.line_lengths(n, kids, main, cross, row, hugs_main);
        // How deep each stands is known once its size is.
        for (s, &c) in slots.iter_mut().zip(kids).filter(|(s, _)| row && s.place == Items::Baseline && !s.stretch) {
            s.base = self.base_of(c, s.main, s.cross);
        }
        slots
    }

    /// [`Pass::line_sizes`], but for the baselines.
    fn line_lengths(&self, n: &Node, kids: &[&'a str], main: Option<f64>, cross: Option<f64>, row: bool, hugs_main: bool) -> Vec<Slot> {
        let scene = self.scene;
        let gap = n.gap.unwrap_or(0.0);
        let mut slots: Vec<Slot> = kids
            .iter()
            .map(|&c| {
                let k = scene.node(c).expect("laid children exist");
                let (main_rule, cross_rule) = if row { (w_sizing(k), h_sizing(k)) } else { (h_sizing(k), w_sizing(k)) };
                let group = k.kind == NodeKind::Group;
                let place = k.stands(n);
                let stretch = !group && (cross_rule == Sizing::Fill || place == Items::Stretch);
                // Along an axis the frame offers no room on, filling is hugging.
                let (hug_main, hug_cross) = (main.is_none() || hugs_main, cross.is_none());
                let (hug_w, hug_h) = if row { (hug_main, hug_cross) } else { (hug_cross, hug_main) };
                let rules = As { stretch: false, hug_w, hug_h };
                let (w, h) = match (row, cross) {
                    (true, _) => self.size_as(c, None, rules),
                    (false, Some(room)) if stretch => self.size_as(c, Some(room), As { stretch: true, ..rules }),
                    (false, room) => self.size_as(c, room, rules),
                };
                let (along, mut across) = if row { (w, h) } else { (h, w) };
                if let (true, true, Some(room)) = (row, stretch, cross) {
                    across = k.clamp_h(room);
                }
                Slot { main: along, cross: across, fill: !group && main_rule == Sizing::Fill, stretch, place, base: 0.0 }
            })
            .collect();
        let fills: Vec<usize> = (0..slots.len()).filter(|&i| slots[i].fill).collect();
        let Some(room) = main.filter(|_| !fills.is_empty()) else {
            return slots;
        };
        let taken: f64 = slots.iter().filter(|s| !s.fill).map(|s| s.main).sum();
        let gaps = gap * (slots.len() - 1) as f64;
        if hugs_main {
            // The frame took what they measured: they keep it, rather than equal shares of it.
            let measured: f64 = fills.iter().map(|&i| slots[i].main).sum();
            if (room - taken - gaps - measured).abs() < 0.5 {
                return slots;
            }
        }
        let bounds: Vec<(Option<f64>, Option<f64>)> = fills
            .iter()
            .map(|&i| scene.node(kids[i]).map_or((None, None), |k| if row { (k.min_w, k.max_w) } else { (k.min_h, k.max_h) }))
            .collect();
        for (&i, share) in fills.iter().zip(shares(room - taken - gaps, &bounds)) {
            slots[i].main = share;
            if row {
                // A filling text wraps at its share, a filling frame lays out at it: their
                // height follows, unless the row stretches them.
                let h = self.size(kids[i], Some(share)).1;
                if !(slots[i].stretch && cross.is_some()) {
                    slots[i].cross = h;
                }
            }
        }
        slots
    }

    /// A group's children's bounds from its own point, shown children only (`None` with none
    /// shown): each child's box at its `x`/`y`, a child group's own bounds where it sits.
    fn group_bounds(&self, g: &'a Node) -> Option<Rect> {
        if let Some(bounds) = self.bounds.borrow().get(g.id.as_str()) {
            return *bounds;
        }
        let mut bounds: Option<Rect> = None;
        for c in self.scene.children(&g.id) {
            let Some(k) = self.visible(c) else {
                continue;
            };
            let r = if k.kind == NodeKind::Group {
                let Some(inner) = self.deeper(|| None, || self.group_bounds(k)) else {
                    continue;
                };
                inner.translate(k.x, k.y)
            } else {
                let (w, h) = self.size(c, None);
                Rect::new(k.x, k.y, w, h)
            };
            bounds = Some(bounds.map_or(r, |b| b.union(&r)));
        }
        self.bounds.borrow_mut().insert(g.id.as_str(), bounds);
        bounds
    }

    /// A child of a page, group or free frame, or an absolute one of a laid-out frame: at its
    /// own `x`/`y` from `origin` (a group: its children's bounds where they sit), carried by its
    /// pins when its frame is drawn at another size than it stores (`fit`).
    fn free_child(&mut self, id: &'a str, origin: (f64, f64), fit: Option<Fit>) {
        let Some(n) = self.visible(id) else {
            return;
        };
        let fit = fit.filter(|_| n.is_pinned());
        let (pin_x, pin_y) = n.pins();
        if n.kind == NodeKind::Group {
            // A group's size is its children's: a pin only moves it (validate keeps stretching
            // pins off groups).
            let b = self.group_bounds(n).unwrap_or_default();
            let (x, y) = fit.map_or((n.x, n.y), |f| {
                (follow_axis(pin_x, n.x, b.w, f.stored.0, f.placed.0).0, follow_axis(pin_y, n.y, b.h, f.stored.1, f.placed.1).0)
            });
            self.arrange(id, Rect::new(origin.0 + x + b.x, origin.1 + y + b.y, b.w, b.h));
            return;
        }
        let (mut w, mut h) = self.size(id, None);
        let (mut x, mut y) = (n.x, n.y);
        if let Some(f) = fit {
            let (fx, fw) = follow_axis(pin_x, x, w, f.stored.0, f.placed.0);
            x = fx;
            let fw = if pin_x.stretches() { n.clamp_w(fw).min(MAX_COORD) } else { w };
            if fw != w {
                // Stretched wider or narrower, its words or children reflow there and its
                // height follows.
                (w, h) = (fw, self.stretched(id, fw).1);
            }
            let (fy, fh) = follow_axis(pin_y, y, h, f.stored.1, f.placed.1);
            y = fy;
            if pin_y.stretches() {
                h = n.clamp_h(fh).min(MAX_COORD);
            }
        }
        self.arrange(id, Rect::new(origin.0 + x, origin.1 + y, w, h));
    }

    /// Places `id` at `rect` (a group: where its children's bounds land), then what is inside
    /// it.
    fn arrange(&mut self, id: &'a str, rect: Rect) {
        let scene = self.scene;
        let Some(n) = scene.node(id) else {
            return;
        };
        // Its children are placed from where it is placed, so paint and hit agree on them too.
        let rect = bounded(rect);
        let deep = self.deep.get();
        if deep >= WALK {
            // As deep as a walk goes: it is placed, and nothing inside it.
            self.placed.rects.insert(id, rect);
            return;
        }
        self.deep.set(deep + 1);
        self.place_inside(n, id, rect);
        self.deep.set(deep);
    }

    /// [`Pass::arrange`] of `n`, a level further in.
    fn place_inside(&mut self, n: &'a Node, id: &'a str, rect: Rect) {
        let scene = self.scene;
        let children = scene.children(id);
        match (n.kind, n.layout_mode()) {
            (NodeKind::Group, _) => {
                // `rect` is where its children's bounds land, freely or in a layout's slot (B2):
                // they count from there less where their bounds start.
                let b = self.group_bounds(n).unwrap_or_default();
                let (ox, oy) = (limit(rect.x - b.x), limit(rect.y - b.y));
                self.placed.origins.insert(id.to_string(), (ox, oy));
                for child in children {
                    self.free_child(child, (ox, oy), None);
                }
                let bounds = Rect::bounds(children.iter().filter_map(|c| self.placed.rects.get(c)));
                self.placed.rects.insert(id, bounds.unwrap_or(Rect::new(ox, oy, 0.0, 0.0)));
            }
            (_, Layout::None) => {
                self.placed.rects.insert(id, rect);
                let fit = (n.kind == NodeKind::Frame).then_some(Fit { stored: (n.w, n.h), placed: (rect.w, rect.h) });
                for child in children {
                    self.free_child(child, (rect.x, rect.y), fit);
                }
                self.scroll(n, rect);
            }
            _ => {
                self.placed.rects.insert(id, rect);
                self.lay_out(n, rect);
                // Absolute children after the flow, from the frame's corner (not its padding),
                // in no one's way.
                let fit = Some(Fit { stored: (n.w, n.h), placed: (rect.w, rect.h) });
                for child in children.iter().filter(|c| scene.node(c).is_some_and(Node::is_absolute)) {
                    self.free_child(child, (rect.x, rect.y), fit);
                }
                self.scroll(n, rect);
            }
        }
    }

    /// A scrolling frame, its children placed: the box its content spans (to its furthest
    /// child, and a laid-out frame's padding after its flow), and its children moved by the
    /// offset asked for, held within what overflows (feature-layout 2.5).
    fn scroll(&mut self, n: &'a Node, rect: Rect) {
        let Some(scroll) = n.scroll.filter(|_| n.kind == NodeKind::Frame) else {
            return;
        };
        let laid = n.layout_mode() != Layout::None;
        let [_, pr, pb, _] = if laid { n.padding_edges() } else { [0.0; 4] };
        let scene = self.scene;
        let (mut right, mut bottom) = (rect.right(), rect.bottom());
        for c in scene.children(&n.id) {
            let Some(r) = self.placed.rect(c) else {
                continue;
            };
            let pad = laid && !scene.node(c).is_some_and(Node::is_absolute);
            right = right.max(r.right() + if pad { pr } else { 0.0 });
            bottom = bottom.max(r.bottom() + if pad { pb } else { 0.0 });
        }
        let content = Rect::new(rect.x, rect.y, right - rect.x, bottom - rect.y);
        let want = (self.offsets)(&n.id).unwrap_or((0.0, 0.0));
        let within = |want: f64, scrolls: bool, room: f64| if scrolls && want.is_finite() { want.clamp(0.0, room.max(0.0)) } else { 0.0 };
        let offset = (within(want.0, scroll.x(), content.w - rect.w), within(want.1, scroll.y(), content.h - rect.h));
        self.placed.scrolls.insert(n.id.clone(), Scrolled { offset, content });
        if offset == (0.0, 0.0) {
            return;
        }
        let (dx, dy) = (-offset.0, -offset.1);
        for d in scene.subtree(&n.id).iter().skip(1) {
            if let Some(r) = self.placed.rects.get_mut(d) {
                *r = bounded(r.translate(dx, dy));
            }
            for o in [self.placed.origins.get_mut(d), self.placed.content_origin.get_mut(d)].into_iter().flatten() {
                *o = (limit(o.0 + dx), limit(o.1 + dy));
            }
            if let Some(s) = self.placed.scrolls.get_mut(d) {
                s.content = s.content.translate(dx, dy);
            }
        }
        self.placed.content_origin.insert(n.id.clone(), (limit(rect.x + dx), limit(rect.y + dy)));
    }

    /// Auto layout: each child in its place inside the frame's padding.
    fn lay_out(&mut self, frame: &'a Node, rect: Rect) {
        for spot in self.spots(frame, rect) {
            if let Some(wrap) = spot.wrap {
                self.placed.wraps.insert(spot.id, wrap);
            }
            self.arrange(spot.id, spot.rect);
        }
    }

    /// Where the children `frame` lays out stand while it is at `rect`.
    fn spots(&self, frame: &'a Node, rect: Rect) -> Vec<Spot<'a>> {
        let [pt, pr, pb, pl] = frame.padding_edges();
        let inner = Rect::new(rect.x + pl, rect.y + pt, (rect.w - pl - pr).max(0.0), (rect.h - pt - pb).max(0.0));
        let kids = self.flow(&frame.id);
        let mut out = Vec::with_capacity(kids.len());
        // Lines from the top, `row_gap` apart (default `gap`).
        let row_gap = frame.row_gap.unwrap_or(frame.gap.unwrap_or(0.0));
        let mut at = 0.0;
        match frame.layout_mode() {
            Layout::Wrap => {
                for line in self.wrap_lines(frame, &kids, Some(inner.w)) {
                    let band = Rect::new(inner.x, inner.y + at, inner.w, line.depth);
                    self.place_line(frame, &kids[line.range], &line.slots, band, true, &mut out);
                    at += line.depth + row_gap;
                }
            }
            Layout::Grid => {
                let gap = frame.gap.unwrap_or(0.0);
                let left = |grid: &Grid| inner.w - grid.widths.iter().sum::<f64>() - gap * (grid.widths.len() - 1) as f64;
                // One that hugs its width took what its columns ask for: they keep it, rather than
                // shares of it a rounding could make too narrow for their words.
                let hugged = (w_sizing(frame) == Sizing::Hug).then(|| self.grid(frame, &kids, None)).filter(|grid| left(grid).abs() < 0.5);
                let grid = hugged.unwrap_or_else(|| self.grid(frame, &kids, Some(inner.w)));
                // Columns with room left stand as `justify` puts a row's children.
                let free = left(&grid);
                let (lead, between) = spread(frame, if free > SLACK { free } else { 0.0 }, grid.widths.len());
                for row in &grid.rows {
                    let up = up_of(row.cells.iter().map(|cell| &cell.slot));
                    for cell in &row.cells {
                        let (id, s) = (kids[cell.child], &cell.slot);
                        let x = lead + grid.widths[..cell.start].iter().sum::<f64>() + (gap + between) * cell.start as f64;
                        // Where a cell is wider than its child, `justify` places it there too.
                        let over = cell.room - s.main;
                        let aside = match frame.justify {
                            Some(Justify::Center) => over / 2.0,
                            Some(Justify::End) => over,
                            _ => 0.0,
                        };
                        let rect = Rect::new(inner.x + x + aside, inner.y + at + s.across(row.depth, up), s.main, s.cross);
                        out.push(Spot { id, rect, wrap: self.reflowed(id, cell.wide).then_some(s.main) });
                    }
                    at += row.depth + row_gap;
                }
            }
            mode => {
                let row = mode == Layout::Row;
                let (main, cross) = if row { (inner.w, inner.h) } else { (inner.h, inner.w) };
                let hugs_main = (if row { w_sizing(frame) } else { h_sizing(frame) }) == Sizing::Hug;
                let slots = self.line_sizes(frame, &kids, Some(main), Some(cross), row, hugs_main);
                self.place_line(frame, &kids, &slots, inner, row, &mut out);
            }
        }
        out
    }

    /// Whether `id` is a hugging text laid at a width that is not its words' (`stretched`): it was
    /// measured wrapped at it.
    fn reflowed(&self, id: &str, stretched: bool) -> bool {
        stretched && self.scene.node(id).is_some_and(|k| k.kind == NodeKind::Text && w_sizing(k) == Sizing::Hug)
    }

    /// Places one line's children in `inner`: `justify` along it, `items` across.
    fn place_line(&self, frame: &Node, kids: &[&'a str], slots: &[Slot], inner: Rect, row: bool, out: &mut Vec<Spot<'a>>) {
        let (length, depth) = if row { (inner.w, inner.h) } else { (inner.h, inner.w) };
        let gap = frame.gap.unwrap_or(0.0);
        let free = length - slots.iter().map(|s| s.main).sum::<f64>() - gap * slots.len().saturating_sub(1) as f64;
        let (mut at, between) = match frame.justify {
            // Nothing is left between children that fill.
            Some(Justify::SpaceBetween) if slots.iter().any(|s| s.fill) => (0.0, 0.0),
            _ => spread(frame, free, slots.len()),
        };
        let gap = gap + between;
        let up = up_of(slots);
        for (&c, s) in kids.iter().zip(slots) {
            let offset = s.across(depth, up);
            let rect = if row {
                Rect::new(inner.x + at, inner.y + offset, s.main, s.cross)
            } else {
                Rect::new(inner.x + offset, inner.y + at, s.cross, s.main)
            };
            out.push(Spot { id: c, rect, wrap: self.reflowed(c, !row && s.stretch).then_some(s.cross) });
            at += s.main + gap;
        }
    }
}

/// How `frame`'s `justify` shares out `free` px beside `count` things in a line: before the
/// first, and more between each two. What does not fit overflows from the start when it is to be
/// spread, as in CSS, rather than overlapping (B114); a gap of its own still applies.
fn spread(frame: &Node, free: f64, count: usize) -> (f64, f64) {
    let (room, n) = (free.max(0.0), count.max(1) as f64);
    match frame.justify.unwrap_or(Justify::Start) {
        Justify::Start => (0.0, 0.0),
        Justify::Center => (free / 2.0, 0.0),
        Justify::End => (free, 0.0),
        Justify::SpaceBetween if count > 1 => (0.0, room / (n - 1.0)),
        Justify::SpaceBetween => (0.0, 0.0),
        Justify::SpaceAround => (room / n / 2.0, room / n),
        Justify::SpaceEvenly => (room / (n + 1.0), room / (n + 1.0)),
    }
}

/// How far down a line its baseline is: the furthest any child that stands on it needs.
fn up_of<'s>(slots: impl IntoIterator<Item = &'s Slot>) -> f64 {
    slots.into_iter().filter(|s| s.on_line()).map(|s| s.base).fold(0.0, f64::max)
}

/// How deep a line is: its deepest child, or more where those on its baseline reach further
/// below it and above it than any one does.
fn depth_of<'s>(slots: impl IntoIterator<Item = &'s Slot> + Clone) -> f64 {
    let up = up_of(slots.clone());
    slots.into_iter().map(|s| if s.on_line() { up - s.base + s.cross } else { s.cross }).fold(0.0, f64::max)
}

/// `v` within [`PLACED_LIMIT`] of the page's origin.
fn limit(v: f64) -> f64 {
    v.clamp(-PLACED_LIMIT, PLACED_LIMIT)
}

/// `r` placed within [`PLACED_LIMIT`].
fn bounded(r: Rect) -> Rect {
    Rect::new(limit(r.x), limit(r.y), r.w.clamp(0.0, 2.0 * PLACED_LIMIT), r.h.clamp(0.0, 2.0 * PLACED_LIMIT))
}

/// One child's place in a line of auto layout: its length along the line and depth across,
/// whether it fills along it and whether it stretches across, where it stands across, and how far
/// below its top the baseline is that it stands on.
#[derive(Debug, Clone, Copy)]
struct Slot {
    main: f64,
    cross: f64,
    fill: bool,
    stretch: bool,
    place: Items,
    base: f64,
}

impl Slot {
    /// Whether it stands on its line's baseline (in a column nothing does).
    fn on_line(&self) -> bool {
        self.place == Items::Baseline && !self.stretch
    }

    /// How far into a line `depth` deep, its baseline `up` down, the child starts.
    fn across(&self, depth: f64, up: f64) -> f64 {
        match self.place {
            _ if self.on_line() => up - self.base,
            Items::Start | Items::Stretch | Items::Baseline => 0.0,
            Items::Center => (depth - self.cross) / 2.0,
            Items::End => depth - self.cross,
        }
    }
}

/// Where a laid-out frame puts one child, and the width a hugging text
/// was wrapped at because it was stretched.
struct Spot<'a> {
    id: &'a str,
    rect: Rect,
    wrap: Option<f64>,
}

/// A grid laid out: how wide each column is, and its rows.
struct Grid {
    widths: Vec<f64>,
    rows: Vec<GridRow>,
}

/// One row of a grid and how deep it is.
struct GridRow {
    cells: Vec<GridCell>,
    depth: f64,
}

/// A child in its cell: which, the column it starts in, the width of those it spans, whether it
/// takes it all, and its size there.
struct GridCell {
    child: usize,
    start: usize,
    room: f64,
    wide: bool,
    slot: Slot,
}

/// One line of a wrap layout: which children, their slots, how long it is and how deep.
struct Line {
    range: Range<usize>,
    slots: Vec<Slot>,
    along: f64,
    depth: f64,
}

/// Equal shares of `room` (none below 0) for filling children bounded by `bounds` (min, max).
/// A share a bound changes is kept at the bound and the others share what is left, the way CSS
/// resolves flexible lengths: when the bounds would add room in all, those held to a minimum are
/// kept first, when they would take it, those held to a maximum.
fn shares(room: f64, bounds: &[(Option<f64>, Option<f64>)]) -> Vec<f64> {
    let clamp = |v: f64, (lo, hi): (Option<f64>, Option<f64>)| {
        let v = hi.map_or(v, |hi| v.min(hi));
        lo.map_or(v, |lo| v.max(lo))
    };
    let mut kept: Vec<Option<f64>> = vec![None; bounds.len()];
    loop {
        let open: Vec<usize> = (0..bounds.len()).filter(|&i| kept[i].is_none()).collect();
        if open.is_empty() {
            break;
        }
        let each = ((room - kept.iter().flatten().sum::<f64>()) / open.len() as f64).max(0.0);
        let pull: f64 = open.iter().map(|&i| clamp(each, bounds[i]) - each).sum();
        for &i in &open {
            let bound = clamp(each, bounds[i]);
            if pull == 0.0 || (pull > 0.0 && bound > each) || (pull < 0.0 && bound < each) {
                kept[i] = Some(if pull == 0.0 { each } else { bound });
            }
        }
    }
    kept.into_iter().map(|s| s.unwrap_or(0.0)).collect()
}

#[cfg(test)]
pub(crate) mod tests {
    use super::*;
    use serde_json::json;
    use crate::design::scene::tests::node;
    use relay_bus::design::{NodeKind as K, NodeOp, PinX, PinY, Scroll};

    /// 8 px per character, 20 px a line, wrapping whole characters.
    pub(crate) struct Mono;
    impl Measure for Mono {
        fn measure(&self, n: &Node, wrap: Option<f64>) -> (f64, f64) {
            let chars = n.text.as_deref().unwrap_or("").chars().count() as f64;
            let natural = chars * 8.0;
            match wrap {
                Some(w) if natural > w && w >= 8.0 => {
                    let per_line = (w / 8.0).floor();
                    (per_line * 8.0, (chars / per_line).ceil() * 20.0)
                }
                _ => (natural, 20.0),
            }
        }
    }

    fn text(id: &str, parent: &str, words: &str) -> Node {
        let mut n = node(id, Some(parent), K::Text, [0.0; 4]);
        n.text = Some(words.into());
        n
    }

    #[test]
    fn free_children_sit_at_their_offsets() {
        let s = crate::design::scene::tests::sample();
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("b"), Some(Rect::new(10.0, 10.0, 50.0, 50.0)));
        // "Hi" hugs: 2 characters, one line.
        assert_eq!(p.rect("c"), Some(Rect::new(100.0, 10.0, 16.0, 20.0)));
    }

    #[test]
    fn a_column_hugs_and_stacks() {
        let mut card = node("card", Some("p1"), K::Frame, [100.0, 50.0, 0.0, 0.0]);
        card.layout = Some(Layout::Column);
        card.gap = Some(10.0);
        card.padding = Some(vec![20.0]);
        card.w_sizing = Some(Sizing::Hug);
        card.h_sizing = Some(Sizing::Hug);
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            card,
            text("t1", "card", "Title"),
            node("r", Some("card"), K::Rect, [999.0, 999.0, 120.0, 30.0]),
        ]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("t1"), Some(Rect::new(120.0, 70.0, 40.0, 20.0)));
        assert_eq!(p.rect("r"), Some(Rect::new(120.0, 100.0, 120.0, 30.0)));
        assert_eq!(p.rect("card"), Some(Rect::new(100.0, 50.0, 160.0, 100.0)));
    }

    #[test]
    fn a_row_shares_its_room_and_centres_across() {
        let mut bar = node("bar", Some("p1"), K::Frame, [0.0, 0.0, 300.0, 50.0]);
        bar.layout = Some(Layout::Row);
        bar.items = Some(Items::Center);
        bar.gap = Some(10.0);
        let mut grow = node("grow", Some("bar"), K::Rect, [0.0, 0.0, 10.0, 10.0]);
        grow.w_sizing = Some(Sizing::Fill);
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            bar,
            node("icon", Some("bar"), K::Rect, [0.0, 0.0, 30.0, 30.0]),
            grow,
            node("end", Some("bar"), K::Rect, [0.0, 0.0, 40.0, 20.0]),
        ]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("icon"), Some(Rect::new(0.0, 10.0, 30.0, 30.0)));
        assert_eq!(p.rect("grow"), Some(Rect::new(40.0, 20.0, 210.0, 10.0)));
        assert_eq!(p.rect("end"), Some(Rect::new(260.0, 15.0, 40.0, 20.0)));
    }

    #[test]
    fn space_between_and_hidden_children() {
        let mut bar = node("bar", Some("p1"), K::Frame, [0.0, 0.0, 100.0, 10.0]);
        bar.layout = Some(Layout::Row);
        bar.justify = Some(Justify::SpaceBetween);
        let mut gone = node("gone", Some("bar"), K::Rect, [0.0, 0.0, 10.0, 10.0]);
        gone.hidden = Some(true);
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            bar,
            node("a", Some("bar"), K::Rect, [0.0, 0.0, 10.0, 10.0]),
            gone,
            node("b", Some("bar"), K::Rect, [0.0, 0.0, 10.0, 10.0]),
        ]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("a").unwrap().x, 0.0);
        assert_eq!(p.rect("b").unwrap().x, 90.0);
        assert!(p.rect("gone").is_none());
    }

    #[test]
    fn a_filling_text_wraps_to_its_column() {
        let mut col = node("col", Some("p1"), K::Frame, [0.0, 0.0, 100.0, 0.0]);
        col.layout = Some(Layout::Column);
        col.h_sizing = Some(Sizing::Hug);
        let mut para = text("para", "col", "abcdefghijklmnopqrstuvwxy"); // 25 chars = 200 px
        para.w_sizing = Some(Sizing::Fill);
        let s = Scene::new(vec![node("p1", None, K::Page, [0.0; 4]), col, para]);
        let p = place(&s, "p1", &Mono);
        // 12 characters a line in 100 px: 3 lines.
        assert_eq!(p.rect("para"), Some(Rect::new(0.0, 0.0, 100.0, 60.0)));
        assert_eq!(p.rect("col").unwrap().h, 60.0);
    }

    #[test]
    fn a_filling_text_in_a_hugging_row_wraps_to_its_share() {
        let mut card = node("card", Some("p1"), K::Frame, [0.0, 0.0, 200.0, 0.0]);
        card.layout = Some(Layout::Row);
        card.gap = Some(10.0);
        card.h_sizing = Some(Sizing::Hug);
        let mut words = text("words", "card", "abcdefghijklmnopqrstuvwxyz0123"); // 30 chars = 240 px
        words.w_sizing = Some(Sizing::Fill);
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            card,
            node("avatar", Some("card"), K::Ellipse, [0.0, 0.0, 30.0, 30.0]),
            words,
        ]);
        let p = place(&s, "p1", &Mono);
        // 160 px left after the avatar and the gap: 20 characters a line, 2 lines.
        assert_eq!(p.rect("words"), Some(Rect::new(40.0, 0.0, 160.0, 40.0)));
        // The row knew its width, so it measured the text at its share: it holds both lines.
        assert_eq!(p.rect("card").unwrap().h, 40.0);
    }

    #[test]
    fn a_group_counts_its_children_from_its_own_point_not_their_bounds() {
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            node("g", Some("p1"), K::Group, [100.0, 100.0, 0.0, 0.0]),
            node("r", Some("g"), K::Rect, [50.0, 40.0, 10.0, 10.0]),
        ]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("g"), Some(Rect::new(150.0, 140.0, 10.0, 10.0)));
        assert_eq!(p.origin("g"), (100.0, 100.0));
    }

    #[test]
    fn groups_bound_their_children_and_stickies_grow() {
        let mut long = node("s", Some("p1"), K::Sticky, [0.0, 0.0, 0.0, 0.0]);
        long.text = Some("x".repeat(200));
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            node("g", Some("p1"), K::Group, [100.0, 100.0, 0.0, 0.0]),
            node("g1", Some("g"), K::Rect, [0.0, 0.0, 10.0, 10.0]),
            node("g2", Some("g"), K::Rect, [20.0, 30.0, 10.0, 10.0]),
            long,
        ]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("g"), Some(Rect::new(100.0, 100.0, 30.0, 40.0)));
        assert_eq!((p.origin("g"), p.origin("g2"), p.origin("p1")), ((100.0, 100.0), (120.0, 130.0), (0.0, 0.0)));
        // 168 px of text width holds 21 characters a line: 10 lines, 200 + 32 > 200.
        assert_eq!(p.rect("s"), Some(Rect::new(0.0, 0.0, 200.0, 232.0)));
    }

    /// A group the column lays out, holding r1 [0,0,50,30] and r2 [60,10,40,40] shifted by
    /// `(dx, dy)`, then a 80×20 rect.
    fn grouped(dx: f64, dy: f64) -> Scene {
        let mut col = node("col", Some("p1"), K::Frame, [0.0, 0.0, 200.0, 0.0]);
        col.layout = Some(Layout::Column);
        col.gap = Some(10.0);
        col.h_sizing = Some(Sizing::Hug);
        Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            col,
            node("g", Some("col"), K::Group, [999.0, 999.0, 0.0, 0.0]),
            node("r1", Some("g"), K::Rect, [dx, dy, 50.0, 30.0]),
            node("r2", Some("g"), K::Rect, [60.0 + dx, 10.0 + dy, 40.0, 40.0]),
            node("next", Some("col"), K::Rect, [0.0, 0.0, 80.0, 20.0]),
        ])
    }

    /// B2: a group in auto layout took no room (its stored 0×0), so the next sibling landed on
    /// its children; it takes their bounds.
    #[test]
    fn a_group_in_a_column_takes_its_bounds_and_pushes_the_next_sibling_down() {
        let p = place(&grouped(0.0, 0.0), "p1", &Mono);
        assert_eq!(p.rect("g"), Some(Rect::new(0.0, 0.0, 100.0, 50.0)));
        assert_eq!(p.rect("next").unwrap().y, 60.0);
        assert_eq!(p.rect("col").unwrap().h, 80.0);
        assert_eq!((p.origin("g"), p.rect("r2")), ((0.0, 0.0), Some(Rect::new(60.0, 10.0, 40.0, 40.0))));
    }

    /// B2, B90: children that start off the group's point (20 px in, or 10 px left of it)
    /// still land in its slot, the group's point moving so they do.
    #[test]
    fn a_group_whose_children_start_off_its_point_lands_in_its_slot() {
        let p = place(&grouped(20.0, 20.0), "p1", &Mono);
        assert_eq!(p.rect("g"), Some(Rect::new(0.0, 0.0, 100.0, 50.0)));
        assert_eq!((p.origin("g"), p.rect("r1").unwrap().x), ((-20.0, -20.0), 0.0));
        let p = place(&grouped(-10.0, 0.0), "p1", &Mono);
        assert_eq!(p.rect("g"), Some(Rect::new(0.0, 0.0, 100.0, 50.0)));
        assert_eq!(p.origin("g"), (10.0, 0.0));
        assert_eq!(p.rect("next").unwrap().y, 60.0);
    }

    /// A group neither fills a row nor stretches across it, whatever sizing it stores: it is as
    /// big as its children, in a group of its own too.
    #[test]
    fn a_group_neither_fills_nor_stretches() {
        let mut bar = node("bar", Some("p1"), K::Frame, [0.0, 0.0, 300.0, 100.0]);
        bar.layout = Some(Layout::Row);
        bar.items = Some(Items::Stretch);
        let mut g = node("g", Some("bar"), K::Group, [0.0, 0.0, 0.0, 0.0]);
        g.w_sizing = Some(Sizing::Fill);
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            bar,
            g,
            node("inner", Some("g"), K::Group, [5.0, 5.0, 0.0, 0.0]),
            node("dot", Some("inner"), K::Ellipse, [10.0, 0.0, 20.0, 20.0]),
            node("after", Some("bar"), K::Rect, [0.0, 0.0, 30.0, 30.0]),
        ]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("g"), Some(Rect::new(0.0, 0.0, 20.0, 20.0)));
        assert_eq!(p.rect("dot"), Some(Rect::new(0.0, 0.0, 20.0, 20.0)));
        assert_eq!(p.rect("after"), Some(Rect::new(20.0, 0.0, 30.0, 100.0)));
    }

    /// B23: a stretched child was measured at its own width but laid out at the column's, so a
    /// fixed-height text reported its words' height and a stretched hugging frame its unwrapped
    /// height. Stretch is one rule now: filling the column's width, keeping its height rule.
    #[test]
    fn a_fixed_height_text_keeps_its_height_under_stretch() {
        let mut col = node("col", Some("p1"), K::Frame, [0.0, 0.0, 100.0, 0.0]);
        col.layout = Some(Layout::Column);
        col.h_sizing = Some(Sizing::Hug);
        col.items = Some(Items::Stretch);
        let mut t = text("t", "col", "Hi");
        t.h_sizing = Some(Sizing::Fixed);
        t.h = 40.0;
        let s = Scene::new(vec![node("p1", None, K::Page, [0.0; 4]), col, t]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("t"), Some(Rect::new(0.0, 0.0, 100.0, 40.0)));
        assert_eq!(p.rect("col").unwrap().h, 40.0);
    }

    #[test]
    fn a_stretched_hugging_frame_measures_at_the_column_width() {
        let mut outer = node("outer", Some("p1"), K::Frame, [0.0, 0.0, 200.0, 0.0]);
        outer.layout = Some(Layout::Column);
        outer.h_sizing = Some(Sizing::Hug);
        outer.items = Some(Items::Stretch);
        let mut card = node("card", Some("outer"), K::Frame, [0.0; 4]);
        card.layout = Some(Layout::Column);
        card.h_sizing = Some(Sizing::Hug);
        let mut words = text("words", "card", "abcdefghijklmnopqrstuvwxyz0123"); // 240 px
        words.w_sizing = Some(Sizing::Fill);
        let mut caption = text("caption", "outer", "abcdefghijklmnopqrstuvwxyz0123"); // hugs: 240 px
        caption.hidden = Some(true);
        let s = Scene::new(vec![node("p1", None, K::Page, [0.0; 4]), outer, card, words, caption]);
        let p = place(&s, "p1", &Mono);
        // 25 characters a line in 200 px: two lines.
        assert_eq!(p.rect("card"), Some(Rect::new(0.0, 0.0, 200.0, 40.0)));
        assert_eq!(p.rect("words"), Some(Rect::new(0.0, 0.0, 200.0, 40.0)));
        assert_eq!(p.rect("outer").unwrap().h, 40.0);
    }

    /// A hugging text a column stretches wraps at the column's width, and the column holds its
    /// lines.
    #[test]
    fn a_stretched_hugging_text_wraps_at_the_column_width() {
        let mut card = node("card", Some("p1"), K::Frame, [0.0, 0.0, 200.0, 0.0]);
        card.layout = Some(Layout::Column);
        card.h_sizing = Some(Sizing::Hug);
        card.items = Some(Items::Stretch);
        card.padding = Some(vec![10.0]);
        let s = Scene::new(vec![node("p1", None, K::Page, [0.0; 4]), card, text("t", "card", "abcdefghijklmnopqrstuvwxyz0123")]);
        let p = place(&s, "p1", &Mono);
        // 180 px holds 22 characters a line: two lines.
        assert_eq!(p.rect("t"), Some(Rect::new(10.0, 10.0, 180.0, 40.0)));
        assert_eq!(p.rect("card").unwrap().h, 60.0);
    }

    /// B114: space_between with children wider than the row overlapped them; they overflow
    /// from the start instead.
    #[test]
    fn space_between_overflows_instead_of_overlapping() {
        let mut bar = node("bar", Some("p1"), K::Frame, [0.0, 0.0, 100.0, 10.0]);
        bar.layout = Some(Layout::Row);
        bar.justify = Some(Justify::SpaceBetween);
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            bar,
            node("a", Some("bar"), K::Rect, [0.0, 0.0, 60.0, 10.0]),
            node("b", Some("bar"), K::Rect, [0.0, 0.0, 60.0, 10.0]),
        ]);
        let p = place(&s, "p1", &Mono);
        assert_eq!((p.rect("a").unwrap().x, p.rect("b").unwrap().x), (0.0, 60.0));
    }

    /// B119: a sticky's height filling a column took its word height instead of its share, and
    /// hugging changed nothing; hugging is exactly its words now.
    #[test]
    fn a_filling_sticky_takes_its_share_of_a_column() {
        let mut col = node("col", Some("p1"), K::Frame, [0.0, 0.0, 200.0, 400.0]);
        col.layout = Some(Layout::Column);
        let mut sticky = node("s", Some("col"), K::Sticky, [0.0, 0.0, 200.0, 0.0]);
        sticky.text = Some("hi".into());
        sticky.h_sizing = Some(Sizing::Fill);
        let mut hugs = node("hug", Some("p1"), K::Sticky, [300.0, 0.0, 200.0, 0.0]);
        hugs.text = Some("hi".into());
        hugs.h_sizing = Some(Sizing::Hug);
        let mut wide = node("wide", Some("p1"), K::Sticky, [600.0, 0.0, 0.0, 0.0]);
        wide.text = Some("hello".into());
        wide.w_sizing = Some(Sizing::Hug);
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            col,
            node("top", Some("col"), K::Rect, [0.0, 0.0, 200.0, 100.0]),
            sticky,
            hugs,
            wide,
        ]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("s"), Some(Rect::new(0.0, 100.0, 200.0, 300.0)));
        assert_eq!(p.rect("hug").unwrap().h, 52.0);
        // Hugging its width: its words and the margins, as tall as it says or its words.
        assert_eq!(p.rect("wide"), Some(Rect::new(600.0, 0.0, 72.0, 200.0)));
    }

    /// Min and max bound every size layout works out: a hug, a fill share (the others share
    /// what a bounded one leaves), a stretch.
    #[test]
    fn min_and_max_bound_hug_and_fill() {
        let mut bar = node("bar", Some("p1"), K::Frame, [0.0, 0.0, 300.0, 40.0]);
        bar.layout = Some(Layout::Row);
        bar.items = Some(Items::Stretch);
        let mut a = node("a", Some("bar"), K::Rect, [0.0, 0.0, 10.0, 10.0]);
        a.w_sizing = Some(Sizing::Fill);
        a.max_w = Some(50.0);
        a.max_h = Some(30.0);
        let mut b = node("b", Some("bar"), K::Rect, [0.0, 0.0, 10.0, 10.0]);
        b.w_sizing = Some(Sizing::Fill);
        let mut chip = node("chip", Some("p1"), K::Frame, [0.0, 100.0, 0.0, 0.0]);
        chip.layout = Some(Layout::Row);
        chip.w_sizing = Some(Sizing::Hug);
        chip.h_sizing = Some(Sizing::Hug);
        chip.min_w = Some(100.0);
        chip.max_h = Some(15.0);
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            bar,
            a,
            b,
            chip,
            node("dot", Some("chip"), K::Ellipse, [0.0, 0.0, 30.0, 20.0]),
        ]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("a"), Some(Rect::new(0.0, 0.0, 50.0, 30.0)));
        assert_eq!(p.rect("b"), Some(Rect::new(50.0, 0.0, 250.0, 40.0)));
        assert_eq!(p.rect("chip"), Some(Rect::new(0.0, 100.0, 100.0, 15.0)));
    }

    /// Fill shares resolve as CSS does: a bound that would add room in all keeps its minimum
    /// first, one that would take room keeps its maximum first.
    #[test]
    fn shares_keep_bounded_children_and_share_the_rest() {
        assert_eq!(shares(300.0, &[(None, Some(50.0)), (None, None)]), vec![50.0, 250.0]);
        assert_eq!(shares(100.0, &[(None, Some(30.0)), (Some(90.0), None)]), vec![10.0, 90.0]);
        assert_eq!(shares(100.0, &[(Some(80.0), None), (Some(80.0), None)]), vec![80.0, 80.0]);
        assert_eq!(shares(-20.0, &[(None, None), (Some(5.0), None)]), vec![0.0, 5.0]);
        assert_eq!(shares(90.0, &[(None, None); 3]), vec![30.0; 3]);
        assert!(shares(10.0, &[]).is_empty());
    }

    /// A hugging text past its max_w wraps there, and one short of its min_w is that wide.
    #[test]
    fn a_hugging_text_wraps_at_max_w() {
        let mut bubble = text("bubble", "p1", "abcdefghijklmnopqrstuvwxy"); // 200 px
        bubble.max_w = Some(100.0);
        let mut short = text("short", "p1", "Hi");
        short.min_w = Some(60.0);
        let s = Scene::new(vec![node("p1", None, K::Page, [0.0; 4]), bubble, short]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("bubble"), Some(Rect::new(0.0, 0.0, 100.0, 60.0)));
        assert_eq!(p.rect("short"), Some(Rect::new(0.0, 0.0, 60.0, 20.0)));
    }

    /// A hugging frame past its max_w is laid out at it: a filling text in it wraps there, and
    /// the frame's height follows.
    #[test]
    fn a_hugging_frame_past_max_w_lays_out_at_max_w() {
        let mut card = node("card", Some("p1"), K::Frame, [0.0; 4]);
        card.layout = Some(Layout::Column);
        card.w_sizing = Some(Sizing::Hug);
        card.h_sizing = Some(Sizing::Hug);
        card.max_w = Some(120.0);
        let mut words = text("words", "card", "abcdefghijklmnopqrstuvwxy"); // 200 px
        words.w_sizing = Some(Sizing::Fill);
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            card,
            node("bar", Some("card"), K::Rect, [0.0, 0.0, 200.0, 10.0]),
            words,
        ]);
        let p = place(&s, "p1", &Mono);
        // 120 px holds 15 characters a line: two lines.
        assert_eq!(p.rect("words"), Some(Rect::new(0.0, 10.0, 120.0, 40.0)));
        assert_eq!(p.rect("card"), Some(Rect::new(0.0, 0.0, 120.0, 50.0)));
    }

    /// A 400 px column holding a header that fills its width but stores `stored_w`, height 60,
    /// with `kids` in the header.
    fn header(stored_w: f64, kids: Vec<Node>) -> Scene {
        let mut screen = node("screen", Some("p1"), K::Frame, [0.0, 0.0, 400.0, 800.0]);
        screen.layout = Some(Layout::Column);
        let mut head = node("head", Some("screen"), K::Frame, [0.0, 0.0, stored_w, 60.0]);
        head.w_sizing = Some(Sizing::Fill);
        let mut nodes = vec![node("p1", None, K::Page, [0.0; 4]), screen, head];
        nodes.extend(kids);
        Scene::new(nodes)
    }

    fn pinned(id: &str, rect: [f64; 4], pin: PinX) -> Node {
        let mut n = node(id, Some("head"), K::Rect, rect);
        n.pin_x = Some(pin);
        n
    }

    /// A header filling a 400 px screen but stored 300 wide: its right, centre, stretching
    /// and scaled children follow it; the others stay where they are.
    fn pinned_header() -> Scene {
        header(300.0, vec![
            pinned("right", [260.0, 10.0, 24.0, 24.0], PinX::Right),
            pinned("centre", [140.0, 10.0, 20.0, 20.0], PinX::Center),
            pinned("bar", [10.0, 50.0, 280.0, 4.0], PinX::LeftRight),
            pinned("half", [30.0, 0.0, 60.0, 10.0], PinX::Scale),
            node("left", Some("head"), K::Rect, [5.0, 5.0, 10.0, 10.0]),
        ])
    }

    #[test]
    fn a_filling_header_moves_its_right_and_centre_pins() {
        let s = pinned_header();
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("head"), Some(Rect::new(0.0, 0.0, 400.0, 60.0)));
        assert_eq!(p.rect("right"), Some(Rect::new(360.0, 10.0, 24.0, 24.0)));
        assert_eq!(p.rect("centre"), Some(Rect::new(190.0, 10.0, 20.0, 20.0)));
        assert_eq!(p.rect("bar"), Some(Rect::new(10.0, 50.0, 380.0, 4.0)));
        assert_eq!(p.rect("half"), Some(Rect::new(40.0, 0.0, 80.0, 10.0)));
        assert_eq!(p.rect("left"), Some(Rect::new(5.0, 5.0, 10.0, 10.0)));
    }

    /// A photo pinned top_bottom in a card a column fills: the card stores the 100 px a frame is
    /// added with but is drawn 260 tall, so the photo keeps 160 px past the card's bottom and is
    /// drawn 420 tall. Said once, of the photo or of the card; the header's bar, which fits, is
    /// not.
    #[test]
    fn a_stretching_pin_past_its_frame_is_said() {
        let mut screen = node("screen", Some("p1"), K::Frame, [0.0, 0.0, 400.0, 260.0]);
        screen.layout = Some(Layout::Column);
        let mut card = node("card", Some("screen"), K::Frame, [0.0, 0.0, 400.0, 100.0]);
        card.h_sizing = Some(Sizing::Fill);
        let mut photo = node("photo", Some("card"), K::Rect, [0.0, 0.0, 400.0, 260.0]);
        photo.pin_y = Some(PinY::TopBottom);
        let s = Scene::new(vec![node("p1", None, K::Page, [0.0; 4]), screen, card, photo]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("photo").map(|r| r.h), Some(420.0));
        let said = pin_traps(&s, &p, &["photo".into(), "card".into()]);
        assert_eq!(said, ["photo is drawn 420 px tall, not its h 260: it is pinned top_bottom (pin_y) in card, which stores h 100 but layout draws 260 tall, so it runs 160 px past card's edge; give card h 260, or pin photo top"]);
        let s = pinned_header();
        assert!(pin_traps(&s, &place(&s, "p1", &Mono), &["head".into()]).is_empty(), "the bar stretches inside the header");
    }

    /// Read back against the header's fit, each placed box is its stored one; a drag along a
    /// scale pin moves the stored `x` less than it shows.
    #[test]
    fn unpinned_reads_a_placed_box_back_to_stored() {
        let s = pinned_header();
        let p = place(&s, "p1", &Mono);
        let fit = fit_of(&s, &p, "head");
        assert_eq!(fit, Some(Fit { stored: (300.0, 60.0), placed: (400.0, 60.0) }));
        for id in ["right", "centre", "bar", "half", "left"] {
            let n = s.node(id).unwrap();
            assert_eq!(unpinned(n, fit, p.rect(id).unwrap()), Rect::new(n.x, n.y, n.w, n.h), "{id}");
        }
        assert_eq!(stored_shift(s.node("half").unwrap(), fit, 40.0, 8.0), (30.0, 8.0));
        assert_eq!(stored_shift(s.node("right").unwrap(), fit, 40.0, 8.0), (40.0, 8.0));
        assert_eq!((fit_of(&s, &p, "p1"), fit_of(&s, &p, "nope")), (None, None));
    }

    /// A parent with no stored width: pins count from 0, so a right pin's `x` is from the right
    /// edge and a scale does nothing.
    #[test]
    fn scale_from_a_parent_of_no_size_does_nothing() {
        let s = header(0.0, vec![
            pinned("half", [10.0, 0.0, 20.0, 10.0], PinX::Scale),
            pinned("close", [-40.0, 8.0, 24.0, 24.0], PinX::Right),
        ]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("half"), Some(Rect::new(10.0, 0.0, 20.0, 10.0)));
        assert_eq!(p.rect("close"), Some(Rect::new(360.0, 8.0, 24.0, 24.0)));
    }

    /// Pins act only in a frame: children of a page or a group stay at their `x`/`y`.
    #[test]
    fn pins_in_a_page_or_group_change_nothing() {
        let mut free = node("free", Some("p1"), K::Rect, [10.0, 10.0, 20.0, 20.0]);
        free.pin_x = Some(PinX::Right);
        let mut inside = node("inside", Some("g"), K::Rect, [5.0, 5.0, 20.0, 20.0]);
        inside.pin_y = Some(PinY::Bottom);
        let s = Scene::new(vec![node("p1", None, K::Page, [0.0; 4]), free, node("g", Some("p1"), K::Group, [100.0, 0.0, 0.0, 0.0]), inside]);
        let p = place(&s, "p1", &Mono);
        assert_eq!((p.rect("free"), p.rect("inside")), (Some(Rect::new(10.0, 10.0, 20.0, 20.0)), Some(Rect::new(105.0, 5.0, 20.0, 20.0))));
    }

    /// An absolute child of a hugging column keeps its own place from the frame's corner and
    /// neither pushes its siblings nor grows the frame.
    #[test]
    fn an_absolute_child_keeps_its_place_and_takes_no_room() {
        let mut card = node("card", Some("p1"), K::Frame, [100.0, 50.0, 0.0, 0.0]);
        card.layout = Some(Layout::Column);
        card.gap = Some(10.0);
        card.padding = Some(vec![20.0]);
        card.w_sizing = Some(Sizing::Hug);
        card.h_sizing = Some(Sizing::Hug);
        let mut badge = node("badge", Some("card"), K::Ellipse, [150.0, -8.0, 16.0, 16.0]);
        badge.absolute = Some(true);
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            card,
            text("t1", "card", "Title"),
            badge,
            node("r", Some("card"), K::Rect, [999.0, 999.0, 120.0, 30.0]),
        ]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("t1"), Some(Rect::new(120.0, 70.0, 40.0, 20.0)));
        assert_eq!(p.rect("r"), Some(Rect::new(120.0, 100.0, 120.0, 30.0)));
        assert_eq!(p.rect("card"), Some(Rect::new(100.0, 50.0, 160.0, 100.0)));
        assert_eq!(p.rect("badge"), Some(Rect::new(250.0, 42.0, 16.0, 16.0)));
    }

    /// Laid: in auto layout and not absolute. A group's and a page's children are not.
    #[test]
    fn is_laid_means_the_layout_places_it() {
        let mut row = node("row", Some("p1"), K::Frame, [0.0, 0.0, 100.0, 100.0]);
        row.layout = Some(Layout::Row);
        let mut badge = node("badge", Some("row"), K::Rect, [0.0; 4]);
        badge.absolute = Some(true);
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            row,
            node("cell", Some("row"), K::Rect, [0.0; 4]),
            badge,
            node("g", Some("p1"), K::Group, [0.0; 4]),
            node("in", Some("g"), K::Rect, [0.0; 4]),
        ]);
        let laid: Vec<bool> = ["cell", "badge", "row", "in", "g", "p1", "nope"].iter().map(|id| is_laid(&s, id)).collect();
        assert_eq!(laid, [true, false, false, false, false, false, false]);
        assert_eq!(fit_of(&s, &place(&s, "p1", &Mono), "g"), None);
    }

    /// An absolute badge pinned right of a row that hugs its label, stored with no width: its
    /// `x` counts from the right edge however wide the label makes the row.
    #[test]
    fn an_absolute_badge_pinned_right_of_a_hugging_row() {
        let mut tab = node("tab", Some("p1"), K::Frame, [0.0, 0.0, 0.0, 40.0]);
        tab.layout = Some(Layout::Row);
        tab.w_sizing = Some(Sizing::Hug);
        tab.items = Some(Items::Center);
        tab.padding = Some(vec![0.0, 12.0]);
        let mut badge = node("badge", Some("tab"), K::Ellipse, [-20.0, -6.0, 16.0, 16.0]);
        badge.absolute = Some(true);
        badge.pin_x = Some(PinX::Right);
        let s = Scene::new(vec![node("p1", None, K::Page, [0.0; 4]), tab, text("label", "tab", "Inbox"), badge]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("tab"), Some(Rect::new(0.0, 0.0, 64.0, 40.0)));
        assert_eq!(p.rect("label"), Some(Rect::new(12.0, 10.0, 40.0, 20.0)));
        assert_eq!(p.rect("badge"), Some(Rect::new(44.0, -6.0, 16.0, 16.0)));
    }

    /// A text pinned left and right in a panel drawn 100 px wider than it stores is 100 px
    /// wider, and its words rewrap there.
    #[test]
    fn a_left_right_text_rewraps_at_its_stretched_width() {
        let mut col = node("col", Some("p1"), K::Frame, [0.0, 0.0, 300.0, 400.0]);
        col.layout = Some(Layout::Column);
        let mut panel = node("panel", Some("col"), K::Frame, [0.0, 0.0, 200.0, 100.0]);
        panel.w_sizing = Some(Sizing::Fill);
        let mut words = text("words", "panel", "abcdefghijklmnopqrstuvwxyz0123"); // 240 px
        [words.x, words.y, words.w] = [10.0, 10.0, 180.0];
        words.pin_x = Some(PinX::LeftRight);
        let s = Scene::new(vec![node("p1", None, K::Page, [0.0; 4]), col, panel, words]);
        let p = place(&s, "p1", &Mono);
        // Stored, 180 px wraps it on two lines; at 280 px it takes one.
        assert_eq!(p.rect("words"), Some(Rect::new(10.0, 10.0, 280.0, 20.0)));
        assert_eq!(wrap_width(s.node("words").unwrap(), &p.rect("words").unwrap()), Some(280.0));
    }

    #[test]
    fn break_lines_puts_an_overwide_child_alone() {
        assert_eq!(break_lines(&[50.0, 200.0, 30.0, 30.0], Some(100.0), 10.0), vec![0..1, 1..2, 2..4]);
        assert_eq!(break_lines(&[50.0, 40.0], Some(100.0), 10.0), vec![0..2], "an exact fit stays on one line");
        assert_eq!(break_lines(&[50.0, 41.0], Some(100.0), 10.0), vec![0..1, 1..2]);
        assert_eq!(break_lines(&[500.0, 500.0], None, 10.0), vec![0..2]);
        assert_eq!(break_lines(&[], Some(10.0), 0.0), Vec::<Range<usize>>::new());
    }

    /// A wrap frame `w` wide (0: hugging) holding `count` chips 60×20.
    fn chips(w: f64, count: usize) -> (Node, Vec<Node>) {
        let mut tags = node("tags", Some("p1"), K::Frame, [0.0, 0.0, w, 0.0]);
        tags.layout = Some(Layout::Wrap);
        tags.gap = Some(10.0);
        tags.h_sizing = Some(Sizing::Hug);
        if w == 0.0 {
            tags.w_sizing = Some(Sizing::Hug);
        }
        let kids = (0..count).map(|i| node(&format!("c{i}"), Some("tags"), K::Rect, [0.0, 0.0, 60.0, 20.0])).collect();
        (tags, kids)
    }

    fn scene_of(frame: Node, kids: Vec<Node>) -> Scene {
        let mut nodes = vec![node("p1", None, K::Page, [0.0; 4]), frame];
        nodes.extend(kids);
        Scene::new(nodes)
    }

    #[test]
    fn wrap_breaks_lines_and_hugs_their_height() {
        let (mut tags, kids) = chips(200.0, 5);
        tags.row_gap = Some(5.0);
        let p = place(&scene_of(tags, kids), "p1", &Mono);
        // 60 + 10 + 60 + 10 + 60 fills 200 exactly: three a line.
        let at: Vec<(f64, f64)> = (0..5).map(|i| p.rect(&format!("c{i}")).map(|r| (r.x, r.y)).unwrap()).collect();
        assert_eq!(at, [(0.0, 0.0), (70.0, 0.0), (140.0, 0.0), (0.0, 25.0), (70.0, 25.0)]);
        assert_eq!(p.rect("tags"), Some(Rect::new(0.0, 0.0, 200.0, 45.0)));
    }

    /// A wrap that hugs its width breaks at its max_w (in its padding), else keeps one line.
    #[test]
    fn a_hugging_wrap_breaks_at_max_w() {
        let (mut tags, kids) = chips(0.0, 5);
        tags.max_w = Some(150.0);
        tags.padding = Some(vec![10.0]);
        let p = place(&scene_of(tags, kids.clone()), "p1", &Mono);
        // 130 px inside: two a line, three lines 10 apart.
        assert_eq!(p.rect("tags"), Some(Rect::new(0.0, 0.0, 150.0, 100.0)));
        assert_eq!(p.rect("c4"), Some(Rect::new(10.0, 70.0, 60.0, 20.0)));
        let (tags, kids) = chips(0.0, 5);
        let p = place(&scene_of(tags, kids), "p1", &Mono);
        assert_eq!(p.rect("tags"), Some(Rect::new(0.0, 0.0, 340.0, 20.0)));
    }

    /// Filling children break by their own width (min_w makes a grid) and share their line's
    /// room; a filling text wraps at its share.
    #[test]
    fn wrap_fill_children_share_their_line() {
        let mut grid = node("grid", Some("p1"), K::Frame, [0.0, 0.0, 300.0, 0.0]);
        grid.layout = Some(Layout::Wrap);
        grid.gap = Some(10.0);
        grid.h_sizing = Some(Sizing::Hug);
        let card = |id: &str| {
            let mut c = node(id, Some("grid"), K::Rect, [0.0, 0.0, 0.0, 50.0]);
            c.w_sizing = Some(Sizing::Fill);
            c.min_w = Some(120.0);
            c
        };
        let mut caption = text("caption", "grid", "abcdefghijklmnopqrstuvwxyz0123"); // 240 px
        caption.w_sizing = Some(Sizing::Fill);
        caption.w = 100.0;
        let s = scene_of(grid, vec![card("a"), card("b"), card("c"), caption]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("a"), Some(Rect::new(0.0, 0.0, 145.0, 50.0)));
        assert_eq!(p.rect("b"), Some(Rect::new(155.0, 0.0, 145.0, 50.0)));
        // "c" (120) and the caption (100) share the second line: 145 each.
        assert_eq!(p.rect("c"), Some(Rect::new(0.0, 60.0, 145.0, 50.0)));
        // 145 px holds 18 characters a line: two lines.
        assert_eq!(p.rect("caption"), Some(Rect::new(155.0, 60.0, 145.0, 40.0)));
        assert_eq!(p.rect("grid").unwrap().h, 110.0);
    }

    #[test]
    fn justify_and_items_apply_per_wrap_line() {
        let mut bar = node("bar", Some("p1"), K::Frame, [0.0, 0.0, 200.0, 100.0]);
        bar.layout = Some(Layout::Wrap);
        bar.justify = Some(Justify::Center);
        bar.items = Some(Items::Center);
        let mut tall = node("tall", Some("bar"), K::Rect, [0.0, 0.0, 80.0, 30.0]);
        tall.h_sizing = Some(Sizing::Fill);
        let s = scene_of(bar, vec![
            node("a", Some("bar"), K::Rect, [0.0, 0.0, 80.0, 20.0]),
            node("b", Some("bar"), K::Rect, [0.0, 0.0, 80.0, 40.0]),
            node("c", Some("bar"), K::Rect, [0.0, 0.0, 100.0, 10.0]),
            tall,
        ]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(p.rect("a"), Some(Rect::new(20.0, 10.0, 80.0, 20.0)));
        assert_eq!(p.rect("b"), Some(Rect::new(100.0, 0.0, 80.0, 40.0)));
        // The second line is as tall as its tallest, and a filling height takes all of it.
        assert_eq!(p.rect("c"), Some(Rect::new(10.0, 50.0, 100.0, 10.0)));
        assert_eq!(p.rect("tall"), Some(Rect::new(110.0, 40.0, 80.0, 30.0)));
    }

    /// B20: a drop index counted only the shown siblings, but the engine's `move` counts every
    /// sibling: hidden ones before the drop count, absolute ones are passed over.
    #[test]
    fn drop_index_in_row_column_and_wrap_with_absolute_and_hidden_siblings() {
        let mut col = node("col", Some("p1"), K::Frame, [0.0, 0.0, 100.0, 80.0]);
        col.layout = Some(Layout::Column);
        let mut hidden = node("h", Some("col"), K::Rect, [0.0, 0.0, 100.0, 20.0]);
        hidden.hidden = Some(true);
        let mut s = scene_of(col, vec![
            hidden,
            node("a", Some("col"), K::Rect, [0.0, 0.0, 100.0, 20.0]),
            node("b", Some("col"), K::Rect, [0.0, 0.0, 100.0, 20.0]),
            node("c", Some("col"), K::Rect, [0.0, 0.0, 100.0, 20.0]),
        ]);
        let p = place(&s, "p1", &Mono);
        let moving = ["a".to_string()];
        // Between b (centre 30) and c (centre 50): before c, which is third of [h, b, c].
        let at = drop_index(&s, &p, "col", &moving, (50.0, 40.0));
        assert_eq!(at, 2);
        s.apply(&NodeOp::Move { id: "a".into(), parent: None, index: Some(at), keep_position: None }).unwrap();
        assert_eq!(s.children("col"), ["h", "b", "a", "c"]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(drop_index(&s, &p, "col", &["c".into()], (50.0, 0.0)), 1, "before b, the first shown");
        assert_eq!(drop_index(&s, &p, "col", &["c".into()], (50.0, 79.0)), 3, "the end");
        // A row reads across, and an absolute child is in no one's way.
        let mut row = node("row", Some("p1"), K::Frame, [0.0, 0.0, 300.0, 20.0]);
        row.layout = Some(Layout::Row);
        let mut badge = node("badge", Some("row"), K::Rect, [0.0, 0.0, 300.0, 20.0]);
        badge.absolute = Some(true);
        let s = scene_of(row, vec![
            badge,
            node("x", Some("row"), K::Rect, [0.0, 0.0, 100.0, 20.0]),
            node("y", Some("row"), K::Rect, [0.0, 0.0, 100.0, 20.0]),
        ]);
        let p = place(&s, "p1", &Mono);
        assert_eq!(drop_index(&s, &p, "row", &[], (120.0, 10.0)), 2);
        assert_eq!(drop_index(&s, &p, "row", &[], (10.0, 10.0)), 1);
        // A wrap: a later line, or left of the centre on the same line.
        let (tags, kids) = chips(200.0, 5);
        let s = scene_of(tags, kids);
        let p = place(&s, "p1", &Mono);
        assert_eq!(drop_index(&s, &p, "tags", &[], (190.0, 10.0)), 3, "end of the first line");
        assert_eq!(drop_index(&s, &p, "tags", &[], (10.0, 35.0)), 3, "start of the second");
        assert_eq!(drop_index(&s, &p, "tags", &[], (110.0, 35.0)), 5);
        assert_eq!(drop_index(&s, &p, "p1", &[], (0.0, 0.0)), 1, "a page keeps no order: the end");
    }

    /// A 200 px carousel (a row scrolling across, 10 px padding and gaps) holding three cards
    /// 100 wide, the first holding a group, the second a scrolling list of its own.
    fn carousel() -> Scene {
        let mut strip = node("strip", Some("p1"), K::Frame, [0.0, 0.0, 200.0, 100.0]);
        strip.layout = Some(Layout::Row);
        strip.scroll = Some(Scroll::X);
        strip.padding = Some(vec![0.0, 10.0]);
        strip.gap = Some(10.0);
        let mut list = node("c1", Some("strip"), K::Frame, [0.0, 0.0, 100.0, 100.0]);
        list.scroll = Some(Scroll::Y);
        Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            strip,
            node("c0", Some("strip"), K::Frame, [0.0, 0.0, 100.0, 100.0]),
            node("g", Some("c0"), K::Group, [10.0, 10.0, 0.0, 0.0]),
            node("dot", Some("g"), K::Ellipse, [0.0, 0.0, 10.0, 10.0]),
            list,
            node("item", Some("c1"), K::Rect, [0.0, 80.0, 100.0, 60.0]),
            node("c2", Some("strip"), K::Frame, [0.0, 0.0, 100.0, 100.0]),
        ])
    }

    /// A still picture shows a scrolling frame's start; the canvas's offset moves its content
    /// (nested groups and scrolling frames too), held within what overflows.
    #[test]
    fn a_scrolled_frame_shifts_its_content_and_clamps_the_offset() {
        let s = carousel();
        let still = place(&s, "p1", &Mono);
        assert_eq!(still.scrolls.get("strip"), Some(&Scrolled { offset: (0.0, 0.0), content: Rect::new(0.0, 0.0, 340.0, 100.0) }));
        assert_eq!(still.scrolls.get("c1"), Some(&Scrolled { offset: (0.0, 0.0), content: Rect::new(120.0, 0.0, 100.0, 140.0) }));
        assert_eq!((still.rect("c0").unwrap().x, still.origin("strip"), still.point("strip")), (10.0, (0.0, 0.0), (0.0, 0.0)));
        assert_eq!(place_scrolled(&s, "p1", &Mono, &HashMap::<String, (f64, f64)>::new()).rects, still.rects);
        let offsets = HashMap::from([("strip".to_string(), (500.0, 30.0)), ("c1".to_string(), (0.0, 25.0))]);
        let p = place_scrolled(&s, "p1", &Mono, &offsets);
        // Across only, up to 340 - 200.
        assert_eq!(p.scrolls["strip"].offset, (140.0, 0.0));
        assert_eq!(p.rect("strip"), Some(Rect::new(0.0, 0.0, 200.0, 100.0)));
        assert_eq!(p.rect("c0"), Some(Rect::new(-130.0, 0.0, 100.0, 100.0)));
        assert_eq!((p.origin("strip"), p.point("strip")), ((-140.0, 0.0), (0.0, 0.0)));
        assert_eq!((p.origin("g"), p.rect("dot")), ((-120.0, 10.0), Some(Rect::new(-120.0, 10.0, 10.0, 10.0))));
        // The list inside scrolls down 25 of its 40 px of overflow, and moves with the strip.
        assert_eq!(p.scrolls["c1"], Scrolled { offset: (0.0, 25.0), content: Rect::new(-20.0, 0.0, 100.0, 140.0) });
        assert_eq!((p.rect("item"), p.origin("c1"), p.point("c1")), (Some(Rect::new(-20.0, 55.0, 100.0, 60.0)), (-20.0, -25.0), (-20.0, 0.0)));
        let wild = HashMap::from([("strip".to_string(), (f64::NAN, 0.0)), ("c2".to_string(), (50.0, 50.0))]);
        assert_eq!(place_scrolled(&s, "p1", &Mono, &wild).rects, still.rects, "nothing to scroll, or no number");
    }

    /// B110: 20 frames nested each 1,000,000 px in put the last past 2^24, where `f32` paint and
    /// `f64` hit testing drift apart; boxes stop at PLACED_LIMIT, which `f32` holds exactly, and
    /// a click there still finds what is drawn there.
    #[test]
    fn deep_offsets_stop_at_the_placed_limit() {
        let mut nodes = vec![node("p1", None, K::Page, [0.0; 4])];
        for i in 0..20 {
            let parent = if i == 0 { "p1".to_string() } else { format!("f{}", i - 1) };
            let mut f = node(&format!("f{i}"), Some(&parent), K::Frame, [1_000_000.0, 0.0, 100.0, 100.0]);
            f.clip = Some(false);
            nodes.push(f);
        }
        nodes.push(node("r", Some("f19"), K::Rect, [0.0, 0.0, 10.0, 10.0]));
        let s = Scene::new(nodes);
        let p = place(&s, "p1", &Mono);
        let r = p.rect("r").unwrap();
        assert_eq!(r, Rect::new(PLACED_LIMIT, 0.0, 10.0, 10.0));
        assert!(((r.x as f32) as f64 - r.x).abs() <= 0.5);
        let chain = crate::design::hit::chain(&s, &p, "p1", r.cx(), r.cy(), 0.0);
        assert_eq!(chain.last().map(String::as_str), Some("r"));
        // A row hugging 20 children a million px wide: it hugs no more than MAX_COORD, and
        // every child is placed within the limit.
        let mut row = node("row", Some("p1"), K::Frame, [0.0, 0.0, 0.0, 10.0]);
        row.layout = Some(Layout::Row);
        row.w_sizing = Some(Sizing::Hug);
        let kids = (0..20).map(|i| node(&format!("k{i}"), Some("row"), K::Rect, [0.0, 0.0, 1_000_000.0, 10.0])).collect();
        let p = place(&scene_of(row, kids), "p1", &Mono);
        assert_eq!(p.rect("row").unwrap().w, MAX_COORD);
        assert!((0..20).all(|i| p.rect(&format!("k{i}")).unwrap().x <= PLACED_LIMIT));
        assert_eq!(p.rect("k19").unwrap().x, PLACED_LIMIT);
    }

    /// A design stored before markup's nesting limit can be thousands of layers deep: layout
    /// places it down to [`WALK`] and no further, so nothing walking what is placed (a click, a
    /// flip, the painted bounds) runs out of stack either.
    #[test]
    fn a_chain_deeper_than_any_walk_is_placed_down_to_the_limit() {
        let mut nodes = vec![node("p1", None, K::Page, [0.0; 4])];
        for i in 0..5000 {
            let parent = if i == 0 { "p1".to_string() } else { format!("n{}", i - 1) };
            let mut n = node(&format!("n{i}"), Some(&parent), if i % 3 == 1 { K::Group } else { K::Frame }, [1.0, 1.0, 100.0, 100.0]);
            // Frames that do not clip: what they hold is in their painted bounds, every level.
            n.clip = Some(false);
            if i % 3 == 0 { n.layout = Some(Layout::Column); n.w_sizing = Some(Sizing::Hug); n.h_sizing = Some(Sizing::Hug); }
            nodes.push(n);
        }
        nodes.push(node("r", Some("n4999"), K::Rect, [0.0, 0.0, 10.0, 10.0]));
        let s = Scene::new(nodes);
        let p = place(&s, "p1", &Mono);
        assert!(p.rect("n0").is_some() && p.rect(&format!("n{}", WALK - 2)).is_some());
        assert!(p.rect(&format!("n{}", WALK + 1)).is_none() && p.rect("r").is_none());
        let n0 = p.rect("n0").unwrap();
        let chain = crate::design::hit::chain(&s, &p, "p1", n0.cx(), n0.cy(), 0.0);
        assert!(!chain.is_empty() && chain.len() <= WALK + 1, "{}", chain.len());
        assert!(crate::design::bounds::painted_bounds(&s, &p, &Mono, "n0").is_some());
        let _ = crate::design::flip::flip(&s, &p, &Mono, &["n0".to_string()], true);
        let _ = crate::design::edit::nudge(&s, &p, &["n1".to_string()], 5.0, 0.0);
    }

    /// Mono, keeping the widest wrap it is asked for.
    struct Widest(std::cell::Cell<f64>);
    impl Measure for Widest {
        fn measure(&self, n: &Node, wrap: Option<f64>) -> (f64, f64) {
            self.0.set(self.0.get().max(wrap.unwrap_or(0.0)));
            Mono.measure(n, wrap)
        }
    }

    /// B111: a frame hugging children several million px wide offered that width to a filling
    /// text, past the 2,097,151 px Pango's 32-bit units hold, and a column of tall texts hugged
    /// past MAX_COORD; both stop at MAX_COORD.
    #[test]
    fn hugs_and_wraps_stay_within_max_coord() {
        let mut outer = node("outer", Some("p1"), K::Frame, [0.0; 4]);
        outer.layout = Some(Layout::Column);
        outer.w_sizing = Some(Sizing::Hug);
        outer.h_sizing = Some(Sizing::Hug);
        outer.items = Some(Items::Stretch);
        let mut row = node("row", Some("outer"), K::Frame, [0.0, 0.0, 0.0, 10.0]);
        row.layout = Some(Layout::Row);
        row.w_sizing = Some(Sizing::Hug);
        let mut words = text("words", "outer", "abc");
        words.w_sizing = Some(Sizing::Fill);
        let mut nodes = vec![node("p1", None, K::Page, [0.0; 4]), outer, row, words];
        nodes.extend((0..3).map(|i| node(&format!("wide{i}"), Some("row"), K::Rect, [0.0, 0.0, 1_000_000.0, 10.0])));
        for i in 0..20 {
            let mut tall = text(&format!("tall{i}"), "outer", "Hi");
            tall.h_sizing = Some(Sizing::Fixed);
            tall.h = 1_000_000.0;
            nodes.push(tall);
        }
        let widest = Widest(Default::default());
        let p = place(&Scene::new(nodes), "p1", &widest);
        assert_eq!(widest.0.get(), MAX_COORD);
        assert_eq!(p.rect("outer").map(|r| (r.w, r.h)), Some((MAX_COORD, MAX_COORD)));
        assert_eq!(p.rect("words").unwrap().w, MAX_COORD);
    }

    /// TM-7: a hugging text a column stretches is laid out wrapped at the column's width, but
    /// wrap_width (what paint and the editor read) said it hugs, so it was drawn on one line.
    #[test]
    fn a_stretched_hugging_text_is_drawn_wrapped_where_it_was_measured() {
        let mut card = node("card", Some("p1"), K::Frame, [0.0, 0.0, 200.0, 0.0]);
        card.layout = Some(Layout::Column);
        card.h_sizing = Some(Sizing::Hug);
        card.items = Some(Items::Stretch);
        card.padding = Some(vec![10.0]);
        let mut bubble = text("bubble", "p1", "abcdefghijklmnopqrstuvwxy");
        bubble.max_w = Some(100.0);
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            card,
            text("caption", "card", "A hugging caption long enough to wrap"),
            text("free", "p1", "Hi"),
            bubble,
        ]);
        let p = place(&s, "p1", &Mono);
        let caption = s.node("caption").unwrap();
        let r = p.rect("caption").unwrap();
        assert_eq!(p.wrap_width(caption, &r), Some(180.0));
        assert_eq!(r.h, Mono.measure(caption, Some(180.0)).1);
        assert_eq!(wrap_width(caption, &r), None, "the free rule cannot know");
        // Elsewhere the free rule: a hugging text unwrapped, one held to max_w at its box.
        let free = s.node("free").unwrap();
        assert_eq!(p.wrap_width(free, &p.rect("free").unwrap()), None);
        let bubble = s.node("bubble").unwrap();
        assert_eq!(p.wrap_width(bubble, &p.rect("bubble").unwrap()), Some(100.0));
    }

    /// B22: layout places no hidden node, so flip had no box for one; natural_size is its own
    /// size wherever it is.
    #[test]
    fn natural_size_measures_what_layout_does_not_place() {
        let mut hid = text("hid", "p1", "Hello");
        hid.hidden = Some(true);
        let mut g = node("g", Some("p1"), K::Group, [100.0, 0.0, 0.0, 0.0]);
        g.hidden = Some(true);
        let s = Scene::new(vec![
            node("p1", None, K::Page, [0.0; 4]),
            hid,
            g,
            node("r1", Some("g"), K::Rect, [0.0, 0.0, 50.0, 30.0]),
            node("r2", Some("g"), K::Rect, [60.0, 10.0, 40.0, 40.0]),
        ]);
        let p = place(&s, "p1", &Mono);
        assert!(p.rect("hid").is_none() && p.rect("g").is_none() && p.rect("r1").is_none());
        assert_eq!(natural_size(&s, "hid", &Mono), (40.0, 20.0));
        assert_eq!(natural_size(&s, "g", &Mono), (100.0, 50.0));
        assert_eq!(natural_size(&s, "r2", &Mono), (40.0, 40.0));
        assert_eq!(natural_size(&s, "nope", &Mono), (0.0, 0.0));
    }

    /// Mono, counting what it is asked.
    pub(crate) struct Counted(pub(crate) std::cell::Cell<usize>);
    impl Measure for Counted {
        fn measure(&self, n: &Node, wrap: Option<f64>) -> (f64, f64) {
            self.0.set(self.0.get() + 1);
            Mono.measure(n, wrap)
        }
    }

    /// B45: each row of a chain measured its children twice, so a text 20 rows down was measured
    /// about 2^20 times; a pass now asks each size once.
    #[test]
    fn a_deep_chain_of_rows_measures_each_text_once() {
        let mut nodes = vec![node("p1", None, K::Page, [0.0; 4])];
        for i in 0..20 {
            let parent = if i == 0 { "p1".to_string() } else { format!("r{}", i - 1) };
            let mut row = node(&format!("r{i}"), Some(&parent), K::Frame, [0.0, 0.0, 1000.0, 50.0]);
            row.layout = Some(Layout::Row);
            row.w_sizing = Some(Sizing::Fixed);
            nodes.push(row);
        }
        nodes.push(text("leaf", "r19", "Hi"));
        let s = Scene::new(nodes);
        let counted = Counted(Default::default());
        let p = place(&s, "p1", &counted);
        assert!(counted.0.get() <= 2, "{} measures", counted.0.get());
        assert_eq!(p.rect("leaf"), Some(Rect::new(0.0, 0.0, 16.0, 20.0)));
        assert_eq!(p.rect("r19"), place(&s, "p1", &Mono).rect("r19"));
    }

    /// A page of `nodes` as JSON, placed by [`Mono`]; one that names no parent sits on the page.
    fn drawn(nodes: serde_json::Value) -> (Scene, Placed) {
        let mut all = vec![node("p1", None, K::Page, [0.0; 4])];
        all.extend(nodes.as_array().unwrap().iter().map(|n| {
            let mut n = n.clone();
            if n.get("parent").is_none() {
                n["parent"] = json!("p1");
            }
            let kind = if n.get("text").is_some() { "text" } else { "rect" };
            n.as_object_mut().unwrap().entry("kind").or_insert_with(|| json!(kind));
            Node::read(n).unwrap()
        }));
        let scene = Scene::new(all);
        let placed = place(&scene, "p1", &Mono);
        (scene, placed)
    }

    /// Where `ids` landed, as x, y, w and h, each to the hundredth.
    fn at<const N: usize>(p: &Placed, ids: [&str; N]) -> [[f64; 4]; N] {
        ids.map(|id| {
            let r = p.rect(id).unwrap_or_else(|| panic!("{id} is placed"));
            [r.x, r.y, r.w, r.h].map(|v| (v * 100.0).round() / 100.0)
        })
    }

    #[test]
    fn room_is_shared_round_the_children_or_evenly_between_them() {
        let row = |justify: &str, w: f64, count: usize| {
            let mut nodes = vec![json!({"id": "f", "kind": "frame", "layout": "row", "justify": justify, "w": w, "h": 40})];
            nodes.extend((0..count).map(|i| json!({"id": format!("k{i}"), "parent": "f", "w": 40, "h": 20})));
            let (_, p) = drawn(json!(nodes));
            (0..count).map(|i| p.rect(&format!("k{i}")).unwrap().x).collect::<Vec<_>>()
        };
        assert_eq!(row("space_around", 420.0, 3), [50.0, 190.0, 330.0]);
        assert_eq!(row("space_evenly", 420.0, 3), [75.0, 190.0, 305.0]);
        assert_eq!((row("space_around", 420.0, 1), row("space_evenly", 420.0, 1)), (vec![190.0], vec![190.0]), "one stands in the middle");
        // What does not fit runs over from the start.
        assert_eq!((row("space_around", 60.0, 2), row("space_evenly", 60.0, 2)), (vec![0.0, 40.0], vec![0.0, 40.0]));
        // In a column and on a wrap's lines too, their gap kept.
        let (_, p) = drawn(json!([
            {"id": "c", "kind": "frame", "layout": "column", "justify": "space_evenly", "gap": 10, "w": 40, "h": 140},
            {"id": "a", "parent": "c", "w": 40, "h": 20}, {"id": "b", "parent": "c", "w": 40, "h": 20},
            {"id": "w", "x": 100, "kind": "frame", "layout": "wrap", "justify": "space_around", "w": 100, "h": 100},
            {"id": "d", "parent": "w", "w": 30, "h": 20}, {"id": "e", "parent": "w", "w": 30, "h": 20}, {"id": "g", "parent": "w", "w": 50, "h": 20}
        ]));
        assert_eq!(at(&p, ["a", "b"]).map(|r| r[1]), [30.0, 90.0]);
        assert_eq!(at(&p, ["d", "e", "g"]), [[110.0, 0.0, 30.0, 20.0], [160.0, 0.0, 30.0, 20.0], [125.0, 20.0, 50.0, 20.0]]);
    }

    /// Words of three sizes on one line: each text's baseline, a card's by its first words, a
    /// shape by its bottom edge.
    #[test]
    fn a_row_stands_its_words_on_one_line() {
        let nodes = |layout: &str| json!([
            {"id": "f", "kind": "frame", "layout": layout, "items": "baseline", "w": 400, "h_sizing": "hug", "columns": [100, 100, 100, 100]},
            {"id": "big", "parent": "f", "text": "42", "font_size": 40},
            {"id": "small", "parent": "f", "text": "a month"},
            {"id": "dot", "parent": "f", "w": 10, "h": 30},
            {"id": "card", "parent": "f", "kind": "frame", "layout": "column", "padding": [8], "w_sizing": "hug", "h_sizing": "hug"},
            {"id": "icon", "parent": "card", "w": 10, "h": 6},
            {"id": "word", "parent": "card", "text": "in"}
        ]);
        for layout in ["row", "wrap", "grid"] {
            let (s, p) = drawn(nodes(layout));
            // 40 px words: 26 to the middle of the line and 14.2 on; 16 px ones: 16.08.
            assert_eq!(at(&p, ["big", "small", "dot", "word"]).map(|r| r[1]), [0.0, 24.12, 10.2, 24.12], "{layout}");
            assert_eq!(at(&p, ["card"])[0][1], 10.12, "{layout}");
            assert_eq!(at(&p, ["f"])[0][3], 52.12, "{layout}: as deep as what hangs lowest");
            let on = |id: &str| p.rect(id).unwrap().y + baseline(s.node(id).unwrap());
            assert!((on("big") - on("small")).abs() < 1e-9 && (on("big") - on("word")).abs() < 1e-9);
        }
        // Down a column there is no such line: they start at the edge.
        let (_, p) = drawn(nodes("column"));
        assert_eq!(at(&p, ["big", "small"]).map(|r| [r[0], r[1]]), [[0.0, 0.0], [0.0, 20.0]]);
        // The largest letters of the first line are what stands on it.
        let runs = Node::read(json!({"id": "t", "kind": "text", "text": "8 km\nmore", "font_size": 10, "runs": [{"start": 0, "end": 1, "font_size": 30}, {"start": 5, "end": 7, "font_size": 90}]})).unwrap();
        assert!((baseline(&runs) - (6.5 + 30.0 * BASELINE_EM)).abs() < 1e-9);
    }

    #[test]
    fn a_child_stands_across_its_frame_as_it_says() {
        let (s, p) = drawn(json!([
            {"id": "c", "kind": "frame", "layout": "column", "items": "center", "w": 200, "h": 200},
            {"id": "mid", "parent": "c", "w": 40, "h": 20},
            {"id": "end", "parent": "c", "w": 40, "h": 20, "align_self": "end"},
            {"id": "all", "parent": "c", "w": 40, "h": 20, "align_self": "stretch"},
            {"id": "words", "parent": "c", "text": "wide", "align_self": "stretch"},
            {"id": "r", "x": 300, "kind": "frame", "layout": "row", "items": "stretch", "w": 200, "h": 100},
            {"id": "tall", "parent": "r", "w": 40, "h": 20},
            {"id": "top", "parent": "r", "w": 40, "h": 20, "align_self": "start"}
        ]));
        assert_eq!(at(&p, ["mid", "end", "all", "words"]), [[80.0, 0.0, 40.0, 20.0], [160.0, 20.0, 40.0, 20.0], [0.0, 40.0, 200.0, 20.0], [0.0, 60.0, 200.0, 20.0]]);
        assert_eq!(p.wraps.get("words"), Some(&200.0));
        assert_eq!(at(&p, ["tall", "top"]), [[300.0, 0.0, 40.0, 100.0], [340.0, 0.0, 40.0, 20.0]]);
        assert_eq!(s.node("top").unwrap().stands(s.node("r").unwrap()), Items::Start);
    }

    #[test]
    fn a_grid_fills_its_columns_row_by_row() {
        let (_, p) = drawn(json!([
            {"id": "g", "kind": "frame", "layout": "grid", "columns": 3, "gap": 10, "row_gap": 20, "padding": [5], "w": 630, "h_sizing": "hug"},
            {"id": "a", "parent": "g", "w": 50, "h": 50},
            {"id": "b", "parent": "g", "w_sizing": "fill", "h_sizing": "fill", "h": 10, "col_span": 2},
            {"id": "c", "parent": "g", "w_sizing": "fill", "h": 80, "col_span": 2},
            {"id": "d", "parent": "g", "w": 30, "h": 30, "align_self": "end"},
            {"id": "e", "parent": "g", "w_sizing": "fill", "h": 10, "col_span": 9},
            {"id": "pin", "parent": "g", "w": 8, "h": 8, "absolute": true}
        ]));
        assert_eq!(at(&p, ["a", "b", "c", "d", "e"]), [
            [5.0, 5.0, 50.0, 50.0], [215.0, 5.0, 410.0, 50.0],
            [5.0, 75.0, 410.0, 80.0], [425.0, 125.0, 30.0, 30.0],
            [5.0, 175.0, 620.0, 10.0]]);
        assert_eq!((at(&p, ["g", "pin"])[0][3], at(&p, ["pin"])[0]), (190.0, [0.0, 0.0, 8.0, 8.0]));
        // Px as given, a hugging column as its widest, shares of the rest; a child that does not
        // fit in what is left of a row starts the next.
        let (_, p) = drawn(json!([
            {"id": "g", "kind": "frame", "layout": "grid", "columns": [100, "hug", "1fr", "3fr"], "w": 500, "h": 100, "items": "stretch"},
            {"id": "a", "parent": "g", "w": 5, "h": 10}, {"id": "b", "parent": "g", "text": "hello"}, {"id": "c", "parent": "g", "w": 5, "h": 30}, {"id": "d", "parent": "g", "text": "long words here"},
            {"id": "e", "parent": "g", "text": "hey", "col_span": 3}, {"id": "f", "parent": "g", "w": 5, "h": 10, "col_span": 2}
        ]));
        assert_eq!(at(&p, ["a", "b", "c", "d", "e", "f"]), [
            [0.0, 0.0, 100.0, 30.0], [100.0, 0.0, 40.0, 30.0], [140.0, 0.0, 90.0, 30.0], [230.0, 0.0, 270.0, 30.0],
            [0.0, 30.0, 230.0, 20.0], [0.0, 50.0, 140.0, 10.0]]);
        assert_eq!(p.wraps.get("d"), Some(&270.0));
    }

    #[test]
    fn a_grid_that_hugs_makes_its_shares_as_wide_as_the_neediest() {
        let (s, p) = drawn(json!([
            {"id": "g", "kind": "frame", "layout": "grid", "columns": [100, "1fr", "2fr"], "gap": 10, "w_sizing": "hug", "h_sizing": "hug"},
            {"id": "a", "parent": "g", "w": 20, "h": 10}, {"id": "b", "parent": "g", "text": "hello"}, {"id": "c", "parent": "g", "text": "hey"}
        ]));
        assert_eq!(at(&p, ["g", "b", "c"]), [[0.0, 0.0, 240.0, 20.0], [110.0, 0.0, 40.0, 20.0], [160.0, 0.0, 24.0, 20.0]]);
        // One across all widens them together; with no `columns` there are two.
        let (_, p) = drawn(json!([
            {"id": "g", "kind": "frame", "layout": "grid", "w_sizing": "hug", "h_sizing": "hug"},
            {"id": "a", "parent": "g", "w": 20, "h": 10}, {"id": "b", "parent": "g", "w": 30, "h": 10}, {"id": "c", "parent": "g", "w": 100, "h": 10, "col_span": 2}
        ]));
        assert_eq!(at(&p, ["g", "b"]), [[0.0, 0.0, 100.0, 20.0], [50.0, 0.0, 30.0, 10.0]]);
        // Empty, it is its padding; a drop goes where a wrap's would.
        let (_, p) = drawn(json!([{"id": "g", "kind": "frame", "layout": "grid", "padding": [4], "w_sizing": "hug", "h_sizing": "hug"}]));
        assert_eq!(at(&p, ["g"]), [[0.0, 0.0, 8.0, 8.0]]);
        let placed = place(&s, "p1", &Mono);
        assert_eq!([(5.0, 5.0), (120.0, 5.0), (170.0, 5.0), (5.0, 40.0)].map(|to| drop_index(&s, &placed, "g", &[], to)), [0, 1, 2, 3]);
    }

    /// `justify` stands columns that leave room as it does a row's children, and each child
    /// across a cell wider than it.
    #[test]
    fn a_grids_justify_places_columns_and_children() {
        let (_, p) = drawn(json!([
            {"id": "g", "kind": "frame", "layout": "grid", "columns": [40, 40], "justify": "space_between", "w": 200, "h": 50},
            {"id": "a", "parent": "g", "w": 40, "h": 10}, {"id": "b", "parent": "g", "w": 20, "h": 10},
            {"id": "h", "y": 100, "kind": "frame", "layout": "grid", "columns": 2, "justify": "center", "items": "center", "w": 200, "h": 50},
            {"id": "c", "parent": "h", "w": 40, "h": 10}, {"id": "d", "parent": "h", "w": 20, "h": 30}
        ]));
        assert_eq!(at(&p, ["a", "b", "c", "d"]), [[0.0, 0.0, 40.0, 10.0], [160.0, 0.0, 20.0, 10.0], [30.0, 110.0, 40.0, 10.0], [140.0, 100.0, 20.0, 30.0]]);
    }

    #[test]
    fn a_height_follows_the_width_its_layout_gives() {
        let (_, p) = drawn(json!([
            {"id": "c", "kind": "frame", "layout": "column", "w": 300, "h_sizing": "hug"},
            {"id": "wide", "parent": "c", "w_sizing": "fill", "aspect": 2},
            {"id": "low", "parent": "c", "w_sizing": "fill", "aspect": 2, "max_h": 60},
            {"id": "own", "parent": "c", "w_sizing": "fill", "aspect": 2, "h": 40},
            {"id": "row", "parent": "c", "kind": "frame", "layout": "row", "w_sizing": "fill", "h_sizing": "hug"},
            {"id": "a", "parent": "row", "w_sizing": "fill", "aspect": 1},
            {"id": "b", "parent": "row", "w_sizing": "fill", "aspect": 1},
            {"id": "free", "x": 400, "w": 90, "aspect": 1.5}
        ]));
        assert_eq!(at(&p, ["wide", "low", "own", "row", "a", "b"]).map(|r| r[3]), [150.0, 60.0, 40.0, 150.0, 150.0, 150.0]);
        assert_eq!((at(&p, ["c"])[0][3], at(&p, ["free"])[0][3]), (400.0, 60.0));
        // A grid's tiles, as wide as their columns.
        let (_, p) = drawn(json!([
            {"id": "g", "kind": "frame", "layout": "grid", "columns": 2, "gap": 10, "w": 210, "h_sizing": "hug"},
            {"id": "a", "parent": "g", "w_sizing": "fill", "aspect": 1}, {"id": "b", "parent": "g", "w_sizing": "fill", "aspect": 2}, {"id": "c", "parent": "g", "w_sizing": "fill", "aspect": 1}
        ]));
        assert_eq!(at(&p, ["a", "b", "c", "g"]), [[0.0, 0.0, 100.0, 100.0], [110.0, 0.0, 100.0, 50.0], [0.0, 110.0, 100.0, 100.0], [0.0, 0.0, 210.0, 210.0]]);
    }

    /// Any run of edits placed from the pass before it is where a whole pass puts it, node for
    /// node: adds, updates, moves between artboards and up to the page, deletes, a style changed.
    #[test]
    fn placing_again_what_changed_is_placing_it_all() {
        let mut dice = 0x9e37_79b9_7f4a_7c15u64;
        let mut roll = move |below: usize| {
            dice ^= dice << 13;
            dice ^= dice >> 7;
            dice ^= dice << 17;
            (dice % below as u64) as usize
        };
        let sides = ["fixed", "hug", "fill"];
        let (justify, items) = (["start", "center", "end", "space_between", "space_around", "space_evenly"], ["start", "center", "end", "stretch", "baseline"]);
        let columns = [json!(2), json!(3), json!([40, "1fr"]), json!(["hug", "2fr", "1fr"])];
        let mut scene = Scene::new(vec![Node::read(json!({"id": "p1", "kind": "page"})).unwrap(), Node::read(json!({"id": "p2", "kind": "page"})).unwrap()]);
        scene.apply(&NodeOp::Style { name: "words".into(), set: json!({"font_size": 12}).as_object().unwrap().clone() }).unwrap();
        let mut placed = place(&scene, "p1", &Mono);
        let (mut made, mut ran, mut kept) = (0, 0, 0);
        for round in 0..1500 {
            let before = scene.clone();
            for _ in 0..1 + roll(3) {
                let ids = scene.to_nodes();
                let holders: Vec<&Node> = ids.iter().filter(|n| n.kind.holds_children()).collect();
                let to = holders[roll(holders.len())].id.clone();
                let any = ids[roll(ids.len())].id.clone();
                made += 1;
                let op = match roll(if ids.len() > 120 { 12 } else { 9 }) {
                    0..=4 => {
                        let mut node = json!({"id": format!("n{made}"), "parent": to, "kind": (["frame", "frame", "rect", "text", "group", "sticky"][roll(6)]), "x": roll(400), "y": roll(400), "w": 20 + roll(300), "h": 20 + roll(300)});
                        match node["kind"].as_str().unwrap() {
                            "frame" => {
                                node["layout"] = json!((["none", "row", "column", "wrap", "grid"])[roll(5)]);
                                (node["justify"], node["items"], node["columns"]) = (json!(justify[roll(6)]), json!(items[roll(5)]), columns[roll(4)].clone());
                                (node["gap"], node["padding"]) = (json!(roll(20)), json!([roll(20)]));
                                (node["w_sizing"], node["h_sizing"]) = (json!(sides[roll(3)]), json!(sides[roll(3)]));
                            }
                            "text" => {
                                node["text"] = json!("words that may wrap in their column");
                                node["w_sizing"] = json!(sides[roll(3)]);
                                if roll(2) == 0 {
                                    node["style"] = json!("words");
                                }
                            }
                            "sticky" => node["text"] = json!("a note"),
                            "rect" if roll(2) == 0 => (node["h"], node["aspect"]) = (json!(0), json!(0.5 + roll(4) as f64)),
                            _ => {}
                        }
                        if roll(3) == 0 {
                            (node["align_self"], node["col_span"]) = (json!(items[roll(5)]), json!(1 + roll(3)));
                        }
                        let node = Node::read(node).unwrap();
                        NodeOp::Add { node, index: Some(roll(4) as u32) }
                    }
                    5 => NodeOp::Update { id: any, set: (if roll(3) == 0 { json!({"align_self": items[roll(5)], "col_span": 1 + roll(3)}) } else { json!({"x": roll(400), "w": 20 + roll(300), "hidden": roll(5) == 0}) }).as_object().unwrap().clone() },
                    6 | 7 => NodeOp::Move { id: any, parent: Some(to), index: Some(roll(4) as u32), keep_position: None },
                    8 => NodeOp::Style { name: "words".into(), set: json!({"font_size": 8 + roll(30)}).as_object().unwrap().clone() },
                    // Small ones: a page or a whole artboard gone leaves nothing to compare.
                    _ if scene.subtree(&any).len() < 12 => NodeOp::Delete { id: any },
                    _ => continue,
                };
                ran += usize::from(scene.apply(&op).is_ok());
            }
            let whole = place(&scene, "p1", &Mono);
            let again = place_again(&scene, "p1", &Mono, &before, &placed);
            kept += usize::from(whole.rects.len() > 1);
            assert_eq!(again.rects, whole.rects, "round {round}");
            assert_eq!(again.wraps, whole.wraps, "round {round}");
            assert_eq!((&again.origins, &again.content_origin, &again.scrolls), (&whole.origins, &whole.content_origin, &whole.scrolls), "round {round}");
            placed = again;
        }
        assert!(ran > 1000 && kept > 500, "the edits ran: {ran}, {kept}");
    }
}

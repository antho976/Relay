//! The controls every screen shares, drawn immediately, and the column layout that places them.
//! Each control takes a [`Ctx`] and a place, draws, and says whether it was tapped. Copied from
//! Relay Code's `kit.rs` and trimmed to what the shell uses (keys, a pill, the tab bar, layers);
//! text fields, sheets, menus and dialogs come back with the pages that need them. Relay Code's
//! rule holds: anything drawn over the page calls [`above`] with its layer and the area it covers,
//! so no tap falls through it.
//!
//! Positions are content units: `y` is moved by the canvas's `dy` (a scroller's offset), and hit
//! tests are moved the same way.

use crate::draw::{Canvas, Rgba, Text, WIDTH};
use crate::theme::{self as t, ty};
use crate::ui::Ui;

/// What a screen draws with: the canvas and the finger. Build one with [`crate::cx!`].
pub struct Ctx<'a> {
    pub c: &'a mut Canvas,
    pub ui: &'a mut Ui,
    /// The text field that has the keyboard.
    pub focus: &'a mut Focus,
    /// What is easing between frames ([`crate::motion`]).
    pub m: &'a mut crate::motion::Motion,
}

/// A [`Ctx`] over an [`crate::app::App`]'s canvas and finger, borrowing only those fields so the
/// screen can still reach the rest of the app.
#[macro_export]
macro_rules! cx {
    ($app:expr) => {{
        $crate::kit::Ctx {
            c: &mut $app.canvas,
            ui: &mut $app.ui,
            focus: &mut $app.focus,
            m: &mut $app.motion,
        }
    }};
}

impl Ctx<'_> {
    /// Was this content rectangle tapped this frame?
    pub fn tap(&mut self, x: f32, y: f32, w: f32, h: f32) -> bool {
        let dy = self.c.dy;
        self.ui.tapped(x, y + dy, w, h)
    }

    /// Name a control drawn at this content rectangle ([`Ui::marks`]).
    pub fn mark(&mut self, name: impl Into<String>, x: f32, y: f32, w: f32, h: f32) {
        let dy = self.c.dy;
        self.ui.marks.push((name.into(), [x, y + dy, w, h]));
    }

    pub fn pressed(&self, x: f32, y: f32, w: f32, h: f32) -> bool {
        self.ui.pressed(x, y + self.c.dy, w, h)
    }
}

// Text fields (Relay Code's, with the real keyboard)

/// The keyboard a field asks for: words, a number (the reps), or writing (several lines).
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum Kb {
    /// One line of words with no suggestions; the key at the corner moves on (a weight: "20x12").
    #[default]
    Text,
    /// Digits only; the key at the corner is Done.
    Number,
    /// Words over several lines (a note): Enter puts a new line.
    Prose,
    /// A search: one line, the corner key is Search.
    Search,
}

/// Which text field has the keyboard, and what it holds while it is edited. The page that owns
/// the field reads `text` each frame; the host sends what is typed ([`crate::app::App::type_text`]
/// on the desktop, the keyboard's whole state on Android).
#[derive(Default, Debug)]
pub struct Focus {
    pub id: Option<String>,
    pub text: String,
    pub kind: Kb,
    /// The selection in `text`, in characters, when the keyboard says (Android).
    pub sel: Option<(usize, usize)>,
    /// The soft keyboard shows; a tap on a focused field whose keyboard went away brings it back.
    pub keyboard_up: bool,
    /// Enter (the keyboard's corner key) was pressed: the page that owns the field takes it this
    /// frame, or typing ends.
    pub enter: bool,
    /// Show (`true`) or hide the keyboard after this frame.
    pub ask: Option<bool>,
    /// A tap this frame landed on a field (any other tap ends typing).
    pub hit: bool,
    /// Where the field with the keyboard was last drawn (content units), grown by its page to
    /// take in the key that goes with it (LOG SET under the weight and reps).
    pub rect: Option<[f32; 4]>,
    /// The field just took the keyboard, or the keyboard grew: scroll it into view.
    pub reveal: bool,
}

impl Focus {
    pub fn is(&self, id: &str) -> bool {
        self.id.as_deref() == Some(id)
    }

    /// Give `id` the keyboard, holding `text`, the caret after it (Kotlin's fields put it there).
    pub fn take(&mut self, id: &str, text: &str, kind: Kb) {
        self.id = Some(id.to_string());
        self.text = text.to_string();
        self.sel = None;
        self.kind = kind;
        self.ask = Some(true);
        self.hit = true;
        self.rect = None;
        self.reveal = true;
    }

    /// Take in `r` (content units) with the field to be kept above the keyboard.
    pub fn grow(&mut self, r: [f32; 4]) {
        if let Some(f) = &mut self.rect {
            let (x0, y0) = (f[0].min(r[0]), f[1].min(r[1]));
            let (x1, y1) = ((f[0] + f[2]).max(r[0] + r[2]), (f[1] + f[3]).max(r[1] + r[3]));
            *f = [x0, y0, x1 - x0, y1 - y0];
        }
    }

    /// Typing ends: the keyboard goes.
    pub fn blur(&mut self) {
        if self.id.take().is_some() {
            self.ask = Some(false);
        }
        self.enter = false;
        self.reveal = false;
        self.rect = None;
    }

    /// Enter was pressed in `id`: true once, and it is taken.
    pub fn entered(&mut self, id: &str) -> bool {
        if self.enter && self.is(id) {
            self.enter = false;
            return true;
        }
        false
    }

    /// The caret: the selection's end, else after the text.
    pub fn caret(&self) -> usize {
        let n = self.text.chars().count();
        self.sel.map_or(n, |s| s.1.min(n))
    }
}

/// A field's tap target: a tap gives it the keyboard holding `value`. True when tapped.
pub fn field(cx: &mut Ctx, id: &str, r: [f32; 4], value: &str, kind: Kb) -> bool {
    if cx.focus.is(id) {
        cx.focus.rect = Some(r);
    }
    if !cx.tap(r[0], r[1], r[2], r[3]) {
        return false;
    }
    if !cx.focus.is(id) {
        cx.focus.take(id, value, kind);
    } else {
        cx.focus.hit = true;
        if !cx.focus.keyboard_up {
            cx.focus.ask = Some(true);
        }
    }
    true
}

/// The caret after `before` (the text left of it) set at `x`, its line at `y`, `lh` tall.
pub fn caret(cx: &mut Ctx, before: &str, x: f32, y: f32, lh: f32, style: Text) {
    let w = if before.is_empty() {
        0.0
    } else {
        cx.c.measure(before, style)
    };
    let h = (style.size * 1.15).min(lh);
    cx.c.rect(x + w + 1.0, y + (lh - h) / 2.0, 2.0, h, 1.0, t::accent());
}

// Layout

/// A column of the page: each piece takes the room it needs below the last, with a stated gap
/// between them, so nothing on a page sits at a guessed y. `y` is the next piece's top.
#[derive(Clone, Copy, Debug)]
pub struct Col {
    pub x: f32,
    pub w: f32,
    pub y: f32,
}

impl Col {
    /// The page's column, between the side margins, from `top`.
    pub fn page(top: f32) -> Col {
        Col {
            x: t::PAD,
            w: WIDTH - 2.0 * t::PAD,
            y: top,
        }
    }

    pub fn gap(&mut self, g: f32) -> &mut Col {
        self.y += g;
        self
    }

    /// Take `h` units of height: returns the piece's top.
    pub fn take(&mut self, h: f32) -> f32 {
        let top = self.y;
        self.y += h;
        top
    }

    /// One line of words: returns its top.
    pub fn text(&mut self, c: &mut Canvas, s: &str, style: Text) -> f32 {
        let top = self.take(style.lh());
        c.text_fit(s, self.x, top, self.w, style);
        top
    }

    /// One line with words at the left and others at the right, sharing a centre line (a section
    /// heading and its count). The row is as tall as the taller line. Returns its top.
    pub fn pair(&mut self, c: &mut Canvas, left: &str, ls: Text, right: &str, rs: Text) -> f32 {
        let h = ls.lh().max(rs.lh());
        let top = self.take(h);
        let rw = c.measure(right, rs);
        c.text_fit(
            left,
            self.x,
            top + (h - ls.lh()) / 2.0,
            self.w - rw - 12.0,
            ls,
        );
        c.text(
            right,
            self.x + self.w,
            top + (h - rs.lh()) / 2.0,
            rs.right(),
        );
        top
    }

    /// A wrapped paragraph of at most `lines` lines: returns its top.
    pub fn para(&mut self, c: &mut Canvas, s: &str, style: Text, lines: usize) -> f32 {
        let top = self.y;
        self.y += c.para(s, self.x, top, self.w, style, lines);
        top
    }

    /// `n` columns side by side with `gutter` between them: each one's own [`Col`] from here. The
    /// caller lays each out, then [`Col::below`] moves past the tallest.
    pub fn split(&self, n: usize, gutter: f32) -> Vec<Col> {
        let w = (self.w - gutter * (n as f32 - 1.0)) / n as f32;
        (0..n)
            .map(|i| Col {
                x: self.x + i as f32 * (w + gutter),
                w,
                y: self.y,
            })
            .collect()
    }

    /// Move below the tallest of these columns.
    pub fn below(&mut self, cols: &[Col]) {
        self.y = cols.iter().map(|c| c.y).fold(self.y, f32::max);
    }
}

// Layers

/// Draw what follows on layer `l`, covering `r` (screen units): nothing on a lower layer takes a
/// tap there (ui.rs, "Layers").
pub fn above(cx: &mut Ctx, l: u8, r: [f32; 4]) {
    cx.ui.layer = l;
    cx.ui.occlude(r);
}

/// The app's switch, 40 by 24: on, an ink track with a dark knob at the right; off, the track
/// with a grey knob at the left. Not the accent: a setting that is on asks for nothing, and a page
/// of settings would be full of red.
pub const SWITCH_W: f32 = 40.0;
pub const SWITCH_H: f32 = 24.0;
pub fn switch(cx: &mut Ctx, x: f32, y: f32, on: bool) {
    let (w, h) = (SWITCH_W, SWITCH_H);
    // The knob slides and the track turns over a few frames. It is named by where it is on its
    // page, so one that scrolls keeps its motion and one that only just showed is at rest.
    let k = cx.m.follow(crate::motion::id("switch", (cx.m.scope, x as i32, y as i32)), if on { 1.0 } else { 0.0 }, 0.18).clamp(0.0, 1.0);
    cx.c.rect(x, y, w, h, h / 2.0, t::track().mix(t::INK, k));
    let kx = x + h / 2.0 + (w - h) * k;
    cx.c.circle(kx, y + h / 2.0, h / 2.0 - 3.0, t::CAP.mix(t::ground(), k));
}

/// Something opening or closing in place, between [`reveal`] and [`reveal_end`].
pub struct Reveal {
    mark: usize,
    group: Option<usize>,
    y: f32,
    e: f32,
}

/// What opens and closes in place (more swatches, a row's details, a list under its heading)
/// does it over about a quarter of a second: its foot slides down from `y` as what it holds
/// fades in, pushing what follows, and back up when it closes. Ask every frame, open or not;
/// `None` is closed (draw nothing). Otherwise draw what it holds from `y`, then hand the `y`
/// reached to [`reveal_end`], which answers where what follows goes. Something already open
/// when its page shows is simply there.
pub fn reveal(cx: &mut Ctx, name: &str, open: bool, y: f32) -> Option<Reveal> {
    let e = cx.m.follow(crate::motion::id("reveal", (cx.m.scope, name)), if open { 1.0 } else { 0.0 }, 0.26);
    if e <= 0.002 {
        return None;
    }
    let group = (e < 0.998).then(|| cx.c.group());
    Some(Reveal { mark: cx.c.mark(), group, y, e })
}

pub fn reveal_end(cx: &mut Ctx, r: Reveal, y_end: f32) -> f32 {
    let Some(group) = r.group else { return y_end };
    let h = (y_end - r.y).max(0.0) * r.e;
    cx.c.move_since(r.mark, 0.0, 0.0, 1.0, (0.0, 0.0), r.e);
    cx.c.clip_since(group, -1000.0, r.y, 3000.0, h);
    r.y + h
}

/// Take this frame's tap away from what is under a dialog or menu. Call before drawing the page.
pub fn hold(cx: &mut Ctx) -> Option<(f32, f32)> {
    cx.ui.cover();
    cx.ui.tap.take()
}

/// Give the held tap back for the dialog. Call after drawing the page.
pub fn release(cx: &mut Ctx, held: Option<(f32, f32)>) {
    cx.ui.tap = held;
}

// Keys

/// The primary key (design 52, the old app's heat): an accent body, its words semibold in dark ink
/// (4.7:1 on the red), padded 15 above
/// and below. Returns its height and whether it was tapped.
pub fn light(cx: &mut Ctx, x: f32, y: f32, w: f32, words: &str) -> (f32, bool) {
    let tt = ty::t_m().semi().color(t::on_accent()).center();
    let h = tt.lh() + 2.0 * KEY_PAD_Y;
    let pressed = cx.pressed(x, y, w, h);
    cx.c.rect(
        x,
        y,
        w,
        h,
        t::KEY_R,
        if pressed {
            t::accent().mix(t::ground(), 0.18)
        } else {
            t::accent()
        },
    );
    cx.c.text(words, x + w / 2.0, y + KEY_PAD_Y, tt);
    (h, cx.tap(x, y, w, h))
}

/// The outlined key: the light key's size with a hairline edge and ink words, for the page's one
/// key when it is not the day's main act ("Train anyway" on a rest day). Returns its height and
/// whether it was tapped.
pub fn outlined(cx: &mut Ctx, x: f32, y: f32, w: f32, words: &str) -> (f32, bool) {
    let tt = ty::t_m().semi().center();
    let h = tt.lh() + 2.0 * KEY_PAD_Y;
    if cx.pressed(x, y, w, h) {
        cx.c.rect(x, y, w, h, t::KEY_R, t::WASH);
    }
    cx.c.outline(x, y, w, h, t::KEY_R, t::HAIR, t::outline().mix(t::CAP, 0.35));
    cx.c.text(words, x + w / 2.0, y + KEY_PAD_Y, tt);
    (h, cx.tap(x, y, w, h))
}

/// A key's padding above and below its words.
pub const KEY_PAD_Y: f32 = 15.0;

/// A key with no body: its words centred ("Different day"), in `style`. The target reaches
/// 44 units tall round the words. Returns the words' height and whether it was tapped.
pub fn quiet(cx: &mut Ctx, x: f32, y: f32, w: f32, words: &str, style: Text) -> (f32, bool) {
    let tt = style.center();
    let tw = cx.c.measure(words, tt) + 24.0;
    let kx = x + (w - tw) / 2.0;
    let grow = ((44.0 - tt.lh()) / 2.0).max(0.0);
    if cx.pressed(kx, y - grow, tw, tt.lh() + 2.0 * grow) {
        cx.c.rect(kx, y - grow, tw, tt.lh() + 2.0 * grow, t::KEY_R, t::WASH);
    }
    cx.c.text(words, x + w / 2.0, y, tt);
    (tt.lh(), cx.tap(kx, y - grow, tw, tt.lh() + 2.0 * grow))
}

/// A small outlined key for a row's action ("Undo"), ending at `right`, its top at `y`, padded 7
/// and 13. Returns its size and whether it was tapped (a 44-unit target round it).
pub fn pill(cx: &mut Ctx, right: f32, y: f32, words: &str, style: Text) -> ((f32, f32), bool) {
    let w = cx.c.measure(words, style) + 26.0;
    let h = style.lh() + 14.0;
    let x = right - w;
    cx.c.outline(x, y, w, h, t::KEY_R, t::HAIR, t::CAP);
    if cx.pressed(x, y, w, h) {
        cx.c.rect(x, y, w, h, t::KEY_R, t::WASH);
    }
    cx.c.text(words, x + w / 2.0, y + 7.0, style.center());
    let grow = ((44.0 - h) / 2.0).max(0.0);
    ((w, h), cx.tap(x - 6.0, y - grow, w + 12.0, h + 2.0 * grow))
}

/// The wash under a row that goes somewhere while a finger is on it (History's rows, the feed's,
/// Train's Recent, Profile's lifts): the row's box grown 8 at each side, a touch anywhere across
/// the page's width counting.
pub fn row_wash(cx: &mut Ctx, x: f32, y: f32, w: f32, h: f32) {
    if cx.pressed(x - t::PAD, y, w + 2.0 * t::PAD, h) {
        cx.c.rect(x - 8.0, y + 2.0, w + 16.0, h - 4.0, t::TILE_R, t::WASH);
    }
}

// Data

/// The red tag (Relay design 52's "PR tag": PR, BEST, NEW), the one every page draws: Geist Mono
/// medium in capitals, dark ink on the accent, 3-unit corners, padded 5 and 2. Its top-left at
/// (x, y). Returns its width.
pub fn tag(c: &mut Canvas, x: f32, y: f32, words: &str) -> f32 {
    let (w, h) = tag_size(c, words);
    c.rect(x, y, w, h, 3.0, t::accent());
    c.text(&t::upper(words), x + 5.0, y + 2.0, tag_style());
    w
}

/// A tag's width and height before it is drawn.
pub fn tag_size(c: &mut Canvas, words: &str) -> (f32, f32) {
    (c.measure(&t::upper(words), tag_style()) + 10.0, tag_h())
}

/// A tag's width before it is drawn.
pub fn tag_w(c: &mut Canvas, words: &str) -> f32 {
    tag_size(c, words).0
}

/// Every tag's height.
pub fn tag_h() -> f32 {
    tag_style().lh() + 4.0
}

fn tag_style() -> Text {
    ty::lab_s().face(crate::draw::Weight::MonoMedium).track(0.8).color(t::on_accent())
}

/// A meter of `cells` equal cells with `gap` between them, each its own colour.
pub fn meter(c: &mut Canvas, x: f32, y: f32, w: f32, h: f32, gap: f32, cells: &[Rgba]) {
    let n = cells.len().max(1) as f32;
    let cw = (w - gap * (n - 1.0)) / n;
    for (i, col) in cells.iter().enumerate() {
        c.rect(x + i as f32 * (cw + gap), y, cw, h, h / 2.0, *col);
    }
}

// The tab bar

/// The tab bar's height, above the gesture bar.
pub const TABS_H: f32 = 76.0;

/// The tabs: (label, glyph).
pub const TABS: [(&str, &str); 4] = [
    ("Train", "dumbbell"),
    ("Cardio", "pulse"),
    ("Academy", "academy"),
    ("Profile", "person"),
];

/// Where the tab bar is (screen units): x, y, w, h, the gesture bar included.
pub fn tabs_area(c: &Canvas) -> [f32; 4] {
    let h = TABS_H + c.inset_bottom;
    [-1000.0, c.h - h, WIDTH + 2000.0, h]
}

/// The tab under a point on the bar (screen units), if any.
pub fn tab_at(c: &Canvas, x: f32, y: f32) -> Option<usize> {
    let [_, top, _, _] = tabs_area(c);
    if !(top..top + TABS_H).contains(&y) || !(0.0..WIDTH).contains(&x) {
        return None;
    }
    Some(((x / (WIDTH / TABS.len() as f32)) as usize).min(TABS.len() - 1))
}

/// The tabs along the bottom: a hairline over them, each a 22-unit glyph over a mono label, the
/// one on in the accent. Drawn over the page (call last). Returns the tab tapped, if another.
pub fn tabs(cx: &mut Ctx, on: usize) -> Option<usize> {
    let saved = cx.c.dy;
    cx.c.dy = 0.0;
    let area = tabs_area(cx.c);
    above(cx, crate::ui::layer::CHROME, area);
    let y = area[1];
    cx.c.rect(area[0], y, area[2], area[3], 0.0, t::ground());
    cx.c.rect(area[0], y, area[2], t::HAIR, 0.0, t::outline());
    let iw = WIDTH / TABS.len() as f32;
    let mut hit = None;
    for (i, (words, glyph)) in TABS.iter().enumerate() {
        let x = iw * i as f32;
        let ink = if i == on { t::accent() } else { t::CAP };
        cx.c.icon_stroked(
            glyph,
            x + iw / 2.0,
            y + TAB_PAD_TOP + 11.0,
            22.0,
            ink,
            if i == on {
                2.0
            } else {
                crate::draw::ICON_STROKE
            },
        );
        let mut lt = ty::lab_s().color(ink).center();
        if i == on {
            lt = lt.face(crate::draw::Weight::MonoMedium);
        }
        cx.c.text(
            &t::upper(words),
            x + iw / 2.0,
            y + TAB_PAD_TOP + 22.0 + TAB_GAP,
            lt,
        );
        if cx.tap(x, y, iw, TABS_H) {
            hit = Some(i);
        }
    }
    cx.c.dy = saved;
    hit.filter(|i| *i != on)
}

/// A count on tab `i`'s glyph (the Academy's new lessons), filled red with dark ink; nothing at
/// zero. Draw it after [`tabs`], over the bar: it takes no tap.
pub fn tab_badge(cx: &mut Ctx, i: usize, n: usize) {
    if n == 0 {
        return;
    }
    let saved = cx.c.dy;
    cx.c.dy = 0.0;
    let y = tabs_area(cx.c)[1];
    let iw = WIDTH / TABS.len() as f32;
    let (bx, by) = (iw * i as f32 + iw / 2.0 + 11.0, y + TAB_PAD_TOP + 1.0);
    let s = ty::lab_s().face(crate::draw::Weight::MonoMedium).color(t::on_accent()).center();
    let words = if n > 9 { "9+".to_string() } else { n.to_string() };
    let r = 8.0f32.max(cx.c.measure(&words, s) / 2.0 + 4.0);
    cx.c.circle(bx, by, r + 2.0, t::ground());
    cx.c.circle(bx, by, r, t::accent());
    cx.c.text(&words, bx, by - s.lh() / 2.0, s);
    cx.c.dy = saved;
}

/// Room over a tab's glyph, and between the glyph and its label.
const TAB_PAD_TOP: f32 = 11.0;
const TAB_GAP: f32 = 5.0;

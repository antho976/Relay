//! Appearance (Relay design 52, page "2 · Accents and icons", frame "ap"), opened from Settings:
//! a live preview of today's card in the look, open on the page, and one section, Colours: the
//! accent (the old app's twelve presets, five showing and the rest a "More" away, or a custom
//! colour from a hue strip or a hex), Monochrome, and AMOLED (true black in place of Pearl, the
//! default).
//!
//! What is picked is a [`Look`], kept in the store's settings under the Kotlin app's own keys
//! (`accent_color_hex`, `accent_enabled`, `amoled_mode`). None of them is in relay-gym's synced
//! list, so they stay on this phone. The look becomes the theme's [`Palette`]
//! ([`Look::palette`]), set in force the moment it changes.
//!
//! The launcher icon is not picked here: the app has one, the kettlebell (the owner, 2026-12-05:
//! "remove app icons except the kettlebell"). The Kotlin app's `app_icon` and `accent_from_icon`
//! are read by nothing; a store or a backup that holds them keeps its accent as picked.

use crate::draw::{Rgba, WIDTH};
use crate::kit::{self, Ctx};
use crate::open;
use crate::theme::{self as t, Palette, ty, upper};
use crate::today::Mark;

pub const KEY_ACCENT: &str = "accent_color_hex";
pub const KEY_ENABLED: &str = "accent_enabled";
pub const KEY_AMOLED: &str = "amoled_mode";
/// Every key a look is kept under.
pub const KEYS: [&str; 3] = [KEY_ACCENT, KEY_ENABLED, KEY_AMOLED];

/// The old app's accent presets (`AccentColorPicker.kt`), Red first: the default.
pub const PRESETS: [(u32, &str); 12] = [
    (0xE23D3D, "Red"),
    (0xD4761F, "Ember"),
    (0x8B5A35, "Copper"),
    (0x7A6435, "Gold"),
    (0x6B4535, "Rust"),
    (0x8B3556, "Rose"),
    (0x556B35, "Moss"),
    (0x4D6040, "Olive"),
    (0x3E5E3E, "Forest"),
    (0x356B6B, "Teal"),
    (0x3D4F73, "Navy"),
    (0x445A6B, "Steel"),
];
/// How many presets show before "More".
pub const SHOWN: usize = 5;

/// "#RRGGBB" (or "RRGGBB", any case) as a colour.
pub fn parse_hex(s: &str) -> Option<Rgba> {
    let h = s.trim().trim_start_matches('#');
    (h.len() == 6 && h.chars().all(|c| c.is_ascii_hexdigit())).then(|| u32::from_str_radix(h, 16).ok().map(Rgba::hex)).flatten()
}

/// "#RRGGBB".
pub fn hex_of(c: Rgba) -> String {
    format!("#{:02X}{:02X}{:02X}", c.0[0], c.0[1], c.0[2])
}

/// A colour on the hue strip: hue `h` (0 to 1) at the presets' strength.
pub fn hue_colour(h: f32) -> Rgba {
    let (s, v) = (0.72f32, 0.86f32);
    let h6 = (h.rem_euclid(1.0)) * 6.0;
    let c = v * s;
    let x = c * (1.0 - (h6 % 2.0 - 1.0).abs());
    let (r, g, b) = match h6 as u32 {
        0 => (c, x, 0.0),
        1 => (x, c, 0.0),
        2 => (0.0, c, x),
        3 => (0.0, x, c),
        4 => (x, 0.0, c),
        _ => (c, 0.0, x),
    };
    let m = v - c;
    let f = |u: f32| ((u + m) * 255.0).round() as u8;
    Rgba([f(r), f(g), f(b), 255])
}

/// A colour's hue (0 to 1); grey reads as 0.
pub fn hue_of(c: Rgba) -> f32 {
    let [r, g, b] = [c.0[0] as f32, c.0[1] as f32, c.0[2] as f32];
    let (mx, mn) = (r.max(g).max(b), r.min(g).min(b));
    let d = mx - mn;
    if d <= 0.0 {
        return 0.0;
    }
    let h = if mx == r { ((g - b) / d).rem_euclid(6.0) } else if mx == g { (b - r) / d + 2.0 } else { (r - g) / d + 4.0 };
    h / 6.0
}

/// What Appearance holds.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Look {
    /// The accent picked, "#RRGGBB" ("": Red, the default).
    pub hex: String,
    /// Monochrome: the accent off everywhere (Kotlin's `accent_enabled` = false).
    pub mono: bool,
    /// True black in place of Pearl, the default ground.
    pub amoled: bool,
}

impl Look {
    /// The look as the settings hold it.
    pub fn read(mut get: impl FnMut(&str) -> Option<String>) -> Look {
        Look {
            hex: get(KEY_ACCENT).filter(|h| parse_hex(h).is_some()).unwrap_or_default(),
            mono: get(KEY_ENABLED).is_some_and(|v| v == "false"),
            amoled: get(KEY_AMOLED).is_some_and(|v| v == "true"),
        }
    }

    /// The settings rows that keep it, in the Kotlin app's formats.
    pub fn rows(&self) -> [(&'static str, String); 3] {
        let b = |v: bool| if v { "true" } else { "false" }.to_string();
        [(KEY_ACCENT, self.hex.clone()), (KEY_ENABLED, b(!self.mono)), (KEY_AMOLED, b(self.amoled))]
    }

    /// The accent picked (Red when none was).
    pub fn picked(&self) -> Rgba {
        parse_hex(&self.hex).unwrap_or(t::RED)
    }

    /// The accent in force: the ink when monochrome, else the one picked.
    pub fn accent(&self) -> Rgba {
        if self.mono { t::INK } else { self.picked() }
    }

    pub fn palette(&self) -> Palette {
        Palette::new(self.accent(), self.amoled)
    }

    /// The accent's name: a preset's, or "Custom"; "Off" when monochrome.
    pub fn accent_words(&self) -> String {
        if self.mono {
            return "Off".into();
        }
        let p = self.picked();
        PRESETS.iter().find(|(h, _)| Rgba::hex(*h) == p).map_or("Custom".to_string(), |(_, n)| n.to_string())
    }
}

pub const HEX: &str = "appearance-hex";

#[derive(Default, Debug)]
pub struct Local {
    pub scroll: crate::ui::Scroll,
    /// The seven presets past the first five show.
    pub more: bool,
    /// The custom colour's strip and hex field show.
    pub custom: bool,
    /// The hex field's words when they are not a colour.
    pub error: Option<String>,
}

#[derive(Default, Debug)]
pub struct Out {
    pub back: bool,
    /// The look changed: put it in force.
    pub set: Option<Look>,
    /// A drag on the hue strip is under way: keep it off the store until the finger lifts.
    pub live: bool,
}

/// What the preview card shows of today (Train's own words).
pub struct Preview<'a> {
    pub date: &'a str,
    pub title: &'a str,
    pub key: &'a str,
    pub week: Option<&'a [(&'static str, Mark); 7]>,
}

const X: f32 = t::PAD;
const W: f32 = WIDTH - 2.0 * t::PAD;

/// The page. Returns its height.
pub fn page(cx: &mut Ctx, look: &Look, l: &mut Local, pv: &Preview, out: &mut Out) -> f32 {
    let mut y = cx.c.inset_top + 4.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, y + open::BAR_H / 2.0) {
        out.back = true;
    }
    // Settings' own header for a category (settings.rs): the title at 36.
    y += open::BAR_H + 26.0;
    let title = open::ty::title().size_to(36.0);
    cx.c.text("Appearance", X, y, title);
    y += title.lh() + 24.0;
    y = preview(cx, pv, y) + 34.0;
    y = colours(cx, look, l, y, out);
    y + 40.0
}

/// The live preview: today's card as Train draws it, in the look in force. Open on the page as
/// the rest is (the owner, 2026-12-05: a boxed preview over unboxed rows "looks weird"); the word
/// "Preview" in the accent is what says its key is drawn, not a control.
fn preview(cx: &mut Ctx, pv: &Preview, y0: f32) -> f32 {
    let (lab, h) = (ty::lab_s(), ty::h_m().size_to(24.0));
    let key_h = ty::t_m().lh() + 20.0;
    let letter = ty::lab_m();
    let week_h = letter.lh() + crate::train::gap::LETTER_MARK + crate::train::MARK_BOX;
    let h_all = lab.lh() + 8.0 + h.lh() + 12.0 + week_h + 16.0 + key_h;
    let (x, w) = (X, W);
    let mut y = y0;
    cx.c.text(&upper(if pv.date.is_empty() { "Today" } else { pv.date }), x, y, lab);
    cx.c.text(&upper("Preview"), x + w, y, lab.color(t::accent()).right());
    y += lab.lh() + 8.0;
    cx.c.text_fit(pv.title, x, y, w, h);
    y += h.lh() + 12.0;
    // The week as Train draws it (its letters and marks, a moon on a rest day); before there is a
    // week, a sample one.
    const SAMPLE: [(&str, Mark); 7] = [
        ("M", Mark::Trained),
        ("T", Mark::Today),
        ("W", Mark::Rest),
        ("T", Mark::Planned),
        ("F", Mark::Cardio),
        ("S", Mark::Planned),
        ("S", Mark::Rest),
    ];
    let week = pv.week.unwrap_or(&SAMPLE);
    let my = y + letter.lh() + crate::train::gap::LETTER_MARK;
    let step = (w - crate::train::DAY_W) / 6.0;
    for (i, (l, mark)) in week.iter().enumerate() {
        let mx = x + crate::train::DAY_W / 2.0 + i as f32 * step;
        let today = matches!(mark, Mark::Today | Mark::RestToday | Mark::CardioToday);
        cx.c.text(l, mx, y, letter.color(if today { t::INK } else { t::CAP }).center());
        crate::train::day_mark(cx.c, mx, my + crate::train::MARK_BOX / 2.0, *mark);
    }
    y += week_h + 16.0;
    // The one filled key, as Train's: drawn, not a control here.
    cx.c.rect(x, y, w, key_h, t::KEY_R, t::accent());
    let ks = ty::t_m().semi().color(t::on_accent()).center();
    cx.c.text(pv.key, x + w / 2.0, y + 10.0, ks);
    y0 + h_all
}

fn heading(cx: &mut Ctx, y: f32, left: &str, right: &str) -> f32 {
    let (ls, rs) = (ty::lab_l().color(t::INK), ty::lab_m());
    cx.c.text(&upper(left), X, y, ls);
    cx.c.text(&upper(right), X + W, y + (ls.lh() - rs.lh()) / 2.0, rs.right());
    y + ls.lh() + 10.0
}

/// A row in Settings' own shape: a drawn icon, the title over its mono line, the app's switch at
/// the right, the whole row the tap.
fn switch_row(cx: &mut Ctx, y: f32, icon: &'static str, title: &str, line: &str, on: bool, mark: &str) -> (f32, bool) {
    let (ts, ls) = (ty::t_m().size_to(16.0), ty::lab_s());
    let h = ROW_PAD + ts.lh() + 4.0 + ls.lh() + ROW_PAD;
    let (rx, rw) = (X - 12.0, W + 24.0);
    if cx.pressed(rx, y, rw, h) {
        cx.c.rect(rx, y, rw, h, t::KEY_R, t::WASH);
    }
    cx.c.icon(icon, X + 11.0, y + h / 2.0, 20.0, t::MUTED);
    cx.c.text(title, X + 40.0, y + ROW_PAD, ts);
    cx.c.text_fit(&upper(line), X + 40.0, y + ROW_PAD + ts.lh() + 4.0, W - 40.0 - kit::SWITCH_W - 12.0, ls);
    kit::switch(cx, X + W - kit::SWITCH_W, y + (h - kit::SWITCH_H) / 2.0, on);
    cx.mark(mark, rx, y, rw, h);
    (h, cx.tap(rx, y, rw, h))
}

/// The room over and under a row's two lines (Settings' rows).
const ROW_PAD: f32 = 12.0;

/// The page's one section: the accent's swatches, More, the custom colour, then the two switches
/// (Monochrome, AMOLED). The theme was a section of its own with a two-way key until 2026-12-05;
/// with two grounds and Pearl the default, it is a switch here.
fn colours(cx: &mut Ctx, look: &Look, l: &mut Local, y0: f32, out: &mut Out) -> f32 {
    let mut y = heading(cx, y0, "Colours", &look.accent_words()) + 4.0;
    // The swatches, open on the page (no card since 2026-12-05: one style with Settings' rows):
    // the first row, and the rest sliding open under it behind "More".
    let ls = ty::lab_s();
    let (ring, dot) = (38.0, 14.0);
    let cell_h = ring + 6.0 + ls.lh();
    let picked = (!look.mono).then(|| look.picked());
    let col_w = W / SHOWN as f32;
    let mut swatch = |cx: &mut Ctx, i: usize, y: f32| {
        let (hex, name) = PRESETS[i];
        let cxm = X + col_w * ((i % SHOWN) as f32 + 0.5);
        let col = Rgba::hex(hex);
        let on = picked == Some(col);
        if on {
            cx.c.outline(cxm - ring / 2.0, y, ring, ring, ring / 2.0, 1.5, col);
        }
        cx.c.circle(cxm, y + ring / 2.0, dot, col);
        cx.c.text(&upper(name), cxm, y + ring + 6.0, ls.color(if on { t::INK } else { t::CAP }).center());
        let hit = [cxm - col_w / 2.0, y - 4.0, col_w, cell_h + 8.0];
        cx.mark(format!("accent:{}", name.to_lowercase()), hit[0], hit[1], hit[2], hit[3]);
        if cx.tap(hit[0], hit[1], hit[2], hit[3]) {
            out.set = Some(Look { hex: hex_of(col), mono: false, ..look.clone() });
        }
    };
    for i in 0..SHOWN {
        swatch(cx, i, y);
    }
    y += cell_h;
    if let Some(r) = kit::reveal(cx, "accent-more", l.more, y) {
        let mut ry = y;
        for i in SHOWN..PRESETS.len() {
            if i % SHOWN == 0 {
                ry += 12.0;
            }
            swatch(cx, i, ry);
            if i % SHOWN == SHOWN - 1 || i == PRESETS.len() - 1 {
                ry += cell_h;
            }
        }
        y = kit::reveal_end(cx, r, ry);
    }
    y += 14.0;
    let words = upper(&if l.more { "Fewer".to_string() } else { format!("More · {}", PRESETS.len() - SHOWN) });
    let ms = ls.color(t::MUTED);
    let mw = cx.c.measure(&words, ms) + 18.0;
    cx.c.text(&words, X + W / 2.0 - 9.0, y, ms.center());
    cx.c.icon(if l.more { "chevron-up" } else { "chevron-down" }, X + W / 2.0 + mw / 2.0 - 5.0, y + ls.lh() / 2.0, 12.0, t::MUTED);
    cx.mark("accent-more", X + W / 2.0 - mw / 2.0 - 20.0, y - 14.0, mw + 40.0, ls.lh() + 28.0);
    if cx.tap(X + W / 2.0 - mw / 2.0 - 20.0, y - 14.0, mw + 40.0, ls.lh() + 28.0) {
        l.more = !l.more;
    }
    y += ls.lh() + 14.0;
    // Custom colour: a ring of hues where a row's icon goes, its words, and the strip and hex
    // under it when open.
    let ts = ty::t_m().size_to(16.0);
    let cust_h = ROW_PAD + ts.lh() + 4.0 + ls.lh() + ROW_PAD;
    let (rx, rw) = (X - 12.0, W + 24.0);
    if cx.pressed(rx, y, rw, cust_h) {
        cx.c.rect(rx, y, rw, cust_h, t::KEY_R, t::WASH);
    }
    let ry = y + cust_h / 2.0;
    for k in 0..12 {
        let a = k as f32 / 12.0;
        cx.c.arc(X + 11.0, ry, 8.0, 6.0, a, a + 1.0 / 12.0 + 0.01, hue_colour(a), true);
    }
    cx.c.text("Custom colour", X + 40.0, y + ROW_PAD, ts);
    cx.c.text(&upper("Any shade on a strip, or a hex"), X + 40.0, y + ROW_PAD + ts.lh() + 4.0, ls);
    cx.c.icon(if l.custom { "chevron-down" } else { "chevron-right" }, X + W - 8.0, ry, 18.0, t::CAP);
    cx.mark("accent-custom", rx, y, rw, cust_h);
    if cx.tap(rx, y, rw, cust_h) {
        l.custom = !l.custom;
        if !l.custom {
            cx.focus.blur();
        }
    }
    y += cust_h;
    if let Some(r) = kit::reveal(cx, "accent-custom", l.custom, y) {
        let end = custom_editor(cx, look, l, y + 6.0, out);
        y = kit::reveal_end(cx, r, end);
    }
    let (h, mono_tap) = switch_row(cx, y, "contrast", "Monochrome", "Turns the accent off everywhere", look.mono, "monochrome");
    y += h;
    if mono_tap {
        out.set = Some(Look { mono: !look.mono, ..look.clone() });
    }
    let (h, black_tap) = switch_row(cx, y, "moon", "AMOLED", "True black instead of Pearl", look.amoled, "amoled");
    if black_tap {
        out.set = Some(Look { amoled: !look.amoled, ..look.clone() });
    }
    y + h
}

/// The hue strip (drag or tap) and the hex field with its swatch.
fn custom_editor(cx: &mut Ctx, look: &Look, l: &mut Local, y0: f32, out: &mut Out) -> f32 {
    let (x, w) = (X, W);
    let mut y = y0;
    let n = 48;
    for k in 0..n {
        let a = k as f32 / n as f32;
        let r = if k == 0 || k == n - 1 { 6.0 } else { 0.0 };
        cx.c.rect(x + w * a, y, w / n as f32 + 0.5, 28.0, r, hue_colour(a + 0.5 / n as f32));
    }
    let cur = look.picked();
    let at = x + w * hue_of(cur);
    cx.c.outline(at - 7.0, y - 3.0, 14.0, 34.0, 4.0, 2.0, t::INK);
    let band = [x - 12.0, y - 10.0, w + 24.0, 48.0];
    cx.mark("hue", band[0], band[1], band[2], band[3]);
    let pick = |px: f32| hue_colour(((px - x) / w).clamp(0.0, 0.999));
    let dy = cx.c.dy;
    if cx.ui.swiping_in(band[0], band[1] + dy, band[2], band[3])
        && let Some((px, _)) = cx.ui.finger()
    {
        out.set = Some(Look { hex: hex_of(pick(px)), mono: false, ..look.clone() });
        out.live = true;
    } else if let Some((px, _)) = cx.ui.tap_here()
        && cx.tap(band[0], band[1], band[2], band[3])
    {
        out.set = Some(Look { hex: hex_of(pick(px)), mono: false, ..look.clone() });
    }
    y += 28.0 + 16.0;
    // The hex: a field with the colour it reads as beside it.
    let fh = 50.0;
    let on = cx.focus.is(HEX);
    cx.c.rect(x, y, w, fh, t::TILE_R, t::tile());
    if on {
        cx.c.outline(x, y, w, fh, t::TILE_R, t::HAIR, t::accent());
    }
    let shown = if on { cx.focus.text.clone() } else { hex_of(cur) };
    let fs = ty::lab_l().color(t::INK);
    let swatch = parse_hex(&shown).unwrap_or(cur);
    cx.c.circle(x + 25.0, y + fh / 2.0, 11.0, swatch);
    cx.c.text(&upper("Hex"), x + 46.0, y + (fh - ty::lab_m().lh()) / 2.0, ty::lab_m());
    let tw = cx.c.measure(&shown, fs);
    let tx = x + w - 16.0 - tw;
    cx.c.text(&shown, tx, y + (fh - fs.lh()) / 2.0, fs);
    if on {
        kit::caret(cx, &shown, tx, y + (fh - fs.lh()) / 2.0, fs.lh(), fs);
    }
    cx.mark(HEX, x, y, w, fh);
    kit::field(cx, HEX, [x, y, w, fh], &hex_of(cur), kit::Kb::Text);
    if cx.focus.is(HEX) {
        // Each colour typed is tried at once; Enter closes the keyboard, or says what a hex is.
        let typed = cx.focus.text.clone();
        let enter = cx.focus.entered(HEX);
        match parse_hex(&typed) {
            Some(c) => {
                l.error = None;
                if c != cur || look.mono {
                    out.set = Some(Look { hex: hex_of(c), mono: false, ..look.clone() });
                }
                if enter {
                    cx.focus.blur();
                }
            }
            None if enter => l.error = Some("A colour is six hex digits, as #D4761F.".into()),
            None => {}
        }
    }
    y += fh;
    if let Some(e) = &l.error {
        y += 8.0;
        cx.c.text(e, x, y, ty::b_s().color(t::MUTED));
        y += 18.0;
    }
    y + 16.0
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_look_reads_and_writes_the_kotlin_keys() {
        // A store from before 2026-12-05, or a Kotlin backup, may hold an icon and "accent from
        // icon": nothing reads them, and the accent is the one picked.
        let rows = std::collections::HashMap::from([
            (KEY_ACCENT, "#d4761f"),
            (KEY_ENABLED, "true"),
            (KEY_AMOLED, "true"),
            ("app_icon", "NebulaTeal"),
            ("accent_from_icon", "true"),
        ]);
        let l = Look::read(|k| rows.get(k).map(|v| v.to_string()));
        assert_eq!(l, Look { hex: "#d4761f".into(), mono: false, amoled: true });
        assert_eq!(l.accent(), Rgba::hex(0xD4761F));
        assert_eq!(l.accent_words(), "Ember");
        let back = Look::read(|k| l.rows().iter().find(|r| r.0 == k).map(|r| r.1.clone()).filter(|v| !v.is_empty()));
        assert_eq!(back, l, "what is written reads back");
        assert_eq!(l.rows().map(|r| r.0), KEYS, "every key is written");
        // Nothing kept: Red on Pearl; junk reads as nothing.
        let none = Look::read(|_| None);
        assert_eq!((none.accent(), none.amoled, none.mono), (t::RED, false, false));
        let junk = Look::read(|k| Some(if k == KEY_ACCENT { "red".into() } else { "Nope".into() }));
        assert_eq!((junk.picked(), junk.amoled, junk.mono), (t::RED, false, false));
    }

    #[test]
    fn monochrome_turns_the_accent_off_and_keeps_the_pick() {
        let mut l = Look { hex: "#8B5A35".into(), ..Default::default() };
        assert_eq!((l.accent(), l.accent_words().as_str()), (Rgba::hex(0x8B5A35), "Copper"));
        l.mono = true;
        assert_eq!((l.accent(), l.accent_words().as_str()), (t::INK, "Off"));
        assert_eq!(l.picked(), Rgba::hex(0x8B5A35), "the pick is kept for when it comes back");
        assert_eq!(Look { hex: "#123456".into(), ..Default::default() }.accent_words(), "Custom");
    }

    #[test]
    fn hexes_parse_and_hues_round_trip() {
        assert_eq!(parse_hex("#E23D3D"), Some(t::RED));
        assert_eq!(parse_hex("e23d3d"), Some(t::RED));
        assert_eq!(parse_hex("#E23D3"), None);
        assert_eq!(hex_of(Rgba::hex(0x0A0806)), "#0A0806");
        for h in [0.0, 0.2, 0.5, 0.8] {
            assert!((hue_of(hue_colour(h)) - h).abs() < 0.02, "{h}");
        }
    }
}

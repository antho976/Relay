//! Appearance (Relay design 52, page "2 · Accents and icons", frame "ap"), opened from Settings:
//! a live preview of today's card in the accent, the accent (the old app's twelve presets, five
//! showing and the rest a "More" away, or a custom colour from a hue strip or a hex), Match accent
//! to icon, Monochrome, the theme (Pearl or AMOLED) and the launcher icon's skins.
//!
//! What is picked is a [`Look`], kept in the store's settings under the Kotlin app's own keys
//! (`accent_color_hex`, `accent_enabled`, `amoled_mode`, `app_icon`, `accent_from_icon`). None of
//! them is in relay-gym's synced list, so they stay on this phone. The look becomes the theme's
//! [`Palette`] ([`Look::palette`]), set in force the moment it changes. The icon is the shell's: it
//! enables one launcher alias when the app goes to the background (`AvexActivity.setIcon`).

use std::sync::{Arc, Mutex};

use crate::draw::{Rgba, WIDTH};
use crate::kit::{self, Ctx};
use crate::open;
use crate::theme::{self as t, Palette, ty, upper};
use crate::today::Mark;

pub const KEY_ACCENT: &str = "accent_color_hex";
pub const KEY_ENABLED: &str = "accent_enabled";
pub const KEY_AMOLED: &str = "amoled_mode";
pub const KEY_ICON: &str = "app_icon";
pub const KEY_FROM_ICON: &str = "accent_from_icon";
/// Every key a look is kept under.
pub const KEYS: [&str; 5] = [KEY_ACCENT, KEY_ENABLED, KEY_AMOLED, KEY_ICON, KEY_FROM_ICON];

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

/// A launcher icon: the alias it enables (`.icon.<key>` in the manifest), its family and name, the
/// icon's own colour (Kotlin `AppIcon.launchPalette`'s body and glow; none for the house icons) and
/// the picker's picture.
pub struct Skin {
    pub key: &'static str,
    pub family: &'static str,
    pub label: &'static str,
    pub colour: Option<(u32, u32)>,
    png: &'static [u8],
}

macro_rules! skin {
    ($key:literal, $family:literal, $label:literal, $colour:expr, $file:literal) => {
        Skin { key: $key, family: $family, label: $label, colour: $colour, png: include_bytes!(concat!("../assets/icons/", $file, ".png")) }
    };
}

/// Avex RS's own icon first (the shipped one, alias `Rs`), then the Kotlin app's 23 under its own
/// names (`AppIcon.kt`, whose `Default` is Pearl; its art from `forge-android/tools/app-icons`).
pub const SKINS: [Skin; 24] = [
    skin!("Rs", "Avex", "Avex RS", None, "rs"),
    skin!("Default", "Avex", "Pearl", None, "default"),
    skin!("AvexSignal", "Avex", "Signal", None, "avex_signal"),
    skin!("SolidRed", "Solid", "Red", Some((0xD93636, 0xFF8A8A)), "solid_red"),
    skin!("SolidEmber", "Solid", "Ember", Some((0xD4761F, 0xF5B266)), "solid_ember"),
    skin!("SolidGold", "Solid", "Gold", Some((0x8C7340, 0xE6CD8F)), "solid_gold"),
    skin!("SolidOlive", "Solid", "Olive", Some((0x4D6040, 0xA9BE95)), "solid_olive"),
    skin!("SolidNavy", "Solid", "Navy", Some((0x3D4F73, 0x6B84AD)), "solid_navy"),
    skin!("SolidPaper", "Solid", "Paper", Some((0xFAF9F6, 0xFFFFFF)), "solid_paper"),
    skin!("MetalGold", "Metal", "Gold", Some((0xD4AF57, 0xFFF7DC)), "metal_gold"),
    skin!("MetalChrome", "Metal", "Chrome", Some((0x8E9AAC, 0xFFFFFF)), "metal_chrome"),
    skin!("MetalCopper", "Metal", "Copper", Some((0xC8845A, 0xFFE4B1)), "metal_copper"),
    skin!("StealthCrimson", "Stealth", "Crimson", Some((0xE0405E, 0xFF8BA3)), "stealth_crimson"),
    skin!("StealthCyan", "Stealth", "Cyan", Some((0x38C4DC, 0x90FFFF)), "stealth_cyan"),
    skin!("MoltenEmber", "Molten", "Ember", Some((0xE07820, 0xFFD98C)), "molten_ember"),
    skin!("MoltenPlasma", "Molten", "Plasma", Some((0xA855E8, 0xEFCBFF)), "molten_plasma"),
    skin!("NebulaViolet", "Nebula", "Violet", Some((0x7938B8, 0xF2E6FF)), "nebula_violet"),
    skin!("NebulaTeal", "Nebula", "Teal", Some((0x209C99, 0xE2FFFB)), "nebula_teal"),
    skin!("AuroraNorthern", "Aurora", "Northern", Some((0x2FA57E, 0x8FE0AC)), "aurora_northern"),
    skin!("AuroraDusk", "Aurora", "Dusk", Some((0xC0619B, 0xE2743C)), "aurora_dusk"),
    skin!("GemEmerald", "Gem", "Emerald", Some((0x35B57A, 0xB9F0D4)), "gem_emerald"),
    skin!("GemHolo", "Gem", "Holo", Some((0xA060F0, 0xFFA8D8)), "gem_holo"),
    skin!("GymChalk", "Gym", "Chalk", Some((0xD8D4CB, 0xFFFFFF)), "gym_chalk"),
    skin!("GymIron", "Gym", "Iron", Some((0x8A8C91, 0xEDEAE3)), "gym_iron"),
];

/// The picker's rows: a heading and the families on it (two small families share a row).
const ROWS: [(&str, &[&str]); 6] = [
    ("Avex", &["Avex"]),
    ("Solid", &["Solid"]),
    ("Metal", &["Metal"]),
    ("Stealth and molten", &["Stealth", "Molten"]),
    ("Nebula and aurora", &["Nebula", "Aurora"]),
    ("Gem and gym", &["Gem", "Gym"]),
];

/// The skin kept under `key`; Avex RS's own for none or an unknown one.
pub fn skin(key: &str) -> &'static Skin {
    SKINS.iter().find(|s| s.key == key).unwrap_or(&SKINS[0])
}

/// An icon's colour as an accent (Kotlin `iconAccent`): its body, lifted toward its own glow in
/// tenths only as far as it takes to read at 3:1 on the page.
pub fn icon_accent(body: u32, glow: u32) -> Rgba {
    let (b, g) = (Rgba::hex(body), Rgba::hex(glow));
    let ground = Palette::default().ground;
    (0..=10).map(|k| b.mix(g, k as f32 / 10.0)).find(|c| t::contrast(*c, ground) >= 3.0).unwrap_or(g)
}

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
    pub amoled: bool,
    /// The launcher alias ("": Avex RS's own).
    pub icon: String,
    /// The accent follows the icon's colour (the picked one is kept for when it is turned off).
    pub from_icon: bool,
}

impl Look {
    /// The look as the settings hold it.
    pub fn read(mut get: impl FnMut(&str) -> Option<String>) -> Look {
        let mut on = |k: &str| get(k).is_some_and(|v| v == "true");
        let (amoled, from_icon) = (on(KEY_AMOLED), on(KEY_FROM_ICON));
        Look {
            hex: get(KEY_ACCENT).filter(|h| parse_hex(h).is_some()).unwrap_or_default(),
            mono: get(KEY_ENABLED).is_some_and(|v| v == "false"),
            amoled,
            icon: get(KEY_ICON).filter(|k| SKINS.iter().any(|s| s.key == k)).unwrap_or_default(),
            from_icon,
        }
    }

    /// The settings rows that keep it, in the Kotlin app's formats.
    pub fn rows(&self) -> [(&'static str, String); 5] {
        let b = |v: bool| if v { "true" } else { "false" }.to_string();
        [(KEY_ACCENT, self.hex.clone()), (KEY_ENABLED, b(!self.mono)), (KEY_AMOLED, b(self.amoled)), (KEY_ICON, self.icon.clone()), (KEY_FROM_ICON, b(self.from_icon))]
    }

    pub fn skin(&self) -> &'static Skin {
        skin(&self.icon)
    }

    /// The accent picked (Red when none was).
    pub fn picked(&self) -> Rgba {
        parse_hex(&self.hex).unwrap_or(t::RED)
    }

    /// The icon's own accent, when matching is on and the icon has a colour.
    pub fn from_icon_accent(&self) -> Option<Rgba> {
        self.skin().colour.filter(|_| self.from_icon).map(|(b, g)| icon_accent(b, g))
    }

    /// The accent in force: the ink when monochrome, else the icon's when it follows the icon, else
    /// the one picked.
    pub fn accent(&self) -> Rgba {
        if self.mono {
            t::INK
        } else {
            self.from_icon_accent().unwrap_or_else(|| self.picked())
        }
    }

    pub fn palette(&self) -> Palette {
        Palette::new(self.accent(), self.amoled)
    }

    /// The accent's name: a preset's, "Custom", or the icon's with "from icon".
    pub fn accent_words(&self) -> String {
        if self.mono {
            return "Off".into();
        }
        if self.from_icon_accent().is_some() {
            return format!("{} · from icon", self.skin().label);
        }
        let p = self.picked();
        PRESETS.iter().find(|(h, _)| Rgba::hex(*h) == p).map_or("Custom".to_string(), |(_, n)| n.to_string())
    }
}

/// The skins' pictures, decoded on their own thread the first time the page shows.
#[derive(Default)]
pub struct Icons {
    started: bool,
    done: Arc<Mutex<Vec<(String, crate::photos::Pixels)>>>,
}

impl std::fmt::Debug for Icons {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.debug_struct("Icons").field("started", &self.started).finish()
    }
}

impl Icons {
    /// Starts the decode once; hands what has arrived to the canvas.
    fn pump(&mut self, c: &mut crate::draw::Canvas) {
        if !self.started {
            self.started = true;
            let done = self.done.clone();
            let _ = std::thread::Builder::new().name("avex-skins".into()).spawn(move || {
                for s in &SKINS {
                    if let Ok(p) = crate::photos::decode(s.png) {
                        done.lock().unwrap_or_else(|e| e.into_inner()).push((key(s.key), p));
                    }
                }
                crate::wake::wake();
            });
        }
        for (k, p) in std::mem::take(&mut *self.done.lock().unwrap_or_else(|e| e.into_inner())) {
            c.add_image(&k, p.w, p.h, p.rgba);
        }
    }
}

fn key(skin: &str) -> String {
    format!("skin:{skin}")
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
    pub icons: Icons,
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
    l.icons.pump(cx.c);
    let mut y = cx.c.inset_top + 4.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, y + open::BAR_H / 2.0) {
        out.back = true;
    }
    // Settings' own header for a category (settings.rs): the title at 36.
    y += open::BAR_H + 26.0;
    let title = open::ty::title().size_to(36.0);
    cx.c.text("Appearance", X, y, title);
    y += title.lh() + 24.0;
    y = preview(cx, pv, y) + 32.0;
    y = accent_section(cx, look, l, y, out) + 32.0;
    y = theme_section(cx, look, y, out) + 32.0;
    y = icon_section(cx, look, y, out);
    y + 40.0
}

/// The live preview: today's card as Train draws it, in the look in force.
fn preview(cx: &mut Ctx, pv: &Preview, y0: f32) -> f32 {
    let pad = 16.0;
    let (lab, h) = (ty::lab_s(), ty::h_m());
    let key_h = ty::t_m().lh() + 30.0;
    let h_all = pad + lab.lh() + 12.0 + h.lh() + 12.0 + 28.0 + 12.0 + key_h + pad;
    cx.c.rect(X, y0, W, h_all, 12.0, t::surface());
    let (x, w) = (X + pad, W - 2.0 * pad);
    let mut y = y0 + pad;
    cx.c.text(&upper(if pv.date.is_empty() { "Today" } else { pv.date }), x, y, lab);
    cx.c.text(&upper("Preview"), x + w, y, lab.color(t::accent()).right());
    y += lab.lh() + 12.0;
    cx.c.text_fit(pv.title, x, y, w, h);
    y += h.lh() + 12.0;
    let cw = (w - 6.0 * 5.0) / 7.0;
    for k in 0..7 {
        let cxk = x + k as f32 * (cw + 5.0);
        match pv.week.map(|wk| wk[k].1) {
            Some(Mark::Trained) => cx.c.rect(cxk, y, cw, 28.0, 3.0, t::accent()),
            Some(Mark::Today) => {
                cx.c.rect(cxk, y, cw, 28.0, 3.0, t::accent_wash());
                cx.c.outline(cxk, y, cw, 28.0, 3.0, t::HAIR, t::accent());
            }
            Some(Mark::Rest) | Some(Mark::RestToday) | Some(Mark::Unset) => {}
            Some(Mark::Planned) | Some(Mark::Missed) => cx.c.rect(cxk, y, cw, 28.0, 3.0, t::track()),
            Some(_) => cx.c.rect(cxk, y, cw, 28.0, 3.0, t::CAP),
            // No week yet: the design's own sample.
            None => match k {
                0 => cx.c.rect(cxk, y, cw, 28.0, 3.0, t::accent()),
                1 => {
                    cx.c.rect(cxk, y, cw, 28.0, 3.0, t::accent_wash());
                    cx.c.outline(cxk, y, cw, 28.0, 3.0, t::HAIR, t::accent());
                }
                2 => cx.c.rect(cxk, y, cw, 28.0, 3.0, t::CAP),
                3 | 5 => cx.c.rect(cxk, y, cw, 28.0, 3.0, t::track()),
                _ => {}
            },
        }
    }
    y += 28.0 + 12.0;
    // The one filled key, as Train's: drawn, not a control here.
    cx.c.rect(x, y, w, key_h, t::KEY_R, t::accent());
    let ks = ty::t_m().semi().color(t::on_accent()).center();
    cx.c.text(pv.key, x + w / 2.0, y + 15.0, ks);
    y0 + h_all
}

fn heading(cx: &mut Ctx, y: f32, left: &str, right: &str) -> f32 {
    let (ls, rs) = (ty::lab_l().color(t::INK), ty::lab_m());
    cx.c.text(&upper(left), X, y, ls);
    cx.c.text(&upper(right), X + W, y + (ls.lh() - rs.lh()) / 2.0, rs.right());
    y + ls.lh() + 10.0
}

/// A switch, 44 by 26: on, the accent with a dark knob at the right; off, the track with a grey
/// knob at the left.
fn switch(cx: &mut Ctx, x: f32, y: f32, on: bool) {
    let (w, h) = (44.0, 26.0);
    cx.c.rect(x, y, w, h, h / 2.0, if on { t::accent() } else { t::track() });
    let kx = if on { x + w - 13.0 } else { x + 13.0 };
    cx.c.circle(kx, y + h / 2.0, 10.0, if on { t::on_accent() } else { t::CAP });
}

/// A row of a card: its title and line, a switch at the right, the whole row the tap.
fn switch_row(cx: &mut Ctx, y: f32, title: &str, line: &str, on: bool, mark: &str) -> (f32, bool) {
    let (ts, ls) = (ty::t_s(), ty::lab_s());
    let h = 13.0 + ts.lh() + 3.0 + ls.lh() + 13.0;
    let x = X + 16.0;
    cx.c.text(title, x, y + 13.0, ts);
    cx.c.text_fit(&upper(line), x, y + 13.0 + ts.lh() + 3.0, W - 32.0 - 56.0, ls);
    switch(cx, X + W - 16.0 - 44.0, y + (h - 26.0) / 2.0, on);
    cx.mark(mark, X, y, W, h);
    (h, cx.tap(X, y, W, h))
}

fn accent_section(cx: &mut Ctx, look: &Look, l: &mut Local, y0: f32, out: &mut Out) -> f32 {
    let mut y = heading(cx, y0, "Accent", &look.accent_words());
    // The swatches' card.
    let top = y;
    let rows = if l.more { PRESETS.len().div_ceil(SHOWN) } else { 1 };
    let ls = ty::lab_s();
    let cell_h = 46.0 + 7.0 + ls.lh();
    let more_h = ls.lh() + 12.0;
    let cust_h = 14.0 + ty::t_s().lh() + 3.0 + ls.lh() + 14.0;
    let ed_h = if l.custom { 28.0 + 16.0 + 50.0 + if l.error.is_some() { 26.0 } else { 0.0 } + 16.0 } else { 0.0 };
    let card_h = 16.0 + rows as f32 * cell_h + (rows - 1) as f32 * 12.0 + 12.0 + more_h + cust_h + ed_h + 4.0;
    cx.c.rect(X, top, W, card_h, 12.0, t::surface());
    y += 16.0;
    let picked = (!look.mono && look.from_icon_accent().is_none()).then(|| look.picked());
    let col_w = (W - 32.0) / SHOWN as f32;
    for (i, (hex, name)) in PRESETS.iter().enumerate().take(if l.more { PRESETS.len() } else { SHOWN }) {
        let (r, c) = (i / SHOWN, i % SHOWN);
        let cxm = X + 16.0 + col_w * (c as f32 + 0.5);
        let cy = y + r as f32 * (cell_h + 12.0);
        let col = Rgba::hex(*hex);
        let on = picked == Some(col);
        if on {
            cx.c.outline(cxm - 23.0, cy, 46.0, 46.0, 23.0, 1.5, col);
        }
        cx.c.circle(cxm, cy + 23.0, 18.0, col);
        cx.c.text(&upper(name), cxm, cy + 46.0 + 7.0, ls.color(if on { t::INK } else { t::CAP }).center());
        let hit = [cxm - col_w / 2.0, cy - 4.0, col_w, cell_h + 8.0];
        cx.mark(format!("accent:{}", name.to_lowercase()), hit[0], hit[1], hit[2], hit[3]);
        if cx.tap(hit[0], hit[1], hit[2], hit[3]) {
            out.set = Some(Look { hex: hex_of(col), mono: false, from_icon: false, ..look.clone() });
        }
    }
    y += rows as f32 * cell_h + (rows - 1) as f32 * 12.0 + 12.0;
    let words = upper(&if l.more { "Fewer".to_string() } else { format!("More · {}", PRESETS.len() - SHOWN) });
    let ms = ls.color(t::MUTED);
    let mw = cx.c.measure(&words, ms) + 18.0;
    cx.c.text(&words, X + W / 2.0 - 9.0, y, ms.center());
    cx.c.icon(if l.more { "chevron-up" } else { "chevron-down" }, X + W / 2.0 + mw / 2.0 - 5.0, y + ls.lh() / 2.0, 12.0, t::MUTED);
    cx.mark("accent-more", X + W / 2.0 - mw / 2.0 - 20.0, y - 14.0, mw + 40.0, ls.lh() + 28.0);
    if cx.tap(X + W / 2.0 - mw / 2.0 - 20.0, y - 14.0, mw + 40.0, ls.lh() + 28.0) {
        l.more = !l.more;
    }
    y += more_h;
    // Custom colour: a ring of hues, its words, and the strip and hex under it when open.
    let (ts, x) = (ty::t_s(), X + 16.0);
    let ry = y + cust_h / 2.0;
    for k in 0..12 {
        let a = k as f32 / 12.0;
        cx.c.arc(x + 11.0, ry, 8.0, 6.0, a, a + 1.0 / 12.0 + 0.01, hue_colour(a), true);
    }
    cx.c.text("Custom colour", x + 34.0, y + 14.0, ts);
    cx.c.text(&upper("Any shade on a strip, or a hex"), x + 34.0, y + 14.0 + ts.lh() + 3.0, ls);
    cx.c.icon(if l.custom { "chevron-down" } else { "chevron-right" }, X + W - 24.0, ry, 16.0, t::CAP);
    cx.mark("accent-custom", X, y, W, cust_h);
    if cx.tap(X, y, W, cust_h) {
        l.custom = !l.custom;
        if !l.custom {
            cx.focus.blur();
        }
    }
    y += cust_h;
    if l.custom {
        custom_editor(cx, look, l, y, out);
    }
    y = top + card_h + 12.0;
    // Match accent to icon, Monochrome.
    let ts2 = ty::t_s();
    let row_h = 13.0 + ts2.lh() + 3.0 + ls.lh() + 13.0;
    cx.c.rect(X, y, W, 8.0 + 2.0 * row_h, 12.0, t::surface());
    let sk = look.skin();
    let match_line = match sk.colour {
        Some((b, g)) => {
            let name = PRESETS.iter().find(|(h, _)| Rgba::hex(*h) == icon_accent(b, g)).map_or(sk.label, |p| p.1);
            format!("{} {} sets {}", sk.family, sk.label, name)
        }
        None => format!("{} keeps your accent", sk.label),
    };
    let (_, m_tap) = switch_row(cx, y + 4.0, "Match accent to icon", &match_line, look.from_icon, "match-icon");
    if m_tap {
        out.set = Some(Look { from_icon: !look.from_icon, ..look.clone() });
    }
    let (_, mono_tap) = switch_row(cx, y + 4.0 + row_h, "Monochrome", "Turns the accent off everywhere", look.mono, "monochrome");
    if mono_tap {
        out.set = Some(Look { mono: !look.mono, ..look.clone() });
    }
    y + 8.0 + 2.0 * row_h
}

/// The hue strip (drag or tap) and the hex field with its swatch.
fn custom_editor(cx: &mut Ctx, look: &Look, l: &mut Local, y0: f32, out: &mut Out) -> f32 {
    let (x, w) = (X + 16.0, W - 32.0);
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
        out.set = Some(Look { hex: hex_of(pick(px)), mono: false, from_icon: false, ..look.clone() });
        out.live = true;
    } else if let Some((px, _)) = cx.ui.tap_here()
        && cx.tap(band[0], band[1], band[2], band[3])
    {
        out.set = Some(Look { hex: hex_of(pick(px)), mono: false, from_icon: false, ..look.clone() });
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
                if c != cur || look.mono || look.from_icon {
                    out.set = Some(Look { hex: hex_of(c), mono: false, from_icon: false, ..look.clone() });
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

fn theme_section(cx: &mut Ctx, look: &Look, y0: f32, out: &mut Out) -> f32 {
    let mut y = heading(cx, y0, "Theme", if look.amoled { "AMOLED" } else { "Pearl" });
    let ts = ty::t_s();
    let h = 4.0 + 9.0 + ts.lh() + 9.0 + 4.0;
    cx.c.rect(X, y, W, h, t::KEY_R, t::surface());
    let half = (W - 8.0 - 4.0) / 2.0;
    for (i, word) in ["Pearl", "AMOLED"].iter().enumerate() {
        let on = look.amoled == (i == 1);
        let sx = X + 4.0 + i as f32 * (half + 4.0);
        if on {
            cx.c.rect(sx, y + 4.0, half, h - 8.0, 6.0, t::accent_wash());
            cx.c.outline(sx, y + 4.0, half, h - 8.0, 6.0, t::HAIR, t::accent());
        }
        cx.c.text(word, sx + half / 2.0, y + 4.0 + 9.0, ts.color(if on { t::INK } else { t::MUTED }).center());
        cx.mark(format!("theme:{}", word.to_lowercase()), sx, y, half, h);
        if cx.tap(sx, y, half, h) && !on {
            out.set = Some(Look { amoled: i == 1, ..look.clone() });
        }
    }
    y += h + 10.0;
    let bs = ty::b_s().color(t::MUTED);
    cx.c.text("Pearl is warm near-black. AMOLED is true black.", X, y, bs);
    y + bs.lh()
}

fn icon_section(cx: &mut Ctx, look: &Look, y0: f32, out: &mut Out) -> f32 {
    let mut y = heading(cx, y0, "App icon", &format!("{} skins", SKINS.len())) + 2.0;
    let ls = ty::lab_s().color(t::MUTED);
    let on_key = look.skin().key;
    for (title, families) in ROWS {
        cx.c.text(&upper(title), X, y, ls);
        y += ls.lh() + 8.0;
        let skins: Vec<&Skin> = SKINS.iter().filter(|s| families.contains(&s.family)).collect();
        for (i, s) in skins.iter().enumerate() {
            let (r, c) = (i / 4, i % 4);
            let fx = X + c as f32 * (W - 70.0) / 3.0;
            let fy = y + r as f32 * 78.0;
            let on = s.key == on_key;
            if on {
                cx.c.outline(fx, fy, 70.0, 70.0, 17.0, 1.5, t::accent());
            }
            if !cx.c.image_cover(&key(s.key), fx + 5.0, fy + 5.0, 60.0, 60.0, 13.0, Rgba::WHITE) {
                cx.c.rect(fx + 5.0, fy + 5.0, 60.0, 60.0, 13.0, t::tile());
            }
            cx.mark(format!("icon:{}", s.key), fx, fy, 70.0, 70.0);
            if cx.tap(fx, fy, 70.0, 70.0) && !on {
                out.set = Some(Look { icon: if s.key == "Rs" { String::new() } else { s.key.to_string() }, ..look.clone() });
            }
        }
        y += skins.len().div_ceil(4) as f32 * 78.0 - 8.0 + 14.0;
    }
    let bs = ty::b_s().color(t::MUTED);
    y += cx.c.para("With matching on, each skin brings its own accent: Nebula Teal is teal, Metal Gold is gold. The home screen shows the new icon once you leave the app.", X, y, W, bs, 3);
    y
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_look_reads_and_writes_the_kotlin_keys() {
        let rows = std::collections::HashMap::from([
            (KEY_ACCENT, "#d4761f"),
            (KEY_ENABLED, "true"),
            (KEY_AMOLED, "true"),
            (KEY_ICON, "MoltenEmber"),
            (KEY_FROM_ICON, "false"),
        ]);
        let l = Look::read(|k| rows.get(k).map(|v| v.to_string()));
        assert_eq!(l, Look { hex: "#d4761f".into(), mono: false, amoled: true, icon: "MoltenEmber".into(), from_icon: false });
        assert_eq!(l.accent(), Rgba::hex(0xD4761F));
        assert_eq!(l.accent_words(), "Ember");
        let back = Look::read(|k| l.rows().iter().find(|r| r.0 == k).map(|r| r.1.clone()).filter(|v| !v.is_empty()));
        assert_eq!(back, l, "what is written reads back");
        // Nothing kept: Red on Pearl, Avex RS's icon; junk reads as nothing.
        let none = Look::read(|_| None);
        assert_eq!((none.accent(), none.amoled, none.skin().key), (t::RED, false, "Rs"));
        let junk = Look::read(|k| Some(if k == KEY_ACCENT { "red".into() } else { "Nope".into() }));
        assert_eq!((junk.picked(), junk.skin().key), (t::RED, "Rs"));
    }

    #[test]
    fn monochrome_and_the_icon_decide_the_accent_in_that_order() {
        let mut l = Look { hex: "#8B5A35".into(), icon: "NebulaTeal".into(), ..Default::default() };
        assert_eq!(l.accent(), Rgba::hex(0x8B5A35), "matching off: the pick");
        l.from_icon = true;
        let teal = l.accent();
        assert_ne!(teal, Rgba::hex(0x8B5A35));
        assert!(t::contrast(teal, Palette::default().ground) >= 3.0, "the icon's colour, lifted to read");
        assert_eq!(l.accent_words(), "Teal · from icon");
        l.mono = true;
        assert_eq!((l.accent(), l.accent_words().as_str()), (t::INK, "Off"));
        // A house icon has no colour: matching keeps the pick.
        let house = Look { hex: "#3D4F73".into(), from_icon: true, ..Default::default() };
        assert_eq!(house.accent(), Rgba::hex(0x3D4F73));
    }

    #[test]
    fn icon_accents_match_kotlin_and_hexes_parse() {
        // Kotlin: a navy mark borrows its glow until it reads; a bright one comes back as it was.
        assert_eq!(icon_accent(0xE07820, 0xFFD98C), Rgba::hex(0xE07820));
        assert_ne!(icon_accent(0x3D4F73, 0x6B84AD), Rgba::hex(0x3D4F73));
        assert_eq!(parse_hex("#E23D3D"), Some(t::RED));
        assert_eq!(parse_hex("e23d3d"), Some(t::RED));
        assert_eq!(parse_hex("#E23D3"), None);
        assert_eq!(hex_of(Rgba::hex(0x0A0806)), "#0A0806");
        for h in [0.0, 0.2, 0.5, 0.8] {
            assert!((hue_of(hue_colour(h)) - h).abs() < 0.02, "{h}");
        }
        assert_eq!(SKINS.iter().map(|s| s.key).collect::<std::collections::HashSet<_>>().len(), SKINS.len(), "aliases are unique");
        assert_eq!(ROWS.iter().map(|r| r.1.len()).sum::<usize>(), 9, "every family has a row");
        for s in &SKINS {
            let p = crate::photos::decode(s.png).unwrap();
            assert_eq!((p.w, p.h), (144, 144), "{}", s.key);
        }
    }
}

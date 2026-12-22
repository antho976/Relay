//! Avex's look, "open editorial" (RS_SPEC.md section 10): a warm near-black page, big serif
//! figures, quiet sans prose, mono small-caps labels, one red accent, no boxes round passive
//! content, lines only for data. Every colour and every text style on screen comes from here:
//! call sites name a token, never a hex.

use crate::draw::{Rgba, Text, Weight};

// ── The palette: the accent and the theme, set at run time ─────────────────────────────────
//
// Appearance (`appearance.rs`) picks an accent (a preset, a custom colour, the app icon's own, or
// none: monochrome) and a theme (Pearl, the warm near-black, or AMOLED, true black). Everything
// that follows them is read through the functions below from one [`Palette`], set once at start
// and again on each change ([`set_palette`]); the other colours are constants. Kept per thread:
// the screen is drawn on one, and tests drawing side by side each keep their own.

/// The default accent, Red (Kotlin's `DEFAULT_ACCENT`).
pub const RED: Rgba = Rgba::hex(0xE23D3D);
/// The dark ink on a light accent (red, ember); a dark accent takes white ([`ink_on`]).
pub const ON_ACCENT_DARK: Rgba = Rgba::hex(0x0A0806);

/// What the accent and the theme decide.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Palette {
    /// The one accent: today, what is on, the data that matters.
    pub accent: Rgba,
    pub accent_wash: Rgba,
    /// Words and glyphs on a filled accent.
    pub on_accent: Rgba,
    /// The accent as words: the accent itself when it reads at 4.5:1 on the surface (sheets and
    /// confirms, a step lighter than the page), else lifted toward the ink in tenths until it does.
    /// Fills keep the accent. Red takes one tenth (#E44F4E: 4.25:1 on the surface before).
    pub accent_text: Rgba,
    /// The page.
    pub ground: Rgba,
    /// Sheets and the drawer, a step up from the page.
    pub surface: Rgba,
    /// Things you can tap that need a body (tiles), from the quieter up.
    pub tile: Rgba,
    pub tile2: Rgba,
    /// Hairlines and outlined keys.
    pub outline: Rgba,
    /// The empty part of a meter.
    pub track: Rgba,
}

impl Palette {
    /// The palette for an accent on Pearl or AMOLED (Kotlin `pearlColorScheme`'s steps).
    pub fn new(accent: Rgba, amoled: bool) -> Palette {
        let accent = Rgba([accent.0[0], accent.0[1], accent.0[2], 255]);
        let (ground, surface, tile, tile2, outline, track) = if amoled {
            (Rgba::hex(0x000000), Rgba::hex(0x0A0A0A), Rgba::hex(0x111111), Rgba::hex(0x1A1A1A), Rgba::hex(0x262626), Rgba::hex(0x161616))
        } else {
            (Rgba::hex(0x110F0C), Rgba::hex(0x1A1613), Rgba::hex(0x221C16), Rgba::hex(0x2A231C), Rgba::hex(0x38302A), Rgba::hex(0x2A241E))
        };
        Palette {
            accent,
            accent_wash: accent.a(0.15),
            on_accent: ink_on(accent),
            accent_text: readable_on(accent, surface, 4.5),
            ground,
            surface,
            tile,
            tile2,
            outline,
            track,
        }
    }
}

impl Default for Palette {
    fn default() -> Palette {
        Palette::new(RED, false)
    }
}

thread_local! {
    static PALETTE: std::cell::Cell<Palette> = std::cell::Cell::new(Palette::default());
}

/// The palette in force on this thread.
pub fn palette() -> Palette {
    PALETTE.with(|p| p.get())
}

/// Put `p` in force on this thread: every colour read after it follows.
pub fn set_palette(p: Palette) {
    PALETTE.with(|c| c.set(p));
}

pub fn accent() -> Rgba {
    palette().accent
}
pub fn accent_wash() -> Rgba {
    palette().accent_wash
}
pub fn on_accent() -> Rgba {
    palette().on_accent
}
pub fn ground() -> Rgba {
    palette().ground
}
pub fn surface() -> Rgba {
    palette().surface
}
pub fn tile() -> Rgba {
    palette().tile
}
pub fn tile2() -> Rgba {
    palette().tile2
}
pub fn outline() -> Rgba {
    palette().outline
}
pub fn track() -> Rgba {
    palette().track
}

/// Words in the accent read at 4.5:1 whatever the accent: the canvas swaps the accent for its
/// readable tint when it sets text ([`Palette::accent_text`]); any other colour is left as it is.
pub fn text_colour(c: Rgba) -> Rgba {
    let p = palette();
    if c.0[..3] == p.accent.0[..3] && p.accent_text != p.accent { p.accent_text.a(c.0[3] as f32 / 255.0) } else { c }
}

/// WCAG relative luminance.
pub fn luminance(c: Rgba) -> f64 {
    let lin = |v: u8| {
        let v = v as f64 / 255.0;
        if v <= 0.04045 { v / 12.92 } else { ((v + 0.055) / 1.055).powf(2.4) }
    };
    0.2126 * lin(c.0[0]) + 0.7152 * lin(c.0[1]) + 0.0722 * lin(c.0[2])
}

/// The contrast ratio of two colours (1 to 21).
pub fn contrast(a: Rgba, b: Rgba) -> f64 {
    let (x, y) = (luminance(a), luminance(b));
    (x.max(y) + 0.05) / (x.min(y) + 0.05)
}

/// The ink on a filled accent: the dark ink where it reads at 4.5:1 (red, ember, the light
/// presets), else whichever of it and white reads better (white on copper, gold, rust).
pub fn ink_on(accent: Rgba) -> Rgba {
    let (dark, white) = (contrast(ON_ACCENT_DARK, accent), contrast(Rgba::WHITE, accent));
    if dark >= 4.5 || dark >= white { ON_ACCENT_DARK } else { Rgba::WHITE }
}

/// `c`, lifted toward the ink in tenths until it reads at `ratio` on `ground` (the ink at worst).
pub fn readable_on(c: Rgba, ground: Rgba, ratio: f64) -> Rgba {
    (0..=10).map(|k| c.mix(INK, k as f32 / 10.0)).find(|x| contrast(*x, ground) >= ratio).unwrap_or(INK)
}

pub const INK: Rgba = Rgba::hex(0xF2EFEA);
pub const MUTED: Rgba = Rgba::hex(0xBFB6AA);
/// Small labels and what is not chosen.
pub const CAP: Rgba = Rgba::hex(0x958C80);
pub const DIM: Rgba = Rgba::hex(0x6A6058);
pub const GOLD: Rgba = Rgba::hex(0xE3B341);
pub const GREEN: Rgba = Rgba::hex(0x5BC873);
/// The warm-up's empty tick ring (Kotlin `OpenColors.Rule`).
pub const RULE: Rgba = Rgba::hex(0x5A5048);
/// Words on the accent at a large size ("Start lifting", Kotlin `openOnAccentLarge`).
pub const ON_ACCENT_LARGE: Rgba = Rgba::hex(0xFFFFFF);
/// Behind a sheet or dialog.
pub const SCRIM: Rgba = Rgba::argb(0xB3000000);
/// A press over anything.
pub const WASH: Rgba = Rgba::argb(0x14FFFFFF);

/// Data bars that are not the one lit (Kotlin `OpenColors.Bar`).
pub const BAR: Rgba = Rgba::hex(0x6A6058);
/// A lift that went down (Kotlin `OpenColors.BarDown`).
pub const BAR_DOWN: Rgba = Rgba::hex(0x3E3731);
/// A bar's empty track (Kotlin `OpenColors.Unreached`).
pub const UNREACHED: Rgba = Rgba::hex(0x2A2420);
/// A folded lift's name on a workout's page (Kotlin `HistoryColors.NameQuiet`).
pub const NAME_QUIET: Rgba = Rgba::hex(0xD9D2C8);
/// Chart ticks (Kotlin `OpenColors.Glyph`).
pub const GLYPH: Rgba = Rgba::hex(0x8E867C);

/// Keys' corners.
pub const KEY_R: f32 = 8.0;
/// Tiles' corners.
pub const TILE_R: f32 = 4.0;
/// The page's side margin.
pub const PAD: f32 = 24.0;
/// A hairline's width.
pub const HAIR: f32 = 1.0;

/// The type ramp, in layout units (1/390 of the phone's width). Serif is Noto Serif, sans is
/// Geist, mono is Geist Mono. Labels (`lab_*`) are set in capitals: [`upper`] the words first.
pub mod ty {
    use super::*;

    fn serif(size: f32, line: f32, track: f32) -> Text {
        Text::new(size, INK)
            .face(Weight::Serif)
            .line(line)
            .track(track)
    }
    fn mono(size: f32, track: f32, color: Rgba) -> Text {
        Text::new(size, color)
            .face(Weight::Mono)
            .track(track)
            .line(LABEL_LINE)
    }

    /// Labels' line height (the ramp gives them none; the design canvas sets them about so).
    pub const LABEL_LINE: f32 = 1.4;

    pub fn display() -> Text {
        serif(44.0, 1.05, -0.6)
    }
    pub fn h_l() -> Text {
        serif(36.0, 1.1, -0.4)
    }
    pub fn h_m() -> Text {
        serif(28.0, 1.15, -0.3)
    }
    pub fn h_s() -> Text {
        serif(22.0, 1.2, -0.2)
    }
    pub fn t_l() -> Text {
        Text::new(18.0, INK).medium().line(1.3)
    }
    pub fn t_m() -> Text {
        Text::new(16.0, INK).medium().line(1.3)
    }
    pub fn t_s() -> Text {
        Text::new(14.0, INK).medium().line(1.3)
    }
    pub fn b_l() -> Text {
        Text::new(16.0, INK).line(1.45)
    }
    pub fn b_m() -> Text {
        Text::new(14.0, INK).line(1.45)
    }
    pub fn b_s() -> Text {
        Text::new(12.0, INK).line(1.4)
    }
    /// An aside: Geist has no italic, so it is Noto Sans Italic ([`Weight::Aside`]).
    pub fn aside() -> Text {
        Text::new(14.0, MUTED).face(Weight::Aside).line(1.45)
    }
    pub fn lab_l() -> Text {
        mono(13.0, 1.5, MUTED)
    }
    pub fn lab_m() -> Text {
        mono(11.0, 1.4, CAP)
    }
    pub fn lab_s() -> Text {
        mono(10.0, 1.2, CAP)
    }
    /// Mono as written (not in capitals).
    pub fn mono_s() -> Text {
        mono(10.0, 0.8, MUTED)
    }
    /// The serif figure of a reading: h-s at 24 (Relay design 48 sets it so).
    pub fn figure() -> Text {
        serif(24.0, 1.2, -0.2)
    }
}

/// A label's words in capitals.
pub fn upper(s: &str) -> String {
    s.to_uppercase()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn tokens_are_the_design_values() {
        assert_eq!(ground().0, [0x11, 0x0F, 0x0C, 0xFF]);
        assert_eq!(accent().0, [0xE2, 0x3D, 0x3D, 0xFF]);
        assert_eq!(accent_wash().0, [0xE2, 0x3D, 0x3D, 0x26]);
        assert_eq!(SCRIM.0, [0, 0, 0, 0xB3]);
        assert_eq!(INK.0, [0xF2, 0xEF, 0xEA, 0xFF]);
        assert_eq!(CAP.0, [0x95, 0x8C, 0x80, 0xFF]);
        assert_eq!((KEY_R, TILE_R), (8.0, 4.0));
    }

    #[test]
    fn the_ramp_has_its_faces_and_sizes() {
        let d = ty::display();
        assert_eq!(
            (d.size, d.weight, d.line, d.track),
            (44.0, Weight::Serif, 1.05, -0.6)
        );
        assert_eq!(
            (ty::h_l().size, ty::h_m().size, ty::h_s().size),
            (36.0, 28.0, 22.0)
        );
        assert_eq!((ty::t_l().size, ty::t_l().weight), (18.0, Weight::Medium));
        assert_eq!(
            (ty::b_m().size, ty::b_m().weight, ty::b_m().line),
            (14.0, Weight::Regular, 1.45)
        );
        let l = ty::lab_m();
        assert_eq!(
            (l.size, l.weight, l.track, l.color),
            (11.0, Weight::Mono, 1.4, CAP)
        );
        assert_eq!(ty::lab_l().color, MUTED);
        assert_eq!(ty::aside().weight, Weight::Aside);
    }
}

#[cfg(test)]
mod palette_tests {
    use super::*;

    #[test]
    fn the_presets_take_the_ink_design_52_gives_them_and_words_always_read() {
        // Red and ember: dark ink on the button; copper, gold, rust: white (design 52's previews).
        for (hex, dark) in [(0xE23D3D, true), (0xD4761F, true), (0x8B5A35, false), (0x7A6435, false), (0x6B4535, false)] {
            let p = Palette::new(Rgba::hex(hex), false);
            assert_eq!(p.on_accent == ON_ACCENT_DARK, dark, "{hex:06X}");
            assert!(contrast(p.accent_text, p.surface) >= 4.5, "{hex:06X} as words on a sheet");
            assert!(contrast(p.on_accent, p.accent) >= 3.0, "{hex:06X}'s ink on the button");
        }
        // Red is lifted a tenth for words (4.25:1 on a sheet as it is); copper more; fills keep both.
        let red = Palette::new(RED, false);
        assert_eq!(red.accent_text, RED.mix(INK, 0.1));
        assert_eq!(Palette::new(Rgba::hex(0xD4761F), false).accent_text, Rgba::hex(0xD4761F), "ember reads as itself");
        let copper = Palette::new(Rgba::hex(0x8B5A35), false);
        assert_ne!(copper.accent_text, copper.accent);
        assert_eq!(copper.accent, Rgba::hex(0x8B5A35));
    }

    #[test]
    fn the_palette_is_set_per_thread_and_text_in_the_accent_follows() {
        assert_eq!(accent(), RED);
        set_palette(Palette::new(Rgba::hex(0x8B5A35), true));
        assert_eq!((accent(), ground()), (Rgba::hex(0x8B5A35), Rgba::hex(0x000000)));
        assert_eq!(text_colour(accent()), palette().accent_text);
        assert_eq!(text_colour(INK), INK, "other colours are left alone");
        assert_eq!(std::thread::spawn(accent).join().unwrap(), RED, "another thread keeps its own");
        set_palette(Palette::default());
        assert_eq!(text_colour(accent()), RED.mix(INK, 0.1), "red words are lifted a tenth");
    }
}

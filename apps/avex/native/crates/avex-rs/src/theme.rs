//! Avex's look, "open editorial" (RS_SPEC.md section 10): a warm near-black page, big serif
//! figures, quiet sans prose, mono small-caps labels, one red accent, no boxes round passive
//! content, lines only for data. Every colour and every text style on screen comes from here:
//! call sites name a token, never a hex.

use crate::draw::{Rgba, Text, Weight};

/// The page.
pub const GROUND: Rgba = Rgba::hex(0x110F0C);
/// Sheets and the drawer, a step up from the page.
pub const SURFACE: Rgba = Rgba::hex(0x1A1613);
/// Things you can tap that need a body (tiles), from the quieter up.
pub const TILE: Rgba = Rgba::hex(0x221C16);
pub const TILE2: Rgba = Rgba::hex(0x2A231C);
/// Hairlines and outlined keys.
pub const OUTLINE: Rgba = Rgba::hex(0x38302A);
/// The empty part of a meter.
pub const TRACK: Rgba = Rgba::hex(0x2A241E);
pub const INK: Rgba = Rgba::hex(0xF2EFEA);
pub const MUTED: Rgba = Rgba::hex(0xBFB6AA);
/// Small labels and what is not chosen.
pub const CAP: Rgba = Rgba::hex(0x958C80);
pub const DIM: Rgba = Rgba::hex(0x6A6058);
/// The one accent: today, what is on, the data that matters.
pub const ACCENT: Rgba = Rgba::hex(0xE23D3D);
pub const ACCENT_WASH: Rgba = Rgba::argb(0x26E23D3D);
pub const ON_ACCENT: Rgba = Rgba::hex(0x0A0806);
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
        assert_eq!(GROUND.0, [0x11, 0x0F, 0x0C, 0xFF]);
        assert_eq!(ACCENT.0, [0xE2, 0x3D, 0x3D, 0xFF]);
        assert_eq!(ACCENT_WASH.0, [0xE2, 0x3D, 0x3D, 0x26]);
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

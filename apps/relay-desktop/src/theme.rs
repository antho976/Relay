//! The look, as design 55 names it: a near-black ground, off-white ink, one accent for what asks
//! for you, state colours only where they mean state.
use gpui::{Animation, AnimationExt as _, App, ClickEvent, Deferred, ElementId, Hsla, IntoElement, MouseButton, Pixels, Rgba, Window, anchored, deferred, div, ease_out_quint, prelude::*, px, rgb, rgba};
use std::sync::atomic::{AtomicU32, AtomicUsize, Ordering::Relaxed};
use gpui_component::theme::{Theme, ThemeMode};

pub const GROUND: u32 = 0x070707;
pub const PAGE: u32 = 0x0F0F0F;
pub const CARD: u32 = 0x171717;
pub const CONTROL: u32 = 0x1C1C1C;
pub const HOVER: u32 = 0x212121;
pub const SELECTED: u32 = 0x242424;
/// A card's key while the pointer is on the card.
pub const PRESSABLE: u32 = 0x323232;
pub const INK: u32 = 0xEDEDED;
pub const INK2: u32 = 0xA8A8A8;
pub const INK3: u32 = 0x8E8E8E;
/// The accents a person picks from (sheet 14); Relay starts with the first.
pub const ACCENTS: [u32; 6] = [0xD97757, 0xE5B454, 0x3FCF8E, 0x6CB6FF, 0xA178FF, 0xEDEDED];
static ACCENT: AtomicU32 = AtomicU32::new(ACCENTS[0]);
/// The size text is read at: 0 small, 1 normal, 2 large.
static TEXT: AtomicUsize = AtomicUsize::new(1);
pub const LIVE: u32 = 0x3FCF8E;
pub const HELD: u32 = 0xF0666A;
pub const WAIT: u32 = 0xE5B454;
/// A pull request merged, in the purple GitHub marks one with.
pub const MERGED: u32 = 0xB392F0;
/// Hairlines: 7% and 14% of white.
pub const EDGE: u32 = 0xFFFFFF12;
pub const EDGE2: u32 = 0xFFFFFF24;
pub const DELETED_GROUND: u32 = 0xE5484D1A;

/// What the pointer selected in a terminal.
pub const PICKED: u32 = 0x3A3A3A;
/// The sixteen colours a program in a terminal names by number: black, red, green, yellow, blue,
/// magenta, cyan, white, then the bright ones. The states' own colours where they mean the same.
pub const ANSI: [u32; 16] = [
    0x1C1C1C, HELD, LIVE, WAIT, 0x6CB6FF, MERGED, 0x5CCFE6, INK2,
    0x7C7C7C, 0xFF8A8D, 0x6FE3AC, 0xF2CC7E, 0x9CCEFF, 0xCDB6FA, 0x8FE3F2, INK,
];

pub const SANS: &str = "Geist";
pub const MONO: &str = "Geist Mono";

/// The one accent, for what waits on the person.
pub fn accent() -> u32 { ACCENT.load(Relaxed) }
/// What a chat says, and the kit's own fields.
pub fn body() -> Pixels { px([13., 14., 16.][TEXT.load(Relaxed)]) }
/// A terminal's letters and the line they stand in.
pub fn terminal() -> (Pixels, Pixels) {
    let (size, line) = [(11.5, 16.5), (12.5, 18.), (14., 20.)][TEXT.load(Relaxed)];
    (px(size), px(line))
}

/// A section's name in small capitals (Agents).
pub fn caps_size() -> Pixels { px(11.) }

/// Takes the accent and text size the person set; says whether either changed.
pub fn look(accent: u32, text: usize, cx: &mut App) -> bool {
    let text = text.min(2);
    let changed = (ACCENT.swap(accent, Relaxed) != accent) | (TEXT.swap(text, Relaxed) != text);
    if changed {
        apply(cx);
    }
    changed
}

pub fn edge() -> Rgba { rgba(EDGE) }
pub fn edge2() -> Rgba { rgba(EDGE2) }

/// The kit's own parts (the field, the scrollbar, a reply's markdown) in these colours.
/// What the keyboard's focus looks like on a filled key: a 2 px ring of ink at 35%, drawn
/// outside it so nothing moves. For `.tab_index(0).focus_visible(ring)`.
pub fn ring(mut style: gpui::StyleRefinement) -> gpui::StyleRefinement {
    style.box_shadow = Some(vec![gpui::BoxShadow { color: rgba(0xEDEDED59).into(), offset: gpui::point(gpui::px(0.), gpui::px(0.)), blur_radius: gpui::px(0.), spread_radius: gpui::px(2.), inset: false }]);
    style
}

/// The same ring on a key or row with nothing behind it, where a shadow would show through:
/// its own 2 px edge, clear until the keyboard is on it. For `.border_2().border_color(clear())
/// .tab_index(0).focus_visible(ring_in)`.
pub fn ring_in(style: gpui::StyleRefinement) -> gpui::StyleRefinement {
    use gpui::Styled as _;
    style.border_color(rgba(0xEDEDED59))
}

/// A window's frame: the kit's edge and resize band, with no shadow around it. The kit leaves
/// 20 px of see-through room for a shadow on Linux, which is black wherever the window cannot be
/// see-through (X11, or a graphics driver with no alpha for the desktop), so the frame read as a
/// thick black border inside the window's real one. With none, the window's edge is its edge.
pub fn frame() -> gpui_component::WindowBorder {
    gpui_component::window_border().shadow_size(px(0.))
}

pub fn clear() -> gpui::Rgba {
    rgba(0x00000000)
}

pub fn apply(cx: &mut App) {
    Theme::change(ThemeMode::Dark, None, cx);
    Theme::update(cx, |theme| {
        let c = |hex: u32| -> Hsla { rgb(hex).into() };
        // A caret that blinks for ever is a timer for ever: it stands still once nothing has
        // been typed for a while, and the window at rest then wakes for nothing.
        theme.cursor_blink = gpui_component::input::CursorBlink::blinking(std::time::Duration::from_millis(530)).with_idle_timeout(std::time::Duration::from_secs(8));
        theme.colors.background = c(PAGE);
        theme.colors.foreground = c(INK);
        theme.colors.muted = c(CONTROL);
        theme.colors.muted_foreground = c(INK3);
        theme.colors.border = rgba(EDGE).into();
        theme.colors.input = rgba(EDGE).into();
        theme.colors.accent = c(HOVER);
        // A web address in words is a link of the accent: a reply's and the person's alike.
        theme.colors.link = c(accent());
        theme.colors.link_hover = c(accent());
        theme.colors.accent_foreground = c(INK);
        // A menu the kit draws (a field's, a selection's) is a card, as the window's lists are.
        theme.colors.popover = c(CARD);
        theme.colors.popover_foreground = c(INK);
        theme.colors.primary = c(INK);
        theme.colors.primary_foreground = c(GROUND);
        theme.colors.secondary = c(CONTROL);
        theme.colors.success = c(LIVE);
        theme.colors.danger = c(HELD);
        theme.colors.warning = c(WAIT);
        theme.colors.ring = rgba(0xEDEDED59).into();
        theme.font_family = SANS.into();
        theme.font_size = body();
        theme.mono_font_family = MONO.into();
        theme.mono_font_size = px([11., 12., 13.5][TEXT.load(Relaxed)]);
        theme.radius = px(8.);
        theme.radius_lg = px(12.);
        if let Ok(code) = serde_json::from_value(code()) {
            theme.highlight_theme = std::sync::Arc::new(code);
        }
    });
}

/// How code is coloured, in a diff and in a file: few colours, none of them the green and red
/// that mean added and taken away.
fn code() -> serde_json::Value {
    let ink = |hex: &str| serde_json::json!({"color": hex});
    serde_json::json!({"name": "Relay", "appearance": "dark", "style": {
        "editor.foreground": "#DADADA", "editor.background": "#0F0F0F", "editor.active_line.background": "#171717",
        "editor.line_number": "#6E6E6E", "editor.active_line_number": "#EDEDED",
        "syntax": {
            "comment": ink("#7C7C7C"), "comment.doc": ink("#8E8E8E"),
            "keyword": ink("#B392F0"), "operator": ink("#A8A8A8"), "preproc": ink("#D48CCB"), "attribute": ink("#D48CCB"),
            "string": ink("#D8A27A"), "string.escape": ink("#E5C453"), "string.regex": ink("#E5C453"), "string.special": ink("#D8A27A"),
            "number": ink("#E5C453"), "boolean": ink("#E5C453"), "constant": ink("#E5C453"),
            "type": ink("#6CB6FF"), "constructor": ink("#6CB6FF"), "enum": ink("#6CB6FF"), "variant": ink("#7FB6C9"), "tag": ink("#6CB6FF"),
            "function": ink("#EDEDED"), "property": ink("#C9C9C9"), "variable": ink("#DADADA"), "variable.special": ink("#B392F0"),
            "punctuation": ink("#A8A8A8"), "punctuation.bracket": ink("#A8A8A8"), "punctuation.delimiter": ink("#A8A8A8"),
            "title": {"color": "#EDEDED", "font_weight": 600}, "link_uri": ink("#6CB6FF"), "link_text": ink("#6CB6FF"),
            "text.literal": ink("#D8A27A"), "label": ink("#D48CCB"), "embedded": ink("#DADADA"),
        },
    }})
}

/// The key a list drops from: a press opens the list, and closes it when it is open (`toggle`
/// is told whether it was). It acts on the press, as the list stood when the key was drawn: an
/// open list closes itself at a press outside it, before the key hears the press, and a click
/// heard on the release found it closed and opened it again. Enter and Space press it too.
pub fn drops<E: StatefulInteractiveElement>(key: E, open: bool, toggle: impl Fn(&bool, &mut Window, &mut App) + 'static) -> E {
    let toggle = std::rc::Rc::new(toggle);
    let pressed = toggle.clone();
    key.on_mouse_down(MouseButton::Left, move |_, window, cx| pressed(&open, window, cx)).on_click(move |event: &ClickEvent, window, cx| {
        cx.stop_propagation();
        if event.is_keyboard() {
            toggle(&open, window, cx);
        }
    })
}

/// A list that drops from the key that opened it, over what is under it: it arrives in 120 ms,
/// fading in as it settles 4 px down into its place, and then holds still. `id` is the list's
/// own, so one opened in another's place arrives too.
pub fn dropped(id: impl Into<ElementId>, card: impl IntoElement) -> Deferred {
    arrives(id, card, None)
}

/// [`dropped`] for a key at the foot of the window: the list rises from it, its bottom right
/// corner where it is placed.
pub fn rises(id: impl Into<ElementId>, card: impl IntoElement) -> Deferred {
    arrives(id, card, Some(gpui::Anchor::BottomRight))
}

/// [`rises`] for a key at the left of its row: the list's bottom left corner is where it is placed.
pub fn rises_right(id: impl Into<ElementId>, card: impl IntoElement) -> Deferred {
    arrives(id, card, Some(gpui::Anchor::BottomLeft))
}

/// What takes another's place (a panel tab, a page of Changes): it fades in over 100 ms, mostly
/// in the first 40, and never moves. It is there and takes the pointer from its first frame, so
/// nothing waits on it; `id` must name what is shown, so that only a change of it plays again.
pub fn shows(id: impl Into<ElementId>, what: impl IntoElement) -> impl IntoElement {
    fade(id, div().size_full().flex().flex_col().child(what), 0.35, 100)
}

/// What changes its meaning in place (the line over the field going from working to asking):
/// [`shows`] for one element, with no box of its own around it.
pub fn turns(id: impl Into<ElementId>, what: impl IntoElement + Styled + 'static) -> impl IntoElement {
    fade(id, what, 0.35, 100)
}

/// What arrives by itself, not at a press (a picture made, a chat's mark that changed, a row
/// another made): it fades in from nothing over 120 ms. Its place is held from the first frame,
/// so nothing under it moves when it lands.
pub fn appears(id: impl Into<ElementId>, what: impl IntoElement + Styled + 'static) -> impl IntoElement {
    fade(id, what, 0., 120)
}

/// [`appears`] for a key that comes when it is useful ("Latest"): it rises 4 px as it fades in.
pub fn rises_in(id: impl Into<ElementId>, what: impl IntoElement + Styled + 'static) -> impl IntoElement {
    what.relative().with_animation(id, lasting(120), |what, t| what.opacity(t).top(px(4. * (1. - t))))
}

/// Whether something that arrived at `at` is still new enough to be shown arriving. A list that
/// drops what scrolls out of it (`uniform_list`) forgets that an arrival was played: asked this
/// way, a picture scrolled back into view is simply there.
pub fn fresh(at: Option<&std::time::Instant>) -> bool {
    at.is_some_and(|at| at.elapsed() < std::time::Duration::from_millis(300 * slow()))
}

fn fade<E: IntoElement + Styled + 'static>(id: impl Into<ElementId>, what: E, from: f32, ms: u64) -> gpui::AnimationElement<E> {
    what.with_animation(id, lasting(ms), move |what, t| what.opacity(from + (1. - from) * t))
}

/// An arrival `ms` long, eased out. With `V5_SLOW=N` in the window's environment every one lasts
/// N times as long, to be seen on the stage, where a picture takes longer than one lasts.
fn lasting(ms: u64) -> Animation {
    Animation::new(std::time::Duration::from_millis(ms * slow())).with_easing(ease_out_quint())
}

fn slow() -> u64 {
    static SLOW: std::sync::OnceLock<u64> = std::sync::OnceLock::new();
    *SLOW.get_or_init(|| std::env::var("V5_SLOW").ok().and_then(|n| n.parse().ok()).filter(|n| *n > 0).unwrap_or(1))
}

/// An id for [`shows`] that names a thing by its text (a file's path), so a different one plays
/// again and the same one read again does not.
pub fn named(kind: &'static str, what: &str) -> ElementId {
    use std::hash::{Hash as _, Hasher as _};
    let mut hasher = std::collections::hash_map::DefaultHasher::new();
    what.hash(&mut hasher);
    ElementId::NamedInteger(kind.into(), hasher.finish())
}

fn arrives(id: impl Into<ElementId>, card: impl IntoElement, up: Option<gpui::Anchor>) -> Deferred {
    // Over its place at first, by 4 px: under it when it rises.
    let arriving = div().child(card).with_animation(id, lasting(120), move |card, t| {
        let by = px(-4. * (1. - t));
        if up.is_some() { card.opacity(t).mb(by) } else { card.opacity(t).mt(by) }
    });
    let anchored = match up {
        Some(corner) => anchored().anchor(corner),
        None => anchored(),
    };
    deferred(anchored.snap_to_window().child(arriving)).with_priority(1)
}

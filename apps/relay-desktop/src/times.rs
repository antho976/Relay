//! With `V5_TIMES` set in its environment: what each action of the person's took, a line each on
//! standard error for the press, every request it made and every frame it drew, stamped in
//! milliseconds of one clock. `scripts/actions.py` reads them. Unset, none of it is there.
use std::sync::OnceLock;
use std::time::Instant;

use gpui::{App, Div, InteractiveElement, ParentElement, Styled};

/// Whether the times are asked for, and the moment they are counted from.
fn began() -> Option<Instant> {
    static BEGAN: OnceLock<Option<Instant>> = OnceLock::new();
    *BEGAN.get_or_init(|| std::env::var_os("V5_TIMES").map(|_| Instant::now()))
}

pub fn asked() -> bool {
    began().is_some()
}

/// Milliseconds since the first line, for a line that tells how long something took.
pub fn now() -> f64 {
    began().map_or(0., |began| began.elapsed().as_secs_f64() * 1000.)
}

/// `@<when> <what>`.
pub fn say(what: impl FnOnce() -> String) {
    if asked() {
        eprintln!("@{:.2} {}", now(), what());
    }
}

thread_local! {
    /// When the frame being made began, on the window's thread.
    static BEGUN: std::cell::Cell<f64> = const { std::cell::Cell::new(0.) };
    /// What was said to be shown since the last press, and which file or design it was, if one.
    static SHOWN: std::cell::RefCell<Vec<(&'static str, String)>> = const { std::cell::RefCell::new(Vec::new()) };
}

/// A window begins a frame: how long its own thread takes over it is said when the frame is made
/// and handed to the graphics card, and what it took to lay out and paint, all the window's own
/// work, a line before (`drawn`, from [`presses`]).
pub fn frame(window: &'static str, cx: &mut App) {
    if asked() {
        let from = now();
        BEGUN.with(|begun| begun.set(from));
        cx.defer(move |_| say(|| format!("frame {window} {:.2}", now() - from)));
    }
}

/// A part of the window draws what it is there to show, and no longer its empty self: said once
/// after each press (`shown changes`), for the frame it is first in. `of` names a file or a design:
/// one that was there before the press is not said again.
pub fn shown(what: &'static str, of: &str) {
    if asked() && SHOWN.with_borrow_mut(|said| !said.iter().any(|(told, which)| *told == what && which == of) && {
        said.retain(|(told, _)| *told != what);
        said.push((what, of.to_string()));
        true
    }) {
        say(|| format!("shown {what}"));
    }
}

/// A window's outermost element says each press and key.
pub fn presses(root: Div) -> Div {
    if !asked() {
        return root;
    }
    root.capture_any_mouse_down(|event, _, _| {
        SHOWN.with_borrow_mut(|said| said.retain(|(_, of)| !of.is_empty()));
        say(|| format!("press {:.0},{:.0}", f32::from(event.position.x), f32::from(event.position.y)));
    })
        .capture_key_down(|event, _, _| say(|| format!("key {}", event.keystroke.key)))
        // Painted after everything else of the frame.
        .child(gpui::deferred(gpui::canvas(|_, _, _| {}, |_, _, _, _| say(|| format!("drawn {:.2}", now() - BEGUN.with(|begun| begun.get())))).size_0()).with_priority(usize::MAX))
}

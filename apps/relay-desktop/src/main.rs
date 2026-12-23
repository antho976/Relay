//! Relay v5's window (docs/V5.md): one page, every kind of work a chat.
//!
//! It links no engine code. The engine is the one Relay runs; this talks to its socket (`link`)
//! and draws what `relay_chat` says a chat shows.
mod canvas;
mod cards;
mod changes;
mod chart;
mod colours;
mod agents;
mod attach;
mod chat;
mod design;
mod fields;
mod groups;
mod files;
mod icons;
mod kept;
mod kinds;
mod lazy;
mod library;
mod link;
mod meters;
mod model;
mod notes;
mod pages;
mod panel;
mod player;
mod project;
mod kits;
mod settings;
mod shell;
mod solids;
mod tell;
mod mirror;
mod terminal;
mod theme;
mod times;
mod viewport;

use gpui::{App, Bounds, WindowBounds, WindowDecorations, WindowOptions, prelude::*, px, size};
use std::borrow::Cow;

fn main() {
    // glibc gives every thread that allocates an arena of its own and keeps what is freed in it.
    // An answer parsed on a background thread (a 2,173-layer design is some megabytes of JSON)
    // then stays held on each thread that ever parsed one: 150 MiB became 248 after fifteen
    // reads, and closing the panel gave none back. With one arena it levels at 165 and goes back
    // to 140 (docs/perf/V5-DESIGN-2026-12-16.md). Before any other thread exists.
    #[cfg(target_env = "gnu")]
    unsafe {
        libc::mallopt(libc::M_ARENA_MAX, 1);
    }
    times::say(|| "start".into());
    gpui_platform::application().with_assets(icons::Assets).run(|cx: &mut App| {
        // The faces the design is drawn in, carried so the window reads the same on any machine.
        let _ = cx.text_system().add_fonts(vec![
            Cow::Borrowed(include_bytes!("../assets/fonts/geist-latin-400-normal.ttf").as_slice()),
            Cow::Borrowed(include_bytes!("../assets/fonts/geist-latin-500-normal.ttf").as_slice()),
            Cow::Borrowed(include_bytes!("../assets/fonts/geist-latin-600-normal.ttf").as_slice()),
            Cow::Borrowed(include_bytes!("../assets/fonts/geist-mono-latin-400-normal.ttf").as_slice()),
            Cow::Borrowed(include_bytes!("../assets/fonts/geist-mono-latin-500-normal.ttf").as_slice()),
        ]);
        gpui_component::init(cx);
        theme::apply(cx);
        terminal::init(cx);
        mirror::init(cx);
        // The program quits: what Notes was storing as its windows closed gets there (GPUI waits
        // 200 ms at most).
        cx.on_app_quit(notes::Writing::done).detach();
        let bounds = Bounds::centered(None, size(px(1280.), px(820.)), cx);
        // A test's compositor is the window's own: it fills it, so a picture of one is the other.
        let maximized = std::env::var("RELAY_DESKTOP_WINDOW").is_ok_and(|how| how == "maximized");
        let options = WindowOptions {
            window_bounds: Some(if maximized { WindowBounds::Maximized(bounds) } else { WindowBounds::Windowed(bounds) }),
            window_min_size: Some(size(px(560.), px(420.))),
            window_decorations: Some(WindowDecorations::Client),
            app_id: Some("relay-desktop".into()),
            ..Default::default()
        };
        cx.open_window(options, |window, cx| {
            // The window Relay is: closed, the program ends, whatever terminals have their own.
            let main = window.window_handle().window_id();
            cx.on_window_closed(move |cx, closed| {
                if closed == main {
                    cx.quit();
                }
            }).detach();
            let shell = cx.new(|cx| shell::Shell::new(window, cx));
            cx.new(|cx| gpui_component::Root::new(shell, window, cx))
        }).detach_and_log_err(cx);
    });
}

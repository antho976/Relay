//! A clip, picture or sound an agent wants the person to look at (`ask.review`), or versions to
//! pick from (`ask.pick`), in a window of its own: it opens as large as the clip wants and can sit
//! on another screen while the agents' terminals stay where they are.

mod notes;
mod pick;
mod player;
mod timeline;

use crate::app::{label, Ui};
use gtk::prelude::*;
use gtk4 as gtk;
use serde_json::{json, Value};
use std::cell::RefCell;
use std::rc::Rc;

thread_local! {
    static WINDOWS: RefCell<Vec<(i64, gtk::Window)>> = const { RefCell::new(Vec::new()) };
}

/// `0:36.8`, as the agent is told it.
fn clock(ms: f64) -> String {
    let tenths = (ms.max(0.0) / 100.0).floor() as u64;
    format!("{}:{:02}.{}", tenths / 600, tenths / 10 % 60, tenths % 10)
}

/// Show question `id`, or bring its window forward.
pub fn open(ui: &Rc<Ui>, id: i64) {
    if let Some(window) = window(id) {
        return window.present();
    }
    let ui = ui.clone();
    glib::spawn_future_local(async move {
        let ask = match ui.call("ask.get", json!({"ask_id": id})).await {
            Ok(ask) => ask,
            Err(e) => return ui.show_error(&format!("Could not open it: {e}")),
        };
        if ask["state"] != "open" {
            return ui.show_info("That one has been answered or taken back.");
        }
        // Pressed twice while it was read.
        if let Some(window) = window(id) {
            return window.present();
        }
        let built = match ask["kind"].as_str() {
            Some("review") => notes::build(&ui, &ask),
            Some("pick") => pick::build(&ui, &ask),
            _ => return,
        };
        let (body, keys) = match built {
            Ok(built) => built,
            Err(e) => return ui.show_error(&e),
        };
        let window = gtk::Window::builder()
            .application(&ui.window.application().expect("the app owns the main window"))
            .title(format!("{} — Relay", ask["title"].as_str().unwrap_or("Review")))
            .default_width(1328)
            .default_height(if ask["clips"][0]["media"] == "sound" { 460 } else { 888 })
            .build();
        window.add_css_class("review-window");
        let root = gtk::Box::new(gtk::Orientation::Vertical, 0);
        root.append(&chrome(&window, if ask["kind"] == "pick" { "Pick one" } else { "Review" }));
        root.append(&body);
        let titlebar = gtk::Box::new(gtk::Orientation::Horizontal, 0);
        titlebar.set_visible(false);
        window.set_titlebar(Some(&titlebar));
        window.set_child(Some(&root));
        let press = gtk::EventControllerKey::new();
        press.set_propagation_phase(gtk::PropagationPhase::Capture);
        let of = window.downgrade();
        press.connect_key_pressed(move |_, key, _, held| {
            let typing = of.upgrade().and_then(|w| gtk::prelude::RootExt::focus(&w)).is_some_and(|f| f.is::<gtk::Text>() || f.is::<gtk::TextView>());
            keys(key, held, typing)
        });
        window.add_controller(press);
        window.connect_close_request(move |_| {
            WINDOWS.with(|w| w.borrow_mut().retain(|(of, _)| *of != id));
            glib::Propagation::Proceed
        });
        WINDOWS.with(|w| w.borrow_mut().push((id, window.clone())));
        window.present();
    });
}

/// What a window does with a key: the key, what is held with it, and whether words are being typed.
type Keys = Box<dyn Fn(gtk::gdk::Key, gtk::gdk::ModifierType, bool) -> glib::Propagation>;

fn window(id: i64) -> Option<gtk::Window> {
    WINDOWS.with(|w| w.borrow().iter().find(|(of, _)| *of == id).map(|(_, w)| w.clone()))
}

/// The review window open now, for the smoke captures.
pub fn shown() -> Option<gtk::Window> {
    WINDOWS.with(|w| w.borrow().first().map(|(_, w)| w.clone()))
}

/// `ask.changed`: one answered on the phone, or taken back by its agent, has nothing left to show.
pub fn changed(ui: &Ui, payload: &Value) {
    if payload["state"] == "open" { return }
    let Some((id, window)) = payload["ask_id"].as_i64().and_then(|id| Some((id, window(id)?))) else { return };
    notes::forget(id);
    if payload["state"] == "withdrawn" {
        ui.show_info(&format!("{} took its question back.", payload["session"].as_str().unwrap_or("The agent")));
    }
    window.close();
}

/// The main window is closing.
pub fn close_all() {
    for (_, window) in WINDOWS.with(|w| std::mem::take(&mut *w.borrow_mut())) {
        window.destroy();
    }
}

/// The compact bar the Notes and Design windows wear.
fn chrome(window: &gtk::Window, title: &str) -> gtk::WindowHandle {
    let bar = gtk::CenterBox::new();
    bar.add_css_class("notes-chrome");
    let mark = crate::icons::image("film", 14);
    mark.add_css_class("notes-chrome-mark");
    bar.set_start_widget(Some(&mark));
    bar.set_center_widget(Some(&label(title, "notes-heading")));
    let controls = gtk::Box::new(gtk::Orientation::Horizontal, 0);
    controls.add_css_class("notes-chrome-controls");
    for (icon, hint) in [("minimize", "Minimize"), ("maximize", "Maximize"), ("close", "Close")] {
        let key = crate::app::icon_button(icon, hint);
        key.set_focus_on_click(false);
        if icon == "close" { key.add_css_class("notes-window-close"); }
        let of = window.downgrade();
        key.connect_clicked(move |_| {
            let Some(window) = of.upgrade() else { return };
            match icon {
                "minimize" => window.minimize(),
                "maximize" if window.is_maximized() => window.unmaximize(),
                "maximize" => window.maximize(),
                _ => window.close(),
            }
        });
        controls.append(&key);
    }
    bar.set_end_widget(Some(&controls));
    let handle = gtk::WindowHandle::new();
    handle.set_child(Some(&bar));
    handle
}

/// A key of the bar under a clip: it never takes the keyboard from the clip.
fn tool(icon: &str, hint: &str) -> gtk::Button {
    let key = crate::app::icon_button(icon, hint);
    key.set_focus_on_click(false);
    key
}

/// `key` shows `icon`, named `hint`.
fn redraw(key: &gtk::Button, icon: &str, hint: &str) {
    if key.tooltip_text().as_deref() == Some(hint) { return }
    key.set_child(Some(&crate::icons::image(icon, 16)));
    key.set_tooltip_text(Some(hint));
    key.update_property(&[gtk::accessible::Property::Label(hint)]);
}

/// Send `answer` and close the window; refused, say why on `problem` and let `keys` be pressed again.
fn send(ui: &Rc<Ui>, id: i64, mut answer: Value, problem: &gtk::Label, keys: &gtk::Box) {
    answer["ask_id"] = json!(id);
    keys.set_sensitive(false);
    let (ui, problem, keys) = (ui.clone(), problem.clone(), keys.clone());
    problem.set_text("");
    glib::spawn_future_local(async move {
        match ui.call("ask.answer", answer).await {
            Ok(ask) => {
                notes::forget(id);
                ui.show_info(&format!("Sent to {}.", ask["session"].as_str().unwrap_or("the agent")));
                if let Some(window) = window(id) { window.close(); }
            }
            Err(e) => {
                problem.set_text(&e.to_string());
                keys.set_sensitive(true);
            }
        }
    });
}

#[cfg(test)]
mod tests {
    #[test]
    fn a_moment_reads_as_the_agent_is_told_it() {
        assert_eq!((super::clock(36_849.0), super::clock(263_000.0)), ("0:36.8".into(), "4:23.0".into()));
    }
}

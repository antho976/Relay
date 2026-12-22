//! The status bar's gaming key: a switch for gaming mode, how long it lasts, a choice to let it
//! turn itself on while a game runs, what it is doing now, and who runs or waits to run something
//! large on the machine. The engine does the capping (`relay_core::gaming`) and gives out the
//! turns (`relay_core::turns`); this reads `app.status.gaming` and `machine.turns` on connect,
//! their events after, and writes `settings: performance.gaming.*`.
use super::*;

struct Key {
    button: gtk::MenuButton,
    caption: gtk::Label,
    what: gtk::Label,
    switch: gtk::Switch,
    auto: gtk::CheckButton,
    state: gtk::Label,
    hours: Vec<(i32, gtk::Button)>,
    turns: gtk::Box,
    /// Set while `render` moves the controls, so their handlers do not write the value back.
    rendering: Cell<bool>,
}

thread_local! {
    static KEY: RefCell<Option<Rc<Key>>> = const { RefCell::new(None) };
}

fn key() -> Option<Rc<Key>> {
    KEY.with(|k| k.borrow().clone())
}

/// The key for the status bar, built once.
pub(super) fn build() -> gtk::MenuButton {
    let button = gtk::MenuButton::new();
    button.set_widget_name("status-gaming");
    button.add_css_class("quiet");
    // Flat like the bar's other keys: a menu button keeps its frame on an inner `button`.
    button.set_has_frame(false);
    button.set_tooltip_text(Some("Gaming mode"));
    button.update_property(&[gtk::accessible::Property::Label("Gaming mode")]);
    let content = gtk::Box::new(gtk::Orientation::Horizontal, 6);
    content.append(&crate::icons::image("gamepad", 12));
    let caption = label("Gaming", "mono");
    caption.set_visible(false);
    content.append(&caption);
    button.set_child(Some(&content));

    let body = gtk::Box::new(gtk::Orientation::Vertical, 10);
    body.add_css_class("gaming-sheet");
    let head = gtk::Box::new(gtk::Orientation::Horizontal, 12);
    let title = label("Gaming mode", "gaming-title");
    title.set_hexpand(true);
    let switch = gtk::Switch::new();
    switch.set_valign(gtk::Align::Center);
    switch.update_property(&[gtk::accessible::Property::Label("Gaming mode")]);
    head.append(&title);
    head.append(&switch);
    body.append(&head);
    let what = label("", "gaming-note");
    what.set_wrap(true);
    what.set_max_width_chars(42);
    body.append(&what);
    let after = gtk::Box::new(gtk::Orientation::Horizontal, 6);
    let after_label = label("Off by itself after", "gaming-turn-what");
    after_label.set_hexpand(true);
    after_label.set_xalign(0.);
    after.append(&after_label);
    let hours = [1, 2, 4].map(|n| {
        let key = gtk::Button::with_label(&format!("{n} h"));
        key.add_css_class("gaming-hours");
        key.update_property(&[gtk::accessible::Property::Label(&format!("Gaming mode for {n} hour{}", if n == 1 { "" } else { "s" }))]);
        after.append(&key);
        (n, key)
    });
    body.append(&after);
    let auto = gtk::CheckButton::with_label("Turn on by itself while a game runs");
    body.append(&auto);
    let state = label("", "gaming-state");
    state.set_wrap(true);
    state.set_max_width_chars(42);
    body.append(&state);
    let turns = gtk::Box::new(gtk::Orientation::Vertical, 4);
    turns.add_css_class("gaming-turns");
    turns.set_visible(false);
    body.append(&turns);
    let popover = gtk::Popover::new();
    popover.add_css_class("gaming-popover");
    popover.set_child(Some(&body));
    button.set_popover(Some(&popover));

    let key = Rc::new(Key { button: button.clone(), caption, what, switch, auto, state, hours: hours.to_vec(), turns, rendering: Cell::new(false) });
    KEY.with(|k| *k.borrow_mut() = Some(key));
    render(&json!({"threads": 2}));
    button
}

/// Writes a change of the switch or the choice to the engine's settings.
pub(super) fn wire(ui: &Rc<Ui>) {
    let Some(key) = key() else { return };
    let weak = Rc::downgrade(ui);
    let k = key.clone();
    key.switch.connect_state_set(move |_, on| {
        if !k.rendering.get() {
            if let Some(ui) = weak.upgrade() {
                ui.set_gaming(vec![("performance.gaming.on", json!(on))]);
            }
        }
        glib::Propagation::Proceed
    });
    for (hours, button) in &key.hours {
        let (weak, hours) = (Rc::downgrade(ui), *hours);
        button.connect_clicked(move |_| {
            let until = glib::DateTime::now_utc().and_then(|now| now.add_hours(hours)).and_then(|at| at.format_iso8601());
            if let (Some(ui), Ok(until)) = (weak.upgrade(), until) {
                // The switch first: turning it on forgets an earlier time.
                ui.set_gaming(vec![("performance.gaming.on", json!(true)), ("performance.gaming.until", json!(until.as_str()))]);
            }
        });
    }
    let weak = Rc::downgrade(ui);
    let k = key.clone();
    key.auto.connect_toggled(move |check| {
        if !k.rendering.get() {
            if let Some(ui) = weak.upgrade() {
                ui.set_gaming(vec![("performance.gaming.auto", json!(check.is_active()))]);
            }
        }
    });
}

/// An RFC 3339 moment as the person's clock shows it.
fn clock(at: &str) -> Option<String> {
    let at = glib::DateTime::from_iso8601(at, None).ok()?.to_local().ok()?;
    Some(at.format("%H:%M").ok()?.to_string())
}

/// Who runs something large, then who waits: a name, what it is, and where it stands.
pub(super) fn render_turns(turns: &Value) {
    let Some(key) = key() else { return };
    clear(&key.turns);
    let all = rows(turns, "turns");
    for turn in all.iter().take(6) {
        let row = gtk::Box::new(gtk::Orientation::Horizontal, 6);
        row.append(&label(turn["session"].as_str().unwrap_or("You"), "gaming-turn-name"));
        let what = label(text(turn, "what"), "gaming-turn-what");
        what.set_ellipsize(gtk::pango::EllipsizeMode::End);
        what.set_hexpand(true);
        what.set_xalign(0.);
        row.append(&what);
        let waits = text(turn, "state") == "waiting";
        row.append(&label(if waits { "waiting" } else { "running" }, if waits { "gaming-turn-waits" } else { "gaming-turn-runs" }));
        if let Some(why) = turn["why"].as_str().filter(|why| !why.is_empty()) {
            let mut why = why.to_owned();
            if let Some(first) = why.get_mut(0..1) {
                first.make_ascii_uppercase();
            }
            row.set_tooltip_text(Some(&why));
        }
        key.turns.append(&row);
    }
    if all.len() > 6 {
        key.turns.append(&label(&format!("and {} more", all.len() - 6), "gaming-turn-what"));
    }
    key.turns.set_visible(!all.is_empty());
}

/// Show a `GamingStatus` (`app.status.gaming`, or a `gaming.changed` payload).
pub(super) fn render(status: &Value) {
    let Some(key) = key() else { return };
    let supported = status["supported"].as_bool().unwrap_or(false);
    let on = status["on"].as_bool().unwrap_or(false);
    let auto = status["auto"].as_bool().unwrap_or(false);
    let active = status["active"].as_bool().unwrap_or(false);
    let threads = status["threads"].as_u64().unwrap_or(2);
    key.rendering.set(true);
    key.switch.set_active(on);
    key.switch.set_state(on);
    key.auto.set_active(auto);
    key.switch.set_sensitive(supported);
    key.auto.set_sensitive(supported);
    key.rendering.set(false);
    key.caption.set_visible(active);
    if active {
        key.button.add_css_class("gaming-active");
    } else {
        key.button.remove_css_class("gaming-active");
    }
    let plural = if threads == 1 { "" } else { "s" };
    key.what.set_text(&format!("While it is on, agents and everything they run, builds included, share {threads} CPU thread{plural}, and nothing large starts until you are done. Relay itself stays fast."));
    for (_, hours) in &key.hours {
        hours.set_sensitive(supported);
    }
    let until = status["until"].as_str().and_then(clock);
    let text = match (supported, active, status["game"].as_str()) {
        (false, _, _) => "Not available here: gaming mode needs a systemd user session.".to_string(),
        (true, true, Some(game)) if !on => format!("On while {game} runs. Agents are capped at {threads} thread{plural}."),
        (true, true, _) => match until {
            Some(until) => format!("On until {until}. Agents are capped at {threads} thread{plural}."),
            None => format!("On. Agents are capped at {threads} thread{plural}."),
        },
        (true, false, _) if auto => "Off. Watching for a game to start.".to_string(),
        (true, false, _) => "Off.".to_string(),
    };
    key.state.set_text(&text);
    key.button.set_tooltip_text(Some(if active { "Gaming mode is on" } else { "Gaming mode" }));
}

impl Ui {
    /// Read gaming mode's state (on connect; events keep it current after).
    pub(super) fn refresh_gaming(self: &Rc<Self>) {
        if self.client.borrow().is_none() {
            return;
        }
        let ui = self.clone();
        glib::spawn_future_local(async move {
            if let Ok(status) = ui.call("app.status", json!({})).await {
                render(&status["gaming"]);
            }
            if let Ok(turns) = ui.call("machine.turns", json!({})).await {
                render_turns(&turns);
            }
        });
    }

    fn set_gaming(self: &Rc<Self>, changes: Vec<(&'static str, Value)>) {
        let ui = self.clone();
        glib::spawn_future_local(async move {
            for (path, value) in changes {
                if let Err(e) = ui.call("settings.set", json!({"path": path, "value": value})).await {
                    ui.show_error(&e.to_string());
                    return ui.refresh_gaming();
                }
            }
        });
    }
}

#[cfg(test)]
mod tests {
    #[test]
    fn a_moment_reads_as_a_clock_and_nonsense_as_nothing() {
        let read = super::clock("2026-12-14T20:05:00Z").unwrap();
        assert!(read.len() == 5 && read.ends_with(":05") || read.contains(':'), "{read}");
        assert_eq!(super::clock("tonight"), None);
    }
}

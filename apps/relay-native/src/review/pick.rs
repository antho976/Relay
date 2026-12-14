//! Pick one of several versions (design 54, P1 and P2): they play together, so two can be told
//! apart at the same moment, and one can be made large without losing it.

use super::player::Player;
use super::timeline::Timeline;
use super::{clock, redraw, send, tool, Keys};
use crate::app::{button, label, rows, text, Ui};
use gtk::gdk::{Key, ModifierType};
use gtk::prelude::*;
use gtk4 as gtk;
use serde_json::{json, Value};
use std::cell::Cell;
use std::rc::Rc;

struct Tile {
    root: gtk::Box,
    frame: gtk::Widget,
    check: gtk::Widget,
    large: Option<gtk::Button>,
    name: String,
    label: gtk::Label,
    player: Option<Rc<Player>>,
}

struct Pick {
    ui: std::rc::Weak<Ui>,
    id: i64,
    sounds: bool,
    tiles: Vec<Tile>,
    /// The one whose end is everyone's: the longest.
    leader: Option<Rc<Player>>,
    chosen: Cell<Option<usize>>,
    large: Cell<bool>,
    muted: Cell<bool>,
    playing: Cell<bool>,
    started: Cell<bool>,
    line: Rc<Timeline>,
    time: gtk::Label,
    play: gtk::Button,
    sound: gtk::Button,
    pick: gtk::Button,
    why: gtk::Entry,
    problem: gtk::Label,
    keys: gtk::Box,
}

pub(super) fn build(ui: &Rc<Ui>, ask: &Value) -> Result<(gtk::Widget, Keys), String> {
    let clips = rows(ask, "clips");
    let media = clips.first().map_or("", |c| text(c, "media")).to_string();
    let sounds = media == "sound";
    let root = gtk::Box::new(gtk::Orientation::Vertical, 12);
    root.add_css_class("review");
    let head = gtk::Box::new(gtk::Orientation::Vertical, 2);
    let title = label(text(ask, "title"), "review-question");
    title.set_wrap(true);
    head.append(&title);
    let how = if media == "picture" { "" } else if sounds { " Switching keeps the moment." } else { " They play together, at the same moment." };
    let said = match text(ask, "detail") {
        "" => format!("{} made {}.{how}", text(ask, "session"), count(clips.len())),
        detail => format!("{}: {detail}", text(ask, "session")),
    };
    let said = label(&said, "review-detail");
    said.set_wrap(true);
    head.append(&said);
    root.append(&head);

    let grid = gtk::Grid::builder().column_spacing(16).row_spacing(12).column_homogeneous(true).row_homogeneous(true).vexpand(true).build();
    let columns = if sounds { 1 } else if clips.len() > 4 { 3 } else { 2 };
    let mut tiles = Vec::new();
    for (n, clip) in clips.iter().enumerate() {
        let number = |name: &str| clip[name].as_f64().unwrap_or(0.0);
        let player = match media.as_str() {
            "picture" => None,
            _ => Some(Player::open(text(clip, "path"), number("seconds") * 1000.0, number("fps"), sounds)?),
        };
        if let Some(player) = &player { player.set_muted(true); }
        let name = match text(clip, "label") { "" => format!("number {}", n + 1), name => name.to_string() };
        let layers = gtk::Overlay::new();
        layers.add_css_class("review-version");
        layers.set_overflow(gtk::Overflow::Hidden);
        let check = gtk::Box::new(gtk::Orientation::Horizontal, 0);
        check.add_css_class("review-check");
        check.append(&crate::icons::image("check", 14));
        check.set_halign(gtk::Align::End);
        check.set_valign(gtk::Align::Start);
        check.set_visible(false);
        check.set_can_target(false);
        let root = gtk::Box::new(gtk::Orientation::Vertical, 6);
        let mut large = None;
        let frame: gtk::Widget = if sounds {
            let row = gtk::Box::new(gtk::Orientation::Horizontal, 12);
            row.add_css_class("review-sound");
            row.append(&crate::icons::image("volume", 18));
            let name = label(&name, "review-said");
            name.set_hexpand(true);
            row.append(&name);
            row.append(&label(&clock(number("seconds") * 1000.0), "review-time"));
            // Room for the check, which comes over the corner.
            row.set_margin_end(40);
            check.set_valign(gtk::Align::Center);
            layers.set_child(Some(&row));
            layers.add_overlay(&check);
            layers.clone().upcast()
        } else {
            let picture = player.as_ref().map(|p| p.picture.clone()).unwrap_or_else(|| {
                let picture = gtk::Picture::for_filename(text(clip, "path"));
                picture.set_content_fit(gtk::ContentFit::Fill);
                picture
            });
            picture.set_alternative_text(Some(&name));
            layers.set_child(Some(&picture));
            layers.add_overlay(&check);
            let key = tool("expand", "Make it large (F)");
            key.add_css_class("review-large");
            key.set_halign(gtk::Align::End);
            key.set_valign(gtk::Align::End);
            layers.add_overlay(&key);
            large = Some(key);
            let shape = gtk::AspectFrame::new(0.5, 0.5, (number("width") / number("height").max(1.0)).max(0.05) as f32, false);
            shape.set_child(Some(&layers));
            shape.set_vexpand(true);
            shape.upcast()
        };
        root.append(&frame);
        let called = label(&format!("{}  {name}", n + 1), "review-name");
        called.set_xalign(0.5);
        called.set_ellipsize(gtk::pango::EllipsizeMode::End);
        if !sounds { root.append(&called); }
        grid.attach(&root, n as i32 % columns, n as i32 / columns, 1, 1);
        tiles.push(Tile { root, frame: layers.upcast(), check: check.upcast(), large, name, label: called, player });
    }
    if sounds {
        grid.set_vexpand(false);
        grid.set_row_homogeneous(false);
    }
    root.append(&grid);

    let line = Timeline::new(false);
    line.area.set_visible(media != "picture");
    if sounds { line.area.set_vexpand(true); line.area.set_valign(gtk::Align::End); }
    root.append(&line.area);
    let problem = label("", "review-problem");
    problem.set_wrap(true);
    problem.set_visible(false);
    problem.connect_label_notify(|l| l.set_visible(!l.text().is_empty()));
    root.append(&problem);
    let bar = gtk::Box::new(gtk::Orientation::Horizontal, 12);
    bar.add_css_class("review-bar");
    let start = gtk::Box::new(gtk::Orientation::Horizontal, 2);
    let play = tool("play", "Play (space)");
    let sound = tool("muted", "Sound on (M)");
    let time = label("", "review-time");
    time.add_css_class("review-now");
    if media != "picture" {
        start.append(&play);
        if !sounds { start.append(&sound); }
        start.append(&time);
        bar.append(&start);
    }
    let why = gtk::Entry::builder().placeholder_text("Why this one? (you can leave it empty)").hexpand(true).build();
    bar.append(&why);
    let keys = gtk::Box::new(gtk::Orientation::Horizontal, 8);
    let none = button("None of these", "");
    let pick = button("Pick one", "primary");
    keys.append(&none);
    keys.append(&pick);
    bar.append(&keys);
    root.append(&bar);

    let leader = tiles.iter().filter_map(|t| t.player.clone()).max_by(|a, b| a.length.total_cmp(&b.length));
    let this = Rc::new(Pick {
        ui: Rc::downgrade(ui), id: ask["id"].as_i64().unwrap_or(0), sounds, tiles, leader, chosen: Cell::default(), large: Cell::default(), muted: Cell::new(!sounds),
        playing: Cell::default(), started: Cell::default(), line, time, play, sound, pick, why, problem, keys,
    });
    for (n, tile) in this.tiles.iter().enumerate() {
        let press = gtk::GestureClick::new();
        let of = Rc::downgrade(&this);
        press.connect_released(move |_, _, _, _| if let Some(pick) = of.upgrade() { pick.choose(n) });
        tile.frame.add_controller(press);
        if let Some(key) = &tile.large {
            let of = Rc::downgrade(&this);
            key.connect_clicked(move |_| if let Some(pick) = of.upgrade() {
                pick.choose(n);
                pick.grow(!pick.large.get());
            });
        }
        if let Some(player) = &tile.player {
            let of = Rc::downgrade(&this);
            player.connect_changed(move || if let Some(pick) = of.upgrade() { pick.moved() });
            let of = Rc::downgrade(&this);
            let leads = this.leader.as_ref().is_some_and(|l| Rc::ptr_eq(l, player));
            // A shorter one waits on its last frame for the rest.
            player.connect_ended(move || if let Some(pick) = of.upgrade().filter(|_| leads) { pick.to(0.0) });
        }
    }
    let on_click = |key: &gtk::Button, f: fn(&Rc<Pick>)| {
        let of = Rc::downgrade(&this);
        key.connect_clicked(move |_| if let Some(pick) = of.upgrade() { f(&pick) });
    };
    on_click(&this.play, |p| p.run(!p.playing.get()));
    on_click(&this.sound, |p| p.mute(!p.muted.get()));
    on_click(&none, |p| p.answer(json!({"yes": false})));
    on_click(&this.pick, |p| p.picked());
    let of = Rc::downgrade(&this);
    this.why.connect_activate(move |_| if let Some(pick) = of.upgrade() { pick.picked() });
    let of = Rc::downgrade(&this);
    this.line.connect_seek(move |share| if let Some(pick) = of.upgrade() { pick.to(share * pick.length()) });
    let of = Rc::downgrade(&this);
    root.connect_unmap(move |_| if let Some(pick) = of.upgrade() { pick.run(false) });
    this.redraw();
    this.moved();
    let of = this.clone();
    let keys: Keys = Box::new(move |key, held, typing| of.key(key, held, typing));
    Ok((root.upcast(), keys))
}

fn count(n: usize) -> String {
    ["none", "one", "two", "three", "four", "five", "six"].get(n).map_or_else(|| n.to_string(), |n| n.to_string())
}

impl Pick {
    fn length(&self) -> f64 { self.leader.as_ref().map_or(0.0, |l| l.length) }
    fn players(&self) -> impl Iterator<Item = &Rc<Player>> { self.tiles.iter().filter_map(|t| t.player.as_ref()) }

    /// All of them at `at`, going on if they were.
    fn to(&self, at: f64) {
        for player in self.players() {
            // One that already ended stays there when the moment is past it.
            player.seek(at);
        }
    }

    fn run(&self, on: bool) {
        self.playing.set(on);
        if on { self.started.set(true); }
        let at = self.leader.as_ref().map_or(0.0, |l| l.at());
        for player in self.players() {
            if on { player.play() } else { player.pause() }
        }
        // Each stopped when it heard it: back to one moment, so they can be compared.
        if !on && self.started.get() { self.to(at); }
        self.moved();
    }

    fn choose(&self, n: usize) {
        if n >= self.tiles.len() { return }
        self.chosen.set(Some(n));
        self.redraw();
        // A voice is judged from its first word the first time, and where it was after that.
        if self.sounds && !self.started.get() { self.run(true); }
    }

    fn grow(&self, large: bool) {
        self.large.set(large);
        self.redraw();
    }

    fn mute(&self, muted: bool) {
        self.muted.set(muted);
        self.redraw();
    }

    fn redraw(&self) {
        let chosen = self.chosen.get();
        let large = self.large.get() && chosen.is_some();
        for (n, tile) in self.tiles.iter().enumerate() {
            let this = chosen == Some(n);
            tile.root.set_visible(!large || this);
            tile.check.set_visible(this);
            for part in [&tile.frame, tile.label.upcast_ref()] {
                if this { part.add_css_class("selected") } else { part.remove_css_class("selected") }
            }
            if let Some(key) = &tile.large {
                if large { redraw(key, "shrink", "Show all of them (F)") } else { redraw(key, "expand", "Make it large (F)") }
            }
            // Only the one chosen is heard: several at once are noise.
            if let Some(player) = &tile.player {
                let silent = self.muted.get() || !this;
                if player.is_muted() != silent { player.set_muted(silent); }
            }
        }
        if self.muted.get() { redraw(&self.sound, "muted", "Sound on (M)") } else { redraw(&self.sound, "volume", "Mute (M)") }
        self.pick.set_sensitive(chosen.is_some());
        self.pick.set_label(&chosen.map_or("Pick one".to_string(), |n| format!("Pick {}", short(&self.tiles[n].name))));
    }

    fn moved(&self) {
        // Shown and running once every first frame is there, so they start as one.
        if !self.started.get() && !self.sounds && self.leader.is_some() && std::env::var_os("RELAY_NATIVE_SCREENSHOT").is_none() && self.players().all(|p| p.is_ready()) {
            return self.run(true);
        }
        let Some(leader) = &self.leader else { return };
        self.line.set_at(leader.at() / leader.length.max(1.0));
        let time = format!("{} / {}", clock(leader.at()), clock(leader.length));
        if self.time.text() != time { self.time.set_text(&time); }
        if self.playing.get() { redraw(&self.play, "pause", "Pause (space)") } else { redraw(&self.play, "play", "Play (space)") }
        for player in self.players() {
            if let Some(why) = player.failed.borrow().as_ref() { self.problem.set_text(why); }
        }
    }

    fn picked(&self) {
        if let Some(n) = self.chosen.get() { self.answer(json!({"choice": n + 1})); }
    }

    fn answer(&self, mut answer: Value) {
        let why = self.why.text();
        if !why.trim().is_empty() { answer["note"] = json!(why.trim()); }
        if let Some(ui) = self.ui.upgrade() { send(&ui, self.id, answer, &self.problem, &self.keys); }
    }

    fn key(&self, key: Key, held: ModifierType, typing: bool) -> glib::Propagation {
        if typing && key != Key::Escape || held.intersects(ModifierType::CONTROL_MASK | ModifierType::ALT_MASK) { return glib::Propagation::Proceed }
        let last = self.tiles.len() - 1;
        let chosen = self.chosen.get();
        match key {
            Key::space => self.run(!self.playing.get()),
            Key::m | Key::M if !self.sounds => self.mute(!self.muted.get()),
            Key::f | Key::F if !self.sounds => {
                if chosen.is_none() { self.choose(0); }
                self.grow(!self.large.get());
            }
            Key::Left | Key::Up => self.choose(chosen.map_or(0, |n| n.checked_sub(1).unwrap_or(last))),
            Key::Right | Key::Down => self.choose(chosen.map_or(0, |n| if n == last { 0 } else { n + 1 })),
            Key::Return | Key::KP_Enter if chosen.is_some() => self.picked(),
            Key::Escape if typing => { self.play.grab_focus(); }
            Key::Escape if self.large.get() => self.grow(false),
            _ => match key.to_unicode().and_then(|c| c.to_digit(10)) {
                Some(n @ 1..) if n as usize <= self.tiles.len() => self.choose(n as usize - 1),
                _ => return glib::Propagation::Proceed,
            },
        }
        glib::Propagation::Stop
    }
}

/// A version's name as it fits on a key.
fn short(name: &str) -> String {
    match name.char_indices().nth(24) {
        Some((at, _)) => format!("{}…", name[..at].trim_end()),
        None => name.to_string(),
    }
}

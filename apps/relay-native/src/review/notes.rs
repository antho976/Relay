//! Notes on one clip: press the picture, or draw on it, and write there (design 54, B).

use super::player::Player;
use super::timeline::{pin, Timeline};
use super::{clock, redraw, send, tool, Keys};
use crate::app::{button, clear, label, text, Ui};
use gtk::gdk::{Key, ModifierType};
use gtk::prelude::*;
use gtk4 as gtk;
use serde_json::{json, Value};
use std::cell::{Cell, RefCell};
use std::collections::HashMap;
use std::rc::Rc;

/// The width of the box a note is written in.
const BOX: i32 = 300;

#[derive(Debug, Clone, Default, PartialEq)]
struct Draft {
    text: String,
    /// Milliseconds; none on a picture.
    at: Option<f64>,
    /// Shares of the picture's width and height.
    spot: Option<[f64; 2]>,
    strokes: Vec<Vec<[f64; 2]>>,
}

impl Draft {
    /// Nothing worth sending: a press on the picture that no word followed.
    fn is_empty(&self) -> bool { self.text.trim().is_empty() && self.strokes.is_empty() }
    fn value(&self) -> Value {
        json!({"text": self.text.trim(), "at_ms": self.at, "spot": self.spot, "strokes": self.strokes})
    }
    /// The corners of what is marked.
    fn bounds(&self) -> Option<[f64; 4]> {
        let mut points = self.strokes.iter().flatten().chain(&self.spot).peekable();
        points.peek()?;
        Some(points.fold([f64::MAX, f64::MAX, f64::MIN, f64::MIN], |b, [x, y]| [b[0].min(*x), b[1].min(*y), b[2].max(*x), b[3].max(*y)]))
    }
}

thread_local! {
    /// Notes not sent yet, by question: closing the window to think does not lose them.
    static KEPT: RefCell<HashMap<i64, Vec<Draft>>> = RefCell::default();
}

pub(super) fn forget(id: i64) {
    KEPT.with(|k| k.borrow_mut().remove(&id));
}

struct Review {
    ui: std::rc::Weak<Ui>,
    id: i64,
    player: Option<Rc<Player>>,
    /// In the clip's order; a pin's number is its place here.
    notes: RefCell<Vec<Draft>>,
    open: Cell<Option<usize>>,
    /// The stroke being drawn.
    stroke: RefCell<Vec<[f64; 2]>>,
    before: RefCell<Vec<Vec<Draft>>>,
    /// The words are being put in by the window, not typed.
    filling: Cell<bool>,
    stage: gtk::Overlay,
    marks: gtk::DrawingArea,
    card: gtk::Box,
    words: gtk::TextView,
    when: gtk::Label,
    line: Rc<Timeline>,
    time: gtk::Label,
    play: gtk::Button,
    undo: gtk::Button,
    send: gtk::Button,
    list: gtk::Box,
    /// The words of each note on the list, which follow the typing.
    said: RefCell<Vec<gtk::Label>>,
    side: gtk::Revealer,
    problem: gtk::Label,
}

pub(super) fn build(ui: &Rc<Ui>, ask: &Value) -> Result<(gtk::Widget, Keys), String> {
    let id = ask["id"].as_i64().unwrap_or(0);
    let clip = &ask["clips"][0];
    let path = text(clip, "path");
    let number = |name: &str| clip[name].as_f64().unwrap_or(0.0);
    let media = text(clip, "media");
    let player = match media {
        "picture" => None,
        _ => Some(Player::open(path, number("seconds") * 1000.0, number("fps"), media == "sound")?),
    };

    // The clip, at its own shape, with what is drawn on it.
    let stage = gtk::Overlay::new();
    stage.add_css_class("review-stage");
    stage.set_vexpand(true);
    stage.set_hexpand(true);
    let marks = gtk::DrawingArea::new();
    let (shown, over): (gtk::Widget, gtk::Overlay) = match (&player, media) {
        (Some(_), "sound") => {
            let sound = gtk::Box::new(gtk::Orientation::Vertical, 12);
            sound.set_valign(gtk::Align::Center);
            sound.set_halign(gtk::Align::Center);
            let glyph = crate::icons::image_with_stroke("volume", 40, 1.0);
            glyph.add_css_class("empty-glyph");
            sound.append(&glyph);
            sound.append(&label("Play it, and press N to write a note at that moment.", "review-detail"));
            (sound.upcast(), stage.clone())
        }
        (player, _) => {
            let picture = match player {
                Some(player) => {
                    // Until its first frame is there.
                    player.picture.set_filename(clip["poster"].as_str());
                    player.picture.clone()
                }
                None => {
                    let picture = gtk::Picture::for_filename(path);
                    picture.set_content_fit(gtk::ContentFit::Fill);
                    picture.set_can_shrink(true);
                    picture
                }
            };
            picture.set_alternative_text(Some(text(ask, "title")));
            let layers = gtk::Overlay::new();
            layers.add_css_class("review-clip");
            layers.set_overflow(gtk::Overflow::Hidden);
            layers.set_child(Some(&picture));
            layers.add_overlay(&marks);
            let shape = gtk::AspectFrame::new(0.5, 0.5, (number("width") / number("height").max(1.0)).max(0.05) as f32, false);
            shape.set_child(Some(&layers));
            (shape.upcast(), layers)
        }
    };
    // What it is and what is asked, over the corner of the picture. It lets presses through.
    let chip = gtk::Box::new(gtk::Orientation::Horizontal, 10);
    chip.add_css_class("review-chip");
    chip.set_halign(gtk::Align::Start);
    chip.set_valign(gtk::Align::Start);
    chip.set_can_target(false);
    let title = label(text(ask, "title"), "review-title");
    title.set_ellipsize(gtk::pango::EllipsizeMode::End);
    chip.append(&title);
    let asked = match text(ask, "detail") {
        "" => text(ask, "session").to_string(),
        detail => format!("{}: {detail}", text(ask, "session")),
    };
    let from = label(&asked, "review-detail");
    from.set_ellipsize(gtk::pango::EllipsizeMode::End);
    from.set_max_width_chars(90);
    chip.append(&from);
    if media != "sound" && number("width") < number("height") {
        // An upright picture leaves the room beside it, and has none for a line of words.
        chip.set_orientation(gtk::Orientation::Vertical);
        chip.set_spacing(4);
        for words in [&title, &from] {
            words.set_ellipsize(gtk::pango::EllipsizeMode::None);
            words.set_wrap(true);
            words.set_wrap_mode(gtk::pango::WrapMode::WordChar);
            words.set_max_width_chars(34);
        }
        stage.add_overlay(&chip);
    } else {
        over.add_overlay(&chip);
    }
    stage.set_child(Some(&shown));

    // Where a note is written, beside the spot it is about.
    let card = gtk::Box::new(gtk::Orientation::Vertical, 8);
    card.add_css_class("review-note");
    card.set_visible(false);
    let words = gtk::TextView::new();
    words.set_wrap_mode(gtk::WrapMode::WordChar);
    words.set_accepts_tab(false);
    words.add_css_class("review-words");
    words.update_property(&[gtk::accessible::Property::Label("Your note")]);
    let scroll = gtk::ScrolledWindow::builder().child(&words).hscrollbar_policy(gtk::PolicyType::Never)
        .propagate_natural_height(true).min_content_height(40).max_content_height(180).build();
    card.append(&scroll);
    let foot = gtk::Box::new(gtk::Orientation::Horizontal, 4);
    let when = label("", "review-time");
    when.set_hexpand(true);
    foot.append(&when);
    let bin = tool("trash", "Remove this note");
    foot.append(&bin);
    let done = button("Done", "");
    done.set_tooltip_text(Some("Enter"));
    foot.append(&done);
    card.append(&foot);
    stage.add_overlay(&card);

    let line = Timeline::new(true);
    line.area.set_visible(player.is_some());
    let bar = gtk::CenterBox::new();
    bar.add_css_class("review-bar");
    let start = gtk::Box::new(gtk::Orientation::Horizontal, 2);
    let (back, play, on) = (tool("chevron-left", "One frame back (left arrow)"), tool("play", "Play (space)"), tool("chevron-right", "One frame on (right arrow)"));
    let time = label("", "review-time");
    time.add_css_class("review-now");
    if player.is_some() {
        if media == "video" { start.append(&back); }
        start.append(&play);
        if media == "video" { start.append(&on); }
        start.append(&time);
    }
    bar.set_start_widget(Some(&start));
    let tools = gtk::Box::new(gtk::Orientation::Horizontal, 2);
    let add = tool("note-add", "Write a note here (N)");
    let undo = tool("undo", "Undo (Ctrl+Z)");
    let slow = gtk::ToggleButton::with_label("0.5x");
    slow.add_css_class("quiet");
    slow.add_css_class("review-slow");
    slow.set_tooltip_text(Some("Half speed"));
    slow.set_focus_on_click(false);
    let around = gtk::ToggleButton::new();
    around.set_child(Some(&crate::icons::image("repeat", 16)));
    around.add_css_class("quiet");
    around.add_css_class("icon-key");
    around.set_focus_on_click(false);
    around.set_tooltip_text(Some("Play it over and over"));
    around.update_property(&[gtk::accessible::Property::Label("Play it over and over")]);
    let sound = tool("volume", "Mute (M)");
    let listed = gtk::ToggleButton::new();
    listed.set_child(Some(&crate::icons::image("notes", 16)));
    listed.add_css_class("quiet");
    listed.add_css_class("icon-key");
    listed.set_focus_on_click(false);
    listed.set_tooltip_text(Some("Your notes as a list"));
    listed.update_property(&[gtk::accessible::Property::Label("Your notes as a list")]);
    tools.append(&add);
    tools.append(&undo);
    if player.is_some() {
        tools.append(&slow);
        tools.append(&around);
        tools.append(&sound);
    }
    tools.append(&listed);
    bar.set_center_widget(Some(&tools));
    let end = gtk::Box::new(gtk::Orientation::Horizontal, 8);
    let good = button("Looks good", "");
    let sends = button("Send notes", "primary");
    sends.set_tooltip_text(Some("Ctrl+Enter"));
    for key in [&good, &sends] {
        key.set_focus_on_click(false);
        end.append(key);
    }
    bar.set_end_widget(Some(&end));
    let problem = label("", "review-problem");
    problem.set_wrap(true);
    problem.set_visible(false);
    problem.connect_label_notify(|l| l.set_visible(!l.text().is_empty()));

    // The notes as a list, with the question whole above them.
    let list = gtk::Box::new(gtk::Orientation::Vertical, 2);
    let panel = gtk::Box::new(gtk::Orientation::Vertical, 10);
    panel.add_css_class("review-list");
    panel.set_size_request(300, -1);
    let whole = label(&asked, "review-detail");
    whole.set_wrap(true);
    whole.set_wrap_mode(gtk::pango::WrapMode::WordChar);
    whole.set_selectable(true);
    whole.set_max_width_chars(40);
    panel.append(&whole);
    panel.append(&list);
    let scroll = gtk::ScrolledWindow::builder().child(&panel).hscrollbar_policy(gtk::PolicyType::Never).build();
    let side = gtk::Revealer::builder().child(&scroll).transition_type(gtk::RevealerTransitionType::SlideLeft).transition_duration(160).build();

    let middle = gtk::Box::new(gtk::Orientation::Horizontal, 0);
    middle.append(&stage);
    middle.append(&side);
    middle.set_vexpand(true);
    let root = gtk::Box::new(gtk::Orientation::Vertical, 0);
    root.add_css_class("review");
    root.append(&middle);
    root.append(&line.area);
    root.append(&problem);
    root.append(&bar);

    let notes = KEPT.with(|k| k.borrow().get(&id).cloned()).unwrap_or_default();
    let review = Rc::new(Review {
        ui: Rc::downgrade(ui), id, player, notes: RefCell::new(notes), open: Cell::default(), stroke: RefCell::default(), before: RefCell::default(),
        filling: Cell::default(), stage, marks, card, words, when, line, time, play, undo, send: sends, list, said: RefCell::default(), side, problem,
    });

    // The window's widgets hold the review through these; it goes when they do.
    {
        let of = Rc::downgrade(&review);
        review.stage.connect_get_child_position(move |stage, child| {
            let review = of.upgrade().filter(|r| child == r.card.upcast_ref::<gtk::Widget>())?;
            Some(review.beside(stage))
        });
        let of = Rc::downgrade(&review);
        review.marks.set_draw_func(move |_, cr, w, h| {
            if let Some(review) = of.upgrade() { let _ = review.draw(cr, f64::from(w), f64::from(h)); }
        });
    }
    let press = gtk::GestureDrag::new();
    {
        let of = Rc::downgrade(&review);
        press.connect_drag_begin(move |_, x, y| {
            let Some(review) = of.upgrade() else { return };
            if let Some(player) = &review.player { player.pause(); }
            *review.stroke.borrow_mut() = vec![review.share(x, y)];
        });
        let of = Rc::downgrade(&review);
        press.connect_drag_update(move |g, dx, dy| {
            let (Some(review), Some((x, y))) = (of.upgrade(), g.start_point()) else { return };
            // A hand that shakes while pressing is not drawing.
            if review.stroke.borrow().len() > 1 || dx.hypot(dy) > 6.0 {
                review.stroke.borrow_mut().push(review.share(x + dx, y + dy));
                review.marks.queue_draw();
            }
        });
        let of = Rc::downgrade(&review);
        press.connect_drag_end(move |_, _, _| {
            let Some(review) = of.upgrade() else { return };
            let stroke = std::mem::take(&mut *review.stroke.borrow_mut());
            if stroke.len() > 1 { review.drawn(thin(stroke)) } else if let Some(spot) = stroke.first() { review.add(Some(*spot), Vec::new()) }
        });
    }
    review.marks.add_controller(press);
    review.marks.set_cursor_from_name(Some("crosshair"));

    let on_click = |key: &gtk::Button, f: fn(&Rc<Review>)| {
        let of = Rc::downgrade(&review);
        key.connect_clicked(move |_| if let Some(review) = of.upgrade() { f(&review) });
    };
    on_click(&back, |r| r.step(-1));
    on_click(&on, |r| r.step(1));
    on_click(&review.play, |r| r.toggle());
    on_click(&add, |r| r.add(None, Vec::new()));
    on_click(&review.undo, |r| r.undone());
    on_click(&done, |r| r.close(true));
    on_click(&bin, |r| r.remove());
    on_click(&sound, |r| r.mute());
    on_click(&good, |r| r.answer(true));
    on_click(&review.send, |r| r.answer(false));
    {
        let of = Rc::downgrade(&review);
        slow.connect_toggled(move |key| if let Some(player) = of.upgrade().and_then(|r| r.player.clone()) { player.set_rate(if key.is_active() { 0.5 } else { 1.0 }) });
        let of = Rc::downgrade(&review);
        around.connect_toggled(move |key| if let Some(player) = of.upgrade().and_then(|r| r.player.clone()) { player.looped.set(key.is_active()) });
        let of = Rc::downgrade(&review);
        listed.connect_toggled(move |key| if let Some(review) = of.upgrade() { review.side.set_reveal_child(key.is_active()) });
        let of = Rc::downgrade(&review);
        review.words.buffer().connect_changed(move |buffer| {
            let Some(review) = of.upgrade().filter(|r| !r.filling.get()) else { return };
            let typed = buffer.text(&buffer.start_iter(), &buffer.end_iter(), false).to_string();
            if let Some(note) = review.notes.borrow_mut().get_mut(review.open.get().unwrap_or(usize::MAX)) { note.text = typed; }
            if let Some((n, note)) = review.open.get().and_then(|n| Some((n, review.notes.borrow().get(n)?.clone()))) {
                if let Some(label) = review.said.borrow().get(n) { label.set_text(&said(&note)); }
            }
            review.keep();
            review.counted();
        });
        let of = Rc::downgrade(&review);
        review.line.connect_seek(move |share| {
            let Some(review) = of.upgrade() else { return };
            review.close(true);
            if let Some(player) = &review.player { player.seek(share * player.length); }
        });
        let of = Rc::downgrade(&review);
        review.line.connect_pick(move |n| if let Some(review) = of.upgrade() { review.go(n) });
    }
    if let Some(player) = &review.player {
        let of = Rc::downgrade(&review);
        let sound = sound.clone();
        player.connect_changed(move || {
            let Some(review) = of.upgrade() else { return };
            review.moved();
            if let Some(player) = &review.player {
                if player.is_muted() { redraw(&sound, "muted", "Sound on (M)") } else { redraw(&sound, "volume", "Mute (M)") }
            }
        });
        // Left for another page of work: it does not go on talking behind it.
        let player = Rc::downgrade(player);
        root.connect_unmap(move |_| if let Some(player) = player.upgrade() { player.pause() });
    }
    review.moved();
    review.listed();

    let of = review.clone();
    let keys: Keys = Box::new(move |key, held, typing| of.key(key, held, typing));
    Ok((root.upcast(), keys))
}

impl Review {
    fn now(&self) -> Option<f64> { self.player.as_ref().map(|p| p.at()) }

    fn share(&self, x: f64, y: f64) -> [f64; 2] {
        let (w, h) = (f64::from(self.marks.width().max(1)), f64::from(self.marks.height().max(1)));
        [(x / w).clamp(0.0, 1.0), (y / h).clamp(0.0, 1.0)]
    }

    /// Where the note box goes: to the right of what it is about, else to the left, inside the stage.
    fn beside(&self, stage: &gtk::Overlay) -> gtk::gdk::Rectangle {
        let (w, h) = (stage.width(), stage.height());
        let tall = self.card.measure(gtk::Orientation::Vertical, BOX).1;
        let bounds = self.open.get().and_then(|n| self.notes.borrow().get(n).and_then(Draft::bounds));
        let corner = |x: f64, y: f64| {
            let point = gtk::graphene::Point::new((x * f64::from(self.marks.width())) as f32, (y * f64::from(self.marks.height())) as f32);
            self.marks.compute_point(stage, &point).map(|p| (p.x() as i32, p.y() as i32))
        };
        let at = bounds.and_then(|[l, t, r, b]| Some((corner(l, t)?, corner(r, b)?)));
        let (x, y) = match at {
            Some(((left, top), (right, bottom))) => {
                let x = if right + 24 + BOX + 12 <= w { right + 24 } else if left - 24 - BOX >= 12 { left - 24 - BOX } else { w - BOX - 12 };
                (x, (top + bottom) / 2 - tall / 2)
            }
            None => ((w - BOX) / 2, h - tall - 16),
        };
        gtk::gdk::Rectangle::new(x.clamp(0, (w - BOX).max(0)), y.clamp(12, (h - tall - 12).max(12)), BOX, tall)
    }

    /// A note as it is now can be come back to with Undo.
    fn remember(&self) {
        let mut before = self.before.borrow_mut();
        before.push(self.notes.borrow().clone());
        if before.len() > 100 { before.remove(0); }
    }

    fn keep(&self) {
        KEPT.with(|k| k.borrow_mut().insert(self.id, self.notes.borrow().iter().filter(|n| !n.is_empty()).cloned().collect()));
    }

    /// A new note at this moment, opened to be written.
    fn add(self: &Rc<Self>, spot: Option<[f64; 2]>, strokes: Vec<Vec<[f64; 2]>>) {
        if let Some(player) = &self.player { player.pause(); }
        self.close(false);
        self.remember();
        let note = Draft { at: self.now(), spot, strokes, ..Draft::default() };
        let n = {
            let mut notes = self.notes.borrow_mut();
            let n = notes.partition_point(|n| n.at.unwrap_or(0.0) <= note.at.unwrap_or(0.0));
            notes.insert(n, note);
            n
        };
        self.show(n);
    }

    /// A stroke ended: part of the note being written, or the start of one.
    fn drawn(self: &Rc<Self>, stroke: Vec<[f64; 2]>) {
        let Some(n) = self.open.get() else { return self.add(None, vec![stroke]) };
        self.remember();
        if let Some(note) = self.notes.borrow_mut().get_mut(n) {
            note.strokes.push(stroke);
            // What is drawn says where.
            note.spot = None;
        }
        self.show(n);
    }

    fn show(self: &Rc<Self>, n: usize) {
        let Some(note) = self.notes.borrow().get(n).cloned() else { return };
        self.open.set(Some(n));
        self.filling.set(true);
        self.words.buffer().set_text(&note.text);
        self.filling.set(false);
        self.when.set_text(&note.at.map(clock).unwrap_or_default());
        self.card.set_visible(true);
        self.stage.queue_allocate();
        self.words.grab_focus();
        self.listed();
    }

    /// To note `n`'s moment, with the note open.
    fn go(self: &Rc<Self>, n: usize) {
        // The open one may go if it was empty, which moves the others up.
        let Some(note) = self.notes.borrow().get(n).cloned() else { return };
        self.close(false);
        if let (Some(player), Some(at)) = (&self.player, note.at) {
            player.pause();
            player.seek(at);
        }
        let n = self.notes.borrow().iter().position(|other| *other == note);
        if let Some(n) = n { self.show(n); }
    }

    /// Put the open note away; one left with neither words nor a drawing goes.
    fn close(self: &Rc<Self>, focus: bool) {
        let Some(n) = self.open.take() else { return };
        if self.notes.borrow().get(n).is_some_and(Draft::is_empty) {
            self.notes.borrow_mut().remove(n);
            self.before.borrow_mut().pop();
        }
        self.card.set_visible(false);
        if focus { self.play.grab_focus(); }
        self.keep();
        self.listed();
    }

    fn remove(self: &Rc<Self>) {
        let Some(n) = self.open.take() else { return };
        self.remember();
        self.notes.borrow_mut().remove(n);
        self.card.set_visible(false);
        self.keep();
        self.listed();
    }

    fn undone(self: &Rc<Self>) {
        let Some(before) = self.before.borrow_mut().pop() else { return };
        self.open.set(None);
        self.card.set_visible(false);
        *self.notes.borrow_mut() = before;
        self.notes.borrow_mut().retain(|n| !n.is_empty());
        self.keep();
        self.listed();
    }

    fn toggle(self: &Rc<Self>) {
        self.close(false);
        if let Some(player) = &self.player { player.toggle(); }
    }
    fn step(self: &Rc<Self>, by: i64) {
        self.close(false);
        if let Some(player) = &self.player { player.step(by); }
    }
    fn mute(self: &Rc<Self>) {
        if let Some(player) = &self.player { player.set_muted(!player.is_muted()); }
    }

    fn key(self: &Rc<Self>, key: Key, held: ModifierType, typing: bool) -> glib::Propagation {
        let control = held.contains(ModifierType::CONTROL_MASK);
        let shift = held.contains(ModifierType::SHIFT_MASK);
        match key {
            Key::Return | Key::KP_Enter if control => self.answer(false),
            Key::Return | Key::KP_Enter if typing && !shift => self.close(true),
            Key::Escape if self.open.get().is_some() => self.close(true),
            _ if typing => return glib::Propagation::Proceed,
            Key::z if control => self.undone(),
            _ if control => return glib::Propagation::Proceed,
            Key::space => self.toggle(),
            Key::n | Key::N => self.add(None, Vec::new()),
            Key::m | Key::M => self.mute(),
            Key::Left if shift => self.jump(-1000.0),
            Key::Right if shift => self.jump(1000.0),
            Key::Left => self.step(-1),
            Key::Right => self.step(1),
            _ => return glib::Propagation::Proceed,
        }
        glib::Propagation::Stop
    }

    fn jump(self: &Rc<Self>, by: f64) {
        self.close(false);
        if let Some(player) = &self.player { player.seek(player.at() + by); }
    }

    /// The clip went on, stopped or jumped.
    fn moved(&self) {
        let Some(player) = &self.player else { return };
        self.line.set_at(player.at() / player.length.max(1.0));
        let time = format!("{} / {}", clock(player.at()), clock(player.length));
        if self.time.text() != time { self.time.set_text(&time); }
        if player.is_playing() { redraw(&self.play, "pause", "Pause (space)") } else { redraw(&self.play, "play", "Play (space)") }
        if let Some(why) = player.failed.borrow().as_ref() { self.problem.set_text(why); }
        self.marks.queue_draw();
    }

    /// How many there are to send.
    fn counted(&self) {
        let count = self.notes.borrow().iter().filter(|n| !n.is_empty()).count();
        self.send.set_label(&match count { 0 => "Send notes".to_string(), 1 => "Send 1 note".to_string(), n => format!("Send {n} notes") });
        self.send.set_sensitive(count > 0);
        self.undo.set_sensitive(!self.before.borrow().is_empty());
    }

    /// The notes changed: their pins, their list and the keys that count them.
    fn listed(self: &Rc<Self>) {
        self.counted();
        let notes = self.notes.borrow();
        if let Some(player) = &self.player {
            self.line.set_pins(notes.iter().map(|n| n.at.map(|at| at / player.length.max(1.0))).collect(), self.open.get());
        }
        self.marks.queue_draw();
        clear(&self.list);
        self.said.borrow_mut().clear();
        if notes.is_empty() {
            let none = label("No notes yet. Press the picture where something is wrong, or draw on it.", "review-detail");
            none.set_wrap(true);
            none.set_max_width_chars(36);
            self.list.append(&none);
        }
        for (n, note) in notes.iter().enumerate() {
            let row = gtk::Box::new(gtk::Orientation::Horizontal, 10);
            let number = label(&(n + 1).to_string(), "review-number");
            number.set_valign(gtk::Align::Start);
            number.set_xalign(0.5);
            row.append(&number);
            let copy = gtk::Box::new(gtk::Orientation::Vertical, 2);
            if let Some(at) = note.at { copy.append(&label(&clock(at), "review-time")); }
            let said = label(&said(note), "review-said");
            said.set_wrap(true);
            said.set_wrap_mode(gtk::pango::WrapMode::WordChar);
            said.set_max_width_chars(32);
            copy.append(&said);
            self.said.borrow_mut().push(said);
            row.append(&copy);
            let key = button("", "review-row");
            if self.open.get() == Some(n) { key.add_css_class("selected"); }
            key.set_child(Some(&row));
            key.set_focus_on_click(false);
            let of = Rc::downgrade(self);
            key.connect_clicked(move |_| if let Some(review) = of.upgrade() { review.go(n) });
            self.list.append(&key);
        }
    }

    /// The marks of the note being written and of any left at this moment, and the stroke under way.
    fn draw(&self, cr: &gtk::cairo::Context, w: f64, h: f64) -> Result<(), gtk::cairo::Error> {
        let now = self.now();
        // Playing, a mark stays up long enough to be seen; stopped, it is its own frame's.
        let near = match &self.player { Some(p) if p.is_playing() => 400.0, Some(p) => 600.0 / p.fps.max(10.0), None => 0.0 };
        let stroke = |points: &[[f64; 2]]| -> Result<(), gtk::cairo::Error> {
            for (width, shade) in [(7.0, (0.0, 0.0, 0.0, 0.4)), (4.0, (1.0, 1.0, 1.0, 1.0))] {
                cr.set_line_width(width);
                cr.set_line_cap(gtk::cairo::LineCap::Round);
                cr.set_line_join(gtk::cairo::LineJoin::Round);
                cr.set_source_rgba(shade.0, shade.1, shade.2, shade.3);
                cr.new_path();
                for [x, y] in points { cr.line_to(x * w, y * h); }
                cr.stroke()?;
            }
            Ok(())
        };
        for (n, note) in self.notes.borrow().iter().enumerate() {
            let here = match (note.at, now) { (Some(at), Some(now)) => (at - now).abs() <= near, _ => true };
            if !here && self.open.get() != Some(n) { continue }
            for points in &note.strokes { stroke(points)?; }
            let corner = note.spot.or_else(|| note.strokes.first().and_then(|s| s.iter().copied().min_by(|a, b| (a[0] + a[1]).total_cmp(&(b[0] + b[1])))));
            if let Some([x, y]) = corner {
                pin(cr, (x * w).clamp(12.0, (w - 12.0).max(12.0)), (y * h).clamp(12.0, (h - 12.0).max(12.0)), n + 1, self.open.get() == Some(n))?;
            }
        }
        let drawing = self.stroke.borrow();
        if drawing.len() > 1 { stroke(&drawing)?; }
        Ok(())
    }

    fn answer(self: &Rc<Self>, good: bool) {
        self.close(false);
        let notes: Vec<Value> = self.notes.borrow().iter().map(Draft::value).collect();
        if notes.is_empty() && !good { return }
        let (Some(ui), Some(keys)) = (self.ui.upgrade(), self.send.parent().and_downcast::<gtk::Box>()) else { return };
        send(&ui, self.id, json!({"yes": good.then_some(true), "notes": notes}), &self.problem, &keys);
    }
}

/// A note as the list has it.
fn said(note: &Draft) -> String {
    match note.text.trim() {
        "" if note.strokes.is_empty() => "…".to_string(),
        "" => "A drawing, no words".to_string(),
        text => text.to_string(),
    }
}

/// A drawn line without the points that add nothing to it.
fn thin(points: Vec<[f64; 2]>) -> Vec<[f64; 2]> {
    let last = points.last().copied();
    let mut kept: Vec<[f64; 2]> = Vec::with_capacity(points.len());
    for point in points {
        if kept.last().is_none_or(|[x, y]| (point[0] - x).hypot(point[1] - y) > 0.002) { kept.push(point); }
    }
    if let Some(last) = last.filter(|last| kept.last() != Some(last)) { kept.push(last); }
    kept
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_press_with_no_words_is_no_note_and_a_drawing_is() {
        let mut note = Draft { spot: Some([0.5, 0.5]), ..Draft::default() };
        assert!(note.is_empty());
        note.strokes.push(vec![[0.2, 0.3], [0.6, 0.1]]);
        assert!(!note.is_empty());
        assert_eq!(note.bounds(), Some([0.2, 0.1, 0.6, 0.5]), "the box is placed beside all of it");
        assert_eq!(Draft::default().bounds(), None);
    }

    #[test]
    fn a_drawn_line_keeps_its_ends() {
        let line: Vec<_> = (0..=1000).map(|i| [f64::from(i) / 10_000.0, 0.5]).collect();
        let thinned = thin(line);
        assert!(thinned.len() < 60, "{}", thinned.len());
        assert_eq!((thinned[0], *thinned.last().unwrap()), ([0.0, 0.5], [0.1, 0.5]));
    }
}

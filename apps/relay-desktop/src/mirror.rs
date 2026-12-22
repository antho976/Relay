//! Phone: the person's Android phone in the panel, mirrored, to try what they build on it without
//! leaving Relay. The engine runs scrcpy's server on the phone (`device.mirror.start`) and sends
//! its H.264 packets on the connection that asked; this reads them on a thread of its own, decodes
//! each in process (libavcodec, `mirror/avcodec.rs`) and turns it into BGRA there, and the window
//! takes the newest picture as soon as it lands. Touches, the wheel, keys and typed text go back on
//! the same connection, as v4's mirror sends them (`relay_client::mirror::input`).
//!
//! It runs only while it is seen. The mirror stops, and everything it runs with it, when the tab is
//! left (the panel drops the view), the panel closes or the chat changes (the panel goes) and when
//! the window is hidden; it starts again by itself when the window is shown. A phone that went away
//! is mirrored again when adb sees it back (`device.watch`, on a connection of the tab's own).
mod avcodec;

use crate::icons::icon;
use crate::link::{Link, Refused};
use crate::theme::*;
use gpui::{
    App, Bounds, Context, FocusHandle, KeyBinding, KeyDownEvent, KeyUpEvent, MouseButton, MouseDownEvent, MouseMoveEvent, ObjectFit, Pixels, RenderImage,
    ScrollDelta, ScrollEvent, SharedString, Stateful, Subscription, Task, Window, WindowVisibility, canvas, div, img, prelude::*, px, rgb,
};
use relay_client::mirror::decode::{Admit, Assembler, CONFIG, Gate, split};
use relay_client::mirror::input;
use serde::Deserialize;
use serde_json::{Value, json};
use std::cell::Cell;
use std::collections::HashMap;
use std::io::{BufRead, BufReader, Write};
use std::os::unix::net::UnixStream;
use std::rc::Rc;
use std::sync::atomic::{AtomicBool, AtomicI64, AtomicU64, Ordering::Relaxed};
use std::sync::{Arc, Mutex, mpsc};
use std::time::{Duration, Instant};

const CONTEXT: &str = "Phone";
/// The most text one paste carries: `relay_core::mirror::SET_CLIPBOARD_MAX_LENGTH`. The engine
/// refuses more, and input is not waited for, so a longer paste would just not happen.
const PASTE_MAX: usize = (1 << 18) - 14;

gpui::actions!(phone, [Forward, Back]);

/// Tab and Shift Tab go to the phone while the keyboard is on it: the kit's Root takes them
/// otherwise, to move the keyboard on.
pub fn init(cx: &mut App) {
    cx.bind_keys([KeyBinding::new("tab", Forward, Some(CONTEXT)), KeyBinding::new("shift-tab", Back, Some(CONTEXT))]);
}

/// The phone mirrored last: the tab opens on it again while adb lists it.
static CHOSEN: Mutex<Option<String>> = Mutex::new(None);

/// A phone as `device.list` names it.
#[derive(Clone, Debug, Deserialize)]
struct Device {
    serial: String,
    #[serde(default)]
    model: String,
    #[serde(default)]
    state: String,
}

impl Device {
    fn name(&self) -> SharedString {
        if self.model.is_empty() { self.serial.clone().into() } else { self.model.replace('_', " ").into() }
    }
}

/// What the mirror is doing.
#[derive(Clone)]
enum State {
    /// Not asked for: no phone to mirror yet, or the devices not read.
    Idle,
    /// Asked for; what it waits on, in words.
    Starting(SharedString),
    Live,
    /// It ended: what happened and why. `lost` when the phone went away: it starts again when adb
    /// sees it back.
    Ended { title: SharedString, detail: SharedString, lost: bool },
    /// The window is hidden: it starts again when it is shown.
    Paused,
}

/// The newest picture, made off the window's thread, waiting to be taken.
struct Shot {
    image: Arc<RenderImage>,
    size: (i32, i32),
    seq: u64,
}

/// What the mirror's thread hands the window: the picture in a slot of one, newest kept, and
/// whether the window was woken for it since it last took one.
#[derive(Default)]
struct Shared {
    newest: Mutex<Option<Shot>>,
    woken: AtomicBool,
}

/// What the mirror's thread tells the view, in order.
enum Heard {
    /// The engine started it: the picture's size as estimated.
    Started((i32, i32)),
    /// A newer picture is in the slot.
    Picture,
    /// The mirror's state as the engine says it (`starting`, `running` with its size and name).
    Status(Value),
    /// It is over: the engine refused it, said how it ended, or the window could not go on.
    Over(SharedString, SharedString, bool),
}

/// One mirror: its own connection to the engine, which `device.mirror.start` was asked on and its
/// pictures come up; input goes down it from a thread of its own. Dropped, the connection is shut,
/// which stops the mirror in the engine and on the phone and ends both threads.
struct Run {
    stream: UnixStream,
    input: mpsc::Sender<Value>,
    shared: Arc<Shared>,
    _heard: Task<()>,
}

impl Drop for Run {
    fn drop(&mut self) {
        let _ = self.stream.shutdown(std::net::Shutdown::Both);
    }
}

pub struct Phone {
    link: Arc<Link>,
    /// What adb lists, once read; why not, when it could not be.
    devices: Option<Result<Vec<Device>, Refused>>,
    chosen: Option<String>,
    state: State,
    run: Option<Run>,
    picture: Option<Arc<RenderImage>>,
    /// The picture's size in the phone's pixels: what a touch is sent in.
    size: (i32, i32),
    /// The phone's own name, from the mirror once it runs.
    name: Option<SharedString>,
    /// Where the picture is drawn, from its last layout, and the window's pixels to one of its points.
    room: Rc<Cell<Option<Bounds<Pixels>>>>,
    scale: f32,
    /// A press on the picture that has not been let go: the last point sent.
    pressed: Option<(i32, i32)>,
    /// Keys sent down and not yet up, by the key's name.
    held: HashMap<String, u32>,
    focus: FocusHandle,
    /// The list of phones is open.
    picking: bool,
    /// Its own connection, which hears `device.changed` while the tab is open.
    watching: Option<UnixStream>,
    /// Made when first drawn: the device list read, the window's visibility heard.
    began: bool,
    _visible: Option<Subscription>,
    /// For `V5_TIMES`: the seq of the picture held, and of the last one laid out and painted.
    seq: u64,
    told: Rc<Cell<(u64, u64)>>,
    /// Since when a picture taken waits to be painted.
    unpainted: Rc<Cell<Option<Instant>>>,
}

impl Phone {
    pub fn new(link: Arc<Link>, cx: &mut Context<Self>) -> Self {
        let chosen = CHOSEN.lock().unwrap().clone();
        Phone {
            link, devices: None, chosen, state: State::Idle, run: None, picture: None, size: (0, 0), name: None,
            room: Rc::default(), scale: 1., pressed: None, held: HashMap::new(), focus: cx.focus_handle(), picking: false, watching: None, began: false, _visible: None, seq: 0, told: Rc::default(), unpainted: Rc::default(),
        }
    }

    /// First drawn: reads the phones, listens for their changes, and hears the window hidden.
    fn begin(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        self.began = true;
        let this = cx.entity().downgrade();
        self._visible = Some(window.observe_window_visibility(move |visibility, _, cx| {
            let _ = this.update(cx, |phone, cx| phone.seen(visibility == WindowVisibility::Visible, cx));
        }));
        let (changed, told) = async_channel::bounded::<()>(1);
        cx.spawn(async move |this, cx| {
            let watching = cx.background_executor().spawn(async move { watch(changed) }).await.ok();
            let kept = watching.as_ref().and_then(|stream| stream.try_clone().ok());
            if this.update(cx, |phone, _| phone.watching = kept).is_err() {
                // Gone meanwhile: its watch ends with it.
                if let Some(stream) = watching {
                    let _ = stream.shutdown(std::net::Shutdown::Both);
                }
                return;
            }
            while this.update(cx, |phone, cx| phone.list(cx)).is_ok() && told.recv().await.is_ok() {}
        }).detach();
    }

    /// Reads what adb lists, and mirrors the phone chosen when nothing runs.
    fn list(&mut self, cx: &mut Context<Self>) {
        let link = self.link.clone();
        cx.spawn(async move |this, cx| {
            let listed = cx.background_executor().spawn(async move { link.call("device.list", json!({})) }).await;
            let devices = listed.map(|listed| serde_json::from_value::<Vec<Device>>(listed["devices"].clone()).unwrap_or_default());
            this.update(cx, |phone, cx| {
                phone.devices = Some(devices);
                phone.settle(cx);
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Starts the mirror when there is a phone ready for it and nothing runs, or runs again after
    /// the phone went away and came back.
    fn settle(&mut self, cx: &mut Context<Self>) {
        let Some(Ok(devices)) = &self.devices else { return };
        let ready = |serial: &str| devices.iter().any(|device| device.serial == serial && device.state == "device");
        // The one chosen when it is still listed, else the first ready.
        let pick = self.chosen.clone().filter(|serial| devices.iter().any(|device| &device.serial == serial))
            .or_else(|| devices.iter().find(|device| device.state == "device").map(|device| device.serial.clone()));
        if pick != self.chosen {
            self.chosen = pick;
        }
        let Some(serial) = self.chosen.clone() else { return };
        let idle = matches!(self.state, State::Idle) || matches!(self.state, State::Ended { lost: true, .. });
        if idle && self.run.is_none() && ready(&serial) {
            self.start(cx);
        }
    }

    /// Mirrors the phone chosen, in place of what ran.
    fn start(&mut self, cx: &mut Context<Self>) {
        let Some(serial) = self.chosen.clone() else { return };
        self.stop(cx);
        *CHOSEN.lock().unwrap() = Some(serial.clone());
        let (told, heard) = async_channel::unbounded();
        let (size, shared) = (capture(self.room.get(), self.scale), Arc::new(Shared::default()));
        match open(&serial, size, shared.clone(), told) {
            Ok((stream, input)) => {
                self.state = State::Starting("Starting the screen server on the phone.".into());
                let heard = cx.spawn(async move |this, cx| {
                    while let Ok(heard) = heard.recv().await {
                        if this.update(cx, |phone, cx| phone.heard(heard, cx)).is_err() {
                            return;
                        }
                    }
                });
                self.run = Some(Run { stream, input, shared, _heard: heard });
                self.unpainted.set(None);
            }
            Err(e) => self.state = State::Ended { title: "Can't reach Relay's engine".into(), detail: e.to_string().into(), lost: false },
        }
        cx.notify();
    }

    /// Stops what runs; the last picture stays, dimmed.
    fn stop(&mut self, cx: &mut Context<Self>) {
        if self.run.take().is_some() {
            self.pressed = None;
            self.held.clear();
            cx.notify();
        }
    }

    /// The window was hidden or shown again.
    fn seen(&mut self, visible: bool, cx: &mut Context<Self>) {
        if !visible && self.run.is_some() {
            self.stop(cx);
            self.state = State::Paused;
        } else if visible && matches!(self.state, State::Paused) {
            self.state = State::Idle;
            self.settle(cx);
        }
    }

    fn heard(&mut self, heard: Heard, cx: &mut Context<Self>) {
        match heard {
            Heard::Picture => {
                let Some(run) = &self.run else { return };
                run.shared.woken.store(false, Relaxed);
                let Some(shot) = run.shared.newest.lock().unwrap().take() else { return };
                // Pictures come and none is drawn: the window is hidden where the desktop does not
                // say so. It starts again when it is drawn.
                if self.unpainted.get().is_some_and(|since| since.elapsed() > Duration::from_secs(1)) {
                    self.stop(cx);
                    self.state = State::Paused;
                    return;
                }
                if self.unpainted.get().is_none() {
                    self.unpainted.set(Some(Instant::now()));
                }
                if times() {
                    say("took", shot.seq, &[]);
                }
                self.picture = Some(shot.image);
                self.size = shot.size;
                self.seq = shot.seq;
                if !matches!(self.state, State::Live) {
                    self.state = State::Live;
                }
                cx.notify();
            }
            Heard::Started(size) => {
                if self.size == (0, 0) {
                    self.size = size;
                }
            }
            Heard::Status(status) => {
                if let Some(name) = status["name"].as_str().filter(|name| !name.is_empty()) {
                    self.name = Some(name.replace('_', " ").into());
                }
                let size = (status["width"].as_i64().unwrap_or(0) as i32, status["height"].as_i64().unwrap_or(0) as i32);
                if self.picture.is_none() && size.0 > 0 && size.1 > 0 {
                    self.size = size;
                }
                if matches!(self.state, State::Starting(_)) && status["state"] == "running" {
                    self.state = State::Starting("Waiting for the first picture.".into());
                }
                cx.notify();
            }
            Heard::Over(title, detail, lost) => {
                self.run.take();
                self.pressed = None;
                self.state = State::Ended { title, detail, lost };
                // A phone that went away: the list says when it is back.
                if lost {
                    self.list(cx);
                }
                cx.notify();
            }
        }
    }

    /// One event for the phone, while it is mirrored.
    fn send(&self, event: Value) {
        if let (Some(run), State::Live) = (&self.run, &self.state) {
            let _ = run.input.send(event);
        }
    }

    /// A point of the window on the phone's screen, in its pixels; pinned to its edge when `pinned`.
    fn at(&self, position: gpui::Point<Pixels>, pinned: bool) -> Option<(i32, i32)> {
        let room = self.room.get()?;
        let area = (f32::from(room.size.width) as f64, f32::from(room.size.height) as f64);
        let (x, y) = (f32::from(position.x - room.origin.x) as f64, f32::from(position.y - room.origin.y) as f64);
        if pinned { input::map_point_clamped(area, self.size, x, y) } else { input::map_point(area, self.size, x, y) }
    }

    fn press(&mut self, event: &MouseDownEvent, window: &mut Window, cx: &mut Context<Self>) {
        self.focus.focus(window, cx);
        self.picking = false;
        match event.button {
            MouseButton::Left => {
                if let Some(point) = self.at(event.position, false) {
                    self.pressed = Some(point);
                    self.send(input::touch(input::DOWN, point, self.size));
                }
            }
            // Back and Home, the two things a mouse reaches for most, as v4 has them.
            MouseButton::Right => self.send(input::button("back")),
            MouseButton::Middle => self.send(input::button("home")),
            _ => {}
        }
    }

    fn drag(&mut self, event: &MouseMoveEvent) {
        let Some(last) = self.pressed else { return };
        if event.pressed_button != Some(MouseButton::Left) {
            return self.let_go(None);
        }
        if let Some(point) = self.at(event.position, true).filter(|point| *point != last) {
            self.pressed = Some(point);
            self.send(input::touch(input::MOVE, point, self.size));
        }
    }

    /// The press ends where it was let go, or where it last was.
    fn let_go(&mut self, at: Option<gpui::Point<Pixels>>) {
        let Some(last) = self.pressed.take() else { return };
        let point = at.and_then(|at| self.at(at, true)).unwrap_or(last);
        self.send(input::touch(input::UP, point, self.size));
    }

    fn wheel(&mut self, event: &ScrollEvent) {
        let (dx, dy, pixels) = match event.delta {
            ScrollDelta::Pixels(delta) => (f32::from(delta.x) as f64, f32::from(delta.y) as f64, true),
            ScrollDelta::Lines(delta) => (delta.x as f64, delta.y as f64, false),
        };
        let (w, h) = self.size;
        let at = self.at(event.position, false).unwrap_or((w / 2, h / 2));
        // The window's wheel is positive towards what is above, as the phone's is; v4's maths
        // takes GTK's, which is the other way.
        let (hscroll, vscroll) = input::scroll_amount(-dx, -dy, pixels);
        if hscroll != 0. || vscroll != 0. {
            self.send(input::scroll(at, (w, h), hscroll, vscroll));
        }
    }

    fn key(&mut self, event: &KeyDownEvent, _: &mut Window, cx: &mut Context<Self>) {
        let stroke = &event.keystroke;
        let mods = &stroke.modifiers;
        if mods.platform || !matches!(self.state, State::Live) {
            return;
        }
        if mods.control && !mods.alt && stroke.key == "v" {
            if let Some(text) = cx.read_from_clipboard().and_then(|item| item.text()).filter(|text| !text.is_empty() && text.len() <= PASTE_MAX) {
                self.send(input::paste(&text));
            }
        } else if stroke.key == "escape" {
            self.send(input::button("back"));
        } else if let Some(code) = keycode(&stroke.key, mods.control || mods.alt) {
            self.send(input::key(input::DOWN, code, meta(mods)));
            self.held.insert(stroke.key.clone(), code);
        } else if let Some(text) = stroke.key_char.as_deref().filter(|text| !mods.control && !mods.alt && !text.chars().any(char::is_control)) {
            for c in text.chars() {
                self.send(input::text(c));
            }
        } else {
            return;
        }
        cx.stop_propagation();
    }

    /// Tab pressed and let go on the phone, with Shift when `meta` says.
    fn tab(&self, meta: u32) {
        self.send(input::key(input::DOWN, 61, meta));
        self.send(input::key(input::UP, 61, meta));
    }

    fn key_up(&mut self, event: &KeyUpEvent) {
        if let Some(code) = self.held.remove(&event.keystroke.key) {
            self.send(input::key(input::UP, code, meta(&event.keystroke.modifiers)));
        }
    }

    fn pick(&mut self, serial: String, cx: &mut Context<Self>) {
        self.picking = false;
        if self.chosen.as_deref() != Some(&serial) || self.run.is_none() {
            self.chosen = Some(serial);
            (self.picture, self.size, self.name) = (None, (0, 0), None);
            self.start(cx);
        }
        cx.notify();
    }

    /// The phone's name: its own once the mirror says it, else adb's.
    fn named(&self) -> Option<SharedString> {
        let listed = self.devices.as_ref()?.as_ref().ok()?.iter().find(|device| Some(&device.serial) == self.chosen.as_ref()).map(Device::name);
        self.name.clone().filter(|_| self.run.is_some()).or(listed)
    }

    /// What the frame says in place of the picture, when it has no picture to show: a title, a
    /// line under it, and whether "Try again" is offered.
    fn says(&self) -> Option<(SharedString, SharedString, bool)> {
        let devices = match &self.devices {
            None => return Some(("Looking for your phone".into(), "".into(), false)),
            Some(Err(refused)) if refused.code == "device.adb_missing" => {
                return Some(("adb is not installed".into(), "Install Android's platform tools, or set adb's place in Relay's settings. Your phone shows here as soon as adb sees it.".into(), false));
            }
            Some(Err(refused)) => return Some(("adb did not answer".into(), refused.words().into(), true)),
            Some(Ok(devices)) => devices,
        };
        let chosen = devices.iter().find(|device| Some(&device.serial) == self.chosen.as_ref());
        match (&self.state, chosen) {
            (State::Live, _) => None,
            (State::Starting(stage), _) => Some((format!("Connecting to {}", self.named().unwrap_or_default()).into(), stage.clone(), false)),
            (State::Paused, _) => Some(("Paused while the window is hidden".into(), "It mirrors again when you come back.".into(), false)),
            (State::Ended { title, detail, lost: false }, _) => Some((title.clone(), detail.clone(), true)),
            (_, None) => Some(("No phone connected".into(), "Plug one in with USB debugging on. It shows here as soon as adb sees it.".into(), false)),
            (_, Some(device)) if device.state == "unauthorized" => {
                Some(("Allow USB debugging on the phone".into(), "Unlock it and accept the prompt. It mirrors as soon as you do.".into(), false))
            }
            (State::Ended { title, detail, lost: true }, _) => Some((title.clone(), detail.clone(), false)),
            (_, Some(device)) if device.state != "device" => Some((format!("{} is {}", device.name(), device.state).into(), "Unplug it and plug it in again.".into(), false)),
            (State::Idle, Some(_)) => Some(("Not mirroring".into(), "".into(), true)),
        }
    }

    /// The head: the phone (a list of them to pick from when there are more), and its state.
    fn head(&self, cx: &mut Context<Self>) -> gpui::Div {
        let devices: Vec<Device> = self.devices.as_ref().and_then(|devices| devices.as_ref().ok()).cloned().unwrap_or_default();
        let (mark, word) = match &self.state {
            State::Live => (Some(LIVE), "Live"),
            State::Starting(_) => (Some(WAIT), "Connecting"),
            State::Ended { lost: false, .. } => (Some(HELD), "Stopped"),
            State::Ended { lost: true, .. } => (None, "Disconnected"),
            State::Paused => (None, "Paused"),
            State::Idle => (None, ""),
        };
        let name = self.named();
        let mut head = div().w_full().h(px(40.)).flex_none().flex().items_center().gap(px(8.)).px(px(12.));
        if let Some(name) = name {
            let many = devices.len() > 1;
            let key = div().id("phone-pick").h(px(28.)).px(px(8.)).flex().flex_none().items_center().gap(px(7.)).rounded(px(8.))
                .text_size(px(13.)).text_color(rgb(INK)).child(icon("smartphone", 15, INK3)).child(name)
                .when(many, |key| key.cursor_pointer().border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).hover(|key| key.bg(rgb(HOVER))).child(icon("chevron-down", 14, INK3)));
            let key = if many {
                drops(key, self.picking, cx.listener(|phone, open: &bool, _, cx| {
                    phone.picking = !*open;
                    cx.notify();
                })).into_any_element()
            } else {
                key.into_any_element()
            };
            head = head.child(div().relative().child(key).children(self.picking.then(|| self.list_of(&devices, cx))));
        }
        head.child(div().flex_1())
            .children(mark.map(|color| div().size(px(6.)).flex_none().rounded_full().bg(rgb(color))))
            .child(div().flex_none().text_size(px(12.)).text_color(rgb(INK3)).child(word))
    }

    fn list_of(&self, devices: &[Device], cx: &mut Context<Self>) -> impl IntoElement {
        let mut card = div().occlude().mt(px(2.)).min_w(px(200.)).p(px(4.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col()
            .on_mouse_down_out(cx.listener(|phone, _, _, cx| {
                phone.picking = false;
                cx.notify();
            }));
        for (nth, device) in devices.iter().enumerate() {
            let serial = device.serial.clone();
            let here = Some(&device.serial) == self.chosen.as_ref();
            card = card.child(div().id(("phone", nth)).h(px(32.)).px(px(8.)).flex().items_center().gap(px(8.)).rounded(px(8.)).cursor_pointer()
                .text_size(px(13.)).text_color(rgb(if here { INK } else { INK2 })).hover(|row| row.bg(rgb(HOVER)))
                .child(div().flex_1().min_w_0().truncate().child(device.name()))
                .child(div().flex_none().font_family(MONO).text_size(px(11.)).text_color(rgb(INK3)).child(if device.state == "device" { device.serial.clone() } else { device.state.clone() }))
                .on_click(cx.listener(move |phone, _, _, cx| phone.pick(serial.clone(), cx))));
        }
        dropped("phone-list", card)
    }

    /// Android's three keys, under the phone.
    fn keys(&self, cx: &mut Context<Self>) -> gpui::Div {
        let live = matches!(self.state, State::Live);
        let key = |id: &'static str, glyph: &'static str, does: &'static str, kind: &'static str| -> Stateful<gpui::Div> {
            div().id(id).size(px(32.)).flex().flex_none().items_center().justify_center().rounded(px(8.))
                .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
                .when(live, |key| key.cursor_pointer().hover(|key| key.bg(rgb(HOVER))))
                .when(!live, |key| key.opacity(0.4))
                .child(icon(glyph, 16, INK2))
                .tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(does).build(window, cx))
                .on_click(cx.listener(move |phone, _, _, _| phone.send(input::button(kind))))
        };
        div().w_full().h(px(44.)).flex_none().flex().items_center().justify_center().gap(px(28.))
            .child(key("phone-back", "chevron-left", "Back (right click, Esc)", "back"))
            .child(key("phone-home", "home", "Home (middle click)", "home"))
            .child(key("phone-apps", "layers", "Recent apps", "appswitch"))
    }
}

impl Drop for Phone {
    fn drop(&mut self) {
        if let Some(watching) = self.watching.take() {
            let _ = watching.shutdown(std::net::Shutdown::Both);
        }
    }
}

impl Render for Phone {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        self.scale = window.scale_factor();
        if !self.began {
            self.begin(window, cx);
        }
        // Drawn again after it was paused unseen: the window is in view.
        if matches!(self.state, State::Paused) && window.is_visible() {
            cx.defer_in(window, |phone, window, cx| if window.is_visible() { phone.seen(true, cx) });
        }
        let (room, told, seq, unpainted) = (self.room.clone(), self.told.clone(), self.seq, self.unpainted.clone());
        if times() && told.get().0 != seq {
            say("drawn", seq, &[]);
            told.set((seq, told.get().1));
        }
        let (w, h) = self.size;
        // The phone's shape: its picture's, else a phone's.
        let ratio = if w > 0 && h > 0 { w as f32 / h as f32 } else { 9. / 20. };
        let focused = self.focus.is_focused(window);
        let says = self.says();
        let dim = says.is_some();
        let screen = div().relative().max_w_full().max_h_full().h_full().aspect_ratio(ratio).rounded(px(14.)).overflow_hidden().bg(rgb(GROUND))
            .border_1().border_color(if focused && !dim { rgb(INK3) } else { edge2() })
            .child(canvas(move |bounds, _, _| {
                room.set(Some(bounds));
                unpainted.set(None);
                if times() && told.get().1 != seq {
                    say("painted", seq, &[]);
                    told.set((told.get().0, seq));
                }
            }, |_, _, _, _| {}).absolute().size_full())
            .children(self.picture.clone().map(|shown| img(shown).size_full().object_fit(ObjectFit::Contain).when(dim, |picture| picture.opacity(0.25))))
            .children(says.map(|(title, detail, again)| div().absolute().size_full().p(px(20.)).flex().flex_col().items_center().justify_center().gap(px(8.)).text_center()
                .child(icon("smartphone", 20, INK3))
                .child(div().text_size(px(13.)).text_color(rgb(INK)).child(title))
                .when(!detail.is_empty(), |says| says.child(div().text_size(px(12.)).text_color(rgb(INK3)).child(detail)))
                .when(again, |says| says.child(div().id("phone-again").mt(px(4.)).h(px(28.)).px(px(10.)).flex().items_center().rounded(px(8.)).cursor_pointer()
                    .border_1().border_color(edge2()).text_size(px(12.5)).text_color(rgb(INK)).hover(|key| key.bg(rgb(HOVER)))
                    .child("Try again")
                    .on_click(cx.listener(|phone, _, _, cx| {
                        phone.state = State::Idle;
                        phone.list(cx);
                        phone.start(cx);
                    }))))));
        // The keyboard is the phone's while its screen has it, from a press on it.
        let screen = screen.id("phone-screen").track_focus(&self.focus).key_context(CONTEXT)
            .on_key_down(cx.listener(Self::key))
            .on_key_up(cx.listener(|phone, event: &KeyUpEvent, _, _| phone.key_up(event)))
            .on_action(cx.listener(|phone, _: &Forward, _, _| phone.tab(0)))
            .on_action(cx.listener(|phone, _: &Back, _, _| phone.tab(0x1)))
            .on_mouse_down(MouseButton::Left, cx.listener(Self::press))
            .on_mouse_down(MouseButton::Right, cx.listener(Self::press))
            .on_mouse_down(MouseButton::Middle, cx.listener(Self::press))
            .on_scroll(cx.listener(|phone, event: &ScrollEvent, _, _| phone.wheel(event)));
        // A press that began on the screen goes on, and ends, wherever the pointer goes.
        div().id("phone").size_full().flex().flex_col()
            .on_mouse_move(cx.listener(|phone, event: &MouseMoveEvent, _, _| phone.drag(event)))
            .on_mouse_up(MouseButton::Left, cx.listener(|phone, event: &gpui::MouseUpEvent, _, _| phone.let_go(Some(event.position))))
            .on_mouse_up_out(MouseButton::Left, cx.listener(|phone, event: &gpui::MouseUpEvent, _, _| phone.let_go(Some(event.position))))
            .child(self.head(cx))
            .child(div().flex_1().min_h_0().w_full().px(px(16.)).flex().items_center().justify_center().child(screen))
            .child(self.keys(cx))
    }
}

/// The capture size to ask for: the phone's height where it is drawn, in the display's pixels, as
/// the engine's ladder has it (1024 at least), and no more than 1280, which one decoding thread
/// keeps up with at 120 pictures a second.
fn capture(room: Option<Bounds<Pixels>>, scale: f32) -> u32 {
    let tall = room.map_or(1024., |room| f32::from(room.size.height) * scale);
    (tall.round() as u32).clamp(1024, 1280)
}

/// An Android key for a key of the keyboard: the ones that edit and move, and with Ctrl or Alt
/// (`chord`) a letter or digit as itself, so Ctrl A selects all.
fn keycode(key: &str, chord: bool) -> Option<u32> {
    Some(match key {
        "enter" => 66,
        "backspace" => 67,
        "delete" => 112,
        "tab" => 61,
        "up" => 19,
        "down" => 20,
        "left" => 21,
        "right" => 22,
        "home" => 122,
        "end" => 123,
        "pageup" => 92,
        "pagedown" => 93,
        _ if chord => {
            let mut chars = key.chars();
            match (chars.next(), chars.next()) {
                (Some(c @ 'a'..='z'), None) => 29 + (c as u32 - 'a' as u32),
                (Some(c @ '0'..='9'), None) => 7 + (c as u32 - '0' as u32),
                _ => return None,
            }
        }
        _ => return None,
    })
}

/// Android's meta state for the keys held.
fn meta(mods: &gpui::Modifiers) -> u32 {
    (if mods.shift { 0x1 } else { 0 }) | (if mods.alt { 0x2 } else { 0 }) | (if mods.control { 0x1000 } else { 0 })
}

/// A request line, with an id of its own: the engine keys what it has seen by it.
fn request(op: &str, payload: Value) -> String {
    static SENT: AtomicU64 = AtomicU64::new(0);
    let n = SENT.fetch_add(1, Relaxed);
    let now = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |d| d.as_nanos());
    let id = format!("{:08x}-{:04x}-4{:03x}-9{:03x}-{:012x}", (now >> 32) as u32, (now >> 16) as u16, now as u16 & 0xfff, std::process::id() as u16 & 0xfff, n & 0xffff_ffff_ffff);
    format!("{}\n", json!({"v": 1, "id": id, "actor": "user", "op": op, "payload": payload}))
}

/// A connection of the tab's own, on which the engine says when adb sees a phone come or go
/// (`device.changed`, which adb's watch sends while this asks for it). Shut, the watch ends.
fn watch(changed: async_channel::Sender<()>) -> std::io::Result<UnixStream> {
    let mut stream = UnixStream::connect(crate::link::socket())?;
    stream.write_all((request("bus.subscribe", json!({"events": ["device.changed"]})) + &request("device.watch", json!({"on": true}))).as_bytes())?;
    let read = stream.try_clone()?;
    std::thread::Builder::new().name("phone-watch".into()).spawn(move || {
        for line in BufReader::new(read).lines() {
            let Ok(line) = line else { return };
            if line.contains(r#""ev":"device.changed""#) && changed.try_send(()).is_err() && changed.is_closed() {
                return;
            }
        }
    })?;
    Ok(stream)
}

/// Starts mirroring `serial` at `size` on a connection of its own: its pictures are read, decoded
/// and made BGRA on one thread, input written on another. What it hears goes to `told`.
fn open(serial: &str, size: u32, shared: Arc<Shared>, told: async_channel::Sender<Heard>) -> std::io::Result<(UnixStream, mpsc::Sender<Value>)> {
    let stream = UnixStream::connect(crate::link::socket())?;
    let (mut out, read) = (stream.try_clone()?, stream.try_clone()?);
    out.write_all(request("device.mirror.start", json!({"device": serial, "max_size": size})).as_bytes())?;
    let mirror = Arc::new(AtomicI64::new(0));
    let (input, inputs) = mpsc::channel::<Value>();
    let (sent_to, resync) = (mirror.clone(), input.clone());
    std::thread::Builder::new().name("phone".into()).spawn(move || {
        let over = pictures(read, &sent_to, &shared, &told, &resync);
        let _ = told.send_blocking(over);
    })?;
    std::thread::Builder::new().name("phone-input".into()).spawn(move || write_input(out, &mirror, inputs))?;
    Ok((stream, input))
}

/// Writes input as it comes, a burst at once: moves that piled up behind a slow write go as the
/// newest, downs and ups never dropped (`input::coalesce`).
fn write_input(mut out: UnixStream, mirror: &AtomicI64, inputs: mpsc::Receiver<Value>) {
    while let Ok(first) = inputs.recv() {
        let id = mirror.load(Relaxed);
        let batch = input::coalesce(std::iter::once(first).chain(inputs.try_iter()).collect());
        if id == 0 {
            continue;
        }
        let lines: String = batch.iter().map(|event| request("device.mirror.input", json!({"mirror_id": id, "event": event}))).collect();
        if out.write_all(lines.as_bytes()).is_err() {
            return;
        }
        if times() {
            for event in &batch {
                say("sent", 0, &[("action", event["action"].as_i64().unwrap_or(-1)), ("x", event["x"].as_i64().unwrap_or(-1)), ("y", event["y"].as_i64().unwrap_or(-1))]);
            }
        }
    }
}

/// One line from the engine on the mirror's connection: a frame of the mirror, or an answer.
#[derive(Deserialize)]
struct Line<'a> {
    #[serde(default)]
    stream: &'a str,
    #[serde(default)]
    seq: u64,
    #[serde(borrow, default)]
    data: Option<&'a serde_json::value::RawValue>,
    #[serde(default)]
    id: &'a str,
    #[serde(default)]
    ok: bool,
    #[serde(borrow, default)]
    result: Option<&'a serde_json::value::RawValue>,
    #[serde(borrow, default)]
    error: Option<&'a serde_json::value::RawValue>,
}

/// Reads the mirror's connection until it ends, and says how it did. Every packet is decoded, as
/// each picture is built on the ones before; only the newest picture is made BGRA, and one with
/// a newer packet already waiting behind it ([`newer`]) is not made at all.
fn pictures(read: UnixStream, mirror: &AtomicI64, shared: &Shared, told: &async_channel::Sender<Heard>, resync: &mpsc::Sender<Value>) -> Heard {
    use base64::Engine as _;
    let gone = || Heard::Over("The mirror stopped".into(), "Relay's engine closed the connection.".into(), false);
    let mut reader = BufReader::with_capacity(1 << 20, read);
    let (mut text, mut packet) = (Vec::with_capacity(1 << 16), Vec::with_capacity(1 << 16));
    let (mut gate, mut units) = (Gate::default(), Assembler::default());
    let mut decoder: Option<avcodec::Decoder> = None;
    // A damaged unit breaks the pictures after it until the next key frame: one is asked for,
    // once, until a picture decodes again.
    let mut asked = false;
    loop {
        text.clear();
        match reader.read_until(b'\n', &mut text) {
            Ok(0) | Err(_) => return gone(),
            Ok(_) => {}
        }
        let at = times().then(now);
        let Ok(line) = serde_json::from_slice::<Line>(&text) else { continue };
        if line.stream != "mirror" {
            // The answer to the start, once: anything after is an input's.
            if !line.id.is_empty() && mirror.load(Relaxed) == 0 {
                if !line.ok {
                    let error: Value = line.error.and_then(|error| serde_json::from_str(error.get()).ok()).unwrap_or_default();
                    let code = error["code"].as_str().unwrap_or_default();
                    let mut detail = sentence(error["message"].as_str().unwrap_or("The engine refused it."));
                    if let Some(hint) = error["hint"].as_str().filter(|hint| !hint.is_empty()) {
                        detail = format!("{detail} {}", sentence(hint));
                    }
                    return Heard::Over(ended(code).into(), detail.into(), code == "device.none");
                }
                let result: Value = line.result.and_then(|result| serde_json::from_str(result.get()).ok()).unwrap_or_default();
                mirror.store(result["mirror_id"].as_i64().unwrap_or(-1), Relaxed);
                let size = (result["width"].as_i64().unwrap_or(0) as i32, result["height"].as_i64().unwrap_or(0) as i32);
                let _ = told.send_blocking(Heard::Started(size));
            }
            continue;
        }
        let Some(data) = line.data.map(|data| data.get()) else { continue };
        let Some(encoded) = data.strip_prefix('"').and_then(|data| data.strip_suffix('"')) else {
            // The mirror's state: the last one ends it.
            let status: Value = serde_json::from_str(data).unwrap_or_default();
            let state = status["state"].as_str().unwrap_or_default();
            if matches!(state, "stopped" | "failed" | "lost") {
                let code = status["code"].as_str().unwrap_or_default();
                return match state {
                    "lost" => Heard::Over("The phone disconnected".into(), "It mirrors again when it is back. Check the cable, or that USB debugging is still on.".into(), true),
                    "stopped" => Heard::Over("The mirror stopped".into(), "Something outside this window ended it.".into(), false),
                    _ => Heard::Over(ended(code).into(), sentence(status["message"].as_str().unwrap_or_default()).into(), false),
                };
            }
            let _ = told.send_blocking(Heard::Status(status));
            continue;
        };
        packet.clear();
        if base64::engine::general_purpose::STANDARD.decode_vec(encoded, &mut packet).is_err() {
            continue;
        }
        if let Some(at) = at {
            say("in", line.seq, &[("bytes", packet.len() as i64), ("read", at as i64)]);
        }
        // Every packet counts toward the gate's sequence, even one with nothing in it.
        let config = packet.first().is_some_and(|flags| flags & CONFIG != 0);
        match gate.admit(line.seq, config) {
            Admit::Write => {}
            Admit::Skip => continue,
            Admit::Reset => {
                let _ = resync.send(input::reset_video());
                continue;
            }
        }
        let Some(unit) = split(&packet).and_then(|(flags, payload)| units.push(flags, payload)) else { continue };
        let decoder = match &mut decoder {
            Some(decoder) => decoder,
            None => match avcodec::Decoder::new() {
                Ok(made) => decoder.insert(made),
                Err(why) => {
                    let title = if why.starts_with(avcodec::MISSING) { "The video decoder is missing" } else { "The mirror stopped" };
                    return Heard::Over(title.into(), why.into(), false);
                }
            },
        };
        let picture = match decoder.decode(&unit) {
            Ok(Some(picture)) => {
                asked = false;
                picture
            }
            Ok(None) => continue,
            Err(damaged) => {
                if times() {
                    say("damaged", line.seq, &[("code", damaged.0 as i64)]);
                }
                if !asked {
                    asked = true;
                    let _ = resync.send(input::reset_video());
                }
                continue;
            }
        };
        if times() {
            say("dec", line.seq, &[("sig", signature(&picture))]);
        }
        // A newer picture's packet already here whole: this one would be replaced before it was seen.
        if newer(reader.buffer()) {
            if times() {
                say("stale", line.seq, &[]);
            }
            continue;
        }
        let (width, height) = (picture.width, picture.height);
        let bgra = picture.bgra();
        let Some(frame) = image::RgbaImage::from_raw(width as u32, height as u32, bgra) else { continue };
        let image = Arc::new(RenderImage::new(vec![image::Frame::new(frame)]));
        if times() {
            say("bgra", line.seq, &[("w", width as i64), ("h", height as i64)]);
        }
        *shared.newest.lock().unwrap() = Some(Shot { image, size: (width as i32, height as i32), seq: line.seq });
        if !shared.woken.swap(true, Relaxed) && told.send_blocking(Heard::Picture).is_err() {
            return gone();
        }
    }
}

/// Whether what was read and not yet taken holds a newer picture's packet whole. Answers to input
/// come on the same connection, between the pictures, and are no reason to drop one.
fn newer(waiting: &[u8]) -> bool {
    waiting.windows(8).position(|at| at == br#""data":""#).is_some_and(|at| waiting[at..].contains(&b'\n'))
}

/// For `V5_TIMES`: the light of the picture's status bar, in hundredths of a level, to find the
/// first picture that answers a touch (a phone's lock screen hides it as soon as a finger moves).
fn signature(picture: &avcodec::Picture) -> i64 {
    let (w, h) = (picture.width, picture.height);
    let (mut sum, mut n) = (0i64, 0i64);
    for row in (h / 200..h * 9 / 200).step_by(2) {
        for x in (0..w).step_by(2) {
            sum += picture.y.0[row * picture.y.1 + x] as i64;
            n += 1;
        }
    }
    sum * 100 / n.max(1)
}

/// The title for how a mirror ended, by the engine's code: what broke, in the person's words.
fn ended(code: &str) -> &'static str {
    match code {
        "device.none" => "The phone isn't connected",
        "device.not_ready" => "The phone isn't ready: allow USB debugging on it",
        "device.mirror_push_failed" => "Couldn't copy the screen server to the phone",
        "device.mirror_forward_failed" => "adb couldn't open a tunnel to the phone",
        "device.mirror_spawn_failed" | "device.mirror_ended" => "The screen server didn't start",
        "device.mirror_stream_failed" => "The screen stream stopped",
        "device.mirror_control_lost" => "Input could no longer reach the phone",
        "device.mirror_server_missing" | "device.mirror_server_mismatch" => "Relay is missing its screen server",
        "device.size_failed" | "device.size_timeout" => "The phone didn't say its screen size",
        "device.adb_timeout" | "device.adb_failed" | "device.adb_missing" => "adb isn't answering",
        _ => "The mirror stopped",
    }
}

/// The engine's words as a sentence: a capital first, a stop last.
fn sentence(text: &str) -> String {
    let text = text.trim();
    let mut out = text.to_string();
    if let Some(first) = out.get(..1) {
        out.replace_range(..1, &first.to_uppercase());
    }
    if !out.is_empty() && !out.ends_with(['.', '!', '?']) {
        out.push('.');
    }
    out
}

/// Whether `V5_TIMES` asks for each picture's times on standard error.
fn times() -> bool {
    static ON: std::sync::OnceLock<bool> = std::sync::OnceLock::new();
    *ON.get_or_init(|| std::env::var_os("V5_TIMES").is_some())
}

/// `CLOCK_MONOTONIC` in nanoseconds, the clock every line of `V5_TIMES` is stamped with.
fn now() -> u64 {
    let mut at = libc::timespec { tv_sec: 0, tv_nsec: 0 };
    // SAFETY: a valid, writable timespec; CLOCK_MONOTONIC always exists on Linux.
    unsafe { libc::clock_gettime(libc::CLOCK_MONOTONIC, &mut at) };
    at.tv_sec as u64 * 1_000_000_000 + at.tv_nsec as u64
}

/// One line of `V5_TIMES`: what happened to picture `seq`, and when.
fn say(what: &str, seq: u64, more: &[(&str, i64)]) {
    let mut line = format!(r#"{{"phone":"{what}","seq":{seq},"t":{}"#, now());
    for (key, value) in more {
        line.push_str(&format!(r#","{key}":{value}"#));
    }
    eprintln!("{line}}}");
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn keys_go_to_the_phone_as_android_names_them() {
        assert_eq!(keycode("enter", false), Some(66));
        assert_eq!(keycode("backspace", false), Some(67));
        assert_eq!(keycode("a", false), None, "a letter alone is typed as text");
        assert_eq!(keycode("a", true), Some(29));
        assert_eq!(keycode("z", true), Some(54));
        assert_eq!(keycode("0", true), Some(7));
        assert_eq!(keycode("f1", true), None);
        let mods = gpui::Modifiers { control: true, shift: true, ..Default::default() };
        assert_eq!(meta(&mods), 0x1001);
    }

    #[test]
    fn a_capture_follows_the_room_within_what_decodes_in_time() {
        assert_eq!(capture(None, 1.), 1024);
        let room = |tall: f32| Some(Bounds::new(gpui::point(px(0.), px(0.)), gpui::size(px(400.), px(tall))));
        assert_eq!(capture(room(600.), 1.), 1024);
        assert_eq!(capture(room(1100.), 1.), 1100);
        assert_eq!(capture(room(600.), 2.), 1200);
        assert_eq!(capture(room(2000.), 1.), 1280);
    }

    #[test]
    fn only_a_whole_newer_picture_drops_one() {
        assert!(!newer(b""));
        assert!(!newer(b"{\"v\":1,\"id\":\"a\",\"ok\":true,\"result\":{}}\n"), "an answer to input");
        assert!(!newer(b"{\"v\":1,\"stream\":\"mirror\",\"seq\":2,\"data\":{\"state\":\"running\"}}\n"), "the mirror's state");
        assert!(!newer(b"{\"v\":1,\"stream\":\"mirror\",\"seq\":2,\"data\":\"AAAB"), "a packet still coming");
        assert!(newer(b"{\"v\":1,\"stream\":\"mirror\",\"seq\":2,\"data\":\"AAAB\"}\n"));
    }

    /// An H.264 stream from FFmpeg's `source` as the scrcpy server sends it: one codec config
    /// packet, then one packet per picture. `None` where there is no `ffmpeg` with libx264 (the
    /// tests alone use the command; the window needs only libavcodec). v4's, in its tests.
    fn stream(source: &str) -> Option<Vec<Vec<u8>>> {
        let output = std::process::Command::new("ffmpeg")
            .args(["-hide_banner", "-loglevel", "error", "-f", "lavfi", "-i", source])
            .args(["-frames:v", "10", "-c:v", "libx264", "-pix_fmt", "yuv420p", "-bf", "0", "-f", "h264", "pipe:1"])
            .output()
            .ok()?;
        if !output.status.success() || output.stdout.is_empty() {
            return None;
        }
        let stream = output.stdout;
        let mut starts = Vec::new();
        let mut i = 0;
        while i + 3 <= stream.len() {
            if stream[i..i + 3] == [0, 0, 1] {
                starts.push((if i > 0 && stream[i - 1] == 0 { i - 1 } else { i }, i + 3));
                i += 3;
            } else {
                i += 1;
            }
        }
        let (mut out, mut config, mut pending) = (Vec::new(), vec![CONFIG], vec![0u8]);
        for (n, &(start, body)) in starts.iter().enumerate() {
            let nal = &stream[start..starts.get(n + 1).map_or(stream.len(), |next| next.0)];
            match stream[body] & 0x1f {
                7 | 8 => config.extend_from_slice(nal),
                9 => {}
                kind @ (1 | 5) => {
                    if config.len() > 1 {
                        out.push(std::mem::replace(&mut config, vec![CONFIG]));
                    }
                    if kind == 5 {
                        pending[0] = relay_client::mirror::decode::KEY;
                    }
                    pending.extend_from_slice(nal);
                    out.push(std::mem::replace(&mut pending, vec![0]));
                }
                _ => pending.extend_from_slice(nal),
            }
        }
        Some(out)
    }

    #[test]
    fn a_mirror_comes_out_as_its_newest_picture_in_the_windows_colours() {
        use base64::Engine as _;
        if let Err(missing) = avcodec::available() {
            return eprintln!("skipped: {missing}");
        }
        let Some(packets) = stream("color=c=red:size=64x128:rate=30") else { return eprintln!("skipped: no ffmpeg with libx264") };
        let (mut engine, window) = UnixStream::pair().unwrap();
        // The engine's lines as it writes them: the start's answer, the state, the pictures with
        // an answer to input between two of them, the end.
        let mut lines = vec![r#"{"v":1,"id":"a","ok":true,"result":{"mirror_id":7,"width":64,"height":128}}"#.to_string()];
        lines.push(r#"{"v":1,"stream":"mirror","mirror_id":7,"seq":0,"data":{"state":"running","width":64,"height":128,"name":"Pixel"}}"#.into());
        for (n, packet) in packets.iter().enumerate() {
            lines.push(format!(r#"{{"v":1,"stream":"mirror","mirror_id":7,"seq":{},"data":"{}"}}"#, n + 1, base64::engine::general_purpose::STANDARD.encode(packet)));
            if n == 3 {
                lines.push(r#"{"v":1,"id":"b","ok":true,"result":{}}"#.into());
            }
        }
        lines.push(r#"{"v":1,"stream":"mirror","mirror_id":7,"seq":0,"data":{"state":"stopped","width":64,"height":128}}"#.into());
        let writer = std::thread::spawn(move || engine.write_all((lines.join("\n") + "\n").as_bytes()));
        let (shared, mirror, (told, heard), (resync, resyncs)) = (Shared::default(), AtomicI64::new(0), async_channel::unbounded(), mpsc::channel());
        let over = pictures(window, &mirror, &shared, &told, &resync);
        writer.join().unwrap().unwrap();
        assert!(matches!(over, Heard::Over(..)), "a stopped mirror ends the read");
        assert_eq!(mirror.load(Relaxed), 7);
        assert!(resyncs.try_recv().is_err(), "a whole stream asks for no key frame");
        let heard: Vec<_> = std::iter::from_fn(|| heard.try_recv().ok()).collect();
        assert!(matches!(heard[..2], [Heard::Started((64, 128)), Heard::Status(_)]));
        let shot = shared.newest.lock().unwrap().take().expect("the newest picture waits for the window");
        assert_eq!((shot.size, shot.seq), ((64, 128), packets.len() as u64));
        // Red, as the phone shows it: BGRA.
        let middle = &shot.image.as_bytes(0).unwrap()[(64 * 64 + 32) * 4..][..4];
        assert!(middle[0] < 8 && middle[1] < 8 && middle[2] > 245 && middle[3] == 255, "{middle:?}");
    }

    #[test]
    fn ends_read_as_sentences_with_titles_of_their_own() {
        assert_eq!(ended("device.mirror_push_failed"), "Couldn't copy the screen server to the phone");
        assert_eq!(ended("device.something_new"), "The mirror stopped");
        assert_eq!(sentence("device R5 is not connected"), "Device R5 is not connected.");
        assert_eq!(sentence(""), "");
    }
}

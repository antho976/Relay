//! Notes (design 55, sheet 16): lists of things to fix, each with the pictures that show it,
//! handed to a chat as they stand. One column: a line per item, Enter for the next, a picture
//! pasted or dropped onto the line it belongs to. The stored note is the Markdown v4 writes
//! (`relay_chat::note`), so both windows read the same notes. Handed over (`notes.hand`), a
//! note's items are the chat's plan, and each item is ticked when the plan says it is done.
//! A note is pinned to the top of the list, moved to another project from its project's name,
//! and its items put in another order by their numbers (dragged, or Alt with Up or Down).
//! Notes is a window of its own ([`Own`]), opened from the side list and brought forward when
//! it is open already; closed, it opens again on the note it had in view. Copy puts a note on
//! the clipboard as its words and its pictures (`clip`).
use std::cell::RefCell;
use std::collections::{HashMap, HashSet};
use std::ops::Range;
use std::path::{Path, PathBuf};
use std::rc::Rc;
use std::sync::{Arc, Mutex};
use std::time::Duration;

use gpui::{
    AnyElement, AnyWindowHandle, App, Bounds, ClipboardEntry, Context, Div, Entity, EventEmitter, ExternalPaths, Focusable, FontWeight, ImageFormat, MouseButton, ObjectFit,
    RenderImage, SharedString, Subscription, Task, UniformListScrollHandle, WeakEntity, Window, div, img, prelude::*, px, rgb, size, uniform_list,
};
use gpui_component::input::{Backspace, InputEvent, MoveDown, MoveUp, Paste, Position, Textarea, TextareaState};
use gpui_component::scroll::ScrollableElement as _;
use relay_chat::note::{self, Item};
use serde_json::{Value, json};

use crate::chat::{key, primary};
use crate::icons::icon;
use crate::link::{Link, Refused};
use crate::kits::edged;
use crate::lazy::{Heights, Stands, lazy};
use crate::terminal::corner;
use crate::theme::*;

/// What Notes asks of the main window: show this chat, given whole when it was just made.
pub struct Opened {
    pub session: String,
    pub chat: Option<Value>,
}

struct Listed {
    id: i64,
    project: i64,
    title: String,
    updated: String,
    pinned: bool,
}

/// A chat a note can be handed to.
struct Talk {
    session: String,
    project: i64,
    title: String,
    state: String,
}

/// The list open under one of Notes' keys.
#[derive(Clone, Copy, PartialEq)]
enum Menu {
    New,
    Move,
    Hand,
}

/// Lines of a note just opened that are drawn at once: a screen of them.
const FIRST: usize = 40;

/// A line picked up by its number, to be put down in another's place.
struct Carried(usize);

/// What follows the pointer while a line is carried: its words.
struct Ghost(SharedString);

impl Render for Ghost {
    fn render(&mut self, _: &mut Window, _: &mut Context<Self>) -> impl IntoElement {
        div().max_w(px(360.)).px(px(10.)).py(px(6.)).rounded(px(8.)).bg(rgb(CARD)).border_1().border_color(edge2()).text_size(px(13.)).text_color(rgb(INK)).truncate().child(self.0.clone())
    }
}

/// Pinned notes first, then the newest.
fn sorted(list: &mut [Listed]) {
    list.sort_by(|a, b| b.pinned.cmp(&a.pinned).then_with(|| b.updated.cmp(&a.updated)));
}

/// Where a line carried from `from` and put down on `to` lands among `count` lines, the last
/// of which stays last: it is where the next thing is written.
fn landing(from: usize, to: usize, count: usize) -> Option<usize> {
    let to = to.min(count.checked_sub(2)?);
    (from + 1 < count && from != to).then_some(to)
}

/// A note handed to a chat, as `notes.hands` says it.
#[derive(Clone, Default)]
struct Hand {
    session: String,
    items: Vec<String>,
    done: Vec<String>,
    doing: Option<String>,
}

/// One of what `notes.hands` answers, by its note.
fn hand_of(hand: &Value) -> Option<(i64, Hand)> {
    let texts = |list: &Value| list.as_array().into_iter().flatten().filter_map(|text| text.as_str().map(str::to_string)).collect::<Vec<_>>();
    Some((hand["note_id"].as_i64()?, Hand {
        session: hand["session"].as_str()?.to_string(), items: texts(&hand["items"]), done: texts(&hand["done"]), doing: hand["doing"].as_str().map(str::to_string),
    }))
}

/// One item being written: its words and its pictures.
struct Line {
    field: Entity<TextareaState>,
    pictures: Vec<String>,
    _sub: Subscription,
}

/// The note in view.
struct Open {
    id: i64,
    project: i64,
    title: Entity<TextareaState>,
    lines: Vec<Line>,
    /// When it was last changed, as last read or saved here: later than this, someone else wrote.
    at: String,
    /// What its words were typed on: the note as last read, merged or sent from here. A write
    /// sends it as what it expects the note to be (`notes.update`'s `expected`).
    base: Stored,
    dirty: bool,
    /// Writes of it not answered yet; while one is, no other answer lands in its lines.
    out: u32,
    /// The typing paused while a write was out: the answer writes again.
    again: bool,
    /// The list has had it: gone from the list after, it was deleted elsewhere.
    listed: bool,
    /// A read of it failed: it is not read again until the engine says something of it
    /// (`heard`), or `recheck` would ask at every frame.
    stuck: bool,
    _sub: Subscription,
}

/// A note as the engine has it, as far as this window knows: what is typed in it is typed on this.
#[derive(Clone, Default, PartialEq)]
struct Stored {
    title: Value,
    body: String,
}

impl Stored {
    fn of(note: &Value) -> Self {
        Stored { title: note["title"].clone(), body: note["body"].as_str().unwrap_or_default().to_string() }
    }

    /// Its title as words: none and empty are one.
    fn named(&self) -> &str {
        self.title.as_str().unwrap_or_default().trim()
    }
}

/// The note in view as the engine answered it, for its lines (`Notes::land`).
struct Land {
    id: i64,
    now: Stored,
    at: String,
    /// It was changed here and elsewhere at once: that is said.
    merged: bool,
}

pub struct Notes {
    link: Arc<Link>,
    /// Each project's id, name and folder.
    projects: Vec<(i64, String, String)>,
    list: Vec<Listed>,
    hands: HashMap<i64, Hand>,
    /// Steps a chat's plan ticked while the notes were open, by note, and when: their check
    /// appears (`theme::appears`) while that is fresh. A note opened with ticks shows them still.
    ticked: HashMap<(i64, String), std::time::Instant>,
    /// The chats, most recently used first.
    chats: Vec<Talk>,
    open: Option<Open>,
    /// The save that waits for typing to pause.
    saving: Option<Task<()>>,
    /// Answers for the note in view that came while it was not drawn: landed when it is.
    landing: Vec<Land>,
    /// Projects whose notes' hands are to be read again: a plan there changed.
    plans: Vec<i64>,
    /// A note is being read (`pick`).
    fetching: bool,
    /// The note being moved to another project, until the engine answers.
    moving: Option<i64>,
    /// The note's pictures made small, by path, when first drawn (`None` until then, and for a
    /// file that is gone): given back when another note is in view and when the window closes.
    small: HashMap<String, Option<Arc<RenderImage>>>,
    /// The note's SVGs, drawn whole from their files: true once found a plain file to read.
    whole: HashMap<String, bool>,
    menu: Option<Menu>,
    /// The note deleted last, until something else is done: it can come back.
    deleted: Option<(i64, String)>,
    /// A note is being handed over: what is said while it is.
    handing: Option<&'static str>,
    error: Option<String>,
    reading: bool,
    stale: bool,
    /// The note to put in view once the list is read, when none is.
    wanted: Option<i64>,
    /// The note just copied, said on its key for a moment.
    copied: Option<(i64, Task<()>)>,
    /// How high each line of the note in view is.
    heights: Heights,
    scroll: UniformListScrollHandle,
}

impl EventEmitter<Opened> for Notes {}

/// Notes in a window of its own, while there is one: the window and what it shows; that Notes
/// until the shell hears what it asks; the note it had in view when it closed.
#[derive(Default)]
pub struct Apart {
    window: Option<(AnyWindowHandle, WeakEntity<Notes>)>,
    unheard: Option<Entity<Notes>>,
    last: Option<i64>,
}

impl gpui::Global for Apart {}

impl Apart {
    /// The window Notes is in, when it is in one.
    pub fn window(cx: &App) -> Option<AnyWindowHandle> {
        cx.try_global::<Apart>().and_then(|apart| apart.window.as_ref().map(|own| own.0))
    }

    /// The Notes of a window just opened, once: what it asks of the main window is heard there.
    pub fn unheard(cx: &mut App) -> Option<Entity<Notes>> {
        cx.try_global::<Apart>().is_some_and(|apart| apart.unheard.is_some()).then(|| cx.global_mut::<Apart>().unheard.take()).flatten()
    }

    /// What the engine said, for the Notes of the window.
    pub fn heard(event: &str, payload: &Value, cx: &mut App) {
        if !matches!(event, "chat.changed" | "notes.changed" | "notes.deleted" | "chat.plan.changed" | "bus.lagged") {
            return;
        }
        let own = cx.try_global::<Apart>().and_then(|apart| apart.window.as_ref()?.1.upgrade());
        let mut open = Vec::new();
        if let Some(notes) = own {
            notes.update(cx, |notes, cx| {
                notes.heard(event, payload, cx);
                open.extend(notes.open.as_ref().map(|open| open.id));
            });
        }
        // The engine may be back: what did not land is written again, a note in view's from its
        // lines (`Notes::heard`).
        if event == "bus.lagged" {
            Writing::again(open, cx);
        }
    }
}

/// What is typed in a note, to be stored, and what it was typed on.
struct Typed {
    id: i64,
    typed: Stored,
    base: Stored,
}

/// Each note's last write that did not land: what it sent, and what that was typed on.
type Failed = Mutex<HashMap<i64, (Stored, Stored)>>;

fn held<T>(mutex: &Mutex<T>) -> std::sync::MutexGuard<'_, T> {
    mutex.lock().unwrap_or_else(|poisoned| poisoned.into_inner())
}

impl Typed {
    /// Stores it while the note is still what it was typed on. When it was changed elsewhere
    /// meanwhile, both are kept (`note::merge`) and that is stored. The note as stored, and
    /// whether it was merged.
    fn write(self, link: &Link, failed: &Failed) -> Result<(Value, bool), Refused> {
        let Typed { id, typed, mut base } = self;
        // Typed on a write that never landed: on what that one was typed on.
        if let Some((_, under)) = held(failed).remove(&id).filter(|(sent, _)| *sent == base) {
            base = under;
        }
        let written = (|| {
            let (mut sending, mut expected) = (typed.clone(), base.clone());
            for merged in [false, true, true, true] {
                let ask = json!({"note_id": id, "title": sending.title, "body": sending.body, "expected": {"title": expected.title, "body": expected.body}});
                match link.call("notes.update", ask) {
                    Err(refused) if refused.code == "notes.edit_conflict" => {}
                    done => return done.map(|note| (note, merged)),
                }
                let theirs = Stored::of(&link.call("notes.get", json!({"note_id": id}))?);
                let items = note::merge(&note::items(&base.body), &note::items(&typed.body), &note::items(&theirs.body));
                let title = if typed.named() != base.named() { typed.title.clone() } else { theirs.title.clone() };
                (sending, expected) = (Stored { title, body: note::body(&items) }, theirs);
            }
            Err(Refused { code: "notes.edit_conflict".into(), message: "The note kept changing elsewhere as it was stored.".into(), hint: None })
        })();
        if written.is_err() {
            held(failed).insert(id, (typed, base));
        }
        written
    }
}

/// Notes' requests that read or write a note, one after the other in the order they were asked:
/// a note is written in the order it was typed and read after what was written of it. Each runs
/// off the window's thread, and the window waits for those still running as it quits (`main`): a
/// task of its own would never run again then, and the last words typed would be lost.
#[derive(Default)]
pub struct Writing {
    running: Rc<RefCell<Vec<Task<()>>>>,
    /// The end of the last one asked, which the next waits for.
    last: Option<async_channel::Receiver<()>>,
    failed: Arc<Failed>,
    /// The window's link, which they go on: what failed is written again on it (`again`).
    link: Option<Arc<Link>>,
}

impl gpui::Global for Writing {}

impl Writing {
    /// Runs `ask` once those asked before it have answered; its answer comes back on what this
    /// returns.
    fn queue<T: Send + 'static>(link: Arc<Link>, cx: &mut App, ask: impl FnOnce(&Link, &Failed) -> T + Send + 'static) -> async_channel::Receiver<T> {
        let (answer, answered) = async_channel::bounded(1);
        let (ended, end) = async_channel::bounded::<()>(1);
        let executor = cx.background_executor().clone();
        let writing = cx.default_global::<Writing>();
        let (before, failed) = (writing.last.replace(end), writing.failed.clone());
        writing.link = Some(link.clone());
        let task = executor.spawn(async move {
            if let Some(before) = before {
                let _ = before.recv().await;
            }
            let _ = answer.try_send(ask(&link, &failed));
            drop(ended);
        });
        let mut running = writing.running.borrow_mut();
        running.retain(|task| !task.is_ready());
        running.push(task);
        answered
    }

    /// Stores what was typed in a note ([`Typed::write`]).
    fn write(link: Arc<Link>, typed: Typed, cx: &mut App) -> async_channel::Receiver<Result<(Value, bool), Refused>> {
        Writing::queue(link, cx, move |link, failed| typed.write(link, failed))
    }

    /// Writes again, as they were sent, the writes that did not land, but those of the notes in
    /// `open`, which their lines write: of a note left, they would be lost otherwise.
    fn again(open: Vec<i64>, cx: &mut App) {
        let writing = cx.default_global::<Writing>();
        let Some(link) = writing.link.clone() else { return };
        if held(&writing.failed).keys().all(|id| open.contains(id)) {
            return;
        }
        drop(Writing::queue(link, cx, move |link, failed| {
            let left: Vec<(i64, Stored, Stored)> = held(failed).iter().filter(|(id, _)| !open.contains(id)).map(|(id, (sent, under))| (*id, sent.clone(), under.clone())).collect();
            for (id, typed, base) in left {
                // On what it was typed on; failing again, it is kept again.
                let _ = Typed { id, typed, base }.write(link, failed);
            }
        }));
    }

    /// Waits for the writes still running, those begun as the windows close too.
    pub fn done(cx: &mut App) -> impl Future<Output = ()> + use<> {
        let running = cx.default_global::<Writing>().running.clone();
        async move {
            loop {
                let next = running.borrow_mut().pop();
                let Some(write) = next else { break };
                write.await;
            }
        }
    }
}

/// Notes' window: what is typed there is stored 0.7 s after the last key, and when it closes.
pub struct Own {
    notes: Entity<Notes>,
}

impl Own {
    /// Brings the Notes window forward, or opens it on the note it last had in view.
    pub fn show(link: Arc<Link>, projects: Vec<(i64, String, String)>, cx: &mut App) {
        if let Some(window) = Apart::window(cx)
            && window.update(cx, |_, window, _| window.activate_window()).is_ok()
        {
            return;
        }
        let last = cx.try_global::<Apart>().and_then(|apart| apart.last);
        Own::open(link, projects, last, cx);
    }

    /// The projects as they are now, for the Notes window while it is open: a project added
    /// since it opened is one a note can be started in, and its notes are read.
    pub fn projects(projects: Vec<(i64, String, String)>, cx: &mut App) {
        let Some(notes) = cx.try_global::<Apart>().and_then(|apart| apart.window.as_ref()?.1.upgrade()) else { return };
        notes.update(cx, |notes, cx| {
            if notes.projects != projects {
                // Another set of projects (one added or gone, not renamed): their notes are read.
                let ids = |list: &[(i64, String, String)]| list.iter().map(|project| project.0).collect::<HashSet<_>>();
                notes.stale |= ids(&notes.projects) != ids(&projects);
                notes.projects = projects;
                cx.notify();
            }
        });
    }

    /// Opens the window on `note`, or on the newest.
    fn open(link: Arc<Link>, projects: Vec<(i64, String, String)>, note: Option<i64>, cx: &mut App) {
        let options = gpui::WindowOptions {
            window_bounds: Some(gpui::WindowBounds::Windowed(Bounds::centered(None, size(px(1040.), px(720.)), cx))),
            window_min_size: Some(size(px(560.), px(320.))),
            window_decorations: Some(gpui::WindowDecorations::Client),
            app_id: Some("relay-desktop".into()),
            ..Default::default()
        };
        cx.open_window(options, move |window, cx| {
            let notes = cx.new(|cx| {
                let mut notes = Notes::made(link, projects, cx);
                notes.wanted = note;
                notes.read(window, cx);
                notes
            });
            let apart = cx.default_global::<Apart>();
            (apart.window, apart.unheard) = (Some((window.window_handle(), notes.downgrade())), Some(notes.clone()));
            let own = cx.new(|cx: &mut Context<Own>| {
                // However the window goes, what was typed is stored, and Notes opens again on the
                // note it had in view.
                cx.on_release(|own: &mut Own, cx| {
                    let last = own.notes.update(cx, |notes, cx| {
                        notes.flush(cx);
                        notes.open.as_ref().map(|open| open.id)
                    });
                    let apart = cx.default_global::<Apart>();
                    (apart.window, apart.unheard, apart.last) = (None, None, last);
                }).detach();
                Own { notes }
            });
            cx.new(|cx| gpui_component::Root::new(own, window, cx))
        }).detach_and_log_err(cx);
    }
}

impl Render for Own {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        crate::times::frame("notes", cx);
        // A bar across the top moves the window (twice, fills the screen); its keys at the right
        // end make it small, large and close it, as the main window's do.
        let maximized = window.is_maximized();
        let bar = div().id("bar").w_full().h(px(38.)).flex_none().flex().items_center().gap(px(2.)).pl(px(14.)).pr(px(6.)).border_b_1().border_color(edge())
            .on_mouse_down(MouseButton::Left, |event, window, _| {
                if event.click_count == 2 { window.zoom_window() } else { window.start_window_move() }
            })
            .child(icon("note", 15, INK3))
            .child(div().flex_1().min_w_0().pl(px(6.)).text_size(px(13.)).font_weight(FontWeight::MEDIUM).text_color(rgb(INK2)).child("Notes"))
            .child(corner("min", "minus", "Minimize").on_click(|_, window, _| window.minimize_window()))
            .child(corner("max", if maximized { "minimize" } else { "maximize" }, if maximized { "Restore" } else { "Maximize" }).on_click(|_, window, _| window.zoom_window()))
            .child(corner("close", "x", "Close Notes").on_click(|_, window, _| window.remove_window()));
        frame().child(crate::times::presses(div()).size_full().flex().flex_col().bg(rgb(PAGE)).text_color(rgb(INK)).font_family(SANS).text_size(px(13.))
            .child(bar)
            .child(div().flex_1().min_h_0().w_full().child(self.notes.clone())))
    }
}

/// A note as Markdown: its title over its items.
fn words(title: &str, items: &[Item]) -> String {
    match title.trim() {
        "" => note::body(items),
        title => format!("# {title}\n\n{}", note::body(items)),
    }
}

/// A note as the clipboard holds it: Markdown for what reads words, a page with the pictures in it
/// for what reads HTML, the first picture for what takes one, and the pictures' files.
/// The pictures whose files could not be read are left out, and counted.
fn clip(title: &str, items: &[Item]) -> (Vec<(&'static str, Vec<u8>)>, usize) {
    use base64::Engine as _;
    let text = words(title, items);
    let escape = |text: &str| text.replace('&', "&amp;").replace('<', "&lt;").replace('>', "&gt;");
    let mut html = String::new();
    if !title.trim().is_empty() {
        html.push_str(&format!("<h1>{}</h1>", escape(title.trim())));
    }
    html.push_str("<ol>");
    let (mut first, mut uris, mut missing) = (None, Vec::new(), 0);
    for item in items.iter().filter(|item| !item.text.trim().is_empty() || !item.pictures.is_empty()) {
        html.push_str(&format!("<li>{}", escape(item.text.trim()).replace('\n', "<br>")));
        for path in &item.pictures {
            // A picture's path is anyone's to write (agents write notes): only a file that is a
            // picture goes on the clipboard, never a key or a pipe named as one.
            let svg = drawn_whole(path);
            let Some(bytes) = crate::attach::read(Path::new(path))
                .filter(|bytes| if svg { bytes.trim_ascii_start().starts_with(b"<") } else { image::guess_format(bytes).is_ok() }) else {
                missing += 1;
                continue;
            };
            let mime = match Path::new(path).extension().and_then(|ext| ext.to_str()).map(str::to_ascii_lowercase).as_deref() {
                Some("jpg" | "jpeg") => "image/jpeg",
                Some("webp") => "image/webp",
                Some("gif") => "image/gif",
                Some("svg") => "image/svg+xml",
                Some("bmp") => "image/bmp",
                _ => "image/png",
            };
            html.push_str(&format!("<br><img src=\"data:{mime};base64,{}\">", base64::engine::general_purpose::STANDARD.encode(&bytes)));
            uris.push(format!("file://{}", path.replace(' ', "%20")));
            if first.is_none() && mime != "image/svg+xml" {
                // As PNG, the one kind every program that takes a picture reads.
                first = image::load_from_memory(&bytes).ok().and_then(|picture| {
                    let mut png = std::io::Cursor::new(Vec::new());
                    picture.write_to(&mut png, image::ImageFormat::Png).ok().map(|_| png.into_inner())
                });
            }
        }
        html.push_str("</li>");
    }
    html.push_str("</ol>");
    let mut clip = vec![("text/plain;charset=utf-8", text.clone().into_bytes()), ("text/plain", text.clone().into_bytes()), ("UTF8_STRING", text.into_bytes())];
    if !uris.is_empty() {
        clip.push(("text/html", html.into_bytes()));
        clip.extend(first.map(|png| ("image/png", png)));
        clip.push(("text/uri-list", uris.join("\r\n").into_bytes()));
    }
    (clip, missing)
}

/// Words pasted that are a note, as Copy writes one: its items, with their pictures, its title
/// left out. Words that only look like one stay words: a note has pictures, or is a numbered list
/// of more than one item.
fn pasted_note(text: &str) -> Option<Vec<Item>> {
    let body = text.trim_start();
    let body = match body.strip_prefix("# ") {
        Some(titled) => titled.split_once('\n').map_or("", |(_, rest)| rest),
        None => body,
    };
    let items = note::items(body);
    let listed = body.trim_start().starts_with("1. ") && items.len() > 1;
    (listed || items.iter().any(|item| !item.pictures.is_empty())).then_some(items)
}

/// Puts `clip` on the Wayland clipboard, every kind at once; GPUI's own offers words alone.
fn offer(clip: Vec<(&'static str, Vec<u8>)>) -> bool {
    use wl_clipboard_rs::copy::{MimeSource, MimeType, Options, Source};
    let sources = clip.into_iter().map(|(mime, bytes)| MimeSource { source: Source::Bytes(bytes.into_boxed_slice()), mime_type: MimeType::Specific(mime.to_string()) }).collect();
    match Options::new().copy_multi(sources) {
        Ok(()) => true,
        Err(error) => {
            eprintln!("notes: the clipboard took the note's words alone: {error}");
            false
        }
    }
}

/// "Dec 4", from a time as the engine writes it.
pub fn day(at: &str) -> String {
    const MONTHS: [&str; 12] = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];
    let month = at.get(5..7).and_then(|month| month.parse::<usize>().ok()).and_then(|month| MONTHS.get(month.wrapping_sub(1)));
    match (month, at.get(8..10).and_then(|day| day.parse::<u32>().ok())) {
        (Some(month), Some(day)) => format!("{month} {day}"),
        _ => String::new(),
    }
}

/// Where a project's notes keep their pictures: beside v4's, in a folder git never sees.
fn pictures_dir(root: &str) -> PathBuf {
    if Path::new(root).is_dir() {
        return Path::new(root).join(".relay/notes/images");
    }
    let data = std::env::var_os("XDG_DATA_HOME").map(PathBuf::from).or_else(|| std::env::var_os("HOME").map(|home| PathBuf::from(home).join(".local/share")));
    data.unwrap_or_else(std::env::temp_dir).join("relay-v4/note-images")
}

/// An SVG, which GPUI draws itself, small as it is written: the decoder here reads none.
fn drawn_whole(path: &str) -> bool {
    Path::new(path).extension().is_some_and(|ext| ext.eq_ignore_ascii_case("svg"))
}

fn is_picture(path: &Path) -> bool {
    path.extension().and_then(|ext| ext.to_str()).is_some_and(|ext| matches!(ext.to_ascii_lowercase().as_str(), "png" | "jpg" | "jpeg" | "webp" | "gif" | "bmp" | "svg"))
}

/// Copies what was pasted or dropped into the note's picture folder: the pictures' new paths, and
/// the paths of files that are not pictures, which a note names as they are.
fn keep(dir: &Path, id: i64, pasted: Vec<(Vec<u8>, &'static str)>, dropped: Vec<PathBuf>) -> std::io::Result<(Vec<String>, Vec<String>)> {
    std::fs::create_dir_all(dir)?;
    let stamp = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |now| now.as_millis());
    let fresh = |n: usize, ext: &str| dir.join(format!("note-{id}-{stamp}-{n}.{ext}"));
    let (mut pictures, mut others) = (Vec::new(), Vec::new());
    for (n, (bytes, ext)) in pasted.into_iter().enumerate() {
        let path = fresh(n, ext);
        std::fs::write(&path, bytes)?;
        pictures.push(path.to_string_lossy().into_owned());
    }
    for (n, from) in dropped.into_iter().enumerate() {
        if is_picture(&from) {
            let path = fresh(100 + n, &from.extension().and_then(|ext| ext.to_str()).unwrap_or("png").to_ascii_lowercase());
            std::fs::copy(&from, &path)?;
            pictures.push(path.to_string_lossy().into_owned());
        } else {
            others.push(from.to_string_lossy().into_owned());
        }
    }
    Ok((pictures, others))
}

/// Hands note `id` to the chat `to`, or to a new one of `project` started as Settings says: the
/// chat's name, and the chat as it stands once told.
fn hand_over(link: &Link, id: i64, project: i64, to: Option<String>) -> Result<(String, Value), Refused> {
    let session = match to {
        Some(session) => session,
        None => {
            let v5 = link.call("settings.get", json!({"path": "v5"}))?["value"].take();
            // Neither waits for its checkout (`later`); a model no longer offered is the
            // person's default.
            let mut ask = json!({"project_id": project, "provider": "claude", "worktree_default": crate::settings::place_of(&v5), "later": true});
            if let Some(model) = crate::chat::chosen(v5["new"]["model"].as_str()) {
                ask["model"] = json!(model);
            }
            if let Some(effort) = crate::shell::EFFORTS[crate::settings::picked(crate::shell::EFFORTS, &v5["new"]["effort"])].1 {
                ask["effort"] = json!(effort);
            }
            let made = crate::shell::create_chat(link, ask)?;
            made["name"].as_str().unwrap_or_default().to_string()
        }
    };
    let handed = link.call("notes.hand", json!({"note_id": id, "session": session}))?;
    let mut written = link.call("chat.write", json!({"session": session, "text": handed["text"]}))?;
    Ok((session, written["chat"].take()))
}

impl Notes {
    fn made(link: Arc<Link>, projects: Vec<(i64, String, String)>, cx: &mut Context<Self>) -> Self {
        // However it goes (the window closed, the program quits), what was typed is stored.
        cx.on_release(|notes: &mut Notes, cx| {
            if let Some(typed) = notes.typed(cx) {
                drop(Writing::write(notes.link.clone(), typed, cx));
            }
        }).detach();
        Notes {
            link, projects, list: Vec::new(), hands: HashMap::new(), ticked: HashMap::new(), chats: Vec::new(), open: None, saving: None, landing: Vec::new(), plans: Vec::new(), fetching: false, moving: None,
            small: HashMap::new(), whole: HashMap::new(), menu: None, deleted: None, handing: None, error: None, reading: false, stale: false, wanted: None, copied: None, heights: Heights::default(), scroll: UniformListScrollHandle::new(),
        }
    }

    /// What the engine said of notes and plans. The list follows what it is told, and only what
    /// that cannot tell is read: the note in view once it was written elsewhere (in `render`), and
    /// the hands of a project one of whose chats wrote its plan.
    fn heard(&mut self, event: &str, payload: &Value, cx: &mut Context<Self>) {
        match event {
            "chat.changed" => return self.chat(&payload["chat"], cx),
            "notes.changed" | "notes.deleted" => {
                let Some(project) = payload["project_id"].as_i64() else { return };
                // Many at once (an import) name no note: the list is read again, once.
                let Some(id) = payload["id"].as_i64() else {
                    if self.projects.iter().any(|known| known.0 == project) {
                        self.stale = true;
                        cx.notify();
                    }
                    return;
                };
                if let Some(open) = self.open.as_mut().filter(|open| open.id == id) {
                    open.stuck = false;
                }
                // A list being read may have been read before this: it is read again after.
                if self.reading {
                    self.stale = true;
                }
                self.list.retain(|note| note.id != id);
                let here = event == "notes.changed" && payload["deleted_at"].is_null() && self.projects.iter().any(|known| known.0 == project);
                if here {
                    // The note in view is named as it is typed, not as it was last stored.
                    let typed = self.open.as_ref().filter(|open| open.id == id).map(|open| open.title.read(cx).value().trim().to_string());
                    let title = typed.unwrap_or_else(|| payload["title"].as_str().unwrap_or_default().trim().to_string());
                    self.list.push(Listed { id, project, title, updated: payload["updated_at"].as_str().unwrap_or_default().to_string(), pinned: payload["pinned"] == true });
                    sorted(&mut self.list);
                    if let Some(open) = self.open.as_mut().filter(|open| open.id == id) {
                        open.project = project;
                    }
                }
            }
            "chat.plan.changed" => {
                // A plan in a project with no notes ticks none of them.
                let Some(project) = payload["project_id"].as_i64().filter(|project| self.list.iter().any(|note| note.project == *project)) else { return };
                if self.plans.contains(&project) {
                    return;
                }
                self.plans.push(project);
            }
            "bus.lagged" => {
                self.stale = true;
                // The engine may be back: the note in view is read again when it should be, and
                // what was typed in it and not stored is written.
                if let Some(open) = &mut self.open {
                    open.stuck = false;
                }
                self.save(cx);
            }
            _ => return,
        }
        cx.notify();
    }

    /// A chat changed: the note handed to it says whether it works. Nothing is read for it.
    pub fn chat(&mut self, chat: &Value, cx: &mut Context<Self>) {
        let (Some(session), Some(state)) = (chat["session"].as_str(), chat["state"].as_str()) else { return };
        let title = chat["title"].as_str().unwrap_or_default();
        match self.chats.iter_mut().find(|talk| talk.session == session) {
            Some(talk) if talk.state == state && talk.title == title => return,
            Some(talk) => (talk.state, talk.title) = (state.to_string(), title.to_string()),
            None => self.chats.insert(0, Talk { session: session.to_string(), project: chat["project_id"].as_i64().unwrap_or_default(), title: title.to_string(), state: state.to_string() }),
        }
        cx.notify();
    }

    /// Words typed and not stored yet are stored now, and the pictures made small given back:
    /// the window is closing.
    pub fn flush(&mut self, cx: &mut Context<Self>) {
        self.store(cx);
        self.whole.clear();
        for small in self.small.drain().filter_map(|(_, small)| small) {
            cx.drop_image(small, None);
        }
    }

    /// Words typed and not stored yet are stored now, not when the typing pauses, whatever else
    /// is out: the note is being left, or acted on.
    fn store(&mut self, cx: &mut Context<Self>) {
        self.saving = None;
        self.write(cx);
    }

    /// Gives back the pictures made small that the note in view does not show.
    fn let_go(&mut self, cx: &mut Context<Self>) {
        let shown: HashSet<&String> = self.open.iter().flat_map(|open| open.lines.iter().flat_map(|line| &line.pictures)).collect();
        self.whole.retain(|path, _| shown.contains(path));
        let gone: Vec<String> = self.small.keys().filter(|path| !shown.contains(path)).cloned().collect();
        for small in gone.into_iter().filter_map(|path| self.small.remove(&path).flatten()) {
            cx.drop_image(small, None);
        }
    }

    /// Makes small, off the window's thread, the pictures of the note in view that are not yet:
    /// GPUI's own `img` of a path would keep each whole for as long as the program runs.
    fn shrink(&mut self, window: &Window, cx: &mut Context<Self>) {
        let Some(open) = &self.open else { return };
        // The height they are shown at, on this screen, for one twice as wide.
        let side = (320. * window.scale_factor()).ceil() as u32;
        for path in open.lines.iter().flat_map(|line| &line.pictures) {
            // An SVG is drawn whole by GPUI from its file: once it was found to be a plain file
            // it may read ([`crate::attach::plain`]).
            if drawn_whole(path) && !self.whole.contains_key(path) {
                self.whole.insert(path.clone(), false);
                let (file, path) = (PathBuf::from(path), path.clone());
                cx.spawn(async move |this, cx| {
                    let plain = cx.background_executor().spawn(async move { crate::attach::plain(&file).is_some() }).await;
                    this.update(cx, |notes, cx| {
                        if let Some(slot) = notes.whole.get_mut(&path).filter(|_| plain) {
                            *slot = true;
                            cx.notify();
                        }
                    }).ok();
                }).detach();
            }
            if self.small.contains_key(path) || drawn_whole(path) {
                continue;
            }
            self.small.insert(path.clone(), None);
            let (file, path) = (PathBuf::from(path), path.clone());
            cx.spawn(async move |this, cx| {
                let made = cx.background_executor().spawn(async move { crate::attach::small(&file, side) }).await;
                this.update(cx, |notes, cx| {
                    // Not for a note left since, nor twice.
                    if let Some(slot @ None) = notes.small.get_mut(&path) {
                        *slot = made;
                        cx.notify();
                    }
                }).ok();
            }).detach();
        }
    }

    fn read(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        if self.reading {
            return;
        }
        (self.reading, self.stale) = (true, false);
        let (link, projects) = (self.link.clone(), self.projects.iter().map(|project| project.0).collect::<Vec<_>>());
        cx.spawn_in(window, async move |this, cx| {
            let got: Result<(Vec<Value>, Vec<Value>, Value), Refused> = cx.background_executor().spawn(async move {
                let (mut notes, mut hands) = (Vec::new(), Vec::new());
                for project in projects {
                    notes.extend(link.call("notes.list", json!({"project_id": project, "summary": true}))?["notes"].as_array().cloned().unwrap_or_default());
                    hands.extend(link.call("notes.hands", json!({"project_id": project}))?["hands"].as_array().cloned().unwrap_or_default());
                }
                Ok((notes, hands, link.call("chat.list", json!({}))?))
            }).await;
            this.update_in(cx, |notes, window, cx| {
                notes.reading = false;
                match got {
                    Ok((list, hands, chats)) => {
                        notes.list = list.iter().filter_map(|note| Some(Listed {
                            id: note["id"].as_i64()?, project: note["project_id"].as_i64()?,
                            title: note["title"].as_str().unwrap_or_default().trim().to_string(), updated: note["updated_at"].as_str()?.to_string(),
                            pinned: note["pinned"] == true,
                        })).collect();
                        sorted(&mut notes.list);
                        notes.hands = hands.iter().filter_map(hand_of).collect();
                        notes.chats = chats["chats"].as_array().into_iter().flatten().filter_map(|chat| Some(Talk {
                            session: chat["session"].as_str()?.to_string(), project: chat["project_id"].as_i64()?,
                            title: chat["title"].as_str().unwrap_or_default().to_string(), state: chat["state"].as_str()?.to_string(),
                        })).collect();
                        // The note in view stays (`render` reads it again when it was written
                        // elsewhere); one that is gone gives its place to the newest, unless what
                        // was typed in it is not stored yet.
                        let kept = notes.open.as_ref().is_some_and(|open| open.dirty || open.out > 0 || notes.list.iter().any(|note| note.id == open.id));
                        if !kept {
                            match notes.wanted.take().filter(|id| notes.list.iter().any(|note| note.id == *id)).or(notes.list.first().map(|note| note.id)) {
                                Some(first) => notes.pick(first, window, cx),
                                None => notes.open = None,
                            }
                        }
                    }
                    Err(refused) => notes.error = Some(refused.words()),
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Reads again the hands of a project's notes: a chat there wrote its plan.
    fn hands_of(&mut self, project: i64, cx: &mut Context<Self>) {
        let link = self.link.clone();
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call("notes.hands", json!({"project_id": project})) }).await;
            this.update(cx, |notes, cx| {
                let Ok(got) = got else { return };
                let theirs: HashSet<i64> = notes.list.iter().filter(|note| note.project == project).map(|note| note.id).collect();
                let now = std::time::Instant::now();
                notes.ticked.retain(|_, at| crate::theme::fresh(Some(at)));
                for (id, hand) in got["hands"].as_array().into_iter().flatten().filter_map(hand_of) {
                    let before = notes.hands.get(&id).map(|hand| hand.done.as_slice()).unwrap_or_default();
                    let new: Vec<String> = hand.done.iter().filter(|done| !before.contains(done)).cloned().collect();
                    notes.ticked.extend(new.into_iter().map(|done| ((id, done), now)));
                }
                notes.hands.retain(|id, _| !theirs.contains(id));
                notes.hands.extend(got["hands"].as_array().into_iter().flatten().filter_map(hand_of));
                cx.notify();
            }).ok();
        }).detach();
    }

    /// The note in view, written elsewhere since it was read, is read again; gone from the list
    /// (deleted elsewhere), the newest takes its place. Not while it is written or read here.
    fn recheck(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        if self.fetching || self.reading {
            return;
        }
        let Some(open) = self.open.as_mut().filter(|open| open.out == 0 && !open.stuck) else { return };
        let id = open.id;
        match self.list.iter().find(|note| note.id == id) {
            Some(listed) => {
                open.listed = true;
                if listed.updated > open.at {
                    self.pick(id, window, cx);
                }
            }
            None if open.listed && self.moving != Some(id) => self.pick(id, window, cx),
            None => {}
        }
    }

    fn line(text: &str, pictures: Vec<String>, window: &mut Window, cx: &mut Context<Self>) -> Line {
        let field = cx.new(|cx| TextareaState::new(window, cx).auto_grow(1, 60).submit_on_enter(true).placeholder("Type, paste a picture, or drop a file"));
        field.update(cx, |field, cx| field.set_value(text.to_string(), window, cx));
        let _sub = cx.subscribe_in(&field, window, |notes: &mut Notes, field, event: &InputEvent, window, cx| match event {
            InputEvent::Change => {
                notes.trail(window, cx);
                notes.edited(cx);
            }
            InputEvent::PressEnter { shift: false, .. } => notes.below(field, window, cx),
            _ => {}
        });
        Line { field, pictures, _sub }
    }

    /// The last line is always one to write the next thing on.
    fn trail(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let full = self.open.as_ref().is_some_and(|open| open.lines.last().is_none_or(|last| !last.pictures.is_empty() || !last.field.read(cx).value().is_empty()));
        if full {
            let line = Self::line("", Vec::new(), window, cx);
            self.open.as_mut().expect("a note is open").lines.push(line);
        }
    }

    /// Puts a note in view, storing first what was typed in the one before. The note in view,
    /// read again, keeps what was typed in it meanwhile ([`Notes::land`]).
    fn pick(&mut self, id: i64, window: &mut Window, cx: &mut Context<Self>) {
        if self.open.as_ref().is_none_or(|open| open.id != id) {
            self.store(cx);
        }
        self.fetching = true;
        // Read after what was written of it.
        let got = Writing::queue(self.link.clone(), cx, move |link, _| link.call("notes.get", json!({"note_id": id})));
        cx.spawn_in(window, async move |this, cx| {
            let Ok(got) = got.recv().await else { return };
            this.update_in(cx, |notes, window, cx| {
                notes.fetching = false;
                let here = |stored: &Value| notes.projects.iter().any(|project| Some(project.0) == stored["project_id"].as_i64());
                match got {
                    // Deleted, or moved to a project this window does not show.
                    Err(refused) if refused.code == "notes.not_found" => notes.gone(id, window, cx),
                    Ok(stored) if !here(&stored) => notes.gone(id, window, cx),
                    Ok(stored) if notes.open.as_ref().is_some_and(|open| open.id == id) => {
                        notes.list_one(&stored);
                        let land = Land { id, now: Stored::of(&stored), at: stored["updated_at"].as_str().unwrap_or_default().to_string(), merged: false };
                        notes.land(land, window, cx);
                    }
                    Ok(stored) => {
                        notes.list_one(&stored);
                        // What was typed in the note before while this one was read.
                        notes.store(cx);
                        // What was typed in this one and never stored (a write that failed after
                        // it was left) is in its lines again, with what the note is now, and
                        // stored from there.
                        let now = Stored::of(&stored);
                        let failed = cx.default_global::<Writing>().failed.clone();
                        let unsaved = held(&failed).remove(&id);
                        let (named, items) = match &unsaved {
                            Some((sent, under)) => {
                                let named = if sent.named() != under.named() { sent.named() } else { now.named() };
                                (named.to_string(), note::merge(&note::items(&under.body), &note::items(&sent.body), &note::items(&now.body)))
                            }
                            None => (stored["title"].as_str().unwrap_or_default().to_string(), note::items(&now.body)),
                        };
                        let title = cx.new(|cx| TextareaState::new(window, cx).auto_grow(1, 6).submit_on_enter(true).placeholder("Untitled"));
                        title.update(cx, |field, cx| field.set_value(named.clone(), window, cx));
                        let _sub = cx.subscribe_in(&title, window, |notes: &mut Notes, _, event: &InputEvent, window, cx| match event {
                            InputEvent::Change => notes.edited(cx),
                            // Enter in the title goes on to the list.
                            InputEvent::PressEnter { .. } => {
                                if let Some(first) = notes.open.as_ref().and_then(|open| open.lines.first()) {
                                    first.field.update(cx, |field, cx| field.focus(window, cx));
                                }
                            }
                            _ => {}
                        });
                        let lines: Vec<Line> = items.into_iter().map(|item| Self::line(&item.text, item.pictures, window, cx)).collect();
                        // Always a line to write the next thing on.
                        let fresh = lines.is_empty() && named.trim().is_empty();
                        if fresh {
                            title.update(cx, |field, cx| field.focus(window, cx));
                        }
                        notes.heights.clear();
                        notes.open = Some(Open {
                            id, project: stored["project_id"].as_i64().unwrap_or_default(), title, lines, at: stored["updated_at"].as_str().unwrap_or_default().to_string(),
                            base: now, dirty: unsaved.is_some(), out: 0, again: false, listed: false, stuck: false, _sub,
                        });
                        notes.trail(window, cx);
                        notes.let_go(cx);
                        // What said it was not stored is said again if it still is not.
                        if unsaved.is_some() {
                            notes.error = None;
                        }
                        notes.save(cx);
                    }
                    Err(refused) => {
                        // Not read again for nothing new: `recheck` would ask at every frame.
                        if let Some(open) = notes.open.as_mut().filter(|open| open.id == id) {
                            open.stuck = true;
                        }
                        notes.error = Some(refused.words());
                    }
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// A note as read, in the list as it is now.
    fn list_one(&mut self, stored: &Value) {
        let Some(id) = stored["id"].as_i64() else { return };
        let (title, updated) = (stored["title"].as_str().unwrap_or_default().trim().to_string(), stored["updated_at"].as_str().unwrap_or_default().to_string());
        match self.list.iter_mut().find(|note| note.id == id) {
            Some(listed) if listed.updated >= updated => return,
            Some(listed) => (listed.title, listed.updated) = (title, updated),
            None => self.list.push(Listed { id, project: stored["project_id"].as_i64().unwrap_or_default(), title, updated, pinned: stored["pinned"] == true }),
        }
        sorted(&mut self.list);
    }

    /// Note `id` is no longer there to show: the newest takes its place in view, unless what was
    /// typed in it is not stored, which stays there to be copied.
    fn gone(&mut self, id: i64, window: &mut Window, cx: &mut Context<Self>) {
        match &self.open {
            Some(open) if open.id != id => return,
            Some(open) if open.dirty || open.out > 0 => {
                self.error = Some("This note was deleted or moved elsewhere. What you typed in it is still here, and is not stored.".into());
                // No longer listed, nor looked for (`recheck`) until it is listed again.
                if let Some(open) = &mut self.open {
                    open.listed = false;
                }
                return;
            }
            _ => {}
        }
        self.open = None;
        self.let_go(cx);
        if let Some(first) = self.list.iter().find(|note| note.id != id).map(|note| note.id) {
            self.pick(first, window, cx);
        }
    }

    /// The items of the note in view as they stand on screen.
    fn items_of(open: &Open, cx: &App) -> Vec<Item> {
        open.lines.iter().map(|line| Item { text: line.field.read(cx).value().to_string(), pictures: line.pictures.clone() }).collect()
    }

    /// The note in view as typed, when it was typed since it was stored.
    fn typed(&self, cx: &App) -> Option<Typed> {
        let open = self.open.as_ref().filter(|open| open.dirty)?;
        let typed = Stored { title: json!(open.title.read(cx).value().trim()), body: note::body(&Self::items_of(open, cx)) };
        Some(Typed { id: open.id, typed, base: open.base.clone() })
    }

    /// The note in view as the engine now has it, read or stored here or elsewhere: its lines
    /// show it, and what was typed in them since what they were typed on stays, both kept
    /// (`note::merge`). Not while a write of it is out, whose answer is newer; nor an answer
    /// older than what is shown.
    fn land(&mut self, Land { id, now, at, merged }: Land, window: &mut Window, cx: &mut Context<Self>) {
        let Some(open) = self.open.as_mut().filter(|open| open.id == id && open.out == 0 && at >= open.at) else { return };
        let ours = note::items(&note::body(&Self::items_of(open, cx)));
        let (base, theirs) = (note::items(&open.base.body), note::items(&now.body));
        let both = note::merge(&base, &ours, &theirs);
        let title = open.title.read(cx).value().trim().to_string();
        let typed = title != open.base.named();
        if !typed && title != now.named() {
            open.title.update(cx, |field, cx| field.set_value(now.named().to_string(), window, cx));
        }
        let said = merged || (ours != base && theirs != base && ours != theirs) || (typed && now.named() != open.base.named() && now.named() != title);
        open.dirty = both != theirs || (typed && title != now.named());
        (open.base, open.at) = (now, at);
        let dirty = open.dirty;
        if both != ours {
            self.relines(both, window, cx);
        }
        if said {
            self.error = Some("This note was changed elsewhere as you typed in it: both are kept.".into());
        }
        if dirty {
            self.save(cx);
        }
        cx.notify();
    }

    /// Puts `items` in the lines of the note in view: a line whose words and pictures already
    /// are one of them, as the note stores them, stays as it is, the caret in it too.
    fn relines(&mut self, items: Vec<Item>, window: &mut Window, cx: &mut Context<Self>) {
        let Some(open) = &mut self.open else { return };
        // Each line as stored (`note::body`, read back): its lines' trailing spaces are not.
        let stored: Vec<Vec<Item>> = open.lines.iter().map(|line| note::items(&note::body(&[Item { text: line.field.read(cx).value().to_string(), pictures: line.pictures.clone() }]))).collect();
        let mut before: Vec<Option<Line>> = std::mem::take(&mut open.lines).into_iter().map(Some).collect();
        let mut lines = Vec::with_capacity(items.len() + 1);
        for item in items {
            let same = (0..before.len()).find(|at| before[*at].is_some() && stored[*at] == std::slice::from_ref(&item));
            lines.push(match same.and_then(|at| before[at].take()) {
                Some(line) => line,
                None => Self::line(&item.text, item.pictures, window, cx),
            });
        }
        if let Some(open) = &mut self.open {
            open.lines = lines;
        }
        self.trail(window, cx);
        self.let_go(cx);
    }

    /// Something of the note in view changed: it is stored once the typing pauses.
    fn edited(&mut self, cx: &mut Context<Self>) {
        let Some(open) = &mut self.open else { return };
        open.dirty = true;
        self.deleted = None;
        self.saving = Some(cx.spawn(async move |this, cx| {
            cx.background_executor().timer(Duration::from_millis(700)).await;
            this.update(cx, |notes, cx| notes.save(cx)).ok();
        }));
        cx.notify();
    }

    /// The typing paused: what was typed is written, unless a write of it is out, whose answer
    /// writes it then.
    fn save(&mut self, cx: &mut Context<Self>) {
        match &mut self.open {
            Some(open) if open.out > 0 => open.again = true,
            _ => self.write(cx),
        }
    }

    /// Writes what was typed in the note in view, now, on what the last write sent: the writes are
    /// answered in order (`Writing`), and one that does not land gives that back.
    fn write(&mut self, cx: &mut Context<Self>) {
        let Some(typed) = self.typed(cx) else { return };
        let Some(open) = self.open.as_mut() else { return };
        open.dirty = false;
        // Nothing to store: the note says this already. With no write of it out, a write of it
        // that failed is over too: what it held was taken back, and written again it would
        // bring that back.
        if note::items(&typed.typed.body) == note::items(&typed.base.body) && typed.typed.named() == typed.base.named() {
            if open.out == 0 {
                held(&cx.default_global::<Writing>().failed).remove(&typed.id);
            }
            return;
        }
        let (id, sent, under) = (typed.id, typed.typed.clone(), typed.base.clone());
        (open.out, open.base) = (open.out + 1, sent.clone());
        if let Some(listed) = self.list.iter_mut().find(|note| note.id == id) {
            listed.title = sent.named().to_string();
        }
        let answered = Writing::write(self.link.clone(), typed, cx);
        cx.spawn(async move |this, cx| {
            let Ok(written) = answered.recv().await else { return };
            this.update(cx, |notes, cx| notes.saved(id, sent, under, written, cx)).ok();
        }).detach();
    }

    /// A write of note `id` answered: what it `sent`, on what it was typed `under`.
    fn saved(&mut self, id: i64, sent: Stored, under: Stored, written: Result<(Value, bool), Refused>, cx: &mut Context<Self>) {
        let open = self.open.as_mut().filter(|open| open.id == id);
        match (written, open) {
            (Ok((stored, merged)), Some(open)) => {
                open.out = open.out.saturating_sub(1);
                let (now, at) = (Stored::of(&stored), stored["updated_at"].as_str().unwrap_or_default().to_string());
                if merged {
                    // Changed elsewhere too: its lines show both once it is drawn.
                    self.landing.push(Land { id, now, at, merged });
                } else if at >= open.at {
                    // Stored as sent, with the title the engine keeps.
                    if open.base == sent {
                        open.base = now;
                    }
                    open.at = at;
                }
            }
            (Err(refused), open) => {
                self.error = Some(format!("Not saved. {}", refused.words()));
                if let Some(open) = open {
                    open.out = open.out.saturating_sub(1);
                    open.dirty = true;
                    if open.base == sent {
                        open.base = under;
                    }
                }
            }
            (Ok(_), None) => {}
        }
        if let Some(open) = self.open.as_mut().filter(|open| open.id == id && open.out == 0 && open.again) {
            open.again = false;
            self.write(cx);
        }
        cx.notify();
    }

    /// Enter on a line with something on it: the next thing gets a line of its own under it.
    fn below(&mut self, field: &Entity<TextareaState>, window: &mut Window, cx: &mut Context<Self>) {
        let Some(at) = self.open.as_ref().and_then(|open| open.lines.iter().position(|line| &line.field == field)) else { return };
        let Some(open) = &mut self.open else { return };
        let empty = |line: &Line, cx: &Context<Self>| line.field.read(cx).value().trim().is_empty() && line.pictures.is_empty();
        if empty(&open.lines[at], cx) {
            return;
        }
        // An empty line already waits right under it.
        if open.lines.get(at + 1).is_none_or(|next| !empty(next, cx)) {
            let line = Self::line("", Vec::new(), window, cx);
            self.open.as_mut().expect("a note is open").lines.insert(at + 1, line);
        }
        if let Some(next) = self.open.as_ref().and_then(|open| open.lines.get(at + 1)) {
            next.field.update(cx, |field, cx| field.focus(window, cx));
        }
        cx.notify();
    }

    /// Up on a line's first row and Down on its last go on to the line beside it: the field is
    /// left to move its caret first, and where it could not, the caret changes lines.
    fn step(&mut self, down: bool, window: &mut Window, cx: &mut Context<Self>) {
        let Some(open) = &self.open else { return };
        let Some(field) = open.lines.iter().map(|line| &line.field).find(|field| field.focus_handle(cx).is_focused(window)).cloned() else { return };
        let before = field.read(cx).cursor();
        cx.defer_in(window, move |notes, window, cx| {
            let Some(open) = &notes.open else { return };
            let Some(at) = open.lines.iter().position(|line| line.field == field) else { return };
            if field.read(cx).cursor() != before || !field.focus_handle(cx).is_focused(window) {
                return;
            }
            let to = if down { open.lines.get(at + 1).map(|line| &line.field) } else { Some(at.checked_sub(1).map_or(&open.title, |above| &open.lines[above].field)) };
            if let Some(to) = to.cloned() {
                to.update(cx, |field, cx| {
                    // Going up, the caret arrives at the end, as it left from the start.
                    let text = field.value();
                    let last = text.rsplit('\n').next().unwrap_or_default().encode_utf16().count();
                    let end = Position::new(text.matches('\n').count() as u32, last as u32);
                    field.set_cursor_position(if down { Position::new(0, 0) } else { end }, window, cx);
                    field.focus(window, cx);
                });
            }
        });
    }

    /// Puts the caret at the end of a field, and the keys in it.
    fn to_end(field: &mut TextareaState, window: &mut Window, cx: &mut Context<TextareaState>) {
        let text = field.value();
        let last = text.rsplit('\n').next().unwrap_or_default().encode_utf16().count();
        field.set_cursor_position(Position::new(text.matches('\n').count() as u32, last as u32), window, cx);
        field.focus(window, cx);
    }

    /// The line the caret is on, or the last one.
    fn target(&self, window: &Window, cx: &Context<Self>) -> Option<Entity<TextareaState>> {
        let lines = &self.open.as_ref()?.lines;
        lines.iter().find(|line| line.field.focus_handle(cx).is_focused(window)).or(lines.last()).map(|line| line.field.clone())
    }

    /// Pictures pasted or dropped go under the line the caret is on; other files are named on
    /// lines of their own.
    fn attach(&mut self, pasted: Vec<(Vec<u8>, &'static str)>, dropped: Vec<PathBuf>, window: &mut Window, cx: &mut Context<Self>) {
        let (Some(open), Some(onto)) = (&self.open, self.target(window, cx)) else { return };
        let id = open.id;
        let dir = pictures_dir(self.projects.iter().find(|project| project.0 == open.project).map_or("", |project| project.2.as_str()));
        cx.spawn_in(window, async move |this, cx| {
            let kept = cx.background_executor().spawn(async move { keep(&dir, id, pasted, dropped) }).await;
            this.update_in(cx, |notes, window, cx| {
                match kept {
                    Ok((pictures, others)) => {
                        let Some(open) = notes.open.as_mut().filter(|open| open.id == id) else { return };
                        let at = open.lines.iter().position(|line| line.field == onto).unwrap_or(open.lines.len().saturating_sub(1));
                        open.lines[at].pictures.extend(pictures);
                        let named: Vec<Line> = others.iter().map(|path| Self::line(path, Vec::new(), window, cx)).collect();
                        if let Some(open) = &mut notes.open {
                            open.lines.splice(at + 1..at + 1, named);
                        }
                        notes.trail(window, cx);
                        notes.edited(cx);
                    }
                    Err(error) => notes.error = Some(format!("The picture was not kept: {error}.")),
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Copies the note in view, its pictures with its words. Where the clipboard is not
    /// Wayland's, its words alone.
    fn copy(&mut self, cx: &mut Context<Self>) {
        let Some(open) = &self.open else { return };
        let (id, title, items) = (open.id, open.title.read(cx).value().to_string(), Self::items_of(open, cx));
        let words = words(&title, &items);
        let done = cx.spawn(async move |this, cx| {
            let (offered, missing) = cx.background_executor().spawn(async move {
                let (clip, missing) = clip(&title, &items);
                (offer(clip), missing)
            }).await;
            this.update(cx, |notes, cx| {
                if !offered {
                    cx.write_to_clipboard(gpui::ClipboardItem::new_string(words));
                }
                // Said, not left for the paste to show: a picture whose file is gone.
                match missing {
                    0 => {}
                    1 => notes.error = Some("Copied without one picture: its file is gone.".into()),
                    n => notes.error = Some(format!("Copied without {n} pictures: their files are gone.")),
                }
                cx.notify();
            }).ok();
            cx.background_executor().timer(Duration::from_millis(1500)).await;
            this.update(cx, |notes, cx| {
                notes.copied = None;
                cx.notify();
            }).ok();
        });
        self.copied = Some((id, done));
        cx.notify();
    }

    /// A note's items pasted on the line the caret is on: they take its place when it holds
    /// nothing, else go under it; the caret ends at the end of the last.
    fn paste_items(&mut self, items: Vec<Item>, window: &mut Window, cx: &mut Context<Self>) {
        let Some(onto) = self.target(window, cx) else { return };
        let Some(open) = &self.open else { return };
        let Some(at) = open.lines.iter().position(|line| line.field == onto) else { return };
        let empty = open.lines[at].pictures.is_empty() && open.lines[at].field.read(cx).value().trim().is_empty();
        let lines: Vec<Line> = items.into_iter().map(|item| Self::line(&item.text, item.pictures, window, cx)).collect();
        let count = lines.len();
        let from = if empty { at } else { at + 1 };
        let Some(open) = &mut self.open else { return };
        open.lines.splice(from..at + 1, lines);
        if let Some(last) = open.lines.get(from + count - 1) {
            last.field.update(cx, |field, cx| Notes::to_end(field, window, cx));
        }
        self.trail(window, cx);
        self.edited(cx);
    }

    /// Pins the note in view to the top of the list, or lets it go.
    fn pin(&mut self, cx: &mut Context<Self>) {
        let Some(id) = self.open.as_ref().map(|open| open.id) else { return };
        let Some(listed) = self.list.iter_mut().find(|note| note.id == id) else { return };
        // Shown at once; the list is read again when the engine has it.
        listed.pinned = !listed.pinned;
        let pinned = listed.pinned;
        sorted(&mut self.list);
        self.after("notes.pin", json!({"note_id": id, "pinned": pinned}), id, cx);
        cx.notify();
    }

    /// Moves the note in view to another project.
    fn move_to(&mut self, project: i64, cx: &mut Context<Self>) {
        self.menu = None;
        let Some(id) = self.open.as_ref().map(|open| open.id) else { return };
        self.store(cx);
        // Gone from its project's list and in the other's: kept in view meanwhile.
        self.moving = Some(id);
        self.after("notes.move", json!({"note_id": id, "project_id": project}), id, cx);
        cx.notify();
    }

    /// One change to a note other than its words, made after what was written of it: what the
    /// engine answers is how the note stands, its words too, and a refusal is said.
    fn after(&mut self, op: &'static str, ask: Value, id: i64, cx: &mut Context<Self>) {
        let done = Writing::queue(self.link.clone(), cx, move |link, _| link.call(op, ask));
        cx.spawn(async move |this, cx| {
            let Ok(done) = done.recv().await else { return };
            this.update(cx, |notes, cx| {
                notes.moving = None;
                match done {
                    Ok(stored) => {
                        notes.error = None;
                        if let Some(open) = notes.open.as_mut().filter(|open| open.id == id) {
                            open.project = stored["project_id"].as_i64().unwrap_or(open.project);
                        }
                        let at = stored["updated_at"].as_str().unwrap_or_default().to_string();
                        notes.landing.push(Land { id, now: Stored::of(&stored), at, merged: false });
                    }
                    Err(refused) => {
                        // What was shown at once (a pin) is read back.
                        notes.error = Some(refused.words());
                        notes.stale = true;
                    }
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// A line put down in another's place: the lines between make room.
    fn carry(&mut self, from: usize, to: usize, cx: &mut Context<Self>) {
        let Some(open) = &mut self.open else { return };
        let Some(to) = landing(from, to, open.lines.len()) else { return };
        let line = open.lines.remove(from);
        open.lines.insert(to, line);
        self.edited(cx);
    }

    /// Alt with Up or Down: the line the caret is on changes places with the one beside it.
    fn nudge(&mut self, down: bool, window: &mut Window, cx: &mut Context<Self>) -> bool {
        let Some(open) = &self.open else { return false };
        let Some(at) = open.lines.iter().position(|line| line.field.focus_handle(cx).is_focused(window)) else { return false };
        let to = if down { at + 1 } else { at.saturating_sub(1) };
        self.carry(at, to, cx);
        true
    }

    fn create(&mut self, project: i64, window: &mut Window, cx: &mut Context<Self>) {
        self.menu = None;
        self.store(cx);
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let made = cx.background_executor().spawn(async move { link.call("notes.create", json!({"project_id": project, "body": ""})) }).await;
            this.update_in(cx, |notes, window, cx| {
                match made.as_ref().map(|note| note["id"].as_i64()) {
                    Ok(Some(id)) => {
                        notes.error = None;
                        notes.pick(id, window, cx);
                    }
                    Ok(None) => {}
                    Err(refused) => notes.error = Some(refused.words()),
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Deletes the note in view, or brings back the one deleted last.
    fn delete(&mut self, back: Option<i64>, window: &mut Window, cx: &mut Context<Self>) {
        let Some(id) = back.or(self.open.as_ref().map(|open| open.id)) else { return };
        // What was typed in the note in view is stored first, so that Undo brings a note deleted
        // back whole: the delete is asked after it.
        self.store(cx);
        let title = self.list.iter().find(|note| note.id == id).map(|note| note.title.clone()).unwrap_or_default();
        if back.is_none() {
            self.open = None;
            self.let_go(cx);
        }
        let done = Writing::queue(self.link.clone(), cx, move |link, _| link.call(if back.is_some() { "notes.restore" } else { "notes.delete" }, json!({"note_id": id})));
        cx.spawn_in(window, async move |this, cx| {
            let Ok(done) = done.recv().await else { return };
            this.update_in(cx, |notes, window, cx| {
                match done {
                    Ok(_) if back.is_some() => {
                        notes.deleted = None;
                        notes.pick(id, window, cx);
                    }
                    Ok(_) => {
                        notes.deleted = Some((id, title));
                        if let Some(first) = notes.open.is_none().then(|| notes.list.iter().find(|note| note.id != id).map(|note| note.id)).flatten() {
                            notes.pick(first, window, cx);
                        }
                    }
                    Err(refused) => {
                        notes.error = Some(refused.words());
                        // Not deleted (a standing note): in view again.
                        if back.is_none() && notes.open.is_none() {
                            notes.pick(id, window, cx);
                        }
                    }
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Hands the note in view to a chat of its project and asks the window to show it: the
    /// chat named, or a new one started as a chat is from the new-chat page, as Settings says.
    fn hand(&mut self, to: Option<String>, cx: &mut Context<Self>) {
        self.menu = None;
        let Some((id, project)) = self.open.as_ref().map(|open| (open.id, open.project)) else { return };
        if self.handing.is_some() {
            return;
        }
        // What the engine would refuse is said before a chat is made for it.
        let items = self.open.as_ref().map(|open| note::items(&note::body(&Self::items_of(open, cx))).len()).unwrap_or_default();
        if items == 0 || items > note::HANDED_MAX {
            self.error = Some(if items == 0 { "There is nothing in it to hand over.".to_string() } else {
                format!("It has {items} items, and a chat's plan holds {}: split it into two notes, and hand them over one after the other.", note::HANDED_MAX)
            });
            return cx.notify();
        }
        (self.handing, self.error) = (Some(if to.is_some() { "Handing it over" } else { "Starting its chat" }), None);
        // The note as typed is stored first: what is handed over is read after it. The handing
        // itself is not in the queue of the notes' reads and writes, which would wait the minutes
        // a chat started and written to may take.
        self.store(cx);
        let stored = Writing::queue(self.link.clone(), cx, move |_, failed| !held(failed).contains_key(&id));
        let link = self.link.clone();
        cx.spawn(async move |this, cx| {
            let got = match stored.recv().await {
                Ok(true) => Some(cx.background_executor().spawn(async move { hand_over(&link, id, project, to) }).await),
                Ok(false) => Some(Err(Refused { code: String::new(), message: "What was typed in the note is not stored, so it was not handed over.".into(), hint: None })),
                Err(_) => None,
            };
            this.update(cx, |notes, cx| {
                notes.handing = None;
                match got {
                    Some(Ok((session, chat))) => cx.emit(Opened { session, chat: Some(chat) }),
                    Some(Err(refused)) => notes.error = Some(refused.words()),
                    None => {}
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    fn project_name(&self, id: i64) -> String {
        self.projects.iter().find(|project| project.0 == id).map(|project| project.1.clone()).unwrap_or_default()
    }

    /// One note's row in the list: its title, when it was last changed, and where its chat is.
    fn listed(&self, nth: usize, cx: &mut Context<Self>) -> Option<Div> {
        let listed = self.list.get(nth)?;
        let (id, on) = (listed.id, self.open.as_ref().is_some_and(|open| open.id == listed.id));
        let state = match self.hands.get(&id) {
            None => "Not handed over".to_string(),
            Some(hand) if hand.done.len() == hand.items.len() => format!("Done, {0} of {0}", hand.items.len()),
            Some(hand) => format!("{} of {} done", hand.done.len(), hand.items.len()),
        };
        let title = if listed.title.is_empty() { "Untitled".to_string() } else { listed.title.clone() };
        Some(div().w_full().pb(px(2.)).child(div().id(("note", id as u64)).w_full().px(px(12.)).py(px(9.)).flex().flex_col().gap(px(3.)).rounded(px(8.)).cursor_pointer()
            .when(on, |row| row.bg(rgb(SELECTED))).when(!on, |row| row.hover(|s| s.bg(rgb(HOVER))))
            .child(div().w_full().flex().items_center().gap(px(8.))
                .child(div().flex_1().min_w_0().truncate().text_size(px(13.)).font_weight(FontWeight::MEDIUM).text_color(rgb(if on { INK } else { INK2 })).child(SharedString::from(title)))
                .children(listed.pinned.then(|| icon("pin", 12, INK3)))
                .child(div().flex_none().text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(day(&listed.updated)))))
            .child(div().text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(state)))
            .on_click(cx.listener(move |notes, _, window, cx| {
                if notes.open.as_ref().is_none_or(|open| open.id != id) {
                    notes.pick(id, window, cx);
                }
            }))))
    }

    /// The list of notes, newest first, and the key that starts one.
    fn side(&self, cx: &mut Context<Self>) -> Div {
        let first = self.projects.first().map(|project| project.0);
        let several = self.projects.len() > 1;
        let fresh = edged("new", "New").child(icon("plus", 14, INK2)).flex_row_reverse();
        // With one project, the key starts a note there; with more, it drops the list of them.
        let fresh = match first.filter(|_| !several) {
            Some(only) => fresh.on_click(cx.listener(move |notes, _, window, cx| notes.create(only, window, cx))),
            None => crate::theme::drops(fresh, self.menu == Some(Menu::New), cx.listener(|notes, open: &bool, _, cx| notes.toggle(Menu::New, *open, cx))),
        };
        let menu = (self.menu == Some(Menu::New)).then(|| {
            let mut card = self.card(cx);
            for (at, (id, name, _)) in self.projects.iter().enumerate() {
                let id = *id;
                card = card.child(Self::choice(("in", at), None, name).on_click(cx.listener(move |notes, _, window, cx| notes.create(id, window, cx))));
            }
            crate::theme::dropped("new-in", card)
        });
        // Its rows are all of a height: those in view are the ones built.
        let list = div().flex_1().min_h_0().w_full().relative()
            .child(uniform_list("notes-list", self.list.len(), cx.processor(|notes: &mut Notes, range: Range<usize>, _, cx| range.filter_map(|nth| notes.listed(nth, cx)).collect::<Vec<_>>())).track_scroll(&self.scroll).size_full())
            .vertical_scrollbar(&self.scroll);
        let undo = self.deleted.clone().map(|(id, title)| {
            div().w_full().px(px(12.)).py(px(4.)).flex().items_center().gap(px(8.)).text_size(px(12.)).text_color(rgb(INK3))
                .child(div().flex_1().min_w_0().truncate().child(SharedString::from(format!("Deleted {}", if title.is_empty() { "a note".to_string() } else { title }))))
                .child(key("undo", "Undo").on_click(cx.listener(move |notes, _, window, cx| notes.delete(Some(id), window, cx))))
        });
        let count = self.list.len();
        div().w(px(272.)).h_full().flex_none().flex().flex_col().gap(px(10.)).p(px(12.)).border_r_1().border_color(edge())
            .child(div().w_full().pl(px(12.)).flex().items_center().gap(px(6.))
                .child(div().flex_1().text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(match count {
                    0 => "No notes".to_string(),
                    1 => "1 note".to_string(),
                    n => format!("{n} notes"),
                })))
                .child(div().flex_none().child(fresh).children(menu)))
            .children(undo)
            .child(list)
    }

    /// Opens `menu`, or closes it when it was `open` as its key was drawn.
    fn toggle(&mut self, menu: Menu, open: bool, cx: &mut Context<Self>) {
        self.menu = (!open).then_some(menu);
        cx.notify();
    }

    /// The card a key's list opens in: a press outside it closes it.
    fn card(&self, cx: &mut Context<Self>) -> Div {
        div().occlude().mt(px(6.)).min_w(px(160.)).max_w(px(320.)).p(px(4.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col()
            .on_mouse_down_out(cx.listener(|notes, _, _, cx| {
                notes.menu = None;
                cx.notify();
            }))
    }

    /// One row of such a list.
    fn choice(id: impl Into<gpui::ElementId>, mark: Option<&'static str>, label: &str) -> gpui::Stateful<Div> {
        div().id(id).h(px(30.)).px(px(10.)).flex().items_center().gap(px(8.)).rounded(px(8.)).text_size(px(13.)).text_color(rgb(INK2)).cursor_pointer()
            .hover(|s| s.bg(rgb(HOVER)).text_color(rgb(INK)))
            .children(mark.map(|mark| icon(mark, 14, INK3)))
            .child(div().min_w_0().truncate().child(SharedString::from(label.to_string())))
    }

    /// Line `at` of the note in view: its number, or its check once its chat did it (`done`, the
    /// step as the chat's plan says it), its words and its pictures.
    fn row(&self, at: usize, number: usize, done: Option<String>, cx: &mut Context<Self>) -> AnyElement {
        let Some((open, line)) = self.open.as_ref().and_then(|open| Some((open, open.lines.get(at)?))) else { return div().into_any_element() };
        let item = Item { text: line.field.read(cx).value().to_string(), pictures: line.pictures.clone() };
        let blank = item.text.trim().is_empty() && item.pictures.is_empty();
        let ticked = done.is_some();
        let badge = div().size(px(22.)).mt(px(3.)).flex().flex_none().items_center().justify_center().rounded_full().font_family(MONO).text_size(px(11.)).text_color(rgb(INK2));
        let badge = match (blank, ticked) {
            (true, _) => badge.into_any_element(),
            // Ticked by the chat just now: its check appears.
            (_, true) => badge.bg(rgb(CONTROL)).child(match done.and_then(|done| self.ticked.get_key_value(&(open.id, done))).filter(|(_, at)| crate::theme::fresh(Some(at))) {
                Some(((_, done), at)) => crate::theme::appears(crate::theme::named("tick", &format!("{done} {at:?}")), icon("check", 12, LIVE)).into_any_element(),
                None => icon("check", 12, LIVE).into_any_element(),
            }).into_any_element(),
            _ => badge.border_1().border_color(edge2()).child(SharedString::from(number.to_string())).into_any_element(),
        };
        // Its number is what a line is carried by.
        let words = SharedString::from(item.text.lines().next().unwrap_or_default().to_string());
        let badge = if blank {
            badge
        } else {
            div().id(("carry", at)).flex_none().cursor_grab().child(badge)
                .on_drag(Carried(at), move |_, _, _, cx| cx.new(|_| Ghost(words.clone()))).into_any_element()
        };
        // Under the words, which the field sets in by this much.
        let mut pictures = div().pl(px(10.)).pb(px(6.)).flex().flex_wrap().gap(px(8.));
        for (n, path) in item.pictures.iter().enumerate() {
            // At its own shape, 150 high; a plate of that height while it is made small.
            let small = self.small.get(path).cloned().flatten();
            let wide = small.as_ref().map_or(150., |small| (150. * small.size(0).width.0 as f32 / (small.size(0).height.0 as f32).max(1.)).min(520.));
            let plate = div().w(px(wide)).h(px(150.)).rounded(px(8.)).border_1().border_color(edge());
            let shown = match small {
                _ if drawn_whole(path) && self.whole.get(path) == Some(&true) => img(PathBuf::from(path)).h(px(150.)).max_w(px(520.)).rounded(px(8.)).border_1().border_color(edge()).into_any_element(),
                Some(small) => plate.overflow_hidden().child(img(small).size_full().object_fit(ObjectFit::Contain)).into_any_element(),
                None => plate.bg(rgb(CONTROL)).into_any_element(),
            };
            pictures = pictures.child(div().relative().flex_none()
                .child(shown)
                .child(div().id(("drop", at * 100 + n)).absolute().top(px(4.)).right(px(4.)).size(px(22.)).flex().items_center().justify_center().rounded(px(6.)).bg(rgb(CARD)).cursor_pointer()
                    .hover(|s| s.bg(rgb(HOVER))).child(icon("x", 12, INK2))
                    .on_click(cx.listener(move |notes, _, _, cx| {
                        if let Some(line) = notes.open.as_mut().and_then(|open| open.lines.get_mut(at)).filter(|line| n < line.pictures.len()) {
                            line.pictures.remove(n);
                            notes.edited(cx);
                        }
                    }))));
        }
        div().w_full().flex().items_start().gap(px(12.)).px(px(6.)).py(px(4.)).rounded(px(8.)).hover(|row| row.bg(rgb(HOVER)))
            .drag_over::<Carried>(move |row, carried, _, _| if carried.0 == at { row } else { row.bg(rgb(HOVER)) })
            .on_drop(cx.listener(move |notes, carried: &Carried, _, cx| notes.carry(carried.0, at, cx)))
            .child(badge)
            .child(div().flex_1().min_w_0().flex().flex_col().gap(px(8.))
                .child(div().w_full().when(ticked, |words| words.text_color(rgb(INK3))).child(Textarea::new(&line.field).appearance(false).text_size(px(14.)).context_menu(crate::fields::menu(&line.field))))
                .children((!item.pictures.is_empty()).then_some(pictures)))
            .into_any_element()
    }

    /// The note in view: its title, where it stands with its chat, and its items.
    fn sheet(&self, open: &Open, window: &Window, cx: &mut Context<Self>) -> AnyElement {
        let hand = self.hands.get(&open.id);
        let items: Vec<Item> = open.lines.iter().map(|line| Item { text: line.field.read(cx).value().to_string(), pictures: line.pictures.clone() }).collect();
        let filled = items.iter().any(|item| !item.text.trim().is_empty() || !item.pictures.is_empty());
        let over = match (hand, self.handing) {
            (_, Some(_)) => None,
            (None, _) => Some(primary("hand", "Hand to a chat")),
            (Some(_), _) => Some(edged("hand", "Hand over again")),
        };
        // The chats of its project: with one there, the key asks which takes it.
        let project = open.project;
        // A chat run in a terminal takes no words from here.
        let chats: Vec<&Talk> = self.chats.iter().filter(|talk| talk.project == project && talk.state != "terminal").collect();
        let choose = !chats.is_empty();
        let to = (self.menu == Some(Menu::Hand)).then(|| {
            let mut card = self.card(cx).child(Self::choice("to-new", Some("plus"), "New chat").on_click(cx.listener(|notes, _, _, cx| notes.hand(None, cx))));
            for (at, talk) in chats.iter().enumerate() {
                let session = talk.session.clone();
                card = card.child(Self::choice(("to", at), Some("message"), if talk.title.is_empty() { "Untitled" } else { &talk.title })
                    .on_click(cx.listener(move |notes, _, _, cx| notes.hand(Some(session.clone()), cx))));
            }
            crate::theme::dropped("hand-to", card)
        });
        // Its project: with another to go to, the name is the key that moves it there.
        let place = div().flex().items_center().gap(px(6.)).text_size(px(13.)).text_color(rgb(INK2)).child(icon("folder", 14, INK3)).child(SharedString::from(self.project_name(project)));
        let place = if self.projects.len() > 1 {
            let elsewhere = (self.menu == Some(Menu::Move)).then(|| {
                let mut card = self.card(cx).child(div().h(px(26.)).px(px(10.)).flex().items_center().text_size(px(12.)).text_color(rgb(INK3)).child("Move to"));
                for (at, (id, name, _)) in self.projects.iter().enumerate().filter(|(_, other)| other.0 != project) {
                    let id = *id;
                    card = card.child(Self::choice(("move", at), None, name).on_click(cx.listener(move |notes, _, _, cx| notes.move_to(id, cx))));
                }
                crate::theme::dropped("move-to", card)
            });
            div().flex_none().child(crate::theme::drops(key("place", "").child(place).child(icon("chevron-down", 12, INK3)), self.menu == Some(Menu::Move),
                cx.listener(|notes, open: &bool, _, cx| notes.toggle(Menu::Move, *open, cx)))).children(elsewhere)
        } else {
            place.flex_none()
        };
        let pinned = self.list.iter().any(|note| note.id == open.id && note.pinned);
        let pin = key("pin", "").px(px(6.)).when(pinned, |pin| pin.bg(rgb(CONTROL))).child(icon("pin", 14, if pinned { INK } else { INK3 }))
            .tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(if pinned { "Unpin" } else { "Pin to the top" }).build(window, cx))
            .on_click(cx.listener(|notes, _, _, cx| notes.pin(cx)));
        // The title on a row of its own, as wide as the note: a long one wraps there, line under
        // line, and the keys stay in their row under it.
        // Its rows 30 high: the kit's fields are 1.25 rem whatever their size, and a title's
        // second row lay over its first.
        let title = div().w_full().font_weight(FontWeight::SEMIBOLD)
            .child(Textarea::new(&open.title).appearance(false).text_size(px(22.)).line_height(px(30.)).context_menu(crate::fields::menu(&open.title)));
        let head = div().w_full().flex().flex_wrap().items_center().gap(px(10.))
            .child(place)
            .child(div().flex_1())
            .child(pin)
            .child(if self.copied.as_ref().is_some_and(|copied| copied.0 == open.id) {
                key("copy", "Copied").child(icon("check", 14, LIVE)).flex_row_reverse()
            } else {
                key("copy", "Copy").tooltip(|window, cx| gpui_component::tooltip::Tooltip::new("Copy its words and pictures").build(window, cx)).on_click(cx.listener(|notes, _, _, cx| notes.copy(cx)))
            })
            .child(key("delete", "Delete").on_click(cx.listener(|notes, _, window, cx| notes.delete(None, window, cx))))
            .children(over.filter(|_| filled).map(|hand| div().flex_none().child(if choose {
                crate::theme::drops(hand, self.menu == Some(Menu::Hand), cx.listener(|notes, open: &bool, _, cx| notes.toggle(Menu::Hand, *open, cx)))
            } else {
                hand.on_click(cx.listener(|notes, _, _, cx| notes.hand(None, cx)))
            }).children(to)))
            .children(self.handing.map(|says| div().flex_none().text_size(px(13.)).text_color(rgb(INK3)).child(says)));

        // Where its chat is with it, and the way there.
        let stands = hand.map(|hand| {
            let working = self.chats.iter().any(|talk| talk.session == hand.session && talk.state == "working");
            // Its number as its badge says it: blank lines have none.
            let filled = items.iter().filter(|item| !item.text.trim().is_empty() || !item.pictures.is_empty());
            let number = hand.doing.as_ref().and_then(|doing| filled.clone().position(|item| note::same(&note::step(item), doing)));
            let says = match number {
                Some(at) => format!("Its chat is on number {}", at + 1),
                None if hand.done.len() == hand.items.len() => format!("Its chat did all {}", hand.items.len()),
                None => format!("Its chat did {} of {}", hand.done.len(), hand.items.len()),
            };
            let session = hand.session.clone();
            div().w_full().flex().items_center().gap(px(8.)).text_size(px(13.)).text_color(rgb(INK2))
                .child(div().size(px(6.)).flex_none().rounded_full().bg(rgb(if working { LIVE } else { 0x4A4A4A })))
                .child(div().min_w_0().truncate().child(SharedString::from(says)))
                .child(key("open", "Open").on_click(cx.listener(move |_, _, _, cx| cx.emit(Opened { session: session.clone(), chat: None }))))
        });

        // Built only where they show (`lazy`): the line typed in, and the first ones of a note just
        // opened, are always.
        self.heights.frame();
        let mut list = div().w_full().flex().flex_col().gap(px(4.));
        let mut number = 0;
        for (at, (line, item)) in open.lines.iter().zip(&items).enumerate() {
            let blank = item.text.trim().is_empty() && item.pictures.is_empty();
            if !blank {
                number += 1;
            }
            let done = hand.and_then(|hand| hand.done.iter().find(|done| note::same(&note::step(item), done))).filter(|_| !blank).cloned();
            // Some 90 letters to a row of 20; pictures in rows of 150.
            let rows: usize = item.text.split('\n').map(|text| text.len() / 90 + 1).sum();
            let guess = px(10. + 20. * rows as f32 + if item.pictures.is_empty() { 0. } else { 164. });
            // Those made small since stand as wide as they are, so on other rows.
            let made = item.pictures.iter().filter(|path| self.small.get(*path).is_some_and(Option::is_some) || self.whole.get(*path) == Some(&true)).count();
            let stands = Stands { guess, held: (item.pictures.len() * 1000 + made) as u64, always: (at < FIRST && self.heights.fresh()) || line.field.focus_handle(cx).is_focused(window) };
            let notes = cx.entity();
            list = list.child(lazy(line.field.entity_id(), &self.heights, stands, move |_, cx| notes.update(cx, |notes, cx| notes.row(at, number, done, cx))));
        }
        let lines = div().w_full()
            // Backspace on a line with nothing on it takes the line away.
            .capture_action(cx.listener(|notes, _: &Backspace, window, cx| {
                let Some(open) = &mut notes.open else { return };
                let Some(at) = open.lines.iter().position(|line| line.field.focus_handle(cx).is_focused(window)) else { return };
                if at > 0 && open.lines[at].pictures.is_empty() && open.lines[at].field.read(cx).value().is_empty() {
                    // The last line stays: it is where the next thing is written.
                    if at + 1 < open.lines.len() {
                        open.lines.remove(at);
                        notes.edited(cx);
                    }
                    let Some(open) = &notes.open else { return };
                    // The caret goes on at the end of the line above, as in any editor.
                    open.lines[at - 1].field.update(cx, |field, cx| Notes::to_end(field, window, cx));
                    cx.stop_propagation();
                }
            }))
            // Alt with Up or Down moves the line the caret is on.
            .capture_key_down(cx.listener(|notes, event: &gpui::KeyDownEvent, window, cx| {
                let keys = &event.keystroke;
                let down = match keys.key.as_str() {
                    "up" => false,
                    "down" => true,
                    _ => return,
                };
                if keys.modifiers.alt && !keys.modifiers.control && !keys.modifiers.shift && notes.nudge(down, window, cx) {
                    cx.stop_propagation();
                }
            }))
            // Up at a line's start and Down at its end go on to the line beside it.
            .capture_action(cx.listener(|notes, _: &MoveUp, window, cx| notes.step(false, window, cx)))
            .capture_action(cx.listener(|notes, _: &MoveDown, window, cx| notes.step(true, window, cx)))
            // A paste that carries a picture or files is kept as those; words go to the line.
            .capture_action(cx.listener(|notes, _: &Paste, window, cx| {
                let Some(clip) = cx.read_from_clipboard() else { return };
                let (mut pasted, mut files) = (Vec::new(), Vec::new());
                for entry in clip.entries() {
                    match entry {
                        ClipboardEntry::Image(picture) => pasted.push((picture.bytes.clone(), match picture.format {
                            ImageFormat::Jpeg => "jpg",
                            ImageFormat::Webp => "webp",
                            ImageFormat::Gif => "gif",
                            ImageFormat::Svg => "svg",
                            ImageFormat::Bmp => "bmp",
                            ImageFormat::Tiff => "tiff",
                            _ => "png",
                        })),
                        ClipboardEntry::ExternalPaths(paths) => files.extend(paths.paths().iter().cloned()),
                        ClipboardEntry::String(_) => {}
                    }
                }
                if !pasted.is_empty() || !files.is_empty() {
                    cx.stop_propagation();
                    notes.attach(pasted, files, window, cx);
                } else if let Some(items) = clip.text().as_deref().and_then(pasted_note) {
                    // A note copied: its items are lines, their pictures under them.
                    cx.stop_propagation();
                    notes.paste_items(items, window, cx);
                }
            }))
            .child(list);
        div().id("note").flex_1().min_w_0().h_full().overflow_y_scrollbar()
            .on_drop(cx.listener(|notes, dropped: &ExternalPaths, window, cx| notes.attach(Vec::new(), dropped.paths().to_vec(), window, cx)))
            .child(div().w_full().max_w(px(760.)).mx_auto().px(px(36.)).py(px(28.)).flex().flex_col().gap(px(16.))
                .child(div().w_full().flex().flex_col().gap(px(8.)).child(title).child(head))
                .children(stands)
                .child(lines))
            // A press in the room under the lines writes on the last of them.
            .child(div().id("under").w_full().h(px(160.)).cursor_text().on_click(cx.listener(|notes, _, window, cx| {
                if let Some(last) = notes.open.as_ref().and_then(|open| open.lines.last()) {
                    last.field.update(cx, |field, cx| Notes::to_end(field, window, cx));
                }
            })))
            .into_any_element()
    }
}

impl Render for Notes {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        // What was stored or read of the note in view while it was not drawn.
        for land in std::mem::take(&mut self.landing) {
            self.land(land, window, cx);
        }
        if self.stale {
            self.read(window, cx);
        }
        for project in std::mem::take(&mut self.plans) {
            self.hands_of(project, cx);
        }
        self.recheck(window, cx);
        self.shrink(window, cx);
        let sheet: AnyElement = match &self.open {
            Some(open) => self.sheet(open, window, cx),
            None => div().flex_1().p(px(40.)).text_size(px(13.)).text_color(rgb(INK3))
                .child(if self.reading { "" } else { "No notes yet." }).into_any_element(),
        };
        div().size_full().flex().flex_col()
            .children(self.error.clone().map(|error| div().px(px(24.)).pt(px(12.)).text_size(px(12.5)).text_color(rgb(HELD)).child(SharedString::from(error))))
            .child(div().flex_1().min_h_0().w_full().flex().child(self.side(cx)).child(sheet))
            .into_any_element()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn pinned_notes_lead_the_list_and_a_carried_line_never_passes_the_last() {
        let note = |id, updated: &str, pinned| Listed { id, project: 1, title: String::new(), updated: updated.to_string(), pinned };
        let mut list = vec![note(1, "2026-12-01", false), note(2, "2026-12-03", false), note(3, "2026-11-01", true)];
        sorted(&mut list);
        assert_eq!(list.iter().map(|note| note.id).collect::<Vec<_>>(), [3, 2, 1]);
        // Four lines, the fourth the one to write on: a line takes the place it is put down on.
        assert_eq!(landing(0, 2, 4), Some(2));
        assert_eq!(landing(2, 0, 4), Some(0));
        assert_eq!(landing(0, 3, 4), Some(2), "put down on the last line, it lands before it");
        assert_eq!(landing(1, 1, 4), None);
        assert_eq!(landing(3, 0, 4), None, "the last line stays last");
        assert_eq!(landing(0, 0, 1), None);
    }

    #[test]
    fn a_note_copied_pastes_as_its_items_and_other_words_stay_words() {
        let items = vec![Item { text: "The close key sits too low".into(), pictures: vec!["/tmp/a b.png".into()] }, Item { text: "Copy pictures too".into(), pictures: vec![] }];
        let copied = words("Fix the bar", &items);
        assert_eq!(pasted_note(&copied), Some(items.clone()), "{copied}");
        assert_eq!(pasted_note(&note::body(&items)), Some(items), "without its title too");
        // A numbered list of more than one is a note; one item, or prose, is words.
        assert_eq!(pasted_note("1. one\n2. two\n").map(|items| items.len()), Some(2));
        assert_eq!(pasted_note("1. one\n"), None);
        assert_eq!(pasted_note("A paragraph.\n\nAnother one."), None);
        assert_eq!(pasted_note("# Not a note\njust words"), None);
    }

    #[test]
    fn a_copy_leaves_out_and_counts_the_pictures_whose_files_are_gone() {
        let dir = std::env::temp_dir().join(format!("relay-notes-clip-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let shot = dir.join("shot.png");
        image::RgbImage::new(2, 2).save(&shot).unwrap();
        let items = vec![Item { text: "a <b> & c".into(), pictures: vec![shot.to_string_lossy().into_owned(), dir.join("gone.png").to_string_lossy().into_owned()] }];
        let (clip, missing) = clip("T", &items);
        assert_eq!(missing, 1);
        let kinds: Vec<&str> = clip.iter().map(|entry| entry.0).collect();
        assert!(["text/plain", "text/html", "image/png", "text/uri-list"].iter().all(|kind| kinds.contains(kind)), "{kinds:?}");
        let html = String::from_utf8(clip.iter().find(|entry| entry.0 == "text/html").unwrap().1.clone()).unwrap();
        assert!(html.contains("a &lt;b&gt; &amp; c") && html.matches("<img").count() == 1, "{html}");
        // No picture read, no picture offered: words alone.
        let (clip, missing) = clip_of_gone(&dir);
        assert_eq!((clip.len(), missing), (3, 1));
        let _ = std::fs::remove_dir_all(&dir);
    }

    fn clip_of_gone(dir: &Path) -> (Vec<(&'static str, Vec<u8>)>, usize) {
        clip("", &[Item { text: "x".into(), pictures: vec![dir.join("gone.png").to_string_lossy().into_owned()] }])
    }

    #[test]
    fn a_date_is_a_month_and_a_day() {
        assert_eq!(day("2026-12-04T09:30:00Z"), "Dec 4");
        assert_eq!(day("2026-01-21T00:00:00.123Z"), "Jan 21");
        assert_eq!(day("soon"), "");
    }

    #[test]
    fn what_is_pasted_and_dropped_is_kept_beside_the_note() {
        let dir = std::env::temp_dir().join(format!("relay-notes-test-{}", std::process::id()));
        let from = dir.join("from");
        std::fs::create_dir_all(&from).unwrap();
        std::fs::write(from.join("shot.PNG"), b"p").unwrap();
        std::fs::write(from.join("log.txt"), b"t").unwrap();
        let (pictures, others) = keep(&dir.join("images"), 7, vec![(b"pasted".to_vec(), "png")], vec![from.join("shot.PNG"), from.join("log.txt")]).unwrap();
        assert_eq!(pictures.len(), 2, "{pictures:?}");
        assert!(pictures.iter().all(|path| Path::new(path).is_file() && path.contains("/images/note-7-") && path.ends_with(".png")), "{pictures:?}");
        assert_eq!(std::fs::read(&pictures[0]).unwrap(), b"pasted");
        // A file that is not a picture stays where it is and is named.
        assert_eq!(others, [from.join("log.txt").to_string_lossy()]);
        let _ = std::fs::remove_dir_all(&dir);
    }
}

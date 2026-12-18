//! Notes (design 55, sheet 16): lists of things to fix, each with the pictures that show it,
//! handed to a chat as they stand. One column: a line per item, Enter for the next, a picture
//! pasted or dropped onto the line it belongs to. The stored note is the Markdown v4 writes
//! (`relay_chat::note`), so both windows read the same notes. Handed over (`notes.hand`), a
//! note's items are the chat's plan, and each item is ticked when the plan says it is done.
//! A note is pinned to the top of the list, moved to another project from its project's name,
//! and its items put in another order by their numbers (dragged, or Alt with Up or Down).
//! Notes moves to a window of its own ([`Own`]) and back: while it is there, the page only says
//! so, and the note it had in view is the page's again when it closes.
use std::cell::RefCell;
use std::collections::{HashMap, HashSet};
use std::path::{Path, PathBuf};
use std::rc::Rc;
use std::sync::Arc;
use std::time::Duration;

use gpui::{
    AnyElement, AnyWindowHandle, App, Bounds, ClipboardEntry, Context, Div, Entity, EventEmitter, ExternalPaths, Focusable, FontWeight, ImageFormat, MouseButton, ObjectFit,
    RenderImage, SharedString, Subscription, Task, WeakEntity, Window, div, img, prelude::*, px, rgb, size,
};
use gpui_component::input::{Backspace, InputEvent, MoveDown, MoveUp, Paste, Position, Textarea, TextareaState};
use gpui_component::scroll::ScrollableElement as _;
use relay_chat::note::{self, Item};
use serde_json::{Value, json};

use crate::chat::{key, primary};
use crate::icons::icon;
use crate::link::{Link, Refused};
use crate::panel::quiet;
use crate::rules::edged;
use crate::terminal::corner;
use crate::theme::*;

/// What the page asks of the window: show this chat, given whole when it was just made.
pub struct Opened {
    pub session: String,
    pub chat: Option<Value>,
}

struct Listed {
    id: i64,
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

/// The list open under one of the page's keys.
#[derive(Clone, Copy, PartialEq)]
enum Menu {
    New,
    Move,
    Hand,
}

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
    dirty: bool,
    _sub: Subscription,
}

pub struct Notes {
    link: Arc<Link>,
    /// Each project's id, name and folder.
    projects: Vec<(i64, String, String)>,
    list: Vec<Listed>,
    hands: HashMap<i64, Hand>,
    /// The chats, most recently used first.
    chats: Vec<Talk>,
    open: Option<Open>,
    /// The save that waits for typing to pause.
    saving: Option<Task<()>>,
    /// The note's pictures made small, by path, when first drawn (`None` until then, and for a
    /// file that is gone): given back when another note is in view and when the page is left.
    small: HashMap<String, Option<Arc<RenderImage>>>,
    menu: Option<Menu>,
    /// The note deleted last, until something else is done: it can come back.
    deleted: Option<(i64, String)>,
    /// A note is being handed over: what is said while it is.
    handing: Option<&'static str>,
    error: Option<String>,
    reading: bool,
    stale: bool,
    /// This is the Notes of a window of its own.
    own: bool,
    /// The note to put in view once the list is read, when none is.
    wanted: Option<i64>,
    /// The page hears Notes go to a window of its own, and come back.
    _apart: Option<Subscription>,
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

    /// What the engine said, for the Notes of a window of its own.
    pub fn heard(event: &str, payload: &Value, cx: &mut App) {
        let Some(notes) = cx.try_global::<Apart>().and_then(|apart| apart.window.as_ref()?.1.upgrade()) else { return };
        match event {
            "chat.changed" => notes.update(cx, |notes, cx| notes.chat(&payload["chat"], cx)),
            "notes.changed" | "notes.deleted" | "chat.plan.changed" => notes.update(cx, |notes, cx| notes.told(cx)),
            _ => {}
        }
    }
}

/// Notes' writes of what was typed that have not answered. Each starts at once, off the
/// window's thread, and the window waits for those still running as it quits (`main`): a task of
/// its own would never run again then, and the last words typed would be lost.
#[derive(Default)]
pub struct Writing(Rc<RefCell<Vec<Task<()>>>>);

impl gpui::Global for Writing {}

impl Writing {
    /// Stores a note's title and body; what the engine answered comes back on what it returns.
    fn start(link: Arc<Link>, (id, title, body): (i64, String, String), cx: &mut App) -> async_channel::Receiver<Result<Value, Refused>> {
        let (answer, answered) = async_channel::bounded(1);
        let write = cx.background_executor().spawn(async move {
            let _ = answer.try_send(link.call("notes.update", json!({"note_id": id, "title": title, "body": body})));
        });
        let mut running = cx.default_global::<Writing>().0.borrow_mut();
        running.retain(|write| !write.is_ready());
        running.push(write);
        answered
    }

    /// Waits for the writes still running, those begun as the windows close too.
    pub fn done(cx: &mut App) -> impl Future<Output = ()> + use<> {
        let running = cx.default_global::<Writing>().0.clone();
        async move {
            loop {
                let next = running.borrow_mut().pop();
                let Some(write) = next else { break };
                write.await;
            }
        }
    }
}

/// Notes' own window: what is typed there is stored as on the page, and when it closes.
pub struct Own {
    notes: Entity<Notes>,
}

impl Own {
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
                (notes.own, notes.wanted) = (true, note);
                notes.read(window, cx);
                notes
            });
            let apart = cx.default_global::<Apart>();
            (apart.window, apart.unheard) = (Some((window.window_handle(), notes.downgrade())), Some(notes.clone()));
            let own = cx.new(|cx: &mut Context<Own>| {
                // However the window goes, what was typed is stored and the page has Notes again.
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
    fn render(&mut self, _: &mut Window, _: &mut Context<Self>) -> impl IntoElement {
        frame().child(div().size_full().bg(rgb(PAGE)).text_color(rgb(INK)).font_family(SANS).text_size(px(13.)).child(self.notes.clone()))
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

impl Notes {
    pub fn new(link: Arc<Link>, projects: Vec<(i64, String, String)>, window: &mut Window, cx: &mut Context<Self>) -> Self {
        let mut notes = Self::made(link, projects, cx);
        notes._apart = Some(cx.observe_global_in::<Apart>(window, |notes, _, cx| notes.apart(cx)));
        match Apart::window(cx) {
            Some(_) => notes.stale = true,
            None => notes.read(window, cx),
        }
        notes
    }

    fn made(link: Arc<Link>, projects: Vec<(i64, String, String)>, cx: &mut Context<Self>) -> Self {
        // However it goes (the window closed, the program quits), what was typed is stored.
        cx.on_release(|notes: &mut Notes, cx| {
            if let Some(typed) = notes.open.as_ref().filter(|open| open.dirty).and_then(|_| notes.written(cx)) {
                drop(Writing::start(notes.link.clone(), typed, cx));
            }
        }).detach();
        Notes {
            link, projects, list: Vec::new(), hands: HashMap::new(), chats: Vec::new(), open: None, saving: None, small: HashMap::new(), menu: None, deleted: None, handing: None,
            error: None, reading: false, stale: false, own: false, wanted: None, _apart: None,
        }
    }

    /// Notes went to a window of its own, or came back: the page lets go of its note while the
    /// window has it, and reads again after, on the note the window had in view.
    fn apart(&mut self, cx: &mut Context<Self>) {
        match Apart::window(cx) {
            Some(_) if self.open.is_some() => {
                self.flush(cx);
                (self.open, self.menu) = (None, None);
            }
            Some(_) => return,
            None if !self.stale => return,
            None => self.wanted = cx.global::<Apart>().last,
        }
        cx.notify();
    }

    /// Stores what was typed, then opens Notes in a window of its own on the same note.
    fn out(&mut self, cx: &mut Context<Self>) {
        let note = self.open.as_ref().map(|open| open.id);
        let typed = self.open.as_ref().is_some_and(|open| open.dirty).then(|| self.written(cx)).flatten();
        if let Some(open) = &mut self.open {
            open.dirty = false;
        }
        (self.saving, self.stale) = (None, true);
        let answered = typed.map(|typed| Writing::start(self.link.clone(), typed, cx));
        let (link, projects) = (self.link.clone(), self.projects.clone());
        cx.spawn(async move |_, cx| {
            if let Some(answered) = answered {
                let _ = answered.recv().await;
            }
            cx.update(|cx| Own::open(link, projects, note, cx));
        }).detach();
    }

    /// The engine said a note, a plan or a chat changed.
    pub fn told(&mut self, cx: &mut Context<Self>) {
        self.stale = true;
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
    /// the page is being left.
    pub fn flush(&mut self, cx: &mut Context<Self>) {
        self.store(cx);
        for small in self.small.drain().filter_map(|(_, small)| small) {
            cx.drop_image(small, None);
        }
    }

    /// Words typed and not stored yet are stored now, not when the typing pauses.
    fn store(&mut self, cx: &mut Context<Self>) {
        self.saving = None;
        self.save(cx);
    }

    /// Gives back the pictures made small that the note in view does not show.
    fn let_go(&mut self, cx: &mut Context<Self>) {
        let shown: HashSet<&String> = self.open.iter().flat_map(|open| open.lines.iter().flat_map(|line| &line.pictures)).collect();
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
                            id: note["id"].as_i64()?,
                            title: note["title"].as_str().unwrap_or_default().trim().to_string(), updated: note["updated_at"].as_str()?.to_string(),
                            pinned: note["pinned"] == true,
                        })).collect();
                        sorted(&mut notes.list);
                        let texts = |list: &Value| list.as_array().into_iter().flatten().filter_map(|text| text.as_str().map(str::to_string)).collect::<Vec<_>>();
                        notes.hands = hands.iter().filter_map(|hand| Some((hand["note_id"].as_i64()?, Hand {
                            session: hand["session"].as_str()?.to_string(), items: texts(&hand["items"]), done: texts(&hand["done"]), doing: hand["doing"].as_str().map(str::to_string),
                        }))).collect();
                        notes.chats = chats["chats"].as_array().into_iter().flatten().filter_map(|chat| Some(Talk {
                            session: chat["session"].as_str()?.to_string(), project: chat["project_id"].as_i64()?,
                            title: chat["title"].as_str().unwrap_or_default().to_string(), state: chat["state"].as_str()?.to_string(),
                        })).collect();
                        // The note in view is read again when someone else wrote it; one that is
                        // gone gives its place to the newest.
                        let listed = notes.open.as_ref().map(|open| notes.list.iter().find(|note| note.id == open.id).map(|note| (note.id, note.updated != open.at && !open.dirty)));
                        match listed {
                            Some(Some((id, true))) => notes.pick(id, window, cx),
                            Some(Some(_)) => {}
                            Some(None) | None => match notes.wanted.take().filter(|id| notes.list.iter().any(|note| note.id == *id)).or(notes.list.first().map(|note| note.id)) {
                                Some(first) => notes.pick(first, window, cx),
                                None => notes.open = None,
                            },
                        }
                    }
                    Err(refused) => notes.error = Some(refused.words()),
                }
                cx.notify();
            }).ok();
        }).detach();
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

    /// Puts a note in view, storing first what was typed in the one before.
    fn pick(&mut self, id: i64, window: &mut Window, cx: &mut Context<Self>) {
        self.store(cx);
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call("notes.get", json!({"note_id": id})) }).await;
            this.update_in(cx, |notes, window, cx| {
                match got {
                    Ok(stored) => {
                        let title = cx.new(|cx| TextareaState::new(window, cx).auto_grow(1, 1).submit_on_enter(true).placeholder("Untitled"));
                        title.update(cx, |field, cx| field.set_value(stored["title"].as_str().unwrap_or_default().to_string(), window, cx));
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
                        let lines: Vec<Line> = note::items(stored["body"].as_str().unwrap_or_default()).into_iter().map(|item| Self::line(&item.text, item.pictures, window, cx)).collect();
                        // Always a line to write the next thing on.
                        let fresh = lines.is_empty() && stored["title"].as_str().is_none_or(|title| title.trim().is_empty());
                        if fresh {
                            title.update(cx, |field, cx| field.focus(window, cx));
                        }
                        notes.open = Some(Open {
                            id, project: stored["project_id"].as_i64().unwrap_or_default(), title, lines, at: stored["updated_at"].as_str().unwrap_or_default().to_string(), dirty: false, _sub,
                        });
                        notes.trail(window, cx);
                        notes.let_go(cx);
                    }
                    Err(refused) => notes.error = Some(refused.words()),
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// The note in view as it stands on screen: its title and its body.
    fn written(&self, cx: &App) -> Option<(i64, String, String)> {
        let open = self.open.as_ref()?;
        let items: Vec<Item> = open.lines.iter().map(|line| Item { text: line.field.read(cx).value().to_string(), pictures: line.pictures.clone() }).collect();
        Some((open.id, open.title.read(cx).value().trim().to_string(), note::body(&items)))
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

    fn save(&mut self, cx: &mut Context<Self>) {
        if !self.open.as_ref().is_some_and(|open| open.dirty) {
            return;
        }
        let Some(typed) = self.written(cx) else { return };
        if let Some(open) = &mut self.open {
            open.dirty = false;
        }
        let id = typed.0;
        if let Some(listed) = self.list.iter_mut().find(|note| note.id == id) {
            listed.title = typed.1.clone();
        }
        let answered = Writing::start(self.link.clone(), typed, cx);
        cx.spawn(async move |this, cx| {
            let Ok(saved) = answered.recv().await else { return };
            this.update(cx, |notes, cx| {
                match (saved, notes.open.as_mut().filter(|open| open.id == id)) {
                    (Ok(saved), Some(open)) => open.at = saved["updated_at"].as_str().unwrap_or_default().to_string(),
                    (Err(refused), open) => {
                        notes.error = Some(format!("Not saved. {}", refused.words()));
                        if let Some(open) = open {
                            open.dirty = true;
                        }
                    }
                    _ => {}
                }
                cx.notify();
            }).ok();
        }).detach();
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
        self.after("notes.move", json!({"note_id": id, "project_id": project}), id, cx);
        cx.notify();
    }

    /// One change to a note other than its words: what the engine answers is how the note
    /// stands, and a refusal is said.
    fn after(&mut self, op: &'static str, ask: Value, id: i64, cx: &mut Context<Self>) {
        let link = self.link.clone();
        cx.spawn(async move |this, cx| {
            let done = cx.background_executor().spawn(async move { link.call(op, ask) }).await;
            this.update(cx, |notes, cx| {
                match done {
                    Ok(stored) => {
                        notes.error = None;
                        if let Some(open) = notes.open.as_mut().filter(|open| open.id == id) {
                            open.project = stored["project_id"].as_i64().unwrap_or(open.project);
                            // Its words did not change: nothing to read again for it.
                            if !open.dirty {
                                open.at = stored["updated_at"].as_str().unwrap_or_default().to_string();
                            }
                        }
                    }
                    Err(refused) => notes.error = Some(refused.words()),
                }
                notes.told(cx);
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
                        notes.told(cx);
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
        let title = self.list.iter().find(|note| note.id == id).map(|note| note.title.clone()).unwrap_or_default();
        // What was typed in the note deleted is stored first, by the same request after it, so
        // that Undo brings it back whole; one brought back stores the note in view.
        let typed = match back {
            Some(_) => {
                self.store(cx);
                None
            }
            None => {
                self.saving = None;
                self.open.as_ref().is_some_and(|open| open.dirty).then(|| self.written(cx)).flatten()
            }
        };
        if back.is_none() {
            self.open = None;
            self.let_go(cx);
        }
        let title = typed.as_ref().map_or(title, |typed| typed.1.clone());
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let done = cx.background_executor().spawn(async move {
                if let Some((_, named, body)) = typed {
                    let _ = link.call("notes.update", json!({"note_id": id, "title": named, "body": body}));
                }
                link.call(if back.is_some() { "notes.restore" } else { "notes.delete" }, json!({"note_id": id}))
            }).await;
            this.update_in(cx, |notes, window, cx| {
                match done {
                    Ok(_) if back.is_some() => {
                        notes.deleted = None;
                        notes.pick(id, window, cx);
                    }
                    Ok(_) => notes.deleted = Some((id, title)),
                    Err(refused) => notes.error = Some(refused.words()),
                }
                notes.told(cx);
            }).ok();
        }).detach();
    }

    /// Hands the note in view to a chat of its project and asks the window to show it: the
    /// chat named, or a new one started as Settings says new chats start.
    fn hand(&mut self, to: Option<String>, window: &mut Window, cx: &mut Context<Self>) {
        self.menu = None;
        let Some((id, title, body)) = self.written(cx) else { return };
        let Some(project) = self.open.as_ref().map(|open| open.project) else { return };
        if self.handing.is_some() {
            return;
        }
        (self.handing, self.saving, self.error) = (Some(if to.is_some() { "Handing it over" } else { "Starting its chat" }), None, None);
        if let Some(open) = &mut self.open {
            open.dirty = false;
        }
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let got: Result<(String, Value), Refused> = cx.background_executor().spawn(async move {
                link.call("notes.update", json!({"note_id": id, "title": title, "body": body}))?;
                let session = match to {
                    Some(session) => session,
                    None => {
                        let v5 = link.call("settings.get", json!({"path": "v5"}))?["value"].take();
                        let mut ask = json!({"project_id": project, "provider": "claude", "worktree": crate::settings::place_of(&v5)});
                        for key in ["model", "effort"] {
                            if v5["new"][key].is_string() {
                                ask[key] = v5["new"][key].clone();
                            }
                        }
                        link.call("session.create", ask)?["name"].as_str().unwrap_or_default().to_string()
                    }
                };
                let handed = link.call("notes.hand", json!({"note_id": id, "session": session}))?;
                let mut written = link.call("chat.write", json!({"session": session, "text": handed["text"]}))?;
                Ok((session, written["chat"].take()))
            }).await;
            this.update(cx, |notes, cx| {
                notes.handing = None;
                match got {
                    Ok((session, chat)) => cx.emit(Opened { session, chat: Some(chat) }),
                    Err(refused) => notes.error = Some(refused.words()),
                }
                notes.told(cx);
            }).ok();
        }).detach();
    }

    fn project_name(&self, id: i64) -> String {
        self.projects.iter().find(|project| project.0 == id).map(|project| project.1.clone()).unwrap_or_default()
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
        let mut list = div().id("notes-list").flex_1().min_h_0().overflow_y_scrollbar().flex().flex_col().gap(px(2.));
        for listed in &self.list {
            let (id, on) = (listed.id, self.open.as_ref().is_some_and(|open| open.id == listed.id));
            let state = match self.hands.get(&id) {
                None => "Not handed over".to_string(),
                Some(hand) if hand.done.len() == hand.items.len() => format!("Done, {0} of {0}", hand.items.len()),
                Some(hand) => format!("{} of {} done", hand.done.len(), hand.items.len()),
            };
            let title = if listed.title.is_empty() { "Untitled".to_string() } else { listed.title.clone() };
            list = list.child(div().id(("note", id as u64)).w_full().px(px(12.)).py(px(9.)).flex().flex_col().gap(px(3.)).rounded(px(8.)).cursor_pointer()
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
                })));
        }
        let undo = self.deleted.clone().map(|(id, title)| {
            div().w_full().px(px(12.)).py(px(4.)).flex().items_center().gap(px(8.)).text_size(px(12.)).text_color(rgb(INK3))
                .child(div().flex_1().min_w_0().truncate().child(SharedString::from(format!("Deleted {}", if title.is_empty() { "a note".to_string() } else { title }))))
                .child(key("undo", "Undo").on_click(cx.listener(move |notes, _, window, cx| notes.delete(Some(id), window, cx))))
        });
        // In a window of its own, the head is what moves it and its last key what closes it;
        // on the page, that key opens the window.
        let away = if self.own {
            corner("back", "x", "Back to the main window").on_click(|_, window, _| window.remove_window())
        } else {
            corner("apart", "external-link", "Open in its own window").on_click(cx.listener(|notes, _, _, cx| notes.out(cx)))
        };
        let own = self.own;
        div().w(px(292.)).h_full().flex_none().flex().flex_col().gap(px(10.)).p(px(12.)).border_r_1().border_color(edge())
            .child(div().w_full().pl(px(12.)).pt(px(12.)).flex().items_center().gap(px(6.))
                .when(own, |head| head.on_mouse_down(MouseButton::Left, |event, window, _| {
                    if event.click_count == 2 { window.zoom_window() } else { window.start_window_move() }
                }))
                .child(div().flex_1().text_size(px(22.)).font_weight(FontWeight::SEMIBOLD).child("Notes"))
                .child(div().flex_none().on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation()).child(fresh).children(menu))
                .child(away.on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())))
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

    /// The note in view: its title, where it stands with its chat, and its items.
    fn sheet(&self, open: &Open, cx: &mut Context<Self>) -> AnyElement {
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
        let chats: Vec<&Talk> = self.chats.iter().filter(|talk| talk.project == project).collect();
        let choose = !chats.is_empty();
        let to = (self.menu == Some(Menu::Hand)).then(|| {
            let mut card = self.card(cx).child(Self::choice("to-new", Some("plus"), "New chat").on_click(cx.listener(|notes, _, window, cx| notes.hand(None, window, cx))));
            for (at, talk) in chats.iter().enumerate() {
                let session = talk.session.clone();
                card = card.child(Self::choice(("to", at), Some("message"), if talk.title.is_empty() { "Untitled" } else { &talk.title })
                    .on_click(cx.listener(move |notes, _, window, cx| notes.hand(Some(session.clone()), window, cx))));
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
        let head = div().w_full().flex().items_center().gap(px(10.))
            .child(div().flex_1().min_w_0().font_weight(FontWeight::SEMIBOLD).child(Textarea::new(&open.title).appearance(false).text_size(px(22.))))
            .child(place)
            .child(pin)
            .child(key("delete", "Delete").on_click(cx.listener(|notes, _, window, cx| notes.delete(None, window, cx))))
            .children(over.filter(|_| filled).map(|hand| div().flex_none().child(if choose {
                crate::theme::drops(hand, self.menu == Some(Menu::Hand), cx.listener(|notes, open: &bool, _, cx| notes.toggle(Menu::Hand, *open, cx)))
            } else {
                hand.on_click(cx.listener(|notes, _, window, cx| notes.hand(None, window, cx)))
            }).children(to)))
            .children(self.handing.map(|says| div().flex_none().text_size(px(13.)).text_color(rgb(INK3)).child(says)));

        // Where its chat is with it, and the way there.
        let stands = hand.map(|hand| {
            let working = self.chats.iter().any(|talk| talk.session == hand.session && talk.state == "working");
            let number = hand.doing.as_ref().and_then(|doing| items.iter().position(|item| note::same(&note::step(item), doing)));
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

        let mut list = div().w_full().flex().flex_col().gap(px(4.));
        let mut number = 0;
        for (at, (line, item)) in open.lines.iter().zip(&items).enumerate() {
            let blank = item.text.trim().is_empty() && item.pictures.is_empty();
            if !blank {
                number += 1;
            }
            let done = !blank && hand.is_some_and(|hand| hand.done.iter().any(|done| note::same(&note::step(item), done)));
            let badge = div().size(px(22.)).mt(px(3.)).flex().flex_none().items_center().justify_center().rounded_full().font_family(MONO).text_size(px(11.)).text_color(rgb(INK2));
            let badge = match (blank, done) {
                (true, _) => badge.into_any_element(),
                (_, true) => badge.bg(rgb(CONTROL)).child(icon("check", 12, LIVE)).into_any_element(),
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
                    _ if drawn_whole(path) => img(PathBuf::from(path)).h(px(150.)).max_w(px(520.)).rounded(px(8.)).border_1().border_color(edge()).into_any_element(),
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
            list = list.child(div().w_full().flex().items_start().gap(px(12.)).rounded(px(8.))
                .drag_over::<Carried>(move |row, carried, _, _| if carried.0 == at { row } else { row.bg(rgb(HOVER)) })
                .on_drop(cx.listener(move |notes, carried: &Carried, _, cx| notes.carry(carried.0, at, cx)))
                .child(badge)
                .child(div().flex_1().min_w_0().flex().flex_col().gap(px(8.))
                    .child(div().w_full().when(done, |words| words.text_color(rgb(INK3))).child(Textarea::new(&line.field).appearance(false).text_size(px(14.))))
                    .children((!item.pictures.is_empty()).then_some(pictures))));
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
                    open.lines[at - 1].field.update(cx, |field, cx| field.focus(window, cx));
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
                }
            }))
            .child(list);
        div().id("note").flex_1().min_w_0().h_full().overflow_y_scrollbar()
            .on_drop(cx.listener(|notes, dropped: &ExternalPaths, window, cx| notes.attach(Vec::new(), dropped.paths().to_vec(), window, cx)))
            .child(div().w_full().max_w(px(760.)).mx_auto().px(px(36.)).py(px(28.)).flex().flex_col().gap(px(16.))
                .child(head)
                .children(stands)
                .child(lines))
            .into_any_element()
    }
}

impl Render for Notes {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        // In a window of its own, the page says so and shows the way to it.
        if let Some(apart) = Apart::window(cx).filter(|_| !self.own) {
            return div().size_full().p(px(24.)).flex().flex_col().items_start().gap(px(10.))
                .child(quiet("Notes is in a window of its own. Closing that window brings it back here."))
                .child(div().id("to-window").h(px(28.)).px(px(10.)).flex().items_center().rounded(px(8.)).cursor_pointer()
                    .border_1().border_color(edge2()).text_size(px(12.5)).text_color(rgb(INK)).hover(|key| key.bg(rgb(HOVER)))
                    .child("Show the window")
                    .on_click(move |_, _, cx| drop(apart.update(cx, |_, window, _| window.activate_window()))))
                .into_any_element();
        }
        if self.stale {
            self.read(window, cx);
        }
        self.shrink(window, cx);
        let sheet: AnyElement = match &self.open {
            Some(open) => self.sheet(open, cx),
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
        let note = |id, updated: &str, pinned| Listed { id, title: String::new(), updated: updated.to_string(), pinned };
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

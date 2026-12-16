//! Notes (design 55, sheet 16): lists of things to fix, each with the pictures that show it,
//! handed to a chat as they stand. One column: a line per item, Enter for the next, a picture
//! pasted or dropped onto the line it belongs to. The stored note is the Markdown v4 writes
//! (`relay_chat::note`), so both windows read the same notes. Handed over (`notes.hand`), a
//! note's items are the chat's plan, and each item is ticked when the plan says it is done.
use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::sync::Arc;
use std::time::Duration;

use gpui::{AnyElement, ClipboardEntry, Context, Div, Entity, EventEmitter, ExternalPaths, Focusable, FontWeight, ImageFormat, SharedString, Subscription, Task, Window, anchored, deferred, div, img, prelude::*, px, rgb};
use gpui_component::input::{Backspace, InputEvent, MoveDown, MoveUp, Paste, Position, Textarea, TextareaState};
use gpui_component::scroll::ScrollableElement as _;
use relay_chat::note::{self, Item};
use serde_json::{Value, json};

use crate::chat::{key, primary};
use crate::icons::icon;
use crate::link::{Link, Refused};
use crate::rules::edged;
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
    /// Each chat's state, by session.
    chats: HashMap<String, String>,
    open: Option<Open>,
    /// The save that waits for typing to pause.
    saving: Option<Task<()>>,
    /// The list of projects under "New" is open.
    menu: bool,
    /// The note deleted last, until something else is done: it can come back.
    deleted: Option<(i64, String)>,
    handing: bool,
    error: Option<String>,
    reading: bool,
    stale: bool,
}

impl EventEmitter<Opened> for Notes {}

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
        let mut notes = Notes {
            link, projects, list: Vec::new(), hands: HashMap::new(), chats: HashMap::new(), open: None, saving: None, menu: false, deleted: None, handing: false,
            error: None, reading: false, stale: false,
        };
        notes.read(window, cx);
        notes
    }

    /// The engine said a note, a plan or a chat changed.
    pub fn told(&mut self, cx: &mut Context<Self>) {
        self.stale = true;
        cx.notify();
    }

    /// A chat changed: the note handed to it says whether it works. Nothing is read for it.
    pub fn chat(&mut self, chat: &Value, cx: &mut Context<Self>) {
        let (Some(session), Some(state)) = (chat["session"].as_str(), chat["state"].as_str()) else { return };
        if self.chats.get(session).is_none_or(|before| before != state) {
            self.chats.insert(session.to_string(), state.to_string());
            cx.notify();
        }
    }

    /// Words typed and not stored yet are stored now: the page is being left.
    pub fn flush(&mut self, cx: &mut Context<Self>) {
        self.saving = None;
        self.save(cx);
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
                        })).collect();
                        notes.list.sort_by(|a, b| b.updated.cmp(&a.updated));
                        let texts = |list: &Value| list.as_array().into_iter().flatten().filter_map(|text| text.as_str().map(str::to_string)).collect::<Vec<_>>();
                        notes.hands = hands.iter().filter_map(|hand| Some((hand["note_id"].as_i64()?, Hand {
                            session: hand["session"].as_str()?.to_string(), items: texts(&hand["items"]), done: texts(&hand["done"]), doing: hand["doing"].as_str().map(str::to_string),
                        }))).collect();
                        notes.chats = chats["chats"].as_array().into_iter().flatten().filter_map(|chat| {
                            Some((chat["session"].as_str()?.to_string(), chat["state"].as_str()?.to_string()))
                        }).collect();
                        // The note in view is read again when someone else wrote it; one that is
                        // gone gives its place to the newest.
                        let listed = notes.open.as_ref().map(|open| notes.list.iter().find(|note| note.id == open.id).map(|note| (note.id, note.updated != open.at && !open.dirty)));
                        match listed {
                            Some(Some((id, true))) => notes.pick(id, window, cx),
                            Some(Some(_)) => {}
                            Some(None) | None => match notes.list.first().map(|note| note.id) {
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
        self.flush(cx);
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
                    }
                    Err(refused) => notes.error = Some(refused.words()),
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// The note in view as it stands on screen: its title and its body.
    fn written(&self, cx: &Context<Self>) -> Option<(i64, String, String)> {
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
        let Some((id, title, body)) = self.written(cx) else { return };
        if let Some(open) = &mut self.open {
            open.dirty = false;
        }
        if let Some(listed) = self.list.iter_mut().find(|note| note.id == id) {
            listed.title = title.clone();
        }
        let link = self.link.clone();
        cx.spawn(async move |this, cx| {
            let saved = cx.background_executor().spawn(async move { link.call("notes.update", json!({"note_id": id, "title": title, "body": body})) }).await;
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

    fn create(&mut self, project: i64, window: &mut Window, cx: &mut Context<Self>) {
        self.menu = false;
        self.flush(cx);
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
        self.saving = None;
        if back.is_none() {
            self.open = None;
        }
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let done = cx.background_executor().spawn(async move { link.call(if back.is_some() { "notes.restore" } else { "notes.delete" }, json!({"note_id": id})) }).await;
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

    /// Hands the note in view to a new chat in its project, started as Settings says new chats
    /// start, and asks the window to show it.
    fn hand(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let Some((id, title, body)) = self.written(cx) else { return };
        let Some(project) = self.open.as_ref().map(|open| open.project) else { return };
        if self.handing {
            return;
        }
        (self.handing, self.saving, self.error) = (true, None, None);
        if let Some(open) = &mut self.open {
            open.dirty = false;
        }
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let got: Result<(String, Value), Refused> = cx.background_executor().spawn(async move {
                link.call("notes.update", json!({"note_id": id, "title": title, "body": body}))?;
                let v5 = link.call("settings.get", json!({"path": "v5"}))?["value"].take();
                let mut ask = json!({"project_id": project, "provider": "claude", "worktree": crate::settings::place_of(&v5)});
                for key in ["model", "effort"] {
                    if v5["new"][key].is_string() {
                        ask[key] = v5["new"][key].clone();
                    }
                }
                let session = link.call("session.create", ask)?["name"].as_str().unwrap_or_default().to_string();
                let handed = link.call("notes.hand", json!({"note_id": id, "session": session}))?;
                let mut written = link.call("chat.write", json!({"session": session, "text": handed["text"]}))?;
                Ok((session, written["chat"].take()))
            }).await;
            this.update(cx, |notes, cx| {
                notes.handing = false;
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
        let fresh = edged("new", "New").child(icon("plus", 14, INK2)).flex_row_reverse().on_click(cx.listener(move |notes, _, window, cx| {
            match first.filter(|_| !several) {
                Some(only) => notes.create(only, window, cx),
                None => notes.menu = !notes.menu,
            }
            cx.notify();
        }));
        let menu = self.menu.then(|| {
            let mut card = div().occlude().mt(px(6.)).min_w(px(160.)).p(px(4.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col()
                .on_mouse_down_out(cx.listener(|notes, _, _, cx| {
                    notes.menu = false;
                    cx.notify();
                }));
            for (at, (id, name, _)) in self.projects.iter().enumerate() {
                let id = *id;
                card = card.child(div().id(("in", at)).h(px(30.)).px(px(10.)).flex().items_center().rounded(px(8.)).text_size(px(13.)).text_color(rgb(INK2)).cursor_pointer()
                    .hover(|s| s.bg(rgb(HOVER)).text_color(rgb(INK))).child(SharedString::from(name.clone()))
                    .on_click(cx.listener(move |notes, _, window, cx| notes.create(id, window, cx))));
            }
            deferred(anchored().snap_to_window().child(card)).with_priority(1)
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
        div().w(px(292.)).h_full().flex_none().flex().flex_col().gap(px(10.)).p(px(12.)).border_r_1().border_color(edge())
            .child(div().w_full().px(px(12.)).pt(px(12.)).flex().items_center()
                .child(div().flex_1().text_size(px(22.)).font_weight(FontWeight::SEMIBOLD).child("Notes"))
                .child(div().flex_none().child(fresh).children(menu)))
            .children(undo)
            .child(list)
    }

    /// The note in view: its title, where it stands with its chat, and its items.
    fn sheet(&self, open: &Open, cx: &mut Context<Self>) -> AnyElement {
        let hand = self.hands.get(&open.id);
        let items: Vec<Item> = open.lines.iter().map(|line| Item { text: line.field.read(cx).value().to_string(), pictures: line.pictures.clone() }).collect();
        let filled = items.iter().any(|item| !item.text.trim().is_empty() || !item.pictures.is_empty());
        let over = match (hand, self.handing) {
            (_, true) => None,
            (None, _) => Some(primary("hand", "Hand to a chat")),
            (Some(_), _) => Some(edged("hand", "Hand over again")),
        };
        let head = div().w_full().flex().items_center().gap(px(10.))
            .child(div().flex_1().min_w_0().font_weight(FontWeight::SEMIBOLD).child(Textarea::new(&open.title).appearance(false).text_size(px(22.))))
            .child(div().flex_none().flex().items_center().gap(px(6.)).text_size(px(13.)).text_color(rgb(INK2)).child(icon("folder", 14, INK3)).child(SharedString::from(self.project_name(open.project))))
            .child(key("delete", "Delete").on_click(cx.listener(|notes, _, window, cx| notes.delete(None, window, cx))))
            .children(over.filter(|_| filled).map(|hand| hand.on_click(cx.listener(|notes, _, window, cx| notes.hand(window, cx)))))
            .children(self.handing.then(|| div().flex_none().text_size(px(13.)).text_color(rgb(INK3)).child("Starting its chat")));

        // Where its chat is with it, and the way there.
        let stands = hand.map(|hand| {
            let working = self.chats.get(&hand.session).is_some_and(|state| state == "working");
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
                (true, _) => badge,
                (_, true) => badge.bg(rgb(CONTROL)).child(icon("check", 12, LIVE)),
                _ => badge.border_1().border_color(edge2()).child(SharedString::from(number.to_string())),
            };
            // Under the words, which the field sets in by this much.
            let mut pictures = div().pl(px(10.)).pb(px(6.)).flex().flex_wrap().gap(px(8.));
            for (n, path) in item.pictures.iter().enumerate() {
                pictures = pictures.child(div().relative().flex_none()
                    .child(img(PathBuf::from(path)).h(px(150.)).max_w(px(520.)).rounded(px(8.)).border_1().border_color(edge()))
                    .child(div().id(("drop", at * 100 + n)).absolute().top(px(4.)).right(px(4.)).size(px(22.)).flex().items_center().justify_center().rounded(px(6.)).bg(rgb(CARD)).cursor_pointer()
                        .hover(|s| s.bg(rgb(HOVER))).child(icon("x", 12, INK2))
                        .on_click(cx.listener(move |notes, _, _, cx| {
                            if let Some(line) = notes.open.as_mut().and_then(|open| open.lines.get_mut(at)).filter(|line| n < line.pictures.len()) {
                                line.pictures.remove(n);
                                notes.edited(cx);
                            }
                        }))));
            }
            list = list.child(div().w_full().flex().items_start().gap(px(12.))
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
        if self.stale {
            self.read(window, cx);
        }
        let sheet: AnyElement = match &self.open {
            Some(open) => self.sheet(open, cx),
            None => div().flex_1().p(px(40.)).text_size(px(13.)).text_color(rgb(INK3))
                .child(if self.reading { "" } else { "No notes yet." }).into_any_element(),
        };
        div().size_full().flex().flex_col()
            .children(self.error.clone().map(|error| div().px(px(24.)).pt(px(12.)).text_size(px(12.5)).text_color(rgb(HELD)).child(SharedString::from(error))))
            .child(div().flex_1().min_h_0().w_full().flex().child(self.side(cx)).child(sheet))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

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

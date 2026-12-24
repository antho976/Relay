//! The window, in columns from its top edge to its foot: the chats by project down the side, the
//! page (a chat, or the place a new one starts) with its name over it, and the panel beside it.
use crate::chat::{Pane, key};
use crate::icons::icon;
use crate::link::{Incoming, Link, Refused, Told};
use crate::pages::{Key, Tab};
use crate::panel::Panel;
use crate::theme::*;
use gpui::{
    AnyElement, ClipboardItem, Context, DismissEvent, Div, Entity, ExternalPaths, FontWeight, MouseButton, MouseDownEvent, Pixels, Point, SharedString, Stateful,
    Focusable, StyleRefinement, Subscription, Task, WeakEntity, Window, anchored, deferred, div, prelude::*, px, relative, rgb,
};
use gpui_component::input::{Input, InputEvent, InputState, Paste, Textarea, TextareaState};
use gpui_component::menu::{PopupMenu, PopupMenuItem};
use gpui_component::scroll::ScrollableElement as _;
use relay_bus::ops::chat::{ChatPr, ChatView};
use relay_chat::links::Place;
use relay_chat::wire::Heard;
use serde_json::{Value, json};
use std::collections::{HashMap, HashSet};
use std::sync::Arc;
use std::time::{Duration, Instant};

const SIDEBAR: f32 = 300.;
/// How tall the head of each column is: the side list's keys, the page's name, the panel's strip.
pub const BAR: f32 = 48.;
/// The room the window's own three keys take at its top right corner.
pub const CORNER: f32 = 3. * 30. + 10.;
/// How many of a project's chats the side list shows before "older".
const FEW: usize = 4;

/// What the engine is asked to tell this window about.
const EVENTS: &[&str] = &["chat.*", "session.changed", "session.deleted", "project.changed", "project.deleted", "file.changed", "git.changed", "bus.lagged", "worktree.changed",
    "skill.changed", "skill.deleted", "plugin.changed", "gaming.changed", "settings.changed", "notes.changed", "notes.deleted",
    "video.changed", "video.render.changed", "clips.changed", "thread.local", "money.changed", "gym.changed", "design.changed", "design.deleted", "provider.changed",
    // An agent's own questions to the person (`ask.question`, `ask.pick`, `ask.review`).
    "ask.changed"];
/// Those of them the window itself shows nothing of: the panel, the chat, the Library, Notes and
/// Settings hear them, and draw what they change.
const OTHERS: &[&str] = &["file.changed", "git.changed", "worktree.changed", "notes.changed", "notes.deleted", "chat.plan.changed", "video.changed", "video.render.changed", "clips.changed",
    "design.changed", "design.deleted", "money.changed", "gym.changed", "thread.local"];
/// The least a chat and the panel beside it are each drawn in.
const NARROWEST: f32 = 380.;

/// Hands a notification to the desktop, off the window's thread.
fn say(said: crate::tell::Said, cx: &mut Context<Shell>) {
    // The wait for a press lasts as long as the notification stands, and holds no thread: the
    // bus library wakes it ([`crate::tell::show`]).
    let chat = said.chat.clone();
    cx.spawn(async move |shell, cx| {
        if cx.background_executor().spawn(crate::tell::show(said)).await {
            let _ = shell.update(cx, |shell, cx| {
                shell.pressed = Some(chat);
                cx.notify();
            });
        }
    })
    .detach();
}

/// The models a new chat can ask for; `None` is whatever the person's own Claude settings say.
/// Claude Code's own names for its newest models and its effort levels (`claude --help`): the
/// models until it has listed its own (`chat::choices`), the efforts always.
pub const MODELS: &[(&str, Option<&str>)] = &[("Your default", None), ("Fable", Some("fable")), ("Opus", Some("opus")), ("Sonnet", Some("sonnet")), ("Haiku", Some("haiku"))];
pub const EFFORTS: &[(&str, Option<&str>)] = &[("Your default", None), ("Low", Some("low")), ("Medium", Some("medium")), ("High", Some("high")), ("Extra high", Some("xhigh")), ("Max", Some("max"))];

#[derive(Clone, PartialEq)]
enum Page {
    /// Where a new chat starts.
    Home,
    Chat(String),
    Library,
    Settings,
    /// A project's settings, by its id.
    Project(i64),
}

#[derive(Clone, Copy, PartialEq)]
enum Menu {
    Project,
    Model,
    Effort,
    /// What can be done to a chat of the side list, by its session's id.
    Chat(i64),
    /// What can be done to a project of the side list, by its id.
    Of(i64),
    /// What can be done to a group of chats, by its id.
    Group(u64),
}

/// A chat's row dragged in the side list, onto another to group the two: its session and title.
#[derive(Clone)]
struct Dragged(String, String);

impl Render for Dragged {
    fn render(&mut self, _: &mut Window, _: &mut Context<Self>) -> impl IntoElement {
        div().h(px(30.)).max_w(px(220.)).px(px(10.)).flex().items_center().rounded(px(8.)).bg(rgb(SELECTED)).border_1().border_color(edge2())
            .text_size(px(13.)).text_color(rgb(INK)).child(div().truncate().child(SharedString::from(self.1.clone())))
    }
}

/// An id for a new group: the time it was made, in milliseconds.
fn new_group_id() -> u64 {
    std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(1, |since| since.as_millis() as u64)
}

struct Project {
    id: i64,
    name: String,
    /// Its folder.
    path: String,
    /// Its folder is not on the disk (any more), as last read: off the window's thread.
    gone: bool,
}

/// Whether a project's folder is missing from the disk. A stat, so never on the window's thread:
/// a folder on a mount that went away can hold it for seconds.
fn missing(path: &str) -> bool {
    !path.is_empty() && !std::path::Path::new(path).exists()
}

/// In place of a project's id on the new-chat page: the chat is to have no folder.
const NOWHERE: i64 = 0;

/// What a new chat is made with: its folder (as picked), model, effort and where it works.
type Made = (i64, Option<String>, Option<&'static str>, &'static str);

/// A piece of the window that is drawn by itself: what it painted stands from frame to frame
/// until the window's own state changes or something in it does. A reply being written is drawn
/// some twenty times a second, and the side list, the title bar and the panel with it were laid
/// out and painted again each time.
struct Part {
    shell: WeakEntity<Shell>,
    draw: fn(&mut Shell, &mut Window, &mut Context<Shell>) -> Div,
    _heard: Subscription,
}

impl Part {
    fn of(cx: &mut Context<Shell>, draw: fn(&mut Shell, &mut Window, &mut Context<Shell>) -> Div) -> Entity<Part> {
        let shell = cx.entity();
        cx.new(|cx| Part { shell: shell.downgrade(), draw, _heard: cx.observe(&shell, |_, _, cx| cx.notify()) })
    }
}

impl Render for Part {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        let draw = self.draw;
        self.shell.update(cx, |shell, cx| draw(shell, window, cx)).unwrap_or_else(|_| div())
    }
}

/// What a page or the panel is laid out as, whatever it holds: all the room it is given.
fn whole() -> StyleRefinement {
    StyleRefinement::default().size_full()
}

pub struct Shell {
    /// The chats whose turn ended while the person was not looking at them, by their session's
    /// id: "Done" in the side list until opened. Only a turn seen to end counts, so an `ended` the
    /// engine adds to every idle chat when it restarts marks none.
    done: HashSet<i64>,
    /// Chats that came into the side list after it was first read, by their session's id, and
    /// when: their rows appear (`theme::appears`) while that is fresh, and never again after.
    arrived: HashMap<i64, std::time::Instant>,
    /// The side list has been read once: what is in it then is no arrival.
    listed: bool,
    /// What Relay holds and what the plan has left, under the side list.
    meters: Option<Entity<crate::meters::Meters>>,
    /// The title bar and the side list, each drawn by itself.
    top: Entity<Part>,
    left: Entity<Part>,
    link: Option<Arc<Link>>,
    /// Why there is no engine to talk to.
    down: Option<String>,
    /// The engine reached does not know a chat: it was started before v5 was built.
    old: bool,
    projects: Vec<Project>,
    /// Relay's own folder for the chats that have none (`project.home`), once it was made.
    nowhere: Option<Project>,
    chats: Vec<ChatView>,
    /// The agents' open questions (`ask.question`, `ask.pick`, `ask.review`) by chat: the engine
    /// does not count them in a chat's `asks`, and a chat with one waits for the person.
    questions: relay_chat::asked::Waiting,
    page: Page,
    pane: Option<Entity<Pane>>,
    /// What was written to a chat and not sent when it was left, by its session.
    drafts: HashMap<String, crate::chat::Draft>,
    back: Vec<Page>,
    forward: Vec<Page>,
    sidebar: bool,
    /// The panel beside the chat: made when opened, for the chat in view, and dropped when
    /// closed. `beside` remembers that it is open, what it shows and its width across chats.
    panel: Option<Entity<Panel>>,
    beside: Option<Key>,
    /// The agent of the chat in view was drawing when its events were last heard.
    drawing: bool,
    /// What the panel last showed, a tab or a page of the person's: what it opens on again.
    tab: Key,
    /// What the chat in view's agent pointed at (`chat.show`), until the next frame opens it:
    /// whether it is a file's changes, and the file.
    showing: Option<(bool, String)>,
    /// A design it pointed at, and a layer of it.
    showing_design: Option<(i64, Option<String>)>,
    /// A notification was pressed: the chat it was about, if one, shown at the next frame.
    pressed: Option<Option<String>>,
    /// As dragged; half the room until it is.
    panel_width: Option<f32>,
    resizing: bool,
    folded: HashSet<i64>,
    /// The projects whose older chats are listed too.
    unfolded: HashSet<i64>,
    /// The new chat's field, folder and model.
    /// What the person is told when they are not looking (a chat needs them, a chat is done).
    tell: crate::tell::Tell,
    /// Library, while it is the page in view.
    library: Option<(Entity<crate::library::Library>, gpui::Subscription)>,
    /// Settings, while it is the page in view.
    settings: Option<Entity<crate::settings::Settings>>,
    /// A project's settings, while they are the page in view.
    project_page: Option<Entity<crate::project::ProjectPage>>,
    /// Where a new chat works, as Settings has it: `new` (a worktree of its own) or `primary`.
    place: &'static str,
    /// The folder whose remote was last asked for ahead of a new chat, and when.
    fetched: Option<(i64, Instant)>,
    field: Entity<TextareaState>,
    /// Repositories in the person's workspaces that are no project yet, read when the folder
    /// list opens: the workspace's id, the path, the name.
    unlisted: Vec<(i64, String, String)>,
    /// The side list's search: chats by title, session name or folder, newest first; Ctrl K
    /// comes to it from anywhere and Enter opens the first found.
    query: Entity<InputState>,
    /// The folder list's own search.
    folder_query: Entity<InputState>,
    /// The person's name and picture, as Settings stores them (`v5.me`).
    me: (String, Option<String>),
    /// Pictures pasted or dropped on the new chat's field, to go with its first words.
    held: Entity<crate::attach::Held>,
    project: Option<i64>,
    /// What a new chat asks for (`fable`), as stored or picked; `None`, or one Claude Code no
    /// longer offers, is the person's default (`chat::chosen`).
    model: Option<String>,
    /// The models on this PC (`thread.models`): id, name, and whether its file is here.
    locals: Vec<(String, String, bool)>,
    /// The id of the one of them a new chat was given, in place of `model`: by its name, as
    /// `locals` is read again in another order.
    local: Option<String>,
    effort: usize,
    /// `v5.new` as last read, which `model` and `effort` were set from.
    new_settings: Option<serde_json::Value>,
    /// A chat made for the field's words whose first message the engine refused: what it was
    /// made with and its session, so the words sent again go to it rather than make another.
    made: Option<(Made, String)>,
    menu: Option<Menu>,
    /// The Copy a right press on selected text offers, where it was pressed.
    selection_menu: Option<(Point<Pixels>, Entity<PopupMenu>, Subscription)>,
    /// A chat's list was asked to close it: the next press does.
    closing: bool,
    /// A chat being named: its session, the field its row (or, from the title bar, its title)
    /// became, and whether it is the title's.
    naming: Option<(String, Entity<InputState>, Subscription, bool)>,
    /// Chats kept together (`groups`), as stored under `v5.groups`.
    groups: Vec<crate::groups::Group>,
    /// The groups folded in the side list.
    folded_groups: HashSet<u64>,
    /// A group being named: its id and the field its row became.
    naming_group: Option<(u64, Entity<InputState>, Subscription)>,
    /// A chat's list shows the chats it can be grouped with.
    grouping: bool,
    /// The new chat joins this group when made: it was started from its tabs' `+`.
    joining: Option<u64>,
    /// What the side list says of the last thing done to a chat, and whether it was refused.
    said: Option<(String, bool)>,
    starting: bool,
    /// Enter was pressed while a picture pasted or dropped was still being read: the chat starts
    /// once it is.
    waiting: bool,
    error: Option<String>,
    /// One read of the lists is on its way.
    refreshing: Option<Task<()>>,
    /// When the lists were last asked for.
    refreshed: Option<std::time::Instant>,
    /// Something changed after that read began: the lists are read again when it is done.
    again: bool,
    /// A measuring run's frame times (`RELAY_DESKTOP_FRAMES`).
    meter: Option<Meter>,
    _subs: Vec<Subscription>,
}

impl Shell {
    pub fn new(window: &mut Window, cx: &mut Context<Self>) -> Self {
        let field = cx.new(|cx| TextareaState::new(window, cx).auto_grow(1, 12).submit_on_enter(true).placeholder("Describe a task or ask a question"));
        let mut subs = vec![cx.subscribe_in(&field, window, |shell: &mut Shell, _, event: &InputEvent, window, cx| {
            match event {
                InputEvent::PressEnter { shift: false, .. } => shell.start(window, cx),
                InputEvent::Change => shell.head_start(cx),
                _ => {}
            }
        }), cx.observe_window_activation(window, |shell, window, cx| {
            let front = window.is_window_active();
            shell.tell.front(front);
            if let Some(meters) = &shell.meters {
                meters.update(cx, |meters, cx| meters.front(front, cx));
            }
            if front && shell.saw() {
                cx.notify();
            }
        }),
        // Notes in a window of its own: a chat it hands a note to opens here.
        cx.observe_global_in::<crate::notes::Apart>(window, |_, window, cx| {
            if let Some(notes) = crate::notes::Apart::unheard(cx) {
                cx.subscribe_in(&notes, window, |shell: &mut Shell, _, opened, window, cx| {
                    shell.noted(opened, window, cx);
                    window.activate_window();
                }).detach();
            }
        })];
        let held = cx.new(|_| crate::attach::Held::default());
        // A picture read while Enter waited for it: the chat starts now.
        subs.push(cx.subscribe_in(&held, window, |shell: &mut Shell, held, _: &crate::attach::Taken, window, cx| {
            if shell.waiting && !held.read(cx).taking() {
                shell.start(window, cx);
            }
        }));
        let query = cx.new(|cx| InputState::new(window, cx).placeholder("Search chats"));
        subs.push(cx.subscribe_in(&query, window, |shell: &mut Shell, query, event: &InputEvent, window, cx| match event {
            InputEvent::Change => cx.notify(),
            InputEvent::PressEnter { .. } => {
                let typed = query.read(cx).value().to_string();
                if let Some(session) = shell.found(&typed).first().map(|chat| chat.session.clone()) {
                    query.update(cx, |query, cx| query.set_value("", window, cx));
                    // Its pane takes the keys as it is made (`shown`).
                    shell.show(Page::Chat(session), window, cx);
                }
            }
            _ => {}
        }));
        let folder_query = cx.new(|cx| InputState::new(window, cx).placeholder("Search"));
        subs.push(cx.subscribe_in(&folder_query, window, |shell: &mut Shell, query, event: &InputEvent, window, cx| match event {
            InputEvent::Change => cx.notify(),
            // Enter takes the first folder found: one of the person's, else one to add.
            InputEvent::PressEnter { .. } => {
                let typed = query.read(cx).value().trim().to_string();
                if typed.is_empty() {
                    return;
                }
                if let Some(id) = shell.projects.iter().find(|project| finds(&typed, &[&project.name, &project.path])).map(|project| project.id) {
                    shell.project = Some(id);
                    shell.menu = None;
                } else if let Some((workspace, path, _)) = shell.unlisted.iter().find(|(_, path, name)| finds(&typed, &[name, path])).cloned() {
                    shell.add(workspace, path, cx);
                }
                query.update(cx, |query, cx| query.set_value("", window, cx));
                shell.field.update(cx, |field, cx| field.focus(window, cx));
                cx.notify();
            }
            _ => {}
        }));
        field.update(cx, |field, cx| field.focus(window, cx));
        let mut shell = Shell {
            top: Part::of(cx, Shell::bar), left: Part::of(cx, |shell, _, cx| shell.side(cx)),
            link: None, down: None, old: false, projects: Vec::new(), nowhere: None, chats: Vec::new(), questions: Default::default(), page: Page::Home, pane: None, drafts: HashMap::new(), back: Vec::new(), forward: Vec::new(),
            done: HashSet::new(), arrived: HashMap::new(), listed: false, meters: None, sidebar: true, panel: None, beside: None, drawing: false, tab: Key::Tab(Tab::Changes), showing: None, showing_design: None, pressed: None, panel_width: None, resizing: false, folded: HashSet::new(), unfolded: HashSet::new(), tell: crate::tell::Tell::new(), library: None, settings: None, project_page: None, place: "new", fetched: None, field, unlisted: Vec::new(), query, folder_query, me: (String::new(), None), held, waiting: false, project: None, model: None, locals: Vec::new(), local: None, effort: 0, new_settings: None, made: None, menu: None, selection_menu: None, closing: false, naming: None, groups: Vec::new(), folded_groups: HashSet::new(), naming_group: None, grouping: false, joining: None, said: None, starting: false, error: None, refreshing: None, refreshed: None, again: false, meter: Meter::asked(), _subs: subs,
        };
        // Activation is told only when it changes: a window that opens behind another (another
        // workspace, focus kept by what was in front) starts as it is.
        shell.tell.front(window.is_window_active());
        shell.connect(cx);
        shell
    }

    /// Reaches the engine, reads the lists and listens; tries again while there is none. One
    /// link for as long as the window is open, connected again in place when the engine went:
    /// every page, tab and window that holds it carries on.
    fn connect(&mut self, cx: &mut Context<Self>) {
        cx.spawn(async move |this, cx| {
            let mut kept: Option<Arc<Link>> = None;
            loop {
                let again = kept.clone();
                let reached = cx.background_executor().spawn(async move {
                    match again {
                        Some(link) => link.reconnect(EVENTS).map(|told| (link, told)),
                        None => Link::connect(EVENTS),
                    }
                }).await;
                match reached {
                    Ok((link, told)) => {
                        let back = kept.replace(link.clone()).is_some();
                        if this.update(cx, |shell, cx| {
                            shell.link = Some(link.clone());
                            shell.down = None;
                            shell.refresh(cx);
                            shell.read_settings(cx);
                            if let Some(pane) = &shell.pane {
                                pane.update(cx, |pane, cx| pane.reload(link, cx));
                            }
                            // What a terminal prints is asked for on a connection: its shell is found again.
                            if back {
                                if let Some(panel) = &shell.panel {
                                    panel.update(cx, |panel, cx| panel.again(cx));
                                }
                                crate::terminal::Apart::again(cx);
                                crate::design::Apart::lagged(cx);
                                // Notes follows the events, and missed those while the engine was away.
                                crate::notes::Apart::heard("bus.lagged", &serde_json::Value::Null, cx);
                            }
                            cx.notify();
                        }).is_err() {
                            return;
                        }
                        // Everything waiting is taken in one go: a burst of events is one redraw.
                        while let Ok(first) = told.recv().await {
                            let mut batch = vec![first];
                            while let Ok(more) = told.try_recv() {
                                batch.push(more);
                            }
                            if this.update(cx, |shell, cx| shell.heard(batch, cx)).is_err() {
                                return;
                            }
                        }
                    }
                    Err(refused) => {
                        if this.update(cx, |shell, cx| {
                            shell.link = None;
                            shell.down = Some(refused.message.clone());
                            cx.notify();
                        }).is_err() {
                            return;
                        }
                    }
                }
                cx.background_executor().timer(Duration::from_secs(2)).await;
            }
        }).detach();
    }

    fn heard(&mut self, batch: Vec<Incoming>, cx: &mut Context<Self>) {
        let mut events: Vec<Heard> = Vec::new();
        let mut lists = false;
        // The window itself is drawn again only for what it shows: a reply being written is its
        // chat's to draw.
        let mut mine = false;
        for incoming in batch {
            let Told { ev, mut payload } = match incoming {
                Incoming::Told(told) => told,
                Incoming::Heard(chat, heard) => {
                    if matches!(&self.page, Page::Chat(session) if **session == *chat) {
                        events.push(heard);
                    }
                    continue;
                }
                Incoming::Gone => {
                    self.link = None;
                    self.down = Some("Relay's engine stopped".into());
                    mine = true;
                    continue;
                }
            };
            // What only a part of the window shows is that part's to draw: an agent saving files or
            // drawing told of a hundred changes a minute, and each drew the whole window again.
            mine |= !OTHERS.contains(&ev.as_str());
            crate::times::say(|| format!("told {ev}"));
            if matches!(ev.as_str(), "chat.changed" | "session.changed" | "file.changed" | "git.changed" | "worktree.changed" | "design.changed" | "design.deleted" | "plugin.changed")
                && let Some(panel) = &self.panel
            {
                panel.update(cx, |panel, cx| panel.told(&ev, &payload, cx));
            }
            if matches!(ev.as_str(), "video.changed" | "video.render.changed" | "clips.changed" | "design.changed" | "design.deleted" | "plugin.changed")
                && let Some((library, _)) = &self.library
            {
                library.update(cx, |library, cx| library.told(cx));
            }
            if matches!(ev.as_str(), "design.changed" | "design.deleted" | "video.changed" | "video.render.changed")
                && let Some(pane) = &self.pane
            {
                pane.update(cx, |pane, cx| pane.pictured(&ev, payload["id"].as_i64(), cx));
            }
            if ev == "session.changed" {
                crate::terminal::Apart::told(&payload, cx);
            }
            if ev == "worktree.changed" && let Some(project) = payload["project_id"].as_i64() {
                crate::terminal::Apart::made(project, cx);
            }
            crate::notes::Apart::heard(&ev, &payload, cx);
            crate::design::Apart::told(&ev, &payload, cx);
            if matches!(ev.as_str(), "project.changed" | "project.deleted" | "worktree.changed") && let Some(settings) = &self.settings {
                settings.update(cx, |settings, cx| settings.projects_told(cx));
            }
            if ev == "project.changed" && let Some(page) = &self.project_page {
                page.update(cx, |page, cx| page.told(cx));
            }
            match ev.as_str() {
                "chat.changed" => {
                    if let Ok(view) = serde_json::from_value::<ChatView>(payload["chat"].take()) {
                        // A turn that ended on a question to the person is not done: "needs you" stands.
                        let asks = self.questions.of(&view.session) > 0;
                        let worth = self.chats.iter().find(|chat| chat.session_id == view.session_id).and_then(|before| crate::tell::worth(before, &view))
                            .filter(|kind| *kind != crate::tell::Kind::Done || !asks);
                        if let Some(said) = worth.and_then(|kind| self.tell.chat(kind, &view)) {
                            say(said, cx);
                        }
                        if let Some(pane) = self.pane.as_ref().filter(|_| self.page == Page::Chat(view.session.clone())) {
                            pane.update(cx, |pane, cx| pane.viewed(view.clone(), cx));
                        }
                        if let Some(meters) = &self.meters && self.chats.iter().any(|chat| chat.session_id == view.session_id && chat.state != view.state) {
                            meters.update(cx, |meters, cx| meters.changed(cx));
                        }
                        if self.chats.iter().any(|chat| chat.session_id == view.session_id && chat.state == "working") && view.state != "working" {
                            self.done.insert(view.session_id);
                        }
                        // A list read before this change may answer after it: read it again then.
                        if self.refreshing.is_some() {
                            self.again = true;
                        }
                        match self.chats.iter_mut().find(|chat| chat.session_id == view.session_id) {
                            Some(chat) => *chat = view,
                            None => {
                                self.arrive(view.session_id);
                                self.chats.push(view);
                            }
                        }
                        self.saw();
                    }
                }
                // An agent asked the person something with its `ask` tool, or one was answered or
                // taken back: its chat's cards are read again, and a new one is said as a chat
                // that needs the person is.
                "ask.changed" => {
                    let session = payload["session"].as_str().unwrap_or_default().to_string();
                    // A list read before this may answer after it: read it again then.
                    if self.refreshing.is_some() {
                        self.again = true;
                    }
                    self.questions.told(&payload);
                    if payload["state"] == "open"
                        && let Some(chat) = self.chats.iter().find(|chat| chat.session == session)
                        && let Some(said) = self.tell.chat(crate::tell::Kind::Needs, chat)
                    {
                        say(said, cx);
                    }
                    if let Some(pane) = self.pane.as_ref().filter(|_| self.page == Page::Chat(session.clone())) {
                        pane.update(cx, |pane, cx| pane.asked(cx));
                    }
                }
                "file.changed" | "git.changed" | "worktree.changed" => {}
                "video.changed" | "video.render.changed" | "clips.changed" | "design.changed" | "design.deleted" => {}
                // Notes hears these itself (`notes::Apart::heard`, above).
                "notes.changed" | "notes.deleted" | "chat.plan.changed" => {}
                "gaming.changed" => {
                    if let Some(said) = self.tell.playing(payload["active"] == true) {
                        say(said, cx);
                    }
                }
                // The person's data changed: the open chat's charts of it are read again.
                "money.changed" | "gym.changed" => {
                    if let Some(pane) = &self.pane {
                        pane.update(cx, |pane, cx| pane.told(&ev, cx));
                    }
                }
                "provider.changed" => self.read_offered(cx),
                // A model of this PC loaded or gave the card back: Settings says which.
                "thread.local" => {
                    if let Some(settings) = &self.settings {
                        settings.update(cx, |settings, cx| settings.told(cx));
                    }
                }
                "settings.changed" => {
                    if payload["path"].as_str().is_some_and(|path| path.is_empty() || path.starts_with("v5")) {
                        self.read_settings(cx);
                    }
                    if let Some(settings) = &self.settings {
                        settings.update(cx, |settings, cx| settings.told(cx));
                    }
                }
                "skill.changed" | "skill.deleted" | "plugin.changed" => {
                    if let Some(pane) = &self.pane {
                        pane.update(cx, |pane, cx| pane.kits_told(cx));
                    }
                }
                // The agent of the chat in view points at something: the panel opens on it.
                "chat.show" => {
                    if matches!(&self.page, Page::Chat(session) if payload["session"].as_str() == Some(session)) {
                        if let Some(path) = payload["path"].as_str() {
                            self.showing = Some((payload["what"] == "change", path.to_string()));
                        } else if let Some(design) = payload["design_id"].as_i64() {
                            self.showing_design = Some((design, payload["layer"].as_str().map(str::to_string)));
                        }
                    }
                }
                "bus.lagged" => {
                    lists = true;
                    if let (Some(pane), Some(link)) = (&self.pane, &self.link) {
                        pane.update(cx, |pane, cx| pane.reload(link.clone(), cx));
                    }
                    if let Some(panel) = &self.panel {
                        panel.update(cx, |panel, cx| panel.lagged(cx));
                    }
                    crate::design::Apart::lagged(cx);
                }
                // A session of another kind changing is none of this list's business. The event is
                // the session itself.
                "session.changed" => lists |= payload["provider"].as_str().is_none_or(|provider| provider == "claude")
                    && self.chats.iter().find(|chat| Some(chat.session_id) == payload["id"].as_i64())
                        .is_none_or(|chat| payload["closed_at"].is_string() || payload["state"].as_str() != Some(known_state(chat))),
                _ => lists = true,
            }
        }
        if !events.is_empty() {
            if let Some(meter) = &mut self.meter {
                meter.heard(&events);
            }
            if let Some(pane) = &self.pane {
                pane.update(cx, |pane, cx| pane.heard(events, cx));
                // The chat's agent draws: the Design tab shows it as it is written, and a closed
                // panel opens on it once, when the drawing begins.
                let drawing = pane.read(cx).drawing();
                if drawing.is_some() && !self.drawing && self.panel.is_none() {
                    self.beside = Some(crate::panel::placed(self.tab, Tab::Design, cx));
                    self.beside(cx);
                }
                if (drawing.is_some() || self.drawing) && let Some(panel) = &self.panel {
                    self.drawing = drawing.is_some();
                    panel.update(cx, |panel, cx| panel.drawing(drawing, cx));
                } else {
                    self.drawing = drawing.is_some();
                }
            }
        }
        if lists {
            self.refresh(cx);
        }
        if mine {
            cx.notify();
        }
    }

    /// Reads what the person set for this window, and whether a game is open.
    fn read_settings(&mut self, cx: &mut Context<Self>) {
        let Some(link) = self.link.clone() else { return };
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move {
                crate::chat::read_default_model();
                (link.call("settings.get", json!({"path": "v5"})), link.call("app.status", json!({})), link.call("thread.models", json!({})))
            }).await;
            this.update(cx, |shell, cx| {
                if let Ok(status) = &got.1 {
                    shell.offered(crate::chat::offered_in(status), cx);
                }
                if let Ok(models) = &got.2 {
                    shell.locals = models["models"].as_array().into_iter().flatten()
                        .filter_map(|model| Some((model["id"].as_str()?.to_string(), model["name"].as_str()?.to_string(), model["present"] == true))).collect();
                    crate::chat::know_locals(shell.locals.iter().map(|(id, name, _)| (id.clone(), name.clone())).collect());
                }
                if let Ok(set) = &got.0 {
                    let v5 = &set["value"];
                    let on = |key: &str| v5["tell"][key].as_bool().unwrap_or(true);
                    (shell.tell.needs, shell.tell.done, shell.tell.while_playing) = (on("needs"), on("done"), !on("hold"));
                    // What a new chat starts with, until the person picks otherwise for one: only
                    // when it changed, so another of `v5`'s settings stored keeps their pick.
                    if shell.new_settings.as_ref() != Some(&v5["new"]) {
                        shell.new_settings = Some(v5["new"].clone());
                        (shell.model, shell.effort) = (v5["new"]["model"].as_str().map(str::to_string), crate::settings::picked(EFFORTS, &v5["new"]["effort"]));
                    }
                    shell.place = crate::settings::place_of(v5);
                    crate::panel::read(v5, cx);
                    let groups = crate::groups::read(v5);
                    if groups != shell.groups {
                        shell.groups = groups;
                        cx.notify();
                    }
                    let me = crate::settings::me_of(v5);
                    if me != shell.me {
                        crate::settings::picture(me.1.clone(), cx);
                        shell.me = me;
                        cx.notify();
                    }
                    if crate::theme::look(crate::settings::accent_of(v5), crate::settings::text_of(v5), cx) {
                        cx.refresh_windows();
                    }
                }
                if let Some(said) = got.1.ok().and_then(|status| shell.tell.playing(status["gaming"]["active"] == true)) {
                    say(said, cx);
                }
            }).ok();
        }).detach();
    }

    /// Claude Code's models, as the engine last read them: what names a model and what is picked
    /// from is drawn again when they changed. An engine that has none yet keeps those known.
    fn offered(&mut self, list: Vec<crate::chat::Offered>, cx: &mut Context<Self>) {
        if list.is_empty() || !crate::chat::know_offered(list) {
            return;
        }
        if let Some(pane) = &self.pane {
            pane.update(cx, |_, cx| cx.notify());
        }
        if let Some(settings) = &self.settings {
            settings.update(cx, |_, cx| cx.notify());
        }
        cx.notify();
    }

    /// Claude Code listed other models (`provider.changed`): a model it added is offered at once.
    fn read_offered(&mut self, cx: &mut Context<Self>) {
        let Some(link) = self.link.clone() else { return };
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call("provider.list", json!({})) }).await;
            if let Ok(providers) = got {
                this.update(cx, |shell, cx| shell.offered(crate::chat::offered_in(&providers), cx)).ok();
            }
        }).detach();
    }

    /// Reads the projects and the chats again, once however many asked. One that asks after
    /// the read began, and may have changed what it already read, has them read again after it.
    fn refresh(&mut self, cx: &mut Context<Self>) {
        let Some(link) = self.link.clone() else { return };
        if self.refreshing.is_some() {
            self.again = true;
            return;
        }
        // The first change is read at once; what comes on its heels waits a moment, so that a
        // run of them is read once more.
        let soon = self.refreshed.replace(std::time::Instant::now()).is_some_and(|last| last.elapsed() < Duration::from_millis(500));
        self.refreshing = Some(cx.spawn(async move |this, cx| {
            if soon {
                cx.background_executor().timer(Duration::from_millis(150)).await;
            }
            // What asked until now is in what is read now.
            if this.update(cx, |shell, _| shell.again = false).is_err() {
                return;
            }
            let got = cx.background_executor().spawn(async move {
                let projects = link.call("project.list", json!({"home": true}));
                let gone: HashSet<String> = projects.iter().flat_map(|got| got["projects"].as_array().into_iter().flatten())
                    .filter_map(|p| p["path"].as_str()).filter(|path| missing(path)).map(str::to_string).collect();
                (projects, link.call("chat.list", json!({})), link.call("ask.list", json!({"open_only": true, "limit": 200})), gone)
            }).await;
            let (got, asked, gone) = ((got.0, got.1), got.2, got.3);
            this.update(cx, |shell, cx| {
                shell.refreshing = None;
                shell.old = matches!(&got.1, Err(refused) if refused.code == "bus.unknown_op");
                if let Ok(asked) = asked {
                    shell.questions = relay_chat::asked::Waiting::read(&asked);
                }
                if let (Ok(projects), Ok(chats)) = got {
                    shell.projects = projects["projects"].as_array().into_iter().flatten()
                        .filter_map(|p| Some(Project { id: p["id"].as_i64()?, name: p["name"].as_str()?.to_string(), path: p["path"].as_str().unwrap_or_default().to_string(), gone: p["path"].as_str().is_some_and(|path| gone.contains(path)) })).collect();
                    let own = projects["home"].as_i64();
                    shell.nowhere = shell.projects.iter().position(|project| Some(project.id) == own).map(|at| shell.projects.remove(at));
                    // An open Notes window lists the projects as they are now.
                    crate::notes::Own::projects(shell.projects.iter().map(|project| (project.id, project.name.clone(), project.path.clone())).collect(), cx);
                    let before: HashSet<i64> = shell.chats.iter().map(|chat| chat.session_id).collect();
                    let listed = chats["chats"].as_array().map_or(&[][..], Vec::as_slice);
                    shell.chats = listed.iter().filter_map(|c| serde_json::from_value(c.clone()).ok()).collect();
                    // A row this window cannot read (an engine of another build) is no closed chat.
                    let whole = shell.chats.len() == listed.len();
                    let new: Vec<i64> = shell.chats.iter().map(|chat| chat.session_id).filter(|id| !before.contains(id)).collect();
                    new.into_iter().for_each(|id| shell.arrive(id));
                    shell.listed = true;
                    // A closed chat leaves its group, and a group left with one goes; not on a list
                    // that left rows out, which would empty every group of the person's for good.
                    let open: HashSet<String> = shell.chats.iter().map(|chat| chat.session.clone()).collect();
                    if whole && crate::groups::prune(&mut shell.groups, &|session| open.contains(session)) {
                        shell.save_groups(cx);
                    }
                    shell.drafts.retain(|session, _| open.contains(session));
                    // A chat that is gone is not a page any more, here or in where Back leads.
                    let gone = |page: &Page, chats: &[ChatView]| matches!(page, Page::Chat(session) if !chats.iter().any(|chat| &chat.session == session));
                    if gone(&shell.page, &shell.chats) {
                        // Its pane is left at the next frame, where the window is (`render`).
                        shell.page = Page::Home;
                        // Its panel goes with it: a tab beside the new-chat page read on for good.
                        shell.beside(cx);
                    }
                    for pages in [&mut shell.back, &mut shell.forward] {
                        pages.retain(|page| !gone(page, &shell.chats));
                        pages.dedup();
                    }
                    if shell.back.last() == Some(&shell.page) {
                        shell.back.pop();
                    }
                }
                if std::mem::take(&mut shell.again) {
                    shell.refresh(cx);
                }
                cx.notify();
            }).ok();
        }));
    }

    /// How many answers a chat waits for: a yes to what it may do, and its agent's questions.
    fn waits(&self, chat: &ChatView) -> u32 {
        chat.asks + self.questions.of(&chat.session)
    }

    /// A chat's phase, as every list of chats marks it.
    fn phase(&self, chat: &ChatView) -> relay_chat::Phase {
        relay_chat::Phase::of(&chat.state, self.waits(chat), self.done.contains(&chat.session_id), chat.cut)
    }

    /// Whether a chat has something to say in the side list, so it is never among the older ones:
    /// it waits, works, ended unseen or was cut off, or it is the one in view.
    fn matters(&self, chat: &ChatView) -> bool {
        use relay_chat::Phase;
        matches!(self.phase(chat), Phase::Waiting | Phase::Working | Phase::Done | Phase::Cut) || self.page == Page::Chat(chat.session.clone())
    }

    /// A chat came into the side list: its row appears, unless the list is being read the first time.
    fn arrive(&mut self, id: i64) {
        if self.listed {
            self.arrived.retain(|_, at| at.elapsed() < Duration::from_secs(1));
            self.arrived.insert(id, std::time::Instant::now());
        }
    }

    /// What names the page in view, for its arrival (`theme::shows`): another page plays it, the
    /// same one drawn again does not.
    fn page_key(&self) -> String {
        match &self.page {
            Page::Home => "home".into(),
            Page::Chat(session) => format!("chat {session}"),
            Page::Library => "library".into(),
            Page::Settings => "settings".into(),
            Page::Project(id) => format!("project {id}"),
        }
    }

    fn show(&mut self, page: Page, window: &mut Window, cx: &mut Context<Self>) {
        if page == self.page {
            return;
        }
        self.back.push(std::mem::replace(&mut self.page, page));
        self.forward.clear();
        self.shown(window, cx);
    }

    /// Notes is a window of its own: brought forward when it is open, opened when not.
    fn open_notes(&mut self, cx: &mut Context<Self>) {
        let Some(link) = self.link.clone() else { return };
        let projects = self.projects.iter().map(|project| (project.id, project.name.clone(), project.path.clone())).collect();
        crate::notes::Own::show(link, projects, cx);
    }

    /// Notes asked for a chat: one it just made is listed, and it is shown.
    fn noted(&mut self, opened: &crate::notes::Opened, window: &mut Window, cx: &mut Context<Self>) {
        if let Some(view) = opened.chat.clone().and_then(|chat| serde_json::from_value::<ChatView>(chat).ok())
            && !self.chats.iter().any(|chat| chat.session_id == view.session_id)
        {
            self.arrive(view.session_id);
            self.chats.push(view);
        }
        self.show(Page::Chat(opened.session.clone()), window, cx);
    }

    /// The chat in view, in a window in front, is seen: its "done" mark goes. True when there was
    /// one, which the side list then draws again.
    fn saw(&mut self) -> bool {
        let Page::Chat(session) = &self.page else { return false };
        match self.chats.iter().find(|chat| &chat.session == session).filter(|_| self.tell.is_front()) {
            Some(chat) => self.done.remove(&chat.session_id),
            None => false,
        }
    }

    /// The page changed: its chat is opened, or the new chat's field takes the keys.
    fn shown(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        self.saw();
        // An Enter on the new chat's field that waited for a picture to be read starts nothing
        // once the page changed.
        (self.menu, self.closing, self.said, self.made, self.waiting) = (None, false, None, None, false);
        self.error = None;
        // A chat started from a group's `+` joins it only from the page it was started on.
        if self.page != Page::Home {
            self.joining = None;
        }
        self.leave(window, cx);
        self.pane = match (&self.page, &self.link) {
            (Page::Chat(session), Some(link)) => self.chats.iter().find(|chat| &chat.session == session).cloned().map(|view| {
                let link = link.clone();
                let local = self.locals.iter().find(|(id, ..)| view.model.as_deref() == Some(id)).map(|(_, name, _)| name.clone());
                let draft = self.drafts.remove(session);
                let pane = cx.new(|cx| Pane::new(link, view, local, draft, window, cx));
                pane.update(cx, |pane, cx| pane.focus(window, cx));
                // What the agent pointed at, pressed: it opens as its own `chat.show` would.
                cx.subscribe(&pane, |shell: &mut Shell, _, pressed: &crate::cards::Pressed, cx| {
                    match pressed.0.clone() {
                        Place::Design { id, layer } => shell.showing_design = Some((id, layer)),
                        Place::Change(path) => shell.showing = Some((true, path.unwrap_or_default())),
                        Place::File(path) => shell.showing = Some((false, path)),
                        _ => return,
                    }
                    cx.notify();
                }).detach();
                pane
            }),
            _ => None,
        };
        self.library = match (&self.page, &self.link, self.library.take()) {
            (Page::Library, _, Some(kept)) => Some(kept),
            (Page::Library, Some(link), None) => {
                let (link, projects) = (link.clone(), self.projects.iter().map(|project| (project.id, project.name.clone())).collect());
                let mut chats: Vec<&ChatView> = self.chats.iter().collect();
                chats.sort_by(|a, b| b.updated_at.cmp(&a.updated_at));
                let chats = chats.into_iter().map(|chat| (chat.project_id, chat.session.clone())).collect();
                let library = cx.new(|cx| crate::library::Library::new(link, projects, chats, window, cx));
                // A design's tile: its chat, with the panel on that design.
                let asked = cx.subscribe_in(&library, window, |shell: &mut Shell, _, opened: &crate::library::Opened, window, cx| {
                    let key = crate::panel::placed(shell.tab, Tab::Design, cx);
                    (shell.beside, shell.tab) = (Some(key), key);
                    shell.show(Page::Chat(opened.session.clone()), window, cx);
                    if let Some(panel) = &shell.panel {
                        panel.update(cx, |panel, cx| panel.design(opened.design, None, cx));
                    }
                });
                Some((library, asked))
            }
            (.., gone) => {
                if let Some((library, _)) = gone {
                    library.update(cx, |library, _| library.leave(window));
                }
                None
            }
        };
        self.settings = match (&self.page, &self.link) {
            (Page::Settings, Some(link)) => {
                let link = link.clone();
                Some(self.settings.take().unwrap_or_else(|| cx.new(|cx| crate::settings::Settings::new(link, window, cx))))
            }
            _ => {
                if let Some(left) = self.settings.take() {
                    left.update(cx, |settings, cx| settings.flush(window, cx));
                }
                None
            }
        };
        self.project_page = match (&self.page, &self.link, self.project_page.take()) {
            (Page::Project(id), _, Some(kept)) if kept.read(cx).id == *id => Some(kept),
            (Page::Project(id), Some(link), _) => {
                let (link, id) = (link.clone(), *id);
                Some(cx.new(|cx| crate::project::ProjectPage::new(link, id, window, cx)))
            }
            _ => None,
        };
        if self.pane.is_none() && self.settings.is_none() && self.library.is_none() && self.project_page.is_none() {
            self.page = Page::Home;
            self.field.update(cx, |field, cx| field.focus(window, cx));
        }
        self.beside(cx);
        cx.notify();
    }

    /// The chat in view is left (`Pane::leave`): what it drew is given back, and its events are
    /// no longer read for it, nor the window woken by them (a chat shown next asks for its own).
    fn leave(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        if let Some(pane) = self.pane.take() {
            let session = pane.read(cx).view.session.clone();
            // One closed takes no more words (`refresh`).
            if let Some(draft) = pane.update(cx, |pane, cx| pane.leave(window, cx)) && self.chats.iter().any(|chat| chat.session == session) {
                self.drafts.insert(session, draft);
            }
        }
    }

    /// Makes the panel for the chat in view when it is open, and drops it otherwise.
    fn beside(&mut self, cx: &mut Context<Self>) {
        if let Some(panel) = &self.panel {
            self.tab = panel.read(cx).chosen();
            self.beside = self.beside.map(|_| self.tab);
        }
        self.panel = match (&self.page, &self.link, self.beside) {
            (Page::Chat(session), Some(link), Some(tab)) => self.chats.iter().find(|chat| &chat.session == session).cloned().map(|chat| {
                let link = link.clone();
                let folder = self.nowhere.as_ref().is_none_or(|nowhere| nowhere.id != chat.project_id);
                let project = self.projects.iter().chain(&self.nowhere).find(|project| project.id == chat.project_id).map(|project| project.name.clone()).unwrap_or_default();
                cx.new(|cx| Panel::new(link, chat, project, folder, tab, cx))
            }),
            _ => None,
        };
    }

    fn step(&mut self, forward: bool, window: &mut Window, cx: &mut Context<Self>) {
        let (from, to) = if forward { (&mut self.forward, &mut self.back) } else { (&mut self.back, &mut self.forward) };
        if let Some(page) = from.pop() {
            to.push(std::mem::replace(&mut self.page, page));
            self.shown(window, cx);
        }
    }

    /// The model of this PC a new chat was given, while its file is still here: one gone since
    /// leaves the chat to `model`, as the page then says.
    fn picked_local(&self) -> Option<&(String, String, bool)> {
        self.local.as_ref().and_then(|local| self.locals.iter().find(|(id, _, present)| id == local && *present))
    }

    /// Where a new chat is to work: the project picked, the first one when none was, and
    /// [`NOWHERE`] when the person has no project or chose none.
    fn picked(&self) -> i64 {
        self.project.filter(|id| *id == NOWHERE || self.projects.iter().any(|project| project.id == *id)).or(self.projects.first().map(|project| project.id)).unwrap_or(NOWHERE)
    }

    /// Reads which repositories of the person's workspaces Relay holds no project for: a walk
    /// of those folders, asked when the folder list opens and never otherwise; and which of its
    /// folders are gone from the disk.
    fn discover(&mut self, cx: &mut Context<Self>) {
        let Some(link) = self.link.clone() else { return };
        let held: Vec<String> = self.projects.iter().map(|project| project.path.clone()).collect();
        cx.spawn(async move |this, cx| {
            let (found, gone) = cx.background_executor().spawn(async move {
                // Which folders went from the disk since the lists were read, for "Not found".
                let gone: HashSet<String> = held.iter().filter(|path| missing(path)).cloned().collect();
                let found = (|| {
                    let workspaces = link.call("workspace.list", json!({})).ok()?;
                    let mut found = Vec::new();
                    for workspace in workspaces["workspaces"].as_array()? {
                        let Some(id) = workspace["id"].as_i64() else { continue };
                        let Ok(inside) = link.call("workspace.discover", json!({"path": workspace["path"]})) else { continue };
                        found.extend(inside["repositories"].as_array().into_iter().flatten()
                            .filter_map(|repo| Some((id, repo["path"].as_str()?.to_string(), repo["name"].as_str()?.to_string())))
                            .filter(|(_, path, _)| !held.contains(path)));
                    }
                    found.sort_by_key(|repo| repo.2.to_lowercase());
                    Some(found)
                })();
                (found, gone)
            }).await;
            this.update(cx, |shell, cx| {
                shell.unlisted = found.unwrap_or_default();
                for project in &mut shell.projects {
                    project.gone = gone.contains(&project.path);
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// "Open a folder": the person picks one, which becomes a project (in the workspace that
    /// holds it, or a workspace of its own) and the folder the new chat starts in.
    fn open_folder(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        self.menu = None;
        let asked = cx.prompt_for_paths(gpui::PathPromptOptions { files: false, directories: true, multiple: false, prompt: Some("Open".into()) });
        cx.spawn_in(window, async move |this, cx| {
            let Ok(Ok(Some(paths))) = asked.await else { return };
            let Some(path) = paths.first().and_then(|path| path.to_str()).map(str::to_string) else { return };
            let link = this.update(cx, |shell, _| shell.link.clone()).ok().flatten();
            let Some(link) = link else { return };
            let found = path.clone();
            let workspace = cx.background_executor().spawn(async move {
                let listed = link.call("workspace.list", json!({}))?;
                let holds = listed["workspaces"].as_array().into_iter().flatten()
                    .find(|ws| ws["path"].as_str().is_some_and(|at| std::path::Path::new(&found).starts_with(at)))
                    .and_then(|ws| ws["id"].as_i64());
                match holds {
                    Some(id) => Ok(id),
                    // None does: the folder is a workspace of its own, so that Relay walks no more
                    // than it was shown (its parent may be the whole home folder).
                    None => Ok(link.call("workspace.create", json!({"path": found}))?["id"].as_i64().unwrap_or_default()),
                }
            }).await;
            this.update(cx, |shell, cx| match workspace {
                Ok(workspace) => shell.add(workspace, path, cx),
                Err(refused) => {
                    let refused: Refused = refused;
                    shell.error = Some(refused.words());
                    cx.notify();
                }
            }).ok();
        }).detach();
    }

    /// Makes a repository of a workspace a project, and the folder the new chat starts in.
    fn add(&mut self, workspace: i64, path: String, cx: &mut Context<Self>) {
        let Some(link) = self.link.clone() else { return };
        (self.menu, self.error) = (None, None);
        let asked = path.clone();
        cx.spawn(async move |this, cx| {
            let added = cx.background_executor().spawn(async move { link.call("project.add", json!({"workspace_id": workspace, "path": path})) }).await;
            this.update(cx, |shell, cx| {
                match added {
                    Ok(project) => {
                        if let (Some(id), Some(name)) = (project["id"].as_i64(), project["name"].as_str()) {
                            let path = project["path"].as_str().unwrap_or_default().to_string();
                            shell.unlisted.retain(|(_, other, _)| *other != path);
                            if !shell.projects.iter().any(|held| held.id == id) {
                                shell.projects.push(Project { id, name: name.to_string(), path, gone: false });
                            }
                            shell.project = Some(id);
                        }
                    }
                    // A folder that is a project already is picked.
                    Err(refused) if refused.code == "project.exists" => {
                        shell.project = shell.projects.iter().find(|held| held.path == asked).map(|held| held.id).or(shell.project);
                    }
                    Err(refused) => shell.error = Some(refused.words()),
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Has the picked folder's remote read as a new chat's first words are typed: its checkout
    /// starts from the newest commits there, and the network is most of what it would wait for.
    fn head_start(&mut self, cx: &mut Context<Self>) {
        const AGAIN: Duration = Duration::from_secs(25);
        let (Some(link), project) = (self.link.clone(), self.picked()) else { return };
        if self.place != "new" || project == NOWHERE || self.field.read(cx).value().trim().is_empty() {
            return;
        }
        if self.fetched.is_some_and(|(of, at)| of == project && at.elapsed() < AGAIN) {
            return;
        }
        self.fetched = Some((project, Instant::now()));
        // Refused (no remote, no network), the chat says so when it is started, as it would have.
        cx.background_executor().spawn(async move { link.call("git.fetch", json!({"project_id": project})).ok() }).detach();
    }

    /// Starts a chat with the field's words: a session in the folder picked, then its first message.
    /// Neither waits for its checkout (`later`): the engine makes it after, and the agent starts
    /// on the words once it is there.
    fn start(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let text = self.field.read(cx).value().trim().to_string();
        let (Some(link), project) = (self.link.clone(), self.picked()) else { return };
        // A picture pasted just before Enter is still being read: it goes with the words, once read.
        self.waiting = self.held.read(cx).taking();
        if self.waiting {
            return;
        }
        if (text.is_empty() && self.held.read(cx).is_empty()) || self.starting {
            return;
        }
        let pictures = self.held.update(cx, |held, cx| held.send(window, cx));
        self.starting = true;
        self.error = None;
        // A model on this PC takes no effort level: it has one way to think.
        let local = self.picked_local().map(|(id, ..)| id.clone());
        let (model, effort, place) = match local {
            Some(id) => (Some(id), None, self.place),
            None => (crate::chat::chosen(self.model.as_deref()), EFFORTS[self.effort].1, self.place),
        };
        let with: Made = (project, model.clone(), effort, place);
        // The chat made last time, when its first message was refused and it is still listed.
        let again = self.made.take().filter(|(made, session)| *made == with && self.chats.iter().any(|chat| &chat.session == session)).map(|(_, session)| session);
        cx.spawn_in(window, async move |this, cx| {
            let words = text.clone();
            let (got, pictures, session): (Result<Value, Refused>, _, Option<String>) = cx.background_executor().spawn(async move {
                let sent: Vec<_> = pictures.iter().map(|one| one.path.clone()).collect();
                let mut session = again;
                let got = (|| {
                    let name = match session.clone() {
                        Some(name) => name,
                        None => begin(&link, project, model, effort, place)?,
                    };
                    session = Some(name.clone());
                    link.call("chat.write", json!({"session": name, "text": words, "pictures": sent}))
                })();
                // The engine has its own copy of each: a paste's file of the window's goes.
                if got.is_ok() {
                    pictures.iter().for_each(crate::attach::One::done);
                }
                (got, pictures, session)
            }).await;
            this.update_in(cx, |shell, window, cx| {
                shell.starting = false;
                // A chat made whose first message was refused takes the words when they are sent again.
                shell.made = session.filter(|_| got.is_err()).map(|session| (with, session));
                match got {
                    Ok(mut written) => {
                        shell.field.update(cx, |field, cx| field.set_value("", window, cx));
                        if let Ok(view) = serde_json::from_value::<ChatView>(written["chat"].take()) {
                            let session = view.session.clone();
                            if !shell.chats.iter().any(|chat| chat.session_id == view.session_id) {
                                shell.arrive(view.session_id);
                                shell.chats.push(view);
                            }
                            // Started from a group's tabs: it is one of them.
                            if let Some(group) = shell.joining.take() {
                                crate::groups::add(&mut shell.groups, group, &session);
                                shell.save_groups(cx);
                            }
                            shell.show(Page::Chat(session), window, cx);
                        }
                        // Its folder may be new to this window.
                        if shell.nowhere.is_none() {
                            shell.refresh(cx);
                        }
                    }
                    Err(refused) => {
                        shell.held.update(cx, |held, cx| held.back(pictures, cx));
                        shell.error = Some(refused.words());
                    }
                }
                cx.notify();
            }).ok();
        }).detach();
        cx.notify();
    }

    fn title(&self) -> String {
        match &self.page {
            Page::Home => "New chat".into(),
            Page::Library => "Library".into(),
            // Settings says its own name, large.
            Page::Settings => String::new(),
            Page::Project(id) => self.projects.iter().find(|project| project.id == *id).map_or_else(|| "Project".into(), |project| project.name.clone()),
            Page::Chat(session) => self.chats.iter().find(|chat| &chat.session == session).map_or(session.clone(), |chat| chat.title.clone()),
        }
    }

    /// The room the page and the panel share.
    fn room(&self, window: &Window) -> f32 {
        f32::from(window.viewport_size().width) - if self.sidebar { SIDEBAR } else { 0. }
    }

    /// Whether the panel has room beside the chat, or takes its place.
    fn both(&self, window: &Window) -> bool {
        self.room(window) >= 2. * NARROWEST
    }

    /// The side list opened and shut, and the way back and forward.
    fn ways(&self, cx: &mut Context<Self>) -> [Stateful<Div>; 3] {
        [
            tool("side", "panel-left", true).on_click(cx.listener(|shell, _, _, cx| {
                shell.sidebar = !shell.sidebar;
                cx.notify();
            })),
            tool("back", "chevron-left", !self.back.is_empty()).on_click(cx.listener(|shell, _, window, cx| shell.step(false, window, cx))),
            tool("forward", "chevron-right", !self.forward.is_empty()).on_click(cx.listener(|shell, _, window, cx| shell.step(true, window, cx))),
        ]
    }

    /// The head of the page: its name, the key for the panel beside a chat, and the window's own
    /// keys when the panel is not at its corner. The side list's keys come here when it is shut.
    fn bar(&mut self, window: &mut Window, cx: &mut Context<Self>) -> Div {
        let corner = self.panel.is_none() || !self.both(window);
        let chat = matches!(self.page, Page::Chat(_));
        moves(div()).w_full().h(px(BAR)).flex_none().flex().items_center().pr(px(8.)).gap(px(2.))
            .when(chat, |bar| bar.border_b_1().border_color(edge()))
            .when(!self.sidebar, |bar| bar.pl(px(8.)).children(self.ways(cx)))
            .child(div().w(px(if self.sidebar { 24. } else { 14. })).flex_none())
            .child(self.heading(cx))
            .children(chat.then(|| tool("beside", "columns-2", true).when(self.beside.is_some(), |key| key.bg(rgb(SELECTED)))
                .on_click(cx.listener(|shell, _, _, cx| {
                    shell.beside = match shell.beside.take() {
                        Some(_) => None,
                        None => Some(shell.tab),
                    };
                    shell.beside(cx);
                    cx.notify();
                }))))
            .when(corner, |bar| bar.children(window_keys(window)))
    }

    /// The page's name over it. A chat's is a key that names it, with its session's name beside.
    fn heading(&mut self, cx: &mut Context<Self>) -> Div {
        let plain = |words: String| div().flex_1().min_w_0().truncate().text_size(px(14.)).text_color(rgb(INK2)).child(SharedString::from(words));
        let Page::Chat(session) = &self.page else { return plain(self.title()) };
        let Some(chat) = self.chats.iter().find(|chat| &chat.session == session) else { return plain(self.title()) };
        if let Some((_, field, ..)) = self.naming.as_ref().filter(|naming| &naming.0 == session && naming.3) {
            return div().flex_1().min_w_0().h(px(28.)).ml(px(-10.)).mr(px(8.)).max_w(px(560.)).flex().items_center().rounded(px(7.)).bg(rgb(SELECTED)).text_size(px(13.))
                .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())
                .capture_key_down(cx.listener(|shell, event: &gpui::KeyDownEvent, _, cx| {
                    if event.keystroke.key == "escape" {
                        shell.named(None, cx);
                        cx.stop_propagation();
                    }
                }))
                .child(Input::new(field).appearance(false).context_menu(crate::fields::menu(field)));
        }
        let session = chat.session.clone();
        // In a group: its name first, as the place the chat is in.
        let group = self.group_of(&session).map(|(group, chats)| div().flex_none().flex().items_center().gap(px(6.)).mr(px(2.)).text_size(px(13.)).text_color(rgb(INK3))
            .child(SharedString::from(group.label(chats.len()))).child(icon("chevron-right", 12, INK3)));
        let place = self.projects.iter().find(|project| project.id == chat.project_id).map(|project| div().flex_none().max_w(px(180.)).truncate().text_size(px(13.5)).text_color(rgb(INK2)).child(SharedString::from(project.name.clone())));
        // The name agents and branches know it by, under the pointer.
        let hint = if chat.title == chat.session { "Rename".to_string() } else { format!("Rename \u{b7} {}", chat.session) };
        div().flex_1().min_w_0().flex().items_center().children(group).child(div().id("heading").group("heading").min_w_0().h(px(28.)).ml(px(-10.)).px(px(8.)).flex().items_center().gap(px(8.)).rounded(px(7.)).cursor_pointer()
            .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).hover(|s| s.bg(rgb(HOVER)))
            .child(div().min_w_0().truncate().text_size(px(14.5)).font_weight(FontWeight::SEMIBOLD).child(SharedString::from(chat.title.clone())))
            .children(place)
            .child(div().flex_none().invisible().group_hover("heading", |s| s.visible()).child(icon("edit", 13, INK3)))
            .tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(hint.clone()).build(window, cx))
            .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())
            .on_click(cx.listener(move |shell, _, window, cx| shell.name(&session, true, window, cx))))
    }

    /// The chats a search finds, newest first: each word typed is in the title, the session's
    /// name or the folder's.
    fn found(&self, typed: &str) -> Vec<&ChatView> {
        let mut found: Vec<&ChatView> = self.chats.iter().filter(|chat| {
            let folder = self.projects.iter().find(|project| project.id == chat.project_id).map_or("", |project| project.name.as_str());
            finds(typed, &[&chat.title, &chat.session, folder])
        }).collect();
        found.sort_by(|a, b| b.updated_at.cmp(&a.updated_at));
        found
    }

    /// Ctrl K: the side list opens if it was shut, and its search takes the keys.
    fn search(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        self.sidebar = true;
        self.query.update(cx, |query, cx| {
            query.focus(window, cx);
            query.select_all(window, cx);
        });
        cx.notify();
    }

    /// Stores the groups (`v5.groups`), off the window's thread. A refusal is said at the side
    /// list's foot, and the stored ones read back.
    fn save_groups(&mut self, cx: &mut Context<Self>) {
        let Some(link) = self.link.clone() else { return };
        let groups = serde_json::to_value(&self.groups).unwrap_or_default();
        cx.notify();
        cx.spawn(async move |this, cx| {
            let done = cx.background_executor().spawn(async move { link.call("settings.set", json!({"path": "v5.groups", "value": groups})) }).await;
            if let Err(refused) = done {
                this.update(cx, |shell, cx| {
                    shell.said = Some((refused.words(), true));
                    shell.read_settings(cx);
                    cx.notify();
                }).ok();
            }
        }).detach();
    }

    /// A chat's group and its chats that are open, in the order they joined; none for a chat
    /// alone, or one whose group holds no other open chat.
    fn group_of(&self, session: &str) -> Option<(crate::groups::Group, Vec<ChatView>)> {
        let group = crate::groups::of(&self.groups, session)?;
        let chats: Vec<ChatView> = group.chats.iter().filter_map(|member| self.chats.iter().find(|chat| &chat.session == member).cloned()).collect();
        (chats.len() >= 2).then(|| (group.clone(), chats))
    }

    /// Puts the chat `moved` with `onto`, from a drag or the list of "Group with".
    fn group_with(&mut self, onto: &str, moved: &str, cx: &mut Context<Self>) {
        (self.menu, self.grouping) = (None, false);
        crate::groups::join(&mut self.groups, onto, moved, new_group_id());
        if let Some(group) = crate::groups::of(&self.groups, onto) {
            self.folded_groups.remove(&group.id);
        }
        self.save_groups(cx);
    }

    /// Takes a chat out of its group.
    fn ungroup_chat(&mut self, session: &str, cx: &mut Context<Self>) {
        self.menu = None;
        crate::groups::leave(&mut self.groups, session);
        self.save_groups(cx);
    }

    /// A group's row becomes a field with its name: Enter keeps what is typed (nothing gives it
    /// none), Escape or a press elsewhere leaves it as it was.
    fn name_group(&mut self, id: u64, window: &mut Window, cx: &mut Context<Self>) {
        self.menu = None;
        let Some(group) = self.groups.iter().find(|group| group.id == id) else { return };
        let name = group.name.clone().unwrap_or_default();
        let field = cx.new(|cx| InputState::new(window, cx).placeholder("Name the group"));
        field.update(cx, |field, cx| {
            field.set_value(name, window, cx);
            field.focus(window, cx);
            field.select_all(window, cx);
        });
        let heard = cx.subscribe_in(&field, window, |shell: &mut Shell, field, event: &InputEvent, _, cx| match event {
            InputEvent::PressEnter { .. } => {
                let typed = field.read(cx).value().to_string();
                if let Some((id, ..)) = shell.naming_group.take() {
                    crate::groups::rename(&mut shell.groups, id, &typed);
                    shell.save_groups(cx);
                }
            }
            InputEvent::Blur => {
                shell.naming_group = None;
                cx.notify();
            }
            _ => {}
        });
        self.naming_group = Some((id, field, heard));
        cx.notify();
    }

    /// A group in the side list: its row (fold, name, how many) and, unfolded, its chats.
    fn group_rows(&mut self, group: &crate::groups::Group, chats: &[ChatView], cx: &mut Context<Self>) -> Div {
        let id = group.id;
        let folded = self.folded_groups.contains(&id);
        let open = self.menu == Some(Menu::Group(id));
        let mut rows = div().w_full().flex_none().flex().flex_col().gap(px(1.));
        if let Some((_, field, _)) = self.naming_group.as_ref().filter(|naming| naming.0 == id) {
            rows = rows.child(div().w_full().h(px(36.)).flex().flex_none().items_center().rounded(px(8.)).bg(rgb(SELECTED)).text_size(px(13.))
                .capture_key_down(cx.listener(|shell, event: &gpui::KeyDownEvent, _, cx| {
                    if event.keystroke.key == "escape" {
                        shell.naming_group = None;
                        cx.notify();
                        cx.stop_propagation();
                    }
                }))
                .child(Input::new(field).appearance(false).context_menu(crate::fields::menu(field))));
        } else {
            let pick = move |shell: &mut Shell, cx: &mut Context<Shell>| {
                shell.menu = (shell.menu != Some(Menu::Group(id))).then_some(Menu::Group(id));
                cx.notify();
            };
            let more = crate::theme::drops(div().id(("group-more", id)).size(px(24.)).mr(px(-4.)).flex().flex_none().items_center().justify_center().rounded(px(6.)).cursor_pointer()
                .border_2().border_color(clear()).hover(|s| s.bg(rgb(CONTROL))).child(icon("more-horizontal", 14, INK2))
                .tooltip(|window, cx| gpui_component::tooltip::Tooltip::new("Name or ungroup").build(window, cx)),
                open, cx.listener(move |shell, _: &bool, _, cx| pick(shell, cx)));
            let more = if open { more.tab_index(0).focus_visible(ring_in) } else { more.invisible().group_hover("group", |s| s.visible()) };
            // The chat in view is in it: the group reads as where you are.
            let here = matches!(&self.page, Page::Chat(session) if chats.iter().any(|chat| &chat.session == session));
            let label = group.label(chats.len());
            // The row and its list in one block, as a chat's are: the list drops under the row.
            let mut head = div().w_full().flex_none().child(side_row(("group", id), false).group("group").when(!here, |row| row.text_color(rgb(0xCFCFCF)))
                .child(icon(if folded { "chevron-right" } else { "chevron-down" }, 14, INK3))
                .child(div().flex_1().min_w_0().truncate().child(SharedString::from(label)))
                .child(div().flex_none().relative().min_w(px(22.)).flex().items_center().justify_end()
                    .child(div().text_size(px(13.)).font_weight(FontWeight::NORMAL).text_color(rgb(INK2)).when(!open, |count| count.group_hover("group", |s| s.invisible())).when(open, |count| count.invisible())
                        .child(SharedString::from(chats.len().to_string())))
                    .child(div().absolute().right_0().child(more)))
                // A chat dropped on the group joins it.
                .drag_over::<Dragged>(|style, _, _, _| style.bg(rgb(PICKED)))
                .on_drop(cx.listener({
                    let onto = chats[0].session.clone();
                    move |shell, dragged: &Dragged, _, cx| shell.group_with(&onto, &dragged.0, cx)
                }))
                .on_mouse_down(MouseButton::Right, cx.listener(move |shell, _, _, cx| pick(shell, cx)))
                .on_click(cx.listener(move |shell, event: &gpui::ClickEvent, window, cx| {
                    if event.click_count() == 2 {
                        shell.folded_groups.remove(&id);
                        shell.name_group(id, window, cx);
                    } else if !shell.folded_groups.remove(&id) {
                        shell.folded_groups.insert(id);
                    }
                    cx.notify();
                })));
            if open {
                let card = div().occlude().mt(px(2.)).ml(px(8.)).min_w(px(168.)).p(px(4.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col()
                    .on_mouse_down_out(cx.listener(|shell, _, _, cx| {
                        shell.menu = None;
                        cx.notify();
                    }))
                    .child(row(("group-name", id), false).child(icon("edit", 14, INK3)).child(if group.name.is_some() { "Rename" } else { "Name it" })
                        .on_click(cx.listener(move |shell, _, window, cx| shell.name_group(id, window, cx))))
                    .child(row(("group-undo", id), false).child(icon("x", 14, INK3)).child("Ungroup").on_click(cx.listener(move |shell, _, _, cx| {
                        shell.menu = None;
                        crate::groups::ungroup(&mut shell.groups, id);
                        shell.save_groups(cx);
                    })));
                head = head.child(crate::theme::dropped(("group-menu", id), card));
            }
            rows = rows.child(head);
        }
        if !folded {
            for chat in chats {
                rows = rows.child(self.chat_row(chat, None, true, cx));
            }
        }
        rows
    }

    /// The tabs over a grouped chat: each of its group's chats, what it is doing, and `+` for a
    /// new one in the group, in the chat in view's folder.
    fn tabs(&mut self, session: &str, cx: &mut Context<Self>) -> Option<Stateful<Div>> {
        let (group, chats) = self.group_of(session)?;
        let mut strip = div().id("group-tabs").w_full().h(px(44.)).flex_none().px(px(12.)).flex().items_center().gap(px(2.)).overflow_x_scroll()
            .border_b_1().border_color(edge());
        for (at, chat) in chats.iter().enumerate() {
            let on = chat.session == session;
            let target = chat.session.clone();
            let mark = mark(self.phase(chat), chat.session_id);
            let hint = if at < 9 { format!("{} \u{b7} Ctrl {}", chat.title, at + 1) } else { chat.title.clone() };
            strip = strip.child(div().id(("group-tab", chat.session_id as u64)).h(px(30.)).max_w(px(220.)).px(px(10.)).flex().flex_none().items_center().gap(px(8.)).rounded(px(8.)).cursor_pointer()
                .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).text_size(px(13.))
                .text_color(rgb(if on { INK } else { INK2 })).when(on, |tab| tab.bg(rgb(SELECTED))).hover(move |s| s.bg(rgb(if on { SELECTED } else { HOVER })).text_color(rgb(INK)))
                .children(mark)
                .child(div().min_w_0().truncate().child(SharedString::from(chat.title.clone())))
                .tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(hint.clone()).build(window, cx))
                .on_click(cx.listener(move |shell, _, window, cx| shell.show(Page::Chat(target.clone()), window, cx))));
        }
        let (gid, project) = (group.id, chats.iter().find(|chat| chat.session == session).map(|chat| chat.project_id));
        let folder = project.filter(|id| self.nowhere.as_ref().is_none_or(|own| own.id != *id)).unwrap_or(NOWHERE);
        strip = strip.child(div().id("group-new").size(px(28.)).ml(px(4.)).flex().flex_none().items_center().justify_center().rounded(px(7.)).cursor_pointer()
            .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).hover(|s| s.bg(rgb(HOVER))).child(icon("plus", 16, INK2))
            .tooltip(|window, cx| gpui_component::tooltip::Tooltip::new("New chat in this group").build(window, cx))
            .on_click(cx.listener(move |shell, _, window, cx| {
                shell.show(Page::Home, window, cx);
                (shell.project, shell.joining) = (Some(folder), Some(gid));
                cx.notify();
            })));
        Some(strip)
    }

    /// Ctrl 1 to 9 goes to that tab of the chat in view's group, Ctrl Tab to the next and Ctrl
    /// Shift Tab to the one before. Whether it went.
    fn tab_key(&mut self, keys: &gpui::Keystroke, window: &mut Window, cx: &mut Context<Self>) -> bool {
        let Page::Chat(session) = &self.page else { return false };
        let Some((_, chats)) = self.group_of(session) else { return false };
        if !keys.modifiers.control || keys.modifiers.alt {
            return false;
        }
        let at = chats.iter().position(|chat| &chat.session == session).unwrap_or(0);
        let to = match keys.key.as_str() {
            "tab" if keys.modifiers.shift => (at + chats.len() - 1) % chats.len(),
            "tab" => (at + 1) % chats.len(),
            digit if !keys.modifiers.shift => match digit.parse::<usize>() {
                Ok(n @ 1..=9) if n <= chats.len() => n - 1,
                _ => return false,
            },
            _ => return false,
        };
        let session = chats[to].session.clone();
        self.show(Page::Chat(session), window, cx);
        true
    }

    fn side(&mut self, cx: &mut Context<Self>) -> Div {
        let home = self.page == Page::Home;
        let typed = self.query.read(cx).value().trim().to_string();
        let mut list = div().id("chats").flex_1().min_h_0().overflow_y_scrollbar().flex().flex_col().gap(px(1.));
        if !typed.is_empty() {
            // What was found, newest first, each with its folder: no heads, nothing folded.
            let found: Vec<ChatView> = self.found(&typed).into_iter().cloned().collect();
            if found.is_empty() {
                list = list.child(div().px(px(10.)).py(px(8.)).text_size(px(13.)).text_color(rgb(INK2)).child("No chat matches"));
            }
            for chat in &found {
                let folder = self.projects.iter().find(|project| project.id == chat.project_id).map(|project| project.name.clone());
                list = list.child(self.chat_row(chat, folder, false, cx));
            }
        }
        // Chats with no folder head the list as chats like any other; then each folder's.
        let groups: Vec<(i64, String, bool)> = if typed.is_empty() {
            self.nowhere.iter().map(|own| (own.id, "Chats".to_string(), true)).chain(self.projects.iter().map(|project| (project.id, project.name.clone(), false))).collect()
        } else {
            Vec::new()
        };
        for (id, name, own) in groups {
            // A folder whose chats are all in groups listed elsewhere has no head of its own.
            let mut chats: Vec<&ChatView> = self.chats.iter().filter(|chat| chat.project_id == id).collect();
            let shown = chats.iter().any(|chat| match self.group_of(&chat.session) {
                None => true,
                Some((_, members)) => members.iter().max_by(|a, b| a.updated_at.cmp(&b.updated_at)).map(|newest| newest.project_id) == Some(id),
            });
            if !shown {
                continue;
            }
            chats.sort_by(|a, b| b.updated_at.cmp(&a.updated_at));
            // A group lists where its newest chat would, with its chats under it; one whose newest
            // chat is in another folder lists there.
            let chats: Vec<ChatView> = chats.into_iter().cloned().collect();
            let count = chats.len();
            let mut rows: Vec<Listed> = Vec::new();
            let mut listed: HashSet<u64> = HashSet::new();
            for chat in chats {
                match self.group_of(&chat.session) {
                    None => rows.push(Listed::Chat(Box::new(chat))),
                    Some((group, mut members)) => {
                        let newest = members.iter().max_by(|a, b| a.updated_at.cmp(&b.updated_at)).map(|newest| newest.project_id);
                        if newest == Some(id) && listed.insert(group.id) {
                            members.sort_by(|a, b| b.updated_at.cmp(&a.updated_at));
                            rows.push(Listed::Group(group, members));
                        }
                    }
                }
            }
            let folded = self.folded.contains(&id);
            // The newest few, and any that has something to say, wherever it stands; the rest are
            // older, a press away.
            let keeps = kept(&rows.iter().map(|row| match row {
                Listed::Chat(chat) => self.matters(chat),
                Listed::Group(_, members) => members.iter().any(|chat| self.matters(chat)),
            }).collect::<Vec<_>>());
            let older = keeps.iter().filter(|keep| !**keep).count();
            let all = self.unfolded.contains(&id);
            let open = self.menu == Some(Menu::Of(id));
            let pick = move |shell: &mut Shell, cx: &mut Context<Shell>| {
                shell.menu = (shell.menu != Some(Menu::Of(id))).then_some(Menu::Of(id));
                cx.notify();
            };
            let more = {
                let more = div().id(("project-more", id as u64)).size(px(24.)).flex().flex_none().items_center().justify_center().rounded(px(6.)).cursor_pointer()
                    .border_2().border_color(clear()).hover(|s| s.bg(rgb(CONTROL))).child(icon("more-horizontal", 14, INK2))
                    .tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(if own { "New chat" } else { "New chat or settings" }).build(window, cx))
                    .on_click(cx.listener(move |shell, _, _, cx| {
                        cx.stop_propagation();
                        pick(shell, cx);
                    }));
                if open || self.page == Page::Project(id) { more.tab_index(0).focus_visible(ring_in) } else { more.invisible().group_hover("project", |s| s.visible()) }
            };
            let fold = move |shell: &mut Shell, cx: &mut Context<Shell>| {
                if !shell.folded.remove(&id) {
                    shell.folded.insert(id);
                }
                cx.notify();
            };
            // What the list leaves out is said at the head's right, and shown from there.
            let hides = if folded {
                Some((format!("{count} {}", if count == 1 { "chat" } else { "chats" }), "chevron-right"))
            } else if older > 0 {
                Some(if all { ("Fewer".to_string(), "chevron-up") } else { (format!("{older} older"), "chevron-down") })
            } else {
                None
            };
            let hides = hides.map(|(words, glyph)| div().id(("older", id as u64)).h(px(26.)).pl(px(6.)).pr(px(4.)).mr(px(-4.)).flex().flex_none().items_center().gap(px(3.)).rounded(px(6.)).cursor_pointer()
                .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).hover(|s| s.bg(rgb(HOVER)).text_color(rgb(INK)))
                .child(SharedString::from(words)).child(icon(glyph, 13, INK2))
                .on_click(cx.listener(move |shell, _, _, cx| {
                    cx.stop_propagation();
                    if shell.folded.contains(&id) {
                        return fold(shell, cx);
                    }
                    if !shell.unfolded.remove(&id) {
                        shell.unfolded.insert(id);
                    }
                    cx.notify();
                })));
            let menu = open.then(|| self.project_menu(id, own, cx));
            list = list.child(div().w_full().flex_none().mt(px(6.)).child(div().id(("project", id as u64)).group("project").h(px(32.)).px(px(8.)).flex().flex_none().items_center().gap(px(4.)).cursor_pointer().rounded(px(6.)).border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
                .text_size(px(13.)).font_weight(FontWeight::MEDIUM).text_color(rgb(if self.page == Page::Project(id) { INK } else { INK2 })).hover(|s| s.text_color(rgb(INK)))
                .child(div().min_w_0().truncate().child(SharedString::from(name)))
                .child(div().flex_1())
                .child(more)
                .children(hides)
                .on_mouse_down(MouseButton::Right, cx.listener(move |shell, _, _, cx| pick(shell, cx)))
                .on_click(cx.listener(move |shell, _, _, cx| fold(shell, cx)))).children(menu));
            if folded {
                continue;
            }
            for (row, keep) in rows.into_iter().zip(keeps) {
                if !keep && !all {
                    continue;
                }
                list = match row {
                    Listed::Chat(chat) => list.child(self.chat_row(&chat, None, false, cx)),
                    Listed::Group(group, members) => list.child(self.group_rows(&group, &members, cx)),
                };
            }
        }
        let settings = self.page == Page::Settings;
        let (name, picture) = self.me.clone();
        if self.meters.is_none() && let Some(link) = &self.link {
            let link = link.clone();
            let front = self.tell.is_front();
            self.meters = Some(cx.new(|cx| {
                let mut meters = crate::meters::Meters::new(link, cx);
                meters.front(front, cx);
                meters
            }));
        }
        let search = div().w_full().h(px(36.)).mb(px(2.)).pl(px(9.)).flex().flex_none().items_center().gap(px(2.)).rounded(px(8.)).bg(rgb(CARD)).text_size(px(14.))
            .child(icon("search", 16, INK2))
            .capture_key_down(cx.listener(|shell, event: &gpui::KeyDownEvent, window, cx| {
                if event.keystroke.key == "escape" {
                    shell.query.update(cx, |query, cx| query.set_value("", window, cx));
                    match &shell.pane {
                        Some(pane) => pane.update(cx, |pane, cx| pane.focus(window, cx)),
                        None => shell.field.update(cx, |field, cx| field.focus(window, cx)),
                    }
                    cx.stop_propagation();
                }
            }))
            .child(Input::new(&self.query).appearance(false).context_menu(crate::fields::menu(&self.query)))
            .child(div().pr(px(9.)).flex_none().text_size(px(12.5)).text_color(rgb(INK2)).child("Ctrl K"));
        let nav = |id: &'static str, glyph: &'static str, label: &'static str, on: bool| side_row(id, on).gap(px(12.)).child(icon(glyph, 18, INK)).child(label);
        div().w(px(SIDEBAR)).h_full().flex_none().flex().flex_col().px(px(8.)).pb(px(6.))
            .child(moves(div()).w_full().h(px(BAR)).flex_none().flex().items_center().gap(px(2.)).children(self.ways(cx)))
            .child(nav("new", "plus", "New chat", home).on_click(cx.listener(|shell, _, window, cx| shell.show(Page::Home, window, cx))))
            .child(nav("library", "layers", "Library", self.page == Page::Library).on_click(cx.listener(|shell, _, window, cx| shell.show(Page::Library, window, cx))))
            .child(nav("notes", "note", "Notes", false).on_click(cx.listener(|shell, _, _, cx| shell.open_notes(cx))))
            .child(div().h(px(6.)).flex_none())
            .child(search)
            .child(list)
            .children(self.said.clone().map(|(words, refused)| div().w_full().flex_none().px(px(10.)).py(px(6.)).text_size(px(12.)).text_color(rgb(if refused { HELD } else { INK3 })).child(SharedString::from(words))))
            .child(div().h(px(1.)).mx(px(-8.)).mt(px(6.)).mb(px(4.)).flex_none().bg(edge()))
            .children(self.meters.clone().filter(|_| self.down.is_none()))
            .children(self.down.is_some().then(|| div().w_full().flex_none().px(px(10.)).py(px(6.)).flex().items_center().gap(px(8.)).text_size(px(12.)).text_color(rgb(HELD))
                .child(div().size(px(6.)).flex_none().rounded_full().bg(rgb(HELD))).child("No engine")))
            // The person, by name and picture: a press opens Settings, and closes it again.
            .child(side_row("me", settings).h(px(40.))
                .child(crate::settings::avatar(&name, picture.as_deref(), 26.))
                .child(div().flex_1().min_w_0().truncate().child(SharedString::from(if name.is_empty() { "You".to_string() } else { name })))
                .child(icon("settings", 18, INK2))
                .tooltip(|window, cx| gpui_component::tooltip::Tooltip::new("Settings").build(window, cx))
                .on_click(cx.listener(|shell, _, window, cx| {
                    if shell.page == Page::Settings {
                        if shell.back.is_empty() { shell.show(Page::Home, window, cx) } else { shell.step(false, window, cx) }
                    } else {
                        shell.show(Page::Settings, window, cx);
                    }
                })))
    }

    /// A chat's row in the side list; with its folder named when the list is a search's, and set
    /// in under its group's when it is in one. Dragged onto another chat's row, the two are grouped.
    fn chat_row(&mut self, chat: &ChatView, folder: Option<String>, grouped: bool, cx: &mut Context<Self>) -> AnyElement {
        // Being named, its row is the field.
        if let Some((_, field, ..)) = self.naming.as_ref().filter(|naming| naming.0 == chat.session && !naming.3) {
            return div().w_full().h(px(36.)).flex().flex_none().items_center().rounded(px(8.)).bg(rgb(SELECTED)).text_size(px(14.))
                .capture_key_down(cx.listener(|shell, event: &gpui::KeyDownEvent, _, cx| {
                    if event.keystroke.key == "escape" {
                        shell.named(None, cx);
                        cx.stop_propagation();
                    }
                }))
                .child(Input::new(field).appearance(false).context_menu(crate::fields::menu(field))).into_any_element();
        }
        let on = self.page == Page::Chat(chat.session.clone());
        let (id, session) = (chat.session_id, chat.session.clone());
        let open = self.menu == Some(Menu::Chat(id));
        let phase = self.phase(chat);
        // As the list stood when the row was drawn: a press closes an open one first.
        let pick = move |shell: &mut Shell, cx: &mut Context<Shell>| {
            (shell.menu, shell.closing, shell.grouping) = ((!open).then_some(Menu::Chat(id)), false, false);
            cx.notify();
        };
        // What can be done to it, under the pointer, in the place of what its row says; for the
        // chat in view the keyboard finds it too.
        let more = crate::theme::drops(div().id(("more", id as u64)).size(px(28.)).flex().flex_none().items_center().justify_center().rounded(px(6.)).cursor_pointer()
            .border_2().border_color(clear()).hover(|s| s.bg(rgb(CONTROL))).child(icon("more-horizontal", 14, INK2))
            .tooltip(|window, cx| gpui_component::tooltip::Tooltip::new("Rename or close").build(window, cx)),
            open, cx.listener(move |shell, _: &bool, _, cx| pick(shell, cx)));
        // In a search, its folder; else what it waits for, does or came to, and when.
        let said = match folder {
            Some(folder) => Some((folder, INK2)),
            None => beside(phase, chat.asks, self.questions.of(&chat.session), chat.pr.as_ref(), relay_chat::millis(&chat.updated_at).map(|ms| crate::meters::when(ms / 1000))),
        };
        // What the words say needs no dot beside it.
        let mark = if matches!(phase, relay_chat::Phase::Waiting) && said.is_some() { None } else { mark(phase, id) };
        let hint = if chat.title == chat.session { String::new() } else { chat.session.clone() };
        let said = div().h_full().flex().flex_none().items_center().gap(px(6.))
            .children(mark)
            .children(pr_mark(chat.pr.as_ref(), id))
            .children(said.map(|(words, ink)| div().id(("said", id as u64)).max_w(px(130.)).truncate().text_size(px(13.)).font_weight(if ink == INK2 { FontWeight::NORMAL } else { FontWeight::MEDIUM }).text_color(rgb(ink)).child(SharedString::from(words))
                // The name agents and branches know it by.
                .when(!hint.is_empty(), |said| said.tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(hint.clone()).build(window, cx)))));
        let (said, more) = if open {
            (said.invisible(), div().absolute().top_0().right(px(2.)).h_full().flex().items_center().child(more).into_any_element())
        } else if on {
            // Drawn clear until then, so that Tab still finds it.
            let more = more.opacity(0.).group_hover("chat", |key| key.opacity(1.)).tab_index(0).focus_visible(|key| ring_in(key).opacity(1.).bg(rgb(SELECTED)));
            (said.group_hover("chat", |said| said.invisible()), div().absolute().top_0().right(px(2.)).h_full().flex().items_center().child(more).into_any_element())
        } else {
            (said.group_hover("chat", |said| said.invisible()), div().absolute().top_0().right(px(2.)).h_full().flex().items_center().invisible().group_hover("chat", |s| s.visible()).child(more).into_any_element())
        };
        let (onto, dragged) = (chat.session.clone(), Dragged(chat.session.clone(), chat.title.clone()));
        let fresh = fresh(self.arrived.get(&id));
        let row = div().w_full().flex_none().when(grouped, |rows| rows.pl(px(14.)))
            .child(side_row(("chat", id as u64), on).relative().group("chat")
                .on_drag(dragged, |dragged, _, _, cx| cx.new(|_| dragged.clone()))
                .drag_over::<Dragged>(|style, _, _, _| style.bg(rgb(PICKED)))
                .on_drop(cx.listener(move |shell, dragged: &Dragged, _, cx| shell.group_with(&onto, &dragged.0, cx)))
                .child(div().flex_1().min_w_0().truncate().child(SharedString::from(chat.title.clone())))
                .child(said).child(more)
                .on_mouse_down(MouseButton::Right, cx.listener(move |shell, _, _, cx| pick(shell, cx)))
                // A second press names it.
                .on_click(cx.listener(move |shell, event: &gpui::ClickEvent, window, cx| {
                    if event.click_count() == 2 {
                        shell.name(&session, false, window, cx);
                    } else {
                        shell.show(Page::Chat(session.clone()), window, cx);
                    }
                })))
            .children(open.then(|| self.chat_menu(chat, cx)));
        if fresh { appears(("arrived", id as u64), row).into_any_element() } else { row.into_any_element() }
    }

    /// A right press over selectable text offers Copy of the selection, as Ctrl C does, when
    /// something is selected. The layer says whether a point is over text, not whether it is in
    /// the selection, so a press on other text offers it too. The text is taken here, so choosing
    /// Copy does not depend on the selection surviving the press on the menu. A field's own menu
    /// is not selectable text, so a press on a field offers nothing here.
    fn offer_copy(&mut self, at: Point<Pixels>, window: &mut Window, cx: &mut Context<Self>) {
        if !gpui_base::TextSelection::has_selection(window, cx) || !gpui_base::TextSelection::is_selectable_at(at, window, cx) {
            return;
        }
        let text = gpui_base::TextSelection::selected_text(window, cx).trim().to_string();
        if text.is_empty() {
            return;
        }
        let menu = PopupMenu::build(window, cx, move |menu, _, _| {
            menu.item(PopupMenuItem::new("Copy").action(Box::new(gpui_base::input::Copy)).on_click(move |_, _, cx| cx.write_to_clipboard(ClipboardItem::new_string(text.clone()))))
        });
        let dismissed = cx.subscribe(&menu, |shell, _, _: &DismissEvent, cx| {
            shell.selection_menu = None;
            cx.notify();
        });
        menu.focus_handle(cx).focus(window, cx);
        self.selection_menu = Some((at, menu, dismissed));
        cx.notify();
    }

    /// What can be done to a chat, under its row: a name of the person's own, and closing it,
    /// which is asked twice since nothing brings a closed chat back.
    fn chat_menu(&self, chat: &ChatView, cx: &mut Context<Self>) -> AnyElement {
        let (id, closing) = (chat.session_id as u64, self.closing);
        let (rename, close) = (chat.session.clone(), chat.session.clone());
        let card = div().occlude().mt(px(2.)).ml(px(8.)).min_w(px(168.)).p(px(4.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col()
            .on_mouse_down_out(cx.listener(|shell, _, _, cx| {
                (shell.menu, shell.closing, shell.grouping) = (None, false, false);
                cx.notify();
            }))
            .child(row(("rename", id), false).child(icon("edit", 14, INK3)).child("Rename").on_click(cx.listener(move |shell, _, window, cx| shell.name(&rename, false, window, cx))))
            .child(self.grouping_rows(chat, cx))
            .child(row(("close", id), false).when(closing, |row| row.text_color(rgb(INK)).font_weight(FontWeight::MEDIUM)).child(icon("x", 14, INK3)).child(if closing { "Close it for good" } else { "Close" })
                .on_click(cx.listener(move |shell, _, _, cx| {
                    if shell.closing {
                        shell.close(close.clone(), cx);
                    } else {
                        shell.closing = true;
                        cx.notify();
                    }
                })));
        crate::theme::dropped(("chat-menu", id), card).into_any_element()
    }

    /// In a chat's list: "Group with…", which opens the chats it can join (newest first, those
    /// already with it left out), and "Leave group" for one in a group.
    fn grouping_rows(&self, chat: &ChatView, cx: &mut Context<Self>) -> Div {
        let (id, session) = (chat.session_id as u64, chat.session.clone());
        let mut rows = div().flex().flex_col();
        if self.group_of(&session).is_some() {
            let leaving = session.clone();
            rows = rows.child(row(("leave", id), false).child(icon("x", 14, INK3)).child("Leave group").on_click(cx.listener(move |shell, _, _, cx| shell.ungroup_chat(&leaving, cx))));
        }
        let mut others: Vec<&ChatView> = self.chats.iter().filter(|other| other.session != session && crate::groups::of(&self.groups, &other.session).is_none_or(|group| !group.chats.contains(&session))).collect();
        if others.is_empty() {
            return rows;
        }
        rows = rows.child(row(("group-with", id), self.grouping).child(icon("layers", 14, INK3)).child("Group with\u{2026}").child(div().flex_1()).child(icon(if self.grouping { "chevron-down" } else { "chevron-right" }, 12, INK3))
            .on_click(cx.listener(|shell, _, _, cx| {
                shell.grouping = !shell.grouping;
                cx.notify();
            })));
        if self.grouping {
            others.sort_by(|a, b| b.updated_at.cmp(&a.updated_at));
            // As wide as the side list allows: a long title is cut, not the card widened past it.
            let mut list = div().id(("group-with-list", id)).w(px(SIDEBAR - 40.)).max_h(px(260.)).overflow_y_scroll().flex().flex_col();
            for other in others {
                // Into the other's group when it has one, as a drop on it does.
                let (onto, moved) = (other.session.clone(), session.clone());
                let label = match self.group_of(&other.session) {
                    Some((group, members)) => format!("{} \u{b7} {}", other.title, group.label(members.len())),
                    None => other.title.clone(),
                };
                list = list.child(row(("with", other.session_id as u64), false).pl(px(30.))
                    .child(div().flex_1().min_w_0().truncate().text_color(rgb(INK2)).child(SharedString::from(label)))
                    .on_click(cx.listener(move |shell, _, _, cx| shell.group_with(&onto, &moved, cx))));
            }
            rows = rows.child(list);
        }
        rows
    }

    /// What can be done to a project, under its head: a chat started in it, and its settings.
    fn project_menu(&self, id: i64, own: bool, cx: &mut Context<Self>) -> AnyElement {
        let card = div().occlude().mt(px(2.)).ml(px(8.)).min_w(px(168.)).p(px(4.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col()
            .on_mouse_down_out(cx.listener(|shell, _, _, cx| {
                shell.menu = None;
                cx.notify();
            }))
            .child(row(("here", id as u64), false).child(icon("plus", 14, INK3)).child(if own { "New chat" } else { "New chat here" }).on_click(cx.listener(move |shell, _, window, cx| {
                let id = if own { NOWHERE } else { id };
                shell.project = Some(id);
                shell.show(Page::Home, window, cx);
                (shell.menu, shell.project) = (None, Some(id));
                cx.notify();
            })))
            .when(!own, |card| card.child(row(("set", id as u64), false).child(icon("settings", 14, INK3)).child("Settings").on_click(cx.listener(move |shell, _, window, cx| shell.show(Page::Project(id), window, cx)))));
        crate::theme::dropped(("project-menu", id as u64), card).into_any_element()
    }

    /// A chat's row, or its title over the page (`bar`), becomes a field with its name in it:
    /// Enter keeps what is typed, Escape or a press elsewhere leaves the name as it was.
    fn name(&mut self, session: &str, bar: bool, window: &mut Window, cx: &mut Context<Self>) {
        (self.menu, self.closing) = (None, false);
        let Some(title) = self.chats.iter().find(|chat| chat.session == session).map(|chat| chat.title.clone()) else { return };
        // One line, with the whole name picked: typing replaces it.
        let field = cx.new(|cx| InputState::new(window, cx));
        field.update(cx, |field, cx| {
            field.set_value(title, window, cx);
            field.focus(window, cx);
            field.select_all(window, cx);
        });
        let heard = cx.subscribe_in(&field, window, |shell: &mut Shell, field, event: &InputEvent, _, cx| match event {
            InputEvent::PressEnter { .. } => {
                let typed = field.read(cx).value().to_string();
                shell.named(Some(typed), cx);
            }
            InputEvent::Blur => shell.named(None, cx),
            _ => {}
        });
        self.naming = Some((session.to_string(), field, heard, bar));
        cx.notify();
    }

    /// The naming is over: with a name, the chat takes it.
    fn named(&mut self, title: Option<String>, cx: &mut Context<Self>) {
        let Some((session, ..)) = self.naming.take() else { return };
        cx.notify();
        let title = title.map(|title| title.split_whitespace().collect::<Vec<_>>().join(" ")).filter(|title| !title.is_empty());
        let (Some(title), Some(link)) = (title, self.link.clone()) else { return };
        // Shown at once; `chat.changed` has it as the engine keeps it.
        match self.chats.iter_mut().find(|chat| chat.session == session) {
            Some(chat) if chat.title != title => chat.title = title.clone(),
            _ => return,
        }
        cx.spawn(async move |this, cx| {
            let done = cx.background_executor().spawn(async move { link.call("chat.rename", json!({"session": session, "title": title})) }).await;
            if let Err(refused) = done {
                this.update(cx, |shell, cx| {
                    shell.said = Some((refused.words(), true));
                    shell.refresh(cx);
                    cx.notify();
                }).ok();
            }
        }).detach();
    }

    /// Closes a chat: its agent ends and it leaves the list. A folder of its own goes with it,
    /// unless it holds changes that are not committed: then the folder stays, and nothing is said
    /// of it at the list's foot (the chat is gone from the list all the same).
    fn close(&mut self, session: String, cx: &mut Context<Self>) {
        (self.menu, self.closing, self.said) = (None, false, None);
        let Some(link) = self.link.clone() else { return };
        cx.spawn(async move |this, cx| {
            let done: Result<(), Refused> = cx.background_executor().spawn(async move {
                match link.call("session.close", json!({"session": session})) {
                    Ok(_) => Ok(()),
                    Err(refused) if refused.code == "worktree.dirty" => link.call("session.close", json!({"session": session, "remove_worktree": false, "purge_build": false})).map(|_| ()),
                    Err(refused) => Err(refused),
                }
            }).await;
            this.update(cx, |shell, cx| {
                shell.said = done.err().map(|refused| (refused.words(), true));
                shell.refresh(cx);
                cx.notify();
            }).ok();
        }).detach();
    }

    /// A list that drops from the key that opened it.
    fn menu(&mut self, which: Menu, cx: &mut Context<Self>) -> AnyElement {
        let caption = |words: &'static str| div().px(px(10.)).pt(px(10.)).pb(px(4.)).text_size(px(11.5)).font_weight(FontWeight::MEDIUM).text_color(rgb(INK3)).child(words);
        let up = matches!(which, Menu::Model | Menu::Effort);
        let mut card = div().occlude().map(|card| if up { card.w(px(250.)).gap(px(1.)) } else { card.mt(px(6.)) }).min_w(px(200.)).p(px(4.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col()
            .on_mouse_down_out(cx.listener(|shell, _, _, cx| {
                shell.menu = None;
                cx.notify();
            }));
        match which {
            Menu::Project => {
                let picked = self.picked();
                let typed = self.folder_query.read(cx).value().trim().to_string();
                // A search at its head, as Claude's folder list has.
                card = card.child(div().h(px(34.)).px(px(6.)).mb(px(2.)).flex().items_center().border_b_1().border_color(edge()).text_size(px(13.))
                    .child(Input::new(&self.folder_query).appearance(false).context_menu(crate::fields::menu(&self.folder_query))));
                // A folder whose path is gone says so beside its name.
                let folder = |at: (&'static str, u64), id: i64, name: String, gone: bool, cx: &mut Context<Shell>| row(at, picked == id)
                    .child(icon(if id == NOWHERE { "edit" } else { "folder" }, 14, INK3))
                    .child(div().flex_1().min_w_0().truncate().child(SharedString::from(name)))
                    .children(gone.then(|| div().flex_none().text_size(px(12.)).text_color(rgb(INK3)).child("Not found")))
                    .on_click(cx.listener(move |shell, _, window, cx| {
                        shell.project = Some(id);
                        shell.menu = None;
                        shell.folder_query.update(cx, |query, cx| query.set_value("", window, cx));
                        shell.field.update(cx, |field, cx| field.focus(window, cx));
                        cx.notify();
                    }));
                let mut ordered: Vec<i64> = Vec::new();
                let mut chats: Vec<&ChatView> = self.chats.iter().collect();
                chats.sort_by(|a, b| b.updated_at.cmp(&a.updated_at));
                for chat in chats {
                    if self.projects.iter().any(|project| project.id == chat.project_id) && !ordered.contains(&chat.project_id) {
                        ordered.push(chat.project_id);
                    }
                }
                if typed.is_empty() {
                    card = card.child(caption("Recent")).child(folder(("pick", 0), NOWHERE, "Start from scratch".into(), false, cx));
                    for id in ordered.iter().take(3) {
                        let project = self.projects.iter().find(|project| project.id == *id).expect("a listed project");
                        card = card.child(folder(("recent", *id as u64), *id, project.name.clone(), project.gone, cx));
                    }
                }
                let mut shown = 0;
                for project in self.projects.iter().filter(|project| finds(&typed, &[&project.name, &project.path])) {
                    if typed.is_empty() && ordered.iter().take(3).any(|id| *id == project.id) {
                        continue;
                    }
                    if shown == 0 && typed.is_empty() {
                        card = card.child(div().my(px(4.)).mx(px(8.)).h(px(1.)).bg(edge())).child(caption("Folders"));
                    }
                    shown += 1;
                    card = card.child(folder(("pick", project.id as u64), project.id, project.name.clone(), project.gone, cx));
                }
                // Repositories of the person's workspaces Relay holds no project for: a press
                // makes one a project and picks it.
                let unlisted: Vec<(i64, String, String)> = self.unlisted.iter().filter(|(_, path, name)| finds(&typed, &[name, path])).take(8).cloned().collect();
                if !unlisted.is_empty() {
                    card = card.child(caption("Not in Relay yet"));
                }
                for (at, (workspace, path, name)) in unlisted.into_iter().enumerate() {
                    shown += 1;
                    card = card.child(row(("add", at), false).child(icon("plus", 14, INK3)).child(div().flex_1().min_w_0().truncate().child(SharedString::from(name)))
                        .on_click(cx.listener(move |shell, _, _, cx| shell.add(workspace, path.clone(), cx))));
                }
                if shown == 0 && !typed.is_empty() {
                    card = card.child(div().px(px(10.)).py(px(8.)).text_size(px(12.5)).text_color(rgb(INK3)).child("No folder by that name"));
                }
                card = card.child(div().my(px(4.)).mx(px(8.)).h(px(1.)).bg(edge()))
                    .child(row("open-folder", false).child(icon("folder-open", 14, INK3)).child("Open a folder").on_click(cx.listener(|shell, _, window, cx| shell.open_folder(window, cx))));
                return crate::theme::dropped("picks", div().id("folders").max_h(px(460.)).overflow_y_scroll().child(card)).into_any_element();
            }
            // A chat's and a project's own lists hang under their rows (`chat_menu`, `project_menu`).
            Menu::Chat(_) | Menu::Of(_) | Menu::Group(_) => {}
            Menu::Model => {
                let picked = crate::chat::chosen(self.model.as_deref());
                let models = crate::chat::models_offered();
                let on = crate::chat::offer_on(&models, picked.as_deref(), crate::chat::model_name).filter(|_| self.picked_local().is_none());
                for (at, offer) in models.into_iter().enumerate() {
                    card = card.child(crate::chat::offer_row(("model", at), &offer, on == Some(at)).on_click(cx.listener(move |shell, _, _, cx| {
                        (shell.model, shell.local) = (offer.sent.clone(), None);
                        shell.menu = None;
                        cx.notify();
                    })));
                }
                // Those whose file is on this PC: one that is not cannot answer.
                let here: Vec<(usize, String, String)> = self.locals.iter().enumerate().filter(|(_, (.., present))| *present).map(|(at, (id, name, _))| (at, id.clone(), name.clone())).collect();
                if !here.is_empty() {
                    card = card.child(caption("On this PC"));
                }
                for (at, id, name) in here {
                    let offer = crate::chat::Offer { name, note: None, sent: None };
                    card = card.child(crate::chat::offer_row(("local", at), &offer, self.local.as_ref() == Some(&id)).on_click(cx.listener(move |shell, _, _, cx| {
                        shell.local = Some(id.clone());
                        shell.menu = None;
                        cx.notify();
                    })));
                }
            }
            Menu::Effort => {
                // Those the model takes, as Claude Code lists them.
                let efforts = crate::chat::efforts_offered(crate::chat::chosen(self.model.as_deref()).as_deref());
                let on = crate::chat::offer_on(&efforts, EFFORTS[self.effort].1, crate::chat::effort_name);
                for (at, offer) in efforts.into_iter().enumerate() {
                    let nth = EFFORTS.iter().position(|(_, sent)| *sent == offer.sent.as_deref()).unwrap_or(0);
                    card = card.child(crate::chat::offer_row(("effort", at), &offer, on == Some(at)).on_click(cx.listener(move |shell, _, _, cx| {
                        shell.effort = nth;
                        shell.menu = None;
                        cx.notify();
                    })));
                }
            }
        }
        if up { crate::theme::rises(if which == Menu::Model { "models" } else { "efforts" }, card).into_any_element() } else { crate::theme::dropped("picks", card).into_any_element() }
    }

    /// Where a chat starts: the field, the folder it works in, and the chats that wait for a yes.
    fn home(&mut self, cx: &mut Context<Self>) -> Div {
        let project = self.projects.iter().find(|p| p.id == self.picked()).map(|p| p.name.clone());
        let picker = |id: &'static str, glyph: Option<&'static str>, label: String, which: Menu, shell: &mut Shell, cx: &mut Context<Shell>| {
            let open = shell.menu == Some(which);
            let words = match glyph {
                Some(glyph) => key(id, "").child(icon(glyph, 14, INK3)).child(SharedString::from(label)).child(icon("chevron-down", 12, INK3)),
                None => crate::chat::offer_key(id, label, open),
            };
            div().relative().child(crate::theme::drops(words,
                open, cx.listener(move |shell, open: &bool, window, cx| {
                    shell.menu = if *open { None } else { Some(which) };
                    if !*open && which == Menu::Project {
                        shell.discover(cx);
                        shell.folder_query.update(cx, |query, cx| query.set_value("", window, cx));
                        // Its field is drawn in the next frame, and the key pressed would
                        // otherwise keep the keys: the search takes them once it is there.
                        let query = shell.folder_query.clone();
                        window.on_next_frame(move |window, cx| query.update(cx, |query, cx| query.focus(window, cx)));
                    }
                    cx.notify();
                })))
                // The models' list is tall and its key sits mid-page: it rises over the field, as a
                // chat's does, rather than drop past the window's foot and over its own key.
                .children(open.then(|| match which {
                    Menu::Model | Menu::Effort => div().absolute().top(px(-6.)).right_0().child(shell.menu(which, cx)),
                    _ => div().absolute().top_full().left_0().child(shell.menu(which, cx)),
                }))
        };
        // The folder picked is gone from the disk: the key says so, as Claude's does.
        let gone = self.projects.iter().find(|p| p.id == self.picked()).is_some_and(|p| p.gone);
        let label = if gone { "Folder not found".to_string() } else { project.unwrap_or_else(|| "No folder".into()) };
        let folder = picker("folder", Some("folder"), label, Menu::Project, self, cx);
        // Its model and its effort, each a key with a list of its own, as under a chat's field; the
        // person's default by the name of their model when their settings give it.
        let model = match self.picked_local() {
            Some((_, name, _)) => format!("{name} \u{b7} on this PC"),
            None => crate::chat::chosen(self.model.as_deref()).map(|model| crate::chat::model_name(&model)).or_else(crate::chat::default_model).unwrap_or_else(|| "Default model".into()),
        };
        // A model on this PC takes no effort level.
        let effort = self.picked_local().is_none().then(|| crate::chat::effort_label(EFFORTS[self.effort].1));
        let model = picker("model", None, model, Menu::Model, self, cx);
        let effort = effort.map(|label| picker("effort", None, label, Menu::Effort, self, cx));
        let column = div().w_full().flex().flex_none().flex_col().items_center().gap(px(28.))
            .child(div().text_size(px(28.)).font_weight(FontWeight::SEMIBOLD).text_color(rgb(INK)).child("What's next?"))
            .child(div().w_full().rounded(px(14.)).bg(rgb(CARD)).border_1().border_color(edge()).px(px(6.)).pt(px(6.)).pb(px(8.)).flex().flex_col()
                // A model of this PC reads no pictures: a paste is the field's own then.
                .when(self.picked_local().is_none(), |card| card
                    .capture_action(cx.listener(|shell, _: &Paste, _, cx| {
                        if shell.held.update(cx, |held, cx| held.paste(cx)) {
                            cx.stop_propagation();
                        }
                    }))
                    // A file that is no picture is named in the words: the agent reads it there.
                    .on_drop(cx.listener(|shell, dropped: &ExternalPaths, window, cx| {
                        let others = shell.held.update(cx, |held, cx| held.dropped(dropped, cx));
                        if let Some(refused) = crate::attach::name(others, &shell.field, window, cx) {
                            shell.error = Some(refused);
                            cx.notify();
                        }
                    })))
                .child(self.held.clone())
                .child(div().w_full().text_size(px(15.)).child(Textarea::new(&self.field).appearance(false).context_menu(crate::fields::menu(&self.field))))
                .child(div().w_full().px(px(2.)).flex().items_center().gap(px(2.))
                    .child(folder)
                    .child(div().flex_1())
                    .child(model)
                    .children(effort)
                    .child(div().id("start").ml(px(6.)).mr(px(6.)).size(px(28.)).flex().flex_none().items_center().justify_center().rounded(px(8.)).bg(rgb(INK)).cursor_pointer().tab_index(0).focus_visible(ring)
                        .hover(|s| s.bg(rgb(0xFFFFFF))).child(icon("arrow-up", 16, GROUND))
                        .on_click(cx.listener(|shell, _, window, cx| shell.start(window, cx))))));
        let note = match (&self.down, &self.error, self.starting) {
            (Some(down), ..) => Some((format!("{down}. Start Relay, and this page connects by itself."), HELD)),
            _ if self.old => Some(("The Relay that is running was started before v5 was built. Update it and start it again.".to_string(), HELD)),
            (None, Some(error), _) => Some((error.clone(), HELD)),
            (None, None, true) => Some(("Starting the chat".to_string(), INK3)),
            _ => None,
        };
        // What comes under the field takes the room under it: the field stays where it is.
        let mut under = div().w_full().flex_1().min_h_0().flex().flex_col().gap(px(20.)).pt(px(12.));
        if let Some((words, color)) = note {
            under = under.child(div().w_full().px(px(6.)).text_size(px(13.)).text_color(rgb(color)).child(SharedString::from(words)));
        }
        // Started from a group's `+`: the chat joins it, which is said, and can be not.
        if let Some(group) = self.joining.and_then(|id| self.groups.iter().find(|group| group.id == id)) {
            let count = group.chats.iter().filter(|member| self.chats.iter().any(|chat| &chat.session == *member)).count();
            under = under.child(div().w_full().px(px(6.)).flex().items_center().gap(px(8.)).text_size(px(13.)).text_color(rgb(INK3))
                .child(icon("layers", 14, INK3))
                .child(SharedString::from(format!("Joins {}", group.label(count))))
                .child(div().id("not-joining").px(px(6.)).rounded(px(6.)).cursor_pointer().text_color(rgb(INK2)).hover(|s| s.bg(rgb(HOVER)).text_color(rgb(INK)))
                    .child("Not in a group").on_click(cx.listener(|shell, _, _, cx| {
                        shell.joining = None;
                        cx.notify();
                    }))));
        }
        let waiting: Vec<(&ChatView, u32)> = self.chats.iter().map(|chat| (chat, self.waits(chat))).filter(|(_, asks)| *asks > 0).collect();
        if !waiting.is_empty() {
            let mut asks = div().w_full().flex().flex_col().gap(px(2.))
                .child(div().px(px(2.)).pb(px(6.)).text_size(px(11.5)).font_weight(FontWeight::MEDIUM).text_color(rgb(INK3)).child("Waiting for you"));
            for (chat, count) in waiting {
                let session = chat.session.clone();
                let words = match (count, chat.asks) {
                    (1, 1) => "asks for your yes".to_string(),
                    (1, _) => "asks you a question".to_string(),
                    _ => format!("asks for {count} answers"),
                };
                asks = asks.child(row(("waits", chat.session_id as u64), false).h(px(38.))
                    .child(icon("shield", 16, accent()))
                    .child(div().flex_none().font_weight(FontWeight::MEDIUM).text_color(rgb(INK)).child(SharedString::from(chat.title.clone())))
                    .child(div().flex_1().min_w_0().truncate().text_color(rgb(INK2)).child(SharedString::from(words)))
                    .child(icon("chevron-right", 16, INK3))
                    .on_click(cx.listener(move |shell, _, window, cx| shell.show(Page::Chat(session.clone()), window, cx))));
            }
            under = under.child(div().pt(px(8.)).child(asks));
        }
        div().size_full().flex().justify_center().px(px(24.)).child(
            div().w_full().max_w(px(680.)).h_full().flex().flex_col().child(div().flex_1().max_h(relative(0.36))).child(column).child(under))
    }
}

/// Makes a new chat's session in the folder picked, and gives its name. It does not wait for its
/// checkout (`later`): the engine makes it after, and the agent starts on the words once it is there.
fn begin(link: &Link, project: i64, model: Option<String>, effort: Option<&str>, place: &str) -> Result<String, Refused> {
    // A chat with no folder works in Relay's own, made the first time one is started.
    let project = if project == NOWHERE { link.call("project.home", json!({}))?["id"].as_i64().unwrap_or_default() } else { project };
    // The setting is a fallback: a plugin's own checkout (Unreal's main one) wins over it.
    let mut ask = json!({"project_id": project, "provider": "claude", "worktree_default": place, "later": true});
    if let Some(model) = model {
        ask["model"] = json!(model);
    }
    if let Some(effort) = effort {
        ask["effort"] = json!(effort);
    }
    let made = create_chat(link, ask)?;
    Ok(made["name"].as_str().unwrap_or_default().to_string())
}

/// `session.create` for a new chat, on an engine older than the window too: one from before
/// `worktree_default` (run.sh leaves an engine that holds live sessions running its old code) is
/// sent the setting as `worktree`, and one from before `later` makes the checkout first.
pub fn create_chat(link: &Link, mut ask: serde_json::Value) -> Result<serde_json::Value, Refused> {
    for _ in 0..3 {
        match link.call("session.create", ask.clone()) {
            Err(refused) if refused.code == "bus.schema" && refused.message.contains("worktree_default") => {
                if let Some(place) = ask.as_object_mut().and_then(|ask| ask.remove("worktree_default")) {
                    ask["worktree"] = place;
                }
            }
            Err(refused) if refused.code == "bus.schema" && refused.message.contains("later") => {
                ask.as_object_mut().map(|ask| ask.remove("later"));
            }
            made => return made,
        }
    }
    link.call("session.create", ask)
}

/// Whether each word typed is in one of the names, as a person would type it: case aside.
fn finds(typed: &str, names: &[&str]) -> bool {
    let names: Vec<String> = names.iter().map(|name| name.to_lowercase()).collect();
    typed.to_lowercase().split_whitespace().all(|word| names.iter().any(|name| name.contains(word)))
}

/// A chat's phase in the side list, a mark at the row's end that names it under the pointer:
/// what needs the person in the accent, what runs in green, a turn ended unseen in white, an agent
/// that waits as a ring, a chat asleep with none, unless its last turn was cut off mid-work: a red
/// ring.
fn mark(phase: relay_chat::Phase, id: i64) -> Option<AnyElement> {
    use relay_chat::Phase;
    let dot = div().id(("phase", id as u64)).size(px(7.)).flex_none().rounded_full();
    let dot = match phase {
        Phase::Waiting => dot.bg(rgb(accent())),
        Phase::Working => dot.bg(rgb(LIVE)),
        Phase::Done => dot.bg(rgb(INK)),
        Phase::Idle => dot.border_1().border_color(rgb(INK3)),
        Phase::Terminal => dot.border_1().border_color(rgb(LIVE)),
        Phase::Cut => dot.border_1().border_color(rgb(HELD)),
        Phase::Asleep | Phase::New => return None,
    };
    // A mark that changed fades in, so a chat that comes to need the person is seen to.
    let key = named("phase", &format!("{id} {}", phase.word()));
    Some(appears(key, dot.tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(phase.word()).build(window, cx))).into_any_element())
}

/// A line of a project's in the side list: a chat, or a group of them.
enum Listed {
    Chat(Box<ChatView>),
    Group(crate::groups::Group, Vec<ChatView>),
}

/// Which of a project's rows are listed before "older", newest first, each told whether it has
/// something to say: the first few, and any that has. A single one is not worth folding.
fn kept(matters: &[bool]) -> Vec<bool> {
    let keeps: Vec<bool> = matters.iter().enumerate().map(|(at, matters)| at < FEW || *matters).collect();
    if keeps.iter().filter(|keep| !**keep).count() < 2 { vec![true; matters.len()] } else { keeps }
}

/// What a chat's row says at its end, and in which ink: what it waits for, in the accent; that it
/// works or was cut off; what its pull request came to; else `when` it was last used.
fn beside(phase: relay_chat::Phase, yes: u32, questions: u32, pr: Option<&ChatPr>, when: Option<String>) -> Option<(String, u32)> {
    use relay_chat::Phase;
    let of = |count: u32, one: &str| if count == 1 { format!("1 {one}") } else { format!("{count} {one}s") };
    match phase {
        Phase::Waiting => return Some((match (yes, questions) {
            (1, 0) => "Needs a yes".to_string(),
            (0, questions) => of(questions, "question"),
            (yes, questions) => of(yes + questions, "answer"),
        }, accent())),
        Phase::Working => return Some(("Working".into(), INK2)),
        Phase::Cut => return Some(("Cut off".into(), HELD)),
        _ => {}
    }
    match pr.map(|pr| pr.state.as_str()) {
        Some("open") => Some(("PR open".into(), LIVE)),
        Some("conflicts") => Some(("PR conflicts".into(), WAIT)),
        // Its folder kept something: the mark says how much, and is purple as merged is.
        Some("merged") if pr.is_some_and(|pr| !pr.left.is_empty() || pr.commits_left > 0) => None,
        Some("merged") => Some(("PR merged".into(), MERGED)),
        Some("closed") => Some(("PR closed".into(), HELD)),
        _ => when.map(|when| (when, INK2)),
    }
}

/// What GitHub says of a chat's branch, beside its session's name: its pull request open, with
/// conflicts, merged or closed, or the branch gone from GitHub, named in words under the pointer.
/// Nothing for a chat with no pull request.
fn pr_mark(pr: Option<&ChatPr>, id: i64) -> Option<AnyElement> {
    let pr = pr?;
    let numbered = |what: &str| pr.number.map(|number| format!("Pull request #{number} {what}"));
    let (icon_name, color, words) = match pr.state.as_str() {
        "open" => ("git-pull-request", LIVE, numbered(if pr.draft { "is a draft" } else { "is open" })?),
        "conflicts" => ("git-pull-request", WAIT, numbered("has merge conflicts")?),
        "merged" => ("git-merge", MERGED, numbered("is merged")?),
        "closed" => ("git-pull-request-closed", HELD, numbered("was closed without merging")?),
        "deleted" => ("git-branch-minus", INK3, numbered("was closed and its branch deleted").unwrap_or_else(|| "Its branch was deleted on GitHub".into())),
        _ => return None,
    };
    // The pull request's own title under what it is, when it has one.
    let mut words = match pr.title.as_deref().filter(|title| !title.trim().is_empty()) {
        Some(title) => format!("{words}\n{title}"),
        None => words,
    };
    // Merged, and its folder kept for what the pull request does not hold: how much beside the
    // mark, and what under the pointer.
    let left = crate::tell::left(pr);
    let count = pr.left.len() + pr.commits_left as usize;
    if !left.is_empty() {
        words = format!("{words}\n\nIts folder was kept. {}", left.join("\n"));
    }
    let mark = div().id(("pr", id as u64)).flex().flex_none().items_center().gap(px(3.)).child(icon(icon_name, 13, color))
        .when(!left.is_empty(), |mark| mark.child(div().text_size(px(11.)).text_color(rgb(WAIT)).child(format!("{count} left"))))
        .tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(words.clone()).build(window, cx));
    // A mark that changed fades in, as the phase's does.
    Some(appears(named("pr", &format!("{id} {} {count}", pr.state)), mark).into_any_element())
}

/// The state a chat's session row reads when the chat says `state`, as far as the two can be told apart.
fn known_state(chat: &ChatView) -> &'static str {
    match chat.state.as_str() {
        "working" => "running",
        "idle" => "idle",
        "terminal" => "running",
        _ => "",
    }
}

/// A key of the window's frame: an icon on nothing, greyed when it has nowhere to lead. The
/// window's own three are the pointer's: Tab passes them, so a stray Enter never closes the
/// window (the desktop's shortcuts do that from the keyboard).
fn tool(id: &'static str, glyph: &'static str, on: bool) -> Stateful<Div> {
    let stop = on && !matches!(id, "min" | "max" | "close");
    div().id(id).size(px(28.)).flex().flex_none().items_center().justify_center().rounded(px(7.))
        .border_2().border_color(clear())
        .when(on, |key| key.cursor_pointer().hover(|s| s.bg(rgb(HOVER))))
        .when(stop, |key| key.tab_index(0).focus_visible(ring_in))
        .child(icon(glyph, 16, if on { INK2 } else { 0x4A4A4A }))
        .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())
}

fn window_keys(window: &Window) -> [Stateful<Div>; 3] {
    [
        tool("min", "minus", true).on_click(|_, window, _| window.minimize_window()),
        tool("max", if window.is_maximized() { "minimize" } else { "maximize" }, true).on_click(|_, window, _| window.zoom_window()),
        tool("close", "x", true).on_click(|_, window, _| window.remove_window()),
    ]
}

/// The head of a column moves the window by its empty room, and a double press fills the screen.
pub fn moves<E: InteractiveElement>(head: E) -> E {
    head.on_mouse_down(MouseButton::Left, |event, window, _| {
        if event.click_count == 2 { window.zoom_window() } else { window.start_window_move() }
    })
}

/// A row of the side list: a page to go to, a chat, the person.
fn side_row(id: impl Into<gpui::ElementId>, on: bool) -> Stateful<Div> {
    row(id, on).h(px(36.)).text_size(px(14.)).font_weight(FontWeight::MEDIUM).text_color(rgb(INK))
}

/// A row of a list: a menu's choices.
pub fn row(id: impl Into<gpui::ElementId>, on: bool) -> Stateful<Div> {
    div().id(id).w_full().h(px(32.)).px(px(8.)).flex().flex_none().items_center().gap(px(10.)).rounded(px(8.)).text_size(px(13.)).text_color(rgb(0xCFCFCF)).cursor_pointer()
        .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
        .when(on, |row| row.bg(rgb(SELECTED)).text_color(rgb(INK)))
        .when(!on, |row| row.hover(|s| s.bg(rgb(HOVER))))
}

/// For a measuring run only: with `RELAY_DESKTOP_FRAMES` naming a file, the window draws every
/// frame the display offers and writes, a line a second, how many it drew and the longest wait
/// between two. A frame that took too long shows as a wait of two display intervals. It also
/// writes how long the open chat's events took from the engine's stamp on them to the frame that
/// drew them (`events`, `slowest_event_ms`): both clocks are this machine's.
struct Meter {
    out: std::fs::File,
    last: std::time::Instant,
    since: std::time::Instant,
    frames: u32,
    longest: Duration,
    late: u32,
    /// The engine's stamp (ms) on the oldest event heard and not drawn yet.
    waiting: Option<i64>,
    events: u32,
    slowest_event: i64,
}

impl Meter {
    fn asked() -> Option<Meter> {
        let out = std::fs::File::create(std::env::var_os("RELAY_DESKTOP_FRAMES")?).ok()?;
        let now = std::time::Instant::now();
        Some(Meter { out, last: now, since: now, frames: 0, longest: Duration::ZERO, late: 0, waiting: None, events: 0, slowest_event: 0 })
    }

    fn heard(&mut self, events: &[Heard]) {
        self.events += events.len() as u32;
        let oldest = events.iter().filter_map(|(_, at, _)| relay_chat::millis(at)).min();
        self.waiting = [self.waiting, oldest].into_iter().flatten().min();
    }

    fn frame(&mut self) {
        use std::io::Write;
        let now = std::time::Instant::now();
        let wait = now - self.last;
        self.last = now;
        self.frames += 1;
        self.longest = self.longest.max(wait);
        // At 60 Hz a frame comes every 16.7 ms and a skipped one shows as 33.3.
        self.late += u32::from(wait >= Duration::from_millis(30));
        let clock = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).unwrap_or_default();
        if let Some(stamped) = self.waiting.take() {
            self.slowest_event = self.slowest_event.max(clock.as_millis() as i64 - stamped);
        }
        if now - self.since >= Duration::from_secs(1) {
            let _ = writeln!(self.out, r#"{{"at":{:.3},"frames":{},"longest_ms":{:.1},"late":{},"events":{},"slowest_event_ms":{}}}"#,
                clock.as_secs_f64(), self.frames, self.longest.as_secs_f64() * 1000., self.late, self.events, self.slowest_event);
            (self.since, self.frames, self.longest, self.late, self.events, self.slowest_event) = (now, 0, Duration::ZERO, 0, 0, 0);
        }
    }
}

impl Render for Shell {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        crate::times::frame("main", cx);
        // The chat in view was closed (`refresh`): it is left here, where the window is.
        if self.pane.is_some() && !matches!(self.page, Page::Chat(_)) {
            self.leave(window, cx);
            self.field.update(cx, |field, cx| field.focus(window, cx));
        }
        if let Some((change, path)) = self.showing.take() {
            let tab = if change { Tab::Changes } else { Tab::Files };
            if self.panel.is_none() {
                self.beside = Some(crate::panel::placed(self.tab, tab, cx));
                self.beside(cx);
            }
            if let Some(panel) = &self.panel {
                panel.update(cx, |panel, cx| panel.open(change, path, window, cx));
            }
        }
        if let Some(chat) = self.pressed.take() {
            window.activate_window();
            if let Some(session) = chat.filter(|session| self.chats.iter().any(|chat| &chat.session == session)) {
                self.show(Page::Chat(session), window, cx);
            }
        }
        if let Some((design, layer)) = self.showing_design.take() {
            if self.panel.is_none() {
                self.beside = Some(crate::panel::placed(self.tab, Tab::Design, cx));
                self.beside(cx);
            }
            if let Some(panel) = &self.panel {
                panel.update(cx, |panel, cx| panel.design(design, layer, cx));
            }
        }
        if let Some(meter) = &mut self.meter {
            meter.frame();
            window.request_animation_frame();
        }
        // A cached view that is drawn again draws all it holds again, cached or not: the chat is
        // none here, so that its rows can be (`chat.rs`, `Said`).
        // A grouped chat has its group's tabs over it.
        let tabs = match &self.page {
            Page::Chat(session) => self.tabs(&session.clone(), cx),
            _ => None,
        };
        // What is in the page arrives (`theme::shows`), keyed by the page; a group's tabs over a
        // chat stay still, as the strip of a panel does.
        let arrives = named("page", &self.page_key());
        let page: AnyElement = match (&self.page, &self.pane, &self.settings) {
            (Page::Chat(_), Some(pane), ..) => match tabs {
                Some(tabs) => div().size_full().flex().flex_col().child(tabs).child(div().flex_1().min_h_0().child(shows(arrives, pane.clone()))).into_any_element(),
                None => shows(arrives, pane.clone()).into_any_element(),
            },
            (Page::Settings, _, Some(settings)) => shows(arrives, settings.clone().cached(whole())).into_any_element(),
            (Page::Project(_), ..) if self.project_page.is_some() => self.project_page.as_ref().map(|page| shows(arrives, page.clone().cached(whole())).into_any_element()).expect("the project's page"),
            (Page::Library, ..) if self.library.is_some() => self.library.as_ref().map(|library| shows(arrives, library.0.clone().cached(whole())).into_any_element()).expect("the library's page"),
            _ => shows(arrives, self.home(cx)).into_any_element(),
        };
        let bar = self.top.clone().cached(StyleRefinement::default().w_full().h(px(BAR)).flex_none());
        let mut body = div().flex_1().min_h_0().w_full().flex();
        let both = self.both(window);
        if self.sidebar {
            body = body.child(self.left.clone().cached(StyleRefinement::default().w(px(SIDEBAR)).h_full().flex_none()));
        }
        // The panel takes the width it was dragged to, never more than leaves the chat its
        // least. In a window too narrow for both it takes the chat's place.
        let room = self.room(window);
        let width = self.panel_width.unwrap_or(room * 0.5).clamp(NARROWEST, (room - NARROWEST).max(NARROWEST));
        let column = || div().flex_1().min_w_0().h_full().flex().flex_col().bg(rgb(PAGE));
        if self.panel.is_none() || both {
            body = body.child(column().child(bar).child(div().flex_1().min_h_0().w_full().overflow_hidden().child(page)));
        }
        if let Some(panel) = &self.panel {
            // No fade of its own: its tab's body arrives (`Panel`'s `shows`), and a fade around
            // that one would start it at a third of a third. Not cached: its tabs are, each one
            // (`panel::whole`), so a page's tabs are drawn again apart, and a cached view drawn
            // again draws all it holds.
            // Beside the chat its strip ends under the window's own keys, and leaves them room.
            panel.update(cx, |panel, _| panel.corner = both);
            body = if both {
                // The line between the two is a hair, taken hold of from either side of it.
                let split = div().id("split").absolute().top_0().left(px(-4.)).w(px(8.)).h_full().occlude().cursor_col_resize()
                    .on_mouse_down(MouseButton::Left, cx.listener(|shell, _, _, cx| {
                        shell.resizing = true;
                        cx.stop_propagation();
                    }));
                body.child(div().relative().w(px(width)).h_full().flex_none().bg(rgb(PAGE)).border_l_1().border_color(edge()).child(panel.clone()).child(split))
            } else {
                let bar = self.top.clone().cached(StyleRefinement::default().w_full().h(px(BAR)).flex_none());
                body.child(column().child(bar).child(div().flex_1().min_h_0().w_full().child(panel.clone())))
            };
        }
        // Text is selected by the window's selection layer, which the kit's root holds outside the
        // frame; the frame keeps every pointer move to itself, so a drag over text selected nothing.
        // A second layer inside it is the same selection, and it hears the moves.
        frame().child(gpui_base::TextSelectionLayer).child(
            crate::times::presses(div()).relative().size_full().flex().flex_col().bg(rgb(GROUND)).text_color(rgb(INK)).font_family(SANS).text_size(px(13.))
                // Ctrl K finds a chat, wherever the keyboard is but the terminal, which keeps it
                // (readline cuts to the line's end with it) and stops it on its way here.
                .on_key_down(cx.listener(|shell, event: &gpui::KeyDownEvent, window, cx| {
                    let keys = &event.keystroke;
                    if keys.key == "k" && keys.modifiers.control && !keys.modifiers.shift && !keys.modifiers.alt {
                        shell.search(window, cx);
                        cx.stop_propagation();
                    } else if shell.tab_key(keys, window, cx) {
                        cx.stop_propagation();
                    }
                }))
                // Escape closes an open menu, wherever the keyboard is.
                .on_key_down(cx.listener(|shell, event: &gpui::KeyDownEvent, _, cx| {
                    if event.keystroke.key == "escape" && shell.menu.take().is_some() {
                        cx.stop_propagation();
                        cx.notify();
                    }
                }))
                // And the panel's list over its strip, the lists under a chat's field and Settings',
                // before a terminal or a field under them takes the key.
                .capture_key_down(cx.listener(|shell, event: &gpui::KeyDownEvent, _, cx| {
                    if event.keystroke.key == "escape" && (shell.panel.as_ref().is_some_and(|panel| panel.update(cx, |panel, cx| panel.close(cx)))
                        || shell.pane.as_ref().is_some_and(|pane| pane.update(cx, |pane, cx| pane.close(cx)))
                        || shell.settings.as_ref().is_some_and(|settings| settings.update(cx, |settings, cx| settings.close(cx))))
                    {
                        cx.stop_propagation();
                    }
                }))
                // The line between chat and panel follows the pointer while it is held.
                .on_mouse_move(cx.listener(|shell, event: &gpui::MouseMoveEvent, window, cx| {
                    // A release over something that keeps its own clicks never arrives here: the
                    // first move without the button ends it, and moves nothing.
                    if shell.resizing && event.pressed_button != Some(MouseButton::Left) {
                        shell.resizing = false;
                    } else if shell.resizing {
                        shell.panel_width = Some(f32::from(window.viewport_size().width) - f32::from(event.position.x));
                        cx.notify();
                    }
                }))
                .on_mouse_up(MouseButton::Left, cx.listener(|shell, _, _, _| shell.resizing = false))
                .on_mouse_down(MouseButton::Right, cx.listener(|shell, event: &MouseDownEvent, window, cx| shell.offer_copy(event.position, window, cx)))
                .child(body)
                .children((self.panel.is_some() && both).then(|| div().absolute().top_0().right_0().h(px(BAR)).pr(px(8.)).flex().items_center().gap(px(2.)).children(window_keys(window))))
                .children(self.selection_menu.as_ref().map(|(at, menu, _)| deferred(anchored().position(*at).snap_to_window_with_margin(px(8.)).child(menu.clone())).with_priority(gpui_base::POPUP_PRIORITY))),
        )
    }
}

#[cfg(test)]
mod tests {
    use super::{beside, finds, kept};
    use crate::theme::*;
    use relay_bus::ops::chat::ChatPr;
    use relay_chat::Phase;

    #[test]
    fn a_project_lists_its_newest_chats_and_those_with_something_to_say() {
        let shown = |matters: &[bool]| kept(matters).iter().filter(|keep| **keep).count();
        assert_eq!((shown(&[false; 3]), shown(&[false; 7])), (3, 4));
        // One left over is listed: "1 older" would take as much room as it does.
        assert_eq!(shown(&[false; 5]), 5);
        // One that waits is never folded away, wherever it stands.
        assert_eq!(kept(&[false, false, false, false, false, true, false]), [true, true, true, true, false, true, false]);
    }

    #[test]
    fn a_chats_row_says_what_it_waits_for_before_anything_else() {
        let pr = |state: &str| ChatPr { state: state.into(), number: Some(4), url: None, title: None, draft: false, left: Vec::new(), commits_left: 0 };
        let said = |phase, yes, questions, pr: Option<&ChatPr>| beside(phase, yes, questions, pr, Some("Mon".into())).unwrap();
        assert_eq!(said(Phase::Waiting, 0, 1, Some(&pr("open"))), ("1 question".into(), accent()));
        assert_eq!((said(Phase::Waiting, 1, 0, None).0, said(Phase::Waiting, 0, 4, None).0, said(Phase::Waiting, 1, 2, None).0), ("Needs a yes".into(), "4 questions".into(), "3 answers".into()));
        assert_eq!((said(Phase::Working, 0, 0, None).0, said(Phase::Cut, 0, 0, None)), ("Working".into(), ("Cut off".into(), HELD)));
        assert_eq!((said(Phase::Idle, 0, 0, Some(&pr("closed"))), said(Phase::Asleep, 0, 0, Some(&pr("deleted")))), (("PR closed".into(), HELD), ("Mon".into(), INK2)));
        assert_eq!(said(Phase::Asleep, 0, 0, None), ("Mon".into(), INK2));
        assert_eq!(beside(Phase::New, 0, 0, None, None), None);
    }

    #[test]
    fn a_search_finds_every_word_in_some_name() {
        let names = ["Fix the login page", "spry-walrus", "Relay"];
        assert!(finds("login", &names));
        assert!(finds("LOGIN walrus", &names));
        assert!(finds("relay fix", &names));
        assert!(!finds("login avex", &names));
        assert!(finds("", &names));
    }
}

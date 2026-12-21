//! Settings (design 55, sheets 14 and 15): how the window looks, when the person is told, what a
//! new chat starts with, and what answers a chat. What it stores is under `v5` in the engine's
//! settings (`settings.set`), which the window reads back when the engine says they changed; how
//! many threads agents get during a game is the engine's own `performance.gaming.threads`, and
//! how long an unused model keeps the graphics card its `threads.local.idle_minutes`, and what
//! agents ask before (`guardrails.asks`) the guardrail's own.
use std::sync::Arc;

use gpui::{AnyElement, Context, Div, FontWeight, SharedString, Window, div, prelude::*, px, rgb};
use gpui_component::Sizable as _;
use gpui_component::input::{Input, InputEvent, InputState};
use gpui_component::scroll::ScrollableElement as _;
use gpui_component::switch::Switch;
use serde_json::{Value, json};

use crate::chat::key;
use crate::icons::icon;
use crate::link::{Link, Refused};
use crate::kits::{switch_bar, switch_tab};
use crate::shell::EFFORTS;
use crate::theme::*;

/// The sizes text is read at, as stored.
pub const SIZES: [&str; 3] = ["small", "normal", "large"];
/// Where a new chat's work happens, as `session.create` names it.
const PLACES: [(&str, &str); 2] = [("New worktree", "new"), ("The project's folder", "primary")];
/// What agents ask the person before, as `guardrails.asks` stores it, and a line about each.
pub const ASKS: [(&str, &str, &str); 2] = [
    ("Ask only before risky changes", "risky", "Agents' own work in their worktree runs at once. Anything that could harm this PC or files they did not make is refused; an agent that needs it asks you and works on meanwhile."),
    ("Ask before most commands", "most", "Most commands and large rewrites wait for your yes."),
];

/// Where in [`ASKS`] what is stored is; the first, the engine's default, when nothing is.
pub fn asks_of(stored: &Value) -> usize {
    ASKS.iter().position(|(_, sent, _)| stored.as_str() == Some(*sent)).unwrap_or(0)
}

#[derive(Clone, Copy, PartialEq)]
enum Menu {
    Model,
    Place,
    Threads,
    Idle,
    Asks,
}

/// The pages of Settings, one at a time behind a switch.
#[derive(Clone, Copy, PartialEq)]
enum Section {
    Look,
    Told,
    New,
    Answers,
    Projects,
}

/// Minutes an unused model keeps the graphics card, as offered; 0 never gives it back.
const IDLE: [u64; 6] = [2, 5, 15, 30, 60, 0];

pub struct Settings {
    link: Arc<Link>,
    /// What is stored under `v5`; what is missing is read as its default.
    v5: Value,
    /// Threads agents share while a game is open.
    threads: u64,
    /// What agents ask before, as the guardrail's settings store it.
    asks: Value,
    /// The models of this PC, as `thread.models` gives them.
    models: Value,
    /// Claude Code as `provider.list` knows it.
    claude: Value,
    menu: Option<Menu>,
    section: Section,
    error: Option<String>,
    /// `error` is a read's that failed: the next read that succeeds takes it away. A refused
    /// setting's reason stays through the read its refusal starts.
    read_failed: bool,
    reading: bool,
    stale: bool,
    /// The person's name, as typed: stored on Enter and when the field is left.
    name: gpui::Entity<InputState>,
    _named: gpui::Subscription,
    /// What is stored was read: before, an empty field is no name taken away.
    read_once: bool,
    /// The Projects section, read when it is shown: each project (id, name, folder), the
    /// folders closed chats kept, and the projects removed that a backup can bring back.
    projects: Vec<(i64, String, String)>,
    kept: Vec<crate::kept::Kept>,
    removed: Vec<crate::kept::Removed>,
    /// Read again before the section is next drawn.
    projects_stale: bool,
    /// A row pressed once, waiting for the second press, with what that press does.
    sure: Option<(String, String)>,
    /// The workspaces a clone may go in (id, name), and the one picked.
    workspaces: Vec<(i64, String)>,
    workspace: Option<i64>,
    /// The address of a repository to clone, as typed; a clone under way says so.
    address: gpui::Entity<InputState>,
    cloning: bool,
}

/// The person's name and the file of their picture, as stored under `v5.me`.
pub fn me_of(v5: &Value) -> (String, Option<String>) {
    let name = v5["me"]["name"].as_str().unwrap_or_default().trim().to_string();
    (name, v5["me"]["picture"].as_str().filter(|path| !path.is_empty()).map(str::to_string))
}

/// The person's picture as made small (`attach::small`), by its file: a photo straight from a
/// camera is tens of megabytes as pixels, and the window keeps under 150 MiB at rest. `None`
/// beside a file is one that could not be read (gone, or no picture): their initial stands.
static PICTURE: std::sync::Mutex<Option<(String, Option<Arc<gpui::RenderImage>>)>> = std::sync::Mutex::new(None);

/// The side a picture is made small to: the largest it is drawn (Settings' 32 px) at twice the
/// pixels, for a screen scaled by two.
const PICTURE_SIDE: u32 = 64;

/// Makes the person's picture small off the window's thread when it is not the one held, and
/// draws the windows again with it.
pub fn picture(path: Option<String>, cx: &mut gpui::App) {
    let mut held = PICTURE.lock().unwrap();
    let Some(path) = path else {
        *held = None;
        return;
    };
    if held.as_ref().is_some_and(|(file, _)| *file == path) {
        return;
    }
    drop(held);
    let file = path.clone();
    cx.spawn(async move |cx| {
        let small = cx.background_executor().spawn(async move { crate::attach::small(std::path::Path::new(&file), PICTURE_SIDE) }).await;
        *PICTURE.lock().unwrap() = Some((path, small));
        cx.update(|cx| cx.refresh_windows());
    }).detach();
}

/// The person's picture, round, `size` across: their file made small, else their initial.
pub fn avatar(name: &str, picture: Option<&str>, size: f32) -> Div {
    let circle = div().size(px(size)).flex().flex_none().items_center().justify_center().rounded_full().overflow_hidden().bg(rgb(PRESSABLE));
    let small = picture.and_then(|path| PICTURE.lock().unwrap().as_ref().filter(|(held, _)| held == path).and_then(|(_, small)| small.clone()));
    match small {
        Some(small) => circle.child(gpui::img(gpui::ImageSource::Render(small)).size(px(size)).rounded_full().object_fit(gpui::ObjectFit::Cover)),
        None => {
            let initial = name.chars().next().map_or_else(|| "?".to_string(), |first| first.to_uppercase().collect());
            circle.text_size(px(size * 0.46)).font_weight(FontWeight::SEMIBOLD).text_color(rgb(INK)).child(SharedString::from(initial))
        }
    }
}

/// The accent stored, when it is one of the six.
pub fn accent_of(v5: &Value) -> u32 {
    let stored = v5["look"]["accent"].as_str().and_then(|hex| u32::from_str_radix(hex.trim_start_matches('#'), 16).ok());
    stored.filter(|hex| ACCENTS.contains(hex)).unwrap_or(ACCENTS[0])
}

/// The text size stored: 0 small, 1 normal, 2 large.
pub fn text_of(v5: &Value) -> usize {
    SIZES.iter().position(|size| v5["look"]["text"] == *size).unwrap_or(1)
}

/// Where in a list of names and what they are sent as the stored one is; the first when none is.
pub fn picked(list: &[(&str, Option<&str>)], stored: &Value) -> usize {
    list.iter().position(|(_, sent)| sent.is_some() && stored.as_str() == *sent).unwrap_or(0)
}

/// Where new chats work: `primary` when the person chose the project's own folder.
pub fn place_of(v5: &Value) -> &'static str {
    if v5["new"]["worktree"] == "primary" { "primary" } else { "new" }
}

fn label(text: &'static str) -> Div {
    div().pt(px(20.)).pb(px(4.)).text_size(px(12.)).text_color(rgb(INK3)).child(text)
}

/// One setting: what it is, a line about it when it needs one, and its control at the right.
fn row(title: impl Into<SharedString>, note: Option<String>, control: impl IntoElement) -> Div {
    div().w_full().min_h(px(44.)).py(px(8.)).flex().items_center().gap(px(24.))
        .child(div().flex_1().min_w_0().flex().flex_col().gap(px(2.))
            .child(div().text_size(px(13.)).font_weight(FontWeight::MEDIUM).child(title.into()))
            .children(note.map(|note| div().text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(note)))))
        .child(div().flex_none().child(control))
}

impl Settings {
    pub fn new(link: Arc<Link>, window: &mut Window, cx: &mut Context<Self>) -> Self {
        let name = cx.new(|cx| InputState::new(window, cx).placeholder("Your name"));
        let named = cx.subscribe_in(&name, window, |settings: &mut Settings, _, event: &InputEvent, window, cx| {
            if matches!(event, InputEvent::PressEnter { .. } | InputEvent::Blur) {
                settings.flush(window, cx);
            }
        });
        let address = cx.new(|cx| InputState::new(window, cx).placeholder("https://github.com/you/game.git"));
        let mut settings = Settings { link, v5: Value::Null, threads: 2, asks: Value::Null, models: Value::Null, claude: Value::Null, menu: None, section: Section::Look, error: None, read_failed: false, reading: false, stale: false, name, _named: named, read_once: false,
            projects: Vec::new(), kept: Vec::new(), removed: Vec::new(), projects_stale: true, sure: None,
            workspaces: Vec::new(), workspace: None, address, cloning: false };
        settings.read(window, cx);
        settings
    }

    /// The page is left: a name typed and not yet stored is.
    pub fn flush(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let typed = self.name.read(cx).value().trim().to_string();
        if self.read_once && self.v5["me"]["name"].as_str().unwrap_or_default() != typed {
            self.set("v5.me.name", json!(typed), window, cx);
        }
    }

    /// The engine said a setting changed.
    pub fn told(&mut self, cx: &mut Context<Self>) {
        self.stale = true;
        cx.notify();
    }

    /// A project or a folder of one changed: the Projects section is read again when shown.
    pub fn projects_told(&mut self, cx: &mut Context<Self>) {
        self.projects_stale = true;
        cx.notify();
    }

    fn read_projects(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        self.projects_stale = false;
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let got = cx.background_executor().spawn(async move {
                let list = link.call("project.list", json!({}))?;
                let projects: Vec<(i64, String, String)> = list["projects"].as_array().into_iter().flatten()
                    .filter_map(|p| Some((p["id"].as_i64()?, p["name"].as_str().unwrap_or_default().to_string(), p["path"].as_str().unwrap_or_default().to_string())))
                    .collect();
                let mut kept = Vec::new();
                for (id, _, root) in &projects {
                    if let Ok(list) = link.call("worktree.list", json!({"project_id": id, "include_dirty": true})) {
                        kept.extend(crate::kept::kept(*id, root, &list));
                    }
                }
                let removed = link.call("project.removed.list", json!({})).map(|list| crate::kept::removed(&list)).unwrap_or_default();
                let workspaces: Vec<(i64, String)> = link.call("workspace.list", json!({})).ok().into_iter()
                    .flat_map(|list| list["workspaces"].as_array().cloned().unwrap_or_default())
                    .filter_map(|ws| Some((ws["id"].as_i64()?, ws["name"].as_str().unwrap_or_default().to_string()))).collect();
                Ok::<_, crate::link::Refused>((projects, kept, removed, workspaces))
            }).await;
            this.update(cx, |settings, cx| {
                match got {
                    Ok((projects, kept, removed, workspaces)) => {
                        if settings.workspace.is_none_or(|id| !workspaces.iter().any(|(at, _)| *at == id)) {
                            settings.workspace = workspaces.first().map(|(id, _)| *id);
                        }
                        (settings.projects, settings.kept, settings.removed, settings.workspaces) = (projects, kept, removed, workspaces);
                    }
                    Err(refused) => settings.error = Some(refused.words()),
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Runs `op` for a row of the Projects section, and reads the section again.
    fn project_op(&mut self, op: &'static str, payload: Value, window: &mut Window, cx: &mut Context<Self>) {
        self.sure = None;
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call(op, payload) }).await;
            this.update(cx, |settings, cx| {
                (settings.error, settings.read_failed) = (got.err().map(|refused| refused.words()), false);
                settings.projects_told(cx);
            }).ok();
        }).detach();
    }

    /// Clones the repository whose address is typed into the workspace picked, as a new project.
    fn clone_repository(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let url = self.address.read(cx).value().trim().to_string();
        let Some(workspace) = self.workspace.filter(|_| !url.is_empty() && !self.cloning) else { return };
        self.cloning = true;
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call("project.clone", json!({"workspace_id": workspace, "url": url})) }).await;
            this.update_in(cx, |settings, window, cx| {
                settings.cloning = false;
                match got {
                    Ok(_) => {
                        settings.address.update(cx, |address, cx| address.set_value("", window, cx));
                        settings.error = None;
                    }
                    Err(refused) => settings.error = Some(refused.words()),
                }
                settings.read_failed = false;
                settings.projects_told(cx);
            }).ok();
        }).detach();
    }

    /// Escape: closes the list open, if one is.
    pub fn close(&mut self, cx: &mut Context<Self>) -> bool {
        let open = self.menu.take().is_some();
        if open {
            cx.notify();
        }
        open
    }

    /// Asks what removing a project takes with it, then waits for the second press.
    fn ask_remove(&mut self, id: i64, window: &mut Window, cx: &mut Context<Self>) {
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let preview = cx.background_executor().spawn(async move { link.call("project.remove.preview", json!({"project_id": id})) }).await;
            this.update(cx, |settings, cx| {
                // Refused, there is nothing to say yes to: a second press would remove it unseen.
                match preview {
                    Ok(preview) => settings.sure = Some((format!("remove:{id}"), crate::kept::removing(&preview))),
                    Err(refused) => settings.error = Some(refused.words()),
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Projects: each one with Remove (a second press removes it, its chats closed and their
    /// folders kept), the folders closed chats left with Remove, and removed projects to bring
    /// back.
    fn projects_section(&self, cx: &mut Context<Self>) -> Div {
        let home = std::env::var("HOME").ok();
        let sure = |key: &str| self.sure.as_ref().filter(|(at, _)| at == key).map(|(_, says)| says.clone());
        let mut section = div().w_full().flex().flex_col().child(label("Projects"));
        // A repository from its address, into a workspace: what v4's Clone did.
        if !self.workspaces.is_empty() {
            let named = self.workspaces.iter().find(|(id, _)| Some(*id) == self.workspace).map_or(String::new(), |(_, name)| name.clone());
            let mut field = div().w_full().flex().items_center().gap(px(8.)).child(div().flex_1().min_w_0().child(Input::new(&self.address)));
            if self.workspaces.len() > 1 {
                let picks: Vec<(i64, String)> = self.workspaces.clone();
                let mut keys = div().flex().flex_none().gap(px(4.));
                for (at, (id, name)) in picks.into_iter().enumerate() {
                    let on = Some(id) == self.workspace;
                    let pick = key(("into", at), name).when(on, |key| key.bg(rgb(crate::theme::SELECTED)));
                    keys = keys.child(pick.on_click(cx.listener(move |settings, _, _, cx| {
                        settings.workspace = Some(id);
                        cx.notify();
                    })));
                }
                field = field.child(keys);
            }
            let clone = if self.cloning { key("clone", "Cloning…") } else { key("clone", "Clone").on_click(cx.listener(|settings, _, window, cx| settings.clone_repository(window, cx))) };
            section = section.child(row("Clone a repository", Some(format!("Into {named}, as a new project. Paste its address.")), clone)).child(field);
        }
        for (at, (id, name, path)) in self.projects.iter().enumerate() {
            let id = *id;
            let asked = sure(&format!("remove:{id}"));
            let control = match asked {
                None => key(("remove", at), "Remove").on_click(cx.listener(move |settings, _, window, cx| settings.ask_remove(id, window, cx))),
                Some(_) => key(("remove", at), "Remove it").on_click(cx.listener(move |settings, _, window, cx| settings.project_op("project.remove", json!({"project_id": id, "force": true}), window, cx))),
            };
            section = section.child(row(name.clone(), Some(asked.unwrap_or_else(|| folder(path, home.as_deref()))), control));
        }
        section = section.child(label("Folders closed chats kept"));
        if self.kept.is_empty() {
            section = section.child(div().py(px(8.)).text_size(px(12.5)).text_color(rgb(INK3)).child("None: every folder a chat used went with it."));
        }
        for (at, kept) in self.kept.iter().enumerate() {
            let key_of = format!("kept:{}", kept.path);
            let (project, path, dirty) = (kept.project_id, kept.path.clone(), kept.dirty);
            let control = match sure(&key_of) {
                None => {
                    let says = if dirty { "Its changes not committed are lost with it. Press again to remove it." } else { "Press again to remove it; its branch stays." }.to_string();
                    key(("kept", at), "Remove").on_click(cx.listener(move |settings, _, _, cx| {
                        settings.sure = Some((key_of.clone(), says.clone()));
                        cx.notify();
                    }))
                }
                Some(_) => key(("kept", at), "Remove it").on_click(cx.listener(move |settings, _, window, cx| {
                    settings.project_op("worktree.remove", json!({"project_id": project, "path": path, "discard_changes": dirty}), window, cx)
                })),
            };
            let note = sure(&format!("kept:{}", kept.path)).unwrap_or_else(|| kept.says(home.as_deref()));
            section = section.child(row(kept.branch.clone(), Some(note), control));
        }
        if !self.removed.is_empty() {
            section = section.child(label("Removed"));
        }
        for (at, removed) in self.removed.iter().enumerate() {
            let (backup, id) = (removed.backup.clone(), removed.project_id);
            let control = key(("restore", at), "Bring back").on_click(cx.listener(move |settings, _, window, cx| {
                settings.project_op("project.restore", json!({"backup_path": backup, "project_id": id}), window, cx)
            }));
            section = section.child(row(removed.name.clone(), Some(format!("{}, removed {}", folder(&removed.path, home.as_deref()), removed.when.get(..10).unwrap_or(&removed.when))), control));
        }
        section
    }

    fn read(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        if self.reading {
            return;
        }
        (self.reading, self.stale) = (true, false);
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let got = cx.background_executor().spawn(async move {
                (link.call("settings.get", json!({"path": "v5"})), link.call("settings.get", json!({"path": "performance.gaming.threads"})),
                 link.call("thread.models", json!({})), link.call("provider.list", json!({})), link.call("settings.get", json!({"path": "guardrails.asks"})))
            }).await;
            this.update_in(cx, |settings, window, cx| {
                settings.reading = false;
                let (v5, threads, models, providers, asks) = got;
                // An engine from before it shows no row for it.
                settings.asks = asks.map(|asks| asks["value"].clone()).unwrap_or(Value::Null);
                match (v5, threads) {
                    (Ok(v5), Ok(threads)) => {
                        settings.v5 = v5["value"].clone();
                        if std::mem::take(&mut settings.read_failed) {
                            settings.error = None;
                        }
                        settings.read_once = true;
                        // What is being typed stays as typed.
                        let stored = settings.v5["me"]["name"].as_str().unwrap_or_default().to_string();
                        if !gpui::Focusable::focus_handle(settings.name.read(cx), cx).is_focused(window) {
                            settings.name.update(cx, |name, cx| name.set_value(stored, window, cx));
                        }
                        settings.threads = threads["value"].as_u64().unwrap_or(2);
                    }
                    (Err(refused), _) | (_, Err(refused)) => (settings.error, settings.read_failed) = (Some(refused.words()), true),
                }
                // An engine without them shows no section for them.
                settings.models = models.unwrap_or(Value::Null);
                settings.claude = providers.ok().and_then(|list| list["providers"].as_array().and_then(|all| all.iter().find(|p| p["provider"] == "claude").cloned())).unwrap_or(Value::Null);
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Stores one setting. It shows at once; a refusal is said and the stored value read back.
    fn set(&mut self, path: &'static str, value: Value, window: &mut Window, cx: &mut Context<Self>) {
        if let Some(under) = path.strip_prefix("v5.") {
            let mut at = &mut self.v5;
            for part in under.split('.') {
                if !at.is_object() {
                    *at = json!({});
                }
                at = &mut at[part];
            }
            *at = value.clone();
        } else if path == "guardrails.asks" {
            self.asks = value.clone();
        } else if path == "threads.local.idle_minutes" {
            if self.models.is_object() {
                self.models["idle_minutes"] = value.clone();
            }
        } else if let Some(threads) = value.as_u64() {
            self.threads = threads;
        }
        (self.menu, self.error) = (None, None);
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let answer = cx.background_executor().spawn(async move { link.call("settings.set", json!({"path": path, "value": value})) }).await;
            if let Err(refused) = answer {
                this.update(cx, |settings, cx| {
                    (settings.error, settings.read_failed) = (Some(Refused::words(&refused)), false);
                    settings.told(cx);
                }).ok();
            }
        }).detach();
        cx.notify();
    }

    fn on(&self, key: &str) -> bool {
        self.v5["tell"][key].as_bool().unwrap_or(true)
    }

    fn switch(&self, id: &'static str, path: &'static str, on: bool, cx: &mut Context<Self>) -> Switch {
        Switch::new(id).small().checked(on).on_click(cx.listener(move |settings, on: &bool, window, cx| settings.set(path, json!(*on), window, cx)))
    }

    /// A key that says what is chosen and opens the choices under it.
    fn chooser(&self, id: &'static str, which: Menu, chosen: String, choices: Vec<AnyElement>, cx: &mut Context<Self>) -> Div {
        let open = self.menu == Some(which);
        let card = open.then(|| {
            let card = div().occlude().mt(px(6.)).min_w(px(180.)).p(px(4.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col()
                .on_mouse_down_out(cx.listener(|settings, _, _, cx| {
                    settings.menu = None;
                    cx.notify();
                }))
                .children(choices);
            crate::theme::dropped("choices", card)
        });
        div().child(crate::theme::drops(key(id, chosen).child(icon("chevron-down", 12, INK3)), open, cx.listener(move |settings, open: &bool, _, cx| {
            settings.menu = if *open { None } else { Some(which) };
            cx.notify();
        }))).children(card)
    }

    fn choice(&self, id: impl Into<gpui::ElementId>, name: impl Into<SharedString>, on: bool, path: &'static str, value: Value, cx: &mut Context<Self>) -> AnyElement {
        div().id(id).h(px(30.)).px(px(10.)).flex().items_center().rounded(px(8.)).text_size(px(13.)).cursor_pointer()
            .text_color(rgb(if on { INK } else { INK2 })).when(on, |row| row.bg(rgb(SELECTED))).hover(|s| s.bg(rgb(HOVER)))
            .child(name.into())
            .on_click(cx.listener(move |settings, _, window, cx| settings.set(path, value.clone(), window, cx)))
            .into_any_element()
    }

    fn look(&self, cx: &mut Context<Self>) -> Div {
        let (accent, text) = (accent_of(&self.v5), text_of(&self.v5));
        let mut swatches = div().flex().items_center().gap(px(4.));
        for (at, hex) in ACCENTS.into_iter().enumerate() {
            // The one chosen wears a ring, so it reads without telling the colours apart.
            swatches = swatches.child(div().id(("accent", at)).size(px(28.)).flex().items_center().justify_center().rounded_full().cursor_pointer()
                .border_2().border_color(if hex == accent { rgb(INK2) } else { clear() }).tab_index(0).focus_visible(ring_in)
                .child(div().size(px(16.)).rounded_full().bg(rgb(hex)))
                .on_click(cx.listener(move |settings, _, window, cx| settings.set("v5.look.accent", json!(format!("#{hex:06X}")), window, cx))));
        }
        let mut sizes = div().p(px(3.)).rounded(px(10.)).bg(rgb(CARD)).flex().items_center().gap(px(2.));
        for (at, name) in ["Small", "Normal", "Large"].into_iter().enumerate() {
            let on = at == text;
            sizes = sizes.child(div().id(("size", at)).h(px(28.)).px(px(12.)).flex().items_center().rounded(px(7.)).text_size(px(13.)).cursor_pointer()
                .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
                .text_color(rgb(if on { INK } else { INK2 })).when(on, |seg| seg.bg(rgb(SELECTED)).font_weight(FontWeight::MEDIUM)).when(!on, |seg| seg.hover(|s| s.text_color(rgb(INK))))
                .child(name)
                .on_click(cx.listener(move |settings, _, window, cx| settings.set("v5.look.text", json!(SIZES[at]), window, cx))));
        }
        let (named, picture) = me_of(&self.v5);
        let pictured = picture.is_some();
        let picture_keys = div().flex().items_center().gap(px(8.))
            .child(avatar(&named, picture.as_deref(), 32.))
            .child(key("picture", if pictured { "Change" } else { "Choose a picture" }).on_click(cx.listener(|_, _, window, cx| {
                let asked = cx.prompt_for_paths(gpui::PathPromptOptions { files: true, directories: false, multiple: false, prompt: Some("Choose".into()) });
                cx.spawn_in(window, async move |this, cx| {
                    if let Ok(Ok(Some(paths))) = asked.await
                        && let Some(path) = paths.first().and_then(|path| path.to_str()).map(str::to_string)
                    {
                        this.update_in(cx, |settings, window, cx| settings.set("v5.me.picture", json!(path), window, cx)).ok();
                    }
                }).detach();
            })))
            .children(pictured.then(|| key("unpicture", "Remove").on_click(cx.listener(|settings, _, window, cx| settings.set("v5.me.picture", Value::Null, window, cx)))));
        div().w_full().flex().flex_col()
            .child(row("Your name", Some("Shown at the foot of the side list.".into()),
                div().w(px(220.)).h(px(32.)).px(px(4.)).flex().items_center().rounded(px(8.)).bg(rgb(CARD)).text_size(px(13.))
                    .child(Input::new(&self.name).appearance(false).context_menu(crate::fields::menu(&self.name)))))
            .child(row("Picture", Some("Your initial, until you choose one.".into()), picture_keys))
            .child(row("Accent", Some("Marks what needs you, and nothing else.".into()), swatches))
            .child(row("Text size", Some("Chats, files and the terminal.".into()), sizes))
    }

    fn tell(&self, cx: &mut Context<Self>) -> Div {
        div().w_full().flex().flex_col()
            .child(row("A chat needs me", Some("A permission, a question or a choice.".into()), self.switch("needs", "v5.tell.needs", self.on("needs"), cx)))
            .child(row("A chat is done", Some("Its turn is over. Nothing is said while this window is in front.".into()), self.switch("done", "v5.tell.done", self.on("done"), cx)))
            .child(row("While I play", Some("Hold everything until the game closes, then say it once.".into()), self.switch("hold", "v5.tell.hold", self.on("hold"), cx)))
    }

    fn new_chats(&self, cx: &mut Context<Self>) -> Div {
        // A stored model Claude Code no longer offers is the person's default.
        let (model, effort) = (crate::chat::chosen(self.v5["new"]["model"].as_str()), picked(EFFORTS, &self.v5["new"]["effort"]));
        let mine = crate::chat::default_model();
        let named = |name: String, sent: &Option<String>| match (sent, &mine) {
            (None, Some(mine)) => format!("{name} ({mine})"),
            _ => name,
        };
        let choices = crate::chat::choices();
        let name = choices.iter().find(|(_, sent)| *sent == model).map_or_else(|| choices[0].0.clone(), |(name, sent)| named(name.clone(), sent));
        let chosen = match EFFORTS[effort] {
            (_, None) => name,
            (effort, _) if model.is_none() && mine.is_none() => format!("{effort} effort"),
            (effort, _) => format!("{} \u{b7} {effort}", model.as_deref().map_or_else(|| mine.clone().unwrap_or_default(), crate::chat::model_name)),
        };
        let takes = crate::chat::efforts_for(model.as_deref());
        let mut models: Vec<AnyElement> = choices.into_iter().enumerate().map(|(at, (name, sent))| {
            let on = sent == model;
            self.choice(("model", at), named(name, &sent), on, "v5.new.model", json!(sent), cx)
        }).collect();
        models.push(div().px(px(10.)).pt(px(10.)).pb(px(4.)).text_size(px(11.5)).font_weight(FontWeight::MEDIUM).text_color(rgb(INK3)).child("Effort").into_any_element());
        models.extend(EFFORTS.iter().enumerate().filter(|(_, one)| takes.contains(one)).map(|(at, (name, sent))| self.choice(("effort", at), *name, at == effort, "v5.new.effort", json!(sent), cx)));

        let place = place_of(&self.v5);
        let places = PLACES.iter().enumerate().map(|(at, (name, sent))| self.choice(("place", at), *name, *sent == place, "v5.new.worktree", json!(sent), cx)).collect();
        let place_name = PLACES.iter().find(|(_, sent)| *sent == place).map_or(PLACES[0].0, |(name, _)| name);

        // As many as the machine has, in steps a person would pick.
        let all = std::thread::available_parallelism().map_or(1, |threads| threads.get() as u64);
        let said = |threads: u64| if threads == 1 { "1 thread".to_string() } else { format!("{threads} threads") };
        let steps = [1, 2, 4, 6, 8, 12, 16].into_iter().filter(|threads| *threads <= all).chain((!matches!(self.threads, 1 | 2 | 4 | 6 | 8 | 12 | 16)).then_some(self.threads));
        let threads = steps.map(|threads| self.choice(("threads", threads), said(threads), threads == self.threads, "performance.gaming.threads", json!(threads), cx)).collect();

        let asks = self.asks.is_string().then(|| {
            let at = asks_of(&self.asks);
            let choices = ASKS.iter().enumerate().map(|(one, (name, sent, _))| self.choice(("asks", one), *name, one == at, "guardrails.asks", json!(sent), cx)).collect();
            row("Before agents act", Some(format!("{} A project can choose otherwise on its page.", ASKS[at].2)), self.chooser("asks", Menu::Asks, ASKS[at].0.to_string(), choices, cx))
        });

        div().w_full().flex().flex_col()
            .child(row("Model", None, self.chooser("model", Menu::Model, chosen, models, cx)))
            .child(row("Where code work happens", Some("A worktree keeps each chat's changes apart.".into()), self.chooser("place", Menu::Place, place_name.to_string(), places, cx)))
            .children(asks)
            .child(row("Agents use while I play", Some(format!("Of {all} processor threads.")), self.chooser("threads", Menu::Threads, said(self.threads), threads, cx)))
    }
}

/// A file's size as a person says it: "4.3 GB", "640 MB".
pub fn size(bytes: u64) -> String {
    if bytes >= 1_000_000_000 { format!("{:.1} GB", bytes as f64 / 1e9) } else { format!("{} MB", bytes.div_ceil(1_000_000)) }
}

/// A folder as it is written, the home folder as `~`.
pub fn folder(path: &str, home: Option<&str>) -> String {
    match home.filter(|home| !home.is_empty()).and_then(|home| path.strip_prefix(home)) {
        Some(rest) if rest.is_empty() || rest.starts_with('/') => format!("~{rest}"),
        _ => path.to_string(),
    }
}

/// How long an unused model is kept: "15 minutes", "1 hour", "Never".
pub fn idle(minutes: u64) -> String {
    match minutes {
        0 => "Never".to_string(),
        1 => "1 minute".to_string(),
        60 => "1 hour".to_string(),
        minutes => format!("{minutes} minutes"),
    }
}

/// The line under a model of this PC whose file is here: its size and whether it holds the card.
pub fn model_note(model: &Value, running: Option<&str>, ready: bool) -> String {
    let file = model["bytes"].as_u64().map_or_else(|| "Its file is here".to_string(), |bytes| format!("{} file", size(bytes)));
    match (running.is_some() && running == model["id"].as_str(), ready) {
        (true, true) => format!("{file}. Loaded: it holds the graphics card."),
        (true, false) => format!("{file}. Loading."),
        (false, _) => format!("{file}. Not loaded."),
    }
}

/// One line for the models whose file is not here: what each is called and where its file goes.
pub fn missing(models: &[Value], dir: &str) -> Option<String> {
    let named: Vec<String> = models.iter().filter(|model| model["present"] != true)
        .map(|model| format!("{} ({})", model["name"].as_str().unwrap_or_default(), model["file"].as_str().unwrap_or_default())).collect();
    let all = named.len() == models.len();
    let list = match named.as_slice() {
        [] => return None,
        [one] => one.clone(),
        [most @ .., last] => format!("{} and {last}", most.join(", ")),
    };
    Some(if all { format!("No model's file is in {dir}. It can run {list}.") } else { format!("Also runs {list}, once the file is in {dir}.") })
}

impl Settings {
    /// Stops the model the PC runs, which gives the graphics card back.
    fn unload(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let answer = cx.background_executor().spawn(async move { link.call("thread.pick", json!({})) }).await;
            this.update(cx, |settings, cx| {
                (settings.error, settings.read_failed) = (answer.err().map(|refused| refused.words()), false);
                settings.told(cx);
            }).ok();
        }).detach();
    }

    /// What answers a chat: Claude Code as it is installed, and the models of this PC.
    fn answers(&self, cx: &mut Context<Self>) -> Div {
        let mut section = div().w_full().flex().flex_col();
        if self.claude.is_object() {
            let note = match (self.claude["installed"] == true, self.claude["version"].as_str(), self.claude["signed_in_as"].as_str()) {
                (false, ..) => "Not found on this PC.".to_string(),
                (_, version, Some(who)) => format!("{}Signed in as {who}. Relay never sees the login.", version.map(|v| format!("Version {v}. ")).unwrap_or_default()),
                (_, version, None) => format!("{}You sign in there; Relay never sees the login.", version.map(|v| format!("Version {v}. ")).unwrap_or_default()),
            };
            section = section.child(label("Claude")).child(row("Claude Code", Some(note), div()));
        }
        let Some(models) = self.models["models"].as_array() else { return section };
        let home = std::env::var("HOME").ok();
        let dir = folder(self.models["dir"].as_str().unwrap_or("the models folder"), home.as_deref());
        let (running, ready) = (self.models["running"].as_str(), self.models["ready"] == true);
        section = section.child(label("Models on this PC"))
            .children(self.models["server_error"].as_str().map(|error| div().py(px(4.)).text_size(px(12.)).text_color(rgb(HELD)).child(SharedString::from(error.to_string()))));
        for (at, model) in models.iter().enumerate().filter(|(_, model)| model["present"] == true) {
            let loaded = running.is_some() && running == model["id"].as_str();
            let control = div().when(loaded, |control| control.child(key(("unload", at), "Unload").on_click(cx.listener(|settings, _, window, cx| settings.unload(window, cx)))));
            section = section.child(row(model["name"].as_str().unwrap_or_default().to_string(), Some(model_note(model, running, ready)), control));
        }
        if models.iter().any(|model| model["present"] == true) {
            let kept = self.models["idle_minutes"].as_u64().unwrap_or(15);
            let choices = IDLE.into_iter().chain((!IDLE.contains(&kept)).then_some(kept))
                .map(|minutes| self.choice(("idle", minutes), idle(minutes), minutes == kept, "threads.local.idle_minutes", json!(minutes), cx)).collect();
            section = section.child(row("Unload a model after", Some("Unused this long, it gives the graphics card back. It loads again with your next message.".into()), self.chooser("idle", Menu::Idle, idle(kept), choices, cx)));
        }
        section.children(missing(models, &dir).map(|line| div().py(px(8.)).text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(line))))
    }
}

impl Settings {
    /// Claude Code and the models of this PC are there to set only when the engine says so.
    fn has_answers(&self) -> bool {
        self.claude.is_object() || self.models["models"].is_array()
    }
}

impl Render for Settings {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        if self.stale {
            self.read(window, cx);
        }
        if self.section == Section::Projects && self.projects_stale {
            self.read_projects(window, cx);
        }
        let answers = self.has_answers();
        let section = if self.section == Section::Answers && !answers { Section::Look } else { self.section };
        let mut bar = switch_bar();
        for (at, (which, name)) in [(Section::Look, "Look"), (Section::Told, "Being told"), (Section::New, "New chats"), (Section::Answers, "Models"), (Section::Projects, "Projects")].into_iter().enumerate() {
            if which == Section::Answers && !answers {
                continue;
            }
            bar = bar.child(switch_tab(("section", at), name, which == section).on_click(cx.listener(move |settings, _, _, cx| {
                (settings.section, settings.menu) = (which, None);
                cx.notify();
            })));
        }
        let head = div().w_full().flex().items_center().gap(px(12.))
            .child(div().flex_1().text_size(px(22.)).font_weight(FontWeight::SEMIBOLD).child("Settings"))
            .child(bar);
        let body = match section {
            Section::Look => self.look(cx),
            Section::Told => self.tell(cx),
            Section::New => self.new_chats(cx),
            Section::Answers => self.answers(cx),
            Section::Projects => self.projects_section(cx),
        };
        div().id("settings").size_full().overflow_y_scrollbar().p(px(36.)).flex().flex_col().gap(px(24.))
            .child(head)
            .children(self.error.clone().map(|error| div().w_full().text_size(px(12.5)).text_color(rgb(HELD)).child(SharedString::from(error))))
            .child(body)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_person_is_their_name_trimmed_and_a_picture_only_when_one_is_named() {
        assert_eq!(me_of(&Value::Null), (String::new(), None));
        assert_eq!(me_of(&json!({"me": {"name": "  antho ", "picture": ""}})), ("antho".to_string(), None));
        assert_eq!(me_of(&json!({"me": {"picture": "/home/a/me.png"}})), (String::new(), Some("/home/a/me.png".to_string())));
    }

    #[test]
    fn what_is_not_stored_reads_as_its_default() {
        let none = Value::Null;
        assert_eq!((accent_of(&none), text_of(&none), place_of(&none)), (ACCENTS[0], 1, "new"));
        assert_eq!(picked(EFFORTS, &none["new"]["effort"]), 0);
        let set = json!({"look": {"accent": "#6CB6FF", "text": "large"}, "new": {"model": "opus", "effort": "high", "worktree": "primary"}});
        assert_eq!((accent_of(&set), text_of(&set), place_of(&set)), (0x6CB6FF, 2, "primary"));
        assert_eq!(EFFORTS[picked(EFFORTS, &set["new"]["effort"])].0, "High");
        // A colour that is not one of the six, typed into the store by hand, is not drawn.
        assert_eq!(accent_of(&json!({"look": {"accent": "#FF00FF"}})), ACCENTS[0]);
    }

    #[test]
    fn a_model_of_this_pc_says_its_size_and_whether_it_holds_the_card() {
        let here = json!({"id": "qwen35-4b", "name": "Qwen3.5 4B", "file": "Qwen3.5-4B-Q8_0.gguf", "present": true, "bytes": 4_280_000_000u64});
        assert_eq!(model_note(&here, None, false), "4.3 GB file. Not loaded.");
        assert_eq!(model_note(&here, Some("qwen35-4b"), false), "4.3 GB file. Loading.");
        assert_eq!(model_note(&here, Some("qwen35-4b"), true), "4.3 GB file. Loaded: it holds the graphics card.");
        // Another model loaded says nothing of this one.
        assert_eq!(model_note(&here, Some("qwen35-9b"), true), "4.3 GB file. Not loaded.");
        // The ones whose file is not here are one line, not a row each.
        let nine = json!({"id": "qwen35-9b", "name": "Qwen3.5 9B", "file": "Qwen3.5-9B-Q5_K_M.gguf", "present": false});
        assert_eq!(missing(&[here.clone(), nine.clone()], "~/models").unwrap(), "Also runs Qwen3.5 9B (Qwen3.5-9B-Q5_K_M.gguf), once the file is in ~/models.");
        assert_eq!(missing(std::slice::from_ref(&nine), "~/models").unwrap(), "No model's file is in ~/models. It can run Qwen3.5 9B (Qwen3.5-9B-Q5_K_M.gguf).");
        assert_eq!(missing(&[here], "~/models"), None);
        assert_eq!((size(640_000_001), size(6_400_000_000)), ("641 MB".to_string(), "6.4 GB".to_string()));
        assert_eq!((folder("/home/sam/models", Some("/home/sam")), folder("/home/samuel/models", Some("/home/sam")), folder("/mnt/models", None)),
            ("~/models".to_string(), "/home/samuel/models".to_string(), "/mnt/models".to_string()));
        assert_eq!([idle(0), idle(15), idle(60)], ["Never", "15 minutes", "1 hour"]);
    }
}

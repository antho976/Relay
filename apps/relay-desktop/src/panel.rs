//! The panel beside a chat: what the chat's work looks like from outside it. Its strip offers
//! the tabs the person keeps there and the pages they made of several tabs shown together
//! (`pages`). A tab is made the first time it is shown and the panel is dropped when it is
//! closed, so a closed panel holds nothing and asks the engine nothing.
use crate::agents::Agents;
use crate::changes::Changes;
use crate::design::Design;
use crate::files::Files;
use crate::icons::icon;
use crate::link::Link;
use crate::pages::{Key, LEAST, Layout, TABS, Tab};
use crate::mirror::Phone;
use crate::terminal::{Apart, Own, Terminal, corner};
use crate::theme::*;
use crate::viewport::Viewport;
use gpui::{
    AnyElement, AnyView, AnyWindowHandle, App, Context, Div, DragMoveEvent, Entity, FontWeight, MouseButton, SharedString, Stateful, StyleRefinement, Subscription,
    TextRun, Window, canvas, div, prelude::*, px, rgb,
};
use gpui_component::input::{Input, InputEvent, InputState};
use relay_bus::ops::chat::ChatView;
use relay_bus::ops::git::WorkOut;
use serde_json::{Value, json};
use std::cell::Cell;
use std::collections::HashMap;
use std::rc::Rc;
use std::sync::Arc;

/// A section's name, with what it comes to at the right.
pub fn heading(label: &'static str, right: impl Into<SharedString>) -> Div {
    div().w_full().h(px(34.)).pt(px(8.)).flex().items_center().gap(px(8.)).text_size(px(12.)).text_color(rgb(INK3))
        .child(div().flex_1().child(label))
        .child(div().flex_none().font_family(MONO).text_size(px(11.5)).child(right.into()))
}

/// A section's name in small uppercase, in the muted ink, and what it comes to after it as
/// typed: `caps("This chat", " · 14 m")`.
pub fn caps(label: &str, rest: &str) -> Div {
    div().w_full().h(px(30.)).pt(px(8.)).flex().items_center().text_size(caps_size()).text_color(rgb(INK3)).child(SharedString::from(format!("{}{rest}", label.to_uppercase())))
}

/// A thin rule between two sections.
pub fn rule() -> Div {
    div().w_full().h(px(1.)).my(px(10.)).bg(edge())
}

/// A line that says a section is empty.
pub fn quiet(text: impl Into<SharedString>) -> Div {
    div().w_full().py(px(3.)).text_size(px(12.5)).text_color(rgb(INK3)).child(text.into())
}

/// The person's layout of the panel (`pages::Layout`), as last read from `v5.panel` or changed
/// by a panel: one for the window, which the panel draws from and hears change.
#[derive(Default)]
pub struct Laid(pub Layout);

impl gpui::Global for Laid {}

fn layout(cx: &App) -> &Layout {
    static NONE: Layout = Layout { hidden: Vec::new(), pages: Vec::new() };
    cx.try_global::<Laid>().map_or(&NONE, |laid| &laid.0)
}

/// Where `tab` is shown when the panel opens for it, from `shown`: `Layout::place`.
pub fn placed(shown: Key, tab: Tab, cx: &App) -> Key {
    layout(cx).place(shown, tab)
}

/// The layout read from the engine's settings: the panel hears it when it differs.
pub fn read(v5: &Value, cx: &mut App) {
    let read = crate::pages::read(v5);
    if cx.try_global::<Laid>().is_none_or(|laid| laid.0 != read) {
        cx.set_global(Laid(read));
    }
}

/// What the panel last read of a chat: a chat gone back to shows it at once, and what it is now
/// when that is read.
#[derive(Default)]
struct Known {
    /// Whether the Design plugin is on, by project.
    draws: HashMap<i64, bool>,
    /// What each chat changed and whether it drew, the last looked at last.
    chats: Vec<(String, Option<Arc<WorkOut>>, bool)>,
}

impl gpui::Global for Known {}

/// The most chats [`Known`] keeps.
const KNOWN: usize = 8;

/// `session`'s changes as last read, for the next time its panel opens.
pub fn learn(session: &str, work: &Arc<WorkOut>, cx: &mut App) {
    if let Some(chat) = cx.default_global::<Known>().chats.iter_mut().find(|chat| chat.0 == session) {
        chat.1 = Some(work.clone());
    }
}

/// The room between two of a page's tabs, which a drag moves.
const LINE: f32 = 9.;

/// The list open over the strip: from its `+`, for what is in view; or from a key's right press,
/// for that key.
#[derive(Clone, Copy, PartialEq)]
enum Menu {
    Here,
    On(Key),
}

/// A tab's key dragged onto another's, to put the two on a page, or onto a page's, to add it there.
#[derive(Clone)]
struct Moved(Tab);

impl Render for Moved {
    fn render(&mut self, _: &mut Window, _: &mut Context<Self>) -> impl IntoElement {
        div().h(px(28.)).px(px(9.)).flex().items_center().gap(px(7.)).rounded(px(8.)).bg(rgb(SELECTED)).border_1().border_color(edge2())
            .text_size(px(13.)).font_weight(FontWeight::MEDIUM).text_color(rgb(INK)).child(icon(self.0.glyph(), 16, INK3)).child(self.0.name())
    }
}

/// The line between two of a page's tabs, held: the page, the line's place among the tabs drawn
/// (`present`), and whether they are one over the other. The line itself shows where it is, so
/// what is dragged draws nothing.
#[derive(Clone)]
struct Split {
    page: u64,
    at: usize,
    present: Vec<Tab>,
    stacked: bool,
}

impl Render for Split {
    fn render(&mut self, _: &mut Window, _: &mut Context<Self>) -> impl IntoElement {
        div()
    }
}

pub struct Panel {
    link: Arc<Link>,
    chat: ChatView,
    /// The name of the chat's project.
    project: String,
    /// The chat works in a folder of the person's: one with no folder has no changes, files or
    /// terminal to show.
    folder: bool,
    /// What is in view: a tab alone, or one of the person's pages.
    shown: Key,
    /// What the person chose, or the chat's agent asked for: what the next chat's panel opens
    /// on. One this chat has nothing on is passed over for this chat alone.
    chosen: Key,
    /// Whether `shown` is final for this chat. Changes and Design can have nothing for a chat, so
    /// what holds them is checked first, and until then nothing of it is drawn.
    settled: bool,
    /// `shown` was picked from what the chat had when it was last looked at (`Known`), and nobody
    /// chose since: what it has now may pick another.
    guessed: bool,
    /// The Design plugin is on for the chat's project: `None` until the engine has said.
    draws: Option<bool>,
    /// What the chat changed (`git.work`), read to settle the tab, while it settles: the
    /// Changes tab made then starts from it rather than ask again, unless the folder changed
    /// while it was read (`moved`).
    work: Option<Arc<WorkOut>>,
    moved: bool,
    design: Option<Entity<Design>>,
    viewport: Option<Entity<Viewport>>,
    /// The agent showed something in 3D while the Viewport was not in view.
    unseen: bool,
    changes: Option<Entity<Changes>>,
    agents: Option<Entity<Agents>>,
    files: Option<Entity<Files>>,
    terminal: Option<Entity<Terminal>>,
    /// Only while a page that holds it is shown: left, it is dropped, and its mirror stops with it.
    phone: Option<Entity<Phone>>,
    menu: Option<Menu>,
    /// A page being named: its key in the strip is this field until Enter, Esc or a press elsewhere.
    naming: Option<(u64, Entity<InputState>, Subscription)>,
    /// A line of the page in view was dragged: the layout is stored when it is let go.
    resized: bool,
    /// The strip's width as last drawn: when its keys do not all fit, those not in view are
    /// their icons alone.
    width: Rc<Cell<f32>>,
    /// Hears a terminal or the design leave for a window of its own and come back, and the
    /// person's layout change.
    _heard: [Subscription; 4],
}

impl Panel {
    pub fn new(link: Arc<Link>, chat: ChatView, project: String, folder: bool, key: Key, cx: &mut Context<Self>) -> Self {
        let heard = [
            cx.observe_global::<Apart>(|panel, cx| if panel.settled { panel.reveal(panel.shown, cx) }),
            cx.observe_global::<crate::design::Apart>(|_, cx| cx.notify()),
            cx.observe_global::<crate::viewport::Apart>(|_, cx| cx.notify()),
            cx.observe_global::<Laid>(|panel, cx| panel.laid(cx)),
        ];
        let mut panel = Panel {
            link, chat, project, folder, shown: key, chosen: key, settled: false, guessed: false, draws: None, work: None, moved: false,
            design: None, viewport: None, unseen: false, changes: None, agents: None, files: None, terminal: None, phone: None, menu: None, naming: None, resized: false, width: Rc::default(), _heard: heard,
        };
        // A key this chat can have none of (a page gone, Files in a chat with no folder) is Agents here.
        let tabs = layout(cx).tabs(key);
        if !tabs.iter().any(|tab| panel.could(*tab)) {
            panel.shown = Key::Tab(Tab::Agents);
        }
        let known = cx.try_global::<Known>().and_then(|known| {
            let (_, work, drew) = known.chats.iter().find(|chat| chat.0 == panel.chat.session)?;
            Some((*known.draws.get(&panel.chat.project_id)?, work.clone(), *drew))
        });
        panel.settled = !layout(cx).tabs(panel.shown).iter().any(|tab| matches!(tab, Tab::Changes | Tab::Design));
        if panel.settled {
            panel.reveal(panel.shown, cx);
        } else if let Some((draws, work, drew)) = known.filter(|(_, work, _)| work.is_some() || !folder) {
            (panel.draws, panel.settled, panel.guessed) = (Some(draws), true, true);
            let key = panel.pick(work.as_deref().is_some_and(changed), drew, cx);
            panel.work = work;
            panel.reveal(key, cx);
            panel.work = None;
        }
        panel.plugins(cx);
        panel
    }

    /// Asks whether the Design plugin is on for the chat's project: its tab is there when it is.
    /// A panel whose tab is not settled yet also asks what the chat changed and drew, and settles
    /// on what it opens on.
    fn plugins(&mut self, cx: &mut Context<Self>) {
        let settle = !self.settled || self.guessed;
        // Side by side: the longest of them is what the panel waits for, not their sum.
        let run = cx.background_executor().clone();
        let ask = (self.link.clone(), self.chat.clone());
        let on = run.spawn({
            let (link, chat) = ask.clone();
            async move {
                link.call("plugin.list", json!({})).ok().map(|listed| listed["plugins"].as_array().into_iter().flatten()
                    .any(|plugin| plugin["id"] == "design" && plugin["enabled_in"].as_array().is_some_and(|projects| projects.iter().any(|id| id.as_i64() == Some(chat.project_id)))))
            }
        });
        let work = (settle && self.folder).then(|| run.spawn({
            let (link, chat) = ask.clone();
            async move { chat_work(&link, &chat).map(Arc::new) }
        }));
        let drew = (settle && self.draws != Some(false)).then(|| run.spawn({
            let (link, chat) = ask;
            async move { chat_drew(&link, &chat) }
        }));
        cx.spawn(async move |this, cx| {
            let on = on.await;
            let work = match work {
                Some(work) => work.await,
                None => None,
            };
            let drew = match drew {
                Some(drew) => drew.await && on == Some(true),
                None => false,
            };
            this.update(cx, |panel, cx| {
                if let Some(on) = on {
                    panel.draws = Some(on);
                    if !on {
                        panel.design = None;
                    }
                }
                if settle {
                    panel.known(on, work.clone(), drew, cx);
                }
                let has = work.as_deref().is_some_and(changed);
                if !panel.settled {
                    panel.settled = true;
                    let key = panel.pick(has, drew, cx);
                    panel.work = work.filter(|_| !panel.moved);
                    panel.reveal(key, cx);
                    panel.work = None;
                } else {
                    if panel.guessed {
                        panel.guessed = false;
                        // Changes shows what the chat had before: this is what it has.
                        if let Some(changes) = &panel.changes {
                            changes.update(cx, |changes, cx| changes.brought(work, cx));
                        }
                        let key = panel.pick(has, drew, cx);
                        if key != panel.shown {
                            panel.reveal(key, cx);
                        }
                    }
                    if panel.draws == Some(false) && panel.shown == Key::Tab(Tab::Design) {
                        let key = panel.fallback(cx);
                        panel.reveal(key, cx);
                    }
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Keeps what was read of the chat for the next time its panel opens.
    fn known(&self, draws: Option<bool>, work: Option<Arc<WorkOut>>, drew: bool, cx: &mut App) {
        let known = cx.default_global::<Known>();
        known.draws.extend(draws.map(|on| (self.chat.project_id, on)));
        known.chats.retain(|chat| chat.0 != self.chat.session);
        known.chats.push((self.chat.session.clone(), work, drew));
        if known.chats.len() > KNOWN {
            known.chats.remove(0);
        }
    }

    /// What a chat's panel opens on (`Layout::pick`): what was chosen when this chat has
    /// something on it, else Changes or Design when it does, else Agents, which always has the
    /// chat's own agent to show.
    fn pick(&self, changed: bool, drew: bool, cx: &App) -> Key {
        let holds = |tab: Tab| match tab {
            Tab::Changes => self.folder && changed,
            Tab::Design => self.draws == Some(true) && drew,
            other => self.has(other),
        };
        layout(cx).pick(self.chosen, holds)
    }

    /// Whether `tab` is one this chat has. Another kind of tab says here which chats have it.
    fn has(&self, tab: Tab) -> bool {
        match tab {
            Tab::Design => self.draws == Some(true),
            Tab::Agents | Tab::Phone => true,
            Tab::Changes | Tab::Files | Tab::Terminal | Tab::Viewport => self.folder,
        }
    }

    /// Whether `tab` may be one this chat has: Design, until the engine said.
    fn could(&self, tab: Tab) -> bool {
        (tab == Tab::Design && self.draws.is_none()) || self.has(tab)
    }

    /// What shows when what was in view can no longer be: Agents, unless the person hid it, else
    /// the strip's first.
    fn fallback(&self, cx: &App) -> Key {
        let layout = layout(cx);
        let agents = Key::Tab(Tab::Agents);
        if !layout.hidden(Tab::Agents) {
            return agents;
        }
        layout.strip(|tab| self.has(tab), agents).into_iter().find(|key| *key != agents).unwrap_or(agents)
    }

    /// What the person chose: what the next chat's panel opens on.
    pub fn chosen(&self) -> Key {
        self.chosen
    }

    /// Shows a design of the chat's project on the Design tab, at a layer of it when one is
    /// named: the Library's tile, or what the chat's agent pointed at (`chat.show`).
    pub fn design(&mut self, id: i64, layer: Option<String>, cx: &mut Context<Self>) {
        match &self.design {
            Some(design) => design.update(cx, |design, cx| design.go(id, layer, cx)),
            None => match crate::design::Apart::design(&self.chat.session, cx) {
                Some(design) => {
                    design.update(cx, |design, cx| design.go(id, layer, cx));
                    self.design = Some(design);
                }
                None => {
                    let (link, chat) = (self.link.clone(), self.chat.clone());
                    self.design = Some(cx.new(|cx| Design::new(link, &chat, Some((id, layer)), cx)));
                }
            },
        }
        self.bring(Tab::Design, cx);
    }

    /// Opens what the chat's agent pointed at (`chat.show`): a file in Files, or a file's
    /// changes in Changes.
    pub fn open(&mut self, change: bool, path: String, window: &mut Window, cx: &mut Context<Self>) {
        if !self.folder {
            return;
        }
        self.bring(if change { Tab::Changes } else { Tab::Files }, cx);
        if change {
            // No file named: all of them.
            if let Some(changes) = self.changes.as_ref().filter(|_| !path.is_empty()) {
                changes.update(cx, |changes, cx| changes.show(path, cx));
            }
        } else if let Some(files) = &self.files {
            files.update(cx, |files, cx| files.show(path, window, cx));
        }
    }

    /// Shows `tab` where it is (`Layout::place`): on the page in view when it is there.
    fn bring(&mut self, tab: Tab, cx: &mut Context<Self>) {
        let key = layout(cx).place(self.shown, tab);
        self.show(key, cx);
    }

    /// Shows `key` as the person or the chat's agent asked for it: the next chat's panel opens
    /// on it, unless it is a tab the person hid.
    fn show(&mut self, key: Key, cx: &mut Context<Self>) {
        if !matches!(key, Key::Tab(tab) if layout(cx).hidden(tab)) {
            self.chosen = key;
        }
        (self.settled, self.guessed) = (true, self.guessed && key == self.shown);
        self.reveal(key, cx);
    }

    /// Makes `key` the one shown, the bodies of its tabs made when first shown.
    fn reveal(&mut self, key: Key, cx: &mut Context<Self>) {
        self.shown = key;
        self.unseen &= !layout(cx).tabs(key).contains(&Tab::Viewport);
        // The phone is mirrored only while it is in view: the other tabs keep what they hold.
        if !layout(cx).tabs(key).contains(&Tab::Phone) {
            self.phone = None;
        }
        // A model is held, and drawn, only for who looks: one in a window of its own is.
        if let Some(viewport) = self.viewport.as_ref().filter(|_| !layout(cx).tabs(key).contains(&Tab::Viewport) && crate::viewport::Apart::window(&self.chat.session, cx).is_none()) {
            viewport.update(cx, |viewport, cx| viewport.away(cx));
        }
        for tab in layout(cx).tabs(key) {
            if self.could(tab) {
                self.make(tab, cx);
            }
        }
        cx.notify();
    }

    /// Makes `tab`'s body, unless it is made. Another kind of tab makes its own here.
    fn make(&mut self, tab: Tab, cx: &mut Context<Self>) {
        let (link, chat) = (self.link.clone(), self.chat.clone());
        match tab {
            Tab::Design => {
                // One in a window of its own is the chat's design still.
                if self.design.is_none() {
                    self.design = Some(crate::design::Apart::design(&chat.session, cx).unwrap_or_else(|| cx.new(|cx| Design::new(link, &chat, None, cx))));
                }
            }
            Tab::Viewport => {
                if self.viewport.is_none() {
                    self.viewport = Some(crate::viewport::Apart::viewport(&chat.session, cx).unwrap_or_else(|| cx.new(|cx| Viewport::new(link, &chat, cx))));
                }
            }
            Tab::Changes => {
                if self.changes.is_none() {
                    let (work, more) = (self.work.take(), self.guessed);
                    self.changes = Some(cx.new(|cx| Changes::new(link, &chat, work, more, cx)));
                }
            }
            Tab::Agents => {
                if self.agents.is_none() {
                    let project = self.folder.then(|| self.project.clone());
                    self.agents = Some(cx.new(|cx| Agents::new(link, &chat, project.as_deref(), cx)));
                }
            }
            Tab::Files => {
                if self.files.is_none() {
                    let project = self.project.clone();
                    self.files = Some(cx.new(|cx| Files::new(link, &chat, &project, cx)));
                }
            }
            Tab::Terminal => {
                if self.terminal.is_none() && Apart::window(&chat.session, cx).is_none() {
                    self.terminal = Some(cx.new(|cx| Terminal::new(link, &chat, cx)));
                }
            }
            Tab::Phone => {
                if self.phone.is_none() {
                    self.phone = Some(cx.new(|cx| Phone::new(link, cx)));
                }
            }
        }
    }

    /// `tab`'s body, once made. Another kind of tab gives its own here.
    fn view(&self, tab: Tab) -> Option<AnyView> {
        match tab {
            Tab::Design => self.design.clone().map(AnyView::from),
            Tab::Viewport => self.viewport.clone().map(AnyView::from),
            Tab::Changes => self.changes.clone().map(AnyView::from),
            Tab::Agents => self.agents.clone().map(AnyView::from),
            Tab::Files => self.files.clone().map(AnyView::from),
            Tab::Terminal => self.terminal.clone().map(AnyView::from),
            Tab::Phone => self.phone.clone().map(AnyView::from),
        }
    }

    /// The window of its own `tab` is in, when it is in one, and what the panel says of it there.
    fn apart(&self, tab: Tab, cx: &App) -> Option<(AnyWindowHandle, &'static str)> {
        match tab {
            Tab::Design => crate::design::Apart::window(&self.chat.session, cx).map(|window| (window, "The design is in a window of its own. Closing that window, or Esc there, brings it back here.")),
            Tab::Viewport => crate::viewport::Apart::window(&self.chat.session, cx).map(|window| (window, "The viewport is in a window of its own. Closing that window, or Esc there, brings it back here.")),
            Tab::Terminal => Apart::window(&self.chat.session, cx).map(|window| (window, "This chat's terminal is in a window of its own. Closing that window brings it back here.")),
            _ => None,
        }
    }

    /// The person's layout changed, here or as read back: a page that went leaves its place to
    /// what falls back, and a list about it closes.
    fn laid(&mut self, cx: &mut Context<Self>) {
        let layout = layout(cx);
        if layout.tabs(self.chosen).is_empty() {
            self.chosen = Key::Tab(Tab::Agents);
        }
        if matches!(self.menu, Some(Menu::On(key)) if layout.tabs(key).is_empty()) {
            self.menu = None;
        }
        if layout.tabs(self.shown).is_empty() {
            let key = self.fallback(cx);
            self.reveal(key, cx);
        }
        cx.notify();
    }

    /// Changes the person's layout, here at once, and stores it (`v5.panel`). A refusal reads
    /// back what is stored.
    fn change<R>(&mut self, cx: &mut Context<Self>, change: impl FnOnce(&mut Layout) -> R) -> R {
        if !cx.has_global::<Laid>() {
            cx.set_global(Laid::default());
        }
        let done = cx.update_global::<Laid, _>(|laid, _| change(&mut laid.0));
        self.store(cx);
        done
    }

    fn store(&self, cx: &mut Context<Self>) {
        let (link, value) = (self.link.clone(), layout(cx).stored());
        cx.spawn(async move |_, cx| {
            let answer = cx.background_executor().spawn(async move {
                link.call("settings.set", json!({"path": "v5.panel", "value": value})).err().map(|_| link.call("settings.get", json!({"path": "v5"})))
            }).await;
            if let Some(Ok(stored)) = answer {
                cx.update(|cx| read(&stored["value"], cx));
            }
        }).detach();
    }

    /// Puts `tab` with what `onto` is: on a page with the tab alone, or on the page. The page is shown.
    fn put(&mut self, tab: Tab, onto: Key, cx: &mut Context<Self>) {
        let page = match onto {
            Key::Tab(alone) => self.change(cx, |layout| layout.make(&[alone, tab], new_id())),
            Key::Page(id) => {
                self.change(cx, |layout| layout.add(id, tab));
                Some(id)
            }
        };
        if let Some(id) = page {
            self.show(Key::Page(id), cx);
        }
    }

    /// Takes `tab` off a page or puts it there. A page left with one tab goes, and that tab shows
    /// in its place when it was in view.
    fn toggle(&mut self, id: u64, tab: Tab, cx: &mut Context<Self>) {
        if !layout(cx).tabs(Key::Page(id)).contains(&tab) {
            return self.put(tab, Key::Page(id), cx);
        }
        if let Some(left) = self.change(cx, |layout| layout.take(id, tab)) && self.shown == Key::Page(id) {
            self.menu = self.menu.filter(|menu| *menu == Menu::Here);
            self.show(Key::Tab(left), cx);
        }
    }

    /// Hides `tab` from the strip, or keeps it there again. Hidden while in view, the key beside
    /// it is shown in its place.
    fn hide(&mut self, tab: Tab, hidden: bool, cx: &mut Context<Self>) {
        self.menu = None;
        let before = layout(cx).strip(|tab| self.has(tab), self.shown);
        self.change(cx, |layout| layout.hide(tab, hidden));
        if hidden && self.shown == Key::Tab(tab) {
            let at = before.iter().position(|key| *key == self.shown).unwrap_or_default();
            let others: Vec<Key> = before.into_iter().filter(|key| *key != Key::Tab(tab)).collect();
            if let Some(key) = others.get(at).or(others.last()) {
                self.show(*key, cx);
            }
        }
        cx.notify();
    }

    /// Takes a page away. In view, its first tab shows in its place, when it is kept in the strip.
    fn remove(&mut self, id: u64, cx: &mut Context<Self>) {
        self.menu = None;
        let first = layout(cx).tabs(Key::Page(id)).into_iter().find(|tab| self.has(*tab) && !layout(cx).hidden(*tab));
        self.change(cx, |layout| layout.remove(id));
        if self.shown == Key::Page(id) {
            let key = first.map_or_else(|| self.fallback(cx), Key::Tab);
            self.show(key, cx);
        }
    }

    /// Makes the page's key in the strip a field that names it.
    fn name(&mut self, id: u64, window: &mut Window, cx: &mut Context<Self>) {
        self.menu = None;
        let name = layout(cx).page(id).and_then(|page| page.name.clone()).unwrap_or_default();
        let field = cx.new(|cx| InputState::new(window, cx).placeholder(SharedString::from(layout(cx).label(Key::Page(id)))));
        field.update(cx, |field, cx| {
            field.set_value(name, window, cx);
            field.focus(window, cx);
            field.select_all(window, cx);
        });
        let heard = cx.subscribe_in(&field, window, |panel: &mut Panel, field, event: &InputEvent, _, cx| match event {
            InputEvent::PressEnter { .. } => {
                let typed = field.read(cx).value().to_string();
                if let Some((id, ..)) = panel.naming.take() {
                    panel.change(cx, |layout| layout.rename(id, &typed));
                }
                cx.notify();
            }
            InputEvent::Blur => {
                panel.naming = None;
                cx.notify();
            }
            _ => {}
        });
        self.naming = Some((id, field, heard));
        cx.notify();
    }

    /// Closes the list open over the strip (Escape): whether one was.
    pub fn close(&mut self, cx: &mut Context<Self>) -> bool {
        let open = self.menu.take().is_some();
        if open {
            cx.notify();
        }
        open
    }

    /// The chat's agent is writing a drawing, or stopped: the Design tab draws what is written.
    pub fn drawing(&mut self, drawing: Option<crate::chat::Draw>, cx: &mut Context<Self>) {
        // A drawing under way is what the Design tab has to show: the panel opens on it.
        if drawing.is_some() && !self.settled && layout(cx).tabs(self.shown).contains(&Tab::Design) {
            self.settled = true;
            self.reveal(self.shown, cx);
        }
        if let Some(design) = &self.design {
            design.update(cx, |design, cx| design.drafting(drawing, cx));
        }
    }

    /// The chat's agent showed something in 3D: the Viewport's key says so until it is looked at.
    pub fn showed(&mut self, cx: &mut Context<Self>) {
        self.unseen = !layout(cx).tabs(self.shown).contains(&Tab::Viewport);
        cx.notify();
    }

    /// The window reached the engine again: the terminal asks for its shell again, and Changes
    /// and Files read again (an engine started anew watches no folder until they do).
    pub fn again(&mut self, cx: &mut Context<Self>) {
        if let Some(terminal) = &self.terminal {
            terminal.update(cx, |terminal, cx| terminal.again(cx));
        }
        self.lagged(cx);
    }

    /// Events were lost (`bus.lagged`): Changes, Files, Design and Viewport read again, for what they missed.
    pub fn lagged(&mut self, cx: &mut Context<Self>) {
        if let Some(changes) = &self.changes {
            changes.update(cx, |changes, cx| changes.changed(cx));
        }
        if let Some(files) = &self.files {
            files.update(cx, |files, cx| files.changed(cx));
        }
        if let Some(design) = &self.design {
            design.update(cx, |design, cx| design.lagged(cx));
        }
        if let Some(viewport) = &self.viewport {
            viewport.update(cx, |viewport, cx| viewport.again(cx));
        }
    }

    /// The engine said something changed: the tabs it concerns read again, those in view
    /// now and the others when they are next shown.
    pub fn told(&mut self, event: &str, payload: &Value, cx: &mut Context<Self>) {
        if event == "plugin.changed" {
            return self.plugins(cx);
        }
        if matches!(event, "design.changed" | "design.deleted") {
            if payload["project_id"].as_i64() == Some(self.chat.project_id) && let Some(design) = &self.design {
                design.update(cx, |design, cx| design.changed(payload, cx));
            }
            return;
        }
        // A chat's turn began or ended, or a session said what it does or holds. `chat.changed`
        // holds the chat; `session.changed` is the session.
        if matches!(event, "chat.changed" | "session.changed") {
            if event == "session.changed" && let Some(terminal) = &self.terminal {
                terminal.update(cx, |terminal, cx| terminal.told(payload, cx));
            }
            // Agents shows this project's: another's chats and sessions change nothing of it.
            let project = if event == "chat.changed" { &payload["chat"]["project_id"] } else { &payload["project_id"] };
            if project.as_i64() == Some(self.chat.project_id) && let Some(agents) = &self.agents {
                agents.update(cx, |agents, cx| agents.changed(cx));
            }
            return;
        }
        // A checkout of the project was made, the chat's among them maybe: a shell refused while
        // it was being made starts, and Changes and Files, which could not read it, read again.
        if event == "worktree.changed" && payload["project_id"].as_i64() == Some(self.chat.project_id) && let Some(terminal) = &self.terminal {
            terminal.update(cx, |terminal, cx| terminal.made(cx));
        }
        let here = payload["project_id"].as_i64() == Some(self.chat.project_id)
            && payload["worktree"].as_str().is_none_or(|root| self.chat.worktree.is_empty() || root == self.chat.worktree);
        if !here {
            return;
        }
        self.moved |= !self.settled;
        if let Some(changes) = &self.changes {
            changes.update(cx, |changes, cx| changes.changed(cx));
        }
        if let Some(files) = &self.files {
            files.update(cx, |files, cx| files.changed(cx));
        }
        if let Some(viewport) = &self.viewport {
            viewport.update(cx, |viewport, cx| viewport.changed(cx));
        }
    }

    /// A line of the page in view follows the pointer while it is held: its two tabs share the
    /// room anew, each keeping the least.
    fn drag(&mut self, event: &DragMoveEvent<Split>, cx: &mut Context<Self>) {
        let split = event.drag(cx).clone();
        let (bounds, at) = (event.bounds, event.event.position);
        let (along, room) = if split.stacked { (at.y - bounds.origin.y, bounds.size.height) } else { (at.x - bounds.origin.x, bounds.size.width) };
        let (along, room) = (f32::from(along), f32::from(room));
        let to = crate::pages::dragged_to(along, room, LINE, split.at, split.present.len());
        let least = LEAST / (room - LINE * (split.present.len() - 1) as f32).max(1.);
        if cx.update_global::<Laid, _>(|laid, _| laid.0.resize(split.page, &split.present, split.at, to, least)) {
            self.resized = true;
        }
    }

    /// The pointer was let go: a line that was dragged is stored where it is.
    fn let_go(&mut self, cx: &mut Context<Self>) {
        if std::mem::take(&mut self.resized) {
            self.store(cx);
        }
    }

    /// The tabs of what is in view that this chat has, and the page they are on.
    fn present(&self, cx: &App) -> (Vec<Tab>, Option<crate::pages::Page>) {
        let layout = layout(cx);
        let tabs = layout.tabs(self.shown).into_iter().filter(|tab| self.has(*tab)).collect();
        let page = match self.shown {
            Key::Page(id) => layout.page(id).cloned(),
            Key::Tab(_) => None,
        };
        (tabs, page)
    }

    /// What is in view: the tab's body, or the page's tabs side by side (or one over the other)
    /// with a line between each two that moves. A tab in a window of its own gives its room to
    /// the others; when all are, the panel says where the first is and shows the way to it.
    fn body(&self, cx: &mut Context<Self>) -> Option<AnyElement> {
        if !self.settled {
            return None;
        }
        let (tabs, page) = self.present(cx);
        let (present, away): (Vec<Tab>, Vec<Tab>) = tabs.iter().partition(|tab| self.apart(**tab, cx).is_none());
        // A tab not made yet (a terminal back from its window, made again when that is heard) is not drawn.
        let (present, views): (Vec<Tab>, Vec<AnyView>) = present.into_iter().filter_map(|tab| Some((tab, self.view(tab)?))).unzip();
        let page = match page {
            Some(page) if views.len() > 1 => page,
            _ => {
                return match views.into_iter().next() {
                    Some(view) => Some(view.cached(whole()).into_any_element()),
                    None => away.first().and_then(|tab| self.apart(*tab, cx)).map(|(window, says)| apart(says, window)),
                };
            }
        };
        let (id, stacked, shares) = (page.id, page.stacked, page.shares(&present));
        let mut room = div().id("page").size_full().flex().when(stacked, |room| room.flex_col())
            .on_drag_move::<Split>(cx.listener(|panel, event: &DragMoveEvent<Split>, _, cx| panel.drag(event, cx)));
        for (at, (view, share)) in views.into_iter().zip(shares).enumerate() {
            if at > 0 {
                let split = Split { page: id, at: at - 1, present: present.clone(), stacked };
                room = room.child(line(at - 1, stacked).on_drag(split, |split, _, _, cx| cx.new(|_| split.clone())));
            }
            room = room.child(div().flex_basis(px(0.)).flex_grow(share).min_w_0().min_h_0().overflow_hidden()
                .when(stacked, |slot| slot.w_full()).when(!stacked, |slot| slot.h_full()).child(view.cached(whole())));
        }
        Some(room.into_any_element())
    }

    /// The strip: the keys the person keeps (`Layout::strip`), then the terminal's key to a window
    /// of its own when it is in view, and `+`, which puts tabs together, hides them and shows
    /// them again. The `+` stands only under the pointer, so a strip of tabs alone is just that.
    fn strip(&mut self, window: &mut Window, cx: &mut Context<Self>) -> Stateful<Div> {
        let kept = layout(cx).clone();
        let keys = kept.strip(|tab| self.has(tab), self.shown);
        let terminal = kept.tabs(self.shown).contains(&Tab::Terminal) && self.terminal.is_some();
        // Keys not in view are their icons alone when the room for the keys does not take them
        // all; when even those do not fit, the keys scroll.
        let wanted: f32 = keys.iter().map(|key| key_width(&kept, *key, window)).sum::<f32>() + 2. * keys.len().saturating_sub(1) as f32;
        let small = self.width.get() > 0. && wanted > self.width.get();
        let (measured, me) = (self.width.clone(), cx.entity().downgrade());
        let mut row = div().id("keys").relative().flex_1().min_w_0().h_full().flex().items_center().gap(px(2.)).overflow_x_scroll()
            .child(canvas(move |bounds, _, cx| {
                let width = f32::from(bounds.size.width);
                if (measured.get() - width).abs() > 0.5 {
                    measured.set(width);
                    me.update(cx, |_, cx| cx.notify()).ok();
                }
            }, |_, _, _, _| {}).absolute().size_full());
        for key in keys {
            let on = self.settled && self.shown == key;
            let open = self.menu == Some(Menu::On(key));
            if let (Key::Page(id), Some((_, field, _))) = (key, self.naming.as_ref().filter(|naming| Key::Page(naming.0) == key)) {
                row = row.child(div().id(("naming", id)).w(px(180.)).h(px(28.)).px(px(4.)).flex().flex_none().items_center().rounded(px(8.)).bg(rgb(SELECTED)).text_size(px(13.))
                    .capture_key_down(cx.listener(|panel, event: &gpui::KeyDownEvent, _, cx| {
                        if event.keystroke.key == "escape" {
                            panel.naming = None;
                            cx.notify();
                            cx.stop_propagation();
                        }
                    }))
                    .child(Input::new(field).appearance(false).context_menu(crate::fields::menu(field))));
                continue;
            }
            let mut pressed = key_of(&kept, key, on, small && !on, open)
                .on_click(cx.listener(move |panel, _, window, cx| {
                    panel.menu = None;
                    panel.show(key, cx);
                    // Asked for by hand, a terminal takes the keyboard.
                    if let (true, Some(terminal)) = (layout(cx).tabs(key).contains(&Tab::Terminal), &panel.terminal) {
                        terminal.read(cx).handle().focus(window, cx);
                    }
                }))
                .on_mouse_down(MouseButton::Right, cx.listener(move |panel, _, _, cx| {
                    panel.menu = (panel.menu != Some(Menu::On(key))).then_some(Menu::On(key));
                    cx.notify();
                }))
                // A tab dropped on another makes a page of the two; on a page, it joins it.
                .drag_over::<Moved>(|style, _, _, _| style.bg(rgb(PICKED)))
                .on_drop(cx.listener(move |panel, moved: &Moved, _, cx| panel.put(moved.0, key, cx)));
            if let Key::Tab(tab) = key {
                pressed = pressed.on_drag(Moved(tab), |moved, _, _, cx| cx.new(|_| moved.clone()));
            }
            // Something new to see there, a dot at the corner of its icon.
            let new = self.unseen && kept.tabs(key).contains(&Tab::Viewport);
            row = row.child(div().relative().flex_none().child(pressed)
                .children(new.then(|| div().absolute().left(px(24.)).top(px(4.)).size(px(6.)).rounded_full().bg(rgb(LIVE))))
                .children(open.then(|| div().absolute().top_full().left_0().child(dropped(("on-key", key_id(key)), self.card(key, false, cx))))));
        }
        let mut strip = div().id("strip").w_full().h(px(44.)).flex_none().flex().items_center().gap(px(2.)).px(px(8.)).group("strip").child(row);
        // A terminal can have a window of its own: the key for it ends the strip.
        if terminal {
            strip = strip.child(corner("apart", "external-link", "Open the terminal in its own window").on_click(cx.listener(|panel, _, _, cx| {
                if let Some(terminal) = panel.terminal.take() {
                    Own::open(terminal, &panel.chat, cx);
                    cx.notify();
                }
            })));
        }
        let open = self.menu == Some(Menu::Here);
        let alone = matches!(self.shown, Key::Tab(_));
        let more = drops(div().id("together").size(px(28.)).flex().flex_none().items_center().justify_center().rounded(px(7.)).cursor_pointer()
            .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).hover(|key| key.bg(rgb(HOVER))).when(open, |key| key.bg(rgb(SELECTED)))
            .child(icon("plus", 16, INK3))
            .when(!open, |key| key.tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(if alone { "Put a tab beside this one" } else { "This page" }).build(window, cx))),
            open, cx.listener(|panel, open: &bool, _, cx| {
                panel.menu = (!*open).then_some(Menu::Here);
                cx.notify();
            }));
        let more = if open || self.menu.is_some() { more } else { more.invisible().group_hover("strip", |key| key.visible()) };
        strip.child(div().relative().flex_none().child(more)
            .children(open.then(|| div().absolute().top_full().right_0().child(dropped("together", self.card(self.shown, true, cx))))))
    }

    /// The list about `about`. A tab alone: the tabs to put beside it, and hiding it. A page: its
    /// tabs, each on or off it, its name, its way of laying them out, and taking it away. Then the
    /// tabs hidden, to keep in the strip again. Opened from `+` (`here`), it stays open as what is
    /// in view changes, so a third tab is one more press.
    fn card(&self, about: Key, here: bool, cx: &mut Context<Self>) -> impl IntoElement + use<> {
        let layout = layout(cx).clone();
        let offered: Vec<Tab> = TABS.iter().map(|row| row.0).filter(|tab| self.has(*tab)).collect();
        let mut card = div().occlude().mt(px(4.)).min_w(px(210.)).p(px(4.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col()
            // A press on a row leaves the keyboard where it was: the row is often gone once it
            // acts, and the keyboard with it, so Escape would reach nothing.
            .capture_any_mouse_down(|_, window, _| window.prevent_default())
            .on_mouse_down_out(cx.listener(|panel, _, _, cx| {
                panel.menu = None;
                cx.notify();
            }));
        let after = move |panel: &mut Panel| if !here {
            panel.menu = None;
        };
        match about {
            Key::Tab(of) => {
                card = card.child(head(&format!("Beside {}", of.name())));
                for tab in offered.iter().copied().filter(|tab| *tab != of) {
                    card = card.child(item(("beside", tab.nth()), Some(tab.glyph()), tab.name()).on_click(cx.listener(move |panel, _, _, cx| {
                        after(panel);
                        panel.put(tab, Key::Tab(of), cx);
                    })));
                }
                let keys = layout.strip(|tab| self.has(tab), self.shown).len();
                if layout.hidden(of) {
                    card = card.child(divider()).child(item("keep", Some("eye"), &format!("Keep {} in the strip", of.name())).on_click(cx.listener(move |panel, _, _, cx| panel.hide(of, false, cx))));
                } else if keys > 1 {
                    card = card.child(divider()).child(item("hide", Some("eye-off"), &format!("Hide {}", of.name())).on_click(cx.listener(move |panel, _, _, cx| panel.hide(of, true, cx))));
                }
            }
            Key::Page(id) => {
                let Some(page) = layout.page(id) else { return card };
                card = card.child(head("On this page"));
                for tab in offered.iter().copied() {
                    let on = page.tabs.contains(&tab);
                    card = card.child(item(("on-page", tab.nth()), Some(tab.glyph()), tab.name())
                        .child(div().flex_1()).children(on.then(|| icon("check", 14, INK2)))
                        .on_click(cx.listener(move |panel, _, _, cx| {
                            after(panel);
                            panel.toggle(id, tab, cx);
                        })));
                }
                let stacked = page.stacked;
                card = card.child(divider())
                    .child(item("rename", Some("edit"), if page.name.is_some() { "Rename" } else { "Name it" }).on_click(cx.listener(move |panel, _, window, cx| panel.name(id, window, cx))))
                    .child(item("stack", Some(if stacked { "columns-2" } else { "rows-2" }), if stacked { "Side by side" } else { "One over the other" }).on_click(cx.listener(move |panel, _, _, cx| {
                        after(panel);
                        panel.change(cx, |layout| layout.stack(id, !stacked));
                        cx.notify();
                    })))
                    .child(item("remove", Some("trash"), "Remove the page").on_click(cx.listener(move |panel, _, _, cx| panel.remove(id, cx))));
            }
        }
        let hidden: Vec<Tab> = layout.hidden.iter().copied().filter(|tab| about != Key::Tab(*tab)).collect();
        if !hidden.is_empty() {
            card = card.child(divider()).child(head("Hidden"));
            for tab in hidden {
                card = card.child(item(("unhide", tab.nth()), Some(tab.glyph()), tab.name()).child(div().flex_1()).child(icon("eye", 14, INK3))
                    .on_click(cx.listener(move |panel, _, _, cx| panel.hide(tab, false, cx))));
            }
        }
        card
    }
}

/// A tab's body fills the room it is given, and is drawn again only when it changed: a page's
/// tabs are each a view of its own, so the terminal printing does not draw the design beside it
/// again. The panel around them is not cached, for a cached view drawn again draws all it holds.
fn whole() -> StyleRefinement {
    StyleRefinement::default().size_full()
}

/// A new page's id: the time it was made, in milliseconds.
fn new_id() -> u64 {
    std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(1, |since| since.as_millis() as u64)
}

/// An id for what concerns a key: a tab by its place, a page by its id past them.
fn key_id(key: Key) -> u64 {
    match key {
        Key::Tab(tab) => tab.nth() as u64,
        Key::Page(id) => id.wrapping_add(TABS.len() as u64),
    }
}

/// The line between two of a page's tabs: thin, brighter under the pointer, with room to take it.
fn line(at: usize, stacked: bool) -> Stateful<Div> {
    div().id(("line", at)).flex_none().flex().items_center().justify_center().group("line")
        .when(stacked, |line| line.w_full().h(px(LINE)).cursor_row_resize()).when(!stacked, |line| line.h_full().w(px(LINE)).cursor_col_resize())
        .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())
        .child(div().bg(edge()).group_hover("line", |seen| seen.bg(edge2())).when(stacked, |seen| seen.w_full().h(px(1.))).when(!stacked, |seen| seen.h_full().w(px(1.))))
}

/// How wide a key is drawn with its name (`key_of`), measured in the window's font: to know
/// whether the strip takes them all.
fn key_width(layout: &Layout, key: Key, window: &Window) -> f32 {
    let icons = layout.tabs(key).len().clamp(1, 3) as f32;
    let glyphs = 16. * icons + 2. * (icons - 1.);
    let mut font = gpui::font(SANS);
    font.weight = FontWeight::MEDIUM;
    let label = layout.label(key);
    let run = TextRun { len: label.len(), font, color: rgb(INK).into(), background_color: None, underline: None, strikethrough: None };
    22. + glyphs + 7. + f32::from(window.text_system().shape_line(SharedString::from(label), px(13.), &[run], None).width).min(220.)
}

/// A key of the strip: a tab's icon and name, or a page's tabs' icons and its name, on a ground
/// when it is in view. Small, a key is its icons alone, named under the pointer unless its list
/// is open (`open`), which would hide the list's head.
fn key_of(layout: &Layout, key: Key, on: bool, small: bool, open: bool) -> Stateful<Div> {
    let label = layout.label(key);
    let ink = if on { INK } else { INK3 };
    let glyphs = div().flex().flex_none().items_center().gap(px(2.)).children(layout.tabs(key).into_iter().take(3).map(|tab| icon(tab.glyph(), 16, ink)));
    let id: gpui::ElementId = match key {
        Key::Tab(tab) => ("tab", tab.nth()).into(),
        Key::Page(id) => ("page", id).into(),
    };
    div().id(id).h(px(28.)).px(px(9.)).flex().flex_none().items_center().gap(px(7.)).rounded(px(8.)).cursor_pointer()
        .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
        .text_size(px(13.)).font_weight(FontWeight::MEDIUM).text_color(rgb(if on { INK } else { INK2 }))
        .when(on, |key| key.bg(rgb(SELECTED)))
        .when(!on, |key| key.hover(|s| s.bg(rgb(HOVER)).text_color(rgb(INK))))
        .child(glyphs)
        .when(!small, |key| key.child(div().max_w(px(220.)).truncate().child(SharedString::from(label.clone()))))
        .when(small && !open, |key| key.tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(label.clone()).build(window, cx)))
}

/// A line of a list over the strip: an icon when it has one, and what it does.
fn item(id: impl Into<gpui::ElementId>, glyph: Option<&'static str>, label: &str) -> Stateful<Div> {
    crate::shell::row(id, false).children(glyph.map(|glyph| icon(glyph, 14, INK3))).child(SharedString::from(label.to_string()))
}

/// A part of such a list named, small and muted.
fn head(label: &str) -> Div {
    div().px(px(10.)).child(caps(label, ""))
}

/// The rule between two parts of such a list.
fn divider() -> Div {
    div().h(px(1.)).mx(px(6.)).my(px(4.)).bg(edge())
}

/// What a tab in a window of its own shows in the panel: where it is, and the way to it.
fn apart(says: &'static str, window: AnyWindowHandle) -> AnyElement {
    div().size_full().p(px(14.)).flex().flex_col().items_start().gap(px(10.))
        .child(quiet(says))
        .child(div().id("to-window").h(px(28.)).px(px(10.)).flex().items_center().rounded(px(8.)).cursor_pointer()
            .border_1().border_color(edge2()).text_size(px(12.5)).text_color(rgb(INK)).hover(|key| key.bg(rgb(HOVER)))
            .child("Show the window")
            .on_click(move |_, _, cx| drop(window.update(cx, |_, window, _| window.activate_window()))))
        .into_any_element()
}

/// What the chat changed in its folder, asked as Changes asks (`git.work`, from the chat's start).
fn chat_work(link: &Link, chat: &ChatView) -> Option<WorkOut> {
    let mut ask = json!({"project_id": chat.project_id, "since": chat.started_at});
    if !chat.worktree.is_empty() {
        ask["worktree"] = json!(chat.worktree);
    }
    link.call("git.work", ask).ok().and_then(|work| serde_json::from_value(work).ok())
}

/// Whether the chat has changes or commits of its own: what the Changes tab opens on.
fn changed(work: &WorkOut) -> bool {
    !work.files.is_empty() || !work.commits.is_empty()
}

/// Whether the chat drew a design of its own: what the Design tab opens on.
fn chat_drew(link: &Link, chat: &ChatView) -> bool {
    link.call("design.list", json!({"project_id": chat.project_id})).is_ok_and(|list| {
        list["designs"].as_array().is_some_and(|designs| designs.iter().any(|design| design["session"].as_str() == Some(chat.session.as_str())))
    })
}

impl Render for Panel {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        let strip = self.strip(window, cx);
        let body = self.body(cx);
        let arrives = named("tab-body", &format!("{:?}", self.shown));
        // A line let go anywhere, over the panel or not, is stored where it is.
        div().size_full().flex().flex_col()
            .on_mouse_up(MouseButton::Left, cx.listener(|panel, _, _, cx| panel.let_go(cx)))
            .on_mouse_up_out(MouseButton::Left, cx.listener(|panel, _, _, cx| panel.let_go(cx)))
            .child(strip).child(div().flex_1().min_h_0().w_full().children(body.map(|body| shows(arrives, body))))
    }
}

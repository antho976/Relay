//! The panel beside a chat: what the chat's work looks like from outside it. A tab is made the
//! first time it is shown and the panel is dropped when it is closed, so a closed panel holds
//! nothing and asks the engine nothing.
use crate::agents::Agents;
use crate::changes::Changes;
use crate::design::Design;
use crate::files::Files;
use crate::icons::icon;
use crate::link::Link;
use crate::terminal::{Apart, Own, Terminal, corner};
use crate::theme::*;
use gpui::{Context, Div, Entity, FontWeight, SharedString, Stateful, Window, div, prelude::*, px, rgb};
use relay_bus::ops::chat::ChatView;
use serde_json::{Value, json};
use std::sync::Arc;

#[derive(Clone, Copy, PartialEq)]
pub enum Tab {
    Design,
    Changes,
    Agents,
    Files,
    Terminal,
}

const TABS: &[(Tab, &str, &str)] =
    &[(Tab::Design, "Design", "pen-tool"), (Tab::Changes, "Changes", "git-branch"), (Tab::Agents, "Agents", "users"), (Tab::Files, "Files", "folder"), (Tab::Terminal, "Terminal", "terminal")];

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

pub struct Panel {
    link: Arc<Link>,
    chat: ChatView,
    /// The name of the chat's project.
    project: String,
    /// The chat works in a folder of the person's: one with no folder has no changes, files or
    /// terminal to show.
    folder: bool,
    tab: Tab,
    /// The tab the person chose, or the chat's agent asked for: what the next chat's panel opens
    /// on. A tab this chat has nothing for is passed over for this chat alone.
    chosen: Tab,
    /// Whether `tab` is final for this chat. Changes and Design can have nothing for a chat, so
    /// they are checked first, and until then nothing of the tab is drawn.
    settled: bool,
    /// The Design plugin is on for the chat's project: `None` until the engine has said.
    draws: Option<bool>,
    /// What the chat changed (`git.work`), read to settle the tab, while it settles: the
    /// Changes tab made then starts from it rather than ask again, unless the folder changed
    /// while it was read (`moved`).
    work: Option<Value>,
    moved: bool,
    design: Option<Entity<Design>>,
    changes: Option<Entity<Changes>>,
    agents: Option<Entity<Agents>>,
    files: Option<Entity<Files>>,
    terminal: Option<Entity<Terminal>>,
    /// Hears a terminal or the design leave for a window of its own, and come back.
    _apart: [gpui::Subscription; 2],
}

impl Panel {
    pub fn new(link: Arc<Link>, chat: ChatView, project: String, folder: bool, tab: Tab, cx: &mut Context<Self>) -> Self {
        let apart = [cx.observe_global::<Apart>(|panel, cx| if panel.settled { panel.reveal(panel.tab, cx) }), cx.observe_global::<crate::design::Apart>(|_, cx| cx.notify())];
        let chosen = tab;
        let tab = if folder || matches!(tab, Tab::Design | Tab::Agents) { tab } else { Tab::Agents };
        let settled = !matches!(tab, Tab::Changes | Tab::Design);
        let mut panel = Panel { link, chat, project, folder, tab, chosen, settled, draws: None, work: None, moved: false, design: None, changes: None, agents: None, files: None, terminal: None, _apart: apart };
        if settled {
            panel.reveal(tab, cx);
        }
        panel.plugins(cx);
        panel
    }

    /// Asks whether the Design plugin is on for the chat's project: its tab is there when it is.
    /// A panel whose tab is not settled yet also asks what the chat changed and drew, and settles
    /// on the tab it opens on.
    fn plugins(&mut self, cx: &mut Context<Self>) {
        let (link, chat, folder, settle) = (self.link.clone(), self.chat.clone(), self.folder, !self.settled);
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move {
                let on = link.call("plugin.list", json!({})).ok().map(|listed| listed["plugins"].as_array().into_iter().flatten()
                    .any(|plugin| plugin["id"] == "design" && plugin["enabled_in"].as_array().is_some_and(|projects| projects.iter().any(|id| id.as_i64() == Some(chat.project_id)))));
                let work = (settle && folder).then(|| chat_work(&link, &chat)).flatten();
                let drew = settle && on == Some(true) && chat_drew(&link, &chat);
                (on, work, drew)
            }).await;
            this.update(cx, |panel, cx| {
                let (on, work, drew) = got;
                if let Some(on) = on {
                    panel.draws = Some(on);
                    if !on {
                        panel.design = None;
                    }
                }
                if !panel.settled {
                    panel.settled = true;
                    let tab = panel.pick(work.as_ref().is_some_and(changed), drew);
                    panel.work = work.filter(|_| !panel.moved);
                    panel.reveal(tab, cx);
                    panel.work = None;
                } else if panel.draws == Some(false) && panel.tab == Tab::Design {
                    panel.reveal(Tab::Agents, cx);
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// The tab a chat's panel opens on: the one chosen when this chat has something for it, else
    /// Changes or Design when it does, else Agents, which always has the chat's own agent to show.
    fn pick(&self, changed: bool, drew: bool) -> Tab {
        let holds = |tab: Tab| match tab {
            Tab::Changes => self.folder && changed,
            Tab::Design => self.draws == Some(true) && drew,
            other => self.has(other),
        };
        [self.chosen, Tab::Changes, Tab::Design].into_iter().find(|tab| holds(*tab)).unwrap_or(Tab::Agents)
    }

    /// Whether `tab` is one this chat has.
    fn has(&self, tab: Tab) -> bool {
        match tab {
            Tab::Design => self.draws == Some(true),
            Tab::Agents => true,
            _ => self.folder,
        }
    }

    /// The tab the person chose: what the next chat's panel opens on.
    pub fn chosen(&self) -> Tab {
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
        self.show(Tab::Design, cx);
    }

    /// Opens what the chat's agent pointed at (`chat.show`): a file in Files, or a file's
    /// changes in Changes.
    pub fn open(&mut self, change: bool, path: String, window: &mut Window, cx: &mut Context<Self>) {
        if !self.folder {
            return;
        }
        self.show(if change { Tab::Changes } else { Tab::Files }, cx);
        if change {
            // No file named: all of them.
            if let Some(changes) = self.changes.as_ref().filter(|_| !path.is_empty()) {
                changes.update(cx, |changes, cx| changes.show(path, cx));
            }
        } else if let Some(files) = &self.files {
            files.update(cx, |files, cx| files.show(path, window, cx));
        }
    }

    /// Shows `tab` as the person or the chat's agent asked for it: the next chat's panel opens on it.
    fn show(&mut self, tab: Tab, cx: &mut Context<Self>) {
        self.chosen = tab;
        self.settled = true;
        self.reveal(tab, cx);
    }

    /// Makes `tab` the one shown, its body made when first shown.
    fn reveal(&mut self, tab: Tab, cx: &mut Context<Self>) {
        self.tab = tab;
        match tab {
            Tab::Design => {
                // One in a window of its own is the chat's design still.
                if self.design.is_none() {
                    let (link, chat) = (self.link.clone(), self.chat.clone());
                    self.design = Some(crate::design::Apart::design(&chat.session, cx).unwrap_or_else(|| cx.new(|cx| Design::new(link, &chat, None, cx))));
                }
            }
            Tab::Changes => {
                if self.changes.is_none() {
                    let (link, chat, work) = (self.link.clone(), self.chat.clone(), self.work.take());
                    self.changes = Some(cx.new(|cx| Changes::new(link, &chat, work, cx)));
                }
            }
            Tab::Agents => {
                if self.agents.is_none() {
                    let (link, chat, project) = (self.link.clone(), self.chat.clone(), self.folder.then(|| self.project.clone()));
                    self.agents = Some(cx.new(|cx| Agents::new(link, &chat, project.as_deref(), cx)));
                }
            }
            Tab::Files => {
                if self.files.is_none() {
                    let (link, chat, project) = (self.link.clone(), self.chat.clone(), self.project.clone());
                    self.files = Some(cx.new(|cx| Files::new(link, &chat, &project, cx)));
                }
            }
            Tab::Terminal => {
                if self.terminal.is_none() && Apart::window(&self.chat.session, cx).is_none() {
                    let (link, chat) = (self.link.clone(), self.chat.clone());
                    self.terminal = Some(cx.new(|cx| Terminal::new(link, &chat, cx)));
                }
            }
        }
        cx.notify();
    }

    /// The chat's agent is writing a drawing, or stopped: the Design tab draws what is written.
    pub fn drawing(&mut self, drawing: Option<crate::chat::Draw>, cx: &mut Context<Self>) {
        // A drawing under way is what the Design tab has to show: the panel opens on it.
        if drawing.is_some() && !self.settled && self.tab == Tab::Design {
            self.settled = true;
            self.reveal(Tab::Design, cx);
        }
        if let Some(design) = &self.design {
            design.update(cx, |design, cx| design.drafting(drawing, cx));
        }
    }

    /// The window reached the engine again: the terminal asks for its shell again, and Changes
    /// and Files read again (an engine started anew watches no folder until they do).
    pub fn again(&mut self, cx: &mut Context<Self>) {
        if let Some(terminal) = &self.terminal {
            terminal.update(cx, |terminal, cx| terminal.again(cx));
        }
        self.lagged(cx);
    }

    /// Events were lost (`bus.lagged`): Changes, Files and Design read again, for what they missed.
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
    }

    /// The engine said something changed: the tabs it concerns read again, the one in view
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
    }
}

/// What a tab in a window of its own shows in the panel: where it is, and the way to it.
fn apart(says: &'static str, window: gpui::AnyWindowHandle) -> gpui::AnyElement {
    div().size_full().p(px(14.)).flex().flex_col().items_start().gap(px(10.))
        .child(quiet(says))
        .child(div().id("to-window").h(px(28.)).px(px(10.)).flex().items_center().rounded(px(8.)).cursor_pointer()
            .border_1().border_color(edge2()).text_size(px(12.5)).text_color(rgb(INK)).hover(|key| key.bg(rgb(HOVER)))
            .child("Show the window")
            .on_click(move |_, _, cx| drop(window.update(cx, |_, window, _| window.activate_window()))))
        .into_any_element()
}

/// A tab's key: its icon and name, on a ground when it is the one shown.
fn tab_key(id: usize, label: &'static str, glyph: &'static str, on: bool) -> Stateful<Div> {
    div().id(("tab", id)).h(px(28.)).px(px(9.)).flex().flex_none().items_center().gap(px(7.)).rounded(px(8.)).cursor_pointer()
        .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
        .text_size(px(13.)).font_weight(FontWeight::MEDIUM).text_color(rgb(if on { INK } else { INK2 }))
        .when(on, |key| key.bg(rgb(SELECTED)))
        .when(!on, |key| key.hover(|s| s.bg(rgb(HOVER)).text_color(rgb(INK))))
        .child(icon(glyph, 16, if on { INK } else { INK3 }))
        .child(SharedString::from(label))
}

/// What the chat changed in its folder, asked as Changes asks (`git.work`, from the chat's start).
fn chat_work(link: &Link, chat: &ChatView) -> Option<Value> {
    let mut ask = json!({"project_id": chat.project_id, "since": chat.started_at});
    if !chat.worktree.is_empty() {
        ask["worktree"] = json!(chat.worktree);
    }
    link.call("git.work", ask).ok()
}

/// Whether the chat has changes or commits of its own: what the Changes tab opens on.
fn changed(work: &Value) -> bool {
    ["files", "commits"].iter().any(|key| work[*key].as_array().is_some_and(|list| !list.is_empty()))
}

/// Whether the chat drew a design of its own: what the Design tab opens on.
fn chat_drew(link: &Link, chat: &ChatView) -> bool {
    link.call("design.list", json!({"project_id": chat.project_id})).is_ok_and(|list| {
        list["designs"].as_array().is_some_and(|designs| designs.iter().any(|design| design["session"].as_str() == Some(chat.session.as_str())))
    })
}

impl Render for Panel {
    fn render(&mut self, _: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        let mut strip = div().w_full().h(px(44.)).flex_none().flex().items_center().gap(px(2.)).px(px(8.));
        for (nth, (tab, label, glyph)) in TABS.iter().enumerate().filter(|(_, (tab, ..))| self.has(*tab)) {
            let tab = *tab;
            strip = strip.child(tab_key(nth, label, glyph, self.settled && self.tab == tab).on_click(cx.listener(move |panel, _, window, cx| {
                panel.show(tab, cx);
                // Asked for by hand, a terminal takes the keyboard.
                if let (Tab::Terminal, Some(terminal)) = (tab, &panel.terminal) {
                    terminal.read(cx).handle().focus(window, cx);
                }
            })));
        }
        // A terminal can have a window of its own: the key for it ends the strip.
        if self.tab == Tab::Terminal && self.terminal.is_some() {
            strip = strip.child(div().flex_1()).child(corner("apart", "external-link", "Open in its own window").on_click(cx.listener(|panel, _, _, cx| {
                if let Some(terminal) = panel.terminal.take() {
                    Own::open(terminal, &panel.chat, cx);
                    cx.notify();
                }
            })));
        }
        let body = match self.tab {
            _ if !self.settled => None,
            Tab::Design => match crate::design::Apart::window(&self.chat.session, cx) {
                Some(window) => Some(apart("The design is in a window of its own. Closing that window, or Esc there, brings it back here.", window)),
                None => self.design.clone().map(|design| design.into_any_element()),
            },
            Tab::Changes => self.changes.clone().map(|changes| changes.into_any_element()),
            Tab::Agents => self.agents.clone().map(|agents| agents.into_any_element()),
            Tab::Files => self.files.clone().map(|files| files.into_any_element()),
            Tab::Terminal => Some(match (&self.terminal, Apart::window(&self.chat.session, cx)) {
                // In a window of its own, the panel says so and shows the way to it.
                (_, Some(window)) => apart("This chat's terminal is in a window of its own. Closing that window brings it back here.", window),
                (Some(terminal), None) => terminal.clone().into_any_element(),
                (None, None) => div().into_any_element(),
            }),
        };
        div().size_full().flex().flex_col().child(strip).child(div().flex_1().min_h_0().w_full().children(body.map(|body| crate::theme::shows(("tab-body", self.tab as usize), body))))
    }
}

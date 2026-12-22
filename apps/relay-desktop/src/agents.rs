//! The Agents tab: who works for this chat, the plan its agent keeps (`chat.plan`, read only:
//! the plan is the agent's), and who else works in its project. It reads when
//! it is shown, when the engine says a chat or a session changed, and every few seconds while
//! this chat's turn runs.
use crate::chat::model_name;
use crate::icons::icon;
use crate::link::Link;
use crate::panel::{caps, quiet, rule};
use crate::theme::*;
use gpui::{Context, Div, FontWeight, SharedString, Task, Window, div, prelude::*, px, relative, rgb};
use gpui_component::scroll::ScrollableElement as _;
use relay_bus::ops::chat::{ChatView, Step, StepState};
use relay_chat::{Helper, Tally, span};
use serde_json::{Value, json};
use std::sync::Arc;
use std::time::Duration;

/// The other agents of the project listed before "more".
const FEW: usize = 4;

pub struct Agents {
    link: Arc<Link>,
    session: String,
    project: i64,
    /// The project's name.
    /// `None` for a chat with no folder: nobody shares a place with it.
    place: Option<SharedString>,
    chat: ChatView,
    tally: Tally,
    /// The agent's plan, as it last wrote it.
    plan: Vec<Step>,
    /// Every session of the project, this chat's among them.
    peers: Vec<Value>,
    error: Option<String>,
    reading: bool,
    stale: bool,
    /// Every other agent of the project is listed, not the first few.
    all: bool,
    soon: Option<Task<()>>,
}

/// A state's mark: a dot in its colour, or a ring for an agent with no run going.
fn dot(color: Option<u32>) -> Div {
    match color {
        Some(color) => div().size(px(6.)).flex_none().rounded_full().bg(rgb(color)),
        None => div().size(px(6.)).flex_none().rounded_full().border_1().border_color(rgb(INK3)),
    }
}

/// An agent's name in bold, and beside it what it is: its model and state, in small text.
fn head(color: Option<u32>, name: impl Into<SharedString>, role: impl Into<SharedString>, role_color: u32) -> Div {
    div().w_full().min_w_0().flex().items_center().gap(px(8.))
        .child(dot(color))
        .child(div().flex_none().max_w(relative(0.6)).truncate().text_size(px(13.)).font_weight(FontWeight::BOLD).child(name.into()))
        .child(div().flex_1().min_w_0().truncate().text_size(px(12.)).text_color(rgb(role_color)).child(role.into()))
}

/// What an agent is doing, in one line under its head.
fn doing(text: impl Into<SharedString>) -> Div {
    div().w_full().min_w_0().truncate().pb(px(2.)).text_size(px(13.)).text_color(rgb(INK2)).child(text.into())
}

/// One step of the plan: a check once done, a filled dot for the step under way (green while
/// the agent works), an empty ring for a step to do.
fn step(step: &Step, working: bool) -> Div {
    let (mark, ink) = match step.state {
        StepState::Done => (icon("check", 12, INK3).into_any_element(), INK3),
        StepState::Doing => (div().size(px(6.)).rounded_full().bg(rgb(if working { LIVE } else { INK })).into_any_element(), INK),
        StepState::Todo => (div().size(px(6.)).rounded_full().border_1().border_color(rgb(INK3)).into_any_element(), INK2),
    };
    div().w_full().py(px(3.)).flex().items_start().gap(px(8.))
        .child(div().w(px(12.)).h(px(19.)).flex_none().flex().items_center().justify_center().child(mark))
        .child(div().flex_1().min_w_0().line_clamp(2).text_size(px(13.)).text_color(rgb(ink)).child(SharedString::from(step.text.clone())))
        // A step split off to a chat of its own: which one, as it is named among the others below.
        .children(step.chat.clone().map(|chat| div().flex_none().text_size(px(12.)).line_height(px(19.)).text_color(rgb(INK3)).child(SharedString::from(chat))))
}

/// A helper of the chat's turn, indented under the chat: a chevron while it runs, a check when
/// it is done, then its model, what it does or did, and how long it took.
fn helper_row(helper: &Helper) -> Div {
    let running = matches!(helper.state.as_str(), "started" | "working");
    let done = helper.state == "completed";
    let name = if helper.kind.is_empty() { "Helper".to_string() } else { helper.kind.clone() };
    let what = match (running, helper.description.is_empty()) {
        (true, false) => helper.description.clone(),
        (true, true) => helper.tool.clone().unwrap_or_else(|| "starting".into()),
        (false, _) if done => "done".to_string(),
        (false, _) => helper.state.clone(),
    };
    let mut parts = Vec::new();
    if !helper.model.is_empty() {
        parts.push(model_name(&helper.model));
    }
    parts.push(what);
    if helper.ms > 0 {
        parts.push(span(helper.ms));
    }
    let mark = if done { "check" } else { "chevron-right" };
    div().w_full().min_w_0().pl(px(14.)).flex().items_center().gap(px(6.))
        .child(icon(mark, 12, if helper.state == "failed" { HELD } else { INK3 }))
        .child(div().flex_none().text_size(px(13.)).text_color(rgb(INK2)).child(SharedString::from(name)))
        .child(div().flex_1().min_w_0().truncate().text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(parts.join(" · "))))
}

/// Another agent of the project: its state, what it does, and the folders its claimed files are in.
fn peer(peer: &Value) -> Div {
    // One idle for half a day, parked or gone holds nothing any more (`claims_stale`): it is asleep,
    // and what it claimed is what it left, not where it works.
    let stale = peer["claims_stale"] == true;
    let (color, word, word_color) = match peer["state"].as_str() {
        _ if stale => (None, "asleep", INK3),
        Some("blocked") => (Some(accent()), "asks you", accent()),
        Some("running") => (Some(LIVE), "working", INK3),
        Some("idle") => (Some(INK3), "idle", INK3),
        Some("spawning") => (Some(INK3), "starting", INK3),
        _ => (None, "asleep", INK3),
    };
    let mut folders: Vec<&str> = peer["claimed"].as_array().into_iter().flatten().filter(|_| !stale).filter_map(|path| path.as_str()?.rsplit_once('/').map(|(dir, _)| dir)).collect();
    folders.sort_unstable();
    folders.dedup();
    let mut line: Vec<String> = Vec::new();
    if let Some(intent) = peer["intent"].as_str().filter(|intent| !intent.is_empty()) {
        line.push(intent.to_string());
    }
    if !folders.is_empty() {
        line.push(folders.into_iter().take(2).collect::<Vec<_>>().join(", "));
    }
    div().w_full().min_w_0().pb(px(8.)).flex().flex_col().gap(px(1.))
        .child(head(color, peer["session"].as_str().unwrap_or_default().to_string(), word, word_color))
        .children((!line.is_empty()).then(|| div().w_full().min_w_0().truncate().text_size(px(12.5)).text_color(rgb(INK2)).child(SharedString::from(line.join(" · ")))))
}

impl Agents {
    pub fn new(link: Arc<Link>, chat: &ChatView, project: Option<&str>, cx: &mut Context<Self>) -> Self {
        let mut agents = Agents {
            link, session: chat.session.clone(), project: chat.project_id, place: project.map(|project| project.to_string().into()), chat: chat.clone(),
            tally: Tally::default(), plan: Vec::new(), peers: Vec::new(), error: None, reading: false, stale: false, all: false, soon: None,
        };
        agents.read(cx);
        agents
    }

    /// Something about a chat or a session changed: read again a moment after this is next drawn.
    pub fn changed(&mut self, cx: &mut Context<Self>) {
        self.stale = true;
        cx.notify();
    }

    fn read(&mut self, cx: &mut Context<Self>) {
        self.reading = true;
        self.stale = false;
        let (link, session, project) = (self.link.clone(), self.session.clone(), self.place.is_some().then_some(self.project));
        cx.spawn(async move |this, cx| {
            let (tally, plan, peers) = cx.background_executor().spawn(async move {
                (
                    link.call("chat.tally", json!({"session": session})),
                    link.call("chat.plan.get", json!({"session": session})),
                    project.map_or_else(|| Ok(json!({"peers": []})), |project| link.call("session.peers", json!({"project_id": project}))),
                )
            }).await;
            this.update(cx, |agents, cx| {
                agents.reading = false;
                agents.error = tally.as_ref().err().or(peers.as_ref().err()).map(|refused| refused.words());
                if let Ok(mut out) = tally {
                    agents.tally = serde_json::from_value(out["tally"].take()).unwrap_or_default();
                    if let Ok(chat) = serde_json::from_value(out["chat"].take()) {
                        agents.chat = chat;
                    }
                }
                // An engine from before plans answers that it knows no such op: no plan, then.
                if let Ok(mut out) = plan {
                    agents.plan = serde_json::from_value(out["steps"].take()).unwrap_or_default();
                }
                if let Ok(mut out) = peers {
                    agents.peers = serde_json::from_value(out["peers"].take()).unwrap_or_default();
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Reads again after a change, and every 5 s while the turn runs. Asked from `render`, so
    /// a tab nobody looks at asks nothing.
    fn refresh(&mut self, cx: &mut Context<Self>) {
        let working = self.chat.state == "working";
        if self.soon.is_none() && !self.reading && (self.stale || working) {
            let wait = Duration::from_millis(if self.stale { 300 } else { 5000 });
            self.soon = Some(cx.spawn(async move |this, cx| {
                cx.background_executor().timer(wait).await;
                this.update(cx, |agents, cx| {
                    agents.soon = None;
                    agents.read(cx);
                }).ok();
            }));
        }
    }
}

impl Render for Agents {
    fn render(&mut self, _: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        self.refresh(cx);
        let (chat, tally) = (&self.chat, &self.tally);
        let own = self.peers.iter().find(|peer| peer["session"].as_str() == Some(&self.session));
        let working = chat.state == "working";
        let (color, word, word_color) = match (chat.asks > 0, chat.state.as_str()) {
            (true, _) => (Some(accent()), "asks you".to_string(), accent()),
            (false, "working") => (Some(LIVE), "working".to_string(), INK3),
            (false, "idle") => (Some(INK3), "idle".to_string(), INK3),
            (false, other) => (None, other.to_string(), INK3),
        };
        let model = chat.model.as_deref().map(model_name).unwrap_or_else(|| "Claude".into());
        let mut list = div().w_full().flex().flex_col().px(px(16.)).pb(px(16.))
            .children(self.error.clone().map(|error| div().py(px(4.)).text_size(px(12.)).text_color(rgb(HELD)).child(SharedString::from(error))))
            .child(caps("This chat", ""))
            .child(head(color, self.session.clone(), format!("{model} · {word}"), word_color))
            // What it says it is doing is its plan's step under way, when it keeps a plan: said once, there.
            .children(own.and_then(|peer| peer["intent"].as_str()).filter(|_| !self.plan.iter().any(|step| step.state == StepState::Doing)).map(|intent| doing(intent.to_string())));
        for helper in &tally.helpers {
            list = list.child(helper_row(helper));
        }
        list = list.child(caps("Plan", ""));
        list = if self.plan.is_empty() { list.child(quiet("No plan written.")) } else { list.children(self.plan.iter().map(|at| step(at, working))) };
        if self.place.is_none() {
            return div().size_full().border_t_1().border_color(edge()).child(div().id("agents").size_full().overflow_y_scrollbar().child(list));
        }
        let mut others: Vec<&Value> = self.peers.iter().filter(|peer| peer["session"].as_str() != Some(&self.session)).collect();
        others.sort_by_key(|peer| match peer["state"].as_str() {
            _ if peer["claims_stale"] == true => 4,
            Some("blocked") => 0,
            Some("running") => 1,
            Some("idle") => 2,
            Some("spawning") => 3,
            _ => 4,
        });
        list = list.child(rule()).child(caps("Also in this project", &format!(" · {}", others.len())));
        if others.is_empty() {
            list = list.child(quiet("Nobody else."));
        }
        let shown = if self.all { others.len() } else { others.len().min(FEW) };
        for other in others.iter().take(shown) {
            list = list.child(peer(other));
        }
        if shown < others.len() {
            list = list.child(div().id("more-agents").pt(px(2.)).pb(px(6.)).text_size(px(12.)).text_color(rgb(INK2)).underline().cursor_pointer()
                .hover(|link| link.text_color(rgb(INK)))
                .child(SharedString::from(format!("{} more", others.len() - shown)))
                .on_click(cx.listener(|agents, _, _, cx| {
                    agents.all = true;
                    cx.notify();
                })));
        }
        div().size_full().border_t_1().border_color(edge()).child(div().id("agents").size_full().overflow_y_scrollbar().child(list))
    }
}

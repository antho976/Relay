//! The Agents tab: who works for this chat, the plan its agent keeps (`chat.plan`, read only:
//! the plan is the agent's), and who else works in its project. It reads when
//! it is shown, when the engine says a chat or a session changed, and every few seconds while
//! this chat's turn runs.
use crate::changes::ago;
use crate::chat::model_name;
use crate::icons::icon;
use crate::link::Link;
use crate::panel::{heading, quiet, tokens};
use crate::theme::*;
use gpui::{Context, Div, FontWeight, SharedString, Task, Window, div, prelude::*, px, relative, rgb};
use gpui_component::scroll::ScrollableElement as _;
use relay_bus::ops::chat::{ChatView, Step, StepState};
use relay_chat::{Tally, span};
use serde_json::{Value, json};
use std::sync::Arc;
use std::time::Duration;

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
    soon: Option<Task<()>>,
}

/// One agent: a mark of its state, its name, what it is, and what it took.
fn who(dot: Option<u32>, name: impl Into<SharedString>, role: impl Into<SharedString>, right: impl Into<SharedString>) -> Div {
    div().w_full().h(px(24.)).flex().items_center().gap(px(8.))
        .child(match dot {
            Some(color) => div().size(px(6.)).flex_none().rounded_full().bg(rgb(color)),
            None => div().size(px(6.)).flex_none().rounded_full().border_1().border_color(rgb(INK3)),
        })
        .child(div().flex_none().max_w(relative(0.55)).truncate().text_size(px(13.)).font_weight(FontWeight::MEDIUM).child(name.into()))
        .child(div().flex_1().min_w_0().truncate().text_size(px(12.)).text_color(rgb(INK3)).child(role.into()))
        .child(div().flex_none().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(right.into()))
}

/// A line under an agent's name: what it is doing.
fn doing(text: impl Into<SharedString>) -> Div {
    div().w_full().pl(px(14.)).pb(px(3.)).text_size(px(13.)).text_color(rgb(INK2)).child(text.into())
}

/// One step of the plan: done, under way or to do, and how many files it touches. The step
/// under way is lit only while the agent works.
fn step(step: &Step, working: bool) -> Div {
    let (mark, ink) = match step.state {
        StepState::Done => (icon("check", 12, INK3).into_any_element(), INK3),
        StepState::Doing => (div().size(px(6.)).rounded_full().bg(rgb(if working { LIVE } else { INK2 })).into_any_element(), INK),
        StepState::Todo => (div().size(px(6.)).rounded_full().border_1().border_color(rgb(INK3)).into_any_element(), INK2),
    };
    let files = match (step.state, step.files.len()) {
        (StepState::Done, _) | (_, 0) => String::new(),
        (_, 1) => "1 file".to_string(),
        (_, files) => format!("{files} files"),
    };
    div().w_full().py(px(3.)).flex().items_start().gap(px(8.))
        .child(div().w(px(12.)).h(px(19.)).flex_none().flex().items_center().justify_center().child(mark))
        .child(div().flex_1().min_w_0().line_clamp(2).text_size(px(13.)).text_color(rgb(ink)).child(SharedString::from(step.text.clone())))
        .child(div().flex_none().h(px(19.)).flex().items_center().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(files))
}

/// The files an agent holds, by name.
fn holds(peer: &Value) -> Option<Div> {
    let names: Vec<&str> = peer["claimed"].as_array()?.iter().filter_map(|path| path.as_str()).map(|path| path.rsplit('/').next().unwrap_or(path)).collect();
    (!names.is_empty()).then(|| {
        div().w_full().pl(px(14.)).pb(px(3.)).flex().items_center().gap(px(6.))
            .child(icon("lock", 12, INK3))
            .child(div().flex_1().min_w_0().truncate().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(names.join(", "))))
    })
}

impl Agents {
    pub fn new(link: Arc<Link>, chat: &ChatView, project: Option<&str>, cx: &mut Context<Self>) -> Self {
        let mut agents = Agents {
            link, session: chat.session.clone(), project: chat.project_id, place: project.map(|project| project.to_string().into()), chat: chat.clone(),
            tally: Tally::default(), plan: Vec::new(), peers: Vec::new(), error: None, reading: false, stale: false, soon: None,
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
        let state = match chat.state.as_str() {
            "working" | "idle" => String::new(),
            other => format!(" · {other}"),
        };
        let took = tally.model_ms + tally.tools_ms + tally.waiting_ms;
        let mut right = if took > 0 { span(took) } else { String::new() };
        if tally.measured > 0 {
            right = format!("{right}   {} tokens", tokens(tally.tokens_out));
        }
        let mut list = div().w_full().flex().flex_col().px(px(16.)).pb(px(16.))
            .children(self.error.clone().map(|error| div().py(px(4.)).text_size(px(12.)).text_color(rgb(HELD)).child(SharedString::from(error))))
            .child(heading("Agents", ""))
            .child(who(
                if chat.asks > 0 { Some(accent()) } else if chat.state == "working" { Some(LIVE) } else { None },
                self.session.clone(), format!("lead · {}{state}", chat.model.as_deref().map(model_name).unwrap_or_else(|| "Claude".into())), right,
            ))
            // What it says it is doing is its plan's step under way, when it keeps a plan: said once, there.
            .children(own.and_then(|peer| peer["intent"].as_str()).filter(|_| !self.plan.iter().any(|step| step.state == StepState::Doing)).map(|intent| doing(intent.to_string())))
            .children(own.and_then(holds));
        for helper in &tally.helpers {
            let running = matches!(helper.state.as_str(), "started" | "working");
            let calls = format!("{} {}", helper.tools, if helper.tools == 1 { "call" } else { "calls" });
            list = list
                .child(who(
                    if running { Some(LIVE) } else if helper.state == "failed" { Some(HELD) } else { None },
                    if helper.description.is_empty() { "Helper".to_string() } else { helper.description.clone() },
                    if helper.kind.is_empty() { "helper".to_string() } else { format!("helper · {}", helper.kind) },
                    if helper.ms == 0 && helper.tokens == 0 { String::new() } else { format!("{}   {} tokens", span(helper.ms), tokens(helper.tokens)) },
                ))
                .child(doing(match (&helper.tool, running) {
                    (Some(tool), true) => format!("{tool}, {calls} so far"),
                    (_, true) => "Starting".to_string(),
                    (_, false) => format!("{}, {calls}", helper.state),
                }));
        }
        let done = self.plan.iter().filter(|step| step.state == StepState::Done).count();
        list = list.child(heading("Plan", if self.plan.is_empty() { String::new() } else { format!("{done} of {}", self.plan.len()) }));
        list = if self.plan.is_empty() { list.child(quiet("No plan written.")) } else { list.children(self.plan.iter().map(|at| step(at, chat.state == "working"))) };
        let Some(place) = self.place.clone() else {
            return div().size_full().border_t_1().border_color(edge()).child(div().id("agents").size_full().overflow_y_scrollbar().child(list));
        };
        let live = |peer: &Value| matches!(peer["state"].as_str(), Some("running" | "idle" | "blocked" | "spawning"));
        let others: Vec<&Value> = self.peers.iter().filter(|peer| peer["session"].as_str() != Some(&self.session)).collect();
        let asleep = others.iter().filter(|peer| !live(peer)).count();
        list = list.child(heading("Also in this project", place));
        for peer in others.iter().filter(|peer| live(peer)) {
            list = list
                .child(who(
                    match peer["state"].as_str() {
                        Some("running") => Some(LIVE),
                        Some("blocked") => Some(accent()),
                        _ => None,
                    },
                    peer["session"].as_str().unwrap_or_default().to_string(),
                    format!("{} · {}", peer["role"].as_str().unwrap_or("agent"), peer["branch"].as_str().unwrap_or_default()),
                    peer["last_output_at"].as_str().map(ago).unwrap_or_default(),
                ))
                .children(peer["intent"].as_str().map(|intent| doing(intent.to_string())))
                .children(holds(peer));
        }
        list = match (others.len() - asleep, asleep) {
            (0, 0) => list.child(quiet("Nobody else.")),
            (0, asleep) => list.child(quiet(format!("Nobody else is working. {asleep} asleep."))),
            (_, 0) => list,
            (_, asleep) => list.child(quiet(format!("{asleep} more asleep."))),
        };
        div().size_full().border_t_1().border_color(edge()).child(div().id("agents").size_full().overflow_y_scrollbar().child(list))
    }
}

//! The Agents tab: the chat in view, how it stands and what it last said, its helpers and the
//! plan its agent keeps (`chat.plan`, read only: the plan is the agent's), then the project's
//! other chats by their titles, each with how it stands. It reads when it is shown, when the
//! engine says a chat or a session changed, and every few seconds while this chat's turn runs.
use crate::chat::model_name;
use crate::icons::icon;
use crate::link::Link;
use crate::panel::quiet;
use crate::theme::*;
use gpui::{Context, Div, FontWeight, SharedString, Task, Window, div, prelude::*, px, rgb};
use gpui_component::scroll::ScrollableElement as _;
use relay_bus::ops::chat::{ChatView, Step, StepState};
use relay_chat::{Helper, Tally, span};
use serde_json::{Value, json};
use std::sync::Arc;
use std::time::Duration;

/// The other chats of the project listed before "more".
const FEW: usize = 6;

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
    /// The project's chats, which say what each of them is called and last said.
    chats: Vec<ChatView>,
    error: Option<String>,
    reading: bool,
    stale: bool,
    /// Every other agent of the project is listed, not the first few.
    all: bool,
    /// The helpers that are done are listed, not counted.
    helpers: bool,
    soon: Option<Task<()>>,
}

/// One step of the plan: a check once done, a filled dot for the step under way (green while
/// the agent works), an empty ring for a step to do.
fn step(step: &Step, working: bool) -> Div {
    let (mark, ink) = match step.state {
        StepState::Done => (icon("check", 12, INK3).into_any_element(), INK3),
        StepState::Doing => (div().size(px(6.)).rounded_full().bg(rgb(if working { LIVE } else { INK })).into_any_element(), INK),
        StepState::Todo => (div().size(px(6.)).rounded_full().border_1().border_color(rgb(INK3)).into_any_element(), INK2),
    };
    div().w_full().py(px(4.)).flex().items_start().gap(px(10.))
        .child(div().w(px(12.)).h(px(21.)).flex_none().flex().items_center().justify_center().child(mark))
        .child(div().flex_1().min_w_0().line_clamp(2).text_ellipsis().text_size(px(14.)).line_height(px(21.)).text_color(rgb(ink)).child(SharedString::from(step.text.clone())))
        // A step split off to a chat of its own: which one, as it is named among the others below.
        .children(step.chat.clone().map(|chat| div().flex_none().text_size(px(13.)).line_height(px(21.)).text_color(rgb(INK2)).child(SharedString::from(chat))))
}

/// A helper of the chat's turn: a chevron while it runs, a check when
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
    div().w_full().min_w_0().py(px(3.)).flex().items_center().gap(px(8.))
        .child(icon(mark, 14, if helper.state == "failed" { HELD } else { INK3 }))
        .child(div().flex_none().text_size(px(14.)).text_color(rgb(INK)).child(SharedString::from(name)))
        .child(div().flex_1().min_w_0().truncate().text_size(px(13.5)).text_color(rgb(INK2)).child(SharedString::from(parts.join(" · "))))
}

/// How a chat or an agent stands, in words and their ink, and where it lists: what asks the
/// person first, then what works, then the rest by when it was last heard of.
fn stands(chat: Option<&ChatView>, peer: &Value) -> (u8, String, u32) {
    let when = chat.map(|chat| chat.updated_at.as_str()).or(peer["last_output_at"].as_str()).and_then(relay_chat::millis).map(|ms| crate::meters::when(ms / 1000));
    let last = |word: &str| when.as_ref().map_or_else(|| word.to_string(), |when| format!("{word} {when}"));
    // One idle for half a day, parked or gone holds nothing any more (`claims_stale`).
    match peer["state"].as_str().filter(|_| peer["claims_stale"] != true) {
        _ if chat.is_some_and(|chat| chat.asks > 0) => (0, "Asks you".into(), accent()),
        Some("blocked") => (0, "Asks you".into(), accent()),
        Some("running") => (1, "Working".into(), LIVE),
        Some("spawning") => (1, "Starting".into(), INK2),
        _ if chat.is_some_and(|chat| chat.cut) => (2, last("Cut off"), HELD),
        _ => (2, last(if chat.is_some_and(|chat| chat.state == "new") { "Started" } else { "Finished" }), INK2),
    }
}

/// The first lines of what a chat last said, plain: the marks of its Markdown left out.
fn said(preview: &str) -> String {
    preview.replace("**", "").replace('`', "").trim().trim_start_matches(['#', '-', '>', ' ']).to_string()
}

/// A part of the tab, named.
fn part(name: impl Into<SharedString>) -> Div {
    div().w_full().pt(px(36.)).pb(px(10.)).text_size(px(17.)).font_weight(FontWeight::SEMIBOLD).child(name.into())
}

/// Another chat of the project: its title, what it does or last said, how it stands, and the
/// name agents and branches know it by.
fn other(chat: Option<&ChatView>, peer: &Value) -> Div {
    let session = peer["session"].as_str().unwrap_or_default();
    let title = chat.map_or(session, |chat| chat.title.as_str()).to_string();
    let (order, word, ink) = stands(chat, peer);
    // At work, what it is doing and the folders it holds files in; at rest, what it last said.
    let mut folders: Vec<&str> = peer["claimed"].as_array().into_iter().flatten().filter(|_| peer["claims_stale"] != true).filter_map(|path| path.as_str()?.rsplit_once('/').map(|(dir, _)| dir)).collect();
    folders.sort_unstable();
    folders.dedup();
    let intent = peer["intent"].as_str().filter(|intent| !intent.is_empty() && order < 2).map(str::to_string);
    let mut says: Vec<String> = intent.or_else(|| chat.and_then(|chat| chat.preview.as_deref()).map(said).filter(|said| !said.is_empty())).into_iter().collect();
    if !folders.is_empty() {
        says.push(format!("In {}", folders.into_iter().take(2).collect::<Vec<_>>().join(", ")));
    }
    let named = title != session;
    div().w_full().min_w_0().py(px(14.)).flex().gap(px(24.)).border_t_1().border_color(edge())
        .child(div().flex_1().min_w_0().flex().flex_col().gap(px(3.))
            .child(div().truncate().text_size(px(14.5)).line_height(px(21.)).font_weight(FontWeight::MEDIUM).child(SharedString::from(title)))
            .children(says.into_iter().map(|line| div().max_w(px(560.)).line_clamp(2).text_ellipsis().text_size(px(13.5)).line_height(px(20.)).text_color(rgb(INK2)).child(SharedString::from(line)))))
        .child(div().flex_none().flex().flex_col().items_end().gap(px(3.))
            .child(div().text_size(px(13.5)).line_height(px(21.)).text_color(rgb(ink)).child(SharedString::from(word)))
            .children(named.then(|| div().text_size(px(12.5)).line_height(px(20.)).text_color(rgb(INK2)).child(SharedString::from(session.to_string())))))
}

impl Agents {
    pub fn new(link: Arc<Link>, chat: &ChatView, project: Option<&str>, cx: &mut Context<Self>) -> Self {
        let mut agents = Agents {
            link, session: chat.session.clone(), project: chat.project_id, place: project.map(|project| project.to_string().into()), chat: chat.clone(),
            tally: Tally::default(), plan: Vec::new(), peers: Vec::new(), chats: Vec::new(), error: None, reading: false, stale: false, all: false, helpers: false, soon: None,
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
            let (tally, plan, peers, chats) = cx.background_executor().spawn(async move {
                (
                    link.call("chat.tally", json!({"session": session})),
                    link.call("chat.plan.get", json!({"session": session})),
                    project.map_or_else(|| Ok(json!({"peers": []})), |project| link.call("session.peers", json!({"project_id": project}))),
                    project.and_then(|project| link.call("chat.list", json!({"project_id": project})).ok()),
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
                if let Some(mut out) = chats {
                    agents.chats = serde_json::from_value(out["chats"].take()).unwrap_or_default();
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
        let model = chat.model.as_deref().map(model_name).unwrap_or_else(|| "Claude".into());
        let when = || relay_chat::millis(&chat.updated_at).map_or_else(String::new, |ms| format!(" {}", crate::meters::clock(ms / 1000)));
        let (word, ink) = match chat.state.as_str() {
            _ if chat.asks > 0 => ("Waiting for you".to_string(), accent()),
            "working" => (format!("Working now with {model}"), INK2),
            "new" => (format!("Nothing asked yet, on {model}"), INK2),
            _ if chat.cut => (format!("Cut off{} with {model}", when()), HELD),
            _ => (format!("Finished{} with {model}", when()), INK2),
        };
        let mut list = div().w_full().flex().flex_col().px(px(28.)).pt(px(24.)).pb(px(28.))
            .children(self.error.clone().map(|error| div().pb(px(12.)).text_size(px(13.)).text_color(rgb(HELD)).child(SharedString::from(error))))
            .child(div().w_full().line_clamp(2).text_ellipsis().text_size(px(23.)).line_height(px(30.)).font_weight(FontWeight::SEMIBOLD).child(SharedString::from(chat.title.clone())))
            .child(div().w_full().pt(px(4.)).flex().gap(px(16.)).text_size(px(13.5)).text_color(rgb(INK2))
                .child(div().flex_1().min_w_0().text_color(rgb(ink)).child(SharedString::from(word)))
                .children((chat.title != self.session).then(|| div().flex_none().text_size(px(12.5)).child(SharedString::from(self.session.clone())))));
        // What it says it is doing is its plan's step under way, when it keeps a plan: said once,
        // there. At rest, what it last said.
        let doing = own.and_then(|peer| peer["intent"].as_str()).filter(|intent| working && !intent.is_empty() && !self.plan.iter().any(|step| step.state == StepState::Doing)).map(str::to_string);
        let says = doing.or_else(|| chat.preview.as_deref().filter(|_| !working).map(said).filter(|said| !said.is_empty()));
        list = list.children(says.map(|says| div().w_full().max_w(px(620.)).pt(px(18.)).text_size(px(15.)).line_height(px(24.)).child(SharedString::from(says))));
        // The helpers done are counted, a press away; one that runs or failed is always listed.
        let (done, others): (Vec<&Helper>, Vec<&Helper>) = tally.helpers.iter().partition(|helper| helper.state == "completed");
        if !tally.helpers.is_empty() {
            list = list.child(div().h(px(14.)));
        }
        for helper in others {
            list = list.child(helper_row(helper));
        }
        if !done.is_empty() {
            let count = if done.len() == 1 { "One helper, done".to_string() } else { format!("{} helpers, done", done.len()) };
            list = list.child(div().id("helpers").h(px(30.)).px(px(6.)).mx(px(-8.)).flex().items_center().gap(px(8.)).rounded(px(7.)).cursor_pointer().border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
                .text_size(px(14.)).text_color(rgb(INK2)).hover(|s| s.text_color(rgb(INK)))
                .child(icon("check", 15, INK2)).child(SharedString::from(count)).child(icon(if self.helpers { "chevron-up" } else { "chevron-down" }, 13, INK2))
                .on_click(cx.listener(|agents, _, _, cx| {
                    agents.helpers = !agents.helpers;
                    cx.notify();
                })));
            if self.helpers {
                list = list.child(div().w_full().pl(px(22.)).flex().flex_col().children(done.into_iter().map(helper_row)));
            }
        }
        if !self.plan.is_empty() {
            list = list.child(part("Plan")).children(self.plan.iter().map(|at| step(at, working)));
        }
        let Some(place) = &self.place else {
            return div().size_full().border_t_1().border_color(edge()).child(div().id("agents").size_full().overflow_y_scrollbar().child(list));
        };
        let mut others: Vec<(Option<&ChatView>, &Value)> = self.peers.iter().filter(|peer| peer["session"].as_str() != Some(&self.session))
            .map(|peer| (self.chats.iter().find(|chat| Some(chat.session.as_str()) == peer["session"].as_str()), peer)).collect();
        let heard = |(chat, peer): &(Option<&ChatView>, &Value)| chat.map(|chat| chat.updated_at.clone()).or(peer["last_output_at"].as_str().map(str::to_string)).unwrap_or_default();
        others.sort_by(|a, b| stands(a.0, a.1).0.cmp(&stands(b.0, b.1).0).then_with(|| heard(b).cmp(&heard(a))));
        list = list.child(part(format!("Other chats in {place}")));
        if others.is_empty() {
            list = list.child(quiet("Nobody else."));
        }
        let shown = if self.all { others.len() } else { others.len().min(FEW) };
        for (chat, peer) in others.iter().take(shown) {
            list = list.child(other(*chat, peer));
        }
        if shown < others.len() {
            list = list.child(div().w_full().border_t_1().border_color(edge()).pt(px(8.)).child(div().id("more-agents").w_auto().h(px(32.)).flex().items_center().gap(px(6.)).text_size(px(14.)).text_color(rgb(INK2)).cursor_pointer().rounded(px(7.)).border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
                .hover(|link| link.text_color(rgb(INK)))
                .child(SharedString::from(format!("{} more", others.len() - shown))).child(icon("chevron-down", 13, INK2))
                .on_click(cx.listener(|agents, _, _, cx| {
                    agents.all = true;
                    cx.notify();
                }))));
        }
        div().size_full().border_t_1().border_color(edge()).child(div().id("agents").size_full().overflow_y_scrollbar().child(list))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_chat_that_asks_lists_first_and_one_long_idle_works_on_nothing() {
        let peer = |state: &str, stale: bool| json!({"session": "spry-walrus", "state": state, "claims_stale": stale});
        assert_eq!(stands(None, &peer("blocked", false)), (0, "Asks you".into(), accent()));
        assert_eq!(stands(None, &peer("running", false)).0, 1);
        assert_eq!(stands(None, &peer("running", true)), (2, "Finished".into(), INK2));
    }

    #[test]
    fn what_a_chat_last_said_reads_without_its_marks() {
        assert_eq!(said("## **Done.** The `bus` test passes"), "Done. The bus test passes");
    }
}

//! One chat: what was said, the work between in stretches, what waits for a yes, the line of
//! what is happening now, and the field.
//!
//! What a row says is `relay_chat`'s (`rows`, `status`); here it is only drawn.
use crate::icons::icon;
use crate::link::{Link, Refused};
use crate::theme::*;
use gpui::{
    AnyElement, Context, Div, Entity, ExternalPaths, FontWeight, MouseButton, ObjectFit, RenderImage, SharedString, Stateful, Subscription, Task, Window, div, img, prelude::*, px,
    relative, rgb,
};
use gpui_component::input::{InputEvent, Paste, Textarea, TextareaState};
use gpui_component::message_scroller::{MessageScroller, MessageScrollerState};
use gpui_component::text::TextView;
use relay_bus::ops::chat::ChatView;
use relay_chat::{CallState, Event, ItemKind, Row, Screen, Step, What, Work};
use serde_json::{Value, json};
use std::collections::HashMap;
use std::sync::Arc;
use std::time::{Duration, SystemTime, UNIX_EPOCH};

/// The chat column's width, as the design has it.
const COLUMN: f32 = 720.;

/// An event as the engine sends it.
pub type Heard = (i64, String, Event);

pub fn heard(value: &Value) -> Option<Heard> {
    Some((value["seq"].as_i64()?, value["at"].as_str()?.to_string(), serde_json::from_value(value["event"].clone()).ok()?))
}

/// A `design.draw` call of the chat's agent that has not answered yet.
pub enum Draw {
    /// Its input as far as it is written.
    Writing(String),
    /// Its input is whole and the engine runs it.
    Runs,
}

pub struct Pane {
    link: Arc<Link>,
    pub view: ChatView,
    screen: Screen,
    rows: Vec<Row>,
    list: Entity<MessageScrollerState>,
    /// Stretches of work the person opened or shut; the others are open while they run.
    opened: HashMap<i64, bool>,
    /// The charts among what was said, by the text's event and their place in it: made when
    /// first drawn, kept so they are not read again at every frame.
    charts: HashMap<(i64, usize), Entity<crate::chart::Card>>,
    input: Entity<TextareaState>,
    /// Pictures pasted or dropped on the field, to go with its words.
    held: Entity<crate::attach::Held>,
    /// The pictures of messages, made small when first drawn (`None` until then, and for a
    /// file that is gone); given back when the chat leaves the window.
    small: HashMap<String, Option<Arc<RenderImage>>>,
    /// The field's placeholder as last set.
    hint: &'static str,
    /// The model of this PC it runs on, by name: it answers about the person's data and reads
    /// no folder.
    local: Option<String>,
    loading: bool,
    /// Relay holds more of this chat than is shown.
    earlier: bool,
    /// Events that came while the page was being read.
    early: Vec<Heard>,
    error: Option<String>,
    /// Repaints the times once a second, only while a turn runs.
    ticker: Option<Task<()>>,
    _subs: Vec<Subscription>,
}

fn now_ms() -> i64 {
    SystemTime::now().duration_since(UNIX_EPOCH).map_or(0, |d| d.as_millis() as i64)
}

/// How long from `since` to `until`, or to now.
fn took(since: &str, until: Option<&str>) -> Option<u64> {
    let from = relay_chat::millis(since)?;
    let to = until.map_or_else(|| Some(now_ms()), relay_chat::millis)?;
    Some((to - from).max(0) as u64)
}

/// A model's id as a person says it: `claude-fable-5-2` is "Fable 5.2".
pub fn model_name(model: &str) -> String {
    let name = model.strip_prefix("claude-").unwrap_or(model);
    let (family, version) = name.split_once('-').unwrap_or((name, ""));
    let version: Vec<&str> = version.split('-').filter(|part| (1..=2).contains(&part.len()) && part.chars().all(|c| c.is_ascii_digit())).collect();
    let mut family = family.to_string();
    if let Some(first) = family.get_mut(0..1) {
        first.make_ascii_uppercase();
    }
    if version.is_empty() { family } else { format!("{family} {}", version.join(".")) }
}

/// A quiet key: words on nothing, a ground under the pointer.
pub fn key(id: impl Into<gpui::ElementId>, label: impl Into<SharedString>) -> Stateful<Div> {
    div().id(id).h(px(28.)).px(px(9.)).rounded(px(8.)).flex().flex_none().items_center().gap(px(6.)).text_size(px(13.)).font_weight(FontWeight::MEDIUM)
        .text_color(rgb(INK2)).cursor_pointer().border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).hover(|s| s.bg(rgb(HOVER)).text_color(rgb(INK))).child(label.into())
}

/// The one filled key of a surface.
pub fn primary(id: impl Into<gpui::ElementId>, label: impl Into<SharedString>) -> Stateful<Div> {
    div().id(id).h(px(28.)).px(px(12.)).rounded(px(8.)).flex().flex_none().items_center().text_size(px(13.)).font_weight(FontWeight::MEDIUM)
        .bg(rgb(INK)).text_color(rgb(GROUND)).cursor_pointer().tab_index(0).focus_visible(ring).hover(|s| s.bg(rgb(0xFFFFFF))).child(label.into())
}

impl Pane {
    pub fn new(link: Arc<Link>, view: ChatView, local: Option<String>, window: &mut Window, cx: &mut Context<Self>) -> Self {
        let input = cx.new(|cx| TextareaState::new(window, cx).auto_grow(1, 10).submit_on_enter(true));
        let subs = vec![cx.subscribe_in(&input, window, |pane: &mut Pane, _, event: &InputEvent, window, cx| {
            if let InputEvent::PressEnter { shift: false, .. } = event {
                pane.send(window, cx);
            }
        })];
        let list = cx.new(|cx| MessageScrollerState::new(1, cx));
        let mut pane = Pane {
            link, view, screen: Screen::of(std::iter::empty()), rows: Vec::new(), list, opened: HashMap::new(), charts: HashMap::new(), input, held: cx.new(|_| crate::attach::Held::default()), small: HashMap::new(), hint: "", local, loading: true, earlier: false,
            early: Vec::new(), error: None, ticker: None, _subs: subs,
        };
        pane.load(None, cx);
        pane
    }

    pub fn focus(&self, window: &mut Window, cx: &mut Context<Self>) {
        self.input.update(cx, |input, cx| input.focus(window, cx));
    }

    /// Reads the chat's last page, or with `before` the page that ends before that event.
    fn load(&mut self, before: Option<i64>, cx: &mut Context<Self>) {
        let (link, session) = (self.link.clone(), self.view.session.clone());
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move {
                link.call("chat.get", match before {
                    Some(before) => json!({"session": session, "before": before}),
                    None => json!({"session": session}),
                })
            }).await;
            this.update(cx, |pane, cx| pane.loaded(got, before.is_some(), cx)).ok();
        }).detach();
    }

    fn loaded(&mut self, got: Result<Value, Refused>, earlier_page: bool, cx: &mut Context<Self>) {
        self.loading = false;
        match got {
            Ok(mut result) => {
                let events: Vec<Heard> = result["events"].as_array().into_iter().flatten().filter_map(heard).collect();
                let page = Screen::of(events.iter().map(|(seq, at, event)| (*seq, at.as_str(), event)));
                self.earlier = result["earlier"] == true;
                self.error = None;
                if earlier_page {
                    // An older page goes before what is shown. A call that runs across the two
                    // pages reads as cut in the older one: its answer is in the newer.
                    let shown = std::mem::take(&mut self.screen.items);
                    self.screen.items = page.items;
                    self.screen.items.extend(shown);
                } else {
                    if let Ok(view) = serde_json::from_value::<ChatView>(result["chat"].take()) {
                        self.view = view;
                    }
                    self.screen = page;
                    for (seq, at, event) in std::mem::take(&mut self.early) {
                        if seq > self.screen.seq {
                            self.screen.apply(seq, &at, &event);
                        }
                    }
                }
            }
            Err(refused) => self.error = Some(refused.words()),
        }
        self.changed(cx);
    }

    /// Events of this chat, as they happen.
    pub fn heard(&mut self, events: Vec<Heard>, cx: &mut Context<Self>) {
        if self.loading {
            self.early.extend(events);
            return;
        }
        for (seq, at, event) in &events {
            if *seq > self.screen.seq {
                self.screen.apply(*seq, at, event);
            }
        }
        self.changed(cx);
    }

    /// The drawing the chat's agent is making in the turn under way, until its call answers.
    pub fn drawing(&self) -> Option<Draw> {
        if !self.screen.working {
            return None;
        }
        // The turn's last call to design.draw, by the name Claude Code gives the tool or the op's own.
        self.screen.items.iter().rev().take_while(|item| !matches!(item.kind, ItemKind::User { .. })).find_map(|item| match &item.kind {
            ItemKind::Call { name, writing, state, .. } if item.parent.is_none() && matches!(name.as_str(), "mcp__relay__design_draw" | "design.draw") => Some(match state {
                CallState::Writing => Some(Draw::Writing(writing.clone())),
                CallState::Running | CallState::Asking => Some(Draw::Runs),
                _ => None,
            }),
            _ => None,
        }).flatten()
    }

    /// The engine dropped events: what is shown may have holes.
    pub fn reload(&mut self, cx: &mut Context<Self>) {
        self.loading = true;
        self.load(None, cx);
    }

    /// The rows follow the screen; the list is told only about the rows that differ: the last
    /// ones as a reply is written, the first ones when an older page is put before them. What
    /// is in view stays where it is either way.
    fn changed(&mut self, cx: &mut Context<Self>) {
        let rows = relay_chat::rows(&self.screen, &self.view.worktree);
        let (old, new) = (self.rows.len(), rows.len());
        let head = self.rows.iter().zip(&rows).take_while(|(a, b)| a == b).count();
        let tail = self.rows[head..].iter().rev().zip(rows[head..].iter().rev()).take_while(|(a, b)| a == b).count();
        self.rows = rows;
        if head + tail < old || head + tail < new {
            // Row 0 of the list is the head above the first message.
            self.list.update(cx, |list, cx| {
                list.splice(head + 1..old - tail + 1, new - head - tail, cx);
            });
        }
        if self.screen.working && self.ticker.is_none() {
            self.ticker = Some(cx.spawn(async move |this, cx| {
                loop {
                    cx.background_executor().timer(Duration::from_secs(1)).await;
                    if this.update(cx, |_, cx| cx.notify()).is_err() {
                        break;
                    }
                }
            }));
        } else if !self.screen.working {
            self.ticker = None;
        }
        cx.notify();
    }

    fn call(&mut self, op: &'static str, payload: Value, cx: &mut Context<Self>) {
        let link = self.link.clone();
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call(op, payload) }).await;
            this.update(cx, |pane, cx| {
                pane.error = got.err().map(|refused| refused.words());
                cx.notify();
            }).ok();
        }).detach();
    }

    fn send(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let text = self.input.read(cx).value().trim().to_string();
        if text.is_empty() && self.held.read(cx).is_empty() {
            return;
        }
        self.input.update(cx, |input, cx| input.set_value("", window, cx));
        let pictures = self.held.update(cx, |held, cx| held.send(window, cx));
        if pictures.is_empty() {
            return self.call("chat.write", json!({"session": self.view.session, "text": text}), cx);
        }
        // The engine copies them into the chat's folder: a paste's own file goes once it has.
        let (link, ask) = (self.link.clone(), json!({"session": self.view.session, "text": text, "pictures": pictures.iter().map(|one| one.path.clone()).collect::<Vec<_>>()}));
        cx.spawn(async move |this, cx| {
            let (got, pictures) = cx.background_executor().spawn(async move {
                let got = link.call("chat.write", ask);
                if got.is_ok() {
                    pictures.iter().for_each(crate::attach::One::done);
                }
                (got, pictures)
            }).await;
            this.update(cx, |pane, cx| {
                pane.error = got.err().map(|refused| {
                    pane.held.update(cx, |held, cx| held.back(pictures, cx));
                    refused.words()
                });
                cx.notify();
            }).ok();
        }).detach();
    }

    /// The chat leaves the window: the pictures made small for it are given back.
    pub fn leave(&mut self, window: &mut Window) {
        for (_, small) in self.small.drain() {
            if let Some(small) = small {
                let _ = window.drop_image(small);
            }
        }
    }

    /// A message's pictures, small: each is read and made small off the window's thread the
    /// first time its row is drawn, on a plate of the height it will have. A press opens the
    /// file itself in the machine's own viewer.
    fn pictures(&mut self, seq: i64, pictures: &[String], cx: &mut Context<Self>) -> Option<Div> {
        if pictures.is_empty() {
            return None;
        }
        let mut strip = div().max_w(relative(0.82)).flex().flex_wrap().justify_end().gap(px(6.));
        for (at, path) in pictures.iter().enumerate() {
            if !self.small.contains_key(path) {
                self.small.insert(path.clone(), None);
                let file = std::path::PathBuf::from(path);
                let path = path.clone();
                cx.spawn(async move |this, cx| {
                    let made = cx.background_executor().spawn(async move { crate::attach::small(&file, 640) }).await;
                    this.update(cx, |pane, cx| {
                        pane.small.insert(path, made);
                        cx.notify();
                    }).ok();
                }).detach();
            }
            let file = std::path::PathBuf::from(path);
            let plate = div().id(("picture", (seq as u64) << 4 | at as u64)).h(px(150.)).flex_none().rounded(px(10.)).bg(rgb(CONTROL)).border_1().border_color(edge()).overflow_hidden().cursor_pointer()
                .on_click(cx.listener(move |_, _, _, cx| {
                    let file = file.clone();
                    cx.background_executor().spawn(async move {
                        use std::process::{Command, Stdio};
                        let _ = Command::new("xdg-open").arg(&file).stdin(Stdio::null()).stdout(Stdio::null()).stderr(Stdio::null()).status();
                    }).detach();
                }));
            strip = strip.child(match self.small.get(path).cloned().flatten() {
                // As wide as its shape asks at this height; a very wide one is cut at its sides.
                Some(small) => {
                    let size = small.size(0);
                    let wide = 150. * size.width.0 as f32 / (size.height.0 as f32).max(1.);
                    plate.w(px(wide.clamp(60., 420.))).child(img(small).size_full().object_fit(ObjectFit::Cover))
                }
                None => plate.w(px(150.)),
            });
        }
        Some(strip)
    }

    fn stop(&mut self, cx: &mut Context<Self>) {
        self.call("chat.stop", json!({"session": self.view.session}), cx);
    }

    /// Yes or no to an ask. What Claude asked is the chat's to answer; an exception an agent
    /// asked Relay for is a guardrail's, and its yes can last the chat (`lasting`); a call a
    /// guardrail holds is a guardrail's too, and its yes is for that call alone.
    fn answer(&mut self, ask: &str, allow: bool, lasting: bool, cx: &mut Context<Self>) {
        let held = ask.strip_prefix("hold-").and_then(|id| id.parse::<i64>().ok());
        match held.or_else(|| ask.strip_prefix("guardrail-").and_then(|id| id.parse::<i64>().ok())) {
            Some(hold) if allow && held.is_some() => self.call("guardrail.confirm", json!({"hold_id": hold}), cx),
            Some(hold) if allow => self.call("guardrail.confirm", json!({"hold_id": hold, "scope": if lasting { "session" } else { "once" }}), cx),
            Some(hold) => self.call("guardrail.reject", json!({"hold_id": hold, "reason": "Denied from the chat"}), cx),
            None => self.call("chat.answer", json!({"session": self.view.session, "ask": ask, "allow": allow}), cx),
        }
    }

    /// The person's data changed: the charts drawn from it read again when next drawn.
    pub fn told(&mut self, event: &str, cx: &mut Context<Self>) {
        for card in self.charts.values() {
            card.update(cx, |card, cx| card.told(event, cx));
        }
    }

    /// What was said with charts in it: its words, and each chart where its block stood.
    fn said_with_charts(&mut self, seq: i64, text: &str, cx: &mut Context<Self>) -> Div {
        let mut said = div().w_full().flex().flex_col().gap(px(8.)).text_color(rgb(INK));
        for (at, piece) in relay_chat::chart::pieces(text).into_iter().enumerate() {
            said = match piece {
                relay_chat::chart::Piece::Text(words) => said.child(TextView::markdown(gpui::ElementId::Name(format!("said-{seq}-{at}").into()), SharedString::from(words)).selectable(true)),
                relay_chat::chart::Piece::Chart(spec) => {
                    // The same block keeps its card; one rewritten while it streams gets a new one.
                    let link = self.link.clone();
                    let card = match self.charts.get(&(seq, at)).filter(|card| card.read(cx).spec == spec) {
                        Some(card) => card.clone(),
                        None => {
                            let card = cx.new(|_| crate::chart::Card::new(link, spec));
                            self.charts.insert((seq, at), card.clone());
                            card
                        }
                    };
                    said.child(card)
                }
            };
        }
        said
    }

    fn row(&mut self, ix: usize, _: &mut Window, cx: &mut Context<Self>) -> AnyElement {
        let row = ix.checked_sub(1).and_then(|at| self.rows.get(at)).cloned();
        let body: AnyElement = match &row {
            None => self.head(cx).into_any_element(),
            Some(Row::User { seq, text, from, about, pictures }) => match from {
                // What the words are about, when they were written on a design: over them, small.
                // Then the pictures sent with them, and the words when there are any.
                relay_chat::Who::Person => div().w_full().flex().flex_col().items_end().gap(px(4.))
                    .children(about.clone().map(|about| div().max_w(relative(0.82)).pr(px(4.)).flex().items_center().gap(px(6.)).text_size(px(12.)).text_color(rgb(INK3))
                        .child(icon("pen-tool", 12, INK3)).child(div().min_w_0().truncate().child(SharedString::from(about)))))
                    .children(self.pictures(*seq, pictures, cx))
                    .children((!text.is_empty()).then(|| div().max_w(relative(0.82)).px(px(14.)).py(px(9.)).rounded(px(14.)).bg(rgb(CONTROL)).text_color(rgb(INK)).child(SharedString::from(text.clone()))))
                    .into_any_element(),
                // Relay's own words to the agent: mail it handed over, a wake.
                relay_chat::Who::Relay => div().w_full().text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(relay_chat::relayed(text))).into_any_element(),
            },
            Some(Row::Text { seq, text, .. }) if text.contains("```chart") => self.said_with_charts(*seq, text, cx).into_any_element(),
            Some(Row::Text { seq, text, .. }) => div().w_full().text_color(rgb(INK))
                .child(TextView::markdown(("said", *seq as u64), SharedString::from(text.clone())).selectable(true)).into_any_element(),
            Some(Row::Work(work)) => self.work(work, cx).into_any_element(),
            Some(Row::Ask { seq, id, source, title, detail, reason, answer }) => match answer {
                None => self.ask(*seq, id, title, detail, reason.as_deref(), cx).into_any_element(),
                // What a model on this PC proposed, and what the person said to it.
                Some((allowed, why)) if source == "proposal" => {
                    // An approved change can be put back, once: Relay says when it was.
                    let undone = self.screen.items.iter().any(|item| matches!(&item.kind, relay_chat::ItemKind::Note { kind, text } if kind == "undone" && text.ends_with(title.as_str())));
                    let proposal = id.strip_prefix("proposal-").and_then(|n| n.parse::<i64>().ok()).filter(|_| *allowed && !undone);
                    div().w_full().flex().items_center().gap(px(8.)).text_size(px(13.)).text_color(rgb(INK3))
                        .child(icon(if *allowed { "check" } else { "x" }, 14, INK3))
                        .child(div().min_w_0().truncate().child(SharedString::from(match (*allowed, why.as_deref().filter(|why| !why.trim().is_empty())) {
                            (true, _) => format!("Approved: {title}"),
                            (false, Some(why)) => format!("{title}: {why}"),
                            (false, None) => format!("Declined: {title}"),
                        })))
                        .children(proposal.map(|proposal| key(("undo", *seq as u64), "Undo").on_click(cx.listener(move |pane, _, _, cx| pane.call("thread.proposal.undo", json!({"id": proposal}), cx)))))
                        .into_any_element()
                }
                // An ask the turn ended on was never the person's no.
                Some((allowed, why)) => div().w_full().flex().items_center().gap(px(8.)).text_size(px(13.)).text_color(rgb(INK3))
                    .child(icon(if *allowed { "check" } else { "x" }, 14, INK3))
                    .child(div().flex_1().min_w_0().truncate().child(SharedString::from(format!("{}: {title} {detail}", match (*allowed, why.as_deref()) {
                        (true, _) => "Allowed",
                        (false, Some(why)) if why.starts_with("The turn ended") => "Not answered",
                        (false, _) => "Denied",
                    }).trim_end().to_string())))
                    .into_any_element(),
            },
            // What a model on this PC took to answer: a caption under its words.
            Some(Row::Took { text, .. }) => div().w_full().mt(px(-8.)).text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(text.clone())).into_any_element(),
            Some(Row::Notice { text, failed, .. }) => div().w_full().flex().items_start().gap(px(8.)).text_size(px(13.))
                .text_color(rgb(if *failed { HELD } else { INK3 }))
                .child(div().pt(px(3.)).child(icon(if *failed { "alert" } else { "info" }, 14, if *failed { HELD } else { INK3 })))
                .child(div().flex_1().min_w_0().child(SharedString::from(text.clone()))).into_any_element(),
        };
        div().w_full().flex().justify_center().px(px(24.)).pb(px(18.)).child(div().w_full().max_w(px(COLUMN)).child(body)).into_any_element()
    }

    /// Above the first message: room, and the way to what came before.
    fn head(&mut self, cx: &mut Context<Self>) -> Div {
        let head = div().w_full().pt(px(10.)).flex().justify_center();
        if self.loading {
            return head.text_size(px(13.)).text_color(rgb(INK3)).child("Reading the chat");
        }
        // The top of what is held is in view and Relay holds more: the page before it is read.
        if self.earlier {
            if let Some(first) = self.screen.items.first().map(|item| item.seq) {
                self.loading = true;
                self.load(Some(first), cx);
            }
            return head.text_size(px(13.)).text_color(rgb(INK3)).child("Reading earlier messages");
        }
        if self.rows.is_empty() {
            return head.pt(px(120.)).text_size(px(13.)).text_color(rgb(INK3)).child("Nothing said here yet.");
        }
        head
    }

    fn work(&mut self, work: &Work, cx: &mut Context<Self>) -> Div {
        // Thinking and nothing else is one line with nothing under it.
        if work.only_thought() {
            return div().w_full().text_size(px(13.)).text_color(rgb(INK3)).child(SharedString::from(work.label()));
        }
        let open = self.opened.get(&work.seq).copied().unwrap_or(work.live);
        let time = took(&work.since, work.until.as_deref()).map(relay_chat::span);
        let words = match (work.live, time) {
            (true, Some(time)) => format!("Working {time}"),
            (true, None) => "Working".to_string(),
            (false, Some(time)) => format!("{} \u{b7} {time}", work.label()),
            (false, None) => work.label(),
        };
        let seq = work.seq;
        // Folded, a stretch still says that something in it failed, and only that part is red.
        let failed = Some(work.failures()).filter(|n| *n > 0 && !open).map(|n| div().text_color(rgb(HELD)).child(SharedString::from(format!("{n} failed"))));
        let head = div().id(("work", seq as u64)).flex().items_center().gap(px(6.)).text_size(px(13.)).cursor_pointer().rounded(px(6.)).mx(px(-6.)).px(px(4.)).border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
            .text_color(rgb(INK3)).hover(|s| s.text_color(rgb(INK2)))
            .child(SharedString::from(words))
            .children(failed)
            .child(icon(if open { "chevron-down" } else { "chevron-right" }, 12, INK3))
            .on_click(cx.listener(move |pane, _, _, cx| {
                pane.opened.insert(seq, !open);
                // Its height changed: the list measures it again.
                if let Some(at) = pane.rows.iter().position(|row| row.seq() == seq) {
                    pane.list.update(cx, |list, cx| {
                        list.remeasure_items(at + 1..at + 2, cx);
                    });
                }
                cx.notify();
            }));
        let column = div().w_full().flex().flex_col().items_start().child(head);
        if !open {
            return column;
        }
        column.child(div().w_full().pt(px(6.)).flex().flex_col().gap(px(2.)).children(work.steps.iter().map(step)))
    }

    fn ask(&mut self, seq: i64, id: &str, title: &str, detail: &str, reason: Option<&str>, cx: &mut Context<Self>) -> Div {
        let (yes, always, no) = (id.to_string(), id.to_string(), id.to_string());
        let guardrail = id.starts_with("guardrail-");
        // A change to the person's data that a model on this PC may not make alone.
        let proposal = id.starts_with("proposal-");
        let mut card = div().w_full().p(px(16.)).rounded(px(14.)).bg(rgb(CARD)).border_1().border_color(edge()).flex().flex_col().gap(px(10.))
            .child(div().flex().items_center().gap(px(8.)).child(icon(if proposal { "edit" } else { "shield" }, 16, accent()))
                .child(div().text_size(px(15.)).font_weight(FontWeight::SEMIBOLD).text_color(rgb(INK)).child(SharedString::from(title.to_string()))));
        if !detail.is_empty() {
            card = card.child(div().w_full().px(px(10.)).py(px(7.)).rounded(px(8.)).bg(rgb(CONTROL)).font_family(MONO).text_size(px(11.5)).text_color(rgb(INK2))
                .child(SharedString::from(detail.to_string())));
        }
        if let Some(reason) = reason.filter(|r| !r.trim().is_empty()) {
            card = card.child(div().text_size(px(13.)).text_color(rgb(INK2)).child(SharedString::from(reason.to_string())));
        }
        card.child(div().pt(px(2.)).flex().items_center().gap(px(6.))
            .child(primary(("allow", seq as u64), if proposal { "Approve" } else { "Allow once" }).on_click(cx.listener(move |pane, _, _, cx| pane.answer(&yes, true, false, cx))))
            .children(guardrail.then(|| key(("always", seq as u64), "Allow for this chat").on_click(cx.listener(move |pane, _, _, cx| pane.answer(&always, true, true, cx)))))
            .child(key(("deny", seq as u64), if proposal { "Decline" } else { "Deny" }).on_click(cx.listener(move |pane, _, _, cx| pane.answer(&no, false, false, cx)))))
    }

    /// The line above the field: what is happening, on what, for how long, and the way to stop it.
    fn status(&mut self, cx: &mut Context<Self>) -> Option<Div> {
        let status = relay_chat::status(&self.screen, &self.view.worktree)?;
        // In a narrow window the words give way; how long and how much stay.
        let mut facts: Vec<String> = took(&status.since, None).map(relay_chat::span).into_iter().collect();
        if status.calls > 0 {
            facts.push(format!("{} {}", status.calls, if status.calls == 1 { "call" } else { "calls" }));
        }
        let facts: String = facts.iter().map(|fact| format!("\u{b7}  {fact}")).collect::<Vec<_>>().join("  ");
        Some(div().w_full().h(px(30.)).flex().items_center().gap(px(8.)).text_size(px(13.)).text_color(rgb(INK2))
            .child(div().size(px(7.)).flex_none().rounded_full().bg(rgb(if status.asking { accent() } else { LIVE })))
            .child(div().min_w_0().truncate().child(SharedString::from(status.text.clone())))
            .child(div().flex_none().child(SharedString::from(facts)))
            .child(div().flex_1())
            .child(key("stop", "Stop").on_click(cx.listener(|pane, _, _, cx| pane.stop(cx)))))
    }

    fn composer(&mut self, window: &mut Window, cx: &mut Context<Self>) -> Div {
        let hint = match (self.screen.working, self.local.is_some()) {
            (true, _) => "Add to what it is doing",
            (false, true) => "Ask about your money or training",
            (false, false) => "Reply",
        };
        if self.hint != hint {
            self.hint = hint;
            self.input.update(cx, |input, cx| input.set_placeholder(hint, window, cx));
        }
        let named = match &self.local {
            Some(name) => Some(format!("{name} \u{b7} on this PC")),
            None => self.view.model.as_deref().map(model_name),
        };
        let model = [named, self.view.effort.as_deref().map(|effort| {
            let mut effort = effort.to_string();
            if let Some(first) = effort.get_mut(0..1) {
                first.make_ascii_uppercase();
            }
            effort
        })].into_iter().flatten().collect::<Vec<_>>().join(" \u{b7} ");
        // A model of this PC reads no pictures: a paste there is the field's own.
        let pictures = self.local.is_none();
        div().w_full().rounded(px(14.)).bg(rgb(CARD)).border_1().border_color(edge()).px(px(6.)).pt(px(6.)).pb(px(8.)).flex().flex_col()
            .when(pictures, |card| card
                .capture_action(cx.listener(|pane, _: &Paste, _, cx| {
                    if pane.held.update(cx, |held, cx| held.paste(cx)) {
                        cx.stop_propagation();
                    }
                }))
                // A file that is no picture is named in the words: the agent reads it there.
                .on_drop(cx.listener(|pane, dropped: &ExternalPaths, window, cx| {
                    let others = pane.held.update(cx, |held, cx| held.dropped(dropped, cx));
                    if !others.is_empty() {
                        let named = others.iter().map(|path| path.to_string_lossy()).collect::<Vec<_>>().join("\n");
                        pane.input.update(cx, |input, cx| {
                            let words = input.value().to_string();
                            input.set_value(if words.trim().is_empty() { named } else { format!("{}\n{named}", words.trim_end()) }, window, cx);
                        });
                    }
                })))
            .child(self.held.clone())
            .child(div().w_full().text_size(px(15.)).child(Textarea::new(&self.input).appearance(false)))
            .child(div().w_full().px(px(8.)).flex().items_center().gap(px(10.))
                .child(div().flex_1())
                .child(div().text_size(px(13.)).text_color(rgb(INK3)).child(SharedString::from(model)))
                .child(div().id("send").size(px(28.)).flex().flex_none().items_center().justify_center().rounded(px(8.)).bg(rgb(INK)).cursor_pointer().tab_index(0).focus_visible(ring)
                    .hover(|s| s.bg(rgb(0xFFFFFF))).child(icon("arrow-up", 16, GROUND))
                    .on_click(cx.listener(|pane, _, window, cx| pane.send(window, cx)))))
    }

    /// A session that runs in a terminal is read here, and written to there.
    fn in_terminal(&mut self, cx: &mut Context<Self>) -> Div {
        div().w_full().rounded(px(14.)).bg(rgb(CARD)).border_1().border_color(edge()).px(px(16.)).py(px(12.)).flex().items_center().gap(px(12.))
            .child(icon("terminal", 16, INK3))
            .child(div().flex_1().min_w_0().text_size(px(13.)).text_color(rgb(INK2)).child("This session runs in a terminal. Carrying it on here ends it there; the conversation is kept."))
            .child(primary("park", "Carry on here").on_click(cx.listener(|pane, _, _, cx| {
                pane.call("session.park", json!({"session": pane.view.session}), cx);
            })))
    }
}

fn step(step: &Step) -> Div {
    let glyph = match step.what {
        What::Read => "file",
        What::Search => "search",
        What::Edit | What::Write => "edit",
        What::Run => "terminal",
        What::Helper => "users",
        What::Think => "lightbulb",
        What::Web => "globe",
        What::Plan => "list",
        What::Aside => "message",
        What::Tool => "wrench",
        What::Draw => "pen-tool",
        What::Load => "cpu",
        What::Data => "database",
        What::Change | What::Propose => "edit",
    };
    let failed = step.state == CallState::Failed;
    let live = matches!(step.state, CallState::Writing | CallState::Running | CallState::Asking);
    let tone = if failed { HELD } else if live { INK } else { INK2 };
    let time = took(&step.since, step.until.as_deref()).filter(|ms| *ms >= 1000 && (live || step.until.is_some())).map(relay_chat::span);
    let mut line = div().w_full().min_h(px(26.)).flex().items_center().gap(px(9.)).text_size(px(13.)).child(icon(glyph, 14, if failed { HELD } else { INK3 }));
    if !step.who.is_empty() {
        line = line.child(div().flex_none().font_weight(FontWeight::MEDIUM).text_color(rgb(INK)).child(SharedString::from(step.who.clone())));
    }
    line = line.child(div().min_w_0().truncate().text_color(rgb(tone)).child(SharedString::from(step.label.clone())));
    let mut facts: Vec<String> = Vec::new();
    if !step.figure.is_empty() {
        facts.push(step.figure.clone());
    }
    facts.extend(time);
    if !facts.is_empty() {
        line = line.child(div().flex_none().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(facts.join(" \u{b7} "))));
    }
    if live {
        line = line.child(div().size(px(6.)).flex_none().rounded_full().bg(rgb(if step.state == CallState::Asking { accent() } else { LIVE })));
    }
    let column = div().w_full().flex().flex_col().child(line);
    match &step.output {
        Some(output) => column.child(div().w_full().pl(px(23.)).pt(px(2.)).pb(px(6.)).child(
            div().w_full().px(px(10.)).py(px(8.)).rounded(px(8.)).bg(gpui::rgba(DELETED_GROUND)).font_family(MONO).text_size(px(11.5)).text_color(rgb(INK2))
                .child(SharedString::from(output.clone())))),
        None => column,
    }
}

impl Render for Pane {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        let list = MessageScroller::new("rows", self.list.clone(), cx.processor(|pane: &mut Pane, ix: usize, window, cx| pane.row(ix, window, cx)))
            .jump_button(true).with_jump_button_label("Latest")
            // The rows carry their own room.
            .with_row_style(gpui::StyleRefinement::default().px(px(0.)).pb(px(0.)));
        let mut foot = div().w_full().max_w(px(COLUMN)).flex().flex_col().gap(px(4.));
        if let Some(error) = &self.error {
            foot = foot.child(div().w_full().pb(px(4.)).text_size(px(13.)).text_color(rgb(HELD)).child(SharedString::from(error.clone())));
        }
        if let Some(status) = self.status(cx) {
            foot = foot.child(status);
        }
        foot = foot.child(if self.view.state == "terminal" { self.in_terminal(cx) } else { self.composer(window, cx) });
        div().size_full().flex().flex_col().text_size(body()).line_height(relative(1.55))
            .child(div().flex_1().min_h_0().child(list))
            .child(div().w_full().flex().justify_center().px(px(24.)).pb(px(16.)).pt(px(4.)).child(foot))
            .on_mouse_down(MouseButton::Left, |_, _, _| {})
    }
}

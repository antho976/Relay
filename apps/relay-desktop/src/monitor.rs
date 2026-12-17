//! The Monitor tab: how much of the plan is used, what this chat took, and what the agents and
//! the machine hold. It reads when it is shown and every 5 s while it stays in view; a tab
//! nobody looks at asks nothing.
use crate::link::Link;
use crate::panel::{heading, quiet, tokens};
use crate::theme::*;
use gpui::{Context, Div, SharedString, Task, Window, div, prelude::*, px, relative, rgb};
use gpui_component::scroll::ScrollableElement as _;
use relay_bus::ops::chat::ChatView;
use relay_chat::{Tally, span};
use serde_json::{Value, json};
use std::sync::Arc;
use std::time::Duration;

pub struct Monitor {
    link: Arc<Link>,
    session: String,
    /// Claude's usage windows, as `usage.get` gives them.
    usage: Value,
    tally: Tally,
    /// Bytes in the chat's temporary folder, in every chat's, and what one chat may keep.
    tmp: (u64, u64, u64),
    /// `app.resources.get`'s answer.
    resources: Value,
    error: Option<String>,
    /// The chat's turn runs, so what it took is still growing.
    working: bool,
    /// The chat changed since what it took was read.
    stale: bool,
    reading: bool,
    soon: Option<Task<()>>,
}

/// A track with the share of it that is used.
fn meter(share: f64, color: u32) -> Div {
    div().w_full().h(px(3.)).rounded_full().bg(edge())
        .child(div().h_full().w(relative(share.clamp(0., 1.) as f32)).rounded_full().bg(rgb(color)))
}

/// One reading: its name, a word about it, and the figure.
/// A size on disk, in the unit that fits.
fn bytes(bytes: u64) -> String {
    match bytes {
        b if b >= 1 << 30 && b % (1 << 30) == 0 => format!("{} GB", b >> 30),
        b if b >= 1 << 30 => format!("{:.1} GB", b as f64 / (1u64 << 30) as f64),
        b if b >= 1 << 20 => format!("{} MB", b >> 20),
        0 => "0".into(),
        b => format!("{} KB", b.div_ceil(1024)),
    }
}

fn fact(label: &'static str, detail: impl Into<SharedString>, figure: impl Into<SharedString>) -> Div {
    div().w_full().min_h(px(24.)).flex().items_center().gap(px(8.))
        .child(div().flex_none().text_size(px(13.)).child(label))
        .child(div().flex_1().min_w_0().truncate().text_size(px(12.)).text_color(rgb(INK3)).child(detail.into()))
        .child(div().flex_none().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK2)).child(figure.into()))
}

/// A reading with a meter under it. Near its end the meter says so.
fn gauge(label: &'static str, detail: impl Into<SharedString>, figure: impl Into<SharedString>, share: f64) -> Div {
    let color = if share >= 0.95 { HELD } else if share >= 0.8 { WAIT } else { INK };
    div().w_full().flex().flex_col().gap(px(3.)).pb(px(7.)).child(fact(label, detail, figure)).child(meter(share, color))
}

fn gb(mb: f64) -> String {
    format!("{:.1}", mb / 1024.)
}

/// One part of a chat's time, in the legend under the bar.
fn part(color: u32, label: &'static str, ms: u64) -> Div {
    div().w_full().h(px(22.)).flex().items_center().gap(px(8.))
        .child(div().size(px(6.)).flex_none().rounded_full().bg(rgb(color)))
        .child(div().flex_1().text_size(px(13.)).text_color(rgb(INK2)).child(label))
        .child(div().flex_none().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK2)).child(span(ms)))
}

impl Monitor {
    pub fn new(link: Arc<Link>, chat: &ChatView, cx: &mut Context<Self>) -> Self {
        let mut monitor = Monitor { link, session: chat.session.clone(), usage: Value::Null, tally: Tally::default(), tmp: (0, 0, 0), resources: Value::Null, error: None, working: false, stale: true, reading: false, soon: None };
        monitor.read(cx);
        monitor
    }

    /// The chat's turn began or ended: what it took is read again with the next reading.
    pub fn changed(&mut self, cx: &mut Context<Self>) {
        self.stale = true;
        cx.notify();
    }

    /// What the machine holds, each time; the plan's usage and what the chat took only when
    /// the chat changed or its turn runs.
    fn read(&mut self, cx: &mut Context<Self>) {
        self.reading = true;
        let chat = std::mem::take(&mut self.stale) || self.working;
        let (link, session) = (self.link.clone(), self.session.clone());
        cx.spawn(async move |this, cx| {
            let (usage, tally, resources) = cx.background_executor().spawn(async move {
                (
                    chat.then(|| link.call("usage.get", json!({"provider": "claude"}))),
                    chat.then(|| link.call("chat.tally", json!({"session": session}))),
                    link.call("app.resources.get", json!({"disk": false})),
                )
            }).await;
            this.update(cx, |monitor, cx| {
                monitor.reading = false;
                monitor.error = [usage.as_ref().and_then(|usage| usage.as_ref().err()), tally.as_ref().and_then(|tally| tally.as_ref().err()), resources.as_ref().err()]
                    .into_iter().flatten().next().map(|refused| refused.words());
                if let Some(Ok(out)) = usage {
                    // No reading yet is an empty list.
                    monitor.usage = out["usage"].get(0).map_or(Value::Null, |reading| reading["windows"].clone());
                }
                if let Some(Ok(mut out)) = tally {
                    monitor.working = out["chat"]["state"].as_str() == Some("working");
                    monitor.tmp = (out["tmp_bytes"].as_u64().unwrap_or(0), out["tmp_all_bytes"].as_u64().unwrap_or(0), out["tmp_limit_bytes"].as_u64().unwrap_or(0));
                    monitor.tally = serde_json::from_value(out["tally"].take()).unwrap_or_default();
                }
                if let Ok(out) = resources {
                    monitor.resources = out;
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// What Claude's plan has left: the two windows it counts in.
    fn usage(&self) -> Div {
        let mut section = div().w_full().flex().flex_col().child(heading("Usage", ""));
        let windows = [("5-hour window", "five_hour"), ("This week", "seven_day")];
        if !windows.iter().any(|(_, key)| self.usage[key]["used_pct"].is_number()) {
            return section.child(quiet("No reading yet. Claude reports one after a turn."));
        }
        for (label, key) in windows {
            let window = &self.usage[key];
            let Some(used) = window["used_pct"].as_f64() else { continue };
            let resets = window["resets_in"].as_str().map(|resets| format!("resets in {resets}")).unwrap_or_default();
            section = section.child(gauge(label, resets, format!("{used:.0}% used"), used / 100.));
        }
        section
    }

    /// This chat's time by what held it, and what it read, wrote and called.
    fn chat(&self) -> Div {
        let tally = &self.tally;
        let parts = [(INK, "The model writing", tally.model_ms), (INK3, "Tools running", tally.tools_ms), (accent(), "Waiting for you", tally.waiting_ms)];
        let whole = tally.model_ms + tally.tools_ms + tally.waiting_ms;
        let mut bar = div().w_full().h(px(6.)).mt(px(2.)).mb(px(6.)).flex().gap(px(2.)).rounded(px(3.)).overflow_hidden();
        bar = if whole == 0 { bar.bg(edge()) } else {
            bar.children(parts.iter().filter(|(_, _, ms)| *ms > 0).map(|(color, _, ms)| div().h_full().min_w(px(2.)).w(relative(*ms as f32 / whole as f32)).bg(rgb(*color))))
        };
        // A turn says what it took when it ends, and one read from a terminal's log never does:
        // the count is of the turns that did.
        let turns = |count: u64| format!("{count} {}", if count == 1 { "turn" } else { "turns" });
        let counted = if tally.measured + 1 >= tally.turns { turns(tally.measured) } else { format!("{} of {}", tally.measured, turns(tally.turns)) };
        let mut calls: Vec<String> = Vec::new();
        if tally.failed > 0 {
            calls.push(format!("{} failed", tally.failed));
        }
        if tally.refused > 0 {
            calls.push(format!("{} refused", tally.refused));
        }
        if let Some(slowest) = tally.slowest.as_ref().filter(|slowest| slowest.ms >= 1000) {
            calls.push(format!("slowest {} {}", slowest.name, span(slowest.ms)));
        }
        div().w_full().flex().flex_col()
            .child(heading("This chat", span(whole)))
            .child(bar)
            .children(parts.map(|(color, label, ms)| part(color, label, ms)))
            .child(div().h(px(6.)))
            .children((tally.measured == 0).then(|| fact("Tokens", "counted when a turn ends", "")))
            .children((tally.measured > 0).then(|| fact("Read", "cached tokens included", format!("{} tokens", tokens(tally.tokens_in)))))
            .children((tally.measured > 0).then(|| fact("Written", counted, format!("{} tokens", tokens(tally.tokens_out)))))
            .child(fact("Tool calls", calls.join(", "), tally.calls.to_string()))
            .child(fact("Temporary files", self.kept(), bytes(self.tmp.0)))
    }

    /// Beside what the chat's temporary folder holds: its limit, and the other chats' share
    /// when they hold any.
    fn kept(&self) -> String {
        let (mine, all, limit) = self.tmp;
        let limit = if limit > 0 { format!("of {} a chat may keep", bytes(limit)) } else { String::new() };
        match all.saturating_sub(mine) {
            0 => limit,
            others => format!("{limit}, {} in other chats", bytes(others)),
        }
    }

    /// What each live agent holds, this chat's first, then the biggest.
    fn agents(&self) -> Div {
        let column = |text: SharedString, width: f32| div().w(px(width)).flex_none().flex().justify_end().font_family(MONO).text_size(px(11.5)).child(text);
        let mut panes: Vec<&Value> = self.resources["panes"].as_array().into_iter().flatten().filter(|pane| pane["pid"].is_number() || pane["memory_mb"].as_f64().unwrap_or(0.) > 0.).collect();
        panes.sort_by(|a, b| {
            let key = |pane: &Value| (pane["session"].as_str() != Some(&self.session), -pane["memory_mb"].as_f64().unwrap_or(0.));
            key(a).partial_cmp(&key(b)).unwrap_or(std::cmp::Ordering::Equal)
        });
        let mut section = div().w_full().flex().flex_col()
            .child(div().w_full().flex().items_end().child(div().flex_1().child(heading("Agents", "")))
                .child(column("memory".into(), 84.).text_color(rgb(INK3)).pb(px(6.))).child(column("CPU".into(), 52.).text_color(rgb(INK3)).pb(px(6.))));
        if panes.is_empty() {
            return section.child(quiet("None running."));
        }
        for pane in panes.iter().take(8) {
            let own = pane["session"].as_str() == Some(&self.session);
            let memory = pane["memory_mb"].as_f64().unwrap_or(0.).max(pane["rss_mb"].as_f64().unwrap_or(0.));
            section = section.child(div().w_full().h(px(24.)).flex().items_center()
                .child(div().flex_1().min_w_0().truncate().text_size(px(13.)).text_color(rgb(if own { INK } else { INK2 })).child(SharedString::from(pane["session"].as_str().unwrap_or_default().to_string())))
                .child(column(if memory >= 1024. { format!("{} GB", gb(memory)) } else { format!("{memory:.0} MiB") }.into(), 84.).text_color(rgb(INK2)))
                .child(column(format!("{:.0}%", pane["cpu_pct"].as_f64().unwrap_or(0.)).into(), 52.).text_color(rgb(INK2))));
        }
        if panes.len() > 8 {
            section = section.child(quiet(format!("And {} more.", panes.len() - 8)));
        }
        section
    }

    fn machine(&self) -> Div {
        let machine = &self.resources["machine"];
        let number = |value: &Value| value.as_f64().filter(|n| *n > 0.);
        let mut section = div().w_full().flex().flex_col().child(heading("Machine", ""));
        if let Some(total) = number(&machine["total_mb"]) {
            let used = total - machine["available_mb"].as_f64().unwrap_or(total);
            let swapped = machine["swap_used_mb"].as_f64().filter(|mb| *mb >= 100.).map(|mb| format!("{} GB swapped out", gb(mb))).unwrap_or_default();
            section = section.child(gauge("Memory", swapped, format!("{} of {} GB", gb(used), gb(total)), used / total));
        }
        if let Some(total) = number(&machine["gpu"]["total_mb"]) {
            let used = machine["gpu"]["used_mb"].as_f64().unwrap_or(0.);
            section = section.child(gauge("Graphics card", "", format!("{} of {} GB", gb(used), gb(total)), used / total));
        }
        if let Some(total) = number(&machine["tmp_total_mb"]) {
            let used = machine["tmp_used_mb"].as_f64().unwrap_or(0.);
            let left = machine["left_behind_mb"].as_f64().filter(|mb| *mb >= 100.).map(|mb| format!("{} GB left by chats that ended", gb(mb))).unwrap_or_default();
            section = section.child(gauge("Temp files", left, format!("{} of {} GB", gb(used), gb(total)), used / total));
        }
        section
    }
}

impl Render for Monitor {
    fn render(&mut self, _: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        if self.soon.is_none() && !self.reading {
            self.soon = Some(cx.spawn(async move |this, cx| {
                cx.background_executor().timer(Duration::from_secs(5)).await;
                this.update(cx, |monitor, cx| {
                    monitor.soon = None;
                    monitor.read(cx);
                }).ok();
            }));
        }
        let list = div().w_full().flex().flex_col().px(px(16.)).pb(px(16.))
            .children(self.error.clone().map(|error| div().py(px(4.)).text_size(px(12.)).text_color(rgb(HELD)).child(SharedString::from(error))))
            .child(self.usage()).child(self.chat()).child(self.agents()).child(self.machine());
        div().size_full().border_t_1().border_color(edge()).child(div().id("monitor").size_full().overflow_y_scrollbar().child(list))
    }
}

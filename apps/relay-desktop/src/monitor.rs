//! The Monitor tab: how much of the plan is used, what this chat took, and what the agents and
//! the machine hold. It reads when it is shown and every 5 s while it stays in view; a tab
//! nobody looks at asks nothing.
use crate::link::Link;
use crate::panel::{caps, quiet, rule, tokens};
use crate::theme::*;
use gpui::{Context, Div, FontWeight, SharedString, Task, Window, div, prelude::*, px, relative, rgb};
use gpui_component::scroll::ScrollableElement as _;
use relay_bus::ops::chat::ChatView;
use relay_chat::{Tally, span};
use serde_json::{Value, json};
use std::sync::Arc;
use std::time::{Duration, Instant};

/// How often it reads while it is in view.
const EVERY: Duration = Duration::from_secs(5);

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
    /// When its readings were taken: shown again after a while unseen, it reads at once.
    read_at: Option<Instant>,
    soon: Option<Task<()>>,
}

/// A track with the share of it that is used.
fn meter(share: f64, color: u32) -> Div {
    div().w_full().h(px(3.)).rounded_full().bg(edge())
        .child(div().h_full().w(relative(share.clamp(0., 1.) as f32)).rounded_full().bg(rgb(color)))
}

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

/// A memory figure in megabytes, as a person reads it: "410 MB", "3.1 GB".
fn memory(mb: f64) -> String {
    if mb >= 1024. { format!("{:.1} GB", mb / 1024.) } else { format!("{mb:.0} MB") }
}

/// When a window resets, as a clock reads it when that is within a day, else the day of the week.
fn resets(at: i64) -> String {
    let time = at as libc::time_t;
    // SAFETY: `localtime_r` reads `time` and writes the broken-down time into `tm`, which is ours.
    let tm = unsafe {
        let mut tm: libc::tm = std::mem::zeroed();
        libc::localtime_r(&time, &mut tm);
        tm
    };
    let now = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |now| now.as_secs() as i64);
    if (0..86_400).contains(&(at - now)) {
        format!("{:02}:{:02}", tm.tm_hour, tm.tm_min)
    } else {
        ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"][tm.tm_wday.rem_euclid(7) as usize].to_string()
    }
}

/// One reading: its name at the left, its figure at the right.
fn fact(label: &'static str, figure: impl Into<SharedString>) -> Div {
    div().w_full().min_h(px(24.)).flex().items_center().gap(px(8.))
        .child(div().flex_1().min_w_0().truncate().text_size(px(13.)).child(label))
        .child(div().flex_none().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK2)).child(figure.into()))
}

/// A reading with a track under it. Near its end the track says so.
fn gauge(label: &'static str, figure: impl Into<SharedString>, share: f64) -> Div {
    let color = if share >= 0.95 { HELD } else if share >= 0.8 { WAIT } else { INK };
    div().w_full().flex().flex_col().gap(px(3.)).pb(px(10.)).child(fact(label, figure)).child(meter(share, color))
}

/// A count set large, with its name under it.
fn count_cell(count: impl Into<SharedString>, name: impl Into<SharedString>) -> Div {
    div().flex_1().min_w_0().flex().flex_col().gap(px(2.))
        .child(div().text_size(figure_size()).font_weight(FontWeight::MEDIUM).text_color(rgb(INK)).child(count.into()))
        .child(div().text_size(px(12.)).text_color(rgb(INK3)).child(name.into()))
}

impl Monitor {
    pub fn new(link: Arc<Link>, chat: &ChatView, cx: &mut Context<Self>) -> Self {
        let mut monitor = Monitor { link, session: chat.session.clone(), usage: Value::Null, tally: Tally::default(), tmp: (0, 0, 0), resources: Value::Null, error: None, working: false, stale: true, reading: false, read_at: None, soon: None };
        monitor.read(cx);
        monitor
    }

    /// A chat's turn began or ended: the plan's usage and what this chat took are read again with
    /// the next reading, which is due within 5 s; nothing is drawn again for it now.
    pub fn changed(&mut self) {
        self.stale = true;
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
                (monitor.reading, monitor.read_at) = (false, Some(Instant::now()));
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

    /// What Claude's plan has left: the two windows it counts in, and when each resets.
    fn usage(&self) -> Div {
        let mut section = div().w_full().flex().flex_col().child(caps("Claude usage", ""));
        let windows = [("5-hour window", "five_hour"), ("Week", "seven_day")];
        if !windows.iter().any(|(_, key)| self.usage[key]["used_pct"].is_number()) {
            return section.child(quiet("No reading yet. Claude reports one after a turn."));
        }
        for (label, key) in windows {
            let window = &self.usage[key];
            let Some(used) = window["used_pct"].as_f64() else { continue };
            let figure = match window["resets_at"].as_i64() {
                Some(at) => format!("{used:.0}% · resets {}", resets(at)),
                None => format!("{used:.0}%"),
            };
            section = section.child(gauge(label, figure, used / 100.));
        }
        section
    }

    /// This chat's time by what held it, what it read, wrote and called, and its temporary folder.
    fn chat(&self) -> Div {
        let tally = &self.tally;
        let parts = [(INK, "Model", tally.model_ms), (INK3, "Calls", tally.tools_ms), (accent(), "Waiting on you", tally.waiting_ms)];
        let whole = tally.model_ms + tally.tools_ms + tally.waiting_ms;
        let mut bar = div().w_full().h(px(6.)).mt(px(2.)).mb(px(8.)).flex().gap(px(2.)).rounded(px(3.)).overflow_hidden();
        bar = if whole == 0 { bar.bg(edge()) } else {
            bar.children(parts.iter().filter(|(_, _, ms)| *ms > 0).map(|(color, _, ms)| div().h_full().min_w(px(2.)).w(relative(*ms as f32 / whole as f32)).bg(rgb(*color))))
        };
        let mut legend = div().w_full().flex().flex_wrap().gap(px(14.)).pb(px(12.)).text_size(px(12.)).text_color(rgb(INK3));
        for (_, label, ms) in parts {
            legend = legend.child(div().flex().items_baseline().gap(px(5.)).child(label).child(div().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK2)).child(span(ms))));
        }
        let calls = if tally.failed > 0 { format!("calls, {} failed", tally.failed) } else { "calls".to_string() };
        let mut figures = div().w_full().flex().gap(px(20.)).pb(px(12.));
        if tally.measured > 0 {
            figures = figures.child(count_cell(tokens(tally.tokens_in), "tokens in")).child(count_cell(tokens(tally.tokens_out), "tokens out"));
        }
        figures = figures.child(count_cell(tally.calls.to_string(), calls));
        div().w_full().flex().flex_col()
            .child(caps("This chat", &format!(" · {}", span(whole))))
            .child(bar)
            .child(legend)
            .child(figures)
            .children((tally.measured == 0).then(|| quiet("Tokens are counted when a turn ends.")))
            .child(fact("Temporary folder", self.kept()))
    }

    /// What the chat's temporary folder holds, and the most a chat may keep.
    fn kept(&self) -> String {
        let (mine, _, limit) = self.tmp;
        match limit {
            0 => bytes(mine),
            limit => format!("{} of {}", bytes(mine), bytes(limit)),
        }
    }

    /// What each live agent holds, this chat's first, then the biggest, and what the machine and
    /// its graphics card hold.
    fn holds(&self) -> Div {
        let column = |text: SharedString, width: f32| div().w(px(width)).flex_none().flex().justify_end().font_family(MONO).text_size(px(11.5)).child(text);
        let row = |name: SharedString, cpu: SharedString, memory: SharedString, ink: u32| {
            div().w_full().h(px(24.)).flex().items_center()
                .child(div().flex_1().min_w_0().truncate().text_size(px(13.)).text_color(rgb(ink)).child(name))
                .child(column(cpu, 52.).text_color(rgb(INK2)))
                .child(column(memory, 84.).text_color(rgb(INK2)))
        };
        let head = div().w_full().h(px(22.)).flex().items_center()
            .child(div().flex_1().text_size(px(12.)).text_color(rgb(INK3)).child("Agent"))
            .child(column("CPU".into(), 52.).text_color(rgb(INK3)))
            .child(column("Memory".into(), 84.).text_color(rgb(INK3)));
        let mut section = div().w_full().flex().flex_col().child(caps("What each holds", "")).child(head);
        let mut panes: Vec<&Value> = self.resources["panes"].as_array().into_iter().flatten().filter(|pane| pane["pid"].is_number() || pane["memory_mb"].as_f64().unwrap_or(0.) > 0.).collect();
        panes.sort_by(|a, b| {
            let key = |pane: &Value| (pane["session"].as_str() != Some(&self.session), -pane["memory_mb"].as_f64().unwrap_or(0.));
            key(a).partial_cmp(&key(b)).unwrap_or(std::cmp::Ordering::Equal)
        });
        if panes.is_empty() {
            section = section.child(quiet("None running."));
        }
        for pane in panes.iter().take(8) {
            let own = pane["session"].as_str() == Some(&self.session);
            let held = pane["memory_mb"].as_f64().unwrap_or(0.).max(pane["rss_mb"].as_f64().unwrap_or(0.));
            section = section.child(row(
                SharedString::from(pane["session"].as_str().unwrap_or_default().to_string()),
                format!("{:.0}%", pane["cpu_pct"].as_f64().unwrap_or(0.)).into(),
                memory(held).into(),
                if own { INK } else { INK2 },
            ));
        }
        if panes.len() > 8 {
            section = section.child(quiet(format!("And {} more.", panes.len() - 8)));
        }
        let machine = &self.resources["machine"];
        let number = |value: &Value| value.as_f64().filter(|n| *n > 0.);
        let mut rest = Vec::new();
        if let Some(total) = number(&machine["total_mb"]) {
            let used = total - machine["available_mb"].as_f64().unwrap_or(total);
            rest.push(row("Machine".into(), SharedString::default(), memory(used).into(), INK));
        }
        if number(&machine["gpu"]["total_mb"]).is_some() {
            let used = machine["gpu"]["used_mb"].as_f64().unwrap_or(0.);
            rest.push(row("Graphics card".into(), SharedString::default(), memory(used).into(), INK));
        }
        if !rest.is_empty() {
            section = section.child(rule()).children(rest);
        }
        section
    }
}

impl Render for Monitor {
    fn render(&mut self, _: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        // The next reading is due 5 s after the last: at once for a tab shown again after a while
        // unseen, whose readings are old.
        if self.soon.is_none() && !self.reading {
            let since = self.read_at.map_or(EVERY, |at| at.elapsed());
            if since >= EVERY {
                self.read(cx);
            } else {
                self.soon = Some(cx.spawn(async move |this, cx| {
                    cx.background_executor().timer(EVERY - since).await;
                    this.update(cx, |monitor, cx| {
                        monitor.soon = None;
                        monitor.read(cx);
                    }).ok();
                }));
            }
        }
        let list = div().w_full().flex().flex_col().px(px(16.)).pb(px(16.))
            .children(self.error.clone().map(|error| div().py(px(4.)).text_size(px(12.)).text_color(rgb(HELD)).child(SharedString::from(error))))
            .child(self.usage()).child(self.chat()).child(self.holds());
        div().size_full().border_t_1().border_color(edge()).child(div().id("monitor").size_full().overflow_y_scrollbar().child(list))
    }
}

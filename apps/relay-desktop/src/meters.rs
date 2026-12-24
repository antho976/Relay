//! What Relay holds and what Claude's plan has left, under the side list: one line, a view of its
//! own. Its left half is what the window, the engine and the agents take of the machine, and opens
//! what each takes; what is used of the plan stands at the right, and opens the 5-hour and weekly
//! limits. It reads every 15 s while the window is in front, and not at all behind another.
use crate::link::Link;
use crate::panel::{caps, quiet, rule};
use crate::theme::*;
use gpui::{Context, Div, PathBuilder, SharedString, Task, Window, canvas, div, point, prelude::*, px, relative, rgb};
use serde_json::{Value, json};
use std::sync::Arc;
use std::time::{Duration, Instant};

/// How often it reads while the window is in front.
const EVERY: Duration = Duration::from_secs(15);

#[derive(Clone, Copy, PartialEq, Eq)]
enum Card {
    Holds,
    Usage,
}

pub struct Meters {
    link: Arc<Link>,
    /// Claude's usage windows, as `usage.get` gives them.
    usage: Value,
    /// `app.resources.get`'s answer.
    resources: Value,
    /// The window's own memory and processor, from `/proc/self`: (MB, processor ticks, when read).
    own: (f64, f64),
    ticks: Option<(u64, Instant)>,
    open: Option<Card>,
    front: bool,
    reading: bool,
    read_at: Option<Instant>,
    soon: Option<Task<()>>,
}

/// A track with the share of it that is used.
pub fn meter(share: f64, color: u32) -> Div {
    div().w_full().h(px(3.)).rounded_full().bg(edge())
        .child(div().h_full().w(relative(share.clamp(0., 1.) as f32)).rounded_full().bg(rgb(color)))
}

/// The colour of a share: the ink, then amber near the end, red at it.
pub fn share_color(share: f64) -> u32 {
    if share >= 0.95 { HELD } else if share >= 0.8 { WAIT } else { INK2 }
}

/// A small ring that fills clockwise with `share`, on a track of the edge's colour.
pub fn ring(share: f64, size: f32, color: u32) -> impl IntoElement {
    let share = share.clamp(0., 1.);
    canvas(|_, _, _| (), move |bounds, _, window, _| {
        let (middle, radius) = (bounds.center(), size / 2. - 1.5);
        let around = |turn: f64| {
            let angle = (turn * std::f64::consts::TAU - std::f64::consts::FRAC_PI_2) as f32;
            point(middle.x + px(radius * angle.cos()), middle.y + px(radius * angle.sin()))
        };
        let mut arc = |from: f64, to: f64, color: gpui::Rgba| {
            let steps = ((to - from) * 64.).ceil().max(2.) as usize;
            let mut path = PathBuilder::stroke(px(2.));
            path.move_to(around(from));
            (1..=steps).for_each(|step| path.line_to(around(from + (to - from) * step as f64 / steps as f64)));
            if let Ok(path) = path.build() {
                window.paint_path(path, color);
            }
        };
        // A track plain enough to see whole, so the ring reads as a share and never as a spinner.
        arc(0., 1., gpui::Rgba { a: 0.45, ..rgb(INK3) });
        if share > 0. {
            arc(0., share.max(0.02), rgb(color));
        }
    }).flex_none().size(px(size))
}

/// A memory figure as a person reads it: "410 MB", "3.1 GB".
pub fn memory(mb: f64) -> String {
    if mb >= 1024. { format!("{:.1} GB", mb / 1024.) } else { format!("{mb:.0} MB") }
}

/// The local time of `secs` since the epoch: the hour within a day of now, the day and hour within
/// a week, else the date.
pub fn clock(secs: i64) -> String {
    let (hour, day, date) = moment(secs);
    match away(secs) {
        0..72_000 => hour,
        72_000..518_400 => format!("{day} {hour}"),
        _ => date,
    }
}

/// The same in as few words as say it, for a list: "14:05" within a day, "Mon" within a week,
/// "Dec 4" beyond.
pub fn when(secs: i64) -> String {
    let (hour, day, date) = moment(secs);
    match away(secs) {
        0..72_000 => hour,
        72_000..518_400 => day,
        _ => date,
    }
}

/// Seconds between `secs` and now.
fn away(secs: i64) -> i64 {
    (secs - std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |now| now.as_secs() as i64)).abs()
}

/// `secs` since the epoch in local time: "14:05", "Mon", "Dec 4".
fn moment(secs: i64) -> (String, String, String) {
    let time = secs as libc::time_t;
    // SAFETY: `localtime_r` reads `time` and writes the broken-down time into `tm`, which is ours.
    let tm = unsafe {
        let mut tm: libc::tm = std::mem::zeroed();
        libc::localtime_r(&time, &mut tm);
        tm
    };
    let hour = format!("{:02}:{:02}", tm.tm_hour, tm.tm_min);
    let day = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"][tm.tm_wday.rem_euclid(7) as usize];
    let date = format!("{} {}", ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"][tm.tm_mon.rem_euclid(12) as usize], tm.tm_mday);
    (hour, day.to_string(), date)
}

/// One reading: its name at the left, its figure at the right.
fn fact(label: impl Into<SharedString>, figure: impl Into<SharedString>, ink: u32) -> Div {
    div().w_full().min_h(px(24.)).flex().items_center().gap(px(8.))
        .child(div().flex_1().min_w_0().truncate().text_size(px(13.)).text_color(rgb(ink)).child(label.into()))
        .child(div().flex_none().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK2)).child(figure.into()))
}

/// What this process holds, and its processor ticks so far.
fn own() -> Option<(f64, u64)> {
    let statm = std::fs::read_to_string("/proc/self/statm").ok()?;
    let pages: f64 = statm.split_whitespace().nth(1)?.parse().ok()?;
    let stat = std::fs::read_to_string("/proc/self/stat").ok()?;
    // After the command's name, which may hold spaces: utime and stime are the 12th and 13th.
    let rest = &stat[stat.rfind(')')? + 2..];
    let mut fields = rest.split_whitespace().skip(11);
    let ticks = fields.next()?.parse::<u64>().ok()? + fields.next()?.parse::<u64>().ok()?;
    Some((pages * 4096. / (1 << 20) as f64, ticks))
}

const HOURS: &str = "5-hour limit";
const WEEK: &str = "Weekly \u{b7} all models";

/// The plan's limits in `usage.get`'s windows for Claude, at `now`: the two every plan has, then
/// those of one model (Fable's week), which run out by themselves while the others have room.
fn windows(usage: &Value, now: i64) -> Vec<(&'static str, f64, Option<i64>, bool)> {
    let of = |family: &str| usage.as_object().into_iter().flatten().map(|(key, _)| key.as_str()).find(|key| key.to_ascii_lowercase().contains(family));
    let models = [("Weekly \u{b7} Fable", "fable"), ("Weekly \u{b7} Opus", "opus"), ("Weekly \u{b7} Sonnet", "sonnet")].map(|(label, family)| (label, of(family)));
    [(HOURS, Some("five_hour")), (WEEK, Some("seven_day"))].into_iter().chain(models)
        .filter_map(|(label, key)| {
            let window = &usage[key?];
            let used = window["used_pct"].as_f64()?;
            let resets = window["resets_at"].as_i64();
            Some(match resets {
                Some(at) if at <= now => (label, 0., None, true),
                _ => (label, used, resets, false),
            })
        }).collect()
}

impl Meters {
    pub fn new(link: Arc<Link>, cx: &mut Context<Self>) -> Self {
        let mut meters = Meters { link, usage: Value::Null, resources: Value::Null, own: (0., 0.), ticks: None, open: None, front: true, reading: false, read_at: None, soon: None };
        meters.read(cx);
        meters
    }

    /// The window came to the front or went behind another: behind, nothing is read.
    pub fn front(&mut self, front: bool, cx: &mut Context<Self>) {
        self.front = front;
        if front {
            cx.notify();
        } else {
            self.soon = None;
        }
    }

    /// A turn began or ended: the plan's usage is read again now.
    pub fn changed(&mut self, cx: &mut Context<Self>) {
        if self.front && !self.reading {
            self.soon = None;
            self.read(cx);
        }
    }

    fn read(&mut self, cx: &mut Context<Self>) {
        self.reading = true;
        let link = self.link.clone();
        cx.spawn(async move |this, cx| {
            let (usage, resources, own) = cx.background_executor().spawn(async move {
                (link.call("usage.get", json!({"provider": "claude"})), link.call("app.resources.get", json!({"disk": false})), own())
            }).await;
            this.update(cx, |meters, cx| {
                (meters.reading, meters.read_at) = (false, Some(Instant::now()));
                if let Ok(out) = usage {
                    meters.usage = out["usage"].get(0).map_or(Value::Null, |reading| reading["windows"].clone());
                }
                if let Ok(out) = resources {
                    meters.resources = out;
                }
                if let Some((mb, ticks)) = own {
                    let now = Instant::now();
                    // Ticks are hundredths of a second: a share of one core over the time between readings.
                    let cpu = meters.ticks.map_or(0., |(before, at)| (ticks.saturating_sub(before)) as f64 / now.duration_since(at).as_secs_f64().max(0.001));
                    (meters.own, meters.ticks) = ((mb, cpu), Some((ticks, now)));
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Memory and processor: the window, the engine, and each agent that runs.
    fn parts(&self) -> Vec<(String, f64, f64)> {
        let mut parts = vec![("This window".to_string(), self.own.0, self.own.1)];
        let relay = &self.resources["relay"];
        if relay["rss_mb"].is_number() {
            parts.push(("Engine".into(), relay["rss_mb"].as_f64().unwrap_or(0.), relay["cpu_pct"].as_f64().unwrap_or(0.)));
        }
        let mut agents: Vec<(String, f64, f64)> = self.resources["panes"].as_array().into_iter().flatten()
            .filter(|pane| pane["pid"].is_number())
            .map(|pane| (pane["session"].as_str().unwrap_or_default().to_string(), pane["memory_mb"].as_f64().unwrap_or(0.).max(pane["rss_mb"].as_f64().unwrap_or(0.)), pane["cpu_pct"].as_f64().unwrap_or(0.)))
            .collect();
        agents.sort_by(|a, b| b.1.total_cmp(&a.1));
        parts.extend(agents);
        parts
    }

    /// The plan's windows: what is used of each, and when it resets. Claude reports only after
    /// a turn, so a window whose reset has passed since has rolled over: nothing of it is used, and
    /// its time is `None` with `true` (v4's `Window::stale`).
    fn windows(&self) -> Vec<(&'static str, f64, Option<i64>, bool)> {
        windows(&self.usage, std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |now| now.as_secs() as i64))
    }

    fn holds_card(&self) -> Div {
        let parts = self.parts();
        let column = |text: String, width: f32| div().w(px(width)).flex_none().flex().justify_end().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK2)).child(SharedString::from(text));
        let mut card = div().w(px(300.)).p(px(12.)).flex().flex_col()
            .child(div().w_full().h(px(22.)).flex().items_center().text_size(px(12.)).text_color(rgb(INK3))
                .child(div().flex_1().child("What Relay holds"))
                .child(column("CPU".into(), 48.)).child(column("Memory".into(), 72.)));
        for (at, (name, mb, cpu)) in parts.iter().enumerate() {
            if at == 2 {
                card = card.child(caps("Agents", ""));
            }
            card = card.child(div().w_full().h(px(24.)).flex().items_center()
                .child(div().flex_1().min_w_0().truncate().text_size(px(13.)).text_color(rgb(if at < 2 { INK } else { INK2 })).child(SharedString::from(name.clone())))
                .child(column(format!("{cpu:.0}%"), 48.)).child(column(memory(*mb), 72.)));
        }
        if parts.len() <= 2 {
            card = card.child(caps("Agents", "")).child(quiet("None running."));
        }
        let machine = &self.resources["machine"];
        if let Some(total) = machine["total_mb"].as_f64().filter(|total| *total > 0.) {
            let used = total - machine["available_mb"].as_f64().unwrap_or(total);
            card = card.child(rule()).child(fact("Machine", format!("{} of {}", memory(used), memory(total)), INK)).child(meter(used / total, share_color(used / total)));
        }
        card
    }

    fn usage_card(&self) -> Div {
        let mut card = div().w(px(300.)).p(px(12.)).flex().flex_col().gap(px(10.))
            .child(div().text_size(px(12.)).text_color(rgb(INK3)).child("Plan usage limits"));
        let windows = self.windows();
        if windows.is_empty() {
            return card.child(quiet("No reading yet. Claude reports one after a turn."));
        }
        for (label, used, resets, reset) in windows {
            let when = if reset { Some("Reset since the last report".to_string()) } else { resets.map(|at| format!("Resets {}", clock(at))) };
            card = card.child(div().w_full().flex().flex_col().gap(px(4.))
                .child(div().w_full().flex().items_center().gap(px(8.)).text_size(px(13.))
                    .child(div().flex_1().min_w_0().truncate().child(label))
                    .children(when.map(|when| div().text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(when))))
                    .child(div().w(px(64.)).flex_none().text_right().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK2)).child(SharedString::from(format!("{used:.0}% used")))))
                .child(meter(used / 100., share_color(used / 100.))));
        }
        card
    }

    /// A press on a card's key: `was` is whether that card was open when the press began, since
    /// the press outside an open card has closed it by the time the key hears it.
    fn toggle(&mut self, card: Card, was: bool, cx: &mut Context<Self>) {
        self.open = (!was).then_some(card);
        cx.notify();
    }
}

impl Render for Meters {
    fn render(&mut self, _: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        // The next reading 15 s after the last, while the window is in front.
        if self.front && self.soon.is_none() && !self.reading {
            let since = self.read_at.map_or(EVERY, |at| at.elapsed());
            if since >= EVERY {
                self.read(cx);
            } else {
                self.soon = Some(cx.spawn(async move |this, cx| {
                    cx.background_executor().timer(EVERY - since).await;
                    this.update(cx, |meters, cx| {
                        meters.soon = None;
                        if meters.front {
                            meters.read(cx);
                        }
                    }).ok();
                }));
            }
        }
        let parts = self.parts();
        let (mb, cpu) = parts.iter().fold((0., 0.), |(mb, cpu), part| (mb + part.1, cpu + part.2));
        let said = format!("{}, {cpu:.0}% CPU", memory(mb));
        // The tightest of the plan's windows is the ring's: of those that stop every model, as one
        // model's own full is no reason to wait.
        let tightest = self.windows().into_iter().filter(|(label, ..)| [HOURS, WEEK].contains(label)).map(|(_, used, _, _)| used).fold(None, |most: Option<f64>, used| Some(most.map_or(used, |most| most.max(used))));
        let open = self.open;
        let close = cx.listener(|meters: &mut Meters, _: &gpui::MouseDownEvent, _, cx| {
            meters.open = None;
            cx.notify();
        });
        let card = |body: Div, id: &'static str| div().absolute().bottom(px(30.)).left(px(300.))
            .child(rises(id, body.occlude().font_family(SANS).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).on_mouse_down_out(close)));
        let holds = drops(div().id("holds").flex_1().min_w_0().h(px(26.)).px(px(6.)).flex().items_center().gap(px(8.)).rounded(px(7.)).cursor_pointer()
            .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).hover(|s| s.bg(rgb(HOVER)))
            .child(div().min_w_0().truncate().child(SharedString::from(said))),
            open == Some(Card::Holds), cx.listener(|meters, was: &bool, _, cx| meters.toggle(Card::Holds, *was, cx)));
        let usage = drops(div().id("usage").h(px(26.)).px(px(6.)).flex().flex_none().items_center().gap(px(6.)).rounded(px(7.)).cursor_pointer()
            .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).hover(|s| s.bg(rgb(HOVER)))
            .tooltip(|window, cx| gpui_component::tooltip::Tooltip::new("Plan usage limits").build(window, cx))
            // In the ink of the rest until it is near its end.
            .when(tightest.is_some_and(|used| used >= 80.), |key| key.text_color(rgb(share_color(tightest.unwrap_or(0.) / 100.))))
            .child(SharedString::from(tightest.map_or_else(|| "Plan usage".to_string(), |used| format!("{used:.0}% of plan used")))),
            open == Some(Card::Usage), cx.listener(|meters, was: &bool, _, cx| meters.toggle(Card::Usage, *was, cx)));
        div().relative().w_full().h(px(28.)).flex().items_center().gap(px(2.)).text_size(px(13.)).text_color(rgb(INK2))
            .child(holds).child(usage)
            .children(match open {
                Some(Card::Holds) => Some(card(self.holds_card(), "holds-card")),
                Some(Card::Usage) => Some(card(self.usage_card(), "usage-card")),
                None => None,
            })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_models_own_week_is_shown_after_the_plans_limits() {
        let usage = json!({"seven_day": {"used_pct": 40.0, "resets_at": 900}, "five_hour": {"used_pct": 12.0, "resets_at": 100}, "seven_day_fable": {"used_pct": 88.0, "resets_at": 900}, "overage": {"used_pct": 1.0}});
        assert_eq!(windows(&usage, 500), [(HOURS, 0., None, true), (WEEK, 40., Some(900), false), ("Weekly \u{b7} Fable", 88., Some(900), false)]);
        assert!(windows(&Value::Null, 500).is_empty());
    }
}

//! One chat: what was said, the work between in stretches, what waits for a yes, the line of
//! what is happening now, and the field.
//!
//! What a row says is `relay_chat`'s (`rows`, `status`); here it is only drawn.
use crate::cards::{Card, Pressed};
use crate::icons::icon;
use crate::link::{Link, Refused};
use crate::theme::*;
use gpui::{
    AnyElement, Context, Div, Entity, EventEmitter, ExternalPaths, FollowMode, FontWeight, ListAlignment, ListState, MouseButton, MouseDownEvent, MouseMoveEvent, ObjectFit, RenderImage, SharedString, Stateful, StyleRefinement, Subscription, Task, WeakEntity,
    Window, canvas, div, img, list, prelude::*, px, relative, rgb,
};
use gpui_component::input::{InputEvent, Paste, Textarea, TextareaState};
use gpui_component::scroll::Scrollbar;
use gpui_component::text::{TextView, TextViewState};
use relay_bus::ops::chat::ChatView;
use relay_chat::links::Place;
use relay_chat::wire::Heard;
use relay_chat::{CallState, ItemKind, Row, Rows, Screen, Splice, Step, What, Work};
use serde_json::{Value, json};
use std::collections::{HashMap, HashSet};
use std::sync::Arc;
use std::time::{Duration, SystemTime, UNIX_EPOCH};

/// The chat column's width, as the design has it.
const COLUMN: f32 = 720.;

/// About how many bytes of a chat are read before it is first drawn: many times what a window
/// shows of one, and a small part of what a long one holds. The page before it is read next.
const FIRST: u32 = 64 * 1024;

/// How tall a picture stands among what was said.
const PICTURE: f32 = 150.;

/// How many pictures of messages out of view stay made; the ones drawn longest ago go first.
const KEPT_PICTURES: usize = 24;

/// What is written to a chat and not sent: it waits for the chat to be shown again.
pub struct Draft {
    pub words: String,
    pub held: Entity<crate::attach::Held>,
}

/// A picture among what was said: what is drawn, what a press opens (a video behind its poster),
/// and its name under it when it has one.
struct Plate {
    picture: String,
    file: String,
    label: Option<String>,
}

impl Plate {
    fn of(pictures: &[String]) -> Vec<Plate> {
        pictures.iter().map(|path| Plate { picture: path.clone(), file: path.clone(), label: None }).collect()
    }
}

/// A plate's picture as made: none while it is read, for a file that is gone, and once given back
/// out of view, which keeps its width so that its row stands still when it comes back.
#[derive(Default)]
struct Made {
    small: Option<Arc<RenderImage>>,
    wide: Option<f32>,
    given_back: bool,
    /// The drawing of the rows it was last in (`Pane::turn`).
    seen: u64,
}

/// A page of a chat, read off the window's thread into what is shown of it.
struct Page {
    /// None for an older page.
    view: Option<ChatView>,
    screen: Screen,
    rows: Rows,
    earlier: bool,
}

impl Page {
    fn read(result: &str, root: &str) -> Option<Page> {
        let page = relay_chat::wire::Page::lean(result)?;
        let view: Option<ChatView> = serde_json::from_str(page.chat.get()).ok();
        let (mut screen, mut rows) = (Screen::lean(), Rows::default());
        for (seq, at, event) in page.events {
            screen.take(seq, at, event);
        }
        rows.follow(&mut screen, view.as_ref().map_or(root, |view| &view.worktree));
        Some(Page { view, screen, rows, earlier: page.earlier })
    }
}

/// A `design.draw` call of the chat's agent that has not answered yet.
pub enum Draw {
    /// Its input as far as it is written.
    Writing(String),
    /// Its input is whole and the engine runs it.
    Runs,
}

/// The rows of a chat, drawn by themselves: what they painted stands while only the field below
/// them changes, so a letter typed is not the whole conversation laid out again.
struct Said {
    pane: WeakEntity<Pane>,
    _heard: Subscription,
}

impl Render for Said {
    fn render(&mut self, _: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        div().id("rows").role(gpui::Role::Log).size_full().overflow_hidden().children(
            self.pane.update(cx, |pane, cx| {
                pane.drawn = crate::cards::drawn();
                pane.turn += 1;
                list(pane.list.clone(), cx.processor(|pane: &mut Pane, ix: usize, window, cx| pane.row(ix, window, cx))).size_full()
            }).ok(),
        )
    }
}

/// Over the rows: the bar that scrolls them, and the way back to the last one. A view beside
/// [`Said`] and not a part of it, so a bar that fades does not lay the conversation out again at
/// every frame of it. While the chat follows its end the bar stands only under the pointer: each
/// word that came moved the end, and the bar came and went with it.
struct Edge {
    list: ListState,
    said: Entity<Said>,
    /// The pointer is where the bar is.
    over: bool,
}

impl Render for Edge {
    fn render(&mut self, _: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        let follows = self.list.is_following_tail();
        let up = !follows && self.list.max_offset_for_scrollbar().y > px(0.) && !self.list.is_scrolled_to_end().unwrap_or(false);
        let bar = !follows || self.over || self.list.is_scrollbar_dragging();
        let (list, said) = (self.list.clone(), self.said.entity_id());
        div().absolute().inset_0()
            // The bar moves the list, and the list is another view: it is told. Whether the list
            // is at its end is known only once it is laid out, which is after this is drawn.
            .child(canvas(|_, _, _| {}, move |_, _, window, cx| {
                if list.is_following_tail() != follows {
                    window.request_animation_frame();
                }
                if bar {
                    window.on_mouse_event({
                        let list = list.clone();
                        move |_: &MouseMoveEvent, phase, _, cx| if phase.bubble() && list.is_scrollbar_dragging() { cx.notify(said) }
                    });
                    window.on_mouse_event(move |_: &MouseDownEvent, _, window, cx| {
                        let at = list.logical_scroll_top();
                        let list = list.clone();
                        window.defer(cx, move |_, cx| {
                            let now = list.logical_scroll_top();
                            if (now.item_ix, now.offset_in_item) != (at.item_ix, at.offset_in_item) { cx.notify(said) }
                        });
                    });
                }
                let _ = cx;
            }).absolute().size_0())
            .child(div().id("bar").absolute().top_0().bottom_0().right_0().w(px(16.)).on_hover(cx.listener(|edge, over: &bool, _, cx| {
                edge.over = *over;
                cx.notify();
            })))
            .children(bar.then(|| Scrollbar::vertical(&self.list)))
            .children(up.then(|| div().absolute().left_0().right_0().bottom(px(16.)).flex().justify_center().child(crate::theme::rises_in("latest-in",
                div().id("latest").size(px(32.)).flex().items_center().justify_center().rounded_full().bg(rgb(CARD)).border_1().border_color(edge2()).cursor_pointer()
                    .hover(|s| s.bg(rgb(CONTROL))).tab_index(0).focus_visible(ring).tooltip(|window, cx| gpui_component::tooltip::Tooltip::new("Latest").build(window, cx))
                    .child(icon("arrow-down", 16, INK))
                    .on_click(cx.listener(|edge, _, _, cx| {
                        edge.list.set_follow_mode(FollowMode::Tail);
                        edge.list.scroll_to_end();
                        edge.said.update(cx, |_, cx| cx.notify());
                        cx.notify();
                    })),
            ))))
    }
}

pub struct Pane {
    said: Entity<Said>,
    edge: Entity<Edge>,
    link: Arc<Link>,
    pub view: ChatView,
    screen: Screen,
    rows: Rows,
    list: ListState,
    /// The reply being written, by its event: its text is handed to the kit as it comes, and
    /// the window draws once it is read, not before and after.
    writing: Option<(i64, Entity<TextViewState>)>,
    /// The line of what is happening, as last drawn.
    told: Option<relay_chat::Status>,
    /// What the line over the field said when last drawn (working, asking, how it rested), and
    /// since when it says what it says now: a change of it while the chat is in view turns the
    /// line (`theme::turns`); the first drawing does not, the page arriving already fades.
    line: Option<(String, Option<std::time::Instant>)>,
    /// Stretches of work the person opened or shut; the others are open while they run.
    opened: HashMap<i64, bool>,
    /// The charts among what was said, by the text's event and their place in it: made when
    /// first drawn, kept so they are not read again at every frame.
    charts: HashMap<(i64, usize), Entity<crate::chart::Card>>,
    /// The cards of what was said (a design, a file, a video), by the text's event, the piece of
    /// it they are in and their place there: made and kept as charts are.
    cards: HashMap<(i64, usize, usize), Entity<crate::cards::Card>>,
    /// How many times a card had been drawn when the rows last were: one drawn since is in view.
    drawn: u64,
    input: Entity<TextareaState>,
    /// Pictures pasted or dropped on the field, to go with its words.
    held: Entity<crate::attach::Held>,
    /// The pictures of messages, made small when first drawn, [`KEPT_PICTURES`] kept at most out of
    /// view; given back when the chat leaves the window.
    small: HashMap<String, Made>,
    /// The screen's pixels to one of the window's: what a picture is made for.
    scale: f32,
    /// How many times the rows were drawn: a picture not in the last drawing is out of view.
    turn: u64,
    /// The agent's own questions to the person (`ask.question`, `ask.pick`, `ask.review`), still
    /// open: cards over the field, read on opening and on `ask.changed` for this chat.
    questions: Vec<relay_chat::asked::Asked>,
    /// The question the field's words answer, chosen with its card's "Write an answer". With none,
    /// what is written is a message, whatever is asked and whichever of a card's keys is pressed.
    writing_to: Option<i64>,
    /// Asks for a yes answered from here: each waits for the engine to say so in the chat.
    answering: HashSet<String>,
    /// Reads of the questions asked for: only the answer to the last is shown.
    asking: u64,
    /// The field's placeholder as last set.
    hint: &'static str,
    /// The model of this PC it runs on, by name: it answers about the person's data and reads
    /// no folder.
    local: Option<String>,
    loading: bool,
    /// Relay holds more of this chat than is shown.
    earlier: bool,
    /// The page before what is shown is being read. Events are shown meanwhile.
    before: bool,
    /// Reading the page before what is shown failed: it is not asked for again until the chat is.
    unread: bool,
    /// Events that came while the chat was being read.
    early: Vec<Heard>,
    /// Reads of the whole chat asked for: only the answer to the last is shown.
    loads: u64,
    /// The engine said how the chat stands while it was read: newer than what the read says.
    told_view: bool,
    error: Option<String>,
    /// Repaints the times once a second, only while a turn runs.
    ticker: Option<Task<()>>,
    /// The list of models and efforts under the field is open.
    picking: Option<Pick>,
    /// The key that switches skills and plugins for the chat's project; none on a model of this PC.
    kits: Option<Entity<crate::kits::Kits>>,
    /// The context's card is open, from its ring beside the model's key.
    measuring: bool,
    /// The person changed the model here: the agent that had started then, which no longer
    /// says what the chat runs on.
    switched_from: Option<Option<(String, String)>>,
    /// Commands opened to read what they printed, by their step.
    read: HashSet<i64>,
    /// Asks whose long detail the person opened whole, by their row.
    unfolded: HashSet<i64>,
    /// Enter was pressed while a picture pasted or dropped was still being read: the message
    /// goes once it is, with it.
    sending: bool,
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

/// The names of this PC's models (`thread.models`), by id: an id such as `qwen35-4b` cannot say
/// "Qwen3.5 4B" by itself.
static LOCAL_NAMES: std::sync::RwLock<Vec<(String, String)>> = std::sync::RwLock::new(Vec::new());

pub fn know_locals(names: Vec<(String, String)>) {
    *LOCAL_NAMES.write().unwrap_or_else(|e| e.into_inner()) = names;
}

/// A model of this PC's name, if `model` is one.
pub fn local_name(model: &str) -> Option<String> {
    LOCAL_NAMES.read().unwrap_or_else(|e| e.into_inner()).iter().find(|(id, _)| id == model).map(|(_, name)| name.clone())
}

/// One of Claude Code's models, as it lists them (`provider.list`'s `models`).
#[derive(Clone, Debug, PartialEq)]
pub struct Offered {
    /// What a chat is started with: `fable`, `default`, a full id.
    pub value: String,
    /// "Fable 5.2".
    pub name: String,
    /// The full id the value stands for: `claude-fable-5-2`.
    pub model: Option<String>,
    pub efforts: Vec<String>,
    /// Under Claude Code's "more models", not among its main choices.
    pub more: bool,
}

/// Claude Code's models: empty until the engine has read them, and while it is not installed.
static CLAUDE_MODELS: std::sync::RwLock<Vec<Offered>> = std::sync::RwLock::new(Vec::new());

/// Claude Code's models in a `provider.list` answer.
pub fn offered_in(providers: &Value) -> Vec<Offered> {
    let claude = providers["providers"].as_array().into_iter().flatten().find(|provider| provider["provider"] == "claude");
    claude.and_then(|claude| claude["models"].as_array()).into_iter().flatten().filter_map(|model| Some(Offered {
        value: model["value"].as_str()?.to_string(),
        name: model["name"].as_str()?.to_string(),
        model: model["model"].as_str().map(str::to_string),
        efforts: model["efforts"].as_array().into_iter().flatten().filter_map(|effort| effort.as_str().map(str::to_string)).collect(),
        more: model["more"] == true,
    })).collect()
}

/// Takes Claude Code's models in; whether they differ from those known.
pub fn know_offered(list: Vec<Offered>) -> bool {
    let mut known = CLAUDE_MODELS.write().unwrap_or_else(|e| e.into_inner());
    let changed = *known != list;
    *known = list;
    changed
}

fn offered() -> std::sync::RwLockReadGuard<'static, Vec<Offered>> {
    CLAUDE_MODELS.read().unwrap_or_else(|e| e.into_inner())
}

/// Claude Code's name for a model, by what is sent (`fable`) or its full id (`claude-fable-5-2`).
fn offered_name(model: &str) -> Option<String> {
    let model = model.split('[').next().unwrap_or(model);
    let known = offered();
    let named = known.iter().filter(|one| one.value != "default");
    named.clone().find(|one| one.value == model).or_else(|| named.clone().find(|one| one.model.as_deref() == Some(model))).map(|one| one.name.clone())
}

/// The models a chat can ask for, as a person reads them, and what is sent for each; `None` is
/// the person's own default. Claude Code's main choices once they are known ("Fable 5.2"), else
/// the families it has always had (`shell::MODELS`).
pub fn choices() -> Vec<(String, Option<String>)> {
    let known = offered();
    let main: Vec<(String, Option<String>)> = known.iter().filter(|one| !one.more && one.value != "default").map(|one| (one.name.clone(), Some(one.value.clone()))).collect();
    let rest = if main.is_empty() { crate::shell::MODELS[1..].iter().map(|(name, sent)| (name.to_string(), sent.map(str::to_string))).collect() } else { main };
    std::iter::once((crate::shell::MODELS[0].0.to_string(), None)).chain(rest).collect()
}

/// One line of the model's or the effort's list: what it is called, a word beside it, and what
/// is sent for it. The person's default is the line it stands for and sends nothing, so a chat
/// on it follows the default when that changes.
#[derive(Clone, Debug, PartialEq)]
pub struct Offer {
    pub name: String,
    pub note: Option<&'static str>,
    pub sent: Option<String>,
}

const DEFAULT: &str = "your default";

/// The list of models: the default marked where it stands, or a line of its own when it is not
/// one of them (or is not known).
pub fn models_offered() -> Vec<Offer> {
    offers(choices().into_iter().skip(1).map(|(name, sent)| (name, sent, None)).collect(), default_model())
}

/// The list of efforts `model` takes, the default marked the same way.
pub fn efforts_offered(model: Option<&str>) -> Vec<Offer> {
    let takes = efforts_for(model).into_iter().filter_map(|(name, sent)| {
        let sent = sent?;
        let note = match sent { "low" => Some("fastest"), "max" => Some("most thorough"), _ => None };
        Some((name.to_string(), Some(sent.to_string()), note))
    }).collect();
    offers(takes, DEFAULT_EFFORT.get().cloned().flatten().map(|effort| effort_name(&effort)))
}

fn offers(listed: Vec<(String, Option<String>, Option<&'static str>)>, mine: Option<String>) -> Vec<Offer> {
    let at = mine.as_ref().and_then(|mine| listed.iter().position(|(name, ..)| name == mine));
    let own = at.is_none().then(|| match mine {
        Some(mine) => Offer { name: mine, note: Some(DEFAULT), sent: None },
        None => Offer { name: "Your default".into(), note: None, sent: None },
    });
    own.into_iter().chain(listed.into_iter().enumerate().map(|(nth, (name, sent, note))| if at == Some(nth) {
        Offer { name, note: Some(DEFAULT), sent: None }
    } else {
        Offer { name, note, sent }
    })).collect()
}

/// Which of `offers` is on for what was asked: by what it sends, else by its name (`called`), as
/// the default asked for by name is the default's line.
pub fn offer_on(offers: &[Offer], asked: Option<&str>, called: impl Fn(&str) -> String) -> Option<usize> {
    offers.iter().position(|offer| offer.sent.as_deref() == asked).or_else(|| {
        let named = called(asked?);
        offers.iter().position(|offer| offer.name == named)
    })
}

/// The words on the effort's key: "High effort", the person's own when none is asked for.
pub fn effort_label(asked: Option<&str>) -> String {
    match asked.map(str::to_string).or_else(|| DEFAULT_EFFORT.get().cloned().flatten()) {
        Some(effort) => format!("{} effort", effort_name(&effort)),
        None => "Default effort".into(),
    }
}

/// A line of those lists: a check where it is on, its name, and the word beside it.
pub fn offer_row(id: impl Into<gpui::ElementId>, offer: &Offer, on: bool) -> Stateful<Div> {
    crate::shell::row(id, on).h(px(36.)).px(px(10.)).text_size(px(14.)).text_color(rgb(INK))
        .child(div().w(px(16.)).flex_none().children(on.then(|| icon("check", 16, INK))))
        .child(div().flex_none().font_weight(FontWeight::MEDIUM).child(SharedString::from(offer.name.clone())))
        .children(offer.note.map(|note| div().min_w_0().truncate().text_size(px(13.)).text_color(rgb(INK2)).child(note)))
}

/// The key that opens one of those lists.
pub fn offer_key(id: &'static str, label: impl Into<SharedString>, open: bool) -> Stateful<Div> {
    key(id, label).text_color(rgb(INK)).when(open, |key| key.bg(rgb(SELECTED))).child(icon(if open { "chevron-up" } else { "chevron-down" }, 12, INK2))
}

/// A stored or chosen model, if it is still one of the [`choices`]: else the person's default.
pub fn chosen(model: Option<&str>) -> Option<String> {
    model.filter(|model| choices().iter().any(|(_, sent)| sent.as_deref() == Some(model))).map(str::to_string)
}

/// The efforts a model takes, as `shell::EFFORTS` names them, the person's default first: all of
/// them while Claude Code has not said otherwise.
pub fn efforts_for(model: Option<&str>) -> Vec<(&'static str, Option<&'static str>)> {
    let known = offered();
    let model = model.map(str::to_string).or_else(|| DEFAULT_MODEL.get().cloned().flatten()).unwrap_or_else(|| "default".into());
    let takes = known.iter().find(|one| one.value == model).map(|one| one.efforts.clone()).filter(|efforts| !efforts.is_empty());
    crate::shell::EFFORTS.iter().copied().filter(|(_, sent)| sent.is_none_or(|sent| takes.as_ref().is_none_or(|takes| takes.iter().any(|one| one == sent)))).collect()
}

/// A model's id as a person says it: `claude-fable-5-2` is "Fable 5.2", `qwen35-4b` "Qwen3.5 4B",
/// and `fable` what Claude Code calls it today ("Fable 5.2"), "Fable" until it has said.
pub fn model_name(model: &str) -> String {
    if let Some(name) = local_name(model) {
        return name;
    }
    if let Some(name) = offered_name(model) {
        return name;
    }
    let claude = model.starts_with("claude-") || ["fable", "opus", "sonnet", "haiku"].iter().any(|family| model.starts_with(family));
    if !claude {
        // Not known yet: its words, each begun in capitals, and a size such as "4b" as "4B".
        return model.split(['-', '_']).filter(|word| !word.is_empty()).map(|word| {
            let mut word = word.to_string();
            if word.len() <= 4 && word.ends_with('b') && word[..word.len() - 1].chars().all(|c| c.is_ascii_digit() || c == '.') { word.make_ascii_uppercase() }
            if let Some(first) = word.get_mut(0..1) { first.make_ascii_uppercase() }
            word
        }).collect::<Vec<_>>().join(" ");
    }
    let name = model.strip_prefix("claude-").unwrap_or(model);
    let (family, version) = name.split_once('-').unwrap_or((name, ""));
    let version: Vec<&str> = version.split('-').filter(|part| (1..=2).contains(&part.len()) && part.chars().all(|c| c.is_ascii_digit())).collect();
    let mut family = family.to_string();
    if let Some(first) = family.get_mut(0..1) {
        first.make_ascii_uppercase();
    }
    if version.is_empty() { family } else { format!("{family} {}", version.join(".")) }
}

/// The model Claude Code runs when none is asked for: the person's own setting, as they wrote it
/// (`fable`). Read once, off the window's thread ([`read_default_model`]).
static DEFAULT_MODEL: std::sync::OnceLock<Option<String>> = std::sync::OnceLock::new();

/// That model as its name says it, with its version once Claude Code has listed its models
/// ("Fable 5.2"); with no setting of the person's, the one Claude Code recommends ("Opus 5.5").
pub fn default_model() -> Option<String> {
    match DEFAULT_MODEL.get().cloned().flatten() {
        Some(mine) => Some(model_name(&mine)),
        None => {
            let recommended = offered().iter().find(|one| one.value == "default").and_then(|one| one.model.clone());
            recommended.map(|model| model_name(&model))
        }
    }
}

/// The effort Claude Code thinks at when none is asked for, when the person's settings say it.
static DEFAULT_EFFORT: std::sync::OnceLock<Option<String>> = std::sync::OnceLock::new();

/// Reads the model and effort in the person's Claude Code settings (`model` and `effortLevel`, in
/// the settings file of `CLAUDE_CONFIG_DIR` or `~/.claude`), or `ANTHROPIC_MODEL` and
/// `CLAUDE_CODE_EFFORT_LEVEL`, which come before them.
pub fn read_default_model() {
    if DEFAULT_MODEL.get().is_some() {
        return;
    }
    let settings = || -> Option<Value> {
        let dir = std::env::var_os("CLAUDE_CONFIG_DIR").map(std::path::PathBuf::from).or_else(|| std::env::var_os("HOME").map(|home| std::path::Path::new(&home).join(".claude")))?;
        serde_json::from_slice(&std::fs::read(dir.join("settings.json")).ok()?).ok()
    };
    let settings = settings().unwrap_or(Value::Null);
    let said = |env: &str, stored: &str| std::env::var(env).ok().filter(|said| !said.trim().is_empty()).or_else(|| settings[stored].as_str().map(str::to_string));
    let named = said("ANTHROPIC_MODEL", "model");
    let effort = said("CLAUDE_CODE_EFFORT_LEVEL", "effortLevel").map(|effort| effort.trim().to_lowercase());
    let _ = DEFAULT_EFFORT.set(effort.filter(|effort| crate::shell::EFFORTS.iter().any(|(_, sent)| *sent == Some(effort))));
    // "opus[1m]" is Opus; "default" is no model of its own.
    let named = named.map(|model| model.split('[').next().unwrap_or_default().trim().to_string()).filter(|model| !model.is_empty() && model != "default");
    let _ = DEFAULT_MODEL.set(named);
}

/// An effort as a person reads it: `xhigh` is "Extra high".
pub fn effort_name(effort: &str) -> String {
    crate::shell::EFFORTS.iter().find(|(_, sent)| *sent == Some(effort)).map_or_else(|| {
        let mut effort = effort.to_string();
        if let Some(first) = effort.get_mut(0..1) {
            first.make_ascii_uppercase();
        }
        effort
    }, |(name, _)| name.to_string())
}

/// Which of the two lists under the field is open.
#[derive(Clone, Copy, PartialEq)]
enum Pick {
    Model,
    Effort,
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

/// What the agent pointed at was pressed: the shell opens it beside the chat.
impl EventEmitter<Pressed> for Pane {}

impl Pane {
    /// `draft` is what was written here and not sent when the chat was last left.
    pub fn new(link: Arc<Link>, view: ChatView, local: Option<String>, draft: Option<Draft>, window: &mut Window, cx: &mut Context<Self>) -> Self {
        let input = cx.new(|cx| TextareaState::new(window, cx).auto_grow(1, 10).submit_on_enter(true));
        let held = match draft {
            Some(draft) => {
                input.update(cx, |input, cx| input.set_value(draft.words, window, cx));
                draft.held
            }
            None => cx.new(|_| crate::attach::Held::default()),
        };
        let subs = vec![
            cx.subscribe_in(&input, window, |pane: &mut Pane, _, event: &InputEvent, window, cx| {
                if let InputEvent::PressEnter { shift: false, .. } = event {
                    pane.send(window, cx);
                }
            }),
            // A picture read while Enter waited for it: the message goes now.
            cx.subscribe_in(&held, window, |pane: &mut Pane, held, _: &crate::attach::Taken, window, cx| {
                if pane.sending && !held.read(cx).taking() {
                    pane.send(window, cx);
                }
            }),
        ];
        let list = ListState::new(1, ListAlignment::Top, px(400.));
        list.set_follow_mode(FollowMode::Tail);
        link.watch(&view.session);
        let this = cx.entity();
        let said = cx.new(|cx| Said { pane: this.downgrade(), _heard: cx.observe(&this, |_, _, cx| cx.notify()) });
        let edge = cx.new(|_| Edge { list: list.clone(), said: said.clone(), over: false });
        let mut pane = Pane {
            said, edge, writing: None, told: None, line: None, link, view, screen: Screen::lean(), rows: Rows::default(), list, opened: HashMap::new(), charts: HashMap::new(), cards: HashMap::new(), drawn: 0, input, held, small: HashMap::new(), scale: window.scale_factor(), turn: 0, questions: Vec::new(), writing_to: None, asking: 0, answering: HashSet::new(), hint: "", local, loading: true, earlier: false, before: false, unread: false,
            early: Vec::new(), loads: 0, told_view: false, error: None, ticker: None, picking: None, measuring: false, kits: None, switched_from: None, read: HashSet::new(), unfolded: HashSet::new(), sending: false, _subs: subs,
        };
        if pane.local.is_none() {
            pane.kits = Some(cx.new(|_| crate::kits::Kits::new(pane.link.clone(), pane.view.project_id)));
        }
        pane.load(None, cx);
        pane.asked(cx);
        pane
    }

    /// Reads the agent's open questions to the person again (`ask.list`): on opening the chat,
    /// when one of this chat's changed (`ask.changed`), and when the engine is back.
    pub fn asked(&mut self, cx: &mut Context<Self>) {
        self.asking += 1;
        let nth = self.asking;
        let link = self.link.clone();
        let session = self.view.session.clone();
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call("ask.list", json!({"session": session, "open_only": true})) }).await;
            this.update(cx, |pane, cx| {
                // A list that could not be read leaves the cards as they were, and one read before
                // another was asked for may hold a card answered since.
                if let Ok(list) = got && nth == pane.asking {
                    pane.questions = relay_chat::asked::of(&list);
                    // Answered elsewhere or taken back: what is being written is a message again.
                    pane.writing_to = pane.writing_to.filter(|id| pane.questions.iter().any(|asked| asked.id == *id));
                    cx.notify();
                }
            }).ok();
        }).detach();
    }

    /// Answers one of the agent's questions with `choice`, or with none by the field's words alone.
    /// The words go as its note only when they were written to it (`writing_to`): a message being
    /// written stays in the field.
    fn answer_asked(&mut self, ask: i64, choice: Option<relay_chat::asked::Choice>, window: &mut Window, cx: &mut Context<Self>) {
        let written = self.answer_target(cx) == Some(ask);
        let note = if written { self.input.read(cx).value().to_string() } else { String::new() };
        if !note.trim().is_empty() {
            self.input.update(cx, |input, cx| input.set_value("", window, cx));
        }
        self.writing_to = self.writing_to.filter(|id| *id != ask);
        // Gone at once: the agent has it; a refusal brings it back with the reason.
        self.questions.retain(|asked| asked.id != ask);
        let link = self.link.clone();
        let payload = match &choice {
            Some(choice) => choice.payload(ask, &note),
            None => relay_chat::asked::words(ask, &note),
        };
        cx.spawn_in(window, async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call("ask.answer", payload) }).await;
            this.update_in(cx, |pane, window, cx| {
                // Refused, the words are back in the field, unless others were started there since.
                if got.is_err() && !note.trim().is_empty() && pane.input.read(cx).value().trim().is_empty() {
                    pane.input.update(cx, |input, cx| input.set_value(note, window, cx));
                    pane.writing_to = Some(ask);
                }
                pane.error = got.err().map(|refused| refused.words());
                pane.asked(cx);
                cx.notify();
            }).ok();
        }).detach();
    }

    /// The question the field's words go to: the one chosen, unless pictures are held, which an
    /// answer does not take.
    fn answer_target(&self, cx: &Context<Self>) -> Option<i64> {
        self.writing_to.filter(|_| self.held.read(cx).is_empty())
    }

    /// The line over the field while its words are for a question, and the key that makes them a
    /// message again.
    fn answer_line(&self, cx: &mut Context<Self>) -> Option<Div> {
        let asked = self.questions.iter().find(|asked| Some(asked.id) == self.writing_to)?;
        let answers = self.answer_target(cx).is_some();
        let words = match (answers, asked.words_alone()) {
            (true, true) => format!("Answering: {}", asked.title),
            (true, false) => format!("Answering, sent with the version you press: {}", asked.title),
            (false, _) => "Sends as a message: an answer takes no pictures".to_string(),
        };
        let (dot, ink) = if answers { (accent(), accent()) } else { (INK3, INK2) };
        Some(div().w_full().px(px(8.)).flex().items_center().gap(px(8.)).min_w_0().text_size(px(13.))
            .child(div().size(px(7.)).flex_none().rounded_full().bg(rgb(dot)))
            .child(div().flex_1().min_w_0().truncate().text_color(rgb(ink)).child(SharedString::from(words)))
            .child(key("answer-as", "Write a message instead").on_click(cx.listener(|pane, _, window, cx| {
                pane.writing_to = None;
                pane.focus(window, cx);
                cx.notify();
            }))))
    }

    /// The card of one of the agent's questions: what it asks, what it is about, what to look
    /// at, a key for each answer, and Close, which takes it back unanswered. `target` gives it an
    /// accent edge: the question the field's words answer.
    fn question(&mut self, asked: &relay_chat::asked::Asked, target: bool, cx: &mut Context<Self>) -> Div {
        let id = asked.id;
        let mut card = div().w_full().flex_none().p(px(14.)).rounded(px(14.)).bg(rgb(CARD)).border_1().border_color(if target { rgb(accent()) } else { edge() }).flex().flex_col().gap(px(8.))
            .child(div().flex().items_center().gap(px(8.)).child(icon(if asked.kind == "question" { "info" } else { "file-image" }, 16, accent()))
                .child(div().flex_1().min_w_0().text_size(px(15.)).font_weight(FontWeight::SEMIBOLD).text_color(rgb(INK)).child(SharedString::from(asked.title.clone()))));
        if let Some(detail) = &asked.detail {
            // A long one is folded, as an ask's is, so that the keys under it are in view.
            let (folded, whole) = (relay_chat::folded(detail), self.unfolded.contains(&(i64::MAX - id)));
            card = card.child(div().text_size(px(13.)).text_color(rgb(INK2)).child(gpui_base::SelectableText::new(("asked", id as u64), folded.filter(|_| !whole).unwrap_or(detail).to_string())));
            if folded.is_some() {
                card = card.child(div().flex().child(key(("asked-whole", id as u64), if whole { "Show less" } else { "Show all of it" }).mx(px(-9.)).on_click(cx.listener(move |pane, _, _, cx| {
                    if !pane.unfolded.remove(&(i64::MAX - id)) {
                        pane.unfolded.insert(i64::MAX - id);
                    }
                    cx.notify();
                }))));
            }
        }
        // Each with the name its key says, which is which in a pick; a press opens the file itself.
        let plates: Vec<Plate> = asked.files.iter().filter_map(|file| Some(Plate { picture: file.picture.clone()?, file: file.path.clone(), label: Some(file.label.clone()) })).collect();
        // Seq-like keys of their own, apart from the rows': a question's id from the top.
        if let Some(strip) = self.strip(i64::MAX - id, &plates, false, cx) {
            card = card.child(strip);
        }
        let mut others = div().flex().flex_wrap().gap(px(6.));
        for (at, file) in asked.files.iter().enumerate().filter(|(_, file)| file.picture.is_none()) {
            let path = std::path::PathBuf::from(&file.path);
            others = others.child(crate::kits::edged(("asked-file", (id as u64) << 4 | at as u64), file.label.clone()).child(icon("external-link", 12, INK3))
                .on_click(move |_, _, cx| crate::cards::open(path.clone(), cx)));
        }
        if asked.files.iter().any(|file| file.picture.is_none()) {
            card = card.child(others);
        }
        let mut keys = div().pt(px(2.)).flex().flex_wrap().items_center().gap(px(6.));
        for (n, choice) in asked.choices.iter().enumerate() {
            let chosen = choice.clone();
            let label = choice.label.clone();
            let button = if n == 0 { primary(("answer", (id as u64) << 4 | n as u64), label) } else { key(("answer", (id as u64) << 4 | n as u64), label) };
            keys = keys.child(button.on_click(cx.listener(move |pane, _, window, cx| pane.answer_asked(id, Some(chosen.clone()), window, cx))));
        }
        keys = keys.child(key(("withdraw", id as u64), "Close").on_click(cx.listener(move |pane, _, _, cx| {
            pane.questions.retain(|asked| asked.id != id);
            pane.writing_to = pane.writing_to.filter(|to| *to != id);
            pane.call("ask.withdraw", json!({"ask_id": id}), cx);
        })));
        if self.writing_to != Some(id) {
            keys = keys.child(key(("write-answer", id as u64), "Write an answer").on_click(cx.listener(move |pane, _, window, cx| {
                pane.writing_to = Some(id);
                pane.focus(window, cx);
                cx.notify();
            })));
        }
        card.child(keys)
    }

    pub fn focus(&self, window: &mut Window, cx: &mut Context<Self>) {
        self.input.update(cx, |input, cx| input.focus(window, cx));
    }

    /// Reads the chat's last rows, or with `before` the page that ends before that event.
    fn load(&mut self, before: Option<i64>, cx: &mut Context<Self>) {
        let (link, session, root) = (self.link.clone(), self.view.session.clone(), self.view.worktree.clone());
        // One already shown is read again as far back as a page goes, so it keeps its place.
        let bytes = self.rows.is_empty().then_some(FIRST);
        self.before = before.is_some();
        if before.is_none() {
            (self.loads, self.told_view) = (self.loads + 1, false);
        }
        let nth = self.loads;
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move {
                let text = link.text("chat.get", match before {
                    Some(before) => json!({"session": session, "before": before}),
                    None => json!({"session": session, "bytes": bytes}),
                })?;
                Page::read(&text, &root).ok_or_else(|| Refused { code: String::new(), message: "Relay's engine answered something that is no chat".into(), hint: None })
            }).await;
            this.update(cx, |pane, cx| pane.loaded(got, before, nth, cx)).ok();
        }).detach();
    }

    fn loaded(&mut self, got: Result<Page, Refused>, before: Option<i64>, nth: u64, cx: &mut Context<Self>) {
        // A read of the whole chat asked for after this one is under way: its answer is shown.
        if before.is_none() && nth != self.loads {
            return;
        }
        let page = match got {
            Ok(page) => page,
            Err(refused) => {
                self.error = Some(refused.words());
                if before.is_some() {
                    (self.unread, self.before) = (true, false);
                    return cx.notify();
                }
                // What was heard meanwhile goes on what is shown, as it would have.
                self.loading = false;
                for (seq, at, event) in std::mem::take(&mut self.early) {
                    if seq > self.screen.seq {
                        self.screen.take(seq, at, event);
                    }
                }
                return self.changed(cx);
            }
        };
        if before.is_some() {
            self.before = false;
            // Read again meanwhile: the page goes before another first event than it was read for.
            if before != self.first() {
                return cx.notify();
            }
            (self.earlier, self.error) = (page.earlier, None);
            self.screen.precede(page.screen);
            return self.changed(cx);
        }
        (self.earlier, self.error, self.loading) = (page.earlier, None, false);
        if let Some(view) = page.view.filter(|_| !self.told_view) {
            self.view = view;
        }
        let old = std::mem::replace(&mut self.rows, page.rows);
        self.screen = page.screen;
        let head = old.iter().zip(self.rows.iter()).take_while(|(a, b)| a == b).count();
        let tail = old[head..].iter().rev().zip(self.rows[head..].iter().rev()).take_while(|(a, b)| a == b).count();
        self.respliced(Splice { at: head, removed: old.len() - head - tail, added: self.rows.len() - head - tail });
        for (seq, at, event) in std::mem::take(&mut self.early) {
            if seq > self.screen.seq {
                self.screen.take(seq, at, event);
            }
        }
        if self.agentless() {
            self.screen.agent_gone();
        }
        self.changed(cx);
        // What is in view is drawn: the rest of the last megabyte is read behind it, so it is
        // there before anybody has scrolled to it.
        if let Some(first) = self.first().filter(|_| self.earlier && !self.before) {
            self.load(Some(first), cx);
        }
    }

    /// The number of the first event shown.
    fn first(&self) -> Option<i64> {
        self.screen.items.first().map(|item| item.seq)
    }

    /// Events of this chat, as they happen.
    pub fn heard(&mut self, events: Vec<Heard>, cx: &mut Context<Self>) {
        if self.loading {
            self.early.extend(events);
            return;
        }
        for (seq, at, event) in events {
            if seq > self.screen.seq {
                self.screen.take(seq, at, event);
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

    /// The engine dropped events, or is another one than before: what is shown may have holes.
    pub fn reload(&mut self, link: Arc<Link>, cx: &mut Context<Self>) {
        link.watch(&self.view.session);
        self.link = link;
        (self.loading, self.unread) = (true, false);
        self.load(None, cx);
        self.asked(cx);
    }

    /// The list is told only about the rows that differ: what is in view stays where it is.
    fn respliced(&mut self, Splice { at, removed, added }: Splice) {
        // Row 0 of the list is the head above the first message. The last row has room under it
        // that no other has, so the one before what is new may be less high than it was.
        self.list.splice(at + 1..at + removed + 1, added);
        self.list.remeasure_items(at..at + 1);
    }

    /// Words came for the reply being written and nothing else changed: its text takes them and
    /// draws itself when it has read them. False when more than that is to be drawn.
    fn only_written(&mut self, splice: Splice, cx: &mut Context<Self>) -> bool {
        let (1, 1, Some(Row::Text { seq, text, .. }), Some((written, state))) = (splice.removed, splice.added, self.rows.get(splice.at), &self.writing) else { return false };
        // Out of view, its new height is the list's to know; a chart or a card is more than words.
        if seq != written || !self.list.is_following_tail() || relay_chat::chart::drawn(text) || relay_chat::status(&self.screen) != self.told {
            return false;
        }
        state.update(cx, |state, cx| state.set_text(text, cx));
        true
    }

    /// The chat as the engine now says it is. With no agent running for it, a turn that never said
    /// it ended is over (`relay_chat::Screen::agent_gone`): its clock stops.
    pub fn viewed(&mut self, view: ChatView, cx: &mut Context<Self>) {
        self.view = view;
        self.told_view |= self.loading;
        if self.agentless() && self.screen.agent_gone() {
            self.changed(cx);
        }
        cx.notify();
    }

    /// No agent runs for the chat: asleep, in a terminal, or never started.
    fn agentless(&self) -> bool {
        matches!(self.view.state.as_str(), "asleep" | "terminal" | "new")
    }

    /// The rows follow the screen: the last ones as a reply is written, the first ones when an
    /// older page is put before them.
    fn changed(&mut self, cx: &mut Context<Self>) {
        if let Some(splice) = self.rows.follow(&mut self.screen, &self.view.worktree) {
            if self.only_written(splice, cx) {
                return;
            }
            self.respliced(splice);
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
        // A picture pasted just before Enter is still being read: it goes with the words, once read.
        self.sending = self.held.read(cx).taking();
        if self.sending {
            return;
        }
        let text = self.input.read(cx).value().trim().to_string();
        if text.is_empty() && self.held.read(cx).is_empty() {
            return;
        }
        // Written to a question, they answer it. A pick waits for one of its versions to be pressed.
        if let Some(ask) = self.answer_target(cx) {
            if self.questions.iter().any(|asked| asked.id == ask && asked.words_alone()) {
                self.answer_asked(ask, None, window, cx);
            }
            return;
        }
        self.input.update(cx, |input, cx| input.set_value("", window, cx));
        let pictures = self.held.update(cx, |held, cx| held.send(window, cx));
        let mut ask = json!({"session": self.view.session, "text": text});
        if !pictures.is_empty() {
            ask["pictures"] = json!(pictures.iter().map(|one| one.path.clone()).collect::<Vec<_>>());
        }
        // The engine copies them into the chat's folder: a paste's own file goes once it has.
        let link = self.link.clone();
        cx.spawn_in(window, async move |this, cx| {
            let (got, pictures) = cx.background_executor().spawn(async move {
                let got = link.call("chat.write", ask);
                if got.is_ok() {
                    pictures.iter().for_each(crate::attach::One::done);
                }
                (got, pictures)
            }).await;
            this.update_in(cx, |pane, window, cx| {
                // Refused, what was written is not lost: it is back in the field, unless the
                // person has started another message there since.
                if let Err(refused) = got {
                    if !pictures.is_empty() {
                        pane.held.update(cx, |held, cx| held.back(pictures, cx));
                    }
                    if !text.is_empty() && pane.input.read(cx).value().trim().is_empty() {
                        pane.input.update(cx, |input, cx| input.set_value(text, window, cx));
                    }
                    pane.error = Some(refused.words());
                } else {
                    pane.error = None;
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// The chat leaves the window: the pictures made small for it are given back, and its
    /// agent's words are no longer read off the socket for it. What was written and not sent is
    /// answered, for when it is shown again.
    pub fn leave(&mut self, window: &mut Window, cx: &mut Context<Self>) -> Option<Draft> {
        self.link.watch("");
        // An Enter that waited for a picture to be read is not sent once the person moved on.
        self.sending = false;
        for small in self.small.drain().filter_map(|(_, made)| made.small) {
            let _ = window.drop_image(small);
        }
        for card in self.cards.values() {
            card.update(cx, |card, _| card.forget(window));
        }
        let (words, held) = (self.input.read(cx).value().to_string(), self.held.read(cx));
        (!words.trim().is_empty() || !held.is_empty() || held.taking()).then(|| Draft { words, held: self.held.clone() })
    }

    /// Escape: closes the list or card open under the field, if one is.
    pub fn close(&mut self, cx: &mut Context<Self>) -> bool {
        let open = self.picking.take().is_some() | std::mem::take(&mut self.measuring);
        let kits = self.kits.as_ref().is_some_and(|kits| kits.update(cx, |kits, cx| kits.close(cx)));
        if open {
            cx.notify();
        }
        open || kits
    }

    /// A message's pictures, small: each is read and made small off the window's thread the
    /// first time its row is drawn, on a plate of the height it will have. A press opens the
    /// file itself in the machine's own viewer.
    fn pictures(&mut self, seq: i64, pictures: &[String], cx: &mut Context<Self>) -> Option<Div> {
        self.strip(seq, &Plate::of(pictures), true, cx)
    }

    /// Pictures in a row, made small off the window's thread, each opened by a press:
    /// at the right for the person's, at the left (`end` false) for what a call answered with.
    fn strip(&mut self, seq: i64, plates: &[Plate], end: bool, cx: &mut Context<Self>) -> Option<Div> {
        if plates.is_empty() {
            return None;
        }
        let strip = div().max_w(relative(0.82)).flex().flex_wrap().gap(px(6.));
        let mut strip = if end { strip.justify_end() } else { strip.justify_start() };
        for (at, Plate { picture: path, file, label }) in plates.iter().enumerate() {
            let known = self.small.get_mut(path).map(|made| {
                made.seen = self.turn;
                !std::mem::take(&mut made.given_back)
            });
            if known != Some(true) {
                self.small.entry(path.clone()).or_default().seen = self.turn;
                let (picture, path) = (std::path::PathBuf::from(path), path.clone());
                cx.spawn(async move |this, cx| {
                    let Ok(scale) = this.update(cx, |pane, _| pane.scale) else { return };
                    let small = cx.background_executor().spawn(async move { crate::attach::strip(&picture, (PICTURE * scale).ceil() as u32) }).await;
                    this.update(cx, |pane, cx| {
                        let made = pane.small.entry(path).or_default();
                        // As wide as its shape asks at this height; a very wide one is cut at its sides.
                        made.wide = small.as_ref().map(|small| {
                            let size = small.size(0);
                            (PICTURE * size.width.0 as f32 / (size.height.0 as f32).max(1.)).clamp(60., 420.)
                        });
                        made.small = small;
                        pane.fewer();
                        cx.notify();
                    }).ok();
                }).detach();
            }
            let (video, file) = (path != file, std::path::PathBuf::from(file));
            let plate = div().id(("picture", (seq as u64) << 4 | at as u64)).relative().h(px(PICTURE)).flex_none().rounded(px(10.)).bg(rgb(CONTROL)).border_1().border_color(edge()).overflow_hidden().cursor_pointer()
                .on_click(move |_, _, cx| crate::cards::open(file.clone(), cx));
            let made = self.small.get(path);
            let wide = px(made.and_then(|made| made.wide).unwrap_or(PICTURE));
            let plate = plate.w(wide).children(made.and_then(|made| made.small.clone()).map(|small| img(small).size_full().object_fit(ObjectFit::Cover)))
                .children(video.then(|| div().absolute().inset_0().flex().items_center().justify_center()
                    .child(div().size(px(34.)).flex().items_center().justify_center().rounded_full().bg(gpui::rgba(0x070707CC)).child(icon("play", 14, INK)))));
            strip = strip.child(match label {
                Some(label) => div().flex_none().flex().flex_col().gap(px(4.)).child(plate)
                    .child(div().w(wide).truncate().text_size(px(12.5)).text_color(rgb(INK2)).child(SharedString::from(label.clone()))),
                None => div().flex_none().child(plate),
            });
        }
        Some(strip)
    }

    /// A picture was made: of those out of view, the ones drawn longest ago are given back.
    fn fewer(&mut self) {
        // A question's stand over the field, not among the rows: they are in view while it is open.
        let shown = |path: &String| self.questions.iter().flat_map(|asked| &asked.files).any(|file| file.picture.as_ref() == Some(path));
        let mut away: Vec<(u64, String)> = self.small.iter().filter(|(path, made)| made.small.is_some() && made.seen < self.turn && !shown(path)).map(|(path, made)| (made.seen, path.clone())).collect();
        let over = away.len().saturating_sub(KEPT_PICTURES);
        away.sort_unstable();
        for (_, path) in away.into_iter().take(over) {
            if let Some(made) = self.small.get_mut(&path) {
                (made.small, made.given_back) = (None, true);
            }
        }
    }

    fn stop(&mut self, cx: &mut Context<Self>) {
        self.call("chat.stop", json!({"session": self.view.session}), cx);
    }

    /// Yes or no to an ask. What Claude asked is the chat's to answer; an exception an agent
    /// asked Relay for is a guardrail's, and its yes can last the chat (`lasting`); a call a
    /// guardrail holds is a guardrail's too, and its yes is for that call alone.
    /// A second press while the first is on its way sends nothing: the engine would refuse it.
    fn answer(&mut self, ask: &str, allow: bool, lasting: bool, cx: &mut Context<Self>) {
        if !self.answering.insert(ask.to_string()) {
            return;
        }
        let held = ask.strip_prefix("hold-").and_then(|id| id.parse::<i64>().ok());
        let (op, payload) = match held.or_else(|| ask.strip_prefix("guardrail-").and_then(|id| id.parse::<i64>().ok())) {
            Some(hold) if allow && held.is_some() => ("guardrail.confirm", json!({"hold_id": hold})),
            Some(hold) if allow => ("guardrail.confirm", json!({"hold_id": hold, "scope": if lasting { "session" } else { "once" }})),
            Some(hold) => ("guardrail.reject", json!({"hold_id": hold, "reason": "Denied from the chat"})),
            None => ("chat.answer", json!({"session": self.view.session, "ask": ask, "allow": allow})),
        };
        let (link, ask) = (self.link.clone(), ask.to_string());
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call(op, payload) }).await;
            this.update(cx, |pane, cx| {
                pane.error = got.err().map(|refused| refused.words());
                // Refused, it can be pressed again.
                if pane.error.is_some() {
                    pane.answering.remove(&ask);
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// The person's data changed: the charts drawn from it read again when next drawn.
    pub fn told(&mut self, event: &str, cx: &mut Context<Self>) {
        for card in self.charts.values() {
            card.update(cx, |card, cx| card.told(event, cx));
        }
    }

    /// A design or a video changed: the cards of it are read again when next drawn.
    pub fn pictured(&mut self, event: &str, id: Option<i64>, cx: &mut Context<Self>) {
        for card in self.cards.values() {
            card.update(cx, |card, cx| card.told(event, id, cx));
        }
    }

    /// Words of the chat's agent, with its links opening here what they name here.
    fn linked(&self, view: TextView, cx: &Context<Self>) -> TextView {
        let pane = cx.weak_entity();
        view.selectable(true).on_link_click(move |to, _, _, cx| {
            let to = to.clone();
            pane.update(cx, |pane, cx| pane.follow(&to, cx)).ok();
        })
    }

    /// A link in a sentence was pressed.
    fn follow(&mut self, to: &str, cx: &mut Context<Self>) {
        match Place::read(to, &self.view.worktree) {
            Some(Place::Web(to)) => cx.open_url(&to),
            Some(Place::Picture(path)) => crate::cards::open(std::path::Path::new(&self.view.worktree).join(path), cx),
            Some(Place::Video(id)) => {
                let link = self.link.clone();
                cx.spawn(async move |this, cx| {
                    let got = cx.background_executor().spawn(async move { crate::cards::video(&link, id) }).await;
                    this.update(cx, |pane, cx| {
                        match got {
                            Ok((Some(file), ..)) => crate::cards::open(file, cx),
                            Ok(_) => pane.error = Some("That video has not been rendered yet.".into()),
                            Err(refused) => pane.error = Some(refused.words()),
                        }
                        cx.notify();
                    }).ok();
                }).detach();
            }
            Some(place) => cx.emit(Pressed(place)),
            None => {
                self.error = Some("That link is to something outside this chat's folder.".into());
                cx.notify();
            }
        }
    }

    /// Links that stood on lines of their own, as cards: those with a picture two in a row.
    fn cards(&mut self, seq: i64, piece: usize, cards: Vec<relay_chat::links::Card>, window: &mut Window, cx: &mut Context<Self>) -> Div {
        let root = self.view.worktree.clone();
        let cards: Vec<(String, Place)> = cards.into_iter().filter_map(|card| Place::read(&card.to, &root).map(|to| (card.words, to))).collect();
        let pictured = cards.iter().filter(|(_, to)| Card::pictured(to)).count();
        let mut strip = div().w_full().py(px(4.)).flex().flex_wrap().items_start().gap(px(12.));
        for (at, (words, to)) in cards.into_iter().enumerate() {
            let wide = if pictured > 1 && Card::pictured(&to) { crate::cards::PAIRED } else { crate::cards::WIDE };
            let key = (seq, piece, at);
            // A reply that is finished has another number than while it was written: its cards
            // are the ones already drawn.
            let same = |card: &Entity<Card>| card.read(cx).is(&to, &words);
            if !self.cards.contains_key(&key)
                && let Some(before) = self.cards.iter().find(|((old, in_piece, place), card)| *old != seq && (*in_piece, *place) == (piece, at) && same(card) && !self.rows.iter().any(|row| row.seq() == *old)).map(|(key, _)| *key)
                && let Some(card) = self.cards.remove(&before)
            {
                self.cards.insert(key, card);
            }
            let card = match self.cards.get(&key).filter(|card| card.read(cx).is(&to, &words)) {
                Some(card) => {
                    card.update(cx, |card, _| card.wide = wide);
                    card.clone()
                }
                None => {
                    let figures = if let Place::Change(path) = &to { self.figures(path.as_deref()) } else { (0, 0) };
                    let card = cx.new(|_| Card::new(self.link.clone(), to, &words, &root, wide, figures));
                    cx.subscribe(&card, |_, _, pressed: &Pressed, cx| cx.emit(pressed.clone())).detach();
                    cx.subscribe_in(&card, window, |pane, _, _: &crate::cards::Pictured, window, cx| pane.few(window, cx)).detach();
                    if let Some(old) = self.cards.insert(key, card.clone()) {
                        old.update(cx, |old, _| old.forget(window));
                    }
                    card
                }
            };
            strip = strip.child(card);
        }
        strip
    }

    /// Lines the chat's own edits added and took away, in one file of its folder or in all.
    fn figures(&self, path: Option<&str>) -> (u32, u32) {
        self.screen.items.iter().filter_map(|item| match &item.kind {
            ItemKind::Call { summary, plus, minus, state: CallState::Done, .. } if plus + minus > 0 => {
                // An edit's summary is the file it was made to.
                path.is_none_or(|path| matches!(Place::read(summary, &self.view.worktree), Some(Place::File(file)) if file == path)).then_some((*plus, *minus))
            }
            _ => None,
        }).fold((0, 0), |sum, one| (sum.0 + one.0, sum.1 + one.1))
    }

    /// A card has a new picture: of those out of view, the ones drawn longest ago give theirs back.
    fn few(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let count = self.cards.values().filter(|card| card.read(cx).holds()).count();
        let over = count.saturating_sub(crate::cards::HELD_PICTURES);
        if over == 0 {
            return;
        }
        let mut held: Vec<(u64, &Entity<Card>)> = self.cards.values().map(|card| (card.read(cx).seen, card)).filter(|(seen, card)| *seen < self.drawn && card.read(cx).holds()).collect();
        held.sort_unstable_by_key(|(seen, _)| *seen);
        for (_, card) in held.into_iter().take(over) {
            card.update(cx, |card, _| card.forget(window));
        }
    }

    /// The person's own words: a web address in them is a link that opens the website (what
    /// `relay_chat::links::said_html` makes of them); the rest is selectable words, as before.
    fn person_words(&self, seq: i64, text: &str, cx: &Context<Self>) -> AnyElement {
        match relay_chat::links::said_html(text) {
            Some(html) => self.linked(TextView::html(("user-links", seq as u64), SharedString::from(html)), cx).into_any_element(),
            None => gpui_base::SelectableText::new(("user", seq as u64), SharedString::from(text.to_string())).into_any_element(),
        }
    }

    /// What was said with more than words in it: its words, and each chart or card where it stood.
    fn said_with_more(&mut self, seq: i64, text: &str, partial: bool, window: &mut Window, cx: &mut Context<Self>) -> Div {
        let mut said = div().w_full().flex().flex_col().gap(px(8.)).text_color(rgb(INK));
        for (at, piece) in relay_chat::chart::pieces(text, partial).into_iter().enumerate() {
            said = match piece {
                relay_chat::chart::Piece::Text(words) => said.child(self.linked(TextView::markdown(gpui::ElementId::Name(format!("said-{seq}-{at}").into()), SharedString::from(words)), cx)),
                relay_chat::chart::Piece::Cards(cards) => said.child(self.cards(seq, at, cards, window, cx)),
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

    fn row(&mut self, ix: usize, window: &mut Window, cx: &mut Context<Self>) -> AnyElement {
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
                    .children((!text.is_empty()).then(|| div().max_w(relative(0.82)).px(px(14.)).py(px(9.)).rounded(px(14.)).bg(rgb(CONTROL)).text_color(rgb(INK))
                        .child(self.person_words(*seq, text, cx))))
                    .into_any_element(),
                // Relay's own words to the agent: mail it handed over, a wake.
                relay_chat::Who::Relay => div().w_full().text_size(px(12.)).text_color(rgb(INK3)).child(gpui_base::SelectableText::new(("relayed", *seq as u64), relay_chat::relayed(text))).into_any_element(),
            },
            Some(Row::Text { seq, text, partial }) if relay_chat::chart::drawn(text) => self.said_with_more(*seq, text, *partial, window, cx).into_any_element(),
            Some(Row::Text { seq, text, .. }) if self.screen.working && ix == self.rows.len() || self.writing.as_ref().is_some_and(|(written, _)| written == seq) => {
                if self.writing.as_ref().is_none_or(|(written, _)| written != seq) {
                    self.writing = Some((*seq, cx.new(|cx| TextViewState::markdown(text, cx))));
                }
                div().w_full().text_color(rgb(INK)).children(self.writing.as_ref().map(|(_, state)| {
                    state.update(cx, |state, cx| state.set_text(text, cx));
                    self.linked(TextView::new(state), cx)
                })).into_any_element()
            }
            Some(Row::Text { seq, text, .. }) => div().w_full().text_color(rgb(INK))
                .child(self.linked(TextView::markdown(("said", *seq as u64), SharedString::from(text.clone())), cx)).into_any_element(),
            Some(Row::Work(work)) => self.work(work, cx).into_any_element(),
            Some(ask @ Row::Ask { seq, id, source, title, detail, answer, .. }) => match answer {
                None => self.ask(ask, cx).into_any_element(),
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
                    .child(div().flex_1().min_w_0().truncate().child(SharedString::from(format!("{}: {title} {}", match (*allowed, why.as_deref()) {
                        (true, _) => "Allowed",
                        (false, Some(why)) if why.starts_with("The turn ended") => "Not answered",
                        (false, _) => "Denied",
                    }, detail.lines().next().unwrap_or_default()).trim_end().to_string())))
                    .into_any_element(),
            },
            // What a model on this PC took to answer: a caption under its words.
            Some(Row::Took { text, .. }) => div().w_full().mt(px(-8.)).text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(text.clone())).into_any_element(),
            Some(Row::Notice { seq, text, failed }) => div().w_full().flex().items_start().gap(px(8.)).text_size(px(13.))
                .text_color(rgb(if *failed { HELD } else { INK3 }))
                .child(div().pt(px(3.)).child(icon(if *failed { "alert" } else { "info" }, 14, if *failed { HELD } else { INK3 })))
                .child(div().flex_1().min_w_0().child(gpui_base::SelectableText::new(("notice", *seq as u64), text.clone()))).into_any_element(),
        };
        div().w_full().flex().justify_center().px(px(24.)).pt(px(if ix == 0 { 8. } else { 0. })).pb(px(if ix == self.rows.len() { 26. } else { 18. })).child(div().w_full().max_w(px(COLUMN)).child(body)).into_any_element()
    }

    /// Above the first message: room, and the way to what came before.
    fn head(&mut self, cx: &mut Context<Self>) -> Div {
        let head = div().w_full().pt(px(10.)).flex().justify_center();
        if self.loading {
            return head.text_size(px(13.)).text_color(rgb(INK3)).child("Reading the chat");
        }
        // The top of what is held is in view and Relay holds more: the page before it is read.
        // Not again after it failed, which redrew this head and asked at every frame: the next
        // reading of the chat (the engine back, a lag) asks again.
        if self.earlier {
            if let Some(first) = self.first().filter(|_| !self.before && !self.unread) {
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
        // What it says is cut at the column's edge; its time and its chevron stay in view.
        let (words, time) = if work.live { ("Working".to_string(), time) } else { (work.label(), time.map(|time| format!("\u{b7} {time}"))) };
        let seq = work.seq;
        // Folded, a stretch still says that something in it failed, and only that part is red.
        let failed = Some(work.failures()).filter(|n| *n > 0 && !open).map(|n| div().flex_none().text_color(rgb(HELD)).child(SharedString::from(format!("{n} failed"))));
        // The head fills the column: a line that names a long command is cut inside it.
        let head = div().id(("work", seq as u64)).w_full().flex().items_center().gap(px(6.)).text_size(px(13.)).cursor_pointer().rounded(px(6.)).mx(px(-6.)).px(px(4.)).border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
            .text_color(rgb(INK3)).hover(|s| s.text_color(rgb(INK2)))
            .child(div().min_w_0().truncate().child(SharedString::from(words)))
            .children(time.map(|time| div().flex_none().child(SharedString::from(time))))
            .children(failed)
            .child(icon(if open { "chevron-down" } else { "chevron-right" }, 12, INK3))
            .on_click(cx.listener(move |pane, _, _, cx| {
                pane.opened.insert(seq, !open);
                // Its height changed: the list measures it again.
                if let Some(at) = pane.rows.iter().position(|row| row.seq() == seq) {
                    pane.list.remeasure_items(at + 1..at + 2);
                }
                cx.notify();
            }));
        // What the agent looked at in pictures (a render, a picture sheet, a shot of the game),
        // folded or not, so the person sees what it judged.
        let shown = work.pictures();
        let column = div().w_full().flex().flex_col().items_start().child(head)
            .children(self.strip(seq, &Plate::of(&shown), false, cx).map(|strip| strip.pt(px(6.))));
        if !open {
            return column;
        }
        let steps: Vec<Div> = work.steps.iter().map(|one| self.step(seq, one, cx)).collect();
        column.child(div().w_full().pt(px(6.)).flex().flex_col().gap(px(2.)).children(steps))
    }

    /// The card of an ask still waiting: what is asked, what a yes allows, and the keys.
    fn ask(&mut self, ask: &Row, cx: &mut Context<Self>) -> Div {
        let Row::Ask { seq, id, title, detail, cut, reason, .. } = ask else { return div() };
        let (seq, cut, reason) = (*seq, *cut, reason.as_deref());
        let (yes, always, no) = (id.to_string(), id.to_string(), id.to_string());
        let guardrail = id.starts_with("guardrail-");
        // A change to the person's data that a model on this PC may not make alone.
        let proposal = id.starts_with("proposal-");
        let mut card = div().w_full().p(px(16.)).rounded(px(14.)).bg(rgb(CARD)).border_1().border_color(edge()).flex().flex_col().gap(px(10.))
            .child(div().flex().items_center().gap(px(8.)).child(icon(if proposal { "edit" } else { "shield" }, 16, accent()))
                .child(div().flex_1().min_w_0().text_size(px(15.)).font_weight(FontWeight::SEMIBOLD).text_color(rgb(INK)).child(SharedString::from(title.to_string()))));
        if !detail.is_empty() {
            // What a yes allows, every line of it: a long one folded until asked for whole.
            let folded = relay_chat::folded(detail);
            let unfolded = self.unfolded.contains(&seq);
            let shown = folded.filter(|_| !unfolded).unwrap_or(detail);
            card = card.child(div().w_full().px(px(10.)).py(px(7.)).rounded(px(8.)).bg(rgb(CONTROL)).font_family(MONO).text_size(px(11.5)).text_color(rgb(INK2))
                .child(gpui_base::SelectableText::new(("detail", seq as u64), shown.to_string())));
            if folded.is_some() {
                let lines = detail.lines().count();
                let more = match (unfolded, lines) {
                    (true, _) => "Show less".to_string(),
                    (false, 0..=1) => "Show all of it".to_string(),
                    (false, lines) => format!("Show all {lines} lines"),
                };
                card = card.child(div().flex().child(key(("whole", seq as u64), more).mx(px(-9.)).on_click(cx.listener(move |pane, _, _, cx| {
                    if !pane.unfolded.remove(&seq) {
                        pane.unfolded.insert(seq);
                    }
                    // Its height changed: the list measures it again.
                    if let Some(at) = pane.rows.iter().position(|row| row.seq() == seq) {
                        pane.list.remeasure_items(at + 1..at + 2);
                    }
                    cx.notify();
                }))));
            }
            if cut {
                card = card.child(div().flex().items_center().gap(px(6.)).text_size(px(12.5)).text_color(rgb(HELD))
                    .child(icon("alert", 13, HELD))
                    .child("Only its start is shown: it is longer than Relay keeps, and a yes allows all of it."));
            }
        }
        if let Some(reason) = reason.filter(|r| !r.trim().is_empty()) {
            card = card.child(div().text_size(px(13.)).text_color(rgb(INK2)).child(SharedString::from(reason.to_string())));
        }
        card.child(div().pt(px(2.)).flex().items_center().gap(px(6.))
            .child(primary(("allow", seq as u64), if proposal { "Approve" } else { "Allow once" }).on_click(cx.listener(move |pane, _, _, cx| pane.answer(&yes, true, false, cx))))
            .children(guardrail.then(|| key(("always", seq as u64), "Allow for this chat").on_click(cx.listener(move |pane, _, _, cx| pane.answer(&always, true, true, cx)))))
            .child(key(("deny", seq as u64), if proposal { "Decline" } else { "Deny" }).on_click(cx.listener(move |pane, _, _, cx| pane.answer(&no, false, false, cx)))))
    }

    /// The line above the field: what is happening, how many commands run, for how long, and the way to stop it.
    fn status(&mut self, cx: &mut Context<Self>) -> Option<(String, Div)> {
        self.told = relay_chat::status(&self.screen);
        let Some(status) = self.told.clone() else { return self.rested() };
        let says = if status.asking { "asking" } else { "working" }.to_string();
        // In a narrow window the words give way; how long and how much stay.
        let mut facts: Vec<String> = took(&status.since, None).map(relay_chat::span).into_iter().collect();
        if status.calls > 0 {
            facts.push(format!("{} {}", status.calls, if status.calls == 1 { "call" } else { "calls" }));
        }
        let facts: String = facts.iter().map(|fact| format!("\u{b7}  {fact}")).collect::<Vec<_>>().join("  ");
        Some((says, div().w_full().h(px(30.)).flex().items_center().gap(px(8.)).text_size(px(13.)).text_color(rgb(INK2))
            .child(div().size(px(7.)).flex_none().rounded_full().bg(rgb(if status.asking { accent() } else { LIVE })))
            .child(div().min_w_0().truncate().child(SharedString::from(status.text.clone())))
            .child(div().flex_none().child(SharedString::from(facts)))
            .child(div().flex_1())
            .child(key("stop", "Stop").on_click(cx.listener(|pane, _, _, cx| pane.stop(cx))))))
    }

    /// The line above the field of a chat at rest: whether its agent waits (idle) or is gone
    /// (asleep), and how its last turn ended, in words with the time it ended at (a turn cut off
    /// says so in red), and what it took. It names a time of day, not a time since, so nothing
    /// ticks to keep it true.
    fn rested(&self) -> Option<(String, Div)> {
        let phase = relay_chat::Phase::of(&self.view.state, self.view.asks, false, self.view.cut);
        // The engine says a turn runs that the events do not show yet (a model or a checkout
        // being made ready): no line says the last one is where it stands.
        if matches!(phase, relay_chat::Phase::Working | relay_chat::Phase::Waiting) {
            return None;
        }
        let rest = relay_chat::rest(&self.screen)?;
        let when = relay_chat::millis(&rest.at).map_or_else(|| "an unknown time".to_string(), |ms| crate::meters::clock(ms / 1000));
        // Asleep (no agent runs) or cut off: the next message wakes it. Idle: its agent waits for it.
        let asleep = matches!(phase, relay_chat::Phase::Asleep | relay_chat::Phase::Cut);
        let mut words = rest.words(asleep, &when);
        if rest.took > 0 {
            words.push_str(&format!("  \u{b7}  took {}", relay_chat::span(rest.took)));
        }
        if rest.calls > 0 {
            words.push_str(&format!("  \u{b7}  {} {}", rest.calls, if rest.calls == 1 { "call" } else { "calls" }));
        }
        // A cut-off chat reads asleep at its head; the words say what cut it off.
        let head = if phase == relay_chat::Phase::Cut { relay_chat::Phase::Asleep.word() } else { phase.word() };
        // Idle: a ring, its agent is there. Asleep: a ring of the faintest ink. A turn that failed,
        // was stopped by a limit or was cut off says so in red.
        let red = phase == relay_chat::Phase::Cut || matches!(rest.how, relay_chat::How::Failed | relay_chat::How::Limit | relay_chat::How::Restart | relay_chat::How::Exited | relay_chat::How::Unloaded | relay_chat::How::Unrecorded);
        let mark = if red { HELD } else if phase == relay_chat::Phase::Idle { INK2 } else { 0x4A4A4A };
        Some((format!("{head} {}", rest.word), div().w_full().h(px(30.)).flex().items_center().gap(px(8.)).text_size(px(13.)).text_color(rgb(INK3))
            .child(div().size(px(7.)).flex_none().rounded_full().border_1().border_color(rgb(mark)))
            .child(div().flex_none().text_color(rgb(INK2)).child(head))
            .child(div().min_w_0().truncate().child(SharedString::from(words)))))
    }

    /// A ring beside the skills' key: how full the chat's context was when its last turn ended,
    /// opening what that comes to. None before a turn said so.
    fn context(&mut self, cx: &mut Context<Self>) -> Option<AnyElement> {
        let context = relay_chat::context(&self.screen)?;
        let share = context.share();
        let open = self.measuring;
        let key = crate::theme::drops(div().id("context").size(px(24.)).flex().flex_none().items_center().justify_center().rounded(px(6.)).cursor_pointer()
            .border_2().border_color(clear()).tab_index(0).focus_visible(ring).hover(|s| s.bg(rgb(HOVER)))
            .tooltip(move |window, cx| gpui_component::tooltip::Tooltip::new(format!("Context {:.0}% used", share * 100.)).build(window, cx))
            .child(crate::meters::ring(share, 14., crate::meters::share_color(share))),
            open, cx.listener(|pane, open: &bool, _, cx| {
                pane.measuring = !*open;
                cx.notify();
            }));
        let card = open.then(|| {
            let line = |label: &'static str, figure: String| div().w_full().flex().items_center().text_size(px(12.5))
                .child(div().flex_1().text_color(rgb(INK2)).child(label))
                .child(div().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK2)).child(SharedString::from(figure)));
            let card = div().occlude().w(px(280.)).p(px(12.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col().gap(px(8.))
                .on_mouse_down_out(cx.listener(|pane, _, _, cx| {
                    pane.measuring = false;
                    cx.notify();
                }))
                .child(div().text_size(px(12.)).text_color(rgb(INK3)).child("Context"))
                .child(div().w_full().flex().items_baseline().text_size(px(13.))
                    .child(div().flex_1().child(SharedString::from(format!("{:.0}% used", share * 100.))))
                    .child(div().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK2)).child(SharedString::from(format!("{} / {}", relay_chat::tokens(context.used), relay_chat::tokens(context.window))))))
                .child(crate::meters::meter(share, crate::meters::share_color(share)))
                .child(line("Free", relay_chat::tokens(context.window.saturating_sub(context.used))))
                .child(div().text_size(px(12.)).text_color(rgb(INK3)).child("As the last turn ended. Claude compacts older messages into a summary as it nears full."))
                .children(context.compacted.as_deref().and_then(relay_chat::millis).map(|ms| div().text_size(px(12.)).text_color(rgb(INK3))
                    .child(SharedString::from(match context.since {
                        true => format!("Compacted {} since then: it holds less now.", crate::meters::clock(ms / 1000)),
                        false => format!("Compacted {}.", crate::meters::clock(ms / 1000)),
                    }))));
            div().absolute().top(px(-6.)).left_0().child(crate::theme::rises_right("context-card", card))
        });
        Some(div().relative().flex_none().child(key).children(card).into_any_element())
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
        let runs_on = self.choosers(cx);
        let context = self.context(cx);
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
                    if let Some(refused) = crate::attach::name(others, &pane.input, window, cx) {
                        pane.error = Some(refused);
                        cx.notify();
                    }
                })))
            .child(self.held.clone())
            .children(self.answer_line(cx))
            .child(div().w_full().text_size(px(15.)).child(Textarea::new(&self.input).appearance(false).context_menu(crate::fields::menu(&self.input))))
            .child(div().w_full().pl(px(2.)).pr(px(4.)).flex().items_center().gap(px(2.))
                .children(pictures.then(|| div().id("attach").size(px(28.)).flex().flex_none().items_center().justify_center().rounded(px(8.)).cursor_pointer()
                    .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).hover(|s| s.bg(rgb(HOVER))).child(icon("paperclip", 15, INK2))
                    .tooltip(|window, cx| gpui_component::tooltip::Tooltip::new("Attach files").build(window, cx))
                    .on_click(cx.listener(|pane, _, window, cx| pane.attach(window, cx)))))
                .children(self.kits.clone())
                .children(context)
                .child(div().flex_1())
                .child(runs_on)
                .child(div().id("send").ml(px(6.)).size(px(28.)).flex().flex_none().items_center().justify_center().rounded(px(8.)).bg(rgb(INK)).cursor_pointer().tab_index(0).focus_visible(ring)
                    .hover(|s| s.bg(rgb(0xFFFFFF))).child(icon("arrow-up", 16, GROUND))
                    .on_click(cx.listener(|pane, _, window, cx| pane.send(window, cx)))))
    }

    /// The model the chat runs on, as the key under the field says it: "Fable 5.2".
    fn named(&self) -> String {
        if let Some(name) = &self.local {
            return format!("{name} \u{b7} on this PC");
        }
        // The model its agent last started on names it best, unless the person chose another
        // since; before it starts, Claude Code's own name for what was asked ("Fable 5.2").
        let started = self.screen.agent.as_ref().filter(|agent| !matches!(&self.switched_from, Some(Some(before)) if before == *agent)).map(|(model, _)| model_name(model));
        match (self.view.model.as_deref().map(model_name), started) {
            (Some(asked), Some(started)) if started.split(' ').next() == asked.split(' ').next() => started,
            (Some(asked), _) => asked,
            (None, started) => started.or_else(default_model).unwrap_or_else(|| "Default model".into()),
        }
    }

    /// The two keys under the field that say what the chat runs on, its model and its effort,
    /// each with a short list of its own over it. A chat that started takes a change from its
    /// next message. A model of this PC has one way to run, and no key.
    fn choosers(&mut self, cx: &mut Context<Self>) -> Div {
        let named = SharedString::from(self.named());
        if self.local.is_some() {
            return div().flex_none().px(px(6.)).text_size(px(13.)).text_color(rgb(INK3)).child(named);
        }
        let (model, effort) = (self.view.model.clone(), self.view.effort.clone());
        let models = models_offered();
        let on = offer_on(&models, model.as_deref(), model_name);
        let models = models.into_iter().enumerate().map(|(at, offer)| {
            let effort = effort.clone();
            offer_row(("model", at), &offer, on == Some(at)).on_click(cx.listener(move |pane, _, _, cx| pane.choose(offer.sent.clone(), effort.clone(), cx)))
        }).collect();
        let efforts = efforts_offered(model.as_deref());
        let on = offer_on(&efforts, effort.as_deref(), effort_name);
        let efforts = efforts.into_iter().enumerate().map(|(at, offer)| {
            let model = model.clone();
            offer_row(("effort", at), &offer, on == Some(at)).on_click(cx.listener(move |pane, _, _, cx| pane.choose(model.clone(), offer.sent.clone(), cx)))
        }).collect();
        div().flex().flex_none().items_center().gap(px(2.))
            .child(self.chooser(Pick::Model, "runs-model", named, models, cx))
            .child(self.chooser(Pick::Effort, "runs-effort", effort_label(effort.as_deref()).into(), efforts, cx))
    }

    fn chooser(&self, which: Pick, id: &'static str, label: SharedString, rows: Vec<Stateful<Div>>, cx: &mut Context<Self>) -> Div {
        let open = self.picking == Some(which);
        let key = crate::theme::drops(offer_key(id, label, open), open, cx.listener(move |pane, open: &bool, _, cx| {
            pane.picking = (!*open).then_some(which);
            cx.notify();
        }));
        let list = open.then(|| {
            let started = self.view.state != "new";
            let card = div().occlude().w(px(250.)).p(px(4.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col().gap(px(1.))
                .on_mouse_down_out(cx.listener(|pane, _, _, cx| {
                    pane.picking = None;
                    cx.notify();
                }))
                .children(rows)
                .children(started.then(|| div().px(px(10.)).pt(px(6.)).pb(px(6.)).text_size(px(12.)).text_color(rgb(INK3)).child("From your next message")));
            div().absolute().top(px(-6.)).right_0().child(crate::theme::rises(id, card))
        });
        div().relative().flex_none().child(key).children(list)
    }

    /// Files picked with the desktop's own dialog: pictures are held over the field, others are
    /// named in its words, as when they are dropped.
    fn attach(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let asked = cx.prompt_for_paths(gpui::PathPromptOptions { files: true, directories: false, multiple: true, prompt: Some("Attach".into()) });
        cx.spawn_in(window, async move |this, cx| {
            if let Ok(Ok(Some(paths))) = asked.await {
                this.update_in(cx, |pane, window, cx| {
                    let others = pane.held.update(cx, |held, cx| held.files(paths, cx));
                    pane.error = crate::attach::name(others, &pane.input, window, cx);
                    cx.notify();
                }).ok();
            }
        }).detach();
    }

    /// A skill or plugin changed: the open list of them reads again.
    pub fn kits_told(&mut self, cx: &mut Context<Self>) {
        if let Some(kits) = &self.kits {
            kits.update(cx, |kits, cx| kits.told(cx));
        }
    }

    /// Another model or effort for the chat (`chat.model`): its agent leaves once its turn is
    /// over, and the next message resumes the conversation on them.
    fn choose(&mut self, model: Option<String>, effort: Option<String>, cx: &mut Context<Self>) {
        self.picking = None;
        if (&model, &effort) == (&self.view.model, &self.view.effort) {
            return cx.notify();
        }
        let before = (self.switched_from.replace(self.screen.agent.clone()), self.view.model.clone(), self.view.effort.clone());
        (self.view.model, self.view.effort) = (model.clone(), effort.clone());
        cx.notify();
        let (link, session) = (self.link.clone(), self.view.session.clone());
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call("chat.model", json!({"session": session, "model": model, "effort": effort})) }).await;
            this.update(cx, |pane, cx| {
                match got {
                    Ok(mut got) => {
                        if let Ok(view) = serde_json::from_value::<ChatView>(got["chat"].take()) {
                            pane.view = view;
                        }
                        pane.error = None;
                    }
                    // Refused: it runs on what it did.
                    Err(refused) => {
                        (pane.switched_from, pane.view.model, pane.view.effort) = before;
                        pane.error = Some(refused.words());
                    }
                }
                cx.notify();
            }).ok();
        }).detach();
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

/// A step's line: its icon, what it did, its figures and time.
fn step_line(step: &Step) -> Div {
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
        What::Checkout => "git-branch",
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
    line
}

/// What a step says under its line, in code's type on a ground of its own (red when it failed):
/// words that can be selected and copied.
fn under(id: impl Into<gpui::ElementId>, text: String, failed: bool) -> Div {
    div().w_full().pl(px(23.)).pt(px(2.)).pb(px(6.)).child(
        div().w_full().px(px(10.)).py(px(8.)).rounded(px(8.)).bg(if failed { gpui::rgba(DELETED_GROUND) } else { rgb(CONTROL) }).font_family(MONO).text_size(px(11.5)).text_color(rgb(INK2))
            .child(gpui_base::SelectableText::new(id, text)))
}

impl Pane {
    /// One step of a stretch of work, in the row `row`. A failed one says why under it; a
    /// command opens, from its line, to its whole line and the last of what it printed.
    fn step(&mut self, row: i64, step: &Step, cx: &mut Context<Self>) -> Div {
        let line = step_line(step);
        let column = div().w_full().flex().flex_col();
        let seq = step.seq;
        if step.state == CallState::Failed && step.command.is_none() {
            return column.child(line).children(step.output.clone().map(|output| under(("said", seq as u64), output, true)));
        }
        let Some(command) = step.command.clone().filter(|_| step.state != CallState::Writing) else { return column.child(line) };
        // A failed command is open until it is shut: it says why.
        let open = self.read.contains(&seq) != (step.state == CallState::Failed);
        let line = div().id(("step", seq as u64)).w_full().rounded(px(6.)).mx(px(-6.)).px(px(6.)).cursor_pointer().border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
            .hover(|s| s.bg(rgb(HOVER)))
            .child(line.child(icon(if open { "chevron-down" } else { "chevron-right" }, 12, INK3)))
            .on_click(cx.listener(move |pane, _, _, cx| {
                if !pane.read.remove(&seq) {
                    pane.read.insert(seq);
                }
                if let Some(at) = pane.rows.iter().position(|shown| shown.seq() == row) {
                    pane.list.remeasure_items(at + 1..at + 2);
                }
                cx.notify();
            }));
        if !open {
            return column.child(line);
        }
        let printed = match &step.output {
            Some(output) => format!("$ {command}\n{output}"),
            None if matches!(step.state, CallState::Running | CallState::Asking) => format!("$ {command}"),
            None => format!("$ {command}\nIt printed nothing."),
        };
        column.child(line).child(under(("said", seq as u64), printed, step.state == CallState::Failed))
    }
}

impl Render for Pane {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        self.scale = window.scale_factor();
        let list = self.said.clone().cached(StyleRefinement::default().size_full());
        let mut foot = div().w_full().max_w(px(COLUMN)).flex().flex_col().gap(px(4.));
        if let Some(error) = &self.error {
            foot = foot.child(div().w_full().pb(px(4.)).text_size(px(13.)).text_color(rgb(HELD)).child(SharedString::from(error.clone())));
        }
        let questions = self.questions.clone();
        if !questions.is_empty() {
            // Half the window at most, whatever they hold: past that they scroll, and the field stays.
            let target = self.answer_target(cx);
            let cards: Vec<Div> = questions.iter().map(|asked| self.question(asked, target == Some(asked.id), cx)).collect();
            foot = foot.child(div().id("questions").w_full().max_h(window.viewport_size().height * 0.5).overflow_y_scroll().flex().flex_col().gap(px(6.)).children(cards));
        }
        if let Some((says, status)) = self.status(cx) {
            match &self.line {
                Some((said, _)) if *said == says => {}
                // Changed in view: from now. Drawn the first time: never fresh.
                Some(_) => self.line = Some((says.clone(), Some(std::time::Instant::now()))),
                None => self.line = Some((says.clone(), None)),
            }
            let at = self.line.as_ref().and_then(|(_, at)| *at);
            foot = foot.child(if crate::theme::fresh(at.as_ref()) { crate::theme::turns(crate::theme::named("line", &says), status).into_any_element() } else { status.into_any_element() });
        }
        foot = foot.child(if self.view.state == "terminal" { self.in_terminal(cx) } else { self.composer(window, cx) });
        div().size_full().flex().flex_col().text_size(body()).line_height(relative(1.55))
            .child(div().flex_1().min_h_0().relative().child(list).child(self.edge.clone()))
            .child(div().w_full().flex().justify_center().px(px(24.)).pb(px(16.)).pt(px(4.)).child(foot))
            .on_mouse_down(MouseButton::Left, |_, _, _| {})
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// The only test that sets Claude Code's list, which is the window's for all its views.
    #[test]
    fn a_model_is_named_and_offered_as_claude_code_lists_it() {
        // Before the engine has read them: the families, as before.
        assert_eq!((model_name("fable"), model_name("claude-fable-5-2")), ("Fable".to_string(), "Fable 5.2".to_string()));
        assert_eq!(choices().iter().map(|(name, _)| name.as_str()).collect::<Vec<_>>(), ["Your default", "Fable", "Opus", "Sonnet", "Haiku"]);
        assert_eq!(default_model(), None);
        let listed = json!({"providers": [{"provider": "codex", "models": [{"value": "gpt", "name": "GPT"}]}, {"provider": "claude", "models": [
            {"value": "default", "name": "Default (recommended)", "model": "claude-opus-5-6", "efforts": ["low", "high"]},
            {"value": "opus", "name": "Opus 5.6", "model": "claude-opus-5-6", "efforts": ["low", "high"]},
            {"value": "fable", "name": "Fable 5.2", "model": "claude-fable-5-2", "efforts": ["low", "medium", "high", "xhigh", "max"]},
            {"value": "claude-fable-5-1", "name": "Fable 5.1", "model": "claude-fable-5-1", "more": true},
            {"value": "mythos", "name": "Mythos 1", "model": "claude-mythos-1"}]}]});
        assert!(know_offered(offered_in(&listed)));
        assert!(!know_offered(offered_in(&listed)));
        // An alias says its version before the agent starts; a full id, or one under "more", too.
        assert_eq!([model_name("fable"), model_name("claude-opus-5-6"), model_name("claude-fable-5-1"), model_name("opus[1m]")], ["Fable 5.2", "Opus 5.6", "Fable 5.1", "Opus 5.6"]);
        // The person's default with no setting of theirs is the one Claude Code recommends.
        assert_eq!(default_model().as_deref(), Some("Opus 5.6"));
        // Its main choices, a model it added among them; a stored one it no longer has is the default.
        assert_eq!(choices(), [("Your default", None), ("Opus 5.6", Some("opus")), ("Fable 5.2", Some("fable")), ("Mythos 1", Some("mythos"))]
            .map(|(name, sent)| (name.to_string(), sent.map(str::to_string))));
        assert_eq!((chosen(Some("mythos")).as_deref(), chosen(Some("haiku")), chosen(None)), (Some("mythos"), None, None));
        // The efforts a model takes; all of them for one that says none.
        let names = |model: Option<&str>| efforts_for(model).into_iter().map(|(name, _)| name).collect::<Vec<_>>();
        assert_eq!(names(Some("opus")), ["Your default", "Low", "High"]);
        assert_eq!(names(None), ["Your default", "Low", "High"]);
        assert_eq!(names(Some("mythos")).len(), crate::shell::EFFORTS.len());
        // As the two lists show them: the default is marked where it stands and sends nothing.
        let models = models_offered();
        assert_eq!(models.iter().map(|offer| (offer.name.as_str(), offer.note, offer.sent.as_deref())).collect::<Vec<_>>(),
            [("Opus 5.6", Some("your default"), None), ("Fable 5.2", None, Some("fable")), ("Mythos 1", None, Some("mythos"))]);
        // Asked for by name or not at all, the default's line is the one that is on.
        assert_eq!([offer_on(&models, None, model_name), offer_on(&models, Some("opus"), model_name), offer_on(&models, Some("mythos"), model_name)], [Some(0), Some(0), Some(2)]);
    }

    #[test]
    fn a_default_that_is_not_listed_or_not_known_has_a_line_of_its_own() {
        let listed = || vec![("Low".to_string(), Some("low".to_string()), Some("fastest")), ("High".to_string(), Some("high".to_string()), None)];
        let lines = |mine: Option<&str>| offers(listed(), mine.map(str::to_string)).into_iter().map(|offer| (offer.name, offer.note, offer.sent)).collect::<Vec<_>>();
        assert_eq!(lines(None)[0], ("Your default".to_string(), None, None));
        assert_eq!(lines(Some("Max"))[0], ("Max".to_string(), Some("your default"), None));
        assert_eq!((lines(None).len(), lines(Some("Low"))[0].clone()), (3, ("Low".to_string(), Some("your default"), None)));
    }
}

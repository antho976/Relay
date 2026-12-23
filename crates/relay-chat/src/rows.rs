//! The rows a window draws of a [`Screen`], and the words on them.
//!
//! A chat that lists every call as its own line tells nobody anything. Here a stretch of work,
//! the calls and thinking between two things the agent says, is one row: its steps bundled (six
//! reads are "Read 6 files"), each with what it acts on, how it went and how long it took, and
//! the stretch itself named by what was done in it. The wording lives here so every window says
//! the same thing.

use crate::{CallState, HelperView, Item, ItemKind, Screen, Who};
use serde_json::Value;
use std::sync::Arc;

/// What a step is, for its icon and for counting.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum What {
    Read,
    Search,
    Edit,
    Write,
    Run,
    Helper,
    Think,
    Web,
    Plan,
    Tool,
    /// A model on this PC being loaded.
    Load,
    /// The chat's own checkout being made, before its agent starts.
    Checkout,
    /// The person's own data looked up (Relay's money and gym tools).
    Data,
    /// The person's data changed.
    Change,
    /// A change to it proposed, for the person to approve (the card that follows).
    Propose,
    /// A design drawn or changed (`design.draw`).
    Draw,
    /// Something beside the work, through one of Relay's own tools: the person asked, something
    /// shown them, a wait. Named where it stands, never counted.
    Aside,
}

/// One line of a stretch of work: a call, or several alike that are done.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Step {
    /// Its first item's number: the step's key.
    pub seq: i64,
    pub what: What,
    /// A helper's kind, said before what it was asked: "general-purpose". Empty for any other step.
    pub who: String,
    /// "Edited crates/relay-core/src/check.rs", "Running cargo test".
    pub label: String,
    /// A figure for the right-hand side: "+148", "+3 −1", "3 calls". Empty when none.
    pub figure: String,
    pub state: CallState,
    /// When it started, and when it answered.
    pub since: String,
    pub until: Option<String>,
    /// What it said: the last lines a command printed, or a failed call's last lines.
    pub output: Option<String>,
    /// The command it ran, whole, as the agent wrote it.
    pub command: Option<String>,
    /// How many calls it stands for.
    pub count: usize,
    /// The pictures its calls answered with, as kept files.
    pub pictures: Vec<String>,
}

/// A stretch of work.
#[derive(Debug, Clone, PartialEq)]
pub struct Work {
    /// Its first item's number: the row's key.
    pub seq: i64,
    /// Shared with the rows drawn before: a stretch that grows by one step copies one.
    pub steps: Vec<Arc<Step>>,
    /// The turn is at this stretch now.
    pub live: bool,
    pub since: String,
    pub until: Option<String>,
}

#[derive(Debug, Clone, PartialEq)]
pub enum Row {
    User { seq: i64, text: Arc<str>, from: Who, about: Option<String>, pictures: Vec<String> },
    Text { seq: i64, text: Arc<str>, partial: bool },
    Work(Work),
    /// Something waits for the person's yes, or got it: `answer` is `(allowed, reason)`. `detail`
    /// is what it acts on: a file, or a command whole, every line of it ([`folded`] when long).
    /// `cut`: what the agent gave was longer than Relay keeps, so `detail` is only its start,
    /// and a yes is to all of it.
    Ask { seq: i64, id: String, source: String, title: String, detail: String, cut: bool, reason: Option<String>, answer: Option<(bool, Option<String>)> },
    /// One quiet line: a limit, a stop, the agent gone. `failed` when it says something went wrong.
    Notice { seq: i64, text: String, failed: bool },
    /// What an answer of a model on this PC took, under it.
    Took { seq: i64, text: String },
}

impl Row {
    pub fn seq(&self) -> i64 {
        match self {
            Row::User { seq, .. } | Row::Text { seq, .. } | Row::Ask { seq, .. } | Row::Notice { seq, .. } | Row::Took { seq, .. } => *seq,
            Row::Work(work) => work.seq,
        }
    }
}

/// The most pictures a stretch shows under its head: the newest, the rest a press away in Files.
pub const SHOWN_PICTURES: usize = 4;

impl Work {
    /// The pictures its calls answered with, newest last, at most [`SHOWN_PICTURES`]: what the
    /// agent looked at, so the person sees it too, folded or not.
    pub fn pictures(&self) -> Vec<String> {
        let all: Vec<&String> = self.steps.iter().flat_map(|step| step.pictures.iter()).collect();
        all[all.len().saturating_sub(SHOWN_PICTURES)..].iter().map(|path| (*path).clone()).collect()
    }

    /// What was done in it, counted: "Read 6 files, searched 3 times". One thing done alone is
    /// said as itself: "Read rows.rs", not "Read 1 file".
    pub fn label(&self) -> String {
        let count = |what: What| self.steps.iter().filter(|s| s.what == what).map(|s| s.count).sum::<usize>();
        let plural = |n: usize, one: &str, many: &str| if n == 1 { format!("1 {one}") } else { format!("{n} {many}") };
        let files = |what: What| self.steps.iter().filter(|s| s.what == what).count();
        let parts: Vec<String> = [
            (count(What::Read), "read", "file", "files"),
            (count(What::Search), "searched", "time", "times"),
            (files(What::Edit) + files(What::Write), "edited", "file", "files"),
            (count(What::Run), "ran", "command", "commands"),
            (count(What::Helper), "started", "helper", "helpers"),
            (count(What::Web), "looked up", "page", "pages"),
            (count(What::Data), "looked up", "thing", "things"),
            (count(What::Change), "made", "change", "changes"),
            (count(What::Draw), "drew", "time", "times"),
            (count(What::Tool), "used", "tool", "tools"),
        ].into_iter().filter(|(n, ..)| *n > 0).map(|(n, verb, one, many)| format!("{verb} {}", plural(n, one, many))).collect();
        // Nothing but a model loading or thinking: its own words say it ("Thought for 4 s").
        // Or a plan written, something shown: the last of them says it.
        let alone = self.steps.iter().rfind(|s| matches!(s.what, What::Load | What::Checkout | What::Propose)).or(self.steps.iter().rfind(|s| s.what == What::Think)).or(self.steps.last());
        let counted = |s: &&Arc<Step>| matches!(s.what, What::Read | What::Search | What::Edit | What::Write | What::Run | What::Helper | What::Web | What::Data | What::Change | What::Draw | What::Tool);
        let mut done = self.steps.iter().filter(counted);
        let mut label = match (alone, done.next(), done.next()) {
            (Some(alone), None, _) => alone.label.clone(),
            (_, Some(only), None) if only.count == 1 => only.label.clone(),
            _ => parts.join(", "),
        };
        if let Some(first) = label.get_mut(0..1) {
            first.make_ascii_uppercase();
        }
        label
    }

    /// It is thinking and nothing else: there is nothing in it to open.
    pub fn only_thought(&self) -> bool {
        self.steps.iter().all(|s| s.what == What::Think) || (self.steps.len() == 1 && matches!(self.steps[0].what, What::Load | What::Checkout) && self.steps[0].state != CallState::Failed)
    }

    /// One of its steps did not go well.
    pub fn failed(&self) -> bool {
        self.failures() > 0
    }

    /// How many of its steps did not go well.
    pub fn failures(&self) -> usize {
        self.steps.iter().filter(|s| s.state == CallState::Failed).count()
    }
}

/// The line above the composer while a turn runs.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Status {
    /// "Working", "Working · 1 command", "Working · 3 commands", "Waiting for you", or a model on
    /// this PC being loaded ("Loading Qwen3.5 4B on this PC").
    pub text: String,
    pub asking: bool,
    /// When the turn began.
    pub since: String,
    /// Calls made in it so far, helpers' own left out.
    pub calls: usize,
}

/// A path as the person reads it: without the checkout it is in.
fn short(path: &str, root: &str) -> String {
    let root = root.trim_end_matches('/');
    match path.strip_prefix(root).and_then(|rest| rest.strip_prefix('/')) {
        Some(rest) if !root.is_empty() && !rest.is_empty() => rest.to_string(),
        _ => path.to_string(),
    }
}

/// The tool of the Art plugin that puts a model in the panel's Viewport (docs/ART.md, "Showing it").
pub const SHOWS: &str = "mcp__art__art_show";

pub(crate) fn kind(name: &str) -> What {
    match name {
        "Read" | "NotebookRead" => What::Read,
        "Grep" | "Glob" | "ToolSearch" => What::Search,
        "Edit" | "MultiEdit" | "NotebookEdit" => What::Edit,
        "Write" => What::Write,
        "Bash" | "BashOutput" | "KillShell" => What::Run,
        "Agent" | "Task" => What::Helper,
        "WebFetch" | "WebSearch" => What::Web,
        "TodoWrite" => What::Plan,
        "relay.load" => What::Load,
        "relay.checkout" => What::Checkout,
        "design.draw" | "mcp__relay__design_draw" => What::Draw,
        SHOWS => What::Aside,
        _ => match name.strip_prefix("mcp__relay__") {
            Some("money_tx_add" | "money_tx_update" | "money_tx_restore" | "money_invest_add") => What::Change,
            Some(tool) if tool == "data" || tool.starts_with("money_") || tool.starts_with("gym_") => What::Data,
            // What a chat reads of Relay itself: who works beside it, what would be refused, a design.
            Some("who" | "design_read" | "design_find" | "design_list" | "design_render" | "design_icon_list") => What::Data,
            Some("thread_propose") => What::Propose,
            Some("plan") => What::Plan,
            Some("ask" | "wait" | "show" | "guardrail") => What::Aside,
            _ => What::Tool,
        },
    }
}

/// What Relay told a chat's agent, as the person reads it: mail already says whose it is, and
/// anything else is Relay's own.
pub fn relayed(text: &str) -> String {
    if let Some(sent) = text.strip_prefix("The person sent you this: ") {
        return format!("You sent it: {sent}");
    }
    match text.split_once(" wrote: ") {
        Some((peer, _)) if !peer.is_empty() && !peer.contains(char::is_whitespace) => text.to_string(),
        _ => format!("Relay told it: {text}"),
    }
}

/// A tool's name as words: `mcp__relay__design_apply` is "Relay design.apply".
fn tool_name(name: &str) -> String {
    match name.strip_prefix("mcp__").and_then(|rest| rest.split_once("__")) {
        Some((server, tool)) => {
            let mut server = server.to_string();
            if let Some(first) = server.get_mut(0..1) {
                first.make_ascii_uppercase();
            }
            format!("{server} {}", tool.replacen('_', ".", 1))
        }
        None => name.to_string(),
    }
}

/// A tool's name in plain words for a card's title: `SandboxNetworkAccess` is "sandbox network
/// access", `mcp__relay__design_apply` is "Relay design apply". No separator of a name is left.
fn tool_words(name: &str) -> String {
    let (server, tool) = match name.strip_prefix("mcp__").and_then(|rest| rest.split_once("__")) {
        Some((server, tool)) => (Some(server), tool),
        None => (None, name),
    };
    let mut spoken = String::new();
    let mut after_lower = false;
    for c in tool.chars() {
        if matches!(c, '_' | '.' | '-') {
            spoken.push(' ');
            after_lower = false;
            continue;
        }
        if c.is_uppercase() && after_lower {
            spoken.push(' ');
        }
        after_lower = c.is_lowercase();
        spoken.push(c.to_ascii_lowercase());
    }
    match server {
        Some(server) => {
            let mut server = server.to_string();
            if let Some(first) = server.get_mut(0..1) {
                first.make_ascii_uppercase();
            }
            format!("{server} {}", spoken.trim())
        }
        None => spoken.trim().to_string(),
    }
}

/// The words for one call where it stands.
fn call_label(name: &str, summary: &str, state: CallState, helper: Option<&HelperView>, root: &str) -> String {
    let (going, done) = match kind(name) {
        What::Read => ("Reading", "Read"),
        What::Search => ("Searching for", "Searched for"),
        What::Edit => ("Editing", "Edited"),
        What::Write => ("Writing", "Wrote"),
        What::Run => ("Running", "Ran"),
        What::Web | What::Data => ("Looking up", "Looked up"),
        What::Draw if summary.is_empty() => ("Drawing", "Drew on the canvas"),
        What::Draw => ("Drawing", "Drew"),
        What::Plan => ("Planning", "Planned"),
        What::Aside => match name.rsplit("__").next() {
            Some("ask") => ("Asking you:", "Asked you:"),
            Some("show" | "art_show") => ("Showing you", "Showed you"),
            Some("guardrail") => ("Asking the guardrails", "Asked the guardrails"),
            _ => ("Waiting on", "Waited on"),
        },
        What::Load => {
            return match state {
                CallState::Done => format!("Loaded {summary} on this PC"),
                CallState::Failed => format!("{summary} did not load"),
                CallState::Cut => format!("Stopped: loading {summary}"),
                _ => format!("Loading {summary} on this PC"),
            };
        }
        What::Checkout => {
            return match state {
                CallState::Done => "Made its checkout".to_string(),
                CallState::Failed => "Its checkout was not made".to_string(),
                CallState::Cut => "Stopped: making its checkout".to_string(),
                _ => "Making its checkout".to_string(),
            };
        }
        What::Change => match name.rsplit("__").next() {
            Some("money_tx_add") => ("Adding", "Added"),
            Some("money_tx_restore") => ("Bringing back", "Brought back"),
            Some("money_invest_add") => ("Recording", "Recorded"),
            _ => ("Changing", "Changed"),
        },
        // What it proposes is on the card that follows; this is why.
        What::Propose => return if summary.is_empty() { "Proposed a change".to_string() } else { format!("Proposed a change: {summary}") },
        // What it was asked; what it is on now changes under it and is its own business.
        What::Helper => {
            let about = if summary.is_empty() { helper.map(|h| h.description.as_str()).unwrap_or_default() } else { summary };
            return if about.is_empty() { "Helper".to_string() } else { about.to_string() };
        }
        What::Think | What::Tool => {
            let name = tool_name(name);
            return if summary.is_empty() { name } else { format!("{name}  {summary}") };
        }
    };
    let on = match kind(name) {
        What::Read | What::Edit | What::Write => short(summary, root),
        _ => summary.to_string(),
    };
    let verb = match state {
        // Its input is still being written: only the tool is known.
        CallState::Writing if on.is_empty() => return format!("{going}…"),
        CallState::Writing | CallState::Running => going,
        CallState::Asking => return format!("Wants to {} {on}", match kind(name) {
            What::Read => "read",
            What::Search => "search for",
            What::Edit => "edit",
            What::Write => "write",
            What::Run => "run",
            What::Web => "look up",
            What::Draw => "draw",
            _ => "use",
        }),
        // A command that failed is named by itself: the colour says the rest.
        CallState::Failed if kind(name) == What::Run => return on,
        CallState::Done | CallState::Failed => done,
        CallState::Cut => return format!("Stopped: {} {on}", going.to_lowercase()),
    };
    format!("{verb} {on}").trim_end().to_string()
}

fn figure(plus: u32, minus: u32) -> String {
    match (plus, minus) {
        (0, 0) => String::new(),
        (plus, 0) => format!("+{plus}"),
        (plus, minus) => format!("+{plus} \u{2212}{minus}"),
    }
}

/// The most lines, and bytes, of what a command printed that a row keeps.
const PRINTED_LINES: usize = 40;
const PRINTED_BYTES: usize = 4096;
/// The longest command a row keeps, in characters.
const COMMAND: usize = 4000;

/// The command a call to the shell ran, cut to what a row keeps.
pub(crate) fn command(name: &str, input: &Value) -> Option<String> {
    let command = input["command"].as_str().map(str::trim).filter(|c| !c.is_empty() && kind(name) == What::Run)?;
    let (mut cut, longer) = crate::cut(command, COMMAND);
    if longer {
        cut.push('…');
    }
    Some(cut)
}

/// The last lines of what a command printed, at most [`PRINTED_LINES`] and [`PRINTED_BYTES`]:
/// whole lines, but for one longer than all of it, which keeps its end. Cut twice, the same.
pub(crate) fn printed(output: &str) -> Option<String> {
    let mut kept: Vec<&str> = Vec::new();
    let mut bytes = 0;
    for line in output.lines().map(str::trim_end).filter(|l| !l.trim().is_empty()).rev().take(PRINTED_LINES) {
        if bytes + line.len() + 1 > PRINTED_BYTES {
            if kept.is_empty() {
                let mut at = line.len() - PRINTED_BYTES;
                while !line.is_char_boundary(at) {
                    at += 1;
                }
                kept.push(&line[at..]);
            }
            break;
        }
        bytes += line.len() + 1;
        kept.push(line);
    }
    kept.reverse();
    (!kept.is_empty()).then(|| kept.join("\n"))
}

/// The last lines of what a failed call said.
pub(crate) fn tail(output: &str) -> Option<String> {
    let kept: Vec<&str> = output.lines().map(str::trim_end).filter(|l| !l.trim().is_empty()).collect();
    let from = kept.len().saturating_sub(6);
    (!kept.is_empty()).then(|| kept[from..].join("\n"))
}

/// The folder `path` is in, `None` for one that names none.
fn folder(path: &str) -> Option<String> {
    path.rsplit_once('/').map(|(folder, _)| folder.to_string())
}

/// The folder both `shared` and `path` are in: as much of `shared` as `path` begins with, by
/// whole names.
fn shared_folder(shared: &mut String, path: &str) {
    let other = path.rsplit_once('/').map(|(folder, _)| folder);
    let same = match other {
        Some(other) => shared.split('/').zip(other.split('/')).take_while(|(a, b)| a == b).map(|(a, _)| a.len() + 1).sum::<usize>(),
        None => 0,
    };
    shared.truncate(same.saturating_sub(1));
}

/// A step for the call item `item`, and what it acts on (its path or pattern) for bundling.
fn step(item: &Item, root: &str) -> Option<(Step, String)> {
    match &item.kind {
        ItemKind::Call { name, summary, input, state, output, helper, plus, minus, done_at, pictures, .. } => {
            let what = kind(name);
            let fig = match (what, helper) {
                (What::Helper, Some(helper)) if helper.tools > 0 => format!("{} {}", helper.tools, if helper.tools == 1 { "call" } else { "calls" }),
                _ => figure(*plus, *minus),
            };
            let on = match what {
                What::Read | What::Edit | What::Write => short(summary, root),
                _ => summary.clone(),
            };
            let who = match (what, helper) {
                (What::Helper, Some(helper)) if !helper.kind.is_empty() => helper.kind.clone(),
                (What::Helper, _) => "helper".to_string(),
                _ => String::new(),
            };
            Some((Step {
                seq: item.seq, what, who, label: call_label(name, summary, *state, helper.as_ref(), root), figure: fig, state: *state,
                since: item.at.clone(), until: done_at.clone(),
                output: match (what, state) {
                    (What::Run, CallState::Done | CallState::Failed) => output.as_deref().and_then(printed),
                    (_, CallState::Failed) => output.as_deref().and_then(tail),
                    _ => None,
                },
                command: command(name, input), count: 1, pictures: pictures.clone(),
            }, on))
        }
        ItemKind::Thought { partial, ms, .. } => {
            // A thought that took no time to speak of is not a step of anything.
            let (label, state) = match (partial, ms) {
                (true, _) => ("Thinking".to_string(), CallState::Running),
                (false, Some(ms)) if *ms >= 1000 => (format!("Thought for {}", span(*ms)), CallState::Done),
                _ => return None,
            };
            Some((Step { seq: item.seq, what: What::Think, who: String::new(), label, figure: String::new(), state, since: item.at.clone(), until: None, output: None, command: None, count: 1, pictures: Vec::new() }, String::new()))
        }
        _ => None,
    }
}

/// A step of the stretch under way, and what the next like it is bundled by.
#[derive(Debug, Clone)]
struct Open {
    step: Arc<Step>,
    /// What its first call acts on.
    on: String,
    /// The folder all its files are in, while they share one.
    folder: Option<String>,
    /// The last item in it.
    last: usize,
}

/// Add `next`, the item `at`, to `steps`, into the step before it when the two are alike and
/// done: reads with reads, searches with searches, edits of one file with each other.
fn bundle(steps: &mut Vec<Open>, next: Step, on: String, at: usize) {
    if let Some(open) = steps.last_mut() {
        let done = |s: &Step| s.state == CallState::Done;
        let alike = done(&open.step) && done(&next) && open.step.what == next.what && match next.what {
            What::Read | What::Search => true,
            What::Edit | What::Write => open.on == on,
            _ => false,
        };
        if alike {
            let last = Arc::make_mut(&mut open.step);
            last.count += 1;
            last.until = next.until.or(last.until.take());
            last.pictures.extend(next.pictures);
            open.last = at;
            match next.what {
                What::Read => {
                    if let Some(shared) = &mut open.folder {
                        shared_folder(shared, &on);
                    }
                    last.label = match open.folder.as_deref().filter(|folder| !matches!(*folder, "" | "/")) {
                        Some(folder) => format!("Read {} files in {folder}", last.count),
                        None => format!("Read {} files", last.count),
                    };
                }
                What::Search => last.label = format!("Searched {} times", last.count),
                _ => {
                    // The same file again: its figures add up.
                    let sum = |figure: &str| {
                        let part = |sign: char| figure.split(' ').find_map(|p| p.strip_prefix(sign)).and_then(|n| n.parse::<u32>().ok()).unwrap_or(0);
                        (part('+'), part('\u{2212}'))
                    };
                    let (a, b) = (sum(&last.figure), sum(&next.figure));
                    last.figure = figure(a.0 + b.0, a.1 + b.1);
                }
            }
            return;
        }
    }
    let folder = if next.what == What::Read { folder(&on) } else { None };
    steps.push(Open { step: Arc::new(next), on, folder, last: at });
}

/// The rows of `screen`, top to bottom. `root` is the chat's checkout, left off the paths shown.
pub fn rows(screen: &Screen, root: &str) -> Vec<Row> {
    let mut rows = Rows::default();
    rows.read(screen, root);
    rows.show(screen.working);
    rows.shown
}

/// Which rows of a list changed: `removed` of them from `at` gave way to `added`.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Splice {
    pub at: usize,
    pub removed: usize,
    pub added: usize,
}

/// The rows of a screen, kept in step with it ([`Rows::follow`]): what a window holds of the
/// chat it shows. A word added to a chat of any length costs what it costs a short one, because
/// only the rows from the first changed item on are made again.
#[derive(Debug, Default)]
pub struct Rows {
    shown: Vec<Row>,
    /// How many of `shown` are closed: the rest are the stretch under way and what it holds back.
    closed: usize,
    /// The stretch under way, not closed by anything said after it.
    steps: Vec<Open>,
    /// A proposal is asked while the call that makes it still runs: its card waits for the
    /// stretch of work to end, so the stretch reads whole and the card stands under it.
    held: Vec<(usize, Row)>,
    /// The person stopped the turn under way.
    stopped: Stop,
    /// The first item not read yet.
    next: usize,
    /// Where no stretch was open: places to read again from.
    marks: Vec<Mark>,
    /// The stretch shown as live, and when it ended as it reads without that.
    live: Option<(usize, Option<String>)>,
    working: bool,
    root: String,
}

#[derive(Debug, Clone, Copy)]
struct Mark {
    next: usize,
    closed: usize,
    stopped: Stop,
}

/// The person stopped a turn (the engine's `stopped` note), which says so itself.
#[derive(Debug, Clone, Copy, Default)]
struct Stop {
    /// Its end says nothing: the note said it.
    ending: bool,
    /// Until the next message, Claude Code's own word for the stop (`interrupt`) says nothing
    /// either, whether it comes before the turn's end or after.
    turn: bool,
    /// A turn is under way: something was said or done since the last turn's end.
    busy: bool,
}

impl std::ops::Deref for Rows {
    type Target = [Row];
    fn deref(&self) -> &[Row] {
        &self.shown
    }
}

impl Rows {
    /// Brings the rows up to date with `screen`, which is asked what moved since the last time:
    /// one `Rows` follows one screen. What changed, or `None` when every row reads as it did.
    pub fn follow(&mut self, screen: &mut Screen, root: &str) -> Option<Splice> {
        let mut changes = screen.changes();
        if self.root != root {
            self.root = root.to_string();
            changes.from = Some(0);
        }
        // Words added to a reply being written: its row takes them, and nothing else moved.
        if changes.from.is_none() && self.working == screen.working {
            let mut span: Option<(usize, usize)> = None;
            for grown in changes.grown {
                let Some(Item { seq, kind: ItemKind::Text { text, .. }, .. }) = screen.items.get(grown) else { continue };
                let Some(at) = self.shown.iter().rposition(|row| row.seq() == *seq) else { continue };
                if let Row::Text { text: shown, .. } = &mut self.shown[at] {
                    *shown = text.clone();
                    span = Some(span.map_or((at, at), |(a, b)| (a.min(at), b.max(at))));
                }
            }
            return span.map(|(a, b)| Splice { at: a, removed: b - a + 1, added: b - a + 1 });
        }
        let from = changes.grown.into_iter().chain(changes.from).min().unwrap_or(self.next).min(screen.items.len());
        self.back_to(from);
        // What stood after the rows that stay, as it was shown.
        let old = self.shown.split_off(self.closed);
        let before = self.live.take().filter(|(at, _)| *at < self.closed);
        if let Some((at, until)) = &before {
            self.still(*at, until.clone());
        }
        let kept = self.closed;
        self.read(screen, root);
        self.show(screen.working);
        let new = &self.shown[kept..];
        let head = old.iter().zip(new).take_while(|(a, b)| a == b).count();
        let tail = old[head..].iter().rev().zip(new[head..].iter().rev()).take_while(|(a, b)| a == b).count();
        let mut splice = Splice { at: kept + head, removed: old.len() - head - tail, added: new.len() - head - tail };
        // A stretch above them that is live now, or was: only its own row differs.
        let (was, is) = (before.map(|(at, _)| at), self.live.as_ref().map(|(at, _)| *at).filter(|at| *at < kept));
        if was != is {
            let first = was.into_iter().chain(is).min().unwrap_or(splice.at);
            splice = Splice { at: first, removed: splice.at - first + splice.removed, added: splice.at - first + splice.added };
        }
        (splice.removed > 0 || splice.added > 0).then_some(splice)
    }

    /// Forgets what was read from the item `from` on.
    fn back_to(&mut self, from: usize) {
        if from >= self.next {
            return;
        }
        let open = self.marks.last().map_or(0, |mark| mark.next);
        if from >= open {
            // Within the stretch under way: the steps before it stand.
            while self.steps.last().is_some_and(|open| open.last >= from) {
                self.steps.pop();
            }
            self.next = self.steps.last().map_or(open, |step| step.last + 1);
            self.held.retain(|(at, _)| *at < self.next);
            return;
        }
        self.steps.clear();
        self.held.clear();
        self.marks.truncate(self.marks.partition_point(|mark| mark.next <= from));
        let mark = self.marks.last().copied().unwrap_or(Mark { next: 0, closed: 0, stopped: Stop::default() });
        (self.next, self.closed, self.stopped) = (mark.next, mark.closed, mark.stopped);
    }

    /// The stretch at `at` is not the one under way.
    fn still(&mut self, at: usize, ended: Option<String>) {
        if let Some(Row::Work(work)) = self.shown.get_mut(at) {
            (work.live, work.until) = (false, ended);
        }
    }

    /// The stretch under way as a row, and the cards it held back, after the closed ones.
    fn stretch(&mut self, until: Option<&str>) {
        if let Some(first) = self.steps.first() {
            let (seq, since) = (first.step.seq, first.step.since.clone());
            let last = || self.steps.iter().filter_map(|open| open.step.until.as_ref()).max().cloned();
            let until = until.map(str::to_string).or_else(last);
            let steps = self.steps.iter().map(|open| open.step.clone()).collect();
            self.shown.push(Row::Work(Work { seq, since, until, steps, live: false }));
        }
        self.shown.extend(self.held.iter().map(|(_, row)| row.clone()));
    }

    /// Shows what is open after what is closed, and which stretch the turn is at.
    fn show(&mut self, working: bool) {
        self.stretch(None);
        self.working = working;
        self.live = None;
        // The turn is at its last stretch when nothing was said after it but what waits on the person.
        if working {
            let after = self.shown.iter().rposition(|row| !matches!(row, Row::Ask { answer: None, .. }));
            if let Some((at, Row::Work(work))) = after.map(|at| (at, &mut self.shown[at])) {
                work.live = true;
                self.live = Some((at, work.until.take()));
            }
        }
    }

    /// Reads the items not read yet into closed rows and the stretch under way. `shown` holds
    /// the closed rows alone.
    fn read(&mut self, screen: &Screen, root: &str) {
        for (at, item) in screen.items.iter().enumerate().skip(self.next) {
            // A helper's own lines are its call's business: its call says what it is on.
            if item.parent.is_some() {
                continue;
            }
            // Whether a turn was under way when this came; a limit or a note leaves that as it was.
            let busy = self.stopped.busy;
            self.stopped.busy = match item.kind {
                ItemKind::Done { .. } | ItemKind::Ended { .. } => false,
                ItemKind::Limit { .. } | ItemKind::Note { .. } => busy,
                _ => true,
            };
            if let Some((next, on)) = step(item, root) {
                bundle(&mut self.steps, next, on, at);
                continue;
            }
            if matches!(item.kind, ItemKind::Thought { .. }) {
                continue;
            }
            let seq = item.seq;
            if let ItemKind::Ask { id, source, title, reason, answer, .. } = &item.kind {
                if source == "proposal" && !self.steps.is_empty() {
                    self.held.push((at, Row::Ask { seq, id: id.clone(), source: source.clone(), title: title.clone(), detail: String::new(), cut: false, reason: reason.clone(), answer: answer.clone() }));
                    continue;
                }
            }
            self.stretch(Some(&item.at));
            self.steps.clear();
            self.held.clear();
            if let Some(row) = said(item, root, &mut self.stopped, busy) {
                self.shown.push(row);
            }
            self.closed = self.shown.len();
            self.marks.push(Mark { next: at + 1, closed: self.closed, stopped: self.stopped });
        }
        self.next = screen.items.len();
    }
}

/// Claude Code's reason for asking, as a card says it. Its own names for what it asks about are
/// never shown: a command that runs outside the sandbox says so in words, and an identifier
/// (`dangerouslyDisableSandbox`, `run_in_background`) that has no words of its own says nothing.
fn said_reason(reason: &str) -> Option<String> {
    let reason = reason.trim();
    if reason.contains("dangerouslyDisableSandbox") {
        return Some("Runs outside the sandbox".to_string());
    }
    let one_word = !reason.contains(char::is_whitespace);
    let identifier = reason.contains('_') || reason.chars().zip(reason.chars().skip(1)).any(|(a, b)| a.is_lowercase() && b.is_uppercase());
    match reason {
        "" => None,
        _ if one_word && identifier => None,
        _ => Some(reason.to_string()),
    }
}

/// The row of an item that is no step; `None` for one that says nothing.
/// `busy`: a turn was under way when it came.
fn said(item: &Item, root: &str, stopped: &mut Stop, busy: bool) -> Option<Row> {
    let seq = item.seq;
    Some(match &item.kind {
        ItemKind::User { text, from, about, pictures } => {
            stopped.turn = false;
            Row::User { seq, text: text.clone(), from: *from, about: about.clone(), pictures: pictures.clone() }
        }
        ItemKind::Text { text, partial } => Row::Text { seq, text: text.clone(), partial: *partial },
        ItemKind::Ask { id, source, tool, title, input, reason, answer, .. } => {
            // An agent's ask names its tool; when it says nothing more than what the call acts
            // on, the title is the act and the detail the thing.
            let on = tool.as_deref().map(|tool| crate::summary(tool, input)).unwrap_or_default();
            // A command is asked about whole: a yes runs every line of it, not the one a step shows.
            let command = input["command"].as_str().map(str::trim).filter(|command| !command.is_empty() && tool.as_deref().is_some_and(|tool| kind(tool) == What::Run));
            let (title, detail) = match tool.as_deref().map(|tool| (tool, kind(tool))) {
                Some((tool, what)) => {
                    let act = match what {
                        What::Read => "Read a file".to_string(),
                        What::Edit => "Edit a file".to_string(),
                        What::Write => "Write a file".to_string(),
                        What::Run => "Run a command".to_string(),
                        What::Web => "Open a page".to_string(),
                        What::Helper => "Start a helper".to_string(),
                        _ => format!("Use {}", tool_words(tool)),
                    };
                    // Claude's own description of a write is the file's name: nothing more than `on`,
                    // so the act names it instead, and the detail says what it is.
                    let own_words = !(title.is_empty() || on.ends_with(title.as_str()));
                    let detail = match command {
                        Some(command) => command.to_string(),
                        None if matches!(what, What::Read | What::Edit | What::Write) => short(&on, root),
                        // A title that names it already ("Allow network connection to x?").
                        None if own_words && title.contains(on.as_str()) => String::new(),
                        None => on.clone(),
                    };
                    (if own_words { title.clone() } else { act }, detail)
                }
                None => (title.clone(), String::new()),
            };
            // Cut is what the card shows cut: the command. A file's path is shown whole however
            // much of what is written to it was cut.
            let cut = command.is_some() && crate::cut_off(&input["command"]);
            Row::Ask { seq, id: id.clone(), source: source.clone(), title, detail, cut, reason: reason.as_deref().and_then(said_reason), answer: answer.clone() }
        }
        ItemKind::Limit { status, kind, .. } => {
            let which = match kind.as_str() {
                "five_hour" => "5-hour ",
                "seven_day" | "seven_day_opus" | "seven_day_sonnet" => "weekly ",
                _ => "",
            };
            let text = match status.as_str() {
                "rejected" => format!("The {which}limit is reached."),
                _ => format!("Close to the {which}limit."),
            };
            Row::Notice { seq, text, failed: status == "rejected" }
        }
        ItemKind::Note { text, kind } if kind == "local" => Row::Took { seq, text: text.clone() },
        // Relay's mail said it in the chat; the status line reads it.
        ItemKind::Note { kind, .. } if kind == crate::HOLD => return None,
        ItemKind::Note { text, kind } => {
            if kind == "stopped" {
                (stopped.ending, stopped.turn) = (true, true);
            }
            // Claude Code says these with no words of its own; any other with none says nothing.
            let text = match (kind.as_str(), text.trim()) {
                // Stopped from here: the engine's note said it.
                ("interrupt", _) if stopped.turn => return None,
                ("compacted", "") => "The chat so far was summarized for the agent.".to_string(),
                ("interrupt", "") => "You interrupted it.".to_string(),
                (_, "") => return None,
                _ => text.clone(),
            };
            Row::Notice { seq, text, failed: kind == "error" || kind == "no_tools" }
        }
        ItemKind::Done { ok, stop, error, .. } => {
            // A stop is the turn's it was pressed in, whether that turn then ended well or not.
            if std::mem::take(&mut stopped.ending) || *ok {
                return None;
            }
            let text = match (stop.as_str(), error) {
                (_, Some(error)) if !error.trim().is_empty() => error.trim().to_string(),
                ("error_max_turns", _) => "Stopped: it reached its limit of turns.".to_string(),
                _ => "Stopped before it finished.".to_string(),
            };
            Row::Notice { seq, text, failed: true }
        }
        ItemKind::Ended { why, detail } => {
            stopped.ending = false;
            let text = match (why.as_str(), detail) {
                ("restart", _) if busy => "Relay restarted while this chat was working. Write to carry on from here.".to_string(),
                // A parked chat's close says nothing: its place in the list does. Nor does a restart
                // that found its turn over: nothing was cut, and the line above the field says it is asleep.
                ("closed" | "restart", _) => return None,
                ("unloaded", _) => "Its model was unloaded. Write to load it again.".to_string(),
                (_, Some(detail)) => format!("The agent stopped by itself: {detail}"),
                _ => "The agent stopped by itself. Write to carry on from here.".to_string(),
            };
            Row::Notice { seq, text, failed: why != "unloaded" }
        }
        ItemKind::Thought { .. } | ItemKind::Call { .. } => return None,
    })
}

/// The most lines, and characters, of an ask's detail shown before the rest is asked for; a
/// detail only a little longer is shown whole.
const FOLD_LINES: usize = 12;
const FOLD_CHARS: usize = 1200;

/// The start of `text` to show when all of it is too long to read at a glance: its first lines,
/// cut at a line's start where one is near. `None` when it is short enough to show whole.
pub fn folded(text: &str) -> Option<&str> {
    let newline = |n: usize| text.match_indices('\n').nth(n).map(|(at, _)| at);
    let char_at = |n: usize| text.char_indices().nth(n).map(|(at, _)| at);
    let lines = newline(FOLD_LINES + 3).and(newline(FOLD_LINES - 1)).unwrap_or(text.len());
    let chars = char_at(FOLD_CHARS * 4 / 3).and(char_at(FOLD_CHARS)).unwrap_or(text.len());
    if lines.min(chars) >= text.len() {
        return None;
    }
    // Cut inside a line: at that line's start, unless the line is so long little would be left.
    let end = if chars < lines { text[..chars].rfind('\n').filter(|at| chars - at < FOLD_CHARS / 2).unwrap_or(chars) } else { lines };
    Some(text[..end].trim_end())
}

/// What is happening now, for the line above the composer; `None` when no turn is under way.
/// The line names no command: what runs is in the stretch of work above, where it can be opened.
pub fn status(screen: &Screen) -> Option<Status> {
    let doing = screen.doing()?;
    // The turn began with the last thing said to the agent, or after the last turn's end. Walked
    // from the end: this is asked at every frame a turn draws.
    let (mut since, mut loading, mut commands, mut calls, mut running_now) = (None, None, 0, 0, false);
    // What the command running waits for on the machine: a hold said after it started.
    let (mut hold, mut held) = (None, true);
    // And that it runs far past its usual time.
    let mut late = None;
    for item in screen.items.iter().rev().filter(|item| item.parent.is_none()) {
        match &item.kind {
            ItemKind::Done { .. } | ItemKind::Ended { .. } => break,
            ItemKind::Note { kind, text } if kind == crate::HOLD && held && hold.is_none() => hold = Some(text.trim()),
            ItemKind::Note { kind, text } if kind == crate::LATE && held && late.is_none() => late = Some(text.trim()),
            ItemKind::Call { name, summary, state, helper, .. } => {
                let running = matches!(state, CallState::Writing | CallState::Running);
                if held && !(running || *state == CallState::Asking) {
                    (hold, late) = (None, None);
                }
                held = false;
                running_now |= running || *state == CallState::Asking;
                // A model on this PC being loaded is named, as the stretch names it: a wait the
                // person needs to see. It names no path, so the checkout is not needed for it.
                if loading.is_none() && running && kind(name) == What::Load {
                    loading = Some(call_label(name, summary, *state, helper.as_ref(), ""));
                }
                // A command written or running now: what the line counts.
                commands += usize::from(running && kind(name) == What::Run);
                // A model loading, or its checkout being made, is no call of the agent's.
                calls += usize::from(name != "relay.load" && name != "relay.checkout");
            }
            _ => {}
        }
        since = Some(&item.at);
        if matches!(item.kind, ItemKind::User { .. }) {
            break;
        }
    }
    let hold = hold.filter(|hold| !hold.is_empty() && running_now);
    let text = match (doing.asking, loading, commands) {
        (true, _, _) => "Waiting for you".to_string(),
        _ if hold.is_some() => format!("On hold: {}", hold.unwrap_or_default()),
        _ if late.is_some() && running_now => late.unwrap_or_default().to_string(),
        (_, Some(label), _) => label,
        (_, None, 0) => "Working".to_string(),
        (_, None, 1) => "Working \u{b7} 1 command".to_string(),
        (_, None, n) => format!("Working \u{b7} {n} commands"),
    };
    Some(Status {
        text, asking: doing.asking,
        since: since.cloned().unwrap_or(doing.since),
        calls,
    })
}

/// Milliseconds since the epoch of an event's time (`2026-12-15T23:06:01.250000000Z`).
pub fn millis(at: &str) -> Option<i64> {
    let n = |range: std::ops::Range<usize>| at.get(range)?.parse::<i64>().ok();
    let (year, month, day) = (n(0..4)?, n(5..7)?, n(8..10)?);
    let (hour, minute, second) = (n(11..13)?, n(14..16)?, n(17..19)?);
    let fraction = at.get(19..)?.strip_prefix('.').map(|rest| rest.chars().take_while(char::is_ascii_digit).take(3).collect::<String>()).unwrap_or_default();
    let ms = format!("{fraction:0<3}").parse::<i64>().ok()?;
    // Days from the civil date (Howard Hinnant's algorithm).
    let y = if month <= 2 { year - 1 } else { year };
    let era = y.div_euclid(400);
    let yoe = y.rem_euclid(400);
    let doy = (153 * (if month > 2 { month - 3 } else { month + 9 }) + 2) / 5 + day - 1;
    let days = era * 146_097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719_468;
    Some((((days * 24 + hour) * 60 + minute) * 60 + second) * 1000 + ms)
}

/// A length of time as a person reads it: "41 s", "2 m 08 s", "1 h 04 m".
pub fn span(ms: u64) -> String {
    let s = ms / 1000;
    match s {
        0..=59 => format!("{s} s"),
        60..=3599 => format!("{} m {:02} s", s / 60, s % 60),
        _ => format!("{} h {:02} m", s / 3600, s % 3600 / 60),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::Event;
    use serde_json::json;

    fn call(id: &str, name: &str, input: serde_json::Value) -> Event {
        let (plus, minus) = crate::lines(name, &input);
        Event::Call { parent: None, id: id.into(), name: name.into(), summary: crate::summary(name, &input), input, plus, minus }
    }
    fn output(id: &str, error: bool, text: &str) -> Event {
        Event::Output { parent: None, id: id.into(), error, text: text.into(), pictures: Vec::new() }
    }
    fn at(second: u32) -> String {
        format!("2026-12-15T10:{:02}:{:02}.000000000Z", second / 60, second % 60)
    }
    /// A screen of `events`, one a second.
    fn screen(events: &[Event]) -> Screen {
        let times: Vec<String> = (0..events.len() as u32).map(at).collect();
        Screen::of(events.iter().enumerate().map(|(n, event)| (n as i64 + 1, times[n].as_str(), event)))
    }

    /// What a call answered with in pictures (a render, a picture sheet, a picture file read)
    /// is under its stretch, folded or not, the newest few; reads that bundle keep each one's.
    #[test]
    fn the_pictures_a_call_answered_with_are_the_stretchs() {
        let shot = |id: &str, path: &str| Event::Output { parent: None, id: id.into(), error: false, text: "{}".into(), pictures: vec![path.into()] };
        let mut events = vec![
            Event::User { text: "How does the chair look?".into(), from: Who::Person, about: None, pictures: Vec::new() },
            call("v1", "mcp__art__art_view", json!({"asset": "chair"})),
            shot("v1", "/tmp/chat/pictures/out-v1-0.png"),
            call("r1", "Read", json!({"file_path": "/w/a.png"})),
            shot("r1", "/tmp/chat/pictures/out-r1-0.png"),
            call("r2", "Read", json!({"file_path": "/w/b.png"})),
            shot("r2", "/tmp/chat/pictures/out-r2-0.png"),
        ];
        let work = |events: &[Event]| rows(&screen(events), "/w").into_iter().find_map(|row| match row { Row::Work(work) => Some(work), _ => None }).unwrap();
        assert_eq!(work(&events).pictures(), ["/tmp/chat/pictures/out-v1-0.png", "/tmp/chat/pictures/out-r1-0.png", "/tmp/chat/pictures/out-r2-0.png"]);
        for n in 3..8 {
            events.push(call(&format!("v{n}"), "mcp__art__art_view", json!({"asset": "chair"})));
            events.push(shot(&format!("v{n}"), &format!("/p/{n}.png")));
        }
        assert_eq!(work(&events).pictures(), ["/p/4.png", "/p/5.png", "/p/6.png", "/p/7.png"], "the newest {SHOWN_PICTURES}");
        // A row with none shows none.
        let plain = [call("b1", "Bash", json!({"command": "ls"})), output("b1", false, "a")];
        assert!(work(&plain).pictures().is_empty());
    }

    /// Screenshot 4: a chat whose events end on what the agent said, with no `done` (read from
    /// its log before the engine ended such a read, or cut by an engine that stopped), said
    /// "Working · 148 h 03 m · 54 calls" for good. Once the engine says no agent runs, it is over.
    #[test]
    fn a_turn_whose_agent_is_gone_no_longer_reads_as_working() {
        let events = [
            Event::User { text: "Free some space".into(), from: Who::Person, about: None, pictures: Vec::new() },
            call("b1", "Bash", json!({"command": "du -sh ~"})),
            output("b1", false, "200G"),
            Event::Note { kind: "task".into(), text: "Background command completed".into() },
            Event::Text { parent: None, text: "The cleanup is finished.".into() },
        ];
        let mut ended = screen(&events);
        assert!(status(&ended).is_some(), "with nothing said of its end, a turn is taken as under way");
        assert!(ended.agent_gone());
        assert!(status(&ended).is_none() && ended.doing().is_none(), "no clock counts on a chat nothing runs for");
        assert!(!ended.agent_gone(), "and a chat already at rest is left as it is");
        // A call never answered is cut, not drawn as running.
        let mut cut = screen(&events[..2]);
        cut.agent_gone();
        assert!(rows(&cut, "/w").iter().all(|row| !matches!(row, Row::Work(work) if work.steps.iter().any(|s| s.state == CallState::Running))));
        // The agent's next turn starts the clock again.
        ended.apply(9, &at(9), &Event::User { text: "Thanks".into(), from: Who::Person, about: None, pictures: Vec::new() });
        assert_eq!(status(&ended).unwrap().since, at(9));
    }

    /// A model on this PC: its load and what it looked up are one stretch, the change it
    /// proposes is asked under that stretch, and what the answer took is said under the answer.
    #[test]
    fn a_local_models_turn_reads_as_a_load_lookups_a_proposal_and_what_it_took() {
        let mut events = vec![
            Event::User { text: "Metro is in there twice, delete one".into(), from: Who::Person, about: None, pictures: Vec::new() },
            call("l0", "relay.load", json!({"model": "qwen35-4b"})),
        ];
        // The engine names the model in the call's summary.
        if let Event::Call { summary, .. } = &mut events[1] {
            *summary = "Qwen3.5 4B".into();
        }
        let loading = screen(&events);
        let [Row::User { .. }, Row::Work(load)] = &rows(&loading, "")[..] else { panic!("{:#?}", rows(&loading, "")) };
        assert_eq!((load.label().as_str(), load.only_thought()), ("Loading Qwen3.5 4B on this PC", true));
        let now = status(&loading).unwrap();
        assert_eq!((now.text.as_str(), now.calls), ("Loading Qwen3.5 4B on this PC", 0));

        events.push(output("l0", false, ""));
        events.push(call("d1", "mcp__relay__money_tx_list", json!({"query": "Metro"})));
        events.push(output("d1", false, "2 entries"));
        events.push(call("p1", "mcp__relay__thread_propose", json!({"action": {"money.tx.delete": [{"id": 7}]}, "why": "Entered twice."})));
        // Relay asks while the proposing call still runs.
        events.push(Event::Ask { id: "proposal-3".into(), source: "proposal".into(), tool: None, call: None, title: "Delete 1 entry".into(), input: json!({"proposal": 3}), reason: Some("Entered twice.".into()) });
        events.push(output("p1", false, "{}"));
        events.push(Event::Text { parent: None, text: "I proposed deleting one of the two.".into() });
        events.push(Event::Note { kind: "local".into(), text: "Answered in 6 s".into() });
        events.push(Event::Done { ok: true, stop: "success".into(), error: None, ms: 6000, turns: 1, cost: None, tokens_in: 0, tokens_out: 0, context: 0, window: 0 });
        let listed = rows(&screen(&events), "");
        let [Row::User { .. }, Row::Work(work), Row::Ask { source, title, answer: None, .. }, Row::Text { .. }, Row::Took { text, .. }] = &listed[..] else { panic!("{listed:#?}") };
        assert_eq!(work.label(), "Looked up entries matching Metro");
        let steps: Vec<&str> = work.steps.iter().map(|step| step.label.as_str()).collect();
        assert_eq!(steps, ["Loaded Qwen3.5 4B on this PC", "Looked up entries matching Metro", "Proposed a change: Entered twice."]);
        assert_eq!((source.as_str(), title.as_str(), text.as_str()), ("proposal", "Delete 1 entry", "Answered in 6 s"));
    }

    #[test]
    fn what_relay_told_the_agent_says_whose_words_they_are_once() {
        assert_eq!(relayed("jade-urchin wrote: wire.rs is yours"), "jade-urchin wrote: wire.rs is yours");
        assert_eq!(relayed("The person sent you this: stop after the tests"), "You sent it: stop after the tests");
        assert_eq!(relayed("Your push landed on dev."), "Relay told it: Your push landed on dev.");
        assert_eq!(relayed("The reviewer wrote: fine"), "Relay told it: The reviewer wrote: fine");
    }

    #[test]
    fn relays_own_tools_read_as_what_they_did() {
        let label = |tool: &str, input: serde_json::Value, state| call_label(&format!("mcp__relay__{tool}"), &crate::summary(&format!("mcp__relay__{tool}"), &input), state, None, "/w");
        assert_eq!(label("show", json!({"change": "src/wire.rs"}), CallState::Done), "Showed you the changes to src/wire.rs");
        assert_eq!(label("show", json!({"file": "docs/V5.md"}), CallState::Running), "Showing you docs/V5.md");
        assert_eq!(label("show", json!({"design": 12, "layer": "login"}), CallState::Done), "Showed you a design");
        let shown = |input: serde_json::Value| call_label(SHOWS, &crate::summary(SHOWS, &input), CallState::Done, None, "/w");
        assert_eq!(shown(json!({"path": "art/saint.star", "of": "saint", "title": "The saint"})), "Showed you The saint in the Viewport");
        assert_eq!(shown(json!({"path": "art/saint.star", "of": ["SM_Tap", "SM_Sink"]})), "Showed you SM_Tap in the Viewport");
        assert_eq!(shown(json!({"path": "art/saint.star"})), "Showed you saint in the Viewport");
        assert_eq!(label("plan", json!({"steps": [{"text": "Read"}, {"text": "Fix"}]}), CallState::Done), "Planned 2 steps");
        assert_eq!(label("who", json!({}), CallState::Done), "Looked up who else works here");
        assert_eq!(label("ask", json!({"question": "Keep the old key?", "options": ["Yes", "No"]}), CallState::Done), "Asked you: Keep the old key?");
        assert_eq!(label("wait", json!({"for": ["design.changed"], "seconds": 30}), CallState::Running), "Waiting on Relay");
        assert_eq!(label("guardrail", json!({"paths": ["src/wire.rs"]}), CallState::Done), "Asked the guardrails about src/wire.rs");
        assert_eq!(label("guardrail", json!({"paths": ["a.rs", "b.rs"], "commands": ["git push"]}), CallState::Done), "Asked the guardrails about 2 paths and 1 command");
        assert_eq!(label("guardrail", json!({"request": {"kind": "command", "value": "git push --force", "reason": "The branch was rebased."}}), CallState::Done), "Asked the guardrails for an exception: git push --force");
        assert_eq!(label("design_read", json!({"design_id": 12}), CallState::Done), "Looked up the design");
        assert_eq!(label("design_render", json!({"design_id": 12}), CallState::Running), "Looking up a picture of the design");
        // A tool Relay has no words for keeps its name.
        assert_eq!(label("video_render", json!({"video_id": 3}), CallState::Done), "Relay video.render  video 3");

        // Alone in a stretch, the call names it; beside the work, it is not counted.
        let alone = vec![call("s1", "mcp__relay__show", json!({"change": "src/wire.rs"})), output("s1", false, "{}")];
        let [Row::Work(work)] = &rows(&screen(&alone), "")[..] else { panic!("{:#?}", rows(&screen(&alone), "")) };
        assert_eq!(work.label(), "Showed you the changes to src/wire.rs");
        let beside = [alone, vec![call("r1", "Read", json!({"file_path": "/w/a.rs"})), output("r1", false, "…"), call("w1", "mcp__relay__who", json!({})), output("w1", false, "…")]].concat();
        let [Row::Work(work)] = &rows(&screen(&beside), "")[..] else { panic!("{:#?}", rows(&screen(&beside), "")) };
        assert_eq!(work.label(), "Read 1 file, looked up 1 thing");
        // One thing done among what is not counted is said as itself.
        let one = vec![call("p1", "mcp__relay__plan", json!({"steps": []})), output("p1", false, "{}"), call("r1", "Read", json!({"file_path": "/w/a.rs"})), output("r1", false, "…")];
        let [Row::Work(work)] = &rows(&screen(&one), "/w")[..] else { panic!("{:#?}", rows(&screen(&one), "/w")) };
        assert_eq!(work.label(), "Read a.rs");
    }

    #[test]
    fn a_stretch_of_work_is_one_row_named_by_what_was_done() {
        let mut events = vec![Event::User { text: "Make the push check skip the apps it never reads.".into(), from: Who::Person, about: None, pictures: Vec::new() }];
        for n in 0..6 {
            events.push(call(&format!("r{n}"), "Read", json!({"file_path": format!("/w/crates/relay-core/src/f{n}.rs")})));
            events.push(output(&format!("r{n}"), false, "…"));
        }
        for n in 0..3 {
            events.push(call(&format!("g{n}"), "Grep", json!({"pattern": "check"})));
            events.push(output(&format!("g{n}"), false, "…"));
        }
        events.push(Event::Text { parent: None, text: "The hook runs the whole suite on every push.".into() });
        events.push(call("e1", "Edit", json!({"file_path": "/w/crates/relay-core/src/check.rs", "old_string": "a\nb\nc", "new_string": "a\nx\ny\nc"})));
        events.push(output("e1", false, "ok"));
        events.push(call("e2", "Edit", json!({"file_path": "/w/crates/relay-core/src/check.rs", "old_string": "q", "new_string": "q\nr"})));
        events.push(output("e2", false, "ok"));
        events.push(call("b1", "Bash", json!({"command": "cargo test -p relay-core check::"})));
        events.push(output("b1", true, "running 8 tests\n\ntest skip ... FAILED\ngym.rs reads apps/avex/docs/RS_SYNC.md\n"));
        events.push(call("b2", "Bash", json!({"command": "cargo test -p relay-core check::"})));
        let shown = screen(&events);
        let rows = rows(&shown, "/w");
        let [Row::User { .. }, Row::Work(read), Row::Text { .. }, Row::Work(fix)] = &rows[..] else { panic!("{rows:#?}") };
        assert_eq!((read.label().as_str(), read.live, read.steps.len()), ("Read 6 files, searched 3 times", false, 2));
        assert_eq!(read.steps[0].label, "Read 6 files in crates/relay-core/src");
        assert_eq!(read.steps[1].label, "Searched 3 times");
        // From its first call to the words that came after it.
        assert_eq!(millis(read.until.as_deref().unwrap()).unwrap() - millis(&read.since).unwrap(), 18_000);
        assert!(fix.live && fix.until.is_none() && fix.failed());
        let said: Vec<(&str, &str, CallState)> = fix.steps.iter().map(|s| (s.label.as_str(), s.figure.as_str(), s.state)).collect();
        assert_eq!(said, [
            ("Edited crates/relay-core/src/check.rs", "+3 \u{2212}1", CallState::Done),
            ("cargo test -p relay-core check::", "", CallState::Failed),
            ("Running cargo test -p relay-core check::", "", CallState::Running),
        ]);
        assert_eq!(fix.steps[1].output.as_deref(), Some("running 8 tests\ntest skip ... FAILED\ngym.rs reads apps/avex/docs/RS_SYNC.md"));
        let status = status(&shown).unwrap();
        assert_eq!((status.text.as_str(), status.calls, status.since.as_str()), ("Working \u{b7} 1 command", 13, at(0).as_str()));
    }

    /// The line above the field names how many commands run, never what they are: that is in the
    /// stretch of work, where a command opens.
    #[test]
    fn the_status_line_counts_the_commands_running_and_names_none() {
        let user = Event::User { text: "Check it".into(), from: Who::Person, about: None, pictures: Vec::new() };
        let text = |events: &[Event]| status(&screen(events)).map(|now| now.text);
        let secret = "cat /var/tmp/relay-1000/dev/tidy-llama/tasks/bmyqk2fav.output";
        assert_eq!(text(&[user.clone(), call("b1", "Bash", json!({"command": secret}))]).as_deref(), Some("Working \u{b7} 1 command"));
        // Two running at once, one finished: two commands are running.
        let mut events = vec![user.clone(), call("b1", "Bash", json!({"command": secret})), call("b2", "Bash", json!({"command": "ls"}))];
        assert_eq!(text(&events).as_deref(), Some("Working \u{b7} 2 commands"));
        events.push(output("b1", false, "done"));
        assert_eq!(text(&events).as_deref(), Some("Working \u{b7} 1 command"));
        // A read, a search or a thought is working, not a command.
        assert_eq!(text(&[user.clone(), call("r1", "Read", json!({"file_path": "/w/a.rs"}))]).as_deref(), Some("Working"));
        assert_eq!(text(&[user.clone(), Event::Thinking { parent: None, tokens: 40 }]).as_deref(), Some("Working"));
        // A command asked about is the person's to say: the line says so.
        let asked = vec![user.clone(), call("b1", "Bash", json!({"command": secret})), Event::Ask {
            id: "q1".into(), source: "agent".into(), tool: Some("Bash".into()), call: Some("b1".into()), title: "Run a command".into(),
            input: json!({"command": secret}), reason: None,
        }];
        assert_eq!(text(&asked).as_deref(), Some("Waiting for you"));
        // None of the words name the command.
        assert!(!text(&events).unwrap().contains("cat"));
    }

    /// A command is shown whole with the last of what it printed, from a lean screen as from a
    /// whole one; a read keeps neither.
    #[test]
    fn a_command_shows_its_line_and_what_it_printed() {
        let long: String = (1..=60).map(|n| format!("line {n}\n")).collect();
        let events = vec![
            Event::User { text: "Run it".into(), from: Who::Person, about: None, pictures: Vec::new() },
            call("b1", "Bash", json!({"command": "cd crates/relay-chat &&\n  cargo test", "description": "Run the tests"})),
            output("b1", false, &long),
            call("b2", "Bash", json!({"command": "true"})),
            output("b2", false, "\n\n"),
            call("r1", "Read", json!({"file_path": "/w/a.rs"})),
            output("r1", false, "fn main() {}"),
        ];
        let mut lean = Screen::lean();
        for (n, event) in events.iter().enumerate() {
            lean.apply(n as i64 + 1, &at(n as u32), event);
        }
        let whole = rows(&screen(&events), "/w");
        assert!(whole == rows(&lean, "/w"), "lean and whole read alike");
        let [Row::User { .. }, Row::Work(work)] = &whole[..] else { panic!("{whole:#?}") };
        let (ran, quiet, read) = (&work.steps[0], &work.steps[1], &work.steps[2]);
        assert_eq!((ran.label.as_str(), ran.command.as_deref()), ("Ran cd crates/relay-chat &&", Some("cd crates/relay-chat &&\n  cargo test")));
        let printed = ran.output.as_deref().unwrap();
        assert_eq!((printed.lines().count(), printed.lines().next(), printed.lines().last()), (PRINTED_LINES, Some("line 21"), Some("line 60")));
        assert_eq!((quiet.command.as_deref(), quiet.output.as_deref()), (Some("true"), None), "nothing printed is nothing to show");
        assert_eq!((read.command.as_deref(), read.output.as_deref()), (None, None));
        // What a row keeps is kept again as it is; one endless line keeps its end.
        assert_eq!(super::printed(printed).as_deref(), Some(printed));
        let endless = format!("{}é", "x".repeat(9000));
        let kept = super::printed(&endless).unwrap();
        assert!(kept.len() <= PRINTED_BYTES && kept.ends_with("xé") && super::printed(&kept).as_deref() == Some(kept.as_str()));
    }

    /// A command Relay holds for memory reads as on hold on the status line while it waits, and
    /// as itself again once it goes; the hold is no row of its own.
    #[test]
    fn a_command_on_hold_says_so_on_the_status_line() {
        let note = |text: &str| Event::Note { kind: crate::HOLD.into(), text: text.into() };
        let mut events = vec![
            Event::User { text: "Make the film".into(), from: Who::Person, about: None, pictures: Vec::new() },
            call("b1", "Bash", json!({"command": "relay turn --memory 11 -- Tools/film.sh"})),
        ];
        let plain = rows(&screen(&events), "/w");
        events.push(note("Tools/film.sh needs 11.0 GB of memory and 4.2 GB is to spare"));
        let held = screen(&events);
        assert_eq!(status(&held).unwrap().text, "On hold: Tools/film.sh needs 11.0 GB of memory and 4.2 GB is to spare");
        assert!(rows(&held, "/w") == plain, "no row of its own");
        events.push(note(""));
        assert_eq!(status(&screen(&events)).unwrap().text, "Working \u{b7} 1 command");
        // Said of a command that has ended, it is over.
        events.push(note("Tools/film.sh needs 11.0 GB"));
        events.push(output("b1", false, "done"));
        assert!(!status(&screen(&events)).unwrap().text.starts_with("On hold"));
    }

    /// A command far past its usual time says so where the person looks, until it ends.
    #[test]
    fn a_command_that_takes_long_says_so_until_it_ends() {
        let mut events = vec![
            Event::User { text: "Build it".into(), from: Who::Person, about: None, pictures: Vec::new() },
            call("b1", "Bash", json!({"command": "bash Tools/build.sh"})),
            Event::Note { kind: crate::LATE.into(), text: "build.sh has run 9m and usually takes 2m".into() },
        ];
        let late = screen(&events);
        assert_eq!(status(&late).unwrap().text, "build.sh has run 9m and usually takes 2m");
        assert!(rows(&late, "/w").iter().any(|row| matches!(row, Row::Notice { text, failed: false, .. } if text.starts_with("build.sh has run"))));
        events.push(output("b1", false, "done"));
        assert_eq!(status(&screen(&events)).unwrap().text, "Working");
    }

    #[test]
    fn a_drawing_reads_as_one_and_never_as_its_tool_or_its_markup() {
        let label = |summary: &str, state| call_label("mcp__relay__design_draw", summary, state, None, "");
        assert_eq!(label("", CallState::Writing), "Drawing…");
        assert_eq!(label("Phone login", CallState::Running), "Drawing Phone login");
        assert_eq!(label("Phone login", CallState::Done), "Drew Phone login");
        assert_eq!(label("", CallState::Done), "Drew on the canvas");
        assert_eq!(call_label("design.draw", "Log in", CallState::Asking, None, ""), "Wants to draw Log in");
    }

    #[test]
    fn an_ask_and_an_end_are_rows_of_their_own() {
        let mut events = vec![
            Event::User { text: "Add the line".into(), from: Who::Person, about: None, pictures: Vec::new() },
            call("w1", "Write", json!({"file_path": "/home/a/.config/fish/conf.d/relay.fish", "content": "x\n"})),
            Event::Ask { id: "q1".into(), source: "agent".into(), tool: Some("Write".into()), call: Some("w1".into()), title: "Write outside the worktree".into(),
                input: json!({"file_path": "/home/a/.config/fish/conf.d/relay.fish"}), reason: Some("Your shell's settings.".into()) },
        ];
        let waiting = screen(&events);
        let listed = rows(&waiting, "/w");
        let [Row::User { .. }, Row::Work(work), Row::Ask { detail, answer: None, .. }] = &listed[..] else { panic!("{listed:#?}") };
        assert!(work.live, "the turn is at this stretch, waiting");
        assert_eq!((work.steps[0].label.as_str(), detail.as_str()), ("Wants to write /home/a/.config/fish/conf.d/relay.fish", "/home/a/.config/fish/conf.d/relay.fish"));
        assert_eq!(status(&waiting).unwrap().text, "Waiting for you");
        events.push(Event::Ended { why: "restart".into(), detail: None });
        let listed = rows(&screen(&events), "/w");
        assert!(matches!(listed.last(), Some(Row::Notice { failed: true, text, .. }) if text.starts_with("Relay restarted")), "{listed:#?}");
        assert!(matches!(&listed[1], Row::Work(work) if !work.live && work.steps[0].label.starts_with("Stopped: writing")));
        assert!(status(&screen(&events)).is_none());
        // A restart that finds the turn over cut nothing: no row says it did, a limit between or not.
        let done = vec![events[0].clone(), Event::Text { parent: None, text: "Added.".into() },
            Event::Done { ok: true, stop: "success".into(), error: None, ms: 0, turns: 1, cost: None, tokens_in: 0, tokens_out: 0, context: 0, window: 0 },
            Event::Limit { status: "allowed_warning".into(), kind: "five_hour".into(), resets_at: None }];
        let before = rows(&screen(&done), "/w");
        let restarted = [done.clone(), vec![Event::Ended { why: "restart".into(), detail: None }]].concat();
        assert_eq!(rows(&screen(&restarted), "/w"), before);
        // And the next turn cut by one says so again.
        let cut = [restarted, vec![events[0].clone(), Event::Ended { why: "restart".into(), detail: None }]].concat();
        assert!(matches!(rows(&screen(&cut), "/w").last(), Some(Row::Notice { failed: true, text, .. }) if text.starts_with("Relay restarted")));
    }

    /// A card says why in words: a command outside the sandbox, a sentence as it is. The names
    /// Claude Code gives what it asks about are not shown.
    #[test]
    fn a_reason_a_card_shows_is_words_and_never_a_name_of_a_field() {
        assert_eq!(said_reason("dangerouslyDisableSandbox").as_deref(), Some("Runs outside the sandbox"));
        assert_eq!(said_reason("Asks to dangerouslyDisableSandbox: the person says whether it may.").as_deref(), Some("Runs outside the sandbox"));
        assert_eq!(said_reason("run_in_background"), None);
        assert_eq!(said_reason("runInBackground"), None);
        assert_eq!(said_reason("  "), None);
        assert_eq!(said_reason("Denied").as_deref(), Some("Denied"));
        assert_eq!(said_reason("The path is outside this chat's checkout.").as_deref(), Some("The path is outside this chat's checkout."));

        let asked = screen(&[
            Event::User { text: "Undo the commits".into(), from: Who::Person, about: None, pictures: Vec::new() },
            Event::Ask {
                id: "q1".into(), source: "agent".into(), tool: Some("Bash".into()), call: None, title: "Undo the WIP commits, keep the changes".into(),
                input: json!({"command": "git reset -q --soft origin/dev", "dangerouslyDisableSandbox": true}), reason: Some("dangerouslyDisableSandbox".into()),
            },
        ]);
        let listed = rows(&asked, "/w");
        let [Row::User { .. }, Row::Ask { detail, reason, answer: None, .. }] = &listed[..] else { panic!("{listed:#?}") };
        assert_eq!((detail.as_str(), reason.as_deref()), ("git reset -q --soft origin/dev", Some("Runs outside the sandbox")));

        // A tool with no description of its own is named in words, not by its name.
        assert_eq!(tool_words("SandboxNetworkAccess"), "sandbox network access");
        assert_eq!(tool_words("mcp__relay__design_apply"), "Relay design apply");
        let unnamed = screen(&[Event::Ask {
            id: "n1".into(), source: "agent".into(), tool: Some("SandboxNetworkAccess".into()), call: None, title: "x.com".into(),
            input: json!({"host": "x.com"}), reason: None,
        }]);
        let [Row::Ask { title, detail, .. }] = &rows(&unnamed, "")[..] else { panic!("{:#?}", rows(&unnamed, "")) };
        assert_eq!((title.as_str(), detail.as_str()), ("Use sandbox network access", "x.com"));
    }

    #[test]
    fn a_turn_the_person_stopped_says_so_once_and_not_as_a_failure() {
        let done = |ok: bool| Event::Done { ok, stop: if ok { "success" } else { "error_during_execution" }.into(), error: None, ms: 0, turns: 1, cost: None, tokens_in: 0, tokens_out: 0, context: 0, window: 0 };
        let mut events = vec![
            Event::User { text: "Tidy it".into(), from: Who::Person, about: None, pictures: Vec::new() },
            call("c1", "Bash", json!({"command": "cargo test"})),
            Event::Note { kind: "stopped".into(), text: "You stopped it.".into() },
            done(false),
        ];
        let listed = rows(&screen(&events), "/w");
        let [Row::User { .. }, Row::Work(_), Row::Notice { text, failed: false, .. }] = &listed[..] else { panic!("{listed:#?}") };
        assert_eq!(text, "You stopped it.");
        // The next turn failing by itself is still a failure.
        events.extend([Event::User { text: "Again".into(), from: Who::Person, about: None, pictures: Vec::new() }, done(false)]);
        assert!(matches!(rows(&screen(&events), "/w").last(), Some(Row::Notice { failed: true, text, .. }) if text == "Stopped before it finished."));
    }

    /// Stopped from Relay, a turn says so once: Claude Code's own word for the interruption that
    /// follows, before its end or after, is no second row. A turn after that is interrupted alone.
    #[test]
    fn a_stop_from_here_is_not_said_again_as_an_interruption() {
        let note = |kind: &str, text: &str| Event::Note { kind: kind.into(), text: text.into() };
        let user = |text: &str| Event::User { text: text.into(), from: Who::Person, about: None, pictures: Vec::new() };
        let done = Event::Done { ok: false, stop: "error_during_execution".into(), error: None, ms: 0, turns: 1, cost: None, tokens_in: 0, tokens_out: 0, context: 0, window: 0 };
        let notices = |events: &[Event]| -> Vec<String> {
            rows(&screen(events), "/w").into_iter().filter_map(|row| match row {
                Row::Notice { text, .. } => Some(text),
                _ => None,
            }).collect()
        };
        let stopped = note("stopped", "You stopped it.");
        assert_eq!(notices(&[user("Tidy it"), stopped.clone(), note("interrupt", ""), done.clone()]), ["You stopped it."]);
        assert_eq!(notices(&[user("Tidy it"), stopped.clone(), done.clone(), note("interrupt", "")]), ["You stopped it."]);
        assert_eq!(notices(&[user("Tidy it"), stopped, done.clone(), user("Again"), note("interrupt", ""), done]), ["You stopped it.", "You interrupted it.", "Stopped before it finished."]);
    }

    /// Claude Code says a compaction and an interruption with no words of its own: their rows
    /// say what happened. A note of any other kind with no words is no row at all.
    #[test]
    fn a_note_with_no_words_of_its_own_still_says_what_happened() {
        let note = |kind: &str, text: &str| Event::Note { kind: kind.into(), text: text.into() };
        let events = vec![
            Event::User { text: "Go on".into(), from: Who::Person, about: None, pictures: Vec::new() },
            note("compacted", ""), note("interrupt", ""), note("retry", " "),
            note("compacted", "Its context was full: the chat so far was summarized for the agent."),
        ];
        let listed = rows(&screen(&events), "/w");
        let said: Vec<&str> = listed.iter().filter_map(|row| match row {
            Row::Notice { text, failed: false, .. } => Some(text.as_str()),
            _ => None,
        }).collect();
        assert_eq!(said, ["The chat so far was summarized for the agent.", "You interrupted it.", "Its context was full: the chat so far was summarized for the agent."]);
        assert_eq!(listed.len(), 4, "{listed:#?}");
        // A stop with no words is still the stop of its turn.
        let done = Event::Done { ok: false, stop: "error_during_execution".into(), error: None, ms: 0, turns: 1, cost: None, tokens_in: 0, tokens_out: 0, context: 0, window: 0 };
        assert_eq!(rows(&screen(&[note("stopped", ""), done]), "/w"), []);
    }

    /// What a card shows of an ask other than a command is never cut, however much of the rest of
    /// its input was: it says nothing of it.
    #[test]
    fn only_what_an_ask_shows_cut_says_it_was_cut() {
        let asked = |tool: &str, input: serde_json::Value| {
            let events = [
                Event::User { text: "Go".into(), from: Who::Person, about: None, pictures: Vec::new() },
                Event::Ask { id: "q1".into(), source: "agent".into(), tool: Some(tool.into()), call: None, title: String::new(), input, reason: None },
            ];
            match rows(&screen(&events), "/w").pop() {
                Some(Row::Ask { detail, cut, .. }) => (detail, cut),
                other => panic!("{other:#?}"),
            }
        };
        let written = crate::cut_strings(&json!({"file_path": "/w/src/big.rs", "content": "fn a() {}\n".repeat(1000)}), crate::MAX_INPUT);
        assert!(crate::cut_off(&written));
        assert_eq!(asked("Write", written), ("src/big.rs".to_string(), false));
        assert_eq!(asked("mcp__clips__trim", json!({"clip": "intro", "cut": true})), ("intro".to_string(), false));
    }

    /// The sandbox asks for a host by a title that names it: the host is not said twice.
    #[test]
    fn an_ask_whose_title_names_what_it_is_about_says_it_once() {
        let events = [
            Event::User { text: "Go".into(), from: Who::Person, about: None, pictures: Vec::new() },
            Event::Ask { id: "q1".into(), source: "agent".into(), tool: Some("SandboxNetworkAccess".into()), call: Some("c1".into()),
                title: "Allow network connection to example.com?".into(), input: json!({"host": "example.com"}), reason: None },
        ];
        let Some(Row::Ask { title, detail, .. }) = rows(&screen(&events), "/w").pop() else { panic!() };
        assert_eq!((title.as_str(), detail.as_str()), ("Allow network connection to example.com?", ""));
    }

    /// A command asked about is shown whole, every line of it: a yes runs all of them. One that
    /// was longer than Relay keeps says so, and a long one is shown folded until asked.
    #[test]
    fn a_command_asked_about_is_shown_whole_and_says_when_it_was_cut() {
        let ask = |input: serde_json::Value| Event::Ask {
            id: "q1".into(), source: "agent".into(), tool: Some("Bash".into()), call: Some("b1".into()), title: "Clean and rebuild".into(), input, reason: None,
        };
        let asked = |input: serde_json::Value| {
            let command = input["command"].clone();
            let events = [Event::User { text: "Rebuild".into(), from: Who::Person, about: None, pictures: Vec::new() }, call("b1", "Bash", json!({"command": command})), ask(input)];
            match rows(&screen(&events), "/w").pop() {
                Some(Row::Ask { title, detail, cut, .. }) => (title, detail, cut),
                other => panic!("{other:#?}"),
            }
        };
        let script = "cargo clean\nrm -rf target/old\ncargo build --release";
        assert_eq!(asked(json!({"command": format!("  {script}\n")})), ("Clean and rebuild".to_string(), script.to_string(), false));
        assert_eq!(folded(script), None);
        // Cut on its way here, as the reader cuts a call's input: its start, and the card says so.
        let long = format!("echo start\n{}rm -rf ~/x", "echo filler\n".repeat(600));
        let (_, detail, cut) = asked(crate::cut_strings(&json!({"command": long}), crate::MAX_INPUT));
        assert!(cut && detail.starts_with("echo start\necho filler") && !detail.contains("rm -rf"));
        let shown = folded(&detail).unwrap();
        assert_eq!((shown.lines().count(), shown.lines().last()), (12, Some("echo filler")));
        // Or whole, however long.
        let (_, detail, cut) = asked(json!({"command": long}));
        assert!(!cut && detail.ends_with("rm -rf ~/x"));
        // A field of the input's own called `cut` is no sign of Relay's.
        assert!(!asked(json!({"command": "ls", "cut": true})).2);
        // One long line folds at a place inside it, never past it.
        let line = "x".repeat(5000);
        assert_eq!(folded(&line).map(str::len), Some(1200));
        assert_eq!(folded(&"y\n".repeat(15)), None, "a little over is shown whole");
    }

    #[test]
    fn times_read_as_a_person_says_them() {
        assert_eq!([span(900), span(41_000), span(128_000), span(3_840_000)], ["0 s", "41 s", "2 m 08 s", "1 h 04 m"]);
        assert_eq!(millis("1970-01-02T00:00:01.250000000Z"), Some(86_401_250));
        assert_eq!(millis("2026-12-15T23:06:01Z").unwrap() - millis("2026-12-15T23:05:59.500Z").unwrap(), 1_500);
        assert_eq!(millis("soon"), None);
    }
}

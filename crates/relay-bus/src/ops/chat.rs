//! `chat.*` — an agent session run as a chat (docs/V5.md).
//!
//! A chat is a session whose agent runs as a stream in place of a terminal: the engine reads
//! what it writes, keeps it as events in its own SQLite file (`chats.db`), and hands a window
//! those events, so a chat reopens from Relay's copy and survives the engine restarting. The
//! session is the same one `session.*` knows: its checkout, its guardrails, its token.
//!
//! `chat.write` is how a chat starts, goes on and is carried on: it hands the words to the
//! running agent, or starts one for a session that has none, resuming its conversation when it
//! had one (a session from a terminal included). One session never runs in both: a session
//! live in a terminal is refused with `chat.in_terminal` until it is parked or closed there.
//!
//! An event is one of `relay_chat::Event`, as JSON with its kind in `t`: `user`, `started`,
//! the partial `open`, `delta` and `thinking`, the finished `text`, `thought` and `call`,
//! `output`, `helper`, `ask`, `answered`, `limit`, `note`, `done` and `ended`. A finished block
//! takes the place of its partial events, which the engine then drops.
//!
//! Events on the bus: `chat.event` `{session, session_id, seq, at, event}` for every event as it
//! is stored, and `chat.changed` `{chat}` when a chat starts or stops working, gains or loses its
//! agent, is named, or what GitHub says of its branch changes (`pr`).
//!
//! A chat's agent keeps a plan (`chat.plan`): the steps of its work, each naming the files it
//! touches. It is what the board was for agents: the files of the steps not done are the chat's
//! claims, so the others in the project keep off them, and the step under way is what the chat
//! is said to be doing. `chat.plan.changed` `{session, project_id}` says a plan was written.
//! A job too big for one chat is split (`chat.split`): a chat a part, which the engine starts, joins
//! and reports (docs/engine/SPLIT.md).
//!
//! `chat.send` (in `session.*`'s file, older than these) is the phone's message to an agent: it
//! reaches a chat's agent as it reaches a terminal's.
use crate::registry::{Actors, OpMeta, Scope};
use crate::types::Id;
use crate::{op, Empty};
use serde_json::Value;

result!(#[schemars(rename = "ChatView")] ChatView {
    /// The session's name: what every `chat.*` op takes.
    pub session: String,
    pub session_id: Id,
    pub project_id: Id,
    /// The start of its first message; the session's intent or name before there is one.
    pub title: String,
    /// `working` (a turn is under way), `idle` (its agent runs, the turn is over), `asleep` (no
    /// agent runs: the next `chat.write` resumes it), `terminal` (it runs in a terminal) or `new`
    /// (it never started).
    pub state: String,
    pub model: Option<String>,
    pub effort: Option<String>,
    pub branch: String,
    pub worktree: String,
    /// The number of its last event; 0 when Relay holds none.
    pub last_seq: i64,
    /// The start of the last words in it.
    pub preview: Option<String>,
    /// Asks waiting for the person.
    pub asks: u32,
    /// No agent runs, and the last turn was cut off mid-work: its agent went, or Relay restarted
    /// under it, after the person's last message and before the turn said it was done. Only ever
    /// true for `asleep`.
    #[serde(default)]
    pub cut: bool,
    pub updated_at: String,
    /// When its session was made: `git.work` takes it as `since` for a chat that shares its
    /// checkout.
    pub started_at: String,
    /// What GitHub last said of its branch; none for a branch with no pull request, or before
    /// GitHub could be asked.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub pr: Option<ChatPr>,
});

result!(#[schemars(rename = "ChatPr")] ChatPr {
    /// `open`, `conflicts` (open, and GitHub cannot merge it as it stands), `merged`, `closed`
    /// (closed without merging) or `deleted` (its branch is gone from GitHub, and no pull request
    /// of it merged).
    pub state: String,
    /// The pull request; none for a branch deleted that never had one.
    pub number: Option<u64>,
    pub url: Option<String>,
    pub title: Option<String>,
    #[serde(default)]
    pub draft: bool,
    /// Merged, and its folder still holds work the pull request does not: what removing it would
    /// lose, by path (the first 20). Build output, caches, logs and a local `.env` are not counted.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub left: Vec<String>,
    /// Merged, and its folder is on commits the pull request does not hold.
    #[serde(default, skip_serializing_if = "is_zero")]
    pub commits_left: u32,
});

fn is_zero(n: &u32) -> bool {
    *n == 0
}

payload!(#[schemars(rename = "ChatListIn")] ListIn {
    /// Only this project's.
    pub project_id: Option<Id>,
});
result!(#[schemars(rename = "ChatListOut")] ListOut { pub chats: Vec<ChatView> });
op!(List, "chat.list", ListIn => ListOut,
    OpMeta::query(Scope::Global, 5, "Every agent session as a chat, most recently used first: Claude's, open or asleep, a terminal's included").actors(Actors::UserOnly));

payload!(#[schemars(rename = "ChatGetIn")] GetIn {
    pub session: String,
    /// Only the events after this number, from the oldest on.
    pub after: Option<i64>,
    /// Only the events before this number: the page before one already shown.
    pub before: Option<i64>,
    /// About how many bytes of events to answer with; 1 MiB, which is also the most, when left
    /// out. A window draws a chat from its last few and reads the rest after.
    pub bytes: Option<u32>,
});
result!(#[schemars(rename = "ChatEvent")] ChatEvent {
    /// Rising within a chat, with gaps where partial events were dropped.
    pub seq: i64,
    /// RFC 3339 UTC.
    pub at: String,
    /// A `relay_chat::Event`.
    pub event: Value,
});
result!(#[schemars(rename = "ChatGetOut")] GetOut {
    pub chat: ChatView,
    /// Oldest first, about `bytes` of them at most: the newest, or with `after` the oldest after it.
    pub events: Vec<ChatEvent>,
    /// Older events were left out: `before` the first number reads them.
    pub earlier: bool,
    /// Newer events were left out (only with `after`): `after` the last number reads them.
    pub later: bool,
});
op!(Get, "chat.get", GetIn => GetOut,
    OpMeta::query(Scope::Global, 5, "One chat and its newest events (about 1 MiB), oldest first. A session Relay holds no events of is read from its provider's log first, and again when a terminal added to it").actors(Actors::UserOnly));

result!(#[schemars(rename = "ChatTallyOut")] TallyOut {
    pub chat: ChatView,
    /// A `relay_chat::Tally`: its time by what held it, tokens, calls and the last turn's helpers.
    pub tally: Value,
    /// Bytes in the chat's temporary folder, in every chat's together, and what one chat may
    /// keep: measured at most half a minute ago.
    #[serde(default)]
    pub tmp_bytes: u64,
    #[serde(default)]
    pub tmp_all_bytes: u64,
    #[serde(default)]
    pub tmp_limit_bytes: u64,
});
op!(Tally, "chat.tally", SessionIn => TallyOut,
    OpMeta::query(Scope::Global, 5, "What a chat took, counted from every event Relay holds of it: time in turns split between the model, calls and waiting for the person, tokens, calls, and the helpers of its last turn. A turn under way is counted up to now")
        .actors(Actors::UserOnly));

/// What a message is about, when it is written somewhere other than the chat's own field: a
/// layer picked on a design.
#[derive(Debug, Clone, PartialEq, ::serde::Serialize, ::serde::Deserialize, ::schemars::JsonSchema)]
#[serde(deny_unknown_fields)]
#[schemars(rename = "ChatAbout")]
pub struct About {
    /// A few words the chat shows over the message, for the person: `Shapes · Start`.
    #[schemars(length(min = 1, max = 120))]
    pub label: String,
    /// What the agent is told with the words, which the chat does not show: what was picked,
    /// by the ids its tools take.
    #[schemars(length(min = 1, max = 2000))]
    pub told: String,
    /// Layers picked on the design canvas: the agent is handed their markup with the words, and
    /// draws at once (`design.quick`).
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub design: Option<AboutDesign>,
}

/// The layers a message written on the design canvas is about.
#[derive(Debug, Clone, PartialEq, ::serde::Serialize, ::serde::Deserialize, ::schemars::JsonSchema)]
#[serde(deny_unknown_fields)]
#[schemars(rename = "ChatAboutDesign")]
pub struct AboutDesign {
    pub design_id: Id,
    /// The picked layers' ids, at most 500: the rest are the agent's to read.
    #[schemars(length(min = 1, max = 500))]
    pub nodes: Vec<String>,
}

payload!(#[schemars(rename = "ChatWriteIn")] WriteIn {
    pub session: String,
    pub text: String,
    /// What the words are about, when they were not written in the chat's own field.
    pub about: Option<About>,
    /// Pictures sent with the words: up to 8 files of this PC (PNG, JPEG, GIF or WebP, 20 MiB
    /// each). Each is copied into the chat's own folder, and the agent is told to look at them.
    /// With a picture, `text` may be empty.
    pub pictures: Option<Vec<String>>,
});
result!(#[schemars(rename = "ChatWriteOut")] WriteOut {
    pub chat: ChatView,
    /// The number of the `user` event these words became.
    pub seq: i64,
});
op!(Write, "chat.write", WriteIn => WriteOut,
    OpMeta::mutation(Scope::Global, 5, "Write in a chat. A running agent takes the words into its turn; a session with no agent gets one, resuming its conversation if it had one. Refused with chat.in_terminal while the session runs in a terminal")
        .actors(Actors::UserOnly).emits(&["chat.event", "chat.changed", "session.changed", "mailbox.changed"]));

payload!(#[schemars(rename = "ChatSessionIn")] SessionIn { pub session: String });
result!(#[schemars(rename = "ChatStopOut")] StopOut {
    /// A turn was under way and was told to stop; its `done` event says when it has.
    pub stopped: bool,
});
op!(Stop, "chat.stop", SessionIn => StopOut,
    OpMeta::mutation(Scope::Global, 5, "Stop the turn under way in a chat. Its agent stays and takes the next message; one that does not stop within 5 s is closed, and the next message resumes it")
        .actors(Actors::UserOnly).emits(&["chat.event", "chat.changed"]));

payload!(#[schemars(rename = "ChatRenameIn")] RenameIn {
    pub session: String,
    /// The chat's name from now on: one line.
    #[schemars(length(min = 1, max = 120))]
    pub title: String,
});
result!(#[schemars(rename = "ChatRenameOut")] RenameOut { pub chat: ChatView });
op!(Rename, "chat.rename", RenameIn => RenameOut,
    OpMeta::mutation(Scope::Global, 5, "Name a chat: its first words name it until then").actors(Actors::UserOnly).emits(&["chat.changed"]));

payload!(#[schemars(rename = "ChatModelIn")] ModelIn {
    pub session: String,
    /// Claude Code's name for the model (`opus`, or a full id); none is the person's own default.
    pub model: Option<String>,
    /// `low` to `max`; none is the person's own default.
    pub effort: Option<String>,
});
result!(#[schemars(rename = "ChatModelOut")] ModelOut {
    pub chat: ChatView,
    /// A turn was under way: it ends on the model it began with, and the next message runs on
    /// this one.
    pub after_turn: bool,
});
op!(Model, "chat.model", ModelIn => ModelOut,
    OpMeta::mutation(Scope::Global, 5, "Change the model and effort a chat runs on: its agent leaves once its turn is over, and the next message resumes the conversation on them")
        .actors(Actors::UserOnly).emits(&["chat.changed", "session.changed"]));

payload!(#[schemars(rename = "ChatAnswerIn")] AnswerIn {
    pub session: String,
    /// The `ask` event's `id`. Only an ask whose `source` is `agent`: a `guardrail` one is
    /// answered with `guardrail.confirm` or `guardrail.reject`.
    pub ask: String,
    pub allow: bool,
    /// With a no: what the agent is told, so it can do something else.
    pub reason: Option<String>,
});
op!(Answer, "chat.answer", AnswerIn => crate::Empty,
    OpMeta::mutation(Scope::Global, 5, "Answer what an agent asked before a call: yes runs it, no hands the agent the reason")
        .actors(Actors::UserOnly).emits(&["chat.event"]));

/// How far a step of a plan is.
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq, ::serde::Serialize, ::serde::Deserialize, ::schemars::JsonSchema)]
#[serde(rename_all = "snake_case")]
pub enum StepState {
    #[default]
    Todo,
    Doing,
    Done,
}

/// One step of a chat's plan.
#[derive(Debug, Clone, Default, PartialEq, ::serde::Serialize, ::serde::Deserialize, ::schemars::JsonSchema)]
#[serde(deny_unknown_fields)]
#[schemars(rename = "ChatPlanStep")]
pub struct Step {
    /// What the step does, in a line.
    pub text: String,
    /// The files it touches, from the folder's root. Others keep off them until it is done.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub files: Vec<String>,
    /// `todo` when left out.
    #[serde(default)]
    pub state: StepState,
    /// The chat that does this step, once `chat.split` gave it one: Relay's to write, and the
    /// step's state with it.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub chat: Option<String>,
}

payload!(#[schemars(rename = "ChatPlanIn")] PlanIn {
    /// The whole plan, in order: it takes the place of the one before. At most 60 steps.
    pub steps: Vec<Step>,
});
result!(#[schemars(rename = "ChatPlanHeld")] Held {
    pub file: String,
    /// The session whose plan or claim already names it.
    pub by: String,
});
result!(#[schemars(rename = "ChatPlanOut")] PlanOut {
    pub steps: Vec<Step>,
    /// Files of this plan that someone working in the project already holds. Empty is the
    /// quiet, expected case; otherwise settle it with them before touching those files.
    pub held: Vec<Held>,
});
op!(Plan, "chat.plan", PlanIn => PlanOut,
    OpMeta::mutation(Scope::Session, 5, "Write this chat's plan: its steps in order, each with the files it touches and how far it is. The files of steps not done become what the chat holds, and the step under way what it is said to be doing")
        .actors(Actors::AgentOnly).emits(&["chat.plan.changed", "overlap.changed", "session.changed"]));

/// One part of a job split over chats.
#[derive(Debug, Clone, Default, PartialEq, ::serde::Serialize, ::serde::Deserialize, ::schemars::JsonSchema)]
#[serde(deny_unknown_fields)]
#[schemars(rename = "ChatSplitPart")]
pub struct Part {
    /// What the part does, in a line: its chat's name.
    pub text: String,
    /// What its chat has to know, which has not read this one: the goal, what is decided, how to
    /// check it.
    pub brief: String,
    /// Every file or folder it changes, from the folder's root, new ones too.
    pub files: Vec<String>,
    /// The parts it starts after, from 1: its checkout begins with their work.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub after: Vec<u32>,
}

payload!(#[schemars(rename = "ChatSplitIn")] SplitIn {
    /// Two to eight, each after the ones it needs.
    pub parts: Vec<Part>,
});
result!(#[schemars(rename = "ChatSplitOut")] SplitOut {
    /// The question the person answers before any chat starts.
    pub ask_id: Id,
    /// What to look at before the chats start: files of the parts that someone else holds, and
    /// those that are not there, so new or a slip.
    pub notes: Vec<String>,
    /// What happens next.
    pub next: String,
});
op!(Split, "chat.split", SplitIn => SplitOut,
    OpMeta::mutation(Scope::Session, 5, "Split this chat's job into parts that share no file, each done by a chat of its own once the person agrees. Relay starts them, in order, joins their work and tells this chat once, when all are done. Called again before the answer, it takes the place of the first")
        .actors(Actors::AgentOnly).emits(&["ask.changed", "notify.new", "notify.changed"]));

result!(#[schemars(rename = "ChatPlanGetOut")] PlanGetOut {
    pub steps: Vec<Step>,
    /// When it was last written; none when the chat never wrote one.
    pub updated_at: Option<String>,
});
op!(PlanGet, "chat.plan.get", SessionIn => PlanGetOut,
    OpMeta::query(Scope::Global, 5, "A chat's plan as its agent last wrote it"));

payload!(#[schemars(rename = "ChatShowIn")] ShowIn {
    /// A file of the chat's folder to open, from the folder's root.
    pub file: Option<String>,
    /// A file of the chat's folder whose changes to open, from the folder's root.
    pub change: Option<String>,
    /// A design of the chat's project to open.
    pub design_id: Option<Id>,
    /// With `design_id`: the layer to go to, an artboard or anything in one.
    #[schemars(length(min = 1, max = 64))]
    pub layer: Option<String>,
});
result!(#[schemars(rename = "ChatShowOut")] ShowOut {
    /// What was sent to the window: `file`, `change` or `design`.
    pub what: String,
    /// The file, from the folder's root, for `file` and `change`.
    pub path: Option<String>,
    pub design_id: Option<Id>,
    pub layer: Option<String>,
    /// Where the person sees it, in words: Relay cannot see their screen.
    pub shown: String,
});
op!(Show, "chat.show", ShowIn => ShowOut,
    OpMeta::mutation(Scope::Session, 5, "Open a file, a file's changes or a design in the panel beside the calling chat, for the person to look at").actors(Actors::AgentOnly).emits(&["chat.show"]));

op!(Start, "chat.start", SessionIn => Empty,
    OpMeta::mutation(Scope::Global, 8, "Relay's own: start the agent of a chat whose model on this PC has just loaded, and hand it the words that waited (chat.write does the waiting)").actors(Actors::UserOnly).emits(&["chat.changed", "session.changed"]));
entries!(List, Get, Tally, Write, Start, Stop, Rename, Model, Answer, Plan, Split, PlanGet, Show);

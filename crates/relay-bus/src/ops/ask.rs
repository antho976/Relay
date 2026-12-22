//! `ask.*` — what an agent needs from the person (D171): a yes, a choice, a look at a clip. It
//! waits in one list with everything else that waits for them, and the answer goes back to the
//! session that asked, waking it. Every role may ask; only the person answers.

use crate::op;
use crate::registry::{Actors, OpMeta, Scope};
use crate::types::{Hold, Id, Ts};
use serde::{Deserialize, Serialize};

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "snake_case")]
#[schemars(rename = "AskKind")]
pub enum Kind {
    /// Yes or no, or one of `options`.
    Question,
    /// Look at one clip, picture or sound and leave notes on it.
    Review,
    /// Choose one of several versions.
    Pick,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "snake_case")]
#[schemars(rename = "AskState")]
pub enum State {
    Open,
    Answered,
    /// Taken back by the session that asked, or closed by the person without an answer.
    Withdrawn,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize, schemars::JsonSchema)]
#[serde(rename_all = "snake_case")]
#[schemars(rename = "AskMedia")]
pub enum Media {
    Video,
    Picture,
    Sound,
}

result!(#[schemars(rename = "AskClip")] Clip {
    /// The file to show: Relay's own copy, so the agent may go on writing to its file. The file
    /// itself when it is too large to copy.
    pub path: String,
    /// Where the agent had it.
    pub source: String,
    pub label: Option<String>,
    pub media: Media,
    pub width: u32,
    pub height: u32,
    pub seconds: f64,
    pub fps: f64,
    /// A small picture of it.
    pub poster: Option<String>,
});

result!(#[schemars(rename = "AskPicture")] Picture {
    pub path: String,
    /// The moment it shows, in ms. Absent for a note on a picture.
    pub at_ms: Option<f64>,
    /// The person's drawing is on it.
    pub drawn: bool,
});

result!(#[schemars(rename = "AskNote")] Note {
    pub text: String,
    /// Absent for a note about the whole clip.
    pub at_ms: Option<f64>,
    pub frame: Option<u64>,
    /// Where on the picture, as shares of its width and height.
    pub spot: Option<[f64; 2]>,
    /// What the person drew: strokes of points, as shares of the width and height.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub strokes: Vec<Vec<[f64; 2]>>,
    /// The moment itself (with the drawing), and half a second before and after it: files to open.
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub pictures: Vec<Picture>,
});

result!(#[schemars(rename = "AskAnswer")] Answer {
    /// Yes or no to a question; true for a clip that looks good, false for a pick of none.
    pub yes: Option<bool>,
    /// The option or version chosen, from 1.
    pub choice: Option<u32>,
    /// Its words.
    pub chosen: Option<String>,
    /// What the person added.
    pub note: Option<String>,
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub notes: Vec<Note>,
});

result!(#[schemars(rename = "Ask")] Ask {
    pub id: Id,
    pub project_id: Id,
    pub session: String,
    pub kind: Kind,
    /// The question, or the clip's name.
    pub title: String,
    pub detail: Option<String>,
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub options: Vec<String>,
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub clips: Vec<Clip>,
    pub state: State,
    pub answer: Option<Answer>,
    pub created_at: Ts,
    pub answered_at: Option<Ts>,
});

const EMITS: &[&str] = &["ask.changed", "notify.new"];

payload!(#[schemars(rename = "AskQuestionIn")] QuestionIn {
    /// What you want to know, in one sentence the person can answer without your terminal.
    pub question: String,
    /// What it is about and what happens on yes, if the question does not say it.
    pub detail: Option<String>,
    /// Two to six answers to choose from. Without them it is yes or no.
    pub options: Option<Vec<String>>,
});
op!(Question, "ask.question", QuestionIn => Ask,
    OpMeta::mutation(Scope::Global, 10, "Ask the person something and go on working: it waits in their list and the answer comes to you, waking you. Yes or no, or give options")
        .actors(Actors::AgentOnly).emits(EMITS));

payload!(#[schemars(rename = "AskReviewIn")] ReviewIn {
    /// The file: absolute, or from your worktree. Video, picture or sound.
    pub path: String,
    /// What it is, in a few words. Default: the question, else the file's name.
    pub title: Option<String>,
    /// What to look at.
    pub question: Option<String>,
    /// What it is about, if the question does not say it.
    pub detail: Option<String>,
});
op!(Review, "ask.review", ReviewIn => Ask,
    OpMeta::mutation(Scope::Global, 10, "Have the person look at a video, picture or sound: they pause, write and draw on it, and you get each note with its time and pictures of the moment")
        .actors(Actors::AgentOnly).emits(EMITS));

payload!(#[schemars(rename = "AskVersion")] Version {
    pub path: String,
    /// What is different about it, in a few words.
    pub label: Option<String>,
});
payload!(#[schemars(rename = "AskPickIn")] PickIn {
    pub question: String,
    pub detail: Option<String>,
    /// Two to six files of one kind. Videos play together, at the same moment.
    pub versions: Vec<Version>,
});
op!(Pick, "ask.pick", PickIn => Ask,
    OpMeta::mutation(Scope::Global, 10, "Have the person choose one of several versions of a video, picture or sound, side by side")
        .actors(Actors::AgentOnly).emits(EMITS));

payload!(#[schemars(rename = "AskGetIn")] GetIn { pub ask_id: Id });
op!(Get, "ask.get", GetIn => Ask, OpMeta::query(Scope::Global, 10, "One question to the person, and their answer"));

payload!(#[schemars(rename = "AskListIn")] ListIn {
    pub project_id: Option<Id>,
    pub session: Option<String>,
    /// Default true.
    pub open_only: Option<bool>,
    /// Newest first; default 50, at most 200.
    pub limit: Option<u32>,
});
result!(#[schemars(rename = "AskListOut")] ListOut { pub asks: Vec<Ask> });
op!(List, "ask.list", ListIn => ListOut, OpMeta::query(Scope::Global, 10, "Questions to the person, open ones by default"));

payload!(#[schemars(rename = "AskWithdrawIn")] WithdrawIn { pub ask_id: Id });
op!(Withdraw, "ask.withdraw", WithdrawIn => Ask,
    OpMeta::mutation(Scope::Global, 10, "Take back a question you no longer need answered (the person may close any)").emits(&["ask.changed", "mailbox.new"]));

payload!(#[schemars(rename = "AskNoteIn")] NoteIn {
    pub text: String,
    pub at_ms: Option<f64>,
    pub spot: Option<[f64; 2]>,
    #[serde(default)]
    pub strokes: Vec<Vec<[f64; 2]>>,
});
payload!(#[schemars(rename = "AskAnswerIn")] AnswerIn {
    pub ask_id: Id,
    pub yes: Option<bool>,
    /// From 1.
    pub choice: Option<u32>,
    pub note: Option<String>,
    #[serde(default)]
    pub notes: Vec<NoteIn>,
});
op!(AnswerOp, "ask.answer", AnswerIn => Ask,
    OpMeta::mutation(Scope::Global, 10, "Answer a session's question: it is told at once").actors(Actors::UserOnly).emits(&["ask.changed", "ask.answered", "mailbox.new", "session.changed"]));

result!(#[schemars(rename = "AskTerminal")] Terminal {
    pub session: String,
    pub project_id: Id,
    pub since: Ts,
});
result!(#[schemars(rename = "AskWaitingOut")] WaitingOut {
    /// Open questions, oldest first.
    pub asks: Vec<Ask>,
    /// Guardrail requests and held actions, oldest first.
    pub holds: Vec<Hold>,
    /// Sessions stopped at a dialog in their own terminal: only there can they be answered.
    pub terminals: Vec<Terminal>,
});
op!(Waiting, "ask.waiting", crate::Empty => WaitingOut,
    OpMeta::query(Scope::Global, 10, "Everything that waits for the person, in every project").actors(Actors::UserOnly));

entries!(Question, Review, Pick, Get, List, Withdraw, AnswerOp, Waiting);

//! `past.*` — what past chats came to: each turn's question, report, files, commits and failures,
//! kept when the chat itself is gone (docs/engine/PAST.md). An agent searches its own project's.

use crate::op;
use crate::registry::{OpMeta, Scope};
use crate::types::{Id, Ts};

payload!(#[schemars(rename = "PastSearchIn")] SearchIn {
    /// What to find, in words: the fault, the feature, a file, an error's text.
    pub query: String,
    /// Only this project's. An agent is always given its own project's.
    pub project_id: Option<Id>,
    /// At most this many, best first: 5 when left out, at most 20.
    pub limit: Option<u32>,
});
result!(#[schemars(rename = "PastHit")] Hit {
    /// What `past.get` takes.
    pub id: Id,
    pub project_id: Id,
    /// When the turn ended.
    pub at: Ts,
    /// The chat, by its session's name and by its title; it may be closed since.
    pub session: String,
    pub title: String,
    pub branch: String,
    /// The start of what it was asked.
    pub asked: String,
    /// What the agent reported, around the words found.
    pub said: String,
    /// Files it changed, from the folder's root.
    pub files: Vec<String>,
    /// Its commits, each `sha subject`.
    pub commits: Vec<String>,
});
result!(#[schemars(rename = "PastSearchOut")] SearchOut {
    pub hits: Vec<Hit>,
    /// Turns there were to search.
    pub kept: i64,
});
op!(Search, "past.search", SearchIn => SearchOut,
    OpMeta::query(Scope::Global, 12, "Find how something was done in past chats: what was asked, what came of it, the files and commits"));

payload!(#[schemars(rename = "PastGetIn")] GetIn { pub id: Id });
result!(#[schemars(rename = "PastTurn")] TurnOut {
    pub id: Id,
    pub project_id: Id,
    pub at: Ts,
    pub session: String,
    pub title: String,
    pub branch: String,
    pub asked: String,
    /// The agent's report as the turn ended.
    pub said: String,
    /// What it said while it worked.
    pub along: String,
    pub files: Vec<String>,
    pub commits: Vec<String>,
    /// Calls that failed, each with the line that says why.
    pub failed: Vec<String>,
    /// Commands that worked.
    pub ran: Vec<String>,
});
op!(Get, "past.get", GetIn => TurnOut, OpMeta::query(Scope::Global, 12, "One past turn whole: the question, the report, files, commits, failures"));

entries!(Search, Get);

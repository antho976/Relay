//! `undo.*` — BUS.md §10.25.
use crate::registry::{OpMeta, Scope};
use crate::op;

payload!(#[schemars(rename = "UndoPointsIn")] PointsIn { pub session: String, /** Default 20, at most 100. */ pub limit: Option<u32> });
result!(#[schemars(rename = "UndoPoint")] Point {
    pub point: u32,
    /// `turn`, or `undo`: a going back, which can be undone as a turn can.
    pub kind: String,
    pub at: String,
    pub until: Option<String>,
    /// The first words of what started the turn.
    pub said: String,
    /// How many files it changed, and the first of them.
    pub files: u32,
    pub paths: Vec<String>,
    /// How many more changed while another session worked in the same folder: never undone.
    #[serde(default)]
    pub shared: u32,
});
result!(#[schemars(rename = "UndoPointsOut")] PointsOut { pub points: Vec<Point> });
op!(Points, "undo.points", PointsIn => PointsOut, OpMeta::query(Scope::Session, 5, "The turns that changed files, newest first: each can be gone back to before"));

payload!(#[schemars(rename = "UndoBackIn")] BackIn {
    pub session: String,
    /// The turn to go back to before.
    pub point: u32,
    /// Only these files, or folders; everything the turns since changed otherwise.
    pub paths: Option<Vec<String>>,
});
result!(#[schemars(rename = "UndoLeftOut")] LeftOut { pub path: String, pub why: String });
result!(#[schemars(rename = "UndoOut")] UndoOut {
    pub point: u32,
    pub said: String,
    /// The files put back as they were, and which of them also changed since and kept that.
    pub files: Vec<String>,
    pub merged: Vec<String>,
    /// The files left as they are, and why.
    pub left: Vec<LeftOut>,
    /// The point that takes this back.
    pub undo: Option<u32>,
});
op!(Look, "undo.look", BackIn => UndoOut, OpMeta::query(Scope::Session, 5, "What undo.back would do, without doing it"));
op!(Back, "undo.back", BackIn => UndoOut,
    OpMeta::mutation(Scope::Session, 5, "Files as they were before a turn; what changed since by others stays, commits stay").emits(&["undo.done"]));

entries!(Points, Look, Back);

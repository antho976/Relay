//! The Changes tab: what this chat's work changed, whether it is committed and pushed, and each
//! file's diff. "This chat" is `git.work`: the commits made in the chat's checkout that its
//! history still holds, and its uncommitted edits, so a push or a rebase does not empty it.
//! A hunk of a file changed in place is taken back from the key beside it: the file is written
//! (`file.write`, through the guardrails) with that hunk's old lines, only if it is still what was
//! read, and it can be put back until another file is picked.
use crate::icons::icon;
use crate::kinds;
use crate::link::{Link, Refused};
use crate::theme::*;
use gpui::{AnyElement, Context, Div, ElementId, Entity, FontWeight, SharedString, Stateful, Task, UniformListScrollHandle, Window, div, prelude::*, px, relative, rgb, uniform_list};
use gpui_component::diff::{Diff, DiffFile, DiffGutterMarker, DiffHunkSeparator, DiffLinePosition, DiffSide, DiffState};
use gpui_component::scroll::ScrollableElement as _;
use relay_bus::ops::chat::ChatView;
use relay_bus::ops::git::WorkOut;
use relay_bus::types::{Commit, DiffFile as Changed};
use relay_client::git_view::{hunk_header, hunk_starts, undo_hunk};
use serde_json::{Value, json};
use std::collections::{BTreeMap, HashSet};
use std::hash::{DefaultHasher, Hash, Hasher};
use std::ops::Range;
use std::sync::Arc;
use std::time::Duration;

#[derive(Clone, Copy, PartialEq)]
enum Which {
    Chat,
    Dirty,
    History,
}

pub struct Changes {
    link: Arc<Link>,
    project: i64,
    worktree: Option<String>,
    since: String,
    session: String,
    work: Option<Arc<WorkOut>>,
    error: Option<String>,
    which: Which,
    folded: HashSet<String>,
    /// The list beside the diff, a row each, laid out when what it lists changes and drawn only
    /// where it shows: 300 files drawn whole were most of what scrolling the diff cost.
    rows: Vec<Row>,
    scroll: UniformListScrollHandle,
    picked: Option<String>,
    diff: Entity<DiffState>,
    /// Why the picked file has no lines to show.
    note: Option<SharedString>,
    /// Counts the diffs asked for, so a late answer for another file is dropped.
    asked: u64,
    history: Option<Vec<Commit>>,
    reading: bool,
    /// It changed again while being read, or while another tab was shown.
    stale: bool,
    soon: Option<Task<()>>,
    /// A file asked for before the list was read.
    wanted: Option<String>,
    /// What the diff in view was read from, to leave it alone when a read brings the same.
    shown: Option<Shown>,
    /// The two sides of the file in view, when a hunk of it can be taken back.
    sides: Option<Arc<Sides>>,
    /// Why the file in view has no keys to take a hunk back, when it is not plain.
    bare: Option<&'static str>,
    /// The last hunk taken back, until it is put back or another file is picked.
    taken: Option<Taken>,
    /// Why a hunk was not taken back, or not put back.
    said: Option<SharedString>,
    writing: bool,
    /// A write landed and the file is read again: until it is, its keys are of the text before.
    held: bool,
    /// When the tab was made, until its list is first drawn: with `V5_TIMES` set, how long that
    /// took is said on standard error.
    made: Option<std::time::Instant>,
}

/// One row of the list beside the diff.
enum Row {
    Folder(String),
    /// A file, by its place in `work.files`, and whether it is under a folder's row.
    File(usize, bool),
    Nothing(&'static str),
    Blank,
    Commits,
    Commit(usize),
}

#[derive(PartialEq)]
struct Shown {
    path: String,
    /// Of both sides and the file's kind.
    of: u64,
}

/// A file changed in place, as its diff read it: the base's text and the folder's.
struct Sides {
    path: String,
    old: String,
    new: String,
    hunks: Vec<Hunk>,
}

struct Hunk {
    header: String,
    /// Its first line in the folder's text, zero-based: the order they stand in.
    at: usize,
    key: DiffGutterMarker,
}

/// The most hunks a window shows at once, with room: each takes a row and the line between two,
/// and a screen is some hundred rows. Only those near the view are handed to the diff, which
/// sorts what it is handed on every frame.
const NEAR: usize = 256;

impl Sides {
    /// The hunks that can be in view when `top` is the first line that is.
    fn near(&self, top: usize) -> Range<usize> {
        let from = self.hunks.partition_point(|hunk| hunk.at < top).saturating_sub(2);
        from..(from + NEAR).min(self.hunks.len())
    }

    /// The first changed line of the hunk at `line`, or of the next one, or of the last.
    fn nearest(&self, line: usize) -> Option<DiffLinePosition> {
        let next = self.hunks.partition_point(|hunk| hunk.at + 1 < line);
        self.hunks.get(next).or(self.hunks.last()).map(|hunk| hunk.key.position().clone())
    }
}

struct Taken {
    path: String,
    before: String,
    /// The hash of what was written in its place: it is put back only over that.
    written: String,
}

/// What a write did.
enum Wrote {
    /// A hunk was taken back: it can be put back.
    Taken(Taken),
    /// The hunk taken back was put back.
    Back,
    /// Nothing: the hunk could not be taken back from the text read.
    Nothing,
}

/// What reading one file's diff brought.
enum Read {
    /// What is in view already.
    Same,
    /// Its lines, what they were read from, the sides a hunk is taken back from, and why there
    /// are none when it is a file changed in place.
    Diff(Vec<DiffFile>, Shown, Option<Sides>, Option<&'static str>),
    NoLines,
}

/// Why a file changed in place whose text is not all UTF-8 has no keys: the engine reads it with
/// stand-ins for what is not, which would be written back, and `file.write` refuses a file that
/// is not the text it was read as.
const NOT_PLAIN: &str = "This file is not all UTF-8 text, so its changes are not taken back here: a terminal can.";

fn sha256(text: &str) -> String {
    use sha2::{Digest, Sha256};
    Sha256::digest(text.as_bytes()).iter().map(|byte| format!("{byte:02x}")).collect()
}

/// How long ago `at` was, as short as a column allows.
pub fn ago(at: &str) -> String {
    let now = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |d| d.as_millis() as i64);
    let minutes = relay_chat::millis(at).map_or(0, |then| (now - then).max(0) / 60_000);
    match minutes {
        0 => "now".into(),
        1..60 => format!("{minutes} m"),
        60..1440 => format!("{} h", minutes / 60),
        _ => format!("{} d", minutes / 1440),
    }
}

/// A patch of one file, as the diff view reads it, from the engine's hunks.
fn patch(file: &Changed, hunks: &str) -> String {
    let old = file.old_path.as_deref().unwrap_or(&file.path);
    let (added, deleted) = (matches!(file.status.as_str(), "A" | "?"), file.status == "D");
    let mut out = format!("diff --git a/{old} b/{}\n", file.path);
    if added {
        out.push_str("new file mode 100644\n");
    }
    if deleted {
        out.push_str("deleted file mode 100644\n");
    }
    out.push_str(&if added { "--- /dev/null\n".to_string() } else { format!("--- a/{old}\n") });
    out.push_str(&if deleted { "+++ /dev/null\n".to_string() } else { format!("+++ b/{}\n", file.path) });
    out.push_str(hunks);
    out
}

/// `git.diff.file`'s answer as the diff view takes it; `Same` when both sides are what `seen` was
/// of. `dirty`: against the last commit, where the file's letter (said against where the chat
/// started) does not hold, so it is taken from the sides: a file committed and changed again is
/// no new file there. Read off the window's thread.
fn read_diff(file: &Changed, mut out: Value, seen: Option<u64>, dirty: bool) -> Read {
    let mut side = |key: &str| match out[key].take() {
        Value::String(text) => text,
        _ => String::new(),
    };
    let (old, new) = (side("old"), side("new"));
    let against_head;
    let file = if dirty {
        let status = match (old.is_empty(), new.is_empty()) {
            (true, false) => "A",
            (false, true) => "D",
            _ => "M",
        };
        against_head = Changed { old_path: None, status: status.to_string(), ..file.clone() };
        &against_head
    } else {
        file
    };
    let mut hash = DefaultHasher::new();
    (&file.path, &file.old_path, &file.status, &old, &new).hash(&mut hash);
    let shown = Shown { path: file.path.clone(), of: hash.finish() };
    if seen == Some(shown.of) {
        return Read::Same;
    }
    let hunks: String = out["hunks"].as_array().into_iter().flatten().filter_map(|hunk| hunk["text"].as_str()).collect();
    let Some(files) = (!hunks.is_empty()).then(|| DiffFile::parse(&patch(file, &hunks)).ok()).flatten() else { return Read::NoLines };
    // An added or deleted file has no lines of its own to keep: it is taken back whole, in a
    // terminal or by the chat. One the base has no side of is such a file, whatever its letter:
    // a hunk taken back from nothing would empty it.
    let in_place = matches!(file.status.as_str(), "M" | "R") && !file.binary && !old.is_empty();
    let plain = !old.contains('\u{FFFD}') && !new.contains('\u{FFFD}');
    let bare = (in_place && !plain).then_some(NOT_PLAIN);
    let sides = files.first().filter(|_| in_place && plain).map(|shown| Sides {
        path: file.path.clone(),
        hunks: hunk_starts(&hunks).into_iter().enumerate().map(|(nth, start)| {
            let at = DiffLinePosition::new(shown.path().clone(), if start.added { DiffSide::Modified } else { DiffSide::Original }, start.line);
            Hunk { at: hunk_header(&start.header).map_or(0, |header| header.2), header: start.header, key: DiffGutterMarker::new(("take-back", nth), at).with_label("Take this change back") }
        }).collect(),
        old, new,
    });
    Read::Diff(files, shown, sides, bare)
}

fn split(path: &str) -> (&str, &str) {
    path.rsplit_once('/').unwrap_or(("", path))
}

/// A file's row in a tree: Changes and Files draw the same one.
pub fn file_row(id: impl Into<gpui::ElementId>, path: &str, on: bool, indent: f32) -> Stateful<Div> {
    let (glyph, color) = kinds::of(path);
    div().id(id).w_full().h(px(26.)).pl(px(indent)).pr(px(8.)).flex().flex_none().items_center().gap(px(7.)).rounded(px(6.)).cursor_pointer()
        .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
        .text_size(px(13.)).text_color(rgb(if on { INK } else { 0xCFCFCF }))
        .when(on, |row| row.bg(rgb(SELECTED)))
        .when(!on, |row| row.hover(|s| s.bg(rgb(HOVER))))
        .child(icon(glyph, 15, color))
        .child(div().flex_1().min_w_0().truncate().child(SharedString::from(split(path).1.to_string())))
}

/// Lines added and taken away, as figures.
fn counts(added: i64, removed: i64) -> Div {
    div().flex().flex_none().gap(px(8.)).font_family(MONO).text_size(px(11.5))
        .children((added > 0).then(|| div().text_color(rgb(LIVE)).child(SharedString::from(format!("+{added}")))))
        .children((removed > 0).then(|| div().text_color(rgb(HELD)).child(SharedString::from(format!("\u{2212}{removed}")))))
}

impl Changes {
    /// The tab, from what the chat changed (`git.work`) when the panel read it a moment ago to
    /// choose its tab, else read now. `more`: that is what it had when it was last looked at, and
    /// the panel brings what it has now (`brought`).
    pub fn new(link: Arc<Link>, chat: &ChatView, work: Option<Arc<WorkOut>>, more: bool, cx: &mut Context<Self>) -> Self {
        let diff = cx.new(|cx| DiffState::new(Vec::new(), cx));
        let mut changes = Changes {
            link, project: chat.project_id, worktree: Some(chat.worktree.clone()).filter(|root| !root.is_empty()), since: chat.started_at.clone(), session: chat.session.clone(),
            work: None, error: None, which: Which::Chat, folded: HashSet::new(), rows: Vec::new(), scroll: UniformListScrollHandle::new(), picked: None, diff, note: None, asked: 0, history: None,
            reading: false, stale: false, soon: None, wanted: None, shown: None, sides: None, bare: None, taken: None, said: None, writing: false, held: false,
            made: std::env::var_os("V5_TIMES").map(|_| std::time::Instant::now()),
        };
        match work {
            Some(work) => {
                changes.got(Ok(work), cx);
                changes.reading = more;
            }
            None => changes.read(cx),
        }
        changes
    }

    /// What the chat changed, as the panel read it while this showed what it had before; none
    /// when it could not, and it is read here.
    pub fn brought(&mut self, work: Option<Arc<WorkOut>>, cx: &mut Context<Self>) {
        self.reading = false;
        match work {
            // As it was: the diff in view was read when this was made, so it stands too.
            Some(work) if self.work.as_ref() == Some(&work) && !self.stale && self.wanted.is_none() => {}
            Some(work) => self.got(Ok(work), cx),
            None => self.read(cx),
        }
    }

    fn place(&self) -> Value {
        match &self.worktree {
            Some(root) => json!({"project_id": self.project, "worktree": root}),
            None => json!({"project_id": self.project}),
        }
    }

    /// Something changed in the folder. It is read again a moment after it is next drawn: at
    /// once when in view, so a run of saves is one read, and otherwise when its tab is shown.
    pub fn changed(&mut self, cx: &mut Context<Self>) {
        self.stale = true;
        cx.notify();
    }

    fn read(&mut self, cx: &mut Context<Self>) {
        if self.reading {
            return;
        }
        (self.reading, self.stale) = (true, false);
        let (link, mut ask) = (self.link.clone(), self.place());
        ask["since"] = json!(self.since);
        if self.which == Which::History {
            self.read_history(cx);
        }
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move {
                link.call("git.work", ask).and_then(|value| {
                    serde_json::from_value(value).map(Arc::new).map_err(|error| Refused { code: String::new(), message: error.to_string(), hint: None })
                })
            }).await;
            this.update(cx, |changes, cx| changes.got(got, cx)).ok();
        }).detach();
    }

    /// The project's last commits, for History, beside what the chat changed.
    fn read_history(&mut self, cx: &mut Context<Self>) {
        let (link, mut ask) = (self.link.clone(), self.place());
        ask["limit"] = json!(100);
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call("git.log", ask).ok().and_then(|mut log| serde_json::from_value(log["commits"].take()).ok()) }).await;
            this.update(cx, |changes, cx| {
                if got.is_some() {
                    changes.history = got;
                    cx.notify();
                }
            }).ok();
        }).detach();
    }

    fn got(&mut self, work: Result<Arc<WorkOut>, Refused>, cx: &mut Context<Self>) {
        self.reading = false;
        match work {
            Ok(work) => {
                crate::panel::learn(&self.session, &work, cx);
                (self.work, self.error) = (Some(work), None);
            }
            Err(refused) => self.error = Some(refused.words()),
        }
        self.lay();
        // The file in view stays in view while it is still listed; otherwise the first is.
        let listed: Vec<String> = self.listed().iter().map(|file| file.path.clone()).collect();
        if !self.picked.as_ref().is_some_and(|path| listed.contains(path)) {
            self.picked = listed.first().cloned();
        }
        // History shows none: the diff is read when a list of files is in view again.
        if self.which != Which::History {
            self.load(cx);
        }
        if self.stale {
            self.read(cx);
        }
        // What the agent asked to show, once a read made after it lands: one listed then is shown.
        if !self.reading && let Some(path) = self.wanted.take() && self.work.as_ref().is_some_and(|work| work.files.iter().any(|file| file.path == path)) {
            self.show_listed(path, cx);
        }
        cx.notify();
    }

    /// Shows one file's changes, as the chat's agent asked: in what the chat changed when it is
    /// there, else in what is not committed. One that is in neither list changes nothing.
    pub fn show(&mut self, path: String, cx: &mut Context<Self>) {
        let path = path.strip_prefix("./").map_or(path.clone(), str::to_string);
        let listed = self.work.as_ref().is_some_and(|work| work.files.iter().any(|file| file.path == path));
        // Not read yet, or read before the agent changed it: shown when a read made now lands.
        if !listed || self.stale || self.reading {
            self.wanted = Some(path);
            if !self.reading {
                self.read(cx);
            }
            return;
        }
        self.show_listed(path, cx);
    }

    fn show_listed(&mut self, path: String, cx: &mut Context<Self>) {
        self.which = Which::Chat;
        self.lay();
        self.look(path, cx);
    }

    /// The person's pick, or the agent's: what was said of the file before it goes.
    fn look(&mut self, path: String, cx: &mut Context<Self>) {
        (self.taken, self.said) = (None, None);
        self.picked = Some(path);
        self.load(cx);
        cx.notify();
    }

    /// Lays out the list beside the diff: the files in view under the folder each is in, then the
    /// chat's commits.
    fn lay(&mut self) {
        self.rows.clear();
        let Some(work) = &self.work else { return };
        let mut folders: BTreeMap<&str, Vec<usize>> = BTreeMap::new();
        let dirty: HashSet<&String> = work.dirty.iter().collect();
        for (at, file) in work.files.iter().enumerate().filter(|(_, file)| self.which != Which::Dirty || dirty.contains(&file.path)) {
            folders.entry(split(&file.path).0).or_default().push(at);
        }
        if folders.is_empty() {
            self.rows.push(Row::Nothing(if self.which == Which::Dirty { "Everything here is committed." } else { "Nothing changed in this chat yet." }));
        }
        for (folder, files) in folders {
            if !folder.is_empty() {
                self.rows.push(Row::Folder(folder.to_string()));
            }
            if !self.folded.contains(folder) {
                self.rows.extend(files.into_iter().map(|at| Row::File(at, !folder.is_empty())));
            }
        }
        if self.which == Which::Chat {
            self.rows.extend([Row::Blank, Row::Commits]);
            if work.commits.is_empty() {
                self.rows.push(Row::Nothing("None yet."));
            }
            self.rows.extend((0..work.commits.len()).map(Row::Commit));
        }
    }

    /// The files of the list in view.
    fn listed(&self) -> Vec<&Changed> {
        let Some(work) = &self.work else { return Vec::new() };
        if self.which != Which::Dirty {
            return work.files.iter().collect();
        }
        let dirty: HashSet<&String> = work.dirty.iter().collect();
        work.files.iter().filter(|file| dirty.contains(&file.path)).collect()
    }

    fn pick(&mut self, which: Which, cx: &mut Context<Self>) {
        self.which = which;
        self.lay();
        if which == Which::History {
            self.read_history(cx);
        } else {
            let listed: Vec<String> = self.listed().iter().map(|file| file.path.clone()).collect();
            if !self.picked.as_ref().is_some_and(|path| listed.contains(path)) {
                self.picked = listed.first().cloned();
            }
            self.load(cx);
        }
        cx.notify();
    }

    /// Reads the picked file's diff: against where the chat started, or for what is not
    /// committed against the last commit.
    fn load(&mut self, cx: &mut Context<Self>) {
        self.asked += 1;
        let asked = self.asked;
        let file = self.picked.as_ref().and_then(|path| self.work.as_ref()?.files.iter().find(|file| &file.path == path)).cloned();
        let Some(file) = file else {
            (self.note, self.shown, self.sides, self.bare, self.held) = (None, None, None, None, false);
            self.diff.update(cx, |diff, cx| diff.set_files(Vec::new(), cx));
            return;
        };
        let (link, mut ask) = (self.link.clone(), self.place());
        ask["path"] = json!(file.path);
        // What is not committed is against the last commit, which holds the file under its name
        // now once a rename was committed: the name it had where the chat started is the base's.
        let dirty = self.which == Which::Dirty;
        if let Some(old) = file.old_path.as_ref().filter(|_| !dirty) {
            ask["old_path"] = json!(old);
        }
        if let Some(base) = self.work.as_ref().and_then(|work| work.base.as_ref()).filter(|_| !dirty) {
            ask["base"] = json!(base);
        }
        let seen = self.shown.as_ref().map(|shown| shown.of);
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call("git.diff.file", ask).map(|out| read_diff(&file, out, seen, dirty)) }).await;
            this.update(cx, |changes, cx| {
                if changes.asked != asked {
                    return;
                }
                // The file is as it is now: its keys are its own again.
                changes.held = false;
                let (files, note) = match got {
                    // A chat that saves another file has this one read again: its lines, the
                    // place they are scrolled to and what is selected in them stay.
                    Ok(Read::Same) => return,
                    Ok(Read::Diff(files, shown, sides, bare)) => {
                        let place = changes.shown.as_ref().filter(|held| held.path == shown.path).and_then(|_| changes.diff.read(cx).top_visible_line(DiffSide::Modified));
                        (changes.shown, changes.sides, changes.bare) = (Some(shown), sides.map(Arc::new), bare);
                        changes.note = None;
                        changes.diff.update(cx, |diff, cx| {
                            diff.set_files(files, cx);
                            // Where it was read to; its line may have gone with the hunk taken back,
                            // and then the hunk nearest to it.
                            if let Some(place) = place.filter(|place| place.line() > 1) {
                                let at = if diff.has_line(&place) { Some(place) } else { changes.sides.as_ref().and_then(|sides| sides.nearest(place.line())) };
                                if let Some(at) = at {
                                    diff.scroll_to_line(at, cx);
                                }
                            }
                        });
                        return cx.notify();
                    }
                    Ok(Read::NoLines) => (Vec::new(), "No lines differ.".into()),
                    Err(refused) => (Vec::new(), refused.message.into()),
                };
                (changes.note, changes.shown, changes.sides, changes.bare) = (Some(note), None, None, None);
                changes.diff.update(cx, |diff, cx| diff.set_files(files, cx));
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Takes one hunk of the file in view back to the base's lines. `drawn` is the read its key
    /// was drawn from: a click lands on the last frame painted, and a read that came since may
    /// hold other hunks at those places.
    fn take_back(&mut self, nth: usize, drawn: &Arc<Sides>, cx: &mut Context<Self>) {
        if self.held {
            return;
        }
        let Some(sides) = self.sides.clone().filter(|sides| Arc::ptr_eq(sides, drawn) && nth < sides.hunks.len()) else { return };
        self.write(cx, move |link, mut ask| {
            let Some(text) = undo_hunk(&sides.old, &sides.new, &sides.hunks[nth].header) else { return Ok(Wrote::Nothing) };
            ask["path"] = json!(sides.path);
            ask["expected_sha256"] = json!(sha256(&sides.new));
            let written = sha256(&text);
            ask["text"] = Value::String(text);
            link.call("file.write", ask).map(|_| Wrote::Taken(Taken { path: sides.path.clone(), before: sides.new.clone(), written }))
        });
    }

    /// Writes the hunk taken back as it was.
    fn put_back(&mut self, cx: &mut Context<Self>) {
        let Some(taken) = &self.taken else { return };
        let (path, before, text) = (taken.path.clone(), taken.written.clone(), taken.before.clone());
        self.write(cx, move |link, mut ask| {
            ask["path"] = json!(path);
            ask["expected_sha256"] = json!(before);
            ask["text"] = Value::String(text);
            link.call("file.write", ask).map(|_| Wrote::Back)
        });
    }

    /// Writes a file, only if it is still what was read: a chat that wrote it since keeps what it
    /// wrote. `work` runs off the window's thread, the hashing and the lines' swap with it.
    fn write(&mut self, cx: &mut Context<Self>, work: impl FnOnce(&Link, Value) -> Result<Wrote, Refused> + Send + 'static) {
        if self.writing {
            return;
        }
        self.writing = true;
        let (link, ask, picked) = (self.link.clone(), self.place(), self.picked.clone());
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move { work(&link, ask) }).await;
            this.update(cx, |changes, cx| {
                changes.writing = false;
                changes.held = matches!(got, Ok(Wrote::Taken(_) | Wrote::Back));
                match got {
                    // Its line stands above the lists, whatever file is picked now.
                    Ok(Wrote::Taken(taken)) => (changes.taken, changes.said) = (Some(taken), None),
                    Ok(Wrote::Back) => (changes.taken, changes.said) = (None, None),
                    Ok(Wrote::Nothing) => {}
                    // What is said is of the file it was done in, when that is still the one picked.
                    // Nothing was written: a hunk taken back before can still be put back.
                    Err(_) if changes.picked != picked => {}
                    Err(refused) if refused.code == "file.edit_conflict" => {
                        changes.said = Some("The file changed since it was read, so nothing was written. It is shown as it is now.".into());
                    }
                    Err(refused) => changes.said = Some(refused.words().into()),
                }
                // Read now, so a second hunk is taken back from the text as it is.
                changes.load(cx);
                changes.changed(cx);
            }).ok();
        }).detach();
    }

    /// The branch, where it goes, and how much changed.
    fn head(&self, work: &WorkOut) -> Div {
        let (added, removed) = work.files.iter().fold((0, 0), |sum, file| (sum.0 + file.added, sum.1 + file.removed));
        let files = match work.files.len() {
            1 => "1 file".to_string(),
            n => format!("{n} files"),
        };
        div().w_full().h(px(30.)).flex_none().flex().items_center().gap(px(8.)).px(px(16.)).font_family(MONO).text_size(px(12.))
            .child(icon("git-branch", 14, INK3))
            .child(div().min_w_0().truncate().text_color(rgb(INK)).child(SharedString::from(work.branch.clone())))
            .children(work.remote.as_ref().map(|remote| div().flex().flex_none().items_center().gap(px(8.)).text_color(rgb(INK2))
                .child(icon("arrow-right", 12, INK3))
                .child(SharedString::from(remote.split_once('/').map_or(remote.as_str(), |(_, branch)| branch).to_string()))))
            .child(div().flex_1())
            .child(div().flex_none().text_color(rgb(INK2)).child(SharedString::from(files)))
            .child(counts(added, removed))
    }

    /// Where the work stands: committed or not, pushed or not.
    fn chips(&self, work: &WorkOut) -> Option<Div> {
        if work.files.is_empty() && work.commits.is_empty() {
            return None;
        }
        let chip = |done: bool, words: String| {
            div().flex().flex_none().items_center().gap(px(6.)).text_size(px(12.)).text_color(rgb(INK2))
                .child(if done { icon("check", 13, LIVE).into_any_element() } else { div().size(px(6.)).mx(px(3.5)).flex_none().rounded_full().bg(rgb(WAIT)).into_any_element() })
                .child(SharedString::from(words))
        };
        let to = work.remote.as_ref().map(|remote| remote.split_once('/').map_or(remote.as_str(), |(_, branch)| branch));
        let committed = match work.dirty.len() {
            0 => chip(true, "Committed".into()),
            1 => chip(false, "1 file not committed".into()),
            n => chip(false, format!("{n} files not committed")),
        };
        let pushed = (!work.commits.is_empty()).then(|| match (work.unpushed, to) {
            (0, Some(to)) => chip(true, format!("Pushed to {to}")),
            (1, _) => chip(false, "1 commit not pushed".into()),
            (n, _) => chip(false, format!("{n} commits not pushed")),
        });
        Some(div().w_full().h(px(30.)).flex_none().flex().items_center().gap(px(18.)).px(px(16.)).child(committed).children(pushed))
    }

    /// The lists a person switches between, with how many each holds.
    fn switch(&self, work: &WorkOut, cx: &mut Context<Self>) -> Div {
        let mut keys = div().w_full().h(px(36.)).flex_none().flex().items_center().gap(px(2.)).px(px(8.)).border_b_1().border_color(edge());
        for (nth, (which, label, count)) in [(Which::Chat, "This chat", Some(work.files.len())), (Which::Dirty, "Not committed", Some(work.dirty.len())), (Which::History, "History", None)].into_iter().enumerate() {
            let on = self.which == which;
            keys = keys.child(div().id(("which", nth)).h(px(24.)).px(px(8.)).flex().flex_none().items_center().gap(px(6.)).rounded(px(6.)).cursor_pointer()
                .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
                .text_size(px(12.)).text_color(rgb(if on { INK } else { INK2 }))
                .when(on, |key| key.bg(rgb(SELECTED)))
                .when(!on, |key| key.hover(|s| s.text_color(rgb(INK))))
                .child(SharedString::from(label))
                .children(count.map(|count| div().font_family(MONO).text_size(px(11.)).text_color(rgb(INK3)).child(SharedString::from(count.to_string()))))
                .on_click(cx.listener(move |changes, _, _, cx| changes.pick(which, cx))));
        }
        keys
    }

    /// The files in view, under the folder each is in, and the chat's commits.
    fn tree(&self, cx: &mut Context<Self>) -> impl IntoElement {
        uniform_list("changed", self.rows.len(), cx.processor(|changes: &mut Changes, range: Range<usize>, _, cx| range.map(|nth| changes.row(nth, cx)).collect()))
            .track_scroll(&self.scroll).flex_1().min_h_0().w_full()
    }

    fn row(&self, nth: usize, cx: &mut Context<Self>) -> Div {
        let place = div().w_full().h(px(27.)).px(px(8.));
        let (Some(work), Some(row)) = (&self.work, self.rows.get(nth)) else { return place };
        match row {
            Row::Blank => place,
            Row::Nothing(words) => place.child(div().px(px(8.)).py(px(4.)).text_size(px(12.5)).text_color(rgb(INK3)).child(*words)),
            Row::Commits => place.child(div().h(px(26.)).px(px(8.)).flex().items_center().text_size(px(11.5)).font_weight(FontWeight::MEDIUM).text_color(rgb(INK3)).child("Commits in this chat")),
            Row::Commit(at) => place.children(work.commits.get(*at).map(commit_row)),
            Row::Folder(name) => {
                let (folded, name) = (self.folded.contains(name), name.clone());
                place.child(div().id(("folder", nth)).w_full().h(px(26.)).px(px(6.)).flex().flex_none().items_center().gap(px(6.)).rounded(px(6.)).cursor_pointer()
                    .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
                    .text_size(px(12.5)).text_color(rgb(INK2)).hover(|s| s.text_color(rgb(INK)))
                    .child(icon(if folded { "chevron-right" } else { "chevron-down" }, 12, INK3))
                    .child(div().flex_1().min_w_0().truncate().child(SharedString::from(name.clone())))
                    .on_click(cx.listener(move |changes, _, _, cx| {
                        if !changes.folded.remove(&name) {
                            changes.folded.insert(name.clone());
                        }
                        changes.lay();
                        cx.notify();
                    })))
            }
            Row::File(at, under) => {
                let Some(file) = work.files.get(*at) else { return place };
                let (path, on) = (file.path.clone(), self.picked.as_ref() == Some(&file.path));
                let (letter, color) = match file.status.as_str() {
                    "A" => ("A", LIVE),
                    "?" => ("U", LIVE),
                    "D" => ("D", HELD),
                    "R" => ("R", INK2),
                    "U" => ("!", accent()),
                    _ => ("M", WAIT),
                };
                place.child(file_row(SharedString::from(format!("file {path}")), &file.path, on, if *under { 24. } else { 6. })
                    .child(counts(file.added, file.removed))
                    .child(div().w(px(10.)).flex_none().font_family(MONO).text_size(px(11.)).text_color(rgb(color)).child(letter))
                    .on_click(cx.listener(move |changes, _, _, cx| changes.look(path.clone(), cx))))
            }
        }
    }

    /// A hunk taken back, and the key that puts it back; or why one was not. Above the lists, so
    /// it stands when the file it was the only change of is no longer among them.
    fn word(&self, cx: &mut Context<Self>) -> Option<Div> {
        let line = |words: SharedString, color: u32| div().w_full().min_h(px(30.)).flex().flex_none().items_center().gap(px(10.)).px(px(14.)).py(px(4.)).border_b_1().border_color(edge())
            .text_size(px(12.)).text_color(rgb(color)).child(div().flex_1().min_w_0().child(words));
        let said = self.said.clone().map(|said| line(said, HELD));
        let taken = self.taken.as_ref().map(|taken| line(format!("Change taken back in {}.", split(&taken.path).1).into(), INK2)
            .child(div().id("put-back").h(px(22.)).px(px(8.)).flex().flex_none().items_center().rounded(px(6.)).cursor_pointer()
                .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
                .text_color(rgb(INK)).bg(rgb(CONTROL)).hover(|s| s.bg(rgb(HOVER)))
                .child("Put it back")
                .on_click(cx.listener(|changes, _, _, cx| changes.put_back(cx)))));
        (said.is_some() || taken.is_some()).then(|| div().w_full().flex().flex_none().flex_col().children(said).children(taken))
    }

    /// The picked file: its name, and its lines.
    fn file(&self, work: &WorkOut, cx: &mut Context<Self>) -> Div {
        let Some(file) = self.picked.as_ref().and_then(|path| work.files.iter().find(|file| &file.path == path)) else { return div().flex_1() };
        let (folder, name) = split(&file.path);
        let (glyph, color) = kinds::of(&file.path);
        let lines: AnyElement = match &self.note {
            Some(note) => div().p(px(16.)).text_size(px(12.5)).text_color(rgb(INK3)).child(note.clone()).into_any_element(),
            None => self.lines(cx),
        };
        div().flex_1().min_w_0().h_full().flex().flex_col().border_l_1().border_color(edge())
            .child(div().w_full().h(px(36.)).flex_none().flex().items_center().gap(px(8.)).px(px(14.)).border_b_1().border_color(edge())
                .child(icon(glyph, 15, color))
                .child(div().flex_none().text_size(px(13.)).font_weight(FontWeight::MEDIUM).child(SharedString::from(name.to_string())))
                .child(div().flex_1().min_w_0().truncate().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(folder.to_string())))
                .child(counts(file.added, file.removed)))
            .children(self.bare.filter(|_| self.note.is_none()).map(|why| div().w_full().flex_none().px(px(14.)).py(px(4.)).text_size(px(12.)).text_color(rgb(INK3)).child(why)))
            .child(div().flex_1().min_h_0().w_full().child(crate::theme::shows(crate::theme::named("diff", &file.path), lines)))
    }

    /// The picked file's diff, with a key at the first changed line of each hunk that takes it
    /// back, when it can be.
    fn lines(&self, cx: &mut Context<Self>) -> AnyElement {
        let diff = Diff::new(&self.diff).header_visible(false).hunk_separator(DiffHunkSeparator::Simple).size_full();
        let Some(sides) = &self.sides else { return diff.into_any_element() };
        let top = self.diff.read(cx).top_visible_line(DiffSide::Modified).map_or(0, |at| at.line());
        let (this, drawn) = (cx.entity().downgrade(), sides.clone());
        diff.gutter_markers(sides.hunks[sides.near(top)].iter().map(|hunk| hunk.key.clone())).render_gutter_marker(move |marker, _, _| {
            let (this, drawn) = (this.clone(), drawn.clone());
            let nth = if let ElementId::NamedInteger(_, nth) = marker.id() { *nth as usize } else { usize::MAX };
            div().id(marker.id().clone()).size_full().flex().items_center().justify_center().rounded(px(4.)).cursor_pointer()
                .hover(|s| s.bg(rgb(HOVER)))
                .tooltip(|window, cx| gpui_component::tooltip::Tooltip::new("Take this change back").build(window, cx))
                .child(icon("rotate-ccw", 12, INK3))
                .on_click(move |_, _, cx| drop(this.update(cx, |changes, cx| changes.take_back(nth, &drawn, cx))))
        }).into_any_element()
    }

    /// The branch's history, newest first, in days: each commit a dot on one line (a merge a
    /// ring), with the branches at it, who made it and when.
    fn history(&self) -> impl IntoElement {
        let mut list = div().id("history").flex_1().min_h_0().overflow_y_scrollbar().flex().flex_col().px(px(12.)).pb(px(10.));
        let now = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |now| now.as_secs() as i64);
        let commits = self.history.as_deref().unwrap_or_default();
        let (today, secs) = (local(now), |commit: &Commit| relay_chat::millis(&commit.at).map_or(now, |ms| ms / 1000));
        let days: Vec<(i32, i32, i32, i32, i32, i32, i32)> = commits.iter().map(|commit| local(secs(commit))).collect();
        for (at, commit) in commits.iter().enumerate() {
            let day = days[at];
            let same = |other: Option<&(i32, i32, i32, i32, i32, i32, i32)>| other.is_some_and(|other| (other.0, other.1) == (day.0, day.1));
            // The line runs through a day's commits and stops at its first and last.
            let (first, last) = (!same(at.checked_sub(1).and_then(|before| days.get(before))), !same(days.get(at + 1)));
            if first {
                list = list.child(div().w_full().pt(px(if at == 0 { 10. } else { 18. })).pb(px(6.)).px(px(4.)).text_size(px(11.5)).font_weight(FontWeight::MEDIUM).text_color(rgb(INK3))
                    .child(SharedString::from(day_name(day, today))));
            }
            list = list.child(history_row(commit, when(secs(commit), now, day), first, last));
        }
        if commits.is_empty() {
            list = list.child(crate::panel::quiet("No commits yet."));
        }
        list
    }
}

/// A moment in local time: its year, its day of the year, the day of the week, the month (0 is
/// January), the day of the month, the hour and the minute.
fn local(secs: i64) -> (i32, i32, i32, i32, i32, i32, i32) {
    let time = secs as libc::time_t;
    // SAFETY: `localtime_r` reads `time` and writes the broken-down time into `tm`, which is ours.
    let tm = unsafe {
        let mut tm: libc::tm = std::mem::zeroed();
        libc::localtime_r(&time, &mut tm);
        tm
    };
    (tm.tm_year + 1900, tm.tm_yday, tm.tm_wday, tm.tm_mon, tm.tm_mday, tm.tm_hour, tm.tm_min)
}

/// A day's head in the history: "Today", "Yesterday", "Wednesday 16 Dec", "3 Nov 2025".
fn day_name(day: (i32, i32, i32, i32, i32, i32, i32), today: (i32, i32, i32, i32, i32, i32, i32)) -> String {
    const DAYS: [&str; 7] = ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"];
    const MONTHS: [&str; 12] = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];
    let month = MONTHS[day.3.rem_euclid(12) as usize];
    // Days back, across a new year too (a year is counted as 365 days, near enough for a week).
    let back = (today.0 - day.0) * 365 + today.1 - day.1;
    match back {
        0 => "Today".into(),
        1 => "Yesterday".into(),
        _ if day.0 != today.0 && back > 6 => format!("{} {month} {}", day.4, day.0),
        _ => format!("{} {} {month}", DAYS[day.2.rem_euclid(7) as usize], day.4),
    }
}

/// When a commit was made, under its day: "now", "16m ago", "4h ago" today, else its time.
fn when(then: i64, now: i64, day: (i32, i32, i32, i32, i32, i32, i32)) -> String {
    let today = local(now);
    match (now - then).max(0) / 60 {
        _ if (day.0, day.1) != (today.0, today.1) => format!("{:02}:{:02}", day.5, day.6),
        0 => "now".into(),
        minutes @ 1..60 => format!("{minutes}m ago"),
        minutes => format!("{}h ago", minutes / 60),
    }
}

/// One commit of the history: its dot on the line, what it says, the branches at it, who made
/// it, its short hash and when.
fn history_row(commit: &Commit, when: String, first: bool, last: bool) -> Div {
    let merge = commit.parents.len() > 1;
    let rail = div().w(px(18.)).h_full().flex_none().relative().flex().items_center().justify_center()
        .child(div().absolute().left(px(8.)).w(px(2.)).top(px(if first { 15. } else { 0. })).bottom(px(if last { 15. } else { 0. })).bg(edge2()))
        .child(if merge {
            div().size(px(10.)).rounded_full().border_2().border_color(rgb(INK3)).bg(rgb(PAGE))
        } else {
            div().size(px(8.)).rounded_full().bg(rgb(if first { INK } else { INK2 }))
        });
    let refs = commit.refs.iter().map(|name| name.trim_start_matches("HEAD -> ").to_string()).filter(|name| name != "HEAD").take(3).map(|name| {
        div().flex_none().h(px(18.)).px(px(6.)).flex().items_center().gap(px(4.)).rounded(px(5.)).border_1().border_color(edge2()).text_size(px(11.)).text_color(rgb(INK2))
            .child(icon(if name.starts_with("tag: ") { "tag" } else { "git-branch" }, 11, INK3)).child(SharedString::from(name.trim_start_matches("tag: ").to_string()))
    });
    let initial = commit.author.chars().next().map(|first| first.to_uppercase().to_string()).unwrap_or_default();
    div().w_full().h(px(30.)).flex().flex_none().items_center().gap(px(10.)).rounded(px(6.)).text_size(px(12.5)).hover(|s| s.bg(rgb(HOVER)))
        .child(rail)
        .child(div().flex_1().min_w_0().flex().items_center().gap(px(8.))
            .child(div().min_w_0().truncate().text_color(rgb(if merge { INK3 } else { INK })).child(SharedString::from(commit.subject.clone())))
            .children(refs))
        .child(div().flex_none().flex().items_center().gap(px(6.)).max_w(px(130.)).text_color(rgb(INK3))
            .child(div().size(px(18.)).flex_none().flex().items_center().justify_center().rounded_full().bg(rgb(CONTROL)).text_size(px(10.)).font_weight(FontWeight::MEDIUM).text_color(rgb(INK2)).child(SharedString::from(initial)))
            .child(div().min_w_0().truncate().text_size(px(12.)).child(SharedString::from(commit.author.clone()))))
        .child(div().flex_none().h(px(18.)).px(px(6.)).flex().items_center().rounded(px(5.)).bg(rgb(CONTROL)).font_family(MONO).text_size(px(11.)).text_color(rgb(INK2))
            .child(SharedString::from(commit.sha.chars().take(7).collect::<String>())))
        .child(div().flex_none().w(px(58.)).flex().justify_end().pr(px(6.)).text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(when)))
}

/// One commit of the chat's: what it says and how long ago.
fn commit_row(commit: &Commit) -> Div {
    div().w_full().h(px(26.)).px(px(8.)).flex().flex_none().items_center().gap(px(10.)).text_size(px(12.5)).text_color(rgb(0xCFCFCF))
        .child(div().flex_1().min_w_0().truncate().child(SharedString::from(commit.subject.clone())))
        .child(div().flex_none().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(ago(&commit.at))))
}

impl Render for Changes {
    fn render(&mut self, _: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        if self.stale && self.soon.is_none() && !self.reading {
            self.soon = Some(cx.spawn(async move |this, cx| {
                cx.background_executor().timer(Duration::from_millis(300)).await;
                this.update(cx, |changes, cx| {
                    changes.soon = None;
                    changes.read(cx);
                }).ok();
            }));
        }
        let Some(work) = &self.work else {
            return div().size_full().p(px(16.)).text_size(px(12.5)).text_color(rgb(HELD)).children(self.error.clone().map(SharedString::from));
        };
        if let Some(made) = self.made.take() {
            eprintln!("changes: {} files drawn {:.1} ms after the tab was made", work.files.len(), made.elapsed().as_secs_f64() * 1000.);
        }
        crate::times::shown(match self.which {
            Which::History if self.history.is_some() => "history",
            Which::History => "no history",
            _ => "changes",
        }, "");
        if let Some(shown) = self.shown.as_ref().filter(|shown| Some(&shown.path) == self.picked.as_ref()) {
            crate::times::shown("diff", &shown.path);
        }
        let body = if self.which == Which::History {
            self.history().into_any_element()
        } else if !self.rows.iter().any(|row| matches!(row, Row::File(..) | Row::Folder(_))) {
            // Nothing to pick: the list has the panel to itself.
            div().flex_1().min_h_0().w_full().flex().flex_col().pt(px(6.)).child(self.tree(cx)).into_any_element()
        } else {
            div().flex_1().min_h_0().w_full().flex()
                .child(div().w(relative(0.38)).min_w(px(180.)).max_w(px(300.)).h_full().flex_none().flex().flex_col().pt(px(6.)).child(self.tree(cx)))
                .child(self.file(work, cx))
                .into_any_element()
        };
        div().size_full().flex().flex_col()
            .child(self.head(work))
            .children(self.chips(work))
            .children(self.error.clone().map(|error| div().px(px(16.)).py(px(4.)).text_size(px(12.)).text_color(rgb(HELD)).child(SharedString::from(error))))
            .child(div().mt(px(6.)).flex_1().min_h_0().w_full().flex().flex_col().border_t_1().border_color(edge()).child(self.switch(work, cx)).children(self.word(cx)).child(div().flex_1().min_h_0().w_full().flex().flex_col().child(crate::theme::shows(("changes-page", (self.which == Which::History) as usize), body))))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_day_of_the_history_is_named_as_a_person_says_it() {
        // (year, day of the year, weekday, month, day of the month, hour, minute)
        let today = (2026, 351, 5, 11, 18, 12, 0);
        assert_eq!(day_name(today, today), "Today");
        assert_eq!(day_name((2026, 350, 4, 11, 17, 9, 0), today), "Yesterday");
        assert_eq!(day_name((2026, 349, 3, 11, 16, 9, 0), today), "Wednesday 16 Dec");
        assert_eq!(day_name((2025, 306, 1, 10, 3, 9, 0), today), "3 Nov 2025");
    }

    #[test]
    fn a_patch_names_both_sides_as_git_does() {
        let file = |status: &str, old: Option<&str>| Changed { path: "src/new.rs".into(), old_path: old.map(str::to_owned), status: status.into(), added: 1, removed: 0, binary: false };
        let hunks = "@@ -0,0 +1 @@\n+fn main() {}\n";
        assert_eq!(patch(&file("A", None), hunks), format!("diff --git a/src/new.rs b/src/new.rs\nnew file mode 100644\n--- /dev/null\n+++ b/src/new.rs\n{hunks}"));
        assert!(patch(&file("D", None), hunks).contains("--- a/src/new.rs\n+++ /dev/null\n"));
        assert!(patch(&file("R", Some("src/old.rs")), hunks).starts_with("diff --git a/src/old.rs b/src/new.rs\n--- a/src/old.rs\n+++ b/src/new.rs\n"));
    }

    /// A file of `places * 10` lines with every tenth changed, as the engine answers for it.
    fn diff_of(places: usize) -> (Changed, Value) {
        let line = |n: usize, now: bool| if now && n % 10 == 5 { format!("line {n} now\n") } else { format!("line {n}\n") };
        let side = |now: bool| (0..places * 10).map(|n| line(n, now)).collect::<String>();
        let hunks: String = (0..places).map(|place| {
            let from = place * 10 + 2;
            let around = |range: Range<usize>| range.map(|n| format!(" {}", line(n, false))).collect::<String>();
            format!("@@ -{0},7 +{0},7 @@\n{1}-{2}+{3}{4}", from + 1, around(from..from + 3), line(from + 3, false), line(from + 3, true), around(from + 4..from + 7))
        }).collect();
        let file = Changed { path: "src/a.rs".into(), old_path: None, status: "M".into(), added: places as i64, removed: places as i64, binary: false };
        (file, json!({"old": side(false), "new": side(true), "hunks": [{"text": hunks}]}))
    }

    #[test]
    fn a_diff_read_again_and_the_same_is_left_alone() {
        let (file, out) = diff_of(3);
        let Read::Diff(files, shown, Some(sides), None) = read_diff(&file, out.clone(), None, false) else { panic!("a diff with hunks to take back") };
        assert_eq!((files.len(), sides.hunks.len()), (1, 3));
        assert_eq!((sides.hunks[1].at, sides.hunks[1].key.position().line(), sides.hunks[1].key.position().side()), (12, 16, DiffSide::Original));
        assert!(matches!(read_diff(&file, out.clone(), Some(shown.of), false), Read::Same));
        // A hunk taken back, or the same text under another name, is another diff.
        let back = undo_hunk(&sides.old, &sides.new, &sides.hunks[0].header).unwrap();
        assert!(!matches!(read_diff(&file, json!({"old": sides.old, "new": back, "hunks": out["hunks"]}), Some(shown.of), false), Read::Same));
        assert!(!matches!(read_diff(&Changed { path: "src/b.rs".into(), ..file }, out, Some(shown.of), false), Read::Same));
    }

    #[test]
    fn a_file_read_with_stand_ins_for_what_is_not_utf8_has_no_keys_and_says_why() {
        let (file, mut out) = diff_of(2);
        out["new"] = json!(format!("{}\u{FFFD}\n", out["new"].as_str().unwrap()));
        let Read::Diff(files, _, sides, bare) = read_diff(&file, out, None, false) else { panic!("its lines are still shown") };
        assert_eq!((files.len(), sides.is_none(), bare), (1, true, Some(NOT_PLAIN)));
        // An added file has none either, and nothing to say of it.
        let (mut added, out) = diff_of(2);
        added.status = "A".into();
        assert!(!matches!(read_diff(&added, out, None, false), Read::Diff(_, _, Some(_), _) | Read::Diff(_, _, _, Some(_))), "an added file is taken back whole");
    }

    /// "Not committed" is against the last commit: a file the chat added and committed, then
    /// changed again, reads as the lines it changed there, not as a new file the patch refuses.
    #[test]
    fn a_file_added_then_committed_and_changed_reads_as_changed_against_the_last_commit() {
        let (mut added, out) = diff_of(2);
        added.status = "A".into();
        assert!(matches!(read_diff(&added, out.clone(), None, false), Read::NoLines), "the base's letter on HEAD's sides");
        let Read::Diff(files, _, Some(sides), None) = read_diff(&added, out, None, true) else { panic!("its changed lines, with keys") };
        assert_eq!((files.len(), sides.hunks.len()), (1, 2));
    }

    #[test]
    fn only_the_hunks_near_the_view_are_handed_to_the_diff() {
        let (file, out) = diff_of(1000);
        let Read::Diff(_, _, Some(sides), _) = read_diff(&file, out, None, false) else { panic!("a diff") };
        assert_eq!(sides.near(0), 0..NEAR);
        assert_eq!(sides.near(5003), 499..499 + NEAR);
        assert_eq!(sides.near(usize::MAX), 998..1000);
        assert_eq!(sides.nearest(5003).map(|at| at.line()), Some(5006));
        assert_eq!(sides.nearest(50_000).map(|at| at.line()), Some(9996));
    }
}

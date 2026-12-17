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
use gpui::{AnyElement, Context, Div, Entity, FontWeight, SharedString, Stateful, Task, Window, div, prelude::*, px, relative, rgb};
use gpui_component::diff::{Diff, DiffFile, DiffGutterMarker, DiffHunkSeparator, DiffLinePosition, DiffSide, DiffState};
use gpui_component::scroll::ScrollableElement as _;
use relay_bus::ops::chat::ChatView;
use relay_bus::ops::git::WorkOut;
use relay_bus::types::{Commit, DiffFile as Changed};
use relay_client::git_view::{HunkStart, hunk_starts, undo_hunk};
use serde_json::{Value, json};
use std::collections::{BTreeMap, HashSet};
use std::rc::Rc;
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
    work: Option<WorkOut>,
    error: Option<String>,
    which: Which,
    folded: HashSet<String>,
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
    /// The picked file's two sides as its diff was read, when a hunk of it can be taken back.
    sides: Option<Sides>,
    /// The last hunk taken back, until it is put back or another file is picked.
    taken: Option<Taken>,
    /// Why a hunk was not taken back, or not put back.
    said: Option<SharedString>,
    writing: bool,
}

/// A file changed in place, as its diff read it: the base's text and the folder's.
struct Sides {
    path: String,
    /// The path the diff view names the file by.
    shown: SharedString,
    old: String,
    new: String,
    starts: Vec<HunkStart>,
}

struct Taken {
    path: String,
    before: String,
    written: String,
}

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
    pub fn new(link: Arc<Link>, chat: &ChatView, cx: &mut Context<Self>) -> Self {
        let diff = cx.new(|cx| DiffState::new(Vec::new(), cx));
        let mut changes = Changes {
            link, project: chat.project_id, worktree: Some(chat.worktree.clone()).filter(|root| !root.is_empty()), since: chat.started_at.clone(),
            work: None, error: None, which: Which::Chat, folded: HashSet::new(), picked: None, diff, note: None, asked: 0, history: None,
            reading: false, stale: false, soon: None, wanted: None, sides: None, taken: None, said: None, writing: false,
        };
        changes.read(cx);
        changes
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
        let log = (self.which == Which::History).then(|| {
            let mut ask = self.place();
            ask["limit"] = json!(100);
            ask
        });
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move { (link.call("git.work", ask), log.map(|ask| link.call("git.log", ask))) }).await;
            this.update(cx, |changes, cx| changes.got(got.0, got.1, cx)).ok();
        }).detach();
    }

    fn got(&mut self, work: Result<Value, Refused>, log: Option<Result<Value, Refused>>, cx: &mut Context<Self>) {
        self.reading = false;
        match work.and_then(|value| serde_json::from_value::<WorkOut>(value).map_err(|error| Refused { code: String::new(), message: error.to_string(), hint: None })) {
            Ok(work) => (self.work, self.error) = (Some(work), None),
            Err(refused) => self.error = Some(refused.words()),
        }
        if let Some(Ok(mut log)) = log {
            self.history = serde_json::from_value(log["commits"].take()).ok();
        }
        // The file in view stays in view while it is still listed; otherwise the first is.
        let listed: Vec<String> = self.listed().iter().map(|file| file.path.clone()).collect();
        if !self.picked.as_ref().is_some_and(|path| listed.contains(path)) {
            self.picked = listed.first().cloned();
        }
        self.load(cx);
        if self.stale {
            self.read(cx);
        }
        if let Some(path) = self.wanted.take() {
            self.show(path, cx);
        }
        cx.notify();
    }

    /// Shows one file's changes, as the chat's agent asked: in what the chat changed when it is
    /// there, else in what is not committed. One that is in neither list changes nothing.
    pub fn show(&mut self, path: String, cx: &mut Context<Self>) {
        let Some(work) = &self.work else {
            // Still reading: shown when the list arrives.
            self.wanted = Some(path);
            return;
        };
        if !work.files.iter().any(|file| file.path == path) {
            return;
        }
        self.which = Which::Chat;
        self.picked = Some(path);
        self.load(cx);
        cx.notify();
    }

    /// The files of the list in view.
    fn listed(&self) -> Vec<&Changed> {
        let Some(work) = &self.work else { return Vec::new() };
        work.files.iter().filter(|file| self.which != Which::Dirty || work.dirty.contains(&file.path)).collect()
    }

    fn pick(&mut self, which: Which, cx: &mut Context<Self>) {
        self.which = which;
        if which == Which::History {
            self.read(cx);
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
        if self.picked.as_ref() != self.taken.as_ref().map(|taken| &taken.path) {
            (self.taken, self.said) = (None, None);
        }
        self.sides = None;
        let Some(file) = file else {
            self.note = None;
            self.diff.update(cx, |diff, cx| diff.set_files(Vec::new(), cx));
            return;
        };
        // An added or deleted file has no lines of its own to keep: it is taken back whole, in
        // a terminal or by the chat.
        let undoable = matches!(file.status.as_str(), "M" | "R") && !file.binary;
        let (link, mut ask) = (self.link.clone(), self.place());
        ask["path"] = json!(file.path);
        if let Some(old) = &file.old_path {
            ask["old_path"] = json!(old);
        }
        if let Some(base) = self.work.as_ref().and_then(|work| work.base.as_ref()).filter(|_| self.which != Which::Dirty) {
            ask["base"] = json!(base);
        }
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move {
                link.call("git.diff.file", ask).map(|mut out| {
                    let hunks: String = out["hunks"].as_array().into_iter().flatten().filter_map(|hunk| hunk["text"].as_str()).collect();
                    let files = (!hunks.is_empty()).then(|| DiffFile::parse(&patch(&file, &hunks)).ok()).flatten();
                    let side = |out: &mut Value, key: &str| out[key].take().as_str().map(str::to_owned);
                    let sides = files.as_ref().and_then(|files| files.first()).filter(|_| undoable).and_then(|shown| Some(Sides {
                        path: file.path.clone(), shown: shown.path().clone(), old: side(&mut out, "old")?, new: side(&mut out, "new")?, starts: hunk_starts(&hunks),
                    }));
                    (files, sides)
                })
            }).await;
            this.update(cx, |changes, cx| {
                if changes.asked != asked {
                    return;
                }
                let (files, note) = match got {
                    Ok((Some(files), sides)) => {
                        changes.sides = sides;
                        (files, None)
                    }
                    Ok((None, _)) => (Vec::new(), Some("No lines differ.".into())),
                    Err(refused) => (Vec::new(), Some(refused.message.into())),
                };
                changes.note = note;
                changes.diff.update(cx, |diff, cx| diff.set_files(files, cx));
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Takes one hunk of the picked file back to the base's lines.
    fn take_back(&mut self, header: String, cx: &mut Context<Self>) {
        let Some(sides) = &self.sides else { return };
        let Some(text) = undo_hunk(&sides.old, &sides.new, &header) else { return };
        let (path, before) = (sides.path.clone(), sides.new.clone());
        self.write(path, before, text, false, cx);
    }

    /// Writes the hunk taken back as it was.
    fn put_back(&mut self, cx: &mut Context<Self>) {
        let Some(taken) = &self.taken else { return };
        let (path, before, text) = (taken.path.clone(), taken.written.clone(), taken.before.clone());
        self.write(path, before, text, true, cx);
    }

    /// `text` over the file, only if it is still `before`: a chat that wrote it since keeps
    /// what it wrote. The folder's change is what reads the file again.
    fn write(&mut self, path: String, before: String, text: String, back: bool, cx: &mut Context<Self>) {
        if self.writing {
            return;
        }
        self.writing = true;
        let (link, mut ask) = (self.link.clone(), self.place());
        ask["path"] = json!(path);
        ask["text"] = json!(text);
        ask["expected_sha256"] = json!(sha256(&before));
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call("file.write", ask) }).await;
            this.update(cx, |changes, cx| {
                changes.writing = false;
                match got {
                    Ok(_) => {
                        changes.said = None;
                        changes.taken = (!back).then_some(Taken { path, before, written: text });
                    }
                    Err(refused) if refused.code == "file.edit_conflict" => {
                        changes.said = Some("The file changed since it was read, so nothing was written. It is shown as it is now.".into());
                        changes.changed(cx);
                    }
                    Err(refused) => changes.said = Some(refused.words().into()),
                }
                cx.notify();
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

    /// The files in view, under the folder each is in.
    fn tree(&self, work: &WorkOut, cx: &mut Context<Self>) -> impl IntoElement {
        let mut folders: BTreeMap<&str, Vec<&Changed>> = BTreeMap::new();
        for file in self.listed() {
            folders.entry(split(&file.path).0).or_default().push(file);
        }
        let mut list = div().id("changed").flex_1().min_h_0().overflow_y_scrollbar().flex().flex_col().gap(px(1.)).px(px(8.));
        if folders.is_empty() {
            let none = if self.which == Which::Dirty { "Everything here is committed." } else { "Nothing changed in this chat yet." };
            list = list.child(div().px(px(8.)).py(px(6.)).text_size(px(12.5)).text_color(rgb(INK3)).child(none));
        }
        for (nth, (folder, files)) in folders.into_iter().enumerate() {
            let folded = self.folded.contains(folder);
            if !folder.is_empty() {
                let name = folder.to_string();
                list = list.child(div().id(("folder", nth)).w_full().h(px(26.)).px(px(6.)).flex().flex_none().items_center().gap(px(6.)).rounded(px(6.)).cursor_pointer()
                    .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
                    .text_size(px(12.5)).text_color(rgb(INK2)).hover(|s| s.text_color(rgb(INK)))
                    .child(icon(if folded { "chevron-right" } else { "chevron-down" }, 12, INK3))
                    .child(div().flex_1().min_w_0().truncate().child(SharedString::from(name.clone())))
                    .on_click(cx.listener(move |changes, _, _, cx| {
                        if !changes.folded.remove(&name) {
                            changes.folded.insert(name.clone());
                        }
                        cx.notify();
                    })));
            }
            for file in files.into_iter().filter(|_| !folded) {
                let (path, on) = (file.path.clone(), self.picked.as_ref() == Some(&file.path));
                let (letter, color) = match file.status.as_str() {
                    "A" => ("A", LIVE),
                    "?" => ("U", LIVE),
                    "D" => ("D", HELD),
                    "R" => ("R", INK2),
                    "U" => ("!", accent()),
                    _ => ("M", WAIT),
                };
                list = list.child(file_row(SharedString::from(format!("file {path}")), &file.path, on, if folder.is_empty() { 6. } else { 24. })
                    .child(counts(file.added, file.removed))
                    .child(div().w(px(10.)).flex_none().font_family(MONO).text_size(px(11.)).text_color(rgb(color)).child(letter))
                    .on_click(cx.listener(move |changes, _, _, cx| {
                        changes.picked = Some(path.clone());
                        changes.load(cx);
                        cx.notify();
                    })));
            }
        }
        if self.which == Which::Chat {
            list = list.child(div().mt(px(14.)).h(px(26.)).px(px(8.)).flex().flex_none().items_center().text_size(px(11.5)).font_weight(FontWeight::MEDIUM).text_color(rgb(INK3)).child("Commits in this chat"));
            if work.commits.is_empty() {
                list = list.child(div().px(px(8.)).text_size(px(12.5)).text_color(rgb(INK3)).child("None yet."));
            }
            for commit in &work.commits {
                list = list.child(commit_row(commit, false));
            }
        }
        list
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
        let taken = self.taken.as_ref().filter(|taken| taken.path == file.path).is_some();
        let line = |words: SharedString, color: u32| div().w_full().min_h(px(30.)).flex().flex_none().items_center().gap(px(10.)).px(px(14.)).py(px(4.)).border_b_1().border_color(edge())
            .text_size(px(12.)).text_color(rgb(color)).child(div().flex_1().min_w_0().child(words));
        div().flex_1().min_w_0().h_full().flex().flex_col().border_l_1().border_color(edge())
            .child(div().w_full().h(px(36.)).flex_none().flex().items_center().gap(px(8.)).px(px(14.)).border_b_1().border_color(edge())
                .child(icon(glyph, 15, color))
                .child(div().flex_none().text_size(px(13.)).font_weight(FontWeight::MEDIUM).child(SharedString::from(name.to_string())))
                .child(div().flex_1().min_w_0().truncate().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(folder.to_string())))
                .child(counts(file.added, file.removed)))
            .children(self.said.clone().map(|said| line(said, HELD)))
            .children(taken.then(|| line("Change taken back.".into(), INK2)
                .child(div().id("put-back").h(px(22.)).px(px(8.)).flex().flex_none().items_center().rounded(px(6.)).cursor_pointer()
                    .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
                    .text_color(rgb(INK)).bg(rgb(CONTROL)).hover(|s| s.bg(rgb(HOVER)))
                    .child("Put it back")
                    .on_click(cx.listener(|changes, _, _, cx| changes.put_back(cx))))))
            .child(div().flex_1().min_h_0().w_full().child(lines))
    }

    /// The picked file's diff, with a key at the first changed line of each hunk that takes it
    /// back, when it can be.
    fn lines(&self, cx: &mut Context<Self>) -> AnyElement {
        let diff = Diff::new(&self.diff).header_visible(false).hunk_separator(DiffHunkSeparator::Simple).size_full();
        let Some(sides) = &self.sides else { return diff.into_any_element() };
        let starts: Rc<Vec<(DiffLinePosition, String)>> = Rc::new(sides.starts.iter().map(|start| {
            let side = if start.added { DiffSide::Modified } else { DiffSide::Original };
            (DiffLinePosition::new(sides.shown.clone(), side, start.line), start.header.clone())
        }).collect());
        let markers: Vec<DiffGutterMarker> = starts.iter().enumerate()
            .map(|(nth, (at, _))| DiffGutterMarker::new(("take-back", nth), at.clone()).with_label("Take this change back")).collect();
        let this = cx.entity().downgrade();
        diff.gutter_markers(markers).render_gutter_marker(move |marker, _, _| {
            let header = starts.iter().find(|(at, _)| at == marker.position()).map(|(_, header)| header.clone());
            let this = this.clone();
            div().id(marker.id().clone()).size_full().flex().items_center().justify_center().rounded(px(4.)).cursor_pointer()
                .hover(|s| s.bg(rgb(HOVER)))
                .tooltip(|window, cx| gpui_component::tooltip::Tooltip::new("Take this change back").build(window, cx))
                .child(icon("rotate-ccw", 12, INK3))
                .on_click(move |_, _, cx| {
                    if let Some(header) = header.clone() {
                        this.update(cx, |changes, cx| changes.take_back(header, cx)).ok();
                    }
                })
        }).into_any_element()
    }

    /// The branch's history, newest first.
    fn history(&self) -> impl IntoElement {
        let mut list = div().id("history").flex_1().min_h_0().overflow_y_scrollbar().flex().flex_col().gap(px(1.)).px(px(8.)).py(px(6.));
        for commit in self.history.iter().flatten() {
            list = list.child(commit_row(commit, true));
        }
        list
    }
}

/// One commit: what it says and how long ago; in the history, also its number and who made it.
fn commit_row(commit: &Commit, full: bool) -> Div {
    div().w_full().h(px(26.)).px(px(8.)).flex().flex_none().items_center().gap(px(10.)).text_size(px(12.5)).text_color(rgb(0xCFCFCF))
        .children(full.then(|| div().flex_none().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(commit.sha.chars().take(7).collect::<String>()))))
        .child(div().flex_1().min_w_0().truncate().child(SharedString::from(commit.subject.clone())))
        .children(full.then(|| div().flex_none().max_w(px(120.)).truncate().text_color(rgb(INK3)).child(SharedString::from(commit.author.clone()))))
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
        let body = if self.which == Which::History {
            self.history().into_any_element()
        } else if self.listed().is_empty() {
            // Nothing to pick: the list has the panel to itself.
            div().flex_1().min_h_0().w_full().flex().flex_col().pt(px(6.)).child(self.tree(work, cx)).into_any_element()
        } else {
            div().flex_1().min_h_0().w_full().flex()
                .child(div().w(relative(0.38)).min_w(px(180.)).max_w(px(300.)).h_full().flex_none().flex().flex_col().pt(px(6.)).child(self.tree(work, cx)))
                .child(self.file(work, cx))
                .into_any_element()
        };
        div().size_full().flex().flex_col()
            .child(self.head(work))
            .children(self.chips(work))
            .children(self.error.clone().map(|error| div().px(px(16.)).py(px(4.)).text_size(px(12.)).text_color(rgb(HELD)).child(SharedString::from(error))))
            .child(div().mt(px(6.)).flex_1().min_h_0().w_full().flex().flex_col().border_t_1().border_color(edge()).child(self.switch(work, cx)).child(body))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_patch_names_both_sides_as_git_does() {
        let file = |status: &str, old: Option<&str>| Changed { path: "src/new.rs".into(), old_path: old.map(str::to_owned), status: status.into(), added: 1, removed: 0, binary: false };
        let hunks = "@@ -0,0 +1 @@\n+fn main() {}\n";
        assert_eq!(patch(&file("A", None), hunks), format!("diff --git a/src/new.rs b/src/new.rs\nnew file mode 100644\n--- /dev/null\n+++ b/src/new.rs\n{hunks}"));
        assert!(patch(&file("D", None), hunks).contains("--- a/src/new.rs\n+++ /dev/null\n"));
        assert!(patch(&file("R", Some("src/old.rs")), hunks).starts_with("diff --git a/src/old.rs b/src/new.rs\n--- a/src/old.rs\n+++ b/src/new.rs\n"));
    }
}

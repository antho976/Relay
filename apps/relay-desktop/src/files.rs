//! The Files tab: the chat's folder as a tree, and files opened from it to read. Read only: an
//! agent changes files, a person reads them here. A folder is listed when it is first opened
//! and a file is read when it is first shown; closing a file drops its text. A video is played
//! (`player`): the engine sends where it is, not its bytes.
use crate::changes::file_row;
use crate::colours::{Colours, coloured, expect};
use crate::icons::icon;
use crate::kinds;
use crate::link::{Link, Refused};
use crate::player::Player;
use crate::theme::*;
use gpui::{AnyElement, Context, Div, Entity, FontWeight, ScrollHandle, SharedString, Task, UniformListScrollHandle, Window, div, prelude::*, px, relative, rgb, uniform_list};
use gpui_component::input::{Editor, EditorState};
use relay_bus::ops::chat::ChatView;
use relay_bus::types::{Entry, EntryKind};
use serde_json::{Value, json};
use std::collections::{HashMap, HashSet};
use std::ops::Range;
use std::sync::Arc;
use std::pin::Pin;
use std::task::Poll;
use std::time::Duration;

/// Files kept open at once; the one opened longest ago makes room.
const OPEN: usize = 8;
/// The most of a file that is read.
const MOST: u64 = 2 * 1024 * 1024;

/// How long a file waits for its colours before it is shown without them, and how long a file, in
/// bytes, is not worth the wait: its colours take longer.
const SOON: Duration = Duration::from_millis(30);
const LONG: usize = 128 * 1024;

/// A file as it was when read: how long it was, and when it was last written.
type Stamp = (u64, Option<std::time::SystemTime>);

struct Row {
    depth: usize,
    path: String,
    name: SharedString,
    folder: bool,
    badge: Option<String>,
}

struct Opened {
    path: String,
    text: Option<Entity<EditorState>>,
    /// Where the editor finds its colours, made where the file was read.
    colours: Colours,
    /// A video, played in place of its text; made again when the file was written again.
    player: Option<(Stamp, Entity<Player>)>,
    /// A 3D model, drawn and turned in place of its text; read again when the file was written
    /// again: a model exported twice is often as long as before.
    model: Option<(Stamp, Entity<crate::model::ModelView>)>,
    /// Why there is no text to show, or that only its start is shown.
    note: Option<SharedString>,
    /// The folder changed while another file was in view: read again when shown.
    stale: bool,
}

pub struct Files {
    link: Arc<Link>,
    project: i64,
    worktree: Option<String>,
    title: SharedString,
    branch: SharedString,
    /// Each folder listed so far, by its path; the root is "".
    listed: HashMap<String, Vec<Entry>>,
    /// Each changed file's badge, of the whole folder: read once for every folder listed, not
    /// with each of them, since git looks at every file to answer. `plain`: the engine is one
    /// from before it said them so, and each folder is listed with its own.
    badges: HashMap<String, String>,
    marks: u64,
    plain: bool,
    open: HashSet<String>,
    rows: Vec<Row>,
    scroll: UniformListScrollHandle,
    files: Vec<Opened>,
    /// The keys of the files open, over the one in view.
    strip: ScrollHandle,
    at: usize,
    error: Option<String>,
    stale: bool,
    soon: Option<Task<()>>,
}

/// The name the highlighter knows a file's language by.
fn language(path: &str) -> &'static str {
    match path.rsplit('/').next().unwrap_or(path).rsplit_once('.').map_or("", |(_, ending)| ending) {
        "rs" => "rust",
        "py" | "pyi" => "python",
        "toml" | "lock" => "toml",
        "json" | "jsonl" => "json",
        "kt" | "kts" => "kotlin",
        "ts" | "mts" | "cts" => "typescript",
        "tsx" => "tsx",
        "js" | "jsx" | "mjs" | "cjs" => "javascript",
        "sh" | "bash" | "zsh" => "bash",
        "md" | "mdx" => "markdown",
        "yaml" | "yml" => "yaml",
        "css" | "scss" => "css",
        "html" | "htm" => "html",
        "c" | "h" => "c",
        "cc" | "cpp" | "cxx" | "hpp" => "cpp",
        _ => "text",
    }
}

fn size(bytes: u64) -> String {
    match bytes {
        0..1024 => format!("{bytes} B"),
        1024..1_048_576 => format!("{:.0} KB", bytes as f64 / 1024.),
        _ => format!("{:.1} MB", bytes as f64 / 1_048_576.),
    }
}

/// The file shown after the one at `closed` closes, of `left`: the one shown stays shown, one
/// closed before it moving it down a place; closed itself, the next takes its place, or the one
/// before when it was the last.
fn shown_after(closed: usize, shown: usize, left: usize) -> usize {
    (if closed < shown { shown - 1 } else { shown }).min(left.saturating_sub(1))
}

impl Files {
    pub fn new(link: Arc<Link>, chat: &ChatView, project: &str, cx: &mut Context<Self>) -> Self {
        let mut files = Files {
            link, project: chat.project_id, worktree: Some(chat.worktree.clone()).filter(|root| !root.is_empty()),
            title: project.to_string().into(), branch: chat.branch.clone().into(),
            listed: HashMap::new(), badges: HashMap::new(), marks: 0, plain: false, open: HashSet::new(), rows: Vec::new(), scroll: UniformListScrollHandle::new(), files: Vec::new(), strip: ScrollHandle::new(), at: 0,
            error: None, stale: false, soon: None,
        };
        files.list(vec![String::new()], cx);
        files.mark(cx);
        files
    }

    fn place(&self) -> Value {
        match &self.worktree {
            Some(root) => json!({"project_id": self.project, "worktree": root}),
            None => json!({"project_id": self.project}),
        }
    }

    /// Lists folders, each one level deep.
    fn list(&mut self, folders: Vec<String>, cx: &mut Context<Self>) {
        let (link, place, plain) = (self.link.clone(), self.place(), self.plain);
        cx.spawn(async move |this, cx| {
            let got: Vec<(String, Result<Value, Refused>)> = cx.background_executor().spawn(async move {
                folders.into_iter().map(|folder| {
                    let mut ask = place.clone();
                    ask["depth"] = json!(1);
                    ask["git_badges"] = json!(plain);
                    if !folder.is_empty() {
                        ask["path"] = json!(folder);
                    }
                    let got = link.call("file.tree", ask);
                    (folder, got)
                }).collect()
            }).await;
            this.update(cx, |files, cx| {
                for (folder, got) in got {
                    match got.map(|mut out| serde_json::from_value::<Vec<Entry>>(out["entries"].take()).unwrap_or_default()) {
                        Ok(mut entries) => {
                            // Folders first, then names as a person sorts them.
                            entries.sort_by_cached_key(|entry| (entry.kind != EntryKind::Dir, entry.name.to_lowercase()));
                            files.listed.insert(folder, entries);
                            files.error = None;
                        }
                        // A folder that is gone closes. One that could not be read this time (the
                        // engine busy) stays open as it was read last, so the tree keeps its place.
                        Err(refused) if !folder.is_empty() && refused.code == "file.not_found" => {
                            files.listed.remove(&folder);
                            files.open.remove(&folder);
                        }
                        Err(_) if !folder.is_empty() => {}
                        Err(refused) => files.error = Some(refused.words()),
                    }
                }
                files.lay();
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Reads which files git counts as changed, for every folder listed or opened after.
    fn mark(&mut self, cx: &mut Context<Self>) {
        if self.plain {
            return;
        }
        self.marks += 1;
        let (link, mut ask, nth) = (self.link.clone(), self.place(), self.marks);
        (ask["depth"], ask["all_badges"]) = (json!(1), json!(true));
        cx.spawn(async move |this, cx| {
            let got = cx.background_executor().spawn(async move { link.call("file.tree", ask) }).await;
            this.update(cx, |files, cx| {
                // One asked since has the last word.
                if files.marks != nth {
                    return;
                }
                match got {
                    Ok(mut out) => files.badges = serde_json::from_value(out["badges"].take()).unwrap_or_default(),
                    Err(refused) if refused.code == "bus.schema" => {
                        files.plain = true;
                        files.list(files.folders(), cx);
                    }
                    // Not read this time: they stay as they were.
                    Err(_) => return,
                }
                files.lay();
                cx.notify();
            }).ok();
        }).detach();
    }

    /// The folders listed and open, and the root.
    fn folders(&self) -> Vec<String> {
        self.open.iter().filter(|folder| self.listed.contains_key(*folder)).cloned().chain([String::new()]).collect()
    }

    /// The tree as the rows in view: every listed folder that is open, in order.
    fn lay(&mut self) {
        fn walk(files: &Files, folder: &str, depth: usize, rows: &mut Vec<Row>) {
            for entry in files.listed.get(folder).into_iter().flatten() {
                let is_folder = entry.kind == EntryKind::Dir;
                rows.push(Row { depth, path: entry.path.clone(), name: entry.name.clone().into(), folder: is_folder, badge: files.badges.get(&entry.path).or(entry.badge.as_ref()).cloned() });
                if is_folder && files.open.contains(&entry.path) {
                    walk(files, &entry.path, depth + 1, rows);
                }
            }
        }
        let mut rows = Vec::new();
        walk(self, "", 0, &mut rows);
        self.rows = rows;
    }

    /// Something changed in the folder: a moment after this is next drawn, the open folders
    /// are listed again and the file in view is read again.
    pub fn changed(&mut self, cx: &mut Context<Self>) {
        self.stale = true;
        cx.notify();
    }

    fn refresh(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        if self.stale && self.soon.is_none() {
            self.soon = Some(cx.spawn_in(window, async move |this, cx| {
                cx.background_executor().timer(Duration::from_millis(400)).await;
                this.update_in(cx, |files, window, cx| {
                    files.soon = None;
                    files.stale = false;
                    files.list(files.folders(), cx);
                    files.mark(cx);
                    // Any open file may be what changed: the one in view is read now, the others
                    // when they are shown.
                    files.files.iter_mut().for_each(|file| file.stale = true);
                    files.look(window, cx);
                }).ok();
            }));
        }
    }

    fn fold(&mut self, folder: String, cx: &mut Context<Self>) {
        if !self.open.remove(&folder) {
            self.open.insert(folder.clone());
            // Closed, it was not listed again when the folder changed: it shows as it was read
            // and is read again now.
            self.list(vec![folder], cx);
        }
        self.lay();
        cx.notify();
    }

    /// The file in view is read again when the folder changed since it was read.
    fn look(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        if let Some(file) = self.files.get_mut(self.at).filter(|file| file.stale) {
            file.stale = false;
            let path = file.path.clone();
            self.read(path, window, cx);
        }
    }

    /// Shows a file: the one already open, or a new one read from the folder.
    pub fn show(&mut self, path: String, window: &mut Window, cx: &mut Context<Self>) {
        if let Some(at) = self.files.iter().position(|file| file.path == path) {
            self.at = at;
            self.look(window, cx);
        } else {
            if self.files.len() >= OPEN {
                self.files.remove(0);
            }
            self.files.push(Opened { path: path.clone(), text: None, colours: Colours::default(), player: None, model: None, note: None, stale: false });
            self.at = self.files.len() - 1;
            self.read(path, window, cx);
        }
        // Its key is in view, however many are open.
        self.strip.scroll_to_item(self.at);
        cx.notify();
    }

    fn read(&mut self, path: String, window: &mut Window, cx: &mut Context<Self>) {
        let (link, mut ask) = (self.link.clone(), self.place());
        ask["path"] = json!(path);
        ask["max_bytes"] = json!(MOST);
        cx.spawn_in(window, async move |this, cx| {
            let named = language(&path);
            let run = cx.background_executor().clone();
            let (got, at, words) = run.spawn(async move {
                let got = link.call("file.read", ask);
                let at = got.as_ref().ok().and_then(|out| std::fs::metadata(out["path"].as_str()?).ok()?.modified().ok());
                let words = got.as_ref().ok().and_then(|out| out["text"].as_str().map(str::to_string));
                (got, at, words)
            }).await;
            // The words in view already, or none in view yet.
            let (same, first) = this.read_with(cx, |files, cx| {
                let shown = files.files.iter().find(|file| file.path == path).and_then(|file| file.text.as_ref());
                (shown.zip(words.as_ref()).is_some_and(|(shown, words)| shown.read(cx).text() == words.as_str()), shown.is_none())
            }).unwrap_or((true, false));
            // A file is shown with its colours. One long enough that they take a moment is shown
            // without them until they come; read again, it stands as it was until then.
            let soon = if words.as_ref().is_some_and(|words| words.len() > LONG) { Duration::ZERO } else { SOON };
            let mut colouring = words.filter(|_| !same).map(|words| run.spawn(async move { coloured(named, &words) }));
            let mut coloured = None;
            if let Some(task) = &mut colouring {
                let made = if first {
                    let mut late = run.timer(soon);
                    std::future::poll_fn(|cx| match Pin::new(&mut *task).poll(cx) {
                        Poll::Ready(made) => Poll::Ready(Some(made)),
                        Poll::Pending => Pin::new(&mut late).poll(cx).map(|_| None),
                    }).await
                } else {
                    Some(task.await)
                };
                if let Some(made) = made {
                    (coloured, colouring) = (made, None);
                }
            }
            let named = path.clone();
            this.update_in(cx, |files, window, cx| {
                let Some(file) = files.files.iter_mut().find(|file| file.path == path) else { return };
                match got {
                    Ok(out) => {
                        let (bytes, cut) = (out["size"].as_u64().unwrap_or(0), out["truncated"].as_bool().unwrap_or(false));
                        let video = out["path"].as_str().filter(|_| out["mime"].as_str().is_some_and(|mime| mime.starts_with("video/")));
                        let model = out["path"].as_str().filter(|_| out["mime"].as_str().is_some_and(|mime| mime.starts_with("model/")) && crate::model::is_model(&path));
                        if out["text"].is_null() && let Some(on_disk) = model {
                            match &mut file.model {
                                Some((stamp, model)) if *stamp != (bytes, at) => {
                                    *stamp = (bytes, at);
                                    model.update(cx, |model, cx| model.again(cx));
                                }
                                Some(_) => {}
                                None => {
                                    let on_disk = std::path::PathBuf::from(on_disk);
                                    file.model = Some(((bytes, at), cx.new(|cx| crate::model::ModelView::new(on_disk, cx))));
                                }
                            }
                            (file.text, file.note, file.player) = (None, None, None);
                            cx.notify();
                            return;
                        }
                        file.model = None;
                        if out["text"].is_null() && let Some(on_disk) = video {
                            // Read again after a change in the folder: the same video plays on;
                            // one written again is another video, and the old one stops.
                            if file.player.as_ref().is_none_or(|(stamp, _)| *stamp != (bytes, at)) {
                                let on_disk = std::path::PathBuf::from(on_disk);
                                file.player = Some(((bytes, at), cx.new(|_| Player::new(on_disk, false, None))));
                            }
                            (file.text, file.note) = (None, None);
                            cx.notify();
                            return;
                        }
                        file.player = None;
                        match out["text"].as_str() {
                            Some(text) => {
                                file.note = cut.then(|| format!("Its first {} of {}.", size(MOST), size(bytes)).into());
                                file.colours.bring(coloured);
                                match &file.text {
                                    // Read again after a change: the same view, new words, at the
                                    // place it was read to and with what was selected in it.
                                    Some(shown) if shown.read(cx).value() != text => shown.update(cx, |shown, cx| {
                                        let (place, picked) = (shown.scroll_offset(), shown.selected_range());
                                        shown.set_value(text.to_string(), window, cx);
                                        // The selection first: setting it scrolls to its caret,
                                        // which the place, set last, overrides.
                                        if picked.end <= text.len() {
                                            shown.set_selected_range(picked, cx);
                                        }
                                        shown.set_scroll_offset(place, cx);
                                    }),
                                    Some(_) => {}
                                    None => {
                                        let (text, colours) = (text.to_string(), file.colours.factory());
                                        file.text = Some(cx.new(|cx| {
                                            let mut shown = EditorState::new(window, cx).language(language(&path)).line_number(true).soft_wrap(false).default_value(text);
                                            shown.ensure_highlighter_factory(colours);
                                            shown
                                        }));
                                    }
                                }
                            }
                            None => {
                                file.text = None;
                                file.note = Some(format!("Not text: {}, {}.", out["mime"].as_str().unwrap_or("a file"), size(bytes)).into());
                            }
                        }
                    }
                    Err(refused) => (file.text, file.player, file.model, file.note) = (None, None, None, Some(refused.message.into())),
                }
                cx.notify();
            }).ok();
            if let Some(coloured) = match colouring {
                Some(colouring) => colouring.await,
                None => None,
            } {
                this.update(cx, |files, cx| {
                    if let Some(file) = files.files.iter().find(|file| file.path == named) && let Some(shown) = &file.text {
                        let colours = file.colours.clone();
                        shown.update(cx, |shown, cx| colours.late(coloured, shown, cx));
                    }
                }).ok();
            }
        }).detach();
    }

    fn close(&mut self, at: usize, window: &mut Window, cx: &mut Context<Self>) {
        if at < self.files.len() {
            self.files.remove(at);
            self.at = shown_after(at, self.at, self.files.len());
            // The one shown in its place may have changed while another was.
            self.look(window, cx);
        }
        cx.notify();
    }

    fn rows(&mut self, range: Range<usize>, cx: &mut Context<Self>) -> Vec<AnyElement> {
        let shown = self.files.get(self.at).map(|file| file.path.clone());
        range.filter_map(|at| {
            let row = self.rows.get(at)?;
            let (path, indent) = (row.path.clone(), 8. + 14. * row.depth as f32);
            Some(if row.folder {
                let open = self.open.contains(&row.path);
                div().id(("folder", at)).w_full().h(px(26.)).pl(px(indent)).pr(px(8.)).flex().items_center().gap(px(6.)).rounded(px(6.)).cursor_pointer()
                    .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
                    .text_size(px(13.)).text_color(rgb(if row.badge.is_some() { 0xE0C28A } else { 0xCFCFCF })).hover(|s| s.bg(rgb(HOVER)))
                    .child(icon(if open { "chevron-down" } else { "chevron-right" }, 12, INK3))
                    .child(div().flex_1().min_w_0().truncate().child(row.name.clone()))
                    .children(row.badge.is_some().then(|| div().size(px(5.)).flex_none().rounded_full().bg(rgb(WAIT))))
                    .on_click(cx.listener(move |files, _, _, cx| files.fold(path.clone(), cx)))
                    .into_any_element()
            } else {
                let badge = row.badge.as_deref().map(|badge| match badge {
                    "A" => ("A", LIVE),
                    "?" => ("U", LIVE),
                    "D" => ("D", HELD),
                    other => (if other == "M" { "M" } else { "R" }, WAIT),
                });
                let named = language(&row.path);
                file_row(("file", at), &row.path, shown.as_ref() == Some(&row.path), indent + 18.)
                    .on_hover(move |over, _, cx| if *over { expect(named, cx) })
                    .children(badge.map(|(letter, color)| div().w(px(10.)).flex_none().font_family(MONO).text_size(px(11.)).text_color(rgb(color)).child(letter)))
                    .on_click(cx.listener(move |files, _, window, cx| files.show(path.clone(), window, cx)))
                    .into_any_element()
            })
        }).collect()
    }

    /// The files open, as keys to switch between and close.
    fn opened(&self, cx: &mut Context<Self>) -> impl IntoElement {
        let mut strip = div().id("opened").w_full().h(px(36.)).flex_none().flex().items_center().gap(px(2.)).px(px(6.)).border_b_1().border_color(edge()).overflow_x_scroll().track_scroll(&self.strip);
        for (at, file) in self.files.iter().enumerate() {
            let on = at == self.at;
            let (glyph, color) = kinds::of(&file.path);
            let name = file.path.rsplit('/').next().unwrap_or(&file.path).to_string();
            strip = strip.child(div().id(("opened", at)).h(px(26.)).pl(px(8.)).pr(px(4.)).flex().flex_none().items_center().gap(px(6.)).rounded(px(6.)).cursor_pointer()
                .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
                .text_size(px(12.5)).text_color(rgb(if on { INK } else { INK2 }))
                .when(on, |key| key.bg(rgb(SELECTED)))
                .when(!on, |key| key.hover(|s| s.text_color(rgb(INK))))
                .child(icon(glyph, 14, color))
                .child(SharedString::from(name))
                .child(div().id(("close", at)).size(px(18.)).flex().flex_none().items_center().justify_center().rounded(px(5.)).hover(|s| s.bg(rgb(HOVER)))
                    .child(icon("x", 11, INK3))
                    .on_click(cx.listener(move |files, _, window, cx| {
                        cx.stop_propagation();
                        files.close(at, window, cx);
                    })))
                .on_click(cx.listener(move |files, _, window, cx| {
                    files.at = at;
                    files.look(window, cx);
                    cx.notify();
                })));
        }
        strip
    }

    /// The file in view: where it is, and its lines.
    fn file(&self, cx: &mut Context<Self>) -> Div {
        let pane = div().flex_1().min_w_0().h_full().flex().flex_col().border_l_1().border_color(edge());
        let Some(file) = self.files.get(self.at) else {
            return pane.child(div().p(px(16.)).text_size(px(12.5)).text_color(rgb(INK3)).child("Pick a file to read it."));
        };
        let mut crumbs = div().w_full().h(px(28.)).flex_none().flex().items_center().gap(px(6.)).px(px(14.)).font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).overflow_hidden();
        let parts: Vec<&str> = file.path.split('/').collect();
        for (nth, part) in parts.iter().enumerate() {
            let last = nth + 1 == parts.len();
            crumbs = crumbs.child(div().flex_none().when(last, |part| part.text_color(rgb(INK2))).child(SharedString::from(part.to_string())))
                .children((!last).then(|| icon("chevron-right", 10, 0x5E5E5E)));
        }
        pane.child(self.opened(cx)).child(crumbs)
            .children(file.note.clone().map(|note| div().px(px(14.)).py(px(4.)).text_size(px(12.)).text_color(rgb(INK3)).child(note)))
            .child(div().flex_1().min_h_0().w_full().children(file.player.as_ref().map(|(_, player)| player.clone()))
                .children(file.model.as_ref().map(|(_, model)| model.clone()))
                .children(file.text.as_ref().map(|text| crate::theme::shows(crate::theme::named("file", &file.path), Editor::new(text).readonly(true).appearance(false).bordered(false).h(relative(1.))))))
    }
}

impl Render for Files {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        self.refresh(window, cx);
        if !self.rows.is_empty() {
            crate::times::shown("files", "");
        }
        if let Some(file) = self.files.get(self.at).filter(|file| file.text.is_some()) {
            crate::times::shown("file", &file.path);
        }
        let tree = uniform_list("tree", self.rows.len(), cx.processor(|files: &mut Files, range: Range<usize>, _, cx| files.rows(range, cx)))
            .track_scroll(&self.scroll).flex_1().min_h_0().w_full().px(px(8.));
        div().size_full().flex().border_t_1().border_color(edge())
            .child(div().w(relative(0.36)).min_w(px(180.)).max_w(px(300.)).h_full().flex_none().flex().flex_col()
                .child(div().w_full().h(px(36.)).flex_none().flex().items_center().gap(px(8.)).px(px(16.))
                    .child(div().flex_none().text_size(px(13.)).font_weight(FontWeight::MEDIUM).child(self.title.clone()))
                    .child(div().flex_1().min_w_0().truncate().font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(self.branch.clone())))
                .children(self.error.clone().map(|error| div().px(px(16.)).py(px(4.)).text_size(px(12.)).text_color(rgb(HELD)).child(SharedString::from(error))))
                .child(tree))
            .child(self.file(cx))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_file_is_coloured_by_its_ending_and_sized_as_a_person_reads_it() {
        assert_eq!((language("src/main.rs"), language("a/b.test.tsx"), language("Makefile"), language("x.d/notes")), ("rust", "tsx", "text", "text"));
        assert_eq!((size(512), size(2048), size(3 * 1024 * 1024 / 2)), ("512 B".to_string(), "2 KB".to_string(), "1.5 MB".to_string()));
    }

    #[test]
    fn closing_a_file_leaves_the_one_shown_in_view() {
        // A, B, C with C shown: closing A leaves B, C, and C is still the one shown.
        assert_eq!(shown_after(0, 2, 2), 1);
        // Closing a later one changes nothing; closing the one shown shows the next, or the last.
        assert_eq!((shown_after(2, 0, 2), shown_after(1, 1, 2), shown_after(2, 2, 2), shown_after(0, 0, 0)), (0, 1, 1, 0));
    }
}

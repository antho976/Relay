//! A comic's novel (2026-12-07): the web novel a series was drawn from, on the series' own page
//! beside its chapters, read as a book is. The owner asked for it for a story whose novel is
//! finished while its comic is on a break.
//!
//! - **Finding one**: Search has an option under its field, Comics | Novels. A novel whose title
//!   is one of your series' says "Novel of …" with Add; a series' ⋯ → "Find its novel" searches
//!   for that series, and then any result can be added to it. The server asks the novel site once
//!   per search (leaf-server's `novel.rs`); nothing here names the site.
//! - **On the series page**: a third tab, Novel, with how many chapters are read and saved on
//!   this phone, a row per chapter (read ones dimmed) and the bottom key continuing where you
//!   are in it.
//! - **Reading**: the book reader ([`crate::book`]), each chapter a section; Contents lists them.
//!   A chapter not on this phone yet stands as its title and a line saying it is on its way, and
//!   fills in where it is when its text comes.
//! - **Kept ahead, by itself**: the server keeps the next chapters after your place fetched, one
//!   at a time within the site's budget, each once for good. This phone takes the next [`AHEAD`]
//!   from the server as they are ready ([`tick`]: one request at a time, to your server alone),
//!   so they read with no connection. Only the chapter being opened is fetched at once.
//!
//! - **Your place from the comic** (2026-12-10): [`Find`] asks whether the comic has got as far
//!   as a chapter's opening, halving what is left with each answer, and reading goes on from
//!   the place found. The list's order turns round from the key by its count.
//!
//! - **Your own copy** (2026-12-10): a book on the shelf (an EPUB or a text file) can stand as a
//!   series' novel instead: "Find its novel" offers "Use a book from your shelf". The Novel tab
//!   then lists the book's contents and opens the book itself, with its own place, highlights
//!   and reading time, as from the shelf. The link is this phone's (`novel_books` in its config);
//!   nothing of it reaches the server or any site.
//!
//! The place is kept on the phone (`novels/<series>/state.json`) and sent to the server; the newer
//! of the two wins. A chapter is read once you scroll on into the next.

use std::collections::{HashMap, HashSet};
use std::path::{Path, PathBuf};
use std::sync::Arc;
use std::sync::mpsc::{Receiver, Sender, channel};

use leaf_proto::{NovelBrief, NovelDetail, NovelHit, NovelPlace, NovelProgress};
use serde::{Deserialize, Serialize};

use crate::app::{App, Loaded, Route};
use crate::book::BookReader;
use crate::cx;
use crate::draw::{Text, WIDTH};
use crate::epub::{Block, Doc, Kind, Section, TocEntry};
use crate::kit::{self, Kb};
use crate::net::{Fail, Job};
use crate::shelf::Place;
use crate::strip::{Item, Pos};
use crate::theme::{self as t, COVER_R, PAD, ty};

/// Chapters from where you are that this phone takes from the server as they are ready.
pub const AHEAD: usize = 10;
/// A chapter not ready (or that failed) is asked for again after this long, while its novel shows.
const AGAIN_NS: u64 = 30_000_000_000;
/// The place is sent to the server at most this often while reading (and when the reader closes).
const REPORT_NS: u64 = 15_000_000_000;
/// A novel search goes this long after the last key (each one is a request to the novel site).
pub const PAUSE_NS: u64 = 1_200_000_000;
/// A chapter's row on the series page.
pub const ROW_H: f32 = 58.0;

pub fn dir(data: &Path, series: i64) -> PathBuf {
    data.join("novels").join(series.to_string())
}

pub fn detail_file(data: &Path, series: i64) -> PathBuf {
    dir(data, series).join("detail.json")
}

fn local_file(data: &Path, series: i64) -> PathBuf {
    dir(data, series).join("state.json")
}

/// Where a chapter's text is kept, by its key (letters, digits and `-` only).
pub fn text_file(data: &Path, series: i64, key: &str) -> Option<PathBuf> {
    let ok = !key.is_empty() && key.len() <= 120 && key.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'-');
    ok.then(|| dir(data, series).join(format!("t-{key}.json")))
}

/// The chapters whose text this phone holds (a worker's question: it lists a folder).
pub fn held_keys(data: &Path, series: i64) -> Vec<String> {
    let Ok(rd) = std::fs::read_dir(dir(data, series)) else { return Vec::new() };
    rd.flatten().filter_map(|e| e.file_name().to_str().and_then(|n| n.strip_prefix("t-")).and_then(|n| n.strip_suffix(".json")).map(str::to_string)).collect()
}

/// A chapter's text on this phone.
#[derive(Serialize, Deserialize)]
pub struct Kept {
    pub name: String,
    pub paras: Vec<String>,
}

/// What this phone keeps of a novel beside its texts: its own place, the chapters read here that
/// the server has not heard of yet, and your reading speed in it.
#[derive(Serialize, Deserialize, Default, Clone, Debug, PartialEq)]
#[serde(default)]
pub struct Local {
    pub place: Option<NovelPlace>,
    pub read: Vec<u32>,
    pub cpm: f32,
}

impl Local {
    pub fn read(data: &Path, series: i64) -> Local {
        std::fs::read(local_file(data, series)).ok().and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or_default()
    }
}

/// What this phone knows over what the server said: chapters read here, and the newer place.
/// The place kept here follows, so the two agree from then on.
pub fn apply(d: &mut NovelDetail, local: &mut Local) {
    for n in &local.read {
        if let Some(c) = d.chapters.get_mut(*n as usize) {
            c.read = true;
        }
    }
    if let Some(p) = local.place
        && (p.chapter as usize) < d.chapters.len()
        && d.place.is_none_or(|s| p.at >= s.at)
    {
        d.place = Some(p);
    }
    local.place = d.place;
}

/// A change to the open novel's text, made where the reader can reach its document.
enum Patch {
    Text(Vec<String>),
    /// Why the chapter isn't here yet, in words.
    Note(String),
}

/// Search's Novels option.
#[derive(Default)]
pub struct Search {
    /// The words last sent, and what came back.
    pub asked: Option<String>,
    pub results: Option<Result<Vec<NovelHit>, String>>,
    /// "Find its novel" on a series' page: every result is added to that series.
    pub target: Option<i64>,
    /// A novel being added: (series, its page).
    pub adding: Option<(i64, String)>,
    typed: String,
    typed_ns: u64,
}

pub struct Novels {
    /// Series with a novel: how long it is, how far you are (the library says so).
    pub brief: HashMap<i64, NovelBrief>,
    pub detail: HashMap<i64, Loaded<NovelDetail>>,
    /// Chapters whose text this phone holds, by key.
    held: HashMap<i64, HashSet<String>>,
    local: HashMap<i64, Local>,
    /// The one text being asked for.
    out: Option<(i64, u32)>,
    /// Chapters not to ask for again before a time (ns), with why they didn't come.
    wait: HashMap<(i64, u32), (u64, Option<String>)>,
    /// The novel open in the reader, and the chapter the top of the screen is in.
    pub reading: Option<(i64, u32)>,
    patches: Vec<(i64, u32, Patch)>,
    /// A series' page opens on its Novel tab (a novel was just added to it).
    pub open_tab: Option<i64>,
    reported_ns: u64,
    pub search: Search,
    /// A book on the shelf standing as a series' novel (your own copy): series to book.
    pub books: HashMap<i64, i64>,
    /// The picker of shelf books is open, for this series.
    pub pick: Option<i64>,
    /// Books are being imported from the picker: the series, and how many books the shelf had.
    importing: Option<(i64, usize)>,
    /// A book being read for its contents: the book, and its worker's answer.
    book_rx: Option<(i64, Receiver<Result<Doc, String>>)>,
    /// Books that could not be read, with why.
    book_error: HashMap<i64, String>,
    /// The thread that writes each novel's `state.json`.
    tx: Sender<(PathBuf, Vec<u8>)>,
    /// Your place is being found from the comic ([`Find`]): its sheet is over the series' page.
    pub find: Option<Find>,
}

impl Default for Novels {
    fn default() -> Novels {
        let (tx, rx) = channel::<(PathBuf, Vec<u8>)>();
        let _ = std::thread::Builder::new().name("leaf-novels".into()).spawn(move || {
            while let Ok((path, bytes)) = rx.recv() {
                if let Some(d) = path.parent() {
                    let _ = std::fs::create_dir_all(d);
                }
                let _ = crate::net::write_atomic(&path, &bytes);
            }
        });
        Novels { brief: HashMap::new(), detail: HashMap::new(), held: HashMap::new(), local: HashMap::new(), out: None, wait: HashMap::new(), reading: None, patches: Vec::new(), open_tab: None, reported_ns: 0, search: Search::default(), books: HashMap::new(), pick: None, importing: None, book_rx: None, book_error: HashMap::new(), tx, find: None }
    }
}

impl Novels {
    /// With the books this phone's config says stand as a series' novel.
    pub fn with_books(books: &[(i64, i64)]) -> Novels {
        Novels { books: books.iter().copied().collect(), ..Default::default() }
    }

    /// The series has a novel, as far as this phone knows.
    pub fn has(&self, series: i64) -> bool {
        self.brief.contains_key(&series) || self.detail.get(&series).is_some_and(|l| l.data.is_some()) || self.books.contains_key(&series)
    }

    /// The book of yours that stands as the series' novel.
    pub fn book_of(&self, series: i64) -> Option<i64> {
        self.books.get(&series).copied()
    }

    /// The series is gone: its book is a book again, no more.
    pub fn unlink(&mut self, series: i64) -> Option<i64> {
        self.books.remove(&series)
    }

    /// Two series made one: the book of the one let go of goes to the one kept, unless it has one.
    pub fn merged(&mut self, other: i64, keep: i64) {
        if let Some(b) = self.books.remove(&other) {
            self.books.entry(keep).or_insert(b);
        }
    }

    pub fn of(&self, series: i64) -> Option<&NovelDetail> {
        self.detail.get(&series)?.data.as_ref()
    }

    /// This phone holds the chapter's text.
    pub fn held(&self, series: i64, key: &str) -> bool {
        self.held.get(&series).is_some_and(|h| h.contains(key))
    }

    /// What the library said of a series' novel (None: it has none).
    pub fn said(&mut self, series: i64, brief: Option<NovelBrief>) {
        match brief {
            Some(b) => {
                self.brief.insert(series, b);
            }
            None => self.forget(series),
        }
    }

    /// The series has no novel any more (or is another series now).
    pub fn forget(&mut self, series: i64) {
        self.brief.remove(&series);
        self.detail.remove(&series);
        self.held.remove(&series);
        self.local.remove(&series);
        self.wait.retain(|k, _| k.0 != series);
        self.patches.retain(|p| p.0 != series);
    }

    fn keep_local(&mut self, data: &Path, series: i64) {
        if let Some(l) = self.local.get(&series) {
            let _ = self.tx.send((local_file(data, series), serde_json::to_vec(l).unwrap_or_default()));
        }
    }

    fn count(&mut self, series: i64) {
        if let Some(d) = self.detail.get(&series).and_then(|l| l.data.as_ref()) {
            self.brief.insert(series, NovelBrief { chapters: d.chapters.len() as u32, read: d.chapters.iter().filter(|c| c.read).count() as u32 });
        }
    }
}

/// Why a chapter (or a search) didn't come, in words with no source's name.
fn why(f: &Fail, label: &str) -> String {
    match f {
        _ if f.out_of_reach() => "You're offline".to_string(),
        Fail::Answer(_, msg) if msg.contains("busy") => "Your server is asking the site as often as it may. Try again in a moment.".to_string(),
        Fail::Answer(_, msg) => match crate::settings::error_words(msg) {
            Some(w) => w.to_string(),
            None => f.words(label),
        },
        _ => f.words(label),
    }
}

impl Novels {
    /// For screenshots and tests: a series' novel as if the server had answered, with the
    /// chapters whose text this phone holds.
    pub fn seed(&mut self, d: NovelDetail, held: &[String]) {
        let series = d.series;
        self.held.insert(series, held.iter().cloned().collect());
        let l = self.detail.entry(series).or_default();
        l.data = Some(d);
        l.live = true;
        self.count(series);
    }

    /// For screenshots and tests: the novels a search found.
    pub fn seed_search(&mut self, q: &str, hits: Vec<NovelHit>) {
        self.search.asked = Some(q.to_string());
        self.search.typed = q.to_string();
        self.search.results = Some(Ok(hits));
    }
}

// The answers (from `App::take_answers`).

pub fn on_search(app: &mut App, q: String, r: Result<Vec<NovelHit>, Fail>, label: &str) {
    let st = &mut app.novels.search;
    if st.asked.as_deref() == Some(q.as_str()) {
        st.results = Some(r.map_err(|f| why(&f, label)));
    }
}

pub fn on_detail(app: &mut App, series: i64, cached: bool, result: Result<Option<NovelDetail>, Fail>, held: Option<(Vec<String>, Local)>, label: &str) {
    let nv = &mut app.novels;
    if let Some((keys, local)) = held {
        nv.held.entry(series).or_insert_with(|| keys.into_iter().collect());
        nv.local.entry(series).or_insert(local);
    }
    match result {
        // The copy on disk is never newer than the one in hand.
        Ok(Some(_)) if cached && nv.of(series).is_some() => {}
        Ok(Some(mut d)) => {
            apply(&mut d, nv.local.entry(series).or_default());
            let l = nv.detail.entry(series).or_default();
            l.data = Some(d);
            if !cached {
                l.live = true;
                l.error = None;
                l.loading = false;
            }
            nv.count(series);
            if !cached {
                // What the server has not heard of yet (read with no connection).
                report(app, series, true);
            }
        }
        Ok(None) if cached => {}
        // The server says it has none: taken away from another phone.
        Ok(None) => nv.forget(series),
        Err(f) => {
            let l = nv.detail.entry(series).or_default();
            l.loading = false;
            l.error = Some(why(&f, label));
        }
    }
}

pub fn on_attached(app: &mut App, series: i64, url: &str, r: Result<NovelDetail, Fail>, label: &str) {
    app.novels.search.adding = None;
    match r {
        Ok(d) => {
            let nv = &mut app.novels;
            nv.forget(series);
            let l = nv.detail.entry(series).or_default();
            l.data = Some(d);
            l.live = true;
            nv.count(series);
            if let Some(Ok(list)) = &mut nv.search.results {
                for h in list.iter_mut() {
                    if h.url == url {
                        h.attached = true;
                        h.series = Some(series);
                    } else if h.series == Some(series) {
                        h.attached = false;
                    }
                }
            }
            nv.search.target = None;
            let title = app.series_title(series);
            app.toast(&if title.is_empty() { "Novel added".to_string() } else { format!("Novel added to {title}") });
            show_on_series(app, series);
        }
        Err(f) => app.toast(&format!("Not added: {}", lower_first(&why(&f, label)))),
    }
}

pub fn on_detached(app: &mut App, series: i64, r: Result<(), Fail>, label: &str) {
    match r {
        Ok(()) => {
            app.novels.forget(series);
            app.st.series.novel = false;
            app.toast("Its novel is removed");
        }
        Err(f) => app.toast(&format!("Not removed: {}", lower_first(&why(&f, label)))),
    }
}

pub fn on_text(app: &mut App, series: i64, n: u32, r: Result<Option<Vec<String>>, Fail>, label: &str) {
    let now = app.now_ns;
    let nv = &mut app.novels;
    if let Some(f) = nv.find.as_mut().filter(|f| f.series == series && f.asked == Some(n)) {
        f.asked = None;
        match &r {
            Ok(Some(paras)) => f.shown = Some((n, Ok(paras.iter().filter(|p| !p.trim().is_empty()).take(FIND_PARAS).cloned().collect()))),
            // In the server's line already: asked for again in a moment.
            Ok(None) => f.again_ns = now + FIND_AGAIN_NS,
            Err(e) => f.shown = Some((n, Err(why(e, label)))),
        }
    }
    if nv.out == Some((series, n)) {
        nv.out = None;
    }
    let reading = nv.reading.is_some_and(|r| r.0 == series);
    match r {
        Ok(Some(paras)) => {
            let key = nv.detail.get_mut(&series).and_then(|l| l.data.as_mut()).and_then(|d| d.chapters.get_mut(n as usize)).map(|c| {
                c.kept = true;
                c.key.clone()
            });
            if let Some(k) = key {
                nv.held.entry(series).or_default().insert(k);
            }
            nv.wait.remove(&(series, n));
            if reading {
                nv.patches.push((series, n, Patch::Text(paras)));
            }
        }
        Ok(None) => {
            nv.wait.insert((series, n), (now + AGAIN_NS, None));
        }
        Err(f) => {
            // The list changed under this phone: read again.
            let stale = matches!(&f, Fail::Answer(409, _));
            let words = why(&f, label);
            nv.wait.insert((series, n), (now + AGAIN_NS, Some(words.clone())));
            if reading {
                nv.patches.push((series, n, Patch::Note(format!("This chapter didn't come: {}. Leaf tries again in a moment.", lower_first(words.trim_end_matches('.'))))));
            }
            if stale {
                app.ask(Job::Novel(series));
            }
        }
    }
}

pub fn on_progress(app: &mut App, series: i64, sent: NovelProgress, r: Result<(), Fail>) {
    if r.is_err() {
        return;
    }
    // Heard: those chapters are the server's to say from now on.
    let nv = &mut app.novels;
    if let Some(l) = nv.local.get_mut(&series) {
        let before = l.read.len();
        l.read.retain(|n| !sent.read.contains(n));
        if l.read.len() != before {
            nv.keep_local(&app.data, series);
        }
    }
}

/// Send the place and the chapters read here to the server: at once (`now`: the reader closed, a
/// chapter was finished, the server just answered) or at most every [`REPORT_NS`].
fn report(app: &mut App, series: i64, now: bool) {
    let nv = &mut app.novels;
    let Some(l) = nv.local.get(&series) else { return };
    if l.place.is_none() && l.read.is_empty() {
        return;
    }
    if !now && app.now_ns < nv.reported_ns + REPORT_NS {
        return;
    }
    nv.reported_ns = app.now_ns;
    let p = NovelProgress { place: l.place, read: l.read.clone(), unread: Vec::new() };
    app.ask(Job::NovelProgress(series, p));
}

/// Once a frame: the next chapter this phone lacks, from where you are, is asked of the server,
/// one at a time, while a novel is open in the reader or on its series' page. Only the chapter
/// being read is fetched at once; the others come as the server has them ready.
pub fn tick(app: &mut App) {
    tick_books(app);
    tick_find(app);
    if app.novels.out.is_some() || app.server.is_none() || app.shot {
        return;
    }
    let (series, from, reading) = match (app.book.as_ref().and_then(|b| b.novel), app.route()) {
        (Some(s), Route::Book) => (s, app.novels.reading.filter(|r| r.0 == s).map_or(0, |r| r.1), true),
        (_, Route::Series(id)) if app.st.series.novel => match app.novels.of(*id) {
            Some(d) => (*id, leaf_proto::novel_resume(d), false),
            None => return,
        },
        _ => return,
    };
    let now = app.now_ns;
    let nv = &app.novels;
    let Some(d) = nv.of(series) else { return };
    let mut ask = None;
    for c in d.chapters.iter().skip(from as usize).take(AHEAD) {
        if nv.held(series, &c.key) {
            continue;
        }
        if let Some((until, _)) = nv.wait.get(&(series, c.n))
            && now < *until
        {
            let until = *until;
            app.wake_at(until);
            return;
        }
        ask = Some((c.n, c.key.clone(), reading && c.n == from));
        break;
    }
    if let Some((n, key, at_once)) = ask {
        app.novels.out = Some((series, n));
        app.ask(Job::NovelText(series, n, key, at_once));
    }
}

// The reader.

fn section(name: &str, paras: Option<&[String]>, note: &str) -> Section {
    let block = |kind: Kind, text: &str| Block { kind, text: text.to_string(), spans: Vec::new(), links: Vec::new(), at: 0 };
    let mut blocks = vec![block(Kind::Heading(2), name)];
    match paras {
        Some(p) => blocks.extend(p.iter().map(|t| block(Kind::Para, t))),
        // A chapter not here is its name alone, unless there is something to say of it.
        None if !note.is_empty() => blocks.push(block(Kind::Para, note)),
        None => {}
    }
    // `href` says whether the text is here ("t") or only its stand-in ("").
    Section { blocks, href: if paras.is_some() { "t".into() } else { String::new() } }
}

const ON_ITS_WAY: &str = "This chapter is on its way.";

/// The novel as a book: a section per chapter, its name as the heading, then its paragraphs; a
/// chapter this phone doesn't hold is its name alone (the one being read says it is on its way:
/// [`on_its_way`]). Read on a worker (it opens a file per chapter held).
pub fn build(data: &Path, series: i64, title: &str, chapters: &[(String, String)]) -> Doc {
    let mut doc = Doc { title: title.to_string(), ..Doc::default() };
    for (i, (key, name)) in chapters.iter().enumerate() {
        let kept: Option<Kept> = text_file(data, series, key).and_then(|f| std::fs::read(f).ok()).and_then(|b| serde_json::from_slice(&b).ok());
        let paras = kept.as_ref().map(|k| k.paras.as_slice()).filter(|p| !p.is_empty());
        doc.sections.push(section(name, paras, ""));
        doc.toc.push(TocEntry { title: name.clone(), level: 1, section: i as u32, block: 0 });
    }
    if doc.sections.is_empty() {
        doc.sections.push(Section::default());
    }
    doc.count();
    doc
}

/// The chapter the screen is in isn't on this phone: it says so, until its text (or why it
/// didn't come) takes the line's place.
fn on_its_way(nv: &mut Novels, series: i64, n: u32) {
    let held = nv.of(series).and_then(|d| d.chapters.get(n as usize)).is_some_and(|c| nv.held(series, &c.key));
    if !held {
        nv.patches.push((series, n, Patch::Note(ON_ITS_WAY.to_string())));
    }
}

/// The chapter's text is in the document (not its stand-in).
pub fn loaded(doc: &Doc, s: u32) -> bool {
    doc.sections.get(s as usize).is_some_and(|sec| sec.href == "t")
}

/// Open a series' novel in the reader at chapter `n`: at your place when it is in that chapter,
/// else at its start.
pub fn open(app: &mut App, series: i64, n: u32) {
    let Some(d) = app.novels.of(series) else { return };
    if d.chapters.is_empty() {
        return;
    }
    let n = n.min(d.chapters.len() as u32 - 1);
    let place = match d.place {
        Some(p) if p.chapter == n => Place { section: n, block: p.block, byte: p.byte },
        _ => Place { section: n, block: 0, byte: 0 },
    };
    let chapters: Vec<(String, String)> = d.chapters.iter().map(|c| (c.key.clone(), c.name.clone())).collect();
    let title = d.title.clone();
    let (tx, rx) = channel();
    let (data, name) = (app.data.clone(), title.clone());
    let _ = std::thread::Builder::new().name("leaf-novel".into()).spawn(move || {
        let got = std::panic::catch_unwind(|| build(&data, series, &name, &chapters)).map_err(|_| "Leaf couldn't read this novel".to_string());
        let _ = tx.send(got);
        crate::wake::wake();
    });
    let ty_ = crate::book::saved_type(app);
    app.reading_type = ty_;
    app.novels.reading = Some((series, n));
    // Back from the reader, its series' page is still on the novel.
    app.novels.open_tab = Some(series);
    app.novels.patches.retain(|p| p.0 != series);
    // A chapter that failed a moment ago is tried again on opening it.
    app.novels.wait.remove(&(series, n));
    on_its_way(&mut app.novels, series, n);
    app.book = Some(BookReader::open_novel(series, &title, ty_, rx, place));
    app.push(Route::Book);
    app.immersive(true);
}

/// Before the reader's frame: texts that came (and why one didn't) are set into the open novel,
/// where they stand. The screen stays where it is; a chapter you were waiting on shows from its
/// heading.
pub fn patch(app: &mut App, r: &mut BookReader) {
    let Some(series) = r.novel else { return };
    if app.novels.patches.is_empty() {
        return;
    }
    let Some(mut held) = r.doc.take() else { return };
    // The reader holds it alone between frames; were it not so, the texts wait a frame.
    let Some(doc) = Arc::get_mut(&mut held) else {
        r.doc = Some(held);
        return;
    };
    let mut changed = false;
    for (s, n, p) in std::mem::take(&mut app.novels.patches) {
        if s != series {
            continue;
        }
        let Some(sec) = doc.sections.get_mut(n as usize) else { continue };
        let name = sec.blocks.first().map(|b| b.text.clone()).unwrap_or_default();
        match p {
            Patch::Text(paras) if !paras.is_empty() => *sec = section(&name, Some(&paras), ""),
            // A note never replaces a text that is here.
            Patch::Note(words) if sec.href.is_empty() => *sec = section(&name, None, &words),
            _ => continue,
        }
        r.forget_section(n);
        // In it: shown from its heading, wherever in its stand-in the screen was.
        if let Item::Page(at, b) = r.pos.item
            && at as u32 == n
            && (b > 0 || r.pos.off > 0.0)
        {
            r.pos = Pos { item: Item::Page(at, 0), off: 0.0 };
        }
        changed = true;
    }
    if changed {
        doc.count();
    }
    r.doc = Some(held);
}

/// The reader moved (asked at most every few seconds, and when it closes): the place is kept
/// here and sent to the server; a chapter is read once the screen's top is in the next one, or
/// at the novel's end.
pub fn moved(app: &mut App, series: i64, place: Place, doc: &Doc, at_end: bool, closing: bool) {
    let now_ms = crate::shelf::now_ms();
    let was = app.novels.reading.filter(|r| r.0 == series).map_or(place.section, |r| r.1);
    app.novels.reading = Some((series, place.section));
    if was != place.section && !loaded(doc, place.section) {
        on_its_way(&mut app.novels, series, place.section);
    }
    let mut finished: Vec<u32> = Vec::new();
    // Scrolled on from one chapter into the next (a jump through Contents finishes nothing).
    if place.section > was && place.section - was <= 2 {
        finished.extend((was..place.section).filter(|s| loaded(doc, *s)));
    }
    let last = doc.sections.len().saturating_sub(1) as u32;
    if at_end && loaded(doc, last) {
        finished.push(last);
    }
    let nv = &mut app.novels;
    let l = nv.local.entry(series).or_default();
    l.place = Some(NovelPlace { chapter: place.section, block: place.block, byte: place.byte, at: now_ms });
    let mut newly = false;
    if let Some(d) = nv.detail.get_mut(&series).and_then(|x| x.data.as_mut()) {
        d.place = l.place;
        for n in &finished {
            if let Some(c) = d.chapters.get_mut(*n as usize)
                && !c.read
            {
                c.read = true;
                newly = true;
                if !l.read.contains(n) {
                    l.read.push(*n);
                }
            }
        }
    }
    nv.count(series);
    nv.keep_local(&app.data, series);
    report(app, series, newly || closing);
}

impl Novels {
    /// Your reading speed in a series' novel (characters a minute; 0 until known).
    pub fn cpm(&self, series: i64) -> f32 {
        self.local.get(&series).map_or(0.0, |l| l.cpm)
    }
}

pub fn learn_speed(app: &mut App, series: i64, sample: f32) {
    let l = app.novels.local.entry(series).or_default();
    l.cpm = if l.cpm <= 0.0 { sample } else { l.cpm * 0.8 + sample * 0.2 };
}

// The series page's Novel tab.

/// What the tab asks its page to do.
pub enum Act {
    Open(u32),
    /// Your own book: at its place, or at a contents entry.
    Book(Option<crate::shelf::Place>),
    /// The book is gone from the shelf: it is no longer this series' novel.
    Unlink,
    Retry,
    /// Scroll to this content y (your place in the list).
    Jump(f32),
    /// List the chapters the other way round (oldest first, or newest first).
    Flip,
    /// Find where the comic has got to in the novel ([`Find`]).
    Find,
}

/// The bottom key's words and what it opens: "Continue chapter 46: …" or "Read …".
pub fn continue_key(nv: &Novels, shelf: &crate::shelf::Shelf, series: i64) -> Option<(String, Act)> {
    if let Some(id) = nv.book_of(series) {
        let b = shelf.book(id).filter(|b| b.kind != crate::shelf::Kind::Pdf)?;
        let words = match (b.opened_ms > 0, b.chapter.trim()) {
            (true, "") => "Continue the novel".to_string(),
            (true, c) => format!("Continue {}", lower_chapter(c)),
            (false, _) => "Read the novel".to_string(),
        };
        return Some((words, Act::Book(None)));
    }
    site_key(nv, series).map(|(words, n)| (words, Act::Open(n)))
}

/// [`continue_key`] for a novel the server keeps: its words and the chapter it opens.
fn site_key(nv: &Novels, series: i64) -> Option<(String, u32)> {
    let d = nv.of(series)?;
    let n = leaf_proto::novel_resume(d);
    let c = d.chapters.get(n as usize)?;
    let started = d.place.is_some() || d.chapters.iter().any(|c| c.read);
    Some((format!("{} {}", if started { "Continue" } else { "Read" }, lower_chapter(&c.name)), n))
}

/// "Chapter 3: The Gate" as it reads after a verb: "chapter 3: The Gate"; other names as they are.
fn lower_chapter(name: &str) -> String {
    match name.strip_prefix("Chapter ") {
        Some(rest) => format!("chapter {rest}"),
        None => name.to_string(),
    }
}

fn lower_first(s: &str) -> String {
    let mut c = s.chars();
    match c.next() {
        // "Your server…" reads on after a colon; a name or an initialism stays.
        Some(f) if s.starts_with("You") || s.starts_with("The ") || s.starts_with("Stopped") || s.starts_with("Asked") => f.to_lowercase().collect::<String>() + c.as_str(),
        _ => s.to_string(),
    }
}

/// A row of the tab's list.
struct Row<'a> {
    name: &'a str,
    read: bool,
    /// Why it didn't come, said in its place.
    failed: Option<&'a str>,
    /// A contents entry under another.
    indent: f32,
}

/// What a tap on the list asked for.
enum Hit {
    Row(usize),
    /// Scroll to this content y.
    Jump(f32),
    /// The order key.
    Flip,
}

/// The list both kinds of novel show: the count line, a row per chapter (read ones dimmed, the
/// one you are in marked with Continue), and "Your place" by the count when it is off the
/// screen. `order` is the key at the line's right, as the comic's chapters have ("Oldest ⇅",
/// `Some(true)` when the rows are newest first); a book's contents have none. Returns where it
/// ends and what was tapped.
#[allow(clippy::too_many_arguments)]
fn list(cx: &mut kit::Ctx, words: &str, rows: &[Row], here: Option<usize>, order: Option<bool>, mut y: f32, covered: bool, bar_h: f32) -> (f32, Option<Hit>) {
    let x0 = PAD;
    let (mut tapped, mut jump, mut flip) = (None, None, false);
    y += 14.0;
    let ht = Text::new(ty::UI, t::INK).semi();
    let ww = cx.c.text(words, x0, y, ht);
    let head_y = y;
    // The order, at the line's right; "Your place" keeps to the room left of it.
    let mut right = WIDTH - PAD;
    if let Some(newest) = order.filter(|_| rows.len() > 1) {
        let ot = Text::new(13.0, t::INK2).right();
        let ow_words = if newest { "Newest" } else { "Oldest" };
        let ow = cx.c.measure(ow_words, ot);
        cx.c.text(ow_words, WIDTH - PAD - 24.0, y + 1.0, ot);
        cx.c.icon("transfer", WIDTH - PAD - 8.0, y + ht.lh() / 2.0, 15.0, t::INK2);
        if !covered && cx.tap(WIDTH - PAD - 34.0 - ow, y - 12.0, ow + 34.0 + PAD, ht.lh() + 24.0) {
            flip = true;
        }
        right = WIDTH - PAD - 34.0 - ow - 12.0;
    }
    y += ht.lh() + 12.0;
    let list_top = y;
    let view_top = -cx.c.dy - ROW_H;
    let view_bottom = -cx.c.dy + cx.c.h + ROW_H;
    let name_t = Text::new(14.5, t::INK).semi();
    let line_t = Text::new(12.5, t::INK3);
    for (i, r) in rows.iter().enumerate() {
        if y + ROW_H < view_top || y > view_bottom {
            y += ROW_H;
            continue;
        }
        let current = here == Some(i);
        if current {
            cx.c.rect(0.0, y, WIDTH, ROW_H, 0.0, t::S1);
        }
        if !covered && cx.pressed(0.0, y, WIDTH, ROW_H) {
            cx.c.rect(0.0, y, WIDTH, ROW_H, 0.0, t::WASH);
        }
        let key_words = if current { "Continue" } else { "Read" };
        let (kw, key_tap) = kit::pill(cx, WIDTH - PAD, y + (ROW_H - 32.0) / 2.0, key_words, false);
        let (tx, tw) = (x0 + r.indent, WIDTH - PAD - kw - 12.0 - x0 - r.indent);
        // One quiet line, only when there is something to say: it is read, or it didn't come.
        let line = match r.failed {
            Some(f) => f,
            None if r.read => "Read",
            None => "",
        };
        let block = name_t.lh() + if line.is_empty() { 0.0 } else { 3.0 + line_t.lh() };
        let ty0 = y + (ROW_H - block) / 2.0;
        cx.c.text_fit(r.name, tx, ty0, tw, if r.read && !current { name_t.color(t::INK3) } else { name_t });
        if !line.is_empty() {
            cx.c.text_fit(line, tx, ty0 + name_t.lh() + 3.0, tw, if r.failed.is_some() { line_t.color(t::WARN) } else { line_t });
        }
        if !covered && (key_tap || cx.tap(0.0, y, WIDTH, ROW_H)) {
            tapped = Some(i);
        }
        y += ROW_H;
    }
    // A long novel, your place off the screen: a key by the count takes you there.
    if let Some(here) = here {
        let here_y = list_top + here as f32 * ROW_H;
        if rows.len() > 12 && (here_y + ROW_H < -cx.c.dy + 120.0 || here_y > -cx.c.dy + cx.c.h - bar_h - ROW_H) {
            let jt = Text::new(13.0, t::INK).medium();
            let words = "Your place";
            let jw = cx.c.measure(words, jt) + 12.0 + 24.0;
            let (bx, by) = (x0 + ww + 12.0, head_y + (ht.lh() - 28.0) / 2.0);
            if bx + jw <= right {
                cx.c.rect(bx, by, jw, 28.0, 14.0, if cx.pressed(bx, by, jw, 28.0) { t::S3 } else { t::S2 });
                cx.c.text(words, bx + 12.0, by + (28.0 - jt.lh()) / 2.0, jt);
                cx.c.icon(if here_y < -cx.c.dy { "arrow-up" } else { "arrow-down" }, bx + jw - 16.0, by + 14.0, 13.0, t::INK2);
                if !covered && cx.tap(bx, by - 8.0, jw, 44.0) {
                    jump = Some(here_y);
                }
            }
        }
    }
    let hit = if flip { Some(Hit::Flip) } else { tapped.map(Hit::Row).or(jump.map(Hit::Jump)) };
    (y, hit)
}

/// The rows of a list on its way: three quiet bars.
fn waiting_rows(cx: &mut kit::Ctx, mut y: f32) -> f32 {
    let (x0, w) = (PAD, WIDTH - PAD * 2.0);
    y += 14.0;
    for i in 0..3 {
        cx.c.rect(x0, y + i as f32 * ROW_H + 8.0, w * (0.7 - 0.12 * i as f32), 16.0, 4.0, t::S1);
    }
    y + 3.0 * ROW_H
}

/// What the Novel tab reads besides the canvas: the novels, and the shelf and its parsed books
/// for a novel that is a book of yours.
pub struct TabOf<'a> {
    pub nv: &'a Novels,
    pub shelf: &'a crate::shelf::Shelf,
    pub docs: &'a HashMap<i64, Arc<Doc>>,
    /// The chapters are listed newest first (the key by the count; a novel lists oldest first).
    pub newest: bool,
    /// Chapters of the comic you have read.
    pub comic_read: u32,
}

/// The Novel tab, from `y` down: how long it is and how far you are, then a row per chapter,
/// oldest first unless turned round. Returns where it ends and what was tapped.
pub fn tab(cx: &mut kit::Ctx, of: &TabOf, series: i64, mut y: f32, covered: bool, bar_h: f32) -> (f32, Option<Act>) {
    let nv = of.nv;
    if let Some(book) = nv.book_of(series) {
        return book_tab(cx, of, book, y, covered, bar_h);
    }
    let (x0, w) = (PAD, WIDTH - PAD * 2.0);
    let mut act = None;
    let l = nv.detail.get(&series);
    let Some(d) = l.and_then(|l| l.data.as_ref()) else {
        match l.and_then(|l| l.error.as_deref()) {
            Some(e) => {
                y += 34.0;
                let (h, r) = kit::notice(cx, x0 + 16.0, y, w - 32.0, e, None, Some("Retry"));
                if r && !covered {
                    act = Some(Act::Retry);
                }
                y += h;
            }
            None => y = waiting_rows(cx, y),
        }
        return (y, act);
    };
    let n = d.chapters.len();
    let read = d.chapters.iter().filter(|c| c.read).count();
    // How many are on this phone is said once, here: a line of "Saved" down every row says less.
    let saved = d.chapters.iter().filter(|c| nv.held(series, &c.key)).count();
    let mut words = if n == 0 { "No chapters listed yet".to_string() } else { crate::logic::chapters_words(n) };
    if read > 0 {
        words += &format!(" · {read} read");
    }
    if saved > 0 {
        words += &format!(" · {saved} saved");
    }
    let started = d.place.is_some() || read > 0;
    // The comic is read and its novel isn't begun: the place can be found rather than looked for.
    let mut find = false;
    if !started && of.comic_read > 0 && n > 1 {
        y += 10.0;
        let h = 56.0;
        if !covered && cx.pressed(0.0, y, WIDTH, h) {
            cx.c.rect(0.0, y, WIDTH, h, 0.0, t::WASH);
        }
        let (kw, tapped) = kit::pill(cx, WIDTH - PAD, y + (h - 32.0) / 2.0, "Find my place", false);
        let tt = Text::new(ty::UI, t::INK2).line(1.3);
        let words = format!("You've read {} of the comic", crate::logic::chapters_words(of.comic_read as usize));
        let lines = cx.c.wrap(&words, WIDTH - PAD - kw - 12.0 - x0, tt, 2);
        let mut ty0 = y + (h - lines.len() as f32 * tt.lh()) / 2.0;
        for l in &lines {
            cx.c.text(l, x0, ty0, tt);
            ty0 += tt.lh();
        }
        find = !covered && (tapped || cx.tap(0.0, y, WIDTH, h));
        y += h - 6.0;
    }
    // A row's place in the list and its chapter's in the novel are one number turned round.
    let turn = |i: usize| if of.newest { n - 1 - i } else { i };
    let here = started.then(|| turn(leaf_proto::novel_resume(d) as usize));
    let mut rows: Vec<Row> = d.chapters.iter().map(|c| Row { name: &c.name, read: c.read, failed: nv.wait.get(&(series, c.n)).and_then(|w| w.1.as_deref()), indent: 0.0 }).collect();
    if of.newest {
        rows.reverse();
    }
    let (y, hit) = list(cx, &words, &rows, here, Some(of.newest), y, covered, bar_h);
    let act = hit.map(|h| match h {
        Hit::Row(i) => Act::Open(turn(i) as u32),
        Hit::Jump(to) => Act::Jump(to),
        Hit::Flip => Act::Flip,
    });
    (y, if find { Some(Act::Find) } else { act })
}

/// The tab of a series whose novel is a book of yours: the book's contents, read up to your
/// place in it. A row opens the book there; the one you are in opens it where you stopped.
fn book_tab(cx: &mut kit::Ctx, of: &TabOf, book: i64, mut y: f32, covered: bool, bar_h: f32) -> (f32, Option<Act>) {
    let (x0, w) = (PAD, WIDTH - PAD * 2.0);
    let Some(b) = of.shelf.book(book).filter(|b| b.kind != crate::shelf::Kind::Pdf) else {
        // The shelf is read on its own thread as Leaf starts: until then, nothing is missing.
        if !of.shelf.loaded {
            return (waiting_rows(cx, y), None);
        }
        y += 34.0;
        let (h, r) = kit::notice(cx, x0 + 16.0, y, w - 32.0, "That book is no longer on your shelf", Some("This page's menu finds its novel again."), Some("Remove"));
        return (y + h, (r && !covered).then_some(Act::Unlink));
    };
    let Some(doc) = of.docs.get(&book) else {
        return match of.nv.book_error.get(&book) {
            Some(e) => {
                y += 34.0;
                let (h, _) = kit::notice(cx, x0 + 16.0, y, w - 32.0, e, None, None);
                (y + h, None)
            }
            None => (waiting_rows(cx, y), None),
        };
    };
    let started = b.opened_ms > 0;
    let at = doc.toc_index(b.place.section, b.place.block);
    // Entries under another step in; the outermost level, whatever the book calls it, does not.
    let top = doc.toc.iter().map(|e| e.level).min().unwrap_or(0);
    // A book with no contents is one row: the book.
    let rows: Vec<Row> = if doc.toc.is_empty() {
        vec![Row { name: &b.title, read: false, failed: None, indent: 0.0 }]
    } else {
        doc.toc.iter().enumerate().map(|(i, e)| Row { name: &e.title, read: started && at.is_some_and(|a| i < a), failed: None, indent: (e.level - top).min(2) as f32 * 14.0 }).collect()
    };
    let here = started.then(|| at.unwrap_or(0));
    let mut words = if doc.toc.is_empty() { "Your book".to_string() } else { crate::logic::chapters_words(doc.toc.len()) };
    let pct = (b.progress * 100.0).round() as u32;
    if pct > 0 {
        words += &format!(" · {pct}% read");
    }
    // A book's contents stay in the book's order: entries sit under one another.
    let (y, hit) = list(cx, &words, &rows, here, None, y, covered, bar_h);
    let act = hit.map(|h| match h {
        Hit::Row(i) => match doc.toc.get(i) {
            // The one you are in: where you stopped in it, not its heading.
            Some(e) if here != Some(i) => Act::Book(Some(crate::shelf::Place { section: e.section, block: e.block, byte: 0 })),
            _ => Act::Book(None),
        },
        Hit::Jump(to) => Act::Jump(to),
        Hit::Flip => Act::Flip,
    });
    (y, act)
}

// Your place, found from the comic.

/// Paragraphs of a chapter's opening the finder shows.
const FIND_PARAS: usize = 4;
/// A chapter the server was already fetching is asked for again after this long.
const FIND_AGAIN_NS: u64 = 3_000_000_000;
/// Lines of the opening shown.
const FIND_LINES: usize = 7;

/// Finding where the comic has got to in its novel (the owner, 2026-12-10: "a way for the novels
/// to know where you're at based on the comics so I can pick up right where I left off").
/// Nothing says which novel chapter a comic chapter was drawn from, and a comic's chapters are
/// pictures, so Leaf asks: it shows how a chapter opens, and you say whether the comic has been
/// there. Each answer halves what is left, so a novel of 500 chapters takes nine. The place
/// found is where the novel is read on from, every chapter before it marked read.
pub struct Find {
    pub series: i64,
    /// The first chapter the comic has not reached lies in `lo..=hi` (`hi` at the count: the
    /// comic is past the novel's end).
    lo: u32,
    hi: u32,
    /// The ranges before each answer, to take one back.
    past: Vec<(u32, u32)>,
    /// The chapter asked for and not answered yet.
    asked: Option<u32>,
    /// A chapter's opening (its number, its first paragraphs), or why it didn't come.
    shown: Option<(u32, Result<Vec<String>, String>)>,
    again_ns: u64,
}

impl Find {
    pub fn new(series: i64, chapters: u32) -> Find {
        Find { series, lo: 0, hi: chapters, past: Vec::new(), asked: None, shown: None, again_ns: 0 }
    }

    /// The chapter to ask about next; None once the place is found.
    pub fn probe(&self) -> Option<u32> {
        (self.lo < self.hi).then(|| self.lo + (self.hi - self.lo) / 2)
    }

    /// The comic has been through the chapter asked about (`read`), or hasn't got there.
    pub fn answer(&mut self, read: bool) {
        let Some(mid) = self.probe() else { return };
        self.past.push((self.lo, self.hi));
        if read {
            self.lo = mid + 1;
        } else {
            self.hi = mid;
        }
    }

    /// Take the last answer back. False when there is none.
    pub fn back(&mut self) -> bool {
        match self.past.pop() {
            Some((lo, hi)) => {
                (self.lo, self.hi) = (lo, hi);
                true
            }
            None => false,
        }
    }

    /// The place, once found: the first chapter the comic has not reached (the count: none).
    pub fn found(&self) -> Option<u32> {
        (self.lo == self.hi).then_some(self.lo)
    }

    /// Questions left, at most.
    pub fn left(&self) -> u32 {
        let n = self.hi - self.lo + 1;
        n.next_power_of_two().trailing_zeros()
    }

    /// The chapter asked about is shown (its opening came, or why it didn't).
    pub fn ready(&self) -> bool {
        self.probe().is_some_and(|n| self.shown.as_ref().is_some_and(|s| s.0 == n))
    }

    /// Made-up text for a shot.
    pub fn show(&mut self, paras: Vec<String>) {
        if let Some(n) = self.probe() {
            self.shown = Some((n, Ok(paras)));
        }
    }
}

/// Start finding the place in a series' novel (one the server keeps, with chapters listed).
pub fn find_start(app: &mut App, series: i64) {
    let Some(n) = app.novels.of(series).map(|d| d.chapters.len() as u32).filter(|n| *n > 0) else { return };
    app.novels.find = Some(Find::new(series, n));
}

/// Once a frame: the chapter the finder asks about is asked of the server (or read from this
/// phone), one at a time. It is the phone waiting, so it is fetched at once, within the site's
/// budget; a chapter is kept for good, so none is fetched twice.
fn tick_find(app: &mut App) {
    let now = app.now_ns;
    let Some(f) = app.novels.find.as_ref() else { return };
    let (series, Some(n)) = (f.series, f.probe()) else { return };
    if f.asked.is_some() || f.shown.as_ref().is_some_and(|s| s.0 == n) {
        return;
    }
    if now < f.again_ns {
        let at = f.again_ns;
        app.wake_at(at);
        return;
    }
    let Some(key) = app.novels.of(series).and_then(|d| d.chapters.get(n as usize)).map(|c| c.key.clone()) else {
        // The list changed under it: nothing to ask about.
        app.novels.find = None;
        return;
    };
    if let Some(f) = app.novels.find.as_mut() {
        f.asked = Some(n);
        f.shown = None;
    }
    app.ask(Job::NovelText(series, n, key, true));
}

/// What the finder's sheet asks for.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum FindAct {
    Read,
    NotYet,
    Back,
    Retry,
    Close,
    /// Read on from this chapter (the count: the comic is past the end, all of it is read).
    Start(u32),
}

/// The finder's sheet, over the series' page: a chapter's name and how it opens, with "Not yet"
/// and "Yes" under it; once found, the place and "Start here".
pub fn find_sheet(cx: &mut kit::Ctx, f: &Find, d: &NovelDetail, now_ns: u64) -> Option<FindAct> {
    let x = PAD + 4.0;
    let w = WIDTH - 2.0 * x;
    let body_t = Text::new(ty::UI, t::INK2).line(1.45);
    let name_t = Text::new(ty::BODY, t::INK).semi();
    let body_h = FIND_LINES as f32 * body_t.lh();
    let (top, outside) = kit::sheet(cx, 76.0 + 6.0 + name_t.lh() + 8.0 + body_h + 20.0 + 48.0 + 18.0);
    if outside {
        return Some(FindAct::Close);
    }
    let title_t = Text::new(ty::SECTION, t::INK).semi();
    let sub_t = Text::new(ty::CAPTION, t::INK3);
    let ny = top + 76.0 + 6.0;
    let by = ny + name_t.lh() + 8.0;
    let ky = by + body_h + 20.0;
    let bw = (w - 10.0) / 2.0;
    let count = d.chapters.len() as u32;
    let mut out = None;
    // An answer can be taken back, from either state.
    let back = !f.past.is_empty();
    let mut title_w = w;
    if back {
        let (pw, tapped) = kit::pill(cx, x + w, top + 20.0, "Back one", false);
        title_w -= pw + 10.0;
        if tapped {
            out = Some(FindAct::Back);
        }
    }
    if let Some(at) = f.found() {
        cx.c.text_fit("Your place", x, top + 26.0, title_w, title_t);
        cx.c.text_fit("Where the comic has got to in its novel", x, top + 50.0, w, sub_t);
        let (name, words) = match d.chapters.get(at as usize) {
            Some(c) if at == 0 => (c.name.as_str(), "The comic hasn't got past how the novel opens. It starts from its first chapter.".to_string()),
            Some(c) => (c.name.as_str(), format!("The novel goes on from here. The {} before it {} marked read.", crate::logic::chapters_words(at as usize), if at == 1 { "is" } else { "are" })),
            None => ("Past the last chapter", format!("The comic has been through all {} of the novel. They are marked read.", crate::logic::chapters_words(count as usize))),
        };
        cx.c.text_fit(name, x, ny, w, name_t);
        cx.c.para(&words, x, by, w, body_t, FIND_LINES);
        if kit::plain(cx, x, ky, bw, 48.0, "Not now", None) {
            out = Some(FindAct::Close);
        }
        if kit::primary(cx, x + bw + 10.0, ky, bw, 48.0, if at < count { "Start here" } else { "Mark all read" }, None) {
            out = Some(FindAct::Start(at));
        }
    } else if let Some(n) = f.probe() {
        cx.c.text_fit("Has the comic got this far?", x, top + 26.0, title_w, title_t);
        let left = f.left();
        let sub = if left <= 1 { "The last one".to_string() } else { format!("{left} more at most, and your place is found") };
        cx.c.text_fit(&sub, x, top + 50.0, w, sub_t);
        let name = d.chapters.get(n as usize).map_or("", |c| c.name.as_str());
        cx.c.text_fit(name, x, ny, w, name_t);
        let mut answer = true;
        match f.shown.as_ref().filter(|s| s.0 == n) {
            Some((_, Ok(paras))) => {
                let text = paras.join(" ");
                cx.c.para(&text, x, by, w, body_t, FIND_LINES);
            }
            Some((_, Err(e))) => {
                answer = false;
                let h = cx.c.para(e, x, by, w, body_t.color(t::WARN), 3);
                if kit::plain(cx, x, by + h + 12.0, 120.0, 40.0, "Try again", None) {
                    out = Some(FindAct::Retry);
                }
            }
            // On its way: quiet bars where its lines will be, and a mark turning by the name.
            None => {
                answer = false;
                for i in 0..4 {
                    cx.c.rect(x, by + 4.0 + i as f32 * body_t.lh(), w * (0.96 - 0.14 * i as f32), 11.0, 4.0, t::S2);
                }
                let turn = (now_ns as f64 / 1e9 * 0.9).fract() as f32;
                let nw = cx.c.measure(name, name_t).min(w - 22.0);
                cx.c.arc(x + nw + 14.0, ny + name_t.lh() / 2.0, 5.0, 2.0, turn, turn + 0.7, t::INK3, false);
            }
        }
        // Both keys are answers: neither is the filled one.
        if answer {
            if kit::plain(cx, x, ky, bw, 48.0, "Not yet", None) {
                out = Some(FindAct::NotYet);
            }
            if kit::plain(cx, x + bw + 10.0, ky, bw, 48.0, "Yes", None) {
                out = Some(FindAct::Read);
            }
        } else {
            for (i, words) in ["Not yet", "Yes"].iter().enumerate() {
                let kx = x + i as f32 * (bw + 10.0);
                cx.c.rect(kx, ky, bw, 48.0, t::KEY_R, t::S1.mix(t::S2, 0.5));
                let kt = Text::new(ty::BODY, t::INK3).semi().center();
                cx.c.text(words, kx + bw / 2.0, ky + (48.0 - kt.lh()) / 2.0, kt);
            }
        }
    }
    cx.ui.tap = None;
    out
}

/// The finder's sheet was answered.
pub fn find_act(app: &mut App, act: FindAct) {
    let Some(f) = app.novels.find.as_mut() else { return };
    let series = f.series;
    match act {
        FindAct::Read => f.answer(true),
        FindAct::NotYet => f.answer(false),
        FindAct::Back => {
            f.back();
        }
        FindAct::Retry => {
            f.shown = None;
            f.again_ns = 0;
        }
        FindAct::Close => app.novels.find = None,
        FindAct::Start(n) => {
            app.novels.find = None;
            start_at(app, series, n);
        }
    }
}

/// Read a series' novel on from chapter `n`: every chapter before it is read, none from it on,
/// and the place is its start. `n` at the count: all of it is read. Said to the server at once.
pub fn start_at(app: &mut App, series: i64, n: u32) {
    let now_ms = crate::shelf::now_ms();
    let nv = &mut app.novels;
    let Some(d) = nv.detail.get_mut(&series).and_then(|l| l.data.as_mut()) else { return };
    let count = d.chapters.len() as u32;
    if count == 0 {
        return;
    }
    let (mut read, mut unread) = (Vec::new(), Vec::new());
    for (i, c) in d.chapters.iter_mut().enumerate() {
        let before = (i as u32) < n;
        if before && !c.read {
            read.push(i as u32);
        } else if !before && c.read {
            unread.push(i as u32);
        }
        c.read = before;
    }
    let place = NovelPlace { chapter: n.min(count - 1), block: 0, byte: 0, at: now_ms };
    d.place = Some(place);
    let l = nv.local.entry(series).or_default();
    l.place = Some(place);
    // What the server has not heard of yet, of the chapters before the place.
    l.read.retain(|x| *x < n);
    for r in &read {
        if !l.read.contains(r) {
            l.read.push(*r);
        }
    }
    let p = NovelProgress { place: Some(place), read: l.read.clone(), unread };
    nv.count(series);
    nv.keep_local(&app.data, series);
    app.ask(Job::NovelProgress(series, p));
    if n < count {
        open(app, series, n);
    } else {
        app.toast(&format!("All {} marked read", crate::logic::chapters_words(count as usize)));
    }
}

// Your own book as a series' novel.

/// The series page is on a novel that is a book: its contents are read (on a worker, once) when
/// the book isn't open already.
pub fn want_book(app: &mut App, series: i64) {
    let Some(id) = app.novels.book_of(series) else { return };
    if app.docs.contains_key(&id) || app.novels.book_rx.is_some() || app.novels.book_error.contains_key(&id) {
        return;
    }
    let Some(b) = app.shelf.book(id).filter(|b| b.kind != crate::shelf::Kind::Pdf) else { return };
    let path = b.path(&app.data);
    let (tx, rx) = channel();
    let _ = std::thread::Builder::new().name("leaf-novel-book".into()).spawn(move || {
        let got = std::panic::catch_unwind(|| crate::epub::open(&path)).unwrap_or_else(|_| Err("Leaf couldn't read this book".into()));
        let _ = tx.send(got);
        crate::wake::wake();
    });
    app.novels.book_rx = Some((id, rx));
}

/// What the workers and the picker left: a book's contents read, books imported for a series.
fn tick_books(app: &mut App) {
    if let Some((id, rx)) = &app.novels.book_rx
        && let Ok(got) = rx.try_recv()
    {
        let id = *id;
        app.novels.book_rx = None;
        match got {
            Ok(doc) => {
                app.docs.insert(id, Arc::new(doc));
            }
            Err(e) => {
                app.novels.book_error.insert(id, e);
            }
        }
    }
    // Books picked from this phone for a series are on the shelf: the picker again, with them.
    if let Some((series, had)) = app.novels.importing
        && app.shelf.importing() == 0
    {
        if app.shelf.books.len() > had {
            app.novels.importing = None;
            if app.route() == &Route::Search && app.novels.search.target == Some(series) {
                app.novels.pick = Some(series);
            }
        } else if app.route() != &Route::Search {
            app.novels.importing = None;
        }
    }
}

/// The books the picker offers: what can be read as text, the newest on the shelf first.
const PICK_MAX: usize = 8;

fn pickable(shelf: &crate::shelf::Shelf) -> Vec<(i64, String)> {
    let mut books: Vec<&crate::shelf::Book> = shelf.books.iter().filter(|b| b.kind != crate::shelf::Kind::Pdf).collect();
    books.sort_by_key(|b| std::cmp::Reverse((b.added_ms, b.id)));
    books.into_iter().take(PICK_MAX).map(|b| (b.id, if b.author.is_empty() { b.title.clone() } else { format!("{} · {}", b.title, b.author) })).collect()
}

/// A book of yours becomes the series' novel. Nothing leaves the phone.
pub fn attach_book(app: &mut App, series: i64, book: i64) {
    app.novels.books.insert(series, book);
    app.novels.book_error.remove(&book);
    app.novels.pick = None;
    app.novels.importing = None;
    app.novels.search.target = None;
    app.save_config();
    let title = app.series_title(series);
    app.toast(&if title.is_empty() { "Novel added".to_string() } else { format!("Novel added to {title}") });
    show_on_series(app, series);
}

/// The book is no longer the series' novel; it stays on the shelf as it is.
pub fn detach_book(app: &mut App, series: i64) {
    if app.novels.unlink(series).is_some() {
        app.save_config();
        app.st.series.novel = false;
        app.toast("No longer its novel. The book stays on your shelf.");
    }
}

/// The series' page, on its Novel tab: from Search it opens; from the series' own page, Back
/// leads to it.
fn show_on_series(app: &mut App, series: i64) {
    // Its page opens anew either way, and a page opening anew starts on Chapters: `open_tab`
    // says otherwise.
    app.novels.open_tab = Some(series);
    if app.nav.iter().any(|(r, _)| *r == Route::Series(series)) {
        while app.route() != &Route::Series(series) && app.pop() {}
    } else {
        app.push(Route::Series(series));
    }
}

/// Open the series' book from its Novel tab: where you stopped, or at a contents entry.
pub fn open_book(app: &mut App, series: i64, at: Option<crate::shelf::Place>) {
    let Some(id) = app.novels.book_of(series) else { return };
    app.novels.open_tab = Some(series);
    app.open_book(id);
    if let (Some(p), Some(r)) = (at, app.book.as_mut().filter(|r| r.id == id)) {
        r.restore = Some(p);
    }
}

// Search's Novels option.

/// Comics | Novels, under Search's field. Returns the one tapped.
pub fn kind_option(cx: &mut kit::Ctx, y: f32, novels: bool) -> Option<bool> {
    kit::segmented(cx, PAD, y, WIDTH - 2.0 * PAD, &["Comics", "Novels"], novels as usize).map(|i| i == 1)
}

/// How tall Search's fixed top is with the option under the field.
pub const SEARCH_TOP: f32 = 60.0 + 44.0;
const HIT_H: f32 = 108.0;

/// "Find its novel" on a series' page: Search opens on Novels, looking for the series' title, and
/// what it finds is added to that series.
pub fn find_for(app: &mut App, series: i64) {
    let title = app.series_title(series);
    app.st.search.novels = true;
    app.st.search.query = title.clone();
    let now = app.now_ns;
    let st = &mut app.novels.search;
    st.target = Some(series);
    st.typed = title.trim().to_string();
    st.typed_ns = now;
    st.results = None;
    st.asked = None;
    if title.trim().chars().count() >= crate::search::MIN_CHARS {
        st.asked = Some(title.trim().to_string());
        app.ask(Job::NovelSearch(title.trim().to_string()));
    }
    app.push(Route::Search);
}

/// Search with Novels chosen: the same field, then the novels found. A row says which of your
/// series it is the novel of, and Add (or the row) makes it that series' novel.
pub fn search(app: &mut App, dt: f32) -> bool {
    let submit = app.typed_done == Some("search");
    let pg = app.page_begin(dt, SEARCH_TOP);
    let now = app.now_ns;
    let no_server = app.server.is_none();
    let target = app.novels.search.target;
    let target_title = target.map(|s| app.series_title(s)).filter(|t| !t.is_empty());
    // Each result's series: the one being searched for, else the one its title names.
    let titles: HashMap<i64, String> = app.library.data.iter().flatten().map(|s| (s.id, s.title.clone())).collect();
    // The picker of your own books, over the page: the page under it takes no tap.
    let picking = app.novels.pick.filter(|s| target == Some(*s));
    let books = if picking.is_some() { pickable(&app.shelf) } else { Vec::new() };
    let mut cx = cx!(app);
    let held = if picking.is_some() { kit::hold(&mut cx) } else { None };
    let st = &app.novels.search;
    let (x0, w) = (PAD, WIDTH - PAD * 2.0);
    let mut y = pg.top + 8.0;
    let mut add: Option<(i64, String)> = None;
    let mut open: Option<i64> = None;
    let mut retry = false;
    let mut connect = false;
    let mut untarget = false;
    let mut nowhere = false;
    let mut pick = false;
    if let Some(title) = &target_title {
        // Whose novel is being looked for, with a way out of it.
        let tt = Text::new(ty::UI, t::INK2);
        cx.c.text_fit(&format!("For {title}"), x0, y + (36.0 - tt.lh()) / 2.0, w - 44.0, tt);
        if kit::icon_key_ink(&mut cx, WIDTH - PAD - 40.0, y - 4.0, "close", t::INK3) {
            untarget = true;
        }
        y += 40.0;
        // Your own copy instead of one found: a book on the shelf, or a file on this phone.
        if cx.pressed(0.0, y, WIDTH, 48.0) {
            cx.c.rect(0.0, y, WIDTH, 48.0, 0.0, t::WASH);
        }
        let bt = Text::new(ty::BODY, t::INK).medium();
        cx.c.icon("book-open", x0 + 9.0, y + 24.0, 18.0, t::INK2);
        cx.c.text_fit("Use a book from your shelf", x0 + 32.0, y + (48.0 - bt.lh()) / 2.0, w - 60.0, bt);
        cx.c.icon("chevron-right", WIDTH - PAD - 8.0, y + 24.0, 14.0, t::INK3);
        if cx.tap(0.0, y, WIDTH, 48.0) {
            pick = true;
        }
        y += 52.0;
    }
    match (&st.asked, &st.results) {
        _ if no_server => {
            y += 60.0;
            let (h, c) = kit::notice(&mut cx, x0 + 16.0, y, w - 32.0, "Novels come through your server", Some("Connect Leaf to your leaf-server to search for one."), Some("Connect"));
            connect = c;
            y += h;
        }
        (None, _) => {
            y += 40.0;
            let (h, _) = kit::notice(&mut cx, x0 + 16.0, y, w - 32.0, "A comic's novel", Some("Search the novel a series of yours was drawn from. It sits on the series' page, beside its chapters."), None);
            y += h;
        }
        (Some(q), None) => {
            y += 24.0;
            cx.c.text_fit(&format!("Searching novels for \u{201C}{q}\u{201D}"), WIDTH / 2.0, y, w, Text::new(ty::UI, t::INK2).center());
            y += 40.0;
        }
        (Some(_), Some(Err(e))) => {
            y += 60.0;
            let (h, r) = kit::notice(&mut cx, x0 + 16.0, y, w - 32.0, e, None, Some("Try again"));
            retry = r;
            y += h;
        }
        (Some(q), Some(Ok(list))) if list.is_empty() => {
            y += 40.0;
            let (h, _) = kit::notice(&mut cx, x0 + 16.0, y, w - 32.0, &format!("No novel found for \u{201C}{q}\u{201D}"), Some("Try its title in English, or a shorter part of it."), None);
            y += h;
        }
        (Some(_), Some(Ok(list))) => {
            let ct = Text::new(ty::CAPTION, t::INK3).medium();
            cx.c.text(&if list.len() == 1 { "1 novel".to_string() } else { format!("{} novels", list.len()) }, x0, y, ct);
            y += 26.0;
            for h in list {
                let series = target.or(h.series);
                let (cw, ch) = (64.0, 92.0);
                let cy = y + (HIT_H - ch) / 2.0;
                if cx.pressed(0.0, y, WIDTH, HIT_H) {
                    cx.c.rect(0.0, y, WIDTH, HIT_H, 0.0, t::WASH);
                }
                crate::book::drawn_cover(cx.c, &h.title, x0, cy, cw, ch, COVER_R - 2.0);
                let adding = st.adding.as_ref().is_some_and(|(_, u)| *u == h.url);
                let has_it = h.attached && target.is_none_or(|s| h.series == Some(s));
                let (pw, key_tap) = match series {
                    Some(_) if has_it => (kit::pill(&mut cx, WIDTH - PAD, y + (HIT_H - 32.0) / 2.0, "Added", true).0, false),
                    Some(_) if adding => (kit::pill(&mut cx, WIDTH - PAD, y + (HIT_H - 32.0) / 2.0, "Adding", true).0, false),
                    Some(_) => kit::pill(&mut cx, WIDTH - PAD, y + (HIT_H - 32.0) / 2.0, "Add", false),
                    None => (0.0, false),
                };
                let tx = x0 + cw + 14.0;
                let tw = WIDTH - PAD - pw - 12.0 - tx;
                let title_t = Text::new(ty::BODY, t::INK).medium().line(1.3);
                let lines = cx.c.wrap(&h.title, tw, title_t, 2);
                let line_t = Text::new(12.5, t::INK3);
                // Who wrote it and how far it goes; then whose novel it is.
                let facts = [h.author.clone(), h.latest.as_deref().map(|l| format!("to {}", lower_chapter(l)))].into_iter().flatten().collect::<Vec<_>>().join(" · ");
                // Said only where there is one: the others say nothing rather than "none".
                let whose = series.and_then(|s| titles.get(&s)).map(|t| if leaf_proto::same_work(t, &h.title) { "You have its comic".to_string() } else { format!("Novel of {t}") });
                let block = lines.len() as f32 * title_t.lh() + if facts.is_empty() { 0.0 } else { 4.0 + line_t.lh() } + if whose.is_some() { 4.0 + line_t.lh() } else { 0.0 };
                let mut ly = y + (HIT_H - block) / 2.0;
                for l in &lines {
                    cx.c.text(l, tx, ly, title_t);
                    ly += title_t.lh();
                }
                if !facts.is_empty() {
                    cx.c.text_fit(&facts, tx, ly + 4.0, tw, line_t);
                    ly += 4.0 + line_t.lh();
                }
                if let Some(whose) = &whose {
                    cx.c.text_fit(whose, tx, ly + 4.0, tw, line_t.color(t::INK2));
                }
                if key_tap || cx.tap(0.0, y, WIDTH, HIT_H) {
                    match series {
                        Some(s) if has_it => open = Some(s),
                        Some(s) if !adding && st.adding.is_none() => add = Some((s, h.url.clone())),
                        Some(_) => {}
                        None => nowhere = true,
                    }
                }
                y += HIT_H;
            }
        }
    }
    let bottom = y;
    // The fixed top: the field, then Comics | Novels.
    let mut back = false;
    let mut query = app.st.search.query.clone();
    let tabbed = app.nav.len() == 1;
    let bottom = if tabbed { bottom + kit::TABS_H } else { bottom };
    let mut to_comics = false;
    {
        let top = cx.c.inset_top;
        cx.c.dy = 0.0;
        cx.c.rect(-1000.0, 0.0, WIDTH + 2000.0, top + SEARCH_TOP, 0.0, t::BG);
        kit::fixed_top(&mut cx, SEARCH_TOP);
        let fx = if tabbed {
            PAD
        } else {
            if kit::icon_key(&mut cx, 6.0, top + 8.0, "arrow-left") {
                back = true;
            }
            54.0
        };
        let (fy, fw, fh) = (top + 8.0, WIDTH - fx - PAD, 44.0);
        cx.c.rect(fx, fy, fw, fh, t::KEY_R, t::S1);
        cx.c.icon("search", fx + 20.0, fy + fh / 2.0, 17.0, t::INK3);
        let clear_w = if query.is_empty() { 0.0 } else { 40.0 };
        kit::inline(&mut cx, "search", fx + 38.0, fy, fw - 52.0 - clear_w, fh, "Search a novel's title", &mut query, Kb::Text, Text::new(ty::BODY, t::INK));
        if !query.is_empty() && kit::icon_key_ink(&mut cx, fx + fw - 44.0, fy, "close", t::INK2) {
            query.clear();
            if cx.focus.is("search") {
                cx.focus.text.clear();
                cx.host.keyboard(true, "", Kb::Text);
            }
        }
        if kind_option(&mut cx, top + 60.0, true) == Some(false) {
            to_comics = true;
        }
    }
    let tab = if tabbed { kit::tabs(&mut cx, 1) } else { None };
    // The picker: the newest books on the shelf, then a file from this phone.
    let mut picked: Option<Option<i64>> = None;
    let mut unpick = false;
    if picking.is_some() {
        kit::release(&mut cx, held);
        let mut items: Vec<(&str, bool)> = books.iter().map(|(_, words)| (words.as_str(), false)).collect();
        items.push(("Import a file from this phone", false));
        let sub = if books.is_empty() { "An EPUB or a text file on this phone" } else { "Its contents become the series' Novel tab" };
        match kit::choices(&mut cx, "Your own copy of the novel", Some(sub), &items) {
            Some(i) if i < books.len() => picked = Some(Some(books[i].0)),
            Some(i) if i == books.len() => picked = Some(None),
            Some(_) => unpick = true,
            None => {}
        }
    }
    app.st.search.query = query;
    app.page_end(&pg, bottom);
    match (picking, picked) {
        (Some(series), Some(Some(book))) => {
            attach_book(app, series, book);
            return true;
        }
        (Some(series), Some(None)) => {
            // The platform's picker; what it brings is imported, and the picker shows again.
            app.novels.pick = None;
            app.novels.importing = Some((series, app.shelf.books.len()));
            app.host.pick_books();
        }
        _ if unpick => app.novels.pick = None,
        _ => {}
    }
    if pick && let Some(series) = target {
        app.novels.pick = Some(series);
    }
    let q = app.st.search.query.trim().to_string();
    let st = &mut app.novels.search;
    if st.typed != q {
        st.typed = q.clone();
        st.typed_ns = now;
    }
    if retry {
        st.asked = None;
    }
    let searching = st.asked.is_some() && st.results.is_none();
    let due = q.chars().count() >= crate::search::MIN_CHARS && st.asked.as_deref() != Some(q.as_str()) && (submit || retry || now.saturating_sub(st.typed_ns) >= PAUSE_NS);
    if due && !no_server {
        st.asked = Some(q.clone());
        st.results = None;
        app.nav.last_mut().expect("a page").1 = Default::default();
        app.ask(Job::NovelSearch(q));
    } else if q.chars().count() >= crate::search::MIN_CHARS && st.asked.as_deref() != Some(q.as_str()) {
        let at = st.typed_ns + PAUSE_NS;
        app.wake_at(at);
    }
    if untarget {
        app.novels.search.target = None;
        app.novels.pick = None;
    }
    if nowhere {
        app.toast("None of your series has this title. The comic's own menu has Find its novel.");
    }
    if let Some((s, url)) = add {
        app.novels.search.adding = Some((s, url.clone()));
        app.ask(Job::NovelAttach(s, url));
    } else if let Some(s) = open {
        app.novels.open_tab = Some(s);
        app.push(Route::Series(s));
    } else if connect {
        app.push(Route::Connect);
    } else if to_comics {
        app.st.search.novels = false;
        app.novels.search.target = None;
    } else if back {
        app.novels.search.target = None;
        app.pop();
    } else if let Some(i) = tab {
        app.go_tab(i);
    }
    pg.moving || (searching || app.novels.search.adding.is_some()) && !crate::wake::has()
}

#[cfg(test)]
mod tests {
    use super::*;
    use leaf_proto::NovelChapter;

    fn detail(n: u32, read: u32) -> NovelDetail {
        let chapters = (0..n).map(|i| NovelChapter { n: i, key: format!("c{i}"), name: format!("Chapter {}: Name", i + 1), read: i < read, kept: false }).collect();
        NovelDetail { series: 7, title: "Ash and Ivory".into(), author: None, status: "completed".into(), chapters, place: None }
    }

    #[test]
    fn the_finder_halves_its_way_to_any_place_and_takes_an_answer_back() {
        for n in [1u32, 2, 7, 40, 535] {
            let most = (n + 1).next_power_of_two().trailing_zeros();
            assert_eq!(Find::new(7, n).left(), most);
            // Wherever the comic has got to (`n`: past the novel's end), it is found within that.
            for place in 0..=n {
                let mut f = Find::new(7, n);
                let mut asked = 0;
                while let Some(p) = f.probe() {
                    assert!(p < n, "only chapters the novel has are asked about");
                    f.answer(p < place);
                    asked += 1;
                    assert!(f.left() <= most - asked.min(most), "each answer leaves fewer to ask");
                }
                assert_eq!(f.found(), Some(place), "{n} chapters, the comic at {place}");
                assert!(asked <= most);
            }
        }
        assert_eq!(Find::new(7, 535).left(), 10, "a long novel takes ten at most");
        let mut f = Find::new(7, 40);
        assert!(!f.back(), "nothing answered yet");
        let first = f.probe();
        f.answer(true);
        assert_ne!(f.probe(), first);
        assert!(f.back());
        assert_eq!(f.probe(), first, "an answer taken back asks the same chapter again");
    }

    #[test]
    fn what_this_phone_read_stands_over_the_servers_answer() {
        let mut d = detail(5, 1);
        d.place = Some(NovelPlace { chapter: 1, block: 2, byte: 0, at: 100 });
        // Read here with no connection: chapters 1 and 2, and a newer place.
        let mut local = Local { place: Some(NovelPlace { chapter: 3, block: 4, byte: 9, at: 200 }), read: vec![1, 2, 40], cpm: 0.0 };
        apply(&mut d, &mut local);
        assert_eq!(d.chapters.iter().map(|c| c.read).collect::<Vec<_>>(), vec![true, true, true, false, false]);
        assert_eq!(d.place.map(|p| (p.chapter, p.block)), Some((3, 4)));
        // The server's place is the newer one (read on another phone): it wins, here too.
        let mut d = detail(5, 0);
        d.place = Some(NovelPlace { chapter: 4, block: 0, byte: 0, at: 300 });
        apply(&mut d, &mut local);
        assert_eq!(d.place.map(|p| p.chapter), Some(4));
        assert_eq!(local.place.map(|p| p.chapter), Some(4));
        // A place past the list (the novel was changed) is not one.
        let mut d = detail(2, 0);
        let mut local = Local { place: Some(NovelPlace { chapter: 9, block: 0, byte: 0, at: 900 }), ..Local::default() };
        apply(&mut d, &mut local);
        assert_eq!(d.place, None);
    }

    #[test]
    fn a_novel_is_a_book_with_a_section_per_chapter() {
        let dir_ = std::env::temp_dir().join(format!("leaf-novel-doc-{}", std::process::id()));
        std::fs::create_dir_all(dir(&dir_, 7)).unwrap();
        std::fs::write(text_file(&dir_, 7, "c1").unwrap(), r#"{"name":"Chapter 2: Name","paras":["One.","Two."]}"#).unwrap();
        assert_eq!(held_keys(&dir_, 7), vec!["c1"]);
        let chapters = vec![("c0".to_string(), "Chapter 1: Name".to_string()), ("c1".to_string(), "Chapter 2: Name".to_string())];
        let doc = build(&dir_, 7, "Ash and Ivory", &chapters);
        assert_eq!(doc.sections.len(), 2);
        assert!(!loaded(&doc, 0) && loaded(&doc, 1));
        assert_eq!(doc.sections[0].blocks.iter().map(|b| b.text.as_str()).collect::<Vec<_>>(), vec!["Chapter 1: Name"], "not here: its name alone");
        assert_eq!(doc.sections[1].blocks.iter().map(|b| b.text.as_str()).collect::<Vec<_>>(), vec!["Chapter 2: Name", "One.", "Two."]);
        assert_eq!(doc.toc.len(), 2);
        assert_eq!(doc.chapter_span(1, 1).0, "Chapter 2: Name");
        // A key that is not one names no file.
        assert_eq!(text_file(&dir_, 7, "../x"), None);
        let _ = std::fs::remove_dir_all(dir_);
    }

    #[test]
    fn the_bottom_key_says_where_reading_goes_on() {
        let mut nv = Novels::default();
        assert_eq!(site_key(&nv, 7), None);
        nv.detail.entry(7).or_default().data = Some(detail(5, 0));
        assert_eq!(site_key(&nv, 7), Some(("Read chapter 1: Name".to_string(), 0)));
        nv.detail.entry(7).or_default().data = Some(detail(5, 2));
        assert_eq!(site_key(&nv, 7), Some(("Continue chapter 3: Name".to_string(), 2)));
        assert!(nv.has(7));
        nv.forget(7);
        assert!(!nv.has(7));
    }
}

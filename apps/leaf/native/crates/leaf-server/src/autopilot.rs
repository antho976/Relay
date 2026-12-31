//! The autopilot: what makes following a series need nothing more from you.
//!
//! - **Follow** searches every installed source and pins the series to the one you can read the
//!   most chapters of in a row from where you are, ties to your preferred sources.
//! - **Every hour** it refreshes a sixth of the series (those checked longest ago, at most
//!   ceil(series / 6), so each is checked every `CHECK_EVERY` without a burst), keeps the next
//!   `ahead` unread chapters downloaded (Suwayomi converts them to WebP), and compares the other
//!   sources for at most ceil(series / 24) of them, so each is compared once a day: when yours is
//!   down to its last few chapters in a row and another has more, or yours failed three refreshes
//!   in a row, the other takes over, your place carried across ([`plan`]).
//! - **Every day** it updates the installed extensions, which is how a site's change gets fixed,
//!   makes the recommendations (`recs.rs`) and reads Webtoons.com's paid episodes ahead.
//! - Everything that reaches a source goes through its budget (`budget.rs`): the pass waits its
//!   turn and stays away from a source that asked for fewer requests; the phone never waits.
//! - Downloads wait in leaf-server's own line (`dl_queue`) and are handed to Suwayomi a couple
//!   per source at a time ([`Ctx::drain`]), so a big batch fills in steadily.

use std::collections::{HashMap, HashSet};
use std::path::PathBuf;
use std::sync::{Condvar, Mutex};
use std::time::{Duration, SystemTime, UNIX_EPOCH};

use leaf_proto::{Candidate, Chapter, Copy, Hit, PaidAhead, Series, SeriesDetail, SeriesDownload, gaps, pick_copies, same_work};
use serde_json::Value;

use crate::budget::{Budget, Kind, Lane};
use crate::store::Work;
use crate::suwa::{Manga, Suwa};

const HOUR: i64 = 3_600_000;
pub const CHECK_EVERY: i64 = 6 * HOUR;
pub const COMPARE_EVERY: i64 = 24 * HOUR;
pub const EXTENSIONS_EVERY: i64 = 24 * HOUR;
/// The most copies of one work a follow reads.
const MAX_FOLLOW_COPIES: usize = 24;
/// Failed refreshes in a row before another source is looked for at once.
pub const FAILS_BEFORE_MOVING: u32 = 3;
/// Downloaded chapters this many behind the last one read are removed from the server: you're
/// unlikely to go back that far, and if you do, opening one fetches it again.
pub const KEEP_BEHIND: f64 = 20.0;
/// A series moves for more chapters only when its own source has fewer than this many left to
/// read in a row: one chapter behind is filled from the linked copies, not worth a move.
pub const NEED_LEFT: u32 = 3;
/// And only when the other source has at least this many more: two sources that keep pace,
/// taking turns to post first, never trade the series back and forth.
pub const CLEAR_GAIN: u32 = 3;
/// How far a chapter number may stand from every other one and still count as the latest: a
/// source's misread "chapter 20241105" or a teaser numbered 1000 is not a new chapter.
const LONE_NUMBER: f64 = 50.0;
/// The start of the error a background request answers while its source is paused: not the
/// source's failure, so it never counts toward moving a series.
pub const PAUSED: &str = "paused: ";
/// The end of the error a phone's request answers when its source's ceilings are full: our own
/// refusal, not the source's failure.
pub const BUSY: &str = "is busy: too many requests this minute, try again shortly";
/// Chapters of one source in Suwayomi's download queue at a time.
const DOWNLOADING_PER_SOURCE: usize = 2;
/// Chapter pictures made per hourly pass (more when asked for by the phone, a few a minute).
const THUMBS_PER_PASS: usize = 60;
pub(crate) const WEBTOONS: &str = "Webtoons.com";
/// At most this many Webtoon list pages read for one search's paid warnings.
const PAID_LOOKS: usize = 4;

/// A page past the end of the chapter's list: the phone's count is out of date.
pub const NO_SUCH_PAGE: &str = "no such page";

/// A chapter's page addresses, the source they come from, and whether they are served from
/// Suwayomi's downloads (so asking for one reaches no site).
#[derive(Clone, Debug)]
pub struct PageList {
    pub urls: Vec<String>,
    pub source: String,
    pub local: bool,
    /// The chapter the pages are: the one asked for, or another copy's of the same number (a
    /// chapter read elsewhere). Its download is the one served, and its pages the ones hashed.
    pub chapter: i64,
}

pub struct Ctx {
    pub suwa: Suwa,
    pub store: crate::store::Shared,
    pub lang: String,
    /// Source names in the order `LEAF_SOURCES` gives them ("Asura Scans", "MangaDex"): the list
    /// until you change it from the phone; ask [`Ctx::prefs`] for the one in use (`sources.rs`).
    pub prefs: Vec<String>,
    /// Your sources as you set them from the phone, in order, on or off (`sources.rs`).
    pub roster: std::sync::Mutex<Vec<leaf_proto::SourcePref>>,
    /// How many unread chapters to keep downloaded per series.
    pub ahead: usize,
    /// Page addresses per chapter, so a page asks Suwayomi once for the list.
    pub pages: Mutex<HashMap<i64, PageList>>,
    /// leaf-server's data folder (backups go in `backups/`, pictures in `thumbs/`).
    pub data: std::path::PathBuf,
    /// Each source asked politely.
    pub budget: Budget,
    /// Suwayomi's download folder (`mangas/`), when shared: chapter pictures are cut from it.
    pub downloads: Option<PathBuf>,
    /// Chapters with a picture in `thumbs/`.
    pub thumbs: Mutex<HashSet<i64>>,
    /// Chapters whose picture the phone asked for before it was made.
    pub thumbs_wanted: Mutex<Vec<i64>>,
    /// Wakes the download line early (something was queued).
    pub kick: (Mutex<bool>, Condvar),
    /// The sources searched to tell whether a recommendation can be read (`LEAF_REC_SOURCES`).
    pub rec_source_names: Vec<String>,
    /// Titles looked for on them per day at most (`LEAF_REC_SEARCHES`).
    pub rec_searches: usize,
    /// The broad sources a search asks (`LEAF_SEARCH_SOURCES`); the others only when the phone
    /// asks for every source.
    pub search_sources: Vec<String>,
    /// What each source answered for a search lately: (normalised query, source) to (when, what).
    pub search_cache: Mutex<SearchCache>,
    /// Pages near chapters' edges by their pictures, and the ones hidden by hand (`promo.rs`).
    pub promo: Mutex<crate::promo::Seen>,
    /// Titles shown before they are added (`/v1/preview`): the entries asked, to (when, the detail).
    /// Pages of titles not added, by their entries, with when each stops being kept (ms).
    pub preview_cache: Mutex<HashMap<String, (i64, Value)>>,
    /// "Did you mean": a search's words to (when, AniList's title for them, if any).
    pub suggest_cache: Mutex<HashMap<String, (i64, Option<String>)>>,
    /// The collections' pictures, `<slug>.webp` (`LEAF_TAGART`).
    pub tagart: PathBuf,
    /// When this process started (ms), for the watch (`watch.rs`).
    pub started: i64,
    /// When the autopilot's thread last moved (ms; 0 before it starts).
    pub beat: std::sync::atomic::AtomicI64,
    /// Since when Suwayomi hasn't answered (ms; 0 while it answers).
    pub suwa_down_since: std::sync::atomic::AtomicI64,
    /// Chapters no source would send, left alone a while (`rest.rs`).
    pub trouble: Mutex<HashMap<i64, crate::rest::Trouble>>,
    /// Chapters whose list is being asked for: whoever else wants one waits for that answer.
    pub listing: (Mutex<HashSet<i64>>, Condvar),
    /// The novels' searches, line and chapters on their way (`novel.rs`).
    pub novels: crate::novel::Mem,
}

/// Each source's answers to searches: (normalised query, source) to (when, what it found).
pub type SearchCache = HashMap<(String, String), (i64, Vec<crate::suwa::Found>)>;

/// A source's answer to a search is used again for this long.
pub const SEARCH_KEEP_MS: i64 = 10 * 60_000;
/// A preview of a title not added yet is used again for this long.
pub const PREVIEW_KEEP_MS: i64 = 10 * 60_000;
/// A pick's page asked for ahead, as the day's picks are made, is kept this long.
pub const WARM_KEEP_MS: i64 = 26 * 3_600_000;
/// The most entries one preview tries, in the order the phone sent them.
const PREVIEW_TRIES: usize = 3;
/// AniList's answer to "did you mean" is used again for this long.
pub const SUGGEST_KEEP_MS: i64 = 24 * HOUR;
/// The most works a search answers with.
pub const SEARCH_MAX: usize = 20;

/// Which sources a search asks.
#[derive(Clone, Debug, PartialEq)]
pub enum Scope {
    /// The broad ones (`LEAF_SEARCH_SOURCES`).
    Broad,
    /// Every installed source ("Search all sources").
    All,
    /// One, by name (the phone asks each broad one apart, to show results as they come).
    One(String),
}

/// The sources a search in `scope` asks, from those installed (`names`): the broad ones that are
/// installed (every one, when none of them is), all, or the one named.
pub fn search_scope(names: &[String], broad: &[String], scope: &Scope) -> Vec<String> {
    let is = |a: &str, b: &str| a.trim().eq_ignore_ascii_case(b.trim());
    match scope {
        Scope::All => names.to_vec(),
        Scope::One(n) => names.iter().filter(|s| is(s, n)).cloned().collect(),
        Scope::Broad => {
            let picked: Vec<String> = broad.iter().filter_map(|b| names.iter().find(|s| is(s, b)).cloned()).collect();
            if picked.is_empty() { names.to_vec() } else { picked }
        }
    }
}

/// One source's answer, kept to what names the search ([`leaf_proto::title_has_words`]).
pub fn keep_matching(found: Vec<crate::suwa::Found>, query: &str) -> Vec<crate::suwa::Found> {
    found.into_iter().filter(|f| leaf_proto::title_has_words(&f.title, query)).collect()
}

/// Nightly backups kept.
const BACKUPS_KEPT: usize = 14;

/// Failed downloads of one source at once that pause it.
pub const FAILED_DOWNLOADS_PAUSE: usize = 2;

/// The sources with at least [`FAILED_DOWNLOADS_PAUSE`] failed downloads.
pub fn failed_sources(failed: &[(i64, String)]) -> Vec<String> {
    let mut counts: Vec<(String, usize)> = Vec::new();
    for (_, s) in failed {
        match counts.iter_mut().find(|(n, _)| n == s) {
            Some((_, c)) => *c += 1,
            None => counts.push((s.clone(), 1)),
        }
    }
    counts.into_iter().filter(|(_, c)| *c >= FAILED_DOWNLOADS_PAUSE).map(|(s, _)| s).collect()
}

/// A picture's type from its first bytes (JPEG, PNG, WebP, GIF), or `None` for anything else.
pub fn picture_kind(b: &[u8]) -> Option<&'static str> {
    if b.starts_with(&[0xFF, 0xD8, 0xFF]) {
        Some("image/jpeg")
    } else if b.starts_with(b"\x89PNG") {
        Some("image/png")
    } else if b.len() > 12 && &b[..4] == b"RIFF" && &b[8..12] == b"WEBP" {
        Some("image/webp")
    } else if b.starts_with(b"GIF8") {
        Some("image/gif")
    } else {
        None
    }
}

pub fn now_ms() -> i64 {
    SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_millis() as i64).unwrap_or(0)
}

pub fn log(words: &str) {
    eprintln!("leaf-server: {words}");
}

/// One source's copy of a series, as the autopilot weighs it.
#[derive(Clone, Debug, PartialEq)]
pub struct Offer {
    pub manga_id: i64,
    pub source: String,
    pub numbers: Vec<f64>,
}

impl Offer {
    pub fn of(m: &Manga) -> Offer {
        Offer { manga_id: m.id, source: m.source_name.clone(), numbers: m.chapters.iter().map(|c| c.number).collect() }
    }
    /// The furthest chapter it reaches: a misread lone number ("chapter 20241105") is not one
    /// ([`plausible_latest`]).
    fn latest(&self) -> f64 {
        plausible_latest(&self.numbers).unwrap_or(-1.0)
    }
}

/// How many chapters can be read in a row after `read_upto` (from chapter 1 when nothing is read).
pub fn run_after(numbers: &[f64], read_upto: Option<f64>) -> u32 {
    let mut whole: Vec<i64> = numbers.iter().filter(|n| n.is_finite() && **n >= 0.0).map(|n| n.floor() as i64).collect();
    whole.sort_unstable();
    whole.dedup();
    let mut next = read_upto.map(|r| r.floor() as i64 + 1).unwrap_or(1);
    let mut run = 0;
    while whole.binary_search(&next).is_ok() {
        run += 1;
        next += 1;
    }
    run
}

fn rank(source: &str, prefs: &[String]) -> usize {
    prefs.iter().position(|p| p.eq_ignore_ascii_case(source)).unwrap_or(prefs.len())
}

/// The offer to read from: the most chapters in a row from where you are, then the preferred
/// source, then the furthest chapter.
pub fn best<'a>(offers: &'a [Offer], read_upto: Option<f64>, prefs: &[String]) -> Option<&'a Offer> {
    offers.iter().filter(|o| !o.numbers.is_empty()).max_by(|a, b| {
        run_after(&a.numbers, read_upto)
            .cmp(&run_after(&b.numbers, read_upto))
            .then(rank(&b.source, prefs).cmp(&rank(&a.source, prefs)))
            .then(a.latest().total_cmp(&b.latest()))
    })
}

#[derive(Debug, PartialEq)]
pub enum Move {
    Stay,
    Switch { to: Offer, why: String },
}

/// Whether to leave the current source. Only for a clear gain and only when it matters, so the
/// translation you are reading is kept as long as it lasts: the current source has fewer than
/// `need` chapters left to read in a row and another has at least [`CLEAR_GAIN`] more, or the
/// current one stopped answering and another has at least as many, and reaches as far.
pub fn decide(cur: &Offer, fails: u32, alts: &[Offer], read_upto: Option<f64>, prefs: &[String], need: u32) -> Move {
    let Some(alt) = best(alts, read_upto, prefs) else { return Move::Stay };
    let (mine, theirs) = (run_after(&cur.numbers, read_upto), run_after(&alt.numbers, read_upto));
    // Both at nothing to read (you are caught up) is no reason to take a source that is behind.
    if fails >= FAILS_BEFORE_MOVING && theirs >= mine && (theirs > 0 || alt.latest() >= cur.latest()) {
        return Move::Switch { to: alt.clone(), why: format!("{} stopped answering", cur.source) };
    }
    if mine < need && theirs >= mine + CLEAR_GAIN {
        let more = theirs - mine;
        let why = if mine == 0 {
            format!("{} has the next {} chapter{}", alt.source, theirs, if theirs == 1 { "" } else { "s" })
        } else {
            format!("{} has {} more chapter{} to read", alt.source, more, if more == 1 { "" } else { "s" })
        };
        return Move::Switch { to: alt.clone(), why };
    }
    Move::Stay
}

/// Where reading has got to, as the autopilot weighs it: the furthest chapter read whose whole
/// number before it (as the series numbers them) is read too, or that is the first. A peek at the
/// newest chapter, read out of turn, is not the place (the phone is still told the furthest read,
/// `read_upto`): the chapters between are still to read. With no chapter so placed, the furthest
/// read.
pub fn reading_place(chapters: &[Chapter]) -> Option<f64> {
    let floor = |n: f64| n.floor() as i64;
    let mut whole: Vec<i64> = chapters.iter().filter(|c| c.number >= 0.0).map(|c| floor(c.number)).collect();
    whole.sort_unstable();
    whole.dedup();
    let read: HashSet<i64> = chapters.iter().filter(|c| c.read && c.number >= 0.0).map(|c| floor(c.number)).collect();
    let placed = (0..whole.len()).rev().find(|&i| read.contains(&whole[i]) && (i == 0 || read.contains(&whole[i - 1]))).map(|i| whole[i]);
    chapters.iter().filter(|c| c.read && placed.is_none_or(|w| c.number >= 0.0 && floor(c.number) == w)).map(|c| c.number).fold(None, |a: Option<f64>, n| Some(a.map_or(n, |a| a.max(n))))
}

/// The latest chapter worth announcing: the highest number that has another within
/// [`LONE_NUMBER`] of it (the highest of all when every number stands alone).
pub fn plausible_latest(numbers: &[f64]) -> Option<f64> {
    let mut n: Vec<f64> = numbers.iter().copied().filter(|n| n.is_finite() && *n >= 0.0).collect();
    n.sort_by(f64::total_cmp);
    n.dedup();
    let near = |i: usize| (i > 0 && n[i] - n[i - 1] <= LONE_NUMBER) || (i + 1 < n.len() && n[i + 1] - n[i] <= LONE_NUMBER);
    (0..n.len()).rev().find(|&i| near(i)).map(|i| n[i]).or(n.last().copied())
}

/// The series as the phone shows it: one copy per chapter number, read when any copy is read.
/// Chapters come from the series' own source; a whole number it lacks is filled from the linked
/// copies on other sources (`extras`), preferred sources first, and says where it came from.
/// A title not added yet as `/v1/series/{id}` answers it: id 0, nothing read, no bell, no
/// pictures of chapters.
pub fn preview_of(m: &Manga, prefs: &[String]) -> Value {
    let w = Work {
        id: 0,
        title: m.title.clone(),
        manga_id: m.id,
        source: m.source_name.clone(),
        followed_at: 0,
        fails: 0,
        checked_at: 0,
        compared_at: 0,
        latest: -1.0,
        updated_at: 0,
        note: None,
        bell: false,
        shelf: None,
    };
    let d = detail_of(&w, m, &[], prefs);
    let mut v = serde_json::to_value(&d).unwrap_or(Value::Null);
    if let Some(list) = v["chapters"].as_array_mut() {
        for c in list {
            c["thumb"] = Value::Bool(false);
        }
    }
    v
}

pub fn detail_of(w: &Work, m: &Manga, extras: &[Manga], prefs: &[String]) -> SeriesDetail {
    use std::collections::HashSet;
    let floor = |n: f64| n.floor() as i64;
    // The whole numbers the own source has (a part, 23.5, is not chapter 23), and every number
    // it has: a linked copy fills a whole number it lacks, and a part it lacks of one it lacks.
    let own: HashSet<i64> = m.chapters.iter().filter(|c| c.number >= 0.0 && c.number.fract() == 0.0).map(|c| floor(c.number)).collect();
    let own_exact: HashSet<u64> = m.chapters.iter().map(|c| c.number.to_bits()).collect();
    let mut from: HashMap<i64, &str> = HashMap::new();
    let mut pool: Vec<&crate::suwa::Ch> = m.chapters.iter().collect();
    let mut taken: HashSet<i64> = HashSet::new();
    let mut ordered: Vec<&Manga> = extras.iter().filter(|e| e.id != m.id).collect();
    ordered.sort_by_key(|e| rank(&e.source_name, prefs));
    for e in ordered {
        let copies: Vec<Copy> = e.chapters.iter().map(|c| Copy { id: c.id, number: c.number, group: c.group.clone(), uploaded_at: c.uploaded_at }).collect();
        let mut added: HashSet<i64> = HashSet::new();
        for c in pick_copies(&copies) {
            let f = floor(c.number);
            if own.contains(&f) || own_exact.contains(&c.number.to_bits()) || (taken.contains(&f) && !added.contains(&f)) {
                continue;
            }
            if let Some(ch) = e.chapters.iter().find(|x| x.id == c.id) {
                pool.push(ch);
                from.insert(ch.id, e.source_name.as_str());
                added.insert(f);
            }
        }
        taken.extend(added);
    }
    let copies: Vec<Copy> = pool.iter().map(|c| Copy { id: c.id, number: c.number, group: c.group.clone(), uploaded_at: c.uploaded_at }).collect();
    let by_id: HashMap<i64, &crate::suwa::Ch> = pool.iter().map(|c| (c.id, *c)).collect();
    let mut read_numbers: Vec<f64> = m.chapters.iter().chain(extras.iter().flat_map(|e| e.chapters.iter())).filter(|c| c.read).map(|c| c.number).collect();
    read_numbers.sort_by(f64::total_cmp);
    let chapters: Vec<Chapter> = pick_copies(&copies)
        .into_iter()
        .map(|c| {
            let ch = by_id[&c.id];
            Chapter {
                id: ch.id,
                number: ch.number,
                name: ch.name.clone(),
                group: ch.group.clone(),
                pages: ch.pages,
                read: read_numbers.binary_search_by(|n| n.total_cmp(&ch.number)).is_ok(),
                last_page: ch.last_page,
                downloaded: ch.downloaded,
                uploaded_at: ch.uploaded_at,
                from: from.get(&ch.id).map(|s| s.to_string()),
            }
        })
        .collect();
    let numbers: Vec<f64> = chapters.iter().map(|c| c.number).collect();
    let read_upto = chapters.iter().filter(|c| c.read).map(|c| c.number).fold(None, |a: Option<f64>, n| Some(a.map_or(n, |a| a.max(n))));
    let series = Series {
        id: w.id,
        // The title you followed, not the current source's: after a move it would change under you.
        title: w.title.clone(),
        author: m.author.clone(),
        source: m.source_name.clone(),
        status: m.status.clone(),
        chapters: chapters.len() as u32,
        read_upto,
        unread: chapters.iter().filter(|c| !c.read).count() as u32,
        latest: numbers.iter().copied().fold(None, |a: Option<f64>, n| Some(a.map_or(n, |a| a.max(n)))),
        gaps: gaps(&numbers),
        updated_at: w.updated_at,
        note: w.note.clone(),
        bell: w.bell,
        shelf: w.shelf.clone(),
        added_at: w.followed_at,
        last_read_at: m.chapters.iter().chain(extras.iter().flat_map(|e| e.chapters.iter())).map(|c| c.last_read_at).max().unwrap_or(0),
    };
    SeriesDetail { series, description: m.description.clone(), chapters }
}

impl Ctx {
    /// The store, locked. Never hold the guard across a call that may lock it again: keep each
    /// use to one statement (`let w = self.store().work(id);`), not an `if let` condition.
    pub(crate) fn store(&self) -> crate::store::Held<'_> {
        self.store.lock()
    }

    /// A request that reaches `source` (a site, through Suwayomi, or AniList), through its
    /// budget: the foreground goes at once and is counted; the background waits its turn, or
    /// answers [`PAUSED`] while the source asked for fewer requests. A rate limit in the answer
    /// pauses the source's background work (kept across restarts).
    pub(crate) fn ask<T>(&self, source: &str, lane: Lane, f: impl FnOnce() -> Result<T, String>) -> Result<T, String> {
        self.ask_as(source, lane, Kind::Api, f)
    }

    /// [`Ctx::ask`] for a kind of request counted apart (a page list, a picture).
    pub(crate) fn ask_as<T>(&self, source: &str, lane: Lane, kind: Kind, f: impl FnOnce() -> Result<T, String>) -> Result<T, String> {
        let wait = match lane {
            Lane::Fore => self.budget.fore(source, kind, now_ms()).map_err(|_| format!("{source} {BUSY}"))?,
            Lane::Back => self.budget.book_as(source, kind, now_ms()).map_err(|until| format!("{PAUSED}{source} asked for fewer requests (until {until})"))?,
        };
        if wait > 0 {
            std::thread::sleep(Duration::from_millis(wait as u64));
        }
        let r = f();
        if let Err(e) = &r
            && let Some(p) = self.budget.answer(source, Some(e), now_ms())
        {
            log(&format!("{source}: background work paused for {} min: {e}", (p.until - p.last_at) / 60_000));
            self.store().set(&format!("pause:{source}"), &p.encode());
        }
        // The source asking for fewer requests is not its failure: never counted toward a move.
        match r {
            Err(e) if lane == Lane::Back && crate::budget::looks_limited(&e) => Err(format!("{PAUSED}{source} asked for fewer requests: {e}")),
            r => r,
        }
    }

    /// Pauses kept from before a restart.
    pub fn restore_pauses(&self) {
        let kept = self.store().with_prefix("pause:");
        for (k, v) in kept {
            if let Some(p) = crate::budget::Pause::decode(&v) {
                self.budget.restore(&k["pause:".len()..], p);
            }
        }
    }

    fn paused(&self, source: &str) -> bool {
        self.budget.paused(source, now_ms()).is_some()
    }

    /// A manga fetched from its source now, through the source's budget.
    fn refresh(&self, manga_id: i64, source: Option<&str>, lane: Lane) -> Result<Manga, String> {
        let source = match source {
            Some(s) => s.to_string(),
            None => self.suwa.source_of(manga_id)?,
        };
        self.ask(&source, lane, || self.suwa.refresh(manga_id))
    }

    /// The work's linked copies on other sources, as Suwayomi last stored them.
    pub(crate) fn extras(&self, w: &Work) -> Vec<Manga> {
        let links = self.store().links(w.id);
        links.into_iter().filter(|id| *id != w.manga_id).filter_map(|id| self.suwa.manga(id).ok()).collect()
    }

    pub(crate) fn detail_now(&self, w: &Work, m: &Manga) -> SeriesDetail {
        let extras = self.extras(w);
        self.detail_with(w, m, &extras, &self.moved())
    }

    /// [`Self::detail_now`] from copies and moved chapters already in hand (`/v1/library` reads
    /// them once for every series).
    fn detail_with(&self, w: &Work, m: &Manga, extras: &[Manga], moved: &HashMap<i64, String>) -> SeriesDetail {
        let mut d = detail_of(w, m, extras, &self.prefs());
        // A chapter moved to another copy is downloaded when that copy is.
        if !moved.is_empty() {
            for c in &mut d.chapters {
                if let Some(to) = moved.get(&c.id) {
                    c.downloaded = self.moved_copy(c.id, to).is_some_and(|x| x.2);
                }
            }
        }
        d
    }

    /// Chapters moved to another copy of their work (`elsewhere:{id}`: one you said was broken,
    /// or one downloaded blank), and the source each moved to ("" or "1": the best ranked).
    pub fn moved(&self) -> HashMap<i64, String> {
        self.store().with_prefix("elsewhere:").into_iter().filter_map(|(k, v)| Some((k.strip_prefix("elsewhere:")?.parse().ok()?, v))).collect()
    }

    /// The copy a moved chapter comes from: its chapter id there, the source, and whether it is
    /// downloaded there. From Suwayomi's records: no site is asked.
    fn moved_copy(&self, chapter_id: i64, to: &str) -> Option<(i64, String, bool)> {
        let (manga_id, number) = self.suwa.chapter_place(chapter_id).ok()?;
        let work = self.store().work_of_any(manga_id)?;
        let mut copies: Vec<Manga> = std::iter::once(work.manga_id).chain(self.store().links(work.id)).filter(|id| *id != manga_id).filter_map(|id| self.suwa.manga(id).ok()).collect();
        let prefs = self.prefs();
        copies.sort_by_key(|m| (m.source_name != to, rank(&m.source_name, &prefs)));
        copies.iter().find_map(|m| m.chapters.iter().find(|c| c.number == number).map(|c| (c.id, m.source_name.clone(), c.downloaded)))
    }

    /// A chapter downloaded blank (a source that sent zeros for its pictures, as MangaFire did
    /// for one chapter on 2026-11-26): the download goes, and the chapter is read and downloaded
    /// from another copy of the work from now on.
    pub fn move_blank(&self, chapter_id: i64) {
        log(&format!("chapter {chapter_id}: downloaded blank; read from another source from now on"));
        let _ = self.delete_downloads(&[chapter_id]);
        let key = format!("elsewhere:{chapter_id}");
        if self.store().get(&key).is_none() {
            self.store().set(&key, "");
        }
        self.forget_pages(chapter_id);
        self.queue_downloads(&[(chapter_id, String::new())]);
    }

    pub fn detail(&self, id: i64) -> Result<SeriesDetail, String> {
        let w = self.store().work(id).ok_or("no such series")?;
        let m = self.manga_of(&w)?;
        Ok(self.detail_now(&w, &m))
    }

    /// The series' manga: Suwayomi's, or for one a rebuild didn't find again (parked at minus its
    /// own id, `rebuild.rs`) one standing in, its title and source with no chapters, so it is
    /// still listed and "Wrong series?" can pin it again.
    pub(crate) fn manga_of(&self, w: &Work) -> Result<Manga, String> {
        if w.manga_id < 0 {
            return Ok(Manga { id: w.manga_id, title: w.title.clone(), source_name: w.source.clone(), ..Default::default() });
        }
        self.suwa.manga(w.manga_id)
    }

    /// What the backup said was read of a series a rebuild didn't find again (`parked:{id}`).
    pub(crate) fn parked_read(&self, id: i64) -> Vec<f64> {
        let kept = self.store().get(&format!("parked:{id}"));
        kept.and_then(|v| serde_json::from_str(&v).ok()).unwrap_or_default()
    }

    /// Paid episodes ahead on Webtoons.com, as the daily look found them, less what the series
    /// has now (`latest`): a chapter another source brings leaves the range at once.
    pub fn paid(&self, id: i64, latest: Option<f64>) -> Option<PaidAhead> {
        let kept = self.store().get(&format!("paid:{id}"));
        kept.and_then(|v| serde_json::from_str(&v).ok()).and_then(|p| crate::webtoon::still_paid(p, latest))
    }

    /// Whether you asked to hear when a source other than Webtoon has the series: None when one
    /// has it already (nothing to wait for), else whether the watch is on.
    pub fn watch(&self, s: &Series) -> Option<bool> {
        let only_webtoon = s.source.eq_ignore_ascii_case(WEBTOONS) && self.store().link_sources(s.id).iter().all(|(_, src)| src.eq_ignore_ascii_case(WEBTOONS));
        only_webtoon.then(|| self.store().get(&format!("watch:{}", s.id)).is_some())
    }

    /// `POST /v1/series/{id}/watch`: tell me when a source other than Webtoon has it. The daily
    /// comparison looks at every source; it says so once ("elsewhere") and the watch ends.
    pub fn set_watch(&self, id: i64, on: bool) -> Result<(), String> {
        let w = self.store().work(id).ok_or("no such series")?;
        if on {
            self.store().set(&format!("watch:{}", w.id), "1");
        } else {
            self.store().del(&format!("watch:{}", w.id));
        }
        Ok(())
    }

    /// A series as sent: [`Series`] and the fields the phone's struct doesn't have yet (`paid`,
    /// `watch`, `stars`, and from its chapters `uploads` and `genres`).
    fn series_json(&self, d: &SeriesDetail, m: &Manga) -> Value {
        let s = &d.series;
        let mut v = serde_json::to_value(s).unwrap_or(Value::Null);
        v["paid"] = serde_json::to_value(self.paid(s.id, s.latest)).unwrap_or(Value::Null);
        v["watch"] = serde_json::to_value(self.watch(s)).unwrap_or(Value::Null);
        v["stars"] = serde_json::to_value(self.stars(s.id)).unwrap_or(Value::Null);
        v["uploads"] = serde_json::to_value(uploads(&d.chapters)).unwrap_or(Value::Null);
        v["genres"] = serde_json::to_value(&m.genres).unwrap_or(Value::Null);
        v["novel"] = serde_json::to_value(self.novel_brief(s.id)).unwrap_or(Value::Null);
        v
    }

    /// Your own rating of a series, 1 to 5 stars.
    pub fn stars(&self, id: i64) -> Option<u8> {
        let v = self.store().get(&format!("stars:{id}"));
        v.and_then(|v| v.parse().ok()).filter(|n| (1..=5).contains(n))
    }

    /// `POST /v1/series/{id}/rating`.
    pub fn set_stars(&self, id: i64, stars: Option<u8>) -> Result<(), String> {
        let w = self.store().work(id).ok_or("no such series")?;
        match stars.filter(|n| (1..=5).contains(n)) {
            Some(n) => self.store().set(&format!("stars:{}", w.id), &n.to_string()),
            None => self.store().del(&format!("stars:{}", w.id)),
        }
        Ok(())
    }

    /// `GET /v1/library`. Every series and its linked copies come from Suwayomi in a few
    /// requests (not one per series and per copy), and the moved chapters are read once.
    pub fn library_json(&self) -> Value {
        let works = self.store().works();
        let links: Vec<Vec<i64>> = {
            let st = self.store();
            works.iter().map(|w| st.links(w.id)).collect()
        };
        // A series a rebuild didn't find again has no manga (a negative id): never asked for.
        let ids: Vec<i64> = works.iter().zip(&links).flat_map(|(w, l)| std::iter::once(w.manga_id).chain(l.iter().copied())).filter(|id| *id > 0).collect();
        let got = self.suwa.mangas(&ids);
        let moved = self.moved();
        Value::Array(
            works
                .iter()
                .zip(&links)
                .filter_map(|(w, l)| {
                    // A series a rebuild didn't find again stands in from its own row (`manga_of`).
                    let m = if w.manga_id < 0 { self.manga_of(w).ok()? } else { got.get(&w.manga_id)?.clone() };
                    let extras: Vec<Manga> = l.iter().filter(|id| **id != w.manga_id).filter_map(|id| got.get(id).cloned()).collect();
                    Some(self.series_json(&self.detail_with(w, &m, &extras, &moved), &m))
                })
                .collect(),
        )
    }

    /// `GET /v1/series/{id}`: with `paid` on the series and `thumb` on each chapter.
    pub fn detail_json(&self, id: i64) -> Result<Value, String> {
        let w = self.store().work(id).ok_or("no such series")?;
        let m = self.manga_of(&w)?;
        let d = self.detail_now(&w, &m);
        let mut v = serde_json::to_value(&d).map_err(|e| e.to_string())?;
        v["series"] = self.series_json(&d, &m);
        let made = self.thumbs.lock().unwrap_or_else(|p| p.into_inner());
        if let Some(list) = v["chapters"].as_array_mut() {
            for (c, json) in d.chapters.iter().zip(list.iter_mut()) {
                json["thumb"] = Value::Bool(made.contains(&c.id));
            }
        }
        Ok(v)
    }

    /// Looks for the work on every other source now (and links what it finds), as the daily
    /// pass would: right after a follow, so the best source and the missing chapters are there
    /// within a minute instead of tomorrow.
    pub fn compare_now(&self, id: i64) {
        let Some(w) = self.store().work(id) else { return };
        let Ok(m) = self.suwa.manga(w.manga_id) else { return };
        let d = self.detail_now(&w, &m);
        self.compare(&w, &m, &d, 0, now_ms());
        // Read into a local first: a guard in an `if let` lives through its block, and
        // `detail_now` takes the store again (a deadlock that froze every request, 2026-11-22).
        let work = self.store().work(id);
        if let Some(w) = work
            && let Ok(m) = self.suwa.manga(w.manga_id)
        {
            self.keep_ahead(&self.detail_now(&w, &m));
        }
    }

    /// One source's answer to a search: the one kept from the last [`SEARCH_KEEP_MS`] for the same
    /// words, else asked now (as the phone's request), kept to the titles that name the search.
    fn search_one(&self, src: &crate::suwa::Source, query: &str, now: i64) -> Result<Vec<crate::suwa::Found>, String> {
        let key = (leaf_proto::norm_title(query), src.name.clone());
        let kept = self.search_cache.lock().unwrap_or_else(|p| p.into_inner()).get(&key).filter(|(at, _)| now - at < SEARCH_KEEP_MS).map(|(_, v)| v.clone());
        if let Some(v) = kept {
            return Ok(v);
        }
        let r = self.ask(&src.name, Lane::Fore, || self.suwa.search(&src.id, query));
        // Our own budget's refusal says nothing of the source.
        if !matches!(&r, Err(e) if e.ends_with(BUSY)) {
            self.note_source(&src.name, r.as_ref().err());
        }
        let found = keep_matching(r?, query);
        let mut cache = self.search_cache.lock().unwrap_or_else(|p| p.into_inner());
        cache.retain(|_, (at, _)| now - *at < SEARCH_KEEP_MS);
        cache.insert(key, (now, found.clone()));
        Ok(found)
    }

    /// The names a search in `scope` asks (`GET /v1/search/sources` lists the broad ones).
    pub fn search_names(&self, scope: &Scope) -> Result<(Vec<String>, u32), String> {
        // Sources turned off are not searched (`sources.rs`).
        let installed: Vec<String> = self.active_sources()?.into_iter().map(|s| s.name).collect();
        Ok((search_scope(&installed, &self.search_sources, scope), installed.len() as u32))
    }

    /// A search: the sources in `scope` asked at once (each answer kept ten minutes), only titles
    /// that name the search, grouped by work, found on more sources first, at most [`SEARCH_MAX`].
    pub fn search(&self, query: &str, scope: &Scope) -> Result<Vec<Candidate>, String> {
        let installed = self.active_sources()?;
        let names = search_scope(&installed.iter().map(|s| s.name.clone()).collect::<Vec<_>>(), &self.search_sources, scope);
        let sources: Vec<&crate::suwa::Source> = installed.iter().filter(|s| names.contains(&s.name)).collect();
        let now = now_ms();
        let found: Vec<(String, Vec<crate::suwa::Found>)> = std::thread::scope(|s| {
            let handles: Vec<_> = sources.iter().map(|src| s.spawn(move || (src.name.clone(), self.search_one(src, query, now)))).collect();
            handles
                .into_iter()
                .filter_map(|h| h.join().ok())
                .filter_map(|(name, r)| match r {
                    Ok(v) => Some((name, v)),
                    Err(e) => {
                        log(&format!("search {name}: {e}"));
                        None
                    }
                })
                .collect()
        });
        let works = self.store().works();
        let mut out: Vec<Candidate> = Vec::new();
        for (source, list) in found {
            for f in list {
                let hit = Hit { manga_id: f.id, source: source.clone() };
                match out.iter_mut().find(|c| same_work(&c.title, &f.title)) {
                    Some(c) if !c.hits.iter().any(|h| h.source == source) => c.hits.push(hit),
                    Some(_) => {}
                    None => out.push(Candidate { title: f.title.clone(), cover_of: Some(f.id), hits: vec![hit], followed: None, paid: None }),
                }
            }
        }
        let prefs = self.prefs();
        for c in &mut out {
            c.followed = works.iter().find(|w| c.hits.iter().any(|h| h.manga_id == w.manga_id) || same_work(&w.title, &c.title)).map(|w| w.id);
            c.hits.sort_by_key(|h| rank(&h.source, &prefs));
        }
        // Found on more sources first: more likely the work you meant.
        out.sort_by_key(|c| std::cmp::Reverse(c.hits.len()));
        out.truncate(SEARCH_MAX);
        self.warn_paid(&mut out, now);
        Ok(out)
    }

    /// A result found only on Webtoon whose newer episodes are sold there: its paid range
    /// (`Candidate::paid`), from the list page (kept a day; asked as the phone waits, at most
    /// [`PAID_LOOKS`] in one search).
    fn warn_paid(&self, out: &mut [Candidate], now: i64) {
        let only: Vec<(usize, String)> = out
            .iter()
            .enumerate()
            .filter(|(_, c)| c.followed.is_none() && !c.hits.is_empty() && c.hits.iter().all(|h| h.source.eq_ignore_ascii_case(WEBTOONS)))
            .filter_map(|(i, c)| self.webtoon_url(c.hits[0].manga_id).map(|u| (i, u)))
            .take(PAID_LOOKS)
            .collect();
        let found: Vec<(usize, Option<PaidAhead>)> = std::thread::scope(|s| {
            let hs: Vec<_> = only
                .iter()
                .map(|(i, url)| {
                    s.spawn(move || {
                        let l = self.listing(url, Lane::Fore, now).ok().flatten();
                        (*i, l.and_then(|l| crate::webtoon::paid_ahead(&l, Some(l.free), url)))
                    })
                })
                .collect();
            hs.into_iter().filter_map(|h| h.join().ok()).collect()
        });
        for (i, p) in found {
            out[i].paid = p;
        }
    }

    /// `GET /v1/preview?manga_id=a,b`: a title not in My space, in the shape `/v1/series/{id}`
    /// answers (its id 0), so the phone shows its page before anything is added. The entries are
    /// tried in the order sent until one answers with chapters, each asked as the phone waits
    /// (`Lane::Fore`, through its source's budget); the answer is kept ten minutes. Nothing is
    /// added, to My space or to Suwayomi's library. An entry already linked to a work answers that
    /// work's own detail (its id set), and the phone opens that page instead.
    pub fn preview_json(&self, manga_ids: &[i64]) -> Result<Value, String> {
        self.preview_as(manga_ids, Lane::Fore, PREVIEW_KEEP_MS)
    }

    /// [`Ctx::preview_json`], asked in `lane` and kept `keep_ms` (the day's picks are asked ahead,
    /// in the background, and kept a day).
    pub fn preview_as(&self, manga_ids: &[i64], lane: Lane, keep_ms: i64) -> Result<Value, String> {
        if manga_ids.is_empty() {
            return Err("preview what?".into());
        }
        let linked = manga_ids.iter().find_map(|id| self.store().work_of_any(*id));
        if let Some(w) = linked {
            return self.detail_json(w.id);
        }
        let key = manga_ids.iter().map(i64::to_string).collect::<Vec<_>>().join(",");
        let now = now_ms();
        let kept = self.preview_cache.lock().unwrap_or_else(|p| p.into_inner()).get(&key).filter(|(until, _)| now < *until).map(|(_, v)| v.clone());
        if let Some(v) = kept {
            return Ok(v);
        }
        let mut last = Err("none of its entries answered".to_string());
        for &m in manga_ids.iter().take(PREVIEW_TRIES) {
            match self.refresh(m, None, lane) {
                Ok(manga) if !manga.chapters.is_empty() => {
                    self.note_source(&manga.source_name, None);
                    let mut v = preview_of(&manga, &self.prefs());
                    // Only on Webtoon: its paid episodes ahead, and the watch for another source.
                    if manga_ids.len() == 1 && manga.source_name.eq_ignore_ascii_case(WEBTOONS) {
                        let numbers: Vec<f64> = manga.chapters.iter().map(|c| c.number).collect();
                        let paid = self.webtoon_url(m).and_then(|url| {
                            let l = self.listing(&url, lane, now).ok().flatten()?;
                            crate::webtoon::paid_ahead(&l, plausible_latest(&numbers), &url)
                        });
                        v["series"]["paid"] = serde_json::to_value(paid).unwrap_or(Value::Null);
                        v["series"]["watch"] = Value::Bool(false);
                    }
                    let mut cache = self.preview_cache.lock().unwrap_or_else(|p| p.into_inner());
                    cache.retain(|_, (until, _)| now < *until);
                    cache.insert(key, (now + keep_ms, v.clone()));
                    return Ok(v);
                }
                Ok(_) => last = Err("no chapters there yet".into()),
                Err(e) => {
                    log(&format!("preview {m}: {e}"));
                    last = Err(e);
                }
            }
        }
        last
    }

    /// `GET /v1/search/suggest?q=`: a title AniList knows that the words were probably meant to
    /// spell ("aweking contract": The Awakening Contract), for a search that found nothing. AniList's
    /// own search takes no typos, so each of the two longest words is searched alone and the titles
    /// (and their other names) are scored against all the words ([`crate::anilist::closest`]). At
    /// most two requests, as the phone waits, through AniList's budget; kept a day.
    pub fn suggest(&self, query: &str) -> Result<Option<String>, String> {
        let key = leaf_proto::norm_title(query);
        if key.chars().count() < 3 {
            return Ok(None);
        }
        let now = now_ms();
        let kept = self.suggest_cache.lock().unwrap_or_else(|p| p.into_inner()).get(&key).filter(|(at, _)| now - at < SUGGEST_KEEP_MS).map(|(_, v)| v.clone());
        if let Some(v) = kept {
            return Ok(v);
        }
        let mut words: Vec<&str> = key.split(' ').filter(|w| w.chars().count() >= 4).collect();
        words.sort_by_key(|w| std::cmp::Reverse(w.chars().count()));
        words.dedup();
        let mut found = None;
        for w in words.into_iter().take(2) {
            let names = self.ask("AniList", Lane::Fore, || crate::anilist::names_for(w))?;
            if let Some(t) = crate::anilist::closest(&names, query) {
                found = Some(t);
                break;
            }
        }
        let mut cache = self.suggest_cache.lock().unwrap_or_else(|p| p.into_inner());
        cache.retain(|_, (at, _)| now - *at < SUGGEST_KEEP_MS);
        cache.insert(key, (now, found.clone()));
        Ok(found)
    }

    /// Follows a work found by search: each source's copy is read, the best one pinned.
    pub fn follow(&self, title: &str, manga_ids: &[i64]) -> Result<Series, String> {
        // A copy already linked to a work is that work, not a second one.
        if let Some(w) = manga_ids.iter().find_map(|id| self.store().work_of_any(*id)) {
            return self.detail(w.id).map(|d| d.series);
        }
        // One source asked per thread: as many as there are sources, not as many as were sent.
        let manga_ids = &manga_ids[..manga_ids.len().min(MAX_FOLLOW_COPIES)];
        let mangas: Vec<Manga> = std::thread::scope(|s| {
            let hs: Vec<_> = manga_ids.iter().map(|id| s.spawn(move || self.refresh(*id, None, Lane::Fore))).collect();
            hs.into_iter()
                .filter_map(|h| h.join().ok())
                .filter_map(|r| r.map_err(|e| log(&format!("follow {title}: a source left out: {e}"))).ok())
                .collect()
        });
        let offers: Vec<Offer> = mangas.iter().map(Offer::of).collect();
        let pick = best(&offers, None, &self.prefs()).ok_or("no source has chapters of it")?;
        let m = mangas.iter().find(|m| m.id == pick.manga_id).expect("the offer's manga");
        self.suwa.set_in_library(m.id, true)?;
        let now = now_ms();
        let latest = plausible_latest(&pick.numbers).unwrap_or(-1.0);
        let id = self.store().add_work(if m.title.is_empty() { title } else { &m.title }, m.id, &m.source_name, latest, now)?;
        let others: Vec<String> = offers.iter().filter(|o| o.manga_id != m.id).map(|o| format!("{} ({})", o.source, run_after(&o.numbers, None))).collect();
        let words = if others.is_empty() {
            format!("Following {} on {}", m.title, m.source_name)
        } else {
            format!("Following {} on {}: {} chapters in a row, others: {}", m.title, m.source_name, run_after(&pick.numbers, None), others.join(", "))
        };
        self.store().event(now, Some(id), "info", &words);
        let w = self.store().work(id).ok_or("the series just added")?;
        let d = self.detail_now(&w, m);
        self.keep_ahead(&d);
        Ok(d.series)
    }

    /// Every title the work goes by: its own, then the ones AniList knows (fetched once a week at
    /// most, and only while none are known).
    fn names(&self, w: &Work, now: i64, lane: Lane) -> Vec<String> {
        let mut names = self.store().aliases(w.id);
        let key = format!("aliases_at:{}", w.id);
        let tried = self.store().get(&key).and_then(|v| v.parse::<i64>().ok()).is_some_and(|at| now - at < 7 * COMPARE_EVERY);
        if names.is_empty() && !tried {
            match self.ask("AniList", lane, || crate::anilist::titles(&w.title)) {
                Ok(found) => {
                    self.store().add_aliases(w.id, &found);
                    names = found;
                }
                Err(e) if e.starts_with(PAUSED) => return vec![w.title.clone()],
                Err(e) => log(&format!("titles of {}: {e}", w.title)),
            }
            self.store().set(&key, &now.to_string());
        }
        names.insert(0, w.title.clone());
        names
    }

    /// Marks every chapter numbered below `before` read, on the series' own source and its linked
    /// copies; the chapter you're on is then the one downloaded ahead. With `unread_after`, every
    /// chapter from `before` on is marked unread too: progress set right by hand.
    /// Chapters up to this number were read on Webtoon (`wt_read:{id}`).
    pub fn webtoon_read(&self, id: i64) -> Option<f64> {
        self.store().get(&format!("wt_read:{id}")).and_then(|v| v.parse().ok())
    }

    /// `POST /v1/series/{id}/webtoon`: read on Webtoon up to `upto`; the chapters here already are
    /// marked read, and the ones another source brings later come in read.
    pub fn set_webtoon_read(&self, id: i64, upto: f64) -> Result<u32, String> {
        if !upto.is_finite() || upto < 0.0 {
            return Err("up to which chapter?".into());
        }
        self.store().work(id).ok_or("no such series")?;
        let key = format!("wt_read:{id}");
        let before = self.webtoon_read(id).unwrap_or(0.0);
        self.store().set(&key, &upto.max(before).to_string());
        self.read_before(id, upto + 0.5, false)
    }

    pub fn read_before(&self, id: i64, before: f64, unread_after: bool) -> Result<u32, String> {
        let w = self.store().work(id).ok_or("no such series")?;
        let m = self.suwa.manga(w.manga_id)?;
        let extras = self.extras(&w);
        let all: Vec<(i64, f64, bool)> = m.chapters.iter().chain(extras.iter().flat_map(|e| e.chapters.iter())).map(|c| (c.id, c.number, c.read)).collect();
        let (ids, back) = read_marks(&all, before, unread_after);
        for part in ids.chunks(200) {
            self.suwa.mark(part, Some(true), None)?;
        }
        for part in back.chunks(200) {
            self.suwa.mark(part, Some(false), Some(0))?;
        }
        let m = self.suwa.manga(w.manga_id)?;
        self.keep_ahead(&self.detail_now(&w, &m));
        Ok((ids.len() + back.len()) as u32)
    }

    /// Followed series that look like one work, as pairs (lower id first): their titles, or the
    /// titles they go by elsewhere, name the same work ([`duplicate_pairs`]), and the owner has not
    /// said they differ ([`Ctx::not_duplicates`]).
    pub fn duplicates(&self) -> Vec<[i64; 2]> {
        let st = self.store();
        let works: Vec<(i64, Vec<String>)> = st
            .works()
            .into_iter()
            .map(|w| {
                let mut names = vec![w.title.clone()];
                names.extend(st.aliases(w.id));
                (w.id, names)
            })
            .collect();
        duplicate_pairs(&works).into_iter().filter(|[a, b]| st.get(&format!("notdup:{a}:{b}")).is_none()).collect()
    }

    /// Two series said not to be the same: never suggested again.
    pub fn not_duplicates(&self, a: i64, b: i64) {
        self.store().set(&format!("notdup:{}:{}", a.min(b), a.max(b)), "1");
    }

    /// Two follows of one work made one: `other` goes, its copies (own and linked) become
    /// `keep`'s links, its other titles its aliases, its bell and shelf carried when `keep` has
    /// none, and `keep` read as far as either was.
    pub fn merge(&self, keep: i64, other: i64) -> Result<(), String> {
        if keep == other {
            return Err("that's the same series".into());
        }
        let (k, o, links, aliases) = {
            let st = self.store();
            let k = st.work(keep).ok_or("no such series")?;
            let o = st.work(other).ok_or("no such series")?;
            (k, o.clone(), st.link_sources(o.id), st.aliases(o.id))
        };
        let furthest = |w: &Work| -> Result<Option<f64>, String> {
            let m = self.suwa.manga(w.manga_id)?;
            let extras = self.extras(w);
            Ok(m.chapters.iter().chain(extras.iter().flat_map(|e| e.chapters.iter())).filter(|c| c.read && c.number >= 0.0).map(|c| c.number).reduce(f64::max))
        };
        let (fk, fo) = (furthest(&k)?, furthest(&o)?);
        let _ = self.suwa.set_in_library(o.manga_id, false);
        // The other's novel becomes this one's, unless it has its own.
        self.novel_merged(o.id, k.id);
        {
            let st = self.store();
            st.remove_work(o.id);
            st.add_link(k.id, o.manga_id, &o.source);
            for (m, source) in links {
                st.add_link(k.id, m, &source);
            }
            let mut names = vec![o.title.clone()];
            names.extend(aliases);
            st.add_aliases(k.id, &names);
            if o.bell && !k.bell {
                st.set_bell(k.id, true);
            }
            if k.shelf.is_none() && o.shelf.is_some() {
                st.set_shelf(k.id, o.shelf.as_deref());
            }
        }
        self.lists_renamed(o.id, k.id);
        if let Some(f) = fo
            && fk.is_none_or(|k| f > k)
        {
            // Read to `f`, with its parts (71.1 goes with 71).
            let before = if f.fract() == 0.0 { f + 1.0 } else { f + 1e-6 };
            self.read_before(k.id, before, false)?;
        }
        Ok(())
    }

    /// Due for a comparison at the next hourly pass.
    pub fn compare_soon(&self, id: i64) {
        self.store().compared(id, 0);
    }

    pub fn set_bell(&self, id: i64, on: bool) -> Result<(), String> {
        let w = self.store().work(id).ok_or("no such series")?;
        self.store().set_bell(w.id, on);
        Ok(())
    }

    /// A chapter downloaded because you tapped it (kept until you remove it): handed to Suwayomi
    /// at once, counted as the reader's.
    pub fn download(&self, chapter_id: i64, on: bool) -> Result<(), String> {
        if !on {
            self.store().unqueue_downloads(&[chapter_id]);
            return self.delete_downloads(&[chapter_id]);
        }
        // A moved chapter downloads from the copy it moved to.
        if let Some(to) = self.moved().get(&chapter_id) {
            return match self.moved_copy(chapter_id, to) {
                Some((id, source, false)) => self.ask(&source, Lane::Fore, || self.suwa.enqueue(&[id])),
                Some(_) => Ok(()),
                None => Err("No other source has this chapter".into()),
            };
        }
        let info = self.suwa.chapter_info(chapter_id)?;
        self.store().unqueue_downloads(&[chapter_id]);
        self.ask(&info.source, Lane::Fore, || self.suwa.enqueue(&[chapter_id]))
    }

    /// Chapters to download, put in line: handed to Suwayomi as each source's budget allows.
    pub fn queue_downloads(&self, chapters: &[(i64, String)]) {
        // A moved chapter is the copy's to download (nothing when that one is downloaded already,
        // or no copy has it): never the source that sent it blank again.
        let moved = self.moved();
        let chapters: Vec<(i64, String)> = chapters
            .iter()
            .filter_map(|(id, source)| match moved.get(id) {
                Some(to) => self.moved_copy(*id, to).filter(|c| !c.2).map(|(cid, s, _)| (cid, s)),
                None => Some((*id, source.clone())),
            })
            .collect();
        if chapters.is_empty() {
            return;
        }
        self.store().queue_downloads(&chapters, now_ms());
        self.wake();
    }

    /// `POST` / `DELETE /v1/downloads`: many chapters at once (500 at most).
    pub fn download_many(&self, ids: &[i64], on: bool) -> Result<u32, String> {
        let ids = &ids[..ids.len().min(500)];
        if !on {
            self.store().unqueue_downloads(ids);
            self.delete_downloads(ids)?;
            return Ok(ids.len() as u32);
        }
        let mut want = Vec::new();
        for id in ids {
            let info = self.suwa.chapter_info(*id)?;
            if !info.downloaded {
                want.push((*id, info.source));
            }
        }
        self.queue_downloads(&want);
        Ok(want.len() as u32)
    }

    /// `POST /v1/series/{id}/download`: the chapters numbered `from` to `to`, or every unread one,
    /// each from the copy the phone reads it from.
    pub fn download_series(&self, id: i64, r: SeriesDownload) -> Result<u32, String> {
        let d = self.detail(id)?;
        let (from, to) = (r.from.unwrap_or(f64::MIN), r.to.unwrap_or(f64::MAX));
        if !r.unread && r.from.is_none() && r.to.is_none() {
            return Err("which chapters? from and to, or unread".into());
        }
        let want: Vec<(i64, String)> = d
            .chapters
            .iter()
            .filter(|c| !c.downloaded && if r.unread { !c.read } else { c.number >= from && c.number <= to })
            .map(|c| (c.id, c.from.clone().unwrap_or_else(|| d.series.source.clone())))
            .collect();
        self.queue_downloads(&want);
        Ok(want.len() as u32)
    }

    pub(crate) fn wake(&self) {
        let (m, cv) = &self.kick;
        *m.lock().unwrap_or_else(|p| p.into_inner()) = true;
        cv.notify_all();
    }

    /// Waits until something is queued or `most` has passed.
    pub fn wait_for_work(&self, most: Duration) {
        let (m, cv) = &self.kick;
        let guard = m.lock().unwrap_or_else(|p| p.into_inner());
        let (mut woke, _) = cv.wait_timeout_while(guard, most, |k| !*k).unwrap_or_else(|p| p.into_inner());
        *woke = false;
    }

    /// Hands queued downloads to Suwayomi: per source, enough to keep
    /// [`DOWNLOADING_PER_SOURCE`] chapters downloading, each through the source's budget. A
    /// paused source's chapters wait.
    pub fn drain(&self) {
        let queued = self.store().queued_downloads();
        if queued.is_empty() {
            return;
        }
        let (busy, failed) = match self.suwa.download_queue() {
            Ok(q) => q,
            Err(e) => return log(&format!("download queue: {e}")),
        };
        self.downloads_failed(&failed, now_ms());
        let mut by_source: Vec<(String, Vec<i64>)> = Vec::new();
        for (id, source) in queued {
            if busy.iter().any(|(b, _)| *b == id) {
                self.store().unqueue_downloads(&[id]);
                continue;
            }
            match by_source.iter_mut().find(|(s, _)| *s == source) {
                Some((_, v)) => v.push(id),
                None => by_source.push((source, vec![id])),
            }
        }
        for (source, ids) in by_source {
            if self.paused(&source) {
                continue;
            }
            let room = DOWNLOADING_PER_SOURCE.saturating_sub(busy.iter().filter(|(_, s)| *s == source).count());
            for id in ids.into_iter().take(room) {
                match self.ask(&source, Lane::Back, || self.suwa.enqueue(&[id])) {
                    Ok(()) => self.store().unqueue_downloads(&[id]),
                    Err(e) if e.starts_with(PAUSED) => break,
                    Err(e) => {
                        // A chapter gone from Suwayomi would otherwise wait for ever.
                        log(&format!("download {id}: {e}"));
                        self.store().unqueue_downloads(&[id]);
                    }
                }
            }
        }
    }

    /// Chapters Suwayomi's downloader gave up on: each is a refusal the budget never saw (a
    /// chapter's download is counted as one request). They leave the queue, so they don't sit
    /// there for good; a source with [`FAILED_DOWNLOADS_PAUSE`] at once has its background work
    /// paused as a rate limit would, before more is handed to it.
    fn downloads_failed(&self, failed: &[(i64, String)], now: i64) {
        if failed.is_empty() {
            return;
        }
        let ids: Vec<i64> = failed.iter().map(|(id, _)| *id).collect();
        if let Err(e) = self.suwa.dequeue(&ids) {
            log(&format!("download queue: {e}"));
        }
        for source in failed_sources(failed) {
            if let Some(p) = self.budget.pause(&source, "its downloads kept failing", now) {
                log(&format!("{source}: background work paused for {} min: downloads failing", (p.until - p.last_at) / 60_000));
                self.store().set(&format!("pause:{source}"), &p.encode());
            }
        }
    }

    pub fn unfollow(&self, id: i64) -> Result<(), String> {
        let w = self.store().work(id).ok_or("no such series")?;
        let copies: Vec<i64> = std::iter::once(w.manga_id).chain(self.store().links(id)).collect();
        self.suwa.set_in_library(w.manga_id, false)?;
        // Its novel goes with it, text and all.
        self.novel_detach(id);
        self.store().remove_work(id);
        self.lists_without(id);
        // Its chapters' pictures go with it (the copies Suwayomi still lists).
        let chapters: Vec<i64> = copies.iter().filter_map(|m| self.suwa.manga(*m).ok()).flat_map(|m| m.chapters.into_iter().map(|c| c.id)).collect();
        self.forget_thumbs(&chapters);
        Ok(())
    }

    /// Reading progress from the phone. A chapter read to its end marks every copy of its number.
    pub fn progress(&self, chapter_id: i64, page: u32, done: bool) -> Result<(), String> {
        if !done {
            return self.suwa.mark(&[chapter_id], None, Some(page));
        }
        let (manga_id, number) = self.suwa.chapter_place(chapter_id)?;
        let m = self.suwa.manga(manga_id)?;
        let ids: Vec<i64> = m.chapters.iter().filter(|c| c.number == number || c.id == chapter_id).map(|c| c.id).collect();
        self.suwa.mark(&ids, Some(true), Some(page))?;
        // The chapter may be a linked copy's: the work is found either way.
        let work = self.store().work_of_any(manga_id);
        if let Some(w) = work
            && let Ok(own) = self.suwa.manga(w.manga_id)
        {
            self.keep_ahead(&self.detail_now(&w, &own));
        }
        Ok(())
    }

    /// The same chapter number from the work's other copies, preferred sources first: a source
    /// that refuses (rate limits, a Cloudflare check, a site down) doesn't stop the reading.
    /// Not from the sources in `left`.
    pub(crate) fn pages_elsewhere(&self, chapter_id: i64, prefer: Option<&str>, left: &[String]) -> Option<PageList> {
        let (manga_id, number) = self.suwa.chapter_place(chapter_id).ok()?;
        let work = self.store().work_of_any(manga_id)?;
        let mut copies: Vec<Manga> = std::iter::once(work.manga_id).chain(self.store().links(work.id)).filter(|id| *id != manga_id).filter_map(|id| self.suwa.manga(id).ok()).collect();
        // The source the chapter already moved to first: its pages stay one source's.
        let prefs = self.prefs();
        copies.retain(|m| !left.contains(&m.source_name));
        copies.sort_by_key(|m| (prefer != Some(m.source_name.as_str()), rank(&m.source_name, &prefs)));
        for m in copies {
            for c in m.chapters.iter().filter(|c| c.number == number) {
                if let Ok(p) = self.ask_as(&m.source_name, Lane::Fore, Kind::Pages, || self.suwa.pages(c.id))
                    && !p.is_empty()
                {
                    log(&format!("chapter {chapter_id}: read from {} instead", m.source_name));
                    return Some(PageList { urls: p, source: m.source_name.clone(), local: c.downloaded, chapter: c.id });
                }
            }
        }
        None
    }

    /// `POST /v1/chapters/{id}/elsewhere`: a page was broken here (the owner said so on it), so the
    /// chapter is read from another copy of the work, the reader's request (one source asked, in
    /// the phone's lane), from now on. Answers the new page count.
    pub fn read_elsewhere(&self, chapter_id: i64) -> Result<u32, String> {
        let p = self.pages_elsewhere(chapter_id, None, &[]).ok_or("No other source has this chapter")?;
        self.rested(chapter_id);
        self.store().set(&format!("elsewhere:{chapter_id}"), &p.source);
        let n = p.urls.len() as u32;
        self.pages.lock().unwrap_or_else(|p| p.into_inner()).insert(chapter_id, p);
        Ok(n)
    }

    /// `GET /v1/history?since=`: every chapter read since then, one per number per series (its
    /// copies' latest time), for Wrapped. From Suwayomi's own records: no site is asked.
    pub fn history(&self, since: i64) -> Vec<leaf_proto::HistoryRead> {
        let works = self.store().works();
        let mut out = Vec::new();
        for w in &works {
            let Ok(m) = self.suwa.manga(w.manga_id) else { continue };
            let extras = self.extras(w);
            out.extend(history_of(w.id, std::iter::once(&m).chain(extras.iter()), since));
        }
        out
    }

    /// `GET /v1/server`: what Settings shows of the server: its last pass, the download line, the
    /// room chapters take and the backups.
    pub fn server_json(&self) -> Value {
        let get = |k: &str| self.store().get(k).and_then(|v| v.parse::<i64>().ok()).unwrap_or(0);
        let offsite = self.offsite_at();
        let queued = self.store().queued_downloads().len();
        let series = self.store().works().len();
        serde_json::json!({
            "pass_at": get("pass_at"),
            "queued": queued,
            "series": series,
            "room": self.room(),
            "backup_at": get("backup_at"),
            "offsite_at": offsite,
            "alarms": self.alarm_words(),
            "anilist_refused": self.anilist_refused(),
            "offsite_checked": self.offsite_checked(),
        })
    }

    /// When the owner's PC last copied the backup (`tools/pull-backup.sh` touches `offsite_at`).
    pub fn offsite_at(&self) -> i64 {
        std::fs::metadata(self.data.join("offsite_at")).and_then(|m| m.modified()).ok().and_then(|t| t.duration_since(UNIX_EPOCH).ok()).map_or(0, |d| d.as_millis() as i64)
    }

    /// Deletes chapters' downloads in Suwayomi, and forgets their page lists: a list kept as
    /// "downloaded" would otherwise send their pages past the budget, to the site.
    pub fn delete_downloads(&self, chapter_ids: &[i64]) -> Result<(), String> {
        let done = self.suwa.delete_downloads(chapter_ids);
        let mut cache = self.pages.lock().unwrap_or_else(|p| p.into_inner());
        for id in chapter_ids {
            cache.remove(id);
        }
        done
    }

    /// Forgets a chapter's page list, so the next request asks again (and may fall back).
    pub fn forget_pages(&self, chapter_id: i64) {
        self.pages.lock().unwrap_or_else(|p| p.into_inner()).remove(&chapter_id);
    }

    /// The chapter's pages: from Suwayomi's downloads when it has them (no site asked), else from
    /// its source as the reader's request, else from the work's other copies.
    pub fn pages(&self, chapter_id: i64) -> Result<PageList, String> {
        let cached = self.pages.lock().unwrap_or_else(|p| p.into_inner()).get(&chapter_id).cloned();
        if let Some(p) = cached {
            return Ok(p);
        }
        // The phone asks for a chapter's pages three at a time: the list is asked for once.
        let _one = self.listing_of(chapter_id);
        let cached = self.pages.lock().unwrap_or_else(|p| p.into_inner()).get(&chapter_id).cloned();
        if let Some(p) = cached {
            return Ok(p);
        }
        let info = self.suwa.chapter_info(chapter_id)?;
        if !info.downloaded
            && let Some(why) = self.resting(chapter_id, now_ms())
        {
            return Err(why);
        }
        // A chapter you said was broken here reads from another copy first: the one it moved to.
        let moved = self.store().get(&format!("elsewhere:{chapter_id}"));
        if let Some(to) = moved
            && let Some(p) = self.pages_elsewhere(chapter_id, Some(&to), &[])
        {
            self.pages.lock().unwrap_or_else(|p| p.into_inner()).insert(chapter_id, p.clone());
            return Ok(p);
        }
        let asked = if info.downloaded { self.suwa.pages(chapter_id) } else { self.ask_as(&info.source, Lane::Fore, Kind::Pages, || self.suwa.pages(chapter_id)) };
        // A source that lists no pages has not got the chapter: its other copies are tried too.
        let p = match asked.and_then(|urls| if urls.is_empty() { Err("no pages".to_string()) } else { Ok(urls) }) {
            Ok(urls) => PageList { urls, source: info.source, local: info.downloaded, chapter: chapter_id },
            Err(e) => {
                log(&format!("chapter {chapter_id}: {e}; trying its other sources"));
                match self.pages_elsewhere(chapter_id, None, &[]) {
                    Some(p) => p,
                    None => {
                        self.rest(chapter_id, &e, now_ms());
                        return Err(e);
                    }
                }
            }
        };
        let mut cache = self.pages.lock().unwrap_or_else(|p| p.into_inner());
        if cache.len() > 512 {
            cache.clear();
        }
        cache.insert(chapter_id, p.clone());
        Ok(p)
    }

    /// A title's cover, kept in `covers/` once fetched. Suwayomi may fetch a cover from the site
    /// (a search result not in its library), so the first time goes through the source's budget
    /// as a picture the phone waits on.
    pub fn cover(&self, manga_id: i64) -> Result<(Vec<u8>, String), String> {
        let dir = self.data.join("covers");
        let path = dir.join(format!("{manga_id}.img"));
        if let Ok(b) = std::fs::read(&path)
            && let Some(kind) = picture_kind(&b)
        {
            return Ok((b, kind.to_string()));
        }
        let source = self.suwa.source_of(manga_id)?;
        let (b, kind) = self.ask_as(&source, Lane::Fore, Kind::Images, || self.suwa.bytes(&format!("/api/v1/manga/{manga_id}/thumbnail")))?;
        if picture_kind(&b).is_some() {
            // Under a name of its own, then renamed: two requests for one cover never mix.
            let tmp = dir.join(format!(".{manga_id}.{:?}.part", std::thread::current().id()).replace(['(', ')'], ""));
            if std::fs::create_dir_all(&dir).and_then(|_| std::fs::write(&tmp, &b)).and_then(|_| std::fs::rename(&tmp, &path)).is_err() {
                let _ = std::fs::remove_file(&tmp);
            }
        }
        Ok((b, kind))
    }

    /// One page's picture; counted against its source unless served from the downloads.
    pub fn page(&self, chapter_id: i64, n: usize) -> Result<(Vec<u8>, String), String> {
        let list = self.pages(chapter_id)?;
        let url = list.urls.get(n).ok_or(NO_SUCH_PAGE)?;
        if list.local { self.suwa.bytes(url) } else { self.ask_as(&list.source, Lane::Fore, Kind::Images, || self.suwa.bytes(url)) }
    }

    /// The chapter after the last one you read (`ahead` of them, 1 by default), downloaded before
    /// you get there. Nothing for a series you have not started: downloads are otherwise yours to
    /// ask for.
    fn keep_ahead(&self, d: &SeriesDetail) {
        let Some(upto) = reading_place(&d.chapters) else { return };
        let want: Vec<(i64, String)> = d
            .chapters
            .iter()
            .filter(|c| c.number > upto && !c.read)
            .take(self.ahead)
            .filter(|c| !c.downloaded)
            .map(|c| (c.id, c.from.clone().unwrap_or_else(|| d.series.source.clone())))
            .collect();
        self.queue_downloads(&want);
    }

    /// Removes downloads of chapters `KEEP_BEHIND` or more behind the last one read, on the
    /// series' own source and its linked copies.
    fn trim_behind(&self, w: &Work, m: &Manga, d: &SeriesDetail) {
        let Some(upto) = reading_place(&d.chapters) else { return };
        let extras = self.extras(w);
        let old: Vec<i64> = m
            .chapters
            .iter()
            .chain(extras.iter().flat_map(|e| e.chapters.iter()))
            .filter(|c| c.downloaded && c.number >= 0.0 && c.number <= upto - KEEP_BEHIND)
            .map(|c| c.id)
            .collect();
        if old.is_empty() {
            return;
        }
        match self.delete_downloads(&old) {
            Ok(()) => log(&format!("{}: removed {} chapters read long ago", w.title, old.len())),
            Err(e) => log(&format!("{}: removing old chapters: {e}", w.title)),
        }
    }

    /// A source answered (`err` None) or failed: kept for the health list.
    fn note_source(&self, name: &str, err: Option<&String>) {
        let now = now_ms();
        match err {
            None => self.store().source_ok(name, now),
            Some(e) => self.store().source_err(name, e, now),
        }
    }

    /// `GET /v1/health`: each source's last answer, and a pause in words while it lasts (the
    /// phone shows `last_error`), with `paused_until` and today's `requests_today` beside it.
    pub fn health(&self) -> Vec<Value> {
        let names: Vec<String> = self.suwa.sources(&self.lang).map(|v| v.into_iter().map(|s| s.name).collect()).unwrap_or_default();
        let rows = self.store().health();
        let now = now_ms();
        names
            .into_iter()
            .map(|name| {
                let (ok_at, err_at, err) = rows.iter().find(|r| r.0 == name).map(|r| (r.1, r.2, r.3.clone())).unwrap_or((0, 0, None));
                let failing = err_at > ok_at;
                let pause = self.budget.paused(&name, now);
                let last_error = match &pause {
                    Some(p) => Some(format!("Asked for fewer requests: background work paused for {} min ({})", ((p.until - now) / 60_000).max(1), p.why)),
                    None if failing => err.clone(),
                    None => None,
                };
                let h = leaf_proto::SourceHealth {
                    blocked: failing && err.as_deref().is_some_and(|e| e.to_lowercase().contains("cloudflare")),
                    ok: !failing && pause.is_none(),
                    last_ok_at: ok_at,
                    last_error,
                    name: name.clone(),
                };
                let mut v = serde_json::to_value(&h).unwrap_or(Value::Null);
                let c = self.budget.today(&name, now);
                v["paused_until"] = Value::from(pause.map_or(0, |p| p.until));
                v["requests_today"] = serde_json::json!({ "fore": c.fore, "back": c.back });
                v
            })
            .collect()
    }

    /// Chapters that arrived in the last `days` for series in your space, newest first.
    pub fn updates(&self, days: i64) -> Vec<leaf_proto::Update> {
        let since = now_ms() - days.clamp(1, 60) * 86_400_000;
        let arrivals = self.store().arrivals_since(since);
        let mut by_work: HashMap<i64, Vec<(f64, i64)>> = HashMap::new();
        for (w, n, at) in arrivals {
            by_work.entry(w).or_default().push((n, at));
        }
        let mut out = Vec::new();
        for (wid, list) in by_work {
            let work = self.store().work(wid);
            let Some(w) = work else { continue };
            let Ok(m) = self.suwa.manga(w.manga_id) else { continue };
            let d = self.detail_now(&w, &m);
            for (n, at) in list {
                if let Some(c) = d.chapters.iter().find(|c| c.number == n) {
                    out.push(leaf_proto::Update { series: w.id, title: w.title.clone(), chapter: c.id, number: n, name: c.name.clone(), at, read: c.read, bell: w.bell });
                }
            }
        }
        out.sort_by(|a, b| b.at.cmp(&a.at).then(b.number.total_cmp(&a.number)).then(a.series.cmp(&b.series)));
        out
    }

    /// A chapter marked read or unread by hand: every copy of its number, on every source.
    pub fn mark_chapter(&self, chapter_id: i64, read: bool) -> Result<(), String> {
        let (manga_id, number) = self.suwa.chapter_place(chapter_id)?;
        let work = self.store().work_of_any(manga_id);
        let mangas: Vec<Manga> = match &work {
            Some(w) => std::iter::once(w.manga_id).chain(self.store().links(w.id)).filter_map(|id| self.suwa.manga(id).ok()).collect(),
            None => self.suwa.manga(manga_id).into_iter().collect(),
        };
        let ids: Vec<i64> = mangas.iter().flat_map(|m| m.chapters.iter()).filter(|c| c.number == number || c.id == chapter_id).map(|c| c.id).collect();
        self.suwa.mark(&ids, Some(read), if read { None } else { Some(0) })
    }

    pub fn set_shelf(&self, id: i64, shelf: Option<&str>) -> Result<(), String> {
        const SHELVES: [&str; 5] = ["reading", "plan", "hold", "dropped", "done"];
        if let Some(s) = shelf
            && !SHELVES.contains(&s)
        {
            return Err(format!("no shelf called {s}"));
        }
        self.store().work(id).ok_or("no such series")?;
        self.store().set_shelf(id, shelf);
        Ok(())
    }

    /// Other entries for the work across sources, for "Wrong series?": its titles searched on
    /// every source, each hit read for its chapters (slow: sources are asked).
    pub fn alternatives(&self, id: i64) -> Result<Vec<leaf_proto::Alternative>, String> {
        let w = self.store().work(id).ok_or("no such series")?;
        let names = self.names(&w, now_ms(), Lane::Fore);
        let names = &names;
        let sources = self.suwa.sources(&self.lang)?;
        let mut found: Vec<Manga> = std::thread::scope(|s| {
            let hs: Vec<_> = sources
                .iter()
                .map(|src| {
                    s.spawn(move || {
                        let mut hits: Vec<Manga> = Vec::new();
                        for query in names.iter().take(2) {
                            let Ok(list) = self.ask(&src.name, Lane::Fore, || self.suwa.search(&src.id, query)) else { continue };
                            for f in list.into_iter().filter(|f| names.iter().any(|n| same_work(&f.title, n))).take(3) {
                                if !hits.iter().any(|h| h.id == f.id)
                                    && let Ok(m) = self.refresh(f.id, Some(&src.name), Lane::Fore)
                                {
                                    hits.push(m);
                                }
                            }
                        }
                        hits
                    })
                })
                .collect();
            hs.into_iter().filter_map(|h| h.join().ok()).flatten().collect()
        });
        if !found.iter().any(|m| m.id == w.manga_id)
            && let Ok(m) = self.suwa.manga(w.manga_id)
        {
            found.insert(0, m);
        }
        let mut out: Vec<leaf_proto::Alternative> = found
            .iter()
            .map(|m| {
                let numbers: Vec<f64> = m.chapters.iter().map(|c| c.number).filter(|n| *n >= 0.0).collect();
                let mut whole: Vec<i64> = numbers.iter().map(|n| n.floor() as i64).collect();
                whole.sort_unstable();
                whole.dedup();
                leaf_proto::Alternative {
                    manga_id: m.id,
                    title: m.title.clone(),
                    source: m.source_name.clone(),
                    chapters: whole.len() as u32,
                    latest: plausible_latest(&numbers),
                    current: m.id == w.manga_id,
                }
            })
            .collect();
        out.sort_by(|a, b| b.current.cmp(&a.current).then(b.chapters.cmp(&a.chapters)));
        Ok(out)
    }

    /// Reads the series from another entry, chosen by hand; your place comes across.
    pub fn repin(&self, id: i64, manga_id: i64) -> Result<leaf_proto::Series, String> {
        let w = self.store().work(id).ok_or("no such series")?;
        if w.manga_id == manga_id {
            return self.detail(id).map(|d| d.series);
        }
        let m = self.manga_of(&w)?;
        let mut d = self.detail_now(&w, &m);
        // One a rebuild didn't find again carries what its backup said was read.
        if w.manga_id < 0 {
            let read = |n| Chapter { id: 0, number: n, name: String::new(), group: None, pages: 0, read: true, last_page: 0, downloaded: false, uploaded_at: 0, from: None };
            d.chapters = self.parked_read(w.id).into_iter().map(read).collect();
        }
        let new = self.refresh(manga_id, None, Lane::Fore)?;
        let now = now_ms();
        self.switch(&w, &d, &new, now)?;
        self.store().event(now, Some(w.id), "switched", &format!("Moved {} to {} by hand", w.title, new.source_name));
        self.detail(id).map(|d| d.series)
    }

    /// Everything needed to rebuild your library: each series, where it is read from, what is
    /// read, its bell and shelf, its other titles and copies, and what else you made (lists,
    /// stars, hidden picks and pages: `Store::owned_rows`). No backup while Suwayomi doesn't
    /// answer: one would say nothing was read.
    pub(crate) fn backup_json(&self) -> Result<serde_json::Value, String> {
        let works = self.store().works();
        let mut list = Vec::new();
        for w in &works {
            // One a rebuild didn't find again: what its backup said, kept for the next.
            let read: Vec<f64> = if w.manga_id < 0 {
                self.parked_read(w.id)
            } else {
                match self.suwa.manga(w.manga_id) {
                    Ok(m) => self.detail_now(w, &m).chapters.iter().filter(|c| c.read).map(|c| c.number).collect(),
                    Err(e) if self.suwa.version().is_err() => return Err(format!("Suwayomi isn't answering: {e}")),
                    // A manga gone from Suwayomi: the series is still kept, with nothing to say read.
                    Err(_) => Vec::new(),
                }
            };
            let aliases = self.store().aliases(w.id);
            let links = self.store().links(w.id);
            list.push(serde_json::json!({
                "title": w.title, "source": w.source, "manga_id": w.manga_id, "url": self.suwa.manga_url(w.manga_id).ok(), "bell": w.bell, "shelf": w.shelf,
                "added_at": w.followed_at, "read": read, "aliases": aliases, "links": links,
            }));
        }
        Ok(serde_json::json!({ "leaf_backup": 2, "made_at": now_ms(), "series": list, "owned": self.store().owned_rows() }))
    }

    /// Writes a backup now into `backups/` (14 kept) and answers its path: the JSON (what the
    /// phone shares), and beside it the whole store as one SQLite file to restore from
    /// (`leaf-store-<s>.db`, `leaf-server restore <file>`).
    pub fn backup_now(&self) -> Result<std::path::PathBuf, String> {
        let dir = self.data.join("backups");
        std::fs::create_dir_all(&dir).map_err(|e| e.to_string())?;
        let stamp = now_ms() / 1000;
        let path = dir.join(format!("leaf-backup-{stamp}.json"));
        let body = serde_json::to_vec_pretty(&self.backup_json()?).map_err(|e| e.to_string())?;
        let tmp = path.with_extension("tmp");
        std::fs::write(&tmp, body).and_then(|_| std::fs::rename(&tmp, &path)).map_err(|e| e.to_string())?;
        let store_tmp = dir.join(format!("leaf-store-{stamp}.part"));
        self.store().snapshot(&store_tmp)?;
        std::fs::rename(&store_tmp, dir.join(format!("leaf-store-{stamp}.db"))).map_err(|e| e.to_string())?;
        for ext in ["json", "db"] {
            let mut all: Vec<_> = std::fs::read_dir(&dir).map_err(|e| e.to_string())?.flatten().map(|e| e.path()).filter(|p| p.extension().is_some_and(|x| x == ext)).collect();
            all.sort();
            while all.len() > BACKUPS_KEPT {
                let _ = std::fs::remove_file(all.remove(0));
            }
        }
        Ok(path)
    }

    pub fn latest_backup(&self) -> Option<std::path::PathBuf> {
        let mut all: Vec<_> = std::fs::read_dir(self.data.join("backups")).ok()?.flatten().map(|e| e.path()).filter(|p| p.extension().is_some_and(|x| x == "json")).collect();
        all.sort();
        all.pop()
    }

    pub fn set_anilist(&self, token: Option<&str>) {
        match token.map(str::trim).filter(|t| !t.is_empty()) {
            Some(t) => self.store().set("anilist_token", t),
            None => self.store().set("anilist_token", ""),
        }
        // A new token (or none) is not the one AniList refused.
        self.note_anilist(false);
    }

    pub fn anilist_on(&self) -> bool {
        self.store().get("anilist_token").is_some_and(|t| !t.is_empty())
    }

    /// Sends what changed to AniList: each series' last chapter read, Completed when a finished
    /// series is read to its end. Paced to stay well under AniList's limit.
    fn sync_anilist(&self) {
        let token = self.store().get("anilist_token").filter(|t| !t.is_empty());
        let Some(token) = token else { return };
        let works = self.store().works();
        for w in works {
            let Ok(m) = self.suwa.manga(w.manga_id) else { continue };
            let d = self.detail_now(&w, &m);
            let Some(upto) = d.series.read_upto else { continue };
            let progress = upto.floor().max(0.0) as u32;
            let done = d.series.status == "completed" && d.series.unread == 0;
            let sent_key = format!("al_sent:{}", w.id);
            let want = format!("{progress}:{done}");
            let sent = self.store().get(&sent_key);
            if sent.as_deref() == Some(want.as_str()) {
                continue;
            }
            let Some(media) = self.anilist_id(w.id, &w.title, Lane::Back) else { continue };
            match self.ask("AniList", Lane::Back, || crate::anilist::save_progress(&token, media, progress, done)) {
                Ok(()) => {
                    self.store().set(&sent_key, &want);
                    self.note_anilist(false);
                }
                Err(e) => {
                    log(&format!("anilist {}: {e}", w.title));
                    let refused = e.contains("Invalid token") || e.contains("Unauthorized");
                    if refused {
                        self.note_anilist(true);
                    }
                    if refused || e.starts_with(PAUSED) {
                        return;
                    }
                }
            }
        }
    }

    /// One pass over everything due. Slow (sources are asked); runs on its own thread.
    pub fn tick(&self) {
        let now = now_ms();
        let due_ext = self.store().get("extensions_at").and_then(|v| v.parse::<i64>().ok()).is_none_or(|at| now - at >= EXTENSIONS_EVERY);
        if due_ext {
            match self.suwa.update_extensions() {
                Ok(names) if !names.is_empty() => self.store().event(now, None, "info", &format!("Updated {}", names.join(", "))),
                Ok(_) => {}
                Err(e) => log(&format!("extensions: {e}")),
            }
            self.store().set("extensions_at", &now.to_string());
        }
        // A series a rebuild didn't find again waits for the owner's "Wrong series?": it has no
        // manga to check, and its failures would mean nothing.
        let works: Vec<Work> = self.store().works().into_iter().filter(|w| w.manga_id >= 0).collect();
        let due: Vec<Due> = works.iter().map(|w| Due { id: w.id, checked_at: w.checked_at, compared_at: w.compared_at, fails: w.fails, paused: self.paused(&w.source), again: self.look_again(w.id) }).collect();
        let p = plan(&due, now);
        // Series in a row whose source didn't answer, by source: past a few, it is down, and the
        // rest of its series are counted as failed without asking it for each.
        let mut down: HashMap<String, u32> = HashMap::new();
        for w in works.iter().filter(|w| p.check.contains(&w.id)) {
            self.beat();
            // One series that panics is told, and the others are still checked.
            crate::watch::guard(self, &format!("checking {}", w.title), || {
                let ask = down.get(&w.source).is_none_or(|n| *n < DOWN_AFTER);
                match self.check(w, now_ms(), p.compare.contains(&w.id), ask) {
                    Some(true) => {
                        down.remove(&w.source);
                    }
                    Some(false) => *down.entry(w.source.clone()).or_default() += 1,
                    None => {}
                }
            });
            // Suwayomi itself stopped answering: every series would fail the same way, and none
            // of it is its source's fault. The rest wait for the next pass.
            if self.suwa_down() {
                log("Suwayomi stopped answering: the pass stops here");
                return;
            }
        }
        // The comparisons due for series not checked this pass, from what Suwayomi last stored.
        for id in p.compare.iter().filter(|id| !p.check.contains(id)) {
            let work = self.store().work(*id);
            let Some(w) = work else { continue };
            let since = if w.fails > 0 { self.store().get(&format!("fail_since:{}", w.id)).and_then(|v| v.parse().ok()) } else { None };
            let fails = counted_fails(w.fails, since, now);
            if now - w.compared_at < compare_every(w.fails, self.look_again(w.id)) {
                continue;
            }
            self.beat();
            crate::watch::guard(self, &format!("comparing {}", w.title), || {
                let Ok(m) = self.suwa.manga(w.manga_id) else { return };
                let d = self.detail_now(&w, &m);
                self.compare(&w, &m, &d, fails, now_ms());
            });
        }
        let backed = self.store().get("backup_at").and_then(|v| v.parse::<i64>().ok()).unwrap_or(0);
        if now - backed >= 86_400_000 {
            // Only a backup made counts: one that failed is tried again next pass, and the watch
            // says so after two days without one.
            match self.backup_now() {
                Ok(p) => {
                    log(&format!("backup: {}", p.display()));
                    self.store().set("backup_at", &now.to_string());
                }
                Err(e) => log(&format!("backup: {e}")),
            }
        }
        crate::watch::guard(self, "AniList progress", || self.sync_anilist());
        crate::watch::guard(self, "the disk's room", || self.disk_pass());
        let trimmed = self.store().trim_page_hashes();
        if trimmed > 0 {
            log(&format!("page hashes: the oldest {trimmed} let go of"));
        }
        self.store().set("pass_at", &now_ms().to_string());
        crate::watch::guard(self, "paid episodes", || self.paid_pass(now_ms()));
        crate::watch::guard(self, "chapter pictures", || {
            let made = self.thumbs_pass(THUMBS_PER_PASS);
            if made > 0 {
                log(&format!("chapter pictures made: {made}"));
            }
        });
        let recs_at = self.store().get("recs_at").and_then(|v| v.parse::<i64>().ok()).unwrap_or(0);
        if now - recs_at >= COMPARE_EVERY {
            crate::watch::guard(self, "recommendations", || match self.make_recs() {
                Ok(r) => log(&format!("recommendations: {} top, {} because, {} collections", r.top.len(), r.because.len(), r.collections.len())),
                Err(e) => log(&format!("recommendations: {e}")),
            });
            self.store().set("recs_at", &now.to_string());
        }
    }

    /// Whether its source answered; `None` when that says nothing of it. Without `ask` it is taken
    /// as not answering: it just didn't for several others.
    fn check(&self, w: &Work, now: i64, may_compare: bool, ask: bool) -> Option<bool> {
        let fresh = if ask { self.refresh(w.manga_id, Some(&w.source), Lane::Back) } else { Err("its source is down".to_string()) };
        let (ok, m) = match fresh {
            Ok(m) => (true, m),
            // Paused for asking too much: not the source's failure, nothing counted.
            Err(e) if e.starts_with(PAUSED) => return None,
            Err(e) => {
                log(&format!("refresh {}: {e}", w.title));
                match self.suwa.manga(w.manga_id) {
                    Ok(m) => (false, m),
                    // Suwayomi itself down (a restart, an upgrade): not the source's failure.
                    Err(_) if self.suwa.version().is_err() => {
                        self.suwa_answered(false);
                        return None;
                    }
                    Err(_) => {
                        self.store().checked(w.id, false, None, now);
                        self.failing_since(w.id, false, now);
                        return Some(false);
                    }
                }
            }
        };
        let since = self.failing_since(w.id, ok, now);
        let failed = "no answer".to_string();
        self.note_source(&w.source, if ok { None } else { Some(&failed) });
        let d = self.detail_now(w, &m);
        let numbers: Vec<f64> = d.chapters.iter().map(|c| c.number).collect();
        let latest = plausible_latest(&numbers);
        if ok && let Some(l) = latest.filter(|l| *l > w.latest && w.latest >= 0.0) {
            let arrived: Vec<f64> = numbers.iter().copied().filter(|n| *n > w.latest && *n <= l).collect();
            self.store().add_arrivals(w.id, &arrived, now);
        }
        // Read on Webtoon (bought there, `wt_read:{id}`): those that came are read here too, and
        // no news.
        let wt = self.webtoon_read(w.id).filter(|u| *u > w.latest);
        if ok
            && let Some(upto) = wt
            && d.chapters.iter().any(|c| c.number > w.latest && c.number <= upto && !c.read)
            && let Err(e) = self.read_before(w.id, upto + 0.5, false)
        {
            log(&format!("{}: marking what was read on Webtoon: {e}", w.title));
        }
        let floor = news_floor(w.latest, wt);
        // Announced only for a series with its bell on; after a break, saying so.
        if ok && w.bell && let Some(l) = latest.filter(|l| *l > floor && w.latest >= 0.0) {
            let n = d.chapters.iter().filter(|c| c.number > floor && c.number <= l).count();
            let prev = d.chapters.iter().filter(|c| c.number <= w.latest).map(|c| c.uploaded_at).max().unwrap_or(0);
            let new = d.chapters.iter().filter(|c| c.number > w.latest).map(|c| c.uploaded_at).max().unwrap_or(0);
            let back = leaf_proto::back_after(prev, new).map(|wk| format!(" · back after {wk} weeks")).unwrap_or_default();
            self.store().event(now, Some(w.id), "new", &format!("{n} new chapter{} of {}, up to {}{back}", if n == 1 { "" } else { "s" }, w.title, fmt_num(l)));
        }
        // Finished: said once, when the source first calls it completed (bell on).
        if ok {
            let key = format!("status:{}", w.id);
            let before = self.store().get(&key);
            if before.as_deref() != Some(m.status.as_str()) {
                if w.bell && m.status == "completed" && before.is_some() {
                    let text = finished_words(&w.title, d.chapters.len(), d.series.unread);
                    self.store().event(now, Some(w.id), "finished", &text);
                }
                self.store().set(&key, &m.status);
            }
        }
        self.store().checked(w.id, ok, latest, now);
        // Failures count toward moving or "blocked" only once they have lasted a while: a site
        // down for an afternoon keeps the translation being read (`counted_fails`).
        let fails = counted_fails(if ok { 0 } else { w.fails + 1 }, since, now);
        if may_compare && now - w.compared_at >= compare_every(if ok { 0 } else { w.fails + 1 }, self.look_again(w.id)) && self.compare(w, &m, &d, fails, now) {
            return Some(ok);
        }
        if fails >= FAILS_BEFORE_MOVING && w.note.is_none() {
            // No source's name: the page and the notice show these words.
            let note = format!("Its source hasn't answered the last {fails} checks, and no other has it yet");
            self.store().set_note(w.id, Some(&note));
            // A source down for all its series is one notice (`watch.rs`), not one per series.
            if !self.source_down_now(&w.source, now) {
                self.store().event(now, Some(w.id), "blocked", &format!("{} isn't updating: its source stopped answering", w.title));
            }
        } else if ok && w.note.is_some() {
            self.store().set_note(w.id, None);
        }
        if ok {
            self.keep_ahead(&d);
        }
        self.trim_behind(w, &m, &d);
        Some(ok)
    }

    /// Whether one of `copies` could take over from `m` where you are: a source going down should
    /// cost no series its next chapter, so each is wanted on two at least (the owner, 2026-12-31).
    fn thin(m: &Manga, copies: &[Manga], upto: Option<f64>) -> bool {
        let own: Vec<f64> = m.chapters.iter().map(|c| c.number).collect();
        !copies.iter().filter(|c| c.source_id != m.source_id).any(|c| backs_up(&own, &c.chapters.iter().map(|c| c.number).collect::<Vec<_>>(), upto))
    }

    /// A series on one source alone, some of the others not having answered when it was looked for:
    /// how long after that it is looked for again (`thin:{id}`, the tries so far), a few times.
    fn look_again(&self, id: i64) -> Option<i64> {
        let tries = self.store().get(&format!("thin:{id}")).and_then(|v| v.parse::<u32>().ok())?;
        (1..=THIN_TRIES).contains(&tries).then(|| THIN_FIRST << (tries - 1))
    }

    /// Since when the series' source has failed without a success between (`fail_since:{id}`,
    /// set by the first failure, gone with the next success); `None` while it answers.
    fn failing_since(&self, id: i64, ok: bool, now: i64) -> Option<i64> {
        let key = format!("fail_since:{id}");
        if ok {
            self.store().del(&key);
            return None;
        }
        let since = self.store().get(&key).and_then(|v| v.parse().ok());
        if since.is_none() {
            self.store().set(&key, &now.to_string());
        }
        Some(since.unwrap_or(now))
    }

    /// Looks at the other sources; moves the series when one is clearly better. True if moved.
    fn compare(&self, w: &Work, m: &Manga, d: &SeriesDetail, fails: u32, now: i64) -> bool {
        self.store().compared(w.id, now);
        // Sources turned off are not compared (`sources.rs`).
        let Ok(sources) = self.active_sources() else { return false };
        let names = self.names(w, now, Lane::Back);
        let names = &names;
        let before = self.extras(w);
        let upto = reading_place(&d.chapters);
        let was_thin = Self::thin(m, &before, upto);
        // On one source alone, more of its names are tried (sites name one work in many ways).
        let queries = &queries_of(names, was_thin);
        // A source that didn't answer may well have it.
        let unheard = std::sync::atomic::AtomicBool::new(sources.iter().any(|s| s.id != m.source_id && self.paused(&s.name)));
        let unheard = &unheard;
        let alts: Vec<Manga> = std::thread::scope(|s| {
            let hs: Vec<_> = sources
                .iter()
                .filter(|src| src.id != m.source_id && !self.paused(&src.name))
                .map(|src| {
                    s.spawn(move || {
                        // Each title in turn, until one finds the work.
                        for query in queries {
                            let found = match self.ask(&src.name, Lane::Back, || self.suwa.search(&src.id, query)) {
                                Ok(f) => f,
                                // Down: it is not asked for the other names too.
                                Err(_) => {
                                    unheard.store(true, std::sync::atomic::Ordering::Relaxed);
                                    return None;
                                }
                            };
                            if let Some(hit) = found.into_iter().find(|f| names.iter().any(|n| same_work(&f.title, n))) {
                                let got = self.refresh(hit.id, Some(&src.name), Lane::Back);
                                if got.is_err() {
                                    unheard.store(true, std::sync::atomic::Ordering::Relaxed);
                                }
                                // An entry with no chapters backs up nothing.
                                return got.ok().filter(|m| !m.chapters.is_empty());
                            }
                        }
                        None
                    })
                })
                .collect();
            hs.into_iter().filter_map(|h| h.join().ok().flatten()).collect()
        });
        let alts = self.free_copies(w.id, alts);
        let linked = self.store().links(w.id);
        for a in &alts {
            self.store().add_link(w.id, a.id, &a.source_name);
        }
        self.found_elsewhere(w, &alts, now);
        let key = format!("thin:{}", w.id);
        let still = was_thin && Self::thin(m, &alts, upto);
        if still && unheard.load(std::sync::atomic::Ordering::Relaxed) {
            let tries = self.store().get(&key).and_then(|v| v.parse::<u32>().ok()).unwrap_or(0) + 1;
            self.store().set(&key, &tries.to_string());
        } else {
            self.store().del(&key);
        }
        if still {
            log(&format!("{}: on {} alone", w.title, w.source));
        } else if was_thin {
            log(&format!("{}: another source has it now", w.title));
        }
        // Chapters a newly linked copy fills in were there all along: not news for the bell.
        if alts.iter().any(|a| !linked.contains(&a.id)) {
            // And a chapter left alone for want of a source has one to try now.
            for c in &m.chapters {
                self.rested(c.id);
            }
            let filled = self.detail_now(w, m);
            let numbers: Vec<f64> = filled.chapters.iter().map(|c| c.number).collect();
            if let Some(l) = plausible_latest(&numbers) {
                self.store().raise_latest(w.id, l);
            }
        }
        let offers: Vec<Offer> = alts.iter().map(Offer::of).collect();
        let Move::Switch { to, why } = decide(&Offer::of(m), fails, &offers, reading_place(&d.chapters), &self.prefs(), NEED_LEFT) else { return false };
        let Some(new) = alts.iter().find(|a| a.id == to.manga_id) else { return false };
        if let Err(e) = self.switch(w, d, new, now) {
            log(&format!("move {} to {}: {e}", w.title, new.source_name));
            return false;
        }
        self.store().event(now, Some(w.id), "switched", &format!("Moved {} to {}: {why}", w.title, new.source_name));
        true
    }

    /// A watched series (only on Webtoon until now) that another source has: said once, as an
    /// "elsewhere" event the phone posts as a notice, and the watch ends.
    fn found_elsewhere(&self, w: &Work, alts: &[Manga], now: i64) {
        let key = format!("watch:{}", w.id);
        if self.store().get(&key).is_none() {
            return;
        }
        let found: Vec<(&str, Vec<f64>)> = alts.iter().map(|a| (a.source_name.as_str(), a.chapters.iter().map(|c| c.number).collect())).collect();
        if let Some(text) = elsewhere_words(&w.title, &found) {
            self.store().event(now, Some(w.id), "elsewhere", &text);
            self.store().del(&key);
        }
    }

    /// The series other than `work_id` that holds `manga_id`, as its own copy or a linked one.
    fn held_by_other(&self, work_id: i64, manga_id: i64) -> Option<Work> {
        self.store().work_of_any(manga_id).filter(|o| o.id != work_id)
    }

    /// The copies found that no other series holds: a series followed twice under two names would
    /// otherwise find the other's copies and move onto them.
    fn free_copies(&self, work_id: i64, found: Vec<Manga>) -> Vec<Manga> {
        found.into_iter().filter(|m| self.held_by_other(work_id, m.id).is_none()).collect()
    }

    fn switch(&self, w: &Work, d: &SeriesDetail, new: &Manga, now: i64) -> Result<(), String> {
        // Never onto another series' copy: its chapters would be marked read with this one's
        // place. The owner can merge the two (`merge`).
        if let Some(other) = self.held_by_other(w.id, new.id) {
            return Err(format!("That copy is {} in your library: merge the two instead", other.title));
        }
        self.suwa.set_in_library(new.id, true)?;
        let (read, part) = carried(d, new);
        self.suwa.mark(&read, Some(true), None)?;
        for (id, page) in part {
            self.suwa.mark(&[id], None, Some(page))?;
        }
        // Unfollowed meanwhile: the new copy goes back out of the library (and for nothing else).
        if let Err(e) = self.store().move_work(w.id, new.id, &new.source_name, now) {
            if e == crate::store::NOT_FOLLOWED {
                let _ = self.suwa.set_in_library(new.id, false);
            }
            return Err(e);
        }
        self.store().remove_link(new.id);
        if w.manga_id >= 0 {
            let _ = self.suwa.set_in_library(w.manga_id, false);
            // The old source stays linked: it may still fill a chapter the new one lacks.
            self.store().add_link(w.id, w.manga_id, &w.source);
        } else {
            self.store().del(&format!("parked:{}", w.id));
        }
        let moved = self.store().work(w.id);
        if let Some(w2) = moved
            && let Ok(m) = self.suwa.manga(new.id)
        {
            self.keep_ahead(&self.detail_now(&w2, &m));
        }
        Ok(())
    }
}

/// A series as the hourly pass weighs when to look at it.
#[derive(Clone, Copy, Debug)]
pub struct Due {
    pub id: i64,
    pub checked_at: i64,
    pub compared_at: i64,
    pub fails: u32,
    /// Its source asked for fewer requests: left alone until the pause is over.
    pub paused: bool,
    /// On one source alone, and worth looking for elsewhere this long after the last time.
    pub again: Option<i64>,
}

/// What one hourly pass does.
#[derive(Debug, Default, PartialEq)]
pub struct Plan {
    /// Refreshed, oldest checked first.
    pub check: Vec<i64>,
    /// Compared with the other sources, oldest compared first.
    pub compare: Vec<i64>,
}

/// A failing series is tried again after this long (the next pass), not every few minutes.
const RETRY_AFTER: i64 = 50 * 60_000;

/// A source that failed this many series in a row in one pass is down: not asked for the rest.
const DOWN_AFTER: u32 = 3;
/// A failing series is compared again after this long: each time asks every other source.
const FAILING_COMPARE_EVERY: i64 = 6 * HOUR;
/// A series on one source alone is looked for again this long after a source that might have it
/// didn't answer, then twice that, this many times; then once a day as any.
const THIN_FIRST: i64 = 3 * HOUR;
const THIN_TRIES: u32 = 3;

/// The words a comparison searches: the work's names, three at most; for one on a single source,
/// six, and its title without the subtitle.
pub fn queries_of(names: &[String], thin: bool) -> Vec<String> {
    let mut out: Vec<String> = names.iter().take(if thin { 6 } else { 3 }).cloned().collect();
    if thin && let Some(short) = names.first().and_then(|t| t.split_once(':')).map(|(t, _)| t.trim()).filter(|t| t.split(' ').count() >= 2) {
        out.push(short.to_string());
    }
    let mut seen = HashSet::new();
    out.retain(|q| seen.insert(leaf_proto::norm_title(q)));
    out
}

/// Whether a copy with `other`'s chapters could take over from one with `own`'s at `upto`: it has
/// the next chapter, or, caught up, keeps pace.
pub fn backs_up(own: &[f64], other: &[f64], upto: Option<f64>) -> bool {
    if run_after(own, upto) > 0 {
        return run_after(other, upto) > 0;
    }
    match (plausible_latest(own), plausible_latest(other)) {
        (Some(a), Some(b)) => b + CLEAR_GAIN as f64 >= a,
        (None, b) => b.is_some(),
        _ => false,
    }
}

/// How long a source must keep failing before its failures move a series or call it blocked.
pub const FAILING_FOR: i64 = 24 * 3_600_000;

/// The failures that count: all of them once the source has failed for [`FAILING_FOR`], else one
/// short of moving.
pub fn counted_fails(fails: u32, since: Option<i64>, now: i64) -> u32 {
    match since {
        Some(at) if now - at >= FAILING_FOR => fails,
        _ => fails.min(FAILS_BEFORE_MOVING - 1),
    }
}

/// How long after a comparison a series is due the next: a failing one, or one on one source
/// alone, sooner than once a day.
fn compare_every(fails: u32, again: Option<i64>) -> i64 {
    if fails + 1 >= FAILS_BEFORE_MOVING { FAILING_COMPARE_EVERY } else { again.unwrap_or(COMPARE_EVERY).min(COMPARE_EVERY) }
}

/// The first `room` of `due` (the failing first), the failing ones in at most half the places
/// others could use.
fn shared(due: Vec<&Due>, room: usize, failing: impl Fn(&Due) -> bool) -> Vec<i64> {
    let (bad, good): (Vec<&Due>, Vec<&Due>) = due.into_iter().partition(|w| failing(w));
    let bad_room = room.div_ceil(2).max(room.saturating_sub(good.len()));
    let bad = &bad[..bad.len().min(bad_room)];
    bad.iter().map(|w| w.id).chain(good.iter().map(|w| w.id).take(room - bad.len())).collect()
}

/// The pass spread over the day: at most ceil(series / 6) refreshed (each due every
/// [`CHECK_EVERY`]) and ceil(series / 24) compared (each due every [`COMPARE_EVERY`]), so a full
/// round takes 6 h and 24 h without a burst. A series whose source failed goes first (three
/// failures in a row move it), in half the places while others are due: a source that died with
/// sixty series on it kept every other from being checked (2026-12-31). One whose source is paused
/// is not checked, but is compared: that asks the others.
pub fn plan(works: &[Due], now: i64) -> Plan {
    let n = works.len();
    let mut check: Vec<&Due> = works.iter().filter(|w| !w.paused && (now - w.checked_at >= CHECK_EVERY || (w.fails > 0 && now - w.checked_at >= RETRY_AFTER))).collect();
    check.sort_by_key(|w| (w.fails == 0, w.checked_at, w.id));
    let failing = |w: &Due| w.fails + 1 >= FAILS_BEFORE_MOVING;
    let mut compare: Vec<&Due> = works.iter().filter(|w| now - w.compared_at >= compare_every(w.fails, w.again)).collect();
    compare.sort_by_key(|w| (!failing(w), w.compared_at, w.id));
    Plan {
        check: shared(check, n.div_ceil((CHECK_EVERY / HOUR) as usize), |w| w.fails > 0),
        compare: shared(compare, n.div_ceil((COMPARE_EVERY / HOUR) as usize), failing),
    }
}

/// What a move carries to the new source: the chapters read there by number (exactly those, not
/// all up to the furthest one read: a peek at the latest chapter must not mark the ones between
/// read), and the page of each chapter begun but not finished.
pub fn carried(d: &SeriesDetail, new: &Manga) -> (Vec<i64>, Vec<(i64, u32)>) {
    let read: Vec<i64> = new.chapters.iter().filter(|c| !c.read && d.chapters.iter().any(|x| x.read && x.number == c.number)).map(|c| c.id).collect();
    let part = new
        .chapters
        .iter()
        .filter_map(|c| d.chapters.iter().find(|x| !x.read && x.last_page > 0 && x.number == c.number).filter(|_| c.last_page == 0).map(|x| (c.id, x.last_page)))
        .collect();
    (read, part)
}

/// What a watched series' notice says once a source other than Webtoon has chapters of it (the
/// copies found: source, chapter numbers); None while none does.
/// "Nano Machine is finished: 211 chapters, 12 left to read".
pub fn finished_words(title: &str, chapters: usize, unread: u32) -> String {
    let left = match unread {
        0 => ", all read".to_string(),
        1 => ", 1 left to read".to_string(),
        n => format!(", {n} left to read"),
    };
    format!("{title} is finished: {chapters} chapters{left}")
}

pub fn elsewhere_words(title: &str, found: &[(&str, Vec<f64>)]) -> Option<String> {
    let best = found.iter().filter(|(src, ns)| !src.eq_ignore_ascii_case(WEBTOONS) && !ns.is_empty()).filter_map(|(_, ns)| plausible_latest(ns)).max_by(f64::total_cmp)?;
    Some(format!("{title} is on another source now, up to chapter {}", fmt_num(best)))
}

/// The chapters of one work read since `since`: one per number, at its copies' latest read.
pub fn history_of<'a>(series: i64, copies: impl Iterator<Item = &'a Manga>, since: i64) -> Vec<leaf_proto::HistoryRead> {
    let mut by: HashMap<u64, (f64, i64)> = HashMap::new();
    for c in copies.flat_map(|m| m.chapters.iter()).filter(|c| c.read && c.last_read_at > 0 && c.last_read_at >= since && c.number >= 0.0) {
        let e = by.entry(c.number.to_bits()).or_insert((c.number, 0));
        e.1 = e.1.max(c.last_read_at);
    }
    let mut v: Vec<leaf_proto::HistoryRead> = by.into_values().map(|(number, at)| leaf_proto::HistoryRead { series, number, at }).collect();
    v.sort_by(|a, b| a.at.cmp(&b.at).then(a.number.total_cmp(&b.number)));
    v
}

/// Chapters above this are news: above the newest seen, and above what was read on Webtoon.
pub fn news_floor(latest_seen: f64, webtoon_read: Option<f64>) -> f64 {
    webtoon_read.map_or(latest_seen, |u| u.max(latest_seen))
}

/// When the newest chapters came out (ms), newest first: one per day at most, 12 at most. The
/// phone reads a series' usual day and its breaks from these.
pub fn uploads(chapters: &[Chapter]) -> Vec<i64> {
    let mut at: Vec<i64> = chapters.iter().map(|c| c.uploaded_at).filter(|t| *t > 0).collect();
    at.sort_unstable_by(|a, b| b.cmp(a));
    at.dedup_by(|a, b| *b / 86_400_000 == *a / 86_400_000);
    at.truncate(12);
    at
}

pub fn fmt_num(n: f64) -> String {
    if n.fract() == 0.0 { format!("{}", n as i64) } else { format!("{n}") }
}

/// Pairs of works (lower id first) any of whose names ([`same_work`]) match.
pub fn duplicate_pairs(works: &[(i64, Vec<String>)]) -> Vec<[i64; 2]> {
    let mut out = Vec::new();
    for (i, (a, an)) in works.iter().enumerate() {
        for (b, bn) in &works[i + 1..] {
            if an.iter().any(|x| bn.iter().any(|y| same_work(x, y))) {
                out.push([*a.min(b), *a.max(b)]);
            }
        }
    }
    out.sort_unstable();
    out
}

/// What "read before" changes, of (id, number, read) chapters: those below `before` not read yet
/// are to be marked read, and, with `unread_after`, those from it on that are read, unread.
/// Numbers below 0 (extras without one) are left alone.
fn read_marks(all: &[(i64, f64, bool)], before: f64, unread_after: bool) -> (Vec<i64>, Vec<i64>) {
    let numbered = || all.iter().filter(|c| c.1 >= 0.0);
    let read = numbered().filter(|c| c.1 < before && !c.2).map(|c| c.0).collect();
    let unread = if unread_after { numbered().filter(|c| c.1 >= before && c.2).map(|c| c.0).collect() } else { Vec::new() };
    (read, unread)
}

#[cfg(test)]
impl Ctx {
    /// A whole `Ctx` on an in-memory store, its Suwayomi an address nothing answers.
    pub fn for_test(data: std::path::PathBuf) -> Ctx {
        Ctx {
            suwa: crate::suwa::Suwa::new("http://127.0.0.1:9"),
            store: crate::store::Shared::new(crate::store::Store::in_memory()),
            lang: "en".into(),
            prefs: Vec::new(),
            roster: Default::default(),
            ahead: 1,
            pages: Default::default(),
            tagart: data.join("tagart"),
            data,
            budget: crate::budget::Budget::new(None),
            downloads: None,
            thumbs: Default::default(),
            thumbs_wanted: Default::default(),
            kick: Default::default(),
            rec_source_names: Vec::new(),
            rec_searches: 0,
            search_sources: Vec::new(),
            search_cache: Default::default(),
            promo: Default::default(),
            preview_cache: Default::default(),
            suggest_cache: Default::default(),
            started: 0,
            beat: Default::default(),
            suwa_down_since: Default::default(),
            trouble: Default::default(),
            listing: Default::default(),
            novels: Default::default(),
        }
    }
}

#[cfg(test)]
mod tests {

    #[test]
    fn two_failed_downloads_of_one_source_pause_it() {
        let f = |id: i64, s: &str| (id, s.to_string());
        assert!(failed_sources(&[f(1, "A"), f(2, "B")]).is_empty(), "one each may be the chapter's own trouble");
        assert_eq!(failed_sources(&[f(1, "A"), f(2, "B"), f(3, "A")]), ["A"]);
        let b = crate::budget::Budget::new(None);
        assert!(b.pause("A", "its downloads kept failing", 1000).is_some());
        assert!(b.paused("A", 2000).is_some());
        assert!(b.pause("A", "again", 3000).is_none(), "paused already");
    }

    #[test]
    fn covers_are_known_by_their_first_bytes() {
        assert_eq!(picture_kind(&[0xFF, 0xD8, 0xFF, 0xE0]), Some("image/jpeg"));
        assert_eq!(picture_kind(b"RIFF\0\0\0\0WEBPVP8 "), Some("image/webp"));
        assert_eq!(picture_kind(b"<html>Just a moment"), None, "a challenge page is never kept as a cover");
    }

    #[test]
    fn failures_move_a_series_only_once_they_have_lasted_a_day() {
        let h = 3_600_000;
        let now = 1000 * h;
        assert_eq!(counted_fails(0, None, now), 0);
        // A site down for an afternoon: three failures, an hour apart, are not yet "stopped answering".
        assert_eq!(counted_fails(3, Some(now - 3 * h), now), FAILS_BEFORE_MOVING - 1);
        assert_eq!(counted_fails(9, Some(now - 23 * h), now), FAILS_BEFORE_MOVING - 1);
        assert_eq!(counted_fails(5, Some(now - 25 * h), now), 5, "a day of failing counts in full");
        assert_eq!(counted_fails(1, Some(now - 30 * h), now), 1, "and never more than happened");
        let cur = Offer { manga_id: 1, source: "A".into(), numbers: vec![1.0, 2.0, 3.0, 4.0, 5.0] };
        let alt = Offer { manga_id: 2, source: "B".into(), numbers: vec![1.0, 2.0, 3.0, 4.0, 5.0] };
        let short = counted_fails(4, Some(now - 3 * h), now);
        assert_eq!(decide(&cur, short, std::slice::from_ref(&alt), Some(2.0), &[], 3), Move::Stay, "the translation being read is kept");
    }

    #[test]
    fn a_finished_series_is_said_with_what_is_left_and_uploads_keep_one_a_day() {
        assert_eq!(finished_words("Nano Machine", 211, 12), "Nano Machine is finished: 211 chapters, 12 left to read");
        assert_eq!(finished_words("A", 3, 0), "A is finished: 3 chapters, all read");
        let day = 86_400_000;
        let ch = |n: f64, at: i64| Chapter { id: n as i64, number: n, name: String::new(), group: None, pages: 1, read: false, last_page: 0, downloaded: false, uploaded_at: at, from: None };
        let list = vec![ch(1.0, 10 * day), ch(2.0, 17 * day), ch(2.5, 17 * day + 5), ch(3.0, 0), ch(4.0, 24 * day)];
        assert_eq!(uploads(&list), vec![24 * day, 17 * day + 5, 10 * day], "newest first, one a day, no unknown dates");
    }

    #[test]
    fn two_follows_of_one_work_are_paired_by_any_of_their_names() {
        let works = vec![
            (1, vec!["Return of the Frozen Player".to_string()]),
            (2, vec!["Junk to King: I Am A Scavenger".to_string()]),
            (3, vec!["Became the King by Scavenging".to_string(), "Junk to King".to_string()]),
            (4, vec!["Solo Leveling".to_string()]),
            (5, vec!["Solo Leveling: Ragnarok".to_string()]),
            (6, vec!["The Frozen Player Returns".to_string(), "Return of the Frozen Player".to_string()]),
        ];
        assert_eq!(duplicate_pairs(&works), vec![[1, 6], [2, 3]], "by an alias each; Solo Leveling and Ragnarok are two works");
        let works = vec![(9, vec!["I Became the King by Scavenging".to_string()]), (3, vec!["Became the King by Scavenging".to_string()])];
        assert_eq!(duplicate_pairs(&works), vec![[3, 9]], "lower id first");
    }


    #[test]
    fn read_up_to_marks_before_read_and_after_unread_only_when_asked() {
        let all = [(1, 1.0, true), (2, 2.0, false), (3, 3.0, true), (4, 3.5, false), (5, 4.0, true), (6, -1.0, false)];
        assert_eq!(read_marks(&all, 4.0, false), (vec![2, 4], vec![]));
        assert_eq!(read_marks(&all, 3.0, true), (vec![2], vec![3, 5]), "from 3 on, what was read is unread");
    }

    use super::*;

    fn offer(id: i64, source: &str, numbers: impl IntoIterator<Item = i64>) -> Offer {
        Offer { manga_id: id, source: source.into(), numbers: numbers.into_iter().map(|n| n as f64).collect() }
    }

    fn prefs() -> Vec<String> {
        vec!["Asura Scans".into(), "MangaDex".into()]
    }

    fn manga(id: i64, source: &str, numbers: &[f64], read: &[f64]) -> Manga {
        Manga {
            id,
            title: "Junk to King".into(),
            source_name: source.into(),
            chapters: numbers
                .iter()
                .enumerate()
                .map(|(i, n)| crate::suwa::Ch {
                    id: id * 1000 + i as i64,
                    number: *n,
                    name: String::new(),
                    group: Some(source.into()),
                    pages: 20,
                    read: read.contains(n),
                    last_page: 0,
                    downloaded: false,
                    uploaded_at: 0,
                    last_read_at: 0,
                })
                .collect(),
            ..Default::default()
        }
    }

    fn work() -> Work {
        Work { id: 1, title: "Junk to King".into(), manga_id: 1, source: "MangaDex".into(), followed_at: 0, fails: 0, checked_at: 0, compared_at: 0, latest: 54.0, updated_at: 0, note: None, bell: false, shelf: None }
    }

    #[test]
    fn missing_chapters_are_filled_from_linked_sources() {
        let own: Vec<f64> = (1..=22).chain(45..=54).map(f64::from).collect();
        let drake: Vec<f64> = (1..=40).map(f64::from).chain([23.5]).collect();
        let other: Vec<f64> = (1..=84).map(f64::from).collect();
        let m = manga(1, "MangaDex", &own, &[1.0, 2.0]);
        let extras = [manga(3, "Other", &other, &[]), manga(2, "Drake Scans", &drake, &[23.0])];
        let prefs = vec!["Drake Scans".into(), "MangaDex".into()];
        let d = detail_of(&work(), &m, &extras, &prefs);
        assert!(d.series.gaps.is_empty(), "{:?}", d.series.gaps);
        let at = |n: f64| d.chapters.iter().find(|c| c.number == n).unwrap();
        assert_eq!(at(22.0).from, None, "the series' own source first");
        assert_eq!(at(23.0).from.as_deref(), Some("Drake Scans"), "then the preferred source");
        assert_eq!(at(23.5).from.as_deref(), Some("Drake Scans"), "with its part chapters");
        assert_eq!(at(41.0).from.as_deref(), Some("Other"), "then whoever has the rest");
        assert_eq!(at(45.0).from, None);
        assert_eq!(at(84.0).from.as_deref(), Some("Other"));
        assert!(at(23.0).read, "read on the linked copy counts");
        assert_eq!(d.series.latest, Some(84.0));
        assert_eq!(d.series.read_upto, Some(23.0));
        let alone = detail_of(&work(), &m, &[], &prefs);
        assert_eq!(alone.series.gaps.len(), 1, "no links, the gap stays honest");
    }

    #[test]
    fn runs_count_from_where_you_are() {
        let dex: Vec<f64> = (1..=22).chain(45..=54).map(f64::from).collect();
        assert_eq!(run_after(&dex, None), 22);
        assert_eq!(run_after(&dex, Some(10.0)), 12);
        assert_eq!(run_after(&dex, Some(22.0)), 0, "the gap is next");
        assert_eq!(run_after(&dex, Some(44.0)), 10);
        assert_eq!(run_after(&[1.0, 1.5, 2.0], Some(1.0)), 1);
    }

    #[test]
    fn the_source_you_can_keep_reading_wins() {
        let dex = offer(1, "MangaDex", (1..=22).chain(45..=54));
        let other = offer(2, "Other", 1..=40);
        let asura = offer(3, "Asura Scans", 1..=22);
        let all = [dex.clone(), other.clone(), asura.clone()];
        assert_eq!(best(&all, None, &prefs()).unwrap().manga_id, 2, "40 in a row beats 22");
        assert_eq!(best(&[dex.clone(), asura.clone()], None, &prefs()).unwrap().manga_id, 3, "a tie goes to the preferred source");
        assert_eq!(best(&all, Some(44.0), &prefs()).unwrap().manga_id, 1, "past the gap, MangaDex has the next ten");
        assert!(best(&[offer(4, "Empty", [])], None, &prefs()).is_none());
    }

    #[test]
    fn moves_only_for_a_clear_gain() {
        let dex = offer(1, "MangaDex", (1..=22).chain(45..=54));
        let other = offer(2, "Other", 1..=40);
        match decide(&dex, 0, std::slice::from_ref(&other), Some(22.0), &prefs(), 5) {
            Move::Switch { to, why } => {
                assert_eq!(to.manga_id, 2);
                assert_eq!(why, "Other has the next 18 chapters");
            }
            m => panic!("{m:?}"),
        }
        assert_eq!(decide(&dex, 0, std::slice::from_ref(&other), Some(10.0), &prefs(), 5), Move::Stay, "twelve left in a row here: keep this translation");
        let same = offer(3, "Asura Scans", (1..=22).chain(45..=54));
        assert_eq!(decide(&dex, 0, std::slice::from_ref(&same), Some(22.0), &prefs(), 5), Move::Stay, "never trade places for nothing, preferred or not");
        assert!(matches!(decide(&dex, 3, &[same], Some(22.0), &prefs(), 5), Move::Switch { .. }), "but a source that stopped answering is left");
        assert_eq!(decide(&dex, 3, &[], Some(22.0), &prefs(), 5), Move::Stay);
        let behind = offer(4, "Behind", 1..=5);
        assert_eq!(decide(&dex, 3, &[behind], Some(10.0), &prefs(), 5), Move::Stay, "not for a source with less to read");
    }

    #[test]
    fn sources_that_keep_pace_never_trade_places() {
        // Caught up at 101 on Asura; Flame posted 102 first. The linked copy fills 102: stay.
        let asura = offer(1, "Asura Scans", 1..=101);
        let flame = offer(2, "Flame Comics", 1..=102);
        assert_eq!(decide(&asura, 0, std::slice::from_ref(&flame), Some(101.0), &prefs(), NEED_LEFT), Move::Stay);
        // Next week, the other way round: still nothing to gain.
        let flame = offer(2, "Flame Comics", 1..=103);
        let asura = offer(1, "Asura Scans", 1..=104);
        assert_eq!(decide(&flame, 0, std::slice::from_ref(&asura), Some(103.0), &prefs(), NEED_LEFT), Move::Stay);
        // Asura has stopped at 101 while Flame went on to 110: that is a source run out.
        let flame = offer(2, "Flame Comics", 1..=110);
        let asura = offer(1, "Asura Scans", 1..=101);
        assert!(matches!(decide(&asura, 0, &[flame], Some(101.0), &prefs(), NEED_LEFT), Move::Switch { .. }));
    }

    #[test]
    fn a_caught_up_reader_is_not_moved_to_a_source_far_behind() {
        let dex = offer(1, "MangaDex", 1..=100);
        let behind = offer(4, "Behind", 1..=5);
        assert_eq!(decide(&dex, 3, std::slice::from_ref(&behind), Some(100.0), &prefs(), NEED_LEFT), Move::Stay);
        let level = offer(5, "Level", 1..=100);
        assert!(matches!(decide(&dex, 3, &[level], Some(100.0), &prefs(), NEED_LEFT), Move::Switch { .. }), "one as far along is fine");
    }

    #[test]
    fn a_move_carries_what_was_read_not_all_up_to_the_furthest() {
        let mut m = manga(1, "MangaDex", &(1..=54).map(f64::from).collect::<Vec<_>>(), &[]);
        for c in m.chapters.iter_mut() {
            c.read = c.number <= 10.0 || c.number == 54.0;
            if c.number == 11.0 {
                c.last_page = 7;
            }
        }
        let d = detail_of(&work(), &m, &[], &prefs());
        let new = manga(2, "Asura Scans", &(1..=54).map(f64::from).collect::<Vec<_>>(), &[]);
        let (read, part) = carried(&d, &new);
        let numbers: Vec<f64> = read.iter().map(|id| new.chapters.iter().find(|c| c.id == *id).unwrap().number).collect();
        assert_eq!(numbers, (1..=10).map(f64::from).chain([54.0]).collect::<Vec<_>>(), "11 to 53 stay unread");
        assert_eq!(part, vec![(2000 + 10, 7)], "chapter 11's page comes along");
    }

    #[test]
    fn a_dead_source_holds_up_no_other_series_and_is_not_compared_every_hour() {
        let now = 10 * COMPARE_EVERY;
        // 60 of 120 on a source down for days, all due before the rest.
        let works: Vec<Due> = (1..=120).map(|id| Due { id, checked_at: if id <= 60 { now - HOUR } else { now - CHECK_EVERY }, compared_at: if id <= 60 { now - HOUR } else { 0 }, fails: if id <= 60 { 30 } else { 0 }, paused: false, again: None }).collect();
        let p = plan(&works, now);
        assert_eq!((p.check.len(), p.check.iter().filter(|id| **id > 60).count()), (20, 10), "half for the others");
        assert!(p.compare.len() == 5 && p.compare.iter().all(|id| *id > 60), "compared an hour ago: not again");
        // None else due: the failing ones may have every place.
        assert_eq!(plan(&works[..60], now).check.len(), 10);
        // Paused: left alone, but still looked for elsewhere.
        let p = plan(&[Due { id: 1, checked_at: 0, compared_at: 0, fails: 0, paused: true, again: None }], now);
        assert_eq!((p.check.len(), p.compare.len()), (0, 1));
        // Alone, a source having been silent: again after three hours.
        let due = |again, ago| plan(&[Due { id: 1, checked_at: now, compared_at: now - ago, fails: 0, paused: false, again }], now).compare.len();
        assert_eq!((due(Some(3 * HOUR), 3 * HOUR), due(Some(3 * HOUR), 2 * HOUR), due(None, 3 * HOUR)), (1, 0, 0));
    }

    #[test]
    fn a_copy_backs_a_series_up_when_it_has_the_next_chapter() {
        let n = |r: std::ops::RangeInclusive<i32>| r.map(f64::from).collect::<Vec<_>>();
        assert!(backs_up(&n(1..=130), &n(1..=127), Some(125.0)));
        assert!(!backs_up(&n(1..=130), &n(1..=40), Some(125.0)), "far behind: no help");
        assert!(backs_up(&n(1..=130), &n(1..=128), Some(130.0)), "caught up: it keeps pace");
        assert!(!backs_up(&n(1..=130), &n(1..=100), Some(130.0)) && !backs_up(&n(1..=130), &[], None));
        let names = ["Primal Hunter: The Beginning", "The Primal Hunter: the beginning", "B", "C", "D"].map(String::from);
        assert_eq!(queries_of(&names, false).len(), 2, "one said twice is asked once");
        assert_eq!(queries_of(&names, true), ["Primal Hunter: The Beginning", "B", "C", "D", "Primal Hunter"]);
    }

    #[test]
    fn passes_spread_the_checks_over_six_hours_and_comparisons_over_a_day() {
        let mut works: Vec<Due> = (1..=170).map(|id| Due { id, checked_at: id, compared_at: id, fails: 0, paused: false, again: None }).collect();
        let mut checked = std::collections::HashMap::new();
        let mut compared = std::collections::HashMap::new();
        let start = 10 * COMPARE_EVERY;
        for pass in 0..24 {
            let now = start + pass * HOUR;
            let p = plan(&works, now);
            assert!(p.check.len() <= 29, "ceil(170 / 6) at most: {}", p.check.len());
            assert!(p.compare.len() <= 8, "ceil(170 / 24) at most");
            for w in works.iter_mut() {
                if p.check.contains(&w.id) {
                    w.checked_at = now;
                    *checked.entry(w.id).or_insert(0) += 1;
                }
                if p.compare.contains(&w.id) {
                    w.compared_at = now;
                    *compared.entry(w.id).or_insert(0) += 1;
                }
            }
            if pass == 0 {
                assert_eq!(p.check[..3], [1, 2, 3], "oldest first");
            }
            if pass == 5 {
                assert_eq!(checked.len(), 170, "every series checked within six passes");
            }
        }
        assert!(checked.values().all(|n| *n == 4), "each checked once every six hours over a day: {:?}", checked.values().max());
        assert_eq!(compared.len(), 170, "every series compared within a day");
        assert!(compared.values().all(|n| *n == 1));
    }

    #[test]
    fn a_failing_series_goes_first_and_a_paused_source_waits() {
        let now = 10 * COMPARE_EVERY;
        let fresh = |id| Due { id, checked_at: now - HOUR, compared_at: now - HOUR, fails: 0, paused: false, again: None };
        let mut works: Vec<Due> = (1..=12).map(|id| Due { checked_at: 0, compared_at: 0, ..fresh(id) }).collect();
        works.push(Due { fails: 2, compared_at: now - 7 * HOUR, ..fresh(20) });
        works.push(Due { fails: 1, checked_at: now - 10 * 60_000, ..fresh(21) });
        works.push(Due { paused: true, checked_at: 0, compared_at: 0, ..fresh(22) });
        let p = plan(&works, now);
        assert_eq!(p.check.len(), 3, "ceil(15 / 6)");
        assert_eq!(p.check[0], 20, "the failing one first");
        assert!(!p.check.contains(&21), "tried ten minutes ago: next pass");
        assert!(!p.check.contains(&22) && !p.compare.contains(&22), "its source is paused");
        assert_eq!(p.compare, vec![20], "ceil(15 / 24) = 1, and a third failure may move it");
        assert_eq!(plan(&[], now), Plan::default());
    }

    #[test]
    fn a_search_asks_the_broad_sources_and_keeps_what_names_it() {
        let names: Vec<String> = ["Asura Scans", "MangaDex", "Drake Scans", "Weeb Central", "Toonily"].map(String::from).to_vec();
        let broad: Vec<String> = ["MangaDex", "asura scans", "MangaFire"].map(String::from).to_vec();
        // The broad ones installed, in their order; MangaFire isn't installed.
        assert_eq!(search_scope(&names, &broad, &Scope::Broad), vec!["MangaDex".to_string(), "Asura Scans".to_string()]);
        assert_eq!(search_scope(&names, &broad, &Scope::All).len(), 5);
        assert_eq!(search_scope(&names, &broad, &Scope::One("drake scans".into())), vec!["Drake Scans".to_string()]);
        assert!(search_scope(&names, &broad, &Scope::One("Nowhere".into())).is_empty());
        // None of the broad ones installed: every source, rather than none.
        assert_eq!(search_scope(&names, &["Gone".to_string()], &Scope::Broad).len(), 5);
        let found = |t: &str| crate::suwa::Found { id: 1, title: t.into() };
        let kept = keep_matching(vec![found("Solo Leveling"), found("Leveling With the Gods"), found("Solo Leveling: Ragnarok"), found("Solo Max-Level Newbie")], "solo leveling");
        assert_eq!(kept.iter().map(|f| f.title.as_str()).collect::<Vec<_>>(), vec!["Solo Leveling", "Solo Leveling: Ragnarok"]);
    }

    #[test]
    fn a_lone_number_is_not_the_latest() {
        let mut n: Vec<f64> = (1..=150).map(f64::from).collect();
        assert_eq!(plausible_latest(&n), Some(150.0));
        n.push(20241105.0);
        n.push(1000.0);
        assert_eq!(plausible_latest(&n), Some(150.0), "a misread number and a teaser are left out");
        assert_eq!(plausible_latest(&[200.0]), Some(200.0), "a source with one chapter still has a latest");
        assert_eq!(plausible_latest(&(300..=350).chain(1..=10).map(f64::from).collect::<Vec<_>>()), Some(350.0));
        assert_eq!(plausible_latest(&[]), None);
    }

    #[test]
    fn a_rate_limit_and_our_own_busy_refusal_are_not_the_sources_failure() {
        // A 429 came back as the source's own error, so the pass counted it toward moving the
        // series (once the source had failed for a day); a search refused by our budget was
        // kept as the source's error in health (review 2026-11-28, #7).
        let c = Ctx::for_test(std::env::temp_dir().join(format!("leaf-limited-{}", std::process::id())));
        let e = c.ask("MangaFire", Lane::Back, || Err::<(), _>("HTTP 429 Too Many Requests".to_string())).unwrap_err();
        assert!(e.starts_with(PAUSED), "{e}");
        let e = c.ask("Flame", Lane::Back, || Err::<(), _>("connection refused".to_string())).unwrap_err();
        assert!(!e.starts_with(PAUSED), "a real failure still counts: {e}");
        let e = c.ask("Comick", Lane::Fore, || Err::<(), _>("HTTP 429".to_string())).unwrap_err();
        assert_eq!(e, "HTTP 429", "the phone is told what the source said");
        while c.budget.fore("Asura Scans", Kind::Api, now_ms()).is_ok() {}
        let src = crate::suwa::Source { id: "1".into(), name: "Asura Scans".into() };
        assert!(c.search_one(&src, "Nano Machine", now_ms()).unwrap_err().ends_with(BUSY));
        assert!(c.store().health().iter().all(|(name, _, _, err)| name != "Asura Scans" || err.is_none()), "{:?}", c.store().health());
    }

    #[test]
    fn a_part_chapter_on_its_own_source_does_not_hide_the_whole_one_a_linked_copy_has() {
        // 22, 23.5, 24: chapter 23 is on the linked copy, and was never shown, nor a gap
        // (review 2026-11-28, #6).
        let own: Vec<f64> = (1..=22).map(f64::from).chain([23.5]).chain((24..=30).map(f64::from)).collect();
        let other: Vec<f64> = (1..=30).map(f64::from).chain([23.5, 24.5]).collect();
        let d = detail_of(&work(), &manga(1, "MangaDex", &own, &[]), &[manga(2, "Asura Scans", &other, &[])], &prefs());
        let numbers: Vec<f64> = d.chapters.iter().map(|c| c.number).collect();
        assert_eq!(numbers.iter().filter(|n| **n == 23.0).count(), 1, "{numbers:?}");
        assert_eq!(numbers.iter().filter(|n| **n == 23.5).count(), 1, "the part is the own source's alone: {numbers:?}");
        assert!(!numbers.contains(&24.5), "a part of a whole number the own source has stays its business");
        assert_eq!(d.chapters.iter().find(|c| c.number == 23.0).and_then(|c| c.from.as_deref()), Some("Asura Scans"));
    }

    #[test]
    fn a_failing_source_is_not_left_for_one_whose_only_reach_is_a_misread_number() {
        // Caught up on 100 chapters of a source down for a day; another has 1-5 and a misread
        // "20241105", which reached further as a raw number (review 2026-11-28, #3).
        let cur = offer(1, "MangaDex", 1..=100);
        let behind = Offer { numbers: (1..=5).map(f64::from).chain([20241105.0]).collect(), ..offer(2, "Behind", []) };
        assert_eq!(decide(&cur, FAILS_BEFORE_MOVING, std::slice::from_ref(&behind), Some(100.0), &prefs(), NEED_LEFT), Move::Stay);
        // One that really reaches as far still takes over.
        let level = offer(3, "Level", 1..=101);
        assert!(matches!(decide(&cur, FAILS_BEFORE_MOVING, &[behind.clone(), level], Some(100.0), &prefs(), NEED_LEFT), Move::Switch { to, .. } if to.manga_id == 3));
    }

    #[test]
    fn a_peek_at_the_newest_chapter_is_not_where_reading_got_to() {
        // Chapter 11 of 54 read in turn, 54 opened once: the reader isn't caught up, and the
        // translation still has 43 chapters to read (review 2026-11-28, #4).
        let own: Vec<f64> = (1..=54).map(f64::from).collect();
        let read: Vec<f64> = (1..=10).map(f64::from).chain([54.0]).collect();
        let m = manga(1, "MangaDex", &own, &read);
        let d = detail_of(&work(), &m, &[], &prefs());
        assert_eq!(d.series.read_upto, Some(54.0), "the phone is still told the furthest read");
        assert_eq!(reading_place(&d.chapters), Some(10.0));
        let ahead = offer(2, "Asura Scans", 1..=60);
        assert_eq!(decide(&Offer::of(&m), 0, &[ahead], reading_place(&d.chapters), &prefs(), NEED_LEFT), Move::Stay, "chapters 11 to 53 are still to read here");
        let place = |read: Vec<f64>| reading_place(&detail_of(&work(), &manga(1, "MangaDex", &own, &read), &[], &prefs()).chapters);
        assert_eq!(place((40..=45).map(f64::from).collect()), Some(45.0), "reading begun midway (progress from before Leaf) is a place");
        assert_eq!(place(vec![1.0, 2.0, 3.0, 5.0]), Some(3.0), "a chapter skipped is still to read");
        assert_eq!(place(vec![54.0]), Some(54.0), "one chapter read, wherever: there");
        assert_eq!(place(vec![]), None);
        // The chapter kept downloaded ahead is the next from the place, not one past the peek.
        let c = Ctx::for_test(std::env::temp_dir().join(format!("leaf-ahead-{}", std::process::id())));
        c.keep_ahead(&d);
        assert_eq!(c.store().queued_downloads(), vec![(1010, "MangaDex".to_string())], "chapter 11");
    }

    #[test]
    fn a_series_never_moves_onto_a_copy_another_series_holds() {
        // The same work followed twice: A's comparison can find B's own copy, or one B links.
        // Moving onto it marked B's chapters read with A's place, then took B's copy out of the
        // library when the store refused the move (review 2026-11-28, #2).
        let c = Ctx::for_test(std::env::temp_dir().join(format!("leaf-move-{}", std::process::id())));
        let a = c.store().add_work("Solo Leveling", 1, "MangaDex", 10.0, 1).unwrap();
        let b = c.store().add_work("Na Honjaman Level Up", 2, "Asura Scans", 10.0, 1).unwrap();
        c.store().add_link(b, 3, "MangaFire");
        let wa = c.store().work(a).unwrap();
        let d = detail_of(&wa, &manga(1, "MangaDex", &[1.0, 2.0], &[1.0]), &[], &prefs());
        // Refused before Suwayomi is asked anything (nothing answers it here).
        for (id, src) in [(2, "Asura Scans"), (3, "MangaFire")] {
            let e = c.switch(&wa, &d, &manga(id, src, &[1.0, 2.0, 3.0], &[]), 5).unwrap_err();
            assert!(e.contains("Na Honjaman Level Up"), "{e}");
        }
        assert_eq!(c.store().work(b).unwrap().manga_id, 2);
        assert_eq!(c.store().links(b), vec![3]);
        // The comparison leaves them out before weighing, so another copy can still win.
        let found = vec![manga(2, "Asura Scans", &[1.0], &[]), manga(3, "MangaFire", &[1.0], &[]), manga(4, "Flame", &[1.0], &[])];
        assert_eq!(c.free_copies(a, found).iter().map(|m| m.id).collect::<Vec<_>>(), vec![4]);
        // Only a series gone meanwhile reads as gone: the copy is taken back out of the library
        // for that alone.
        assert_eq!(c.store().move_work(99, 5, "Flame", 1), Err(crate::store::NOT_FOLLOWED.to_string()));
        assert_ne!(c.store().move_work(a, 2, "Asura Scans", 1), Err(crate::store::NOT_FOLLOWED.to_string()));
    }

    #[test]
    fn chapters_read_on_webtoon_are_no_news_when_another_source_brings_them() {
        assert_eq!(news_floor(8.0, None), 8.0);
        assert_eq!(news_floor(8.0, Some(23.0)), 23.0, "9 to 23 come in read: only 24 on is news");
        assert_eq!(news_floor(30.0, Some(23.0)), 30.0);
    }

    #[test]
    fn a_watched_series_is_news_once_another_source_has_chapters() {
        assert_eq!(elsewhere_words("T", &[]), None);
        assert_eq!(elsewhere_words("T", &[("Webtoons.com", vec![1.0, 2.0])]), None, "Webtoon itself is not news");
        assert_eq!(elsewhere_words("T", &[("Asura Scans", vec![])]), None, "an entry with no chapters yet");
        assert_eq!(elsewhere_words("T", &[("Webtoons.com", vec![1.0, 2.0]), ("Asura Scans", vec![1.0, 2.0, 3.0]), ("MangaFire", vec![1.0, 2.0, 3.0, 4.0, 40.0, 41.0])]).as_deref(), Some("T is on another source now, up to chapter 41"));
    }
}

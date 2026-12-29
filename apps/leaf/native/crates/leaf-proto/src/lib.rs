//! What Leaf's phone app and leaf-server say to each other (JSON over HTTPS, `/v1/...`), and the
//! few rules both sides must read the same way: how titles are compared, which chapters are
//! missing, which copy of a chapter is the one to read.
//!
//! A series is Leaf's own record (`Series::id`), not a source's: when the autopilot moves a series
//! to another source the id stays, the chapters' ids change.

use serde::{Deserialize, Serialize};

/// One followed series, as the library lists it.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Series {
    pub id: i64,
    pub title: String,
    pub author: Option<String>,
    /// The source the chapters come from now ("Asura Scans").
    pub source: String,
    /// "ongoing", "completed", "hiatus", "cancelled" or "unknown".
    pub status: String,
    /// Distinct chapter numbers there are to read.
    pub chapters: u32,
    /// The highest chapter number read to its end, if any.
    pub read_upto: Option<f64>,
    pub unread: u32,
    pub latest: Option<f64>,
    /// Runs of whole chapter numbers no source has, between the first and the latest.
    pub gaps: Vec<Gap>,
    /// When a chapter newer than the ones before arrived (ms since the epoch), 0 if never.
    pub updated_at: i64,
    /// Something the person should know, in words ("Asura Scans needs you to pass a check").
    pub note: Option<String>,
    /// The bell is on: new chapters of this series are announced (`/v1/events`, kind "new").
    #[serde(default)]
    pub bell: bool,
    /// When it was added to your space (ms since the epoch).
    #[serde(default)]
    pub added_at: i64,
    /// When a chapter of it was last read (ms since the epoch), 0 if never.
    #[serde(default)]
    pub last_read_at: i64,
    /// The shelf you put it on: "reading", "plan", "hold", "dropped" or "done"; None when you
    /// haven't chosen (the app shows Reading once started, Plan to read before).
    #[serde(default)]
    pub shelf: Option<String>,
}

#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq)]
pub struct Gap {
    pub from: f64,
    pub to: f64,
}

#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Chapter {
    pub id: i64,
    pub number: f64,
    pub name: String,
    pub group: Option<String>,
    pub pages: u32,
    pub read: bool,
    pub last_page: u32,
    /// Kept on the server (and so quick to open, converted to WebP).
    pub downloaded: bool,
    /// When the source published it (ms since the epoch).
    pub uploaded_at: i64,
    /// The source it comes from when that is not the series' own: a chapter the series' source
    /// lacks, filled in from another ("Drake Scans").
    #[serde(default)]
    pub from: Option<String>,
}

#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct SeriesDetail {
    pub series: Series,
    pub description: Option<String>,
    /// One per chapter number, oldest first (see [`pick_copies`]).
    pub chapters: Vec<Chapter>,
}

/// A search result: one work, found on one or more sources.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Candidate {
    pub title: String,
    /// A Suwayomi manga id whose cover stands for the work.
    pub cover_of: Option<i64>,
    pub hits: Vec<Hit>,
    /// Already followed, as this series.
    pub followed: Option<i64>,
    /// Found only on Webtoon, which sells these episodes ahead of the free ones.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub paid: Option<PaidAhead>,
}

#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Hit {
    pub manga_id: i64,
    pub source: String,
}

#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Follow {
    pub title: String,
    pub manga_ids: Vec<i64>,
    /// Added in bulk (an import): the other sources are looked at by the next hourly pass, not
    /// at once, so a hundred adds don't become thousands of requests to the sites in a minute.
    #[serde(default)]
    pub quiet: bool,
}

/// Every chapter numbered below `before` is marked read: where you are, brought from elsewhere.
/// With `unread_after`, every chapter from `before` on is marked unread too ("I've read up to…").
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq)]
pub struct ReadBefore {
    pub before: f64,
    #[serde(default, skip_serializing_if = "std::ops::Not::not")]
    pub unread_after: bool,
}

#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Pages {
    pub chapter_id: i64,
    pub count: u32,
}

#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq)]
pub struct Bell {
    pub on: bool,
}

#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq)]
pub struct Progress {
    /// The page the reader is on (0-based).
    pub page: u32,
    /// The chapter was read to its end.
    pub done: bool,
}

/// Something the autopilot did or needs, newest first in `/v1/events`.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Event {
    pub at: i64,
    pub series: Option<i64>,
    /// "switched", "new", "blocked", "lost", "elsewhere" (a watched series another source has
    /// now) or "info".
    pub kind: String,
    pub text: String,
}

#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Status {
    pub server: String,
    pub suwayomi: Option<String>,
    pub sources: Vec<String>,
    pub series: u32,
    /// AniList sync is set up (a token is stored on the server).
    #[serde(default)]
    pub anilist: bool,
}

/// A title as compared across sources: lower case, letters and digits only, words single-spaced,
/// a leading "the" dropped, and what follows a colon kept (sources disagree on subtitles, so
/// [`same_work`] also tries without it).
pub fn norm_title(t: &str) -> String {
    let mut out = String::with_capacity(t.len());
    let mut space = true;
    for c in t.chars() {
        let c = match c {
            '’' | '\'' | '`' => continue,
            '&' => {
                if !space {
                    out.push(' ');
                }
                out.push_str("and ");
                space = true;
                continue;
            }
            c => c,
        };
        if c.is_alphanumeric() {
            out.extend(c.to_lowercase());
            space = false;
        } else if !space {
            out.push(' ');
            space = true;
        }
    }
    let out = out.trim_end().to_string();
    match out.strip_prefix("the ") {
        Some(rest) => rest.to_string(),
        None => out,
    }
}

/// The title before its subtitle ("Junk to King: I Am A Scavenger" → "Junk to King").
fn main_title(t: &str) -> &str {
    t.split([':', '–', '—', '(']).next().unwrap_or(t).trim()
}

/// The subtitle, what follows the main title ("" when there is none).
fn subtitle(t: &str) -> &str {
    t.find([':', '–', '—', '(']).map_or("", |i| &t[i..])
}

/// Words in a subtitle that make it another work of the same name: "Tower of God: Urek Mazino
/// Side Story" is not "Tower of God".
const SPIN_OFF: [&str; 12] =
    ["side story", "side stories", "spin off", "spinoff", "gaiden", "after story", "another story", "extra", "special", "anthology", "remake", "season"];

/// Whether two sources' titles name the same work: equal once normalised, equal without their
/// subtitles when that main title is at least three words (two is too weak: "Solo Leveling" and
/// "Solo Leveling: Ragnarok" are different works) and the subtitle left out is not a spin-off's
/// ("Side Story"), or nine tenths of their words shared once the
/// small words ("the", "I", "a") are set aside.
pub fn same_work(a: &str, b: &str) -> bool {
    let (na, nb) = (norm_title(a), norm_title(b));
    if na.is_empty() || nb.is_empty() {
        return false;
    }
    if na == nb {
        return true;
    }
    let (ma, mb) = (norm_title(main_title(a)), norm_title(main_title(b)));
    if ma == mb && ma.split(' ').count() >= 3 {
        // One side leaving its subtitle out, unless that subtitle names a spin-off; two
        // different subtitles are left to the shared words below.
        let (sa, sb) = (norm_title(subtitle(a)), norm_title(subtitle(b)));
        let spin_off = |s: &str| SPIN_OFF.iter().any(|w| format!(" {s} ").contains(&format!(" {w} ")));
        match (sa.is_empty(), sb.is_empty()) {
            (false, false) => {}
            (true, false) if spin_off(&sb) => return false,
            (false, true) if spin_off(&sa) => return false,
            _ => return true,
        }
    }
    // Small words come and go between translations ("I Became the King by Scavenging", "Became the
    // King by Scavenging"): compared without them.
    const SMALL: [&str; 6] = ["the", "a", "an", "i", "my", "of"];
    let words = |n: &str| -> std::collections::BTreeSet<String> { n.split(' ').filter(|w| !SMALL.contains(w)).map(String::from).collect() };
    let (wa, wb) = (words(&na), words(&nb));
    let shared = wa.intersection(&wb).count() as f64;
    let union = wa.union(&wb).count() as f64;
    union >= 3.0 && shared / union >= 0.9
}

/// The whole chapter numbers missing between 1 and the highest, as runs (a prologue, chapter 0,
/// is never missed). Part chapters (12.5) count as their whole number being there.
pub fn gaps(numbers: &[f64]) -> Vec<Gap> {
    let mut whole: Vec<i64> = numbers.iter().filter(|n| n.is_finite() && **n >= 0.0).map(|n| n.floor() as i64).collect();
    whole.sort_unstable();
    whole.dedup();
    // Walked number to number, not 1..=last: a source's misread "chapter 20241105" must not
    // cost twenty million steps on every library answer.
    let mut out = Vec::new();
    let mut have = 0;
    for n in whole {
        if n > have + 1 {
            out.push(Gap { from: (have + 1) as f64, to: (n - 1) as f64 });
        }
        have = have.max(n);
    }
    out
}

/// A source's chapter, as `pick_copies` weighs it.
#[derive(Clone, Debug, PartialEq)]
pub struct Copy {
    pub id: i64,
    pub number: f64,
    pub group: Option<String>,
    pub uploaded_at: i64,
}

/// One copy per chapter number, oldest number first. Several groups often translate the same
/// chapter: the copy kept is the one from the group that did the most chapters of this series
/// (reading stays in one translation's voice), then the earliest upload. Negative numbers (a
/// source's "no number") are dropped.
pub fn pick_copies(all: &[Copy]) -> Vec<Copy> {
    let mut count: std::collections::HashMap<Option<&str>, usize> = std::collections::HashMap::new();
    for c in all {
        *count.entry(c.group.as_deref()).or_default() += 1;
    }
    let mut sorted: Vec<&Copy> = all.iter().filter(|c| c.number.is_finite() && c.number >= 0.0).collect();
    sorted.sort_by(|a, b| {
        a.number
            .total_cmp(&b.number)
            .then(count[&b.group.as_deref()].cmp(&count[&a.group.as_deref()]))
            .then(a.uploaded_at.cmp(&b.uploaded_at))
            .then(a.id.cmp(&b.id))
    });
    let mut out: Vec<Copy> = Vec::new();
    for c in sorted {
        if out.last().is_some_and(|l| l.number == c.number) {
            continue;
        }
        out.push(c.clone());
    }
    out
}

#[cfg(test)]
mod tests {
    #[test]
    fn a_chapter_after_six_weeks_says_it_is_back() {
        let day = 86_400_000;
        assert_eq!(super::back_after(day, day + 41 * day), None);
        assert_eq!(super::back_after(day, day + 63 * day), Some(9));
        assert_eq!(super::back_after(0, 100 * day), None, "no date: no claim");
    }

    use super::*;

    #[test]
    fn titles_compare_across_sources() {
        assert_eq!(norm_title("The Greatest Estate Developer"), "greatest estate developer");
        assert_eq!(norm_title("Swordmaster’s Youngest Son"), "swordmasters youngest son");
        assert_eq!(norm_title("Ash & Ivory!!"), "ash and ivory");
        assert!(same_work("Junk to King: I Am A Scavenger", "Junk to King"));
        assert!(same_work("Swordmaster's Youngest Son", "Swordmaster’s Youngest Son"));
        assert!(same_work("The Greatest Estate Developer", "Greatest Estate Developer"));
        assert!(!same_work("Solo Leveling", "Solo Leveling: Ragnarok"), "a one-word main title is too weak to match on");
        assert!(!same_work("Nano Machine", "Murim Login"));
        assert!(same_work("I Became the King By Scavenging", "Became the King by Scavenging"));
        assert!(!same_work("The King of the Tower", "The Tower of the King's Daughter"));
        assert!(!same_work("", "Anything"));
        assert!(!same_work("Tower of God", "Tower of God: Urek Mazino Side Story"), "a spin-off is another work");
        assert!(!same_work("Tower of God: Side Story", "Tower of God"));
        assert!(!same_work("Junk to King: Season Two", "Junk to King: I Am A Scavenger"), "two subtitles, two works");
        assert!(same_work("Junk to King: I Am A Scavenger", "Junk to King (I Am A Scavenger)"));
    }

    #[test]
    fn gaps_are_runs_of_missing_whole_numbers() {
        let mut n: Vec<f64> = (1..=22).map(f64::from).collect();
        n.extend((45..=54).map(f64::from));
        n.push(12.5);
        assert_eq!(gaps(&n), vec![Gap { from: 23.0, to: 44.0 }]);
        assert_eq!(gaps(&[0.0, 1.0, 2.0, 3.0]), vec![]);
        assert_eq!(gaps(&[2.0, 4.0]), vec![Gap { from: 1.0, to: 1.0 }, Gap { from: 3.0, to: 3.0 }]);
        assert_eq!(gaps(&[]), vec![]);
        assert_eq!(gaps(&[1.0, 2.0, 20241105.0]), vec![Gap { from: 3.0, to: 20241104.0 }], "a misread number is one gap, found at once");
    }

    #[test]
    fn one_copy_per_chapter_from_the_main_group() {
        let c = |id, number, group: &str, at| Copy { id, number, group: Some(group.into()), uploaded_at: at };
        let all = vec![
            c(1, 1.0, "Vortex", 10),
            c(2, 1.0, "Drake", 20),
            c(3, 2.0, "Vortex", 11),
            c(4, 2.0, "Drake", 21),
            c(5, 3.0, "Drake", 22),
            c(6, 4.0, "Manhuaga", 30),
            Copy { id: 7, number: -1.0, group: None, uploaded_at: 0 },
        ];
        let ids: Vec<i64> = pick_copies(&all).iter().map(|c| c.id).collect();
        assert_eq!(ids, vec![2, 4, 5, 6]);
    }
}


/// A chapter that arrived for a series in your space (`GET /v1/updates`), newest first.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Update {
    pub series: i64,
    pub title: String,
    pub chapter: i64,
    pub number: f64,
    pub name: String,
    /// When the server first saw it (ms since the epoch).
    pub at: i64,
    pub read: bool,
    pub bell: bool,
}

/// `POST /v1/chapters/{id}/read`: read or unread (every copy of that chapter number).
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq)]
pub struct ChapterRead {
    pub read: bool,
}

/// `POST /v1/series/{id}/shelf`; None clears the choice.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct ShelfSet {
    pub shelf: Option<String>,
}

/// `POST /v1/series/{id}/repin`: read this series from this Suwayomi manga instead (a wrong
/// match fixed by hand); your place is carried across by chapter number.
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq)]
pub struct Repin {
    pub manga_id: i64,
}

/// One offer for "Wrong series?" (`GET /v1/series/{id}/alternatives`): a work found on a source,
/// with how many chapters it has, so the right one is easy to tell.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Alternative {
    pub manga_id: i64,
    pub title: String,
    pub source: String,
    pub chapters: u32,
    pub latest: Option<f64>,
    /// It is the series' current copy.
    pub current: bool,
}

/// A source's health (`GET /v1/health`).
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct SourceHealth {
    pub name: String,
    pub ok: bool,
    /// When it last answered (ms since the epoch), 0 if never.
    pub last_ok_at: i64,
    pub last_error: Option<String>,
    /// The last error was a Cloudflare check that could not be passed.
    pub blocked: bool,
}

/// A source in the order you prefer them, and whether it is on (`POST /v1/sources`, the whole
/// list; features.md #3). A source turned off is neither searched nor compared: series on it stay
/// until it fails.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct SourcePref {
    pub name: String,
    pub on: bool,
}

/// `GET /v1/sources`: your sources in your order, then the others installed. `installed` false:
/// one you listed that the extension list lacks.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct SourceRow {
    pub name: String,
    pub on: bool,
    pub installed: bool,
}

/// `POST /v1/series/{id}/webtoon`: chapters up to this number were read on Webtoon (bought there):
/// they count as read here, now and when another source brings them (features.md #8).
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq)]
pub struct WebtoonRead {
    pub upto: f64,
}

/// `POST /v1/sources/add`: a source from the extension list (`GET /v1/sources/catalog`).
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct SourceAdd {
    pub name: String,
}

/// `POST /v1/settings/anilist`: an AniList access token (None removes it).
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct AnilistToken {
    pub token: Option<String>,
}

// Round 3 (2026-11-23). New types only: `Series` and `Chapter` are built field by field in
// leaf-server (`autopilot.rs`) and in the phone app's tests, so a new field there breaks both
// builds. The server sends these extra fields in the same JSON (serde ignores what a struct
// lacks), and the phone reads them beside the structs (leaf-app's `net::Extras`):
//
// - every `Series` (`/v1/library`, `/v1/series/{id}`): `"paid": PaidAhead | null`;
// - every `Chapter` (`/v1/series/{id}`): `"thumb": bool`, a picture at `/v1/chapters/{id}/thumb`;
// - every `SourceHealth` (`/v1/health`): `"paused_until": ms` (0 when not paused) and
//   `"requests_today": {"fore": n, "back": n}`.

/// Newer episodes on Webtoons.com than any of your sources has (`Series.paid`), with a link that
/// opens the Webtoon app or site: the ones its app sells ahead, and free ones (a hiatus notice is
/// one) up to `free_to`. Leaf never fetches a paid episode.
#[derive(Serialize, Deserialize, Clone, Debug, Default, PartialEq)]
pub struct PaidAhead {
    pub from: f64,
    pub to: f64,
    pub url: String,
    /// The newest of them that is free to read there; None when all are sold.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub free_to: Option<f64>,
    /// What Webtoon calls `free_to`: "Ep. 59 - The Gate", "Hiatus Notice".
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub name: Option<String>,
}

/// Whether an episode's name says the series is pausing: "Hiatus Notice", "Season 2 Break". Not
/// one that says it is back.
pub fn hiatus_notice(name: &str) -> bool {
    let n = name.to_lowercase();
    let pausing = ["hiatus", "season break", "on break"].iter().any(|w| n.contains(w)) || (n.contains("season") && n.ends_with(" break"));
    let back = ["return", "back from", "end of hiatus", "hiatus over", "hiatus is over"].iter().any(|w| n.contains(w));
    pausing && !back
}

/// A series recommended from AniList, carried by at least one of your sources (`hits`, to add
/// it with `POST /v1/follow`).
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Rec {
    pub anilist_id: i64,
    pub title: String,
    /// Why, in words: "More like Nano Machine", "3 of yours point here".
    pub reason: String,
    #[serde(default)]
    pub genres: Vec<String>,
    pub chapters: Option<u32>,
    /// "ongoing", "completed", "hiatus", "cancelled" or "unknown", as `Series::status`.
    pub status: String,
    #[serde(default)]
    pub hits: Vec<Hit>,
    /// Its cover on this server: `/v1/recs/cover/{anilist_id}`.
    pub cover: String,
    /// Already in your space, as this series (only `/v1/series/{id}/also` lists those).
    #[serde(default)]
    pub in_space: Option<i64>,
    /// AniList's description, in plain words: shown while the page itself is asked for.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub description: Option<String>,
}

/// "Because you read X", or "Because you finished X" when `finished`.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Because {
    pub series: i64,
    pub title: String,
    pub recs: Vec<Rec>,
    /// The series is finished and read to its end.
    #[serde(default)]
    pub finished: bool,
}

/// A series with no new chapter for this long is on a break (and a chapter after one says it is
/// back): six weeks.
pub const BREAK_MS: i64 = 42 * 86_400_000;

/// The weeks a new chapter (uploaded at `new_at`) came after the one before it (`prev_at`), when
/// that is a break ([`BREAK_MS`]); None when either time is unknown (0).
pub fn back_after(prev_at: i64, new_at: i64) -> Option<u32> {
    (prev_at > 0 && new_at > 0 && new_at - prev_at >= BREAK_MS).then(|| ((new_at - prev_at) / (7 * 86_400_000)) as u32)
}

/// A chapter read, as Wrapped counts it (`GET /v1/history?since=`): its series, its number and
/// when it was last read (ms).
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq)]
pub struct HistoryRead {
    pub series: i64,
    pub number: f64,
    pub at: i64,
}

/// Your own rating of a series (`POST /v1/series/{id}/rating`): 1 to 5 stars, or none.
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq)]
pub struct Stars {
    pub stars: Option<u8>,
}

/// The room the server's chapters may take (`POST /v1/settings/disk`), in GB; none is no limit.
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq)]
pub struct DiskCap {
    pub cap_gb: Option<u32>,
}

/// Popular titles with one of the tags you read most.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Collection {
    pub tag: String,
    pub recs: Vec<Rec>,
}

/// `GET /v1/recs`: made once a day on the server; `made_at` 0 when not made yet.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq, Default)]
pub struct Recs {
    #[serde(default)]
    pub top: Vec<Rec>,
    #[serde(default)]
    pub because: Vec<Because>,
    #[serde(default)]
    pub collections: Vec<Collection>,
    /// A finished series with high scores, to read in one go.
    #[serde(default)]
    pub binge: Option<Rec>,
    /// What is popular on AniList this week that your sources carry (Search's "Popular now").
    #[serde(default)]
    pub popular: Vec<Rec>,
    #[serde(default)]
    pub made_at: i64,
}

/// `POST /v1/recs/tags`: fewer recommendations with this tag (`less`), or as before.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct RecTag {
    pub tag: String,
    pub less: bool,
}

/// `POST` / `DELETE /v1/downloads`: chapters to download on the server, or to remove.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct DownloadIds {
    pub ids: Vec<i64>,
}

/// `POST /v1/series/{id}/download`: the chapters numbered `from` to `to`, or every unread one.
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq, Default)]
pub struct SeriesDownload {
    #[serde(default)]
    pub from: Option<f64>,
    #[serde(default)]
    pub to: Option<f64>,
    #[serde(default)]
    pub unread: bool,
}

/// `GET /v1/app/latest`: the newest phone app the server holds (`GET /v1/app/apk`).
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct AppLatest {
    pub build: u32,
    pub version: String,
    pub size: u64,
    pub sha256: String,
    pub made_at: i64,
}

/// `POST` / `DELETE /v1/pages/hide`: a page the owner hid by hand ("Hide this page and ones like
/// it"), or that hiding undone; `all` on a DELETE forgets every page hidden.
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq, Default)]
pub struct PageHide {
    #[serde(default)]
    pub chapter: i64,
    #[serde(default)]
    pub page: u32,
    #[serde(default)]
    pub all: bool,
}

/// `GET /v1/pages/hidden`: how many pages the owner hid by hand.
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq, Default)]
pub struct HiddenPages {
    #[serde(default)]
    pub count: u32,
}

/// `GET /v1/search/sources`: the broad sources a search asks first (one request each, so the
/// phone shows each one's results as they come), and how many sources there are in all.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq, Default)]
pub struct SearchSources {
    #[serde(default)]
    pub broad: Vec<String>,
    #[serde(default)]
    pub all: u32,
}

/// The edit distance between two words (Levenshtein, over characters): letters added, taken
/// away or changed to turn one into the other.
pub fn edit_distance(a: &str, b: &str) -> usize {
    let (a, b): (Vec<char>, Vec<char>) = (a.chars().collect(), b.chars().collect());
    let mut row: Vec<usize> = (0..=b.len()).collect();
    for (i, ca) in a.iter().enumerate() {
        let mut diag = row[0];
        row[0] = i + 1;
        for (j, cb) in b.iter().enumerate() {
            let next = (diag + usize::from(ca != cb)).min(row[j] + 1).min(row[j + 1] + 1);
            diag = row[j + 1];
            row[j + 1] = next;
        }
    }
    row[b.len()]
}

/// A word of a search found in a title's words, typos allowed: inside the title, the start of one
/// of its words, or within one letter of one (for words of three to five letters) or two (longer).
/// Words of one or two letters must be there as typed.
pub fn word_in_title(word: &str, title_words: &[&str], title: &str) -> bool {
    if title.contains(word) {
        return true;
    }
    let n = word.chars().count();
    let k = match n {
        0..=2 => return false,
        3..=5 => 1,
        _ => 2,
    };
    title_words.iter().any(|t| t.starts_with(word) || edit_distance(word, t) <= k)
}

/// A search's words found in a title: every word of the query in the title, typos allowed
/// ([`word_in_title`], both normalised, [`norm_title`]), or the two naming the same work
/// ([`same_work`]). What a source answers beyond that ("Solo Leveling" bringing back every title
/// with "level" in its synopsis) is not shown.
pub fn title_has_words(title: &str, query: &str) -> bool {
    let (t, q) = (norm_title(title), norm_title(query));
    if q.is_empty() || t.is_empty() {
        return false;
    }
    let words: Vec<&str> = t.split(' ').collect();
    q.split(' ').all(|w| word_in_title(w, &words, &t)) || same_work(title, query)
}

#[cfg(test)]
mod search_tests {
    use super::title_has_words;

    #[test]
    fn a_result_keeps_every_word_of_the_search() {
        assert!(title_has_words("Solo Leveling", "solo leveling"));
        assert!(title_has_words("Solo Leveling: Ragnarok", "solo lev"), "a word typed part way");
        assert!(title_has_words("The Greatest Estate Developer", "estate developer"));
        assert!(title_has_words("Omniscient Reader’s Viewpoint", "omniscient readers"));
        assert!(!title_has_words("Leveling With the Gods", "solo leveling"), "one word missing");
        assert!(!title_has_words("Return of the Mount Hua Sect", "solo"));
        assert!(title_has_words("I Became the King by Scavenging", "Became the King by Scavenging"));
        assert!(!title_has_words("", "solo"));
        assert!(!title_has_words("Solo Leveling", "  "));
    }

    #[test]
    fn a_typo_or_two_still_finds_the_title() {
        assert!(title_has_words("Solo Leveling", "solo levleing"), "two letters swapped in a long word");
        assert!(title_has_words("Nano Machine", "nano machin"), "typed part way");
        assert!(title_has_words("Nano Machine", "nanp machine"), "one wrong in a short word");
        assert!(title_has_words("The Awakening Contract", "awakenng contract"));
        assert!(!title_has_words("The Awakening Contract", "aweking contract"), "three letters off: that is for Did you mean");
        assert!(!title_has_words("Nano Machine", "nnao mechanic"));
        assert!(title_has_words("Tower of God", "tower of good"), "one letter off in a short word");
        assert!(!title_has_words("Tower of God", "tower of gaad"), "but not two");
        assert!(title_has_words("Tower of God", "tower of gods"));
        assert!(!title_has_words("Tower of God", "tower on god"), "two-letter words exactly");
        assert_eq!(super::edit_distance("aweking", "awakening"), 3);
        assert_eq!(super::edit_distance("", "abc"), 3);
        assert_eq!(super::edit_distance("kitten", "sitting"), 3);
    }
}

/// A file of the phone's backup kept on the server (`/v1/phone/files`): its kind (`shelf`,
/// `books`, `covers`), name, size in bytes and when it was kept (ms since the epoch).
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct PhoneFile {
    pub kind: String,
    pub name: String,
    pub size: u64,
    pub at_ms: i64,
}

/// `POST /v1/series/{id}/merge`: this series (`other`) is the same work; it goes, and its copies,
/// bell, shelf and progress become the series' in the path.
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq)]
pub struct Merge {
    pub other: i64,
}

/// A list of your own (the owner, 2026-11-26: "a wait list for the next series"): a name, the
/// series on it in your order, and whether Home shows it as a rail. `GET /v1/lists` answers every
/// list; `POST /v1/lists` keeps the whole set sent, [`tidy_lists`] first, and answers it.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq, Default)]
pub struct List {
    pub id: i64,
    pub name: String,
    #[serde(default)]
    pub series: Vec<i64>,
    #[serde(default)]
    pub home: bool,
    /// When it was made (ms).
    #[serde(default)]
    pub made_at: i64,
    /// What keeps it: you alone, or a rule too ([`ListKind`]).
    #[serde(default, skip_serializing_if = "ListKind::is_plain")]
    pub kind: ListKind,
    /// What a list that lets series go knew of each when it came on ([`settle_lists`]).
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub marks: Vec<ListMark>,
}

/// The kinds of list (the owner, 2026-12-10: "a next up where when you read a chapter or two it
/// gets removed from that list since it was picked up"). The first three hold what you put on
/// them; the last two hold nothing and are worked out from the library each time
/// ([`list_series`]).
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq, Eq, Default)]
#[serde(rename_all = "snake_case")]
pub enum ListKind {
    /// Yours alone: a series stays until you take it off.
    #[default]
    Plain,
    /// A queue of what to read next: a series leaves once you have picked it up,
    /// [`NEXT_UP_READS`] chapters read since it came on.
    NextUp,
    /// What you are catching up on: a series leaves once you are caught up, having been behind
    /// while on the list (one put on caught up waits for its next chapters).
    CatchUp,
    /// Fills itself: series you are within [`ALMOST_DONE_LEFT`] chapters of caught up on.
    AlmostDone,
    /// Fills itself: series in your library you never opened.
    Unstarted,
    /// A kind a newer build made: kept as a plain list here rather than losing every list.
    #[serde(other)]
    Unknown,
}

impl ListKind {
    pub fn is_plain(&self) -> bool {
        *self == ListKind::Plain
    }

    /// Worked out from the library: nothing is put on it or taken off by hand.
    pub fn fills_itself(self) -> bool {
        matches!(self, ListKind::AlmostDone | ListKind::Unstarted)
    }
}

/// What a list knew of a series when it came on.
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq, Default)]
pub struct ListMark {
    pub series: i64,
    /// Chapters of it read then.
    #[serde(default)]
    pub read: u32,
    /// When (ms).
    #[serde(default)]
    pub at: i64,
    /// Catching up: it has had chapters to read while on the list.
    #[serde(default)]
    pub behind: bool,
}

/// A series leaves a Next up list once this many chapters were read since it came on: one may be
/// a look, two is picking it up.
pub const NEXT_UP_READS: u32 = 2;
/// "Almost caught up" is this many chapters left, or fewer.
pub const ALMOST_DONE_LEFT: u32 = 5;

/// Chapters of `s` read, as the library counts them.
fn read_count(s: &Series) -> u32 {
    s.chapters.saturating_sub(s.unread)
}

/// Nothing newer than what was read: caught up (unread chapters numbered below the furthest read
/// are progress that came from elsewhere, not chapters to read).
pub fn caught_up(s: &Series) -> bool {
    s.read_upto.is_some_and(|upto| s.unread == 0 || s.latest.is_none_or(|l| l <= upto))
}

/// How many chapters are left after the furthest read, as the library alone can tell.
fn left_to_read(s: &Series) -> u32 {
    let Some(upto) = s.read_upto else { return s.unread };
    let by_number = s.latest.map_or(0.0, |l| (l - upto.floor()).max(0.0).ceil()) as u32;
    by_number.min(s.unread)
}

fn set_aside(s: &Series) -> bool {
    matches!(s.shelf.as_deref(), Some("hold" | "dropped" | "done"))
}

/// The series on a list, in its order, of those in the library: what was put on it, or for a list
/// that fills itself what the library says now. Almost caught up: fewest chapters left first,
/// then read last. Not started: added last first.
pub fn list_series(l: &List, library: &[Series]) -> Vec<i64> {
    match l.kind {
        ListKind::AlmostDone => {
            let mut on: Vec<(&Series, u32)> = library.iter().filter(|s| s.read_upto.is_some() && !caught_up(s) && !set_aside(s)).map(|s| (s, left_to_read(s))).filter(|(_, n)| (1..=ALMOST_DONE_LEFT).contains(n)).collect();
            on.sort_by_key(|(s, n)| (*n, std::cmp::Reverse(s.last_read_at), s.id));
            on.into_iter().map(|(s, _)| s.id).collect()
        }
        ListKind::Unstarted => {
            let mut on: Vec<&Series> = library.iter().filter(|s| s.read_upto.is_none() && s.last_read_at == 0 && s.chapters > 0 && !set_aside(s)).collect();
            on.sort_by_key(|s| (std::cmp::Reverse(s.added_at), s.id));
            on.into_iter().map(|s| s.id).collect()
        }
        _ => l.series.iter().copied().filter(|id| library.iter().any(|s| s.id == *id)).collect(),
    }
}

/// A series a list let go of ([`settle_lists`]).
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct ListLeft {
    pub list: i64,
    pub series: i64,
}

/// The lists as their rules leave them, given the library now (times in ms), and what left.
///
/// - Next up: a series new to the list is marked with the chapters read then; it leaves once
///   [`NEXT_UP_READS`] more are read *and* it was read since (so chapters that only came in
///   marked read, a source changed or progress brought from elsewhere, take nothing off).
/// - Catching up: a series leaves once caught up, if it had chapters to read while on the list.
///
/// A series the library does not hold is left alone (the copy may be an old one). Nothing
/// changes for other kinds. Equal to its input when there is nothing to do.
pub fn settle_lists(lists: &[List], library: &[Series], now_ms: i64) -> (Vec<List>, Vec<ListLeft>) {
    let mut out = lists.to_vec();
    let mut left = Vec::new();
    for l in &mut out {
        if !matches!(l.kind, ListKind::NextUp | ListKind::CatchUp) {
            continue;
        }
        let mut gone = Vec::new();
        for id in &l.series {
            let Some(s) = library.iter().find(|s| s.id == *id) else { continue };
            let mark = match l.marks.iter_mut().find(|m| m.series == *id) {
                Some(m) => m,
                None => {
                    l.marks.push(ListMark { series: *id, read: read_count(s), at: now_ms, behind: false });
                    l.marks.last_mut().expect("just pushed")
                }
            };
            let leaves = match l.kind {
                ListKind::NextUp => read_count(s) >= mark.read + NEXT_UP_READS && s.last_read_at > mark.at,
                _ => {
                    let done = caught_up(s);
                    mark.behind |= !done && s.chapters > 0;
                    done && mark.behind
                }
            };
            if leaves {
                gone.push(*id);
            }
        }
        l.series.retain(|id| !gone.contains(id));
        l.marks.retain(|m| !gone.contains(&m.series));
        left.extend(gone.into_iter().map(|series| ListLeft { list: l.id, series }));
    }
    (out, left)
}

/// A list's name is cut to this many characters.
pub const LIST_NAME_MAX: usize = 60;
/// At most this many lists.
pub const LISTS_MAX: usize = 100;
/// At most this many series on a list.
pub const LIST_SERIES_MAX: usize = 500;

/// Lists as they are kept: names trimmed and cut to [`LIST_NAME_MAX`] (one with none is "List"),
/// a series once per list (where it first was), at most [`LIST_SERIES_MAX`] each and
/// [`LISTS_MAX`] in all, every list with an id of its own above 0, and no series or marks kept
/// by a kind that reads none.
pub fn tidy_lists(lists: Vec<List>) -> Vec<List> {
    let mut out: Vec<List> = Vec::new();
    let mut next = lists.iter().map(|l| l.id).max().unwrap_or(0).max(0) + 1;
    for mut l in lists.into_iter().take(LISTS_MAX) {
        let name: String = l.name.split_whitespace().collect::<Vec<_>>().join(" ").chars().take(LIST_NAME_MAX).collect();
        l.name = if name.is_empty() { "List".into() } else { name };
        let mut seen = std::collections::HashSet::new();
        l.series.retain(|s| *s > 0 && seen.insert(*s));
        l.series.truncate(LIST_SERIES_MAX);
        // A list that fills itself keeps no series; marks are kept only by the kinds that read
        // them, one for each series still on the list.
        if l.kind.fills_itself() {
            l.series.clear();
        }
        if matches!(l.kind, ListKind::NextUp | ListKind::CatchUp) {
            let mut marked = std::collections::HashSet::new();
            l.marks.retain(|m| l.series.contains(&m.series) && marked.insert(m.series));
        } else {
            l.marks.clear();
        }
        if l.id <= 0 || out.iter().any(|o| o.id == l.id) {
            l.id = next;
            next += 1;
        }
        out.push(l);
    }
    out
}

#[cfg(test)]
mod list_tests {
    use super::*;

    #[test]
    fn lists_are_kept_tidy() {
        let l = |id: i64, name: &str, series: Vec<i64>| List { id, name: name.into(), series, ..Default::default() };
        let got = tidy_lists(vec![l(3, "  Wait   list ", vec![5, 7, 5, -2]), l(3, "", vec![]), l(0, &"x".repeat(80), vec![1])]);
        assert_eq!(got[0].name, "Wait list");
        assert_eq!(got[0].series, vec![5, 7], "once each, real ids only");
        assert_eq!((got[1].id, got[1].name.as_str()), (4, "List"), "a second id 3 gets one of its own");
        assert_eq!((got[2].id, got[2].name.chars().count()), (5, LIST_NAME_MAX));
    }

    fn series(id: i64, chapters: u32, read: u32) -> Series {
        Series {
            id,
            title: format!("S{id}"),
            author: None,
            source: String::new(),
            status: "ongoing".into(),
            chapters,
            read_upto: (read > 0).then_some(read as f64),
            unread: chapters - read,
            latest: (chapters > 0).then_some(chapters as f64),
            gaps: Vec::new(),
            updated_at: 0,
            note: None,
            bell: false,
            added_at: id,
            last_read_at: 0,
            shelf: None,
        }
    }

    fn list(kind: ListKind, series: Vec<i64>) -> List {
        List { id: 1, name: "L".into(), series, kind, ..Default::default() }
    }

    #[test]
    fn next_up_lets_a_series_go_once_it_is_picked_up() {
        let lists = vec![list(ListKind::NextUp, vec![1, 2, 3])];
        // Put on at 1000: each is marked with what was read then, and nothing leaves.
        let lib = vec![series(1, 50, 0), series(2, 80, 30), series(3, 20, 0)];
        let (marked, left) = settle_lists(&lists, &lib, 1000);
        assert!(left.is_empty());
        assert_eq!(marked[0].marks.iter().map(|m| (m.series, m.read, m.at)).collect::<Vec<_>>(), vec![(1, 0, 1000), (2, 30, 1000), (3, 0, 1000)]);
        assert_eq!(settle_lists(&marked, &lib, 2000).0, marked, "settled: nothing more to do");
        // One chapter of 1 is a look; two of 2 is picking it up.
        let mut lib = vec![series(1, 50, 1), series(2, 80, 32), series(3, 20, 0)];
        lib[0].last_read_at = 5000;
        lib[1].last_read_at = 5000;
        let (after, left) = settle_lists(&marked, &lib, 6000);
        assert_eq!(left, vec![ListLeft { list: 1, series: 2 }]);
        assert_eq!(after[0].series, vec![1, 3]);
        assert!(after[0].marks.iter().all(|m| m.series != 2), "its mark goes with it");
        // Chapters that only came in marked read (never read since it came on) take nothing off.
        let lib = vec![series(1, 50, 40), series(3, 20, 0)];
        assert!(settle_lists(&after, &lib, 7000).1.is_empty());
        // A series the library does not hold stays.
        assert_eq!(settle_lists(&after, &[], 7000).0, after);
    }

    #[test]
    fn catching_up_lets_a_series_go_once_caught_up_after_being_behind() {
        let lists = vec![list(ListKind::CatchUp, vec![1, 2])];
        // 1 is behind, 2 is caught up already: it waits for its next chapter.
        let lib = vec![series(1, 50, 10), series(2, 30, 30)];
        let (a, left) = settle_lists(&lists, &lib, 1000);
        assert!(left.is_empty());
        assert_eq!(a[0].marks.iter().map(|m| m.behind).collect::<Vec<_>>(), vec![true, false]);
        // 1 caught up: gone. 2 got a chapter: behind now, and stays.
        let lib = vec![series(1, 50, 50), series(2, 31, 30)];
        let (b, left) = settle_lists(&a, &lib, 2000);
        assert_eq!((b[0].series.clone(), left), (vec![2], vec![ListLeft { list: 1, series: 1 }]));
        let (c, left) = settle_lists(&b, &[series(2, 31, 31)], 3000);
        assert_eq!((c[0].series.len(), left.len()), (0, 1));
        // Unread chapters below the furthest read are not chapters to catch up on.
        let mut holes = series(4, 50, 50);
        holes.unread = 12;
        assert!(caught_up(&holes));
    }

    #[test]
    fn two_kinds_fill_themselves_from_the_library() {
        let mut lib = vec![series(1, 50, 48), series(2, 50, 10), series(3, 50, 49), series(4, 20, 0), series(5, 30, 0), series(6, 9, 9), series(7, 40, 38)];
        lib[6].shelf = Some("dropped".into());
        lib[4].shelf = Some("hold".into());
        // Within five chapters, fewest left first; not the caught-up one, nor the dropped one.
        assert_eq!(list_series(&list(ListKind::AlmostDone, vec![]), &lib), vec![3, 1]);
        // Never opened, added last first; not the one on hold.
        lib.push(series(8, 12, 0));
        assert_eq!(list_series(&list(ListKind::Unstarted, vec![]), &lib), vec![8, 4]);
        // A list you fill: your order, of what the library holds.
        assert_eq!(list_series(&list(ListKind::NextUp, vec![5, 99, 2]), &lib), vec![5, 2]);
        // They keep no series of their own, and only Next up and Catching up keep marks.
        let mut l = list(ListKind::Unstarted, vec![4]);
        l.marks.push(ListMark { series: 4, ..Default::default() });
        let t = tidy_lists(vec![l]);
        assert!(t[0].series.is_empty() && t[0].marks.is_empty());
        let mut l = list(ListKind::NextUp, vec![4]);
        l.marks = vec![ListMark { series: 4, read: 1, at: 2, behind: false }, ListMark { series: 9, ..Default::default() }];
        assert_eq!(tidy_lists(vec![l])[0].marks.len(), 1, "only for series on it");
    }
}

// Novels (2026-12-07). A web novel sits on its comic's page: its chapters beside the comic's, read
// as a book is. The server fetches the text from a novel site once and keeps it for good.
//
// Every `Series` (`/v1/library`, `/v1/series/{id}`) carries `"novel": NovelBrief | null` beside
// its struct, as `paid` is.

/// A novel a search found (`GET /v1/novels/search?q=`).
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct NovelHit {
    pub title: String,
    #[serde(default)]
    pub author: Option<String>,
    /// Its page at the source, as `POST /v1/series/{id}/novel` takes it.
    pub url: String,
    /// The newest chapter's name, as the source lists it ("Chapter 529: The End").
    #[serde(default)]
    pub latest: Option<String>,
    /// The series in your space it is the novel of (the same work by its title or another of its
    /// names), if there is one.
    #[serde(default)]
    pub series: Option<i64>,
    /// That series has this novel already.
    #[serde(default)]
    pub attached: bool,
}

/// `POST /v1/series/{id}/novel`: this novel ([`NovelHit::url`]) is the series'.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct NovelAttach {
    pub url: String,
}

/// What a series says of its novel in the library: how long it is and how far you are.
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq, Default)]
pub struct NovelBrief {
    pub chapters: u32,
    pub read: u32,
}

#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct NovelChapter {
    /// Its place in the novel, from 0.
    pub n: u32,
    /// A name of its own that stays when the list changes: the phone keeps its text under it.
    pub key: String,
    pub name: String,
    pub read: bool,
    /// The server holds its text (asking for it reaches no site).
    pub kept: bool,
}

/// Where you are in a novel: the chapter, then the paragraph and the byte in it, as a book's place.
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq, Default)]
pub struct NovelPlace {
    pub chapter: u32,
    #[serde(default)]
    pub block: u32,
    #[serde(default)]
    pub byte: u32,
    /// When it was kept (ms since the epoch): the newer of the phone's and the server's wins.
    #[serde(default)]
    pub at: i64,
}

/// `GET /v1/series/{id}/novel`: a series' novel, oldest chapter first.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct NovelDetail {
    pub series: i64,
    pub title: String,
    #[serde(default)]
    pub author: Option<String>,
    /// "completed", "ongoing" or "unknown".
    pub status: String,
    pub chapters: Vec<NovelChapter>,
    #[serde(default)]
    pub place: Option<NovelPlace>,
}

/// `GET /v1/series/{id}/novel/chapters/{n}`: a chapter's text, a paragraph each.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct NovelText {
    pub n: u32,
    pub key: String,
    pub name: String,
    pub paras: Vec<String>,
}

/// `POST /v1/series/{id}/novel/progress`: where you are now, and chapters read (or unread) since.
#[derive(Serialize, Deserialize, Clone, Debug, PartialEq, Default)]
pub struct NovelProgress {
    #[serde(default)]
    pub place: Option<NovelPlace>,
    #[serde(default)]
    pub read: Vec<u32>,
    #[serde(default)]
    pub unread: Vec<u32>,
}

/// `POST /v1/series/{id}/novel/keep`: chapters the server should fetch in its own time, so the
/// phone can save them: every unread one (`all`), or those numbered `from` to `to`.
#[derive(Serialize, Deserialize, Clone, Copy, Debug, PartialEq, Default)]
pub struct NovelKeep {
    #[serde(default)]
    pub all: bool,
    #[serde(default)]
    pub from: Option<u32>,
    #[serde(default)]
    pub to: Option<u32>,
}

/// A novel chapter's name as a row shows it: the site's own counter in front of it dropped
/// ("c-1: Prologue: Start" → "Prologue: Start"), "Chapter 12: The Title" kept as it is.
pub fn novel_chapter_name(raw: &str) -> String {
    let s = raw.split_whitespace().collect::<Vec<_>>().join(" ");
    if let Some((head, rest)) = s.split_once(':') {
        let h = head.trim().to_ascii_lowercase();
        let counter = h.strip_prefix("c-").or_else(|| h.strip_prefix("c")).is_some_and(|d| !d.is_empty() && d.chars().all(|c| c.is_ascii_digit()));
        if counter && !rest.trim().is_empty() {
            return rest.trim().to_string();
        }
    }
    s
}

/// The novel chapters to hold ready after the place: the next `ahead` unread ones from `from`
/// on, by their place in the list. The server fetches these in its own time, the phone saves them.
pub fn novel_ahead(chapters: &[NovelChapter], from: u32, ahead: usize) -> Vec<u32> {
    chapters.iter().filter(|c| c.n >= from && !c.read).take(ahead).map(|c| c.n).collect()
}

/// Where reading goes on in a novel: the kept place's chapter when there is one, else the first
/// unread chapter after the last one read, else the first chapter.
pub fn novel_resume(d: &NovelDetail) -> u32 {
    if let Some(p) = d.place
        && (p.chapter as usize) < d.chapters.len()
    {
        return p.chapter;
    }
    let last_read = d.chapters.iter().rposition(|c| c.read);
    match last_read {
        Some(i) if i + 1 < d.chapters.len() => (i + 1) as u32,
        Some(i) => i as u32,
        None => 0,
    }
}

#[cfg(test)]
mod novel_tests {
    use super::*;

    fn ch(n: u32, read: bool) -> NovelChapter {
        NovelChapter { n, key: format!("c{n}"), name: format!("Chapter {n}"), read, kept: false }
    }

    #[test]
    fn a_chapter_name_loses_only_the_sites_counter() {
        assert_eq!(novel_chapter_name("c-1: Prologue: Start"), "Prologue: Start");
        assert_eq!(novel_chapter_name("Chapter 12:  The Title"), "Chapter 12: The Title");
        assert_eq!(novel_chapter_name("c12:"), "c12:");
        assert_eq!(novel_chapter_name("Chapter 3"), "Chapter 3");
        assert_eq!(novel_chapter_name("Cat: A Story"), "Cat: A Story");
    }

    #[test]
    fn the_chapters_ahead_are_the_next_unread_ones() {
        let list: Vec<NovelChapter> = (0..10).map(|n| ch(n, n < 3 || n == 5)).collect();
        assert_eq!(novel_ahead(&list, 3, 3), vec![3, 4, 6]);
        assert_eq!(novel_ahead(&list, 8, 5), vec![8, 9], "no more than there are");
        assert_eq!(novel_ahead(&list, 0, 0), Vec::<u32>::new());
    }

    #[test]
    fn reading_goes_on_where_it_stopped() {
        let mut d = NovelDetail { series: 1, title: "T".into(), author: None, status: "completed".into(), chapters: (0..5).map(|n| ch(n, n < 2)).collect(), place: None };
        assert_eq!(novel_resume(&d), 2, "after the last one read");
        d.place = Some(NovelPlace { chapter: 1, block: 4, byte: 0, at: 9 });
        assert_eq!(novel_resume(&d), 1, "the kept place wins");
        d.place = Some(NovelPlace { chapter: 40, ..Default::default() });
        assert_eq!(novel_resume(&d), 2, "a place past the list is not one");
        d.place = None;
        for c in &mut d.chapters {
            c.read = true;
        }
        assert_eq!(novel_resume(&d), 4, "all read: the last");
        d.chapters.clear();
        assert_eq!(novel_resume(&d), 0);
    }
}

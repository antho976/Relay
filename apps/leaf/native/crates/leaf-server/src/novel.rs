//! Web novels (2026-12-07). A comic's novel sits on the comic's page: its chapters beside the
//! comic's, read as a book is. The owner asked for it for a story whose novel is finished while
//! its comic is on a break.
//!
//! Suwayomi's extensions are for pictures, so leaf-server reads the one novel site itself
//! ([`SOURCE`]), as it reads Webtoon's list pages: plain pages, a browser's User-Agent, and every
//! request through the source's budget (`Ctx::ask`), which has a row of its own
//! (`budget::limits_for`). The site answers HTTP/2 and challenges HTTP/1.1 (2026-12-10), so
//! these requests alone go through reqwest ([`fetch`]); the rest of the server keeps ureq.
//!
//! **What the site is asked, in all:** one page for a search (kept 10 minutes), two to add a novel
//! (its page and its whole chapter list in one answer), then one page per chapter, **once for
//! good**: a chapter's text is kept on disk (`<LEAF_DATA>/novels/<series>/<key>.json`) and never
//! asked for again. A finished novel is never listed again; one still coming out is listed once
//! a day.
//!
//! **When:** the chapter being opened goes at once ([`Lane::Fore`]). Everything else waits in the
//! novel's line ([`Ctx::novel_line`], its own thread): the next [`Mem::ahead`] unread chapters
//! after where you are, and the ones the phone asked to save, one every 15 s at most and 400 a
//! day at most. A refusal (429, 403, a Cloudflare check) pauses the line for an hour, doubling, as
//! for any source. A chapter that fails three times waits a day.
//!
//! Nothing here is shown as a source: the phone never names it.

use std::collections::{HashMap, HashSet};
use std::path::PathBuf;
use std::sync::{Condvar, Mutex};
use std::time::Duration;

use leaf_proto::{NovelBrief, NovelChapter, NovelDetail, NovelHit, NovelKeep, NovelPlace, NovelProgress, NovelText};

use crate::autopilot::{Ctx, PAUSED, SEARCH_KEEP_MS, SEARCH_MAX, log, now_ms};
use crate::budget::{Kind, Lane};
use crate::store::{NovelChapterRow, NovelRow};

/// The novel site, as its budget and the store name it.
pub const SOURCE: &str = "NovelFull";
const BASE: &str = "https://novelfull.com";
const DAY: i64 = 86_400_000;
/// A chapter whose fetch failed this many times in a row waits [`DAY`].
const TRIES: u32 = 3;
/// A novel still coming out has its list read again this often.
const RELIST_EVERY: i64 = DAY;
/// The most bytes read of one page.
const PAGE_MAX: u64 = 4 << 20;
/// The most chapters a list may have (a wrong page must not fill the store).
const CHAPTERS_MAX: usize = 20_000;

/// What the novels keep in memory.
pub struct Mem {
    /// Unread chapters after the place kept fetched (`LEAF_NOVEL_AHEAD`).
    pub ahead: usize,
    /// Searches answered lately: the normalised words to (when, what the site listed).
    search: Mutex<HashMap<String, (i64, Vec<Found>)>>,
    /// Wakes the line early (a novel was added, a chapter asked for, the place moved).
    kick: (Mutex<bool>, Condvar),
    /// Chapters being fetched now, so the phone's ask and the line never fetch one twice at once.
    busy: Mutex<HashSet<(i64, u32)>>,
}

impl Default for Mem {
    fn default() -> Mem {
        Mem::new(30)
    }
}

impl Mem {
    pub fn new(ahead: usize) -> Mem {
        Mem { ahead, search: Default::default(), kick: Default::default(), busy: Default::default() }
    }
}

/// A novel as the site's search lists it.
#[derive(Clone, Debug, PartialEq)]
pub struct Found {
    pub title: String,
    pub author: Option<String>,
    pub url: String,
    pub latest: Option<String>,
}

/// What a novel's own page says.
#[derive(Clone, Debug, PartialEq)]
pub struct Info {
    pub title: String,
    pub author: Option<String>,
    pub status: String,
    /// The site's number for it, which its chapter list is asked by.
    pub site_id: String,
}

// Reading the site's pages. No HTML library: the few things read are found by their marks, and a
// page that changed shape reads as "nothing found", never as something else.

/// The text between `open` and the next `close` after it.
fn between<'a>(s: &'a str, open: &str, close: &str) -> Option<&'a str> {
    let a = s.find(open)? + open.len();
    let z = s[a..].find(close)? + a;
    Some(&s[a..z])
}

/// An attribute's value in a tag's text.
fn attr<'a>(tag: &'a str, name: &str) -> Option<&'a str> {
    let mark = format!("{name}=\"");
    between(tag, &mark, "\"")
}

fn entity(name: &str) -> Option<String> {
    let c = match name {
        "amp" => '&',
        "lt" => '<',
        "gt" => '>',
        "quot" => '"',
        "apos" => '\'',
        "nbsp" => ' ',
        "hellip" => '…',
        "mdash" => '—',
        "ndash" => '–',
        "lsquo" => '‘',
        "rsquo" => '’',
        "ldquo" => '“',
        "rdquo" => '”',
        "eacute" => 'é',
        "times" => '×',
        "deg" => '°',
        _ => {
            let n = name.strip_prefix('#')?;
            let code = match n.strip_prefix(['x', 'X']) {
                Some(h) => u32::from_str_radix(h, 16).ok()?,
                None => n.parse().ok()?,
            };
            char::from_u32(code).filter(|c| !c.is_control())?
        }
    };
    Some(c.to_string())
}

/// HTML as the words it shows: tags dropped, entities read, white space run together.
pub fn text_of(html: &str) -> String {
    let mut out = String::with_capacity(html.len());
    let mut rest = html;
    while let Some(i) = rest.find(['<', '&']) {
        out.push_str(&rest[..i]);
        if rest[i..].starts_with('<') {
            match rest[i..].find('>') {
                Some(e) => rest = &rest[i + e + 1..],
                None => {
                    rest = "";
                    break;
                }
            }
            continue;
        }
        let tail = &rest[i + 1..];
        match tail.find(';').filter(|e| *e <= 10).and_then(|e| entity(&tail[..e]).map(|c| (e, c))) {
            Some((e, c)) => {
                out.push_str(&c);
                rest = &tail[e + 1..];
            }
            None => {
                out.push('&');
                rest = tail;
            }
        }
    }
    out.push_str(rest);
    out.split_whitespace().collect::<Vec<_>>().join(" ")
}

/// A page of the site, from a path it gave: `/the-title.html`, `/the-title/chapter-1.html`.
/// Nothing that leaves the site, climbs, or carries a query.
pub fn page_url(path: &str) -> Option<String> {
    let ok = path.starts_with('/')
        && path.len() <= 300
        && path.ends_with(".html")
        && !path.contains("//")
        && !path.contains("..")
        && path.bytes().all(|b| b.is_ascii_alphanumeric() || matches!(b, b'/' | b'-' | b'_' | b'.' | b'%'))
        && path.matches('/').count() <= 2;
    ok.then(|| format!("{BASE}{path}"))
}

/// The search page's novels, in its order.
pub fn parse_search(html: &str) -> Vec<Found> {
    let mut out = Vec::new();
    let mut rest = html;
    while let Some(i) = rest.find("class=\"truyen-title\"") {
        let row = &rest[i..];
        let end = row[20..].find("class=\"truyen-title\"").map_or(row.len(), |e| e + 20);
        let row = &row[..end];
        rest = &rest[i + end..];
        // "<a href" or "<a" and a new line, as the site writes it.
        let Some(a) = row.match_indices("<a").map(|(i, _)| i).find(|i| row[i + 2..].starts_with(char::is_whitespace)) else { continue };
        let Some(tag_end) = row[a..].find('>') else { continue };
        let tag = &row[a..a + tag_end];
        let Some(href) = attr(tag, "href").filter(|h| page_url(h).is_some() && h.matches('/').count() == 1) else { continue };
        let title = text_of(between(&row[a + tag_end..], ">", "</a>").unwrap_or(""));
        if title.is_empty() {
            continue;
        }
        let author = row.find("class=\"author\">").map(|i| text_of(row[i + 15..].split("</div>").next().unwrap_or(""))).map(|a| a.chars().take(80).collect::<String>()).filter(|a| !a.is_empty());
        let latest = between(row, "class=\"chapter-text\">", "</span>").map(text_of).filter(|l| !l.is_empty());
        out.push(Found { title, author, url: href.to_string(), latest });
    }
    out
}

/// A novel's own page.
pub fn parse_novel(html: &str) -> Option<Info> {
    let title = text_of(between(html, "<h3 class=\"title\">", "</h3>")?);
    let site_id: String = between(html, "data-novel-id=\"", "\"")?.chars().filter(char::is_ascii_digit).collect();
    if title.is_empty() || site_id.is_empty() {
        return None;
    }
    let fact = |name: &str| between(html, &format!("<h3>{name}:</h3>"), "</div>").map(text_of).filter(|v| !v.is_empty() && v != "N/A");
    let status = match fact("Status").map(|s| s.to_lowercase()).as_deref() {
        Some("completed") => "completed",
        Some("ongoing") => "ongoing",
        _ => "unknown",
    };
    Some(Info { title, author: fact("Author"), status: status.to_string(), site_id })
}

/// The chapter list (`/ajax-chapter-option`): every chapter in one answer, oldest first, as
/// `(path, name)`.
pub fn parse_chapters(html: &str) -> Vec<(String, String)> {
    let mut out = Vec::new();
    let mut rest = html;
    while let Some(i) = rest.find("<option") {
        let Some(e) = rest[i..].find("</option>") else { break };
        let one = &rest[i..i + e];
        rest = &rest[i + e + 9..];
        let Some(tag_end) = one.find('>') else { continue };
        let Some(href) = attr(&one[..tag_end], "value").filter(|h| page_url(h).is_some()) else { continue };
        let name = text_of(&one[tag_end + 1..]);
        if !name.is_empty() && out.len() < CHAPTERS_MAX {
            out.push((href.to_string(), name));
        }
    }
    out
}

/// A chapter's own name on the store's disk and the phone's: the last part of its address,
/// letters, digits and `-` only. Two chapters never share one (the later gains its place).
pub fn keys_of(chapters: &[(String, String)]) -> Vec<String> {
    let mut seen = HashSet::new();
    chapters
        .iter()
        .enumerate()
        .map(|(n, (url, _))| {
            let last = url.rsplit('/').next().unwrap_or("").trim_end_matches(".html");
            let mut key: String = last.chars().filter(|c| c.is_ascii_alphanumeric() || *c == '-').take(100).collect::<String>().to_ascii_lowercase();
            if key.is_empty() || !seen.insert(key.clone()) {
                key = format!("{key}-n{n}");
                seen.insert(key.clone());
            }
            key
        })
        .collect()
}

/// Words the site puts in a chapter that are not the story's.
fn not_story(p: &str) -> bool {
    let l = p.to_lowercase();
    l.starts_with("if you find any errors") || l.contains("report chapter") && l.len() < 260
}

/// Letters and digits only, lower case: a chapter's name as compared with its first line.
fn plain(s: &str) -> String {
    s.chars().filter(|c| c.is_alphanumeric()).flat_map(char::to_lowercase).collect()
}

/// A chapter page's story, a paragraph each. The chapter's name repeated as its first line is
/// left out (the reader sets it as the heading). None when the page holds no story.
pub fn parse_chapter(html: &str, name: &str) -> Option<Vec<String>> {
    let start = html.find("id=\"chapter-content\"")?;
    let body = &html[start..];
    let body = &body[body.find('>')? + 1..];
    let end = ["<hr class=\"chapter-end\"", "id=\"chapter-nav-bot\"", "class=\"chapter-nav\""].iter().filter_map(|m| body.find(m)).min().unwrap_or(body.len());
    let mut body = body[..end].to_string();
    // What is not words: scripts, frames, styles, with everything inside them.
    for tag in ["script", "iframe", "style", "ins"] {
        while let Some(a) = body.find(&format!("<{tag}")) {
            let z = body[a..].find(&format!("</{tag}>")).map_or(body.len(), |e| a + e + tag.len() + 3);
            body.replace_range(a..z, " ");
        }
    }
    let mut paras: Vec<String> = Vec::new();
    let mut push = |html: &str| {
        // A line break inside a paragraph ends it.
        for part in html.replace("<br />", "<br>").replace("<br/>", "<br>").split("<br>") {
            let t = text_of(part);
            if !t.is_empty() && !not_story(&t) {
                paras.push(t);
            }
        }
    };
    if body.contains("<p") {
        let mut rest = body.as_str();
        while let Some(a) = rest.find("<p") {
            // "<p>" or "<p …>", not "<pre" or "<path".
            let after = rest[a + 2..].chars().next();
            if !matches!(after, Some('>') | Some(' ') | Some('\n') | Some('\t')) {
                rest = &rest[a + 2..];
                continue;
            }
            let Some(open) = rest[a..].find('>') else { break };
            let inner = &rest[a + open + 1..];
            let close = inner.find("</p>").unwrap_or(inner.len());
            push(&inner[..close]);
            rest = &inner[close.min(inner.len())..];
        }
    } else {
        push(&body);
    }
    if paras.first().is_some_and(|p| plain(p) == plain(name) || plain(name).ends_with(&plain(p)) && plain(p).len() > 8) {
        paras.remove(0);
    }
    (!paras.is_empty()).then_some(paras)
}

const BROWSER: &str = "Mozilla/5.0 (X11; Linux x86_64; rv:140.0) Gecko/20100101 Firefox/140.0";

/// A page of the site, as a browser would ask for it. A refusal reads as a rate limit
/// (`budget::looks_limited`), so the background backs off for an hour rather than asking again.
fn fetch(url: &str, from: Option<&str>) -> Result<String, String> {
    // One client for the process: its connection to the site is kept and used again, so a
    // chapter costs a request and not a handshake too. HTTP/2, as a browser speaks to it: the
    // site challenges HTTP/1.1 (2026-12-10), and that challenge is never answered or got around.
    static CLIENT: std::sync::OnceLock<Result<reqwest::blocking::Client, String>> = std::sync::OnceLock::new();
    let client = CLIENT
        .get_or_init(|| reqwest::blocking::Client::builder().user_agent(BROWSER).timeout(Duration::from_secs(25)).build().map_err(|e| format!("the novel site: {e}")))
        .as_ref()
        .map_err(|e| e.clone())?;
    let mut req = client.get(url).header("accept", "text/html,application/xhtml+xml").header("accept-language", "en-US,en;q=0.9");
    if let Some(page) = from {
        req = req.header("referer", page).header("x-requested-with", "XMLHttpRequest");
    }
    let resp = req.send().map_err(|e| format!("the novel site: {}", e.without_url()))?;
    match resp.status().as_u16() {
        200 => {}
        429 => return Err("the novel site: 429 Too Many Requests".into()),
        // Read as a rate limit (`budget::looks_limited`): the background stops for an hour.
        403 | 503 => return Err(format!("the novel site refused ({}): taken as a rate limit", resp.status().as_u16())),
        404 => return Err("the novel site has no such page".into()),
        c => return Err(format!("the novel site answered {c}")),
    }
    // A page is some tens of kilobytes; one far past that is not a page of the site's.
    if resp.content_length().is_some_and(|n| n > PAGE_MAX) {
        return Err("the novel site sent too large a page".into());
    }
    let mut text = String::new();
    std::io::Read::read_to_string(&mut std::io::Read::take(resp, PAGE_MAX), &mut text).map_err(|e| format!("the novel site: {e}"))?;
    Ok(text)
}

/// A search's words as the site's address takes them.
fn query_escape(q: &str) -> String {
    q.bytes()
        .map(|b| match b {
            b'A'..=b'Z' | b'a'..=b'z' | b'0'..=b'9' | b'-' | b'_' | b'.' => (b as char).to_string(),
            b' ' => "+".to_string(),
            b => format!("%{b:02X}"),
        })
        .collect()
}

/// A chapter the background fetches, as [`next_due`] weighs it.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Due {
    pub n: u32,
    pub read: bool,
    pub kept: bool,
    pub wanted: bool,
    pub tries: u32,
    pub tried_at: i64,
}

impl Due {
    fn of(c: &NovelChapterRow) -> Due {
        Due { n: c.n, read: c.read, kept: c.kept, wanted: c.wanted, tries: c.tries, tried_at: c.tried_at }
    }
}

/// The chapter the line fetches next: the first, in the novel's order, that is not kept and is
/// either asked for or one of the `ahead` unread chapters from the place on (`from`). One that
/// failed [`TRIES`] times waits a day. None: nothing to fetch.
pub fn next_due(chapters: &[Due], from: u32, ahead: usize, now: i64) -> Option<u32> {
    let rested = |c: &Due| c.tries < TRIES || now - c.tried_at >= DAY;
    let near: HashSet<u32> = chapters.iter().filter(|c| c.n >= from && !c.read).take(ahead).map(|c| c.n).collect();
    chapters.iter().find(|c| !c.kept && rested(c) && (c.wanted || near.contains(&c.n))).map(|c| c.n)
}

/// Where the line counts ahead from: the place, else the chapter after the last one read.
pub fn reading_from(chapters: &[NovelChapterRow], place: Option<u32>) -> u32 {
    place.unwrap_or_else(|| chapters.iter().rposition(|c| c.read).map_or(0, |i| i as u32 + 1))
}

/// The place as the store keeps it: by the chapter's key, so it holds when the list changes.
#[derive(serde::Serialize, serde::Deserialize, Clone, Debug, PartialEq)]
struct KeptPlace {
    key: String,
    #[serde(default)]
    block: u32,
    #[serde(default)]
    byte: u32,
    #[serde(default)]
    at: i64,
}

fn place_of(row: &NovelRow, chapters: &[NovelChapterRow]) -> Option<NovelPlace> {
    let k: KeptPlace = serde_json::from_str(row.place.as_deref()?).ok()?;
    let c = chapters.iter().find(|c| c.key == k.key)?;
    Some(NovelPlace { chapter: c.n, block: k.block, byte: k.byte, at: k.at })
}

/// A chapter's text on disk.
#[derive(serde::Serialize, serde::Deserialize)]
struct KeptText {
    name: String,
    paras: Vec<String>,
}

impl Ctx {
    fn novel_dir(&self, work: i64) -> PathBuf {
        self.data.join("novels").join(work.to_string())
    }

    fn novel_file(&self, work: i64, key: &str) -> Option<PathBuf> {
        let ok = !key.is_empty() && key.len() <= 120 && key.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'-');
        ok.then(|| self.novel_dir(work).join(format!("{key}.json")))
    }

    fn novel_kick(&self) {
        let (m, cv) = &self.novels.kick;
        *m.lock().unwrap_or_else(|p| p.into_inner()) = true;
        cv.notify_all();
    }

    /// The line's rest between passes: a minute, or until something wakes it.
    pub fn novel_wait(&self, most: Duration) {
        let (m, cv) = &self.novels.kick;
        let guard = m.lock().unwrap_or_else(|p| p.into_inner());
        let (mut woke, _) = cv.wait_timeout_while(guard, most, |k| !*k).unwrap_or_else(|p| p.into_inner());
        *woke = false;
    }

    /// The followed series a novel's title names: by its title, or another of its names.
    fn novel_series(&self, title: &str) -> Option<i64> {
        let st = self.store();
        st.works().into_iter().find(|w| leaf_proto::same_work(&w.title, title) || st.aliases(w.id).iter().any(|a| leaf_proto::same_work(a, title))).map(|w| w.id)
    }

    /// `GET /v1/novels/search?q=`: the site's search page, once per words in ten minutes; only
    /// titles with every word searched, each with the series of yours it is the novel of.
    pub fn novel_search(&self, query: &str) -> Result<Vec<NovelHit>, String> {
        let key = leaf_proto::norm_title(query);
        if key.is_empty() {
            return Err("search for what?".into());
        }
        let now = now_ms();
        let kept = self.novels.search.lock().unwrap_or_else(|p| p.into_inner()).get(&key).filter(|(at, _)| now - at < SEARCH_KEEP_MS).map(|(_, f)| f.clone());
        let found = match kept {
            Some(f) => f,
            None => {
                let url = format!("{BASE}/search?keyword={}", query_escape(query.trim()));
                let f = parse_search(&self.ask(SOURCE, Lane::Fore, || fetch(&url, None))?);
                let mut cache = self.novels.search.lock().unwrap_or_else(|p| p.into_inner());
                cache.retain(|_, (at, _)| now - *at < SEARCH_KEEP_MS);
                cache.insert(key, (now, f.clone()));
                f
            }
        };
        Ok(found
            .into_iter()
            .filter(|f| leaf_proto::title_has_words(&f.title, query))
            .take(SEARCH_MAX)
            .map(|f| {
                let series = self.novel_series(&f.title);
                let attached = series.and_then(|s| self.store().novel(s)).is_some_and(|n| n.url == f.url);
                NovelHit { title: f.title, author: f.author, url: f.url, latest: f.latest, series, attached }
            })
            .collect())
    }

    /// `POST /v1/series/{id}/novel`: this novel becomes the series'. Two requests: its page, then
    /// its whole chapter list. Another novel there before goes, with its text.
    pub fn novel_attach(&self, id: i64, path: &str) -> Result<NovelDetail, String> {
        self.store().work(id).ok_or("no such series")?;
        let url = page_url(path).filter(|_| path.matches('/').count() == 1).ok_or("that is not a novel's page")?;
        let old = self.store().novel(id);
        let info = parse_novel(&self.ask(SOURCE, Lane::Fore, || fetch(&url, None))?).ok_or("the novel's page didn't read as one")?;
        let chapters = self.novel_list(&info.site_id, &url, Lane::Fore)?;
        let now = now_ms();
        let row = NovelRow { work_id: id, source: SOURCE.into(), url: path.to_string(), site_id: info.site_id, title: info.title, author: info.author, status: info.status, added_at: now, listed_at: now, place: None };
        let keys = keys_of(&chapters);
        let list: Vec<(String, String, String)> = keys.into_iter().zip(chapters).map(|(k, (u, name))| (k, leaf_proto::novel_chapter_name(&name), u)).collect();
        if old.is_some_and(|o| o.url != row.url) {
            let _ = std::fs::remove_dir_all(self.novel_dir(id));
        }
        self.store().set_novel(&row, &list)?;
        self.novel_kick();
        self.novel_detail(id)
    }

    /// The whole chapter list, in one request.
    fn novel_list(&self, site_id: &str, page: &str, lane: Lane) -> Result<Vec<(String, String)>, String> {
        let url = format!("{BASE}/ajax-chapter-option?novelId={site_id}");
        let chapters = parse_chapters(&self.ask(SOURCE, lane, || fetch(&url, Some(page)))?);
        if chapters.is_empty() {
            return Err("the novel's chapter list came back empty".into());
        }
        Ok(chapters)
    }

    /// `GET /v1/series/{id}/novel`, from the store alone.
    pub fn novel_detail(&self, id: i64) -> Result<NovelDetail, String> {
        let (row, chapters) = {
            let st = self.store();
            (st.novel(id).ok_or(NO_NOVEL)?, st.novel_chapters(id))
        };
        let place = place_of(&row, &chapters);
        let chapters = chapters.into_iter().map(|c| NovelChapter { n: c.n, key: c.key, name: c.name, read: c.read, kept: c.kept }).collect();
        Ok(NovelDetail { series: id, title: row.title, author: row.author, status: row.status, chapters, place })
    }

    /// What a series says of its novel in the library.
    pub fn novel_brief(&self, id: i64) -> Option<NovelBrief> {
        self.store().novel_counts(id).map(|(chapters, read)| NovelBrief { chapters, read })
    }

    /// `DELETE /v1/series/{id}/novel`: the novel leaves the series, with its text.
    pub fn novel_detach(&self, id: i64) {
        self.store().remove_novel(id);
        let _ = std::fs::remove_dir_all(self.novel_dir(id));
    }

    /// A merged series' novel goes to the series kept (`Ctx::merge`), its text with it.
    pub fn novel_merged(&self, from: i64, to: i64) {
        let moved = self.store().move_novel(from, to);
        if moved {
            let _ = std::fs::create_dir_all(self.data.join("novels"));
            let _ = std::fs::remove_dir_all(self.novel_dir(to));
            let _ = std::fs::rename(self.novel_dir(from), self.novel_dir(to));
        } else {
            self.novel_detach(from);
        }
    }

    fn novel_read_text(&self, id: i64, c: &NovelChapterRow) -> Option<NovelText> {
        let bytes = std::fs::read(self.novel_file(id, &c.key)?).ok()?;
        let t: KeptText = serde_json::from_slice(&bytes).ok()?;
        (!t.paras.is_empty()).then(|| NovelText { n: c.n, key: c.key.clone(), name: c.name.clone(), paras: t.paras })
    }

    /// Fetches a chapter's text from the site and keeps it. One at a time per chapter.
    fn novel_fetch(&self, id: i64, c: &NovelChapterRow, lane: Lane) -> Result<NovelText, String> {
        let url = page_url(&c.url).ok_or("that chapter's address is not the site's")?;
        if !self.novels.busy.lock().unwrap_or_else(|p| p.into_inner()).insert((id, c.n)) {
            return Err(format!("{SOURCE} {}", crate::autopilot::BUSY));
        }
        let got = self.ask_as(SOURCE, lane, Kind::Pages, || fetch(&url, None)).and_then(|html| parse_chapter(&html, &c.name).ok_or_else(|| "the chapter's page held no story".to_string()));
        self.novels.busy.lock().unwrap_or_else(|p| p.into_inner()).remove(&(id, c.n));
        let paras = match got {
            Ok(p) => p,
            Err(e) => {
                // The source asking for fewer requests is not this chapter's failure.
                if !e.starts_with(PAUSED) && !crate::budget::looks_limited(&e) && !e.contains(crate::autopilot::BUSY) {
                    self.store().novel_tried(id, c.n, now_ms());
                }
                return Err(e);
            }
        };
        let file = self.novel_file(id, &c.key).ok_or("that chapter has no name to keep it under")?;
        std::fs::create_dir_all(self.novel_dir(id)).map_err(|e| e.to_string())?;
        let body = serde_json::to_vec(&KeptText { name: c.name.clone(), paras: paras.clone() }).map_err(|e| e.to_string())?;
        let tmp = file.with_extension("part");
        std::fs::write(&tmp, body).and_then(|_| std::fs::rename(&tmp, &file)).map_err(|e| e.to_string())?;
        // Unless the novel was taken away or changed meanwhile.
        let still = self.store().novel_chapter(id, c.n).is_some_and(|now| now.key == c.key);
        if still {
            self.store().novel_kept(id, c.n, true);
        } else {
            let _ = std::fs::remove_file(&file);
        }
        Ok(NovelText { n: c.n, key: c.key.clone(), name: c.name.clone(), paras })
    }

    /// `GET /v1/series/{id}/novel/chapters/{n}`: the text, from disk when it is kept. Otherwise
    /// `now` fetches it at once (the chapter being opened); without it the chapter is put in the
    /// line and None says it is on its way.
    pub fn novel_text(&self, id: i64, n: u32, now: bool) -> Result<Option<NovelText>, String> {
        let c = self.store().novel_chapter(id, n).ok_or(NO_NOVEL)?;
        if c.kept {
            if let Some(t) = self.novel_read_text(id, &c) {
                return Ok(Some(t));
            }
            // Marked kept, gone from disk (a folder lost): fetched again.
            self.store().novel_kept(id, n, false);
        }
        if now {
            // The line is fetching this very chapter (it may be waiting its turn): it is on its
            // way, and is not asked for twice.
            if self.novels.busy.lock().unwrap_or_else(|p| p.into_inner()).contains(&(id, n)) {
                return Ok(None);
            }
            return self.novel_fetch(id, &c, Lane::Fore).map(Some);
        }
        self.store().novel_want(id, n, n, false);
        self.novel_kick();
        Ok(None)
    }

    /// `POST /v1/series/{id}/novel/progress`: chapters read or unread, and the place (the newer
    /// of it and the one kept wins).
    pub fn novel_progress(&self, id: i64, p: &NovelProgress) -> Result<(), String> {
        let (row, chapters) = {
            let st = self.store();
            (st.novel(id).ok_or(NO_NOVEL)?, st.novel_chapters(id))
        };
        let now = now_ms();
        {
            let st = self.store();
            st.novel_read(id, &p.read, true, now);
            st.novel_read(id, &p.unread, false, now);
        }
        if let Some(pl) = p.place
            && let Some(c) = chapters.get(pl.chapter as usize)
            && place_of(&row, &chapters).is_none_or(|old| pl.at >= old.at)
        {
            let kept = KeptPlace { key: c.key.clone(), block: pl.block, byte: pl.byte, at: if pl.at > 0 { pl.at } else { now } };
            self.store().novel_place(id, serde_json::to_string(&kept).ok().as_deref());
        }
        // The chapters ahead of the new place are the line's business.
        self.novel_kick();
        Ok(())
    }

    /// `POST /v1/series/{id}/novel/keep`: chapters put in the line for the phone to save; answers
    /// how many were not kept yet.
    pub fn novel_keep(&self, id: i64, k: NovelKeep) -> Result<u32, String> {
        self.store().novel(id).ok_or(NO_NOVEL)?;
        let n = if k.all { self.store().novel_want(id, 0, u32::MAX, true) } else { self.store().novel_want(id, k.from.unwrap_or(0), k.to.unwrap_or(u32::MAX), false) };
        self.novel_kick();
        Ok(n)
    }

    /// One pass of the novels' line: chapters fetched one by one while any is due, each through
    /// the site's budget (which spaces them and stops at the day's share), then the lists of
    /// novels still coming out. Ends at once when the site asked for fewer requests.
    pub fn novel_line(&self) {
        loop {
            let now = now_ms();
            let novels = self.store().novels();
            let mut next: Option<(i64, NovelChapterRow)> = None;
            for nv in &novels {
                let chapters = self.store().novel_chapters(nv.work_id);
                let from = reading_from(&chapters, place_of(nv, &chapters).map(|p| p.chapter));
                let due: Vec<Due> = chapters.iter().map(Due::of).collect();
                if let Some(n) = next_due(&due, from, self.novels.ahead, now) {
                    next = chapters.into_iter().find(|c| c.n == n).map(|c| (nv.work_id, c));
                    break;
                }
            }
            let Some((id, c)) = next else { break };
            match self.novel_fetch(id, &c, Lane::Back) {
                Ok(_) => {}
                Err(e) if e.starts_with(PAUSED) || crate::budget::looks_limited(&e) => return,
                Err(e) => log(&format!("novel chapter {} of series {id}: {e}", c.n)),
            }
        }
        let now = now_ms();
        let novels = self.store().novels();
        for nv in novels {
            if nv.status == "completed" || now - nv.listed_at < RELIST_EVERY {
                continue;
            }
            if let Err(e) = self.novel_relist(&nv, now) {
                if e.starts_with(PAUSED) {
                    return;
                }
                log(&format!("the chapter list of {}: {e}", nv.title));
            }
        }
    }

    /// A novel still coming out: its list read again (one request), new chapters joining it.
    fn novel_relist(&self, nv: &NovelRow, now: i64) -> Result<(), String> {
        // Asked again in a day whatever the answer.
        self.store().novel_listed(nv.work_id, now);
        let page = page_url(&nv.url).ok_or("its address is not the site's")?;
        let chapters = self.novel_list(&nv.site_id, &page, Lane::Back)?;
        let had = self.store().novel_chapters(nv.work_id).len();
        // A list that shrank a lot is the site's trouble, not the novel's.
        if chapters.len() * 2 < had {
            return Err(format!("only {} of {had} chapters listed: left as it was", chapters.len()));
        }
        let keys = keys_of(&chapters);
        let list: Vec<(String, String, String)> = keys.into_iter().zip(chapters).map(|(k, (u, name))| (k, leaf_proto::novel_chapter_name(&name), u)).collect();
        let mut row = nv.clone();
        row.listed_at = now;
        self.store().set_novel(&row, &list)
    }
}

/// What a request about a series' novel answers when it has none.
pub const NO_NOVEL: &str = "no novel";

#[cfg(test)]
mod tests {
    use super::*;

    // The site's own markup, cut down, with made-up words in it.
    const SEARCH: &str = r#"
<div class="list list-truyen col-xs-12"><div class="title-list"><h2>Search: ash and ivory</h2></div>
<div class="row"><div class="col-xs-3"><div><img src="/uploads/webp/novel/ash-and-ivory-1.webp" class="cover" alt="Ash &amp; Ivory"></div></div>
 <div class="col-xs-7"><div>
  <h3 class="truyen-title"><span class="glyphicon glyphicon-book"></span><span class="label-title label-hot"></span><a
     href="/ash-and-ivory.html" title="Ash &amp; Ivory">Ash &amp; Ivory</a></h3>
  <span class="author"><span class="glyphicon glyphicon-pencil"></span> Mara Quill </span></div></div>
 <div class="col-xs-2 text-info"><div><a href="/ash-and-ivory/chapter-212-the-last-gate.html" title="Chapter 212: The Last Gate">
   <span class="chapter-text">Chapter 212: The Last Gate</span></a></div></div></div>
<div class="row"><div class="col-xs-7"><div>
  <h3 class="truyen-title"><a href="https://elsewhere.example/ash.html" title="Ash Elsewhere">Ash Elsewhere</a></h3></div></div></div>
<div class="row"><div class="col-xs-7"><div>
  <h3 class="truyen-title"><a href="/ash-of-the-north.html" title="Ash of the North">Ash of the North</a></h3>
  <span class="author"><span class="glyphicon glyphicon-pencil"></span> </span></div></div></div>
</div>"#;

    #[test]
    fn a_search_page_lists_its_novels() {
        let f = parse_search(SEARCH);
        assert_eq!(f.len(), 2, "an address off the site is not listed");
        assert_eq!(f[0], Found { title: "Ash & Ivory".into(), author: Some("Mara Quill".into()), url: "/ash-and-ivory.html".into(), latest: Some("Chapter 212: The Last Gate".into()) });
        assert_eq!((f[1].title.as_str(), &f[1].author, &f[1].latest), ("Ash of the North", &None, &None));
        assert!(parse_search("<html>Just a moment...</html>").is_empty());
    }

    #[test]
    fn a_novels_page_says_what_it_is() {
        let page = r#"<div class="info"><div><h3>Author:</h3><a href="/author/Mara+Quill">Mara Quill</a></div>
<div><h3>Alternative names:</h3>N/A</div><div><h3>Status:</h3><a href="/status/Completed">Completed</a></div></div>
<h3 class="title">Ash &amp; Ivory</h3><div id="rating" data-novel-id="829"></div>"#;
        assert_eq!(parse_novel(page), Some(Info { title: "Ash & Ivory".into(), author: Some("Mara Quill".into()), status: "completed".into(), site_id: "829".into() }));
        assert_eq!(parse_novel("<h3 class=\"title\">No number</h3>"), None);
    }

    #[test]
    fn the_chapter_list_comes_whole_and_each_chapter_has_a_key_of_its_own() {
        let list = r#"<select><option value="/ash-and-ivory/c-1-prologue-start.html">c-1: Prologue: Start</option>
<option value="/ash-and-ivory/chapter-1-the-gate.html" selected>Chapter 1: The Gate</option>
<option value="//evil.example/x.html">Chapter 2</option>
<option value="/ash-and-ivory/chapter-1-the-gate.html">Chapter 1: The Gate (again)</option></select>"#;
        let c = parse_chapters(list);
        assert_eq!(c.len(), 3, "an address off the site is left out");
        assert_eq!(c[0], ("/ash-and-ivory/c-1-prologue-start.html".to_string(), "c-1: Prologue: Start".to_string()));
        assert_eq!(keys_of(&c), vec!["c-1-prologue-start", "chapter-1-the-gate", "chapter-1-the-gate-n2"]);
    }

    #[test]
    fn a_chapter_page_reads_as_its_paragraphs() {
        let page = r#"<a class="chapter-title" title="Chapter 3: The Gate">x</a><hr class="chapter-end">
<div id="chapter-content" class="chapter-c" style="font-size: 18px;">
 <div align="center"><iframe src="//ads.example/1"></iframe></div>
 <script>var a = "<p>not this</p>";</script>
 <p><h3>Chapter 3: The Gate</h3></p><p>Mara Quill</p><p>The gate stood open&hellip; and no one&mdash;no one at all&mdash;was there.</p>
 <p> </p><p>&ldquo;Hello?&rdquo; I said.<br>Nothing answered.</p>
 <p>She wrote: 3 &lt; 5 &amp; that&#x2019;s that.</p>
 <div align="left">If you find any errors ( Ads popup, ads redirect, broken links ), Please let us know &lt; report chapter &gt; so we can fix it.</div>
</div>
<hr class="chapter-end"><div id="chapter-nav-bot"><p>Next Chapter</p></div>"#;
        let p = parse_chapter(page, "Chapter 3: The Gate").unwrap();
        assert_eq!(p, vec!["Mara Quill", "The gate stood open… and no one—no one at all—was there.", "“Hello?” I said.", "Nothing answered.", "She wrote: 3 < 5 & that’s that."]);
        // No paragraphs, only line breaks.
        let plain = r#"<div id="chapter-content">One line.<br/>Another.<br>If you find any errors ( broken links ), let us know.</div><hr class="chapter-end">"#;
        assert_eq!(parse_chapter(plain, "Chapter 9").unwrap(), vec!["One line.", "Another."]);
        assert_eq!(parse_chapter("<html>Just a moment...</html>", "x"), None);
        assert_eq!(parse_chapter(r#"<div id="chapter-content"><iframe></iframe></div>"#, "x"), None, "a page with no story is not a chapter");
    }

    #[test]
    fn only_the_sites_own_pages_are_asked_for() {
        assert_eq!(page_url("/ash-and-ivory.html").as_deref(), Some("https://novelfull.com/ash-and-ivory.html"));
        assert_eq!(page_url("/ash-and-ivory/chapter-1-the-gate.html").as_deref(), Some("https://novelfull.com/ash-and-ivory/chapter-1-the-gate.html"));
        for bad in ["https://novelfull.com/x.html", "//evil.example/x.html", "/a/../b.html", "/x.html?next=1", "/x.html#a", "/a/b/c/d.html", "/x", "x.html", "/x y.html", "/@evil.example/x.html"] {
            assert_eq!(page_url(bad), None, "{bad}");
        }
        assert_eq!(query_escape("ash & ivory"), "ash+%26+ivory");
    }

    #[test]
    fn words_are_read_out_of_markup() {
        assert_eq!(text_of("<b>Tom</b> &amp; <i>Jerry</i>&nbsp;&#33; &bogus; &"), "Tom & Jerry ! &bogus; &");
        assert_eq!(text_of("a <unclosed"), "a");
        assert_eq!(text_of("  spaced \n out  "), "spaced out");
    }

    fn due(n: u32, read: bool, kept: bool) -> Due {
        Due { n, read, kept, wanted: false, tries: 0, tried_at: 0 }
    }

    #[test]
    fn the_line_fetches_the_next_unread_chapters_and_what_was_asked_for() {
        let day = DAY;
        let mut c: Vec<Due> = (0..10).map(|n| due(n, n < 3, n < 4)).collect();
        // Reading at chapter 3 (kept): the next not kept, within 3 ahead of the place.
        assert_eq!(next_due(&c, 3, 3, day), Some(4));
        c[4].kept = true;
        assert_eq!(next_due(&c, 3, 3, day), Some(5));
        c[5].kept = true;
        assert_eq!(next_due(&c, 3, 3, day), None, "three ahead are kept: the site is left alone");
        // Asked for by the phone: fetched wherever the place is, in the novel's order.
        c[9].wanted = true;
        c[7].wanted = true;
        assert_eq!(next_due(&c, 3, 3, day), Some(7));
        // One that keeps failing waits a day, and never holds up the others.
        c[7].tries = TRIES;
        c[7].tried_at = day;
        assert_eq!(next_due(&c, 3, 3, day + 1_000), Some(9));
        assert_eq!(next_due(&c, 3, 3, 2 * day), Some(7));
        // Nothing read yet: from the first chapter.
        let fresh: Vec<Due> = (0..5).map(|n| due(n, false, false)).collect();
        assert_eq!(next_due(&fresh, 0, 2, day), Some(0));
        assert_eq!(next_due(&fresh, 0, 0, day), None, "ahead 0: only what is asked for");
    }

    #[test]
    fn the_whole_path_on_a_store_with_no_site() {
        // Added from a list in hand (no request), then progress, the place by key, keep and text.
        let dir = std::env::temp_dir().join(format!("leaf-novel-{}", std::process::id()));
        let ctx = Ctx::for_test(dir.clone());
        let id = ctx.store().add_work("Ash and Ivory", 7, "MangaDex", 3.0, 1).unwrap();
        assert_eq!(ctx.novel_detail(id), Err(NO_NOVEL.to_string()));
        assert_eq!(ctx.novel_brief(id), None);
        let chapters = parse_chapters(r#"<option value="/a/one.html">c-1: One</option><option value="/a/two.html">Chapter 2: Two</option><option value="/a/three.html">Chapter 3</option>"#);
        let list: Vec<(String, String, String)> = keys_of(&chapters).into_iter().zip(chapters).map(|(k, (u, n))| (k, leaf_proto::novel_chapter_name(&n), u)).collect();
        let row = NovelRow { work_id: id, source: SOURCE.into(), url: "/a.html".into(), site_id: "1".into(), title: "Ash & Ivory".into(), author: None, status: "completed".into(), added_at: 1, listed_at: 1, place: None };
        ctx.store().set_novel(&row, &list).unwrap();
        assert_eq!(ctx.novel_series("Ash & Ivory"), Some(id), "the novel's title names the comic");
        assert_eq!(ctx.novel_series("Ivory"), None);
        let d = ctx.novel_detail(id).unwrap();
        assert_eq!(d.chapters.iter().map(|c| c.name.as_str()).collect::<Vec<_>>(), vec!["One", "Chapter 2: Two", "Chapter 3"]);
        ctx.novel_progress(id, &NovelProgress { place: Some(NovelPlace { chapter: 1, block: 4, byte: 9, at: 100 }), read: vec![0], unread: vec![] }).unwrap();
        // An older place (another phone's, late) does not move it back.
        ctx.novel_progress(id, &NovelProgress { place: Some(NovelPlace { chapter: 0, block: 0, byte: 0, at: 50 }), ..Default::default() }).unwrap();
        let d = ctx.novel_detail(id).unwrap();
        assert_eq!(d.place, Some(NovelPlace { chapter: 1, block: 4, byte: 9, at: 100 }));
        assert_eq!(ctx.novel_brief(id), Some(NovelBrief { chapters: 3, read: 1 }));
        // Not kept, not asked for now: on its way, and in the line.
        assert_eq!(ctx.novel_text(id, 2, false), Ok(None));
        assert!(ctx.store().novel_chapter(id, 2).unwrap().wanted);
        assert_eq!(ctx.novel_keep(id, NovelKeep { all: true, ..Default::default() }), Ok(2), "every unread one not kept");
        // A text on disk is answered from disk.
        std::fs::create_dir_all(ctx.novel_dir(id)).unwrap();
        std::fs::write(ctx.novel_file(id, "two").unwrap(), r#"{"name":"Chapter 2: Two","paras":["A.","B."]}"#).unwrap();
        ctx.store().novel_kept(id, 1, true);
        assert_eq!(ctx.novel_text(id, 1, false).unwrap().unwrap().paras, vec!["A.", "B."]);
        assert_eq!(ctx.novel_file(id, "../x"), None);
        // A chapter the line is fetching now is on its way for the phone too: never asked for twice.
        ctx.novels.busy.lock().unwrap().insert((id, 0));
        assert_eq!(ctx.novel_text(id, 0, true), Ok(None));
        ctx.novels.busy.lock().unwrap().clear();
        // Taken away: rows and text go.
        ctx.novel_detach(id);
        assert!(ctx.store().novel(id).is_none() && !ctx.novel_dir(id).exists());
        let _ = std::fs::remove_dir_all(dir);
    }
}

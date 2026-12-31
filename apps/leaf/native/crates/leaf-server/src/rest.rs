//! A chapter no source will send is left alone a while (2026-12-31: a source went down and one
//! chapter open on the phone became 252 requests: each failed page threw its list of pages away,
//! so the next one asked every copy for it again, and the phone asked for the whole once a minute).
//!
//! - A chapter whose list no copy gives rests ([`RESTS`]), and so does one of whose pages
//!   [`PAGES_BEFORE_MOVING`] failed with none coming: until then it is refused from here, and no
//!   site hears of it.
//! - Before that, another copy with as many pages takes its place (as many, or the pages read so
//!   far would be of another cut of the chapter).
//! - A page that alone fails rests by itself; the others keep coming.
//!
//! What is downloaded never rests. Our own budget's refusal ([`BUSY`]) is no failure.

use std::collections::HashMap;

use crate::autopilot::{BUSY, Ctx, NO_SUCH_PAGE, PAUSED, log, now_ms};
use crate::promo::PageOut;

const SEC: i64 = 1_000;
/// How long it rests after each failure in a row; the last from then on.
const RESTS: [i64; 3] = [60 * SEC, 120 * SEC, 300 * SEC];
const PAGE_RESTS: [i64; 3] = [20 * SEC, 60 * SEC, 300 * SEC];
const PAGES_BEFORE_MOVING: u32 = 3;
/// Trouble this old is forgotten: the next failure is a first one.
const FORGET: i64 = 30 * 60 * SEC;
/// A series with no other copy is looked for elsewhere at once when a chapter won't come, unless
/// it was this lately.
const LOOK_AGAIN: i64 = 3 * 3_600_000;

#[derive(Default, Debug)]
pub struct Trouble {
    until: i64,
    tries: usize,
    why: String,
    last_at: i64,
    /// Pages that failed in a row, none coming between.
    pages: u32,
    /// Its list was asked for afresh once (its addresses may have run out).
    relisted: bool,
    /// Sources given up on for it.
    left: Vec<String>,
    /// Pages resting by themselves: until when, after how many failures.
    bad: HashMap<u32, (i64, usize)>,
}

fn ours(e: &str) -> bool {
    e == NO_SUCH_PAGE || e.ends_with(BUSY) || e.starts_with(PAUSED)
}

/// Held while a chapter's list is asked for ([`Ctx::listing_of`]).
pub struct Listing<'a>(&'a Ctx, i64);

impl Drop for Listing<'_> {
    fn drop(&mut self) {
        let (m, cv) = &self.0.listing;
        m.lock().unwrap_or_else(|p| p.into_inner()).remove(&self.1);
        cv.notify_all();
    }
}

impl Ctx {
    /// Waits while someone else asks for the chapter's list, then takes the turn.
    pub fn listing_of(&self, chapter: i64) -> Listing<'_> {
        let (m, cv) = &self.listing;
        let g = m.lock().unwrap_or_else(|p| p.into_inner());
        cv.wait_while(g, |s| s.contains(&chapter)).unwrap_or_else(|p| p.into_inner()).insert(chapter);
        Listing(self, chapter)
    }

    fn trouble(&self) -> std::sync::MutexGuard<'_, HashMap<i64, Trouble>> {
        self.trouble.lock().unwrap_or_else(|p| p.into_inner())
    }

    /// Why the chapter is not asked for now, while it rests.
    pub fn resting(&self, chapter: i64, now: i64) -> Option<String> {
        self.trouble().get(&chapter).filter(|t| now < t.until).map(|t| t.why.clone())
    }

    /// No copy sent the chapter: it rests.
    pub fn rest(&self, chapter: i64, why: &str, now: i64) {
        if ours(why) {
            return;
        }
        let mut all = self.trouble();
        all.retain(|_, t| now - t.last_at < FORGET);
        let t = all.entry(chapter).or_default();
        t.until = now + RESTS[t.tries.min(RESTS.len() - 1)];
        t.tries += 1;
        t.last_at = now;
        t.pages = 0;
        t.why = why.to_string();
        log(&format!("chapter {chapter}: no source sends it, left alone {} s: {why}", (t.until - now) / SEC));
    }

    /// Asked for from another copy, or whole again: what went wrong before is no matter.
    pub fn rested(&self, chapter: i64) {
        self.trouble().remove(&chapter);
    }

    /// [`Ctx::page_out`], asking nothing for a page that rests, and noting how it went.
    pub fn page_for(&self, chapter: i64, n: u32, skip: bool) -> Result<PageOut, String> {
        let now = now_ms();
        if let Some(t) = self.trouble().get(&chapter)
            && t.bad.get(&n).is_some_and(|b| now < b.0)
        {
            return Err(t.why.clone());
        }
        let got = self.page_out(chapter, n, skip);
        match &got {
            Ok(_) => {
                if let Some(t) = self.trouble().get_mut(&chapter) {
                    t.pages = 0;
                    t.bad.remove(&n);
                }
            }
            Err(e) if ours(e) => {}
            Err(e) => self.page_failed(chapter, n, e, now_ms()),
        }
        got
    }

    fn page_failed(&self, chapter: i64, n: u32, why: &str, now: i64) {
        // No list: the chapter itself didn't come, and rests already.
        let list = self.pages.lock().unwrap_or_else(|p| p.into_inner()).get(&chapter).cloned();
        let Some(list) = list else { return };
        let left = {
            let mut all = self.trouble();
            all.retain(|_, t| now - t.last_at < FORGET);
            let t = all.entry(chapter).or_default();
            t.last_at = now;
            t.why = why.to_string();
            t.pages += 1;
            let b = t.bad.entry(n).or_default();
            *b = (now + PAGE_RESTS[b.1.min(PAGE_RESTS.len() - 1)], b.1 + 1);
            if !t.relisted {
                t.relisted = true;
                drop(all);
                return self.forget_pages(chapter);
            }
            if t.pages < PAGES_BEFORE_MOVING {
                return;
            }
            t.pages = 0;
            if !t.left.contains(&list.source) {
                t.left.push(list.source.clone());
            }
            t.left.clone()
        };
        match self.pages_elsewhere(chapter, None, &left).filter(|p| p.urls.len() == list.urls.len()) {
            Some(p) => {
                self.pages.lock().unwrap_or_else(|p| p.into_inner()).insert(chapter, p);
                if let Some(t) = self.trouble().get_mut(&chapter) {
                    t.bad.clear();
                }
            }
            None => {
                self.forget_pages(chapter);
                self.rest(chapter, why, now);
            }
        }
    }

    /// The chapter's series, when it has no other copy to fall back on and hasn't been looked for
    /// lately: to be compared now, rather than when its day comes.
    pub fn wants_backup(&self, chapter: i64) -> Option<i64> {
        self.resting(chapter, now_ms())?;
        let (manga, _) = self.suwa.chapter_place(chapter).ok()?;
        let st = self.store();
        let w = st.work_of_any(manga)?;
        let alone = st.links(w.id).iter().all(|l| *l == w.manga_id);
        if !alone || now_ms() - w.compared_at < LOOK_AGAIN {
            return None;
        }
        // Said now, so the phone's next ask doesn't start a second one.
        st.compared(w.id, now_ms());
        Some(w.id)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::sync::{Arc, Mutex};

    /// A Suwayomi with chapter 1 (manga 7, Asura Scans) and its copy, chapter 2 (manga 8,
    /// MangaDex): `lists` says how many pages each lists (none: an error); a picture whose
    /// address starts with `dead` fails. Keeps what reached a site.
    fn suwayomi(lists: [Option<usize>; 2], dead: &'static str) -> (String, Arc<Mutex<Vec<String>>>) {
        let server = tiny_http::Server::http("127.0.0.1:0").unwrap();
        let addr = format!("http://{}", server.server_addr().to_ip().unwrap());
        let sent = Arc::new(Mutex::new(Vec::new()));
        let kept = sent.clone();
        std::thread::spawn(move || {
            // MangaDex answers its first search with an error when it lists nothing.
            let mut silent = lists[1].is_none();
            for mut rq in server.incoming_requests() {
                let mut body = String::new();
                let _ = std::io::Read::read_to_string(rq.as_reader(), &mut body);
                let url = rq.url().to_string();
                if url != "/api/graphql" {
                    kept.lock().unwrap().push(url.clone());
                    let _ = rq.respond(tiny_http::Response::from_data(b"\x89PNG a page".to_vec()).with_status_code(if url.starts_with(dead) { 500 } else { 200 }));
                    continue;
                }
                let v: serde_json::Value = serde_json::from_str(&body).unwrap();
                let (q, id) = (v["query"].as_str().unwrap_or(""), v["variables"]["id"].as_i64().unwrap_or(0));
                let chapter = |c: i64| serde_json::json!({ "id": c, "chapterNumber": 5.0, "sourceOrder": 1, "name": "", "isRead": false, "isDownloaded": false, "lastPageRead": 0, "pageCount": 0, "uploadDate": "0", "lastReadAt": "0", "mangaId": c + 6 });
                let source = |m: i64| serde_json::json!({ "id": m.to_string(), "displayName": if m == 7 { "Asura Scans" } else { "MangaDex" }, "name": "", "lang": "en" });
                let answer = if q.contains("fetchChapterPages") {
                    kept.lock().unwrap().push(format!("list {id}"));
                    match lists[id as usize - 1] {
                        Some(n) => serde_json::json!({ "data": { "fetchChapterPages": { "pages": (0..n).map(|p| format!("/api/{id}/{p}")).collect::<Vec<_>>() } } }),
                        None => serde_json::json!({ "errors": [{ "message": "HTTP error 522" }] }),
                    }
                } else if q.contains("sources {") {
                    serde_json::json!({ "data": { "sources": { "nodes": [{ "id": "7", "name": "Asura Scans", "lang": "en" }, { "id": "8", "name": "MangaDex", "lang": "en" }] } } })
                } else if q.contains("fetchSourceManga") {
                    kept.lock().unwrap().push(format!("search {}", v["variables"]["s"].as_str().unwrap_or("")));
                    if std::mem::take(&mut silent) {
                        serde_json::json!({ "errors": [{ "message": "HTTP error 522" }] })
                    } else {
                        serde_json::json!({ "data": { "fetchSourceManga": { "mangas": [{ "id": 8, "title": "Primal Hunter" }] } } })
                    }
                } else if q.contains("chapter(id") {
                    let mut c = chapter(id);
                    c["manga"] = serde_json::json!({ "id": id + 6, "source": source(id + 6) });
                    serde_json::json!({ "data": { "chapter": c } })
                } else {
                    let m = serde_json::json!({ "id": id, "title": "T", "status": "ONGOING", "source": source(id), "genre": [], "chapters": { "nodes": [chapter(id - 6)] } });
                    if q.contains("fetchMangaAndChapters") {
                        let chapters = m["chapters"]["nodes"].clone();
                        serde_json::json!({ "data": { "fetchMangaAndChapters": { "manga": m, "chapters": chapters } } })
                    } else {
                        serde_json::json!({ "data": { "manga": m } })
                    }
                };
                let _ = rq.respond(tiny_http::Response::from_data(answer.to_string().into_bytes()));
            }
        });
        (addr, sent)
    }

    fn ctx(addr: &str, linked: bool) -> Ctx {
        // No spacing between requests: what is counted here is how many there are.
        let c = Ctx { suwa: crate::suwa::Suwa::new(addr), budget: crate::budget::Budget::new(Some("0,MangaDex=0")), ..Ctx::for_test(std::env::temp_dir().join(format!("leaf-rest-{}", std::process::id()))) };
        let id = c.store().add_work("Primal Hunter", 7, "Asura Scans", 5.0, 1).unwrap();
        // Its other names were asked for already: AniList is not asked here.
        c.store().set(&format!("aliases_at:{id}"), &now_ms().to_string());
        if linked {
            c.store().add_link(id, 8, "MangaDex");
        }
        c
    }

    #[test]
    fn a_chapter_no_source_sends_is_asked_for_once_not_once_a_page() {
        let (addr, sent) = suwayomi([None, None], "/");
        let c = ctx(&addr, true);
        // Three workers at once, as the phone has.
        std::thread::scope(|s| {
            for n in 0..3 {
                let c = &c;
                s.spawn(move || assert!(c.page_for(1, n, true).is_err()));
            }
        });
        for n in 0..60 {
            assert!(c.page_for(1, n, true).is_err() && c.pages(1).is_err());
        }
        assert_eq!(*sent.lock().unwrap(), ["list 1", "list 2"], "each copy once, however often the phone asks");
        assert!(c.wants_backup(1).is_none(), "it has another copy");
        // Its rest over, it is asked for again; each rest is longer, to five minutes.
        let now = now_ms();
        assert!(c.resting(1, now + 61_000).is_none());
        c.rest(1, "x", now);
        assert!(c.resting(1, now + 119_000).is_some() && c.resting(1, now + 121_000).is_none());
        c.rest(1, "x", now);
        c.rest(1, "x", now);
        assert!(c.resting(1, now + 301_000).is_none());
        c.rested(1);
        c.rest(1, &format!("MangaDex {BUSY}"), now);
        assert!(c.resting(1, now).is_none(), "our own refusal is no failure");
    }

    #[test]
    fn a_source_whose_pictures_fail_gives_way_to_a_copy_with_as_many_pages() {
        let (addr, sent) = suwayomi([Some(60), Some(60)], "/api/1/");
        let c = ctx(&addr, true);
        let ok = (0..8).filter(|n| c.page_for(1, *n, true).is_ok()).count();
        assert_eq!(ok, 5, "from the fourth page on: {:?}", sent.lock().unwrap());
        assert!((0..3).all(|n| c.page_for(1, n, true).is_ok()), "and the first ones, asked again");
        assert_eq!(sent.lock().unwrap().iter().filter(|s| s.starts_with("list")).count(), 3, "listed twice there, once here");
    }

    #[test]
    fn a_copy_cut_otherwise_does_not_take_over_and_the_chapter_rests() {
        let (addr, sent) = suwayomi([Some(60), Some(12)], "/api/1/");
        let c = ctx(&addr, true);
        assert!((0..60).all(|n| c.page_for(1, n, true).is_err()));
        assert!(sent.lock().unwrap().len() <= 6, "{:?}", sent.lock().unwrap());
    }

    #[test]
    fn one_broken_page_rests_alone() {
        let (addr, sent) = suwayomi([Some(6), None], "/api/1/2");
        let c = ctx(&addr, false);
        for _ in 0..5 {
            for n in 0..6 {
                assert_eq!(c.page_for(1, n, true).is_ok(), n != 2, "page {n}");
            }
        }
        assert_eq!(sent.lock().unwrap().iter().filter(|s| *s == "/api/1/2").count(), 1);
    }

    #[test]
    fn a_series_on_one_source_gets_a_second_and_a_silent_one_is_asked_again() {
        let (addr, sent) = suwayomi([None, None], "/");
        let c = ctx(&addr, false);
        let id = c.store().works()[0].id;
        assert!(c.pages(1).is_err() && c.resting(1, now_ms()).is_some());
        c.compare_now(id);
        assert!(c.store().links(id).is_empty());
        assert_eq!(c.store().get(&format!("thin:{id}")).as_deref(), Some("1"), "MangaDex didn't answer: looked for again in 3 h, not tomorrow");
        c.compare_now(id);
        assert_eq!(c.store().links(id), [8], "linked");
        assert_eq!(c.store().work(id).unwrap().manga_id, 7, "and not moved");
        assert!(c.store().get(&format!("thin:{id}")).is_none());
        assert!(c.resting(1, now_ms()).is_none(), "the chapter has another to try now");
        assert!(sent.lock().unwrap().iter().all(|s| s != "search 7"), "its own source is not searched");
    }

    #[test]
    fn a_series_with_no_other_copy_is_looked_for_once_when_a_chapter_wont_come() {
        let (addr, _) = suwayomi([None, None], "/");
        let c = ctx(&addr, false);
        assert!(c.wants_backup(1).is_none(), "nothing went wrong yet");
        assert!(c.pages(1).is_err());
        assert!(c.wants_backup(1).is_some());
        assert!(c.wants_backup(1).is_none(), "once in a while");
    }
}

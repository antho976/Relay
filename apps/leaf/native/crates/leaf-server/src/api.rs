//! The phone's API, `/v1/...`, JSON in and out, pages and covers as images. Every request but
//! `/v1/ping` carries `Authorization: Bearer <token>` when a token is set.
//!
//! | Request | Answer |
//! |---|---|
//! | `GET /v1/ping` | `{"ok":true}` |
//! | `GET /v1/status` | [`Status`] |
//! | `GET /v1/library` | `[Series]` |
//! | `GET /v1/series/{id}` | [`SeriesDetail`] |
//! | `DELETE /v1/series/{id}` | unfollows |
//! | `GET /v1/series/{id}/cover` | the cover image |
//! | `GET /v1/search?q=` | `[Candidate]`: the broad sources (`LEAF_SEARCH_SOURCES`); `&all=1` every source, `&source=<name>` one; only titles with every word searched, at most 20, each source's answer kept 10 min |
//! | `GET /v1/search/sources` | [`SearchSources`]: the broad sources, asked one by one by the phone |
//! | `GET /v1/search/suggest?q=` | `{"title":…}`: AniList's title the words probably meant ("Did you mean"), or null; kept a day |
//! | `GET /v1/preview?manga_id=a,b` | a title not added yet, as [`SeriesDetail`] (id 0): the first entry that answers, asked now, kept 10 min; nothing is added. An entry already in My space answers its series (its id) |
//! | `POST /v1/follow` [`Follow`] | [`Series`] |
//! | `GET /v1/chapters/{id}/pages` | [`Pages`] |
//! | `GET /v1/chapters/{id}/pages/{n}` | the page image (WebP when Suwayomi converted it); `204` with `x-leaf-skip: 1` for a scanlator's promo page (`promo.rs`) unless `?promo=1` |
//! | `POST` / `DELETE /v1/pages/hide` [`PageHide`] | hides a page and the ones like it, for good / undoes that (`all`: every one); `{"ok":true,"count":n}` |
//! | `GET /v1/pages/hidden` | [`HiddenPages`]: how many pages were hidden by hand |
//! | `POST /v1/chapters/{id}/progress` [`Progress`] | `{"ok":true}` |
//! | `GET /v1/events` | `[Event]`, newest first; `?since=<ms>` the ones after, oldest first |
//! | `POST /v1/series/{id}/bell` [`Bell`] | turns its new-chapter notices on or off |
//! | `POST /v1/series/{id}/watch` [`Bell`] | a series only on Webtoon: one notice ("elsewhere") when another source has it |
//! | `POST /v1/series/{id}/webtoon` [`leaf_proto::WebtoonRead`] | read on Webtoon up to a number: those here marked read, later ones from another source come in read (`wt_read:{id}`); `{"ok":true,"count":n}` |
//! | `POST /v1/series/{id}/read` [`ReadBefore`] | marks every chapter below a number read (and, asked, every one from it unread) |
//! | `GET /v1/updates?days=14` | `[Update]`, chapters that arrived, newest first |
//! | `POST /v1/chapters/{id}/read` [`ChapterRead`] | marks that chapter number read or unread |
//! | `POST /v1/series/{id}/shelf` [`ShelfSet`] | puts it on a shelf |
//! | `GET /v1/series/{id}/alternatives` | `[Alternative]`: other entries for the work |
//! | `GET /v1/duplicates` | `[[a, b]]`: followed series that look like one work |
//! | `POST /v1/duplicates/dismiss` `[a, b]` | "Not the same": that pair is never suggested again |
//! | `POST /v1/series/{id}/merge` [`Merge`] | the other series made part of this one (its copies, bell, shelf and progress) |
//! | `POST /v1/series/{id}/repin` [`Repin`] | reads it from another entry; answers [`Series`] |
//! | `GET /v1/health` | `[SourceHealth]` |
//! | `GET` / `POST /v1/sources` `[SourcePref]` | `[SourceRow]`: your sources in your order, on or off; a POST keeps the whole list sent (`sources.rs`) |
//! | `GET /v1/sources/catalog` | `[name]`: sources the extension list has that can be added, kept an hour |
//! | `POST /v1/sources/add` [`SourceAdd`] | installs it and puts it last, on; answers `[SourceRow]` |
//! | `GET` / `POST /v1/backup` | the latest nightly backup / one made now (JSON) |
//! | `POST /v1/settings/anilist` [`AnilistToken`] | sets or removes the AniList token |
//! | `POST` / `DELETE /v1/chapters/{id}/download` | downloads a chapter on the server now, or removes it |
//! | `POST` / `DELETE /v1/downloads` [`DownloadIds`] | queues chapters to download (drained per source), or removes them; `{"ok":true,"count":n}` |
//! | `POST /v1/series/{id}/download` [`SeriesDownload`] | queues chapters `from`–`to`, or every unread one; `{"ok":true,"count":n}` |
//! | `GET /v1/chapters/{id}/thumb` | the chapter's picture (WebP, 240 × 180); 404 at once while there is none |
//! | `GET /v1/recs` | [`Recs`], made once a day |
//! | `GET /v1/recs/cover/{anilist_id}` | a recommendation's cover |
//! | `GET /v1/recs/tagart/{slug}` | a collection's picture (`<slug>.webp` in `LEAF_TAGART`, 640 × 360; the slug is the tag lower-cased, spaces as `-`); 404 when there is none |
//! | `POST /v1/recs/{anilist_id}/hide` | "Not interested", for good |
//! | `POST /v1/recs/tags` [`RecTag`] | fewer recommendations with a tag, or as before |
//! | `GET /v1/series/{id}/also` | `[Rec]`: "Readers also like", kept a day |
//! | `GET /v1/app/latest` | [`AppLatest`]; 404 when the server holds no app |
//! | `GET /v1/app/apk` | the app (`application/vnd.android.package-archive`) |
//! | `GET` / `POST /v1/lists` `[List]` | your own lists; a POST keeps the whole set sent, tidied, and answers it |
//! | `GET /v1/phone/files`, `PUT` / `GET /v1/phone/files/{kind}/{name}` | the phone's backup of its books (`phone.rs`) |
//! | `GET /v1/novels/search?q=` | `[NovelHit]`: novels with every word searched, each with the series of yours it is the novel of; one request to the novel site, kept 10 min (`novel.rs`) |
//! | `GET /v1/series/{id}/novel` | [`leaf_proto::NovelDetail`]: the series' novel, from the store alone; 404 when it has none |
//! | `POST /v1/series/{id}/novel` [`leaf_proto::NovelAttach`] | that novel becomes the series' (two requests to the site); answers its detail |
//! | `DELETE /v1/series/{id}/novel` | the novel leaves the series, with its text |
//! | `GET /v1/series/{id}/novel/chapters/{n}` | [`leaf_proto::NovelText`], from disk when kept; else `?now=1` fetches it at once, and without it `202` says it is on its way (put in the line) |
//! | `POST /v1/series/{id}/novel/progress` [`leaf_proto::NovelProgress`] | chapters read or unread, and the place |
//! | `POST /v1/series/{id}/novel/keep` [`leaf_proto::NovelKeep`] | chapters put in the line for the phone to save; `{"ok":true,"count":n}` |
//!
//! `/v1/library` and `/v1/series/{id}` send each series with `paid` ([`leaf_proto::PaidAhead`] or
//! null, less the chapters the series has now), `novel` ([`leaf_proto::NovelBrief`] or null), `watch` (null unless only Webtoon has it, then
//! whether `/watch` is on) and each chapter with `thumb`; `/v1/health` each source with `paused_until` and
//! `requests_today`: fields the phone's structs gain when it reads them (see leaf-proto).

use std::io::Read;
use std::sync::Arc;

use leaf_proto::{AnilistToken, AppLatest, Bell, ChapterRead, DownloadIds, Follow, HiddenPages, PageHide, Pages, Progress, ReadBefore, RecTag, Repin, SearchSources, SeriesDownload, ShelfSet, Status};
use serde::Serialize;
use tiny_http::{Header, Method, Request, Response};

use crate::autopilot::{Ctx, Scope, log};
use crate::promo::PageOut;

pub struct Api {
    pub ctx: Arc<Ctx>,
    pub token: Option<String>,
}

type Reply = Response<std::io::Cursor<Vec<u8>>>;

fn header(k: &str, v: &str) -> Header {
    Header::from_bytes(k.as_bytes(), v.as_bytes()).expect("a header")
}

fn json<T: Serialize>(v: &T) -> Reply {
    let body = serde_json::to_vec(v).unwrap_or_default();
    Response::from_data(body).with_header(header("content-type", "application/json"))
}

fn fail(code: u16, words: &str) -> Reply {
    let body = serde_json::to_vec(&serde_json::json!({ "error": words })).unwrap_or_default();
    Response::from_data(body).with_status_code(code).with_header(header("content-type", "application/json"))
}

/// A JSON answer in as few bytes as the phone can take it: `304` when it holds this one already
/// (`If-None-Match`, [`leaf_proto::body_tag`]), else gzipped when it reads that. Anything else as
/// it is: pictures are compressed already.
fn lean(reply: Reply, held: &str, takes: &str) -> Reply {
    let is_json = reply.headers().iter().any(|h| h.field.equiv("content-type") && h.value.as_str() == "application/json");
    if reply.status_code().0 != 200 || !is_json {
        return reply;
    }
    let mut headers = reply.headers().to_vec();
    let mut body = reply.into_reader().into_inner();
    let tag = leaf_proto::body_tag(&body);
    if held.split(',').any(|h| h.trim() == tag) {
        return Response::from_data(Vec::new()).with_status_code(304).with_header(header("etag", &tag));
    }
    headers.push(header("etag", &tag));
    headers.push(header("vary", "accept-encoding"));
    if body.len() > 1000 && takes.contains("gzip") {
        use std::io::Write;
        let mut z = flate2::write::GzEncoder::new(Vec::new(), flate2::Compression::default());
        if let Ok(small) = z.write_all(&body).and_then(|_| z.finish()) {
            body = small;
            headers.push(header("content-encoding", "gzip"));
        }
    }
    headers.into_iter().fold(Response::from_data(body), |r, h| r.with_header(h))
}

/// A cover no bigger than the phone draws one.
fn cover(bytes: Vec<u8>, kind: &str) -> Reply {
    match crate::squeeze::cover(&bytes) {
        Some(b) => image(b, "image/webp"),
        None => image(bytes, kind),
    }
}

fn image(bytes: Vec<u8>, kind: &str) -> Reply {
    Response::from_data(bytes).with_header(header("content-type", kind)).with_header(header("cache-control", "private, max-age=86400"))
}

fn query_param(url: &str, name: &str) -> Option<String> {
    let q = url.split_once('?')?.1;
    q.split('&').find_map(|kv| {
        let (k, v) = kv.split_once('=')?;
        (k == name).then(|| percent_decode(v))
    })
}

fn percent_decode(s: &str) -> String {
    let b = s.as_bytes();
    let mut out = Vec::with_capacity(b.len());
    let mut i = 0;
    while i < b.len() {
        match b[i] {
            b'+' => out.push(b' '),
            b'%' if i + 2 < b.len() => {
                match u8::from_str_radix(std::str::from_utf8(&b[i + 1..i + 3]).unwrap_or("zz"), 16) {
                    Ok(v) => {
                        out.push(v);
                        i += 2;
                    }
                    Err(_) => out.push(b'%'),
                }
            }
            c => out.push(c),
        }
        i += 1;
    }
    String::from_utf8_lossy(&out).into_owned()
}

/// A collection's picture: `<slug>.webp` in `dir`, for a slug of lower-case letters, digits and
/// `-` only (nothing that climbs out of the folder).
fn tagart_file(dir: &std::path::Path, slug: &str) -> Option<std::path::PathBuf> {
    let ok = !slug.is_empty() && slug.len() <= 64 && slug.bytes().all(|b| b.is_ascii_lowercase() || b.is_ascii_digit() || b == b'-') && !slug.starts_with('-');
    ok.then(|| dir.join(format!("{slug}.webp")))
}

/// Same length and same bytes, compared without stopping at the first difference, and over the
/// longer of the two so the time taken does not tell the token's length either.
fn same_secret(a: &str, b: &str) -> bool {
    let (a, b) = (a.as_bytes(), b.as_bytes());
    let diff = (0..a.len().max(b.len())).fold(0u8, |acc, i| acc | (a.get(i).copied().unwrap_or(0) ^ b.get(i).copied().unwrap_or(0xff)));
    diff == 0 && a.len() == b.len()
}

impl Api {
    pub fn handle(&self, mut req: Request) {
        let url = req.url().to_string();
        let path = url.split('?').next().unwrap_or("").to_string();
        let parts: Vec<&str> = path.trim_matches('/').split('/').collect();
        let method = req.method().clone();
        let authorised = match &self.token {
            None => true,
            Some(t) => req
                .headers()
                .iter()
                .find(|h| h.field.equiv("authorization"))
                .and_then(|h| h.value.as_str().strip_prefix("Bearer "))
                .is_some_and(|given| same_secret(given.trim(), t)),
        };
        if authorised && matches!(method, Method::Get) && parts.as_slice() == ["v1", "app", "apk"] {
            // Streamed from disk with its length (never chunked: the phone shows progress), not
            // read into memory.
            let path = self.ctx.data.join("app").join("leaf.apk");
            let _ = match std::fs::File::open(&path) {
                Ok(f) => req.respond(
                    Response::from_file(f)
                        .with_chunked_threshold(usize::MAX)
                        .with_header(header("content-type", "application/vnd.android.package-archive"))
                        .with_header(header("content-disposition", "attachment; filename=\"leaf.apk\"")),
                ),
                Err(_) => req.respond(fail(404, "no app on this server")),
            };
            return;
        }
        // The phone's backup (`phone.rs`): files in and out as bytes, not JSON.
        if authorised && parts.len() >= 3 && parts[..3] == ["v1", "phone", "files"] {
            let data = &self.ctx.data;
            let reply = match (&method, &parts[3..]) {
                (Method::Get, []) => json(&crate::phone::list(data)),
                (Method::Put, [kind, name]) => match crate::phone::put(data, kind, &percent_decode(name), req.as_reader()) {
                    Ok(n) => json(&serde_json::json!({ "ok": true, "size": n })),
                    Err((code, why)) => fail(code, &why),
                },
                (Method::Get, [kind, name]) => match crate::phone::file(data, kind, &percent_decode(name)).and_then(|p| std::fs::File::open(p).ok()) {
                    Some(f) => {
                        let _ = req.respond(Response::from_file(f).with_chunked_threshold(usize::MAX).with_header(header("content-type", "application/octet-stream")));
                        return;
                    }
                    None => fail(404, "not kept"),
                },
                _ => fail(404, "no such request"),
            };
            let _ = req.respond(reply);
            return;
        }
        let reply = if parts.as_slice() == ["v1", "ping"] {
            json(&serde_json::json!({ "ok": true }))
        } else if !authorised {
            fail(401, "this server needs its token")
        } else {
            let mut body = String::new();
            if matches!(method, Method::Post | Method::Delete) {
                let _ = req.as_reader().take(1 << 20).read_to_string(&mut body);
            }
            let reply = self.route(&method, &parts, &url, &body);
            let asked = |name: &'static str| req.headers().iter().find(|h| h.field.equiv(name)).map(|h| h.value.as_str().to_string()).unwrap_or_default();
            if matches!(method, Method::Get) { lean(reply, &asked("if-none-match"), &asked("accept-encoding")) } else { reply }
        };
        let _ = req.respond(reply);
    }

    /// A chapter that didn't come, of a series with no other copy: one is looked for now, off this
    /// request (`Ctx::wants_backup`: once in a while).
    fn look_for_backup(&self, chapter: i64) {
        if let Some(id) = self.ctx.wants_backup(chapter) {
            let c = self.ctx.clone();
            std::thread::spawn(move || crate::watch::guard(&c, "looking for another source", || c.compare_now(id)));
        }
    }

    fn route(&self, method: &Method, parts: &[&str], url: &str, body: &str) -> Reply {
        let ctx = &self.ctx;
        let id = |i: usize| parts.get(i).and_then(|s| s.parse::<i64>().ok());
        let result: Result<Reply, String> = match (method, parts) {
            (Method::Get, ["v1", "status"]) => {
                let sources = ctx.suwa.sources(&ctx.lang).map(|v| v.into_iter().map(|s| s.name).collect()).unwrap_or_default();
                let series = ctx.store().works().len() as u32;
                Ok(json(&Status { server: env!("CARGO_PKG_VERSION").into(), suwayomi: ctx.suwa.version().ok(), sources, series, anilist: ctx.anilist_on() }))
            }
            (Method::Get, ["v1", "library"]) => Ok(json(&ctx.library_json())),
            (Method::Get, ["v1", "events"]) => Ok(json(&match query_param(url, "since").and_then(|v| v.parse::<i64>().ok()) {
                Some(since) => ctx.store().events_since(since),
                None => ctx.store().events(100),
            })),
            (Method::Get, ["v1", "updates"]) => {
                let days = query_param(url, "days").and_then(|v| v.parse::<i64>().ok()).unwrap_or(14);
                Ok(json(&ctx.updates(days)))
            }
            (Method::Get, ["v1", "health"]) => Ok(json(&ctx.health())),
            (Method::Get, ["v1", "server"]) => Ok(json(&ctx.server_json())),
            (Method::Get, ["v1", "lists"]) => Ok(json(&ctx.lists())),
            (Method::Post, ["v1", "lists"]) => serde_json::from_str::<Vec<leaf_proto::List>>(body).map_err(|e| format!("lists: {e}")).map(|l| json(&ctx.set_lists(l))),
            (Method::Get, ["v1", "history"]) => Ok(json(&ctx.history(query_param(url, "since").and_then(|v| v.parse::<i64>().ok()).unwrap_or(0)))),
            (Method::Post, ["v1", "settings", "disk"]) => serde_json::from_str::<leaf_proto::DiskCap>(body).map_err(|e| format!("disk: {e}")).map(|d| {
                ctx.set_disk_cap(d.cap_gb);
                // Measured and cleaned now, off this request, rather than at the next pass.
                let c = self.ctx.clone();
                std::thread::spawn(move || c.disk_pass());
                json(&ctx.room())
            }),
            (Method::Post, ["v1", "series", _, "rating"]) => {
                let Some(i) = id(2) else { return fail(400, "bad id") };
                serde_json::from_str::<leaf_proto::Stars>(body).map_err(|e| format!("rating: {e}")).and_then(|r| ctx.set_stars(i, r.stars)).map(|_| json(&serde_json::json!({ "ok": true })))
            }
            (Method::Post, ["v1", "chapters", _, "elsewhere"]) => {
                id(2).ok_or("bad id".to_string()).and_then(|c| ctx.read_elsewhere(c)).map(|n| json(&serde_json::json!({ "ok": true, "count": n })))
            }
            (Method::Post, ["v1", "chapters", _, "read"]) => {
                let Some(c) = id(2) else { return fail(400, "bad id") };
                serde_json::from_str::<ChapterRead>(body).map_err(|e| format!("read: {e}")).and_then(|r| ctx.mark_chapter(c, r.read)).map(|_| json(&serde_json::json!({ "ok": true })))
            }
            (Method::Post, ["v1", "series", _, "shelf"]) => {
                let Some(i) = id(2) else { return fail(400, "bad id") };
                serde_json::from_str::<ShelfSet>(body).map_err(|e| format!("shelf: {e}")).and_then(|s| ctx.set_shelf(i, s.shelf.as_deref())).map(|_| json(&serde_json::json!({ "ok": true })))
            }
            (Method::Get, ["v1", "series", _, "alternatives"]) => id(2).ok_or("bad id".to_string()).and_then(|i| ctx.alternatives(i)).map(|a| json(&a)),
            (Method::Post, ["v1", "series", _, "repin"]) => {
                let Some(i) = id(2) else { return fail(400, "bad id") };
                serde_json::from_str::<Repin>(body).map_err(|e| format!("repin: {e}")).and_then(|r| ctx.repin(i, r.manga_id)).map(|s| json(&s))
            }
            (Method::Get, ["v1", "backup"]) | (Method::Post, ["v1", "backup"]) => {
                let path = if matches!(method, Method::Post) { ctx.backup_now().map(Some) } else { Ok(ctx.latest_backup()) };
                match path {
                    Ok(Some(p)) => std::fs::read(&p).map_err(|e| e.to_string()).map(|bytes| {
                        let name = p.file_name().map(|n| n.to_string_lossy().into_owned()).unwrap_or_else(|| "leaf-backup.json".into());
                        Response::from_data(bytes)
                            .with_header(header("content-type", "application/json"))
                            .with_header(header("content-disposition", &format!("attachment; filename=\"{name}\"")))
                    }),
                    Ok(None) => Err("no backup yet".to_string()),
                    Err(e) => Err(e),
                }
            }
            (Method::Post, ["v1", "settings", "anilist"]) => serde_json::from_str::<AnilistToken>(body)
                .map_err(|e| format!("anilist: {e}"))
                .map(|t| {
                    ctx.set_anilist(t.token.as_deref());
                    json(&serde_json::json!({ "ok": true, "anilist": ctx.anilist_on() }))
                }),
            (Method::Post, ["v1", "series", _, "bell"]) => {
                let Some(i) = id(2) else { return fail(400, "bad id") };
                serde_json::from_str::<Bell>(body).map_err(|e| format!("bell: {e}")).and_then(|b| ctx.set_bell(i, b.on)).map(|_| json(&serde_json::json!({ "ok": true })))
            }
            (Method::Post, ["v1", "series", _, "watch"]) => {
                let Some(i) = id(2) else { return fail(400, "bad id") };
                serde_json::from_str::<Bell>(body).map_err(|e| format!("watch: {e}")).and_then(|b| ctx.set_watch(i, b.on)).map(|_| json(&serde_json::json!({ "ok": true })))
            }
            (Method::Post, ["v1", "chapters", _, "download"]) => {
                id(2).ok_or("bad id".to_string()).and_then(|c| ctx.download(c, true)).map(|_| json(&serde_json::json!({ "ok": true })))
            }
            (Method::Delete, ["v1", "chapters", _, "download"]) => {
                id(2).ok_or("bad id".to_string()).and_then(|c| ctx.download(c, false)).map(|_| json(&serde_json::json!({ "ok": true })))
            }
            (Method::Get, ["v1", "series", _]) => id(2).ok_or("bad id".to_string()).and_then(|i| ctx.detail_json(i)).map(|d| json(&d)),
            (Method::Delete, ["v1", "series", _]) => id(2).ok_or("bad id".to_string()).and_then(|i| ctx.unfollow(i)).map(|_| json(&serde_json::json!({ "ok": true }))),
            (Method::Get, ["v1", "duplicates"]) => Ok(json(&ctx.duplicates())),
            (Method::Post, ["v1", "duplicates", "dismiss"]) => serde_json::from_str::<[i64; 2]>(body).map_err(|e| format!("dismiss: {e}")).map(|[a, b]| {
                ctx.not_duplicates(a, b);
                json(&serde_json::json!({ "ok": true }))
            }),
            (Method::Post, ["v1", "series", _, "merge"]) => {
                let Some(keep) = id(2) else { return fail(400, "bad id") };
                serde_json::from_str::<leaf_proto::Merge>(body).map_err(|e| format!("merge: {e}")).and_then(|m| ctx.merge(keep, m.other)).map(|_| json(&serde_json::json!({ "ok": true })))
            }
            (Method::Get, ["v1", "series", _, "cover"]) => {
                let manga = id(2).and_then(|i| ctx.store().work(i)).map(|w| w.manga_id);
                manga.ok_or("no such series".to_string()).and_then(|m| ctx.cover(m)).map(|(b, k)| cover(b, &k))
            }
            (Method::Get, ["v1", "covers", _]) => id(2).ok_or("bad id".to_string()).and_then(|m| ctx.cover(m)).map(|(b, k)| cover(b, &k)),
            (Method::Get, ["v1", "search"]) => match query_param(url, "q").filter(|q| !q.trim().is_empty()) {
                Some(q) => {
                    let scope = match (query_param(url, "source").filter(|s| !s.trim().is_empty()), query_param(url, "all").as_deref()) {
                        (Some(s), _) => Scope::One(s),
                        (None, Some("1")) => Scope::All,
                        _ => Scope::Broad,
                    };
                    ctx.search(q.trim(), &scope).map(|c| json(&c))
                }
                None => Err("search for what?".into()),
            },
            (Method::Get, ["v1", "search", "sources"]) => ctx.search_names(&Scope::Broad).map(|(broad, all)| json(&SearchSources { broad, all })),
            (Method::Get, ["v1", "sources"]) => ctx.source_rows().map(|r| json(&r)),
            (Method::Post, ["v1", "sources"]) => serde_json::from_str::<Vec<leaf_proto::SourcePref>>(body).map_err(|e| format!("sources: {e}")).and_then(|l| ctx.set_sources(&l)).map(|r| json(&r)),
            (Method::Get, ["v1", "sources", "catalog"]) => ctx.source_catalog().map(|r| json(&r)),
            (Method::Post, ["v1", "sources", "add"]) => serde_json::from_str::<leaf_proto::SourceAdd>(body).map_err(|e| format!("add: {e}")).and_then(|a| ctx.add_source(&a.name)).map(|r| json(&r)),
            (Method::Get, ["v1", "search", "suggest"]) => match query_param(url, "q").filter(|q| !q.trim().is_empty()) {
                Some(q) => ctx.suggest(q.trim()).map(|t| json(&serde_json::json!({ "title": t }))),
                None => Err("suggest for what?".into()),
            },
            (Method::Get, ["v1", "preview"]) => {
                let ids: Vec<i64> = query_param(url, "manga_id").unwrap_or_default().split(',').filter_map(|v| v.trim().parse().ok()).collect();
                if ids.is_empty() {
                    return fail(400, "preview what?");
                }
                ctx.preview_json(&ids).map(|v| json(&v))
            }
            (Method::Get, ["v1", "pages", "hidden"]) => Ok(json(&HiddenPages { count: ctx.hidden_count() })),
            (Method::Post, ["v1", "pages", "hide"]) => serde_json::from_str::<PageHide>(body)
                .map_err(|e| format!("hide: {e}"))
                .and_then(|h| ctx.hide_page(h.chapter, h.page))
                .map(|n| json(&serde_json::json!({ "ok": true, "count": n }))),
            (Method::Delete, ["v1", "pages", "hide"]) => serde_json::from_str::<PageHide>(body).map_err(|e| format!("hide: {e}")).map(|h| {
                let n = ctx.unhide_page(if h.all { None } else { Some((h.chapter, h.page)) });
                json(&serde_json::json!({ "ok": true, "count": n }))
            }),
            (Method::Post, ["v1", "follow"]) => serde_json::from_str::<Follow>(body)
                .map_err(|e| format!("follow: {e}"))
                .and_then(|f| ctx.follow(&f.title, &f.manga_ids).map(|s| (s, f.quiet)))
                .map(|(s, quiet)| {
                    if quiet {
                        ctx.compare_soon(s.id);
                    } else {
                        // The other sources are looked at right away, off this request.
                        let (c, id) = (self.ctx.clone(), s.id);
                        std::thread::spawn(move || c.compare_now(id));
                    }
                    json(&s)
                }),
            (Method::Post, ["v1", "series", _, "webtoon"]) => {
                let Some(i) = id(2) else { return fail(400, "bad id") };
                serde_json::from_str::<leaf_proto::WebtoonRead>(body).map_err(|e| format!("webtoon: {e}")).and_then(|r| ctx.set_webtoon_read(i, r.upto)).map(|n| json(&serde_json::json!({ "ok": true, "count": n })))
            }
            (Method::Post, ["v1", "series", _, "read"]) => {
                let Some(i) = id(2) else { return fail(400, "bad id") };
                serde_json::from_str::<ReadBefore>(body)
                    .map_err(|e| format!("read: {e}"))
                    .and_then(|r| ctx.read_before(i, r.before, r.unread_after))
                    .map(|n| json(&serde_json::json!({ "ok": true, "marked": n })))
            }
            (Method::Get, ["v1", "chapters", _, "pages"]) => {
                id(2).ok_or("bad id".to_string()).and_then(|c| ctx.pages(c).inspect_err(|_| self.look_for_backup(c)).map(|p| json(&Pages { chapter_id: c, count: p.urls.len() as u32 })))
            }
            (Method::Get, ["v1", "chapters", _, "pages", _]) => {
                let (Some(c), Some(n)) = (id(2), id(4)) else { return fail(400, "bad page") };
                let skip = query_param(url, "promo").as_deref() != Some("1");
                // How it went is noted (`rest.rs`): another copy takes over, or it is left alone a
                // while, so a source that is down is not asked again for every page.
                let got = ctx.page_for(c, n.max(0) as u32, skip);
                if got.is_err() {
                    self.look_for_backup(c);
                }
                got.map(|p| match p {
                    PageOut::Bytes(b, k) => match crate::squeeze::page(&b) {
                        Some(small) => image(small, "image/webp"),
                        None => image(b, &k),
                    },
                    PageOut::Skip => Response::from_data(Vec::new()).with_status_code(204).with_header(header("x-leaf-skip", "1")),
                })
            }
            (Method::Post, ["v1", "chapters", _, "progress"]) => {
                let Some(c) = id(2) else { return fail(400, "bad id") };
                serde_json::from_str::<Progress>(body)
                    .map_err(|e| format!("progress: {e}"))
                    .and_then(|p| ctx.progress(c, p.page, p.done))
                    .map(|_| json(&serde_json::json!({ "ok": true })))
            }
            (Method::Get, ["v1", "chapters", _, "thumb"]) => {
                let Some(c) = id(2) else { return fail(400, "bad id") };
                match ctx.thumb(c) {
                    Some(b) => Ok(image(b, "image/webp")),
                    None => return fail(404, "no picture yet"),
                }
            }
            (Method::Post, ["v1", "downloads"]) | (Method::Delete, ["v1", "downloads"]) => serde_json::from_str::<DownloadIds>(body)
                .map_err(|e| format!("downloads: {e}"))
                .and_then(|d| ctx.download_many(&d.ids, matches!(method, Method::Post)))
                .map(|n| json(&serde_json::json!({ "ok": true, "count": n }))),
            (Method::Post, ["v1", "series", _, "download"]) => {
                let Some(i) = id(2) else { return fail(400, "bad id") };
                serde_json::from_str::<SeriesDownload>(body)
                    .map_err(|e| format!("download: {e}"))
                    .and_then(|r| ctx.download_series(i, r))
                    .map(|n| json(&serde_json::json!({ "ok": true, "count": n })))
            }
            (Method::Get, ["v1", "recs"]) => Ok(json(&ctx.recs())),
            (Method::Get, ["v1", "recs", "cover", _]) => match id(3).ok_or("bad id".to_string()).and_then(|a| ctx.rec_cover(a)) {
                Err(e) if e == crate::recs::NO_COVER => return fail(404, &e),
                r => r.map(|(b, k)| cover(b, &k)),
            },
            (Method::Get, ["v1", "recs", "tagart", slug]) => match tagart_file(&ctx.tagart, slug).and_then(|p| std::fs::read(p).ok()) {
                Some(b) => Ok(image(b, "image/webp")),
                None => return fail(404, "no picture for that tag"),
            },
            (Method::Post, ["v1", "recs", "tags"]) => serde_json::from_str::<RecTag>(body).map_err(|e| format!("tags: {e}")).map(|t| {
                ctx.rec_tag(&t.tag, t.less);
                json(&serde_json::json!({ "ok": true }))
            }),
            (Method::Post, ["v1", "recs", _, "hide"]) => {
                let Some(a) = id(2) else { return fail(400, "bad id") };
                ctx.hide_rec(a);
                Ok(json(&serde_json::json!({ "ok": true })))
            }
            (Method::Get, ["v1", "novels", "search"]) => match query_param(url, "q").filter(|q| !q.trim().is_empty()) {
                Some(q) => ctx.novel_search(q.trim()).map(|h| json(&h)),
                None => Err("search for what?".into()),
            },
            (Method::Get, ["v1", "series", _, "novel"]) => {
                let Some(i) = id(2) else { return fail(400, "bad id") };
                match ctx.novel_detail(i) {
                    Err(e) if e == crate::novel::NO_NOVEL => return fail(404, &e),
                    r => r.map(|d| json(&d)),
                }
            }
            (Method::Post, ["v1", "series", _, "novel"]) => {
                let Some(i) = id(2) else { return fail(400, "bad id") };
                serde_json::from_str::<leaf_proto::NovelAttach>(body).map_err(|e| format!("novel: {e}")).and_then(|a| ctx.novel_attach(i, &a.url)).map(|d| json(&d))
            }
            (Method::Delete, ["v1", "series", _, "novel"]) => {
                let Some(i) = id(2) else { return fail(400, "bad id") };
                ctx.novel_detach(i);
                Ok(json(&serde_json::json!({ "ok": true })))
            }
            (Method::Get, ["v1", "series", _, "novel", "chapters", _]) => {
                let (Some(i), Some(n)) = (id(2), parts.get(5).and_then(|s| s.parse::<u32>().ok())) else { return fail(400, "bad chapter") };
                match ctx.novel_text(i, n, query_param(url, "now").as_deref() == Some("1")) {
                    Ok(Some(t)) => Ok(json(&t)),
                    Ok(None) => Ok(json(&serde_json::json!({ "waiting": true })).with_status_code(202)),
                    Err(e) if e == crate::novel::NO_NOVEL => return fail(404, &e),
                    Err(e) => Err(e),
                }
            }
            (Method::Post, ["v1", "series", _, "novel", "progress"]) => {
                let Some(i) = id(2) else { return fail(400, "bad id") };
                serde_json::from_str::<leaf_proto::NovelProgress>(body).map_err(|e| format!("progress: {e}")).and_then(|p| ctx.novel_progress(i, &p)).map(|_| json(&serde_json::json!({ "ok": true })))
            }
            (Method::Post, ["v1", "series", _, "novel", "keep"]) => {
                let Some(i) = id(2) else { return fail(400, "bad id") };
                serde_json::from_str::<leaf_proto::NovelKeep>(body).map_err(|e| format!("keep: {e}")).and_then(|k| ctx.novel_keep(i, k)).map(|n| json(&serde_json::json!({ "ok": true, "count": n })))
            }
            (Method::Get, ["v1", "series", _, "also"]) => id(2).ok_or("bad id".to_string()).and_then(|i| ctx.also(i)).map(|r| json(&r)),
            (Method::Get, ["v1", "app", "latest"]) => {
                let kept = std::fs::read_to_string(ctx.data.join("app").join("latest.json")).ok().and_then(|t| serde_json::from_str::<AppLatest>(&t).ok());
                match kept {
                    Some(a) => Ok(json(&a)),
                    None => return fail(404, "no app on this server"),
                }
            }
            _ => return fail(404, "no such thing"),
        };
        match result {
            Ok(r) => r,
            Err(e) => {
                log(&format!("{} {url}: {e}", method));
                // Not 502: Cloudflare puts its own page in place of an origin's 502, words and
                // all, and the phone took a source's failure for the server being down (2026-12-31).
                fail(500, &e)
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_json_answer_is_sent_once_and_small() {
        let list: Vec<String> = (0..500).map(|n| format!("Chapter {n}")).collect();
        let plain = serde_json::to_vec(&list).unwrap();
        let r = lean(json(&list), "", "gzip");
        let has = |r: &Reply, k: &'static str| r.headers().iter().find(|h| h.field.equiv(k)).map(|h| h.value.as_str().to_string());
        assert_eq!(has(&r, "content-encoding").as_deref(), Some("gzip"));
        let tag = has(&r, "etag").unwrap();
        assert_eq!(tag, leaf_proto::body_tag(&plain), "the phone works out the same from its copy");
        let small = r.into_reader().into_inner();
        assert!(small.len() * 3 < plain.len());
        let mut back = Vec::new();
        flate2::read::GzDecoder::new(&small[..]).read_to_end(&mut back).unwrap();
        assert_eq!(back, plain);
        let same = lean(json(&list), &tag, "gzip");
        assert_eq!((same.status_code().0, same.into_reader().into_inner().len()), (304, 0));
        assert!(has(&lean(json(&list), "", ""), "content-encoding").is_none(), "not to one that can't read it");
        assert_eq!(lean(fail(500, "x"), &tag, "gzip").status_code().0, 500);
    }

    #[test]
    fn every_request_that_needs_no_site_answers_without_taking_the_store_twice() {
        // Each request on a whole Ctx (an in-memory store with a series, a list, events; a
        // Suwayomi nothing answers): a lock taken twice would panic here (`store::Shared`), and
        // one waiting on another would never answer. Routes that reach AniList are left out.
        let dir = std::env::temp_dir().join(format!("leaf-api-{}", std::process::id()));
        let ctx = Arc::new(Ctx::for_test(dir.clone()));
        {
            let st = ctx.store();
            let id = st.add_work("Nano Machine", 7, "MangaDex", 12.0, 1).unwrap();
            st.add_link(id, 8, "Asura Scans");
            st.event(5, Some(id), "new", "2 new chapters of Nano Machine, up to 12");
            st.set("lists", r#"[{"name":"Next","series":[1]}]"#);
            // A novel on it, its list in hand: nothing here reaches the novel site.
            let row = crate::store::NovelRow { work_id: id, source: "NovelFull".into(), url: "/a.html".into(), site_id: "1".into(), title: "Nano Machine".into(), author: None, status: "completed".into(), added_at: 1, listed_at: 1, place: None };
            st.set_novel(&row, &[("one".into(), "One".into(), "/a/one.html".into()), ("two".into(), "Two".into(), "/a/two.html".into())]).unwrap();
        }
        let api = Api { ctx, token: None };
        let get = [
            "/v1/status", "/v1/library", "/v1/events", "/v1/events?since=0", "/v1/updates", "/v1/health", "/v1/server", "/v1/lists",
            "/v1/history", "/v1/series/1/alternatives", "/v1/backup", "/v1/series/1", "/v1/duplicates", "/v1/series/1/cover",
            "/v1/covers/7", "/v1/search/sources", "/v1/pages/hidden", "/v1/chapters/1/pages", "/v1/chapters/1/pages/0",
            "/v1/chapters/1/thumb", "/v1/recs", "/v1/recs/tagart/x", "/v1/app/latest", "/v1/sources", "/v1/sources/catalog",
            "/v1/series/1/novel", "/v1/series/1/novel/chapters/0", "/v1/series/2/novel",
        ];
        let post = [
            ("/v1/lists", r#"{"v":1,"lists":[]}"#), ("/v1/settings/disk", r#"{"gb":20}"#), ("/v1/series/1/rating", r#"{"stars":4}"#),
            ("/v1/chapters/1/elsewhere", "{}"), ("/v1/chapters/1/read", "{}"), ("/v1/series/1/shelf", r#"{"shelf":"Reading"}"#),
            ("/v1/series/1/repin", "{}"), ("/v1/backup", "{}"), ("/v1/series/1/bell", r#"{"on":true}"#), ("/v1/series/1/watch", r#"{"on":true}"#),
            ("/v1/chapters/1/download", "{}"), ("/v1/duplicates/dismiss", "[1,2]"), ("/v1/series/1/merge", r#"{"other":1}"#),
            ("/v1/pages/hide", "{}"), ("/v1/follow", "{}"), ("/v1/series/1/read", "{}"), ("/v1/chapters/1/progress", r#"{"page":1}"#),
            ("/v1/downloads", "[]"), ("/v1/series/1/download", "{}"), ("/v1/recs/1/hide", "{}"),
            ("/v1/sources", r#"[{"name":"MangaDex","on":true}]"#), ("/v1/sources/add", r#"{"name":"X"}"#), ("/v1/series/1/webtoon", r#"{"upto":23}"#),
            ("/v1/series/1/novel/progress", r#"{"read":[0],"place":{"chapter":1}}"#), ("/v1/series/1/novel/keep", r#"{"all":true}"#),
            // Not the site's own page: refused before any request.
            ("/v1/series/1/novel", r#"{"url":"https://elsewhere.example/x.html"}"#),
        ];
        let calls: Vec<(Method, String, String)> = get
            .iter()
            .map(|u| (Method::Get, u.to_string(), String::new()))
            .chain(post.iter().map(|(u, b)| (Method::Post, u.to_string(), b.to_string())))
            .chain(["/v1/chapters/1/download", "/v1/pages/hide", "/v1/downloads", "/v1/series/1/novel", "/v1/series/1"].iter().map(|u| (Method::Delete, u.to_string(), "{}".to_string())))
            .collect();
        let (tx, rx) = std::sync::mpsc::channel();
        std::thread::spawn(move || {
            for (method, url, body) in calls {
                let path = url.split('?').next().unwrap_or("").to_string();
                let parts: Vec<&str> = path.trim_matches('/').split('/').collect();
                let answered = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| api.route(&method, &parts, &url, &body).status_code().0));
                tx.send((format!("{method} {url}"), answered.map_err(|p| p.downcast_ref::<String>().cloned().unwrap_or_default()))).unwrap();
            }
        });
        let mut n = 0;
        while let Ok((call, answered)) = rx.recv_timeout(std::time::Duration::from_secs(20)) {
            if let Err(why) = &answered {
                assert!(!why.contains(crate::store::HELD_TWICE), "{call}: {why}");
            }
            n += 1;
        }
        assert_eq!(n, get.len() + post.len() + 5, "every request answered (none waits for good)");
        let _ = std::fs::remove_dir_all(dir);
    }

    #[test]
    fn query_words_decode() {
        assert_eq!(query_param("/v1/search?q=junk%20to+king", "q").as_deref(), Some("junk to king"));
        assert_eq!(query_param("/v1/search?x=1&q=caf%C3%A9", "q").as_deref(), Some("café"));
        assert_eq!(query_param("/v1/search?q=100%", "q").as_deref(), Some("100%"));
        assert_eq!(query_param("/v1/search", "q"), None);
    }

    #[test]
    fn tag_pictures_stay_in_their_folder() {
        let d = std::path::Path::new("/data/tagart");
        assert_eq!(tagart_file(d, "martial-arts"), Some(d.join("martial-arts.webp")));
        assert_eq!(tagart_file(d, "../leaf"), None);
        assert_eq!(tagart_file(d, "Murim"), None, "slugs are lower-cased by the phone");
        assert_eq!(tagart_file(d, ""), None);
        assert_eq!(tagart_file(d, "a/b"), None);
    }

    #[test]
    fn tokens_compare_whole() {
        assert!(same_secret("abc", "abc"));
        assert!(!same_secret("abc", "abd"));
        assert!(!same_secret("abc", "abcd"));
        assert!(!same_secret("abcd", "abc"));
        assert!(!same_secret("", "a"));
    }
}

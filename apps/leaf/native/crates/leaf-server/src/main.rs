//! leaf-server: Leaf's comics autopilot, beside a Suwayomi it drives.
//!
//! Settings come from the environment:
//!
//! | Variable | Default | What |
//! |---|---|---|
//! | `SUWAYOMI_URL` | `http://127.0.0.1:4567` | Suwayomi, unexposed (leaf-server is the only door) |
//! | `LEAF_BIND` | `127.0.0.1:4580` | where the phone reaches leaf-server |
//! | `LEAF_TOKEN` | none | the phone's bearer token; required unless bound to loopback |
//! | `LEAF_DATA` | `./leaf-data` | leaf-server's own record (`leaf.db`) |
//! | `LEAF_LANG` | `en` | the language of the sources searched |
//! | `LEAF_SOURCES` | `Asura Scans,MangaDex` | preferred sources, best first; their extensions are installed at start |
//! | `LEAF_EXTENSIONS_REPO` | Keiyoushi's `index.min.json` | the extension list added when Suwayomi has none |
//! | `LEAF_FLARESOLVERR` | none | a FlareSolverr's address, turned on in Suwayomi for Cloudflare-checked sources |
//! | `LEAF_AHEAD` | `1` | chapters after the last one read kept downloaded |
//! | `LEAF_DOWNLOADS` | none | Suwayomi's download folder (`mangas/`); its WebP pages are re-encoded smaller, and chapter pictures cut from them |
//! | `LEAF_WEBP_QUALITY` | `60` | the quality they are re-encoded at |
//! | `LEAF_TICK_SECS` | `3600` | how often the autopilot looks at what is due |
//! | `LEAF_SOURCE_GAP_MS` | `3000` (MangaDex `1500`, AniList `2000`) | background requests' spacing per source: `ms`, `Name=ms`, or both, comma-separated |
//! | `LEAF_REC_SOURCES` | `MangaDex,Weeb Central,MangaFire` | the sources searched to tell whether a recommendation can be read |
//! | `LEAF_REC_SEARCHES` | `80` | recommended titles looked for on them per day at most (each kept a week) |
//! | `LEAF_SEARCH_SOURCES` | `MangaDex,Asura Scans,Weeb Central,MangaFire` | the broad sources a search asks; the others only on "Search all sources" |
//! | `LEAF_TAGART` | `<LEAF_DATA>/tagart` | the collections' pictures, `<slug>.webp` (`apps/leaf/tools/tagart.sh` makes them) |
//! | `LEAF_NOVEL_AHEAD` | `30` | unread chapters of a novel kept fetched after where you are (`novel.rs`) |
//!
//! Data (`LEAF_DATA`): `leaf.db`, `backups/`, `thumbs/<chapter>.webp`, `recs/covers/`, `tagart/`,
//! `novels/<series>/<chapter>.json` (a novel's text, fetched once), and
//! `app/` (`leaf.apk` and `latest.json`, put there by `apps/leaf/tools/publish-apk.sh`).

mod anilist;
mod api;
mod autopilot;
mod budget;
mod disk;
mod lists;
mod novel;
mod phone;
mod promo;
mod rebuild;
mod recs;
mod recs_staff;
mod rest;
mod sources;
mod squeeze;
mod store;
mod suwa;
mod thumbs;
mod watch;
mod webtoon;

use std::collections::{HashMap, HashSet};
use std::path::PathBuf;
use std::sync::{Arc, Condvar, Mutex};
use std::time::Duration;

use autopilot::{Ctx, log};

fn var(name: &str, default: &str) -> String {
    std::env::var(name).ok().filter(|v| !v.trim().is_empty()).unwrap_or_else(|| default.to_string())
}

/// Whether `bind` ("127.0.0.1:4580", "[::1]:4580", "localhost:4580") listens only on this machine.
fn is_loopback(bind: &str) -> bool {
    if let Ok(a) = bind.parse::<std::net::SocketAddr>() {
        return a.ip().is_loopback();
    }
    bind.rsplit_once(':').is_some_and(|(host, _)| host.eq_ignore_ascii_case("localhost"))
}

fn main() {
    // `leaf-server restore <leaf-store-….db>`: a nightly store put back in place, with the server
    // stopped (in Docker: `docker compose stop leaf-server`, then
    // `docker compose run --rm leaf-server leaf-server restore /data/backups/leaf-store-….db`).
    let args: Vec<String> = std::env::args().collect();
    if args.get(1).map(String::as_str) == Some("restore") {
        let Some(from) = args.get(2) else {
            eprintln!("leaf-server restore <backups/leaf-store-….db>");
            std::process::exit(2);
        };
        let data = PathBuf::from(var("LEAF_DATA", "leaf-data"));
        match store::restore(std::path::Path::new(from), &data.join("leaf.db"), autopilot::now_ms()) {
            Ok(words) => println!("leaf-server: {words}"),
            Err(e) => {
                eprintln!("leaf-server: restore: {e}");
                std::process::exit(1);
            }
        }
        return;
    }
    let bind = var("LEAF_BIND", "127.0.0.1:4580");
    // Trimmed as the phone's is: a token pasted with a newline into .env still matches.
    let token = std::env::var("LEAF_TOKEN").ok().map(|t| t.trim().to_string()).filter(|t| !t.is_empty());
    let loopback = is_loopback(&bind);
    if token.is_none() && !loopback {
        eprintln!("leaf-server: LEAF_TOKEN must be set to listen on {bind}");
        std::process::exit(2);
    }
    let data = PathBuf::from(var("LEAF_DATA", "leaf-data"));
    if let Err(e) = std::fs::create_dir_all(&data) {
        eprintln!("leaf-server: {}: {e}", data.display());
        std::process::exit(2);
    }
    let store = match store::Store::open(&data.join("leaf.db")) {
        Ok(s) => s,
        Err(e) => {
            eprintln!("leaf-server: {e} (is {} writable by this user? In Docker, the host folder must be uid 1000's)", data.display());
            std::process::exit(2);
        }
    };
    let downloads = std::env::var("LEAF_DOWNLOADS").ok().filter(|v| !v.trim().is_empty()).map(PathBuf::from);
    let ctx = Arc::new(Ctx {
        suwa: suwa::Suwa::new(&var("SUWAYOMI_URL", "http://127.0.0.1:4567")),
        store: store::Shared::new(store),
        lang: var("LEAF_LANG", "en"),
        prefs: var("LEAF_SOURCES", "Asura Scans,MangaDex").split(',').map(|s| s.trim().to_string()).filter(|s| !s.is_empty()).collect(),
        roster: Mutex::new(Vec::new()),
        ahead: var("LEAF_AHEAD", "1").parse().unwrap_or(1),
        pages: Mutex::new(HashMap::new()),
        data: data.clone(),
        budget: budget::Budget::new(std::env::var("LEAF_SOURCE_GAP_MS").ok().as_deref()),
        downloads: downloads.clone(),
        thumbs: Mutex::new(HashSet::new()),
        thumbs_wanted: Mutex::new(Vec::new()),
        kick: (Mutex::new(false), Condvar::new()),
        rec_source_names: var("LEAF_REC_SOURCES", "MangaDex,Weeb Central,MangaFire").split(',').map(|s| s.trim().to_string()).filter(|s| !s.is_empty()).collect(),
        rec_searches: var("LEAF_REC_SEARCHES", "80").parse().unwrap_or(80),
        search_sources: var("LEAF_SEARCH_SOURCES", "MangaDex,Asura Scans,Weeb Central,MangaFire").split(',').map(|s| s.trim().to_string()).filter(|s| !s.is_empty()).collect(),
        search_cache: Mutex::new(HashMap::new()),
        promo: Mutex::new(promo::Seen::default()),
        preview_cache: Mutex::new(HashMap::new()),
        suggest_cache: Mutex::new(HashMap::new()),
        tagart: std::env::var("LEAF_TAGART").ok().filter(|v| !v.trim().is_empty()).map(PathBuf::from).unwrap_or_else(|| data.join("tagart")),
        started: autopilot::now_ms(),
        beat: Default::default(),
        suwa_down_since: Default::default(),
        trouble: Default::default(),
        listing: Default::default(),
        novels: novel::Mem::new(var("LEAF_NOVEL_AHEAD", "30").parse().unwrap_or(30)),
    });
    ctx.restore_pauses();
    // Your sources as set from the phone (`sources.rs`), else LEAF_SOURCES.
    ctx.load_roster();
    ctx.load_thumbs();
    ctx.load_promo();
    let tick = Duration::from_secs(var("LEAF_TICK_SECS", "3600").parse().unwrap_or(3600).max(60));

    // The autopilot: waits for Suwayomi, sets it up once, then a pass every `tick`.
    let pilot = ctx.clone();
    let quality = squeeze::quality();
    let flaresolverr = std::env::var("LEAF_FLARESOLVERR").ok().filter(|v| !v.trim().is_empty());
    let repo = var("LEAF_EXTENSIONS_REPO", suwa::KEIYOUSHI);
    // `leaf-server rebuild <leaf-backup-….json> [--force]`: a lost Suwayomi built again from a
    // nightly backup (`rebuild.rs`), with the server stopped.
    if args.get(1).map(String::as_str) == Some("rebuild") {
        let Some(from) = args.get(2) else {
            eprintln!("leaf-server rebuild <backups/leaf-backup-….json> [--force]");
            std::process::exit(2);
        };
        let force = args.iter().any(|a| a == "--force");
        let backup: serde_json::Value = match std::fs::read(from).map_err(|e| e.to_string()).and_then(|b| serde_json::from_slice(&b).map_err(|e| e.to_string())) {
            Ok(v) => v,
            Err(e) => {
                eprintln!("leaf-server: {from}: {e}");
                std::process::exit(2);
            }
        };
        // Suwayomi set up as the autopilot sets it up: answering, its settings, the extensions.
        let mut tries = 0;
        while let Err(e) = ctx.suwa.version().and_then(|_| ctx.suwa.ensure_settings(flaresolverr.as_deref())) {
            tries += 1;
            if tries > 40 {
                eprintln!("leaf-server: Suwayomi isn't answering: {e}");
                std::process::exit(1);
            }
            log(&format!("waiting for Suwayomi: {e}"));
            std::thread::sleep(Duration::from_secs(15));
        }
        match ctx.suwa.ensure_extensions(&ctx.listed(), &ctx.lang, &repo) {
            Ok((added, _)) if !added.is_empty() => log(&format!("installed {}", added.join(", "))),
            Ok(_) => {}
            Err(e) => {
                eprintln!("leaf-server: extensions: {e}");
                std::process::exit(1);
            }
        }
        match ctx.rebuild(&backup, force) {
            Ok(r) => {
                println!("leaf-server: {} series found again, {} chapters marked read", r.found, r.marked);
                for m in &r.missing {
                    println!("  not rebuilt: {m}");
                }
            }
            Err(e) => {
                eprintln!("leaf-server: rebuild: {e}");
                std::process::exit(1);
            }
        }
        return;
    }
    std::thread::spawn(move || {
        let mut ready = false;
        let mut extensions_in = false;
        let mut next_pass = std::time::Instant::now();
        loop {
            pilot.beat();
            // Suwayomi went away during a pass (`Ctx::suwa_down`): wait for it and set it up again.
            if ready && pilot.suwa_down() {
                ready = false;
            }
            if !ready {
                match pilot.suwa.version().and_then(|v| pilot.suwa.ensure_settings(flaresolverr.as_deref()).map(|_| v)) {
                    Ok(v) => {
                        log(&format!("Suwayomi {v} is ready"));
                        pilot.suwa_answered(true);
                        ready = true;
                    }
                    Err(e) => {
                        pilot.suwa_answered(false);
                        log(&format!("waiting for Suwayomi: {e}"));
                        std::thread::sleep(Duration::from_secs(15));
                        continue;
                    }
                }
            }
            // Until every preferred source's extension is in: a list that failed to load (no
            // network yet) is tried again a minute later rather than an hour.
            if !extensions_in {
                match pilot.suwa.ensure_extensions(&pilot.listed(), &pilot.lang, &repo) {
                    Ok((added, missing)) => {
                        if !added.is_empty() {
                            log(&format!("installed {}", added.join(", ")));
                        }
                        // A name the list lacks is a setting to fix, not something a retry mends.
                        if !missing.is_empty() {
                            log(&format!("LEAF_SOURCES: no extension called {} in the extension list", missing.join(", ")));
                        }
                        pilot.note_extensions(Some(&missing), false);
                        extensions_in = true;
                    }
                    Err(e) => {
                        log(&format!("extensions: {e}"));
                        pilot.note_extensions(None, true);
                    }
                }
            }
            // The pass keeps its own pace while the extensions are retried every minute: a source
            // down for a while must not count three failures in three minutes.
            if std::time::Instant::now() >= next_pass {
                // A panic in the pass is told and the next pass comes as usual (`watch::guard`).
                watch::guard(&pilot, "the pass", || pilot.tick());
                if let Some(root) = &downloads {
                    watch::guard(&pilot, "re-encoding pages", || {
                        let st = &pilot.store;
                        let lock = || st.lock();
                        let s = squeeze::pass(root, quality, &mut |k| lock().get(&format!("sq:{k}")).is_some(), &mut |k| lock().set(&format!("sq:{k}"), "1"));
                        if s.pages > 0 {
                            log(&format!("pages re-encoded: {} ({} MB to {} MB)", s.pages, s.before >> 20, s.after >> 20));
                        }
                        // Marks of pages deleted since. Never on an empty walk: a folder not
                        // mounted would otherwise send every page through again.
                        if !s.seen.is_empty() {
                            let gone = lock().keep_only("sq:", &s.seen);
                            if gone > 0 {
                                log(&format!("re-encode marks of {gone} pages gone let go of"));
                            }
                        }
                    });
                }
                pilot.beat();
                next_pass = std::time::Instant::now() + tick;
                // Suwayomi gone: ask for it again within a minute rather than an hour.
                if pilot.suwa_down() {
                    next_pass = std::time::Instant::now() + Duration::from_secs(60);
                }
            }
            let wait = next_pass.saturating_duration_since(std::time::Instant::now());
            std::thread::sleep(if extensions_in { wait } else { wait.min(Duration::from_secs(60)) });
        }
    });

    // The download line and the pictures asked for: every minute, or at once when woken.
    let line = ctx.clone();
    std::thread::spawn(move || {
        loop {
            line.wait_for_work(Duration::from_secs(60));
            watch::guard(&line, "the download line", || line.drain());
            watch::guard(&line, "chapter pictures", || line.wanted_thumbs());
        }
    });

    // The novels' line (`novel.rs`): chapters of text fetched one by one, each through the novel
    // site's budget; every minute, or at once when woken. Suwayomi has no part in it.
    let novels = ctx.clone();
    std::thread::spawn(move || {
        loop {
            watch::guard(&novels, "the novels' line", || novels.novel_line());
            novels.novel_wait(Duration::from_secs(60));
        }
    });

    // The watch: every five minutes, what went wrong is posted once as a notice (`watch.rs`); an
    // autopilot stuck for hours ends the process, and Docker starts it again.
    let watcher = ctx.clone();
    std::thread::spawn(move || {
        loop {
            std::thread::sleep(Duration::from_secs(300));
            let mut stuck = false;
            watch::guard(&watcher, "the watch", || stuck = watcher.watch_pass());
            if stuck {
                log("the autopilot hasn't moved in hours: ending, to be started again");
                std::process::exit(3);
            }
        }
    });

    let server = match tiny_http::Server::http(&bind) {
        Ok(s) => Arc::new(s),
        Err(e) => {
            eprintln!("leaf-server: {bind}: {e}");
            std::process::exit(2);
        }
    };
    log(&format!("listening on {bind}"));
    let api = Arc::new(api::Api { ctx, token });
    // A few workers: a page fetched from a slow source must not hold up the library.
    let workers: Vec<_> = (0..8)
        .map(|_| {
            let (server, api) = (server.clone(), api.clone());
            std::thread::spawn(move || {
                for req in server.incoming_requests() {
                    // A request that panics is dropped (tiny_http answers 500); the worker lives.
                    watch::guard(&api.ctx, "a request", || api.handle(req));
                }
            })
        })
        .collect();
    for w in workers {
        let _ = w.join();
    }
}

#[cfg(test)]
mod tests {
    use super::is_loopback;

    #[test]
    fn only_this_machine_counts_as_loopback() {
        assert!(is_loopback("127.0.0.1:4580"));
        assert!(is_loopback("[::1]:4580"));
        assert!(is_loopback("localhost:4580"));
        assert!(!is_loopback("0.0.0.0:4580"));
        assert!(!is_loopback("127.example.com:4580"), "a name that starts like an address is not one");
        assert!(!is_loopback("localhost.example.com:4580"));
    }
}

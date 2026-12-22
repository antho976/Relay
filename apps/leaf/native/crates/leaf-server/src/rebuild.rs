//! A lost Suwayomi built again from a nightly backup: `leaf-server rebuild <leaf-backup-….json>`,
//! with leaf-server itself stopped (in Docker: `docker compose stop leaf-server`, then
//! `docker compose run --rm leaf-server leaf-server rebuild /data/backups/leaf-backup-….json`).
//!
//! Suwayomi keeps what is read; leaf-server keeps the series and which manga each is pinned to.
//! When Suwayomi's data is gone, every manga id in leaf-server points at nothing (or, once the
//! library fills again, at another series). The rebuild:
//!
//! - refuses while Suwayomi still knows most of the series (nothing is lost), unless `--force`;
//! - moves every series off its old id first (`Store::park_works`), so no old id is mistaken for
//!   a new one, and drops the linked copies (the comparison finds them again);
//! - looks each series up on its own source by its title, then its other titles, through the
//!   source's budget (waiting out a pause rather than giving up), and takes the result at the
//!   same address on the source (`url`, in backups since 2026-11-28), else the one with the same
//!   title;
//! - adds it to Suwayomi's library, fetches its chapters, marks read the chapters the backup says
//!   were read, and pins the series to it.
//!
//! Series ids stay the same, so the phone's lists, stars and bells hold; chapter ids are new, so
//! the phone's downloads of the old ones are not found again.

use serde_json::Value;

use crate::autopilot::{Ctx, PAUSED, log, now_ms};
use crate::budget::Lane;

/// A series as a backup has it.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Entry {
    pub title: String,
    pub source: String,
    /// Its manga id in the Suwayomi that was lost.
    pub manga_id: i64,
    /// Its address on the source, when the backup has it.
    pub url: Option<String>,
    pub read: Vec<f64>,
    pub aliases: Vec<String>,
}

/// The series in a backup (`leaf_backup` 1 or 2).
pub fn entries(backup: &Value) -> Result<Vec<Entry>, String> {
    if !backup["leaf_backup"].is_number() {
        return Err("that isn't a Leaf backup (leaf-backup-….json)".into());
    }
    let strs = |v: &Value| v.as_array().into_iter().flatten().filter_map(|s| s.as_str().map(str::to_string)).collect::<Vec<_>>();
    Ok(backup["series"]
        .as_array()
        .into_iter()
        .flatten()
        .filter_map(|s| {
            Some(Entry {
                title: s["title"].as_str()?.to_string(),
                source: s["source"].as_str()?.to_string(),
                manga_id: s["manga_id"].as_i64().unwrap_or(0),
                url: s["url"].as_str().filter(|u| !u.is_empty()).map(str::to_string),
                read: s["read"].as_array().into_iter().flatten().filter_map(Value::as_f64).collect(),
                aliases: strs(&s["aliases"]),
            })
        })
        .collect())
}

/// A search result, with its address on the source.
#[derive(Clone, Debug, PartialEq)]
pub struct Candidate {
    pub id: i64,
    pub title: String,
    pub url: Option<String>,
}

/// The result that is the entry's series: at the same address on the source, else the first whose
/// title is the entry's title or one of its other titles (as titles are compared,
/// [`leaf_proto::norm_title`]). None rather than a guess.
pub fn pick(e: &Entry, found: &[Candidate]) -> Option<i64> {
    if let Some(url) = &e.url
        && let Some(c) = found.iter().find(|c| c.url.as_deref() == Some(url.as_str()))
    {
        return Some(c.id);
    }
    let names: Vec<String> = std::iter::once(&e.title).chain(&e.aliases).map(|t| leaf_proto::norm_title(t)).filter(|t| !t.is_empty()).collect();
    found.iter().find(|c| names.contains(&leaf_proto::norm_title(&c.title))).map(|c| c.id)
}

/// Suwayomi still has most of the series as they were (`known` of `works` found at their ids
/// with their titles): nothing was lost, and a rebuild would only scramble what works.
pub fn still_there(known: usize, works: usize) -> bool {
    works > 0 && known * 2 > works
}

/// What a rebuild did.
#[derive(Debug, Default)]
pub struct Rebuilt {
    pub found: usize,
    pub marked: usize,
    /// Series not found again, with why.
    pub missing: Vec<String>,
}

/// The note on a series a rebuild didn't find again (no source named: the page shows it).
pub const LOST_NOTE: &str = "Not found again after the server was rebuilt: use Wrong series? to choose its entry";

/// Results looked at per search.
const PER_SEARCH: usize = 8;

impl Ctx {
    /// A request to `source` in the background lane that waits out a pause or the day's share
    /// rather than giving up: a rebuild has all the time it needs.
    fn patient<T>(&self, source: &str, f: impl Fn() -> Result<T, String>) -> Result<T, String> {
        loop {
            match self.ask(source, Lane::Back, &f) {
                Err(e) if e.starts_with(PAUSED) => {
                    log(&format!("rebuild: {source} asks for a pause; waiting ({e})"));
                    std::thread::sleep(std::time::Duration::from_secs(60));
                }
                r => return r,
            }
        }
    }

    /// One series found again and pinned: how many chapters were marked read. Else why not, and
    /// whether it was pinned all the same (its read chapters not marked).
    fn rebuild_one(&self, w: &crate::store::Work, e: &Entry, sources: &[(String, String)]) -> Result<usize, (String, bool)> {
        let Some(source_id) = sources.iter().find(|(name, _)| *name == w.source).map(|(_, id)| id.clone()) else {
            return Err((format!("its source ({}) isn't installed", w.source), false));
        };
        let mut new_id = None;
        for q in std::iter::once(&e.title).chain(e.aliases.iter()).take(3) {
            let found = match self.patient(&w.source, || self.suwa.search(&source_id, q)) {
                Ok(f) => f,
                Err(err) => {
                    log(&format!("rebuild: searching {} for {q}: {err}", w.source));
                    continue;
                }
            };
            // Addresses come from Suwayomi's own record of each result: no site is asked.
            let cands: Vec<Candidate> = found.into_iter().take(PER_SEARCH).map(|f| Candidate { url: self.suwa.manga_url(f.id).ok(), id: f.id, title: f.title }).collect();
            new_id = pick(e, &cands);
            if new_id.is_some() {
                break;
            }
        }
        let id = new_id.ok_or_else(|| (format!("not found on {}", w.source), false))?;
        self.suwa.set_in_library(id, true).map_err(|err| (err, false))?;
        let m = self.patient(&w.source, || self.suwa.refresh(id)).map_err(|err| (format!("its chapters didn't load: {err}"), false))?;
        self.store().move_work(w.id, id, &w.source, now_ms()).map_err(|err| (err, false))?;
        self.store().del(&format!("parked:{}", w.id));
        let read: Vec<i64> = m.chapters.iter().filter(|c| e.read.contains(&c.number)).map(|c| c.id).collect();
        if !read.is_empty() {
            self.suwa.mark(&read, Some(true), None).map_err(|err| (format!("found, but its read chapters weren't marked: {err}"), true))?;
        }
        Ok(read.len())
    }

    pub fn rebuild(&self, backup: &Value, force: bool) -> Result<Rebuilt, String> {
        let entries = entries(backup)?;
        let works = self.store().works();
        let known = works.iter().filter(|w| self.suwa.manga(w.manga_id).is_ok_and(|m| leaf_proto::same_work(&m.title, &w.title))).count();
        if still_there(known, works.len()) && !force {
            return Err(format!("Suwayomi still has {known} of the {} series where they were: nothing to rebuild (--force to rebuild anyway)", works.len()));
        }
        let sources: Vec<(String, String)> = self.suwa.sources(&self.lang)?.into_iter().map(|s| (s.name, s.id)).collect();
        self.store().park_works();
        let mut out = Rebuilt::default();
        for (n, w) in works.iter().enumerate() {
            let e = entries
                .iter()
                .find(|e| e.manga_id == w.manga_id && e.source == w.source)
                .or_else(|| entries.iter().find(|e| e.source == w.source && leaf_proto::norm_title(&e.title) == leaf_proto::norm_title(&w.title)))
                .cloned()
                .unwrap_or_else(|| Entry { title: w.title.clone(), source: w.source.clone(), aliases: self.store().aliases(w.id), ..Default::default() });
            match self.rebuild_one(w, &e, &sources) {
                Ok(read) => {
                    out.found += 1;
                    out.marked += read;
                    log(&format!("rebuild {}/{}: {} ({read} read)", n + 1, works.len(), w.title));
                }
                Err((why, moved)) => {
                    out.missing.push(format!("{}: {why}", w.title));
                    // Still parked: kept listed, with what was read, for "Wrong series?".
                    if !moved {
                        self.store().set(&format!("parked:{}", w.id), &serde_json::to_string(&e.read).unwrap_or_default());
                        self.store().set_note(w.id, Some(LOST_NOTE));
                    }
                }
            }
        }
        Ok(out)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn entry() -> Entry {
        Entry { title: "The Nano Machine".into(), source: "Asura Scans".into(), manga_id: 7, url: Some("/manga/nano-123".into()), read: vec![1.0, 2.0], aliases: vec!["Nano Mashin".into()] }
    }

    fn cand(id: i64, title: &str, url: Option<&str>) -> Candidate {
        Candidate { id, title: title.into(), url: url.map(str::to_string) }
    }

    #[test]
    fn a_backup_gives_each_series_with_what_was_read() {
        let b = serde_json::json!({ "leaf_backup": 2, "series": [
            { "title": "Nano Machine", "source": "Asura Scans", "manga_id": 7, "url": "/manga/nano-123", "read": [1.0, 2.5], "aliases": ["Nano Mashin"] },
            { "title": "Old one", "source": "MangaDex", "manga_id": 9, "read": [] },
            { "source": "MangaDex" },
        ]});
        let e = entries(&b).unwrap();
        assert_eq!(e.len(), 2, "a series without a title is skipped");
        assert_eq!((e[0].url.as_deref(), e[0].read.as_slice(), e[0].aliases.as_slice()), (Some("/manga/nano-123"), &[1.0, 2.5][..], &["Nano Mashin".to_string()][..]));
        assert_eq!(e[1].url, None, "backups before 2026-11-28 have no address");
        assert!(entries(&serde_json::json!({ "series": [] })).is_err(), "not a backup");
    }

    #[test]
    fn the_same_address_wins_then_the_same_title_and_never_a_guess() {
        let e = entry();
        let found = [cand(1, "Nano Machine", Some("/manga/nano-999")), cand(2, "Nano Machine (Official)", Some("/manga/nano-123"))];
        assert_eq!(pick(&e, &found), Some(2), "the address is the series, whatever the title says");
        let no_url = Entry { url: None, ..e.clone() };
        assert_eq!(pick(&no_url, &found), Some(1), "\"The\" and case aside, the same title");
        assert_eq!(pick(&no_url, &[cand(3, "nano mashin", None)]), Some(3), "or one of its other titles");
        assert_eq!(pick(&no_url, &[cand(4, "Nano Machine Returns", None), cand(5, "Machine", None)]), None);
    }

    #[test]
    fn a_suwayomi_that_still_knows_most_series_is_not_rebuilt() {
        assert!(still_there(150, 176));
        assert!(!still_there(3, 176), "a few found by chance among new ids: lost");
        assert!(!still_there(0, 0), "nothing followed: nothing to keep");
    }

    #[test]
    fn a_series_not_found_again_stays_listed_with_what_was_read_and_is_told() {
        // A Suwayomi with no source installed: nothing is found again (review 2026-11-28, N3:
        // such a series was left at minus its id, gone from the library and failing every pass).
        let (addr, _) = crate::promo::tests::fake_suwayomi(Vec::new());
        let dir = std::env::temp_dir().join(format!("leaf-rebuild-{}", std::process::id()));
        let c = Ctx { suwa: crate::suwa::Suwa::new(&addr), ..Ctx::for_test(dir) };
        let a = c.store().add_work("Nano Machine", 7, "Asura Scans", 12.0, 1).unwrap();
        let backup = serde_json::json!({ "leaf_backup": 2, "series": [{ "title": "Nano Machine", "source": "Asura Scans", "manga_id": 7, "read": [1.0, 2.0] }] });
        let r = c.rebuild(&backup, false).unwrap();
        assert_eq!((r.found, r.missing.len()), (0, 1), "{:?}", r.missing);
        // Listed with its note, and its page opens: "Wrong series?" can pin it again.
        let lib = c.library_json();
        assert_eq!((lib[0]["id"].as_i64(), lib[0]["note"].as_str()), (Some(a), Some(LOST_NOTE)));
        assert!(c.detail_json(a).is_ok());
        assert_eq!(c.parked_read(a), vec![1.0, 2.0], "what was read, for the move to carry");
        // The next backup still says what was read, and the watch tells it.
        assert_eq!(c.backup_json().unwrap()["series"][0]["read"], serde_json::json!([1.0, 2.0]));
        assert!(crate::watch::alarms(&c.readings(now_ms(), false)).iter().any(|al| al.key == "lost"));
    }

    #[test]
    fn parked_series_take_no_id_a_new_one_could_have() {
        let s = crate::store::Store::in_memory();
        let a = s.add_work("A", 1, "MangaDex", 1.0, 0).unwrap();
        let b = s.add_work("B", 2, "MangaDex", 1.0, 0).unwrap();
        s.add_link(a, 3, "Asura Scans");
        s.park_works();
        assert!(s.links(a).is_empty(), "linked copies go: their ids are as lost");
        // B's new manga is A's old id: free, since A was parked.
        s.move_work(b, 1, "MangaDex", 5).unwrap();
        assert_eq!(s.work(b).unwrap().manga_id, 1);
        assert!(s.work(a).unwrap().manga_id < 0);
    }
}

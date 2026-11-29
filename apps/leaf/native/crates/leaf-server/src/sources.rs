//! Your sources, managed from the phone (features.md #3, 2026-11-28): the order they are preferred
//! in, which are on, and new ones added from the extension list, so a site that dies or a new one
//! needs no edit of `.env` and no restart. Kept in kv `sources` (the whole list, JSON); until the
//! owner changes it, `LEAF_SOURCES` (all on).
//!
//! - **Order** is what `best` and `decide` prefer ([`Ctx::prefs`]).
//! - **Off**: neither searched nor compared ([`Ctx::active_sources`]); series on it stay and are
//!   refreshed until it fails, then move as any series does.
//! - **Add**: only names from Suwayomi's extension list (the configured repo, never a typed address),
//!   in the server's language, not adult. An added source joins the daily comparisons: up to three
//!   searches per series a day, spread by `plan`, inside its `budget::limits_for` row.

use leaf_proto::{SourcePref, SourceRow};

use crate::autopilot::{Ctx, log, now_ms};

const KEY: &str = "sources";
/// The extension list is asked again after this long.
const CATALOG_KEEP_MS: i64 = 3_600_000;

/// The sources on, in their order.
pub fn prefs_of(roster: &[SourcePref]) -> Vec<String> {
    roster.iter().filter(|p| p.on).map(|p| p.name.clone()).collect()
}

/// The rows the phone shows: your list in its order (installed or not), then the others
/// installed, on.
pub fn rows(roster: &[SourcePref], installed: &[String]) -> Vec<SourceRow> {
    let is = |a: &str, b: &str| a.trim().eq_ignore_ascii_case(b.trim());
    let mut out: Vec<SourceRow> = roster.iter().map(|p| SourceRow { name: p.name.clone(), on: p.on, installed: installed.iter().any(|i| is(i, &p.name)) }).collect();
    for i in installed {
        if !roster.iter().any(|p| is(&p.name, i)) {
            out.push(SourceRow { name: i.clone(), on: true, installed: true });
        }
    }
    out
}

/// A list sent by the phone, kept to what it may say: each name once (as first sent), only names
/// you listed before or installed ones, and at least one on.
pub fn tidy(sent: &[SourcePref], before: &[SourcePref], installed: &[String]) -> Result<Vec<SourcePref>, String> {
    let is = |a: &str, b: &str| a.trim().eq_ignore_ascii_case(b.trim());
    let mut out: Vec<SourcePref> = Vec::new();
    for p in sent {
        let name = p.name.trim();
        if name.is_empty() || out.iter().any(|o| is(&o.name, name)) {
            continue;
        }
        if !before.iter().any(|b| is(&b.name, name)) && !installed.iter().any(|i| is(i, name)) {
            continue;
        }
        out.push(SourcePref { name: name.to_string(), on: p.on });
    }
    if !out.iter().any(|p| p.on) {
        return Err("Keep at least one source on".into());
    }
    Ok(out)
}

impl Ctx {
    /// The list kept, else `LEAF_SOURCES` all on (called once at start).
    pub fn load_roster(&self) {
        let kept: Option<Vec<SourcePref>> = self.store().get(KEY).and_then(|v| serde_json::from_str(&v).ok());
        let r = kept.unwrap_or_else(|| self.prefs.iter().map(|n| SourcePref { name: n.clone(), on: true }).collect());
        *self.roster.lock().unwrap_or_else(|p| p.into_inner()) = r;
    }

    pub fn roster(&self) -> Vec<SourcePref> {
        self.roster.lock().unwrap_or_else(|p| p.into_inner()).clone()
    }

    /// Source names in the order you prefer them, the ones on ("Asura Scans", "MangaDex").
    pub fn prefs(&self) -> Vec<String> {
        let r = self.roster.lock().unwrap_or_else(|p| p.into_inner());
        if r.is_empty() { self.prefs.clone() } else { prefs_of(&r) }
    }

    /// Every name you listed, on or off: the extensions to keep installed.
    pub fn listed(&self) -> Vec<String> {
        let r = self.roster();
        if r.is_empty() { self.prefs.clone() } else { r.into_iter().map(|p| p.name).collect() }
    }

    /// Whether you turned `name` off.
    pub fn is_off(&self, name: &str) -> bool {
        self.roster.lock().unwrap_or_else(|p| p.into_inner()).iter().any(|p| !p.on && p.name.trim().eq_ignore_ascii_case(name.trim()))
    }

    /// The sources installed and on: what searches and comparisons ask.
    pub fn active_sources(&self) -> Result<Vec<crate::suwa::Source>, String> {
        Ok(self.suwa.sources(&self.lang)?.into_iter().filter(|s| !self.is_off(&s.name)).collect())
    }

    fn installed_names(&self) -> Result<Vec<String>, String> {
        Ok(self.suwa.sources(&self.lang)?.into_iter().map(|s| s.name).collect())
    }

    /// `GET /v1/sources`.
    pub fn source_rows(&self) -> Result<Vec<SourceRow>, String> {
        Ok(rows(&self.roster(), &self.installed_names()?))
    }

    /// `POST /v1/sources`: the whole list, in its order.
    pub fn set_sources(&self, sent: &[SourcePref]) -> Result<Vec<SourceRow>, String> {
        let installed = self.installed_names()?;
        let before = self.roster();
        let mut list = tidy(sent, &before, &installed)?;
        // A source installed but left out of what was sent keeps its place at the end, on: the
        // phone's list is what it showed.
        for r in rows(&before, &installed) {
            if !list.iter().any(|p| p.name.eq_ignore_ascii_case(&r.name)) && r.installed {
                list.push(SourcePref { name: r.name, on: r.on });
            }
        }
        self.keep_roster(list.clone());
        log(&format!("sources: {}", list.iter().map(|p| if p.on { p.name.clone() } else { format!("({})", p.name) }).collect::<Vec<_>>().join(", ")));
        Ok(rows(&list, &installed))
    }

    fn keep_roster(&self, list: Vec<SourcePref>) {
        self.store().set(KEY, &serde_json::to_string(&list).unwrap_or_default());
        *self.roster.lock().unwrap_or_else(|p| p.into_inner()) = list;
    }

    /// `GET /v1/sources/catalog`: the sources that can be added, kept an hour.
    pub fn source_catalog(&self) -> Result<Vec<String>, String> {
        let now = now_ms();
        let kept = self.store().get("sources_catalog");
        if let Some(v) = kept
            && let Some((at, list)) = v.split_once('|')
            && at.parse::<i64>().is_ok_and(|at| now - at < CATALOG_KEEP_MS)
            && let Ok(names) = serde_json::from_str::<Vec<String>>(list)
        {
            return Ok(names);
        }
        let names = self.suwa.extension_names(&self.lang)?;
        self.store().set("sources_catalog", &format!("{now}|{}", serde_json::to_string(&names).unwrap_or_default()));
        Ok(names)
    }

    /// `POST /v1/sources/add`: installs the extension and puts the source last, on.
    pub fn add_source(&self, name: &str) -> Result<Vec<SourceRow>, String> {
        let name = name.trim();
        let catalog = self.suwa.extension_names(&self.lang)?;
        let Some(name) = catalog.iter().find(|n| n.eq_ignore_ascii_case(name)).cloned() else {
            return Err("That source isn't in your server's extension list".into());
        };
        let repo = std::env::var("LEAF_EXTENSIONS_REPO").ok().filter(|v| !v.trim().is_empty()).unwrap_or_else(|| crate::suwa::KEIYOUSHI.to_string());
        let (_, missing) = self.suwa.ensure_extensions(std::slice::from_ref(&name), &self.lang, &repo)?;
        if !missing.is_empty() {
            return Err("That source isn't in your server's extension list".into());
        }
        self.store().del("sources_catalog");
        let mut list = self.roster();
        if list.is_empty() {
            list = self.prefs.iter().map(|n| SourcePref { name: n.clone(), on: true }).collect();
        }
        if !list.iter().any(|p| p.name.eq_ignore_ascii_case(&name)) {
            list.push(SourcePref { name: name.clone(), on: true });
        }
        self.keep_roster(list.clone());
        log(&format!("sources: added {name}"));
        Ok(rows(&list, &self.installed_names()?))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn p(name: &str, on: bool) -> SourcePref {
        SourcePref { name: name.into(), on }
    }

    #[test]
    fn the_order_is_the_preference_and_off_ones_are_left_out() {
        assert_eq!(prefs_of(&[p("Asura Scans", true), p("Dead", false), p("MangaDex", true)]), ["Asura Scans", "MangaDex"]);
    }

    #[test]
    fn rows_are_your_list_then_the_others_installed() {
        let installed = vec!["MangaDex".to_string(), "Asura Scans".to_string(), "Extra".to_string()];
        let r = rows(&[p("Asura Scans", true), p("Gone", true), p("mangadex", false)], &installed);
        let names: Vec<(&str, bool, bool)> = r.iter().map(|r| (r.name.as_str(), r.on, r.installed)).collect();
        assert_eq!(names, [("Asura Scans", true, true), ("Gone", true, false), ("mangadex", false, true), ("Extra", true, true)]);
    }

    #[test]
    fn a_sent_list_keeps_known_names_once_and_one_on() {
        let before = [p("Asura Scans", true), p("Gone", true)];
        let installed = vec!["Asura Scans".to_string(), "MangaDex".to_string()];
        let sent = [p("MangaDex", true), p(" asura scans ", false), p("Asura Scans", true), p("Typed Site", true), p("Gone", false), p("", true)];
        let t = tidy(&sent, &before, &installed).unwrap();
        assert_eq!(t, [p("MangaDex", true), p("asura scans", false), p("Gone", false)], "a name never listed nor installed is not taken");
        assert!(tidy(&[p("MangaDex", false)], &before, &installed).is_err(), "never all off");
    }

    #[test]
    fn the_list_is_kept_and_read_back_and_starts_as_leaf_sources() {
        let dir = std::env::temp_dir().join(format!("leaf-sources-{}", std::process::id()));
        let mut c = Ctx::for_test(dir.clone());
        c.prefs = vec!["Asura Scans".into(), "MangaDex".into()];
        c.load_roster();
        assert_eq!(c.prefs(), ["Asura Scans", "MangaDex"]);
        c.keep_roster(vec![p("MangaDex", true), p("Asura Scans", false)]);
        assert!(c.is_off("asura scans"));
        assert_eq!(c.prefs(), ["MangaDex"]);
        assert_eq!(c.listed(), ["MangaDex", "Asura Scans"]);
        c.load_roster();
        assert_eq!(c.roster(), [p("MangaDex", true), p("Asura Scans", false)], "kept across a restart");
        let _ = std::fs::remove_dir_all(dir);
    }
}

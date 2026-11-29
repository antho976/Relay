//! Auto downloads take new chapters as they arrive (features.md #1, 2026-11-28): the night run
//! ([`crate::smart`]) keeps the series it ranked; about hourly, Android's chapters job
//! (`LeafChaptersJob`) asks here whether a chapter of one of them came since the last run, and if
//! so the same run puts it in line now instead of after midnight, within the room, the chapters
//! per series and the Wi-Fi rule. `LeafLineJob` then saves it while Leaf is closed.
//!
//! What it asks: `/v1/updates` of the last two days (the server's own record, no site), and only
//! when something came the run's usual questions. Pages come through the server's line within each
//! source's budget, as tonight's would: the same chapters, earlier.

use std::path::Path;

use leaf_proto::Update;

use crate::net::Client;
use crate::offline::Saver;
use crate::smart::{self, JobConfig, Night, SmartPrefs};

/// Series with chapters not read that arrived after `since` (ms), among `ranked` (all of them
/// when nothing was ranked yet: the run ranks for itself).
pub fn fresh(updates: &[Update], ranked: &[i64], since: i64) -> Vec<i64> {
    let mut out: Vec<i64> = updates.iter().filter(|u| u.at > since && !u.read && (ranked.is_empty() || ranked.contains(&u.series))).map(|u| u.series).collect();
    out.sort_unstable();
    out.dedup();
    out
}

/// Why nothing is put in line now, or `None` to look.
pub fn hold(prefs: &SmartPrefs, unmetered: bool) -> Option<&'static str> {
    if !prefs.on {
        Some("off")
    } else if prefs.wifi_only && !unmetered {
        Some("waiting for Wi-Fi")
    } else {
        None
    }
}

/// Since when arrivals are new: the last run's time, or the last top-up's.
pub fn since(n: &Night) -> i64 {
    n.at.max(n.topped_at)
}

/// The chapters job's look (`nativeArrived`): what it did, in words for the log.
pub fn arrived(data: &Path, now_ms: i64, unmetered: bool) -> String {
    let config: JobConfig = std::fs::read(data.join("config.json")).ok().and_then(|b| serde_json::from_slice(&b).ok()).unwrap_or_default();
    let prefs = config.reading.smart;
    if let Some(why) = hold(&prefs, unmetered) {
        return why.into();
    }
    let Some(server) = config.server else { return "no server".into() };
    let last = smart::last_night(data);
    // Tonight's run is still to come and does it all.
    if last.at == 0 {
        return "no run yet".into();
    }
    let client = Client::new();
    let updates: Vec<Update> = match client.json(&server, "/v1/updates?days=2") {
        Ok(u) => u,
        Err(f) => return f.words("your server"),
    };
    let fresh = fresh(&updates, &last.ranked, since(&last));
    if fresh.is_empty() {
        return "nothing new".into();
    }
    let saver = Saver::shared(data.to_path_buf());
    saver.set_server(Some(server.clone()));
    saver.set_show_promo(!config.reading.skip_promo);
    match smart::top_up(&client, &server, &saver, data, &prefs, now_ms) {
        None => "a run is going".into(),
        Some(Ok(n)) => format!("added {n} for {} series", fresh.len()),
        Some(Err(e)) => e,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn up(series: i64, at: i64, read: bool) -> Update {
        Update { series, title: format!("S{series}"), chapter: series * 100 + at, number: at as f64, name: String::new(), at, read, bell: false }
    }

    #[test]
    fn only_unread_chapters_of_ranked_series_since_the_last_run_count() {
        let ups = [up(1, 50, false), up(1, 60, false), up(2, 70, false), up(3, 80, true), up(4, 10, false)];
        assert_eq!(fresh(&ups, &[1, 3, 4], 20), [1], "4's came before the run, 3's is read, 2 isn't ranked");
        assert_eq!(fresh(&ups, &[], 20), [1, 2], "nothing ranked yet: every series, the run ranks them");
        assert!(fresh(&ups, &[1], 100).is_empty());
    }

    #[test]
    fn off_or_on_mobile_data_with_wifi_only_waits() {
        let on = SmartPrefs { on: true, ..Default::default() };
        assert_eq!(hold(&SmartPrefs::default(), true), Some("off"));
        assert_eq!(hold(&on, false), Some("waiting for Wi-Fi"), "Wi-Fi only is the default");
        assert_eq!(hold(&on, true), None);
        assert_eq!(hold(&SmartPrefs { wifi_only: false, ..on }, false), None);
    }

    #[test]
    fn new_since_the_later_of_the_run_and_the_last_top_up() {
        assert_eq!(since(&Night { at: 10, topped_at: 30, ..Default::default() }), 30);
        assert_eq!(since(&Night { at: 40, topped_at: 30, ..Default::default() }), 40);
    }

    #[test]
    fn a_phone_with_auto_downloads_off_asks_nothing() {
        let dir = std::env::temp_dir().join(format!("leaf-arrivals-{}", std::process::id()));
        let _ = std::fs::create_dir_all(&dir);
        std::fs::write(dir.join("config.json"), br#"{"server":{"base":"http://127.0.0.1:9","token":null}}"#).unwrap();
        assert_eq!(arrived(&dir, 1, true), "off");
        std::fs::write(dir.join("config.json"), br#"{"server":{"base":"http://127.0.0.1:9","token":null},"reading":{"smart":{"on":true}}}"#).unwrap();
        assert_eq!(arrived(&dir, 1, true), "no run yet", "tonight's run does it all");
        let _ = std::fs::remove_dir_all(dir);
    }
}

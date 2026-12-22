//! The training-history export, `avex_export.json` (RS_STORE.md section 7): the file Relay reads
//! with [`crate::export::read`]. Its keys are exactly the ones Kotlin's
//! `BackupRepository.exportFullDataJson` and `ExportSetFields.kt` write, format 1, so the PC reads
//! Avex RS's file as it reads the Kotlin app's.
//!
//! [`Avex::history`] builds the [`History`] from finished, non-deleted sessions, one query per table
//! grouped here (Kotlin's P-01). [`write`] turns it into the file; the two things the history does
//! not carry, each session's sittings and each set's drop note, come beside it in [`Extras`].

use super::{Avex, Result, SessionId};
use crate::model::{Cardio, Exercise, History, Meta, Session, Set};
use serde_json::{json, Map, Value};
use std::collections::{BTreeMap, HashMap};

/// One sitting of a session, as the export's `segments` carries it.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Segment {
    pub started_at: i64,
    /// `(ended_at - started_at) / 1000`, at least 0; 0 for a sitting never closed (Kotlin's rule).
    pub duration_sec: i64,
}

/// What the export writes that [`History`] has no field for.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Extras {
    pub segments: BTreeMap<SessionId, Vec<Segment>>,
    /// `dropAnnotation` by (session id, exercise index, set index) in the history's order; absent = "".
    pub drop_annotations: HashMap<(SessionId, usize, usize), String>,
}

/// Kotlin writes `difficulty?.name`: the enum constant, not the code the database holds.
fn effort_name(code: &str) -> &'static str {
    match code {
        "easy" => "EASY",
        "just-right" => "JUST_RIGHT",
        "hard" => "HARD",
        "brutal" => "BRUTAL",
        _ => "",
    }
}

fn obj(v: Value) -> Map<String, Value> {
    match v { Value::Object(m) => m, _ => unreachable!() }
}

/// `avex_export.json`'s text. `exported_at` is Kotlin's `yyyy-MM-dd` local date; `app_version` the
/// build's version name. Goals are always `[]` (review decision 5: hand-set goals are out).
pub fn write(h: &History, extras: &Extras, exported_at: &str, app_version: &str) -> String {
    let sessions: Vec<Value> = h.sessions.iter().map(|s| {
        let mut o = obj(json!({
            "id": s.id, "dayKey": s.day_key, "startedAt": s.started_at, "finishedAt": s.finished_at.unwrap_or(0),
            "activeSeconds": s.active_seconds, "totalVolumeLb": s.volume_lb, "prCount": s.pr_count, "setCount": s.set_count,
            "sessionType": s.session_type, "intensity": s.intensity, "isUntracked": s.untracked, "tags": s.tags,
            "journal": s.journal, "mood": s.mood,
        }));
        let segments: Vec<Value> = extras.segments.get(&s.id).into_iter().flatten()
            .map(|g| json!({"startedAt": g.started_at, "durationSec": g.duration_sec})).collect();
        o.insert("segments".into(), Value::Array(segments));
        let exercises: Vec<Value> = s.exercises.iter().enumerate().map(|(ei, e)| {
            let mut x = obj(json!({
                "exerciseId": e.exercise_id, "name": e.name, "swappedName": "", "orderIndex": e.position,
                "difficulty": e.difficulty, "skipped": e.skipped, "note": e.note, "wasPr": e.was_pr, "hitFullTarget": e.hit_full_target,
            }));
            if !e.superset.is_empty() { x.insert("supersetGroup".into(), json!(e.superset)); }
            let sets: Vec<Value> = e.sets.iter().enumerate().map(|(si, t)| {
                let mut y = Map::new();
                y.insert("weightText".into(), json!(t.weight_text));
                if let Some(w) = t.weight_lb { y.insert("weightLb".into(), json!(w)); }
                y.insert("reps".into(), json!(t.reps));
                if let Some(r) = t.rpe { y.insert("rpe".into(), json!(r)); }
                y.insert("completedAt".into(), json!(t.completed_at.unwrap_or(0)));
                y.insert("difficultyTag".into(), json!(t.difficulty_tag));
                y.insert("durationSeconds".into(), json!(t.duration_seconds.unwrap_or(0)));
                y.insert("isAssisted".into(), json!(t.assisted));
                y.insert("isAmrap".into(), json!(t.amrap));
                y.insert("toFailure".into(), json!(t.to_failure));
                y.insert("setType".into(), json!(t.set_type));
                let drop = extras.drop_annotations.get(&(s.id, ei, si)).map(String::as_str).unwrap_or("");
                y.insert("dropAnnotation".into(), json!(drop));
                Value::Object(y)
            }).collect();
            x.insert("sets".into(), Value::Array(sets));
            Value::Object(x)
        }).collect();
        o.insert("exercises".into(), Value::Array(exercises));
        Value::Object(o)
    }).collect();
    let cardio: Vec<Value> = h.cardio.iter().map(|c| {
        let mut o = obj(json!({"date": c.date, "type": c.kind, "durationMin": c.duration_min}));
        if let Some(d) = c.distance_km { o.insert("distanceKm".into(), json!(d)); }
        o.insert("effort".into(), json!(c.effort));
        o.insert("restReason".into(), json!(c.rest_reason));
        o.insert("note".into(), json!(c.note));
        if let Some(v) = c.interval_count { o.insert("intervalCount".into(), json!(v)); }
        if !c.hr_zone.is_empty() { o.insert("hrZone".into(), json!(c.hr_zone)); }
        if let Some(v) = c.incline_pct { o.insert("inclinePct".into(), json!(v)); }
        if let Some(v) = c.laps { o.insert("laps".into(), json!(v)); }
        if let Some(v) = c.elevation_m { o.insert("elevationM".into(), json!(v)); }
        if !c.conditions.is_empty() { o.insert("conditions".into(), json!(c.conditions)); }
        Value::Object(o)
    }).collect();
    let root = json!({
        "exportVersion": 1, "exportedAt": exported_at, "appVersion": app_version,
        "settings": {
            "useKg": false, "weightUnit": "lb", "userGoal": h.meta.user_goal, "userName": h.meta.user_name,
            "daysPerWeek": h.meta.days_per_week, "firstDayMonday": h.meta.first_day_monday,
        },
        "sessions": sessions, "cardio": cardio, "coachGoals": [],
    });
    serde_json::to_string_pretty(&root).expect("a JSON value always serializes")
}

impl Avex {
    /// The training history as the export carries it: finished, non-deleted sessions oldest first
    /// (untracked ones kept and flagged), their exercises and sets, every non-deleted cardio entry,
    /// and the settings the export names. `meta.exported_at`, `app_version`, `imported_at` and
    /// `file` are left empty: they belong to a file, not to the store.
    pub fn history(&self) -> Result<History> {
        Ok(self.history_with_extras()?.0)
    }

    /// `avex_export.json`'s text for this store (see [`write`]).
    pub fn export_json(&self, exported_at: &str, app_version: &str) -> Result<String> {
        let (h, extras) = self.history_with_extras()?;
        Ok(write(&h, &extras, exported_at, app_version))
    }

    pub(crate) fn history_with_extras(&self) -> Result<(History, Extras)> {
        let setting = |k: &str| self.setting(k);
        let meta = Meta {
            export_version: 1,
            user_name: setting("user_name")?.unwrap_or_default(),
            user_goal: setting("user_goal")?.unwrap_or_default(),
            days_per_week: setting("days_per_week")?.and_then(|v| v.parse().ok()).unwrap_or(0),
            first_day_monday: setting("first_day_monday")?.map(|v| v == "true").unwrap_or(true),
            ..Meta::default()
        };
        let mut sessions: Vec<Session> = self.conn.prepare_cached(
            "SELECT id, day_key, started_at, finished_at, active_seconds, total_volume_lb, pr_count, set_count, session_type, intensity,
                    is_untracked, tags, journal
             FROM session WHERE finished_at IS NOT NULL AND deleted = 0 ORDER BY started_at, id",
        )?.query_map([], |r| {
            let started_at: i64 = r.get(2)?;
            let finished_at: i64 = r.get(3)?;
            let active: i64 = r.get(4)?;
            Ok(Session {
                id: r.get(0)?, day_key: r.get(1)?, started_at, finished_at: Some(finished_at),
                // Kotlin's `activeSecondsOf`: a session without sittings counts its wall time.
                active_seconds: if active > 0 { active } else { ((finished_at - started_at) / 1000).max(0) },
                volume_lb: r.get(5)?, pr_count: r.get(6)?, set_count: r.get(7)?, session_type: r.get(8)?, intensity: r.get(9)?,
                untracked: r.get(10)?, tags: r.get(11)?, journal: r.get(12)?, mood: String::new(), exercises: Vec::new(),
            })
        })?.collect::<rusqlite::Result<_>>()?;
        let index: HashMap<SessionId, usize> = sessions.iter().enumerate().map(|(i, s)| (s.id, i)).collect();

        const LIVE: &str = "s.finished_at IS NOT NULL AND s.deleted = 0 AND le.deleted = 0";
        // (logged exercise id, session, exercise)
        let mut exercise_at: HashMap<i64, (SessionId, usize)> = HashMap::new();
        let rows: Vec<(i64, SessionId, Exercise)> = self.conn.prepare_cached(&format!(
            "SELECT le.id, le.session_id, le.exercise_id, le.name, le.order_index, le.difficulty, le.skipped, le.note, le.was_pr,
                    le.hit_full_target, le.superset_group
             FROM logged_exercise le JOIN session s ON s.id = le.session_id WHERE {LIVE} ORDER BY le.session_id, le.order_index, le.id"
        ))?.query_map([], |r| Ok((r.get(0)?, r.get(1)?, Exercise {
            exercise_id: r.get(2)?, name: r.get(3)?, position: r.get(4)?,
            difficulty: effort_name(&r.get::<_, Option<String>>(5)?.unwrap_or_default()).to_string(),
            skipped: r.get(6)?, note: r.get(7)?, was_pr: r.get(8)?, hit_full_target: r.get(9)?,
            superset: r.get::<_, Option<String>>(10)?.unwrap_or_default(), sets: Vec::new(),
        })))?.collect::<rusqlite::Result<_>>()?;
        for (le, session, e) in rows {
            let s = &mut sessions[index[&session]];
            exercise_at.insert(le, (session, s.exercises.len()));
            s.exercises.push(e);
        }

        let mut extras = Extras::default();
        let mut stmt = self.conn.prepare_cached(&format!(
            "SELECT ls.logged_exercise_id, ls.weight_text, ls.weight_lb, ls.reps, ls.rpe, ls.completed_at, ls.difficulty_tag,
                    ls.duration_seconds, ls.is_assisted, ls.is_amrap, ls.to_failure, ls.set_type, ls.drop_annotation
             FROM logged_set ls JOIN logged_exercise le ON le.id = ls.logged_exercise_id JOIN session s ON s.id = le.session_id
             WHERE {LIVE} AND ls.deleted = 0 ORDER BY ls.logged_exercise_id, ls.set_index, ls.id"
        ))?;
        let sets = stmt.query_map([], |r| Ok((r.get::<_, i64>(0)?, Set {
            weight_text: r.get(1)?, weight_lb: r.get(2)?, reps: r.get(3)?, rpe: r.get(4)?,
            completed_at: Some(r.get::<_, i64>(5)?).filter(|t| *t > 0),
            difficulty_tag: r.get::<_, Option<String>>(6)?.unwrap_or_default(),
            duration_seconds: r.get::<_, Option<i64>>(7)?.filter(|d| *d > 0),
            assisted: r.get(8)?, amrap: r.get(9)?, to_failure: r.get(10)?,
            set_type: r.get::<_, Option<String>>(11)?.unwrap_or_default(),
        }, r.get::<_, Option<String>>(12)?)))?;
        for row in sets {
            let (le, set, drop) = row?;
            let Some(&(session, ei)) = exercise_at.get(&le) else { continue };
            let list = &mut sessions[index[&session]].exercises[ei].sets;
            if let Some(d) = drop.filter(|d| !d.is_empty()) {
                extras.drop_annotations.insert((session, ei, list.len()), d);
            }
            list.push(set);
        }

        let mut stmt = self.conn.prepare_cached(
            "SELECT g.session_id, g.started_at, g.ended_at FROM session_segment g JOIN session s ON s.id = g.session_id
             WHERE g.deleted = 0 AND s.deleted = 0 AND s.finished_at IS NOT NULL ORDER BY g.session_id, g.started_at, g.id",
        )?;
        for row in stmt.query_map([], |r| Ok((r.get::<_, i64>(0)?, r.get::<_, i64>(1)?, r.get::<_, Option<i64>>(2)?)))? {
            let (session, started_at, ended_at) = row?;
            let duration_sec = ended_at.map_or(0, |e| ((e - started_at) / 1000).max(0));
            extras.segments.entry(session).or_default().push(Segment { started_at, duration_sec });
        }

        let cardio: Vec<Cardio> = self.conn.prepare_cached(
            "SELECT date, type, duration_min, distance_km, effort, rest_reason, note, interval_count, hr_zone, incline_pct, laps,
                    elevation_m, conditions FROM cardio WHERE deleted = 0 ORDER BY date, id",
        )?.query_map([], |r| {
            let text = |i: usize| -> rusqlite::Result<String> { Ok(r.get::<_, Option<String>>(i)?.unwrap_or_default()) };
            Ok(Cardio {
                date: r.get(0)?, kind: r.get(1)?, duration_min: r.get(2)?, distance_km: r.get(3)?, effort: text(4)?,
                rest_reason: text(5)?, note: text(6)?, interval_count: r.get(7)?, hr_zone: text(8)?, incline_pct: r.get(9)?,
                laps: r.get(10)?, elevation_m: r.get(11)?, conditions: text(12)?,
            })
        })?.collect::<rusqlite::Result<_>>()?;
        Ok((History { meta, sessions, cardio, goals: Vec::new() }, extras))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::avex::{Load, LogSet};
    use std::collections::BTreeSet;

    const DB: &str = "db-bench-press";
    const BW: &str = "push-up";

    fn set(session: SessionId, ex: &str, load: Load, reps: i32, at: i64) -> LogSet {
        LogSet {
            session, exercise_id: ex.into(), slot_key: None, uid: None, load, reps, rpe: Some(8.5), to_failure: false,
            duration_seconds: None, assisted: false, warmup: false, completed_at: at,
        }
    }

    /// Two finished workouts (the second untracked), one still open, one discarded, cardio, settings.
    fn store() -> (Avex, SessionId, SessionId, SessionId) {
        let mut a = Avex::open_in_memory().unwrap();
        a.set_setting("user_name", "Antho", 1).unwrap();
        a.set_setting("user_goal", "build_muscle", 1).unwrap();
        a.set_setting("days_per_week", "4", 1).unwrap();
        a.set_setting("first_day_monday", "false", 1).unwrap();
        let s1 = a.start_workout("push", 1_000_000).unwrap();
        a.log_set(&LogSet { warmup: true, ..set(s1, DB, Load::Lb(10.0), 12, 1_000_100) }).unwrap();
        a.log_set(&set(s1, DB, Load::Lb(20.0), 10, 1_000_200)).unwrap();
        a.log_set(&set(s1, BW, Load::Bodyweight, 15, 1_000_300)).unwrap();
        a.finish_workout(s1, 1_600_000).unwrap();
        let s2 = a.start_workout("pull", 2_000_000).unwrap();
        a.log_set(&set(s2, DB, Load::Lb(20.0), 12, 2_000_100)).unwrap();
        a.finish_workout(s2, 2_900_000).unwrap();
        a.conn.execute("UPDATE session SET is_untracked = 1, journal = 'travel', tags = 'hotel' WHERE id = ?1", [s2]).unwrap();
        a.conn.execute("UPDATE logged_exercise SET difficulty = 'just-right', superset_group = 'A', note = 'slow' WHERE session_id = ?1", [s1]).unwrap();
        a.conn.execute("UPDATE logged_set SET drop_annotation = '20→10' WHERE set_index = 1 AND logged_exercise_id IN (SELECT id FROM logged_exercise WHERE session_id = ?1)", [s1]).unwrap();
        let gone = a.start_workout("legs", 3_000_000).unwrap();
        a.log_set(&set(gone, DB, Load::Lb(10.0), 5, 3_000_100)).unwrap();
        a.discard_workout(gone, 3_000_200).unwrap();
        let open = a.start_workout("legs", 4_000_000).unwrap();
        a.log_set(&set(open, DB, Load::Lb(20.0), 8, 4_000_100)).unwrap();
        a.conn.execute_batch(
            "INSERT INTO cardio (uid, date, type, duration_min, distance_km, effort, interval_count, hr_zone, updated_at)
                 VALUES ('c1', 5000000, 'run', 30, 5.2, 'easy', 6, 'z2', 1);
             INSERT INTO cardio (uid, date, type, duration_min, updated_at) VALUES ('c2', 1500000, 'bike', 20, 1);
             INSERT INTO cardio (uid, date, type, duration_min, deleted, updated_at) VALUES ('c3', 1600000, 'swim', 20, 1, 1);",
        ).unwrap();
        (a, s1, s2, open)
    }

    #[test]
    fn the_export_reads_back_as_the_same_history() {
        let (a, s1, s2, open) = store();
        let h = a.history().unwrap();
        assert_eq!(h.sessions.iter().map(|s| s.id).collect::<Vec<_>>(), [s1, s2], "the open and the discarded workout are left out");
        let text = a.export_json("2026-12-01", "rs-0.1").unwrap();
        let back = crate::export::read(&text, "avex_export.json", "2026-12-01T12:00:00-05:00").unwrap();
        let mut expect = h.clone();
        expect.meta.exported_at = "2026-12-01".into();
        expect.meta.app_version = "rs-0.1".into();
        expect.meta.imported_at = "2026-12-01T12:00:00-05:00".into();
        expect.meta.file = "avex_export.json".into();
        assert_eq!(back, expect);
        // What the reader checks before it trusts the file.
        let root: Value = serde_json::from_str(&text).unwrap();
        assert!(root.get("settings").is_some() && root.get("periodStart").is_none() && root.get("session").is_none());
        assert!(!text.contains(&format!("\"id\": {open}")));
        // The untracked session is kept and flagged; its totals are its own.
        let un = &back.sessions[1];
        assert!(un.untracked && un.journal == "travel" && un.tags == "hotel");
        assert_eq!((un.volume_lb, un.set_count), (240.0, 1));
        let first = &back.sessions[0];
        assert_eq!(first.exercises[0].difficulty, "JUST_RIGHT");
        assert_eq!(first.exercises[0].superset, "A");
        assert!(first.exercises[0].sets[0].warmup());
        assert_eq!(first.exercises[1].sets[0].weight_lb, None);
        assert_eq!(first.exercises[1].sets[0].weight_text, "BW");
        assert_eq!(back.cardio.iter().map(|c| c.kind.as_str()).collect::<Vec<_>>(), ["bike", "run"]);
        assert!(back.goals.is_empty());
        assert_eq!((back.meta.user_name.as_str(), back.meta.days_per_week, back.meta.first_day_monday), ("Antho", 4, false));
        let set = &root["sessions"][0]["exercises"][0]["sets"][1];
        assert_eq!(set["dropAnnotation"], "20→10");
        assert_eq!(root["sessions"][0]["segments"][0]["durationSec"], 600);
        assert_eq!(root["sessions"][0]["activeSeconds"], 600);
    }

    fn keys(v: &Value, out: &mut BTreeMap<String, BTreeSet<String>>, at: &str) {
        match v {
            Value::Object(m) => {
                for (k, x) in m {
                    out.entry(at.to_string()).or_default().insert(k.clone());
                    keys(x, out, &format!("{at}.{k}"));
                }
            }
            Value::Array(a) => a.iter().for_each(|x| keys(x, out, at)),
            _ => {}
        }
    }

    /// Every object in the file has exactly Kotlin's keys: the reader's SAMPLE (a Kotlin file),
    /// plus the ones Kotlin writes only when set and the SAMPLE happens not to hold.
    #[test]
    fn the_export_writes_exactly_kotlins_keys() {
        let (a, ..) = store();
        let mine: Value = serde_json::from_str(&a.export_json("2026-12-01", "x").unwrap()).unwrap();
        let theirs: Value = serde_json::from_str(crate::export::tests::SAMPLE).unwrap();
        let (mut m, mut t) = (BTreeMap::new(), BTreeMap::new());
        keys(&mine, &mut m, "");
        keys(&theirs, &mut t, "");
        t.entry(".sessions.exercises".into()).or_default().insert("supersetGroup".into());
        t.entry(".sessions.segments".into()).or_default().extend(["startedAt".to_string(), "durationSec".to_string()]);
        // The cardio fields Kotlin writes only when set (`exportCardioFields`), and `restReason` and
        // `note`, which it always writes but SAMPLE's hand-cut run leaves out.
        let cardio_optional = ["intervalCount", "hrZone", "inclinePct", "laps", "elevationM", "conditions", "restReason", "note"];
        let mc = m.remove(".cardio").unwrap();
        let tc = t.remove(".cardio").unwrap();
        assert!(tc.is_subset(&mc), "{tc:?} ⊄ {mc:?}");
        assert!(mc.iter().all(|k| tc.contains(k) || cardio_optional.contains(&k.as_str())), "{mc:?}");
        // Goals are written empty, so their keys appear only on Kotlin's side.
        t.remove(".coachGoals");
        assert_eq!(m, t);
    }
}

//! Cardio driven by taps and keys (stage 5): the log sheet for every type, the week against its
//! goal, a planned session done by logging against it, edit, delete and Undo, the bests and the
//! Progress lens against the store's own read, miles on screen and kilometres in the store,
//! Train's rest day and its marks, History's cardio rows, the export. A real store behind the
//! real worker; "today" pinned, no clock read, no network.

use std::path::PathBuf;
use std::sync::Arc;
use std::time::Duration;

use jiff::civil::{Date, date};
use jiff::tz::TimeZone;
use relay_gym::avex::{Avex, PlannedState};
use relay_gym::cardio::{CardioField, CardioType};

use crate::app::{App, Clock, Host, Page, Tab};
use crate::store::{Link, Source};
use crate::today::{CardioData, Key, Mark, State};
use crate::ui::{Phase, Touch};

struct Quiet;
impl Host for Quiet {
    fn log(&self, _: &str) {}
}

/// 2026-12-02, a Wednesday: a free day of the demo's week, which the coach plans cardio on.
const WED: Date = date(2026, 12, 2);
const LIMIT: Duration = Duration::from_secs(30);

fn utc() -> TimeZone {
    TimeZone::UTC
}

/// A store on disk seeded by the coach's demo (`variant` 0: lived in with cardio; 4: no cardio).
struct Disk(PathBuf);
impl Disk {
    fn new(name: &str, variant: u8, also: impl FnOnce(&mut Avex)) -> Disk {
        let dir = std::env::temp_dir().join(format!("avex-cardio-{name}-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        let mut a = Avex::open(&dir.join("avex.db")).unwrap();
        crate::seed::coach_demo(&mut a, WED, &utc(), 48, variant).unwrap();
        also(&mut a);
        Disk(dir)
    }
    fn store(&self) -> Avex {
        Avex::open(&self.0.join("avex.db")).unwrap()
    }
}
impl Drop for Disk {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

struct T {
    a: App,
    now: u64,
}

impl T {
    fn on(d: &Disk) -> T {
        let mut a = App::new(Arc::new(Quiet), 0, Link::spawn(Source::Dir(d.0.clone())), Clock::pinned(WED));
        a.resize(780.0, 1736.0, 0.0, 0.0);
        assert!(a.settle_store(LIMIT), "the store answered");
        let mut t = T { a, now: 16_000_000 };
        t.frame();
        t
    }
    fn frame(&mut self) {
        assert!(self.a.settle_store(LIMIT));
        crate::clock::pin(self.now);
        self.a.frame(self.now);
        self.now += 16_000_000;
    }
    fn touch(&mut self, phase: Phase, x: f32, y: f32) {
        crate::clock::pin(self.now);
        self.a.touch(Touch { id: 1, phase, x: x * 2.0, y: y * 2.0, t_ns: self.now });
        self.now += 20_000_000;
    }
    fn has(&self, name: &str) -> bool {
        self.a.ui.marks.iter().any(|m| m.0 == name)
    }
    /// A real tap at the middle of the control the last frame named, then the store's answer and
    /// a frame. A control below the fold is scrolled to first.
    fn tap(&mut self, name: &str) {
        if !self.has(name) {
            self.frame();
        }
        let mut r = self.rect(name);
        for _ in 0..20 {
            if r[1] + r[3] / 2.0 < 780.0 {
                break;
            }
            self.a.wheel(300.0);
            self.frame();
            self.frame();
            r = self.rect(name);
        }
        self.touch(Phase::Down, r[0] + r[2] / 2.0, r[1] + r[3] / 2.0);
        self.touch(Phase::Up, r[0] + r[2] / 2.0, r[1] + r[3] / 2.0);
        self.frame();
        self.frame();
    }
    fn rect(&self, name: &str) -> [f32; 4] {
        self.a.ui.marks.iter().find(|m| m.0 == name).map(|m| m.1)
            .unwrap_or_else(|| panic!("no {name} on screen: {:?}", self.a.ui.marks.iter().map(|m| &m.0).collect::<Vec<_>>()))
    }
    /// Type into the field `name` (a tap gives it the keyboard), then put the keyboard away.
    fn type_in(&mut self, name: &str, text: &str) {
        self.tap(name);
        assert!(self.a.focus.is(name), "{name} has the keyboard");
        self.a.focus.text.clear();
        self.a.type_text(text);
        self.frame();
    }
    fn data(&self) -> CardioData {
        match &self.a.state {
            Some(State::Ready { train, .. }) => train.cardio.as_deref().expect("cardio was read").clone(),
            _ => panic!("no state"),
        }
    }
    fn train(&self) -> crate::today::Train {
        match &self.a.state {
            Some(State::Ready { train, .. }) => (**train).clone(),
            _ => panic!("no state"),
        }
    }
    fn cardio_tab(&mut self) {
        self.a.tab = Tab::Cardio;
        self.a.ui.reset();
        self.frame();
    }
}

#[test]
fn every_type_logs_from_the_sheet_with_the_fields_it_has() {
    let disk = Disk::new("types", 4, |_| {});
    let mut t = T::on(&disk);
    t.cardio_tab();
    for k in CardioType::ALL {
        t.tap("log-cardio");
        assert!(t.a.clog.is_some(), "the sheet opened");
        let chip = format!("c-type:{}", k.name().to_lowercase());
        if !t.has(&chip) {
            t.tap("c-type:more");
        }
        t.tap(&chip);
        assert_eq!(t.a.clog.as_ref().unwrap().kind, k);
        if k.is_rest() {
            t.tap("c-reason:sore");
        } else {
            t.tap("c-min:45");
            if k.has_distance() {
                t.type_in("c-distance", "2.9");
            }
            t.tap("c-effort:hard");
        }
        t.tap("c-details");
        if !k.is_rest() {
            t.tap("c-zone:3");
        }
        if t.has("c-field") {
            t.type_in("c-field", "8");
        }
        t.tap("c-cond:hot");
        t.type_in("c-note", "felt good");
        t.tap("c-save");
        assert!(t.a.clog.is_none(), "{k:?}: the sheet closed on save: {:?}", t.a.clog.as_ref().and_then(|s| s.error.clone()));
    }
    let s = disk.store();
    let all = s.cardio_between(i64::MIN, i64::MAX).unwrap();
    assert_eq!(all.len(), 12);
    for k in CardioType::ALL {
        let e = all.iter().find(|e| e.kind == k.code()).unwrap_or_else(|| panic!("{k:?} logged"));
        assert_eq!((e.note.as_deref(), e.conditions.as_deref()), (Some("felt good"), Some("hot")), "{k:?}");
        if k.is_rest() {
            assert_eq!((e.duration_min, e.rest_reason.as_deref(), e.hr_zone.as_deref()), (0, Some("sore"), None));
            continue;
        }
        assert_eq!((e.duration_min, e.effort.as_deref(), e.hr_zone.as_deref()), (45, Some("hard"), Some("3")), "{k:?}");
        assert_eq!(e.distance_km.is_some(), k.has_distance(), "{k:?}");
        if let Some(km) = e.distance_km {
            assert!((km - 2.9 * relay_gym::cardio::KM_PER_MILE).abs() < 1e-9, "{k:?}: miles typed, km stored");
        }
        match k.fields().first() {
            Some(CardioField::Incline) => assert_eq!(e.incline_pct, Some(8.0)),
            Some(CardioField::Laps) => assert_eq!(e.laps, Some(8)),
            Some(CardioField::Elevation) => assert!((e.elevation_m.unwrap() - 8.0 / crate::cardio_log::FT_PER_M).abs() < 1e-9),
            None if k.is_hiit() => assert_eq!(e.interval_count, Some(8)),
            None => assert_eq!((e.incline_pct, e.laps, e.elevation_m, e.interval_count), (None, None, None, None)),
        }
    }
}

#[test]
fn the_week_counts_minutes_against_the_goal_in_miles_and_stores_kilometres() {
    let disk = Disk::new("week", 4, |_| {});
    let mut t = T::on(&disk);
    t.cardio_tab();
    let w = t.data().week;
    assert_eq!((w.aggregate.minutes, w.target, w.entries.len()), (0, 150, 0));
    assert!(crate::cardio::planned_feed(&w).is_some_and(|f| f.rows.iter().any(|r| r.plan.weekday == 2)), "today's planned session is in the feed");
    t.tap("log-cardio");
    t.tap("c-type:treadmill");
    t.tap("c-min:30");
    t.type_in("c-distance", "2.9");
    t.tap("c-save");
    let d = t.data();
    assert_eq!((d.week.aggregate.minutes, d.week.aggregate.days), (30, 1));
    assert_eq!(crate::cardio::meter_caption(d.week.aggregate.minutes, d.week.target), "120 min to go");
    assert_eq!(relay_gym::cardio::miles_number(d.week.aggregate.distance_km), "2.9");
    assert_eq!(crate::cardio::session_line(&d.recent[0]), "30 min · 2.9 mi · 10:21 /mi");
    let km = disk.store().cardio_between(i64::MIN, i64::MAX).unwrap()[0].distance_km.unwrap();
    assert!((km - 4.6670976).abs() < 1e-9, "{km}");
}

#[test]
fn a_planned_session_is_done_by_logging_against_it() {
    let disk = Disk::new("plan", 4, |_| {});
    let mut t = T::on(&disk);
    t.cardio_tab();
    let today = t.data().week.planned.into_iter().find(|p| p.weekday == 2).expect("Wednesday is planned");
    assert_eq!(today.state, PlannedState::Today);
    // The plan left the page for the notifications feed; the key logs against today's.
    assert!(!t.has("plan:2"));
    t.tap("log-cardio");
    let s = t.a.clog.clone().expect("the sheet opened on the plan");
    assert_eq!(s.planned.as_ref().map(|p| p.0.as_str()), Some(today.uid.as_str()));
    assert_eq!(s.duration, today.prescription.total_minutes().to_string());
    t.tap("c-save");
    let p = t.data().week.planned.into_iter().find(|p| p.weekday == 2).unwrap();
    assert_eq!(p.state, PlannedState::Done);
    let e = disk.store().cardio_entry(p.logged.unwrap()).unwrap();
    assert_eq!(e.planned_uid.as_deref(), Some(today.uid.as_str()));
    // Train's answer was the planned cardio; now the day is done.
    assert_ne!(t.train().key, Key::Cardio);
}

#[test]
fn a_logged_session_opens_to_edit_and_delete_has_undo() {
    let disk = Disk::new("edit", 0, |_| {});
    let mut t = T::on(&disk);
    t.cardio_tab();
    let first = t.data().week.entries.last().cloned().expect("the demo logged this week");
    // A tap opens the session's page; Edit on it, the sheet as before.
    t.tap(&format!("logged:{}", first.id));
    assert_eq!(t.a.page, Page::CardioSession);
    assert_eq!(t.a.cpage.as_ref().and_then(|l| l.page.clone()).flatten().map(|p| p.entry.id), Some(first.id));
    assert!(t.a.clog.is_none(), "no sheet before Edit");
    t.tap("edit");
    assert_eq!(t.a.clog.as_ref().and_then(|s| s.edit), Some(first.id));
    t.tap("c-min:45");
    t.tap("c-save");
    assert_eq!(disk.store().cardio_entry(first.id).unwrap().duration_min, 45);
    assert_eq!(t.a.page, Page::CardioSession, "saved over the page, the page stays");
    assert_eq!(t.a.cpage.as_ref().and_then(|l| l.page.clone()).flatten().map(|p| p.entry.duration_min), Some(45), "and reads the edit");
    // Delete on the page: gone at once, the page closes, Undo on the snackbar.
    t.tap("delete");
    assert_eq!(t.a.page, Page::Tabs);
    assert!(t.a.clog.is_none());
    assert!(disk.store().cardio_entry(first.id).is_err(), "deleted");
    assert!(!t.data().week.entries.iter().any(|e| e.id == first.id));
    t.tap("undo-cardio");
    assert_eq!(disk.store().cardio_entry(first.id).unwrap().duration_min, 45, "Undo brought it back");
    assert!(t.data().week.entries.iter().any(|e| e.id == first.id));
}

#[test]
fn bests_update_and_the_progress_lens_is_the_stores_read() {
    let disk = Disk::new("progress", 0, |_| {});
    let mut t = T::on(&disk);
    t.cardio_tab();
    t.tap("cardio-lens:progress");
    let now = t.data().now;
    let store = disk.store();
    for p in &t.data().progress {
        assert_eq!(*p, store.cardio_progress(&p.kind, now, &utc()).unwrap(), "{}", p.kind);
    }
    let before = t.data().progress.iter().find(|p| p.kind == "treadmill").and_then(|p| p.bests.clone()).unwrap();
    t.tap("cardio-lens:week");
    t.tap("log-cardio");
    t.tap("c-type:treadmill");
    t.tap("c-min:30");
    t.type_in("c-distance", "3.4");
    t.tap("c-save");
    let after = t.data().progress.iter().find(|p| p.kind == "treadmill").and_then(|p| p.bests.clone()).unwrap();
    assert_ne!(after.fastest.as_ref().map(|e| e.id), before.fastest.as_ref().map(|e| e.id));
    assert_eq!(after.fastest.as_ref().map(|e| e.duration_min), Some(30));
    assert_eq!(after.longest.as_ref().and_then(|e| e.distance_km).map(relay_gym::cardio::miles_number).as_deref(), Some("3.4"));
}

#[test]
fn trains_rest_day_logs_cardio_and_the_week_marks_it() {
    let disk = Disk::new("rest", 4, |a| a.set_setting(relay_gym::avex::CARDIO_IN_PLAN_KEY, "false", 0).unwrap());
    let mut t = T::on(&disk);
    let tr = t.train();
    assert!(matches!(tr.key, Key::Anyway(_)), "{:?}", tr.key);
    assert_eq!(tr.week[2].1, Mark::RestToday);
    t.tap("train-log-cardio");
    assert!(t.a.clog.is_some());
    t.tap("c-type:walk");
    t.tap("c-save");
    assert_eq!(t.train().week[2].1, Mark::Cardio);
    let r = &t.train().recent[0];
    assert!(r.cardio);
    assert_eq!((r.name.as_str(), r.note.as_str()), ("Walk", "30 min"));
}

#[test]
fn todays_answer_is_the_planned_cardio_and_the_week_shows_its_days() {
    let disk = Disk::new("today", 0, |_| {});
    let mut t = T::on(&disk);
    let tr = t.train();
    assert_eq!((tr.key.clone(), tr.key_words), (Key::Cardio, "Log cardio"));
    assert!(tr.title.ends_with("min easy"), "{}", tr.title);
    assert_eq!(tr.week[2].1, Mark::CardioToday);
    assert!(tr.week.iter().any(|w| w.1 == Mark::CardioPlanned), "{:?}", tr.week);
    assert!(tr.recent.iter().any(|r| r.cardio), "Recent lists cardio beside workouts");
    // The key opens the sheet against the plan.
    t.a.key(Key::Cardio);
    t.frame();
    assert!(t.a.clog.as_ref().is_some_and(|s| s.planned.is_some()));
}

#[test]
fn historys_cardio_lens_lists_the_sessions_and_a_row_opens_its_sheet() {
    let disk = Disk::new("history", 0, |_| {});
    let mut t = T::on(&disk);
    t.cardio_tab();
    t.tap("cardio-history");
    t.frame();
    let h = t.a.hist.as_ref().expect("History opened");
    assert_eq!(h.kind, relay_gym::avex::HistoryKind::Cardio);
    let id = t.data().week.entries.last().unwrap().id;
    t.tap(&format!("cardio:{id}"));
    assert_eq!(t.a.page, Page::CardioSession);
    t.tap("edit");
    assert_eq!(t.a.clog.as_ref().and_then(|s| s.edit), Some(id));
    assert!(t.a.back());
    assert!(t.a.clog.is_none() && t.a.page == Page::CardioSession, "Back closes the sheet first");
    assert!(t.a.back());
    assert_eq!(t.a.page, Page::History, "then the page, back to History");
}

#[test]
fn a_session_deleted_or_edited_from_historys_page_leaves_history_reading_the_store() {
    use relay_gym::avex::HistoryRow;
    let disk = Disk::new("history-delete", 0, |_| {});
    let mut t = T::on(&disk);
    t.cardio_tab();
    t.tap("cardio-history");
    t.frame();
    let id = t.data().week.entries.last().unwrap().id;
    let listed = |t: &T| t.a.hist.as_ref().unwrap().rows.iter().find_map(|r| match r { HistoryRow::Cardio(c) if c.id == id => Some(c.duration_min), _ => None });
    assert!(listed(&t).is_some());
    // Edited over its page: History reads the new minutes.
    t.tap(&format!("cardio:{id}"));
    t.tap("edit");
    t.tap("c-min:45");
    t.tap("c-save");
    assert!(t.a.back());
    t.frame();
    assert_eq!(t.a.page, Page::History);
    assert_eq!(listed(&t), Some(45), "the row reads the edit");
    // Deleted from its page: the row goes; Undo puts it back.
    t.tap(&format!("cardio:{id}"));
    t.tap("delete");
    assert_eq!(t.a.page, Page::History);
    assert_eq!(listed(&t), None, "the deleted row goes");
    t.tap("undo-cardio");
    assert_eq!(listed(&t), Some(45), "Undo brings the row back");
}

#[test]
fn the_export_carries_the_cardio_logged() {
    let disk = Disk::new("export", 4, |_| {});
    let mut t = T::on(&disk);
    t.cardio_tab();
    t.tap("log-cardio");
    t.tap("c-type:treadmill");
    t.type_in("c-distance", "2.9");
    t.tap("c-save");
    let json = std::fs::read_to_string(disk.0.join(crate::store::EXPORT_FILE)).expect("the export was written");
    let h = relay_gym::export::read(&json, "avex_export.json", "now").unwrap();
    let stored = disk.store().cardio_between(i64::MIN, i64::MAX).unwrap();
    assert_eq!(h.cardio.len(), 1);
    assert_eq!((h.cardio[0].kind.as_str(), h.cardio[0].duration_min, h.cardio[0].distance_km, h.cardio[0].date),
        ("treadmill", stored[0].duration_min as i64, stored[0].distance_km, stored[0].date));
    assert_eq!(stored[0].duration_min, 44, "the sheet opened on today's planned 44 minutes");
}

#[test]
fn the_coachs_plan_is_worded_for_the_feed_and_left_off_the_page() {
    let disk = Disk::new("feed", 4, |_| {});
    let mut t = T::on(&disk);
    t.cardio_tab();
    let w = t.data().week;
    let f = crate::cardio::planned_feed(&w).expect("the demo week is planned");
    let open_n = w.planned.iter().filter(|p| matches!(p.state, PlannedState::Today | PlannedState::ToCome)).count();
    assert_eq!(f.heading, format!("{open_n} to come"));
    let wed = f.rows.iter().find(|r| r.plan.weekday == 2).expect("Wednesday");
    assert_eq!(wed.day, "Wed 2");
    assert_eq!(wed.title, crate::cardio::planned_title(&wed.plan));
    assert!(f.rows.iter().all(|r| !r.plan.finisher));
    assert_eq!(f.finishers.is_some(), w.planned.iter().any(|p| p.finisher));
    assert!(!t.a.ui.marks.iter().any(|m| m.0.starts_with("plan:")), "no plan rows on the page");
    // Nothing planned, nothing for the feed.
    let off = Disk::new("feed-off", 4, |a| a.set_setting(relay_gym::avex::CARDIO_IN_PLAN_KEY, "false", 0).unwrap());
    let t2 = T::on(&off);
    assert_eq!(crate::cardio::planned_feed(&t2.data().week), None);
}

#[test]
fn sessions_list_the_week_topped_up_to_three_with_best_tags_and_view_all() {
    let disk = Disk::new("sessions", 0, |_| {});
    let mut t = T::on(&disk);
    t.cardio_tab();
    let d = t.data();
    let rows = crate::cardio::session_rows(&d);
    assert!(rows.len() >= 3.min(d.week.entries.len() + d.recent.len()), "{}", rows.len());
    assert!(d.week.entries.iter().all(|e| rows.iter().any(|r| r.id == e.id)), "every session of the week is listed");
    assert!(rows.windows(2).all(|w| w[0].date >= w[1].date), "newest first");
    for r in &rows {
        assert!(t.has(&format!("logged:{}", r.id)), "row {} drawn", r.id);
    }
    // A session holding its type's fastest or longest carries BEST; one that holds neither not.
    for p in &d.progress {
        if let Some(f) = p.bests.as_ref().and_then(|b| b.fastest.as_ref()) {
            assert!(crate::cardio::holds_best(f, &d.progress));
        }
    }
    let mut other = rows[0].clone();
    other.id = -1;
    assert!(!crate::cardio::holds_best(&other, &d.progress));
    // The day word: the weekday inside this week, else the month.
    assert_eq!(crate::cardio::day_word(date(2026, 11, 30), WED), "Mon");
    assert_eq!(crate::cardio::day_word(date(2026, 11, 29), WED), "Nov");
    t.tap("cardio-view-all");
    assert_eq!(t.a.hist.as_ref().map(|h| h.kind), Some(relay_gym::avex::HistoryKind::Cardio));
}

#[test]
fn before_a_first_session_the_ways_in_open_the_sheet_set_to_them() {
    let disk = Disk::new("ideas", 4, |_| {});
    let mut t = T::on(&disk);
    t.cardio_tab();
    assert!(!t.has("cardio-view-all"), "nothing to view yet");
    t.tap("idea:run");
    let s = t.a.clog.clone().expect("the sheet opened");
    assert_eq!((s.kind, s.duration.as_str(), s.planned.is_none()), (CardioType::Run, "25", true));
    assert!(s.first.contains(&CardioType::Run), "its chip shows");
    t.tap("c-save");
    assert!(t.has(&format!("logged:{}", t.data().week.entries[0].id)), "the session replaced the ways in");
    assert!(!t.has("idea:run"));
}

#[test]
fn minutes_a_week_count_the_weeks_at_the_goal() {
    use crate::cardio::weeks_caption;
    assert_eq!(weeks_caption(&[0, 160, 90, 40], 150), (1, "Red weeks reached 150 · this week still running".into()));
    assert_eq!(weeks_caption(&[150, 200], 150), (2, "Red weeks reached 150".into()));
    assert_eq!(weeks_caption(&[0, 30], 150).0, 0);
    let disk = Disk::new("weekly", 0, |_| {});
    let t = T::on(&disk);
    let d = t.data();
    assert_eq!(d.weekly_minutes.len(), 12);
    assert_eq!(*d.weekly_minutes.last().unwrap(), d.week.aggregate.minutes, "this week is the last column");
}

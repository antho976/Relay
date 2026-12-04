//! Stage 9 driven by taps: Health Connect absent, not allowed and allowed (a pretended shell that
//! records what it is asked and answers with generated records, `seed::watch_answer`), Profile ›
//! Body's "From the watch", the Coach's Readings lens, the Settings rows, the reminder set and
//! handed to the shell. A real store on disk behind the real worker; "today" pinned.

use std::path::PathBuf;
use std::sync::Mutex;
use std::time::Duration;

use jiff::civil::{Date, date};
use jiff::tz::TimeZone;
use relay_gym::avex::Avex;

use crate::app::{App, Clock, Host, Page, Tab};
use crate::store::{Link, Source};
use crate::ui::{Phase, Touch};

/// A shell whose Health Connect says `state`, and which records reads, asks and reminders.
struct Shell {
    state: Mutex<Option<String>>,
    reads: Mutex<Vec<String>>,
    asks: Mutex<usize>,
    opens: Mutex<usize>,
    reminders: Mutex<Vec<String>>,
}
impl Shell {
    fn new(state: Option<&str>) -> Shell {
        Shell { state: Mutex::new(state.map(String::from)), reads: Mutex::default(), asks: Mutex::default(), opens: Mutex::default(), reminders: Mutex::default() }
    }
}
impl Host for Shell {
    fn log(&self, _: &str) {}
    fn health(&self) -> Option<String> {
        self.state.lock().unwrap().clone()
    }
    fn ask_health(&self) {
        *self.asks.lock().unwrap() += 1;
    }
    fn open_health(&self) {
        *self.opens.lock().unwrap() += 1;
    }
    fn read_health(&self, request: &str) {
        self.reads.lock().unwrap().push(request.to_string());
    }
    fn reminders(&self, list: &str) {
        self.reminders.lock().unwrap().push(list.to_string());
    }
}

/// Saturday 28 November 2026.
const SAT: Date = date(2026, 11, 28);
const LIMIT: Duration = Duration::from_secs(30);
const ALL: &str = "ok,sleep,resting_hr,hrv,steps,weight,exercise";

struct Disk(PathBuf);
impl Disk {
    fn new(name: &str) -> Disk {
        let dir = std::env::temp_dir().join(format!("avex-health-{name}-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        let mut a = Avex::open(&dir.join("avex.db")).unwrap();
        crate::seed::coach_demo(&mut a, SAT, &TimeZone::UTC, 48, 7).unwrap();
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
    sh: std::sync::Arc<Shell>,
    now: u64,
}

impl T {
    fn on(d: &Disk, state: Option<&str>) -> T {
        let sh = std::sync::Arc::new(Shell::new(state));
        let mut a = App::new(sh.clone(), 0, Link::spawn(Source::Dir(d.0.clone())), Clock::pinned(SAT));
        a.resize(780.0, 1736.0, 0.0, 0.0);
        assert!(a.settle_store(LIMIT));
        let mut t = T { a, sh, now: 16_000_000 };
        t.frame();
        t
    }
    fn frame(&mut self) {
        assert!(self.a.settle_store(LIMIT));
        crate::clock::pin(self.now);
        self.a.frame(self.now);
        self.now += 16_000_000;
        assert!(self.a.settle_store(LIMIT));
        crate::clock::pin(self.now);
        self.a.frame(self.now);
        self.now += 16_000_000;
    }
    fn has(&self, name: &str) -> bool {
        self.a.ui.marks.iter().any(|m| m.0 == name)
    }
    fn tap(&mut self, name: &str) {
        if !self.has(name) {
            self.a.reveal(name);
            self.frame();
        }
        let find = |t: &T| t.a.ui.marks.iter().find(|m| m.0 == name).map(|m| m.1)
            .unwrap_or_else(|| panic!("no {name} on screen: {:?}", t.a.ui.marks.iter().map(|m| &m.0).collect::<Vec<_>>()));
        let mut r = find(self);
        for _ in 0..30 {
            if r[1] + r[3] / 2.0 < 780.0 {
                break;
            }
            self.a.wheel(300.0);
            self.frame();
            r = find(self);
        }
        let (x, y) = (r[0] + r[2] / 2.0, r[1] + r[3] / 2.0);
        for phase in [Phase::Down, Phase::Up] {
            crate::clock::pin(self.now);
            self.a.touch(Touch { id: 1, phase, x: x * 2.0, y: y * 2.0, t_ns: self.now });
            self.now += 20_000_000;
        }
        self.frame();
    }
    fn top(&mut self) {
        self.a.wheel(-100_000.0);
        self.frame();
    }
    fn body(&mut self) {
        self.a.page = Page::Tabs;
        self.a.tab = Tab::Profile;
        self.frame();
        self.top();
        self.tap("lens:body");
    }
    /// The words of a Settings row, as the page draws them.
    fn row(&self, name: &str) -> String {
        let d = self.a.pdata.as_ref().expect("Profile was read");
        crate::settings::rows(d, None, self.a.health.as_ref()).into_iter().flat_map(|g| g.1).find(|r| r.0 == name).map(|r| r.1).unwrap()
    }
    fn reads(&self) -> Vec<String> {
        self.sh.reads.lock().unwrap().clone()
    }
}

#[test]
fn without_health_connect_nothing_is_read_and_body_says_where_it_comes_from() {
    let d = Disk::new("none");
    let mut t = T::on(&d, None);
    t.body();
    assert!(t.a.pdata.as_ref().unwrap().watch.is_empty());
    assert!(!t.has("watch-settings"), "nothing to tap on a computer");
    assert_eq!(crate::profile::watch_empty_words(None), "Sleep, resting heart rate and HRV come from Health Connect on the phone.");
    assert_eq!(t.row("Health Connect"), "Not on this computer");
    // Android 13 or no Health Connect: said, nothing asked or read.
    let mut t = T::on(&d, Some(""));
    t.a.front();
    t.frame();
    assert!(t.reads().is_empty());
    t.body();
    assert_eq!(t.row("Health Connect"), "Needs Android 14 or later");
    // The coach's four Health Connect readings are folded into the footnote: nothing behind them.
    let f = d.store().fatigue_reading(crate::seed::at(SAT, jiff::civil::Time::constant(9, 0, 0, 0), &TimeZone::UTC), &TimeZone::UTC).unwrap();
    for n in ["Sleep debt", "Resting heart rate", "Daily movement"] {
        assert_eq!(f.checks.iter().find(|c| c.name == n).unwrap().reading, "no data", "{n}");
    }
}

#[test]
fn not_allowed_body_points_at_settings_and_the_row_asks_never_at_launch() {
    let d = Disk::new("ask");
    let mut t = T::on(&d, Some("ok"));
    assert_eq!(*t.sh.asks.lock().unwrap(), 0, "never asked at launch");
    assert!(t.reads().is_empty(), "nothing read without a grant");
    t.body();
    assert!(t.has("watch-settings"));
    t.tap("watch-settings");
    assert_eq!(t.a.page, Page::Settings);
    t.frame();
    assert_eq!(t.row("Health Connect"), "Not allowed · tap to let Avex RS read it");
    t.tap("set:health-connect");
    assert_eq!(*t.sh.asks.lock().unwrap(), 1);
    // A refusal: the grants read again, still none; the app is as it was.
    t.a.health_check();
    t.frame();
    assert!(t.reads().is_empty());
    assert_eq!(t.row("Health Connect"), "Not allowed · tap to let Avex RS read it");
}

#[test]
fn allowed_the_readings_arrive_and_show_on_body_readings_and_settings() {
    let d = Disk::new("granted");
    let mut t = T::on(&d, Some("ok"));
    // Granted in the sheet: the grants read again, and the first read is asked for.
    *t.sh.state.lock().unwrap() = Some(ALL.into());
    t.a.health_check();
    t.frame();
    let reads = t.reads();
    assert_eq!(reads.len(), 1);
    assert_eq!(reads[0].lines().map(|l| l.split('\t').next().unwrap()).collect::<Vec<_>>(), ["sleep", "resting_hr", "hrv", "steps", "weight", "exercise"]);
    // The shell's answer: five weeks of the watch and one recorded walk.
    t.a.health_answer(crate::seed::watch_answer(SAT, &TimeZone::UTC, 48));
    t.frame();
    let store = d.store();
    let tz = TimeZone::UTC;
    let w = store.watch_week(SAT, &tz).unwrap();
    assert!(w.sleep.is_some() && w.resting_hr.is_some() && w.hrv.is_some(), "{w:?}");
    t.body();
    assert_eq!(t.a.pdata.as_ref().unwrap().watch, w, "Body reads the store's week");
    assert!(!t.has("watch-settings"));
    // The walk landed in Cardio once, marked as Health Connect's.
    let walks: i64 = rusqlite::Connection::open(d.0.join("avex.db")).unwrap()
        .query_row("SELECT COUNT(*) FROM cardio WHERE source = 'health_connect'", [], |r| r.get(0)).unwrap();
    assert_eq!(walks, 1);
    // The coach's Readings lens: the four Health Connect readings live (no "no data").
    let c = t.a.coach_data().unwrap();
    for n in ["Sleep debt", "Resting heart rate", "Heart-rate variability", "Daily movement"] {
        let check = c.fatigue.checks.iter().find(|x| x.name.starts_with(n)).unwrap_or_else(|| panic!("{n}"));
        assert_ne!(check.reading, "no data", "{n}: {check:?}");
    }
    t.a.page = Page::Tabs;
    t.a.tab = Tab::Train;
    t.a.open_coach();
    t.frame();
    t.tap("lens:readings");
    assert_eq!(t.a.coach.as_ref().unwrap().lens, crate::coach::Lens::Readings);
    t.a.page = Page::Tabs;
    t.body();
    // The app to the front again within three hours: no second read.
    t.a.front();
    t.frame();
    assert_eq!(t.reads().len(), 1);
    // Settings says what is read and its tap opens Health Connect.
    t.top();
    t.tap("settings");
    assert_eq!(t.row("Health Connect"), "Sleep, heart rate, HRV, steps, weight, workouts");
    t.tap("set:health-connect");
    assert_eq!((*t.sh.opens.lock().unwrap(), *t.sh.asks.lock().unwrap()), (1, 0));
}

#[test]
fn the_reminder_is_set_from_its_row_and_handed_to_the_shell() {
    let d = Disk::new("reminder");
    let mut t = T::on(&d, None);
    // Off by default: the shell holds an empty list.
    assert_eq!(t.sh.reminders.lock().unwrap().last().map(String::as_str), Some(""));
    t.body();
    t.top();
    t.tap("settings");
    assert_eq!(t.row("Reminder"), "Off · tap to set");
    t.tap("set:reminder");
    t.tap("reminder-hour:plus");
    t.tap("reminder:quiet");
    t.tap("sheet-save");
    assert_eq!(t.a.settings.as_ref().unwrap().sheet, None);
    t.frame();
    let p = t.a.pdata.as_ref().unwrap().settings.reminder;
    assert_eq!(p, relay_gym::reminder::Prefs { enabled: true, hour: 19, quiet: Some((22, 7)) });
    assert_eq!(t.row("Reminder"), "7 PM · quiet 10 PM to 7 AM");
    let list = t.sh.reminders.lock().unwrap().last().cloned().unwrap();
    assert!(!list.is_empty(), "the week's reminders handed over");
    let schedule = d.store().schedule().unwrap().unwrap();
    for line in list.lines() {
        let at: i64 = line.split('\t').next().unwrap().parse().unwrap();
        let day = relay_gym::week::date_of(at, &TimeZone::UTC);
        assert!(!schedule[day.weekday().to_monday_zero_offset() as usize].is_empty(), "{line}");
        assert!(day > SAT || at > crate::seed::at(SAT, jiff::civil::Time::constant(19, 0, 0, 0), &TimeZone::UTC) - 1);
    }
    // Off again: the shell's list is emptied.
    t.tap("set:reminder");
    t.tap("reminder:off");
    t.tap("sheet-save");
    t.frame();
    assert_eq!(t.sh.reminders.lock().unwrap().last().map(String::as_str), Some(""));
}

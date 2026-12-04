//! Profile and Settings driven by taps and keys (stage 7): each lens and window against the store's
//! own read, one lift's page for a dumbbell lift at the heaviest pair and for a stack lift, a
//! weigh-in logged and deleted with Undo and Train's reading following, a photo brought in from a
//! pretended picker answer, deleted and restored, then and now, every setting changed and read
//! back with a refusal in words, the week moved with the program kept or rebuilt, the import behind
//! its confirm, the Gear key, and no frame asked for at rest. A real store on disk behind the real
//! worker; "today" pinned; no camera, picker or browser is opened (the host only counts).

use std::path::PathBuf;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{Arc, Mutex};
use std::time::Duration;

use jiff::civil::{Date, date};
use jiff::tz::TimeZone;
use relay_gym::avex::Avex;
use relay_gym::stats::{self, Measure, Window};

use crate::app::{App, Clock, Host, Next, Page, Tab};
use crate::profile::{Lens, Prog};
use crate::store::{Link, Source};
use crate::today::State;
use crate::ui::{Phase, Touch};

/// Records what the app asked of the platform and opens nothing.
#[derive(Default)]
struct Rec {
    takes: AtomicUsize,
    picks: AtomicUsize,
    backups: AtomicUsize,
    system: Mutex<Vec<String>>,
}
impl Host for Rec {
    fn log(&self, _: &str) {}
    fn take_photo(&self) -> bool {
        self.takes.fetch_add(1, Ordering::SeqCst);
        true
    }
    fn pick_photo(&self) -> bool {
        self.picks.fetch_add(1, Ordering::SeqCst);
        true
    }
    fn pick_backup(&self) -> bool {
        self.backups.fetch_add(1, Ordering::SeqCst);
        true
    }
    fn phone(&self) -> Option<crate::settings::Phone> {
        Some(crate::settings::Phone { notifications: false, exact_alarms: true })
    }
    fn open_system(&self, which: &str) {
        self.system.lock().unwrap().push(which.to_string());
    }
}

/// Saturday 28 November 2026.
const SAT: Date = date(2026, 11, 28);
const LIMIT: Duration = Duration::from_secs(30);

fn utc() -> TimeZone {
    TimeZone::UTC
}

/// A store on disk seeded as `--demo profile` (variant 7) or `profile-zero` (8).
struct Disk(PathBuf);
impl Disk {
    fn new(name: &str, variant: u8) -> Disk {
        let dir = std::env::temp_dir().join(format!("avex-profile-{name}-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        let mut a = Avex::open(&dir.join("avex.db")).unwrap();
        crate::seed::coach_demo(&mut a, SAT, &utc(), 48, variant).unwrap();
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
    rec: Arc<Rec>,
    now: u64,
}

impl T {
    fn on(d: &Disk) -> T {
        let rec = Arc::new(Rec::default());
        let mut a = App::new(rec.clone(), 0, Link::spawn(Source::Dir(d.0.clone())), Clock::pinned(SAT));
        a.resize(780.0, 1736.0, 0.0, 0.0);
        assert!(a.settle_store(LIMIT), "the store answered");
        a.tab = Tab::Profile;
        let mut t = T { a, rec, now: 16_000_000 };
        t.frame();
        t.frame();
        assert!(t.a.pdata.is_some(), "Profile asked and was answered");
        t
    }
    fn frame(&mut self) {
        assert!(self.a.settle_store(LIMIT));
        crate::clock::pin(self.now);
        self.a.frame(self.now);
        self.now += 16_000_000;
        assert!(self.a.settle_store(LIMIT));
    }
    fn touch(&mut self, phase: Phase, x: f32, y: f32) {
        crate::clock::pin(self.now);
        self.a.touch(Touch { id: 1, phase, x: x * 2.0, y: y * 2.0, t_ns: self.now });
        self.now += 20_000_000;
    }
    fn has(&self, name: &str) -> bool {
        self.a.ui.marks.iter().any(|m| m.0 == name)
    }
    fn rect(&self, name: &str) -> [f32; 4] {
        self.a.ui.marks.iter().find(|m| m.0 == name).map(|m| m.1)
            .unwrap_or_else(|| panic!("no {name} on screen: {:?}", self.a.ui.marks.iter().map(|m| &m.0).collect::<Vec<_>>()))
    }
    /// A real tap at the middle of the named control (scrolled to first when below the fold),
    /// then the store's answers and two frames.
    fn tap(&mut self, name: &str) {
        if !self.has(name) {
            self.a.reveal(name);
            self.frame();
        }
        let mut r = self.rect(name);
        for _ in 0..30 {
            if r[1] + r[3] / 2.0 < 780.0 {
                break;
            }
            self.a.wheel(300.0);
            self.frame();
            self.frame();
            r = self.rect(name);
        }
        self.at(r[0] + r[2] / 2.0, r[1] + r[3] / 2.0);
    }
    fn at(&mut self, x: f32, y: f32) {
        self.touch(Phase::Down, x, y);
        self.touch(Phase::Up, x, y);
        self.frame();
        self.frame();
    }
    fn type_in(&mut self, name: &str, text: &str) {
        self.tap(name);
        assert!(self.a.focus.is(name), "{name} has the keyboard");
        self.a.focus.text.clear();
        self.a.type_text(text);
        self.frame();
    }
    fn top(&mut self) {
        self.a.wheel(-100_000.0);
        self.frame();
    }
    fn rows(&self) -> relay_gym::avex::ProfileRows {
        self.a.pdata.as_ref().expect("Profile was read").rows.clone()
    }
    fn settings(&self) -> relay_gym::avex::ProfileSettings {
        self.a.pdata.as_ref().expect("Profile was read").settings.clone()
    }
    fn train_weight(&self) -> Option<String> {
        match &self.a.state {
            Some(State::Ready { train, .. }) => train.readings[1].value.clone(),
            _ => None,
        }
    }
}

#[test]
fn the_lenses_and_windows_read_what_the_store_holds() {
    let d = Disk::new("lenses", 7);
    let mut t = T::on(&d);
    let rows = d.store().profile_rows(&utc()).unwrap();
    assert_eq!(t.rows(), rows, "the page reads the store's one batch");
    let life = stats::lifetime(&rows.workouts, SAT);
    assert!(life.workouts > 40 && life.sets > 500, "{life:?}");
    assert!(t.has("day:27"), "a trained day of the month opens its workout");
    t.tap("day:27");
    assert_eq!(t.a.page, Page::Session);
    assert!(t.a.back());
    t.frame();
    t.tap("lens:progress");
    assert_eq!((t.a.profile.lens, t.a.profile.prog, t.a.profile.window), (Lens::Progress, Prog::Strength, Window::W12));
    let w12 = crate::profile::lift_rows(&rows, &Window::W12.weeks(SAT, rows.workouts.first().map(|w| w.date)));
    assert!(t.has(&format!("lift:{}", w12[0].id)));
    t.tap("window:4w");
    assert_eq!(t.a.profile.window, Window::W4);
    let w4 = crate::profile::lift_rows(&rows, &Window::W4.weeks(SAT, None));
    assert_ne!(w4.iter().map(|r| &r.change).collect::<Vec<_>>(), w12.iter().map(|r| &r.change).collect::<Vec<_>>(), "the window moves the changes");
    for w in ["6m", "all", "12w"] {
        t.tap(&format!("window:{w}"));
    }
    assert_eq!(t.a.profile.window, Window::W12);
    t.tap("prog:volume");
    assert_eq!(t.a.profile.prog, Prog::Volume);
    t.tap("prog:effort");
    assert_eq!(t.a.profile.prog, Prog::Effort);
    t.top();
    t.tap("lens:body");
    assert_eq!(t.a.profile.lens, Lens::Body);
    assert!(t.has("log"));
    t.top();
    t.tap("lens:photos");
    assert_eq!(t.a.profile.lens, Lens::Photos);
    assert!(t.has("compare") && t.has("take-photo") && t.has("import-photo"));
    // At rest, no frame is asked for (the photos' decoders wake the loop by themselves).
    for _ in 0..100 {
        if !t.a.photos.busy() {
            break;
        }
        std::thread::sleep(Duration::from_millis(10));
    }
    t.frame();
    assert_eq!(t.a.frame(t.now), Next::OnInput);
    t.now += 16_000_000;
    assert_eq!(t.a.frame(t.now), Next::OnInput);
}

#[test]
fn a_lift_page_reads_reps_at_the_heaviest_pair_or_the_stacks_max() {
    let d = Disk::new("lift", 7);
    let mut t = T::on(&d);
    t.tap("lens:progress");
    t.tap("lift:db-bench-press");
    assert_eq!(t.a.page, Page::Lift);
    let p = t.a.lift.as_ref().and_then(|l| l.page.clone()).flatten().expect("the lift's page");
    assert_eq!(p, Box::new(d.store().lift_page("db-bench-press", &utc(), t.a.now_ms()).unwrap()));
    assert_eq!(crate::lift::measure(&p), Measure::RepsAt(20.0), "the owner's heaviest pair is 20 lb");
    let o = stats::outgrown(&p.bouts, 20.0, &relay_gym::coach::GearThresholds::default()).unwrap();
    assert_eq!(o.line, 20);
    assert!(t.has("lesson:buy-heavier"));
    assert!(crate::lift::next_words(&p).is_some(), "the coach's next target");
    assert!(t.a.back());
    t.frame();
    assert_eq!(t.a.page, Page::Tabs);
    t.tap("lift:mwm-seated-bench-press");
    let s = t.a.lift.as_ref().and_then(|l| l.page.clone()).flatten().unwrap();
    assert_eq!(crate::lift::measure(&s), Measure::EstMax);
    assert!(!t.has("lesson:buy-heavier"), "no pair to outgrow on the stack");
    assert!(crate::lift::sets_line(&s, s.bouts.last().unwrap()).contains("plates"));
}

#[test]
fn a_weigh_in_is_logged_deleted_and_undone_and_train_follows() {
    let d = Disk::new("weight", 8);
    let mut t = T::on(&d);
    assert_eq!(t.train_weight(), None, "Train's zero state");
    t.tap("lens:body");
    t.tap("log");
    assert!(t.a.log_sheet.is_some());
    t.type_in(crate::profile::LOG_WEIGHT, "17x");
    t.tap("log-save");
    assert_eq!(t.a.log_sheet.as_ref().and_then(|s| s.error.clone()).as_deref(), Some("Weight is a number from 50 to 700."));
    t.type_in(crate::profile::LOG_WEIGHT, "170.4");
    t.type_in(crate::profile::LOG_FAT, "18.2");
    t.tap("log-save");
    assert!(t.a.log_sheet.is_none());
    t.frame();
    assert_eq!(t.rows().weights, vec![(SAT, 170.4)]);
    assert_eq!(t.rows().metrics.iter().map(|m| (m.kind.as_str(), m.value)).collect::<Vec<_>>(), [("body_fat", 18.2)]);
    assert_eq!(t.train_weight().as_deref(), Some("170.4"), "Train reads the seven-day average");
    t.tap("delete-weight:2026-11-28");
    t.frame();
    assert!(t.rows().weights.is_empty());
    assert_eq!(t.train_weight(), None);
    t.tap("undo");
    t.frame();
    assert_eq!(t.rows().weights, vec![(SAT, 170.4)]);
    assert_eq!(t.train_weight().as_deref(), Some("170.4"));
}

#[test]
fn a_photo_comes_in_from_the_picker_is_deleted_and_restored() {
    let d = Disk::new("photo", 8);
    let mut t = T::on(&d);
    t.tap("lens:photos");
    assert!(!t.has("compare"), "no then and now under two photos");
    t.tap("import-photo");
    assert_eq!(t.a.pose_sheet, Some(false));
    t.tap("pose:front");
    assert_eq!(t.rec.picks.load(Ordering::SeqCst), 1, "the picker was asked for, not opened");
    // The picker's answer: a PNG somewhere outside the data folder.
    let src = d.0.join("picked.png");
    let mut out = Vec::new();
    {
        let mut e = png::Encoder::new(&mut out, 4, 6);
        e.set_color(png::ColorType::Rgb);
        e.write_header().unwrap().write_image_data(&[90; 72]).unwrap();
    }
    std::fs::write(&src, &out).unwrap();
    t.a.photo(Some(src.clone()), None);
    t.frame();
    t.frame();
    let p = t.rows().photos;
    assert_eq!(p.len(), 1);
    assert_eq!(p[0].pose, "FRONT");
    assert!(d.0.join(crate::photos::DIR).join(&p[0].file_name).exists(), "copied into the photos folder");
    // A file that is not a photo is refused in words, and nothing is added.
    std::fs::write(d.0.join("notes.txt"), b"not a photo").unwrap();
    t.tap("take-photo");
    t.tap("pose:side");
    assert_eq!(t.rec.takes.load(Ordering::SeqCst), 1);
    t.a.photo(Some(d.0.join("notes.txt")), None);
    t.frame();
    assert_eq!(t.a.notice.as_deref(), Some("Only JPEG and PNG photos are read"));
    assert_eq!(t.rows().photos.len(), 1);
    // A second front photo later: then and now.
    t.top();
    t.tap("import-photo");
    t.tap("pose:front");
    t.a.photo(Some(src), None);
    t.frame();
    t.frame();
    assert_eq!(t.rows().photos.len(), 2);
    let id = t.rows().photos[0].id;
    t.tap(&format!("photo:{id}"));
    assert_eq!((t.a.page, t.a.photo_open), (Page::Photo, Some(id)));
    t.tap("delete-photo");
    assert_eq!(t.a.page, Page::Tabs);
    t.frame();
    assert_eq!(t.rows().photos.len(), 1);
    t.tap("undo");
    t.frame();
    assert!(t.rows().photos.iter().any(|p| p.id == id), "Undo brings it back");
    // Then and now, with the slider.
    t.top();
    t.tap("compare");
    assert_eq!(t.a.page, Page::Compare);
    let r = t.rect("compare-slider");
    t.at(r[0] + 12.0 + (r[2] - 24.0) * 0.2, r[1] + r[3] / 2.0);
    assert!((t.a.compare.split - 0.2).abs() < 0.05, "{}", t.a.compare.split);
}

#[test]
fn every_setting_is_changed_read_back_and_a_refusal_said() {
    let d = Disk::new("settings", 7);
    let mut t = T::on(&d);
    t.tap("settings");
    assert_eq!(t.a.page, Page::Settings);
    t.frame();
    // Name.
    t.tap("set:name");
    t.type_in(crate::settings::NAME_FIELD, "Anthony");
    t.tap("sheet-save");
    t.frame();
    assert_eq!(t.settings().name, "Anthony");
    // A name of spaces: the store refuses, in its words.
    t.tap("set:name");
    t.type_in(crate::settings::NAME_FIELD, "   ");
    t.tap("sheet-save");
    t.frame();
    assert_eq!(t.a.notice.as_deref(), Some("A name is 1 to 40 letters."));
    assert_eq!(t.settings().name, "Anthony");
    // The cardio goal: a refusal in the sheet, then a value.
    t.tap("set:weekly-goal");
    t.type_in(crate::settings::CARDIO_FIELD, "5");
    t.tap("sheet-save");
    assert_eq!(t.a.settings.as_ref().and_then(|l| l.error.clone()).as_deref(), Some("A weekly goal is a whole number from 10 to 1500, or empty."));
    t.type_in(crate::settings::CARDIO_FIELD, "200");
    t.tap("sheet-save");
    t.frame();
    assert_eq!(t.settings().cardio_goal, (200, true));
    // Age and max heart rate.
    t.tap("set:heart-rate");
    t.type_in(crate::settings::AGE_FIELD, "31");
    t.type_in(crate::settings::HR_FIELD, "188");
    t.tap("sheet-save");
    t.frame();
    assert_eq!((t.settings().age, t.settings().max_hr), (Some(31), Some(188)));
    // Rest: compound up 15 s, isolation down 15 s.
    let (c0, i0) = (t.settings().rest_compound, t.settings().rest_isolation);
    t.tap("set:rest");
    t.tap("rest-compound:plus");
    t.tap("rest-isolation:minus");
    t.tap("sheet-save");
    t.frame();
    assert_eq!((t.settings().rest_compound, t.settings().rest_isolation), (c0 + 15, i0 - 15));
    // The effort prompt, the rest alert and the warm-up.
    t.tap("set:effort");
    t.tap("effort:every");
    t.frame();
    assert_eq!(t.settings().effort_prompt, "every");
    assert!(t.settings().rest_alert);
    t.tap("set:rest-alert");
    t.frame();
    assert!(!t.settings().rest_alert);
    assert!(t.settings().warmup_on);
    t.tap("set:warm-up");
    t.frame();
    assert!(!t.settings().warmup_on);
    // The phone's state: notifications off opens the system page; the alarms, on time, open nothing.
    let rows = crate::settings::rows(t.a.pdata.as_ref().unwrap(), Some(crate::settings::Phone { notifications: false, exact_alarms: true }), None);
    assert!(rows.iter().flat_map(|g| &g.1).any(|r| r.0 == "Notifications" && r.1.starts_with("Off")));
    t.tap("set:notifications");
    assert_eq!(*t.rec.system.lock().unwrap(), ["notifications"]);
    assert!(!t.has("set:alarms"));
    assert!(!t.has("set:store"), "the store's path is read, not tapped");
    // The store holds every change.
    let s = d.store().profile_settings(t.a.now_ms()).unwrap();
    assert_eq!(s, t.settings());
}

#[test]
fn the_week_moves_with_the_program_kept_or_rebuilds_it_behind_a_confirm() {
    let d = Disk::new("week", 7);
    let mut t = T::on(&d);
    let before = d.store().program().unwrap().unwrap();
    t.tap("settings");
    t.frame();
    // Monday, Tuesday, Thursday, Friday → Monday, Wednesday, Thursday, Friday: the same four days.
    t.tap("set:week");
    t.tap("weekday:tue");
    t.tap("weekday:wed");
    t.tap("sheet-save");
    t.frame();
    let p = d.store().program().unwrap().unwrap();
    assert_eq!(p.id, before.id, "kept");
    let s = d.store().schedule().unwrap().unwrap();
    assert!(s[1].is_empty() && !s[2].is_empty(), "{s:?}");
    // A fifth day: only a rebuild, which asks first and names what it replaces.
    t.tap("set:week");
    t.tap("weekday:sat");
    t.tap("sheet-save");
    let c = t.a.settings.as_ref().and_then(|l| l.confirm.clone());
    assert!(matches!(c, Some(crate::settings::Confirm::Rebuild(..))));
    t.tap("Cancel");
    assert_eq!(d.store().program().unwrap().unwrap().id, before.id, "Cancel changes nothing");
    t.tap("set:week");
    t.tap("weekday:sat");
    t.tap("sheet-save");
    t.tap("Rebuild");
    t.frame();
    let after = d.store().program().unwrap().unwrap();
    assert_ne!(after.id, before.id);
    assert_eq!(after.days.len(), 5);
    assert_eq!(t.settings().day_names.len(), 5);
    assert_eq!(d.store().profile_rows(&utc()).unwrap().workouts.len(), t.rows().workouts.len(), "the history stays");
}

#[test]
fn the_import_waits_behind_its_confirm_and_the_gear_key_opens_gear() {
    let d = Disk::new("import", 7);
    let mut t = T::on(&d);
    t.tap("gear");
    assert_eq!(t.a.page, Page::Gear);
    assert!(t.a.back());
    t.frame();
    assert_eq!((t.a.page, t.a.tab), (Page::Tabs, Tab::Profile));
    t.tap("settings");
    t.frame();
    t.tap("set:old-avex-backup");
    assert!(matches!(t.a.settings.as_ref().and_then(|l| l.confirm.clone()), Some(crate::settings::Confirm::Import)));
    t.tap("Cancel");
    assert_eq!(t.rec.backups.load(Ordering::SeqCst), 0);
    t.tap("set:old-avex-backup");
    t.tap("Replace everything");
    assert_eq!(t.rec.backups.load(Ordering::SeqCst), 1, "the picker was asked for");
    assert!(t.a.import_from_settings);
    // Nothing picked: nothing is replaced.
    t.a.picked(None, None);
    t.frame();
    assert!(!t.a.import_from_settings);
    assert!(d.store().program().unwrap().is_some());
}

/// A PNG of `w` × `h` in one grey, for a pretended picker answer.
fn png_file(path: &std::path::Path, w: u32, h: u32) {
    let mut out = Vec::new();
    {
        let mut e = png::Encoder::new(&mut out, w, h);
        e.set_color(png::ColorType::Rgb);
        e.write_header().unwrap().write_image_data(&vec![120; (w * h * 3) as usize]).unwrap();
    }
    std::fs::write(path, &out).unwrap();
}

/// Waits for the cover's thread and draws what it brought.
fn settle_cover(t: &mut T) {
    for _ in 0..200 {
        t.frame();
        if !t.a.photos.cover_busy() {
            break;
        }
        std::thread::sleep(Duration::from_millis(10));
    }
    t.frame();
}

#[test]
fn the_cover_band_picks_a_photo_kept_as_avatar_jpg_and_a_bad_one_keeps_it() {
    let d = Disk::new("cover", 8);
    let mut t = T::on(&d);
    settle_cover(&mut t);
    assert!(t.a.photos.cover().is_none(), "no cover yet: the band shows its empty state");
    t.tap("cover");
    assert_eq!(t.rec.picks.load(Ordering::SeqCst), 1, "the photo picker was asked for");
    assert_eq!(t.a.pose_sheet, None, "no pose sheet for the cover");
    // The shell's copy lands in the photos folder; the cover takes it over and deletes the copy.
    std::fs::create_dir_all(d.0.join(crate::photos::DIR)).unwrap();
    let pick = d.0.join(crate::photos::DIR).join("pick-1.img");
    png_file(&pick, 8, 4);
    t.a.photo(Some(pick.clone()), None);
    settle_cover(&mut t);
    assert!(t.a.photos.cover().is_some(), "the cover shows");
    assert!(d.0.join(crate::photos::COVER).is_file() && !pick.exists());
    assert!(t.rows().photos.is_empty(), "the cover is not a progress photo");
    let first = t.a.photos.cover().map(str::to_string);
    // Not a photo: refused in words, the cover kept.
    t.tap("cover");
    std::fs::write(&pick, b"hello").unwrap();
    t.a.photo(Some(pick.clone()), None);
    settle_cover(&mut t);
    assert_eq!(t.a.photos.cover().map(str::to_string), first, "the old cover stays");
    assert!(t.a.notice.as_deref().is_some_and(|n| n.contains("JPEG and PNG")), "{:?}", t.a.notice);
    // A picker closed with nothing changes nothing; the next answer is a progress photo again.
    t.tap("cover");
    t.a.photo(None, None);
    t.frame();
    assert_eq!(t.a.photos.cover().map(str::to_string), first);
    // Reopened, the app reads the cover from the data folder.
    drop(t);
    let mut t = T::on(&d);
    settle_cover(&mut t);
    assert!(t.a.photos.cover().is_some(), "read back from avatar.jpg");
}

#[test]
fn the_overview_tags_a_recent_record_and_charts_all_time_by_month() {
    let d = Disk::new("tags", 7);
    let t = T::on(&d);
    let rows = t.rows();
    let recent = crate::profile::records_in_30_days(&rows.workouts, SAT);
    assert_eq!(t.has("tag:records"), recent > 0, "{recent} records in 30 days");
    let m = crate::profile::lifted_by_month(&rows.workouts, SAT);
    let life = stats::lifetime(&rows.workouts, SAT);
    assert_eq!(m.last().map(|x| x.0), Some(11), "ends on November");
    assert!((m.last().unwrap().1 - life.volume_lb).abs() < 1e-6, "the last point is the all-time figure");
    assert!(m.windows(2).all(|w| w[1].1 >= w[0].1), "it only climbs");
    // The zero store: no tag, six months at zero.
    let z = Disk::new("tags-zero", 8);
    let t = T::on(&z);
    assert!(!t.has("tag:records"));
    let m = crate::profile::lifted_by_month(&t.rows().workouts, SAT);
    assert_eq!(m.iter().map(|x| x.0).collect::<Vec<_>>(), [6, 7, 8, 9, 10, 11]);
    assert!(m.iter().all(|x| x.1 == 0.0));
}

#[test]
fn a_record_is_the_last_workout_beating_every_one_before() {
    let w = |day: i8, vol: f64, records: u32| stats::Workout { id: day as i64, date: date(2026, 11, day), volume_lb: vol, sets: 1, records, deload: false };
    let ws = [w(1, 100.0, 1), w(20, 50.0, 2), w(28, 25.0, 0)];
    assert_eq!(crate::profile::records_in_30_days(&ws, SAT), 3);
    assert_eq!(crate::profile::records_in_30_days(&ws, date(2026, 12, 25)), 0, "past 30 days");
    // One month of training is led by the month before at zero.
    let m = crate::profile::lifted_by_month(&ws, SAT);
    assert_eq!(m, vec![(10, 0.0), (11, 175.0)]);
    let bout = |day: i8, reps: i32| stats::Bout { session: day as i64, date: date(2026, 11, day), sets: vec![stats::WorkSet { weight_lb: Some(20.0), reps, rpe: None, to_failure: false }] };
    let since = date(2026, 11, 1);
    assert!(crate::profile::is_record(&[bout(2, 10), bout(9, 12)], Measure::RepsAt(20.0), since));
    assert!(!crate::profile::is_record(&[bout(2, 12), bout(9, 12)], Measure::RepsAt(20.0), since), "a tie is no record");
    assert!(!crate::profile::is_record(&[bout(9, 12)], Measure::RepsAt(20.0), since), "one workout is no record");
    assert!(!crate::profile::is_record(&[bout(2, 10), bout(9, 12)], Measure::RepsAt(20.0), date(2026, 11, 10)), "too long ago");
}

#[test]
fn a_category_reset_has_undo_and_your_data_exports_and_deletes() {
    let d = Disk::new("settings-data", 7);
    let mut t = T::on(&d);
    t.tap("settings");
    t.frame();
    // In a workout: change the rest, reset, then Undo puts it back.
    t.tap("set:rest");
    t.tap("rest-compound:plus");
    t.tap("sheet-save");
    t.frame();
    let changed = t.settings().rest_compound;
    t.tap("reset");
    t.frame();
    assert_ne!(t.settings().rest_compound, changed, "reset to the default");
    assert!(t.a.snack.as_ref().is_some_and(|s| matches!(s.undo_profile, Some(crate::profile::Undo::Settings(_)))), "{:?}", t.a.snack);
    t.tap("undo");
    t.frame();
    assert_eq!(t.settings().rest_compound, changed, "Undo put it back");
    // Your data: each export lands in the data folder's exports/ (no Save to sheet here).
    assert!(t.a.back());
    t.frame();
    t.tap("cat:data");
    t.frame();
    for k in ["export:full-backup", "export:workouts", "export:cardio", "export:body", "export:training-history"] {
        t.tap(k);
        t.frame();
        assert!(t.a.snack.as_ref().is_some_and(|s| s.text.starts_with("Saved to")), "{k}: {:?} {:?}", t.a.snack, t.a.notice);
    }
    let files: Vec<_> = std::fs::read_dir(d.0.join("exports")).unwrap().flatten().map(|e| e.file_name().into_string().unwrap()).collect();
    assert_eq!(files.len(), 1, "only the last export stays: {files:?}");
    // Deleting the workouts asks first, then the count reads zero.
    let before = t.a.pdata.as_ref().unwrap().counts.iter().find(|c| c.0 == relay_gym::avex::ClearKind::Workouts).unwrap().1;
    assert!(before > 0);
    t.tap("clear:workouts");
    assert!(matches!(t.a.settings.as_ref().unwrap().confirm, Some(crate::settings::Confirm::Clear(..))));
    t.tap("Delete");
    t.frame();
    t.frame();
    let after = t.a.pdata.as_ref().unwrap().counts.iter().find(|c| c.0 == relay_gym::avex::ClearKind::Workouts).unwrap().1;
    assert_eq!(after, 0);
    assert!(std::fs::read_dir(d.0.join("avex-backups")).unwrap().count() >= 1, "a copy was kept first");
}

#[test]
fn erase_everything_asks_keeps_a_copy_and_starts_again() {
    let d = Disk::new("settings-erase", 7);
    let mut t = T::on(&d);
    t.tap("settings");
    t.frame();
    t.tap("erase");
    assert!(matches!(t.a.settings.as_ref().unwrap().confirm, Some(crate::settings::Confirm::Erase)));
    t.tap("Erase everything");
    t.frame();
    t.frame();
    assert_eq!(t.a.page, Page::Tabs);
    assert!(t.a.settings.is_none());
    assert!(std::fs::read_dir(d.0.join("avex-backups")).unwrap().count() >= 1, "a copy was kept first");
    let a = relay_gym::avex::Avex::open(&d.0.join("avex.db")).unwrap();
    assert!(a.program().unwrap().is_none(), "the program went");
    assert_eq!(a.clear_count(relay_gym::avex::ClearKind::Workouts).unwrap(), 0);
}

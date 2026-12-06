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

/// Settings' key waits for Profile's read: before it there is nothing to tap.
/// A phone draws a frame only when one is asked for. A tap that changes what the page holds
/// after its controls were drawn (a lens, a settings category) must ask for the frame that shows
/// it: without that the change sat unseen until the next touch ("Settings needs two taps").
#[test]
fn a_tap_that_changes_the_page_asks_for_the_frame_that_shows_it() {
    fn one(t: &mut T) -> Next {
        assert!(t.a.settle_store(LIMIT));
        crate::clock::pin(t.now);
        let n = t.a.frame(t.now);
        t.now += 16_000_000;
        n
    }
    fn quiet(t: &mut T) {
        for _ in 0..30 {
            if !matches!(one(t), Next::Now) {
                return;
            }
        }
        panic!("the page never came to rest");
    }
    // A finger down, a frame, the finger up, and the frame that takes the tap: what it asks for.
    fn tap(t: &mut T, name: &str) -> Next {
        quiet(t);
        let r = t.rect(name);
        let (x, y) = (r[0] + r[2] / 2.0, r[1] + r[3] / 2.0);
        t.touch(Phase::Down, x, y);
        one(t);
        t.touch(Phase::Up, x, y);
        one(t)
    }
    let d = Disk::new("tap-again", 7);
    let mut t = T::on(&d);
    assert!(matches!(tap(&mut t, "lens:progress"), Next::Now), "the lens is drawn again");
    assert!(matches!(tap(&mut t, "settings"), Next::Now));
    assert!(matches!(tap(&mut t, "cat:training"), Next::Now), "the category is drawn");
    assert!(matches!(tap(&mut t, "back"), Next::Now), "and the index again");
    quiet(&mut t);
    assert!(t.has("cat:training"), "back on the index, at rest");
}

/// Motion (`motion.rs`) with the app: a page opened slides in over about a third of a second of
/// frames and then the app asks for none; a finger resting on a control dips it and the app
/// rests again while it is held; with the phone's animations removed nothing eases at all.
#[test]
fn motion_asks_for_frames_only_while_something_moves() {
    fn one(t: &mut T) -> Next {
        assert!(t.a.settle_store(LIMIT));
        crate::clock::pin(t.now);
        let n = t.a.frame(t.now);
        t.now += 16_000_000;
        n
    }
    /// Frames until the app asks for no more.
    fn rest(t: &mut T) -> usize {
        for n in 0..200 {
            if !matches!(one(t), Next::Now) {
                return n;
            }
        }
        panic!("the page never came to rest");
    }
    fn tap(t: &mut T, name: &str) {
        let r = t.rect(name);
        let (x, y) = (r[0] + r[2] / 2.0, r[1] + r[3] / 2.0);
        t.touch(Phase::Down, x, y);
        one(t);
        t.touch(Phase::Up, x, y);
        one(t);
    }
    let d = Disk::new("motion", 7);
    let mut t = T::on(&d);
    // Motion is off under a test's pinned clock; this is the switch a mid-motion shot uses.
    t.a.motion_shot = true;
    rest(&mut t);
    tap(&mut t, "settings");
    let n = rest(&mut t);
    assert!((12..40).contains(&n), "Settings slides in over about 320 ms of frames, then rests: {n}");
    assert!(t.has("cat:training"));
    // A finger down on a row and resting: the dip is a few frames, then nothing moves.
    let r = t.rect("cat:training");
    t.touch(Phase::Down, r[0] + 40.0, r[1] + r[3] / 2.0);
    let n = rest(&mut t);
    assert!((2..30).contains(&n), "the dip: {n}");
    // Dragged away and let go: no tap, the row springs back, and the app rests.
    t.touch(Phase::Cancel, r[0] + 40.0, r[1] + r[3] / 2.0);
    let n = rest(&mut t);
    assert!((2..60).contains(&n), "the spring back: {n}");
    assert!(t.has("cat:training"), "still on the index: nothing was tapped");
    // A sheet rises, and closed it slides out: gone for the page at once (the row under it can
    // be tapped), still drawn on its way down for about 200 ms of frames, then nothing moves.
    let open = |t: &T| t.a.settings.as_ref().is_some_and(|l| l.sheet.is_some());
    t.a.reveal("set:name");
    rest(&mut t);
    let page = t.a.canvas.insts.len();
    tap(&mut t, "set:name");
    let n = rest(&mut t);
    assert!(open(&t) && (8..40).contains(&n), "the sheet rises: {n}");
    let up = t.a.canvas.insts.len();
    t.touch(Phase::Down, 195.0, 80.0);
    one(&mut t);
    t.touch(Phase::Up, 195.0, 80.0);
    one(&mut t);
    assert!(!open(&t), "a tap above it closes it");
    one(&mut t);
    assert!(t.a.canvas.insts.len() > page + (up - page) / 2, "the closed sheet is still drawn, leaving");
    let n = rest(&mut t);
    assert!((5..30).contains(&n), "it slides out, then the app rests: {n}");
    assert!(t.a.canvas.insts.len() < page + (up - page) / 2, "and is gone");
    // A sheet pulled a little and let go springs back over a few frames.
    tap(&mut t, "set:name");
    rest(&mut t);
    let bar = t.rect("sheet-grab");
    let (x, y) = (bar[0] + bar[2] / 2.0, bar[1] + 10.0);
    t.touch(Phase::Down, x, y);
    t.touch(Phase::Move, x, y + 90.0);
    one(&mut t);
    assert_eq!(t.rect("sheet-grab")[1], bar[1] + 90.0);
    t.now += 200_000_000;
    t.touch(Phase::Up, x, y + 90.0);
    one(&mut t);
    assert_eq!(t.rect("sheet-grab")[1], bar[1] + 90.0, "the frame it is let go in, it is where the finger left it");
    one(&mut t);
    let on_its_way = t.rect("sheet-grab")[1];
    assert!(on_its_way > bar[1] && on_its_way < bar[1] + 90.0, "on its way back: {on_its_way}");
    let n = rest(&mut t);
    assert!(open(&t) && (3..60).contains(&n), "back up, and at rest: {n}");
    assert_eq!(t.rect("sheet-grab")[1], bar[1]);
    // "Remove animations": the page is simply there.
    t.a.still = true;
    t.touch(Phase::Down, 195.0, 80.0);
    t.touch(Phase::Up, 195.0, 80.0);
    let n = rest(&mut t);
    assert!(!open(&t) && n <= 3, "no slide out with the phone's animations off: {n}");
    tap(&mut t, "back");
    let n = rest(&mut t);
    assert!(t.has("cat:training") && n <= 3, "no easing with the phone's animations off: {n}");
}

#[test]
fn the_settings_key_comes_with_profiles_read() {
    let d = Disk::new("settings-key", 7);
    let rec = Arc::new(Rec::default());
    let mut a = App::new(rec, 0, Link::spawn(Source::Dir(d.0.clone())), Clock::pinned(SAT));
    a.resize(780.0, 1736.0, 0.0, 0.0);
    assert!(a.settle_store(LIMIT));
    a.tab = Tab::Profile;
    crate::clock::pin(16_000_000);
    a.frame(16_000_000);
    assert!(a.pdata.is_none(), "the read is still on its way");
    assert!(a.ui.marks.iter().any(|m| m.0 == "gear"));
    assert!(a.ui.marks.iter().all(|m| m.0 != "settings"), "no Settings key before the read");
    assert!(a.settle_store(LIMIT));
    crate::clock::pin(32_000_000);
    a.frame(32_000_000);
    assert!(a.pdata.is_some());
    assert!(a.ui.marks.iter().any(|m| m.0 == "settings"));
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

/// Settings ▸ Training ▸ Leave out: the legs out for some days from the sheet. The store's plan
/// is the variant, Settings still reads the plan that comes back, Train says why the week is short
/// and until when, the days can be moved, and "In the plan" puts the plan itself back.
#[test]
fn a_body_part_is_left_out_for_some_days_and_put_back_from_settings() {
    use relay_gym::avex::SkipFor;
    fn note(t: &T) -> Option<String> {
        match &t.a.state {
            Some(State::Ready { train, .. }) => train.week_note.clone(),
            other => panic!("not on Train: {other:?}"),
        }
    }
    let d = Disk::new("leave-out", 7);
    let mut t = T::on(&d);
    let before = d.store().program().unwrap().unwrap();
    assert!(before.days.len() >= 2);
    t.tap("settings");
    t.frame();
    t.tap("set:leave-out");
    assert!(t.has("skip:legs:for-good") && t.has("skip:arms:days") && t.has("skip:core:in-the-plan"), "three parts, three lengths each");
    // A week to start from; three taps on the minus make it four days (SAT is the first).
    for _ in 0..3 {
        t.tap("skip-days:minus");
    }
    t.tap("skip:legs:days");
    t.tap("sheet-save");
    t.frame();
    let s = d.store().skips().unwrap();
    assert_eq!((s.legs, s.arms, s.core), (SkipFor::Week, SkipFor::No, SkipFor::No));
    let back = SAT.checked_add(jiff::Span::new().days(4)).unwrap();
    assert_eq!(s.week_until.map(|ms| crate::today::date_of(ms, &jiff::tz::TimeZone::UTC)), Some(back));
    let now = d.store().program().unwrap().unwrap();
    assert_ne!(now.id, before.id, "the variant is the active program");
    assert_eq!(t.settings().skips.legs, SkipFor::Week);
    assert_eq!(t.settings().day_names.len(), before.days.len(), "Settings reads the plan that comes back");
    assert_eq!(crate::settings::leave_out_words(&t.settings().skips, t.a.pdata.as_ref().unwrap().skip_back), "Legs until Dec 2");
    assert_eq!(note(&t).as_deref(), Some("Legs are left out until Wed Dec 2."));
    // Opened again it holds the days still to go; two more days move the end, the variant stays.
    t.tap("set:leave-out");
    t.tap("skip-days:plus");
    t.tap("skip-days:plus");
    t.tap("sheet-save");
    t.frame();
    assert_eq!(d.store().program().unwrap().unwrap().id, now.id);
    assert_eq!(note(&t).as_deref(), Some("Legs are left out until Fri Dec 4."));
    // Back in the plan: the program it replaced, itself.
    t.tap("set:leave-out");
    t.tap("skip:legs:in-the-plan");
    t.tap("sheet-save");
    t.frame();
    assert_eq!(d.store().program().unwrap().unwrap().id, before.id);
    assert_eq!(d.store().skips().unwrap(), relay_gym::avex::Skips::default());
    assert_eq!(note(&t), None);
}

#[test]
fn a_part_left_out_for_good_has_no_range_on_profile_and_is_sent_again_on_save() {
    use relay_gym::avex::{SkipFor::*, SkipPart, Skips};
    use relay_gym::library::MuscleGroup;
    // The hinge kept for the lower back logs two "leg" sets a week: not ten under a range.
    let bands = relay_gym::stats::muscle_bands(&[(MuscleGroup::Hamstrings, 2), (MuscleGroup::Chest, 10), (MuscleGroup::Back, 12), (MuscleGroup::Shoulders, 6), (MuscleGroup::Biceps, 4), (MuscleGroup::Triceps, 4)]);
    let names = |s: &Skips| crate::profile::bands_in_plan(bands.clone(), s).iter().map(|b| b.name).collect::<Vec<_>>();
    assert_eq!(names(&Skips::default()), ["Back", "Chest", "Legs", "Shoulders", "Arms"]);
    let legs = Skips { legs: Always, ..Default::default() };
    assert_eq!(names(&legs), ["Back", "Chest", "Shoulders", "Arms"]);
    assert_eq!(crate::profile::bands_sentence(&crate::profile::bands_in_plan(bands.clone(), &legs)), "Every group is inside its range this week.");
    assert_eq!(names(&Skips { legs: Week, arms: Always, ..Default::default() }), ["Back", "Chest", "Legs", "Shoulders"], "out for days is still in the plan");
    // Save with nothing changed sends nothing, but a part out for good is asked for again.
    let today = jiff::civil::date(2026, 12, 6);
    assert!(crate::settings::leave_out_cmds(&Skips::default(), None, today, [No; 3], 7).is_empty());
    let cmds = crate::settings::leave_out_cmds(&legs, None, today, [Always, No, No], 7);
    assert!(matches!(cmds.as_slice(), [crate::store::Cmd::LeaveOut(SkipPart::Legs, Always, 7)]), "{cmds:?}");
}

#[test]
fn the_leave_out_row_says_what_is_out_and_for_how_long() {
    use relay_gym::avex::{SkipFor::*, Skips};
    let back = Some(jiff::civil::date(2026, 12, 12));
    let w = |legs, arms, core| crate::settings::leave_out_words(&Skips { legs, arms, core, week_until: None }, back);
    assert_eq!(w(No, No, No), "Nothing");
    assert_eq!(w(Week, No, No), "Legs until Dec 12");
    assert_eq!(w(No, No, Always), "Core for good");
    assert_eq!(w(Week, Week, No), "Legs and arms until Dec 12");
    assert_eq!(w(Week, Week, Week), "Legs, arms and core until Dec 12");
    assert_eq!(w(Always, No, Week), "Core until Dec 12 · Legs for good");
    assert_eq!(crate::settings::leave_out_caption(jiff::civil::date(2026, 12, 5), 7), "Back Sat Dec 12");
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

// ── Settings ▸ categories' resets, Your data ─────────────────────────────────

/// Each category's reset puts its settings back to how a new store reads them, and the
/// snackbar's Undo puts back what it held.
#[test]
fn each_reset_reads_as_a_new_store_and_undo_puts_it_back() {
    use relay_gym::avex::SettingEdit as E;
    let d = Disk::new("reset", 7);
    {
        let mut a = d.store();
        for e in [
            E::Rest { compound: 240, isolation: 120 },
            E::Warmup(false),
            E::EffortPrompt("every".into()),
            E::RestAlert(false),
            E::CardioGoal(Some(200)),
            E::Age(Some(40)),
            E::MaxHr(Some(190)),
            E::Reminder(true),
            E::ReminderHour(6),
        ] {
            a.set_profile(&e, 1_000).unwrap();
        }
    }
    let fresh = Avex::open_in_memory().unwrap().profile_settings(0).unwrap();
    let mut t = T::on(&d);
    let changed = t.settings();
    t.tap("settings");
    t.frame();
    for cat in ["cat:workout", "cat:cardio", "cat:phone"] {
        t.tap(cat);
        t.tap("reset");
        t.frame();
        let s = t.settings();
        match cat {
            "cat:workout" => {
                assert_eq!((s.rest_compound, s.rest_isolation, s.warmup_on), (fresh.rest_compound, fresh.rest_isolation, fresh.warmup_on));
                assert_eq!((s.effort_prompt.as_str(), s.rest_alert), (fresh.effort_prompt.as_str(), fresh.rest_alert));
            }
            "cat:cardio" => assert_eq!((s.cardio_goal, s.age, s.max_hr), (fresh.cardio_goal, fresh.age, fresh.max_hr)),
            _ => assert_eq!(s.reminder, fresh.reminder),
        }
        t.tap("undo");
        t.frame();
        let s = t.settings();
        match cat {
            "cat:workout" => {
                assert_eq!((s.rest_compound, s.rest_isolation, s.warmup_on), (changed.rest_compound, changed.rest_isolation, changed.warmup_on));
                assert_eq!((s.effort_prompt.as_str(), s.rest_alert), (changed.effort_prompt.as_str(), changed.rest_alert));
            }
            "cat:cardio" => assert_eq!((s.cardio_goal, s.age, s.max_hr), (changed.cardio_goal, changed.age, changed.max_hr)),
            _ => assert_eq!(s.reminder, changed.reminder),
        }
        assert!(t.a.back(), "Back leaves the category");
        t.frame();
        assert_eq!(t.a.page, Page::Settings);
    }
}

/// The index's counts read "1 workout", not "1 workouts".
#[test]
fn the_index_counts_one_in_the_singular() {
    use relay_gym::avex::ClearKind as K;
    use crate::settings::{Cat, summary};
    let d = Disk::new("singular", 7);
    let t = T::on(&d);
    let mut p = t.a.pdata.clone().unwrap();
    p.counts = vec![(K::Workouts, 1), (K::Cardio, 0)];
    assert_eq!(summary(Cat::Data, &p, None, None), "1 workout · 0 cardio");
    p.counts = vec![(K::Workouts, 2), (K::Cardio, 1)];
    assert_eq!(summary(Cat::Data, &p, None, None), "2 workouts · 1 cardio");
}

/// Each export lands in `<data>/exports`, alone, with the rows the store holds.
#[test]
fn each_export_is_written_into_the_data_folder_with_the_stores_rows() {
    let d = Disk::new("export", 7);
    let mut t = T::on(&d);
    t.tap("settings");
    t.frame();
    let store = d.store();
    for (mark, prefix) in [
        ("export:full-backup", "avex-backup-"),
        ("export:workouts", "avex-workouts-"),
        ("export:cardio", "avex-cardio-"),
        ("export:body", "avex-body-"),
        ("export:training-history", "avex-history-"),
    ] {
        t.tap(mark);
        t.frame();
        let files: Vec<PathBuf> = std::fs::read_dir(d.0.join("exports")).unwrap().flatten().map(|f| f.path()).collect();
        assert_eq!(files.len(), 1, "{mark}: only the last export is kept: {files:?}");
        let f = &files[0];
        let name = f.file_name().unwrap().to_string_lossy().into_owned();
        assert!(name.starts_with(prefix) && name.contains("2026-11-28"), "{name}");
        assert_eq!(t.a.snack.as_ref().map(|s| s.text.clone()), Some(format!("Saved to exports/{name}")), "{mark}: the snackbar says where, short");
        match prefix {
            "avex-backup-" => {
                let copy = Avex::open(f).unwrap();
                assert_eq!(copy.clear_count(relay_gym::avex::ClearKind::Workouts).unwrap(), store.clear_count(relay_gym::avex::ClearKind::Workouts).unwrap());
            }
            "avex-history-" => {
                let v: serde_json::Value = serde_json::from_str(&std::fs::read_to_string(f).unwrap()).unwrap();
                assert!(v.get("sessions").and_then(|s| s.as_array()).is_some_and(|s| !s.is_empty()), "the history holds the workouts");
            }
            _ => {
                let text = std::fs::read_to_string(f).unwrap();
                assert!(text.lines().count() > 1, "{name} has rows");
            }
        }
    }
}

/// A delete per kind: behind a confirm naming it, then none of that kind, the row reading None,
/// and Train no longer drawing what went.
#[test]
fn each_delete_asks_first_then_the_kind_is_gone_everywhere() {
    use relay_gym::avex::ClearKind as K;
    let d = Disk::new("clear", 7);
    let mut t = T::on(&d);
    t.tap("settings");
    t.frame();
    let count = |t: &T, k: K| t.a.pdata.as_ref().unwrap().counts.iter().find(|c| c.0 == k).map(|c| c.1).unwrap();
    for (k, mark, title) in [
        (K::Cardio, "clear:cardio", "Delete every cardio session?"),
        (K::Workouts, "clear:workouts", "Delete every workout?"),
        (K::Body, "clear:body", "Delete body readings?"),
        (K::Photos, "clear:progress-photos", "Delete every progress photo?"),
        (K::Coach, "clear:coach-history", "Delete the coach's history?"),
    ] {
        let n = count(&t, k);
        assert!(n > 0, "the demo holds some {k:?}");
        t.tap(mark);
        assert!(matches!(t.a.settings.as_ref().and_then(|l| l.confirm.clone()), Some(crate::settings::Confirm::Clear(kk, nn)) if kk == k && nn == n), "{mark}");
        assert_eq!(crate::settings::clear_title(k), title);
        t.tap("Cancel");
        assert_eq!(d.store().clear_count(k).unwrap(), n, "Cancel deletes nothing");
        t.tap(mark);
        t.tap("Delete");
        t.frame();
        assert_eq!(d.store().clear_count(k).unwrap(), 0, "{k:?} went");
        assert_eq!(t.a.snack.as_ref().map(|s| s.text.clone()), Some(crate::settings::Cat::cleared(k, n)), "said on the store's answer");
        assert_eq!(count(&t, k), 0, "{k:?}: the row's count follows");
    }
    // What Train draws follows: no last workout, no cardio this week.
    match &t.a.state {
        Some(State::Ready { train, .. }) => {
            assert!(train.recent.is_empty(), "Recent is empty: {:?}", train.recent.len());
        }
        _ => panic!("still ready"),
    }
    // A copy of the store was kept before each.
    assert!(std::fs::read_dir(d.0.join("avex-backups")).unwrap().count() >= 1);
}

/// "Erase everything": behind its confirm, then the first run, Settings closed, a copy kept.
#[test]
fn erase_everything_asks_then_lands_on_the_first_run_with_a_copy_kept() {
    let d = Disk::new("erase", 7);
    let mut t = T::on(&d);
    t.tap("settings");
    t.frame();
    t.tap("erase");
    assert!(matches!(t.a.settings.as_ref().and_then(|l| l.confirm.clone()), Some(crate::settings::Confirm::Erase)));
    t.tap("Cancel");
    assert!(d.store().program().unwrap().is_some(), "Cancel erases nothing");
    // A reset just before: its Undo must not outlive the store it would write into.
    assert!(t.a.back(), "out of Your data");
    t.frame();
    t.tap("cat:workout");
    t.tap("reset");
    t.frame();
    assert!(t.a.snack.as_ref().is_some_and(|s| s.undo_profile.is_some()));
    t.tap("erase");
    t.tap("Erase everything");
    t.frame();
    assert!(d.store().program().unwrap().is_none());
    assert_eq!(d.store().clear_count(relay_gym::avex::ClearKind::Workouts).unwrap(), 0);
    assert!(matches!(t.a.state, Some(State::Setup(_))), "the first run");
    assert!(t.a.settings.is_none());
    assert_eq!((t.a.page, t.a.tab), (Page::Tabs, Tab::Train));
    assert!(std::fs::read_dir(d.0.join("avex-backups")).unwrap().count() >= 1);
    // Nothing of the erased store can be put back from a snackbar left over.
    assert!(t.a.snack.is_none(), "{:?}", t.a.snack);
}

#[test]
fn consistency_steps_back_to_the_first_month_logged_and_a_cardio_day_opens_its_session() {
    let d = Disk::new("months", 7);
    let mut t = T::on(&d);
    let pd = t.a.pdata.clone().unwrap();
    let ws = crate::profile::with_cardio(&pd.rows.workouts, &pd.cardio_days);
    let first = crate::profile::first_month(&ws).unwrap();
    assert!(first < SAT.first_of_month(), "the demo goes back months: {first}");
    // Not forward past this month.
    t.tap("month-next");
    assert_eq!(t.a.profile.month, None, "this month has no next");
    // Back one month at a time to the first thing logged, and no further.
    let mut steps = 0;
    loop {
        let before = t.a.profile.month;
        t.tap("month-back");
        if t.a.profile.month == before {
            break;
        }
        steps += 1;
        assert!(steps < 24, "stepping never stopped");
    }
    assert_eq!(t.a.profile.month, Some(first));
    let span = (SAT.year() as i32 - first.year() as i32) * 12 + SAT.month() as i32 - first.month() as i32;
    assert_eq!(steps, span, "one step a month");
    // A day of that month opens what was done on it.
    let w = pd.rows.workouts.iter().find(|w| w.date.first_of_month() == first).expect("a workout that month");
    t.tap(&format!("day:{}", w.date.day()));
    assert_eq!(t.a.page, Page::Session, "a lifting day opens its workout");
    assert!(t.a.back());
    t.frame();
    // Forward again to November, where a cardio-only day opens the cardio sheet.
    for _ in 0..span {
        t.tap("month-next");
    }
    assert_eq!(t.a.profile.month, Some(SAT.first_of_month()));
    let (day, id) = *pd
        .cardio_days
        .iter()
        .rev()
        .find(|(day, _)| day.first_of_month() == SAT.first_of_month() && !pd.rows.workouts.iter().any(|w| w.date == *day))
        .expect("a cardio-only day in November");
    t.tap(&format!("day:{}", day.day()));
    assert_eq!(t.a.page, Page::CardioSession, "the cardio session's page opened");
    assert_eq!(t.a.cpage.as_ref().map(|l| l.id), Some(id));
}

/// A delete the store refuses (no copy could be kept) says so, and no snackbar says it went.
#[test]
fn a_refused_delete_is_a_notice_not_a_deleted_snackbar() {
    let d = Disk::new("clear-refused", 7);
    // A file where the copies' folder goes: the copy, and so the delete, fails.
    std::fs::write(d.0.join("avex-backups"), b"").unwrap();
    let mut t = T::on(&d);
    t.tap("settings");
    t.frame();
    let n = d.store().clear_count(relay_gym::avex::ClearKind::Cardio).unwrap();
    t.tap("clear:cardio");
    t.tap("Delete");
    t.frame();
    assert_eq!(d.store().clear_count(relay_gym::avex::ClearKind::Cardio).unwrap(), n, "nothing went");
    assert!(t.a.notice.as_deref().is_some_and(|w| w.starts_with("Nothing was deleted")), "{:?}", t.a.notice);
    assert!(t.a.snack.is_none(), "{:?}", t.a.snack);
}

/// An export that would be its header only is not offered: the row reads "None yet".
#[test]
fn an_empty_kind_offers_no_export() {
    let d = Disk::new("export-empty", 8);
    let mut t = T::on(&d);
    let p = t.a.pdata.clone().unwrap();
    assert_eq!(crate::settings::export_rows(crate::store::ExportKind::Workouts, &p), 0);
    t.tap("settings");
    t.frame();
    t.a.reveal("export:full-backup");
    t.frame();
    assert!(t.has("export:full-backup"), "the backup is always offered");
    for k in ["export:workouts", "export:cardio", "export:training-history"] {
        assert!(!t.has(k), "{k} is not offered on an empty store");
    }
}

/// Back on the import's summary closes it onto Train; it never leaves the app.
#[test]
fn back_closes_the_import_summary() {
    let d = Disk::new("import-back", 7);
    let mut t = T::on(&d);
    t.a.imported = Some(crate::backup::Summary { workouts: 3, sets: 30, records: 2, volume: "12k lb".into(), since: None, lines: Vec::new() });
    t.frame();
    assert!(t.a.back(), "Back is taken, not handed to the system");
    t.frame();
    assert!(t.a.imported.is_none());
    assert_eq!((t.a.page, t.a.tab), (Page::Tabs, Tab::Train));
}

/// Body's 90-day line with one weigh-in: a point is drawn as a dot on its day (a line of one point
/// drew nothing, a blank over the month labels); with two, the line, and no dot.
#[test]
fn a_single_weigh_in_is_a_dot_and_two_are_a_line() {
    let d = Disk::new("one-weigh-in", 7);
    let mut t = T::on(&d);
    t.tap("lens:body");
    assert!(!t.has("bw:dot"), "the demo's 90 days are a line");
    let last = *t.a.pdata.as_ref().unwrap().rows.weights.last().unwrap();
    t.a.pdata.as_mut().unwrap().rows.weights = vec![last];
    t.frame();
    assert!(t.has("bw:dot"), "one weigh-in: its dot");
    let before = (last.0.yesterday().unwrap(), last.1 + 0.6);
    t.a.pdata.as_mut().unwrap().rows.weights = vec![before, last];
    t.frame();
    assert!(!t.has("bw:dot"), "two: a line again");
}

/// Not a check: the Profile tab's frame on a store with three years more than the demo (about 470
/// workouts and 470 cardio days in front of the demo's sixteen weeks), and the part Consistency
/// spends on its own (`with_cardio`, then up to three months read). Run in release:
/// `cargo test --release --locked profile_frame_on_a_big_store -- --ignored --nocapture`.
#[test]
#[ignore]
fn profile_frame_on_a_big_store() {
    use std::time::Instant;
    let d = Disk::new("bench", 7);
    let mut t = T::on(&d);
    {
        let pd = t.a.pdata.as_mut().unwrap();
        let first = pd.rows.workouts.iter().map(|w| w.date).min().unwrap();
        let (mut ws, mut cd) = (Vec::new(), Vec::new());
        let mut day = first.checked_sub(jiff::ToSpan::days(3 * 365)).unwrap();
        let mut id = 1_000_000;
        while day < first {
            let wd = day.weekday().to_monday_zero_offset();
            if matches!(wd, 0 | 2 | 4) {
                ws.push(stats::Workout { id, date: day, volume_lb: 9_000.0, sets: 17, records: 0, deload: false });
            }
            // Cardio on the days between, and a walk after one lifting day a week.
            if matches!(wd, 1 | 3 | 6 | 4) {
                cd.push((day, id + 500_000));
            }
            id += 1;
            day = day.tomorrow().unwrap();
        }
        ws.append(&mut pd.rows.workouts);
        pd.rows.workouts = ws;
        cd.append(&mut pd.cardio_days);
        pd.cardio_days = cd;
        eprintln!("workouts {}, cardio days {}", pd.rows.workouts.len(), pd.cardio_days.len());
    }
    let time = |t: &mut T, month: Option<Date>, label: &str| {
        t.a.profile.month = month;
        for _ in 0..50 {
            t.a.frame(t.now);
            t.now += 16_000_000;
        }
        let mut v: Vec<f64> = (0..500)
            .map(|_| {
                let at = Instant::now();
                t.a.frame(t.now);
                t.now += 16_000_000;
                at.elapsed().as_secs_f64() * 1e3
            })
            .collect();
        v.sort_by(f64::total_cmp);
        eprintln!("{label}: frame p50 {:.3} ms, p95 {:.3} ms, max {:.3} ms (500 frames)", v[250], v[475], v[499]);
    };
    time(&mut t, None, "this month");
    time(&mut t, Some(date(2025, 3, 1)), "stepped to March 2025");
    // Consistency's part alone, as the page runs it with a month stepped to: the merge, then
    // this month, last month (the first days' rule) and the month shown.
    let pd = t.a.pdata.clone().unwrap();
    let off = |day: Date| crate::today::away(&pd.breaks, day);
    let mut v: Vec<f64> = (0..500)
        .map(|_| {
            let at = Instant::now();
            let ws = crate::profile::with_cardio(&pd.rows.workouts, &pd.cardio_days);
            for m in [SAT, date(2026, 10, 1), date(2025, 3, 1)] {
                std::hint::black_box(stats::consistency_off(m, pd.rows.plan, &ws, SAT, pd.rows.plan_since, &off));
            }
            at.elapsed().as_secs_f64() * 1e3
        })
        .collect();
    v.sort_by(f64::total_cmp);
    eprintln!("with_cardio + 3 months: p50 {:.3} ms, p95 {:.3} ms, max {:.3} ms", v[250], v[475], v[499]);
}

// A sheet is pulled down by its bar (the owner's note 8, 2026-12-04), and only a flick closes it
// (2026-12-05: "I drag it down to see behind it and release it without sliding down ... and it
// still goes down").

#[test]
fn a_sheet_flicked_down_by_its_bar_closes_and_one_let_go_still_goes_back() {
    let d = Disk::new("sheet-pull", 7);
    let mut t = T::on(&d);
    t.a.open_settings();
    t.frame();
    t.frame();
    t.tap("set:name");
    let open = |t: &T| t.a.settings.as_ref().is_some_and(|l| l.sheet.is_some());
    assert!(open(&t));
    let bar = t.rect("sheet-grab");
    let (x, y) = (bar[0] + bar[2] / 2.0, bar[1] + 10.0);
    // A short pull: the sheet follows the finger and goes back.
    t.touch(Phase::Down, x, y);
    t.touch(Phase::Move, x, y + 30.0);
    t.frame();
    assert_eq!(t.rect("sheet-grab")[1], bar[1] + 30.0, "the sheet is under the finger");
    t.now += 200_000_000;
    t.touch(Phase::Up, x, y + 30.0);
    t.frame();
    t.frame();
    assert!(open(&t), "30 units is not a dismissal");
    assert_eq!(t.rect("sheet-grab")[1], bar[1]);
    // A long pull held still, then let go: to see what is behind, not to close.
    t.touch(Phase::Down, x, y);
    t.touch(Phase::Move, x, y + 60.0);
    t.frame();
    t.touch(Phase::Move, x, y + 120.0);
    t.frame();
    assert_eq!(t.rect("sheet-grab")[1], bar[1] + 120.0);
    t.now += 200_000_000;
    t.touch(Phase::Up, x, y + 120.0);
    t.frame();
    t.frame();
    assert!(open(&t), "pulled 120 units down and let go still: it stays");
    assert_eq!(t.rect("sheet-grab")[1], bar[1], "back where it was");
    // A flick down closes it, and nothing was saved.
    t.touch(Phase::Down, x, y);
    t.touch(Phase::Move, x, y + 30.0);
    t.frame();
    t.touch(Phase::Move, x, y + 70.0);
    t.touch(Phase::Up, x, y + 70.0);
    t.frame();
    t.frame();
    assert!(!open(&t), "flicked down: closed");
    // The next sheet opens where sheets rest, not where that one was let go.
    t.tap("set:name");
    assert_eq!(t.rect("sheet-grab")[1], bar[1]);
    // A tap on the bar itself is the sheet's.
    let bar = t.rect("sheet-grab");
    t.at(bar[0] + bar[2] / 2.0, bar[1] + 5.0);
    assert!(open(&t), "a tap on the bar does not close the sheet");
    // Dragged nearly off the screen, it closes even from a still finger.
    let far = t.a.canvas.h - bar[1];
    t.touch(Phase::Down, x, y);
    t.touch(Phase::Move, x, y + far * 0.5);
    t.frame();
    t.touch(Phase::Move, x, y + far * 0.95);
    t.frame();
    t.now += 200_000_000;
    t.touch(Phase::Up, x, y + far * 0.95);
    t.frame();
    t.frame();
    assert!(!open(&t), "all but off the screen: closed");
}

// The name is changed from Profile itself (the owner's note 12, 2026-12-04).

#[test]
fn the_name_on_profile_opens_its_sheet_and_saves_there() {
    let d = Disk::new("name-here", 7);
    let mut t = T::on(&d);
    t.tap("name");
    assert_eq!(t.a.page, Page::Tabs, "still on Profile");
    assert!(t.a.name_sheet.is_some());
    t.type_in(crate::settings::NAME_FIELD, "Anthony");
    t.tap("sheet-save");
    t.frame();
    t.frame();
    assert!(t.a.name_sheet.is_none(), "saved: the sheet closes");
    assert_eq!(t.settings().name, "Anthony");
    assert_eq!(t.rows().name, "Anthony", "the header reads it");
    // A name of spaces is refused where it was typed, and the old one stays.
    t.tap("name");
    t.type_in(crate::settings::NAME_FIELD, "   ");
    t.tap("sheet-save");
    t.frame();
    assert_eq!(t.a.snack.as_ref().map(|s| s.text.as_str()), Some("A name is 1 to 40 letters."));
    assert_eq!(t.settings().name, "Anthony");
    // Back closes an open sheet first.
    t.tap("name");
    assert!(t.a.back());
    assert!(t.a.name_sheet.is_none());
    assert_eq!(t.a.page, Page::Tabs);
}

// Train's two readings show what the owner picks (his list of 2026-12-04).

#[test]
fn a_reading_on_train_is_changed_from_its_list_and_the_choice_is_kept() {
    let d = Disk::new("shown", 7);
    let mut t = T::on(&d);
    t.a.tab = Tab::Train;
    t.frame();
    let labels = |t: &T| match &t.a.state {
        Some(State::Ready { train, .. }) => (train.readings[0].label, train.readings[1].label),
        _ => panic!("ready"),
    };
    assert_eq!(labels(&t), ("Last workout", "Body weight"));
    t.tap("reading:0");
    assert_eq!(t.a.shown_sheet, Some(0));
    t.tap("show:week");
    t.frame();
    t.frame();
    assert_eq!(t.a.shown_sheet, None, "picked: the list closes");
    assert_eq!(labels(&t), ("This week", "Body weight"));
    assert_eq!(d.store().setting(crate::today::SHOWN_KEY).unwrap().as_deref(), Some("week,weight"));
    // Picking what the other side shows swaps the two.
    t.tap("reading:1");
    t.tap("show:week");
    t.frame();
    t.frame();
    assert_eq!(labels(&t), ("Body weight", "This week"));
    // Back closes the list and changes nothing.
    t.tap("reading:0");
    assert!(t.a.back());
    assert_eq!((t.a.shown_sheet, labels(&t)), (None, ("Body weight", "This week")));
    // A fresh app on the same store reads the choice.
    let t2 = T::on(&d);
    assert_eq!(labels(&t2), ("Body weight", "This week"));
}

//! The first run's import and the shell's decisions, driven as a person would: a backup ZIP made
//! here from relay-gym's Room v40 fixture (`crates/relay-gym/tests/support/room_fixture.rs`,
//! included by path), a pretended file picker, the real worker, and a host that records what the
//! Android shell would be handed. Time is the frames' clock on a pinned day, with the boot and wall
//! clocks moved by hand for a sleep or a reboot; nothing reads the real clock or the network.

use std::io::Write;
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex};
use std::time::Duration;

use jiff::civil::{Date, date};

use crate::app::{App, Clock, Host, Page, Tab};
use crate::backup::{self, Picked, Step};
use crate::shell::{Alarm, Chrono, Shell};
use crate::store::{Link, Source};
use crate::today::State;
use crate::ui::{Phase, Touch};

#[path = "../../../../../../crates/relay-gym/tests/support/room_fixture.rs"]
mod room_fixture;

const MON: Date = date(2026, 11, 30);
const LIMIT: Duration = Duration::from_secs(30);
const FRAME: u64 = 16_000_000;
const PHOTOS: &str = r#"[{"file": "p1.jpg", "takenAtMs": 1780300000000, "title": "week 1"}, {"file": "p2.jpg", "takenAtMs": 1785000000000}]"#;

/// A folder of its own under the system's temp folder, removed when dropped.
struct Temp(PathBuf);
impl Temp {
    fn new(tag: &str) -> Temp {
        use std::sync::atomic::{AtomicU64, Ordering};
        static N: AtomicU64 = AtomicU64::new(0);
        let dir = std::env::temp_dir().join(format!(
            "avex-rs-{tag}-{}-{}",
            std::process::id(),
            N.fetch_add(1, Ordering::Relaxed)
        ));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        Temp(dir)
    }
}
impl Drop for Temp {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

/// A Room v40 `database.db` with the fixture's history, its bytes.
fn room_bytes(dir: &Path) -> Vec<u8> {
    let p = dir.join("room.db");
    room_fixture::fixture(&p);
    std::fs::read(&p).unwrap()
}

/// A ZIP of `(name, bytes)` entries, deflated as `ZipOutputStream` writes them.
fn zip_of(path: &Path, entries: &[(&str, &[u8])]) {
    let mut w = zip::ZipWriter::new(std::fs::File::create(path).unwrap());
    let opts = zip::write::SimpleFileOptions::default()
        .compression_method(zip::CompressionMethod::Deflated);
    for (name, bytes) in entries {
        w.start_file(*name, opts).unwrap();
        w.write_all(bytes).unwrap();
    }
    w.finish().unwrap();
}

/// The whole backup as Kotlin's `writeBackupZip` lays it out.
pub(crate) fn backup_zip(dir: &Path) -> PathBuf {
    backup_zip_with(dir, &room_fixture::prefs())
}

/// The backup with these DataStore bytes as its settings.
fn backup_zip_with(dir: &Path, prefs: &[u8]) -> PathBuf {
    let db = room_bytes(dir);
    let path = dir.join("avex_backup.zip");
    zip_of(
        &path,
        &[
            ("database.db", &db),
            ("settings.preferences_pb", prefs),
            ("progress_photos/index.json", PHOTOS.as_bytes()),
            ("progress_photos/p1.jpg", b"jpeg one"),
            ("progress_photos/p2.jpg", b"jpeg two"),
            ("avatar.jpg", b"avatar"),
        ],
    );
    path
}

fn import_into(a: &mut relay_gym::avex::Avex, zip: &Path, work: &Path, data: &Path) -> Result<backup::Done, String> {
    let mut steps = Vec::new();
    let out = backup::run(
        a,
        &Picked::Zip { path: zip.to_path_buf(), delete: false },
        work,
        Some(data),
        &relay_gym::avex::ImportOptions { now: 1_790_000_000_000, ..Default::default() },
        &mut |s| steps.push(s),
    );
    assert!(!work.exists(), "the unpacked copy is deleted on every path");
    out
}

fn sessions(a: &relay_gym::avex::Avex) -> usize {
    a.recent_sessions(1000).unwrap().len()
}

// ── The unzip and its refusals ───────────────────────────────────────────────

#[test]
fn a_backup_zip_imports_and_its_photos_and_avatar_are_copied_and_counted() {
    let t = Temp::new("zip");
    let zip = backup_zip(&t.0);
    let data = t.0.join("data");
    std::fs::create_dir_all(&data).unwrap();
    let mut a = relay_gym::avex::Avex::open(&data.join("avex.db")).unwrap();
    let done = import_into(&mut a, &zip, &t.0.join("work"), &data).unwrap();
    assert_eq!(done.report.sessions, 30);
    assert_eq!(sessions(&a), 30);
    assert_eq!((done.photos, done.avatar, done.report.photos), (2, true, 2));
    assert_eq!(std::fs::read(data.join("progress_photos/p1.jpg")).unwrap(), b"jpeg one");
    assert_eq!(std::fs::read(data.join("progress_photos/p2.jpg")).unwrap(), b"jpeg two");
    assert_eq!(std::fs::read(data.join("avatar.jpg")).unwrap(), b"avatar");
    assert!(zip.exists(), "the person's own ZIP is left where it was");
    let s = backup::summary(&done, Some(1_780_272_000_000));
    assert_eq!((s.workouts, s.since.as_deref()), (30, Some("Since Jun 2026")));
    assert!(s.lines.iter().any(|l| l == "2 of 2 photos copied, and the profile picture."), "{:?}", s.lines);
    assert!(s.lines.iter().any(|l| l.starts_with("Left out: 1 unfinished workout")), "{:?}", s.lines);
    // The fixture's session 5 stores one record too many: the summary says the figures differ.
    assert!(s.lines.iter().any(|l| l.starts_with("1 figure differs from")), "{:?}", s.lines);
    // One of a thing reads as one: no "1 rows", no "1 settings", no "1 stack sets are".
    assert!(s.lines.iter().any(|l| l.contains("1 row that named no workout")), "{:?}", s.lines);
    assert!(s.lines.iter().any(|l| l.starts_with("1 stack set is not a whole number of plates")), "{:?}", s.lines);
    assert!(!s.lines.iter().any(|l| l.contains("1 rows") || l.contains("1 settings") || l.contains("1 stack sets")), "{:?}", s.lines);
}

#[test]
fn a_password_protected_backup_is_refused_in_the_stores_words_before_unzipping() {
    let t = Temp::new("enc");
    let zip = t.0.join("enc.zip");
    std::fs::write(&zip, b"AVEXENC\0 the rest is ciphertext").unwrap();
    let mut a = relay_gym::avex::Avex::open_in_memory().unwrap();
    let e = import_into(&mut a, &zip, &t.0.join("work"), &t.0).unwrap_err();
    assert_eq!(e, format!("{}.", relay_gym::avex::ENCRYPTED_REFUSAL));
}

#[test]
fn a_database_of_another_version_is_refused_in_the_stores_words() {
    let t = Temp::new("ver");
    let db = t.0.join("room.db");
    room_fixture::fixture(&db);
    rusqlite::Connection::open(&db).unwrap().pragma_update(None, "user_version", 39).unwrap();
    let zip = t.0.join("old.zip");
    zip_of(&zip, &[("database.db", &std::fs::read(&db).unwrap())]);
    let mut a = relay_gym::avex::Avex::open_in_memory().unwrap();
    let e = import_into(&mut a, &zip, &t.0.join("work"), &t.0).unwrap_err();
    assert_eq!(
        e,
        "The backup's database is version 39; this import reads version 40 only. Update Avex on the phone and back up again. Nothing was imported."
    );
}

#[test]
fn a_path_out_of_the_backup_is_refused_and_nothing_is_written_outside() {
    let t = Temp::new("slip");
    let db = room_bytes(&t.0);
    for evil in ["../evil.jpg", "progress_photos/../../evil.jpg", "progress_photos/../avatar.jpg"] {
        let zip = t.0.join("slip.zip");
        zip_of(&zip, &[("database.db", &db), (evil, b"x")]);
        let mut a = relay_gym::avex::Avex::open_in_memory().unwrap();
        let e = import_into(&mut a, &zip, &t.0.join("w/work"), &t.0).map(|_| ()).expect_err(evil);
        assert!(e.contains("points outside the backup"), "{evil}: {e}");
        assert!(!t.0.join("evil.jpg").exists() && !t.0.join("w/evil.jpg").exists());
        assert_eq!(sessions(&a), 0, "the store untouched");
    }
}

#[test]
fn a_truncated_zip_is_refused_with_the_store_untouched() {
    let t = Temp::new("cut");
    let zip = backup_zip(&t.0);
    let bytes = std::fs::read(&zip).unwrap();
    let cut = t.0.join("cut.zip");
    std::fs::write(&cut, &bytes[..bytes.len() / 2]).unwrap();
    let data = t.0.join("data");
    std::fs::create_dir_all(&data).unwrap();
    let mut a = relay_gym::avex::Avex::open(&data.join("avex.db")).unwrap();
    crate::store::build(&mut a, &crate::seed::DAYS, 7, 1_000).unwrap();
    let before = a.program().unwrap();
    let e = import_into(&mut a, &cut, &t.0.join("work"), &data).unwrap_err();
    assert!(e.starts_with("The file picked could not be read as a ZIP backup"), "{e}");
    assert_eq!(a.program().unwrap(), before, "the program is the one built before");
    assert!(!data.join("progress_photos/p1.jpg").exists());
}

#[test]
fn a_zip_without_a_database_is_not_a_backup() {
    let t = Temp::new("nodb");
    let zip = t.0.join("photos.zip");
    zip_of(&zip, &[("progress_photos/p1.jpg", b"x")]);
    let mut a = relay_gym::avex::Avex::open_in_memory().unwrap();
    let e = import_into(&mut a, &zip, &t.0.join("work"), &t.0).unwrap_err();
    assert_eq!(e, "The file picked is not an Avex backup: it holds no database.db. Nothing was imported.");
}

#[test]
fn an_unzipped_folder_imports_the_same_way() {
    let t = Temp::new("dir");
    let src = t.0.join("unzipped");
    std::fs::create_dir_all(src.join("progress_photos")).unwrap();
    room_fixture::fixture(&src.join("database.db"));
    std::fs::write(src.join("settings.preferences_pb"), room_fixture::prefs()).unwrap();
    std::fs::write(src.join("progress_photos/index.json"), PHOTOS).unwrap();
    std::fs::write(src.join("progress_photos/p1.jpg"), b"one").unwrap();
    let data = t.0.join("data");
    let mut a = relay_gym::avex::Avex::open_in_memory().unwrap();
    let done = backup::run(
        &mut a,
        &Picked::Folder(src.clone()),
        &src,
        Some(&data),
        &relay_gym::avex::ImportOptions { now: 1_790_000_000_000, ..Default::default() },
        &mut |_| {},
    )
    .unwrap();
    assert_eq!((done.report.sessions, done.photos), (30, 1));
    assert!(src.join("database.db").exists(), "a folder given is never deleted");
}

// ── The app: the first run by taps, a pretended picker, the shell ────────────

/// The tests' host: records what the shell would be handed and each time the picker is opened.
#[derive(Default)]
struct Rec {
    shells: Mutex<Vec<Shell>>,
    picks: Mutex<u32>,
    picker: bool,
}
impl Host for Rec {
    fn log(&self, _: &str) {}
    fn pick_backup(&self) -> bool {
        *self.picks.lock().unwrap() += 1;
        self.picker
    }
    fn apply_shell(&self, s: &Shell) {
        self.shells.lock().unwrap().push(s.clone());
    }
}

struct T {
    a: App,
    now: u64,
    host: Arc<Rec>,
}

impl T {
    fn new(link: Link, picker: bool, clock: Clock, now: u64) -> T {
        let host = Arc::new(Rec { picker, ..Default::default() });
        let mut a = App::new(host.clone(), now, link, clock);
        a.resize(780.0, 1736.0, 0.0, 0.0);
        assert!(a.settle_store(LIMIT));
        let mut t = T { a, now, host };
        t.frame();
        t
    }
    fn frame(&mut self) {
        self.now += FRAME;
        crate::clock::pin(self.now);
        self.a.frame(self.now);
    }
    fn settle(&mut self) {
        assert!(self.a.settle_store(LIMIT));
        self.frame();
    }
    /// A tap on the control named `name` (or starting with it, for "LOG SET …"), scrolled into
    /// view first.
    fn press(&mut self, name: &str) {
        let mut found = None;
        for _ in 0..4 {
            let r = self
                .a
                .ui
                .marks
                .iter()
                .find(|m| m.0 == name || (name.ends_with(' ') && m.0.starts_with(name)))
                .map(|m| m.1)
                .unwrap_or_else(|| panic!("no {name} on screen"));
            let y = r[1] + r[3] / 2.0;
            if (0.0..868.0).contains(&y) {
                found = Some((r[0] + r[2] / 2.0, y));
                break;
            }
            self.a.wheel((y - 400.0) * 2.0);
            self.frame();
        }
        let (x, y) = found.unwrap_or_else(|| panic!("{name} would not scroll into view"));
        let (x, y) = (x * 2.0, y * 2.0);
        for (phase, dt) in [(Phase::Down, 0), (Phase::Up, 50_000_000)] {
            self.a.touch(Touch { id: 1, phase, x, y, t_ns: self.now + dt });
        }
        self.frame();
        self.frame();
    }
    fn last(&self) -> Shell {
        self.host.shells.lock().unwrap().last().cloned().unwrap_or(Shell::IDLE)
    }
}

#[test]
fn the_first_run_brings_the_history_in_through_the_picker_and_lands_on_train() {
    let t0 = Temp::new("first");
    let data = t0.0.join("data");
    let cache = t0.0.join("cache");
    std::fs::create_dir_all(&cache).unwrap();
    let mut t = T::new(Link::spawn(Source::Dir(data.clone())), true, Clock::pinned(MON), FRAME);
    assert!(matches!(t.a.state, Some(State::Setup(_))));
    assert!(t.a.setup.bring, "the drawing's default card");
    t.press("continue");
    assert_eq!(*t.host.picks.lock().unwrap(), 1, "the picker opened");
    assert!(t.a.setup.importing);
    // Closed with nothing picked: back on the question, nothing said, nothing sent.
    t.a.picked(None, None);
    t.frame();
    assert!(!t.a.setup.importing && t.a.notice.is_none());
    // Picked: the shell copies the file into the cache and hands its path over.
    t.press("continue");
    let copy = cache.join("picked.zip");
    std::fs::copy(backup_zip(&t0.0), &copy).unwrap();
    t.a.picked(Some(copy.clone()), None);
    t.settle();
    let sum = t.a.imported.clone().expect("the summary shows");
    assert_eq!((sum.workouts, sum.records > 0), (30, true));
    assert!(!copy.exists() && !cache.join("avex-import").exists(), "the copy and the unpacked folder are gone");
    assert!(data.join("progress_photos/p2.jpg").exists() && data.join("avatar.jpg").exists());
    assert!(data.join(crate::store::EXPORT_FILE).exists(), "the export is written for Relay");
    // Continue lands on Train with the imported program.
    t.press("continue");
    assert!(t.a.imported.is_none());
    assert_eq!((t.a.page, t.a.tab), (Page::Tabs, Tab::Train));
    assert!(matches!(t.a.state, Some(State::Ready { .. })));
}

/// The first run with the backup picked and read: the summary is up.
fn imported(t0: &Temp, prefs: &[u8]) -> (T, PathBuf) {
    let data = t0.0.join("data");
    let cache = t0.0.join("cache");
    std::fs::create_dir_all(&cache).unwrap();
    let mut t = T::new(Link::spawn(Source::Dir(data.clone())), true, Clock::pinned(MON), FRAME);
    t.press("continue");
    let copy = cache.join("picked.zip");
    std::fs::copy(backup_zip_with(&t0.0, prefs), &copy).unwrap();
    t.a.picked(Some(copy), None);
    t.settle();
    assert!(t.a.imported.is_some(), "the summary shows");
    (t, data)
}

#[test]
fn a_backup_with_no_weekdays_gets_its_week_from_when_it_was_trained() {
    let t0 = Temp::new("week");
    // The fixture's backup carries no `schedule_weekly`: Kotlin trained the next day up, on
    // Mondays (push), Wednesdays (pull) and Fridays (legs).
    let (mut t, data) = imported(&t0, &room_fixture::prefs());
    let want = ["push", "", "pull", "", "legs", "", ""].map(String::from);
    let store = relay_gym::avex::Avex::open(&data.join("avex.db")).unwrap();
    assert_eq!(store.schedule().unwrap(), Some(want.clone()), "the store holds the week");
    // The summary says so first, and how to change it.
    let sum = t.a.imported.clone().unwrap();
    assert_eq!(sum.lines[0], "Your week: Mon, Wed and Fri, read from when you trained. Settings changes it.");
    assert_eq!(backup::week_line(&want), sum.lines[0]);
    // Train stands on it: three planned days, not a week of rest.
    t.press("continue");
    let State::Ready { train, .. } = t.a.state.clone().unwrap() else { panic!("a program") };
    assert!(train.week_count.ends_with("of 3"), "{}", train.week_count);
    use crate::today::Mark;
    let marks: Vec<Mark> = train.week.iter().map(|w| w.1).collect();
    assert!(!matches!(marks[2], Mark::Rest | Mark::RestToday) && !matches!(marks[4], Mark::Rest | Mark::RestToday), "Wednesday and Friday are training days: {marks:?}");
    assert!(matches!(marks[1], Mark::Rest | Mark::Cardio | Mark::CardioPlanned), "Tuesday is not: {marks:?}");
}

#[test]
fn a_week_read_from_the_history_has_stood_since_its_first_workout() {
    use relay_gym::avex::PLAN_SINCE_KEY;
    use relay_gym::stats;
    let t0 = Temp::new("since");
    let (_t, data) = imported(&t0, &room_fixture::prefs());
    let tz = jiff::tz::TimeZone::UTC;
    let mut store = relay_gym::avex::Avex::open(&data.join("avex.db")).unwrap();
    // The fixture's last workout is Fri 7 Aug 2026; eight weeks before it is Fri 12 Jun, and the
    // first workout from then on is that day's.
    let since: Date = store.setting(PLAN_SINCE_KEY).unwrap().expect("the import says since when").parse().unwrap();
    assert_eq!(since, date(2026, 6, 12));
    let rows = store.profile_rows(&tz).unwrap();
    assert_eq!(rows.plan_since, Some(since), "Profile holds the earlier days against the plan");
    assert_eq!(rows.plan, [true, false, true, false, true, false, false]);
    // July, seen the day after the import: every Monday, Wednesday and Friday is a planned day,
    // and the ones trained count. Before, none did: the plan started on the import's day.
    let seen = date(2026, 12, 1);
    let july = stats::consistency(date(2026, 7, 1), rows.plan, &rows.workouts, seen, rows.plan_since);
    assert_eq!(july.planned, 14, "five Wednesdays and Fridays, four Mondays");
    assert!(july.hit >= 12 && july.hit <= july.planned, "{} of {}", july.hit, july.planned);
    // May was before the stretch: nothing planned, nothing missed.
    assert_eq!(stats::consistency(date(2026, 5, 1), rows.plan, &rows.workouts, seen, rows.plan_since).planned, 0);
    // A week picked by hand later stands from the program's day, as it always did: its weekdays
    // are not held against workouts done before it.
    store.move_days([false, true, false, true, false, true, false], 1_795_000_000_000).unwrap();
    assert_eq!(store.setting(PLAN_SINCE_KEY).unwrap().unwrap_or_default(), "", "cleared by the hand-set week");
    let rows = store.profile_rows(&tz).unwrap();
    assert_eq!(rows.plan, [false, true, false, true, false, true, false]);
    assert!(rows.plan_since.is_some_and(|d| d > date(2026, 8, 7)), "the program's own day: {:?}", rows.plan_since);
    assert_eq!(stats::consistency(date(2026, 7, 1), rows.plan, &rows.workouts, seen, rows.plan_since).planned, 0);
}

#[test]
fn a_week_with_no_training_days_draws_them_unset_and_says_where_to_pick_them() {
    use crate::today::{Mark, NO_WEEK};
    let t0 = Temp::new("noweek");
    let (mut t, data) = imported(&t0, &room_fixture::prefs());
    t.press("continue");
    let State::Ready { train, .. } = t.a.state.clone().unwrap() else { panic!("a program") };
    assert_eq!(train.week_note, None, "a week read from the history needs no word");
    // The week cleared (as a backup whose days could not be placed leaves it).
    let mut store = relay_gym::avex::Avex::open(&data.join("avex.db")).unwrap();
    store.set_setting(relay_gym::avex::SCHEDULE_KEY, "", 1_790_000_000_001).unwrap();
    drop(store);
    t.a.send(crate::store::Cmd::Load);
    t.settle();
    let State::Ready { train, .. } = t.a.state.clone().unwrap() else { panic!("a program") };
    assert_eq!(train.week_note, Some(NO_WEEK));
    assert!(NO_WEEK.contains("Pick your days in Settings"));
    assert!(train.week.iter().all(|w| !matches!(w.1, Mark::Rest | Mark::RestToday)), "no day is a rest day with none planned: {:?}", train.week);
    assert!(train.week.iter().filter(|w| w.1 == Mark::Unset).count() >= 4, "{:?}", train.week);
}

#[test]
fn a_backup_that_carried_a_look_brings_it() {
    use crate::appearance::Look;
    use room_fixture::P;
    let t0 = Temp::new("look");
    let prefs = room_fixture::prefs_file(&[
        ("days_per_week", P::I(3)), ("user_name", P::S("Antho")), ("plate_weight_lb", P::D(15.0)),
        ("accent_color_hex", P::S("#d4761f")), ("accent_enabled", P::B(true)), ("amoled_mode", P::B(true)), ("app_icon", P::S("MoltenEmber")),
    ]);
    let (mut t, data) = imported(&t0, &prefs);
    t.settle();
    let want = Look { hex: "#d4761f".into(), mono: false, amoled: true, icon: "MoltenEmber".into(), from_icon: false };
    assert_eq!(t.a.look, want, "the Kotlin app's accent, theme and icon are this phone's now");
    let store = relay_gym::avex::Avex::open(&data.join("avex.db")).unwrap();
    assert_eq!(store.setting(crate::appearance::KEY_ACCENT).unwrap().as_deref(), Some("#d4761f"));
}

#[test]
fn a_backup_with_no_look_leaves_the_phones() {
    use crate::appearance::Look;
    let t0 = Temp::new("nolook");
    let data = t0.0.join("data");
    let cache = t0.0.join("cache");
    std::fs::create_dir_all(&cache).unwrap();
    let mut t = T::new(Link::spawn(Source::Dir(data.clone())), true, Clock::pinned(MON), FRAME);
    // A look picked on this phone before the import.
    let mine = Look { hex: "#3D8BFF".into(), ..Default::default() };
    t.a.send(crate::store::Cmd::Look(Some(mine.clone())));
    t.settle();
    assert_eq!(t.a.look, mine);
    t.press("continue");
    let copy = cache.join("picked.zip");
    std::fs::copy(backup_zip(&t0.0), &copy).unwrap();
    t.a.picked(Some(copy), None);
    t.settle();
    t.settle();
    assert_eq!(t.a.look, mine, "the fixture's backup names no look: this phone's is kept");
}

#[test]
fn erase_everything_puts_the_cover_aside_and_the_first_run_still_owns_its_dumbbells() {
    let t0 = Temp::new("erase");
    let (mut t, data) = imported(&t0, &room_fixture::prefs());
    t.press("continue");
    assert!(data.join("avatar.jpg").is_file(), "the backup's picture is the cover");
    t.a.send(crate::store::Cmd::EraseAll);
    t.settle();
    assert!(matches!(t.a.state, Some(State::Setup(_))), "the first run again");
    assert!(!data.join("avatar.jpg").exists(), "an erased app does not open on the old picture");
    let kept: Vec<String> = std::fs::read_dir(data.join("avex-backups")).unwrap().filter_map(|e| e.ok()).map(|e| e.file_name().to_string_lossy().into_owned()).collect();
    assert!(kept.iter().any(|n| n.starts_with("cover-") && n.ends_with(".jpg")), "kept beside the store's copy: {kept:?}");
    assert!(kept.iter().any(|n| n.ends_with(".db")), "{kept:?}");
    assert!(data.join("progress_photos/p1.jpg").is_file(), "photo files stay, as the confirm says");
    // The loader reads the folder again: no cover.
    for _ in 0..40 {
        t.frame();
        if !t.a.photos.cover_busy() {
            break;
        }
        std::thread::sleep(Duration::from_millis(5));
    }
    assert!(t.a.photos.cover().is_none());
    // The gear a new store has, so the plan built next names weights that are owned.
    let store = relay_gym::avex::Avex::open(&data.join("avex.db")).unwrap();
    assert_eq!(store.gear().unwrap().dumbbells(), [10.0, 20.0]);
}

#[test]
fn a_refused_pick_says_why_and_keeps_the_question() {
    let t0 = Temp::new("refuse");
    let mut t = T::new(Link::spawn(Source::Memory), true, Clock::pinned(MON), FRAME);
    t.press("continue");
    let bad = t0.0.join("enc.zip");
    std::fs::write(&bad, b"AVEXENC\0...").unwrap();
    t.a.picked(Some(bad.clone()), None);
    t.settle();
    assert_eq!(t.a.notice.as_deref(), Some(format!("{}.", relay_gym::avex::ENCRYPTED_REFUSAL).as_str()));
    assert!(!t.a.setup.importing && !t.a.setup.week && t.a.imported.is_none());
    assert!(matches!(t.a.state, Some(State::Setup(_))));
    // The shell could not copy the file: its words are said.
    t.press("continue");
    t.a.picked(None, Some("The file could not be read.".into()));
    t.frame();
    assert_eq!(t.a.notice.as_deref(), Some("The file could not be read."));
}

#[test]
fn without_a_picker_the_page_says_how_to_import() {
    let mut t = T::new(Link::spawn(Source::Memory), false, Clock::pinned(MON), FRAME);
    t.press("continue");
    assert_eq!(t.a.notice.as_deref(), Some(crate::app::NO_PICKER));
    assert!(!t.a.setup.importing);
}

#[test]
fn the_import_steps_are_drawn_in_order() {
    let t0 = Temp::new("steps");
    let zip = backup_zip(&t0.0);
    let mut steps = Vec::new();
    let mut a = relay_gym::avex::Avex::open_in_memory().unwrap();
    backup::run(
        &mut a,
        &Picked::Zip { path: zip, delete: true },
        &t0.0.join("work"),
        Some(&t0.0.join("data")),
        &relay_gym::avex::ImportOptions::default(),
        &mut |s| steps.push(s),
    )
    .unwrap();
    assert_eq!(steps, [Step::Unpacking, Step::Importing, Step::Photos(2)]);
    assert_eq!(Step::Photos(2).words(), "Copying 2 photos");
}

/// The demo's Upper A started and past its warm-up, with the recording host.
fn lifting(link: Link, clock: Clock) -> T {
    let mut t = T::new(link, false, clock, FRAME);
    let k = t.a.train_key().unwrap();
    t.a.key(k);
    t.settle();
    t.press("lift");
    t.settle();
    t
}

#[test]
fn the_shell_follows_a_workout_from_start_to_finish() {
    let mut t = lifting(Link::spawn(Source::Demo(48)), Clock::pinned(MON));
    let s = t.last();
    let o = s.ongoing.clone().expect("the service runs while a workout is open");
    assert_eq!(o.title, "Upper A");
    assert!(matches!(o.chrono, Chrono::UpFrom(_)));
    assert_eq!(s.alarm, Alarm::None);
    assert!(s.ask_permission);
    // A set logged: the rest's countdown and its alarm at its end, on the boot clock.
    t.press("LOG SET ");
    t.settle();
    let tm = t.a.wk.timer.unwrap();
    let s = t.last();
    assert_eq!(s.ongoing.unwrap().chrono, Chrono::DownTo(tm.end_at_ms));
    match s.alarm {
        Alarm::At { boot_ms, zero } => {
            assert_eq!(boot_ms, tm.end_at_ms);
            assert_eq!(zero.alert, Some(("Rest done".into(), "Next set · Upper A".into())));
        }
        a => panic!("{a:?}"),
    }
    // Handed once per change, not once per frame.
    let n = t.host.shells.lock().unwrap().len();
    t.frame();
    t.frame();
    assert_eq!(t.host.shells.lock().unwrap().len(), n);
    // End rest: the alarm goes.
    t.press("rest:line");
    t.press("end rest");
    t.settle();
    assert_eq!(t.last().alarm, Alarm::None);
    // Thrown away: nothing shown, nothing scheduled.
    let session = t.a.workout().unwrap().session;
    t.a.send(crate::store::Cmd::Discard(session));
    t.settle();
    assert_eq!(t.last(), Shell::IDLE);
}

#[test]
fn a_rest_spanning_a_sleep_ends_on_time_by_the_boot_clock() {
    let mut t = lifting(Link::spawn(Source::Demo(48)), Clock::pinned(MON));
    t.press("LOG SET ");
    t.settle();
    let tm = t.a.wk.timer.unwrap();
    let total = tm.total_seconds as i64;
    // The phone sleeps for the whole rest: the frame clock (CLOCK_MONOTONIC) stands still, the
    // boot and wall clocks move on.
    t.a.clock.shift = (total * 1000 + 1_000, total * 1000 + 1_000);
    t.frame();
    assert!(t.a.wk.timer.unwrap().is_finished(t.a.rest_ms()), "over by the boot clock");
    assert_eq!(t.last().alarm, Alarm::Keep);
}

#[test]
fn a_rest_saved_before_a_reboot_comes_back_with_the_time_left_by_the_wall_clock() {
    let dir = Temp::new("reboot");
    let mut t = T::new(Link::spawn(Source::Dir(dir.0.clone())), false, Clock::pinned(MON), FRAME);
    t.press("empty");
    t.press("continue");
    t.press("build");
    t.settle();
    let k = t.a.train_key().unwrap();
    t.a.key(k);
    t.settle();
    t.press("lift");
    t.settle();
    t.press("LOG SET ");
    t.settle();
    let total = t.a.wk.timer.unwrap().total_seconds as i64;
    let at = t.now;
    drop(t);
    // The phone restarts 30 s later: the boot clock reads 5 s, the wall clock 30 s on.
    let mut clock = Clock::pinned(MON);
    clock.shift = (5_000 - crate::app::PINNED_BOOT_MS - (at / 1_000_000) as i64, 30_000);
    let mut u = T::new(Link::spawn(Source::Dir(dir.0.clone())), false, clock, at);
    let k = u.a.train_key().unwrap();
    u.a.key(k);
    u.frame();
    let tm = u.a.wk.timer.expect("the rest came back");
    let left = tm.remaining_ms(u.a.rest_ms());
    // Logged a few frames before `at`; 30 s of wall time have passed since.
    assert!((total * 1000 - 31_000..=total * 1000 - 29_000).contains(&left), "{left} of {total} s");
    assert!(tm.end_at_ms < 5_000 + total * 1000, "on the new boot's clock");
    // The shell re-arms the alarm on the new boot's clock.
    assert!(matches!(u.last().alarm, Alarm::At { boot_ms, .. } if boot_ms == tm.end_at_ms));
}

/// Not a check: writes the parts of a Kotlin backup to the folder `AVEX_MAKE_BACKUP` names
/// (`database.db` from the fixture, `settings.preferences_pb` with the appearance keys Kotlin
/// keeps, and `progress_photos/index.json` for six photos `p1.jpg`..`p6.jpg` with their poses in
/// the titles), for a fresh-install run by hand: add real JPEGs and an `avatar.jpg`, zip the
/// folder's contents, and import the ZIP with `--import` or the first run's picker.
/// `AVEX_MAKE_BACKUP=/dir cargo test --locked -- --ignored writes_a_backups_parts`.
#[test]
#[ignore]
fn writes_a_backups_parts() {
    use room_fixture::P;
    let Some(dir) = std::env::var_os("AVEX_MAKE_BACKUP").map(PathBuf::from) else {
        panic!("set AVEX_MAKE_BACKUP to a folder")
    };
    std::fs::create_dir_all(dir.join("progress_photos")).unwrap();
    let _ = std::fs::remove_file(dir.join("database.db"));
    room_fixture::fixture(&dir.join("database.db"));
    let prefs = room_fixture::prefs_file(&[
        ("days_per_week", P::I(3)), ("user_name", P::S("Antho")), ("user_goal", P::S("build_muscle")), ("plate_weight_lb", P::D(15.0)),
        ("first_day_monday", P::B(true)), ("program_generation_seed", P::L(42)), ("priority_muscles", P::Set(&["chest", "shoulders"])),
        ("liked_exercises", P::Set(&["goblet-squat"])), ("disliked_exercises", P::Set(&["db-fly"])), ("max_db_weight_lb", P::D(20.0)),
        ("rest_compound_seconds", P::I(150)),
        ("accent_color_hex", P::S("#d4761f")), ("accent_enabled", P::B(true)), ("amoled_mode", P::B(true)), ("app_icon", P::S("MoltenEmber")),
    ]);
    std::fs::write(dir.join("settings.preferences_pb"), prefs).unwrap();
    // Six photos over the fixture's ten weeks, three poses at each end.
    let day = room_fixture::DAY;
    let at = |d: i64| room_fixture::BASE + d * day + 8 * 3_600_000;
    let rows: Vec<String> = [(1, 2, "front"), (2, 2, "side"), (3, 2, "back"), (4, 65, "front"), (5, 65, "side"), (6, 65, "back")]
        .iter()
        .map(|(n, d, pose)| format!(r#"{{"file": "p{n}.jpg", "takenAtMs": {}, "title": "{pose}"}}"#, at(*d)))
        .collect();
    std::fs::write(dir.join("progress_photos/index.json"), format!("[{}]", rows.join(", "))).unwrap();
}

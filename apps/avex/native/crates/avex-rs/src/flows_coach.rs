//! The coach's screens driven by taps (stage 3): the pass run when the app comes to the front,
//! the notifications feed behind Train's bell (where Train's coach section went), Undo and its put-back, the Coach page's lenses, the check-in, the Gear page
//! and the card's cue. A real store behind the real worker; "today" pinned, no clock read, no
//! network.

use std::path::PathBuf;
use std::sync::Arc;
use std::time::Duration;

use jiff::civil::{Date, Time, date};
use jiff::tz::TimeZone;
use relay_gym::avex::Avex;

use crate::app::{App, Clock, Host, Next, Page};
use crate::coach::{self, Trail};
use crate::store::{Cmd, Link, Source};
use crate::today::{CoachData, State};
use crate::ui::{Phase, Touch};

struct Quiet;
impl Host for Quiet {
    fn log(&self, _: &str) {}
}

const MON: Date = date(2026, 11, 30);
const TUE: Date = date(2026, 12, 1);
const LIMIT: Duration = Duration::from_secs(30);

fn app_on(source: Source, today: Date) -> (App, u64) {
    let mut a = App::new(Arc::new(Quiet), 0, Link::spawn(source), Clock::pinned(today));
    a.resize(780.0, 1736.0, 0.0, 0.0);
    assert!(a.settle_store(LIMIT), "the store answered");
    let mut now = 16_000_000;
    crate::clock::pin(now);
    a.frame(now);
    now += 16_000_000;
    (a, now)
}

fn settle(a: &mut App, now: &mut u64) {
    assert!(a.settle_store(LIMIT));
    crate::clock::pin(*now);
    a.frame(*now);
    *now += 16_000_000;
}

fn touch(a: &mut App, now: &mut u64, phase: Phase, x: f32, y: f32) {
    crate::clock::pin(*now);
    a.touch(Touch { id: 1, phase, x: x * 2.0, y: y * 2.0, t_ns: *now });
    *now += 20_000_000;
}

/// A tap at (x, y) units, then a frame.
fn tap(a: &mut App, now: &mut u64, x: f32, y: f32) -> Next {
    touch(a, now, Phase::Down, x, y);
    touch(a, now, Phase::Up, x, y);
    crate::clock::pin(*now);
    let n = a.frame(*now);
    *now += 16_000_000;
    n
}

fn rect(a: &App, name: &str) -> [f32; 4] {
    a.ui.marks.iter().find(|m| m.0 == name).map(|m| m.1).unwrap_or_else(|| panic!("no {name} on screen: {:?}", a.ui.marks.iter().map(|m| &m.0).collect::<Vec<_>>()))
}

fn tap_mark(a: &mut App, now: &mut u64, name: &str) -> Next {
    // A page just opened draws its controls on its first frame.
    if !a.ui.marks.iter().any(|m| m.0 == name) {
        crate::clock::pin(*now);
        a.frame(*now);
        *now += 16_000_000;
    }
    let r = rect(a, name);
    tap(a, now, r[0] + r[2] / 2.0, r[1] + r[3] / 2.0)
}

/// Train's bell: the notifications feed, read by the store.
fn open_feed(a: &mut App, now: &mut u64) {
    tap_mark(a, now, "bell");
    assert_eq!(a.page, Page::Feed);
    settle(a, now);
}

fn train(a: &App) -> crate::today::Train {
    match &a.state {
        Some(crate::today::State::Ready { train, .. }) => (**train).clone(),
        _ => panic!("no program"),
    }
}

fn data(a: &App) -> CoachData {
    a.coach_data().expect("the coach was read").clone()
}

/// A store on disk, seeded by `seed`, for a test that reads it back beside the app.
struct Disk(PathBuf);
impl Disk {
    fn new(name: &str, seed: impl FnOnce(&mut Avex)) -> Disk {
        let dir = std::env::temp_dir().join(format!("avex-coach-{name}-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        let mut a = Avex::open(&dir.join("avex.db")).unwrap();
        seed(&mut a);
        Disk(dir)
    }
    fn store(&self) -> Avex {
        Avex::open(&self.0.join("avex.db")).unwrap()
    }
    fn source(&self) -> Source {
        Source::Dir(self.0.clone())
    }
}
impl Drop for Disk {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

fn utc() -> TimeZone {
    TimeZone::UTC
}

fn noon(d: Date) -> i64 {
    crate::seed::at(d, Time::constant(12, 0, 0, 0), &utc())
}

// The pass when the app opens

#[test]
fn opening_on_a_monday_runs_the_pass_once_and_the_feed_shows_its_changes() {
    let disk = Disk::new("monday", |a| crate::seed::demo(a, MON, &utc(), 48).unwrap());
    assert!(disk.store().coach_record(None, 50).unwrap().is_empty(), "no pass before the app opens");
    let (mut a, mut now) = app_on(disk.source(), MON);
    let d = data(&a);
    let week = d.week.clone().expect("this week's pass ran");
    assert_eq!(week.week_id, "2026-W49");
    assert!(week.ran_at >= noon(MON), "run at the open's time, not the seed's");
    let rows = coach::week_rows(&d);
    assert_eq!(rows.len(), week.changes.iter().filter(|c| c.kind != "gear_advice").count());
    assert!(!rows.is_empty(), "the demo's stalls make changes: {:?}", week.hold_reason);
    // Train lists none of it: the bell counts them, and the feed behind it holds the rows.
    assert!(!a.ui.marks.iter().any(|m| m.0.starts_with("change:") || m.0 == "coach"), "the coach is off Train");
    open_feed(&mut a, &mut now);
    for c in &rows {
        assert!(a.ui.marks.iter().any(|m| m.0 == format!("change:{}", c.id)), "row {} is on the feed", c.id);
    }
    assert!(a.back());
    assert_eq!(a.page, Page::Tabs);
    assert_eq!(coach::count_words(&d), format!("{} change{}", rows.len(), if rows.len() == 1 { "" } else { "s" }));
    // The zone was written.
    assert_eq!(disk.store().setting(relay_gym::avex::TIME_ZONE).unwrap().as_deref(), Some("UTC"));
    // Back to the front the same day, then a new open later in the week: nothing changes.
    let before = disk.store().coach_record(None, 50).unwrap();
    a.front();
    settle(&mut a, &mut now);
    drop(a);
    let (b, _) = app_on(disk.source(), date(2026, 12, 3));
    assert_eq!(disk.store().coach_record(None, 50).unwrap(), before, "a second open in the week writes nothing");
    assert_eq!(data(&b).week.unwrap().ran_at, week.ran_at);
}

#[test]
fn a_week_with_no_change_says_why_in_the_passs_words() {
    let (a, _) = app_on(Source::CoachDemo(48, 3), TUE);
    let d = data(&a);
    let w = d.week.clone().unwrap();
    assert!(coach::week_rows(&d).is_empty());
    assert_eq!(coach::count_words(&d), "No changes");
    let hold = w.hold_reason.clone().expect("a hold says why");
    assert_eq!(coach::zero_line(&d), hold);
}

#[test]
fn the_block_line_follows_block_state() {
    let (a, _) = app_on(Source::CoachDemo(48, 0), TUE);
    let d = data(&a);
    let b = d.block.clone().expect("a block runs");
    let (left, right) = coach::block_words(&d).unwrap();
    assert_eq!(left, format!("Week {} of {}", b.block.week_index, b.block.planned_weeks));
    assert_eq!(right, format!("Deload in {} weeks", b.weeks_to_deload));
    let cells = coach::block_cells(&d);
    assert_eq!(cells.len(), b.block.planned_weeks as usize);
    assert_eq!(cells[b.block.week_index as usize - 1], crate::theme::accent());
    // The deload week says so.
    let (a, _) = app_on(Source::CoachDemo(48, 2), TUE);
    let d = data(&a);
    assert!(d.block.as_ref().unwrap().deload_running);
    assert_eq!(coach::block_words(&d).unwrap().0, "Deload week");
    let train = match &a.state {
        Some(crate::today::State::Ready { train, .. }) => train.clone(),
        _ => panic!(),
    };
    assert!(train.reason.contains("Deload week"), "{}", train.reason);
}

// Undo

#[test]
fn undo_restores_the_slot_says_so_and_can_be_put_back() {
    let disk = Disk::new("undo", |a| crate::seed::coach_demo(a, TUE, &utc(), 48, 0).unwrap());
    let (mut a, mut now) = app_on(disk.source(), TUE);
    let d = data(&a);
    let c = coach::week_rows(&d).into_iter().find(|c| coach::trail(c, &d) == Trail::Undo).cloned().expect("an untried change");
    let slot_of = |s: &Avex| {
        s.program().unwrap().unwrap().days.iter().flat_map(|x| x.slots.clone()).find(|x| x.exercise_id == c.target_key)
            .map(|x| (x.sets, x.reps, x.cue))
    };
    let applied = slot_of(&disk.store());
    open_feed(&mut a, &mut now);
    tap_mark(&mut a, &mut now, &format!("undo:{}", c.id));
    settle(&mut a, &mut now);
    let d = data(&a);
    let after = d.week.as_ref().unwrap().changes.iter().find(|x| x.id == c.id).unwrap().clone();
    assert_eq!(after.status, "reverted");
    assert_eq!(coach::trail(&after, &d), Trail::Word("Put back"), "the row says so in place");
    let snack = a.snack.clone().expect("a snackbar, never a confirm");
    assert_eq!(snack.text, format!("Undone: {}", coach::row_title(&c)));
    assert_eq!(snack.redo, Some(c.id), "the store can put it back");
    let undone = slot_of(&disk.store());
    assert_ne!(undone, applied, "the slot is as it was before the change");
    let before = relay_gym::avex::parse_json(c.undo_data.as_deref().unwrap()).unwrap();
    let b0 = &before["slots"][0];
    assert_eq!(undone.clone().unwrap().1, b0["reps"].as_str().unwrap());
    assert_eq!(undone.unwrap().2, b0["cue"].as_str().unwrap());
    // "Put back" on the snackbar.
    tap_mark(&mut a, &mut now, "put-back");
    settle(&mut a, &mut now);
    assert_eq!(slot_of(&disk.store()), applied);
    assert_eq!(a.snack.as_ref().unwrap().text, format!("Put back: {}", coach::row_title(&c)));
    let d = data(&a);
    assert_eq!(d.week.unwrap().changes.iter().find(|x| x.id == c.id).unwrap().status, "applied");
}

#[test]
fn an_undo_the_store_refuses_is_said_in_its_words() {
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 0), TUE);
    let d = data(&a);
    // A put-back is not undone; the store says no.
    let c = d.record.iter().flat_map(|w| &w.changes).find(|c| c.kind == "revert").cloned().expect("the demo put one back");
    a.send(crate::store::Cmd::UndoChange(c.id));
    settle(&mut a, &mut now);
    assert_eq!(a.snack.unwrap().text, coach::REFUSED.replace("{}", &coach::row_title(&c)));
}

#[test]
fn a_change_past_its_14_days_shows_its_outcome() {
    let disk = Disk::new("outcome", |a| crate::seed::coach_demo(a, TUE, &utc(), 48, 0).unwrap());
    let ids: Vec<i64> = {
        let (a, _) = app_on(disk.source(), TUE);
        coach::week_rows(&data(&a)).iter().filter(|c| coach::watched(c)).map(|c| c.id).collect()
    };
    assert!(!ids.is_empty());
    // Sixteen days on: the watch has settled them.
    let (mut a, mut now) = app_on(disk.source(), date(2026, 12, 17));
    let d = data(&a);
    for id in &ids {
        let c = d.record.iter().flat_map(|w| &w.changes).find(|c| c.id == *id).unwrap();
        assert_ne!(c.outcome, "pending", "{c:?}");
        assert!(["Held", "Put back", "Not followed"].contains(&coach::outcome_word(c)));
    }
    // On the record, under "Earlier", each with its tag.
    a.open_coach();
    a.frame(now);
    now += 16_000_000;
    tap_mark(&mut a, &mut now, "lens:record");
    assert_eq!(a.coach.as_ref().unwrap().lens, coach::Lens::Record);
    settle(&mut a, &mut now);
}

// The Coach page

#[test]
fn each_lens_equals_the_stores_read() {
    let disk = Disk::new("lenses", |a| crate::seed::coach_demo(a, TUE, &utc(), 48, 0).unwrap());
    let (mut a, mut now) = app_on(disk.source(), TUE);
    let d = data(&a);
    let s = disk.store();
    assert_eq!(d.week, s.coach_week(d.now, &utc()).unwrap());
    assert_eq!(d.record, s.coach_record(None, crate::today::RECORD_PAGE).unwrap());
    assert_eq!(d.fatigue, s.fatigue_reading(d.now, &utc()).unwrap());
    assert_eq!(d.block, s.block_state(d.now, &utc()).unwrap());
    assert_eq!(d.today, s.today(d.now, &utc()).unwrap());
    // The feed's row opens the page; its lenses by tap; Back returns to the feed, then to Train.
    open_feed(&mut a, &mut now);
    tap_mark(&mut a, &mut now, "coach");
    assert_eq!(a.page, Page::Coach);
    for (name, lens) in [("lens:record", coach::Lens::Record), ("lens:readings", coach::Lens::Readings), ("lens:this week", coach::Lens::Week)] {
        tap_mark(&mut a, &mut now, name);
        assert_eq!(a.coach.as_ref().unwrap().lens, lens);
    }
    tap_mark(&mut a, &mut now, "back");
    assert_eq!(a.page, Page::Feed);
    tap_mark(&mut a, &mut now, "back");
    assert_eq!(a.page, Page::Tabs);
}

// The feed

#[test]
fn the_bell_counts_what_is_new_and_opening_the_feed_reads_it() {
    let disk = Disk::new("bell", |a| crate::seed::coach_demo(a, TUE, &utc(), 48, 1).unwrap());
    let (mut a, mut now) = app_on(disk.source(), TUE);
    let d = data(&a);
    let t = train(&a);
    assert_eq!(t.feed_seen, None, "never opened");
    let changes = coach::week_rows(&d).len();
    assert!(changes > 0 && d.advice.is_some());
    let offer = usize::from(a.offer_checkin());
    assert_eq!(crate::notify::waiting(Some(&d), None, a.offer_checkin()), changes + 1 + offer, "each change, the advice, the check-in");
    // Opening the feed is what reads it: the store keeps when, and only the check-in still counts.
    open_feed(&mut a, &mut now);
    let seen = train(&a).feed_seen.expect("the store kept when the feed was opened");
    assert_eq!(disk.store().setting(crate::store::FEED_SEEN_KEY).unwrap(), Some(seen.to_string()));
    assert_eq!(crate::notify::waiting(Some(&data(&a)), Some(seen), a.offer_checkin()), offer);
    // A change made after that counts again.
    assert_eq!(crate::notify::waiting(Some(&data(&a)), Some(d.week.as_ref().unwrap().ran_at - 1), false), changes + 1);
    // Nothing read, nothing due: no count.
    assert_eq!(crate::notify::waiting(None, None, false), 0);
}

#[test]
fn the_feed_groups_what_needs_you_then_the_coach_then_cardio() {
    use crate::notify::{self, Act, End};
    // The plain demo: the check-in is due.
    let (a, _) = app_on(Source::Demo(48), TUE);
    assert!(a.offer_checkin());
    let t = train(&a);
    let g = notify::groups(t.coach.as_deref(), t.cardio.as_deref(), true);
    assert_eq!(g[0].label, notify::NEEDS_YOU);
    assert_eq!(g[0].rows[0].end, End::Key("Check in", Act::Checkin));
    assert!(g[0].rows[0].hot, "what needs you is in the accent");
    assert!(notify::meta(&g).starts_with("1 needs you"), "{}", notify::meta(&g));
    // The gear demo: the changes with their ends, the advice, the block, the way into the page.
    let (a, _) = app_on(Source::CoachDemo(48, 1), TUE);
    let d = data(&a);
    let t = train(&a);
    let g = notify::groups(t.coach.as_deref(), t.cardio.as_deref(), false);
    assert_eq!(g.iter().map(|x| x.label).collect::<Vec<_>>(), [notify::COACH, notify::CARDIO]);
    assert_eq!(g[0].count, coach::count_words(&d));
    let rows = &g[0].rows;
    for c in coach::week_rows(&d) {
        let r = rows.iter().find(|r| r.mark == format!("change:{}", c.id)).expect("each change has its row");
        assert_eq!((r.title.clone(), r.detail.clone()), (coach::row_title(c), coach::row_line(c)));
        match coach::trail(c, &d) {
            Trail::Undo => assert_eq!(r.end, End::Key("Undo", Act::Undo(c.id))),
            Trail::Days(n) => assert_eq!(r.end, End::Word(format!("{n} day{} left", if n == 1 { "" } else { "s" }), false)),
            Trail::Word(w) => assert_eq!(r.end, End::Word(w.into(), w == "Held")),
            Trail::None => assert_eq!(r.end, End::None),
        }
    }
    let advice = rows.iter().find(|r| r.mark == "advice").expect("the gear advice");
    assert_eq!((advice.title.clone(), advice.goes.clone()), (coach::advice_words(d.advice.as_ref().unwrap()).0, Some(Act::Gear)));
    let block = rows.iter().find(|r| r.mark == "block").expect("the block");
    assert_eq!((block.title.clone(), block.detail.clone()), coach::block_words(&d).unwrap());
    assert_eq!(block.meter, coach::block_cells(&d));
    assert_eq!(rows.last().unwrap().goes, Some(Act::Coach), "the Coach page stays reachable");
    // The planned cardio, in the Cardio tab's own words (`cardio::planned_feed`): a row logs
    // against its plan, or opens what was logged against it.
    let feed = crate::cardio::planned_feed(&t.cardio.as_ref().unwrap().week).expect("cardio is planned");
    assert_eq!(g[1].count, feed.heading);
    for n in &feed.rows {
        let r = g[1].rows.iter().find(|r| r.mark == format!("planned:{}", n.plan.uid)).unwrap();
        assert!(r.title.ends_with(&n.title), "{}", r.title);
        assert_eq!(r.detail, n.line);
        assert_eq!(r.goes, Some(n.plan.logged.map_or(Act::LogPlanned(n.plan.uid.clone()), Act::OpenCardio)));
    }
    assert_eq!(g[1].rows.iter().any(|r| r.mark == "finishers"), feed.finishers.is_some());
    // A week the coach held says why, and a deload's block row does not repeat its change's name.
    let (a, _) = app_on(Source::CoachDemo(48, 3), TUE);
    let t = train(&a);
    let g = notify::groups(t.coach.as_deref(), None, false);
    assert_eq!((g[0].rows[0].title.as_str(), g[0].rows[0].detail.clone()), ("No changes this week", coach::zero_line(&data(&a))));
    let (a, _) = app_on(Source::CoachDemo(48, 2), TUE);
    let t = train(&a);
    let g = notify::groups(t.coach.as_deref(), None, false);
    let block = g[0].rows.iter().find(|r| r.mark == "block").unwrap();
    assert!(block.title.starts_with("Week ") && block.detail == "Deload week", "{block:?}");
    // Nothing read and nothing due: no groups, and the page says what lands here.
    assert!(notify::groups(None, None, false).is_empty());
}

#[test]
fn the_feeds_rows_go_where_they_say_and_back_returns_to_the_feed() {
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 1), TUE);
    open_feed(&mut a, &mut now);
    tap_mark(&mut a, &mut now, "advice");
    assert_eq!(a.page, Page::Gear);
    assert!(a.back());
    assert_eq!(a.page, Page::Feed, "Gear opened from the feed goes back to it");
    let c = coach::week_rows(&data(&a))[0].id;
    tap_mark(&mut a, &mut now, &format!("change:{c}"));
    assert_eq!(a.page, Page::Coach, "a change's row opens the Coach page");
    assert!(a.back());
    assert_eq!(a.page, Page::Feed);
    let planned = a.ui.marks.iter().map(|m| m.0.clone()).find(|m| m.starts_with("planned:"));
    if planned.is_none() {
        a.frame(now);
        now += 16_000_000;
    }
    // A planned session's row: the log sheet over the feed, filled in from its plan.
    let planned = a.ui.marks.iter().map(|m| m.0.clone()).find(|m| m.starts_with("planned:")).expect("the planned cardio");
    let plan = train(&a).cardio.unwrap().week.planned.iter().find(|p| format!("planned:{}", p.uid) == planned).cloned().unwrap();
    assert!(plan.logged.is_none(), "the demo's cardio days are still to come");
    tap_mark(&mut a, &mut now, &planned);
    assert_eq!(a.page, Page::Feed);
    let sheet = a.clog.as_ref().expect("the log sheet");
    assert_eq!(sheet.planned.as_ref().map(|p| p.0.clone()), Some(plan.uid.clone()));
    assert_eq!(sheet.duration, plan.prescription.total_minutes().to_string());
    assert!(a.back());
    assert!(a.clog.is_none());
    assert_eq!(a.page, Page::Feed, "the sheet closes over the feed");
    // The finishers go to the Cardio tab.
    tap_mark(&mut a, &mut now, "finishers");
    assert_eq!((a.page, a.tab), (Page::Tabs, crate::app::Tab::Cardio));
    assert!(a.feed.is_none());
}

#[test]
fn todays_planned_cardio_is_logged_from_the_feed_and_then_opens_what_was_logged() {
    use crate::notify::{self, Act, End};
    use relay_gym::avex::PlannedState;
    // Wednesday of the cardio demo: today's answer is the planned session.
    let wed = date(2026, 12, 2);
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 4), wed);
    let plan = train(&a).cardio.unwrap().week.planned.into_iter().find(|p| p.state == PlannedState::Today).expect("today is planned");
    let mark = format!("planned:{}", plan.uid);
    let row = |a: &App| {
        let t = train(a);
        notify::groups(t.coach.as_deref(), t.cardio.as_deref(), false).into_iter().find(|g| g.label == notify::CARDIO).unwrap().rows.into_iter().find(|r| r.mark == mark).unwrap()
    };
    let r = row(&a);
    assert!(r.title.starts_with("Today · "), "{}", r.title);
    assert_eq!(r.end, End::Key("Log", Act::LogPlanned(plan.uid.clone())), "today's session carries its verb");
    // Its key opens the sheet on the plan, over the feed; saving it marks the plan done.
    open_feed(&mut a, &mut now);
    tap_mark(&mut a, &mut now, &format!("key:{mark}"));
    assert_eq!(a.clog.as_ref().and_then(|s| s.planned.clone()).map(|p| p.0), Some(plan.uid.clone()));
    tap_mark(&mut a, &mut now, "c-save");
    settle(&mut a, &mut now);
    assert!(a.clog.is_none());
    assert_eq!(a.page, Page::Feed, "still on the feed");
    let done = train(&a).cardio.unwrap().week.planned.into_iter().find(|p| p.uid == plan.uid).unwrap();
    let id = done.logged.expect("logged against the plan");
    assert_eq!(done.state, PlannedState::Done);
    let r = row(&a);
    assert_eq!((r.end.clone(), r.goes.clone()), (End::Word("Done".into(), false), Some(Act::OpenCardio(id))));
    // The done row opens what was logged: its page, over the feed.
    tap_mark(&mut a, &mut now, &mark);
    settle(&mut a, &mut now);
    assert_eq!(a.page, Page::CardioSession);
    assert_eq!(a.cpage.as_ref().map(|l| l.id), Some(id));
    assert!(a.back());
    assert_eq!(a.page, Page::Feed);
}

#[test]
fn train_draws_the_last_workouts_bars_and_its_record() {
    let (a, _) = app_on(Source::CoachDemo(48, 0), TUE);
    let t = train(&a);
    let (last, weight) = (&t.readings[0], &t.readings[1]);
    assert!(last.bars && !weight.bars, "bars for the workouts, a line for the weight");
    assert!(last.trend.len() >= 2 && last.trend.len() <= 7);
    assert!(!weight.pr);
    // The tag follows the store's record flag for that workout.
    assert_eq!(last.pr, t.recent.iter().find(|r| !r.cardio).is_some_and(|r| r.pr) && last.value.is_some());
    // Different day is gone from the page, and the bell is on it.
    assert!(!a.ui.marks.iter().any(|m| m.0 == "different-day"));
    assert!(a.ui.marks.iter().any(|m| m.0 == "bell"));
}

// The check-in

#[test]
fn the_checkin_saves_replaces_and_its_line_follows_the_sliders() {
    let disk = Disk::new("checkin", |a| crate::seed::demo(a, TUE, &utc(), 48).unwrap());
    let (mut a, mut now) = app_on(disk.source(), TUE);
    assert!(a.offer_checkin(), "offered once a day");
    // It is the feed's first row, under Needs you, with its verb on a key.
    open_feed(&mut a, &mut now);
    tap_mark(&mut a, &mut now, "key:checkin");
    settle(&mut a, &mut now);
    let s = disk.store();
    let at = |a: &App| a.clock.when(0).now;
    let line = |s: &Avex, c: &relay_gym::avex::CheckinInput, now: i64| s.checkin_preview(TUE, c, now, &utc()).unwrap().line;
    assert_eq!(a.checkin.as_ref().unwrap().line, line(&s, &Default::default(), at(&a)));
    // A tap at the sleep slider's left end: Rough. A drag on soreness to its right end: Very.
    let r = rect(&a, "slider:0");
    tap(&mut a, &mut now, r[0] + 12.0, r[1] + r[3] / 2.0);
    settle(&mut a, &mut now);
    let r = rect(&a, "slider:1");
    let y = r[1] + r[3] / 2.0;
    touch(&mut a, &mut now, Phase::Down, r[0] + r[2] / 2.0, y);
    for k in 1..=6 {
        touch(&mut a, &mut now, Phase::Move, r[0] + r[2] / 2.0 + k as f32 * 30.0, y);
        a.frame(now);
    }
    touch(&mut a, &mut now, Phase::Up, r[0] + r[2] - 12.0, y);
    settle(&mut a, &mut now);
    let sheet = a.checkin.clone().unwrap();
    assert_eq!(sheet.answers[..2], [Some(1), Some(5)]);
    let input = sheet.input();
    assert_eq!(sheet.line, line(&s, &input, at(&a)), "the store's line for these answers");
    assert!(sheet.line.starts_with("Today: targets ease"), "{}", sheet.line);
    // Keys move the focused slider.
    a.arrow(0, 1);
    a.arrow(-1, 0);
    assert_eq!(a.checkin.as_ref().unwrap().answers[2], Some(3), "an unanswered slider starts in the middle");
    a.arrow(1, 0);
    settle(&mut a, &mut now);
    assert_eq!(a.checkin.as_ref().unwrap().answers[2], Some(4));
    // The weight, typed, and Save.
    tap_mark(&mut a, &mut now, "weight");
    a.type_text("171.4");
    a.frame(now);
    now += 16_000_000;
    tap_mark(&mut a, &mut now, "save");
    settle(&mut a, &mut now);
    assert!(a.checkin.is_none());
    let (saved, _) = s.checkin(TUE).unwrap().unwrap();
    assert_eq!((saved.sleep_quality, saved.soreness, saved.stress), (Some(1), Some(5), Some(4)));
    assert_eq!(s.body_weights(TUE, TUE).unwrap().iter().map(|w| w.weight_lb).collect::<Vec<_>>(), [171.4]);
    assert!(!a.offer_checkin(), "once a day");
    // A second check-in the same day replaces the first.
    a.open_checkin();
    settle(&mut a, &mut now);
    assert_eq!(a.checkin.as_ref().unwrap().answers[0], Some(1), "opened with today's answers");
    a.arrow(0, -3);
    a.arrow(1, 0);
    a.frame(now);
    now += 16_000_000;
    tap_mark(&mut a, &mut now, "save");
    settle(&mut a, &mut now);
    let (again, _) = s.checkin(TUE).unwrap().unwrap();
    assert_eq!(again.sleep_quality, Some(2));
    // Later puts it off for the day.
    let (mut b, mut now) = app_on(Source::CoachDemo(48, 3), TUE);
    let _ = std::mem::take(&mut b.checkin_later);
    b.open_checkin();
    settle(&mut b, &mut now);
    tap_mark(&mut b, &mut now, "later");
    assert!(b.checkin.is_none());
    assert_eq!(b.checkin_later, Some(TUE));
}

// Gear

#[test]
fn bought_them_adds_the_pair_and_the_advice_goes() {
    let disk = Disk::new("bought", |a| crate::seed::coach_demo(a, TUE, &utc(), 48, 1).unwrap());
    let (mut a, mut now) = app_on(disk.source(), TUE);
    let size = data(&a).advice.clone().expect("a standing advice").size_lb.unwrap();
    open_feed(&mut a, &mut now);
    tap_mark(&mut a, &mut now, "advice");
    assert_eq!(a.page, Page::Gear);
    tap_mark(&mut a, &mut now, "bought");
    settle(&mut a, &mut now);
    let d = data(&a);
    assert!(d.gear.dumbbells().contains(&size));
    assert!(d.advice.as_ref().is_none_or(|x| x.size_lb != Some(size)), "{:?}", d.advice);
    assert!(disk.store().gear().unwrap().dumbbells().contains(&size));
}

#[test]
fn not_now_quiets_the_advice() {
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 1), TUE);
    assert!(data(&a).advice.is_some());
    open_feed(&mut a, &mut now);
    tap_mark(&mut a, &mut now, "advice");
    tap_mark(&mut a, &mut now, "not-now");
    settle(&mut a, &mut now);
    let d = data(&a);
    assert!(d.advice.is_none());
    assert!(d.quiet_until.unwrap() > d.now + 50 * 86_400_000);
}

#[test]
fn the_stack_and_a_pair_are_set_through_the_store() {
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 0), TUE);
    a.open_gear();
    a.frame(now);
    now += 16_000_000;
    tap_mark(&mut a, &mut now, "stack");
    assert!(a.focus.is(crate::gear::PLATES_FIELD));
    for _ in 0..4 {
        a.backspace();
    }
    a.type_text("12");
    a.enter();
    a.frame(now);
    now += 16_000_000;
    settle(&mut a, &mut now);
    assert_eq!(data(&a).gear.stack_plates, Some(12));
    tap_mark(&mut a, &mut now, "add-pair");
    a.type_text("25");
    a.enter();
    a.frame(now);
    now += 16_000_000;
    settle(&mut a, &mut now);
    assert!(data(&a).gear.dumbbells().contains(&25.0));
    assert!(a.back());
    assert_eq!(a.page, Page::Tabs);
}

#[test]
fn the_rack_shows_owned_pairs_the_gaps_between_and_the_size_advised() {
    use crate::gear::{SlotState as S, rack, summary};
    use relay_gym::gear::Gear;
    let g = Gear { dumbbells_lb: vec![10.0, 20.0], plate_lb: 15.0, stack_plates: Some(16) };
    let r: Vec<(f64, S)> = rack(&g, Some(15.0)).iter().map(|s| (s.lb, s.state)).collect();
    assert_eq!(r, vec![(5.0, S::Missing), (10.0, S::Owned), (15.0, S::Advised), (20.0, S::Owned)]);
    assert_eq!(summary(&g), "2 pairs, 10 to 20 lb · 16 plates of 15 lb");
    // An odd owned size takes its place; past the rack's room only owned and advised stay.
    let odd = Gear { dumbbells_lb: vec![12.5], plate_lb: 15.0, stack_plates: None };
    assert!(rack(&odd, None).iter().any(|s| s.lb == 12.5 && s.state == S::Owned));
    assert_eq!(summary(&odd), "1 pair, 12.5 lb · stack not counted");
    let heavy = Gear { dumbbells_lb: vec![10.0, 80.0], plate_lb: 15.0, stack_plates: None };
    assert_eq!(rack(&heavy, Some(85.0)).iter().map(|s| s.lb).collect::<Vec<_>>(), vec![10.0, 80.0, 85.0]);
    // Nothing owned: the rack keeps its shape, 5 to 25 lb, all empty.
    let none = Gear { dumbbells_lb: vec![], plate_lb: 15.0, stack_plates: None };
    let r = rack(&none, None);
    assert_eq!((r.len(), r.iter().all(|s| s.state == S::Missing)), (5, true));
    assert!(summary(&none).starts_with("No pairs yet"));
}

#[test]
fn a_pair_tapped_on_the_rack_is_removed_and_undo_puts_it_back() {
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 1), TUE);
    let step = |a: &mut App, now: &mut u64, s: &str| {
        a.script(s).unwrap();
        for _ in 0..3 {
            settle(a, now);
        }
    };
    a.open_gear();
    settle(&mut a, &mut now);
    settle(&mut a, &mut now);
    assert_eq!(data(&a).gear.dumbbells(), [10.0, 20.0]);
    assert!(!a.ui.marks.iter().any(|m| m.0 == "pair-remove"), "nothing picked: no Remove");
    // A pair not owned is not a tap; an owned one picks it and shows Remove.
    assert!(!a.ui.marks.iter().any(|m| m.0 == "pair:15"));
    step(&mut a, &mut now, "tap:pair:20");
    assert_eq!(a.gear.as_ref().unwrap().picked, Some(20.0));
    step(&mut a, &mut now, "tap:pair-remove");
    assert_eq!(data(&a).gear.dumbbells(), [10.0]);
    assert_eq!(a.gear.as_ref().unwrap().picked, None);
    let sn = a.snack.clone().expect("said, with Undo");
    assert_eq!(sn.text, "Removed the 20 lb pair");
    assert_eq!(sn.undo_profile, Some(crate::profile::Undo::Pair(20.0)));
    step(&mut a, &mut now, "tap:undo");
    assert_eq!(data(&a).gear.dumbbells(), [10.0, 20.0]);
    // Tapping the picked pair again lets it go.
    step(&mut a, &mut now, "tap:pair:10");
    step(&mut a, &mut now, "tap:pair:10");
    assert_eq!(a.gear.as_ref().unwrap().picked, None);
}

// Leave out is asked for from the day page too, with Settings' own sheet: the arms out for some
// days take the arm lifts off the day, the row says until when, and they come back from it (the
// owner, 2026-12-05: "can't seem to be able to say no legs or arms for this X days or forever").

#[test]
fn a_body_part_is_left_out_and_put_back_from_the_day_page() {
    use relay_gym::avex::SkipFor;
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 1), TUE);
    let step = |a: &mut App, now: &mut u64, s: &str| {
        a.script(s).unwrap();
        for _ in 0..4 {
            settle(a, now);
        }
    };
    let plan = |a: &App| a.plan_data.clone().expect("the plan was read");
    let arm = |a: &App| plan(a).days.iter().flat_map(|d| d.lifts.clone()).filter(|l| l.muscle == "Biceps" || l.muscle == "Triceps").count();
    step(&mut a, &mut now, "tap:train-title");
    assert!(arm(&a) > 0, "the plan trains the arms");
    assert_eq!(plan(&a).skips, relay_gym::avex::Skips::default());
    step(&mut a, &mut now, "tap:leave-out");
    assert_eq!(a.plan.as_ref().unwrap().sheet, Some(crate::plan::Sheet::LeaveOut([SkipFor::No; 3], crate::settings::LEAVE_OUT_DAYS)));
    step(&mut a, &mut now, "tap:skip-days:minus");
    step(&mut a, &mut now, "tap:skip-days:minus");
    step(&mut a, &mut now, "tap:skip:arms:days");
    step(&mut a, &mut now, "tap:sheet-save");
    assert_eq!(a.plan.as_ref().unwrap().sheet, None);
    let d = plan(&a);
    assert_eq!((d.skips.arms, d.skips.legs), (SkipFor::Week, SkipFor::No));
    assert_eq!(d.skip_back, Some(TUE.checked_add(jiff::Span::new().days(5)).unwrap()), "five days, today the first");
    assert_eq!(arm(&a), 0, "no curl, no triceps work on any day");
    // The sheet opens on what is out and the days still to go, and puts the arms back.
    step(&mut a, &mut now, "tap:leave-out");
    assert_eq!(a.plan.as_ref().unwrap().sheet, Some(crate::plan::Sheet::LeaveOut([SkipFor::No, SkipFor::Week, SkipFor::No], 5)));
    step(&mut a, &mut now, "tap:skip:arms:in-the-plan");
    step(&mut a, &mut now, "tap:sheet-save");
    assert_eq!(plan(&a).skips, relay_gym::avex::Skips::default());
    assert!(arm(&a) > 0);
}

// The owner, 2026-12-06: "I don't need the app for my legs ... I need 4 days a week upper body
// and lower body like my lower back. Just making sure the training are adapted to something
// being removed." Four days a week, a beginner's plan, the legs left out for good from the sheet.

#[test]
fn the_legs_left_out_for_good_leave_four_days_with_the_lower_back_on_two() {
    use relay_gym::avex::SkipFor;
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 1), TUE);
    let step = |a: &mut App, now: &mut u64, s: &str| {
        a.script(s).unwrap();
        for _ in 0..4 {
            settle(a, now);
        }
    };
    let plan = |a: &App| a.plan_data.clone().expect("the plan was read");
    step(&mut a, &mut now, "tap:train-title");
    let before = plan(&a);
    assert_eq!(before.days.len(), 4, "four days a week");
    assert!(before.days.iter().flat_map(|d| &d.lifts).any(|l| l.muscle == "Quads"), "the plan trains the legs");
    assert!(before.days.iter().flat_map(|d| &d.lifts).all(|l| l.muscle != "Lower back"), "with the legs in, the hinge is a hamstring lift");
    step(&mut a, &mut now, "tap:leave-out");
    step(&mut a, &mut now, "tap:skip:legs:for-good");
    step(&mut a, &mut now, "tap:sheet-save");
    let d = plan(&a);
    assert_eq!((d.skips.legs, d.skip_back), (SkipFor::Always, None));
    assert_eq!(crate::settings::leave_out_words(&d.skips, d.skip_back), "Legs for good");
    // Four days still, each one a day of the week, none of them thin.
    assert_eq!(d.days.iter().map(|x| x.name.as_str()).collect::<std::collections::BTreeSet<_>>(), ["Pull A", "Pull B", "Push A", "Push B"].into());
    assert!(d.days.iter().all(|x| !x.when.is_empty() && (5..=6).contains(&x.lifts.len())), "{:?}", d.days.iter().map(|x| (&x.when, x.lifts.len())).collect::<Vec<_>>());
    let legs = ["Quads", "Hamstrings", "Glutes", "Calves"];
    assert!(d.days.iter().flat_map(|x| &x.lifts).all(|l| !legs.contains(&l.muscle.as_str())), "no leg lift");
    // The lower back on the two pull days, the day's last lift: the hinge, then the extension.
    let lower_back: Vec<(&str, &str, u32)> = d.days.iter().flat_map(|x| x.lifts.iter().map(move |l| (x, l)))
        .filter(|(_, l)| l.muscle == "Lower back").map(|(x, l)| (x.name.as_str(), l.name.as_str(), l.sets)).collect();
    let mut sorted = lower_back.clone();
    sorted.sort();
    assert_eq!(sorted, [("Pull A", "DB Romanian Deadlift", 2), ("Pull B", "Superman", 2)]);
    for x in d.days.iter().filter(|x| x.name.starts_with("Pull")) {
        assert_eq!(x.lifts.last().unwrap().muscle, "Lower back", "{}", x.name);
    }
    assert_eq!(d.days.iter().filter(|x| x.lifts.iter().any(|l| l.muscle == "Core")).count(), 2, "the core kept two days");
    // Its swaps are lower-back lifts, not leg curls.
    let hinge = d.days.iter().flat_map(|x| &x.lifts).find(|l| l.name == "DB Romanian Deadlift").unwrap();
    assert_eq!(hinge.swaps.iter().map(|s| s.name.as_str()).collect::<Vec<_>>(), ["Superman", "Bodyweight Good Morning"]);
    // Saved again with nothing changed, nothing moves; back in the plan, the leg days return.
    step(&mut a, &mut now, "tap:leave-out");
    step(&mut a, &mut now, "tap:sheet-save");
    assert_eq!(plan(&a).days, d.days);
    step(&mut a, &mut now, "tap:leave-out");
    step(&mut a, &mut now, "tap:skip:legs:in-the-plan");
    step(&mut a, &mut now, "tap:sheet-save");
    let back = plan(&a);
    assert_eq!(back.skips, relay_gym::avex::Skips::default());
    assert!(back.days.len() == 4 && back.days.iter().flat_map(|x| &x.lifts).any(|l| l.muscle == "Quads"));
}

// The day page: Train's title opens the day's plan, the next days are its tabs, and a lift is
// edited from its sheet (the owner's first-workout list, 2026-12-04).

#[test]
fn the_title_opens_the_days_plan_and_its_lifts_are_edited_there() {
    use crate::plan::Sheet;
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 1), TUE);
    let step = |a: &mut App, now: &mut u64, s: &str| {
        a.script(s).unwrap();
        for _ in 0..4 {
            settle(a, now);
        }
    };
    let plan = |a: &App| a.plan_data.clone().expect("the plan was read");
    let named = match &a.state {
        Some(State::Ready { train, .. }) => train.plan_day.clone(),
        _ => panic!("ready"),
    };
    step(&mut a, &mut now, "tap:train-title");
    assert_eq!(a.page, Page::Plan);
    let d = plan(&a);
    assert_eq!(d.days[0].key, named, "the day Train names comes first");
    assert!(d.days.len() >= 2 && d.days.iter().all(|x| !x.lifts.is_empty()));
    assert!(d.days[0].lifts.iter().all(|l| !l.target.is_empty()), "each lift with the coach's first set");
    // The next day is a tab away.
    step(&mut a, &mut now, &format!("tap:day:{}", d.days[1].name.to_lowercase()));
    assert_eq!(a.plan.as_ref().unwrap().day, d.days[1].key);
    let day = |a: &App| plan(a).days[1].clone();
    let lift = day(&a).lifts.iter().find(|l| !l.yours && !l.swaps.is_empty() && l.sets < relay_gym::avex::MAX_SLOT_SETS).expect("a lift of the coach's").clone();
    let at = day(&a).lifts.iter().position(|l| l.slot == lift.slot).unwrap();
    let find = |a: &App| day(a).lifts.into_iter().find(|l| l.slot == lift.slot);
    // Its sets: one more, and the slot is yours.
    step(&mut a, &mut now, &format!("tap:lift:{}", lift.id));
    assert_eq!(a.plan.as_ref().unwrap().sheet, Some(Sheet::Lift(lift.slot.clone())));
    step(&mut a, &mut now, "tap:sets-more");
    let l = find(&a).unwrap();
    assert_eq!((l.sets, l.yours), (lift.sets + 1, true));
    assert!(a.ui.marks.iter().any(|m| m.0 == "plan-release"), "what you set can go back to the coach");
    step(&mut a, &mut now, "tap:plan-release");
    assert!(!find(&a).unwrap().yours);
    // Its place: one down (or up, from the day's end).
    let (key, to) = if at + 1 < day(&a).lifts.len() { ("tap:move-down", at + 1) } else { ("tap:move-up", at - 1) };
    step(&mut a, &mut now, key);
    assert_eq!(day(&a).lifts[to].slot, lift.slot);
    // Another lift every week, and back to the plan's own.
    step(&mut a, &mut now, "tap:plan-swap");
    assert_eq!(a.plan.as_ref().unwrap().sheet, Some(Sheet::Swap(lift.slot.clone())));
    let other = lift.swaps[0].clone();
    step(&mut a, &mut now, &format!("tap:swap-to:{}", other.id));
    let l = find(&a).unwrap();
    assert_eq!((l.id.as_str(), l.original.as_deref(), l.yours), (other.id.as_str(), Some(lift.name.as_str()), true));
    assert_eq!(a.plan.as_ref().unwrap().sheet, None);
    step(&mut a, &mut now, &format!("tap:lift:{}", other.id));
    step(&mut a, &mut now, "tap:plan-back");
    let l = find(&a).unwrap();
    assert_eq!((l.id.as_str(), l.original.as_deref(), l.yours), (lift.id.as_str(), None, false));
    // Out of the day: said with Undo, and listed under the day to put back.
    let n = day(&a).lifts.len();
    step(&mut a, &mut now, &format!("tap:lift:{}", lift.id));
    step(&mut a, &mut now, "tap:plan-remove");
    assert_eq!(day(&a).lifts.len(), n - 1);
    assert_eq!(day(&a).removed, vec![(lift.slot.clone(), lift.name.clone())]);
    assert_eq!(a.snack.as_ref().map(|s| s.text.clone()), Some(format!("Took {} out of {}", lift.name, day(&a).name)));
    step(&mut a, &mut now, "tap:undo");
    assert_eq!((day(&a).lifts.len(), day(&a).removed.len()), (n, 0));
    step(&mut a, &mut now, &format!("tap:lift:{}", lift.id));
    step(&mut a, &mut now, "tap:plan-remove");
    step(&mut a, &mut now, &format!("tap:put-back:{}", lift.slot));
    assert_eq!((day(&a).lifts.len(), day(&a).removed.len()), (n, 0));
    // Back: an open sheet first, then the page.
    step(&mut a, &mut now, &format!("tap:lift:{}", lift.id));
    assert!(a.back());
    assert_eq!((a.page, a.plan.as_ref().unwrap().sheet.clone()), (Page::Plan, None));
    assert!(a.back());
    assert_eq!(a.page, Page::Tabs);
}

#[test]
fn a_day_whose_workout_is_open_is_read_only_on_its_page() {
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 1), TUE);
    let named = match &a.state {
        Some(State::Ready { train, .. }) => train.plan_day.clone(),
        _ => panic!("ready"),
    };
    a.send(Cmd::Start(named.clone()));
    for _ in 0..3 {
        settle(&mut a, &mut now);
    }
    a.page = Page::Tabs;
    a.open_plan(&named);
    for _ in 0..3 {
        settle(&mut a, &mut now);
    }
    let d = a.plan_data.clone().unwrap();
    let day = d.days.iter().find(|x| x.key == named).unwrap();
    assert!(day.open);
    assert!(!a.ui.marks.iter().any(|m| m.0.starts_with("lift:")), "its lifts are not keys");
    // The store holds the rule too.
    a.send(Cmd::PlanSets(day.lifts[0].slot.clone(), 1));
    for _ in 0..3 {
        settle(&mut a, &mut now);
    }
    assert_eq!(a.plan_data.clone().unwrap().days.iter().find(|x| x.key == named).unwrap().lifts[0].sets, day.lifts[0].sets);
}

#[test]
fn back_from_gear_returns_where_it_was_opened() {
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 1), TUE);
    // From Settings.
    a.open_settings();
    a.open_gear();
    a.frame(now);
    now += 16_000_000;
    assert_eq!(a.page, Page::Gear);
    assert!(a.back());
    assert_eq!(a.page, Page::Settings);
    assert!(a.back());
    assert_eq!(a.page, Page::Tabs);
    // From the tabs (Profile's wrench): back to them.
    a.open_gear();
    a.frame(now);
    assert_eq!(a.page, Page::Gear);
    assert!(a.back());
    assert_eq!(a.page, Page::Tabs);
    // From the Coach page: back to it.
    a.open_coach();
    a.open_gear();
    assert!(a.back());
    assert_eq!(a.page, Page::Coach);
}

#[test]
fn a_hidden_lift_is_listed_in_settings_and_shown_again() {
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 1), TUE);
    let step = |a: &mut App, now: &mut u64, s: &str| {
        a.script(s).unwrap();
        for _ in 0..3 {
            settle(a, now);
        }
    };
    let hidden = |a: &App| a.pdata.as_ref().unwrap().hidden.clone();
    a.tab = crate::app::Tab::Profile;
    settle(&mut a, &mut now);
    a.open_settings();
    for _ in 0..3 {
        settle(&mut a, &mut now);
    }
    step(&mut a, &mut now, "tap:cat:training");
    // None hidden: the row says so and opens nothing.
    assert!(hidden(&a).is_empty());
    assert_eq!(crate::settings::hidden_words(&hidden(&a)), "None");
    assert!(!a.ui.marks.iter().any(|m| m.0 == "set:hidden-lifts"), "nothing to show again: not a control");
    a.send(crate::store::Cmd::Dislike("db-fly".into()));
    for _ in 0..3 {
        settle(&mut a, &mut now);
    }
    let h = hidden(&a);
    assert_eq!(h.len(), 1);
    assert_eq!(h[0].0, "db-fly");
    assert_ne!(h[0].1, "db-fly", "listed by its name, not its id");
    assert_eq!(crate::settings::hidden_words(&h), h[0].1);
    // Its row opens the list; "Show again" takes the lift off it and the sheet closes with the last.
    step(&mut a, &mut now, "tap:set:hidden-lifts");
    assert_eq!(a.settings.as_ref().unwrap().sheet, Some(crate::settings::Sheet::Hidden));
    step(&mut a, &mut now, "tap:show:db-fly");
    assert!(hidden(&a).is_empty());
    assert_eq!(a.settings.as_ref().unwrap().sheet, None);
    // Gear no longer lists them.
    a.send(crate::store::Cmd::Dislike("db-fly".into()));
    settle(&mut a, &mut now);
    a.open_gear();
    settle(&mut a, &mut now);
    settle(&mut a, &mut now);
    assert!(!a.ui.marks.iter().any(|m| m.0.starts_with("show:")), "Gear holds the gear only");
}

#[test]
fn a_holiday_is_set_in_settings_listed_and_taken_away() {
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 1), TUE);
    let step = |a: &mut App, now: &mut u64, s: &str| {
        a.script(s).unwrap();
        // The tap, the write's answer, then Profile's read again.
        for _ in 0..3 {
            settle(a, now);
        }
    };
    a.tab = crate::app::Tab::Profile;
    settle(&mut a, &mut now);
    a.open_settings();
    // Settings asks for Profile's read when it shows; its rows come with the answer.
    for _ in 0..3 {
        settle(&mut a, &mut now);
    }
    assert!(a.pdata.is_some(), "Profile's read came");
    for s in ["tap:cat:training", "tap:set:holidays", "tap:holiday-days:plus", "tap:sheet-save"] {
        step(&mut a, &mut now, s);
    }
    let h = a.pdata.as_ref().unwrap().holidays.clone();
    assert_eq!(h.len(), 1);
    // From tomorrow, eight days with both ends.
    assert_eq!((h[0].start, h[0].end), (date(2026, 12, 2), date(2026, 12, 9)));
    assert_eq!(crate::settings::holidays_words(&h, TUE), "Dec 2 to Dec 9");
    step(&mut a, &mut now, "tap:set:holidays");
    step(&mut a, &mut now, &format!("tap:holiday-remove:{}", h[0].id));
    assert!(a.pdata.as_ref().unwrap().holidays.is_empty());
    // Not silent: the snackbar says it, and its Undo sets the holiday again.
    let sn = a.snack.clone().expect("a snackbar");
    assert_eq!(sn.text, "Holiday removed: Dec 2 to Dec 9");
    assert!(matches!(sn.undo_profile, Some(crate::profile::Undo::Holiday(..))));
    step(&mut a, &mut now, "tap:undo");
    let back = &a.pdata.as_ref().unwrap().holidays;
    assert_eq!(back.len(), 1);
    assert_eq!((back[0].start, back[0].end), (date(2026, 12, 2), date(2026, 12, 9)));
}

#[test]
fn trains_week_draws_days_away_and_leaves_them_off_the_count() {
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 1), TUE);
    let before = train(&a);
    let planned = |t: &crate::today::Train| t.week_count.split(" of ").nth(1).unwrap().parse::<u32>().unwrap();
    // Away Wednesday to Sunday: Thursday and Friday's lifting is off the week.
    a.send(crate::store::Cmd::AddHoliday(date(2026, 12, 2), date(2026, 12, 6)));
    for _ in 0..2 {
        settle(&mut a, &mut now);
    }
    let t = train(&a);
    let lifting_away = [3, 4].iter().filter(|i| before.week[**i].1 != crate::today::Mark::Rest).count() as u32;
    assert_eq!(planned(&t), planned(&before) - lifting_away);
    for (i, (_, m)) in t.week.iter().enumerate().skip(2) {
        assert_eq!(*m, crate::today::Mark::Holiday, "day {i}");
    }
    assert_eq!(t.week[0].1, before.week[0].1, "Monday as it was");
}

#[test]
fn holidays_side_by_side_are_one_time_away_and_next_is_the_first_day_back() {
    // Wednesday, a rest day in the demo's week, inside two holidays that touch.
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 1), date(2026, 12, 2));
    a.send(crate::store::Cmd::AddHoliday(date(2026, 11, 28), date(2026, 12, 3)));
    a.send(crate::store::Cmd::AddHoliday(date(2026, 12, 4), date(2026, 12, 10)));
    for _ in 0..2 {
        settle(&mut a, &mut now);
    }
    let t = train(&a);
    assert_eq!(t.title, "On holiday");
    assert!(t.reason.contains("until Thu 10 Dec"), "{}", t.reason);
    // What was trained on Monday and Tuesday, inside the holiday, is still on the count: "2 of 2",
    // never "2 of 0" (the demo misses about one planned day in sixteen, so it can be "1 of 1").
    let (done, of) = t.week_count.split_once(" of ").unwrap();
    assert!(done == of && done != "0", "{}", t.week_count);
    // The demo lifts Monday: the first day back is Friday 11, and Monday 14 is the next Monday.
    assert!(t.plan.starts_with("Next: ") && (t.plan.contains("Fri 11 Dec") || t.plan.contains("Mon 14 Dec")), "{}", t.plan);
}

#[test]
fn away_until_joins_holidays_that_touch_or_overlap() {
    use crate::today::away_until;
    let b = [(date(2026, 11, 28), date(2026, 12, 3)), (date(2026, 12, 4), date(2026, 12, 10)), (date(2026, 12, 20), date(2026, 12, 22))];
    assert_eq!(away_until(&b, date(2026, 12, 1)), Some(date(2026, 12, 10)));
    assert_eq!(away_until(&b, date(2026, 12, 21)), Some(date(2026, 12, 22)), "a gap keeps them apart");
    assert_eq!(away_until(&b, date(2026, 12, 15)), None);
}

// The card

#[test]
fn the_cards_cue_fills_the_box() {
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 0), TUE);
    let k = a.train_key().unwrap();
    a.key(k);
    settle(&mut a, &mut now);
    a.script("lift").unwrap();
    a.frame(now);
    now += 16_000_000;
    // The first of the day's lifts whose card has a cue (which lift that is moves with the demo's
    // history: the coach's passes over it decide the plan).
    let w = a.workout().unwrap().clone();
    let slot = loop {
        let shown = a.wk.shown.clone().unwrap();
        let slot = w.day.slots.iter().find(|s| s.exercise_id == shown).unwrap().clone();
        if slot.target_cue.is_some() {
            break slot;
        }
        assert_ne!(w.day.slots.last().map(|s| &s.exercise_id), Some(&shown), "a lift of the demo's day has a cue");
        a.script("next").unwrap();
        a.frame(now);
        now += 16_000_000;
    };
    // Another number in the box, then the cue.
    if let Some(i) = &mut a.wk.input {
        i.reps = 3;
        i.rtext = "3".into();
    }
    a.frame(now);
    now += 16_000_000;
    tap_mark(&mut a, &mut now, "cue");
    let i = a.wk.input.clone().unwrap();
    assert_eq!(Some(i.reps), slot.targets[0].reps);
    assert_eq!(i.load, slot.targets[0].load);
}

#[test]
fn no_frame_is_asked_for_while_nothing_moves() {
    let (mut a, mut now) = app_on(Source::CoachDemo(48, 0), TUE);
    assert_eq!(a.frame(now), Next::OnInput);
    now += 16_000_000;
    a.open_coach();
    a.frame(now);
    now += 16_000_000;
    assert_eq!(a.frame(now), Next::OnInput);
    a.open_gear();
    a.frame(now);
    now += 16_000_000;
    assert_eq!(a.frame(now), Next::OnInput);
}

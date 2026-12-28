//! Weeks of training played through the app's own loop: open it (`catch_up`), do what the page
//! says, finish (`after_workout`). The lifter is made up: each lift has a true strength that grows
//! a little each workout, and he does the reps the targets ask when he can, the last set as far
//! as it goes. `prints_twelve_weeks` prints the story the report quotes.

use super::super::*;
use super::Why;
use crate::e1rm::epley;
use crate::generator::{self, GenerationParams, Preferences};
use crate::library::{self, ExerciseUnit};
use crate::progression::DAY_MS;
use crate::week::{self as wk};
use jiff::tz::TimeZone;
use std::collections::{BTreeMap, BTreeSet};

const HOUR: i64 = 3_600_000;
const MON: i64 = 1_767_571_200_000; // 2026-01-05T00:00:00Z, a Monday
const FOUR: [bool; 7] = [true, true, false, true, true, false, false];

fn utc() -> TimeZone { TimeZone::UTC }
fn at(day: i64) -> i64 { MON + day * DAY_MS }

struct Sim {
    a: Avex,
    /// Each lift's true strength: an estimated max in pounds, or reps for a bodyweight lift.
    strength: BTreeMap<String, f64>,
    /// What a workout adds, as a share.
    gain: f64,
    stuck: BTreeSet<String>,
    log: Vec<String>,
}

impl Sim {
    fn new() -> Sim {
        let mut a = Avex::open_in_memory().unwrap();
        a.rebuild_program(FOUR, "build_muscle", "beginner", None, 7, MON).unwrap();
        a.set_stack_plates(Some(10), MON).unwrap();
        Sim { a, strength: BTreeMap::new(), gain: 0.012, stuck: BTreeSet::new(), log: Vec::new() }
    }

    fn open(&mut self, day: i64) -> Today {
        let now = at(day) + 8 * HOUR;
        let newest = self.a.changes().unwrap().last().map_or(0, |c| c.id);
        self.a.catch_up(now, &utc()).unwrap();
        for c in self.a.changes().unwrap().iter().filter(|c| c.id > newest) { self.log.push(format!("day {day:>3}   coach: {} ({})", c.summary, c.reason)); }
        let cursor = self.a.cursor().unwrap();
        self.a.catch_up(now + 1, &utc()).unwrap();
        assert_eq!(self.a.cursor().unwrap(), cursor, "day {day}: opening it again changes nothing {:?}", self.a.conn.query_row("SELECT key || '=' || value FROM settings WHERE seq > ?1", [cursor], |r| r.get::<_, String>(0)));
        self.a.today(now, &utc()).unwrap()
    }

    /// Opens the app on `day` and trains when it says to, at `form` of full strength, doing only
    /// the first `lifts` lifts.
    fn day(&mut self, day: i64, form: f64, lifts: usize) -> Option<AfterWorkout> {
        let today = self.open(day);
        let key = today.directive.day_key.filter(|_| today.directive.kind == crate::week::directive::Kind::Train)?;
        Some(self.train(day, &key, form, lifts))
    }

    fn train(&mut self, day: i64, key: &str, form: f64, lifts: usize) -> AfterWorkout {
        let start = at(day) + 18 * HOUR;
        let s = self.a.start_workout(key, start).unwrap();
        let v = self.a.day_with_targets(key).unwrap().unwrap();
        let gear = self.a.gear().unwrap();
        let mut t = start;
        let mut line = Vec::new();
        for c in v.slots.iter().take(lifts) {
            let compound = !library::pattern_of(&c.exercise_id).is_isolation();
            let body = c.unit == ExerciseUnit::Bodyweight;
            // Where he starts: a load he could do about eleven times.
            let begin = match (c.unit, compound) { (ExerciseUnit::Bodyweight, _) => 14.0, (ExerciseUnit::Plates, true) => epley(60.0, 11), (ExerciseUnit::Plates, _) => epley(30.0, 12),
                (_, true) => epley(20.0, 11), _ => epley(10.0, 13) };
            let e = self.strength.entry(c.exercise_id.clone()).or_insert(begin);
            let mut did = Vec::new();
            for (i, target) in c.targets.iter().enumerate() {
                let load = target.load.unwrap();
                let lb = match load { Load::Lb(x) => { assert!(gear.is_available(c.unit, x), "{x} lb is not owned"); x } Load::Plates(n) => { assert!(gear.is_available(c.unit, n * gear.plate_lb)); n * gear.plate_lb } _ => 0.0 };
                let can = if body { *e * form } else { 30.0 * (*e * form / lb - 1.0) } - i as f64 * 0.7;
                let last = i + 1 == c.targets.len();
                let reps = if last && c.all_out { can } else { can.min(target.reps.unwrap_or(10) as f64) }.floor().max(1.0) as i32;
                t += 90_000;
                self.a.log_set(&LogSet { session: s, exercise_id: c.exercise_id.clone(), slot_key: c.slot_key.clone(), uid: None, load, reps, rpe: None,
                    to_failure: false, duration_seconds: None, assisted: false, warmup: false, completed_at: t }).unwrap();
                did.push(format!("{}×{reps}", if body { "bw".into() } else if c.unit == ExerciseUnit::Plates { format!("{}p", lb / gear.plate_lb) } else { format!("{lb}") }));
            }
            if !self.stuck.contains(&c.exercise_id) { *e *= 1.0 + self.gain; }
            line.push(format!("{} {}", c.name, did.join(" ")));
        }
        self.a.finish_workout(s, t + 60_000).unwrap();
        self.log.push(format!("day {day:>3} {}: {}", v.day.name, line.join(" | ")));
        let done = self.a.after_workout(s, t + 60_000, &utc()).unwrap();
        assert!(done.changes.iter().filter(|c| c.kind != "revert").count() <= 1, "one change a workout at most");
        for c in &done.changes { self.log.push(format!("day {day:>3}   after: {} ({})", c.summary, c.reason)); }
        let lately = self.a.changes().unwrap().iter().filter(|c| c.applied_at.is_some_and(|x| x > t - 7 * DAY_MS) && !matches!(c.kind.as_str(), "revert" | "deload" | "gear_advice")).count();
        assert!(lately <= CHANGES_A_WEEK + 1, "{lately} changes in seven days");
        done
    }

    fn keys(&self) -> Vec<String> {
        self.a.recent_sessions(500).unwrap().iter().rev().map(|r| r.session.day_key.clone()).collect()
    }

    /// The first target of a lift on a day, as it stands: reps and pounds.
    fn target(&self, key: &str, lift: &str, day: i64) -> (f64, i32, String) {
        let v = self.a.day_with_targets_at(key, Some(at(day))).unwrap().unwrap();
        let c = v.slots.iter().find(|c| c.exercise_id == lift).unwrap_or_else(|| panic!("{lift} is not on {key}"));
        let lb = match c.targets[0].load { Some(Load::Lb(x)) => x, Some(Load::Plates(n)) => n * 15.0, _ => 0.0 };
        (lb, c.targets[0].reps.unwrap(), c.target_reason.clone())
    }
}

const PRESS: &str = "mwm-seated-bench-press";
const ALL: usize = 99;

#[test]
fn prints_twelve_weeks() {
    let mut s = Sim::new();
    for d in 0..84 { s.day(d, 1.0, ALL); }
    println!("{}", s.log.join("\n"));
    let p = s.a.program().unwrap().unwrap();
    for d in &p.days { println!("{}: {}", d.name, d.slots.iter().map(|x| format!("{} {}×{}", x.exercise_id, x.sets, x.reps)).collect::<Vec<_>>().join(", ")); }
    assert_eq!(s.keys().len(), 48, "four a week, every week");
    assert!(p.days.iter().flat_map(|d| &d.slots).all(|x| (2..=5).contains(&x.sets)));
    // What is asked keeps up with what he has: never far under it, never past it.
    for d in &p.days {
        for x in &d.slots {
            let (lb, reps, why) = s.target(&d.day_key, &x.exercise_id, 84);
            if lb == 0.0 { continue; }
            let has = s.strength.get(&x.exercise_id).copied().unwrap_or(0.0);
            let asked = epley(lb, reps) / has;
            assert!((0.80..=1.02).contains(&asked), "{} asks {:.0}%", x.exercise_id, asked * 100.0);
            println!("{:<24} {lb} × {reps}, asked {:.0}% of what he has ({why})", x.exercise_id, epley(lb, reps) / has * 100.0);
        }
    }
}

/// A missed day is the next one done; the order never breaks, whatever is missed.
#[test]
fn a_missed_day_moves_and_is_not_lost() {
    let mut s = Sim::new();
    let order = ["upper-a", "lower-a", "upper-b", "lower-b"];
    let missed = [1, 8, 10, 15, 17, 18];
    for d in 0..28 { if !missed.contains(&d) { s.day(d, 1.0, ALL); } }
    let keys = s.keys();
    assert_eq!(keys.len(), 16 - missed.len() + missed.iter().filter(|d| !FOUR[(**d % 7) as usize]).count());
    for (i, k) in keys.iter().enumerate() { assert_eq!(k, order[i % 4], "{keys:?}"); }
    // The week on the page names what will really be trained.
    let next = s.open(28).directive.day_key.unwrap();
    assert_eq!(next, order[keys.len() % 4]);
    assert_eq!(s.a.schedule().unwrap().unwrap()[0], next);
}

#[test]
fn a_workout_cut_under_half_comes_again() {
    let mut s = Sim::new();
    assert!(!s.day(0, 1.0, ALL).unwrap().again);
    assert!(s.day(1, 1.0, 1).unwrap().again);
    assert_eq!(s.open(3).directive.day_key.as_deref(), Some("lower-a"));
    assert!(!s.day(3, 1.0, ALL).unwrap().again);
    assert_eq!(s.open(4).directive.day_key.as_deref(), Some("upper-b"));
}

/// One bad day takes nothing off the next; two in a row are believed.
#[test]
fn one_bad_day_does_not_lower_the_targets() {
    let mut s = Sim::new();
    for d in 0..21 { s.day(d, 1.0, ALL); }
    let before = s.target("upper-a", PRESS, 21);
    s.day(21, 0.85, ALL); // upper-a
    for d in 22..28 { s.day(d, 1.0, ALL); }
    let after = s.target("upper-a", PRESS, 28);
    println!("{before:?}\n{after:?}");
    assert_eq!(after.0, before.0, "the same load");
    assert!(after.1 >= before.1 - 1, "{} reps asked before, {} after a bad day", before.1, after.1);
    assert!(after.2.starts_with(crate::coach::OFF_DAY), "{}", after.2);
    s.day(28, 0.85, ALL);
    for d in 29..35 { s.day(d, 1.0, ALL); }
    let twice = s.target("upper-a", PRESS, 35);
    println!("{twice:?}");
    assert!(epley(twice.0, twice.1) < epley(after.0, after.1), "two in a row are where he is");
}

/// Two weeks away: the first workout back is easier, and within three weeks he is past where he was.
#[test]
fn a_break_eases_him_back() {
    let mut s = Sim::new();
    for d in 0..21 { s.day(d, 1.0, ALL); }
    let before = s.target("upper-a", PRESS, 21);
    s.strength.values_mut().for_each(|e| *e *= 0.95);
    let changes = s.a.changes().unwrap().len();
    let back = s.target("upper-a", PRESS, 35);
    println!("{before:?}\n{back:?}");
    assert!(back.0 == before.0 && back.1 < before.1, "fewer reps at the same load");
    s.day(35, 1.0, ALL);
    assert_eq!(s.a.changes().unwrap().len(), changes, "no change to the plan on the first day back");
    for d in 36..56 { s.day(d, 1.0, ALL); }
    let now = s.target("upper-a", PRESS, 56);
    assert!(epley(now.0, now.1) >= epley(before.0, before.1), "{before:?} then {now:?}");
}

/// A lift that stops moving is changed without being asked, once, and then left alone to be judged.
#[test]
fn a_stalled_lift_is_changed_and_then_judged() {
    let mut s = Sim::new();
    s.stuck.insert("db-lateral-raise".into());
    s.stuck.insert(PRESS.into());
    for d in 0..70 { s.day(d, 1.0, ALL); }
    println!("{}", s.log.iter().filter(|l| l.contains("coach:") || l.contains("after:")).cloned().collect::<Vec<_>>().join("\n"));
    let c = s.a.changes().unwrap();
    let on: Vec<&CoachChange> = c.iter().filter(|c| [PRESS, "db-lateral-raise"].contains(&c.target_key.as_str()) && c.kind != "revert").collect();
    assert!(!on.is_empty(), "a stall was acted on");
    for w in on.windows(2) {
        if w[0].target_key == w[1].target_key && w[0].status == "applied" { assert!(w[1].applied_at.unwrap() - w[0].applied_at.unwrap() >= 13 * DAY_MS, "{} then {}", w[0].summary, w[1].summary); }
    }
}

#[test]
fn a_lift_that_hurts_leaves_the_plan_on_every_day() {
    let mut s = Sim::new();
    s.day(0, 1.0, ALL);
    // The leg curl is on both lower days; the overhead press loads the shoulders.
    let slot = |a: &Avex, id: &str| a.program().unwrap().unwrap().days.iter().flat_map(|d| d.slots.clone()).find(|x| x.exercise_id == id).unwrap().slot_key;
    let k = slot(&s.a, "leg-curl");
    let to = s.a.replace_lift(None, &k, Why::Dislike, at(1)).unwrap().unwrap();
    println!("leg curl → {to}");
    let p = s.a.program().unwrap().unwrap();
    assert!(p.days.iter().flat_map(|d| &d.slots).all(|x| x.exercise_id != "leg-curl"));
    assert_eq!(p.days.iter().flat_map(|d| &d.slots).filter(|x| x.original_exercise_id.as_deref() == Some("leg-curl") && !x.locked).count(), 2);
    let k = slot(&s.a, "db-overhead-press");
    let to = s.a.replace_lift(None, &k, Why::Hurts, at(1)).unwrap();
    println!("overhead press → {to:?}");
    let left = s.a.program().unwrap().unwrap().days.iter().flat_map(|d| d.slots.clone()).find(|x| x.slot_key == k);
    // Every other lift filed under the shoulders loads them too, or is on the day already: it goes.
    assert!(left.is_none_or(|x| !library::contraindications_of(&x.exercise_id).contains(&library::ProblemArea::Shoulders)));
    // Every lift of the plan, hurting: what takes its place, or skipped for the day.
    for id in Sim::new().a.program().unwrap().unwrap().days.iter().flat_map(|d| d.slots.iter().map(|x| x.exercise_id.clone())).collect::<BTreeSet<_>>() {
        let mut t = Sim::new();
        let k = slot(&t.a, &id);
        println!("  {id} → {:?}", t.a.replace_lift(None, &k, Why::Hurts, at(1)).unwrap());
    }
    // Part way through: the sets done stay, the stand-in is there to do.
    let mut t = Sim::new();
    let w = t.a.start_workout("upper-a", at(0)).unwrap();
    let k = slot(&t.a, "db-overhead-press");
    t.a.log_set(&LogSet { session: w, exercise_id: "db-overhead-press".into(), slot_key: Some(k.clone()), uid: None, load: Load::Lb(20.0), reps: 6, rpe: None,
        to_failure: false, duration_seconds: None, assisted: false, warmup: false, completed_at: at(0) + 1 }).unwrap();
    t.a.replace_lift(Some(w), &k, Why::Hurts, at(0) + 2).unwrap();
    let v = t.a.day_with_targets("upper-a").unwrap().unwrap();
    println!("{:?}", v.slots.iter().map(|c| (&c.name, c.logged.is_some())).collect::<Vec<_>>());
    assert_eq!(v.slots.iter().filter(|c| c.logged.as_ref().is_some_and(|l| l.sets.len() == 1)).count(), 1);
}

/// A store from before moves to the written week once, keeps its history, and goes back when undone.
#[test]
fn an_older_store_takes_the_written_plan_once() {
    let mut a = Avex::open_in_memory().unwrap();
    let params = GenerationParams { experience: "beginner".into(), adapt: true, ..GenerationParams::new(4) };
    let made = generator::generate(&params, &a.gear().unwrap(), &Preferences::default(), 11);
    a.save_program(&params, &Preferences::default(), 11, &made, MON).unwrap();
    let mut week: [String; 7] = Default::default();
    for (i, d) in [0, 2, 4, 5].into_iter().zip(&made) { week[i] = d.key.clone(); }
    a.set_schedule(&week, MON).unwrap();
    a.set_liking("db-squat", Some(Liking::Disliked), MON).unwrap();
    let old = a.program().unwrap().unwrap();
    let s = a.start_workout(&made[0].key, MON + HOUR).unwrap();
    assert!(!a.adopt_written_plan(MON + HOUR, &utc()).unwrap(), "not under an open workout");
    a.discard_workout(s, MON + 2 * HOUR).unwrap();
    a.catch_up(MON + 3 * HOUR, &utc()).unwrap();
    let p = a.program().unwrap().unwrap();
    assert!(p.params.premade && p.uid != old.uid);
    assert!(p.days.iter().flat_map(|d| &d.slots).all(|x| x.exercise_id != "db-squat"), "a hidden lift stays hidden");
    let on = |a: &Avex| a.schedule().unwrap().unwrap().iter().map(|k| !k.is_empty()).collect::<Vec<_>>();
    assert_eq!(on(&a), [true, false, true, false, true, true, false], "his weekdays");
    let c = a.changes().unwrap().into_iter().find(|c| c.kind == "plan").unwrap();
    assert!(a.undo_coach_change(c.id, MON + 4 * HOUR).unwrap());
    assert_eq!(a.program().unwrap().unwrap().uid, old.uid);
    a.catch_up(MON + 5 * HOUR, &utc()).unwrap();
    assert_eq!(a.program().unwrap().unwrap().uid, old.uid, "undone stays undone");
    assert!(a.redo_coach_change(c.id, MON + 6 * HOUR, &utc()).unwrap());
    assert_eq!(a.program().unwrap().unwrap().uid, p.uid);
    let _ = wk::date_of(MON, &utc());
}

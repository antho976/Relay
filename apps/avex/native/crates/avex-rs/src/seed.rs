//! A lived-in store for shots and tests (`--demo`): a generated program on Monday, Tuesday,
//! Thursday and Friday, and five weeks of finished workouts before `today`, every one made through
//! the store's own calls (`start_workout`, `log_set`, `finish_workout`) from a fixed seed, so the
//! same seed and the same `today` always give the same store. Never used on the owner's store.

use jiff::civil::{Date, Time};
use jiff::tz::TimeZone;
use relay_gym::avex::{Avex, Load, LogSet, NoteTarget, SwapScope};
use relay_gym::library::{self, ExerciseTag, ExerciseUnit};
use relay_gym::rng::KotlinRandom;

/// The weekdays the demo trains on, Monday first.
pub const DAYS: [bool; 7] = [true, true, false, true, true, false, false];
/// How many weeks of workouts lie before `today`.
pub const WEEKS: i64 = 5;

/// Epoch ms of `time` on `d` in `tz`.
pub fn at(d: Date, time: Time, tz: &TimeZone) -> i64 {
    d.to_datetime(time)
        .to_zoned(tz.clone())
        .map(|z| z.timestamp().as_millisecond())
        .unwrap_or(0)
}

fn days(d: Date, n: i64) -> Date {
    d.checked_add(jiff::Span::new().days(n)).unwrap_or(d)
}

/// Seed `a` (an empty store): the program, the stack's size and the workouts.
pub fn demo(a: &mut Avex, today: Date, tz: &TimeZone, seed: u64) -> Result<(), String> {
    lived_in(a, today, tz, seed, WEEKS, None)
}

/// How many weeks of workouts the coach's demo holds.
pub const COACH_WEEKS: i64 = 8;

/// The demo with the coach lived in: [`COACH_WEEKS`] weeks, the coach's own weekly pass run at
/// 07:00 every Monday through the store's `run_weekly_pass` (this week's too), the first lift the
/// coach changes skipped in its next two workouts (so the watch puts that change back), and a
/// check-in this morning. Variant 1 has every dumbbell lift past 20 reps at 10 lb, so the gear
/// advice stands as well; variant 2 is five weeks long, so today is in the block's deload week.
pub fn coach_demo(a: &mut Avex, today: Date, tz: &TimeZone, seed: u64, variant: u8) -> Result<(), String> {
    // Variant 2 starts the history five weeks back, so this week is the block's deload week.
    // Variant 3 has one week: under the baseline, the pass holds and says why.
    let weeks = match variant {
        2 => 5,
        3 | 6 => 1,
        7 | 9 => PROFILE_WEEKS,
        _ => COACH_WEEKS,
    };
    if variant == 8 {
        // A fresh Profile: the program and the week, nothing lifted, weighed or photographed.
        let made = at(days(today, -2), Time::constant(9, 0, 0, 0), tz);
        crate::store::build(a, &DAYS, seed as i64, made)?;
        return Ok(());
    }
    lived_in(a, today, tz, seed, weeks, Some(variant))?;
    let morning = at(today, Time::constant(7, 30, 0, 0), tz);
    let c = relay_gym::avex::CheckinInput { sleep_quality: Some(4), soreness: Some(2), stress: Some(2), motivation: Some(4), ..Default::default() };
    a.log_checkin(today, &c, morning).map_err(|e| e.to_string())?;
    a.log_body_weight(today, 171.4, morning).map_err(|e| e.to_string())?;
    if variant == 5 {
        academy_progress(a, morning)?;
    }
    if variant == 7 || variant == 9 {
        body_and_photos(a, today, tz, seed)?;
    }
    if variant == 9 {
        let now = at(today, Time::constant(8, 0, 0, 0), tz);
        let rows = relay_gym::health::rows(&relay_gym::health::parse(&watch_answer(today, tz, seed)), tz);
        a.apply_health(&rows, now).map_err(|e| e.to_string())?;
    }
    Ok(())
}

/// Variant 9: what Health Connect would answer after five weeks of the watch, in the shell's line
/// format (`relay_gym::health::parse`): a night every morning (about 7 to 7.5 hours, the last week
/// a little longer), resting heart rate and HRV each morning, the day's steps, and one recorded
/// walk two days ago. Generated, never the owner's.
pub fn watch_answer(today: Date, tz: &TimeZone, seed: u64) -> String {
    use std::fmt::Write;
    let mut s = String::new();
    let mut r = seed.wrapping_mul(2_862_933_555_777_941_757).wrapping_add(3_037_000_493);
    let mut next = |n: u64| {
        r = r.wrapping_mul(6_364_136_223_846_793_005).wrapping_add(1_442_695_040_888_963_407);
        (r >> 33) % n
    };
    let first = days(today, -35);
    for i in 0..=35 {
        let d = days(first, i);
        let recent = i > 28;
        let wake = at(d, Time::constant(6, 30, 0, 0), tz) + next(40) as i64 * 60_000;
        let mins = if recent { 440 } else { 420 } + next(30) as i64;
        let _ = writeln!(s, "sleep\t{}\t{wake}\tcom.sec.android.app.shealth", wake - mins * 60_000);
        let _ = writeln!(s, "resting_hr\t{}\t{}", wake + 600_000, if recent { 56 } else { 58 } + next(3));
        let _ = writeln!(s, "hrv\t{}\t{}", wake + 600_000, if recent { 62 } else { 59 } + next(4));
        let _ = writeln!(s, "steps\t{}\t{}", at(d, Time::constant(0, 0, 0, 0), tz), 6_000 + next(5_000));
    }
    let walk = at(days(today, -2), Time::constant(18, 10, 0, 0), tz);
    let _ = writeln!(s, "exercise\t{walk}\t{}\t79\tdemo-walk-1\tcom.sec.android.app.shealth\tEvening walk", walk + 41 * 60_000);
    let from = at(first, Time::constant(0, 0, 0, 0), tz);
    let to = at(today, Time::constant(8, 0, 0, 0), tz);
    for k in ["sleep", "resting_hr", "hrv", "steps", "weight", "exercise"] {
        let f = if k == "sleep" { from - relay_gym::health::NIGHT_REACH_MS } else { from };
        let _ = writeln!(s, "done\t{k}\t{f}\t{to}");
    }
    s
}

/// Variant 7's history: long enough for every Progress window but "All".
pub const PROFILE_WEEKS: i64 = 16;

/// Variant 7: the owner's name, weigh-ins over 90 days drifting from 174.5 to 171.4, body fat,
/// waist and muscle every ten days, and eighteen placeholder photos (generated plain images, never
/// a person: `photos::placeholder`), front, side and back once a month for six months.
fn body_and_photos(a: &mut Avex, today: Date, tz: &TimeZone, seed: u64) -> Result<(), String> {
    let e = |e: relay_gym::avex::AvexError| e.to_string();
    let morning = |d: Date| at(d, Time::constant(7, 30, 0, 0), tz);
    a.set_setting("user_name", "Antho", morning(today)).map_err(e)?;
    let mut r = KotlinRandom::new(seed as i64 ^ 0xB0D1);
    let weight_on = |k: i64, noise: f64| 174.5 - 3.1 * (90 - k) as f64 / 90.0 + noise;
    for k in (0..=90).rev() {
        let d = days(today, -k);
        if k > 0 && r.next_bits(3) < 2 {
            continue; // a skipped morning now and then
        }
        let lb = if k == 0 { 171.4 } else { (weight_on(k, (r.next_bits(3) as f64 - 3.5) * 0.15) * 10.0).round() / 10.0 };
        a.log_body_weight(d, lb, morning(d)).map_err(e)?;
    }
    for (i, k) in (0..=90).rev().step_by(10).enumerate() {
        let d = days(today, -k);
        let f = i as f64 / 9.0;
        a.log_body_metric("body_fat", d, ((17.4 - 0.6 * f) * 10.0).round() / 10.0, morning(d)).map_err(e)?;
        a.log_body_metric("waist", d, ((34.0 - 0.5 * f) * relay_gym::avex::CM_PER_IN * 10.0).round() / 10.0, morning(d)).map_err(e)?;
        a.log_body_metric("lean_mass", d, ((147.4 + 0.8 * f) * 10.0).round() / 10.0, morning(d)).map_err(e)?;
    }
    for m in 0..6i64 {
        let d = days(today, -3 - 30 * m);
        for (j, pose) in ["FRONT", "SIDE", "BACK"].iter().enumerate() {
            let taken = morning(d) + j as i64 * 60_000;
            let lb = (weight_on((3 + 30 * m).min(90), 0.1 * j as f64) * 10.0).round() / 10.0;
            a.add_photo(&format!("{}{m}-{}.png", crate::photos::DEMO_PREFIX, pose.to_lowercase()), taken, pose, Some(lb), taken).map_err(e)?;
        }
    }
    Ok(())
}

/// Variant 5: the Academy part read (design 48's `academy--academy`): the course three of seven,
/// nine lessons in all, the fourth opened.
pub const ACADEMY_READ: [&str; 9] = [
    "training.getting_stronger",
    "training.effort",
    "training.volume",
    "training.swaps",
    "training.plateaus",
    "training.coming_back",
    "coach.how_it_decides",
    "coach.readiness",
    "cardio.zone2",
];

fn academy_progress(a: &mut Avex, at: i64) -> Result<(), String> {
    use relay_gym::academy::EventKind;
    for (i, id) in ACADEMY_READ.iter().enumerate() {
        a.record_lesson(id, EventKind::Completed, at - 30 * 86_400_000 + i as i64 * 86_400_000).map_err(|e| e.to_string())?;
    }
    a.record_lesson("training.form", EventKind::Opened, at - 86_400_000).map_err(|e| e.to_string())?;
    Ok(())
}

/// The demo's history: `weeks` weeks of workouts before `today`; with `coach` (its variant), the
/// weekly pass on each Monday and the program re-read before each workout, as the coach changes it.
fn lived_in(a: &mut Avex, today: Date, tz: &TimeZone, seed: u64, weeks: i64, coach: Option<u8>) -> Result<(), String> {
    let start = days(today, -7 * weeks - 7);
    let made = at(start, Time::constant(9, 0, 0, 0), tz);
    // The demo's stack: 16 plates. The owner's real count is set on his own store, not here.
    a.set_setting("stack_plates", "16", made)
        .map_err(|e| e.to_string())?;
    crate::store::build(a, &DAYS, seed as i64, made)?;
    owners_lifts(a, made)?;
    let program = a
        .program()
        .map_err(|e| e.to_string())?
        .ok_or("no program after building one")?;
    let sched = crate::today::schedule_from(
        &DAYS,
        &program
            .days
            .iter()
            .map(|d| d.day_key.clone())
            .collect::<Vec<_>>(),
    );
    let mut rng = KotlinRandom::new(seed as i64 ^ 0x5eed);
    // Effort and notes from a stream of their own, so the loads and reps stay as they were.
    let mut feel = KotlinRandom::new(seed as i64 ^ 0xeff0);
    let first = days(today, -7 * weeks);
    let mut d = first;
    // The coach's demo: the lift whose change is skipped, and how many skips are left.
    let mut skip: Option<(String, u32)> = None;
    let mut skipped_one = false;
    let end = if coach.is_some() { days(today, 1) } else { today };
    while d < end {
        if coach.is_some() && crate::today::weekday(d) == 0 {
            let out = a
                .run_weekly_pass(at(d, Time::constant(7, 0, 0, 0), tz), tz)
                .map_err(|e| format!("the pass of {d}: {e}"))?;
            if !skipped_one
                && let Some(c) = out.report.changes.iter().find(|c| matches!(c.kind.as_str(), "band_up" | "tempo" | "rep_shift"))
            {
                skip = Some((c.target_key.clone(), 2));
                skipped_one = true;
            }
        }
        if d == today {
            break;
        }
        let program = match coach {
            Some(_) => a.program().map_err(|e| e.to_string())?.ok_or("no program")?,
            None => program.clone(),
        };
        let key = &sched[crate::today::weekday(d)];
        // About one planned day in sixteen is missed.
        if !key.is_empty() && rng.next_bits(4) != 0 {
            let day = program
                .days
                .iter()
                .find(|x| &x.day_key == key)
                .ok_or("a scheduled day not in the plan")?;
            let week = (d - first).get_days() / 7;
            let t0 = at(d, Time::constant(18, rng.next_bits(4) as i8, 0, 0), tz);
            let s = a.start_workout(key, t0).map_err(|e| e.to_string())?;
            let mut t = t0 + 6 * 60_000;
            for slot in &day.slots {
                let Some(def) = library::by_id(&slot.exercise_id) else {
                    continue;
                };
                if let Some((lift, n)) = &mut skip
                    && *lift == slot.exercise_id
                    && *n > 0
                {
                    *n -= 1;
                    a.skip_exercise(s, &slot.exercise_id, Some(&slot.slot_key), true, t)
                        .map_err(|e| e.to_string())?;
                    continue;
                }
                if coach == Some(1) && def.unit == ExerciseUnit::Dumbbell {
                    // Past 20 reps at 10 lb with two in the tank: outgrown between sizes.
                    for _ in 0..slot.sets {
                        t += 2 * 60_000 + rng.next_bits(5) as i64 * 1000;
                        a.log_set(&LogSet {
                            session: s,
                            exercise_id: slot.exercise_id.clone(),
                            slot_key: Some(slot.slot_key.clone()),
                            uid: None,
                            load: Load::Lb(10.0),
                            reps: 28,
                            rpe: Some(8.0),
                            to_failure: false,
                            duration_seconds: None,
                            assisted: false,
                            warmup: false,
                            completed_at: t,
                        })
                        .map_err(|e| format!("{}: {e}", slot.exercise_id))?;
                    }
                    continue;
                }
                let low: i32 = slot
                    .reps
                    .chars()
                    .take_while(char::is_ascii_digit)
                    .collect::<String>()
                    .parse()
                    .unwrap_or(10);
                if let Some((_, load, reps)) = OWNER.iter().find(|o| o.0 == slot.exercise_id) {
                    for r in reps.iter().take(slot.sets as usize) {
                        t += 2 * 60_000 + rng.next_bits(5) as i64 * 1000;
                        a.log_set(&LogSet {
                            session: s,
                            exercise_id: slot.exercise_id.clone(),
                            slot_key: Some(slot.slot_key.clone()),
                            uid: None,
                            load: *load,
                            reps: *r,
                            rpe: effort(&mut feel),
                            to_failure: false,
                            duration_seconds: None,
                            assisted: false,
                            warmup: false,
                            completed_at: t,
                        })
                        .map_err(|e| format!("{}: {e}", slot.exercise_id))?;
                    }
                    continue;
                }
                let load = match def.unit {
                    ExerciseUnit::Dumbbell => {
                        Load::Lb(if def.tags.contains(&ExerciseTag::Compound) {
                            20.0
                        } else {
                            10.0
                        })
                    }
                    ExerciseUnit::Plates => {
                        Load::Plates((4 + week + rng.next_bits(1)).min(16) as f64)
                    }
                    ExerciseUnit::Weight => Load::Lb(45.0 + 5.0 * week as f64),
                    ExerciseUnit::Bodyweight => Load::Bodyweight,
                };
                for _ in 0..slot.sets {
                    t += 2 * 60_000 + rng.next_bits(5) as i64 * 1000;
                    a.log_set(&LogSet {
                        session: s,
                        exercise_id: slot.exercise_id.clone(),
                        slot_key: Some(slot.slot_key.clone()),
                        uid: None,
                        load,
                        reps: low + rng.next_bits(2),
                        rpe: effort(&mut feel),
                        to_failure: false,
                        duration_seconds: None,
                        assisted: false,
                        warmup: false,
                        completed_at: t,
                    })
                    .map_err(|e| format!("{}: {e}", slot.exercise_id))?;
                }
            }
            a.finish_workout(s, t + 60_000).map_err(|e| e.to_string())?;
            // About one workout in three has a note.
            let k = feel.next_bits(3) as usize;
            if k < NOTES.len() {
                a.save_note(&NoteTarget::Session(s), NOTES[k], t + 120_000)
                    .map_err(|e| e.to_string())?;
            }
        }
        // Stage 5: the coach's demo does cardio too (variant 4 is the zero: none at all).
        if coach.is_some_and(|v| v != 4) {
            cardio_day(a, d, today, first, tz)?;
        }
        d = days(d, 1);
    }
    Ok(())
}

/// A day's cardio in the coach's demo: a treadmill finisher after Monday's workout, a treadmill
/// half hour on Wednesday that gets a little faster each week, a ride every other Saturday and a
/// Sunday walk. A session this week on a day the coach planned cardio is logged against the plan.
fn cardio_day(a: &mut Avex, d: Date, today: Date, first: Date, tz: &TimeZone) -> Result<(), String> {
    use relay_gym::avex::CardioInput;
    use relay_gym::cardio::mi_to_km;
    let wd = crate::today::weekday(d);
    let week = (d - first).get_days() as i64 / 7;
    let input = |kind: &str, time: Time, min: i32, mi: f64, effort: &str| CardioInput {
        date: at(d, time, tz), kind: kind.into(), duration_min: min, distance_km: Some(mi_to_km(mi)), effort: Some(effort.into()), ..Default::default()
    };
    let mut c = match wd {
        0 => CardioInput { incline_pct: Some(2.0), ..input("treadmill", Time::constant(19, 40, 0, 0), 15, 15.0 * 60.0 / (643.0 - 5.0 * week as f64), "easy") },
        2 => CardioInput { incline_pct: Some(1.0), ..input("treadmill", Time::constant(12, 30, 0, 0), 30, 30.0 * 60.0 / (640.0 - 5.0 * week as f64), "easy") },
        5 if week % 2 == 1 => CardioInput { elevation_m: Some(120.0), ..input("cycle", Time::constant(10, 0, 0, 0), 45, 11.5 + 0.2 * week as f64, "moderate") },
        6 => CardioInput {
            note: (week % 3 == 0).then(|| "Park loop with the hill twice.".into()),
            conditions: (week % 4 == 1).then(|| "cold,wind".into()),
            ..input("walk", Time::constant(11, 0, 0, 0), 40, 2.1, "easy")
        },
        _ => return Ok(()),
    };
    let monday = days(today, -(crate::today::weekday(today) as i64));
    if d >= monday {
        let w = a.conditioning_week(c.date, tz).map_err(|e| e.to_string())?;
        if w.days.get(wd).is_some_and(|p| p.cardio_minutes > 0) {
            c.planned_uid = Some(relay_gym::avex::planned_uid(&w.week_id, wd));
        }
    }
    a.log_cardio(&c, c.date).map_err(|e| format!("cardio on {d}: {e}"))?;
    Ok(())
}

/// The demo's session notes.
const NOTES: [&str; 3] = [
    "Pulldown moved well. Keep the elbows down on the last set.",
    "Short on sleep; kept the loads and left a rep in the tank.",
    "Shoulder felt fine on the presses today.",
];

/// An RPE for about seven sets in eight: 7 to 9 in halves, mostly 8.
fn effort(r: &mut KotlinRandom) -> Option<f64> {
    const RPE: [f64; 8] = [7.0, 7.5, 8.0, 8.0, 8.0, 8.5, 8.5, 9.0];
    let pick = r.next_bits(3) as usize;
    (r.next_bits(3) != 0).then_some(RPE[pick])
}

/// The owner's Upper A (the references in `docs/rs-workout-ref`), with the load and reps of each
/// set he logs there: every demo workout of the day logs these, so "last time" reads as his.
pub const OWNER: [(&str, Load, &[i32]); 6] = [
    ("mwm-seated-bench-press", Load::Plates(4.0), &[8, 8, 8]),
    (
        "mwm-wide-lat-pulldown",
        Load::Plates(5.0),
        &[10, 10, 10, 10],
    ),
    ("db-bench-press", Load::Lb(20.0), &[13, 13, 13]),
    ("db-row", Load::Lb(20.0), &[13, 13, 13]),
    ("db-lateral-raise", Load::Lb(10.0), &[16, 16]),
    ("mwm-tricep-pushdown", Load::Plates(3.0), &[13, 13]),
];

/// Put the owner's lifts on the program's first upper day, slot by slot, where a slot's muscle
/// allows the swap (the store swaps only within a muscle). The day keeps the generator's sets and
/// reps: the store has no write for those.
fn owners_lifts(a: &mut Avex, now: i64) -> Result<(), String> {
    let p = a
        .program()
        .map_err(|e| e.to_string())?
        .ok_or("no program")?;
    let Some(day) = p
        .days
        .iter()
        .find(|d| d.name.starts_with("Upper"))
        .or(p.days.first())
    else {
        return Ok(());
    };
    let mut taken: Vec<usize> = Vec::new();
    for (id, _, _) in OWNER {
        let Some(m) = library::by_id(id).map(|d| d.muscle) else {
            continue;
        };
        let at = day.slots.iter().enumerate().position(|(k, sl)| {
            !taken.contains(&k) && library::by_id(&sl.exercise_id).is_some_and(|d| d.muscle == m)
        });
        let Some(k) = at else { continue };
        taken.push(k);
        let sl = &day.slots[k];
        if sl.exercise_id != id {
            // Not every lift is a swap for every slot of its muscle; one refused stays as made.
            let _ = a.swap(None, &sl.slot_key, id, SwapScope::EveryWeek, now);
        }
    }
    Ok(())
}

// ── Parity with the Kotlin coach's slow loops ────────────────────────────────
//
// 2026-12-01: `week/parity_harness.kt` (its header lists every Kotlin file, compiled unchanged with
// kotlin-compiler-embeddable 2.4.21, and the four stubs) draws 600 generated histories from the LCG
// below, draw for draw as `lines()` does here: one to three program days of two to five slots over 16
// pool lifts (dumbbell, stack, bodyweight; every unit's grid, so loads move freely: 2.5 lb, one
// 15 lb plate), 8 to 17 weeks of sessions with progressing, flat, declining and ragged lifts, a
// two- or three-week break in a quarter of them, skipped bouts, swapped-in lifts, warm-up and
// to-failure sets, RPE, ratings, deload/test/technique/first-back sessions, cardio and rest days
// flagged sick or sore, check-ins, weigh-ins cutting, holding or gaining, moods, Health Connect
// series in a third, an injury, a deload marker, three time zones. Each history is read on four
// Mondays-or-not (any day, any hour, up to a week past its last session), and each reading prints:
//   F/C  `DeloadAdvisor.fatigue` (score, drivers) and `checks` (every reading, points, fired, gated)
//   P    `AutoCoachPlanner.evaluate` with drawn inputs (experience, session target, locked slots,
//        volume locks and drift, a put-back, a declined swap, every block phase)
//   V    `WeeklyReview.assemble` (every figure, the focus line)
//   B    `BlockPlanner.advance` from a drawn block (phase, week, length, last week, ended) to this
//        week, with the trained weeks, and `entersDeload`, `weeksToDeload`, `describe`
//   W    `OutcomeWatcher.evaluate` over up to three drawn applied changes, and `revertProposals`
//   L    `LifeEvents.assess`, `explain`, `WeightPhase.of`
//   Y    `ReadinessAdvisor.assess`
//   D    `TodayDirective.compute`
// The Rust lines were identical: 21,600 lines; see the counts in the test. The output is held by its
// FNV-1a hash and a few lines.

use super::block::{self, Block};
use super::directive::{self, DirectiveInputs, Kind};
use super::life::{self, WeightPhase};
use super::planner::{self, Decision, PassInputs, PassStatus};
use super::readiness::{self, ReadinessInputs};
use super::*;
use crate::library::ExerciseUnit as U;
use crate::progression::{AdaptThresholds, BlockPhase, EffortRating, ProgSet};
use crate::week::watch::{self, Change};

struct R(i64);
impl R {
    fn n(&mut self, k: usize) -> usize {
        self.0 = self.0.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
        ((self.0 as u64 >> 33) % k as u64) as usize
    }
}

const HOUR: i64 = HOUR_MS;
const DAY: i64 = DAY_MS;
const BASE: i64 = 1_767_571_200_000;

const LIFTS: [(&str, &str, MuscleGroup, U); 16] = [
    ("db-bench-press", "DB Bench Press", MuscleGroup::Chest, U::Dumbbell),
    ("mwm-seated-bench-press", "Seated Bench Press", MuscleGroup::Chest, U::Plates),
    ("db-fly", "DB Fly", MuscleGroup::Chest, U::Dumbbell),
    ("mwm-wide-lat-pulldown", "Wide Lat Pulldown", MuscleGroup::Back, U::Plates),
    ("db-row", "DB Row (1-arm)", MuscleGroup::Back, U::Dumbbell),
    ("db-lateral-raise", "DB Lateral Raise", MuscleGroup::Shoulders, U::Dumbbell),
    ("db-overhead-press", "DB Overhead Press", MuscleGroup::Shoulders, U::Dumbbell),
    ("db-curl", "DB Curl", MuscleGroup::Biceps, U::Dumbbell),
    ("mwm-tricep-pushdown", "Tricep Pushdown", MuscleGroup::Triceps, U::Plates),
    ("goblet-squat", "Goblet Squat", MuscleGroup::Quads, U::Dumbbell),
    ("leg-extension", "Leg Extension", MuscleGroup::Quads, U::Plates),
    ("db-romanian-deadlift", "DB Romanian Deadlift", MuscleGroup::Hamstrings, U::Dumbbell),
    ("leg-curl", "Leg Curl", MuscleGroup::Hamstrings, U::Plates),
    ("push-up", "Push-Up", MuscleGroup::Chest, U::Bodyweight),
    ("db-rear-delt-fly", "Rear Delt DB Fly", MuscleGroup::RearDelts, U::Dumbbell),
    ("standing-calf-raise", "Standing Calf Raise", MuscleGroup::Calves, U::Dumbbell),
];
const REPS: [&str; 6] = ["8-12", "6-10", "12-15", "10/leg", "8-10", "AMRAP"];
const TYPES: [&str; 12] = ["normal", "normal", "normal", "normal", "normal", "normal", "normal", "normal", "deload", "test", "technique", "first_back"];
const EFFORTS: [Option<EffortRating>; 5] = [None, Some(EffortRating::Easy), Some(EffortRating::JustRight), Some(EffortRating::Hard), Some(EffortRating::Brutal)];
const RPES: [Option<f64>; 9] = [None, None, None, Some(7.0), Some(8.0), Some(8.5), Some(9.0), Some(9.5), Some(10.0)];
const MOODS: [&str; 5] = ["drained", "off", "fine", "good", "strong"];
const PHASES: [Option<BlockPhase>; 6] = [None, None, Some(BlockPhase::Accumulate), Some(BlockPhase::Intensify), Some(BlockPhase::Peak), Some(BlockPhase::Deload)];
const ALL_PHASES: [BlockPhase; 4] = [BlockPhase::Accumulate, BlockPhase::Intensify, BlockPhase::Peak, BlockPhase::Deload];
const KINDS: [&str; 5] = ["swap", "rep_shift", "volume_up", "volume_down", "deload"];

fn hx(d: f64) -> String { format!("{:x}", d.to_bits()) }
fn step(u: U) -> f64 { if u == U::Plates { 15.0 } else { 2.5 } }
fn o<T: std::fmt::Display>(x: Option<T>) -> String { x.map_or("null".into(), |v| v.to_string()) }

struct World {
    tz: TimeZone,
    program: Vec<DaySnap>,
    sessions: Vec<SessionSnap>,
    bouts: Vec<(String, Bout)>,
    cardio: Vec<CardioSnap>,
    checkins: Vec<CheckinSnap>,
    weigh_ins: Vec<WeighIn>,
    moods: Vec<MoodSnap>,
    health: HealthSnap,
    injuries: Vec<InjurySnap>,
    last_deload: Option<i64>,
    max_db: Option<f64>,
    held: BTreeSet<MuscleGroup>,
    weeks: i64,
}

fn gen(i: i64) -> World {
    let mut r = R(3_000_000 + i);
    let hours = [0i8, -5, 9][r.n(3)];
    let tz = TimeZone::fixed(jiff::tz::Offset::constant(hours));
    let ndays = 1 + r.n(3);
    let program: Vec<DaySnap> = (0..ndays).map(|d| {
        let nslots = 2 + r.n(4);
        DaySnap { day_key: format!("d{d}"), name: format!("Day {d}"), slots: (0..nslots).map(|_| {
            let li = r.n(LIFTS.len());
            let l = LIFTS[li];
            let sets = 2 + r.n(4) as i32;
            let reps = REPS[r.n(REPS.len())];
            let ncand = r.n(3);
            let cands = [(li + 1) % 16, (li + 5) % 16, (li + 9) % 16].iter().take(ncand).map(|c| LIFTS[*c].0.to_string()).collect();
            SlotSnap { exercise_id: l.0.into(), name: l.1.into(), muscle: l.2, unit: l.3, target_sets: sets, reps_text: reps.into(), swap_candidate_ids: cands }
        }).collect() }
    }).collect();
    let weeks = 8 + r.n(10) as i64;
    let mut weight: Vec<f64> = LIFTS.iter().map(|l| if l.3 == U::Plates { 15.0 * (1 + r.n(6)) as f64 } else { 10.0 + 2.5 * r.n(12) as f64 }).collect();
    let trend: Vec<usize> = LIFTS.iter().map(|_| r.n(4)).collect();
    let gap_at = if r.n(4) == 0 { 2 + r.n(weeks as usize - 2) as i64 } else { -1 };
    let gap_len = 2 + r.n(2) as i64;
    let (mut sessions, mut bouts, mut moods) = (Vec::new(), Vec::new(), Vec::new());
    for w in 0..weeks {
        if gap_at >= 0 && w >= gap_at && w < gap_at + gap_len { continue; }
        let ns = r.n(ndays + 2);
        for j in 0..ns {
            let day = &program[j % ndays];
            let at = BASE + w * 7 * DAY + (j as i64 * 2 + r.n(2) as i64) * DAY + (6 + r.n(14) as i64) * HOUR;
            let ty = TYPES[r.n(TYPES.len())];
            let marked = r.n(30) == 0;
            let mut volume = 0.0;
            for slot in &day.slots {
                let li = LIFTS.iter().position(|l| l.0 == slot.exercise_id).unwrap();
                let skipped = r.n(12) == 0;
                let effort = EFFORTS[r.n(5)];
                let perf = match r.n(15) { 0 => Some(LIFTS[(li + 3) % 16].0.to_string()), 1 => Some(slot.exercise_id.clone()), _ => None };
                let nset = 1 + r.n(4);
                let sets: Vec<ProgSet> = (0..nset).map(|_| {
                    let wt = if slot.unit == U::Bodyweight { None } else { Some(weight[li]) };
                    let reps = 5 + r.n(10) as i32;
                    let rpe = RPES[r.n(RPES.len())];
                    let fail = r.n(15) == 0;
                    let warm = r.n(20) == 0;
                    ProgSet { rpe, to_failure: fail, set_type: warm.then(|| "warmup".into()), ..ProgSet::new(wt, reps) }
                }).collect();
                if !skipped { volume += sets.iter().map(|s| s.weight_lb.unwrap_or(0.0) * s.reps as f64).fold(0.0, |a, b| a + b); }
                bouts.push((slot.exercise_id.clone(), Bout {
                    session_started_at: at, effort, skipped, swapped_name: None, sets: if skipped { Vec::new() } else { sets },
                    session_type: ty.into(), performed_exercise_id: perf,
                }));
                let st = step(slot.unit);
                match trend[li] {
                    0 => if r.n(2) == 0 { weight[li] += st },
                    2 => if r.n(3) == 0 { weight[li] = st.max(weight[li] - st) },
                    3 => weight[li] = st.max(weight[li] + st * (r.n(3) as f64 - 1.0)),
                    _ => {}
                }
            }
            sessions.push(SessionSnap { started_at: at, finished_at: Some(at + HOUR), total_volume_lb: Some(volume), session_type: ty.into(),
                deload_marked_here: marked, is_untracked: false, day_key: String::new() });
            if r.n(3) == 0 { moods.push(MoodSnap { recorded_at: at + HOUR, mood: MOODS[r.n(5)].into() }); }
        }
    }
    let (mut cardio, mut checkins) = (Vec::new(), Vec::new());
    for w in 0..weeks + 4 {
        for _ in 0..r.n(3) {
            let date = BASE + w * 7 * DAY + r.n(7) as i64 * DAY + 18 * HOUR;
            let kind = ["run", "walk", "rest"][r.n(3)];
            let reason = if kind == "rest" { [None, Some("sick"), Some("sore")][r.n(3)] } else { None };
            let dur = if kind == "rest" { 0 } else { 10 + r.n(60) as i32 };
            let effort = [Some("easy"), Some("moderate"), Some("hard"), None][r.n(4)];
            let zone = [None, None, Some("2"), Some("4")][r.n(4)];
            cardio.push(CardioSnap { date, kind: kind.into(), duration_min: dur, effort: effort.map(Into::into), rest_reason: reason.map(Into::into), hr_zone: zone.map(Into::into) });
        }
        for _ in 0..r.n(3) {
            let at = BASE + w * 7 * DAY + r.n(7) as i64 * DAY + 7 * HOUR;
            let mut opt = || { let v = r.n(6) as i32; (v != 0).then_some(v) };
            let (sleep, sore, stress, mot) = (opt(), opt(), opt(), opt());
            let sick = r.n(10) == 0;
            let muscles = if r.n(4) == 0 { "chest,quads" } else { "" };
            let skipped = r.n(15) == 0;
            checkins.push(CheckinSnap { sleep_quality: sleep, soreness: sore, stress, motivation: mot, sick, sore_muscles: muscles.into(), skipped, recorded_at: at });
        }
    }
    let mut weigh_ins = Vec::new();
    if r.n(2) == 0 {
        let slope = [-1.0, 0.0, 0.8][r.n(3)];
        for w in 0..weeks {
            for k in 0..2 {
                let at = BASE + w * 7 * DAY + k * 3 * DAY + 7 * HOUR;
                weigh_ins.push(WeighIn { recorded_at: at, weight_lb: 180.0 + slope * w as f64 + r.n(3) as f64 * 0.2 });
            }
        }
    }
    let mut health = HealthSnap::default();
    if r.n(3) == 0 {
        for d in 0..(weeks + 4) * 7 {
            let day = BASE + d * DAY;
            health.sleep_nights.push((day + 7 * HOUR, 300 + r.n(240) as i32));
            health.resting_hr.push((day + 8 * HOUR, 50 + r.n(15) as i32));
            health.hrv.push((day + 8 * HOUR, 40.0 + r.n(40) as f64));
            health.daily_steps.push((day - hours as i64 * 3600 * 1000, 4000 + r.n(16000) as i32));
        }
    }
    let injuries = if r.n(5) == 0 { vec![InjurySnap { scope: "muscle".into(), target_key: "chest".into(), cleared_at: None }] } else { Vec::new() };
    let last_deload = if r.n(4) == 0 { Some(BASE + r.n(weeks as usize) as i64 * 7 * DAY + 2 * DAY) } else { None };
    let max_db = [None, Some(25.0), Some(50.0)][r.n(3)];
    let held = if r.n(6) == 0 { BTreeSet::from([MuscleGroup::Back]) } else { BTreeSet::new() };
    World { tz, program, sessions, bouts, cardio, checkins, weigh_ins, moods, health, injuries, last_deload, max_db, held, weeks }
}

fn snapshot(w: &World, now: i64) -> Snapshot {
    let sessions: Vec<SessionSnap> = w.sessions.iter().filter(|s| s.finished_at.unwrap_or(i64::MAX) <= now).cloned().collect();
    let starts: BTreeSet<i64> = sessions.iter().map(|s| s.started_at).collect();
    let mut history: BTreeMap<String, Vec<Bout>> = BTreeMap::new();
    for (k, b) in &w.bouts {
        if starts.contains(&b.session_started_at) { history.entry(k.clone()).or_default().push(b.clone()); }
    }
    let mut moods: Vec<MoodSnap> = w.moods.iter().filter(|m| m.recorded_at <= now).cloned().collect();
    moods.sort_by_key(|m| std::cmp::Reverse(m.recorded_at));
    let mut cardio: Vec<CardioSnap> = w.cardio.iter().filter(|c| c.date <= now).cloned().collect();
    cardio.sort_by_key(|c| std::cmp::Reverse(c.date));
    let mut bodyweight: Vec<WeighIn> = w.weigh_ins.iter().filter(|e| e.recorded_at <= now).copied().collect();
    bodyweight.sort_by_key(|e| std::cmp::Reverse(e.recorded_at));
    Snapshot {
        program: w.program.clone(), sessions, history, moods, cardio, bodyweight,
        health: HealthSnap {
            sleep_nights: w.health.sleep_nights.iter().filter(|x| x.0 <= now).copied().collect(),
            resting_hr: w.health.resting_hr.iter().filter(|x| x.0 <= now).copied().collect(),
            hrv: w.health.hrv.iter().filter(|x| x.0 <= now).copied().collect(),
            daily_steps: w.health.daily_steps.iter().filter(|x| x.0 <= now).copied().collect(),
        },
        max_db_lb: w.max_db, last_deload_applied_ms: w.last_deload.filter(|d| *d <= now), held_muscles: w.held.clone(),
        ..Snapshot::new(now, w.tz.clone())
    }
}

fn dec(d: &Decision) -> String {
    format!("{}^{}^{}^{}^{}^{}^{}", d.kind, d.target_key, d.target_name, d.summary, d.reason, d.day_key, o(d.payload.as_deref()))
}
fn sorted(ms: &BTreeSet<MuscleGroup>) -> String { ms.iter().map(|m| m.code()).collect::<Vec<_>>().join(",") }
fn kind_name(k: Kind) -> &'static str { match k { Kind::Train => "TRAIN", Kind::Rest => "REST", Kind::Cardio => "CARDIO", Kind::Learn => "LEARN" } }
fn phase_name(p: WeightPhase) -> &'static str {
    match p { WeightPhase::Cut => "CUT", WeightPhase::Maintain => "MAINTAIN", WeightPhase::Bulk => "BULK", WeightPhase::Unknown => "UNKNOWN" }
}

pub(super) fn lines() -> Vec<String> {
    let t = AdaptThresholds::default();
    let mut out = Vec::new();
    for i in 0..600i64 {
        let w = gen(i);
        let mut r = R(9_000_000 + i);
        for e in 0..4 {
            let eval_week = 3 + r.n(w.weeks as usize + 1) as i64;
            let now = BASE + eval_week * 7 * DAY + r.n(7) as i64 * DAY + r.n(24) as i64 * HOUR;
            let s = snapshot(&w, now);
            let tag = format!("{i}.{e}");
            let f = fatigue::fatigue(&s, &t);
            out.push(format!("F{tag} {}", f.as_ref().map_or("null".into(), |a| format!("{}|{}", a.score, a.drivers.join(";")))));
            out.push(format!("C{tag} {}", fatigue::checks(&s, &t).iter()
                .map(|c| format!("{}={}/{}/{}/{}/{}", c.name, c.reading, c.points, c.fired, c.gated, o(c.driver.as_deref()))).collect::<Vec<_>>().join(";")));

            let slots: Vec<&SlotSnap> = s.program.iter().flat_map(|d| &d.slots).collect();
            let locked: BTreeSet<String> = slots.iter().filter(|_| r.n(6) == 0).map(|x| x.exercise_id.clone()).collect();
            let vlocked: BTreeSet<MuscleGroup> = MuscleGroup::ALL.into_iter().filter(|_| r.n(10) == 0).collect();
            let mut vnet = BTreeMap::new();
            for m in MuscleGroup::ALL { if r.n(8) == 0 { vnet.insert(m, r.n(5) as i32 - 2); } }
            let reverts = if r.n(4) == 0 { vec![Decision { kind: "revert".into(), target_key: slots[0].exercise_id.clone(), target_name: slots[0].name.clone(),
                summary: "Revert: x".into(), reason: "it didn't land".into(), day_key: "d0".into(), payload: Some("7".into()) }] } else { Vec::new() };
            let declined = if r.n(3) == 0 && !slots[0].swap_candidate_ids.is_empty() {
                BTreeSet::from([format!("swap:{}:{}", slots[0].exercise_id, slots[0].swap_candidate_ids[0])]) } else { BTreeSet::new() };
            let phase = PHASES[r.n(PHASES.len())];
            let inputs = PassInputs { experience: ["beginner", "intermediate"][r.n(2)].into(), sessions_target: r.n(5), locked_exercise_ids: locked,
                volume_locked_muscles: vlocked, volume_net_by_muscle: vnet, revert_proposals: reverts, declined_structural: declined, block_phase: phase, peak_keeps_sets: false };
            let p = planner::evaluate(&s, &inputs, &t);
            out.push(format!("P{tag} {}|{}|{}", if p.status == PassStatus::Shadow { "SHADOW" } else { "HOLD" }, o(p.hold_reason.as_deref()),
                p.decisions.iter().map(dec).collect::<Vec<_>>().join(" ; ")));

            let blk = if r.n(3) == 0 { None } else {
                let ph = ALL_PHASES[r.n(4)];
                let wi = 1 + r.n(5) as i32;
                let ended = if r.n(6) == 0 { Some(BASE) } else { None };
                Some(Block { id: 0, phase: ph, week_index: wi, planned_weeks: 5, intent: String::new(), started_at: BASE, last_advanced_week: String::new(), ended_at: ended })
            };
            let shadow = r.n(5) == 0;
            let rv = review::assemble(&s, monday_start_ms(now, &w.tz), inputs.sessions_target, shadow, blk.as_ref(), &t);
            out.push(format!("V{tag} {} {} {} {} {} {} {} {} {}|{}|{} {} {} {}", rv.sessions_last_week, rv.sessions_target, hx(rv.volume_last_week_lb),
                hx(rv.volume_prior_week_lb), rv.prs_last_week, rv.tracked_lifts, rv.stalled_lifts, o(rv.fatigue_score), rv.fatigue_band, rv.focus_line,
                o(rv.resting_hr_bpm), rv.used_health_signals, rv.cardio_minutes_last_week, o(rv.volume_delta_pct())));

            let b0 = {
                let ph = ALL_PHASES[r.n(4)];
                let wi = 1 + r.n(5) as i32;
                let planned = 3 + r.n(4) as i32;
                let last = week_id_at(BASE + r.n(w.weeks as usize + 2) as i64 * 7 * DAY, &w.tz);
                let ended = if r.n(8) == 0 { Some(BASE) } else { None };
                Block { id: 0, phase: ph, week_index: wi, planned_weeks: planned, intent: String::new(), started_at: BASE, last_advanced_week: last, ended_at: ended }
            };
            let week_id = week_id_at(now, &w.tz);
            let trained: BTreeSet<jiff::civil::Date> = s.sessions.iter().map(|x| monday_of(date_of(x.started_at, &w.tz))).collect();
            let b1 = block::advance(&b0, &week_id, now, r.n(8) as i32, &t, &|d| trained.contains(&d));
            out.push(format!("B{tag} {week_id} {} {} {} {} {} {} {}|{}", block::phase_code(b1.phase), b1.week_index, b1.planned_weeks, b1.last_advanced_week,
                o(b1.ended_at), block::enters_deload(&b0, &b1), block::weeks_to_deload(&b1), block::describe(&b1)));

            let checkins: Vec<CheckinSnap> = w.checkins.iter().filter(|c| c.recorded_at <= now).cloned().collect();
            let lf = life::assess(&s.sessions, &checkins, &s.cardio, &w.injuries, now, &w.tz);
            let nd = r.n(4);
            let ds: Vec<Change> = (0..nd).map(|k| {
                let kind = KINDS[r.n(KINDS.len())];
                let sl = slots[r.n(slots.len())];
                let payload = match kind {
                    "swap" => Some(if r.n(2) == 0 { LIFTS[(LIFTS.iter().position(|l| l.0 == sl.exercise_id).unwrap() + 3) % 16].0.to_string() } else { sl.exercise_id.clone() }),
                    "rep_shift" => Some("12-15".into()),
                    "deload" => None,
                    _ => Some("4".into()),
                };
                let applied = now - r.n(30) as i64 * DAY;
                let undo = if r.n(3) == 0 { None } else { Some("x".into()) };
                Change { id: k as i64 + 1, kind: kind.into(), target_key: sl.exercise_id.clone(), target_name: sl.name.clone(), summary: format!("s{k}"),
                    day_key: "d0".into(), payload, status: "applied".into(), applied_at: Some(applied), outcome: "pending".into(), undo_data: undo }
            }).collect();
            let vs = watch::evaluate(&ds, &s, &t, &lf);
            let failed: Vec<Change> = ds.iter().filter(|d| vs.iter().any(|v| v.change_id == d.id && v.outcome == watch::FAILED)).cloned().collect();
            let reason = |d: &Change| vs.iter().find(|v| v.change_id == d.id).and_then(|v| v.reason.clone()).unwrap_or_else(|| "the change didn't land".into());
            out.push(format!("W{tag} {}|{}", vs.iter().map(|v| format!("{}={}/{}", v.change_id, v.outcome, o(v.reason.as_deref()))).collect::<Vec<_>>().join(";"),
                watch::revert_proposals(&failed, &reason).iter().map(dec).collect::<Vec<_>>().join(";")));

            let l = lf.layoff.as_ref();
            out.push(format!("L{tag} {} {} {} {} {} {} {} {} {} {}|{}", lf.sick, o(l.map(|l| l.days)), o(l.map(|l| l.away)), o(l.map(|l| l.returning)),
                o(l.and_then(|l| l.returned_at_ms)), o(l.map(|l| l.gap_start_ms)), sorted(&lf.sore_muscles), sorted(&lf.restricted_muscles),
                lf.sick_at_ms.len(), phase_name(WeightPhase::of(&s.bodyweight)), o(life::explain(&lf))));

            let rd = readiness::assess(&ReadinessInputs { sessions: &s.sessions, cardio: &s.cardio, moods: &s.moods, checkins: &checkins, health: Some(&s.health) },
                now, &w.tz, &|_| false, &lf, &t);
            out.push(format!("Y{tag} {}|{}|{}", o(rd.scale.as_ref().map(|x| x.percent)), o(rd.scale.as_ref().map(|x| x.reason.clone())), sorted(&rd.sore_muscles)));

            let next_up = if r.n(3) == 0 { None } else { Some(s.program[r.n(s.program.len())].day_key.clone()) };
            let weekday_mode = r.n(2) == 0;
            let target = if r.n(3) == 0 { None } else { Some(2 + r.n(3)) };
            let upcoming = if next_up.is_none() && r.n(2) == 0 { Some("d0") } else { None };
            let up_in = 1 + r.n(5) as i64;
            let name = |k: &str| format!("Day {k}");
            let dir = directive::compute(&s, &DirectiveInputs {
                readiness: rd.scale.as_ref(), life: &lf, next_up_day_key: next_up.as_deref(), day_name: &name, trained_today: directive::trained_today(&s),
                weekday_mode, sessions_this_week: directive::sessions_since(&s, monday_start_ms(now, &w.tz)), weekly_target: target,
                upcoming_day_key: upcoming, upcoming_in_days: up_in,
            }, &t);
            out.push(format!("D{tag} {}|{}|{}|{}|{}|{}|{}|{} {} {}", kind_name(dir.kind), dir.headline, dir.reason, o(dir.day_key.as_deref()),
                o(dir.secondary.as_deref()), sorted(&dir.sore_muscles), o(dir.lesson_id.as_deref()), dir.rest_from_lifting, dir.routine, dir.lifting_done));
        }
    }
    out
}

fn fnv1a(bytes: &[u8]) -> u64 { bytes.iter().fold(0xcbf2_9ce4_8422_2325, |h, b| (h ^ *b as u64).wrapping_mul(0x0100_0000_01b3)) }

#[test]
fn every_weekly_call_matches_the_kotlin_coach() {
    let lines = lines();
    if let Ok(path) = std::env::var("RELAY_GYM_WEEK_PARITY_OUT") {
        std::fs::write(path, lines.join("\n") + "\n").unwrap();
    }
    assert_eq!(lines.len(), 21_600);
    let kotlin = [
        "P10.0 SHADOW|null|revert^db-lateral-raise^DB Lateral Raise^Revert: x^it didn't land^d0^7 ; swap^db-lateral-raise^DB Lateral Raise^Rotate DB Lateral Raise → DB Overhead Press^No estimated-1RM gain on DB Lateral Raise in 8 sessions. A fresh variation can restart progress^d0^db-overhead-press",
        "P5.0 SHADOW|null|rep_shift^standing-calf-raise^Standing Calf Raise^Shift Standing Calf Raise from 8-12 to 8-10 reps^Standing Calf Raise has stalled for 6 sessions. Changing the rep range changes the stimulus^d0^8-10",
        "P17.0 SHADOW|null|volume_up^db-row^DB Row (1-arm)^Add a set to DB Row (1-arm) (3 → 4)^Back is responding but is your slowest-climbing muscle right now. An extra set puts the work on the lagging area while recovery is fresh and last week hit the target.^d0^4",
        "W10.3 1=ok/null;3=failed/Leg Curl's estimated 1RM slipped after the rep-range change, so it didn't restart progress|revert^leg-curl^Leg Curl^Revert: s2^Leg Curl's estimated 1RM slipped after the rep-range change, so it didn't restart progress^d0^3",
        "D3.3 CARDIO|Take it easy today|Readiness is low: heavy session yesterday · short night (5h) · last session felt strong.|null|A 20-minute walk would serve recovery better than a session.||coach.readiness_built_from|false false false",
        "P2.3 HOLD|Fatigue is at 4 of 5. Make this a consolidation week: hold your working weights, chase the top of each rep range, and bank some sleep. That usually heads off a forced deload (75% of recent sets rated hard/brutal at flat volume).|",
    ];
    for k in kotlin { assert!(lines.iter().any(|l| l == k), "no Rust line equals Kotlin's: {k}"); }
    // Of the 2,400 passes: 1,054 make calls (310 deloads, 329 put-backs, 73 swaps, 140 rep shifts,
    // 209 sets dropped, 97 added) and 1,346 hold; the watcher gives 438 ok, 61 failed, 1,448 not
    // followed; the directives are 1,574 train, 778 rest, 40 cardio, 8 learn.
    assert_eq!(fnv1a((lines.join("\n") + "\n").as_bytes()), 0x8862_e45b_9b03_9e72);
}

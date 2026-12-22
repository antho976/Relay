// ── Parity with the Kotlin coach ─────────────────────────────────────────────
//
// 2026-12-01: ProgressionAdvisor.kt, EffortModel.kt, E1rm.kt, AdaptThresholds.kt,
// Recommendation.kt, AdaptationSnapshot.kt, coach/BlockPlanner.kt, coach/LifeEvents.kt,
// coach/WeightPhase.kt and what they import (EffortRating, LoggedSet, Session and four more
// entities with Room's annotations stubbed, SessionType, program/Types.kt, BodyParts, the
// ExerciseTag enum of Program.kt, units/WeightFormatter + DecimalInput) were compiled unchanged
// with kotlin-compiler-embeddable 2.4.21 and run by a harness that draws its cases from the LCG
// below, case for case as `cases()` does here:
//   - 3,000 chip cases: one previous bout of 1 to 4 sets (weights on each unit's grid, a lighter
//     back-off set, bodyweight rows, RPE 6 to 10 or none, to-failure, warm-up/drop/paused types,
//     easy/hard tags, assisted rows, timed rows), every rating or none, ten rep texts, the four
//     units, lb/kg/st, intensity, readiness −5..+5 %, a dumbbell ceiling, fast step,
//     consolidate, every block phase, the 0.9 layoff ramp with and without its note. Each prints
//     `suggestNextLoad` (doubles as raw bits, the input text, the reason, the confidence),
//     `suggestNextReps` and `EffortModel.read`.
//   - 3,000 ladder cases: 5 to 16 bouts progressing, flat, regressing, ragged, with no effort
//     logged, or across a 10 to 49 day break; skipped bouts, deload/test/technique/first-back
//     sessions, a swap two bouts from the end; four units, lb/kg/st, ten rep texts, with and
//     without swap candidates, a dumbbell ceiling, a deload week. Each prints `evaluate`, and
//     `lastReturnFromLayoffMs` and `LifeEvents.layoff` over the same sessions.
//   - 17 rep texts through `RepRange.parse`.
// The Rust lines were identical (15,017 lines: 1,480 of the 3,000 chip cases name a load; 722 of the 3,000 ladder cases make a
// call, 330 weight changes, 305 rep-range shifts, 87 swaps).
// The output is held by its FNV-1a hash and a few lines.

use super::*;
use crate::library::ExerciseUnit as U;

struct R(i64);
impl R {
    fn n(&mut self, k: usize) -> usize {
        self.0 = self.0.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
        ((self.0 as u64 >> 33) % k as u64) as usize
    }
}

fn hx(d: f64) -> String { format!("{:x}", d.to_bits()) }
fn stored_kg(kg: f64) -> f64 { ((kg / 0.45359237 * 10.0) + 0.5).floor() / 10.0 }

const RPES: [Option<f64>; 11] = [None, None, None, Some(6.0), Some(7.0), Some(7.5), Some(8.0), Some(8.5), Some(9.0), Some(9.5), Some(10.0)];
const TYPES: [Option<&str>; 7] = [None, None, None, None, Some("warmup"), Some("drop"), Some("paused")];
const TAGS: [Option<&str>; 5] = [None, None, None, Some("easy"), Some("hard")];
const EFFORTS: [Option<EffortRating>; 5] = [None, Some(EffortRating::Easy), Some(EffortRating::JustRight), Some(EffortRating::Hard), Some(EffortRating::Brutal)];
const REPS: [&str; 10] = ["8-10", "8-12", "10-12", "12-15", "15", "10/leg", "AMRAP", "30-60s", "6-10", "8 - 12/arm"];
const UNITS: [U; 4] = [U::Dumbbell, U::Weight, U::Plates, U::Bodyweight];
const WUNITS: [WeightUnit; 3] = [WeightUnit::Lb, WeightUnit::Kg, WeightUnit::St];
const PHASES: [Option<BlockPhase>; 6] = [None, None, Some(BlockPhase::Accumulate), Some(BlockPhase::Intensify), Some(BlockPhase::Peak), Some(BlockPhase::Deload)];
const LB: [f64; 10] = [10.0, 20.0, 25.0, 45.0, 47.5, 100.0, 12.5, 50.0, 2.5, 5.0];
const KG: [f64; 5] = [20.0, 22.5, 21.0, 60.0, 5.0];
const ST: [f64; 3] = [10.0, 10.5, 7.0];
const PL: [f64; 6] = [15.0, 30.0, 45.0, 60.0, 50.0, 90.0];

fn conf(c: Confidence) -> &'static str { match c { Confidence::Low => "LOW", Confidence::Medium => "MEDIUM", Confidence::High => "HIGH" } }

fn wc(w: Option<&WeightChange>) -> String {
    match w {
        None => "null".into(),
        Some(w) => format!("{} {} {} {}|{}|{}", hx(w.previous_max_lb), hx(w.target_weight_lb), hx(w.delta_lb), w.input_text, w.reason, conf(w.confidence)),
    }
}

fn rec(x: &Recommendation) -> String {
    match x {
        Recommendation::WeightChange(w) => format!("W {}", wc(Some(w))),
        Recommendation::RepRangeShift(s) => format!("S {}>{}|{}|{}|{}", s.from_reps, s.to_reps, s.reason, conf(s.confidence), s.day_key),
        Recommendation::VariationSwap(v) => format!("V {}|{}|{}", v.candidate_ids.join(","), v.reason, conf(v.confidence)),
    }
}

fn opt_i(x: Option<i64>) -> String { x.map_or("null".into(), |v| v.to_string()) }

fn gen_set(r: &mut R, w: Option<f64>) -> ProgSet {
    let reps = 3 + r.n(14) as i32;
    let rpe = RPES[r.n(RPES.len())];
    let to_failure = r.n(12) == 0;
    let set_type = TYPES[r.n(TYPES.len())].map(Into::into);
    let difficulty_tag = TAGS[r.n(TAGS.len())].map(Into::into);
    let assisted = r.n(15) == 0;
    let duration_seconds = if r.n(20) == 0 { Some(30) } else { None };
    ProgSet { weight_lb: w, reps, rpe, assisted, duration_seconds, to_failure, set_type, difficulty_tag }
}

pub(super) fn lines() -> Vec<String> {
    let t = AdaptThresholds::default();
    let mut out = Vec::new();
    for i in 0..3000i64 {
        let mut r = R(i);
        let unit = UNITS[r.n(4)];
        let wu = WUNITS[r.n(3)];
        let base = match (unit, wu) {
            (U::Plates, _) => PL[r.n(PL.len())],
            (_, WeightUnit::Kg) => stored_kg(KG[r.n(KG.len())]),
            (_, WeightUnit::St) => ST[r.n(ST.len())] * 14.0,
            _ => LB[r.n(LB.len())],
        };
        let nsets = 1 + r.n(4);
        let sets: Vec<ProgSet> = (0..nsets).map(|_| {
            let w = if r.n(10) == 0 { None } else { Some(base - [0.0, 0.0, 0.0, if unit == U::Plates { 15.0 } else { 2.5 }][r.n(4)]) };
            gen_set(&mut r, w)
        }).collect();
        let effort = EFFORTS[r.n(EFFORTS.len())];
        let reps = REPS[r.n(REPS.len())];
        let mut a = SuggestArgs::new("x", "Lift", &sets, effort, reps, unit, 15.0);
        a.intensity = [IntensityIntent::Normal, IntensityIntent::Normal, IntensityIntent::Light, IntensityIntent::Hard][r.n(4)];
        a.readiness = if r.n(3) == 0 { Some(ReadinessScale { percent: r.n(11) as i32 - 5, reason: "x".into(), confidence: Confidence::Medium }) } else { None };
        a.db_max_lb = [None, None, Some(25.0), Some(50.0), Some(20.0)][r.n(5)];
        a.fast_step = r.n(4) == 0;
        a.consolidate = r.n(5) == 0;
        a.phase = PHASES[r.n(PHASES.len())];
        a.weight_unit = wu;
        a.life_scale = if r.n(4) == 0 { 0.9 } else { 1.0 };
        a.life_note = if a.life_scale < 1.0 && r.n(2) == 0 { Some("first session back after 3 weeks".into()) } else { None };
        out.push(format!("L{i} {}", wc(suggest_next_load(&a, &t).as_ref())));
        let rp = suggest_next_reps("x", "Lift", &sets, effort, reps, &t);
        out.push(format!("R{i} {}", rp.map_or("null".into(), |p| format!("{}|{}", p.target_reps, p.reason))));
        let e = read_effort(&sets, effort, &t);
        out.push(format!("E{i} {} {} {} {}", e.back_off, e.back_off_reason, e.room_to_progress, e.high_effort));
    }
    for i in 0..3000i64 {
        let mut r = R(1_000_000 + i);
        let unit = [U::Dumbbell, U::Dumbbell, U::Weight, U::Plates, U::Bodyweight][r.n(5)];
        let wu = WUNITS[r.n(3)];
        let pattern = r.n(6);
        let nb = 5 + r.n(12);
        let gap_at = if pattern == 5 || r.n(5) == 0 { (nb / 2) as i64 } else { -1 };
        let gap_days = 10 + r.n(40) as i64;
        let swap_at = if r.n(10) == 0 { nb as i64 - 2 } else { -1 };
        let base_idx = r.n(5);
        let mut at = 0i64;
        let bouts: Vec<Bout> = (0..nb).map(|b| {
            if b as i64 == gap_at { at += gap_days * DAY_MS; }
            at += (2 + r.n(3) as i64) * DAY_MS;
            let k: i64 = match pattern {
                0 => (b / 2) as i64,
                1 => 0,
                2 => -((b / 3) as i64),
                3 => r.n(3) as i64 - 1,
                4 => r.n(2) as i64,
                _ => if b < nb / 2 { (b / 2) as i64 } else { 0 },
            };
            let k = k as f64;
            let w = match (unit, wu) {
                (U::Plates, _) => (PL[base_idx] + 15.0 * k).max(15.0),
                (_, WeightUnit::Kg) => stored_kg((KG[base_idx] + 2.5 * k).max(2.5)),
                (_, WeightUnit::St) => ([10.0, 10.5, 7.0, 12.0, 9.0][base_idx] * 14.0 + 7.0 * k).max(7.0),
                _ => (LB[base_idx * 2] + 2.5 * k).max(2.5),
            };
            let nset = 1 + r.n(3);
            let sets = (0..nset).map(|_| {
                let reps = if pattern == 1 || pattern == 5 { 6 + r.n(2) } else { 6 + r.n(6) } as i32;
                let rpe = RPES[r.n(RPES.len())];
                let to_failure = r.n(15) == 0;
                ProgSet { rpe, to_failure, ..ProgSet::new(Some(w), reps) }
            }).collect();
            let effort = if pattern == 4 { None } else {
                [Some(EffortRating::Easy), Some(EffortRating::JustRight), Some(EffortRating::JustRight), Some(EffortRating::Hard), Some(EffortRating::Brutal)][r.n(5)]
            };
            let skipped = r.n(15) == 0;
            let ty = ["normal", "normal", "normal", "normal", "normal", "normal", "deload", "test", "technique", "first_back"][r.n(10)];
            Bout { session_started_at: at, effort, skipped, swapped_name: (swap_at >= 0 && b as i64 >= swap_at).then(|| "Alt".into()), sets, session_type: ty.into(), performed_exercise_id: None }
        }).collect();
        let reps = REPS[r.n(REPS.len())];
        let swaps: Vec<String> = if r.n(2) == 0 { vec![] } else { ["a", "b", "c", "d"].map(String::from).to_vec() };
        let max_db = [None, Some(25.0), Some(50.0)][r.n(3)];
        let phase = if r.n(8) == 0 { Some(BlockPhase::Deload) } else { None };
        let now = at + (1 + r.n(20) as i64) * DAY_MS;
        let starts: Vec<i64> = bouts.iter().map(|b| b.session_started_at).collect();
        let snap = Snapshot {
            program: vec![DaySnap { day_key: "d".into(), slots: vec![SlotSnap { exercise_id: "x".into(), name: "Lift".into(), unit, reps_text: reps.into(), swap_candidate_ids: swaps }] }],
            session_starts: starts.clone(), history: HashMap::from([("x".to_string(), bouts)]), plate_lb: 15.0, max_db_lb: max_db, weight_unit: wu,
            zone_offset_ms: 0, cutting: false,
        };
        out.push(format!("P{i} {}", evaluate(&snap, &t, phase).iter().map(rec).collect::<Vec<_>>().join(" ; ")));
        let l = layoff(&starts, now, 0);
        out.push(format!("Y{i} {} {}", opt_i(last_return_from_layoff_ms(&starts, 0)),
            l.map_or("null".into(), |l| format!("{} {} {} {} {}", l.days, l.away, l.returning, opt_i(l.returned_at_ms), l.gap_start_ms))));
    }
    for txt in ["15", "8-12", "10/leg", "12-15/LEG", "30-60s", "AMRAP", "", "3 x 10", "  8-12 ", "8 - 12", "1234", "8-1234", "12-8", "8-10 / arm", "8-10/", "8/ab9", "007"] {
        out.push(format!("Q[{txt}] {}", RepRange::parse(txt).map_or("null".into(), |r| format!("RepRange(min={}, max={})", r.min, r.max))));
    }
    out
}

fn fnv1a(bytes: &[u8]) -> u64 { bytes.iter().fold(0xcbf2_9ce4_8422_2325, |h, b| (h ^ *b as u64).wrapping_mul(0x0100_0000_01b3)) }

#[test]
fn every_call_matches_the_kotlin_coach() {
    let lines = lines();
    if let Ok(path) = std::env::var("RELAY_GYM_PARITY_OUT") {
        std::fs::write(path, lines.join("\n") + "\n").unwrap();
    }
    assert_eq!(lines.len(), 15_017);
    let kotlin = [
        "P2 W 4062600000000000 405f800000000000 c035000000000000 126|Lift stalled 4 sessions at high effort. Drop ~14% and build back up|MEDIUM",
        "P0 S 10/leg>12-15/leg|Lift has stalled for 9 sessions. Changing the rep range changes the stimulus|HIGH|d",
        "P69 V a,b,c|No estimated-1RM gain on Lift in 8 sessions. A fresh variation can restart progress|HIGH",
        "L16 4024000000000000 401e000000000000 c004000000000000 7.5|reach 15 reps on every set before adding load · eased 19% · peak phase|MEDIUM",
        "L20 4061800000000000 4061800000000000 0 140|no lower weight close enough, so keep the weight and ease the reps · eased 5% · peak phase|MEDIUM",
    ];
    for k in kotlin { assert!(lines.iter().any(|l| l == k), "no Rust line equals Kotlin's: {k}"); }
    assert_eq!(fnv1a((lines.join("\n") + "\n").as_bytes()), 0xddb0_96ed_cfe7_fa36);
}

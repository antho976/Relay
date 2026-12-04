// The gear rules (new, RS_SPEC 1.2, 1.3, 2): worked examples, one test per rule, and property tests
// over thousands of generated histories.

use super::*;
use crate::library::ExerciseUnit::{Bodyweight, Dumbbell, Plates};
use crate::progression::{EffortRating, DAY_MS};

fn t() -> AdaptThresholds { AdaptThresholds::default() }
fn gt() -> GearThresholds { GearThresholds::default() }
fn stack(n: u32) -> Gear { Gear { stack_plates: Some(n), ..Gear::default() } }

fn s(w: f64, reps: i32) -> ProgSet { ProgSet::new(Some(w), reps) }
fn sr(w: f64, reps: i32, rpe: f64) -> ProgSet { ProgSet { rpe: Some(rpe), ..s(w, reps) } }
fn bout(at: i64, effort: Option<EffortRating>, sets: Vec<ProgSet>) -> Bout { Bout::new(at, effort, sets) }

fn plan(unit: ExerciseUnit, reps: &str, last: Option<&Bout>, day: &Day, gear: &Gear) -> LiftPlan {
    plan_lift(&LiftInput { unit, reps_text: reps, last, sets: 3 }, day, gear, &t(), &gt())
}
fn loads(p: &LiftPlan) -> Vec<Option<TargetLoad>> { p.sets.iter().map(|x| x.load).collect() }
fn reps(p: &LiftPlan) -> Vec<i32> { p.sets.iter().map(|x| x.reps.unwrap()).collect() }

// ── Worked examples (the report quotes these) ──

/// 1. A stack lift progressing, then stalling.
#[test]
fn example_stack_lift_progresses_a_plate_then_stalls() {
    let g = stack(10);
    let b = bout(0, Some(EffortRating::JustRight), vec![s(60.0, 12), s(60.0, 12), s(60.0, 12)]);
    let p = plan(Plates, "8-12", Some(&b), &Day::default(), &g);
    assert_eq!(loads(&p), [Some(TargetLoad::Plates(5)); 3]);
    assert_eq!(reps(&p), [8, 8, 8], "12 at 4 plates predicts 7 at 5: the bottom of the range");
    assert_eq!((p.reason.as_str(), p.cue.as_deref()), ("hit top of range", Some("try 5 plates")));
    // Mid-range: keep the plate, one more rep a set.
    let b = bout(0, Some(EffortRating::JustRight), vec![s(75.0, 9), s(75.0, 8), s(75.0, 8)]);
    let p = plan(Plates, "8-12", Some(&b), &Day::default(), &g);
    assert_eq!((reps(&p), p.cue.as_deref()), (vec![10, 9, 9], Some("try 10 reps")));
    // Five workouts flat at 5 plates: Kotlin's ladder, one plate up at low effort, one down at high.
    let flat = |e| (0..6).map(|i| bout(i, Some(e), vec![s(75.0, 9)])).collect::<Vec<_>>();
    let slot = LadderSlot { day_key: "d", exercise_id: "mwm-seated-bench-press", name: "Seated Bench Press", unit: Plates, reps_text: "8-12", cue: "", original_exercise_id: None, swap_candidate_ids: &[] };
    let call = ladder(&slot, &flat(EffortRating::JustRight), None, false, &g, &t(), &gt()).unwrap();
    let LadderCall::Kotlin(p::Recommendation::WeightChange(w)) = call else { panic!() };
    assert_eq!((w.target_weight_lb, w.input_text.as_str()), (90.0, "6 plates"));
    let LadderCall::Kotlin(p::Recommendation::WeightChange(w)) = ladder(&slot, &flat(EffortRating::Brutal), None, false, &g, &t(), &gt()).unwrap() else { panic!() };
    assert_eq!((w.target_weight_lb, w.input_text.as_str()), (60.0, "4 plates"));
    assert!(w.reason.contains("Drop ~20%"), "{}", w.reason);
}

/// 2. DB bench press at 10 lb: the range widens; the move to 20 waits for a prediction of 8.
#[test]
fn example_db_bench_press_from_10_toward_20() {
    let g = Gear::default();
    let at10 = |r: i32| bout(0, Some(EffortRating::JustRight), vec![s(10.0, r); 3]);
    let p = plan(Dumbbell, "8-12", Some(&at10(12)), &Day::default(), &g);
    assert_eq!((loads(&p)[0], reps(&p), p.range), (Some(TargetLoad::Lb(10.0)), vec![13, 13, 13], Some(RepRange { min: 12, max: 15 })));
    assert!(p.reason.contains("hit top of range; 10 lb × 12 predicts not one rep at 20 lb, so the range moves up to 12-15"), "{}", p.reason);
    let p = plan(Dumbbell, "8-12", Some(&at10(15)), &Day::default(), &g);
    assert_eq!((reps(&p), p.range), (vec![16, 16, 16], Some(RepRange { min: 15, max: 20 })));
    let p = plan(Dumbbell, "8-12", Some(&at10(20)), &Day::default(), &g);
    assert_eq!((loads(&p)[0], reps(&p)), (Some(TargetLoad::Lb(10.0)), vec![20, 20, 20]), "top band, nothing to move to: hold 20");
    // Epley needs 46 reps at 10 lb to predict 8 at 20; when the reps get there, the pair moves.
    let p = plan(Dumbbell, "8-12", Some(&bout(0, None, vec![s(10.0, 46); 3])), &Day::default(), &g);
    assert_eq!((loads(&p)[0], reps(&p), p.cue.as_deref()), (Some(TargetLoad::Lb(20.0)), vec![8, 8, 8], Some("try 20 lb")));
    // The owner can log 20 himself; the next target then plans from 20.
    let p = plan(Dumbbell, "8-12", Some(&bout(0, Some(EffortRating::JustRight), vec![s(20.0, 9), s(20.0, 8), s(20.0, 7)])), &Day::default(), &g);
    assert_eq!((loads(&p)[0], reps(&p)), (Some(TargetLoad::Lb(20.0)), vec![10, 9, 8]));
}

/// 3. DB lateral raise stuck at 10: reps, then the ladder (no one-arm variant in the pool).
#[test]
fn example_lateral_raise_stuck_at_10() {
    let g = Gear::default();
    let flat: Vec<Bout> = (0..7).map(|i| bout(i, Some(EffortRating::JustRight), vec![s(10.0, 11); 3])).collect();
    let p = plan(Dumbbell, "8-12", flat.last(), &Day::default(), &g);
    assert_eq!((reps(&p), p.cue.as_deref()), (vec![12, 12, 12], Some("try 12 reps")));
    let slot = |reps: &'static str, cue: &'static str| LadderSlot { day_key: "d", exercise_id: "db-lateral-raise", name: "DB Lateral Raise", unit: Dumbbell, reps_text: reps, cue, original_exercise_id: None, swap_candidate_ids: &[] };
    assert_eq!(harder_variation("db-lateral-raise"), None);
    let rung = |n: usize, reps: &'static str, cue: &'static str| match ladder(&slot(reps, cue), &flat[..n], None, false, &g, &t(), &gt()) {
        Some(LadderCall::Fixed { rung, .. }) => rung, o => panic!("{o:?}"),
    };
    assert_eq!(rung(5, "8-12", ""), FixedRung::Widen { from: "8-12".into(), to: "12-15".into() });
    assert_eq!(rung(7, "8-12", ""), FixedRung::Tempo { cue: "3 second lowering".into() }, "stall 6: the second open rung");
    assert_eq!(rung(5, "15-20", ""), FixedRung::Tempo { cue: "3 second lowering".into() }, "the range is at its last band");
    assert_eq!(rung(5, "15-20", "3 second lowering"), FixedRung::Gear);
}

/// 4. DB bench press outgrowing 20: the advice, and the user's rule.
#[test]
fn example_db_bench_press_outgrows_20() {
    let g = Gear::default();
    let two = |sets: Vec<ProgSet>| vec![bout(0, None, sets.clone()), bout(DAY_MS * 3, None, sets)];
    let failure = two(vec![s(20.0, 20); 3]);
    let row = two(vec![s(20.0, 22); 3]);
    let ohp = two(vec![s(20.0, 21); 3]);
    let lat = two(vec![s(10.0, 14); 3]);
    let lifts = [
        AdviceLift { exercise_id: "db-bench-press", name: "DB Bench Press", unit: Dumbbell, bouts: &failure },
        AdviceLift { exercise_id: "db-row", name: "DB Row (1-arm)", unit: Dumbbell, bouts: &row },
        AdviceLift { exercise_id: "db-overhead-press", name: "DB Overhead Press", unit: Dumbbell, bouts: &ohp },
        AdviceLift { exercise_id: "db-lateral-raise", name: "DB Lateral Raise", unit: Dumbbell, bouts: &lat },
    ];
    let a = gear_advice(&lifts, &g, &gt()).unwrap();
    assert_eq!(a.size_lb, Some(25.0), "20 reps at failure at 20 lb predicts 10 at 25, 3 at 30");
    assert_eq!(a.unchanged, ["DB Lateral Raise"]);
    assert_eq!(a.text, "Buy 25 lb dumbbells. Three lifts are past 20 reps at 20 lb: DB Bench Press (20 lb, 20 reps), \
        DB Row (1-arm) (20 lb, 22 reps), DB Overhead Press (20 lb, 21 reps). With 25s: DB Bench Press about 10 reps, \
        DB Row (1-arm) about 11 reps, DB Overhead Press about 10 reps. DB Lateral Raise would not change.");
}

/// 5. A lift after a two-week break: the ramp eases the reps, never the pair.
#[test]
fn example_after_a_two_week_break() {
    let g = Gear::default();
    let starts = [0, 3 * DAY_MS, 6 * DAY_MS];
    let now = 21 * DAY_MS;
    let l = p::layoff(&starts, now, 0).unwrap();
    assert!(l.away && l.days == 15);
    let (scale, note) = p::life_scale(Some(&l), Some(6 * DAY_MS), now);
    let b = bout(6 * DAY_MS, Some(EffortRating::JustRight), vec![s(20.0, 10); 3]);
    let p = plan(Dumbbell, "8-12", Some(&b), &Day { life_scale: scale, life_note: note, ..Day::default() }, &g);
    assert_eq!((loads(&p)[0], reps(&p)), (Some(TargetLoad::Lb(20.0)), vec![9, 9, 9]));
    assert_eq!(p.reason, "keep this weight, and reach 12 reps on every set · 2 reps easier: eased 10%, first session back after 15 days");
}

// ── One test per rule ──

#[test]
fn the_specs_own_example_and_the_owners_rule() {
    // RS_SPEC 2: 20 to failure at 20 predicts ~3 at 30 and ~10 at 25; 20 with four left ~6 at 30;
    // thirty with room 8 or more at 30.
    let e = |reps| epley(20.0, reps);
    assert_eq!((predicted_reps(e(20), 30.0), predicted_reps(e(20), 25.0)), (3, 10));
    assert_eq!(predicted_reps(e(24), 30.0), 6);
    assert!(predicted_reps(e(32), 30.0) >= 8);
    assert_eq!(heaviest_usable(e(20), 20.0, None, &gt()), Some(25.0), "two days of 20 at failure won't allow 30s");
    assert_eq!(heaviest_usable(e(24), 20.0, None, &gt()), Some(25.0));
    assert_eq!(heaviest_usable(e(32), 20.0, None, &gt()), Some(30.0));
    // Effort, not reps alone: no RPE counts as failure; RPE 6 leaves four.
    assert_eq!(capacity(&s(20.0, 20)), 20);
    assert_eq!(capacity(&sr(20.0, 20, 6.0)), 24);
    assert_eq!(capacity(&ProgSet { to_failure: true, ..sr(20.0, 20, 6.0) }), 20);
    assert_eq!(capacity(&sr(20.0, 20, 8.5)), 21);
}

#[test]
fn outgrown_needs_two_workouts_running_at_the_heaviest_pair() {
    let g = Gear::default();
    let st = |bouts: &[Bout], id: &str| standing(&AdviceLift { exercise_id: id, name: "x", unit: Dumbbell, bouts }, &g, &gt());
    let one = [bout(0, None, vec![s(20.0, 22); 3])];
    assert_eq!(st(&one, "db-bench-press"), Standing::Fits, "one workout");
    let broken = [bout(0, None, vec![s(20.0, 22); 3]), bout(1, None, vec![s(20.0, 22), s(20.0, 19)])];
    assert_eq!(st(&broken, "db-bench-press"), Standing::Fits, "a set under 20");
    let both = [bout(0, None, vec![s(20.0, 22); 3]), bout(1, None, vec![s(20.0, 21); 3])];
    assert!(matches!(st(&both, "db-bench-press"), Standing::Outgrown { reps: 21, .. }));
    assert_eq!(st(&both, "goblet-squat"), Standing::Fits, "the Bulgarian split squat is still open");
    let light = [bout(0, None, vec![s(10.0, 30); 3]), bout(1, None, vec![s(10.0, 30); 3])];
    assert!(matches!(st(&light, "db-lateral-raise"), Standing::BetweenSizes { next_lb: 20.0, .. }));
}

#[test]
fn advice_needs_three_lifts() {
    let g = Gear::default();
    let b = [bout(0, None, vec![s(20.0, 22); 3]), bout(1, None, vec![s(20.0, 22); 3])];
    let two = [AdviceLift { exercise_id: "db-bench-press", name: "a", unit: Dumbbell, bouts: &b }, AdviceLift { exercise_id: "db-row", name: "b", unit: Dumbbell, bouts: &b }];
    assert_eq!(gear_advice(&two, &g, &gt()), None);
}

#[test]
fn between_sizes_names_a_pair_between_the_owned_ones() {
    let g = Gear::default();
    let b = [bout(0, None, vec![sr(10.0, 28, 7.0); 3]), bout(1, None, vec![sr(10.0, 28, 7.0); 3])];
    let lifts: Vec<AdviceLift> = ["db-lateral-raise", "db-front-raise", "db-rear-delt-fly"].iter().map(|id| AdviceLift { exercise_id: id, name: id, unit: Dumbbell, bouts: &b }).collect();
    let a = gear_advice(&lifts, &g, &gt()).unwrap();
    assert_eq!(a.size_lb, Some(15.0), "31 reps-in-hand at 10 predicts 10 at 15 and under 6 at 20");
}

#[test]
fn the_stack_at_its_last_plate_is_outgrown_too() {
    let g = stack(6);
    let b = [bout(0, None, vec![s(90.0, 21); 2]), bout(1, None, vec![s(90.0, 21); 2])];
    let lifts: Vec<AdviceLift> = ["a", "b", "c"].iter().map(|id| AdviceLift { exercise_id: id, name: id, unit: Plates, bouts: &b }).collect();
    let a = gear_advice(&lifts, &g, &gt()).unwrap();
    assert_eq!(a.size_lb, None);
    assert!(a.text.starts_with("The stack is outgrown. Three lifts are past 20 reps at the last plate: a (6 plates, 21 reps)"), "{}", a.text);
}

#[test]
fn harder_variations_come_from_the_pool() {
    assert_eq!(harder_variation("db-romanian-deadlift").map(|d| d.id), Some("db-single-leg-rdl"));
    assert_eq!(harder_variation("goblet-squat").map(|d| d.id), Some("db-bulgarian-split-squat"));
    assert_eq!(harder_variation("db-bench-press"), None);
    assert_eq!(harder_variation("db-row"), None, "already one arm");
    let flat: Vec<Bout> = (0..7).map(|i| bout(i, Some(EffortRating::JustRight), vec![s(20.0, 15); 3])).collect();
    let slot = LadderSlot { day_key: "d", exercise_id: "db-romanian-deadlift", name: "DB RDL", unit: Dumbbell, reps_text: "12-15", cue: "", original_exercise_id: None, swap_candidate_ids: &[] };
    assert!(matches!(ladder(&slot, &flat, None, false, &Gear::default(), &t(), &gt()), Some(LadderCall::Fixed { rung: FixedRung::Harder { .. }, stall: 6, .. })));
    let on = LadderSlot { original_exercise_id: Some("db-romanian-deadlift"), ..slot };
    assert!(matches!(ladder(&on, &flat, None, false, &Gear::default(), &t(), &gt()), Some(LadderCall::Fixed { rung: FixedRung::Tempo { .. }, .. })));
}

#[test]
fn easing_is_reps_on_the_stack_too_never_under_the_range() {
    let g = stack(10);
    let b = bout(0, Some(EffortRating::JustRight), vec![s(60.0, 9); 3]);
    let deload = Day { phase: Some(BlockPhase::Deload), ..Day::default() };
    let p = plan(Plates, "8-12", Some(&b), &deload, &g);
    assert_eq!((loads(&p)[0], reps(&p)), (Some(TargetLoad::Plates(4)), vec![8, 8, 8]), "10 less two, held at the bottom of 8-12");
    assert!(p.reason.ends_with("2 reps easier: deload phase"), "{}", p.reason);
    let low = Day { readiness: Some(ReadinessScale { percent: -3, reason: String::new(), confidence: Confidence::Medium }), ..Day::default() };
    assert_eq!(reps(&plan(Plates, "8-12", Some(&b), &low, &g)), [9, 9, 9], "a small ease is one rep");
    let hard = Day { intensity: IntensityIntent::Hard, ..Day::default() };
    assert_eq!(reps(&plan(Plates, "8-12", Some(&b), &hard, &g)), [10, 10, 10], "a push changes no load on fixed gear");
}

#[test]
fn back_off_on_dumbbells_drops_a_rep_and_a_pair_only_under_the_range() {
    let g = Gear::default();
    let p = plan(Dumbbell, "8-12", Some(&bout(0, Some(EffortRating::Brutal), vec![s(20.0, 10); 3])), &Day::default(), &g);
    assert_eq!((loads(&p)[0], reps(&p)), (Some(TargetLoad::Lb(20.0)), vec![9, 9, 9]));
    assert_eq!(p.reason, "last rated brutal, so one rep less at the same weight");
    let p = plan(Dumbbell, "8-12", Some(&bout(0, Some(EffortRating::Brutal), vec![s(20.0, 6); 3])), &Day::default(), &g);
    assert_eq!(loads(&p)[0], Some(TargetLoad::Lb(10.0)));
    assert_eq!(reps(&p), [12, 12, 12], "6 at 20 predicts 18 at 10: the top of the range");
}

#[test]
fn a_load_the_owner_no_longer_has_plans_from_the_pair_under_it() {
    let p = plan(Dumbbell, "8-12", Some(&bout(0, None, vec![s(15.0, 10); 3])), &Day::default(), &Gear::default());
    assert_eq!(loads(&p)[0], Some(TargetLoad::Lb(10.0)));
    assert_eq!(reps(&p), [20, 20, 20], "15 × 10 predicts 30 at 10: the top of the widest band");
    let p = plan(Plates, "8-12", Some(&bout(0, None, vec![s(82.5, 10)])), &Day::default(), &stack(10));
    assert_eq!(loads(&p)[0], Some(TargetLoad::Plates(5)));
}

#[test]
fn first_time_and_bodyweight() {
    let g = Gear::default();
    let p = plan(Dumbbell, "8-12", None, &Day::default(), &g);
    assert_eq!((loads(&p)[0], reps(&p)), (Some(TargetLoad::Lb(10.0)), vec![8, 8, 8]));
    let p = plan(Plates, "10-12", None, &Day::default(), &g);
    assert_eq!(loads(&p)[0], Some(TargetLoad::Plates(1)));
    let p = plan(Bodyweight, "8-12", Some(&bout(0, Some(EffortRating::JustRight), vec![ProgSet::new(None, 12); 3])), &Day::default(), &g);
    assert_eq!((reps(&p), p.cue.as_deref()), (vec![13, 13, 13], Some("try 13 reps")));
}

#[test]
fn a_new_pair_moves_the_targets_with_it() {
    let mut g = Gear::default();
    g.add_dumbbells(25.0);
    let b = bout(0, Some(EffortRating::JustRight), vec![s(20.0, 20); 3]);
    let p = plan(Dumbbell, "15-20", Some(&b), &Day::default(), &g);
    assert_eq!((loads(&p)[0], reps(&p)), (Some(TargetLoad::Lb(25.0)), vec![10, 10, 10]), "back to 8-12 at the new pair");
}

// ── Properties over generated histories ──

struct R(u64);
impl R {
    fn n(&mut self, k: usize) -> usize {
        self.0 = self.0.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
        ((self.0 >> 33) % k as u64) as usize
    }
}

fn gears() -> Vec<Gear> {
    vec![
        Gear::default(),
        stack(8),
        Gear { dumbbells_lb: vec![10.0, 20.0, 25.0], plate_lb: 15.0, stack_plates: Some(12) },
        Gear { dumbbells_lb: vec![20.0], plate_lb: 12.5, stack_plates: Some(1) },
    ]
}

fn gen_bout(r: &mut R, at: i64, unit: ExerciseUnit) -> Bout {
    let base = match unit { Plates => [15.0, 30.0, 82.5, 150.0, 300.0][r.n(5)], _ => [10.0, 12.5, 15.0, 20.0, 25.0, 40.0][r.n(6)] };
    let n = 1 + r.n(4);
    let sets = (0..n).map(|_| ProgSet {
        weight_lb: if r.n(12) == 0 { None } else { Some(base) }, reps: 1 + r.n(40) as i32,
        rpe: [None, None, Some(6.0), Some(8.0), Some(9.5), Some(10.0)][r.n(6)], to_failure: r.n(10) == 0,
        set_type: [None, None, None, Some("warmup"), Some("drop")][r.n(5)].map(String::from), assisted: r.n(20) == 0, ..Default::default()
    }).collect();
    Bout { skipped: r.n(20) == 0, ..bout(at, [None, Some(EffortRating::Easy), Some(EffortRating::JustRight), Some(EffortRating::Hard), Some(EffortRating::Brutal)][r.n(5)], sets) }
}

fn owned(g: &Gear, unit: ExerciseUnit, l: Option<TargetLoad>) -> bool {
    match (unit, l) {
        (Dumbbell, Some(TargetLoad::Lb(lb))) => g.is_available(Dumbbell, lb),
        (Dumbbell, None) => g.dumbbells().is_empty(),
        (Plates, Some(TargetLoad::Plates(n))) => n >= 1 && g.stack_plates.is_none_or(|m| n <= m) && g.is_available(Plates, n as f64 * g.plate_lb),
        (Bodyweight, Some(TargetLoad::Bodyweight)) => true,
        _ => false,
    }
}

#[test]
fn nothing_the_coach_names_is_a_load_the_owner_does_not_have() {
    let texts = ["8-12", "6-10", "12-15", "15-20", "15", "10/leg", "8-10/leg", "AMRAP", "30-60s"];
    let mut r = R(7);
    let (mut plans, mut calls, mut advice) = (0, 0, 0);
    for case in 0..6000 {
        let g = &gears()[case % 4];
        let unit = [Dumbbell, Plates, Bodyweight][r.n(3)];
        let wu_unit = [p::WeightUnit::Lb, p::WeightUnit::Kg][r.n(2)];
        let t = AdaptThresholds { dumbbell_step_lb: if wu_unit == p::WeightUnit::Kg { 5.51 } else { 2.5 }, ..AdaptThresholds::default() };
        let text = texts[r.n(texts.len())];
        let nb = 1 + r.n(12);
        let mut at = 0;
        let hist: Vec<Bout> = (0..nb).map(|_| { at += (1 + r.n(20) as i64) * DAY_MS; gen_bout(&mut r, at, unit) }).collect();
        let day = Day {
            intensity: [IntensityIntent::Normal, IntensityIntent::Light, IntensityIntent::Hard][r.n(3)],
            readiness: (r.n(3) == 0).then(|| ReadinessScale { percent: r.n(11) as i32 - 5, reason: String::new(), confidence: Confidence::Medium }),
            phase: [None, Some(BlockPhase::Deload), Some(BlockPhase::Peak)][r.n(3)],
            life_scale: [1.0, 0.9][r.n(2)], life_note: None,
        };
        let input = LiftInput { unit, reps_text: text, last: hist.last(), sets: 1 + r.n(5) };
        let a = plan_lift(&input, &day, g, &t, &gt());
        assert_eq!(a, plan_lift(&input, &day, g, &t, &gt()), "deterministic");
        plans += 1;
        for x in &a.sets {
            assert!(owned(g, unit, x.load), "case {case}: {unit:?} {g:?} {x:?}");
            if let (Some(range), Some(reps), true) = (a.range, x.reps, unit != Bodyweight) {
                assert!(reps >= range.min && reps <= range.max, "case {case}: {reps} outside {range:?}");
                assert!(Some(range) == RepRange::parse(text) || gt().bands.contains(&range), "case {case}: {range:?} from {text}");
            }
        }
        if let Some(c) = &a.cue { assert!(c.starts_with("try ")); }
        let slot = LadderSlot { day_key: "d", exercise_id: ["db-romanian-deadlift", "db-lateral-raise", "mwm-seated-bench-press"][r.n(3)], name: "x", unit,
            reps_text: text, cue: ["", "3 second lowering"][r.n(2)], original_exercise_id: None, swap_candidate_ids: &[] };
        let call = ladder(&slot, &hist, None, false, g, &t, &gt());
        assert_eq!(call, ladder(&slot, &hist, None, false, g, &t, &gt()));
        match &call {
            Some(LadderCall::Kotlin(p::Recommendation::WeightChange(w))) => {
                assert!(g.is_available(Plates, w.target_weight_lb), "case {case}: {w:?}");
            }
            Some(LadderCall::Fixed { rung: FixedRung::Widen { to, .. }, .. }) => {
                let to = RepRange::parse(to).unwrap();
                assert!(gt().bands.contains(&to));
            }
            Some(LadderCall::Fixed { rung: FixedRung::Harder { to_id, .. }, .. }) => {
                assert_eq!(library::by_id(to_id).map(|d| d.unit), Some(Dumbbell));
            }
            _ => {}
        }
        calls += call.is_some() as usize;
        // Three lifts on the same kind of history.
        let lifts: Vec<AdviceLift> = ["db-bench-press", "db-row", "db-overhead-press"].iter()
            .map(|id| AdviceLift { exercise_id: id, name: id, unit, bouts: &hist }).collect();
        if let Some(adv) = gear_advice(&lifts, g, &gt()) {
            advice += 1;
            if let Some(size) = adv.size_lb {
                assert!(gt().sizes_lb.contains(&size) && !g.is_available(Dumbbell, size));
                assert!(adv.lifts.iter().all(|l| l.3.is_some_and(|r| r >= 8)), "{adv:?}");
            }
        }
    }
    assert!(plans == 6000 && calls > 300 && advice > 0, "{calls} ladder calls, {advice} advice");
}

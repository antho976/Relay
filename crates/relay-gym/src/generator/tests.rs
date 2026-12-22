// Ported from program/ProgramGeneratorTest.kt, program/ProgramGeneratorQualityTest.kt (the generated
// checks; the template and allocation ones are in `splits::tests` and `volume::tests`),
// program/SessionLengthTest.kt (the generated ones), program/SessionEstimateTest.kt
// (deloadCutsVolume), program/BodyPartsSplitTest.kt (the generator one), program/FrozenPresetTest.kt
// (its two generator tests) and program/ExerciseLibraryTest.kt
// (mwm989Combo_generatesFullDaysWithNoStarvedSlots).
//
// Every Kotlin test ran on an equipment set (`mwm`, `full`, `commercial`, `emptySet()` = the whole
// library) with no ceiling on the dumbbells unless it set one. Here every test runs on the owner's
// pool and, unless it says otherwise, the owner's gear (20 lb the heaviest pair, so the heavy slots
// prefer the stack). Thresholds are Kotlin's; where a test names a movement outside the pool, the
// substitution is noted on it.

use super::*;
use crate::program::{planned_weekly_sets_by_muscle, to_day_plans, GeneratedDay};
use crate::session;

fn gen(p: &GenerationParams, seed: i64) -> Vec<GeneratedDay> { generate(p, &Gear::default(), &Preferences::default(), seed) }
fn def(id: &str) -> &'static ExerciseDef { library::by_id(id).unwrap() }
fn p(days: i32) -> GenerationParams { GenerationParams::new(days) }
fn ids(week: &[GeneratedDay]) -> Vec<String> { week.iter().flat_map(|d| d.exercises.iter().map(|e| e.lib_id.clone())).collect() }
fn muscles(week: &[GeneratedDay]) -> BTreeSet<MuscleGroup> { ids(week).iter().map(|i| def(i).muscle).collect() }
fn sets_of(week: &[GeneratedDay], m: MuscleGroup) -> u32 {
    week.iter().flat_map(|d| &d.exercises).filter(|e| def(&e.lib_id).muscle == m).map(|e| e.sets).sum()
}
fn total_sets(week: &[GeneratedDay]) -> u32 { week.iter().flat_map(|d| &d.exercises).map(|e| e.sets).sum() }
fn day<'a>(week: &'a [GeneratedDay], key: &str) -> &'a GeneratedDay { week.iter().find(|d| d.key == key).unwrap() }
fn lead(week: &[GeneratedDay], key: &str) -> &'static ExerciseDef { def(&day(week, key).exercises[0].lib_id) }
fn all_muscles() -> BTreeSet<MuscleGroup> { MuscleGroup::ALL.into_iter().collect() }

// ── ProgramGeneratorTest ──────────────────────────────────────────────────────

#[test]
fn mwm_preset_covers_every_muscle_every_week() {
    for d in 3..=6 { for seed in 1..=3 { assert_eq!(muscles(&gen(&p(d), seed)), all_muscles(), "{d}-day seed {seed}"); } }
}

#[test]
fn mwm_preset_never_produces_incline_bench_movements() {
    for d in 3..=6 {
        for s in 0..10 {
            assert!(ids(&gen(&p(d), s)).iter().all(|i| !def(i).equipment.contains(&library::Equipment::InclineBench)));
        }
    }
}

#[test]
fn no_single_muscle_dominates_a_day() {
    for d in 1..=7 {
        for gd in gen(&p(d), 17) {
            let mut count: BTreeMap<MuscleGroup, u32> = BTreeMap::new();
            for e in &gd.exercises { *count.entry(def(&e.lib_id).muscle).or_default() += 1; }
            assert!(count.values().all(|c| *c <= 3), "{} ({d}-day): {count:?}", gd.key);
        }
    }
}

#[test]
fn two_day_plan_covers_glutes_rear_delts_and_calves() {
    let m = muscles(&gen(&p(2), 6));
    for x in [MuscleGroup::Glutes, MuscleGroup::RearDelts, MuscleGroup::Calves] { assert!(m.contains(&x), "{x:?}"); }
}

#[test]
fn equipped_heavy_slots_rarely_lead_with_bodyweight_amrap() {
    let n = 80;
    let amrap = (0..n).filter(|s| lead(&gen(&p(5), *s), "push").default_reps == "AMRAP").count();
    assert!(amrap <= n as usize / 10, "{amrap}/{n}");
}

#[test]
fn light_dumbbell_ceiling_steers_heavy_slots_to_the_stack() {
    // Kotlin compared dbMaxLb = 25 with null; here the owner's 20s with gear that names no pair.
    let stack_leads = |gear: &Gear| (0..80).filter(|s| {
        let week = generate(&p(5), gear, &Preferences::default(), *s);
        matches!(lead(&week, "push").unit, ExerciseUnit::Weight | ExerciseUnit::Plates)
    }).count();
    let light = stack_leads(&Gear::default());
    let none = stack_leads(&Gear { dumbbells_lb: vec![], ..Gear::default() });
    assert!(light > none, "{light} vs {none}");
}

#[test]
fn coach_avoided_movements_are_picked_less_often() {
    let bench = |avoid: &[&str]| (0..80).filter(|s| {
        let params = GenerationParams { avoid: avoid.iter().map(|a| a.to_string()).collect(), ..p(5) };
        day(&gen(&params, *s), "push").exercises.iter().any(|e| e.lib_id == "db-bench-press")
    }).count();
    let (avoided, normal) = (bench(&["db-bench-press"]), bench(&[]));
    assert!(avoided < normal, "{avoided} vs {normal}");
}

#[test]
fn volume_bias_flows_through_to_generated_sets() {
    let chest = |b: BTreeMap<MuscleGroup, i32>| sets_of(&gen(&GenerationParams { volume_bias: b, ..p(5) }, 4), MuscleGroup::Chest);
    assert_eq!(chest(BTreeMap::new()) + 1, chest(BTreeMap::from([(MuscleGroup::Chest, 1)])));
}

#[test]
fn niche_accessories_are_picked_less_often_than_defaults() {
    let (mut inner, mut ext) = (0, 0);
    for s in 0..100 {
        for i in ids(&gen(&p(5), s)) {
            if i == "mwm-inner-thigh" { inner += 1 }
            if i == "leg-extension" { ext += 1 }
        }
    }
    assert!(inner < ext, "{inner} vs {ext}");
}

#[test]
fn day_count_drives_structure() {
    assert_eq!(gen(&p(3), 1).len(), 3);
    assert_eq!(gen(&p(7), 1).len(), 7);
    assert_eq!(gen(&p(0), 1).len(), 1);
}

#[test]
fn deterministic_for_same_seed() { assert_eq!(gen(&p(4), 42), gen(&p(4), 42)); }

#[test]
fn disliked_excluded() {
    let prefs = Preferences { disliked: BTreeSet::from(["db-bench-press".to_string()]), ..Default::default() };
    assert!(!ids(&generate(&p(5), &Gear::default(), &prefs, 7)).contains(&"db-bench-press".to_string()));
}

#[test]
fn no_duplicate_exercise_within_a_day() {
    for gd in gen(&p(5), 99) {
        let v: Vec<_> = gd.exercises.iter().map(|e| &e.lib_id).collect();
        assert_eq!(v.len(), v.iter().collect::<BTreeSet<_>>().len(), "{}", gd.key);
    }
}

#[test]
fn lift_days_have_five_to_seven_exercises() {
    for gd in gen(&p(5), 11) { assert!((5..=7).contains(&gd.exercises.len()), "{} has {}", gd.key, gd.exercises.len()); }
}

#[test]
fn reps_are_either_a_scheme_value_or_the_movements_natural_reps() {
    for e in gen(&p(5), 21).iter().flat_map(|d| &d.exercises) {
        let d = def(&e.lib_id);
        let ok = ["6-10", "8-12", "12-15"].contains(&e.reps.as_str())
            || ((!is_numeric_reps(d.default_reps) || d.fixed_reps) && e.reps == d.default_reps);
        assert!(ok, "reps '{}' (natural '{}') for {}", e.reps, d.default_reps, d.id);
    }
}

#[test]
fn strength_slots_lean_compound() {
    let n = 60;
    let compound = (0..n).filter(|s| lead(&gen(&p(5), *s), "push").has_tag(ExerciseTag::Compound)).count();
    assert!(compound >= (n as f64 * 0.8) as usize, "{compound}/{n}");
}

#[test]
fn heavy_leg_slot_prefers_bilateral() {
    let n = 60;
    let bilateral = (0..n).filter(|s| !lead(&gen(&p(5), *s), "legs").default_reps.contains('/')).count();
    assert!(bilateral >= (n as f64 * 0.55) as usize, "{bilateral}/{n}");
}

#[test]
fn emphasis_adds_volume_to_the_focused_muscles() {
    let biceps = |e: &str| sets_of(&gen(&GenerationParams { emphasis: e.into(), ..p(5) }, 4), MuscleGroup::Biceps);
    assert!(biceps("arms-shoulders") > biceps("balanced"));
}

#[test]
fn goal_shifts_rep_ranges() {
    let reps = |g: &str| gen(&GenerationParams { goal: g.into(), ..p(5) }, 8).iter().flat_map(|d| d.exercises.iter().map(|e| e.reps.clone())).collect::<BTreeSet<_>>();
    assert!(reps("get_stronger").contains("4-6"));
    assert!(!reps("build_muscle").contains("4-6"));
}

#[test]
fn experience_scales_volume() {
    let total = |x: &str| total_sets(&gen(&GenerationParams { experience: x.into(), ..p(5) }, 8));
    assert!(total("beginner") < total("advanced"));
}

#[test]
fn beginner_avoids_advanced_movements() {
    let week = gen(&GenerationParams { experience: "beginner".into(), ..p(5) }, 8);
    assert!(ids(&week).iter().all(|i| def(i).difficulty != Difficulty::Advanced));
}

#[test]
fn problem_area_steers_away_from_stressful_movements() {
    let loaders = ["db-romanian-deadlift", "db-stiff-leg-deadlift", "db-single-leg-rdl", "db-row"];
    let n = 40;
    let count = |w: &[GeneratedDay]| ids(w).iter().filter(|i| loaders.contains(&i.as_str())).count();
    let avoided = (0..n).filter(|s| {
        count(&gen(&GenerationParams { problem_areas: vec![ProblemArea::LowerBack], ..p(5) }, *s)) <= count(&gen(&p(5), *s))
    }).count();
    assert!(avoided >= (n as f64 * 0.9) as usize, "{avoided}/{n}");
}

#[test]
fn priority_muscle_adds_volume() {
    let chest = |pr: &[MuscleGroup]| sets_of(&gen(&GenerationParams { priority_muscles: pr.iter().copied().collect(), ..p(5) }, 4), MuscleGroup::Chest);
    assert!(chest(&[MuscleGroup::Chest]) > chest(&[]));
}

#[test]
fn pinned_exercise_always_appears() {
    for s in 0..20 {
        let week = gen(&GenerationParams { pinned: BTreeSet::from(["goblet-squat".into()]), ..p(5) }, s);
        assert!(ids(&week).contains(&"goblet-squat".to_string()), "seed {s}");
    }
}

#[test]
fn multi_day_split_varies_movements_across_days() {
    for seed in [11, 22, 33] {
        let v = ids(&gen(&p(4), seed));
        let ratio = v.iter().collect::<BTreeSet<_>>().len() as f64 / v.len() as f64;
        assert!(ratio >= 0.75, "{ratio} @ seed {seed}");
    }
}

#[test]
fn equipped_user_never_gets_bodyweight_fallbacks() {
    assert!(ids(&gen(&p(4), 9)).iter().all(|i| !def(i).fallback_only));
}

#[test]
fn default_four_day_split_trains_rear_delts() { assert!(sets_of(&gen(&p(4), 5), MuscleGroup::RearDelts) > 0); }

#[test]
fn low_day_count_full_body_covers_arms_and_core() {
    for d in [1, 2] {
        let week = gen(&p(d), 2);
        for m in [MuscleGroup::Biceps, MuscleGroup::Triceps, MuscleGroup::Core] { assert!(sets_of(&week, m) > 0, "{d}-day {m:?}"); }
    }
}

#[test]
fn pinned_exercise_not_forced_when_it_stresses_a_flagged_area() {
    let appearances = |flag: bool| (0..20).filter(|s| {
        let params = GenerationParams {
            pinned: BTreeSet::from(["db-overhead-press".into()]),
            problem_areas: if flag { vec![ProblemArea::Shoulders] } else { vec![] }, ..p(3)
        };
        ids(&gen(&params, *s)).contains(&"db-overhead-press".to_string())
    }).count();
    let (without, with) = (appearances(false), appearances(true));
    assert!(without >= 18, "{without}/20");
    assert!(with < without, "{with} vs {without}");
}

#[test]
fn beginner_deload_lightens_even_low_volume_muscles() {
    let calves = |deload: bool| sets_of(&gen(&GenerationParams { experience: "beginner".into(), deload, ..p(5) }, 8), MuscleGroup::Calves);
    assert!(calves(true) < calves(false));
}

// ── ProgramGeneratorQualityTest ───────────────────────────────────────────────

fn weeks(params: &GenerationParams, n: i64) -> Vec<Vec<GeneratedDay>> { (0..n).map(|s| gen(params, s)).collect() }

#[test]
fn no_muscle_is_trained_back_to_back_within_a_day() {
    for gd in weeks(&p(6), 50).concat() {
        let adjacent = gd.exercises.windows(2).filter(|w| def(&w[0].lib_id).muscle == def(&w[1].lib_id).muscle).count();
        assert_eq!(adjacent, 0, "{}", gd.key);
    }
}

#[test]
fn second_hamstring_slot_is_rarely_a_second_hinge() {
    let (mut leg_days, mut two) = (0, 0);
    for gd in weeks(&p(5), 400).concat().iter().filter(|d| d.key == "legs") {
        leg_days += 1;
        if gd.exercises.iter().filter(|e| def(&e.lib_id).pattern() == MovementPattern::Hinge).count() >= 2 { two += 1; }
    }
    assert!(two <= leg_days / 10, "{two}/{leg_days}");
}

#[test]
fn heavy_quad_slot_leads_with_a_squat_pattern() {
    let (mut n, mut squat) = (0, 0);
    for gd in weeks(&p(5), 400).concat().iter().filter(|d| d.key == "legs" || d.key == "lower") {
        n += 1;
        if def(&gd.exercises[0].lib_id).pattern() == MovementPattern::Squat { squat += 1; }
    }
    assert!(squat >= n * 95 / 100, "{squat}/{n}");
}

#[test]
fn near_duplicate_isolations_rarely_share_a_day() {
    // Kotlin also counted DB + cable lateral raise on push days; the pool has no cable lateral raise.
    let (mut days, mut dupes) = (0, 0);
    for gd in weeks(&p(5), 400).concat() {
        days += 1;
        let pats: Vec<_> = gd.exercises.iter().map(|e| def(&e.lib_id).pattern())
            .filter(|p| p.is_isolation() && *p != MovementPattern::Isolation && *p != MovementPattern::Curl).collect();
        if pats.len() != pats.iter().collect::<BTreeSet<_>>().len() { dupes += 1; }
    }
    assert!(dupes <= days / 12, "{dupes}/{days}");
}

#[test]
fn heavy_slots_prefer_loadable_movements_when_a_bar_is_available() {
    // The owner has no bar; the loadable path is the stack. Kotlin's bodyweight threshold holds as
    // it is. Its handheld one (≤ 32% of heavy slots) cannot: the pool has no stack compound for
    // quads, hamstrings or shoulders, so those heavy slots are always a dumbbell lift (measured
    // 1400/2400 over all heavy slots). It is held here over the slots that do have one (chest, back).
    let template = splits::base(5);
    let has_stack = |m: MuscleGroup| library::for_muscle(m).any(|d| d.unit == ExerciseUnit::Plates && d.has_tag(ExerciseTag::Compound));
    let (mut strength, mut bodyweight, mut stackable, mut handheld) = (0, 0, 0, 0);
    for week in weeks(&p(5), 300) {
        for (di, gd) in week.iter().enumerate() {
            if gd.exercises.len() != template[di].targets.len() { continue; }
            for (si, slot) in template[di].targets.iter().enumerate() {
                if slot.scheme != RepScheme::Strength { continue; }
                strength += 1;
                let d = def(&gd.exercises[si].lib_id);
                if d.unit == ExerciseUnit::Bodyweight { bodyweight += 1; }
                if has_stack(slot.muscle) {
                    stackable += 1;
                    if is_handheld(d) { handheld += 1; }
                }
            }
        }
    }
    assert!(bodyweight <= strength * 6 / 100, "bodyweight {bodyweight}/{strength}");
    assert!(handheld <= stackable * 32 / 100, "handheld {handheld}/{stackable}");
}

#[test]
fn pinned_isolation_never_takes_the_heavy_slot_and_the_day_keeps_its_press() {
    for s in 0..40 {
        let week = gen(&GenerationParams { pinned: BTreeSet::from(["db-fly".into()]), ..p(5) }, s);
        let push = day(&week, "push");
        assert_eq!(push.exercises[2].lib_id, "db-fly", "seed {s}");
        assert!(def(&push.exercises[0].lib_id).has_tag(ExerciseTag::Compound), "seed {s}");
        assert!(week.iter().flat_map(|d| &d.exercises).filter(|e| e.lib_id == "db-fly").all(|e| e.reps != "6-10"));
        assert!(day(&week, "upper").exercises.iter().all(|e| e.lib_id != "db-fly"), "seed {s}");
    }
}

#[test]
fn a_pin_is_never_placed_twice_in_one_day() {
    for pin in ["db-hammer-curl", "db-lateral-raise"] {
        for s in 0..300 {
            for gd in gen(&GenerationParams { pinned: BTreeSet::from([pin.into()]), ..p(5) }, s) {
                let v: Vec<_> = gd.exercises.iter().map(|e| &e.lib_id).collect();
                assert_eq!(v.len(), v.iter().collect::<BTreeSet<_>>().len(), "seed {s}, {pin}, {}", gd.key);
            }
        }
    }
}

#[test]
fn pinned_compound_still_takes_the_heavy_slot() {
    // Kotlin pinned back-squat, which is not in the pool; the pool's goblet squat stands in.
    for s in 0..20 {
        let week = gen(&GenerationParams { pinned: BTreeSet::from(["goblet-squat".into()]), ..p(5) }, s);
        assert_eq!(day(&week, "legs").exercises[0].lib_id, "goblet-squat", "seed {s}");
    }
}

#[test]
fn fixed_rep_movements_keep_their_own_range_and_stranded_isolations_never_get_strength_reps() {
    for e in weeks(&GenerationParams { goal: "get_stronger".into(), ..p(5) }, 60).concat().iter().flat_map(|d| &d.exercises) {
        let d = def(&e.lib_id);
        if d.fixed_reps { assert_eq!(e.reps, d.default_reps, "{}", d.id); }
    }
    for e in weeks(&GenerationParams { problem_areas: vec![ProblemArea::Hips], ..p(5) }, 30).concat().iter().flat_map(|d| &d.exercises) {
        let d = def(&e.lib_id);
        if !d.has_tag(ExerciseTag::Compound) { assert!(e.reps != "6-10" && e.reps != "4-6", "{} got {}", d.id, e.reps); }
    }
}

#[test]
fn repeated_day_splits_use_complementary_templates() {
    // The generated half: a 3-day week trains glutes and calves twice.
    let weekly = planned_weekly_sets_by_muscle(&to_day_plans(&gen(&p(3), 2)));
    for m in [MuscleGroup::Glutes, MuscleGroup::Calves] { assert!(weekly.get(&m).copied().unwrap_or(0) >= 4, "{m:?}: {weekly:?}"); }
}

#[test]
fn same_seed_reproduces_the_program_across_deload_and_restore() {
    let base = gen(&p(5), 77);
    let deload = gen(&GenerationParams { deload: true, ..p(5) }, 77);
    let restored = gen(&p(5), 77);
    assert_eq!(base.iter().map(|d| ids(std::slice::from_ref(d))).collect::<Vec<_>>(), deload.iter().map(|d| ids(std::slice::from_ref(d))).collect::<Vec<_>>());
    assert_eq!(base, restored);
    assert!(total_sets(&deload) < total_sets(&base));
}

#[test]
fn swap_ranking_proposes_a_fresh_variation_not_the_library_default() {
    // Kotlin ranked a stalled back squat against a commercial gym and a fly against two flies; the
    // pool has no back squat and one fly. Here a stalled goblet squat leads with the other squat,
    // and a stalled fly is never sent to the press the day already opens with.
    let quads: Vec<_> = library::for_muscle(MuscleGroup::Quads).collect();
    let ranked = rank_swap_candidates(def("goblet-squat"), &quads, &BTreeSet::new());
    assert_eq!(ranked[0].pattern(), MovementPattern::Squat, "{:?}", ranked.iter().map(|d| d.id).collect::<Vec<_>>());
    let chest: Vec<_> = library::for_muscle(MuscleGroup::Chest).collect();
    let fly = rank_swap_candidates(def("db-fly"), &chest, &BTreeSet::from(["db-bench-press".into()]));
    assert!(fly.iter().all(|d| d.id != "db-bench-press" && d.id != "db-fly"));
}

#[test]
fn single_day_reroll_avoids_what_the_other_days_use_and_leaves_them_empty() {
    let week = gen(&p(6), 5);
    let others: BTreeSet<String> = week.iter().filter(|d| d.key != "push-b").flat_map(|d| d.exercises.iter().map(|e| e.lib_id.clone())).collect();
    let (mut repeats, mut placements) = (0, 0);
    for s in 0..100 {
        let fresh = generate_with(&p(6), &Gear::default(), &Preferences::default(), s, Some(Reroll { day: "push-b", used_elsewhere: &others }));
        assert!(fresh.iter().filter(|d| d.key != "push-b").all(|d| d.exercises.is_empty()));
        let d = day(&fresh, "push-b");
        assert!(!d.exercises.is_empty());
        placements += d.exercises.len();
        repeats += d.exercises.iter().filter(|e| others.contains(&e.lib_id)).count();
    }
    assert!(repeats < placements / 2, "{repeats}/{placements}");
}

// ── SessionLengthTest (generated) ─────────────────────────────────────────────

fn minutes_of(gd: &GeneratedDay) -> f64 {
    let secs: u32 = gd.exercises.iter().map(|e| {
        let rest = if def(&e.lib_id).has_tag(ExerciseTag::Compound) {
            session::COMPOUND_REST + if session::is_heavy(&e.reps) { session::HEAVY_REST_BONUS } else { 0 }
        } else { session::ISOLATION_REST };
        session::exercise_seconds(e.sets, rest)
    }).sum::<u32>() + session::WARMUP_ALLOWANCE_SECONDS;
    secs as f64 / 60.0
}

fn timed_week(days: i32, minutes: Option<i32>, goal: &str, experience: &str) -> Vec<GeneratedDay> {
    gen(&GenerationParams { goal: goal.into(), experience: experience.into(), session_minutes: minutes, ..p(days) }, 11)
}

#[test]
fn every_day_fits_the_answer() {
    let slack = 6.0;
    for d in 1..=7 {
        for minutes in [45, 60] {
            for goal in ["build_muscle", "get_stronger"] {
                for gd in timed_week(d, Some(minutes), goal, "advanced") {
                    let m = minutes_of(&gd);
                    assert!(m <= minutes as f64 + slack, "{d}-day {} ({goal}) runs {m:.1} min against {minutes}", gd.key);
                }
            }
        }
    }
}

#[test]
fn a_generous_answer_leaves_an_ordinary_week_alone() {
    for d in 1..=7 { assert_eq!(timed_week(d, None, "build_muscle", "intermediate"), timed_week(d, Some(180), "build_muscle", "intermediate")); }
}

#[test]
fn onboarding_ledger_follows_the_answer() {
    let none = planned_sets_per_day(4, "intermediate", "build_muscle", None);
    let short = planned_sets_per_day(4, "intermediate", "build_muscle", Some(30));
    assert!(short.iter().sum::<u32>() < none.iter().sum::<u32>());
}

// ── SessionEstimateTest, BodyPartsSplitTest, FrozenPresetTest, ExerciseLibraryTest ──

#[test]
fn deload_cuts_volume() {
    assert!(total_sets(&gen(&GenerationParams { deload: true, ..p(3) }, 8)) < total_sets(&gen(&p(3), 8)));
}

#[test]
fn the_generator_honours_a_skip_through_every_day_count_and_equipment_set() {
    let week = gen(&GenerationParams { skip_muscles: splits::LEGS.into_iter().collect(), ..p(4) }, 7);
    let picked = ids(&week);
    assert!(!picked.is_empty());
    assert!(picked.iter().all(|i| !splits::LEGS.contains(&def(i).muscle)));
    assert_eq!(week.iter().map(|d| d.key.as_str()).collect::<Vec<_>>(), ["push-a", "pull-a", "push-b", "pull-b"]);
}

#[test]
fn generation_with_freeze_only_ever_picks_frozen_movements() {
    for d in 3..=6 {
        for s in 0..10 { assert!(ids(&gen(&p(d), s)).iter().all(|i| library::DEVELOPER_FROZEN_IDS.contains(&i.as_str()))); }
    }
}

#[test]
fn frozen_generation_still_covers_every_muscle() {
    for d in 3..=6 { for seed in 1..=3 { assert_eq!(muscles(&gen(&p(d), seed)), all_muscles(), "{d}-day seed {seed}"); } }
}

#[test]
fn mwm989_combo_generates_full_days_with_no_starved_slots() {
    for d in 3..=6 {
        let template = splits::base(d);
        for (i, gd) in gen(&p(d), 5).iter().enumerate() {
            assert_eq!(gd.exercises.len(), template[i].targets.len(), "{} dropped a slot", gd.key);
        }
    }
}

// ── New: the owner's gear and the Kotlin seed ─────────────────────────────────

/// Every generated program, over day counts, goals, experience, deloads, session lengths and
/// seeds, asks only for loads the owner's gear can give: no exercise plan carries a weight (the
/// Kotlin generator names none; the target comes from the progression, through `gear`), and every
/// plan's unit is one the gear loads (dumbbells, the stack) or bodyweight, never a barbell's
/// `WEIGHT`.
#[test]
fn no_plan_names_a_load_the_owner_does_not_have() {
    let gear = Gear::default();
    let mut plans = 0;
    for d in 1..=7 {
        for goal in ["build_muscle", "get_stronger", "lose_weight"] {
            for experience in ["beginner", "intermediate", "advanced"] {
                for (deload, minutes) in [(false, None), (true, None), (false, Some(45))] {
                    for seed in 0..12 {
                        let params = GenerationParams { goal: goal.into(), experience: experience.into(), deload, session_minutes: minutes, ..p(d) };
                        for plan in to_day_plans(&generate(&params, &gear, &Preferences::default(), seed)).iter().flat_map(|d| &d.exercises) {
                            plans += 1;
                            match plan.unit {
                                ExerciseUnit::Dumbbell => assert!(gear.loads(ExerciseUnit::Dumbbell).is_some_and(|l| !l.is_empty()), "{}", plan.id),
                                ExerciseUnit::Plates => assert!(gear.next_up(ExerciseUnit::Plates, 0.0).is_some(), "{}", plan.id),
                                ExerciseUnit::Bodyweight => {}
                                ExerciseUnit::Weight => panic!("{} asks for a barbell load", plan.id),
                            }
                            let json = serde_json::to_value(plan).unwrap();
                            let keys: Vec<_> = json.as_object().unwrap().keys().collect();
                            assert!(keys.iter().all(|k| !k.contains("lb") && !k.contains("weight") && !k.contains("load")), "{keys:?}");
                        }
                    }
                }
            }
        }
    }
    assert!(plans > 10_000, "{plans}");
}

/// The owner's 20 lb pairs are light: the heavy slots of every program lean on the stack.
#[test]
fn the_owners_dumbbells_always_count_as_light() {
    assert!(Gear::default().heaviest_dumbbell().unwrap() < LIGHT_DB_LB);
}

/// The default four-day program, printed (`cargo test -p relay-gym prints_ -- --nocapture`).
#[test]
fn prints_the_default_four_day_program() {
    let days = to_day_plans(&gen(&p(4), 42));
    for d in &days {
        println!("{} ({}) · {} · ~{} min", d.default_name, d.word, d.subtitle, session::estimate_minutes(d, session::default_rest_seconds));
        for e in &d.exercises { println!("  {:<28} {} × {:<6} {:<10} {:?}", e.name, e.sets, e.reps, format!("{:?}", e.unit), e.muscle); }
    }
    assert_eq!(days.len(), 4);
}

// ── New: parity with the Kotlin generator ─────────────────────────────────────
//
// 2026-12-01: ProgramGenerator.kt and what it calls (ExerciseLibrary, VolumeModel, SplitTemplates,
// GoalProfiles, SessionEstimate, Types, BodyParts, and Program.kt's Equipment / ExerciseTag /
// ExercisePlan / DayPlan) were compiled with kotlin-compiler-embeddable 2.4.21 and run over the
// 840 configurations below: `GenerationParams(d, goal, experience, deload, sessionMinutes,
// frozenIds = DEVELOPER_FROZEN_IDS, dbMaxLb = 20.0, pinned, priorityMuscles, problemAreas)` with
// the MWM equipment, the likes, dislikes and recent picks below, and `seed`. Each line printed
// `"$d $seed $goal $exp $deload $mins | " + days.joinToString(" ; ") { key:libId/sets/reps,… }`.
// The Rust lines were identical. The 600 KB of output is held by its FNV-1a hash and three lines.

/// The same 840 configurations Kotlin's generator ran, in its order and format.
fn parity_lines() -> Vec<String> {
    let mut out = Vec::new();
    for d in 1..=7 {
        for seed in [0i64, 1, 42, -7, 123456789] {
            for goal in ["build_muscle", "get_stronger"] {
                for exp in ["beginner", "intermediate", "advanced"] {
                    for deload in [false, true] {
                        for mins in [None, Some(45)] {
                            let params = GenerationParams {
                                goal: goal.into(), experience: exp.into(), deload, session_minutes: mins,
                                pinned: if seed == 1 { BTreeSet::from(["db-fly".into(), "goblet-squat".into()]) } else { BTreeSet::new() },
                                priority_muscles: if seed == 42 { BTreeSet::from([MuscleGroup::Biceps]) } else { BTreeSet::new() },
                                problem_areas: if seed == -7 { vec![ProblemArea::LowerBack] } else { vec![] },
                                ..p(d)
                            };
                            let set = |b: bool, id: &str| if b { BTreeSet::from([id.to_string()]) } else { BTreeSet::new() };
                            let prefs = Preferences { liked: set(seed == 0, "db-curl"), disliked: set(seed == 123456789, "db-bench-press"), recent: set(seed == 0, "goblet-squat") };
                            let days = generate(&params, &Gear::default(), &prefs, seed);
                            let mins_s = mins.map_or("null".to_string(), |m| m.to_string());
                            let body = days.iter().map(|day| format!("{}:{}", day.key,
                                day.exercises.iter().map(|e| format!("{}/{}/{}", e.lib_id, e.sets, e.reps)).collect::<Vec<_>>().join(","))).collect::<Vec<_>>().join(" ; ");
                            out.push(format!("{d} {seed} {goal} {exp} {deload} {mins_s} | {body}"));
                        }
                    }
                }
            }
        }
    }
    out
}

fn fnv1a(bytes: &[u8]) -> u64 { bytes.iter().fold(0xcbf2_9ce4_8422_2325, |h, b| (h ^ *b as u64).wrapping_mul(0x0100_0000_01b3)) }

#[test]
fn every_pick_matches_the_kotlin_generator() {
    let lines = parity_lines();
    assert_eq!(lines.len(), 840);
    let kotlin = [
        "3 -7 build_muscle beginner false null | fb-a:goblet-squat/3/6-10,mwm-seated-bench-press/3/6-10,mwm-close-grip-pulldown/3/6-10,leg-curl/2/8-12,db-front-raise/2/12-15,db-curl/2/12-15,close-grip-db-press/2/12-15,plank/2/30-60s ; fb-b:leg-curl/3/8-12,mwm-seated-bench-press/3/6-10,mwm-close-grip-pulldown/3/6-10,leg-extension/2/8-12,db-walking-lunge/2/10/leg,db-rear-delt-fly/2/12-15,seated-calf-raise/2/12-15,mwm-high-pulley-crunch/2/12-15 ; fb-c:db-squat/2/6-10,mwm-wide-lat-pulldown/2/6-10,mwm-seated-bench-press/3/6-10,leg-curl/2/8-12,db-glute-bridge/2/8-12,db-overhead-press/2/12-15,db-concentration-curl/2/12-15,db-skull-crusher/2/12-15,standing-calf-raise/2/12-15",
        "4 42 build_muscle intermediate false null | upper-a:db-curl/3/12-15,mwm-seated-bench-press/3/6-10,mwm-wide-lat-pulldown/3/6-10,db-fly/2/8-12,db-lateral-raise/2/8-12,db-skull-crusher/2/12-15 ; lower-a:goblet-squat/3/6-10,db-romanian-deadlift/2/8-12,db-step-up/2/10/leg,db-glute-bridge/2/8-12,seated-calf-raise/2/12-15,lying-leg-raise/2/12-15 ; upper-b:mwm-seated-bicep-curl/4/8-12,db-row/3/6-10,db-bench-press/3/6-10,mwm-close-grip-pulldown/2/8-12,mwm-front-delt-raise/2/12-15,db-rear-delt-fly/2/12-15,db-overhead-tricep-ext/2/12-15 ; lower-b:db-stiff-leg-deadlift/3/6-10,db-reverse-lunge/2/10/leg,leg-curl/2/8-12,mwm-leg-kickback/2/8-12,standing-calf-raise/2/12-15,mwm-oblique-side-bend/2/12-15",
        "5 1 get_stronger advanced true 45 | push:db-bench-press/3/4-6,mwm-front-delt-raise/2/8-12,db-fly/2/8-12,mwm-tricep-pushdown/1/12-15,mwm-upright-row/1/8-12,db-overhead-tricep-ext/1/12-15 ; pull:mwm-wide-lat-pulldown/3/4-6,db-rear-delt-fly/1/12-15,mwm-straight-arm-pulldown/2/8-12,db-hammer-curl/2/8-12,db-row/2/6-8,mwm-standing-bicep-curl/1/12-15 ; legs:goblet-squat/3/4-6,db-romanian-deadlift/3/4-6,db-bulgarian-split-squat/2/8-10/leg,leg-curl/2/8-12,mwm-leg-kickback/2/8-12,standing-calf-raise/1/12-15,lying-leg-raise/1/12-15 ; upper:mwm-seated-bench-press/3/4-6,mwm-close-grip-pulldown/3/4-6,db-overhead-press/2/6-8,db-rear-delt-fly/1/12-15,db-concentration-curl/1/12-15,db-skull-crusher/1/12-15 ; lower:goblet-squat/3/4-6,db-stiff-leg-deadlift/3/4-6,mwm-outer-leg-kick/2/8-12,seated-calf-raise/1/12-15,mwm-high-pulley-crunch/1/12-15",
    ];
    for k in kotlin { assert!(lines.iter().any(|l| l == k), "no Rust line equals Kotlin's: {k}"); }
    assert_eq!(fnv1a((lines.join("\n") + "\n").as_bytes()), 0xd07e_aef0_e3f2_62ac);
}

/// New in Avex RS: a plan built with a cap holds no day longer than it, and without one it is
/// Kotlin's (the parity test above generates with none).
#[test]
fn a_capped_plan_has_no_day_longer_than_the_cap() {
    for days in 1..=7 {
        for seed in 1..=5 {
            for experience in ["beginner", "intermediate"] {
                // One or two full-body days a week have nothing to spare: a lift is a muscle's only one.
                let params = GenerationParams { max_lifts: Some(6), experience: experience.into(), ..p(days) };
                let (capped, full) = (gen(&params, seed), gen(&GenerationParams { max_lifts: None, ..params.clone() }, seed));
                if days > 2 { assert!(capped.iter().all(|d| d.exercises.len() <= 6), "{days} days, seed {seed}"); }
                assert_eq!(muscles(&capped), muscles(&full), "{days} days, seed {seed}: every muscle is still trained");
            }
        }
    }
    let week = gen(&GenerationParams { max_lifts: Some(6), experience: "beginner".into(), ..p(4) }, 1);
    assert_eq!(week.iter().map(|d| d.exercises.len()).collect::<Vec<_>>(), [6, 6, 6, 6]);
}

// ── New: the week made whole round a skip (`GenerationParams::adapt`) ──────────

/// With nothing left out the flag changes no pick: a plan rebuilt in Avex RS (which sets it) is
/// the plan it was, on every configuration the Kotlin parity run covers.
#[test]
fn adapt_changes_no_plan_that_skips_nothing() {
    for d in 1..=7 {
        for seed in [0i64, 1, 42, -7, 123456789] {
            for goal in ["build_muscle", "get_stronger"] {
                for exp in ["beginner", "intermediate", "advanced"] {
                    for (deload, mins, max) in [(false, None, None), (true, None, Some(6)), (false, Some(45), Some(6)), (false, None, Some(6))] {
                        let plain = GenerationParams { goal: goal.into(), experience: exp.into(), deload, session_minutes: mins, max_lifts: max, ..p(d) };
                        assert_eq!(gen(&GenerationParams { adapt: true, ..plain.clone() }, seed), gen(&plain, seed), "{d} {seed} {goal} {exp}");
                    }
                }
            }
        }
    }
}

/// Without the legs, on every day count, level, goal and seed: the hinge with the dumbbells and
/// the extension on the floor fill the lower-back slots (one of each from four days up), no
/// other leg lift comes in, the core is trained, and a deload or a short session keeps them.
#[test]
fn without_the_legs_the_generated_week_trains_the_lower_back_and_the_core() {
    for d in 1..=7 {
        for seed in 0..12 {
            for exp in ["beginner", "intermediate", "advanced"] {
                for (goal, deload, mins) in [("build_muscle", false, None), ("get_stronger", false, None), ("build_muscle", true, None), ("build_muscle", false, Some(30))] {
                    let params = GenerationParams {
                        skip_muscles: splits::LEGS.into_iter().collect(), adapt: true, max_lifts: Some(6),
                        goal: goal.into(), experience: exp.into(), deload, session_minutes: mins, ..p(d)
                    };
                    let week = gen(&params, seed);
                    let case = format!("{d} days seed {seed} {exp} {goal} deload {deload} {mins:?}");
                    let lower_back: Vec<&GeneratedExercise> = week.iter().flat_map(|x| &x.exercises).filter(|e| library::trains_lower_back(&e.lib_id)).collect();
                    let want: &[&str] = if d >= 4 { &["db-romanian-deadlift", "bw-superman"] } else { &["db-romanian-deadlift"] };
                    assert_eq!(lower_back.iter().map(|e| e.lib_id.as_str()).collect::<Vec<_>>(), want, "{case}");
                    for e in &lower_back {
                        let sets = if deload { 1..=2 } else { 2..=3 };
                        assert!(sets.contains(&e.sets), "{case}: {} x {}", e.lib_id, e.sets);
                        let reps = if goal == "get_stronger" && e.lib_id == "db-romanian-deadlift" { "8-12" } else { "12-15" };
                        assert_eq!(e.reps, reps, "{case}: {}", e.lib_id);
                    }
                    for id in ids(&week) { assert!(!params.leaves_out(def(&id)), "{case}: {id}"); }
                    assert!(ids(&week).iter().all(|i| !splits::LEGS.contains(&def(i).muscle) || library::trains_lower_back(i)), "{case}");
                    if mins.is_none() { assert!(muscles(&week).contains(&MuscleGroup::Core), "{case}"); }
                    for gd in &week {
                        let v: Vec<_> = gd.exercises.iter().map(|e| &e.lib_id).collect();
                        assert_eq!(v.len(), v.iter().collect::<BTreeSet<_>>().len(), "{case}: {}", gd.key);
                    }
                }
            }
        }
    }
    // A disliked hinge gives its place to its bodyweight stand-in; a flagged lower back gets none of it.
    let legs_out = GenerationParams { skip_muscles: splits::LEGS.into_iter().collect(), adapt: true, max_lifts: Some(6), ..p(4) };
    let prefs = Preferences { disliked: BTreeSet::from(["db-romanian-deadlift".to_string()]), ..Default::default() };
    let week = generate(&legs_out, &Gear::default(), &prefs, 3);
    assert_eq!(ids(&week).into_iter().filter(|i| library::trains_lower_back(i)).collect::<Vec<_>>(), ["bw-good-morning", "bw-superman"]);
    assert_eq!(day(&week, "pull-a").exercises.last().unwrap().reps, "15-20");
    let flagged = GenerationParams { problem_areas: vec![ProblemArea::LowerBack], ..legs_out.clone() };
    assert!(ids(&gen(&flagged, 3)).iter().all(|i| !library::trains_lower_back(i)));
    // Kotlin's week (the flag off) has none of this: the plan a store from before 2026-12-06 holds.
    let kotlin = gen(&GenerationParams { adapt: false, ..legs_out.clone() }, 3);
    assert!(ids(&kotlin).iter().all(|i| !library::trains_lower_back(i)) && !muscles(&kotlin).contains(&MuscleGroup::Core));
    // A pinned back isolation does not take the lower back's slot.
    let pinned = GenerationParams { pinned: BTreeSet::from(["db-pullover".to_string()]), ..legs_out };
    assert_eq!(ids(&gen(&pinned, 3)).into_iter().filter(|i| library::trains_lower_back(i)).count(), 2);
}

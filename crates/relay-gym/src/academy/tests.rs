use super::*;

/// The Kotlin ids, in `AcademyRegistry.lessons` order (Training, Practice, Coach, Cardio), counted
/// from the Kotlin sources: 18.
const KOTLIN_IDS: [&str; 18] = [
    "training.getting_stronger",
    "training.effort",
    "training.volume",
    "training.form",
    "training.recovery",
    "training.soreness",
    "training.protein",
    "training.swaps",
    "training.plateaus",
    "training.coming_back",
    "training.losing_weight",
    "training.body_parts",
    "coach.how_it_decides",
    "coach.readiness",
    "coach.blocks",
    "cardio.zone2",
    "cardio.intervals",
    "cardio.your_week",
];

/// Every `Figure(` block in the Kotlin content, in lesson order: 23 (19 drawings, 4 instruments).
const KOTLIN_FIGURES: [&str; 23] = [
    "fig.repeat_vs_random",
    "fig.slowing_gains",
    "ix.rir",
    "fig.cost_vs_stimulus",
    "ix.volume",
    "fig.counting_sets",
    "fig.range",
    "ix.warmup",
    "fig.rest_between_sets",
    "fig.twice_a_week",
    "fig.pain_check",
    "fig.repeated_bout",
    "ix.protein",
    "fig.cut_hold",
    "fig.one_change",
    "fig.trust",
    "fig.readiness_sum",
    "fig.hrv_noise",
    "fig.volume_vs_weight",
    "fig.goals_in_turn",
    "fig.talk_test",
    "fig.base_building",
    "fig.interference",
];

#[test]
fn the_lessons_are_the_kotlin_eighteen_and_three_for_the_gear() {
    let ids: Vec<&str> = LESSONS.iter().map(|l| l.id).collect();
    assert_eq!(&ids[..18], &KOTLIN_IDS);
    assert_eq!(&ids[18..], &[GEAR_LIGHT, GEAR_FIXED, GEAR_BUY]);
    let mut uniq = ids.clone();
    uniq.sort();
    uniq.dedup();
    assert_eq!(uniq.len(), 21);
    let count = |t| by_track(t).count();
    assert_eq!((count(Track::Training), count(Track::Coach), count(Track::Cardio), count(Track::Gear)), (12, 3, 3, 3));
    assert_eq!(course().len(), 7);
    assert!(course().iter().all(|l| l.track == Track::Training));
}

#[test]
fn the_figures_are_the_kotlin_twenty_three() {
    let keys: Vec<&str> = LESSONS.iter().flat_map(|l| l.figures()).collect();
    assert_eq!(keys, KOTLIN_FIGURES);
}

#[test]
fn every_kotlin_lesson_keeps_its_block_counts() {
    // Blocks per lesson as the Kotlin content holds them (headings, paragraphs, bullets, callout,
    // example and figures together), and the sources.
    let blocks: Vec<usize> = LESSONS[..18].iter().map(|l| l.blocks.len()).collect();
    assert_eq!(blocks, [13, 13, 14, 12, 14, 11, 12, 12, 12, 11, 10, 11, 12, 11, 12, 12, 9, 15]);
    let sources: Vec<usize> = LESSONS[..18].iter().map(|l| l.sources.len()).collect();
    assert_eq!(sources, [0, 4, 3, 0, 4, 0, 4, 2, 0, 2, 2, 2, 0, 2, 2, 1, 2, 2]);
    // One callout per lesson at most, and every lesson ends on one, as Kotlin's do.
    for l in &LESSONS {
        assert_eq!(l.blocks.iter().filter(|b| matches!(b, Block::Callout(_))).count(), 1, "{}", l.id);
        assert!(matches!(l.blocks.last(), Some(Block::Callout(_))), "{}", l.id);
    }
}

#[test]
fn copy_keeps_the_house_voice() {
    let r = Rules::default();
    for l in &LESSONS {
        let mut all = vec![l.title.to_string(), r.text(l.summary)];
        for b in l.blocks {
            match b {
                Block::H(t) | Block::P(t) | Block::Callout(t) => all.push(r.text(t)),
                Block::Bullets(items) => all.extend(items.iter().map(|i| r.text(i))),
                Block::Figure(_, c) => all.push(r.text(c)),
                Block::Example { label, fallback, .. } => all.extend([label.to_string(), fallback.to_string()]),
            }
        }
        for s in all {
            assert!(!s.contains('!') && !s.contains('\u{2014}') && !s.contains('{'), "{}: {s}", l.id);
            assert!(!s.contains(" kg") && !s.contains("per kg"), "{}: kilograms in {s}", l.id);
        }
    }
}

#[test]
fn retired_ids_open_the_lesson_that_absorbed_them() {
    assert_eq!(lesson("coach.readiness_built_from").map(|l| l.id), Some("coach.readiness"));
    assert_eq!(lesson("fundamentals.how_the_coach_works").map(|l| l.id), Some("coach.how_it_decides"));
    assert_eq!(lesson("engine.what_zone2_is").map(|l| l.id), Some("cardio.zone2"));
    assert!(ALIASES.iter().all(|(_, to)| lesson(to).is_some()));
    assert!(lesson("nope").is_none());
}

fn ev(id: &str, kind: EventKind) -> Event {
    Event { lesson_id: id.into(), kind: kind.code().into(), at_ms: 1 }
}

#[test]
fn opened_and_finished_fold_from_the_ledger_and_old_ids_count() {
    let e = vec![
        ev("training.getting_stronger", EventKind::Completed),
        ev("fundamentals.sets_reps_rpe", EventKind::Opened),
        ev("training.effort", EventKind::Unlocked),
        ev("gone.forever", EventKind::Completed),
    ];
    assert_eq!(state_of("training.getting_stronger", &e), State { opened: true, finished: true });
    assert_eq!(state_of("training.effort", &e), State { opened: true, finished: false });
    assert_eq!(state_of("training.volume", &e), State::default());
    assert_eq!(track_progress(Track::Training, &e), (1, 12));
    assert_eq!(track_progress(Track::Gear, &e), (0, 3));
}

#[test]
fn the_course_picks_up_at_the_first_lesson_not_finished() {
    assert_eq!(next_course(&[]).map(|(i, l)| (i, l.id)), Some((0, "training.getting_stronger")));
    let e: Vec<Event> = course()[..3].iter().map(|l| ev(l.id, EventKind::Completed)).collect();
    assert_eq!(next_course(&e).map(|(i, l)| (i, l.id)), Some((3, "training.form")));
    // Opened is not finished.
    let mut e2 = e.clone();
    e2.push(ev("training.form", EventKind::Opened));
    assert_eq!(next_course(&e2).map(|(i, _)| i), Some(3));
    let all: Vec<Event> = course().iter().map(|l| ev(l.id, EventKind::Completed)).collect();
    assert!(next_course(&all).is_none());
}

#[test]
fn for_you_follows_the_coachs_recent_changes() {
    let day = 24 * 60 * 60 * 1000;
    let now = 100 * day;
    let ch = |kind, lesson_id, status, at| ChangeRef { kind, lesson_id, status, at_ms: at };
    let changes = vec![
        ch("volume_up", None, "applied", now - 3 * day),
        ch("band_up", None, "applied", now - day),
        // An imported Kotlin row with its own (retired) id.
        ch("deload", Some("programming.deloads_are_earned"), "applied", now - 2 * day),
        // Undone, and too old: neither counts.
        ch("swap", None, "reverted", now - day),
        ch("rep_shift", None, "applied", now - 30 * day),
        // The same lesson twice: once.
        ch("tempo", None, "applied", now - 4 * day),
        ch("gear_advice", None, "proposed", now - 5 * day),
    ];
    let f = for_you(&changes, &[], now);
    let ids: Vec<&str> = f.iter().map(|x| x.lesson.id).collect();
    assert_eq!(ids, [GEAR_FIXED, "coach.blocks", "training.volume", GEAR_BUY]);
    assert_eq!(f[0].reason, "The coach widened a range");
    // A lesson finished drops out.
    let f = for_you(&changes, &[ev(GEAR_FIXED, EventKind::Completed)], now);
    assert_eq!(f[0].lesson.id, "coach.blocks");
    assert!(for_you(&[], &[], now).is_empty());
}

#[test]
fn every_kind_the_pass_writes_has_a_lesson() {
    for k in ["swap", "rep_shift", "volume_up", "volume_down", "band_up", "harder_variant", "tempo", "deload", "revert", "gear_advice"] {
        assert!(lesson_for_change(k).and_then(lesson).is_some(), "{k}");
    }
}

fn gear_text(r: &Rules) -> String {
    let mut s = String::new();
    for l in &LESSONS[18..] {
        s.push_str(&r.text(l.summary));
        s.push('\n');
        for b in l.blocks {
            match b {
                Block::H(t) | Block::P(t) | Block::Callout(t) => s.push_str(&r.text(t)),
                Block::Bullets(items) => items.iter().for_each(|i| s.push_str(&r.text(i))),
                _ => {}
            }
            s.push('\n');
        }
    }
    s
}

#[test]
fn the_gear_lessons_say_the_thresholds_in_force() {
    let r = Rules::default();
    let t = gear_text(&r);
    assert!(t.contains("Twenty pounds is enough"), "{t}");
    assert!(t.contains("8 to 12 reps, then 12 to 15, then 15 to 20"));
    assert!(t.contains("Past about 20 reps a set ends"));
    assert!(t.contains("could have gone to 20 reps or more, two workouts in a row"));
    assert!(t.contains("would get 8 reps or more with it"));
    assert!(t.contains("fewer than 6 reps"));
    assert!(t.contains("When 3 lifts have run out of room"));
    assert!(t.contains("quiet for 8 weeks"));
    assert!(t.contains("RPE 8 or under, 2 or more left"));
    assert!(t.contains("the lift's card says 3 second lowering"));
    assert!(t.contains("watched for 14 days"));
    // RS_SPEC 2's own example: twenty to failure at 20 lb predicts about 3 at 30 and 10 at 25.
    assert!(t.contains("Twenty reps to failure at 20 lb predicts about 3 reps at 30 lb and about 10 at 25 lb, so it says 25s, not 30s."), "{t}");
}

#[test]
fn a_threshold_that_changes_changes_the_lesson() {
    let mut r = Rules::default();
    r.gear.outgrown_reps = 25;
    r.gear.outgrown_workouts = 3;
    r.gear.usable_reps = 10;
    r.gear.between_sizes_reps = 5;
    r.gear.advice_min_lifts = 4;
    r.gear.advice_quiet_weeks = 6;
    r.gear.bands = vec![crate::progression::RepRange { min: 6, max: 10 }, crate::progression::RepRange { min: 10, max: 16 }, crate::progression::RepRange { min: 16, max: 25 }];
    r.gear.tempo_cue = "4 second lowering".into();
    r.adapt.rpe_easy_max = 7.5;
    r.heaviest_lb = 25.0;
    let t = gear_text(&r);
    assert!(t.contains("Twenty-five pounds is enough"), "{t}");
    assert!(t.contains("6 to 10 reps, then 10 to 16, then 16 to 25"));
    assert!(t.contains("Past about 25 reps a set ends"));
    assert!(t.contains("could have gone to 25 reps or more, three workouts in a row"));
    assert!(t.contains("would get 10 reps or more with it"));
    assert!(t.contains("fewer than 5 reps"));
    assert!(t.contains("When 4 lifts have run out of room"));
    assert!(t.contains("quiet for 6 weeks"));
    assert!(t.contains("RPE 7.5 or under, 2.5 or more left"));
    assert!(t.contains("says 4 second lowering"));
    // The worked example follows the new line too: 25 to failure at 25 lb, then 30 and 35.
    let ex = r.text("{size_example}");
    assert_eq!(ex, format!(
        "Twenty-five reps to failure at 25 lb predicts about {} reps at 35 lb and about {} at 30 lb, so it says 30s, not 35s.",
        predicted_reps(25.0, 25, 35.0),
        predicted_reps(25.0, 25, 30.0)
    ));
    // None of the old rule numbers is left standing.
    for old in ["Past about 20", "8 to 12", "two workouts", "quiet for 8", "RPE 8 or under", "When 3 lifts"] {
        assert!(!t.contains(old), "{old} still in the lesson");
    }
}

#[test]
fn unknown_tokens_and_braces_pass_through() {
    let r = Rules::default();
    assert_eq!(r.text("a {nope} b"), "a {nope} b");
    assert_eq!(r.text("plain"), "plain");
    assert_eq!(r.text("{outgrown}{outgrown}"), "2020");
}

#[test]
fn reading_time_follows_kotlin() {
    // "How you get stronger": Kotlin's own count rounds to 2 minutes.
    let l = lesson("training.getting_stronger").unwrap();
    assert_eq!(l.minutes(), 2);
    assert!(LESSONS.iter().all(|l| (1..=6).contains(&l.minutes())));
}

#[test]
fn track_neighbours() {
    assert_eq!(next_in_track(GEAR_LIGHT).map(|l| l.id), Some(GEAR_FIXED));
    assert_eq!(previous_in_track(GEAR_LIGHT), None);
    assert_eq!(previous_in_track(GEAR_BUY).map(|l| l.id), Some(GEAR_FIXED));
    assert_eq!(next_in_track(GEAR_BUY), None);
    assert_eq!(place("training.form"), Some((4, 12)));
}

use super::*;
use crate::gear::Gear;

fn params(n: i32) -> GenerationParams { GenerationParams { premade: true, adapt: true, max_lifts: Some(6), experience: "beginner".into(), ..GenerationParams::new(n) } }
fn plan(n: i32) -> Vec<GeneratedDay> { week(&params(n), &Preferences::default()) }

fn line(f: &Figures) -> String {
    let m = |m: M| { let x = f.of(m); format!("{}/{:.1}/{}", x.direct, x.counted, x.days) };
    format!("{} | hpush {} vpush {} hpull {} vpull {} | min/sets/lifts {:?} | weak {} order {}",
        M::ALL.iter().map(|x| format!("{} {}", x.code(), m(*x))).collect::<Vec<_>>().join(", "),
        f.horizontal_push, f.vertical_push, f.horizontal_pull, f.vertical_pull, f.days, f.weak_openers, f.out_of_order)
}

/// `cargo test -p relay-gym plans::tests::print -- --ignored --nocapture`: the figures of every
/// fixed week, and how a thousand of Kotlin's drawn weeks do on the same rules.
#[test]
#[ignore = "prints the figures"]
fn print_the_figures() {
    for n in 1..=7 {
        println!("fixed {n}: {}", line(&figures(&plan(n))));
        let mut bad = std::collections::BTreeMap::<&str, u32>::new();
        let mut worst = 0u32;
        for seed in 0..1000 {
            let old = generator::generate(&GenerationParams { premade: false, ..params(n) }, &Gear::default(), &Preferences::default(), seed);
            let f = figures(&old);
            let mut say = |k, b: bool| *bad.entry(k).or_default() += u32::from(b);
            say("no horizontal pull at all", f.horizontal_pull == 0);
            say("rows under half the presses", f.horizontal_pull * 2 < f.horizontal_push);
            say("more pressing than pulling", f.pull() < f.push());
            say("a day opens on a one-joint lift", f.weak_openers > 0);
            say("a compound lift after its muscle's one-joint lift", f.out_of_order > 0);
            say("chest or quads under 6 direct sets", f.of(M::Chest).direct < 6 || f.of(M::Quads).direct < 6);
            say("no loadable squat or leg extension", !old.iter().flat_map(|d| &d.exercises).any(|e| ["leg-extension", "db-squat", "goblet-squat"].contains(&e.lib_id.as_str())));
            worst = worst.max(f.days.iter().map(|d| d.0).max().unwrap_or(0));
        }
        println!("drawn {n} (of 1000): {bad:?}, longest day {worst} min");
        println!("drawn {n}, seed 1: {}", line(&figures(&generator::generate(&GenerationParams { premade: false, ..params(n) }, &Gear::default(), &Preferences::default(), 1))));
    }
}

#[test]
fn every_week_is_balanced_ordered_and_short_enough() {
    for n in 1..=7 {
        let days = plan(n);
        assert_eq!(days.len(), n as usize);
        let f = figures(&days);
        assert!(f.horizontal_pull >= f.horizontal_push, "{n} days: rows {} against presses {}", f.horizontal_pull, f.horizontal_push);
        assert!(f.pull() > f.push(), "{n} days: pulls {} against presses {}", f.pull(), f.push());
        assert_eq!(f.weak_openers, usize::from(n == 7), "{n} days: only the easy seventh day opens on a one-joint lift");
        assert_eq!(f.out_of_order, 0, "{n} days");
        for d in &days {
            let ids: BTreeSet<_> = d.exercises.iter().map(|e| &e.lib_id).collect();
            assert_eq!(ids.len(), d.exercises.len(), "{n} days, {}: a lift twice", d.key);
        }
        if n >= 3 { assert!(days.iter().all(|d| d.exercises.len() <= 6), "{n} days"); }
        for (m, _, _) in &f.days { assert!(*m <= if n <= 2 { 65 } else { 50 }, "{n} days: {:?}", f.days); }
        for m in [M::Chest, M::Back, M::Quads, M::Hamstrings] {
            let w = f.of(m);
            if n >= 2 { assert!(w.days >= 2, "{n} days: {m:?} on {} day", w.days); }
            if n >= 3 { assert!(w.direct >= 6 && w.direct <= 16, "{n} days: {m:?} {} sets", w.direct); }
            if n >= 4 { assert!(w.direct >= 8, "{n} days: {m:?} {} sets", w.direct); }
        }
        for m in M::ALL { if n >= 2 { assert!(f.of(m).counted >= 3.0, "{n} days: {m:?} {}", f.of(m).counted); } }
    }
}

#[test]
fn the_days_are_the_ones_the_app_always_had() {
    for n in 1..=7 {
        let keys = |d: &[GeneratedDay]| d.iter().map(|d| (d.key.clone(), d.name.clone())).collect::<Vec<_>>();
        let old = generator::generate(&GenerationParams { premade: false, ..params(n) }, &Gear::default(), &Preferences::default(), 1);
        assert_eq!(keys(&plan(n)), keys(&old));
        assert_eq!(weekdays(n as usize).iter().filter(|d| **d).count(), n as usize);
    }
    assert_eq!(weekdays(DEFAULT_DAYS as usize), DEFAULT_WEEK);
}

#[test]
fn every_lift_is_in_the_library_and_suits_a_first_year() {
    for n in 1..=7 {
        for skip in [vec![], splits::LEGS.to_vec(), splits::UPPER.to_vec()] {
            let p = GenerationParams { skip_muscles: skip.into_iter().collect(), ..params(n) };
            for d in week(&p, &Preferences::default()) {
                assert!(d.exercises.len() >= 3, "{n} {}", d.key);
                for e in &d.exercises {
                    let def = library::by_id(&e.lib_id).unwrap_or_else(|| panic!("{}", e.lib_id));
                    assert_ne!(def.difficulty, library::Difficulty::Advanced);
                    assert!((1..=5).contains(&e.sets));
                    assert!(crate::progression::RepRange::parse(&e.reps).is_some(), "{} {}", e.lib_id, e.reps);
                    assert!(!p.leaves_out(def), "{n} {} {}", d.key, e.lib_id);
                }
            }
        }
    }
}

#[test]
fn a_part_left_out_goes_and_the_trunk_stays() {
    let p = GenerationParams { skip_muscles: splits::LEGS.into_iter().collect(), ..params(4) };
    let w = week(&p, &Preferences::default());
    assert_eq!(w.iter().map(|d| d.key.as_str()).collect::<Vec<_>>(), ["push-a", "pull-a", "push-b", "pull-b"]);
    let ids: Vec<&str> = w.iter().flat_map(|d| d.exercises.iter().map(|e| e.lib_id.as_str())).collect();
    assert!(ids.contains(&HINGE) && ids.contains(&SUPERMAN), "the lower back stays: {ids:?}");
    let f = figures(&w);
    assert!(f.of(M::Core).days >= 2 && f.horizontal_pull >= f.horizontal_push);
    let arms = GenerationParams { skip_muscles: BTreeSet::from([M::Biceps, M::Triceps]), ..params(4) };
    let w = week(&arms, &Preferences::default());
    assert!(w.iter().all(|d| d.exercises.len() >= 5));
    assert_eq!(figures(&w).of(M::Biceps).direct, 0);
}

#[test]
fn a_hidden_lift_gets_a_stand_in_for_the_same_muscle() {
    let prefs = Preferences { disliked: BTreeSet::from([LOW_ROW.to_string(), LUNGE.to_string()]), ..Default::default() };
    let w = week(&params(4), &prefs);
    let ids: Vec<&str> = w.iter().flat_map(|d| d.exercises.iter().map(|e| e.lib_id.as_str())).collect();
    assert!(!ids.contains(&LOW_ROW) && !ids.contains(&LUNGE));
    assert_eq!(w.iter().map(|d| d.exercises.len()).collect::<Vec<_>>(), plan(4).iter().map(|d| d.exercises.len()).collect::<Vec<_>>());
    let muscles = |w: &[GeneratedDay]| w.iter().flat_map(|d| d.exercises.iter().map(|e| library::by_id(&e.lib_id).unwrap().muscle)).collect::<Vec<_>>();
    assert_eq!(muscles(&w), muscles(&plan(4)));
}

#[test]
fn a_session_length_and_a_lighter_week_cut_the_right_things() {
    for minutes in [30, 45] {
        for d in week(&GenerationParams { session_minutes: Some(minutes), ..params(4) }, &Preferences::default()) {
            let m = figures(std::slice::from_ref(&d)).days[0].0;
            assert!(m <= minutes as u32, "{}: {m}", d.key);
            assert!(d.exercises.len() >= 3);
        }
    }
    let (full, light) = (plan(4), week(&GenerationParams { deload: true, ..params(4) }, &Preferences::default()));
    let sets = |w: &[GeneratedDay]| w.iter().flat_map(|d| &d.exercises).map(|e| e.sets).sum::<u32>();
    assert!((0.45..=0.65).contains(&(sets(&light) as f64 / sets(&full) as f64)));
}

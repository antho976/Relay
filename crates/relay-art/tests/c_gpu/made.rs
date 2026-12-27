//! The made-up scenes of tests/c_render, which are odd but can be: by the card, small and of few samples. The Rust goes first.
use crate::{parts, scenes};
use crate::c::Mem;
use crate::parts::Luck;
use rust::render::{eye::Eye, gpu::Job, scene::{Catch, Thing}, shoot::Shot, volume::Air};
use std::sync::atomic::Ordering::Relaxed;

pub fn made_up(from: u64, to: u64) {
    let (mut said, before) = (std::collections::BTreeMap::<String, usize>::new(), crate::both::DRAWN.load(Relaxed));
    for seed in from..to {
        let mut r = Luck(1000 + seed);
        let grain: Vec<_> = (0..2).map(|_| parts::some_grain(&mut r)).collect();
        let moving = seed % 3 == 1;
        let n = 1 + r.of(9);
        let s = scenes::set(&mut r, n, moving, &grain);
        let many = if moving { [3, 5, 9][r.of(3)] } else { 1 };
        let moments: Vec<Vec<Thing>> = (0..many).map(|k| s.things(k, many)).collect();
        let moments: Vec<&[Thing]> = moments.iter().map(|m| &m[..]).collect();
        let lights: Vec<_> = (0..r.of(5)).map(|_| parts::some_light(&mut r).0).collect();
        let mut mem = Mem::new();
        let world = parts::some_world(&mut r, &mut *mem).0.into();
        let catch = r.odd(2).then(|| Catch { z: r.by(-0.8, 0.1), color: 0.3 });
        let eye: Eye = scenes::some_eye(&mut r);
        let rules = scenes::some_rules(&mut r);
        let shot = Shot { size: [8 + r.of(60) as u32, 8 + r.of(40) as u32], samples: [3, 8, 16][r.of(3)], noise: [0., 0.02, 0.2][r.of(3)], until: None, seed: seed as u32, rules, exposure: r.by(0.5, 2.), clean: r.of(4) > 0 };
        *crate::both::NOW.lock().unwrap() = format!("made up {seed}");
        let job = Job { moments: &moments, least: [0., 0.01][r.of(2)], air: &Air::new(None, Vec::new(), 1.), hair: None, sky: None, glows: None, lights: &lights, world: &world, catch, eye: &eye, shot: &shot, pool: (seed % 2 == 0).then_some(([0., 0., 0.5], 1.6)), glow: true, motes: &[], relief: (seed % 4 == 0).then_some([0.5, 4.]), most: None, pieces: 1. };
        // OFTEN=<n>: each so many times by each of them, to see whether one gives itself the same.
        if let Ok(n) = std::env::var("OFTEN") { crate::both::often(&format!("made up {seed}"), &job, n.parse().unwrap()); continue }
        // Both said the same, or it would have stopped there: `film` sees to it.
        if let Err(e) = crate::both::film(&job) { assert!(!e.contains("answer"), "made up {seed}: {e}"); *said.entry(e).or_default() += 1 }
    }
    println!("{} made-up scenes drawn by both cards alike; not for the card, in the same words: {said:?}", crate::both::DRAWN.load(Relaxed) - before - said.values().sum::<usize>());
}

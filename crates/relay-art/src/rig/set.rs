//! A whole set of clips for a character that is moved by a player, in one call (`f.locomotion()`):
//! standing, walks and runs every way in step with each other, starts, stops, turns and a jump, and
//! where each lies in a blend space.

use crate::recipe::{Act, ClipRecipe, NoSpan, Span, Walk};
use crate::rig::acting::{Play, What};
use serde::Serialize;

/// What a set is to have.
#[derive(Debug, Clone, PartialEq)]
pub struct Ask {
    /// Before each clip's name.
    pub name: String,
    pub walk: f64,
    pub run: Option<f64>,
    pub ways: u32,
    pub starts: bool,
    pub turns: bool,
    pub jump: bool,
    pub style: Option<String>,
    pub stance: Option<String>,
    /// The body goes on its own way in them, its root with it.
    pub root: bool,
    pub seed: u64,
}

/// One clip in a blend space: how fast, and which way.
#[derive(Debug, Clone, PartialEq, Serialize, serde::Deserialize)]
pub struct Sample {
    pub clip: String,
    /// Metres a second.
    pub speed: f64,
    /// Degrees to its right, as Unreal has it: from -180 to 180.
    pub direction: f64,
}

const WAYS: [(&str, f64); 8] = [("F", 0.), ("FL", 45.), ("L", 90.), ("BL", 135.), ("B", 180.), ("BR", -135.), ("R", -90.), ("FR", -45.)];

/// People go slower sideways, and slower still back.
pub fn pace(way: f64, run: bool) -> f64 {
    let a = way.abs();
    if run { if a < 60. { 0.92 } else if a < 100. { 0.8 } else { 0.68 } } else if a < 60. { 1. } else if a < 100. { 0.9 } else { 0.85 }
}

pub fn clips(ask: &Ask, span: &Span) -> (Vec<ClipRecipe>, Vec<Sample>) {
    let mut out: Vec<ClipRecipe> = Vec::new();
    let mut at = Vec::new();
    let name = |n: &str| format!("{}{n}", ask.name);
    let mut add = |n: String, looped: bool, acts: Vec<Act>| out.push(ClipRecipe { name: n, seconds: None, fps: 30., looped, acts: acts.into_iter().map(|a| (a, NoSpan(span.clone()))).collect(), span: span.clone() });
    let idle = name("Idle");
    let play = |what, seconds: Option<f64>, kind: &str| Act::Play(Box::new(Play { what, kind: kind.into(), seconds, stance: ask.stance.clone(), style: ask.style.clone(), seed: ask.seed, ..Play::default() }));
    add(idle.clone(), true, vec![play(What::Idle, Some(6.), "")]);
    at.push(Sample { clip: idle.clone(), speed: 0., direction: 0. });
    let go = |speed: f64, way: f64| Walk { way, style: ask.style.clone(), stance: ask.stance.clone(), ..Walk::at(speed) };
    let ways = |n: u32| WAYS.iter().enumerate().filter(move |(i, _)| match n { 8 => true, 4 => i % 2 == 0, _ => *i == 0 }).map(|w| *w.1);
    let own = |w: Walk| if ask.root { vec![Act::Walk(Box::new(Walk { travel: true, ..w })), Act::RootMotion { turn: false }] } else { vec![Act::Walk(Box::new(w))] };
    for (gait, speed) in [("Walk", Some(ask.walk)), ("Run", ask.run)] {
        let Some(speed) = speed else { continue };
        for (n, way) in ways(ask.ways) {
            let (clip, speed) = (name(&if n == "F" { gait.to_string() } else { format!("{gait}_{n}") }), speed * if n == "F" { 1. } else { pace(way, gait == "Run") });
            add(clip.clone(), true, own(go(speed, way)));
            at.push(Sample { clip: clip.clone(), speed: (speed * 100.).round() / 100., direction: if way == 180. { 180. } else { 0. - way } });
            // Straight back is at both ends of the way round.
            if way == 180. { at.push(Sample { clip, speed: (speed * 100.).round() / 100., direction: -180. }) }
        }
        if ask.starts {
            let stand = || Some(idle.clone());
            add(name(&format!("{gait}_Start")), false, vec![Act::Walk(Box::new(Walk { cycles: if gait == "Run" { 2 } else { 1 }, travel: true, start: stand(), ..go(speed, 0.) })), Act::RootMotion { turn: false }]);
            add(name(&format!("{gait}_Stop")), false, vec![Act::Walk(Box::new(Walk { cycles: if gait == "Run" { 2 } else { 1 }, travel: true, stop: stand(), ..go(speed, 0.) })), Act::RootMotion { turn: false }]);
        }
    }
    if ask.turns {
        for (n, by) in [("Turn_L90", 90.), ("Turn_R90", -90.), ("Turn_L180", 180.), ("Turn_R180", -180.)] {
            add(name(n), false, vec![Act::Turn { by, stand: idle.clone() }, Act::RootMotion { turn: true }]);
        }
    }
    if ask.jump {
        for (n, part, looped) in [("Jump_Start", "start", false), ("Jump_Loop", "loop", true), ("Jump_Land", "land", false)] {
            add(name(n), looped, vec![play(What::Jump, None, part)]);
        }
    }
    (out, at)
}

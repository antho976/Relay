//! What a body does in a clip in C (`c/act`) beside `src/rig`: bit for bit.

#[path = "c_mesh/both.rs"]
mod mesh;
#[path = "c_rig/both.rs"]
mod rig;
#[path = "c_motion/both.rs"]
#[allow(dead_code)]
mod motion;
#[path = "c_act/both.rs"]
mod both;

use motion::{bodies, Rng};

pub fn times(n: usize) -> usize { std::env::var("TIMES").map_or(n, |t| t.parse().unwrap()) }

#[test]
fn grips() { let (mut r, mut said) = (Rng(21), Default::default()); for (what, f) in bodies() { println!("{what}: {}", both::grips(what, f, &mut r, times(40), &mut said)) } println!("{said:?}") }
#[test]
fn holds() { let (mut r, mut said) = (Rng(22), Default::default()); for (what, f) in bodies() { println!("{what}: {}", both::holds(what, f, &mut r, times(20), &mut said)) } println!("{said:?}") }
#[test]
fn wholes() { let (mut r, mut said) = (Rng(23), Default::default()); for (what, f) in bodies() { println!("{what}: {}", both::wholes(what, f, &mut r, times(20), &mut said)) } println!("{said:?}") }
#[test]
fn grabs() { let (mut r, mut said) = (Rng(24), Default::default()); for (what, f) in bodies() { println!("{what}: {}", both::grabs(what, f, &mut r, times(20), &mut said)) } println!("{said:?}") }
#[test]
fn works() { let (mut r, mut said) = (Rng(25), Default::default()); for (what, f) in bodies() { println!("{what}: {}", both::works(what, f, &mut r, times(30), &mut said)) } println!("{said:?}") }
#[test]
fn plays() { let (mut r, mut said) = (Rng(26), Default::default()); for (what, f) in bodies() { if std::env::var("BEASTS").is_ok_and(|b| (b == "1") != relay_art::rig::acting::beast::is(f)) { continue } println!("{what}: {}", both::plays(what, f, &mut r, times(40), &mut said)) } println!("{said:?}") }
#[test]
fn goes() { let (mut r, mut said) = (Rng(27), Default::default()); for (what, f) in bodies() { println!("{what}: {}", both::goes(what, f, &mut r, times(20), &mut said)) } println!("{said:?}") }
#[test]
fn roams() { let (mut r, mut said) = (Rng(28), Default::default()); for (what, f) in bodies() { if std::env::var("ONLY").is_ok_and(|o| !what.contains(&o)) { continue } println!("{what}: {}", both::roams(what, f, &mut r, times(30), &mut said)) } println!("{said:?}") }
#[test]
fn clips() { let (mut r, mut said) = (Rng(29), Default::default()); for (what, f) in bodies() { if std::env::var("ONLY").is_ok_and(|o| !what.contains(&o)) { continue } let n = both::clips(what, f, &mut r, times(40), &mut said); println!("{what}: {n}") } println!("{said:?}\nthe Rust {:?} us, the C {:?}", both::TOOK.0, both::TOOK.1) }
#[test]
fn asked() { let (mut said, mut n) = (Default::default(), 0); for f in std::env::var("ASKED").unwrap_or("acting.star,robots.star,flesh.star,physics.star,saint.star".into()).split(',') { let x = both::asked(f, &mut said); println!("{f}: {} made, {} not", x.0, x.1); n += x.0 } println!("{said:?}\nthe Rust {:?} us, the C {:?}", both::TOOK.0, both::TOOK.1); assert!(n > 10) }
#[test]
fn sets() { let n = both::sets(&mut Rng(30), times(400)); println!("{n} clips of sets"); assert!(n > 100) }

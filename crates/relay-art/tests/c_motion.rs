//! Movement in C (`c/motion`) beside `src/rig`: bit for bit.

#[path = "c_mesh/both.rs"]
mod mesh;
#[path = "c_rig/both.rs"]
mod rig;
#[path = "c_motion/both.rs"]
mod both;

use both::{bodies, Rng};


#[test]
fn keys_and_words() { let r = &mut Rng(1); println!("{}", both::keyed(r, 4000) + both::manners(r) + both::hand_words(r)) }
#[test]
fn recordings() { println!("{}", both::recordings(&mut Rng(2))) }
#[test]
fn lames() { println!("{}", both::slips(&mut Rng(3), 200)) }
#[test]
fn limbs_and_hands() {
    let (mut n, mut r) = (0, Rng(4));
    for (what, f) in bodies() { n += both::limbs(what, f, &mut r) + both::hands(what, f, &mut r) }
    println!("{n}");
}

#[test]
fn walks() {
    let mut r = Rng(5);
    let times = std::env::var("TIMES").map_or(24, |t| t.parse().unwrap());
    for (what, f) in bodies() { println!("{what}: walks, refused, frames {:?}", both::walks(what, f, &mut r, times)) }
}

#[test]
fn walks_on_guard() {
    let (mut r, mut all) = (Rng(15), [0; 3]);
    for (what, f) in bodies().iter().filter(|b| b.1.joint("forefoot_l").is_some()) { let n = both::on_guard(what, f, &mut r, 12); println!("{what}: walks, refused, frames {n:?}"); (0..3).for_each(|k| all[k] += n[k]) }
    assert!(all[0] > 0, "none of them walked");
}

#[test]
fn grounds() { println!("{}", both::grounds(&bodies()[0].1, &mut Rng(6), 150)) }
#[test]
fn feet() { let mut r = Rng(7); for (what, f) in bodies() { println!("{what}: {}", both::feet(what, f, &mut r, 6)) } }

#[test]
fn turns() {
    let mut r = Rng(8);
    let times = std::env::var("TIMES").map_or(20, |t| t.parse().unwrap());
    for (what, f) in bodies() { println!("{what}: turns, refused, frames {:?}", both::turns(what, f, &mut r, times)) }
}

#[test]
fn loose() { let mut r = Rng(9); for (what, f) in bodies() { println!("{what}: {}", both::loose(what, f, &mut r, 40)) } }

#[test]
fn dice() { println!("{}", both::dice(&mut Rng(10))) }
#[test]
fn polish() { let mut r = Rng(11); for (what, f) in bodies() { println!("{what}: done, refused, frames {:?}", both::polishes(what, f, &mut r, 48)) } }
#[test]
fn touch() { let mut r = Rng(12); for (what, f) in bodies() { let t = std::time::Instant::now(); println!("{what}: laid, refused, findings, places {:?} in {:.1} s", both::touches(what, f, &mut r, std::env::var("TIMES").map_or(10, |t| t.parse().unwrap())), t.elapsed().as_secs_f64()) } }
#[test]
fn senses() { let (mut r, mut said) = (Rng(13), Default::default()); for (what, f) in bodies() { println!("{what}: {}", both::senses(what, f, &mut r, std::env::var("TIMES").map_or(30, |t| t.parse().unwrap()), &mut said)) } println!("{said:?}") }
#[test]
fn cleans() { let (mut r, mut said) = (Rng(14), Default::default()); for (what, f) in bodies() { println!("{what}: {}", both::cleans(what, f, &mut r, std::env::var("TIMES").map_or(30, |t| t.parse().unwrap()), &mut said)) } println!("{said:?}") }

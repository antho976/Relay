//! Beasts in C (`c/beast`) beside `src/rig/beast`: every kind with every word it can be given, bit for bit: what it is planned as, its head, its
//! coat, what is strewn over it, and the whole of it: points, triangles, weights, shapes. BEAST=.. only kinds with that in their name; MANY=..
//! so many bodies of each.

#[path = "c_mesh/both.rs"]
mod mesh;
#[path = "c_rig/both.rs"]
mod rig;
#[path = "c_beast/both.rs"]
mod both;
#[path = "c_beast/fly.rs"]
mod fly;
#[path = "c_beast/hides.rs"]
mod hides;

use both::*;
use relay_art::rig::beast::{self, build::BeastRecipe};
use rig::Rng;

fn many(n: usize) -> usize { std::env::var("MANY").ok().and_then(|x| x.parse().ok()).unwrap_or(n) }

#[test]
fn plans_and_heads() {
    let (mut r, mut n) = (Rng(1), 0);
    for (i, h) in beasts(&mut r, many(40)).iter().enumerate() { n += planned(&format!("{i}: {}", said(h)), h, &mut r) }
    println!("{n} numbers");
    assert!(BeastRecipe::of("nosuch").is_none() && !known("nosuch"));
}

#[test]
fn hides_and_what_is_strewn() {
    let (mut r, mut n) = (Rng(2), 0);
    for (i, h) in beasts(&mut r, many(8)).iter().enumerate() { n += hides::hides(&format!("{i}: {}", said(h)), h, &mut r) }
    println!("{n} numbers");
}

#[test]
fn whole() {
    let (mut r, mut n) = (Rng(3), 0);
    for (i, h) in beasts(&mut r, many(5)).iter().enumerate() {
        let what = format!("{i}: {}", said(h));
        let more = if i % 3 == 2 { added(h, &mut r, i % 4 == 0) } else { Vec::new() };
        let t = std::time::Instant::now();
        let a = beast::make(h, &more);
        let t0 = t.elapsed();
        let t = std::time::Instant::now();
        n += made(&what, h, &more, &a, if i % 5 == 4 { 1 } else { 8 });
        println!("{what} +{}: {} the Rust {t0:.2?}, the C and all {:.2?}", more.len(), match &a { Ok(a) => format!("{} parts, {} points", a.parts.len(), a.parts.iter().map(|g| g.at.len()).sum::<usize>()), Err(e) => e.clone() }, t.elapsed());
    }
    println!("{n} numbers");
}

#[test]
fn flights() {
    let (mut r, mut n) = (rig::Rng(9), [0; 2]);
    let all = fly::figures();
    for i in 0..many(400) { fly::flown(&all[if i % 20 == 19 { 2 } else { i % 2 }], &mut r, &mut n) }
    println!("{} flights the same, {} refused the same", n[0], n[1]);
    assert!(n[0] > n[1] / 2);
}

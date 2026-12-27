//! People in C (`c/human`) beside `src/rig/human` and `src/rig/grow.rs`: bit for bit, on what the repository's recipes make and on people
//! made up of every word and slider a recipe has.

#[path = "c_mesh/both.rs"]
mod mesh;
#[path = "c_rig/both.rs"]
mod rig;
#[path = "c_human/both.rs"]
mod both;
#[path = "c_human/skins.rs"]
mod skins;
#[path = "c_human/heads.rs"]
mod heads;
#[path = "c_human/casts.rs"]
mod casts;
#[path = "c_human/parts.rs"]
mod parts;
#[path = "c_human/whole.rs"]
mod whole;
#[path = "c_human/figures.rs"]
mod figures;

use rig::Rng;

#[test]
fn lumps() { assert!(both::made_up_lumps(&mut Rng(1)) > 100_000) }

#[test]
fn flesh() { assert!(both::made_up_flesh(&mut Rng(2)) > 100_000) }

#[test]
fn skins_of_triangles() { assert!(both::made_up_stand(&mut Rng(3)) > 100_000) }

#[test]
fn what_is_asked() { assert!(both::asked(&mut Rng(4)) > 100_000) }

fn many(n: usize) -> usize { std::env::var("MANY").ok().and_then(|x| x.parse().ok()).unwrap_or(n) }

#[test]
fn below_the_head() {
    let (mut r, mut n) = (Rng(5), 0);
    for i in 0..many(40) { let h = both::anybody(&mut r, i); let t = std::time::Instant::now(); n += both::below(&format!("{i}: {} {:?}", h.kind, h.without), &h, &mut r, if i % 8 == 3 { 1 } else { 6 }); println!("{i} {} {:?}", h.kind, t.elapsed()) }
    println!("{n} answers");
}

#[test]
fn skins_made() {
    let mut n = 0;
    for i in 0..many(24) {
        if i < std::env::var("FROM").ok().and_then(|x| x.parse().ok()).unwrap_or(0) { continue }
        // Those with skins of their own take long, so there are few of them. Each has dice of its own, so that FROM=12 MANY=16 are the same four.
        let mut r = Rng(6 + 77 * i as u32);
        let mut h = both::anybody(&mut r, if i % 6 == 0 { 10 + i } else { [5, 6, 7, 9, 15, 16, 17, 19][i % 8] });
        h.without.clear();
        n += skins::made(&format!("{i}: {}", h.kind), &h, &mut r, if i % 4 == 0 { 1 } else { 6 });
        println!("{i} {} {n}", h.kind);
    }
}

#[test]
fn cages_and_busts() { assert!(heads::made_up(&mut Rng(7), many(60)) > 100_000) }

#[test]
fn chins() { assert!(heads::heavy(&mut Rng(8), many(12)) > 100_000) }

#[test]
fn scanned_heads() { assert!(heads::scanned(&mut Rng(9), many(40)) > 100_000) }

#[test]
fn heads_on_bodies() { assert!(casts::on_bodies(&mut Rng(10), many(60)) > 100_000) }

#[test]
fn flesh_laid_on() { assert!(parts::laid(&mut Rng(11), many(40)) > 100_000) }

#[test]
fn people_made_whole() { assert!(whole::people(&mut Rng(12), many(40)) > 100_000) }

#[test]
fn people_of_the_recipes() {
    let mut base = mesh::c::Mem::new();
    let l = unsafe { heads::skull_lore(&mut *base, 6) };
    assert!(figures::of_recipes(l, &mut Rng(13)) > 100_000)
}

#[test]
fn people_that_cannot_be() { assert!(whole::refused(&mut Rng(14), many(48)) > 100_000) }

#[test]
#[ignore = "a measuring, not a test"]
fn how_fast() { whole::times(many(5)) }

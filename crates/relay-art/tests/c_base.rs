//! c/base against the Rust: cube roots, which come from the Rust's own library and not from glibc.
use std::os::raw::{c_double, c_float};
extern "C" { fn cube_root(x: c_double) -> c_double; fn cube_rootf(x: c_float) -> c_float; }

#[test]
fn cube_roots_of_every_float() {
    // All that are not below 0, by three threads; and some of the others.
    let each = |from: u32, to: u32, by: usize| (from..=to).step_by(by).filter(|b| { let x = f32::from_bits(*b); let (r, c) = (x.cbrt(), unsafe { cube_rootf(x) }); r.to_bits() != c.to_bits() && !(r.is_nan() && c.is_nan()) }).inspect(|b| println!("{b:x}")).take(9).count();
    let most = f32::INFINITY.to_bits() + 9;
    let bad: usize = std::thread::scope(|s| (0..3u32).map(|i| s.spawn(move || each(most / 3 * i, if i == 2 { most } else { most / 3 * (i + 1) }, 1))).collect::<Vec<_>>().into_iter().map(|t| t.join().unwrap()).sum::<usize>()) + each(1 << 31, u32::MAX, 1009);
    println!("{most} floats and {} below 0, {bad} apart", (1u32 << 31) / 1009);
    assert_eq!(bad, 0);
}
#[test]
fn cube_roots_of_doubles() {
    let (mut dice, mut n, mut bad) = (0x9e37_79b9_7f4a_7c15u64, 0u64, 0);
    let mut hold = |x: f64| { n += 1; let (r, c) = (x.cbrt(), unsafe { cube_root(x) }); if r.to_bits() != c.to_bits() && !(r.is_nan() && c.is_nan()) { bad += 1; if bad < 9 { println!("{x:e}: Rust {r:e}, C {c:e}") } } };
    for x in [0., -0., 1., -1., 8., 27., 1e-320, 5e-324, f64::MIN_POSITIVE, f64::MAX, f64::MIN, f64::INFINITY, f64::NEG_INFINITY, f64::NAN] { hold(x) }
    for i in 0..200_000u64 { let r = i as f64; hold(r * r * r); hold((r + 0.5).powi(3)); hold(f64::from_bits(i)); }
    for _ in 0..30_000_000 { dice ^= dice << 13; dice ^= dice >> 7; dice ^= dice << 17; hold(f64::from_bits(dice)); hold(1. + (dice >> 12) as f64 / (1u64 << 49) as f64) }
    println!("{n} doubles, {bad} apart");
    assert_eq!(bad, 0);
}

//! Builds the C of `c/` (a trial: docs in c/README.md). Always at -O2: a debug build's cloth would take minutes.
fn main() {
    let mut b = cc::Build::new();
    for f in ["safe", "apart", "cloth"] { b.file(format!("c/{f}.c")); }
    // No fused multiply-adds: the same numbers as the Rust, to the last bit.
    b.std("gnu11").opt_level(2).warnings(true).extra_warnings(true).flag("-ffp-contract=off").flag("-fno-math-errno").compile("relay_art_c");
    println!("cargo:rerun-if-changed=c");
}

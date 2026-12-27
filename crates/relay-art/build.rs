//! Builds the C of `c/` (c/PLAN.md): every .c of every folder there but the tests. Always at -O3: a debug build's cloth
//! would take minutes.
fn main() {
    let mut b = cc::Build::new();
    let mut files = Vec::new();
    for d in std::fs::read_dir("c").expect("c/").flatten().filter(|d| d.path().is_dir()) {
        // By folder: a word changed in c/PLAN.md builds nothing anew.
        println!("cargo:rerun-if-changed={}", d.path().display());
        files.extend(std::fs::read_dir(d.path()).expect("a folder").flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == "c") && !p.file_name().is_some_and(|n| n.to_string_lossy().starts_with("test"))));
    }
    files.sort();
    // No fused multiply-adds: the same numbers as the Rust, to the last bit.
    b.files(&files).include("c").flag("-isystem").flag("c/other/webp").std("gnu11").opt_level(3).warnings(true).extra_warnings(true).flag("-ffp-contract=off").flag("-fno-math-errno").compile("relay_art_c");
}

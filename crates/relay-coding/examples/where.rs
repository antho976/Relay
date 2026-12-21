fn main() {
    let words: Vec<String> = std::env::args().skip(1).collect();
    let at = std::time::Instant::now();
    let project = relay_coding::find::Project::open(std::path::Path::new(".")).unwrap();
    let listed = at.elapsed();
    let told = relay_coding::find::answer(&project, &relay_coding::find::Ask { words: &words.join(" "), under: "", all: false });
    print!("{told}");
    eprintln!("[{} bytes, list {:.0} ms, all {:.0} ms]", told.len(), listed.as_secs_f64() * 1e3, at.elapsed().as_secs_f64() * 1e3);
}

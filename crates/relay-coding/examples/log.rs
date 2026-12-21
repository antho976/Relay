fn main() {
    for path in std::env::args().skip(1) {
        let text = String::from_utf8_lossy(&std::fs::read(&path).unwrap()).into_owned();
        let at = std::time::Instant::now();
        let told = relay_coding::log::Digest::of(&text).told(Some(101), Some(&path));
        eprintln!("== {path}: {} -> {} bytes, {:.1} ms", text.len(), told.len(), at.elapsed().as_secs_f64() * 1e3);
        println!("{told}");
    }
}

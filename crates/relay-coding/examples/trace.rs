use relay_coding::{program::Program, trace};
fn main() {
    let args: Vec<String> = std::env::args().collect();
    let at = std::time::Instant::now();
    let program = Program::read(std::path::Path::new(&args[1]), &std::env::current_dir().unwrap()).unwrap();
    println!("{:?}", program.files.iter().rev().take(5).collect::<Vec<_>>()); println!("read in {:.0} ms: {} functions, {} files, {} KB of pages", at.elapsed().as_secs_f64() * 1e3, program.functions.len(), program.files.len(), program.pages().iter().map(|p| p.1.len()).sum::<usize>() / 1024);
    for traced in [false, true, true] {
        let mut c = std::process::Command::new(&args[1]); c.args(&args[3..]).current_dir(&args[2]).env("CARGO_MANIFEST_DIR", std::env::current_dir().unwrap().join(&args[2]));
        let at = std::time::Instant::now();
        if !traced { let o = c.output().unwrap(); println!("plain {:?} {:.1} ms", o.status.code(), at.elapsed().as_secs_f64() * 1e3); continue; }
        let (status, out, ran) = trace::run(&mut c, &program).unwrap();
        println!("traced {status} {:.1} ms, {} functions ran; {}", at.elapsed().as_secs_f64() * 1e3, ran.len(), String::from_utf8_lossy(&out).lines().rev().take(3).collect::<Vec<_>>().join(" | "));
    }
}

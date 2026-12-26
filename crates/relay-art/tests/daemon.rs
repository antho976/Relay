//! The daemon as a program of its own: many calls at once, clients that go away, and its end.
mod room;

use room::Room;
use serde_json::{json, Value};
use std::io::{BufRead, BufReader, Write};
use std::os::unix::net::UnixStream;
use std::process::{Child, Command, Stdio};
use std::time::{Duration, Instant};

const RECIPE: &str = "a = Asset('SM_A')\na.add(world.rock(1.2, 'crag', seed=SEED, fine=32), 'Rock')\na.done()\nrender('One', of=['SM_A'], size=[96, 72], samples=8)\n[render('P%d' % k, of=['SM_A'], size=[72, 90 + k], samples=8, light='day') for k in range(4)]\n";

struct Daemon(Child, Room, std::path::PathBuf);

impl Daemon {
    fn new(name: &str) -> Daemon {
        let d = Room::new(name);
        std::fs::create_dir_all(d.join("art")).unwrap();
        // A socket's path is 107 letters at most, and a folder for tests may lie deep.
        let sock = std::path::PathBuf::from(format!("/tmp/{name}-{}.sock", std::process::id()));
        let _ = std::fs::remove_file(&sock);
        let child = Command::new(env!("CARGO_BIN_EXE_relay-art")).arg("serve").env("RELAY_ART_SOCKET", &sock).env("XDG_CACHE_HOME", d.join("cache")).stdout(Stdio::null()).stderr(Stdio::null()).spawn().unwrap();
        let it = Daemon(child, d, sock);
        it.save(0);
        let begun = Instant::now();
        while UnixStream::connect(&it.2).is_err() {
            assert!(begun.elapsed() < Duration::from_secs(20), "it does not start");
            std::thread::sleep(Duration::from_millis(20));
        }
        it
    }

    /// As an editor does: under another name first.
    fn save(&self, seed: usize) {
        std::fs::write(self.1.join("art/.a"), RECIPE.replace("SEED", &seed.to_string())).unwrap();
        std::fs::rename(self.1.join("art/.a"), self.1.join("art/a.star")).unwrap();
    }

    fn ask(&self, mut req: Value) -> UnixStream {
        req["root"] = json!(self.1.to_string_lossy());
        let mut s = UnixStream::connect(&self.2).unwrap();
        s.set_read_timeout(Some(Duration::from_secs(60))).unwrap();
        writeln!(s, "{req}").unwrap();
        s
    }

    fn call(&self, req: Value) -> Value {
        let said = req.to_string();
        let mut line = String::new();
        BufReader::new(self.ask(req)).read_line(&mut line).unwrap_or_else(|e| panic!("{said}: {e}"));
        serde_json::from_str(&line).unwrap_or_else(|e| panic!("{said}: {e}: {line:?}"))
    }

    /// How long until no call is at work any more.
    fn idle(&self) -> Duration {
        let begun = Instant::now();
        while self.call(json!({"op": "stats"}))["calls"] != json!([]) {
            assert!(begun.elapsed() < Duration::from_secs(30), "{}", self.call(json!({"op": "stats"})));
            std::thread::sleep(Duration::from_millis(50));
        }
        begun.elapsed()
    }

    /// It ends by itself, soon, and the kernel has no fault of the card to tell of it, where that can be read.
    fn ended(&mut self, begun: Instant) {
        let end = loop {
            if let Some(end) = self.0.try_wait().unwrap() { break end }
            assert!(begun.elapsed() < Duration::from_secs(5), "it does not stop");
            std::thread::sleep(Duration::from_millis(10));
        };
        assert!(end.success(), "it fell: {end}");
        if let Ok(log) = Command::new("journalctl").args(["-k", "--no-pager", "-n", "400", "--since", "-1min"]).output() {
            let (log, own) = (String::from_utf8_lossy(&log.stdout).to_string(), format!("pid={},", self.0.id()));
            assert!(!log.lines().any(|l| l.contains("Xid") && l.contains(&own)), "{log}");
        }
    }
}

impl Drop for Daemon {
    fn drop(&mut self) {
        // Told, not killed: it may be drawing.
        if self.0.try_wait().is_ok_and(|e| e.is_none()) {
            let _ = Command::new("kill").arg(self.0.id().to_string()).status();
        }
        let _ = self.0.wait();
        let _ = std::fs::remove_file(&self.2);
    }
}

#[test]
fn every_call_is_answered_however_often_the_recipe_is_saved() {
    let d = Daemon::new("daemon-saved");
    let left = std::sync::atomic::AtomicUsize::new(4);
    std::thread::scope(|s| {
        for i in 0..4 {
            let (d, left) = (&d, &left);
            s.spawn(move || {
                struct Out<'a>(&'a std::sync::atomic::AtomicUsize);
                impl Drop for Out<'_> { fn drop(&mut self) { self.0.fetch_sub(1, std::sync::atomic::Ordering::SeqCst); } }
                let _out = Out(left);
                for k in 0..12 {
                    let a = d.call(match (i + k) % 3 {
                        0 => json!({"op": "build", "recipe": "art/a.star"}),
                        // One that all of them ask for, and one that is this one's alone.
                        1 => json!({"op": "render", "recipe": "art/a.star", "name": "One", "fresh": true}),
                        _ => json!({"op": "render", "recipe": "art/a.star", "name": format!("P{i}"), "fresh": true}),
                    });
                    assert_eq!(a["ok"], true, "{a}");
                }
            });
        }
        let mut seed = 0;
        while left.load(std::sync::atomic::Ordering::SeqCst) > 0 {
            seed += 1;
            d.save(seed % 40);
            std::thread::sleep(Duration::from_millis(30));
        }
    });
    d.idle();
}

#[test]
fn a_call_ends_with_its_client_and_the_daemon_when_it_is_told_to() {
    let mut d = Daemon::new("daemon-ends");
    let long = json!({"op": "render", "recipe": "art/a.star", "name": "One", "fresh": true, "size": [1600, 1200], "samples": 4096, "noise": 1e-5, "seconds": 100});
    assert_eq!(d.call(json!({"op": "render", "recipe": "art/a.star", "name": "One"}))["ok"], true);
    let one = d.ask(long.clone());
    std::thread::sleep(Duration::from_millis(1500));
    let calls = d.call(json!({"op": "stats"}))["calls"].clone();
    assert_eq!(calls[0]["call"], "render art/a.star", "{calls}");
    drop(one);
    let took = d.idle();
    assert!(took < Duration::from_secs(5), "it went on for {took:?}");
    // Somebody waits for this one: who stops the daemon is told of it, and it is over at once all the same. The card, where
    // there is one, has nothing left to do by then: a shader that is still at work when its program ends is a fault of all of it.
    let other = d.ask(long.clone());
    std::thread::sleep(Duration::from_millis(1500));
    let (begun, a) = (Instant::now(), d.call(json!({"op": "shutdown"})));
    assert_eq!(a["left"][0]["call"], "render art/a.star", "{a}");
    assert!(["let go of", "at rest", "not in use"].contains(&a["card"].as_str().unwrap()), "{a}");
    d.ended(begun);
    let mut said = String::new();
    let _ = BufReader::new(other).read_line(&mut said);
    assert!(said.contains("`relay-art stop` was called in") && said.contains("ask again"), "{said}");
    // And as one the machine tells to end does.
    let mut d = Daemon::new("daemon-told");
    let one = d.ask(long);
    std::thread::sleep(Duration::from_millis(1500));
    assert!(Command::new("kill").arg(d.0.id().to_string()).status().unwrap().success());
    d.ended(Instant::now());
    let mut said = String::new();
    let _ = BufReader::new(one).read_line(&mut said);
    assert!(said.contains("SIGTERM"), "whoever waits is told who ended it: {said:?}");
}

#[test]
fn a_stop_ends_what_its_own_folder_asked_for_and_nothing_else() {
    let mut d = Daemon::new("daemon-shared");
    let line = |s: UnixStream| { let mut l = String::new(); let _ = BufReader::new(s).read_line(&mut l); l };
    // Long enough to outlast the stop, and over well before who waits for it gives up (60 s): a slow machine draws for as long as it may.
    let long = json!({"op": "render", "recipe": "art/a.star", "name": "One", "fresh": true, "size": [900, 700], "samples": 512, "noise": 1e-5, "seconds": 20});
    let theirs = d.ask(long);
    // Two cloths of one body fall side by side, on threads of their own.
    let mine = Room::new("daemon-mine");
    std::fs::create_dir_all(mine.join("art")).unwrap();
    std::fs::write(mine.join("art/b.star"), "f = Figure('SK_B')\nf.human()\nf.add(cloth.wear('coat', on=f, fabric='wool', leg=.75), 'Coat')\nf.add(cloth.wear('trousers', on=f, fabric='twill'), 'Trousers')\nf.done()\n").unwrap();
    let ask = |mut req: Value| { req["root"] = json!(mine.to_string_lossy()); let mut s = UnixStream::connect(&d.2).unwrap(); s.set_read_timeout(Some(Duration::from_secs(60))).unwrap(); writeln!(s, "{req}").unwrap(); s };
    let own = ask(json!({"op": "build", "recipe": "art/b.star"}));
    std::thread::sleep(Duration::from_millis(1500));
    let a: Value = serde_json::from_str(&line(ask(json!({"op": "shutdown"})))).unwrap();
    assert_eq!((&a["ok"], &a["stopping"], &a["others"][0]["call"], &a["left"][0]["call"]), (&json!(false), &json!(false), &json!("render art/a.star"), &json!("build art/b.star")), "{a}");
    assert!(a["error"]["message"].as_str().unwrap().contains(&*d.1.to_string_lossy()), "it says whose: {a}");
    // Its own call is told that it was ended, and is no fault of the program, wherever in it that was.
    let own = line(own);
    assert!(own.contains("`relay-art stop` was called in its folder") && !own.contains("panic"), "{own}");
    // The other's goes on to its end, and then the daemon goes.
    let theirs: Value = serde_json::from_str(&line(theirs)).unwrap();
    assert_eq!(theirs["ok"], true, "{theirs}");
    d.ended(Instant::now());
}

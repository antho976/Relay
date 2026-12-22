//! The C++ loop of an Unreal project as an agent runs it: the built CLI's `unreal-mcp`, a stand-in for
//! UnrealBuildTool (`fake_ubt.py`) and one for the editor (`fake_editor.c`), which is a real program of that
//! name, answering on a real port. What it proves is Relay's half: the order, what is run how often, and the
//! time Relay itself adds.

use serde_json::{json, Value};
use std::io::{BufRead, BufReader, Write};
use std::path::PathBuf;
use std::process::{Child, ChildStdin, ChildStdout, Command, Stdio};

struct Game { _dir: tempfile::TempDir, engine: PathBuf, root: PathBuf }

fn game() -> Option<Game> {
    use std::os::unix::fs::PermissionsExt;
    let dir = tempfile::tempdir().unwrap();
    let base = dir.path().canonicalize().unwrap();
    let (engine, root) = (base.join("engine"), base.join("game"));
    let write = |path: PathBuf, text: &str, mode: u32| {
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(&path, text).unwrap();
        std::fs::set_permissions(&path, std::fs::Permissions::from_mode(mode)).unwrap();
    };
    write(engine.join("Engine/Build/BatchFiles/Linux/Build.sh"), include_str!("../src/unreal_py/tests/fake_ubt.py"), 0o755);
    write(engine.join("Engine/Extras/ThirdPartyNotUE/SDKs/HostLinux/Linux_x64/v1/x86_64-unknown-linux-gnu/bin/clang++"), "#!/bin/sh\nexec cc -fdiagnostics-color=always \"$@\"\n", 0o755);
    std::fs::create_dir_all(engine.join("Engine/Source")).unwrap();
    let editor = engine.join("Engine/Binaries/Linux/UnrealEditor");
    std::fs::create_dir_all(editor.parent().unwrap()).unwrap();
    let made = Command::new("cc").args(["-D_GNU_SOURCE", "-O1", "-o"]).arg(&editor).arg(concat!(env!("CARGO_MANIFEST_DIR"), "/src/unreal_py/tests/fake_editor.c")).status();
    if !made.is_ok_and(|made| made.success()) { return None; }
    write(root.join("Game.uproject"), r#"{"Modules":[{"Name":"Game","Type":"Runtime"}]}"#, 0o644);
    write(root.join("Source/GameEditor.Target.cs"), "", 0o644);
    write(root.join("Source/Game/Door.h"), "// door\n", 0o644);
    write(root.join("Source/Game/Door.cpp"), "#include \"Game/Door.h\"\nint door;\n", 0o644);
    write(root.join("Source/Game/Gun.cpp"), "int gun;\n", 0o644);
    std::fs::create_dir_all(root.join("Saved")).unwrap();
    Some(Game { _dir: dir, engine, root })
}

struct Agent { child: Child, to: ChildStdin, from: BufReader<ChildStdout> }

impl Game {
    fn agent(&self, env: &[(&str, &str)]) -> Agent {
        let mut child = Command::new(env!("CARGO_BIN_EXE_relay")).arg("unreal-mcp").current_dir(&self.root)
            .env("UE_ROOT", &self.engine).env("UE_PROJECT", self.root.join("Game.uproject")).env_remove("RELAY_SESSION").env_remove("RELAY_WORKTREE")
            .env("FAKE_CXX", "cc").env("XDG_CONFIG_HOME", self._dir.path().join("config")).envs(env.iter().copied())
            .stdin(Stdio::piped()).stdout(Stdio::piped()).spawn().unwrap();
        Agent { to: child.stdin.take().unwrap(), from: BufReader::new(child.stdout.take().unwrap()), child }
    }

    fn write(&self, file: &str, text: &str) { std::fs::write(self.root.join(file), text).unwrap(); }

    /// The build tool's runs since the last ask, by their options.
    fn ubt(&self) -> Vec<String> {
        let log = self.root.join("Saved/ubt-runs");
        let runs = std::fs::read_to_string(&log).unwrap_or_default().lines().map(str::to_string).collect();
        let _ = std::fs::remove_file(log);
        runs
    }

    fn starts(&self) -> usize { std::fs::read_to_string(self.root.join("Saved/starts")).unwrap_or_default().lines().count() }
}

impl Agent {
    fn call(&mut self, tool: &str, args: Value) -> Value {
        writeln!(self.to, "{}", json!({"jsonrpc": "2.0", "id": 1, "method": "tools/call", "params": {"name": tool, "arguments": args}})).unwrap();
        let mut line = String::new();
        self.from.read_line(&mut line).unwrap();
        let reply: Value = serde_json::from_str(&line).unwrap();
        let text = reply["result"]["content"][0]["text"].as_str().unwrap_or_else(|| panic!("{reply}"));
        serde_json::from_str(text).unwrap_or_else(|_| json!(text))
    }
}

impl Drop for Agent {
    fn drop(&mut self) {
        let _ = self.call("ue_editor", json!({"action": "quit"}));
        let _ = self.child.kill();
        let _ = self.child.wait();
    }
}

/// The times of a small project for the stand-ins, when readings are asked for with `UE_LOOP_TIMES=1`
/// (docs/perf/UNREAL-2026-12-21.md): then what each loop took is printed.
fn timed() -> bool { std::env::var_os("UE_LOOP_TIMES").is_some() }

#[test]
fn a_change_reaches_the_editor() {
    let Some(game) = game() else { return eprintln!("skipped: no C compiler") };
    let env: &[(&str, &str)] = if timed() { &[("FAKE_UBT_START", "3000"), ("FAKE_UBT_LINK", "3000"), ("FAKE_EDITOR_START", "8000"), ("FAKE_EDITOR_QUIT", "2000")] }
        else { &[("FAKE_EDITOR_START", "100"), ("FAKE_EDITOR_QUIT", "100")] };
    let mut agent = game.agent(env);
    let built = agent.call("ue_build", json!({}));
    assert_eq!(built["success"], true, "{built}");
    let up = agent.call("ue_editor", json!({"action": "launch"}));
    assert_eq!(up["reachable"], true, "{up}");
    game.ubt();

    for turn in 0..if timed() { 3 } else { 1 } {
        game.write("Source/Game/Gun.cpp", &format!("int gun = {turn}1;\n"));
        let started = std::time::Instant::now();
        let looped = agent.call("ue_build", json!({"restart_editor": true}));
        let (took, runs) = (started.elapsed().as_secs_f64(), game.ubt());
        assert_eq!((&looped["success"], &looped["compiled"]), (&json!(true), &json!(1)), "{looped}");
        assert_eq!(game.starts(), turn + 2, "{looped}");
        assert_eq!(runs.len(), 1, "{runs:?}");
        assert!(looped["timing"]["quit"].is_number() && looped.get("warnings").is_none(), "{looped}");
        if timed() { println!("loop {took:.2} s, build tool run {} times, {} bytes: {looped}", runs.len(), looped.to_string().len()); }
    }
    if timed() { return; }

    // One file, written and compiled beside the editor: the build tool is not run, and the build after finds it done.
    game.write("Source/Game/Gun.cpp", "int gun = 7;\n");
    let one = agent.call("ue_build", json!({"files": ["Source/Game/Gun.cpp"]}));
    assert_eq!((one["success"].as_bool(), game.ubt().len()), (Some(true), 0), "{one}");
    let looped = agent.call("ue_build", json!({"restart_editor": true}));
    assert_eq!((&looped["success"], &looped["compiled"]), (&json!(true), &json!(0)), "{looped}");
    assert_eq!((game.ubt().len(), game.starts()), (1, 3));

    // A mistake is told, by the compiler alone and by a build, and costs no editor.
    game.write("Source/Game/Gun.cpp", "int gun = ;\n");
    let one = agent.call("ue_build", json!({"files": ["Source/Game/Gun.cpp"]}));
    assert!(one["success"] == false && one["errors"].to_string().contains("Gun.cpp"), "{one}");
    assert_eq!(game.ubt().len(), 0);
    game.write("Source/Game/Gun.cpp", "int gun; // FAKE_ERROR\n");
    let looped = agent.call("ue_build", json!({"restart_editor": true}));
    assert!(looped["success"] == false && looped["note"] == "the editor was left running", "{looped}");
    assert_eq!(game.starts(), 3);
    assert_eq!(agent.call("ue_editor", json!({"action": "status"}))["reachable"], true);
    game.write("Source/Game/Gun.cpp", "int gun;\n");
    // Put right, it compiles at once, though the build tool once compiled it alone with other arguments.
    let alone = game.root.join("Intermediate/Build/Linux/x64/UnrealEditor/Development/Alone/Gun.cpp.o.rsp");
    std::fs::create_dir_all(alone.parent().unwrap()).unwrap();
    std::fs::write(&alone, format!("-DNO_HEADER -include /nowhere.h\n\"{}\"\n-o \"{}\"\n", game.root.join("Source/Game/Gun.cpp").display(), alone.with_extension("").display())).unwrap();
    game.ubt();
    let one = agent.call("ue_build", json!({"files": ["Source/Game/Gun.cpp"]}));
    assert_eq!((one["success"].as_bool(), game.ubt().len()), (Some(true), 0), "{one}");

    // What the build tool has to decide, it decides in a whole build: a file it never compiled, a header it
    // generates code from.
    game.write("Source/Game/New.cpp", "int fresh;\n");
    let one = agent.call("ue_build", json!({"files": ["Source/Game/New.cpp"]}));
    let runs = game.ubt();
    assert!(one["success"] == true && one["compiled"] == 1 && runs.len() == 1 && !runs[0].contains("-SingleFile"), "{one} {runs:?}");
    assert_eq!(agent.call("ue_editor", json!({"action": "status"}))["reachable"], true);
    game.write("Source/Game/Door.h", "// UCLASS()\n");
    let one = agent.call("ue_build", json!({"files": ["Source/Game/Gun.cpp"]}));
    assert_eq!((one["success"].as_bool(), game.ubt().len()), (Some(true), 1), "{one}");
}

/// Two builds started together, each at its checkout's own path: the build tool dies of the other one's start
/// and is started again.
#[test]
fn builds_started_together_both_run() {
    let (Some(one), Some(two)) = (game(), game()) else { return eprintln!("skipped: no C compiler") };
    let config = tempfile::tempdir().unwrap();
    let env = [("XDG_CONFIG_HOME", config.path().to_str().unwrap())];
    let mut agents = [one.agent(&env), two.agent(&env)];
    for agent in &mut agents { assert_eq!(agent.call("ue_build", json!({}))["success"], true); }
    // Past the moment in which an edit has to wait to be seen: they start as one.
    std::thread::sleep(std::time::Duration::from_millis(1800));
    for game in [&one, &two] {
        std::fs::write(game.engine.join("Engine/Build/BatchFiles/Linux/slow-start"), "").unwrap();
        game.write("Source/Game/Gun.cpp", "int gun = 2;\n");
        game.ubt();
    }
    let said: Vec<Value> = std::thread::scope(|scope| agents.iter_mut().map(|agent| scope.spawn(|| agent.call("ue_build", json!({})))).collect::<Vec<_>>().into_iter().map(|build| build.join().unwrap()).collect());
    for said in said { assert_eq!((&said["success"], &said["compiled"]), (&json!(true), &json!(1)), "{said}"); }
    assert_eq!(one.ubt().len() + two.ubt().len(), 3, "one of them was started twice");
}

/// An engine that makes a hot-reload module whatever it is told: the build is made again once the
/// editor is gone, so the new one still loads what was written.
#[test]
fn a_hot_reload_module_is_built_again_without_the_editor() {
    let Some(game) = game() else { return eprintln!("skipped: no C compiler") };
    let mut agent = game.agent(&[("FAKE_UBT_DEAF", "1")]);
    agent.call("ue_build", json!({}));
    agent.call("ue_editor", json!({"action": "launch"}));
    game.ubt();
    game.write("Source/Game/Gun.cpp", "int gun = 1;\n");
    let looped = agent.call("ue_build", json!({"restart_editor": true}));
    assert!(looped["success"] == true && looped.get("warnings").is_none(), "{looped}");
    assert_eq!((game.ubt().len(), game.starts()), (2, 2));
}

#[test]
fn time_one_file() {
    if !timed() { return; }
    let game = game().unwrap();
    let mut agent = game.agent(&[("FAKE_UBT_START", "3000"), ("FAKE_UBT_LINK", "3000")]);
    agent.call("ue_build", json!({}));
    for turn in 0..3 {
        game.write("Source/Game/Gun.cpp", &format!("int gun = {turn}1;\n"));
        let started = std::time::Instant::now();
        let said = agent.call("ue_build", json!({"files": ["Source/Game/Gun.cpp"]}));
        println!("one file {:.2} s: {said}", started.elapsed().as_secs_f64());
    }
}

//! `relay turn -- command`: wait for a turn on the machine (`machine.claim`, BUS.md §10), run the
//! command, and give the turn back when it ends, however it ends: the turn belongs to this
//! process, and the engine looks for it.
//!
//! Says why it waits on stderr, once per reason, so an agent that started it in the background
//! reads what it is waiting for and not a line every few seconds.
//!
//! A command that starts an editor and ends (`Tools/restart.sh`) leaves it running: this process is
//! made the parent of whatever its command leaves behind, and hands the turn to it, so the turn
//! lasts as long as the editor and the next one waits ([`left_running`]).
//!
//! `--background` answers at once and leaves the command to a process of its own
//! (`relay turn --run <id>`, in a session of its own), which Claude Code's limit on a background
//! command does not reach: Relay keeps the run's record (`relay_core::runs`), its output goes to
//! a file, and the session is told when it ends.

use super::*;

#[derive(clap::Args)]
pub struct TurnArgs {
    /// Memory the command will take at its largest, in GB
    #[arg(long, default_value_t = 0.0)]
    memory: f64,
    /// Graphics memory it will take at its largest, in GB
    #[arg(long, default_value_t = 0.0)]
    gpu: f64,
    /// What it is, for the others waiting (default: the command's name)
    #[arg(long = "for")]
    what: Option<String>,
    /// A name shared by programs that should not all run at once, such as `unreal`
    #[arg(long)]
    kind: Option<String>,
    /// How many of --kind may run at once
    #[arg(long, requires = "kind")]
    at_once: Option<u32>,
    /// Run beside nothing else that takes turns, for measuring speed
    #[arg(long)]
    alone: bool,
    /// Answer at once and keep the command running outside this shell, its output in a file;
    /// Relay tells this session when it ends
    #[arg(long)]
    background: bool,
    /// With --background: how long it is expected to take, such as 30m, 2h or 1h30m
    #[arg(long, requires = "background")]
    expect: Option<String>,
    /// The background run this process carries out (--background sets it)
    #[arg(long, hide = true, conflicts_with = "background")]
    run: Option<i64>,
    /// The command to run
    #[arg(last = true, required = true)]
    command: Vec<String>,
}

pub async fn run(instance: Instance, actor_override: Option<&str>, args: TurnArgs) -> Result<u8> {
    if args.background {
        // The run outlives the command that starts it, which nothing started in the sandbox does.
        if walled(instance) {
            return Err(needs_outside("turn --background", "starts a run that outlives this command"));
        }
        return background(instance, actor_override, &args).await;
    }
    let mut asked = payload(&args);
    if let Some(run) = args.run {
        asked["run_id"] = json!(run);
    }
    let turn = match (wait(instance, actor_override, &asked, "relay turn").await, args.run) {
        (Ok(turn), _) => turn,
        // A background run whose turn is refused or given back never starts, and only this process
        // knows: unsaid, its record would wait for ever.
        (Err(error), Some(run)) => {
            let code = error.downcast_ref::<Exit>().map_or(1, |exit| exit.0);
            eprintln!("relay turn: {error:#}");
            run_ended(instance, actor_override, json!(0), run, Some(i32::from(code)), None).await;
            return Ok(code);
        }
        (Err(error), None) => return Err(error),
    };
    eprintln!("relay turn: go");
    // What the command leaves running when it ends is this process's child from here, however far
    // it detached itself: it can be found, and counts as the turn's memory while the turn lasts.
    relay_core::peer::become_subreaper();
    let (program, rest) = args.command.split_first().expect("clap requires a command");
    let spawned = tokio::process::Command::new(program).args(rest).spawn();
    use std::os::unix::process::ExitStatusExt;
    let (status, code, signal) = match spawned {
        Ok(mut child) => {
            let status = forward_signals(&mut child).await?;
            (Some(status), status.code(), status.signal())
        }
        Err(error) if args.run.is_none() => return Err(anyhow::Error::new(Exit(127, format!("running {program}: {error}")))),
        Err(error) => {
            eprintln!("relay turn: running {program}: {error}");
            (None, Some(127), None)
        }
    };
    if let Some((pid, name)) = left_running().await {
        // The turn is the program's now. Handed over, it is no longer the run's either, whose own
        // command has ended.
        asked["turn_id"] = turn.clone();
        asked["pid"] = json!(pid);
        asked.as_object_mut().expect("payload makes an object").remove("run_id");
        match hand_over(instance, actor_override, &asked).await {
            Ok(()) => {
                eprintln!("relay turn: the command ended and left {name} (pid {pid}) running: the turn is its until it exits");
                if args.run.is_none() {
                    return Ok(status.map_or(127, exit_code));
                }
            }
            Err(error) => eprintln!("relay turn: {name} (pid {pid}) is still running, and could not be given the turn: {error:#}"),
        }
    }
    match args.run {
        Some(run) => run_ended(instance, actor_override, turn, run, code, signal).await,
        None => ended(instance, actor_override, turn, code, signal).await,
    }
    Ok(status.map_or(127, exit_code))
}

/// What a command starts and means to leave: servers and build daemons that wait for the next
/// build. They are not what the turn was asked for, so they never keep it. By a word of the
/// command line.
const STAYS: &[&str] = &[
    "GradleDaemon", "KotlinCompileDaemon", "kotlin-daemon", "gradle-launcher", "MSBuild.dll", "VBCSCompiler", "sccache", "ccache", "zenserver",
    "UnrealTraceServer", "adb", "watchman", "fsmonitor--daemon", "git maintenance", "git gc", "gpg-agent", "ssh-agent", "dirmngr", "dbus-daemon",
    "dbus-launch", "buildkitd", "relay-art",
];

/// Whether the program of command line `line` is one of [`STAYS`], as a word of its own: an editor
/// given an id with `adb` among its letters is not Android's server.
fn stays(line: &str) -> bool {
    let apart = |c: Option<char>| !c.is_some_and(char::is_alphanumeric);
    STAYS.iter().any(|name| line.match_indices(name).any(|(at, _)| apart(line[..at].chars().next_back()) && apart(line[at + name.len()..].chars().next())))
}

/// The program this process's command left running, the largest if there are several, with its
/// name; `None` when nothing is left but what [`STAYS`]. What is only on its way out has a moment
/// to go.
async fn left_running() -> Option<(u32, String)> {
    children()?;
    tokio::time::sleep(Duration::from_millis(300)).await;
    children()
}

fn children() -> Option<(u32, String)> {
    let own = std::process::id();
    let mut left: Vec<(f64, u32, String)> = Vec::new();
    for entry in std::fs::read_dir("/proc").ok()?.flatten() {
        let Some(pid) = entry.file_name().to_str().and_then(|name| name.parse::<u32>().ok()) else { continue };
        let Ok(stat) = std::fs::read_to_string(entry.path().join("stat")) else { continue };
        let Some((head, rest)) = stat.rsplit_once(") ") else { continue };
        let mut fields = rest.split_whitespace();
        let (state, parent) = (fields.next(), fields.next().and_then(|parent| parent.parse::<u32>().ok()));
        if parent != Some(own) || matches!(state, Some("Z" | "X")) {
            continue;
        }
        let line = std::fs::read(entry.path().join("cmdline")).map(|line| String::from_utf8_lossy(&line).replace('\0', " ")).unwrap_or_default();
        if stays(&line) {
            continue;
        }
        let name = head.split_once(" (").map_or("a program", |(_, name)| name).to_string();
        let (memory, _) = relay_core::machine::tree_usage(i64::from(pid), None);
        left.push((memory, pid, name));
    }
    left.into_iter().max_by(|a, b| a.0.total_cmp(&b.0)).map(|(_, pid, name)| (pid, name))
}

/// The turn `asked` names belongs to the process it names from here.
async fn hand_over(instance: Instance, actor_override: Option<&str>, asked: &Value) -> Result<()> {
    let (actor, token) = actor_from_env(actor_override)?;
    let mut request = Request::new(actor, "machine.claim", asked.clone());
    if let Some(token) = token {
        request = request.with_token(token);
    }
    let told = async { connect(instance).await?.call(&request, |_| {}).await };
    tokio::time::timeout(Duration::from_secs(10), told).await.context("Relay did not answer")??.into_result()
        .map_err(|error| anyhow!("{}: {}", error.code, error.message))?;
    Ok(())
}

/// How long `--expect` says, in whole minutes: `30m`, `2h`, `1h30m`, `90s`, or a bare number of
/// minutes.
fn minutes(text: &str) -> Result<u32> {
    let text = text.trim().to_ascii_lowercase();
    let bad = || anyhow::Error::new(Exit(2, format!("--expect {text:?}: say how long, such as 30m, 2h or 1h30m")));
    if let Ok(minutes) = text.parse::<u32>() {
        return Ok(minutes.max(1));
    }
    let (mut seconds, mut number) = (0u64, String::new());
    for c in text.chars() {
        match c {
            '0'..='9' => number.push(c),
            'h' | 'm' | 's' if !number.is_empty() => {
                let n: u64 = number.parse().map_err(|_| bad())?;
                seconds += n * match c { 'h' => 3600, 'm' => 60, _ => 1 };
                number.clear();
            }
            _ => return Err(bad()),
        }
    }
    if !number.is_empty() || seconds == 0 {
        return Err(bad());
    }
    u32::try_from(seconds.div_ceil(60)).map_err(|_| bad())
}

/// `--background`: open the run, start the process that carries it out in a session of its own,
/// and say where it stands once that process has asked for its turn.
async fn background(instance: Instance, actor_override: Option<&str>, args: &TurnArgs) -> Result<u8> {
    let expect = args.expect.as_deref().map(minutes).transpose()?;
    let asked = payload(args);
    let (actor, token) = actor_from_env(actor_override)?;
    let mut client = connect(instance).await?;
    let mut ask = async |op: &str, payload: Value| -> Result<Value> {
        let mut request = Request::new(actor.clone(), op, payload);
        if let Some(token) = &token {
            request = request.with_token(token.clone());
        }
        client.call(&request, |_| {}).await?.into_result().map_err(|error| {
            let hint = error.hint.as_deref().map(|hint| format!(" ({hint})")).unwrap_or_default();
            anyhow::Error::new(Exit(2, format!("{}: {}{hint}", error.code, error.message)))
        })
    };
    let run = ask("machine.run.open", json!({"what": asked["what"], "command": asked["command"], "cwd": asked["cwd"], "expect_minutes": expect})).await?;
    let id = run["run_id"].as_i64().context("machine.run.open answered no run_id")?;
    let output = PathBuf::from(run["output"].as_str().unwrap_or_default());
    if let Some(dir) = output.parent() {
        std::fs::create_dir_all(dir).with_context(|| format!("making {}", dir.display()))?;
    }
    let log = std::fs::OpenOptions::new().create(true).append(true).open(&output).with_context(|| format!("opening {}", output.display()))?;
    let mut carrier = std::process::Command::new(std::env::current_exe().context("finding relay itself")?);
    carrier.args(["--instance", instance.as_str()]);
    if let Some(actor) = actor_override {
        carrier.args(["--actor", actor]);
    }
    carrier.args(["turn", "--run", &id.to_string(), "--memory", &args.memory.to_string(), "--gpu", &args.gpu.to_string()]);
    carrier.args(["--for", asked["what"].as_str().unwrap_or_default()]);
    if let Some(kind) = &args.kind {
        carrier.args(["--kind", kind]);
    }
    if let Some(at_once) = args.at_once {
        carrier.args(["--at-once", &at_once.to_string()]);
    }
    if args.alone {
        carrier.arg("--alone");
    }
    carrier.arg("--").args(&args.command).stdin(std::process::Stdio::null()).stdout(log.try_clone()?).stderr(log);
    relay_core::proc::own_session(&mut carrier);
    // Not waited for: from here it is nobody's child but the system's.
    let carried = carrier.spawn().context("starting the process that carries out the run")?;
    drop(carried);
    // Where it stands, once its process has asked for its turn: a moment, unless Relay is slow.
    let asked_at = Instant::now();
    let mut now = run;
    while asked_at.elapsed() < Duration::from_secs(3) {
        now = ask("machine.run.get", json!({"run_id": id})).await?;
        if now["state"] != "starting" && (now["state"] != "waiting" || now["why"].is_string()) {
            break;
        }
        ask("bus.wait", json!({"events": ["machine.turns.changed", "machine.turn.granted"], "timeout_ms": 1000})).await?;
    }
    println!("{}", started(&now, expect));
    Ok(0)
}

/// What `--background` answers: where the run stands, where its output goes, and how to look at
/// it, wait for it and stop it.
fn started(run: &Value, expect: Option<u32>) -> String {
    let id = &run["run_id"];
    let expected = expect.map(|minutes| format!(" (expected to take about {})", relay_core::time::span(u64::from(minutes) * 60, relay_core::time::Unit::Minute))).unwrap_or_default();
    let stands = match (run["state"].as_str(), run["why"].as_str()) {
        (Some("waiting"), Some(why)) => format!("is on hold: {why}. It starts by itself when there is room"),
        (Some("ended"), _) => format!("has already ended: it {}", run["outcome"].as_str().unwrap_or("ended")),
        (Some("running"), _) => "is running".to_string(),
        _ => "is starting".to_string(),
    };
    format!(
        "relay turn: background run {id}, {}{expected}, {stands}.\n\
         Its output goes to {}.\n\
         Relay tells this session when it ends, with its exit code and its last lines: carry on, or end your turn.\n\
         Look at it: relay q machine.run.get '{{\"run_id\":{id},\"lines\":20}}'\n\
         Wait for it, up to 9 minutes a call: relay q machine.run.get '{{\"run_id\":{id},\"wait_s\":540,\"lines\":20}}'\n\
         Stop it: relay q machine.run.stop '{{\"run_id\":{id}}}'",
        run["what"].as_str().unwrap_or_default(), run["output"].as_str().unwrap_or_default(),
    )
}

/// [`ended`] for a background run, which nobody else would say: tried again while Relay cannot be
/// reached (restarting), for an hour.
async fn run_ended(instance: Instance, actor_override: Option<&str>, turn: Value, run: i64, code: Option<i32>, signal: Option<i32>) {
    let Ok((actor, token)) = actor_from_env(actor_override) else { return };
    let mut request = Request::new(actor, "machine.ended", json!({"turn_id": turn, "run_id": run, "code": code, "signal": signal}));
    if let Some(token) = token {
        request = request.with_token(token);
    }
    let until = Instant::now() + Duration::from_secs(3600);
    // Told to end meanwhile, it ends: what it would have said is lost, and said so by Relay.
    let Ok(mut term) = tokio::signal::unix::signal(tokio::signal::unix::SignalKind::terminate()) else { return };
    while Instant::now() < until {
        let told = async { connect(instance).await?.call(&request, |_| {}).await };
        match tokio::time::timeout(Duration::from_secs(20), told).await {
            Ok(Ok(response)) => {
                if let Some(why) = response.result.as_ref().and_then(|result| result["why"].as_str()) {
                    eprintln!("relay turn: it was ended: {why}");
                }
                return;
            }
            _ => tokio::select! {
                () = tokio::time::sleep(Duration::from_secs(5)) => {}
                _ = term.recv() => return,
            },
        }
    }
}

/// Say how the command ended, so Relay can say why when it was ended rather than finished, and
/// tell the session and the person (D174). Best effort: the command's own exit code stands.
pub async fn ended(instance: Instance, actor_override: Option<&str>, turn: Value, code: Option<i32>, signal: Option<i32>) {
    let Ok((actor, token)) = actor_from_env(actor_override) else { return };
    let mut request = Request::new(actor, "machine.ended", json!({"turn_id": turn, "code": code, "signal": signal}));
    if let Some(token) = token {
        request = request.with_token(token);
    }
    let told = async { connect(instance).await?.call(&request, |_| {}).await };
    if let Ok(Ok(response)) = tokio::time::timeout(Duration::from_secs(10), told).await {
        if let Some(why) = response.result.as_ref().and_then(|result| result["why"].as_str()) {
            eprintln!("relay turn: it was ended: {why}");
        }
    }
}

/// Wait for the turn `payload` asks for, saying why on stderr as `name`. It belongs to this
/// process. Answers its `turn_id`.
pub async fn wait(instance: Instance, actor_override: Option<&str>, payload: &Value, name: &str) -> Result<Value> {
    let (actor, token) = actor_from_env(actor_override)?;
    let mut said = String::new();
    loop {
        match wait_for_turn(&instance.socket_path(), &door_of(instance, |name| std::env::var_os(name)), &actor, &token, payload, name, &mut said).await {
            Ok(turn) => return Ok(turn),
            // What the engine refused stays refused; a connection that went (Relay restarting)
            // comes back, and asking again keeps the same place while the engine remembers it.
            Err(error) if error.downcast_ref::<Exit>().is_some() => return Err(error),
            Err(error) => {
                say(name, &mut said, &format!("Relay cannot be reached, trying again ({error:#})"));
                tokio::time::sleep(Duration::from_secs(5)).await;
            }
        }
    }
}

fn payload(args: &TurnArgs) -> Value {
    let what = args.what.clone().unwrap_or_else(|| {
        let name = Path::new(&args.command[0]).file_name().map(|name| name.to_string_lossy().into_owned());
        name.unwrap_or_else(|| args.command[0].clone())
    });
    json!({
        "what": what, "memory_gb": args.memory, "gpu_gb": args.gpu, "kind": args.kind, "at_once": args.at_once,
        "alone": args.alone, "pid": std::process::id(),
        "command": args.command.iter().map(|word| relay_core::turns::quote(word)).collect::<Vec<_>>().join(" "),
        "cwd": std::env::current_dir().ok(),
    })
}

fn say(name: &str, said: &mut String, text: &str) {
    // The same reason with other numbers is not news.
    let coarse: String = text.chars().filter(|c| !c.is_ascii_digit() && *c != '.').collect();
    if *said != coarse {
        eprintln!("{name}: {text}");
        *said = coarse;
    }
}

async fn wait_for_turn(socket: &Path, door: &Path, actor: &Actor, token: &Option<String>, payload: &Value, name: &str, said: &mut String) -> Result<Value> {
    let mut client = reach(socket, door).await.map_err(|error| if error.is::<Exit>() { error } else { error.context("no engine is answering") })?;
    let mut ask = async |op: &str, payload: Value| -> Result<Value> {
        let mut request = Request::new(actor.clone(), op, payload);
        if let Some(token) = token {
            request = request.with_token(token.clone());
        }
        client.call(&request, |_| {}).await?.into_result().map_err(|error| {
            let hint = error.hint.as_deref().map(|hint| format!(" ({hint})")).unwrap_or_default();
            anyhow::Error::new(Exit(2, format!("{}: {}{hint}", error.code, error.message)))
        })
    };
    let asked = Instant::now();
    // Asked for once: from then on the line is only looked at, which writes nothing and wakes nobody.
    // Noted before each look: a change after it is news, one before it is in what was read.
    let mut looked = relay_core::time::now();
    let mut turn = ask("machine.claim", payload.clone()).await?;
    let id = turn["turn_id"].clone();
    loop {
        if turn["state"] == "running" {
            return Ok(turn["turn_id"].clone());
        }
        let why = turn["why"].as_str().unwrap_or("");
        // A turn that can start does so in the moment after it was asked for; one on hold is
        // said at once, with why.
        let held = !why.is_empty() && why != relay_core::turns::STARTING;
        if held {
            say(name, said, &format!("on hold, number {} in line: {why}. It starts by itself when there is room", turn["position"]));
        } else if asked.elapsed() > Duration::from_secs(2) {
            say(name, said, &format!("waiting, number {} in line", turn["position"]));
        }
        let wait = json!({"events": ["machine.turns.changed", "machine.turn.granted"], "timeout_ms": if held || asked.elapsed() > Duration::from_secs(2) { 30_000 } else { 1_000 }, "since": looked});
        ask("bus.wait", wait).await?;
        looked = relay_core::time::now();
        // One given back meanwhile (`machine.release`, by the person or the session) is not asked
        // for again: that would only stand in line anew.
        turn = in_line(&ask("machine.turns", json!({})).await?, &id).ok_or_else(|| given_back(&id))?;
    }
}

/// Turn `id` as `machine.turns` has it.
pub fn in_line(turns: &Value, id: &Value) -> Option<Value> {
    turns["turns"].as_array()?.iter().find(|turn| turn["turn_id"] == *id).cloned()
}

/// The end of a wait whose turn was given back: refused, so `relay turn` neither runs its command
/// nor asks again.
fn given_back(id: &Value) -> anyhow::Error {
    anyhow::Error::new(Exit(2, format!("turn {id} was given back while it waited (machine.release), so the command did not run; ask again when it should")))
}

/// Wait for `child`, passing on the signals that would otherwise end only this process and leave
/// it running without a turn.
async fn forward_signals(child: &mut tokio::process::Child) -> Result<std::process::ExitStatus> {
    use tokio::signal::unix::{signal, SignalKind};
    let (mut term, mut int, mut hup) = (signal(SignalKind::terminate())?, signal(SignalKind::interrupt())?, signal(SignalKind::hangup())?);
    let mut ended = signal(SignalKind::child())?;
    loop {
        // Which of these arrived, as the number to pass on.
        let number = tokio::select! {
            status = child.wait() => return Ok(status?),
            _ = term.recv() => "TERM",
            _ = int.recv() => "INT",
            _ = hup.recv() => "HUP",
            _ = ended.recv() => {
                relay_core::proc::bury(child.id());
                continue;
            }
        };
        if let Some(pid) = child.id() {
            let _ = tokio::process::Command::new("kill").args([&format!("-{number}"), &pid.to_string()]).status().await;
        }
    }
}

/// The command's own exit code, or 128 and its signal, as a shell reports one.
fn exit_code(status: std::process::ExitStatus) -> u8 {
    use std::os::unix::process::ExitStatusExt;
    status.code().or_else(|| status.signal().map(|signal| 128 + signal)).and_then(|code| u8::try_from(code).ok()).unwrap_or(1)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_build_daemon_is_known_by_a_word_of_its_command_line() {
        for daemon in ["/usr/bin/sccache", "adb -L tcp:5037 fork-server server", "/usr/bin/java -cp x org.gradle.launcher.daemon.bootstrap.GradleDaemon 9.1",
            "dotnet /usr/lib/dotnet/sdk/VBCSCompiler.dll -pipename:x", "git gc --auto"] {
            assert!(stays(daemon), "{daemon}");
        }
        for work in ["/opt/UE/UnrealEditor a.uproject -SessionId=4f1adb7c", "/opt/UE/UnrealEditor /home/x/loadbearing/a.uproject", "sleep 5"] {
            assert!(!stays(work), "{work}");
        }
    }

    #[test]
    fn the_command_line_reads_as_the_request_it_makes() {
        let cli = Cli::parse_from(["relay", "turn", "--memory", "11", "--gpu", "5.2", "--kind", "unreal", "--at-once", "2", "--", "/opt/UE/UnrealEditor", "a.uproject", "--flag"]);
        let Command::Turn(args) = cli.cmd else { panic!("not a turn") };
        assert_eq!(args.command, ["/opt/UE/UnrealEditor", "a.uproject", "--flag"]);
        let asked = payload(&args);
        assert_eq!((&asked["what"], &asked["memory_gb"], &asked["gpu_gb"], &asked["at_once"], &asked["alone"]),
            (&json!("UnrealEditor"), &json!(11.0), &json!(5.2), &json!(2), &json!(false)));
        assert_eq!(asked["pid"], std::process::id());
        assert!(Cli::try_parse_from(["relay", "turn", "--memory", "11"]).is_err(), "a turn runs something");
    }

    /// `--background` says how long, and its answer says where the output goes and how to look,
    /// wait and stop.
    #[test]
    fn a_background_run_says_how_long_and_where_it_stands() {
        let cli = Cli::parse_from(["relay", "turn", "--background", "--expect", "1h30m", "--memory", "10", "--", "Tools/film.sh", "--long"]);
        let Command::Turn(args) = cli.cmd else { panic!("not a turn") };
        assert!(args.background && args.run.is_none());
        assert_eq!(minutes(args.expect.as_deref().unwrap()).unwrap(), 90);
        assert_eq!([minutes("30m").unwrap(), minutes("2h").unwrap(), minutes("45").unwrap(), minutes("90s").unwrap()], [30, 120, 45, 2]);
        assert!(minutes("soon").is_err() && minutes("3x").is_err() && minutes("").is_err());
        assert!(Cli::try_parse_from(["relay", "turn", "--expect", "30m", "--", "x"]).is_err(), "--expect is for --background");
        let run = json!({"run_id": 7, "what": "the film", "state": "waiting", "why": "needs 10.0 GB of memory and 4.0 GB is to spare", "output": "/d/runs/7/output.log"});
        let said = started(&run, Some(90));
        assert!(said.starts_with("relay turn: background run 7, the film (expected to take about 1h 30m), is on hold: needs 10.0 GB"), "{said}");
        assert!(said.contains("Its output goes to /d/runs/7/output.log.") && said.contains(r#"relay q machine.run.get '{"run_id":7,"wait_s":540,"lines":20}'"#), "{said}");
    }

    #[test]
    fn priority_mail_reaches_a_working_claude_through_its_hooks() {
        let told = added_context(Some("PostToolUse"), Some(2), None).unwrap();
        assert_eq!(told["hookSpecificOutput"]["hookEventName"], "PostToolUse");
        assert!(told["hookSpecificOutput"]["additionalContext"].as_str().unwrap().contains("2 unread"));
        // Claude Code refuses added context from the others.
        assert!(added_context(Some("Stop"), Some(2), Some("x")).is_none() && added_context(None, Some(2), None).is_none() && added_context(Some("PostToolUse"), None, None).is_none());
    }

    /// A turn given back while it waited is no longer in `machine.turns`: the wait ends there.
    #[test]
    fn a_turn_given_back_is_not_in_line() {
        let turns = json!({"turns": [{"turn_id": 3, "state": "waiting"}, {"turn_id": 4, "state": "running"}]});
        assert_eq!(in_line(&turns, &json!(4)).unwrap()["state"], "running");
        assert!(in_line(&turns, &json!(3)).is_some() && in_line(&turns, &json!(5)).is_none() && in_line(&json!({}), &json!(3)).is_none());
    }

    #[test]
    fn the_same_reason_is_said_once() {
        let mut said = String::new();
        say("relay turn", &mut said, "needs 8.0 GB and 7.1 GB is to spare");
        let first = said.clone();
        say("relay turn", &mut said, "needs 8.0 GB and 6.4 GB is to spare");
        assert_eq!(said, first);
        say("relay turn", &mut said, "you are playing");
        assert_ne!(said, first);
    }

    #[test]
    fn a_command_ended_by_a_signal_exits_as_a_shell_says() {
        use std::os::unix::process::ExitStatusExt;
        assert_eq!(exit_code(std::process::ExitStatus::from_raw(3 << 8)), 3);
        assert_eq!(exit_code(std::process::ExitStatus::from_raw(9)), 137);
    }

    /// Over a real socket: a second turn of one kind waits, and goes as soon as the first ends.
    #[tokio::test(flavor = "multi_thread", worker_threads = 3)]
    async fn a_turn_waits_for_the_one_before_it() {
        use relay_core::{engine::Engine, socket::SocketServer, store::Store};
        let dir = tempfile::tempdir().unwrap();
        let engine = Engine::new(Instance::Test, Store::open(&dir.path().join("store.db"), false).unwrap());
        let server = SocketServer::start_in(engine.clone(), dir.path().join("run")).await.unwrap();
        let asked = |what: &str, pid: u32| json!({"what": what, "memory_gb": 0.01, "kind": "unreal", "at_once": 1, "pid": pid});
        // A process of its own: the same one asking again would be the same turn.
        let mut other = tokio::process::Command::new("sleep").arg("60").kill_on_drop(true).spawn().unwrap();
        let claim = Request::new(Actor::User, "machine.claim", asked("the first", other.id().unwrap()));
        let first = engine.dispatch(claim, relay_core::engine::Door::InProcess).into_result().unwrap();

        let looking = engine.clone();
        let looker = tokio::task::spawn_blocking(move || for _ in 0..200 {
            relay_core::turns::look(&looking);
            std::thread::sleep(Duration::from_millis(25));
        });
        let socket = server.path.clone();
        let payload = asked("the second", std::process::id());
        let second = tokio::spawn(async move { wait_for_turn(&socket, Path::new("/no/door"), &Actor::User, &None, &payload, "t", &mut String::new()).await });
        tokio::time::sleep(Duration::from_millis(1500)).await;
        assert!(!second.is_finished(), "it went while the first still ran");
        // It stands in line without asking again and again, which wrote a row each time and woke
        // everyone else who waits: thousands an hour, on the engine's one store.
        let claims = engine.dispatch(Request::new(Actor::User, "audit.list", json!({"op_prefix": "machine.claim"})), relay_core::engine::Door::InProcess).into_result().unwrap();
        assert_eq!(claims["rows"].as_array().unwrap().len(), 2, "one each");
        let release = Request::new(Actor::User, "machine.release", json!({"turn_id": first["turn_id"]}));
        engine.dispatch(release, relay_core::engine::Door::InProcess).into_result().unwrap();
        tokio::time::timeout(Duration::from_secs(3), second).await.expect("woken when the first ended").unwrap().unwrap();

        // A waiting turn the person gives back ends its wait: it is not asked for again.
        let mut third = tokio::process::Command::new("sleep").arg("60").kill_on_drop(true).spawn().unwrap();
        let (socket, payload) = (server.path.clone(), asked("the third", third.id().unwrap()));
        let waiter = tokio::spawn(async move { wait_for_turn(&socket, Path::new("/no/door"), &Actor::User, &None, &payload, "t", &mut String::new()).await });
        let line = || {
            let turns = engine.dispatch(Request::new(Actor::User, "machine.turns", json!({})), relay_core::engine::Door::InProcess).into_result().unwrap();
            turns["turns"].as_array().unwrap().iter().filter(|turn| !turn["position"].is_null()).map(|turn| turn["turn_id"].as_i64().unwrap()).collect::<Vec<_>>()
        };
        let waits = tokio::time::timeout(Duration::from_secs(3), async { loop {
            if let [one] = line()[..] { break one }
            tokio::time::sleep(Duration::from_millis(20)).await;
        } }).await.expect("the third stands in line");
        let release = Request::new(Actor::User, "machine.release", json!({"turn_id": waits}));
        engine.dispatch(release, relay_core::engine::Door::InProcess).into_result().unwrap();
        let ended = tokio::time::timeout(Duration::from_secs(3), waiter).await.expect("the wait ends once it is given back").unwrap();
        let exit = ended.unwrap_err();
        assert!(exit.downcast_ref::<Exit>().is_some_and(|exit| exit.1.contains("was given back")), "{exit:#}");
        tokio::time::sleep(Duration::from_millis(100)).await;
        assert!(line().is_empty(), "nothing stands in line for it anew");
        third.kill().await.unwrap();

        // What the engine refuses ends the wait, rather than being asked again for ever.
        let refused = wait_for_turn(&server.path, Path::new("/no/door"), &Actor::User, &None, &json!({"what": "x", "memory_gb": 1e6}), "t", &mut String::new()).await;
        assert!(refused.unwrap_err().downcast_ref::<Exit>().is_some());
        looker.abort();
        other.kill().await.unwrap();
    }
}

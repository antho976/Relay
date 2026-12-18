//! `relay turn -- command`: wait for a turn on the machine (`machine.claim`, BUS.md §10), run the
//! command, and give the turn back when it ends, however it ends: the turn belongs to this
//! process, and the engine looks for it.
//!
//! Says why it waits on stderr, once per reason, so an agent that started it in the background
//! reads what it is waiting for and not a line every few seconds.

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
    /// The command to run
    #[arg(last = true, required = true)]
    command: Vec<String>,
}

pub async fn run(instance: Instance, actor_override: Option<&str>, args: TurnArgs) -> Result<u8> {
    let turn = wait(instance, actor_override, &payload(&args), "relay turn").await?;
    eprintln!("relay turn: go");
    let (program, rest) = args.command.split_first().expect("clap requires a command");
    let mut child = match tokio::process::Command::new(program).args(rest).spawn() {
        Ok(child) => child,
        Err(error) => return Err(anyhow::Error::new(Exit(127, format!("running {program}: {error}")))),
    };
    let status = forward_signals(&mut child).await?;
    use std::os::unix::process::ExitStatusExt;
    ended(instance, actor_override, turn, status.code(), status.signal()).await;
    Ok(exit_code(status))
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
        match wait_for_turn(&instance.socket_path(), &actor, &token, payload, name, &mut said).await {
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

async fn wait_for_turn(socket: &Path, actor: &Actor, token: &Option<String>, payload: &Value, name: &str, said: &mut String) -> Result<Value> {
    let mut client = Client::connect(socket).await.context("no engine is answering").map_err(walled_in)?;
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
    loop {
        // Asking again is the same turn: its answer says whether it runs now.
        let turn = ask("machine.claim", payload.clone()).await?;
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
        let wait = json!({"events": ["machine.turns.changed", "machine.turn.granted"], "timeout_ms": if held || asked.elapsed() > Duration::from_secs(2) { 30_000 } else { 1_000 }, "since": turn["asked_at"]});
        ask("bus.wait", wait).await?;
    }
}

/// Wait for `child`, passing on the signals that would otherwise end only this process and leave
/// it running without a turn.
async fn forward_signals(child: &mut tokio::process::Child) -> Result<std::process::ExitStatus> {
    use tokio::signal::unix::{signal, SignalKind};
    let (mut term, mut int, mut hup) = (signal(SignalKind::terminate())?, signal(SignalKind::interrupt())?, signal(SignalKind::hangup())?);
    loop {
        // Which of these arrived, as the number to pass on.
        let number = tokio::select! {
            status = child.wait() => return Ok(status?),
            _ = term.recv() => "TERM",
            _ = int.recv() => "INT",
            _ = hup.recv() => "HUP",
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

    #[test]
    fn priority_mail_reaches_a_working_claude_through_its_hooks() {
        let told = mail_context(Some("PostToolUse"), 2).unwrap();
        assert_eq!(told["hookSpecificOutput"]["hookEventName"], "PostToolUse");
        assert!(told["hookSpecificOutput"]["additionalContext"].as_str().unwrap().contains("2 unread"));
        // Claude Code refuses added context from the others.
        assert!(mail_context(Some("Stop"), 2).is_none() && mail_context(None, 2).is_none());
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
        let second = tokio::spawn(async move { wait_for_turn(&socket, &Actor::User, &None, &payload, "t", &mut String::new()).await });
        tokio::time::sleep(Duration::from_millis(1500)).await;
        assert!(!second.is_finished(), "it went while the first still ran");
        let release = Request::new(Actor::User, "machine.release", json!({"turn_id": first["turn_id"]}));
        engine.dispatch(release, relay_core::engine::Door::InProcess).into_result().unwrap();
        tokio::time::timeout(Duration::from_secs(3), second).await.expect("woken when the first ended").unwrap().unwrap();

        // What the engine refuses ends the wait, rather than being asked again for ever.
        let refused = wait_for_turn(&server.path, &Actor::User, &None, &json!({"what": "x", "memory_gb": 1e6}), "t", &mut String::new()).await;
        assert!(refused.unwrap_err().downcast_ref::<Exit>().is_some());
        looker.abort();
        other.kill().await.unwrap();
    }
}

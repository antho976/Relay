//! A turn on the machine (D170) for a program a plugin tool starts: the Unreal editor, a film, a
//! headless test run. `relay turn` is this for a shell; the plugin servers are synchronous and have
//! no shell, and an editor outlives the call that starts it.

use anyhow::{bail, Result};
use relay_bus::{Actor, Request};
use relay_core::socket::Client;
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::time::{Duration, Instant};

/// What a program takes at its largest, in GB.
#[derive(Clone, Copy)]
pub struct Size {
    pub memory: f64,
    pub gpu: f64,
}

impl Size {
    /// `memory_gb` and `gpu_gb` of a call to start Unreal on the project in `root`, or what
    /// `which` of its programs ("editor", "film") took there before ([`remember`]).
    pub fn unreal(args: &Value, root: &Path, which: &str) -> Size {
        let memory = args["memory_gb"].as_f64().or_else(|| took(&record(root), which)).unwrap_or(UNREAL_GB);
        Size { memory, gpu: args["gpu_gb"].as_f64().unwrap_or(5.5) }
    }
}

/// Memory Unreal is given room for in a project it was not measured in yet: a small one's editor
/// peaks at about 5 GB, a large one's at 8 to 10, which the next start then asks for.
const UNREAL_GB: f64 = 6.0;
/// How many of the last runs are remembered: the largest of them is what the next is taken to need.
const RUNS: usize = 5;

/// Where a project's peaks are kept: `{"editor": [5.2], "film": [6.1, 6.4]}`, in GB, newest last.
fn record(root: &Path) -> PathBuf {
    root.join("Saved/Relay/memory.json")
}

fn peaks(record: &Path) -> Value {
    std::fs::read(record).ok().and_then(|raw| serde_json::from_slice(&raw).ok()).filter(Value::is_object).unwrap_or_else(|| json!({}))
}

/// What `which` took at its largest of late, and a fifth more, 1.5 GB at most, for what it did not do then.
fn took(record: &Path, which: &str) -> Option<f64> {
    let most = peaks(record)[which].as_array()?.iter().filter_map(Value::as_f64).filter(|gb| gb.is_finite()).fold(0.0, f64::max);
    (most > 0.5).then(|| ((most + (most * 0.2).min(1.5)) * 10.0).ceil() / 10.0)
}

/// Notes that `which` took `gb` at its largest in the project in `root`.
pub fn remember(root: &Path, which: &str, gb: f64) {
    if !(gb.is_finite() && gb > 0.5) {
        return;
    }
    let (record, mut all) = (record(root), peaks(&record(root)));
    let mut runs: Vec<f64> = all[which].as_array().into_iter().flatten().filter_map(Value::as_f64).collect();
    runs.push((gb * 10.0).round() / 10.0);
    all[which] = json!(runs[runs.len().saturating_sub(RUNS)..]);
    let _ = record.parent().map(std::fs::create_dir_all);
    let _ = std::fs::write(record, all.to_string());
}

/// The most memory process `pid` has held, in GB, what was swapped out included.
pub fn peak_gb(pid: u32) -> Option<f64> {
    peak_of(&std::fs::read_to_string(format!("/proc/{pid}/status")).ok()?)
}

fn peak_of(status: &str) -> Option<f64> {
    let kb = |key: &str| status.lines().find_map(|line| line.strip_prefix(key)?.split_whitespace().next()?.parse::<f64>().ok());
    Some(kb("VmHWM:")?.max(kb("VmRSS:").unwrap_or(0.0) + kb("VmSwap:").unwrap_or(0.0)) / 1024.0 / 1024.0)
}

/// A turn, or why there is none. Given back when dropped, unless it was handed over.
pub struct Held {
    id: Option<Value>,
    ask: Value,
    /// Why the program starts without one.
    pub note: Option<String>,
}

/// Wait for room for `what`. Outside a Relay session, or with no engine to ask, there is no line to
/// stand in and the program starts as it is; a wait longer than `wait` is refused.
pub fn take(what: &str, size: Size, wait: Duration) -> Result<Held> {
    let ask = json!({"what": what, "memory_gb": size.memory, "gpu_gb": size.gpu, "kind": "unreal", "pid": std::process::id()});
    let none = |note: Option<String>| Held { id: None, ask: ask.clone(), note };
    if cfg!(test) || std::env::var("RELAY_SESSION").ok().is_none_or(|s| s.is_empty()) {
        return Ok(none(None));
    }
    let until = Instant::now() + wait;
    let me = std::env::var("RELAY_SESSION").unwrap_or_default();
    // The call's own stop (`proc::stoppable`), read on the bus's thread.
    let stop = relay_core::proc::stop_flag();
    let stopped = || stop.as_ref().is_some_and(|stop| stop.load(std::sync::atomic::Ordering::Relaxed));
    let answer = on_bus(async |bus: &mut Bus| {
        // One the session took itself, with machine.claim, for this very program.
        let turns = bus.ask("machine.turns", json!({})).await?;
        let own = turns["turns"].as_array().into_iter().flatten()
            .find(|t| t["session"] == me.as_str() && t["state"] == "running" && t["kind"] == "unreal" && !t["expires_in_s"].is_null());
        if let Some(own) = own {
            return Ok(Ok(own["turn_id"].clone()));
        }
        let mut turn = bus.ask("machine.claim", ask.clone()).await?;
        let id = turn["turn_id"].clone();
        loop {
            if turn["state"] == "running" {
                return Ok(Ok(turn["turn_id"].clone()));
            }
            if stopped() {
                let _ = bus.ask("machine.release", json!({"turn_id": id})).await;
                return Ok(Err(format!("not started: the call was stopped while {what} waited for its turn")));
            }
            if Instant::now() >= until {
                let _ = bus.ask("machine.release", json!({"turn_id": turn["turn_id"]})).await;
                let why = turn["why"].as_str().unwrap_or("the machine is busy");
                return Ok(Err(format!("not started: there was no room for {what} in {} s ({why}). machine.turns shows who runs and who waits; try again later, or wait with bus.wait on machine.turns.changed.", wait.as_secs())));
            }
            bus.ask("bus.wait", json!({"events": ["machine.turns.changed", "machine.turn.granted"], "timeout_ms": 1000})).await?;
            // Only looked at, which wakes nobody else who waits. One given back (`machine.release`)
            // is not asked for again, which would only stand in line anew.
            match crate::turn::in_line(&bus.ask("machine.turns", json!({})).await?, &id) {
                Some(now) => turn = now,
                None => return Ok(Err(format!("not started: turn {id} was given back while {what} waited for it (machine.release); ask again when it should run"))),
            }
        }
    });
    match answer {
        Ok(Ok(id)) => Ok(Held { id: Some(id), ask, note: None }),
        Ok(Err(why)) => bail!("{why}"),
        Err(error) => Ok(none(Some(format!("started without a turn on the machine, so other sessions do not know of it: {error:#}")))),
    }
}

impl Held {
    /// The program runs and outlives this call: the turn is its own from here, and ends with it.
    pub fn hand_to(mut self, pid: u32) -> Option<String> {
        let Some(id) = self.id.take() else { return self.note.take() };
        let mut ask = self.ask.take();
        ask["turn_id"] = id.clone();
        ask["pid"] = json!(pid);
        match on_bus(async |bus: &mut Bus| bus.ask("machine.claim", ask.clone()).await) {
            Ok(_) => None,
            Err(error) => {
                self.id = Some(id);
                Some(format!("it runs without a turn on the machine, so other sessions do not know of it: {error:#}"))
            }
        }
    }
}

impl Drop for Held {
    fn drop(&mut self) {
        if let Some(id) = self.id.take() {
            let _ = on_bus(async |bus: &mut Bus| bus.ask("machine.release", json!({"turn_id": id})).await);
        }
    }
}

struct Bus {
    client: Client,
    actor: Actor,
    token: Option<String>,
}

impl Bus {
    async fn ask(&mut self, op: &str, payload: Value) -> Result<Value> {
        let mut request = Request::new(self.actor.clone(), op, payload);
        if let Some(token) = &self.token {
            request = request.with_token(token.clone());
        }
        let answer = tokio::time::timeout(Duration::from_secs(20), self.client.call(&request, |_| {})).await
            .map_err(|_| anyhow::anyhow!("{op} did not answer"))??;
        answer.into_result().map_err(|error| anyhow::anyhow!("{}: {}", error.code, error.message))
    }
}

/// On a thread of its own, clear of any runtime the caller is inside.
fn on_bus<T: Send>(work: impl AsyncFnOnce(&mut Bus) -> Result<T> + Send) -> Result<T> {
    std::thread::scope(|scope| {
        scope.spawn(|| {
            tokio::runtime::Builder::new_current_thread().enable_all().build()?.block_on(async {
                let (actor, token) = crate::actor_from_env(None)?;
                let client = crate::connect(crate::mcp::plugin_instance()?).await?;
                work(&mut Bus { client, actor, token }).await
            })
        }).join()
    }).map_err(|_| anyhow::anyhow!("asking for a turn panicked"))?
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn unreal_asks_for_what_it_took_in_this_project_before() {
        let dir = tempfile::tempdir().unwrap();
        let asks = |which: &str| Size::unreal(&json!({}), dir.path(), which).memory;
        assert_eq!(asks("editor"), UNREAL_GB, "nothing known yet");
        remember(dir.path(), "editor", 5.0);
        assert_eq!((asks("editor"), asks("film")), (6.0, UNREAL_GB));
        // A large project's asks for as much as it needs, and what the call says stands.
        remember(dir.path(), "editor", 9.5);
        assert_eq!(asks("editor"), 11.0);
        assert_eq!(Size::unreal(&json!({"memory_gb": 4, "gpu_gb": 3}), dir.path(), "editor").memory, 4.0);
        // Only the last few runs count, and nonsense never does.
        remember(dir.path(), "editor", 0.0);
        remember(dir.path(), "editor", f64::NAN);
        for _ in 0..RUNS { remember(dir.path(), "editor", 3.0); }
        assert_eq!(asks("editor"), 3.6);
        std::fs::write(record(dir.path()), "not json").unwrap();
        assert_eq!(asks("editor"), UNREAL_GB);
    }

    #[test]
    fn a_programs_peak_counts_what_was_swapped_out() {
        assert_eq!(peak_of("VmHWM:\t 5242880 kB\nVmRSS:\t 2097152 kB\nVmSwap:\t 2097152 kB\n"), Some(5.0));
        assert_eq!(peak_of("VmHWM:\t 3145728 kB\nVmRSS:\t 3145728 kB\nVmSwap:\t 3145728 kB\n"), Some(6.0));
        assert_eq!(peak_of("Name:\tzombie\n"), None);
        assert!(peak_gb(std::process::id()).is_some_and(|gb| gb > 0.0));
    }
}

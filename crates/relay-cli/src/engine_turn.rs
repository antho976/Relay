//! A turn on the machine (D170) for a program a plugin tool starts: the Unreal editor, a film, a
//! headless test run. `relay turn` is this for a shell; the plugin servers are synchronous and have
//! no shell, and an editor outlives the call that starts it.

use anyhow::{bail, Result};
use relay_bus::{Actor, Request};
use relay_core::socket::Client;
use serde_json::{json, Value};
use std::time::{Duration, Instant};

/// What a program takes at its largest, in GB.
#[derive(Clone, Copy)]
pub struct Size {
    pub memory: f64,
    pub gpu: f64,
}

impl Size {
    /// `memory_gb` and `gpu_gb` of a call, or what such a program takes as a rule.
    pub fn from(args: &Value, memory: f64, gpu: f64) -> Size {
        Size { memory: args["memory_gb"].as_f64().unwrap_or(memory), gpu: args["gpu_gb"].as_f64().unwrap_or(gpu) }
    }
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
    let answer = on_bus(async |bus: &mut Bus| {
        // One the session took itself, with machine.claim, for this very program.
        let turns = bus.ask("machine.turns", json!({})).await?;
        let own = turns["turns"].as_array().into_iter().flatten()
            .find(|t| t["session"] == me.as_str() && t["state"] == "running" && t["kind"] == "unreal" && !t["expires_in_s"].is_null());
        if let Some(own) = own {
            return Ok(Ok(own["turn_id"].clone()));
        }
        let mut turn = bus.ask("machine.claim", ask.clone()).await?;
        loop {
            if turn["state"] == "running" {
                return Ok(Ok(turn["turn_id"].clone()));
            }
            if Instant::now() >= until {
                let _ = bus.ask("machine.release", json!({"turn_id": turn["turn_id"]})).await;
                return Ok(Err(turn["why"].as_str().unwrap_or("the machine is busy").to_string()));
            }
            bus.ask("bus.wait", json!({"events": ["machine.turns.changed", "machine.turn.granted"], "timeout_ms": 1000})).await?;
            // Asking again is the same turn.
            turn = bus.ask("machine.claim", ask.clone()).await?;
        }
    });
    match answer {
        Ok(Ok(id)) => Ok(Held { id: Some(id), ask, note: None }),
        Ok(Err(why)) => bail!("not started: there was no room for {what} in {} s ({why}). machine.turns shows who runs and who waits; try again later, or wait with bus.wait on machine.turns.changed.", wait.as_secs()),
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

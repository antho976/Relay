//! Claude Code's own list of models, for `provider.list` (D182): read from its answer to a
//! stream's `initialize`, which it gives before any conversation and which spends nothing.
//!
//! Kept in memory. Read in the background the first time it is needed and again when the
//! installed Claude Code is another file (its path, size or time changed: an update, another
//! binary), which is looked at when `provider.list` is asked and when a chat starts, never on a
//! clock. A read that fails or is slow leaves the last list; `provider.changed` says a new one.

use crate::engine::Engine;
use relay_bus::types::{Provider, ProviderInfo, ProviderModel};
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Mutex, MutexGuard};
use std::time::{Duration, Instant, SystemTime};

/// What is asked: `initialize`, and nothing after it. Stdin then closes and Claude Code leaves.
const ASK: &[u8] = b"{\"type\":\"control_request\",\"request_id\":\"relay-models\",\"request\":{\"subtype\":\"initialize\"}}\n";
/// A cold start with the person's hooks takes a second or two; past this the read is given up.
const TIMEOUT: Duration = Duration::from_secs(20);
/// A read that failed is tried again on the next ask after this long, not on every ask.
const RETRY: Duration = Duration::from_secs(600);

/// The installed binary as a file: where it leads, its size and its time.
type Stamp = (PathBuf, u64, Option<SystemTime>);

#[derive(Default)]
struct State {
    known: Vec<ProviderModel>,
    /// The binary last read, or being read.
    read: Option<Stamp>,
    reading: bool,
    failed: Option<Instant>,
}

pub struct Models {
    /// A test engine reads none unless asked to ([`Models::turn_on`]): its stand-in agents may
    /// count how often they are started.
    on: AtomicBool,
    state: Mutex<State>,
}

impl Models {
    pub fn new(on: bool) -> Self {
        Models { on: AtomicBool::new(on), state: Mutex::default() }
    }
    /// Read models on this engine too (a test's or a stage's, whose stand-in answers `initialize`).
    pub fn turn_on(&self) {
        self.on.store(true, Ordering::Relaxed);
    }
    pub fn known(&self) -> Vec<ProviderModel> {
        lock(&self.state).known.clone()
    }
}

fn lock(state: &Mutex<State>) -> MutexGuard<'_, State> {
    state.lock().unwrap_or_else(|e| e.into_inner())
}

fn stamp(path: &Path) -> Option<Stamp> {
    let real = std::fs::canonicalize(path).ok()?;
    let meta = std::fs::metadata(&real).ok()?;
    Some((real, meta.len(), meta.modified().ok()))
}

/// Gives Claude's entry the models known, and reads them in the background when none were read
/// for the binary it names. Answers at once with what is known meanwhile.
pub(crate) fn fill(engine: &Engine, providers: &mut [ProviderInfo]) {
    for info in providers.iter_mut().filter(|info| info.provider == Provider::Claude) {
        if let Some(path) = info.path.as_deref().filter(|_| info.installed) {
            check(engine, Path::new(path));
        }
        info.models = engine.provider_models.known();
    }
}

/// Reads Claude Code's models in the background when the binary at `path` is not the one last
/// read (or the last read failed a while ago). Costs a `stat` otherwise.
pub(crate) fn check(engine: &Engine, path: &Path) {
    let models = &engine.provider_models;
    if !models.on.load(Ordering::Relaxed) {
        return;
    }
    let Some(now) = stamp(path) else { return };
    {
        let mut state = lock(&models.state);
        let again = state.failed.is_some_and(|at| at.elapsed() >= RETRY);
        if state.reading || (state.read.as_ref() == Some(&now) && !again) {
            return;
        }
        (state.reading, state.read) = (true, Some(now));
    }
    let Some(owned) = engine.arc() else {
        lock(&models.state).reading = false;
        return;
    };
    let path = path.to_path_buf();
    let spawned = std::thread::Builder::new().name("provider-models".into()).spawn(move || {
        let engine = owned;
        let read = read(&path);
        let changed = {
            let mut state = lock(&engine.provider_models.state);
            state.reading = false;
            match read {
                Some(list) => {
                    state.failed = None;
                    let changed = state.known != list;
                    state.known = list;
                    changed
                }
                None => {
                    state.failed = Some(Instant::now());
                    false
                }
            }
        };
        if changed {
            engine.emit_system("provider.changed", json!({"provider": "claude"}));
        }
    });
    if spawned.is_err() {
        lock(&models.state).reading = false;
    }
}

/// Asks the binary at `path` for its models, in an empty folder of its own; `None` when it did
/// not answer with them in time.
pub(crate) fn read(path: &Path) -> Option<Vec<ProviderModel>> {
    let dir = tempfile::Builder::new().prefix("relay-models-").tempdir().ok()?;
    let mut command = Command::new(path);
    // Only the empty folder's own settings: the person's hooks (SessionStart and the rest) are not
    // run for a read that starts no conversation, and the list does not depend on them.
    command.args(["-p", "--setting-sources", "project", "--input-format", "stream-json", "--output-format", "stream-json", "--verbose"]).current_dir(dir.path());
    let output = crate::proc::output_with_input(&mut command, ASK, TIMEOUT).ok()??;
    let list = answered(&String::from_utf8_lossy(&output.stdout));
    if list.is_none() {
        tracing::debug!(path = %path.display(), "Claude Code did not list its models");
    }
    list
}

/// The models in the `initialize` answer among what Claude Code printed.
pub(crate) fn answered(stdout: &str) -> Option<Vec<ProviderModel>> {
    stdout.lines().filter_map(|line| serde_json::from_str::<Value>(line).ok())
        .find(|line| line["type"] == "control_response" && line["response"]["request_id"] == "relay-models")
        .and_then(|line| line["response"]["response"]["models"].as_array().map(|models| models.iter().filter_map(model).collect()))
}

fn model(raw: &Value) -> Option<ProviderModel> {
    let value = raw["value"].as_str().filter(|value| !value.is_empty())?.to_string();
    let text = |key: &str| raw[key].as_str().filter(|text| !text.is_empty()).map(str::to_string);
    let efforts = if raw["supportsEffort"] == true {
        raw["supportedEffortLevels"].as_array().into_iter().flatten().filter_map(|level| level.as_str().map(str::to_string)).collect()
    } else {
        Vec::new()
    };
    let resolved = text("resolvedModel");
    let name = text("displayName").unwrap_or_else(|| value.clone());
    let name = resolved.as_deref().and_then(|model| versioned(&name, model)).unwrap_or(name);
    Some(ProviderModel { name, model: resolved, efforts, more: raw["overflow"] == true, value })
}

/// "Opus" with the version its full id has, `claude-opus-5-6`: "Opus 5.6". Claude Code names its main
/// choices by family alone since 2.1.354, and a chat that says "Opus" does not say which one it
/// runs on. `None` for a name that says it already, or one that is no family ("Default").
fn versioned(name: &str, model: &str) -> Option<String> {
    let version = model.strip_prefix("claude-")?.strip_prefix(&name.to_ascii_lowercase())?.strip_prefix('-')?;
    let parts: Vec<&str> = version.split('-').take_while(|part| (1..=2).contains(&part.len()) && part.bytes().all(|c| c.is_ascii_digit())).collect();
    (!parts.is_empty()).then(|| format!("{name} {}", parts.join(".")))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_family_alone_is_named_with_the_version_it_stands_for() {
        // As Claude Code 2.1.354 lists them.
        let line = serde_json::to_string(&json!({"type":"control_response","response":{"subtype":"success","request_id":"relay-models","response":{"models":[
            {"value":"default","resolvedModel":"claude-opus-5-6","displayName":"Default (recommended)"},
            {"value":"opus","resolvedModel":"claude-opus-5-6","displayName":"Opus"},
            {"value":"fable","resolvedModel":"claude-fable-5-2","displayName":"Fable"},
            {"value":"sonnet","resolvedModel":"claude-sonnet-5-6","displayName":"Sonnet"},
            {"value":"haiku","resolvedModel":"claude-haiku-4-5-20251001","displayName":"Haiku"},
            {"value":"opus[1m]","displayName":"Opus"}]}}})).unwrap();
        let names: Vec<String> = answered(&line).unwrap().into_iter().map(|model| model.name).collect();
        assert_eq!(names, ["Default (recommended)", "Opus 5.6", "Fable 5.2", "Sonnet 5.6", "Haiku 4.5", "Opus"]);
        assert_eq!(versioned("Opus 5.5", "claude-opus-5-5"), None, "said already");
    }

    #[test]
    fn the_initialize_answer_gives_each_model_its_name_id_and_efforts() {
        let printed = [
            r#"{"type":"system","subtype":"hook_started"}"#,
            "not json",
            r#"{"type":"control_response","response":{"subtype":"success","request_id":"other","response":{"models":[{"value":"x"}]}}}"#,
            r#"{"type":"control_response","response":{"subtype":"success","request_id":"relay-models","response":{"models":[
                {"value":"default","resolvedModel":"claude-opus-5-5","displayName":"Default (recommended)","supportsEffort":true,"supportedEffortLevels":["low","high"]},
                {"value":"fable","resolvedModel":"claude-fable-5-2","displayName":"Fable 5.2","supportsEffort":true,"supportedEffortLevels":["low","medium","high","xhigh","max"]},
                {"value":"claude-haiku-4-5-20251001","resolvedModel":"claude-haiku-4-5-20251001","displayName":"Haiku 4.5","overflow":true},
                {"displayName":"no value"}]}}}"#,
        ].map(|line| line.replace('\n', "")).join("\n");
        let models = answered(&printed).unwrap();
        assert_eq!(models.len(), 3);
        assert_eq!(models[1], ProviderModel { value: "fable".into(), name: "Fable 5.2".into(), model: Some("claude-fable-5-2".into()),
            efforts: ["low", "medium", "high", "xhigh", "max"].map(String::from).to_vec(), more: false });
        assert_eq!((models[2].name.as_str(), models[2].efforts.is_empty(), models[2].more), ("Haiku 4.5", true, true));
        assert_eq!(models[0].model.as_deref(), Some("claude-opus-5-5"));
        assert!(answered("{\"type\":\"result\"}").is_none());
    }
}

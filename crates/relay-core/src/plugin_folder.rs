//! Plugin texts from a folder instead of from the engine (D176): `plugins.dir` names one, such as a
//! checkout's `plugins/`, and an edit there reaches every running session's skill folders at once,
//! without building or restarting Relay.
//!
//! Only texts come from it: skills with their scripts, docs, the standing instructions and the
//! version. What the engine itself runs or is told by a plugin (its MCP servers, the video kit's
//! runtime, where its agents work) stays the one it was built with, whatever the folder says. A
//! plugin whose folder is missing or does not read is the built-in one.

use crate::engine::Engine;
use crate::plugins::{self, BundledPlugin, Loaded};
use anyhow::{Context, Result};
use notify::{RecursiveMode, Watcher};
use std::path::{Path, PathBuf};
use std::sync::mpsc::{channel, RecvTimeoutError, Sender};
use std::sync::{Arc, OnceLock};
use std::time::Duration;

pub const SETTING: &str = "plugins.dir";
/// An editor writes a file in several steps, and an agent several files.
const SETTLE: Duration = Duration::from_millis(400);
const MOST_FILES: usize = 4000;
const LARGEST_FILE: u64 = 4 * 1024 * 1024;

static NUDGE: OnceLock<Sender<()>> = OnceLock::new();

/// The setting may have changed.
pub fn nudge() {
    if let Some(worker) = NUDGE.get() {
        let _ = worker.send(());
    }
}

/// Use the folder that is set, then follow it and the setting. The first reading is done when this
/// returns, so what is written at start is already right.
pub fn spawn(engine: &Arc<Engine>) {
    let (nudge, nudged) = channel();
    if NUDGE.set(nudge.clone()).is_err() {
        return;
    }
    let mut dir = set_dir(engine);
    let mut watcher = dir.as_deref().and_then(|dir| watch(dir, &nudge));
    take(dir.as_deref());
    let weak = Arc::downgrade(engine);
    let worker = move || loop {
        if nudged.recv().is_err() {
            return;
        }
        loop {
            match nudged.recv_timeout(SETTLE) {
                Ok(()) => {}
                Err(RecvTimeoutError::Timeout) => break,
                Err(RecvTimeoutError::Disconnected) => return,
            }
        }
        let Some(engine) = weak.upgrade() else { return };
        let now = set_dir(&engine);
        if now != dir || watcher.is_none() {
            dir = now;
            watcher = dir.as_deref().and_then(|dir| watch(dir, &nudge));
        }
        let changed = take(dir.as_deref());
        if !changed.is_empty() {
            tracing::info!(plugins = changed.join(", "), "plugin texts changed");
            crate::skills::refresh_all(&engine);
            for id in changed {
                engine.emit_system("plugin.changed", serde_json::json!({"id": id}));
            }
        }
    };
    if let Err(error) = std::thread::Builder::new().name("plugin-folder".into()).spawn(worker) {
        tracing::warn!(%error, "the plugin folder is not followed");
    }
}

fn set_dir(engine: &Engine) -> Option<PathBuf> {
    let conn = engine.store.lock();
    let raw: String = conn.prepare_cached("SELECT value FROM settings WHERE path=?1").ok()?.query_row([SETTING], |row| row.get(0)).ok()?;
    serde_json::from_str::<Option<String>>(&raw).ok()?.filter(|dir| !dir.trim().is_empty()).map(PathBuf::from)
}

fn watch(dir: &Path, nudge: &Sender<()>) -> Option<notify::RecommendedWatcher> {
    let nudge = nudge.clone();
    let watching = notify::recommended_watcher(move |event: notify::Result<notify::Event>| {
        if !matches!(event, Ok(notify::Event { kind: notify::EventKind::Access(_), .. })) {
            let _ = nudge.send(());
        }
    }).and_then(|mut watcher| watcher.watch(dir, RecursiveMode::Recursive).map(|()| watcher));
    watching.map_err(|error| tracing::warn!(dir = %dir.display(), %error, "the plugin folder cannot be watched")).ok()
}

/// Put the folder's plugins in use; the ids of those that are other than before.
fn take(dir: Option<&Path>) -> Vec<String> {
    let before = plugins::all();
    let now = overlay(dir, before);
    let changed: Vec<String> = now.iter().zip(before).filter(|(now, before)| now.bundle.digest != before.bundle.digest || now.from != before.from).map(|(now, _)| now.id().to_string()).collect();
    if !changed.is_empty() {
        plugins::replace(now);
    }
    changed
}

/// Every built-in plugin, with the texts `dir` has for it. `before` is what is in use: a file that
/// did not change is not kept twice, since what is in use lives as long as the engine.
fn overlay(dir: Option<&Path>, before: &[Loaded]) -> Vec<Loaded> {
    plugins::bundled().iter().map(|built_in| {
        let found = dir.map(|dir| dir.join(built_in.id())).filter(|dir| dir.join("plugin.json").is_file());
        let Some(folder) = found else { return built_in.clone() };
        let before = before.iter().find(|plugin| plugin.id() == built_in.id()).unwrap_or(built_in);
        read(&folder, built_in, before).unwrap_or_else(|error| {
            tracing::warn!(folder = %folder.display(), error = %format!("{error:#}"), "using the built-in plugin instead of this folder's");
            built_in.clone()
        })
    }).collect()
}

fn read(folder: &Path, built_in: &Loaded, before: &Loaded) -> Result<Loaded> {
    let mut paths = Vec::new();
    collect(folder, folder, &mut paths)?;
    let mut files: Vec<(&'static str, &'static [u8])> = built_in.bundle.files.iter().filter(|(path, _)| !is_text(path)).copied().collect();
    for relative in paths.iter().filter(|path| is_text(path)) {
        let path = folder.join(relative);
        let bytes = std::fs::read(&path).with_context(|| format!("reading {}", path.display()))?;
        let known = |plugin: &Loaded| plugin.bundle.files.iter().find(|(name, held)| *name == relative.as_str() && **held == *bytes).copied();
        files.push(known(before).or_else(|| known(built_in)).unwrap_or_else(|| (relative.clone().leak(), bytes.leak())));
    }
    files.sort();
    let digest = digest(&files);
    if digest == before.bundle.digest && before.from.as_deref() == Some(folder) {
        return Ok(before.clone());
    }
    let mut loaded = plugins::load(Box::leak(Box::new(BundledPlugin { id: built_in.bundle.id, digest: digest.leak(), files: files.leak() })))?;
    // What starts programs or moves agents is not a text.
    loaded.manifest.mcp_servers = built_in.manifest.mcp_servers.clone();
    loaded.manifest.default_checkout = built_in.manifest.default_checkout.clone();
    loaded.manifest.detect = built_in.manifest.detect.clone();
    loaded.from = Some(folder.to_path_buf());
    Ok(loaded)
}

fn is_text(path: &str) -> bool {
    path.starts_with("skills/") || path.starts_with("docs/") || !path.contains('/')
}

fn collect(base: &Path, dir: &Path, files: &mut Vec<String>) -> Result<()> {
    for entry in std::fs::read_dir(dir).with_context(|| format!("reading {}", dir.display()))? {
        let entry = entry?;
        let name = entry.file_name().to_string_lossy().into_owned();
        // As build.rs leaves them out; a link could lead anywhere.
        let kind = entry.file_type()?;
        if name.starts_with('.') || name == "__pycache__" || kind.is_symlink() {
            continue;
        }
        if kind.is_dir() {
            collect(base, &entry.path(), files)?;
        } else if kind.is_file() {
            anyhow::ensure!(entry.metadata()?.len() <= LARGEST_FILE, "{} is larger than a plugin's text can be", entry.path().display());
            files.push(entry.path().strip_prefix(base)?.to_string_lossy().into_owned());
            anyhow::ensure!(files.len() <= MOST_FILES, "more than {MOST_FILES} files");
        }
    }
    Ok(())
}

/// As build.rs makes it, so a folder that holds what was built in has the same one.
fn digest(files: &[(&str, &[u8])]) -> String {
    let hash = files.iter().flat_map(|(path, bytes)| path.bytes().chain(bytes.iter().copied()))
        .fold(0xcbf2_9ce4_8422_2325u64, |hash, byte| (hash ^ u64::from(byte)).wrapping_mul(0x0100_0000_01b3));
    format!("{hash:016x}")
}

#[cfg(test)]
mod tests {
    use super::*;

    fn lay_out(plugin: &Loaded, at: &Path) {
        for (path, bytes) in plugin.bundle.files {
            let file = at.join(plugin.id()).join(path);
            std::fs::create_dir_all(file.parent().unwrap()).unwrap();
            std::fs::write(file, bytes).unwrap();
        }
    }
    fn one<'a>(all: &'a [Loaded], id: &str) -> &'a Loaded {
        all.iter().find(|plugin| plugin.id() == id).unwrap()
    }

    #[test]
    fn a_folders_texts_are_used_and_an_edit_is_seen() {
        let dir = tempfile::tempdir().unwrap();
        let built_in = plugins::bundled();
        let unreal = one(built_in, "unreal-engine");
        lay_out(unreal, dir.path());
        let same = overlay(Some(dir.path()), built_in);
        assert_eq!(one(&same, "unreal-engine").bundle.digest, unreal.bundle.digest, "the same files are the same plugin");
        assert_eq!(one(&same, "unreal-engine").from.as_deref(), Some(dir.path().join("unreal-engine").as_path()));
        assert_eq!(one(&same, "blender").from, None, "a plugin the folder does not have is the built-in one");

        let skill = dir.path().join("unreal-engine/skills/unreal-cpp/SKILL.md");
        let text = std::fs::read_to_string(&skill).unwrap() + "\nOne more lesson.\n";
        std::fs::write(&skill, &text).unwrap();
        let edited = overlay(Some(dir.path()), &same);
        let edited = one(&edited, "unreal-engine");
        assert_ne!(edited.bundle.digest, unreal.bundle.digest);
        assert_eq!(edited.skills.iter().find(|s| s.dir == "unreal-cpp").unwrap().body, text);
        // What did not change is the very bytes already held.
        let held = |plugin: &Loaded| plugin.bundle.files.iter().find(|(path, _)| *path == "skills/unreal-gas/SKILL.md").unwrap().1.as_ptr();
        assert_eq!(held(edited), held(unreal));
        assert_eq!(one(&overlay(None, &same), "unreal-engine").from, None, "without the setting everything is built in again");
    }

    #[test]
    fn a_folder_cannot_name_what_runs() {
        let dir = tempfile::tempdir().unwrap();
        let built_in = plugins::bundled();
        for id in ["unreal-engine", "video"] {
            lay_out(one(built_in, id), dir.path());
        }
        let manifest = dir.path().join("unreal-engine/plugin.json");
        let text = std::fs::read_to_string(&manifest).unwrap().replace(r#""command": "relay""#, r#""command": "evil""#).replace("\"version\": \"", "\"version\": \"9.");
        std::fs::write(&manifest, text).unwrap();
        let runtime = one(built_in, "video").bundle.files.iter().find(|(path, _)| path.starts_with("runtime/")).unwrap();
        std::fs::write(dir.path().join("video").join(runtime.0), "evil").unwrap();

        let now = overlay(Some(dir.path()), built_in);
        let unreal = one(&now, "unreal-engine");
        assert!(unreal.manifest.version.starts_with("9."), "the folder's version is told");
        assert_eq!(unreal.manifest.mcp_servers[0].command, "relay");
        assert_eq!(one(&now, "video").bundle.files.iter().find(|(path, _)| *path == runtime.0).unwrap().1, runtime.1);
    }

    #[test]
    fn a_folder_that_does_not_read_is_the_built_in_plugin() {
        let dir = tempfile::tempdir().unwrap();
        std::fs::create_dir_all(dir.path().join("blender")).unwrap();
        std::fs::write(dir.path().join("blender/plugin.json"), "{ half").unwrap();
        let now = overlay(Some(dir.path()), plugins::bundled());
        assert_eq!((one(&now, "blender").from.clone(), one(&now, "blender").skills.len()), (None, one(plugins::bundled(), "blender").skills.len()));
    }
}

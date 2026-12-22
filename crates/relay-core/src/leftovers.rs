//! What a checkout may hold that never needs saving: build output, caches and environments a tool
//! makes again, editor and system litter, logs, and the local `.env` its project reads. One list,
//! for every place that asks whether removing a checkout loses anything: a chat's folder goes
//! once its pull request merged with only these left in it (`chat_pr`, `session.close`
//! `discard_leftovers`), and the walk for ignored files worth keeping does not enter what it names
//! (`branch_cleanup::ignored_keepers`).
//!
//! Whatever git ignores counts as nothing too, the keepers apart (a key, a keystore, a local
//! database: `branch_cleanup::is_keeper`); here, of those, only a `.env`.

use std::path::Path;

/// A directory whatever is in it a build, an install, a tool or an editor makes again.
pub(crate) fn made_dir(name: &str) -> bool {
    crate::watch::generated_name(name)
        || matches!(name, "__pycache__" | ".venv" | "venv" | ".pytest_cache" | ".mypy_cache" | ".ruff_cache" | ".tox" | ".nox"
            | ".cache" | ".parcel-cache" | ".turbo" | ".dart_tool" | ".kotlin" | ".nuxt" | ".idea" | ".vscode" | ".vs" | "logs")
}

/// A file nobody saves: a local `.env` (its `.example`, `.sample` and `.template` are meant to be
/// committed, and are not), compiled Python, a log, an editor's swap or backup, a desktop's litter.
pub(crate) fn spare_name(name: &str) -> bool {
    let lower = name.to_ascii_lowercase();
    match lower.strip_prefix(".env") {
        Some("") => return true,
        Some(rest) if rest.starts_with('.') => return !matches!(rest, ".example" | ".sample" | ".template"),
        _ => {}
    }
    [".pyc", ".pyo", ".log", ".swp", ".swo"].iter().any(|ext| lower.ends_with(ext))
        // A rotated log: `server.log.1`.
        || lower.rsplit_once(".log.").is_some_and(|(_, n)| !n.is_empty() && n.bytes().all(|b| b.is_ascii_digit()))
        || matches!(lower.as_str(), ".ds_store" | "thumbs.db" | "desktop.ini")
        || (name.len() > 1 && name.ends_with('~'))
        || name.starts_with(".#")
        || (name.len() > 2 && name.starts_with('#') && name.ends_with('#'))
}

/// Whether an untracked entry, as `git status --untracked-files=normal` names it, is nothing to
/// keep: a directory it folds whole (it ends in `/`, and holds nothing tracked) that [`made_dir`]
/// names, or a file [`spare_name`] does. A file inside a directory of such a name that git lists
/// on its own is not: that directory holds tracked files (a committed `scripts/build/`), and a
/// new one beside them is work.
pub(crate) fn spare(entry: &str) -> bool {
    let name = |path: &str| Path::new(path).file_name().map(|name| name.to_string_lossy().into_owned()).unwrap_or_default();
    match entry.strip_suffix('/') {
        Some(dir) => made_dir(&name(dir)),
        None => spare_name(&name(entry)),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn build_output_caches_editor_litter_logs_and_a_local_env_are_nothing() {
        for entry in ["target/", "app/build/", "node_modules/", "web/dist/", ".gradle/", "src/__pycache__/", ".venv/", ".idea/", ".vscode/", "logs/",
            ".env", "web/.env.local", ".env.production", "a/b.pyc", "server.log", "server.log.3", ".DS_Store", "docs/Thumbs.db",
            "notes.md.swp", "main.rs~", ".#main.rs", "#main.rs#"]
        {
            assert!(spare(entry), "{entry} should count as nothing");
        }
    }

    #[test]
    fn work_is_never_on_the_list() {
        for entry in ["notes.md", "src/new.rs", "scratch/", ".env.example", "config/.env.template", "data.db", "release.keystore", "id_ed25519",
            // Listed on its own, so its directory holds tracked files: a new script beside them.
            "scripts/build/deploy.sh", "target/notes.md", "build.rs", "dist.toml", "catalog.log.md", "~", "#"]
        {
            assert!(!spare(entry), "{entry} is work");
        }
    }

    #[test]
    fn the_walk_for_keepers_skips_what_is_made_again() {
        assert!(made_dir("target") && made_dir("node_modules") && made_dir("__pycache__") && made_dir(".vscode"));
        assert!(!made_dir("src") && !made_dir("assets") && !made_dir(".git"));
    }
}

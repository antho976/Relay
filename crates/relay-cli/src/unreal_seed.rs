//! An Unreal worktree that starts with the project's C++ already compiled.
//!
//! A new worktree has no `Binaries/` and no `Intermediate/`, so its first build compiled every file
//! again and no editor could start before it. Copying them from a checkout that has them is not
//! enough: UnrealBuildTool compares command lines and times, both hold what the copy changes (the
//! project's path, the hour of the checkout), and it would compile everything again, or worse, take
//! the copied makefile at its word and build the *other* checkout. So:
//!
//! - **The same path.** The build tool runs in a mount namespace of its own where this worktree
//!   stands at the main checkout's path ([`View`]). Every worktree's build has the same command
//!   lines, whichever folder it lies in, and what one compiled is good for the next.
//! - **The same times.** A source file that is byte for byte the donor's gets the donor's time.
//! - **A folder apart.** What is built under that path is kept in `.relay/unreal-build/`, mounted
//!   over `Intermediate/Build` only inside the namespace. A build started any other way (a
//!   project's own script) finds no build folder and makes its own, as before, never a makefile
//!   that names another checkout.
//!
//! The donor is the checkout with the most files in common, the main one or another worktree. The
//! copy shares its extents (`cp --reflink=always`), so it costs a second and no room; a filesystem
//! that cannot share gets none. `Binaries/` lands where the editor looks for it, which can then
//! start before anything is built here.
//!
//! What could go wrong, and what stops it:
//! - A donor in the middle of a build: `ue_build` holds a lock file, other builds are looked for by
//!   their command line, and a copy with a file newer than its own start is thrown away.
//! - No user namespaces (a hardened kernel, not Linux): the build runs at its own path, as before.
//! - Git in there: this worktree's `.git` names a folder the view hides, so the repository's own is
//!   mounted beside the build and the view's `.git` names that.
//! - Two builds at once: the build tool moves its last log aside in the person's own folder before it
//!   waits for its turn, and the second of two finds it gone and dies. In the view that folder is
//!   the worktree's own; the wait is still the build tool's, one build at a time for each engine.
//! - The names in the binary: the library's search paths are relative to where it was linked, so
//!   Unreal is started with them made absolute ([`library_path`]), and source paths in what the
//!   tools answer are turned back into this checkout's ([`Place::own_paths`]).

use anyhow::{anyhow, Result};
use serde_json::Value;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::{Instant, SystemTime};

/// Beside the checkout's own files, where git and the watcher do not look.
const KEPT: &str = ".relay/unreal-build";
const BUILD: &str = "Intermediate/Build";
/// Where the repository's git folder stands in the view, and the `.git` file that says so.
const GIT: &str = ".relay/unreal-git";
const GIT_FILE: &str = ".relay/unreal-git-file";
/// The build tool's folder for its logs, in the view.
const TOOL: &str = ".relay/unreal-tool";
/// On every process of a build in a [`View`]: the folder that really is at the path it names.
const VIEWED: &str = "RELAY_UNREAL_VIEW";

/// A project in a linked worktree, and the main checkout it belongs to.
#[derive(Debug, Clone)]
pub struct Place {
    /// The project's folder: the checkout, or a folder in it.
    root: PathBuf,
    checkout: PathBuf,
    primary: PathBuf,
    /// The repository's own git folder, and this worktree's in it.
    common: PathBuf,
    slot: PathBuf,
}

impl Place {
    /// `None` for a project in a main checkout, or in none.
    pub fn of(root: &Path) -> Option<Place> {
        let root = root.canonicalize().ok()?;
        let checkout = root.ancestors().find(|dir| dir.join(".git").symlink_metadata().is_ok())?.to_path_buf();
        let pointer = std::fs::read_to_string(checkout.join(".git")).ok()?;
        let slot = checkout.join(pointer.trim().strip_prefix("gitdir:")?.trim()).canonicalize().ok()?;
        let common = slot.join(std::fs::read_to_string(slot.join("commondir")).ok()?.trim()).canonicalize().ok()?;
        let primary = common.parent().filter(|_| common.file_name().is_some_and(|name| name == ".git"))?.to_path_buf();
        Some(Place { root, checkout, primary, common, slot })
    }

    fn inside(&self) -> &Path {
        self.root.strip_prefix(&self.checkout).unwrap_or(Path::new(""))
    }

    pub(crate) fn primary_root(&self) -> PathBuf {
        join(&self.primary, self.inside())
    }

    /// What is built in the view is kept here, laid out like the project.
    pub fn kept(&self) -> PathBuf {
        join(&self.checkout.join(KEPT), self.inside())
    }

    /// `path` as a build in the view names it.
    pub fn viewed(&self, path: &Path) -> PathBuf {
        path.strip_prefix(&self.checkout).map_or_else(|_| path.to_path_buf(), |inside| join(&self.primary, inside))
    }

    /// The build's paths as this checkout's.
    pub fn own_text(&self, text: &str) -> String {
        text.replace(&format!("{}/", self.primary_root().display()), &format!("{}/", self.root.display()))
    }

    /// Every source path in an answer that names the main checkout, because the code was compiled
    /// under its path, names this one: an agent opens the file it is told.
    pub fn own_paths(&self, value: &mut Value) {
        match value {
            Value::String(text) => {
                for dir in ["Source/", "Plugins/"] {
                    let built = format!("{}/{dir}", self.primary_root().display());
                    if text.contains(&built) {
                        *text = text.replace(&built, &format!("{}/{dir}", self.root.display()));
                    }
                }
            }
            Value::Array(items) => items.iter_mut().for_each(|item| self.own_paths(item)),
            Value::Object(items) => items.values_mut().for_each(|item| self.own_paths(item)),
            _ => {}
        }
    }

    /// The view this checkout is built in, or `None` where there can be none. `engine` must be
    /// outside the main checkout, whose place the view takes. A checkout that was built at its own
    /// path, by a script, goes on there: only one of the two has anything to go on from.
    pub fn view(&self, engine: Option<&Path>) -> Option<View> {
        let own = holds(&self.root.join(BUILD)) && !holds(&self.kept().join(BUILD));
        if own || engine.is_some_and(|engine| engine.starts_with(&self.primary)) || !cfg!(target_os = "linux") {
            return None;
        }
        // The folders to mount over, and what is mounted there, exist from now on.
        for of in build_dirs(&self.root) {
            std::fs::create_dir_all(self.root.join(&of)).ok()?;
            std::fs::create_dir_all(self.kept().join(&of)).ok()?;
        }
        std::fs::create_dir_all(self.checkout.join(GIT)).ok()?;
        let slot = self.viewed(&self.checkout.join(GIT)).join(self.slot.strip_prefix(&self.common).ok()?);
        std::fs::write(self.checkout.join(GIT_FILE), format!("gitdir: {}\n", slot.display())).ok()?;
        let view = View::new(self, self.tool_folder())?;
        let mut probe = Command::new("true");
        view.enter(&mut probe, None);
        probe.status().is_ok_and(|status| status.success()).then_some(view)
    }
}

impl Place {
    /// The folder UnrealBuildTool keeps its logs in, and this worktree's own to stand in its place,
    /// with what the person set in it.
    fn tool_folder(&self) -> Option<(PathBuf, PathBuf)> {
        let theirs = config_folder(&self.primary)?.join("Epic/UnrealBuildTool");
        let own = self.checkout.join(TOOL);
        std::fs::create_dir_all(&theirs).ok()?;
        std::fs::create_dir_all(&own).ok()?;
        for entry in std::fs::read_dir(&theirs).ok()?.flatten().filter(|entry| entry.path().extension().is_some_and(|ext| ext == "xml")) {
            let _ = std::fs::copy(entry.path(), own.join(entry.file_name()));
        }
        Some((own, theirs))
    }
}

/// Where programs keep a person's settings. A test has its own.
fn config_folder(_primary: &Path) -> Option<PathBuf> {
    #[cfg(test)]
    return Some(_primary.parent()?.join("config"));
    #[cfg(not(test))]
    std::env::var_os("XDG_CONFIG_HOME").map(PathBuf::from).filter(|dir| dir.is_absolute())
        .or_else(|| Some(PathBuf::from(std::env::var_os("HOME").filter(|home| !home.is_empty())?).join(".config")))
}

/// Joined without a trailing slash when there is nothing to add.
fn join(base: &Path, inside: &Path) -> PathBuf {
    if inside.as_os_str().is_empty() { base.to_path_buf() } else { base.join(inside) }
}

/// The build folders of a project and of each plugin in it, relative to it.
fn build_dirs(root: &Path) -> Vec<PathBuf> {
    let mut dirs = vec![PathBuf::from(BUILD)];
    dirs.extend(plugins(root).into_iter().map(|plugin| plugin.join(BUILD)));
    dirs
}

/// The folders of the project's own plugins that hold code, relative to it.
pub fn plugins(root: &Path) -> Vec<PathBuf> {
    fn walk(root: &Path, dir: &Path, depth: usize, out: &mut Vec<PathBuf>) {
        let entries: Vec<_> = std::fs::read_dir(root.join(dir)).into_iter().flatten().flatten().collect();
        if entries.iter().any(|entry| Path::new(&entry.file_name()).extension().is_some_and(|ext| ext == "uplugin")) {
            if root.join(dir).join("Source").is_dir() { out.push(dir.to_path_buf()); }
            return;
        }
        if depth == 0 { return; }
        for entry in entries.iter().filter(|entry| entry.file_type().is_ok_and(|kind| kind.is_dir())) {
            walk(root, &dir.join(entry.file_name()), depth - 1, out);
        }
    }
    let mut out = Vec::new();
    walk(root, Path::new("Plugins"), 3, &mut out);
    out.sort();
    out
}

// ---------------------------------------------------------------- the view

/// This worktree at the main checkout's path, for one command and what it starts.
pub struct View {
    /// From, onto: in the order they are mounted.
    mounts: Vec<(std::ffi::CString, std::ffi::CString)>,
    maps: [(std::ffi::CString, Vec<u8>); 3],
    root: PathBuf,
}

fn c(path: &Path) -> Option<std::ffi::CString> {
    use std::os::unix::ffi::OsStrExt;
    std::ffi::CString::new(path.as_os_str().as_bytes()).ok()
}

impl View {
    fn new(place: &Place, tool: Option<(PathBuf, PathBuf)>) -> Option<View> {
        let mut mounts = vec![(c(&place.common)?, c(&place.checkout.join(GIT))?)];
        if let Some((own, theirs)) = tool { mounts.push((c(&own)?, c(&theirs)?)); }
        mounts.push((c(&place.checkout)?, c(&place.primary)?));
        // From here on the checkout stands at the main one's path, its `.relay` with it.
        mounts.push((c(&place.viewed(&place.checkout.join(GIT_FILE)))?, c(&place.primary.join(".git"))?));
        for of in build_dirs(&place.root) {
            mounts.push((c(&place.viewed(&place.kept().join(&of)))?, c(&place.viewed(&place.root.join(&of)))?));
        }
        // SAFETY: both calls only read this process's ids.
        let (uid, gid) = unsafe { (libc::geteuid(), libc::getegid()) };
        let file = |name: &str, text: String| Some((std::ffi::CString::new(name).ok()?, text.into_bytes()));
        let maps = [file("/proc/self/setgroups", "deny".into())?, file("/proc/self/uid_map", format!("{uid} {uid} 1"))?, file("/proc/self/gid_map", format!("{gid} {gid} 1"))?];
        Some(View { mounts, maps, root: place.root.clone() })
    }

    /// Run `command` in the view: the person's own user, files and devices, with one folder in
    /// another's place. Nothing outside the command sees it, and it ends with the command. `at`: the
    /// folder it starts in, as the view names it.
    #[cfg(target_os = "linux")]
    pub fn enter(&self, command: &mut Command, at: Option<&Path>) {
        use std::os::unix::process::CommandExt;
        command.env(VIEWED, &self.root);
        if let Some(at) = at { command.env("PWD", at); }
        let (mounts, maps, at) = (self.mounts.clone(), self.maps.clone(), at.and_then(c));
        let check = |result: libc::c_int| if result == 0 { Ok(()) } else { Err(std::io::Error::last_os_error()) };
        // SAFETY: between fork and exec only system calls, on memory made before the fork.
        unsafe {
            command.pre_exec(move || {
                check(libc::unshare(libc::CLONE_NEWUSER | libc::CLONE_NEWNS))?;
                for (path, text) in &maps {
                    let file = libc::open(path.as_ptr(), libc::O_WRONLY | libc::O_CLOEXEC);
                    if file < 0 { return Err(std::io::Error::last_os_error()); }
                    let written = libc::write(file, text.as_ptr().cast(), text.len());
                    let failed = (written < 0).then(std::io::Error::last_os_error);
                    libc::close(file);
                    if let Some(error) = failed { return Err(error); }
                }
                check(libc::mount(c"none".as_ptr(), c"/".as_ptr(), std::ptr::null(), libc::MS_REC | libc::MS_PRIVATE, std::ptr::null()))?;
                for (from, onto) in &mounts {
                    check(libc::mount(from.as_ptr(), onto.as_ptr(), std::ptr::null(), libc::MS_BIND | libc::MS_REC, std::ptr::null()))?;
                }
                // The folder it was started in is the one under the mount.
                if let Some(at) = &at { check(libc::chdir(at.as_ptr()))?; }
                Ok(())
            });
        }
    }

    #[cfg(not(target_os = "linux"))]
    pub fn enter(&self, _: &mut Command, _: Option<&Path>) {}
}

// ---------------------------------------------------------------- one build at a time in a checkout

/// Held for the length of a build, and shared by a copy that reads what builds write.
pub struct BuildLock(#[allow(dead_code)] std::fs::File);

fn lock_file(root: &Path) -> Result<std::fs::File> {
    let dir = root.join("Saved/Relay");
    std::fs::create_dir_all(&dir)?;
    Ok(std::fs::OpenOptions::new().create(true).truncate(false).write(true).open(dir.join("build.lock"))?)
}

impl BuildLock {
    pub fn take(root: &Path) -> Result<BuildLock> {
        let file = lock_file(root)?;
        file.lock()?;
        Ok(BuildLock(file))
    }

    fn to_read(root: &Path) -> Option<BuildLock> {
        let file = lock_file(root).ok()?;
        file.try_lock_shared().ok()?;
        Some(BuildLock(file))
    }
}

/// Whether a build of `root` runs that took no lock: UnrealBuildTool started by a script.
fn builds(root: &Path) -> bool {
    crate::unreal_process::processes().iter().any(|p| {
        // An argument of its own, as the build tool and its script get it: a shell's whole text
        // that only mentions one is no build.
        let named = p.cmdline.iter().filter_map(|arg| arg.get(..9).filter(|key| key.eq_ignore_ascii_case("-project=")).map(|_| Path::new(&arg[9..])));
        if !named.clone().any(|project| project.extension().is_some_and(|ext| ext == "uproject")) { return false; }
        // In a view the command line names the main checkout, and the environment who it is.
        let viewed = std::fs::read(format!("/proc/{}/environ", p.pid)).ok().and_then(|raw| {
            raw.split(|b| *b == 0).find_map(|var| var.strip_prefix(VIEWED.as_bytes())?.strip_prefix(b"=").map(|v| PathBuf::from(String::from_utf8_lossy(v).into_owned())))
        });
        viewed.map_or_else(|| named.clone().any(|project| project.parent() == Some(root)), |of| of == root)
    })
}

// ---------------------------------------------------------------- the copy

#[derive(Debug)]
pub struct Seeded {
    pub from: PathBuf,
    /// Source files that are the donor's, of all there are.
    pub same: usize,
    pub files: usize,
    pub seconds: f64,
}

impl std::fmt::Display for Seeded {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "started from the build of {}: {} of {} source files were already compiled there ({:.1} s)",
            self.from.file_name().map_or_else(|| self.from.display().to_string(), |name| name.to_string_lossy().into_owned()), self.same, self.files, self.seconds)
    }
}

/// Give this worktree the build of the checkout most like it, when it has none of its own yet.
/// `build_id` is the engine's: a donor built for another engine is no use. The caller holds the
/// [`BuildLock`].
pub fn seed(place: &Place, platform: &str, build_id: Option<&str>) -> Result<Option<Seeded>> {
    let kept = place.kept().join(BUILD);
    if holds(&kept) || holds(&place.root.join(BUILD)) || place.root.join("Binaries").symlink_metadata().is_ok() {
        return Ok(None);
    }
    let started = Instant::now();
    let code = code_files(&place.root);
    let mut donors: Vec<(usize, Donor)> = donors(place, platform, build_id).into_iter()
        .map(|donor| (code.iter().filter(|file| same(&place.root.join(file), &donor.root.join(file))).count(), donor)).collect();
    // The most in common; the main checkout, which comes first, among equals.
    donors.sort_by_key(|(same, _)| std::cmp::Reverse(*same));
    for (alike, donor) in donors {
        if copy(place, &donor)? {
            for file in &code {
                let (own, theirs) = (place.root.join(file), donor.root.join(file));
                if same(&own, &theirs) {
                    if let Ok(time) = std::fs::metadata(&theirs).and_then(|meta| meta.modified()) {
                        let _ = std::fs::File::options().write(true).open(&own).and_then(|file| file.set_modified(time));
                    }
                }
            }
            return Ok(Some(Seeded { from: donor.root, same: alike, files: code.len(), seconds: started.elapsed().as_secs_f64() }));
        }
    }
    Ok(None)
}

fn holds(dir: &Path) -> bool {
    std::fs::read_dir(dir).is_ok_and(|mut entries| entries.next().is_some())
}

struct Donor {
    root: PathBuf,
    /// Where its build folders are: its own, or those it keeps apart.
    built: PathBuf,
}

fn donors(place: &Place, platform: &str, build_id: Option<&str>) -> Vec<Donor> {
    let main = place.primary_root();
    let mut found = vec![Donor { built: main.clone(), root: main }];
    let mut others: Vec<Donor> = std::fs::read_dir(place.common.join("worktrees")).into_iter().flatten().flatten()
        .filter_map(|slot| {
            let checkout = PathBuf::from(std::fs::read_to_string(slot.path().join("gitdir")).ok()?.trim()).parent()?.canonicalize().ok()?;
            Some(Donor { root: join(&checkout, place.inside()), built: join(&checkout.join(KEPT), place.inside()) })
        })
        .filter(|donor| donor.root != place.root).collect();
    others.sort_by(|a, b| a.root.cmp(&b.root));
    found.extend(others);
    found.retain(|donor| {
        let manifest = crate::unreal_process::module_manifest(&donor.root, platform);
        manifest["found"] == true && manifest["hot_reload_modules"] == serde_json::json!([]) && holds(&donor.built.join(BUILD)) && build_id.is_none_or(|id| manifest["build_id"] == id)
    });
    found
}

/// Copy a donor's build. False when it is being built, or the filesystem cannot share extents.
fn copy(place: &Place, donor: &Donor) -> Result<bool> {
    let Some(_reading) = BuildLock::to_read(&donor.root) else { return Ok(false) };
    if builds(&donor.root) { return Ok(false); }
    let started = SystemTime::now();
    let staged = place.checkout.join(format!("{KEPT}.{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&staged);
    std::fs::create_dir_all(&staged)?;
    let staged = Staged(staged);
    // Each folder of the donor's, and where it goes. The editor's list of what is in the assets
    // comes too: it goes by their times, which a worktree Relay made keeps (relay-core's lfs.rs).
    let mut parts: Vec<(PathBuf, PathBuf)> = Vec::new();
    for of in build_dirs(&donor.root) {
        parts.push((donor.built.join(&of), place.kept().join(&of)));
    }
    for of in std::iter::once(PathBuf::new()).chain(plugins(&donor.root)) {
        let of = join(&of, Path::new("Binaries"));
        parts.push((donor.root.join(&of), place.root.join(&of)));
    }
    for entry in std::fs::read_dir(donor.root.join("Intermediate")).into_iter().flatten().flatten() {
        if entry.file_name().to_string_lossy().starts_with("CachedAssetRegistry") {
            parts.push((entry.path(), place.root.join("Intermediate").join(entry.file_name())));
        }
    }
    parts.retain(|(from, to)| from.exists() && !holds(to) && !to.is_file());
    // Side by side: the folders are many small files each.
    let copied: Vec<Result<()>> = std::thread::scope(|scope| {
        let copies: Vec<_> = parts.iter().enumerate().map(|(n, (from, _))| {
            let to = staged.0.join(n.to_string());
            scope.spawn(move || relay_core::build_seed::reflink_copy(from, &to))
        }).collect();
        copies.into_iter().map(|copy| copy.join().unwrap_or_else(|_| Err(anyhow!("a copy failed")))).collect()
    });
    if copied.iter().any(Result::is_err) || newer(&staged.0, started) || builds(&donor.root) {
        return Ok(false);
    }
    for (n, (_, to)) in parts.iter().enumerate() {
        if let Some(parent) = to.parent() { std::fs::create_dir_all(parent)?; }
        // An empty folder made for the view to mount over.
        let _ = std::fs::remove_dir(to);
        std::fs::rename(staged.0.join(n.to_string()), to)?;
    }
    Ok(true)
}

/// A half-made copy goes, however this ends.
struct Staged(PathBuf);

impl Drop for Staged {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

/// Whether a file under `dir` was written after `since`: the copy keeps times, so by the donor.
fn newer(dir: &Path, since: SystemTime) -> bool {
    std::fs::read_dir(dir).into_iter().flatten().flatten().any(|entry| {
        let Ok(meta) = entry.metadata() else { return true };
        if meta.is_dir() { newer(&entry.path(), since) } else { meta.is_file() && meta.modified().is_ok_and(|time| time > since) }
    })
}

/// What a build of the project reads that is not generated: relative to it.
pub fn code_files(root: &Path) -> Vec<PathBuf> {
    fn walk(root: &Path, dir: &Path, depth: usize, out: &mut Vec<PathBuf>) {
        for entry in std::fs::read_dir(root.join(dir)).into_iter().flatten().flatten() {
            let path = dir.join(entry.file_name());
            match entry.file_type() {
                Ok(kind) if kind.is_dir() && depth > 0 && !matches!(entry.file_name().to_str(), Some("Intermediate" | "Binaries" | "Content")) => walk(root, &path, depth - 1, out),
                Ok(kind) if kind.is_file() => out.push(path),
                _ => {}
            }
        }
    }
    let mut out = Vec::new();
    for dir in ["Source", "Plugins", "Config"] { walk(root, Path::new(dir), 12, &mut out); }
    out.extend(std::fs::read_dir(root).into_iter().flatten().flatten().map(|entry| PathBuf::from(entry.file_name())).filter(|name| name.extension().is_some_and(|ext| ext == "uproject")));
    out.sort();
    out
}

/// The build tool takes a file for unchanged that was saved within a second of the object made from it: an
/// edit right after a build was left out, and the build said it had succeeded. Such a file is given
/// a time it does see, and the build waits for that time where it has not come yet: an edit is rarely
/// that quick. Before every build; `build` is where the objects are.
pub fn notice_quick_edits(root: &Path, build: &Path) {
    // Measured on Unreal 5.9: 0.61 s after the object was not seen, 1.67 s was.
    const BLIND: std::time::Duration = std::time::Duration::from_millis(1700);
    let mut until = SystemTime::UNIX_EPOCH;
    let mut made: Vec<(std::ffi::OsString, SystemTime)> = Vec::new();
    for of in build_dirs(root) { objects(&build.join(of), &mut made); }
    for file in code_files(root) {
        let Some(name) = file.file_name() else { continue };
        let ext = file.extension().and_then(|ext| ext.to_str()).unwrap_or_default();
        let (path, source) = (root.join(&file), matches!(ext, "cpp" | "c" | "cc"));
        if !source && !matches!(ext, "h" | "hpp" | "inl") { continue; }
        let Ok(saved) = std::fs::metadata(&path).and_then(|meta| meta.modified()) else { continue };
        // A source's own object, or those of several sources in one (`Module.Game.cpp.o`), which may
        // hold it. A header is in any of them.
        let own = |object: &std::ffi::OsStr| { let object = object.to_string_lossy(); object.starts_with("Module.") || object.strip_suffix(".o") == name.to_str() };
        let before = made.iter().filter(|(object, _)| !source || own(object)).map(|(_, time)| *time).filter(|time| *time < saved).max();
        if let Some(before) = before.filter(|before| *before + BLIND > saved) {
            if std::fs::File::options().write(true).open(&path).and_then(|file| file.set_modified(before + BLIND)).is_ok() { until = until.max(before + BLIND); }
        }
    }
    if let Ok(left) = until.duration_since(SystemTime::now()) { std::thread::sleep(left.min(BLIND)); }
}

fn objects(dir: &Path, out: &mut Vec<(std::ffi::OsString, SystemTime)>) {
    for entry in std::fs::read_dir(dir).into_iter().flatten().flatten() {
        match entry.file_type() {
            Ok(kind) if kind.is_dir() => objects(&entry.path(), out),
            Ok(_) if entry.path().extension().is_some_and(|ext| ext == "o") => out.extend(entry.metadata().and_then(|meta| meta.modified()).ok().map(|time| (entry.file_name(), time))),
            _ => {}
        }
    }
}

fn same(a: &Path, b: &Path) -> bool {
    let size = |path: &Path| std::fs::metadata(path).map(|meta| meta.len()).ok();
    size(a).is_some() && size(a) == size(b) && matches!((std::fs::read(a), std::fs::read(b)), (Ok(a), Ok(b)) if a == b)
}

// ---------------------------------------------------------------- starting Unreal on it

/// Where the project's libraries look for the engine's, as absolute folders. They name them
/// relative to themselves (`${ORIGIN}/../../..`), counted from the folder they were linked in: the
/// main checkout's, for a library that was built in a [`View`] or copied from there.
pub fn library_path(root: &Path, platform: &str) -> Option<std::ffi::OsString> {
    let place = Place::of(root)?;
    let bin = Path::new("Binaries").join(platform);
    let linked = place.primary_root().join(&bin);
    let mut dirs: Vec<PathBuf> = Vec::new();
    for entry in std::fs::read_dir(root.join(&bin)).ok()?.flatten().filter(|entry| entry.path().extension().is_some_and(|ext| ext == "so")) {
        for dir in run_path(&std::fs::read(entry.path()).ok()?) {
            let Some(inside) = dir.strip_prefix("${ORIGIN}").or(dir.strip_prefix("$ORIGIN")) else { continue };
            // The main checkout may have no such folder itself, as one with no commit yet.
            let Ok(dir) = without_dots(&linked.join(inside.trim_start_matches('/'))).canonicalize() else { continue };
            // Never the other checkout's own libraries.
            if dir.is_dir() && !dir.starts_with(&place.primary) && !dirs.contains(&dir) { dirs.push(dir); }
        }
    }
    if dirs.is_empty() { return None; }
    if let Some(had) = std::env::var_os("LD_LIBRARY_PATH") { dirs.extend(std::env::split_paths(&had)); }
    std::env::join_paths(dirs).ok()
}

/// A path without its `..`, whether or not its folders exist.
fn without_dots(path: &Path) -> PathBuf {
    path.components().fold(PathBuf::new(), |mut out, part| {
        if part == std::path::Component::ParentDir { out.pop(); } else { out.push(part); }
        out
    })
}

/// The `DT_RPATH` and `DT_RUNPATH` folders of a 64-bit little-endian ELF library.
fn run_path(elf: &[u8]) -> Vec<String> {
    let read = |at: u64, len: usize| -> Option<u64> {
        let bytes = elf.get(usize::try_from(at).ok()?..)?.get(..len)?;
        Some(bytes.iter().rev().fold(0, |value, byte| value << 8 | u64::from(*byte)))
    };
    let all = || -> Option<Vec<String>> {
        if elf.get(..6)? != b"\x7fELF\x02\x01" { return None; }
        let (headers, size, count) = (read(32, 8)?, read(54, 2)?, read(56, 2)?);
        let segment = |n: u64| { let at = headers + n * size; Some((read(at, 4)?, read(at + 8, 8)?, read(at + 16, 8)?, read(at + 32, 8)?)) };
        let segments: Vec<(u64, u64, u64, u64)> = (0..count).filter_map(segment).collect();
        // An address in the loaded library, as a place in its file.
        let place = |address: u64| segments.iter().find(|(kind, _, start, size)| *kind == 1 && (*start..start + size).contains(&address)).map(|(_, offset, start, _)| address - start + offset);
        let (_, dynamic, _, size) = *segments.iter().find(|(kind, ..)| *kind == 2)?;
        let tags: Vec<(u64, u64)> = (0..size / 16).map_while(|n| Some((read(dynamic + n * 16, 8)?, read(dynamic + n * 16 + 8, 8)?))).take_while(|(tag, _)| *tag != 0).collect();
        let strings = place(tags.iter().find(|(tag, _)| *tag == 5)?.1)?;
        Some(tags.iter().filter(|(tag, _)| *tag == 15 || *tag == 29).filter_map(|(_, at)| {
            let text = elf.get(usize::try_from(strings + at).ok()?..)?;
            Some(String::from_utf8_lossy(&text[..text.iter().position(|b| *b == 0)?]).into_owned())
        }).flat_map(|text| text.split(':').map(str::to_string).collect::<Vec<_>>()).collect())
    };
    all().unwrap_or_default()
}

/// Have `command`, which builds the project of `checkout` its own way (a script, the check before a
/// push), run where `ue_build` builds it, on what is compiled already. `at` is the folder it
/// starts in. The answer is kept until the command has ended.
pub fn prepare(checkout: &Path, at: &Path, command: &mut Command) -> Option<Prepared> {
    let root = crate::unreal::project_root(checkout)?;
    let place = Place::of(&root)?;
    let lock = BuildLock::take(&place.root).ok()?;
    let seeded = seed(&place, crate::unreal::host_platform(), None).unwrap_or(None);
    let view = place.view(None)?;
    notice_quick_edits(&place.root, &place.kept());
    view.enter(command, Some(&place.viewed(&at.canonicalize().ok()?)));
    Some(Prepared { _lock: lock, seeded })
}

pub struct Prepared {
    _lock: BuildLock,
    pub seeded: Option<Seeded>,
}

/// `relay unreal-view -- <command>`.
pub fn run(command: &[std::ffi::OsString]) -> Result<u8> {
    let (program, args) = command.split_first().ok_or_else(|| anyhow!("name a command: relay unreal-view -- bash Tools/build.sh"))?;
    let here = std::env::current_dir()?;
    let mut run = Command::new(program);
    run.args(args);
    let prepared = prepare(&here, &here, &mut run);
    match &prepared {
        Some(Prepared { seeded: Some(seeded), .. }) => eprintln!("relay: {seeded}"),
        Some(_) => {}
        None => eprintln!("relay: no Unreal worktree here to build that way; running it as it is"),
    }
    let status = run.status().map_err(|error| anyhow!("{}: {error}", program.to_string_lossy()))?;
    Ok(status.code().unwrap_or(1).clamp(0, 255) as u8)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::os::unix::fs::PermissionsExt;

    fn git(dir: &Path, args: &[&str]) -> String {
        let out = Command::new("git").arg("-C").arg(dir).args(["-c", "user.name=F", "-c", "user.email=f@f.invalid"]).args(args).output().unwrap();
        assert!(out.status.success(), "git {args:?}: {}", String::from_utf8_lossy(&out.stderr));
        String::from_utf8_lossy(&out.stdout).trim().to_string()
    }

    /// An engine whose build script is `fake_ubt.py`, and a game of three files in a repository.
    struct Bench { _dir: tempfile::TempDir, engine: PathBuf, game: PathBuf }

    fn bench() -> Bench {
        let dir = tempfile::Builder::new().tempdir_in(std::env::var_os("RELAY_COW_DIR").map(PathBuf::from).unwrap_or_else(std::env::temp_dir)).unwrap();
        let root = dir.path().canonicalize().unwrap();
        let (engine, game) = (root.join("engine"), root.join("game"));
        let script = engine.join("Engine/Build/BatchFiles/Linux/Build.sh");
        std::fs::create_dir_all(script.parent().unwrap()).unwrap();
        std::fs::write(&script, include_str!("unreal_py/tests/fake_ubt.py")).unwrap();
        std::fs::set_permissions(&script, std::fs::Permissions::from_mode(0o755)).unwrap();
        std::fs::create_dir_all(game.join("Source/Game")).unwrap();
        std::fs::write(game.join("Game.uproject"), "{}").unwrap();
        std::fs::write(game.join(".gitignore"), "/Binaries/\n/Intermediate/\n/Saved/\n").unwrap();
        std::fs::write(game.join("Source/Game/Door.h"), "// door\n").unwrap();
        for name in ["Door", "Walk", "Gun"] {
            std::fs::write(game.join(format!("Source/Game/{name}.cpp")), format!("{}// {name}\n", if name == "Door" { "#include \"Game/Door.h\"\n" } else { "" })).unwrap();
        }
        git(&game, &["init", "-q", "-b", "main"]);
        git(&game, &["add", "."]);
        git(&game, &["commit", "-qm", "game"]);
        std::fs::write(game.join(".git/info/exclude"), ".relay/\n").unwrap();
        Bench { _dir: dir, engine, game }
    }

    impl Bench {
        fn worktree(&self, name: &str) -> PathBuf {
            let at = self.game.join(".relay/worktrees").join(name);
            git(&self.game, &["worktree", "add", "-q", "-b", name, at.to_str().unwrap()]);
            at
        }

        /// What was compiled, building `root` as `ue_build` does; the text when it failed.
        fn build(&self, root: &Path) -> Result<(Vec<String>, Option<Seeded>), String> {
            let _lock = BuildLock::take(root).unwrap();
            let place = Place::of(root);
            let seeded = place.as_ref().and_then(|place| seed(place, "Linux", Some("e1")).unwrap());
            let view = place.as_ref().and_then(|place| place.view(Some(&self.engine)));
            let project = root.join("Game.uproject");
            notice_quick_edits(root, &match (&place, &view) { (Some(place), Some(_)) => place.kept(), _ => root.to_path_buf() });
            let mut command = Command::new(self.engine.join("Engine/Build/BatchFiles/Linux/Build.sh"));
            command.env("XDG_CONFIG_HOME", self.config());
            command.args(["GameEditor", "Linux", "Development"])
                .arg(format!("-Project={}", if view.is_some() { place.as_ref().unwrap().viewed(&project) } else { project }.display()));
            if let Some(view) = &view { view.enter(&mut command, None); }
            let out = command.output().unwrap();
            let text = String::from_utf8_lossy(&out.stdout).into_owned();
            let text = place.map_or(text.clone(), |place| place.own_text(&text));
            if !out.status.success() { return Err(format!("{text}{}", String::from_utf8_lossy(&out.stderr))); }
            Ok((text.lines().filter_map(|line| Some(line.split_once("Compile ")?.1.to_string())).collect(), seeded))
        }

        fn config(&self) -> PathBuf {
            config_folder(&self.game).unwrap()
        }

        /// A build by a script of the project's own, which knows nothing of Relay.
        fn script(&self, root: &Path) -> Vec<String> {
            let out = Command::new(self.engine.join("Engine/Build/BatchFiles/Linux/Build.sh")).env("XDG_CONFIG_HOME", self.config()).args(["GameEditor", "Linux", "Development"])
                .arg(format!("-Project={}", root.join("Game.uproject").display())).output().unwrap();
            let text = String::from_utf8_lossy(&out.stdout);
            assert!(out.status.success(), "{text}{}", String::from_utf8_lossy(&out.stderr));
            text.lines().filter_map(|line| Some(line.split_once("Compile ")?.1.to_string())).collect()
        }

        /// Whether this machine lets a worktree be seen elsewhere, and share a copy.
        fn can(&self) -> (bool, bool) {
            let at = self.worktree("probe");
            let view = Place::of(&at).unwrap().view(Some(&self.engine)).is_some();
            git(&self.game, &["worktree", "remove", "--force", at.to_str().unwrap()]);
            (view, relay_core::build_seed::probe_reflink(&self.game.join(".relay/probe")))
        }
    }

    const ALL: [&str; 3] = ["Door.cpp", "Gun.cpp", "Walk.cpp"];

    /// Needs a filesystem that shares extents and user namespaces; without either it says so and
    /// checks what is left: `RELAY_COW_DIR=<a btrfs folder> cargo test -p relay-cli unreal_seed`.
    #[test]
    fn a_worktree_compiles_only_what_is_different_in_it() {
        let bench = bench();
        let (view, share) = bench.can();
        assert_eq!(bench.build(&bench.game).unwrap().0, ALL);
        assert_eq!(bench.build(&bench.game).unwrap().0, [""; 0]);
        let a = bench.worktree("a");
        std::fs::write(a.join("Source/Game/Gun.cpp"), "// another gun\n").unwrap();
        let (compiled, seeded) = bench.build(&a).unwrap();
        if !(view && share) {
            eprintln!("skipped: user namespaces {view}, shared extents {share}");
            assert_eq!(compiled, ALL);
            return;
        }
        assert_eq!(compiled, ["Gun.cpp"]);
        let seeded = seeded.unwrap();
        assert_eq!((seeded.from.clone(), seeded.same, seeded.files), (bench.game.clone(), 4, 5), "{seeded}");
        assert!(a.join("Binaries/Linux/libUnrealEditor-Game.so").is_file(), "where the editor looks");
        assert!(std::fs::read_dir(a.join(BUILD)).unwrap().next().is_none(), "a script finds nothing of another checkout's");
        assert_eq!(git(&a, &["status", "--porcelain"]), "M Source/Game/Gun.cpp");
        // The next edit, a header this time, and nothing in the main checkout is touched.
        std::fs::write(a.join("Source/Game/Door.h"), "// a new door\n").unwrap();
        assert_eq!(bench.build(&a).unwrap().0, ["Door.cpp"]);
        assert_eq!(bench.build(&bench.game).unwrap().0, [""; 0]);
        // Errors name this checkout's files.
        std::fs::write(a.join("Source/Game/Walk.cpp"), "FAKE_ERROR\n").unwrap();
        let error = bench.build(&a).unwrap_err();
        assert!(error.contains(&format!("{}/Source/Game/Walk.cpp:1:1: error", a.display())), "{error}");
        git(&a, &["checkout", "-q", "Source/Game/Walk.cpp"]);
        assert_eq!(bench.build(&a).unwrap().0, ["Walk.cpp"]);
        git(&a, &["commit", "-qam", "guns"]);

        // The most alike is the donor: a worktree made from the one above starts from its build.
        let b = bench.game.join(".relay/worktrees/b");
        git(&bench.game, &["worktree", "add", "-q", "-b", "b", b.to_str().unwrap(), "a"]);
        let (compiled, seeded) = bench.build(&b).unwrap();
        assert_eq!((compiled.len(), seeded.unwrap().from), (0, a.clone()));

        // The project's own script builds from nothing at the worktree's path, as before Relay did
        // any of this, and neither build disturbs the other.
        assert_eq!(bench.script(&b), ALL);
        assert_eq!(bench.script(&b), [""; 0]);
        assert_eq!(bench.build(&b).unwrap().0, [""; 0]);
        // A worktree such a script built first goes on at its own path.
        let c = bench.worktree("c");
        assert_eq!(bench.script(&c), ALL);
        assert!(bench.build(&c).unwrap().0.is_empty());
    }

    /// Two agents build in the same moment: neither takes the build tool's log from under the other,
    /// and an edit saved right after a build is in the next one.
    #[test]
    fn builds_at_once_and_quick_edits_are_all_built() {
        let bench = bench();
        if !bench.can().0 { return eprintln!("skipped: no user namespaces"); }
        let (a, b) = (bench.worktree("a"), bench.worktree("b"));
        std::fs::create_dir_all(bench.config().join("Epic/UnrealBuildTool")).unwrap();
        std::fs::write(bench.config().join("Epic/UnrealBuildTool/BuildConfiguration.xml"), "<mine/>").unwrap();
        bench.build(&a).unwrap();
        bench.build(&b).unwrap();
        std::fs::write(bench.engine.join("Engine/Build/BatchFiles/Linux/slow-start"), "").unwrap();
        for round in 0..3 {
            for root in [&a, &b] { std::fs::write(root.join("Source/Game/Gun.cpp"), format!("// gun {round}\n")).unwrap(); }
            let said: Vec<_> = std::thread::scope(|scope| [&a, &b].map(|root| scope.spawn(|| bench.build(root))).into_iter().map(|build| build.join().unwrap()).collect());
            for said in said { assert_eq!(said.unwrap().0, ["Gun.cpp"], "round {round}"); }
        }
        // A header saved a moment after a build, and nothing twice.
        std::fs::write(a.join("Source/Game/Door.h"), "// door again\n").unwrap();
        assert_eq!(bench.build(&a).unwrap().0, ["Door.cpp"]);
        assert_eq!(std::fs::read_to_string(a.join(TOOL).join("BuildConfiguration.xml")).unwrap(), "<mine/>");
        assert!(!bench.config().join("Epic/UnrealBuildTool/Trace.uba").exists(), "the person's own is not written");
    }

    /// The main checkout of a repository may hold nothing: no commit on its branch, and the game only in
    /// worktrees. The first of them builds from nothing, the next starts from that build.
    #[test]
    fn worktrees_of_an_empty_main_checkout_share_a_build() {
        let bench = bench();
        let (view, share) = bench.can();
        if !(view && share) { return eprintln!("skipped: user namespaces {view}, shared extents {share}"); }
        std::fs::create_dir_all(bench.engine.join("lib")).unwrap();
        let main = bench._dir.path().canonicalize().unwrap().join("empty");
        std::fs::create_dir_all(&main).unwrap();
        git(&main, &["init", "-q", "-b", "main"]);
        git(&main, &["fetch", "-q", bench.game.to_str().unwrap(), "main:dev"]);
        let of = |name: &str| {
            let at = main.join(".relay/worktrees").join(name);
            git(&main, &["worktree", "add", "-q", "-b", name, at.to_str().unwrap(), "dev"]);
            at
        };
        let (a, b, old) = (of("a"), of("b"), of("old"));
        // One that a script built before there was a view: it goes on as it was, and is nobody's donor.
        assert_eq!(bench.script(&old), ALL);
        let (compiled, seeded) = bench.build(&a).unwrap();
        assert!(compiled == ALL && seeded.is_none(), "{compiled:?} {seeded:?}");
        assert_eq!(bench.build(&a).unwrap().0, [""; 0]);
        std::fs::write(b.join("Source/Game/Gun.cpp"), "// another gun\n").unwrap();
        let (compiled, seeded) = bench.build(&b).unwrap();
        assert_eq!((compiled, seeded.unwrap().from), (vec!["Gun.cpp".to_string()], a.clone()));
        assert!(bench.build(&old).unwrap().0.is_empty());
        assert_eq!(std::fs::read_dir(&main).unwrap().flatten().map(|entry| entry.file_name()).filter(|name| name != ".git" && name != ".relay").count(), 0, "nothing is made in the empty checkout");
        // Its library finds the engine's, counted from a folder that is not there.
        let made = Command::new("cc").args(["-shared", "-Wl,-rpath,${ORIGIN}/../../../engine/lib", "-o"]).arg(a.join("Binaries/Linux/libUnrealEditor-Game.so")).args(["-x", "c", "/dev/null"]).status();
        if !made.is_ok_and(|made| made.success()) { return eprintln!("skipped: no C compiler"); }
        assert_eq!(std::env::split_paths(&library_path(&a, "Linux").unwrap()).next().unwrap(), bench.engine.join("lib"));
    }

    #[test]
    fn a_checkout_being_built_is_not_copied() {
        let bench = bench();
        bench.build(&bench.game).unwrap();
        let place = Place::of(&bench.worktree("a")).unwrap();
        let building = BuildLock::take(&bench.game).unwrap();
        assert!(seed(&place, "Linux", None).unwrap().is_none());
        drop(building);
        // One a script started, which takes no lock; not a shell that only speaks of one.
        let mut script = Command::new("sh").args(["-c", "read done", "Build.sh", &format!("-Project={}", bench.game.join("Game.uproject").display())]).stdin(std::process::Stdio::piped()).spawn().unwrap();
        assert!(builds(&bench.game) && !builds(&place.root));
        script.kill().unwrap();
        script.wait().unwrap();
        assert!(!builds(&bench.game));
        assert!(seed(&place, "Linux", Some("another engine")).unwrap().is_none());
        // A file written after the copy began: a build nobody announced.
        let late = bench.game.join(BUILD).join("late.o");
        std::fs::write(&late, "half").unwrap();
        std::fs::File::options().write(true).open(&late).unwrap().set_modified(SystemTime::now() + std::time::Duration::from_secs(60)).unwrap();
        assert!(seed(&place, "Linux", None).unwrap().is_none());
        assert!(!place.root.join("Binaries").exists() && !holds(&place.kept().join(BUILD)));
        assert!(std::fs::read_dir(place.checkout.join(".relay")).unwrap().flatten().all(|e| !e.file_name().to_string_lossy().starts_with("unreal-build.")));
    }

    /// `relay unreal-view`: the script builds on what is there, in the folder it was started in,
    /// and git works.
    #[test]
    fn a_script_run_in_the_view_builds_on_what_is_there() {
        let bench = bench();
        let (view, share) = bench.can();
        if !(view && share) { return eprintln!("skipped: user namespaces {view}, shared extents {share}"); }
        bench.build(&bench.game).unwrap();
        let a = bench.worktree("a");
        std::fs::write(a.join("Source/Game/Gun.cpp"), "// another gun\n").unwrap();
        let mut command = Command::new("sh");
        command.arg("-c").arg(format!("{}/Engine/Build/BatchFiles/Linux/Build.sh GameEditor Linux Development -Project=$(pwd -P)/Game.uproject && git status --porcelain && git rev-parse --abbrev-ref HEAD", bench.engine.display()));
        command.env("XDG_CONFIG_HOME", bench.config());
        let prepared = prepare(&a, &a, &mut command).unwrap();
        let out = command.output().unwrap();
        let text = String::from_utf8_lossy(&out.stdout);
        assert!(out.status.success(), "{text}{}", String::from_utf8_lossy(&out.stderr));
        assert!(text.contains("[1/1] Compile Gun.cpp") && text.ends_with(" M Source/Game/Gun.cpp\na\n"), "{text}");
        assert_eq!(prepared.seeded.unwrap().same, 4);
        assert_eq!(git(&bench.game, &["status", "--porcelain"]), "", "the main checkout is not the one built");
    }

    #[test]
    fn a_library_says_where_it_looks_for_others() {
        let dir = tempfile::tempdir().unwrap();
        let library = dir.path().join("a.so");
        let made = Command::new("cc").args(["-shared", "-Wl,-rpath,${ORIGIN}/../../../engine/lib:/opt/x", "-o"]).arg(&library).args(["-x", "c", "/dev/null"]).status();
        if !made.is_ok_and(|made| made.success()) { return eprintln!("skipped: no C compiler"); }
        assert_eq!(run_path(&std::fs::read(&library).unwrap()), ["${ORIGIN}/../../../engine/lib", "/opt/x"]);
        assert!(run_path(b"\x7fELF\x02\x01 cut short").is_empty() && run_path(b"").is_empty());
    }

    /// The engine's folder is told from where the library was linked, not from where it lies now.
    #[test]
    fn a_worktrees_library_finds_the_engines() {
        let bench = bench();
        std::fs::create_dir_all(bench.engine.join("lib")).unwrap();
        let a = bench.worktree("a");
        let bin = a.join("Binaries/Linux");
        std::fs::create_dir_all(&bin).unwrap();
        std::fs::create_dir_all(bench.game.join("Binaries/Linux")).unwrap();
        let made = Command::new("cc").args(["-shared", "-Wl,-rpath,${ORIGIN}:${ORIGIN}/../../../engine/lib", "-o"]).arg(bin.join("libUnrealEditor-Game.so")).args(["-x", "c", "/dev/null"]).status();
        if !made.is_ok_and(|made| made.success()) { return eprintln!("skipped: no C compiler"); }
        let path = library_path(&a, "Linux").unwrap();
        assert_eq!(std::env::split_paths(&path).next().unwrap(), bench.engine.join("lib"));
        assert!(library_path(&bench.game, "Linux").is_none(), "a main checkout's are right as they are");
    }

    #[test]
    fn only_source_paths_are_turned_into_this_checkouts() {
        let bench = bench();
        let a = bench.worktree("a");
        let place = Place::of(&a).unwrap();
        let mut answer = serde_json::json!({"stack": [format!("Game!Go() [{}/Source/Game/Gun.cpp:4]", bench.game.display())], "main": bench.game});
        place.own_paths(&mut answer);
        assert_eq!(answer, serde_json::json!({"stack": [format!("Game!Go() [{}/Source/Game/Gun.cpp:4]", a.display())], "main": bench.game}));
        assert!(Place::of(&bench.game).is_none());
    }
}

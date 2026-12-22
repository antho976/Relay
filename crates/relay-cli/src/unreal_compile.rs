//! One file compiled the way UnrealBuildTool compiled it last, without UnrealBuildTool.
//!
//! `ue_build` with `files` asks whether what was just written compiles. Most of what that took was the
//! build tool starting, reading its makefile and looking at every file. It leaves the compiler's
//! arguments beside each object, in a response file, so the same compiler is run on the same arguments
//! and writes the same object: a full build after it finds the object newer than its source and only
//! links.
//!
//! The build tool still decides whenever its answer could be another one: a file it never compiled by
//! itself, a changed build rule or `.uproject`, a changed header with reflected types (its generated code
//! is made by the header tool), or an error that is about the precompiled header and not the file. It is
//! then asked for a whole build and not for the one file (`-SingleFile`): that leaves the precompiled header
//! out, so a file that builds in the game failed there, and took longer (6 s against 4 on Unreal 5.9).

use crate::unreal_seed::View;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::{Duration, SystemTime};

pub struct Ask<'a> {
    pub engine: &'a Path,
    pub root: &'a Path,
    /// The folder the objects are in, and what the build calls it.
    pub build: &'a Path,
    pub build_seen: &'a Path,
    pub view: Option<&'a View>,
    pub configuration: &'a str,
    /// Each file, and what the build calls it.
    pub files: &'a [(PathBuf, PathBuf)],
    /// When everything was last built.
    pub built: SystemTime,
    pub timeout: Duration,
}

/// Whether they compile, with what the compiler said; `None` leaves it to the build tool.
pub fn compile(ask: &Ask) -> Option<(bool, String)> {
    if !cfg!(target_os = "linux") || rules_changed(ask) { return None; }
    let clang = compiler(ask.engine)?;
    let (responses, several) = responses(ask)?;
    let next = std::sync::atomic::AtomicUsize::new(0);
    let work = || {
        let mut said = Vec::new();
        while let Some(response) = responses.get(next.fetch_add(1, std::sync::atomic::Ordering::Relaxed)) {
            let mut command = Command::new(&clang);
            command.arg(format!("@{}", response.display())).current_dir(ask.engine.join("Engine/Source"));
            if let Some(view) = ask.view { view.enter(&mut command, None); }
            let ran = relay_core::proc::output_of_tree(&mut command, ask.timeout).ok().flatten();
            said.push(ran.map(|out| (out.status.success(), plain(&format!("{}{}", String::from_utf8_lossy(&out.stdout), String::from_utf8_lossy(&out.stderr))))));
        }
        said
    };
    // Half the cores: an editor is usually open beside this.
    let threads = responses.len().min(std::thread::available_parallelism().map_or(1, |n| n.get().div_ceil(2)));
    let said: Vec<Option<(bool, String)>> = std::thread::scope(|scope| {
        let helpers: Vec<_> = (1..threads).map(|_| scope.spawn(work)).collect();
        let mut said = work();
        for helper in helpers { said.extend(helper.join().unwrap_or_else(|_| vec![None])); }
        said
    });
    let said: Vec<(bool, String)> = said.into_iter().collect::<Option<_>>()?;
    let worked = said.iter().all(|(worked, _)| *worked);
    let text = said.into_iter().map(|(_, text)| text).collect::<String>();
    // Its own word on the code, or something the build tool puts right. With two sets of arguments for a file
    // only the build says which of them counts.
    let theirs = !text.contains("error:") || text.contains("precompiled header") || text.contains("PCH file");
    (worked || !theirs && !several).then_some((worked, text))
}

/// The engine's own compiler, the one its build tool runs.
fn compiler(engine: &Path) -> Option<PathBuf> {
    let sdks = engine.join("Engine/Extras/ThirdPartyNotUE/SDKs/HostLinux/Linux_x64");
    let mut found: Vec<PathBuf> = std::fs::read_dir(sdks).ok()?.flatten().map(|entry| entry.path().join("x86_64-unknown-linux-gnu/bin/clang++")).filter(|path| path.is_file()).collect();
    // Two of them: which one the objects were made with is the build tool's to say.
    (found.len() == 1).then(|| found.remove(0))
}

/// What the compiler said without the colors its arguments ask for: they stand inside `file:line: error:`, so
/// a mistake was not known for one and the build tool was asked again.
fn plain(text: &str) -> String {
    let mut parts = text.split("\x1b[");
    let mut out = parts.next().unwrap_or_default().to_string();
    for part in parts { out.push_str(part.split_once(|c: char| c.is_ascii_alphabetic()).map_or("", |(_, rest)| rest)); }
    out
}

/// The response file of each file, as the build names it. A file compiled alone by the build tool
/// (`-SingleFile`) has a second one, without the precompiled header the build gives it, where code that
/// leans on that header does not compile: the build's own comes first, however old. And whether a file had two.
fn responses(ask: &Ask) -> Option<(Vec<PathBuf>, bool)> {
    let mut found: Vec<Option<((bool, SystemTime), PathBuf)>> = vec![None; ask.files.len()];
    let mut several = false;
    let wanted: Vec<(String, String)> = ask.files.iter().map(|(_, seen)| {
        let name = seen.file_name().map(|name| name.to_string_lossy().into_owned()).unwrap_or_default();
        (format!("{name}."), format!("\"{}\"", seen.display()))
    }).collect();
    let mut folders = vec![ask.build.to_path_buf()];
    while let Some(folder) = folders.pop() {
        for entry in std::fs::read_dir(&folder).into_iter().flatten().flatten() {
            let (path, name) = (entry.path(), entry.file_name().to_string_lossy().into_owned());
            if entry.file_type().is_ok_and(|kind| kind.is_dir()) { folders.push(path); continue; }
            if !name.ends_with(".rsp") { continue; }
            let of_editor = path.components().any(|part| part.as_os_str() == "UnrealEditor") && path.components().any(|part| part.as_os_str() == ask.configuration);
            for (n, (start, source)) in wanted.iter().enumerate() {
                if !of_editor || !name.starts_with(start.as_str()) { continue; }
                let time = entry.metadata().and_then(|meta| meta.modified()).ok()?;
                let Some(text) = std::fs::read_to_string(&path).ok().filter(|text| text.contains(source) && text.contains("-o")) else { continue };
                let rank = (["-include-pch", ".gch\"", ".pch\"", "PCH."].iter().any(|word| text.contains(word)), time);
                several |= found[n].is_some();
                if found[n].as_ref().is_none_or(|(had, _)| rank > *had) {
                    found[n] = Some((rank, ask.build_seen.join(path.strip_prefix(ask.build).ok()?)));
                }
            }
        }
    }
    Some((found.into_iter().map(|found| Some(found?.1)).collect::<Option<_>>()?, several))
}

/// Whether something changed since the last full build that decides *how* a file is compiled.
fn rules_changed(ask: &Ask) -> bool {
    const REFLECTED: [&str; 6] = ["GENERATED_BODY", "GENERATED_UCLASS_BODY", "UCLASS(", "USTRUCT(", "UENUM(", "UINTERFACE("];
    crate::unreal_seed::code_files(ask.root).iter().any(|file| {
        let path = ask.root.join(file);
        let name = file.file_name().map(|name| name.to_string_lossy().into_owned()).unwrap_or_default();
        let rule = name.ends_with(".Build.cs") || name.ends_with(".Target.cs") || name.ends_with(".uproject") || name.ends_with(".uplugin");
        if !rule && !name.ends_with(".h") { return false; }
        let newer = std::fs::metadata(&path).and_then(|meta| meta.modified()).is_ok_and(|time| time >= ask.built);
        newer && (rule || std::fs::read_to_string(&path).is_ok_and(|text| REFLECTED.iter().any(|word| text.contains(word))))
    })
}

/// Gives each module of the project a file of its own on disk, with the same bytes and times, before a
/// build beside the editor that has them open: the editor keeps the old file, so a build that writes
/// one in place cannot change code that is running.
pub fn set_apart(root: &Path, platform: &str) {
    let folders = std::iter::once(root.to_path_buf()).chain(crate::unreal_seed::plugins(root).into_iter().map(|plugin| root.join(plugin)));
    for entry in folders.filter_map(|folder| std::fs::read_dir(folder.join("Binaries").join(platform)).ok()).flatten().flatten() {
        let (path, name) = (entry.path(), entry.file_name().to_string_lossy().into_owned());
        let (true, Ok(meta)) = (name.ends_with(".so"), std::fs::metadata(&path)) else { continue };
        let copy = path.with_file_name(format!(".{name}.relay"));
        // `fs::copy` shares the bytes where the file system can.
        let made = std::fs::copy(&path, &copy).and_then(|_| std::fs::File::options().write(true).open(&copy)?.set_modified(meta.modified()?)).and_then(|()| std::fs::rename(&copy, &path));
        if made.is_err() { let _ = std::fs::remove_file(&copy); }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::os::unix::fs::MetadataExt;

    #[test]
    fn a_module_set_apart_keeps_its_bytes_and_time() {
        let dir = tempfile::tempdir().unwrap();
        let bin = dir.path().join("Binaries/Linux");
        std::fs::create_dir_all(&bin).unwrap();
        let module = bin.join("libUnrealEditor-Game.so");
        std::fs::write(&module, "code").unwrap();
        let before = std::fs::metadata(&module).unwrap();
        let open = std::fs::File::open(&module).unwrap();
        set_apart(dir.path(), "Linux");
        let after = std::fs::metadata(&module).unwrap();
        assert!(before.ino() != after.ino() && before.modified().unwrap() == after.modified().unwrap());
        std::fs::write(&module, "new code in place").unwrap();
        assert_eq!(std::io::read_to_string(open).unwrap(), "code");
        assert_eq!(std::fs::read_dir(&bin).unwrap().count(), 1);
    }
}

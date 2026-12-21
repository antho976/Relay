//! `relay test`: the tests that what changed here can reach, and only those, with a failure told
//! short (docs/CODING.md). For while an agent works: the project's whole check still runs at the push.
//!
//! In a Cargo workspace the tests are chosen one by one ([`relay_coding::reach`]), built in as few
//! programs as they are in, and run side by side. Anything else, and a change that cannot be
//! followed, runs all of what it may touch.

use super::*;
use relay_coding::change::{self, Kept};
use relay_coding::log::Digest;
use relay_coding::reach::{Package, Reach, Target, Workspace};
use std::collections::{BTreeMap, BTreeSet};
use std::process::{Command as Run, Stdio};

#[derive(clap::Args)]
pub struct TestArgs {
    /// Everything the changed code's packages and those that use them have, not only what the change reaches
    #[arg(long)]
    all: bool,
    /// What the change is measured from (default: where this branch left dev or main)
    #[arg(long, value_name = "COMMIT")]
    since: Option<String>,
    /// Say what would run, and run nothing
    #[arg(long)]
    dry: bool,
}

/// The tests of one program.
struct Program {
    package: String,
    target: Target,
    /// `None` for all of them.
    names: Option<BTreeSet<String>>,
}

struct Cargo {
    root: PathBuf,
    packages: Vec<Package>,
    /// Packages with no library: their unit tests are in their program.
    bins: BTreeSet<String>,
    /// Packages plain `cargo test` leaves out: they may not build here.
    left_out: BTreeSet<String>,
}

pub fn test(args: &TestArgs) -> Result<u8> {
    let started = Instant::now();
    let here = std::env::current_dir().context("finding the current folder")?;
    let project = relay_coding::find::Project::open(&here).context("reading the project's files")?;
    let root = &project.root;
    let base = change::base(root, args.since.as_deref()).ok_or_else(|| invalid("not a git checkout with a commit to measure from; name one with --since"))?;
    let files = change::files(root, &base).context("asking git what changed")?;
    let holds = change::hold(root, &files);
    let kept = Kept::read(root);
    let left = if args.all { files.clone() } else { kept.left(&holds) };
    if left.is_empty() && kept.failed.is_empty() {
        println!("{}", if files.is_empty() { "Nothing changed here, so there is nothing to test." } else { "Nothing changed since its tests passed." });
        return Ok(0);
    }

    // Each changed file belongs to the nearest folder that builds.
    let mut cargo: BTreeMap<PathBuf, Vec<String>> = BTreeMap::new();
    let mut others: BTreeMap<PathBuf, String> = BTreeMap::new();
    let mut loose = Vec::new();
    for path in &left {
        match builder(root, path) {
            Some((folder, None)) => cargo.entry(folder).or_default().push(path.clone()),
            Some((_, Some(_))) if path.ends_with(".md") => loose.push(path.clone()),
            Some((folder, Some(command))) => { others.insert(folder, command); }
            None => loose.push(path.clone()),
        }
    }
    if cargo.is_empty() && !kept.failed.is_empty() && root.join("Cargo.toml").is_file() { cargo.insert(root.clone(), Vec::new()); }

    let mut failed = Vec::new();
    let mut code = 0;
    for (folder, paths) in &cargo {
        let (ended, broke) = rust(root, folder, &project.files, &base, paths, &kept, args)?;
        code = code.max(ended);
        failed.extend(broke);
    }
    for (folder, command) in &others {
        let name = folder.strip_prefix(root).ok().filter(|name| !name.as_os_str().is_empty()).map_or(".".into(), |name| name.display().to_string());
        println!("{name}: what a change there reaches cannot be told, so all of `{command}`:");
        if args.dry { continue; }
        let (text, ended) = capture(Run::new("sh").arg("-c").arg(command).current_dir(folder))?;
        println!("{}", tell(&text, ended)?);
        code = code.max(ended);
        if ended != 0 { failed.push((name, None, command.clone())); }
    }
    if !loose.is_empty() {
        println!("Nothing builds or tests {}.", some(&loose));
    }
    if !args.dry && (!cargo.is_empty() || !others.is_empty()) {
        if code == 0 && failed.is_empty() { kept.save(root, holds, Vec::new()); } else { kept.save(root, BTreeMap::new(), failed.into_iter().filter(|(_, target, _)| target.is_some()).collect()); }
        println!("{:.0} s. The whole check still runs at the push.", started.elapsed().as_secs_f64());
    }
    Ok(code.clamp(0, 255) as u8)
}

/// The nearest folder over `path` that builds, and its command; no command for a Cargo workspace.
fn builder(root: &Path, path: &str) -> Option<(PathBuf, Option<String>)> {
    let mut folder = root.join(path);
    let mut crate_of = None;
    while folder.pop() && folder.starts_with(root) {
        if let Ok(manifest) = std::fs::read_to_string(folder.join("Cargo.toml")) {
            if manifest.lines().any(|line| line.trim() == "[workspace]") { return Some((folder, None)); }
            crate_of.get_or_insert_with(|| folder.clone());
        } else if crate_of.is_none() {
            if let Some(command) = relay_core::check::detect(&folder) { return Some((folder, Some(command))); }
        }
    }
    crate_of.map(|folder| (folder, None))
}

fn some(names: &[String]) -> String {
    let more = names.len().saturating_sub(4);
    format!("{}{}", names[..names.len() - more].join(", "), if more > 0 { format!(" and {more} more") } else { String::new() })
}

fn metadata(folder: &Path, root: &Path) -> Result<Cargo> {
    let out = Run::new("cargo").args(["metadata", "--no-deps", "--format-version", "1"]).current_dir(folder).stdin(Stdio::null()).output().context("running cargo")?;
    if !out.status.success() { bail!("cargo metadata: {}", String::from_utf8_lossy(&out.stderr).trim()); }
    let all: Value = serde_json::from_slice(&out.stdout).context("reading cargo metadata")?;
    let within = |path: &str| Path::new(path).strip_prefix(root).unwrap_or(Path::new(path)).display().to_string();
    let empty = Vec::new();
    let packages = all["packages"].as_array().unwrap_or(&empty);
    let names: BTreeSet<&str> = packages.iter().filter_map(|package| package["name"].as_str()).collect();
    let default: BTreeSet<&str> = all["workspace_default_members"].as_array().unwrap_or(&empty).iter().filter_map(Value::as_str).collect();
    let mut cargo = Cargo { root: folder.to_owned(), packages: Vec::new(), bins: BTreeSet::new(), left_out: BTreeSet::new() };
    for package in packages {
        let name = package["name"].as_str().unwrap_or_default().to_owned();
        let targets = package["targets"].as_array().unwrap_or(&empty);
        let kind = |target: &Value, kind: &str| target["kind"].as_array().is_some_and(|kinds| kinds.iter().any(|one| one == kind));
        if !targets.iter().any(|target| kind(target, "lib") || kind(target, "rlib") || kind(target, "cdylib") || kind(target, "proc-macro")) { cargo.bins.insert(name.clone()); }
        if !default.is_empty() && package["id"].as_str().is_some_and(|id| !default.contains(id)) { cargo.left_out.insert(name.clone()); }
        cargo.packages.push(Package {
            folder: Path::new(&within(package["manifest_path"].as_str().unwrap_or_default())).parent().map(|folder| folder.display().to_string()).unwrap_or_default(),
            uses: package["dependencies"].as_array().unwrap_or(&empty).iter().filter_map(|used| used["name"].as_str()).filter(|used| names.contains(used) && *used != name).map(str::to_owned).collect(),
            tests: targets.iter().filter(|target| kind(target, "test")).map(|target| (target["name"].as_str().unwrap_or_default().to_owned(), within(target["src_path"].as_str().unwrap_or_default()))).collect(),
            name,
        });
    }
    Ok(cargo)
}

type Failed = Vec<(String, Option<String>, String)>;

fn rust(root: &Path, folder: &Path, files: &[String], base: &str, changed: &[String], kept: &Kept, args: &TestArgs) -> Result<(i32, Failed)> {
    let cargo = metadata(folder, root)?;
    let workspace = Workspace::read(cargo.packages.clone(), files, |path| std::fs::read(root.join(path)).ok().map(|bytes| String::from_utf8_lossy(&bytes).into_owned()));
    let changes = change::lines(root, base, changed);
    let (mut reach, nothing) = workspace.reached(&changes);
    if args.all {
        let packages: BTreeSet<String> = match &reach { Reach::All(packages, _) => packages.iter().cloned().collect(), Reach::Tests(_) => workspace.seen_from(&changes).into_iter().collect() };
        reach = Reach::All(packages.into_iter().collect(), "--all".into());
    }
    let mut programs: Vec<Program> = Vec::new();
    let mut said = String::new();
    let mut skipped: BTreeSet<String> = BTreeSet::new();
    match reach {
        Reach::All(packages, why) => {
            said.push_str(&format!("All tests of {}: {why}.", some(&packages)));
            for name in packages {
                if cargo.left_out.contains(&name) { skipped.insert(name); continue; }
                let Some(package) = cargo.packages.iter().find(|package| package.name == name) else { continue };
                programs.push(Program { package: name.clone(), target: Target::Unit, names: None });
                programs.extend(package.tests.iter().map(|(test, _)| Program { package: name.clone(), target: Target::Test(test.clone()), names: None }));
            }
        }
        Reach::Tests(mut tests) => {
            // What failed last time runs again, whatever changed since.
            for (package, target, name) in &kept.failed {
                if !cargo.packages.iter().any(|one| one.name == *package) { continue; }
                let target = match target.as_deref() { Some("") | None => Target::Unit, Some(test) => Target::Test(test.to_owned()) };
                tests.entry((package.clone(), target)).or_default().insert(name.clone());
            }
            let mut count = 0;
            for ((package, target), names) in tests {
                if cargo.left_out.contains(&package) { skipped.insert(package); continue; }
                count += names.len();
                programs.push(Program { package, target, names: Some(names) });
            }
            said.push_str(&format!("{count} of {} tests, those the change can reach.", workspace.tests()));
        }
    }
    if !skipped.is_empty() { said.push_str(&format!(" Not {}: plain `cargo test` leaves {} out here.", some(&skipped.iter().cloned().collect::<Vec<_>>()), if skipped.len() == 1 { "it" } else { "them" })); }
    if !nothing.is_empty() { said.push_str(&format!(" No code reads {}.", some(&nothing))); }
    println!("{said}");
    if args.dry {
        for program in &programs { println!("  {}{}", label(program), program.names.as_ref().map_or(String::new(), |names| format!(": {}", names.len()))); }
        return Ok((0, Vec::new()));
    }
    if programs.is_empty() { return Ok((0, Vec::new())); }

    // Built first, a package at a time: cargo's words for which programs hold for every package it is given.
    let mut by_package: BTreeMap<&str, Vec<&Program>> = BTreeMap::new();
    for program in &programs { by_package.entry(&program.package).or_default().push(program); }
    for (package, programs) in &by_package {
        let mut build = Run::new("cargo");
        build.args(["test", "--no-run", "-p", package]).current_dir(&cargo.root);
        for program in programs { build.args(which(&cargo, program)); }
        let (text, code) = capture(&mut build)?;
        if code != 0 { println!("{}", tell(&text, code)?); return Ok((code, Vec::new())); }
    }

    // Then every program at once: most of the engine's tests wait more than they compute.
    let ran: Vec<Result<(String, i32)>> = std::thread::scope(|scope| {
        let cargo = &cargo;
        let running: Vec<_> = programs.iter().map(|program| scope.spawn(move || {
            let mut run = Run::new("cargo");
            run.args(["test", "--quiet", "-p", &program.package]).args(which(cargo, program)).arg("--").current_dir(&cargo.root);
            if let Some(names) = &program.names { run.arg("--exact").args(names); }
            capture(&mut run)
        })).collect();
        running.into_iter().map(|one| one.join().unwrap_or_else(|_| Err(anyhow!("a test run's thread")))).collect()
    });
    let mut text = String::new();
    let mut code = 0;
    let mut failed = Vec::new();
    for (program, ran) in programs.iter().zip(ran) {
        let (said, ended) = ran?;
        if ended != 0 {
            code = ended;
            let target = match &program.target { Target::Unit => String::new(), Target::Test(name) => name.clone() };
            failed.extend(said.lines().filter_map(|line| line.strip_prefix("---- ")?.strip_suffix(" stdout ----")).map(|name| (program.package.clone(), Some(target.clone()), name.to_owned())));
        }
        text.push_str(&format!("     Running {}\n{said}\n", label(program)));
    }
    println!("{}", tell(&text, code)?);
    Ok((code, failed))
}

fn label(program: &Program) -> String {
    match &program.target { Target::Unit => format!("{} (unit)", program.package), Target::Test(name) => format!("{} --test {name}", program.package) }
}

fn which(cargo: &Cargo, program: &Program) -> Vec<String> {
    match &program.target {
        Target::Unit if cargo.bins.contains(&program.package) => vec!["--bins".into()],
        Target::Unit => vec!["--lib".into()],
        Target::Test(name) => vec!["--test".into(), name.clone()],
    }
}

/// Runs it to its end, both streams in the order they were written.
fn capture(command: &mut Run) -> Result<(String, i32)> {
    let (mut read, write) = std::io::pipe().context("making a pipe")?;
    // Inside a git hook, a test's own git would write the repository that is pushing.
    for name in relay_core::check::GIT_LOCAL_ENV { command.env_remove(name); }
    let mut child = command.stdin(Stdio::null()).stdout(write.try_clone()?).stderr(write).spawn().with_context(|| format!("running {}", command.get_program().to_string_lossy()))?;
    // The command keeps its copies of the pipe's end, and would hold the read open for ever.
    *command = Run::new("true");
    let mut bytes = Vec::new();
    read.read_to_end(&mut bytes)?;
    use std::os::unix::process::ExitStatusExt;
    let status = child.wait()?;
    Ok((String::from_utf8_lossy(&bytes).into_owned(), status.code().unwrap_or_else(|| 128 + status.signal().unwrap_or(0))))
}

/// What it came to; the whole of a failure's output goes to a file.
fn tell(text: &str, code: i32) -> Result<String> {
    if code == 0 { return Ok(Digest::of(text).told(Some(0), None).trim_end().lines().filter(|line| !line.starts_with("The whole log")).collect::<Vec<_>>().join("\n").trim_end().to_owned()); }
    let (path, mut file) = coding::place()?;
    use std::io::Write;
    file.write_all(text.as_bytes())?;
    Ok(Digest::of(text).told(Some(code), Some(&path.display().to_string())).trim_end().to_owned())
}

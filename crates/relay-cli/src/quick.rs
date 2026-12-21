//! `relay test`: the tests that run what changed here, and only those, with a failure told short
//! (docs/CODING.md). For while an agent works: the project's whole check still runs at the push.
//!
//! In a Cargo workspace each test program is asked once which of its tests run which lines
//! ([`relay_coding::learned`]), while all of them run; after that a change runs the tests that can
//! notice it ([`relay_coding::reach`]). Each test is a process of its own, many at once: most of
//! the engine's wait more than they compute. Anything that is no Cargo workspace, and a change
//! that cannot be followed, runs all of what it may touch.

use super::*;
use relay_coding::change::{self, Kept};
use relay_coding::learned::Learned;
use relay_coding::log::Digest;
use relay_coding::program::Program as Built;
use relay_coding::reach::{Package, Pick, Picks, Target, Workspace};
use relay_coding::trace;
use std::collections::{BTreeMap, BTreeSet};
use std::process::{Command as Run, Stdio};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::Mutex;

/// Where a run's plan is, for the programs cargo starts ([`program`]).
const PLAN: &str = "RELAY_TEST_PLAN";
/// How long what was learned of a repository is kept untouched.
const KEEP: Duration = Duration::from_secs(90 * 24 * 3600);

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
    let holds = change::keep(root, &files);
    let kept = Kept::read(root);
    let left = if args.all { files.clone() } else { kept.left(&holds) };
    if left.is_empty() && kept.failed.is_empty() {
        println!("{}", if files.is_empty() { "Nothing changed here, so there is nothing to test." } else { "Nothing changed since its tests last ran, and they passed." });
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
    // Files whose tests did not all run (it does not build, say): they are as changed as before.
    let mut unsure: BTreeSet<String> = BTreeSet::new();
    for (folder, paths) in &cargo {
        let (ended, broke) = rust(root, folder, &project.files, &base, (paths, &holds), &kept, args)?;
        code = code.max(ended);
        match broke { Some(broke) => failed.extend(broke), None => unsure.extend(paths.iter().cloned()) }
    }
    for (folder, command) in &others {
        let name = folder.strip_prefix(root).ok().filter(|name| !name.as_os_str().is_empty()).map_or(".".into(), |name| name.display().to_string());
        println!("{name}: what a change there reaches cannot be told, so all of `{command}`:");
        if args.dry { continue; }
        let (text, ended) = capture(Run::new("sh").arg("-c").arg(command).current_dir(folder))?;
        println!("{}", tell(&text, ended)?);
        code = code.max(ended);
        if ended != 0 { unsure.extend(left.iter().filter(|path| root.join(path).starts_with(folder)).cloned()); }
    }
    if !loose.is_empty() {
        println!("Nothing builds or tests {}.", some(&loose));
    }
    if !args.dry && (!cargo.is_empty() || !others.is_empty()) {
        // Failures of a run that did not finish add to those known before it.
        if !unsure.is_empty() { failed.extend(kept.failed.iter().filter(|one| !failed.contains(one)).cloned().collect::<Vec<_>>()); }
        let ran = holds.iter().filter_map(|(path, sha)| if unsure.contains(path) { kept.ran(path).map(|sha| (path.clone(), sha.to_owned())) } else { Some((path.clone(), sha.clone())) }).collect();
        Kept::save(root, &ran, &failed);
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

/// What failed: package, target, name. Nothing where some of it did not run.
type Failed = Option<Vec<(String, Option<String>, String)>>;

/// Where what the tests ran is kept, for every checkout of a repository: under the person's cache,
/// which an agent's sandboxed commands write too (`hooks::BUILD_DIRS`), as they do not `.git`.
fn learned_at(root: &Path, folder: &Path) -> Result<PathBuf> {
    let out = Run::new("git").args(["rev-parse", "--path-format=absolute", "--git-common-dir"]).current_dir(root).output().context("asking git for the repository")?;
    let common = String::from_utf8_lossy(&out.stdout).trim().to_owned();
    let cache = std::env::var_os("XDG_CACHE_HOME").map(PathBuf::from).or_else(|| Some(PathBuf::from(std::env::var_os("HOME")?).join(".cache"))).context("no HOME to keep anything in")?;
    let all = cache.join("relay/tests");
    let inside = folder.strip_prefix(root).map(|name| name.display().to_string()).unwrap_or_default();
    // `home-antho-relay`, by the path of the repository every checkout shares.
    let named: String = format!("{}/{inside}", common.trim_end_matches("/.git")).chars().map(|c| if c.is_ascii_alphanumeric() { c } else { '-' }).collect();
    let own = all.join(named[named.len().saturating_sub(120)..].trim_matches('-'));
    // What no run touched for a season is of a repository that is gone.
    let old = |folder: &Path| std::fs::read_dir(folder).is_ok_and(|mut files| files.all(|file| file.and_then(|file| file.metadata()).and_then(|file| file.modified()).is_ok_and(|at| at.elapsed().is_ok_and(|age| age > KEEP))));
    for other in std::fs::read_dir(&all).into_iter().flatten().flatten().map(|other| other.path()).filter(|other| *other != own) { if old(&other) { let _ = std::fs::remove_dir_all(other); } }
    Ok(own)
}

fn target_name(target: &Target) -> &str {
    match target { Target::Unit => "", Target::Test(name) => name }
}

fn rust(root: &Path, folder: &Path, files: &[String], base: &str, (changed, holds): (&[String], &BTreeMap<String, String>), kept: &Kept, args: &TestArgs) -> Result<(i32, Failed)> {
    let cargo = metadata(folder, root)?;
    let workspace = Workspace::read(cargo.packages.clone(), files, |path| std::fs::read(root.join(path)).ok().map(|bytes| String::from_utf8_lossy(&bytes).into_owned()));
    let changes = change::lines(root, base, changed, kept);
    let store = learned_at(root, folder)?;
    let mut learned: BTreeMap<(String, Target), Learned> = BTreeMap::new();
    if !args.all {
        for package in &cargo.packages {
            for target in std::iter::once(Target::Unit).chain(package.tests.iter().map(|(name, _)| Target::Test(name.clone()))) {
                if let Some(one) = Learned::read(&Learned::place(&store, &package.name, target_name(&target))) { learned.insert((package.name.clone(), target), one); }
            }
        }
    }
    let (mut picks, nothing) = workspace.choose(&learned, &changes, &change::now(root, holds), |sha| change::held(root, sha));
    // What failed last time runs again, whatever changed since.
    for (package, target, name) in &kept.failed {
        if !cargo.packages.iter().any(|one| one.name == *package) { continue; }
        let target = match target.as_deref() { Some("") | None => Target::Unit, Some(test) => Target::Test(test.to_owned()) };
        if let Pick::Some(names) = picks.entry((package.clone(), target)).or_insert_with(|| Pick::Some(BTreeSet::new())) { names.insert(name.clone()); }
    }
    let skipped: BTreeSet<String> = picks.keys().map(|(package, _)| package.clone()).filter(|package| cargo.left_out.contains(package)).collect();
    picks.retain(|(package, _), _| !skipped.contains(package));

    let mut said = String::new();
    let some_of: usize = picks.values().map(|pick| if let Pick::Some(names) = pick { names.len() } else { 0 }).sum();
    let mut whole: BTreeMap<&str, Vec<String>> = BTreeMap::new();
    for (key, pick) in &picks { if let Pick::All(why) = pick { whole.entry(why).or_default().push(label(key)); } }
    if picks.is_empty() { said.push_str("No test runs what changed."); }
    if some_of > 0 { said.push_str(&format!("{some_of} test{} run{} what changed.", if some_of == 1 { "" } else { "s" }, if some_of == 1 { "s" } else { "" })); }
    for (why, programs) in &whole {
        let why = if args.all { "--all" } else { why };
        if !said.is_empty() { said.push(' '); }
        said.push_str(&format!("All of {}: {why}.", some(programs)));
    }
    if !skipped.is_empty() { said.push_str(&format!(" Not {}: plain `cargo test` leaves {} out here.", some(&skipped.iter().cloned().collect::<Vec<_>>()), if skipped.len() == 1 { "it" } else { "them" })); }
    if picks.is_empty() && !nothing.is_empty() { said.push_str(&format!(" No code reads {}.", some(&nothing))); }
    println!("{said}");
    if args.dry {
        for (key, pick) in &picks { if let Pick::Some(names) = pick { println!("{}: {}", label(key), some(&names.iter().cloned().collect::<Vec<_>>())); } }
        return Ok((0, Some(Vec::new())));
    }
    if picks.is_empty() { return Ok((0, Some(Vec::new()))); }

    // One cargo for all of them, and no `-p`: with it cargo works out the features of what the
    // project builds on for those packages alone, and compiles much of it a second time. So a
    // program of the same kind in another package may be built too; its tests do not run.
    let mut which: BTreeSet<Vec<String>> = BTreeSet::new();
    for (package, target) in picks.keys() {
        which.insert(match target {
            Target::Unit if cargo.bins.contains(package) => vec!["--bins".into()],
            Target::Unit => vec!["--lib".into()],
            Target::Test(name) => vec!["--test".into(), name.clone()],
        });
    }
    let others: Vec<String> = cargo.packages.iter().flat_map(|package| package.tests.iter().map(|(test, _)| format!("{}~{}", package.name, test.replace('-', "_")))).collect();
    let plan = Plan::write(root, &store, &picks, &others)?;
    let mut run = Run::new("cargo");
    run.args(["test", "--no-fail-fast"]).args(which.iter().flatten()).arg("--config").arg(runner(&cargo.root)?).env(PLAN, plan.folder.join("plan.json")).current_dir(&cargo.root);
    let (text, code) = capture(&mut run)?;
    println!("{}", tell(&text, code)?);
    Ok((code, plan.failed(&picks)))
}

/// Cargo's setting that has `relay` start each test program: it gives it the folder and the
/// environment cargo would have given the program.
fn runner(folder: &Path) -> Result<String> {
    let out = Run::new("cargo").args(["version", "-v"]).current_dir(folder).output().context("running cargo")?;
    let host = String::from_utf8_lossy(&out.stdout).lines().find_map(|line| line.strip_prefix("host: ").map(str::to_owned)).context("cargo does not say what it builds for")?;
    let relay = std::env::current_exe().context("finding relay itself")?;
    Ok(format!("target.{host}.runner=[{}, \"hook\", \"test-program\"]", serde_json::to_string(&relay.display().to_string())?))
}

fn label((package, target): &(String, Target)) -> String {
    match target { Target::Unit => package.clone(), Target::Test(name) => format!("{package} --test {name}") }
}

/// What each test program cargo starts is to do, and what each answered.
struct Plan {
    folder: PathBuf,
}

impl Plan {
    fn write(root: &Path, store: &Path, picks: &Picks, others: &[String]) -> Result<Self> {
        let folder = std::env::temp_dir().join(format!("relay-test-{}", uuid::Uuid::new_v4().simple()));
        std::fs::create_dir_all(&folder).with_context(|| format!("making {}", folder.display()))?;
        let picks: serde_json::Map<String, Value> = picks.iter().map(|((package, target), pick)| (format!("{package}~{}", target_name(target).replace('-', "_")), json!({
            "package": package, "target": target_name(target), "tests": match pick { Pick::All(_) => Value::Null, Pick::Some(names) => json!(names) },
        }))).collect();
        std::fs::write(folder.join("plan.json"), json!({"root": root, "store": store, "picks": picks, "others": others}).to_string())?;
        Ok(Self { folder })
    }

    fn failed(&self, picks: &Picks) -> Failed {
        let mut out = Vec::new();
        for (package, target) in picks.keys() {
            let target = target_name(target);
            let told: Value = serde_json::from_slice(&std::fs::read(self.folder.join(format!("{package}~{}.json", target.replace('-', "_")))).ok()?).ok()?;
            out.extend(told.as_array()?.iter().filter_map(Value::as_str).map(|name| (package.clone(), Some(target.to_owned()), name.to_owned())));
        }
        Some(out)
    }
}

impl Drop for Plan {
    fn drop(&mut self) { let _ = std::fs::remove_dir_all(&self.folder); }
}

/// How one test went.
struct Went {
    passed: bool,
    /// What it printed, when it failed.
    text: String,
    ran: Option<trace::Ran>,
}

/// `relay hook test-program <program> [args…]`, in place of a test program cargo built: its
/// planned tests, each in a process of its own, and which lines each ran where that is not known yet.
pub fn program(args: &[String]) -> Result<u8> {
    let (path, rest) = args.split_first().context("no program to run")?;
    let as_it_is = || -> Result<u8> {
        use std::os::unix::process::CommandExt;
        Err(Run::new(path).args(rest).exec()).with_context(|| format!("running {path}"))
    };
    let Some(plan) = std::env::var_os(PLAN).map(PathBuf::from) else { return as_it_is() };
    let all: Value = serde_json::from_slice(&std::fs::read(&plan).context("reading the plan")?).context("reading the plan")?;
    // `all-054bfff806ed2bb1`: the target's name, then cargo's own.
    let file = Path::new(path).file_name().unwrap_or_default().to_string_lossy().into_owned();
    let name = file.rsplit_once('-').map_or(file.as_str(), |(name, _)| name);
    let package = std::env::var("CARGO_PKG_NAME").unwrap_or_default();
    let (key, pick) = match (&all["picks"][format!("{package}~{name}")], &all["picks"][format!("{package}~")]) {
        (pick, _) if pick.is_object() => (format!("{package}~{name}"), pick),
        (_, pick) if pick.is_object() && !all["others"].as_array().is_some_and(|others| others.contains(&json!(format!("{package}~{name}")))) => (format!("{package}~"), pick),
        // Built beside a program that was asked for, and not asked for itself.
        _ => return Ok(0),
    };
    let run = || { let mut run = Run::new(path); for name in relay_core::check::GIT_LOCAL_ENV { run.env_remove(name); } run.env_remove(PLAN); run };
    let list = |more: &[&str]| -> Option<BTreeSet<String>> {
        let out = run().args(["--list", "--format", "terse"]).args(more).stdin(Stdio::null()).output().ok().filter(|out| out.status.success())?;
        Some(String::from_utf8_lossy(&out.stdout).lines().filter_map(|line| line.strip_suffix(": test")).map(str::to_owned).collect())
    };
    // A program with a harness of its own lists nothing in cargo's words.
    let answer = |failed: &[&str]| std::fs::write(plan.with_file_name(format!("{key}.json")), json!(failed).to_string());
    let (Some(has), Some(ignored)) = (list(&[]), list(&["--ignored"])) else {
        let code = code_of(run().args(rest).status().with_context(|| format!("running {path}"))?);
        if code == 0 { answer(&[])?; }
        return Ok(code.clamp(0, 255) as u8);
    };
    let wanted: Option<BTreeSet<String>> = pick["tests"].as_array().map(|names| names.iter().filter_map(Value::as_str).map(str::to_owned).collect());
    let names: Vec<&String> = has.iter().filter(|name| !ignored.contains(*name) && wanted.as_ref().is_none_or(|wanted| wanted.contains(*name))).collect();

    // All of them run, so this is when to learn which runs what.
    let root = PathBuf::from(all["root"].as_str().unwrap_or_default());
    let built = if wanted.is_none() && !names.is_empty() { Built::read(Path::new(path), &root) } else { None };
    // A file saved after the program was built is not what the program was built from.
    let written = |path: &Path| std::fs::metadata(path).and_then(|file| file.modified()).ok();
    let held = built.as_ref().filter(|built| { let ours = written(Path::new(path)); built.files.iter().all(|file| written(&root.join(file)) <= ours) }).map(|built| change::keep(&root, &built.files));
    let one = |name: &str| -> Result<Went> {
        let mut run = run();
        run.args(["--exact", name, "--test-threads=1"]);
        let (text, status, ran) = match &built {
            Some(built) => {
                let ran = trace::run(&mut run, built).with_context(|| format!("following {name}"))?;
                (String::from_utf8_lossy(&ran.out).into_owned(), code_of(ran.status), Some(ran))
            }
            None => { let (text, code) = capture(&mut run)?; (text, code, None) }
        };
        let text = if status == 0 { String::new() } else if text.contains("\ntest result: ") { text } else { format!("test {name} ... FAILED\n{text}\nit ended with {}\n", if status > 128 { format!("signal {}", status - 128) } else { format!("exit {status}") }) };
        Ok(Went { passed: status == 0, text, ran })
    };
    let next = AtomicUsize::new(0);
    let done: Mutex<Vec<(usize, Went)>> = Mutex::new(Vec::new());
    let cores = std::thread::available_parallelism().map_or(4, |n| n.get());
    let broke: Mutex<Option<anyhow::Error>> = Mutex::new(None);
    std::thread::scope(|scope| {
        for _ in 0..(cores * 2).clamp(2, 24).min(names.len()) {
            scope.spawn(|| loop {
                let at = next.fetch_add(1, Ordering::Relaxed);
                let Some(name) = names.get(at) else { return };
                match one(name) {
                    Ok(went) => done.lock().unwrap().push((at, went)),
                    Err(error) => { broke.lock().unwrap().get_or_insert(error); return; }
                }
            });
        }
    });
    if let Some(error) = broke.into_inner().unwrap() {
        // Not a test's fault: whatever kept them from being followed, they run as cargo runs them.
        eprintln!("relay test: {error:#}; running {name} whole");
        return as_it_is();
    }
    let mut done = done.into_inner().unwrap();
    done.sort_unstable_by_key(|(at, _)| *at);
    // A test that only fails in company is told as that, not as what the change broke.
    let mut alone = Vec::new();
    if (1..=5).contains(&done.iter().filter(|(_, went)| !went.passed).count()) && names.len() > 1 {
        for (at, went) in done.iter_mut().filter(|(_, went)| !went.passed) {
            if one(names[*at])?.passed { went.passed = true; alone.push(names[*at].as_str()); }
        }
    }
    let failed: Vec<&str> = done.iter().filter(|(_, went)| !went.passed).map(|(at, _)| names[*at].as_str()).collect();
    for (_, went) in done.iter().filter(|(_, went)| !went.passed) { println!("{}\n", went.text.trim()); }
    let ran = done.len() - failed.len();
    // Each failure said its own `1 failed` above.
    println!("\ntest result: {}. {ran} passed; 0 failed; {} ignored; finished", if failed.is_empty() { "ok" } else { "FAILED" }, if wanted.is_none() { ignored.len() } else { 0 });
    if !alone.is_empty() { println!("warning: passed only when run again alone: {}\n  --> {package}\n", alone.join(", ")); }
    if let (Some(built), Some(held)) = (&built, held) {
        let ran: Vec<(String, trace::Ran, bool)> = done.into_iter().filter_map(|(at, went)| Some((names[at].clone(), went.ran?, went.passed))).collect();
        let place = Learned::place(Path::new(all["store"].as_str().unwrap_or_default()), &package, pick["target"].as_str().unwrap_or_default());
        if let Err(error) = Learned::of(built, &ran, held).save(&place) { eprintln!("relay test: what the tests ran was not kept: {error}"); }
    }
    answer(&failed)?;
    Ok(if failed.is_empty() { 0 } else { 101 })
}

fn code_of(status: std::process::ExitStatus) -> i32 {
    use std::os::unix::process::ExitStatusExt;
    status.code().unwrap_or_else(|| 128 + status.signal().unwrap_or(0))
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
    Ok((String::from_utf8_lossy(&bytes).into_owned(), code_of(child.wait()?)))
}

/// What it came to; the whole of a failure's output goes to a file.
fn tell(text: &str, code: i32) -> Result<String> {
    if code != 0 { return coding::failed(text, code); }
    Ok(Digest::of(text).told(Some(0), None).trim_end().lines().filter(|line| !line.starts_with("The whole log")).collect::<Vec<_>>().join("\n").trim_end().to_owned())
}

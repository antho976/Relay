//! `relay submit <branch>`: put this checkout's commits on a shared branch, one session at a time
//! (D172). Waits its turn, brings the commits onto the branch as it is now, pushes them, which
//! runs the project's check on exactly what lands, and tells the other sessions what changed.
//!
//! It runs in the agent's own terminal, not in the engine: the check's output is the agent's to
//! read, a conflict is left for the agent to solve, and the hooks and rules of its checkout hold.

use super::*;
use std::process::{Command as Process, Stdio};

#[derive(clap::Args)]
pub struct SubmitArgs {
    /// The shared branch the commits go to, such as `dev`
    branch: String,
    /// Memory the project's check takes at its largest, in GB
    #[arg(long, default_value_t = 0.5)]
    memory: f64,
    /// Go on although files git does not track are here: the check may pass only because of them
    #[arg(long)]
    untracked: bool,
}

/// How often it starts over when someone outside the line pushed meanwhile.
const TRIES: usize = 4;

pub async fn run(instance: Instance, actor_override: Option<&str>, args: SubmitArgs) -> Result<u8> {
    let here = PathBuf::from(git(Path::new("."), &["rev-parse", "--show-toplevel"])?);
    let branch = args.branch.trim_start_matches("origin/");
    git(&here, &["check-ref-format", &format!("refs/heads/{branch}")]).map_err(|_| invalid(format!("{branch:?} is not a branch name")))?;
    ready(&here, args.untracked)?;

    let repo = PathBuf::from(git(&here, &["rev-parse", "--path-format=absolute", "--git-common-dir"])?);
    let repo = repo.parent().unwrap_or(&repo).to_path_buf();
    let name = repo.file_name().map(|n| n.to_string_lossy().into_owned()).unwrap_or_default();
    // One at a time onto this branch of this repository; the turn ends with this process.
    let turn = json!({
        "what": format!("submit to {name} {branch}"), "memory_gb": args.memory, "pid": std::process::id(),
        "kind": format!("submit {} {branch}", repo.display()), "at_once": 1,
    });
    let turn = turn::wait(instance, actor_override, &turn, "relay submit").await?;
    let landed = land(instance, actor_override, &here, branch).await;
    // Said, or a push that landed is told to the session as a job that was lost.
    turn::ended(instance, actor_override, turn, Some(landed.as_ref().map_or(1, |code| i32::from(*code))), None).await;
    landed
}

/// Rebase, check and push, again when the branch moves meanwhile.
async fn land(instance: Instance, actor_override: Option<&str>, here: &Path, branch: &str) -> Result<u8> {
    let mut tries = 0;
    let (from, to) = loop {
        tries += 1;
        let base = fetch(here, branch)?;
        let before = git(here, &["rev-parse", "HEAD"])?;
        rebase(here, &base)?;
        let (from, to) = (git(here, &["rev-parse", &base])?, git(here, &["rev-parse", "HEAD"])?);
        if from == to {
            println!("relay submit: nothing to submit: every commit here is on {base} already.");
            return Ok(0);
        }
        let commits = git(here, &["rev-list", "--count", &format!("{from}..{to}")])?;
        eprintln!("relay submit: {commits} commit(s){} {base}; checking and pushing", if before == to { " ahead of" } else { " rebased onto" });
        if !hooked(here) {
            // What the hook would be handed: the commit sent, and what the branch holds now.
            let refs = format!("HEAD {to} refs/heads/{branch} {from}\n");
            if let Some(failed) = checked(instance, actor_override, here, &refs).await? { return Ok(failed); }
        }
        match push(here, branch)? {
            Pushed::Yes => break (from, to),
            Pushed::Behind if tries < TRIES => eprintln!("relay submit: {branch} moved while the check ran; once more from what it is now"),
            Pushed::Behind => bail!(Exit(1, format!("{branch} moved {TRIES} times while this was being checked. Nothing was pushed; run it again."))),
            Pushed::No(code) => {
                eprintln!("relay submit: not pushed. Your commits are rebased onto {base} and nothing of them is on {branch}.");
                return Ok(code);
            }
        }
    };
    println!("relay submit: pushed {} to {branch}.", &to[..to.len().min(9)]);
    // The push stands whatever becomes of the telling.
    if let Err(error) = tell(instance, actor_override, here, branch, &from, &to).await {
        eprintln!("relay submit: the other sessions were not told: {error:#}");
    }
    Ok(0)
}

fn git(dir: &Path, args: &[&str]) -> Result<String> {
    let out = Process::new("git").args(args).current_dir(dir).env("LC_ALL", "C").stdin(Stdio::null()).output().context("running git")?;
    if !out.status.success() {
        bail!(Exit(1, format!("git {}: {}", args.join(" "), String::from_utf8_lossy(&out.stderr).trim())));
    }
    Ok(String::from_utf8_lossy(&out.stdout).trim().to_string())
}

/// Whether what is here is all committed: what is checked must be what lands.
fn ready(here: &Path, untracked: bool) -> Result<()> {
    let status = git(here, &["status", "--porcelain"])?;
    let (new, changed): (Vec<&str>, Vec<&str>) = status.lines().partition(|line| line.starts_with("??"));
    let show = |lines: &[&str]| lines.iter().take(8).map(|l| format!("\n  {l}")).collect::<String>() + if lines.len() > 8 { "\n  …" } else { "" };
    if !changed.is_empty() {
        bail!(Exit(1, format!("commit your changes first; these are not:{}", show(&changed))));
    }
    if !new.is_empty() && !untracked {
        bail!(Exit(1, format!("git does not track these files, so the check would see them and the branch would not:{}\nCommit them, ignore them, or pass --untracked if they do not matter.", show(&new))));
    }
    Ok(())
}

/// Fetch, and name what the commits go onto: the branch as it is now, or the default branch when
/// nobody has made this one yet (or it went with the pull request that merged it).
fn fetch(here: &Path, branch: &str) -> Result<String> {
    git(here, &["fetch", "--quiet", "--prune", "origin"])?;
    let there = format!("origin/{branch}");
    if git(here, &["rev-parse", "--verify", "--quiet", &format!("refs/remotes/{there}")]).is_ok() {
        return Ok(there);
    }
    // Git writes origin/HEAD down once, at the clone: the branch it names may be long gone.
    let exists = |b: &String| git(here, &["rev-parse", "--verify", "--quiet", &format!("refs/remotes/{b}")]).is_ok();
    let default = git(here, &["symbolic-ref", "--short", "refs/remotes/origin/HEAD"]).ok().filter(exists)
        .or_else(|| ["origin/main", "origin/master"].map(String::from).into_iter().find(exists))
        .ok_or_else(|| anyhow::Error::new(Exit(1, format!("{there} does not exist, and origin has no default branch to start it from"))))?;
    eprintln!("relay submit: {there} does not exist; starting it from {default}");
    Ok(default)
}

/// Bring the commits onto `base`, or leave everything as it was and say what is in the way.
fn rebase(here: &Path, base: &str) -> Result<()> {
    if git(here, &["merge-base", "--is-ancestor", base, "HEAD"]).is_ok() {
        return Ok(());
    }
    let Err(error) = git(here, &["rebase", "--quiet", base]) else { return Ok(()) };
    let conflicts = git(here, &["diff", "--name-only", "--diff-filter=U"]).unwrap_or_default();
    let _ = git(here, &["rebase", "--abort"]);
    if conflicts.is_empty() {
        return Err(error);
    }
    let files: String = conflicts.lines().map(|f| format!("\n  {f}")).collect();
    bail!(Exit(1, format!("your commits and {base} changed the same lines in:{files}\nNothing was changed or pushed. Run `git rebase {base}`, solve these, then submit again.")))
}

/// Whether pushing from here runs the project's check by itself: Relay's own pre-push hook does,
/// for an agent. Anywhere else it is run by hand first.
fn hooked(here: &Path) -> bool {
    std::env::var_os("RELAY_SESSION").is_some() && relays_hook(here)
}

fn relays_hook(here: &Path) -> bool {
    use std::os::unix::fs::PermissionsExt;
    let Ok(hook) = git(here, &["rev-parse", "--git-path", "hooks/pre-push"]).map(|path| here.join(path)) else { return false };
    std::fs::metadata(&hook).is_ok_and(|m| m.is_file() && m.permissions().mode() & 0o111 != 0)
        && std::fs::read_to_string(&hook).is_ok_and(|text| text.contains(" hook pre-push"))
}

/// Run the project's check here: the exit code when it fails.
async fn checked(instance: Instance, actor_override: Option<&str>, here: &Path, refs: &str) -> Result<Option<u8>> {
    let command = match push_check(instance, actor_override, here).await {
        Ok(Some(command)) => command,
        Ok(None) => return Ok(None),
        Err(error) => {
            eprintln!("relay submit: not checked: {error:#}");
            return Ok(None);
        }
    };
    let changed = relay_core::check::changed_files(refs, here);
    let changed = changed.as_deref();
    if let Some(why) = relay_core::check::unaffected(here, changed) {
        eprintln!("relay submit: not checked: {why}");
        return Ok(None);
    }
    if let Some(when) = relay_core::check::passed_before(here, refs, &command, changed) {
        eprintln!("relay submit: `{command}` passed on these files {when}");
        return Ok(None);
    }
    let status = relay_core::check::check_command_for(&command, here, changed).stdout(Stdio::inherit()).status().with_context(|| format!("running `{command}`"))?;
    if status.success() {
        relay_core::check::remember_pass(here, refs, &command, changed);
        return Ok(None);
    }
    eprintln!("relay submit: `{command}` failed; nothing was pushed.");
    Ok(Some(1))
}

enum Pushed {
    Yes,
    /// Someone pushed there first.
    Behind,
    No(u8),
}

fn push(here: &Path, branch: &str) -> Result<Pushed> {
    use std::io::{BufRead, BufReader};
    let mut push = Process::new("git").args(["push", "--porcelain", "origin", &format!("HEAD:refs/heads/{branch}")])
        .current_dir(here).env("LC_ALL", "C").stdin(Stdio::null()).stdout(Stdio::piped()).spawn().context("running git push")?;
    // The check's words go by as they come, on stderr; what became of the ref is on stdout.
    let mut behind = false;
    for line in BufReader::new(push.stdout.take().expect("piped")).lines() {
        let line = line?;
        behind |= moved(&line);
        eprintln!("{line}");
    }
    let status = push.wait()?;
    Ok(if status.success() { Pushed::Yes } else if behind { Pushed::Behind } else { Pushed::No(status.code().and_then(|c| u8::try_from(c).ok()).unwrap_or(1)) })
}

/// Whether a `--porcelain` line says the branch is not where it was when this push began.
fn moved(line: &str) -> bool {
    line.starts_with('!') && ["(fetch first)", "(non-fast-forward)", "cannot lock ref", "(stale info)", "failed to update ref"].iter().any(|why| line.contains(why))
}

async fn tell(instance: Instance, actor_override: Option<&str>, here: &Path, branch: &str, from: &str, to: &str) -> Result<()> {
    let (actor, token) = actor_from_env(actor_override)?;
    // The person's own push: the sessions see it on their next fetch, as any other.
    if !matches!(actor, Actor::Agent(_)) { return Ok(()); }
    let mut request = Request::new(actor, "git.landed", json!({"worktree": here, "branch": branch, "from": from, "to": to}));
    if let Some(token) = token { request = request.with_token(token); }
    let told = connect(instance).await?.call(&request, |_| {}).await?.into_result().map_err(|e| anyhow!("{}: {}", e.code, e.message))?;
    let names = |of: &str| told[of].as_array().into_iter().flatten().filter_map(|n| n.as_str().map(str::to_string)).collect::<Vec<_>>().join(", ");
    if !names("touching").is_empty() {
        println!("relay submit: told {}, who hold files you changed.", names("touching"));
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A remote with one commit on main, and a checkout of it.
    fn fixture() -> (tempfile::TempDir, PathBuf, PathBuf) {
        let dir = tempfile::tempdir().unwrap();
        let (origin, a) = (dir.path().join("origin.git"), dir.path().join("a"));
        git(dir.path(), &["init", "-q", "--bare", "-b", "main", "origin.git"]).unwrap();
        clone(&origin, &a);
        commit(&a, "one.txt", "1\n");
        git(&a, &["push", "-q", "origin", "HEAD:main"]).unwrap();
        (dir, origin, a)
    }
    fn clone(origin: &Path, to: &Path) {
        git(origin.parent().unwrap(), &["clone", "-q", origin.to_str().unwrap(), to.to_str().unwrap()]).unwrap();
        for (key, value) in [("user.name", "T"), ("user.email", "t@example.test"), ("commit.gpgsign", "false")] {
            git(to, &["config", key, value]).unwrap();
        }
    }
    fn commit(at: &Path, file: &str, text: &str) {
        std::fs::write(at.join(file), text).unwrap();
        git(at, &["add", "-A"]).unwrap();
        git(at, &["commit", "-q", "-m", file]).unwrap();
    }

    #[test]
    fn a_branch_nobody_has_starts_from_main_and_the_next_goes_on_top() {
        let (dir, origin, a) = fixture();
        let b = dir.path().join("b");
        clone(&origin, &b);
        commit(&a, "two.txt", "2\n");
        assert_eq!(fetch(&a, "dev").unwrap(), "origin/main");
        assert!(matches!(push(&a, "dev").unwrap(), Pushed::Yes));

        // Another checkout from before that: told it is behind, then rebased and through.
        commit(&b, "three.txt", "3\n");
        assert!(matches!(push(&b, "dev").unwrap(), Pushed::Behind));
        let base = fetch(&b, "dev").unwrap();
        assert_eq!(base, "origin/dev");
        rebase(&b, &base).unwrap();
        assert!(matches!(push(&b, "dev").unwrap(), Pushed::Yes));
        assert_eq!(git(&b, &["log", "--format=%s", "-3"]).unwrap(), "three.txt\ntwo.txt\none.txt");
    }

    #[test]
    fn a_default_branch_that_is_gone_is_not_started_from() {
        let (_dir, _origin, a) = fixture();
        git(&a, &["symbolic-ref", "refs/remotes/origin/HEAD", "refs/remotes/origin/gone"]).unwrap();
        assert_eq!(fetch(&a, "dev").unwrap(), "origin/main");
    }

    #[test]
    fn a_conflict_names_its_files_and_changes_nothing() {
        let (dir, origin, a) = fixture();
        let b = dir.path().join("b");
        clone(&origin, &b);
        commit(&a, "one.txt", "from a\n");
        assert!(matches!(push(&a, "main").unwrap(), Pushed::Yes));
        commit(&b, "one.txt", "from b\n");
        let before = git(&b, &["rev-parse", "HEAD"]).unwrap();
        let base = fetch(&b, "main").unwrap();
        let refused = rebase(&b, &base).unwrap_err().to_string();
        assert!(refused.contains("one.txt") && refused.contains("git rebase origin/main"), "{refused}");
        assert_eq!((git(&b, &["rev-parse", "HEAD"]).unwrap(), git(&b, &["status", "--porcelain"]).unwrap()), (before, String::new()));
    }

    #[test]
    fn only_what_is_committed_is_submitted() {
        let (_dir, _, a) = fixture();
        assert!(ready(&a, false).is_ok());
        std::fs::write(a.join("new.txt"), "x").unwrap();
        assert!(ready(&a, false).unwrap_err().to_string().contains("new.txt"));
        assert!(ready(&a, true).is_ok());
        std::fs::write(a.join("one.txt"), "x").unwrap();
        assert!(ready(&a, true).unwrap_err().to_string().contains("one.txt"));
    }

    #[test]
    fn a_failed_check_is_not_a_branch_that_moved() {
        let (_dir, _, a) = fixture();
        commit(&a, "two.txt", "2\n");
        let hook = a.join(".git/hooks/pre-push");
        std::fs::create_dir_all(hook.parent().unwrap()).unwrap();
        std::fs::write(&hook, "#!/bin/sh\necho the tests fail >&2\nexit 1\n# relay hook pre-push\n").unwrap();
        use std::os::unix::fs::PermissionsExt;
        assert!(!relays_hook(&a), "git runs no hook it may not execute");
        std::fs::set_permissions(&hook, std::fs::Permissions::from_mode(0o755)).unwrap();
        assert!(relays_hook(&a));
        assert!(matches!(push(&a, "main").unwrap(), Pushed::No(1)));
        assert!(moved("!\tHEAD:refs/heads/dev\t[rejected] (fetch first)"));
        assert!(moved("!\tHEAD:refs/heads/dev\t[remote rejected] (cannot lock ref 'refs/heads/dev': is at 1 but expected 2)"));
        assert!(!moved("!\tHEAD:refs/heads/dev\t[remote rejected] (pre-receive hook declined)"));
    }
}

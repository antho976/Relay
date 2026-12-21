//! `relay submit <branch>`: put this checkout's commits on a shared branch, one session at a time
//! (D172). Waits its turn, brings the commits onto the branch as it is now, pushes them, which
//! runs the project's check on exactly what lands, and tells the other sessions what changed.
//!
//! It runs in the agent's own terminal, not in the engine: the check's output is the agent's to
//! read, a conflict is left for the agent to solve, and the hooks and rules of its checkout hold.
//!
//! What talks to origin (the fetch, the upload of large files, the push, the look afterwards) is
//! bounded by a time limit and tried again while the network is what stops it; a refusal is said
//! once, in words. It says pushed only once origin's branch holds the commit.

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
/// Seconds between the tries of something that failed for the network: five tries in all.
const WAITS: [u64; 4] = [1, 2, 4, 8];
const FETCH_LIMIT: Duration = Duration::from_secs(600);
/// Large files over a slow line.
const UPLOAD_LIMIT: Duration = Duration::from_secs(2 * 3600);
/// The push holds the project's check when the pre-push hook runs it (an Unreal build, say).
const PUSH_LIMIT: Duration = Duration::from_secs(3 * 3600);
const LOOK_LIMIT: Duration = Duration::from_secs(120);

pub async fn run(instance: Instance, actor_override: Option<&str>, args: SubmitArgs) -> Result<u8> {
    if walled(instance) {
        return Err(needs_outside("submit", "fetches and pushes with the person's login"));
    }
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
        upload_large_files(here, &to)?;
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
    println!("relay submit: pushed {} to {branch}; origin's {branch} holds it.", &to[..to.len().min(9)]);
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
    let fetched = remote_git(here, &["fetch", "--quiet", "--prune", "origin"], FETCH_LIMIT, "fetching origin", true)?;
    if !fetched.ok {
        bail!(Exit(1, format!("could not fetch origin: {}. Nothing was pushed.", fetched.why())));
    }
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
    eprintln!("relay submit: running `{command}` first; its output is shown if it fails");
    let ran = match run_check(instance, actor_override, &command, here, changed, "relay submit").await? {
        CheckRun::TimedOut(limit) => {
            eprintln!(
                "relay submit: `{command}` was still running after {} minutes and was stopped. It timed out; it did not fail. \
                 Nothing was pushed.",
                limit.as_secs() / 60
            );
            return Ok(Some(1));
        }
        CheckRun::Ran(ran, _) => ran,
    };
    if ran.status.success() {
        relay_core::check::remember_pass(here, refs, &command, changed);
        return Ok(None);
    }
    print_tail(&ran.stdout);
    eprintln!("relay submit: `{command}` failed; nothing was pushed.");
    Ok(Some(1))
}

enum Pushed {
    Yes,
    /// Someone pushed there first.
    Behind,
    No(u8),
}

/// Push, and say pushed only when origin's branch holds the commit afterwards.
fn push(here: &Path, branch: &str) -> Result<Pushed> {
    let to = git(here, &["rev-parse", "HEAD"])?;
    let ran = remote_git(here, &["push", "--porcelain", "origin", &format!("HEAD:refs/heads/{branch}")], PUSH_LIMIT, "the push", false)?;
    // The check's words and what became of the ref, as git said them.
    for text in [&ran.err, &ran.out] {
        let text = text.trim_end();
        if !text.is_empty() { eprintln!("{text}"); }
    }
    if ran.ok {
        confirm(here, branch, &to)?;
        return Ok(Pushed::Yes);
    }
    if ran.out.lines().any(moved) { return Ok(Pushed::Behind); }
    eprintln!("relay submit: {}", ran.why());
    Ok(Pushed::No(ran.code))
}

/// Whether origin's `branch` holds `to` now: it is there, or under what someone pushed on top since.
fn confirm(here: &Path, branch: &str, to: &str) -> Result<()> {
    let short = &to[..to.len().min(9)];
    let looked = remote_git(here, &["ls-remote", "origin", &format!("refs/heads/{branch}")], LOOK_LIMIT, "asking origin what it holds", true)?;
    if !looked.ok {
        bail!(Exit(1, format!("git push said it pushed {short}, but origin could not be asked afterwards whether {branch} holds it: {}. Run `git ls-remote origin {branch}` to see.", looked.why())));
    }
    let there = looked.out.split_whitespace().next().unwrap_or_default().to_string();
    if there == to { return Ok(()); }
    if there.is_empty() {
        bail!(Exit(1, format!("git push said it pushed {short}, but origin has no branch {branch} now.")));
    }
    let holds = |there: &str| git(here, &["merge-base", "--is-ancestor", to, there]).is_ok();
    if git(here, &["cat-file", "-e", &format!("{there}^{{commit}}")]).is_ok() && holds(&there) { return Ok(()); }
    let fetched = remote_git(here, &["fetch", "--quiet", "origin", &format!("refs/heads/{branch}")], FETCH_LIMIT, "fetching origin", true)?;
    if fetched.ok && holds("FETCH_HEAD") { return Ok(()); }
    bail!(Exit(1, format!("git push said it pushed {short}, but origin's {branch} is at {}, which does not hold it. Run `git ls-remote origin {branch}` to see.", &there[..there.len().min(9)])))
}

/// What a git command that talks to origin did.
struct Ran {
    ok: bool,
    code: u8,
    out: String,
    err: String,
    tries: usize,
}

impl Ran {
    /// Why it failed, in words, with the line of git's that says it.
    fn why(&self) -> String {
        let text = format!("{}\n{}", self.err, self.out);
        let stopped = !self.out.contains('\t') && text.contains("failed to push some refs");
        let plain = refusal(&text).map(str::to_string)
            .or_else(|| network(&text).then(|| format!("origin could not be reached, {} times; that is the network, not your commits", self.tries)))
            .or_else(|| stopped.then(|| "a pre-push hook of this checkout stopped the push before it reached origin; its words are above".to_string()));
        let said = said(&text);
        plain.map_or_else(|| said.to_string(), |plain| format!("{plain} ({said})"))
    }
}

/// The line of git's output that says what happened: its first error, else its last word.
fn said(text: &str) -> &str {
    let lines = || text.lines().map(str::trim).filter(|line| !line.is_empty() && *line != "Done" && !line.starts_with("hint:"));
    lines().find(|line| ["fatal:", "ssh:", "remote: error:", "error: rpc", "batch ", "lfs:"].iter().any(|p| line.to_ascii_lowercase().starts_with(p)))
        .or_else(|| lines().find(|line| line.starts_with('!')))
        .or_else(|| lines().next_back()).unwrap_or("no reason given")
}

/// `git <args>` against origin, through the time limit, tried again with a pause while the network
/// is what stopped it. A git that did not end in time is tried again when `again_after_limit`.
fn remote_git(here: &Path, args: &[&str], limit: Duration, what: &str, again_after_limit: bool) -> Result<Ran> {
    let mut tries = 0;
    loop {
        tries += 1;
        let mut command = Process::new("git");
        relay_core::proc::quiet_network_git(&mut command);
        command.args(args).current_dir(here).env("LC_ALL", "C");
        let ran = match relay_core::proc::output_with_timeout(&mut command, limit).context("running git")? {
            Some(out) => Ran {
                ok: out.status.success(), code: out.status.code().and_then(|c| u8::try_from(c).ok()).filter(|c| *c != 0).unwrap_or(1),
                out: String::from_utf8_lossy(&out.stdout).into_owned(), err: String::from_utf8_lossy(&out.stderr).into_owned(), tries,
            },
            None if again_after_limit => Ran { ok: false, code: 1, out: String::new(), err: format!("fatal: {what} timed out after {} s", limit.as_secs()), tries },
            None => return Ok(Ran { ok: false, code: 1, out: String::new(), err: format!("{what} did not end within {} min and was stopped", limit.as_secs() / 60), tries }),
        };
        let text = format!("{}\n{}", ran.err, ran.out);
        let Some(wait) = WAITS.get(tries - 1).filter(|_| !ran.ok && network(&text)) else { return Ok(ran) };
        eprintln!("relay submit: {what} failed for the network ({}); trying again in {wait} s", said(&text));
        std::thread::sleep(Duration::from_millis(wait * if cfg!(test) { 10 } else { 1000 }));
    }
}

/// Whether git's words say the network stopped it: no answer, a cut connection, a server error.
/// A refusal (the branch moved, a hook, a protected branch, who you are) never is. Only git's own
/// lines count: a push's text holds the pre-push hook's too, and a check that failed may print
/// anything, while trying it again would run it again.
fn network(text: &str) -> bool {
    let text = text.to_ascii_lowercase();
    let own = ["fatal:", "error:", "ssh:", "send-pack:", "kex_exchange_identification", "client_loop:", "batch ", "lfs:", "post \"", "put \""];
    let said: String = text.lines().map(str::trim_start).filter(|line| own.iter().any(|p| line.starts_with(p))).collect::<Vec<_>>().join("\n");
    refusal(&text).is_none() && !text.lines().any(|line| line.starts_with('!'))
        && !["[rejected]", "[remote rejected]", "non-fast-forward", "fetch first", "hook declined", "push refused", "denied", "returned error: 4", "repository not found", "does not appear to be a git repository"].iter().any(|word| text.contains(word))
        && [
            "could not resolve host", "could not resolve hostname", "name resolution", "no such host", "failed to connect", "could not connect",
            "connection refused", "connection reset", "connection was reset", "connection timed out", "timed out", "i/o timeout",
            "network is unreachable", "no route to host", "early eof", "unexpected eof", "hung up unexpectedly", "unexpected disconnect",
            "rpc failed", "broken pipe", "ssl_read", "ssl_write", "gnutls", "tls handshake", "ssl connect error", "http/2 stream",
            "returned error: 5", "bad gateway", "service unavailable", "gateway timeout", "internal server error", "server error", "dial tcp",
            "transfer closed",
        ].iter().any(|word| said.contains(word))
}

/// What a refusal that is not the network means, in words, when git's say it plainly enough.
fn refusal(text: &str) -> Option<&'static str> {
    let text = text.to_ascii_lowercase();
    Some(if text.contains("gh008") {
        "GitHub refused the push because the large files (Git LFS) of these commits are not on GitHub yet (GH008). \
         Upload them with `git lfs push origin HEAD`, then submit again"
    } else if text.contains("gh006") || text.contains("protected branch") {
        "the branch is protected on the server: it takes changes only in the way its rules say, such as through a pull request"
    } else if text.contains("gh013") {
        "a rule of the repository on the server refused the push (GH013)"
    } else if ["authentication failed", "could not read username", "invalid username or password", "returned error: 401", "returned error: 403", "permission denied (publickey)"].iter().any(|word| text.contains(word))
        || text.contains("permission to") && text.contains("denied") {
        "origin refused who you are: the credentials or the SSH key of this machine are not allowed to push there"
    } else if text.contains("hook declined") {
        "a hook on the server refused the push; its words are above"
    } else {
        return None;
    })
}

/// Upload the large files (Git LFS) of the commits about to be pushed, before the push that names
/// them: the checkout's pre-push hook may not do it (Relay's own hooks folder replaces Git's), and
/// GitHub refuses commits whose large files it does not have yet (GH008).
fn upload_large_files(here: &Path, to: &str) -> Result<()> {
    if !uses_lfs(here) { return Ok(()); }
    let lfs = relay_core::proc::output_with_timeout(Process::new("git").args(["lfs", "version"]).current_dir(here), Duration::from_secs(30));
    if !matches!(lfs, Ok(Some(ref out)) if out.status.success()) {
        bail!(Exit(1, "this repository keeps large files in Git LFS (its .gitattributes say filter=lfs), but git-lfs is not installed here, \
            so they cannot be uploaded and the server would refuse the push. Install git-lfs and run `git lfs install`, then submit again. \
            Nothing was pushed.".to_string()));
    }
    eprintln!("relay submit: uploading the large files (Git LFS) of these commits first");
    let ran = remote_git(here, &["lfs", "push", "origin", to], UPLOAD_LIMIT, "the upload of large files", true)?;
    if !ran.ok {
        bail!(Exit(1, format!("the large files (Git LFS) could not be uploaded: {}. Nothing was pushed: the server would refuse commits whose large files it does not have.", ran.why())));
    }
    Ok(())
}

/// Whether the repository keeps files in Git LFS: an attributes file that sends some through it.
fn uses_lfs(here: &Path) -> bool {
    git(here, &["grep", "-q", "-F", "filter=lfs", "HEAD", "--", ":(glob)**/.gitattributes"]).is_ok()
        || git(here, &["rev-parse", "--git-path", "info/attributes"]).ok()
            .and_then(|path| std::fs::read_to_string(here.join(path)).ok()).is_some_and(|text| text.contains("filter=lfs"))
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

    /// A program in the remote's `hooks/` folder, as a server's own rules would run it.
    fn hook(origin: &Path, name: &str, body: &str) {
        use std::os::unix::fs::PermissionsExt;
        let path = origin.join("hooks").join(name);
        std::fs::write(&path, format!("#!/bin/sh\n{body}\n")).unwrap();
        std::fs::set_permissions(&path, std::fs::Permissions::from_mode(0o755)).unwrap();
    }

    #[test]
    fn a_push_git_calls_done_that_did_not_land_is_not_success() {
        // The server takes the push and then puts the branch back, as a mirror that lags or a rule
        // applied after the answer would: git says it pushed, origin's main does not hold it.
        let (_dir, origin, a) = fixture();
        hook(&origin, "post-receive", "while read old new ref; do git update-ref \"$ref\" \"$old\"; done");
        commit(&a, "two.txt", "2\n");
        let refused = push(&a, "main").map(|_| ()).unwrap_err().to_string();
        assert!(refused.contains("does not hold") && refused.contains("main"), "{refused}");
    }

    /// Make `a`'s `side` of origin (`uploadpack` for fetching and looking, `receivepack` for
    /// pushing) fail as a dropped Wi-Fi does, the first `times` times; answers where it counts them.
    fn flaky(dir: &Path, a: &Path, side: &str, times: usize) -> PathBuf {
        use std::os::unix::fs::PermissionsExt;
        let (script, count) = (dir.join(format!("flaky-{side}")), dir.join(format!("count-{side}")));
        let program = if side == "uploadpack" { "git-upload-pack" } else { "git-receive-pack" };
        std::fs::write(&script, format!("#!/bin/sh\necho x >> '{}'\nif [ $(wc -l < '{}') -le {times} ]; then\n  echo \"fatal: unable to access 'https://example.test/x.git/': Failed to connect to example.test port 443 after 31 ms: Could not connect to server\" >&2\n  exit 128\nfi\nexec {program} \"$@\"\n", count.display(), count.display())).unwrap();
        std::fs::set_permissions(&script, std::fs::Permissions::from_mode(0o755)).unwrap();
        git(a, &["config", &format!("remote.origin.{side}"), script.to_str().unwrap()]).unwrap();
        count
    }
    fn runs(count: &Path) -> usize { std::fs::read_to_string(count).map_or(0, |text| text.lines().count()) }

    #[test]
    fn a_fetch_and_a_push_the_network_dropped_are_tried_again() {
        let (dir, _origin, a) = fixture();
        let fetches = flaky(dir.path(), &a, "uploadpack", 2);
        assert_eq!(fetch(&a, "main").unwrap(), "origin/main");
        assert_eq!(runs(&fetches), 3);
        let pushes = flaky(dir.path(), &a, "receivepack", 3);
        commit(&a, "two.txt", "2\n");
        assert!(matches!(push(&a, "main").unwrap(), Pushed::Yes));
        assert_eq!(runs(&pushes), 4);
        assert_eq!(git(&a, &["ls-remote", "origin", "refs/heads/main"]).unwrap().split_whitespace().next(), Some(git(&a, &["rev-parse", "HEAD"]).unwrap().as_str()));

        // A network that stays away: five tries, then a failed submit that says nothing was pushed.
        let fetches = flaky(dir.path(), &a, "uploadpack", 99);
        std::fs::remove_file(&fetches).unwrap();
        let failed = fetch(&a, "main").unwrap_err().to_string();
        assert_eq!(runs(&fetches), 5);
        assert!(failed.contains("could not fetch origin") && failed.contains("the network") && failed.contains("Nothing was pushed"), "{failed}");
    }

    #[test]
    fn a_refusal_that_is_not_the_network_is_said_once() {
        let (dir, origin, a) = fixture();
        hook(&origin, "pre-receive", "echo 'remote: error: GH008: Your push referenced at least 1 unknown Git LFS object:' >&2\nexit 1");
        let pushes = flaky(dir.path(), &a, "receivepack", 0);
        commit(&a, "two.txt", "2\n");
        assert!(matches!(push(&a, "main").unwrap(), Pushed::No(_)));
        assert_eq!(runs(&pushes), 1);
        // GitHub's words for what the owner's game met, read from its transcript.
        let gh008 = "remote: error: GH008: Your push referenced at least 1 unknown Git LFS object:\nremote: pre-receive hook declined\nerror: failed to push some refs to 'https://github.com/o/r.git'\n!\tHEAD:refs/heads/dev\t[remote rejected] (pre-receive hook declined)\nDone";
        assert!(!network(gh008) && refusal(gh008).unwrap().contains("large files"));
        for net in [
            "fatal: unable to access 'https://github.com/o/r.git/': Failed to connect to github.com:443 after 31 ms: Could not connect to server",
            "fatal: the remote end hung up unexpectedly\nDone",
            "error: RPC failed; HTTP 502 curl 22 The requested URL returned error: 502\nfatal: expected flush after ref listing",
            "ssh: Could not resolve hostname github.com: Temporary failure in name resolution",
            "batch request: Post \"https://github.com/o/r.git/info/lfs/objects/batch\": dial tcp: lookup github.com: no such host",
        ] {
            assert!(network(net), "{net}");
        }
        for refused in [
            "!\tHEAD:refs/heads/dev\t[rejected] (fetch first)\nerror: failed to push some refs",
            "remote: Permission to o/r.git denied to x.\nfatal: unable to access 'https://github.com/o/r.git/': The requested URL returned error: 403",
            "remote: error: GH006: Protected branch update failed for refs/heads/main.",
            // A check that failed in the pre-push hook, whatever its tests printed.
            "test net::dial ... connection refused\nrelay: push refused: `cargo test` failed (exit 101, 30s).\nerror: failed to push some refs to 'x'",
            "the tests fail: connection timed out\nerror: failed to push some refs to 'x'",
        ] {
            assert!(!network(refused), "{refused}");
        }
    }

    #[test]
    fn the_large_files_go_up_before_the_push_that_names_them() {
        if Process::new("git").args(["lfs", "version"]).output().map_or(true, |out| !out.status.success()) {
            eprintln!("git-lfs is not installed: the upload of large files is not tried here");
            return;
        }
        let (dir, origin, a) = fixture();
        assert!(!uses_lfs(&a));
        // Over file://, as git-lfs reaches a local origin; a hooks folder of Relay's that does
        // not call git-lfs, as the owner's game had.
        git(&a, &["remote", "set-url", "origin", &format!("file://{}", origin.display())]).unwrap();
        git(&a, &["lfs", "install", "--local", "--skip-smudge"]).unwrap();
        let hooks = dir.path().join("hooks");
        std::fs::create_dir_all(&hooks).unwrap();
        hook(dir.path(), "pre-push", "cat >/dev/null\nexit 0");
        git(&a, &["config", "core.hooksPath", hooks.to_str().unwrap()]).unwrap();
        std::fs::write(a.join(".gitattributes"), "*.bin filter=lfs diff=lfs merge=lfs -text\n").unwrap();
        commit(&a, "clip.bin", "frames");
        assert!(uses_lfs(&a));
        let objects = origin.join("lfs/objects");
        assert!(!objects.exists(), "nothing went up with the commit");
        upload_large_files(&a, &git(&a, &["rev-parse", "HEAD"]).unwrap()).unwrap();
        let sent = std::fs::read_dir(&objects).map_or(0, |dirs| dirs.count());
        assert_eq!(sent, 1, "one large file uploaded to {}", objects.display());
        assert!(matches!(push(&a, "main").unwrap(), Pushed::Yes));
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

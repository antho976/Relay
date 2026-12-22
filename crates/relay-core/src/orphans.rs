//! Taking in the ended processes the engine adopted.
//!
//! The engine is a child subreaper (`peer::become_subreaper`): what an agent leaves running when its
//! parent ends (an editor's trace and cache servers, `gpg`, a background run) becomes the engine's
//! child. Nothing waits for those, so each would stay a dead entry for as long as the engine runs.
//! The engine's own children have an owner that waits, maybe late, and taking one of those would lose
//! its exit code and leave a later `kill` a recycled pid. The kernel does not say which is which, and
//! many are started inside libraries, so nothing is taken because it is missing from a list of ours: a child
//! is taken only on proof that the engine did not start it, and stays a zombie without one.
//!
//! The proofs, each true of no child the engine started:
//! - It is in a session that is neither the engine's nor led by it. A child is born in the engine's
//!   session, and the one way out of a session is `setsid`, which makes the caller its leader.
//! - It is in the engine's session, in a group that is neither the engine's nor led by it. A child
//!   is born in the engine's group and leaves it for one of its own (`process_group(0)`). Joining
//!   another's takes a `setpgid` that names it, which nothing here does: never start a child with
//!   `process_group(n)` for an `n` other than 0.
//! - Its environment holds this engine's [`MARK`], which only [`start`] gives, and it is not a child
//!   that `start` started. Read while it runs (a zombie has none) and remembered.
//! - It leads a session, never ran a program (a fork alone, as `git`'s upkeep after a commit), and
//!   is not a child that `start` started. Only `start` has a child of the engine call `setsid`
//!   before its program: never do that in a `pre_exec` anywhere else.
//!
//! So agents are started in a session of their own ([`agent`]; a PTY's always is): then only a
//! descendant that calls `setsid` itself needs the last two. Left a zombie are one that does, runs a
//! program and ends before the next look, and what a child started plainly (no group of its own)
//! leaves behind.

use crate::engine::Engine;
use crate::peer::{proc_stat, Stat};
use std::collections::HashSet;
use std::process::{Child, Command};
use std::sync::{Arc, LazyLock, Mutex, MutexGuard, OnceLock};
use std::time::Duration;

/// The variable that says which engine a process runs under: its pid and start time.
const MARK: &str = "RELAY_UNDER";

fn mark() -> &'static str {
    static OWN: OnceLock<String> = OnceLock::new();
    OWN.get_or_init(|| {
        let me = std::process::id();
        format!("{me}:{}", proc_stat(me).map_or(0, |stat| stat.start))
    })
}

/// What [`start`] started. A pid stays until it is gone, waited for or not.
#[derive(Default)]
struct Started {
    /// Starts under way: a marked child may run whose pid is not in `pids` yet.
    starting: usize,
    pids: HashSet<u32>,
}

fn started() -> MutexGuard<'static, Started> {
    static STARTED: LazyLock<Mutex<Started>> = LazyLock::new(Mutex::default);
    STARTED.lock().unwrap_or_else(|p| p.into_inner())
}

/// Is any process, a zombie included, still `pid`? Only a plain "no such process" is a no.
fn exists(pid: u32) -> bool {
    unsafe { libc::kill(pid as i32, 0) == 0 || std::io::Error::last_os_error().raw_os_error() != Some(libc::ESRCH) }
}

/// Start a child whose descendants the engine is to know as such: `spawn` is given the variable to
/// set in its environment, `pid` reads what it made. No lock is held while it spawns.
pub(crate) fn start<T, E>(spawn: impl FnOnce(&str, &str) -> Result<T, E>, pid: impl FnOnce(&T) -> Option<u32>) -> Result<T, E> {
    started().starting += 1;
    let made = spawn(MARK, mark());
    let pid = made.as_ref().ok().map(pid);
    let mut started = started();
    match pid {
        // A child with no pid to know it by: the mark proves nothing from here on.
        Some(None) => return made,
        Some(Some(pid)) => {
            started.pids.retain(|pid| exists(*pid));
            started.pids.insert(pid);
        }
        None => {}
    }
    started.starting -= 1;
    made
}

/// Start `cmd`, an agent or anything else that runs programs of its own choosing, as the leader of
/// a session and so of a group (its pid is the group to signal).
pub(crate) fn agent(cmd: &mut Command) -> std::io::Result<Child> {
    crate::proc::own_session(cmd);
    start(|name, value| cmd.env(name, value).spawn(), |child| Some(child.id()))
}

/// Does `pid`, a running child of the engine, carry its mark without having been started with it?
fn marked(pid: u32) -> bool {
    let Ok(environ) = std::fs::read(format!("/proc/{pid}/environ")) else { return false };
    let ours = |var: &[u8]| var.strip_prefix(MARK.as_bytes()).and_then(|rest| rest.strip_prefix(b"=")) == Some(mark().as_bytes());
    if !environ.split(|b| *b == 0).any(ours) {
        return false;
    }
    // Asked after the read: a child seen with the mark was being started by then, or was known.
    not_started(pid)
}

/// Is `pid`, seen as a child before this was asked, none of [`start`]'s?
fn not_started(pid: u32) -> bool {
    let started = started();
    started.starting == 0 && !started.pids.contains(&pid)
}

/// The kernel's flag of a process that was forked and has not run a program since.
const PF_FORKNOEXEC: u32 = 0x40;

/// Is `pid`, a zombie that `stat` was read of and that leads its session, one that never ran a
/// program and is no child of [`start`]'s? One of those can have been killed before it ran its own.
fn never_ours(pid: u32, stat: &Stat) -> bool {
    stat.flags & PF_FORKNOEXEC != 0
        && not_started(pid)
        // With no start under way, one that failed has taken its child in already: this is another.
        && proc_stat(pid).is_some_and(|now| now.start == stat.start)
}

/// How often the engine's children are looked at.
const EVERY: Duration = Duration::from_secs(1);
/// The same in looks, on a kernel that does not list a process's children: all of `/proc` is read.
const EVERY_UNLISTED: u32 = 30;

/// The children of `me`'s main thread, which is the one that adopts. The list may miss one that is
/// there (proc(5)): it is only what to look at, and proves nothing.
fn listed(me: u32) -> Option<Vec<u32>> {
    let list = std::fs::read_to_string(format!("/proc/{me}/task/{me}/children")).ok()?;
    Some(list.split_ascii_whitespace().filter_map(|pid| pid.parse().ok()).collect())
}

fn all() -> Vec<u32> {
    let Ok(entries) = std::fs::read_dir("/proc") else { return Vec::new() };
    entries.flatten().filter_map(|entry| entry.file_name().to_str()?.parse().ok()).collect()
}

struct Undertaker {
    me: u32,
    session: u32,
    group: u32,
    /// Running children proven adopted, by pid and start time.
    adopted: HashSet<(u32, u64)>,
}

impl Undertaker {
    fn new() -> Option<Undertaker> {
        let me = std::process::id();
        let stat = proc_stat(me)?;
        Some(Undertaker { me, session: stat.sid, group: stat.pgrp, adopted: HashSet::new() })
    }

    /// Look at each of `pids` that is a child: take in the ended ones proven adopted, and remember
    /// the running ones, whose proof may be gone when they end.
    fn look(&mut self, pids: Vec<u32>) {
        for pid in pids {
            let Some(stat) = proc_stat(pid).filter(|stat| stat.ppid == self.me) else { continue };
            let key = (pid, stat.start);
            let ended = stat.state == 'Z';
            let adopted = if stat.sid == self.session {
                stat.pgrp != self.group && stat.pgrp != pid
            } else {
                stat.sid != pid || ended && never_ours(pid, &stat)
            };
            if !(adopted || self.adopted.contains(&key) || !ended && marked(pid)) {
                continue;
            }
            // Nobody else waits for it, so the pid is its own until this takes it.
            if ended && unsafe { libc::waitpid(pid as i32, std::ptr::null_mut(), libc::WNOHANG) } != 0 {
                self.adopted.remove(&key);
            } else {
                self.adopted.insert(key);
            }
        }
        self.adopted.retain(|(pid, _)| exists(*pid));
    }
}

/// The worker that does it, for an engine that is a subreaper (`serve::start`).
pub fn spawn_reaper(engine: &Arc<Engine>) {
    let weak = Arc::downgrade(engine);
    std::thread::Builder::new()
        .name("orphan-reaper".into())
        .spawn(move || {
            crate::background_priority();
            let Some(mut undertaker) = Undertaker::new() else { return };
            for look in 1u32.. {
                std::thread::sleep(EVERY);
                if weak.upgrade().is_none_or(|engine| engine.is_quitting()) {
                    return;
                }
                match listed(undertaker.me) {
                    Some(pids) => undertaker.look(pids),
                    None if look.is_multiple_of(EVERY_UNLISTED) => undertaker.look(all()),
                    None => {}
                }
            }
        })
        .ok();
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::os::unix::process::CommandExt;
    use std::sync::atomic::{AtomicBool, Ordering};
    use std::time::Instant;

    /// Is this the process of its own that test `name` runs in? A subreaper adopts for every test of its
    /// process, so the caller of a test starts one with that test alone, and passes if it does.
    fn alone(name: &str) -> bool {
        const ALONE: &str = "RELAY_TEST_ORPHANS";
        if std::env::var_os(ALONE).is_some() {
            assert!(crate::peer::become_subreaper());
            return true;
        }
        let out = Command::new(std::env::current_exe().unwrap())
            .args(["--exact", &format!("orphans::tests::{name}"), "--nocapture"]).env(ALONE, "1").output().unwrap();
        let said = format!("{}{}", String::from_utf8_lossy(&out.stdout), String::from_utf8_lossy(&out.stderr));
        assert!(out.status.success() && said.contains("1 passed"), "{said}");
        false
    }

    fn sh(script: &str) -> Command {
        let mut command = Command::new("sh");
        command.args(["-c", script]);
        command
    }

    fn until(what: &str, mut done: impl FnMut() -> bool) {
        let deadline = Instant::now() + Duration::from_secs(20);
        while !done() {
            assert!(Instant::now() < deadline, "never: {what}");
            std::thread::sleep(Duration::from_millis(20));
        }
    }

    fn zombie(pid: u32) -> bool {
        proc_stat(pid).is_some_and(|stat| stat.state == 'Z' && stat.ppid == std::process::id())
    }

    /// The process `script` leaves behind, which writes its pid to `$0`, once `child` has ended.
    fn left_by(start: impl FnOnce(&mut Command) -> std::io::Result<Child>, script: &str) -> u32 {
        let dir = tempfile::tempdir().unwrap();
        let note = dir.path().join("pid");
        let mut child = start(sh(script).arg(&note)).unwrap();
        let mut pid = None;
        until("the orphan's pid", || {
            pid = std::fs::read_to_string(&note).ok().filter(|said| said.ends_with('\n')).and_then(|said| said.trim().parse().ok());
            pid.is_some()
        });
        assert!(child.wait().unwrap().success());
        pid.unwrap()
    }

    #[test]
    fn an_adopted_process_is_taken_in_when_it_ends_and_an_unproven_one_is_left() {
        if !alone("an_adopted_process_is_taken_in_when_it_ends_and_an_unproven_one_is_left") {
            return;
        }
        let mut undertaker = Undertaker::new().unwrap();
        let me = undertaker.me;
        // A double fork: in the agent's session, or in the group of a child that is no agent.
        let double = "(sh -c 'echo $$ > \"$0\"; exec sleep 0.3' \"$0\" &)";
        // A group of its own in the agent's session, as Unreal starts zenserver.
        let grouped = "set -m; sh -c 'echo $$ > \"$0\"; exec sleep 0.3' \"$0\" &";
        for case in 0..3 {
            let pid = match case {
                0 => left_by(agent, double),
                1 => left_by(agent, grouped),
                _ => left_by(|cmd| cmd.process_group(0).spawn(), double),
            };
            assert_eq!(proc_stat(pid).map(|stat| stat.ppid), Some(me), "adopted");
            until("its end", || zombie(pid));
            undertaker.look(listed(me).unwrap());
            assert!(proc_stat(pid).is_none(), "taken in at the first look after its end");
        }

        // A session of its own: known by the mark, read while it ran.
        let own = "setsid sh -c 'echo $$ > \"$0\"; exec sleep 2' \"$0\" &";
        let pid = left_by(agent, own);
        // Asked again: in the middle of its exec it has no environment to read.
        until("known as adopted", || {
            undertaker.look(listed(me).unwrap());
            undertaker.adopted.iter().any(|(known, _)| *known == pid)
        });
        until("its end", || zombie(pid));
        undertaker.look(all());
        assert!(proc_stat(pid).is_none() && undertaker.adopted.is_empty());

        // As git's upkeep: a session of its own and no program run, over before any look, from any child.
        let forked = "python3 -c 'import os, sys\nif os.fork(): os._exit(0)\nos.setsid()\nprint(os.getpid(), file=open(sys.argv[1], \"w\"))' \"$0\"";
        let pid = left_by(|cmd| cmd.spawn(), forked);
        until("its end", || zombie(pid));
        undertaker.look(listed(me).unwrap());
        assert!(proc_stat(pid).is_none());

        // A program in a session of its own, from a child that is no agent, could be the engine's own that called `setsid`.
        let pid = left_by(|cmd| cmd.spawn(), own);
        undertaker.look(listed(me).unwrap());
        until("its end", || zombie(pid));
        undertaker.look(all());
        assert!(zombie(pid), "left, not guessed at");
    }

    #[test]
    fn no_exit_code_is_taken_from_the_one_that_waits_for_it() {
        if !alone("no_exit_code_is_taken_from_the_one_that_waits_for_it") {
            return;
        }
        // Looks without a pause, at both lists, while children of every kind start and end.
        let done = Arc::new(AtomicBool::new(false));
        let looking = {
            let done = done.clone();
            std::thread::spawn(move || {
                let mut undertaker = Undertaker::new().unwrap();
                let mut looks = 0u32;
                while !done.load(Ordering::Relaxed) {
                    undertaker.look(listed(undertaker.me).unwrap());
                    if looks.is_multiple_of(16) {
                        undertaker.look(all());
                    }
                    looks += 1;
                }
                (undertaker, looks)
            })
        };
        std::thread::scope(|scope| {
            for worker in 0..16u32 {
                scope.spawn(move || {
                    for turn in 0..40u32 {
                        let code = ((worker * 40 + turn) % 250 + 1) as i32;
                        // Each leaves an orphan too, so there is always something to take in.
                        let mut command = sh(&format!("(sleep 0.02 &); exit {code}"));
                        let mut child = match (worker + turn) % 6 {
                            0 => command.spawn(),
                            1 => command.process_group(0).spawn(),
                            2 => agent(&mut command),
                            // A child that leaves for a session of its own without being asked to.
                            3 => sh(&format!("exec setsid sh -c '(sleep 0.02 &); exit {code}'")).spawn(),
                            // One that never runs a program: the standard library waits for it, and
                            // panics when it is gone.
                            4 => {
                                assert!(agent(&mut Command::new("/nowhere/to/be/found")).is_err());
                                continue;
                            }
                            _ => {
                                let (tell, told) = std::sync::mpsc::channel();
                                let spec = crate::pty::SpawnSpec {
                                    cmd: "sh".into(), args: vec!["-c".into(), format!("(sleep 0.02 &); exit {code}")], env: vec![], env_remove: vec![],
                                    cwd: "/".into(), cols: 80, rows: 24, epoch: 1, initial_scrollback: vec![],
                                };
                                let _pty = crate::pty::Pty::spawn(spec, move |code| { let _ = tell.send(code); }).unwrap();
                                assert_eq!(told.recv_timeout(Duration::from_secs(20)).unwrap(), Some(code), "a terminal's");
                                continue;
                            }
                        }.unwrap();
                        // Late: ended a while before anyone asks.
                        std::thread::sleep(Duration::from_millis(u64::from(turn % 4) * 15));
                        assert_eq!(child.wait().expect("its status is still there").code(), Some(code), "kind {}", (worker + turn) % 6);
                    }
                });
            }
        });
        done.store(true, Ordering::Relaxed);
        let (mut undertaker, looks) = looking.join().unwrap();
        assert!(looks > 100, "{looks}");
        // Every orphan is in the session or the group of what left it, but those of plain children,
        // which are in the engine's own group and stay.
        let (me, group) = (undertaker.me, undertaker.group);
        until("the last orphans", || {
            undertaker.look(all());
            all().into_iter().filter_map(proc_stat).all(|stat| stat.ppid != me || stat.pgrp == group)
        });
    }
}

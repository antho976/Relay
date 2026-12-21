//! Bounded subprocess execution.
//!
//! Handlers run with the store mutex held (BUS.md §5.1), so a child process that never returns
//! freezes the whole bus — including PTY keystrokes. Every subprocess Relay forks from inside a
//! handler goes through [`output_with_timeout`], which kills the child at the deadline and reports
//! a timeout the caller can turn into a typed refusal (D144).
//!
//! Long-running work belongs on a worker thread after commit, not here. This is for the short
//! probes — `adb devices`, `<provider> --version` — that are logically synchronous.

use std::io;
use std::os::fd::AsRawFd;
use std::process::{Command, ExitStatus, Output, Stdio};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;
use std::time::{Duration, Instant};

/// The longest sleep between checks on a process that has not exited yet, where nothing says when
/// it does: a group being ended, or a child on a system that gives no handle to wait on.
const POLL_MAX: Duration = Duration::from_millis(5);
/// The first of those sleeps; they double from here to [`POLL_MAX`].
const POLL_MIN: Duration = Duration::from_micros(150);
/// The most of each stream a caller gets back. The rest is still read, so the child never
/// blocks on a full pipe, but dropped: a runaway child cannot grow the handler's memory.
const MAX_OUTPUT: usize = 64 * 1024 * 1024;
/// How long past the child's end the pipes may take to close. Killing the process group closes
/// them at once; only a descendant that left the group (`setsid`, a daemonizing server) can
/// hold them open, and the call does not wait for it: Unreal leaves such a server behind, which kept
/// a test run of seconds waiting for its deadline half an hour later.
const DRAIN_GRACE: Duration = Duration::from_millis(250);
/// How long a child past its deadline has to exit on SIGTERM before it is SIGKILLed.
pub(crate) const TERM_GRACE: Duration = Duration::from_secs(1);

thread_local! {
    /// What says the work on this thread is no longer wanted ([`stoppable`]).
    static STOP: std::cell::RefCell<Option<Arc<AtomicBool>>> = const { std::cell::RefCell::new(None) };
}

/// How often a child started under [`stoppable`] is checked for being no longer wanted.
const STOP_POLL: Duration = Duration::from_millis(50);

/// Run `work` on this thread so that setting `stop` ends it early: every child it starts through
/// this module ends as at its deadline (its whole tree for [`output_of_tree`]), and a wait of its
/// own asks [`stop_flag`]. For a tool call the person stopped, whose answer nobody reads any more.
pub fn stoppable<T>(stop: Arc<AtomicBool>, work: impl FnOnce() -> T) -> T {
    let before = STOP.with(|flag| flag.replace(Some(stop)));
    let out = work();
    STOP.with(|flag| *flag.borrow_mut() = before);
    out
}

/// The flag of the [`stoppable`] work this thread does, for a wait that runs elsewhere.
pub fn stop_flag() -> Option<Arc<AtomicBool>> {
    STOP.with(|flag| flag.borrow().clone())
}

/// Start `cmd` in a session of its own (`setsid`): no terminal's hangup and no signal to the
/// group that started it reaches it. A background run's process is started so.
pub fn own_session(cmd: &mut Command) {
    use std::os::unix::process::CommandExt;
    // SAFETY: setsid is async-signal-safe and touches nothing of the parent's.
    unsafe {
        cmd.pre_exec(|| {
            libc::setsid();
            Ok(())
        });
    }
}

/// Take in the ended processes left to this one as their reaper (`peer::become_subreaper`), or each
/// stays a dead entry for as long as this process runs. `own` is the one child something here
/// waits for, which is its waiter's to take. For a process with that one child, `relay turn`; the
/// engine, which has many, has a reaper of its own (`peer::spawn_orphan_reaper`).
pub fn bury(own: Option<u32>) {
    loop {
        // SAFETY: `info` is plain data the call fills in; WNOWAIT leaves the child to be taken.
        let ended = unsafe {
            let mut info: libc::siginfo_t = std::mem::zeroed();
            if libc::waitid(libc::P_ALL, 0, &mut info, libc::WEXITED | libc::WNOHANG | libc::WNOWAIT) != 0 {
                return;
            }
            info.si_pid()
        };
        if ended <= 0 || u32::try_from(ended).ok() == own {
            return;
        }
        // SAFETY: takes one child already seen to have ended.
        unsafe {
            libc::waitpid(ended, std::ptr::null_mut(), libc::WNOHANG);
        }
    }
}

/// Run `cmd` to completion, or kill it once `timeout` elapses.
///
/// Returns `Ok(None)` when the child outlived the deadline. `stdin` is closed, and one wait is
/// woken by the child's end and by whatever either output pipe holds, so a child that writes more
/// than a pipe buffer can never deadlock it and none is answered later than it ended. Each stream
/// keeps at most [`MAX_OUTPUT`] bytes, and is read only until the child has ended (plus
/// [`DRAIN_GRACE`]): a pipe still held open by an escaped descendant yields what it has delivered so far.
pub fn output_with_timeout(cmd: &mut Command, timeout: Duration) -> io::Result<Option<Output>> {
    run(cmd, None, timeout, false)
}

/// [`output_with_timeout`] for a program whose children leave its process group, as Unreal's build
/// tool does: at the deadline everything it started ends with it. Left running, a stuck build keeps
/// the lock every other build waits for. Not for a tool that may have started a server others use.
pub fn output_of_tree(cmd: &mut Command, timeout: Duration) -> io::Result<Option<Output>> {
    run(cmd, None, timeout, true)
}

/// [`output_with_timeout`] for a tool that reads an answer from stdin: `input` is written on
/// its own thread and stdin is then closed, so a child that never reads cannot block the wait.
pub fn output_with_input(cmd: &mut Command, input: &[u8], timeout: Duration) -> io::Result<Option<Output>> {
    run(cmd, Some(input.to_vec()), timeout, false)
}

/// How often, and how long apart, a spawn refused with `ETXTBSY` is tried again.
const BUSY_TEXT_RETRIES: u32 = 5;
const BUSY_TEXT_PAUSE: Duration = Duration::from_millis(5);

/// `cmd.spawn()`, tried again a few times while the program is "Text file busy". Exec refuses a
/// file some process holds open for writing, and a script Relay (or a test) has just written can
/// be held that way for a moment by a child another thread forked meanwhile: the child inherits
/// the write handle until its own exec closes it. Waiting a few milliseconds is enough.
fn spawn_past_busy_text(cmd: &mut Command) -> io::Result<std::process::Child> {
    let mut pause = BUSY_TEXT_PAUSE;
    for _ in 0..BUSY_TEXT_RETRIES {
        match cmd.spawn() {
            Err(e) if e.raw_os_error() == Some(libc::ETXTBSY) => {
                std::thread::sleep(pause);
                pause *= 2;
            }
            other => return other,
        }
    }
    cmd.spawn()
}

fn run(cmd: &mut Command, input: Option<Vec<u8>>, timeout: Duration, tree: bool) -> io::Result<Option<Output>> {
    #[cfg(unix)]
    {
        use std::os::unix::process::CommandExt;
        cmd.process_group(0);
    }
    cmd.stdin(if input.is_some() { Stdio::piped() } else { Stdio::null() })
        .stdout(Stdio::piped())
        .stderr(Stdio::piped());
    let mut child = spawn_past_busy_text(cmd)?;
    if let (Some(input), Some(mut stdin)) = (input, child.stdin.take()) {
        std::thread::spawn(move || {
            let _ = io::Write::write_all(&mut stdin, &input);
        });
    }

    let pid = child.id();
    let mut pipes = [Pipe::new(child.stdout.take()), Pipe::new(child.stderr.take())];
    let ended = Ended::of(pid);

    let mut deadline = Instant::now() + timeout;
    let mut interval = POLL_MIN;
    let stop = stop_flag();
    let status: Option<ExitStatus> = loop {
        if let Some(status) = child.try_wait()? {
            break Some(status);
        }
        let mut now = Instant::now();
        // No longer wanted: ended as at its deadline, which is now.
        if stop.as_ref().is_some_and(|stop| stop.load(Ordering::Relaxed)) && now < deadline {
            deadline = now;
            now = Instant::now();
        }
        if now < deadline {
            // Without a handle on the child its end is looked for every so often; whether it is
            // still wanted, as often as that is asked.
            let left = if ended.0.is_some() { deadline - now } else { interval.min(deadline - now) };
            let left = if stop.is_some() { left.min(STOP_POLL) } else { left };
            wait(&mut pipes, &ended, left);
            interval = (interval * 2).min(POLL_MAX);
            continue;
        }
        // Before its parents end: an orphan's line to this child is gone.
        let below = if tree { descendants(pid) } else { Vec::new() };
        below.iter().for_each(|one| signal_one(one, Signal::Term));
        terminate_group(pid, TERM_GRACE, || {
            pipes.iter_mut().for_each(Pipe::read);
            !matches!(child.try_wait(), Ok(None))
        });
        below.iter().for_each(|one| signal_one(one, Signal::Kill));
        let _ = child.kill();
        let _ = child.wait();
        break None;
    };

    // A short-lived probe must not leave descendants holding its pipes open.
    signal_group(pid, Signal::Kill);
    let until = Instant::now() + DRAIN_GRACE;
    loop {
        pipes.iter_mut().for_each(Pipe::read);
        let left = until.saturating_duration_since(Instant::now());
        if left.is_zero() || pipes.iter().all(|pipe| pipe.file.is_none()) {
            break;
        }
        wait(&mut pipes, &Ended(None), left);
    }
    let [stdout, stderr] = pipes.map(|pipe| pipe.held);
    Ok(status.map(|status| Output {
        status,
        stdout,
        stderr,
    }))
}

/// End process group `pgid`: SIGTERM first, then SIGKILL to whatever is left once `exited` says
/// its leader is gone or `grace` has passed. Git removes its `index.lock` and ref locks on
/// SIGTERM, while a SIGKILLed git leaves them behind to block every later git command in that
/// checkout (RA-160); a build's children (gradle, a test harness) clean up the same way. The
/// SIGKILL goes to the group even after the leader exits: a descendant still in it holds pipes.
pub fn terminate_group(pgid: u32, grace: Duration, mut exited: impl FnMut() -> bool) {
    signal_group(pgid, Signal::Term);
    let until = Instant::now() + grace;
    // A SIGTERMed git is usually gone in a few milliseconds: look soon, then back off.
    let mut interval = POLL_MIN;
    while Instant::now() < until && !exited() {
        std::thread::sleep(interval);
        interval = (interval * 2).min(POLL_MAX);
    }
    signal_group(pgid, Signal::Kill);
}

/// SIGTERM to process group `pgid`, and nothing more: for a caller whose child's own wait loop
/// finishes the job with [`terminate_group`]. A SIGKILL sent later from here could land on the
/// group after that loop has reaped it.
pub fn ask_group_to_stop(pgid: u32) {
    signal_group(pgid, Signal::Term);
}

/// [`terminate_group`] for a caller that must not wait, one holding the store's lock or the
/// child's slot: the grace runs out on a thread of its own.
pub fn terminate_group_soon(pgid: u32, grace: Duration) {
    signal_group(pgid, Signal::Term);
    let started = std::thread::Builder::new().name("group-stop".into()).spawn(move || {
        std::thread::sleep(grace);
        signal_group(pgid, Signal::Kill);
    });
    if started.is_err() {
        signal_group(pgid, Signal::Kill);
    }
}

/// Every process below `pid` as `(pid, start time)`, which no later process shares.
fn descendants(pid: u32) -> Vec<(u32, u64)> {
    let all: Vec<(u32, crate::peer::Stat)> = std::fs::read_dir("/proc").into_iter().flatten().flatten()
        .filter_map(|entry| entry.file_name().to_str()?.parse().ok())
        .filter_map(|pid| Some((pid, crate::peer::proc_stat(pid)?)))
        .collect();
    let mut found = Vec::new();
    let mut parents = vec![pid];
    while let Some(parent) = parents.pop() {
        for (pid, stat) in all.iter().filter(|(_, stat)| stat.ppid == parent) {
            found.push((*pid, stat.start));
            parents.push(*pid);
        }
    }
    found
}

fn signal_one(&(pid, start): &(u32, u64), signal: Signal) {
    #[cfg(unix)]
    if crate::peer::proc_stat(pid).is_some_and(|stat| stat.start == start) {
        if let Ok(pid @ 2..) = i32::try_from(pid) {
            unsafe { libc::kill(pid, signal.number()); }
        }
    }
    #[cfg(not(unix))]
    let _ = (pid, start, signal);
}

#[derive(Clone, Copy)]
enum Signal {
    Term,
    Kill,
}

#[cfg(unix)]
impl Signal {
    fn number(self) -> i32 {
        match self {
            Signal::Term => libc::SIGTERM,
            Signal::Kill => libc::SIGKILL,
        }
    }
}

fn signal_group(pgid: u32, signal: Signal) {
    #[cfg(unix)]
    {
        // Never 0 or 1: kill(0, …) is this process's own group, kill(-1, …) every process this
        // user may signal.
        if let Ok(pgid @ 2..) = i32::try_from(pgid) {
            unsafe { libc::kill(-pgid, signal.number()); }
        }
    }
    #[cfg(not(unix))]
    let _ = (pgid, signal);
}

/// Make a network `git` command fail instead of waiting for a person: no terminal prompt, no
/// GUI askpass (an empty `GIT_ASKPASS` skips `core.askPass` and `SSH_ASKPASS` too), and a
/// transfer that stalls below 1 KB/s for a minute is abandoned. Credential helpers still run.
/// Call before adding the subcommand: the `-c` options belong to `git` itself.
pub fn quiet_network_git(cmd: &mut Command) {
    cmd.env("GIT_TERMINAL_PROMPT", "0")
        .env("GIT_ASKPASS", "")
        .env("GCM_INTERACTIVE", "never")
        .args(["-c", "http.lowSpeedLimit=1000", "-c", "http.lowSpeedTime=60"]);
}

/// One of a child's output pipes, and what was read of it.
struct Pipe {
    /// Gone once the pipe reached its end, or failed.
    file: Option<std::fs::File>,
    held: Vec<u8>,
}

impl Pipe {
    fn new(from: Option<impl Into<std::os::fd::OwnedFd>>) -> Pipe {
        let file = from.map(|pipe| std::fs::File::from(pipe.into()));
        if let Some(file) = &file {
            // This end alone: the child's end is an open file of its own.
            unsafe {
                let flags = libc::fcntl(file.as_raw_fd(), libc::F_GETFL);
                libc::fcntl(file.as_raw_fd(), libc::F_SETFL, flags | libc::O_NONBLOCK);
            }
        }
        Pipe { file, held: Vec::new() }
    }

    /// Take what the pipe holds now, which is never waited for. As many reads as empty a full
    /// pipe, so that one child writing without end still lets its deadline be looked at.
    fn read(&mut self) {
        let mut chunk = [0u8; 64 * 1024];
        for _ in 0..16 {
            let Some(file) = &mut self.file else { return };
            match io::Read::read(file, &mut chunk) {
                Ok(count) if count > 0 => {
                    let room = MAX_OUTPUT.saturating_sub(self.held.len());
                    self.held.extend_from_slice(&chunk[..count.min(room)]);
                }
                Err(error) if error.kind() == io::ErrorKind::Interrupted => {}
                Err(error) if error.kind() == io::ErrorKind::WouldBlock => return,
                _ => self.file = None,
            }
        }
    }
}

/// A handle on a process that reads as ready once it has ended (Linux's pidfd). It ends no one
/// and reaps no one; none where the system has none to give.
struct Ended(Option<std::os::fd::OwnedFd>);

impl Ended {
    fn of(pid: u32) -> Ended {
        #[cfg(target_os = "linux")]
        {
            let fd = unsafe { libc::syscall(libc::SYS_pidfd_open, pid as libc::pid_t, 0) };
            Ended(i32::try_from(fd).ok().filter(|fd| *fd >= 0).map(|fd| unsafe { std::os::fd::FromRawFd::from_raw_fd(fd) }))
        }
        #[cfg(not(target_os = "linux"))]
        {
            let _ = pid;
            Ended(None)
        }
    }
}

/// Sleep until a pipe has something (which is read), the child has ended, or `most` has passed.
fn wait(pipes: &mut [Pipe; 2], ended: &Ended, most: Duration) {
    let of = |fd: Option<i32>| libc::pollfd { fd: fd.unwrap_or(-1), events: libc::POLLIN, revents: 0 };
    let [out, err] = &*pipes;
    let mut fds = [of(out.file.as_ref().map(AsRawFd::as_raw_fd)), of(err.file.as_ref().map(AsRawFd::as_raw_fd)), of(ended.0.as_ref().map(AsRawFd::as_raw_fd))];
    // Up to the next millisecond, so that the last part of a wait is not spent asking.
    let ms = i32::try_from(most.as_micros().div_ceil(1000)).unwrap_or(i32::MAX);
    if unsafe { libc::poll(fds.as_mut_ptr(), fds.len() as libc::nfds_t, ms) } > 0 {
        pipes.iter_mut().zip(&fds).filter(|(_, fd)| fd.revents != 0).for_each(|(pipe, _)| pipe.read());
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// The race that failed CI once (`Text file busy` from a test's fake `adb`), made on purpose:
    /// a script still open for writing cannot be run, and is run once the handle is gone.
    #[test]
    fn a_script_held_open_for_writing_a_moment_still_runs() {
        use std::io::Write;
        use std::os::unix::fs::PermissionsExt;
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("script");
        let mut file = std::fs::File::create(&path).unwrap();
        file.write_all(b"#!/bin/sh\necho ran\n").unwrap();
        std::fs::set_permissions(&path, std::fs::Permissions::from_mode(0o755)).unwrap();
        let busy = Command::new(&path).spawn().map(|_| ()).unwrap_err();
        assert_eq!(busy.raw_os_error(), Some(libc::ETXTBSY), "{busy}");
        let closer = std::thread::spawn(move || {
            std::thread::sleep(Duration::from_millis(15));
            drop(file);
        });
        let output = output_with_timeout(&mut Command::new(&path), Duration::from_secs(5)).unwrap().unwrap();
        closer.join().unwrap();
        assert_eq!(output.stdout, b"ran\n");
    }

    #[test]
    fn a_child_that_finishes_returns_its_output() {
        let mut cmd = Command::new("sh");
        cmd.args(["-c", "printf hello"]);
        let out = output_with_timeout(&mut cmd, Duration::from_secs(5))
            .unwrap()
            .expect("the child exited well inside the deadline");
        assert!(out.status.success());
        assert_eq!(String::from_utf8_lossy(&out.stdout), "hello");
    }

    #[test]
    fn a_child_that_hangs_is_killed_at_the_deadline() {
        let mut cmd = Command::new("sh");
        cmd.args(["-c", "sleep 30"]);
        let started = Instant::now();
        let out = output_with_timeout(&mut cmd, Duration::from_millis(150)).unwrap();
        assert!(out.is_none(), "a hung child must report a timeout");
        assert!(started.elapsed() < Duration::from_secs(5), "the wait must not outlive the deadline");
    }

    #[test]
    fn input_reaches_the_child_and_stdin_closes_after_it() {
        let mut cmd = Command::new("sh");
        cmd.args(["-c", "read answer; echo got:$answer; cat"]);
        let out = output_with_input(&mut cmd, b"no\n", Duration::from_secs(5))
            .unwrap()
            .expect("stdin closes after the input, so `cat` sees EOF");
        assert_eq!(String::from_utf8_lossy(&out.stdout), "got:no\n");
    }

    #[test]
    fn output_larger_than_a_pipe_buffer_does_not_deadlock() {
        // 1 MiB is well past the 64 KiB pipe buffer: without the draining threads this hangs.
        let mut cmd = Command::new("sh");
        cmd.args(["-c", "yes 0123456789 | head -c 1048576"]);
        let out = output_with_timeout(&mut cmd, Duration::from_secs(10))
            .unwrap()
            .expect("draining the pipes keeps the child from blocking on write");
        assert_eq!(out.stdout.len(), 1_048_576);
    }

    #[test]
    fn a_descendant_outside_the_group_cannot_hold_the_call_past_its_childs_end() {
        // `setsid` leaves the process group, so the group kill misses it and it keeps stdout open.
        let mut cmd = Command::new("sh");
        cmd.args(["-c", "setsid sleep 4 & echo done"]);
        let started = Instant::now();
        let out = output_with_timeout(&mut cmd, Duration::from_secs(60)).unwrap().unwrap();
        assert!(started.elapsed() < Duration::from_secs(2), "the drains outlived the child: {:?}", started.elapsed());
        assert!(String::from_utf8_lossy(&out.stdout).contains("done"));
    }

    #[test]
    fn a_tree_ends_with_its_root_whatever_group_it_is_in() {
        let dir = tempfile::tempdir().unwrap();
        let note = dir.path().join("pid");
        let mut cmd = Command::new("sh");
        // As Unreal's build tool: a child in a session of its own, with a child that ignores SIGTERM.
        cmd.args(["-c", "setsid sh -c 'trap \"\" TERM; echo $$ > \"$0\"; while :; do sleep 0.1; done' \"$0\" & wait"]).arg(&note);
        assert!(output_of_tree(&mut cmd, Duration::from_millis(700)).unwrap().is_none());
        let pid: u32 = std::fs::read_to_string(&note).unwrap().trim().parse().unwrap();
        let until = Instant::now() + Duration::from_secs(3);
        while crate::peer::proc_stat(pid).is_some_and(|stat| stat.state != 'Z') {
            assert!(Instant::now() < until, "{pid} outlived the call");
            std::thread::sleep(Duration::from_millis(20));
        }
    }

    /// A tool call the person stopped ends the tree it started at once, not at its deadline; and
    /// the flag is this work's alone.
    #[test]
    fn a_stopped_call_ends_what_it_started() {
        let stop = Arc::new(AtomicBool::new(false));
        let setter = stop.clone();
        std::thread::spawn(move || {
            std::thread::sleep(Duration::from_millis(300));
            setter.store(true, Ordering::Relaxed);
        });
        let since = Instant::now();
        let out = stoppable(stop, || {
            assert!(stop_flag().is_some());
            output_of_tree(Command::new("sh").args(["-c", "sleep 60 & wait"]), Duration::from_secs(60)).unwrap()
        });
        assert!(out.is_none(), "ended, as at a deadline");
        assert!(since.elapsed() < Duration::from_secs(5), "it took {:?}", since.elapsed());
        assert!(stop_flag().is_none(), "the flag goes with the work");
        let fine = stoppable(Arc::new(AtomicBool::new(false)), || output_with_timeout(Command::new("true").arg("x"), Duration::from_secs(5)).unwrap());
        assert!(fine.is_some_and(|out| out.status.success()));
    }

    #[test]
    fn output_past_the_cap_is_read_but_not_kept() {
        let mut cmd = Command::new("sh");
        cmd.args(["-c", &format!("head -c {} /dev/zero", MAX_OUTPUT + 1024 * 1024)]);
        let out = output_with_timeout(&mut cmd, Duration::from_secs(20))
            .unwrap()
            .expect("the child is never blocked on a full pipe");
        assert!(out.status.success());
        assert_eq!(out.stdout.len(), MAX_OUTPUT);
    }

    #[test]
    fn descendants_cannot_keep_probe_pipes_open_after_parent_exit() {
        let mut cmd = Command::new("sh");
        cmd.args(["-c", "sleep 30 & echo done"]);
        let started = Instant::now();
        let out = output_with_timeout(&mut cmd, Duration::from_millis(150)).unwrap().unwrap();
        assert!(started.elapsed() < Duration::from_secs(1));
        assert!(String::from_utf8_lossy(&out.stdout).contains("done"));
    }
}

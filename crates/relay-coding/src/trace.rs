//! Runs a program and learns which lines of the project it ran, without building it again: a stop is
//! put where the code of each begins, the first time through meets it, and it is taken out for good.
//! So a loop costs what one round of it does.
//!
//! Linux on x86-64 alone; anywhere else [`run`] says it cannot.

use crate::program::Program;
use std::io;
use std::process::{Child, Command, ExitStatus};

/// How a followed program went.
pub struct Ran {
    pub status: ExitStatus,
    /// What it printed, on both streams.
    pub out: Vec<u8>,
    /// Which lines ran, by their place in [`Program::lines`].
    pub lines: Vec<u32>,
    /// It started a program built beside it, or itself again: what that ran is not known.
    pub started: bool,
}

/// Runs `command`, which must start `program`.
#[cfg(all(target_os = "linux", target_arch = "x86_64"))]
pub fn run(command: &mut Command, program: &Program) -> io::Result<Ran> {
    use std::io::Read;
    use std::os::unix::process::CommandExt;
    let (mut read, write) = io::pipe()?;
    command.stdin(std::process::Stdio::null()).stdout(write.try_clone()?).stderr(write);
    // SAFETY: one system call, on the new process alone, between its fork and its exec.
    unsafe {
        command.pre_exec(|| if libc::ptrace(libc::PTRACE_TRACEME, 0, 0, 0) == -1 { Err(io::Error::last_os_error()) } else { Ok(()) });
    }
    let child = command.spawn()?;
    // The command's own copies of the pipe would keep the read open for ever.
    *command = Command::new("true");
    let reads = std::thread::spawn(move || { let mut out = Vec::new(); let _ = read.read_to_end(&mut out); out });
    // The process that started it is the only thread that may ask about it: this one.
    let followed = imp::follow(&child, program);
    let (status, mut lines, started) = match followed { Ok(done) => done, Err(error) => { imp::end(child); return Err(error); } };
    let out = reads.join().unwrap_or_default();
    lines.sort_unstable();
    lines.dedup();
    Ok(Ran { status, out, lines, started })
}

#[cfg(not(all(target_os = "linux", target_arch = "x86_64")))]
pub fn run(_: &mut Command, _: &Program) -> io::Result<Ran> {
    Err(io::Error::new(io::ErrorKind::Unsupported, "only Linux on x86-64 can be asked which functions ran"))
}

#[cfg(all(target_os = "linux", target_arch = "x86_64"))]
mod imp {
    use super::*;
    use std::collections::HashMap;
    use std::fs::File;
    use std::os::unix::fs::FileExt;
    use std::os::unix::process::ExitStatusExt;

    fn ask(request: libc::c_uint, pid: i32, data: usize) -> io::Result<()> {
        // SAFETY: requests that read or write no memory of ours; the kernel checks the process.
        if unsafe { libc::ptrace(request, pid, 0usize, data) } == -1 { Err(io::Error::last_os_error()) } else { Ok(()) }
    }

    pub fn end(mut child: Child) {
        let _ = child.kill();
        let _ = child.wait();
    }

    /// Where the program was put: its entry in memory, as the kernel told it, less the file's.
    fn moved(pid: i32, program: &Program) -> io::Result<u64> {
        let told = std::fs::read(format!("/proc/{pid}/auxv"))?;
        let word = |bytes: &[u8]| u64::from_ne_bytes(bytes.try_into().unwrap_or_default());
        told.chunks_exact(16).find(|pair| word(&pair[..8]) == libc::AT_ENTRY).map(|pair| word(&pair[8..]) - program.entry)
            .ok_or_else(|| io::Error::other("the program's place in memory is not told"))
    }

    fn wait(pid: i32) -> io::Result<(i32, i32)> {
        let mut status = 0;
        loop {
            // SAFETY: `status` is ours for the call. `__WNOTHREAD`: other threads follow programs of their own.
            let got = unsafe { libc::waitpid(pid, &mut status, libc::__WALL | libc::__WNOTHREAD) };
            if got > 0 { return Ok((got, status)); }
            let error = io::Error::last_os_error();
            if error.kind() != io::ErrorKind::Interrupted { return Err(error); }
        }
    }

    pub fn follow(child: &Child, program: &Program) -> io::Result<(ExitStatus, Vec<u32>, bool)> {
        let main = child.id() as i32;
        let (_, status) = wait(main)?;
        if !libc::WIFSTOPPED(status) { return Ok((ExitStatus::from_raw(status), Vec::new(), false)); }
        // Its threads and what it forks are followed too, and nothing outlives this thread.
        let follow = libc::PTRACE_O_TRACECLONE | libc::PTRACE_O_TRACEFORK | libc::PTRACE_O_TRACEVFORK | libc::PTRACE_O_TRACEEXEC | libc::PTRACE_O_EXITKILL;
        ask(libc::PTRACE_SETOPTIONS, main, follow as usize)?;
        // `target/debug` for `target/debug/deps/all-054bfff806ed2bb1`.
        let exe = |pid: i32| std::fs::read_link(format!("/proc/{pid}/exe")).ok();
        let built = exe(main).and_then(|own| own.ancestors().nth(if own.parent().is_some_and(|folder| folder.ends_with("deps")) { 2 } else { 1 }).map(std::path::Path::to_owned));
        let mut started = false;
        let base = moved(main, program)?;
        let memory = |pid: i32| File::options().read(true).write(true).open(format!("/proc/{pid}/mem"));
        let own = memory(main)?;
        for (at, page) in program.pages() { own.write_all_at(page, base + at)?; }
        let mut memories: HashMap<i32, File> = HashMap::from([(main, own)]);
        let mut ran = Vec::new();
        ask(libc::PTRACE_CONT, main, 0)?;
        loop {
            let (pid, status) = wait(-1)?;
            if libc::WIFEXITED(status) || libc::WIFSIGNALED(status) {
                memories.remove(&pid);
                if pid == main { return Ok((ExitStatus::from_raw(status), ran, started)); }
                continue;
            }
            let (signal, event) = (libc::WSTOPSIG(status), status >> 16);
            let mut pass = 0;
            if event == libc::PTRACE_EVENT_EXEC && pid != main {
                // Another program now (git, a shell): none of ours, and it runs on its own.
                memories.remove(&pid);
                started |= built.as_ref().is_some_and(|built| exe(pid).is_some_and(|exe| exe.starts_with(built)));
                let _ = ask(libc::PTRACE_DETACH, pid, 0);
                continue;
            } else if event != 0 {
                // A thread or a process began.
            } else if signal == libc::SIGTRAP {
                match met(pid, base, program, &mut memories, &memory) { Some(lines) => ran.extend(lines), None => pass = signal }
            } else if signal == libc::SIGSTOP && !memories.contains_key(&pid) {
                // How a new thread or process starts under a follower.
                if let Ok(memory) = memory(pid) { memories.insert(pid, memory); }
            } else {
                pass = signal;
            }
            // Gone meanwhile is no failure of ours: its end is waited for above.
            let _ = ask(libc::PTRACE_CONT, pid, pass as usize);
        }
    }

    /// The lines whose stop `pid` met: taken out, and the thread put back before it.
    fn met<'a>(pid: i32, base: u64, program: &'a Program, memories: &mut HashMap<i32, File>, memory: &impl Fn(i32) -> io::Result<File>) -> Option<&'a [u32]> {
        // SAFETY: plain numbers, all of them valid as zero; the kernel fills them for the call.
        let mut registers: libc::user_regs_struct = unsafe { std::mem::zeroed() };
        // SAFETY: as above; `registers` is ours for the call.
        if unsafe { libc::ptrace(libc::PTRACE_GETREGS, pid, 0usize, &mut registers) } == -1 { return None; }
        let at = registers.rip.wrapping_sub(1);
        let number = program.stop(at.wrapping_sub(base))?;
        let stop = program.told(number);
        if let std::collections::hash_map::Entry::Vacant(entry) = memories.entry(pid) { entry.insert(memory(pid).ok()?); }
        // Two threads can meet one stop: each puts the same byte back.
        let memory = &memories[&pid];
        memory.write_all_at(&[stop.byte], at).ok()?;
        // The same line elsewhere in the function has nothing more to tell.
        let mut other = stop.next;
        while other != number {
            let stop = program.told(other);
            memory.write_all_at(&[stop.byte], base + stop.at).ok()?;
            other = stop.next;
        }
        registers.rip = at;
        // SAFETY: as above.
        if unsafe { libc::ptrace(libc::PTRACE_SETREGS, pid, 0usize, &registers) } == -1 { return None; }
        Some(program.lines_of(stop))
    }
}

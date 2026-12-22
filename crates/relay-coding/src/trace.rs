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
    /// It started another program built beside it: what that ran is not known.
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
        told.as_chunks::<16>().0.iter().find(|pair| word(&pair[..8]) == libc::AT_ENTRY).map(|pair| word(&pair[8..]) - program.entry)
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
        let own = exe(main);
        let built = own.as_ref().and_then(|own| own.ancestors().nth(if own.parent().is_some_and(|folder| folder.ends_with("deps")) { 2 } else { 1 }));
        let mut memories: HashMap<i32, Memory> = HashMap::from([(main, Memory::stopped(main, program)?)]);
        let (mut ran, mut started) = (Vec::new(), false);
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
            if event == libc::PTRACE_EVENT_EXEC {
                memories.remove(&pid);
                let new = exe(pid);
                if new.is_some() && new == own {
                    // Itself again, from its start.
                    if let Ok(memory) = Memory::stopped(pid, program) { memories.insert(pid, memory); }
                } else {
                    started |= new.is_some_and(|new| built.is_some_and(|built| new.starts_with(built)));
                    // Another program now (git, a shell): none of ours, and it runs on its own.
                    if pid != main { let _ = ask(libc::PTRACE_DETACH, pid, 0); continue; }
                }
            } else if event != 0 {
                // A thread or a process began.
            } else if signal == libc::SIGTRAP {
                match met(pid, program, &mut memories) { Some(lines) => ran.extend(lines), None => pass = signal }
            } else if signal == libc::SIGSTOP && !memories.contains_key(&pid) {
                // How a new thread or process starts under a follower.
                if let Ok(memory) = Memory::of(pid, program) { memories.insert(pid, memory); }
            } else {
                pass = signal;
            }
            // Gone meanwhile is no failure of ours: its end is waited for above.
            let _ = ask(libc::PTRACE_CONT, pid, pass as usize);
        }
    }

    /// A process's memory, and where the program was put in it.
    struct Memory {
        file: File,
        base: u64,
    }

    impl Memory {
        fn of(pid: i32, program: &Program) -> io::Result<Self> {
            Ok(Self { file: File::options().read(true).write(true).open(format!("/proc/{pid}/mem"))?, base: moved(pid, program)? })
        }

        /// With every stop put in: for a process that just began.
        fn stopped(pid: i32, program: &Program) -> io::Result<Self> {
            let memory = Self::of(pid, program)?;
            for (at, page) in program.pages() { memory.file.write_all_at(page, memory.base + at)?; }
            Ok(memory)
        }
    }

    /// The lines whose stop `pid` met: taken out, and the thread put back before it.
    fn met<'a>(pid: i32, program: &'a Program, memories: &mut HashMap<i32, Memory>) -> Option<&'a [u32]> {
        // SAFETY: plain numbers, all of them valid as zero; the kernel fills them for the call.
        let mut registers: libc::user_regs_struct = unsafe { std::mem::zeroed() };
        // SAFETY: as above; `registers` is ours for the call.
        if unsafe { libc::ptrace(libc::PTRACE_GETREGS, pid, 0usize, &mut registers) } == -1 { return None; }
        let at = registers.rip.wrapping_sub(1);
        if let std::collections::hash_map::Entry::Vacant(entry) = memories.entry(pid) { entry.insert(Memory::of(pid, program).ok()?); }
        let Memory { file: memory, base } = &memories[&pid];
        let number = program.stop(at.wrapping_sub(*base))?;
        let stop = program.told(number);
        // Two threads can meet one stop: each puts the same byte back.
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

#[cfg(all(test, target_os = "linux", target_arch = "x86_64"))]
mod tests {
    use super::*;

    /// Followed by the test under it: one side of it runs, on a thread of its own.
    #[test]
    fn followed() {
        let side = std::env::var_os("RELAY_NO_SUCH_NAME").is_some();
        std::thread::spawn(move || {
            if side {
                eprintln!("the side that does not run");
            } else {
                eprintln!("the side that runs");
            }
        }).join().unwrap();
    }

    #[test]
    fn the_lines_a_test_ran_are_told() {
        // `relay test` follows this very program while it learns, and one follower is all there is.
        if std::fs::read_to_string("/proc/self/status").unwrap().lines().any(|line| line.strip_prefix("TracerPid:").is_some_and(|pid| pid.trim() != "0")) { return; }
        let own = std::env::current_exe().unwrap();
        let root = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).ancestors().nth(2).unwrap();
        let program = Program::read(&own, root).unwrap();
        let ran = run(Command::new(&own).args(["--exact", "trace::tests::followed", "--nocapture"]), &program).unwrap();
        let out = String::from_utf8_lossy(&ran.out).into_owned();
        assert!(ran.status.success() && out.contains("the side that runs"), "{out}");
        assert!(!ran.started);
        let text = include_str!("trace.rs");
        let line = |of: &str| text.lines().position(|line| line.contains(&format!("eprintln!(\"{of}"))).unwrap() as u32 + 1;
        let lines: Vec<u32> = ran.lines.iter().map(|line| program.lines[*line as usize]).filter(|(file, _)| program.files[*file as usize] == "crates/relay-coding/src/trace.rs").map(|(_, line)| line).collect();
        assert!(lines.contains(&line("the side that runs")) && !lines.contains(&line("the side that does not run")), "{lines:?}");
        let error = run(&mut Command::new("/no/such/program"), &program).err().unwrap();
        assert_eq!(error.kind(), io::ErrorKind::NotFound);
    }
}

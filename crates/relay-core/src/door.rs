//! The sandbox's door: how `relay` reaches the engine from inside Claude Code's sandbox.
//!
//! On Linux that sandbox refuses every `socket(AF_UNIX)` (a seccomp filter), so a `relay` run
//! inside it cannot reach the engine's socket. Only a line Claude Code lets out whole
//! (`hooks::RELAY_OUTSIDE`) could, and `cd … && relay …`, a pipe, a loop or `"$RELAY_BIN"` is not
//! one. A FIFO is a file, not a socket: the sandbox opens one wherever it may read, a read-only
//! folder included. So the engine keeps one in the store's folder, `door/knock`, which sandboxed
//! commands see (`hooks::STORE_READ`), and a client asks it for a connection:
//!
//! 1. The client makes two FIFOs in a private folder of its temporary folder, which it may write:
//!    `up`, which it holds open itself to read and write, so the engine never reads an end from it
//!    before the client has written, and `down`.
//! 2. It writes one line to the door, `{"up": …, "down": …}`, shorter than `PIPE_BUF`, so the
//!    lines of clients writing at once never mix.
//! 3. The engine opens `up` to read and `down` to write, each only a FIFO of this user's, and
//!    serves the pair as it serves a socket connection: the same requests, events and frames.
//!    Either side closing is the connection ending.
//!
//! A FIFO carries no `SO_PEERCRED`, so what comes through the door names no process
//! (`peer::Peer::Unknown`): it never acts as `user` or `test`, only as an agent with its own
//! token, as every request of a sandboxed session's does.

use serde::{Deserialize, Serialize};
use std::fs::{File, OpenOptions};
use std::io::{self, Write};
use std::os::unix::fs::{DirBuilderExt, FileTypeExt, MetadataExt, OpenOptionsExt};
use std::path::{Path, PathBuf};
use std::time::{Duration, Instant};
use tokio::net::unix::pipe;

/// The door's folder in the store's folder, and the FIFO in it.
pub const DIR: &str = "door";
const KNOCK: &str = "knock";

/// What a connection through the door is to the engine (`peer::Peer::Unknown`).
pub const WHO: &str = "it came through the sandbox's door, which names no process";

/// A knock is written whole or not at all: Linux writes this much to a FIFO at once.
const PIPE_BUF: usize = 4096;

/// How long either side waits for the other to open its end.
const OPEN_WAIT: Duration = Duration::from_secs(5);

/// The door of the store whose folder is `store_dir`.
pub fn path(store_dir: &Path) -> PathBuf {
    store_dir.join(DIR).join(KNOCK)
}

#[derive(Serialize, Deserialize)]
struct Knock {
    up: PathBuf,
    down: PathBuf,
}

/// Opens the door at `door` (made afresh, this user's alone) and returns where knocks arrive.
/// The engine holds it open to write as well, so it reads no end when a client closes its side.
pub fn open(door: &Path) -> io::Result<pipe::Receiver> {
    let dir = door.parent().ok_or_else(|| invalid("the door has no folder"))?;
    match std::fs::DirBuilder::new().mode(0o700).create(dir) {
        Err(error) if error.kind() != io::ErrorKind::AlreadyExists => return Err(error),
        _ => {}
    }
    // A real folder of this user's: a link planted there would lead the door anywhere.
    let meta = std::fs::symlink_metadata(dir)?;
    if !meta.is_dir() || meta.uid() != uid() {
        return Err(invalid("the door's folder is not a folder of this user's"));
    }
    match std::fs::remove_file(door) {
        Err(error) if error.kind() != io::ErrorKind::NotFound => return Err(error),
        _ => {}
    }
    mkfifo(door)?;
    pipe::OpenOptions::new().read_write(true).open_receiver(door)
}

/// Answers the knock `line`: the client's `up` to read from and `down` to write to.
pub async fn answer(line: &str) -> io::Result<(pipe::Receiver, pipe::Sender)> {
    let knock: Knock = serde_json::from_str(line).map_err(|error| invalid(&format!("not a knock: {error}")))?;
    let up = own_fifo(&knock.up, false)?;
    // `down` has a reader once the client opens it, which it does after knocking.
    let since = Instant::now();
    let down = loop {
        match own_fifo(&knock.down, true) {
            Err(error) if error.raw_os_error() == Some(libc::ENXIO) && since.elapsed() < OPEN_WAIT => {
                tokio::time::sleep(Duration::from_millis(10)).await;
            }
            other => break other?,
        }
    };
    Ok((pipe::Receiver::from_file(up)?, pipe::Sender::from_file(down)?))
}

/// `path` opened without blocking, to `write` or to read, when it is a FIFO of this user's and
/// nothing else: never a link, and never another kind of file, whose opening alone can do
/// something (a device) or which a write would change.
fn own_fifo(path: &Path, write: bool) -> io::Result<File> {
    let own = |meta: &std::fs::Metadata| meta.file_type().is_fifo() && meta.uid() == uid();
    if !path.is_absolute() || !std::fs::symlink_metadata(path).is_ok_and(|meta| own(&meta)) {
        return Err(invalid(&format!("{} is not a FIFO of this user's", path.display())));
    }
    let file = OpenOptions::new().read(!write).write(write).custom_flags(libc::O_NONBLOCK | libc::O_NOFOLLOW).open(path)?;
    // What was opened, should it have changed since it was looked at.
    if !own(&file.metadata()?) {
        return Err(invalid(&format!("{} is not a FIFO of this user's", path.display())));
    }
    Ok(file)
}

/// Asks the engine behind `door` for a connection: what it writes, and where to write to it.
/// Fails at once when nothing reads the door (no engine, or one that has closed it), and after
/// [`OPEN_WAIT`] when the engine does not answer.
pub async fn knock(door: &Path) -> io::Result<(pipe::Receiver, pipe::Sender)> {
    // The door is this user's engine's, as the socket's owner is checked (RA-013): whoever reads
    // it receives the agent's token.
    let meta = std::fs::symlink_metadata(door)?;
    if !meta.file_type().is_fifo() || meta.uid() != uid() {
        return Err(io::Error::new(io::ErrorKind::PermissionDenied, format!("{} is not a door of this user's", door.display())));
    }
    let room = Room::new()?;
    let (up, down) = (room.0.join("up"), room.0.join("down"));
    mkfifo(&up)?;
    mkfifo(&down)?;
    // Its own reader as well, so opening it never waits and the engine reads no end before this
    // side has written.
    let sender = pipe::OpenOptions::new().read_write(true).open_sender(&up)?;
    let line = serde_json::to_string(&Knock { up: up.clone(), down: down.clone() }).map_err(|error| invalid(&error.to_string()))? + "\n";
    if line.len() > PIPE_BUF {
        return Err(invalid("the temporary folder's name is too long for a knock"));
    }
    let mut at_door = OpenOptions::new().write(true).custom_flags(libc::O_NONBLOCK | libc::O_NOFOLLOW).open(door).map_err(|error| {
        if error.raw_os_error() == Some(libc::ENXIO) {
            io::Error::new(io::ErrorKind::NotConnected, "no engine reads it")
        } else {
            error
        }
    })?;
    let since = Instant::now();
    loop {
        match at_door.write(line.as_bytes()) {
            Ok(written) if written == line.len() => break,
            Ok(_) => return Err(invalid("the knock was cut short")),
            Err(error) if error.kind() == io::ErrorKind::WouldBlock && since.elapsed() < OPEN_WAIT => {
                tokio::time::sleep(Duration::from_millis(10)).await;
            }
            Err(error) => return Err(error),
        }
    }
    drop(at_door);
    // Opening `down` to read waits for the engine to open it to write, so on a thread of its own,
    // which this side stops waiting for at [`OPEN_WAIT`].
    let (opened, wait) = tokio::sync::oneshot::channel();
    let opening = down.clone();
    std::thread::spawn(move || {
        let _ = opened.send(File::open(&opening));
    });
    let receiver = match tokio::time::timeout(OPEN_WAIT, wait).await {
        Ok(Ok(file)) => pipe::Receiver::from_file(file?)?,
        Ok(Err(_)) => return Err(invalid("the wait for the engine ended")),
        Err(_) => {
            // A writer of our own lets the waiting thread go.
            let _ = OpenOptions::new().read(true).write(true).custom_flags(libc::O_NONBLOCK).open(&down);
            return Err(io::Error::new(io::ErrorKind::TimedOut, "the engine did not answer"));
        }
    };
    Ok((receiver, sender))
}

/// A private folder in the temporary folder for one knock's FIFOs, gone with it: each side has
/// them open by then.
struct Room(PathBuf);

impl Room {
    fn new() -> io::Result<Room> {
        static NEXT: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(0);
        let base = std::env::temp_dir();
        for _ in 0..16 {
            let n = NEXT.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
            let nanos = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map(|d| d.subsec_nanos()).unwrap_or(0);
            let dir = base.join(format!(".relay-door-{}-{n}-{nanos}", std::process::id()));
            match std::fs::DirBuilder::new().mode(0o700).create(&dir) {
                Ok(()) => return Ok(Room(dir)),
                Err(error) if error.kind() == io::ErrorKind::AlreadyExists => continue,
                Err(error) => return Err(error),
            }
        }
        Err(io::Error::new(io::ErrorKind::AlreadyExists, "no free name for the door's FIFOs"))
    }
}

impl Drop for Room {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

fn mkfifo(path: &Path) -> io::Result<()> {
    use std::os::unix::ffi::OsStrExt;
    let name = std::ffi::CString::new(path.as_os_str().as_bytes()).map_err(|_| invalid("a path with a NUL in it"))?;
    // SAFETY: `name` is a NUL-terminated path that outlives the call.
    if unsafe { libc::mkfifo(name.as_ptr(), 0o600) } != 0 {
        return Err(io::Error::last_os_error());
    }
    Ok(())
}

fn uid() -> u32 {
    // SAFETY: getuid cannot fail.
    unsafe { libc::getuid() }
}

fn invalid(why: &str) -> io::Error {
    io::Error::new(io::ErrorKind::InvalidInput, why.to_string())
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A knock that names a file, a link or a device is answered by nothing: the engine opens
    /// only FIFOs of this user's.
    #[test]
    fn the_engine_opens_only_this_users_fifos() {
        let dir = tempfile::tempdir().unwrap();
        let fifo = dir.path().join("fifo");
        mkfifo(&fifo).unwrap();
        let plain = dir.path().join("plain");
        std::fs::write(&plain, "keep").unwrap();
        let link = dir.path().join("link");
        std::os::unix::fs::symlink(&fifo, &link).unwrap();
        assert!(own_fifo(&fifo, false).is_ok());
        for refused in [plain.as_path(), link.as_path(), Path::new("/dev/null"), Path::new("fifo")] {
            assert!(own_fifo(refused, true).is_err(), "{}", refused.display());
        }
        assert_eq!(std::fs::read_to_string(&plain).unwrap(), "keep");
    }

    /// With nobody reading the door, a knock says so at once rather than waiting.
    #[tokio::test]
    async fn a_door_nobody_reads_is_said_at_once() {
        let dir = tempfile::tempdir().unwrap();
        let door = path(dir.path());
        drop(open(&door).unwrap());
        let since = Instant::now();
        let error = knock(&door).await.unwrap_err();
        assert_eq!(error.kind(), io::ErrorKind::NotConnected, "{error}");
        assert!(since.elapsed() < Duration::from_secs(1));
        assert_eq!(knock(&dir.path().join("none")).await.unwrap_err().kind(), io::ErrorKind::NotFound);
    }
}

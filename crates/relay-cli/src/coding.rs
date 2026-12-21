//! `relay where` and `relay log` (and `relay test`, in quick.rs): what makes coding cheaper for an
//! agent (docs/CODING.md). They answer from the files alone, so they work with no engine running
//! and inside a chat's sandbox.

use super::*;
use relay_coding::{builds, find, log};

#[derive(clap::Args)]
pub struct WhereArgs {
    /// A name (`Engine::register`), a few words (`how long an idle chat is kept`), a file or a folder
    #[arg(required = true)]
    what: Vec<String>,
    /// Only under this folder
    #[arg(long = "in", value_name = "FOLDER")]
    under: Option<String>,
    /// Every use and every item, however many
    #[arg(long)]
    all: bool,
}

pub fn find(args: &WhereArgs) -> Result<u8> {
    let here = std::env::current_dir().context("finding the current folder")?;
    let project = find::Project::open(&here).context("reading the project's files")?;
    // Paths are told from the project's root; one given from a folder inside it is found too.
    let from_root = |path: &str| -> String {
        let plain = path.trim_start_matches("./").trim_end_matches('/');
        let Ok(real) = std::fs::canonicalize(here.join(path)) else { return plain.to_owned() };
        real.strip_prefix(&project.root).map_or_else(|_| plain.to_owned(), |path| path.to_string_lossy().into_owned())
    };
    let words = args.what.join(" ");
    let words = if args.what.len() == 1 && here.join(&words).exists() { from_root(&words) } else { words };
    let under = args.under.as_deref().map(from_root).unwrap_or_default();
    print(&find::answer(&project, &find::Ask { words: &words, under: &under, all: args.all }))
}

/// Whole, or nothing: `| head` closing the pipe is no error of ours.
fn print(text: &str) -> Result<u8> {
    use std::io::Write;
    let _ = std::io::stdout().lock().write_all(text.as_bytes());
    Ok(0)
}

#[derive(clap::Args)]
pub struct LogArgs {
    /// A log to read; without it, the command after `--` is run and its output read
    file: Option<PathBuf>,
    /// The log is of a command that ended with this code: a short one is told whole and removed
    #[arg(long, value_name = "CODE", requires = "file", allow_negative_numbers = true)]
    ended: Option<i32>,
    /// The command to run, such as `cargo test`
    #[arg(last = true)]
    command: Vec<String>,
}

pub fn log(args: &LogArgs) -> Result<u8> {
    match (&args.file, args.command.split_first()) {
        (Some(file), None) => {
            let text = read(file)?;
            let Some(code) = args.ended else { return print(&log::Digest::of(&text).told(None, Some(&file.display().to_string()))) };
            let told = print(&ended(&text, code))?;
            // Told whole, so the file has nothing more to say.
            if text.len() <= log::SHORT { let _ = std::fs::remove_file(file); }
            Ok(told)
        }
        (None, Some((program, rest))) => {
            let (path, out) = place()?;
            println!("Log: {}", path.display());
            let status = std::process::Command::new(program).args(rest).stdout(out.try_clone()?).stderr(out).status()
                .map_err(|error| anyhow::Error::new(Exit(127, format!("running {program}: {error}"))))?;
            use std::os::unix::process::ExitStatusExt;
            let code = status.code().unwrap_or_else(|| 128 + status.signal().unwrap_or(0));
            print(&ended(&read(&path)?, code))?;
            Ok(code.clamp(0, 255) as u8)
        }
        _ => Err(anyhow::Error::new(Exit(2, "name a log to read, or a command to run after `--`: relay log -- cargo test".into()))),
    }
}

/// What a command's output comes to, its log named already.
fn ended(text: &str, code: i32) -> String {
    if text.len() <= log::SHORT { text.to_owned() } else { log::Digest::of(text).told(Some(code), None) }
}

/// A failed command's output: whole when it is short, else its errors and where the rest is.
pub fn failed(text: &str, code: i32) -> Result<String> {
    if text.len() <= log::SHORT { return Ok(text.trim_end().to_owned()); }
    let (path, mut file) = place()?;
    use std::io::Write;
    file.write_all(text.as_bytes()).with_context(|| format!("writing {}", path.display()))?;
    Ok(log::Digest::of(text).told(Some(code), Some(&path.display().to_string())).trim_end().to_owned())
}

/// A new file for a log, in the chat's own temporary folder.
pub fn place() -> Result<(PathBuf, std::fs::File)> {
    let dir = std::env::temp_dir();
    let path = dir.join(format!("build-log-{}", uuid::Uuid::new_v4().simple()));
    let file = std::fs::OpenOptions::new().create_new(true).append(true).open(&path).with_context(|| format!("making a log in {}", dir.display()))?;
    Ok((path, file))
}

/// A log's text: all of it, or the start and the end of one too big to hold.
fn read(path: &Path) -> Result<String> {
    use std::io::{Seek, SeekFrom};
    const MOST: u64 = 64 << 20;
    let mut file = std::fs::File::open(path).with_context(|| format!("opening {}", path.display()))?;
    let long = file.metadata().map_or(0, |file| file.len());
    let mut bytes = Vec::new();
    if long <= MOST {
        file.read_to_end(&mut bytes)?;
    } else {
        (&mut file).take(MOST / 2).read_to_end(&mut bytes)?;
        bytes.extend(format!("\n[{} MB in the middle not read]\n", (long - MOST) >> 20).bytes());
        file.seek(SeekFrom::End(-((MOST / 2) as i64)))?;
        file.read_to_end(&mut bytes)?;
    }
    Ok(String::from_utf8_lossy(&bytes).into_owned())
}

/// What Claude Code is told to run in place of a build it was let through to run, so that its log
/// comes back as its errors ([`builds`]); `None` for any other call. Only in the foreground: a
/// background command's output is read while it runs.
pub fn shortened(input: &Value) -> Option<Value> {
    let call = input["tool_input"].as_object().filter(|_| input["tool_name"] == "Bash")?;
    let command = call.get("command")?.as_str()?;
    if call.get("run_in_background") == Some(&json!(true)) || !builds::builds(command) { return None; }
    let relay = std::env::current_exe().ok()?;
    let mut call = call.clone();
    call.insert("command".into(), json!(builds::shortened(command, relay.to_str()?)));
    Some(Value::Object(call))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn call(command: &str) -> Value {
        json!({"tool_name": "Bash", "tool_input": {"command": command, "description": "Test", "timeout": 600_000}})
    }

    #[test]
    fn a_build_let_through_runs_with_its_log_told_short() {
        let instead = shortened(&call("cargo test -p a")).unwrap();
        assert!(instead["command"].as_str().unwrap().ends_with("fi\ncargo test -p a"), "{instead}");
        assert_eq!((&instead["description"], &instead["timeout"]), (&json!("Test"), &json!(600_000)), "the call's other words stay");
        assert_eq!(shortened(&call("git status")), None);
        let mut background = call("cargo test");
        background["tool_input"]["run_in_background"] = json!(true);
        assert_eq!(shortened(&background), None, "its output is read while it runs");

        let answer = |decision: &str| in_place(json!({"hookSpecificOutput": {"permissionDecision": decision}}), Some(instead.clone()));
        assert_eq!(answer("allow")["hookSpecificOutput"]["updatedInput"], instead);
        assert_eq!(answer("ask")["hookSpecificOutput"].get("updatedInput"), None, "the person is asked about the line the agent wrote");
    }

    #[test]
    fn a_long_log_is_shortened_and_a_short_one_told_whole() {
        assert_eq!(ended("error: nope\n", 1), "error: nope\n");
        let long = format!("{}error[E0308]: mismatched types\n  --> src/a.rs:3:5\n\n", "   Compiling a v1\n".repeat(200));
        let told = ended(&long, 101);
        assert!(told.starts_with("Failed (exit 101): 1 error.") && told.contains("src/a.rs:3:5") && told.contains("The whole log is 203 lines"), "{told}");
    }
}

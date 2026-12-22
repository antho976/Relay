//! Which of an agent's shell commands are builds and test runs, whose output is worth cutting
//! down to its errors ([`crate::log`]), and what runs in their place.
//!
//! Only a line whose whole output is a build's is taken: one that also prints something the agent
//! asked for (`git status && cargo build`), picks lines itself (`| tail`), sends them elsewhere or
//! asks for all of them (`--nocapture`) runs as it was written.

/// The words of one command, unquoted enough to know the program and its flags. `None` for a line
/// this does not read for sure: a substitution, a heredoc, a loop, a background job.
fn commands(line: &str) -> Option<Vec<Vec<String>>> {
    let mut out: Vec<Vec<String>> = vec![Vec::new()];
    let (mut word, mut open) = (String::new(), false);
    let mut chars = line.trim().chars().peekable();
    fn close(out: &mut [Vec<String>], word: &mut String, open: &mut bool) {
        if *open || !word.is_empty() { out.last_mut().unwrap().push(std::mem::take(word)); }
        *open = false;
    }
    while let Some(c) = chars.next() {
        match c {
            '\'' => { open = true; loop { match chars.next()? { '\'' => break, c => word.push(c) } } }
            '"' => {
                open = true;
                loop {
                    match chars.next()? {
                        '"' => break,
                        '\\' => word.push(chars.next()?),
                        '`' => return None,
                        '$' if chars.peek() == Some(&'(') => return None,
                        c => word.push(c),
                    }
                }
            }
            '\\' => match chars.next()? { '\n' => {}, c => word.push(c) },
            '`' | '(' | ')' | '{' | '}' | '<' | '|' if !(c == '|' && chars.peek() == Some(&'|')) => return None,
            '$' if chars.peek() == Some(&'(') => return None,
            '#' if word.is_empty() && !open => while chars.peek().is_some_and(|c| *c != '\n') { chars.next(); },
            '>' => {
                // `2>&1` and `2>/dev/null` leave the output where it was; anything else moves it.
                let from = word.as_str();
                if !(from.is_empty() || from == "2" || from == "1") || open { return None; }
                let error = from == "2";
                word.clear();
                let rest: String = std::iter::from_fn(|| chars.next_if(|c| !c.is_whitespace() && *c != ';')).collect();
                if !(error && (rest == "&1" || rest == "/dev/null")) { return None; }
            }
            '&' | '|' | ';' | '\n' => {
                close(&mut out, &mut word, &mut open);
                match c {
                    '&' if chars.next() != Some('&') => return None, // a background job
                    '|' => { chars.next(); }
                    _ => {}
                }
                if !out.last().unwrap().is_empty() { out.push(Vec::new()); }
            }
            c if c.is_whitespace() => close(&mut out, &mut word, &mut open),
            c => word.push(c),
        }
    }
    close(&mut out, &mut word, &mut open);
    out.retain(|command| !command.is_empty());
    Some(out)
}

enum Does {
    Builds,
    /// Prints nothing, or a word of its own (`echo`).
    Quiet,
    Other,
}

fn does(words: &[String]) -> Does {
    let mut words = words.iter().map(String::as_str).peekable();
    // `RUST_LOG=debug`, `time`, `timeout 600`, `nice -n 5`.
    loop {
        match words.peek() {
            None => return Does::Quiet,
            Some(word) if word.split_once('=').is_some_and(|(name, _)| !name.is_empty() && name.chars().all(|c| c.is_ascii_alphanumeric() || c == '_')) => { words.next(); }
            Some(&("time" | "command" | "env" | "nice" | "ionice" | "timeout")) => {
                words.next();
                while words.next_if(|word| word.starts_with('-') || word.trim_end_matches(['s', 'm', 'h']).parse::<f64>().is_ok()).is_some() {}
            }
            _ => break,
        }
    }
    let program = words.next().unwrap_or_default();
    let name = program.rsplit('/').next().unwrap_or(program);
    let rest: Vec<&str> = words.collect();
    if rest.iter().any(|word| matches!(*word, "--help" | "-h" | "--version" | "-V" | "--list" | "--nocapture" | "--no-capture" | "--show-output" | "--message-format=json" | "--dry-run" | "-s")) {
        return Does::Other;
    }
    // The first word that is no flag: `cargo +1.99 test`, `npm --silent run build`.
    let verb = rest.iter().find(|word| !word.starts_with(['-', '+'])).copied().unwrap_or("");
    let script = |word: &str| {
        let file = word.rsplit('/').next().unwrap_or(word);
        file.ends_with(".sh") && ["build", "check", "test", "ci", "lint", "compile"].iter().any(|start| file.to_ascii_lowercase().starts_with(start))
    };
    let builds = match name {
        "cargo" => matches!(verb, "build" | "b" | "test" | "t" | "check" | "c" | "clippy" | "doc" | "nextest"),
        "gradlew" | "gradle" | "mvn" | "mvnw" => !matches!(verb, "" | "tasks" | "dependencies" | "properties" | "projects" | "help"),
        "npm" | "pnpm" | "yarn" | "bun" => ["test", "t", "build", "lint", "check", "typecheck"].iter().any(|what| verb == *what || verb == "run" && rest.iter().skip_while(|word| **word != "run").nth(1) == Some(what)) || matches!(verb, "ci" | "install"),
        "npx" | "bunx" => matches!(verb, "tsc" | "vitest" | "jest" | "eslint" | "svelte-check"),
        "make" | "ninja" | "tsc" | "pytest" | "vitest" | "jest" | "ctest" | "RunUBT.sh" | "Build.sh" => true,
        "cmake" => rest.contains(&"--build"),
        "go" | "dotnet" => matches!(verb, "build" | "test" | "vet"),
        "python" | "python3" => rest.first() == Some(&"-m") && matches!(rest.get(1), Some(&("pytest" | "unittest"))),
        "bash" | "sh" => script(verb),
        "cd" | "export" | "set" | "mkdir" | "true" | "unset" | "echo" | "sleep" => return Does::Quiet,
        _ => script(program),
    };
    if builds { Does::Builds } else { Does::Other }
}

/// Whether everything `line` prints is a build's or a test run's.
pub fn builds(line: &str) -> bool {
    if ["trap ", "exec ", "RELAY_"].iter().any(|word| line.contains(word)) {
        return false;
    }
    let Some(commands) = commands(line) else { return false };
    let mut any = false;
    for command in &commands {
        match does(command) {
            Does::Builds => any = true,
            Does::Quiet => {}
            Does::Other => return false,
        }
    }
    any
}

/// `line` with its output kept in a file and told by `relay log` when its shell ends, however it
/// ends: `exit`, `set -e`, a build past Claude Code's limit that goes on in the background. The
/// shell stays the agent's own, so a `cd` in it lasts, and it ends as it would have. Without a
/// place for the file, or a `relay` that answers, the output is told as it was.
///
/// The first line says where the log is: a build that is still going can be followed there.
pub fn shortened(line: &str, relay: &str) -> String {
    let relay = format!("'{}'", relay.replace('\'', r"'\''"));
    format!(
        "if RELAY_L=$(mktemp \"${{TMPDIR:-/tmp}}/build-log-XXXXXX\" 2>/dev/null); then echo \"Log: $RELAY_L\"; exec 8>&1 9>&2 >\"$RELAY_L\" 2>&1; \
         trap 'RELAY_C=$?; exec >&8 2>&9; {} log --ended \"$RELAY_C\" \"$RELAY_L\" || tail -c 8000 \"$RELAY_L\"; exit \"$RELAY_C\"' EXIT; fi\n{line}",
        relay.replace('\'', r"'\''"),
    )
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_line_that_only_builds_is_known() {
        for line in [
            "cargo test", "cargo +1.99 test --locked -p relay-core 2>&1", "cd apps/relay-android && ./gradlew :core:test :app:lintRelease",
            "RUST_BACKTRACE=1 cargo test -p a -- name", "timeout 600 cargo clippy --all-targets -- -D warnings", "npm run build", "pnpm test",
            "cargo build; echo \"exit: $?\"", "bash Tools/build.sh && bash Tools/check.sh", "python3 -m pytest tests", "cargo check 2>/dev/null", "make -j8",
            "cargo test \\\n  -p relay-core", "# the tests\ncargo test",
        ] {
            assert!(builds(line), "{line}");
        }
        for line in [
            "git status && cargo build", "cargo test | tail -40", "cargo test > out.txt 2>&1", "cargo test -- --nocapture", "cargo test -- --list", "cargo run",
            "cargo build &", "for i in 1 2; do cargo test; done", "echo cargo test", "cargo --version", "grep -rn 'cargo test' .", "x=$(cargo test)", "cat build.log",
            "relay turn -- cargo build", "cargo fmt", "cargo metadata", "trap 'x' EXIT; cargo test", "cargo test <<'E'\nE", "",
        ] {
            assert!(!builds(line), "{line}");
        }
    }

    /// In a real shell, with a `relay` that says what it was given.
    #[test]
    fn the_shell_ends_as_it_would_have_and_the_log_is_told() {
        let dir = tempfile::tempdir().unwrap();
        let relay = dir.path().join("it's relay");
        std::fs::write(&relay, "#!/bin/sh\necho \"told $1 $2 $3 $(wc -l < \"$4\")\"\n").unwrap();
        use std::os::unix::fs::PermissionsExt;
        std::fs::set_permissions(&relay, std::fs::Permissions::from_mode(0o755)).unwrap();
        let run = |line: &str, relay: &str, tmp: &std::path::Path| {
            // As Claude Code runs it: the line in an `eval`, then where the shell was left.
            let quoted = shortened(line, relay).replace('\'', r"'\''");
            let out = std::process::Command::new("bash").args(["-c", &format!("eval '{quoted}' && pwd > '{}/cwd'", dir.path().display())]).env("TMPDIR", tmp).current_dir(dir.path()).output().unwrap();
            (out.status.code(), String::from_utf8(out.stdout).unwrap() + &String::from_utf8(out.stderr).unwrap())
        };
        let relay = relay.to_str().unwrap();
        let (code, said) = run("printf 'a\\nb\\n'; echo c >&2; exit 3", relay, dir.path());
        assert_eq!(code, Some(3));
        assert!(said.starts_with("Log: ") && said.ends_with("told log --ended 3 3\n"), "{said}");
        let (code, said) = run("false", relay, dir.path());
        assert_eq!((code, said.lines().last()), (Some(1), Some("told log --ended 1 0")));
        std::fs::create_dir(dir.path().join("sub")).unwrap();
        let (code, said) = run("cd sub && echo in", relay, dir.path());
        assert_eq!((code, said.lines().last()), (Some(0), Some("told log --ended 0 1")));
        assert!(std::fs::read_to_string(dir.path().join("cwd")).unwrap().trim().ends_with("/sub"), "a cd lasts");
        // No relay, no temporary folder: the output as it is.
        let (code, said) = run("echo why; exit 4", "/nowhere/relay", dir.path());
        assert_eq!(code, Some(4));
        assert!(said.contains("why\n"), "{said}");
        let (code, said) = run("echo why; exit 5", relay, std::path::Path::new("/nowhere"));
        assert_eq!((code, said.as_str()), (Some(5), "why\n"));
    }
}

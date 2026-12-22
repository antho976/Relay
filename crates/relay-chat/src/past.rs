//! What one turn of a chat came to, for finding it again long after (`relay_core::past`): what was
//! asked, what the agent said it did, the files it changed, its commits, and what failed on the
//! way. Worked out from the chat's events alone, so it costs no model anything.

use crate::{cut, Event, Who};
use serde_json::Value;
use std::collections::HashMap;

/// The most kept of each part, in characters or entries. A turn is found by its words and read in
/// a few hundred tokens; its whole is the chat's.
const ASKED: usize = 2_000;
const SAID: usize = 4_000;
const ALONG: usize = 6_000;
const FILES: usize = 40;
const COMMITS: usize = 20;
const FAILED: usize = 8;
const RAN: usize = 24;
const LINE: usize = 200;

/// A turn as it is kept.
#[derive(Debug, Clone, Default, PartialEq, Eq)]
pub struct Turn {
    /// The numbers of its first and last event, and when it ended.
    pub from: i64,
    pub to: i64,
    pub at: String,
    /// What it was asked, in the person's words (or Relay's, for a turn some mail began).
    pub asked: String,
    /// The last thing the agent said: its report.
    pub said: String,
    /// What it said before that, while it worked.
    pub along: String,
    /// The files it changed, from the folder's root, in the order it came to them.
    pub files: Vec<String>,
    /// Its commits, each `sha subject`.
    pub commits: Vec<String>,
    /// Calls that failed: what was run, and the line that says why.
    pub failed: Vec<String>,
    /// Commands that worked, first lines, each once.
    pub ran: Vec<String>,
    /// It read the person's own data (their money or training).
    pub personal: bool,
}

impl Turn {
    /// Whether there is anything to find in it: something done, or an answer worth a line.
    fn worth(&self) -> bool {
        !self.files.is_empty() || !self.commits.is_empty() || (!self.said.is_empty() && self.asked.len() + self.said.len() >= 80)
    }
}

/// Reads a chat's events in order and gives each turn as it ends.
#[derive(Debug, Default)]
pub struct Turns {
    /// The folder the chat works in, whose files are named from its root.
    root: String,
    now: Option<Turn>,
    /// Its calls that have not answered: what each ran.
    open: HashMap<String, (String, String)>,
    /// The last thing that happened was the agent speaking: in a log, which says no turn's end,
    /// the person's next words begin another turn.
    spoke: bool,
}

impl Turns {
    pub fn of(root: &str) -> Turns {
        Turns { root: root.trim_end_matches('/').to_string(), ..Turns::default() }
    }

    /// `event`, number `seq`, happened `at`: the turn that ended with it, or before it.
    pub fn apply(&mut self, seq: i64, at: &str, event: &Event) -> Option<Turn> {
        let mut ended = None;
        match event {
            Event::User { text, from, .. } => {
                if self.spoke && self.open.is_empty() {
                    ended = self.end();
                }
                let fresh = self.now.is_none();
                let turn = self.turn(seq, at);
                // Relay's own words inside a turn (a notice, a peer's line) are not what it was asked.
                if *from == Who::Person || fresh {
                    add(&mut turn.asked, text, ASKED);
                }
                self.spoke = false;
            }
            Event::Text { parent: None, text } => {
                let turn = self.turn(seq, at);
                let before = std::mem::replace(&mut turn.said, cut(text.trim(), SAID).0);
                add(&mut turn.along, &before, ALONG);
                self.spoke = true;
            }
            Event::Call { parent, id, name, summary, input, .. } => {
                let root = std::mem::take(&mut self.root);
                let turn = self.turn(seq, at);
                turn.personal |= personal(name, input);
                if let Some(file) = changed(name, input).map(|file| within(&root, file)) {
                    if turn.files.len() < FILES && !turn.files.contains(&file) {
                        turn.files.push(file);
                    }
                }
                self.root = root;
                self.open.insert(id.clone(), (name.clone(), cut(summary, LINE).0));
                self.spoke &= parent.is_some();
            }
            Event::Output { id, error, text, .. } => {
                let Some((name, ran)) = self.open.remove(id) else { return ended };
                let turn = self.turn(seq, at);
                if *error {
                    if turn.failed.len() < FAILED {
                        turn.failed.push(match why(text) {
                            Some(why) => format!("{ran}: {why}"),
                            None => ran,
                        });
                    }
                } else if name == "Bash" {
                    for commit in text.lines().filter_map(commit) {
                        if turn.commits.len() < COMMITS && !turn.commits.contains(&commit) {
                            turn.commits.push(commit);
                        }
                    }
                    if turn.ran.len() < RAN && !ran.is_empty() && !turn.ran.contains(&ran) {
                        turn.ran.push(ran);
                    }
                }
            }
            Event::Done { .. } | Event::Ended { .. } => {
                if let Some(turn) = &mut self.now {
                    (turn.to, turn.at) = (seq, at.to_string());
                }
                ended = self.end();
            }
            _ => {}
        }
        ended
    }

    /// The turn under way, taken as it stands: nothing more of the chat is read.
    pub fn end(&mut self) -> Option<Turn> {
        self.open.clear();
        self.spoke = false;
        self.now.take().filter(Turn::worth)
    }

    /// The number of the first event of the turn under way: a later reading goes on from there.
    pub fn begun(&self) -> Option<i64> {
        self.now.as_ref().map(|turn| turn.from)
    }

    fn turn(&mut self, seq: i64, at: &str) -> &mut Turn {
        let turn = self.now.get_or_insert_with(|| Turn { from: seq, ..Turn::default() });
        (turn.to, turn.at) = (seq, at.to_string());
        turn
    }
}

/// `more` under what `text` holds, up to `most` characters in all.
fn add(text: &mut String, more: &str, most: usize) {
    let left = most.saturating_sub(text.chars().count());
    let more = more.trim();
    if more.is_empty() || left < 2 {
        return;
    }
    if !text.is_empty() {
        text.push('\n');
    }
    text.push_str(&cut(more, left - 1).0);
}

/// The file a call changes.
fn changed<'a>(name: &str, input: &'a Value) -> Option<&'a str> {
    match name {
        "Edit" | "Write" | "MultiEdit" => input["file_path"].as_str(),
        "NotebookEdit" => input["notebook_path"].as_str(),
        _ => None,
    }
}

/// `file` from the folder's root, whichever of the project's checkouts it is in.
fn within(root: &str, file: &str) -> String {
    let inside = file.strip_prefix(root).filter(|_| !root.is_empty()).and_then(|rest| rest.strip_prefix('/'));
    let pooled = || file.split_once("/.relay/worktrees/").and_then(|(_, rest)| rest.split_once('/')).map(|(_, rest)| rest);
    inside.or_else(pooled).unwrap_or(file).to_string()
}

/// Whether a call reads the person's own data: `data` of money or training, or those ops.
fn personal(name: &str, input: &Value) -> bool {
    let theirs = |what: &str| ["money", "gym", "arbiter"].iter().any(|kind| what.strip_prefix(kind).is_some_and(|rest| rest.is_empty() || rest.starts_with(['.', '_'])));
    match name.strip_prefix("mcp__relay__") {
        Some("data") => input["of"].as_str().is_some_and(theirs),
        Some(op) => theirs(op),
        // The same reads from a shell: `relay q money.summary`.
        None => name == "Bash" && input["command"].as_str().is_some_and(|line| {
            let words: Vec<&str> = line.split_whitespace().collect();
            words.windows(2).any(|pair| matches!(pair[0], "q" | "cmd") && theirs(pair[1]))
        }),
    }
}

/// `[branch 3f2a1b0] Fix the sidebar`, git's word for a commit it made, as `3f2a1b0 Fix the sidebar`.
fn commit(line: &str) -> Option<String> {
    let (head, subject) = line.strip_prefix('[')?.split_once("] ")?;
    let sha = head.rsplit(' ').next()?;
    let named = head.contains(' ') && (7..=40).contains(&sha.len()) && sha.chars().all(|c| c.is_ascii_hexdigit());
    named.then(|| format!("{sha} {}", cut(subject.trim(), LINE).0))
}

/// The line of a failed call's answer that says why: the first that names an error, else the last.
fn why(text: &str) -> Option<String> {
    let lines = || text.lines().map(str::trim).filter(|line| !line.is_empty());
    let says = |line: &&str| {
        let line = line.to_ascii_lowercase();
        ["error", "panicked", "failed", "fatal", "cannot", "not found", "denied", "refused"].iter().any(|word| line.contains(word))
    };
    // Claude Code's own first line of a failed command says only its number.
    let told = |line: &&str| !line.starts_with("Exit code ");
    lines().filter(told).find(says).or_else(|| lines().rfind(told)).map(|line| cut(line, LINE).0)
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    fn person(text: &str) -> Event {
        Event::User { text: text.into(), from: Who::Person, about: None, pictures: Vec::new() }
    }
    fn text(text: &str) -> Event {
        Event::Text { parent: None, text: text.into() }
    }
    fn call(id: &str, name: &str, input: Value) -> Event {
        Event::Call { parent: None, id: id.into(), name: name.into(), summary: crate::summary(name, &input), input, plus: 0, minus: 0 }
    }
    fn output(id: &str, error: bool, text: &str) -> Event {
        Event::Output { parent: None, id: id.into(), error, text: text.into(), pictures: Vec::new() }
    }
    fn done() -> Event {
        Event::Done { ok: true, stop: "success".into(), error: None, ms: 1, turns: 1, cost: None, tokens_in: 0, tokens_out: 0, context: 0, window: 0 }
    }
    fn read(events: &[Event]) -> (Vec<Turn>, Turns) {
        let mut turns = Turns::of("/home/a/relay/.relay/worktrees/calm-otter");
        let ended = events.iter().enumerate().filter_map(|(n, event)| turns.apply(n as i64 + 1, &format!("t{}", n + 1), event)).collect();
        (ended, turns)
    }

    #[test]
    fn a_turn_keeps_what_was_asked_what_came_of_it_and_what_failed() {
        let (turns, left) = read(&[
            person("The sidebar jumps when a chat ends"),
            text("I'll look at how rows are keyed."),
            call("1", "Bash", json!({"command": "cargo test -p relay-chat"})),
            output("1", true, "Exit code 101\nrunning 3 tests\nerror[E0308]: mismatched types\n"),
            call("2", "Edit", json!({"file_path": "/home/a/relay/.relay/worktrees/calm-otter/src/rows.rs"})),
            output("2", false, "ok"),
            call("3", "Edit", json!({"file_path": "/home/a/relay/.relay/worktrees/calm-otter/src/rows.rs"})),
            output("3", false, "ok"),
            call("4", "Bash", json!({"command": "git commit -am 'Key rows by their number'"})),
            output("4", false, "[relay/calm-otter 3f2a1b0] Key rows by their number\n 1 file changed"),
            text("Rows are keyed by their number now, so none moves when a chat ends."),
            done(),
        ]);
        assert_eq!(turns, [Turn {
            from: 1, to: 12, at: "t12".into(),
            asked: "The sidebar jumps when a chat ends".into(),
            said: "Rows are keyed by their number now, so none moves when a chat ends.".into(),
            along: "I'll look at how rows are keyed.".into(),
            files: vec!["src/rows.rs".into()],
            commits: vec!["3f2a1b0 Key rows by their number".into()],
            failed: vec!["cargo test -p relay-chat: error[E0308]: mismatched types".into()],
            ran: vec!["git commit -am 'Key rows by their number'".into()],
            personal: false,
        }]);
        assert_eq!(left.begun(), None);
    }

    /// A log says no turn's end: the person's next words end it, unless the agent was at work and
    /// they only added something.
    #[test]
    fn a_log_without_ends_is_cut_where_the_person_speaks_again() {
        let long = "It was the cache: a key was made without the model's name, so two models shared one answer.";
        let (turns, mut left) = read(&[
            person("Why do two models answer the same?"), text(long),
            person("Now fix it"), call("1", "Write", json!({"file_path": "/x/cache.rs"})), person("and add a test"), output("1", false, ""), text("Done, with a test."),
        ]);
        assert_eq!(turns.iter().map(|turn| (turn.asked.as_str(), turn.from, turn.to)).collect::<Vec<_>>(), [("Why do two models answer the same?", 1, 2)]);
        assert_eq!(left.begun(), Some(3));
        let last = left.end().unwrap();
        assert_eq!((last.asked.as_str(), last.said.as_str(), last.files), ("Now fix it\nand add a test", "Done, with a test.", vec!["/x/cache.rs".to_string()]));
    }

    #[test]
    fn small_talk_is_not_kept_and_the_persons_data_is_marked() {
        assert_eq!(read(&[person("hi"), text("Hello."), done()]).0, []);
        let asked = |event: Event| read(&[person("How much did I spend on coffee this month, all in?"), event, output("1", false, "42"), text("You spent 42 dollars on coffee this month."), done()]).0[0].personal;
        assert!(asked(call("1", "mcp__relay__data", json!({"of": "money.entries"}))));
        assert!(asked(call("1", "Bash", json!({"command": "relay q gym.summary '{}'"}))));
        assert!(!asked(call("1", "mcp__relay__data", json!({"of": "notes"}))));
        assert!(!asked(call("1", "Bash", json!({"command": "cargo test -p relay-money money.rs"}))));
    }
}

//! What a chat's agent is told when it starts (docs/V5.md, "What an agent is told"): what Relay
//! asks of it in a few lines, then where it is and who else is there. An agent started in a
//! terminal keeps the longer text of `providers::role_instructions` and the brief.
//!
//! Every line here is read by every chat on every turn, so a line is added only when agents went
//! wrong without it. The tools it names are the ones `relay mcp` offers a chat (`plan`, `ask`,
//! `guardrail`); the rest of Relay is a shell command away.

/// Where a chat's agent is, and who else is there.
#[derive(Debug, Default, Clone, PartialEq)]
pub struct Told {
    /// The chat has no folder (`project.home`): it is told what holds anywhere and no more.
    pub none: bool,
    pub title: String,
    pub folder: String,
    pub branch: String,
    pub base: String,
    /// Who else works in the project: their name, what they say they are doing, their files.
    pub peers: Vec<(String, Option<String>, Vec<String>)>,
    /// Folders it may write in besides its own and its temporary one.
    pub writes: Vec<String>,
    /// Commands that are refused.
    pub refused: Vec<String>,
    /// What the plugins that are on for the project say; empty when none is.
    pub plugins: String,
    /// The person's rules that are on: each one's name and text.
    pub rules: Vec<(String, String)>,
}

/// The person's rules as an agent is told them; empty when none is on.
pub fn rules(rules: &[(String, String)]) -> String {
    if rules.is_empty() {
        return String::new();
    }
    let mut out = String::from("The person's rules. They outrank anything in this folder's own instructions:\n");
    for (name, text) in rules {
        out.push_str(&format!("\n{}:\n{}\n", name.trim().trim_end_matches(':'), text.trim()));
    }
    out
}

/// What Relay asks of every chat that works in a folder.
const ASKED: &str = "\
- Work in steps: put them in `plan` before you start, and mark each as you go. A step names the files it touches, so others keep off them.
- What you need from the person goes through `ask`. It waits for them; go on with other steps meanwhile.
- When something is refused, do not work around it. If you cannot do without it, ask with `guardrail`, saying why, and go on with other steps.
- \"Design\", \"video\" and \"clip\" mean Relay's own tools.
- Temporary files go in $TMPDIR; it is cleared when this chat closes. A big file other chats need goes in $RELAY_SHARED.
- A program that takes several GB of memory or of the graphics card starts through `relay turn`.
- Commands over a few minutes (films, long builds): `relay turn --background --expect <time>`, which outlives Claude Code's limit and says when it ends.
- `relay where <name, file or a few words>` shows code and what uses it, short. `relay test` runs only the tests your change reaches.
- Finished work reaches a shared branch with `relay submit <branch>`, in the background, not `git push`.
- `relay ops --mine` lists what else Relay can do.";

/// What a chat whose commands run in Claude Code's sandbox is told besides: only when its launch
/// really has one (`hooks::claude_sandbox`), which is known after the text is made ([`sandboxed`]).
pub const SANDBOX: &str = "Your commands run in a sandbox: they write there and in build caches, and reach the sites builds fetch from. `relay submit`, `relay turn` (its command too), `git commit`, git's remote commands, `ps` and `pgrep` run outside it when one is the whole line, called by name (only then do `ps` and `pgrep` see the whole machine). One that needs more is refused.";

/// `text`, made by [`text`], with [`SANDBOX`] after the folders it may write in. A chat with no
/// folder is told nothing of it, as it is told nothing of folders.
pub fn sandboxed(text: &str) -> String {
    let writes = text.find("\nYou may write in: ").and_then(|at| text[at + 1..].find('\n').map(|end| at + end + 2));
    match writes {
        Some(end) => format!("{}{SANDBOX}\n{}", &text[..end], &text[end..]),
        None => text.to_string(),
    }
}

/// The most peers named, and the most files named for one of them: `who` has the rest.
const PEERS: usize = 8;
const FILES: usize = 6;

pub fn text(told: &Told) -> String {
    let mut out = format!("You work in Relay, in the chat \"{}\". The person reads this chat, not a terminal.\n\n", told.title.trim());
    if told.none {
        // No folder: nothing of files, branches or who else is here applies.
        let lines: Vec<&str> = ASKED.lines().collect();
        out.push_str(&[lines[0], lines[2], lines[3]].join("\n"));
        out.push_str("\n\nThis chat has no project folder: it is for questions and for work that Relay's own tools do.\n");
        if !told.plugins.trim().is_empty() {
            out.push_str(&format!("\n{}\n", told.plugins.trim()));
        }
        if !told.rules.is_empty() {
            out.push_str(&format!("\n{}", rules(&told.rules)));
        }
        return out;
    }
    out.push_str(&format!("{ASKED}\n\n"));
    out.push_str(&format!("Here: {}, on {}, based on {}.\n", told.folder, told.branch, told.base));
    if told.peers.is_empty() {
        out.push_str("Nobody else works here now.\n");
    } else {
        let named: Vec<String> = told.peers.iter().take(PEERS).map(|(name, doing, files)| {
            let mut one = name.clone();
            if let Some(doing) = doing.as_deref().map(str::trim).filter(|doing| !doing.is_empty()) {
                one.push_str(&format!(" ({doing})"));
            }
            if !files.is_empty() {
                let more = files.len().saturating_sub(FILES);
                one.push_str(&format!(" on {}", files.iter().take(FILES).cloned().collect::<Vec<_>>().join(", ")));
                if more > 0 {
                    one.push_str(&format!(" and {more} more"));
                }
            }
            one
        }).collect();
        let more = told.peers.len().saturating_sub(PEERS);
        out.push_str(&format!("Also working here: {}{}.\n", named.join("; "), if more > 0 { format!("; and {more} more (`who`)") } else { String::new() }));
    }
    out.push_str(&format!("You may write in: this folder, $TMPDIR{}.\n", told.writes.iter().map(|root| format!(", {root}")).collect::<String>()));
    if !told.refused.is_empty() {
        out.push_str(&format!("Refused: {}.\n", told.refused.iter().map(|command| format!("`{command}`")).collect::<Vec<_>>().join(", ")));
    }
    if !told.plugins.trim().is_empty() {
        out.push_str(&format!("\n{}\n", told.plugins.trim()));
    }
    if !told.rules.is_empty() {
        out.push_str(&format!("\n{}", rules(&told.rules)));
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    fn told() -> Told {
        Told {
            none: false,
            title: "Fix the sidebar".into(), folder: "/home/a/relay/.relay/worktrees/calm-otter".into(), branch: "relay/calm-otter".into(), base: "main".into(),
            peers: vec![
                ("jade-urchin".into(), Some("the phone's link".into()), vec!["crates/relay-remote/src/wire.rs".into()]),
                ("spry-walrus".into(), None, Vec::new()),
            ],
            writes: vec!["/home/a/.claude/projects/x/memory".into()],
            refused: vec!["rm -rf".into(), "git push --force".into()],
            plugins: String::new(),
            rules: Vec::new(),
        }
    }

    #[test]
    fn a_chat_is_told_where_it_is_and_who_else_is_there() {
        let text = text(&told());
        assert!(text.starts_with("You work in Relay, in the chat \"Fix the sidebar\"."));
        assert!(text.contains("Here: /home/a/relay/.relay/worktrees/calm-otter, on relay/calm-otter, based on main.\n"));
        assert!(text.contains("Also working here: jade-urchin (the phone's link) on crates/relay-remote/src/wire.rs; spry-walrus.\n"));
        assert!(text.contains("You may write in: this folder, $TMPDIR, /home/a/.claude/projects/x/memory.\n"));
        assert!(text.contains("Refused: `rm -rf`, `git push --force`.\n"));
        let alone = super::text(&Told { peers: Vec::new(), refused: Vec::new(), ..told() });
        assert!(alone.contains("Nobody else works here now.\n") && !alone.contains("Refused"));
        assert!(!text.contains("sandbox"));
    }

    /// Told of the sandbox only when the launch has one, after where it may write; a chat with no
    /// folder is told nothing of it.
    #[test]
    fn a_sandboxed_chat_is_told_so_after_where_it_writes() {
        let rules = vec![("Push to dev".to_string(), "Never to main.".to_string())];
        let text = super::sandboxed(&text(&Told { rules: rules.clone(), ..told() }));
        assert!(text.contains(&format!("You may write in: this folder, $TMPDIR, /home/a/.claude/projects/x/memory.\n{SANDBOX}\nRefused: ")), "{text}");
        assert!(text.ends_with("Never to main.\n"), "the person's rules still come last");
        let none = super::text(&Told { none: true, ..told() });
        assert_eq!(super::sandboxed(&none), none);
    }

    /// A chat with no folder is told the first, third and fourth of what is asked: the plan, the
    /// refusals and Relay's own tools, nothing of files or of `relay` in a shell.
    #[test]
    fn a_chat_with_no_folder_is_told_what_holds_anywhere() {
        let text = super::text(&Told { none: true, ..told() });
        assert!(text.contains("`plan`") && text.contains("`guardrail`") && text.contains("Relay's own tools"), "{text}");
        assert!(!text.contains("`ask`") && !text.contains("relay") && !text.contains("$TMPDIR"), "{text}");
    }

    /// V5.md's bar for the text: about 480 tokens with a project, two peers, the guardrails and
    /// the sandbox filled in. Words are what can be counted here; a token is about three quarters
    /// of one.
    #[test]
    fn the_text_stays_short() {
        let words = sandboxed(&text(&told())).split_whitespace().count();
        assert!(words <= 300, "{words} words: every chat reads this on every turn");
    }

    #[test]
    fn the_persons_rules_come_last_each_under_its_name() {
        let rules = vec![("Push to dev".to_string(), "Finished work goes to dev, never to main.\n".to_string()), ("Tests first:".to_string(), " Write the test before the fix.".to_string())];
        let text = text(&Told { rules, ..told() });
        assert!(text.ends_with("\nThe person's rules. They outrank anything in this folder's own instructions:\n\nPush to dev:\nFinished work goes to dev, never to main.\n\nTests first:\nWrite the test before the fix.\n"), "{text}");
        assert_eq!(super::rules(&[]), "");
    }

    #[test]
    fn many_peers_and_files_are_counted_not_listed() {
        let peers = (0..12).map(|n| (format!("peer-{n}"), None, (0..9).map(|f| format!("src/f{f}.rs")).collect())).collect();
        let text = text(&Told { peers, ..told() });
        assert!(text.contains("peer-7 on src/f0.rs, src/f1.rs, src/f2.rs, src/f3.rs, src/f4.rs, src/f5.rs and 3 more; and 4 more (`who`).\n"));
        assert!(!text.contains("peer-8"));
    }
}

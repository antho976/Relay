//! What Relay tells an agent names only commands and ops that are there. A chat in a game
//! project was told, by its brief and by a plugin's instructions, to report with
//! `session.done`, `session.intent` and `task.link_commit`, and to read `can_call` from
//! `session.bootstrap`: none of them a tool a chat has. These tests read every text Relay gives
//! an agent (a chat's launch text with every plugin on, a terminal's role instructions, the MCP
//! server's introductions, the plugins' instructions and skills) and fail on a name that is not
//! the CLI's or the bus's, and on an op a chat is told of that is not among its tools.

use clap::CommandFactory;
use relay_bus::registry::Registry;
use relay_bus::types::{Provider, Role};

/// What is between backticks.
fn spans(text: &str) -> impl Iterator<Item = &str> {
    text.split('`').skip(1).step_by(2)
}

fn op(name: &str) -> bool {
    Registry::global().get(name).is_some()
}

/// A dotted name of the bus's kind: `session.done`, `design.picture.search`.
fn dotted(word: &str) -> bool {
    word.contains('.') && word.split('.').all(|part| !part.is_empty() && part.chars().all(|c| c.is_ascii_lowercase() || c == '_'))
}

/// The CLI's commands and ops `text` names that it does not have: `relay x` or `$RELAY_BIN x`
/// with no subcommand `x`, `relay q x` with no op `x`, and an op with its payload (`x {…}`).
fn unknown(text: &str) -> Vec<String> {
    let commands: Vec<String> = crate::Cli::command().get_subcommands().map(|c| c.get_name().to_string()).collect();
    let mut bad = Vec::new();
    for span in spans(text) {
        let words: Vec<&str> = span.split_whitespace().collect();
        match words.as_slice() {
            ["relay" | "$RELAY_BIN" | "\"$RELAY_BIN\"", sub, rest @ ..] if !sub.starts_with(['-', '<']) => {
                if !commands.iter().any(|c| c == sub) {
                    bad.push(format!("`{span}`: the CLI has no `{sub}`"));
                } else if let ("q" | "cmd", [name, ..]) = (*sub, rest) {
                    if dotted(name) && !op(name) {
                        bad.push(format!("`{span}`: the bus has no op {name}"));
                    }
                }
            }
            [name, payload, ..] if dotted(name) && payload.starts_with('{') && !op(name) => bad.push(format!("`{span}`: the bus has no op {name}")),
            _ => {}
        }
    }
    bad
}

/// Ops `text` names that a chat cannot call as one of its tools. One written as a shell command
/// (`relay q session.get`) is a shell command away, and allowed.
fn not_a_chats(text: &str) -> Vec<String> {
    spans(text).filter_map(|span| span.split_whitespace().next())
        .filter(|name| op(name) && !crate::chat_tools::PLUGIN_OPS.iter().any(|pattern| relay_core::guardrail::op_matches(pattern, name)))
        .map(|name| format!("`{name}` is not a chat's tool"))
        .collect()
}

/// A chat's launch text with every bundled plugin on, in a sandbox.
fn chat_text() -> String {
    let plugins = relay_core::plugins::bundled().iter().map(|plugin| plugin.instructions()).collect::<Vec<_>>().join("\n\n");
    relay_core::told::sandboxed(&relay_core::told::text(&relay_core::told::Told {
        title: "Fix the sidebar".into(), folder: "/w".into(), branch: "relay/calm-otter".into(), base: "main".into(),
        peers: vec![("jade-urchin".into(), None, vec!["src/a.rs".into()])], refused: vec!["git push --force".into()], plugins,
        ..Default::default()
    }))
}

/// Every text Relay gives an agent, by where it comes from.
fn every_text() -> Vec<(String, String)> {
    let mut texts = vec![("a chat's launch text".to_string(), chat_text())];
    for role in [Role::Builder, Role::Reviewer, Role::Docs] {
        for provider in [Provider::Claude, Provider::Codex] {
            texts.push((format!("{role:?} on {provider:?}"), relay_core::providers::role_instructions(role, provider)));
        }
    }
    for (style, text) in crate::mcp::every_introduction() {
        texts.push((format!("the MCP server ({style})"), text.to_string()));
    }
    for plugin in relay_core::plugins::bundled() {
        for (path, bytes) in plugin.bundle.files {
            if let (true, Ok(text)) = (path.ends_with(".md"), std::str::from_utf8(bytes)) {
                texts.push((format!("plugins/{}/{path}", plugin.id()), text.to_string()));
            }
        }
    }
    texts
}

#[test]
fn what_agents_are_told_names_commands_and_ops_that_are_there() {
    let bad: Vec<String> = every_text().iter().flat_map(|(from, text)| unknown(text).into_iter().map(move |why| format!("{from}: {why}"))).collect();
    assert!(bad.is_empty(), "{}", bad.join("\n"));
}

#[test]
fn a_chat_is_told_only_of_ops_it_can_call() {
    let bad = not_a_chats(&chat_text());
    assert!(bad.is_empty(), "{}", bad.join("\n"));
}

/// The checks above find what they are for.
#[test]
fn the_checks_catch_a_name_that_is_gone() {
    assert_eq!(unknown("Run `relay claim src/a.rs`, then `$RELAY_BIN q session.finish`; `bus.wait_for {events: []}`.").len(), 3);
    assert!(unknown("`$RELAY_BIN submit dev`, `relay q session.bootstrap`, `bus.wait {events: [\"x\"]}`, `design.stale`").is_empty());
    assert_eq!(not_a_chats("Report with `session.done`; draw with `design.draw`; `$RELAY_BIN q session.get` in a shell; `design.stale`."),
        ["`session.done` is not a chat's tool"]);
}

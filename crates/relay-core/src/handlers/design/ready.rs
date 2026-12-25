//! What a chat's agent is handed with a message that asks for a drawing, so that its first act
//! can be the drawing (docs/perf/DESIGN-JOURNEY-2026-12-24.md).
//!
//! An agent asked to draw spent a round of the model loading the `design-canvas` skill, one more
//! reading the layers the person had picked, and at a chat's usual effort half a minute composing
//! the screen in thought, all before its first tag. The engine has the first two at hand and knows
//! which messages need them: the skill goes with the first such message of a conversation, the
//! picked layers' markup with every one, and the turn is run at low effort (`design.quick`), where
//! a model decides in the call, which the person watches.
//!
//! Which messages: those written on the canvas ([`About`]'s `design`), and those whose words ask
//! for a drawing ([`asks`]) in a project with the Design plugin on. A message that is about code is
//! left alone: at worst an agent looks up what it was not handed.

use super::newest;
use crate::engine::{IntoBus, Unlocked};
use relay_bus::error::BusError;
use relay_bus::ops::chat::About;
use relay_bus::ops::design::{ReadIn, ReadOut};
use relay_bus::types::Session;
use std::fmt::Write as _;

/// What goes with a message, and how its turn is run.
#[derive(Debug, Default, Clone, PartialEq)]
pub(crate) struct Ready {
    /// Relay's own words after the person's.
    pub(crate) told: Option<String>,
    /// They hold the skill: the agent is not handed it again.
    pub(crate) skill: bool,
    /// The turn runs at [`QUICK`] effort.
    pub(crate) quick: bool,
}

/// The effort of a turn that draws.
pub(crate) const QUICK: &str = "low";
/// The most markup of picked layers handed over, in bytes: about 4,000 tokens. More is read by
/// the agent, which can take it a part at a time.
const MARKUP: usize = 16 * 1024;
/// How many of the project's designs a message that picks none names.
const DESIGNS: usize = 6;

/// What `text` needs to be drawn at once. Nothing for a message that asks for no drawing, or
/// where Design is off; what cannot be read is left for the agent to read.
pub(crate) fn ready(ctx: &mut Unlocked, session: &Session, text: &str, about: Option<&About>) -> Ready {
    let picked = about.and_then(|about| about.design.as_ref());
    if picked.is_none() && !asks(text, true) {
        return Ready::default();
    }
    let on = ctx.read(|conn| Ok((
        crate::plugins::enabled_ids(conn, session.project_id).bus()?.iter().any(|id| id == "design"),
        quick(conn),
    )));
    let Ok((true, quick)) = on else { return Ready::default() };
    if picked.is_none() && !asks(text, false) && !crate::chat::drew_last(ctx.engine(), session.id) {
        return Ready::default();
    }
    let skill = (!crate::chat::knows_design(ctx.engine(), session.id)).then(skill).flatten();
    let known = skill.is_some();
    let mut told = String::new();
    if let Some(skill) = skill {
        let _ = write!(told, "this asks for a drawing. The design-canvas skill is here whole, so do not load it: its reference pages are in {}/design-canvas/.\n\n{skill}\n\n", crate::skills::TARGETS[0]);
    }
    let layers = match picked {
        Some(picked) => super::draw::read(ctx, ReadIn { design_id: picked.design_id, page: None, nodes: Some(picked.nodes.clone()) }).ok().and_then(|read| layers(&read, &picked.nodes)),
        None => ctx.read(|conn| designs(conn, session)).ok().flatten(),
    };
    match (&layers, picked) {
        (Some(layers), _) => told.push_str(layers),
        (None, Some(_)) => told.push_str("Read the layers with design.read first."),
        (None, None) => {}
    }
    let told = told.trim_end().to_string();
    // A person who asks for thought gets it.
    Ready { told: (!told.is_empty()).then_some(told), skill: known, quick: quick && !wants_thought(text) }
}

/// `design.quick`: whether a turn that draws runs at [`QUICK`] effort. On unless switched off.
fn quick(conn: &rusqlite::Connection) -> bool {
    conn.prepare_cached("SELECT value FROM settings WHERE path = 'design.quick'")
        .and_then(|mut stmt| stmt.query_row([], |r| r.get::<_, String>(0)))
        .map_or(true, |value| value != "false")
}

/// The design-canvas skill without its front matter.
fn skill() -> Option<&'static str> {
    let whole = crate::plugins::get("design")?.file("skills/design-canvas/SKILL.md")?;
    let body = whole.strip_prefix("---\n").and_then(|rest| rest.split_once("\n---\n")).map_or(whole, |(_, body)| body);
    Some(body.trim())
}

/// The picked layers as `design.read` gives them, with the names a change may use. `None` when
/// they are too much to hand over.
fn layers(read: &ReadOut, nodes: &[String]) -> Option<String> {
    if read.markup.trim().is_empty() || read.markup.len() > MARKUP {
        return None;
    }
    let mut out = format!(
        "The picked {} of design {} as it stands (rev {}), so design.read is not needed: change {} in one design.draw, by id.\n\n{}",
        if nodes.len() == 1 { "layer" } else { "layers" }, read.design_id, read.rev, if nodes.len() == 1 { "it" } else { "them" }, read.markup.trim_end(),
    );
    if !read.colors.is_empty() {
        let named: Vec<String> = read.colors.iter().map(|(name, color)| format!("{name}={color}")).collect();
        let _ = write!(out, "\n\nIts colours: {}.", named.join(" "));
    }
    if !read.styles.is_empty() {
        let named: Vec<&str> = read.styles.keys().map(String::as_str).collect();
        let _ = write!(out, "\nIts text styles: {}.", named.join(" "));
    }
    Some(out)
}

/// The project's newest designs, the chat's own first and with its artboards: which one a message
/// that names none is about.
fn designs(conn: &rusqlite::Connection, session: &Session) -> Result<Option<String>, BusError> {
    let found = newest(conn, session.project_id, &session.name, DESIGNS)?;
    if found.is_empty() {
        return Ok(Some("The project has no design yet: draw with no design_id.".into()));
    }
    let mut out = String::from("The project's designs, newest first, so design.list is not needed; a new one is drawn with no design_id:");
    for design in &found {
        let _ = write!(out, "\n- {} \"{}\"", design.id, design.title);
        if design.session.as_deref() != Some(session.name.as_str()) {
            continue;
        }
        let boards: Vec<(String, String)> = conn.prepare_cached(
            "SELECT n.node_id, n.body FROM design_nodes n JOIN design_nodes p ON p.design_id = n.design_id AND p.node_id = n.parent_id AND p.kind = 'page'
             WHERE n.design_id = ?1 AND n.kind = 'frame' ORDER BY p.ord, n.ord LIMIT 12").bus()?
            .query_map([design.id], |r| Ok((r.get(0)?, r.get(1)?))).bus()?.collect::<rusqlite::Result<_>>().bus()?;
        let boards: Vec<String> = boards.into_iter().map(|(id, body)| {
            let name = serde_json::from_str::<serde_json::Value>(&body).ok().and_then(|node| node["name"].as_str().map(|name| relay_chat::cut(name, 60).0));
            name.map_or(id.clone(), |name| format!("{id} \"{name}\""))
        }).collect();
        let _ = write!(out, ", this chat's: {}", boards.join(", "));
    }
    Ok(Some(out))
}

/// Words that ask for a drawing whatever they are said of.
const DRAWS: &[&str] = &["draw", "sketch", "mockup", "mockups", "mock", "wireframe", "wireframes", "artboard", "redraw"];
/// Words that ask for one when what follows is something seen.
const DESIGNS_IT: &[&str] = &["design", "redesign"];
/// What is seen: what `design` may be followed by.
const SEEN: &[&str] = &[
    "screen", "screens", "page", "pages", "ui", "app", "dashboard", "login", "signup", "onboarding", "modal", "dialog", "sheet", "card", "cards", "button", "buttons", "logo", "icon", "icons",
    "flow", "flows", "diagram", "layout", "window", "home", "menu", "sidebar", "navbar", "header", "footer", "form", "poster", "banner", "landing", "hud", "inventory", "settings", "profile",
    "table", "chart", "list", "toolbar", "tab", "tabs", "panel", "website", "site", "interface", "badge", "avatar", "splash", "checkout", "cart", "player", "widget",
];
/// How a change to what was just drawn begins.
const CHANGES: &[&str] = &["make", "change", "move", "add", "remove", "delete", "use", "try", "give", "put", "swap", "center", "centre", "align", "resize", "rename", "turn", "round", "darken", "lighten", "recolor", "recolour", "more", "less", "bigger", "smaller"];
/// Words of work on code: a message with one is left to the agent's own pace.
const CODE: &[&str] = &[
    "code", "implement", "build", "compile", "test", "tests", "bug", "bugs", "fix", "function", "api", "endpoint", "database", "schema", "refactor", "commit", "push", "merge", "branch", "pr", "rust", "kotlin",
    "css", "html", "react", "repo", "file", "files", "script", "plugin", "faster", "speed", "performance", "optimize", "optimise", "algorithm", "architecture", "crate", "module", "server", "engine", "query",
    "review", "explain", "why", "how", "what", "tool", "tools",
];
/// Those that are code whatever is drawn: "draw the file browser" is a drawing, "draw it in code" is not.
const SURELY_CODE: &[&str] = &["code", "implement", "compile", "refactor", "commit", "push", "merge", "function", "crate"];
/// What may stand before the asking word.
const LEAD: &[&str] = &["please", "can", "could", "would", "you", "hey", "hi", "ok", "okay", "so", "now", "also", "then", "and", "i", "want", "need", "to", "let's", "lets", "just", "quickly", "go", "ahead", "me", "us", "a", "an", "the", "new", "quick", "rough", "another"];

/// Whether `text` asks for a drawing. `after` also takes a short change to something, which is one
/// only where the chat's last turn drew.
pub(crate) fn asks(text: &str, after: bool) -> bool {
    let lower = text.to_lowercase();
    if lower.contains("[relay design]") {
        return true;
    }
    let words: Vec<&str> = lower.split(|c: char| !(c.is_alphanumeric() || c == '\'')).filter(|word| !word.is_empty()).collect();
    let Some(at) = words.iter().position(|word| !LEAD.contains(word)) else { return false };
    let first = words[at];
    // "Draw me a…", "a mockup of…", "mock up a…".
    if DRAWS.contains(&first) && !words.iter().any(|word| SURELY_CODE.contains(word)) {
        // "Draw a conclusion", "sketch out a plan": nothing seen in them.
        return !words.iter().any(|word| ["conclusion", "conclusions", "plan", "attention"].contains(word));
    }
    if words.iter().any(|word| CODE.contains(word)) {
        return false;
    }
    if DESIGNS_IT.contains(&first) {
        return words[at + 1..].iter().any(|word| SEEN.contains(word));
    }
    // "Make me a mockup of…".
    if ["make", "create", "show", "do"].contains(&first) && words[at + 1..].iter().find(|word| !LEAD.contains(word)).is_some_and(|word| DRAWS.contains(word)) {
        return true;
    }
    after && words.len() <= 60 && CHANGES.contains(&first)
}

/// Whether the person asks for thought: their words win over the setting.
fn wants_thought(text: &str) -> bool {
    let lower = text.to_lowercase();
    ["think hard", "think harder", "ultrathink", "take your time", "think carefully", "think deeply"].iter().any(|words| lower.contains(words))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn words_that_ask_for_a_drawing() {
        for text in [
            "Draw a login screen for a phone.", "draw me the settings page", "Can you sketch a dashboard?", "Mock up the inventory", "a quick wireframe of the shop",
            "Design a login screen", "redesign the home page, warmer", "please design me a logo", "Make me a mockup of the profile page", "[Relay design] design_id 12",
            "could you draw the onboarding flow, four screens", "Draw the file browser", "draw how the checkout looks when it fails",
        ] {
            assert!(asks(text, false), "{text}");
        }
    }

    #[test]
    fn work_on_code_is_left_alone() {
        for text in [
            "Can you make design run faster and take less resources?", "Design a caching layer", "design the database schema", "Implement the login screen", "draw the chart in code", "Build the settings page",
            "Draw a conclusion from this", "Fix the button on the home page", "How does the design tool draw text?", "Make the login screen", "Add a dark mode", "what did you draw", "",
            "Review the design of the settings page",
        ] {
            assert!(!asks(text, false), "{text}");
        }
    }

    /// Said after a drawing, a short change is of it; one about code is still not.
    #[test]
    fn a_change_after_a_drawing_is_of_the_drawing() {
        for text in ["make the button bigger", "Now use a darker green", "add a back arrow", "can you move the title up"] {
            assert!(asks(text, true) && !asks(text, false), "{text}");
        }
        for text in ["now implement it", "add tests for it", "looks good, thanks", "make it compile"] {
            assert!(!asks(text, true), "{text}");
        }
    }

    #[test]
    fn the_skill_is_handed_without_its_front_matter() {
        let skill = skill().unwrap();
        assert!(skill.starts_with("# Relay design canvas"), "{}", &skill[..80]);
        assert!(skill.contains("## Draw: `design.draw`"));
    }

    #[test]
    fn a_person_who_asks_for_thought_gets_it() {
        assert!(wants_thought("Draw the shop. Think hard about the flow") && !wants_thought("Draw the shop"));
    }
}

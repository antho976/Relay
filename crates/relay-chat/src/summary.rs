//! One line of what a call acts on.

use serde_json::Value;

const MAX: usize = 160;

/// What the call `name` acts on, from its `input`: the command, the file, the pattern. Empty
/// when the input names nothing a person would read.
pub fn summary(name: &str, input: &Value) -> String {
    let text = |key: &str| input[key].as_str().map(str::trim).filter(|t| !t.is_empty());
    let found = match name {
        "Bash" | "BashOutput" => text("command").or(text("description")),
        "Read" | "Edit" | "Write" | "MultiEdit" => text("file_path"),
        "NotebookEdit" => text("notebook_path"),
        "Grep" | "Glob" => text("pattern"),
        "Agent" | "Task" => text("description").or(text("prompt")),
        "WebFetch" => text("url"),
        "WebSearch" | "ToolSearch" => text("query"),
        "Skill" => text("skill"),
        "TodoWrite" => return input["todos"].as_array().map(|t| format!("{} steps", t.len())).unwrap_or_default(),
        _ => None,
    };
    // Any other tool (Relay's own among them): the first short thing its input says.
    let found = found.map(str::to_string).or_else(|| {
        input.as_object()?.iter().find_map(|(key, value)| match value {
            Value::String(s) if !s.trim().is_empty() => Some(s.trim().to_string()),
            Value::Number(n) => Some(format!("{key} {n}")),
            _ => None,
        })
    });
    let line = found.as_deref().and_then(|t| t.lines().find(|l| !l.trim().is_empty())).unwrap_or("").trim();
    let (mut cut, longer) = crate::cut(line, MAX);
    if longer {
        cut.push('…');
    }
    cut
}

#[cfg(test)]
mod tests {
    use super::summary;
    use serde_json::json;

    #[test]
    fn a_call_is_summed_up_by_what_it_acts_on() {
        assert_eq!(summary("Bash", &json!({"command": "\ncargo test -p relay-chat\necho done", "description": "Run tests"})), "cargo test -p relay-chat");
        assert_eq!(summary("Edit", &json!({"file_path": "/w/src/lib.rs", "old_string": "a", "new_string": "b"})), "/w/src/lib.rs");
        assert_eq!(summary("Grep", &json!({"pattern": "fn main", "path": "src"})), "fn main");
        assert_eq!(summary("Agent", &json!({"description": "Find the callers", "prompt": "…"})), "Find the callers");
        assert_eq!(summary("TodoWrite", &json!({"todos": [{}, {}, {}]})), "3 steps");
        assert_eq!(summary("mcp__relay__design_render", &json!({"design_id": 55, "page": "page-2"})), "design_id 55");
        assert_eq!(summary("mcp__relay__session_peers", &json!({})), "");
        assert_eq!(summary("Bash", &json!({"command": "x".repeat(400)})).chars().count(), 161);
    }
}

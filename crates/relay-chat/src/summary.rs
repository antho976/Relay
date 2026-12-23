//! One line of what a call acts on.

use serde_json::Value;

const MAX: usize = 160;

/// What the call `name` acts on, from its `input`: the command, the file, the pattern. Empty
/// when the input names nothing a person would read.
pub fn summary(name: &str, input: &Value) -> String {
    let text = |key: &str| input[key].as_str().map(str::trim).filter(|t| !t.is_empty());
    if let Some(looked) = name.strip_prefix("mcp__relay__").and_then(|tool| own(tool, input).or_else(|| data(tool, input))) {
        return looked;
    }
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
        // A model shown is named as the Viewport names it: by its title, else what it is of, else its file.
        crate::rows::SHOWS => {
            let first = text("of").or_else(|| input["of"].as_array()?.first()?.as_str());
            let file = || std::path::Path::new(text("path")?).file_stem()?.to_str();
            return text("title").or(first).or_else(file).map(|named| format!("{named} in the Viewport")).unwrap_or_default();
        }
        // A drawing is named by its design, else by what its first tag is called: never by its markup.
        "design.draw" | "mcp__relay__design_draw" => return text("title").map(str::to_string).or_else(|| named(text("markup")?)).unwrap_or_default(),
        _ => None,
    };
    // Any other tool (Relay's own among them): the first short thing its input says.
    let found = found.map(str::to_string).or_else(|| {
        input.as_object()?.iter().find_map(|(key, value)| match value {
            Value::String(s) if !s.trim().is_empty() => Some(s.trim().to_string()),
            // A field's name as words: "design_id": 3 is "design 3", never the field's own name.
            Value::Number(n) => Some(match key.strip_suffix("_id").unwrap_or(key).replace('_', " ") {
                named if named.is_empty() || key == "id" => n.to_string(),
                named => format!("{named} {n}"),
            }),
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

/// The `name` the first tag of a markup gives: `<col id=login name="Log in">` is "Log in".
fn named(markup: &str) -> Option<String> {
    let tag = &markup[..markup.find('>')?];
    let said = &tag[tag.find(" name=")? + 6..];
    let name = match said.strip_prefix('"') {
        Some(quoted) => &quoted[..quoted.find('"')?],
        None => said.split_whitespace().next()?.trim_end_matches('/'),
    };
    Some(name.to_string()).filter(|name| !name.is_empty())
}

/// "2026-12-01" as "Dec 1"; anything else as it is.
fn day(date: &str) -> String {
    const MONTHS: [&str; 12] = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"];
    let mut parts = date.split('-').map(|part| part.parse::<usize>().ok());
    match (parts.next().flatten(), parts.next().flatten(), parts.next().flatten()) {
        (Some(_), Some(month @ 1..=12), Some(day)) if date.len() == 10 => format!("{} {day}", MONTHS[month - 1]),
        _ => date.to_string(),
    }
}

/// What a call of one of a chat's own tools (`relay-cli`'s `chat_tools`) or of a design's reads
/// is about, for the verb its row gives it: "Showed you" "the changes to src/wire.rs". `None`
/// for any other tool.
fn own(tool: &str, input: &Value) -> Option<String> {
    let text = |value: &Value| value.as_str().map(str::trim).filter(|text| !text.is_empty()).map(str::to_string);
    let counted = |n: usize, one: &str| if n == 1 { format!("1 {one}") } else { format!("{n} {one}s") };
    Some(match tool {
        "plan" => counted(input["steps"].as_array().map_or(0, Vec::len), "step"),
        "who" => "who else works here".to_string(),
        "ask" => text(&input["question"])?,
        "wait" => "Relay".to_string(),
        "show" => match (text(&input["file"]), text(&input["change"])) {
            (Some(file), _) => file,
            (None, Some(change)) => format!("the changes to {change}"),
            (None, None) if input["design"].is_number() => "a design".to_string(),
            _ => return None,
        },
        "guardrail" => match text(&input["request"]["value"]) {
            Some(value) => format!("for an exception: {value}"),
            None => {
                let listed = |key: &str| input[key].as_array().map(Vec::as_slice).unwrap_or_default();
                let (paths, commands) = (listed("paths"), listed("commands"));
                match (paths, commands) {
                    ([one], []) | ([], [one]) => format!("about {}", text(one)?),
                    _ => {
                        let parts: Vec<String> = [(paths.len(), "path"), (commands.len(), "command")].into_iter().filter(|(n, _)| *n > 0).map(|(n, one)| counted(n, one)).collect();
                        if parts.is_empty() {
                            return None;
                        }
                        format!("about {}", parts.join(" and "))
                    }
                }
            }
        },
        "design_read" => "the design".to_string(),
        "design_find" => "layers of the design".to_string(),
        "design_list" => "this project's designs".to_string(),
        "design_render" => "a picture of the design".to_string(),
        "design_icon_list" => "Relay's icons".to_string(),
        _ => return None,
    })
}

/// What one of Relay's money or gym tools looks up or changes, in the person's words: "entries
/// matching coffee, last month". `None` for any other tool.
fn data(tool: &str, input: &Value) -> Option<String> {
    let text = |key: &str| input[key].as_str().map(str::trim).filter(|t| !t.is_empty());
    // The days it covers: a budget month counted back from this one, or two dates.
    let days = || match (input["period_offset"].as_i64(), text("from"), text("to")) {
        (_, Some(from), Some(to)) => format!(", {} to {}", day(from), day(to)),
        (_, Some(from), None) => format!(", since {}", day(from)),
        (_, None, Some(to)) => format!(", up to {}", day(to)),
        (Some(0), ..) => ", this month".to_string(),
        (Some(-1), ..) => ", last month".to_string(),
        (Some(-2), ..) => ", the month before last".to_string(),
        (Some(back), ..) if back < 0 => format!(", {} months back", back.unsigned_abs()),
        _ => String::new(),
    };
    let by = |what: &str| match (text("measure"), text("by")) {
        (Some(measure), Some(by)) => format!("{} by {by}", measure.replace('_', " ")),
        (Some(measure), None) => measure.replace('_', " "),
        (None, Some(by)) => format!("{what} by {by}"),
        (None, None) => what.to_string(),
    };
    Some(match tool {
        // A Claude chat's one tool for the person's data (`relay-cli`'s `chat_tools::DATA`): its
        // `of` is a reading named much as the tools a model on this PC is given.
        "data" => match text("of") {
            None => "what there is to read".to_string(),
            Some(of) => {
                let named = match of {
                    "money" => "money_summary", "money.entries" => "money_tx_list", "money.investments" => "money_invest_summary",
                    "money.investments.activity" => "money_invest_list", "gym" => "gym_summary", "gym.workouts" => "gym_sessions",
                    "gym.workout" => "gym_session_get", "gym.lift" => "gym_lift_get",
                    "past" => return Some(match input["with"]["query"].as_str().map(str::trim).filter(|query| !query.is_empty()) {
                        Some(query) => format!("past chats for {}", crate::cut(query, 80).0),
                        None => "a past chat".to_string(),
                    }),
                    "clips" | "clips.list" => return Some("your clips".to_string()),
                    "clips.vods" => return Some("your VODs".to_string()),
                    "notes" => return Some("this project's notes".to_string()),
                    "note" => return Some("one note".to_string()),
                    "videos" => return Some("this project's videos".to_string()),
                    other => return data(&other.replace('.', "_"), &input["with"]).or_else(|| Some(other.to_string())),
                };
                return data(named, &input["with"]);
            }
        },
        "money_summary" => "your budget and accounts".to_string(),
        "money_lists" => "your accounts and categories".to_string(),
        "money_tx_list" => format!("entries{}{}", text("query").map(|query| format!(" matching {query}")).unwrap_or_default(), days()),
        "money_series" => by("spending"),
        "money_invest_summary" => "your investments".to_string(),
        "money_invest_list" => "investment activity".to_string(),
        "gym_summary" => "your training".to_string(),
        "gym_sessions" => format!("workouts{}", days()),
        "gym_session_get" => "one workout".to_string(),
        "gym_lifts" => "your lifts".to_string(),
        "gym_lift_get" => text("name").or(text("lift")).map_or_else(|| "one lift".to_string(), str::to_string),
        "gym_cardio" => format!("cardio{}", days()),
        "gym_series" => by("training"),
        "money_tx_add" => {
            let kind = match text("type") {
                Some("income") => "income",
                Some("transfer") => "a transfer",
                _ => "an expense",
            };
            let amount = text("amount").map(|amount| format!(" of {amount}")).unwrap_or_default();
            format!("{kind}{amount}{}", text("date").map(|date| format!(", {}", day(date))).unwrap_or_default())
        }
        "money_tx_update" | "money_tx_restore" => input["id"].as_i64().map_or_else(|| "an entry".to_string(), |id| format!("entry {id}")),
        "money_invest_add" => "an investment activity".to_string(),
        "thread_propose" => text("why").unwrap_or("a change").to_string(),
        _ => return None,
    })
}

/// Lines the call adds and takes away, for the tools that change a file: counted on the whole
/// input, before any of it is cut. An edit's are what differs once the lines its old and new
/// text share at either end are set aside.
pub fn lines(name: &str, input: &Value) -> (u32, u32) {
    let text = |value: &Value, key: &str| value[key].as_str().unwrap_or_default().to_string();
    let edit = |value: &Value| changed(&text(value, "old_string"), &text(value, "new_string"));
    match name {
        "Write" => (input["content"].as_str().map_or(0, |content| content.lines().count() as u32), 0),
        "Edit" => edit(input),
        "MultiEdit" => input["edits"].as_array().into_iter().flatten().map(edit).fold((0, 0), |sum, one| (sum.0 + one.0, sum.1 + one.1)),
        _ => (0, 0),
    }
}

fn changed(old: &str, new: &str) -> (u32, u32) {
    let (old, new): (Vec<&str>, Vec<&str>) = (old.lines().collect(), new.lines().collect());
    let head = old.iter().zip(&new).take_while(|(a, b)| a == b).count();
    let tail = old[head..].iter().rev().zip(new[head..].iter().rev()).take_while(|(a, b)| a == b).count();
    ((new.len() - head - tail) as u32, (old.len() - head - tail) as u32)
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
        assert_eq!(summary("mcp__relay__design_render", &json!({"design_id": 55, "page": "page-2"})), "a picture of the design");
        // A tool Relay has no words for: the first short thing its input says.
        assert_eq!(summary("mcp__relay__video_render", &json!({"video_id": 3})), "video 3");
        // A drawing by its design's name, else its first tag's: the markup itself is never the summary.
        assert_eq!(summary("mcp__relay__design_draw", &json!({"markup": "<col id=login w=390 name=\"Log in\">\n<text>Hi</text></col>", "title": "Phone login"})), "Phone login");
        assert_eq!(summary("mcp__relay__design_draw", &json!({"markup": "<col id=login w=390 name=\"Log in\">\n<text>Hi</text></col>", "design_id": 4})), "Log in");
        assert_eq!(summary("design.draw", &json!({"markup": "<frame id=clips fill=#101010><text>Hi</text></frame>", "design_id": 4})), "");
        assert_eq!(summary("mcp__relay__session_peers", &json!({})), "");
        assert_eq!(summary("Bash", &json!({"command": "x".repeat(400)})).chars().count(), 161);
    }

    #[test]
    fn a_look_at_the_persons_data_says_what_was_looked_up() {
        let tool = |name: &str, input: serde_json::Value| summary(&format!("mcp__relay__{name}"), &input);
        assert_eq!(tool("money_tx_list", json!({"period_offset": -1, "query": "coffee"})), "entries matching coffee, last month");
        assert_eq!(tool("money_tx_list", json!({"from": "2026-12-01", "to": "2026-12-15"})), "entries, Dec 1 to Dec 15");
        assert_eq!(tool("money_summary", json!({})), "your budget and accounts");
        assert_eq!(tool("gym_series", json!({"measure": "top_weight", "by": "week", "lift": "Bench Press"})), "top weight by week");
        assert_eq!(tool("gym_sessions", json!({"from": "2026-11-20"})), "workouts, since Nov 20");
        assert_eq!(tool("money_tx_add", json!({"type": "expense", "amount": "42.18", "date": "2026-12-14", "account": "Chequing"})), "an expense of 42.18, Dec 14");
        assert_eq!(tool("money_tx_update", json!({"id": 42, "note": "lunch"})), "entry 42");
        assert_eq!(tool("thread_propose", json!({"action": {}, "why": "You asked to delete both."})), "You asked to delete both.");
        // A Claude chat's `data` reads the same.
        assert_eq!(tool("data", json!({})), "what there is to read");
        assert_eq!(tool("data", json!({"of": "money.entries", "with": {"period_offset": -1, "query": "coffee"}})), "entries matching coffee, last month");
        assert_eq!(tool("data", json!({"of": "gym.lift", "with": {"name": "Bench Press"}})), "Bench Press");
        assert_eq!(tool("data", json!({"of": "money.lists"})), "your accounts and categories");
        assert_eq!(tool("data", json!({"of": "clips"})), "your clips");
        assert_eq!(tool("data", json!({"of": "past", "with": {"query": "rows jump"}})), "past chats for rows jump");
        assert_eq!(tool("data", json!({"of": "past", "with": {"id": 812}})), "a past chat");
    }
}

//! `relay undo`: the turns that changed files, and putting the files back as they were before one
//! (`undo.*`, BUS.md §10.25).

use super::*;

#[derive(clap::Args)]
pub struct UndoArgs {
    /// The turn to go back to before, as `relay undo` lists them (default: list them)
    point: Option<u32>,
    /// Only these files or folders, from the checkout's root
    paths: Vec<String>,
    /// Say what it would do, and do nothing
    #[arg(long)]
    look: bool,
    /// Whose turns (default: this session's)
    #[arg(long)]
    session: Option<String>,
}

pub async fn run(instance: Instance, actor_override: Option<&str>, args: UndoArgs) -> Result<u8> {
    let (actor, token) = actor_from_env(actor_override)?;
    let session = args.session.or_else(|| std::env::var("RELAY_SESSION").ok()).ok_or_else(|| Exit(2, "say whose turns: relay undo --session <name>".into()))?;
    let (op, payload) = match args.point {
        None => ("undo.points", json!({"session": session})),
        Some(point) => (if args.look { "undo.look" } else { "undo.back" }, json!({"session": session, "point": point, "paths": (!args.paths.is_empty()).then_some(args.paths)})),
    };
    let mut request = Request::new(actor, op, payload);
    if let Some(token) = token {
        request = request.with_token(token);
    }
    let out = connect(instance).await?.call(&request, |_| {}).await?.into_result().map_err(|error| {
        let hint = error.hint.as_deref().map(|hint| format!(" ({hint})")).unwrap_or_default();
        Exit(2, format!("{}: {}{hint}", error.code, error.message))
    })?;
    print!("{}", if args.point.is_none() { list(&out) } else { said(&out, args.look) });
    Ok(0)
}

/// One line a turn, newest first.
fn list(out: &Value) -> String {
    let points = out["points"].as_array().map(Vec::as_slice).unwrap_or_default();
    if points.is_empty() {
        return "No turn has changed a file yet.\n".into();
    }
    let lines: String = points.iter().map(|point| {
        let paths: Vec<&str> = point["paths"].as_array().into_iter().flatten().filter_map(Value::as_str).take(4).collect();
        let files = point["files"].as_u64().unwrap_or(0);
        let more = files.saturating_sub(paths.len() as u64);
        let more = if more > 0 { format!(" +{more}") } else { String::new() };
        let said = point["said"].as_str().filter(|said| !said.is_empty()).map(|said| format!(" \"{said}\"")).unwrap_or_default();
        format!("{:>3}  {}{said}  {}{more}\n", point["point"].as_u64().unwrap_or(0), point["at"].as_str().and_then(|at| at.get(..16)).unwrap_or_default().replace('T', " "), paths.join(" "))
    }).collect();
    lines + "`relay undo <n>` puts the files back as they were before turn n; what changed since stays.\n"
}

fn said(out: &Value, look: bool) -> String {
    let names = |key: &str| out[key].as_array().into_iter().flatten().filter_map(Value::as_str).collect::<Vec<_>>();
    let (files, merged) = (names("files"), names("merged"));
    let mut said = match (files.len(), look) {
        (0, _) => "Nothing to put back.\n".to_string(),
        (n, true) => format!("Would put back {n}: {}\n", files.join(" ")),
        (n, false) => format!("Put back {n}: {}\n", files.join(" ")),
    };
    if !merged.is_empty() {
        said.push_str(&format!("Kept what changed since in: {}\n", merged.join(" ")));
    }
    for left in out["left"].as_array().into_iter().flatten() {
        said.push_str(&format!("Left as it is: {} ({})\n", left["path"].as_str().unwrap_or_default(), left["why"].as_str().unwrap_or_default()));
    }
    if let Some(undo) = out["undo"].as_u64() {
        said.push_str(&format!("To take this back: relay undo {undo}\n"));
    }
    said
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn what_was_put_back_and_what_was_not_is_said_shortly() {
        let points = json!({"points": [{"point": 3, "at": "2026-12-21T20:05:08Z", "said": "Fix the login", "files": 6, "paths": ["a", "b", "c", "d", "e", "f"]}]});
        assert_eq!(list(&points), "  3  2026-12-21 20:05 \"Fix the login\"  a b c d +2\n`relay undo <n>` puts the files back as they were before turn n; what changed since stays.\n");
        let out = json!({"files": ["a", "b"], "merged": ["b"], "left": [{"path": "c", "why": "it changed since, in the same places"}], "undo": 4});
        assert_eq!(said(&out, false), "Put back 2: a b\nKept what changed since in: b\nLeft as it is: c (it changed since, in the same places)\nTo take this back: relay undo 4\n");
        assert_eq!(said(&json!({"files": [], "left": []}), true), "Nothing to put back.\n");
    }
}

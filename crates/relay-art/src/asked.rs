//! What a call takes: an option that nothing reads is an error which names the right one, not an answer to
//! another question. `film` once took `out` and wrote where it always does.

use crate::service::fail;
use serde_json::Value;

/// What each call reads beside what its tool says of it.
const MORE: [(&str, &[&str]); 12] = [
    ("build", &[]), ("check", &["recipe", "assets"]), ("query", &[]), ("where", &["max"]), ("view", &["inline", "fresh"]), ("export", &["force"]),
    ("diff", &["size"]), ("rig", &[]), ("film", &["fresh"]), ("convert", &[]), ("match", &["figure", "inline", "recipe", "mine_says"]), ("review", &["figure", "inline", "recipe"]),
];

/// What another call has, or another word for it: what to do instead.
const INSTEAD: [(&str, &str, &str); 9] = [
    ("film", "camera", "film draws clay from views=[..]; the painted figure from a camera is render, with of={\"of\", \"clip\", \"time\"}"),
    ("film", "light", "film draws clay; lit and painted is render, with of={\"of\", \"clip\"} and sheet= or video="),
    ("film", "time", "times=[..] is when, a picture each"),
    ("film", "at", "times=[..] is when; near=\"hand_r\" is where"),
    ("film", "strip", "film is a strip as it is: frames= how many, times= which"),
    ("film", "asset", "figure= is which of the recipe's figures"),
    ("rig", "time", "times=[..], with bones=[..]"),
    ("view", "path", "recipe= is the file; a .glb or a figure is seen with film, or render"),
    ("view", "clip", "view shows it at rest; a clip is seen with film, or render with of={\"of\", \"clip\", \"time\"}"),
];

pub fn wrong(op: &str, req: &Value) -> Option<Value> {
    let (_, more) = MORE.iter().find(|m| m.0 == op)?;
    static TOOLS: std::sync::OnceLock<Vec<Value>> = std::sync::OnceLock::new();
    let tool = TOOLS.get_or_init(crate::mcp::tools).iter().find(|t| t["name"].as_str().and_then(|n| n.strip_prefix("art_")) == Some(op))?;
    let takes: Vec<&str> = tool["inputSchema"]["properties"].as_object()?.keys().map(String::as_str).chain(more.iter().copied()).collect();
    let odd = req.as_object()?.keys().find(|k| !["op", "root", "id", "write_roots"].contains(&k.as_str()) && !takes.contains(&k.as_str()))?;
    let mut v = fail(match crate::nearest(odd, &takes) {
        Some(n) => format!("{op} has no option `{odd}`; did you mean `{n}`?"),
        None => format!("{op} has no option `{odd}`; it takes {}", takes.join(", ")),
    });
    if let Some((_, _, how)) = INSTEAD.iter().find(|i| i.0 == op && i.1 == odd) {
        v["error"]["message"] = Value::from(format!("{op} has no option `{odd}`"));
        v["error"]["fix"] = Value::from(*how);
    }
    Some(v)
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    /// What the code of these calls reads of a request is what they are said to take.
    #[test]
    fn a_call_takes_what_it_reads_and_nothing_else() {
        let code = [include_str!("rig/calls.rs")];
        let words = |s: &str| ["s(req, \"", "req.get(\"", "names(req, \""].iter().flat_map(|w| s.split(w).skip(1).map(|r| r.split('"').next().unwrap_or("").to_string()).collect::<Vec<_>>()).collect::<Vec<_>>();
        for w in code.iter().flat_map(|c| words(c)) {
            assert!(["rig", "film", "convert"].iter().any(|op| wrong(op, &json!({ (w.as_str()): 1 })).is_none()), "`{w}` is read and no call is said to take it");
        }
        assert!(wrong("film", &json!({"op": "film", "root": "/", "path": "a.star", "out": "a.png"})).is_none());
        let e = |op: &str, k: &str| wrong(op, &json!({ (k): 1 })).unwrap().to_string();
        assert!(e("film", "camera").contains("render"), "{}", e("film", "camera"));
        assert!(e("rig", "clips").contains("did you mean `clip`"), "{}", e("rig", "clips"));
        assert!(e("build", "size").contains("it takes recipe"), "{}", e("build", "size"));
    }
}

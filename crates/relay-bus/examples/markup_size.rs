//! How much smaller a design is as markup than as the edit list that draws it (V5.md, step 7):
//! `cargo run -p relay-bus --example markup_size -- <design.get answers as files>`.
//!
//! For each file: the nodes as one `add` edit each, the same nodes as markup with every id (as a
//! design is read) and with ids only where something is inside (as one is drawn), and whether
//! the markup reads back as the nodes it was written from. With `SHOW` set, the markup as drawn
//! is printed too.

use relay_bus::design::markup::{edits, read, write};
use serde_json::{json, Value};

/// A node as an agent writes it: without the zeros and the icon outline the engine stores, and
/// every number one kind of number.
fn plain(value: &Value, top: bool) -> Value {
    match value {
        Value::Number(n) => json!(n.as_f64()),
        Value::Array(list) => list.iter().map(|value| plain(value, false)).collect(),
        Value::Object(map) => Value::Object(map.iter()
            .filter(|(key, value)| !top || !(matches!(key.as_str(), "x" | "y" | "w" | "h") && value.as_f64() == Some(0.) || key.as_str() == "icon_path" && map.contains_key("icon")))
            .map(|(key, value)| (key.clone(), plain(value, false))).collect()),
        other => other.clone(),
    }
}

/// An edit list's JSON with whole numbers written whole, as an agent writes them.
fn written(list: &[Value]) -> usize {
    fn whole(value: &Value) -> Value {
        match value {
            Value::Number(n) => match n.as_f64().filter(|n| n.fract() == 0.) {
                Some(n) => json!(n as i64),
                None => value.clone(),
            },
            Value::Array(list) => list.iter().map(whole).collect(),
            Value::Object(map) => Value::Object(map.iter().map(|(key, value)| (key.clone(), whole(value))).collect()),
            other => other.clone(),
        }
    }
    serde_json::to_string(&list.iter().map(whole).collect::<Vec<_>>()).unwrap().len()
}

fn main() {
    println!("{:<14} {:>6} {:>9} {:>9} {:>9} {:>6} {:>6}  reads back", "file", "nodes", "edits B", "read B", "drawn B", "read", "drawn");
    let mut sums = [0usize; 4];
    for path in std::env::args().skip(1) {
        let answer: Value = serde_json::from_str(&std::fs::read_to_string(&path).expect("a file")).expect("JSON");
        let nodes: Vec<Value> = answer["nodes"].as_array().expect("nodes").iter().filter(|node| node["kind"] != "page" && node["generated"] != true).cloned().collect();
        let list: Vec<Value> = nodes.iter().map(|node| json!({"op": "add", "node": plain(node, true)})).collect();
        let listed = written(&list);
        let markup = write(&nodes);
        // As drawn: a tag that holds nothing needs no id of its own.
        let drawn: String = markup.lines().map(|line| {
            let leaf = line.trim_end().ends_with("/>") || ["</text>", "</sticky>", "</rect>", "</ellipse>", "</polygon>"].iter().any(|end| line.ends_with(end));
            match (leaf, line.find(" id="), line.find('<')) {
                (true, Some(at), Some(start)) if !line[start..at].contains(' ') => {
                    let end = line[at + 1..].find([' ', '>', '/']).map_or(line.len(), |end| at + 1 + end);
                    format!("{}{}\n", &line[..at], &line[end..])
                }
                _ => format!("{line}\n"),
            }
        }).collect();
        if std::env::var_os("SHOW").is_some() {
            print!("{drawn}");
        }
        let back = read(&markup, false);
        let again = edits(&back.els, "page", &|_| None, &mut |_| unreachable!("every tag has its id")).expect("kinds");
        let mut shown = 0;
        let same = again.ops.iter().zip(&list).filter(|(op, listed)| {
            let (mut node, read) = (listed["node"].clone(), plain(&op["node"], true));
            // A frame's white is said in markup, and the page they are on is not.
            node["parent"] = read["parent"].clone();
            if node["kind"] == "frame" && node.get("fill").is_none() && read["fill"] == "#FFFFFF" {
                node["fill"] = json!("#FFFFFF");
            }
            if read != node && shown < 3 {
                shown += 1;
                eprintln!("differs:\n  stored {node}\n  read   {read}");
            }
            read == node
        }).count();
        let name = std::path::Path::new(&path).file_name().unwrap().to_string_lossy().to_string();
        println!("{name:<14} {:>6} {listed:>9} {:>9} {:>9} {:>5.0}% {:>5.0}%  {same} of {}{}", nodes.len(), markup.len(), drawn.len(),
            markup.len() as f64 * 100. / listed as f64, drawn.len() as f64 * 100. / listed as f64, nodes.len(),
            if back.warnings.is_empty() && again.warnings.is_empty() { String::new() } else { format!(", {} warnings", back.warnings.len() + again.warnings.len()) });
        for (sum, add) in sums.iter_mut().zip([nodes.len(), listed, markup.len(), drawn.len()]) {
            *sum += add;
        }
    }
    println!("{:<14} {:>6} {:>9} {:>9} {:>9} {:>5.0}% {:>5.0}%", "all", sums[0], sums[1], sums[2], sums[3], sums[2] as f64 * 100. / sums[1] as f64, sums[3] as f64 * 100. / sums[1] as f64);
}

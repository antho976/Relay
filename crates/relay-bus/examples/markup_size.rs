//! How much smaller a design is as markup than as the edit list that draws it (V5.md, step 7):
//! `cargo run -p relay-bus --example markup_size -- <design.get answers as files>`.
//!
//! For each file: the nodes as one `add` edit each, the same nodes as markup with every id (as a
//! design is read) and with ids only where something is inside (as one is drawn), and whether
//! the markup reads back as the nodes it was written from. With `SHOW` set, the markup as drawn
//! is printed too.
//!
//! Then what parts can give (`relay_bus::design::parts`): every node drawn more than once with
//! the same build is named once and placed by a tag, its words, icons and names said by the
//! use where they differ. A program finds every such repeat, smallest first, so this is the
//! most parts give on the design, not what an agent will find; beside it, the same with only
//! builds of three nodes or more named (a row, a card, a side list), which is nearer what one
//! names by hand. `PARTS` set prints that markup.

use relay_bus::design::markup::{edits, read, write, El, Part};
use relay_bus::design::parts::{place, said};
use serde_json::{json, Value};
use std::collections::HashMap;

/// What a use says of itself, which no part holds: which node it is and where it stands.
const OWN: &[&str] = &["id", "x", "y", "name"];
/// Marks a place in a part that two uses may fill differently.
const MARK: char = '\u{1}';

fn is_use(el: &El) -> bool {
    el.tag.strip_prefix('p').is_some_and(|n| !n.is_empty() && n.chars().all(|c| c.is_ascii_digit()))
}

fn holds_words(tag: &str) -> bool {
    matches!(tag, "text" | "sticky" | "rect" | "ellipse" | "polygon" | "span" | "b" | "i" | "u" | "s")
}

/// How far below `el` its deepest node is, kept in `line` (which nothing here reads).
fn deep(el: &mut El) -> u32 {
    let below = if holds_words(&el.tag) { None } else {
        el.parts.iter_mut().filter_map(|part| match part {
            Part::El(inside) => Some(deep(inside)),
            Part::Text(_) => None,
        }).max()
    };
    el.line = below.map_or(0, |below| below + 1);
    el.line
}

/// `el` as a part would hold it: without what is the use's own, and with every word, icon,
/// name and argument of a part inside it taken out into `args`, a mark left in its place.
fn template(el: &El, outermost: bool, args: &mut Vec<String>) -> El {
    fn mark(value: &str, args: &mut Vec<String>) -> String {
        args.push(value.to_string());
        format!("{MARK}{}{MARK}", args.len() - 1)
    }
    let attrs = el.attrs.iter().filter(|(key, _)| if outermost { !OWN.contains(&key.as_str()) } else { key != "id" }).map(|(key, value)| {
        let lifted = is_use(el) || matches!(key.as_str(), "icon" | "name" | "text" | "src");
        (key.clone(), if lifted { mark(value, args) } else { value.clone() })
    }).collect();
    let words = holds_words(&el.tag);
    let mut parts = Vec::new();
    for part in &el.parts {
        match part {
            Part::Text(text) if words => parts.push(Part::Text(mark(text, args))),
            Part::Text(_) => {}
            Part::El(inside) => parts.push(Part::El(template(inside, false, args))),
        }
    }
    El { tag: el.tag.clone(), attrs, parts, line: 0, open: false }
}

/// A template with each mark replaced by what `fill` answers for it.
fn filled(el: &El, fill: &dyn Fn(usize) -> String) -> El {
    let word = |text: &String| match text.strip_prefix(MARK).and_then(|rest| rest.strip_suffix(MARK)).and_then(|at| at.parse().ok()) {
        Some(at) => fill(at),
        None => text.clone(),
    };
    El {
        tag: el.tag.clone(),
        attrs: el.attrs.iter().map(|(key, value)| (key.clone(), word(value))).collect(),
        parts: el.parts.iter().map(|part| match part {
            Part::Text(text) => Part::Text(word(text)),
            Part::El(inside) => Part::El(filled(inside, fill)),
        }).collect(),
        line: 0,
        open: false,
    }
}

fn each<'a>(els: &'a [El], level: u32, found: &mut Vec<&'a El>) {
    for el in els {
        if is_use(el) {
            continue;
        }
        if el.line == level {
            found.push(el);
        } else if !holds_words(&el.tag) {
            for part in &el.parts {
                if let Part::El(inside) = part {
                    each(std::slice::from_ref(inside), level, found);
                }
            }
        }
    }
}

/// A part chosen for one build: its tag, which of its marks a use says, and what holds for
/// each when the use does not.
struct Chosen {
    tag: String,
    params: Vec<(usize, String)>,
}

fn swap(els: &mut [El], level: u32, chosen: &HashMap<String, Chosen>) {
    for el in els {
        if is_use(el) {
            continue;
        }
        if el.line == level {
            let mut args = Vec::new();
            let key = said(&template(el, true, &mut args));
            if let Some(part) = chosen.get(&key) {
                let mut attrs: Vec<(String, String)> = el.attrs.iter().filter(|(key, _)| OWN.contains(&key.as_str())).cloned().collect();
                attrs.extend(part.params.iter().enumerate().filter(|(_, (at, default))| args[*at] != *default).map(|(n, (at, _))| (format!("a{}", n + 1), args[*at].clone())));
                *el = El { tag: part.tag.clone(), attrs, parts: Vec::new(), line: 0, open: false };
            }
        } else if !holds_words(&el.tag) {
            for part in &mut el.parts {
                if let Part::El(inside) = part {
                    swap(std::slice::from_mut(inside), level, chosen);
                }
            }
        }
    }
}

fn count(el: &El) -> usize {
    1 + if holds_words(&el.tag) { 0 } else {
        el.parts.iter().map(|part| match part {
            Part::El(inside) => count(inside),
            Part::Text(_) => 0,
        }).sum()
    }
}

/// `markup` with every build of `least` nodes or more that is drawn more than once named as a
/// part and placed by a tag, where that is shorter; with how many parts were named and how
/// many tags place them.
fn with_parts(markup: &str, least: usize) -> (String, usize, usize) {
    let mut els = read(markup, false).els;
    let deepest = els.iter_mut().map(deep).max().unwrap_or(0);
    let (mut named, mut placed) = (Vec::new(), 0);
    for level in 0..=deepest {
        let mut found = Vec::new();
        each(&els, level, &mut found);
        // The same build, with what each of them says in its marked places.
        let mut builds: HashMap<String, (El, Vec<Vec<String>>, usize)> = HashMap::new();
        for el in found {
            let mut args = Vec::new();
            let shape = template(el, true, &mut args);
            let own: usize = el.attrs.iter().filter(|(key, _)| OWN.contains(&key.as_str())).map(|(key, value)| key.len() + value.len() + 2).sum();
            let build = builds.entry(said(&shape)).or_insert_with(|| (shape, Vec::new(), 0));
            build.1.push(args);
            build.2 += said(el).len() - own;
        }
        let mut chosen = HashMap::new();
        let mut keys: Vec<&String> = builds.keys().collect();
        keys.sort();
        for key in keys {
            let (shape, uses, plain) = &builds[key];
            if uses.len() < 2 || count(shape) < least {
                continue;
            }
            // A place every use fills the same is the part's own; the others are said by the
            // use, unless it says what most do.
            let mut params = Vec::new();
            for at in 0..uses[0].len() {
                if uses.iter().any(|args| args[at] != uses[0][at]) {
                    let mut counts: HashMap<&String, usize> = HashMap::new();
                    uses.iter().for_each(|args| *counts.entry(&args[at]).or_default() += 1);
                    let most = counts.into_iter().max_by_key(|(value, count)| (*count, std::cmp::Reverse(value.len()), *value)).expect("a use").0;
                    params.push((at, most.clone()));
                }
            }
            let tag = format!("p{}", named.len() + chosen.len() + 1);
            let body = filled(shape, &|at| match params.iter().position(|(param, _)| *param == at) {
                Some(n) => format!("{{a{}}}", n + 1),
                None => uses[0][at].clone(),
            });
            let mut attrs = vec![("name".to_string(), tag.clone())];
            attrs.extend(params.iter().enumerate().map(|(n, (_, default))| (format!("a{}", n + 1), default.clone())));
            let part = said(&El { tag: "part".into(), attrs, parts: vec![Part::El(body)], line: 0, open: false });
            let tags: usize = uses.iter().map(|args| {
                let said: Vec<(String, String)> = params.iter().enumerate().filter(|(_, (at, default))| args[*at] != *default).map(|(n, (at, _))| (format!("a{}", n + 1), args[*at].clone())).collect();
                relay_bus::design::parts::said(&El { tag: tag.clone(), attrs: said, parts: Vec::new(), line: 0, open: false }).len()
            }).sum();
            if part.len() + tags < *plain {
                placed += uses.len();
                chosen.insert(key.clone(), (Chosen { tag, params }, part));
            }
        }
        let mut parts: Vec<&(Chosen, String)> = chosen.values().collect();
        parts.sort_by_key(|(part, _)| part.tag[1..].parse::<usize>().unwrap_or(0));
        named.extend(parts.into_iter().map(|(_, part)| part.clone()));
        let chosen: HashMap<String, Chosen> = chosen.into_iter().map(|(key, (part, _))| (key, part)).collect();
        swap(&mut els, level, &chosen);
    }
    let count = named.len();
    let mut out = named.join("\n");
    for el in &els {
        out.push('\n');
        out.push_str(&said(el));
    }
    (out, count, placed)
}

/// The nodes a markup draws, without the ids and the parents, which follow from where a
/// node stands.
fn drawn_nodes(markup: &str) -> Vec<Value> {
    let placed = place(read(markup, false).els, &|_| None).expect("parts");
    let mut next = 0;
    let made = edits(&placed.els, "page", &|_| None, &mut |kind| {
        next += 1;
        format!("{}-{next}", kind.name())
    }).expect("kinds");
    made.ops.into_iter().filter(|op| op["op"] == "add").map(|mut op| {
        let node = op["node"].as_object_mut().expect("a node");
        node.remove("id");
        node.remove("parent");
        op["node"].take()
    }).collect()
}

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
    let mut all = String::new();
    let mut reused = Vec::new();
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
        all.push_str(&drawn);
        reused.push(reuse(&std::path::Path::new(&path).file_name().unwrap().to_string_lossy(), &drawn, listed));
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
    println!("\n{:<14} {:>8} {:>5} {:>4} {:>5} {:>8} {:>5} {:>4} {:>5}", "with parts", "every B", "", "pts", "tags", "3+ B", "", "pts", "tags");
    for line in reused {
        println!("{line}");
    }
    // The pages as one design: a part named on one page is placed on the others.
    println!("{}", reuse("all, as one", &all, sums[1]));
    if std::env::var_os("PARTS").is_some() {
        println!("{}", with_parts(&all, 3).0);
    }
}

/// One line of what parts give `drawn`: every repeat named, then only builds of three nodes
/// or more, each checked to draw the nodes the plain markup draws.
fn reuse(name: &str, drawn: &str, listed: usize) -> String {
    let plain = drawn_nodes(drawn);
    let mut line = format!("{name:<14}");
    for least in [1, 3] {
        let (parted, parts, tags) = with_parts(drawn, least);
        line.push_str(&format!(" {:>8} {:>4.0}% {parts:>4} {tags:>5}{}", parted.len(), parted.len() as f64 * 100. / listed as f64, if drawn_nodes(&parted) == plain { "" } else { " DRAWS OTHER NODES" }));
    }
    line
}

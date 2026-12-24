//! A change said so plainly that it needs no agent: "make it green", "bold", "radius 12", "delete it",
//! "say \"Continue\"". It is done by the same edits as the strip and the keys, at once and one step to
//! undo, where an agent asked for it takes seconds and a few thousand tokens.
//!
//! The whole of what is typed has to read as such a change of what is picked, or the agent is asked, as
//! for anything else: what names another layer or asks for a look ("warmer"). Words that a new ground would
//! swallow turn dark or light with it; words asked for in a colour too faint to read are the agent's.
use super::edit::Act;
use super::strip::{Part, typed};
use relay_bus::design::{Layout, Node, NodeKind, NodeOp, css_color, parse_color};
use relay_client::design::boxes::contrast_issues;
use relay_client::design::layout::{Measure, Placed, place_again};
use relay_client::design::{Scene, color, shapes};
use serde_json::{Map, Value, json};
use std::collections::HashSet;

/// What is done for the words.
#[derive(Debug, PartialEq)]
pub(super) enum Plain {
    Edits(Vec<NodeOp>),
    Act(Act),
    /// It is as asked for already.
    Already,
}

/// Colours by the name people say, as a design would have them; any other name is CSS's.
const SAID: [(&str, &str); 11] = [
    ("green", "#2EC469"), ("red", "#E5484D"), ("blue", "#2F6FED"), ("yellow", "#F5C518"), ("orange", "#F2832B"), ("purple", "#8B5CF6"), ("pink", "#EC4899"), ("teal", "#14B8A6"),
    ("grey", "#8E8E8E"), ("gray", "#8E8E8E"), ("brown", "#8B5E3C"),
];

/// The change `words` ask of the layers `ids`, when they ask for one plainly.
pub(super) fn plain(scene: &Scene, placed: &Placed, measure: &dyn Measure, page: &str, ids: &[String], words: &str) -> Option<Plain> {
    let words = words.trim().trim_end_matches(['.', '!']).trim();
    if words.is_empty() || words.chars().count() > 120 || words.contains('\n') || words.ends_with('?') {
        return None;
    }
    let nodes: Vec<&Node> = ids.iter().map(|id| scene.node(id)).collect::<Option<_>>()?;
    if nodes.is_empty() || nodes.iter().any(|node| node.is_locked() || node.model.is_some() || node.chart.is_some() || node.kind == NodeKind::Page) {
        return None;
    }
    if let Some(text) = new_words(words) {
        return Some(Plain::Edits(vec![said(scene, ids, text)?]));
    }
    let lower = words.to_lowercase();
    let asked = polite(&lower);
    match asked {
        "delete" | "delete it" | "delete this" | "delete them" | "remove" | "remove it" | "remove this" | "remove them" => return Some(Plain::Act(Act::Delete)),
        "hide" | "hide it" | "hide this" | "hide them" => return Some(Plain::Act(Act::Hide)),
        "duplicate" | "duplicate it" | "duplicate this" | "duplicate them" => return Some(Plain::Act(Act::Duplicate)),
        "undo" | "undo that" | "undo it" => return Some(Plain::Act(Act::Undo)),
        _ => {}
    }
    let mut ops: Vec<NodeOp> = Vec::new();
    for one in asked.split(" and ").flat_map(|one| one.split(", ")) {
        for op in change(scene, placed, ids, &nodes, about_it(one.trim()))? {
            merge(&mut ops, op);
        }
    }
    if ops.is_empty() {
        return None;
    }
    match scene.clone().apply_effective(ops.clone()) {
        Ok(changes) if changes.is_empty() => return Some(Plain::Already),
        Ok(_) => {}
        Err(_) => return None,
    }
    readable(scene, placed, measure, page, ops).map(Plain::Edits)
}

/// `words` without what is only manners.
fn polite(words: &str) -> &str {
    let mut words = words;
    for lead in ["please ", "can you ", "could you ", "please "] {
        words = words.strip_prefix(lead).unwrap_or(words);
    }
    words.strip_suffix(" please").unwrap_or(words).trim()
}

/// `words` without "make it", "set the": what is left is the change itself.
fn about_it(words: &str) -> &str {
    let mut left = words;
    for lead in ["make ", "turn ", "paint ", "color ", "colour ", "set ", "change ", "give ", "add "] {
        if let Some(rest) = left.strip_prefix(lead) {
            left = rest;
            break;
        }
    }
    for it in ["it ", "this ", "them ", "these ", "that "] {
        if let Some(rest) = left.strip_prefix(it) {
            left = rest;
            break;
        }
    }
    for of in ["a bit ", "a little ", "slightly ", "the ", "its ", "their ", "a ", "an ", "to ", "in "] {
        left = left.strip_prefix(of).unwrap_or(left);
    }
    left.trim()
}

/// The new words a text is given: `say "Go"`, `change the text to Go`.
fn new_words(words: &str) -> Option<String> {
    let lower = words.to_lowercase();
    // The same length in both: a letter whose small form is longer would cut it wrong.
    if lower.len() != words.len() {
        return None;
    }
    let lead = ["make it say ", "say ", "change the text to ", "change text to ", "set the text to ", "change the label to ", "change it to say ", "text: "].into_iter().find(|lead| lower.starts_with(lead))?;
    let said = words[lead.len()..].trim();
    let quoted = [('"', '"'), ('\'', '\''), ('\u{201c}', '\u{201d}')].into_iter().find_map(|(open, close)| said.strip_prefix(open)?.strip_suffix(close));
    let said = quoted.unwrap_or(said);
    // Unquoted, what goes on to ask for more is not the words themselves.
    let more = quoted.is_none() && [" and ", " then ", " but ", " with ", " in "].iter().any(|more| said.contains(more));
    (!said.is_empty() && !more).then(|| said.to_string())
}

/// The edit that gives the one text picked, or the one text in what is picked, new words.
fn said(scene: &Scene, ids: &[String], words: String) -> Option<NodeOp> {
    let [id] = ids else { return None };
    let is_text = |id: &str| scene.node(id).is_some_and(|node| node.kind == NodeKind::Text);
    let text = if is_text(id) {
        id.clone()
    } else {
        let mut inside = Vec::new();
        let mut left = vec![id.as_str()];
        while let Some(id) = left.pop() {
            for child in scene.children(id) {
                if is_text(child) {
                    inside.push(child.clone());
                }
                left.push(child);
            }
        }
        let [only] = inside.as_slice() else { return None };
        only.clone()
    };
    // Words of several looks keep them: which is which is the agent's to say.
    if scene.node(&text)?.runs.as_ref().is_some_and(|runs| !runs.is_empty()) {
        return None;
    }
    Some(NodeOp::Update { id: text, set: Map::from_iter([("text".to_string(), json!(words))]) })
}

/// One change, as its edits; `None` when it is not one of those done here.
fn change(scene: &Scene, placed: &Placed, ids: &[String], nodes: &[&Node], words: &str) -> Option<Vec<NodeOp>> {
    let all = |kind: NodeKind| nodes.iter().all(|node| node.kind == kind);
    let set = |field: &str, value: Value| Some(ids.iter().map(|id| NodeOp::Update { id: id.clone(), set: Map::from_iter([(field.to_string(), value.clone())]) }).collect::<Vec<_>>());
    let part = |part: Part, value: String| typed(scene, placed, ids, part, &value).filter(|ops| !ops.is_empty());
    let texts = all(NodeKind::Text);
    match words {
        "bold" | "bolder" if texts => return set("font_weight", json!(700)),
        "semibold" if texts => return set("font_weight", json!(600)),
        "medium" if texts => return set("font_weight", json!(500)),
        "regular" | "not bold" if texts => return set("font_weight", json!(400)),
        "italic" if texts => return set("italic", json!(true)),
        "not italic" if texts => return set("italic", Value::Null),
        "underlined" | "underline" if texts => return set("underline", json!(true)),
        "centered" | "centred" if texts => return set("align", json!("center")),
        "square" | "square corners" | "no radius" => return part(Part::Radius, "0".into()),
        "rounder" | "more rounded" | "rounder corners" => {
            let now = nodes.iter().map(|node| shapes::radius(node)).fold(0., f64::max);
            return part(Part::Radius, (now * 1.5).max(now + 4.).round().to_string());
        }
        "bigger" | "larger" | "smaller" => {
            let by = if words == "smaller" { 1. / 1.2 } else { 1.2 };
            // What a frame's size does to what is in it is a question of layout: the agent's.
            return (texts || all(NodeKind::Icon)).then(|| ids.iter().zip(nodes).filter_map(|(id, node)| {
                let set = if texts {
                    json!({"font_size": (node.font_size.unwrap_or(16.) * by).round().max(1.)})
                } else {
                    let r = placed.rect(id)?;
                    json!({"w": (r.w * by).round().max(1.), "h": (r.h * by).round().max(1.)})
                };
                Some(NodeOp::Update { id: id.clone(), set: set.as_object()?.clone() })
            }).collect());
        }
        "wider" | "narrower" | "taller" | "shorter" if !texts => {
            let [id] = ids else { return None };
            let r = placed.rect(id)?;
            let by = if matches!(words, "wider" | "taller") { 1.2 } else { 1. / 1.2 };
            return if matches!(words, "wider" | "narrower") { part(Part::W, (r.w * by).round().to_string()) } else { part(Part::H, (r.h * by).round().to_string()) };
        }
        "more padding" | "less padding" | "more space" | "less space" | "more gap" | "less gap" if laid(nodes) => {
            let by = if words.starts_with("more") { 1.5 } else { 1. / 1.5 };
            // From nothing, more is the 8 a hand would start with.
            let to = |now: f64| if now > 0. { (now * by).round() } else if by > 1. { 8. } else { 0. };
            return Some(ids.iter().zip(nodes).map(|(id, node)| {
                let set = if words.ends_with("padding") {
                    json!({"padding": node.padding.clone().unwrap_or_else(|| vec![0.]).into_iter().map(to).collect::<Vec<_>>()})
                } else {
                    json!({"gap": to(node.gap.unwrap_or(0.))})
                };
                NodeOp::Update { id: id.clone(), set: set.as_object().cloned().unwrap_or_default() }
            }).collect());
        }
        "darker" | "lighter" => {
            let [only] = nodes else { return None };
            // A named colour is every layer's that uses it, and which other one is meant is not said.
            let shown = if only.kind == NodeKind::Text { color::text_color(scene, only) } else { only.gradient.is_none().then(|| color::ground_of(only)).flatten()? };
            let [r, g, b, a] = parse_color(&shown).filter(|colour| colour[3] == 255)?;
            let to = if words == "darker" { 0. } else { 255. };
            let mix = |c: u8| (f64::from(c) + (to - f64::from(c)) * 0.18).round() as u8;
            let _ = a;
            return part(Part::Colour, format!("#{:02X}{:02X}{:02X}", mix(r), mix(g), mix(b)));
        }
        _ => {}
    }
    for (name, field) in [("padding ", "padding"), ("gap ", "gap"), ("space ", "gap")] {
        if let Some(value) = words.strip_prefix(name).and_then(number).and_then(|value| value.parse::<f64>().ok()).filter(|value| *value <= 1000.) {
            return laid(nodes).then(|| set(field, if field == "padding" { json!([value]) } else { json!(value) })).flatten();
        }
    }
    if let Some((what, value)) = measured(words) {
        if what == Part::Size && !texts {
            return None;
        }
        return part(what, value);
    }
    // "color to red", "background white", "fill #fff": of a text, its ground is not its colour.
    let (ground, name) = ["background ", "fill ", "background color ", "background colour "].iter().find_map(|lead| words.strip_prefix(lead)).map_or((false, words), |rest| (true, rest));
    let name = ["color ", "colour "].iter().find_map(|lead| name.strip_prefix(lead)).unwrap_or(name);
    let name = name.strip_prefix("to ").unwrap_or(name).trim();
    if ground && nodes.iter().any(|node| node.kind == NodeKind::Text) {
        return None;
    }
    part(Part::Colour, coloured(scene, name)?)
}

/// Whether each lays out what is in it, so it has a padding and a gap.
fn laid(nodes: &[&Node]) -> bool {
    nodes.iter().all(|node| node.layout.is_some_and(|layout| layout != Layout::None))
}

/// `text` as the number it says, whatever it is counted in.
fn number(text: &str) -> Option<String> {
    let text = text.trim().trim_start_matches("to ").trim().trim_end_matches("px").trim_end_matches('%').trim();
    text.parse::<f64>().ok().filter(|v| v.is_finite() && *v >= 0.).map(|_| text.to_string())
}

/// A number said for one thing: "radius 12", "200 wide", "opacity 50%", "size 18".
fn measured(words: &str) -> Option<(Part, String)> {
    for (names, part) in [
        (&["corner radius", "radius", "corners"][..], Part::Radius), (&["width"][..], Part::W), (&["height"][..], Part::H), (&["opacity"][..], Part::Opacity), (&["font size", "text size", "size"][..], Part::Size),
    ] {
        if let Some(value) = names.iter().find_map(|name| words.strip_prefix(name)).filter(|rest| rest.starts_with(' ')).and_then(number) {
            return Some((part, value));
        }
    }
    for (after, part) in [(" wide", Part::W), (" tall", Part::H), (" high", Part::H), (" opacity", Part::Opacity)] {
        if let Some(value) = words.strip_suffix(after).and_then(number) {
            return Some((part, value));
        }
    }
    None
}

/// A colour by what it is called: one of the design's own names first, then what people say, then
/// CSS's names and any way CSS writes one.
fn coloured(scene: &Scene, name: &str) -> Option<String> {
    let own = name.strip_prefix('$').unwrap_or(name);
    if let Some(named) = scene.styles().colors.keys().find(|key| key.eq_ignore_ascii_case(own)) {
        return Some(named.clone());
    }
    if let Some((_, hex)) = SAID.iter().find(|(said, _)| *said == name) {
        return Some((*hex).to_string());
    }
    // "200" and "add" are hex digits, and no colour anybody says.
    if name.chars().all(|c| c.is_ascii_hexdigit()) {
        return None;
    }
    let written = css_color(name).unwrap_or_else(|| name.to_string());
    parse_color(&written).map(|_| written)
}

/// `op` put with an earlier edit of the same layer: one edit a layer.
fn merge(ops: &mut Vec<NodeOp>, op: NodeOp) {
    if let NodeOp::Update { id, set } = &op
        && let Some(NodeOp::Update { set: had, .. }) = ops.iter_mut().find(|had| matches!(had, NodeOp::Update { id: other, .. } if other == id))
    {
        had.extend(set.clone());
        return;
    }
    ops.push(op);
}

/// The most words given a new colour with the ground under them; past it the agent is asked.
const WORDS_MOST: usize = 60;

/// `ops`, with the words a new ground would swallow turned dark or light so they read as well as
/// before; `None` when that does not do it, or the words picked are themselves what grew faint.
fn readable(scene: &Scene, placed: &Placed, measure: &dyn Measure, page: &str, ops: Vec<NodeOp>) -> Option<Vec<NodeOp>> {
    let sets = |op: &NodeOp, field: &str| matches!(op, NodeOp::Update { set, .. } if set.contains_key(field));
    // A size or an opacity given as a number is what was asked for, whatever it does.
    if !ops.iter().any(|op| sets(op, "fill") || sets(op, "color")) {
        return Some(ops);
    }
    let was: HashSet<Vec<String>> = contrast_issues(scene, placed, measure, page).into_iter().map(|issue| issue.ids).collect();
    let faint = |ops: &[NodeOp]| -> Option<Vec<String>> {
        let mut next = scene.clone();
        next.apply_all(ops).ok()?;
        let after = place_again(&next, page, measure, scene, placed);
        Some(contrast_issues(&next, &after, measure, page).into_iter().filter(|issue| !was.contains(&issue.ids)).filter_map(|issue| issue.ids.into_iter().next()).collect())
    };
    let swallowed = faint(&ops)?;
    if swallowed.is_empty() {
        return Some(ops);
    }
    let picked = |id: &String| ops.iter().any(|op| matches!(op, NodeOp::Update { id: other, .. } if other == id));
    let plain_words = |id: &String| scene.node(id).is_some_and(|node| node.kind == NodeKind::Text && !node.is_locked() && node.runs.as_ref().is_none_or(Vec::is_empty));
    if swallowed.len() > WORDS_MOST || swallowed.iter().any(picked) || !swallowed.iter().all(plain_words) {
        return None;
    }
    ["#141414", "#FFFFFF"].into_iter().find_map(|ink| {
        let with: Vec<NodeOp> = ops.iter().cloned().chain(swallowed.iter().map(|id| NodeOp::Update { id: id.clone(), set: Map::from_iter([("color".to_string(), json!(ink))]) })).collect();
        faint(&with)?.is_empty().then_some(with)
    })
}

#[cfg(test)]
mod tests {
    use super::*;
    use relay_client::design::layout::place;

    struct Fixed;
    impl Measure for Fixed {
        fn measure(&self, _: &Node, _: Option<f64>) -> (f64, f64) {
            (80., 20.)
        }
    }

    fn page() -> (Scene, Placed) {
        let styles = serde_json::from_value(json!({"colors": {"sea": "#2F6FED"}})).unwrap();
        let scene = Scene::new(serde_json::from_value(json!([
            {"id": "page-1", "kind": "page"},
            {"id": "home", "kind": "frame", "parent": "page-1", "x": 0, "y": 0, "w": 400, "h": 400, "fill": "#FFFFFF"},
            {"id": "go", "kind": "frame", "parent": "home", "x": 20, "y": 20, "w": 200, "h": 48, "fill": "#141414", "radius": 8},
            {"id": "go-words", "kind": "text", "parent": "go", "x": 10, "y": 10, "text": "Continue", "color": "#FFFFFF"},
            {"id": "stack", "kind": "frame", "parent": "home", "x": 220, "y": 200, "w": 100, "h": 100, "layout": "column", "gap": 8, "padding": [10, 20]},
            {"id": "title", "kind": "text", "parent": "home", "x": 20, "y": 90, "text": "Trips", "color": "#141414", "font_size": 20},
            {"id": "box", "kind": "rect", "parent": "home", "x": 20, "y": 200, "w": 80, "h": 40, "fill": "#2F6FED"},
            {"id": "shut", "kind": "rect", "parent": "home", "w": 10, "h": 10, "locked": true},
        ])).unwrap()).with_styles(styles);
        let placed = place(&scene, "page-1", &Fixed);
        (scene, placed)
    }

    fn done(ids: &[&str], words: &str) -> Option<Plain> {
        let (scene, placed) = page();
        plain(&scene, &placed, &Fixed, "page-1", &ids.iter().map(|id| id.to_string()).collect::<Vec<_>>(), words)
    }

    /// The fields a plain change sets, by layer.
    fn sets(ids: &[&str], words: &str) -> Value {
        match done(ids, words) {
            Some(Plain::Edits(ops)) => ops.into_iter().map(|op| match op {
                NodeOp::Update { id, set } => (id, Value::Object(set)),
                other => panic!("{other:?}"),
            }).collect::<Map<_, _>>().into(),
            other => json!(format!("{other:?}")),
        }
    }

    #[test]
    fn a_change_said_plainly_is_its_edits() {
        assert_eq!(sets(&["box"], "make it green"), json!({"box": {"fill": "#2EC469"}}));
        assert_eq!(sets(&["box"], "Please make it sea."), json!({"box": {"fill": "$sea"}}));
        assert_eq!(sets(&["title"], "change the color to #B00020"), json!({"title": {"color": "#B00020"}}));
        assert_eq!(sets(&["title"], "make it bold and red"), json!({"title": {"font_weight": 700, "color": "#E5484D"}}));
        assert_eq!(sets(&["title"], "bigger"), json!({"title": {"font_size": 24.0}}));
        assert_eq!(sets(&["title"], "make it a bit bigger"), json!({"title": {"font_size": 24.0}}));
        assert_eq!(sets(&["stack"], "add more space"), json!({"stack": {"gap": 12.0}}));
        assert_eq!(sets(&["title"], "size 32"), json!({"title": {"font_size": 32.0}}));
        assert_eq!(sets(&["box"], "opacity 50%"), json!({"box": {"opacity": 0.5}}));
        assert_eq!(sets(&["box", "title"], "opacity 50%"), json!({"box": {"opacity": 0.5}, "title": {"opacity": 0.5}}));
        assert_eq!(sets(&["go"], "radius 12"), json!({"go": {"radius": 12.0, "radii": null}}));
        assert_eq!(sets(&["box"], "wider"), json!({"box": {"w": 96.0}}));
        assert_eq!(sets(&["stack"], "more padding"), json!({"stack": {"padding": [15.0, 30.0]}}));
        assert_eq!(sets(&["stack"], "padding 12 and gap to 16"), json!({"stack": {"padding": [12.0], "gap": 16.0}}));
        assert_eq!(done(&["go"], "more padding"), None, "nothing is laid out in it");
        assert_eq!(done(&["go"], "radius 8"), Some(Plain::Already));
        assert_eq!(sets(&["box"], "darker"), json!({"box": {"fill": "#275BC2"}}));
        for (words, act) in [("delete it", Act::Delete), ("Hide", Act::Hide), ("undo that", Act::Undo), ("duplicate", Act::Duplicate)] {
            assert_eq!(done(&["box"], words), Some(Plain::Act(act)), "{words}");
        }
    }

    /// New words go to the text picked, or to the only one in what is picked, as they were typed.
    #[test]
    fn new_words_are_kept_as_typed() {
        assert_eq!(sets(&["title"], "say \"My Trips\""), json!({"title": {"text": "My Trips"}}));
        assert_eq!(sets(&["go"], "Change the text to Pay Now"), json!({"go-words": {"text": "Pay Now"}}));
        assert_eq!(done(&["home"], "say Hello"), None, "two texts in it");
        assert_eq!(done(&["go"], "say Hello and make it green"), None, "more than new words");
    }

    #[test]
    fn anything_else_is_the_agents() {
        for words in ["make the title green", "warmer", "make it pop", "green?", "make it green like the header", "bigger", "center it", "", "radius huge", "add an icon", "make it a list", "make it 200", "add"] {
            assert_eq!(done(&["go"], words), None, "{words}");
        }
        assert_eq!(done(&["shut"], "green"), None, "locked");
        assert_eq!(done(&["gone"], "green"), None);
        assert_eq!(done(&["title"], "background red"), None, "a text's ground is not its colour");
    }

    /// A new colour that leaves the words on it too faint is changed with them, by the agent.
    #[test]
    fn words_a_new_ground_swallows_turn_with_it() {
        assert_eq!(sets(&["go"], "make it white"), json!({"go": {"fill": "#FFFFFF"}, "go-words": {"color": "#141414"}}));
        assert_eq!(done(&["title"], "white"), None);
        assert_eq!(sets(&["go"], "blue"), json!({"go": {"fill": "#2F6FED"}}));
    }
}

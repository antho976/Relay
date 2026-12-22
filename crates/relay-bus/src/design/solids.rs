//! A `<model>` tag's solids as markup says them, and back:
//!
//! ```text
//! <model id=stool w=320 h=320 turn=35>
//!   <cylinder id=seat size="36 4" at="0 45 0" round=1.5 color=#8B5A2B/>
//!   <pipe id=leg tube=3 points="11 45 11, 15 0 15" mirror=xz color=#5C3A1E/>
//! </model>
//! ```
//!
//! A model the design has is changed part by part when every part said has an id, as nodes are:
//! only what a tag says is set, `<del id=seat/>` takes a part out. Parts without ids are the model
//! whole.

use super::markup::{field, num, number, numbers, quoted, snake, El, Part};
use super::model::Shape;
use serde_json::{json, Map, Value};

/// What a `<model>` tag says of the model itself, the rest being its frame's.
pub(super) const OWN: &[&str] = &["view", "turn", "tilt", "src", "clip"];

/// A tag that is a solid inside a `<model>`; any other is a node of its frame.
pub(super) fn solid(el: &El) -> bool {
    Shape::of(&el.tag).is_some() || matches!(el.tag.as_str(), "del" | "delete" | "remove")
}

fn held(el: &El) -> Vec<&El> {
    el.parts.iter().filter_map(|part| if let Part::El(el) = part { Some(el) } else { None }).collect()
}

fn attr<'a>(el: &'a El, name: &str) -> Option<&'a str> {
    el.attrs.iter().find(|(key, _)| key == name).map(|(_, value)| value.as_str())
}

/// The `model` a tag's solids and its own fields (`own`) come to; `None` when it says nothing of
/// one. `known`: the design has the node already.
pub(super) fn model(el: &El, own: Map<String, Value>, known: bool, warnings: &mut Vec<String>) -> Option<Value> {
    let solids: Vec<&El> = held(el).into_iter().filter(|el| solid(el)).collect();
    if solids.is_empty() && own.is_empty() {
        return None;
    }
    let mut model = own;
    let named = known && solids.iter().all(|el| attr(el, "id").is_some());
    if named {
        let mut change = Vec::new();
        for el in solids {
            changes(el, None, &mut change, warnings);
        }
        model.insert("change".into(), Value::Array(change));
    } else {
        let parts: Vec<Value> = solids.into_iter().filter_map(|el| part(el, warnings)).collect();
        if !parts.is_empty() {
            model.insert("parts".into(), Value::Array(parts));
        }
    }
    Some(Value::Object(model))
}

/// One tag as changes to parts by id; a group's own fields, then each thing in it.
fn changes(el: &El, into: Option<&str>, out: &mut Vec<Value>, warnings: &mut Vec<String>) {
    let Some(id) = attr(el, "id") else { return };
    let Some(shape) = Shape::of(&el.tag) else {
        out.extend(id.split(|c: char| c == ',' || c.is_whitespace()).filter(|id| !id.is_empty()).map(|id| json!({"id": id, "delete": true})));
        return;
    };
    let mut fields = fields(el, shape, warnings);
    if let Some(into) = into {
        fields.insert("into".into(), json!(into));
    }
    let inside = held(el);
    if inside.iter().all(|el| attr(el, "id").is_some()) {
        out.push(Value::Object(fields));
        for el in inside.into_iter().filter(|el| solid(el)) {
            changes(el, Some(id), out, warnings);
        }
    } else {
        // Something in it has no id: the group whole.
        fields.insert("parts".into(), inside.into_iter().filter_map(|el| part(el, warnings)).collect());
        out.push(Value::Object(fields));
    }
}

fn part(el: &El, warnings: &mut Vec<String>) -> Option<Value> {
    let Some(shape) = Shape::of(&el.tag) else {
        warnings.push(format!("line {}: <{}> is no part of a model (box, cylinder, cone, sphere, ring, lathe, extrude, pipe, group), and was left out", el.line, el.tag));
        return None;
    };
    let mut fields = fields(el, shape, warnings);
    let inside: Vec<Value> = held(el).into_iter().filter_map(|el| part(el, warnings)).collect();
    if !inside.is_empty() {
        fields.insert("parts".into(), Value::Array(inside));
    }
    Some(Value::Object(fields))
}

/// A solid's attributes as its fields.
fn fields(el: &El, shape: Shape, warnings: &mut Vec<String>) -> Map<String, Value> {
    let mut out = Map::new();
    out.insert("shape".into(), json!(shape.name()));
    // Sizes said one by one: width, height, depth.
    let (mut sides, mut at) = ([None::<f64>; 3], [None::<f64>; 3]);
    let threes = |n: [f64; 3]| json!(n.map(num));
    for (key, raw) in &el.attrs {
        let (key, list) = (snake(key), numbers(raw).unwrap_or_default());
        if raw == "null" {
            out.insert(key, Value::Null);
            continue;
        }
        let one = || number(raw).map_or_else(|| json!(raw), num);
        match key.as_str() {
            "id" => drop(out.insert(key, json!(raw))),
            "color" | "fill" | "colour" | "bg" => drop(out.insert("color".into(), json!(raw))),
            "size" => sides = match (shape, list.as_slice()) {
                (_, [w, h, d]) => [Some(*w), Some(*h), Some(*d)],
                (Shape::Cylinder | Shape::Cone | Shape::Ring | Shape::Box, [w, h]) => [Some(*w), Some(*h), Some(*w)],
                (Shape::Box | Shape::Sphere, [all]) => [Some(*all); 3],
                _ => {
                    out.insert("size".into(), json!(raw));
                    continue;
                }
            },
            "r" | "radius" if matches!(shape, Shape::Box) => drop(out.insert("round".into(), one())),
            "r" | "radius" if matches!(shape, Shape::Pipe) => drop(out.insert("tube".into(), list.first().map_or_else(|| json!(raw), |r| num(r * 2.)))),
            "r" | "radius" => {
                let across = list.first().map(|r| r * 2.);
                (sides[0], sides[2]) = (sides[0].or(across), sides[2].or(across));
                if shape == Shape::Sphere {
                    sides[1] = sides[1].or(across);
                }
            }
            "tube" | "thick" | "thickness" if shape == Shape::Ring => sides[1] = list.first().copied(),
            "tube" | "thick" | "thickness" if shape == Shape::Pipe => drop(out.insert("tube".into(), one())),
            "d" | "depth" | "thick" | "thickness" if shape == Shape::Extrude => drop(out.insert("depth".into(), one())),
            "w" | "width" => sides[0] = list.first().copied(),
            "h" | "height" => sides[1] = list.first().copied(),
            "d" | "depth" => sides[2] = list.first().copied(),
            "x" | "y" | "z" => at[usize::from(key.as_bytes()[0] - b'x')] = list.first().copied(),
            "at" | "pos" | "position" => {
                match list.as_slice() {
                    [x, y, z] => at = [Some(*x), Some(*y), Some(*z)],
                    _ => drop(out.insert("at".into(), json!(raw))),
                }
            }
            "turn" | "rotate" | "rotation" => {
                // One number turns it about the upright axis.
                let turn = match list.as_slice() {
                    [x, y, z] => threes([*x, *y, *z]),
                    [y] => threes([0., *y, 0.]),
                    _ => json!(raw),
                };
                out.insert("turn".into(), turn);
            }
            "points" => {
                let each = if shape == Shape::Pipe { 3 } else { 2 };
                let points = if !list.is_empty() && list.len() % each == 0 { list.chunks(each).map(|p| Value::Array(p.iter().map(|n| num(*n)).collect())).collect() } else { json!(raw) };
                out.insert(key, points);
            }
            "around" | "copies" | "repeat" => drop(out.insert("around".into(), one())),
            "round" | "bevel" => drop(out.insert("round".into(), one())),
            "top" => drop(out.insert(key, one())),
            "smooth" => drop(out.insert(key, json!(raw != "false"))),
            "mirror" => drop(out.insert(key, json!(if raw == "zx" { "xz" } else { raw }))),
            _ => warnings.push(format!("line {} <{}>: a solid takes no {key}, which was left out", el.line, el.tag)),
        }
    }
    match sides {
        [Some(w), Some(h), Some(d)] => drop(out.insert("size".into(), threes([w, h, d]))),
        [None, None, None] => {}
        // A side missing is said by the engine, with the part's place.
        some => warnings.push(format!("line {} <{}>: its size needs {}; give size=\"width height depth\"", el.line, el.tag, ["width", "height", "depth"].into_iter().zip(some).filter(|(_, n)| n.is_none()).map(|(name, _)| name).collect::<Vec<_>>().join(" and "))),
    }
    if at.iter().any(Option::is_some) {
        out.insert("at".into(), threes(at.map(|n| n.unwrap_or(0.))));
    }
    out
}

/// A model's parts as the tags that say them, each on a line of its own.
pub(super) fn write(model: &Value, depth: usize, out: &mut String) {
    for part in model["parts"].as_array().into_iter().flatten() {
        let Some(fields) = part.as_object() else { continue };
        let name = fields.get("shape").and_then(Value::as_str).unwrap_or("box");
        out.push_str(&format!("{}<{name}", " ".repeat(depth)));
        for (key, value) in fields.iter().filter(|(key, _)| !matches!(key.as_str(), "shape" | "parts")) {
            out.push_str(&format!(" {key}={}", said(value)));
        }
        if part["parts"].as_array().is_some_and(|inside| !inside.is_empty()) {
            out.push_str(">\n");
            write(part, depth + 1, out);
            out.push_str(&format!("{}</{name}>\n", " ".repeat(depth)));
        } else {
            out.push_str("/>\n");
        }
    }
}

/// A model's own fields as attributes.
pub(super) fn own(model: &Value) -> Vec<String> {
    OWN.iter().filter_map(|key| model.get(*key).filter(|value| !value.is_null()).map(|value| format!("{key}={}", said(value)))).collect()
}

fn said(value: &Value) -> String {
    let plain = |n: &Value| n.as_f64().map_or_else(String::new, |n| num(n).to_string());
    match value {
        Value::String(text) => quoted(text),
        Value::Number(_) => plain(value),
        Value::Array(list) => {
            let each = |point: &Value| point.as_array().map(|p| p.iter().map(plain).collect::<Vec<_>>().join(if p.len() == 2 { "," } else { " " }));
            let deep = list.first().is_some_and(Value::is_array);
            let words: Vec<String> = list.iter().map(|one| each(one).unwrap_or_else(|| plain(one))).collect();
            format!("\"{}\"", words.join(if deep && list[0].as_array().is_some_and(|p| p.len() == 3) { ", " } else { " " }))
        }
        other => other.to_string(),
    }
}

/// Whether an attribute of a `<model>` tag is the model's own, not its frame's.
pub(super) fn owns(key: &str) -> bool {
    OWN.contains(&field(key).as_str())
}

#[cfg(test)]
mod tests {
    use crate::design::{draft, NodeKind, NodeOp};

    const STOOL: &str = "<col id=card w=400 h=400><model id=stool turn=35 w=320 h=320>\n <cylinder id=seat size=\"36 4\" at=\"0 45 0\" round=1.5 color=#8B5A2B/>\n <group id=legs mirror=xz><pipe id=leg tube=3 points=\"11 45 11, 15 0 15\"/></group>\n <ring id=rail size=\"30 2 30\" at=\"0 14 0\"/>\n</model></col>";

    /// While an agent writes a model its parts come in one by one, and nothing half written is
    /// drawn as what it is not.
    #[test]
    fn a_model_being_written_grows_part_by_part() {
        let mut most = 0;
        for end in 0..=STOOL.len() {
            let Some(ops) = draft::edits(&STOOL[..end], "page-1", &|_| None::<NodeKind>, &|_| None, Vec::new()) else { continue };
            let Some(node) = ops.iter().find_map(|op| if let NodeOp::Add { node, .. } = op { Some(node).filter(|node| node.id == "stool") } else { None }) else { continue };
            // Its own fields come before its first part: a model of nothing, drawn as nothing.
            let Some(model) = node.model.as_ref().filter(|model| !model.parts.is_empty()) else { continue };
            model.check().unwrap_or_else(|why| panic!("{why} at {:?}", &STOOL[..end]));
            assert!(model.len() >= most, "a part went at {:?}", &STOOL[..end]);
            most = model.len();
        }
        assert_eq!(most, 3);
    }
}

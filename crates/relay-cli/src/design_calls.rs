//! What an agent's `design.apply` does in one call at the MCP door, beyond the op itself: picture
//! what the list changed (`render`), so a change and a look at it are one tool call, not two; and
//! send a list the engine refused again with only its corrections (`fix`, `drop`), so one bad
//! edit of a hundred costs that edit, not the hundred again. And which screens a picture shows too
//! small to read, to be pictured again one by one ([`Closer`]). All are this server's, for the
//! session it serves: the engine's `design.apply` and `design.render` are unchanged.

use relay_bus::ops::design::{
    MotionChecks, RENDER_BOXES_MAX, RENDER_FRAMES_MAX, RENDER_FRAMES_MIN, RENDER_NODES_MAX, RENDER_SCALE_MAX, RENDER_SCALE_MIN, RENDER_SIDE_DEFAULT, RENDER_SIDE_MAX,
    RENDER_SIDE_MIN, RENDER_TIMEOUT_MAX_MS, RENDER_TIMEOUT_MIN_MS,
};
use serde_json::{json, Map, Value};
use std::collections::{HashMap, HashSet};
use std::sync::{Mutex, PoisonError};

/// The last list the engine refused, by design, as it was sent: what `fix` and `drop` correct.
static REFUSED: Mutex<Vec<(i64, Vec<Value>)>> = Mutex::new(Vec::new());

/// The arguments design.apply's tool takes besides the op's own, added to its input schema;
/// `ops` is no longer required, since `fix` stands for it.
pub(crate) fn extend_tool(tool: &mut Value) {
    let motion: Vec<Value> = [MotionChecks::Frames, MotionChecks::End, MotionChecks::Off].iter().map(|m| json!(m)).collect();
    let options = json!({
        "type": "object",
        "additionalProperties": false,
        "properties": {
            "page": {"type": "string"},
            "nodes": {"type": "array", "items": {"type": "string"}, "minItems": 1, "maxItems": RENDER_NODES_MAX},
            "max_side": {"type": "integer", "minimum": RENDER_SIDE_MIN, "maximum": RENDER_SIDE_MAX},
            "scale": {"type": "number", "minimum": RENDER_SCALE_MIN, "maximum": RENDER_SCALE_MAX},
            "boxes_limit": {"type": "integer", "minimum": 0, "maximum": RENDER_BOXES_MAX},
            "at_ms": {"type": "number", "minimum": 0},
            "frames": {"type": "integer", "minimum": RENDER_FRAMES_MIN, "maximum": RENDER_FRAMES_MAX},
            "motion_checks": {"enum": motion},
            "timeout_ms": {"type": "integer", "minimum": RENDER_TIMEOUT_MIN_MS, "maximum": RENDER_TIMEOUT_MAX_MS},
        },
    });
    if let Some(about) = tool["description"].as_str() {
        tool["description"] = json!(format!("{about}; render: true answers with that picture in the same call, and fix sends a refused list again with only its corrections"));
    }
    let Some(schema) = tool.get_mut("inputSchema") else { return };
    if let Some(props) = schema["properties"].as_object_mut() {
        props.insert("render".into(), json!({
            "description": "Also picture what the list changed, in this same call: design.render's picture and issues of the outermost nodes it added, changed or moved (since_rev: its prev_rev), or of the nodes or page named here. true, or design.render's options; boxes only when boxes_limit is given. If the picture fails, the edits still apply and the answer says why.",
            "anyOf": [{"type": "boolean"}, options],
        }));
        props.insert("fix".into(), json!({
            "description": "In place of ops: send again the list design.apply last refused for this design in this session, each edit given here put in place by its index in that list ({\"63\": {\"op\": \"update\", …}}), the rest as sent. {} sends it again as it was (after design.stale, with a new base_rev). Still all or none.",
            "type": "object",
            "additionalProperties": {"type": "object"},
        }));
        props.insert("drop".into(), json!({
            "description": "With fix: take these edits, by their index in the refused list, out of it.",
            "type": "array",
            "items": {"type": "integer", "minimum": 0},
        }));
    }
    if let Some(required) = schema["required"].as_array_mut() {
        required.retain(|field| field != "ops");
    }
    lean_edits(schema);
}

/// What `ops` says once its fields' own prose is gone: where that prose is.
const EDIT_FIELDS_ELSEWHERE: &str = " Each edit's fields are named and typed here; what each one does is in the design-canvas skill, and bus.schema {\"op\":\"design.apply\"} has every field's description. An icon's name: design.icon.list finds it.";

/// design.apply's input schema with every field's names, types, enums and limits but not the
/// prose under each edit's fields: that prose was 40 KB of a 61 KB tool, read whole each time a
/// session loads the tool, and it is what the design-canvas skill teaches (which an agent loads
/// before drawing). Each edit's own description stays; the engine's `bus.schema` is unchanged.
fn lean_edits(schema: &mut Value) {
    if let Some(ops) = schema.pointer_mut("/properties/ops") {
        if let Some(about) = ops["description"].as_str() {
            ops["description"] = json!(format!("{about}{EDIT_FIELDS_ELSEWHERE}"));
        }
        for edit in ops.pointer_mut("/items/oneOf").and_then(Value::as_array_mut).into_iter().flatten() {
            if let Some(fields) = edit.get_mut("properties").and_then(Value::as_object_mut) {
                fields.values_mut().for_each(without_descriptions);
            }
        }
    }
    if let Some(defs) = schema.get_mut("$defs").and_then(Value::as_object_mut) {
        defs.values_mut().for_each(without_descriptions);
    }
}

/// `schema` without a `description` anywhere in it, nor a number's `format` (`double`, `uint32`:
/// its type and limits say all an agent can use); a field that is itself named `description` or
/// `format` (a key of `properties`) stays. A list of very many values (the icons' names, which
/// `design.icon.list` finds by what they mean) goes too.
fn without_descriptions(schema: &mut Value) {
    match schema {
        Value::Object(map) => {
            map.remove("description");
            map.remove("format");
            if map.get("enum").and_then(Value::as_array).is_some_and(|values| values.len() > 40) {
                map.remove("enum");
            }
            for (key, value) in map.iter_mut() {
                match (key.as_str(), value) {
                    ("properties" | "patternProperties", Value::Object(fields)) => fields.values_mut().for_each(without_descriptions),
                    (_, value) => without_descriptions(value),
                }
            }
        }
        Value::Array(items) => items.iter_mut().for_each(without_descriptions),
        _ => {}
    }
}

/// design.draw's tool: what it drew comes back as a picture unless `look` says not to.
pub(crate) fn extend_draw(tool: &mut Value) {
    if let Some(props) = tool.get_mut("inputSchema").and_then(|schema| schema["properties"].as_object_mut()) {
        props.insert("look".into(), json!({
            "description": "The picture of what was drawn, and its layout issues, come back with the answer. false for no picture; or design.render's options, such as {\"max_side\": 900}.",
            "anyOf": [{"type": "boolean"}, {"type": "object"}],
        }));
    }
}

/// design.draw's answer in a chat, with what a link in the reply to what it drew is
/// (`relay_chat::links`): alone on a line it is a card there, with a picture and the key to the
/// Design tab.
pub(crate) fn with_link(mut drawn: Value) -> Value {
    let layer = drawn["ids"][0].as_str().map(|id| format!("/{id}")).unwrap_or_default();
    if let Some(design) = drawn["design_id"].as_i64() {
        drawn["link"] = json!(format!("relay:design/{design}{layer}"));
    }
    drawn
}

/// design.draw's `look` taken out of its arguments: design.render's options for the picture of
/// what it drew, `None` when the caller wants none.
pub(crate) fn look(arguments: &mut Value) -> Result<Option<Map<String, Value>>, String> {
    match arguments.as_object_mut().and_then(|args| args.remove("look")) {
        None | Some(Value::Null) | Some(Value::Bool(true)) => Ok(Some(Map::new())),
        Some(Value::Bool(false)) => Ok(None),
        Some(Value::Object(options)) => Ok(Some(options)),
        Some(other) => Err(format!("look: give false or design.render's options, not {other}")),
    }
}

/// design.apply's arguments made the op's own: `render` taken out and returned (`None` when not
/// asked for), and with `fix` or `drop`, `ops` rebuilt from the list last refused. The text for
/// the model when they do not fit together.
pub(crate) fn prepare(arguments: &mut Value) -> Result<Option<Map<String, Value>>, String> {
    let Some(args) = arguments.as_object_mut() else { return Ok(None) };
    let render = match args.remove("render") {
        None | Some(Value::Null) | Some(Value::Bool(false)) => None,
        Some(Value::Bool(true)) => Some(Map::new()),
        Some(Value::Object(options)) => Some(options),
        Some(other) => return Err(format!("render: give true or design.render's options, not {other}")),
    };
    // As `unstring` takes them: an object or a list a model sent as the string of its JSON.
    let parsed = |v: Option<Value>| match v {
        Some(Value::String(text)) => serde_json::from_str(&text).ok().or(Some(Value::String(text))),
        other => other,
    };
    let (fix, drop) = (parsed(args.remove("fix")), parsed(args.remove("drop")));
    if fix.is_none() && drop.is_none() {
        if !args.contains_key("ops") {
            return Err("give ops, or fix to correct the list design.apply last refused".into());
        }
        return Ok(render);
    }
    if args.contains_key("ops") {
        return Err("give ops or fix, not both: fix corrects the list design.apply last refused".into());
    }
    let fix = match fix {
        None => Map::new(),
        Some(Value::Object(fix)) => fix,
        Some(other) => return Err(format!("fix: an object of corrected edits by index ({{\"63\": {{…}}}}), not {other}")),
    };
    let drop: Vec<u64> = match drop {
        None => Vec::new(),
        Some(Value::Array(items)) => items.iter().map(|v| v.as_u64().ok_or_else(|| format!("drop: indexes, not {v}"))).collect::<Result<_, _>>()?,
        Some(other) => return Err(format!("drop: a list of indexes, not {other}")),
    };
    let design = args.get("design_id").and_then(Value::as_i64).ok_or("fix: give the design_id of the list refused")?;
    let refused = REFUSED.lock().unwrap_or_else(PoisonError::into_inner).iter().find(|(id, _)| *id == design).map(|(_, ops)| ops.clone());
    let Some(refused) = refused else {
        return Err(format!("fix: no list of design {design} was refused in this session; send ops"));
    };
    args.insert("ops".into(), Value::Array(rebuild(&refused, &fix, &drop)?));
    Ok(render)
}

/// `refused` with each edit `fix` names (by its index there) in its place and the ones `drop`
/// names taken out.
fn rebuild(refused: &[Value], fix: &Map<String, Value>, drop: &[u64]) -> Result<Vec<Value>, String> {
    let index = |key: &str| key.parse::<usize>().ok().filter(|at| *at < refused.len());
    let mut ops = refused.to_vec();
    for (key, edit) in fix {
        let at = index(key).ok_or_else(|| format!("fix: {key:?} is not an index of the refused list (0 to {})", refused.len().saturating_sub(1)))?;
        ops[at] = edit.clone();
    }
    if let Some(far) = drop.iter().find(|at| **at as usize >= refused.len()) {
        return Err(format!("drop: {far} is not an index of the refused list (0 to {})", refused.len().saturating_sub(1)));
    }
    let kept: Vec<Value> = ops.into_iter().enumerate().filter(|(at, _)| !drop.contains(&(*at as u64))).map(|(_, op)| op).collect();
    if kept.is_empty() {
        return Err("drop: that takes out every edit; nothing is left to send".into());
    }
    Ok(kept)
}

/// The engine refused the list `arguments` sent: keep it for a `fix`, and say in the refusal
/// how to send only the corrections.
pub(crate) fn refused(arguments: &Value, error: &mut Value) {
    let (Some(design), Some(ops)) = (arguments.get("design_id").and_then(Value::as_i64), arguments.get("ops").and_then(Value::as_array)) else {
        return;
    };
    if ops.len() < 2 {
        return;
    }
    let mut kept = REFUSED.lock().unwrap_or_else(PoisonError::into_inner);
    kept.retain(|(id, _)| *id != design);
    kept.push((design, ops.clone()));
    let at = error.pointer("/details/index").and_then(Value::as_u64).map_or_else(|| "<index>".to_string(), |at| at.to_string());
    let others = ops.len() - 1;
    error["resend"] = json!(format!(
        "Send only the corrections: design.apply {{\"design_id\": {design}, \"fix\": {{\"{at}\": <the edit, corrected>}}}} (or \"drop\": [{at}]); the other {others} edits are kept here and still apply all or none. After design.stale: \"fix\": {{}} with the new base_rev."
    ));
}

/// A list of `design` applied: nothing of it is left to fix.
pub(crate) fn applied(design: Option<i64>) {
    if let Some(design) = design {
        REFUSED.lock().unwrap_or_else(PoisonError::into_inner).retain(|(id, _)| *id != design);
    }
}

/// The design.render payload that pictures what an applied list did: the options asked for, on
/// its design, of what changed after its `prev_rev` unless nodes are named, and without boxes
/// unless a `boxes_limit` is given.
pub(crate) fn render_payload(mut options: Map<String, Value>, applied: &Value) -> Value {
    options.insert("design_id".into(), applied["design_id"].clone());
    if !options.contains_key("nodes") {
        options.insert("since_rev".into(), applied["prev_rev"].clone());
    }
    options.entry("boxes_limit").or_insert(json!(0));
    Value::Object(options)
}

/// Below this many picture pixels a page px, a picture's words cannot be read: 13 px text is
/// under 8.
const READABLE: f64 = 0.6;
/// Most screens pictured again on their own after one picture that shows them too small.
pub(crate) const CLOSER_MAX: usize = 6;

/// A picture that came out too small to read its words, and what it was asked of.
pub(crate) struct Closer<'a> {
    asked: &'a Value,
    pub page: &'a Value,
    pub scale: f64,
}

impl<'a> Closer<'a> {
    /// `None` for a picture that reads, a contact sheet, or no picture.
    pub(crate) fn of(asked: &'a Value, shown: &'a Value) -> Option<Closer<'a>> {
        let scale = shown["scale"].as_f64().filter(|scale| *scale < READABLE)?;
        (shown.pointer("/png/path").is_some_and(Value::is_string) && asked["frames"].is_null()).then_some(Closer { asked, page: &shown["page"], scale })
    }

    /// Whether the caller set the size: their choice stands, and the screens are only named.
    pub(crate) fn sized(&self) -> bool {
        !self.asked["scale"].is_null() || !self.asked["max_side"].is_null()
    }

    /// The screens of the page it shows that read larger on their own: the frames straight on it
    /// that are not hidden, in the design's order, each as its id and its name. `nodes` are the
    /// page's; `changed` the ids a `since_rev` picture was of.
    pub(crate) fn screens(&self, nodes: &[Value], changed: Option<&[Value]>) -> Vec<(String, Option<String>)> {
        let page = self.page.as_str().unwrap_or_default();
        let parents: HashMap<&str, &str> = nodes.iter().filter_map(|n| Some((n["id"].as_str()?, n["parent"].as_str()?))).collect();
        // What the picture was of, each as the layer straight on the page it is in; the whole
        // page when it names none, or when the page itself changed.
        let asked = self.asked["nodes"].as_array().map(Vec::as_slice).or(changed).unwrap_or_default();
        let ids = || asked.iter().filter_map(Value::as_str);
        let of: HashSet<&str> = ids().filter_map(|id| {
            std::iter::successors(Some(id), |id| parents.get(id).copied()).take(nodes.len() + 1).find(|id| parents.get(id) == Some(&page))
        }).collect();
        let whole = of.is_empty() || ids().any(|id| id == page);
        nodes.iter()
            .filter(|n| n["parent"] == *self.page && n["kind"] == "frame" && n["hidden"] != true)
            .filter(|n| whole || n["id"].as_str().is_some_and(|id| of.contains(id)))
            .filter(|n| {
                let side = n["w"].as_f64().unwrap_or(0.0).max(n["h"].as_f64().unwrap_or(0.0));
                side <= 0.0 || (f64::from(RENDER_SIDE_DEFAULT) / side).min(1.0) > self.scale * 1.25
            })
            .filter_map(|n| Some((n["id"].as_str()?.to_string(), n["name"].as_str().map(str::to_string))))
            .collect()
    }

    /// The design.render payload of one of its screens.
    pub(crate) fn one(&self, id: &str) -> Value {
        let mut ask = json!({"design_id": self.asked["design_id"], "nodes": [id], "boxes_limit": 0});
        if !self.asked["at_ms"].is_null() {
            ask["at_ms"] = self.asked["at_ms"].clone();
        }
        ask
    }

    /// The line that names `screens` no picture of their own came for; `None` when there are none.
    pub(crate) fn rest(&self, screens: &[(String, Option<String>)]) -> Option<String> {
        let names: Vec<String> = screens.iter().take(RENDER_NODES_MAX).map(|(id, _)| json!(id).to_string()).collect();
        (!names.is_empty()).then(|| format!(
            "At scale {:.2} small words cannot be read. For a readable picture, call design.render with \"nodes\" of one of: {}.",
            self.scale, names.join(", ")))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn edits(n: usize) -> Vec<Value> {
        (0..n).map(|i| json!({"op": "update", "id": format!("n{i}"), "set": {"text": i}})).collect()
    }

    #[test]
    fn a_draw_is_looked_at_unless_it_says_not_to() {
        let mut args = json!({"design_id": 3, "markup": "<frame/>"});
        assert_eq!(look(&mut args), Ok(Some(Map::new())));
        let mut args = json!({"design_id": 3, "markup": "<frame/>", "look": {"max_side": 900}});
        assert_eq!(look(&mut args).unwrap().unwrap()["max_side"], 900);
        assert!(args.get("look").is_none(), "the engine never sees it");
        let mut args = json!({"design_id": 3, "markup": "<frame/>", "look": false});
        assert_eq!(look(&mut args), Ok(None));
        assert!(look(&mut json!({"look": "yes"})).is_err());
    }

    #[test]
    fn render_comes_out_of_the_ops_arguments() {
        let mut args = json!({"design_id": 3, "ops": edits(1), "render": true});
        assert_eq!(prepare(&mut args), Ok(Some(Map::new())));
        assert!(args.get("render").is_none(), "the engine never sees it");
        let mut args = json!({"design_id": 3, "ops": edits(1), "render": {"max_side": 900}});
        assert_eq!(prepare(&mut args).unwrap().unwrap()["max_side"], 900);
        let mut args = json!({"design_id": 3, "ops": edits(1), "render": false});
        assert_eq!(prepare(&mut args), Ok(None));
        assert!(prepare(&mut json!({"design_id": 3})).unwrap_err().starts_with("give ops"));
    }

    #[test]
    fn what_changed_is_pictured_without_boxes() {
        let applied = json!({"design_id": 3, "rev": 9, "prev_rev": 8});
        assert_eq!(render_payload(Map::new(), &applied), json!({"design_id": 3, "since_rev": 8, "boxes_limit": 0}));
        let named = json!({"nodes": ["card"], "boxes_limit": 50}).as_object().unwrap().clone();
        assert_eq!(render_payload(named, &applied), json!({"design_id": 3, "nodes": ["card"], "boxes_limit": 50}));
    }

    /// A page of several screens is pictured too small to read: which of them are pictured again.
    #[test]
    fn a_small_picture_names_its_screens() {
        let shown = json!({"page": "p", "scale": 0.31, "png": {"path": "/x.png"}});
        let frame = |id: &str, parent: &str, w: u32, h: u32| json!({"id": id, "parent": parent, "kind": "frame", "name": id.to_uppercase(), "w": w, "h": h});
        let mut nodes = vec![json!({"id": "p", "kind": "page"})];
        nodes.extend(["a", "b", "c"].map(|id| frame(id, "p", 1440, 900)));
        nodes.push(frame("long", "p", 1440, 6000));
        nodes.push(json!({"id": "note", "parent": "p", "kind": "sticky", "w": 200, "h": 200}));
        nodes.push(json!({"id": "gone", "parent": "p", "kind": "frame", "hidden": true}));
        nodes.extend([frame("card", "b", 300, 200), frame("row", "card", 300, 40)]);
        let ids = |asked: Value, changed: Option<Value>| -> Vec<String> {
            let changed = changed.as_ref().and_then(Value::as_array).map(Vec::as_slice);
            Closer::of(&asked, &shown).unwrap().screens(&nodes, changed).into_iter().map(|(id, _)| id).collect()
        };
        assert_eq!(ids(json!({"design_id": 1}), None), ["a", "b", "c"], "one too long to read larger alone, a note and a hidden one are not");
        assert_eq!(ids(json!({"design_id": 1, "nodes": ["c", "row"]}), None), ["b", "c"]);
        assert_eq!(ids(json!({"design_id": 1, "since_rev": 3}), Some(json!(["card", "a"]))), ["a", "b"]);
        assert_eq!(ids(json!({"design_id": 1, "since_rev": 3}), Some(json!(["p", "a"]))), ["a", "b", "c"], "the page is new");
        assert_eq!(ids(json!({"design_id": 1, "since_rev": 3}), Some(json!([]))), ["a", "b", "c"], "only a colour changed");

        let asked = json!({"design_id": 1, "at_ms": 400});
        let closer = Closer::of(&asked, &shown).unwrap();
        assert_eq!(closer.one("a"), json!({"design_id": 1, "nodes": ["a"], "boxes_limit": 0, "at_ms": 400}));
        assert!(!closer.sized() && Closer::of(&json!({"max_side": 900}), &shown).unwrap().sized());
        assert_eq!(closer.rest(&[("a".into(), None), ("b".into(), None)]).unwrap(),
            "At scale 0.31 small words cannot be read. For a readable picture, call design.render with \"nodes\" of one of: \"a\", \"b\".");
        assert_eq!(closer.rest(&[]), None);

        for (asked, shown) in [
            (json!({}), json!({"page": "p", "scale": 0.8, "png": {"path": "/x.png"}})),
            (json!({"png": false}), json!({"page": "p", "scale": 0.3, "png": null})),
            (json!({"frames": 6}), shown.clone()),
        ] {
            assert!(Closer::of(&asked, &shown).is_none(), "{asked}");
        }
    }

    #[test]
    fn what_was_drawn_comes_with_its_link() {
        assert_eq!(with_link(json!({"design_id": 3, "ids": ["desk", "lamp"]}))["link"], "relay:design/3/desk");
        assert_eq!(with_link(json!({"design_id": 3, "ids": []}))["link"], "relay:design/3");
        assert!(with_link(json!({"dry_run": true})).get("link").is_none());
    }

    #[test]
    fn a_refused_list_is_fixed_by_index() {
        let mut error = json!({"code": "design.node_invalid", "details": {"index": 63}});
        let sent = json!({"design_id": 41, "ops": edits(118)});
        refused(&sent, &mut error);
        assert!(error["resend"].as_str().unwrap().contains(r#""fix": {"63": <the edit, corrected>}"#), "{error}");
        assert!(error["resend"].as_str().unwrap().contains("the other 117 edits"));
        let corrected = json!({"op": "update", "id": "n63", "set": {"text": "ok"}});
        let mut args = json!({"design_id": 41, "fix": {"63": corrected}, "drop": [2], "base_rev": 5});
        assert_eq!(prepare(&mut args), Ok(None));
        let ops = args["ops"].as_array().unwrap();
        assert_eq!(ops.len(), 117);
        assert_eq!(ops[62], corrected, "index 63 of the refused list, one earlier for the drop");
        assert_eq!(ops[2]["id"], "n3");
        assert_eq!(args["base_rev"], 5, "the rest of the payload is as sent");
        // Wrong indexes, both ops and fix, and a design with nothing refused, are said.
        assert!(prepare(&mut json!({"design_id": 41, "fix": {"118": {}}})).unwrap_err().contains("0 to 117"));
        assert!(prepare(&mut json!({"design_id": 41, "fix": {}, "ops": edits(1)})).unwrap_err().starts_with("give ops or fix"));
        assert!(prepare(&mut json!({"design_id": 7, "fix": {}})).unwrap_err().contains("no list of design 7"));
        // Once a list of the design applies, nothing is left to fix.
        applied(Some(41));
        assert!(prepare(&mut json!({"design_id": 41, "fix": {}})).is_err());
    }

    #[test]
    fn the_tool_takes_render_and_fix_and_ops_is_optional() {
        let mut tool = json!({"inputSchema": {"type": "object", "properties": {"design_id": {}, "ops": {}}, "required": ["design_id", "ops"]}});
        extend_tool(&mut tool);
        let props = tool["inputSchema"]["properties"].as_object().unwrap();
        assert!(props.contains_key("render") && props.contains_key("fix") && props.contains_key("drop"));
        assert_eq!(tool["inputSchema"]["required"], json!(["design_id"]));
        assert_eq!(props["render"]["anyOf"][1]["properties"]["motion_checks"]["enum"], json!(["frames", "end", "off"]));
    }

    #[test]
    fn the_tool_names_every_field_without_its_prose() {
        let engine = relay_bus::schema::render_op(<relay_bus::ops::design::Apply as relay_bus::Op>::NAME).unwrap()["payload"].clone();
        let mut tool = json!({"description": "Edit a design", "inputSchema": crate::units::agent_schema(&engine)});
        extend_tool(&mut tool);
        let bytes = serde_json::to_string(&tool).unwrap().len();
        assert!(bytes < 28 * 1024, "design.apply's tool is {bytes} bytes: was 61 KB with its fields' prose");
        let node = |schema: &Value| schema.pointer("/properties/ops/items/oneOf/0/properties/node/properties").and_then(Value::as_object).unwrap().clone();
        let (lean, full) = (node(&tool["inputSchema"]), node(&engine));
        assert_eq!(lean.keys().collect::<Vec<_>>(), full.keys().collect::<Vec<_>>(), "every node field is still named");
        assert!(lean.values().all(|field| field.get("description").is_none()));
        assert_eq!(lean["id"]["pattern"], full["id"]["pattern"], "limits stay");
        let ops = &tool["inputSchema"]["properties"]["ops"];
        assert!(ops["description"].as_str().unwrap().ends_with(EDIT_FIELDS_ELSEWHERE));
        assert!(ops["items"]["oneOf"].as_array().unwrap().iter().all(|edit| edit["description"].is_string()), "each edit still says what it does");
        assert!(tool["inputSchema"]["properties"]["render"]["description"].is_string());
        assert!(tool["inputSchema"].to_string().contains(r#""space_evenly""#), "a short list of values stays");
        assert!(!tool["inputSchema"].to_string().contains(r#""chevron-down""#), "the icons' names go");
        // A field named `description` is a field, not prose.
        let mut schema = json!({"properties": {"description": {"type": "string", "description": "prose"}}, "description": "prose"});
        without_descriptions(&mut schema);
        assert_eq!(schema, json!({"properties": {"description": {"type": "string"}}}));
    }
}

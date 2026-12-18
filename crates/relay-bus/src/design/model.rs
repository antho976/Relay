//! A frame's `model`: a 3D object said as a few solid parts (or a stored `.glb` or `.stl` file),
//! which each canvas draws in the frame, turned to be seen from any side or flat as front, side
//! and top. The geometry and the drawing are `relay_solid`; this is the data and its rules.
//!
//! Y is up, X to the right, Z towards the person, in units of the maker's choosing (a chair's
//! centimetres). A part stands on its `at`: the middle of its underside, so a seat `at` 45 rests on
//! legs 45 high.

use super::{color_ref, nearest, obj_vec, parse_color, valid_id};
use schemars::JsonSchema;
use serde::{Deserialize, Serialize};
use serde_json::{json, Map, Value};

/// Most parts a model is written with (groups and what they hold), the most it comes to once
/// each `mirror` and `around` is drawn (its groups counted apart), and how deep groups go.
pub const MAX_PARTS: usize = 500;
pub const MAX_DRAWN: usize = 4_000;
const MAX_NESTED: usize = 8;
/// Most points one part's outline has.
pub const MAX_OUTLINE: usize = 512;
/// The furthest a number of a model reaches from 0.
const FAR: f64 = 1e6;
/// The least side a sized part has.
const LEAST_SIDE: f64 = 1e-6;

/// `size` as it is written: a side a model was stored with when any above 0 was taken, below
/// [`LEAST_SIDE`], at that least, as it was drawn. Read, it is what was stored, and a side a caller
/// sends that small is still refused ([`Model::check`]); written back, it is one the check takes,
/// so every edit of a node holding it (a move, a rename, an undo) does not fail on what it left.
fn floored<S: serde::Serializer>(size: &Option<[f64; 3]>, s: S) -> Result<S::Ok, S::Error> {
    size.map(|size| size.map(|n| if n > 0. && n < LEAST_SIDE { LEAST_SIDE } else { n })).serialize(s)
}

/// What a part is.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize, JsonSchema)]
#[serde(rename_all = "snake_case")]
#[schemars(rename = "DesignSolidShape")]
pub enum Shape {
    Box,
    /// A round column; `top` narrows it.
    Cylinder,
    Cone,
    Sphere,
    /// A ring lying flat, as thick as it is high.
    Ring,
    /// `points` (radius and height pairs) turned round the upright axis: a vase, a lamp, a cup.
    Lathe,
    /// `points` (x and y pairs, seen from the front) cut out of a sheet `depth` thick.
    Extrude,
    /// A round bar, `tube` thick, along `points` (x, y, z).
    Pipe,
    /// `parts` moved, turned and repeated as one.
    Group,
}

impl Shape {
    pub const ALL: [Shape; 9] = [Shape::Box, Shape::Cylinder, Shape::Cone, Shape::Sphere, Shape::Ring, Shape::Lathe, Shape::Extrude, Shape::Pipe, Shape::Group];

    pub fn name(self) -> &'static str {
        match self {
            Shape::Box => "box",
            Shape::Cylinder => "cylinder",
            Shape::Cone => "cone",
            Shape::Sphere => "sphere",
            Shape::Ring => "ring",
            Shape::Lathe => "lathe",
            Shape::Extrude => "extrude",
            Shape::Pipe => "pipe",
            Shape::Group => "group",
        }
    }

    /// The shape a tag names, by its own name or one often written for it.
    pub fn of(tag: &str) -> Option<Shape> {
        Shape::ALL.into_iter().find(|shape| shape.name() == tag).or(match tag {
            "cube" | "cuboid" | "block" => Some(Shape::Box),
            "cyl" | "disc" | "disk" => Some(Shape::Cylinder),
            "ball" | "ellipsoid" => Some(Shape::Sphere),
            "torus" | "donut" => Some(Shape::Ring),
            "revolve" => Some(Shape::Lathe),
            "prism" | "shape" => Some(Shape::Extrude),
            "tube" | "bar" | "sweep" => Some(Shape::Pipe),
            "g" | "parts" => Some(Shape::Group),
            _ => None,
        })
    }
}

/// The axes a part is repeated across.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize, JsonSchema)]
#[serde(rename_all = "snake_case")]
#[schemars(rename = "DesignSolidMirror")]
pub enum Mirror {
    /// Left and right.
    X,
    /// Front and back.
    Z,
    /// All four corners.
    Xz,
}

/// How a model is first shown.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Default, Serialize, Deserialize, JsonSchema)]
#[serde(rename_all = "snake_case")]
#[schemars(rename = "DesignModelView")]
pub enum ModelView {
    /// In depth, from `turn` and `tilt`.
    #[default]
    #[serde(rename = "3d")]
    Solid,
    /// Flat: front, side and top together, each with its sizes.
    #[serde(rename = "2d")]
    Flat,
    Front,
    Side,
    Top,
}

/// One solid of a model: `{"shape": "box", "id": "seat", "size": [40, 4, 40], "at": [0, 45, 0], "color": "#8B5A2B"}`.
#[derive(Debug, Clone, PartialEq, Serialize, Deserialize, JsonSchema)]
#[serde(deny_unknown_fields)]
#[schemars(rename = "DesignSolid")]
pub struct Solid {
    pub shape: Shape,
    /// What an edit and the person's pick name it by.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub id: Option<String>,
    /// Width, height and depth of a box, cylinder, cone, sphere or ring.
    #[serde(default, skip_serializing_if = "Option::is_none", serialize_with = "floored")]
    pub size: Option<[f64; 3]>,
    /// Where the middle of its underside stands (default 0, 0, 0).
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub at: Option<[f64; 3]>,
    /// Degrees about x, then y, then z, round its own middle (a group's: round its 0, 0, 0).
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub turn: Option<[f64; 3]>,
    /// Default: its group's, else a light grey.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub color: Option<String>,
    /// A box's or cylinder's rounded edges: their radius.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub round: Option<f64>,
    /// How wide a cylinder's top is, as a share of its foot (default 1).
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub top: Option<f64>,
    /// A pipe's thickness, across.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub tube: Option<f64>,
    /// An extrude's thickness.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub depth: Option<f64>,
    /// A lathe's `[radius, y]`, an extrude's `[x, y]` or a pipe's `[x, y, z]`.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    #[schemars(length(min = 2, max = MAX_OUTLINE))]
    pub points: Option<Vec<Vec<f64>>>,
    /// Its points joined by a curve.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub smooth: Option<bool>,
    /// Drawn again across an axis: a chair's four legs are one with `xz`.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub mirror: Option<Mirror>,
    /// Drawn this many times round the upright axis, 2 to 64.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    #[schemars(range(min = 2, max = 64))]
    pub around: Option<u32>,
    /// What a group holds.
    #[serde(default, skip_serializing_if = "Vec::is_empty", deserialize_with = "obj_vec")]
    pub parts: Vec<Solid>,
}

/// A 3D object a frame shows: `{"parts": [{"shape": "box", "size": [40, 4, 40]}]}`.
#[derive(Debug, Clone, Default, PartialEq, Serialize, Deserialize, JsonSchema)]
#[serde(deny_unknown_fields)]
#[schemars(rename = "DesignModel")]
pub struct Model {
    #[serde(default, skip_serializing_if = "Vec::is_empty", deserialize_with = "obj_vec")]
    #[schemars(length(max = MAX_PARTS))]
    pub parts: Vec<Solid>,
    /// A `.glb` or `.stl` file `design.asset.add` stored, shown with the parts.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub src: Option<String>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub view: Option<ModelView>,
    /// Degrees the 3D view is turned round it (default 30; 0 is its front) and looks down on it
    /// (default 20).
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub turn: Option<f64>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub tilt: Option<f64>,
    /// Which of the file's movements it is seen in until the person plays another: one of the
    /// `clips` design.asset.add told. Still, it is that one's beginning; left out, it stands.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub clip: Option<String>,
}

/// The longest name of a clip.
const MAX_CLIP: usize = 200;

/// A stored 3D file's name, as `design.asset.add` gives it.
pub fn valid_model_src(src: &str) -> bool {
    src.split_once('.').is_some_and(|(stem, ext)| (16..=64).contains(&stem.len()) && stem.bytes().all(|b| b.is_ascii_hexdigit()) && matches!(ext, "glb" | "stl"))
}

impl Solid {
    pub fn new(shape: Shape) -> Solid {
        Solid { shape, id: None, size: None, at: None, turn: None, color: None, round: None, top: None, tube: None, depth: None, points: None, smooth: None, mirror: None, around: None, parts: Vec::new() }
    }

    /// How many times it is drawn where it stands.
    fn copies(&self) -> usize {
        let mirrored = match self.mirror {
            None => 1,
            Some(Mirror::X | Mirror::Z) => 2,
            Some(Mirror::Xz) => 4,
        };
        mirrored * self.around.unwrap_or(1).max(1) as usize
    }

    fn check(&self, path: &str) -> Result<(), String> {
        let name = self.shape.name();
        if let Some(id) = self.id.as_deref().filter(|id| !valid_id(id)) {
            return Err(format!("{path}.id: {id:?}: use 1 to 64 letters, digits, '-', '_', '.' or ':'"));
        }
        let sized = matches!(self.shape, Shape::Box | Shape::Cylinder | Shape::Cone | Shape::Sphere | Shape::Ring);
        let outlined = match self.shape {
            Shape::Lathe => Some((2, 2, "radius and height pairs")),
            Shape::Extrude => Some((2, 3, "x and y pairs, three or more")),
            Shape::Pipe => Some((3, 2, "x, y and z of each point")),
            _ => None,
        };
        // What the shape is made from is there, and nothing that would be read and not drawn.
        for (field, given, takes) in [
            ("size", self.size.is_some(), sized), ("points", self.points.is_some(), outlined.is_some()), ("smooth", self.smooth.is_some(), outlined.is_some()),
            ("round", self.round.is_some(), matches!(self.shape, Shape::Box | Shape::Cylinder)), ("top", self.top.is_some(), self.shape == Shape::Cylinder),
            ("tube", self.tube.is_some(), self.shape == Shape::Pipe), ("depth", self.depth.is_some(), self.shape == Shape::Extrude),
            ("parts", !self.parts.is_empty(), self.shape == Shape::Group),
        ] {
            if given && !takes {
                return Err(format!("{path}.{field}: a {name} takes no {field}"));
            }
        }
        let missing = match self.shape {
            _ if sized && self.size.is_none() => Some("size (width, height, depth)"),
            Shape::Extrude if self.depth.is_none() => Some("depth"),
            Shape::Pipe if self.tube.is_none() => Some("tube (how thick it is)"),
            _ if outlined.is_some() && self.points.is_none() => Some("points"),
            _ => None,
        };
        if let Some(missing) = missing {
            return Err(format!("{path}: a {name} needs {missing}"));
        }
        for (field, v) in [("size", self.size), ("at", self.at), ("turn", self.turn)] {
            if v.is_some_and(|v| v.iter().any(|n| !n.is_finite() || n.abs() > FAR)) {
                return Err(format!("{path}.{field}: three numbers within ±{FAR}"));
            }
        }
        // As small as a tube or a depth may be: smaller, a side was nothing once drawn, and its
        // shape's depth over its width without end.
        if self.size.is_some_and(|size| size.iter().any(|n| *n < LEAST_SIDE)) {
            return Err(format!("{path}.size: width, height and depth of 0.000001 or more"));
        }
        for (field, v, least, most) in [("round", self.round, 0., FAR), ("top", self.top, 0., 20.), ("tube", self.tube, 1e-6, FAR), ("depth", self.depth, 1e-6, FAR)] {
            if v.is_some_and(|v| !(least..=most).contains(&v)) {
                return Err(format!("{path}.{field}: a number from {least} to {most}"));
            }
        }
        if let (Some(points), Some((each, least, what))) = (&self.points, outlined) {
            if !(least..=MAX_OUTLINE).contains(&points.len()) || points.iter().any(|p| p.len() != each || p.iter().any(|n| !n.is_finite() || n.abs() > FAR)) {
                return Err(format!("{path}.points: {what}, at most {MAX_OUTLINE}"));
            }
            if self.shape == Shape::Lathe && points.iter().any(|p| p[0] < 0.) {
                return Err(format!("{path}.points: a radius is 0 or more"));
            }
        }
        if self.around.is_some_and(|n| !(2..=64).contains(&n)) {
            return Err(format!("{path}.around: 2 to 64"));
        }
        if let Some(c) = self.color.as_deref().filter(|c| parse_color(c).is_none() && color_ref(c).is_none()) {
            return Err(format!("{path}.color: {c:?} is not #RGB, #RRGGBB or #RRGGBBAA, or a $name colour"));
        }
        Ok(())
    }
}

/// What [`walk`] gives a part to: the part, its place, how deep it is, how often it is drawn.
type Each<'f, 'a> = dyn FnMut(&'a Solid, &str, usize, usize) -> Result<(), String> + 'f;

/// Every part, groups before what they hold, with its place in the JSON.
fn walk<'a>(parts: &'a [Solid], path: &str, depth: usize, times: usize, each: &mut Each<'_, 'a>) -> Result<(), String> {
    for (i, part) in parts.iter().enumerate() {
        let path = format!("{path}parts[{i}]");
        let times = times.saturating_mul(part.copies());
        each(part, &path, depth, times)?;
        walk(&part.parts, &format!("{path}."), depth + 1, times, each)?;
    }
    Ok(())
}

impl Model {
    /// Its rules, each refusal starting with the field at fault (`model.parts[2].size: …`).
    pub fn check(&self) -> Result<(), String> {
        if self.parts.is_empty() && self.src.is_none() {
            return Err("model: give it parts (box, cylinder, cone, sphere, ring, lathe, extrude, pipe, group) or a src".into());
        }
        if let Some(src) = self.src.as_deref().filter(|src| !valid_model_src(src)) {
            return Err(format!("model.src: {src:?} is not a stored .glb or .stl file; store it with design.asset.add and use the src it returns"));
        }
        for (field, v) in [("turn", self.turn), ("tilt", self.tilt)] {
            if v.is_some_and(|v| !v.is_finite() || v.abs() > 3600.) {
                return Err(format!("model.{field}: degrees"));
            }
        }
        if self.clip.as_deref().is_some_and(|clip| clip.is_empty() || clip.len() > MAX_CLIP) {
            return Err(format!("model.clip: the name of one of the file's clips, at most {MAX_CLIP} bytes"));
        }
        let (mut written, mut drawn, mut grouped, mut ids) = (0, 0usize, 0usize, std::collections::HashSet::new());
        walk(&self.parts, "model.", 1, 1, &mut |part, path, depth, times| {
            written += 1;
            // A group is placed as often as what it holds, held or not: empty ones repeated
            // inside each other are places without end.
            let count = if part.shape == Shape::Group { &mut grouped } else { &mut drawn };
            *count = count.saturating_add(times);
            if depth > MAX_NESTED {
                return Err(format!("{path}: groups go at most {MAX_NESTED} deep"));
            }
            if let Some(id) = &part.id {
                if !ids.insert(id.as_str()) {
                    return Err(format!("{path}.id: {id:?} is another part's"));
                }
            }
            part.check(path)
        })?;
        if written > MAX_PARTS {
            return Err(format!("model.parts: {written} of them; a model is written with at most {MAX_PARTS}. Repeat parts with mirror and around, or place a .glb file"));
        }
        if drawn > MAX_DRAWN {
            return Err(format!("model.parts: {drawn} parts once each mirror and around is drawn; at most {MAX_DRAWN}"));
        }
        // Twice the parts: a grid of groups in groups is placed a little more often than it draws.
        if grouped > 2 * MAX_DRAWN {
            return Err(format!("model.parts: its groups are placed {grouped} times once each mirror and around is drawn; at most {}", 2 * MAX_DRAWN));
        }
        Ok(())
    }

    /// Every `$name` colour, in the order the parts are written.
    pub(super) fn color_names(&self) -> Vec<&str> {
        let mut names = Vec::new();
        let _ = walk(&self.parts, "", 1, 1, &mut |part, _, _, _| {
            names.extend(part.color.as_deref().and_then(color_ref));
            Ok(())
        });
        names
    }

    /// Calls `fix` with each part's colour, open for writing.
    pub(super) fn each_color(&mut self, fix: &mut dyn FnMut(&mut Option<String>)) {
        fn down(parts: &mut [Solid], fix: &mut dyn FnMut(&mut Option<String>)) {
            for part in parts {
                fix(&mut part.color);
                down(&mut part.parts, fix);
            }
        }
        down(&mut self.parts, fix);
    }

    /// The part of this id, at any depth.
    pub fn part(&self, id: &str) -> Option<&Solid> {
        fn down<'a>(parts: &'a [Solid], id: &str) -> Option<&'a Solid> {
            parts.iter().find_map(|part| if part.id.as_deref() == Some(id) { Some(part) } else { down(&part.parts, id) })
        }
        down(&self.parts, id)
    }

    /// How many parts are written, groups aside.
    pub fn len(&self) -> usize {
        let mut count = 0;
        let _ = walk(&self.parts, "", 1, 1, &mut |part, _, _, _| {
            count += usize::from(part.shape != Shape::Group);
            Ok(())
        });
        count
    }

    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }
}

/// `set`'s `model` laid over the one a node has. `{"change": [...]}` changes the parts it names by
/// id and leaves the rest: each entry is a part's fields (only what it says is set, `null` takes a
/// field away), one with `"delete": true` takes the part out, and one whose id the model does not
/// have is added, last or in the group of the id `into`. Beside `change` the model's own fields
/// (`view`, `turn`, `tilt`, `src`, `clip`) are set the same way. Any other value is the model whole.
pub(super) fn changed(had: Option<&Value>, set: &Value) -> Result<Value, String> {
    let Some(asked) = set.as_object().filter(|set| set.contains_key("change")) else { return Ok(set.clone()) };
    let mut model = had.and_then(Value::as_object).cloned().unwrap_or_default();
    for (key, value) in asked.iter().filter(|(key, _)| *key != "change") {
        if value.is_null() {
            model.remove(key);
        } else {
            model.insert(key.clone(), value.clone());
        }
    }
    let list = asked["change"].as_array().ok_or("model.change: a list of parts, each with the id of the one it changes")?;
    let mut parts = model.remove("parts").and_then(|parts| if let Value::Array(parts) = parts { Some(parts) } else { None }).unwrap_or_default();
    for (i, entry) in list.iter().enumerate() {
        let entry = entry.as_object().ok_or_else(|| format!("model.change[{i}]: a part's fields"))?;
        let id = entry.get("id").and_then(Value::as_str).ok_or_else(|| format!("model.change[{i}]: give the id of the part it changes"))?;
        if entry.get("delete") == Some(&json!(true)) {
            if !take(&mut parts, id) {
                return Err(format!("model.change[{i}]: the model has no part {id:?}{}", like(&parts, id)));
            }
            continue;
        }
        let fields = entry.iter().filter(|(key, _)| *key != "into");
        match find(&mut parts, id) {
            Some(part) => {
                for (key, value) in fields {
                    if value.is_null() {
                        part.remove(key);
                    } else {
                        part.insert(key.clone(), value.clone());
                    }
                }
            }
            None => {
                let part = Value::Object(fields.filter(|(_, value)| !value.is_null()).map(|(key, value)| (key.clone(), value.clone())).collect());
                if part.get("shape").is_none() {
                    return Err(format!("model.change[{i}]: the model has no part {id:?}{}", like(&parts, id)));
                }
                match entry.get("into").and_then(Value::as_str) {
                    None => parts.push(part),
                    Some(group) => {
                        let holder = find(&mut parts, group).ok_or_else(|| format!("model.change[{i}].into: the model has no group {group:?}"))?;
                        match holder.entry("parts").or_insert_with(|| json!([])) {
                            Value::Array(inside) => inside.push(part),
                            _ => return Err(format!("model.change[{i}].into: {group:?} holds no parts")),
                        }
                    }
                }
            }
        }
    }
    model.insert("parts".into(), Value::Array(parts));
    Ok(Value::Object(model))
}

fn find<'a>(parts: &'a mut [Value], id: &str) -> Option<&'a mut Map<String, Value>> {
    for part in parts {
        if part["id"] == id {
            return part.as_object_mut();
        }
        if let Some(found) = part.get_mut("parts").and_then(Value::as_array_mut).and_then(|inside| find(inside, id)) {
            return Some(found);
        }
    }
    None
}

fn take(parts: &mut Vec<Value>, id: &str) -> bool {
    if let Some(at) = parts.iter().position(|part| part["id"] == id) {
        parts.remove(at);
        return true;
    }
    parts.iter_mut().filter_map(|part| part.get_mut("parts").and_then(Value::as_array_mut)).any(|inside| take(inside, id))
}

/// The id meant, when one is close.
fn like(parts: &[Value], id: &str) -> String {
    fn ids<'a>(parts: &'a [Value], out: &mut Vec<&'a str>) {
        for part in parts {
            out.extend(part["id"].as_str());
            ids(part["parts"].as_array().map(Vec::as_slice).unwrap_or_default(), out);
        }
    }
    let mut all = Vec::new();
    ids(parts, &mut all);
    match nearest(id, all.iter().copied()) {
        Some(near) => format!("; did you mean {near:?}?"),
        None if all.is_empty() => "; its parts have no ids".into(),
        None => format!("; it has {}", all.iter().take(20).copied().collect::<Vec<_>>().join(", ")),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn model(value: Value) -> Model {
        serde_json::from_value(value).unwrap()
    }

    #[test]
    fn a_model_says_what_is_wrong_with_it_by_its_part() {
        let why = |parts: Value| model(json!({"parts": parts})).check().unwrap_err();
        assert!(model(json!({})).check().unwrap_err().starts_with("model: give it parts"));
        assert_eq!(why(json!([{"shape": "box"}])), "model.parts[0]: a box needs size (width, height, depth)");
        assert_eq!(why(json!([{"shape": "box", "size": [1, 0, 1]}])), "model.parts[0].size: width, height and depth of 0.000001 or more");
        assert_eq!(why(json!([{"shape": "sphere", "size": [1e-30, 1, 1]}])), "model.parts[0].size: width, height and depth of 0.000001 or more");
        assert_eq!(why(json!([{"shape": "sphere", "size": [1, 1, 1], "round": 2}])), "model.parts[0].round: a sphere takes no round");
        assert_eq!(why(json!([{"shape": "group", "parts": [{"shape": "pipe", "points": [[0, 0, 0], [1, 1, 1]]}]}])), "model.parts[0].parts[0]: a pipe needs tube (how thick it is)");
        assert!(why(json!([{"shape": "extrude", "depth": 1, "points": [[0, 0], [1, 1]]}])).contains("three or more"));
        assert!(why(json!([{"shape": "box", "id": "a", "size": [1, 1, 1]}, {"shape": "box", "id": "a", "size": [1, 1, 1]}])).contains("another part's"));
        // A few words can stand for a great many parts: what is drawn is counted, not what is written.
        let deep = json!([{"shape": "group", "around": 64, "parts": [{"shape": "group", "around": 64, "parts": [{"shape": "box", "size": [1, 1, 1]}]}]}]);
        assert!(why(deep).contains("4096 parts once each mirror and around is drawn"));
        // Groups holding nothing count too: four of them, each in the last, would be 256^4 places.
        let empty = (0..4).fold(json!([]), |inside, _| json!([{"shape": "group", "around": 64, "mirror": "xz", "parts": inside}]));
        assert!(why(empty).contains("its groups are placed 4311810304 times"));
        // A grid of 63 by 63 boxes draws 3,969 and places its groups 4,032 times: it stands.
        let grid = json!([{"shape": "group", "around": 63, "parts": [{"shape": "group", "around": 63, "parts": [{"shape": "box", "size": [1, 1, 1]}]}]}]);
        assert!(model(json!({"parts": grid})).check().is_ok());
        assert!(model(json!({"src": "0123456789abcdef.glb"})).check().is_ok());
        assert!(model(json!({"src": "0123456789abcdef.png"})).check().is_err());
    }

    /// A frame stored when any side above 0 was taken, one of 1e-7, still moves, is renamed and
    /// has its other parts changed and undone, written back with that side at the least; a side
    /// that small sent now is refused.
    #[test]
    fn a_part_stored_below_the_least_side_stays_editable() {
        let set = |v: Value| v.as_object().unwrap().clone();
        let stored = crate::design::Node::read(json!({"kind": "frame", "id": "f", "parent": "p", "w": 100, "h": 100,
            "model": {"parts": [{"shape": "box", "id": "a", "size": [1e-7, 1, 1]}, {"shape": "sphere", "id": "b", "size": [1, 1, 1]}]}})).unwrap();
        let moved = stored.patched(&set(json!({"x": 5}))).unwrap();
        assert_eq!((moved.x, moved.model.as_ref().unwrap().parts[0].size), (5., Some([1e-6, 1., 1.])));
        assert!(stored.patched(&set(json!({"name": "Lid"}))).is_ok());
        let change = set(json!({"model": {"change": [{"id": "b", "color": "#000"}]}}));
        let changed = stored.patched(&change).unwrap();
        assert!(changed.patched(&stored.before(&change)).is_ok(), "its undo");
        for model in [json!({"change": [{"id": "a", "size": [1e-7, 1, 1]}]}), json!({"parts": [{"shape": "box", "size": [1e-7, 1, 1]}]})] {
            assert_eq!(stored.patched(&set(json!({"model": model}))).unwrap_err(), "model.parts[0].size: width, height and depth of 0.000001 or more");
        }
        assert!(stored.validate().is_err(), "read as it was stored");
    }

    #[test]
    fn a_change_names_its_parts_and_leaves_the_rest() {
        let had = json!({"view": "2d", "parts": [{"shape": "box", "id": "seat", "size": [40, 4, 40], "color": "#FFF"}, {"shape": "group", "id": "legs", "mirror": "xz", "parts": [{"shape": "box", "id": "leg", "size": [4, 45, 4]}]}]});
        let got = changed(Some(&had), &json!({"view": null, "turn": 10, "change": [
            {"id": "leg", "size": [3, 45, 3]}, {"id": "seat", "color": null}, {"id": "back", "shape": "box", "size": [40, 40, 3]}, {"id": "foot", "into": "legs", "shape": "sphere", "size": [5, 5, 5]}]})).unwrap();
        assert_eq!(got, json!({"turn": 10, "parts": [{"shape": "box", "id": "seat", "size": [40, 4, 40]},
            {"shape": "group", "id": "legs", "mirror": "xz", "parts": [{"shape": "box", "id": "leg", "size": [3, 45, 3]}, {"id": "foot", "shape": "sphere", "size": [5, 5, 5]}]},
            {"id": "back", "shape": "box", "size": [40, 40, 3]}]}));
        assert_eq!(changed(Some(&had), &json!({"change": [{"id": "legs", "delete": true}]})).unwrap()["parts"].as_array().unwrap().len(), 1);
        assert_eq!(changed(Some(&had), &json!({"change": [{"id": "lag", "color": "#000"}]})).unwrap_err(), "model.change[0]: the model has no part \"lag\"; did you mean \"leg\"?");
        // Without `change` it is the model whole.
        assert_eq!(changed(Some(&had), &json!({"parts": []})).unwrap(), json!({"parts": []}));
    }
}

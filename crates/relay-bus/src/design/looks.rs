//! The smaller looks of a node: the shapes of an arrowhead, the side a connector joins, where a
//! stroke lies on its edge, and which part of a picture shows and how it is toned.
//!
//! An arrowhead is written as one word (`arrow_end: "open"`) and stored as two: `arrow_end` true,
//! which every build draws as a head, and `arrow_end_kind`, which says which. A build that knows
//! no kinds still shows an arrow.

use schemars::{json_schema, JsonSchema, Schema, SchemaGenerator};
use serde::{Deserialize, Serialize};
use serde_json::{json, Map, Value};

/// The shape of an arrowhead.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize, JsonSchema)]
#[serde(rename_all = "snake_case")]
#[schemars(rename = "DesignArrowHead")]
pub enum ArrowHead {
    Triangle,
    Open,
    Circle,
    Diamond,
    Bar,
}

impl ArrowHead {
    const ALL: [(&'static str, ArrowHead); 5] =
        [("triangle", ArrowHead::Triangle), ("open", ArrowHead::Open), ("circle", ArrowHead::Circle), ("diamond", ArrowHead::Diamond), ("bar", ArrowHead::Bar)];

    pub fn from_name(name: &str) -> Option<ArrowHead> {
        ArrowHead::ALL.iter().find(|(own, _)| *own == name).map(|(_, head)| *head)
    }
}

/// A side of a node.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize, JsonSchema)]
#[serde(rename_all = "snake_case")]
#[schemars(rename = "DesignSide")]
pub enum Side {
    Top,
    Right,
    Bottom,
    Left,
}

impl Side {
    pub const ALL: [Side; 4] = [Side::Top, Side::Right, Side::Bottom, Side::Left];

    /// The way out of the node there.
    pub fn out(self) -> (f64, f64) {
        match self {
            Side::Top => (0.0, -1.0),
            Side::Right => (1.0, 0.0),
            Side::Bottom => (0.0, 1.0),
            Side::Left => (-1.0, 0.0),
        }
    }
}

/// Where a stroke lies on the edge it runs along.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, Serialize, Deserialize, JsonSchema)]
#[serde(rename_all = "snake_case")]
#[schemars(rename = "DesignStrokeAlign")]
pub enum StrokeAlign {
    Inside,
    Center,
    Outside,
}

/// How an image is toned. Each leaves the picture as it is at 1, but for `grayscale`, at 0.
#[derive(Debug, Clone, Copy, Default, PartialEq, Serialize, Deserialize, JsonSchema)]
#[serde(deny_unknown_fields)]
#[schemars(rename = "DesignAdjust")]
pub struct Adjust {
    #[serde(default, skip_serializing_if = "Option::is_none")]
    #[schemars(range(min = 0, max = 4))]
    pub brightness: Option<f64>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    #[schemars(range(min = 0, max = 4))]
    pub contrast: Option<f64>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    #[schemars(range(min = 0, max = 4))]
    pub saturation: Option<f64>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    #[schemars(range(min = 0, max = 1))]
    pub grayscale: Option<f64>,
}

impl Adjust {
    pub(super) fn check(&self) -> Result<(), String> {
        for (field, value, most) in [("brightness", self.brightness, 4.0), ("contrast", self.contrast, 4.0), ("saturation", self.saturation, 4.0), ("grayscale", self.grayscale, 1.0)] {
            if let Some(v) = value.filter(|v| !v.is_finite() || !(0.0..=most).contains(v)) {
                return Err(format!("adjust.{field}: {v} is outside 0 to {most}"));
            }
        }
        Ok(())
    }

    /// What it makes of a colour, each channel 0 to 1: a row for red, green and blue, each its
    /// share of red, of green, of blue, and what is added. As CSS's filters work it out, one after
    /// another: brightness, contrast, saturation, grayscale. `None` when it changes nothing.
    pub fn matrix(&self) -> Option<[[f64; 4]; 3]> {
        let one = |v: Option<f64>, rest: f64| v.unwrap_or(rest);
        let (light, contrast) = (one(self.brightness, 1.0), one(self.contrast, 1.0));
        let colour = one(self.saturation, 1.0) * (1.0 - one(self.grayscale, 0.0).clamp(0.0, 1.0));
        if (light, contrast, colour) == (1.0, 1.0, 1.0) {
            return None;
        }
        // Grey is what an eye makes of the three (Rec. 709); more or less colour is further from it.
        let grey = [0.2126, 0.7152, 0.0722];
        let (scale, add) = (light * contrast, 0.5 - 0.5 * contrast);
        Some([0, 1, 2].map(|row| {
            let of = |channel: usize| (grey[channel] * (1.0 - colour) + if channel == row { colour } else { 0.0 }) * scale;
            [of(0), of(1), of(2), add]
        }))
    }
}

/// The two ends that take a head, each with the field of its shape.
pub(super) const HEADS: [(&str, &str); 2] = [("arrow_start", "arrow_start_kind"), ("arrow_end", "arrow_end_kind")];

/// A head written as its shape (`arrow_end: "open"`), as it is stored: `arrow_end` true and
/// `arrow_end_kind` the shape. A word that is no shape is left as it came, to be refused.
pub(super) fn settle_heads(fields: &mut Map<String, Value>) {
    for (end, kind) in HEADS {
        if let Some(head) = fields.get(end).and_then(Value::as_str).filter(|name| ArrowHead::from_name(name).is_some()).map(str::to_string) {
            fields.insert(end.into(), Value::Bool(true));
            fields.insert(kind.into(), Value::String(head));
        }
    }
}

/// `arrow_start`'s and `arrow_end`'s schema: a head or none, or which.
pub(super) fn head_schema(_: &mut SchemaGenerator) -> Schema {
    let mut takes = vec![json!(true), json!(false)];
    takes.extend(ArrowHead::ALL.iter().map(|(name, _)| json!(name)));
    takes.push(Value::Null);
    json_schema!({"enum": takes})
}

/// The refusal of `value` for an end that takes a head.
pub(super) fn no_head(end: &str, value: &Value) -> String {
    let names = ArrowHead::ALL.map(|(name, _)| format!("{name:?}")).join(", ");
    format!("{end}: give true (a filled triangle), false, or a shape: {names}; not {value}")
}

/// Which part of a picture shows, as markup writes it: a side or two (`top`, `left bottom`),
/// `center`, or two shares of the room across and down (`50% 20%`, `0.5 0.2`).
pub(super) fn position(raw: &str) -> Option<Value> {
    let (mut at, mut shares) = ([0.5, 0.5], 0);
    for word in raw.split(|c: char| c == ',' || c.is_whitespace()).filter(|word| !word.is_empty()) {
        match word {
            "left" => at[0] = 0.0,
            "right" => at[0] = 1.0,
            "top" => at[1] = 0.0,
            "bottom" => at[1] = 1.0,
            "center" | "middle" | "centre" => {}
            word => {
                *at.get_mut(shares)? = share(word)?;
                shares += 1;
            }
        }
    }
    Some(at.into_iter().map(super::markup::num).collect())
}

/// A picture's tones as markup writes them: `brightness 1.2 grayscale 1`, or as CSS's `filter`
/// does, `brightness(120%) grayscale(1)`.
pub(super) fn adjust(raw: &str) -> Option<Value> {
    let words: Vec<&str> = raw.split(|c: char| matches!(c, '(' | ')' | ',' | ':') || c.is_whitespace()).filter(|word| !word.is_empty()).collect();
    let mut out = Map::new();
    for pair in words.chunks(2) {
        let [name, amount] = pair else { return None };
        let name = match *name {
            "saturate" => "saturation",
            "greyscale" | "gray" | "grey" => "grayscale",
            name => name,
        };
        out.insert(name.into(), super::markup::num(share(amount)?));
    }
    (!out.is_empty()).then_some(Value::Object(out))
}

/// `20%` or `0.2`.
fn share(word: &str) -> Option<f64> {
    let (number, by) = word.strip_suffix('%').map_or((word, 1.0), |number| (number, 100.0));
    number.parse::<f64>().ok().filter(|n| n.is_finite()).map(|n| n / by)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::design::Node;

    fn line(body: Value) -> Node {
        let mut whole = json!({"id": "l", "parent": "p", "kind": "line", "points": [[0, 0], [9, 9]]});
        whole.as_object_mut().unwrap().extend(body.as_object().unwrap().clone());
        Node::read(whole).unwrap()
    }

    #[test]
    fn a_head_is_written_as_a_word_and_stored_so_that_every_build_shows_one() {
        let n = line(json!({"arrow_end": "open", "arrow_start": "bar"}));
        assert_eq!((n.arrow_end, n.arrow_end_kind, n.arrow_start_kind, n.check_new()), (Some(true), Some(ArrowHead::Open), Some(ArrowHead::Bar), Ok(())));
        assert_eq!(n.to_map()["arrow_end"], json!(true));
        // A bool is as it was, and a word that is no head says what is.
        assert_eq!((line(json!({"arrow_end": true})).arrow_end_kind, line(json!({"arrow_end": false})).arrow_end), (None, Some(false)));
        let why = line(json!({"arrow_end": "arrow"})).check_new().unwrap_err();
        assert_eq!(why, "arrow_end: give true (a filled triangle), false, or a shape: \"triangle\", \"open\", \"circle\", \"diamond\", \"bar\"; not \"arrow\"");
        // An update, and what undoes it.
        let mut set = json!({"arrow_end": "circle"}).as_object().unwrap().clone();
        n.whole_model(&mut set).unwrap();
        assert_eq!(Value::Object(set.clone()), json!({"arrow_end": true, "arrow_end_kind": "circle"}));
        let next = n.patched(&set).unwrap();
        assert_eq!((next.arrow_end_kind, Node::check_update(&n, &set, &next)), (Some(ArrowHead::Circle), Ok(())));
        assert_eq!(next.patched(&n.before(&set)).unwrap(), n);
    }

    #[test]
    fn positions_and_tones_read_as_css_writes_them() {
        assert_eq!(position("top"), Some(json!([0.5, 0])));
        assert_eq!(position("left bottom"), Some(json!([0, 1])));
        assert_eq!((position("50% 20%"), position("0.5, 0.2")), (Some(json!([0.5, 0.2])), Some(json!([0.5, 0.2]))));
        assert_eq!((position("absolute"), position("1 2 3")), (None, None));
        assert_eq!(adjust("brightness 1.2 grayscale 1"), Some(json!({"brightness": 1.2, "grayscale": 1})));
        assert_eq!(adjust("brightness(120%) saturate(0.5)"), Some(json!({"brightness": 1.2, "saturation": 0.5})));
        assert_eq!((adjust("brightness"), adjust("")), (None, None));
    }

    #[test]
    fn tones_are_css_filters() {
        assert_eq!(Adjust::default().matrix(), None);
        let on = |adjust: Adjust, rgb: [f64; 3]| adjust.matrix().unwrap().map(|row| (row[0] * rgb[0] + row[1] * rgb[1] + row[2] * rgb[2] + row[3]).clamp(0.0, 1.0));
        let near = |a: [f64; 3], b: [f64; 3]| assert!(a.iter().zip(b).all(|(a, b)| (a - b).abs() < 1e-9), "{a:?} {b:?}");
        near(on(Adjust { brightness: Some(0.5), ..Adjust::default() }, [1.0, 0.5, 0.0]), [0.5, 0.25, 0.0]);
        near(on(Adjust { contrast: Some(2.0), ..Adjust::default() }, [0.75, 0.5, 0.25]), [1.0, 0.5, 0.0]);
        near(on(Adjust { grayscale: Some(1.0), ..Adjust::default() }, [1.0, 0.0, 0.0]), [0.2126; 3]);
        near(on(Adjust { saturation: Some(0.0), ..Adjust::default() }, [0.3, 0.3, 0.3]), [0.3; 3]);
        assert_eq!(Adjust { grayscale: Some(1.5), ..Adjust::default() }.check().unwrap_err(), "adjust.grayscale: 1.5 is outside 0 to 1");
    }
}

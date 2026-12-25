//! The columns of a `grid` frame: how many share its width evenly, or each one's width.

use schemars::{json_schema, JsonSchema, Schema, SchemaGenerator};
use serde::ser::SerializeSeq;
use serde::{de, Deserialize, Deserializer, Serialize, Serializer};
use serde_json::{json, Value};
use std::borrow::Cow;

use super::MAX_COORD;

/// Most columns a grid has, and most a child spans.
pub const MAX_COLUMNS: u8 = 100;

/// A `grid` frame's `columns`: `3`, or `[240, "1fr", "hug"]`.
#[derive(Debug, Clone, PartialEq)]
pub enum Columns {
    /// So many, sharing the width evenly.
    Count(u8),
    /// Each one's width.
    Each(Vec<Column>),
}

/// One column's width.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Column {
    /// So many px.
    Px(f64),
    /// So many shares of the width the others leave (`"2fr"`).
    Share(f64),
    /// As wide as the widest child in it (`"hug"`).
    Hug,
}

/// What `columns` takes, for a value that is none of it.
const TAKES: &str = "give how many, such as 3, or each one's width, such as [240, \"1fr\", \"hug\"]: px, a share of what is left, or as wide as what it holds";

impl Columns {
    /// Each column's width, a count's written out.
    pub fn each(&self) -> Vec<Column> {
        match self {
            Columns::Count(count) => vec![Column::Share(1.0); usize::from(*count)],
            Columns::Each(each) => each.clone(),
        }
    }

    fn of(value: &Value) -> Result<Columns, String> {
        match value {
            Value::Number(n) => match n.as_u64().and_then(|n| u8::try_from(n).ok()).filter(|n| (1..=MAX_COLUMNS).contains(n)) {
                Some(count) => Ok(Columns::Count(count)),
                None => Err(format!("{n} is not a whole number from 1 to {MAX_COLUMNS}; a width goes in a list: [{n}, \"1fr\"]")),
            },
            Value::Array(list) if (1..=usize::from(MAX_COLUMNS)).contains(&list.len()) => list.iter().map(Column::of).collect::<Option<_>>().map(Columns::Each).ok_or_else(|| TAKES.into()),
            Value::Array(_) => Err(format!("1 to {MAX_COLUMNS} of them")),
            // Written as CSS writes them: what to write here instead.
            Value::String(css) => Err(match Columns::css(css) {
                Ok(columns) => format!("write {}, not {css:?}", json!(columns)),
                Err(why) => why,
            }),
            _ => Err(TAKES.into()),
        }
    }

    /// The columns CSS's `grid-template-columns` names (`repeat(3, 1fr)`, `240px 1fr auto`), or
    /// a count: how markup writes them.
    pub fn css(text: &str) -> Result<Columns, String> {
        if let Ok(count) = text.trim().parse::<f64>() {
            return if count.fract() == 0.0 { Columns::of(&json!(count as i64)) } else { Err(TAKES.into()) };
        }
        let each = tracks(text)?;
        let even = each.iter().all(|column| *column == each[0] && matches!(column, Column::Share(_)));
        match u8::try_from(each.len()).ok().filter(|count| (1..=MAX_COLUMNS).contains(count)) {
            Some(count) => Ok(if even { Columns::Count(count) } else { Columns::Each(each) }),
            None => Err(format!("1 to {MAX_COLUMNS} of them")),
        }
    }
}

/// The columns of a list as CSS writes one, never empty.
fn tracks(text: &str) -> Result<Vec<Column>, String> {
    // Words apart by blanks or commas, but for those inside a bracket.
    let mut depth = 0u32;
    let words = text.trim().split(|c: char| {
        depth = match c { '(' => depth + 1, ')' => depth.saturating_sub(1), _ => depth };
        depth == 0 && (c.is_whitespace() || c == ',')
    });
    let mut out = Vec::new();
    for word in words.filter(|word| !word.is_empty()) {
        let inside = |name: &str| word.strip_prefix(name)?.strip_prefix('(')?.strip_suffix(')')?.split_once(',');
        if let Some((times, each)) = inside("repeat") {
            if matches!(times.trim(), "auto-fit" | "auto-fill") {
                return Err("a grid's columns are counted; for as many as fit use layout wrap, each child filling its width with a min_w".into());
            }
            let times = times.trim().parse::<u8>().ok().filter(|times| (1..=MAX_COLUMNS).contains(times)).ok_or(TAKES)?;
            let each = tracks(each)?;
            for _ in 0..times {
                out.extend_from_slice(&each);
                if out.len() > usize::from(MAX_COLUMNS) {
                    return Err(format!("1 to {MAX_COLUMNS} of them"));
                }
            }
            continue;
        }
        // A share never narrower than so much is a share here.
        let word = inside("minmax").map_or(word, |(_, most)| most.trim());
        out.push(match word {
            "auto" | "min-content" | "max-content" | "fit-content" => Column::Hug,
            _ => match word.strip_suffix("px").unwrap_or(word).parse::<f64>() {
                Ok(px) => Column::of(&json!(px)),
                Err(_) => Column::of(&json!(word)),
            }.ok_or(TAKES)?,
        });
    }
    if out.is_empty() { Err(TAKES.into()) } else { Ok(out) }
}

impl Column {
    fn of(value: &Value) -> Option<Column> {
        match value {
            Value::Number(n) => n.as_f64().filter(|px| (0.0..=MAX_COORD).contains(px)).map(Column::Px),
            Value::String(word) if word == "hug" => Some(Column::Hug),
            Value::String(word) => word.strip_suffix("fr")?.parse::<f64>().ok().filter(|share| *share > 0.0 && *share <= 1000.0).map(Column::Share),
            _ => None,
        }
    }
}

impl Serialize for Columns {
    fn serialize<S: Serializer>(&self, s: S) -> Result<S::Ok, S::Error> {
        let each = match self {
            Columns::Count(count) => return s.serialize_u8(*count),
            Columns::Each(each) => each,
        };
        let mut seq = s.serialize_seq(Some(each.len()))?;
        for column in each {
            match column {
                Column::Px(px) if px.fract() == 0.0 => seq.serialize_element(&(*px as i64))?,
                Column::Px(px) => seq.serialize_element(px)?,
                Column::Share(share) => seq.serialize_element(&format!("{share}fr"))?,
                Column::Hug => seq.serialize_element("hug")?,
            }
        }
        seq.end()
    }
}

impl<'de> Deserialize<'de> for Columns {
    fn deserialize<D: Deserializer<'de>>(d: D) -> Result<Self, D::Error> {
        Columns::of(&Value::deserialize(d)?).map_err(de::Error::custom)
    }
}

impl JsonSchema for Columns {
    fn inline_schema() -> bool {
        true
    }

    fn schema_name() -> Cow<'static, str> {
        "DesignColumns".into()
    }

    fn json_schema(_: &mut SchemaGenerator) -> Schema {
        json_schema!({
            "type": ["integer", "array"], "minimum": 1, "maximum": MAX_COLUMNS,
            "minItems": 1, "maxItems": MAX_COLUMNS, "items": {"type": ["number", "string"]}
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn columns_read_as_a_count_or_a_list_and_write_back() {
        for (written, read) in [
            (json!(3), Columns::Count(3)),
            (json!([240, "1fr", "2.5fr", "hug"]), Columns::Each(vec![Column::Px(240.0), Column::Share(1.0), Column::Share(2.5), Column::Hug])),
        ] {
            assert_eq!(serde_json::from_value::<Columns>(written.clone()).unwrap(), read);
            assert_eq!(serde_json::to_value(&read).unwrap(), written);
        }
        assert_eq!(Columns::Count(2).each(), [Column::Share(1.0); 2]);
        for bad in [json!(0), json!(101), json!(2.5), json!([]), json!(["wide"]), json!(["0fr"]), json!([-4]), json!(true), json!({"a": 1})] {
            assert!(serde_json::from_value::<Columns>(bad.clone()).is_err(), "{bad}");
        }
        let why = |value: Value| serde_json::from_value::<Columns>(value).unwrap_err().to_string();
        assert_eq!(why(json!("repeat(3, 1fr)")), "write 3, not \"repeat(3, 1fr)\"");
        assert_eq!(why(json!("240px 1fr")), "write [240,\"1fr\"], not \"240px 1fr\"");
        assert!(why(json!(240)).contains("a width goes in a list: [240, \"1fr\"]"));
    }

    #[test]
    fn columns_read_as_a_style_sheet_writes_them() {
        use Column::*;
        for (css, columns) in [
            ("3", Columns::Count(3)),
            ("repeat(3, 1fr)", Columns::Count(3)),
            ("1fr 1fr", Columns::Count(2)),
            ("repeat(4, minmax(0, 1fr))", Columns::Count(4)),
            ("240px 1fr auto", Columns::Each(vec![Px(240.0), Share(1.0), Hug])),
            ("80 repeat(2, 1fr 40)", Columns::Each(vec![Px(80.0), Share(1.0), Px(40.0), Share(1.0), Px(40.0)])),
            ("hug, 2fr", Columns::Each(vec![Hug, Share(2.0)])),
            ("200px", Columns::Each(vec![Px(200.0)])),
        ] {
            assert_eq!(Columns::css(css), Ok(columns), "{css}");
        }
        assert!(Columns::css("repeat(auto-fit, minmax(200px, 1fr))").unwrap_err().contains("layout wrap"));
        for bad in ["", "wide", "0", "2.5", "300", "repeat(3)", "repeat(99, 1fr 1fr)", "30% 70%"] {
            assert!(Columns::css(bad).is_err(), "{bad}");
        }
    }
}

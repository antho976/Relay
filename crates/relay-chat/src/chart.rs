//! A chart in a chat (docs/THREADS.md, "Charts"). An agent writes a fenced block with the language
//! `chart` and one JSON object; what is said is cut into its text, its charts and its cards ([`pieces`]), a
//! chart says what it asks the engine ([`Spec::asks`]: `money.series`, `gym.series`, or nothing
//! for numbers written in the reply), and the answer becomes what a screen draws ([`Chart::of`]).
//! Nothing here draws: the window and the phone each do, from the same numbers.
use crate::links::{self, Card};
use serde_json::{json, Value};

/// How a chart is drawn.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Kind {
    Bar,
    Line,
    Donut,
}

/// Where a chart's numbers come from.
#[derive(Debug, Clone, PartialEq)]
pub enum Source {
    /// A `money.series` payload: the ledger's, read again when it changes.
    Money(Value),
    /// A `gym.series` payload: Avex's history.
    Gym(Value),
    /// `{"labels", "series": [{"name", "values", "projected"?}], "unit"?}`: the reply's own
    /// numbers, drawn as written.
    Written(Value),
}

/// A `chart` block.
#[derive(Debug, Clone, PartialEq)]
pub struct Spec {
    pub kind: Kind,
    pub title: String,
    pub source: Source,
}

impl Spec {
    /// Reads a chart block's JSON. `None` when it is not one Relay can draw, so it stays code.
    pub fn read(text: &str) -> Option<Spec> {
        let v: Value = serde_json::from_str(text.trim()).ok()?;
        let kind = match v["type"].as_str().unwrap_or("bar") {
            "bar" | "column" => Kind::Bar,
            "line" | "area" => Kind::Line,
            "donut" | "pie" => Kind::Donut,
            _ => return None,
        };
        let asked = |key: &str| v.get(key).filter(|q| q.is_object()).cloned();
        let source = match (asked("query"), asked("gym")) {
            (Some(query), _) => Source::Money(query),
            (None, Some(gym)) => Source::Gym(gym),
            (None, None) => Source::Written(v.get("data").filter(|d| d["labels"].is_array() && d["series"].is_array()).cloned()?),
        };
        Some(Spec { kind, title: v["title"].as_str().unwrap_or("").trim().to_string(), source })
    }

    /// What to ask the engine before drawing: the op and its payload. Written amounts with no
    /// unit ask only what currency the ledger is in; written figures in a unit ask nothing.
    pub fn asks(&self) -> Option<(&'static str, Value)> {
        match &self.source {
            Source::Money(query) => Some(("money.series", query.clone())),
            Source::Gym(query) => Some(("gym.series", query.clone())),
            Source::Written(data) if data["unit"].is_string() => None,
            Source::Written(_) => Some(("money.lists", json!({}))),
        }
    }

    /// The event after which the numbers may differ, when they are the engine's.
    pub fn changes_on(&self) -> Option<&'static str> {
        match self.source {
            Source::Money(_) => Some("money.changed"),
            Source::Gym(_) => Some("gym.changed"),
            Source::Written(_) => None,
        }
    }
}

/// A stretch of what was said: words, or what is drawn among them.
#[derive(Debug, Clone, PartialEq)]
pub enum Piece {
    Text(String),
    Chart(Spec),
    /// Links that stood on lines of their own, one after another.
    Cards(Vec<Card>),
}

/// Whether what was said is more than words: the quick look before [`pieces`].
pub fn drawn(text: &str) -> bool {
    text.contains("```chart") || links::may_hold(text)
}

/// What was said, cut at its chart blocks and its cards. A block still being written, or one
/// Relay cannot draw, stays in the text as the code it is. While it is `partial`, a card begun on
/// its last line waits for its end; finished, that line is shown as it was written.
pub fn pieces(text: &str, partial: bool) -> Vec<Piece> {
    fn flush(kept: &mut Vec<&str>, out: &mut Vec<Piece>) {
        if kept.iter().any(|line| !line.trim().is_empty()) {
            out.push(Piece::Text(kept.join("\n")));
        }
        kept.clear();
    }
    let mut lines: Vec<&str> = text.split('\n').collect();
    let (mut out, mut kept, mut at, mut code) = (Vec::new(), Vec::<&str>::new(), 0, false);
    if partial && lines.last().is_some_and(|line| links::unfinished(line)) && lines.iter().filter(|line| line.trim_start().starts_with("```")).count().is_multiple_of(2) {
        lines.pop();
    }
    while at < lines.len() {
        let line = lines[at].trim();
        let chart = (!code && line == "```chart").then(|| lines[at + 1..].iter().position(|line| line.trim() == "```")).flatten()
            .and_then(|len| Spec::read(&lines[at + 1..at + 1 + len].join("\n")).map(|spec| (spec, len)));
        if let Some((spec, len)) = chart {
            flush(&mut kept, &mut out);
            out.push(Piece::Chart(spec));
            at += len + 2;
        } else if let Some(card) = (!code).then(|| Card::read(line)).flatten() {
            flush(&mut kept, &mut out);
            match out.last_mut() {
                Some(Piece::Cards(cards)) => cards.push(card),
                _ => out.push(Piece::Cards(vec![card])),
            }
            at += 1;
        } else {
            code ^= line.starts_with("```");
            kept.push(lines[at]);
            at += 1;
        }
    }
    let end = kept.join("\n");
    if !end.trim().is_empty() || out.is_empty() {
        out.push(Piece::Text(end));
    }
    out
}

/// One series of a chart.
#[derive(Debug, Clone, PartialEq)]
pub struct Line {
    pub name: String,
    /// One per label, in the unit's own size (dollars, not cents). `None` where there is nothing
    /// to read: left out, never drawn at zero.
    pub values: Vec<Option<f64>>,
    /// Worked out by the agent for days to come: drawn lighter, and named so.
    pub projected: bool,
}

/// What a chart's values are in.
#[derive(Debug, Clone, PartialEq)]
pub enum Unit {
    Money { currency: String, digits: u32 },
    /// `kg`, `%`, `sessions`; empty for a count.
    Of(String),
}

/// What a screen draws.
#[derive(Debug, Clone, PartialEq)]
pub struct Chart {
    pub labels: Vec<String>,
    /// Each label's category colour (Tally's palette index), when the labels are categories.
    pub hues: Vec<Option<i64>>,
    pub lines: Vec<Line>,
    pub unit: Unit,
    /// The value axis starts at zero; a lift's line starts near its lowest value instead.
    pub from_zero: bool,
    /// The numbers are the reply's own, and do not change with the person's data.
    pub written: bool,
    /// What to say in its place when there is nothing to draw.
    pub empty: &'static str,
}

/// A label as written: a string, or a number ("2027").
fn label(value: &Value) -> String {
    match value {
        Value::String(text) => text.clone(),
        Value::Null => String::new(),
        other => other.to_string(),
    }
}

/// A decimal as an agent writes one: a number, or a string of digits with at most one point and
/// a sign ("1234.56", "-20"). Anything else ("$5", "12 kg", "n/a", null) is no value.
fn written(value: &Value) -> Option<f64> {
    let number = match value {
        Value::Number(n) => n.as_f64()?,
        Value::String(text) => {
            let text = text.trim().replace('\u{2212}', "-");
            let digits = text.strip_prefix(['-', '+']).unwrap_or(&text);
            let plain = digits.chars().any(|c| c.is_ascii_digit()) && digits.chars().all(|c| c.is_ascii_digit() || c == '.') && digits.matches('.').count() <= 1;
            if !plain {
                return None;
            }
            text.parse().ok()?
        }
        _ => return None,
    };
    (number.is_finite() && number.abs() < 9.0e15).then_some(number)
}

/// Labels and each series' values, keeping only the labels at least one series has a value for.
fn gaps_closed(labels: &Value, series: &Value, value: impl Fn(&Value) -> Option<f64>) -> (Vec<String>, Vec<Line>) {
    let labels: Vec<String> = labels.as_array().into_iter().flatten().map(label).collect();
    let lines: Vec<Line> = series.as_array().into_iter().flatten().map(|line| Line {
        name: line["name"].as_str().unwrap_or("").to_string(),
        values: (0..labels.len()).map(|at| value(&line["values"][at])).collect(),
        projected: line["projected"] == true,
    }).collect();
    let keep: Vec<usize> = (0..labels.len()).filter(|at| lines.iter().any(|line| line.values[*at].is_some())).collect();
    let lines = lines.into_iter().map(|line| Line { values: keep.iter().map(|at| line.values[*at]).collect(), ..line }).collect();
    (keep.iter().map(|at| labels[*at].clone()).collect(), lines)
}

fn money_of(answer: &Value) -> Unit {
    Unit::Money { currency: answer["currency"].as_str().unwrap_or("").to_string(), digits: answer["fraction_digits"].as_u64().unwrap_or(2).min(6) as u32 }
}

impl Chart {
    /// The numbers of `spec` from what the engine answered its question ([`Spec::asks`]; `Null`
    /// when it asks nothing).
    pub fn of(spec: &Spec, answer: &Value) -> Chart {
        match &spec.source {
            Source::Money(_) => {
                let unit = money_of(answer);
                let scale = match unit { Unit::Money { digits, .. } => 10_f64.powi(digits as i32), Unit::Of(_) => 1.0 };
                let labels: Vec<String> = answer["labels"].as_array().into_iter().flatten().map(label).collect();
                // Every period has a figure: nothing spent reads as zero. A period still running
                // stops where it has got to.
                let lines = answer["series"].as_array().into_iter().flatten().map(|line| {
                    let known = line["known"].as_u64().map_or(labels.len(), |known| known as usize);
                    Line {
                        name: line["name"].as_str().unwrap_or("").to_string(),
                        values: (0..labels.len()).map(|at| (at < known).then(|| line["values"][at].as_i64().unwrap_or(0) as f64 / scale)).collect(),
                        projected: false,
                    }
                }).collect();
                Chart { hues: (0..labels.len()).map(|at| answer["label_colors"][at].as_i64()).collect(), labels, lines, unit, from_zero: true, written: false,
                    empty: "Nothing to draw yet: no entries match." }
            }
            Source::Gym(_) => {
                let (labels, lines) = gaps_closed(&answer["labels"], &answer["series"], Value::as_f64);
                let lifted = matches!(answer["measure"].as_str(), Some("e1rm" | "top_weight"));
                Chart { hues: vec![None; labels.len()], labels, lines, unit: Unit::Of(answer["unit"].as_str().unwrap_or("").to_string()),
                    from_zero: !(spec.kind == Kind::Line && lifted), written: false, empty: "Nothing to draw yet: no workouts match." }
            }
            Source::Written(data) => {
                let unit = data["unit"].as_str().map_or_else(|| money_of(answer), |unit| Unit::Of(unit.trim().to_string()));
                let (labels, lines) = gaps_closed(&data["labels"], &data["series"], written);
                // A line of a measure (a weight, a share) starts near its lowest value, as a
                // lift's does: from zero, 80 kg to 75 kg would lie flat.
                let from_zero = !(spec.kind == Kind::Line && matches!(unit, Unit::Of(_)));
                Chart { hues: vec![None; labels.len()], labels, lines, unit, from_zero, written: true, empty: "Nothing to draw: the reply gave no numbers." }
            }
        }
    }

    /// No series has a value.
    pub fn is_empty(&self) -> bool {
        !self.lines.iter().any(|line| line.values.iter().any(Option::is_some))
    }

    /// The value axis: where it starts, where it ends, and the step between its marks. Steps are
    /// 1, 2, 2.5 or 5 times a power of ten, about four of them.
    pub fn range(&self) -> (f64, f64, f64) {
        let values = || self.lines.iter().flat_map(|line| line.values.iter().flatten().copied());
        let (mut lo, mut hi) = (values().fold(f64::INFINITY, f64::min), values().fold(f64::NEG_INFINITY, f64::max));
        if !lo.is_finite() {
            (lo, hi) = (0.0, 1.0);
        }
        if self.from_zero {
            (lo, hi) = (lo.min(0.0), hi.max(0.0));
        }
        // Values all but equal, or so far apart that their span is no number, are drawn on an
        // axis of the size of the larger: tiny steps underflow to zero, and the axis to NaN.
        let span = Some(hi - lo).filter(|span| *span > 1e-9 && span.is_finite()).unwrap_or_else(|| hi.abs().max(lo.abs()).max(1.0));
        let rough = span / 4.0;
        let power = 10_f64.powf(rough.log10().floor());
        let step = [1.0, 2.0, 2.5, 5.0, 10.0].into_iter().map(|times| times * power).find(|step| *step >= rough).unwrap_or(10.0 * power);
        let (lo, mut hi) = ((lo / step).floor() * step, (hi / step).ceil() * step);
        if hi <= lo {
            hi = lo + step;
        }
        // What a screen divides by is a number whatever was written.
        if [lo, hi, step].iter().all(|n| n.is_finite()) && step > 0.0 && hi - lo > 0.0 && (hi - lo).is_finite() { (lo, hi, step) } else { (0.0, 1.0, 0.25) }
    }

    /// A value as it is said: "$1,234.56", "82.5 kg", "12 sessions".
    pub fn said(&self, value: f64) -> String {
        match &self.unit {
            Unit::Money { currency, digits } => money(value, currency, *digits),
            Unit::Of(unit) => figure(value, unit, true),
        }
    }

    /// A value on the axis: whole where it is whole ("$1,200"), and a count without its unit.
    pub fn short(&self, value: f64) -> String {
        match &self.unit {
            Unit::Money { currency, digits } => money(value, currency, if value.fract().abs() < 1e-9 { 0 } else { *digits }),
            Unit::Of(unit) => figure(value, unit, false),
        }
    }

    /// A series' name in the legend: "Savings (projected)" when it is.
    pub fn name_of(line: &Line) -> String {
        match (line.name.trim(), line.projected) {
            ("", true) => "Projected".to_string(),
            (name, true) if !name.to_lowercase().contains("project") => format!("{name} (projected)"),
            (name, _) => name.to_string(),
        }
    }
}

/// Digits in threes: 1234567 as "1,234,567".
fn grouped(whole: u64) -> String {
    let digits = whole.to_string();
    let mut out = String::new();
    for (at, digit) in digits.chars().enumerate() {
        if at > 0 && (digits.len() - at).is_multiple_of(3) {
            out.push(',');
        }
        out.push(digit);
    }
    out
}

fn number(value: f64, places: u32) -> String {
    let scaled = (value.abs() * 10_f64.powi(places as i32)).round() as u64;
    let unit = 10_u64.pow(places);
    let whole = grouped(scaled / unit);
    let sign = if value < 0.0 && scaled > 0 { "-" } else { "" };
    if places == 0 { format!("{sign}{whole}") } else { format!("{sign}{whole}.{:0width$}", scaled % unit, width = places as usize) }
}

fn money(value: f64, currency: &str, places: u32) -> String {
    let said = number(value, places);
    let (sign, digits) = said.strip_prefix('-').map_or(("", said.as_str()), |digits| ("-", digits));
    match currency {
        "" | "CAD" | "USD" | "AUD" | "NZD" | "MXN" | "SGD" | "HKD" => format!("{sign}${digits}"),
        "EUR" => format!("{sign}\u{20ac}{digits}"),
        "GBP" => format!("{sign}\u{a3}{digits}"),
        "JPY" | "CNY" => format!("{sign}\u{a5}{digits}"),
        code => format!("{sign}{digits} {code}"),
    }
}

fn figure(value: f64, unit: &str, named: bool) -> String {
    let said = number(value, if (value * 10.0).round() % 10.0 == 0.0 { 0 } else { 1 });
    match unit {
        "" => said,
        "%" => format!("{said}%"),
        "sessions" | "sets" | "minutes" if !named => said,
        unit => format!("{said} {unit}"),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn what_was_said_is_cut_at_its_charts() {
        let said = "Groceries went up.\n\n```chart\n{\"type\": \"bar\", \"title\": \"Groceries by week\", \"query\": {\"by\": \"week\", \"periods\": 2}}\n```\n\nThe second week holds the party.";
        let cut = pieces(said, false);
        assert_eq!(cut.len(), 3);
        assert_eq!(cut[0], Piece::Text("Groceries went up.\n".to_string()));
        let Piece::Chart(spec) = &cut[1] else { panic!("{cut:?}") };
        assert_eq!((spec.kind, spec.title.as_str(), spec.asks()), (Kind::Bar, "Groceries by week", Some(("money.series", json!({"by": "week", "periods": 2})))));
        assert_eq!(spec.changes_on(), Some("money.changed"));
        // A block still being written, one that is not JSON and other code stay as they are.
        for whole in ["Look:\n```chart\n{\"type\": \"bar\", \"query\": {", "```chart\nnot json\n```", "```rust\nfn main() {}\n```", ""] {
            assert_eq!(pieces(whole, true), [Piece::Text(whole.to_string())]);
        }
        // Two charts in a row leave no empty text between them.
        let two = "```chart\n{\"gym\": {\"measure\": \"e1rm\"}, \"type\": \"line\"}\n```\n\n```chart\n{\"type\": \"donut\", \"query\": {\"by\": \"category\"}}\n```";
        assert!(matches!(pieces(two, false).as_slice(), [Piece::Chart(a), Piece::Chart(b)] if a.kind == Kind::Line && b.kind == Kind::Donut));
    }

    #[test]
    fn the_ledgers_series_reads_in_dollars_and_stops_where_the_month_has_got_to() {
        let spec = Spec::read(r#"{"type": "line", "title": "Pace", "query": {"by": "day", "cumulative": true}}"#).unwrap();
        let answer = json!({"currency": "CAD", "fraction_digits": 2, "labels": ["1", "2", "3", "4"], "label_colors": [null, null, null, null],
            "series": [{"name": "December", "values": [1250, 4250, 4250, 4250], "known": 2}, {"name": "November", "values": [0, 99900, 150000, 250050]}]});
        let chart = Chart::of(&spec, &answer);
        assert_eq!(chart.lines[0].values, [Some(12.5), Some(42.5), None, None]);
        assert_eq!(chart.lines[1].values[3], Some(2500.5));
        assert_eq!(chart.range(), (0.0, 3000.0, 1000.0));
        assert_eq!((chart.said(2500.5), chart.short(2000.0), chart.said(-3.0)), ("$2,500.50".to_string(), "$2,000".to_string(), "-$3.00".to_string()));
        assert!(!chart.written && !chart.is_empty());
        // Nothing matched: every line is there and nothing is in it.
        assert!(Chart::of(&spec, &json!({"labels": [], "series": []})).is_empty());
    }

    #[test]
    fn a_lifts_line_leaves_out_the_weeks_it_was_not_done_and_starts_near_its_lowest() {
        let spec = Spec::read(r#"{"type": "line", "gym": {"measure": "e1rm", "lift": "Bench Press"}}"#).unwrap();
        let answer = json!({"measure": "e1rm", "unit": "kg", "labels": ["Nov 2", "Nov 9", "Nov 16"], "series": [{"name": "Bench Press", "values": [61.5, null, 64.0]}]});
        let chart = Chart::of(&spec, &answer);
        assert_eq!((chart.labels.clone(), chart.lines[0].values.clone()), (vec!["Nov 2".to_string(), "Nov 16".to_string()], vec![Some(61.5), Some(64.0)]));
        assert_eq!(chart.range(), (61.0, 64.0, 1.0));
        assert_eq!((chart.said(61.5), chart.short(64.0)), ("61.5 kg".to_string(), "64 kg".to_string()));
        let counted = Chart { unit: Unit::Of("sessions".to_string()), ..chart };
        assert_eq!((counted.said(3.0), counted.short(3.0)), ("3 sessions".to_string(), "3".to_string()));
    }

    #[test]
    fn numbers_written_in_the_reply_are_drawn_as_written() {
        let block = r#"{"type": "line", "title": "Savings, projected", "data": {"labels": ["Nov", "Dec", 2027], "series": [{"name": "Savings", "values": [4600, "5000.50", "n/a"], "projected": true}]}}"#;
        let spec = Spec::read(block).unwrap();
        assert_eq!(spec.asks(), Some(("money.lists", json!({}))));
        let chart = Chart::of(&spec, &json!({"currency": "EUR", "fraction_digits": 2}));
        assert_eq!((chart.labels.len(), chart.lines[0].values.clone()), (2, vec![Some(4600.0), Some(5000.5)]));
        assert_eq!((Chart::name_of(&chart.lines[0]), chart.said(5000.5)), ("Savings (projected)".to_string(), "\u{20ac}5,000.50".to_string()));
        assert!(chart.written && chart.from_zero);
        // In a unit it asks the engine nothing.
        let weight = Spec::read(r#"{"type": "line", "data": {"unit": "kg", "labels": ["a", "b"], "series": [{"name": "Weight", "values": [80, 75.5]}]}}"#).unwrap();
        assert_eq!((weight.asks(), weight.changes_on()), (None, None));
        assert!(!Chart::of(&weight, &Value::Null).from_zero);
        // Numbers too small, or too far apart, for an axis of their own still give one to divide by.
        let gym = Spec::read(r#"{"type": "line", "gym": {"measure": "sets"}}"#).unwrap();
        for values in ["[1e-323]", "[1e-323, 2e-323]", "[-1.7e308, 1.7e308]", "[5, 5]"] {
            let spec = Spec::read(&format!(r#"{{"type": "bar", "data": {{"unit": "x", "labels": ["a", "b"], "series": [{{"values": {values}}}]}}}}"#)).unwrap();
            let answer: Value = serde_json::from_str(&format!(r#"{{"labels": ["a", "b"], "series": [{{"values": {values}}}]}}"#)).unwrap();
            for chart in [Chart::of(&spec, &Value::Null), Chart::of(&gym, &answer)] {
                let (lo, hi, step) = chart.range();
                assert!([lo, hi, step].iter().all(|n| n.is_finite()) && step > 0.0 && hi > lo && (hi - lo).is_finite(), "{values}: {:?}", (lo, hi, step));
            }
        }
        assert_eq!(Chart::of(&Spec::read(r#"{"type": "bar", "data": {"unit": "x", "labels": ["a"], "series": [{"values": [1e-323]}]}}"#).unwrap(), &Value::Null).range(), (0.0, 0.25, 0.25));
        // A block that names nothing to draw is no chart.
        assert_eq!(Spec::read(r#"{"type": "bar", "title": "x"}"#), None);
        assert_eq!(Spec::read(r#"{"type": "radar", "query": {}}"#), None);
    }
}

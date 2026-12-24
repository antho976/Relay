//! Tags a web page has and a design has no kind for (`<input>`, `<ul>`, `<table>`, `<hr>`, `<svg>`,
//! `<path d=…>`), written out as the frames, texts and paths that draw them. Run once a markup's
//! parts are placed, so a part a design calls `input` is that part.
//!
//! What a tag says that is not its own (a place, a size, a fill) is said of its outermost node.
//! With an `id`, the nodes inside take ids that follow from it (`email.1`), as a part's do.

use super::markup::{field, number, numbers, El, Part};
use super::path_data::{self, Segment};
use super::MAX_POINTS;

/// Quiet lines and marks that show on a light ground and on a dark one.
const LINE: &str = "#8C8C8C66";
const FAINT: &str = "#8C8C8C40";
const HINT: &str = "#7A7A7A";
/// How strong a field's placeholder is, in the colour its ground gives words: read on any.
const ASKED: &str = "0.68";
const ACCENT: &str = "#2563EB";

/// Shapes with words in them that no kind draws: a flowchart's, and a few others.
const SHAPES: &[&str] = &["parallelogram", "trapezoid", "database", "document", "cloud", "heart", "speech", "bubble", "block-arrow"];

/// Whether `tag` is one this file writes out.
pub(super) fn known(tag: &str) -> bool {
    matches!(tag, "input" | "textarea" | "select" | "checkbox" | "radio" | "switch" | "slider" | "hr" | "divider" | "ul" | "ol" | "li" | "table" | "code" | "pre" | "svg") || SHAPES.contains(&tag)
}

/// Whether `tag` holds nothing on a web page, so it ends where it starts, `/` or not.
pub(super) fn void(tag: &str) -> bool {
    matches!(tag, "br" | "hr" | "input" | "img")
}

fn attr<'a>(el: &'a El, name: &str) -> Option<&'a str> {
    el.attrs.iter().find(|(key, _)| key == name).map(|(_, value)| value.as_str())
}

fn on(el: &El, name: &str) -> bool {
    attr(el, name).is_some_and(|value| value != "false")
}

/// The makings of one tag's nodes: the line it stands on, and the id those inside follow from.
struct Maker {
    line: u32,
    id: Option<String>,
    made: u32,
}

impl Maker {
    fn of(el: &El) -> Maker {
        Maker { line: el.line, id: attr(el, "id").map(str::to_string), made: 0 }
    }

    fn el(&mut self, tag: &str, attrs: &[(&str, &str)], parts: Vec<Part>) -> El {
        self.made += 1;
        let id = self.id.iter().map(|id| ("id".to_string(), format!("{id}.{}", self.made)));
        El { tag: tag.into(), attrs: id.chain(attrs.iter().map(|(k, v)| (k.to_string(), v.to_string()))).collect(), parts, line: self.line, open: false }
    }

    fn node(&mut self, tag: &str, attrs: &[(&str, &str)], parts: Vec<Part>) -> Part {
        Part::El(self.el(tag, attrs, parts))
    }

    /// The outermost node: `el` as `tag`, its own `attrs` where it does not say otherwise, and
    /// without those only this file reads (`mine`).
    fn outer(&self, el: El, tag: &str, attrs: &[(&str, &str)], mine: &[&str], parts: Vec<Part>) -> El {
        let said: Vec<(String, String)> = el.attrs.into_iter().filter(|(key, _)| !mine.contains(&key.as_str())).collect();
        let given: Vec<String> = said.iter().map(|(key, _)| field(key)).collect();
        let mut all: Vec<(String, String)> = attrs.iter().filter(|(key, _)| !given.contains(&field(key))).map(|(k, v)| (k.to_string(), v.to_string())).collect();
        all.extend(said);
        El { tag: tag.into(), attrs: all, parts, line: el.line, open: el.open }
    }
}

fn words(text: &str) -> Vec<Part> {
    vec![Part::Text(text.to_string())]
}

fn blank(parts: &[Part]) -> bool {
    parts.iter().all(|part| matches!(part, Part::Text(text) if text.trim().is_empty()))
}

/// Whether `parts` are words alone, some of them marked.
fn said(parts: &[Part]) -> bool {
    parts.iter().all(|part| match part {
        Part::Text(_) => true,
        Part::El(el) => matches!(el.tag.as_str(), "b" | "strong" | "i" | "em" | "u" | "s" | "del" | "span" | "br" | "code") && said(&el.parts),
    })
}

/// `els` with every such tag written out, however deep. Never deeper than they came by more than
/// a table's or a list's two frames a level.
pub(super) fn expand(els: Vec<El>, warnings: &mut Vec<String>) -> Vec<El> {
    els.into_iter().map(|el| one(el, warnings)).collect()
}

fn one(mut el: El, warnings: &mut Vec<String>) -> El {
    // Words keep the tags that mark them, and a model its solids.
    let words = super::markup::kind_of(&el.tag).is_some_and(|(kind, _)| super::markup::holds_words(kind));
    if known(&el.tag) || (el.tag == "path" && attr(&el, "d").is_some()) {
        el = written(el, warnings);
    }
    // A web page's blocks stand one under another; children that say where they stand do not.
    if matches!(el.tag.as_str(), "div" | "card" | "section" | "container" | "panel" | "view") {
        let laid = el.attrs.iter().any(|(key, _)| matches!(field(key).as_str(), "layout" | "row" | "col" | "column" | "wrap" | "display" | "chart" | "model"));
        let placed = |child: &El| child.attrs.iter().any(|(key, _)| matches!(field(key).as_str(), "x" | "y" | "absolute" | "pin_x" | "pin_y"));
        let mut inside = el.parts.iter().filter_map(|part| if let Part::El(child) = part { Some(child) } else { None }).peekable();
        if !laid && inside.peek().is_some() && !inside.any(placed) {
            el.attrs.push(("layout".into(), "column".into()));
        }
    }
    if !words && el.tag != "model" {
        for part in &mut el.parts {
            if let Part::El(inside) = part {
                let taken = std::mem::replace(inside, El { tag: String::new(), attrs: Vec::new(), parts: Vec::new(), line: 0, open: false });
                *inside = one(taken, warnings);
            }
        }
    }
    el
}

fn written(mut el: El, warnings: &mut Vec<String>) -> El {
    let mut make = Maker::of(&el);
    let parts = std::mem::take(&mut el.parts);
    let accent = attr(&el, "accent").unwrap_or(ACCENT).to_string();
    let checked = on(&el, "checked") || on(&el, "on");
    let kind = if el.tag == "input" { attr(&el, "type").unwrap_or("text").to_string() } else { el.tag.clone() };
    match kind.as_str() {
        "checkbox" | "radio" | "switch" => {
            let label = attr(&el, "label").map(words).unwrap_or(parts);
            let mark = match kind.as_str() {
                "switch" => {
                    let knob = make.node("ellipse", &[("w", "20"), ("h", "20"), ("fill", "#FFFFFF")], Vec::new());
                    make.node("row", &[("w", "44"), ("h", "24"), ("r", "12"), ("pad", "2"), ("items", "center"), ("justify", if checked { "end" } else { "start" }), ("fill", if checked { &accent } else { LINE })], vec![knob])
                }
                "radio" => {
                    let dot = checked.then(|| make.node("ellipse", &[("w", "8"), ("h", "8"), ("fill", "#FFFFFF")], Vec::new()));
                    let edge = if checked { accent.as_str() } else { HINT };
                    make.node("row", &[("w", "20"), ("h", "20"), ("r", "10"), ("items", "center"), ("justify", "center"), ("stroke", edge), ("sw", "2"), ("fill", if checked { &accent } else { "#00000000" })], dot.into_iter().collect())
                }
                _ => {
                    let tick = checked.then(|| make.node("icon", &[("icon", "check"), ("size", "14"), ("color", "#FFFFFF"), ("sw", "3")], Vec::new()));
                    let edge = if checked { accent.as_str() } else { HINT };
                    make.node("row", &[("w", "20"), ("h", "20"), ("r", "5"), ("items", "center"), ("justify", "center"), ("stroke", edge), ("sw", "2"), ("fill", if checked { &accent } else { "#00000000" })], tick.into_iter().collect())
                }
            };
            let mut held = vec![mark];
            if !blank(&label) {
                held.push(make.node("text", &[], label));
            }
            make.outer(el, "row", &[("gap", "10"), ("items", "center"), ("w", "hug")], &["type", "checked", "on", "label", "accent", "value"], held)
        }
        "slider" | "range" => {
            let share = |name: &str, other: f64| attr(&el, name).and_then(number).unwrap_or(other);
            let (min, max) = (share("min", 0.), share("max", 100.));
            let at = if max > min { ((share("value", (min + max) / 2.) - min) / (max - min)).clamp(0., 1.) } else { 0. };
            let wide = share("w", share("width", 240.)).max(20.);
            let (track, knob) = (format!("{}", (wide * at).round()), format!("{}", ((wide - 20.) * at).round()));
            let full = format!("{wide}");
            let held = vec![
                make.node("rect", &[("x", "0"), ("y", "8"), ("w", &full), ("h", "4"), ("r", "2"), ("fill", LINE)], Vec::new()),
                make.node("rect", &[("x", "0"), ("y", "8"), ("w", &track), ("h", "4"), ("r", "2"), ("fill", &accent)], Vec::new()),
                make.node("ellipse", &[("x", &knob), ("y", "0"), ("w", "20"), ("h", "20"), ("fill", "#FFFFFF"), ("shadow", "0 1 4 #00000040")], Vec::new()),
            ];
            make.outer(el, "frame", &[("w", &full), ("h", "20"), ("clip", "false")], &["type", "min", "max", "value", "accent"], held)
        }
        "hr" | "divider" => {
            let upright = on(&el, "vertical");
            let size: &[(&str, &str)] = if upright { &[("w", "1"), ("h", "fill"), ("fill", FAINT)] } else { &[("w", "fill"), ("h", "1"), ("fill", FAINT)] };
            // A rule's colour is its fill.
            for (key, _) in &mut el.attrs {
                if matches!(key.as_str(), "color" | "stroke") { *key = "fill".into(); }
            }
            make.outer(el, "rect", size, &["vertical"], Vec::new())
        }
        "code" | "pre" => make.outer(el, "text", &[("font", "Geist Mono"), ("size", "13")], &[], parts),
        "ul" | "ol" => {
            let numbered = kind == "ol";
            let mut held = Vec::new();
            let mut count = attr(&el, "start").and_then(number).unwrap_or(1.) as i64;
            for part in parts {
                match part {
                    Part::El(item) if item.tag == "li" => {
                        let mark = if numbered { format!("{count}.") } else { "•".to_string() };
                        count += 1;
                        held.push(Part::El(entry(item, &mark, numbered, &mut make)));
                    }
                    Part::Text(text) if text.trim().is_empty() => {}
                    other => held.push(other),
                }
            }
            make.outer(el, "col", &[("gap", "8")], &["start", "type"], held)
        }
        "li" => {
            el.parts = parts;
            entry(el, "•", false, &mut make)
        }
        "table" => table(el, parts, make),
        "svg" => svg(el, parts, make, warnings),
        tag if SHAPES.contains(&tag) => shape(el, parts, make, warnings),
        "path" => {
            let d = attr(&el, "d").unwrap_or_default().to_string();
            let place = |name: &str| attr(&el, name).and_then(number).unwrap_or(0.);
            let (x, y) = (place("x"), place("y"));
            let stroked = attr(&el, "stroke").is_some_and(|stroke| stroke != "none") || attr(&el, "stroke_gradient").is_some();
            let filled = ["fill", "bg", "gradient"].iter().any(|name| attr(&el, name).is_some_and(|fill| fill != "none"));
            match outlines(&d) {
                Ok(found) => {
                    let mut said: Vec<(String, String)> = el.attrs.iter().filter(|(key, _)| !matches!(key.as_str(), "d" | "x" | "y")).cloned().collect();
                    let nodes = drawn(&found, filled, stroked || !filled, (x, y));
                    if filled && !stroked {
                        said.retain(|(key, _)| key != "stroke");
                        said.push(("stroke".into(), "#00000000".into()));
                    }
                    if let [(points, closed, _, at)] = &nodes[..] {
                        said.extend([("x".into(), at.0.to_string()), ("y".into(), at.1.to_string()), ("points".into(), points.clone())]);
                        if *closed { said.push(("closed".into(), "true".into())); }
                        return El { tag: "path".into(), attrs: said, parts: Vec::new(), line: el.line, open: el.open };
                    }
                    // Many outlines: one node filled with all of them, and a node for each one's stroke.
                    let looks: Vec<(String, String)> = said.iter().filter(|(key, _)| !matches!(key.as_str(), "id" | "name" | "opacity" | "rotation" | "blend" | "blur")).cloned().collect();
                    let held = nodes.into_iter().map(|(points, closed, fill, at)| {
                        let mut one = make.el("path", &[("points", &points), ("x", &at.0.to_string()), ("y", &at.1.to_string())], Vec::new());
                        if closed { one.attrs.push(("closed".into(), "true".into())); }
                        one.attrs.extend(looks.iter().filter(|(key, _)| {
                            let field = field(key);
                            if fill { !field.starts_with("stroke") && field != "dash" } else { field != "fill" && field != "gradient" }
                        }).cloned());
                        if fill { one.attrs.push(("stroke".into(), "#00000000".into())); }
                        Part::El(one)
                    }).collect();
                    said.retain(|(key, _)| matches!(key.as_str(), "id" | "name" | "opacity" | "rotation" | "blend" | "blur"));
                    El { tag: "group".into(), attrs: said, parts: held, line: el.line, open: el.open }
                }
                Err(why) => {
                    warnings.push(format!("line {} <path>: d: {why}; it was left out", el.line));
                    El { tag: "group".into(), attrs: el.attrs.into_iter().filter(|(key, _)| key == "id" || key == "name").collect(), parts: Vec::new(), line: el.line, open: el.open }
                }
            }
        }
        // A field to type in, with its value or, fainter, what it asks for.
        _ => {
            let own = if kind == "select" { attr(&el, "value").map(words).unwrap_or(parts) } else { parts };
            let (said, faint) = match attr(&el, "value") {
                Some(value) if kind == "password" => (words(&"•".repeat(value.chars().count().clamp(1, 24))), false),
                Some(value) if !value.is_empty() => (words(value), false),
                _ if !blank(&own) => (own, false),
                _ => (words(attr(&el, "placeholder").unwrap_or(" ")), true),
            };
            // A colour said of the field is its words', what it asks for among them.
            let own = el.attrs.iter().any(|(key, _)| field(key) == "color");
            let look: &[(&str, &str)] = if faint && !own { &[("w", "fill"), ("opacity", ASKED)] } else { &[("w", "fill")] };
            // What a select holds may be its options: the first is the one it shows.
            let said = match &said[..] {
                parts if kind == "select" => parts.iter().find_map(|part| match part { Part::El(el) => Some(el.parts.clone()), Part::Text(_) => None }).unwrap_or_else(|| parts.to_vec()),
                parts => parts.to_vec(),
            };
            let mut held = vec![];
            if let Some(icon) = attr(&el, "icon") {
                held.push(make.node("icon", &[("icon", icon), ("size", "18"), ("color", HINT)], Vec::new()));
            }
            held.push(make.node("text", look, said));
            if kind == "select" {
                held.push(make.node("icon", &[("icon", "chevron-down"), ("size", "16"), ("color", HINT)], Vec::new()));
            }
            let size: &[(&str, &str)] = match kind.as_str() {
                "textarea" => &[("h", "96"), ("pad", "12 14"), ("items", "start")],
                _ => &[("h", "44"), ("pad", "0 14"), ("items", "center")],
            };
            let looks = [size, &[("w", "fill"), ("r", "8"), ("gap", "10"), ("stroke", LINE)]].concat();
            make.outer(el, "row", &looks, &["type", "value", "placeholder", "icon", "accent", "label", "checked"], held)
        }
    }
}

/// One entry of a list: its mark, then what it says.
fn entry(mut el: El, mark: &str, numbered: bool, list: &mut Maker) -> El {
    if attr(&el, "id").is_none() {
        if let Some(id) = &list.id {
            list.made += 1;
            el.attrs.insert(0, ("id".into(), format!("{id}.{}", list.made)));
        }
    }
    let mut make = Maker::of(&el);
    let parts = std::mem::take(&mut el.parts);
    let bullet = make.node("text", if numbered { &[("w", "20")] } else { &[("w", "12")] }, words(mark));
    let body = if said(&parts) { make.node("text", &[("w", "fill")], parts) } else { make.node("col", &[("w", "fill"), ("gap", "8")], parts) };
    make.outer(el, "row", &[("gap", "4"), ("w", "fill")], &["value"], vec![bullet, body])
}

/// A table: a row for each `<tr>`, its cells sharing the width, a line under each but the last.
fn table(el: El, parts: Vec<Part>, mut make: Maker) -> El {
    let mut rows = Vec::new();
    fn gather(parts: Vec<Part>, head: bool, rows: &mut Vec<(El, bool)>) {
        for part in parts {
            if let Part::El(mut el) = part {
                match el.tag.as_str() {
                    "thead" | "tbody" | "tfoot" => gather(std::mem::take(&mut el.parts), el.tag == "thead", rows),
                    "tr" => rows.push((el, head)),
                    _ => {}
                }
            }
        }
    }
    gather(parts, false, &mut rows);
    let last = rows.len().saturating_sub(1);
    let pad = attr(&el, "pad").or(attr(&el, "padding")).unwrap_or("12 16").to_string();
    let held = rows.into_iter().enumerate().map(|(at, (mut row, head))| {
        let cells = std::mem::take(&mut row.parts);
        let row_id = make.el("row", &[], Vec::new()).attrs;
        if attr(&row, "id").is_none() {
            row.attrs.splice(0..0, row_id);
        }
        let mut make = Maker::of(&row);
        let cells: Vec<Part> = cells.into_iter().filter_map(|cell| match cell {
            Part::El(mut cell) if matches!(cell.tag.as_str(), "td" | "th") => {
                let bold = head || cell.tag == "th";
                let parts = std::mem::take(&mut cell.parts);
                let id = make.el("text", &[], Vec::new()).attrs;
                if attr(&cell, "id").is_none() {
                    cell.attrs.splice(0..0, id);
                }
                let own = Maker::of(&cell);
                let wide: &[(&str, &str)] = &[("w", "fill")];
                Some(Part::El(if said(&parts) {
                    let looks = if bold { [wide, &[("weight", "600")]].concat() } else { wide.to_vec() };
                    own.outer(cell, "text", &looks, &["colspan", "scope"], parts)
                } else {
                    own.outer(cell, "row", &[("w", "fill"), ("gap", "8"), ("items", "center")], &["colspan", "scope"], parts)
                }))
            }
            _ => None,
        }).collect();
        let line: &[(&str, &str)] = if at < last { &[("stroke", FAINT), ("stroke_widths", "0 0 1 0")] } else { &[] };
        Part::El(make.outer(row, "row", &[&[("w", "fill"), ("gap", "16"), ("items", "center"), ("pad", pad.as_str())], line].concat(), &[], cells))
    }).collect();
    make.outer(el, "col", &[("gap", "0")], &["pad", "padding", "border", "cellpadding", "cellspacing"], held)
}

/// One of [`SHAPES`]: a frame of its size with its outline under its words, which stand in the
/// middle. Its looks (fill, stroke, shadow) are the outline's.
fn shape(mut el: El, parts: Vec<Part>, mut make: Maker, warnings: &mut Vec<String>) -> El {
    let mut size = |name: &str, long: &str, other: f64| {
        let said = attr(&el, name).or(attr(&el, long));
        if let Some(said) = said.filter(|said| number(said).is_none()) {
            warnings.push(format!("line {} <{}>: its {long} is a number of px, not {said:?}; {other} was used", el.line, el.tag));
        }
        said.and_then(number).filter(|n| *n >= 8.).unwrap_or(other)
    };
    let (w, h) = (size("w", "width", 160.), size("h", "height", 96.));
    el.attrs.retain(|(key, _)| !matches!(key.as_str(), "w" | "h" | "width" | "height"));
    let clear = "#00000000";
    // What is under its words, then lines over it; and the room its words leave at the foot.
    let (body, over, foot) = match el.tag.as_str() {
        "parallelogram" => {
            let s = (h * 0.5).min(w * 0.25);
            (format!("M{s} 0H{w}L{} {h}H0Z", w - s), None, 0.)
        }
        "trapezoid" => {
            let s = (h * 0.4).min(w * 0.2);
            (format!("M{s} 0H{}L{w} {h}H0Z", w - s), None, 0.)
        }
        "database" => {
            let (rx, ry) = (w / 2., (h * 0.14).min(14.));
            (format!("M0 {ry}A{rx} {ry} 0 0 1 {w} {ry}V{}A{rx} {ry} 0 0 1 0 {}Z", h - ry, h - ry), Some(format!("M0 {ry}A{rx} {ry} 0 0 0 {w} {ry}")), 0.)
        }
        "document" => {
            let a = (h * 0.15).min(16.);
            (format!("M0 0H{w}V{}Q{} {} {} {}T0 {}Z", h - a, w * 0.75, h - 2.5 * a, w / 2., h - a, h - a), None, a)
        }
        "block-arrow" => {
            let head = h.min(w / 2.);
            (format!("M0 {}H{}V0L{w} {}L{} {h}V{}H0Z", h * 0.25, w - head, h / 2., w - head, h * 0.75), None, 0.)
        }
        "speech" | "bubble" => {
            let (r, tail) = ((h / 4.).min(14.).min(w / 4.), (h * 0.2).min(14.));
            let arc = |x: f64, y: f64| format!("a{r} {r} 0 0 1 {x} {y}");
            (format!("M{r} 0H{}{}V{}{}H{}L{r} {h}V{}{}V{r}{}Z", w - r, arc(r, r), h - tail - r, arc(-r, r), (r + 2. * tail).min(w - r), h - tail, arc(-r, -r), arc(r, -r)), None, tail)
        }
        // Drawn on a grid of their own, and fitted.
        "heart" => (fitted("M12 20s-8-4.5-8-10a4.5 4.5 0 0 1 8-2.8A4.5 4.5 0 0 1 20 10c0 5.5-8 10-8 10z", w, h), None, 0.),
        _ => (fitted("M17 15a4 4 0 0 0 0-8h-.5a6 6 0 0 0-11.2 2A3.5 3.5 0 0 0 6 15z", w, h), None, 0.),
    };
    let looks = ["fill", "gradient", "stroke", "stroke_width", "stroke_gradient", "stroke_cap", "stroke_join", "dash", "shadow", "shadows"];
    let (mine, rest): (Vec<_>, Vec<_>) = std::mem::take(&mut el.attrs).into_iter().partition(|(key, _)| looks.contains(&field(key).as_str()));
    el.attrs = rest;
    let mut outline = |d: &str, over: bool| {
        // Path data, or its points already.
        let said: &[(&str, &str)] = if d.starts_with('M') { &[("absolute", "true"), ("d", d)] } else { &[("absolute", "true"), ("x", "0"), ("y", "0"), ("closed", "true"), ("points", d)] };
        let mut one = make.el("path", said, Vec::new());
        one.attrs.extend(mine.iter().filter(|(key, _)| !over || (field(key).starts_with("stroke") || field(key) == "dash")).cloned());
        let given = |name: &str| mine.iter().any(|(key, _)| field(key).starts_with(name));
        if !over && !given("fill") && !given("gradient") {
            one.attrs.push(("fill".into(), if given("stroke") { clear.into() } else { "#8C8C8C33".into() }));
        }
        if !given("stroke") {
            one.attrs.push(("stroke".into(), if over { LINE.into() } else { clear.into() }));
        }
        Part::El(one)
    };
    let mut held = vec![outline(&body, false)];
    held.extend(over.map(|d| outline(&d, true)));
    let text = attr(&el, "text").or(attr(&el, "label")).map(words).unwrap_or(parts);
    if said(&text) {
        if !blank(&text) {
            held.push(make.node("text", &[("w", "fill"), ("align", "center")], text));
        }
    } else {
        held.extend(text);
    }
    let (w, h, pad) = (w.to_string(), h.to_string(), format!("0 {} {} {}", short(w * 0.12), short(foot), short(w * 0.12)));
    make.outer(el, "row", &[("w", &w), ("h", &h), ("pad", &pad), ("items", "center"), ("justify", "center"), ("clip", "false")], &["text", "label"], held)
}

/// The points of `d` stretched to fill `w` × `h`.
fn fitted(d: &str, w: f64, h: f64) -> String {
    let points: Vec<(f64, f64)> = outlines(d).into_iter().flatten().flat_map(|(points, _)| points).collect();
    let (mut from, mut to) = ((f64::INFINITY, f64::INFINITY), (f64::NEG_INFINITY, f64::NEG_INFINITY));
    for p in &points {
        from = (from.0.min(p.0), from.1.min(p.1));
        to = (to.0.max(p.0), to.1.max(p.1));
    }
    let at = |p: &(f64, f64)| format!("{},{}", short((p.0 - from.0) / (to.0 - from.0) * w), short((p.1 - from.1) / (to.1 - from.1) * h));
    points.iter().map(at).collect::<Vec<_>>().join(" ")
}

type Outline = (Vec<(f64, f64)>, bool);
/// A path node to make: its points, whether it closes, whether it is the filled one, its corner.
type Drawing = (String, bool, bool, (f64, f64));

fn short(n: f64) -> f64 {
    (n * 100.).round() / 100.
}

/// The nodes `found` draw as: one filled with all of them, a line across and back joining each to
/// the next (which adds nothing to a fill, so a hole stays one), and, when they are stroked too,
/// one for each. A single outline is one node.
fn drawn(found: &[Outline], filled: bool, stroked: bool, (x, y): (f64, f64)) -> Vec<Drawing> {
    let node = |points: &[(f64, f64)], closed: bool, fill: bool| -> Drawing {
        let least = |of: fn(&(f64, f64)) -> f64| points.iter().map(of).fold(f64::INFINITY, f64::min);
        let (left, top) = (least(|p| p.0), least(|p| p.1));
        // A corner's two points go together or not at all; the points between go first.
        let twin = |i: usize| (i > 0 && points[i - 1] == points[i]) || points.get(i + 1) == Some(&points[i]);
        let kept = |step: usize, corners: bool| points.iter().enumerate().filter(move |(i, _)| i % step == 0 || corners && twin(*i)).map(|(_, p)| p);
        let (step, corners) = (1..=8).map(|step| (step, true)).find(|(step, _)| kept(*step, true).count() <= MAX_POINTS)
            .unwrap_or((points.len().div_ceil(MAX_POINTS).max(1), false));
        let said: Vec<String> = kept(step, corners).map(|p| format!("{},{}", short(p.0 - left), short(p.1 - top))).collect();
        (said.join(" "), closed, fill, (short(left + x), short(top + y)))
    };
    if let [(points, closed)] = found {
        return vec![node(points, *closed, false)];
    }
    let mut out = Vec::new();
    if filled {
        let mut all: Vec<(f64, f64)> = Vec::new();
        for (points, _) in found {
            let (first, last) = (points[0], points[points.len() - 1]);
            all.push(first);
            all.extend(points);
            all.extend([last, first, first]);
        }
        for (points, _) in found[..found.len() - 1].iter().rev() {
            all.extend([points[0]; 2]);
        }
        out.push(node(&all, true, true));
    }
    if stroked {
        out.extend(found.iter().map(|(points, closed)| node(points, *closed, false)));
    }
    out
}

/// SVG path data as the points along it, an outline for each move that draws something. A path is
/// drawn turning gently at each of its points, as a pen's is; one written twice is a corner, so
/// each end of a command that is not an outline's is.
fn outlines(d: &str) -> Result<Vec<Outline>, String> {
    let mut found: Vec<Outline> = Vec::new();
    let mut now: Vec<(f64, f64)> = Vec::new();
    let (mut at, mut start, mut last) = ((0., 0.), (0., 0.), (' ', (0., 0.)));
    let end = |now: &mut Vec<(f64, f64)>, closed: bool, found: &mut Vec<Outline>| {
        if now.len() > 1 { found.push((std::mem::take(now), closed)); } else { now.clear(); }
    };
    for Segment { command, args } in path_data::parse(d)? {
        let base = if command.is_ascii_lowercase() { at } else { (0., 0.) };
        let p = |i: usize| (base.0 + args[i], base.1 + args[i + 1]);
        if now.is_empty() && !matches!(command, 'M' | 'm') {
            now.push(at);
        }
        if now.len() > 1 && !matches!(command, 'M' | 'm' | 'Z' | 'z') {
            now.push(at);
        }
        // Where the curve before leans, mirrored: a smooth curve starts that way.
        let lean = |kinds: &str| if kinds.contains(last.0) { (2. * at.0 - last.1.0, 2. * at.1 - last.1.1) } else { at };
        let mut handle = at;
        let to = match command.to_ascii_uppercase() {
            'M' => {
                end(&mut now, false, &mut found);
                start = p(0);
                now.push(start);
                p(0)
            }
            'Z' => {
                end(&mut now, true, &mut found);
                start
            }
            'H' => { now.push((base.0 + args[0], at.1)); (base.0 + args[0], at.1) }
            'V' => { now.push((at.0, base.1 + args[0])); (at.0, base.1 + args[0]) }
            'C' => { handle = p(2); curve(&mut now, [at, p(0), p(2), p(4)]); p(4) }
            'S' => { let first = lean("CS"); handle = p(0); curve(&mut now, [at, first, p(0), p(2)]); p(2) }
            'Q' | 'T' => {
                let (by, to) = if args.len() == 4 { (p(0), p(2)) } else { (lean("QT"), p(0)) };
                handle = by;
                let third = |a: (f64, f64)| (a.0 + (by.0 - a.0) * 2. / 3., a.1 + (by.1 - a.1) * 2. / 3.);
                curve(&mut now, [at, third(at), third(to), to]);
                to
            }
            'A' => { arc(&mut now, at, &args, p(5)); p(5) }
            _ => { now.push(p(0)); p(0) }
        };
        last = (command.to_ascii_uppercase(), handle);
        at = to;
        if now.len() + found.iter().map(|(points, _)| points.len()).sum::<usize>() > 20 * MAX_POINTS {
            return Err("it has too many curves".into());
        }
    }
    end(&mut now, false, &mut found);
    if found.is_empty() { Err("it draws nothing".into()) } else { Ok(found) }
}

fn curve(out: &mut Vec<(f64, f64)>, [a, b, c, d]: [(f64, f64); 4]) {
    let apart = |p: (f64, f64), q: (f64, f64)| (p.0 - q.0).hypot(p.1 - q.1);
    // A point about every 4 px, and enough of them that a small curve still turns.
    let steps = ((apart(a, b) + apart(b, c) + apart(c, d)) / 4.).ceil().clamp(8., 64.) as u32;
    for step in 1..=steps {
        let u = f64::from(step) / f64::from(steps);
        let v = 1. - u;
        let (p, q, r, s) = (v * v * v, 3. * v * v * u, 3. * v * u * u, u * u * u);
        out.push((p * a.0 + q * b.0 + r * c.0 + s * d.0, p * a.1 + q * b.1 + r * c.1 + s * d.1));
    }
}

/// An arc of an ellipse, as SVG's `A` says one (its appendix B.2.4).
fn arc(out: &mut Vec<(f64, f64)>, from: (f64, f64), args: &[f64], to: (f64, f64)) {
    let (mut rx, mut ry, (sin, cos)) = (args[0].abs(), args[1].abs(), args[2].to_radians().sin_cos());
    if rx < 1e-9 || ry < 1e-9 || from == to {
        out.push(to);
        return;
    }
    let (dx, dy) = ((from.0 - to.0) / 2., (from.1 - to.1) / 2.);
    let (x, y) = (cos * dx + sin * dy, cos * dy - sin * dx);
    let grow = (x / rx).powi(2) + (y / ry).powi(2);
    if grow > 1. {
        rx *= grow.sqrt();
        ry *= grow.sqrt();
    }
    let below = (rx * y).powi(2) + (ry * x).powi(2);
    let share = (((rx * ry).powi(2) - below) / below).max(0.).sqrt() * if (args[3] != 0.) == (args[4] != 0.) { -1. } else { 1. };
    let (cx, cy) = (share * rx * y / ry, -share * ry * x / rx);
    let middle = (cos * cx - sin * cy + (from.0 + to.0) / 2., sin * cx + cos * cy + (from.1 + to.1) / 2.);
    let first = ((y - cy) / ry).atan2((x - cx) / rx);
    let mut sweep = ((-y - cy) / ry).atan2((-x - cx) / rx) - first;
    let whole = std::f64::consts::TAU;
    if args[4] != 0. && sweep < 0. { sweep += whole } else if args[4] == 0. && sweep > 0. { sweep -= whole }
    let steps = (sweep.abs() * rx.max(ry) / 4.).ceil().clamp((sweep.abs() * 4.).ceil().max(2.), 128.) as u32;
    // Even, so half a circle's points hold its furthest one.
    let steps = steps.next_multiple_of(2);
    for step in 1..steps {
        let (s, c) = (first + sweep * f64::from(step) / f64::from(steps)).sin_cos();
        out.push((middle.0 + cos * rx * c - sin * ry * s, middle.1 + sin * rx * c + cos * ry * s));
    }
    out.push(to);
}

/// An `<svg>` as a frame of its shapes, fitted from its `viewBox` onto its size. What it says of
/// looks (`fill`, `stroke`) is its shapes' where they do not say.
fn svg(mut el: El, parts: Vec<Part>, mut make: Maker, warnings: &mut Vec<String>) -> El {
    let size = |el: &El, name: &str, long: &str| attr(el, name).or(attr(el, long)).and_then(number);
    let (w, h) = (size(&el, "w", "width"), size(&el, "h", "height"));
    let view = attr(&el, "viewBox").or(attr(&el, "viewbox")).and_then(numbers).filter(|v| v.len() == 4 && v[2] > 0. && v[3] > 0.)
        .unwrap_or_else(|| vec![0., 0., w.unwrap_or(24.), h.unwrap_or(24.)]);
    let (w, h) = match (w, h) {
        (Some(w), Some(h)) => (w, h),
        (Some(w), None) => (w, w * view[3] / view[2]),
        (None, Some(h)) => (h * view[2] / view[3], h),
        (None, None) => (view[2], view[3]),
    };
    let scale = (w / view[2]).min(h / view[3]);
    let fit = Fit { scale, dx: (w - view[2] * scale) / 2. - view[0] * scale, dy: (h - view[3] * scale) / 2. - view[1] * scale };
    let mut looks = vec![("fill".to_string(), "#000000".to_string())];
    look(&el, &mut looks);
    el.attrs.retain(|(key, _)| !LOOKS.contains(&field(key).as_str()));
    let mut held = Vec::new();
    fit.shapes(parts, &looks, &mut make, &mut held, warnings);
    let (w, h) = (short(w).to_string(), short(h).to_string());
    make.outer(el, "frame", &[("w", &w), ("h", &h), ("fill", "#00000000")], &["viewBox", "viewbox", "xmlns"], held)
}

/// What a shape in an SVG takes from what holds it.
const LOOKS: &[&str] = &["fill", "stroke", "stroke_width", "stroke_cap", "stroke_join", "dash"];

/// `looks` with what `el` says of them in place of what was there.
fn look(el: &El, looks: &mut Vec<(String, String)>) {
    for (key, value) in &el.attrs {
        let key = field(key);
        if LOOKS.contains(&key.as_str()) {
            looks.retain(|(had, _)| *had != key);
            looks.push((key, if value == "currentColor" { HINT.into() } else { value.clone() }));
        }
    }
}

struct Fit {
    scale: f64,
    dx: f64,
    dy: f64,
}

impl Fit {
    fn shapes(&self, parts: Vec<Part>, looks: &[(String, String)], make: &mut Maker, held: &mut Vec<Part>, warnings: &mut Vec<String>) {
        for part in parts {
            let Part::El(mut el) = part else { continue };
            let mut own = looks.to_vec();
            look(&el, &mut own);
            if attr(&el, "transform").is_some() {
                warnings.push(format!("line {} <{}>: a transform inside an svg is not read: it is drawn where it stands", el.line, el.tag));
            }
            if el.tag == "g" {
                self.shapes(std::mem::take(&mut el.parts), &own, make, held, warnings);
                continue;
            }
            let get = |name: &str| attr(&el, name).and_then(number).unwrap_or(0.);
            // Each shape as path data, so one rule fits and draws them all.
            let round = |cx: f64, cy: f64, rx: f64, ry: f64| format!("M{} {cy}A{rx} {ry} 0 1 0 {} {cy}A{rx} {ry} 0 1 0 {} {cy}Z", cx - rx, cx + rx, cx - rx);
            let d = match el.tag.as_str() {
                "path" => attr(&el, "d").unwrap_or_default().to_string(),
                "circle" => round(get("cx"), get("cy"), get("r"), get("r")),
                "ellipse" => round(get("cx"), get("cy"), get("rx"), get("ry")),
                "line" => format!("M{} {}L{} {}", get("x1"), get("y1"), get("x2"), get("y2")),
                "rect" => {
                    let side = |a: &str, b: &str| attr(&el, a).or(attr(&el, b)).and_then(number).unwrap_or(0.);
                    let (x, y, w, h) = (get("x"), get("y"), side("width", "w"), side("height", "h"));
                    let r = side("rx", "r").min(w / 2.).min(h / 2.);
                    if r > 0. {
                        format!("M{} {y}h{}a{r} {r} 0 0 1 {r} {r}v{}a{r} {r} 0 0 1 -{r} {r}h-{}a{r} {r} 0 0 1 -{r} -{r}v-{}a{r} {r} 0 0 1 {r} -{r}Z", x + r, w - 2. * r, h - 2. * r, w - 2. * r, h - 2. * r)
                    } else {
                        format!("M{x} {y}h{w}v{h}h-{w}Z")
                    }
                }
                "polyline" | "polygon" => {
                    let flat = attr(&el, "points").and_then(numbers).unwrap_or_default();
                    let pairs: Vec<String> = flat.as_chunks::<2>().0.iter().map(|[x, y]| format!("{x} {y}")).collect();
                    format!("M{}{}", pairs.join("L"), if el.tag == "polygon" { "Z" } else { "" })
                }
                "title" | "desc" | "defs" | "metadata" => continue,
                other => {
                    warnings.push(format!("line {} <{other}>: not read inside an svg, and was left out", el.line));
                    continue;
                }
            };
            let Ok(mut found) = outlines(&d).map_err(|why| warnings.push(format!("line {} <{}>: {why}; it was left out", el.line, el.tag))) else { continue };
            for (points, _) in &mut found {
                for p in points {
                    *p = (p.0 * self.scale + self.dx, p.1 * self.scale + self.dy);
                }
            }
            let says = |name: &str| own.iter().find(|(key, _)| key == name).map(|(_, value)| value.as_str()).filter(|value| *value != "none");
            let (fill, stroke) = (says("fill").filter(|_| el.tag != "line"), says("stroke"));
            let width = short(says("stroke_width").and_then(number).unwrap_or(1.) * self.scale).to_string();
            // The fill first, then a stroke along each outline's middle, as SVG draws one.
            for (points, closed, filled, at) in drawn(&found, fill.is_some(), stroke.is_some() || fill.is_none(), (0., 0.)) {
                let one = found.len() == 1;
                let (x, y) = (at.0.to_string(), at.1.to_string());
                let clear = "#00000000";
                let mut attrs = vec![("x", x.as_str()), ("y", y.as_str()), ("points", points.as_str())];
                let ends = [("stroke_cap", says("stroke_cap").unwrap_or("butt")), ("stroke_join", says("stroke_join").unwrap_or("miter"))];
                if filled || one {
                    let mut filled = attrs.clone();
                    if closed || fill.is_some() { filled.push(("closed", "true")); }
                    if let Some(fill) = fill {
                        filled.push(("fill", fill));
                        filled.push(("stroke", clear));
                        held.push(make.node("path", &filled, Vec::new()));
                    }
                }
                if stroke.is_some() && (!filled || one) {
                    // A closed shape's stroke stands inside its edge: open and led back to its
                    // start, it stands on it.
                    let mut said = points.split(' ');
                    let (first, last) = (said.next().unwrap_or_default(), said.next_back().unwrap_or_default());
                    let back = if closed { format!("{points} {last} {first}") } else { points.clone() };
                    attrs[2].1 = back.as_str();
                    attrs.extend([("stroke", stroke.unwrap_or(clear)), ("sw", width.as_str())]);
                    attrs.extend(ends);
                    held.push(make.node("path", &attrs, Vec::new()));
                }
            }
        }
    }
}

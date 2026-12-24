//! Words the toolkit's shaped text cannot say: letters of several sizes in one text, space
//! between letters, a stretch raised off its line, and "…" where a text is cut after two lines
//! or more. Each stretch is shaped by the toolkit at its own size, and laid here on lines all of
//! one height: broken where a line may break (the rule the toolkit and `relay-draw` break by),
//! every stretch of a line on the one baseline.
//!
//! A text is laid once, at the design's own size, and painted at any zoom from that, so its
//! lines break where the layout was told they do. Everything else keeps the toolkit's own way.

use gpui::{FontId, FontStyle, FontWeight, GlyphId, Hsla, Pixels, Point, TextRun, Window, WindowTextSystem, font, point, px, size};
use relay_bus::design::{Node, TextAlign, TextRun as Run};
use relay_client::design::text;
use std::collections::HashSet;
use unicode_bidi::BidiInfo;

/// Whether `n`'s words need laying here.
pub fn needed(n: &Node) -> bool {
    let spaced = |spacing: Option<f64>| spacing.is_some_and(|by| by != 0.);
    leftward(n) || spaced(n.letter_spacing) || n.max_lines.is_some_and(|most| most > 1) || n.runs.iter().flatten().any(|run| run.font_size.is_some() || run.rise.is_some() || spaced(run.letter_spacing))
}

/// Whether some of `n`'s words run right to left. The toolkit has those of one line in their
/// order, and of more than one out of their box.
fn leftward(n: &Node) -> bool {
    n.text.as_deref().is_some_and(|text| text.chars().any(|c| matches!(c as u32, 0x590..=0x8FF | 0xFB1D..=0xFDFF | 0xFE70..=0xFEFF)))
}

/// A face as the design names it.
pub fn face(family: Option<&str>, weight: Option<u16>, italic: Option<bool>) -> gpui::Font {
    let mut face = font(gpui::SharedString::from(family.unwrap_or("Geist").to_string()));
    face.weight = FontWeight(f32::from(weight.unwrap_or(400)));
    if italic == Some(true) {
        face.style = FontStyle::Italic;
    }
    face
}

struct Glyph {
    font: FontId,
    id: GlyphId,
    emoji: bool,
    size: f32,
    x: f32,
    y: f32,
    look: usize,
}

struct Mark {
    x: f32,
    y: f32,
    w: f32,
    thick: f32,
    look: usize,
}

#[derive(Default)]
struct Line {
    /// How wide its words are.
    w: f32,
    /// It runs right to left, from the right of its box.
    back: bool,
    glyphs: Vec<Glyph>,
    /// Underlines and strikes, each from its middle.
    marks: Vec<Mark>,
}

/// One line of a text as the window breaks it: the bytes of the drawn text in it, and whether a
/// "…" ends it.
#[derive(Clone, Debug, PartialEq)]
pub struct Row {
    pub from: usize,
    pub to: usize,
    pub dots: bool,
    /// Which way a line of a text that runs both ways does: a line by itself does as its first
    /// letter.
    pub way: Option<char>,
}

/// `n` with its lines broken by hand at `rows`, for the engine to draw as this window lays them.
pub fn broken(n: &Node, rows: &[Row]) -> Node {
    let (words, starts) = text::shown(n);
    let runs = text::run_bytes(n, &starts);
    // The new letters, and whose look each has.
    let (mut said, mut whose) = (String::new(), Vec::new());
    for (nth, row) in rows.iter().enumerate() {
        if nth > 0 {
            said.push('\n');
            whose.push(None);
        }
        if let Some(way) = row.way {
            said.push(way);
            whose.push(None);
        }
        let line = &words[row.from..row.to];
        for (at, c) in line.trim_end_matches(' ').char_indices() {
            said.push(c);
            whose.push(runs.iter().rposition(|(start, end, _)| (*start as usize..*end as usize).contains(&(row.from + at))));
        }
        if row.dots {
            said.push('\u{2026}');
            whose.push(whose.last().copied().flatten());
        }
    }
    let mut own: Vec<(Option<usize>, Run)> = Vec::new();
    for (at, whose) in whose.iter().enumerate() {
        let Some(run) = *whose else { continue };
        match own.last_mut().filter(|(last, look)| *last == Some(run) && look.end as usize == at) {
            Some((_, look)) => look.end += 1,
            None => own.push((Some(run), Run { start: at as u32, end: at as u32 + 1, ..runs[run].2.clone() })),
        }
    }
    let runs = n.runs.is_some().then(|| own.into_iter().map(|(_, look)| look).collect());
    Node { text: Some(said), runs, text_case: None, max_lines: None, ..n.clone() }
}

/// A text laid, in page px from its box's top left.
pub struct Laid {
    /// What each of its lines says.
    pub rows: Vec<Row>,
    lines: Vec<Line>,
    /// The height of one.
    line: f32,
    /// The colour of each stretch that has one of its own; 0 is the text's.
    colors: Vec<Option<String>>,
}

/// How one stretch of a text looks.
struct Look {
    start: usize,
    end: usize,
    font: gpui::Font,
    size: f32,
    spacing: f32,
    rise: f32,
    underline: bool,
    strike: bool,
}

/// What a line may not break inside: a letter with the marks on it, or several drawn as one.
struct Cluster {
    /// Its first byte in the paragraph.
    start: usize,
    glyphs: Vec<Glyph>,
    wide: f32,
    blank: bool,
    ascent: f32,
    descent: f32,
    look: usize,
    /// How deep in turns of direction it stands (UAX #9): odd runs right to left.
    level: u8,
}

/// The looks of `n`'s words from start to end, its runs' over their stretches and its own between.
fn looks(n: &Node, words: &str, starts: &[usize], colors: &mut Vec<Option<String>>) -> Vec<Look> {
    let own_size = n.font_size.unwrap_or(16.);
    let plain = |start: usize, end: usize| Look {
        start, end, font: face(n.font.as_deref(), n.font_weight, n.italic), size: own_size as f32, spacing: n.letter_spacing.unwrap_or(0.) as f32, rise: 0.,
        underline: n.underline == Some(true), strike: n.strike == Some(true),
    };
    let mut looks = Vec::new();
    let mut at = 0;
    colors.push(None);
    let mut add = |look: Look, color: Option<String>| {
        looks.push(look);
        colors.push(color);
    };
    for (start, end, run) in text::run_bytes(n, starts) {
        let (start, end) = (start as usize, (end as usize).min(words.len()));
        if start < at || end <= start {
            continue;
        }
        if start > at {
            add(plain(at, start), None);
        }
        add(Look {
            start, end, font: face(run.font.as_deref().or(n.font.as_deref()), run.font_weight.or(n.font_weight), run.italic.or(n.italic)),
            size: run.font_size.filter(|size| *size > 0.).unwrap_or(own_size) as f32, spacing: run.letter_spacing.or(n.letter_spacing).unwrap_or(0.) as f32, rise: run.rise.unwrap_or(0.) as f32,
            underline: run.underline.or(n.underline) == Some(true), strike: run.strike.or(n.strike) == Some(true),
        }, run.color.clone());
        at = end;
    }
    if at < words.len() {
        add(plain(at, words.len()), None);
    }
    looks
}

/// `words` in one look, all running one way, shaped and taken apart into clusters, `from` bytes
/// into their paragraph.
fn shape(fonts: &WindowTextSystem, words: &str, from: usize, look: &Look, color: usize, level: u8) -> Vec<Cluster> {
    // A stretch with no letter of its own way, a bracket say, is told it.
    let (told, said) = if level % 2 == 1 { ("\u{200F}".len(), format!("\u{200F}{words}")) } else { (0, words.to_string()) };
    let run = TextRun { len: said.len(), font: look.font.clone(), color: Hsla::default(), background_color: None, underline: None, strikethrough: None };
    let laid = fonts.layout_line(&said, px(look.size), &[run], None);
    let (ascent, descent) = (f32::from(laid.ascent), f32::from(laid.descent));
    let mut glyphs: Vec<(usize, Glyph)> = laid.runs.iter().flat_map(|run| run.glyphs.iter().map(|glyph| {
        (glyph.index, Glyph { font: run.font_id, id: glyph.id, emoji: glyph.is_emoji, size: look.size, x: f32::from(glyph.position.x), y: f32::from(glyph.position.y) - look.rise, look: color })
    })).collect();
    glyphs.sort_by_key(|(index, _)| *index);
    let mut clusters: Vec<(f32, Cluster)> = Vec::new();
    // The mark it was told by is none of its words.
    for (index, glyph) in glyphs.into_iter().filter(|(index, _)| *index >= told) {
        let start = from + index - told;
        if clusters.last().is_none_or(|(_, last)| last.start != start) {
            let blank = words.get(index - told..).and_then(|rest| rest.chars().next()).is_some_and(char::is_whitespace);
            clusters.push((glyph.x, Cluster { start, glyphs: Vec::new(), wide: 0., blank, ascent, descent, look: color, level }));
        }
        let (at, last) = clusters.last_mut().expect("one was just put there");
        *at = if level % 2 == 1 { at.min(glyph.x) } else { *at };
        last.glyphs.push(glyph);
    }
    // Each is as wide as it is to the next, which stands on its left where words run from the
    // right, and by the space asked for after it.
    let edges: Vec<f32> = clusters.iter().map(|(at, _)| *at).collect();
    let wide = f32::from(laid.width);
    clusters.into_iter().enumerate().map(|(nth, (at, mut cluster))| {
        let end = if level % 2 == 1 { if nth == 0 { wide } else { edges[nth - 1] } } else { edges.get(nth + 1).copied().unwrap_or(wide) };
        cluster.glyphs.iter_mut().for_each(|glyph| glyph.x -= at);
        cluster.wide = end - at + look.spacing;
        cluster
    }).collect()
}

/// The clusters of a line from its left to its right, in a paragraph `base` deep (UAX #9, L1 and L2).
fn seen(mut clusters: Vec<Cluster>, base: u8) -> Vec<Cluster> {
    clusters.iter_mut().rev().take_while(|cluster| cluster.blank).for_each(|cluster| cluster.level = base);
    let deepest = clusters.iter().map(|cluster| cluster.level).max().unwrap_or(0);
    for level in (1..=deepest).rev() {
        let mut at = 0;
        while at < clusters.len() {
            let long = clusters[at..].iter().take_while(|cluster| cluster.level >= level).count();
            clusters[at..at + long].reverse();
            at += long + 1;
        }
    }
    clusters
}

/// Where the lines of a paragraph end, as counts of its clusters, in `room` px.
fn breaks(clusters: &[Cluster], may: &HashSet<usize>, room: f32) -> Vec<usize> {
    let mut ends = Vec::new();
    let (mut first, mut wide, mut may_at) = (0, 0., None::<usize>);
    let mut at = 0;
    while at < clusters.len() {
        let cluster = &clusters[at];
        if at > first && may.contains(&cluster.start) {
            may_at = Some(at);
        }
        // The space a line ends with passes its edge.
        if !cluster.blank && at > first && wide + cluster.wide > room {
            let end = may_at.unwrap_or(at);
            ends.push(end);
            (first, wide, may_at) = (end, clusters[end..at].iter().map(|cluster| cluster.wide).sum(), None);
            // What was carried over is broken again where it has to be.
            if wide + cluster.wide > room && at > first {
                (at, wide) = (first, 0.);
                continue;
            }
        }
        wide += cluster.wide;
        at += 1;
    }
    ends.push(clusters.len());
    ends
}

/// Clusters set one after another on a line `top` px down, in a paragraph `base` deep.
fn set(clusters: Vec<Cluster>, base: u8, looks: &[Look], (top, tall): (f32, f32)) -> Line {
    let clusters = seen(clusters, base);
    let mut line = Line { back: base % 2 == 1, ..Line::default() };
    // On the baseline of its tallest letters, in the middle of the line's height.
    let (up, down) = clusters.iter().fold((0f32, 0f32), |(up, down), cluster| (up.max(cluster.ascent), down.max(cluster.descent)));
    let base = top + (tall - up - down) / 2. + up;
    for cluster in clusters {
        let look = &looks[cluster.look - 1];
        let thick = (look.size / 14.).max(1.);
        for (wanted, y) in [(look.underline, base - look.rise + cluster.descent.min(look.size * 0.25) * 0.618), (look.strike, base - look.rise - look.size * 0.3)] {
            if !wanted {
                continue;
            }
            match line.marks.iter_mut().rev().find(|mark| mark.look == cluster.look && mark.y == y && (mark.x + mark.w - line.w).abs() < 0.01) {
                Some(mark) => mark.w = line.w + cluster.wide - mark.x,
                None => line.marks.push(Mark { x: line.w, y, w: cluster.wide, thick, look: cluster.look }),
            }
        }
        line.glyphs.extend(cluster.glyphs.into_iter().map(|glyph| Glyph { x: glyph.x + line.w, y: glyph.y + base, ..glyph }));
        line.w += cluster.wide;
    }
    line
}

/// `n`'s words laid in lines `wrap` px wide at most; `None` for no words.
pub fn lay(fonts: &WindowTextSystem, n: &Node, wrap: Option<f64>) -> Option<Laid> {
    let (words, starts) = text::shown(n);
    let tall = (n.line_height.unwrap_or(1.3) * n.font_size.unwrap_or(16.)) as f32;
    if words.is_empty() || !(tall.is_finite() && tall > 0.) {
        return None;
    }
    let mut colors = Vec::new();
    let looks = looks(n, &words, &starts, &mut colors);
    let most = n.max_lines.map_or(usize::MAX, |most| usize::from(most).max(1));
    let room = wrap.map_or(f32::INFINITY, |wrap| wrap.max(1.) as f32);
    // A paragraph's clusters, each stretch of one look and one direction shaped by itself, and how
    // deep the paragraph itself stands.
    let both = leftward(n);
    let shaped = |from: usize, until: usize| -> (Vec<Cluster>, u8) {
        let paragraph = &words[from..until];
        let levels = both.then(|| BidiInfo::new(paragraph, None));
        let base = levels.as_ref().and_then(|info| info.paragraphs.first()).map_or(0, |paragraph| paragraph.level.number());
        let level = |at: usize| levels.as_ref().and_then(|info| info.levels.get(at)).map_or(0, |level| level.number());
        let clusters = looks.iter().enumerate().filter(|(_, look)| look.start < until && look.end > from).flat_map(|(at, look)| {
            let (start, end) = (look.start.max(from) - from, look.end.min(until) - from);
            let mut turns: Vec<usize> = (start..end).filter(|at| *at == start || level(*at) != level(at - 1)).collect();
            turns.push(end);
            turns.windows(2).flat_map(|pair| shape(fonts, &paragraph[pair[0]..pair[1]], pair[0], look, at + 1, level(pair[0]))).collect::<Vec<_>>()
        }).collect();
        (clusters, base)
    };
    let (mut lines, mut rows): (Vec<Line>, Vec<Row>) = Default::default();
    let mut from = 0;
    for paragraph in words.split('\n') {
        let until = from + paragraph.len();
        let (mut clusters, base) = shaped(from, until);
        let way = both.then_some(if base % 2 == 1 { '\u{200F}' } else { '\u{200E}' });
        let may: HashSet<usize> = unicode_linebreak::linebreaks(paragraph).map(|(at, _)| at).collect();
        let ends = if room.is_finite() { breaks(&clusters, &may, room) } else { vec![clusters.len()] };
        let more = until < words.len();
        // Where each cluster starts, and where the one that starts at a byte ends.
        let starts_at: Vec<usize> = clusters.iter().map(|cluster| cluster.start).collect();
        let after = |start: usize| starts_at.get(starts_at.partition_point(|at| *at <= start)).copied().unwrap_or(paragraph.len());
        let mut begin = 0;
        let mut rest = clusters.drain(..);
        for (nth, end) in ends.iter().enumerate() {
            let top = lines.len() as f32 * tall;
            let last = lines.len() + 1 == most;
            let began = from + starts_at.get(begin).copied().unwrap_or(0);
            if last && wrap.is_some() && (more || nth + 1 < ends.len()) {
                // The last line allowed, with more to say: as much as fits, and "…".
                let mut kept: Vec<Cluster> = rest.collect();
                let look = kept.first().map_or(1, |cluster| cluster.look);
                let mut dots = shape(fonts, "\u{2026}", 0, &looks[look - 1], look, base);
                let mut wide: f32 = kept.iter().map(|cluster| cluster.wide).sum();
                while kept.last().is_some_and(|cluster| cluster.blank || wide + dots.iter().map(|dot| dot.wide).sum::<f32>() > room) {
                    let gone = kept.pop().expect("it has a last one");
                    wide -= gone.wide;
                    if let Some(before) = kept.last().filter(|before| before.look != gone.look) {
                        dots = shape(fonts, "\u{2026}", 0, &looks[before.look - 1], before.look, base);
                    }
                }
                if let Some(end) = kept.last().filter(|end| dots.first().is_some_and(|dot| dot.look != end.look)) {
                    dots = shape(fonts, "\u{2026}", 0, &looks[end.look - 1], end.look, base);
                }
                let to = kept.last().map_or(began, |last| from + after(last.start));
                rows.push(Row { from: began, to, dots: true, way });
                lines.push(set(kept.into_iter().chain(dots).collect(), base, &looks, (top, tall)));
                return Some(Laid { rows, lines, line: tall, colors });
            }
            let mut row: Vec<Cluster> = rest.by_ref().take(end - begin).collect();
            // The space a line was broken at is no part of how wide it is.
            while nth + 1 < ends.len() && row.last().is_some_and(|cluster| cluster.blank) {
                row.pop();
            }
            rows.push(Row { from: began, to: from + starts_at.get(*end).copied().unwrap_or(paragraph.len()), dots: false, way });
            lines.push(set(row, base, &looks, (top, tall)));
            begin = *end;
            if last {
                return Some(Laid { rows, lines, line: tall, colors });
            }
        }
        from = until + 1;
    }
    Some(Laid { rows, lines, line: tall, colors })
}

impl Laid {
    /// How wide its widest line is, and how many it has.
    pub fn size(&self) -> (f64, usize) {
        (self.lines.iter().map(|line| f64::from(line.w)).fold(0., f64::max), self.lines.len())
    }

    /// Paints it from `origin`, its lines as `align` says in `room` page px; `color` gives the
    /// colour of a stretch from its own.
    pub fn paint(&self, origin: Point<Pixels>, zoom: f32, align: Option<TextAlign>, room: f32, color: &dyn Fn(Option<&str>) -> Hsla, window: &mut Window) {
        let mask = window.content_mask().bounds;
        let colors: Vec<Hsla> = self.colors.iter().map(|own| color(own.as_deref())).collect();
        window.paint_layer(|window| {
            for (nth, line) in self.lines.iter().enumerate() {
                let top = origin.y + px(nth as f32 * self.line * zoom);
                let tall = px(self.line * zoom);
                // Letters may stand a line over or under their own.
                if top + tall * 2. < mask.origin.y || top - tall > mask.bottom() {
                    continue;
                }
                let shift = match align {
                    Some(TextAlign::Center) => (room - line.w).max(0.) / 2.,
                    Some(TextAlign::Right) => (room - line.w).max(0.),
                    None if line.back => (room - line.w).max(0.),
                    _ => 0.,
                };
                let at = |x: f32, y: f32| point(origin.x + px((x + shift) * zoom), origin.y + px(y * zoom));
                for glyph in &line.glyphs {
                    let (from, letters) = (at(glyph.x, glyph.y), px(glyph.size * zoom));
                    let _ = if glyph.emoji { window.paint_emoji(from, glyph.font, glyph.id, letters) } else { window.paint_glyph(from, glyph.font, glyph.id, letters, colors[glyph.look]) };
                }
                for mark in &line.marks {
                    let thick = px((mark.thick * zoom).max(1.));
                    window.paint_quad(gpui::fill(gpui::Bounds::new(at(mark.x, mark.y) - point(px(0.), thick / 2.), size(px(mark.w * zoom), thick)), colors[mark.look]));
                }
            }
        });
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Letters `wide` px each, the blanks where `said` has them.
    fn clusters(said: &str, wide: f32) -> Vec<Cluster> {
        said.char_indices().map(|(start, c)| Cluster { start, glyphs: Vec::new(), wide, blank: c == ' ', ascent: 8., descent: 2., look: 1, level: 0 }).collect()
    }

    fn broken(said: &str, room: f32) -> Vec<String> {
        let may = unicode_linebreak::linebreaks(said).map(|(at, _)| at).collect();
        let mut from = 0;
        breaks(&clusters(said, 10.), &may, room).into_iter().map(|end| {
            let line = said.chars().skip(from).take(end - from).collect();
            from = end;
            line
        }).collect()
    }

    #[test]
    fn lines_break_at_words_and_inside_one_only_when_it_does_not_fit() {
        assert_eq!(broken("one two three", 200.), ["one two three"]);
        assert_eq!(broken("one two three", 80.), ["one two ", "three"]);
        // The space at its end passes the edge.
        assert_eq!(broken("one two three", 70.), ["one two ", "three"]);
        assert_eq!(broken("a sentence", 50.), ["a ", "sente", "nce"]);
        assert_eq!(broken("well-known", 60.), ["well-", "known"]);
        assert_eq!(broken("one", 1.), ["o", "n", "e"]);
        assert_eq!(broken("", 10.), [""]);
    }

    #[test]
    fn only_what_the_toolkit_cannot_say_is_laid_here() {
        let text = |value: serde_json::Value| -> Node {
            let mut whole = serde_json::json!({"id": "t", "kind": "text", "text": "Sign in"});
            whole.as_object_mut().unwrap().extend(value.as_object().unwrap().clone());
            serde_json::from_value(whole).unwrap()
        };
        assert!(!needed(&text(serde_json::json!({"max_lines": 1, "letter_spacing": 0, "runs": [{"start": 0, "end": 4, "font_weight": 700}]}))));
        assert!(needed(&text(serde_json::json!({"letter_spacing": 0.5}))));
        assert!(needed(&text(serde_json::json!({"max_lines": 2}))));
        assert!(needed(&text(serde_json::json!({"runs": [{"start": 0, "end": 4, "font_size": 9}]}))));
        assert!(needed(&text(serde_json::json!({"text": "\u{5e9}\u{5dc}\u{5d5}\u{5dd}"}))));
    }

    #[test]
    fn a_text_is_broken_by_hand_where_the_window_breaks_it() {
        let n: Node = serde_json::from_value(serde_json::json!({"id": "t", "kind": "text", "text": "one straße two three", "text_case": "upper", "max_lines": 2,
            "runs": [{"start": 4, "end": 14, "color": "#FF0000"}, {"start": 15, "end": 20, "color": "#0000FF"}]})).unwrap();
        // "ONE STRASSE TWO THREE"
        let made = super::broken(&n, &[Row { from: 0, to: 12, dots: false, way: None }, Row { from: 12, to: 18, dots: true, way: None }]);
        assert_eq!((made.text.as_deref(), made.max_lines, made.text_case), (Some("ONE STRASSE\nTWO TH\u{2026}"), None, None));
        let runs: Vec<(u32, u32, Option<&str>)> = made.runs.iter().flatten().map(|run| (run.start, run.end, run.color.as_deref())).collect();
        assert_eq!(runs, [(4, 11, Some("#FF0000")), (12, 15, Some("#FF0000")), (16, 19, Some("#0000FF"))]);
    }

    #[test]
    fn a_line_that_runs_both_ways_is_set_as_it_is_seen() {
        // Hebrew as capitals, as the rule is written: "ABC 12 xy ", in a paragraph from the right.
        let said = |levels: &str, base: u8| {
            let mut line = clusters("ABC 12 xy ", 10.);
            line.iter_mut().zip(levels.bytes()).for_each(|(cluster, level)| cluster.level = level - b'0');
            seen(line, base).iter().map(|cluster| "ABC 12 xy ".as_bytes()[cluster.start] as char).collect::<String>()
        };
        assert_eq!(said("1111221222", 1), " xy 12 CBA");
        assert_eq!(said("1111220000", 0), "12 CBA xy ");
        assert_eq!(said("0000000000", 0), "ABC 12 xy ");
    }

    #[test]
    fn letters_of_a_line_stand_on_one_baseline() {
        let look = |size: f32, underline: bool| Look { start: 0, end: 1, font: face(None, None, None), size, spacing: 0., rise: 0., underline, strike: false };
        let mut both = clusters("ab", 10.);
        both[0].glyphs.push(Glyph { font: FontId(0), id: GlyphId(1), emoji: false, size: 10., x: 0., y: 0., look: 1 });
        both[1] = Cluster { glyphs: vec![Glyph { font: FontId(0), id: GlyphId(1), emoji: false, size: 40., x: 1., y: 0., look: 2 }], ascent: 32., descent: 8., look: 2, start: 1, wide: 30., blank: false, level: 0 };
        let line = set(both, 0, &[look(10., true), look(40., true)], (100., 60.));
        assert_eq!((line.w, line.glyphs[0].y, line.glyphs[1].y, line.glyphs[1].x), (40., 142., 142., 11.));
        assert_eq!(line.marks.iter().map(|mark| (mark.x, mark.w)).collect::<Vec<_>>(), [(0., 10.), (10., 30.)]);
    }
}

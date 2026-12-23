//! Words the toolkit's shaped text cannot say: letters of several sizes in one text, space
//! between letters, a stretch raised off its line, and "…" where a text is cut after two lines
//! or more. Each stretch is shaped by the toolkit at its own size, and laid here on lines all of
//! one height: broken where a line may break (the rule the toolkit and `relay-draw` break by),
//! every stretch of a line on the one baseline.
//!
//! A text is laid once, at the design's own size, and painted at any zoom from that, so its
//! lines break where the layout was told they do. Everything else keeps the toolkit's own way.

use gpui::{FontId, FontStyle, FontWeight, GlyphId, Hsla, Pixels, Point, TextRun, Window, WindowTextSystem, font, point, px, size};
use relay_bus::design::{Node, TextAlign};
use relay_client::design::text;
use std::collections::HashSet;

/// Whether `n`'s words need laying here.
pub fn needed(n: &Node) -> bool {
    let spaced = |spacing: Option<f64>| spacing.is_some_and(|by| by != 0.);
    let own = spaced(n.letter_spacing) || n.max_lines.is_some_and(|most| most > 1) || n.runs.iter().flatten().any(|run| run.font_size.is_some() || run.rise.is_some() || spaced(run.letter_spacing));
    // Words that run right to left are not laid here: their picture is drawn (`Paint::way`).
    own && !leftward(n)
}

/// Whether some of `n`'s words run right to left. The toolkit has those of one line in their
/// order, and of more than one out of their box.
pub fn leftward(n: &Node) -> bool {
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
    glyphs: Vec<Glyph>,
    /// Underlines and strikes, each from its middle.
    marks: Vec<Mark>,
}

/// A text laid, in page px from its box's top left.
pub struct Laid {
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

/// `words` in one look, shaped and taken apart into clusters, `from` bytes into their paragraph.
fn shape(fonts: &WindowTextSystem, words: &str, from: usize, look: &Look, color: usize) -> Vec<Cluster> {
    let run = TextRun { len: words.len(), font: look.font.clone(), color: Hsla::default(), background_color: None, underline: None, strikethrough: None };
    let laid = fonts.layout_line(words, px(look.size), &[run], None);
    let (ascent, descent) = (f32::from(laid.ascent), f32::from(laid.descent));
    let mut glyphs: Vec<(usize, Glyph)> = laid.runs.iter().flat_map(|run| run.glyphs.iter().map(|glyph| {
        (glyph.index, Glyph { font: run.font_id, id: glyph.id, emoji: glyph.is_emoji, size: look.size, x: f32::from(glyph.position.x), y: f32::from(glyph.position.y) - look.rise, look: color })
    })).collect();
    glyphs.sort_by_key(|(index, _)| *index);
    let mut clusters: Vec<(f32, Cluster)> = Vec::new();
    for (index, mut glyph) in glyphs {
        let start = from + index;
        if clusters.last().is_none_or(|(_, last)| last.start != start) {
            let blank = words[index..].chars().next().is_some_and(char::is_whitespace);
            clusters.push((glyph.x, Cluster { start, glyphs: Vec::new(), wide: 0., blank, ascent, descent, look: color }));
        }
        let (at, last) = clusters.last_mut().expect("one was just put there");
        glyph.x -= *at;
        last.glyphs.push(glyph);
    }
    // Each is as wide as it is to the next, and by the space asked for after it.
    let ends: Vec<f32> = clusters.iter().skip(1).map(|(at, _)| *at).chain([f32::from(laid.width)]).collect();
    clusters.into_iter().zip(ends).map(|((at, mut cluster), end)| {
        cluster.wide = end - at + look.spacing;
        cluster
    }).collect()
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

/// Clusters set one after another on a line `top` px down.
fn set(clusters: Vec<Cluster>, looks: &[Look], (top, tall): (f32, f32)) -> Line {
    let mut line = Line::default();
    // On the baseline of its tallest letters, in the middle of the line's height.
    let (up, down) = clusters.iter().fold((0f32, 0f32), |(up, down), cluster| (up.max(cluster.ascent), down.max(cluster.descent)));
    let base = top + (tall - up - down) / 2. + up;
    for cluster in clusters {
        let look = &looks[cluster.look - 1];
        let thick = (look.size / 14.).max(1.);
        for (wanted, y) in [(look.underline, base - look.rise + cluster.descent * 0.618), (look.strike, base - look.rise - look.size * 0.3)] {
            if !wanted {
                continue;
            }
            match line.marks.iter_mut().rev().find(|mark| mark.look == cluster.look && mark.y == y) {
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
    let shaped = |from: usize, until: usize| -> Vec<Cluster> {
        looks.iter().enumerate().filter(|(_, look)| look.start < until && look.end > from).flat_map(|(at, look)| {
            let (start, end) = (look.start.max(from), look.end.min(until));
            shape(fonts, &words[start..end], start - from, look, at + 1)
        }).collect()
    };
    let mut lines: Vec<Line> = Vec::new();
    let mut from = 0;
    for paragraph in words.split('\n') {
        let until = from + paragraph.len();
        let mut clusters = shaped(from, until);
        let may: HashSet<usize> = unicode_linebreak::linebreaks(paragraph).map(|(at, _)| at).collect();
        let ends = if room.is_finite() { breaks(&clusters, &may, room) } else { vec![clusters.len()] };
        let more = until < words.len();
        let mut begin = 0;
        let mut rest = clusters.drain(..);
        for (nth, end) in ends.iter().enumerate() {
            let top = lines.len() as f32 * tall;
            let last = lines.len() + 1 == most;
            if last && wrap.is_some() && (more || nth + 1 < ends.len()) {
                // The last line allowed, with more to say: as much as fits, and "…".
                let mut kept: Vec<Cluster> = rest.collect();
                let look = kept.first().map_or(1, |cluster| cluster.look);
                let mut dots = shape(fonts, "\u{2026}", 0, &looks[look - 1], look);
                let mut wide: f32 = kept.iter().map(|cluster| cluster.wide).sum();
                while kept.last().is_some_and(|cluster| cluster.blank || wide + dots.iter().map(|dot| dot.wide).sum::<f32>() > room) {
                    let gone = kept.pop().expect("it has a last one");
                    wide -= gone.wide;
                    if let Some(before) = kept.last().filter(|before| before.look != gone.look) {
                        dots = shape(fonts, "\u{2026}", 0, &looks[before.look - 1], before.look);
                    }
                }
                if let Some(end) = kept.last().filter(|end| dots.first().is_some_and(|dot| dot.look != end.look)) {
                    dots = shape(fonts, "\u{2026}", 0, &looks[end.look - 1], end.look);
                }
                lines.push(set(kept.into_iter().chain(dots).collect(), &looks, (top, tall)));
                return Some(Laid { lines, line: tall, colors });
            }
            let mut row: Vec<Cluster> = rest.by_ref().take(end - begin).collect();
            // The space a line was broken at is no part of how wide it is.
            while nth + 1 < ends.len() && row.last().is_some_and(|cluster| cluster.blank) {
                row.pop();
            }
            lines.push(set(row, &looks, (top, tall)));
            begin = *end;
            if last {
                return Some(Laid { lines, line: tall, colors });
            }
        }
        from = until + 1;
    }
    Some(Laid { lines, line: tall, colors })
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
        said.char_indices().map(|(start, c)| Cluster { start, glyphs: Vec::new(), wide, blank: c == ' ', ascent: 8., descent: 2., look: 1 }).collect()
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
        assert!(!needed(&text(serde_json::json!({"text": "\u{5e9}\u{5dc}\u{5d5}\u{5dd}", "letter_spacing": 2}))));
    }

    #[test]
    fn letters_of_a_line_stand_on_one_baseline() {
        let look = |size: f32, underline: bool| Look { start: 0, end: 1, font: face(None, None, None), size, spacing: 0., rise: 0., underline, strike: false };
        let mut both = clusters("ab", 10.);
        both[0].glyphs.push(Glyph { font: FontId(0), id: GlyphId(1), emoji: false, size: 10., x: 0., y: 0., look: 1 });
        both[1] = Cluster { glyphs: vec![Glyph { font: FontId(0), id: GlyphId(1), emoji: false, size: 40., x: 1., y: 0., look: 2 }], ascent: 32., descent: 8., look: 2, start: 1, wide: 30., blank: false };
        let line = set(both, &[look(10., true), look(40., true)], (100., 60.));
        assert_eq!((line.w, line.glyphs[0].y, line.glyphs[1].y, line.glyphs[1].x), (40., 142., 142., 11.));
        assert_eq!(line.marks.iter().map(|mark| (mark.x, mark.w)).collect::<Vec<_>>(), [(0., 10.), (10., 30.)]);
    }
}

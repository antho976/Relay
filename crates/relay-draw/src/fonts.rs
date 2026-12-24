//! Words measured and shaped with no window.
//!
//! The seven faces every render has (Geist, Geist Mono, Sora) are built into this crate; the
//! machine's own fonts are read only when the design names a family that is none of those, or
//! has words in a script they do not hold (they are Latin alone), since that costs time and
//! memory; and they are read once, the first time. A family that is still not found is drawn in Geist and said in
//! [`Fonts::missing`]; one named in another case than its faces have it is that family. The
//! faces read, the outlines they gave and the words measured are a [`Kit`], kept from one render
//! for the next ([`crate::keep`]). Words are shaped by cosmic-text the way the v5 window's toolkit does on
//! Linux, and measured by the same rules as `apps/relay-desktop/src/canvas.rs`: a line is
//! `line_height` (1.3 by default) times the size, the default face is Geist 400 at 16 px.

use cosmic_text::{
    fontdb, Attrs, Buffer, CacheKey, CacheKeyFlags, Command, Family, FontSystem, Metrics, PlatformFallback, Shaping, Style, SwashCache, SwashContent, UnderlineStyle, Weight, Wrap,
};
use relay_bus::design::Node;
use relay_client::design::layout::Measure;
use relay_client::design::{text, Scene};
use std::cell::RefCell;
use std::collections::{BTreeSet, HashMap};
use std::hash::{Hash, Hasher};
use std::sync::{Arc, OnceLock};

/// The families every render has, whatever the machine holds.
pub const FAMILIES: [&str; 3] = ["Geist", "Geist Mono", "Sora"];

pub(crate) const FACES: [&[u8]; 7] = [
    include_bytes!("../fonts/geist-latin-400-normal.ttf"),
    include_bytes!("../fonts/geist-latin-500-normal.ttf"),
    include_bytes!("../fonts/geist-latin-600-normal.ttf"),
    include_bytes!("../fonts/geist-latin-700-normal.ttf"),
    include_bytes!("../fonts/geist-mono-latin-400-normal.ttf"),
    include_bytes!("../fonts/geist-mono-latin-500-normal.ttf"),
    include_bytes!("../fonts/sora-latin-600-normal.ttf"),
];

/// One line of shaped words, in px from the top left of the text's box.
pub(crate) struct Line {
    /// How wide its words are.
    pub w: f32,
    /// Its glyphs' outlines, one path per colour: 0 is the text's own, `i` the colour of run `i - 1`.
    pub paths: Vec<(usize, tiny_skia::Path)>,
    /// Its glyphs that are pictures of their own colours (emoji).
    pub pictures: Vec<Glyph>,
    /// Underlines and strikes: `x, y, w, h` and the colour as in `paths`.
    pub marks: Vec<([f32; 4], usize)>,
}

/// A glyph with no outline, where its baseline starts.
pub(crate) struct Glyph {
    font: fontdb::ID,
    id: u16,
    size: f32,
    weight: Weight,
    pub x: f32,
    pub y: f32,
}

/// A text's words shaped: its lines, and its runs' own colours.
pub(crate) struct Shaped {
    pub lines: Vec<Line>,
    pub colors: Vec<Option<String>>,
}

/// Most words measured a kit keeps between renders, and most glyphs' outlines.
const SIZES: usize = 4096;
const OUTLINES: usize = 8192;

/// Faces read and what they shaped: the fonts one render had, kept for the next.
pub(crate) struct Kit {
    system: FontSystem,
    cache: SwashCache,
    /// What [`Fonts::measure`] found, by what it measured.
    sizes: HashMap<u64, (f64, f64)>,
    /// Every family found: its name in lower case, and as its faces have it.
    known: Arc<HashMap<String, String>>,
    /// The machine has faces of its own of a built-in family, so weights the built-in ones lack.
    own: bool,
}

impl Kit {
    /// The built-in faces, and the machine's with them when `machine`.
    fn new(machine: bool) -> Kit {
        let mut db = if machine { self::machine().clone() } else { fontdb::Database::new() };
        let own = db.faces().any(|face| face.families.iter().any(|(name, _)| FAMILIES.contains(&name.as_str())));
        for face in FACES {
            db.load_font_data(face.to_vec());
        }
        let mut known = HashMap::new();
        for (name, _) in db.faces().flat_map(|face| face.families.iter()) {
            known.entry(name.to_lowercase()).or_insert_with(|| name.clone());
        }
        let system = FontSystem::new_with_locale_and_db_and_fallback("en-US".into(), db, PlatformFallback);
        Kit { system, cache: SwashCache::new(), sizes: HashMap::new(), known: Arc::new(known), own }
    }

    /// Down to what a kit keeps between renders: the faces it read, and its sizes and outlines
    /// unless there are more of them than that.
    pub(crate) fn trim(&mut self) {
        if self.sizes.len() > SIZES {
            self.sizes = HashMap::new();
        }
        if self.cache.outline_command_cache.len() > OUTLINES {
            self.cache.outline_command_cache = Default::default();
        }
        self.cache.image_cache = Default::default();
    }
}

pub struct Fonts {
    /// Taken from those kept, or made, and given back when this is dropped.
    kit: RefCell<Option<Kit>>,
    known: Arc<HashMap<String, String>>,
    /// Whether the kit has the machine's faces.
    machine: bool,
    /// Only the built-in faces of the built-in families are here.
    cut: bool,
    missing: Vec<String>,
    /// What the words drawn could not have as they were asked for: said with the picture.
    short: RefCell<BTreeSet<String>>,
}

/// Whether the built-in faces hold `c`: the Latin set they were cut to (the web's `latin`
/// range). Anything else, Japanese, Cyrillic, a check mark, takes a face of the machine's.
fn built_in(c: char) -> bool {
    matches!(c as u32, 0..=0xFF | 0x131 | 0x152 | 0x153 | 0x2BB | 0x2BC | 0x2C6 | 0x2DA | 0x2DC | 0x304 | 0x308 | 0x329
        | 0x2000..=0x206F | 0x20AC | 0x2122 | 0x2191 | 0x2193 | 0x2212 | 0x2215 | 0xFEFF | 0xFFFD)
}

/// The machine's own fonts, found once: their folders were walked again for every render.
pub(crate) fn machine() -> &'static fontdb::Database {
    static MACHINE: OnceLock<fontdb::Database> = OnceLock::new();
    MACHINE.get_or_init(|| {
        let mut db = fontdb::Database::new();
        db.load_system_fonts();
        db
    })
}

/// The families `n` names, its runs' included.
fn named(n: &Node) -> impl Iterator<Item = &str> {
    n.font.as_deref().into_iter().chain(n.runs.iter().flatten().filter_map(|r| r.font.as_deref()))
}

/// The weights a built-in family has, and the one nearest `want`, the lighter first below 500.
fn nearest(family: &str, want: u16) -> Option<(&'static str, u16)> {
    let (has, list): (_, &[u16]) = match family {
        "Geist" => ("400, 500, 600 and 700", &[400, 500, 600, 700]),
        "Geist Mono" => ("400 and 500", &[400, 500]),
        "Sora" => ("600", &[600]),
        _ => return None,
    };
    list.iter().copied().min_by_key(|w| w.abs_diff(want)).map(|near| (has, near))
}

impl Fonts {
    /// The fonts a render of `scene` needs.
    pub fn new(scene: &Scene) -> Fonts {
        let (mut wanted, mut script): (Vec<String>, bool) = (Vec::new(), false);
        for stored in scene.to_nodes() {
            let Some(n) = scene.node(&stored.id) else { continue };
            for family in named(n) {
                if !FAMILIES.iter().any(|f| f.eq_ignore_ascii_case(family)) && !wanted.iter().any(|w| w.eq_ignore_ascii_case(family)) {
                    wanted.push(family.to_string());
                }
            }
            script = script || !n.text.as_deref().unwrap_or("").chars().all(built_in);
        }
        let machine = !wanted.is_empty() || script;
        let kit = crate::keep::kit(machine).unwrap_or_else(|| Kit::new(machine));
        let known = kit.known.clone();
        let missing = wanted.into_iter().filter(|w| !known.contains_key(&w.to_lowercase())).collect();
        Fonts { cut: !kit.own, kit: RefCell::new(Some(kit)), known, machine, missing, short: RefCell::default() }
    }

    /// The families `scene` names that are not on this machine.
    pub fn missing(&self) -> Vec<String> {
        self.missing.clone()
    }

    /// What the words drawn so far could not have as asked, a line each.
    pub fn short(&self) -> Vec<String> {
        self.short.borrow().iter().cloned().collect()
    }

    /// A glyph that is a picture, `scale` picture px a page px: its pixels, and how far their top
    /// left is right of and above where the glyph starts, in picture px. `None` for one that
    /// draws nothing.
    pub(crate) fn glyph(&self, glyph: &Glyph, scale: f32) -> Option<(tiny_skia::Pixmap, f32, f32)> {
        let mut kit = self.kit.try_borrow_mut().ok()?;
        let Kit { system, cache, .. } = kit.as_mut()?;
        let key = CacheKey::new(glyph.font, glyph.id, glyph.size * scale, (0., 0.), glyph.weight, CacheKeyFlags::DISABLE_HINTING).0;
        let image = cache.get_image(system, key).as_ref().filter(|image| image.content == SwashContent::Color)?;
        let mut data = image.data.clone();
        for px in data.as_chunks_mut::<4>().0 {
            let a = u16::from(px[3]);
            px[..3].iter_mut().for_each(|c| *c = ((u16::from(*c) * a + 127) / 255) as u8);
        }
        let pic = tiny_skia::Pixmap::from_vec(data, tiny_skia::IntSize::from_wh(image.placement.width, image.placement.height)?)?;
        Some((pic, image.placement.left as f32, image.placement.top as f32))
    }

    /// The family words are drawn in: the one named when it is here, as its faces name it
    /// (they are matched in that case alone), else Geist.
    fn family(&self, name: Option<&str>) -> &str {
        name.and_then(|name| self.known.get(&name.to_lowercase())).map_or("Geist", String::as_str)
    }

    /// How a stretch of words looks, `meta` saying whose colour it takes.
    #[allow(clippy::too_many_arguments)]
    fn attrs<'a>(&'a self, size: f64, line: f64, family: Option<&str>, weight: Option<u16>, italic: Option<bool>, own: Option<f64>, spacing: Option<f64>, underline: Option<bool>, strike: Option<bool>, meta: usize) -> Attrs<'a> {
        let own = own.filter(|s| s.is_finite() && *s > 0.).unwrap_or(size);
        let named = self.family(family);
        if let Some((has, near)) = weight.filter(|_| self.cut).and_then(|w| nearest(named, w)).filter(|(_, near)| Some(*near) != weight) {
            self.short.borrow_mut().insert(format!("{named} is not here at weight {}, only at {has}: drawn at {near}", weight.unwrap_or(400)));
        }
        let asked = weight.unwrap_or(400).clamp(1, 1000);
        let drawn = nearest(named, asked).filter(|_| self.cut).map_or(asked, |(_, near)| near);
        let mut a = Attrs::new()
            .family(Family::Name(named))
            .weight(Weight(drawn))
            .metadata(meta)
            .cache_key_flags(CacheKeyFlags::DISABLE_HINTING)
            .metrics(Metrics::new(own as f32, line as f32));
        if italic == Some(true) {
            a = a.style(Style::Italic);
        }
        // The design's spacing is in px; cosmic-text's in ems.
        if let Some(px) = spacing.filter(|s| s.is_finite() && *s != 0.) {
            a = a.letter_spacing((px / own) as f32);
        }
        if underline == Some(true) {
            a = a.underline(UnderlineStyle::Single);
        }
        if strike == Some(true) {
            a = a.strikethrough();
        }
        a
    }

    /// The words of `n` shaped, wrapped at `wrap` px; `None` for no words or a size that cannot be drawn.
    pub(crate) fn shape(&self, n: &Node, wrap: Option<f64>) -> Option<Shaped> {
        let (words, starts) = text::shown(n);
        let size = n.font_size.unwrap_or(16.);
        let line = n.line_height.unwrap_or(1.3) * size;
        if words.is_empty() || !(size.is_finite() && size > 0. && line.is_finite() && line > 0.) {
            return None;
        }
        let plain = self.attrs(size, line, n.font.as_deref(), n.font_weight, n.italic, None, n.letter_spacing, n.underline, n.strike, 0);
        // Each run's own look over its stretch, the text's own between them.
        let mut spans: Vec<(&str, Attrs)> = Vec::new();
        let (mut colors, mut rises) = (Vec::new(), vec![0f32]);
        let mut at = 0;
        for (start, end, run) in text::run_bytes(n, &starts) {
            let (start, end) = (start as usize, (end as usize).min(words.len()));
            if start < at || end <= start || !words.is_char_boundary(start) || !words.is_char_boundary(end) {
                continue;
            }
            if start > at {
                spans.push((&words[at..start], plain.clone()));
            }
            colors.push(run.color.clone());
            rises.push(run.rise.filter(|v| v.is_finite()).unwrap_or(0.) as f32);
            let own = self.attrs(size, line, 
                run.font.as_deref().or(n.font.as_deref()), run.font_weight.or(n.font_weight), run.italic.or(n.italic), run.font_size.or(n.font_size),
                run.letter_spacing.or(n.letter_spacing), run.underline.or(n.underline), run.strike.or(n.strike), colors.len(),
            );
            spans.push((&words[start..end], own));
            at = end;
        }
        if at < words.len() {
            spans.push((&words[at..], plain.clone()));
        }
        let mut kit = self.kit.try_borrow_mut().ok()?;
        let Kit { system, cache, .. } = kit.as_mut()?;
        let mut buffer = Buffer::new(system, Metrics::new(size as f32, line as f32));
        buffer.set_wrap(if wrap.is_some() { Wrap::WordOrGlyph } else { Wrap::None });
        buffer.set_size(wrap.filter(|w| w.is_finite()).map(|w| w.max(1.) as f32), None);
        // What is cut after its last line allowed ends in "…", as every canvas shows it.
        if let (Some(most), Some(_)) = (n.max_lines, wrap) {
            buffer.set_ellipsize(cosmic_text::Ellipsize::End(cosmic_text::EllipsizeHeightLimit::Lines(usize::from(most).max(1))));
        }
        buffer.set_rich_text(spans, &plain, Shaping::Advanced, None);
        buffer.shape_until_scroll(system, false);
        let most = n.max_lines.map_or(usize::MAX, |m| usize::from(m).max(1));
        let mut lines = Vec::new();
        for run in buffer.layout_runs().take(most) {
            let mut builders: Vec<(usize, tiny_skia::PathBuilder)> = Vec::new();
            let mut pictures = Vec::new();
            // The blank a line was wrapped at belongs to neither line. The last line before a cut is
            // shaped with it at its start: what follows moves back over it.
            let blank = |g: &&cosmic_text::LayoutGlyph| run.text.get(g.start..g.end).is_some_and(|said| !said.is_empty() && said.trim().is_empty());
            let wrapped = !run.rtl && run.glyphs.first().is_some_and(|g| g.start > 0);
            // A line that runs right to left is set at the right of its room, where it stays unless
            // the text says another side: that is counted from the left.
            let lead: f32 = if wrapped { run.glyphs.iter().take_while(blank).map(|g| g.w).sum() } else { 0. };
            let set = if run.rtl && n.align.is_some() { run.glyphs.iter().map(|g| g.x).fold(f32::INFINITY, f32::min) } else { 0. };
            let (lead, blanks) = (lead + if set.is_finite() { set } else { 0. }, lead);
            for glyph in run.glyphs {
                let rise = rises.get(glyph.metadata).copied().unwrap_or(0.);
                let said = run.text.get(glyph.start..glyph.end).unwrap_or("");
                if glyph.glyph_id == 0 && !said.chars().all(|c| c.is_whitespace() || c.is_control()) {
                    self.short.borrow_mut().insert(format!("no font on this machine has {said:?}: it is drawn as an empty box"));
                }
                let key = CacheKey::new(glyph.font_id, glyph.glyph_id, glyph.font_size, (0., 0.), glyph.font_weight, glyph.cache_key_flags).0;
                let (gx, gy) = (glyph.x - lead + glyph.font_size * glyph.x_offset, run.line_y + glyph.y - glyph.font_size * glyph.y_offset - rise);
                let Some(commands) = cache.get_outline_commands(system, key).filter(|c| !c.is_empty()) else {
                    if !said.trim().is_empty() {
                        pictures.push(Glyph { font: glyph.font_id, id: glyph.glyph_id, size: glyph.font_size, weight: glyph.font_weight, x: gx, y: gy });
                    }
                    continue;
                };
                let at = match builders.iter().position(|(m, _)| *m == glyph.metadata) {
                    Some(i) => i,
                    None => {
                        builders.push((glyph.metadata, tiny_skia::PathBuilder::new()));
                        builders.len() - 1
                    }
                };
                let pb = &mut builders[at].1;
                // An outline's y runs up; the page's runs down.
                for command in commands {
                    match *command {
                        Command::MoveTo(p) => pb.move_to(gx + p.x, gy - p.y),
                        Command::LineTo(p) => pb.line_to(gx + p.x, gy - p.y),
                        Command::CurveTo(a, b, p) => pb.cubic_to(gx + a.x, gy - a.y, gx + b.x, gy - b.y, gx + p.x, gy - p.y),
                        Command::QuadTo(a, p) => pb.quad_to(gx + a.x, gy - a.y, gx + p.x, gy - p.y),
                        Command::Close => pb.close(),
                    }
                }
            }
            let mut marks = Vec::new();
            for span in run.decorations {
                let glyphs = run.glyphs.get(span.glyph_range.clone()).unwrap_or(&[]);
                let Some(first) = glyphs.first() else { continue };
                let x0 = glyphs.iter().map(|g| g.x).fold(f32::INFINITY, f32::min) - lead;
                let x1 = glyphs.iter().map(|g| g.x + g.w).fold(f32::NEG_INFINITY, f32::max) - lead;
                let (deco, fs) = (&span.data, span.font_size);
                let line_y = run.line_y - rises.get(first.metadata).copied().unwrap_or(0.);
                let thick = (fs / 14.).max(1.);
                if deco.text_decoration.underline != UnderlineStyle::None {
                    marks.push(([x0, line_y - deco.underline_metrics.offset * fs, x1 - x0, thick], first.metadata));
                }
                if deco.text_decoration.strikethrough {
                    marks.push(([x0, line_y - deco.strikethrough_metrics.offset * fs - thick / 2., x1 - x0, thick], first.metadata));
                }
            }
            let paths = builders.into_iter().filter_map(|(m, pb)| pb.finish().map(|p| (m, p))).collect();
            lines.push(Line { w: run.line_w - blanks, paths, pictures, marks });
        }
        Some(Shaped { lines, colors })
    }
}

impl Measure for Fonts {
    fn measure(&self, n: &Node, wrap: Option<f64>) -> (f64, f64) {
        let mut hasher = std::collections::hash_map::DefaultHasher::new();
        (n.text.as_deref(), n.font.as_deref(), n.font_size.map(f64::to_bits), n.font_weight, n.italic, n.line_height.map(f64::to_bits), n.max_lines, wrap.map(f64::to_bits)).hash(&mut hasher);
        (n.letter_spacing.map(f64::to_bits), format!("{:?}{:?}", n.text_case, n.runs)).hash(&mut hasher);
        let key = hasher.finish();
        if let Some(size) = self.kit.borrow().as_ref().and_then(|kit| kit.sizes.get(&key).copied()) {
            return size;
        }
        let line = n.line_height.unwrap_or(1.3) * n.font_size.unwrap_or(16.);
        let size = match self.shape(n, wrap) {
            Some(shaped) if !shaped.lines.is_empty() => {
                let wide = shaped.lines.iter().map(|l| f64::from(l.w)).fold(0., f64::max);
                (wide.ceil() + 1., shaped.lines.len() as f64 * line)
            }
            _ => (2., line),
        };
        if let Some(kit) = self.kit.borrow_mut().as_mut() {
            kit.sizes.insert(key, size);
        }
        size
    }
}

impl Drop for Fonts {
    /// The kit kept for the next render; not one a render that stopped half way may have left half changed.
    fn drop(&mut self) {
        if let Some(kit) = self.kit.get_mut().take().filter(|_| !std::thread::panicking()) {
            crate::keep::kit_back(kit, self.machine);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::{built_in, Fonts};
    use relay_bus::design::{Node, NodeKind};
    use relay_client::design::layout::Measure;
    use relay_client::design::Scene;

    #[test]
    fn a_family_named_in_another_case_is_that_family() {
        let text = |font: &str| {
            let mut n = Node::new(NodeKind::Text);
            (n.id, n.text, n.font) = ("t".into(), Some("iiiiiiii".into()), Some(font.into()));
            n
        };
        let fonts = Fonts::new(&Scene::new(vec![text("geist MONO")]));
        assert!(fonts.missing().is_empty());
        let (lower, named, plain) = (fonts.measure(&text("geist MONO"), None), fonts.measure(&text("Geist Mono"), None), fonts.measure(&text("Geist"), None));
        assert_eq!(lower, named);
        assert!(lower.0 > plain.0 * 1.5, "{lower:?} is drawn in Geist ({plain:?}), not Geist Mono");
    }

    #[test]
    fn the_built_in_faces_are_latin_and_nothing_else_is_taken_for_them() {
        assert!("Sign in — café, 12 € ‘ok’ …".chars().all(built_in));
        for other in ["ログイン", "Вход", "✓ Done", "⌘K", "👋"] {
            assert!(!other.chars().all(built_in), "{other} needs the machine's fonts");
        }
    }
}

//! The faces words inside an SVG picture are drawn in: the ones a design's own words have. The
//! reader asks for a face only where a picture holds words, so one with none reads no font, and
//! the machine's are found only for a family or a letter the built-in faces lack.

use crate::fonts::{machine, FACES};
use cosmic_text::fontdb::{Database, Family, FaceInfo, Query, Source, Stretch, Style, Weight, ID};
use cosmic_text::skrifa;
use resvg::usvg::{Font, FontData, FontFamily, FontKey, FontResolver, FontStyle};
use std::sync::{Arc, OnceLock};

/// The built-in faces, found once: they are part of the program.
fn built_in() -> &'static Database {
    static BUILT: OnceLock<Database> = OnceLock::new();
    BUILT.get_or_init(|| {
        let mut db = Database::new();
        for face in FACES {
            db.load_font_source(Source::Binary(Arc::new(face)));
        }
        db
    })
}

/// A face as the reader is told it: which of the two sets it is in, and where in it.
fn key(machine: bool, db: &Database, id: ID) -> Option<FontKey> {
    let at = db.faces().position(|face| face.id == id)? as u64;
    Some(FontKey(at * 2 + u64::from(machine)))
}

fn face(key: FontKey) -> Option<(&'static Database, &'static FaceInfo)> {
    let db = if key.0 % 2 == 1 { machine() } else { built_in() };
    Some((db, db.faces().nth(usize::try_from(key.0 / 2).ok()?)?))
}

fn has(db: &Database, id: ID, c: char) -> bool {
    use skrifa::MetadataProvider;
    db.with_face_data(id, |data, index| skrifa::FontRef::from_index(data, index).is_ok_and(|font| font.charmap().map(c).is_some())) == Some(true)
}

/// `font`'s face of `family` in `db`, whichever case it is named in.
fn found(machine: bool, db: &Database, family: &str, font: &Font) -> Option<FontKey> {
    let name = db.faces().flat_map(|face| &face.families).find(|(name, _)| name.eq_ignore_ascii_case(family))?.0.clone();
    let style = match font.style() {
        FontStyle::Normal => Style::Normal,
        FontStyle::Italic => Style::Italic,
        FontStyle::Oblique => Style::Oblique,
    };
    key(machine, db, db.query(&Query { families: &[Family::Name(&name)], weight: Weight(font.weight()), stretch: Stretch::Normal, style })?)
}

#[derive(Debug)]
pub(crate) struct Faces;

impl FontResolver for Faces {
    /// The first family named that is here; the plain ones are Relay's own, as a design's words
    /// have them with none named.
    fn select_font(&self, font: &Font) -> Option<FontKey> {
        let one = |family: &str| found(false, built_in(), family, font).or_else(|| found(true, machine(), family, font));
        font.families().iter().find_map(|family| match family {
            FontFamily::Named(name) => one(name),
            FontFamily::SansSerif => one("Geist"),
            FontFamily::Monospace => one("Geist Mono"),
            FontFamily::Serif => one(machine().family_name(&Family::Serif)),
            FontFamily::Cursive => one(machine().family_name(&Family::Cursive)),
            FontFamily::Fantasy => one(machine().family_name(&Family::Fantasy)),
        }).or_else(|| one("Geist"))
    }

    /// The face that has `c` nearest in weight and slope to the one it is missing in.
    fn select_fallback(&self, c: char, _: &Font, used: &[FontKey]) -> Option<FontKey> {
        let first = face(*used.first()?)?.1;
        let near = |face: &FaceInfo| (u16::from(face.style != first.style), face.weight.0.abs_diff(first.weight.0));
        [(false, built_in as fn() -> &'static Database), (true, machine)].into_iter().find_map(|(machine, db)| {
            let db = db();
            let mut faces: Vec<(FontKey, &FaceInfo)> = db.faces().enumerate().map(|(at, face)| (FontKey(at as u64 * 2 + u64::from(machine)), face)).filter(|(key, _)| !used.contains(key)).collect();
            faces.sort_by_key(|(_, face)| near(face));
            faces.into_iter().find(|(_, face)| has(db, face.id, c)).map(|(key, _)| key)
        })
    }

    fn load(&self, key: FontKey) -> Option<FontData> {
        let (db, face) = face(key)?;
        match &face.source {
            Source::Binary(data) => Some(FontData { data: data.clone(), index: face.index }),
            _ => db.with_face_data(face.id, |data, index| FontData::new(data.to_vec(), index)),
        }
    }
}

#[cfg(test)]
mod tests {
    use resvg::usvg::Transform;

    /// The px words ink of a picture 200 by 40, its words said in `family`.
    fn inked(words: &str, family: &str) -> usize {
        let dir = std::env::temp_dir().join(format!("relay-draw-faces-{}-{}", std::process::id(), words.len() * 31 + family.len()));
        std::fs::create_dir_all(&dir).unwrap();
        let path = dir.join("0123456789abcdef.svg");
        std::fs::write(&path, format!(r##"<svg xmlns="http://www.w3.org/2000/svg" width="200" height="40"><text x="4" y="30" font-size="24" {family}>{words}</text></svg>"##)).unwrap();
        let tree = crate::keep::vector(&path).unwrap();
        std::fs::remove_dir_all(&dir).unwrap();
        let mut pic = tiny_skia::Pixmap::new(200, 40).unwrap();
        resvg::render(&tree, Transform::identity(), &mut pic.as_mut());
        pic.pixels().iter().filter(|px| px.alpha() > 128).count()
    }

    #[test]
    fn words_in_a_picture_are_drawn_in_the_faces_a_design_has() {
        let plain = inked("Sign in", "");
        assert!(plain > 200, "{plain}");
        assert_eq!(plain, inked("Sign in", r#"font-family="geist""#), "Geist when none is named, and in any case");
        assert_eq!(plain, inked("Sign in", r#"font-family="No Such Face, sans-serif""#));
        assert!(inked("Sign in", r#"font-weight="700""#) > plain * 11 / 10);
        assert_ne!(plain, inked("Sign in", r#"font-family="monospace""#));
    }
}

//! What one render read and decoded, kept for the next: the fonts with the words they shaped,
//! the pictures and the 3D models. A design drawn twice reads its files once.
//!
//! A file is known by its path, when it was last written and how long it is, so one written
//! again is read again. Pictures and models are held up to a budget of bytes each, the one
//! unused longest let go first; fonts are a kit or two ([`crate::fonts`]). [`let_go`] gives it
//! all back: the engine calls it once it has drawn nothing for a while, so a renderer at rest
//! holds none of it.

use crate::fonts::Kit;
use relay_bus::design::model::{Model, Solid};
use relay_solid::Mesh;
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex, MutexGuard, PoisonError};
use std::time::SystemTime;
use tiny_skia::Pixmap;

/// Most bytes of decoded pictures held.
const PICTURE_BYTES: usize = 64 << 20;
/// Most bytes of 3D models held.
const MODEL_BYTES: usize = 64 << 20;
/// Most font kits held of each kind: a contact sheet's ground takes one while its render holds another.
const KITS: usize = 2;
/// What anything kept costs at least, in bytes, beside its key and what it holds: its place in the
/// list every lookup walks. A picture that does not decode holds nothing, and a model that draws
/// nothing next to nothing; counted as that, they gathered without end until [`let_go`]. So a
/// budget keeps at most its bytes over this many.
const ENTRY: usize = 16 << 10;

/// A file as it is now: when it was last written and how long it is.
type Stamp = (SystemTime, u64);

fn stamp(path: &Path) -> Option<Stamp> {
    let meta = std::fs::metadata(path).ok()?;
    Some((meta.modified().ok()?, meta.len()))
}

/// Values up to `budget` bytes, `cost` saying what one costs with its key, the one used last at
/// the end.
struct Kept<K, V> {
    held: Vec<(K, V, usize)>,
    bytes: usize,
    budget: usize,
    cost: fn(&K, &V) -> usize,
}

impl<K: PartialEq, V: Clone> Kept<K, V> {
    const fn new(budget: usize, cost: fn(&K, &V) -> usize) -> Self {
        Kept { held: Vec::new(), bytes: 0, budget, cost }
    }

    /// The value kept for `key`, now the last used; what it holds is counted again (a model
    /// grows its shadows the first time it is drawn).
    fn get(&mut self, key: &K) -> Option<V> {
        let at = self.held.iter().position(|(k, ..)| k == key)?;
        let (k, v, was) = self.held.remove(at);
        let now = (self.cost)(&k, &v);
        self.bytes = self.bytes - was + now;
        self.held.push((k, v.clone(), now));
        self.fit(1);
        Some(v)
    }

    /// Keeps `value` for `key`, letting go of the longest unused past the budget; one larger than
    /// the whole budget is not kept.
    fn put(&mut self, key: K, value: V) {
        if let Some(at) = self.held.iter().position(|(k, ..)| *k == key) {
            self.bytes -= self.held.remove(at).2;
        }
        let bytes = (self.cost)(&key, &value);
        if bytes > self.budget {
            return;
        }
        self.held.push((key, value, bytes));
        self.bytes += bytes;
        self.fit(1);
    }

    /// Lets go of the longest unused until it is within its budget, keeping the last `keep`.
    fn fit(&mut self, keep: usize) {
        while self.bytes > self.budget && self.held.len() > keep {
            self.bytes -= self.held.remove(0).2;
        }
    }

    /// All it holds, no longer kept.
    fn take(&mut self) -> Vec<(K, V, usize)> {
        self.bytes = 0;
        std::mem::take(&mut self.held)
    }
}

type ModelKey = (Option<(PathBuf, Stamp)>, Vec<Solid>);
/// A picture's file, and what it decoded to (`None`: it is not one this reads).
type Pictures = Kept<(PathBuf, Stamp), Option<Arc<Pixmap>>>;
type Models = Kept<ModelKey, (Arc<Mesh>, bool)>;

static PICTURES: Mutex<Pictures> = Mutex::new(Kept::new(PICTURE_BYTES, picture_cost));
/// The pictures toned (`adjust`), by their file and what was made of each colour.
type Toned = Kept<(PathBuf, Stamp, [[u64; 4]; 3]), Arc<Pixmap>>;
static TONED: Mutex<Toned> = Mutex::new(Kept::new(PICTURE_BYTES, |(path, ..), pic| ENTRY + path.as_os_str().len() + pic.data().len()));
static MODELS: Mutex<Models> = Mutex::new(Kept::new(MODEL_BYTES, model_cost));

/// A picture's cost: [`ENTRY`], its path and its pixels.
fn picture_cost((path, _): &(PathBuf, Stamp), pic: &Option<Arc<Pixmap>>) -> usize {
    ENTRY + path.as_os_str().len() + pic.as_ref().map_or(0, |pic| pic.data().len())
}

/// A model's cost: [`ENTRY`], its key (the file's path and the parts it was made from) and its mesh.
fn model_cost((file, parts): &ModelKey, (mesh, _): &(Arc<Mesh>, bool)) -> usize {
    ENTRY + file.as_ref().map_or(0, |(path, _)| path.as_os_str().len()) + solids(parts) + mesh.bytes()
}

/// About what `parts` hold, in bytes: each part, its words and points, and what a group holds.
fn solids(parts: &[Solid]) -> usize {
    parts.iter().map(|part| {
        let words = part.id.as_ref().map_or(0, String::len) + part.color.as_ref().map_or(0, String::len);
        let points: usize = part.points.iter().flatten().map(|p| size_of::<Vec<f64>>() + size_of_val(p.as_slice())).sum();
        size_of::<Solid>() + words + points + solids(&part.parts)
    }).sum()
}
/// Kits with the built-in faces alone, and with the machine's.
static FONTS: Mutex<[Vec<Kit>; 2]> = Mutex::new([Vec::new(), Vec::new()]);

/// What a render that stopped half way left is still whole: nothing panics with a lock held.
fn lock<T>(kept: &Mutex<T>) -> MutexGuard<'_, T> {
    kept.lock().unwrap_or_else(PoisonError::into_inner)
}

/// The picture at `path` decoded, its colours multiplied by their alpha as tiny-skia holds them;
/// `None` when it is not there or not read.
pub(crate) fn picture(path: &Path) -> Option<Arc<Pixmap>> {
    let key = (path.to_path_buf(), stamp(path)?);
    if let Some(pic) = lock(&PICTURES).get(&key) {
        return pic;
    }
    let pic = decode(path).map(Arc::new);
    lock(&PICTURES).put(key, pic.clone());
    pic
}

/// `pic`, the picture at `path`, with its colours put through `matrix`.
pub(crate) fn toned(path: &Path, pic: &Pixmap, matrix: &[[f64; 4]; 3]) -> Arc<Pixmap> {
    let Some(stamp) = stamp(path) else { return Arc::new(crate::paint::effects::toned(pic, matrix)) };
    let key = (path.to_path_buf(), stamp, matrix.map(|row| row.map(f64::to_bits)));
    if let Some(kept) = lock(&TONED).get(&key) {
        return kept;
    }
    let made = Arc::new(crate::paint::effects::toned(pic, matrix));
    lock(&TONED).put(key, made.clone());
    made
}

/// Most bytes of an SVG file read, and most held of what they were read into.
const VECTOR_FILE: u64 = 4 << 20;
const VECTOR_BYTES: usize = 32 << 20;
type Vectors = Kept<(PathBuf, Stamp), Option<Arc<resvg::usvg::Tree>>>;
static VECTORS: Mutex<Vectors> = Mutex::new(Kept::new(VECTOR_BYTES, vector_cost));

/// An SVG's cost: [`ENTRY`], its path and about what its tree takes, some times its file's length.
fn vector_cost((path, (_, long)): &(PathBuf, Stamp), tree: &Option<Arc<resvg::usvg::Tree>>) -> usize {
    ENTRY + path.as_os_str().len() + if tree.is_some() { (*long as usize).saturating_mul(8) } else { 0 }
}

/// The SVG at `path` read; `None` when it is not there, too long or not read. It names no file of
/// this machine: only pictures inside it are shown.
pub(crate) fn vector(path: &Path) -> Option<Arc<resvg::usvg::Tree>> {
    let key = (path.to_path_buf(), stamp(path)?);
    if let Some(tree) = lock(&VECTORS).get(&key) {
        return tree;
    }
    let options = resvg::usvg::Options { font_family: "Geist".into(), ..Default::default() };
    let mut resolvers = resvg::usvg::Resolvers::default();
    resolvers.image_href.resolve_string = Box::new(|_, _, _| None);
    resolvers.font = &crate::faces::Faces;
    let tree = std::fs::read(path).ok().filter(|_| key.1.1 <= VECTOR_FILE).and_then(|bytes| resvg::usvg::Tree::from_data(&bytes, &options, &resolvers).ok()).map(Arc::new);
    lock(&VECTORS).put(key, tree.clone());
    tree
}

fn decode(path: &Path) -> Option<Pixmap> {
    let rgba = image::ImageReader::open(path).ok()?.with_guessed_format().ok()?.decode().ok()?.to_rgba8();
    let (w, h) = rgba.dimensions();
    let mut data = rgba.into_raw();
    for px in data.as_chunks_mut::<4>().0 {
        let a = u16::from(px[3]);
        for c in &mut px[..3] {
            *c = ((u16::from(*c) * a + 127) / 255) as u8;
        }
    }
    Pixmap::from_vec(data, tiny_skia::IntSize::from_wh(w, h)?)
}

/// `model`'s mesh as it stands, its file under `assets` read once; and `false` when it names a
/// file that is not there or does not read.
pub(crate) fn model(assets: &Path, model: &Model) -> (Arc<Mesh>, bool) {
    let path = model.src.as_ref().map(|src| assets.join(src));
    let made = |path: Option<&PathBuf>| {
        let Some(path) = path else { return (Mesh::new(model, None), true) };
        let decode = |bytes: &[u8]| image::load_from_memory(bytes).ok().map(|i| { let i = i.to_rgba8(); (i.width(), i.height(), i.into_raw()) });
        let file = std::fs::read(path).ok().and_then(|bytes| relay_solid::read(&bytes, &decode).ok());
        let read = file.is_some();
        (Mesh::new(model, file), read)
    };
    let file = match &path {
        // Not there: nothing to keep it by, and it may be there next time.
        Some(path) => match stamp(path) {
            Some(stamp) => Some((path.clone(), stamp)),
            None => return (Arc::new(made(Some(path)).0), false),
        },
        None => None,
    };
    let key = (file, model.parts.clone());
    if let Some(kept) = lock(&MODELS).get(&key) {
        return kept;
    }
    let (mesh, read) = made(path.as_ref());
    let kept = (Arc::new(mesh), read);
    lock(&MODELS).put(key, kept.clone());
    kept
}

/// A font kit kept, with the machine's faces or without.
pub(crate) fn kit(machine: bool) -> Option<Kit> {
    lock(&FONTS)[usize::from(machine)].pop()
}

/// `kit` kept for the next render, trimmed to what it may hold.
pub(crate) fn kit_back(mut kit: Kit, machine: bool) {
    kit.trim();
    let mut kits = lock(&FONTS);
    let kits = &mut kits[usize::from(machine)];
    if kits.len() < KITS {
        kits.push(kit);
    }
}

/// Whether anything is kept for the next render.
pub fn holds() -> bool {
    !lock(&PICTURES).held.is_empty() || !lock(&TONED).held.is_empty() || !lock(&VECTORS).held.is_empty() || !lock(&MODELS).held.is_empty() || lock(&FONTS).iter().any(|kits| !kits.is_empty())
}

/// Lets go of all that is kept: the fonts and what they shaped, the pictures and the models.
/// What a render holds while it draws is its own, and is not kept when it ends after this.
pub fn let_go() {
    // Dropped with no lock held: a machine's fonts are many maps to give back.
    let fonts = std::mem::take(&mut *lock(&FONTS));
    let (pictures, toned, vectors, models) = (lock(&PICTURES).take(), lock(&TONED).take(), lock(&VECTORS).take(), lock(&MODELS).take());
    drop((fonts, pictures, toned, vectors, models));
}

#[cfg(test)]
mod tests {
    use super::{model, model_cost, picture, picture_cost, Kept, Models, Pictures, ENTRY};
    use relay_bus::design::model::{Model, Shape, Solid};
    use relay_solid::Mesh;
    use std::path::PathBuf;
    use std::sync::Arc;
    use std::time::SystemTime;

    #[test]
    fn a_file_is_read_once_and_again_when_it_is_written_again() {
        let dir = std::env::temp_dir().join(format!("relay-draw-keep-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let path = dir.join("0123456789abcdef.png");
        image::RgbaImage::new(4, 3).save(&path).unwrap();
        let first = picture(&path).unwrap();
        assert!(Arc::ptr_eq(&first, &picture(&path).unwrap()), "decoded once");
        image::RgbaImage::new(5, 3).save(&path).unwrap();
        assert_eq!(picture(&path).unwrap().width(), 5, "written again: read again");
        assert!(picture(&dir.join("not-there.png")).is_none());
        std::fs::write(dir.join("fedcba9876543210.glb"), include_bytes!("../../relay-solid/tests/lid.glb")).unwrap();
        let lid: relay_bus::design::model::Model = serde_json::from_value(serde_json::json!({"src": "fedcba9876543210.glb"})).unwrap();
        let (mesh, read) = model(&dir, &lid);
        assert!(read && !mesh.clips().is_empty() && Arc::ptr_eq(&mesh, &model(&dir, &lid).0));
        let lost: relay_bus::design::model::Model = serde_json::from_value(serde_json::json!({"src": "0000000000000000.glb"})).unwrap();
        assert!(!model(&dir, &lost).1);
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn the_longest_unused_goes_first_and_one_past_the_budget_is_not_kept() {
        let mut kept: Kept<u8, usize> = Kept::new(10, |_, v| *v);
        kept.put(1, 4);
        kept.put(2, 4);
        assert_eq!(kept.get(&1), Some(4));
        kept.put(3, 4);
        assert_eq!((kept.get(&2), kept.get(&1), kept.get(&3), kept.bytes), (None, Some(4), Some(4), 8));
        kept.put(4, 11);
        assert_eq!((kept.get(&4), kept.held.len()), (None, 2));
        kept.put(1, 6);
        assert_eq!((kept.get(&1), kept.get(&3), kept.bytes), (Some(6), Some(4), 10));
        assert_eq!(kept.take().len(), 2);
        assert_eq!((kept.get(&1), kept.bytes), (None, 0));
    }

    /// A picture that does not decode and a model that draws nothing hold no bytes of their own,
    /// and still cost their place: the budget bounds how many are kept, and a model's parts count.
    #[test]
    fn what_holds_nothing_still_counts_against_the_budget() {
        let file = |i: usize| (PathBuf::from(format!("/designs/{i}.png")), (SystemTime::UNIX_EPOCH, 0));
        let mut pictures: Pictures = Kept::new(8 * ENTRY, picture_cost);
        for i in 0..100 {
            pictures.put(file(i), None);
        }
        assert!(pictures.held.len() < 8 && pictures.bytes <= 8 * ENTRY, "{} kept", pictures.held.len());
        assert_eq!(pictures.get(&file(99)), Some(None), "the last one is kept");
        let nothing = (Arc::new(Mesh::new(&Model::default(), None)), true);
        assert_eq!(nothing.0.bytes(), 0);
        let part = |i: usize| Solid { id: Some(format!("g{i}")), ..Solid::new(Shape::Group) };
        let mut models: Models = Kept::new(8 * ENTRY, model_cost);
        for i in 0..100 {
            models.put((None, vec![part(i)]), nothing.clone());
        }
        assert!(models.held.len() < 8 && models.bytes <= 8 * ENTRY, "{} kept", models.held.len());
        let many = (None, (0..500).map(part).collect());
        assert!(model_cost(&many, &nothing) > ENTRY + 500 * size_of::<Solid>());
    }
}

//! What took long to make, kept on disk for the next time this program starts: rock, trees and castles as they grew,
//! the pictures of covers, assets as they were finished, and how cloth and hair swung. A file is known by the same key as in memory and by the build of this program that made
//! it, so a changed engine never reads what an earlier one left. One that is cut short or changed is not read.

use crate::cache::{hex, Key};
use crate::engine::Built;
use crate::finish::{Finished, Timings};
use crate::tex::{Kind, Maps, Tile};
use relay_mesh::{Data, Domain, Layer};
use relay_mesh::math::V3;
use relay_mesh::Report;
use relay_mesh::Mesh;
use std::path::{Path, PathBuf};
use std::sync::{Arc, OnceLock};
use std::time::Duration;

/// What takes less is as soon made again as read.
pub const LONG: Duration = Duration::from_millis(250);
static WORTH_MS: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(LONG.as_millis() as u64);

/// What took this long since `from` is worth writing down.
pub fn long(from: std::time::Instant) -> bool { from.elapsed().as_millis() as u64 >= WORTH_MS.load(std::sync::atomic::Ordering::Relaxed) }

/// From here on what takes `ms` is: 0 for all there is, as a test wants it.
pub fn worth(ms: u64) { WORTH_MS.store(ms, std::sync::atomic::Ordering::Relaxed) }

/// The largest file that is kept.
const MOST: usize = 320 << 20;

/// The build of this program: its file's size and the time it was written.
fn build() -> &'static str {
    static B: OnceLock<String> = OnceLock::new();
    B.get_or_init(|| {
        let of = std::env::current_exe().ok().and_then(|p| std::fs::metadata(p).ok());
        let at = of.as_ref().and_then(|m| m.modified().ok()).and_then(|t| t.duration_since(std::time::UNIX_EPOCH).ok()).map_or(0, |d| d.as_nanos() as u64);
        format!("{:016x}", at ^ of.map_or(0, |m| m.len()).rotate_left(40))
    })
}

fn at(dir: &Path, kind: &str, key: &Key) -> PathBuf {
    dir.join(kind).join(format!("{}-{}", build(), &hex(key)[..40]))
}

fn read(path: &Path) -> Option<Vec<u8>> {
    let mut b = std::fs::read(path).ok()?;
    let tag = b.split_off(b.len().checked_sub(32)?);
    if blake3::hash(&b).as_bytes()[..] != tag[..] { return None }
    // What is used stays: the folder is held under its cap by when a file was last written.
    let _ = std::fs::File::options().append(true).open(path).and_then(|f| f.set_modified(std::time::SystemTime::now()));
    Some(b)
}

fn write(path: &Path, mut b: Vec<u8>) {
    if b.len() > MOST { return }
    let tag = blake3::hash(&b);
    b.extend_from_slice(tag.as_bytes());
    let (Some(dir), Some(name)) = (path.parent(), path.file_name()) else { return };
    // Under another name first, so that nobody reads half of it.
    let half = dir.join(format!(".{}-{}", crate::cache::unlike(), name.to_string_lossy()));
    let done = std::fs::create_dir_all(dir).and_then(|_| std::fs::write(&half, &b)).and_then(|_| std::fs::rename(&half, path));
    match done {
        Ok(()) => crate::cache::wrote(dir.parent().unwrap_or(dir), b.len() as u64),
        Err(_) => { let _ = std::fs::remove_file(&half); }
    }
}

struct Out(Vec<u8>);

impl Out {
    fn n(&mut self, n: usize) { self.0.extend_from_slice(&(n as u32).to_le_bytes()) }
    fn u(&mut self, v: &[u32]) { self.n(v.len()); self.0.extend(v.iter().flat_map(|x| x.to_le_bytes())) }
    fn f<'a>(&mut self, n: usize, v: impl Iterator<Item = &'a f32>) { self.n(n); self.0.extend(v.flat_map(|x| x.to_le_bytes())) }
    fn b(&mut self, v: &[u8]) { self.n(v.len()); self.0.extend_from_slice(v) }
}

struct In<'a>(&'a [u8]);

impl<'a> In<'a> {
    fn some(&mut self, n: usize) -> Option<&'a [u8]> { let (a, b) = self.0.split_at_checked(n)?; self.0 = b; Some(a) }
    fn n(&mut self) -> Option<usize> { Some(u32::from_le_bytes(self.some(4)?.try_into().ok()?) as usize) }
    fn u(&mut self) -> Option<Vec<u32>> { let n = self.n()?; Some(self.some(n.checked_mul(4)?)?.as_chunks::<4>().0.iter().map(|x| u32::from_le_bytes(*x)).collect()) }
    fn f<const N: usize>(&mut self) -> Option<Vec<[f32; N]>> {
        let n = self.n()?;
        let all = self.some(n.checked_mul(4 * N)?)?.as_chunks::<4>().0;
        Some(all.as_chunks::<N>().0.iter().map(|c| c.map(f32::from_le_bytes)).collect())
    }
    fn b(&mut self) -> Option<&'a [u8]> { let n = self.n()?; self.some(n) }
}

const DOMAINS: [Domain; 3] = [Domain::Point, Domain::Face, Domain::Corner];

pub(crate) fn packed(m: &Mesh) -> Vec<u8> {
    let mut o = Out(Vec::with_capacity(m.bytes() + 256));
    o.f(m.positions.len(), m.positions.iter().flatten());
    o.u(&m.face_offsets);
    o.u(&m.corner_verts);
    o.n(m.layers.len());
    for l in &m.layers {
        o.b(l.name.as_bytes());
        o.n(DOMAINS.iter().position(|d| *d == l.domain).unwrap_or(0));
        match &l.data {
            Data::F32(v) => { o.n(0); o.f(v.len(), v.iter()) }
            Data::V2(v) => { o.n(1); o.f(v.len(), v.iter().flatten()) }
            Data::V3(v) => { o.n(2); o.f(v.len(), v.iter().flatten()) }
            Data::Rgba8(v) => { o.n(3); o.b(v.as_flattened()) }
            Data::U32(v) => { o.n(4); o.u(v) }
        }
    }
    o.0
}

pub(crate) fn unpacked(b: &[u8]) -> Option<Mesh> {
    let mut i = In(b);
    let (positions, face_offsets, corner_verts) = (i.f::<3>()?, i.u()?, i.u()?);
    let layers = (0..i.n()?).map(|_| {
        let name = String::from_utf8(i.b()?.to_vec()).ok()?;
        let domain = *DOMAINS.get(i.n()?)?;
        let data = match i.n()? {
            0 => Data::F32(Arc::new(i.f::<1>()?.into_iter().map(|[x]| x).collect())),
            1 => Data::V2(Arc::new(i.f()?)),
            2 => Data::V3(Arc::new(i.f()?)),
            3 => Data::Rgba8(Arc::new(i.b()?.as_chunks::<4>().0.to_vec())),
            4 => Data::U32(Arc::new(i.u()?)),
            _ => return None,
        };
        Some(Layer { name, domain, data })
    }).collect::<Option<Vec<_>>>()?;
    let mut m = Mesh::new();
    (m.positions, m.face_offsets, m.corner_verts, m.layers) = (Arc::new(positions), Arc::new(face_offsets), Arc::new(corner_verts), layers);
    Some(m)
}

/// What is written of a thing by its fields, for those that are said in JSON alone or hold a mesh.
pub mod as_json {
    use serde::{de::Error as _, ser::Error as _, Deserialize, Deserializer, Serializer};
    pub fn serialize<T: serde::Serialize, S: Serializer>(v: &T, s: S) -> Result<S::Ok, S::Error> { s.serialize_str(&serde_json::to_string(v).map_err(S::Error::custom)?) }
    pub fn deserialize<'de, T: serde::de::DeserializeOwned, D: Deserializer<'de>>(d: D) -> Result<T, D::Error> { serde_json::from_str(&String::deserialize(d)?).map_err(D::Error::custom) }
}

pub(crate) struct Bytes(pub Vec<u8>);

impl<'de> serde::Deserialize<'de> for Bytes {
    fn deserialize<D: serde::Deserializer<'de>>(d: D) -> Result<Bytes, D::Error> {
        struct V;
        impl serde::de::Visitor<'_> for V {
            type Value = Bytes;
            fn expecting(&self, f: &mut std::fmt::Formatter) -> std::fmt::Result { f.write_str("bytes") }
            fn visit_bytes<E>(self, b: &[u8]) -> Result<Bytes, E> { Ok(Bytes(b.to_vec())) }
        }
        d.deserialize_bytes(V)
    }
}

impl serde::Serialize for Bytes {
    fn serialize<S: serde::Serializer>(&self, s: S) -> Result<S::Ok, S::Error> { s.serialize_bytes(&self.0) }
}

pub mod as_mesh {
    use super::{packed, unpacked, Bytes, Mesh};
    use serde::{de::Error as _, Deserialize, Deserializer, Serializer};
    pub fn serialize<S: Serializer>(m: &Mesh, s: S) -> Result<S::Ok, S::Error> { s.serialize_bytes(&packed(m)) }
    pub fn deserialize<'de, D: Deserializer<'de>>(d: D) -> Result<Mesh, D::Error> { unpacked(&Bytes::deserialize(d)?.0).ok_or_else(|| D::Error::custom("no mesh")) }
}

pub mod as_meshes {
    use super::{packed, unpacked, Arc, Bytes, Mesh};
    use serde::{de::Error as _, Deserialize, Deserializer, Serialize, Serializer};
    type All = Vec<(u32, u32, Arc<Mesh>)>;
    pub fn serialize<S: Serializer>(v: &All, s: S) -> Result<S::Ok, S::Error> { v.iter().map(|x| (x.0, x.1, Bytes(packed(&x.2)))).collect::<Vec<_>>().serialize(s) }
    pub fn deserialize<'de, D: Deserializer<'de>>(d: D) -> Result<All, D::Error> {
        Vec::<(u32, u32, Bytes)>::deserialize(d)?.into_iter().map(|x| Some((x.0, x.1, Arc::new(unpacked(&x.2.0)?)))).collect::<Option<_>>().ok_or_else(|| D::Error::custom("no mesh"))
    }
}

/// Anything that says itself how it is written, by a key of all it was made from; none when it is not there, or not whole.
pub fn thing<T: serde::de::DeserializeOwned>(dir: &Path, kind: &str, key: &Key) -> Option<T> {
    let b = read(&at(dir, kind, key))?;
    postcard::from_bytes(&b).ok()
}

/// How many things of each kind this program wrote down: what it made anew.
pub fn puts() -> std::collections::BTreeMap<String, usize> { PUT.lock().unwrap_or_else(|e| e.into_inner()).clone() }

static PUT: std::sync::Mutex<std::collections::BTreeMap<String, usize>> = std::sync::Mutex::new(std::collections::BTreeMap::new());

pub fn put_thing<T: serde::Serialize>(dir: &Path, kind: &str, key: &Key, v: &T) {
    *PUT.lock().unwrap_or_else(|e| e.into_inner()).entry(kind.into()).or_default() += 1;
    if let Ok(b) = postcard::to_allocvec(v) { if b.len() <= MOST { write(&at(dir, kind, key), b) } }
}

type Task = Box<dyn FnOnce() + Send>;

/// The thread that writes, and how many tasks it has still to do.
fn writer() -> &'static (std::sync::Mutex<std::sync::mpsc::Sender<Task>>, Arc<(std::sync::Mutex<usize>, std::sync::Condvar)>) {
    static W: OnceLock<(std::sync::Mutex<std::sync::mpsc::Sender<Task>>, Arc<(std::sync::Mutex<usize>, std::sync::Condvar)>)> = OnceLock::new();
    W.get_or_init(|| {
        let (give, take) = std::sync::mpsc::channel::<Task>();
        let left: Arc<(std::sync::Mutex<usize>, std::sync::Condvar)> = Arc::default();
        let own = left.clone();
        let _ = std::thread::Builder::new().name("art-shelf".into()).spawn(move || for t in take {
            let _ = std::panic::catch_unwind(std::panic::AssertUnwindSafe(t));
            *own.0.lock().unwrap_or_else(|e| e.into_inner()) -= 1;
            own.1.notify_all();
        });
        (std::sync::Mutex::new(give), left)
    })
}

/// Writes it when there is time: whoever made it does not wait for the disk. [`settled`] does.
pub fn later(task: impl FnOnce() + Send + 'static) {
    let (give, left) = writer();
    *left.0.lock().unwrap_or_else(|e| e.into_inner()) += 1;
    if give.lock().unwrap_or_else(|e| e.into_inner()).send(Box::new(task)).is_err() { *left.0.lock().unwrap_or_else(|e| e.into_inner()) -= 1 }
}

/// Waits until all is written, for a program that is about to end.
pub fn settled() {
    let left = &writer().1;
    let mut n = left.0.lock().unwrap_or_else(|e| e.into_inner());
    while *n > 0 { n = left.1.wait(n).unwrap_or_else(|e| e.into_inner()) }
}

/// A part's mesh as it was made.
pub fn mesh(dir: &Path, key: &Key) -> Option<Mesh> { unpacked(&read(&at(dir, "grown", key))?) }

pub fn put_mesh(dir: &Path, key: &Key, m: &Mesh) {
    if m.bytes() <= MOST { write(&at(dir, "grown", key), packed(m)) }
}

/// An asset as it was finished: welded, thinned, with what it bumps with and its files. One that is painted, breaks, has
/// cloth in it or something to be said of its looks is made again: what those hold does not lie here.
pub fn built(dir: &Path, key: &Key, name: &str, stuffs: &[crate::tex::stuff::Stuff]) -> Option<Built> {
    let b = read(&at(dir, "whole", key))?;
    let mut i = In(&b);
    let words = |i: &mut In| (0..i.n()?).map(|_| String::from_utf8(i.b()?.to_vec()).ok()).collect::<Option<Vec<_>>>();
    let (mats, notes, worn) = (words(&mut i)?, words(&mut i)?, words(&mut i)?);
    let mesh = unpacked(i.b()?)?;
    let collision = (0..i.n()?).map(|_| unpacked(i.b()?)).collect::<Option<Vec<_>>>()?;
    let glb = i.b()?.to_vec();
    let lods = (0..i.n()?).map(|_| Some((i.n()?, i.b()?.to_vec()))).collect::<Option<Vec<_>>>()?;
    let c = i.u()?;
    let [vertices, faces, triangles, edges, open_edges, non_manifold_edges, flipped_edges, degenerate_faces, shells, inside_out_shells, closed] = <[u32; 11]>::try_from(c).ok()?;
    let wide = |i: &mut In| Some(u64::from_le_bytes(i.some(8)?.try_into().ok()?));
    let genus = match i.n()? { 0 => None, _ => Some(wide(&mut i)? as i64) };
    let (volume, area) = (f64::from_bits(wide(&mut i)?), f64::from_bits(wide(&mut i)?));
    let v = i.f::<3>()?;
    let n = |x: u32| x as usize;
    let report = Report {
        vertices: n(vertices), faces: n(faces), triangles: n(triangles), edges: n(edges), open_edges: n(open_edges), non_manifold_edges: n(non_manifold_edges), flipped_edges: n(flipped_edges),
        degenerate_faces: n(degenerate_faces), shells: n(shells), inside_out_shells: n(inside_out_shells), closed: closed == 1, genus, volume, area, bbox_min: *v.first()?, bbox_max: *v.get(1)?, first_leak: v.get(2).copied(),
    };
    let finished = Finished { name: name.to_string(), mesh, mats, collision, timings: Timings::default(), notes, maps: None, worn };
    Some(Built { key: *key, finished, glb, report, lods, pieces: Vec::new(), cloth: Vec::new(), looks: Vec::new(), stuffs: stuffs.to_vec() })
}

pub fn put_built(dir: &Path, b: &Built) {
    let f = &b.finished;
    if f.maps.is_some() || !b.pieces.is_empty() || !b.cloth.is_empty() || !b.looks.is_empty() || b.bytes() > MOST { return }
    let mut o = Out(Vec::with_capacity(b.bytes() + 4096));
    for words in [&f.mats, &f.notes, &f.worn] { o.n(words.len()); words.iter().for_each(|w| o.b(w.as_bytes())) }
    o.b(&packed(&f.mesh));
    o.n(f.collision.len());
    f.collision.iter().for_each(|m| o.b(&packed(m)));
    o.b(&b.glb);
    o.n(b.lods.len());
    b.lods.iter().for_each(|(n, g)| { o.n(*n); o.b(g) });
    let r = &b.report;
    o.u(&[r.vertices, r.faces, r.triangles, r.edges, r.open_edges, r.non_manifold_edges, r.flipped_edges, r.degenerate_faces, r.shells, r.inside_out_shells, r.closed as usize].map(|x| x as u32));
    o.n(r.genus.is_some() as usize);
    r.genus.iter().for_each(|g| o.0.extend_from_slice(&(*g as u64).to_le_bytes()));
    [r.volume, r.area].iter().for_each(|x| o.0.extend_from_slice(&x.to_bits().to_le_bytes()));
    let v: Vec<V3> = [r.bbox_min, r.bbox_max].into_iter().chain(r.first_leak).collect();
    o.f(v.len(), v.iter().flatten());
    write(&at(dir, "whole", &b.key), o.0)
}

/// Lists of numbers to the last bit, of what a call worked out for long.
pub fn words(dir: &Path, kind: &str, key: &Key) -> Option<Vec<Vec<u32>>> {
    let b = read(&at(dir, kind, key))?;
    let mut i = In(&b);
    (0..i.n()?).map(|_| i.u()).collect()
}

pub fn put_words(dir: &Path, kind: &str, key: &Key, all: &[Vec<u32>]) {
    let mut o = Out(Vec::with_capacity(all.iter().map(|x| x.len() * 4 + 4).sum::<usize>() + 36));
    o.n(all.len());
    all.iter().for_each(|x| o.u(x));
    write(&at(dir, kind, key), o.0)
}

const KINDS: [Kind; 7] = [Kind::Color, Kind::Normal, Kind::Orm, Kind::Glow, Kind::Height, Kind::Edge, Kind::Grain];

/// A repeating picture as it was painted.
pub fn maps(dir: &Path, key: &Key, t: &Tile) -> Option<Maps> {
    let b = read(&at(dir, "tiles", key))?;
    let mut i = In(&b);
    let said = serde_json::from_slice(i.b()?).ok()?;
    let grain = i.f::<2>()?.first().copied();
    let files = (0..i.n()?).map(|_| Some((*KINDS.get(i.n()?)?, Arc::new(i.b()?.to_vec())))).collect::<Option<Vec<_>>>()?;
    Some(Maps { size: t.size, material: t.name.clone(), green: t.green, out: t.out, files, said, grain, others: Vec::new() })
}

pub fn put_maps(dir: &Path, key: &Key, m: &Maps) {
    let mut o = Out(Vec::new());
    o.b(serde_json::to_string(&m.said).expect("said").as_bytes());
    o.f(m.grain.iter().len(), m.grain.iter().flatten());
    o.n(m.files.len());
    for (k, b) in &m.files {
        let Some(k) = KINDS.iter().position(|x| x == k) else { return };
        o.n(k);
        o.b(b);
    }
    write(&at(dir, "tiles", key), o.0)
}

/// So much of this machine's memory as may be held between calls: a `share` of it, no less than `least` and no more than
/// eight times that. A large place needs more than a chair, and a large machine has it.
pub fn room(least: usize, share: usize) -> usize {
    static ALL: OnceLock<usize> = OnceLock::new();
    let all = *ALL.get_or_init(|| {
        let of = std::fs::read_to_string("/proc/meminfo").unwrap_or_default();
        of.lines().find_map(|l| l.strip_prefix("MemTotal:")?.trim().strip_suffix("kB")?.trim().parse::<usize>().ok()).unwrap_or(0) << 10
    });
    (all / share).clamp(least, least * 8)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn what_took_long_is_read_back_the_same_and_a_broken_file_is_not_read() {
        let dir = std::env::temp_dir().join(format!("relay-art-shelf-{}", std::process::id()));
        let src = "a = Asset('SM_A')\na.add(world.rock(1.2, 'crag', seed=3), 'Rock')\na.done()\ntex.cover('Rock', 'mossy cliff', size=256)\n";
        let new = || crate::engine::Engine::new(crate::cache::Cache::new(1 << 28, Some(dir.clone())));
        let (r, out, _) = new().build("t.star", src, &[]).unwrap();
        let m = &out[0].built.finished.mesh;
        let key = [7; 32];
        put_mesh(&dir, &key, m);
        assert!(mesh(&dir, &key).unwrap() == *m);
        let t = &r.tiles[0];
        let (one, had) = new().tile(t);
        assert!(!had);
        put_maps(&dir, &key, &one);
        let two = maps(&dir, &key, t).unwrap();
        assert!(one.files == two.files && one.grain == two.grain && serde_json::to_string(&one.said).unwrap() == serde_json::to_string(&two.said).unwrap());
        // An asset too, all of it, and one that has something to be said of it is not kept.
        let b = &out[0].built;
        put_built(&dir, b);
        let c = built(&dir, &b.key, "SM_A", &b.stuffs).unwrap();
        assert!(c.glb == b.glb && c.lods == b.lods && c.report == b.report && c.finished.mesh == b.finished.mesh && c.finished.collision == b.finished.collision && c.finished.mats == b.finished.mats);
        let said = crate::engine::Built { key: [9; 32], looks: vec![crate::check::Look { check: "x", message: String::new(), fix: "", face: None }], ..c };
        put_built(&dir, &said);
        assert!(built(&dir, &[9; 32], "SM_A", &[]).is_none());
        // One byte of it changed, or its end missing.
        let path = at(&dir, "grown", &key);
        let whole = std::fs::read(&path).unwrap();
        let mut bent = whole.clone();
        bent[100] ^= 1;
        std::fs::write(&path, &bent).unwrap();
        assert!(mesh(&dir, &key).is_none());
        std::fs::write(&path, &whole[..whole.len() / 2]).unwrap();
        assert!(mesh(&dir, &key).is_none());
        std::fs::remove_dir_all(&dir).unwrap();
    }
}

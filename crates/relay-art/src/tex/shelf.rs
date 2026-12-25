//! Painted pictures kept on disk: a call with no daemon, or a daemon started anew, paints again only what changed. Each
//! set of pictures is a file of its own, by all it was painted from and the very program that painted it.

use super::{Kind, Maps, Said, Texture};
use crate::cache::Key;
use relay_mesh::{Data, Mesh};
use std::path::PathBuf;
use std::sync::{Arc, Mutex};

static DISK: Mutex<Option<(PathBuf, f32)>> = Mutex::new(None);

/// What took less than this is as soon painted again as read.
pub const WORTH_MS: f32 = 300.;
const HEAD: &[u8; 8] = b"artmaps2";
const KINDS: [Kind; 7] = [Kind::Color, Kind::Normal, Kind::Orm, Kind::Glow, Kind::Height, Kind::Edge, Kind::Grain];

/// Where pictures that took `worth` ms or more are kept from here on; none: nowhere.
pub fn keep_in(dir: Option<PathBuf>, worth: f32) {
    let dir = dir.map(|d| d.join("maps")).filter(|d| std::fs::create_dir_all(d).is_ok()).map(|d| (d, worth));
    *DISK.lock().unwrap_or_else(|e| e.into_inner()) = dir;
}

fn folder() -> Option<(PathBuf, f32)> { DISK.lock().unwrap_or_else(|e| e.into_inner()).clone() }

/// Where a model's corners lie on its pictures, and the pictures.
pub(super) struct Painted {
    pub uv: Vec<[f32; 2]>,
    pub tangent: Vec<[f32; 4]>,
    pub maps: Maps,
}

/// All layers of a mesh, whatever their names: paint may ask for any.
pub(super) fn hash(h: &mut blake3::Hasher, m: &Mesh) {
    fn put<const N: usize>(h: &mut blake3::Hasher, v: impl Iterator<Item = [u8; N]>) {
        let mut buf = Vec::with_capacity((1 << 16) + 64);
        for b in v {
            buf.extend_from_slice(&b);
            if buf.len() >= 1 << 16 { h.update(&buf); buf.clear(); }
        }
        h.update(&buf);
    }
    put(h, m.positions.iter().flatten().map(|x| x.to_le_bytes()));
    put(h, m.face_offsets.iter().map(|x| x.to_le_bytes()));
    put(h, m.corner_verts.iter().map(|x| x.to_le_bytes()));
    for l in &m.layers {
        h.update(l.name.as_bytes()).update(&[0, l.domain as u8]);
        match &l.data {
            Data::F32(v) => put(h, v.iter().map(|x| x.to_le_bytes())),
            Data::V2(v) => put(h, v.iter().flatten().map(|x| x.to_le_bytes())),
            Data::V3(v) => put(h, v.iter().flatten().map(|x| x.to_le_bytes())),
            Data::Rgba8(v) => put(h, v.iter().copied()),
            Data::U32(v) => put(h, v.iter().map(|x| x.to_le_bytes())),
        }
        h.update(&[7]);
    }
}

/// The program itself: another build may paint otherwise, whether or not its version says so.
fn program() -> [u8; 32] {
    static ONE: std::sync::OnceLock<[u8; 32]> = std::sync::OnceLock::new();
    *ONE.get_or_init(|| {
        let of = std::fs::metadata("/proc/self/exe").or_else(|_| std::env::current_exe().and_then(std::fs::metadata));
        let when = of.as_ref().ok().and_then(|m| m.modified().ok()).and_then(|t| t.duration_since(std::time::UNIX_EPOCH).ok()).map_or(0, |d| d.as_nanos());
        *blake3::Hasher::new().update(crate::cache::ENGINE_VERSION.as_bytes()).update(&of.map_or(0, |m| m.len()).to_le_bytes()).update(&when.to_le_bytes()).finalize().as_bytes()
    })
}

/// The folder what is kept lies in, each kind in one of its own.
pub(crate) fn disk() -> Option<PathBuf> { folder()?.0.parent().map(|d| d.to_path_buf()) }

/// Whether anything is kept at all.
pub(super) fn on() -> bool { folder().is_some() }

/// What the pictures of the faces `on` come from. `names`: the mesh's materials; `high`: what a detailed mesh is made from,
/// and how many of its parts are the mesh's own.
fn key(mesh: &Mesh, high: Option<(Key, u32)>, on: &[bool], names: &[String], t: &Texture, painted: &[&(String, super::Mat)], shade: f64) -> Key {
    let mut h = blake3::Hasher::new();
    h.update(&program());
    // Of the other materials nothing: another set's paint is no business of this one.
    let own = Texture { mats: Vec::new(), sets: Vec::new(), high: Vec::new(), ..t.clone() };
    h.update(serde_json::to_string(&(own, names, painted, shade, high)).unwrap_or_default().as_bytes());
    h.update(&on.iter().map(|b| *b as u8).collect::<Vec<_>>());
    hash(&mut h, mesh);
    *h.finalize().as_bytes()
}

/// The same of one set of `f`'s pictures.
pub(super) fn of(f: &crate::finish::Finished, high: Option<(Key, u32)>, slot: &[u32], on: &[bool], t: &Texture, shade: f64) -> Key {
    let mut worn = vec![high.is_some(); f.mats.len()];
    on.iter().zip(slot).filter(|x| *x.0).for_each(|(_, s)| if let Some(h) = worn.get_mut(*s as usize) { *h = true });
    // Of a detailed model any of its own may show through, and what they are is not known before it is made.
    let paints: Vec<&(String, super::Mat)> = t.mats.iter().filter(|(n, _)| high.is_some() || f.mats.iter().zip(&worn).any(|(x, h)| *h && x == n)).collect();
    key(&f.mesh, high, on, &f.mats, t, &paints, shade)
}

pub(super) fn write(key: &Key, uv: &[[f32; 2]], tangent: &[[f32; 4]], maps: &Maps) {
    let s = &maps.said;
    let Some((dir, _)) = folder().filter(|d| s.uv_ms + s.bake_ms + s.paint_ms >= d.1) else { return };
    let files: Vec<(usize, usize)> = maps.files.iter().map(|(k, b)| (KINDS.iter().position(|x| x == k).unwrap_or(0), b.len())).collect();
    let head = serde_json::json!({"corners": uv.len(), "files": files, "grain": maps.grain.map(|g| g.map(f32::to_bits)), "said": Said { uv_ms: 0., bake_ms: 0., paint_ms: 0., ..s.clone() }}).to_string();
    let mut o = Vec::with_capacity(maps.bytes() + uv.len() * 24 + head.len() + 16);
    o.extend(HEAD);
    o.extend((head.len() as u32).to_le_bytes());
    o.extend(head.as_bytes());
    uv.iter().flatten().chain(tangent.iter().flatten()).for_each(|x| o.extend(x.to_le_bytes()));
    maps.files.iter().for_each(|f| o.extend(f.1.iter()));
    // Whole, or not there: a file cut short is not read.
    o.extend(blake3::hash(&o).as_bytes());
    if crate::service::write_atomic(&dir.join(format!("{}.maps", crate::cache::hex(key))), &o).is_ok() {
        crate::cache::wrote(dir.parent().unwrap_or(&dir), o.len() as u64);
    }
}

/// What was measured of a figure that is made as this one is.
pub fn said(key: &Key) -> Option<serde_json::Value> {
    let file = folder()?.0.parent()?.join("said").join(format!("{}.json", told(key)));
    let v = serde_json::from_slice(&std::fs::read(&file).ok()?).ok()?;
    crate::cache::used(&file);
    Some(v)
}

pub fn keep_said(key: &Key, v: &serde_json::Value) {
    let Some(dir) = folder().and_then(|d| d.0.parent().map(|d| d.to_path_buf())) else { return };
    let b = v.to_string();
    if crate::service::write_atomic(&dir.join("said").join(format!("{}.json", told(key))), b.as_bytes()).is_ok() { crate::cache::wrote(&dir, b.len() as u64) }
}

fn told(key: &Key) -> String { blake3::Hasher::new().update(&program()).update(key).finalize().to_hex().to_string() }

pub(super) fn read(key: &Key, t: &Texture, corners: usize) -> Option<Painted> {
    let file = folder()?.0.join(format!("{}.maps", crate::cache::hex(key)));
    let all = std::fs::read(&file).ok()?;
    let (b, sum) = all.split_at_checked(all.len().checked_sub(32)?)?;
    if blake3::hash(b).as_bytes() != sum || b.get(..8)? != HEAD { return None }
    let n = u32::from_le_bytes(b.get(8..12)?.try_into().ok()?) as usize;
    let head: serde_json::Value = serde_json::from_slice(b.get(12..12 + n)?).ok()?;
    if head["corners"].as_u64()? as usize != corners { return None }
    let (mut raw, mut rest) = b.get(12 + n..)?.split_at_checked(corners * 24)?;
    let mut take = |n: usize| { let (a, b) = raw.split_at(n * 4); raw = b; a.as_chunks::<4>().0.iter().map(|x| f32::from_le_bytes(*x)).collect::<Vec<_>>() };
    let (uv, tangent) = (take(corners * 2).as_chunks::<2>().0.to_vec(), take(corners * 4).as_chunks::<4>().0.to_vec());
    let mut files = Vec::new();
    for f in head["files"].as_array()? {
        let (a, b) = rest.split_at_checked(f[1].as_u64()? as usize)?;
        rest = b;
        files.push((*KINDS.get(f[0].as_u64()? as usize)?, Arc::new(a.to_vec())));
    }
    crate::cache::used(&file);
    let said: Said = serde_json::from_value(head["said"].clone()).ok()?;
    let grain: Option<[u32; 2]> = serde_json::from_value(head["grain"].clone()).ok()?;
    Some(Painted { uv, tangent, maps: Maps { size: t.size, material: String::new(), green: t.green, out: t.out, files, said, grain: grain.map(|g| g.map(f32::from_bits)), others: Vec::new() } })
}

//! What took long to make, kept on disk for the next time this program starts: rock, trees and castles as they grew,
//! and the pictures of covers. A file is known by the same key as in memory and by the build of this program that made
//! it, so a changed engine never reads what an earlier one left. One that is cut short or changed is not read.

use crate::cache::{hex, Key};
use crate::tex::{Kind, Maps, Tile};
use relay_mesh::{Data, Domain, Layer};
use relay_mesh::Mesh;
use std::path::{Path, PathBuf};
use std::sync::{Arc, OnceLock};
use std::time::Duration;

/// What takes less is as soon made again as read.
pub const LONG: Duration = Duration::from_millis(250);
/// The largest file that is kept.
const MOST: usize = 256 << 20;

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
    let half = dir.join(format!(".{}-{}", std::process::id(), name.to_string_lossy()));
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

fn packed(m: &Mesh) -> Vec<u8> {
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

fn unpacked(b: &[u8]) -> Option<Mesh> {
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

/// A part's mesh as it was made.
pub fn mesh(dir: &Path, key: &Key) -> Option<Mesh> { unpacked(&read(&at(dir, "grown", key))?) }

pub fn put_mesh(dir: &Path, key: &Key, m: &Mesh) {
    if m.bytes() <= MOST { write(&at(dir, "grown", key), packed(m)) }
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

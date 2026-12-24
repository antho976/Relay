//! Every op's result kept by what it was made from (brief V of the 3D tool report). A part's key
//! is a BLAKE3 hash of the engine version, the asset's name, the part's index and slot, and its
//! options in a canonical encoding (JSON of the recipe, floats as Rust prints them, which round
//! trips exactly); an asset's key hashes its parts' keys with its `done()` and collision boxes.
//! An edit to one number changes one part's key and one asset's key; everything else is a hit.
//!
//! Results live in memory under a byte cap, oldest use dropped first. The disk folder
//! (`~/.cache/relay-art`) keeps only what is slow to make again and is read back: cloth that fell
//! (`cloth/`), what grew and its covers ([`crate::shelf`]), painted models (`maps/`, `tex::shelf`) and what effects take to
//! a game (`fx/`). It is held under a byte cap of its own ([`trim_disk`]).

use crate::recipe::{AssetRecipe, Part};
use std::collections::HashMap;
use std::path::PathBuf;
use std::sync::{Arc, Mutex};

/// Bumped whenever a change to the engine would change any output: old cache entries then miss.
pub const ENGINE_VERSION: &str = "relay-art 26";

pub type Key = [u8; 32];

pub fn hex(k: &Key) -> String {
    k.iter().map(|b| format!("{b:02x}")).collect()
}

/// A part's key: everything its mesh depends on, nothing else (not its line in the recipe).
pub fn part_key(asset: &str, index: u32, slot: [u32; 2], part: &Part, files: &crate::solid::Files) -> Key {
    let mut h = blake3::Hasher::new();
    h.update(ENGINE_VERSION.as_bytes());
    h.update(&[0]);
    h.update(asset.as_bytes());
    h.update(&[0]);
    h.update(&index.to_le_bytes());
    h.update(&slot[0].to_le_bytes());
    if slot[1] != slot[0] {
        h.update(&slot[1].to_le_bytes());
    }
    let mut read = Vec::new();
    crate::solid::files_of(&part.shape, &mut read);
    for f in read {
        h.update(&files.get(f).map_or([0; 32], |(k, _)| *k));
    }
    let mut p = serde_json::to_value(part).expect("part");
    if let Some(o) = p.as_object_mut() {
        o.remove("span");
    }
    h.update(p.to_string().as_bytes());
    *h.finalize().as_bytes()
}

/// What a texture is made from, as text, without the lines it was written on. What its `high`
/// parts read from files is hashed by their own keys.
pub fn texture_text(t: &crate::tex::Texture) -> String {
    let mut v = serde_json::to_value(t).expect("texture");
    v["high"].as_array_mut().into_iter().flatten().filter_map(|p| p.as_object_mut()).for_each(|p| { p.remove("span"); });
    v.to_string()
}

/// An asset's key from its parts' keys and how it is finished.
pub fn asset_key(asset: &AssetRecipe, parts: &[Key]) -> Key {
    let mut h = blake3::Hasher::new();
    h.update(ENGINE_VERSION.as_bytes());
    h.update(asset.name.as_bytes());
    h.update(&[0]);
    for k in parts {
        h.update(k);
    }
    h.update(serde_json::to_string(&asset.done).expect("done").as_bytes());
    h.update(serde_json::to_string(&asset.hulls).expect("hulls").as_bytes());
    if let Some(t) = &asset.texture {
        h.update(b"texture").update(texture_text(t).as_bytes());
    }
    if !asset.stuffs.is_empty() {
        h.update(b"stuffs").update(serde_json::to_string(&asset.stuffs).expect("stuffs").as_bytes());
    }
    *h.finalize().as_bytes()
}

struct Entry<V> {
    value: Arc<V>,
    bytes: usize,
    used: u64,
}

/// A map that forgets what was used longest ago once it holds more than `cap` bytes.
pub struct Lru<V> {
    map: HashMap<Key, Entry<V>>,
    cap: usize,
    held: usize,
    tick: u64,
    pub hits: u64,
    pub misses: u64,
}

impl<V> Lru<V> {
    pub fn new(cap: usize) -> Lru<V> {
        Lru { map: HashMap::new(), cap, held: 0, tick: 0, hits: 0, misses: 0 }
    }

    pub fn get(&mut self, k: &Key) -> Option<Arc<V>> {
        self.tick += 1;
        match self.map.get_mut(k) {
            Some(e) => {
                e.used = self.tick;
                self.hits += 1;
                Some(e.value.clone())
            }
            None => {
                self.misses += 1;
                None
            }
        }
    }

    pub fn put(&mut self, k: Key, value: Arc<V>, bytes: usize) {
        self.tick += 1;
        if let Some(old) = self.map.insert(k, Entry { value, bytes, used: self.tick }) {
            self.held -= old.bytes;
        }
        self.held += bytes;
        while self.held > self.cap && self.map.len() > 1 {
            let oldest = *self.map.iter().min_by_key(|(_, e)| e.used).map(|(k, _)| k).expect("non-empty");
            if let Some(e) = self.map.remove(&oldest) {
                self.held -= e.bytes;
            }
        }
    }

    pub fn held(&self) -> usize {
        self.held
    }

    pub fn len(&self) -> usize {
        self.map.len()
    }

    pub fn is_empty(&self) -> bool {
        self.map.is_empty()
    }

    pub fn clear(&mut self) {
        self.map.clear();
        self.held = 0;
    }
}

/// The memory cache of part meshes and built assets, and the optional disk folder.
pub struct Cache {
    pub parts: Mutex<Lru<relay_mesh::Mesh>>,
    pub assets: Mutex<Lru<crate::engine::Built>>,
    pub disk: Option<PathBuf>,
}

impl Cache {
    /// `cap` bytes in memory, split between parts and assets.
    pub fn new(cap: usize, disk: Option<PathBuf>) -> Cache {
        if let Some(d) = &disk {
            let _ = std::fs::create_dir_all(d);
        }
        Cache { parts: Mutex::new(Lru::new(cap / 2)), assets: Mutex::new(Lru::new(cap / 2)), disk }
    }

    /// The folder relay-art keeps what it reads back in: `$XDG_CACHE_HOME/relay-art`, or `~/.cache/relay-art`.
    pub fn default_disk() -> Option<PathBuf> {
        std::env::var_os("XDG_CACHE_HOME").map(PathBuf::from).or_else(|| std::env::var_os("HOME").map(|h| PathBuf::from(h).join(".cache"))).map(|d| d.join("relay-art"))
    }
}

/// The disk folder's default cap: `RELAY_ART_DISK_MB` changes it.
pub const DISK_MB: u64 = 2048;

/// Keeps the disk folder within `cap` bytes, the files written or read back longest ago removed first, and
/// removes the finished `.glb` files earlier versions left at its top (they were never read
/// back). Answers how many files went and how many bytes they held.
pub fn trim_disk(dir: &std::path::Path, cap: u64) -> (usize, u64) {
    fn walk(d: &std::path::Path, out: &mut Vec<(std::time::SystemTime, u64, PathBuf)>) {
        for e in std::fs::read_dir(d).into_iter().flatten().flatten() {
            let Ok(t) = e.file_type() else { continue };
            // A file being written goes in under a name with a dot first: left alone.
            if e.file_name().to_string_lossy().starts_with('.') {
                continue;
            }
            if t.is_dir() {
                walk(&e.path(), out);
            } else if t.is_file() {
                if let Ok(m) = e.metadata() {
                    out.push((m.modified().unwrap_or(std::time::UNIX_EPOCH), m.len(), e.path()));
                }
            }
        }
    }
    let mut files = Vec::new();
    walk(dir, &mut files);
    let (mut gone, mut freed) = (0, 0);
    let old_glb = |p: &std::path::Path| p.parent() == Some(dir) && p.extension().is_some_and(|x| x == "glb") && p.file_stem().and_then(|s| s.to_str()).is_some_and(|s| s.len() == 64 && s.bytes().all(|b| b.is_ascii_hexdigit()));
    files.retain(|(_, n, p)| {
        if old_glb(p) && std::fs::remove_file(p).is_ok() {
            gone += 1;
            freed += n;
            return false;
        }
        true
    });
    let mut held: u64 = files.iter().map(|f| f.1).sum();
    files.sort();
    for (_, n, p) in files {
        if held <= cap {
            break;
        }
        if std::fs::remove_file(&p).is_ok() {
            held -= n;
            gone += 1;
            freed += n;
        }
    }
    (gone, freed)
}

/// Marks a kept file as used now: those not asked for longest go first.
pub fn used(file: &std::path::Path) {
    let _ = std::fs::File::options().append(true).open(file).and_then(|f| f.set_modified(std::time::SystemTime::now()));
}

/// Told of what was just written into the folder: every so much of it, the folder is trimmed again, daemon or none.
pub fn wrote(dir: &std::path::Path, bytes: u64) {
    static SINCE: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(u64::MAX / 2);
    use std::sync::atomic::Ordering::Relaxed;
    let cap = disk_cap();
    // The first of a run always: a call with no daemon has no other time to.
    if SINCE.fetch_add(bytes, Relaxed).saturating_add(bytes) > cap / 16 {
        SINCE.store(0, Relaxed);
        trim_disk(dir, cap);
    }
}

/// The cap from `RELAY_ART_DISK_MB`, in bytes.
pub fn disk_cap() -> u64 {
    std::env::var("RELAY_ART_DISK_MB").ok().and_then(|v| v.trim().parse::<u64>().ok()).unwrap_or(DISK_MB) << 20
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn lru_drops_the_oldest_past_its_cap() {
        let mut l: Lru<u32> = Lru::new(100);
        let k = |i: u8| [i; 32];
        l.put(k(1), Arc::new(1), 40);
        l.put(k(2), Arc::new(2), 40);
        assert!(l.get(&k(1)).is_some());
        l.put(k(3), Arc::new(3), 40);
        assert!(l.get(&k(2)).is_none(), "2 was used longest ago");
        assert!(l.get(&k(1)).is_some() && l.get(&k(3)).is_some());
        assert_eq!(l.held(), 80);
    }
}

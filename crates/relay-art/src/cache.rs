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
pub const ENGINE_VERSION: &str = "relay-art 226";

pub type Key = [u8; 32];

/// Numbers into a key, and how many there are.
pub fn put(h: &mut blake3::Hasher, x: impl Iterator<Item = u32>) {
    let b: Vec<u8> = x.flat_map(u32::to_le_bytes).collect();
    h.update(&(b.len() as u64).to_le_bytes()).update(&b);
}

/// Places as [`put`] takes them.
pub fn floats(p: &[[f32; 3]]) -> impl Iterator<Item = u32> + '_ { p.iter().flatten().map(|x| x.to_bits()) }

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

struct Held<V> {
    map: HashMap<Key, Entry<V>>,
    held: usize,
}

/// A map that forgets what was used longest ago once it holds more than `cap` bytes. It is one of the stores that
/// [`crate::keep`] holds within one limit together.
pub struct Lru<V> {
    in_: Arc<Mutex<Held<V>>>,
    cap: usize,
    pub hits: u64,
    pub misses: u64,
}

fn open<V>(m: &Mutex<Held<V>>) -> std::sync::MutexGuard<'_, Held<V>> {
    m.lock().unwrap_or_else(|e| e.into_inner())
}

impl<V: Send + Sync> crate::keep::Store for Mutex<Held<V>> {
    fn oldest(&self) -> Option<u64> {
        open(self).map.values().map(|e| e.used).min()
    }

    fn many(&self) -> usize { open(self).map.len() }

    fn drop_before(&self, at: u64) -> usize {
        // Freed once the store is open to others again.
        let gone: Vec<Entry<V>> = {
            let mut h = open(self);
            let gone: Vec<Entry<V>> = h.map.extract_if(|_, e| e.used < at).map(|x| x.1).collect();
            h.held -= gone.iter().map(|e| e.bytes).sum::<usize>();
            gone
        };
        gone.len()
    }
}

impl<V: Send + Sync + 'static> Lru<V> {
    pub fn new(cap: usize) -> Lru<V> {
        let in_ = Arc::new(Mutex::new(Held { map: HashMap::new(), held: 0 }));
        let weak: std::sync::Weak<Mutex<Held<V>>> = Arc::downgrade(&in_);
        crate::keep::know(weak);
        Lru { in_, cap, hits: 0, misses: 0 }
    }

    pub fn get(&mut self, k: &Key) -> Option<Arc<V>> {
        match open(&self.in_).map.get_mut(k) {
            Some(e) => {
                e.used = crate::keep::used();
                self.hits += 1;
                Some(e.value.clone())
            }
            None => {
                self.misses += 1;
                None
            }
        }
    }

    /// All that are so, the one used last first. That is no use of them: [`Lru::get`] is.
    pub fn those(&self, is: impl Fn(&V) -> bool) -> Vec<Arc<V>> {
        let h = open(&self.in_);
        let mut all: Vec<&Entry<V>> = h.map.values().filter(|e| is(&e.value)).collect();
        all.sort_by_key(|e| std::cmp::Reverse(e.used));
        all.into_iter().map(|e| e.value.clone()).collect()
    }

    pub fn put(&mut self, k: Key, value: Arc<V>, bytes: usize) {
        crate::keep::made();
        let mut h = open(&self.in_);
        if let Some(old) = h.map.insert(k, Entry { value, bytes, used: crate::keep::used() }) {
            h.held -= old.bytes;
        }
        h.held += bytes;
        while h.held > self.cap && h.map.len() > 1 {
            let oldest = *h.map.iter().min_by_key(|(_, e)| e.used).map(|(k, _)| k).expect("non-empty");
            if let Some(e) = h.map.remove(&oldest) {
                h.held -= e.bytes;
            }
        }
    }

    pub fn held(&self) -> usize {
        open(&self.in_).held
    }

    pub fn len(&self) -> usize {
        open(&self.in_).map.len()
    }

    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }

    pub fn clear(&mut self) {
        let mut h = open(&self.in_);
        h.map.clear();
        h.held = 0;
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
pub const DISK_MB: u64 = 4096;

/// What a file is called while it is written has this in it: two calls may write the same one at the same time.
pub fn unlike() -> String {
    static N: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(0);
    format!("{}-{}", std::process::id(), N.fetch_add(1, std::sync::atomic::Ordering::Relaxed))
}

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

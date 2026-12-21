//! Whether an Unreal project's assets are what their source files make, asked of the files alone.
//!
//! An asset keeps, for each file it was imported from, the file's name, time and MD5, in the part of its
//! header that the asset registry reads. So a changed texture nobody imported is found in the time it
//! takes to look at the files, with no editor. It goes wrong the other way too: big sources are not in
//! git and stay in the checkout that made them, and importing the old ones of another checkout puts
//! an old version back without a word. The time tells the two apart.
//!
//! [`before`] and [`Before::after`] hold a script that imports to it: nothing is read that somebody still
//! writes, and an import that went back, or read half a file, is said in its answer.

use anyhow::{bail, Result};
use serde_json::{json, Map, Value};
use std::collections::HashMap;
use std::io::{Read, Seek, SeekFrom};
use std::path::{Component, Path, PathBuf};
use std::time::{Duration, Instant, UNIX_EPOCH};

/// What Unreal imports, as far as a half-written one could be told or matter.
const KINDS: [&str; 16] = ["fbx", "obj", "glb", "gltf", "usd", "usda", "usdc", "abc", "png", "jpg", "jpeg", "tga", "exr", "hdr", "wav", "csv"];
const TAG: &[u8] = b"\x10\0\0\0AssetImportData\0";
/// The most of a header read when its length cannot be told.
const HEADER: usize = 2 << 20;

/// One file an asset was made from, as the asset says it. `at` is 0 where it says no time: a font face is
/// imported with the engine's earliest one, and no MD5.
#[derive(Clone, Debug, PartialEq)]
struct Source { file: String, at: u64, md5: Option<String> }

/// An asset whose source here is another than the one it was made from.
#[derive(Debug, PartialEq)]
pub struct Differs { pub asset: String, pub file: PathBuf }

#[derive(Default, Debug)]
pub struct Found {
    /// The source changed since: the game has the old one.
    pub newer: Vec<Differs>,
    /// The source here is an older one: importing it would put it back.
    pub older: Vec<Differs>,
    pub compared: usize,
    /// Recorded sources that are not on this machine.
    pub absent: usize,
    /// Assets that keep neither their source's time nor its MD5: nothing tells whether they are current.
    pub untold: usize,
}

type Records = HashMap<String, Vec<Source>>;

/// What is known of files that have not changed since the last look.
#[derive(Default)]
struct Known { assets: Map<String, Value>, digests: Map<String, Value>, changed: bool }

fn known_at(root: &Path) -> PathBuf { root.join("Saved/Relay/sources.json") }

impl Known {
    fn read(root: &Path) -> Known {
        let mut kept: Value = std::fs::read(known_at(root)).ok().and_then(|text| serde_json::from_slice(&text).ok()).unwrap_or(Value::Null);
        let mut part = |name: &str| match kept[name].take() { Value::Object(part) => part, _ => Map::new() };
        Known { assets: part("assets"), digests: part("digests"), changed: false }
    }

    fn write(&self, root: &Path) {
        if !self.changed { return; }
        let (path, part) = (known_at(root), known_at(root).with_extension(format!("{}.part", std::process::id())));
        let _ = path.parent().map(std::fs::create_dir_all);
        if std::fs::write(&part, json!({"assets": self.assets, "digests": self.digests}).to_string()).is_ok() { let _ = std::fs::rename(part, path); }
    }

    fn digest(&mut self, file: &Path) -> Option<String> {
        let (key, stamp) = (file.to_string_lossy().into_owned(), stamp(&std::fs::metadata(file).ok()?));
        if let Some(had) = self.digests.get(&key).filter(|had| had["is"] == stamp).and_then(|had| had["md5"].as_str()) { return Some(had.to_string()); }
        use md5::Digest;
        let (mut hash, mut from, mut part) = (md5::Md5::new(), std::fs::File::open(file).ok()?, vec![0; 1 << 20]);
        loop {
            let read = from.read(&mut part).ok()?;
            if read == 0 { break; }
            hash.update(&part[..read]);
        }
        let md5: String = hash.finalize().iter().map(|byte| format!("{byte:02x}")).collect();
        self.digests.insert(key, json!({"is": stamp, "md5": md5}));
        self.changed = true;
        Some(md5)
    }
}

fn seconds(meta: &std::fs::Metadata) -> u64 { meta.modified().ok().and_then(|at| at.duration_since(UNIX_EPOCH).ok()).map_or(0, |at| at.as_secs()) }

fn stamp(meta: &std::fs::Metadata) -> String {
    let at = meta.modified().ok().and_then(|at| at.duration_since(UNIX_EPOCH).ok()).map_or(0, |at| at.as_nanos());
    format!("{} {at}", meta.len())
}

/// The content folders of a project, each with the name its assets go by.
fn content(root: &Path) -> Vec<(String, PathBuf)> {
    let mut out = vec![("/Game".to_string(), root.join("Content"))];
    for plugin in std::fs::read_dir(root.join("Plugins")).into_iter().flatten().flatten() {
        let folder = plugin.path().join("Content");
        if folder.is_dir() { out.push((format!("/{}", plugin.file_name().to_string_lossy()), folder)); }
    }
    out
}

/// Every asset file, with its name in the game and what it was when looked at.
fn assets(root: &Path) -> Vec<(String, PathBuf, String)> {
    fn walk(name: &str, folder: &Path, out: &mut Vec<(String, PathBuf, String)>) {
        for entry in std::fs::read_dir(folder).into_iter().flatten().flatten() {
            let (path, called) = (entry.path(), entry.file_name().to_string_lossy().into_owned());
            let Ok(kind) = entry.file_type() else { continue };
            // One file for each actor of a level: none is imported.
            if kind.is_dir() { if !called.starts_with("__External") { walk(&format!("{name}/{called}"), &path, out); } continue; }
            let (Some(stem), Ok(meta)) = (called.strip_suffix(".uasset"), entry.metadata()) else { continue };
            out.push((format!("{name}/{stem}"), path, stamp(&meta)));
        }
    }
    let mut out = Vec::new();
    for (name, folder) in content(root) { walk(&name, &folder, &mut out); }
    out
}

/// How long the header of a package is: its summary says so after the versions, and after the hash that
/// UE 5.6 put there; before that, after the list of custom versions.
fn header_length(start: &[u8]) -> Option<usize> {
    let int = |at: usize| Some(i32::from_le_bytes(start.get(at..at + 4)?.try_into().ok()?));
    if int(0)? as u32 != 0x9E2A_83C1 { return None; }
    let legacy = int(4)?;
    let ue5 = if legacy <= -8 { int(16)? } else { 0 };
    let after = if legacy <= -8 { 24 } else { 20 };
    let at = if ue5 >= 1016 { after + 20 } else { after + 4 + usize::try_from(int(after)?).ok().filter(|count| *count < 1000)? * 20 };
    usize::try_from(int(at)?).ok().filter(|length| *length > at)
}

/// What an asset says it was made from; nothing for one that was not imported.
fn sources(asset: &Path) -> std::io::Result<Vec<Source>> {
    let mut file = std::fs::File::open(asset)?;
    let mut text = vec![0; 64 << 10];
    let mut filled = 0;
    loop {
        let read = file.read(&mut text[filled..])?;
        filled += read;
        if let Some(said) = told(&text[..filled]) { return Ok(said); }
        let whole = header_length(&text[..filled]).unwrap_or(if filled > 16 && text[..4] == 0x9E2A_83C1_u32.to_le_bytes() { HEADER } else { 0 }).min(64 << 20);
        if read == 0 || filled >= whole { return Ok(Vec::new()); }
        if filled == text.len() { text.resize(whole.max(filled + 1), 0); }
    }
}

/// The record in a header: a text of the registry's, its name and then its value, each with its length.
/// The name alone is in the package's list of names too, and no list follows it there.
fn told(header: &[u8]) -> Option<Vec<Source>> {
    let mut from = 0;
    loop {
        let at = from + memmem(&header[from..], TAG)? + TAG.len();
        from = at;
        let length = i32::from_le_bytes(header.get(at..at + 4)?.try_into().ok()?);
        // Characters, and for a text that is not plain, two bytes of each.
        let (bytes, wide) = (length.unsigned_abs() as usize, length < 0);
        if bytes > HEADER { continue; }
        let Some(value) = header.get(at + 4..at + 4 + bytes * if wide { 2 } else { 1 }) else { continue };
        let text = if wide { String::from_utf16_lossy(&value.as_chunks::<2>().0.iter().map(|two| u16::from_le_bytes(*two)).collect::<Vec<_>>()) } else { String::from_utf8_lossy(value).into_owned() };
        let Ok(Value::Array(said)) = serde_json::from_str(text.trim_end_matches('\0')) else { continue };
        return Some(said.iter().filter_map(|source| {
            let number = &source["Timestamp"];
            let md5 = source["FileMD5"].as_str().map(str::to_lowercase).filter(|md5| md5.len() == 32 && md5.contains(|c| c != '0'));
            Some(Source { file: source["RelativeFilename"].as_str().filter(|file| !file.is_empty())?.to_string(), at: number.as_u64().or_else(|| number.as_str()?.parse().ok()).unwrap_or(0), md5 })
        }).collect());
    }
}

fn memmem(text: &[u8], wanted: &[u8]) -> Option<usize> {
    let mut from = 0;
    while let Some(at) = text[from..].iter().position(|byte| *byte == wanted[4]) {
        let start = from + at;
        if start >= 4 && text[start - 4..].starts_with(wanted) { return Some(start - 4); }
        from = start + 1;
    }
    None
}

/// Every asset's record, read where the asset is another than at the last look.
fn records(root: &Path, known: &mut Known) -> Records {
    let (mut out, mut unread) = (Records::new(), Vec::new());
    let mut now = Map::new();
    let of = |kept: &Value| -> Option<Vec<Source>> {
        kept["from"].as_array()?.iter().map(|one| Some(Source { file: one[0].as_str()?.into(), at: one[1].as_u64()?, md5: one[2].as_str().map(Into::into) })).collect()
    };
    let had = known.assets.len();
    for (name, path, stamp) in assets(root) {
        match known.assets.remove(&name).filter(|kept| kept["is"] == stamp).and_then(|kept| Some((of(&kept)?, kept))) {
            Some((said, kept)) => { now.insert(name.clone(), kept); if !said.is_empty() { out.insert(name, said); } }
            None => unread.push((name, path, stamp)),
        }
    }
    known.changed |= !unread.is_empty() || now.len() != had;
    let next = std::sync::atomic::AtomicUsize::new(0);
    let work = || {
        let mut said = Vec::new();
        while let Some((name, path, stamp)) = unread.get(next.fetch_add(1, std::sync::atomic::Ordering::Relaxed)) {
            if let Ok(found) = sources(path) { said.push((name.clone(), stamp.clone(), found)); }
        }
        said
    };
    let threads = std::thread::available_parallelism().map_or(1, usize::from).min(8).min(1 + unread.len() / 64);
    let said: Vec<_> = std::thread::scope(|scope| {
        let helpers: Vec<_> = (1..threads).map(|_| scope.spawn(work)).collect();
        work().into_iter().chain(helpers.into_iter().flat_map(|helper| helper.join().unwrap_or_default())).collect()
    });
    for (name, stamp, found) in said {
        let kept: Vec<Value> = found.iter().map(|one| json!([one.file, one.at, one.md5])).collect();
        now.insert(name.clone(), json!({"is": stamp, "from": kept}));
        if !found.is_empty() { out.insert(name, found); }
    }
    known.assets = now;
    out
}

/// Where a recorded source is in this checkout. The engine writes it from the asset's folder, or, for one
/// outside `Content`, from its own program's, which names the checkout that imported it: there the
/// same place in this checkout goes first.
fn place(root: &Path, engine: Option<&Path>, asset: &str, file: &str) -> Option<PathBuf> {
    let file = file.replace('\\', "/");
    let (folder, _) = asset.rsplit_once('/')?;
    let (mount, inside) = folder[1..].split_once('/').unwrap_or((&folder[1..], ""));
    let content = if mount == "Game" { root.join("Content") } else { root.join("Plugins").join(mount).join("Content") };
    let there = |path: PathBuf| Some(plain(&path)).filter(|path| path.is_file());
    if let Some(path) = there(content.join(inside).join(&file)) { return Some(path); }
    let named: Vec<&str> = file.split('/').filter(|part| !matches!(*part, "" | "." | "..")).collect();
    (0..named.len().saturating_sub(1)).find_map(|from| there(named[from..].iter().fold(root.to_path_buf(), |path, part| path.join(part))))
        .or_else(|| there(engine?.join("Engine/Binaries").join(super::unreal::host_platform()).join(&file)))
}

/// `path` without its `..`, which would be looked for in folders that may not exist.
fn plain(path: &Path) -> PathBuf {
    path.components().fold(PathBuf::new(), |mut out, part| { if part == Component::ParentDir { out.pop(); } else { out.push(part); } out })
}

/// Which assets here are another version than their source.
pub fn check(root: &Path, engine: Option<&Path>) -> Found {
    let mut known = Known::read(root);
    let records = records(root, &mut known);
    let found = compare(root, engine, &records, &mut known);
    known.write(root);
    found
}

fn compare(root: &Path, engine: Option<&Path>, records: &Records, known: &mut Known) -> Found {
    let mut found = Found::default();
    for (asset, sources) in records {
        for source in sources {
            let Some(file) = place(root, engine, asset, &source.file) else { found.absent += 1; continue };
            if source.at == 0 && source.md5.is_none() { found.untold += 1; continue; }
            found.compared += 1;
            let Ok(at) = std::fs::metadata(&file).map(|meta| seconds(&meta)) else { continue };
            // A checkout gives every file a new time, so the content decides where it is known.
            if at == source.at || source.md5.is_some() && known.digest(&file) == source.md5 { continue; }
            if at > source.at { found.newer.push(Differs { asset: asset.clone(), file }) } else { found.older.push(Differs { asset: asset.clone(), file }) }
        }
    }
    for list in [&mut found.newer, &mut found.older] { list.sort_by(|a, b| a.asset.cmp(&b.asset)); }
    found
}

fn list(root: &Path, all: &[Differs]) -> String {
    let said: Vec<String> = all.iter().take(5).map(|one| format!("{} ({})", one.asset, one.file.strip_prefix(root).unwrap_or(&one.file).display())).collect();
    format!("{}{}", said.join(", "), if all.len() > 5 { format!(" and {} more", all.len() - 5) } else { String::new() })
}

impl Found {
    /// What a run of the game has to be told; nothing when every asset is current.
    pub fn note(&self, root: &Path) -> Option<String> {
        (!self.newer.is_empty()).then(|| format!("changed after they were imported, so the game shows the old ones: {}", list(root, &self.newer)))
    }

    /// What somebody about to import has to be told.
    pub fn warning(&self, root: &Path) -> Option<String> {
        (!self.older.is_empty()).then(|| format!("the source here is older than the one the asset was made from, so importing it puts an old version back: {}", list(root, &self.older)))
    }
}

/// Why a file is not all there, if it can be told: it ends before what it says it holds.
pub fn half(path: &Path) -> Option<String> {
    let mut file = std::fs::File::open(path).ok()?;
    let length = file.metadata().ok()?.len();
    let cut = |what: &str| Some(format!("{} is not all there: {what}", path.display()));
    if length == 0 { return cut("it is empty"); }
    let mut start = [0; 32];
    let read = file.read(&mut start).ok()?;
    let start = &start[..read];
    let four = |at: usize| start.get(at..at + 4).map(|four| u64::from(u32::from_le_bytes(four.try_into().unwrap_or_default())));
    if start.starts_with(b"Kaydara FBX Binary") {
        // Each node says where the next one begins, and an empty one ends the file's list.
        let wide = four(23)? >= 7500;
        let mut at = 27;
        loop {
            let mut next = [0; 8];
            let size = if wide { 8 } else { 4 };
            if file.seek(SeekFrom::Start(at)).is_err() || file.read_exact(&mut next[..size]).is_err() { return cut("its list of nodes has no end"); }
            let next = u64::from_le_bytes(next);
            if next == 0 { return None; }
            if next > length || next <= at { return cut("a node ends after the file does"); }
            at = next;
        }
    }
    if start.starts_with(b"\x89PNG") {
        file.seek(SeekFrom::Start(length.saturating_sub(4096))).ok()?;
        let mut end = Vec::new();
        file.read_to_end(&mut end).ok()?;
        return if end.windows(4).any(|four| four == b"IEND") { None } else { cut("the picture has no end") };
    }
    if start.starts_with(b"glTF") && four(8)? > length { return cut("it says it is longer"); }
    // One written to a pipe does not know its length.
    if start.starts_with(b"RIFF") && four(4)? < 0xFFFF_FF00 && four(4)? + 8 > length + 1 { return cut("it says it is longer"); }
    None
}

fn importable(path: &Path) -> bool { path.extension().is_some_and(|ext| KINDS.iter().any(|kind| ext.eq_ignore_ascii_case(kind))) }

/// The files under `root` that Unreal would import and a program still writes, with who it is.
fn writers(root: &Path) -> Vec<(PathBuf, String)> {
    let mut out = Vec::new();
    for process in std::fs::read_dir("/proc").into_iter().flatten().flatten() {
        let Some(pid) = process.file_name().to_str().and_then(|name| name.parse::<u32>().ok()) else { continue };
        for open in std::fs::read_dir(process.path().join("fd")).into_iter().flatten().flatten() {
            let Ok(file) = std::fs::read_link(open.path()) else { continue };
            if !importable(&file) || !file.starts_with(root) { continue; }
            let how = std::fs::read_to_string(process.path().join("fdinfo").join(open.file_name())).unwrap_or_default();
            let flags = how.lines().find_map(|line| u32::from_str_radix(line.strip_prefix("flags:")?.trim(), 8).ok()).unwrap_or(0);
            if flags & 3 != 0 {
                let who = std::fs::read_to_string(process.path().join("comm")).unwrap_or_default();
                out.push((file, format!("{} (pid {pid})", who.trim())));
            }
        }
    }
    out
}

/// Waits until nobody writes a file Unreal would import.
fn settled(root: &Path, wait: Duration) -> Result<()> {
    let started = Instant::now();
    let real = root.canonicalize().unwrap_or_else(|_| root.to_path_buf());
    loop {
        let Some((file, who)) = writers(&real).into_iter().next() else { return Ok(()) };
        if started.elapsed() >= wait { bail!("{} is still being written by {who}, so nothing was imported: import it when that is done", file.display()); }
        std::thread::sleep(Duration::from_millis(100));
    }
}

/// Whether a script in the editor imports files.
pub fn imports(code: &str) -> bool {
    ["AssetImportTask", "import_asset", "reimport", "InterchangeManager"].iter().any(|word| code.contains(word))
}

/// The assets as they were before a script that imports.
pub struct Before { records: Records }

pub fn before(root: &Path) -> Result<Before> {
    settled(root, Duration::from_secs(20))?;
    let mut known = Known::read(root);
    let records = records(root, &mut known);
    known.write(root);
    Ok(Before { records })
}

impl Before {
    /// What the import did that nobody wanted: an older file over a newer one, or half a file.
    pub fn after(&self, root: &Path, engine: Option<&Path>) -> Vec<String> {
        let mut known = Known::read(root);
        let now = records(root, &mut known);
        known.write(root);
        let mut said = Vec::new();
        let mut back = Vec::new();
        for (asset, sources) in &now {
            let had = self.records.get(asset);
            if had == Some(sources) { continue; }
            for (n, source) in sources.iter().enumerate() {
                let file = place(root, engine, asset, &source.file);
                if let Some(why) = file.as_deref().and_then(half) { said.push(format!("{asset} was imported from half a file: {why}")); }
                if had.and_then(|had| had.get(n)).is_some_and(|had| had.at > source.at && had.md5 != source.md5) {
                    back.push(Differs { asset: asset.clone(), file: file.unwrap_or_else(|| source.file.clone().into()) });
                }
            }
        }
        back.sort_by(|a, b| a.asset.cmp(&b.asset));
        if !back.is_empty() { said.push(format!("made from an older file than before, so an old version is back: {}. git restores the asset; the newer source is in the checkout that made it", list(root, &back))); }
        said.truncate(10);
        said
    }
}

/// `relay unreal-sources`: which assets are not what their sources make; with files or folders, whether
/// they can be imported, for a project's own import script.
pub fn run(files: &[PathBuf]) -> Result<u8> {
    let (root, engine) = super::unreal::project_and_engine()?;
    let found = check(&root, engine.as_deref());
    if files.is_empty() {
        let untold = if found.untold > 0 { format!(", {} whose asset recorded neither time nor content", found.untold) } else { String::new() };
        println!("{} sources compared, {} not on this machine{untold}", found.compared, found.absent);
        for (what, list) in [("the game has the old one", &found.newer), ("the source here is older", &found.older)] {
            for one in list { println!("{what}: {} from {}", one.asset, one.file.display()); }
        }
        return Ok(0);
    }
    let asked: Vec<PathBuf> = files.iter().map(|file| file.canonicalize().map_err(|error| anyhow::anyhow!("{}: {error}", file.display()))).collect::<Result<_>>()?;
    settled(&root, Duration::from_secs(20))?;
    fn walk(path: &Path, out: &mut Vec<PathBuf>) {
        if path.is_file() { return out.push(path.to_path_buf()); }
        for entry in std::fs::read_dir(path).into_iter().flatten().flatten() { let path = entry.path(); if path.is_dir() || importable(&path) { walk(&path, out); } }
    }
    let mut all = Vec::new();
    for path in &asked { walk(path, &mut all); }
    let mut wrong: Vec<String> = all.iter().filter_map(|path| half(path)).collect();
    wrong.extend(found.older.iter().filter(|one| { let real = one.file.canonicalize().unwrap_or_default(); asked.iter().any(|path| real.starts_with(path)) })
        .map(|one| format!("{} is older than the file {} was made from: importing it puts an old version back", one.file.display(), one.asset)));
    for line in &wrong { eprintln!("{line}"); }
    Ok(u8::from(!wrong.is_empty()))
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A package as UE 5.9 writes the start of one: the summary, a list of names with the tag's in it, a
    /// picture, and the registry's data, with what the asset holds after it.
    pub fn asset(sources: &[(&str, i64, &str)], name_wide: bool) -> Vec<u8> {
        let said = Value::Array(sources.iter().map(|(file, at, md5)| json!({"RelativeFilename": file, "Timestamp": at.to_string(), "FileMD5": md5, "DisplayLabelName": ""})).collect()).to_string();
        let mut body = b"\x10\0\0\0AssetImportData\0\x12\x34\x56\x78".to_vec();
        body.extend(vec![7; 100_000]);
        if !sources.is_empty() {
            body.extend(TAG);
            if name_wide {
                let wide: Vec<u16> = said.encode_utf16().chain([0]).collect();
                body.extend((-(wide.len() as i32)).to_le_bytes());
                body.extend(wide.iter().flat_map(|unit| unit.to_le_bytes()));
            } else {
                body.extend((said.len() as i32 + 1).to_le_bytes());
                body.extend(said.bytes().chain([0]));
            }
        }
        let mut out: Vec<u8> = [0x9E2A_83C1_u32 as i32, -9, 864, 522, 1018, 0].iter().flat_map(|int| int.to_le_bytes()).collect();
        out.extend([9; 20]);
        out.extend((48 + body.len() as i32).to_le_bytes());
        out.extend(body);
        out.extend(b"what it holds");
        out
    }

    fn digest(text: &[u8]) -> String { use md5::Digest; md5::Md5::digest(text).iter().map(|byte| format!("{byte:02x}")).collect() }

    struct Game(tempfile::TempDir);

    impl Game {
        fn new() -> Game { let dir = tempfile::tempdir().unwrap(); std::fs::create_dir_all(dir.path().join("Content/Art")).unwrap(); Game(dir) }
        fn root(&self) -> &Path { self.0.path() }
        fn put(&self, file: &str, bytes: &[u8], at: u64) {
            let path = self.root().join(file);
            std::fs::create_dir_all(path.parent().unwrap()).unwrap();
            std::fs::write(&path, bytes).unwrap();
            std::fs::File::options().write(true).open(&path).unwrap().set_modified(UNIX_EPOCH + Duration::from_secs(at)).unwrap();
        }
    }

    fn names(list: &[Differs]) -> Vec<&str> { list.iter().map(|one| one.asset.as_str()).collect() }

    #[test]
    fn an_asset_is_older_or_newer_than_its_source_or_the_same() {
        let game = Game::new();
        let (was, is) = (digest(b"was"), digest(b"is"));
        for (name, text, at) in [("same", "was", 100), ("checked_out", "was", 900), ("edited", "is", 900), ("behind", "is", 50)] {
            game.put(&format!("Content/Art/{name}.png"), text.as_bytes(), at);
            game.put(&format!("Content/Art/{name}.uasset"), &asset(&[(&format!("{name}.png"), 100, &was)], name == "edited"), 1);
        }
        // Imported in another checkout: the engine names the file from its own program's folder.
        game.put("Saved/HomeFbx/SM_Door.fbx", b"is", 50);
        game.put("Content/Art/SM_Door.uasset", &asset(&[("../../../../../Games/other/Saved/HomeFbx/SM_Door.fbx", 100, &was)], false), 1);
        game.put("Content/Art/gone.uasset", &asset(&[("../../../../../x/nowhere.png", 100, &was)], false), 1);
        game.put("Content/Art/made_here.uasset", &asset(&[], false), 1);
        // A font face, as Unreal 5.9 imports one: the year 1 and no MD5.
        game.put("Content/Art/Font.ttf", b"font", 900);
        game.put("Content/Art/Font.uasset", &asset(&[("Font.ttf", -62_135_596_800, "")], false), 1);
        game.put("Content/Art/pointer.uasset", b"version https://git-lfs.github.com/spec/v1\noid sha256:0\nsize 1\n", 1);
        for _ in 0..2 {
            let found = check(game.root(), None);
            assert_eq!((names(&found.newer), names(&found.older)), (vec!["/Game/Art/edited"], vec!["/Game/Art/SM_Door", "/Game/Art/behind"]));
            assert_eq!((found.compared, found.absent, found.untold), (5, 1, 1));
            assert!(found.note(game.root()).unwrap().ends_with("/Game/Art/edited (Content/Art/edited.png)"));
            assert!(known_at(game.root()).is_file());
        }
        // Imported again: the same look finds it current.
        game.put("Content/Art/edited.uasset", &asset(&[("edited.png", 900, &is)], false), 2);
        assert!(check(game.root(), None).note(game.root()).is_none());
    }

    #[test]
    fn an_import_that_went_back_or_read_half_a_file_is_told() {
        let game = Game::new();
        game.put("Content/Art/a.uasset", &asset(&[("a.png", 500, &digest(b"new"))], false), 1);
        game.put("Content/Art/b.uasset", &asset(&[("b.png", 500, &digest(b"b"))], false), 1);
        let before = before(game.root()).unwrap();
        assert!(before.after(game.root(), None).is_empty());
        game.put("Content/Art/a.png", b"old", 100);
        game.put("Content/Art/a.uasset", &asset(&[("a.png", 100, &digest(b"old"))], false), 2);
        game.put("Content/Art/b.png", b"\x89PNG and no end", 600);
        game.put("Content/Art/b.uasset", &asset(&[("b.png", 600, &digest(b"\x89PNG and no end"))], false), 2);
        let said = before.after(game.root(), None).join("\n");
        assert!(said.contains("/Game/Art/a (Content/Art/a.png)") && said.contains("/Game/Art/b was imported from half a file"), "{said}");
    }

    #[test]
    fn a_file_that_ends_too_soon_is_known() {
        let dir = tempfile::tempdir().unwrap();
        let half = |name: &str, bytes: &[u8]| { let path = dir.path().join(name); std::fs::write(&path, bytes).unwrap(); half(&path).is_some() };
        // Two nodes and the empty one that ends the list, as version 7400 has them.
        let mut fbx = b"Kaydara FBX Binary  \0\x1a\0".to_vec();
        fbx.extend(7400_u32.to_le_bytes());
        for end in [47_u32, 67, 0] { fbx.extend(end.to_le_bytes()); fbx.extend([0; 16]); }
        assert!(!half("a.fbx", &fbx) && half("a.fbx", &fbx[..60]) && half("a.fbx", &fbx[..67]));
        assert!(!half("a.png", b"\x89PNG....IEND\xae\x42\x60\x82") && half("a.png", b"\x89PNG...."));
        assert!(!half("a.wav", b"RIFF\x04\0\0\0WAVE") && half("a.wav", b"RIFF\x40\0\0\0WAVE") && !half("a.wav", b"RIFF\xff\xff\xff\xffWAVE"));
        assert!(half("a.glb", b"glTF\x02\0\0\0\x40\0\0\0") && half("a.tga", b"") && !half("a.tga", b"x"));
    }

    #[test]
    fn a_file_somebody_writes_is_waited_for() {
        let game = Game::new();
        let path = game.root().join("Content/Art/a.fbx");
        let open = std::fs::File::create(&path).unwrap();
        let why = settled(game.root(), Duration::from_millis(50)).unwrap_err().to_string();
        assert!(why.contains("still being written") && why.contains(&std::process::id().to_string()), "{why}");
        drop(open);
        let _reader = std::fs::File::open(&path).unwrap();
        settled(game.root(), Duration::ZERO).unwrap();
        assert!(imports("t = unreal.AssetImportTask()") && !imports("print(1)"));
    }

    /// `RELAY_UE_ASSETS=2828 cargo test -p relay-cli --release unreal_sources -- --ignored --nocapture`
    #[test]
    #[ignore]
    fn how_long_a_look_takes() {
        let count: usize = std::env::var("RELAY_UE_ASSETS").ok().and_then(|n| n.parse().ok()).unwrap_or(2828);
        let game = Game::new();
        for n in 0..count {
            let source = vec![n as u8; 200_000];
            game.put(&format!("Content/Art/{n}.png"), &source, 100 + (n % 10 == 0) as u64);
            game.put(&format!("Content/Art/{n}.uasset"), &asset(&[(&format!("{n}.png"), 100, &digest(&source))], false), 1);
        }
        for what in ["first look", "again", "again"] {
            let started = Instant::now();
            let found = check(game.root(), None);
            println!("{what}: {:.1} ms, {} compared", started.elapsed().as_secs_f64() * 1000.0, found.compared);
            assert_eq!((found.newer.len(), found.compared), (0, count));
        }
        let started = Instant::now();
        settled(game.root(), Duration::ZERO).unwrap();
        println!("who writes: {:.1} ms", started.elapsed().as_secs_f64() * 1000.0);
    }
}

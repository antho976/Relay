//! A test program as it was built: which of its code came from which line of the project's source,
//! the lines of functions the compiler folded into others among them.
//!
//! Read from what every debug build carries already: the symbol table and the line numbers a
//! backtrace uses. Nothing is built a second time.

use gimli::{AttributeValue, EndianSlice, LittleEndian};
use std::collections::{BTreeMap, HashMap};
use std::path::Path;

/// The start of a piece of code made from one line, with a stop put there.
#[derive(Debug, Clone, Copy)]
pub struct Stop {
    /// Before the program is put anywhere in memory.
    pub at: u64,
    /// What stood there.
    pub byte: u8,
    /// Its lines in [`Program::told`]: nearly always one.
    lines: (u32, u32),
    /// The next stop of the same line in the same function, round to the first.
    pub next: u32,
}

pub struct Program {
    pub entry: u64,
    /// The project's files, from its root.
    pub files: Vec<String>,
    /// Every line that has code: the file by its place in `files`, the line from 1.
    pub lines: Vec<(u32, u32)>,
    told: Vec<u32>,
    stops: Vec<Stop>,
    /// The memory pages that code is in, with every stop put in.
    pages: Vec<(u64, Vec<u8>)>,
}

pub const PAGE: u64 = 4096;
/// x86's one-byte breakpoint.
const STOP: u8 = 0xCC;

struct Elf<'a> {
    bytes: &'a [u8],
    entry: u64,
    /// Name, address, offset in the file, size.
    sections: Vec<(&'a str, u64, usize, usize)>,
}

fn number(bytes: &[u8], at: usize, long: usize) -> Option<u64> {
    bytes.get(at..at + long).map(|bytes| bytes.iter().rev().fold(0, |value, byte| value << 8 | u64::from(*byte)))
}

impl<'a> Elf<'a> {
    fn read(bytes: &'a [u8]) -> Option<Self> {
        // 64 bits, little-endian, for x86-64.
        if bytes.get(..6)? != b"\x7fELF\x02\x01" || number(bytes, 18, 2)? != 62 { return None; }
        let (table, size, count, names) = (number(bytes, 40, 8)? as usize, number(bytes, 58, 2)? as usize, number(bytes, 60, 2)? as usize, number(bytes, 62, 2)? as usize);
        let header = |n: usize| -> Option<(usize, u64, usize, usize)> {
            let at = table + n * size;
            // Nothing in the file for a section that is only room in memory.
            let kind = number(bytes, at + 4, 4)?;
            Some((number(bytes, at, 4)? as usize, number(bytes, at + 16, 8)?, number(bytes, at + 24, 8)? as usize, if kind == 8 { 0 } else { number(bytes, at + 32, 8)? as usize }))
        };
        let (_, _, text, _) = header(names)?;
        let sections = (0..count).filter_map(|n| {
            let (name, address, offset, size) = header(n)?;
            let name = &bytes[text + name..];
            let name = std::str::from_utf8(&name[..memchr::memchr(0, name)?]).ok()?;
            Some((name, address, offset, size))
        }).collect();
        Some(Self { bytes, entry: number(bytes, 24, 8)?, sections })
    }

    fn section(&self, name: &str) -> &'a [u8] {
        self.sections.iter().find(|(own, ..)| *own == name).and_then(|(_, _, offset, size)| self.bytes.get(*offset..offset + size)).unwrap_or(&[])
    }

    /// Every function: where it starts and how long it is, in that order.
    fn functions(&self) -> Vec<(u64, u64)> {
        let mut out: Vec<(u64, u64)> = self.section(".symtab").as_chunks::<24>().0.iter().filter_map(|symbol| {
            let (kind, place, at, size) = (symbol[4] & 15, number(symbol, 6, 2)?, number(symbol, 8, 8)?, number(symbol, 16, 8)?);
            (kind == 2 && place != 0 && size > 0).then_some((at, size))
        }).collect();
        out.sort_unstable();
        // Two names for one function.
        out.dedup_by_key(|(at, _)| *at);
        out
    }
}

impl Program {
    /// `None` for a program this cannot read: another machine's, or one with no line numbers.
    pub fn read(path: &Path, root: &Path) -> Option<Self> {
        let bytes = std::fs::read(path).ok()?;
        let elf = Elf::read(&bytes)?;
        let functions = elf.functions();
        let (_, address, offset, size) = *elf.sections.iter().find(|(name, ..)| *name == ".text")?;
        let mut files: Vec<String> = Vec::new();
        let mut places: Vec<(u64, u32, u32)> = Vec::new();
        project_lines(&elf, root, &mut files, |at, file, line| if at >= address && at < address + size as u64 { places.push((at, file, line)); })?;
        places.sort_unstable();
        places.dedup();
        if places.is_empty() { return None; }

        let mut lines: Vec<(u32, u32)> = places.iter().map(|(_, file, line)| (*file, *line)).collect();
        lines.sort_unstable();
        lines.dedup();
        let mut out = Self { entry: elf.entry, files, lines, told: Vec::with_capacity(places.len()), stops: Vec::new(), pages: Vec::new() };
        // The first and the last stop so far of a line in a function.
        let mut same: HashMap<(usize, u32), (u32, u32)> = HashMap::new();
        let mut left = places.as_slice();
        while let Some((at, ..)) = left.first().copied() {
            let here = left.partition_point(|(other, ..)| *other == at);
            let from = out.told.len() as u32;
            for (_, file, line) in &left[..here] { out.told.push(out.lines.binary_search(&(*file, *line)).ok()? as u32); }
            left = &left[here..];
            let n = out.stops.len() as u32;
            let mut next = n;
            if here == 1 {
                let function = functions.partition_point(|(start, _)| *start <= at);
                match same.entry((function, out.told[from as usize])) {
                    std::collections::hash_map::Entry::Vacant(entry) => { entry.insert((n, n)); }
                    std::collections::hash_map::Entry::Occupied(mut entry) => {
                        let (first, last) = entry.get_mut();
                        next = *first;
                        out.stops[*last as usize].next = n;
                        *last = n;
                    }
                }
            }
            let place = (at - address) as usize + offset;
            out.stops.push(Stop { at, byte: *bytes.get(place)?, lines: (from, out.told.len() as u32), next });
            let page = at / PAGE * PAGE;
            if out.pages.last().is_none_or(|(last, bytes)| last + bytes.len() as u64 <= page) {
                // `.text` stands in the file as it does in memory, whole pages of it.
                let from = place - (at - page) as usize;
                let to = (from + PAGE as usize).min(bytes.len());
                match out.pages.last_mut().filter(|(last, bytes)| last + bytes.len() as u64 == page) {
                    Some((_, run)) => run.extend(&bytes[from..to]),
                    None => out.pages.push((page, bytes[from..to].to_vec())),
                }
            }
            let (start, run) = out.pages.last_mut()?;
            run[(at - *start) as usize] = STOP;
        }
        Some(out)
    }

    pub fn pages(&self) -> &[(u64, Vec<u8>)] { &self.pages }

    /// The stop put at `at`, by its number.
    pub fn stop(&self, at: u64) -> Option<u32> { self.stops.binary_search_by_key(&at, |stop| stop.at).ok().map(|n| n as u32) }

    pub fn told(&self, stop: u32) -> Stop { self.stops[stop as usize] }

    /// The lines a stop stands for, by their places in `lines`.
    pub fn lines_of(&self, stop: Stop) -> &[u32] { &self.told[stop.lines.0 as usize..stop.lines.1 as usize] }
}

/// Every address whose code came from one of the project's own files, with the file and the line.
fn project_lines(elf: &Elf, root: &Path, files: &mut Vec<String>, mut tell: impl FnMut(u64, u32, u32)) -> Option<()> {
    let slice = |name: &str| EndianSlice::new(elf.section(name), LittleEndian);
    let dwarf = gimli::Dwarf::load(|id| Ok::<_, gimli::Error>(slice(id.name()))).ok()?;
    let mut units = dwarf.units();
    let mut known: BTreeMap<String, u32> = BTreeMap::new();
    while let Ok(Some(header)) = units.next() {
        let Ok(unit) = dwarf.unit(header) else { continue };
        let Some(program) = unit.line_program.clone() else { continue };
        let header = program.header();
        let text = |value: AttributeValue<_>| dwarf.attr_string(&unit, value).ok().map(|text| text.to_string_lossy().into_owned());
        let built_in = unit.comp_dir.map(|dir| dir.to_string_lossy().into_owned()).unwrap_or_default();
        // The project's own files of this unit, by the unit's number for them.
        let mut own: Vec<Option<u32>> = Vec::new();
        let count = header.file_names().len() as u64 + 1;
        for n in 0..=count {
            let place = header.file(n).and_then(|file| {
                let name = text(file.path_name())?;
                let folder = file.directory(header).and_then(text).unwrap_or_default();
                let path = Path::new(&built_in).join(folder).join(name);
                let path = plain(&path);
                let path = path.strip_prefix(root).ok()?.to_str()?.to_owned();
                // `src/lib.rs/@/5gx1k…` is rustc's name for a piece of a crate, not a file.
                (path.ends_with(".rs") && !path.starts_with("target/") && !path.contains("/@/")).then_some(path)
            });
            own.push(place.map(|path| *known.entry(path.clone()).or_insert_with(|| { files.push(path); files.len() as u32 - 1 })));
        }
        if own.iter().all(Option::is_none) { continue; }
        let mut rows = program.rows();
        // A row holds from its address to the next one's.
        while let Ok(Some((_, row))) = rows.next_row() {
            if row.end_sequence() { continue; }
            let (Some(line), Some(Some(file))) = (row.line(), own.get(row.file_index() as usize)) else { continue };
            tell(row.address(), *file, line.get() as u32);
        }
    }
    Some(())
}

/// `a/./b/../c` as `a/c`, asking the disk nothing.
fn plain(path: &Path) -> std::path::PathBuf {
    let mut out = std::path::PathBuf::new();
    for part in path.components() {
        match part {
            std::path::Component::CurDir => {}
            std::path::Component::ParentDir => { out.pop(); }
            part => out.push(part),
        }
    }
    out
}

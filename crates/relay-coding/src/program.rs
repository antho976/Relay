//! A test program as it was built: where each of its functions starts, and which lines of the
//! project's source each holds, those of functions the compiler folded into it among them.
//!
//! Read from what every debug build carries already: the symbol table and the line numbers a
//! backtrace uses. Nothing is built a second time.

use gimli::{AttributeValue, EndianSlice, LittleEndian};
use std::collections::BTreeMap;
use std::path::Path;

/// One function's code, and the source lines it was made from.
#[derive(Debug, Clone, PartialEq)]
pub struct Function {
    /// Where it starts, before the program is put anywhere in memory.
    pub at: u64,
    /// `(file, line)`, from 1 as a compiler counts; the file by its place in [`Program::files`].
    pub lines: Vec<(u32, u32)>,
    /// The place it starts at in the source, where that is the project's own: a function folded
    /// into every caller starts nowhere.
    pub from: Option<(u32, u32)>,
}

pub struct Program {
    pub entry: u64,
    /// The project's files, from its root.
    pub files: Vec<String>,
    pub functions: Vec<Function>,
    /// The memory pages those functions start in, with a stop put at each start.
    pages: Vec<(u64, Vec<u8>)>,
    /// What stood at each start.
    first: BTreeMap<u64, (u32, u8)>,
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
        let mut out: Vec<(u64, u64)> = self.section(".symtab").chunks_exact(24).filter_map(|symbol| {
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
        let starts = elf.functions();
        let mut files: Vec<String> = Vec::new();
        // By function: its lines.
        let mut lines: BTreeMap<usize, Vec<(u32, u32)>> = BTreeMap::new();
        let mut from: BTreeMap<usize, (u32, u32)> = BTreeMap::new();
        project_lines(&elf, root, &mut files, |at, file, line| {
            let n = starts.partition_point(|(start, _)| *start <= at);
            if n == 0 || at >= starts[n - 1].0 + starts[n - 1].1 { return; }
            lines.entry(n - 1).or_default().push((file, line));
            if at == starts[n - 1].0 { from.entry(n - 1).or_insert((file, line)); }
        })?;
        let functions: Vec<Function> = lines.into_iter().map(|(n, mut lines)| {
            lines.sort_unstable();
            lines.dedup();
            Function { at: starts[n].0, lines, from: from.get(&n).copied() }
        }).collect();
        if functions.is_empty() { return None; }

        let (_, address, offset, size) = *elf.sections.iter().find(|(name, ..)| *name == ".text")?;
        let mut pages: Vec<(u64, Vec<u8>)> = Vec::new();
        let mut first = BTreeMap::new();
        for (n, function) in functions.iter().enumerate() {
            let at = function.at.checked_sub(address).filter(|at| (*at as usize) < size)? as usize + offset;
            first.insert(function.at, (n as u32, bytes[at]));
            let page = function.at / PAGE * PAGE;
            if pages.last().is_none_or(|(last, bytes)| last + bytes.len() as u64 <= page) {
                // `.text` stands in the file as it does in memory, whole pages of it.
                let from = (at as u64 - (function.at - page)) as usize;
                let to = (from + PAGE as usize).min(bytes.len());
                match pages.last_mut().filter(|(last, bytes)| last + bytes.len() as u64 == page) {
                    Some((_, run)) => run.extend(&bytes[from..to]),
                    None => pages.push((page, bytes[from..to].to_vec())),
                }
            }
            let (start, run) = pages.last_mut()?;
            run[(function.at - *start) as usize] = STOP;
        }
        Some(Self { entry: elf.entry, files, functions, pages, first })
    }

    pub fn pages(&self) -> &[(u64, Vec<u8>)] { &self.pages }

    /// The function that starts at `at`, and the byte its stop took the place of.
    pub fn starts(&self, at: u64) -> Option<(u32, u8)> { self.first.get(&at).copied() }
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

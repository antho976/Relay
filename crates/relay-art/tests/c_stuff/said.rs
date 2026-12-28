//! What a recipe holds, handed to the C as its own types: read from what `{:?}` prints of the Rust's, by the C's own tables
//! (c/recipe/recipe.h, `Way`). Whatever of it is still LATER in C is passed over.
use super::{CMem, L};
use std::ffi::{c_char, c_void, CStr};

#[repr(C)] #[derive(Clone, Copy)] pub struct Text { pub p: *const c_char, pub n: usize }
pub fn t(s: &str) -> Text { Text { p: s.as_ptr().cast(), n: s.len() } }
impl Text { pub fn get<'a>(self) -> &'a str { if self.n == 0 { "" } else { std::str::from_utf8(unsafe { std::slice::from_raw_parts(self.p.cast(), self.n) }).expect("good UTF-8 from C") } } }
type WayOf = Option<extern "C" fn() -> *const Way>;
#[repr(C)] pub struct Part { name: *const c_char, at: usize, of: WayOf, how: u32 }
#[repr(C)] pub struct Way { name: *const c_char, is: u32, how: u32, pub size: usize, n: usize, v: usize, parts: *const Part, of: WayOf }
#[repr(C)] struct Json { kind: u8, log: u8, n: usize, p: *const c_void }      // c: Json
#[repr(C)] struct Pair { key: *const c_char, len: usize, is: Json }      // c: JsonPair
#[allow(improper_ctypes)]
extern "C" {
    fn mem_grow(m: *mut CMem, old: *mut c_void, cap: *mut usize, want: usize, size: usize) -> *mut c_void;
    fn call_json_text(m: *mut CMem, way: *const Way, of: *const c_void) -> Text;
    fn recipe_debug(m: *mut CMem, way: *const Way, of: *const c_void) -> Text;
}
pub fn json<T>(m: &mut CMem, way: *const Way, of: *const T) -> String { unsafe { call_json_text(m, way, of.cast()) }.get().to_string() }
pub fn debug<T>(m: &mut CMem, way: *const Way, of: *const T) -> String { unsafe { recipe_debug(m, way, of.cast()) }.get().to_string() }

fn name(p: *const c_char) -> &'static str { unsafe { CStr::from_ptr(p) }.to_str().unwrap().trim_end_matches('_') }
fn room(m: &mut CMem, n: usize) -> *mut u8 { let mut cap = 0; unsafe { mem_grow(m, std::ptr::null_mut(), &mut cap, n.div_ceil(16).max(1), 16) }.cast() }

struct Read<'a> { s: &'a [u8], at: usize, m: &'a mut CMem }
/// The C's own of what the Rust printed.
pub fn into_c(m: &mut CMem, way: *const Way, printed: &str) -> *mut c_void {
    let to = room(m, unsafe { (*way).size });
    let mut r = Read { s: printed.as_bytes(), at: 0, m };
    unsafe { r.walk(&*way, to) };
    assert_eq!(r.at, printed.len(), "all of it is read");
    to.cast()
}
pub fn of<T: std::fmt::Debug>(m: &mut CMem, way: *const Way, x: &T) -> *mut c_void { into_c(m, way, &format!("{x:?}")) }

impl Read<'_> {
    fn is(&mut self, w: &str) -> bool { let yes = self.s[self.at..].starts_with(w.as_bytes()); if yes { self.at += w.len() } yes }
    fn want(&mut self, w: &str) { assert!(self.is(w), "{w:?} at {:?}", String::from_utf8_lossy(&self.s[self.at.saturating_sub(60)..(self.at + 60).min(self.s.len())])) }
    fn word(&mut self) -> String { let from = self.at; while self.at < self.s.len() && (self.s[self.at].is_ascii_alphanumeric() || b"_.+-".contains(&self.s[self.at])) { self.at += 1 } String::from_utf8_lossy(&self.s[from..self.at]).into() }
    fn text(&mut self) -> String {
        self.want("\"");
        let mut out = Vec::new();
        loop {
            let c = self.s[self.at];
            self.at += 1;
            match c {
                b'"' => return String::from_utf8(out).unwrap(),
                b'\\' => {
                    let e = self.s[self.at];
                    self.at += 1;
                    match e {
                        b'n' => out.push(b'\n'), b'r' => out.push(b'\r'), b't' => out.push(b'\t'), b'0' => out.push(0),
                        b'u' => { self.want("{"); let w = self.word(); self.want("}"); out.extend(char::from_u32(u32::from_str_radix(&w, 16).unwrap()).unwrap().to_string().bytes()) }
                        e => out.push(e),
                    }
                }
                c => out.push(c),
            }
        }
    }
    fn kept(&mut self, s: &str) -> *const c_char { let p = room(self.m, s.len()); unsafe { std::ptr::copy_nonoverlapping(s.as_ptr(), p, s.len()) }; p.cast() }
    /// Over a thing whose C is LATER.
    fn pass(&mut self) {
        let mut deep = 0;
        while self.at < self.s.len() {
            match self.s[self.at] {
                b'"' => { self.text(); continue }
                b'(' | b'[' | b'{' => deep += 1,
                b')' | b']' | b'}' if deep == 0 => return,
                b')' | b']' | b'}' => deep -= 1,
                b',' if deep == 0 => return,
                b' ' if deep == 0 && self.s[self.at + 1] == b'}' => return,
                _ => {}
            }
            self.at += 1;
        }
    }
    unsafe fn json(&mut self, to: *mut Json) {
        let j = &mut *to;
        if self.is("Null") { return }
        if self.is("Bool(") { j.kind = if self.is("true") { 2 } else { self.want("false"); 1 }; self.want(")"); return }
        if self.is("Number(") { let w = self.word(); self.want(")"); *j = Json { kind: 3, log: 0, n: w.len(), p: self.kept(&w).cast() }; return }
        if self.is("String(") { let w = self.text(); self.want(")"); *j = Json { kind: 4, log: 0, n: w.len(), p: self.kept(&w).cast() }; return }
        if self.is("Array [") {
            let mut all = Vec::new();
            while !self.is("]") { if !all.is_empty() { self.want(", ") } let mut x = Json { kind: 0, log: 0, n: 0, p: std::ptr::null() }; self.json(&mut x); all.push(x) }
            let p = room(self.m, all.len() * size_of::<Json>()).cast::<Json>();
            std::ptr::copy_nonoverlapping(all.as_ptr(), p, all.len());
            *j = Json { kind: 5, log: 0, n: all.len(), p: p.cast() };
            return;
        }
        self.want("Object ");
        self.pairs(to)
    }
    unsafe fn pairs(&mut self, to: *mut Json) {
        self.want("{");
        let mut all = Vec::new();
        while !self.is("}") {
            if !all.is_empty() { self.want(", ") }
            let k = self.text();
            self.want(": ");
            let mut x = Pair { key: self.kept(&k), len: k.len(), is: Json { kind: 0, log: 0, n: 0, p: std::ptr::null() } };
            self.json(&mut x.is);
            all.push(x);
        }
        let p = room(self.m, all.len() * size_of::<Pair>()).cast::<Pair>();
        std::ptr::copy_nonoverlapping(all.as_ptr(), p, all.len());
        *to = Json { kind: 6, log: 0, n: all.len(), p: p.cast() };
    }
    unsafe fn list(&mut self, each: &Way, to: *mut u8, end: &str, mut one: impl FnMut(&mut Self, *mut u8)) {
        let mut all: Vec<*mut u8> = Vec::new();
        while !self.is(end) { if !all.is_empty() { self.want(", ") } let p = room(self.m, each.size); one(self, p); all.push(p) }
        let p = room(self.m, all.len() * each.size);
        for (i, x) in all.iter().enumerate() { std::ptr::copy_nonoverlapping(*x, p.add(i * each.size), each.size) }
        to.cast::<L<u8>>().write(L { p, n: all.len(), cap: all.len() });
    }
    unsafe fn walk(&mut self, w: &Way, to: *mut u8) {
        let parts = if w.parts.is_null() { &[][..] } else { std::slice::from_raw_parts(w.parts, w.n) };
        let inner = || &*(w.of.expect("what it is of"))();
        match w.is {
            0 => { let x = self.word(); to.cast::<f64>().write(x.parse().unwrap_or_else(|_| panic!("{x:?}"))) }
            1 => { let x = self.word(); to.cast::<f32>().write(x.parse().unwrap()) }
            2 | 3 => { let x: i128 = self.word().parse().unwrap(); std::ptr::copy_nonoverlapping(x.to_le_bytes().as_ptr(), to, w.size) }
            4 => { let x = self.word(); to.write((x == "true") as u8) }
            5 => { let x = self.text(); let p = self.kept(&x); to.cast::<Text>().write(Text { p, n: x.len() }) }
            6 => self.json(to.cast()),
            7 => self.pairs(to.cast()),
            8 => { self.want("Xf(["); for i in 0..3 { self.want(if i == 0 { "[" } else { ", [" }); for k in 0..4 { if k > 0 { self.want(", ") } let x = self.word(); to.cast::<f64>().add(i * 4 + k).write(x.parse().unwrap()) } self.want("]") } self.want("])") }
            9 | 10 => {
                self.want(name(w.name));
                if parts.is_empty() { return }
                self.want(if w.is == 9 { " { " } else { "{ " });
                for (i, p) in parts.iter().enumerate() { if i > 0 { self.want(", ") } self.want(name(p.name)); self.want(": "); self.walk(&*(p.of.unwrap())(), to.add(p.at)) }
                self.want(" }")
            }
            11..=13 => { self.want(name(w.name)); self.want("("); for (i, p) in parts.iter().enumerate() { if i > 0 { self.want(", ") } self.walk(&*(p.of.unwrap())(), to.add(p.at)) } self.want(")") }
            14 | 15 => {
                let x = self.word();
                let k = parts.iter().position(|p| name(p.name) == x).unwrap_or_else(|| panic!("{x:?} of {}", name(w.name)));
                to.cast::<u32>().write(k as u32);
                let p = &parts[k];
                let Some(of) = p.of.filter(|_| w.is == 14) else { return };
                let of = &*of();
                match of.is { 10 => { self.want(" "); self.walk(of, to.add(p.at)) } 12 => self.walk(of, to.add(p.at)), _ => { self.want("("); self.walk(of, to.add(p.at)); self.want(")") } }
            }
            16 => { self.want("["); let of = inner(); self.list(of, to, "]", |s, p| s.walk(of, p)) }
            17 => { self.want("["); let of = inner(); for i in 0..w.n { if i > 0 { self.want(", ") } self.walk(of, to.add(i * of.size)) } self.want("]") }
            18 => { let of = inner(); let p = room(self.m, of.size); self.walk(of, p); to.cast::<*mut u8>().write(p) }
            19 => if !self.is("None") { self.want("Some("); let of = inner(); let p = room(self.m, of.size); self.walk(of, p); to.cast::<*mut u8>().write(p); self.want(")") },
            20 => if !self.is("None") { self.want("Some("); to.write(1); self.walk(inner(), to.add(w.v)); self.want(")") },
            21 => { self.want("{"); let of = inner(); let two = std::slice::from_raw_parts(of.parts, 2); self.list(of, to, "}", |s, p| { s.walk(&*(two[0].of.unwrap())(), p.add(two[0].at)); s.want(": "); s.walk(&*(two[1].of.unwrap())(), p.add(two[1].at)) }) }
            // What is to come, a skin's marks and a beast: told by the Rust in words that cannot be read again.
            22 | 24 => self.pass(),
            // Known by its key alone: whose marks they are the C asks for.
            23 => {
                let from = self.at;
                if self.is("Marks { key: [") { for i in 0..32 { if i > 0 { self.want(", ") } let x = self.word(); to.add(i).write(x.parse().unwrap()) } }
                self.at = from;
                self.pass()
            }
            other => panic!("a way of kind {other}"),
        }
    }
}

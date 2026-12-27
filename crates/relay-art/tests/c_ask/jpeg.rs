//! JPEG files as ImageMagick writes them, of every kind and size, read by `c/ask/jpeg.c` and by the Rust: the same pixels.
use crate::c::*;
use crate::parts::*;
use relay_art::render::material::Picture as Theirs;
use std::ffi::{CStr, c_char};

unsafe extern "C" { fn look_picture(m: *mut Mem, file: *const u8, n: usize, out: *mut Picture, why: *mut *const c_char) -> bool; }
fn read(b: &[u8]) -> Result<(usize, usize, Vec<u8>), String> {
    let mut m = Mem::new();
    let (mut p, mut why): (Picture, *const c_char) = unsafe { (std::mem::zeroed(), std::ptr::null()) };
    if !unsafe { look_picture(&mut *m, b.as_ptr(), b.len(), &mut p, &mut why) } { return Err(unsafe { CStr::from_ptr(why) }.to_str().unwrap().into()) }
    Ok((p.wide, p.high, unsafe { std::slice::from_raw_parts(p.px.cast::<u8>(), p.wide * p.high * 4) }.to_vec()))
}
fn room(of: &str) -> std::path::PathBuf {
    let d = std::env::temp_dir().join(format!("art-jpeg-{of}-{}", std::process::id()));
    std::fs::create_dir(&d).unwrap();
    d
}
fn made(r: &mut Luck, d: &std::path::Path, w: usize, h: usize, words: &[&str]) -> Vec<u8> {
    let at = d.join("a.jpg");
    let base: Vec<u8> = (0..w * h).flat_map(|i| { let (x, y) = ((i % w) as f32 / w as f32, (i / w) as f32 / h as f32); let n = r.of(40) as f32; [(x * 255. + n) as u8, (y * 200. + n) as u8, if (i / 7) % 5 == 0 { 250 } else { (n * 6.) as u8 }] }).collect();
    let raw = d.join("a.ppm");
    std::fs::write(&raw, [format!("P6\n{w} {h}\n255\n").into_bytes(), base].concat()).unwrap();
    let end = std::process::Command::new("magick").arg(&raw).args(words).arg(&at).status().expect("magick makes the files");
    assert!(end.success());
    std::fs::read(&at).unwrap()
}
const KINDS: &[&[&str]] = &[&["-sampling-factor", "1x1"], &["-sampling-factor", "2x1"], &["-sampling-factor", "1x2"], &["-sampling-factor", "2x2"], &["-sampling-factor", "4x1"], &["-sampling-factor", "4x2"], &["-sampling-factor", "2x4"], &["-colorspace", "Gray"], &["-colorspace", "Gray", "-sampling-factor", "2x2"],
    &["-colorspace", "CMYK"], &["-colorspace", "CMYK", "-sampling-factor", "2x2"], &["-colorspace", "RGB"], &["-sampling-factor", "2x2,1x2,1x1"], &["-sampling-factor", "2x2,2x1,2x1"], &["-sampling-factor", "1x1,2x2,2x2"], &["-sampling-factor", "1x3"]];
pub fn sound() {
    let (mut r, d, mut same, mut refused, mut px, mut unlike) = (Luck(5), room("sound"), 0, Vec::<String>::new(), 0, Vec::new());
    for (k, kind) in KINDS.iter().enumerate() {
        for i in 0..14 {
            let (w, h) = match i { 0 => (1, 1), 1 => (2, 3), 2 => (3, 2), 3 => (5, 17), 4 => (16, 16), 5 => (33, 31), _ => (1 + r.of(130), 1 + r.of(130)) };
            let q = ["3", "40", "75", "92", "100"][r.of(5)];
            let mut words = kind.to_vec();
            words.extend(["-quality", q]);
            if i % 2 == 1 { words.extend(["-interlace", "JPEG"]) }
            let every = format!("jpeg:restart-interval={}", 1 + r.of(9));
            if i % 5 == 4 { words.extend(["-define", every.as_str()]) }
            if i % 7 == 6 { words.extend(["-define", "jpeg:optimize-coding=false"]) }
            let b = made(&mut r, &d, w, h, &words);
            let (a, c) = (Theirs::read(&b), read(&b));
            match (a, c) {
                (Ok(a), Ok(c)) => { if (a.wide, a.high) == (c.0, c.1) && a.rgba == c.2 { same += 1; px += w * h } else { unlike.push(format!("kind {k} {words:?} {w}x{h}: {:?}", a.rgba.iter().zip(&c.2).position(|(a, b)| a != b).map(|i| (i / 4 % w, i / 4 / w, i % 4, a.rgba[i], c.2[i])))) } }
                (Err(a), Err(c)) => { refused.push(if a == c { "alike".into() } else { format!("{a} / {c}") }) }
                (a, c) => unlike.push(format!("kind {k} {words:?} {w}x{h}: {:?} / {:?}", a.err(), c.err())),
            }
        }
    }
    // One whose components are called R, G and B, and that no JFIF calls YCbCr.
    let mut b = made(&mut r, &d, 9, 9, &["-sampling-factor", "1x1", "-quality", "90"]);
    b.drain(2..20);
    let f = b.windows(2).position(|w| w == [0xff, 0xc0]).unwrap();
    let s = b.windows(2).position(|w| w == [0xff, 0xda]).unwrap();
    for (i, id) in b"RGB".iter().enumerate() { b[f + 10 + 3 * i] = *id; b[s + 5 + 2 * i] = *id }
    assert_eq!(Theirs::read(&b).err().unwrap(), read(&b).unwrap_err());
    std::fs::remove_dir_all(&d).unwrap();
    refused.sort();
    refused.dedup();
    println!("jpeg: {same} alike to the last bit, {px} pixels, refused {refused:?}, {} unlike\n{}", unlike.len(), unlike.join("\n"));
    assert!(same > 150 && unlike.is_empty());
}
/// Spoilt ones: read or refused, never more than that. The Rust mends what it can of a file that is not whole, the C refuses it.
pub fn spoilt() {
    let (mut r, d, mut both, mut other, mut ours, mut theirs, mut none) = (Luck(77), room("spoilt"), 0, 0, 0, 0, 0);
    for i in 0..40 {
        let mut words = KINDS[r.of(10)].to_vec();
        if i % 2 == 1 { words.extend(["-interlace", "JPEG"]) }
        let (w, h) = (20 + r.of(40), 20 + r.of(40));
        let good = made(&mut r, &d, w, h, &words);
        for _ in 0..200 {
            let mut b = good.clone();
            for _ in 0..1 + r.of(3) { let i = if r.odd(2) { r.of(b.len()) } else { r.of(b.len().min(640)) }; b[i] = r.next() as u8 }
            if r.odd(6) { let n = r.of(b.len()); b.truncate(n) }
            let a = std::panic::catch_unwind(|| Theirs::read(&b).ok().map(|p| p.rgba)).ok().flatten();
            match (a, read(&b).ok()) { (Some(a), Some(c)) => if a == c.2 { both += 1 } else {
                other += 1;
                if std::env::var("EACH").is_ok() {
                    let at: Vec<_> = (0..b.len()).filter(|&i| b[i] != good[i]).map(|i| (i, good[i], b[i])).collect();
                    let sos = b.windows(2).position(|w| w == [0xff, 0xda]).unwrap_or(0);
                    let bad = a.iter().zip(&c.2).filter(|(a, b)| a != b).count();
                    println!("{words:?} scan at {sos} of {}, changed {at:x?}, {bad} of {} other, first {:?}, by {}", b.len(), a.len(), a.iter().zip(&c.2).position(|(a, b)| a != b).map(|p| (p / 4 % c.0, p / 4 / c.0)), a.iter().zip(&c.2).map(|(a, b)| a.abs_diff(*b)).max().unwrap());
                }
            }, (None, None) => none += 1, (None, _) => ours += 1, _ => theirs += 1 }
        }
    }
    std::fs::remove_dir_all(&d).unwrap();
    println!("jpeg spoilt: {both} read alike, {none} refused by both, {theirs} only the Rust mends, {ours} only the C reads, {other} read otherwise");
    assert!(both > 100);
}

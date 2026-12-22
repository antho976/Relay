//! Progress photos on screen (stage 7): the files in the data folder's `progress_photos/` (where
//! the import puts Kotlin's and where Take photo and Import put new ones), decoded off the UI thread
//! (JPEG by `jpeg-decoder`, as Relay Code; PNG by `png`), turned upright by their EXIF orientation,
//! shrunk to [`MAX_SIDE`] and handed to the canvas's picture atlas. A demo photo (`demo-*`) is a
//! generated plain image, never a person. Photos never leave the device: nothing here sends,
//! shares or uploads.

use std::collections::HashSet;
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex};

use crate::draw::Canvas;

/// Where photos live in the data folder, as Kotlin kept them.
pub const DIR: &str = crate::backup::PHOTOS_DIR;
/// The longest side a photo is kept at in the atlas, in pixels (a full-screen photo at 2x is 780
/// wide; a gallery tile far less).
pub const MAX_SIDE: u32 = 900;
/// The largest file read (a phone's camera writes 3 to 12 MB).
const MAX_BYTES: u64 = 64 << 20;
/// A demo photo's name starts so: it is drawn from its name, not read.
pub const DEMO_PREFIX: &str = "demo-";

#[derive(Clone, Debug, PartialEq)]
pub struct Pixels {
    pub w: u32,
    pub h: u32,
    pub rgba: Vec<u8>,
}

/// The atlas key of a photo.
pub fn key(file: &str) -> String {
    format!("photo:{file}")
}

/// Decodes a JPEG or PNG, upright and at most [`MAX_SIDE`] on its longer side.
pub fn decode(bytes: &[u8]) -> Result<Pixels, String> {
    let p = if bytes.starts_with(&[0xFF, 0xD8]) {
        let mut d = jpeg_decoder::Decoder::new(bytes);
        // The DCT scales by 1/2, 1/4 or 1/8 on the way: a 12 MP photo never sits whole in memory.
        d.read_info().map_err(|e| format!("The photo does not read: {e}"))?;
        let info = d.info().ok_or("The photo does not read")?;
        let big = info.width.max(info.height) as u32;
        if big > MAX_SIDE * 2 {
            let f = (big / MAX_SIDE).min(8) as u16;
            let _ = d.scale(info.width / f, info.height / f);
        }
        let px = d.decode().map_err(|e| format!("The photo does not read: {e}"))?;
        let info = d.info().ok_or("The photo does not read")?;
        let (w, h) = (info.width as u32, info.height as u32);
        let rgba: Vec<u8> = match info.pixel_format {
            jpeg_decoder::PixelFormat::RGB24 => px.as_chunks::<3>().0.iter().flat_map(|c| [c[0], c[1], c[2], 255]).collect(),
            jpeg_decoder::PixelFormat::L8 => px.iter().flat_map(|g| [*g, *g, *g, 255]).collect(),
            jpeg_decoder::PixelFormat::L16 => px.as_chunks::<2>().0.iter().flat_map(|c| [c[0], c[0], c[0], 255]).collect(),
            jpeg_decoder::PixelFormat::CMYK32 => px.as_chunks::<4>().0.iter().flat_map(|c| {
                let k = 255 - c[3] as u32;
                let f = |x: u8| ((255 - x as u32) * k / 255) as u8;
                [f(c[0]), f(c[1]), f(c[2]), 255]
            }).collect(),
        };
        orient(Pixels { w, h, rgba }, exif_orientation(bytes))
    } else if bytes.starts_with(b"\x89PNG") {
        let mut dec = png::Decoder::new(std::io::Cursor::new(bytes));
        dec.set_transformations(png::Transformations::EXPAND | png::Transformations::STRIP_16);
        let mut r = dec.read_info().map_err(|e| format!("The photo does not read: {e}"))?;
        let mut buf = vec![0; r.output_buffer_size()];
        let f = r.next_frame(&mut buf).map_err(|e| format!("The photo does not read: {e}"))?;
        let px = &buf[..f.buffer_size()];
        let rgba: Vec<u8> = match f.color_type {
            png::ColorType::Rgba => px.to_vec(),
            png::ColorType::Rgb => px.as_chunks::<3>().0.iter().flat_map(|c| [c[0], c[1], c[2], 255]).collect(),
            png::ColorType::Grayscale => px.iter().flat_map(|g| [*g, *g, *g, 255]).collect(),
            png::ColorType::GrayscaleAlpha => px.as_chunks::<2>().0.iter().flat_map(|c| [c[0], c[0], c[0], c[1]]).collect(),
            png::ColorType::Indexed => return Err("The photo does not read".into()),
        };
        Pixels { w: f.width, h: f.height, rgba }
    } else {
        return Err("Only JPEG and PNG photos are read".into());
    };
    Ok(shrink(p, MAX_SIDE))
}

/// EXIF orientation (1 to 8) from a JPEG's APP1 segment; 1 when there is none.
pub fn exif_orientation(b: &[u8]) -> u16 {
    let mut i = 2;
    while i + 4 <= b.len() && b[i] == 0xFF {
        let marker = b[i + 1];
        let len = u16::from_be_bytes([b[i + 2], b[i + 3]]) as usize;
        if marker == 0xDA || len < 2 {
            break;
        }
        let seg = &b[(i + 4).min(b.len())..(i + 2 + len).min(b.len())];
        if marker == 0xE1 && seg.starts_with(b"Exif\0\0") {
            return tiff_orientation(&seg[6..]).unwrap_or(1);
        }
        i += 2 + len;
    }
    1
}

fn tiff_orientation(t: &[u8]) -> Option<u16> {
    let le = match t.get(..2)? {
        b"II" => true,
        b"MM" => false,
        _ => return None,
    };
    let u16_at = |o: usize| t.get(o..o + 2).map(|s| if le { u16::from_le_bytes([s[0], s[1]]) } else { u16::from_be_bytes([s[0], s[1]]) });
    let u32_at = |o: usize| t.get(o..o + 4).map(|s| {
        let a = [s[0], s[1], s[2], s[3]];
        if le { u32::from_le_bytes(a) } else { u32::from_be_bytes(a) }
    });
    let ifd = u32_at(4)? as usize;
    let n = u16_at(ifd)? as usize;
    (0..n.min(64)).find_map(|k| {
        let e = ifd + 2 + 12 * k;
        (u16_at(e)? == 0x0112).then(|| u16_at(e + 8)).flatten()
    })
}

/// Turns pixels upright by an EXIF orientation (mirrored ones read as their turn alone).
pub fn orient(p: Pixels, o: u16) -> Pixels {
    let turn = match o {
        3 | 4 => 2,
        6 | 5 => 1,
        8 | 7 => 3,
        _ => 0,
    };
    let mut p = p;
    for _ in 0..turn {
        // A quarter turn clockwise.
        let (w, h) = (p.w as usize, p.h as usize);
        let mut out = vec![0u8; w * h * 4];
        for y in 0..h {
            for x in 0..w {
                let (nx, ny) = (h - 1 - y, x);
                let s = (y * w + x) * 4;
                let d = (ny * h + nx) * 4;
                out[d..d + 4].copy_from_slice(&p.rgba[s..s + 4]);
            }
        }
        p = Pixels { w: p.h, h: p.w, rgba: out };
    }
    p
}

/// Shrinks to at most `side` on the longer edge by box averaging.
pub fn shrink(p: Pixels, side: u32) -> Pixels {
    let big = p.w.max(p.h);
    if big <= side || p.w == 0 || p.h == 0 {
        return p;
    }
    let (nw, nh) = ((p.w as u64 * side as u64 / big as u64).max(1) as u32, (p.h as u64 * side as u64 / big as u64).max(1) as u32);
    let mut out = Vec::with_capacity((nw * nh * 4) as usize);
    for y in 0..nh {
        let (y0, y1) = (y * p.h / nh, ((y + 1) * p.h / nh).max(y * p.h / nh + 1));
        for x in 0..nw {
            let (x0, x1) = (x * p.w / nw, ((x + 1) * p.w / nw).max(x * p.w / nw + 1));
            let mut acc = [0u32; 4];
            for yy in y0..y1 {
                for xx in x0..x1 {
                    let i = ((yy * p.w + xx) * 4) as usize;
                    for c in 0..4 {
                        acc[c] += p.rgba[i + c] as u32;
                    }
                }
            }
            let n = (y1 - y0) * (x1 - x0);
            out.extend(acc.map(|a| (a / n) as u8));
        }
    }
    Pixels { w: nw, h: nh, rgba: out }
}

/// Whether a photo row's file is here: a demo's always is; another's is in the photos folder under
/// `data`. A row synced from another phone has no file here (photo files do not travel, RS_SYNC.md
/// review decision 3), and the Photos page leaves it out.
pub fn present(data: &std::path::Path, file: &str) -> bool {
    file.starts_with(DEMO_PREFIX) || data.join(DIR).join(file).is_file()
}

/// A demo photo: a plain warm gradient with a soft lighter oval, made from the name. No person.
pub fn placeholder(name: &str) -> Pixels {
    let seed = name.bytes().fold(7u32, |a, b| a.wrapping_mul(31).wrapping_add(b as u32));
    let (w, h) = (240u32, 320u32);
    let tint = (seed % 24) as i32 - 12;
    let mut rgba = Vec::with_capacity((w * h * 4) as usize);
    for y in 0..h {
        for x in 0..w {
            let t = y as f32 / h as f32;
            let (dx, dy) = ((x as f32 - w as f32 * 0.5) / (w as f32 * 0.32), (y as f32 - h as f32 * 0.48) / (h as f32 * 0.34));
            let glow = (1.0 - (dx * dx + dy * dy)).max(0.0) * 26.0;
            let base = 52.0 - 22.0 * t + glow;
            let r = (base + 8.0 + tint as f32).clamp(0.0, 255.0) as u8;
            let g = (base + 1.0).clamp(0.0, 255.0) as u8;
            let b = (base - 6.0 - tint as f32 * 0.5).clamp(0.0, 255.0) as u8;
            rgba.extend([r, g, b, 255]);
        }
    }
    Pixels { w, h, rgba }
}

type Done = Arc<Mutex<Vec<(String, Result<Pixels, String>)>>>;

/// The cover photo behind Profile's name: the Kotlin app's `avatar.jpg` (its "cover"), kept in the
/// data folder beside the store, where the backup's import puts it.
pub const COVER: &str = crate::backup::AVATAR_ENTRY;

/// A cover read or set on its thread: the pixels, none (no cover), or why it failed.
enum CoverGot {
    Read(Option<Pixels>),
    Set(Result<Pixels, String>),
}

/// Where the cover stands.
#[derive(Clone, Debug, Default, PartialEq)]
pub enum Cover {
    /// Not asked yet.
    #[default]
    Unread,
    /// Being read or replaced.
    Busy,
    /// None in the data folder (or no data folder).
    None,
    /// In the atlas under this key.
    Shown(String),
}

/// Photos asked for by the pages, decoded on their own threads and handed to the canvas.
#[derive(Default)]
pub struct Loader {
    pub dir: Option<PathBuf>,
    pending: HashSet<String>,
    failed: HashSet<String>,
    done: Done,
    cover: Cover,
    /// Each cover put in the atlas takes a new key: a replaced one is never drawn stale.
    cover_rev: u32,
    cover_done: Arc<Mutex<Option<CoverGot>>>,
    /// Why the last cover picked was not kept, for the page's notice; taken once.
    pub cover_note: Option<String>,
    /// A cover job is out (a new cover over one that shows keeps `Shown` meanwhile).
    cover_pending: bool,
}

impl Loader {
    pub fn new(dir: Option<PathBuf>) -> Loader {
        Loader { dir, ..Default::default() }
    }

    /// True when the photo is in the atlas and can be drawn now; else it is asked for (once).
    pub fn want(&mut self, c: &mut Canvas, file: &str) -> bool {
        let k = key(file);
        if c.has_image(&k) {
            return true;
        }
        if c.image_waiting(&k) || self.pending.contains(file) || self.failed.contains(file) {
            return false;
        }
        self.pending.insert(file.to_string());
        let (file, dir, done) = (file.to_string(), self.dir.clone(), self.done.clone());
        let _ = std::thread::Builder::new().name("avex-photo".into()).spawn(move || {
            let got = load(dir.as_deref(), &file);
            done.lock().unwrap_or_else(|e| e.into_inner()).push((file, got));
            crate::wake::wake();
        });
        false
    }

    /// The cover's atlas key when it can be drawn now; the first call reads it (off this thread).
    pub fn cover(&mut self) -> Option<&str> {
        if self.cover == Cover::Unread {
            match self.dir.clone() {
                Some(dir) => {
                    self.cover = Cover::Busy;
                    self.cover_job(move || CoverGot::Read(read_cover(&dir)));
                }
                None => self.cover = Cover::None,
            }
        }
        match &self.cover {
            Cover::Shown(k) => Some(k),
            _ => None,
        }
    }

    /// The cover file may have changed behind the loader (an import brought one, an erase put it
    /// aside): the next [`Self::cover`] reads the folder again. A job already out lands first.
    pub fn forget_cover(&mut self) {
        if !self.cover_pending && self.cover != Cover::Busy {
            self.cover = Cover::Unread;
        }
    }

    /// Whether a cover is being read or replaced (the page keeps what it showed meanwhile).
    pub fn cover_busy(&self) -> bool {
        self.cover == Cover::Busy || self.cover_pending
    }

    /// A photo picked for the cover: checked, copied over `avatar.jpg` and decoded on its own
    /// thread. False when there is no data folder to keep it in.
    pub fn set_cover(&mut self, from: PathBuf) -> bool {
        let Some(dir) = self.dir.clone() else { return false };
        // What showed stays until the new one lands.
        if !matches!(self.cover, Cover::Shown(_)) {
            self.cover = Cover::Busy;
        }
        self.cover_pending = true;
        self.cover_job(move || CoverGot::Set(bring_in_cover(&dir, &from)));
        true
    }

    fn cover_job(&self, job: impl FnOnce() -> CoverGot + Send + 'static) {
        let done = self.cover_done.clone();
        let _ = std::thread::Builder::new().name("avex-cover".into()).spawn(move || {
            let got = job();
            *done.lock().unwrap_or_else(|e| e.into_inner()) = Some(got);
            crate::wake::wake();
        });
    }

    /// Hands decoded photos to the canvas. True when one arrived (a frame should follow).
    pub fn pump(&mut self, c: &mut Canvas) -> bool {
        let cover = self.cover_done.lock().unwrap_or_else(|e| e.into_inner()).take();
        let mut any_cover = false;
        if let Some(got) = cover {
            any_cover = true;
            self.cover_pending = false;
            let px = match got {
                CoverGot::Read(p) => p,
                CoverGot::Set(Ok(p)) => Some(p),
                CoverGot::Set(Err(e)) => {
                    self.cover_note = Some(e);
                    if self.cover == Cover::Busy {
                        self.cover = Cover::None;
                    }
                    None
                }
            };
            if let Some(p) = px {
                self.cover_rev += 1;
                let k = format!("cover:{}", self.cover_rev);
                c.add_image(&k, p.w, p.h, p.rgba);
                self.cover = Cover::Shown(k);
            } else if self.cover == Cover::Busy {
                self.cover = Cover::None;
            }
        }
        let got = std::mem::take(&mut *self.done.lock().unwrap_or_else(|e| e.into_inner()));
        let any = !got.is_empty() || any_cover;
        for (file, r) in got {
            self.pending.remove(&file);
            match r {
                Ok(p) => {
                    c.add_image(&key(&file), p.w, p.h, p.rgba);
                }
                Err(e) => {
                    eprintln!("avex-rs: {file}: {e}");
                    self.failed.insert(file);
                }
            }
        }
        any
    }

    /// Decodes still running.
    pub fn busy(&self) -> bool {
        !self.pending.is_empty() || self.cover == Cover::Busy
    }
}

/// The cover in the data folder, decoded; none when there is none or it does not read.
pub fn read_cover(dir: &Path) -> Option<Pixels> {
    let path = dir.join(COVER);
    let len = std::fs::metadata(&path).ok()?.len();
    if len > MAX_BYTES {
        return None;
    }
    match decode(&std::fs::read(&path).ok()?) {
        Ok(p) => Some(p),
        Err(e) => {
            eprintln!("avex-rs: {COVER}: {e}");
            None
        }
    }
}

/// A file picked for the cover: decoded first (a file that is not a JPEG or PNG is refused and the
/// cover kept), then written over `avatar.jpg` through a `.part` file, so a cut-short write never
/// leaves half a cover. The shell's copy in the photos folder is deleted either way; a file
/// elsewhere is not ours to delete.
pub fn bring_in_cover(dir: &Path, from: &Path) -> Result<Pixels, String> {
    let ours = from.parent() == Some(dir.join(DIR).as_path());
    let out = (|| {
        let len = std::fs::metadata(from).map_err(|_| "The photo could not be read".to_string())?.len();
        if len > MAX_BYTES {
            return Err("The photo is over 64 MB".to_string());
        }
        let bytes = std::fs::read(from).map_err(|_| "The photo could not be read".to_string())?;
        let px = decode(&bytes)?;
        let to = dir.join(COVER);
        let part = to.with_extension("part");
        std::fs::write(&part, &bytes).map_err(|e| format!("The cover was not saved: {e}"))?;
        std::fs::rename(&part, &to).map_err(|e| format!("The cover was not saved: {e}"))?;
        Ok(px)
    })();
    if ours {
        let _ = std::fs::remove_file(from);
    }
    out
}

/// Reads one photo: a demo's is made, a file's is read from the photos folder.
pub fn load(dir: Option<&Path>, file: &str) -> Result<Pixels, String> {
    if file.starts_with(DEMO_PREFIX) {
        return Ok(placeholder(file));
    }
    let dir = dir.ok_or("There is no photos folder here")?;
    let path = dir.join(DIR).join(file);
    let len = std::fs::metadata(&path).map_err(|e| format!("{}: {e}", path.display()))?.len();
    if len > MAX_BYTES {
        return Err("The photo is over 64 MB".into());
    }
    decode(&std::fs::read(&path).map_err(|e| format!("{}: {e}", path.display()))?)
}

/// A file picked or taken, copied into the photos folder under a new plain name (unless it is
/// there already). Returns the name. Checks that it decodes first, so a file that is not a photo
/// is refused before the store hears of it.
pub fn bring_in(dir: &Path, from: &Path, now: i64) -> Result<String, String> {
    let bytes = std::fs::read(from).map_err(|_| "The photo could not be read".to_string())?;
    let folder = dir.join(DIR);
    if let Err(e) = decode(&bytes) {
        // A copy the shell left in the folder goes; a file elsewhere is not ours to delete.
        if from.parent() == Some(folder.as_path()) {
            let _ = std::fs::remove_file(from);
        }
        return Err(e);
    }
    std::fs::create_dir_all(&folder).map_err(|e| format!("{}: {e}", folder.display()))?;
    if from.parent() == Some(folder.as_path())
        && let Some(n) = from.file_name().and_then(|n| n.to_str())
    {
        return Ok(n.to_string());
    }
    let ext = if bytes.starts_with(b"\x89PNG") { "png" } else { "jpg" };
    let mut name = format!("rs-{now}.{ext}");
    let mut k = 1;
    while folder.join(&name).exists() {
        name = format!("rs-{now}-{k}.{ext}");
        k += 1;
    }
    std::fs::write(folder.join(&name), &bytes).map_err(|e| format!("The photo was not saved: {e}"))?;
    Ok(name)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_quarter_turn_and_a_half_turn_land_upright() {
        // 2 × 1: red, green.
        let p = Pixels { w: 2, h: 1, rgba: vec![255, 0, 0, 255, 0, 255, 0, 255] };
        let q = orient(p.clone(), 6);
        assert_eq!((q.w, q.h), (1, 2));
        assert_eq!(&q.rgba[..4], &[255, 0, 0, 255], "the left edge goes to the top");
        let r = orient(p.clone(), 3);
        assert_eq!(&r.rgba[..4], &[0, 255, 0, 255]);
        assert_eq!(orient(p.clone(), 1), p);
    }

    #[test]
    fn exif_orientation_reads_both_byte_orders() {
        let tiff = |le: bool| -> Vec<u8> {
            let w16 = |v: u16| if le { v.to_le_bytes() } else { v.to_be_bytes() };
            let w32 = |v: u32| if le { v.to_le_bytes() } else { v.to_be_bytes() };
            let mut t = Vec::new();
            t.extend(if le { b"II" } else { b"MM" });
            t.extend(w16(42));
            t.extend(w32(8));
            t.extend(w16(1));
            t.extend(w16(0x0112));
            t.extend(w16(3));
            t.extend(w32(1));
            t.extend(w16(6));
            t.extend([0, 0]);
            t.extend(w32(0));
            t
        };
        for le in [true, false] {
            let mut j = vec![0xFF, 0xD8, 0xFF, 0xE1];
            let body = [b"Exif\0\0".as_slice(), &tiff(le)].concat();
            j.extend(((body.len() + 2) as u16).to_be_bytes());
            j.extend(body);
            j.extend([0xFF, 0xDA, 0, 2]);
            assert_eq!(exif_orientation(&j), 6);
        }
        assert_eq!(exif_orientation(&[0xFF, 0xD8, 0xFF, 0xDA, 0, 2]), 1);
    }

    #[test]
    fn a_big_photo_is_shrunk_and_a_png_reads() {
        let p = Pixels { w: 1800, h: 1200, rgba: vec![9; 1800 * 1200 * 4] };
        let s = shrink(p, MAX_SIDE);
        assert_eq!((s.w, s.h), (900, 600));
        assert!(s.rgba.iter().all(|b| *b == 9));
        let mut out = Vec::new();
        {
            let mut e = png::Encoder::new(&mut out, 3, 2);
            e.set_color(png::ColorType::Rgb);
            e.set_depth(png::BitDepth::Eight);
            e.write_header().unwrap().write_image_data(&[1; 18]).unwrap();
        }
        let d = decode(&out).unwrap();
        assert_eq!((d.w, d.h, d.rgba[3]), (3, 2, 255));
        assert!(decode(b"GIF89a").is_err());
    }

    #[test]
    fn a_demo_photo_is_made_not_read_and_a_file_is_brought_in() {
        let p = load(None, "demo-front-1.png").unwrap();
        assert_eq!((p.w, p.h), (240, 320));
        assert!(load(None, "mine.jpg").is_err());
        let dir = std::env::temp_dir().join(format!("avex-photos-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        let src = dir.join("picked.png");
        let mut out = Vec::new();
        {
            let mut e = png::Encoder::new(&mut out, 1, 1);
            e.set_color(png::ColorType::Rgba);
            e.write_header().unwrap().write_image_data(&[1, 2, 3, 255]).unwrap();
        }
        std::fs::write(&src, &out).unwrap();
        let name = bring_in(&dir, &src, 5).unwrap();
        assert_eq!(name, "rs-5.png");
        assert_eq!(bring_in(&dir, &src, 5).unwrap(), "rs-5-1.png");
        assert_eq!(bring_in(&dir, &dir.join(DIR).join("rs-5.png"), 6).unwrap(), "rs-5.png", "already in place");
        std::fs::write(dir.join("not.jpg"), b"hello").unwrap();
        assert!(bring_in(&dir, &dir.join("not.jpg"), 7).is_err());
        let _ = std::fs::remove_dir_all(&dir);
    }

    #[test]
    fn a_cover_replaces_avatar_jpg_and_a_bad_file_keeps_the_old_one() {
        let dir = std::env::temp_dir().join(format!("avex-cover-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(dir.join(DIR)).unwrap();
        assert!(read_cover(&dir).is_none(), "no cover yet");
        let png = |w: u32| {
            let mut out = Vec::new();
            {
                let mut e = png::Encoder::new(&mut out, w, 1);
                e.set_color(png::ColorType::Rgba);
                e.write_header().unwrap().write_image_data(&vec![7; (w * 4) as usize]).unwrap();
            }
            out
        };
        // The shell's copy in the photos folder: brought in, then gone.
        let pick = dir.join(DIR).join("pick-1.img");
        std::fs::write(&pick, png(2)).unwrap();
        assert_eq!(bring_in_cover(&dir, &pick).unwrap().w, 2);
        assert!(!pick.exists(), "the shell's copy is deleted");
        assert_eq!(read_cover(&dir).unwrap().w, 2);
        assert!(!dir.join(COVER).with_extension("part").exists());
        // Not a photo: refused, the cover kept, the shell's copy still deleted.
        std::fs::write(&pick, b"hello").unwrap();
        assert!(bring_in_cover(&dir, &pick).is_err());
        assert!(!pick.exists());
        assert_eq!(read_cover(&dir).unwrap().w, 2, "the old cover stays");
        // A file outside the photos folder is read, never deleted.
        let outside = dir.join("mine.png");
        std::fs::write(&outside, png(3)).unwrap();
        assert_eq!(bring_in_cover(&dir, &outside).unwrap().w, 3);
        assert!(outside.exists());
        assert_eq!(read_cover(&dir).unwrap().w, 3);
        let _ = std::fs::remove_dir_all(&dir);
    }
}

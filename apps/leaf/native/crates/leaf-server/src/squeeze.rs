//! Downloaded pages, made smaller. Suwayomi converts pages to WebP at its own quality (about 80;
//! its quality setting is broken in 2.4). Re-encoding at 60 takes a chapter from ~12 MB to ~8 MB
//! with no difference visible on a phone (measured 2026-11-22 on MangaDex's Junk to King ch. 1).
//!
//! It reads Suwayomi's download folder (shared through the compose volume), re-encodes each WebP
//! page once, and keeps the new one only when it is clearly smaller. A page Suwayomi is still
//! writing (changed in the last minute) waits for the next pass.

use std::path::{Path, PathBuf};
use std::time::{Duration, SystemTime};

/// Keeps the re-encoded page only when it saves at least this share.
const MIN_SAVING: f64 = 0.05;
/// At most this many pages a pass: a big first pass spreads over a few hours.
const PER_PASS: usize = 4000;

pub struct Squeezed {
    /// Every page under the folder this pass (its `done` key): a mark for any other is of a page
    /// gone, and is let go of.
    pub seen: std::collections::HashSet<String>,
    pub pages: usize,
    pub before: u64,
    pub after: u64,
}

fn pages_under(dir: &Path, out: &mut Vec<PathBuf>) {
    let Ok(rd) = std::fs::read_dir(dir) else { return };
    for e in rd.flatten() {
        let p = e.path();
        if p.is_dir() {
            pages_under(&p, out);
        } else if p.extension().is_some_and(|x| x.eq_ignore_ascii_case("webp")) {
            out.push(p);
        }
    }
}

/// Re-encodes `bytes` (a WebP page) at `quality`; None when it would not be clearly smaller.
pub fn smaller(bytes: &[u8], quality: f32) -> Option<Vec<u8>> {
    let img = image::load_from_memory_with_format(bytes, image::ImageFormat::WebP).ok()?.to_rgba8();
    let (w, h) = img.dimensions();
    let out = webp::Encoder::from_rgba(img.as_raw(), w, h).encode(quality);
    ((out.len() as f64) < bytes.len() as f64 * (1.0 - MIN_SAVING)).then(|| out.to_vec())
}

/// The quality pages are re-encoded at (`LEAF_WEBP_QUALITY`, 60).
pub fn quality() -> f32 {
    static Q: std::sync::OnceLock<f32> = std::sync::OnceLock::new();
    *Q.get_or_init(|| std::env::var("LEAF_WEBP_QUALITY").ok().and_then(|v| v.trim().parse().ok()).unwrap_or(60.0))
}

/// WebP at this many bytes a pixel or fewer is small already: sent as it is, undecoded.
const SMALL_PER_PX: f64 = 0.12;
/// A picture of more pixels than this is sent as it is (the memory decoding it takes).
const MAX_PX: u64 = 40_000_000;
/// WebP holds no side longer than this.
const WEBP_MAX: u32 = 16_383;
/// Covers: the widest a phone's screen shows, and the size worth the work.
const COVER_W: u32 = 1080;
const COVER_MIN: usize = 150_000;

/// A page on its way to the phone, no wider than the phone draws it and at [`quality`]: a page
/// read before it was downloaded, or before [`pass`] came to it, goes as small as the rest. None
/// when it is small already, or no picture.
pub fn page(bytes: &[u8]) -> Option<Vec<u8>> {
    fit(bytes, leaf_proto::PAGE_W, quality())
}

/// A big cover, as [`page`].
pub fn cover(bytes: &[u8]) -> Option<Vec<u8>> {
    if bytes.len() < COVER_MIN { None } else { fit(bytes, COVER_W, 80.0) }
}

fn fit(bytes: &[u8], max_w: u32, quality: f32) -> Option<Vec<u8>> {
    let read = || image::ImageReader::new(std::io::Cursor::new(bytes)).with_guessed_format().ok();
    let r = read()?;
    let webp = r.format() == Some(image::ImageFormat::WebP);
    let (w, h) = r.into_dimensions().ok()?;
    let px = w as u64 * h as u64;
    if px == 0 || px > MAX_PX || (webp && w <= max_w && bytes.len() as f64 <= px as f64 * SMALL_PER_PX) {
        return None;
    }
    let (nw, nh) = if w > max_w { (max_w, ((h as u64 * max_w as u64 / w as u64) as u32).max(1)) } else { (w, h) };
    if nh > WEBP_MAX {
        return None;
    }
    // One at a time: each holds a whole decoded page.
    static ALONE: std::sync::Mutex<()> = std::sync::Mutex::new(());
    let _alone = ALONE.lock().unwrap_or_else(|e| e.into_inner());
    let img = read()?.decode().ok()?;
    let rgba = if (nw, nh) == (w, h) { img.to_rgba8() } else { image::imageops::resize(&img, nw, nh, image::imageops::FilterType::Triangle) };
    let out = webp::Encoder::from_rgba(rgba.as_raw(), nw, nh).encode(quality);
    ((out.len() as f64) < bytes.len() as f64 * (1.0 - MIN_SAVING)).then(|| out.to_vec())
}

/// One pass over the download folder; `done` says whether a page was already seen.
pub fn pass(root: &Path, quality: f32, done: &mut dyn FnMut(&str) -> bool, mark: &mut dyn FnMut(&str)) -> Squeezed {
    let mut all = Vec::new();
    pages_under(root, &mut all);
    let fresh = SystemTime::now() - Duration::from_secs(60);
    let mut s = Squeezed { seen: all.iter().map(|p| p.to_string_lossy().to_string()).collect(), pages: 0, before: 0, after: 0 };
    for p in all {
        if s.pages >= PER_PASS {
            break;
        }
        let key = p.to_string_lossy().to_string();
        if done(&key) {
            continue;
        }
        let Ok(meta) = std::fs::metadata(&p) else { continue };
        if meta.modified().is_ok_and(|m| m > fresh) {
            continue;
        }
        let Ok(bytes) = std::fs::read(&p) else { continue };
        s.pages += 1;
        s.before += bytes.len() as u64;
        match smaller(&bytes, quality) {
            Some(out) => {
                let tmp = p.with_extension("webp.leaf-tmp");
                if std::fs::write(&tmp, &out).is_ok() && std::fs::rename(&tmp, &p).is_ok() {
                    s.after += out.len() as u64;
                } else {
                    let _ = std::fs::remove_file(&tmp);
                    s.after += bytes.len() as u64;
                }
            }
            None => s.after += bytes.len() as u64,
        }
        mark(&key);
    }
    s
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_pass_names_every_page_under_the_folder_even_those_it_left() {
        let root = std::env::temp_dir().join(format!("leaf-squeeze-{}", std::process::id()));
        let ch = root.join("mangas/MangaDex/Nano/ch1");
        std::fs::create_dir_all(&ch).unwrap();
        for n in ["1.webp", "2.webp", "note.txt"] {
            std::fs::write(ch.join(n), b"x").unwrap();
        }
        // Both pages marked already: nothing re-encoded, both still named.
        let s = pass(&root, 60.0, &mut |_| true, &mut |_| {});
        assert_eq!(s.pages, 0);
        assert_eq!(s.seen.len(), 2);
        assert!(s.seen.contains(&ch.join("1.webp").to_string_lossy().to_string()));
        let _ = std::fs::remove_dir_all(&root);
    }

    #[test]
    fn a_page_goes_out_no_wider_than_the_phone_draws_it() {
        let mut png = Vec::new();
        image::RgbaImage::from_fn(1600, 2400, |x, y| image::Rgba([(x ^ y) as u8, (x / 3) as u8, (y / 5) as u8, 255])).write_to(&mut std::io::Cursor::new(&mut png), image::ImageFormat::Png).unwrap();
        let out = page(&png).expect("smaller");
        let img = image::load_from_memory(&out).unwrap();
        assert_eq!((img.width(), img.height()), (800, 1200));
        assert!(out.len() < png.len());
        let flat = webp::Encoder::from_rgba(&vec![200u8; 800 * 1200 * 4], 800, 1200).encode(80.0).to_vec();
        assert!(page(&flat).is_none(), "small already: sent as it is");
        assert!(page(b"not a picture").is_none() && cover(b"small").is_none());
    }

    #[test]
    fn a_page_is_only_replaced_when_clearly_smaller() {
        // A noisy page encoded at high quality shrinks at 60; the shrunk one does not shrink again.
        let mut rgba = vec![0u8; 64 * 64 * 4];
        let mut x: u32 = 7;
        for px in rgba.chunks_mut(4) {
            x = x.wrapping_mul(1_103_515_245).wrapping_add(12345);
            px.copy_from_slice(&[(x >> 16) as u8, (x >> 8) as u8, (x >> 24) as u8, 255]);
        }
        let big = webp::Encoder::from_rgba(&rgba, 64, 64).encode(95.0).to_vec();
        let once = smaller(&big, 60.0).expect("q95 to q60 saves");
        assert!(once.len() < big.len());
        assert!(smaller(&once, 60.0).is_none(), "already at 60: left alone");
        assert!(smaller(b"not a picture", 60.0).is_none());
    }
}

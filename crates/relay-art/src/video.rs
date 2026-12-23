//! Frames as a film: through ffmpeg when it is on the PATH, with one encode that looks clean and plays
//! everywhere, and as an animated PNG when it is not, so that asking for a film never fails.

use rayon::prelude::*;
use std::io::Write;
use std::path::Path;
use std::process::{Command, Stdio};
use std::time::{Duration, Instant};

/// Longest an encode may take before it is given up on.
const LONGEST: Duration = Duration::from_secs(300);

pub struct Film<'a> {
    /// Rows from the top, red, green, blue; all of one size.
    pub frames: &'a [Vec<u8>],
    pub size: [usize; 2],
    pub fps: f32,
}

/// What came of it: the bytes, the ending its name gets, and what is to be said of it.
pub struct Encoded {
    pub bytes: Vec<u8>,
    pub end: &'static str,
    pub note: Option<String>,
}

/// Whether a name ends as a film's does.
pub fn is_film(out: &str) -> bool {
    out.ends_with(".mp4") || out.ends_with(".webm")
}

/// `webm`, or an mp4. `room` is a folder a file may be written in for a moment.
pub fn encode(film: &Film, webm: bool, room: &Path) -> Encoded {
    let ways: &[(&str, &[&str])] = if webm {
        &[("libvpx-vp9", &["-crf", "24", "-b:v", "0", "-row-mt", "1", "-deadline", "good", "-cpu-used", "3"])]
    } else {
        &[("libx264", &["-preset", "medium", "-crf", "16", "-tune", "animation"]), ("libopenh264", &["-b:v", "12M"]), ("mpeg4", &["-q:v", "2"])]
    };
    let end = if webm { ".webm" } else { ".mp4" };
    let mut why = String::from("no ffmpeg on the PATH");
    for (codec, how) in ways {
        match through(film, codec, how, end, room) {
            Ok(bytes) => return Encoded { bytes, end, note: None },
            Err(None) => break,
            Err(Some(e)) => why = e,
        }
    }
    Encoded { bytes: moving(film), end: ".png", note: Some(format!("{why}: an animated .png was written instead of {end}")) }
}

/// `None`: there is no ffmpeg at all.
fn through(film: &Film, codec: &str, how: &[&str], end: &str, room: &Path) -> Result<Vec<u8>, Option<String>> {
    static ONE: std::sync::atomic::AtomicU32 = std::sync::atomic::AtomicU32::new(0);
    let tmp = room.join(format!(".film-{}-{}{end}", std::process::id(), ONE.fetch_add(1, std::sync::atomic::Ordering::Relaxed)));
    let mut c = Command::new("ffmpeg");
    c.args(["-hide_banner", "-loglevel", "error", "-nostdin", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", &format!("{}x{}", film.size[0], film.size[1]), "-r", &film.fps.to_string(), "-i", "pipe:0", "-an"]);
    // Colours said as well as made: a player that guesses would show it paler. Half the colour wants even sides.
    c.args(["-vf", "pad=ceil(iw/2)*2:ceil(ih/2)*2,scale=out_color_matrix=bt709:out_range=tv,format=yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-color_range", "tv", "-c:v", codec]);
    c.args(how).args(["-map_metadata", "-1", "-fflags", "+bitexact", "-flags:v", "+bitexact"]);
    if end == ".mp4" {
        c.args(["-movflags", "+faststart"]);
    }
    let mut child = match c.arg(&tmp).stdin(Stdio::piped()).stdout(Stdio::null()).stderr(Stdio::piped()).spawn() {
        Ok(c) => c,
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => return Err(None),
        Err(e) => return Err(Some(format!("ffmpeg did not start ({e})"))),
    };
    let (to, from) = (child.stdin.take(), child.stderr.take());
    let done = std::thread::scope(|s| {
        // It may stop reading when something is wrong; what it says then is told, not that the pipe broke.
        s.spawn(move || if let Some(mut to) = to { for f in film.frames { if to.write_all(f).is_err() { break; } } });
        let said = s.spawn(move || { let mut t = String::new(); if let Some(mut f) = from { let _ = std::io::Read::read_to_string(&mut f, &mut t); } t });
        let start = Instant::now();
        let ok = loop {
            match child.try_wait() {
                Ok(Some(s)) => break s.success(),
                Ok(None) if start.elapsed() < LONGEST => std::thread::sleep(Duration::from_millis(8)),
                _ => { let _ = child.kill(); let _ = child.wait(); break false }
            }
        };
        (ok, said.join().unwrap_or_default())
    });
    let bytes = std::fs::read(&tmp);
    let _ = std::fs::remove_file(&tmp);
    match (done, bytes) {
        ((true, _), Ok(b)) if !b.is_empty() => Ok(b),
        ((_, said), _) => Err(Some(format!("ffmpeg could not make it ({})", said.lines().next().unwrap_or("it said nothing").chars().take(160).collect::<String>()))),
    }
}

/// The frames as one PNG that moves, over and over.
fn moving(film: &Film) -> Vec<u8> {
    let mut out = Vec::new();
    let mut e = png::Encoder::new(&mut out, film.size[0] as u32, film.size[1] as u32);
    e.set_color(png::ColorType::Rgb);
    e.set_depth(png::BitDepth::Eight);
    e.set_compression(png::Compression::Balanced);
    let done = e.set_animated(film.frames.len().max(1) as u32, 0)
        .and_then(|_| e.set_frame_delay(100, (film.fps * 100.).round().clamp(1., 65535.) as u16))
        .and_then(|_| e.write_header())
        .and_then(|mut w| film.frames.iter().try_for_each(|f| w.write_image_data(f)));
    done.expect("a picture written to memory");
    out
}

/// Pixels with a fourth channel laid on a colour, as three.
pub fn flat(rgba: &[u8], on: [u8; 3]) -> Vec<u8> {
    let mut out = vec![0u8; rgba.len() / 4 * 3];
    out.par_chunks_mut(3 * 4096).zip(rgba.par_chunks(4 * 4096)).for_each(|(o, p)| {
        for (o, p) in o.as_chunks_mut::<3>().0.iter_mut().zip(p.as_chunks::<4>().0) {
            let a = p[3] as u32;
            (0..3).for_each(|k| o[k] = ((p[k] as u32 * a + on[k] as u32 * (255 - a) + 127) / 255) as u8);
        }
    });
    out
}

/// Up to `most` of a film's frames, evenly through it, side by side: what is shown of it to an agent.
pub fn strip(film: &Film, most: usize, wide: usize) -> (Vec<u8>, [usize; 2]) {
    let n = film.frames.len().min(most).max(1);
    let cols = if n > 4 { n.div_ceil(2) } else { n };
    let rows = n.div_ceil(cols);
    let w = (wide / cols).min(film.size[0]).max(1);
    let h = (film.size[1] * w / film.size[0].max(1)).max(1);
    let whole = [cols * w, rows * h];
    let mut out = vec![0u8; whole[0] * whole[1] * 3];
    for k in 0..n {
        let f = &film.frames[if n > 1 { k * film.frames.len() / n } else { 0 }];
        for y in 0..h {
            for x in 0..w {
                // The mean of what a pixel stands for.
                let (x0, x1) = (x * film.size[0] / w, ((x + 1) * film.size[0] / w).max(x * film.size[0] / w + 1));
                let (y0, y1) = (y * film.size[1] / h, ((y + 1) * film.size[1] / h).max(y * film.size[1] / h + 1));
                let mut s = [0u32; 3];
                for (qy, qx) in (y0..y1).flat_map(|qy| (x0..x1).map(move |qx| (qy, qx))) {
                    let at = (qy * film.size[0] + qx) * 3;
                    (0..3).for_each(|c| s[c] += f[at + c] as u32);
                }
                let at = ((k / cols * h + y) * whole[0] + k % cols * w + x) * 3;
                (0..3).for_each(|c| out[at + c] = (s[c] / ((x1 - x0) * (y1 - y0)) as u32) as u8);
            }
        }
    }
    (out, whole)
}

/// Three channels as a PNG.
pub fn png_rgb(data: &[u8], size: [usize; 2]) -> Vec<u8> {
    let mut out = Vec::new();
    let mut e = png::Encoder::new(&mut out, size[0] as u32, size[1] as u32);
    e.set_color(png::ColorType::Rgb);
    e.set_depth(png::BitDepth::Eight);
    e.write_header().and_then(|mut w| w.write_image_data(data)).expect("a picture written to memory");
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn frames_become_a_film_or_a_picture_that_moves() {
        let frames: Vec<Vec<u8>> = (0..6u8).map(|i| (0..33 * 20).flat_map(|p| [i * 40, (p % 33 * 7) as u8, 90]).collect()).collect();
        let film = Film { frames: &frames, size: [33, 20], fps: 12. };
        let m = moving(&film);
        let d = png::Decoder::new(std::io::Cursor::new(&m)).read_info().unwrap();
        assert_eq!(d.info().animation_control().unwrap().num_frames, 6);
        let e = encode(&film, false, &std::env::temp_dir());
        // With an ffmpeg or without one there is something to play, and it says which.
        assert!(e.end == ".mp4" && e.note.is_none() && e.bytes[4..8] == *b"ftyp" || e.end == ".png" && e.note.is_some());
        let (s, size) = strip(&film, 8, 60);
        assert!(s.len() == size[0] * size[1] * 3 && size == [60, 24], "{size:?}");
        assert_eq!(flat(&[255, 0, 0, 0, 10, 20, 30, 255], [1, 2, 3]), [1, 2, 3, 10, 20, 30]);
    }
}

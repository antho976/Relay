//! What an agent needs from the person (D171): the files behind `ask.*`. A clip is copied in when
//! it is sent, so the agent may go on rendering to the same name; an answer's notes get pictures
//! of their moment, with the person's drawing on it, because a model reads pictures and not video.
//! And how an answer reaches the session that asked.

use crate::engine::{Engine, IntoBus};
use crate::video::media;
use relay_bus::error::BusError;
use relay_bus::ops::ask::{Answer, Ask, Clip, Kind, Media, Note, NoteIn, Picture};
use relay_bus::types::Id;
use serde_json::json;
use std::path::{Path, PathBuf};
use std::sync::Arc;

/// A larger file is shown where it is rather than copied. On a filesystem that shares blocks
/// between copies (btrfs, XFS) a copy of any size costs nothing, but that is not known here.
const COPY_AT_MOST: u64 = 1 << 30;
/// The pictures an agent gets are at most this wide: enough to judge a hand, not a texture.
const PICTURE_WIDTH: u32 = 1280;
const POSTER_WIDTH: u32 = 480;
/// How far before and after a note's moment its other two pictures are.
const AROUND_MS: f64 = 500.0;
/// Answered questions and their files are kept this many days.
pub const KEEP_DAYS: i64 = 30;
pub const NOTES_MAX: usize = 60;

/// Where the files of one question live, beside the store.
pub fn dir(engine: &Engine, name: &str) -> PathBuf {
    engine.store.asks_dir().join(name)
}

fn kind_of(ext: &str) -> Option<Media> {
    Some(match ext {
        "mp4" | "webm" | "mov" | "mkv" | "m4v" | "avi" | "ogv" => Media::Video,
        "png" | "jpg" | "jpeg" | "webp" | "gif" => Media::Picture,
        "wav" | "mp3" | "ogg" | "oga" | "opus" | "flac" | "m4a" | "aac" => Media::Sound,
        _ => return None,
    })
}

/// Take in the file at `path` as clip `n` of the question kept in `dir`.
pub fn take(engine: &Engine, path: &Path, label: Option<String>, dir: &Path, n: usize) -> Result<Clip, BusError> {
    let ext = path.extension().map(|e| e.to_string_lossy().to_ascii_lowercase()).unwrap_or_default();
    let media = kind_of(&ext).ok_or_else(|| BusError::invalid("ask.media", format!("{} is not a video, picture or sound Relay can show", path.display()))
        .with_hint("mp4, webm, mov, mkv; png, jpg, webp, gif; wav, mp3, ogg, opus, flac, m4a"))?;
    let meta = std::fs::metadata(path).map_err(|e| BusError::not_found("ask.file", format!("{}: {e}", path.display())))?;
    if !meta.is_file() {
        return Err(BusError::invalid("ask.file", format!("{} is not a file", path.display())));
    }
    let info = media::probe(engine, path)?;
    let picture = media::video_stream(&info);
    if picture.is_none() && media != Media::Sound {
        return Err(BusError::invalid("ask.media", format!("{} has no picture in it", path.display())));
    }
    let number = |v: &serde_json::Value| v.as_f64().or_else(|| v.as_str()?.parse().ok()).unwrap_or(0.0);
    let rate = |v: &serde_json::Value| v.as_str().and_then(|v| v.split_once('/')).and_then(|(a, b)| Some(a.parse::<f64>().ok()? / b.parse::<f64>().ok()?)).filter(|fps| fps.is_finite() && *fps > 0.0);
    let seconds = if media == Media::Picture { 0.0 } else { number(&info["format"]["duration"]) };
    if media != Media::Picture && seconds <= 0.0 {
        return Err(BusError::invalid("ask.media", format!("{} has no length: is it written to the end?", path.display())));
    }
    std::fs::create_dir_all(dir).bus()?;
    let kept = if meta.len() <= COPY_AT_MOST {
        let to = dir.join(format!("clip-{n}.{ext}"));
        std::fs::copy(path, &to).map_err(|e| BusError::unavailable("ask.copy", format!("keeping a copy of {}: {e}", path.display())))?;
        to
    } else {
        path.to_path_buf()
    };
    let (mut width, mut height) = picture.map_or((0, 0), |s| (number(&s["width"]) as u32, number(&s["height"]) as u32));
    // A phone holds its video upright by a flag, not by its pixels.
    let turned = picture.and_then(|s| s["side_data_list"].as_array()).into_iter().flatten().any(|d| number(&d["rotation"]).abs() as i64 % 180 == 90);
    if turned {
        std::mem::swap(&mut width, &mut height);
    }
    let poster = (media != Media::Sound).then(|| dir.join(format!("clip-{n}-poster.png")))
        .filter(|to| frame(engine, &kept, (media == Media::Video).then_some(seconds / 3.0), POSTER_WIDTH, to).is_ok())
        .map(|to| to.display().to_string());
    Ok(Clip {
        path: kept.display().to_string(),
        source: path.display().to_string(),
        label, media, width, height, seconds,
        fps: picture.filter(|_| media == Media::Video).and_then(|s| rate(&s["avg_frame_rate"]).or_else(|| rate(&s["r_frame_rate"]))).unwrap_or(0.0),
        poster,
    })
}

/// Where to seek for the frame showing at `ms`: a little before its start, because ffmpeg gives
/// the first frame at or after the time it is asked for, and the person saw the one before.
fn seek_to(clip: &Clip, ms: f64) -> f64 {
    let fps = if clip.fps > 0.0 { clip.fps } else { return ms / 1000.0 };
    ((ms / 1000.0 * fps + 1e-6).floor() - 0.25) / fps
}

/// The frame at `seconds` (or the picture itself), at most `width` across, as a PNG at `to`.
fn frame(engine: &Engine, path: &Path, seconds: Option<f64>, width: u32, to: &Path) -> Result<(), BusError> {
    let mut args: Vec<std::ffi::OsString> = Vec::new();
    if let Some(seconds) = seconds {
        args.extend(["-ss".into(), format!("{:.3}", seconds.max(0.0)).into()]);
    }
    args.extend(["-i".into(), path.as_os_str().into(), "-an".into(), "-frames:v".into(), "1".into(), "-vf".into(),
        format!("scale='min({width},iw)':-2").into(), "-pix_fmt".into(), "rgb24".into(), to.as_os_str().into()]);
    media::ffmpeg(engine, &args, "taking a picture of the clip")?;
    // Past the last frame ffmpeg succeeds and writes nothing.
    to.is_file().then_some(()).ok_or_else(|| BusError::unavailable("ask.frame", "no frame at that moment"))
}

/// The person's notes with pictures of their moments, in `dir`, a folder of the answer's own. What
/// cannot be drawn is left out: the words and the time must arrive whatever ffmpeg makes of the file.
pub fn notes(engine: &Engine, clip: &Clip, dir: &Path, asked: &[NoteIn]) -> Vec<Note> {
    if let Err(error) = std::fs::create_dir_all(dir) {
        tracing::warn!(%error, "the notes go without their pictures");
    }
    let next = std::sync::atomic::AtomicUsize::new(0);
    let done: Vec<std::sync::Mutex<Option<Note>>> = asked.iter().map(|_| Default::default()).collect();
    std::thread::scope(|scope| {
        for _ in 0..asked.len().min(4) {
            scope.spawn(|| loop {
                let n = next.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
                let Some(asked) = asked.get(n) else { return };
                *done[n].lock().unwrap_or_else(|e| e.into_inner()) = Some(note(engine, clip, dir, n + 1, asked));
            });
        }
    });
    done.into_iter().filter_map(|note| note.into_inner().unwrap_or_else(|e| e.into_inner())).collect()
}

fn note(engine: &Engine, clip: &Clip, dir: &Path, n: usize, asked: &NoteIn) -> Note {
    let at_ms = asked.at_ms.filter(|_| clip.media != Media::Picture).map(|at| at.clamp(0.0, clip.seconds * 1000.0));
    let marked = asked.spot.is_some() || !asked.strokes.is_empty();
    let mut pictures = Vec::new();
    let mut take = |name: &str, at: Option<f64>, draw: bool| {
        let to = dir.join(format!("note-{n}-{name}.png"));
        match frame(engine, Path::new(&clip.path), at.map(|ms| seek_to(clip, ms)), PICTURE_WIDTH, &to) {
            Ok(()) => {
                let drawn = draw && mark(&to, asked).inspect_err(|e| tracing::warn!(error = %e, "could not draw a note on its picture")).is_ok();
                pictures.push(Picture { path: to.display().to_string(), at_ms: at, drawn });
            }
            Err(error) => tracing::warn!(%error, "a note goes without one of its pictures"),
        }
    };
    match (clip.media, at_ms) {
        (Media::Video, Some(at)) => {
            // The last frame starts a frame before the end.
            let last = (clip.seconds * 1000.0 - 1000.0 / clip.fps.max(1.0)).max(0.0);
            let at = at.min(last);
            take("at", Some(at), marked);
            if at >= AROUND_MS {
                take("before", Some(at - AROUND_MS), false);
            }
            if at + AROUND_MS <= last {
                take("after", Some(at + AROUND_MS), false);
            }
        }
        (Media::Picture, _) if marked => take("at", None, true),
        _ => {}
    }
    Note {
        text: asked.text.trim().to_string(),
        at_ms,
        frame: at_ms.filter(|_| clip.fps > 0.0).map(|ms| (ms / 1000.0 * clip.fps + 1e-6).floor() as u64),
        spot: asked.spot,
        strokes: asked.strokes.clone(),
        pictures,
    }
}

/// Draw a note's strokes and its spot onto the PNG at `path`: white with a dark edge, which reads
/// on any picture.
fn mark(path: &Path, note: &NoteIn) -> anyhow::Result<()> {
    let mut reader = png::Decoder::new(std::io::BufReader::new(std::fs::File::open(path)?)).read_info()?;
    let mut pixels = vec![0; reader.output_buffer_size().ok_or_else(|| anyhow::anyhow!("a picture too large"))?];
    let info = reader.next_frame(&mut pixels)?;
    anyhow::ensure!(info.color_type == png::ColorType::Rgb && info.bit_depth == png::BitDepth::Eight, "not plain RGB");
    let (w, h) = (info.width as f64, info.height as f64);
    let thick = (w / 330.0).max(2.0);
    let mut lines: Vec<Vec<[f64; 2]>> = note.strokes.iter().map(|s| s.iter().map(|[x, y]| [x * w, y * h]).collect()).collect();
    if let Some([x, y]) = note.spot {
        // A ring where they clicked.
        let r = w / 60.0;
        lines.push((0..=24).map(|i| f64::from(i) / 24.0 * std::f64::consts::TAU).map(|a| [x * w + r * a.cos(), y * h + r * a.sin()]).collect());
    }
    for (radius, shade) in [(thick + 1.5, 0u8), (thick / 2.0 + 0.5, 255)] {
        for line in &lines {
            let mut dot = |x: f64, y: f64| {
                for py in (y - radius).floor().max(0.0) as i64..=(y + radius).ceil().min(h - 1.0) as i64 {
                    for px in (x - radius).floor().max(0.0) as i64..=(x + radius).ceil().min(w - 1.0) as i64 {
                        if (px as f64 - x).hypot(py as f64 - y) <= radius {
                            let at = (py as usize * info.width as usize + px as usize) * 3;
                            pixels[at..at + 3].fill(shade);
                        }
                    }
                }
            };
            if let [[x, y]] = line[..] {
                dot(x, y);
            }
            for pair in line.windows(2) {
                let ([ax, ay], [bx, by]) = (pair[0], pair[1]);
                let steps = ((bx - ax).hypot(by - ay) / (radius / 2.0)).ceil().max(1.0) as usize;
                for i in 0..=steps {
                    let t = i as f64 / steps as f64;
                    dot(ax + (bx - ax) * t, ay + (by - ay) * t);
                }
            }
        }
    }
    let mut encoder = png::Encoder::new(std::io::BufWriter::new(std::fs::File::create(path)?), info.width, info.height);
    encoder.set_color(png::ColorType::Rgb);
    encoder.set_depth(png::BitDepth::Eight);
    encoder.write_header()?.write_image_data(&pixels)?;
    Ok(())
}

/// A moment as a player shows it: `0:36.8`.
pub fn clock(ms: f64) -> String {
    let tenths = (ms.max(0.0) / 100.0).floor() as u64;
    format!("{}:{:02}.{}", tenths / 600, tenths / 10 % 60, tenths % 10)
}

/// What the session that asked is told: the answer in full, so a short one needs no call.
pub fn told(ask: &Ask, answer: &Answer) -> String {
    let said = match (ask.kind, answer.chosen.as_deref(), answer.yes) {
        (Kind::Review, _, Some(true)) if answer.notes.is_empty() => "it looks good".to_string(),
        (Kind::Review, _, yes) => {
            let notes = format!("{} note{}", answer.notes.len(), if answer.notes.len() == 1 { "" } else { "s" });
            if yes == Some(true) { format!("it looks good, with {notes}") } else { notes }
        }
        (Kind::Pick, Some(chosen), _) => format!("version {}, {chosen}", answer.choice.unwrap_or(0)),
        (Kind::Pick, None, _) => "none of these".to_string(),
        (Kind::Question, Some(chosen), _) => chosen.to_string(),
        (Kind::Question, None, Some(yes)) => if yes { "yes" } else { "no" }.to_string(),
        (Kind::Question, None, None) => "neither yes nor no; read their words".to_string(),
    };
    let mut out = format!("[Relay] The person answered \"{}\" (ask {}): {said}.", ask.title, ask.id);
    if let Some(note) = &answer.note {
        out.push_str(&format!(" They added: \"{note}\""));
    }
    for (n, note) in answer.notes.iter().enumerate() {
        let at = note.at_ms.map(|ms| format!(" at {}", clock(ms))).unwrap_or_default();
        let frame = note.frame.map(|f| format!(" (frame {f})")).unwrap_or_default();
        let text = if note.text.is_empty() { "marked on the picture, no words".to_string() } else { format!("\"{}\"", note.text) };
        out.push_str(&format!("\nNote {}{at}{frame}: {text}", n + 1));
        if let Some(picture) = note.pictures.first() {
            out.push_str(&format!(" Picture{}: {}", if picture.drawn { " with their drawing" } else { "" }, picture.path));
        }
    }
    if answer.notes.iter().any(|n| n.pictures.len() > 1) {
        out.push_str(&format!("\nOpen the pictures before you change anything; ask.get {{\"ask_id\":{}}} also gives half a second before and after each.", ask.id));
    }
    out
}

/// Give `text` to a session as soon as it can take it: typed at its prompt when it sleeps there,
/// which starts a turn, else as priority mail, which its hooks put before it at its next tool call
/// and a session that is not running reads when it resumes. On a thread of its own.
pub fn tell(engine: &Arc<Engine>, project_id: Id, session_id: Id, session: String, text: String) {
    let engine = engine.clone();
    let spawned = std::thread::Builder::new().name("relay-tell".into()).spawn(move || {
        if engine.wake(session_id, &text) {
            // It is the person's answer the session works on now: its end is theirs to hear of.
            if let Some(pty) = engine.pty(session_id) {
                pty.owe_ping();
            }
            return;
        }
        let sent = engine.system_write("ask.tell", None, Some(project_id), Some(session_id), json!({}), |tx, now| {
            let mail = crate::handlers::notes::send_system_priority(tx, project_id, &session, &text, None, now)?;
            let events = mail.map(|mail| serde_json::to_value(mail).bus().map(|mail| ("mailbox.new".to_string(), mail))).transpose()?;
            Ok(((), events.into_iter().collect()))
        });
        if let Err(error) = sent {
            tracing::warn!(session, %error, "an answer could not be mailed; ask.get still has it");
        }
    });
    if let Err(error) = spawned {
        tracing::warn!(%error, "could not start the thread that tells a session its answer");
    }
}

/// Remove the folders no question names: a removed project's, or one a crash left half made.
pub fn sweep(engine: &Engine) {
    let old = |meta: std::fs::Metadata| meta.modified().ok().and_then(|at| at.elapsed().ok()).is_some_and(|age| age.as_secs() > 24 * 60 * 60);
    for entry in std::fs::read_dir(engine.store.asks_dir()).into_iter().flatten().flatten() {
        let name = entry.file_name().to_string_lossy().into_owned();
        if !entry.metadata().is_ok_and(|meta| meta.is_dir() && old(meta)) {
            continue;
        }
        let named = engine.store.lock().prepare_cached("SELECT 1 FROM asks WHERE dir=?1").and_then(|mut stmt| stmt.exists([&name]));
        if matches!(named, Ok(false)) {
            let _ = std::fs::remove_dir_all(entry.path());
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_moment_reads_as_the_player_shows_it() {
        assert_eq!((clock(36_800.0), clock(62_449.0), clock(-3.0)), ("0:36.8".into(), "1:02.4".into(), "0:00.0".into()));
    }

    #[test]
    fn a_drawing_lands_where_it_was_drawn() {
        let dir = tempfile::tempdir().unwrap();
        let path = dir.path().join("p.png");
        let mut encoder = png::Encoder::new(std::fs::File::create(&path).unwrap(), 200, 100);
        encoder.set_color(png::ColorType::Rgb);
        encoder.write_header().unwrap().write_image_data(&[90; 200 * 100 * 3]).unwrap();
        // Off the edge too: a stroke that leaves the picture must not end the drawing.
        let note = NoteIn { text: String::new(), at_ms: None, spot: None, strokes: vec![vec![[0.5, 0.5], [0.75, 0.5]], vec![[0.9, 0.9], [1.4, 1.4]]] };
        mark(&path, &note).unwrap();
        let mut reader = png::Decoder::new(std::io::BufReader::new(std::fs::File::open(&path).unwrap())).read_info().unwrap();
        let mut pixels = vec![0; reader.output_buffer_size().unwrap()];
        reader.next_frame(&mut pixels).unwrap();
        let at = |x: usize, y: usize| pixels[(y * 200 + x) * 3];
        assert_eq!((at(120, 50), at(150, 50), at(120, 53), at(120, 60), at(60, 50)), (255, 255, 0, 90, 90));
    }
}

//! A video played inside the window, in Files and in a chat's card. At rest it is a poster: one
//! frame `ffmpeg` grabs at the width it is drawn, and nothing runs. Played, `ffmpeg` decodes it to
//! raw pixels at the width it is drawn (1280 at most) and `ffplay` sounds it, both begun together;
//! each picture is taken on the window's frame clock (`on_next_frame`) when its time has come, so
//! the decoder waits on the pipe for the window and never runs ahead. A seek begins both again at
//! the new time. Both are killed on pause, when the player is no longer drawn (its tab left, its
//! card scrolled away, its file closed or changed) and when it goes.
use std::cell::Cell;
use std::io::Read;
use std::path::{Path, PathBuf};
use std::process::{Child, Command, Stdio};
use std::rc::Rc;
use std::sync::Arc;
use std::sync::mpsc::{Receiver, TryRecvError, sync_channel};
use std::time::{Duration, Instant};

use gpui::{Bounds, Context, Div, EventEmitter, KeyDownEvent, MouseButton, MouseDownEvent, MouseMoveEvent, ObjectFit, Pixels, RenderImage, SharedString, Stateful, Task, Window, canvas, div, img, prelude::*, px, relative, rgb};
use serde_json::Value;

use crate::icons::icon;
use crate::theme::*;

/// The widest a video is decoded, whatever room it has.
pub const WIDEST: u32 = 1280;
/// How far the arrow keys move along a video, in seconds.
const STEP: f64 = 5.;

/// Whether a file is a video the player plays, by its ending: the ones the engine names
/// `video/*` (`file.read`).
pub fn is_video(path: &str) -> bool {
    let name = path.rsplit('/').next().unwrap_or(path);
    name.rsplit_once('.').is_some_and(|(_, ending)| matches!(ending.to_ascii_lowercase().as_str(), "mp4" | "m4v" | "webm" | "mov" | "mkv"))
}

/// What `ffprobe` says of a video: how long it lasts, its shape as it is shown (turned, and its
/// pixels made square), its frames a second and whether it has sound.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Probe {
    pub seconds: f64,
    pub across: u32,
    pub down: u32,
    pub fps: f64,
    pub sound: bool,
}

/// "30000/1001" as 29.97; "0/0" and nonsense as nothing.
fn ratio(words: &str) -> Option<f64> {
    let (top, bottom) = words.split_once(['/', ':']).unwrap_or((words, "1"));
    let (top, bottom) = (top.trim().parse::<f64>().ok()?, bottom.trim().parse::<f64>().ok()?);
    (top > 0. && bottom > 0.).then(|| top / bottom)
}

/// `ffprobe -of json`'s answer as a [`Probe`]: the first video stream's shape, and any audio one.
pub fn read_probe(got: &Value) -> Option<Probe> {
    let streams = got["streams"].as_array()?;
    let video = streams.iter().find(|stream| stream["codec_type"] == "video")?;
    let (w, h) = (video["width"].as_f64().filter(|w| *w > 0.)?, video["height"].as_f64().filter(|h| *h > 0.)?);
    // Pixels that are not square (a DVD's) are shown wider or narrower than they are stored.
    let w = w * video["sample_aspect_ratio"].as_str().and_then(ratio).unwrap_or(1.);
    // A phone's clip is stored on its side and turned when shown: `ffmpeg` turns it on decode.
    let turned = video["side_data_list"].as_array().into_iter().flatten().filter_map(|side| side["rotation"].as_f64())
        .chain(video["tags"]["rotate"].as_str().and_then(|turn| turn.parse().ok()))
        .any(|turn: f64| (turn.abs() as i64) % 180 == 90);
    let (w, h) = if turned { (h, w) } else { (w, h) };
    let seconds = got["format"]["duration"].as_str().or(video["duration"].as_str()).and_then(|s| s.parse::<f64>().ok()).filter(|s| s.is_finite() && *s > 0.).unwrap_or(0.);
    let fps = ["avg_frame_rate", "r_frame_rate"].iter().find_map(|key| video[*key].as_str().and_then(ratio)).filter(|fps| *fps <= 240.).unwrap_or(30.);
    let sound = streams.iter().any(|stream| stream["codec_type"] == "audio");
    Some(Probe { seconds, across: w.round() as u32, down: h.round() as u32, fps, sound })
}

/// The pixels a video is decoded at for `room` pixels across: no wider than the room, the video
/// or [`WIDEST`], at the video's shape, both sides even as the decoder's colours need.
pub fn shape(probe: &Probe, room: u32) -> (u32, u32) {
    let across = room.clamp(2, probe.across.clamp(2, WIDEST)) & !1;
    let down = ((across as f64 * probe.down as f64 / probe.across.max(1) as f64 / 2.).round() as u32).max(1) * 2;
    (across, down)
}

/// A time as a person reads it: 1:05, or 1:02:05 past the hour.
pub fn clock(seconds: f64) -> String {
    let whole = seconds.max(0.).floor() as u64;
    match whole / 3600 {
        0 => format!("{}:{:02}", whole / 60, whole % 60),
        hours => format!("{hours}:{:02}:{:02}", whole / 60 % 60, whole % 60),
    }
}

fn probe(file: &Path) -> Result<Probe, String> {
    let out = Command::new("ffprobe")
        .args(["-v", "error", "-of", "json", "-show_entries", "stream=codec_type,width,height,avg_frame_rate,r_frame_rate,sample_aspect_ratio,duration:stream_side_data=rotation:stream_tags=rotate:format=duration"])
        .arg(file).stdin(Stdio::null()).stderr(Stdio::null()).output()
        .map_err(|_| "Playing a video needs ffmpeg, which is not installed.".to_string())?;
    serde_json::from_slice(&out.stdout).ok().as_ref().and_then(read_probe).ok_or_else(|| "This video could not be read.".to_string())
}

/// The arguments `ffmpeg` decodes with, from `at` seconds, to raw pixels in the painter's order
/// (blue first) at `size`. One thread decodes up to 1080p at 60 frames a second: dinnerD.mp4
/// (1600 by 900) took 12.4% of a core at 640 wide with the threads `ffmpeg` picks and 9.5% with
/// one, which keeps up. Shrunk by area, which reads better than bilinear and took 8.1%.
fn decoding(file: &Path, at: f64, size: (u32, u32), probe: &Probe) -> Vec<String> {
    let mut args: Vec<String> = ["-nostdin", "-v", "error"].map(String::from).to_vec();
    if probe.across as f64 * probe.down as f64 * probe.fps <= 1920. * 1080. * 60. {
        args.extend(["-threads".into(), "1".into()]);
    }
    if at > 0. {
        args.extend(["-ss".into(), format!("{at:.3}")]);
    }
    args.extend(["-i".into(), file.to_string_lossy().into_owned(), "-an".into(), "-sn".into(), "-dn".into()]);
    args.extend(["-vf".into(), format!("scale={}:{}:flags=area", size.0, size.1), "-f".into(), "rawvideo".into(), "-pix_fmt".into(), "bgra".into()]);
    args
}

/// One frame at `at` seconds, at `size`: a poster, or where a seek left a held video.
fn grab(file: &Path, at: f64, size: (u32, u32), probe: &Probe) -> Option<Arc<RenderImage>> {
    let mut args = decoding(file, at, size, probe);
    // No grab outlives its use, whatever the file: ten seconds of the processor at most.
    args.splice(3..3, ["-timelimit".to_string(), "10".to_string()]);
    args.extend(["-frames:v".into(), "1".into(), "pipe:1".into()]);
    let out = Command::new("ffmpeg").args(&args).stdin(Stdio::null()).stderr(Stdio::null()).output().ok()?;
    picture(out.stdout, size)
}

fn picture(bytes: Vec<u8>, size: (u32, u32)) -> Option<Arc<RenderImage>> {
    let pixels = image::RgbaImage::from_raw(size.0, size.1, bytes)?;
    Some(Arc::new(RenderImage::new(vec![image::Frame::new(pixels)])))
}

/// A child that dies with the window, crash and all: `ffplay` would otherwise sound on to the
/// end of the clip. Spawned on the window's thread, which lives as long as the window does.
fn tied(command: &mut Command) -> &mut Command {
    #[cfg(target_os = "linux")]
    unsafe {
        use std::os::unix::process::CommandExt as _;
        command.pre_exec(|| {
            libc::prctl(libc::PR_SET_PDEATHSIG, libc::SIGKILL);
            Ok(())
        });
    }
    command
}

/// Where a player's `ffmpeg` and `ffplay` say what went wrong: the window's own standard error with
/// `V5_TIMES` set in its environment, else nowhere.
fn said() -> Stdio {
    if std::env::var_os("V5_TIMES").is_some() { Stdio::inherit() } else { Stdio::null() }
}

/// What sounds a video from `at` seconds: no window, no picture, gone when it ends.
fn sounding(file: &Path, at: f64) -> std::io::Result<Child> {
    tied(Command::new("ffplay").args(["-nodisp", "-vn", "-autoexit", "-loglevel", "quiet", "-ss", &format!("{at:.3}")]).arg(file))
        .stdin(Stdio::null()).stdout(Stdio::null()).stderr(said()).spawn()
}

/// A video that plays: its decoder and its sound, and the frames read from the one on a thread
/// of their own. Killed and waited for when dropped.
struct Run {
    picture: Child,
    sound: Option<Child>,
    frames: Receiver<Vec<u8>>,
    size: (u32, u32),
    /// Where in the video it began, and when its first frame came: the clock both keep.
    from: f64,
    began: Option<Instant>,
    /// Frames taken since it began.
    taken: u64,
    fps: f64,
    /// When the window's frame clock last ticked for it: it stops when the window is hidden.
    ticked: Instant,
    _watch: Option<Task<()>>,
}

impl Run {
    fn begin(file: &Path, from: f64, size: (u32, u32), probe: &Probe, sound: bool) -> std::io::Result<Run> {
        let mut args = decoding(file, from, size, probe);
        args.push("pipe:1".into());
        let mut picture = tied(Command::new("ffmpeg").args(&args)).stdin(Stdio::null()).stdout(Stdio::piped()).stderr(said()).spawn()?;
        let out = picture.stdout.take().expect("a piped stdout");
        // Two frames ahead at most: the decoder waits on the pipe for the window.
        let (send, frames) = sync_channel(2);
        let bytes = size.0 as u64 * size.1 as u64 * 4;
        let _ = std::thread::Builder::new().name("video".into()).spawn(move || {
            let mut out = out;
            loop {
                // Read into room not yet written: nothing is zeroed only to be written over.
                let mut frame = Vec::with_capacity(bytes as usize);
                let whole = (&mut out).take(bytes).read_to_end(&mut frame).is_ok_and(|read| read as u64 == bytes);
                if !whole || send.send(frame).is_err() {
                    return;
                }
            }
        });
        let sound = if sound { sounding(file, from).ok() } else { None };
        Ok(Run { picture, sound, frames, size, from, began: None, taken: 0, fps: probe.fps, ticked: Instant::now(), _watch: None })
    }

    /// Where in the video the frame shown is.
    fn at(&self) -> f64 {
        self.from + self.taken.saturating_sub(1) as f64 / self.fps
    }
}

impl Drop for Run {
    fn drop(&mut self) {
        for child in std::iter::once(&mut self.picture).chain(self.sound.as_mut()) {
            let _ = child.kill();
            let _ = child.wait();
        }
    }
}

/// It began or stopped playing: a card is wider while it has played.
pub struct Played(pub bool);
/// It has a poster now: the chat counts the pictures it holds.
pub struct Postered;

pub struct Player {
    pub file: PathBuf,
    /// In a card: the bar shows once it has played, and the card has the key to the machine's
    /// own player. In Files the bar is always there, with that key.
    compact: bool,
    /// How wide it plays, in points, when its owner says (a card): else the room it is drawn in.
    plays_at: Option<f32>,
    room: Rc<Cell<Option<Bounds<Pixels>>>>,
    slider: Rc<Cell<Option<Bounds<Pixels>>>>,
    probe: Option<Probe>,
    poster: Option<Arc<RenderImage>>,
    /// The frame shown in the poster's place: the one playing, or where a seek left it.
    still: Option<Arc<RenderImage>>,
    at: f64,
    /// It has played or been moved along: a card shows its bar from then.
    pub started: bool,
    muted: bool,
    run: Option<Run>,
    reading: bool,
    /// Told to draw a new frame and not drawn since: it is out of view, and stops.
    asked: bool,
    /// The slider is held, and whether it played when it was pressed.
    held: Option<bool>,
    ended: bool,
    why: Option<SharedString>,
    /// Counts what it gave back: a read begun before is dropped when it lands.
    reads: u64,
    /// Counts its runs: a tick asked for by one stopped since ends there. Played again before
    /// that tick came, the two would tick in one frame, and the second take the first's frame,
    /// not drawn yet, for one out of view.
    runs: u64,
    /// Whether it holds a picture: what the card counts among its own.
    pub holds: Rc<Cell<bool>>,
}

impl EventEmitter<Played> for Player {}
impl EventEmitter<Postered> for Player {}

impl Player {
    pub fn new(file: PathBuf, compact: bool, plays_at: Option<f32>) -> Self {
        Player {
            file, compact, plays_at, room: Rc::default(), slider: Rc::default(), probe: None, poster: None, still: None, at: 0., started: false, muted: false,
            run: None, reading: false, asked: false, held: None, ended: false, why: None, reads: 0, runs: 0, holds: Rc::default(),
        }
    }

    pub fn playing(&self) -> bool {
        self.run.is_some()
    }

    /// Pixels across it is drawn: its owner's width when it set one, else its room.
    fn across(&self, window: &Window) -> Option<u32> {
        let points = self.plays_at.or_else(|| self.room.get().map(|room| f32::from(room.size.width)))?;
        Some((points * window.scale_factor()).round() as u32)
    }

    /// Reads what it is and grabs its poster, once its room is known.
    fn read(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        if self.reading || self.poster.is_some() || self.why.is_some() {
            return;
        }
        let Some(room) = self.room.get() else {
            // Its room is measured as it is first drawn: read on the next frame.
            let this = cx.entity().downgrade();
            window.on_next_frame(move |_, cx| {
                this.update(cx, |_, cx| cx.notify()).ok();
            });
            return;
        };
        // Laid out with no room: read when it is drawn with some.
        let room = (f32::from(room.size.width) * window.scale_factor()).round() as u32;
        if room <= 1 {
            return;
        }
        self.reading = true;
        let (file, known, reads) = (self.file.clone(), self.probe, self.reads);
        cx.spawn_in(window, async move |this, cx| {
            let got = cx.background_executor().spawn(async move {
                let probe = known.map_or_else(|| probe(&file), Ok)?;
                // A little way in: a clip's first frame is often black.
                let at = (probe.seconds * 0.1).min(1.);
                Ok::<_, String>((probe, grab(&file, at, shape(&probe, room), &probe)))
            }).await;
            this.update_in(cx, |player, window, cx| {
                player.reading = false;
                if player.reads != reads {
                    return;
                }
                match got {
                    Ok((probe, poster)) => {
                        player.probe = Some(probe);
                        if poster.is_none() {
                            player.why = Some("This video could not be read.".into());
                        }
                        player.set(poster, None, window);
                        cx.emit(Postered);
                    }
                    Err(why) => player.why = Some(why.into()),
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Puts a picture in place of the poster or of the frame shown, giving the old one back.
    fn set(&mut self, poster: Option<Arc<RenderImage>>, still: Option<Arc<RenderImage>>, window: &mut Window) {
        if let Some(poster) = poster
            && let Some(old) = self.poster.replace(poster)
        {
            let _ = window.drop_image(old);
        }
        if let Some(still) = still
            && let Some(old) = self.still.replace(still)
        {
            let _ = window.drop_image(old);
        }
        self.holds.set(self.poster.is_some() || self.still.is_some());
    }

    pub fn play(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let (Some(probe), Some(across), None) = (self.probe, self.across(window), &self.run) else { return };
        if self.ended || self.at >= probe.seconds - 0.05 {
            self.at = 0.;
        }
        let size = shape(&probe, across);
        match Run::begin(&self.file, self.at, size, &probe, probe.sound && !self.muted) {
            Ok(mut run) => {
                // The frame clock does not tick while the window is hidden: then it stops.
                run._watch = Some(cx.spawn(async move |this, cx| loop {
                    cx.background_executor().timer(Duration::from_millis(500)).await;
                    let gone = this.update(cx, |player, cx| {
                        if player.run.as_ref().is_some_and(|run| run.ticked.elapsed() > Duration::from_secs(1)) {
                            player.stop(cx);
                        }
                        player.run.is_none()
                    });
                    if gone.unwrap_or(true) {
                        return;
                    }
                }));
                self.run = Some(run);
                self.runs += 1;
                (self.started, self.ended, self.asked, self.why) = (true, false, false, None);
                cx.emit(Played(true));
                self.tick_next(window, cx);
            }
            Err(_) => self.why = Some("Playing a video needs ffmpeg, which is not installed.".into()),
        }
        cx.notify();
    }

    /// Stops what plays and gives back what it held; the frame shown stays.
    pub fn stop(&mut self, cx: &mut Context<Self>) {
        if self.run.take().is_some() {
            crate::design::give_back();
            cx.emit(Played(false));
            cx.notify();
        }
    }

    fn toggle(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        if self.playing() { self.stop(cx) } else { self.play(window, cx) }
    }

    /// Goes to `to` seconds: one that plays begins again there, one held shows the frame there.
    fn seek(&mut self, to: f64, plays: bool, window: &mut Window, cx: &mut Context<Self>) {
        let Some(probe) = self.probe else { return };
        self.stop(cx);
        (self.at, self.ended, self.started) = (to.clamp(0., probe.seconds), false, true);
        // Let go at its end, it has ended: played again, it begins from the start.
        let end = self.at >= probe.seconds - 0.05;
        if plays && !end {
            return self.play(window, cx);
        }
        self.ended = end;
        let Some(across) = self.across(window) else { return };
        let (file, at, size, reads) = (self.file.clone(), self.at.min(probe.seconds - 0.1).max(0.), shape(&probe, across), self.reads);
        cx.spawn_in(window, async move |this, cx| {
            let still = cx.background_executor().spawn(async move { grab(&file, at, size, &probe) }).await;
            this.update_in(cx, |player, window, cx| {
                // Played or moved again since: that frame is no longer the one wanted.
                if player.reads == reads && !player.playing() && (player.at - at).abs() < 0.2 {
                    player.set(None, still, window);
                    cx.notify();
                }
            }).ok();
        }).detach();
        cx.notify();
    }

    fn mute(&mut self, cx: &mut Context<Self>) {
        self.muted = !self.muted;
        let file = self.file.clone();
        if let Some(run) = &mut self.run {
            match (self.muted, run.sound.take()) {
                (true, Some(mut sound)) => {
                    let _ = sound.kill();
                    let _ = sound.wait();
                }
                (false, None) => run.sound = sounding(&file, run.at()).ok(),
                (_, sound) => run.sound = sound,
            }
        }
        cx.notify();
    }

    fn tick_next(&self, window: &mut Window, cx: &mut Context<Self>) {
        let (this, run) = (cx.entity().downgrade(), self.runs);
        window.on_next_frame(move |window, cx| {
            this.update(cx, |player, cx| if player.runs == run { player.tick(window, cx) }).ok();
        });
    }

    /// A tick of the window's frame clock while it plays: takes the frames whose time has come,
    /// the last of them shown, and asks for the next tick.
    fn tick(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let Some(run) = self.run.as_mut() else { return };
        // Told to draw its last frame and not drawn: nothing shows it any more.
        if self.asked {
            return self.stop(cx);
        }
        let now = Instant::now();
        run.ticked = now;
        let mut newest = None;
        let mut ended = false;
        loop {
            let due = run.began.map_or(0, |began| (now.duration_since(began).as_secs_f64() * run.fps) as u64);
            if run.began.is_some() && run.taken > due {
                break;
            }
            match run.frames.try_recv() {
                Ok(frame) => {
                    run.began.get_or_insert(now);
                    run.taken += 1;
                    newest = Some(frame);
                }
                Err(TryRecvError::Empty) => break,
                Err(TryRecvError::Disconnected) => {
                    ended = true;
                    break;
                }
            }
        }
        let (at, size) = (run.at(), run.size);
        if let Some(frame) = newest.and_then(|frame| picture(frame, size)) {
            self.at = at;
            self.set(None, Some(frame), window);
            self.asked = true;
            cx.notify();
        }
        if ended {
            self.ended = true;
            self.at = self.probe.map_or(self.at, |probe| probe.seconds);
            return self.stop(cx);
        }
        self.tick_next(window, cx);
    }

    /// Where along the slider the pointer is, as a time.
    fn along(&self, x: Pixels) -> Option<f64> {
        let (probe, bar) = (self.probe?, self.slider.get()?);
        Some(((x - bar.origin.x) / bar.size.width.max(px(1.))).clamp(0., 1.) as f64 * probe.seconds)
    }

    fn let_go(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        if let Some(plays) = self.held.take() {
            self.seek(self.at, plays, window, cx);
        }
    }

    /// The bar under it: play or pause, where it is, its time, sound, and the machine's player.
    fn bar(&self, cx: &mut Context<Self>) -> Div {
        let (playing, seconds) = (self.playing(), self.probe.map_or(0., |probe| probe.seconds));
        let share = if seconds > 0. { (self.at / seconds).clamp(0., 1.) as f32 } else { 0. };
        let tip = |words: &'static str| move |window: &mut Window, cx: &mut gpui::App| gpui_component::tooltip::Tooltip::new(words).build(window, cx);
        let along = self.slider.clone();
        div().w_full().h(px(36.)).flex_none().flex().items_center().gap(px(2.)).px(px(4.)).bg(rgb(CARD)).border_t_1().border_color(edge())
            .child(key("play", if playing { "pause" } else { "play" }).tooltip(tip(if playing { "Pause" } else { "Play" }))
                .on_click(cx.listener(|player, _, window, cx| {
                    cx.stop_propagation();
                    player.toggle(window, cx);
                })))
            .child(div().id("slider").flex_1().min_w_0().h(px(24.)).mx(px(6.)).flex().items_center().cursor_pointer().rounded(px(7.)).tab_index(0).focus_visible(ring)
                .child(div().relative().w_full().h(px(3.)).rounded_full().bg(rgb(SELECTED))
                    .child(canvas(move |bounds, _, _| along.set(Some(bounds)), |_, _, _, _| {}).absolute().size_full())
                    .child(div().absolute().left_0().top_0().h_full().rounded_full().bg(rgb(INK2)).w(relative(share)))
                    .child(div().absolute().top(px(-3.5)).left(relative(share)).ml(px(-5.)).size(px(10.)).rounded_full().bg(rgb(INK))))
                .on_mouse_down(MouseButton::Left, cx.listener(|player, event: &MouseDownEvent, _, cx| {
                    cx.stop_propagation();
                    let Some(to) = player.along(event.position.x) else { return };
                    player.held = Some(player.playing());
                    player.stop(cx);
                    (player.at, player.started) = (to, true);
                    cx.notify();
                }))
                .on_mouse_up(MouseButton::Left, cx.listener(|player, _, window, cx| player.let_go(window, cx)))
                .on_mouse_up_out(MouseButton::Left, cx.listener(|player, _, window, cx| player.let_go(window, cx)))
                .on_key_down(cx.listener(|player, event: &KeyDownEvent, window, cx| {
                    let by = match event.keystroke.key.as_str() { "left" => -STEP, "right" => STEP, _ => return };
                    cx.stop_propagation();
                    let plays = player.playing();
                    player.seek(player.at + by, plays, window, cx);
                })))
            .child(div().flex_none().mr(px(4.)).font_family(MONO).text_size(px(11.)).text_color(rgb(INK3)).child(SharedString::from(format!("{} / {}", clock(self.at), clock(seconds)))))
            .children(self.probe.is_some_and(|probe| probe.sound).then(|| key("mute", if self.muted { "volume-x" } else { "volume" }).tooltip(tip(if self.muted { "Sound on" } else { "Mute" }))
                .on_click(cx.listener(|player, _, _, cx| {
                    cx.stop_propagation();
                    player.mute(cx);
                }))))
            .children((!self.compact).then(|| key("own", "external-link").tooltip(tip("Open in player"))
                .on_click(cx.listener(|player, _, _, cx| {
                    cx.stop_propagation();
                    player.stop(cx);
                    crate::cards::open(player.file.clone(), cx);
                }))))
    }
}

/// A key of the player's bar: an icon, the keyboard's ring inside its edge.
fn key(id: &'static str, glyph: &'static str) -> Stateful<Div> {
    div().id(id).size(px(28.)).flex().flex_none().items_center().justify_center().rounded(px(7.)).cursor_pointer()
        .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).hover(|key| key.bg(rgb(HOVER)))
        .child(icon(glyph, 14, INK))
}

impl Render for Player {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        self.asked = false;
        self.read(window, cx);
        let shown = self.still.clone().or_else(|| self.poster.clone());
        let room = self.room.clone();
        // In a card the picture fills the plate; in Files it is the video's shape, its bar right
        // under it, and shrinks to what room the panel has.
        let picture = div().id("picture").relative().min_h_0().w_full().bg(rgb(GROUND)).flex().items_center().justify_center().overflow_hidden().cursor_pointer()
            .map(|picture| match self.probe.filter(|_| !self.compact) {
                Some(probe) => picture.flex_shrink_1().aspect_ratio(probe.across as f32 / probe.down.max(1) as f32),
                None => picture.flex_1(),
            })
            .child(canvas(move |bounds, _, _| room.set(Some(bounds)), |_, _, _, _| {}).absolute().size_full())
            .children(shown.map(|shown| img(shown).size_full().object_fit(ObjectFit::Contain)))
            .children(self.why.clone().map(|why| div().absolute().px(px(24.)).text_center().text_size(px(12.5)).text_color(rgb(INK3)).child(why)))
            // At rest, the key that plays it over the middle.
            .children((!self.playing() && self.why.is_none() && self.probe.is_some()).then(|| div().absolute().size(px(48.)).flex().items_center().justify_center()
                .rounded_full().bg(rgb(CARD)).border_1().border_color(edge2()).child(icon("play", 18, INK))))
            .on_click(cx.listener(|player, _, window, cx| {
                cx.stop_propagation();
                player.toggle(window, cx);
            }));
        // A press in it is its own, never the card's around it nor a selection of the chat's.
        div().id("player").size_full().flex().flex_col()
            .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())
            .on_mouse_move(cx.listener(|player, event: &MouseMoveEvent, _, cx| {
                if player.held.is_some() && let Some(to) = player.along(event.position.x) {
                    player.at = to;
                    cx.notify();
                }
            }))
            .child(picture)
            .when(!self.compact || self.started, |player| player.child(self.bar(cx)))
    }
}

impl Drop for Player {
    fn drop(&mut self) {
        if self.run.take().is_some() {
            crate::design::give_back();
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    #[test]
    fn a_video_is_known_by_its_ending() {
        assert!(is_video("Saved/Film/dinnerD.mp4") && is_video("clip.MOV") && is_video("a.webm") && is_video("b.mkv") && is_video("c.m4v"));
        assert!(!is_video("notes.md") && !is_video("mp4") && !is_video("dir.mp4/readme") && !is_video("shot.gif"));
    }

    #[test]
    fn a_probe_reads_its_shape_turned_and_squared() {
        let got = json!({"streams": [
            {"codec_type": "video", "width": 1600, "height": 900, "avg_frame_rate": "30/1", "r_frame_rate": "30/1", "sample_aspect_ratio": "1:1"},
            {"codec_type": "audio", "avg_frame_rate": "0/0"}], "format": {"duration": "70.400000"}});
        assert_eq!(read_probe(&got), Some(Probe { seconds: 70.4, across: 1600, down: 900, fps: 30., sound: true }));
        // A phone's clip stored on its side, with no sound, at NTSC's rate.
        let phone = json!({"streams": [{"codec_type": "video", "width": 1920, "height": 1080, "avg_frame_rate": "30000/1001",
            "side_data_list": [{"rotation": -90}]}], "format": {"duration": "3.5"}});
        let phone = read_probe(&phone).unwrap();
        assert_eq!((phone.across, phone.down, phone.sound, (phone.fps * 100.).round()), (1080, 1920, false, 2997.));
        // A DVD's pixels are wider than they are stored.
        let dvd = json!({"streams": [{"codec_type": "video", "width": 720, "height": 480, "avg_frame_rate": "0/0", "r_frame_rate": "25/1", "sample_aspect_ratio": "32:27"}]});
        assert_eq!(read_probe(&dvd).map(|dvd| (dvd.across, dvd.down, dvd.fps, dvd.seconds)), Some((853, 480, 25., 0.)));
        assert_eq!(read_probe(&json!({"streams": [{"codec_type": "audio"}]})), None);
    }

    #[test]
    fn a_video_is_decoded_no_wider_than_its_room_the_video_or_the_most() {
        let probe = Probe { seconds: 70.4, across: 1600, down: 900, fps: 30., sound: true };
        assert_eq!((shape(&probe, 640), shape(&probe, 1280), shape(&probe, 2560), shape(&probe, 641)), ((640, 360), (1280, 720), (1280, 720), (640, 360)));
        let small = Probe { across: 320, down: 241, ..probe };
        assert_eq!(shape(&small, 1280), (320, 242));
    }

    #[test]
    fn a_time_reads_as_minutes_and_seconds() {
        assert_eq!((clock(0.), clock(65.9), clock(70.4), clock(3725.), clock(-1.)), ("0:00".into(), "1:05".into(), "1:10".into(), "1:02:05".into(), "0:00".into()));
    }
}

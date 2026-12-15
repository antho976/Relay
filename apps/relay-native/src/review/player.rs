//! A clip that can be stopped on a frame. GStreamer plays it and hands over each frame with its
//! own time, so the time a note is given is the time of the picture on screen; it also plays
//! slowly, which GtkMediaStream cannot.

use gst::prelude::*;
use gstreamer as gst;
use gstreamer_app as gst_app;
use gtk4 as gtk;
use std::cell::{Cell, RefCell};
use std::rc::{Rc, Weak};
use std::time::Duration;

/// Larger frames are shown scaled down to this: a 4K clip at full size is 2 GB/s of copies.
const FRAME_MAX: i32 = 2560;

struct Frame {
    texture: gtk::gdk::Texture,
    at: f64,
    /// Got ready while paused, rather than shown in its turn.
    preroll: bool,
}

type Told = Box<dyn Fn()>;

pub struct Player {
    line: gst::Element,
    pub picture: gtk::Picture,
    /// Milliseconds, as are all times here.
    pub length: f64,
    pub fps: f64,
    at: Cell<f64>,
    rate: Cell<f64>,
    playing: Cell<bool>,
    muted: Cell<bool>,
    pub looped: Cell<bool>,
    /// A seek is under way, and where to go when it is done if the person asked again meanwhile.
    seeking: Cell<bool>,
    wanted: Cell<Option<f64>>,
    /// The next frame got ready in a pause is the one to show: the first, or a seek's. After a
    /// plain pause it is the frame after the one on screen, and stays unseen.
    fresh: Cell<bool>,
    ready: Cell<bool>,
    watch: RefCell<Option<gst::bus::BusWatchGuard>>,
    changed: RefCell<Option<Told>>,
    ended: RefCell<Option<Told>>,
    pub failed: RefCell<Option<String>>,
}

impl Player {
    pub fn open(path: &str, length: f64, fps: f64, sound_only: bool) -> Result<Rc<Player>, String> {
        let made = |what: &str| format!("This clip cannot be played here: {what}");
        gst::init().map_err(|e| made(&e.to_string()))?;
        let uri = glib::filename_to_uri(path, None).map_err(|e| made(&e.to_string()))?;
        let line = gst::ElementFactory::make("playbin3").property("uri", uri.as_str()).build().map_err(|e| made(&e.to_string()))?;
        // Slowed speech keeps its pitch.
        if let Ok(tempo) = gst::ElementFactory::make("scaletempo").build() {
            line.set_property("audio-filter", &tempo);
        }
        if std::env::var_os("RELAY_NATIVE_SCREENSHOT").is_some() {
            if let Ok(silent) = gst::ElementFactory::make("fakesink").property("sync", true).build() {
                line.set_property("audio-sink", &silent);
            }
        }
        let (send, frames) = async_channel::bounded::<Frame>(1);
        let caps = gst::Caps::builder("video/x-raw").field("format", "BGRx")
            .field("width", gst::IntRange::new(1, FRAME_MAX)).field("height", gst::IntRange::new(1, FRAME_MAX))
            .field("pixel-aspect-ratio", gst::Fraction::new(1, 1)).build();
        let (shown, ready) = (send.clone(), send);
        let sink = gst_app::AppSink::builder().caps(&caps).max_buffers(2).drop(true).build();
        sink.set_callbacks(gst_app::AppSinkCallbacks::builder()
            .new_sample(move |sink| {
                let frame = sink.pull_sample().ok().and_then(|s| frame(&s, false));
                // A frame not yet drawn gives way to the newer one.
                if let Some(frame) = frame { let _ = shown.force_send(frame); }
                Ok(gst::FlowSuccess::Ok)
            })
            .new_preroll(move |sink| {
                let frame = sink.pull_preroll().ok().and_then(|s| frame(&s, true));
                if let Some(frame) = frame { let _ = ready.force_send(frame); }
                Ok(gst::FlowSuccess::Ok)
            })
            .build());
        line.set_property("video-sink", &sink);

        let picture = gtk::Picture::new();
        picture.set_content_fit(gtk::ContentFit::Fill);
        picture.set_can_shrink(true);
        let player = Rc::new(Player {
            line, picture, length, fps,
            at: Cell::new(0.0), rate: Cell::new(1.0), playing: Cell::new(false), muted: Cell::new(false), looped: Cell::new(false),
            seeking: Cell::new(true), wanted: Cell::new(None), fresh: Cell::new(true), ready: Cell::new(false),
            watch: RefCell::default(), changed: RefCell::default(), ended: RefCell::default(), failed: RefCell::default(),
        });
        let weak = Rc::downgrade(&player);
        glib::spawn_future_local(async move {
            while let Ok(frame) = frames.recv().await {
                let Some(player) = weak.upgrade() else { return };
                player.show(frame);
            }
        });
        let weak = Rc::downgrade(&player);
        let watch = player.line.bus().and_then(|bus| bus.add_watch_local(move |_, message| {
            if let Some(player) = weak.upgrade() { player.heard(message); }
            glib::ControlFlow::Continue
        }).ok());
        *player.watch.borrow_mut() = watch;
        if sound_only { player.tick(Rc::downgrade(&player)); }
        player.line.set_state(gst::State::Paused).map_err(|e| made(&e.to_string()))?;
        Ok(player)
    }

    /// Nothing draws a sound: its time is asked for while it plays.
    fn tick(&self, weak: Weak<Player>) {
        glib::timeout_add_local(Duration::from_millis(50), move || {
            let Some(player) = weak.upgrade() else { return glib::ControlFlow::Break };
            if player.playing.get() && !player.seeking.get() {
                if let Some(at) = player.line.query_position::<gst::ClockTime>() {
                    player.at.set((at.nseconds() as f64 / 1e6).min(player.length));
                    player.tell();
                }
            }
            glib::ControlFlow::Continue
        });
    }

    fn show(&self, frame: Frame) {
        if frame.preroll && !self.fresh.replace(false) {
            return;
        }
        self.picture.set_paintable(Some(&frame.texture));
        // On the way to a moment asked for, the time is already that moment's.
        if !self.seeking.get() || frame.preroll {
            if self.wanted.get().is_none() { self.at.set(frame.at.clamp(0.0, self.length)); }
            self.tell();
        }
    }

    fn heard(&self, message: &gst::Message) {
        match message.view() {
            gst::MessageView::AsyncDone(_) => {
                self.ready.set(true);
                self.seeking.set(false);
                if let Some(at) = self.wanted.take() { self.go(at); }
                self.tell();
            }
            gst::MessageView::Eos(_) => {
                if let Some(ended) = self.ended.borrow().as_ref() { return ended(); }
                if self.looped.get() { self.seek(0.0) } else { self.pause() }
            }
            gst::MessageView::Error(error) => {
                tracing::warn!(error = %error.error(), debug = ?error.debug(), "a clip stopped playing");
                *self.failed.borrow_mut() = Some(format!("This clip cannot be played here: {}", error.error()));
                self.playing.set(false);
                self.tell();
            }
            _ => {}
        }
    }

    fn tell(&self) {
        if let Some(changed) = self.changed.borrow().as_ref() { changed(); }
    }
    /// Called whenever its time or state moved.
    pub fn connect_changed(&self, f: impl Fn() + 'static) { *self.changed.borrow_mut() = Some(Box::new(f)); }
    /// Called at its end, in place of pausing there or starting over.
    pub fn connect_ended(&self, f: impl Fn() + 'static) { *self.ended.borrow_mut() = Some(Box::new(f)); }

    pub fn at(&self) -> f64 { self.at.get() }
    pub fn is_playing(&self) -> bool { self.playing.get() }
    /// Its first frame is up.
    pub fn is_ready(&self) -> bool { self.ready.get() }

    pub fn play(&self) {
        // From the end, again from the start.
        if self.at.get() >= self.length - 1500.0 / self.fps.max(10.0) { self.seek(0.0); }
        self.playing.set(true);
        let _ = self.line.set_state(gst::State::Playing);
        self.tell();
    }
    pub fn pause(&self) {
        self.playing.set(false);
        let _ = self.line.set_state(gst::State::Paused);
        self.tell();
    }
    pub fn toggle(&self) {
        if self.playing.get() { self.pause() } else { self.play() }
    }
    pub fn seek(&self, at: f64) {
        let at = at.clamp(0.0, (self.length - 500.0 / self.fps.max(1.0)).max(0.0));
        self.at.set(at);
        // Dragging along the timeline asks far more often than a clip can answer.
        if self.seeking.get() { self.wanted.set(Some(at)) } else { self.go(at) }
        self.tell();
    }
    fn go(&self, at: f64) {
        self.seeking.set(true);
        self.fresh.set(true);
        let went = self.line.seek(self.rate.get(), gst::SeekFlags::FLUSH | gst::SeekFlags::ACCURATE,
            gst::SeekType::Set, gst::ClockTime::from_nseconds((at * 1e6) as u64), gst::SeekType::None, gst::ClockTime::NONE);
        if went.is_err() { self.seeking.set(false); }
    }
    /// `by` frames on (or back), landing in the middle of the frame: its edges belong to two.
    pub fn step(&self, by: i64) {
        if self.playing.get() { self.pause(); }
        self.seek(step(self.at.get(), self.fps, by));
    }
    pub fn set_rate(&self, rate: f64) {
        self.rate.set(rate);
        self.seek(self.at.get());
    }
    pub fn is_muted(&self) -> bool { self.muted.get() }
    pub fn set_muted(&self, muted: bool) {
        self.muted.set(muted);
        self.line.set_property("mute", muted);
        self.tell();
    }
}

impl Drop for Player {
    fn drop(&mut self) {
        self.watch.take();
        let _ = self.line.set_state(gst::State::Null);
    }
}

fn step(at: f64, fps: f64, by: i64) -> f64 {
    let fps = if fps > 0.0 { fps } else { 25.0 };
    (((at / 1000.0 * fps + 1e-6).floor() + by as f64).max(0.0) + 0.5) / fps * 1000.0
}

fn frame(sample: &gst::Sample, preroll: bool) -> Option<Frame> {
    let shape = sample.caps()?.structure(0)?;
    let (w, h) = (shape.get::<i32>("width").ok()?, shape.get::<i32>("height").ok()?);
    let buffer = sample.buffer_owned()?;
    let at = sample.segment()?.downcast_ref::<gst::ClockTime>()?.to_stream_time(buffer.pts())?;
    let bytes = buffer.into_mapped_buffer_readable().ok()?;
    let stride = bytes.size() / usize::try_from(h).ok().filter(|h| *h > 0)?;
    let texture = gtk::gdk::MemoryTexture::new(w, h, gtk::gdk::MemoryFormat::B8g8r8x8, &glib::Bytes::from_owned(bytes), stride);
    Some(Frame { texture: texture.upcast(), at: at.nseconds() as f64 / 1e6, preroll })
}

#[cfg(test)]
mod tests {
    use super::step;

    #[test]
    fn a_step_lands_inside_the_next_frame_and_never_before_the_first() {
        // 30 fps: frame 30 runs from 1000 to 1033.3 ms.
        assert!((step(1000.0, 30.0, 1) - 1050.0).abs() < 0.01);
        assert!((step(1050.0, 30.0, -1) - 1016.67).abs() < 0.01);
        assert!((step(5.0, 30.0, -1) - 16.67).abs() < 0.01);
    }
}

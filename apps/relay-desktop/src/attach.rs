//! Pictures in a chat: those held for a message not yet sent (pasted or dropped on the field,
//! shown small over it, sent as `chat.write`'s `pictures`), and a message's own made small to
//! draw. A pasted picture is a file of the window's until the engine has copied it into the
//! chat's folder. Nothing here is decoded or written on the window's thread, and what was made
//! small is given back when its page goes (`leave`).

use crate::icons::icon;
use crate::theme::*;
use gpui::{App, ClipboardEntry, Context, Entity, EventEmitter, ExternalPaths, ImageFormat, ObjectFit, RenderImage, Window, div, img, prelude::*, px, rgb};
use gpui_component::input::TextareaState;
use std::path::{Path, PathBuf};
use std::sync::Arc;
use std::sync::atomic::{AtomicU32, Ordering::Relaxed};

/// The most pictures one message carries (the engine's `MAX_PICTURES`).
const MOST: usize = 8;

/// The kinds a chat's agent reads as pictures. A path that is no text (a name in an old
/// archive's encoding) is none: the engine is sent paths as JSON strings.
pub fn is_picture(path: &Path) -> bool {
    path.to_str().is_some() && path.extension().and_then(|ext| ext.to_str()).is_some_and(|ext| matches!(ext.to_ascii_lowercase().as_str(), "png" | "jpg" | "jpeg" | "gif" | "webp"))
}

/// The most of a picture's file that is read. The path of a picture in a note or a reply is
/// anyone's to write (agents write both): one to `/dev/zero` would be read until memory ran out,
/// and a pipe would hold the thread reading it for good.
pub const MOST_READ: u64 = 64 << 20;

/// `path` opened, when it is a plain file of at most [`MOST_READ`] bytes. Opened without
/// waiting (a pipe's open waits for a writer) and looked at once open, so what is read is what was
/// looked at.
pub fn plain(path: &Path) -> Option<std::fs::File> {
    use std::os::unix::fs::OpenOptionsExt;
    let file = std::fs::OpenOptions::new().read(true).custom_flags(libc::O_NONBLOCK).open(path).ok()?;
    let meta = file.metadata().ok()?;
    (meta.is_file() && meta.len() <= MOST_READ).then_some(file)
}

/// A picture's file read whole, when it is [`plain`]. Off the window's thread.
pub fn read(path: &Path) -> Option<Vec<u8>> {
    use std::io::Read;
    let mut bytes = Vec::new();
    plain(path)?.take(MOST_READ + 1).read_to_end(&mut bytes).ok()?;
    (bytes.len() as u64 <= MOST_READ).then_some(bytes)
}

/// A picture's bytes decoded; `None` for one the decoder refuses or panics on. A panic on the
/// executor's thread would end the task the window waits on, and the window with it.
pub fn decoded(bytes: &[u8]) -> Option<image::DynamicImage> {
    std::panic::catch_unwind(|| image::load_from_memory(bytes).ok()).ok().flatten()
}

/// A picture's file made small enough to draw among words: at most `side` pixels either way.
/// It reads and decodes: off the window's thread.
pub fn small(path: &Path, side: u32) -> Option<Arc<RenderImage>> {
    Some(painted(decoded(&read(path)?)?.thumbnail(side, side)))
}

/// A picture's file made for a strip `tall` pixels high: that high, or as wide as the narrowest
/// plate asks (60 to 150) when it is a sliver, and never larger than it is. A whole message's
/// pictures cost what they show, not a fixed size. Off the window's thread, as [`small`].
pub fn strip(path: &Path, tall: u32) -> Option<Arc<RenderImage>> {
    let picture = decoded(&read(path)?)?;
    let (w, h) = (picture.width().max(1), picture.height().max(1));
    let scale = (tall as f32 / h as f32).max(tall as f32 * 0.4 / w as f32).min(1.);
    // A hair under, so a length that comes out whole does not round up to one more.
    let side = |length: u32| ((length as f32 * scale - 0.01).ceil() as u32).max(1);
    Some(painted(if scale < 1. { picture.thumbnail_exact(side(w), side(h)) } else { picture }))
}

/// A decoded picture as the window draws it.
fn painted(picture: image::DynamicImage) -> Arc<RenderImage> {
    let mut pixels = picture.into_rgba8();
    // The painter takes blue first.
    pixels.as_chunks_mut::<4>().0.iter_mut().for_each(|pixel| pixel.swap(0, 2));
    Arc::new(RenderImage::new(vec![image::Frame::new(pixels)]))
}

/// Files dropped on a field that are no pictures, named in its words a line each. What to say of
/// those whose name is no text, which cannot be written there without naming another file.
pub fn name(files: Vec<PathBuf>, field: &Entity<TextareaState>, window: &mut Window, cx: &mut App) -> Option<String> {
    let (named, unnamed): (Vec<_>, Vec<_>) = files.into_iter().partition(|path| path.to_str().is_some());
    if !named.is_empty() {
        let named = named.iter().map(|path| path.to_string_lossy()).collect::<Vec<_>>().join("\n");
        field.update(cx, |field, cx| {
            let words = field.value().to_string();
            field.set_value(if words.trim().is_empty() { named } else { format!("{}\n{named}", words.trim_end()) }, window, cx);
        });
    }
    match unnamed.len() {
        0 => None,
        1 => Some("A file was not taken: its name is not text. Rename it and drop it again.".into()),
        _ => Some("Files were not taken: their name is not text. Rename them and drop them again.".into()),
    }
}

/// Where a paste is written until it is sent: memory that goes with the login, else the
/// machine's temporary folder.
fn pasted_dir() -> PathBuf {
    std::env::var_os("XDG_RUNTIME_DIR").map_or_else(std::env::temp_dir, PathBuf::from).join("relay-v5")
}

/// One picture waiting to be sent.
pub struct One {
    pub path: PathBuf,
    /// The window wrote the file (a paste): it removes it once sent or taken off.
    ours: bool,
    small: Option<Arc<RenderImage>>,
}

impl One {
    /// The message went: the engine has its own copy.
    pub fn done(&self) {
        if self.ours {
            let _ = std::fs::remove_file(&self.path);
        }
    }
}

/// The pictures held over a field.
#[derive(Default)]
pub struct Held {
    pictures: Vec<One>,
    /// Pastes and drops still being read, off the window's thread.
    taking: usize,
}

/// What was pasted or dropped has been read, and is held (or was not a picture after all).
pub struct Taken;

impl EventEmitter<Taken> for Held {}

impl Held {
    /// Takes what the clipboard holds that is a picture. `false` when it holds none: the
    /// paste is words, and the field's.
    pub fn paste(&mut self, cx: &mut Context<Self>) -> bool {
        let Some(clip) = cx.read_from_clipboard() else { return false };
        let (mut pasted, mut files) = (Vec::new(), Vec::new());
        for entry in clip.entries() {
            match entry {
                ClipboardEntry::Image(picture) => {
                    let kind = match picture.format {
                        ImageFormat::Png => "png",
                        ImageFormat::Jpeg => "jpg",
                        ImageFormat::Gif => "gif",
                        ImageFormat::Webp => "webp",
                        _ => continue,
                    };
                    pasted.push((picture.bytes.clone(), kind));
                }
                ClipboardEntry::ExternalPaths(paths) => files.extend(paths.paths().iter().filter(|path| is_picture(path)).cloned()),
                ClipboardEntry::String(_) => {}
            }
        }
        if pasted.is_empty() && files.is_empty() {
            return false;
        }
        self.take(pasted, files, cx);
        true
    }

    /// Takes the pictures among files dropped on the field; the rest are answered, for the
    /// field to name in its words.
    pub fn dropped(&mut self, dropped: &ExternalPaths, cx: &mut Context<Self>) -> Vec<PathBuf> {
        self.files(dropped.paths().to_vec(), cx)
    }

    /// Takes the pictures among `files`, and gives back the rest.
    pub fn files(&mut self, files: Vec<PathBuf>, cx: &mut Context<Self>) -> Vec<PathBuf> {
        let (pictures, others): (Vec<PathBuf>, Vec<PathBuf>) = files.into_iter().partition(|path| is_picture(path));
        if !pictures.is_empty() {
            self.take(Vec::new(), pictures, cx);
        }
        others
    }

    fn take(&mut self, pasted: Vec<(Vec<u8>, &'static str)>, files: Vec<PathBuf>, cx: &mut Context<Self>) {
        static SERIAL: AtomicU32 = AtomicU32::new(0);
        let room = MOST.saturating_sub(self.pictures.len());
        self.taking += 1;
        cx.spawn(async move |this, cx| {
            // A read that panics (a picture the decoder chokes on) takes nothing, and is still
            // counted done: an Enter waiting on it would otherwise wait for good.
            let taken: Vec<One> = cx.background_executor().spawn(async move {
                std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
                    let dir = pasted_dir();
                    let written = pasted.into_iter().filter_map(|(bytes, kind)| {
                        use std::os::unix::fs::DirBuilderExt;
                        std::fs::DirBuilder::new().recursive(true).mode(0o700).create(&dir).ok()?;
                        let path = dir.join(format!("paste-{}-{}.{kind}", std::process::id(), SERIAL.fetch_add(1, Relaxed)));
                        std::fs::write(&path, bytes).ok()?;
                        Some((path, true))
                    });
                    written.chain(files.into_iter().map(|path| (path, false))).take(room)
                        .map(|(path, ours)| One { small: small(&path, 128), path, ours }).collect()
                })).unwrap_or_default()
            }).await;
            this.update(cx, |held, cx| {
                held.taking -= 1;
                // Two taken at once may hold more than a message carries: the last are let go.
                let room = MOST.saturating_sub(held.pictures.len());
                let mut taken = taken.into_iter();
                held.pictures.extend(taken.by_ref().take(room));
                taken.for_each(|one| one.done());
                cx.emit(Taken);
                cx.notify();
            }).ok();
        }).detach();
    }

    pub fn is_empty(&self) -> bool {
        self.pictures.is_empty()
    }

    /// A paste or a drop is still being read: a message sent now would go without it.
    pub fn taking(&self) -> bool {
        self.taking > 0
    }

    /// Hands over what is held, to send: the field shows none from here.
    pub fn send(&mut self, window: &mut Window, cx: &mut Context<Self>) -> Vec<One> {
        for one in &mut self.pictures {
            if let Some(small) = one.small.take() {
                let _ = window.drop_image(small);
            }
        }
        cx.notify();
        std::mem::take(&mut self.pictures)
    }

    /// A message was refused: its pictures are held again, first, as they were. Their small
    /// copies were given back when they were sent, so they are made again, off the window's thread.
    pub fn back(&mut self, pictures: Vec<One>, cx: &mut Context<Self>) {
        let paths: Vec<PathBuf> = pictures.iter().filter(|one| one.small.is_none()).map(|one| one.path.clone()).collect();
        self.pictures.splice(0..0, pictures);
        cx.notify();
        if paths.is_empty() {
            return;
        }
        cx.spawn(async move |this, cx| {
            let made: Vec<(PathBuf, Option<Arc<RenderImage>>)> = cx.background_executor().spawn(async move {
                paths.into_iter().map(|path| {
                    let made = small(&path, 128);
                    (path, made)
                }).collect()
            }).await;
            this.update(cx, |held, cx| {
                // One sent or taken off meanwhile has no plate to draw it on.
                for (path, made) in made {
                    if let Some(one) = held.pictures.iter_mut().find(|one| one.path == path && one.small.is_none()) {
                        one.small = made;
                    }
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    fn remove(&mut self, at: usize, window: &mut Window, cx: &mut Context<Self>) {
        if at < self.pictures.len() {
            let mut one = self.pictures.remove(at);
            if let Some(small) = one.small.take() {
                let _ = window.drop_image(small);
            }
            one.done();
            cx.notify();
        }
    }
}

impl Drop for Held {
    fn drop(&mut self) {
        self.pictures.iter().for_each(One::done);
    }
}

impl Render for Held {
    fn render(&mut self, _: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        let mut strip = div().w_full().flex().flex_wrap().gap(px(8.));
        if !self.pictures.is_empty() {
            strip = strip.px(px(8.)).pt(px(4.)).pb(px(6.));
        }
        for (at, one) in self.pictures.iter().enumerate() {
            // Its picture, or the plate it will be on while it is made small.
            let plate = div().size(px(56.)).rounded(px(8.)).bg(rgb(CONTROL)).border_1().border_color(edge()).overflow_hidden()
                .children(one.small.clone().map(|small| crate::theme::appears(crate::theme::named("held", &one.path.to_string_lossy()), img(small).size_full().object_fit(ObjectFit::Cover))));
            strip = strip.child(div().relative().flex_none().child(plate)
                .child(div().id(("off", at)).absolute().top(px(-6.)).right(px(-6.)).size(px(18.)).flex().items_center().justify_center().rounded_full().bg(rgb(SELECTED)).border_1().border_color(edge2())
                    .cursor_pointer().hover(|s| s.bg(rgb(HOVER))).child(icon("x", 10, INK))
                    .on_click(cx.listener(move |held, _, window, cx| held.remove(at, window, cx)))));
        }
        strip
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_picture_is_known_by_its_kind_and_made_small_within_its_side() {
        assert!(is_picture(Path::new("/shots/Screenshot 1.PNG")) && is_picture(Path::new("a.webp")));
        assert!(!is_picture(Path::new("notes.txt")) && !is_picture(Path::new("drawing.svg")) && !is_picture(Path::new("png")));
        // Sent to the engine as JSON, a path must be text: one in Latin-1 is named, not sent.
        assert!(!is_picture(Path::new(<std::ffi::OsStr as std::os::unix::ffi::OsStrExt>::from_bytes(b"caf\xe9.png"))));
        let dir = std::env::temp_dir().join(format!("relay-v5-attach-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let file = dir.join("wide.png");
        image::RgbaImage::from_pixel(400, 100, image::Rgba([10, 20, 30, 255])).save(&file).unwrap();
        let made = small(&file, 128).unwrap();
        assert_eq!((made.size(0).width.0, made.size(0).height.0), (128, 32));
        // Blue first, as the painter wants.
        assert_eq!(made.as_bytes(0).unwrap()[..4], [30, 20, 10, 255]);
        assert!(small(&dir.join("gone.png"), 128).is_none());
        // A strip's is as high as the strip, a sliver as wide as its plate, a small one as it is.
        let sized = |w: u32, h: u32| {
            image::RgbaImage::from_pixel(w, h, image::Rgba([10, 20, 30, 255])).save(&file).unwrap();
            let made = strip(&file, 150).unwrap();
            (made.size(0).width.0, made.size(0).height.0)
        };
        assert_eq!((sized(1920, 1080), sized(100, 3000), sized(64, 64)), ((267, 150), (60, 1800), (64, 64)));
        std::fs::remove_file(&file).unwrap();
        std::fs::remove_dir(&dir).unwrap();
    }
}

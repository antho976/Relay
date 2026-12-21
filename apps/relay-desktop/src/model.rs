//! A 3D model file opened in Files (a `.glb` an agent exported, a `.stl`): drawn by
//! `relay_solid` on the processor, as Design draws the models on a design, and turned by a drag.
//! It reads the file once, off the window's thread, and makes one picture at a time: a drag that
//! moves faster than pictures are made skips the ones between. Nothing is kept when it closes.

use gpui::{Context, MouseButton, MouseDownEvent, MouseMoveEvent, ObjectFit, RenderImage, SharedString, Window, div, img, prelude::*, px, rgb};
use relay_solid::{Camera, Mesh, Shot, Sight};
use std::path::PathBuf;
use std::sync::Arc;

use crate::theme::*;

/// The picture's size: large enough for the panel, small enough to make in a few milliseconds.
const WIDE: u32 = 960;
const HIGH: u32 = 720;
/// How far a drag of this many pixels turns the model: half round.
const HALF_TURN: f32 = 320.;
/// The largest model file read.
const MOST: u64 = 256 << 20;

/// Whether Files opens `path` as a model rather than as text.
pub fn is_model(path: &str) -> bool {
    let lower = path.to_ascii_lowercase();
    lower.ends_with(".glb") || lower.ends_with(".stl")
}

pub struct ModelView {
    file: PathBuf,
    mesh: Option<Arc<Mesh>>,
    /// Why there is nothing to draw: still reading, or what went wrong.
    note: Option<SharedString>,
    camera: Camera,
    shown: Option<Arc<RenderImage>>,
    /// A picture is being made; `again` when the camera moved meanwhile.
    busy: bool,
    again: bool,
    dragged: Option<gpui::Point<gpui::Pixels>>,
    clips: Vec<String>,
    /// Pictures replaced, given back to the window at the next draw.
    stale: Vec<Arc<RenderImage>>,
}

impl ModelView {
    pub fn new(file: PathBuf, cx: &mut Context<Self>) -> Self {
        let read = file.clone();
        cx.spawn(async move |this, cx| {
            let made = cx.background_executor().spawn(async move { read_mesh(&read) }).await;
            this.update(cx, |view, cx| {
                match made {
                    Ok(mesh) => {
                        view.clips = mesh.clips().iter().map(|clip| clip.name.clone()).collect();
                        view.mesh = Some(Arc::new(mesh));
                        view.note = None;
                        view.draw(cx);
                    }
                    Err(why) => view.note = Some(why.into()),
                }
                cx.notify();
            }).ok();
        }).detach();
        ModelView { file, mesh: None, note: Some("Reading the model".into()), camera: Camera::default(), shown: None, busy: false, again: false, dragged: None, clips: Vec::new(), stale: Vec::new() }
    }

    /// Makes the picture for the camera as it is, unless one is being made: then once more after.
    fn draw(&mut self, cx: &mut Context<Self>) {
        let Some(mesh) = self.mesh.clone() else { return };
        if self.busy {
            self.again = true;
            return;
        }
        self.busy = true;
        let shot = Shot { size: [WIDE as f32, HIGH as f32], part: [0, 0, WIDE, HIGH], sight: Sight::Solid(self.camera), lit: None, bgra: true };
        cx.spawn(async move |this, cx| {
            let image = cx.background_executor().spawn(async move {
                let drawn = relay_solid::draw(&mesh, &shot);
                let pixels = image::RgbaImage::from_raw(drawn.width, drawn.height, drawn.pixels).unwrap_or_default();
                Arc::new(RenderImage::new(vec![image::Frame::new(pixels)]))
            }).await;
            this.update(cx, |view, cx| {
                view.busy = false;
                view.stale.extend(view.shown.replace(image));
                if std::mem::take(&mut view.again) {
                    view.draw(cx);
                }
                cx.notify();
            }).ok();
        }).detach();
    }
}

/// The file read and made a mesh, or why not.
fn read_mesh(path: &std::path::Path) -> Result<Mesh, String> {
    let name = path.file_name().map_or_else(String::new, |name| name.to_string_lossy().into_owned());
    let size = std::fs::metadata(path).map_err(|e| format!("{name} could not be read: {e}"))?.len();
    if size > MOST {
        return Err(format!("{name} is over 256 MB, more than is drawn here"));
    }
    let bytes = std::fs::read(path).map_err(|e| format!("{name} could not be read: {e}"))?;
    let decode = |bytes: &[u8]| image::load_from_memory(bytes).ok().map(|read| { let read = read.into_rgba8(); (read.width(), read.height(), read.into_raw()) });
    let file = relay_solid::read(&bytes, &decode).map_err(|why| format!("{name} is not a model this can draw: {why}"))?;
    Ok(Mesh::new(&relay_bus::design::model::Model::default(), Some(file)))
}

impl Render for ModelView {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        for old in self.stale.drain(..) {
            let _ = window.drop_image(old);
        }
        let mut body = div().id("model").size_full().flex().flex_col().items_center().justify_center().gap(px(6.)).cursor_grab()
            .on_mouse_down(MouseButton::Left, cx.listener(|view, event: &MouseDownEvent, _, _| view.dragged = Some(event.position)))
            .on_mouse_up(MouseButton::Left, cx.listener(|view, _, _, _| view.dragged = None))
            .on_mouse_move(cx.listener(|view, event: &MouseMoveEvent, _, cx| {
                let Some(from) = view.dragged.filter(|_| event.pressed_button == Some(MouseButton::Left)) else {
                    view.dragged = None;
                    return;
                };
                let by = [f32::from(event.position.x - from.x), f32::from(event.position.y - from.y)];
                view.dragged = Some(event.position);
                view.camera = Camera { turn: view.camera.turn + by[0] / HALF_TURN * 180., tilt: (view.camera.tilt + by[1] / HALF_TURN * 180.).clamp(-89., 89.) };
                view.draw(cx);
            }));
        if let Some(note) = &self.note {
            return body.child(div().text_size(px(12.5)).text_color(rgb(INK3)).child(note.clone()));
        }
        if let Some(shown) = &self.shown {
            body = body.child(div().w_full().flex_1().min_h_0().child(img(shown.clone()).size_full().object_fit(ObjectFit::Contain)));
        }
        let name = self.file.file_name().map_or_else(String::new, |name| name.to_string_lossy().into_owned());
        let said = match self.clips.len() {
            0 => format!("{name} · drag to turn it"),
            n => format!("{name} · drag to turn it · {n} clip{}: {}", if n == 1 { "" } else { "s" }, self.clips.join(", ")),
        };
        body.child(div().pb(px(8.)).text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(said)))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn models_are_known_by_their_endings() {
        assert!(is_model("out/chair.glb") && is_model("A/B.STL"));
        assert!(!is_model("chair.gltf.txt") && !is_model("glb") && !is_model("notes.md"));
    }

    #[test]
    fn a_model_file_reads_and_a_broken_one_says_why() {
        let lid = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../crates/relay-solid/tests/lid.glb");
        assert!(read_mesh(&lid).is_ok());
        let dir = std::env::temp_dir().join(format!("relay-model-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        let broken = dir.join("broken.glb");
        std::fs::write(&broken, b"not a model").unwrap();
        assert!(read_mesh(&broken).err().is_some_and(|why| why.contains("not a model this can draw")));
        std::fs::remove_dir_all(&dir).ok();
    }
}

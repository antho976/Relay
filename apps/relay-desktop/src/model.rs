//! A 3D model file opened in Files (a `.glb` an agent exported, a `.stl`): drawn by
//! `relay_solid` on the processor by what draws the models on a design (`solids`): at the size it
//! has on the screen, turned by a drag, its clips played, and one picture at a time, so a drag that
//! moves faster than they are made skips the ones between. The file is read off the window's
//! thread, again when it is written again. Nothing is kept when it closes.

use gpui::{Context, MouseButton, MouseDownEvent, MouseMoveEvent, SharedString, Window, canvas, div, prelude::*, px, rgb};
use relay_bus::design::model::Model;
use relay_client::design::Scene;
use relay_solid::Mesh;
use std::cell::RefCell;
use std::path::PathBuf;
use std::rc::Rc;
use std::sync::Arc;

use crate::design::over;
use crate::icons::icon;
use crate::solids::{Job, Solids, said};
use crate::theme::*;

/// The one model of the page it is drawn as.
const ID: &str = "model";
/// The largest model file read.
const MOST: u64 = 256 << 20;

/// Whether Files opens `path` as a model rather than as text.
pub fn is_model(path: &str) -> bool {
    let lower = path.to_ascii_lowercase();
    lower.ends_with(".glb") || lower.ends_with(".stl")
}

pub struct ModelView {
    file: PathBuf,
    /// A page of the one model, as a design would hold it.
    scene: Scene,
    solids: Rc<RefCell<Solids>>,
    /// Why there is nothing to draw: still reading, or what went wrong.
    note: Option<SharedString>,
    dragged: Option<gpui::Point<gpui::Pixels>>,
    /// The next step of a clip that plays is waited for.
    waits: bool,
}

impl ModelView {
    pub fn new(file: PathBuf, cx: &mut Context<Self>) -> Self {
        let page = serde_json::json!([{"id": "page", "kind": "page"}, {"id": ID, "parent": "page", "kind": "frame", "model": {"src": ID}}]);
        let mut view = ModelView {
            file, scene: Scene::new(serde_json::from_value(page).unwrap_or_default()), solids: Rc::default(), note: Some("Reading the model".into()), dragged: None, waits: false,
        };
        view.again(cx);
        view
    }

    /// Reads the file, which was written again since when there is a model already: that one
    /// stands, from where it is seen, until the new one is there.
    pub fn again(&mut self, cx: &mut Context<Self>) {
        let read = self.file.clone();
        cx.spawn(async move |this, cx| {
            let made = cx.background_executor().spawn(async move { read_mesh(&read) }).await;
            this.update(cx, |view, cx| {
                match made {
                    Ok(mesh) => {
                        let model = view.model().clone();
                        view.solids.borrow_mut().hold(ID, &model, Arc::new(mesh));
                        view.note = None;
                    }
                    Err(why) => view.note = Some(why.into()),
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    fn model(&self) -> &Model {
        self.scene.node(ID).and_then(|node| node.model.as_deref()).expect("the page made with it")
    }

    /// Draws what the page asked for, off the window's thread.
    fn picture(&mut self, jobs: Vec<Job>, cx: &mut Context<Self>) {
        for job in jobs {
            cx.spawn(async move |this, cx| {
                let (job, made) = cx.background_executor().spawn(async move { let made = job.make(std::path::Path::new("")); (job, made) }).await;
                this.update(cx, |view, cx| {
                    view.solids.borrow_mut().made(job, made);
                    cx.notify();
                }).ok();
            }).detach();
        }
    }

    /// One that plays is drawn again when its next step is due.
    fn wait(&mut self, cx: &mut Context<Self>) {
        let Some(next) = self.solids.borrow().next().filter(|_| !self.waits) else { return };
        self.waits = true;
        cx.spawn(async move |this, cx| {
            cx.background_executor().timer(next).await;
            this.update(cx, |view, cx| {
                view.waits = false;
                cx.notify();
            }).ok();
        }).detach();
    }

    fn play(&mut self, clip: Option<usize>, runs: bool, cx: &mut Context<Self>) {
        self.solids.borrow_mut().play(ID, self.model(), clip, runs);
        cx.notify();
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
    fn render(&mut self, _: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        let body = div().id("model").size_full().flex().flex_col().items_center().justify_center().gap(px(6.));
        if let Some(note) = &self.note {
            return body.child(div().text_size(px(12.5)).text_color(rgb(INK3)).child(note.clone()));
        }
        let (solids, scene, this) = (self.solids.clone(), self.scene.clone(), cx.weak_entity());
        let drawn = canvas(|_, _, _| {}, move |bounds, _, window, cx| {
            let Some(model) = scene.node(ID).and_then(|node| node.model.as_deref()) else { return };
            let mut held = solids.borrow_mut();
            held.begin(window);
            let seen = window.content_mask().bounds;
            let _ = held.paint(ID, model, None, [0; 3], bounds, seen, &|place| (place, Default::default()), window);
            let jobs = held.end(&scene);
            let runs = held.next().is_some();
            drop(held);
            if !jobs.is_empty() || runs {
                this.update(cx, |view, cx| {
                    view.picture(jobs, cx);
                    view.wait(cx);
                }).ok();
            }
        }).size_full();
        let name = self.file.file_name().map_or_else(String::new, |name| name.to_string_lossy().into_owned());
        let playing = self.solids.borrow().playing(ID, self.model());
        // Its clips, each played by a press, and the one key that holds it or runs it on.
        let clips = playing.map(|now| {
            let runs = now.runs;
            div().w_full().px(px(12.)).flex().flex_wrap().items_center().justify_center().gap(px(2.))
                .child(over("play", "", false).px(px(5.)).child(icon(if runs { "pause" } else { "play" }, 12, INK)).on_click(cx.listener(move |view, _, _, cx| view.play(None, !runs, cx))))
                .children(said(&now.clips).into_iter().enumerate().map(|(at, name)| over(("clip", at), name, at == now.clip).on_click(cx.listener(move |view, _, _, cx| view.play(Some(at), true, cx)))))
                .child(div().ml(px(6.)).font_family(MONO).text_size(px(11.)).text_color(rgb(INK3)).child(format!("{:.1} / {:.1} s", now.at, now.length)))
        });
        body.child(div().id("turns").w_full().flex_1().min_h_0().cursor_grab().child(drawn)
                .on_mouse_down(MouseButton::Left, cx.listener(|view, event: &MouseDownEvent, _, _| view.dragged = Some(event.position)))
                .on_mouse_up(MouseButton::Left, cx.listener(|view, _, _, _| view.dragged = None))
                .on_mouse_move(cx.listener(|view, event: &MouseMoveEvent, _, cx| {
                    let Some(from) = view.dragged.filter(|_| event.pressed_button == Some(MouseButton::Left)) else {
                        view.dragged = None;
                        return;
                    };
                    view.dragged = Some(event.position);
                    view.solids.borrow_mut().turn(ID, view.model(), [f32::from(event.position.x - from.x), f32::from(event.position.y - from.y)]);
                    cx.notify();
                })))
            .children(clips)
            .child(div().pb(px(8.)).text_size(px(12.)).text_color(rgb(INK3)).child(SharedString::from(format!("{name} \u{b7} drag to turn it"))))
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

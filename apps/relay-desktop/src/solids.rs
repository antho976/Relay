//! The 3D models a design's frames show (`relay_bus::design::model`), pictured off the window's
//! thread by `relay_solid` and painted as pictures.
//!
//! A model is drawn when it is in view, at the size it has on the screen, and again when that,
//! the side it is seen from or the model itself changes: one picture at a time for each, the last
//! one stretched in its place until the next is there. One out of view holds no picture. Nothing
//! here is kept by the design: the person turns a model to look at it, and it is as it was when
//! the page is opened again.

use gpui::{Bounds, Pixels, RenderImage, Window, point, px, size};
use relay_bus::design::model::Model;
use relay_client::design::Scene;
use relay_solid::{Camera, Mesh, Pane, PartOf, Shot, Sight, panes};
use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::sync::Arc;

/// Up to this many pixels a model is drawn whole, so moving the page draws nothing again; over
/// it, what is in view and this share of its sides more.
const WHOLE: f32 = 1_500_000.;
const ROUND: f32 = 0.25;
/// How far a drag over this many pixels turns a model: half round.
const HALF_TURN: f32 = 320.;

#[derive(Default)]
struct Held {
    /// The parts and the file the mesh was made of.
    of: Model,
    mesh: Option<Arc<Mesh>>,
    /// Its file is not there or does not read.
    missing: bool,
    /// The side the person turned it to; as the design has it until then.
    own: Option<Sight>,
    drawn: Option<(Shot, Arc<RenderImage>)>,
    wants: Option<Shot>,
    busy: bool,
    /// The last frame painted it in.
    frame: u64,
}

/// A picture to make: what it needs is copied, so it is made on any thread.
pub struct Job {
    pub id: String,
    of: Model,
    mesh: Option<Arc<Mesh>>,
    shot: Shot,
}

/// A picture made.
pub struct Made {
    mesh: Arc<Mesh>,
    missing: bool,
    image: Arc<RenderImage>,
}

impl Job {
    pub fn make(&self, assets: &Path) -> Made {
        let (mut missing, mut mesh) = (false, self.mesh.clone());
        let mesh = mesh.take().unwrap_or_else(|| {
            let decode = |bytes: &[u8]| image::load_from_memory(bytes).ok().map(|read| { let read = read.into_rgba8(); (read.width(), read.height(), read.into_raw()) });
            let file = self.of.src.as_ref().and_then(|src| std::fs::read(assets.join(src)).ok()).and_then(|bytes| relay_solid::read(&bytes, &decode).ok());
            missing = self.of.src.is_some() && file.is_none();
            Arc::new(Mesh::new(&self.of, file))
        });
        let drawn = relay_solid::draw(&mesh, &self.shot);
        let pixels = image::RgbaImage::from_raw(drawn.width, drawn.height, drawn.pixels).unwrap_or_default();
        Made { mesh, missing, image: Arc::new(RenderImage::new(vec![image::Frame::new(pixels)])) }
    }
}

#[derive(Default)]
pub struct Solids {
    pub assets: PathBuf,
    held: HashMap<String, Held>,
    frame: u64,
    /// Pictures to give back when the window next draws.
    gone: Vec<Arc<RenderImage>>,
}

/// What a part is called: its id, else what it is.
fn name(part: &PartOf) -> &str {
    part.id.as_deref().unwrap_or(&part.name)
}

/// Where a model is seen from at first.
fn first(model: &Model) -> Sight {
    Sight::of(model)
}

/// The parts and file of a model, without how it is seen.
fn stuff(model: &Model) -> Model {
    Model { parts: model.parts.clone(), src: model.src.clone(), ..Model::default() }
}

impl Solids {
    /// A frame of the canvas begins.
    pub fn begin(&mut self, window: &mut Window) {
        self.frame += 1;
        for old in self.gone.drain(..) {
            let _ = window.drop_image(old);
        }
    }

    /// Paints `model` in `bounds`; the panes whose sizes are to be written, in the window's
    /// pixels from its corner. `None`: there is nothing to paint yet, or its file is missing
    /// (`Err`).
    pub fn paint(&mut self, id: &str, model: &Model, picked: Option<&str>, accent: [u8; 3], bounds: Bounds<Pixels>, window: &mut Window) -> Result<Vec<Pane>, ()> {
        let dense = window.scale_factor();
        let held = self.held.entry(id.to_string()).or_default();
        held.frame = self.frame;
        if held.of.parts != model.parts || held.of.src != model.src {
            (held.of, held.mesh, held.missing) = (stuff(model), None, false);
            held.wants = None;
        }
        let sight = held.own.unwrap_or_else(|| first(model));
        let whole = [f32::from(bounds.size.width) * dense, f32::from(bounds.size.height) * dense].map(|side| side.round().max(1.));
        // The part of it in view, in its own pixels.
        let mask = window.content_mask().bounds.intersect(&bounds);
        let from = [f32::from(mask.origin.x - bounds.origin.x) * dense, f32::from(mask.origin.y - bounds.origin.y) * dense];
        let until = [from[0] + f32::from(mask.size.width) * dense, from[1] + f32::from(mask.size.height) * dense];
        if until[0] - from[0] < 1. || until[1] - from[1] < 1. {
            return Ok(Vec::new());
        }
        let lit = picked.and_then(|part| held.mesh.as_ref()?.parts().iter().position(|of| name(of) == part)).map(|part| (part as u16, accent));
        let alike = |shot: &Shot| shot.size == whole && shot.sight == sight && shot.lit == lit;
        let holds = |shot: &Shot| {
            let [x, y, w, h] = shot.part.map(|n| n as f32);
            (0..2).all(|k| from[k].max(0.) + 1. >= [x, y][k] && until[k].min(whole[k]) - 1. <= [x + w, y + h][k])
        };
        if !held.wants.as_ref().is_some_and(|shot| alike(shot) && holds(shot)) {
            let part = if whole[0] * whole[1] <= WHOLE {
                [0, 0, whole[0] as u32, whole[1] as u32]
            } else {
                let edge = |k: usize| {
                    let more = (until[k] - from[k]) * ROUND;
                    let start = (from[k] - more).max(0.).floor();
                    (start as u32, ((until[k] + more).min(whole[k]).ceil() - start) as u32)
                };
                let ((x, w), (y, h)) = (edge(0), edge(1));
                [x, y, w, h]
            };
            held.wants = Some(Shot { size: whole, part, sight, lit, bgra: true });
        }
        if let Some((shot, image)) = &held.drawn {
            // Where the picture held goes now: in its place when it is of this size, stretched
            // to it while the next is made.
            let by = [f32::from(bounds.size.width) / shot.size[0], f32::from(bounds.size.height) / shot.size[1]];
            let mut corner = point(bounds.origin.x + px(shot.part[0] as f32 * by[0]), bounds.origin.y + px(shot.part[1] as f32 * by[1]));
            let mut sides = size(px(shot.part[2] as f32 * by[0]), px(shot.part[3] as f32 * by[1]));
            if shot.size == whole {
                let on = |n: Pixels| px((f32::from(n) * dense).round() / dense);
                corner = corner.map(on);
                sides = size(px(shot.part[2] as f32 / dense), px(shot.part[3] as f32 / dense));
            }
            let place = Bounds::new(corner, sides);
            let _ = window.paint_image(place, place, Default::default(), image.clone(), 0, false);
        }
        if held.missing {
            return Err(());
        }
        let Some(mesh) = &held.mesh else { return Ok(Vec::new()) };
        // Only a flat view has anything written by it.
        Ok(match sight {
            Sight::Solid(_) => Vec::new(),
            flat => panes(mesh, [f32::from(bounds.size.width), f32::from(bounds.size.height)], flat),
        })
    }

    /// The frame is painted: what is to be drawn next, and what was not in view let go.
    pub fn end(&mut self, scene: &Scene) -> Vec<Job> {
        let frame = self.frame;
        let mut gone = Vec::new();
        self.held.retain(|id, held| {
            if held.frame != frame {
                held.wants = None;
                gone.extend(held.drawn.take().map(|(_, image)| image));
            }
            held.frame == frame || scene.node(id).is_some_and(|node| node.model.is_some())
        });
        self.gone.extend(gone);
        let mut jobs = Vec::new();
        for (id, held) in &mut self.held {
            let Some(shot) = held.wants.filter(|shot| !held.busy && held.drawn.as_ref().is_none_or(|(had, _)| had != shot || held.mesh.is_none())) else { continue };
            held.busy = true;
            jobs.push(Job { id: id.clone(), of: held.of.clone(), mesh: held.mesh.clone(), shot });
        }
        jobs
    }

    /// A picture is made. One of a model that changed since is shown until the next is there.
    pub fn made(&mut self, job: Job, made: Made) {
        let Some(held) = self.held.get_mut(&job.id) else { return self.gone.push(made.image) };
        held.busy = false;
        if held.of == job.of {
            (held.mesh, held.missing) = (Some(made.mesh), made.missing);
        }
        // It went out of view meanwhile.
        if held.wants.is_none() && held.frame != self.frame {
            return self.gone.push(made.image);
        }
        self.gone.extend(held.drawn.replace((job.shot, made.image)).map(|(_, old)| old));
    }

    /// Another page is shown: what was held of this one is let go.
    pub fn clear(&mut self) {
        self.gone.extend(self.held.drain().filter_map(|(_, held)| held.drawn.map(|(_, image)| image)));
    }

    /// Whether the page has a model that was drawn.
    pub fn any(&self) -> bool {
        !self.held.is_empty()
    }

    /// Where a model is seen from now.
    pub fn sight(&self, id: &str, model: &Model) -> Sight {
        self.held.get(id).and_then(|held| held.own).unwrap_or_else(|| first(model))
    }

    pub fn see(&mut self, id: &str, sight: Option<Sight>) {
        self.held.entry(id.to_string()).or_default().own = sight;
    }

    /// Turns a model by a drag, or by degrees of it with `HALF_TURN` as half round.
    pub fn turn(&mut self, id: &str, model: &Model, by: [f32; 2]) {
        if let Sight::Solid(Camera { turn, tilt }) = self.sight(id, model) {
            let turn = (turn - by[0] / HALF_TURN * 180.).rem_euclid(360.);
            self.see(id, Some(Sight::Solid(Camera { turn, tilt: (tilt + by[1] / HALF_TURN * 180.).clamp(-89., 89.) })));
        }
    }

    /// In depth (`true`) or flat: as the design has it when that is the one it begins with.
    pub fn depth(&mut self, id: &str, model: &Model, deep: bool) {
        let begins = first(model);
        let sight = match (deep, matches!(begins, Sight::Solid(_))) {
            (true, false) => Some(Sight::Solid(Camera::of(model))),
            (false, true) => Some(Sight::Flat),
            _ => None,
        };
        self.see(id, sight);
    }

    /// The design holds a new version of its page: a model whose view it changed is seen as it
    /// now says, not as the person left it.
    pub fn renewed(&mut self, was: &Scene, now: &Scene) {
        let seen = |scene: &Scene, id: &str| scene.node(id).and_then(|node| node.model.as_deref()).map(|model| (model.view, model.turn, model.tilt));
        for (id, held) in &mut self.held {
            if seen(was, id) != seen(now, id) {
                held.own = None;
            }
        }
    }

    /// The part at a point of a model's frame, each from 0 to 1 across it.
    pub fn part(&self, id: &str, model: &Model, size: [f32; 2], at: [f32; 2]) -> Option<String> {
        // A model of one part is that part.
        let mesh = self.held.get(id)?.mesh.as_ref().filter(|mesh| mesh.parts().len() > 1)?;
        let part = relay_solid::pick(mesh, size, self.sight(id, model), at[0] * size[0], at[1] * size[1])?;
        mesh.part(part).map(|of| name(of).to_string())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::{Value, json};

    fn scene(model: Value) -> Scene {
        Scene::new(serde_json::from_value(json!([{"id": "page-1", "kind": "page"}, {"id": "m", "parent": "page-1", "kind": "frame", "w": 100, "h": 100, "model": model}])).unwrap())
    }

    fn model(scene: &Scene) -> &Model {
        scene.node("m").unwrap().model.as_deref().unwrap()
    }

    #[test]
    fn a_model_is_turned_and_flattened_until_the_design_says_another_view() {
        let was = scene(json!({"turn": 10, "parts": [{"shape": "box", "size": [1, 1, 1]}]}));
        let mut solids = Solids::default();
        assert_eq!(solids.sight("m", model(&was)), Sight::Solid(Camera { turn: 10., tilt: 20. }));
        // A drag to the left brings its right side round; it never goes over the top.
        solids.turn("m", model(&was), [-HALF_TURN / 2., 1e4]);
        assert_eq!(solids.sight("m", model(&was)), Sight::Solid(Camera { turn: 100., tilt: 89. }));
        solids.depth("m", model(&was), false);
        assert_eq!(solids.sight("m", model(&was)), Sight::Flat);
        // Flat, a drag turns nothing; new parts leave it as the person has it.
        solids.turn("m", model(&was), [50., 0.]);
        let more = scene(json!({"turn": 10, "parts": [{"shape": "box", "size": [2, 1, 1]}]}));
        solids.renewed(&was, &more);
        assert_eq!(solids.sight("m", model(&more)), Sight::Flat);
        let turned = scene(json!({"view": "front", "parts": [{"shape": "box", "size": [2, 1, 1]}]}));
        solids.renewed(&more, &turned);
        assert_eq!(solids.sight("m", model(&turned)), Sight::Front);
        solids.depth("m", model(&turned), true);
        assert!(matches!(solids.sight("m", model(&turned)), Sight::Solid(_)));
    }

    #[test]
    fn a_picture_is_made_once_and_let_go_when_out_of_view() {
        let page = scene(json!({"parts": [{"shape": "box", "id": "top", "size": [1, 1, 1]}, {"shape": "box", "size": [1, 1, 1], "at": [0, 3, 0]}]}));
        let mut solids = Solids::default();
        let shot = Shot { size: [100., 100.], part: [0, 0, 100, 100], sight: Sight::Front, lit: None, bgra: true };
        let paint = |solids: &mut Solids| {
            solids.frame += 1;
            let held = solids.held.entry("m".into()).or_default();
            (held.frame, held.of, held.wants, held.own) = (solids.frame, stuff(model(&page)), Some(shot), Some(Sight::Front));
            solids.end(&page)
        };
        let job = paint(&mut solids).pop().unwrap();
        assert!(paint(&mut solids).is_empty(), "one at a time");
        let made = job.make(Path::new("none"));
        assert!(!made.missing);
        solids.made(job, made);
        assert!(paint(&mut solids).is_empty() && solids.gone.is_empty(), "as it is wanted already");
        assert_eq!(solids.part("m", model(&page), [100., 100.], [0.5, 0.8]).as_deref(), Some("top"));
        assert_eq!(solids.part("m", model(&page), [100., 100.], [0.5, 0.2]).as_deref(), Some("box"));
        assert_eq!(solids.part("m", model(&page), [100., 100.], [0.01, 0.01]), None);
        // A frame without it: its picture goes, its mesh stays for when it is back.
        solids.frame += 1;
        assert!(solids.end(&page).is_empty() && solids.gone.len() == 1);
        assert_eq!(paint(&mut solids).len(), 1);
        assert!(solids.held["m"].mesh.is_some());
        // A file that is not there says so.
        let lost = Job { id: "m".into(), of: Model { src: Some("0123456789abcdef.glb".into()), ..Model::default() }, mesh: None, shot };
        assert!(lost.make(Path::new("none")).missing);
    }
}

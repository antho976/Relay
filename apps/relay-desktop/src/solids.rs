//! The 3D models a design's frames show (`relay_bus::design::model`), pictured off the window's
//! thread by `relay_solid` and painted as pictures.
//!
//! A model is drawn when it is in view, at the size it has on the screen, and again when that,
//! the side it is seen from or the model itself changes: one picture at a time for each, the last
//! one stretched in its place until the next is there. One out of view holds no picture. Nothing
//! here is kept by the design: the person turns a model to look at it, and it is as it was when
//! the page is opened again.
//!
//! One whose file has movements (clips) stands as the design says, at the start of a clip or as
//! it was made, until the person plays it: then it is drawn at each step of a thirtieth of a
//! second, over and over, for as long as it is in view. A step it has no time for is left out.

use gpui::{Bounds, Corners, Pixels, RenderImage, Window, point, px, size};
use relay_bus::design::model::{Model, ModelView};
use relay_client::design::Scene;
use relay_solid::{Camera, Mesh, Pane, PartOf, Shot, Sight, panes};
use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::sync::Arc;
use std::time::{Duration, Instant};

/// Up to this many pixels a model is drawn whole, so moving the page draws nothing again; over
/// it, what is in view and this share of its sides more.
const WHOLE: f32 = 1_500_000.;
const ROUND: f32 = 0.25;
/// How far a drag over this many pixels turns a model: half round.
const HALF_TURN: f32 = 320.;
/// How many times a second one that plays is drawn at most.
const STEPS: f32 = 30.;

/// A clip by its name, and the step it is seen at.
type Pose = Option<(String, u32)>;

/// How a model is seen: the side the person turned it to, and the step of its clip.
#[derive(Clone, Debug, PartialEq)]
pub struct Stance {
    sight: Sight,
    pose: Pose,
}

impl Stance {
    /// Has `model` begin as this has it, for a picture of it made elsewhere.
    pub fn set(&self, model: &mut Model) {
        model.view = Some(match self.sight {
            Sight::Solid(Camera { turn, tilt }) => {
                (model.turn, model.tilt) = (Some(f64::from(turn)), Some(f64::from(tilt)));
                ModelView::Solid
            }
            Sight::Flat => ModelView::Flat,
            Sight::Front => ModelView::Front,
            Sight::Side => ModelView::Side,
            Sight::Top => ModelView::Top,
        });
        model.clip = self.pose.as_ref().map(|(clip, _)| clip.clone());
    }

    /// Where in its clip it is.
    pub fn at_ms(&self) -> f64 {
        self.pose.as_ref().map_or(0., |(_, step)| f64::from(*step) / f64::from(STEPS) * 1e3)
    }
}

/// What the person plays of a model: the clip, where in it, and since when it runs from there.
#[derive(Clone)]
struct Play {
    clip: String,
    at: f32,
    since: Option<Instant>,
}

/// What a model's play bar says.
pub struct Playing {
    /// Its clips, as the file names them.
    pub clips: Vec<String>,
    pub clip: usize,
    /// Seconds.
    pub at: f32,
    pub length: f32,
    pub runs: bool,
}

#[derive(Default)]
struct Held {
    /// The parts and the file the mesh was made of.
    of: Model,
    mesh: Option<Arc<Mesh>>,
    /// Its file is not there or does not read.
    missing: bool,
    /// The side the person turned it to; as the design has it until then.
    own: Option<Sight>,
    play: Option<Play>,
    /// The mesh as the last picture posed it.
    posed: Option<(Pose, Arc<Mesh>)>,
    drawn: Option<(Shot, Pose, Arc<RenderImage>)>,
    wants: Option<(Shot, Pose)>,
    busy: bool,
    /// The last frame painted it in.
    frame: u64,
}

impl Held {
    /// The clip it is in and the second of it: what the person plays, else what the design says.
    fn now(&self, model: &Model) -> Option<(String, f32)> {
        let Some(play) = &self.play else { return model.clip.clone().map(|clip| (clip, 0.)) };
        let length = self.mesh.as_ref().and_then(|mesh| mesh.clips().iter().find(|clip| clip.name == play.clip)).map_or(0., |clip| clip.length);
        let at = play.at + play.since.map_or(0., |since| since.elapsed().as_secs_f32());
        Some((play.clip.clone(), if at > length { if length > 0. { at % length } else { 0. } } else { at }))
    }

    /// The flat views show it standing, with its sizes.
    fn pose(&self, model: &Model, sight: Sight) -> Pose {
        self.now(model).filter(|_| matches!(sight, Sight::Solid(_))).map(|(clip, at)| (clip, (at * STEPS) as u32))
    }
}

/// A picture to make: what it needs is copied, so it is made on any thread.
pub struct Job {
    pub id: String,
    /// The page it was asked for on ([`Solids::clear`] counts them).
    page: u64,
    of: Model,
    mesh: Option<Arc<Mesh>>,
    shot: Shot,
    pose: Pose,
    /// It in that pose, when the last picture had the same.
    posed: Option<Arc<Mesh>>,
}

/// A picture made.
pub struct Made {
    mesh: Arc<Mesh>,
    posed: Arc<Mesh>,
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
        let posed = self.posed.clone().unwrap_or_else(|| {
            let clip = self.pose.as_ref().and_then(|(name, step)| Some((mesh.clips().iter().position(|clip| clip.name == *name)?, *step)));
            clip.map_or_else(|| mesh.clone(), |(clip, step)| Arc::new(mesh.posed(clip, step as f32 / STEPS)))
        });
        let drawn = relay_solid::draw(&posed, &self.shot);
        let pixels = image::RgbaImage::from_raw(drawn.width, drawn.height, drawn.pixels).unwrap_or_default();
        Made { mesh, posed, missing, image: Arc::new(RenderImage::new(vec![image::Frame::new(pixels)])) }
    }
}

#[derive(Default)]
pub struct Solids {
    pub assets: PathBuf,
    held: HashMap<String, Held>,
    frame: u64,
    /// How many pages were shown before this one: a picture asked for on another is not this
    /// page's, even of a model with the same id.
    page: u64,
    /// Pictures to give back when the window next draws.
    gone: Vec<Arc<RenderImage>>,
}

/// What a part is called: its id, else what it is.
fn name(part: &PartOf) -> &str {
    part.id.as_deref().unwrap_or(&part.name)
}

/// Clips as a person reads them: `A_Crab_Walk` beside `A_Crab_Idle` is "Walk", and `Rig|Run_Fast`
/// is "Run Fast".
pub fn said(clips: &[String]) -> Vec<String> {
    let mut words: Vec<Vec<&str>> = clips.iter().map(|clip| clip.split(['_', '|', ' ', ':']).filter(|word| !word.is_empty()).collect()).collect();
    // What they all begin with says nothing of one of them; a lone clip loses only its kind.
    let kinds = ["A", "AS", "AM", "Anim"];
    while !words.is_empty() && words.iter().all(|of| of.len() > 1 && of[0] == words[0][0]) && (words.len() > 1 || kinds.contains(&words[0][0])) {
        words.iter_mut().for_each(|of| { of.remove(0); });
    }
    words.iter().zip(clips).map(|(of, clip)| {
        let said = of.join(" ");
        let mut letters = said.chars();
        letters.next().map_or_else(|| clip.clone(), |first| first.to_uppercase().chain(letters).collect())
    }).collect()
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
    /// (`Err`). `seen` is what shows of the canvas, and `cut` what is left of a box there with how
    /// round its corners are.
    #[allow(clippy::too_many_arguments)]
    pub fn paint(&mut self, id: &str, model: &Model, picked: Option<&str>, accent: [u8; 3], bounds: Bounds<Pixels>, seen: Bounds<Pixels>, cut: &dyn Fn(Bounds<Pixels>) -> (Bounds<Pixels>, Corners<Pixels>), window: &mut Window) -> Result<Vec<Pane>, ()> {
        let dense = window.scale_factor();
        let held = self.held.entry(id.to_string()).or_default();
        held.frame = self.frame;
        if held.of.parts != model.parts || held.of.src != model.src {
            (held.of, held.mesh, held.posed, held.missing) = (stuff(model), None, None, false);
            held.wants = None;
        }
        let sight = held.own.unwrap_or_else(|| first(model));
        let whole = [f32::from(bounds.size.width) * dense, f32::from(bounds.size.height) * dense].map(|side| side.round().max(1.));
        // The part of it in view, in its own pixels.
        let mask = seen.intersect(&bounds);
        let from = [f32::from(mask.origin.x - bounds.origin.x) * dense, f32::from(mask.origin.y - bounds.origin.y) * dense];
        let until = [from[0] + f32::from(mask.size.width) * dense, from[1] + f32::from(mask.size.height) * dense];
        if until[0] - from[0] < 1. || until[1] - from[1] < 1. {
            return Ok(Vec::new());
        }
        let lit = picked.and_then(|part| held.mesh.as_ref()?.parts().iter().position(|of| name(of) == part)).map(|part| (part as u16, accent));
        let pose = held.pose(model, sight);
        let alike = |shot: &Shot| shot.size == whole && shot.sight == sight && shot.lit == lit;
        let holds = |shot: &Shot| {
            let [x, y, w, h] = shot.part.map(|n| n as f32);
            (0..2).all(|k| from[k].max(0.) + 1. >= [x, y][k] && until[k].min(whole[k]) - 1. <= [x + w, y + h][k])
        };
        if !held.wants.as_ref().is_some_and(|(shot, of)| alike(shot) && holds(shot) && *of == pose) {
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
            held.wants = Some((Shot { size: whole, part, sight, lit, bgra: true }, pose));
        }
        if let Some((shot, _, image)) = &held.drawn {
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
            let (shown, corners) = cut(place);
            let _ = window.paint_image(shown, place, corners, image.clone(), 0, false);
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

    /// Has a model that is painted in the picture of the layer it is in ready to be played and its
    /// parts picked: read, with the least picture of it in place of its own.
    pub fn rest(&mut self, id: &str, model: &Model) {
        let held = self.held.entry(id.to_string()).or_default();
        held.frame = self.frame;
        if held.of.parts != model.parts || held.of.src != model.src {
            (held.of, held.mesh, held.posed, held.missing) = (stuff(model), None, None, false);
        }
        let pose = held.pose(model, held.own.unwrap_or_else(|| first(model)));
        held.wants = Some((Shot { size: [1., 1.], part: [0, 0, 1, 1], sight: first(model), lit: None, bgra: true }, pose));
    }

    pub fn stance(&self, id: &str, model: &Model) -> Stance {
        let sight = self.sight(id, model);
        let pose = self.held.get(id).map_or_else(|| model.clip.clone().map(|clip| (clip, 0)), |held| held.pose(model, sight));
        Stance { sight, pose }
    }

    /// The frame is painted: what is to be drawn next, and what was not in view let go.
    pub fn end(&mut self, scene: &Scene) -> Vec<Job> {
        let frame = self.frame;
        let mut gone = Vec::new();
        self.held.retain(|id, held| {
            if held.frame != frame {
                held.wants = None;
                gone.extend(held.drawn.take().map(|(.., image)| image));
            }
            held.frame == frame || scene.node(id).is_some_and(|node| node.model.is_some())
        });
        self.gone.extend(gone);
        let mut jobs = Vec::new();
        for (id, held) in &mut self.held {
            let Some((shot, pose)) = held.wants.clone().filter(|(shot, pose)| !held.busy && held.drawn.as_ref().is_none_or(|(had, of, _)| had != shot || of != pose || held.mesh.is_none())) else { continue };
            held.busy = true;
            let posed = held.posed.as_ref().filter(|(of, _)| *of == pose).map(|(_, mesh)| mesh.clone());
            jobs.push(Job { id: id.clone(), page: self.page, of: held.of.clone(), mesh: held.mesh.clone(), shot, pose, posed });
        }
        jobs
    }

    /// How long until one that plays is to be drawn again: one being drawn says so when it is.
    pub fn next(&self) -> Option<Duration> {
        let runs = self.held.values().filter(|held| held.frame == self.frame && !held.busy && matches!(&held.wants, Some((_, Some(_)))));
        runs.filter_map(|held| held.play.as_ref().filter(|play| play.since.is_some())).map(|play| {
            let steps = (play.at + play.since.map_or(0., |since| since.elapsed().as_secs_f32())) * STEPS;
            Duration::from_secs_f32((1.02 - steps.fract()) / STEPS)
        }).min()
    }

    /// What the play bar of a model says; `None` when its file has no clips, or was not read yet.
    pub fn playing(&self, id: &str, model: &Model) -> Option<Playing> {
        let held = self.held.get(id)?;
        let clips = held.mesh.as_ref().map(|mesh| mesh.clips()).filter(|clips| !clips.is_empty())?;
        let (name, at) = held.now(model).unwrap_or_default();
        let found = clips.iter().position(|clip| clip.name == name);
        let clip = found.unwrap_or(0);
        Some(Playing {
            clips: clips.iter().map(|clip| clip.name.clone()).collect(),
            clip,
            at: found.map_or(0., |_| at),
            length: clips[clip].length,
            runs: found.is_some() && held.play.as_ref().is_some_and(|play| play.since.is_some()),
        })
    }

    /// Plays a model's clip from where it is, or holds it there; `clip` begins another.
    pub fn play(&mut self, id: &str, model: &Model, clip: Option<usize>, runs: bool) {
        let Some(now) = self.playing(id, model) else { return };
        let (at, clip) = clip.map_or((now.at, now.clip), |clip| (0., clip));
        // One held at its end begins again.
        let at = if runs && at >= now.length { 0. } else { at };
        if let (Some(held), Some(name)) = (self.held.get_mut(id), now.clips.get(clip)) {
            held.play = Some(Play { clip: name.clone(), at, since: runs.then(Instant::now) });
        }
    }

    /// Holds a model at a share, from 0 to 1, of its clip.
    pub fn scrub(&mut self, id: &str, model: &Model, share: f32) {
        self.play(id, model, None, false);
        let Some(now) = self.playing(id, model) else { return };
        if let Some(play) = self.held.get_mut(id).and_then(|held| held.play.as_mut()) {
            play.at = now.length * share.clamp(0., 1.);
        }
    }

    /// A picture is made. One of a model that changed since is shown until the next is there.
    pub fn made(&mut self, job: Job, made: Made) {
        let Some(held) = self.held.get_mut(&job.id).filter(|_| job.page == self.page) else { return self.gone.push(made.image) };
        held.busy = false;
        if held.of == job.of {
            (held.mesh, held.posed, held.missing) = (Some(made.mesh), Some((job.pose.clone(), made.posed)), made.missing);
        }
        // It went out of view meanwhile.
        if held.wants.is_none() && held.frame != self.frame {
            return self.gone.push(made.image);
        }
        self.gone.extend(held.drawn.replace((job.shot, job.pose, made.image)).map(|(.., old)| old));
    }

    /// Gives a model the mesh its caller read itself (`model`): what was drawn of the one before
    /// stands until this is drawn, and it is seen from where it was.
    pub fn hold(&mut self, id: &str, model: &Model, mesh: Arc<Mesh>) {
        let held = self.held.entry(id.to_string()).or_default();
        (held.of, held.mesh, held.posed, held.missing, held.wants) = (stuff(model), Some(mesh), None, false, None);
        // A picture under way is of the mesh before: it is not taken for this one's.
        self.page += 1;
        held.busy = false;
        // As no pose of its is: it is drawn again.
        if let Some((_, pose, _)) = &mut held.drawn {
            *pose = Some((String::new(), u32::MAX));
        }
    }

    /// Another page is shown: what was held of this one is let go.
    pub fn clear(&mut self) {
        self.page += 1;
        self.gone.extend(self.held.drain().filter_map(|(_, held)| held.drawn.map(|(.., image)| image)));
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
        let clip = |scene: &Scene, id: &str| scene.node(id).and_then(|node| node.model.as_deref()).and_then(|model| model.clip.clone());
        for (id, held) in &mut self.held {
            if seen(was, id) != seen(now, id) {
                held.own = None;
            }
            if clip(was, id) != clip(now, id) {
                held.play = None;
            }
        }
    }

    /// The part at a point of a model's frame, each from 0 to 1 across it.
    pub fn part(&self, id: &str, model: &Model, size: [f32; 2], at: [f32; 2]) -> Option<String> {
        // A model of one part is that part.
        let held = self.held.get(id)?;
        // As it was last drawn: a leg is picked where it is seen.
        let mesh = held.posed.as_ref().map(|(_, mesh)| mesh).or(held.mesh.as_ref()).filter(|mesh| mesh.parts().len() > 1)?;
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
            (held.frame, held.of, held.wants, held.own) = (solids.frame, stuff(model(&page)), Some((shot, None)), Some(Sight::Front));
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
        let job = paint(&mut solids).pop().unwrap();
        assert!(solids.held["m"].mesh.is_some());
        // One asked for on the page before lands on another page's model of the same id: it is
        // let go, and that model is drawn for its own page.
        let made = job.make(Path::new("none"));
        solids.clear();
        let gone = solids.gone.len();
        assert_eq!(paint(&mut solids).len(), 1);
        solids.made(job, made);
        assert!(solids.held["m"].busy && solids.held["m"].drawn.is_none() && solids.gone.len() == gone + 1);
        // A file that is not there says so.
        let lost = Job { id: "m".into(), page: 0, of: Model { src: Some("0123456789abcdef.glb".into()), ..Model::default() }, mesh: None, shot, pose: None, posed: None };
        assert!(lost.make(Path::new("none")).missing);
    }

    #[test]
    fn a_model_with_clips_is_played_held_and_stopped() {
        let dir = std::env::temp_dir().join(format!("relay-solids-{}", std::process::id()));
        std::fs::create_dir_all(&dir).unwrap();
        std::fs::write(dir.join("0123456789abcdef.glb"), include_bytes!("../../../crates/relay-solid/tests/lid.glb")).unwrap();
        let page = scene(json!({"src": "0123456789abcdef.glb"}));
        let of = model(&page);
        let mut solids = Solids { assets: dir.clone(), ..Solids::default() };
        let paint = |solids: &mut Solids| {
            solids.frame += 1;
            let held = solids.held.entry("m".into()).or_default();
            let shot = Shot { size: [60., 60.], part: [0, 0, 60, 60], sight: first(of), lit: None, bgra: true };
            (held.frame, held.of, held.wants) = (solids.frame, stuff(of), Some((shot, held.pose(of, shot.sight))));
            let jobs = solids.end(&page);
            let drew = jobs.iter().map(|job| job.pose.clone()).next();
            for job in jobs {
                assert_eq!(solids.next(), None, "it says so itself when it is drawn");
                let made = job.make(&dir);
                solids.made(job, made);
            }
            drew
        };
        assert!(solids.playing("m", of).is_none(), "not read yet");
        assert_eq!(paint(&mut solids), Some(None), "as it was made");
        let bar = solids.playing("m", of).unwrap();
        assert_eq!((bar.clips.join(" "), bar.at, bar.length, bar.runs), ("Open Shut".into(), 0., 2., false));
        assert_eq!((paint(&mut solids), solids.next()), (None, None), "still: nothing is drawn and nothing waits");
        solids.play("m", of, Some(1), true);
        let now = paint(&mut solids).unwrap().unwrap();
        assert_eq!(now.0, "Shut");
        assert!(solids.next().is_some_and(|wait| wait < Duration::from_millis(40)));
        // Two and a half times round a clip of a second.
        solids.held.get_mut("m").unwrap().play.as_mut().unwrap().at = 2.5;
        let at = solids.playing("m", of).unwrap().at;
        assert!((0.5..0.9).contains(&at), "{at}");
        solids.scrub("m", of, 0.5);
        assert_eq!(paint(&mut solids), Some(Some(("Shut".into(), 15))));
        assert_eq!((solids.next(), solids.playing("m", of).unwrap().at), (None, 0.5));
        // Turned while it is held, the pose is kept; flat, it stands.
        assert!(solids.held["m"].posed.as_ref().is_some_and(|(pose, _)| *pose == Some(("Shut".into(), 15))));
        assert_eq!(solids.held["m"].pose(of, Sight::Flat), None);
        // The design names a clip: that one, at its start.
        let named = scene(json!({"src": "0123456789abcdef.glb", "clip": "Open"}));
        solids.renewed(&page, &named);
        let bar = solids.playing("m", model(&named)).unwrap();
        assert_eq!((bar.clip, bar.at, bar.runs), (0, 0., false));
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn clips_are_named_without_what_they_share() {
        let said = |names: &[&str]| said(&names.iter().map(|name| name.to_string()).collect::<Vec<_>>()).join(", ");
        assert_eq!(said(&["A_Crab_Idle", "A_Crab_Walk_Fast", "A_Crab_walk"]), "Idle, Walk Fast, Walk");
        assert_eq!(said(&["Rig|Run", "Rig|Run_Back"]), "Run, Run Back");
        assert_eq!((said(&["A_Crab_Idle"]), said(&["open"]), said(&["_"])), ("Crab Idle".into(), "Open".into(), "_".into()));
        assert_eq!(said(&[]), "", "a prop has no clips");
    }
}

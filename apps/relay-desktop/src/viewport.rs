//! The Viewport tab: the 3D work of the chat's agent, for the person to look at.
//!
//! An agent shows something with relay-art (`art_show`, docs/ART.md): a model, a figure, a whole
//! scene, with a line about it, a clip to play, places to look at, the picture it is made after
//! and what it was before. That is written in the chat's folder (`steps.rs`), the engine says the
//! folder changed, and the tab reads it: something made again is seen where the person was
//! looking, its clip going on. The last few things shown are keys along the foot.
//!
//! Drag turns the model, Shift or the right button moves it, the wheel nears what is under the
//! pointer, Alt turns the lamps round it, a double click goes to a place. A click picks the part
//! there: it can be hidden or seen alone, and what is typed under it is said to the chat
//! (`chat.write` with `about`) with the part, the line that made it and the point picked, as a
//! design's layer is.
//!
//! The pictures are drawn on a thread of their own (`stage.rs`) by `relay_solid::studio`, never on
//! the window's: at every frame while something moves, and until they are as good as they get once
//! it stops. Then nothing is done. Out of view the tab holds its place and nothing else.
use crate::chat::model_name;
use crate::design::over;
use crate::icons::icon;
use crate::link::Link;
use crate::panel::quiet;
use crate::terminal::corner;
use crate::theme::*;
use eye::{Glide, Play, SPEEDS};
use gpui::{
    AnyWindowHandle, App, Bounds, Context, Div, Entity, FocusHandle, Focusable, FontWeight, Hsla, KeyDownEvent, MouseButton, MouseDownEvent, MouseMoveEvent, MouseUpEvent, ObjectFit, Pixels, Point,
    RenderImage, ScrollEvent, SharedString, Stateful, Subscription, WeakEntity, Window, anchored, canvas, deferred, div, img, point, prelude::*, px, relative, rgb, size, uniform_list,
};
use gpui_component::input::{InputEvent, Textarea, TextareaState};
use gpui_component::tooltip::Tooltip;
use relay_bus::ops::chat::ChatView;
use relay_solid::studio::{Backdrop, Eye, Hit, Mode, Model, Spot, Studio, View};
use serde_json::{Value, json};
use stage::{Shot, Side, Stage, Want};
use std::cell::Cell;
use std::collections::{HashMap, HashSet};
use std::path::{Path, PathBuf};
use std::rc::Rc;
use std::sync::Arc;
use std::time::{Duration, Instant};
use steps::{Step, count, metres};

mod eye;
mod stage;
mod steps;

/// How a thing is first looked at: from its front, a little to its side and from above.
const FROM: [f32; 2] = [28., 12.];
/// The models kept read, for going back to one: what is in view, what it was before, and one more.
const KEPT: usize = 3;
/// The least time between two pictures asked for while only a clip plays, and while the eye moves.
const PLAYS: Duration = Duration::from_millis(15);
const MOVES: Duration = Duration::from_millis(7);
/// How long a clip the agent began plays by itself, in seconds: a tab left in view rests.
const ALONE: f32 = 40.;

/// The ways a model is drawn, as the list says them, and as `art_show` names them.
const MODES: &[(Mode, &str, &str)] = &[
    (Mode::Lit, "Lit", "lit"),
    (Mode::Clay, "Clay", "clay"),
    (Mode::Wire, "Wireframe", "wire"),
    (Mode::Normals, "Normals", "normals"),
    (Mode::Checker, "UV checker", "checker"),
    (Mode::Parts, "Parts by colour", "parts"),
    (Mode::Colour, "Colour alone", "colour"),
    (Mode::Rough, "Roughness", "rough"),
    (Mode::Metal, "Metal", "metal"),
    (Mode::Bones, "Bones", "bones"),
];

/// The sides it is looked at from: the name, its key, and the degrees round and up.
const SIDES: &[(&str, &str, [f32; 2])] = &[
    ("Three quarter", "0", FROM),
    ("Front", "1", [0., 0.]),
    ("Side", "3", [90., 0.]),
    ("Back", "9", [180., 0.]),
    ("Top", "7", [0., 89.]),
];

/// What is in view.
struct On {
    step: Step,
    model: Arc<Model>,
    before: Option<Arc<Model>>,
    /// The places the agent points at, which stay on the model as it moves, and what it says of them.
    pins: Vec<(Spot, SharedString)>,
    /// Its clips' names, as they are read.
    clips: Vec<String>,
}

/// A part the person picked, and the point of it: metres with Y up, as its file stands.
#[derive(Clone)]
struct Picked {
    part: usize,
    name: String,
    spot: Option<(Spot, [f32; 3])>,
}

/// What a held pointer drags.
#[derive(Clone, Copy, PartialEq)]
enum Drag {
    Turn,
    Pan,
    Lamps,
    /// The line between before and now.
    Line,
    /// The clip's place, which ran before it was taken.
    Scrub(bool),
    /// How much of the reference is seen.
    Veil,
}

struct Press {
    drag: Drag,
    last: Point<Pixels>,
    moved: bool,
    at: Instant,
}

/// A list open over the picture.
#[derive(Clone, Copy, PartialEq)]
enum List {
    Modes,
    Sides,
    Clips,
}

/// How the picture it is made after is shown with it.
#[derive(Clone, Copy, PartialEq)]
enum Guide {
    Away,
    Beside,
    Over,
}

type Picture = (Arc<RenderImage>, (f64, f64));

pub struct Viewport {
    link: Arc<Link>,
    chat: ChatView,
    /// The chat's folder, once known.
    folder: Option<PathBuf>,
    /// The state as last read, and its steps.
    text: String,
    steps: Vec<Step>,
    /// The step looked at.
    shown: Option<u64>,
    read: bool,
    reading: bool,
    stale: bool,
    /// The step whose files were last read or are being, and whether what it was before was too.
    tried: Option<(Step, bool)>,
    loading: bool,
    loads: u64,
    error: Option<SharedString>,
    models: Vec<(String, Arc<Model>)>,
    on: Option<On>,
    /// The step last in view, kept while the tab is not.
    last: Option<Step>,

    glide: Glide,
    /// The person moved the eye: it stays where it is when the model is made again.
    touched: bool,
    aims: u64,
    /// Degrees the lamps are turned from where they stand behind the eye.
    lamps: f32,
    mode: Mode,
    backdrop: Backdrop,
    grid: bool,
    person: bool,
    play: Option<Play>,
    /// The name of the clip that is on, in its file: made again, it may be another in number.
    playing: Option<String>,
    /// Seconds a clip still plays that the person did not start.
    alone: Option<f32>,
    /// The parts not seen, by name: made again, they stay so.
    hidden: HashSet<String>,
    picked: Option<Picked>,
    compare: bool,
    line: f32,
    beside: Guide,
    veil: f32,
    reference: Option<(String, Picture)>,

    stage: Option<Stage>,
    shot: Option<Shot>,
    clock: Instant,
    asked: Instant,
    /// Pixels of the screen to one of the window's.
    dense: f32,
    /// Where the model is drawn, and all the room there is for it and its reference.
    spot: Rc<Cell<Option<Bounds<Pixels>>>>,
    room: Rc<Cell<Option<Bounds<Pixels>>>>,
    slider: Rc<Cell<Option<Bounds<Pixels>>>>,
    veiled: Rc<Cell<Option<Bounds<Pixels>>>>,
    press: Option<Press>,
    list: Option<List>,
    parts: bool,
    focus: FocusHandle,
    field: Option<(Entity<TextareaState>, Subscription)>,
    /// The window it was last drawn in: the field is that window's.
    drawn_in: Option<AnyWindowHandle>,
}

/// The viewports that are in windows of their own, by their chat's session.
#[derive(Default)]
pub struct Apart(HashMap<String, (AnyWindowHandle, WeakEntity<Viewport>)>);

impl gpui::Global for Apart {}

impl Apart {
    /// The window `chat`'s viewport is in, when it is in one.
    pub fn window(chat: &str, cx: &App) -> Option<AnyWindowHandle> {
        cx.try_global::<Apart>().and_then(|apart| apart.0.get(chat).map(|own| own.0))
    }

    /// `chat`'s viewport in a window of its own: a panel made for the chat holds it again.
    pub fn viewport(chat: &str, cx: &App) -> Option<Entity<Viewport>> {
        cx.try_global::<Apart>().and_then(|apart| apart.0.get(chat)?.1.upgrade())
    }

    fn all(cx: &App) -> Vec<Entity<Viewport>> {
        cx.try_global::<Apart>().map(|apart| apart.0.values().filter_map(|own| own.1.upgrade()).collect()).unwrap_or_default()
    }

    /// The engine was away, or events were lost: each reads its folder again.
    pub fn again(cx: &mut App) {
        for viewport in Apart::all(cx) {
            viewport.update(cx, |viewport, cx| viewport.again(cx));
        }
    }

    /// A folder changed, for the viewports in windows of their own: one whose chat has no panel
    /// hears it only here.
    pub fn told(event: &str, payload: &Value, cx: &mut App) {
        if event != "file.changed" {
            return;
        }
        for viewport in Apart::all(cx) {
            viewport.update(cx, |viewport, cx| {
                let chat = &viewport.chat;
                if payload["project_id"].as_i64() == Some(chat.project_id) && payload["worktree"].as_str().is_none_or(|root| chat.worktree.is_empty() || root == chat.worktree) {
                    viewport.changed(cx);
                }
            });
        }
    }
}

/// A viewport's own window, full screen as it opens: its chat's name on a bar, and the viewport.
/// Closed, or left with Esc, it is the panel's again.
struct Own {
    viewport: Entity<Viewport>,
    title: SharedString,
}

impl Own {
    fn open(viewport: Entity<Viewport>, chat: &ChatView, cx: &mut App) {
        let (session, title) = (chat.session.clone(), SharedString::from(chat.title.clone()));
        let options = gpui::WindowOptions {
            window_bounds: Some(gpui::WindowBounds::Fullscreen(Bounds::centered(None, size(px(1280.), px(800.)), cx))),
            window_min_size: Some(size(px(480.), px(320.))),
            window_decorations: Some(gpui::WindowDecorations::Client),
            app_id: Some("relay-desktop".into()),
            ..Default::default()
        };
        cx.open_window(options, move |window, cx| {
            cx.default_global::<Apart>().0.insert(session.clone(), (window.window_handle(), viewport.downgrade()));
            let focus = viewport.read(cx).focus.clone();
            focus.focus(window, cx);
            let own = cx.new(|cx: &mut Context<Own>| {
                // However the window goes, the panel hears that it has the viewport again.
                cx.on_release(move |_, cx| {
                    cx.default_global::<Apart>().0.remove(&session);
                }).detach();
                Own { viewport, title }
            });
            cx.new(|cx| gpui_component::Root::new(own, window, cx))
        }).detach_and_log_err(cx);
    }
}

impl Render for Own {
    fn render(&mut self, window: &mut Window, _: &mut Context<Self>) -> impl IntoElement {
        let full = window.is_fullscreen();
        let bar = div().id("bar").w_full().h(px(38.)).flex_none().flex().items_center().gap(px(8.)).pl(px(14.)).pr(px(6.))
            .on_mouse_down(MouseButton::Left, |event: &MouseDownEvent, window, _| {
                if event.click_count == 2 { window.zoom_window() } else { window.start_window_move() }
            })
            .child(icon("file-asset", 15, INK3))
            .child(div().flex_1().min_w_0().truncate().text_size(px(13.)).text_color(rgb(INK2)).child(self.title.clone()))
            .child(corner("full", if full { "minimize" } else { "maximize" }, if full { "Leave full screen" } else { "Full screen" }).on_click(|_, window, _| window.toggle_fullscreen()))
            .child(corner("close", "x", "Back to the panel (Esc)").on_click(|_, window, _| window.remove_window()));
        frame().child(
            div().size_full().flex().flex_col().bg(rgb(GROUND)).text_color(rgb(INK)).font_family(SANS).text_size(px(13.))
                .child(bar)
                .child(div().flex_1().min_h_0().w_full().px(px(8.)).pb(px(8.)).child(div().size_full().rounded(px(12.)).bg(rgb(PAGE)).overflow_hidden().child(self.viewport.clone()))),
        )
    }
}

fn tip(words: impl Into<SharedString>) -> impl Fn(&mut Window, &mut App) -> gpui::AnyView {
    let words = words.into();
    move |window, cx| Tooltip::new(words.clone()).build(window, cx)
}

/// A model read from its file, off the window's thread.
fn model(path: &Path) -> Result<Model, String> {
    let decode = |bytes: &[u8]| image::load_from_memory(bytes).ok().map(|read| { let read = read.into_rgba8(); (read.width(), read.height(), read.into_raw()) });
    // One that no longer can be drawn says so in its place, and takes nothing with it.
    std::panic::catch_unwind(|| Model::read(&std::fs::read(path).map_err(|why| why.to_string())?, &decode)).unwrap_or_else(|_| Err("it is made in a way this window cannot draw".into()))
}

/// The view a step opens on.
fn opens(step: &Step) -> ([f32; 2], f32, Option<[f32; 3]>) {
    let camera = step.camera.unwrap_or_default();
    let sound = |n: Option<f32>| n.filter(|n| n.is_finite());
    ([sound(camera.turn).unwrap_or(FROM[0]), sound(camera.tilt).unwrap_or(FROM[1]).clamp(-89., 89.)], sound(camera.zoom).unwrap_or(1.).clamp(0.1, 200.), camera.at)
}

/// Which of a model's parts are not seen.
fn hides(model: &Model, hidden: &HashSet<String>) -> Vec<bool> {
    if hidden.is_empty() { Vec::new() } else { model.parts().iter().map(|part| hidden.contains(&part.name)).collect() }
}

fn span(low: [f32; 3], high: [f32; 3]) -> f32 {
    (0..3).map(|k| (high[k] - low[k]).powi(2)).sum::<f32>().sqrt()
}

impl Viewport {
    pub fn new(link: Arc<Link>, chat: &ChatView, cx: &mut Context<Self>) -> Self {
        // Gone, it leaves no picture behind on the graphics card.
        cx.on_release(|viewport, cx| viewport.let_go_of(cx)).detach();
        let now = Instant::now();
        let viewport = Viewport {
            link, chat: chat.clone(), folder: (!chat.worktree.is_empty()).then(|| PathBuf::from(&chat.worktree)), text: String::new(), steps: Vec::new(), shown: None, read: false, reading: false, stale: true,
            tried: None, loading: false, loads: 0, error: None, models: Vec::new(), on: None, last: None,
            glide: Glide::at(Eye { turn: FROM[0], tilt: FROM[1], far: 3., at: [0.; 3], flat: false }), touched: false, aims: 0, lamps: 0., mode: Mode::Lit, backdrop: Backdrop::Dark, grid: false, person: false,
            play: None, playing: None, alone: None, hidden: HashSet::new(), picked: None, compare: false, line: 0.5, beside: Guide::Away, veil: 0.5, reference: None,
            stage: None, shot: None, clock: now, asked: now, dense: 1., spot: Rc::default(), room: Rc::default(), slider: Rc::default(), veiled: Rc::default(), press: None, list: None, parts: false,
            focus: cx.focus_handle(), field: None, drawn_in: None,
        };
        viewport.watch(cx);
        viewport
    }

    /// The engine watches a folder once something was asked of it: asked here, it says when the
    /// agent shows something.
    fn watch(&self, cx: &mut Context<Self>) {
        let (link, mut ask) = (self.link.clone(), json!({"project_id": self.chat.project_id, "depth": 1, "git_badges": false}));
        if !self.chat.worktree.is_empty() {
            ask["worktree"] = json!(self.chat.worktree);
        }
        cx.background_executor().spawn(async move { drop(link.call("file.tree", ask)) }).detach();
    }

    /// The engine was away, or events were lost.
    pub fn again(&mut self, cx: &mut Context<Self>) {
        self.watch(cx);
        self.changed(cx);
    }

    /// Something in the chat's folder changed: read when next drawn.
    pub fn changed(&mut self, cx: &mut Context<Self>) {
        self.stale = true;
        cx.notify();
    }

    /// It is no longer in view: what it holds goes, and how it was looked at stays.
    pub fn away(&mut self, cx: &mut Context<Self>) {
        if self.stage.is_none() && self.models.is_empty() && self.on.is_none() {
            return;
        }
        self.let_go_of(cx);
        cx.background_executor().spawn(async { crate::design::give_back() }).detach();
    }

    fn let_go_of(&mut self, cx: &mut App) {
        (self.stage, self.press, self.list) = (None, None, None);
        self.show(None, cx);
        if let Some((_, (picture, _))) = self.reference.take() {
            cx.drop_image(picture, None);
        }
        self.models.clear();
        (self.on, self.tried, self.loading) = (None, None, false);
        self.loads += 1;
    }

    /// Puts a picture in the place of the one before it.
    fn show(&mut self, shot: Option<Shot>, cx: &mut App) {
        if let Some(old) = std::mem::replace(&mut self.shot, shot) {
            for picture in std::iter::once(old.now).chain(old.before) {
                cx.drop_image(picture, None);
            }
        }
    }

    fn step(&self) -> Option<&Step> {
        self.steps.iter().find(|step| Some(step.id) == self.shown)
    }

    /// Reads what the agent left, off the window's thread.
    fn read(&mut self, cx: &mut Context<Self>) {
        (self.stale, self.reading) = (false, true);
        let (link, folder, project) = (self.link.clone(), self.folder.clone(), self.chat.project_id);
        cx.spawn(async move |this, cx| {
            let read = cx.background_executor().spawn(async move {
                // A chat that works in the project's own folder does not say where that is.
                let folder = folder.or_else(|| link.call("project.get", json!({"project_id": project})).ok()?["path"].as_str().map(PathBuf::from))?;
                let text = std::fs::read_to_string(folder.join(steps::PLACE).join("state.json")).unwrap_or_default();
                Some((folder, text))
            }).await;
            this.update(cx, |viewport, cx| {
                (viewport.reading, viewport.read) = (false, true);
                if let Some((folder, text)) = read {
                    viewport.folder = Some(folder);
                    if text != viewport.text {
                        let steps = steps::read(&text);
                        viewport.shown = steps::follow(&viewport.steps, viewport.shown, &steps);
                        (viewport.steps, viewport.text) = (steps, text);
                    }
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Sees to it that the step looked at is the one in view: read off the window's thread, what
    /// was in view staying until it is there.
    fn bring(&mut self, cx: &mut Context<Self>) {
        let (Some(step), Some(folder)) = (self.step().cloned(), self.folder.clone()) else {
            if self.on.take().is_some() {
                self.show(None, cx);
            }
            return;
        };
        let compare = if self.last.as_ref().is_some_and(|last| last.id == step.id) { self.compare } else { step.compare };
        if self.tried.as_ref().is_some_and(|(tried, both)| *tried == step && (*both || !compare)) {
            return;
        }
        self.tried = Some((step.clone(), compare));
        self.loading = true;
        self.loads += 1;
        let (nth, held, (wide, high)) = (self.loads, self.models.clone(), self.sides());
        let known = self.reference.as_ref().map(|(name, _)| name.clone());
        cx.spawn(async move |this, cx| {
            let read = cx.background_executor().spawn(async move {
                let get = |path: PathBuf, file: &str| match held.iter().find(|(name, _)| name == file) {
                    Some((_, model)) => Ok(model.clone()),
                    None => model(&path).map(Arc::new),
                };
                let now = get(step.model(&folder), &step.file)?;
                let before = step.older(&folder).filter(|_| compare).and_then(|path| get(path, step.before.as_deref()?).ok());
                let ([turn, tilt], zoom, at) = opens(&step);
                let mut view = View::new(Eye { turn, tilt, far: 1., at: [0.; 3], flat: false });
                view.pose = step.clip.as_ref().and_then(|clip| Some((now.clips().iter().position(|one| one.name == *clip)?, step.time.unwrap_or(0.))));
                let mut eye = Studio::new().fit(&now, &view, wide, high);
                eye.far /= zoom;
                eye.at = at.unwrap_or(eye.at);
                // A picture drawn over since is another: its name here is its time too.
                let reference = step.reference.as_ref().map(|name| {
                    let path = folder.join(name);
                    let written = std::fs::metadata(&path).and_then(|file| file.modified()).ok();
                    (format!("{name} {written:?}"), path)
                });
                let picture = reference.as_ref().filter(|(name, _)| known.as_ref() != Some(name)).and_then(|(_, path)| crate::design::picture(path));
                Ok::<_, String>((step, now, before, eye, reference.map(|(name, _)| name), picture))
            }).await;
            this.update(cx, |viewport, cx| {
                if viewport.loads != nth {
                    return;
                }
                viewport.loading = false;
                match read {
                    Err(why) => viewport.error = Some(format!("It could not be read: {why}").into()),
                    Ok((step, now, before, eye, name, picture)) => {
                        viewport.error = None;
                        if viewport.reference.as_ref().map(|(held, _)| held) != name.as_ref() {
                            if let Some((_, (old, _))) = viewport.reference.take() {
                                cx.drop_image(old, None);
                            }
                            viewport.reference = name.zip(picture);
                            viewport.beside = if viewport.reference.is_some() { Guide::Beside } else { Guide::Away };
                        }
                        viewport.put_on(step, now, before, eye);
                    }
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    /// A step's model is there: it takes the place of what was in view, looked at as that was when
    /// it is the same thing made again.
    fn put_on(&mut self, step: Step, model: Arc<Model>, before: Option<Arc<Model>>, eye: Eye) {
        let keep = |models: &mut Vec<(String, Arc<Model>)>, file: &str, model: &Arc<Model>| {
            models.retain(|(name, _)| name != file);
            models.push((file.to_string(), model.clone()));
        };
        if let (Some(file), Some(before)) = (&step.before, &before) {
            keep(&mut self.models, file, before);
        }
        keep(&mut self.models, &step.file, &model);
        let over = self.models.len().saturating_sub(KEPT);
        self.models.drain(..over);

        let was = self.last.replace(step.clone());
        let alike = was.as_ref().is_some_and(|was| was.alike(&step));
        // Whether the agent asks for another of something than it did when this was last in view.
        let anew = |of: fn(&Step) -> Value| !alike || was.as_ref().is_none_or(|was| of(was) != of(&step));
        if !alike {
            self.hidden.clear();
            (self.picked, self.touched, self.lamps) = (None, false, 0.);
            self.glide = Glide::at(eye);
        } else if !self.touched || (step.camera.is_some() && was.as_ref().is_some_and(|was| was.camera != step.camera)) {
            self.touched = false;
            self.glide.send(eye);
        }
        if anew(|step| json!(step.overlay)) {
            self.mode = step.overlay.as_ref().and_then(|named| MODES.iter().find(|mode| mode.2 == *named)).map_or(Mode::Lit, |mode| mode.0);
        }
        let names: Vec<String> = model.clips().iter().map(|clip| clip.name.clone()).collect();
        let on = |name: &str| names.iter().position(|clip| clip == name).map(|clip| (clip, model.clips()[clip].length));
        if anew(|step| json!([step.clip, step.time])) {
            self.play = step.clip.as_deref().and_then(on).map(|(clip, length)| Play { clip, at: step.time.unwrap_or(0.).clamp(0., length), length, runs: step.time.is_none(), speed: 1. });
            self.alone = Some(ALONE);
        } else if let Some(play) = self.play {
            // The clip that is on goes on where it was, unless it went.
            self.play = self.playing.as_deref().and_then(on).map(|(clip, length)| Play { clip, at: play.at.min(length), length, ..play });
        }
        self.playing = self.play.map(|play| names[play.clip].clone());
        if let Some(picked) = self.picked.take() {
            // Its place on the old model is none of the new one's.
            self.picked = model.parts().iter().position(|part| part.name == picked.name).map(|part| Picked { part, name: picked.name, spot: model.spot_of(part).map(|spot| (spot, model.place(spot))) });
        }
        if was.as_ref().is_none_or(|was| was.id != step.id || was.compare != step.compare) {
            self.compare = step.compare && before.is_some();
        }
        // Where the eye is that the step opens with.
        let ((turn, over), (tilt, up)) = (eye.turn.to_radians().sin_cos(), eye.tilt.to_radians().sin_cos());
        let ahead = [turn * up, tilt, over * up];
        let pins = step.pins.iter().filter_map(|pin| {
            let spot = match (&pin.part, pin.at) {
                (Some(name), _) => model.parts().iter().position(|part| part.name == *name).and_then(|part| model.spot_of(part)).or_else(|| model.spot(model.bone(name, ahead)?)),
                (None, Some(at)) => model.spot(at),
                _ => None,
            };
            Some((spot?, SharedString::from(pin.text.clone())))
        }).collect();
        if let Some(shot) = &mut self.shot {
            shot.pins.clear();
        }
        self.on = Some(On { clips: crate::solids::said(&names), step, model, before, pins });
    }

    /// The picture's sides in the screen's pixels.
    fn sides(&self) -> (u32, u32) {
        self.spot.get().map_or((900, 900), |spot| ((f32::from(spot.size.width) * self.dense) as u32, (f32::from(spot.size.height) * self.dense) as u32))
    }
}

// How it is looked at.
impl Viewport {
    /// What is drawn, but where from.
    fn view(&self, on: &On, eye: Eye) -> View {
        let mut view = View::new(eye);
        (view.mode, view.light) = (self.mode, eye.turn + self.lamps);
        view.pose = self.play.map(|play| (play.clip, play.at));
        view.hidden = hides(&on.model, &self.hidden);
        view.picked = self.picked.as_ref().and_then(|picked| u16::try_from(picked.part).ok());
        let [_, r, g, b] = accent().to_be_bytes();
        view.accent = [r, g, b];
        (view.grid, view.person, view.backdrop) = (self.grid, self.person, self.backdrop);
        view.pins = on.pins.iter().map(|pin| pin.0).chain(self.picked.as_ref().and_then(|picked| picked.spot).map(|spot| spot.0)).collect();
        view
    }

    /// Asks the stage for what is to be seen now: once a frame, from the frame that has room for
    /// it. Asked for the same again, the stage does nothing.
    fn ask(&mut self, moves: bool, cx: &mut Context<Self>) {
        let (Some(on), (wide, high)) = (&self.on, self.sides()) else { return };
        if wide < 8 || high < 8 {
            return;
        }
        // No faster than anybody sees: a display of 240 Hz would have it draw without a rest.
        if moves && self.asked.elapsed() < if self.glide.still() { PLAYS } else { MOVES } {
            return;
        }
        let view = self.view(on, self.glide.now);
        let before = on.before.as_ref().filter(|_| self.compare).map(|model| {
            let mut view = View { hidden: hides(model, &self.hidden), picked: None, pins: Vec::new(), ..view.clone() };
            view.pose = self.playing.as_ref().and_then(|name| Some((model.clips().iter().position(|clip| clip.name == *name)?, self.play?.at)));
            Side { model: model.clone(), view }
        });
        let want = Want { now: Side { model: on.model.clone(), view }, before, line: self.line, wide, high, moves };
        self.asked = Instant::now();
        let stage = self.stage.get_or_insert_with(|| {
            let (made, told) = async_channel::bounded(1);
            cx.spawn(async move |this, cx| {
                while told.recv().await.is_ok() {
                    let there = this.update(cx, |viewport: &mut Viewport, cx| {
                        if let Some(shot) = viewport.stage.as_ref().and_then(Stage::take) {
                            viewport.show(Some(shot), cx);
                            cx.notify();
                        }
                        if viewport.stage.as_ref().is_some_and(Stage::broke) {
                            viewport.error = Some("This one could not be drawn.".into());
                            cx.notify();
                        }
                    });
                    if there.is_err() {
                        return;
                    }
                }
            }).detach();
            // Full, it is told already.
            Stage::new(move || made.try_send(()).unwrap_or_default())
        });
        stage.ask(want);
    }

    /// Turns to a side of it, or stays as it is turned, with all that is seen in view: or the
    /// picked part alone.
    fn aim(&mut self, turned: Option<[f32; 2]>, flat: bool, cx: &mut Context<Self>) {
        let Some(on) = &self.on else { return };
        let mut eye = Eye { flat, ..self.glide.to };
        if let Some([turn, tilt]) = turned {
            (eye.turn, eye.tilt) = (turn, tilt);
        }
        let mut view = self.view(on, eye);
        if let Some(picked) = self.picked.as_ref().filter(|_| turned.is_none()) {
            (view.hidden, view.person) = ((0..on.model.parts().len()).map(|part| part != picked.part).collect(), false);
        }
        self.touched = turned != Some(FROM) || flat;
        self.aims += 1;
        let (nth, model, (wide, high)) = (self.aims, on.model.clone(), self.sides());
        cx.spawn(async move |this, cx| {
            let eye = cx.background_executor().spawn(async move { Studio::new().fit(&model, &view, wide, high) }).await;
            this.update(cx, |viewport, cx| {
                if viewport.aims == nth {
                    viewport.glide.send(eye);
                    cx.notify();
                }
            }).ok();
        }).detach();
    }

    /// Where on the canvas, from its corner, in the window's pixels.
    fn on_canvas(&self, at: Point<Pixels>) -> Option<([f32; 2], [f32; 2])> {
        let spot = self.spot.get()?;
        Some(([f32::from(at.x - spot.origin.x), f32::from(at.y - spot.origin.y)], [f32::from(spot.size.width), f32::from(spot.size.height)]))
    }

    /// Finds what is under a point of the canvas, off the window's thread: picked, or gone to.
    fn pick(&mut self, at: Point<Pixels>, goes: bool, cx: &mut Context<Self>) {
        let (Some(on), Some(([x, y], [wide, high]))) = (&self.on, self.on_canvas(at)) else { return };
        // Left of the line it is what the model was: there is nothing of it to change.
        if self.compare && on.before.is_some() && x < self.line * wide {
            return;
        }
        let (model, view) = (on.model.clone(), self.view(on, self.glide.now));
        cx.spawn(async move |this, cx| {
            let found = model.clone();
            let hit = cx.background_executor().spawn(async move { Studio::new().pick(&model, &view, wide as u32, high as u32, x, y) }).await;
            this.update(cx, |viewport, cx| {
                // Of the model that is still there.
                if viewport.on.as_ref().is_some_and(|on| Arc::ptr_eq(&on.model, &found)) {
                    viewport.hit(hit, goes, cx);
                }
            }).ok();
        }).detach();
    }

    fn hit(&mut self, hit: Option<Hit>, goes: bool, cx: &mut Context<Self>) {
        let Some(on) = &self.on else { return };
        match hit {
            Some(hit) if goes => {
                let part = &on.model.parts()[hit.part];
                let (now, near) = (self.glide.to, span(part.low, part.high) * 1.6);
                // On a clip the point is not where its file has it: no nearer, then, than sees it all.
                self.glide.send(Eye { at: hit.at, far: (now.far * 0.5).max(near.min(now.far)), ..now });
                self.touched = true;
            }
            Some(hit) => self.picked = Some(Picked { part: hit.part, name: on.model.parts()[hit.part].name.clone(), spot: Some((hit.spot, hit.at)) }),
            None if goes => return self.aim(Some(FROM), false, cx),
            None => self.picked = None,
        }
        cx.notify();
    }

    fn press(&mut self, drag: Drag, at: Point<Pixels>, window: &mut Window, cx: &mut Context<Self>) {
        self.press = Some(Press { drag, last: at, moved: false, at: Instant::now() });
        self.list = None;
        window.focus(&self.focus, cx);
        cx.notify();
    }

    /// The pointer moved with something held: wherever it is, on the canvas or past its edge.
    fn drags(&mut self, event: &MouseMoveEvent, cx: &mut Context<Self>) {
        let Some(press) = &mut self.press else { return };
        if event.pressed_button.is_none() {
            return self.let_go(cx);
        }
        let by = event.position - press.last;
        let by = [f32::from(by.x), f32::from(by.y)];
        if !press.moved && by[0].hypot(by[1]) <= 3. && matches!(press.drag, Drag::Turn | Drag::Pan | Drag::Lamps) {
            return;
        }
        let since = press.at.elapsed().as_secs_f32();
        (press.moved, press.last, press.at) = (true, event.position, Instant::now());
        let share = |along: &Cell<Option<Bounds<Pixels>>>| along.get().map(|along| ((event.position.x - along.origin.x) / along.size.width.max(px(1.))).clamp(0., 1.));
        match press.drag {
            Drag::Turn => {
                self.glide.turn(by, since);
                self.touched = true;
            }
            Drag::Pan => {
                let (wide, high) = self.spot.get().map_or((900., 900.), |spot| (f32::from(spot.size.width), f32::from(spot.size.height)));
                self.glide.pan(by, wide, high);
                self.touched = true;
            }
            Drag::Lamps => self.lamps = (self.lamps + by[0] * 0.6).rem_euclid(360.),
            Drag::Line => self.line = share(&self.spot).unwrap_or(self.line),
            Drag::Veil => self.veil = share(&self.veiled).unwrap_or(self.veil),
            Drag::Scrub(_) => {
                if let (Some(play), Some(share)) = (&mut self.play, share(&self.slider)) {
                    play.runs = false;
                    play.put(share);
                }
            }
        }
        cx.notify();
    }

    fn let_go(&mut self, cx: &mut Context<Self>) {
        let Some(press) = self.press.take() else { return };
        match press.drag {
            Drag::Turn if press.moved => self.glide.let_go(press.at.elapsed().as_secs_f32()),
            Drag::Scrub(ran) => {
                if let Some(play) = &mut self.play {
                    play.runs = ran;
                }
            }
            _ => {}
        }
        cx.notify();
    }

    /// Plays or stops the clip, or another one; with none on, the first.
    fn plays(&mut self, clip: Option<Option<usize>>, cx: &mut Context<Self>) {
        let Some(on) = &self.on else { return };
        let begin = |clip: usize| on.model.clips().get(clip).map(|one| Play { clip, at: 0., length: one.length, runs: true, speed: self.play.map_or(1., |play| play.speed) });
        self.alone = None;
        self.play = match (clip, self.play) {
            (Some(clip), _) => clip.and_then(begin),
            (None, Some(play)) => Some(Play { runs: !play.runs, ..play }),
            (None, None) => begin(0),
        };
        self.playing = self.play.and_then(|play| Some(on.model.clips().get(play.clip)?.name.clone()));
        cx.notify();
    }

    fn hide(&mut self, name: &str, cx: &mut Context<Self>) {
        if !self.hidden.remove(name) {
            self.hidden.insert(name.to_string());
            self.picked.take_if(|picked| picked.name == name);
        }
        cx.notify();
    }

    /// Shows a part and nothing else, or everything again when it is so already.
    fn only(&mut self, name: &str, cx: &mut Context<Self>) {
        let Some(on) = &self.on else { return };
        let others: HashSet<String> = on.model.parts().iter().map(|part| part.name.clone()).filter(|one| one != name).collect();
        self.hidden = if self.hidden == others { HashSet::new() } else { others };
        cx.notify();
    }

    /// Says what was typed to the chat, with the part that is picked and the place on it.
    fn tell(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let (Some((field, _)), Some(on), Some(picked)) = (&self.field, &self.on, &self.picked) else { return };
        let words = field.read(cx).value().trim().to_string();
        if words.is_empty() {
            return;
        }
        let about = about(&on.step, &on.model, picked, self.play.filter(|play| !play.runs).map(|play| (on.model.clips()[play.clip].name.as_str(), play.at)));
        field.update(cx, |field, cx| field.set_value("", window, cx));
        let (link, session, said) = (self.link.clone(), self.chat.session.clone(), words.clone());
        cx.spawn_in(window, async move |this, cx| {
            let sent = cx.background_executor().spawn(async move { link.call("chat.write", json!({"session": session, "text": words, "about": about})) }).await;
            this.update_in(cx, |viewport, window, cx| {
                viewport.error = sent.err().map(|refused| refused.words().into());
                // Refused, the words are the field's again, unless more was typed since.
                if viewport.error.is_some() && let Some((field, _)) = &viewport.field && field.read(cx).value().is_empty() {
                    field.update(cx, |field, cx| field.set_value(said, window, cx));
                }
                cx.notify();
            }).ok();
        }).detach();
    }

    fn key(&mut self, event: &KeyDownEvent, window: &mut Window, cx: &mut Context<Self>) {
        let key = event.keystroke.key.as_str();
        // A key typed in the field is a word of it.
        if key != "escape" && self.field.as_ref().is_some_and(|(field, _)| field.focus_handle(cx).is_focused(window)) {
            return;
        }
        if event.keystroke.modifiers.modified() {
            return;
        }
        let picked = self.picked.as_ref().map(|picked| picked.name.clone());
        let (wide, high, large) = (900., 900., self.large());
        match key {
            "f" => self.aim(None, self.glide.to.flat, cx),
            "5" => self.aim(None, !self.glide.to.flat, cx),
            "space" if self.focus.is_focused(window) && self.on.as_ref().is_some_and(|on| !on.clips.is_empty()) => self.plays(None, cx),
            "w" => self.mode = if self.mode == Mode::Wire { Mode::Lit } else { Mode::Wire },
            "c" => self.mode = if self.mode == Mode::Clay { Mode::Lit } else { Mode::Clay },
            "g" => self.grid = !self.grid,
            "p" => self.parts = !self.parts,
            "=" | "+" => self.glide.zoom(1.25, [0.; 2], wide, high, large),
            "-" => self.glide.zoom(0.8, [0.; 2], wide, high, large),
            "left" | "right" | "up" | "down" => {
                let to = self.glide.to;
                let by = match key { "left" => [-15., 0.], "right" => [15., 0.], "up" => [0., 15.], _ => [0., -15.] };
                self.glide.send(Eye { turn: to.turn + by[0], tilt: (to.tilt + by[1]).clamp(-89., 89.), ..to });
                self.touched = true;
            }
            "h" => match picked {
                Some(name) => self.hide(&name, cx),
                None => self.hidden.clear(),
            },
            "i" => {
                if let Some(name) = picked {
                    self.only(&name, cx);
                }
            }
            // Esc lets go of what is picked, then closes a window of its own.
            "escape" => {
                if self.list.take().is_none() && self.picked.take().is_none() && Apart::window(&self.chat.session, cx) == Some(window.window_handle()) {
                    return window.remove_window();
                }
            }
            _ => match SIDES.iter().find(|side| side.1 == key) {
                Some(side) => self.aim(Some(side.2), self.glide.to.flat, cx),
                None => return,
            },
        }
        cx.notify();
    }

    /// How large what is in view is, across.
    fn large(&self) -> f32 {
        self.on.as_ref().map_or(1., |on| { let (low, high) = on.model.bounds(); span(low, high) })
    }
}

/// What the chat is told of a part: a name to show the words under, and for the agent what was
/// made where, with the point as its recipe has it.
fn about(step: &Step, model: &Model, picked: &Picked, paused: Option<(&str, f32)>) -> Value {
    // As much as the engine takes of each (`Design::tell`).
    let cut = |words: String, most: usize| if words.chars().count() <= most { words } else { format!("{}\u{2026}", words.chars().take(most - 1).collect::<String>()) };
    let part = &model.parts()[picked.part];
    let of = if step.from.of.is_empty() { String::new() } else { format!(", {}", step.from.of.join(", ")) };
    let from = if part.from.is_empty() { String::new() } else { format!(", made at {}", part.from) };
    let on = picked.spot.map(|(_, at)| { let [x, y, z] = steps::as_made(at, part.put); format!(", at the point [{x:.3}, {y:.3}, {z:.3}] (metres, Z up, as the file it is made from has it)") }).unwrap_or_default();
    let clip = paused.map(|(clip, at)| format!(" The clip \"{clip}\" stood at {at:.2} s.")).unwrap_or_default();
    json!({
        "label": cut(format!("{} \u{b7} {}", step.title, picked.name), 120),
        "told": cut(format!("The person wrote this in the Viewport, looking at what you showed: \"{}\" ({}{of}), with a part of it picked: \"{}\"{from}{on}.{clip} Change it there, and it is shown again as it then is.", step.title, step.from.path, picked.name), 2000),
    })
}

/// Whether a picture and the model stand one over the other in a room, rather than side by side:
/// as shows the picture larger.
fn over_it((w, h): (f32, f32), (wide, high): (f32, f32)) -> bool {
    let fits = |wide: f32, high: f32| (wide / w.max(1.)).min(high / h.max(1.));
    fits(wide, high / 2.) > fits(wide / 2., high) * 1.05
}

/// The ink of what is written on the picture itself, by what is behind the model.
fn over_ink(behind: Backdrop) -> Hsla {
    match behind {
        Backdrop::Dark => rgb(INK2).into(),
        Backdrop::Grey => rgb(INK).into(),
        Backdrop::Light => Hsla::from(rgb(GROUND)).opacity(0.7),
    }
}

/// A key of the strip at the canvas's side: an icon, on a ground while what it shows is shown.
fn tool(id: &'static str, glyph: &'static str, does: &'static str, on: bool) -> Stateful<Div> {
    div().id(id).size(px(28.)).flex().flex_none().items_center().justify_center().rounded(px(7.)).cursor_pointer().border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
        .when(on, |key| key.bg(rgb(SELECTED))).hover(|key| key.bg(rgb(HOVER))).child(icon(glyph, 15, if on { INK } else { INK3 })).tooltip(tip(does))
}

/// A card over the canvas: a press on it is not one on the model.
fn card() -> Div {
    div().bg(rgb(CARD)).border_1().border_color(edge2()).rounded(px(9.)).on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())
        .on_mouse_down(MouseButton::Right, |_, _, cx| cx.stop_propagation())
}

/// A thin line to drag a round thing along; where it is on the window is left in `along`.
fn along(share: f32, along: Rc<Cell<Option<Bounds<Pixels>>>>) -> Div {
    div().relative().w_full().h(px(3.)).rounded_full().bg(rgb(PRESSABLE))
        .child(canvas(move |bounds, _, _| along.set(Some(bounds)), |_, _, _, _| {}).absolute().size_full())
        .child(div().absolute().left_0().top_0().h_full().rounded_full().bg(rgb(INK2)).w(relative(share)))
        .child(div().absolute().top(px(-3.5)).left(relative(share)).ml(px(-5.)).size(px(10.)).rounded_full().bg(rgb(INK)))
}

// How it is drawn.
impl Viewport {
    /// One line of a list over the canvas: what it says, and its key.
    fn line_of(id: impl Into<gpui::ElementId>, label: &str, key: &'static str, on: bool) -> Stateful<Div> {
        over(id, label.to_string(), on).h(px(28.)).child(div().flex_1().min_w(px(18.))).child(div().font_family(MONO).text_size(px(11.)).text_color(rgb(INK3)).child(key))
    }

    /// A list under its key, or over it: closed by a press anywhere else.
    fn listed(&self, id: &'static str, up: bool, lines: Vec<Stateful<Div>>, cx: &mut Context<Self>) -> Div {
        let list = div().id(id).occlude().when(up, |list| list.mb(px(6.))).when(!up, |list| list.mt(px(4.))).min_w(px(168.)).max_w(px(260.)).max_h(px(320.)).overflow_y_scroll().p(px(4.)).rounded(px(10.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col()
            .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())
            .on_mouse_down_out(cx.listener(|viewport, _, _, cx| {
                viewport.list = None;
                cx.notify();
            })).children(lines);
        if up {
            div().absolute().top_0().left_0().child(deferred(anchored().anchor(gpui::Anchor::BottomLeft).snap_to_window().child(list)).with_priority(1))
        } else {
            div().absolute().top_full().right_0().child(dropped(id, list))
        }
    }

    /// The key a list opens from.
    fn opener(&self, id: &'static str, label: impl Into<SharedString>, list: List, does: &'static str, cx: &mut Context<Self>) -> Stateful<Div> {
        let open = self.list == Some(list);
        let key = over(id, label, open).child(div().ml(px(4.)).child(icon("chevron-down", 12, INK3))).when(!open, |key| key.tooltip(tip(does)));
        drops(key, open, cx.listener(move |viewport, open: &bool, _, cx| {
            viewport.list = (!*open).then_some(list);
            cx.notify();
        }))
    }

    /// The row over the canvas: what it is and what it comes to, how it is drawn and from where.
    fn top(&self, step: &Step, own: bool, cx: &mut Context<Self>) -> Div {
        let comes = self.on.as_ref().map(|on| {
            let numbers = on.model.numbers();
            let ([_, low, _], [_, high, _]) = on.model.bounds();
            let mut said = format!("{} tris   {} {}", count(numbers.triangles), numbers.materials, if numbers.materials == 1 { "material" } else { "materials" });
            if numbers.bones > 0 {
                said.push_str(&format!("   {} bones", numbers.bones));
            }
            format!("{said}   {} high", metres(high - low))
        });
        let bones = self.on.as_ref().is_some_and(|on| on.model.has_bones());
        let modes = (self.list == Some(List::Modes)).then(|| {
            let lines = MODES.iter().filter(|mode| bones || mode.0 != Mode::Bones).enumerate().map(|(at, (mode, name, _))| {
                let mode = *mode;
                Self::line_of(("mode", at), name, match mode { Mode::Clay => "C", Mode::Wire => "W", _ => "" }, mode == self.mode).on_click(cx.listener(move |viewport, _, _, cx| {
                    (viewport.mode, viewport.list) = (mode, None);
                    cx.notify();
                }))
            }).collect();
            self.listed("modes", false, lines, cx)
        });
        let flat = self.glide.to.flat;
        let sides = (self.list == Some(List::Sides)).then(|| {
            let mut lines: Vec<Stateful<Div>> = SIDES.iter().enumerate().map(|(at, (name, key, turned))| {
                let turned = *turned;
                Self::line_of(("side", at), name, key, false).on_click(cx.listener(move |viewport, _, _, cx| {
                    viewport.list = None;
                    viewport.aim(Some(turned), viewport.glide.to.flat, cx);
                    cx.notify();
                }))
            }).collect();
            lines.push(Self::line_of("flat", "Without depth", "5", flat).on_click(cx.listener(move |viewport, _, _, cx| {
                viewport.list = None;
                viewport.aim(None, !flat, cx);
                cx.notify();
            })));
            self.listed("sides", false, lines, cx)
        });
        let named = MODES.iter().find(|mode| mode.0 == self.mode).map_or("Lit", |mode| mode.1);
        div().w_full().h(px(36.)).flex_none().pl(px(14.)).pr(px(8.)).flex().items_center().gap(px(2.))
            .child(div().flex_none().max_w(relative(0.45)).truncate().text_size(px(13.)).font_weight(FontWeight::MEDIUM).child(SharedString::from(step.title.clone())))
            .children(self.loading.then(|| appears("reads", div().ml(px(8.)).size(px(6.)).flex_none().rounded_full().bg(rgb(LIVE)))))
            // In a narrow room what it comes to gives way first, so the keys stay.
            .child(div().flex_1().min_w_0().truncate().mx(px(10.)).font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).children(comes))
            .child(div().relative().flex_none().child(self.opener("mode", named, List::Modes, "How it is drawn", cx)).children(modes))
            .child(div().relative().flex_none().child(self.opener("side", "View", List::Sides, "Look from a side", cx)).children(sides))
            .child(corner("fit", "target", "See all of it, or the picked part (F)").on_click(cx.listener(|viewport, _, _, cx| viewport.aim(None, viewport.glide.to.flat, cx))))
            .children((!own).then(|| corner("full", "maximize", "Full screen").on_click(cx.listener(|viewport, _, _, cx| Own::open(cx.entity(), &viewport.chat, cx)))))
    }

    /// The keys at the canvas's side.
    fn tools(&self, step: &Step, cx: &mut Context<Self>) -> Div {
        let set = |change: fn(&mut Viewport)| cx.listener(move |viewport: &mut Viewport, _: &gpui::ClickEvent, _, cx| {
            change(viewport);
            cx.notify();
        });
        card().p(px(2.)).flex().flex_col().gap(px(2.))
            .child(tool("parts", "layers", "Its parts (P)", self.parts).on_click(set(|viewport| viewport.parts = !viewport.parts)))
            .child(tool("grid", "grid", "A grid on the floor, in metres (G)", self.grid).on_click(set(|viewport| viewport.grid = !viewport.grid)))
            .child(tool("person", "user", "A person of 1.75 m beside it", self.person).on_click(set(|viewport| {
                viewport.person = !viewport.person;
            })))
            .child(tool("behind", if self.backdrop == Backdrop::Light { "sun" } else { "moon" }, "What is behind it: dark, grey, light", self.backdrop != Backdrop::Dark).on_click(set(|viewport| {
                viewport.backdrop = match viewport.backdrop { Backdrop::Dark => Backdrop::Grey, Backdrop::Grey => Backdrop::Light, Backdrop::Light => Backdrop::Dark };
            })))
            .children(step.before.is_some().then(|| tool("before", "columns-2", "Before and now", self.compare).on_click(set(|viewport| viewport.compare = !viewport.compare))))
            .children(self.reference.is_some().then(|| tool("reference", "file-image", "The picture it is made after: beside it, over it, away", self.beside != Guide::Away).on_click(set(|viewport| {
                viewport.beside = match viewport.beside { Guide::Away => Guide::Beside, Guide::Beside => Guide::Over, Guide::Over => Guide::Away };
            }))))
    }

    /// The model's parts, each to be picked and hidden.
    fn parted(&self, cx: &mut Context<Self>) -> Option<Div> {
        let on = self.on.as_ref().filter(|_| self.parts)?;
        let many = on.model.parts().len();
        let some = !self.hidden.is_empty();
        let rows = uniform_list("parts-of-it", many, cx.processor(|viewport: &mut Viewport, range: std::ops::Range<usize>, _, cx| {
            let Some(on) = &viewport.on else { return Vec::new() };
            range.filter_map(|at| {
                let part = on.model.parts().get(at)?;
                let (picked, gone) = (viewport.picked.as_ref().is_some_and(|picked| picked.part == at), viewport.hidden.contains(&part.name));
                let (name, hides) = (part.name.clone(), part.name.clone());
                Some(div().id(("part", at)).group("part").w_full().h(px(28.)).pl(px(8.)).pr(px(3.)).flex().items_center().gap(px(6.)).rounded(px(7.)).cursor_pointer().text_size(px(12.5))
                    .text_color(rgb(if gone { INK3 } else if picked { INK } else { 0xCFCFCF })).when(picked, |row| row.bg(rgb(SELECTED))).hover(|row| row.bg(rgb(HOVER)))
                    .child(div().flex_1().min_w_0().truncate().when(gone, |name| name.line_through()).child(SharedString::from(name.clone())))
                    .child(div().flex_none().font_family(MONO).text_size(px(11.)).text_color(rgb(INK3)).when(!gone, |count| count.group_hover("part", |count| count.invisible())).child(if gone { String::new() } else { count(part.triangles) }))
                    .child(div().id(("eye", at)).size(px(22.)).flex_none().flex().items_center().justify_center().rounded(px(6.)).hover(|key| key.bg(rgb(PRESSABLE)))
                        .when(!gone, |key| key.invisible().group_hover("part", |key| key.visible()))
                        .child(icon(if gone { "eye-off" } else { "eye" }, 14, INK2)).on_click(cx.listener(move |viewport, _, _, cx| {
                            cx.stop_propagation();
                            viewport.hide(&hides, cx);
                        })))
                    .on_click(cx.listener(move |viewport, event: &gpui::ClickEvent, _, cx| {
                        let Some(on) = &viewport.on else { return };
                        if event.click_count() == 2 {
                            return viewport.only(&name, cx);
                        }
                        let spot = on.model.spot_of(at).map(|spot| (spot, on.model.place(spot)));
                        viewport.picked = Some(Picked { part: at, name: name.clone(), spot });
                        cx.notify();
                    })))
            }).collect::<Vec<_>>()
        })).h(px((many as f32 * 28.).min(336.))).w_full();
        Some(card().w(px(236.)).p(px(4.)).flex().flex_col()
            .child(div().h(px(28.)).pl(px(8.)).flex().items_center().text_size(px(12.)).text_color(rgb(INK3))
                .child(div().flex_1().child(format!("{many} {}", if many == 1 { "part" } else { "parts" })))
                .children(some.then(|| over("all", "Show all", false).on_click(cx.listener(|viewport, _, _, cx| {
                    viewport.hidden.clear();
                    cx.notify();
                })))))
            .child(rows))
    }

    /// The bar that plays its clips: the key, which clip, where in it, and how fast.
    fn bar(&self, wide: f32, cx: &mut Context<Self>) -> Option<Div> {
        let on = self.on.as_ref().filter(|on| !on.clips.is_empty())?;
        let play = self.play;
        let list = (self.list == Some(List::Clips)).then(|| {
            let lines = std::iter::once((None, "Stand still")).chain(on.clips.iter().enumerate().map(|(at, name)| (Some(at), name.as_str()))).enumerate().map(|(at, (clip, name))| {
                let long = clip.and_then(|clip| on.model.clips().get(clip)).map(|clip| format!("{:.1} s", clip.length)).unwrap_or_default();
                over(("clip", at), name.to_string(), clip == play.map(|play| play.clip)).h(px(28.)).child(div().flex_1().min_w(px(18.))).child(div().font_family(MONO).text_size(px(11.)).text_color(rgb(INK3)).child(long))
                    .on_click(cx.listener(move |viewport, _, _, cx| {
                        viewport.list = None;
                        viewport.plays(Some(clip), cx);
                    }))
            }).collect();
            self.listed("clips", true, lines, cx)
        });
        let name = play.and_then(|play| on.clips.get(play.clip).cloned()).unwrap_or_else(|| "Stands still".into());
        let runs = play.is_some_and(|play| play.runs);
        let share = play.filter(|play| play.length > 0.).map_or(0., |play| (play.at / play.length).clamp(0., 1.));
        let bar = card().h(px(30.)).px(px(2.)).flex().items_center().gap(px(2.))
            .child(over("play", "", false).px(px(5.)).child(icon(if runs { "pause" } else { "play" }, 12, INK)).tooltip(tip("Play or pause (Space)")).on_click(cx.listener(|viewport, _, _, cx| viewport.plays(None, cx))))
            .child(div().relative().flex_none().children(list).child(self.opener("clip", name, List::Clips, "Choose what it does", cx).max_w(px(160.))));
        let Some(play) = play.filter(|_| wide >= 300.) else { return Some(bar) };
        Some(bar.w_full().max_w(px(460.))
            .child(div().id("slider").flex_1().min_w_0().h(px(24.)).mx(px(6.)).flex().items_center().cursor_pointer().child(along(share, self.slider.clone()))
                .on_mouse_down(MouseButton::Left, cx.listener(move |viewport, event: &MouseDownEvent, window, cx| {
                    viewport.press(Drag::Scrub(runs), event.position, window, cx);
                    viewport.drags(&MouseMoveEvent { position: event.position, pressed_button: Some(MouseButton::Left), modifiers: event.modifiers }, cx);
                    cx.stop_propagation();
                })))
            .children((wide >= 420.).then(|| div().flex_none().font_family(MONO).text_size(px(11.)).text_color(rgb(INK3)).child(format!("{:.2} / {:.2} s", play.at, play.length))))
            .child(over("speed", format!("{}x", play.speed), play.speed != 1.).font_family(MONO).text_size(px(11.)).tooltip(tip("How fast it plays")).on_click(cx.listener(|viewport, _, _, cx| {
                if let Some(play) = &mut viewport.play {
                    // Slower first: what is looked for in a clip is seen slowly.
                    let at = SPEEDS.iter().position(|speed| *speed == play.speed).unwrap_or(2);
                    play.speed = SPEEDS[(at + SPEEDS.len() - 1) % SPEEDS.len()];
                }
                cx.notify();
            }))))
    }

    /// The picked part, what can be done with it, and the field to say something of it.
    fn asks(&self, field: &Entity<TextareaState>, cx: &mut Context<Self>) -> Option<Div> {
        let (on, picked) = (self.on.as_ref()?, self.picked.as_ref()?);
        let part = on.model.parts().get(picked.part)?;
        let sides: [String; 3] = std::array::from_fn(|k| metres(part.high[k] - part.low[k]));
        let [x, y, z] = &sides;
        let made_of = if picked.name.starts_with(&part.material) { String::new() } else { part.material.clone() };
        let details = [made_of, format!("{} tris", count(part.triangles)), format!("{x} x {z} x {y}"), part.from.clone()].into_iter().filter(|said| !said.is_empty()).collect::<Vec<_>>().join("   ");
        let (agent, ready) = (self.chat.model.as_deref().map_or("the agent".to_string(), model_name), !field.read(cx).value().is_empty());
        let hint = format!("Tell {agent} what to change in {}", picked.name);
        let (hides, only) = (picked.name.clone(), picked.name.clone());
        Some(card().w_full().max_w(px(620.)).rounded(px(12.)).flex().flex_col()
            .child(div().w_full().h(px(32.)).pl(px(14.)).pr(px(4.)).flex().items_center().gap(px(10.)).border_b_1().border_color(edge())
                .child(div().flex_none().max_w(relative(0.5)).truncate().text_size(px(12.5)).font_weight(FontWeight::MEDIUM).child(SharedString::from(picked.name.clone())))
                .child(div().flex_1().min_w_0().truncate().font_family(MONO).text_size(px(11.)).text_color(rgb(INK3)).child(details))
                .child(div().flex().flex_none()
                    .child(corner("only", "target", "Only this, or all again (I)").size(px(26.)).on_click(cx.listener(move |viewport, _, _, cx| viewport.only(&only, cx))))
                    .child(corner("hide", "eye-off", "Hide it (H)").size(px(26.)).on_click(cx.listener(move |viewport, _, _, cx| viewport.hide(&hides, cx))))
                    .child(corner("unpick", "x", "Let go of it (Esc)").size(px(26.)).on_click(cx.listener(|viewport, _, _, cx| {
                        viewport.picked = None;
                        cx.notify();
                    })))))
            .child(div().w_full().min_h(px(42.)).pl(px(6.)).pr(px(8.)).py(px(4.)).flex().items_center().gap(px(8.))
                .child(div().flex_1().min_w_0().relative().text_size(px(14.))
                    .when(!ready, |field| field.child(div().absolute().left(px(8.)).right_0().top_0().bottom_0().flex().items_center().text_color(rgb(INK3)).child(div().truncate().child(SharedString::from(hint)))))
                    .child(Textarea::new(field).appearance(false).context_menu(crate::fields::menu(field))))
                .child(div().id("tell").size(px(28.)).flex().flex_none().items_center().justify_center().rounded(px(8.)).bg(rgb(INK)).cursor_pointer().tab_index(0).focus_visible(ring)
                    .hover(|key| key.bg(rgb(0xFFFFFF))).child(icon("arrow-up", 16, GROUND)).on_click(cx.listener(|viewport, _, window, cx| viewport.tell(window, cx))))))
    }

    /// What the agent points at, on the picture where it is; what stands behind something is dim.
    fn pinned(&self, wide: f32, high: f32) -> Vec<Div> {
        let (Some(on), Some(shot)) = (&self.on, &self.shot) else { return Vec::new() };
        let mut out: Vec<Div> = on.pins.iter().zip(&shot.pins).enumerate().filter_map(|(at, ((_, text), pin))| {
            let pin = (*pin)?;
            let (x, y) = (pin.x * wide, pin.y * high);
            if !(0. ..=wide).contains(&x) || !(0. ..=high).contains(&y) {
                return None;
            }
            // Its words are on the side there is room for them.
            let left = x > wide * 0.62;
            Some(div().absolute().top(px(y - 9.)).when(left, |pin| pin.right(px(wide - x - 9.)).flex_row_reverse()).when(!left, |pin| pin.left(px(x - 9.))).flex().items_start().gap(px(5.)).opacity(if pin.seen { 1. } else { 0.4 })
                .child(div().size(px(18.)).flex_none().flex().items_center().justify_center().rounded_full().bg(rgb(accent())).border_1().border_color(gpui::rgba(0x00000055)).text_size(px(11.)).font_weight(FontWeight::MEDIUM).text_color(rgb(GROUND)).child(format!("{}", at + 1)))
                .children((pin.seen && !text.is_empty()).then(|| div().max_w(px((wide * 0.4).clamp(80., 240.))).px(px(7.)).py(px(1.)).rounded(px(6.)).bg(gpui::rgba(0x171717E6)).border_1().border_color(edge2()).text_size(px(12.)).text_color(rgb(INK)).child(text.clone()))))
        }).collect();
        // The point picked, last of the view's.
        if self.picked.as_ref().is_some_and(|picked| picked.spot.is_some()) && let Some(Some(pin)) = shot.pins.get(on.pins.len()) && pin.seen {
            out.push(div().absolute().left(px(pin.x * wide - 5.)).top(px(pin.y * high - 5.)).size(px(10.)).rounded_full().border_2().border_color(rgb(accent())).bg(gpui::rgba(0x0000004D)));
        }
        out
    }

    /// The three ways of the file it is made from, X to its left, Y behind it and Z up, turned as
    /// the model is: a press on one looks along it.
    fn compass(&self, cx: &mut Context<Self>) -> Div {
        const WIDE: f32 = 58.;
        let (across, up, toward) = self.glide.now.ways();
        // The recipe's ways as the file has them: Y up, and what it calls behind is away from its front.
        let ways: [(&str, u32, [f32; 3], [f32; 2]); 3] = [("X", 0xE5615A, [1., 0., 0.], [90., 0.]), ("Y", 0x6FBF5A, [0., 0., -1.], [180., 0.]), ("Z", 0x5C93EE, [0., 1., 0.], [0., 89.])];
        let dot = |a: [f32; 3], b: [f32; 3]| a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
        let mut ends: Vec<_> = ways.into_iter().enumerate().map(|(at, (name, color, way, look))| (at, name, color, [WIDE / 2. + dot(way, across) * 19., WIDE / 2. - dot(way, up) * 19.], dot(way, toward), look)).collect();
        ends.sort_by(|a, b| a.4.total_cmp(&b.4));
        let lines: Vec<_> = ends.iter().map(|end| (end.3, end.2)).collect();
        div().relative().size(px(WIDE)).child(canvas(|_, _, _| {}, move |bounds, _, window, _| {
            let on = |[x, y]: [f32; 2]| point(bounds.origin.x + px(x), bounds.origin.y + px(y));
            for (end, color) in &lines {
                let mut line = gpui::PathBuilder::stroke(px(1.5));
                line.move_to(on([WIDE / 2.; 2]));
                line.line_to(on(*end));
                if let Ok(line) = line.build() {
                    window.paint_path(line, rgb(*color));
                }
            }
        }).absolute().size_full()).children(ends.into_iter().map(|(at, name, color, [x, y], _, look)| {
            div().id(("way", at)).absolute().left(px(x - 7.)).top(px(y - 7.)).size(px(14.)).flex().items_center().justify_center().rounded_full().bg(rgb(color)).cursor_pointer()
                .text_size(px(9.)).font_weight(FontWeight::MEDIUM).text_color(rgb(GROUND)).child(name)
                .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())
                .on_click(cx.listener(move |viewport, _, _, cx| viewport.aim(Some(look), viewport.glide.to.flat, cx)))
        }))
    }

    /// The last few things shown, the newest last.
    fn strip(&self, cx: &mut Context<Self>) -> Option<Div> {
        if self.steps.len() < 2 {
            return None;
        }
        let now = std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map_or(0, |since| since.as_secs());
        let newest = self.steps.last().map(|step| step.id);
        Some(div().w_full().h(px(36.)).flex_none().px(px(8.)).border_t_1().border_color(edge()).child(div().id("steps").size_full().flex().items_center().gap(px(2.)).overflow_x_scroll().children(self.steps.iter().rev().map(|step| {
            let (id, on) = (step.id, Some(step.id) == self.shown);
            over(("step", id as usize), "", on).gap(px(6.))
                // Made since, while another is looked at.
                .children((newest == Some(id) && !on).then(|| div().size(px(6.)).flex_none().rounded_full().bg(rgb(LIVE))))
                .child(div().max_w(px(150.)).truncate().child(SharedString::from(step.title.clone())))
                .child(div().flex_none().font_family(MONO).text_size(px(11.)).text_color(rgb(INK3)).child(step.ago(now)))
                .when_some(step.note.clone(), |key, note| key.tooltip(tip(note)))
                .on_click(cx.listener(move |viewport, _, _, cx| {
                    viewport.shown = Some(id);
                    cx.notify();
                }))
        }))))
    }

    /// The picture itself, before and now either side of the line, and every frame's work: what
    /// is to be seen is asked for once the frame knows how much room there is.
    fn drawn(&self, moves: bool, cx: &mut Context<Self>) -> impl IntoElement + use<> {
        let (spot, this, held) = (self.spot.clone(), cx.weak_entity(), self.press.is_some());
        let (shot, line) = (self.shot.clone(), self.compare.then_some(self.line));
        // The panel's own corners, where the picture is at its foot.
        let round = px(if self.steps.len() < 2 { 12. } else { 0. });
        let corners = gpui::Corners { bottom_left: round, bottom_right: round, ..Default::default() };
        canvas(
            move |bounds, window, cx| {
                let was = spot.replace(Some(bounds));
                let dense = window.scale_factor();
                this.update(cx, |viewport, cx| {
                    viewport.dense = dense;
                    if was.is_some_and(|was| was.size != bounds.size) && viewport.on.is_some() && !viewport.touched {
                        // In another room it is as large as that has it.
                        let to = viewport.glide.to;
                        viewport.aim(Some([to.turn, to.tilt]), to.flat, cx);
                        viewport.touched = false;
                    }
                    viewport.ask(moves, cx);
                }).ok();
                this
            },
            move |bounds, this, window, _| {
                if held {
                    // Held, it follows the pointer past the canvas's edge.
                    let ends = this.clone();
                    window.on_mouse_event(move |event: &MouseMoveEvent, phase, _, cx| if phase.bubble() { this.update(cx, |viewport, cx| viewport.drags(event, cx)).ok(); });
                    window.on_mouse_event(move |_: &MouseUpEvent, phase, _, cx| if phase.capture() && !cx.has_active_drag() { ends.update(cx, |viewport, cx| viewport.up(cx)).ok(); });
                }
                let Some(shot) = shot else { return };
                let mut paint = |picture: &Arc<RenderImage>, from: f32, until: f32| {
                    let mask = Bounds::new(point(bounds.origin.x + bounds.size.width * from, bounds.origin.y), size(bounds.size.width * (until - from), bounds.size.height));
                    window.with_content_mask(Some(gpui::ContentMask { bounds: mask }), |window| drop(window.paint_image(bounds, bounds, corners, picture.clone(), 0, false)));
                };
                match (&shot.before, line) {
                    (Some(before), Some(line)) => {
                        paint(before, 0., line);
                        paint(&shot.now, line, 1.);
                    }
                    _ => paint(&shot.now, 0., 1.),
                }
            },
        ).size_full()
    }

    /// The held pointer was let go.
    fn up(&mut self, cx: &mut Context<Self>) {
        self.let_go(cx);
    }
}

impl Focusable for Viewport {
    fn focus_handle(&self, _: &App) -> FocusHandle {
        self.focus.clone()
    }
}

impl Render for Viewport {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        if self.stale && !self.reading {
            self.read(cx);
        }
        // Nothing is said of what has not been read yet.
        if !self.read {
            return div().into_any_element();
        }
        self.bring(cx);
        let Some(step) = self.step().cloned() else {
            return div().size_full().p(px(24.)).flex().flex_col().items_center().justify_center().gap(px(12.))
                .child(icon("file-asset", 28, INK3))
                .child(quiet("What the agent makes in 3D is shown here as it makes it: turn it, play it, point at it.").w_auto().max_w(px(300.)).text_center())
                .into_any_element();
        };
        crate::times::shown("viewport", "");
        // Moved to another window: the field is made again for it, with what was typed.
        let here = window.window_handle();
        let typed = if self.drawn_in != Some(here) {
            self.drawn_in = Some(here);
            self.field.take().map(|(field, _)| field.read(cx).value().to_string()).filter(|typed| !typed.is_empty())
        } else {
            None
        };
        let own = Apart::window(&self.chat.session, cx) == Some(here);
        let field = self.field.get_or_insert_with(|| {
            let field = cx.new(|cx| TextareaState::new(window, cx).auto_grow(1, 4).submit_on_enter(true));
            let heard = cx.subscribe_in(&field, window, |viewport: &mut Viewport, _, event: &InputEvent, window, cx| {
                if let InputEvent::PressEnter { shift: false, .. } = event {
                    viewport.tell(window, cx);
                }
            });
            if let Some(typed) = typed {
                field.update(cx, |field, cx| field.set_value(typed, window, cx));
            }
            (field, heard)
        }).0.clone();

        // The time since the last frame passes for what moves.
        let by = self.clock.elapsed().as_secs_f32().min(1. / 30.);
        self.clock = Instant::now();
        self.glide.step(by);
        if let Some(play) = self.play.as_mut().filter(|play| play.runs) {
            play.step(by);
            if let Some(left) = &mut self.alone {
                *left -= by;
                if *left <= 0. {
                    // Nobody asked for it to go on: it rests at its beginning.
                    (play.runs, play.at, self.alone) = (false, 0., None);
                }
            }
        }
        let moves = self.on.is_some() && (!self.glide.still() || self.play.is_some_and(|play| play.runs));
        if moves {
            window.request_animation_frame();
        }

        let (wide, high) = self.spot.get().map_or((0., 0.), |spot| (f32::from(spot.size.width), f32::from(spot.size.height)));
        let line = self.line;
        let compares = self.compare && self.shot.as_ref().is_some_and(|shot| shot.before.is_some());
        let ink = over_ink(self.backdrop);
        let hinted = wide >= 420. && !self.touched && self.picked.is_none() && self.last.is_some() && !compares;
        let grid = self.on.as_ref().filter(|_| self.grid).map(|on| format!("a square is {}", metres(relay_solid::studio::grid_step(&on.model, self.person))));
        let press = |drag: Drag| cx.listener(move |viewport: &mut Viewport, event: &MouseDownEvent, window, cx| {
            let drag = match (drag, event.modifiers) { (_, held) if held.alt => Drag::Lamps, (_, held) if held.shift => Drag::Pan, (drag, _) => drag };
            if event.click_count == 2 && event.button == MouseButton::Left {
                return viewport.pick(event.position, true, cx);
            }
            viewport.press(drag, event.position, window, cx);
        });
        let held = self.press.as_ref().map(|press| press.drag);
        let stage = div().id("viewport").relative().flex_1().min_w_0().min_h_0().overflow_hidden().track_focus(&self.focus)
            .cursor(if matches!(held, Some(Drag::Turn | Drag::Pan | Drag::Lamps)) { gpui::CursorStyle::ClosedHand } else { gpui::CursorStyle::OpenHand })
            .on_mouse_down(MouseButton::Left, press(Drag::Turn))
            .on_mouse_down(MouseButton::Right, press(Drag::Pan))
            .on_mouse_down(MouseButton::Middle, press(Drag::Pan))
            .on_mouse_up(MouseButton::Left, cx.listener(|viewport, event: &MouseUpEvent, _, cx| {
                if event.click_count < 2 && viewport.press.as_ref().is_some_and(|press| matches!(press.drag, Drag::Turn | Drag::Pan | Drag::Lamps) && !press.moved) {
                    viewport.pick(event.position, false, cx);
                }
                viewport.let_go(cx);
            }))
            .on_scroll(cx.listener(|viewport, event: &ScrollEvent, window, cx| {
                let Some(([x, y], [wide, high])) = viewport.on_canvas(event.position) else { return };
                let by = f32::from(event.delta.pixel_delta(window.line_height()).y);
                let large = viewport.large();
                viewport.glide.zoom((by / 240.).exp(), [x - wide / 2., y - high / 2.], wide, high, large);
                viewport.touched = true;
                cx.notify();
            }))
            .on_key_down(cx.listener(Self::key))
            .child(div().absolute().inset_0().child(self.drawn(moves, cx)))
            .children(self.reference.as_ref().filter(|_| self.beside == Guide::Over).map(|(_, (picture, _))| div().absolute().inset_0().opacity(self.veil).child(img(picture.clone()).size_full().object_fit(ObjectFit::Contain))))
            .children(self.pinned(wide, high))
            .children(compares.then(|| {
                let side = |says: &'static str| div().absolute().top(px(12.)).px(px(7.)).py(px(1.)).rounded(px(6.)).bg(gpui::rgba(0x171717CC)).text_size(px(11.5)).text_color(rgb(INK2)).child(says);
                div().absolute().inset_0()
                    .child(side("Before").right(relative(1. - line)).mr(px(10.)))
                    .child(side("Now").left(relative(line)).ml(px(10.)))
                    .child(div().id("line").absolute().top_0().bottom_0().left(relative(line)).ml(px(-10.)).w(px(20.)).flex().justify_center().items_center().cursor_col_resize()
                        .on_mouse_down(MouseButton::Left, cx.listener(|viewport, event: &MouseDownEvent, window, cx| {
                            viewport.press(Drag::Line, event.position, window, cx);
                            cx.stop_propagation();
                        }))
                        .child(div().absolute().top_0().bottom_0().left(px(9.5)).w(px(1.)).bg(rgb(INK)))
                        .child(div().relative().w(px(18.)).h(px(28.)).rounded(px(7.)).bg(rgb(INK)).flex().items_center().justify_center().gap(px(2.)).children((0..2).map(|_| div().w(px(1.5)).h(px(10.)).rounded_full().bg(rgb(GROUND))))))
            }))
            .child(div().absolute().top(px(8.)).left(px(8.)).flex().flex_col().gap(px(6.)).children(self.parted(cx))
                .children(self.error.clone().map(|error| card().px(px(10.)).py(px(6.)).max_w(px(360.)).text_size(px(12.5)).text_color(rgb(INK2)).child(error))))
            .child(div().absolute().top(px(8.)).right(px(8.)).child(self.tools(&step, cx)))
            // In a narrow room the field has its place.
            .children((wide >= 760. || self.picked.is_none()).then(|| div().absolute().left(px(6.)).bottom(px(6.)).child(self.compass(cx))))
            // Over the clip's bar, which may be as wide as the room.
            .children(grid.filter(|_| wide >= 760. || self.picked.is_none()).map(|grid| div().absolute().right(px(12.)).bottom(px(if wide < 760. && self.play.is_some() { 52. } else { 10. })).font_family(MONO).text_size(px(11.)).text_color(ink).child(grid)))
            .child(div().absolute().bottom(px(12.)).left(px(if wide < 760. && self.picked.is_some() { 12. } else { 72. })).right(px(if wide < 760. { 12. } else { 72. })).flex().flex_col().items_center().gap(px(8.))
                .children(hinted.then(|| div().px(px(8.)).py(px(2.)).rounded(px(6.)).bg(gpui::rgba(0x171717B3)).text_size(px(12.)).text_color(rgb(INK2)).child("Drag to turn it, click a part to say something of it")))
                .children(self.bar(wide, cx))
                .children(self.asks(&field, cx)));
        let beside = self.reference.as_ref().filter(|_| self.beside == Guide::Beside).map(|(_, (picture, (w, h)))| {
            let stacked = self.room.get().is_some_and(|room| over_it((*w as f32, *h as f32), (f32::from(room.size.width), f32::from(room.size.height))));
            (stacked, div().relative().flex_1().min_w_0().min_h_0().overflow_hidden().child(div().absolute().inset_0().p(px(8.)).child(img(picture.clone()).size_full().object_fit(ObjectFit::Contain))))
        });
        let veil = (self.beside == Guide::Over && self.reference.is_some()).then(|| card().absolute().top(px(8.)).right(px(48.)).h(px(32.)).w(px(180.)).px(px(12.)).flex().items_center().gap(px(10.)).text_size(px(12.)).text_color(rgb(INK2)).child("Picture")
            .child(div().id("veil").flex_1().h(px(24.)).flex().items_center().cursor_pointer().child(along(self.veil, self.veiled.clone()))
                .on_mouse_down(MouseButton::Left, cx.listener(|viewport, event: &MouseDownEvent, window, cx| {
                    viewport.press(Drag::Veil, event.position, window, cx);
                    viewport.drags(&MouseMoveEvent { position: event.position, pressed_button: Some(MouseButton::Left), modifiers: event.modifiers }, cx);
                    cx.stop_propagation();
                }))));
        let measured = self.room.clone();
        let room = div().relative().w_full().flex_1().min_h_0().flex().child(canvas(move |bounds, _, _| measured.set(Some(bounds)), |_, _, _, _| {}).absolute().size_full());
        let room = match beside {
            Some((stacked, picture)) => room.when(stacked, |room| room.flex_col()).child(picture).child(stage.children(veil)),
            None => room.child(stage.children(veil)),
        };
        div().size_full().flex().flex_col().child(self.top(&step, own, cx))
            .children(step.note.clone().map(|note| div().w_full().flex_none().px(px(14.)).pb(px(8.)).text_size(px(12.5)).text_color(rgb(INK2)).line_clamp(2).child(SharedString::from(note))))
            .child(room).children(self.strip(cx)).into_any_element()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn lid() -> Model {
        Model::read(include_bytes!("../../../crates/relay-solid/tests/lid.glb"), &|_| None).unwrap()
    }

    #[test]
    fn a_part_is_told_of_by_what_made_it() {
        let model = lid();
        let part = &model.parts()[0];
        let step = Step { title: "Lid".into(), from: steps::From { path: "art/lid.star".into(), of: vec!["lid".into()] }, ..Default::default() };
        let spot = model.spot_of(0).unwrap();
        let picked = Picked { part: 0, name: part.name.clone(), spot: Some((spot, [0.1, 0.2, 0.3])) };
        let said = about(&step, &model, &picked, Some(("Open", 0.5)));
        assert_eq!(said["label"], format!("Lid \u{b7} {}", part.name));
        let told = said["told"].as_str().unwrap();
        assert!(told.contains("art/lid.star, lid") && told.contains(&part.name) && told.contains("[0.100, -0.300, 0.200]") && told.contains("\"Open\" stood at 0.50 s"), "{told}");
        // Within what the engine takes, whatever a file calls its parts.
        let long = Picked { name: "long ".repeat(900), ..picked };
        let said = about(&step, &model, &long, None);
        assert!(said["label"].as_str().unwrap().chars().count() <= 120 && said["told"].as_str().unwrap().chars().count() <= 2000);
    }

    #[test]
    fn a_step_opens_as_the_agent_asked() {
        assert_eq!(opens(&Step::default()), (FROM, 1., None));
        let asked = Step { camera: Some(steps::Camera { turn: Some(200.), tilt: Some(200.), zoom: Some(f32::NAN), at: Some([1., 2., 3.]) }), ..Default::default() };
        assert_eq!(opens(&asked), ([200., 89.], 1., Some([1., 2., 3.])));
    }

    /// What `art_show` can ask for is a way this window draws (`OVERLAYS`, crates/relay-art/src/show.rs).
    #[test]
    fn every_way_the_agent_can_name_is_drawn() {
        let show = include_str!("../../../crates/relay-art/src/show.rs");
        let named = show.split("OVERLAYS: &[&str] = &[").nth(1).and_then(|rest| rest.split(']').next()).expect("the names relay-art takes");
        for name in named.split(',').map(|name| name.trim().trim_matches('"')).filter(|name| !name.is_empty()) {
            assert!(MODES.iter().any(|mode| mode.2 == name), "{name}");
        }
    }

    #[test]
    fn a_reference_stands_where_it_is_larger() {
        let (tall, wide) = ((700., 1400.), (1600., 900.));
        assert!(!over_it(tall, (656., 844.)) && over_it(wide, (656., 844.)));
        assert!(!over_it(wide, (2000., 700.)) && !over_it((0., 0.), (0., 0.)));
    }

    #[test]
    fn hidden_parts_are_known_by_name() {
        let model = lid();
        let name = model.parts()[0].name.clone();
        assert!(hides(&model, &HashSet::new()).is_empty());
        let gone = hides(&model, &HashSet::from([name, "none of its".to_string()]));
        assert!(gone[0] && gone.len() == model.parts().len());
    }
}

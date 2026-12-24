//! The Design tab: the design this chat draws, on a canvas beside it (design 55, sheet 6).
//!
//! It shows the newest design tied to the chat, and goes to another when the chat's agent
//! changes one; any design of the project can be opened from the list. A page is read whole
//! (`design.get`) when the tab is first drawn and again when the engine says the design changed
//! (`design.changed`), only while the tab is in view. It opens on the first artboard, and goes to
//! the one the chat's agent last drew on when that is out of view. Drag moves the page, the wheel
//! scrolls it (zooms with Ctrl), `+` and `-` and their keys at the top right zoom, `0` and the
//! zoom between them show the whole page, a double click (on what is no text) or a click on an
//! artboard's name shows that artboard. The key after them puts the design in a window of its own, full screen ([`Own`]);
//! Esc there, or closing it, brings it back to the panel. A click picks the layer under it, a second
//! click the one that holds it, and Shift adds a layer or takes it away; what is typed in the field
//! under the canvas is said to the chat (`chat.write` with `about`): the chat shows the words under
//! the layer's name, and the agent is told which layers by their ids.
//!
//! The person edits the page too. What a press takes hold of, what a drag shows and how an edit is
//! sent and undone are in `design/edit.rs`, what a drag comes to in `design/moves.rs`, what is drawn
//! over the page for it in `design/marks.rs`; a text written in place in `design/words.rs`, the
//! numbers of what is picked in `design/strip.rs`, the tree of layers in `design/layers.rs`, a
//! page's motion in `design/moving.rs`, and naming and deleting designs in `design/shelf.rs`.
//! Layers are drawn by hand in `design/adding.rs`, lined up in `design/align.rs`, copied and
//! pasted (pictures and words too) in `design/clip.rs`, given each other's looks in
//! `design/looks.rs`, measured apart in `design/gaps.rs` and saved as pictures in
//! `design/export.rs`; `design/find.rs` is the field that finds a layer or a design.
//!
//! A frame with a 3D model (`solids.rs`) is turned by dragging it, seen in depth or flat with the
//! two keys over it (`3` and `2` from the keyboard, the arrows turn it), and a second click on it
//! picks the part under the pointer. One with clips has a bar at its foot that plays them (Space).
//!
//! While the chat's agent writes a `design.draw` call, what it has written so far is drawn
//! (`relay_bus::design::draft`): the edits its markup stands for, run on a copy of the page,
//! every time more of it arrives. The call's answer, and the page read again, take its place.
mod adding;
mod align;
mod clip;
mod edit;
mod export;
mod find;
mod gaps;
mod layers;
mod looks;
mod marks;
mod moves;
mod moving;
mod plain;
mod shelf;
mod strip;
mod words;

use crate::canvas::{Fonts, Paint, Picture};
use crate::chat::model_name;
use crate::icons::icon;
use crate::link::Link;
use crate::panel::{heading, quiet};
use crate::terminal::corner;
use crate::solids::{Job, Playing, Solids, said};
use crate::theme::*;
use gpui::{
    AnyWindowHandle, App, Bounds, Context, Div, Entity, FocusHandle, Focusable, Hsla, KeyBinding, KeyDownEvent, ModifiersChangedEvent, MouseButton, MouseDownEvent, MouseMoveEvent, MouseUpEvent, Pixels, Point,
    RenderImage, ScrollEvent, SharedString, Subscription, WeakEntity, Window, anchored, canvas, deferred, div, font, prelude::*, px, relative, rgb, size,
};
use gpui_component::input::{InputEvent, Textarea, TextareaState, Undo};
use gpui_component::scroll::ScrollableElement as _;
use relay_bus::design::{Node, NodeKind, Styles, draft};
use relay_bus::ops::chat::ChatView;
use relay_bus::ops::design::GetOut;
use relay_client::design::geom::step_zoom;
use relay_client::design::layout::{Placed, place, place_again};
use relay_client::design::names::{display_name, node_caption};
use relay_client::design::{Camera, Rect, Scene, color, hit, shapes};
use serde_json::{Value, json};
use std::cell::{Cell, RefCell};
use std::collections::{BTreeMap, HashMap, HashSet};
use std::path::PathBuf;
use std::rc::Rc;
use std::sync::Arc;

/// The canvas's keys that the kit's Root would take for itself.
const CONTEXT: &str = "Design";
gpui::actions!(design, [Next, Before]);

/// A page and where its layers stand.
type Drawn = (Rc<Scene>, Rc<Placed>);

/// Room left round what is fitted to the tab.
const MARGIN: f64 = 40.;

/// How far above an artboard its name is written, how wide a press on it is taken, and the
/// narrowest artboard on screen that still gets one.
const NAME_ROOM: f64 = 18.;
const NAME_WIDE: f64 = 240.;
const NAME_FROM: f64 = 60.;

/// The artboard a layer stands on: the layer itself when it is one.
fn board<'a>(scene: &'a Scene, page: &str, layer: &'a str) -> &'a str {
    scene.ancestors(layer).into_iter().rev().find(|id| *id != page).unwrap_or(layer)
}

/// A page of a design as the engine answers it, read off the window's thread.
struct Opened {
    got: GetOut,
    /// The design's pages and the parts it keeps; `None` when only what changed on the page was
    /// read, which leaves both as they were.
    whole: Option<Vec<(String, String)>>,
    page: String,
    scene: Scene,
    pictures: HashMap<String, Option<Read>>,
    /// Where the files it shows are.
    assets: PathBuf,
}

impl Opened {
    /// `had` are the pictures held already; the others `nodes` show are read here.
    fn new(mut got: GetOut, whole: Option<Vec<(String, String)>>, page: String, scene: Scene, shows: Vec<String>, had: &HashSet<String>) -> Opened {
        let assets = PathBuf::from(std::mem::take(&mut got.assets_dir));
        let pictures = shows.into_iter().filter(|src| !had.contains(src)).map(|src| { let read = picture(&assets.join(&src)); (src, read) }).collect();
        Opened { got, whole, page, scene, pictures, assets }
    }
}

/// Reads what changed on the page held since `rev`, as `scene` holds it. `None` when that does
/// not say it all (a page changed, something moved to another, the last change is too long ago,
/// the layer just drawn is elsewhere): the page is then read whole.
fn since(link: &Link, id: i64, page: &str, rev: i64, mut scene: Scene, drew: Option<&str>, had: &HashSet<String>) -> Option<Opened> {
    let mut got: GetOut = link.read("design.get", json!({"design_id": id, "page": page, "since_rev": rev, "parts": true})).ok()?;
    if !got.left.is_empty() || got.nodes.iter().any(|node| node.kind == NodeKind::Page) {
        return None;
    }
    let (nodes, places) = (std::mem::take(&mut got.nodes), got.indexes.take()?);
    if nodes.len() != places.len() {
        return None;
    }
    let shows = nodes.iter().filter_map(|node| node.src.clone()).collect();
    scene.patch(nodes.into_iter().zip(places).collect(), got.removed.as_deref().unwrap_or_default()).ok()?;
    scene.set_styles(Styles { colors: std::mem::take(&mut got.colors), styles: std::mem::take(&mut got.styles) });
    if drew.is_some_and(|layer| scene.node(layer).is_none()) {
        return None;
    }
    Some(Opened::new(got, None, page.to_string(), scene, shows, had))
}

/// The page that holds `layer`, of the design's `pages`: a page itself, the parent of an
/// artboard, else the page whose layers of its kind name it (`design.get` of some nodes answers
/// them and what is inside them, never their page).
fn page_of(link: &Link, id: i64, layer: &str, pages: &[(String, String)]) -> Option<String> {
    let page = |id: &str| pages.iter().any(|(page, _)| page == id);
    if page(layer) {
        return Some(layer.to_string());
    }
    let got = link.call("design.get", json!({"design_id": id, "nodes": [layer]})).ok()?;
    let node = got["nodes"].as_array()?.iter().find(|node| node["id"] == layer)?;
    match node["parent"].as_str() {
        Some(parent) if page(parent) => Some(parent.to_string()),
        _ => pages.iter().map(|(page, _)| page).find(|page| link.call("design.find", json!({"design_id": id, "page": page, "kind": [node["kind"]]}))
            .is_ok_and(|found| found["ids"].as_array().is_some_and(|ids| ids.iter().any(|found| found == layer)))).cloned(),
    }
}

/// Where an artboard's name is written, on the page: over its top left corner, unless it is
/// too narrow on screen to be read or the design has something of its own there (a heading).
fn named(scene: &Scene, placed: &Placed, page: &str, board: &str, zoom: f64) -> Option<Rect> {
    let r = placed.rect(board).filter(|r| r.w * zoom >= NAME_FROM)?;
    let name = Rect::new(r.x, r.y - NAME_ROOM / zoom, r.w.min(NAME_WIDE / zoom), NAME_ROOM / zoom * 0.9);
    scene.children(page).iter().all(|other| other == board || !placed.rect(other).is_some_and(|other| other.intersects(&name))).then_some(name)
}

/// The most layers a message names to the engine, which takes no more.
const ABOUT_MOST: usize = 500;

/// What the chat and its agent are told of the layers a message is about: the chat shows the words
/// under their names, and the agent is told which they are by their ids. `part` is the part picked
/// of the one layer's 3D model.
fn about(title: &str, id: i64, nodes: &[&Node], part: Option<&str>) -> Option<Value> {
    let (first, more) = nodes.split_first()?;
    let part = part.filter(|_| first.model.is_some() && more.is_empty());
    // The engine takes a label of at most 120 characters and 2000 told: a design and a layer
    // may each be named in 200, and a model's part in any number. Cut, they still name them.
    let cut = |words: String, most: usize| if words.chars().count() <= most { words } else { format!("{}\u{2026}", words.chars().take(most - 1).collect::<String>()) };
    let named = |node: &&Node| format!("{} ({} \"{}\")", node.id, node_caption(node).to_lowercase(), cut(display_name(node), 60));
    let also = if more.is_empty() { String::new() } else { format!(" and {} more", more.len()) };
    // As many as fit are named, and the rest counted.
    let mut layers = String::new();
    let mut left = nodes.len();
    for node in nodes {
        let name = named(node);
        if layers.chars().count() + name.chars().count() > 1400 {
            break;
        }
        layers.push_str(if layers.is_empty() { "" } else { ", " });
        layers.push_str(&name);
        left -= 1;
    }
    let rest = if left > 0 { format!(" and {left} more") } else { String::new() };
    let (picked, noun, them) = if more.is_empty() { ("a layer".to_string(), "layer", "it") } else { (format!("{} layers", nodes.len()), "layers", "them") };
    Some(json!({
        "label": cut(format!("{title} \u{b7} {}{also}{}", display_name(first), part.map(|part| format!(" \u{b7} {part}")).unwrap_or_default()), 120),
        "told": cut(format!("The person wrote this on the design canvas, with {picked} picked: design \"{title}\" (design_id {id}), {noun} {layers}{rest}{}. Change {them} with design.draw.",
            part.map(|part| format!(", the part \"{part}\" of its 3D model")).unwrap_or_default()), 2000),
        // The engine hands the agent these with the words, so it need not read them first.
        "design": {"design_id": id, "nodes": nodes.iter().take(ABOUT_MOST).map(|node| node.id.as_str()).collect::<Vec<_>>()},
    }))
}

/// What the canvas brings into view when it next paints.
#[derive(Clone)]
enum Fit {
    /// The first artboard: how a page opens.
    First,
    Page,
    /// The artboard (or the layer) of this id.
    Node(String),
    /// The artboard holding this layer, only if none of it is in view.
    Reveal(String),
    /// The artboard holding this layer, unless all of it is in view: one that grows as it is drawn.
    Keep(String),
}

/// What the chat's agent is drawing, before its call has run.
struct Drafted {
    /// How much of the markup it was made from.
    read: usize,
    /// The page with the markup's edits run on it, and where its nodes stand.
    scene: Rc<Scene>,
    placed: Option<Rc<Placed>>,
    /// The person moved the page since it began: it is no longer followed.
    moved: bool,
}

/// The design on the canvas.
struct Shown {
    id: i64,
    title: String,
    /// Its pages: each one's id and name.
    pages: Vec<(String, String)>,
    page: String,
    /// The design's rev the page was read at.
    rev: i64,
    scene: Rc<Scene>,
    /// Where each node stands, worked out when the page is first drawn.
    placed: Option<Rc<Placed>>,
    /// The page it was before the last change read, and where its nodes stood: what a change
    /// did not touch stands there still.
    was: Option<(Rc<Scene>, Rc<Placed>)>,
    /// The layers picked, in the order they were.
    selected: Vec<String>,
    pictures: Rc<HashMap<String, Picture>>,
    /// The parts the design keeps, each name with its markup: a drawing may place them.
    parts: BTreeMap<String, String>,
}

/// The id of a design that is not made yet: the page a first drawing is shown on.
const UNMADE: i64 = 0;

pub struct Design {
    link: Arc<Link>,
    chat: ChatView,
    /// The project's designs, newest change first.
    list: Vec<Value>,
    /// Another project whose designs the list shows, to look at them; none is the chat's own.
    /// Every project by name, read with the first list, and whether their list is open.
    of: Option<i64>,
    projects: Vec<(i64, String)>,
    choosing: bool,
    shown: Option<Shown>,
    /// The list is asked for though a design is open.
    picking: bool,
    error: Option<String>,
    reading: bool,
    /// How many reads were asked for: only the last one's answer is shown.
    reads: u64,
    /// The engine said a design changed since the last read.
    stale: bool,
    fonts: Option<Rc<Fonts>>,
    /// The view onto the page, shared with the canvas, which fits it when `fit` is set.
    camera: Rc<Cell<Camera>>,
    fit: Rc<Cell<Option<Fit>>>,
    /// A layer the chat's agent just drew, to bring into view once it is read, and the design
    /// it drew on when that is not the one on the canvas.
    drew: Option<String>,
    goes: Option<i64>,
    /// The drawing the chat's agent is writing, and whether it is writing one.
    draft: Option<Drafted>,
    writes: bool,
    /// Where the canvas is in the window.
    spot: Rc<Cell<Option<Bounds<Pixels>>>>,
    /// Where the pointer went down, and whether it has moved the page since.
    press: Option<(Point<Pixels>, bool)>,
    /// The page's 3D models as they are drawn, the one a press turns, the one under the pointer,
    /// and the part picked of the layer that is.
    solids: Rc<RefCell<Solids>>,
    turning: Option<String>,
    hovered: Option<String>,
    part: Option<String>,
    /// The model whose clips are listed; the slider of the play bar a press holds, and whether
    /// its model ran; where that slider is; and whether the next step of one that plays is waited for.
    clips: Option<String>,
    scrubs: Option<(String, bool)>,
    slider: Rc<Cell<Option<Bounds<Pixels>>>>,
    waits: bool,
    focus: FocusHandle,
    field: Option<(Entity<TextareaState>, Subscription)>,
    /// The window it was last drawn in: the field and the fonts are that window's.
    drawn_in: Option<AnyWindowHandle>,
    /// The person's own edits: what a press holds, what waits to be sent, what can be undone.
    hand: edit::Hand,
    /// What was named and deleted in the list of designs.
    shelf: shelf::Shelf,
    /// The field that finds in it, when it is long.
    finds: Option<find::Find>,
    /// How high what stands at the canvas's foot is, for a picked layer.
    foot: Rc<Cell<Pixels>>,
}

/// The designs that are in windows of their own, by their chat's session.
#[derive(Default)]
pub struct Apart(HashMap<String, (AnyWindowHandle, WeakEntity<Design>)>);

impl gpui::Global for Apart {}

impl Apart {
    /// The window `chat`'s design is in, when it is in one.
    pub fn window(chat: &str, cx: &App) -> Option<AnyWindowHandle> {
        cx.try_global::<Apart>().and_then(|apart| apart.0.get(chat).map(|own| own.0))
    }

    /// `chat`'s design in a window of its own: a panel made for the chat holds it again.
    pub fn design(chat: &str, cx: &App) -> Option<Entity<Design>> {
        cx.try_global::<Apart>().and_then(|apart| apart.0.get(chat)?.1.upgrade())
    }

    /// Events were lost, or the engine was away: each design in a window of its own reads again.
    pub fn lagged(cx: &mut App) {
        let designs: Vec<_> = cx.try_global::<Apart>().map(|apart| apart.0.values().filter_map(|own| own.1.upgrade()).collect()).unwrap_or_default();
        for design in designs {
            design.update(cx, |design, cx| design.lagged(cx));
        }
    }

    /// A design changed or went, for the designs in windows of their own: one whose chat has no
    /// panel hears it only here.
    pub fn told(event: &str, payload: &Value, cx: &mut App) {
        if !matches!(event, "design.changed" | "design.deleted") {
            return;
        }
        let designs: Vec<_> = cx.try_global::<Apart>().map(|apart| apart.0.values().filter_map(|own| own.1.upgrade()).collect()).unwrap_or_default();
        for design in designs {
            design.update(cx, |design, cx| {
                if payload["project_id"].as_i64() == Some(design.chat.project_id) {
                    design.changed(payload, cx);
                }
            });
        }
    }
}

/// A design's own window, full screen as it opens: its chat's name on a bar, and the design.
/// Closed, or left with Esc, the design is the panel's again.
pub struct Own {
    design: Entity<Design>,
    title: SharedString,
}

impl Own {
    fn open(design: Entity<Design>, chat: &ChatView, cx: &mut App) {
        let (session, title) = (chat.session.clone(), SharedString::from(chat.title.clone()));
        let options = gpui::WindowOptions {
            window_bounds: Some(gpui::WindowBounds::Fullscreen(Bounds::centered(None, size(px(1280.), px(800.)), cx))),
            window_min_size: Some(size(px(480.), px(320.))),
            window_decorations: Some(gpui::WindowDecorations::Client),
            app_id: Some("relay-desktop".into()),
            ..Default::default()
        };
        cx.open_window(options, move |window, cx| {
            cx.default_global::<Apart>().0.insert(session.clone(), (window.window_handle(), design.downgrade()));
            let focus = design.read(cx).focus.clone();
            focus.focus(window, cx);
            let own = cx.new(|cx: &mut Context<Own>| {
                // However the window goes, the panel hears that the design is its own again.
                cx.on_release(move |_, cx| {
                    cx.default_global::<Apart>().0.remove(&session);
                }).detach();
                Own { design, title }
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
            .child(icon("pen-tool", 15, INK3))
            .child(div().flex_1().min_w_0().truncate().text_size(px(13.)).text_color(rgb(INK2)).child(self.title.clone()))
            .child(corner("full", if full { "minimize" } else { "maximize" }, if full { "Leave full screen" } else { "Full screen" })
                .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation()).on_click(|_, window, _| window.toggle_fullscreen()))
            .child(corner("close", "x", "Back to the panel (Esc)").on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation()).on_click(|_, window, _| window.remove_window()));
        frame().child(
            div().size_full().flex().flex_col().bg(rgb(GROUND)).text_color(rgb(INK)).font_family(SANS).text_size(px(13.))
                .child(bar)
                .child(div().flex_1().min_h_0().w_full().px(px(8.)).pb(px(8.)).child(div().size_full().rounded(px(12.)).bg(rgb(PAGE)).overflow_hidden().child(self.design.clone()))),
        )
    }
}

/// Runs `work`, and with `V5_TIMES` set says on standard error how long it took:
/// for measuring the tab's three heavy steps on a real design.
fn timed<T>(what: &str, work: impl FnOnce() -> T) -> T {
    static ASKED: std::sync::OnceLock<bool> = std::sync::OnceLock::new();
    if !*ASKED.get_or_init(|| std::env::var_os("V5_TIMES").is_some()) {
        return work();
    }
    let began = std::time::Instant::now();
    let done = work();
    eprintln!("{what} {:.2} ms", began.elapsed().as_secs_f64() * 1000.);
    done
}

/// Gives back to the system what a design that is no longer shown held: the allocator keeps
/// freed pages otherwise, and a big design is tens of megabytes of them.
pub fn give_back() {
    #[cfg(target_env = "gnu")]
    timed("trim", || unsafe {
        libc::malloc_trim(0);
    });
}

impl Drop for Design {
    fn drop(&mut self) {
        self.send_rest();
        self.shown = None;
        give_back();
    }
}

/// A picture as the canvas paints it, with its size.
pub type Read = (Arc<RenderImage>, (f64, f64));

/// A picture read from disk.
pub fn picture(path: &std::path::Path) -> Option<Read> {
    let mut pixels = image::load_from_memory(&std::fs::read(path).ok()?).ok()?.into_rgba8();
    // The painter takes blue first.
    pixels.as_chunks_mut::<4>().0.iter_mut().for_each(|pixel| pixel.swap(0, 2));
    let size = (f64::from(pixels.width()), f64::from(pixels.height()));
    Some((Arc::new(RenderImage::new(vec![image::Frame::new(pixels)])), size))
}

impl Design {
    /// `open` is the design to begin on, and a layer of it, when one was asked for (the
    /// Library's tile, the agent's `chat.show`).
    pub fn new(link: Arc<Link>, chat: &ChatView, open: Option<(i64, Option<String>)>, cx: &mut Context<Self>) -> Self {
        // The two faces a design may ask for that the window itself never draws, carried from
        // the first time a design is looked at.
        static FACES: std::sync::Once = std::sync::Once::new();
        FACES.call_once(|| {
            let _ = cx.text_system().add_fonts(vec![
                std::borrow::Cow::Borrowed(include_bytes!("../assets/fonts/geist-latin-700-normal.ttf").as_slice()),
                std::borrow::Cow::Borrowed(include_bytes!("../assets/fonts/sora-latin-600-normal.ttf").as_slice()),
            ]);
            cx.bind_keys([KeyBinding::new("tab", Next, Some(CONTEXT)), KeyBinding::new("shift-tab", Before, Some(CONTEXT))]);
        });
        let mut design = Design {
            link, chat: chat.clone(), list: Vec::new(), of: None, projects: Vec::new(), choosing: false, shown: None, picking: false, error: None, reading: false, reads: 0, stale: false, fonts: None,
            camera: Rc::new(Cell::new(Camera::default())), fit: Rc::new(Cell::new(None)), drew: None, goes: None, draft: None, writes: false, spot: Rc::new(Cell::new(None)), press: None, focus: cx.focus_handle(), field: None, drawn_in: None,
            solids: Rc::default(), turning: None, hovered: None, part: None, clips: None, scrubs: None, slider: Rc::default(), waits: false, hand: edit::Hand::default(), shelf: shelf::Shelf::default(), finds: None, foot: Rc::new(Cell::new(px(44.))),
        };
        match open {
            Some((id, layer)) => design.go(id, layer, cx),
            None => design.read(None, cx),
        }
        design
    }

    /// Events were lost, or the engine was away: what is shown is read again when next drawn.
    pub fn lagged(&mut self, cx: &mut Context<Self>) {
        self.stale = true;
        cx.notify();
    }

    /// The engine said a design of this project changed or went. One this chat's agent changed
    /// is the one to show.
    pub fn changed(&mut self, payload: &Value, cx: &mut Context<Self>) {
        // An edit made here is told of too: the page shows it already.
        if self.heard(payload) {
            self.stale = true;
        }
        if payload["updated_by"].as_str() == Some(self.chat.session.as_str()) && payload["deleted_at"].is_null() && let Some(id) = payload["id"].as_i64() {
            if let Some(layer) = payload["touched"].as_array().and_then(|touched| touched.iter().find_map(Value::as_str)) {
                self.drew = Some(layer.to_string());
            }
            // Read when the tab is next drawn, one read at a time; the design on the canvas is
            // read again as it is, and a design asked for meanwhile is still gone to, in the
            // chat's own project (another's may be open: the agent's is not among its designs).
            if self.shown.as_ref().is_none_or(|shown| shown.id != id) {
                (self.goes, self.of) = (Some(id), None);
            }
        }
        cx.notify();
    }

    /// Goes to a design of the project, and to a layer of it when one is named: read when the
    /// tab is next drawn.
    pub fn go(&mut self, id: i64, layer: Option<String>, cx: &mut Context<Self>) {
        (self.goes, self.stale, self.picking, self.of) = (Some(id), true, false, None);
        if let Some(layer) = layer {
            // The layer says which page, and its artboard is framed whether in view or not.
            self.fit.set(Some(Fit::Node(layer.clone())));
            self.drew = Some(layer);
        }
        cx.notify();
    }

    /// Reads the project's designs and one of them: `open` (a design, and a page of it), else
    /// the one on the canvas again, else the newest this chat drew.
    fn read(&mut self, open: Option<(i64, Option<String>)>, cx: &mut Context<Self>) {
        self.reading = true;
        self.stale = false;
        self.reads += 1;
        let nth = self.reads;
        // A page asked for by name is the one read, whatever was drawn elsewhere.
        let chosen = open.as_ref().is_some_and(|(_, page)| page.is_some());
        let (link, project, session) = (self.link.clone(), self.of.unwrap_or(self.chat.project_id), self.chat.session.clone());
        let named = self.projects.is_empty();
        // Only a read that goes somewhere closes the list of designs: one that reads the shown
        // design again, as another changed, leaves it open under the pointer.
        let goes = open.is_some() || self.goes.is_some();
        let wanted = open.or(self.goes.take().map(|id| (id, None))).or_else(|| self.shown.as_ref().filter(|shown| shown.id != UNMADE).map(|shown| (shown.id, Some(shown.page.clone()))));
        let drew = self.drew.take();
        let drawn = drew.clone();
        let had: HashSet<String> = self.shown.as_ref().map(|shown| shown.pictures.keys().cloned().collect()).unwrap_or_default();
        // The page on the canvas, when it is the one to read again: only what changed on it is.
        // One with an edit the engine refused is read whole.
        let (serial, on) = (self.hand.serial, self.shown.as_ref().map(|shown| (shown.id, shown.page.clone())));
        let held = self.shown.as_ref().filter(|shown| !self.hand.whole && shown.id != UNMADE && wanted.as_ref().is_some_and(|(id, page)| *id == shown.id && page.as_ref().is_none_or(|page| *page == shown.page)))
            .map(|shown| (shown.page.clone(), shown.rev, (*shown.scene).clone()));
        cx.spawn(async move |this, cx| {
            let read = cx.background_executor().spawn(async move {
                let list = link.call("design.list", json!({"project_id": project}))?;
                let rows = list["designs"].as_array().cloned().unwrap_or_default();
                // The projects' names, once, for the list of another project's designs.
                let projects: Vec<(i64, String)> = if named {
                    link.call("project.list", json!({})).ok().and_then(|listed| listed["projects"].as_array().cloned()).unwrap_or_default().iter()
                        .filter_map(|project| Some((project["id"].as_i64()?, project["name"].as_str()?.to_string()))).collect()
                } else {
                    Vec::new()
                };
                let rows = (rows, projects);
                let wanted = wanted.or_else(|| rows.0.iter().find(|row| row["session"].as_str() == Some(session.as_str())).and_then(|row| Some((row["id"].as_i64()?, None))));
                let Some((id, page)) = wanted.filter(|(id, _)| rows.0.iter().any(|row| row["id"].as_i64() == Some(*id))) else {
                    return Ok((rows, None));
                };
                if let Some((page, rev, scene)) = held && let Some(opened) = timed("read what changed", || since(&link, id, &page, rev, scene, drawn.as_deref(), &had)) {
                    return Ok((rows, Some(opened)));
                }
                let listed = link.call("design.get", json!({"design_id": id, "pages_only": true}))?;
                let pages: Vec<(String, String)> = listed["nodes"].as_array().into_iter().flatten().enumerate()
                    .filter_map(|(at, page)| Some((page["id"].as_str()?.to_string(), page["name"].as_str().map_or_else(|| format!("Page {}", at + 1), str::to_string)))).collect();
                // What the agent just drew, or the layer asked for, says which page, unless a page
                // was: here only when it is not on the page held (that is read above).
                let drawn_on = drawn.as_deref().filter(|_| !chosen && pages.len() > 1).and_then(|layer| page_of(&link, id, layer, &pages));
                let Some(page) = drawn_on.or(page).filter(|page| pages.iter().any(|(id, _)| id == page)).or_else(|| pages.first().map(|(id, _)| id.clone())) else {
                    return Ok((rows, None));
                };
                let mut got: GetOut = link.read("design.get", json!({"design_id": id, "page": page, "parts": true}))?;
                let nodes = std::mem::take(&mut got.nodes);
                // The pictures it shows, read here, off the window's thread.
                let shows = nodes.iter().filter_map(|node| node.src.clone()).collect();
                let styles = Styles { colors: std::mem::take(&mut got.colors), styles: std::mem::take(&mut got.styles) };
                Ok((rows, Some(Opened::new(got, Some(pages), page, Scene::new(nodes).with_styles(styles), shows, &had))))
            }).await;
            this.update(cx, |design, cx| {
                // A read asked for since (a page's key, a design of the list) has the last word.
                if design.reads != nth {
                    drop(read);
                    return cx.background_executor().spawn(async { give_back() }).detach();
                }
                design.reading = false;
                // The person's hand is on the page, or was since this read began: what it says is
                // older than what they see. It is read again when the hand is off.
                if design.holds() || design.hand.serial != serial {
                    let same = matches!(&read, Ok((_, Some(opened))) if on.as_ref().is_some_and(|(id, page)| *id == opened.got.design.id && *page == opened.page));
                    if same {
                        (design.stale, design.drew) = (true, design.drew.take().or(drew));
                        if let Ok(((rows, _), _)) = read {
                            design.list = rows;
                        }
                        if goes {
                            design.picking = false;
                        }
                        return cx.notify();
                    }
                }
                // The page as the engine has it takes the drawing's place; one still being
                // written is drawn on it again when more of it arrives.
                design.draft = None;
                (design.turning, design.hovered) = (None, None);
                match read {
                    Err(refused) => design.error = Some(crate::link::Refused::words(&refused)),
                    Ok(((rows, projects), opened)) => {
                        design.error = None;
                        design.list = rows;
                        if !projects.is_empty() {
                            design.projects = projects;
                        }
                        match opened {
                            Some(Opened { got, whole, page, scene, pictures: read, assets }) => {
                                let id = got.design.id;
                                // The pictures on screen were not read again (`had`): those this
                                // page shows too are its own, whichever page or design they were on.
                                let old = design.shown.take();
                                let mut pictures: HashMap<String, Picture> = old.iter().flat_map(|shown| shown.pictures.iter()).filter_map(|(src, picture)| match picture {
                                    Picture::Ready(image, size) => Some((src.clone(), Picture::Ready(image.clone(), *size))),
                                    Picture::Missing => None,
                                }).collect();
                                let before = old.filter(|shown| shown.id == id && shown.page == page);
                                {
                                    let mut solids = design.solids.borrow_mut();
                                    solids.assets = assets;
                                    match &before {
                                        Some(shown) => solids.renewed(&shown.scene, &scene),
                                        None => solids.clear(),
                                    }
                                }
                                // A page shown for the first time opens on its first artboard.
                                let asked = design.fit.take();
                                // An artboard the agent just added is gone to; one it changed, only when out of view.
                                design.fit.set(match (&before, drew.filter(|layer| scene.node(layer).is_some())) {
                                    (_, Some(layer)) if before.as_ref().is_none_or(|shown| shown.scene.node(board(&scene, &page, &layer)).is_none()) => Some(Fit::Node(layer)),
                                    (_, Some(layer)) => asked.or(Some(Fit::Reveal(layer))),
                                    (None, None) => Some(Fit::First),
                                    (Some(_), None) => asked,
                                });
                                pictures.extend(read.into_iter().map(|(src, read)| (src, read.map_or(Picture::Missing, |(image, size)| Picture::Ready(image, size)))));
                                if !pictures.is_empty() {
                                    let used: HashSet<&str> = scene.iter().filter_map(|node| node.src.as_deref()).collect();
                                    pictures.retain(|src, _| used.contains(src.as_str()));
                                }
                                let was = before.as_ref().filter(|_| whole.is_none()).and_then(|shown| Some((shown.scene.clone(), shown.placed.clone()?)));
                                let kept = before.as_ref().map(|shown| shown.pages.clone()).unwrap_or_default();
                                let mut selected = before.map(|shown| shown.selected).unwrap_or_default();
                                selected.retain(|id| scene.node(id).is_some());
                                if on.as_ref().is_none_or(|on| on.0 != id) {
                                    design.hand.renew();
                                }
                                design.hand.landed += 1;
                                design.hand.whole = false;
                                design.shown = Some(Shown {
                                    id, title: got.design.title, pages: whole.unwrap_or(kept), page, rev: got.design.rev, scene: Rc::new(scene), placed: None, was, selected,
                                    pictures: Rc::new(pictures), parts: got.parts,
                                });
                                if goes {
                                    design.picking = false;
                                }
                            }
                            // The design on the canvas is gone.
                            None => design.shown = None,
                        }
                    }
                }
                // What the read before this one held is let go, now that this one has replaced it.
                cx.background_executor().spawn(async { give_back() }).detach();
                cx.notify();
            }).ok();
        }).detach();
    }

    /// The chat's agent is writing a drawing (`design.draw`), has written it, or its call
    /// answered (`None`). What is written so far is drawn on a copy of the page it goes on.
    pub fn drafting(&mut self, drawing: Option<crate::chat::Draw>, cx: &mut Context<Self>) {
        match drawing {
            Some(crate::chat::Draw::Writing(writing)) => {
                self.writes = true;
                self.draw(&writing, cx);
            }
            // Whole, and the engine runs it: what is drawn stands until the page is read again.
            Some(crate::chat::Draw::Runs) => self.writes = false,
            None => {
                self.writes = false;
                // A call that changed the design is followed by its page read again, which takes
                // the drawing away; one that was refused changed nothing.
                if !(self.stale || self.reading) {
                    self.draft = None;
                    if self.shown.as_ref().is_some_and(|shown| shown.id == UNMADE) {
                        self.shown = None;
                        self.read(None, cx);
                    }
                }
            }
        }
        cx.notify();
    }

    /// Draws what `writing`, the input of a `design.draw` call so far, would add.
    fn draw(&mut self, writing: &str, cx: &mut Context<Self>) {
        let said = draft::read(writing);
        let Some(markup) = said.markup else { return };
        if self.draft.as_ref().is_some_and(|drawn| drawn.read == markup.len()) || self.reading {
            return;
        }
        // The design it names; with none named yet (a model often writes the markup first), the
        // one this chat drew when that is on the canvas, else one that is not made yet.
        let own = |shown: &Shown| self.list.iter().any(|row| row["id"].as_i64() == Some(shown.id) && row["session"].as_str() == Some(self.chat.session.as_str()));
        match (said.design_id, &self.shown) {
            (Some(id), Some(shown)) if shown.id == id => {}
            (Some(id), _) => {
                self.goes = Some(id);
                self.stale = true;
                return;
            }
            (None, Some(shown)) if own(shown) || shown.id == UNMADE => {}
            (None, _) => {
                let page: Vec<Node> = serde_json::from_value(json!([{"id": "page-1", "kind": "page"}])).unwrap_or_default();
                self.shown = Some(Shown {
                    id: UNMADE, title: "New design".to_string(), pages: vec![("page-1".to_string(), "Page 1".to_string())], page: "page-1".to_string(),
                    rev: 0, scene: Rc::new(Scene::new(page)), placed: None, was: None, selected: Vec::new(), pictures: Rc::new(HashMap::new()), parts: BTreeMap::new(),
                });
                self.picking = false;
                self.draft = None;
            }
        }
        let Some(shown) = self.shown.as_mut() else { return };
        if let Some(title) = said.title.filter(|_| shown.id == UNMADE) {
            shown.title = title;
        }
        // The page it goes on: the one it names, else the design's first, as the engine has it.
        let onto = said.page.as_ref().and_then(|named| shown.pages.iter().find(|(id, name)| id == named || name == named)).or(shown.pages.first()).map(|(id, _)| id.clone());
        let Some(page) = onto else { return };
        if page != shown.page {
            let id = shown.id;
            return self.read(Some((id, Some(page))), cx);
        }
        let base = &shown.scene;
        let frames: Vec<(f64, f64, f64)> = base.children(&page).iter().filter_map(|id| base.stored(id)).filter(|node| node.kind == NodeKind::Frame).map(|node| (node.x, node.y, node.w)).collect();
        let Some(ops) = timed("draft read", || draft::edits(&markup, &page, &|id| base.node(id).map(|node| node.kind), &|name| shown.parts.get(name).cloned(), frames)) else { return };
        // The first node it adds or changes is what the canvas follows.
        let mut first = None;
        let scene = timed("draft apply", || {
            let mut scene = (**base).clone();
            for op in &ops {
                let id = match op {
                    relay_bus::design::NodeOp::Add { node, .. } => Some(&node.id),
                    relay_bus::design::NodeOp::Update { id, .. } => Some(id),
                    _ => None,
                };
                if scene.apply(op).is_ok() && first.is_none() {
                    first = id.cloned();
                }
            }
            scene
        });
        let moved = self.draft.as_ref().is_some_and(|drawn| drawn.moved);
        if let Some(first) = first.filter(|_| !moved) {
            // An artboard it adds is kept whole in view as it grows; one the design has is only
            // brought into view.
            let added = base.node(board(&scene, &page, &first)).is_none();
            self.fit.set(Some(if added { Fit::Keep(first) } else { Fit::Reveal(first) }));
        }
        self.draft = Some(Drafted { read: markup.len(), scene: Rc::new(scene), placed: None, moved });
    }

    /// The person moved the page: a drawing under way is no longer followed.
    fn moved(&mut self) {
        if let Some(drawn) = &mut self.draft {
            drawn.moved = true;
        }
    }

    /// Tab and Shift Tab: the layer beside, when the canvas has the keyboard; the window's otherwise.
    fn beside(&mut self, by: i64, window: &mut Window, cx: &mut Context<Self>) {
        if self.focus.is_focused(window) && self.editable() && !self.hand.drags() {
            self.act(edit::Act::Beside(by), window, cx);
        } else {
            cx.propagate();
        }
    }

    /// The whole page in view.
    fn fit(&mut self, cx: &mut Context<Self>) {
        self.fit.set(Some(Fit::Page));
        cx.notify();
    }

    fn zoom(&mut self, dir: i32, cx: &mut Context<Self>) {
        let Some(spot) = self.spot.get() else { return };
        let mut camera = self.camera.get();
        camera.zoom_at(f64::from(f32::from(spot.size.width)) / 2., f64::from(f32::from(spot.size.height)) / 2., step_zoom(camera.zoom, dir));
        self.camera.set(camera);
        self.moved();
        cx.notify();
    }

    /// The page as the canvas draws it: the drawing under way, once it is placed, else the page.
    fn drawn(&self) -> Option<Drawn> {
        let shown = self.shown.as_ref()?;
        match &self.draft {
            Some(Drafted { scene, placed: Some(placed), .. }) => Some((scene.clone(), placed.clone())),
            // An edit under way is drawn as it will be left.
            _ => self.hand.preview.clone().map_or_else(|| Some((shown.scene.clone(), shown.placed.clone()?)), Some),
        }
    }

    /// The layers under a point of the window, outermost first, as they are drawn.
    fn under(&self, at: Point<Pixels>) -> Option<Vec<String>> {
        let (spot, shown, (scene, placed)) = (self.spot.get()?, self.shown.as_ref()?, self.drawn()?);
        let camera = self.camera.get();
        let (x, y) = camera.to_page(f64::from(f32::from(at.x - spot.origin.x)), f64::from(f32::from(at.y - spot.origin.y)));
        Some(hit::chain(&scene, &placed, &shown.page, x, y, 4. / camera.zoom))
    }

    /// A click at `at`: the deepest layer under it, or with that one picked already, the one
    /// that holds it. With Shift it is picked as well as the others, or no more.
    fn pick(&mut self, at: Point<Pixels>, shift: bool, cx: &mut Context<Self>) {
        self.settle(cx);
        if self.hand.motion.stop() {
            return cx.notify();
        }
        let (Some(under), Some((scene, placed)), Some((_, (x, y)))) = (self.under(at), self.drawn(), self.point(at)) else { return };
        let Some(shown) = self.shown.as_mut() else { return };
        let camera = self.camera.get();
        // A click on an artboard's name shows that artboard.
        let named = scene.children(&shown.page).iter().find(|id| {
            scene.node(id).is_some_and(|node| node.kind == NodeKind::Frame) && named(&scene, &placed, &shown.page, id, camera.zoom).is_some_and(|name| name.contains(x, y))
        });
        let had = self.part.take();
        self.hand.hover = None;
        if shift {
            if let Some(id) = named.or(under.last()) {
                shown.selected = moves::toggled(&scene, std::mem::take(&mut shown.selected), id);
            }
            return cx.notify();
        }
        if let Some(board) = named {
            self.fit.set(Some(Fit::Node(board.clone())));
            shown.selected = vec![board.clone()];
            return cx.notify();
        }
        let one = if let [id] = shown.selected.as_slice() { Some(id.clone()) } else { None };
        // A click on a model that is picked already picks the part under it.
        if let Some(id) = under.last().filter(|id| one.as_ref() == Some(*id)) && let Some(model) = scene.node(id).and_then(|node| node.model.as_deref()) && let Some(r) = placed.rect(id) {
            let size = [r.w * camera.zoom, r.h * camera.zoom].map(|side| side as f32);
            self.part = self.solids.borrow().part(id, model, size, [((x - r.x) / r.w) as f32, ((y - r.y) / r.h) as f32]).filter(|part| had.as_ref() != Some(part));
            if self.part.is_some() {
                return cx.notify();
            }
        }
        let held = one.and_then(|picked| under.iter().position(|id| *id == picked));
        shown.selected = match held {
            Some(at) if at > 0 => under.get(at - 1).cloned(),
            _ => under.last().cloned(),
        }.into_iter().collect();
        cx.notify();
    }

    /// The 3D model at a point of the window, when no other layer is over it.
    fn model_at(&self, at: Point<Pixels>) -> Option<String> {
        if !self.solids.borrow().any() {
            return None;
        }
        self.under(at)?.pop().filter(|id| self.model(id).is_some())
    }

    fn model(&self, id: &str) -> Option<&relay_bus::design::model::Model> {
        self.shown.as_ref()?.scene.node(id)?.model.as_deref()
    }

    /// The layer picked, when it is one.
    fn single(&self) -> Option<String> {
        if let [id] = self.picked() { Some(id.clone()) } else { None }
    }

    /// The model the keys are for: the picked one, else the one under the pointer.
    fn held(&self) -> Option<String> {
        self.single().filter(|id| self.model(id).is_some()).or_else(|| self.hovered.clone())
    }

    /// Shows a model in depth or flat.
    fn depth(&mut self, id: &str, deep: bool, cx: &mut Context<Self>) {
        if let Some(model) = self.model(id) {
            self.solids.borrow_mut().depth(id, model, deep);
            cx.notify();
        }
    }

    /// Turns a model, by what a pointer moved.
    fn turn(&mut self, id: &str, by: [f32; 2], cx: &mut Context<Self>) {
        if let Some(model) = self.model(id) {
            self.solids.borrow_mut().turn(id, model, by);
            cx.notify();
        }
    }

    /// Plays a model's clip or holds it; `clip` begins another.
    fn play(&mut self, id: &str, clip: Option<usize>, runs: bool, cx: &mut Context<Self>) {
        if let Some(model) = self.model(id) {
            self.solids.borrow_mut().play(id, model, clip, runs);
            cx.notify();
        }
    }

    fn runs(&self, id: &str) -> Option<bool> {
        self.solids.borrow().playing(id, self.model(id)?).map(|now| now.runs)
    }

    /// Holds the model whose slider is pressed where the pointer is along it.
    fn scrub(&mut self, at: Point<Pixels>, cx: &mut Context<Self>) {
        if let (Some((id, _)), Some(along)) = (&self.scrubs, self.slider.get()) && let Some(model) = self.model(id) {
            self.solids.borrow_mut().scrub(id, model, (at.x - along.origin.x) / along.size.width.max(px(1.)));
            cx.notify();
        }
    }

    /// The slider is let go: a model that ran runs on from there.
    fn let_go(&mut self, cx: &mut Context<Self>) {
        if let Some((id, true)) = self.scrubs.take() {
            self.play(&id, None, true, cx);
        }
    }

    /// The canvas was drawn: one that plays is drawn again when its next step is due.
    fn wait(&mut self, cx: &mut Context<Self>) {
        let Some(next) = self.solids.borrow().next().filter(|_| !self.waits) else { return };
        self.waits = true;
        cx.spawn(async move |this, cx| {
            cx.background_executor().timer(next).await;
            this.update(cx, |design, cx| {
                design.waits = false;
                cx.notify();
            }).ok();
        }).detach();
    }

    /// Draws the models the canvas asked for, off the window's thread.
    fn picture(&mut self, jobs: Vec<Job>, cx: &mut Context<Self>) {
        for job in jobs {
            let assets = self.solids.borrow().assets.clone();
            cx.spawn(async move |this, cx| {
                let (job, made) = cx.background_executor().spawn(async move { let made = timed("model", || job.make(&assets)); (job, made) }).await;
                this.update(cx, |design, cx| {
                    design.solids.borrow_mut().made(job, made);
                    cx.notify();
                }).ok();
            }).detach();
        }
    }

    /// Says what was typed to the chat, with the design and the picked layer named.
    fn tell(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let (Some((field, _)), Some(shown)) = (&self.field, &self.shown) else { return };
        let words = field.read(cx).value().trim().to_string();
        let nodes: Vec<&Node> = shown.selected.iter().filter_map(|id| shown.scene.node(id)).collect();
        let Some(about) = about(&shown.title, shown.id, &nodes, self.part.as_deref()).filter(|_| !words.is_empty()) else { return };
        field.update(cx, |field, cx| field.set_value("", window, cx));
        if self.does(&words, window, cx) {
            return;
        }
        let (link, session, said) = (self.link.clone(), self.chat.session.clone(), words.clone());
        cx.spawn_in(window, async move |this, cx| {
            let sent = cx.background_executor().spawn(async move { link.call("chat.write", json!({"session": session, "text": words, "about": about})) }).await;
            if let Err(refused) = sent {
                this.update_in(cx, |design, window, cx| {
                    design.error = Some(refused.words());
                    // Refused, the words are the field's again, unless more was typed since.
                    if let Some((field, _)) = &design.field && field.read(cx).value().is_empty() {
                        field.update(cx, |field, cx| field.set_value(said, window, cx));
                    }
                    cx.notify();
                }).ok();
            }
        }).detach();
    }

    /// Does what was typed itself when it is a change said plainly (`plain.rs`), and says so.
    fn does(&mut self, words: &str, window: &mut Window, cx: &mut Context<Self>) -> bool {
        // Kept first, so the change is worked out on what is seen.
        self.settle(cx);
        let (true, None, Some(fonts), Some((scene, placed)), Some(shown)) = (self.editable(), &self.part, self.fonts.clone(), self.page(), &self.shown) else { return false };
        let picked = shown.selected.len();
        let mut turned = false;
        let done = match plain::plain(&scene, &placed, &*fonts, &shown.page, &shown.selected, words) {
            Some(plain::Plain::Edits(ops)) => {
                turned = ops.len() > picked;
                self.keep(ops, cx)
            }
            Some(plain::Plain::Act(act)) => {
                self.act(act, window, cx);
                true
            }
            Some(plain::Plain::Already) => {
                self.say("It is that already.", cx);
                return true;
            }
            None => false,
        };
        if done {
            self.say(if turned { "Done here, its words turned to stay readable. Ctrl Z takes it back." } else { "Done here, with no agent. Ctrl Z takes it back." }, cx);
        }
        done
    }

    /// Which project's designs the list shows: the chat's, or another's to look at.
    fn project_key(&self, cx: &mut Context<Self>) -> Div {
        let mine = self.chat.project_id;
        let of = self.of.unwrap_or(mine);
        let name = |id: i64| self.projects.iter().find(|project| project.0 == id).map(|project| project.1.clone()).unwrap_or_else(|| "This project".into());
        let open = self.choosing;
        let key = crate::theme::drops(div().id("design-of").h(px(26.)).px(px(8.)).flex().items_center().gap(px(6.)).rounded(px(7.)).text_size(px(12.)).text_color(rgb(INK2)).cursor_pointer()
            .border_2().border_color(clear()).tab_index(0).focus_visible(ring_in).hover(|s| s.bg(rgb(HOVER)).text_color(rgb(INK)))
            .child(icon("folder", 13, INK3)).child(SharedString::from(if of == mine { format!("{} (this chat)", name(mine)) } else { name(of) })).child(icon("chevron-down", 12, INK3)),
            open, cx.listener(|design, open: &bool, _, cx| {
                design.choosing = !*open;
                cx.notify();
            }));
        let menu = open.then(|| {
            let mut card = div().occlude().mt(px(4.)).min_w(px(200.)).max_h(px(320.)).p(px(4.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col()
                .on_mouse_down_out(cx.listener(|design, _, _, cx| {
                    design.choosing = false;
                    cx.notify();
                }));
            // The chat's own project first, then the others.
            let order = std::iter::once(mine).chain(self.projects.iter().map(|project| project.0).filter(|id| *id != mine));
            for (at, id) in order.enumerate() {
                card = card.child(crate::shell::row(("design-of", at), id == of).text_size(px(13.)).child(div().flex_1().min_w_0().truncate().child(SharedString::from(name(id))))
                    .children((id == mine).then(|| div().flex_none().text_size(px(11.5)).text_color(rgb(INK3)).child("this chat")))
                    .on_click(cx.listener(move |design, _, _, cx| {
                        design.choosing = false;
                        let wanted = (id != mine).then_some(id);
                        if wanted != design.of {
                            (design.of, design.picking, design.shown) = (wanted, true, None);
                            design.list.clear();
                            design.read(None, cx);
                        }
                        cx.notify();
                    })));
            }
            div().absolute().top_full().right_0().child(crate::theme::dropped("design-of", card))
        });
        div().relative().flex_none().child(key).children(menu)
    }

    /// The project's designs, to open one; another project's, to look at them.
    fn listed(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement + use<> {
        self.need_find(find::In::Designs, self.list.len(), window, cx);
        let mut list = div().w_full().flex().flex_col().child(div().w_full().flex().items_center().gap(px(8.))
            .child(div().flex_1().child(heading("Designs", self.list.len().to_string())))
            .children((self.projects.len() > 1).then(|| self.project_key(cx))));
        list = list.children(self.find_field(find::In::Designs, window, cx).map(|field| field.w_full().mx(px(-8.)).mb(px(6.))));
        list = list.children(self.deleted(cx));
        if self.list.is_empty() && !self.reading && self.shelf.is_empty() {
            list = list.child(quiet(if self.of.is_some() { "No design in this project yet." } else { "No design in this project yet. Ask for one in the chat and it is drawn here." }));
        }
        if !self.list.is_empty() && !self.list.iter().any(|row| self.lists(row)) {
            list = list.child(quiet("No design has that in its name."));
        }
        for (at, row) in self.list.iter().enumerate().filter(|(_, row)| self.lists(row)) {
            let Some(id) = row["id"].as_i64() else { continue };
            list = list.child(self.design_row(at, id, row, cx));
        }
        div().size_full().px(px(14.)).overflow_y_scrollbar().child(list)
    }
}

impl Design {
    /// The bar that plays a model's clips: the key, which clip, and where in it.
    fn bar(&self, id: String, now: Playing, wide: Pixels, cx: &mut Context<Self>) -> Div {
        let names = said(&now.clips);
        let tip = |words: &'static str| move |window: &mut Window, cx: &mut gpui::App| gpui_component::tooltip::Tooltip::new(words).build(window, cx);
        let open = self.clips.as_ref() == Some(&id);
        let (played, listed, slid, stepped, runs) = (id.clone(), id.clone(), id.clone(), id.clone(), now.runs);
        let clip = over("clip", names[now.clip].clone(), open).max_w(px(150.)).gap(px(4.));
        let clip = if names.len() > 1 {
            clip.child(icon("chevron-down", 12, INK3)).tooltip(tip("Choose what it does")).on_click(cx.listener(move |design, _, _, cx| {
                design.clips = if open { None } else { Some(listed.clone()) };
                cx.notify();
            }))
        } else {
            clip.cursor_default()
        };
        let list = open.then(|| {
            let mut list = div().id("clips").occlude().mb(px(6.)).min_w(px(150.)).max_w(px(260.)).max_h(px(264.)).overflow_y_scroll().p(px(4.)).rounded(px(10.)).bg(rgb(CARD)).border_1().border_color(edge2()).flex().flex_col()
                .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())
                .on_mouse_down_out(cx.listener(|design, _, _, cx| {
                    design.clips = None;
                    cx.notify();
                }));
            for (at, name) in names.iter().enumerate() {
                let id = id.clone();
                list = list.child(over(("clip", at), name.clone(), at == now.clip).h(px(28.)).on_click(cx.listener(move |design, _, _, cx| {
                    design.clips = None;
                    design.play(&id, Some(at), true, cx);
                })));
            }
            deferred(anchored().anchor(gpui::Anchor::BottomLeft).snap_to_window().child(list)).with_priority(1)
        });
        let share = if now.length > 0. { (now.at / now.length).clamp(0., 1.) } else { 0. };
        let along = self.slider.clone();
        div().absolute().w(wide).flex().justify_center().child(div().when(wide >= px(280.), |bar| bar.w_full().max_w(px(420.))).h(px(30.)).px(px(2.)).flex().items_center().gap(px(2.)).rounded(px(9.)).bg(rgb(CARD)).border_1().border_color(edge2())
            .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())
            .child(over("play", "", false).px(px(5.)).child(icon(if runs { "pause" } else { "play" }, 12, INK)).tooltip(tip("Play or pause (Space)"))
                .on_click(cx.listener(move |design, _, _, cx| design.play(&played, None, !runs, cx))))
            .child(div().relative().flex_none().children(list.map(|list| div().absolute().top_0().left_0().child(list))).child(clip))
            .when(wide >= px(280.), |bar| bar
                .child(div().id("slider").flex_1().min_w_0().h(px(24.)).mx(px(6.)).flex().items_center().cursor_pointer().rounded(px(7.)).tab_index(0).focus_visible(ring)
                    .child(div().relative().w_full().h(px(3.)).rounded_full().bg(rgb(SELECTED))
                        .child(canvas(move |bounds, _, _| along.set(Some(bounds)), |_, _, _, _| {}).absolute().size_full())
                        .child(div().absolute().left_0().top_0().h_full().rounded_full().bg(rgb(INK2)).w(relative(share)))
                        .child(div().absolute().top(px(-3.5)).left(relative(share)).ml(px(-5.)).size(px(10.)).rounded_full().bg(rgb(INK))))
                    .on_mouse_down(MouseButton::Left, cx.listener(move |design, event: &MouseDownEvent, _, cx| {
                        design.scrubs = Some((slid.clone(), runs));
                        design.scrub(event.position, cx);
                        cx.stop_propagation();
                    }))
                    .on_mouse_up_out(MouseButton::Left, cx.listener(|design, _, _, cx| design.let_go(cx)))
                    .on_key_down(cx.listener(move |design, event: &KeyDownEvent, _, cx| {
                        let by = match event.keystroke.key.as_str() { "left" => -0.1, "right" => 0.1, _ => return };
                        if let Some(model) = design.model(&stepped) {
                            design.solids.borrow_mut().scrub(&stepped, model, (now.at + by) / now.length.max(0.1));
                            cx.notify();
                        }
                        cx.stop_propagation();
                    })))
                .child(div().flex_none().mr(px(8.)).font_family(MONO).text_size(px(11.)).text_color(rgb(INK3)).child(format!("{:.1} / {:.1} s", now.at, now.length)))))
    }
}

/// A small key of the strip over the canvas.
pub fn over(id: impl Into<gpui::ElementId>, label: impl Into<SharedString>, on: bool) -> gpui::Stateful<Div> {
    div().id(id).h(px(24.)).px(px(8.)).flex().flex_none().items_center().rounded(px(7.)).cursor_pointer().border_2().border_color(clear()).tab_index(0).focus_visible(ring_in)
        .text_size(px(12.)).text_color(rgb(if on { INK } else { INK2 })).when(on, |key| key.bg(rgb(SELECTED))).hover(|key| key.bg(rgb(HOVER)).text_color(rgb(INK))).child(label.into())
}

impl Render for Design {
    fn render(&mut self, window: &mut Window, cx: &mut Context<Self>) -> impl IntoElement {
        // Read again only while somebody looks.
        if self.stale && !self.reading && !self.holds() {
            self.read(None, cx);
        }
        if let Some(refused) = &self.error && self.shown.is_none() {
            return div().size_full().p(px(14.)).child(quiet(refused.clone())).into_any_element();
        }
        // Nothing is said of what has not been read yet.
        if self.shown.is_none() && self.list.is_empty() && self.reading {
            return div().into_any_element();
        }
        crate::times::shown(if self.picking || self.shown.is_none() { "designs" } else { "design" }, "");
        if self.picking || self.shown.is_none() {
            return self.listed(window, cx).into_any_element();
        }
        // Moved to another window: the field and the fonts are made again for it, with what was typed.
        let here = window.window_handle();
        let typed = if self.drawn_in != Some(here) {
            self.drawn_in = Some(here);
            self.finish(true, window, cx);
            self.settle(cx);
            self.hand.strip.renew();
            (self.finds, self.hand.layers.find) = (None, None);
            self.hand.layers.found_again();
            self.fonts = None;
            self.field.take().map(|(field, _)| field.read(cx).value().to_string()).filter(|typed| !typed.is_empty())
        } else {
            None
        };
        let own = Apart::window(&self.chat.session, cx) == Some(here);
        let fonts = self.fonts.get_or_insert_with(|| Rc::new(Fonts::new(window))).clone();
        let field = self.field.get_or_insert_with(|| {
            let field = cx.new(|cx| TextareaState::new(window, cx).auto_grow(1, 4).submit_on_enter(true));
            let heard = cx.subscribe_in(&field, window, |design: &mut Design, _, event: &InputEvent, window, cx| {
                if let InputEvent::PressEnter { shift: false, .. } = event {
                    design.tell(window, cx);
                }
            });
            if let Some(typed) = typed {
                field.update(cx, |field, cx| field.set_value(typed, window, cx));
            }
            (field, heard)
        }).0.clone();
        let Some(shown) = self.shown.as_mut() else { return div().into_any_element() };
        // What the agent is drawing stands in the page's place while it does.
        // Only the artboards a change or the drawing touches are laid out again.
        if shown.placed.is_none() {
            let placed = timed("place", || match shown.was.take() {
                Some((scene, placed)) => place_again(&shown.scene, &shown.page, &*fonts, &scene, &placed),
                None => place(&shown.scene, &shown.page, &*fonts),
            });
            shown.placed = Some(Rc::new(placed));
        }
        let page_placed = shown.placed.clone().expect("placed above");
        let (scene, placed) = match &mut self.draft {
            Some(drawn) => (drawn.scene.clone(), drawn.placed.get_or_insert_with(|| Rc::new(timed("draft place", || place_again(&drawn.scene, &shown.page, &*fonts, &shown.scene, &page_placed)))).clone()),
            // An edit under way is drawn as it will be left.
            None => self.hand.preview.clone().unwrap_or_else(|| (shown.scene.clone(), page_placed)),
        };
        // Its motion under way, the page is drawn as it stands at this moment.
        let (scene, placed) = self.posed(&(scene.clone(), placed.clone()), cx).unwrap_or((scene, placed));
        self.write_strip(window, cx);
        self.list_layers(window, cx);
        let play = self.play_key(cx);
        let Some(shown) = self.shown.as_ref() else { return div().into_any_element() };
        let camera = self.camera.get();
        let boards = scene.children(&shown.page).iter().filter(|id| scene.node(id).is_some_and(|node| node.kind == NodeKind::Frame)).count();
        let layers = scene.len().saturating_sub(1);
        let count = |count: usize, one: &str| format!("{count} {one}{}", if count == 1 { "" } else { "s" });
        let status = format!("{}   {}", count(boards, "artboard"), count(layers, "layer"));
        let ground = scene.node(&shown.page).and_then(color::fill_of).unwrap_or_else(|| color::CANVAS.to_string());
        let agent = self.chat.model.as_deref().map_or("The agent".to_string(), model_name);
        let drawing = (self.writes || self.draft.is_some()).then(|| format!("{agent} is drawing"));

        let (page, pictures, picked) = (shown.page.clone(), shown.pictures.clone(), shown.selected.clone());
        let selected = if let [id] = picked.as_slice() { Some(id.clone()) } else { None };
        let (solids, part, this) = (self.solids.clone(), self.part.clone(), cx.weak_entity());
        // The keys of the model that is picked or under the pointer, at its top right corner.
        let held = selected.clone().filter(|id| scene.node(id).is_some_and(|node| node.model.is_some())).or_else(|| self.hovered.clone());
        let keys = held.and_then(|id| {
            let (model, r, spot) = (scene.node(&id)?.model.as_deref()?, shapes::shown_rect(&scene, &placed, &id)?, self.spot.get()?);
            let (right, top) = camera.to_screen(r.right(), r.y);
            let (left, foot) = camera.to_screen(r.x, r.bottom());
            let wide = f64::from(f32::from(spot.size.width));
            // Out of view, or too small to look at: no keys.
            if right - left < 90. || foot - top < 60. || foot < 40. || left > wide - 40. || right < 90. || top > f64::from(f32::from(spot.size.height)) - 40. {
                return None;
            }
            let deep = matches!(self.solids.borrow().sight(&id, model), relay_solid::Sight::Solid(_));
            // The play bar along its foot, over the field that tells the agent about a picked layer.
            let tall = f64::from(f32::from(spot.size.height));
            let (from, until) = (left.max(0.), right.min(wide));
            let foot = (tall - foot).max(if picked.is_empty() { 0. } else { f64::from(f32::from(self.foot.get())) + 20. });
            let bar = self.solids.borrow().playing(&id, model).filter(|_| deep && until - from >= 150.).map(|now| (now, px(from as f32 + 8.), px((until - from) as f32 - 16.), px(foot as f32 + 8.)));
            Some((id, deep, px((wide - right).max(0.) as f32 + 8.), px(top.max(0.) as f32 + 8.), bar))
        });
        let turns = self.turning.is_some() || self.hovered.as_ref().is_some_and(|id| scene.node(id).and_then(|node| node.model.as_deref()).is_some_and(|model| matches!(self.solids.borrow().sight(id, model), relay_solid::Sight::Solid(_))));
        let (view, fit, spot) = (self.camera.clone(), self.fit.clone(), self.spot.clone());
        let page_ground = crate::canvas::ink(&ground, 1.);
        // What the tab writes on the page is read against the page's own colour, which is the design's.
        let light = relay_bus::design::parse_color(&ground).is_some_and(|[r, g, b, _]| 0.2126 * f32::from(r) + 0.7152 * f32::from(g) + 0.0722 * f32::from(b) > 140.);
        let caption = if light { Hsla::from(rgb(GROUND)).opacity(0.62) } else { rgb(INK3).into() };
        let marks = self.marks(&(scene.clone(), placed.clone()));
        let middle = self.camera.clone();
        let drawn = canvas(
            // A canvas that changes size (a window of its own, full screen, the panel made wider)
            // keeps in its middle what was there.
            move |bounds, _, _| {
                if let Some(was) = spot.replace(Some(bounds)) && was.size != bounds.size {
                    let mut camera = middle.get();
                    let side = |size: Pixels| f64::from(f32::from(size)) / 2.;
                    let (x, y) = camera.to_page(side(was.size.width), side(was.size.height));
                    (camera.x, camera.y) = (x - side(bounds.size.width) / camera.zoom, y - side(bounds.size.height) / camera.zoom);
                    middle.set(camera);
                }
            },
            move |bounds, _, window, cx| {
                let (wide, tall) = (f64::from(f32::from(bounds.size.width)), f64::from(f32::from(bounds.size.height)));
                if let Some(what) = fit.take() {
                    let board = |layer: &str| placed.rect(board(&scene, &page, layer));
                    let seen = view.get().visible(wide, tall);
                    let onto = match &what {
                        Fit::Page => None,
                        Fit::First => scene.children(&page).iter().find(|id| scene.node(id).is_some_and(|node| node.kind == NodeKind::Frame)).and_then(|id| placed.rect(id)),
                        Fit::Node(layer) => board(layer),
                        Fit::Reveal(layer) => board(layer).filter(|r| !r.intersects(&seen)),
                        Fit::Keep(layer) => board(layer).filter(|r| r.x < seen.x || r.y < seen.y || r.x + r.w > seen.x + seen.w || r.y + r.h > seen.y + seen.h),
                    };
                    // Everything on the page, when that was asked or the page has no artboard.
                    let onto = match (&what, onto) {
                        (Fit::Reveal(_) | Fit::Keep(_), None) => None,
                        (_, Some(r)) => Some(r),
                        (_, None) => Some(Rect::bounds(scene.children(&page).iter().filter_map(|id| placed.rects.get(id.as_str()))).unwrap_or(Rect::new(0., 0., wide, tall))),
                    };
                    // At its own size at most.
                    if let Some(fitted) = onto.map(|r| Camera::fit(&r, wide, tall, MARGIN, 1.)) && view.replace(fitted) != fitted {
                        // What is said of the view outside the canvas is drawn again.
                        window.refresh();
                    }
                }
                let camera = view.get();
                window.paint_quad(gpui::fill(bounds, page_ground));
                window.with_content_mask(Some(gpui::ContentMask { bounds }), |window| {
                    let paint = Paint { scene: &scene, placed: &placed, fonts: &fonts, camera, origin: bounds.origin, view: camera.visible(wide, tall), pictures: &pictures, solids: &solids, part: selected.as_deref().zip(part.as_deref()) };
                    solids.borrow_mut().begin(window);
                    paint.page(&page, window, cx);
                    let jobs = solids.borrow_mut().end(&scene);
                    let runs = solids.borrow().next().is_some();
                    if !jobs.is_empty() || runs {
                        this.update(cx, |design, cx| {
                            design.picture(jobs, cx);
                            design.wait(cx);
                        }).ok();
                    }
                    // Each artboard's name over its corner, where there is room to read it.
                    for id in scene.children(&page) {
                        let Some(node) = scene.node(id).filter(|node| node.kind == NodeKind::Frame) else { continue };
                        let Some(on_screen) = named(&scene, &placed, &page, id, camera.zoom).map(|name| paint.bounds(&name)) else { continue };
                        let name: SharedString = display_name(node).into();
                        let run = gpui::TextRun { len: name.len(), font: font(SANS), color: caption, background_color: None, underline: None, strikethrough: None };
                        let line = window.text_system().shape_line(name, px(11.), &[run], None);
                        let _ = line.paint(on_screen.origin, px(14.), gpui::TextAlign::Left, None, window, cx);
                    }
                    marks.paint(camera, bounds.origin, window, cx);
                });
            },
        ).size_full();

        let title = shown.title.clone();
        let pages: Vec<(String, String)> = if shown.pages.len() > 1 { shown.pages.clone() } else { Vec::new() };
        let (id, here) = (shown.id, shown.page.clone());
        let mut top = div().w_full().h(px(36.)).flex_none().px(px(8.)).flex().items_center().gap(px(2.)).child(self.layers_key(cx))
            .child(over("designs", title, false).child(div().ml(px(4.)).child(icon("chevron-down", 12, INK3)))
                .tooltip(|window, cx| gpui_component::tooltip::Tooltip::new("Every design of this project").build(window, cx)).on_click(cx.listener(|design, _, _, cx| {
                // Read again, for the times of what changed since.
                (design.picking, design.stale, design.finds) = (true, true, None);
                design.hand.motion.stop();
                cx.notify();
            })));
        for (at, (page, name)) in pages.into_iter().enumerate() {
            let on = page == here;
            top = top.child(over(("page", at), name, on).on_click(cx.listener(move |design, _, window, cx| {
                design.focus.focus(window, cx);
                design.read(Some((id, Some(page.clone()))), cx);
            })));
        }
        top = top.child(div().flex_1())
            .children(drawing.map(|drawing| div().flex().flex_none().items_center().gap(px(7.)).mr(px(6.)).text_size(px(12.)).text_color(rgb(INK2))
                .child(div().size(px(6.)).flex_none().rounded_full().bg(rgb(LIVE))).child(drawing)))
            // In a narrow room (beside another tab on a page) what it counts gives way first, so
            // the zoom keys stay.
            .child(div().min_w_0().truncate().mr(px(6.)).font_family(MONO).text_size(px(11.5)).text_color(rgb(INK3)).child(status))
            .children(play)
            // Zoom out, the whole page, zoom in; then the design on the whole screen.
            .child(corner("out", "minus", "Zoom out (-)").on_click(cx.listener(|design, _, _, cx| design.zoom(-1, cx))))
            .child(over("fit", format!("{:.0}%", camera.zoom * 100.), false).w(px(52.)).justify_center().font_family(MONO).text_size(px(11.5))
                .tooltip(|window, cx| gpui_component::tooltip::Tooltip::new("Show the whole page (0)").build(window, cx)).on_click(cx.listener(|design, _, _, cx| design.fit(cx))))
            .child(corner("in", "plus", "Zoom in (+)").on_click(cx.listener(|design, _, _, cx| design.zoom(1, cx))))
            .children((!own).then(|| corner("full", "maximize", "Full screen").on_click(cx.listener(|design, _, _, cx| Own::open(cx.entity(), &design.chat, cx)))));

        let said = shown.selected.first().and_then(|id| shown.scene.node(id)).map(|node| {
            let agent = self.chat.model.as_deref().map_or("the agent".to_string(), model_name);
            let part = self.part.as_ref().filter(|_| node.model.is_some() && picked.len() == 1).map(|part| format!("{part} of ")).unwrap_or_default();
            let what = if picked.len() > 1 { format!("these {} layers", picked.len()) } else { display_name(node) };
            (format!("Tell {agent} what to change in {part}{what}"), !field.read(cx).value().is_empty())
        });
        let refused = self.hand.said.clone().or_else(|| self.error.clone());
        let (strip, layers, foot) = (self.strip(window, cx), self.layers(window, cx), self.foot.clone());
        let (words, menu) = (self.words(cx), self.hand.menu.as_ref().map(|(at, menu, _)| (*at, menu.clone())));
        let way = self.hand.over.map(|(handle, turn)| handle.cursor(turn));
        let (keys, bar) = match keys {
            Some((id, deep, right, top, bar)) => (Some((id.clone(), deep, right, top)), bar.map(|(now, left, wide, foot)| self.bar(id, now, wide, cx).left(left).bottom(foot))),
            None => (None, None),
        };
        div().size_full().flex().flex_col().child(top).child(div().w_full().flex_1().min_h_0().flex().children(layers).child(div().id("design").h_full().flex_1().min_w_0().relative().track_focus(&self.focus).key_context(CONTEXT)
            .on_action(cx.listener(|design, _: &Next, window, cx| design.beside(1, window, cx)))
            .on_action(cx.listener(|design, _: &Before, window, cx| design.beside(-1, window, cx)))
            .on_mouse_down(MouseButton::Left, cx.listener(|design, event: &MouseDownEvent, window, cx| {
                // A press outside a text being written keeps it, and what the arrows moved is sent.
                design.finish(true, window, cx);
                design.settle(cx);
                design.hand.said = None;
                design.press = Some((event.position, false));
                // The canvas would take the keyboard for itself after this, from a field opened here.
                window.focus(&design.focus, cx);
                window.prevent_default();
                let grabbed = design.grab(event.position, event.modifiers.shift, event.modifiers.alt);
                design.turning = if design.pulls() { None } else { design.model_at(event.position) };
                // A second click in place writes in the text under it, or shows the artboard.
                if event.click_count == 2 && !event.modifiers.shift && design.hand.tool.is_none() && let (Some(under), Some((scene, _))) = (design.under(event.position), design.page()) && !under.is_empty() {
                    design.press = None;
                    design.let_grip();
                    match words::under(&scene, &under).filter(|_| design.editable()) {
                        Some(id) => design.write_in(id, window, cx),
                        None => design.fit.set(Some(Fit::Node(under[0].clone()))),
                    }
                } else if !grabbed {
                    design.let_grip();
                }
                cx.notify();
            }))
            // The page is moved with the middle button wherever the press is, over what is picked too.
            .on_mouse_down(MouseButton::Middle, cx.listener(|design, event: &MouseDownEvent, _, _| {
                design.press = Some((event.position, false));
                design.turning = None;
                design.let_grip();
            }))
            .on_mouse_down(MouseButton::Right, cx.listener(|design, event: &MouseDownEvent, window, cx| {
                window.prevent_default();
                if !design.hand.drags() {
                    design.offer(event.position, window, cx);
                }
            }))
            .on_mouse_move(cx.listener(|design, event: &MouseMoveEvent, window, cx| {
                design.measure(event.modifiers.alt, cx);
                if design.scrubs.is_some() {
                    return if event.pressed_button == Some(MouseButton::Left) { design.scrub(event.position, cx) } else { design.let_go(cx) };
                }
                let Some((from, moved)) = design.press.as_mut().filter(|_| matches!(event.pressed_button, Some(MouseButton::Left | MouseButton::Middle))) else {
                    // The button was let go where the canvas could not hear it.
                    if design.hand.drags() {
                        design.press = None;
                        design.drop_it(window, cx);
                    }
                    design.point_at(event.position, cx);
                    let over = design.model_at(event.position);
                    if over != design.hovered && design.clips.is_none() {
                        design.hovered = over;
                        cx.notify();
                    }
                    return;
                };
                let by = event.position - *from;
                if *moved || f32::from(by.x).hypot(f32::from(by.y)) > 3. {
                    (*from, *moved) = (event.position, true);
                    // A drag on a model seen in depth turns it; one on what is picked moves or sizes
                    // it; anywhere else it moves the page.
                    if let Some(id) = design.turning.clone() && let Some(model) = design.model(&id) && matches!(design.solids.borrow().sight(&id, model), relay_solid::Sight::Solid(_)) {
                        return design.turn(&id, [f32::from(by.x), f32::from(by.y)], cx);
                    }
                    if design.gripped() {
                        return design.haul(event.position, event.modifiers.shift, event.modifiers.alt, cx);
                    }
                    let mut camera = design.camera.get();
                    camera.pan(f64::from(f32::from(by.x)), f64::from(f32::from(by.y)));
                    design.camera.set(camera);
                    design.hand.hover = None;
                    design.moved();
                    cx.notify();
                }
            }))
            .on_modifiers_changed(cx.listener(|design, event: &ModifiersChangedEvent, _, cx| design.keyed(event.modifiers.shift, event.modifiers.alt, cx)))
            .on_hover(cx.listener(|design, over: &bool, _, cx| if !*over && !design.hand.drags() && (design.hand.hover.take().is_some() | design.hand.over.take().is_some()) {
                cx.notify();
            }))
            .on_mouse_up(MouseButton::Left, cx.listener(|design, event: &MouseUpEvent, window, cx| {
                design.turning = None;
                design.let_go(cx);
                match design.press.take() {
                    Some((_, false)) if design.put_down(window, cx) => {}
                    Some((_, false)) => {
                        design.let_grip();
                        design.pick(event.position, event.modifiers.shift, cx);
                    }
                    _ if design.hand.drags() => design.drop_it(window, cx),
                    _ => design.let_grip(),
                }
            }))
            // Let go outside the canvas, a drag is kept as it stands.
            .on_mouse_up_out(MouseButton::Left, cx.listener(|design, _, window, cx| if design.hand.drags() {
                design.press = None;
                design.drop_it(window, cx);
            }))
            .on_mouse_up(MouseButton::Middle, cx.listener(|design, _, _, _| design.press = None))
            .on_scroll(cx.listener(|design, event: &ScrollEvent, window, cx| {
                let Some(spot) = design.spot.get() else { return };
                let by = event.delta.pixel_delta(window.line_height());
                let mut camera = design.camera.get();
                if event.modifiers.control {
                    let at = event.position - spot.origin;
                    camera.zoom_at(f64::from(f32::from(at.x)), f64::from(f32::from(at.y)), camera.zoom * f64::from(f32::from(by.y) / 240.).exp());
                } else {
                    camera.pan(f64::from(f32::from(by.x)), f64::from(f32::from(by.y)));
                }
                design.camera.set(camera);
                design.moved();
                cx.notify();
            }))
            .on_key_down(cx.listener(|design, event: &KeyDownEvent, window, cx| match event.keystroke.key.as_str() {
                // A key typed in the field under the canvas is a word of it.
                key if key != "escape" && (design.field.as_ref().is_some_and(|(field, _)| field.focus_handle(cx).is_focused(window)) || design.hand.strip.is_typed_in(window, cx)) => {}
                // Held down, only what goes a step at a time is done again: not a paste, nor a copy.
                key if event.is_held && design.focus.is_focused(window) && !matches!(key, "up" | "down" | "left" | "right" | "z" | "y" | "[" | "]" | "{" | "}" | "=" | "+" | "-") => cx.stop_propagation(),
                // The canvas's own keys: an edit, or a step through the layers.
                _ if design.focus.is_focused(window) && design.pressed(&event.keystroke, window, cx) => cx.stop_propagation(),
                "=" | "+" => design.zoom(1, cx),
                "-" => design.zoom(-1, cx),
                "0" => design.fit(cx),
                // A key of the canvas that has the focus is pressed by it instead.
                "space" if design.focus.is_focused(window) => match design.held().and_then(|id| Some((design.runs(&id)?, id))) {
                    Some((runs, id)) => design.play(&id, None, !runs, cx),
                    None => design.play_page(window, cx),
                },
                key @ ("2" | "3") => {
                    if let Some(id) = design.held() {
                        design.depth(&id, key == "3", cx);
                    }
                }
                key @ ("left" | "right" | "up" | "down") => {
                    if let Some(id) = design.held() {
                        // A twelfth of the way round, or of the way over it.
                        let step = [("left", [53., 0.]), ("right", [-53., 0.]), ("up", [0., 27.]), ("down", [0., -27.])];
                        design.turn(&id, step.into_iter().find(|(name, _)| *name == key).map_or([0.; 2], |(_, by)| by), cx);
                    }
                }
                // Esc lets go of the picked layer; with none, a window of its own closes.
                "escape" => {
                    if design.hand.motion.stop() {
                        return cx.notify();
                    }
                    let picked = !design.picked().is_empty() || design.part.is_some();
                    if !picked && Apart::window(&design.chat.session, cx) == Some(window.window_handle()) {
                        return window.remove_window();
                    }
                    design.hand.said = None;
                    design.choose(Vec::new(), cx);
                }
                _ => {}
            }))
            .when(turns, |canvas| canvas.cursor(gpui::CursorStyle::OpenHand))
            .when_some(way, |canvas, way| canvas.cursor(way))
            .when_some(self.hand.tool, |canvas, tool| canvas.cursor(if tool == adding::Tool::Text { gpui::CursorStyle::IBeam } else { gpui::CursorStyle::Crosshair }))
            .child(div().absolute().inset_0().child(drawn))
            .children(words)
            .children(keys.map(|(id, deep, right, top)| {
                let (three, two) = (id.clone(), id);
                div().absolute().top(top).right(right).flex().gap(px(2.)).p(px(2.)).rounded(px(9.)).bg(rgb(CARD)).border_1().border_color(edge2())
                    .on_mouse_down(MouseButton::Left, |_, _, cx| cx.stop_propagation())
                    .child(over("solid", "3D", deep).tooltip(|window, cx| gpui_component::tooltip::Tooltip::new("Drag to turn it").build(window, cx)).on_click(cx.listener(move |design, _, _, cx| design.depth(&three, true, cx))))
                    .child(over("flat", "2D", !deep).tooltip(|window, cx| gpui_component::tooltip::Tooltip::new("Front, side and top, with sizes").build(window, cx)).on_click(cx.listener(move |design, _, _, cx| design.depth(&two, false, cx))))
            }))
            .children(bar)
            // Over a design of any colour, so on a card of its own.
            .children(refused.map(|refused| div().absolute().top(px(12.)).left(px(16.)).right(px(16.)).flex().child(div().px(px(10.)).py(px(6.)).rounded(px(9.)).bg(rgb(CARD)).border_1().border_color(edge2())
                .text_size(px(12.5)).text_color(rgb(INK2)).child(SharedString::from(refused)))))
            .children(self.tools(cx).map(|tools| div().absolute().bottom(px(16.)).left_0().right_0().flex().justify_center().child(tools)))
            .children(said.map(|(hint, ready)| {
                // The strip of what is picked stands over the field; how high the two are, the bar that
                // plays a model stands over.
                div().absolute().bottom(px(16.)).left(px(16.)).right(px(16.)).flex().flex_col().items_center().gap(px(8.))
                    .child(canvas(move |bounds, _, _| foot.set(bounds.size.height), |_, _, _, _| {}).absolute().size_full())
                    .children(strip)
                    // A press in the field is not one on the page.
                    .child(div().on_mouse_down(MouseButton::Left, cx.listener(|design, _, window, cx| {
                        design.finish(true, window, cx);
                        design.settle(cx);
                        cx.stop_propagation();
                    }))
                    // With nothing typed, Ctrl Z is the page's: what was just done from here goes back.
                    .capture_action(cx.listener(|design, _: &Undo, window, cx| {
                        if design.field.as_ref().is_some_and(|(field, _)| field.read(cx).value().is_empty()) && design.did() {
                            design.act(edit::Act::Undo, window, cx);
                            cx.stop_propagation();
                        }
                    }))
                    .w_full().max_w(px(620.)).min_h(px(44.)).rounded(px(12.)).bg(rgb(CARD)).border_1().border_color(edge2()).pl(px(6.)).pr(px(8.)).py(px(4.))
                        .flex().items_center().gap(px(8.))
                        .child(div().flex_1().min_w_0().relative().text_size(px(14.))
                            .when(!ready, |field| field.child(div().absolute().left(px(8.)).top_0().bottom_0().flex().items_center().truncate().text_color(rgb(INK3)).child(SharedString::from(hint))))
                            .child(Textarea::new(&field).appearance(false).context_menu(crate::fields::menu(&field))))
                        .child(div().id("tell").size(px(28.)).flex().flex_none().items_center().justify_center().rounded(px(8.)).bg(rgb(INK)).cursor_pointer().tab_index(0).focus_visible(ring)
                            .hover(|key| key.bg(rgb(0xFFFFFF))).child(icon("arrow-up", 16, GROUND))
                            .on_click(cx.listener(|design, _, window, cx| design.tell(window, cx)))))
            }))
            .children(menu.map(|(at, menu)| deferred(anchored().position(at).snap_to_window_with_margin(px(8.)).child(menu)).with_priority(gpui_base::POPUP_PRIORITY)))))
            .into_any_element()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use relay_client::design::layout::Measure;

    struct Fixed;
    impl Measure for Fixed {
        fn measure(&self, _: &Node, _: Option<f64>) -> (f64, f64) {
            (80., 20.)
        }
    }

    fn page(nodes: Value) -> (Scene, Placed) {
        let scene = Scene::new(serde_json::from_value(nodes).unwrap());
        let placed = place(&scene, "page-1", &Fixed);
        (scene, placed)
    }

    #[test]
    fn a_designs_colours_are_read_when_it_names_no_styles() {
        let got = |more: Value| -> GetOut {
            let mut answer = json!({"design": {"id": 1, "project_id": 1, "session": null, "title": "One", "rev": 2, "pages": 1, "nodes": 1, "created_by": "user", "updated_by": "user",
                "created_at": "", "updated_at": "", "deleted_at": null}, "nodes": [], "assets_dir": ""});
            answer.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
            serde_json::from_value(answer).unwrap()
        };
        assert_eq!(got(json!({"colors": {"ink": "#141414"}})).colors.get("ink").map(String::as_str), Some("#141414"));
        let styled = got(json!({"styles": {"card": {"fill": "#FFFFFF"}}}));
        assert!(styled.styles.contains_key("card") && styled.colors.is_empty());
        assert!(got(json!({})).styles.is_empty());
    }

    #[test]
    fn a_layer_stands_on_the_artboard_that_holds_it() {
        let (scene, _) = page(json!([
            {"id": "page-1", "kind": "page"},
            {"id": "home", "kind": "frame", "parent": "page-1", "x": 0, "y": 0, "w": 400, "h": 300},
            {"id": "card", "kind": "frame", "parent": "home", "x": 20, "y": 20, "w": 200, "h": 100},
            {"id": "title", "kind": "text", "parent": "card", "text": "Plan"},
        ]));
        assert_eq!((board(&scene, "page-1", "title"), board(&scene, "page-1", "card"), board(&scene, "page-1", "home")), ("home", "home", "home"));
    }

    #[test]
    fn an_artboard_is_named_over_its_corner_unless_the_design_wrote_there_or_it_is_too_small() {
        let (scene, placed) = page(json!([
            {"id": "page-1", "kind": "page"},
            {"id": "home", "kind": "frame", "parent": "page-1", "x": 0, "y": 0, "w": 400, "h": 300},
            {"id": "next", "kind": "frame", "parent": "page-1", "x": 480, "y": 0, "w": 400, "h": 300},
            {"id": "heading", "kind": "text", "parent": "page-1", "x": 480, "y": -16, "text": "2 · Next"},
        ]));
        let name = named(&scene, &placed, "page-1", "home", 1.).unwrap();
        assert_eq!((name.x, name.y, name.w), (0., -NAME_ROOM, NAME_WIDE));
        // Half the size on screen: the same room in screen pixels is twice as much of the page.
        assert_eq!(named(&scene, &placed, "page-1", "home", 0.5).unwrap().y, -2. * NAME_ROOM);
        assert_eq!(named(&scene, &placed, "page-1", "next", 1.), None, "the design's own heading is there");
        assert_eq!(named(&scene, &placed, "page-1", "home", 0.1), None, "40 px wide on screen");
    }

    #[test]
    fn the_agent_is_told_every_layer_picked_or_how_many_more_there_are() {
        let (scene, _) = page(json!([
            {"id": "page-1", "kind": "page"},
            {"id": "title", "kind": "text", "parent": "page-1", "text": "Plan"},
            {"id": "card", "kind": "rect", "parent": "page-1", "name": "Card", "w": 80, "h": 40},
        ]));
        let nodes = [scene.node("title").unwrap(), scene.node("card").unwrap()];
        let one = about("Trips", 4, &nodes[..1], None).unwrap();
        assert_eq!(one["label"], "Trips \u{b7} Plan");
        assert!(one["told"].as_str().is_some_and(|told| told.contains("with a layer picked") && told.contains("title (text \"Plan\")")));
        let both = about("Trips", 4, &nodes, None).unwrap();
        assert_eq!(both["label"], "Trips \u{b7} Plan and 1 more");
        assert!(both["told"].as_str().is_some_and(|told| told.contains("2 layers picked") && told.contains("card (rectangle \"Card\")")));
        assert_eq!(both["design"], json!({"design_id": 4, "nodes": ["title", "card"]}));
        let many = vec![nodes[1]; 200];
        assert!(about("Trips", 4, &many, None).unwrap()["told"].as_str().is_some_and(|told| told.chars().count() <= 2000 && told.contains(" more. Change them")));
        assert!(about("Trips", 4, &[], None).is_none());
    }
}

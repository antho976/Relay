//! The person's own edits of the design on the canvas: what a press takes hold of, what a drag
//! shows, and how an edit is kept.
//!
//! An edit is worked out on the page as the window holds it, shown at once, and sent as one
//! `design.apply` list when it is done: a drag on its release, a run of arrow presses 350 ms after
//! the last. One list is on its way at a time, in order. The answer says what undoes it, which is
//! what Ctrl Z sends; the engine then skips what somebody changed since. An edit the engine
//! refuses is said, and the page read again whole, so the canvas never goes on showing it.
//! While a hand is on the page nothing it is read from underneath it: a change of the agent's
//! waits until the drag, the typing or the sending is over (`Design::holds`).
use super::moves::{self, Dragged, Handle, Held, View};
use super::adding::{self, Ground, Tool};
use super::align::{self, WAYS};
use super::layers::Layers;
use super::moving::Motion;
use super::strip::Strip;
use super::words::Typing;
use super::{Design, Drawn, Fit, UNMADE};
use crate::link::Refused;
use crate::theme::*;
use gpui::{App, Context, DismissEvent, Entity, Focusable, Keystroke, Pixels, Point, SharedString, Subscription, WeakEntity, Window, div, prelude::*, px, rgb};
use gpui_component::menu::{PopupMenu, PopupMenuItem};
use relay_bus::design::{Expect, NodeKind, NodeOp};
use relay_bus::ops::design::ApplyOut;
use relay_client::design::layout::{is_laid, place_again};
use relay_client::design::edit::Align;
use relay_client::design::{Rect, Scene, edit, hit};
use serde_json::{Map, Value, json};
use std::collections::VecDeque;
use std::rc::Rc;
use std::time::Duration;

/// How many edits can be undone.
const HISTORY: usize = 200;

/// How long after the last arrow press the run of them is one edit, sent.
const RUN: Duration = Duration::from_millis(350);

/// How far a copy made with Ctrl D stands from what it copies.
const BESIDE: f64 = 16.;

/// What a press on the canvas took hold of. Points are the page's.
#[derive(Default)]
enum Grip {
    /// Nothing of the design: a drag moves the page.
    #[default]
    None,
    /// The layers picked. With Alt a copy of them is dragged, made at the first move.
    Move { from: (f64, f64), ids: Vec<String>, alt: bool, copy: Option<(Vec<NodeOp>, Drawn)> },
    Size(Handle),
    /// An end of a line: the last one, or the first.
    End(String, bool),
    /// The empty page with Shift held: a box that picks the layers of `scope` it touches.
    Sweep { from: (f64, f64), scope: String },
    /// A layer drawn with a tool, from where it was pressed.
    Draw { from: (f64, f64), tool: Tool },
}

/// One edit that can be taken back, or put back: what the engine answered undoes the one before.
struct Step {
    ops: Vec<NodeOp>,
    expect: Option<Vec<Expect>>,
    picked: Vec<String>,
    page: String,
}

/// What waits to be sent.
enum What {
    Edit { ops: Vec<NodeOp>, expect: Vec<Expect>, picked: Vec<String> },
    Undo,
    Redo,
}

struct Job {
    design: i64,
    page: String,
    /// The read the page was from: read again since, an answer is no longer laid onto it.
    landed: u64,
    what: What,
}

/// A run of presses of a key that steps: seen at once, and one edit when it rests.
#[derive(Clone, Debug)]
pub(super) enum Run {
    /// What is picked moved by the arrows, this far.
    Moved(f64, f64),
    /// A number of the strip stepped, as the edits that write it.
    Set(Vec<NodeOp>),
}

/// Something the keys and the right-press menu do to what is picked.
#[derive(Clone, Copy, PartialEq, Debug)]
pub(super) enum Act {
    Undo,
    Redo,
    Delete,
    Duplicate,
    Group,
    Ungroup,
    /// Up or down among its neighbours, all the way with the second.
    Stack(bool, bool),
    Holder,
    Child,
    Beside(i64),
    All,
    CopyText,
    CopyId,
    Hide,
    Lock,
    Cut,
    Copy,
    Paste,
    Align(Align),
    CopyLook,
    PasteLook,
    /// As PNG files, this many times their size, or with 0 as a picture on the clipboard.
    Export(u8),
}

/// Everything the canvas holds for the person's own edits.
#[derive(Default)]
pub(super) struct Hand {
    grip: Grip,
    /// The picks a press began with, back when it is called off.
    had: Vec<String>,
    /// Where the pointer last dragged, to work the drag out again when a key changes what it does.
    at: Option<Point<Pixels>>,
    pub(super) dragged: Dragged,
    /// The box a sweep has drawn.
    pub(super) swept: Option<Rect>,
    /// The page as the edit under way leaves it.
    pub(super) preview: Option<Drawn>,
    /// What a run of key presses has come to, not sent yet, and how many presses there were.
    run: Option<Run>,
    pressed: u64,
    undo: Vec<Step>,
    redo: Vec<Step>,
    queue: VecDeque<Job>,
    sending: bool,
    /// The newest rev the engine told of.
    seen: i64,
    /// Every edit made here, counted: a read begun before one no longer says what the page is.
    pub(super) serial: u64,
    /// How many reads have been shown.
    pub(super) landed: u64,
    /// The page holds an edit the engine does not: it is read whole.
    pub(super) whole: bool,
    /// The layer under the pointer, and the handle under it with how its box is turned.
    pub(super) hover: Option<String>,
    pub(super) over: Option<(Handle, f64)>,
    /// The tool in hand; with none it is the pointer.
    pub(super) tool: Option<Tool>,
    /// Alt is held: how far things are apart is shown.
    pub(super) alt: bool,
    pub(super) typing: Option<Typing>,
    pub(super) strip: Strip,
    pub(super) layers: Layers,
    pub(super) motion: Motion,
    pub(super) menu: Option<(Point<Pixels>, Entity<PopupMenu>, Subscription)>,
    /// What an edit could not do, until the next press.
    pub(super) said: Option<String>,
}

impl Hand {
    /// The design on the canvas is another: what was done to the one before is not undone here.
    pub(super) fn renew(&mut self) {
        (self.grip, self.preview, self.typing, self.hover, self.over, self.run) = (Grip::None, None, None, None, None, None);
        (self.undo, self.redo, self.seen, self.whole) = (Vec::new(), Vec::new(), 0, false);
        self.tool = None;
        self.motion.stop();
        self.layers.renew();
    }

    /// A box, a side, an end or a copy is being dragged.
    pub(super) fn drags(&self) -> bool {
        self.at.is_some()
    }

    /// The layer being drawn, when its size is worth saying.
    pub(super) fn draws(&self) -> Option<&str> {
        match (&self.grip, self.dragged.ops.as_slice()) {
            (Grip::Draw { tool, .. }, [NodeOp::Add { node, .. }]) if self.at.is_some() && !matches!(tool, Tool::Line | Tool::Text) => Some(&node.id),
            _ => None,
        }
    }
}

/// `ops` as this page takes them, run on a copy of it: `None` when it would refuse them.
fn tried(scene: &Scene, mut ops: Vec<NodeOp>) -> Option<Scene> {
    scene.fit(&mut ops);
    let mut next = scene.clone();
    next.apply_all(&ops).ok()?;
    Some(next)
}

impl Design {
    /// Whether the page can be edited: one the engine has, at rest, with no drawing under way on it.
    pub(super) fn editable(&self) -> bool {
        self.draft.is_none() && !self.hand.motion.plays() && self.shown.as_ref().is_some_and(|shown| shown.id != UNMADE && shown.placed.is_some())
    }

    /// Whether an edit is being made or sent: the page is read again after it.
    pub(super) fn holds(&self) -> bool {
        let hand = &self.hand;
        hand.drags() || hand.preview.is_some() || hand.typing.is_some() || hand.sending || !hand.queue.is_empty()
    }

    /// The page as the engine or the last edit left it, without the edit under way.
    pub(super) fn page(&self) -> Option<Drawn> {
        let shown = self.shown.as_ref()?;
        Some((shown.scene.clone(), shown.placed.clone()?))
    }

    /// Whether an edit made here can be undone.
    pub(super) fn did(&self) -> bool {
        !self.hand.undo.is_empty() || self.hand.sending || !self.hand.queue.is_empty()
    }

    pub(super) fn picked(&self) -> &[String] {
        self.shown.as_ref().map_or(&[], |shown| shown.selected.as_slice())
    }

    /// Picks these layers in place of what is.
    pub(super) fn choose(&mut self, ids: Vec<String>, cx: &mut Context<Self>) {
        self.settle(cx);
        self.part = None;
        // What is picked is there to be taken hold of, which a tool would draw over.
        if !ids.is_empty() {
            self.hand.tool = None;
        }
        if let Some(shown) = self.shown.as_mut() {
            shown.selected = ids;
        }
        cx.notify();
    }

    /// Picks a layer the keys or the list went to, and brings its artboard into view.
    pub(super) fn go_to(&mut self, id: String, cx: &mut Context<Self>) {
        self.fit.set(Some(Fit::Reveal(id.clone())));
        self.choose(vec![id], cx);
    }

    pub(super) fn say(&mut self, words: impl Into<String>, cx: &mut Context<Self>) {
        self.hand.said = Some(words.into());
        cx.notify();
    }

    /// A point of the window, on the canvas and on the page.
    pub(super) fn point(&self, at: Point<Pixels>) -> Option<((f64, f64), (f64, f64))> {
        let spot = self.spot.get()?;
        let on = (f64::from(f32::from(at.x - spot.origin.x)), f64::from(f32::from(at.y - spot.origin.y)));
        Some((on, self.camera.get().to_page(on.0, on.1)))
    }

    /// The handle under a point of the canvas, with how its box is turned.
    fn handle(&self, (x, y): (f64, f64)) -> Option<(Handle, f64)> {
        let (scene, placed) = self.page()?;
        let ids = self.picked();
        if !moves::sizes(&scene, ids) {
            return None;
        }
        let (r, turn) = moves::around(&scene, &placed, ids)?;
        moves::handle_at(&self.camera.get().rect_to_screen(&r), turn, x, y).map(|handle| (handle, turn))
    }

    /// What a press at `at` takes hold of, for the drag that may follow. Says whether it is
    /// something of the design.
    pub(super) fn grab(&mut self, at: Point<Pixels>, shift: bool, alt: bool) -> bool {
        self.hand.grip = Grip::None;
        let (true, Some((on, p)), Some((scene, placed))) = (self.editable(), self.point(at), self.page()) else { return false };
        let ids = self.picked().to_vec();
        let camera = self.camera.get();
        self.hand.had = ids.clone();
        if let Some(tool) = self.hand.tool {
            self.hand.grip = Grip::Draw { from: p, tool };
            return true;
        }
        if let [id] = ids.as_slice() {
            let ends = moves::ends(&scene, &placed, id);
            let near = |end: &(f64, f64)| { let (x, y) = camera.to_screen(end.0, end.1); (x - on.0).abs() <= 7. && (y - on.1).abs() <= 7. };
            if let Some(end) = ends.iter().position(near) {
                self.hand.grip = Grip::End(id.clone(), end > 0);
                return true;
            }
        }
        if let Some((handle, _)) = self.handle(on) {
            self.hand.grip = Grip::Size(handle);
            return true;
        }
        if ids.iter().any(|id| moves::shown_box(&scene, &placed, id).is_some_and(|r| r.inflate(3. / camera.zoom).contains(p.0, p.1))) {
            let ids = moves::movable(&scene, &ids);
            if !ids.is_empty() {
                self.hand.grip = Grip::Move { from: p, ids, alt, copy: None };
                return true;
            }
            return false;
        }
        if shift && let Some(shown) = &self.shown {
            // Inside the artboard under it, when that has layers to pick; else among the artboards.
            let first = hit::chain(&scene, &placed, &shown.page, p.0, p.1, 0.).into_iter().next();
            let scope = first.filter(|id| scene.node(id).is_some_and(|node| node.kind == NodeKind::Frame) && !scene.children(id).is_empty()).unwrap_or_else(|| shown.page.clone());
            self.hand.grip = Grip::Sweep { from: p, scope };
            return true;
        }
        false
    }

    /// Whether what a press took hold of is dragged, not the page.
    pub(super) fn gripped(&self) -> bool {
        !matches!(self.hand.grip, Grip::None)
    }

    /// Whether it is a handle, an end or a drawing, which come before the model they may be on.
    pub(super) fn pulls(&self) -> bool {
        matches!(self.hand.grip, Grip::Size(_) | Grip::End(..) | Grip::Draw { .. })
    }

    pub(super) fn let_grip(&mut self) {
        self.hand.grip = Grip::None;
    }

    /// The pointer drags what was taken hold of to `at`: the page is drawn as it would be left.
    pub(super) fn haul(&mut self, at: Point<Pixels>, shift: bool, alt: bool, cx: &mut Context<Self>) {
        let (Some((_, p)), Some((mut scene, mut placed)), Some(spot), Some(fonts)) = (self.point(at), self.page(), self.spot.get(), self.fonts.clone()) else { return };
        let Some(shown) = self.shown.as_mut() else { return };
        let camera = self.camera.get();
        let view = View { seen: camera.visible(f64::from(f32::from(spot.size.width)), f64::from(f32::from(spot.size.height))), zoom: camera.zoom };
        let mut held = Held { one: shift, alt };
        self.hand.at = Some(at);
        self.hand.hover = None;
        let mut dragged = match &mut self.hand.grip {
            Grip::None => return,
            Grip::Move { from, ids, alt: copies, copy } => {
                if *copies {
                    *copies = false;
                    let mut next = (*scene).clone();
                    let (ops, roots) = edit::duplicate(&mut next, &placed, ids, 0.);
                    if !ops.is_empty() && next.apply_all(&ops).is_ok() {
                        let there = place_again(&next, &shown.page, &*fonts, &scene, &placed);
                        *copy = Some((ops, (Rc::new(next), Rc::new(there))));
                        *ids = roots.clone();
                        shown.selected = roots;
                    }
                }
                // Alt held to drag a copy still snaps; pressed on the way it lets go of the lines.
                if let Some((ops, page)) = copy {
                    (scene, placed) = page.clone();
                    held.alt = false;
                    let mut dragged = moves::dragged(&scene, &placed, ids, *from, p, held, view);
                    dragged.ops = ops.iter().cloned().chain(dragged.ops).collect();
                    (scene, placed) = (shown.scene.clone(), shown.placed.clone().expect("placed: the page is"));
                    dragged
                } else {
                    moves::dragged(&scene, &placed, ids, *from, p, held, view)
                }
            }
            Grip::Size(handle) => moves::resized(&scene, &placed, &shown.selected, *handle, p, held, view),
            Grip::End(id, last) => moves::end_moved(&scene, &placed, id, *last, p, held, view),
            Grip::Draw { from, tool } => {
                // A text shows how wide it will be; there is nothing of it to see yet.
                self.hand.swept = (*tool == Tool::Text).then(|| Rect::spanning(*from, p));
                adding::drawn(&Ground { scene: &scene, placed: &placed, page: &shown.page }, *tool, *from, Some(p), held, view)
            }
            Grip::Sweep { from, scope } => {
                let area = Rect::spanning(*from, p);
                self.hand.swept = Some(area);
                let mut ids = self.hand.had.clone();
                for id in hit::marquee(&scene, &placed, scope, &area) {
                    if !ids.contains(&id) {
                        ids = moves::toggled(&scene, ids, &id);
                    }
                }
                shown.selected = ids;
                return cx.notify();
            }
        };
        let ops = std::mem::take(&mut dragged.ops);
        self.hand.preview = tried(&scene, ops.clone()).map(|next| {
            let there = super::timed("drag place", || place_again(&next, &shown.page, &*fonts, &scene, &placed));
            (Rc::new(next), Rc::new(there))
        });
        dragged.ops = ops;
        self.hand.dragged = dragged;
        cx.notify();
    }

    /// Shift or Alt was pressed or let go on the way: the drag is worked out again.
    pub(super) fn keyed(&mut self, shift: bool, alt: bool, cx: &mut Context<Self>) {
        self.measure(alt, cx);
        if let Some(at) = self.hand.at {
            self.haul(at, shift, alt, cx);
        }
    }

    /// Shows how far what is picked is from the layer under the pointer while Alt is held.
    pub(super) fn measure(&mut self, alt: bool, cx: &mut Context<Self>) {
        if std::mem::replace(&mut self.hand.alt, alt) != alt && !self.picked().is_empty() {
            cx.notify();
        }
    }

    /// A press that was no drag: with a tool in hand it puts one down there, at its own size.
    /// Says whether there was a tool.
    pub(super) fn put_down(&mut self, window: &mut Window, cx: &mut Context<Self>) -> bool {
        let Grip::Draw { from, tool } = std::mem::take(&mut self.hand.grip) else { return false };
        let (Some((scene, placed)), Some(shown)) = (self.page(), &self.shown) else { return false };
        let view = View { seen: Rect::default(), zoom: self.camera.get().zoom };
        let op = adding::drawn(&Ground { scene: &scene, placed: &placed, page: &shown.page }, tool, from, None, Held::default(), view).ops.pop();
        self.add(tool, op, window, cx);
        true
    }

    /// The button was let go: the drag is kept, as one edit.
    pub(super) fn drop_it(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        let mut ops = std::mem::take(&mut self.hand.dragged).ops;
        if let Grip::Draw { tool, .. } = self.hand.grip {
            (self.hand.grip, self.hand.at, self.hand.preview, self.hand.swept) = (Grip::None, None, None, None);
            return self.add(tool, ops.pop(), window, cx);
        }
        let copied = matches!(self.hand.grip, Grip::Move { copy: Some(_), .. });
        (self.hand.grip, self.hand.at, self.hand.preview, self.hand.swept) = (Grip::None, None, None, None);
        if !ops.is_empty() {
            let had = std::mem::take(&mut self.hand.had);
            let kept = self.commit(ops, had.clone(), cx);
            if !kept && copied && let Some(shown) = self.shown.as_mut() {
                shown.selected = had;
            }
        }
        cx.notify();
    }

    /// The drag is called off: the page and what was picked are as they were.
    pub(super) fn call_off(&mut self, cx: &mut Context<Self>) {
        (self.hand.grip, self.hand.at, self.hand.preview, self.hand.swept, self.hand.dragged) = (Grip::None, None, None, None, Dragged::default());
        (self.press, self.hand.tool) = (None, None);
        if let Some(shown) = self.shown.as_mut() {
            shown.selected = std::mem::take(&mut self.hand.had);
        }
        cx.notify();
    }

    /// Runs `ops` on the page and sends them. `had` is what was picked before them, picked again
    /// when they are undone. Says whether anything changed.
    pub(super) fn commit(&mut self, mut ops: Vec<NodeOp>, had: Vec<String>, cx: &mut Context<Self>) -> bool {
        let (true, Some(fonts), Some((scene, placed))) = (self.editable(), self.fonts.clone(), self.page()) else { return false };
        scene.fit(&mut ops);
        let expect = edit::expect_for(&scene, &ops);
        let mut next = (*scene).clone();
        let ops = match next.apply_effective(ops) {
            Ok(ops) if ops.is_empty() => return false,
            Ok(ops) => ops,
            Err(why) => {
                self.say(why, cx);
                return false;
            }
        };
        let hand = &mut self.hand;
        hand.serial += 1;
        hand.said = None;
        hand.redo.clear();
        let Some(shown) = self.shown.as_mut() else { return false };
        shown.placed = Some(Rc::new(place_again(&next, &shown.page, &*fonts, &scene, &placed)));
        shown.selected.retain(|id| next.node(id).is_some());
        shown.scene = Rc::new(next);
        hand.queue.push_back(Job { design: shown.id, page: shown.page.clone(), landed: hand.landed, what: What::Edit { ops, expect, picked: had } });
        self.pump(cx);
        cx.notify();
        true
    }

    /// [`Design::commit`], with what is picked now picked again on undo.
    pub(super) fn keep(&mut self, ops: Vec<NodeOp>, cx: &mut Context<Self>) -> bool {
        let had = self.picked().to_vec();
        self.commit(ops, had, cx)
    }

    /// Sends what waits, one list at a time.
    fn pump(&mut self, cx: &mut Context<Self>) {
        while !self.hand.sending {
            let Some(job) = self.hand.queue.pop_front() else { return };
            let step = match &job.what {
                What::Edit { .. } => None,
                What::Undo => self.hand.undo.pop(),
                What::Redo => self.hand.redo.pop(),
            };
            let payload = match (&job.what, &step) {
                (What::Edit { ops, expect, .. }, _) => (ops.clone(), Some(expect.clone()), false),
                (_, Some(step)) => (step.ops.clone(), step.expect.clone(), true),
                (_, None) => continue,
            };
            self.hand.sending = true;
            let (link, id) = (self.link.clone(), job.design);
            cx.spawn(async move |this, cx| {
                let answer = cx.background_executor().spawn(async move { link.read::<ApplyOut>("design.apply", sent(id, &payload.0, payload.1.as_deref(), payload.2)) }).await;
                this.update(cx, |design, cx| {
                    design.hand.sending = false;
                    match answer {
                        Ok(out) => design.answered(job, step, out, cx),
                        Err(refused) => design.refused(refused, cx),
                    }
                    design.pump(cx);
                    // Somebody else changed the design meanwhile: it is read now that no hand is on it.
                    let behind = design.shown.as_ref().is_some_and(|shown| design.hand.seen > shown.rev);
                    if !design.holds() && behind {
                        design.stale = true;
                    }
                    cx.notify();
                }).ok();
            }).detach();
        }
    }

    /// The engine kept a list: the page takes its rev and the layers as they are stored, and what
    /// undoes it is kept.
    fn answered(&mut self, job: Job, step: Option<Step>, out: ApplyOut, cx: &mut Context<Self>) {
        let undoes = matches!(job.what, What::Undo);
        let had = match &job.what {
            What::Edit { picked, .. } => picked.clone(),
            _ => self.picked().to_vec(),
        };
        let back = out.inverse.filter(|ops| !ops.is_empty()).map(|ops| Step { ops, expect: out.expect, picked: had, page: job.page.clone() });
        let Some(shown) = self.shown.as_mut().filter(|shown| shown.id == job.design) else { return };
        if let Some(back) = back {
            let back = Step { page: step.as_ref().map_or(back.page.clone(), |step| step.page.clone()), ..back };
            let onto = if undoes { &mut self.hand.redo } else { &mut self.hand.undo };
            onto.push(back);
            if onto.len() > HISTORY {
                onto.remove(0);
            }
        }
        // Undone on a page that is not in view: gone to, as it is there that something changed.
        if let Some(step) = &step && step.page != shown.page {
            let (id, page) = (shown.id, step.page.clone());
            return self.read(Some((id, Some(page))), cx);
        }
        if job.landed != self.hand.landed || out.prev_rev != shown.rev || out.reread || (step.is_some() && !out.skipped.is_empty()) {
            self.stale = true;
            if step.is_some() && out.removed_count == 0 && out.ids.iter().all(String::is_empty) {
                self.say("Changed since, so it is left as it is.", cx);
            }
            return;
        }
        let mut next = (*shown.scene).clone();
        if let Some(step) = &step {
            if step.ops.iter().any(|op| next.apply(op).is_err()) {
                self.stale = true;
                return;
            }
            self.hand.serial += 1;
        }
        shown.rev = out.rev;
        let ahead = self.hand.queue.iter().filter_map(|job| match &job.what { What::Edit { ops, .. } => Some(ops), _ => None }).flatten();
        next.confirm_all(out.nodes.unwrap_or_default(), ahead);
        if let (Some(placed), Some(fonts)) = (&shown.placed, &self.fonts) {
            shown.placed = Some(Rc::new(place_again(&next, &shown.page, &**fonts, &shown.scene, placed)));
        }
        if let Some(step) = step {
            shown.selected = step.picked;
        }
        shown.selected.retain(|id| next.node(id).is_some());
        shown.scene = Rc::new(next);
        // A drag that began before the answer goes on from the page as it is now.
        if let Some(at) = self.hand.at {
            self.haul(at, false, false, cx);
        }
    }

    /// The engine did not keep a list: the page is read again whole, and what was made after it goes.
    fn refused(&mut self, refused: Refused, cx: &mut Context<Self>) {
        self.hand.queue.clear();
        (self.hand.whole, self.stale) = (true, true);
        let words = match refused.code.as_str() {
            "design.stale" => "Not kept: the design changed just before. It is shown as it is now.".to_string(),
            _ => format!("Not kept: {}", refused.words()),
        };
        self.say(words, cx);
    }

    /// The engine told of a change of the design on the canvas. Says whether the page is to be
    /// read again for it: not for an edit made here, which the page shows already.
    pub(super) fn heard(&mut self, payload: &Value) -> bool {
        let holds = self.holds();
        let Some(shown) = self.shown.as_mut().filter(|shown| payload["id"].as_i64() == Some(shown.id) && payload["deleted_at"].is_null()) else { return true };
        // A new name comes with no new rev.
        if let Some(title) = payload["title"].as_str().filter(|title| *title != shown.title) {
            shown.title = title.to_string();
        }
        let rev = payload["rev"].as_i64().unwrap_or(i64::MAX);
        self.hand.seen = self.hand.seen.max(rev);
        !holds && rev > shown.rev
    }

    /// The arrows move what is picked, seen at once and sent as one edit when they rest.
    fn nudge(&mut self, dx: f64, dy: f64, cx: &mut Context<Self>) {
        let Some((scene, placed)) = self.page() else { return };
        let ids = self.picked().to_vec();
        let run = if let Some(Run::Moved(x, y)) = self.hand.run { (x + dx, y + dy) } else { (dx, dy) };
        let ops = edit::nudge(&scene, &placed, &ids, run.0, run.1);
        if ops.is_empty() {
            let laid = ids.iter().any(|id| is_laid(&scene, id));
            return self.say(if laid { "Its frame lays it out: drag it, or press [ and ], to change its place." } else { "It is locked." }, cx);
        }
        self.run(Run::Moved(run.0, run.1), ops, cx);
    }

    /// The page as `ops` leave it is shown, and `run`, which they are, is sent when the keys rest.
    pub(super) fn run(&mut self, run: Run, ops: Vec<NodeOp>, cx: &mut Context<Self>) {
        let (Some((scene, placed)), Some(fonts), Some(shown)) = (self.page(), self.fonts.clone(), &self.shown) else { return };
        let Some(next) = tried(&scene, ops) else { return };
        let there = place_again(&next, &shown.page, &*fonts, &scene, &placed);
        self.hand.preview = Some((Rc::new(next), Rc::new(there)));
        self.hand.run = Some(run);
        self.hand.pressed += 1;
        let nth = self.hand.pressed;
        cx.spawn(async move |this, cx| {
            cx.background_executor().timer(RUN).await;
            this.update(cx, |design, cx| {
                if design.hand.pressed == nth {
                    design.rest(cx);
                }
            }).ok();
        }).detach();
        cx.notify();
    }

    /// The keys rest: what the run of them came to is sent.
    pub(super) fn rest(&mut self, cx: &mut Context<Self>) {
        let Some(run) = self.hand.run.take() else { return };
        self.hand.preview = None;
        let Some((scene, placed)) = self.page() else { return };
        let ops = match run {
            Run::Moved(dx, dy) => edit::nudge(&scene, &placed, self.picked(), dx, dy),
            Run::Set(ops) => ops,
        };
        self.keep(ops, cx);
        cx.notify();
    }

    /// Something else is about to be done: what the keys moved and what is typed in the strip is
    /// kept first.
    pub(super) fn settle(&mut self, cx: &mut Context<Self>) {
        self.rest(cx);
        self.take_typed(cx);
    }

    /// Steps back or forward through the edits made here.
    fn step(&mut self, what: What, cx: &mut Context<Self>) {
        let waits = |job: &Job| matches!(job.what, What::Edit { .. });
        let any = match what {
            What::Undo => !self.hand.undo.is_empty() || self.hand.sending || self.hand.queue.iter().any(waits),
            _ => !self.hand.redo.is_empty() || self.hand.sending,
        };
        let (true, Some(shown)) = (any, &self.shown) else { return };
        self.hand.queue.push_back(Job { design: shown.id, page: shown.page.clone(), landed: self.hand.landed, what });
        self.pump(cx);
    }

    /// Does `act` to what is picked.
    pub(super) fn act(&mut self, act: Act, window: &mut Window, cx: &mut Context<Self>) {
        self.settle(cx);
        self.finish(true, window, cx);
        self.hand.said = None;
        let (true, Some((scene, placed))) = (self.editable(), self.page()) else { return };
        let ids = self.picked().to_vec();
        let page = self.shown.as_ref().map(|shown| shown.page.clone()).unwrap_or_default();
        // Pages are picked by nothing here, but a layer could have gone since it was.
        let ids = edit::outermost(&scene, &ids);
        match act {
            Act::Undo => self.step(What::Undo, cx),
            Act::Redo => self.step(What::Redo, cx),
            Act::Holder => match moves::holder(&scene, &ids) {
                Some(id) => self.go_to(id, cx),
                None => self.choose(Vec::new(), cx),
            },
            Act::Child => if let Some(id) = moves::first_child(&scene, &ids) {
                self.go_to(id, cx);
            },
            Act::Beside(by) => if let Some(id) = moves::sibling(&scene, &page, &ids, by) {
                self.go_to(id, cx);
            },
            Act::All => {
                let parent = ids.first().and_then(|id| scene.parent(id)).unwrap_or(&page);
                let open = scene.children(parent).iter().filter(|id| scene.node(id).is_some_and(|node| !node.is_hidden() && !node.is_locked()));
                self.choose(open.cloned().collect(), cx);
            }
            Act::Paste => self.paste(None, cx),
            _ if ids.is_empty() => {}
            Act::Copy => { self.copy(cx); }
            Act::Cut => {
                let ops = edit::delete(&scene, &placed, &ids);
                if ops.is_empty() {
                    return self.say("Unlock it to cut it.", cx);
                }
                if self.copy(cx) {
                    self.keep(ops, cx);
                }
            }
            Act::Align(how) => {
                if align::ways(&scene, &ids).is_empty() && ids.iter().any(|id| is_laid(&scene, id)) {
                    return self.say("Its frame lays it out: drag it, or press [ and ], to change its place.", cx);
                }
                self.keep(align::aligned(&scene, &placed, &ids, how), cx);
            }
            Act::CopyLook => self.copy_look(),
            Act::PasteLook => self.paste_look(&edit::unlocked(&scene, ids), cx),
            Act::Export(times) => self.export(times, cx),
            Act::Delete => {
                let ops = edit::delete(&scene, &placed, &ids);
                if ops.is_empty() {
                    return self.say("Unlock it to delete it.", cx);
                }
                self.keep(ops, cx);
            }
            Act::Duplicate => {
                let mut next = (*scene).clone();
                let (ops, roots) = edit::duplicate(&mut next, &placed, &ids, BESIDE);
                if self.keep(ops, cx) {
                    self.choose(roots, cx);
                }
            }
            Act::Group => {
                let mut next = (*scene).clone();
                match edit::group(&mut next, &placed, &ids, NodeKind::Group) {
                    Some((ops, id)) => if self.keep(ops, cx) {
                        self.choose(vec![id], cx);
                    },
                    None if ids.iter().any(|id| scene.parent(id) != scene.parent(&ids[0])) => self.say("Only layers in the same frame can be grouped.", cx),
                    None => self.say("Their frame lays them out, which a group cannot be part of.", cx),
                }
            }
            Act::Ungroup => {
                let ids = edit::unlocked(&scene, ids);
                let (ops, kids) = edit::ungroup_all(&scene, &placed, &ids);
                if ops.is_empty() {
                    return self.say("Nothing picked here holds layers to let out.", cx);
                }
                if self.keep(ops, cx) {
                    self.choose(kids, cx);
                }
            }
            Act::Stack(up, all) => {
                self.keep(edit::restack(&scene, &edit::unlocked(&scene, ids), up, all), cx);
            }
            Act::CopyText => {
                let words: Vec<&str> = ids.iter().filter_map(|id| scene.node(id)?.text.as_deref()).filter(|text| !text.is_empty()).collect();
                if !words.is_empty() {
                    cx.write_to_clipboard(gpui::ClipboardItem::new_string(words.join("\n")));
                }
            }
            Act::CopyId => cx.write_to_clipboard(gpui::ClipboardItem::new_string(ids.join(" "))),
            Act::Hide => self.flag("hidden", &ids, cx),
            Act::Lock => self.flag("locked", &ids, cx),
        }
    }

    /// Hides or locks layers, or takes it back when the first already is. One that is hidden is
    /// picked no longer: there is nothing to see round it.
    pub(super) fn flag(&mut self, flag: &str, ids: &[String], cx: &mut Context<Self>) {
        self.settle(cx);
        let Some((scene, _)) = self.page() else { return };
        let hides = flag == "hidden";
        let on = ids.first().and_then(|id| scene.node(id)).is_some_and(|node| if hides { !node.is_hidden() } else { !node.is_locked() });
        let ops = ids.iter().map(|id| NodeOp::Update { id: id.clone(), set: Map::from_iter([(flag.to_string(), if on { json!(true) } else { Value::Null })]) }).collect();
        if self.keep(ops, cx) && on && hides && let Some(shown) = self.shown.as_mut() {
            shown.selected.retain(|picked| !ids.iter().any(|id| id == picked || scene.is_inside(picked, id)));
        }
    }

    /// A key pressed on the canvas, when it edits the design. Says whether it was one.
    pub(super) fn pressed(&mut self, stroke: &Keystroke, window: &mut Window, cx: &mut Context<Self>) -> bool {
        let (ctrl, shift) = (stroke.modifiers.control, stroke.modifiers.shift);
        if stroke.key == "escape" && self.hand.drags() {
            self.call_off(cx);
            return true;
        }
        if !self.editable() || self.hand.drags() {
            return false;
        }
        if stroke.key == "escape" && self.hand.tool.is_some() {
            self.take_up(None, cx);
            return true;
        }
        let any = !self.picked().is_empty();
        if stroke.modifiers.alt {
            if let (true, "c" | "v") = (ctrl && !shift && any, stroke.key.as_str()) {
                self.act(if stroke.key == "c" { Act::CopyLook } else { Act::PasteLook }, window, cx);
                return true;
            }
            let how = WAYS.iter().find(|way| way.keys.strip_prefix("Alt ").is_some_and(|key| key.eq_ignore_ascii_case(&stroke.key)));
            let Some(how) = how.filter(|_| any && !ctrl && !shift) else { return false };
            self.act(Act::Align(how.how), window, cx);
            return true;
        }
        if !ctrl && !shift && let tool = Tool::of(&stroke.key) && (tool.is_some() || stroke.key == "v") {
            self.take_up(tool, cx);
            return true;
        }
        let act = match stroke.key.as_str() {
            "z" if ctrl => if shift { Act::Redo } else { Act::Undo },
            "y" if ctrl => Act::Redo,
            "a" if ctrl => Act::All,
            "d" if ctrl => Act::Duplicate,
            "c" if ctrl && !shift && any => Act::Copy,
            "x" if ctrl && any => Act::Cut,
            "v" if ctrl => Act::Paste,
            "g" if ctrl => if shift { Act::Ungroup } else { Act::Group },
            "delete" | "backspace" if any => Act::Delete,
            "]" | "}" if any => Act::Stack(true, shift),
            "[" | "{" if any => Act::Stack(false, shift),
            "enter" if any && shift => Act::Holder,
            "enter" if any => {
                if let [id] = self.picked() && self.writes_in(id) {
                    let id = id.clone();
                    self.write_in(&id, window, cx);
                    return true;
                }
                Act::Child
            }
            key @ ("left" | "right" | "up" | "down") if any && !self.turns_by_keys() => {
                let by = if shift { 10. } else { 1. };
                let (dx, dy) = match key { "left" => (-by, 0.), "right" => (by, 0.), "up" => (0., -by), _ => (0., by) };
                self.hand.said = None;
                self.nudge(dx, dy, cx);
                return true;
            }
            _ => return false,
        };
        self.act(act, window, cx);
        true
    }

    /// Whether the arrows turn what is picked: one 3D model, seen in depth.
    fn turns_by_keys(&self) -> bool {
        matches!(self.picked(), [id] if self.model(id).is_some_and(|model| matches!(self.solids.borrow().sight(id, model), relay_solid::Sight::Solid(_))))
    }

    /// The pointer moved over the canvas with no button held: what is under it is outlined, and a
    /// handle shows which way it pulls.
    pub(super) fn point_at(&mut self, at: Point<Pixels>, cx: &mut Context<Self>) {
        // A tool draws wherever it is pressed: nothing under it is taken hold of.
        if self.hand.tool.is_some() {
            return;
        }
        let over = if self.editable() { self.point(at).and_then(|(on, _)| self.handle(on)) } else { None };
        let under = if over.is_some() { None } else { self.under(at).and_then(|mut under| under.pop()) };
        let under = under.filter(|id| !self.picked().contains(id));
        if (&over, &under) != (&self.hand.over, &self.hand.hover) {
            (self.hand.over, self.hand.hover) = (over, under);
            cx.notify();
        }
    }

    /// A right press offers what can be done to the layer under it, or to what is picked when it is
    /// one of those; on the empty page, what can be done there.
    pub(super) fn offer(&mut self, at: Point<Pixels>, window: &mut Window, cx: &mut Context<Self>) {
        let place = self.point(at).map(|(_, place)| place);
        if let Some(id) = self.under(at).and_then(|mut under| under.pop()) {
            return self.offer_for(&id, at, place, window, cx);
        }
        self.finish(true, window, cx);
        if !self.editable() {
            return;
        }
        let me = cx.entity().downgrade();
        let menu = PopupMenu::build(window, cx, move |menu, _, _| menu.item(paste_here(&me, place)).item(item(&me, "Pick everything", "Ctrl A", true, Act::All)));
        self.open_menu(at, menu, window, cx);
    }

    /// What can be done to layer `id` and what else is picked, in a menu at a point of the window;
    /// `place` is that point of the page, where a paste asked for from it goes.
    pub(super) fn offer_for(&mut self, id: &str, at: Point<Pixels>, place: Option<(f64, f64)>, window: &mut Window, cx: &mut Context<Self>) {
        self.finish(true, window, cx);
        let Some((scene, _)) = self.page().filter(|_| self.editable()) else { return };
        // A press inside a picked group or artboard is on that; anything else is picked first.
        if !self.picked().iter().any(|picked| picked == id || scene.is_inside(id, picked)) {
            self.choose(vec![id.to_string()], cx);
        }
        let ids = self.picked().to_vec();
        let nodes: Vec<_> = ids.iter().filter_map(|id| scene.node(id)).collect();
        let Some(first) = nodes.first() else { return };
        let worded = nodes.iter().any(|node| node.text.as_deref().is_some_and(|text| !text.is_empty()));
        let holds = nodes.iter().any(|node| matches!(node.kind, NodeKind::Group | NodeKind::Frame));
        let free = nodes.iter().any(|node| !node.is_locked());
        let types = matches!(ids.as_slice(), [id] if self.writes_in(id));
        let (hidden, locked, one) = (first.is_hidden(), first.is_locked(), ids.len() == 1);
        let ways = align::ways(&scene, &ids);
        // The design's named styles, and the one that every layer picked has.
        let named: Vec<String> = scene.styles().styles.keys().cloned().collect();
        let style = first.style.clone().filter(|_| nodes.iter().all(|node| node.style == first.style));
        let look = Self::has_look();
        let me = cx.entity().downgrade();
        // As tall as the window lets it be: the kit's own menu begins to scroll at half of that.
        let room = (window.viewport_size().height - px(24.)).min(px(640.));
        let menu = PopupMenu::build(window, cx, move |menu, window, cx| {
            let mut menu = menu.max_h(room);
            // Each with its key, for the next time.
            let of = |label, key, on, act| item(&me, label, key, on, act);
            if types {
                let me = me.clone();
                menu = menu.item(labelled("Edit text", "Enter", true).on_click(move |_, window, cx| {
                    let _ = me.update(cx, |design, cx| if let [id] = design.picked() { let id = id.clone(); design.write_in(&id, window, cx) });
                }));
            }
            menu = menu.item(of("Cut", "Ctrl X", free, Act::Cut)).item(of("Copy", "Ctrl C", true, Act::Copy)).item(paste_here(&me, place)).item(of("Duplicate", "Ctrl D", true, Act::Duplicate));
            let mine = me.clone();
            menu = menu.submenu("Copy as", window, cx, move |menu, _, _| menu.item(item(&mine, "Text", "", worded, Act::CopyText)).item(item(&mine, if one { "Id" } else { "Ids" }, "", true, Act::CopyId))).separator()
                .item(of("Group", "Ctrl G", true, Act::Group));
            if holds && free {
                menu = menu.item(of("Ungroup", "Ctrl Shift G", true, Act::Ungroup));
            }
            if free {
                let mine = me.clone();
                menu = menu.submenu("Order", window, cx, move |menu, _, _| menu.item(item(&mine, "Bring forward", "]", true, Act::Stack(true, false)))
                    .item(item(&mine, "Send backward", "[", true, Act::Stack(false, false)))
                    .item(item(&mine, "Bring to front", "Shift ]", true, Act::Stack(true, true)))
                    .item(item(&mine, "Send to back", "Shift [", true, Act::Stack(false, true))));
            }
            if !ways.is_empty() {
                let mine = me.clone();
                menu = menu.submenu(if one { "Align in its frame" } else { "Align" }, window, cx, move |menu, _, _| ways.iter().fold(menu, |menu, way| menu.item(item(&mine, way.name, way.keys, true, Act::Align(way.how)))));
            }
            menu = menu.separator().item(of("Copy look", "Ctrl Alt C", true, Act::CopyLook));
            if free && look {
                menu = menu.item(of("Paste look", "Ctrl Alt V", true, Act::PasteLook));
            }
            if free && !named.is_empty() {
                let mine = me.clone();
                menu = menu.submenu("Style", window, cx, move |menu, _, _| {
                    let give = |name: Option<String>| { let me = mine.clone(); move |_: &gpui::ClickEvent, _: &mut Window, cx: &mut App| { let _ = me.update(cx, |design, cx| design.set_style(name.as_deref(), cx)); } };
                    let menu = named.iter().fold(menu.max_h(px(320.)).scrollable(true), |menu, name| menu.item(PopupMenuItem::new(name.clone()).checked(style.as_ref() == Some(name)).on_click(give(Some(name.clone())))));
                    if style.is_some() { menu.separator().item(PopupMenuItem::new("Let go of its style").on_click(give(None))) } else { menu }
                });
            }
            let mine = me.clone();
            menu = menu.submenu("Export", window, cx, move |menu, _, _| menu.item(item(&mine, "PNG", "", true, Act::Export(1))).item(item(&mine, "PNG, twice the size", "", true, Act::Export(2)))
                .item(item(&mine, "PNG, three times", "", true, Act::Export(3))).separator().item(item(&mine, "Copy as a picture", "", true, Act::Export(0))));
            let mine = me.clone();
            menu.submenu("Pick", window, cx, move |menu, _, _| menu.item(item(&mine, "What holds it", "Shift Enter", true, Act::Holder)).item(item(&mine, "What is in it", "Enter", holds, Act::Child))
                .item(item(&mine, "Everything beside it", "Ctrl A", true, Act::All))).separator()
                .item(of(if hidden { "Show" } else { "Hide" }, "", true, Act::Hide))
                .item(of(if locked { "Unlock" } else { "Lock" }, "", true, Act::Lock))
                .item(of("Delete", "Del", free, Act::Delete))
        });
        self.open_menu(at, menu, window, cx);
    }

    /// Shows a menu of the kit's at a point of the window, the keyboard on it until it closes.
    pub(super) fn open_menu(&mut self, at: Point<Pixels>, menu: Entity<PopupMenu>, window: &mut Window, cx: &mut Context<Self>) {
        let closed = cx.subscribe_in(&menu, window, |design: &mut Design, _, _: &DismissEvent, window, cx| {
            design.hand.menu = None;
            // The keys are the canvas's again, unless the choice gave them to a field.
            if design.hand.typing.is_none() {
                design.focus.focus(window, cx);
            }
            cx.notify();
        });
        menu.focus_handle(cx).focus(window, cx);
        self.hand.menu = Some((at, menu, closed));
        cx.notify();
    }

    /// The panel closed or the window went: what was made and not sent yet is sent all the same,
    /// from a thread of its own, as nothing here waits for the answers.
    pub(super) fn send_rest(&mut self) {
        let mut rest: Vec<(i64, Vec<NodeOp>, Vec<Expect>)> = std::mem::take(&mut self.hand.queue).into_iter()
            .filter_map(|job| match job.what { What::Edit { ops, expect, .. } => Some((job.design, ops, expect)), _ => None }).collect();
        if let (true, Some((scene, placed)), Some(shown)) = (self.editable(), self.page(), &self.shown) {
            let run = match self.hand.run.take() {
                Some(Run::Moved(dx, dy)) => edit::nudge(&scene, &placed, &shown.selected, dx, dy),
                Some(Run::Set(ops)) => ops,
                None => Vec::new(),
            };
            let typed = self.hand.typing.take().map(|typing| typing.edits(&scene, &placed)).unwrap_or_default();
            for mut ops in [run, typed].into_iter().filter(|ops| !ops.is_empty()) {
                scene.fit(&mut ops);
                let expect = edit::expect_for(&scene, &ops);
                rest.push((shown.id, ops, expect));
            }
        }
        if !rest.is_empty() {
            let link = self.link.clone();
            std::thread::spawn(move || for (id, ops, expect) in rest {
                let _ = link.call("design.apply", sent(id, &ops, Some(&expect), false));
            });
        }
    }
}

/// A `design.apply` call: an undo is replayed (`lenient`), an edit is not.
fn sent(id: i64, ops: &[NodeOp], expect: Option<&[Expect]>, lenient: bool) -> Value {
    let mut payload = json!({"design_id": id, "ops": ops, "reply": "full"});
    if let Some(expect) = expect.filter(|expect| !expect.is_empty()) {
        payload["expect"] = json!(expect);
    }
    if lenient {
        payload["lenient"] = json!(true);
    }
    payload
}

/// A row of a menu that does `act` to what is picked.
fn item(me: &WeakEntity<Design>, label: &'static str, key: &'static str, on: bool, act: Act) -> PopupMenuItem {
    let me = me.clone();
    labelled(label, key, on).on_click(move |_, window, cx| { let _ = me.update(cx, |design, cx| design.act(act, window, cx)); })
}

/// Pastes where the menu was opened, or where pastes go when it was not on the page.
fn paste_here(me: &WeakEntity<Design>, place: Option<(f64, f64)>) -> PopupMenuItem {
    let me = me.clone();
    labelled("Paste", "Ctrl V", true).on_click(move |_, _, cx| { let _ = me.update(cx, |design, cx| design.paste(place, cx)); })
}

/// A row of a menu: what it does, and the key that does it too.
fn labelled(label: &'static str, key: &'static str, on: bool) -> PopupMenuItem {
    PopupMenuItem::element(move |_: &mut Window, _: &mut App| {
        div().w_full().min_w(px(190.)).flex().items_center().justify_between().gap(px(24.)).when(!on, |row| row.text_color(rgb(INK3)).opacity(0.6))
            .child(label).child(div().text_size(px(11.5)).text_color(rgb(INK3)).child(SharedString::from(key)))
    }).disabled(!on)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn an_edit_says_what_it_expects_and_an_undo_skips_what_changed_since() {
        let scene = Scene::new(serde_json::from_value(json!([
            {"id": "page-1", "kind": "page"},
            {"id": "card", "kind": "rect", "parent": "page-1", "x": 10, "w": 80, "h": 40},
        ])).unwrap());
        let ops = vec![NodeOp::Update { id: "card".into(), set: Map::from_iter([("x".to_string(), json!(24))]) }];
        let edit = sent(7, &ops, Some(&edit::expect_for(&scene, &ops)), false);
        assert_eq!((edit["design_id"].as_i64(), edit["reply"].as_str(), edit["ops"].as_array().map(Vec::len)), (Some(7), Some("full"), Some(1)));
        assert!(edit["expect"].as_array().is_some_and(|expect| expect.len() == 1) && edit.get("lenient").is_none());
        let undo = sent(7, &ops, None, true);
        assert!(undo.get("expect").is_none() && undo["lenient"] == json!(true));
        // A list the page would refuse is not shown.
        assert!(tried(&scene, ops).is_some() && tried(&scene, vec![NodeOp::Delete { id: "gone".into() }]).is_none());
    }
}

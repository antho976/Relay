//! A page's motion, played on the canvas. The page is drawn as its keys pose it at each moment
//! (`relay_client::design::motion`), a thirtieth of a second at a time, each waited for by a timer
//! that only a frame of it being drawn sets: held, over, out of view or hidden it costs nothing.
//! A page all of whose motion plays once stops by itself; Esc or a press on the page stops any.
//! While it plays the page is not edited: what is drawn is not where its layers are.
use super::{Design, Drawn};
use crate::terminal::corner;
use crate::theme::*;
use gpui::{Context, Div, Window, prelude::*, rgb};
use relay_client::design::Scene;
use relay_client::design::motion::{Clocks, posed_picture};
use std::rc::Rc;
use std::time::{Duration, Instant};

const STEP: Duration = Duration::from_millis(33);

/// How long the last moment of motion that plays once stands before the page is at rest again.
const STANDS: f64 = 600.;

#[derive(Default)]
pub(super) struct Motion {
    /// The page they were read from, and what moves on it.
    of: Option<(Rc<Scene>, Rc<Clocks>)>,
    since: Option<Instant>,
    waits: bool,
}

impl Motion {
    pub(super) fn plays(&self) -> bool {
        self.since.is_some()
    }

    pub(super) fn stop(&mut self) -> bool {
        self.since.take().is_some()
    }

    /// What moves on the page, read again only when the page is another.
    fn clocks(&mut self, scene: &Rc<Scene>, page: &str) -> Rc<Clocks> {
        match &self.of {
            Some((of, clocks)) if Rc::ptr_eq(of, scene) => clocks.clone(),
            _ => {
                let clocks = Rc::new(Clocks::new(scene, page));
                self.of = Some((scene.clone(), clocks.clone()));
                clocks
            }
        }
    }
}

/// Whether motion of this span has said all it has to `ms` after it began.
fn over((span, looped): (f64, bool), ms: f64) -> bool {
    !looped && ms > span + STANDS
}

impl Design {
    /// Whether something on the page moves, so that there is something to play.
    pub(super) fn moves(&mut self) -> bool {
        let Some(shown) = self.shown.as_ref().filter(|_| self.draft.is_none()) else { return false };
        !self.hand.motion.clocks(&shown.scene, &shown.page).is_empty()
    }

    /// The page as it stands at this moment of the motion that plays; `None` when none does.
    pub(super) fn posed(&mut self, (scene, placed): &Drawn, cx: &mut Context<Self>) -> Option<Drawn> {
        let since = self.hand.motion.since?;
        let page = self.shown.as_ref()?.page.clone();
        let clocks = self.hand.motion.clocks(scene, &page);
        let ms = since.elapsed().as_secs_f64() * 1000.;
        if clocks.is_empty() || over(clocks.span(), ms) {
            self.hand.motion.stop();
            return None;
        }
        if !std::mem::replace(&mut self.hand.motion.waits, true) {
            cx.spawn(async move |this, cx| {
                cx.background_executor().timer(STEP).await;
                this.update(cx, |design, cx| {
                    design.hand.motion.waits = false;
                    if design.hand.motion.plays() {
                        cx.notify();
                    }
                }).ok();
            }).detach();
        }
        let (scene, placed) = super::timed("pose", || posed_picture(scene, placed, &clocks, ms));
        Some((Rc::new(scene), Rc::new(placed)))
    }

    /// Plays the page's motion from its beginning, or puts the page back at rest.
    pub(super) fn play_page(&mut self, window: &mut Window, cx: &mut Context<Self>) {
        // Space is the canvas's to hear, wherever the keyboard was.
        self.focus.focus(window, cx);
        if !self.hand.motion.stop() && self.moves() {
            self.settle(cx);
            self.hand.hover = None;
            self.hand.motion.since = Some(Instant::now());
        }
        cx.notify();
    }

    /// The key that plays it, on a page where something moves.
    pub(super) fn play_key(&mut self, cx: &mut Context<Self>) -> Option<gpui::Stateful<Div>> {
        let plays = self.hand.motion.plays();
        self.moves().then(|| corner("motion", if plays { "stop" } else { "play" }, if plays { "Stop (Space)" } else { "Play the page's motion (Space)" })
            .when(plays, |key| key.bg(rgb(SELECTED))).on_click(cx.listener(|design, _, window, cx| design.play_page(window, cx))))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    #[test]
    fn a_page_is_read_for_motion_once_and_what_plays_once_ends() {
        let scene = Rc::new(Scene::new(serde_json::from_value(json!([
            {"id": "page-1", "kind": "page", "timeline": {"loop": false}},
            {"id": "dot", "kind": "rect", "parent": "page-1", "w": 10, "h": 10, "motion": {"keys": [{"at_ms": 0, "dx": 0}, {"at_ms": 500, "dx": 40}]}},
        ])).unwrap()));
        let mut motion = Motion::default();
        let clocks = motion.clocks(&scene, "page-1");
        assert!(Rc::ptr_eq(&clocks, &motion.clocks(&scene, "page-1")) && !clocks.is_empty());
        assert!(!over(clocks.span(), 900.) && over(clocks.span(), 1200.) && !over((500., true), 9000.));
        assert!(!motion.plays() && !motion.stop());
    }
}

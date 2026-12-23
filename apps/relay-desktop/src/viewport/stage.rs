//! Where the Viewport's pictures are made: a thread of its own that draws what it was last asked
//! for with `relay_solid::studio`. While the model moves it draws each want as fast as it can, in
//! fewer pixels when they cannot be made in time, and a want that came while it drew replaces the
//! one before it. At rest it draws the same view over itself until it is as good as it gets, says
//! so a few times on the way, and then waits: nothing is done until something else is asked. The
//! thread ends when its `Stage` is dropped.
use gpui::RenderImage;
use relay_solid::studio::{ENOUGH, Model, Seen, Studio, View};
use std::sync::{Arc, Condvar, Mutex, MutexGuard};
use std::time::Instant;

/// After how many rounds at rest a picture is shown.
const SHOWN: [u32; 3] = [4, 11, ENOUGH];
/// What a moving picture may take, in milliseconds, before the next has fewer pixels; and what
/// it must be expected to take before the next has more.
const SLOW: f32 = 15.;
const QUICK: f32 = 10.5;
/// How many of a picture's pixels are made each way while it moves.
const SCALES: [f32; 5] = [1., 0.8, 0.64, 0.5, 0.38];
/// The most pixels a picture has.
const MOST: f32 = 6e6;

/// One model, seen one way.
#[derive(Clone)]
pub struct Side {
    pub model: Arc<Model>,
    pub view: View,
}

/// What is asked for: a picture `wide` by `high` pixels of the screen.
#[derive(Clone)]
pub struct Want {
    pub now: Side,
    /// What it was before, when the two are held against each other.
    pub before: Option<Side>,
    /// Where the line between the two is, a share of the width: before is left of it.
    pub line: f32,
    pub wide: u32,
    pub high: u32,
    /// It will be asked for otherwise in the next frame: fast rather than fine.
    pub moves: bool,
}

/// A model by which one it is, not by what it holds.
fn same(a: &Side, b: &Side) -> bool {
    Arc::ptr_eq(&a.model, &b.model) && a.view == b.view
}

impl PartialEq for Want {
    fn eq(&self, other: &Want) -> bool {
        same(&self.now, &other.now) && (self.wide, self.high, self.moves) == (other.wide, other.high, other.moves)
            && match (&self.before, &other.before) { (None, None) => true, (Some(a), Some(b)) => same(a, b) && (!self.moves || self.line == other.line), _ => false }
    }
}

/// A place the view follows, as a share of the picture's width and height, and whether nothing
/// stands in front of it.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Pinned {
    pub x: f32,
    pub y: f32,
    pub seen: bool,
}

/// A picture made.
#[derive(Clone)]
pub struct Shot {
    pub now: Arc<RenderImage>,
    pub before: Option<Arc<RenderImage>>,
    pub pins: Vec<Option<Pinned>>,
}

#[derive(Default)]
struct Slot {
    want: Option<Want>,
    shot: Option<Shot>,
    /// A picture was told of and not yet taken.
    told: bool,
    /// The last thing wanted could not be drawn.
    broke: bool,
    over: bool,
}

#[derive(Default)]
struct Shared {
    slot: Mutex<Slot>,
    asked: Condvar,
}

impl Shared {
    fn hold(&self) -> MutexGuard<'_, Slot> {
        self.slot.lock().unwrap_or_else(|poisoned| poisoned.into_inner())
    }
}

/// The thread, from the window's side.
pub struct Stage {
    shared: Arc<Shared>,
    last: Option<Want>,
}

impl Stage {
    /// Starts the thread. `made` hears, on that thread, that there is a picture to [`take`](Stage::take).
    pub fn new(made: impl Fn() + Send + 'static) -> Stage {
        let shared = Arc::new(Shared::default());
        let own = shared.clone();
        let started = std::thread::Builder::new().name("viewport".into()).spawn(move || work(&own, &made));
        if let Err(why) = started {
            eprintln!("the Viewport has no thread to draw on: {why}");
        }
        Stage { shared, last: None }
    }

    /// Asks for a picture, unless it is the one last asked for.
    pub fn ask(&mut self, want: Want) {
        if self.last.as_ref() == Some(&want) {
            return;
        }
        self.last = Some(want.clone());
        self.shared.hold().want = Some(want);
        self.shared.asked.notify_one();
    }

    /// The newest picture, once.
    pub fn take(&self) -> Option<Shot> {
        let mut slot = self.shared.hold();
        slot.told = false;
        slot.shot.take()
    }

    /// Whether something could not be drawn since this was last asked.
    pub fn broke(&self) -> bool {
        std::mem::take(&mut self.shared.hold().broke)
    }
}

impl Drop for Stage {
    fn drop(&mut self) {
        let mut slot = self.shared.hold();
        (slot.over, slot.want, slot.shot) = (true, None, None);
        drop(slot);
        self.shared.asked.notify_one();
    }
}

/// How many pixels a moving picture has, from what the last ones took.
#[derive(Default)]
struct Pace {
    at: usize,
    /// What a picture takes at each scale, as far as was found; forgotten after a while.
    known: [Option<f32>; SCALES.len()],
    /// How many were made since the scale changed, and since anything was forgotten.
    since: u32,
    held: u32,
}

impl Pace {
    fn scale(&self) -> f32 {
        SCALES[self.at]
    }

    fn took(&mut self, ms: f32) {
        let held = self.known[self.at].map_or(ms, |held| held * 0.7 + ms * 0.3);
        self.known[self.at] = Some(held);
        (self.since, self.held) = (self.since + 1, self.held + 1);
        // One slow picture is not yet a slow model; one that takes far too long is.
        if self.since < 4 && ms < SLOW * 2. {
            return;
        }
        let was = self.at;
        // Fewer pixels are worth having only where they make it faster: some of the work is the
        // same for any number of them, and with a busy machine most of the wait is.
        let helps = |less: Option<f32>, more: f32| less.is_none_or(|less| less < more * 0.85);
        if self.at > 0 && (self.known[self.at - 1].is_some_and(|more| !helps(Some(held), more)) || held * (SCALES[self.at - 1] / SCALES[self.at]).powi(2) < QUICK) {
            self.at -= 1;
        } else if held > SLOW && self.at + 1 < SCALES.len() && helps(self.known[self.at + 1], held) {
            self.at += 1;
        }
        if self.at != was {
            self.since = 0;
        }
        if self.held > 600 {
            (self.known, self.held) = (Default::default(), 0);
        }
    }
}

fn image(seen: Seen) -> Option<(Arc<RenderImage>, Vec<Option<Pinned>>)> {
    let (wide, high) = (seen.width as f32, seen.height as f32);
    let pins = seen.pins.iter().map(|pin| pin.map(|pin| Pinned { x: pin.x / wide, y: pin.y / high, seen: pin.seen })).collect();
    let pixels = image::RgbaImage::from_raw(seen.width, seen.height, seen.pixels)?;
    Some((Arc::new(RenderImage::new(vec![image::Frame::new(pixels)])), pins))
}

/// A want's two sides with the columns each is seen in, while it moves: what the other covers is
/// not drawn.
fn sides(want: &Want) -> (Side, Option<Side>) {
    let (mut now, mut before) = (want.now.clone(), want.before.clone());
    if let Some(before) = before.as_mut().filter(|_| want.moves) {
        (now.view.across, before.view.across) = ([want.line.clamp(0., 1.), 1.], [0., want.line.clamp(0., 1.)]);
    }
    (now, before)
}

fn fitting(want: &Want, scale: f32) -> (u32, u32) {
    let (wide, high) = (want.wide.max(1) as f32, want.high.max(1) as f32);
    let scale = scale.min((MOST / (wide * high)).sqrt());
    (((wide * scale) as u32).max(1), ((high * scale) as u32).max(1))
}

/// Draws wants until there is nobody to draw for.
fn work(shared: &Shared, made: &dyn Fn()) {
    let (mut now, mut before) = (Studio::new(), Studio::new());
    let mut pace = Pace::default();
    let show = |shot: Option<Shot>| {
        let Some(shot) = shot else { return };
        let mut slot = shared.hold();
        slot.shot = Some(shot);
        if !std::mem::replace(&mut slot.told, true) {
            drop(slot);
            made();
        }
    };
    loop {
        let want = {
            let mut slot = shared.hold();
            loop {
                if slot.over {
                    return;
                }
                match slot.want.take() {
                    Some(want) => break want,
                    None => slot = shared.asked.wait(slot).unwrap_or_else(|poisoned| poisoned.into_inner()),
                }
            }
        };
        let drawn = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| draw(shared, &want, (&mut now, &mut before), &mut pace, &show)));
        if drawn.is_err() {
            // One model that cannot be drawn is not the end of the others.
            (now, before) = (Studio::new(), Studio::new());
            shared.hold().broke = true;
            made();
        }
    }
}

/// Draws one want: once while it moves, at rest until it is fine or something else is wanted.
fn draw(shared: &Shared, want: &Want, (now, before): (&mut Studio, &mut Studio), pace: &mut Pace, show: &dyn Fn(Option<Shot>)) {
    let (one, other) = sides(want);
    if other.is_none() {
        // What it was before is no longer looked at.
        *before = Studio::new();
    }
    if want.moves {
        let (wide, high) = fitting(want, pace.scale());
        let began = Instant::now();
        let shot = image(now.quick(&one.model, &one.view, wide, high)).and_then(|(picture, pins)| {
            let before = match &other {
                Some(other) => Some(image(before.quick(&other.model, &other.view, wide, high))?.0),
                None => None,
            };
            Some(Shot { now: picture, before, pins })
        });
        let ms = began.elapsed().as_secs_f32() * 1e3;
        pace.took(ms);
        crate::times::say(|| format!(r#"{{"viewport":"moves","ms":{ms:.1},"wide":{wide},"high":{high}}}"#));
        show(shot);
        return;
    }
    let (wide, high) = fitting(want, 1.);
    let began = Instant::now();
    loop {
        // The two are not as far as each other when only one of them changed.
        let rounds = now.refine(&one.model, &one.view, wide, high)
            .min(other.as_ref().map_or(ENOUGH, |other| before.refine(&other.model, &other.view, wide, high)));
        if SHOWN.contains(&rounds) {
            show(now.picture(&one.model).and_then(image).and_then(|(picture, pins)| {
                let before = match &other {
                    Some(other) => Some(image(before.picture(&other.model)?)?.0),
                    None => None,
                };
                Some(Shot { now: picture, before, pins })
            }));
            // There is something to look at: what turning it needs is made now, not at the
            // first pull.
            now.ready(&one.model, &one.view);
            if let Some(other) = &other {
                before.ready(&other.model, &other.view);
            }
        }
        if rounds >= ENOUGH {
            crate::times::say(|| format!(r#"{{"viewport":"still","ms":{:.0},"wide":{wide},"high":{high}}}"#, began.elapsed().as_secs_f32() * 1e3));
            break;
        }
        let slot = shared.hold();
        if slot.over || slot.want.is_some() {
            break;
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use relay_solid::studio::Eye;
    use std::sync::mpsc::{Receiver, channel};
    use std::time::Duration;

    fn lid() -> Side {
        let model = Arc::new(Model::read(include_bytes!("../../../../crates/relay-solid/tests/lid.glb"), &|_| None).unwrap());
        let mut view = View::new(Eye { turn: 28., tilt: 12., far: 1., at: [0.; 3], flat: false });
        view.eye = Studio::new().fit(&model, &view, 160, 120);
        view.pins = vec![model.spot_of(0).unwrap()];
        Side { model, view }
    }

    fn stage() -> (Stage, Receiver<()>) {
        let (made, told) = channel();
        (Stage::new(move || made.send(()).unwrap_or_default()), told)
    }

    fn want(now: Side, moves: bool) -> Want {
        Want { now, before: None, line: 0.5, wide: 160, high: 120, moves }
    }

    const LONG: Duration = Duration::from_secs(60);

    /// Every picture until none comes for a while, the last of them.
    fn rests(stage: &Stage, told: &Receiver<()>) -> (usize, Shot) {
        let (mut many, mut last) = (0, None);
        let mut wait = LONG;
        while told.recv_timeout(wait).is_ok() {
            last = stage.take().or(last);
            (many, wait) = (many + 1, Duration::from_millis(1500));
        }
        (many, last.expect("a picture"))
    }

    #[test]
    fn a_view_at_rest_is_drawn_until_it_is_fine_and_then_nothing_is_done() {
        let (mut stage, told) = stage();
        let side = lid();
        stage.ask(want(side.clone(), false));
        let (many, shot) = rests(&stage, &told);
        assert!((1..=SHOWN.len()).contains(&many), "{many} pictures");
        assert_eq!((shot.now.size(0).width.0, shot.now.size(0).height.0), (160, 120));
        let pixels = shot.now.as_bytes(0).unwrap();
        let light = |x: usize, y: usize| { let at = (y * 160 + x) * 4; u32::from(pixels[at]) + u32::from(pixels[at + 1]) + u32::from(pixels[at + 2]) };
        assert!(light(80, 60) > light(2, 2) * 2, "the model stands out from what is behind it");
        let pin = shot.pins[0].expect("in view");
        assert!((0. ..=1.).contains(&pin.x) && (0. ..=1.).contains(&pin.y));
        // The same asked for again is nothing to do.
        stage.ask(want(side.clone(), false));
        assert!(told.recv_timeout(Duration::from_millis(300)).is_err());
        // Turned, it is drawn again.
        let mut turned = side;
        turned.view.eye.turn += 90.;
        stage.ask(want(turned, true));
        told.recv_timeout(LONG).unwrap();
        assert_ne!(stage.take().unwrap().now.as_bytes(0), shot.now.as_bytes(0));
    }

    #[test]
    fn before_and_now_are_drawn_either_side_of_their_line() {
        let (mut stage, told) = stage();
        let (now, before) = (lid(), lid());
        let mut moving = Want { before: Some(before.clone()), line: 0.25, ..want(now, true) };
        stage.ask(moving.clone());
        told.recv_timeout(LONG).unwrap();
        assert!(stage.take().unwrap().before.is_some());
        let (one, other) = sides(&moving);
        assert_eq!((one.view.across, other.unwrap().view.across), ([0.25, 1.], [0., 0.25]));
        // At rest both are whole: the line then moves with nothing drawn.
        moving.moves = false;
        assert_eq!(sides(&moving).0.view.across, [0., 1.]);
        assert!(Want { line: 0.8, ..moving.clone() } == moving);
        assert!(Want { line: 0.8, moves: true, ..moving.clone() } != Want { moves: true, ..moving });
    }

    /// It joined a picture that was already fine.
    #[test]
    fn what_it_was_before_is_drawn_as_fine_as_what_it_is() {
        let (mut stage, told) = stage();
        stage.ask(want(lid(), false));
        rests(&stage, &told);
        stage.ask(Want { before: Some(lid()), ..want(lid(), false) });
        let shot = rests(&stage, &told).1;
        let (now, before) = (shot.now.as_bytes(0).unwrap(), shot.before.as_ref().unwrap().as_bytes(0).unwrap());
        assert!(now.iter().zip(before).all(|(a, b)| a.abs_diff(*b) <= 1));
    }

    /// Dropped, it ends, with whatever was asked of it left undone.
    #[test]
    fn a_dropped_stage_ends_its_thread() {
        let (mut stage, told) = stage();
        stage.ask(want(lid(), false));
        drop(stage);
        while told.recv_timeout(LONG).is_ok() {}
        // Not a silence: whoever told of pictures is gone.
        assert_eq!(told.try_recv(), Err(std::sync::mpsc::TryRecvError::Disconnected));
    }

    #[test]
    fn a_picture_that_takes_too_long_has_fewer_pixels_the_next_time() {
        // What each scale takes, on three machines: one that is fast enough, one that is not, and
        // one where the pixels are not what takes the time.
        let after = |takes: fn(f32) -> f32| {
            let mut pace = Pace::default();
            let mut seen = [0; SCALES.len()];
            for _ in 0..400 {
                pace.took(takes(pace.scale()));
                seen[pace.at] += 1;
            }
            seen
        };
        assert_eq!(after(|_| 9.)[0], 400);
        assert!(after(|scale| 2. + scale * scale * 26.)[2] > 350, "as many as are made in time");
        assert!(after(|scale| 17. + scale)[0] > 380, "all of them, when fewer would be no faster");
        assert!(after(|scale| 200. * scale * scale)[4] > 390);
        // Fast again, it has all of them again.
        let mut pace = Pace::default();
        (0..40).for_each(|_| pace.took(40. * pace.scale()));
        assert!(pace.at > 1);
        (0..80).for_each(|_| pace.took(4.));
        assert_eq!(pace.at, 0);
    }

    #[test]
    fn no_picture_is_larger_than_can_be_made() {
        let side = lid();
        let large = Want { wide: 8000, high: 4000, ..want(side, false) };
        let (wide, high) = fitting(&large, 1.);
        assert!(wide as f32 * high as f32 <= MOST && (wide as f32 / high as f32 - 2.).abs() < 0.01);
        assert_eq!(fitting(&Want { wide: 0, high: 0, ..large }, 0.5), (1, 1));
    }
}

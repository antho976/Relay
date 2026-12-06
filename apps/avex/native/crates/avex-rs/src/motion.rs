//! Motion: values that ease from frame to frame, for screens that are drawn anew every frame.
//!
//! A screen asks by name, each frame it draws the thing: "how far in is this sheet"
//! ([`Motion::appear`]), "where is this underline on its way to that tab" ([`Motion::follow`]),
//! "how pressed is this key" ([`Motion::spring`]), "is the set just logged still landing"
//! ([`Motion::pulse`] after a [`Motion::kick`]). A name not asked for in a frame is forgotten, so
//! whatever it stood for plays again the next time it shows. While anything is still moving,
//! [`Motion::end`] says so and the app draws the next frame; at rest nothing asks for one, so a
//! still screen costs nothing (the owner's rule: working screens never idle).
//!
//! The values are the Kotlin app's (`ForgeMotion`): 150 ms for a press or a small fade, 240 for
//! what enters, 320 for a page; what enters decelerates into place; a set logged and a record
//! land with a small bounce, everything else without one.
//!
//! **Off** ([`Motion::begin`] with `on` false) every answer is its end state: with the phone's
//! "Remove animations" (the animator scale at 0), and under a pinned clock, so shots and tests
//! draw a page at rest.

use std::collections::HashMap;
use std::hash::{Hash, Hasher};

/// A press, a small fade (Kotlin `DurationFast`).
pub const FAST: u32 = 150;
/// What enters or leaves: a sheet, a tab's content, a row (Kotlin `DurationStandard`).
pub const STANDARD: u32 = 240;
/// A page opening over another (Kotlin `DurationEmphasized`).
pub const PAGE: u32 = 320;
/// How far a page or a row rises as it comes in (units).
pub const RISE: f32 = 10.0;
/// A key under a finger (Kotlin's press bounce).
pub const PRESS: f32 = 0.97;

/// Decelerate into place: most of the way at once, a gentle landing (`--ease-out`,
/// cubic-bezier(0.23, 1, 0.32, 1), which is close to a quintic ease-out).
pub fn ease_out(t: f32) -> f32 {
    let t = t.clamp(0.0, 1.0);
    1.0 - (1.0 - t).powi(5)
}

/// For something already on screen moving from one place to another: slow, fast, slow.
pub fn ease_in_out(t: f32) -> f32 {
    let t = t.clamp(0.0, 1.0);
    if t < 0.5 { 4.0 * t * t * t } else { 1.0 - (-2.0 * t + 2.0).powi(3) / 2.0 }
}

/// Past its target and back: the landing of something that arrives with weight (a record's row,
/// the rest timer's bubble), about a tenth over.
pub fn back_out(t: f32) -> f32 {
    let t = t.clamp(0.0, 1.0) - 1.0;
    const C: f32 = 1.70158;
    1.0 + (C + 1.0) * t * t * t + C * t * t
}

/// A name for a moving thing: a word and whatever tells two of them apart.
pub fn id(what: &str, which: impl Hash) -> u64 {
    let mut h = std::collections::hash_map::DefaultHasher::new();
    what.hash(&mut h);
    which.hash(&mut h);
    h.finish()
}

#[derive(Clone, Copy)]
struct Val {
    v: f32,
    vel: f32,
    /// The frame it was last asked for.
    seen: u64,
}

#[derive(Default)]
pub struct Motion {
    on: bool,
    now: u64,
    dt: f32,
    frame: u64,
    /// When each thing first showed (ns), and the frame it was last asked for.
    born: HashMap<u64, (u64, u64)>,
    vals: HashMap<u64, Val>,
    /// One-shot moments: when each was kicked (ns).
    kicks: HashMap<u64, u64>,
    busy: bool,
    /// The page on screen, as the app counts them: part of the name of what is named by its
    /// place (a switch, something that opens in place), so two pages' never share one.
    pub scope: u64,
}

/// A pulse is forgotten after this long, asked for or not.
const PULSE_MAX_NS: u64 = 5_000_000_000;

impl Motion {
    /// A frame begins at `now` (ns). `on` false makes every answer its end state.
    pub fn begin(&mut self, now: u64, on: bool) {
        self.dt = (now.saturating_sub(self.now) as f32 / 1e9).clamp(0.0, 0.05);
        self.now = now;
        self.frame += 1;
        self.busy = false;
        if self.on && !on {
            self.born.clear();
            self.vals.clear();
            self.kicks.clear();
        }
        self.on = on;
    }

    pub fn on(&self) -> bool {
        self.on
    }

    /// How far in the thing named `id` is, 0 to 1 over `ms`, decelerating: 0 on the first frame
    /// it is asked for, 1 once it has been showing for `ms` (and always 1 with motion off).
    pub fn appear(&mut self, id: u64, ms: u32) -> f32 {
        self.appear_after(id, 0, ms)
    }

    /// [`Self::appear`], starting `delay` ms after the thing first showed (a staggered row).
    pub fn appear_after(&mut self, id: u64, delay: u32, ms: u32) -> f32 {
        ease_out(self.since_after(id, delay, ms))
    }

    /// How long the thing named `id` has been showing, 0 to 1 over `ms` and linear, for a caller
    /// with its own curve ([`back_out`]).
    pub fn since(&mut self, id: u64, ms: u32) -> f32 {
        self.since_after(id, 0, ms)
    }

    fn since_after(&mut self, id: u64, delay: u32, ms: u32) -> f32 {
        if !self.on {
            return 1.0;
        }
        let (now, frame) = (self.now, self.frame);
        let e = self.born.entry(id).or_insert((now, frame));
        // Asked for again after frames without it: it shows anew.
        if e.1 + 1 < frame {
            e.0 = now;
        }
        e.1 = frame;
        let t = (now.saturating_sub(e.0) as f32 / 1e6 - delay as f32) / ms.max(1) as f32;
        if t < 1.0 {
            self.busy = true;
        }
        t.clamp(0.0, 1.0)
    }

    /// The value named `id` on its way to `target`, with no overshoot; `response` is about how
    /// long it takes (seconds). Its first frame is at the target: nothing moves in on arrival.
    pub fn follow(&mut self, id: u64, target: f32, response: f32) -> f32 {
        self.spring(id, target, 1.0, response)
    }

    /// The value named `id` on a spring to `target`: `damping` 1 lands without overshoot, lower
    /// bounces (0.55 is the Kotlin app's "thunk"); `response` is about how long it takes (s).
    pub fn spring(&mut self, id: u64, target: f32, damping: f32, response: f32) -> f32 {
        if !self.on {
            return target;
        }
        let frame = self.frame;
        let v = self.vals.entry(id).or_insert(Val { v: target, vel: 0.0, seen: frame });
        if v.seen + 1 < frame {
            *v = Val { v: target, vel: 0.0, seen: frame };
        }
        v.seen = frame;
        let w = std::f32::consts::TAU / response.max(0.05);
        // Small fixed steps: a long frame must not throw the spring past its target.
        let mut left = self.dt;
        while left > 0.0 {
            let h = left.min(1.0 / 240.0);
            let a = -w * w * (v.v - target) - 2.0 * damping * w * v.vel;
            v.vel += a * h;
            v.v += v.vel * h;
            left -= h;
        }
        if (v.v - target).abs() < 0.0005 && v.vel.abs() < 0.005 {
            v.v = target;
            v.vel = 0.0;
        } else {
            self.busy = true;
        }
        v.v
    }

    /// Sets the value named `id` where it stands now, so its spring starts from there (a key let
    /// go, a row that just grew).
    pub fn set(&mut self, id: u64, value: f32) {
        if self.on {
            self.vals.insert(id, Val { v: value, vel: 0.0, seen: self.frame });
        }
    }

    /// A one-shot moment begins now: the set just logged, the record just made.
    pub fn kick(&mut self, id: u64) {
        if self.on {
            self.kicks.insert(id, self.now);
            self.busy = true;
        }
    }

    /// How far through its `ms` the moment named `id` is, 0 to 1 and linear (the caller eases
    /// it); `None` when none is running.
    pub fn pulse(&mut self, id: u64, ms: u32) -> Option<f32> {
        let at = *self.kicks.get(&id)?;
        let t = self.now.saturating_sub(at) as f32 / 1e6 / ms.max(1) as f32;
        if t >= 1.0 {
            self.kicks.remove(&id);
            return None;
        }
        self.busy = true;
        Some(t)
    }

    /// The frame is drawn: forget what it did not ask for. True while anything still moves.
    pub fn end(&mut self) -> bool {
        let (frame, now) = (self.frame, self.now);
        self.born.retain(|_, e| e.1 == frame);
        self.vals.retain(|_, v| v.seen == frame);
        self.kicks.retain(|_, at| now.saturating_sub(*at) < PULSE_MAX_NS);
        self.busy
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const MS: u64 = 1_000_000;

    #[test]
    fn something_that_shows_eases_in_once_and_again_after_it_was_gone() {
        let mut m = Motion::default();
        let k = id("sheet", 1);
        m.begin(0, true);
        assert_eq!(m.appear(k, 200), 0.0);
        assert!(m.end(), "still coming in");
        m.begin(100 * MS, true);
        let half = m.appear(k, 200);
        assert!(half > 0.9 && half < 1.0, "decelerating: most of the way by half time, {half}");
        m.end();
        m.begin(200 * MS, true);
        assert_eq!(m.appear(k, 200), 1.0);
        assert!(!m.end(), "at rest: no frame is asked for");
        // A frame without it, then it shows again: from the start.
        m.begin(216 * MS, true);
        m.end();
        m.begin(232 * MS, true);
        assert_eq!(m.appear(k, 200), 0.0);
    }

    #[test]
    fn a_value_follows_its_target_and_comes_to_rest_on_it() {
        let mut m = Motion::default();
        let k = id("underline", 0);
        m.begin(0, true);
        assert_eq!(m.follow(k, 10.0, 0.25), 10.0, "its first frame is where it belongs");
        let mut now = 0;
        let mut last = 10.0;
        let mut frames = 0;
        loop {
            now += 16 * MS;
            m.begin(now, true);
            let v = m.follow(k, 50.0, 0.25);
            assert!(v >= last - 0.001 && v <= 50.0 + 0.001, "no overshoot: {v}");
            last = v;
            frames += 1;
            if !m.end() {
                break;
            }
            assert!(frames < 120, "it comes to rest");
        }
        assert_eq!(last, 50.0);
        assert!(frames > 5, "over several frames, not at once");
    }

    #[test]
    fn a_bouncy_spring_passes_its_target_and_still_lands_on_it() {
        let mut m = Motion::default();
        let k = id("thunk", 0);
        m.begin(0, true);
        m.spring(k, 0.0, 0.55, 0.3);
        let (mut now, mut top) = (0, 0.0f32);
        for _ in 0..200 {
            now += 8 * MS;
            m.begin(now, true);
            top = top.max(m.spring(k, 1.0, 0.55, 0.3));
            if !m.end() {
                break;
            }
        }
        assert!(top > 1.02 && top < 1.3, "a small bounce: {top}");
        m.begin(now + 8 * MS, true);
        assert_eq!(m.spring(k, 1.0, 0.55, 0.3), 1.0);
    }

    #[test]
    fn a_moment_runs_once_from_its_kick() {
        let mut m = Motion::default();
        let k = id("logged", 3);
        m.begin(0, true);
        assert_eq!(m.pulse(k, 300), None);
        m.kick(k);
        assert!(m.end());
        m.begin(150 * MS, true);
        assert_eq!(m.pulse(k, 300), Some(0.5));
        assert!(m.end());
        m.begin(300 * MS, true);
        assert_eq!(m.pulse(k, 300), None, "over");
        assert!(!m.end());
    }

    #[test]
    fn with_motion_off_everything_is_at_its_end() {
        let mut m = Motion::default();
        m.begin(0, false);
        assert_eq!(m.appear(id("page", 0), 320), 1.0);
        assert_eq!(m.follow(id("x", 0), 3.0, 0.3), 3.0);
        m.begin(16 * MS, false);
        assert_eq!(m.follow(id("x", 0), 9.0, 0.3), 9.0);
        m.kick(id("p", 0));
        assert_eq!(m.pulse(id("p", 0), 300), None);
        assert!(!m.end());
    }
}

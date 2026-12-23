//! How the Viewport's model is looked at and moves: the eye a person drags, which follows the hand
//! smoothly and coasts a little when it is let go, and the clip that plays. A step of time at a
//! time, with no clock and no window, so it is tested as it is.
use relay_solid::studio::Eye;

/// How long the eye takes to come most of the way (1/e of it left) to where a hand puts it, and to
/// where a key sends it, in seconds.
const HELD: f32 = 0.045;
const SENT: f32 = 0.11;
/// How long what is left of a drag's speed carries it, in seconds.
const COAST: f32 = 0.16;
/// Degrees a pixel dragged turns it.
const TURN: f32 = 0.42;
/// The least and the most an eye may be off, of the size of what it looks at.
const NEAR: f32 = 0.004;
const FAR: f32 = 24.;

/// An eye on its way.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Glide {
    pub now: Eye,
    pub to: Eye,
    slow: bool,
    /// Degrees a second it was last dragged round and over.
    speed: [f32; 2],
}

fn sub(a: [f32; 3], b: [f32; 3]) -> [f32; 3] {
    [a[0] - b[0], a[1] - b[1], a[2] - b[2]]
}

impl Glide {
    pub fn at(eye: Eye) -> Glide {
        Glide { now: eye, to: eye, slow: false, speed: [0.; 2] }
    }

    /// Whether it is where it goes.
    pub fn still(&self) -> bool {
        self.now == self.to
    }

    /// Lets `by` seconds pass.
    pub fn step(&mut self, by: f32) {
        if self.still() {
            return;
        }
        let left = (-by.max(0.) / if self.slow { SENT } else { HELD }).exp();
        let go = |now: f32, to: f32| to + (now - to) * left;
        let (now, to) = (&mut self.now, &self.to);
        (now.turn, now.tilt) = (go(now.turn, to.turn), go(now.tilt, to.tilt));
        // Twice as near is as far as twice as far.
        now.far = (go(now.far.max(1e-6).ln(), to.far.max(1e-6).ln())).exp();
        now.at = std::array::from_fn(|k| go(now.at[k], to.at[k]));
        now.flat = to.flat;
        let off = sub(now.at, to.at);
        let near = (off[0] * off[0] + off[1] * off[1] + off[2] * off[2]).sqrt() < to.far * 4e-4;
        if near && (now.turn - to.turn).abs() < 0.03 && (now.tilt - to.tilt).abs() < 0.03 && (now.far / to.far - 1.).abs() < 6e-4 {
            self.now = self.to;
        }
    }

    /// Turned by a drag of `by` pixels that took `over` seconds.
    pub fn turn(&mut self, by: [f32; 2], over: f32) {
        let by = by.map(|n| n * TURN);
        self.slow = false;
        self.to.turn -= by[0];
        self.to.tilt = (self.to.tilt + by[1]).clamp(-89., 89.);
        let over = over.clamp(0.004, 0.1);
        self.speed = std::array::from_fn(|k| self.speed[k] * 0.5 + by[k] / over * 0.5);
    }

    /// Let go of `since` seconds after it was last dragged: one that was moving goes on a little.
    pub fn let_go(&mut self, since: f32) {
        let speed = std::mem::take(&mut self.speed);
        if since < 0.05 && speed[0].hypot(speed[1]) > 40. {
            self.slow = true;
            self.to.turn -= (speed[0] * COAST).clamp(-120., 120.);
            self.to.tilt = (self.to.tilt + (speed[1] * COAST).clamp(-60., 60.)).clamp(-89., 89.);
        }
    }

    /// Moved across the picture (`wide` by `high`) by a drag of `by`.
    pub fn pan(&mut self, by: [f32; 2], wide: f32, high: f32) {
        (self.slow, self.speed) = (false, [0.; 2]);
        let metre = self.to.metres(wide, high);
        let (across, over, _) = self.to.ways();
        self.to.at = std::array::from_fn(|k| self.to.at[k] - across[k] * by[0] * metre + over[k] * by[1] * metre);
    }

    /// `by` times as near, what is `off` the middle of the picture staying where it is. `size` is
    /// how large what is looked at is.
    pub fn zoom(&mut self, by: f32, off: [f32; 2], wide: f32, high: f32, size: f32) {
        if !(by.is_finite() && by > 0.) {
            return;
        }
        self.slow = false;
        let size = size.max(1e-4);
        let far = (self.to.far / by).clamp(size * NEAR, size * FAR);
        let kept = 1. - far / self.to.far;
        let metre = self.to.metres(wide, high);
        let (across, over, _) = self.to.ways();
        self.to.at = std::array::from_fn(|k| self.to.at[k] + (across[k] * off[0] - over[k] * off[1]) * metre * kept);
        self.to.far = far;
    }

    /// Sent to `eye`, the short way round.
    pub fn send(&mut self, eye: Eye) {
        (self.slow, self.speed) = (true, [0.; 2]);
        self.now.turn = eye.turn + (self.now.turn - eye.turn + 180.).rem_euclid(360.) - 180.;
        self.to = eye;
    }
}

/// The clip that is on, and where in it.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Play {
    pub clip: usize,
    pub at: f32,
    pub length: f32,
    pub runs: bool,
    pub speed: f32,
}

/// The speeds a clip is played at.
pub const SPEEDS: [f32; 4] = [0.25, 0.5, 1., 2.];

impl Play {
    /// Lets `by` seconds pass: at its end it begins again.
    pub fn step(&mut self, by: f32) {
        if self.runs && self.length > 1e-3 {
            self.at = (self.at + by.max(0.) * self.speed).rem_euclid(self.length);
        }
    }

    /// Put at a share of its length, 0 to 1.
    pub fn put(&mut self, share: f32) {
        self.at = if share.is_finite() { share.clamp(0., 1.) * self.length } else { 0. };
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn eye() -> Eye {
        Eye { turn: 0., tilt: 10., far: 4., at: [0., 1., 0.], flat: false }
    }

    fn settled(glide: &mut Glide) -> f32 {
        let mut took = 0.;
        while !glide.still() {
            glide.step(1. / 60.);
            took += 1. / 60.;
            assert!(took < 3., "it never came to rest: {glide:?}");
        }
        took
    }

    #[test]
    fn an_eye_comes_smoothly_to_rest_where_it_is_put() {
        let mut glide = Glide::at(eye());
        assert!(glide.still());
        glide.turn([-100., 50.], 0.016);
        assert_eq!((glide.to.turn, glide.to.tilt), (42., 31.));
        glide.step(1. / 60.);
        assert!(glide.now.turn > 8. && glide.now.turn < 30., "part of the way in a frame: {}", glide.now.turn);
        assert!(settled(&mut glide) < 0.5);
        assert_eq!(glide.now, glide.to);
        // Over the top is as far as it goes.
        glide.turn([0., 4000.], 0.016);
        assert_eq!(glide.to.tilt, 89.);
        // A pause in the drag before it is let go, and it stays; thrown, it goes on.
        let mut thrown = Glide::at(eye());
        (0..5).for_each(|_| thrown.turn([-20., 0.], 0.016));
        let (held, mut kept) = (thrown.to.turn, thrown);
        kept.let_go(0.3);
        thrown.let_go(0.01);
        assert_eq!(kept.to.turn, held);
        assert!(thrown.to.turn > held + 20.);
    }

    #[test]
    fn it_is_sent_the_short_way_round() {
        let mut glide = Glide::at(Eye { turn: 350., ..eye() });
        glide.send(Eye { turn: 10., ..eye() });
        glide.step(1. / 60.);
        assert!(glide.now.turn < 10. && glide.now.turn > -10.5, "{}", glide.now.turn);
        settled(&mut glide);
        assert_eq!(glide.now.turn, 10.);
    }

    /// What is under the pointer stays under it.
    #[test]
    fn it_nears_what_is_pointed_at() {
        let mut glide = Glide::at(Eye { tilt: 0., ..eye() });
        let metre = glide.to.metres(800., 800.);
        glide.zoom(2., [100., -50.], 800., 800., 2.);
        assert_eq!(glide.to.far, 2.);
        // It was 100 pixels right and 50 up; at half the distance the middle moved half of that.
        assert!((glide.to.at[0] - 50. * metre).abs() < 1e-5 && (glide.to.at[1] - (1. + 25. * metre)).abs() < 1e-5, "{:?}", glide.to.at);
        (0..100).for_each(|_| glide.zoom(4., [0.; 2], 800., 800., 2.));
        assert!(glide.to.far >= 2. * NEAR * 0.999);
        glide.zoom(f32::NAN, [0.; 2], 800., 800., 2.);
        assert!(glide.to.far.is_finite());
        let mut moved = Glide::at(Eye { tilt: 0., ..eye() });
        moved.pan([80., 0.], 800., 800.);
        assert!((moved.to.at[0] + 80. * metre).abs() < 1e-5, "what is dragged goes with the hand");
    }

    #[test]
    fn a_clip_begins_again_at_its_end() {
        let mut play = Play { clip: 0, at: 0.9, length: 1., runs: true, speed: 0.5 };
        play.step(0.4);
        assert!((play.at - 0.1).abs() < 1e-5);
        play.put(2.);
        assert_eq!(play.at, 1.);
        play.runs = false;
        play.step(1.);
        assert_eq!(play.at, 1.);
        play.put(f32::NAN);
        assert_eq!(play.at, 0.);
        let mut none = Play { clip: 0, at: 0., length: 0., runs: true, speed: 1. };
        none.step(1.);
        assert_eq!(none.at, 0.);
    }
}

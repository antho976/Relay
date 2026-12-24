//! The camera: a lens on a 36 mm picture, or a flat view; put so that what is asked for fills the
//! picture, and focused.

use super::mood::Spot;
use super::sample::disc;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

#[derive(Debug, Clone, PartialEq)]
pub struct Eye {
    pub at: V3,
    pub right: V3,
    pub up: V3,
    /// From what is looked at to the eye.
    pub back: V3,
    /// Half of what is seen across and up: at 1 metre off, or anywhere for a flat view.
    pub half: [f32; 2],
    /// How far across and up the picture's middle is from straight ahead, measured as `half` is: a part of a larger picture.
    pub off: [f32; 2],
    pub flat: bool,
    /// The lens's radius in metres, and how far off it is sharp.
    pub lens: f32,
    pub focus: f32,
    /// How it goes about while the picture is taken; this is where it is half way through.
    pub goes: Option<Goes>,
}

/// How a camera goes about in some time: round what it looks at, about itself, and along.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Goes {
    pub about: V3,
    /// Radians round it, as `turn` goes; to its own right and up; and metres.
    pub spin: f32,
    pub pan: [f32; 2],
    pub shift: V3,
}

/// How a camera is asked for.
#[derive(Debug, Clone, PartialEq)]
pub struct View {
    /// Degrees round from the front and up from level, when `from` is not said.
    pub turn: f32,
    pub tilt: f32,
    pub roll: f32,
    pub from: Option<V3>,
    pub to: Option<V3>,
    /// Millimetres: 24 wide, 50 as the eye, 85 for things, 200 flat.
    pub lens: f32,
    pub flat: bool,
    /// Metres across the picture, of a flat view that is not to fit itself.
    pub across: Option<f32>,
    /// The share of the picture what is seen fills.
    pub fill: f32,
    /// As on a camera: 2 blurs what is not in focus, 16 hardly.
    pub fstop: Option<f32>,
    /// A place that is sharp; the subject's near side when not said.
    pub focus: Option<V3>,
    /// What of the picture is to fill it, and how many metres round a place.
    pub on: Option<Spot>,
    pub near: Option<f32>,
    /// `to` and `focus` said by name.
    pub named: [Option<Spot>; 2],
    /// Degrees a second round what it looks at; to its right and up; and metres a second.
    pub spin: f32,
    pub pan: [f32; 2],
    pub speed: V3,
}

impl Default for View {
    fn default() -> View {
        View { turn: 30., tilt: 15., roll: 0., from: None, to: None, lens: 85., flat: false, across: None, fill: 0.86, fstop: None, focus: None, on: None, near: None, named: [None, None], spin: 0., pan: [0.; 2], speed: [0.; 3] }
    }
}

impl View {
    /// How it goes about in one second, looking at `middle` when nothing else is said; nothing where it stands.
    pub fn goes(&self, middle: V3) -> Option<Goes> {
        let g = Goes { about: self.to.unwrap_or(middle), spin: self.spin.to_radians(), pan: self.pan.map(f32::to_radians), shift: self.speed };
        (g.spin != 0. || g.pan != [0.; 2] || g.shift != [0.; 3]).then_some(g)
    }

    /// The three ways of the camera, looking at `middle` when nothing else is said.
    pub fn ways(&self, middle: V3) -> [V3; 3] {
        let back = match self.from {
            Some(f) if len(sub(f, self.to.unwrap_or(middle))) > 1e-9 => unit(sub(f, self.to.unwrap_or(middle))),
            _ => {
                let ((st, ct), (sp, cp)) = (self.turn.to_radians().sin_cos(), self.tilt.clamp(-90., 90.).to_radians().sin_cos());
                [st * cp, -ct * cp, sp]
            }
        };
        let side = cross([0., 0., 1.], back);
        // Straight down or up, the picture's top is away from the front.
        let right = if len(side) > 1e-4 { unit(side) } else {
            let (s, c) = self.turn.to_radians().sin_cos();
            [c, s, 0.]
        };
        let up = cross(back, right);
        let (s, c) = self.roll.to_radians().sin_cos();
        [add(mul(right, c), mul(up, s)), add(mul(up, c), mul(right, -s)), back]
    }

    /// The camera for a picture of `size` that all `points` fill.
    pub fn fit(&self, size: [u32; 2], points: impl Iterator<Item = V3>, middle: V3, reach: f32) -> Eye {
        let [right, up, back] = self.ways(middle);
        let long = size[0].max(size[1]) as f32;
        let part = size.map(|s| s as f32 / long);
        let half = part.map(|p| p * 18. / self.lens);
        // What each side of the picture has to hold, as a camera at the origin would see it.
        let fill = self.fill.clamp(0.05, 1.);
        let mut far = [f32::MIN; 4];
        let mut low = [f32::MAX; 3];
        let mut high = [f32::MIN; 3];
        for p in points {
            let q = [dot(p, right), dot(p, up), dot(p, back)];
            for k in 0..2 {
                let t = half[k] * fill;
                far[k * 2] = far[k * 2].max(q[k] + t * q[2]);
                far[k * 2 + 1] = far[k * 2 + 1].max(t * q[2] - q[k]);
            }
            for k in 0..3 {
                low[k] = low[k].min(q[k]);
                high[k] = high[k].max(q[k]);
            }
        }
        if low[0] > high[0] {
            (low, high, far) = ([-1.; 3], [1.; 3], [1. + half[0] * fill, 1. + half[0] * fill, 1. + half[1] * fill, 1. + half[1] * fill]);
        }
        let put = |q: V3| add(add(mul(right, q[0]), mul(up, q[1])), mul(back, q[2]));
        let near = self.focus.map(|f| dot(f, back)).unwrap_or(if self.from.is_some() && self.to.is_some() { dot(self.to.unwrap_or(middle), back) } else { (high[2] + low[2]) / 2. + (high[2] - low[2]) * 0.2 });
        if self.flat {
            let span = [high[0] - low[0], high[1] - low[1]];
            let across = self.across.unwrap_or_else(|| (span[0] / part[0]).max(span[1] / part[1]).max(1e-6) / fill);
            let mid = match (self.to, self.from) {
                (None, None) => [(high[0] + low[0]) / 2., (high[1] + low[1]) / 2.],
                (to, from) => {
                    let t = to.or(from).unwrap_or(middle);
                    [dot(t, right), dot(t, up)]
                }
            };
            let z = high[2] + reach.max(1e-3);
            return Eye { at: put([mid[0], mid[1], z]), right, up, back, half: part.map(|p| p * across / 2.), off: [0.; 2], flat: true, lens: 0., focus: z - near, goes: None };
        }
        let at = match self.from {
            Some(f) => f,
            None => {
                let z = [0, 1].map(|k| (far[k * 2] + far[k * 2 + 1]) / (2. * half[k] * fill)).into_iter().fold(f32::MIN, f32::max);
                let z = z.max(high[2] + reach * 0.02);
                let mid = [0, 1].map(|k| (far[k * 2] - far[k * 2 + 1]) / 2.);
                match self.to {
                    // Looked at on purpose: it is in the middle, and the camera only as far as it was.
                    Some(t) => add(t, mul(back, z - dot(t, back))),
                    None => put([mid[0], mid[1], z]),
                }
            }
        };
        let focus = (dot(at, back) - near).max(1e-4);
        Eye { at, right, up, back, half, off: [0.; 2], flat: false, lens: self.fstop.map_or(0., |f| self.lens / 1000. / (2. * f.max(0.1))), focus, goes: None }
    }
}

impl Eye {
    /// Moved back so far that it is over the floor. A flat one looks from a plane, all of which is to be: a wide picture's
    /// lower edge would begin under it and see what is below.
    pub fn over(mut self, floor: f32, least: f32) -> Eye {
        let foot = self.at[2] - self.right[2].abs() * self.half[0] - self.up[2].abs() * self.half[1];
        if self.flat && self.back[2] > 1e-3 && foot < floor + least {
            let more = (floor + least - foot) / self.back[2];
            self.at = add(self.at, mul(self.back, more));
            self.focus += more;
        }
        self
    }

    /// Where it is when it has gone on `by` times as far as `goes` says.
    pub fn gone(&self, goes: &Goes, by: f32) -> Eye {
        let about = |v: V3, a: V3, r: f32| if r == 0. { v } else { crate::rig::math::turn(crate::rig::math::axis(a, r), v) };
        let round = |v: V3| about(v, [0., 0., 1.], goes.spin * by);
        let own = |v: V3| round(about(about(v, self.right, goes.pan[1] * by), self.up, -goes.pan[0] * by));
        let at = add(add(goes.about, round(sub(self.at, goes.about))), mul(goes.shift, by));
        Eye { at, right: own(self.right), up: own(self.up), back: own(self.back), goes: None, ..*self }
    }

    /// The ray through a place of the picture, `when` (0 to 1) in the time the picture takes.
    pub fn ray_at(&self, x: f32, y: f32, when: f32, u: impl FnOnce() -> [f32; 2]) -> (V3, V3) {
        match &self.goes {
            Some(g) => self.gone(g, when - 0.5).ray(x, y, u),
            None => self.ray(x, y, u),
        }
    }

    /// Which way in the picture (across and down) something goes that a ray `d` meets, twice as far round, so that it is
    /// the same for both ways along it; as long as `way` is.
    pub fn along(&self, way: V3, d: V3) -> [f32; 2] {
        let [x, y, z] = [self.right, self.up, self.back].map(|a| dot(way, a));
        let (x, y) = if self.flat { (x, -y) } else { let (a, b, c) = (dot(d, self.right), dot(d, self.up), dot(d, self.back)); (a * z - x * c, y * c - b * z) };
        let all = x * x + y * y;
        if all <= 1e-20 { [0.; 2] } else { let k = len(way) / all; [(x * x - y * y) * k, 2. * x * y * k] }
    }

    /// The ray through a place of the picture (0 to 1 across and down).
    pub fn ray(&self, x: f32, y: f32, u: impl FnOnce() -> [f32; 2]) -> (V3, V3) {
        let (sx, sy) = self.slope(x, y);
        let across = add(mul(self.right, sx), mul(self.up, sy));
        if self.flat {
            return (add(self.at, across), mul(self.back, -1.));
        }
        let d = sub(across, self.back);
        if self.lens <= 0. {
            return (self.at, unit(d));
        }
        let [a, b] = disc(u());
        let o = add(self.at, add(mul(self.right, a * self.lens), mul(self.up, b * self.lens)));
        (o, unit(sub(add(self.at, mul(d, self.focus)), o)))
    }

    /// How far across and up a place of the picture is, as `half` is measured.
    pub fn slope(&self, x: f32, y: f32) -> (f32, f32) {
        ((x * 2. - 1.) * self.half[0] + self.off[0], (1. - y * 2.) * self.half[1] + self.off[1])
    }

    /// The camera of a part of its picture: from left and top to right and bottom, in shares of it.
    pub fn part(&self, [x0, y0, x1, y1]: [f32; 4]) -> Eye {
        let (sx, sy) = self.slope((x0 + x1) / 2., (y0 + y1) / 2.);
        Eye { half: [self.half[0] * (x1 - x0), self.half[1] * (y1 - y0)], off: [sx, sy], ..self.clone() }
    }

    /// How wide one of `across` pixels is at the eye, and how much wider for each metre on.
    pub fn pixels(&self, across: u32) -> [f32; 2] {
        let one = 2. * self.half[0] / across as f32;
        if self.flat { [one, 0.] } else { [0., one] }
    }

    /// How wide one of `across` pixels is, in metres, where a point is.
    pub fn pixel(&self, p: V3, across: u32) -> f32 {
        2. * self.half[0] / across as f32 * if self.flat { 1. } else { (-dot(sub(p, self.at), self.back)).max(1e-6) }
    }

    /// Where a point is in the picture, 0 to 1 across and down.
    pub fn see(&self, p: V3) -> [f32; 2] {
        let q = sub(p, self.at);
        let z = if self.flat { 1. } else { (-dot(q, self.back)).max(1e-9) };
        [((dot(q, self.right) / z - self.off[0]) / self.half[0] + 1.) / 2., (1. - (dot(q, self.up) / z - self.off[1]) / self.half[1]) / 2.]
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_wide_flat_view_begins_over_the_floor() {
        let points: Vec<V3> = (0..8).map(|i| [(i & 1) as f32, (i >> 1 & 1) as f32, (i >> 2) as f32]).collect();
        for (tilt, roll) in [(12., 0.), (25., 0.), (40., 30.), (3., 0.)] {
            let v = View { flat: true, across: Some(6.), tilt, roll, to: Some([0.5; 3]), ..View::default() };
            // What is shown may reach below the floor: a shield does.
            let e = v.fit([400, 300], points.iter().copied(), [0.5; 3], 0.9).over(0.4, 0.01);
            for (x, y) in [(0., 0.), (1., 0.), (0., 1.), (1., 1.)] {
                let from = e.ray(x, y, || [0.; 2]).0;
                assert!(from[2] > 0.4, "{tilt} {roll}: {from:?}");
            }
        }
    }

    #[test]
    fn a_thing_fills_the_picture_by_as_much_as_asked() {
        let points: Vec<V3> = (0..8).map(|i| [(i & 1) as f32 * 2. - 0.3, (i >> 1 & 1) as f32 * 0.7, (i >> 2) as f32 * 1.1 + 4.]).collect();
        for v in [View::default(), View { flat: true, turn: -50., tilt: 40., ..View::default() }, View { lens: 24., roll: 20., fill: 0.6, ..View::default() }, View { flat: true, tilt: 90., ..View::default() }] {
            for size in [[400, 400], [800, 300], [300, 900]] {
                let e = v.fit(size, points.iter().copied(), [0.7, 0.35, 4.5], 1.3);
                let q: Vec<[f32; 2]> = points.iter().map(|p| e.see(*p)).collect();
                let span = [0, 1].map(|k| {
                    let (lo, hi) = q.iter().fold((9f32, -9f32), |a, p| (a.0.min(p[k]), a.1.max(p[k])));
                    assert!(lo > -1e-3 && hi < 1.001, "{v:?} {size:?}");
                    // Even in the middle, one way at least.
                    (hi - lo, (hi + lo) / 2.)
                });
                let full = if span[0].0 > span[1].0 { span[0] } else { span[1] };
                assert!((full.0 - v.fill).abs() < 0.01 && (full.1 - 0.5).abs() < 0.01, "{v:?} {size:?}: {span:?}");
                // A ray through where a point is seen goes through the point.
                let (o, d) = e.ray(q[5][0], q[5][1], || [0.; 2]);
                let to = sub(points[5], o);
                assert!(len(sub(to, mul(d, dot(to, d)))) < 1e-3);
            }
        }
    }

    #[test]
    fn a_camera_put_by_hand_looks_where_it_is_told() {
        let v = View { from: Some([3., -4., 2.]), to: Some([0., 0., 1.]), fstop: Some(2.), ..View::default() };
        let e = v.fit([100, 100], [[0.; 3]].into_iter(), [0.; 3], 1.);
        let m = e.see([0., 0., 1.]);
        assert!((m[0] - 0.5).abs() < 1e-4 && (m[1] - 0.5).abs() < 1e-4 && e.at == [3., -4., 2.]);
        assert!(e.see([0., 0., 1.2])[1] < 0.5, "up is up");
        // Every ray through one place of the picture meets where it is sharp.
        for u in [[0.1, 0.2], [0.9, 0.7]] {
            let (o, d) = e.ray(0.5, 0.5, || u);
            let to = sub([0., 0., 1.], o);
            assert!(len(sub(to, mul(d, dot(to, d)))) < 1e-3 && len(sub(o, e.at)) > 1e-3);
        }
    }

    #[test]
    fn a_camera_goes_about_as_it_is_told() {
        let v = View { turn: 20., tilt: 10., to: Some([1., 2., 0.5]), spin: 30., ..View::default() };
        let pts = || [[1f32, 2., 0.], [1.2, 2.3, 1.]].into_iter();
        let e = v.fit([200, 200], pts(), [1., 2., 0.5], 1.);
        // Round what it looks at: as a camera that stood there to begin with.
        let (g, there) = (e.gone(&v.goes([0.; 3]).unwrap(), 2.), View { turn: 80., ..v.clone() }.ways([0.; 3]));
        assert!(len(sub(g.back, there[2])) < 1e-5 && len(sub(g.right, there[0])) < 1e-5 && len(sub(sub(g.at, [1., 2., 0.5]), mul(g.back, len(sub(e.at, [1., 2., 0.5]))))) < 1e-4);
        // To its right and up, what it saw goes to the left and down.
        let p = View { spin: 0., pan: [3., 0.], ..v.clone() }.goes([0.; 3]).unwrap();
        assert!(e.gone(&p, 1.).see([1., 2., 0.5])[0] < 0.4 && e.gone(&p, 1.).at == e.at);
        let p = View { spin: 0., pan: [0., 3.], ..v.clone() }.goes([0.; 3]).unwrap();
        assert!(e.gone(&p, 1.).see([1., 2., 0.5])[1] > 0.6);
        assert!(View::default().goes([0.; 3]).is_none());
    }
}

//! Gradients (`relay_bus::design::Gradient`) in the toolkit's painter. Its own is linear, of two
//! colours, and runs corner to corner in a way of its own: [`linear`] turns and stretches it to
//! run as the design's does (as CSS's), over whatever box it is painted on. Any other is
//! computed to a small picture ([`Shades`]) that the box is filled with.

use gpui::{Background, Hsla, RenderImage, Rgba, linear_color_stop, linear_gradient};
use relay_bus::design::{Gradient, GradientKind, parse_color};
use relay_client::design::Rect;
use std::collections::HashMap;
use std::hash::{Hash, Hasher};
use std::sync::Arc;

/// A gradient's colours in the order they stand, each channel from 0 to 1.
fn stops(gradient: &Gradient, alpha: f32) -> Vec<(f32, [f32; 4])> {
    let mut stops: Vec<(f32, [f32; 4])> = gradient.stops.iter().map(|stop| {
        let [r, g, b, a] = parse_color(&stop.color).unwrap_or_default().map(|channel| f32::from(channel) / 255.);
        (stop.at.clamp(0., 1.) as f32, [r, g, b, a * alpha])
    }).collect();
    stops.sort_by(|a, b| a.0.total_cmp(&b.0));
    stops
}

/// The way a linear gradient at `angle` degrees runs, and how long its line is over `r`: 180 runs
/// top to bottom, long enough to reach the far corners.
fn line(angle: f64, r: &Rect) -> ((f64, f64), f64) {
    let (sin, cos) = angle.to_radians().sin_cos();
    ((sin, -cos), r.w * sin.abs() + r.h * cos.abs())
}

/// Whether the toolkit paints `gradient` as it is said: a line between two colours near enough to
/// each other. It mixes two as if they were not in sRGB yet, so that half way between far ones,
/// a red and a blue, it is a good deal too dark.
pub fn plain(gradient: &Gradient) -> bool {
    let stops = stops(gradient, 1.);
    let [(_, first), (_, last)] = stops[..] else { return false };
    let up = |c: f32| if c < 0.0031308 { c * 12.92 } else { 1.055 * c.powf(1. / 2.4) - 0.055 };
    let down = |c: f32| if c < 0.04045 { c / 12.92 } else { ((c + 0.055) / 1.055).powf(2.4) };
    gradient.kind == GradientKind::Linear && (0..3).all(|channel| {
        let (a, b) = (first[channel], last[channel]);
        [0.25, 0.5, 0.75].iter().all(|at| (down(up(a) + (up(b) - up(a)) * at) - (a + (b - a) * at)).abs() < 5. / 255.)
    })
}

/// `gradient` over the box `r` turned by `turn` degrees about its middle, as the toolkit paints it
/// on something whose own box is `on`, near enough or not ([`plain`]): `None` for one it has no way
/// to paint.
pub fn linear(gradient: &Gradient, r: &Rect, turn: f64, on: &Rect, alpha: f32) -> Option<Background> {
    let stops = stops(gradient, alpha);
    let [(from, first), (until, last)] = stops[..] else { return None };
    if gradient.kind != GradientKind::Linear || on.w <= 0. || on.h <= 0. {
        return None;
    }
    let angle = gradient.angle.unwrap_or(180.);
    let long = line(angle, r).1.max(1e-6);
    let mut way = line(angle + turn, r).0;
    // The toolkit measures along the side its line leans to: at the very diagonal, either.
    if (way.0.abs() - way.1.abs()).abs() < 1e-3 {
        way = line(angle + turn + 0.15, r).0;
    }
    // It squeezes the way it is told to run by the shape of the box: told the way that comes out right.
    let told = if on.w > on.h { (way.0, way.1 * on.w / on.h) } else { (way.0 * on.h / on.w, way.1) };
    let side = if way.0.abs() > way.1.abs() { on.w } else { on.h };
    let apart = (r.cx() - on.cx()) * way.0 + (r.cy() - on.cy()) * way.1;
    let place = |at: f32| (((f64::from(at) - 0.5) * long + apart) / side + 0.5) as f32;
    let ink = |[r, g, b, a]: [f32; 4]| Hsla::from(Rgba { r, g, b, a });
    Some(linear_gradient((told.1.atan2(told.0).to_degrees() + 90.) as f32, linear_color_stop(ink(first), place(from)), linear_color_stop(ink(last), place(until))))
}

/// The colour a gradient over `r` has at each point asked for, blue first.
struct Shade {
    kind: GradientKind,
    stops: Vec<(f32, [f32; 4])>,
    /// What takes a point to where it stands along the gradient.
    by: [f64; 6],
}

impl Shade {
    fn new(gradient: &Gradient, r: &Rect, alpha: f32) -> Shade {
        let (sx, sy) = gradient.center_or_middle();
        let (cx, cy) = (r.x + r.w * sx, r.y + r.h * sy);
        let by = match gradient.kind {
            GradientKind::Linear => {
                let ((dx, dy), long) = line(gradient.angle.unwrap_or(180.), r);
                let long = long.max(1e-6);
                [dx / long, dy / long, 0.5 - (r.cx() * dx + r.cy() * dy) / long, 0., 0., 0.]
            }
            GradientKind::Radial => {
                let reach = gradient.radius_or_edges();
                let (rx, ry) = ((r.w / 2. * reach).max(0.5), (r.h / 2. * reach).max(0.5));
                [1. / rx, 1. / ry, cx, cy, 0., 0.]
            }
            GradientKind::Conic => [gradient.angle.unwrap_or(0.) / 360., 0., cx, cy, 0., 0.],
        };
        Shade { kind: gradient.kind, stops: stops(gradient, alpha), by }
    }

    fn at(&self, x: f64, y: f64) -> [u8; 4] {
        let [a, b, c, d, ..] = self.by;
        let t = match self.kind {
            GradientKind::Linear => x * a + y * b + c,
            GradientKind::Radial => ((x - c) * a).hypot((y - d) * b),
            GradientKind::Conic => ((x - c).atan2(d - y) / std::f64::consts::TAU - a).rem_euclid(1.),
        } as f32;
        let next = self.stops.iter().position(|(at, _)| *at > t);
        let color = match next {
            Some(0) => self.stops[0].1,
            None => self.stops.last().map_or([0.; 4], |(_, color)| *color),
            Some(next) => {
                let ((from, first), (until, last)) = (self.stops[next - 1], self.stops[next]);
                let share = (t - from) / (until - from);
                std::array::from_fn(|channel| first[channel] + (last[channel] - first[channel]) * share)
            }
        };
        let [r, g, b, a] = color.map(|channel| (channel * 255. + 0.5) as u8);
        [b, g, r, a]
    }
}

/// Whether something in a gradient changes too fast for a small picture of it.
fn sharp(gradient: &Gradient) -> bool {
    let stops = stops(gradient, 1.);
    gradient.kind == GradientKind::Conic || (gradient.kind == GradientKind::Radial && gradient.radius_or_edges() < 0.4) || stops.windows(2).any(|pair| pair[1].0 - pair[0].0 < 0.08)
}

/// The most px a side of a gradient's picture has, and one that nothing in is sharp.
const SHARP: u32 = 512;
const SOFT: u32 = 96;
/// The bytes of pictures kept beyond those the last frame painted.
const KEPT: usize = 6 << 20;

struct Held {
    image: Arc<RenderImage>,
    sides: (u32, u32),
    frame: u64,
}

/// The pictures of the gradients in view. One let go gives its texture back: the toolkit frees
/// those of pictures nobody holds.
#[derive(Default)]
pub struct Shades {
    held: HashMap<u64, Held>,
    frame: u64,
}

impl Shades {
    /// `gradient` over `r` as a picture of the part `seen` of it, `dense` screen px a page px; and
    /// the box the whole picture goes in, a pixel of it more on each side than what is seen, or
    /// its edges would take from what is beside it in the toolkit's texture.
    pub fn picture(&mut self, gradient: &Gradient, r: &Rect, seen: &Rect, alpha: f32, dense: f64) -> (Arc<RenderImage>, Rect) {
        let most = if sharp(gradient) { SHARP } else { SOFT };
        // Of sizes that double, so that zooming does not make it again at every step.
        let side = |page: f64| ((page * dense).ceil().clamp(1., f64::from(most)) as u32).next_power_of_two().min(most);
        let sides = (side(seen.w), side(seen.h));
        let mut hasher = std::collections::hash_map::DefaultHasher::new();
        (gradient.kind as u8, gradient.angle.map(f64::to_bits), gradient.center.map(|at| at.map(f64::to_bits)), gradient.radius.map(f64::to_bits), alpha.to_bits(), sides).hash(&mut hasher);
        gradient.stops.iter().for_each(|stop| (stop.at.to_bits(), &stop.color).hash(&mut hasher));
        // Where the box stands does not matter, only where what is seen of it is.
        [seen.x - r.x, seen.y - r.y, seen.w, seen.h, r.w, r.h].map(|n| (n * 64.).round() as i64).hash(&mut hasher);
        let held = self.held.entry(hasher.finish()).or_insert_with(|| {
            let shade = Shade::new(gradient, r, alpha);
            let (wide, tall) = (f64::from(sides.0), f64::from(sides.1));
            let pixels = image::RgbaImage::from_fn(sides.0 + 2, sides.1 + 2, |x, y| {
                image::Rgba(shade.at(seen.x + (f64::from(x) - 0.5) / wide * seen.w, seen.y + (f64::from(y) - 0.5) / tall * seen.h))
            });
            Held { image: Arc::new(RenderImage::new(vec![image::Frame::new(pixels)])), sides, frame: 0 }
        });
        held.frame = self.frame;
        let (across, down) = (seen.w / f64::from(held.sides.0), seen.h / f64::from(held.sides.1));
        (held.image.clone(), Rect::new(seen.x - across, seen.y - down, seen.w + 2. * across, seen.h + 2. * down))
    }

    /// A frame is painted: past what is kept, those it did not use are let go.
    pub fn end(&mut self) {
        let bytes: usize = self.held.values().map(|held| (held.sides.0 * held.sides.1 * 4) as usize).sum();
        if bytes > KEPT || self.held.len() > 256 {
            let frame = self.frame;
            self.held.retain(|_, held| held.frame == frame);
        }
        self.frame += 1;
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::{Value, json};

    fn gradient(value: Value) -> Gradient {
        serde_json::from_value(value).unwrap()
    }

    const BOX: Rect = Rect { x: 10., y: 20., w: 200., h: 100. };

    /// Where the toolkit's shader puts a point along a gradient told `(angle, from, until)` on a
    /// box: its rule, written out from its `background_color`.
    fn told(background: &Background, on: &Rect, (x, y): (f64, f64)) -> f64 {
        let said = format!("{background:?}");
        let number = |after: &str| said.split(after).skip(1).map(|rest| rest.trim_start().split([',', ' ', '}', ')']).next().unwrap().parse::<f64>().unwrap()).collect::<Vec<_>>();
        let (angle, at) = (number("LinearGradient(")[0], number("percentage:"));
        let turn = (angle % 360. - 90.).to_radians();
        let mut way = (turn.cos(), turn.sin());
        if on.w > on.h { way.1 *= on.h / on.w } else { way.0 *= on.w / on.h }
        let extent = if way.0.abs() > way.1.abs() { on.w } else { on.h };
        let long = way.0.hypot(way.1);
        let t = ((x - on.cx()) * way.0 + (y - on.cy()) * way.1) / (long * extent) + 0.5;
        (t - at[0]) / (at[1] - at[0])
    }

    #[test]
    fn a_gradient_of_two_colours_runs_as_css_has_it_on_any_box() {
        for angle in [0., 30., 45., 90., 135., 180., 200., 315.] {
            let two = gradient(json!({"angle": angle, "stops": [{"at": 0, "color": "#FF0000"}, {"at": 1, "color": "#0000FF"}]}));
            let ((dx, dy), long) = line(angle, &BOX);
            let css = |x: f64, y: f64| ((x - BOX.cx()) * dx + (y - BOX.cy()) * dy) / long + 0.5;
            // On itself, and on a part of it a frame leaves.
            for on in [BOX, Rect::new(30., 20., 40., 90.)] {
                let painted = linear(&two, &BOX, 0., &on, 1.).unwrap();
                for (x, y) in [(on.x, on.y), (on.right(), on.y), (on.cx(), on.bottom())] {
                    assert!((told(&painted, &on, (x, y)) - css(x, y)).abs() < 0.01, "{angle} at {x},{y}: {} for {}", told(&painted, &on, (x, y)), css(x, y));
                }
            }
        }
        let three = json!({"stops": [{"at": 0, "color": "#F00"}, {"at": 0.5, "color": "#0F0"}, {"at": 1, "color": "#00F"}]});
        assert!(linear(&gradient(three), &BOX, 0., &BOX, 1.).is_none());
    }

    #[test]
    fn far_colours_are_not_left_to_the_toolkit() {
        let two = |a: &str, b: &str| plain(&gradient(json!({"stops": [{"at": 0, "color": a}, {"at": 1, "color": b}]})));
        assert!(two("#3B82F6", "#2563EB") && two("#FFFFFF", "#F0F0F0") && two("#00000000", "#000000"));
        assert!(!two("#FF3B30", "#0A84FF") && !two("#FFFFFF", "#000000"));
        assert!(!plain(&gradient(json!({"kind": "radial", "stops": [{"at": 0, "color": "#111111"}, {"at": 1, "color": "#121212"}]}))));
    }

    #[test]
    fn a_shade_reads_as_its_kind_does() {
        let at = |value: Value, x: f64, y: f64| Shade::new(&gradient(value), &BOX, 1.).at(x, y);
        let stops = json!([{"at": 1, "color": "#00F"}, {"at": 0, "color": "#F00"}, {"at": 0.5, "color": "#00FF0088"}]);
        let linear = json!({"stops": stops});
        // Blue first; its stops in their order whatever order they are written in.
        assert_eq!((at(linear.clone(), 50., 20.), at(linear.clone(), 50., 70.), at(linear, 50., 120.)), ([0, 0, 255, 255], [0, 255, 0, 136], [255, 0, 0, 255]));
        let radial = json!({"kind": "radial", "stops": stops});
        assert_eq!((at(radial.clone(), 110., 70.), at(radial.clone(), 210., 70.), at(radial, 110., 120.)), ([0, 0, 255, 255], [255, 0, 0, 255], [255, 0, 0, 255]));
        let moved = json!({"kind": "radial", "center": [0, 0], "radius": 2, "stops": stops});
        assert_eq!((at(moved.clone(), 10., 20.), at(moved, 210., 20.)), ([0, 0, 255, 255], [255, 0, 0, 255]));
        // From the top, clockwise: half way round is straight down.
        let conic = json!({"kind": "conic", "stops": stops});
        assert_eq!((at(conic.clone(), 110., 21.), at(conic, 110., 119.)), ([0, 0, 255, 255], [0, 255, 0, 136]));
        let turned = json!({"kind": "conic", "angle": 90, "stops": stops});
        assert_eq!(at(turned, 200., 70.), [0, 0, 255, 255]);
    }

    #[test]
    fn a_gradient_in_view_keeps_its_picture_and_the_rest_are_let_go_past_a_budget() {
        let conic = |angle: usize| gradient(json!({"kind": "conic", "angle": angle, "stops": [{"at": 0, "color": "#F00"}, {"at": 1, "color": "#00F"}]}));
        let mut shades = Shades::default();
        let (first, place) = shades.picture(&conic(0), &BOX, &BOX, 1., 10.);
        assert_eq!((first.size(0).width.0, first.size(0).height.0), (514, 514), "sharp: as fine as it goes");
        assert!((place.x - (10. - 200. / 512.)).abs() < 1e-9);
        // Moved, it is the same picture.
        assert_eq!(shades.picture(&conic(0), &BOX.translate(5., 5.), &BOX.translate(5., 5.), 1., 10.).0.id, first.id);
        (1..12).for_each(|angle| { shades.picture(&conic(angle), &BOX, &BOX, 1., 10.); });
        shades.end();
        assert_eq!(shades.held.len(), 12, "all of them are on screen");
        shades.picture(&conic(3), &BOX, &BOX, 1., 10.);
        shades.end();
        assert_eq!(shades.held.len(), 1);
        let soft = gradient(json!({"kind": "radial", "stops": [{"at": 0, "color": "#F00"}, {"at": 1, "color": "#00F"}]}));
        assert_eq!(shades.picture(&soft, &BOX, &BOX, 1., 10.).0.size(0).width.0, 98);
    }
}

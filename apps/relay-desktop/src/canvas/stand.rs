//! What stands for a layer until its first picture is made, a few frames after it comes into
//! view: turned, softened and mixed as the picture will be, in its colours, with a photo as
//! coarse squares and turned words as bars as dense as letters. So nothing is missing, and nothing
//! stands upright, sharp or solid that then does not.

use super::outline::{self, Cut, Points};
use super::{Paint, Picture, absent, filled, ink};
use gpui::{App, Hsla, Rgba, Window};
use relay_bus::design::{Blend, Node, NodeKind, TextAlign};
use relay_client::design::color::{fill_of, ground_of, text_color};
use relay_client::design::layout::{Measure, sticky_inner};
use relay_client::design::{Camera, Rect, shapes};

/// How many outlines, one in the other, a soft edge is painted as.
const STEPS: usize = 12;
/// How many squares across and down a photo is until then.
const CELLS: usize = 12;
/// The share of a line's height at its letters' own that they ink.
const DENSE: f32 = 0.4;

/// What a layer inherits from the ones it is in, down from the one that has no picture yet.
#[derive(Clone)]
struct Held {
    /// How far the middle of what is in here moved, by the turns of what holds it: about each
    /// point, so many degrees, the innermost first.
    turns: Vec<(f64, f64, f64)>,
    turn: f64,
    alpha: f32,
    /// A Gaussian's sigma, in page px.
    soft: f64,
    blend: Option<Blend>,
    /// The turned outlines of the frames that clip it.
    edges: Vec<Points>,
}

/// `color` as it looks painted plainly for one that mixes by `blend` with what is under it: right
/// on the ground that shows it as it is (white for one that darkens, black for one that lightens),
/// a grey on both, and faint where none can be.
fn mixed(color: Hsla, blend: Option<Blend>) -> Hsla {
    let Rgba { r, g, b, a } = color.to_rgb();
    let made = |share: f32, of: &dyn Fn(f32) -> f32| Rgba { r: of(r), g: of(g), b: of(b), a: a * share }.into();
    match blend {
        None | Some(Blend::Normal) => color,
        Some(Blend::Multiply | Blend::Darken | Blend::ColorBurn) => {
            let share = 1. - r.min(g).min(b);
            made(share, &|c| if share > 0. { (c - 1. + share) / share } else { 0. })
        }
        Some(Blend::Screen | Blend::Lighten | Blend::ColorDodge) => {
            let share = r.max(g).max(b);
            made(share, &|c| if share > 0. { c / share } else { 0. })
        }
        Some(_) => color.opacity(0.4),
    }
}

/// A photo from afar: `CELLS` squares across and down, each the colour of the point in its middle.
fn cells(picture: Option<&Picture>) -> Vec<Rgba> {
    let Some(Picture::Ready(image, _)) = picture else { return Vec::new() };
    let (wide, tall) = (i32::from(image.size(0).width).max(0) as usize, i32::from(image.size(0).height).max(0) as usize);
    let pixels = image.as_bytes(0).map(|bytes| bytes.as_chunks::<4>().0).unwrap_or_default();
    let middle = |cell: usize, side: usize| (2 * cell + 1) * side / (2 * CELLS);
    (0..CELLS * CELLS).filter_map(|at| pixels.get(middle(at / CELLS, tall) * wide + middle(at % CELLS, wide))).map(|[blue, green, red, a]| {
        Rgba { r: f32::from(*red) / 255., g: f32::from(*green) / 255., b: f32::from(*blue) / 255., a: f32::from(*a) / 255. }
    }).collect()
}

impl Paint<'_> {
    /// Whether painting `n` plainly would show it otherwise than its picture will.
    pub(super) fn odd(n: &Node, turn: f64, alpha: f32) -> bool {
        turn != 0. || n.blur.is_some_and(|blur| blur > 0.) || n.blend.is_some_and(|blend| blend != Blend::Normal)
            || (n.kind == NodeKind::Image && (alpha < 1. || n.adjust.is_some() || n.flip_x == Some(true) || n.flip_y == Some(true)))
    }

    /// Paints what stands for layer `id` and all it holds.
    pub(super) fn stand(&self, id: &str, held: f32, cuts: &[Cut], window: &mut Window, cx: &mut App) {
        let blend = self.scene.node(id).and_then(|n| n.blend);
        self.stood(id, &Held { turns: Vec::new(), turn: 0., alpha: held, soft: 0., blend, edges: Vec::new() }, cuts, window, cx);
    }

    fn stood(&self, id: &str, held: &Held, cuts: &[Cut], window: &mut Window, cx: &mut App) {
        let Some((n, r)) = self.scene.node(id).filter(|n| !n.is_hidden()).zip(self.placed.rect(id)) else { return };
        let alpha = held.alpha * n.opacity.unwrap_or(1.).clamp(0., 1.) as f32;
        if alpha <= 0. {
            return;
        }
        let own = shapes::rotation(n);
        let turn = held.turn + own;
        let soft = held.soft.max(n.blur.unwrap_or(0.).max(0.) / 2.);
        // Turned about its own middle, which what holds it moved: painted where it stands on a page
        // moved the other way.
        let (cx_, cy) = held.turns.iter().fold((r.cx(), r.cy()), |(x, y), (ox, oy, by)| shapes::rotate(x, y, *ox, *oy, *by));
        let (across, down) = (cx_ - r.cx(), cy - r.cy());
        let camera = Camera { x: self.camera.x - across, y: self.camera.y - down, zoom: self.camera.zoom };
        let here = Paint { camera, view: self.view.translate(-across, -down), ..*self };
        let near = |cut: &Cut| Cut { rect: cut.rect.translate(-across, -down), ..*cut };
        let cuts_here: Vec<Cut> = cuts.iter().map(near).collect();
        let turned = |points: Points| points.into_iter().map(|(x, y)| shapes::rotate(x, y, r.cx(), r.cy(), turn)).collect::<Points>();
        let inside = |mut points: Points| {
            for edge in &held.edges {
                points = outline::clip(&points, &edge.iter().map(|(x, y)| (x - across, y - down)).collect::<Points>());
            }
            points
        };
        // A box filled with one colour, its edge as soft as `soft`.
        let flat = |r: &Rect, radii: [f64; 4], color: Hsla, soft: f64, window: &mut Window| {
            let steps = if soft > 0. { STEPS } else { 1 };
            for step in 0..steps {
                let grown = if steps > 1 { soft * 1.4 * (1. - 2. * (step as f64 + 0.5) / steps as f64) } else { 0. };
                let r = r.inflate(grown.max(-r.w.min(r.h) / 2. + 0.01));
                let round = turned(outline::rounded(&r, radii.map(|radius| (radius + grown.max(0.) + if steps > 1 { soft } else { 0. }).clamp(0., r.w.min(r.h) / 2.)), here.camera.zoom));
                // As strong all together, from the outmost in, as an even slope is there.
                let so_far = |step: usize| color.a * step as f32 / steps as f32;
                let color = Hsla { a: (so_far(step + 1) - so_far(step)) / (1. - so_far(step)).max(1e-3), ..color };
                if let Some(path) = filled(&[here.points(&inside(round))]) {
                    window.paint_path(path, color);
                }
            }
        };
        let words = |r: &Rect, wrap: Option<f64>, align: Option<TextAlign>, window: &mut Window, cx: &mut App| {
            let size = n.font_size.unwrap_or(16.);
            if turn == 0. && soft < size * 0.1 {
                let n = Node { align, ..n.clone() };
                return here.words(&n, r, wrap, alpha, window, cx);
            }
            let (wide, tall) = self.fonts.measure(n, wrap);
            let line = (n.line_height.unwrap_or(1.3) * size).max(1.);
            let rows = (tall / line).round().max(1.) as usize;
            let color = mixed(ink(&text_color(self.scene, n), alpha), held.blend).opacity(DENSE);
            for row in 0..rows.min(40) {
                // The last of several lines is seldom full.
                let wide = if rows > 1 && row + 1 == rows { wide * 0.6 } else { wide };
                let room = (wrap.unwrap_or(r.w) - wide).max(0.);
                let x = r.x + match align { Some(TextAlign::Center) => room / 2., Some(TextAlign::Right) => room, _ => 0. };
                flat(&Rect::new(x, r.y + (row as f64 + 0.5) * line - size * 0.3, wide, size * 0.6), [size * 0.1; 4], color, soft, window);
            }
        };
        let radii = Self::radii(n, &r);
        let shape = matches!(n.kind, NodeKind::Frame | NodeKind::Rect | NodeKind::Sticky | NodeKind::Ellipse | NodeKind::Polygon | NodeKind::Image);
        let zoom = self.camera.zoom;
        let outlines: Vec<Points> = match n.kind {
            _ if !shape => Vec::new(),
            NodeKind::Polygon => vec![shapes::node_polygon(n, &r)],
            NodeKind::Ellipse if shapes::arc(n).is_some() => outline::ring(n, &r, zoom),
            NodeKind::Ellipse => vec![outline::ellipse(&r, zoom)],
            _ => vec![outline::rounded(&r, radii, zoom)],
        };
        let outlines: Vec<Points> = outlines.into_iter().map(|outline| inside(turned(outline))).collect();
        if shape {
            let plain = matches!(n.kind, NodeKind::Polygon) || shapes::arc(n).is_some();
            let picture = n.src.as_deref().filter(|_| n.kind == NodeKind::Image).and_then(|src| self.pictures.get(src));
            let photo = cells(picture);
            let color = if n.kind == NodeKind::Image {
                photo.is_empty().then_some(absent(alpha))
            } else {
                ground_of(n).or_else(|| fill_of(n)).map(|fill| ink(&fill, alpha))
            }.map(|color| mixed(color, held.blend));
            if n.kind == NodeKind::Image || Self::covers(n) {
                for shadow in shapes::effective_shadows(n).iter().filter(|shadow| !shadow.inset && !plain) {
                    let color = mixed(ink(&shadow.color, alpha), held.blend);
                    flat(&r.translate(shadow.x, shadow.y).inflate(shadow.spread), radii, color, (shadow.blur / 2.).max(soft), window);
                }
            }
            if let Some(Picture::Ready(_, (wide, tall))) = picture {
                let on = shapes::picture_box(n, &r, *wide, *tall);
                let (across, down) = (on.w / CELLS as f64, on.h / CELLS as f64);
                for (at, color) in photo.into_iter().enumerate() {
                    let cell = Rect::new(on.x + (at % CELLS) as f64 * across, on.y + (at / CELLS) as f64 * down, across, down);
                    let round = turned(cell.corners().map(|corner| shapes::flipped(n, &r, corner)).to_vec());
                    let shown = outlines.iter().fold(round, |round, outline| outline::clip(&round, outline));
                    if let Some(path) = filled(&[here.points(&shown)]) {
                        window.paint_path(path, mixed(Hsla::from(color).opacity(alpha), held.blend));
                    }
                }
            } else if soft > 0. && !plain {
                if let Some(color) = color {
                    flat(&r, radii, color, soft, window);
                }
            } else if n.gradient.is_some() && held.blend.is_none() {
                here.shape(n, &r, outlines.clone(), turn, alpha, &cuts_here, window);
            } else if let Some(color) = color {
                let [r8, g8, b8, a8] = { let Rgba { r, g, b, a } = color.to_rgb(); [r, g, b, a].map(|c| (c.clamp(0., 1.) * 255.).round() as u8) };
                let n = Node { fill: Some(format!("#{r8:02X}{g8:02X}{b8:02X}{a8:02X}")), gradient: None, ..n.clone() };
                here.shape(&n, &r, outlines.clone(), turn, 1., &cuts_here, window);
            }
        }
        match n.kind {
            NodeKind::Text => words(&r, self.placed.wrap_width(n, &r), n.align, window, cx),
            NodeKind::Sticky => words(&sticky_inner(&r), self.placed.wrap_width(n, &r), n.align, window, cx),
            NodeKind::Rect | NodeKind::Ellipse | NodeKind::Polygon => {
                if let Some(inner) = shapes::label_box(n, &r, self.fonts) {
                    words(&inner, Some(inner.w), n.align.or(Some(TextAlign::Center)), window, cx);
                }
            }
            NodeKind::Icon => here.icon(n, &r, turn, alpha, window),
            NodeKind::Line | NodeKind::Path => here.line(n, &r, turn, alpha, &cuts_here, window, cx),
            _ => {}
        }
        if n.kind.holds_children() {
            let mut inner = held.clone();
            (inner.turn, inner.alpha, inner.soft) = (turn, alpha, soft);
            if own != 0. {
                inner.turns.insert(0, (r.cx(), r.cy(), own));
            }
            if n.kind == NodeKind::Frame && n.clip != Some(false) {
                inner.edges.extend(outlines.first().map(|outline| outline.iter().map(|(x, y)| (x + across, y + down)).collect::<Points>()));
            }
            self.scene.children(id).iter().for_each(|child| self.stood(child, &inner, cuts, window, cx));
        }
        if soft <= 0. && shape {
            here.edge(n, &outlines, n.stroke.as_deref(), n.stroke_width.unwrap_or(1.), alpha, window);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_colour_that_mixes_stands_as_it_will_look_on_the_ground_it_shows_on() {
        let over = |color: Hsla, under: f32| { let c = color.to_rgb(); [c.r, c.g, c.b].map(|of| of * c.a + under * (1. - c.a)) };
        let close = |a: [f32; 3], b: [f32; 3]| a.iter().zip(b).all(|(a, b)| (a - b).abs() < 0.02);
        let teal = ink("#30A0C0", 1.);
        let own = over(teal, 0.);
        let dark = mixed(teal, Some(Blend::Multiply));
        assert!(close(over(dark, 1.), own), "multiplied with white it is itself");
        assert!(over(dark, 0.).iter().zip(own).all(|(dark, own)| *dark < own), "and black under it shows through");
        let light = mixed(teal, Some(Blend::Screen));
        assert!(close(over(light, 0.), own));
        // A grey is right on both.
        let grey = ink("#808080", 1.);
        let (dark, light) = (mixed(grey, Some(Blend::Multiply)), mixed(grey, Some(Blend::Screen)));
        assert!(close(over(dark, 1.), over(grey, 0.)) && close(over(dark, 0.), [0.; 3]));
        assert!(close(over(light, 0.), over(grey, 0.)) && close(over(light, 1.), [1.; 3]));
        assert_eq!(mixed(teal, None), teal);
        assert_eq!(mixed(ink("#FFFFFF", 1.), Some(Blend::Multiply)).a, 0.);
    }
}

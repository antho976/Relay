//! What a layer does to more than its own shape: shadows cast and inner, a layer mixed or
//! softened as one piece, and glass.

use super::*;
use relay_bus::design::{Blend, Shadow, MAX_SHADOW_BLUR};
use relay_client::design::bounds::painted_bounds;
use tiny_skia::{BlendMode, IntRect, LineJoin, PixmapPaint, Stroke};

/// How a softened picture reads past its own edges: as nothing (a layer), or as more of what is
/// at the edge (what is behind glass goes on past the picture).
#[derive(Clone, Copy, PartialEq)]
enum Past {
    Clear,
    Same,
}

/// A blur of `px` as a Gaussian's sigma, `scale` picture px a page px.
fn sigma(px: f64, scale: f32) -> f32 {
    if px.is_finite() { px.clamp(0., MAX_SHADOW_BLUR) as f32 / 2. * scale } else { 0. }
}

/// How many px each side one box pass takes, three of them coming close to a Gaussian of `sigma`.
fn box_radius(sigma: f32) -> usize {
    ((((4. * sigma * sigma + 1.).sqrt() - 1.) / 2.).round() as usize).min(400)
}

/// Blurs `data` (`N` bytes a pixel, `w` pixels wide) inside `[x0, x1) x [y0, y1)` by three box
/// passes each way.
fn soften<const N: usize>(data: &mut [u8], w: usize, (x0, y0, x1, y1): (usize, usize, usize, usize), sigma: f32, past: Past) {
    let radius = box_radius(sigma);
    if radius == 0 || x1 <= x0 || y1 <= y0 {
        return;
    }
    let (cols, rows) = (x1 - x0, y1 - y0);
    let span = (2 * radius + 1) as u32;
    let mut from = vec![[0u8; N]; cols.max(rows)];
    // One line of `len` pixels in `from`, a running sum along it, each average handed to `put`.
    let pass = |from: &[[u8; N]], put: &mut dyn FnMut(usize, [u8; N])| {
        let len = from.len();
        let read = |i: isize| -> [u32; N] {
            let at = i.clamp(0, len as isize - 1);
            if past == Past::Clear && at != i { [0; N] } else { from[at as usize].map(u32::from) }
        };
        let mut sum = [0u32; N];
        for i in -(radius as isize)..=radius as isize {
            let px = read(i);
            for c in 0..N { sum[c] += px[c]; }
        }
        for i in 0..len {
            put(i, sum.map(|s| ((s + span / 2) / span) as u8));
            let (gone, next) = (read(i as isize - radius as isize), read((i + radius + 1) as isize));
            for c in 0..N { sum[c] = sum[c] + next[c] - gone[c]; }
        }
    };
    for _ in 0..3 {
        for y in y0..y1 {
            let row = &mut data[(y * w + x0) * N..(y * w + x1) * N];
            for (kept, px) in from.iter_mut().zip(row.as_chunks::<N>().0) { *kept = *px; }
            pass(&from[..cols], &mut |i, px| row[i * N..(i + 1) * N].copy_from_slice(&px));
        }
        for x in x0..x1 {
            for (kept, y) in from.iter_mut().zip(y0..y1) { kept.copy_from_slice(&data[(y * w + x) * N..(y * w + x + 1) * N]); }
            pass(&from[..rows], &mut |i, px| data[((y0 + i) * w + x) * N..((y0 + i) * w + x + 1) * N].copy_from_slice(&px));
        }
    }
}

/// `n`'s way of mixing with what is under it.
pub(super) fn mode(n: &Node) -> BlendMode {
    match n.blend.unwrap_or(Blend::Normal) {
        Blend::Normal => BlendMode::SourceOver,
        Blend::Multiply => BlendMode::Multiply,
        Blend::Screen => BlendMode::Screen,
        Blend::Overlay => BlendMode::Overlay,
        Blend::Darken => BlendMode::Darken,
        Blend::Lighten => BlendMode::Lighten,
        Blend::ColorDodge => BlendMode::ColorDodge,
        Blend::ColorBurn => BlendMode::ColorBurn,
        Blend::HardLight => BlendMode::HardLight,
        Blend::SoftLight => BlendMode::SoftLight,
        Blend::Difference => BlendMode::Difference,
        Blend::Exclusion => BlendMode::Exclusion,
        Blend::Hue => BlendMode::Hue,
        Blend::Saturation => BlendMode::Saturation,
        Blend::Color => BlendMode::Color,
        Blend::Luminosity => BlendMode::Luminosity,
    }
}

/// How far `n` blurs what is under it (`backdrop_blur`), as only a frame, rect or ellipse does.
pub(super) fn frost(n: &Node) -> Option<f64> {
    n.backdrop_blur.filter(|b| b.is_finite() && *b > 0. && matches!(n.kind, NodeKind::Frame | NodeKind::Rect | NodeKind::Ellipse))
}

/// `mask` less what `by` leaves out.
pub(super) fn within(mask: &mut Mask, by: &Mask) {
    for (m, c) in mask.data_mut().iter_mut().zip(by.data()) {
        *m = ((u16::from(*m) * u16::from(*c) + 127) / 255) as u8;
    }
}

impl Painter<'_> {
    /// `path` as a mask over the picture, inside `clip`.
    pub(super) fn inside(&self, path: &tiny_skia::Path, t: Transform, clip: Option<&Mask>) -> Option<Mask> {
        let mut mask = Mask::new(self.pix.width(), self.pix.height())?;
        mask.fill_path(path, FillRule::Winding, true, t);
        if let Some(clip) = clip {
            within(&mut mask, clip);
        }
        Some(mask)
    }

    /// Whether a child of `id` mixes with what is under it in here, so that `id` is one piece first.
    pub(super) fn mixes(&self, id: &str) -> bool {
        !self.alone && self.shot.scene.children(id).iter().any(|child| self.shot.scene.node(child).is_some_and(|n| !n.is_hidden() && (mode(n) != BlendMode::SourceOver || frost(n).is_some())))
    }

    /// The part of the picture `id` can paint: `x, y, w, h` in its px, `None` when it paints none
    /// of it. All of it while things move, since what it holds may be anywhere then.
    fn reach(&self, id: &str, parent: Transform) -> Option<IntRect> {
        let (w, h) = (self.pix.width(), self.pix.height());
        let whole = IntRect::from_xywh(0, 0, w, h);
        if self.shot.poses.is_some() {
            return whole;
        }
        let b = painted_bounds(self.shot.scene, self.shot.placed, self.shot.fonts, id)?;
        let Some(b) = tiny_skia::Rect::from_ltrb(b.x as f32, b.y as f32, b.right() as f32, b.bottom() as f32).and_then(|b| b.transform(parent)) else { return whole };
        let (x0, y0) = ((b.left() - 2.).floor().clamp(0., w as f32), (b.top() - 2.).floor().clamp(0., h as f32));
        let (x1, y1) = ((b.right() + 2.).ceil().clamp(0., w as f32), (b.bottom() + 2.).ceil().clamp(0., h as f32));
        IntRect::from_ltrb(x0 as i32, y0 as i32, x1 as i32, y1 as i32)
    }

    /// `n` and what it holds painted as one piece, then softened, mixed and faded as one.
    pub(super) fn apart(&mut self, n: &Node, r: &Rect, alpha: f32, (parent, t): (Transform, Transform), clip: Option<&Mask>) {
        let Some(at) = self.reach(&n.id, parent) else { return };
        let Some(pix) = Pixmap::new(at.width(), at.height()) else { return };
        let under = std::mem::replace(&mut self.pix, pix);
        self.looks(n, r, 1., t.post_translate(-at.x() as f32, -at.y() as f32), None);
        let mut drawn = std::mem::replace(&mut self.pix, under);
        let soft = sigma(n.blur.unwrap_or(0.), self.scale());
        if soft > 0. {
            let (w, h) = (drawn.width() as usize, drawn.height() as usize);
            soften::<4>(drawn.data_mut(), w, (0, 0, w, h), soft, Past::Clear);
        }
        let paint = PixmapPaint { opacity: alpha, blend_mode: mode(n), quality: FilterQuality::Nearest };
        self.pix.draw_pixmap(at.x(), at.y(), drawn.as_ref(), &paint, Transform::identity(), clip);
    }

    /// What is under `n` so far, blurred inside its outline.
    pub(super) fn glass(&mut self, n: &Node, path: &tiny_skia::Path, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let soft = sigma(frost(n).unwrap_or(0.), self.scale());
        let Some(b) = path.clone().transform(t).map(|p| p.bounds()).filter(|_| soft > 0.) else { return };
        // Enough round it that what is just outside runs in under the glass.
        let (w, h, reach) = (self.pix.width() as f32, self.pix.height() as f32, soft * 3. + 2.);
        let (x0, y0) = ((b.left() - reach).floor().clamp(0., w), (b.top() - reach).floor().clamp(0., h));
        let (x1, y1) = ((b.right() + reach).ceil().clamp(0., w), (b.bottom() + reach).ceil().clamp(0., h));
        let Some(at) = IntRect::from_ltrb(x0 as i32, y0 as i32, x1 as i32, y1 as i32) else { return };
        let Some(mut under) = self.pix.clone_rect(at) else { return };
        let (uw, uh) = (under.width() as usize, under.height() as usize);
        soften::<4>(under.data_mut(), uw, (0, 0, uw, uh), soft, Past::Same);
        let Some(mask) = self.inside(path, t, clip) else { return };
        self.pix.draw_pixmap(at.x(), at.y(), under.as_ref(), &PixmapPaint { opacity: alpha, ..Default::default() }, Transform::identity(), Some(&mask));
    }

    /// A node's outer shadows: its shape's mask, moved, grown by the spread, blurred and laid
    /// down in the shadow's colour. A box or circle seen through shows no shadow through itself,
    /// as in CSS.
    #[allow(clippy::too_many_arguments)]
    pub(super) fn shadows(&mut self, n: &Node, r: &Rect, boxed: Option<[f64; 4]>, path: Option<&tiny_skia::Path>, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let list = shapes::effective_shadows(n);
        let Some(path) = path.filter(|_| list.iter().any(|s| !s.inset)) else { return };
        let hollow = matches!(n.kind, NodeKind::Frame | NodeKind::Rect | NodeKind::Sticky | NodeKind::Ellipse) && shapes::arc(n).is_none() && !self.covers(n);
        let around = if hollow {
            let Some(mut mask) = self.inside(path, t, None) else { return };
            mask.invert();
            if let Some(clip) = clip { within(&mut mask, clip); }
            Some(mask)
        } else {
            None
        };
        for shadow in list.iter().filter(|s| !s.inset) {
            let (grown, band) = spread(r, boxed, path, shadow.spread);
            if let Some(grown) = grown {
                self.cast(&grown, band.as_ref().map(|band| (band, shadow.spread > 0.)), shadow, alpha, t, around.as_ref().or(clip));
            }
        }
    }

    /// Whether `n`'s own fill hides whatever is under it.
    fn covers(&self, n: &Node) -> bool {
        let solid = |color: &str| parse_color(color).is_some_and(|c| c[3] == 255);
        match &n.gradient {
            Some(g) => !g.stops.is_empty() && g.stops.iter().all(|s| solid(&s.color)),
            None => fill_of(n).is_some_and(|f| solid(&f)),
        }
    }

    /// `path`'s shadow; `band`, a stretch along its edge, joined to it (true) or taken off it.
    pub(super) fn cast(&mut self, path: &tiny_skia::Path, band: Option<(&tiny_skia::Path, bool)>, shadow: &Shadow, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let Some(color) = ink(&shadow.color, alpha) else { return };
        let moved = t.pre_translate(shadow.x as f32, shadow.y as f32);
        if !moved.is_finite() {
            return;
        }
        let soft = sigma(shadow.blur, self.scale());
        let Some(bounds) = band.filter(|(_, more)| *more).map_or(path, |(band, _)| band).clone().transform(moved).map(|p| p.bounds()) else { return };
        let Some(area) = self.around(&bounds, soft) else { return };
        let Some(mut mask) = Mask::new(self.pix.width(), self.pix.height()) else { return };
        mask.fill_path(path, FillRule::Winding, true, moved);
        match band {
            Some((band, true)) => mask.fill_path(band, FillRule::Winding, true, moved),
            Some((band, false)) => {
                let Some(mut off) = self.inside(band, moved, None) else { return };
                off.invert();
                within(&mut mask, &off);
            }
            None => {}
        }
        let w = mask.width() as usize;
        soften::<1>(mask.data_mut(), w, area, soft, Past::Clear);
        if let Some(clip) = clip {
            within(&mut mask, clip);
        }
        self.lay(&mask, area, color);
    }

    /// A node's inner shadows, over its fill: what is outside its shape, moved, blurred and kept
    /// inside it.
    #[allow(clippy::too_many_arguments)]
    pub(super) fn inner_shadows(&mut self, n: &Node, r: &Rect, boxed: Option<[f64; 4]>, path: &tiny_skia::Path, alpha: f32, t: Transform, clip: Option<&Mask>) {
        for shadow in shapes::effective_shadows(n).iter().filter(|s| s.inset) {
            let Some(color) = ink(&shadow.color, alpha) else { continue };
            let moved = t.pre_translate(shadow.x as f32, shadow.y as f32);
            let soft = sigma(shadow.blur, self.scale());
            let Some(bounds) = path.clone().transform(t).map(|p| p.bounds()) else { continue };
            let Some(area) = self.around(&bounds, soft).filter(|_| moved.is_finite()) else { continue };
            // The hole light comes through: the shape, smaller by the spread.
            let Some(mut mask) = Mask::new(self.pix.width(), self.pix.height()) else { return };
            let (hole, band) = spread(r, boxed, path, -shadow.spread);
            if let Some(hole) = hole {
                mask.fill_path(&hole, FillRule::Winding, true, moved);
            }
            if let Some(band) = band {
                if shadow.spread < 0. {
                    mask.fill_path(&band, FillRule::Winding, true, moved);
                } else {
                    let Some(mut off) = self.inside(&band, moved, None) else { return };
                    off.invert();
                    within(&mut mask, &off);
                }
            }
            let w = mask.width() as usize;
            soften::<1>(mask.data_mut(), w, area, soft, Past::Clear);
            mask.invert();
            let Some(shape) = self.inside(path, t, clip) else { return };
            within(&mut mask, &shape);
            self.lay(&mask, area, color);
        }
    }

    /// The picture's px a shape of `bounds` reaches softened by `soft`: `x0, y0, x1, y1`.
    fn around(&self, bounds: &tiny_skia::Rect, soft: f32) -> Option<(usize, usize, usize, usize)> {
        let (w, h, reach) = (self.pix.width() as f32, self.pix.height() as f32, soft * 3. + 2.);
        let (x0, y0) = ((bounds.left() - reach).floor().clamp(0., w) as usize, (bounds.top() - reach).floor().clamp(0., h) as usize);
        let (x1, y1) = ((bounds.right() + reach).ceil().clamp(0., w) as usize, (bounds.bottom() + reach).ceil().clamp(0., h) as usize);
        (x1 > x0 && y1 > y0).then_some((x0, y0, x1, y1))
    }

    fn lay(&mut self, mask: &Mask, (x0, y0, x1, y1): (usize, usize, usize, usize), color: tiny_skia::Color) {
        if let Some(area) = tiny_skia::Rect::from_ltrb(x0 as f32, y0 as f32, x1 as f32, y1 as f32) {
            self.pix.fill_rect(area, &solid(color), Transform::identity(), Some(mask));
        }
    }

    /// A text's glow or shadow: its words' outlines cast.
    pub(super) fn text_shadows(&mut self, n: &Node, r: &Rect, alpha: f32, t: Transform, clip: Option<&Mask>) {
        let list = shapes::effective_shadows(n);
        if list.is_empty() {
            return;
        }
        let Some(all) = self.outlines(n, r) else { return };
        // Hollow letters cast what is drawn of them: their outline.
        let hollow = n.gradient.is_none() && n.runs.is_none() && ink(&text_color(self.shot.scene, n), 1.).is_none();
        let pen = strokes::pen(n, n.stroke_width.unwrap_or(1.) * 2.).filter(|_| hollow && n.stroke.is_some());
        let all = pen.and_then(|pen| all.stroke(&pen, 1.)).unwrap_or(all);
        for shadow in &list {
            self.cast(&all, None, shadow, alpha, t, clip);
        }
    }

    /// The outlines of a text's letters where they are drawn.
    pub(super) fn outlines(&self, n: &Node, r: &Rect) -> Option<tiny_skia::Path> {
        let shaped = self.shot.fonts.shape(n, self.shot.placed.wrap_width(n, r))?;
        let mut pb = PathBuilder::new();
        let box_w = self.shot.placed.wrap_width(n, r).unwrap_or(r.w) as f32;
        for line in &shaped.lines {
            let dx = shift(n.align, box_w, line.w);
            for (_, path) in &line.paths {
                if let Some(moved) = path.clone().transform(Transform::from_translate(r.x as f32 + dx, r.y as f32)) {
                    pb.push_path(&moved);
                }
            }
        }
        pb.finish()
    }
}

/// `pic` with its colours put through `matrix` (`Adjust::matrix`), what is clear left clear.
pub(crate) fn toned(pic: &Pixmap, matrix: &[[f64; 4]; 3]) -> Pixmap {
    let mut out = pic.clone();
    let m = matrix.map(|row| row.map(|v| v as f32));
    for px in out.data_mut().as_chunks_mut::<4>().0 {
        // Premultiplied: a share of the colour is a share of what is there, what is added a share of how much is.
        let [r, g, b, a] = px.map(f32::from);
        for (c, row) in m.iter().enumerate() {
            px[c] = (row[0] * r + row[1] * g + row[2] * b + row[3] * a).round().clamp(0., a) as u8;
        }
    }
    out
}

/// A shape grown by `by` px (shrunk by a negative one): a box as a box with its corners following,
/// any other as itself and the band along its edge to join or take off.
fn spread(r: &Rect, boxed: Option<[f64; 4]>, path: &tiny_skia::Path, by: f64) -> (Option<tiny_skia::Path>, Option<tiny_skia::Path>) {
    if !by.is_finite() || by == 0. {
        return (Some(path.clone()), None);
    }
    match boxed {
        Some(radii) => (rounded(&r.inflate(by), radii.map(|v| if v > 0. { (v + by).max(0.) } else { 0. })), None),
        None => {
            let pen = Stroke { width: by.abs() as f32 * 2., line_join: LineJoin::Round, ..Stroke::default() };
            (Some(path.clone()), path.stroke(&pen, 1.))
        }
    }
}

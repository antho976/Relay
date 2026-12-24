//! What makes a tube round two legs a pair of trousers: pockets that open on a curve from the waistband to the side seam, a
//! fly, a yoke across the back and loops for a belt. All are laid out round the hips, by the way a place faces from their
//! middle and how far under the waist it is, so they come out alike on any body.

use super::*;

/// The hips a garment goes round.
pub(super) struct Hips {
    mid: V3,
    size: f32,
    /// The waist's line, by the way each of it faces.
    waist: Vec<(f32, f32)>,
}

impl Hips {
    pub(super) fn new(s: &Sheet, body: &Body) -> Result<Hips, String> {
        let (l, r) = (body.bone("thigh_l")?, body.bone("thigh_r")?);
        let mid = mul(add(l, r), 0.5);
        let mut h = Hips { mid, size: body.size()?, waist: Vec::new() };
        h.waist = lines(s.l.pattern, "waist").into_iter().flatten().map(|p| (h.way(p), p[2])).collect();
        h.waist.sort_by(|a, b| a.0.total_cmp(&b.0));
        if h.waist.len() < 4 { return Err("a fly, a yoke, loops and front pockets hang from a waist, and this garment has none".into()) }
        Ok(h)
    }

    /// Which way a place faces from the middle: 0 in front, half a turn behind, more than 0 on the wearer's left.
    fn way(&self, p: V3) -> f32 { (p[0] - self.mid[0]).atan2(self.mid[1] - p[1]) }

    fn out(&self, p: V3) -> f32 { (p[0] - self.mid[0]).hypot(p[1] - self.mid[1]) }

    /// How far a place is under the waist.
    fn under(&self, p: V3) -> f32 {
        let (a, n) = (self.way(p), self.waist.len());
        let i = self.waist.partition_point(|w| w.0 < a);
        let (l, r) = (self.waist[(i + n - 1) % n], self.waist[i % n]);
        let k = ((a - l.0) / (r.0 - l.0)).clamp(0., 1.);
        l.1 + (r.1 - l.1) * if k.is_finite() { k } else { 0. } - p[2]
    }

    /// The piece of cloth that faces one way so far under the waist.
    fn piece(&self, s: &Sheet, way: f32, under: f32, what: &str) -> Result<u32, String> {
        let d = [way.sin(), -way.cos(), 0.];
        let z = self.waist.iter().map(|w| w.1).sum::<f32>() / self.waist.len() as f32 - under;
        let from = add([self.mid[0], self.mid[1], z], d);
        s.hit(from, mul(d, -1.)).map(|h| s.piece[h.tri]).ok_or_else(|| format!("there is nothing of the garment where its {what} goes"))
    }
}

/// A patch of one piece from the triangles near, cut by each of `sides`, which are over 0 on it, and lifted.
fn patch(s: &Sheet, piece: u32, sides: &[&dyn Fn(V3) -> f32], steps: &[f32], lift: &dyn Fn(V3, f32) -> f32) -> Option<Mesh> {
    let near = |t: usize| s.piece[t] == piece && { let p = s.tris[t].map(|v| s.l.sheet.positions[v as usize]); let long = (0..3).map(|k| len(sub(p[k], p[(k + 1) % 3]))).fold(0., f32::max); sides.iter().all(|e| p.iter().any(|q| e(*q) > -long)) };
    let mut p = Patch::of(s.l, &s.n, &near);
    for e in sides { p.cut(&|at, _| e(at), true) }
    for d in steps { for e in sides { p.cut(&|at, _| e(at) - d, false) } }
    let within = |at: V3| sides.iter().map(|e| e(at)).fold(f32::MAX, f32::min);
    p.lift(&|at, _| lift(at, within(at)));
    (!p.tris.is_empty()).then(|| p.mesh(s.l.t))
}

/// The cloth by the opening of a front pocket, turned in along a curve from the waist to the side seam and sewn twice.
pub(super) fn pockets(s: &Sheet, h: &Hips, high: f32) -> Result<Vec<Mesh>, String> {
    let mut out = Vec::new();
    for side in [1f32, -1.] {
        let piece = h.piece(s, 0.6 * side, 0.09 * h.size, "front pocket")?;
        // Where the front ends, at the side.
        let of: Vec<V3> = s.tris.iter().zip(&s.piece).filter(|(_, p)| **p == piece).flat_map(|(t, _)| t.map(|v| s.l.sheet.positions[v as usize])).filter(|p| (0.03..0.2).contains(&(h.under(*p) / h.size))).collect();
        let seam = of.iter().map(|p| h.way(*p) * side).fold(0f32, f32::max).min(2.2);
        let far = of.iter().filter(|p| h.way(**p) * side > seam - 0.15).map(|p| h.out(*p)).fold(0f32, f32::max).max(0.05);
        let (a, b, w) = (0.105 * h.size, 0.125 * h.size, 0.017 * h.size);
        let from = |p: V3| -> f32 {
            let (u, v) = (((seam - h.way(p) * side) * far).max(0.) / a, h.under(p).max(0.) / b);
            let q = u.hypot(v).max(1e-3);
            (q - 1.) / (u / (q * a)).hypot(v / (q * b)).max(1e-3)
        };
        let (near, past) = (|p: V3| from(p), |p: V3| w - from(p));
        out.extend(patch(s, piece, &[&near, &past], &[s.edge], &|p, _| {
            let d = from(p);
            // It gapes a little: the hand goes in there.
            high * 0.8 * rounded(d, s.edge) * ((w - d) / (w * 0.4)).clamp(0., 1.) + 0.0016 * h.size * (1. - d / w).clamp(0., 1.)
        }));
    }
    Ok(out)
}

/// The flap over the zip, on the wearer's left, sewn down along a line that bends in at its foot.
pub(super) fn fly(s: &Sheet, h: &Hips, high: f32) -> Result<Vec<Mesh>, String> {
    let piece = h.piece(s, 0.12, 0.07 * h.size, "fly")?;
    let (w, long, turn) = (0.036 * h.size, 0.165 * h.size, 0.06 * h.size);
    let side = |p: V3| {
        let (x, down) = (p[0] - h.mid[0], h.under(p) - (long - turn));
        if down <= 0. { w - x } else { let (u, v) = (x.max(0.) / w, down / turn); let q = u.hypot(v).max(1e-3); (1. - q) / (u / (q * w)).hypot(v / (q * turn)).max(1e-3) }
    };
    Ok(patch(s, piece, &[&side], &[s.edge], &|_, d| high * 0.6 * rounded(d, s.edge)).into_iter().collect())
}

/// The cloth across the back over a seam that comes to a point in the middle.
pub(super) fn yoke(s: &Sheet, h: &Hips, high: f32) -> Result<Vec<Mesh>, String> {
    let mut out = Vec::new();
    for side in [1f32, -1.] {
        let piece = h.piece(s, (PI - 0.35) * side, 0.06 * h.size, "yoke")?;
        let above = |p: V3| h.size * (0.092 - 0.030 * ((PI - h.way(p).abs()) / 1.3).clamp(0., 1.)) - h.under(p);
        out.extend(patch(s, piece, &[&above], &[s.edge], &|_, d| high * 0.4 * rounded(d, s.edge)));
    }
    Ok(out)
}

/// Strips at the waist that a belt goes through, wide enough to stand over it.
pub(super) fn loops(s: &Sheet, body: &Body, h: &Hips, high: f32) -> Result<Vec<Mesh>, String> {
    let w = 0.036 * h.size;
    // As the outside of a belt goes.
    let ring = round(s, body, w, high + 0.0066)?;
    let off = s.uv.iter().map(|u| u[0]).fold(f32::MIN, f32::max) + 2.;
    [0.62f32, 1.55, 2.45, PI, -2.45, -1.55, -0.62].iter().enumerate().map(|(i, way)| {
        let near = |p: V3| { let d = (h.way(p) - way).abs(); d.min(2. * PI - d) };
        let k = (0..ring.len()).min_by(|a, b| near(ring[*a][1]).total_cmp(&near(ring[*b][1]))).unwrap_or(0);
        let [low, mid, top] = ring[k];
        let out = { let d = sub(mid, h.mid); unit([d[0], d[1], 0.]) };
        let x = cross([0., 0., 1.], out);
        let at = |p: V3, dz: f32| -> Option<V3> { let q = s.nearest([p[0], p[1], p[2] + dz])?; let (n, half) = s.out(&q); Some(add(q.at, mul(n, half + high + 0.0006))) };
        let line: Vec<V3> = [at(low, -0.016), at(low, -0.0085), Some(add(low, [0., 0., -0.004])), Some(low), Some(mid), Some(top), Some(add(top, [0., 0., 0.003])), at(top, 0.006), at(top, 0.010)].into_iter().flatten().collect();
        let (half, n) = (0.0055 * h.size, line.len());
        let far: Vec<f32> = std::iter::once(0.).chain(line.windows(2).scan(0., |s, e| { *s += len(sub(e[1], e[0])); Some(*s) })).collect();
        let grid: Vec<V3> = line.iter().flat_map(|p| [-half, 0., half].map(|d| add(*p, mul(x, d)))).collect();
        let (mut tris, mut uv) = (Vec::new(), Vec::new());
        for r in 0..n - 1 { for c in 0..2 {
            let q = [(r, c), (r, c + 1), (r + 1, c + 1), (r + 1, c)];
            for t in [[0, 1, 2], [0, 2, 3]] {
                tris.push(t.map(|i: usize| (q[i].0 * 3 + q[i].1) as u32));
                uv.extend(t.map(|c: usize| [off + 0.1 * i as f32 + q[c].1 as f32 * half, far[q[c].0]]));
            }
        } }
        let mut m = Mesh::from_triangles(grid, &tris);
        m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
        let mut o = super::super::thick(&m, high * 0.9, &[], false, 0.);
        let faces = o.faces();
        o.set_layer("worn", Domain::Face, Data::U32(Arc::new(vec![1; faces])));
        Ok(o)
    }).collect()
}

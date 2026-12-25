//! What tells who wears a coat: epaulettes, a sash, a sword belt across the chest, lace down its front edges. Each is made of a stuff
//! of its own and lies on the garment as that fell, drawn taut over what stands out furthest, as buttons and a belt do.

use super::*;

/// What may be put on a garment beside it, by name.
pub const WORDS: &[&str] = &["facing", "lace", "epaulettes", "cords", "baldric", "plate", "sash", "braces", "lacing", "underskirt", "patches"];

/// The garment without its sleeves, for what goes round the trunk; or all of it, for what lies on a shoulder. `over`: what is sewn
/// on it, collar and lapels and pockets, which stand out further than its sheet.
struct On<'a> { s: &'a Sheet<'a>, tree: Bvh, of: Vec<usize>, over: Option<Bvh> }

impl<'a> On<'a> {
    fn new(s: &'a Sheet<'a>, trim: Option<&Trim>, files: &Files, trunk: bool) -> Result<On<'a>, String> {
        let p = s.l.pattern;
        let mut arm = vec![false; p.at.len()];
        if trunk { p.arms.iter().for_each(|v| arm[*v as usize] = true) }
        // The sheet may be thinner than the cloth fell: which of its faces are a sleeve's is known by what lies there.
        let own = Bvh::new(p.tris.iter().map(|t| t.map(|v| p.at[v as usize].map(|x| x as f32))).collect());
        let corners = |t: &usize| s.tris[*t].map(|v| s.l.sheet.positions[v as usize]);
        let of: Vec<usize> = (0..s.tris.len()).filter(|t| { let [a, b, c] = corners(t); !trunk || own.nearest(mul(add(add(a, b), c), 1. / 3.), 0.05).is_none_or(|(_, _, k)| !p.tris[k as usize].iter().all(|v| arm[*v as usize])) }).collect();
        // Cuffs are the arms'.
        let sewn = trim.map(|t| add_all(&Trim { faced: false, outfit: Vec::new(), cuffs: if trunk { 0. } else { t.cuffs }, ..t.clone() }, s.l, files)).transpose()?.flatten();
        Ok(On { s, tree: Bvh::new(of.iter().map(corners).collect()), of, over: sewn.map(|m| Bvh::of(&m)) })
    }

    /// The way out of it by a place, and how far that is off its outer side.
    fn look(&self, p: V3) -> Option<(V3, f32)> {
        let (_, c, t) = self.tree.nearest(p, 0.2)?;
        let (n, half) = self.s.out(&self.s.place(self.of[t as usize], c));
        Some((n, dot(sub(p, c), n) - half))
    }

    /// Never nearer to it than `off`.
    fn clear(&self, p: V3, off: f32) -> V3 { match self.look(p) { Some((n, d)) if d < off => add(p, mul(n, (off - d).min(0.03))), _ => p } }

    /// Nor to what is sewn on it, seen from `out`.
    fn above(&self, p: V3, out: V3, off: f32) -> V3 {
        let p = self.clear(p, off);
        const HIGH: f32 = 0.035;
        match self.over.as_ref().and_then(|o| o.ray(add(p, mul(out, HIGH)), mul(out, -1.), HIGH + off)) { Some(h) => add(p, mul(out, HIGH + off - h.t)), None => p }
    }
}

/// Meshes of one stuff side by side on their flat cloth.
#[derive(Default)]
pub(in crate::cloth) struct Made { pub(in crate::cloth) mesh: Option<Mesh>, off: f32 }

impl Made {
    /// From so far along the flat cloth on: what is before that is another's.
    pub(in crate::cloth) fn from(off: f32) -> Made { Made { mesh: None, off } }

    fn put(&mut self, m: Mesh, wide: f32) { self.off += wide + 0.02; match &mut self.mesh { Some(a) => a.append(&m), None => self.mesh = Some(m) } }

    /// A grid of places as cloth `t` thick, `out` the way its good side is at its middle.
    pub(in crate::cloth) fn sheet(&mut self, g: &[Vec<V3>], t: f32, out: V3) {
        let (n, k) = (g.len(), g[0].len());
        let far = |l: Vec<V3>| -> Vec<f32> { std::iter::once(0.).chain(l.windows(2).scan(0., |s, e| { *s += len(sub(e[1], e[0])); Some(*s) })).collect() };
        let (down, across) = (far(g.iter().map(|l| l[k / 2]).collect()), far(g[n / 2].clone()));
        let (a, b) = (sub(g[n / 2][k - 1], g[n / 2][0]), sub(g[(n / 2 + 1).min(n - 1)][k / 2], g[n / 2 - 1][k / 2]));
        let turn = dot(cross(b, a), out) < 0.;
        // What goes all round is one piece, with no edge where it ends.
        let whole = g[0].iter().zip(&g[n - 1]).all(|(a, b)| len(sub(*a, *b)) < 1e-6);
        let row = |i: usize| if whole && i == n - 1 { 0 } else { i };
        let (mut tris, mut uv) = (Vec::new(), Vec::new());
        for i in 0..n - 1 { for j in 0..k - 1 {
            let q = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)];
            for c in if turn { [[0, 2, 1], [0, 3, 2]] } else { [[0, 1, 2], [0, 2, 3]] } {
                tris.push(c.map(|c: usize| (row(q[c].0) * k + q[c].1) as u32));
                uv.extend(c.map(|c| [self.off + if turn { -across[q[c].1] + across[k - 1] } else { across[q[c].1] }, down[q[c].0]]));
            }
        } }
        let mut m = Mesh::from_triangles(g.iter().take(if whole { n - 1 } else { n }).flatten().copied().collect(), &tris);
        m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
        self.put(finished(super::super::thick(&m, t, &[], false, 0.)), across[k - 1]);
    }

    /// A round cord through places, `r` thick at each.
    fn tube(&mut self, l: &[V3], r: &dyn Fn(usize) -> f32, sides: usize) {
        let n = l.len();
        let mut at: Vec<V3> = Vec::with_capacity(n * sides + 2);
        let mut x = { let d = unit(sub(l[1], l[0])); unit(cross(d, if d[2].abs() < 0.8 { [0., 0., 1.] } else { [1., 0., 0.] })) };
        let mut far = vec![0f32];
        for i in 0..n {
            let d = unit(sub(l[(i + 1).min(n - 1)], l[i.saturating_sub(1)]));
            x = unit(sub(x, mul(d, dot(x, d))));
            let y = cross(d, x);
            for k in 0..sides { let (s, c) = (TAU * k as f32 / sides as f32).sin_cos(); at.push(add(l[i], add(mul(x, c * r(i)), mul(y, s * r(i))))) }
            if i > 0 { far.push(far[i - 1] + len(sub(l[i], l[i - 1]))) }
        }
        let round = TAU * r(n / 2);
        let id = |i: usize, k: usize| (i * sides + k % sides) as u32;
        let (mut tris, mut uv) = (Vec::new(), Vec::new());
        for i in 0..n - 1 { for k in 0..sides {
            let q = [(i, k), (i, k + 1), (i + 1, k + 1), (i + 1, k)];
            for c in [[0, 1, 2], [0, 2, 3]] { tris.push(c.map(|c: usize| id(q[c].0, q[c].1))); uv.extend(c.map(|c| [self.off + round * q[c].1 as f32 / sides as f32, far[q[c].0]])) }
        } }
        for (i, turn) in [(0, true), (n - 1, false)] { for k in 1..sides - 1 { let c = if turn { [0, k + 1, k] } else { [0, k, k + 1] }; tris.push(c.map(|k| id(i, k))); uv.extend(c.map(|k| [self.off + round * k as f32 / sides as f32, far[i]])) } }
        let mut m = Mesh::from_triangles(at, &tris);
        m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
        let f = m.faces();
        for (name, x) in [("wear", 0.), ("inner", 0.), ("soft", 1.), (crate::tex::sewn::SEWN, crate::tex::sewn::WHOLE)] { m.set_layer(name, Domain::Face, Data::F32(Arc::new(vec![x; f]))) }
        self.put(finished(m), round);
    }
}

/// It is no part of what hides skin or lets it through.
fn finished(mut m: Mesh) -> Mesh { let n = m.faces(); m.set_layer("worn", Domain::Face, Data::U32(Arc::new(vec![1; n]))); m }

/// A strip round the garment in a plane by `o` that looks along `way`, `w` wide and `off` from it: the places across it at each step
/// round, from its front to the wearer's left, and the way out there.
fn girth(on: &On, o: V3, way: V3, w: f32, off: f32, across: usize) -> Result<Vec<(Vec<V3>, V3)>, String> {
    let (y, s) = ([0f32, 1., 0.], on.s);
    let x = unit(cross(y, way));
    let mut pts: Vec<[f64; 2]> = Vec::new();
    for t in &on.of {
        let v = s.tris[*t].map(|v| s.l.sheet.positions[v as usize]);
        for i in 0..3 {
            let (p, q) = (v[i], v[(i + 1) % 3]);
            // All that its width goes over, so that both its edges lie clear.
            for h in [-w * 0.3, 0., w * 0.3] {
                let (a, b) = (dot(sub(p, o), way) - h, dot(sub(q, o), way) - h);
                if (a > 0.) != (b > 0.) { let c = sub(lerp(p, q, a / (a - b)), o); pts.push([dot(c, x) as f64, c[1] as f64]) }
            }
        }
    }
    if pts.len() < 8 { return Err("there is nothing of the garment there for a sash or a belt to go round".into()) }
    let l = crate::cloth::wear::hull(pts);
    let n = l.len();
    let i = (0..n).min_by(|a, b| { let y = |i: usize| (l[i][1] + l[(i + 1) % n][1]) / 2. + (l[i][0] + l[(i + 1) % n][0]).abs() * 0.2; y(*a).total_cmp(&y(*b)) }).unwrap_or(0);
    let mut at: Vec<V3> = (0..=n).map(|k| l[(i + 1 + k) % n]).map(|q| add(o, add(mul(x, q[0] as f32), [0., q[1] as f32, 0.]))).collect();
    const M: usize = 84;
    let far: Vec<f32> = std::iter::once(0.).chain(at.windows(2).scan(0., |s, e| { *s += len(sub(e[1], e[0])); Some(*s) })).collect();
    at = (0..M).map(|i| { let d = far[n] * i as f32 / M as f32; let k = far.partition_point(|f| *f <= d).clamp(1, n); lerp(at[k - 1], at[k], (d - far[k - 1]) / (far[k] - far[k - 1]).max(1e-9)) }).collect();
    for _ in 0..4 { at = (0..M).map(|i| mul(add(add(at[(i + M - 1) % M], mul(at[i], 2.)), at[(i + 1) % M]), 0.25)).collect() }
    let along: Vec<V3> = (0..M).map(|i| unit(sub(at[(i + 1) % M], at[(i + M - 1) % M]))).collect();
    // Out by the way it goes round, leaning as the cloth under it does.
    let mut out: Vec<V3> = (0..M).map(|i| { let o = unit(cross(along[i], way)); unit(add(o, on.look(at[i]).map_or(o, |l| if dot(l.0, o) > 0.3 { l.0 } else { o }))) }).collect();
    for _ in 0..8 { out = (0..M).map(|i| unit(add(add(out[(i + M - 1) % M], mul(out[i], 2.)), out[(i + 1) % M]))).collect() }
    let mut g: Vec<Vec<V3>> = (0..M).map(|i| { let up = unit(cross(out[i], along[i])); (0..across).map(|k| add(at[i], add(mul(up, w * (k as f32 / (across - 1) as f32 - 0.5)), mul(out[i], off)))).collect() }).collect();
    for _ in 0..5 {
        g.iter_mut().zip(&out).for_each(|(r, o)| r.iter_mut().for_each(|p| *p = on.above(*p, *o, off)));
        let was = g.clone();
        for i in 0..M { for k in 0..across { g[i][k] = lerp(was[i][k], mul(add(was[(i + 1) % M][k], was[(i + M - 1) % M][k]), 0.5), 0.5) } }
    }
    // Out where it must be, and beside that as far as a strap bends: not a step.
    let mut lift: Vec<Vec<f32>> = g.iter().zip(&out).map(|(r, o)| r.iter().map(|p| len(sub(on.above(*p, *o, off), *p))).collect()).collect();
    for _ in 0..6 { let was = lift.clone(); for i in 0..M { for k in 0..across { lift[i][k] = was[i][k].max((was[(i + 1) % M][k] + was[(i + M - 1) % M][k]) * 0.46).max(was[i][k.saturating_sub(1)] * 0.9).max(was[i][(k + 1).min(across - 1)] * 0.9) } } }
    for ((r, o), l) in g.iter_mut().zip(&out).zip(&lift) { for (p, l) in r.iter_mut().zip(l) { *p = add(*p, mul(*o, *l)) } }
    Ok(g.into_iter().zip(out).collect())
}

fn closed(g: &[(Vec<V3>, V3)]) -> Vec<Vec<V3>> { g.iter().chain(g.first()).map(|r| r.0.clone()).collect() }

/// Where a shoulder belt goes: over the wearer's right shoulder to the left hip.
fn slung(s: &Sheet, body: &Body) -> Result<(V3, V3), String> {
    let (k, neck, arm, hip) = (body.size()?, body.bone("neck_01")?, body.bone("upperarm_r")?, body.bone("pelvis")?);
    // Beside the neck, or further out or back where its neckline is wide.
    let top = [0.60f32, 0.72, 0.84].iter().flat_map(|x| [0f32, 0.02, -0.02, 0.045].map(|y| [neck[0] + (arm[0] - neck[0]) * x, (neck[1] + arm[1]) / 2. + y * k, neck[2] + 0.4 * k.max(1.)]))
        .find_map(|p| s.hit(p, [0., 0., -1.]).filter(|h| h.at[2] > arm[2] - 0.05 * k)).ok_or("there is no shoulder of the garment for a sword belt")?.at;
    let low = [hip[0] + 0.17 * k, top[1], hip[2] - 0.01 * k];
    Ok((lerp(top, low, 0.5), unit(cross(sub(low, top), [0., 1., 0.]))))
}

pub(super) fn make(what: &str, w: f32, s: &Sheet, trim: Option<&Trim>, files: &Files) -> Result<Mesh, String> {
    let body = Body::of(s.l.wear, files)?;
    let mut o = Made::default();
    match what {
        "facing" => {
            let t = trim.ok_or("a facing goes on a garment with a collar, lapels or cuffs")?;
            let own = Trim { collar: t.collar, lapels: t.lapels, cuffs: t.cuffs, under: t.under, ..Trim::default() };
            return add_all(&own, s.l, files)?.ok_or_else(|| "there is no collar, lapel or cuff on this garment for a facing".into());
        }
        "lace" => {
            // Down the two front edges from where the lapels end, and round the hem of what has none open.
            let high = s.l.t.max(0.0016) * 0.7;
            let end = if trim.is_some_and(|t| t.lapels > 0.) { edges(s).first().map_or(f32::MAX, |l| { let (lo, hi) = l.iter().fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(p[2]), b.max(p[2]))); lapel::ends(lo, hi) - 0.004 }) } else { f32::MAX };
            // A gown has it at the neck and the wrists too, narrower.
            let gown = s.l.wear.kind == "dress";
            let mut on: Vec<(Vec<V3>, f32)> = lines(s.l.pattern, if s.l.wear.open.is_some() { "front" } else { "hem" }).into_iter().map(|l| (l, w)).collect();
            if gown { on.extend(["neck", "cuff"].iter().flat_map(|n| lines(s.l.pattern, n)).map(|l| (l, w * 0.55))) }
            for (line, w) in on {
                let line = [line];
                let mut p = Patch::of(s.l, &s.n, &|t| s.tris[t].iter().any(|v| from_lines(&line, s.l.sheet.positions[*v as usize]) < w * 2.));
                let within = |at: V3, _: [f32; 2]| w - from_lines(&line, at);
                p.cut(&within, true);
                p.cut(&|at, _| end - at[2], true);
                p.lift(&|_, _| high);
                // On the outer side alone: round the edge it would share points with the cloth.
                p.rim.fill(false);
                if !p.tris.is_empty() { o.put(p.mesh(s.l.t), 0.) }
            }
        }
        "epaulettes" | "cords" => for side in [1f32, -1.] { shoulder(&body, side, what == "epaulettes", trim.is_some_and(|t| t.outfit.iter().any(|o| o.0 == "baldric")), &On::new(s, trim, files, false)?, &mut o)? },
        "baldric" => { let (at, way) = slung(s, &body)?; o.sheet(&closed(&girth(&On::new(s, trim, files, true)?, at, way, w, 0.0035, 5)?), 0.003, [0., -1., 0.]) }
        "plate" => {
            let (at, way) = slung(s, &body)?;
            let g = girth(&On::new(s, trim, files, true)?, at, way, w, 0.0035, 5)?;
            // On the breast, where the belt passes the middle.
            let i = (0..g.len()).filter(|i| g[*i].1[1] < 0.).min_by(|a, b| (g[*a].0[2][2] - at[2] - 0.06).abs().total_cmp(&(g[*b].0[2][2] - at[2] - 0.06).abs())).unwrap_or(0);
            let m = g.len();
            let (up, on) = (unit(sub(g[i].0[4], g[i].0[0])), unit(sub(g[(i + 1) % m].0[2], g[(i + m - 1) % m].0[2])));
            let z = { let z = unit(cross(on, up)); if dot(z, g[i].1) < 0. { mul(z, -1.) } else { z } };
            let x = cross(up, z);
            let r = w as f64 * 0.62;
            let disc = Shape::Lathe { prof: vec![[0., 0.], [r, 0.], [r, 0.0015], [r * 0.93, 0.0026], [r * 0.86, 0.0018], [r * 0.6, 0.0030], [0., 0.0042]], seg: 28, rim: vec![2, 3], inside: false };
            return put(&disc, add(g[i].0[2], mul(z, 0.0045)), mul(x, 1.25), up, z);
        }
        "sash" => sash(if trim.is_some_and(|t| t.outfit.iter().any(|o| o.0 == "baldric")) { 0.0175 } else { 0.0035 }, &On::new(s, trim, files, true)?, &body, w, &mut o)?,
        "braces" => braces(&On::new(s, trim, files, true)?, &body, w, &mut o)?,
        "lacing" => lacing(s, trim, &body, &mut o)?,
        "underskirt" => underskirt(s, &body, &mut o)?,
        "patches" => patches(s, &body, &mut o)?,
        _ => return Err(format!("nothing called {what:?} goes on a garment; there is {}", WORDS.join(", "))),
    }
    o.mesh.ok_or_else(|| format!("there is no place on this garment for {what}"))
}

/// A strap of braid from the collar to the point of the shoulder, and on an epaulette a pad there with bullion round it.
fn shoulder(body: &Body, side: f32, full: bool, over: bool, on: &On, o: &mut Made) -> Result<(), String> {
    let s = on.s;
    let (k, neck, arm) = (body.size()?, body.bone("neck_01")?, body.bone(if side > 0. { "upperarm_l" } else { "upperarm_r" })?);
    let lies = if over && side < 0. { 0.0145 } else { 0.005 };
    let (a, b) = (neck[0] + (arm[0] - neck[0]) * 0.46, arm[0] + side * if full { 0.004 } else { 0.012 } * k);
    const N: usize = 12;
    let down = |x: f32| { let t = ((x - neck[0]) / (arm[0] - neck[0])).clamp(0., 1.); s.hit([x, neck[1] * (1. - t) * 0.4 + arm[1] * (0.6 + 0.4 * t), neck[2] + 0.5], [0., 0., -1.]).map(|p| p.at) };
    // From where there is cloth beside the neck.
    let a = (0..30).map(|i| a + (b - a) * i as f32 / 40.).find(|x| down(*x).is_some()).ok_or("there is no shoulder of the garment for an epaulette")? + side * 0.012 * k;
    let mut mid: Vec<V3> = (0..=N).filter_map(|i| down(a + (b - a) * i as f32 / N as f32)).collect();
    if mid.len() <= N { return Err(format!("there is no shoulder of the garment for an epaulette: cloth at {} of {} places", mid.len(), N + 1)) }
    let mut out: Vec<V3> = mid.iter().map(|p| on.look(*p).map_or([0., 0., 1.], |l| l.0)).collect();
    for _ in 0..8 { out = (0..=N).map(|i| unit(add(add(out[i.saturating_sub(1)], mul(out[i], 2.)), out[(i + 1).min(N)]))).collect() }
    for (p, n) in mid.iter_mut().zip(&out) { *p = add(*p, mul(*n, lies)) }
    // Stiff: straight from one thing that stands out to the next.
    for _ in 0..30 { let was = mid.clone(); for i in 1..N { let m = mul(add(was[i - 1], was[i + 1]), 0.5); let d = dot(sub(m, was[i]), out[i]); if d > 0. { mid[i] = add(was[i], mul(out[i], d * 0.8)) } } }
    let along = |i: usize| unit(sub(mid[(i + 1).min(N)], mid[i.saturating_sub(1)]));
    let across = |i: usize| unit(cross(out[i], along(i)));
    let wide = if full { 0.030 } else { 0.022 } * k;
    let board: Vec<Vec<V3>> = (0..=N).map(|i| {
        // Rounded at the collar, where its button is.
        let w = wide * (1. - (1. - i as f32 / 2.).max(0.).powi(2) * 0.6);
        (0..7).map(|j| { let x = (j as f32 / 3. - 1.) * w; on.clear(add(mid[i], add(mul(across(i), x), mul(out[i], -x * x * 4. / k))), lies * 0.7) }).collect()
    }).collect();
    o.sheet(&board, 0.0045, out[N / 2]);
    if !full { return Ok(()) }
    let (c, x, y, z) = (mid[N], along(N), across(N), out[N]);
    let r = 0.052 * k;
    // A stiff thing: it goes out as a whole until all of it is clear.
    let stiff = |a: f32, d: f32, up: f32| -> V3 { add(c, add(add(mul(x, d * a.cos()), mul(y, d * a.sin() * 0.95)), mul(z, up - d * d * 5.5 / k))) };
    let up = (0..48).map(|i| stiff(TAU * i as f32 / 24., r * if i < 24 { 1. } else { 0.55 }, 0.)).filter_map(|p| on.look(p)).map(|l| lies - l.1).fold(0., f32::max).min(0.02);
    let place = |a: f32, d: f32| stiff(a, d, up);
    const R: usize = 30;
    let pad: Vec<Vec<V3>> = (0..=R).map(|i| { let a = TAU * i as f32 / R as f32; (0..6).map(|j| add(place(a, r * (0.02 + 0.98 * j as f32 / 5.)), mul(z, 0.004))).collect() }).collect();
    o.sheet(&pad, 0.004, z);
    let round: Vec<V3> = (0..=26).map(|i| add(place((i as f32 / 26. - 0.5) * 4.3, r * 0.94), mul(z, 0.006))).collect();
    o.tube(&round, &|i| 0.0078 * k * (0.45 + 0.55 * (PI * i as f32 / 26.).sin().max(0.).sqrt()), 8);
    const STRANDS: usize = 35;
    for i in 0..STRANDS {
        let a = (i as f32 / (STRANDS - 1) as f32 - 0.5) * 3.9;
        let mut p = add(place(a, r * 1.0), mul(z, 0.001));
        let mut way = unit(sub(place(a, r * 1.15), p));
        let l: Vec<V3> = (0..=4).map(|j| { if j > 0 { way = unit(add(way, [0., 0., -0.32])); p = on.clear(add(p, mul(way, 0.0125 * k)), 0.0045); if let Some((n, d)) = on.look(p) { if d < 0.012 { way = unit(sub(way, mul(n, dot(way, n)))) } } } p }).collect();
        o.tube(&l, &|j| if j == 0 { 0.0026 } else { 0.0031 } * k, 5);
    }
    Ok(())
}

/// A broad strip of silk round the waist, bunched, knotted on the left side, its two ends hanging with a fringe.
fn sash(lies: f32, on: &On, body: &Body, w: f32, o: &mut Made) -> Result<(), String> {
    let (k, hip) = (body.size()?, body.bone("pelvis")?);
    let z = body.bone("spine_01").map_or(hip[2] + 0.08 * k, |b| b[2] + 0.015 * k);
    let mut g = girth(on, [hip[0], hip[1], z], unit([0., -0.06, 1.]), w, lies, 13)?;
    let luck = |a: usize, b: u32| crate::groom::luck(a as u32, b, 917);
    let n = g.len();
    let knot = n * 17 / 100;
    for (i, (row, out)) in g.iter_mut().enumerate() {
        // Bunched where it is knotted, and from there its folds run round, each for itself.
        let d = ((i + n - knot) % n).min((knot + n - i) % n) as f32 / n as f32;
        let mid = row[6];
        let narrow = 1. - 0.42 * (-(d / 0.10).powi(2)).exp();
        for (j, p) in row.iter_mut().enumerate() {
            let v = j as f32 / 12.;
            let a = TAU * i as f32 / n as f32;
            let fold = (TAU * (3.1 * v + 0.35 * (a + luck(1, 1) * 6.).sin() + 0.22 * (2. * a + 2.).sin())).sin() * 0.5 + 0.5;
            *p = add(add(mid, mul(sub(*p, mid), narrow)), mul(*out, 0.0075 * k * fold * (1. - (2. * v - 1.).powi(6))));
        }
    }
    o.sheet(&closed(&g), 0.0014, [0., -1., 0.]);
    let (at, out) = (g[knot].0[6], g[knot].1);
    let left = unit(cross([0., 0., 1.], out));
    for (e, long) in [(1f32, 0.34f32), (-1., 0.27)] {
        let (rows, half) = (16usize, 0.036 * k);
        let mut c = add(add(at, mul(left, e * 0.012 * k)), mul(out, 0.006));
        let mut way = unit([left[0] * e * 0.3, left[1] * e * 0.3, -1.]);
        let mut l: Vec<Vec<V3>> = Vec::new();
        for i in 0..=rows {
            let v = i as f32 / rows as f32;
            let wide = half * (0.32 + 0.68 * (v * 2.2).min(1.).powf(0.7));
            l.push((0..9).map(|j| { let x = j as f32 / 4. - 1.; let q = add(c, mul(left, x * wide)); let q = on.above(q, out, 0.005); add(q, mul(out, (0.004 + 0.008 * (0.35 + v * 0.65) * ((x * 5.2 + e + v * 0.9).sin() * 0.5 + 0.5)) * k)) }).collect());
            way = unit([way[0] * 0.8, way[1] * 0.8, -1.]);
            c = on.clear(add(c, mul(way, long * k / rows as f32)), 0.004);
        }
        o.sheet(&l, 0.0014, out);
        let end = &l[rows];
        for j in 0..17 {
            let x = j as f32 / 2.;
            let p = lerp(end[x as usize], end[(x as usize + 1).min(8)], x.fract());
            let sway = (luck(j, 3) - 0.5) * 0.010;
            o.tube(&[add(p, [0., 0., 0.004]), add(p, [left[0] * sway * 0.4, left[1] * sway * 0.4, -0.018 * k]), add(p, [left[0] * sway, left[1] * sway, -0.045 * k])], &|i| [0.0020, 0.0024, 0.0030][i] * k, 5);
        }
    }
    // The knot: a turn of the silk over itself.
    let turn: Vec<Vec<V3>> = (0..=14).map(|i| { let a = (i as f32 / 14. - 0.5) * PI * 1.25; (0..7).map(|j| { let x = j as f32 / 3. - 1.; add(at, add(add(mul(left, x * 0.024 * k * (0.75 + 0.25 * a.cos())), [0., 0., a.sin() * 0.036 * k]), mul(out, (0.004 + 0.024 * a.cos().max(-0.2) + 0.003 * (x * 6. + a).sin()) * k))) }).collect() }).collect();
    o.sheet(&turn, 0.0014, out);
    Ok(())
}

/// Two straps from the front of the waist over the shoulders, that cross behind.
fn braces(on: &On, body: &Body, w: f32, o: &mut Made) -> Result<(), String> {
    let (k, neck, arm, hip) = (body.size()?, body.bone("neck_01")?, body.bone("upperarm_l")?, body.bone("pelvis")?);
    let low = hip[2] + 0.075 * k;
    let reach = (arm[0] - neck[0]).abs() * 0.60;
    for side in [1f32, -1.] {
        // Its way from side to side is given, and it is drawn tight up and down.
        const N: usize = 64;
        let x = |t: f32| neck[0] + side * if t < 0.5 { 0.085 * k + (reach - 0.085 * k) * (t * 2.).powf(1.4) } else { let v = (t - 0.5) * 2.; reach + (-0.055 * k - reach) * (v * v * (3. - 2. * v)) };
        let mut l: Vec<V3> = (0..=N).map(|i| { let t = i as f32 / N as f32; let a = PI * t; [x(t), neck[1] - 0.24 * k * a.cos().signum() * a.cos().abs().powf(0.3), low + (neck[2] + 0.16 * k - low) * a.sin().max(0.).powf(0.45)] }).collect();
        for _ in 0..900 {
            let was = l.clone();
            for i in 1..N {
                let m = mul(add(was[i - 1], was[i + 1]), 0.5);
                l[i] = on.clear([was[i][0], was[i][1] + (m[1] - was[i][1]) * 0.9, was[i][2] + (m[2] - was[i][2]) * 0.9], 0.0045);
                l[i][0] = was[i][0];
            }
            for (i, j) in [(0, 1), (N, N - 1)] { l[i][1] = l[j][1] }
        }
        let mut out: Vec<V3> = l.iter().map(|p| on.look(*p).map_or([0., -1., 0.], |q| q.0)).collect();
        for _ in 0..24 { out = (0..=N).map(|i| unit(add(add(out[i.saturating_sub(1)], mul(out[i], 2.)), out[(i + 1).min(N)]))).collect() }
        let g: Vec<Vec<V3>> = (0..=N).map(|i| {
            let a = unit(cross(out[i], unit(sub(l[(i + 1).min(N)], l[i.saturating_sub(1)]))));
            (0..5).map(|j| add(l[i], mul(a, w * (j as f32 / 4. - 0.5)))).collect()
        }).collect();
        // Stiff across: it lies on the highest of what is under it, all its width alike, and comes down from there slowly.
        let up: Vec<f32> = g.iter().enumerate().map(|(i, r)| r.iter().map(|p| dot(sub(on.above(*p, out[i], if side < 0. && i > N * 3 / 4 { 0.0075 } else { 0.0035 }), *p), out[i])).fold(0f32, f32::max).min(0.03)).collect();
        let mut up: Vec<f32> = (0..=N).map(|i| up[i.saturating_sub(2)..(i + 3).min(N + 1)].iter().copied().fold(0., f32::max)).collect();
        for _ in 0..3 { up = (0..=N).map(|i| (up[i.saturating_sub(1)] + 2. * up[i] + up[(i + 1).min(N)]) / 4.).collect() }
        let g: Vec<Vec<V3>> = g.iter().enumerate().map(|(i, r)| r.iter().map(|p| add(*p, mul(out[i], up[i]))).collect()).collect();
        o.sheet(&g, 0.0026, out[N / 4]);
    }
    Ok(())
}

/// A lace drawn crosswise down the front, from eyelet to eyelet, tied below.
fn lacing(s: &Sheet, trim: Option<&Trim>, body: &Body, o: &mut Made) -> Result<(), String> {
    let (k, neck, hip) = (body.size()?, body.bone("neck_01")?, body.bone("pelvis")?);
    let edge = edges(s);
    let at = |z: f32, side: f32| -> Option<Place> {
        if edge.len() < 2 { return s.hit([neck[0] + side * 0.024 * k, neck[1] - 1., z], [0., 1., 0.]) }
        let l = if side > 0. { edge.last()? } else { edge.first()? };
        let p = l.iter().min_by(|a, b| (a[2] - z).abs().total_cmp(&(b[2] - z).abs())).filter(|p| (p[2] - z).abs() < 0.03)?;
        s.nearest([p[0] + side * 0.012 * k, p[1] - 0.004, z])
    };
    let (step, mut rows) = (0.030 * k, Vec::new());
    let mut z = neck[2] - 0.02 * k;
    // A sash covers its lower end.
    let foot = hip[2] + if trim.is_some_and(|t| t.outfit.iter().any(|o| o.0 == "sash")) { 0.30 } else { 0.055 } * k;
    while z > foot { if let (Some(a), Some(b)) = (at(z, 1.), at(z, -1.)) { if rows.last().is_none_or(|r: &(V3, V3, V3)| len(sub(r.0, a.at)) < step * 2.) || rows.len() < 2 { let ((n, h), (m, g)) = (s.out(&a), s.out(&b)); rows.push((add(a.at, mul(n, h + 0.0022)), add(b.at, mul(m, g + 0.0022)), unit(add(n, m)))) } } z -= step }
    if rows.len() < 3 { return Err("there is no front long enough for a lacing".into()) }
    let r = 0.0021 * k;
    let bridge = |a: V3, b: V3, n: V3, up: f32| -> Vec<V3> { (0..=6).map(|i| { let t = i as f32 / 6.; add(lerp(a, b, t), mul(n, up * (PI * t).sin())) }).collect() };
    for w in rows.windows(2) { o.tube(&bridge(w[0].0, w[1].1, w[0].2, 0.004), &|_| r, 6); o.tube(&bridge(w[0].1, w[1].0, w[0].2, 0.0075), &|_| r, 6) }
    // An eyelet at each.
    for (a, b, n) in &rows { for p in [a, b] { let x = unit(cross([0., 0., 1.], *n)); let y = cross(*n, x); let c: Vec<V3> = (0..=10).map(|i| { let (q, c) = (TAU * i as f32 / 10.).sin_cos(); add(*p, add(add(mul(x, c * 0.0046 * k), mul(y, q * 0.0046 * k)), mul(*n, -0.0012))) }).collect(); o.tube(&c, &|_| 0.0013 * k, 5) } }
    // A bow at its lower end.
    let (a, b, n) = rows[rows.len() - 1];
    let c = add(lerp(a, b, 0.5), mul(n, 0.006));
    let x = unit(cross([0., 0., 1.], n));
    for side in [1f32, -1.] {
        o.tube(&(0..=14).map(|i| { let t = TAU * i as f32 / 14.; let far = (1. - t.cos()) / 2.; add(c, add(mul(x, side * 0.040 * k * far), [0., n[1] * 0.004, (-0.026 * far + 0.010 * t.sin()) * k])) }).collect::<Vec<_>>(), &|_| r, 6);
        o.tube(&(0..=8).map(|i| { let t = i as f32 / 8.; let q = add(c, add(mul(x, side * (0.012 + 0.020 * t) * t.sqrt() * k), [0., 0., -0.095 * t * k])); s.hit([q[0], q[1] - 0.1, q[2]], [0., 1., 0.]).map_or(q, |h| { let (m, d) = s.out(&h); add(h.at, mul(m, d + 0.003)) }) }).collect::<Vec<_>>(), &|_| r, 6);
    }
    Ok(())
}

/// The frilled edge of what is worn under a skirt, seen below its hem.
fn underskirt(s: &Sheet, body: &Body, o: &mut Made) -> Result<(), String> {
    let (k, foot) = (body.size()?, body.bone("foot_l")?);
    let l = lines(s.l.pattern, "hem").into_iter().max_by_key(|l| l.len()).filter(|l| l.len() > 12).ok_or("an underskirt shows under a hem, and this garment has none")?;
    let mid = mul(l.iter().fold([0.; 3], |a, p| add(a, *p)), 1. / l.len() as f32);
    let far: Vec<f32> = std::iter::once(0.).chain(l.windows(2).scan(0., |s, e| { *s += len(sub(e[1], e[0])); Some(*s) })).collect();
    let long = far[far.len() - 1];
    let n = ((long / 0.011) as usize).clamp(60, 260);
    let folds = (long / (0.042 * k)).round();
    // Not into the ground.
    let show = (0.052 * k).min(mid[2] - (foot[2] - 0.085 * k)).max(0.012);
    let g: Vec<Vec<V3>> = (0..=n).map(|i| {
        let d = long * (i % n) as f32 / n as f32;
        let j = far.partition_point(|f| *f <= d).clamp(1, l.len() - 1);
        let p = lerp(l[j - 1], l[j], (d - far[j - 1]) / (far[j] - far[j - 1]).max(1e-9));
        let out = unit([p[0] - mid[0], p[1] - mid[1], 0.]);
        let a = TAU * folds * (i % n) as f32 / n as f32;
        (0..7).map(|r| { let v = r as f32 / 6.; let down = -0.045 * k + (show + 0.045 * k) * v; add(p, add(mul(out, -0.013 * k + 0.006 * k * v * v * (a + 0.8 * (a * 0.27).sin()).sin()), [0., 0., -down])) }).collect()
    }).collect();
    let half = n / 2;
    let out = unit([g[half][3][0] - mid[0], g[half][3][1] - mid[1], 0.]);
    o.sheet(&g, 0.0012, out);
    Ok(())
}

/// Pieces of another cloth sewn over holes, where clothes wear through: a knee and a thigh, an elbow and a side, the lap of a skirt.
fn patches(s: &Sheet, body: &Body, o: &mut Made) -> Result<(), String> {
    let k = body.size()?;
    let bone = |n: &str| body.bone(n);
    let (front, back) = ([0f32, 1., 0.], [0f32, -1., 0.]);
    // Where to look at it from and which way, how wide and tall, how much askew.
    let at: Vec<(V3, V3, f32, f32, f32)> = if s.l.pattern.lines.iter().any(|l| l.0 == "waist") {
        let (knee, hip) = (bone("calf_r")?, bone("thigh_l")?);
        let low = bone("calf_l")?;
        vec![(add(knee, [0., 0., 0.012 * k]), front, 0.098, 0.112, 0.10), (add(lerp(hip, low, 0.52), [0.022 * k, 0., 0.]), front, 0.070, 0.082, -0.22), (add(hip, [-0.03 * k, 0., -0.05 * k]), back, 0.10, 0.085, 0.14)]
    } else {
        let (elbow, side, hip) = (bone("lowerarm_l")?, bone("upperarm_r")?, bone("pelvis")?);
        vec![(add(elbow, [-0.01 * k, 0., 0.01 * k]), back, 0.080, 0.095, 0.7), ([side[0] * 0.62, 0., hip[2] + 0.16 * k], front, 0.078, 0.070, -0.16), ([side[0] * 0.5, 0., hip[2] - 0.26 * k], front, 0.105, 0.120, 0.13), ([-side[0] * 0.5, 0., hip[2] - 0.40 * k], front, 0.085, 0.080, -0.2), ([-side[0] * 0.55, 0., side[2] - 0.13 * k], back, 0.085, 0.10, 0.2)]
    };
    let high = s.l.t.max(0.0016) * 0.7;
    for (p, way, w, h, askew) in at {
        let Some(at) = s.hit(sub(p, mul(way, 0.6)), way) else { continue };
        let (w, h) = (w * k / 2., h * k / 2.);
        let up = { let u = s.upright(&at); let (q, c) = askew.sin_cos(); [u[0] * c - u[1] * q, u[0] * q + u[1] * c] };
        let on = move |u: [f32; 2]| { let d = [u[0] - at.uv[0], u[1] - at.uv[1]]; [d[0] * up[1] - d[1] * up[0], d[0] * up[0] + d[1] * up[1]] };
        let near = s.round(&at, w.hypot(h) * 1.4);
        // Cut by eye: no side of it quite straight or square to the next.
        let side: [&dyn Fn([f32; 2]) -> f32; 4] = [&|q| w - q[0] + q[1] * 0.07, &|q| w + q[0] + q[1] * 0.04, &|q| h - q[1] + q[0] * 0.09, &|q| h + q[1] - q[0] * 0.05];
        let mut one = Patch::of(s.l, &s.n, &|t| near[t]);
        for e in &side { one.cut(&|_, u| e(on(u)), true) }
        for e in &side { one.cut(&|_, u| e(on(u)) - s.edge, false) }
        one.lift(&|_, u| { let q = on(u); high * rounded(side.iter().map(|e| e(q)).fold(f32::MAX, f32::min), s.edge) });
        // Across a seam only half of it would be there.
        if one.tris.len() > 1 { o.put(one.mesh(s.l.t), 0.) }
    }
    if o.mesh.is_none() { return Err("there is no place on this garment for patches".into()) }
    Ok(())
}

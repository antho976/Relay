//! A coat's strips for a game, cut along the lie of the hair, where that is long. They do not have to cover the body: its layers
//! do ([`super::pelt`]). Each is a few locks, no longer than the hair is there, that comes up out of the layers and ends in the air;
//! where the hair is short beside its width it goes on through the next strand. Its picture has those locks in rows, fine hairs
//! with gaps between them, and no two ends beside each other.

use super::sheet::{bright, Ink, Sheet};
use super::{ease, luck, mix, Groom, Posed};
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};

/// So many times as long as wide where there is hair enough before it to go on through, and nowhere less than the second.
const LONG: f32 = 6.;
pub const LEAST: f32 = 5.;
/// Pieces a strip is bent in: two triangles each.
pub const PIECES: usize = 6;
/// Rows of locks a picture may have.
pub const ROWS: u32 = 4;
/// Hairs looked at to know what is covered.
const LOOKED: usize = 60_000;

#[derive(Clone)]
pub struct Strip {
    pub line: Vec<V3>,
    pub side: Vec<V3>,
    pub up: Vec<V3>,
    /// Half as wide as it is at each point.
    pub wide: Vec<f32>,
    /// The small lock whose way it goes at each point, and how far along that.
    pub of: Vec<(u32, f32)>,
    /// The hairs whose colours it has.
    pub hairs: Vec<u32>,
    pub tone: V3,
    pub rows: u32,
}

/// Places found by where they are.
struct Near { cell: f32, of: std::collections::HashMap<[i32; 3], Vec<u32>> }

impl Near {
    fn of(at: impl Iterator<Item = V3>, cell: f32) -> Near {
        let mut n = Near { cell, of: Default::default() };
        for (i, p) in at.enumerate() { n.of.entry(n.key(p)).or_default().push(i as u32) }
        n
    }
    fn key(&self, p: V3) -> [i32; 3] { p.map(|x| (x / self.cell).floor() as i32) }
    fn about(&self, p: V3, r: f32, mut f: impl FnMut(u32)) {
        let (lo, hi) = (self.key(p.map(|x| x - r)), self.key(p.map(|x| x + r)));
        for x in lo[0]..=hi[0] { for y in lo[1]..=hi[1] { for z in lo[2]..=hi[2] { self.of.get(&[x, y, z]).into_iter().flatten().for_each(|i| f(*i)) } } }
    }
}

/// Where a strand is gone into from the one before it, and left for the next.
const IN: f32 = 0.40;
const OUT: f32 = 0.82;

/// What was last laid out, by all it was laid out from. A coat's shape is no matter of its colour: in another one it lies as it lay.
pub(super) struct Kept<T>(std::sync::Mutex<Vec<([u8; 32], std::sync::Arc<T>)>>);

impl<T> Kept<T> {
    const MOST: usize = 12;
    pub const fn new() -> Kept<T> { Kept(std::sync::Mutex::new(Vec::new())) }
    pub fn or(&self, key: [u8; 32], make: impl FnOnce() -> T) -> std::sync::Arc<T> {
        let had = { let all = self.0.lock().unwrap_or_else(|e| e.into_inner()); all.iter().find(|x| x.0 == key).map(|x| x.1.clone()) };
        let one = had.unwrap_or_else(|| std::sync::Arc::new(make()));
        let mut all = self.0.lock().unwrap_or_else(|e| e.into_inner());
        all.retain(|x| x.0 != key);
        all.push((key, one.clone()));
        if all.len() > Self::MOST { all.remove(0); }
        one
    }
}

/// Numbers into what such a thing is known by.
pub(super) fn feed(h: &mut blake3::Hasher, x: impl Iterator<Item = u32>) {
    let mut some = Vec::with_capacity(4096);
    for x in x { some.extend(x.to_le_bytes()); if some.len() >= 4096 { h.update(&some); some.clear() } }
    h.update(&some);
}
pub(super) fn bits(p: &V3) -> [u32; 3] { p.map(f32::to_bits) }

static LAID: Kept<Vec<Strip>> = Kept::new();

/// The strips of a coat at rest, of no more than so many triangles.
pub fn strips(g: &Groom, p: &Posed, tris: usize) -> Vec<Strip> {
    if g.locks[1].is_empty() || g.roots.is_empty() { return Vec::new() }
    let lines = g.lines(p);
    let mut h = blake3::Hasher::new();
    feed(&mut h, [p.n as u32, g.locks[1].len() as u32, g.roots.len() as u32, g.seed, g.cm.to_bits(), tris as u32].into_iter());
    feed(&mut h, lines.lie.iter().flat_map(bits));
    feed(&mut h, g.locks[1].iter().flat_map(|r| p.ground[r.by[0] as usize * p.n].map(f32::to_bits)));
    feed(&mut h, g.roots.iter().flat_map(|r| { let a = bits(&r.at); [a[0], a[1], a[2], r.lock[1], r.loose as u32] }));
    let mut out = (*LAID.or(*h.finalize().as_bytes(), || shaped(g, p, &lines, tris))).clone();
    if !g.tones.is_empty() {
        for s in out.iter_mut().filter(|s| !s.hairs.is_empty()) { s.tone = mul(s.hairs.iter().fold([0.; 3], |a, i| add(a, g.tones[*i as usize])), 1. / s.hairs.len() as f32) }
    }
    out
}

/// Their shape: nothing here asks what colour a hair has.
fn shaped(g: &Groom, p: &Posed, lines: &super::Lines, tris: usize) -> Vec<Strip> {
    let (n, all) = (p.n, g.locks[1].len());
    let spot = |i: u32, u: f32| -> V3 {
        let x = u.clamp(0., 1.) * (n - 1) as f32;
        let k = (x as usize).min(n - 2);
        lerp(lines.lie[i as usize * n + k], lines.lie[i as usize * n + k + 1], x - k as f32)
    };
    let long: Vec<f32> = (0..all).map(|i| lines.lie[i * n..(i + 1) * n].windows(2).map(|w| len(sub(w[1], w[0]))).sum()).collect();
    let ground: Vec<V3> = g.locks[1].iter().map(|r| { let q = p.ground[r.by[0] as usize * n]; unit([q[0], q[1], q[2]]) }).collect();
    let mean = long.iter().sum::<f32>() / all as f32;
    let starts = Near::of((0..all as u32).map(|i| spot(i, IN)), (0.5 * mean).max(1e-4));
    // Of those in locks: where most of a coat is loose wool, every so many of all of them would leave places nobody looks at.
    let every = g.roots.iter().filter(|r| !r.loose).count().div_ceil(LOOKED).max(1);
    let seeds: Vec<(V3, u32)> = g.roots.iter().filter(|r| !r.loose).step_by(every).map(|r| (r.at, r.lock[1])).collect();
    let mut order: Vec<u32> = (0..seeds.len() as u32).collect();
    order.sort_by(|a, b| luck(g.seed, *a, 120).total_cmp(&luck(g.seed, *b, 120)).then(a.cmp(b)));
    let mut first = vec![u32::MAX; all + 1];
    for (i, r) in g.roots.iter().enumerate().rev() { first[r.lock[1] as usize] = i as u32 }
    first[all] = g.roots.len() as u32;
    for i in (0..all).rev() { if first[i] == u32::MAX { first[i] = first[i + 1] } }

    // From one root on through strand after strand, for so long.
    let through = |seed: usize, want: f32| -> (Vec<V3>, Vec<(u32, f32)>) {
        let (at, mut now) = seeds[seed];
        let mut off = sub(at, spot(now, 0.));
        let (mut line, mut of, mut gone) = (Vec::with_capacity(48), Vec::with_capacity(48), 0f32);
        let mut go = |i: u32, off: V3, from: f32, to: f32, fade: bool| {
            for k in 0..=4 {
                let t = k as f32 / 4.;
                if k == 0 && fade { continue }
                let u = mix(from, to, t);
                let q = add(spot(i, u), if fade { mul(off, 1. - t) } else { off });
                if let Some(w) = line.last() { gone += len(sub(q, *w)) }
                line.push(q);
                of.push((i, u));
            }
            (*line.last().expect("just put"), gone)
        };
        let (mut on, mut far) = go(now, off, 0., OUT, false);
        for _ in 0..40 {
            if far + (1. - OUT) * long[now as usize] >= want { break }
            let way = unit(sub(spot(now, OUT), spot(now, OUT - 0.2)));
            let mut best = (0.45 * long[now as usize], None);
            starts.about(on, best.0, |i| {
                if i == now { return }
                let (d, w) = (sub(spot(i, IN), on), unit(sub(spot(i, IN + 0.2), spot(i, IN))));
                // What lies to the side costs more than what lies ahead.
                let a = dot(d, way);
                let far = (dot(d, d) + 2. * (dot(d, d) - a * a)).sqrt();
                if dot(w, way) > 0.55 && dot(ground[i as usize], ground[now as usize]) > 0.3 && (far < best.0 || far == best.0 && best.1.is_some_and(|b| i < b)) { best = (far, Some(i)) }
            });
            let Some(next) = best.1 else { break };
            off = sub(on, spot(next, IN));
            now = next;
            (on, far) = go(now, off, IN, OUT, true);
        }
        let end = sub(on, spot(now, OUT));
        go(now, end, OUT, 1., len(end) > 0.);
        (line, of)
    };

    let lay = |wide: f32, least: f32| -> Vec<Strip> {
        let grid = Near::of(seeds.iter().map(|s| s.0), wide.max(1e-4));
        let mut done = vec![false; seeds.len()];
        let mut out: Vec<Strip> = Vec::new();
        for i in &order {
            if done[*i as usize] { continue }
            done[*i as usize] = true;
            // One lock here and one there: the layers under them are the coat.
            if luck(g.seed, *i, 122) < 0.35 { let at = seeds[*i as usize].0; grid.about(at, wide, |k| if len(sub(seeds[k as usize].0, at)) < 0.7 * wide { done[k as usize] = true }); continue }
            // Long hair has broader strips, or a mane would be of threads.
            let w = wide.max(long[seeds[*i as usize].1 as usize] / 16.);
            let (raw, of) = through(*i as usize, LONG * w);
            let mut raw = raw;
            // From strand to strand it goes to and fro: in so few pieces each of those turns would be a corner.
            for _ in 0..8 { super::cards::round_all(&mut raw) }
            let mut gone = vec![0f32; raw.len()];
            for k in 1..raw.len() { gone[k] = gone[k - 1] + len(sub(raw[k], raw[k - 1])) }
            let all = gone[raw.len() - 1];
            if all < 1e-5 { continue }
            let own = luck(g.seed, *i, 121);
            let mut s = Strip { line: Vec::new(), side: Vec::new(), up: Vec::new(), wide: Vec::new(), of: Vec::new(), hairs: Vec::new(), tone: [0.; 3], rows: 2 };
            let mut k = 0;
            for j in 0..=PIECES {
                let v = j as f32 / PIECES as f32;
                while k + 2 < raw.len() && gone[k + 1] < v * all { k += 1 }
                let t = ((v * all - gone[k]) / (gone[k + 1] - gone[k]).max(1e-9)).clamp(0., 1.);
                s.line.push(lerp(raw[k], raw[k + 1], t));
                s.of.push(of[if t < 0.5 { k } else { k + 1 }]);
            }
            // As it is bent in the end, which is shorter than the way through the strands.
            let half = 0.5 * w.min(s.line.windows(2).map(|p| len(sub(p[1], p[0]))).sum::<f32>() / least);
            for j in 0..=PIECES {
                let v = j as f32 / PIECES as f32;
                s.wide.push(half * mix(0.72, 1., ease(v / 0.2)) * mix(1., 0.42, ease((v - 0.55) / 0.45)));
            }
            for j in 0..=PIECES {
                let way = unit(sub(s.line[(j + 1).min(PIECES)], s.line[j.max(1) - 1]));
                let n = ground[s.of[j].0 as usize];
                let side = unit(cross(way, n));
                // Not all flat: beside each other in one plane they would cut each other to and fro.
                let turn = 0.5 * (own - 0.5);
                s.side.push(unit(add(mul(side, turn.cos()), mul(cross(side, way), turn.sin()))));
                let up = cross(side, way);
                // Lit as the skin under it is.
                s.up.push(unit(add(mul(if dot(up, n) < 0. { mul(up, -1.) } else { up }, 0.25), mul(n, 0.75))));
            }
            // What lies under it has hair now, all but what is at its edges and under its last points.
            for j in 0..12 {
                let v = j as f32 / 12. * 0.80 * PIECES as f32;
                let (a, t) = (v as usize, v.fract());
                let (q, way) = (lerp(s.line[a], s.line[a + 1], t), unit(sub(s.line[a + 1], s.line[a])));
                let (n, reach) = (ground[s.of[a].0 as usize], (all * 0.80 / 12.).max(0.84 * half));
                let half = s.wide[a] + (s.wide[a + 1] - s.wide[a]) * t;
                grid.about(q, reach + 0.6 * mean.min(2. * reach), |i| {
                    let d = sub(seeds[i as usize].0, q);
                    let (d, along) = (sub(d, mul(n, dot(d, n))), dot(d, way));
                    if along.abs() < 0.6 * all * 0.80 / 12. + 0.2 * half && len(sub(d, mul(way, along))) < 0.84 * half { done[i as usize] = true }
                });
            }
            let mut locks: Vec<u32> = s.of.iter().map(|o| o.0).collect();
            locks.dedup();
            let each = locks.iter().map(|k| long[*k as usize]).sum::<f32>() / locks.len() as f32;
            // Never one row alone, however long the hair: ends that lie all in one line make a blade of it.
            s.rows = ((all / (0.40 * each)).round() as u32).clamp(2, ROWS);
            for k in locks { s.hairs.extend((first[k as usize]..first[k as usize + 1]).take(24)) }
            // They come up out of the layers and lift off them toward the end.
            for (j, p) in s.line.iter_mut().enumerate() { let v = j as f32 / PIECES as f32; *p = add(*p, mul(ground[s.of[j].0 as usize], g.cm * (0.30 * v * v - 0.45 * (1. - v)))) }
            out.push(s);
        }
        out
    };
    // As narrow as the triangles are enough for.
    let many = (tris / (2 * PIECES)).max(8);
    let least = 0.35 * g.cm;
    let mut wide = 0.7 * g.cm;
    let mut out = lay(wide, LEAST);
    for _ in 0..6 {
        if out.len() <= many && (out.len() * 10 >= many * 8 || wide <= least) { break }
        // What it needs goes with how wide they are and with how long: with both together.
        wide = (wide * (out.len() as f32 / (0.92 * many as f32)).sqrt()).max(least);
        out = lay(wide, LEAST);
    }
    // Too few for strips so slim: they are as many as was said all the same, and broader than they should be.
    let mut slim = LEAST;
    for k in 0..60 {
        if out.len() <= many { break }
        wide *= 1.15;
        // A little at first: often it is only a few too many.
        if k > 5 { slim *= 1. - 0.04 * (k - 5).min(5) as f32 }
        out = lay(wide, slim);
    }
    out
}

/// Locks beside each other in a row, and hairs seen in one: a strip is ten or twenty pixels wide where one looks at a beast, and more
/// of them than that would be one flat colour.
const LOCKS: usize = 2;
const STREAKS: usize = 9;

/// The picture of a strip: its hairs' colours in `rows` of small locks, one behind the other. Drawn hair by hair, a
/// copy of it 8 pixels wide would be one flat blade: so each lock has a width and a shade of its own.
pub fn sheet(g: &Groom, hairs: &[u32], rows: u32, seed: u32, size: (usize, usize), rough: f32) -> Sheet {
    let mut out = Sheet::new(size);
    if hairs.is_empty() { return out }
    let (w, h) = (size.0 as f32, size.1 as f32);
    let (room, step) = (w / LOCKS as f32, h / (rows as f32 + 0.9));
    let long = 1.9 * step;
    let bare = std::cell::Cell::new((0f32, 0f32));
    let any = |x: f32| hairs[((x * hairs.len() as f32) as usize).min(hairs.len() - 1)];
    // A piece of hair at a time, from its root down: where it is at a share of its length, and how wide.
    let draw = |out: &mut Sheet, hair: u32, (from, end): (f32, f32), id: f32, at: &dyn Fn(f32) -> (f32, f32), light: &dyn Fn(f32) -> f32, lean: f32| {
        const STEPS: usize = 12;
        let tint = g.tint(hair);
        let mut was = [at(0.).0, from];
        for j in 1..=STEPS {
            let t = j as f32 / STEPS as f32;
            let ((x, wide), light) = (at(t), light(t));
            let (color, glow) = g.look.at(tint, t);
            let now = [x, from + t * end];
            bare.set((bare.get().0 + bright(color) * wide, bare.get().1 + wide));
            out.line(was, now, wide.max(0.55), 1., &Ink { color: mul(super::pelt::among(color), mix(1., light, 0.85)), glow, light, id, rough, lean });
            was = now;
        }
    };
    // From the last row back to the first: each lies on the roots of the one after it.
    for row in (0..rows).rev() {
        for deep in [true, false] {
            let many = LOCKS + usize::from(deep);
            let lock = |k: usize, i: u32| luck(seed, row * 64 + (k + if deep { 32 } else { 0 }) as u32, i);
            let mut order: Vec<usize> = (0..many).collect();
            order.sort_by(|a, b| lock(*a, 1).total_cmp(&lock(*b, 1)));
            for k in order {
                let own = |i: u32| lock(k, i);
                let mid = room * if deep { k as f32 + 0.5 * (own(2) - 0.5) } else { k as f32 + 0.5 + if row % 2 == 1 { 0.22 } else { -0.12 } + 0.8 * (own(2) - 0.5) };
                let from = if row == 0 { 0. } else { ((row as f32 + 0.9 * (own(8) - 0.6)) * step).max(0.) };
                let end = (long * if deep { mix(0.62, 0.86, own(3)) } else { mix(0.60, 1.02, own(3)) }).min(h - from);
                let (half, aside) = (room * mix(0.36, 0.52, own(4)), room * 1.4 * (own(5) - 0.5));
                let shade = if deep { 0.78 } else { mix(0.84, 1.10, own(6)) };
                // Of one colour for the most part, or all locks would be the same mixture of all of them.
                let main = any(own(7));
                for j in 0..STREAKS {
                    // Not from one side to the other, or each would lie on the one before.
                    let j = j * 5 % STREAKS;
                    let hair = |i: u32| luck(seed, 4096 + row * 512 + (k * 32 + j) as u32 + if deep { 256 } else { 0 }, i);
                    let s = (j as f32 + 0.5) / STREAKS as f32 * 2. - 1.;
                    // Side by side from the root on, a little closer toward the end, where each has a point of its own: a lock
                    // that runs together into one is a leaf from farther off.
                    let wide = |t: f32| mix(0.70, 1., ease(t / 0.4)) * (1. - 0.40 * t.powf(1.5));
                    // The first come out of the skin one here and one there: no edge is seen where the long hair begins.
                    let from = from + if row == 0 { 0.42 * step * hair(13) } else { 0. };
                    let at = |t: f32| (mid + aside * t * t + half * (wide(t) * s + 0.30 * (hair(7) - 0.5) + 0.7 * (hair(15) - 0.5) * t * t), half / STREAKS as f32 * mix(0.45, 0.95, hair(14)) * mix(1., 0.12, t * t));
                    let light = |t: f32| shade * mix(if row == 0 { 0.88 } else { 0.80 }, 1., ease(t * 2.2)) * (1. - 0.30 * s * s) * mix(0.46, 1.12, hair(8));
                    draw(&mut out, if hair(12) < 0.4 { any(hair(9)) } else { main }, (from, end * (1. - 0.20 * s * s - 0.60 * hair(10))), hair(11), &at, &light, s);
                }
            }
        }
    }
    // And single ones that lie across the others.
    for k in 0..3 * rows {
        let own = |i: u32| luck(seed, k + 9000, i);
        let (x, to, from) = (own(1) * w, (own(2) - 0.5) * room, own(6) * (rows as f32 - 0.6) * step);
        draw(&mut out, any(own(3)), (from, (long * mix(0.7, 1., own(4))).min(h - from)), own(5), &|t| (x + to * t * t, mix(0.75, 0.5, t)), &|t| mix(0.70, 1., ease(t * 3.)), 0.);
    }
    // With all its shades it is as light as the hair it stands for, and as the short hair on the skin beside it.
    out.lit(bare.get().0 / bare.get().1.max(1e-6));
    out.fill();
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn what_was_laid_out_is_not_laid_out_again() {
        static K: Kept<u32> = Kept::new();
        let made = std::cell::Cell::new(0);
        let ask = |k: u8| *K.or([k; 32], || { made.set(made.get() + 1); k as u32 });
        assert_eq!((ask(1), ask(2), ask(1), made.get()), (1, 2, 1, 2));
        (3..14).for_each(|k| { ask(k); });
        // The one longest unasked for goes first.
        assert_eq!((ask(1), made.get()), (1, 13));
        assert_eq!((ask(2), made.get()), (2, 14));
    }
}

//! Hands, knees, elbows, seat and feet that rest on the floor or on what stands in the clip, put on
//! it and kept there: `touch()`. It is found when each rests, by how near its skin is and how
//! slowly it goes; while it does, its lowest skin is on the surface, nothing of it goes under, and
//! what touches does not slide. [`super::settle`] has the whole body make up the difference.

use super::parts::{self, Kind, Part};
use super::settle::{flat, looks, Ask, Joints, Rest};
use super::stage::Stage;
use super::{globals, Clip, Figure};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use serde_json::json;

/// What is asked for.
pub struct Touch<'a> {
    /// Which parts, all of them when empty.
    pub parts: &'a [String],
    pub start: f32,
    pub end: f32,
    pub fade: f32,
    /// Bones and how much each frame has them where an earlier step put them.
    pub held: Vec<(usize, Vec<f32>)>,
}

/// One stay of a part on a surface, both frames in it; past a loop's end it goes on from its start.
#[derive(Clone, Debug)]
pub struct Stay {
    pub part: usize,
    pub on: usize,
    pub from: usize,
    pub to: usize,
}

/// How a body's parts lie to what is round them, a frame.
struct Lie {
    /// Each part's nearest surface, how far it is, and the point of its skin that is.
    low: Vec<Option<(f32, usize, usize, V3)>>,
    at: Vec<Vec<V3>>,
}

/// `fine`: by all of its skin, to say how it is; else by the points that are moved.
fn lie(j: &Joints, f: &Figure, c: &Clip, parts: &[Part], stage: &Stage, fine: bool) -> Vec<Lie> {
    let most = 0.5 * j.size;
    c.frames.par_iter().map(|p| {
        let by = j.moves(&globals(&f.joints, p));
        let at: Vec<Vec<V3>> = parts.iter().map(|p| Part::at(if fine { &p.all } else { &p.skin[..p.can] }, &by)).collect();
        let low = at.iter().map(|at| at.iter().enumerate().filter_map(|(k, p)| stage.off(*p, most).map(|o| (o.far, o.of, k, o.out))).min_by(|a, b| a.0.total_cmp(&b.0))).collect();
        Lie { low, at }
    }).collect()
}

/// How the points of a part that touch in two frames went over the surface: the way of their
/// middle, the turn about the way out (radians), and that middle in the second.
fn slip(a: &[V3], b: &[V3], stage: &Stage, on: usize, out: V3, size: f32) -> (V3, f32, V3) {
    let far = |p: V3| stage.from(on, p, 0.6 * size).map_or(f32::MAX, |o| o.far);
    let both: Vec<f32> = a.iter().zip(b).map(|(a, b)| far(*a).max(far(*b))).collect();
    let low = both.iter().copied().fold(f32::MAX, f32::min);
    let near = 0.004 * size;
    let mut w: Vec<(usize, f32)> = both.iter().enumerate().filter(|(_, d)| **d < low + near * 3.).map(|(i, d)| (i, (-((d - low) / near).powi(2)).exp())).collect();
    if w.is_empty() { w.push((0, 1.)) }
    let all: f32 = w.iter().map(|x| x.1).sum();
    let mid = |v: &[V3]| mul(w.iter().fold([0.; 3], |s, (i, k)| add(s, mul(v[*i], *k))), 1. / all);
    let (p, q) = (mid(a), mid(b));
    let flat = |v: V3| sub(v, mul(out, dot(v, out)));
    // Turned about there: told only where enough of it touches.
    let (mut t, mut r) = (0f32, (0.012 * size).powi(2) * all);
    for (i, k) in &w {
        let (u, v) = (flat(sub(a[*i], p)), flat(sub(b[*i], q)));
        t += dot(cross(u, v), out) * k;
        r += dot(u, u) * k;
    }
    (flat(sub(q, p)), t / r, q)
}

/// How fast a part goes over what it is on, a frame.
fn paces(lies: &[Lie], stage: &Stage, part: usize, size: f32, fps: f32) -> Vec<f32> {
    let n = lies.len();
    let step: Vec<f32> = (1..n).map(|i| lies[i].low[part].or(lies[i - 1].low[part]).map_or(f32::MAX, |l| {
        let (d, _, _) = slip(&lies[i - 1].at[part], &lies[i].at[part], stage, l.1, l.3, size);
        len(d) * fps
    })).collect();
    (0..n).map(|i| step[i.saturating_sub(1).min(step.len() - 1)].min(step[i.min(step.len() - 1)])).collect()
}

/// When each part rests on something: near its surface or in it, and hardly moving. `loose`: 1 for a
/// clip made for another body, whose rests are only roughly where they should be, 0 for one that is right.
fn stays(lies: &[Lie], parts: &[Part], stage: &Stage, size: f32, fps: f32, loose: f32, round: bool) -> Vec<Stay> {
    let n = lies.len();
    let mut out = Vec::new();
    if n < 3 { return out }
    for (k, part) in parts.iter().enumerate() {
        let pace = paces(lies, stage, k, size, fps);
        // A shoulder blade, a neck and a thigh hang low over what others lie on: only what is all but there counts.
        let far = match part.kind { Kind::Seat | Kind::Back | Kind::Head => 0.03, Kind::Knee | Kind::Foot => 0.075, _ => 0.05 };
        let near = size * (0.012 + (far - 0.012) * loose);
        let slow = size.sqrt() * (0.16 + 0.06 * loose);
        let far = |i: usize| lies[i].low[k].map_or(f32::MAX, |l| l.0);
        // Coming down or going up is not resting.
        let steep = |i: usize| (far((i + 1).min(n - 1)) - far(i.saturating_sub(1))).abs() * fps / 2.;
        let is = |i: usize, more: f32| far(i) < near * more && pace[i] < slow * more && steep(i) < slow * 1.2 * more;
        let mut on = vec![false; n];
        let mut i = 0;
        while i < n {
            if !is(i, 1.) || on[i] { i += 1; continue }
            // What is surely a rest goes on as long as it is roughly one.
            let (mut a, mut b) = (i, i);
            while a > 0 && is(a - 1, 1.4) { a -= 1 }
            while b + 1 < n && is(b + 1, 1.4) { b += 1 }
            on[a..=b].fill(true);
            i = b + 1;
        }
        // A moment's break is none.
        let gap = (fps * 0.12).round() as usize;
        let mut i = 0;
        while i < n {
            if on[i] { i += 1; continue }
            let from = i;
            while i < n && !on[i] { i += 1 }
            if from > 0 && i < n && i - from <= gap && (from..i).all(|i| far(i) < near * 1.6) { on[from..i].fill(true) }
        }
        let least = (fps * if part.kind == Kind::Foot { 0.12 } else { 0.2 }).round().max(2.) as usize;
        let mut runs: Vec<(usize, usize)> = Vec::new();
        let mut i = 0;
        while i < n {
            if !on[i] { i += 1; continue }
            let from = i;
            while i < n && on[i] { i += 1 }
            runs.push((from, i - 1));
        }
        if let (true, true, Some(&(0, b)), Some(&(a, e))) = (round, runs.len() > 1, runs.first(), runs.last()) {
            if e == n - 1 {
                runs.pop();
                runs[0] = (a, b + n - 1);
            }
        }
        // A foot that steps back to a riser goes up beside that, off what it stood on, and comes down again: by a face like that
        // alone it does not stand, but where it has had no other, as one that climbs.
        if part.kind == Kind::Foot {
            let up = |i: &usize| lies[wrap(*i, n)].low[k].is_some_and(|l| l.3[2] > 0.5);
            let stands = |i: &usize| up(i) || lies[wrap(*i, n)].at[k].iter().filter_map(|p| stage.off(*p, 0.016 * size)).any(|o| o.out[2] > 0.5);
            runs = runs.into_iter().flat_map(|(a, b)| {
                if !(a..=b).any(|i| up(&i)) { return vec![(a, b)] }
                let on: Vec<usize> = (a..=b).filter(stands).collect();
                on.chunk_by(|x, y| x + 1 == *y).map(|c| (c[0], c[c.len() - 1])).collect()
            }).collect();
        }
        for (a, b) in runs.into_iter().filter(|(a, b)| b - a + 1 >= least) {
            // What it is on: what it is nearest to most of the time.
            let mut votes = vec![0usize; stage.things.len() + 1];
            (a..=b).for_each(|i| if let Some(l) = lies[wrap(i, n)].low[k] { votes[l.1] += 1 });
            let on = (0..votes.len()).max_by_key(|v| (votes[*v], usize::MAX - v)).unwrap_or(0);
            out.push(Stay { part: k, on, from: a, to: b });
        }
    }
    out
}

fn wrap(i: usize, n: usize) -> usize {
    if i < n { i } else { i - (n - 1) }
}

/// Where along its surface each frame of a stay is to be, from where it is: moved and turned about its
/// touching middle so that nothing slides, and as little as can be over the whole stay.
struct Path {
    middle: Vec<V3>,
    by: Vec<V3>,
    turn: Vec<f32>,
    out: V3,
    /// How high its lowest is over the surface in the clip, each frame.
    low: Vec<f32>,
}

fn path(s: &Stay, lies: &[Lie], stage: &Stage, size: f32, round: bool, drift: impl Fn(V3) -> V3) -> Path {
    let n = lies.len();
    let of = |i: usize| &lies[wrap(i, n)];
    let out = unit((s.from..=s.to).fold([0f32; 3], |v, i| add(v, of(i).at[s.part].iter().filter_map(|p| stage.from(s.on, *p, 0.6 * size)).min_by(|a, b| a.far.total_cmp(&b.far)).map_or([0.; 3], |o| o.out))));
    let out = if len(out) < 0.5 { [0., 0., 1.] } else { out };
    let spin = |v: V3, a: f32| super::math::turn(super::math::axis(out, a), v);
    let (_, _, first) = slip(&of(s.from).at[s.part], &of(s.from).at[s.part], stage, s.on, out, size);
    // Where the first frame's place would have it, had it not slid: middle, moved, turned.
    let (mut middle, mut to, mut turn) = (vec![first], vec![first], vec![0f32]);
    for i in s.from..s.to {
        let (a, b) = (of(i), of(i + 1));
        let (d, t, q) = slip(&a.at[s.part], &b.at[s.part], stage, s.on, out, size);
        let (last, at, r) = (middle[middle.len() - 1], to[to.len() - 1], turn[turn.len() - 1]);
        // The middle of what touches goes on over the part as it rolls: that is no slide.
        let p = sub(sub(q, d), mul(out, dot(sub(sub(q, d), last), out)));
        let kept = add(at, spin(sub(p, last), r));
        middle.push(q);
        to.push(add(kept, drift(q)));
        turn.push(if round { r - t } else { 0. });
    }
    let k = middle.len() as f32;
    let mean = |v: &[V3]| mul(v.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / k);
    let (tm, mm, rm) = (mean(&to), mean(&middle), turn.iter().sum::<f32>() / k);
    let by = middle.iter().zip(&to).map(|(m, t)| sub(add(mm, spin(sub(*t, tm), -rm)), *m)).map(|d| sub(d, mul(out, dot(d, out)))).collect();
    let low = (s.from..=s.to).map(|i| of(i).at[s.part].iter().filter_map(|p| stage.from(s.on, *p, 0.6 * size)).map(|o| o.far).fold(f32::MAX, f32::min)).map(|l| if l == f32::MAX { 0. } else { l }).collect();
    Path { middle, by, turn: turn.iter().map(|t| t - rm).collect(), out, low }
}

/// How high a part is to be on its way from one stay to the next, each frame between: over the
/// floor and not along it, higher the further it goes. None where it goes hardly anywhere.
fn steps(part: usize, runs: &[Stay], paths: &[Path], n: usize, turns: Option<usize>, size: f32, fade: f32) -> Vec<Option<f32>> {
    let mut out = vec![None; n];
    let own: Vec<(&Stay, &Path)> = runs.iter().zip(paths).filter(|(s, _)| s.part == part).collect();
    let end = |p: &Path, k: usize| add(p.middle[k], p.by[k]);
    for (i, (a, p)) in own.iter().enumerate() {
        let Some((b, q)) = own.get(i + 1).copied().or_else(|| (turns.is_some() && own.len() > 1).then(|| own[0])) else { continue };
        let to = if b.from > a.to { b.from } else { b.from + turns.unwrap_or(0) };
        let far = len(sub(end(q, 0), end(p, p.by.len() - 1)));
        if to <= a.to + 1 || far < 0.05 * size || (to - a.to) as f32 > fade * 12. { continue }
        let high = (far * 0.16).min(0.07 * size);
        for k in a.to + 1..to {
            let x = (k - a.to) as f32 / (to - a.to) as f32;
            out[wrap(k, n)] = Some(high * (std::f32::consts::PI * x).sin().powf(0.8));
        }
    }
    out
}

/// Puts what rests where it rests. Says when and how far off it was, before and after.
pub fn touch(f: &Figure, c: &mut Clip, ask: &Touch) -> Result<(), String> {
    let parts = parts::of(f);
    if parts.is_empty() || c.frames.len() < 2 {
        return Err("touch() needs a body with bones named as a person's: a pelvis, thighs, hands".into());
    }
    let j = Joints::new(f, &parts).map_err(|e| format!("touch(): {e}"))?;
    let stage = c.stage.clone();
    if let Some(w) = ask.parts.iter().find(|w| !parts.iter().any(|p| p.is(w))) {
        return Err(format!("touch() knows no part named {w}; this body has {}", parts.iter().map(|p| p.name.as_str()).collect::<Vec<_>>().join(", ")));
    }
    let asked: Vec<bool> = parts.iter().map(|p| ask.parts.is_empty() || ask.parts.iter().any(|w| p.is(w))).collect();
    let (n, fps) = (c.frames.len(), c.fps);
    super::helpers::drive(f, c);
    let first = lie(&j, f, c, &parts, &stage, true);
    let (a, b) = ((ask.start * fps).round() as usize, ((ask.end * fps).round() as usize).min(n - 1));
    let mut runs: Vec<Stay> = if ask.parts.is_empty() {
        stays(&first, &parts, &stage, j.size, fps, 1., c.looped).into_iter().filter_map(|s| {
            if a == 0 && b == n - 1 { return Some(s) }
            let s = Stay { from: s.from.max(a), to: s.to.min(b), ..s };
            (s.from < s.to).then_some(s)
        }).collect()
    } else {
        (0..parts.len()).filter(|k| asked[*k]).map(|k| {
            let mut votes = vec![0usize; stage.things.len() + 1];
            (a..=b).for_each(|i| if let Some(l) = first[i].low[k] { votes[l.1] += 1 });
            Stay { part: k, on: (0..votes.len()).max_by_key(|v| (votes[*v], usize::MAX - v)).unwrap_or(0), from: a, to: b }
        }).filter(|s| s.from < s.to).chain(
            // What else bears it stays where it is.
            stays(&first, &parts, &stage, j.size, fps, 0., c.looped).into_iter().filter(|s| !asked[s.part])
        ).collect()
    };
    if runs.is_empty() && !first.iter().flat_map(|l| &l.low).flatten().any(|l| l.0 < -0.002 * j.size) {
        return Err("touch() found nothing that rests on the floor or on what is in the clip: name what should, such as [\"knees\", \"hand_l\"]".into());
    }
    runs.sort_by_key(|s| (s.part, s.from));
    let before = told(&first, &runs, &stage, j.size);
    settle(f, c, &j, &parts, &stage, &runs, ask, 3);
    let after = told(&lie(&j, f, c, &parts, &stage, true), &runs, &stage, j.size);
    let r = |x: f32| (x * 10.).round() / 10.;
    let time = |i: usize| (i as f32 / fps * 100.).round() / 100.;
    let rests: Vec<_> = runs.iter().zip(before.iter().zip(&after)).map(|(s, (b, a))| json!({
        "part": parts[s.part].name, "on": stage.name(s.on), "from": time(s.from), "to": time(s.to.min(n - 1)),
        "sank_mm": [r(b.sunk), r(a.sunk)], "floated_mm": [r(b.floats), r(a.floats)], "slid_mm": [r(b.slid), r(a.slid)],
    })).collect();
    c.did.push(json!({"touch": rests}));
    super::feet::helpers(f, c);
    Ok(())
}

/// How far off a rest was, in millimetres.
#[derive(Clone, Copy, Default, Debug)]
pub struct Told {
    pub sunk: f32,
    pub floats: f32,
    pub slid: f32,
    /// The frames it was deepest, highest and began to slide.
    pub at: [usize; 3],
}

fn told(lies: &[Lie], runs: &[Stay], stage: &Stage, size: f32) -> Vec<Told> {
    let n = lies.len();
    runs.iter().map(|s| {
        let mut o = Told { at: [s.from; 3], ..Default::default() };
        let mut slid = [0f32; 3];
        for i in s.from..=s.to {
            let l = &lies[wrap(i, n)];
            let low = l.at[s.part].iter().filter_map(|p| stage.from(s.on, *p, 0.6 * size)).min_by(|a, b| a.far.total_cmp(&b.far));
            if let Some(low) = low {
                if -low.far * 1e3 > o.sunk { (o.sunk, o.at[0]) = (-low.far * 1e3, wrap(i, n)) }
                if low.far * 1e3 > o.floats { (o.floats, o.at[1]) = (low.far * 1e3, wrap(i, n)) }
                if i < s.to {
                    slid = add(slid, slip(&l.at[s.part], &lies[wrap(i + 1, n)].at[s.part], stage, s.on, low.out, size).0);
                    if len(slid) * 1e3 > o.slid { (o.slid, o.at[2]) = (len(slid) * 1e3, wrap(i, n)) }
                }
            }
        }
        o
    }).collect()
}

/// The body moved, all frames, so that every stay of `runs` holds. `times`: each looks again at
/// what touches once the last has put it there.
#[allow(clippy::too_many_arguments)]
pub fn settle(f: &Figure, c: &mut Clip, j: &Joints, parts: &[Part], stage: &Stage, runs: &[Stay], ask: &Touch, times: usize) {
    let (n, fps, size) = (c.frames.len(), c.fps, j.size);
    let ease = |x: f32| { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) };
    let fade = (ask.fade * fps).max(1.);
    // A hand that is told to rest is laid down; one that was found there keeps to how it is held.
    let named = !ask.parts.is_empty();
    let turns = c.looped.then_some(n - 1);
    let start: Vec<Vec<super::math::Trs>> = c.frames.iter().map(|p| globals(&f.joints, p)).collect();
    let (from, to) = (ask.start * fps, ask.end * fps);
    let clear: Vec<f32> = (0..n).map(|i| {
        let i = i as f32;
        let a = if from < 0.5 { 1. } else { ease(1. - (from - i) / fade) };
        let b = if to > n as f32 - 1.5 { 1. } else { ease(1. - (i - to) / fade) };
        a.min(b)
    }).collect();
    let way = if runs.iter().any(|s| parts[s.part].kind == Kind::Foot) { super::motion::stands(f, c, false).1 } else { [0.; 3] };
    // A walk on the spot: the ground goes by under it.
    let drift = |p: V3| -> V3 { [(way[0] - p[1] * way[2]) / fps, (way[1] + p[0] * way[2]) / fps, 0.] };
    // The stays a part is in, comes from and goes to at a frame: which, the frame of it that is
    // nearest, and how much of that one there is.
    let leads: Vec<Vec<Vec<(usize, usize, f32)>>> = (0..n).map(|i| (0..parts.len()).map(|p| {
        let own = || runs.iter().enumerate().filter(|(_, s)| s.part == p);
        let again = turns.filter(|t| i + t > 0);
        if let Some((k, at)) = own().find_map(|(k, s)| [Some(i), again.map(|t| i + t)].into_iter().flatten().find(|i| (s.from..=s.to).contains(i)).map(|at| (k, at))) {
            return vec![(k, at - runs[k].from, 1.)];
        }
        let back = |to: usize| if to < i { Some(i - to) } else { turns.map(|t| (i + t).saturating_sub(to)).filter(|d| *d > 0) };
        let on = |from: usize| if from > i { Some(from - i) } else { turns.map(|t| (from + t) - i).filter(|d| *d > 0) };
        let before = own().filter_map(|(k, s)| Some((back(s.to)?, k))).min();
        let after = own().filter_map(|(k, s)| Some((on(s.from)?, k))).min();
        let much = |d: usize| ease(1. - d as f32 / (fade + 0.5));
        let mut out = Vec::new();
        match (before, after) {
            (Some((a, k)), Some((b, l))) => {
                let x = ease(a as f32 / (a + b) as f32);
                out.extend([(k, runs[k].to - runs[k].from, much(a) * (1. - x)), (l, 0, much(b) * x)]);
            }
            (Some((a, k)), None) => out.push((k, runs[k].to - runs[k].from, much(a))),
            (None, Some((b, l))) => out.push((l, 0, much(b))),
            _ => {}
        }
        // How near the nearer of them is, whatever the other has of it.
        let near = before.map_or(0., |b| much(b.0)).max(after.map_or(0., |b| much(b.0)));
        let all: f32 = out.iter().map(|o| o.2).sum();
        if all <= 1e-4 || near <= 1e-3 { return Vec::new() }
        out.iter_mut().for_each(|o| o.2 *= near / all);
        out
    }).collect()).collect();
    for time in 0..times {
        let lies = lie(j, f, c, parts, stage, false);
        let made: Vec<(Path, Vec<f32>)> = runs.par_iter().map(|s| {
            // A hand or a sole is flat and does not turn where it lies; a knee, a seat and a back roll.
            let mut w = path(s, &lies, stage, size, matches!(parts[s.part].kind, Kind::Foot | Kind::Hand), drift);
            if parts[s.part].kind == Kind::Hand && w.out[2] > 0.7 {
                // Laid down inside a knee it would be pushed about for as long as it lies there: the whole stay goes beside it.
                let frames: Vec<usize> = (s.from..=s.to).step_by(((s.to - s.from) / 12).max(1)).collect();
                let g: Vec<_> = frames.iter().map(|i| globals(&f.joints, &c.frames[wrap(*i, n)])).collect();
                let mut go = [0f32; 3];
                for _ in 0..12 {
                    let push = frames.iter().zip(&g).fold([0.; 3], |v, (i, g)| { let k = i - s.from; add(v, j.in_flesh(g, &lies[wrap(*i, n)].at[s.part], add(w.by[k], go))) });
                    let push = mul(push, 1. / frames.len() as f32);
                    if len(push) < 0.001 * size { break }
                    go = add(go, mul(push, 1.1));
                }
                // Legs that go through where it lies are not gone round.
                if len(go) < 0.2 * size { w.by.iter_mut().for_each(|b| *b = add(*b, go)) }
            }
            // How much in them each frame then still is.
            let deep = if parts[s.part].kind != Kind::Hand { Vec::new() } else { (s.from..=s.to).map(|i| { let i = wrap(i, n); len(j.in_flesh(&globals(&f.joints, &c.frames[i]), &lies[i].at[s.part], w.by[if i >= s.from { i - s.from } else { i + n - 1 - s.from }])) }).collect() };
            (w, deep)
        }).collect();
        // A leg that goes through where a hand rests is let through: the hand would leap to its other side.
        let mut beside = vec![vec![0f32; n]; parts.len()];
        for (s, (_, deep)) in runs.iter().zip(&made).filter(|x| !x.1.1.is_empty()) {
            let own = &mut beside[s.part];
            deep.iter().enumerate().for_each(|(k, d)| own[wrap(s.from + k, n)] = 1. - ease(d / (0.03 * size)));
        }
        let soft = fade.round() as usize;
        for own in beside.iter_mut().filter(|b| b.iter().any(|x| *x > 0.)) {
            let least: Vec<f32> = (0..n).map(|i| own[i.saturating_sub(soft)..(i + soft + 1).min(n)].iter().copied().fold(1f32, f32::min)).collect();
            *own = (0..n).map(|i| { let r = i.saturating_sub(soft)..(i + soft + 1).min(n); let k = r.len() as f32; least[r].iter().sum::<f32>() / k }).collect();
        }
        let paths: Vec<Path> = made.into_iter().map(|m| m.0).collect();
        let steps: Vec<Vec<Option<f32>>> = (0..parts.len()).map(|p| steps(p, runs, &paths, n, turns, size, fade)).collect();
        // How far a stay has a place of a part moved, from where the clip has it.
        let moved = |(k, at, _): (usize, usize, f32), p: V3| -> V3 {
            let w = &paths[k];
            let to = add(add(w.middle[at], w.by[at]), super::math::turn(super::math::axis(w.out, w.turn[at]), sub(p, w.middle[at])));
            let d = sub(to, p);
            add(sub(d, mul(w.out, dot(d, w.out))), mul(w.out, -w.low[at]))
        };
        // The whole body first goes where its rests have it on average, legs and seat before hands.
        let shift: Vec<V3> = (0..n).map(|i| {
            let mut s = ([0f32; 3], 0.02f32);
            for (p, own) in leads[i].iter().enumerate() {
                for l in own {
                    let w = l.2 * match parts[p].kind { Kind::Hand | Kind::Elbow | Kind::Head => 0.12, _ => 1. };
                    s = (add(s.0, mul(moved(*l, paths[l.0].middle[l.1]), w)), s.1 + w);
                }
            }
            mul(s.0, 1. / s.1)
        }).collect();
        let get = |v: &[Vec<f32>], i: i64| -> usize { turns.map_or(i.clamp(0, v.len() as i64 - 1), |t| i.rem_euclid(t as i64)) as usize };
        // A tenth of a second either way for a person, longer for what is larger.
        let wide = (fps * 0.09 * size.sqrt()).round().max(1.) as i64;
        let even = |v: &[Vec<f32>]| -> Vec<Vec<f32>> {
            (0..n as i64).into_par_iter().map(|i| {
                let mut s = (vec![0f32; v[0].len()], 0f32);
                for k in -2 * wide..=2 * wide {
                    let w = (-(k as f32 / wide as f32).powi(2) / 2.).exp();
                    s.0.iter_mut().zip(&v[get(v, i + k)]).for_each(|(s, x)| *s += x * w);
                    s.1 += w;
                }
                s.0.iter().map(|x| x / s.1).collect()
            }).collect()
        };
        let shift: Vec<Vec<f32>> = even(&shift.iter().map(|v| v.to_vec()).collect::<Vec<_>>());
        // What each frame asks: each part where its stay has it, and on its way between two as far
        // off from where the clip has it as the one it leaves and then the one it comes to.
        let by: Vec<_> = c.frames.par_iter().map(|p| j.moves(&globals(&f.joints, p))).collect();
        let asks: Vec<Ask> = (0..n).into_par_iter().map(|i| {
            // A part far from everything is not looked at.
            let near = (0..parts.len()).filter(|p| !leads[i][*p].is_empty() || steps[*p][i].is_some() || lies[i].low[*p].is_some_and(|l| l.0 < 0.15 * size)).collect();
            let mut a = Ask { clear: clear[i], near, ..Default::default() };
            let d: V3 = std::array::from_fn(|k| shift[i][k]);
            for (p, own) in leads[i].iter().enumerate().filter(|(_, l)| !l.is_empty()) {
                let part = &parts[p];
                let much: f32 = own.iter().map(|l| l.2).sum();
                let main = own.iter().max_by(|a, b| a.2.total_cmp(&b.2)).map_or(0, |l| l.0);
                let (on, out) = (runs[main].on, paths[main].out);
                let at = &lies[i].at[p];
                let far: Vec<f32> = at.iter().map(|p| stage.from(on, *p, 0.6 * size).map_or(f32::MAX, |o| o.far)).collect();
                let low = far.iter().copied().fold(f32::MAX, f32::min);
                if low == f32::MAX { continue }
                let goes = |p: V3| own.iter().fold(mul(d, 1. - much), |s, l| add(s, mul(moved(*l, p), l.2)));
                let knee = part.kind == Kind::Foot && parts.iter().position(|q| q.kind == Kind::Knee && q.name.ends_with(&part.name[4..])).is_some_and(|q| !leads[i][q].is_empty());
                let laid = if named { f32::from(part.kind == Kind::Hand) } else { flat(part, looks(part, j, &start[i], out)) };
                // The points that touch, few and apart; of a hand that is laid down its palm's, as the fingers open.
                let palm = |v: usize| laid < 0.5 || part.skin[v].1[0].0 as usize == part.bone;
                let mut pins: Vec<usize> = Vec::new();
                let under = (0..far.len()).filter(|v| palm(*v)).map(|v| far[v]).fold(f32::MAX, f32::min);
                for _ in 0..3 {
                    let next = (0..far.len()).filter(|v| palm(*v) && far[*v] < under + 0.012 * size).max_by(|a, b| {
                        let d = |v: usize| pins.iter().map(|p| len(sub(at[*p], at[v]))).fold(if pins.is_empty() { 1. - far[v] } else { f32::MAX }, f32::min);
                        d(*a).total_cmp(&d(*b))
                    });
                    match next { Some(v) if pins.iter().all(|p| len(sub(at[*p], at[v])) > 0.02 * size) => pins.push(v), _ => break }
                }
                let lowest = far.iter().position(|f| *f == low).unwrap_or(0);
                let high = if much > 0.9999 { 0. } else { (low + dot(goes(at[lowest]), out)).max(steps[p][i].unwrap_or(0.)) };
                let pins = pins.into_iter().map(|v| (v, add(at[v], goes(at[v])))).collect();
                // The finest of the skin against the points looked at, once they are nearly there.
                let less = if time == 0 { 0. } else {
                    let fine = Part::at(&part.all, &by[i]).iter().filter_map(|p| stage.from(on, *p, 0.6 * size)).map(|o| o.far).fold(f32::MAX, f32::min);
                    (low - fine).clamp(0., 0.01 * size)
                };
                a.rests.push(Rest { part: p, on, by: ease(much / 0.3), pins, flat: laid * much, less, high, grip: if knee { 0.2 } else { 1. } });
            }
            for (p, _) in parts.iter().enumerate().filter(|(_, p)| matches!(p.kind, Kind::Foot | Kind::Knee | Kind::Hand)) {
                if let Some(h) = steps[p][i] { a.lift.push((p, h)) }
            }
            a.beside = beside.iter().enumerate().filter(|b| b.1[i] > 0.).map(|(p, b)| (p, b[i])).collect();
            for (b, much) in &ask.held {
                if much[i] > 0. { a.hold.push((*b, start[i][*b].t, much[i])); a.turned.push((*b, start[i][*b].r, much[i])); }
            }
            a
        }).collect();
        let from: Vec<Vec<super::math::Trs>> = c.frames.iter().zip(&shift).map(|(p, d)| {
            let mut x = vec![0f32; j.n];
            x[..3].copy_from_slice(d);
            j.pose(p, &x)
        }).collect();
        let busy = |a: &Ask, i: usize| !a.rests.is_empty() || !a.hold.is_empty() || lies[i].low.iter().flatten().any(|l| l.0 < 0.);
        let mut x: Vec<Vec<f32>> = from.par_iter().zip(&asks).enumerate().map(|(i, (p, a))| {
            let mut x = vec![0f32; j.n];
            if busy(a, i) { j.least(p, &mut x, parts, stage, a, None, 30) }
            x
        }).collect();
        for _ in 0..6 {
            let near = even(&x);
            // From what those round it have, so that all find the same way of doing it.
            let last = std::mem::take(&mut x);
            x = near.par_iter().zip(from.par_iter().zip(&asks)).map(|(m, (p, a))| {
                let mut x = m.clone();
                j.least(p, &mut x, parts, stage, a, Some((m, 5.)), 10);
                x
            }).collect();
            // Done once none moves by half a tenth of a millimetre or a hundredth of a degree.
            if last.iter().flatten().zip(x.iter().flatten()).all(|(a, b)| (a - b).abs() < 2e-4) { break }
        }
        // A finger in the floor may come out of it straight or curled: from one frame that found the one to the next that found the other it goes
        // over a few. What of it that leaves in there is laid flat with the other fingers of a clip, `loose::lay`.
        let soft = even(&x);
        for k in j.fingers() {
            let leaps: Vec<usize> = (1..n).filter(|i| (x[*i][k] - x[i - 1][k]).abs() > 0.17).collect();
            for i in 0..n {
                let far = leaps.iter().map(|l| (i as f32 + 0.5 - *l as f32).abs()).fold(f32::MAX, f32::min) / wide as f32;
                let much = ease(2. - far / 2.);
                if much > 0. { x[i][k] += (soft[i][k] - x[i][k]) * much }
            }
        }
        if let Some(t) = turns { x[t] = x[0].clone() }
        c.frames.iter_mut().zip(from.iter().zip(&x)).for_each(|(p, (f, x))| *p = j.pose(f, x));
    }
}

/// One thing wrong with how a finished clip's body meets what is round it: hands, knees and the
/// rest in a surface, over it while they rest on it, or sliding on it. Feet on the floor are
/// [`super::motion`]'s own to say.
pub fn wrong(f: &Figure, c: &Clip, say: &mut super::sense::Say) {
    use crate::check::Severity::{Error, Warning};
    let parts = parts::of(f);
    let Ok(j) = Joints::new(f, &parts) else { return };
    if parts.is_empty() || c.frames.len() < 3 { return }
    let lies = lie(&j, f, c, &parts, &c.stage, false);
    let mut runs = stays(&lies, &parts, &c.stage, j.size, c.fps, 0.5, c.looped);
    // What rolls or falls slides by intent.
    runs.retain(|s| !(s.from..=s.to).any(|i| c.is_tossed(i)));
    // A knee or an elbow by a rung does not rest on it, in a body that hangs and climbs.
    // Borne by its hands, or crawling flat, a seat or a knee goes along what it is on: only the rest before that or after it counts.
    for s in runs.iter_mut().filter(|s| matches!(parts[s.part].kind, Kind::Knee | Kind::Elbow | Kind::Seat | Kind::Back)) {
        let free = |i: &usize| c.borne(wrap(*i, lies.len())).is_none();
        let Some(from) = (s.from..=s.to).find(free) else { s.to = 0; continue };
        (s.from, s.to) = (from, (from..=s.to).find(|i| !free(i)).map_or(s.to, |i| i - 1));
    }
    runs.retain(|s| s.to > s.from);
    // A foot that goes by the side of a step does not stand on it.
    runs.retain(|s| parts[s.part].kind != Kind::Foot || s.on == 0 || { let l = &lies[wrap((s.from + s.to) / 2, lies.len())]; l.at[s.part].iter().filter_map(|p| c.stage.from(s.on, *p, 0.03 * j.size.max(0.4))).any(|o| o.out[2] > 0.5) });
    // Nor does a knee by the side of a bench rest on it, once its body has got up from there.
    for r in runs.iter_mut().filter(|r| parts[r.part].kind == Kind::Knee && r.on > 0) {
        let by = |i: usize| lies[wrap(i, lies.len())].low[r.part].is_none_or(|l| l.3[2] < 0.5);
        while r.from < r.to && by(r.from) { r.from += 1 }
        while r.to > r.from && by(r.to) { r.to -= 1 }
    }
    // Nor does one that comes down onto a step, or a hand onto a rail, rest there before it is on it.
    for r in runs.iter_mut().filter(|r| matches!(parts[r.part].kind, Kind::Foot | Kind::Hand) && r.on > 0) {
        let near = 0.012 * j.size;
        // The face of the next step, a hair before the toes, is not what a foot comes down on.
        let off = |i: usize| { let l = &lies[wrap(i, lies.len())]; if parts[r.part].kind == Kind::Foot { !l.at[r.part].iter().filter_map(|p| c.stage.from(r.on, *p, near)).any(|o| o.out[2] > 0.5) } else { l.low[r.part].is_none_or(|l| l.0 > near) } };
        while r.from < r.to && off(r.from) { r.from += 1 }
        while r.to > r.from && off(r.to) { r.to -= 1 }
        // One that catches an edge slaps onto it and is drawn to the lip: it rests from when it has hold.
        let limb = ["hand_l", "hand_r"].iter().position(|n| *n == parts[r.part].name);
        if let Some(w) = c.roam.grips.iter().filter(|g| Some(g.0) == limb).map(|g| g.1.map(|t| t * c.fps)).find(|w| w[0] <= r.to as f32 && w[1] >= r.from as f32) {
            (r.from, r.to) = (r.from.max(w[0].ceil() as usize), r.to.min(w[1] as usize).max(r.from.max(w[0].ceil() as usize)));
        }
    }
    let mut told = told(&lies, &runs, &c.stage, j.size);
    // How high it is while it comes down and gets up says nothing: only the time between counts.
    let edge = (c.fps * 0.2 * j.size.sqrt()).round() as usize;
    for (t, s) in told.iter_mut().zip(&runs) {
        (t.floats, t.at[1]) = (0., s.from);
        for i in s.from + edge..(s.to + 1).saturating_sub(edge) {
            if let Some(l) = lies[wrap(i, lies.len())].low[s.part].filter(|l| l.0 * 1e3 > t.floats) { (t.floats, t.at[1]) = (l.0 * 1e3, wrap(i, lies.len())) }
        }
    }
    let time = |i: usize| (i as f32 / c.fps * 100.).round() / 100.;
    let (cm, big) = (|x: f32| x * 100., j.size.max(0.4));
    let fix = "touch() puts what rests on its surface and keeps it there";
    for (k, part) in parts.iter().enumerate() {
        let foot = |on: usize| part.kind == Kind::Foot && on == 0;
        // What a hand has hold of it is in by a hair, and runs along as it comes and goes.
        let busy = |on: usize, i: usize| part.kind == Kind::Hand && !c.props.is_empty() && super::grab::busy(c, &part.skin.iter().map(|s| s.1[0].0 as usize).chain(part.skin.iter().filter_map(|s| f.joints[s.1[0].0 as usize].parent)).collect::<Vec<_>>(), on, i as f32 / c.fps);
        // The deepest it ever is, resting or not.
        let deep = lies.iter().enumerate().filter_map(|(i, l)| Some((i, l.low[k].filter(|l| !foot(l.1) && !busy(l.1, i))?))).min_by(|a, b| a.1.0.total_cmp(&b.1.0));
        if let Some((i, l)) = deep.filter(|d| d.1.0 < -0.012 * big) {
            // Of a hand, the finger.
            let bone = &f.joints[part.skin[l.2].1[0].0 as usize].name;
            let which = if part.kind == Kind::Hand && !bone.starts_with("hand") { format!("{} ({bone})", part.name) } else { part.name.clone() };
            say("touch", if l.0 < -0.03 * big { Error } else { Warning }, format!("{which} is {:.1} cm into {} at {} s", cm(-l.0), c.stage.name(l.1), time(i)), fix);
        }
        // What has hold of a rung or an edge is on it, all the while.
        let limb = ["hand_l", "hand_r", "foot_l", "foot_r"].iter().position(|n| *n == part.name);
        let off = c.roam.grips.iter().filter(|g| Some(g.0) == limb).flat_map(|g| {
            let [a, b] = g.1.map(|t| t * c.fps);
            (a.ceil() as usize..=(b.floor() as usize).min(lies.len() - 1)).filter_map(|i| lies[i].low[k].map(|l| (i, l)).or(Some((i, (0.5 * j.size, 0, 0, [0.; 3])))))
        }).max_by(|a, b| a.1.0.total_cmp(&b.1.0));
        if let Some((i, l)) = off.filter(|o| o.1.0 > 0.02 * big) {
            say("touch", if l.0 > 0.05 * big { Error } else { Warning }, format!("{} is {:.1} cm beside what it holds at {} s", part.name, cm(l.0), time(i)), "out of its reach, or moved by what came after: a lower `rung`, `high`, a slower or shorter move; or leave that limb out of what is keyed on top");
        }
        let own = || runs.iter().zip(&told).filter(|(s, _)| s.part == k && !foot(s.on) && !busy(s.on, (s.from + s.to) / 2));
        if let Some((s, t)) = own().max_by(|a, b| a.1.slid.total_cmp(&b.1.slid)).filter(|x| x.1.slid > if matches!(part.kind, Kind::Elbow | Kind::Back | Kind::Seat) { 60. } else { 30. } * big) {
            say("touch", if t.slid > 80. * big { Error } else { Warning }, format!("{} slides {:.1} cm on {} while it rests, from {} s", part.name, t.slid / 10., c.stage.name(s.on), time(s.from)), fix);
        }
        if let Some((s, t)) = own().filter(|_| matches!(part.kind, Kind::Knee | Kind::Seat) && c.roam.under.is_none()).max_by(|a, b| a.1.floats.total_cmp(&b.1.floats)).filter(|x| x.1.floats > 20. * big) {
            say("touch", Warning, format!("{} is {:.1} cm over {} at {} s, where it should rest", part.name, t.floats / 10., c.stage.name(s.on), time(t.at[1])), fix);
        }
    }
}

/// Where knees, hands, elbows, a seat or a back carry a body, each frame, on the ground; none where only feet may.
pub fn carriers(f: &Figure, c: &Clip, near: f32) -> Vec<Vec<[f32; 2]>> {
    let mut parts = parts::of(f);
    parts.retain(|p| p.kind != Kind::Foot);
    let Ok(j) = Joints::new(f, &parts) else { return Vec::new() };
    if parts.is_empty() || f.mesh.faces() == 0 { return Vec::new() }
    lie(&j, f, c, &parts, &c.stage, false).iter().map(|l| l.at.iter().zip(&l.low).filter(|(_, low)| low.is_some_and(|l| l.0 < near)).flat_map(|(at, _)| at.iter().filter(|p| c.stage.off(**p, near).is_some()).map(|p| [p[0], p[1]])).collect()).collect()
}

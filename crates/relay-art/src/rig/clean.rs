//! Motion capture put right: what a marker did that no body does taken out, and the rest left as
//! it was played.
//!
//! In order: poses that leap away and back within a tenth of a second, and bones that flip over and
//! back; shaking, each bone smoothed over as many frames as its own noise allows, so a sharp blow keeps
//! its edge; the floor put where the feet stand, and a steady wander taken out; a stretch that
//! repeats cut out and closed; feet that stand held to one place; keys thinned to a stated error.
//! Each says in numbers what it found and what it left.

use super::act::{in_place, limb, meet};
use super::feet::{hold, Stand};
use super::math::{degrees, inv, norm, qmul, slerp, Trs, Q};
use super::moved::plain;
use super::{globals, motion, Clip, Figure};
use rayon::prelude::*;
use relay_mesh::math::{len, lerp, mul, sub, V3};
use serde_json::{json, Value};

/// What a clip is cleaned of.
#[derive(Debug, Clone, PartialEq, serde::Serialize)]
pub struct Clean {
    pub pops: bool,
    /// How much shaking goes: 1 what is surely noise, 0 none.
    pub jitter: f64,
    pub feet: bool,
    /// A wander over the clip's length, in place, heading and height.
    pub drift: bool,
    /// A loop cut out, so many seconds long at least and at most.
    pub cycle: Option<[f64; 2]>,
    /// Keys left out where nothing moves by more, in metres.
    pub thin: Option<f64>,
}

/// How a note about a loop that hardly is one begins: [`motion::measure`] files it under loops.
pub const POOR_LOOP: &str = "the best loop";

fn round(x: f32, by: f32) -> f64 {
    let by = by as f64;
    (x as f64 * by).round() / by
}

/// Cleans the clip and puts what it did into its report.
pub fn clean(f: &Figure, c: &mut Clip, how: &Clean) -> Result<(), String> {
    if c.frames.len() < 5 {
        return Err("clean() needs a clip of some length: five frames at least".into());
    }
    let mut did = serde_json::Map::new();
    let (shook, unsure) = (shake(f, c), if how.feet { unsure(f, c, how.jitter > 0.) } else { Vec::new() });
    if how.pops {
        did.extend([("pops".to_string(), pops(f, c))]);
    }
    if how.jitter > 0. {
        let mut v = jitter(f, c, how.jitter as f32);
        v["shake_mm"] = json!([round(shook * 1e3, 100.), round(shake(f, c) * 1e3, 100.)]);
        did.extend([("jitter".to_string(), v)]);
    }
    if how.drift {
        did.extend([("drift".to_string(), drift(f, c)?)]);
    }
    if let Some([least, most]) = how.cycle {
        did.extend([("loop".to_string(), cut(f, c, least, most)?)]);
    }
    if how.feet {
        did.extend([("feet".to_string(), feet(f, c, &unsure))]);
    }
    if let Some(most) = how.thin {
        did.extend([("thin".to_string(), thin(f, c, most as f32))]);
    }
    c.did.push(json!({ "clean": did }));
    Ok(())
}

// ------------------------------------------------------------------ poses that are not there

/// The two ends of each short leap away and back: frames between them are off the way from one to
/// the other, by more than `least`, and got there and back in a frame, while all is calm around.
fn spikes(n: usize, frames: usize, least: f32, apart: &dyn Fn(usize, usize) -> f32, off: &dyn Fn(usize, usize, usize) -> f32) -> Vec<(usize, usize, f32)> {
    let step: Vec<f32> = (1..n).map(|i| apart(i - 1, i)).collect();
    let (mut out, mut a) = (Vec::new(), 0);
    while a + 2 < n {
        let mut found = None;
        if step[a] > least * 0.4 {
            // The shortest that explains it.
            for b in a + 2..(a + frames + 2).min(n) {
                let far = (a + 1..b).map(|k| off(k, a, b)).fold(0f32, f32::max);
                let calm = step[a.saturating_sub(3)..a].iter().chain(&step[b.min(n - 1)..(b + 3).min(n - 1)]).copied().fold(0f32, f32::max);
                if far > least && step[a] > far * 0.45 && step[b - 1] > far * 0.45 && calm < far * 0.35 && apart(a, b) < far * 0.5 {
                    found = Some((a, b, far));
                    break;
                }
            }
        }
        match found {
            Some(s) => { a = s.1; out.push(s) }
            None => a += 1,
        }
    }
    out
}

/// Leaps mended with the way between their ends, and bones that turn over for a while turned back.
fn pops(f: &Figure, c: &mut Clip) -> Value {
    let n = c.frames.len();
    let frames = ((c.fps * 0.1).round() as usize).max(1);
    let scale = motion::scale_of(&globals(&f.joints, &f.rest()));
    let by_joint: Vec<(Vec<Trs>, usize, usize, f32)> = (0..f.joints.len()).into_par_iter().map(|j| {
        let mut p: Vec<Trs> = c.frames.iter().map(|x| x[j]).collect();
        let turn = |p: &[Trs], a: usize, b: usize| degrees(qmul(inv(p[a].r), p[b].r));
        // Over and back: one turn put in at a frame, and taken out again at a later one.
        let mut flips = 0;
        let jumps: Vec<usize> = (1..n).filter(|&i| {
            let around = (i.saturating_sub(4)..(i + 4).min(n)).filter(|k| *k > 0 && *k != i).map(|k| turn(&p, k - 1, k)).fold(0f32, f32::max);
            turn(&p, i - 1, i) > 45. + around * 3.
        }).collect();
        let mut at = 0;
        while at + 1 < jumps.len() {
            let (a, b) = (jumps[at], jumps[at + 1]);
            // Put in on the bone's own side or its parent's, whichever fits: it was one and the same turn.
            let own = (qmul(inv(p[a - 1].r), p[a].r), qmul(inv(p[b].r), p[b - 1].r));
            let up = (qmul(p[a].r, inv(p[a - 1].r)), qmul(p[b - 1].r, inv(p[b].r)));
            let miss = |(x, y): (Q, Q)| degrees(qmul(inv(x), y));
            let (side, (x, y)) = if miss(own) <= miss(up) { (true, own) } else { (false, up) };
            if miss((x, y)) < 30. && b - a > 1 {
                for (k, t) in p.iter_mut().enumerate().take(b).skip(a) {
                    let q = inv(slerp(x, y, (k - a) as f32 / (b - a - 1).max(1) as f32));
                    t.r = norm(if side { qmul(t.r, q) } else { qmul(q, t.r) });
                }
                (flips, at) = (flips + 1, at + 2);
            } else {
                at += 1;
            }
        }
        let found = spikes(n, frames, 8., &|a, b| turn(&p, a, b), &|k, a, b| degrees(qmul(inv(slerp(p[a].r, p[b].r, (k - a) as f32 / (b - a) as f32)), p[k].r)));
        let mut worst = 0f32;
        for (a, b, far) in &found {
            let (x, y) = (p[*a].r, p[*b].r);
            (a + 1..*b).for_each(|k| p[k].r = slerp(x, y, (k - a) as f32 / (b - a) as f32));
            worst = worst.max(*far);
        }
        let moves = spikes(n, frames, 0.03 * scale, &|a, b| len(sub(p[a].t, p[b].t)), &|k, a, b| len(sub(p[k].t, lerp(p[a].t, p[b].t, (k - a) as f32 / (b - a) as f32))));
        for (a, b, _) in &moves {
            let (x, y) = (p[*a].t, p[*b].t);
            (a + 1..*b).for_each(|k| p[k].t = lerp(x, y, (k - a) as f32 / (b - a) as f32));
        }
        (p, found.len() + moves.len(), flips, worst)
    }).collect();
    let mut bones: Vec<(usize, &str)> = Vec::new();
    let (mut leaps, mut flips, mut worst) = (0, 0, 0f32);
    for (j, (p, a, b, w)) in by_joint.iter().enumerate() {
        if a + b > 0 {
            c.frames.iter_mut().zip(p).for_each(|(x, t)| x[j] = *t);
            bones.push((a + b, &f.joints[j].name));
            (leaps, flips, worst) = (leaps + a, flips + b, worst.max(*w));
        }
    }
    bones.sort_by_key(|b| std::cmp::Reverse(b.0));
    let mut v = json!({"mended": leaps, "turned_back": flips});
    if !bones.is_empty() {
        v["bones"] = json!(bones.iter().take(6).map(|b| b.1).collect::<Vec<_>>());
        v["worst_degrees"] = json!(round(worst, 10.));
    }
    v
}

// ------------------------------------------------------------------ shaking

/// How much numbers read one after another shake: what is left of them after everything a body
/// can do in so short a time.
fn noise(v: &[f32]) -> f32 {
    if v.len() < 13 {
        return 0.;
    }
    // Differences of differences: a swing of three a second leaves a thousandth of itself in the
    // sixth, noise thirty times itself.
    let mut d: Vec<f32> = v.to_vec();
    let mut left = |times: usize, whole: f32| {
        for _ in 0..times {
            d = d.windows(2).map(|w| w[1] - w[0]).collect();
        }
        let mut a: Vec<f32> = d.iter().map(|x| x.abs()).collect();
        a.sort_by(f32::total_cmp);
        // Noise is there all through, what a body does is not: by the middle, or the quietest quarter if that says less.
        // Noise is there all through and spread as chance spreads it; what a body does comes and goes.
        // So by the middle, or by the quieter ones if those say less, and not at all if they say much less.
        let [tenth, quarter, half] = [(10, 0.1257), (4, 0.3186), (2, 0.6745)].map(|(k, of)| a[a.len() / k] / of);
        let (some, few) = (quarter / half.max(1e-12), tenth / half.max(1e-12));
        half.min(quarter) * ((some - 0.4) / 0.25).clamp(0., 1.) * ((few - 0.25) / 0.3).clamp(0., 1.) / whole.sqrt()
    };
    let (six, eight) = (left(6, 924.), left(2, 12870.));
    // Noise says the same in both; quick limbs say less the further one looks.
    if six > 0. { six * ((eight / six - 0.45) / 0.3).clamp(0., 1.) } else { 0. }
}

/// How far, in metres, the bone that shakes most shakes, over the whole clip.
fn shake(f: &Figure, c: &Clip) -> f32 {
    let g: Vec<Vec<Trs>> = c.frames.iter().map(|p| globals(&f.joints, p)).collect();
    (0..f.joints.len()).into_par_iter().map(|j| (0..3).map(|k| noise(&g.iter().map(|g| g[j].t[k]).collect::<Vec<_>>()).powi(2)).sum::<f32>().sqrt()).reduce(|| 0., f32::max)
}

/// The numbers smoothed, each frame over as wide a stretch as says the same as a narrower one
/// within its noise `s`: wide where a body is still or goes evenly, not at all through a blow.
fn smooth<const N: usize>(v: &[[f32; N]], s: [f32; N], much: f32, most: usize, looped: bool) -> Vec<[f32; N]> {
    let n = v.len() as i64;
    let at = |i: i64| -> [f32; N] {
        if (0..n).contains(&i) {
            v[i as usize]
        } else if looped {
            v[i.rem_euclid(n - 1) as usize]
        } else {
            // On past an end as it came there.
            let k = i.clamp(0, n - 1);
            let (a, b) = (v[k as usize], v[(2 * k - i).clamp(0, n - 1) as usize]);
            std::array::from_fn(|x| 2. * a[x] - b[x])
        }
    };
    // A curve of the second order laid through `2 h + 1` frames, read at the middle one.
    let fit = |i: i64, h: i64| -> ([f32; N], f32) {
        let hf = h as f32;
        let whole = (2. * hf - 1.) * (2. * hf + 1.) * (2. * hf + 3.);
        let w = |k: i64| 3. * (3. * hf * hf + 3. * hf - 1. - 5. * (k * k) as f32) / whole;
        ((-h..=h).fold([0.; N], |t, k| { let (a, w) = (at(i + k), w(k)); std::array::from_fn(|x| t[x] + a[x] * w) }), w(0).sqrt())
    };
    let mut wide: Vec<i64> = (0..n).map(|i| {
        let (mut lo, mut hi, mut best) = ([f32::MIN; N], [f32::MAX; N], 1);
        for h in 1..=most as i64 {
            let (m, spread) = fit(i, h);
            for ((lo, hi), (m, s)) in lo.iter_mut().zip(&mut hi).zip(m.iter().zip(s)) {
                (*lo, *hi) = (lo.max(m - 2. * much * spread * s), hi.min(m + 2. * much * spread * s));
            }
            if lo.iter().zip(&hi).any(|(a, b)| a > b) {
                break;
            }
            best = h;
        }
        best
    }).collect();
    // From one frame to the next by one at most, or the change itself would show.
    for i in 1..n as usize { wide[i] = wide[i].min(wide[i - 1] + 1) }
    for i in (1..n as usize).rev() { wide[i - 1] = wide[i - 1].min(wide[i] + 1) }
    let mut out: Vec<[f32; N]> = wide.iter().enumerate().map(|(i, h)| if *h < 2 { v[i] } else { fit(i as i64, *h).0 }).collect();
    if looped {
        out[n as usize - 1] = out[0];
    }
    out
}

fn jitter(f: &Figure, c: &mut Clip, much: f32) -> Value {
    let most = ((c.fps * 0.3).round() as usize).min(c.frames.len() / 2);
    let scale = motion::scale_of(&globals(&f.joints, &f.rest()));
    // Each bone's turns, none of them written the other way about, and how much they shake.
    let heard: Vec<(Vec<Q>, [f32; 4])> = (0..f.joints.len()).into_par_iter().map(|j| {
        let mut turns: Vec<Q> = c.frames.iter().map(|x| x[j].r).collect();
        for i in 1..turns.len() {
            if turns[i].iter().zip(turns[i - 1]).map(|(a, b)| a * b).sum::<f32>() < 0. {
                turns[i] = turns[i].map(|x| -x);
            }
        }
        let s = std::array::from_fn(|k| noise(&turns.iter().map(|q| q[k]).collect::<Vec<_>>()));
        (turns, s)
    }).collect();
    // Where most of a body shakes, none of it is still: one that says so was heard wrong.
    let mut most_do: Vec<f32> = heard.iter().map(|(_, s)| s.iter().map(|x| x * x).sum::<f32>().sqrt()).collect();
    most_do.sort_by(f32::total_cmp);
    let least = most_do[most_do.len() / 2] * 0.35;
    let done: Vec<Option<(Vec<Trs>, f32, f32)>> = (0..f.joints.len()).into_par_iter().map(|j| {
        let mut p: Vec<Trs> = c.frames.iter().map(|x| x[j]).collect();
        let (turns, s) = &heard[j];
        let still = turns.iter().all(|q| *q == turns[0]);
        let s = s.map(|x| if still { 0. } else { x.max(least) });
        let sign: f32 = turns[0].iter().zip(turns[turns.len() - 1]).map(|(a, b)| a * b).sum();
        let looped = c.looped && sign > 0.;
        let shakes = 2. * s.iter().map(|x| x * x).sum::<f32>().sqrt().to_degrees();
        let to: [f32; 3] = std::array::from_fn(|k| noise(&p.iter().map(|t| t.t[k]).collect::<Vec<_>>()));
        let (turned, moved) = (shakes > 0.015, len(to) > 5e-5 * scale);
        if !turned && !moved {
            return None;
        }
        let mut far = 0f32;
        if turned {
            for (t, q) in p.iter_mut().zip(smooth(turns, s, much, most, looped)) {
                let q = norm(q);
                far = far.max(degrees(qmul(inv(t.r), q)));
                t.r = q;
            }
        }
        if moved {
            let v: Vec<V3> = p.iter().map(|t| t.t).collect();
            p.iter_mut().zip(smooth(&v, to, much, most, c.looped)).for_each(|(t, v)| t.t = v);
        }
        Some((p, shakes, far))
    }).collect();
    let (mut bones, mut worst, mut far) = (0, (0f32, ""), 0f32);
    for (j, d) in done.iter().enumerate() {
        let Some((p, shakes, most)) = d else { continue };
        c.frames.iter_mut().zip(p).for_each(|(x, t)| x[j] = *t);
        (bones, far) = (bones + 1, far.max(*most));
        if *shakes > worst.0 {
            worst = (*shakes, &f.joints[j].name);
        }
    }
    let mut v = json!({"bones": bones});
    if bones > 0 {
        v["most"] = json!({"bone": worst.1, "degrees": round(worst.0, 100.)});
        v["changed_degrees"] = json!(round(far, 10.));
    }
    v
}

// ------------------------------------------------------------------ the floor, and wandering

/// The bone that carries all others and moves: the hips, or the first bone.
fn body(f: &Figure) -> usize {
    f.joints.iter().position(|j| plain(&j.name) == "pelvis").unwrap_or(0)
}

/// Every pose moved in the model's axes, by its body bone.
fn shift(f: &Figure, c: &mut Clip, by: impl Fn(usize, Trs) -> Trs) {
    let b = body(f);
    for (i, p) in c.frames.iter_mut().enumerate() {
        let g = globals(&f.joints, p);
        let to = by(i, g[b]);
        p[b] = f.joints[b].parent.map_or(to, |u| to.from(&g[u]));
    }
}

/// A steady wander from the clip's start to its end taken out: where it is, how high, which way it faces.
fn drift(f: &Figure, c: &mut Clip) -> Result<Value, String> {
    let (b, n) = (body(f), c.frames.len());
    let g = |i: usize| globals(&f.joints, &c.frames[i])[b];
    let (first, last) = (g(0), g(n - 1));
    let d = sub(last.t, first.t);
    let turned = super::whole::yaw_of(qmul(last.r, inv(first.r)));
    let round_by = 2. * turned[2].atan2(turned[3]);
    let round_by = (round_by + std::f32::consts::PI).rem_euclid(std::f32::consts::TAU) - std::f32::consts::PI;
    let scale = motion::scale_of(&globals(&f.joints, &f.rest()));
    if d[0].hypot(d[1]) > 0.6 * scale || round_by.abs().to_degrees() > 40. {
        return Err(format!("clean() `drift` is for a clip that means to stay: this one goes {:.2} m and turns {:.0} degrees; loop= cuts a cycle out of a walk, in_place() keeps it over one spot", d[0].hypot(d[1]), round_by.to_degrees()));
    }
    shift(f, c, |i, t| {
        let x = i as f32 / (n - 1) as f32;
        let q = super::math::axis([0., 0., 1.], -round_by * x);
        // Turned about where it stands, then put back.
        Trs { t: sub(t.t, mul(d, x)), r: norm(qmul(q, t.r)), s: t.s }
    });
    Ok(json!({"cm": round(d[0].hypot(d[1]) * 100., 10.), "height_cm": round(d[2] * 100., 10.), "degrees": round(round_by.to_degrees(), 10.)}))
}

// ------------------------------------------------------------------ a loop

/// The stretch whose end is most like its start, as it is and as it moves, cut out and closed.
/// Where the body goes over the ground meanwhile, that is taken out: it stays over one spot.
fn cut(f: &Figure, c: &mut Clip, least: f64, most: f64) -> Result<Value, String> {
    let (n, fps) = (c.frames.len(), c.fps as f64);
    let (a, b) = ((least * fps).round().max(4.) as usize, ((most * fps).round() as usize).min(n - 1));
    if a > b {
        return Err(format!("clean() `loop` of {least:.2} s at least does not fit a clip of {:.2} s", c.length()));
    }
    let at = body(f);
    // Where each bone is from where the hips stand, fingers left out: they are many and say little.
    let fine = ["thumb", "index", "middle", "ring", "pinky", "metacarpal", "ik_", "twist"];
    let bones: Vec<usize> = (0..f.joints.len()).filter(|&j| !fine.iter().any(|k| plain(&f.joints[j].name).contains(k))).collect();
    let place: Vec<Vec<V3>> = c.frames.iter().map(|p| { let g = globals(&f.joints, p); let h = g[at].t; bones.iter().map(|&j| sub(g[j].t, [h[0], h[1], 0.])).collect() }).collect();
    // How each will have moved in a tenth of a second, as far as the clip says.
    let ahead = ((fps * 0.05).round() as usize).max(1);
    let goes: Vec<Vec<V3>> = (0..n).map(|i| {
        let (x, y) = (i.saturating_sub(ahead), (i + ahead).min(n - 1));
        place[x].iter().zip(&place[y]).map(|(p, q)| mul(sub(*q, *p), 2. * ahead as f32 / (y - x) as f32)).collect()
    }).collect();
    let apart = |x: &[V3], y: &[V3]| x.iter().zip(y).map(|(p, q)| { let d = sub(*p, *q); d[0] * d[0] + d[1] * d[1] + d[2] * d[2] }).sum::<f32>();
    // Long takes are looked through coarsely first.
    let skip = (n / 900).max(1);
    let cost = |i: usize, j: usize| ((apart(&place[i], &place[j]) + apart(&goes[i], &goes[j])) / bones.len() as f32).sqrt();
    let all: Vec<(f32, usize, usize)> = (0..n - a).into_par_iter().step_by(skip).flat_map_iter(|i| (i + a..=(i + b).min(n - 1)).step_by(skip).map(move |j| (i, j))).map(|(i, j)| (cost(i, j), i, j)).collect();
    let best = all.iter().map(|x| x.0).fold(f32::MAX, f32::min);
    let scale = motion::scale_of(&globals(&f.joints, &f.rest()));
    // Of those that meet as well, the longest: it repeats itself least.
    let (_, i, j) = *all.iter().filter(|x| x.0 <= best * 1.25 + 0.002 * scale).max_by(|x, y| (x.2 - x.1).cmp(&(y.2 - y.1)).then(y.0.total_cmp(&x.0)).then(y.1.cmp(&x.1))).ok_or("clean() found no loop")?;
    let (mut i, mut j) = (i, j);
    if skip > 1 {
        let near = |k: usize| k.saturating_sub(skip)..=(k + skip).min(n - 1);
        (_, i, j) = near(i).flat_map(|x| near(j).map(move |y| (x, y))).filter(|(x, y)| y - x >= a && y - x <= b).map(|(x, y)| (cost(x, y), x, y)).min_by(|x, y| x.0.total_cmp(&y.0)).unwrap_or((0., i, j));
    }
    let off = cost(i, j);
    c.frames = c.frames[i..=j].to_vec();
    if !c.morphs.is_empty() {
        c.morphs = c.morphs[i..=j].to_vec();
    }
    c.looped = true;
    let hips = |p: &[Trs]| globals(&f.joints, p)[at].t;
    let goes = sub(hips(&c.frames[j - i]), hips(&c.frames[0]));
    let far = goes[0].hypot(goes[1]);
    if far > 0.1 * scale {
        in_place(f, c)?;
    }
    let long = c.length() as f64;
    meet(c, (long * 0.25).min(0.25));
    let mut v = json!({"from": round(i as f32 / c.fps, 1000.), "to": round(j as f32 / c.fps, 1000.), "missed_cm": round(off * 100., 100.)});
    if far > 0.1 * scale {
        v["went_m"] = json!(round(far, 1000.));
    }
    if off > 0.06 * scale {
        c.notes.push(format!("{POOR_LOOP} in this take still misses by {:.0} cm at its end, and was blended over: give clean() a wider loop=(least, most), or a longer take", off * 100.));
    }
    Ok(v)
}

// ------------------------------------------------------------------ feet

/// The lowest of a foot each frame, how high over the floor and how fast it goes over the ground.
fn tread(f: &Figure, c: &Clip, foot: usize, way: [f32; 3]) -> (Vec<f32>, Vec<[f32; 2]>) {
    let sole = motion::Skin::of(f, foot, &globals(&f.joints, &f.rest()), 300);
    let at: Vec<Vec<V3>> = c.frames.iter().map(|p| sole.at(f, p)).collect();
    let low = at.iter().map(|p| p.iter().map(|q| q[2]).fold(f32::MAX, f32::min)).collect();
    let goes = at.windows(2).map(|w| {
        let k = (0..w[0].len()).min_by(|x, y| (w[0][*x][2] + w[1][*x][2]).total_cmp(&(w[0][*y][2] + w[1][*y][2]))).unwrap_or(0);
        let (p, q) = (w[0][k], w[1][k]);
        [(q[0] - p[0]) * c.fps - way[0] + way[2] * p[1], (q[1] - p[1]) * c.fps - way[1] - way[2] * p[0]]
    }).collect();
    (low, goes)
}

/// When a foot stands, in frames: low, and slow over the ground, for a tenth of a second at least.
/// What still shakes is looked at over a few frames, and given as much more room as it shakes.
fn stood(low: &[f32], goes: &[[f32; 2]], [sway, shakes]: [f32; 2], fps: f32, scale: f32) -> Vec<(usize, usize)> {
    let n = goes.len();
    let wide = ((shakes / (0.03 * scale)).ceil() as usize).min((fps * 0.1) as usize);
    let near = |i: usize, by: f32| low[i].max(low[i + 1]) < by * scale + sway;
    let fast = |i: usize, wide: usize| { let (a, b) = (i.saturating_sub(wide), (i + wide + 1).min(n)); let s = goes[a..b].iter().fold([0.; 2], |s: [f32; 2], v| [s[0] + v[0], s[1] + v[1]]); s[0].hypot(s[1]) / (b - a) as f32 };
    let (most, edge) = (0.15 * scale + shakes, 0.25 * scale + shakes * 3.);
    let (mut runs, mut i): (Vec<(usize, usize)>, usize) = (Vec::new(), 0);
    while i < n {
        if !(near(i, 0.03) && fast(i, wide) < most) {
            i += 1;
            continue;
        }
        let (mut a, mut b) = (i, i);
        while b + 1 < n && near(b + 1, 0.03) && fast(b + 1, wide) < most { b += 1 }
        // Its first and last frames one by one: looked at with those beside them they seem to move.
        while a > 0 && near(a - 1, 0.02) && fast(a - 1, 0) < edge { a -= 1 }
        while b + 1 < n && near(b + 1, 0.02) && fast(b + 1, 0) < edge { b += 1 }
        i = b + 1;
        // Coming down and going up it is slow too: it stands once it is about as low as it mostly is.
        let mut all = low[a..=b + 1].to_vec();
        all.sort_by(f32::total_cmp);
        let least = all[all.len() / 2] + 0.006 * scale + sway;
        let mut b = b + 1;
        while a < b && low[a] > least { a += 1 }
        while b > a && low[b] > least { b -= 1 }
        match runs.last_mut() {
            // A stand broken for a frame or two is one, if the foot stayed low.
            Some(r) if a <= r.1 + 2 + wide && (r.1..a).all(|k| near(k, 0.02)) => r.1 = b.max(r.1),
            _ => runs.push((a, b)),
        }
    }
    runs.retain(|(a, b)| (b - a) as f32 >= fps * 0.1);
    runs
}

/// How far a foot goes over the ground while it stands, at most, and how far it is off the floor.
fn slid(low: &[f32], goes: &[[f32; 2]], fps: f32, runs: &[(usize, usize)]) -> (f32, f32) {
    runs.iter().fold((0f32, 0f32), |(far, off), (a, b)| {
        let mut at = [[0f32; 2]].to_vec();
        for v in &goes[*a..*b] {
            let p = at[at.len() - 1];
            at.push([p[0] + v[0] / fps, p[1] + v[1] / fps]);
        }
        let most = at.iter().enumerate().flat_map(|(i, p)| at[..i].iter().map(move |q| (p[0] - q[0]).hypot(p[1] - q[1]))).fold(far, f32::max);
        (most, low[*a..=*b].iter().fold(off, |m, z| m.max(z.abs())))
    })
}

/// The feet that can be put somewhere.
fn steps(f: &Figure) -> Vec<usize> {
    motion::feet(f).into_iter().filter(|j| limb(f, *j).is_some()).collect()
}

/// How far to trust each foot: how much its height and its speed shake, and still do once smoothed.
fn unsure(f: &Figure, c: &Clip, smoothed: bool) -> Vec<[f32; 2]> {
    // Smoothing takes what is quick and leaves about a third.
    let left = if smoothed { 0.35 } else { 1. };
    steps(f).par_iter().map(|j| {
        let (low, goes) = tread(f, c, *j, [0.; 3]);
        let of = |k: usize| noise(&goes.iter().map(|v| v[k]).collect::<Vec<_>>());
        [noise(&low) * 2. * left, of(0).hypot(of(1)) * left]
    }).collect()
}

fn feet(f: &Figure, c: &mut Clip, unsure: &[[f32; 2]]) -> Value {
    let scale = motion::scale_of(&globals(&f.joints, &f.rest()));
    let all = steps(f);
    if all.is_empty() {
        return json!("none found");
    }
    // The floor is where what stands is: the middle of how high the lowest foot is while it hardly moves.
    let treads = |c: &Clip, way: [f32; 3]| -> Vec<(Vec<f32>, Vec<[f32; 2]>)> { all.par_iter().map(|j| tread(f, c, *j, way)).collect() };
    let way = motion::stands(f, c, true).1;
    let flat = treads(c, way);
    let mut heights: Vec<f32> = (0..c.frames.len() - 1).filter_map(|i| {
        let (low, goes) = flat.iter().min_by(|x, y| x.0[i].total_cmp(&y.0[i]))?;
        (goes[i][0].hypot(goes[i][1]) < 0.25 * scale).then_some(low[i])
    }).collect();
    heights.sort_by(f32::total_cmp);
    let floor = if heights.len() * 5 > c.frames.len() { heights[heights.len() / 2] } else { 0. };
    if floor.abs() > 0.002 * scale {
        shift(f, c, |_, t| Trs { t: sub(t.t, [0., 0., floor]), ..t });
    }
    let way = motion::stands(f, c, true).1;
    let was = treads(c, way);
    let mut left = 0;
    let runs: Vec<Vec<(usize, usize)>> = was.iter().zip(unsure).map(|((low, goes), shakes)| {
        let r = stood(low, goes, *shakes, c.fps, scale);
        // One that goes this far meant to.
        let keep: Vec<_> = r.iter().copied().filter(|r| slid(low, goes, c.fps, &[*r]).0 < 0.15 * scale).collect();
        left += r.len() - keep.len();
        keep
    }).collect();
    let stands: Vec<Stand> = all.iter().zip(&runs).filter(|(_, r)| !r.is_empty()).map(|(j, r)| Stand { foot: *j, runs: r.clone(), high: Vec::new() }).collect();
    if !stands.is_empty() {
        hold(f, c, &stands, way);
    }
    let now = treads(c, way);
    let rows: Vec<Value> = all.iter().zip(&runs).zip(was.iter().zip(&now)).map(|((j, r), (a, b))| {
        let (x, y) = (slid(&a.0, &a.1, c.fps, r), slid(&b.0, &b.1, c.fps, r));
        json!({"bone": f.joints[*j].name, "stands": r.len(), "slid_cm": [round(x.0 * 100., 100.), round(y.0 * 100., 100.)], "off_floor_cm": [round(x.1 * 100., 100.), round(y.1 * 100., 100.)]})
    }).collect();
    let mut v = json!({"floor_moved_cm": round(-floor * 100., 100.), "each": rows});
    if left > 0 {
        v["slides_left"] = json!(left);
    }
    v
}

// ------------------------------------------------------------------ fewer keys

/// Which of a channel's frames must be keys for the rest to lie within `most` of the line between them.
fn kept(n: usize, most: f32, off: &dyn Fn(usize, usize, usize) -> f32) -> Vec<usize> {
    let (mut keys, mut todo) = (vec![0, n - 1], vec![(0, n - 1)]);
    while let Some((a, b)) = todo.pop() {
        if let Some((k, d)) = (a + 1..b).map(|k| (k, off(k, a, b))).max_by(|x, y| x.1.total_cmp(&y.1)) {
            if d > most {
                keys.push(k);
                todo.extend([(a, k), (k, b)]);
            }
        }
    }
    keys.sort_unstable();
    keys
}

/// Keys left out, bone by bone, as many as keep every bone and what hangs on it within `most`
/// metres of where it was: a hip must be nearer than a finger, for all it carries.
fn thin(f: &Figure, c: &mut Clip, most: f32) -> Value {
    let n = c.frames.len();
    let rest = globals(&f.joints, &f.rest());
    // How far what it carries reaches from each bone; an end bone, a hand's length.
    let scale = motion::scale_of(&rest);
    let reach: Vec<f32> = (0..rest.len()).map(|j| (0..rest.len()).filter(|&k| k > j && motion::under(f, k, j)).map(|k| len(sub(rest[k].t, rest[j].t))).fold(0.1 * scale, f32::max)).collect();
    // A place on each bone's end too, so that its own turning counts.
    let ends = |p: &[Trs]| -> Vec<V3> { let g = globals(&f.joints, p); g.iter().map(|x| x.t).chain(g.iter().map(|x| x.point([0.1 * scale, 0., 0.]))).chain(g.iter().map(|x| x.point([0., 0.1 * scale, 0.]))).collect() };
    let was: Vec<Vec<V3>> = c.frames.iter().map(|p| ends(p)).collect();
    let make = |share: f32| -> (Vec<Vec<Trs>>, usize, f32) {
        let tracks: Vec<(Vec<Trs>, usize)> = (0..rest.len()).into_par_iter().map(|j| {
            let p: Vec<Trs> = c.frames.iter().map(|x| x[j]).collect();
            let mut q = p.clone();
            let part = |k: usize, a: usize, b: usize| (k - a) as f32 / (b - a) as f32;
            let mut count = 0;
            let mut fill = |keys: &[usize], still: bool, put: &dyn Fn(&mut Trs, &Trs, &Trs, f32)| {
                count += if still { 0 } else { keys.len() };
                keys.windows(2).for_each(|w| (w[0] + 1..w[1]).for_each(|k| put(&mut q[k], &p[w[0]], &p[w[1]], part(k, w[0], w[1]))));
            };
            fill(&kept(n, most * share / reach[j], &|k, a, b| degrees(qmul(inv(slerp(p[a].r, p[b].r, part(k, a, b))), p[k].r)).to_radians()), p.iter().all(|t| t.r.iter().zip(p[0].r).all(|(a, b)| (a - b).abs() < 1e-6)), &|q, a, b, x| q.r = slerp(a.r, b.r, x));
            fill(&kept(n, most * share, &|k, a, b| len(sub(lerp(p[a].t, p[b].t, part(k, a, b)), p[k].t))), p.iter().all(|t| len(sub(t.t, p[0].t)) < 1e-6), &|q, a, b, x| q.t = lerp(a.t, b.t, x));
            (q, count)
        }).collect();
        let frames: Vec<Vec<Trs>> = (0..n).map(|i| tracks.iter().map(|t| t.0[i]).collect()).collect();
        let off = frames.par_iter().zip(&was).map(|(p, w)| ends(p).iter().zip(w).map(|(a, b)| len(sub(*a, *b))).fold(0f32, f32::max)).reduce(|| 0., f32::max);
        (frames, tracks.iter().map(|t| t.1).sum(), off)
    };
    // Faults of a chain add up, seldom all of them: as much to each as the whole can bear, found by trying.
    let (mut lo, mut hi, mut best) = (0f32, 1.5f32, make(0.));
    for _ in 0..7 {
        let mid = (lo + hi) / 2.;
        let m = make(mid);
        if m.2 <= most { (lo, best) = (mid, m) } else { hi = mid }
    }
    let before = make(-1.).1;
    (c.frames, c.thin) = (best.0, true);
    json!({"keys": [before, best.1], "off_mm": round(best.2 * 1e3, 100.)})
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn noise_goes_and_a_blow_stays() {
        // A slow swing, a blow of two frames, and shaking that is the same each run.
        let mut seed = 7u32;
        let mut shaky = || { seed = seed.wrapping_mul(1664525).wrapping_add(1013904223); (seed >> 8) as f32 / (1 << 24) as f32 - 0.5 };
        let truth: Vec<f32> = (0..200).map(|i| (i as f32 * 0.08).sin() + if i >= 100 { 1.5 } else { 0. }).collect();
        let heard: Vec<[f32; 1]> = truth.iter().map(|x| [x + 0.05 * shaky()]).collect();
        let s = noise(&heard.iter().map(|x| x[0]).collect::<Vec<_>>());
        assert!((s - 0.05 / 12f32.sqrt()).abs() < 0.005, "{s}");
        let out = smooth(&heard, [s], 1., 9, false);
        let miss = |v: &[[f32; 1]]| (v.iter().zip(&truth).map(|(a, b)| (a[0] - b).powi(2)).sum::<f32>() / 200.).sqrt();
        assert!(miss(&out) < miss(&heard) * 0.6, "{} {}", miss(&out), miss(&heard));
        assert!(out[100][0] - out[99][0] > 1.45, "{}", out[100][0] - out[99][0]);
        // What does not shake is not touched.
        assert!(noise(&truth) < 1e-4);
    }
}

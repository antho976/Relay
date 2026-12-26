//! What a recipe does to a clip, in the order it says: keys, hands and feet that reach and stay,
//! a planned walk, another body's clip, layers, springs, and a loop that meets. Every step works
//! on whole poses, one a frame, so any may follow any.

use super::math::{axis, between, degrees, euler, inv, norm, qmul, slerp, turn, Trs, Q, STILL};
use super::stage::Stage;
use super::{clean, feet, globals, locals, moved, motion, touch, turning, whole, Clip, Figure};
use crate::recipe::*;
use crate::solid::Files;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use std::f64::consts::{PI, TAU};

/// The clips of a recipe on its body, each said to be wrong at its own line.
/// Whether the moves of clips with a length of their own fit in it, tried on the body alone: known before all it wears
/// is made; and whether one who is to sit has something there to sit on. Whatever else is wrong is said when they are made.
pub fn soon(r: &crate::recipe::FigureRecipe, files: &Files) -> Result<(), RecipeError> {
    let some: Vec<&ClipRecipe> = r.clips.iter().filter(|c| (c.seconds.is_some() || c.acts.iter().any(|a| matches!(&a.0, Act::Go(g) if g.to == super::go::To::Sit)) && c.acts.iter().any(|a| matches!(a.0, Act::Scene { .. }))) && c.acts.iter().any(|a| matches!(a.0, Act::Play(_) | Act::Go(_))) && !c.acts.iter().any(|a| matches!(a.0, Act::Use { .. }))).collect();
    if some.is_empty() || r.parts.len() + r.plates.len() + r.clothes.len() == 0 { return Ok(()) }
    let bare = crate::recipe::FigureRecipe {
        parts: Vec::new(), clothes: Vec::new(), panels: Vec::new(), plates: Vec::new(), shoes: Vec::new(), gloves: Vec::new(), holds: Vec::new(), clips: Vec::new(), hung: Vec::new(), faces: Vec::new(),
        weights: None, texture: None, twist: None, human: r.human.clone().map(|mut h| { h.tris = 3000; h }), ..r.clone()
    };
    let Ok(f) = super::make::body(&bare, files) else { return Ok(()) };
    for c in some {
        if let Err(e) = clip(&f, c, &[], files) { if ["its acts take", "go(): its moves take", "go(\"sit\")"].iter().any(|m| e.message.starts_with(m)) { return Err(e) } }
    }
    Ok(())
}

pub fn clip(f: &Figure, r: &ClipRecipe, done: &[Clip], files: &Files) -> Result<Clip, RecipeError> {
    let fault = |at: &Span, message: String| RecipeError { at: at.clone(), message, fix: None };
    // As long as it says, or as what it is made from.
    let mut c: Option<Clip> = r.seconds.map(|s| still(f, r, s));
    // What stands round it is there from the start, wherever the recipe says so.
    let mut stage = stage(r, files)?;
    for (nth, (act, at)) in r.acts.iter().enumerate() {
        let say = |m: String| fault(&at.0, m);
        if let Act::Use { path, clip, feet, map } = act {
            let made = take(f, path.as_deref(), clip.as_deref(), *feet, map, r, done, files).map_err(say)?;
            // What a move of that clip goes on comes with it.
            if path.is_none() && made.stage.things.iter().any(|t| t.made) { stage.things.extend(made.stage.things.iter().filter(|t| t.made).cloned()); stage.floor = made.stage.floor }
            c = Some(match &c {
                // A length of its own: the clip runs that long, again and again or held.
                Some(c) => {
                    let n = c.frames.len();
                    let m = made.frames.len();
                    let of = |i: usize| if r.looped && m > 1 { i % (m - 1) } else { i.min(m - 1) };
                    Clip { frames: (0..n).map(|i| made.frames[of(i)].clone()).collect(), morphs: if made.morphs.is_empty() { c.morphs.clone() } else { (0..n).map(|i| made.morphs[of(i)].clone()).collect() }, roam: rounds(&made, c.length(), r.looped && m > 1), ..c.clone() }
                }
                None => Clip { name: r.name.clone(), looped: r.looped, ..made },
            });
            continue;
        }
        if let Act::Scene { .. } = act { continue }
        if let Act::Go(_) = act {
            // One go() after another is one performance.
            if nth > 0 && matches!(r.acts[nth - 1].0, Act::Go(_)) { continue }
            let moves: Vec<_> = r.acts[nth..].iter().map_while(|a| match &a.0 { Act::Go(g) => Some(g.clone()), _ => None }).collect();
            let fresh = !r.acts[..nth].iter().any(|a| !matches!(a.0, Act::Scene { .. } | Act::Expect(_)));
            let long = c.is_none() || !fresh;
            let first = match &c {
                Some(c) if !fresh => c.frames[c.frames.len() - 1].clone(),
                _ => stood(f, &on_the_spot(90.), &moves[0].start, done).map_err(say)?,
            };
            let mut own = c.take().unwrap_or_else(|| Clip { frames: vec![f.rest()], ..still(f, r, 1. / r.fps) });
            own.stage = stage.clone();
            super::go::go(f, &mut own, &moves, fresh && !long, first).map_err(say)?;
            stage = own.stage.clone();
            c = Some(own);
            continue;
        }
        if let Act::Roam(g) = act {
            let fresh = !r.acts[..nth].iter().any(|a| !matches!(a.0, Act::Scene { .. } | Act::Expect(_)));
            if fresh && c.is_some() { return Err(say(format!("{} says itself how long it takes: give the clip no length, and `seconds` or `speed` here", g.word()))) }
            let named = |n: &String| (!n.is_empty()).then(|| stood(f, &on_the_spot(90.), n, done)).transpose().map_err(say);
            let first = match &c { Some(c) => c.frames.last().cloned(), None => named(&g.start)? };
            let last = named(&g.stop)?;
            let mut own = c.take().unwrap_or_else(|| Clip { frames: vec![f.rest()], ..still(f, r, 1. / r.fps) });
            own.stage = stage.clone();
            super::roam::go(f, &mut own, g, fresh, first, last).map_err(say)?;
            stage = own.stage.clone();
            c = Some(own);
            continue;
        }
        if let Act::Play(_) = act {
            if nth > 0 && matches!(r.acts[nth - 1].0, Act::Play(_)) { continue }
            let plays: Vec<_> = r.acts[nth..].iter().map_while(|a| match &a.0 { Act::Play(p) => Some((**p).clone()), _ => None }).collect();
            let fresh = !r.acts[..nth].iter().any(|a| !matches!(a.0, Act::Scene { .. } | Act::Expect(_)));
            let long = c.is_some();
            let first = match &c {
                Some(c) if !fresh => Some(c.frames[c.frames.len() - 1].clone()),
                _ if plays[0].start.is_empty() => None,
                _ => Some(stood(f, &on_the_spot(90.), &plays[0].start, done).map_err(say)?),
            };
            let mut own = c.take().unwrap_or_else(|| Clip { frames: vec![f.rest()], ..still(f, r, 1. / r.fps) });
            own.stage = stage.clone();
            let (from, root) = (own.frames.len().saturating_sub(1), own.frames.last().map(|p| p[0]));
            super::acting::play(f, &mut own, &plays, fresh, long, first).map_err(say)?;
            // One that lies in the end lies on the floor with all that rests on it.
            if plays.last().is_some_and(|p| p.what == super::acting::What::Fall) {
                let end = own.length();
                let land = own.events.iter().rev().find(|e| e.name == "land").map_or(0., |e| e.t).max(from as f32 / own.fps);
                let size = motion::scale_of(&globals(&f.joints, &f.rest())).sqrt();
                let _ = touch::touch(f, &mut own, &touch::Touch { parts: &[], start: (land + 0.30 * size).min(end), end, fade: 0.25 * size, held: Vec::new() });
            }
            // Up on something its root is up there with it, and stays.
            if let (true, Some(_), Some(root)) = (!fresh, own.roam.stands, root) {
                for p in &mut own.frames[from..] {
                    for j in (1..p.len()).filter(|j| f.joints[*j].parent == Some(0)) { p[j] = p[0].then(&p[j]).from(&root) }
                    p[0] = root;
                }
            }
            stage = own.stage.clone();
            c = Some(own);
            continue;
        }
        if let Act::Grab(_) = act {
            // A hand that takes something where nothing else is told: the rest of it stands and breathes.
            if !r.acts[..nth].iter().any(|a| !matches!(a.0, Act::Scene { .. } | Act::Expect(_))) {
                let long = c.is_some();
                let mut own = c.take().unwrap_or_else(|| Clip { frames: vec![f.rest()], ..still(f, r, 1. / r.fps) });
                own.stage = stage.clone();
                let seconds = if long { own.length() as f64 } else { super::grab::needs(&r.acts) };
                let was = own.clone();
                let idle = super::acting::Play { seconds: Some(seconds), ..Default::default() };
                c = Some(match super::acting::play(f, &mut own, &[idle], true, long, None) { Ok(()) => own, Err(_) if long => was, Err(_) => Clip { stage: stage.clone(), ..still(f, r, seconds) } });
            }
        }
        if let Act::Polish(p) = act {
            if p.how == super::polish::How::Blend {
                if c.is_some() { return Err(say("blend() makes the whole clip: give the clip no length, and let nothing come before".into())) }
                let of = |n: &str| earlier(f, done, n).map_err(say);
                let made = super::polish::blend(f, of(&p.names[0])?, of(&p.names[1])?, p.much as f32, r.fps as f32, r.looped).map_err(say)?;
                c = Some(Clip { name: r.name.clone(), ..made });
                continue;
            }
        }
        if let (None, Act::Walk(w)) = (&c, act) {
            c = Some(still(f, r, if w.path.is_empty() { stride(f, w).map_err(say)? / w.speed * turning::beats(w) } else { along_path(f, w).map_err(say)?.1 }));
        }
        if let (None, Act::Turn { by, .. }) = (&c, act) {
            c = Some(still(f, r, turning::beats(&on_the_spot(*by)) * 0.95 * (gait(f, &on_the_spot(*by)).map_err(say)?.2 / 0.86).sqrt()));
        }
        let c = c.as_mut().ok_or_else(|| say("say how long the clip is, clip(name, seconds), or start it with use()".into()))?;
        c.stage = stage.clone();
        if let (Act::Walk(_) | Act::Turn { .. }, Some(Act::Roam(g))) = (act, r.acts[..nth].iter().rev().map(|a| &a.0).find(|a| matches!(a, Act::Roam(_)))) {
            return Err(say(format!("walk() and turn() make the whole clip, and what {} did before is gone: give each a clip of its own, and one after the other with then()", g.word())));
        }
        work(f, c, nth, &r.acts, done).map_err(say)?;
        stage = c.stage.clone();
    }
    let mut c = c.unwrap_or_else(|| still(f, r, 1.));
    c.props.retain(|p| p.thing.is_none_or(|k| stage.things.get(k).is_some_and(|t| t.name == p.name)));
    c.stage = stage;
    let fist = r.acts.iter().find_map(|a| match &a.0 { Act::Walk(w) => gait(f, w).ok().map(|(_, run, long)| super::stride::fist(w, run, long)), _ => None }).unwrap_or(0.);
    super::holds::drive(f, &mut c, r.acts.iter().any(|a| matches!(a.0, Act::Play(_))), fist);
    super::girth::clear(f, &mut c);
    super::helpers::drive(f, &mut c);
    super::harness::drive(f, &mut c);
    for p in c.frames.iter_mut().flatten() {
        p.r = norm(p.r);
    }
    // A quaternion and its opposite are one turn; a file's blending wants neighbours alike.
    for i in 1..c.frames.len() {
        let (a, b) = c.frames.split_at_mut(i);
        for (p, q) in a[i - 1].iter().zip(&mut b[0]) {
            if p.r.iter().zip(q.r).map(|(x, y)| x * y).sum::<f32>() < 0. {
                q.r = q.r.map(|x| -x);
            }
        }
    }
    Ok(c)
}

/// What a clip's recipe puts round the body.
fn stage(r: &ClipRecipe, files: &Files) -> Result<Stage, RecipeError> {
    let mut out = Stage::default();
    for (a, at) in &r.acts {
        let Act::Scene { things, floor } = a else { continue };
        out.floor = floor.map(|z| z as f32);
        for (name, shape) in things {
            let m = crate::shapes::shape_mesh(shape, files).map_err(|m| RecipeError { at: at.0.clone(), message: format!("scene(): {name}: {m}"), fix: None })?;
            out.put(name.clone(), m);
        }
    }
    Ok(out)
}

/// What a clip goes over and holds where it is played for so many seconds: again and again (`round`), or once and held at its end.
fn rounds(c: &Clip, seconds: f32, round: bool) -> super::roam::Roamed {
    let long = c.length();
    let n = if round { (seconds / long - 1e-3).ceil().max(1.) as usize } else { 1 };
    let of = |k: usize| c.roam.clone().timed(|w| { let w = w.map(|t| t + k as f32 * long); (w[0] < seconds).then(|| [w[0], if w[1] >= long && !round { seconds } else { w[1].min(seconds) }]) });
    let mut out = of(0);
    for k in 1..n { let r = of(k); out.borne.extend(r.borne); out.grips.extend(r.grips) }
    out.goes = c.roam.goes.map(|x| x * if round { seconds / long } else { (seconds / long).min(1.) });
    out
}

fn still(f: &Figure, r: &ClipRecipe, seconds: f64) -> Clip {
    let n = ((seconds * r.fps).round() as usize).max(1) + 1;
    Clip { name: r.name.clone(), fps: r.fps as f32, looped: r.looped, frames: vec![f.rest(); n], morphs: if f.morphs.is_empty() { Vec::new() } else { vec![vec![0.; f.morphs.len()]; n] }, ..Clip::default() }
}

#[allow(clippy::too_many_arguments)]
fn take(f: &Figure, path: Option<&str>, clip: Option<&str>, feet: bool, map: &[(String, String)], r: &ClipRecipe, done: &[Clip], files: &Files) -> Result<Clip, String> {
    let fps = r.fps as f32;
    let Some(path) = path else {
        let c = clip.ok_or("use() needs a file or a clip")?;
        let mut c = earlier(f, done, c).cloned()?;
        if c.looped && !r.looped && c.frames.len() > 2 { c.before = c.frames[c.frames.len() - 2].clone() }
        return Ok(c);
    };
    let (_, from) = files.get(path).ok_or_else(|| format!("{path} was not read"))?;
    let c = from.need(clip).map_err(|e| format!("{path}: {e}"))?;
    let c = &Clip { looped: c.looped || r.looped, ..c.clone() };
    // A body that faces another way does the same things that way: turned to face as this one does.
    let round = moved::facing(from, f);
    let faced = (round.abs() > 1.).then(|| Figure { clips: vec![c.clone()], ..(**from).clone() }.turned(round, 1.));
    let (from, c) = match &faced { Some(f) => (f, &f.clips[0]), None => (&**from, c) };
    let mut out = moved::onto(from, c, f, fps, map)?;
    if feet {
        for (j, way) in moved::footing(from, c, f, map) {
            let Some((up, mid)) = limb(f, j) else { continue };
            for (i, p) in out.frames.iter_mut().enumerate() {
                let t = i as f32 / fps * c.fps;
                let k = (t.floor() as usize).min(way.len() - 1);
                let to = lerp(way[k], way[(k + 1).min(way.len() - 1)], t.fract());
                bend(f, p, [up, mid, j], to, None, 1., 0.);
            }
        }
        // Its feet are of another shape: they stand when the other's do, on their own soles.
        let (stands, way) = moved::standing(from, c, f, fps, out.frames.len(), map);
        feet::hold(f, &mut out, &stands, way);
    }
    feet::helpers(f, &mut out);
    Ok(out)
}

/// The two bones above one, as a leg or an arm has them.
pub(crate) fn limb(f: &Figure, end: usize) -> Option<(usize, usize)> {
    let mid = f.joints[end].parent?;
    Some((f.joints[mid].parent?, mid))
}

fn bone(f: &Figure, name: &str) -> Result<usize, String> {
    f.joint(name).ok_or_else(|| {
        let names: Vec<&str> = f.joints.iter().map(|j| j.name.as_str()).collect();
        format!("no bone named {name}{}", crate::nearest(name, &names).map(|n| format!("; did you mean {n}?")).unwrap_or_default())
    })
}

// ------------------------------------------------------------------ keys

/// A value along its keys at `t`: a smooth curve that stops at each turn back, or as a key says.
/// `round`: the length of a loop, whose last key leads to its first.
pub(crate) fn along<const N: usize>(keys: &[(f64, [f32; N], Ease)], t: f64, round: Option<f64>) -> [f32; N] {
    let n = keys.len() as i64;
    let get = |i: i64| -> (f64, [f32; N], Ease) {
        match round {
            Some(l) if n > 1 || l > 0. => { let k = keys[i.rem_euclid(n) as usize]; (k.0 + i.div_euclid(n) as f64 * l, k.1, k.2) }
            _ => keys[i.clamp(0, n - 1) as usize],
        }
    };
    let i = keys.iter().filter(|k| k.0 <= t + 1e-9).count() as i64 - 1;
    if round.is_none() && (i < 0 || i == n - 1) {
        return get(i.max(0)).1;
    }
    let (a, b) = (get(i), get(i + 1));
    let span = b.0 - a.0;
    if span < 1e-9 {
        return b.1;
    }
    let x = ((t - a.0) / span) as f32;
    let straight = |x: f32| std::array::from_fn(|k| a.1[k] + (b.1[k] - a.1[k]) * x);
    match a.2 {
        Ease::Hold => return a.1,
        Ease::Linear => return straight(x),
        Ease::In => return straight(x * x * x),
        Ease::Out => return straight(1. - (1. - x).powi(3)),
        _ => {}
    }
    let slope = |i: i64| -> [f32; N] {
        let (p, q, r) = (get(i - 1), get(i), get(i + 1));
        let (h, g) = (q.0 - p.0, r.0 - q.0);
        if q.2 == Ease::Stop || h < 1e-9 || g < 1e-9 {
            return [0.; N];
        }
        std::array::from_fn(|k| {
            let (s, u) = ((q.1[k] - p.1[k]) / h as f32, (r.1[k] - q.1[k]) / g as f32);
            if s * u <= 0. {
                return 0.;
            }
            // Through the key as steep as its neighbours are, never past them.
            let m = (s * g as f32 + u * h as f32) / (h + g) as f32;
            m.signum() * m.abs().min(3. * s.abs()).min(3. * u.abs())
        })
    };
    let (m, w) = (slope(i), slope(i + 1));
    let (x2, x3, s) = (x * x, x * x * x, span as f32);
    std::array::from_fn(|k| (2. * x3 - 3. * x2 + 1.) * a.1[k] + (x3 - 2. * x2 + x) * s * m[k] + (3. * x2 - 2. * x3) * b.1[k] + (x3 - x2) * s * w[k])
}

fn sorted<T: Clone>(keys: &[(f64, T)]) -> Vec<(f64, T)> {
    let mut k = keys.to_vec();
    k.sort_by(|a, b| a.0.total_cmp(&b.0));
    k
}

/// How much of an act there is at `t`: none before `start`, all of it `fade` later. An act that
/// starts with the clip is whole from its first frame, and so at its end.
fn hold(t: f64, start: f64, end: f64, fade: f64, whole: f64) -> f32 {
    let ease = |x: f64| { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) };
    let a = if start <= 1e-6 { 1. } else if fade <= 0. { f64::from(t >= start - 1e-6) } else { ease((t - start) / fade) };
    let b = if end >= whole - 1e-6 { 1. } else if fade <= 0. { f64::from(t <= end + 1e-6) } else { ease((end - t) / fade) };
    a.min(b) as f32
}

fn key(f: &Figure, c: &mut Clip, name: &str, keys: &[KeyAt], add_on: bool) -> Result<(), String> {
    let j = bone(f, name)?;
    let rest = globals(&f.joints, &f.rest());
    let (own, g) = (f.joints[j].rest, rest[j].r);
    let up = f.joints[j].parent.map_or(STILL, |p| rest[p].r);
    let whole = c.length() as f64;
    let round = c.looped.then_some(whole).filter(|_| keys.iter().all(|k| k.t < whole - 1e-6));
    let mut keys = keys.to_vec();
    keys.sort_by(|a, b| a.t.total_cmp(&b.t));
    if keys.iter().any(|k| k.t < -1e-6 || k.t > whole + 1e-3) {
        return Err(format!("a key of {name} is outside the clip's {whole:.2} seconds"));
    }
    let mut turns: Vec<(f64, Q, Ease)> = keys.iter().filter_map(|k| Some((k.t, euler(k.rot?), k.ease))).collect();
    for i in 1..turns.len() {
        if turns[i - 1].1.iter().zip(turns[i].1).map(|(x, y)| x * y).sum::<f32>() < 0. {
            turns[i].1 = turns[i].1.map(|x| -x);
        }
    }
    let places: Vec<(f64, V3, Ease)> = keys.iter().filter_map(|k| Some((k.t, k.at?.map(|x| x as f32), k.ease))).collect();
    let fps = c.fps as f64;
    for (i, p) in c.frames.iter_mut().enumerate() {
        let t = i as f64 / fps;
        if !turns.is_empty() {
            // About the model's axes, as it stands at rest.
            let q = norm(along(&turns, t, round));
            let on = qmul(inv(g), qmul(q, g));
            p[j].r = norm(qmul(if add_on { p[j].r } else { own.r }, on));
        }
        if !places.is_empty() {
            let d = turn(inv(up), along(&places, t, round));
            p[j].t = add(if add_on { p[j].t } else { own.t }, d);
        }
    }
    Ok(())
}

// ------------------------------------------------------------------ reaching

/// Puts the end of a limb at `to`, its middle joint bent toward `pole` or the way it bends now,
/// the end turned as it was. `by`: how much of the way. `soft`: the last share of its length it
/// gives out slowly, so an arm led past its reach does not snap straight.
pub(crate) fn bend(f: &Figure, pose: &mut [Trs], [up, mid, end]: [usize; 3], to: V3, pole: Option<V3>, by: f32, soft: f32) {
    if by <= 0. {
        return;
    }
    let g = globals(&f.joints, pose);
    let (a, b, c) = (g[up].t, g[mid].t, g[end].t);
    let (la, lb) = (len(sub(b, a)), len(sub(c, b)));
    if la < 1e-5 || lb < 1e-5 {
        return;
    }
    let to = lerp(c, to, by);
    let way = sub(to, a);
    let (full, far) = ((la + lb) * 0.9995, len(way));
    let from = full * (1. - soft);
    let far = if soft > 0. && far > from { from + (full - from) * (1. - (-(far - from) / (full - from)).exp()) } else { far };
    // Never quite straight: the last degrees of a knee jump.
    let d = far.clamp((la - lb).abs() + 1e-4, full);
    let dir = unit(way);
    let side = |v: V3| sub(v, mul(dir, dot(v, dir)));
    // As it bends now; nearly straight, as it bends at rest, or as such a joint does.
    let line = unit(sub(c, a));
    let off = sub(sub(b, a), mul(line, dot(sub(b, a), line)));
    let mut out = if len(off) > la * 0.02 { side(turn(between(line, dir), off)) } else {
        let r = globals(&f.joints, &f.rest());
        let l = unit(sub(r[end].t, r[up].t));
        let at_rest = sub(sub(r[mid].t, r[up].t), mul(l, dot(sub(r[mid].t, r[up].t), l)));
        let n = moved::plain(&f.joints[mid].name);
        let guess = if n.starts_with("calf") { [0., -1., 0.] } else { [0., 1., 0.] };
        let base = f.joints[up].parent.map_or(STILL, |p| qmul(g[p].r, inv(r[p].r)));
        side(turn(base, if len(at_rest) > la * 0.02 { at_rest } else { guess }))
    };
    if let Some(p) = pole.map(|p| side(sub(p, a))).filter(|p| len(*p) > 1e-5) {
        // Turned to the pole as far as it reaches, about the line of the limb.
        let (x, y) = (dot(unit(out), unit(p)), dot(cross(unit(out), unit(p)), dir));
        out = if len(out) > 1e-5 { turn(axis(dir, y.atan2(x) * by), out) } else { p };
    }
    if len(out) < 1e-5 {
        out = side([0., -1., 0.01]);
    }
    let x = (la * la - lb * lb + d * d) / (2. * d);
    let knee = add(a, add(mul(dir, x), mul(unit(out), (la * la - x * x).max(0.).sqrt())));
    let first = norm(qmul(between(sub(b, a), sub(knee, a)), g[up].r));
    let swung = turn(qmul(first, inv(g[up].r)), sub(c, b));
    let goal = add(a, mul(dir, d));
    let carried = norm(qmul(qmul(first, inv(g[up].r)), g[mid].r));
    let second = norm(qmul(between(swung, sub(goal, knee)), carried));
    let above = f.joints[up].parent.map_or(STILL, |p| g[p].r);
    // Bones between the three, if any, ride along unturned.
    pose[up].r = norm(qmul(inv(above), first));
    let g2 = globals(&f.joints, pose);
    let p_mid = f.joints[mid].parent.map_or(STILL, |p| g2[p].r);
    pose[mid].r = norm(qmul(inv(p_mid), second));
    let g3 = globals(&f.joints, pose);
    pose[end].r = norm(qmul(inv(f.joints[end].parent.map_or(STILL, |p| g3[p].r)), g[end].r));
}

/// A limb that reaches goes over what stands in the clip and not through it: raised by as much as
/// its hand must be, early enough and for long enough that it does not leap.
fn over(f: &Figure, c: &mut Clip, limb: [usize; 3], when: impl Fn(usize) -> f32) {
    let Some(skin) = super::parts::of(f).into_iter().find(|p| p.bone == limb[2]).map(|p| p.skin) else { return };
    let size = motion::scale_of(&globals(&f.joints, &f.rest()));
    let n = c.frames.len();
    let stage = c.stage.clone();
    let need: Vec<f32> = c.frames.iter().enumerate().map(|(i, p)| {
        if when(i) <= 0. { return 0. }
        let at = super::parts::Part::at(&skin, &f.moves(p));
        let into = |z: f32| at.iter().any(|p| (1..=stage.things.len()).any(|k| stage.from(k, add(*p, [0., 0., z]), 0.).is_some_and(|o| o.far < -5e-4)));
        if !into(0.) { return 0. }
        let step = 0.02 * size;
        let Some(k) = (1..60).find(|k| !into(*k as f32 * step)) else { return 0. };
        let (mut lo, mut hi) = ((k - 1) as f32 * step, k as f32 * step);
        for _ in 0..6 { let m = (lo + hi) / 2.; if into(m) { lo = m } else { hi = m } }
        hi
    }).collect();
    if need.iter().all(|x| *x <= 0.) { return }
    let w = ((c.fps * 0.13 * size.sqrt()).round() as usize).max(1);
    let most: Vec<f32> = (0..n).map(|i| need[i.saturating_sub(w)..(i + w + 1).min(n)].iter().copied().fold(0., f32::max)).collect();
    for (i, p) in c.frames.iter_mut().enumerate() {
        let r = i.saturating_sub(w)..(i + w + 1).min(n);
        let up = most[r.clone()].iter().sum::<f32>() / r.len() as f32;
        if up <= 0. { continue }
        let g = globals(&f.joints, p);
        bend(f, p, limb, add(g[limb[2]].t, [0., 0., up]), None, 1., 0.);
        turned_to(f, p, limb[2], g[limb[2]].r, 1.);
    }
}

/// A longer chain curled until its end is at `to`, the bones by the end turning first.
pub(crate) fn curl(f: &Figure, pose: &mut [Trs], chain: &[usize], to: V3, by: f32) {
    let end = chain[0];
    let to = lerp(globals(&f.joints, pose)[end].t, to, by);
    for _ in 0..24 {
        for &j in &chain[1..] {
            let g = globals(&f.joints, pose);
            if len(sub(g[end].t, to)) < 1e-4 {
                return;
            }
            let q = slerp(STILL, between(sub(g[end].t, g[j].t), sub(to, g[j].t)), 0.6);
            let above = f.joints[j].parent.map_or(STILL, |p| g[p].r);
            pose[j].r = norm(qmul(inv(above), qmul(q, g[j].r)));
        }
    }
}

/// Where a moving target is at `t`: its keys may stand on other bones.
pub(crate) fn target(f: &Figure, rest: &[Trs], pose: &[Trs], keys: &[(f64, Spot)], t: f64) -> Result<V3, String> {
    let g = globals(&f.joints, pose);
    let at = keys.iter().map(|(k, s)| Ok((*k, match s { Spot::At(p) => p.map(|x| x as f32), Spot::On(b) => motion::place(f, &g, rest, b)? }, Ease::Smooth))).collect::<Result<Vec<_>, String>>()?;
    Ok(along(&at, t, None))
}

pub(crate) fn turned_to(f: &Figure, pose: &mut [Trs], j: usize, to: Q, by: f32) {
    let g = globals(&f.joints, pose);
    let above = f.joints[j].parent.map_or(STILL, |p| g[p].r);
    pose[j].r = norm(qmul(inv(above), slerp(g[j].r, to, by)));
}

/// A bone and the `chain` above it.
fn above(f: &Figure, j: usize, chain: u32) -> Result<Vec<usize>, String> {
    let mut line = vec![j];
    while line.len() <= chain as usize {
        line.push(f.joints[line[line.len() - 1]].parent.ok_or_else(|| format!("{} has fewer than {chain} bones above it", f.joints[j].name))?);
    }
    Ok(line)
}

/// Whether a limb is somewhere asked past its length while it should be all there.
fn reaches_past(f: &Figure, c: &Clip, w: &whole::Want) -> bool {
    c.frames.iter().zip(&w.to).filter(|(_, to)| to.1 > 0.999).any(|(p, (to, _))| {
        let g = globals(&f.joints, p);
        len(sub(*to, g[w.line[w.line.len() - 1]].t)) > w.line.windows(2).map(|b| len(sub(g[b[0]].t, g[b[1]].t))).sum::<f32>() * 0.999
    })
}

/// Whether a reach of the whole body goes with the one just before it: two hands that take one
/// thing are one move of the body, not one on top of another.
fn paired(acts: &[(Act, NoSpan)], nth: usize) -> bool {
    let body = |i: usize| match &acts[i].0 { Act::Reach { bone, body: true, .. } => Some(bone), _ => None };
    nth > 0 && body(nth).is_some_and(|b| body(nth - 1).is_some_and(|a| a != b)) && !paired(acts, nth - 1)
}

/// The hands and other ends that steps before this one put somewhere, but for those that now reach: a
/// body that moves for one more must leave them there.
fn held(f: &Figure, c: &Clip, before: &[(Act, NoSpan)], wants: &[whole::Want]) -> Vec<whole::Hold> {
    let (fps, whole, feet) = (c.fps as f64, c.length() as f64, motion::feet(f));
    let mut out: Vec<whole::Hold> = Vec::new();
    for (act, _) in before {
        let (names, chain, start, end, fade) = match act {
            Act::Reach { bone, chain, start, end, fade, .. } => (std::slice::from_ref(bone), *chain, *start, *end, *fade),
            Act::Plant { bones, start, end, fade } => (&bones[..], 2, *start, *end, *fade),
            _ => continue,
        };
        for j in names.iter().filter_map(|n| f.joint(n)).filter(|j| !feet.contains(j) && !wants.iter().any(|w| w.line.contains(j))) {
            let mut up = vec![j];
            while let Some(p) = f.joints[up[up.len() - 1]].parent.filter(|_| up.len() <= chain as usize) {
                up.push(p);
            }
            let to = (0..c.frames.len()).map(|i| hold(i as f64 / fps, start, end.unwrap_or(whole), fade, whole));
            match out.iter_mut().find(|h| h.line[0] == j) {
                Some(h) => h.by.iter_mut().zip(to).for_each(|(a, b)| *a = a.max(b)),
                None => out.push(whole::Hold { line: up, by: to.collect() }),
            }
        }
    }
    out
}

fn work(f: &Figure, c: &mut Clip, nth: usize, acts: &[(Act, NoSpan)], done: &[Clip]) -> Result<(), String> {
    let act = &acts[nth].0;
    let (fps, whole) = (c.fps as f64, c.length() as f64);
    let rest = globals(&f.joints, &f.rest());
    match act {
        Act::Use { .. } => {}
        Act::Key { bone, keys, add } => key(f, c, bone, keys, *add)?,
        Act::Face { name, keys } => {
            let i = f.morphs.iter().position(|m| m.name == *name).ok_or_else(|| format!("no face shape named {name}; it has {}", f.morphs.iter().map(|m| m.name.as_str()).collect::<Vec<_>>().join(", ")))?;
            let keys: Vec<(f64, [f32; 1], Ease)> = sorted(keys).into_iter().map(|(t, a)| (t, [a as f32], Ease::Smooth)).collect();
            let round = c.looped.then_some(whole).filter(|_| keys.iter().all(|k| k.0 < whole - 1e-6));
            for (k, m) in c.morphs.iter_mut().enumerate() {
                m[i] = along(&keys, k as f64 / fps, round)[0];
            }
        }
        Act::Reach { bone: b, to, pole, start, end, fade, rot, held: hand, chain, body } => {
            let j = bone(f, b)?;
            let line = above(f, j, *chain)?;
            let to = sorted(to);
            let end = end.unwrap_or(whole);
            if *body && !paired(acts, nth) {
                let pair = (nth + 1 < acts.len() && paired(acts, nth + 1)).then_some(nth + 1);
                let mut wants = Vec::new();
                for (act, _) in [nth].into_iter().chain(pair).map(|i| &acts[i]) {
                    let Act::Reach { bone: b, to, start, end, fade, chain, .. } = act else { continue };
                    let (to, end) = (sorted(to), end.unwrap_or(whole));
                    let to = c.frames.iter().enumerate().map(|(i, p)| { let t = i as f64 / fps; Ok((target(f, &rest, p, &to, t)?, hold(t, *start, end, *fade, whole))) }).collect::<Result<Vec<_>, String>>()?;
                    wants.push(whole::Want { line: above(f, bone(f, b)?, *chain)?, to });
                }
                let held = held(f, c, &acts[..nth], &wants);
                let did = whole::help(f, c, &wants, &held)?;
                for ((act, _), (want, far)) in [nth].into_iter().chain(pair).map(|i| &acts[i]).zip(wants.iter().zip(&did.far)) {
                    let Act::Reach { to, pole, .. } = act else { continue };
                    let to = sorted(to);
                    let past = reaches_past(f, c, want);
                    for (i, p) in c.frames.iter_mut().enumerate().filter(|(i, _)| want.to[*i].1 > 0.) {
                        let at = target(f, &rest, p, &to, i as f64 / fps)?;
                        let pole = pole.as_ref().map(|s| target(f, &rest, p, &[(0., s.clone())], 0.)).transpose()?;
                        whole::lead(f, &rest, p, &want.line, at, pole, want.to[i].1, if past { 0.03 } else { 0. }, far[i]);
                    }
                }
                if let (Some((cm, t)), Some(d)) = (whole::balance(f, c, |i| did.stood[i]), c.did.last_mut()) {
                    d["balance_cm"] = serde_json::json!((cm * 10.).round() / 10.);
                    d["balance_at"] = serde_json::json!((t * 100.).round() / 100.);
                }
            }
            // A limb is led to its full length only where its place is past it: one that can be
            // reached is reached, however near full stretch.
            let past = *chain == 2 && !*body && {
                let to = c.frames.iter().enumerate().map(|(i, p)| { let t = i as f64 / fps; Ok((target(f, &rest, p, &to, t)?, if hold(t, *start, end, *fade, whole) > 0. { 1. } else { 0. })) }).collect::<Result<Vec<_>, String>>()?;
                reaches_past(f, c, &whole::Want { line: line.clone(), to })
            };
            let mut short = (0f32, 0f64);
            for (i, p) in c.frames.iter_mut().enumerate() {
                let t = i as f64 / fps;
                let by = hold(t, *start, end, *fade, whole);
                if by <= 0. {
                    continue;
                }
                let at = target(f, &rest, p, &to, t)?;
                if *body {
                    // Done already, with the body.
                } else if *chain == 2 {
                    let pole = pole.as_ref().map(|s| target(f, &rest, p, &[(0., s.clone())], 0.)).transpose()?;
                    bend(f, p, [line[2], line[1], j], at, pole, by, if past { 0.03 * by } else { 0. });
                } else {
                    curl(f, p, &line, at, by);
                }
                if let Some(r) = rot {
                    turned_to(f, p, j, qmul(euler(*r), rest[j].r), by);
                }
                if let Some(h) = hand { let g = globals(&f.joints, p); let h = super::palm::eased(h, sub(g[j].t, g[line[1]].t)); let q = super::palm::held(f, &rest, &g[j], j, &h)?; turned_to(f, p, j, q, by) }
                let off = len(sub(globals(&f.joints, p)[j].t, at));
                if by > 0.999 && off > short.0 {
                    short = (off, t);
                }
            }
            if *chain == 2 && !c.stage.things.is_empty() {
                over(f, c, [line[2], line[1], j], |i| hold(i as f64 / fps, *start, end, *fade, whole));
            }
            let small = 0.015 * (len(rest[j].t) as f64).max(0.3) as f32;
            if short.0 > small.max(0.01) {
                c.notes.push(format!("{b} stops {:.1} cm short of its place at {:.2} s", short.0 * 100., short.1));
            }
        }
        Act::Aim { bone: b, to, start, end, fade, most } => {
            let j = bone(f, b)?;
            let to = sorted(to);
            for (i, p) in c.frames.iter_mut().enumerate() {
                let t = i as f64 / fps;
                let by = hold(t, *start, end.unwrap_or(whole), *fade, whole);
                if by <= 0. {
                    continue;
                }
                let at = target(f, &rest, p, &to, t)?;
                let g = globals(&f.joints, p);
                let ahead = turn(qmul(g[j].r, inv(rest[j].r)), [0., -1., 0.]);
                let q = between(ahead, sub(at, g[j].t));
                let q = slerp(STILL, q, (*most as f32 / degrees(q).max(1e-3)).min(1.) * by);
                turned_to(f, p, j, qmul(q, g[j].r), 1.);
            }
        }
        Act::Plant { bones, start, end, fade } => {
            if bones.is_empty() {
                let (stands, way) = motion::stands(f, c, false);
                if stands.iter().all(|s| s.runs.is_empty()) {
                    return Err("plant() found no foot that stands on the floor; name the bones to hold".into());
                }
                feet::hold(f, c, &stands, way);
            }
            let (a, b) = (*start, end.unwrap_or(whole));
            for name in bones {
                let j = bone(f, name)?;
                let (up, mid) = limb(f, j).ok_or_else(|| format!("{name} needs two bones above it to be planted"))?;
                let there = globals(&f.joints, &c.frames[((a * fps).round() as usize).min(c.frames.len() - 1)])[j];
                for (i, p) in c.frames.iter_mut().enumerate() {
                    // Whole while it stands, the fade outside.
                    let by = hold(i as f64 / fps, (a - fade).max(0.), (b + fade).min(whole), *fade, whole);
                    if by > 0. {
                        bend(f, p, [up, mid, j], there.t, None, by, 0.);
                        turned_to(f, p, j, there.r, by);
                    }
                }
            }
        }
        Act::Touch { parts, start, end, fade } => {
            let size = motion::scale_of(&rest);
            let held = held(f, c, &acts[..nth], &[]).into_iter().map(|h| (h.line[0], h.by)).filter(|h| !parts.iter().any(|p| f.joints[h.0].name == *p || p == "hands" && moved::plain(&f.joints[h.0].name).starts_with("hand_"))).collect();
            touch::touch(f, c, &touch::Touch { parts, start: *start as f32, end: end.unwrap_or(whole) as f32, fade: fade.map_or(0.25 * size.sqrt(), |x| x as f32), held })?;
        }
        Act::Walk(w) if turning::Plan::needed(w) => {
            let w = &if w.path.is_empty() { (**w).clone() } else { along_path(f, w)?.0 };
            let stand = |s: &Option<String>| s.as_ref().map(|n| stood(f, w, n, done)).transpose();
            if w.over.is_some() && c.looped { return Err("walk(over=…) goes over what stands there once: clip(…) without loop=True, and `cycles` as far as it goes".into()) }
            if c.looped && w.slope != [0.; 2] && (w.turn != 0. || !w.path.is_empty()) { return Err("walk(slope=…) in a loop goes straight on: the ground does not turn with the body, so each round would begin on another slope. clip(…) without loop=True, or leave out `turn` and `path`; slope=(0, 15) goes along it".into()) }
            let ground = match &w.over { Some(names) => super::roam::ground::Ground::scene(&c.stage, names)?, None => super::roam::ground::Ground::slope(w.slope) };
            turning::go(f, c, &turning::Plan { walk: w, turn: w.turn, start: stand(&w.start)?, stop: stand(&w.stop)?, ground })?;
        }
        Act::Walk(w) => walk(f, c, w)?,
        Act::Turn { by, stand } => {
            let w = on_the_spot(*by);
            let p = stood(f, &w, stand, done)?;
            turning::go(f, c, &turning::Plan { walk: &w, turn: *by, start: Some(p.clone()), stop: Some(p), ground: super::roam::ground::Ground::slope([0.; 2]) })?;
        }
        Act::Layer { clip, bones, weight, start, fade, add } => {
            let l = earlier(f, done, clip)?.clone();
            let tops = bones.iter().map(|b| bone(f, b)).collect::<Result<Vec<_>, _>>()?;
            let on: Vec<bool> = (0..f.joints.len()).map(|j| tops.is_empty() || tops.iter().any(|t| motion::under(f, j, *t))).collect();
            let first = l.at(0.);
            let end = if c.looped && l.looped { whole } else { start + l.length() as f64 };
            for (i, p) in c.frames.iter_mut().enumerate() {
                let t = i as f64 / fps;
                let by = hold(t, *start, end, *fade, whole) * *weight as f32;
                if by <= 0. || t < start - 1e-6 {
                    continue;
                }
                let at = (t - start) as f32;
                let q = l.at(if l.looped && l.length() > 0. { at % l.length() } else { at });
                for j in (0..p.len()).filter(|j| on[*j]) {
                    p[j] = if *add {
                        Trs { t: relay_mesh::math::add(p[j].t, mul(sub(q[j].t, first[j].t), by)), r: norm(qmul(p[j].r, slerp(STILL, qmul(inv(first[j].r), q[j].r), by))), s: p[j].s }
                    } else {
                        p[j].mix(&q[j], by)
                    };
                }
            }
        }
        Act::Clean(how) => clean::clean(f, c, how)?,
        Act::Spring { bone: b, stiff, damp, heavy } => spring(f, c, bone(f, b)?, *stiff as f32, *damp as f32, *heavy as f32),
        Act::Loop { blend } => meet(c, *blend),
        Act::Speed { by } => super::polish::again(c, whole / by, |t| t * by),
        Act::Trim { start, end } => {
            if *end <= *start || *end > whole + 1e-3 {
                return Err(format!("trim() is from {start} to {end}, the clip {whole:.2} s long"));
            }
            super::polish::again(c, end - start, |t| t + start);
        }
        Act::Expect(e) => c.expects.push(e.clone()),
        Act::Ragdoll(r) => crate::physics::ragdoll::fall(f, c, r)?,
        Act::Face2(a) => super::face::act(f, c, a)?,
        Act::Grab(g) => super::grab::grab(f, c, g)?,
        Act::Polish(p) => super::polish::apply(f, c, p, &|n| earlier(f, done, n).cloned())?,
        // Both done before any step is.
        Act::Scene { .. } | Act::Go(_) | Act::Play(_) | Act::Roam(_) => {}
        Act::Reverse => {
            c.frames.reverse();
            c.morphs.reverse();
            c.free.iter_mut().for_each(|x| x.1.reverse());
            c.props.iter_mut().for_each(|p| p.at.reverse());
            let goes = c.roam.goes;
            c.roam = std::mem::take(&mut c.roam).back(c.length());
            // It comes back to where it was, which now is where it begins.
            if goes != [0.; 3] { c.stage.moved(|p| sub(p, goes), false); c.stage.floor = c.stage.floor.map(|z| z - goes[2]) }
            // A foot that lands leaves, backwards; what else happens does so from its end.
            let z = c.length();
            c.events.retain(|e| e.name != "footstep");
            c.events.iter_mut().for_each(|e| e.t = (z - e.t - e.long.unwrap_or(0.)).max(0.));
            c.tossed.iter_mut().for_each(|w| *w = [(z - w[1]).max(0.), z - w[0]]);
        }
        Act::Mirror => {
            if !c.props.is_empty() { return Err("mirror() comes before grip(): what stands in the scene is not mirrored".into()) }
            let twin: Vec<usize> = (0..f.joints.len()).map(|j| motion::other_side(f, j)).collect();
            for p in &mut c.frames {
                let g = globals(&f.joints, p);
                let m: Vec<Trs> = twin.iter().enumerate().map(|(j, &k)| {
                    let q = qmul(g[k].r, inv(rest[k].r));
                    let d = sub(g[k].t, rest[k].t);
                    Trs { t: add(rest[j].t, [-d[0], d[1], d[2]]), r: norm(qmul([q[0], -q[1], -q[2], q[3]], rest[j].r)), s: g[k].s }
                }).collect();
                *p = locals(&f.joints, &m);
            }
            c.free.iter_mut().for_each(|x| x.0 = 1 - x.0);
            // What it goes over and holds is where its other side has it.
            if c.roam.under == Some(super::roam::ground::Under::Scene) || !c.roam.grips.is_empty() { c.stage.moved(|p| [-p[0], p[1], p[2]], true) }
            c.roam = std::mem::take(&mut c.roam).mirrored();
            c.roam.away.iter_mut().for_each(|j| *j = twin[*j]);
            for e in &mut c.events { if let Some(j) = e.bone.as_ref().and_then(|b| f.joint(b)) { e.bone = Some(f.joints[twin[j]].name.clone()) } }
        }
        Act::RootMotion { turn } => {
            way_to_root(f, c)?;
            if *turn { turning::heading_to_root(f, c, false)? }
        }
        Act::InPlace { turn } => {
            if *turn {
                way_to_root(f, c)?;
                turning::heading_to_root(f, c, true)?;
            }
            in_place(f, c)?;
        }
    }
    Ok(())
}

/// The end of a clip led into its start over its last `blend` seconds, and played round from then on.
pub(crate) fn meet(c: &mut Clip, blend: f64) {
    let fps = c.fps as f64;
    c.looped = true;
    let n = c.frames.len();
    let k = ((blend * fps).round() as usize).clamp(1, n - 1);
    let (first, last) = (c.frames[0].clone(), c.frames[n - 1].clone());
    for i in n - k..n {
        let x = (i + k + 1 - n) as f32 / k as f32;
        let x = x * x * (3. - 2. * x);
        for ((p, a), z) in c.frames[i].iter_mut().zip(&first).zip(&last) {
            p.r = norm(qmul(slerp(STILL, qmul(a.r, inv(z.r)), x), p.r));
            p.t = add(p.t, mul(sub(a.t, z.t), x));
        }
        if let Some(m) = c.morphs.first().cloned() {
            let z = c.morphs[n - 1].clone();
            c.morphs[i].iter_mut().zip(m.iter().zip(&z)).for_each(|(v, (a, z))| *v += (a - z) * x);
        }
    }
    c.frames[n - 1] = first;
}

/// The body kept over one spot.
pub(crate) fn in_place(f: &Figure, c: &mut Clip) -> Result<(), String> {
    way_to_root(f, c)?;
    for p in &mut c.frames {
        p[0].t = [f.joints[0].rest.t[0], f.joints[0].rest.t[1], p[0].t[2]];
    }
    Ok(())
}

/// The body's way over the ground given to the root, without its sway and bob: a loop goes
/// straight at one speed, since the game plays it end to end; others along their way, smoothed.
fn way_to_root(f: &Figure, c: &mut Clip) -> Result<(), String> {
    let body = f.joints.iter().position(|j| moved::plain(&j.name) == "pelvis").filter(|j| f.joints[*j].parent.is_some()).ok_or("root_motion() and in_place() need a pelvis under a root")?;
    let g: Vec<Vec<Trs>> = c.frames.iter().map(|p| globals(&f.joints, p)).collect();
    let n = g.len();
    let way: Vec<V3> = g.iter().map(|x| { let d = sub(x[body].t, g[0][body].t); [d[0], d[1], 0.] }).collect();
    let way = if c.looped { (0..n).map(|i| mul(way[n - 1], i as f32 / (n - 1).max(1) as f32)).collect() } else { feet::eased(&way, (c.fps * 0.3).round() as usize) };
    let from = g[0][0].t;
    for ((p, mut g), d) in c.frames.iter_mut().zip(g).zip(way) {
        g[0].t = [from[0] + d[0], from[1] + d[1], g[0].t[2]];
        // Only what hangs on the root itself moves back to where it was.
        for (j, q) in locals(&f.joints, &g).iter().enumerate() {
            if j == 0 || f.joints[j].parent == Some(0) {
                p[j] = *q;
            }
        }
    }
    Ok(())
}

/// The clip read again at other times.
/// Bones that follow late and swing past: a tail, an ear, a strap. Each tip is a weight on a
/// spring to where the clip has it.
fn spring(f: &Figure, c: &mut Clip, top: usize, stiff: f32, damp: f32, heavy: f32) {
    let line: Vec<usize> = (0..f.joints.len()).filter(|&j| motion::under(f, j, top)).collect();
    let tip = |j: usize| -> V3 {
        // Where the bone ends, from itself, at rest.
        (0..f.joints.len()).find(|&k| f.joints[k].parent == Some(j)).map(|k| f.joints[k].rest.t).filter(|t| len(*t) > 1e-4).unwrap_or_else(|| { let t = turn(inv(f.joints[j].rest.r), f.joints[j].rest.t); if len(t) > 1e-4 { t } else { [0., 0., 0.05] } })
    };
    let tips: Vec<V3> = line.iter().map(|j| tip(*j)).collect();
    let n = c.frames.len();
    let steps = 4;
    let dt = 1. / c.fps / steps as f32;
    let start = globals(&f.joints, &c.frames[0]);
    let mut at: Vec<V3> = line.iter().zip(&tips).map(|(j, t)| start[*j].point(*t)).collect();
    let mut speed = vec![[0f32; 3]; line.len()];
    let given = c.frames.clone();
    // A loop runs twice: the second time it has settled into itself.
    for turn_of in 0..if c.looped { 3 } else { 1 } {
        for (i, was) in given.iter().enumerate().take(n) {
            if turn_of > 0 && i == 0 {
                continue;
            }
            let mut pose = was.clone();
            for (k, &j) in line.iter().enumerate() {
                let g = globals(&f.joints, &pose);
                let want = g[j].point(tips[k]);
                let l = len(sub(want, g[j].t)).max(1e-5);
                for _ in 0..steps {
                    let pull = add(mul(sub(want, at[k]), stiff), [0., 0., -9.81 * heavy]);
                    speed[k] = mul(add(speed[k], mul(pull, dt)), (1. - damp * dt).max(0.));
                    at[k] = add(at[k], mul(speed[k], dt));
                    let d = sub(at[k], g[j].t);
                    let kept = add(g[j].t, mul(unit(d), l));
                    speed[k] = add(speed[k], mul(sub(kept, at[k]), 1. / dt * 0.5));
                    at[k] = kept;
                }
                // Never folded over: less and less further the more it is bent.
                let q = between(sub(want, g[j].t), sub(at[k], g[j].t));
                let far = degrees(q);
                let q = slerp(STILL, q, if far > 1e-3 { 40. * (far / 40.).tanh() / far } else { 1. });
                let above = f.joints[j].parent.map_or(STILL, |p| g[p].r);
                pose[j].r = norm(qmul(inv(above), qmul(q, g[j].r)));
            }
            c.frames[i] = pose;
        }
        if turn_of > 0 {
            c.frames[0] = c.frames[n - 1].clone();
        }
    }
}

// ------------------------------------------------------------------ a planned walk

/// A clip made before this one.
fn earlier<'a>(f: &'a Figure, done: &'a [Clip], name: &str) -> Result<&'a Clip, String> {
    let all = || done.iter().chain(&f.clips);
    all().find(|c| c.name == name).ok_or_else(|| format!("no clip named {name} before this one{}", crate::nearest(name, &all().map(|c| c.name.as_str()).collect::<Vec<_>>()).map(|n| format!("; did you mean {n}?")).unwrap_or_default()))
}

/// The pose a walk starts from, or none in particular.
fn stood(f: &Figure, w: &Walk, name: &str, done: &[Clip]) -> Result<Vec<Trs>, String> {
    if name.is_empty() {
        return turning::standing(f, w);
    }
    let c = earlier(f, done, name)?;
    c.frames.first().cloned().ok_or_else(|| format!("{name} is empty"))
}

/// A walk that goes nowhere, in as many cycles as a turn takes: a foot turns at most a quarter and a little at a time.
fn on_the_spot(by: f64) -> Walk {
    Walk { speed: 0., cycles: (by.abs() / 100.).ceil().max(1.) as u32, legs: Vec::new(), stand: None, lift: None, bob: None, sway: None, twist: None, swing: None, lean: None, narrow: 1., crouch: 0.015, travel: true, load: None, turn: by, path: Vec::new(), start: Some(String::new()), stop: Some(String::new()), way: 0., style: None, stance: None, slope: [0.; 2], over: None }
}

/// The walk of a path, in as many cycles as suit its length and the body, and how long it takes.
fn along_path(f: &Figure, w: &Walk) -> Result<(Walk, f64), String> {
    let long = turning::length(&w.path)?;
    let slow = [&w.start, &w.stop].iter().filter(|s| s.is_some()).count() as f64;
    // Half of each start and stop is lost: it goes as far in half as many cycles more.
    let lost = 0.45 * slow;
    let cycles = (long / stride(f, w)? + lost).round().max(1. + slow);
    let cycle = long / w.speed / (cycles - lost);
    let w = Walk { cycles: cycles as u32, ..w.clone() };
    let seconds = turning::beats(&w) * cycle;
    Ok((w, seconds))
}

/// Feet, and when in the cycle each lands.
type Beats = Vec<(usize, f64)>;

/// The feet a walk is on; whether it is a run (or a trot), by how fast that is for legs so long;
/// and how long they are.
fn gait(f: &Figure, w: &Walk) -> Result<(Beats, bool, f64), String> {
    let rest = globals(&f.joints, &f.rest());
    let two = ["foot_l", "foot_r"].map(|n| f.joints.iter().position(|j| moved::plain(&j.name) == n));
    let mut legs: Vec<(usize, f64)> = if !w.legs.is_empty() {
        w.legs.iter().map(|(b, p)| Ok((bone(f, b)?, *p))).collect::<Result<_, String>>()?
    } else {
        vec![(two[0].ok_or("walk() found no foot_l; name the feet with legs={\"foot\": when}")?, 0.), (two[1].ok_or("walk() found no foot_r")?, 0.5)]
    };
    let (up, mid) = limb(f, legs[0].0).ok_or("a foot needs two bones above it")?;
    let long = (len(sub(rest[up].t, rest[mid].t)) + len(sub(rest[mid].t, rest[legs[0].0].t))) as f64;
    // Where walking animals break into a run: half their legs' own speed squared.
    let quick = w.stand.map_or(w.speed * w.speed / (9.81 * long) > 0.5, |s| s < 0.5);
    super::gaits::beats(w, &mut legs);
    if w.legs.is_empty() && super::acting::beast::two(f) {
        let long = rest[up].t[2] as f64;
        return Ok((legs, w.stand.map_or(w.speed * w.speed / (9.81 * long) > 0.5, |s| s < 0.5), long));
    }
    if let (true, Some(a), Some(b)) = (w.legs.is_empty(), f.joint("forefoot_l"), f.joint("forefoot_r")) {
        // On its toes, how long it strides goes by how high its hips are, long feet and all.
        let long = rest[up].t[2] as f64;
        let quick = w.stand.map_or(w.speed * w.speed / (9.81 * long) > 0.5, |s| s < 0.5);
        // A walk goes hind, fore, on one side and then the other; a trot in pairs across.
        legs.extend([(a, if quick { 0.5 } else { 0.25 }), (b, if quick { 0. } else { 0.75 })]);
        if gallops(w, long) {
            // Hind, hind, a stretch through the air, fore, fore, and gathered under it.
            legs[1].1 = 0.11;
            (legs[2].1, legs[3].1) = (0.5, 0.61);
        }
        return Ok((legs, quick, long));
    }
    Ok((legs, quick, long))
}

/// Whether a body on four legs is so fast that it leaps along.
fn gallops(w: &Walk, long: f64) -> bool { w.legs.is_empty() && w.stand.is_none() && w.speed * w.speed / (9.81 * long) > 2.6 }

/// How far a cycle goes: what animals of any size do at that speed (Alexander's rule).
fn stride(f: &Figure, w: &Walk) -> Result<f64, String> {
    let (legs, run, long) = gait(f, w)?;
    // Sideways and back steps are shorter; so are those of one that hides or hurts.
    let way = super::gaits::Way::new(w.way);
    let own = super::manner::Manner::by(w, long).long;
    // Small steps get no quicker than legs go: the faster, the longer they are after all.
    let own = if own < 1. && legs.len() == 2 { let plain = super::stride::stride(super::stride::pace(w.speed, long), run); own.max((0.80 * w.speed * (long / 0.9).sqrt() / (long * plain)).min(1.)) } else { own };
    let short = (1. - 0.24 * (way.feet as f64).to_radians().sin().abs()) * if way.back { 0.86 } else { 1. } * own;
    // And of one in high heels, by a fifth in heels of ten centimetres.
    let short = short * (1. - 0.21 * f.heels()).max(0.6);
    let short = short * super::roam::ground::shorter(w);
    if legs.len() == 2 { return Ok(long * super::stride::stride(super::stride::pace(w.speed, long), run) * short) }
    Ok(2.3 * long * (w.speed * w.speed / (9.81 * long)).powf(0.3) * short)
}

/// One leg of a walk.
pub(crate) struct Leg {
    pub limb: [usize; 3],
    pub toe: Option<usize>,
    /// When in the cycle it lands.
    pub phase: f64,
    pub home: V3,
    pub sole: feet::Sole,
    /// How far it folds back in the air, in degrees, on a body that goes on four.
    pub fold: f64,
    /// Of a leg that stands on its toes, as a dog's and a horse's: where they are from its wrist or
    /// hock, and how far that leans back as it lands and ahead as it leaves, in degrees.
    pub digit: Option<(V3, [f64; 2])>,
    pub long: f32,
    /// Of that, its upper bone.
    pub thigh: f32,
    pub hip: V3,
    /// Turned out by so much, to its left, in radians.
    pub toes: f32,
    /// How it goes through the air where a person walks ahead.
    pub air: Option<super::stride::Air>,
}

/// How a walk goes, all of it said: what the recipe left out suits the body and the speed.
pub(crate) struct Steps {
    pub legs: Vec<Leg>,
    pub person: bool,
    pub run: bool,
    pub long: f64,
    pub stand: f64,
    pub lift: f64,
    pub bob: f64,
    pub sway: f64,
    pub speed: f64,
    pub cycle: f64,
    /// How far the ground goes by under a foot that stands.
    pub step: f64,
    /// How far a foot is tipped as it lands and as it leaves, in degrees, heel up above zero.
    pub strike: f64,
    pub push: f64,
    pub way: super::gaits::Way,
    pub gallop: bool,
    /// When in its stand its heel comes up, and how the ground under it is turned.
    pub heel: f64,
    /// How it does after that: evenly eased at 0; else by this power of the way, quicker and quicker until it is off.
    pub off: f64,
    pub tilt: Q,
    /// How far behind its hips the middle of a stand is, as a share of `step`.
    pub behind: f64,
}

pub(crate) fn ease(x: f64) -> f64 {
    x * x * (3. - 2. * x)
}

impl Leg {
    /// How far to its own side a foot in the air goes by the one that stands, where they are put down too near one line for it to go straight.
    pub(crate) fn round(&self, long: f64, p: f64) -> f32 {
        let short = (0.125 * long as f32 - 2. * self.home[0].abs()).max(0.);
        short * self.hip[0].signum() * ((std::f64::consts::PI * p).sin().powi(2)) as f32
    }
}

impl Steps {
    pub fn new(f: &Figure, rest: &[Trs], w: &Walk, cycle: f64) -> Result<Steps, String> {
        let (legs, run, long) = gait(f, w)?;
        let two = legs.len() == 2;
        let person = two && !super::acting::beast::two(f);
        let manner = super::manner::Manner::by(w, long);
        let suited = super::roam::ground::suits(super::gaits::suits(w, long, f.heels(), person), w, long, person);
        let w = &suited;
        let or = |x: Option<f64>, slow: f64, fast: f64| x.unwrap_or(if run { fast } else { slow });
        let gallop = !two && gallops(w, long);
        let stand = or(w.stand, if two { 0.62 } else { 0.66 }, if two { 0.36 } else if gallop { 0.27 } else { 0.45 });
        let (lift, bob, sway) = (or(w.lift, 0.05 * long, 0.2 * long), or(w.bob, 0.022 * long, 0.045 * long), or(w.sway, 0.025 * long, 0.012 * long));
        let mut legs: Vec<Leg> = legs.into_iter().map(|(j, phase)| {
            let (up, mid) = limb(f, j).ok_or_else(|| format!("{} needs two bones above it", f.joints[j].name))?;
            let a = rest[j].t;
            let toe = (0..f.joints.len()).find(|&k| f.joints[k].parent == Some(j) && rest[k].t[2] < a[2]);
            let fore = moved::plain(&f.joints[j].name).starts_with("forefoot");
            let fold = if person { 0. } else if two { if run { 44. } else { 26. } } else if gallop { if fore { 84. } else { 58. } } else if run { if fore { 74. } else { 44. } } else if fore { 50. } else { 32. };
            // Only where toes have a skin of their own to stand on: else it rolls over the foot's end.
            let soled = |t: usize| f.skin.is_empty() || f.skin.iter().any(|h| h[0].0 as usize == t && h[0].1 > 0.5);
            let digit = toe.filter(|t| !person && soled(*t)).map(|t| sub(rest[t].t, a)).filter(|d| -d[2] > d[1].abs()).map(|d| (d, [0.; 2]));
            Ok(Leg { limb: [up, mid, j], toe, phase, fold, digit, home: [a[0] * w.narrow as f32, a[1], 0.], sole: feet::Sole::new(f, rest, j, toe), thigh: len(sub(rest[up].t, rest[mid].t)), long: len(sub(rest[up].t, rest[mid].t)) + len(sub(rest[mid].t, rest[j].t)), hip: rest[up].t, toes: if person { (manner.toes as f32).to_radians() * a[0].signum() } else { 0. }, air: None })
        }).collect::<Result<_, String>>()?;
        // No longer on the ground than its legs reach without its body coming down: a blade that rides, and a foot
        // that leans with the leg, help them.
        let stand = if person || w.stand.is_some() || !w.legs.is_empty() { stand } else {
            let stride = w.speed * cycle;
            let most = legs.iter().map(|l| {
                let high = (l.hip[2] - rest[l.limb[2]].t[2] - 0.035 * long as f32).max(0.);
                let flat = ((0.985 * l.long).powi(2) - high * high).max(0.).sqrt();
                let blade = f.joints[l.limb[0]].parent.filter(|b| moved::plain(&f.joints[*b].name).starts_with("scapula")).map_or(0., |b| 0.2 * len(sub(rest[b].t, l.hip)));
                2. * (flat + blade + l.digit.map_or(0., |d| -0.42 * d.0[2])) as f64
            }).fold(f64::MAX, f64::min);
            stand.min((most / stride.max(1e-6)).max(if run { 0.15 } else { 0.52 }))
        };
        let step = w.speed * cycle * stand;
        for l in &mut legs {
            if let Some((d, lean)) = &mut l.digit {
                let half = step / 2. / (-d[2]).max(1e-3) as f64;
                // Nor faster than an ankle turns, on the ground for a moment only.
                let most = 340. * cycle * stand;
                *lean = [-(0.30 * half).min(0.42).asin().to_degrees().min(most), (0.55 * half).min(0.70).asin().to_degrees().min(most)];
            }
        }
        let p = super::stride::pace(w.speed, long);
        let (strike, push) = if person { super::stride::tips(p, run) } else { (0., 20.) };
        let way = super::gaits::Way::new(w.way);
        // Sideways a foot is put down nearly flat, and what sneaks comes down on its toes.
        let flat = 1. - 0.65 * (way.feet as f64).to_radians().sin().abs();
        let (strike, push) = if person { (manner.lands.filter(|_| !run).unwrap_or(strike * manner.strike) * flat, push * manner.push * flat) } else { (strike, push) };
        let g = super::roam::ground::grade(w);
        let (strike, push) = if person { super::roam::ground::tips(g * if way.back { -1. } else { 1. }, strike, push) } else { (strike, push) };
        let worn = |t: f64| legs.first().map_or(t, |l: &Leg| l.sole.worn(t));
        // A foot that stands on a high heel is up already: less is left for it to go.
        let (strike, push) = (worn(strike), worn(push) * (1. - 0.3 * f.heels().min(1.)));
        let ahead = person && way.is_ahead();
        // Up a steep hill an ankle is soon bent as far as it goes, and the heel comes up.
        let heel = if person && run { 0.55 - 0.2 * super::stride::fast(p) } else if ahead { 0.665 } else { 0.62 } - 0.012 * (g - 6.).clamp(0., 24.);
        // How much higher than plain it lifts its feet.
        let high = lift / (if run { 0.2 } else { 0.05 } * long);
        let mut airs = Vec::new();
        let taken = super::stride::seen(w, run, long);
        // What it leans against or drags leaves its feet behind it, at a run no further than its legs go.
        let own = super::stride::behind(p, run);
        // In high heels a foot is put down nearer: there an ankle turned down already has the leg behind it to follow.
        let behind = (own + manner.behind + if run { 0. } else { 0.05 * f.heels().min(1.) }).min((0.85 * long / step.max(1e-6) - 0.5).max(own));
        let steps = Steps { behind: if ahead { behind } else { 0. }, heel, off: if !ahead { 0. } else if run { 1.6 } else { 1.63 }, tilt: super::roam::ground::tilt(w.slope.map(|x| x as f32)), legs, person, run, long, stand, lift, bob, sway, speed: w.speed, cycle, step, strike, push, way, gallop };
        if ahead { airs.extend(steps.legs.iter().map(|l| super::stride::Air::new(&steps, l, high, taken.as_ref()))) }
        let mut steps = steps;
        steps.legs.iter_mut().zip(airs).for_each(|(l, a)| l.air = Some(a));
        Ok(steps)
    }

    /// How far a foot that stands is tipped, `p` of the way through: on the heel, flat, then up over the ball.
    pub fn tip(&self, p: f64, strike: f64, push: f64) -> f64 {
        // Short legs step quick, and an ankle takes its tenth of a second to let the toes down all the same.
        let down = (0.11 / (self.cycle * self.stand)).clamp(0.16, 0.34);
        if p < down { strike * (1. - ease(p / down)) } else if p > self.heel { { let x = (p - self.heel) / (1. - self.heel); push * if self.off > 0. { x.powf(self.off) } else { ease(x) } } } else { 0. }
    }

    /// The same of one in the air, and how far its toes are tipped with it: they hang on as it
    /// leaves, then come up with it.
    pub fn swung(&self, p: f64, strike: f64, push: f64) -> (f64, f64) {
        (if p < 0.4 { push * (1. - ease(p / 0.4)) } else { strike * ease((p - 0.4) / 0.6) }, ease((p / 0.4).min(1.)))
    }

    /// Where an ankle is, how far the foot is tipped, and its toes with it, at a moment of its own cycle.
    fn foot(&self, l: &Leg, at: f64) -> (V3, f64, f64, bool) {
        let s = self.stand;
        let at = self.way.when(at, s);
        // The foot rolls over its own sole, so what touches the ground goes back just as fast as it does.
        let (strike, push) = l.digit.map_or((self.strike, self.push), |d| (d.1[0], d.1[1]));
        // On its toes it turns about their joint, and they lie where they are.
        let about = |d: V3, tip: f64| { let q = turn(axis([1., 0., 0.], (tip as f32).to_radians()), d); [d[1] - q[1], l.sole.roll(0.)[1] + d[2] - q[2]] };
        let on = |tip: f64, y: f64| -> V3 {
            let [back, up] = l.digit.map_or_else(|| l.sole.roll(tip), |d| about(d.0, tip));
            if self.way.is_ahead() { return [l.home[0] - back * l.toes.sin(), l.home[1] + back * l.toes.cos() + y as f32, up] }
            let [x, y] = self.way.place(l.home, y as f32, back);
            [x, y, up]
        };
        if at < s {
            let p = at / s;
            let tip = if l.digit.is_none() { self.tip(p, strike, push) } else if p < 0.5 { strike * (1. - 2. * p).powf(1.25) } else { push * (2. * p - 1.).powf(1.25) };
            (on(tip, self.step * (p - 0.5 + self.behind)), tip, 0., true)
        } else if let Some(a) = &l.air {
            let p = (at - s) / (1. - s);
            let [y, z, tip, with] = a.on_the_spot(p);
            let (from, to) = (on(self.push, 0.)[0], on(self.strike, 0.)[0]);
            ([from + (to - from) * ease(p) as f32 + l.round(self.long, p), y, z], tip as f64, with as f64, false)
        } else {
            let p = (at - s) / (1. - s);
            let (a, b) = (on(push, self.step / 2.), on(strike, -self.step / 2.));
            // It leaves and lands going back as fast as the ground does.
            let v = (self.speed * self.cycle * (1. - s)) as f32;
            // Four legs at speed are drawn in at once: they do not trail behind by half a stride.
            let v = if self.person { v } else { v.min(1.5 * self.step as f32) };
            let x = p as f32;
            let (x2, x3) = (x * x, x * x * x);
            let mut q: V3 = std::array::from_fn(|k| (2. * x3 - 3. * x2 + 1.) * a[k] + (3. * x2 - 2. * x3) * b[k]);
            let v = (x3 - 2. * x2 + x) * v + (x3 - x2) * v;
            if self.way.is_ahead() { q[1] += v } else { let a = self.way.feet.to_radians(); q[0] -= v * a.sin(); q[1] += v * a.cos() }
            // It comes down on the ground, not along it: a foot low over the floor for long looks dragged.
            let (tip, with) = self.swung(p, strike, push);
            // The toes of one on its toes are flat again before they are put down.
            // Till then they hang from it, further than it is tipped itself.
            let hang = |p: f64| 1. + 0.8 * ease((p / 0.35).min(1.)) * (1. - ease(((p - 0.45) / 0.35).clamp(0., 1.)));
            let with = if l.digit.is_some() { with * hang(p) * (1. - ease(((p - 0.62) / 0.38).clamp(0., 1.))) } else { with };
            // Wrist and hock fold as the foot comes off, and open again before it lands.
            let tip = tip + l.fold * ease((p / 0.42).min(1.)) * (1. - ease(((p - 0.42) / 0.50).clamp(0., 1.)));
            let clear = match l.digit { Some(d) if tip <= 0. => about(d.0, tip)[1], _ => l.sole.clear(tip, with) };
            q[2] = clear + (self.lift as f32) * 4.55 * x.powf(1.2) * (1. - x);
            (q, tip, with, false)
        }
    }
}

/// Any number of legs, each put down on its beat and kept there while the body goes by: the feet
/// are planned on the ground first and the body carried over them, so they cannot slide.
pub(crate) fn walk(f: &Figure, c: &mut Clip, w: &Walk) -> Result<(), String> {
    let rest = globals(&f.joints, &f.rest());
    let cycle = c.length() as f64 / w.cycles as f64;
    let steps = Steps::new(f, &rest, w, cycle)?;
    // A body whose bones are a person's goes as one; two legs under anything else, simply.
    let one = if steps.person { super::stride::Stride::new(f, w, &steps) } else { None };
    if one.as_ref().is_some_and(|o| o.recorded()) { super::taken::owe(c, 0) }
    let first = steps.legs.iter().find(|l| l.home[0] >= 0.).map_or(0., |l| l.phase);
    let suited = super::roam::ground::suits(super::gaits::suits(w, steps.long, f.heels(), steps.person), w, steps.long, one.is_some());
    let w = &suited;
    let manner = (one.is_none() && steps.person && (w.style.is_some() || w.stance.is_some() || !steps.way.is_ahead())).then(|| super::gaits::Body::of(f, w)).transpose()?;
    let Steps { person, run, stand, bob, sway, step, ref legs, .. } = steps;
    let two = legs.len() == 2;
    let or = |x: Option<f64>, slow: f64, fast: f64| x.unwrap_or(if run { fast } else { slow });
    let (twist, swing, lean) = (or(w.twist, 5., 8.), or(w.swing, 20., 38.), or(w.lean, 2., 9.));
    let body = f.joints.iter().position(|j| moved::plain(&j.name) == "pelvis").ok_or("walk() needs a pelvis")?;
    let arms: Vec<(usize, f64)> = ["l", "r"].iter().zip([1., -1.]).filter_map(|(s, k)| Some((f.joints.iter().position(|j| moved::plain(&j.name) == format!("upperarm_{s}"))?, k))).collect();
    let find = |n: &str| f.joints.iter().position(|j| moved::plain(&j.name) == n);
    let spine: Vec<usize> = (1..=9).filter_map(|i| find(&format!("spine_{i:02}"))).collect();
    let up = f.joints[body].parent.map_or(STILL, |p| rest[p].r);
    // What rides and follows by itself on four legs.
    let gear = (!person).then(|| super::beast::motion::Gear::new(f));
    // Turned about the model's axes from rest, whatever it was.
    let give = |p: &mut [Trs], j: usize, q: Q| p[j].r = norm(qmul(f.joints[j].rest.r, qmul(inv(rest[j].r), qmul(q, rest[j].r))));
    let deg = |a: f64, v: V3| axis(v, (a as f32).to_radians());
    let (mut sink, mut worst) = (0f32, 0f32);
    let last = (c.frames.len() - 1) as f64;
    let (hill, heels) = (super::roam::ground::grade(w), if person { f.heels() as f32 } else { 0. });
    // Twice: once to see how low the body must be for its feet to reach, once to do it.
    for pass in 0..2 {
        for i in 0..c.frames.len() {
            let at = (i as f64 / (c.frames.len() - 1) as f64 * w.cycles as f64).fract();
            let p = &mut c.frames[i];
            // Bent into a hill its hips are behind its feet by as much as its head is ahead of them.
            let behind = if w.slope != [0.; 2] { (0.0016 * hill.max(0.) * steps.long) as f32 } else { 0. };
            if let Some(one) = &one { one.lay(p, (at - first).rem_euclid(1.), i as f64 / last, sink, behind) } else {
            let beat = TAU * at;
            // Lowest just after a foot lands, highest as it passes under; a runner's lowest is there.
            let rise = if two { -bob * (2. * beat - TAU * if run { stand } else { 0.12 }).cos() } else { -bob * (2. * beat).cos() * 0.5 };
            let rise = if steps.gallop { bob * 0.7 * (2. * (beat - TAU * 0.43)).cos() } else { rise };
            let side_on = if two { sway * (beat - TAU * (stand / 2. - 0.25)).sin() } else { sway * beat.sin() * 0.5 };
            let d = [side_on as f32, 0., rise as f32 - sink];
            p[body].t = add(f.joints[body].rest.t, turn(inv(up), d));
            let yaw = -twist * beat.cos();
            let roll = if two { twist * 0.4 * (beat - TAU * (stand / 2. - 0.25)).sin() } else { 0. };
            let (more, dip) = manner.as_ref().map_or(([0.; 3], 0.), |m| m.hips(w, at, steps.long));
            if manner.is_some() { p[body].t = add(f.joints[body].rest.t, turn(inv(up), add(turn(axis([0., 0., 1.], (more[2] as f32).to_radians()), [d[0], 0., 0.]), [0., 0., d[2] - dip as f32]))) }
            give(p, body, qmul(deg(yaw + more[2], [0., 0., 1.]), qmul(deg(roll + more[1], [0., 1., 0.]), deg(lean * 0.3, [1., 0., 0.]))));
            p[body].t = add(p[body].t, turn(inv(up), [0., behind, 0.]));
            // At a gallop the back bows as the legs gather and stretches as they part, and all of it rocks.
            let supple = if gear.as_ref().is_some_and(|g| g.stiff) { 0.38 } else { 1. };
            let (bow, rock) = if steps.gallop { (17. * supple * (beat - TAU * 0.95).cos(), 5. * (beat - TAU * 0.4).sin()) } else { (0., 0.) };
            if steps.gallop { give(p, body, qmul(deg(yaw * 0.3, [0., 0., 1.]), deg(rock - bow * 0.4, [1., 0., 0.]))) }
            let n = spine.len().max(1) as f64;
            for (k, &j) in spine.iter().enumerate() {
                // The chest turns against the hips, and the head keeps ahead.
                let back = if person { yaw * -1.9 } else if two { yaw * -1.1 } else { yaw * -2. * (k as f64 + 1.) / n / (n + 1.) * n };
                let sag = if person { lean * 0.7 } else if steps.gallop { bow } else { bob * 40. * (2. * beat + PI * k as f64 / n).cos() };
                give(p, j, qmul(deg(back / n, [0., 0., 1.]), qmul(deg(-roll * 1.2 / n, [0., 1., 0.]), deg(sag / n, [1., 0., 0.]))));
            }
            if let Some(j) = find("head") {
                let turned = if person { yaw * 0.9 } else { 0. };
                let nod = if person { -lean * 0.6 - bob * 60. * (2. * beat - 1.2).cos() } else if steps.gallop { if gear.is_some() { 0. } else { -0.6 * (bow * 0.6 + rock) } } else { bob * 60. * (2. * beat).cos() };
                give(p, j, qmul(deg(turned, [0., 0., 1.]), deg(nod, [1., 0., 0.])));
            }
            for &(j, side) in arms.iter().filter(|_| person && swing > 0.) {
                let Some(el) = (0..f.joints.len()).filter(|&k| f.joints[k].parent == Some(j)).max_by(|a, b| len(f.joints[*a].rest.t).total_cmp(&len(f.joints[*b].rest.t))) else { continue };
                // Hung at its side, then swung against its leg: a little late, and more ahead than behind.
                // One that carries a blade keeps it down, off its leg, and swings less.
                let armed = f.holds.iter().find(|h| h.hand.side == usize::from(side < 0.) && h.on.as_ref().is_some_and(|o| !o.follows && o.grip.shape.long > 0.2 * h.hand.k));
                let swing = if armed.is_some() { swing * 0.45 } else { swing };
                if let Some(h) = armed.filter(|_| !run) { give(p, h.hand.joint, qmul(deg(14. * side, [0., 0., 1.]), deg(38., [1., 0., 0.]))) }
                let down = between(sub(rest[el].t, rest[j].t), [if armed.is_some() { 0.42 + 0.007 * (steps.way.hips * side as f32).max(0.) } else { 0.16 } * side as f32, 0.02, -1.]);
                let s = side * (beat - 0.25).cos();
                let fold = if run { 72. } else { 9. + 0.35 * swing };
                give(p, j, qmul(deg(swing * s + if run { 12. } else { -2. }, [1., 0., 0.]), down));
                // The forearm folds about the same axis as the upper arm hangs with.
                let q = deg(-(fold + swing * 0.45 * (-s).max(0.)), [1., 0., 0.]);
                give(p, el, qmul(inv(down), qmul(q, down)));
                if let Some(cl) = f.joints[j].parent {
                    give(p, cl, deg(swing * 0.12 * -s * side, [0., 0., 1.]));
                }
            }
            if let Some(m) = &manner { m.lay(f, p, w, at, i as f64 / last) }
            if let Some(g) = &gear {
                g.follow(f, p, beat as f32, run, steps.gallop, (bow * 0.6 + rock) as f32);
                let mut to = [[0.; 2]; 2];
                for l in legs.iter().filter(|l| moved::plain(&f.joints[l.limb[2]].name).starts_with("forefoot")) {
                    let foot = steps.foot(l, (at - l.phase).rem_euclid(1.)).0;
                    to[usize::from(l.home[0] < 0.)] = [foot[1] - l.home[1], foot[2] - rest[l.limb[2]].t[2]];
                }
                g.ride(f, p, to);
            }
            }
            // A beast is all as the hill is.
            if !person && w.slope != [0.; 2] { let g = globals(&f.joints, p); let to = Trs { t: turn(steps.tilt, g[body].t), r: norm(qmul(steps.tilt, g[body].r)), s: g[body].s }; p[body] = f.joints[body].parent.map_or(to, |u| to.from(&g[u])) }
            let g = globals(&f.joints, p);
            for l in legs {
                let (to, tip, with, down) = steps.foot(l, (at - l.phase).rem_euclid(1.));
                let to = if w.slope == [0.; 2] { to } else { turn(steps.tilt, to) };
                if pass == 0 {
                    // How far the hip must come down for the leg to be there, bent a little.
                    // One of four legs that is in the air reaches as far as it does, and no body comes down for it.
                    if !person && !down { continue }
                    let hip = g[l.limb[0]].t;
                    // A walk goes over a leg that is all but straight; a run lands on a bent one. In high heels a knee is never let out so far: its foot is
                    // tipped already and comes up late, and from straight the leg would fold in one frame.
                    let far = l.long * if down && (one.is_none() || run || !steps.way.is_ahead()) { 0.985 } else { 0.9975 - 0.016 * heels };
                    let flat = (hip[0] - to[0]).hypot(hip[1] - to[1]);
                    if flat >= far {
                        return Err(format!("steps of {:.2} m are too long for legs of {:.2} m: walk slower, or in more cycles", step, l.long));
                    }
                    let over = hip[2] - to[2] - (far * far - flat * flat).sqrt();
                    worst = worst.max(over);
                    continue;
                }
                let toes = if l.toes == 0. { steps.way.toe_turn() } else { qmul(steps.way.toe_turn(), axis([0., 0., 1.], l.toes)) };
                // One on two legs that passes under its hip is let down below it, less tipped if it must:
                // pushed away from the hip it would leap from behind it to ahead.
                let (to, tip) = if !two || person || down { (to, tip) } else {
                    let (hip, least) = (g[l.limb[0]].t, (0.62 * l.long).min(0.84 * len(sub(l.hip, rest[l.limb[2]].t))));
                    let flat = (to[0] - hip[0]).hypot(to[1] - hip[1]);
                    let most = hip[2] - (least * least - flat * flat).max(0.).sqrt();
                    let mut t = tip;
                    while t > 0. && l.sole.clear(t, with) > most { t = (t - 3.).max(0.) }
                    ([to[0], to[1], to[2].min(most.max(l.sole.clear(t, with)))], t)
                };
                // Nor does it fold up past what its flesh lets it: a stifle never comes over the back.
                let to = if two || down { to } else {
                    let (hip, d) = (g[l.limb[0]].t, sub(to, g[l.limb[0]].t));
                    // One that stands bent folds from there, and what it is let out by never puts it in the floor.
                    let (far, least) = (len(d).max(1e-4), (0.66 * l.long).min(0.82 * len(sub(l.hip, rest[l.limb[2]].t))));
                    // What trails is drawn in a little before it is straight: a straight knee folds all at once.
                    let p = ((at - l.phase).rem_euclid(1.) - stand) / (1. - stand);
                    let (most, soft) = (0.985 * l.long, 0.14 * l.long * (6. * p.min(1. - p)).clamp(0.01, 1.) as f32);
                    let near = most - soft;
                    let long = if far > near { near + soft * (1. - (-(far - near) / soft).exp()) } else { far };
                    let on = add(hip, mul(d, if far < least { least - (least - far) * 0.25 } else { long } / far));
                    if w.slope == [0.; 2] { [on[0], on[1], on[2].max(to[2].min(l.sole.clear(tip, with) + 0.02 * l.long))] } else { on }
                };
                let knee = turn(toes, [0., if knee_back(l.limb, &rest) { 9. } else { -9. }, if two && !person { -3.5 } else { 0. }]);
                bend(f, p, l.limb, to, Some(add(l.hip, knee)), 1., 0.);
                let toes = if w.slope == [0.; 2] { toes } else { qmul(steps.tilt, toes) };
                let q = qmul(toes, deg(tip, [1., 0., 0.]));
                turned_to(f, p, l.limb[2], qmul(q, rest[l.limb[2]].r), 1.);
                if let Some(t) = l.toe {
                    // The toes stay flat as the heel comes up, and catch up in the air.
                    turned_to(f, p, t, qmul(toes, qmul(deg(if tip > 0. || l.digit.is_some() { tip * with } else { tip }, [1., 0., 0.]), rest[t].r)), 1.);
                }
            }
            if pass == 1 && w.travel {
                let d = -(w.speed * i as f64 / c.fps as f64) as f32;
                let a = (w.way as f32).to_radians();
                if w.way != 0. { p[0].t[0] = f.joints[0].rest.t[0] - d * a.sin() }
                p[0].t[1] = f.joints[0].rest.t[1] + if w.way == 0. { d } else { d * a.cos() };
                if w.slope != [0.; 2] { p[0].t = add(f.joints[0].rest.t, turn(steps.tilt, [-d * a.sin(), d * a.cos(), 0.])) }
            }
        }
        if pass == 0 {
            sink = worst + w.crouch as f32;
        }
    }
    if w.slope != [0.; 2] {
        let (a, far) = ((w.way as f32).to_radians(), w.speed as f32 * c.length());
        c.roam = super::roam::Roamed { under: Some(super::roam::ground::Under::Slope(w.slope.map(|x| x as f32))), goes: if w.travel { [0.; 3] } else { turn(steps.tilt, [far * a.sin(), -far * a.cos(), 0.]) }, stands: c.frames.last().filter(|_| w.travel && !c.looped).map(|p| p[0].t[2]), ..Default::default() };
    }
    // Hands, and a blade in one, stay off its legs and its belly, however wide it is.
    if one.is_some() || person && f.holds.iter().any(|h| h.on.as_ref().is_some_and(|o| !o.follows)) {
        let two = f.holds.iter().any(|h| h.on.as_ref().is_some_and(|o| o.follows));
        super::acting::clear::swinging(f, &mut c.frames[..], c.fps, c.looped, [two; 2], |_, _| 1.);
    }
    Ok(())
}

/// A turn about the axes of the body's rest, given to a bone on top of how it is turned.
pub(crate) fn give(rest: &[Trs], p: &mut [Trs], j: usize, q: Q) {
    p[j].r = norm(qmul(p[j].r, qmul(inv(rest[j].r), qmul(q, rest[j].r))));
}

/// Whether a leg's middle joint bends to the rear, as a dog's elbow does and a knee does not.
pub(crate) fn knee_back([up, mid, end]: [usize; 3], rest: &[Trs]) -> bool {
    let l = unit(sub(rest[end].t, rest[up].t));
    let off = sub(sub(rest[mid].t, rest[up].t), mul(l, dot(sub(rest[mid].t, rest[up].t), l)));
    off[1] > 0.005
}

//! A garment that goes in under another: a shirt into its trousers. Drawn in to the waist it has more cloth there than
//! room, and only pressed it is crushed. So what is held under the other stays where it was pressed to, and what comes out
//! above it falls once more, for a moment, from there: the cloth to spare comes out over the belt in folds, as it does.

use super::*;

/// How far from what holds it a garment is let loose, metres, and for how long, in the cloth's seconds.
const REACH: f64 = 0.26;
const TIME: f64 = 0.7;
/// How much longer the cloth there is than it hung.
const SPARE: f64 = 0.07;

/// `at`: the points of the fallen garment pressed under what is over it; `under`: which of them that is over. Where all are
/// then; none of a garment with nothing to come out.
pub fn loosened(f: &Fall, files: &Files, at: &[[f32; 3]], under: &[bool]) -> Result<Option<Vec<[f32; 3]>>, String> {
    let Cut::Wear(w) = &f.cut else { return Ok(None) };
    let fell = fallen(f, files)?;
    let p = &fell.pattern;
    if w.fit.is_none() || p.at.len() != at.len() || !under.contains(&true) { return Ok(None) }
    let free = near(p, at, under);
    if !free.contains(&true) { return Ok(None) }
    let mut h = blake3::Hasher::new();
    h.update(VERSION.as_bytes()).update(b"tuck").update(&[REACH, TIME, SPARE].map(f64::to_le_bytes).concat()).update(&key(f, files));
    at.iter().zip(under).filter(|x| *x.1).for_each(|(p, _)| p.iter().for_each(|x| { h.update(&x.to_le_bytes()); }));
    under.iter().for_each(|u| { h.update(&[u8::from(*u)]); });
    let made = kept(*h.finalize().as_bytes(), || {
        let t = std::time::Instant::now();
        let (body, ends) = wear::ended(wear::on(w, files)?);
        let mut walls = f.on.iter().map(|s| shape_mesh(s, files).map(|m| Wall::new(&m))).collect::<Result<Vec<_>, _>>()?;
        let mut skin = Wall::new(&wear::wrapped(&body, 0., None)?);
        skin.ends = ends;
        walls.push(skin);
        // Only the cloth there, with the row that holds it.
        let mut to = vec![u32::MAX; at.len()];
        let mut few = Pattern { woven: p.woven, slack: p.slack.clone(), sides: Some(Vec::new()), ..Default::default() };
        let mut from: Vec<usize> = Vec::new();
        for (t, v) in p.tris.iter().enumerate().filter(|(_, v)| v.iter().any(|v| free[*v as usize])) {
            few.tris.push(v.map(|v| { let v = v as usize; if to[v] == u32::MAX { to[v] = from.len() as u32; from.push(v); few.at.push(wide(at[v])); if !free[v] { few.held.push(to[v]) } } to[v] }));
            few.flat.push(p.flat[t]);
            // Pulled out a little over the belt, as one does after tucking it in.
            if let Some(s) = &mut few.sides { s.push(p.sides(t).map(|l| l * (1. + SPARE * w.folds.min(1.5) * w.fit.map_or(1., |f| f.spare)))) }
        }
        let mut b = few.body(&f.fabric, f.step, 0.);
        let mut r = rules(f, &walls);
        r.apart = (f.gap * 1.3).min(f.step * 0.6);
        (r.from, r.time) = (1., 1. + TIME);
        // Creases it was crushed into go first: a fold comes from the cloth there is, not from how it was pressed.
        fair(&mut b.at, &few, &b.held, 4, None);
        out_of(&mut b, &walls, f.floor, f.gap, f.least);
        freed(&mut b, &r);
        let fell = fall(&mut b, &r)?;
        let mut own = apart::Apart::new(b.at.len(), &b.tris, &b.seams, r.apart, b.step);
        fair(&mut b.at, &few, &b.held, FAIR, Some(&mut own));
        let was = b.at.clone();
        out_of(&mut b, &walls, f.floor, f.gap - 0.0005, f.least - 0.0003);
        gone(&mut b.at, was, Some(&mut own), 40);
        let mut o = p.clone();
        o.at = at.iter().map(|q| wide(*q)).collect();
        from.iter().zip(&b.at).for_each(|(v, q)| o.at[*v] = *q);
        let crossings = crossings(&b.at, &few.tris, f.step);
        Ok(Arc::new(Fallen { pattern: o, said: Said { points: from.len(), seconds: fell.seconds, ms: t.elapsed().as_secs_f64() * 1e3, settled: fell.speed[1] < 0.03, speed_mm: fell.speed[1] * 1e3, stretch: 0., inside_mm: 0., crossings, findings: Vec::new() } }))
    })?;
    Ok(Some(made.pattern.at.iter().map(|q| narrow(*q)).collect()))
}

/// Which points are not under anything and less than so far along the cloth from one that is, going up from it: over a belt it is
/// held from below. What comes out under a vest's hem or its armhole hangs from there, as it did before.
fn near(p: &Pattern, at: &[[f32; 3]], under: &[bool]) -> Vec<bool> {
    let mut far: Vec<f64> = under.iter().map(|u| if *u { 0. } else { f64::MAX }).collect();
    let mut held = vec![false; at.len()];
    // Nor does a sleeve come out of a waistband.
    p.held.iter().chain(&p.arms).for_each(|v| held[*v as usize] = true);
    // As long as it was cut: pressed, it is shorter.
    let sides: Vec<([u32; 2], f64)> = p.tris.iter().enumerate().flat_map(|(t, v)| { let s = p.sides(t); [0, 1, 2].map(|k| ([v[k], v[(k + 1) % 3]], s[k])) }).collect();
    for _ in 0..80 {
        let mut more = false;
        for ([a, b], l) in &sides {
            let (a, b) = (*a as usize, *b as usize);
            for (a, b) in [(a, b), (b, a)] { if at[b][2] > at[a][2] - 0.006 && far[a] + l < far[b] && far[a] + l < REACH { far[b] = far[a] + l; more = true } }
        }
        if !more { break }
    }
    (0..at.len()).map(|v| far[v] > 0. && far[v] < f64::MAX && !held[v]).collect()
}

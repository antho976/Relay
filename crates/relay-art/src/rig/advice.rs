//! What to write instead, by what the thing is that a finding is about: the word that gives a shirt more room is none
//! a plate has, and a skirt that hangs on the legs' bones wants neither.

use super::Figure;

/// How a thing was put on a figure, which is what words its line takes.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum How {
    /// `armor()`, `helmet()`, `plate()`.
    Plate,
    /// `wear()` and `panel()`: cut from the skin.
    Skin,
    /// `cloth.*`, going as the skin under it does.
    Cloth,
    /// Cloth round both legs that goes as the skin under it does: no step is taken in it whole.
    Skirt,
    /// On bones of its own.
    Swings,
    Other,
}

/// How each part of a figure was put on, by its `part` layer.
pub fn hows(f: &Figure) -> Vec<How> {
    let Some(part) = f.mesh.u32s("part") else { return Vec::new() };
    let of = |n: &str| f.mesh.u32s(n);
    let (plate, worn, swing) = (of("plate"), of("worn"), of("swing"));
    let mut out = vec![How::Other; part.iter().max().map_or(0, |m| *m as usize + 1)];
    // Lower than half way down the thighs trousers are two: a leg of them may lie over the middle there, and is one piece with no other.
    let g = super::globals(&f.joints, &f.rest());
    let at = |n: &str| f.joint(n).map(|j| g[j].t);
    let (low, wide) = at("thigh_l").zip(at("calf_l")).map_or((f32::MIN, 0.), |(a, b)| ((a[2] + b[2]) / 2., (a[0] + b[0]).abs() / 4.));
    // Of one that ends higher the part along its hem, as far as that is under the fork: a short skirt is one ring there, shorts are two.
    let fork = at("thigh_l").zip(at("calf_l")).map_or(f32::MIN, |(a, b)| a[2] - (a[2] - b[2]) * 0.28);
    let mut hem = vec![f32::MAX; out.len()];
    if fork > low { for (t, v) in f.mesh.tris().enumerate() { for v in v { let h = &mut hem[part[t] as usize]; *h = h.min(f.mesh.positions[v as usize][2]) } } }
    let lows: Vec<f32> = hem.iter().map(|h| if *h == f32::MAX { low } else { (h + (fork - low) * 0.5).clamp(low, fork) }).collect();
    // The points down there by where they are, a seam's as one, and which hang together.
    let mut spots: std::collections::HashMap<(u32, [u32; 3]), usize> = Default::default();
    let mut up: Vec<usize> = Vec::new();
    let mut xs: Vec<(u32, f32)> = Vec::new();
    fn top(up: &mut [usize], mut i: usize) -> usize { while up[i] != i { up[i] = up[up[i]]; i = up[i] } i }
    for (t, v) in f.mesh.tris().enumerate() {
        let o = &mut out[part[t] as usize];
        if plate.is_some_and(|p| p[t] > 0) { *o = How::Plate; continue }
        if *o == How::Plate { continue }
        if (f.dress..f.dress + f.cut).contains(&part[t]) { *o = How::Skin; continue }
        if worn.is_none_or(|w| w[t] == 0) { continue }
        if swing.is_some_and(|s| s[t] > 0) { *o = How::Swings; continue }
        *o = How::Cloth;
        let at = v.map(|v| f.mesh.positions[v as usize]);
        if at.iter().any(|p| p[2] >= lows[part[t] as usize]) { continue }
        let ids = at.map(|p| *spots.entry((part[t], p.map(f32::to_bits))).or_insert_with(|| { up.push(up.len()); xs.push((part[t], p[0])); up.len() - 1 }));
        for i in [1, 2] { let (a, b) = (top(&mut up, ids[0]), top(&mut up, ids[i])); up[a] = b }
    }
    // A skirt goes across before both legs or behind them: one piece of it is half as far out as the middle of a thigh to either side.
    let mut reach: std::collections::BTreeMap<usize, (u32, f32, f32)> = Default::default();
    for (i, (p, x)) in xs.iter().enumerate() {
        let r = reach.entry(top(&mut up, i)).or_insert((*p, 0., 0.));
        (r.1, r.2) = (r.1.min(*x), r.2.max(*x));
    }
    for (p, lo, hi) in reach.into_values() {
        let o = &mut out[p as usize];
        if *o == How::Cloth && lo < -wide && hi > wide { *o = How::Skirt }
    }
    out
}

/// The same for what a finding calls by its name.
pub fn how(f: &Figure, name: &str) -> How {
    let Some(part) = f.mesh.u32s("part") else { return How::Other };
    let (mats, named) = (f.mesh.u32s("mat"), f.mesh.u32s("named").filter(|_| !f.named.is_empty()));
    let is = |t: usize| match f.parts.get(part[t] as usize).filter(|n| !n.is_empty()) {
        Some(n) => n == name,
        None => named.and_then(|n| f.named.get(n[t] as usize)).or(mats.and_then(|m| f.mats.get(m[t] as usize))).is_some_and(|n| n == name),
    };
    (0..part.len()).find(|t| is(*t)).and_then(|t| hows(f).get(part[t] as usize).copied()).unwrap_or(How::Other)
}

const HANG: &str = "it goes round both legs and hangs on the legs' own bones: f.add(it, mat, swing=True) hangs it from the hips on bones of its own";

/// More room for what something came through.
pub fn room(h: How, name: &str) -> String {
    match h {
        How::Plate => format!("it is stiff, and what is under it bends: more out= (f.armor(.., out=.014) for all; for this one without=[{name:?}] there, then f.plate({name:?}, mat, out=..)), a thinner thing under it, or a clip that bends the body less there"),
        How::Skin => "more out= on what is over it, less on what is under, or a clip that bends the body less there".into(),
        How::Skirt => HANG.into(),
        How::Swings => "a wider cut (skirt=, ease=) or a heavier fabric= (\"wool\"): less swing= holds it to where the legs come through".into(),
        How::Cloth | How::Other => "give the outer one more room (ease=), or a clip that bends the body less there".into(),
    }
}

/// What was drawn out until it came apart. `twisted`: the figure has `twist()` already.
pub fn torn(h: How, twisted: bool) -> String {
    let twist = if twisted { "" } else { "f.twist() before it is made, " };
    match h {
        How::Skirt => HANG.into(),
        How::Plate => "a strap or a lame of it goes from one plate to another that moves away: straps=False on that piece, or bend that joint less".into(),
        How::Skin => format!("it is cut from the skin and goes as that does: {twist}soft= higher, or bend that joint less"),
        How::Swings => "it swings through itself or further than it was cut for: another fabric= (\"wool\") or another skirt= lays it otherwise, one of them at a time".into(),
        How::Cloth | How::Other => format!("it is held by bones that part there: {twist}more room (ease=), a finer one (tris=), or swing= for what should hang"),
    }
}

/// A joint that turns further than its skin follows.
pub fn skin(twisted: bool, more: &str) -> String {
    if twisted { format!("a joint is bent further than the skin follows: {more}bend it less in that clip") } else { format!("a joint is bent further than the skin follows: f.twist() before done(), {more}or bend it less") }
}

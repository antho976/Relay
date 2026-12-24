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
    // Lower than half way down the thighs trousers are two.
    let g = super::globals(&f.joints, &f.rest());
    let at = |n: &str| f.joint(n).map(|j| g[j].t[2]);
    let low = at("thigh_l").zip(at("calf_l")).map_or(f32::MIN, |(a, b)| (a + b) / 2.);
    for (t, v) in f.mesh.tris().enumerate() {
        let o = &mut out[part[t] as usize];
        if *o == How::Skirt { continue }
        if plate.is_some_and(|p| p[t] > 0) { *o = How::Plate; continue }
        if *o == How::Plate { continue }
        if (f.dress..f.dress + f.cut).contains(&part[t]) { *o = How::Skin; continue }
        if worn.is_none_or(|w| w[t] == 0) { continue }
        if swing.is_some_and(|s| s[t] > 0) { *o = How::Swings; continue }
        // One face from one leg to the other, before or behind them: two trouser legs that touch lie face to face there.
        let at = v.map(|v| f.mesh.positions[v as usize]);
        let across = || { let n = f.mesh.face_normal_raw(t); n[1].abs() > n[0].abs() };
        *o = if at.iter().all(|p| p[2] < low) && at.iter().any(|p| p[0] > 1e-4) && at.iter().any(|p| p[0] < -1e-4) && across() { How::Skirt } else { How::Cloth };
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

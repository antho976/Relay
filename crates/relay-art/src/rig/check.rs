//! What is wrong with a rig before a game finds out: bones, names, sides, weights and size.

use super::{globals, Figure};
use crate::check::{Finding, Severity};
use relay_mesh::math::{len, sub};

/// The other side's name for a bone that says its side: `hand_l`, `Hand.L`, `LeftHand`.
pub fn twin(name: &str) -> Option<String> {
    for (a, b) in [("_l", "_r"), ("_L", "_R"), (".l", ".r"), (".L", ".R"), ("-L", "-R")] {
        for (a, b) in [(a, b), (b, a)] {
            if let Some(s) = name.strip_suffix(a) {
                return Some(format!("{s}{b}"));
            }
            // A side in the middle: `ball_l_02`.
            let mid = format!("{a}_");
            if let Some(i) = name.find(&mid) {
                return Some(format!("{}{b}_{}", &name[..i], &name[i + mid.len()..]));
            }
        }
    }
    if name.contains("Left") {
        return Some(name.replace("Left", "Right"));
    }
    name.contains("Right").then(|| name.replace("Right", "Left"))
}

/// Whether a bone is on the left by its name.
pub fn is_left(name: &str) -> bool {
    twin(name).is_some_and(|t| t.ends_with(['r', 'R']) && !name.ends_with(['r', 'R']) || t.contains("_r_") || t.contains("Right"))
}

fn some(names: &[String]) -> String {
    let more = names.len().saturating_sub(5);
    names.iter().take(5).cloned().collect::<Vec<_>>().join(", ") + &if more > 0 { format!(" and {more} more") } else { String::new() }
}

pub fn check(f: &Figure) -> Vec<Finding> {
    let mut out = Vec::new();
    super::holds::check(f, &mut out);
    if !f.clips.iter().any(|c| c.physics.whole()) { out.extend(super::pieces::floating(f)) }
    let mut say = |check: &'static str, severity: Severity, message: String, fix: &str| out.push(Finding { check, severity, message, fix: fix.into(), of: Vec::new(), at: None });
    use Severity::{Error, Warning};
    let g = globals(&f.joints, &f.rest());
    let roots: Vec<String> = f.joints.iter().filter(|j| j.parent.is_none()).map(|j| j.name.clone()).collect();
    if roots.len() > 1 {
        say("root", Error, format!("{} bones hang on nothing ({}); a game wants one root", roots.len(), some(&roots)), "hang them all on one root bone at the origin");
    } else if f.mesh.faces() > 0 && len([g[0].t[0], g[0].t[1], 0.]) > 0.02 {
        say("root", Warning, format!("the root {} stands {:.2} m from the origin", f.joints[0].name, len(g[0].t)), "put the root bone on the floor at the origin, or a capsule in the game stands beside the body");
    }
    let odd: Vec<String> = f.joints.iter().filter(|j| j.name.contains([' ', ':', '|'])).map(|j| j.name.clone()).collect();
    if !odd.is_empty() {
        say("name", Warning, format!("bone names with spaces or colons: {}", some(&odd)), "use letters, digits and _; engines rename the rest");
    }
    let sized: Vec<String> = f.joints.iter().filter(|j| j.rest.s.iter().any(|s| (s - 1.).abs() > 1e-3)).map(|j| j.name.clone()).collect();
    if !sized.is_empty() {
        say("scale", Error, format!("bones scaled at rest: {}", some(&sized)), "a bone at rest is of size 1; scale the mesh and the bones' places instead");
    }
    // Things let go (`physics.sim`): no body, but as many bones as there are things.
    if f.clips.iter().any(|c| c.physics.whole()) {
        f.notes.iter().for_each(|m| say("physics", Warning, m.clone(), "say it in add(), if it matters"));
        return out;
    }
    if let Some((bad, fix)) = super::neck::wrong(f) { say("neck", Error, bad, fix) }
    // Sides: a twin for each, mirrored across X.
    let (mut lone, mut skew) = (Vec::new(), Vec::new());
    // A socket needs no twin: nothing hangs on it, and it holds no skin or, whole, what is held there.
    let mut bare = vec![f.mesh.faces() > 0; f.joints.len()];
    f.joints.iter().filter_map(|j| j.parent).chain(f.skin.iter().flatten().filter(|(_, w)| (0.001..0.99).contains(w)).map(|(j, _)| *j as usize)).for_each(|j| bare[j] = false);
    // Nor need the lames of a hand that holds something be where the other's are.
    let lames = super::harness::lames(f);
    for (i, j) in f.joints.iter().enumerate().filter(|(i, _)| !lames[*i]) {
        let Some(t) = twin(&j.name) else { continue };
        match f.joint(&t) {
            None if bare[i] => {}
            None => lone.push(j.name.clone()),
            Some(k) if k > i => {
                let m = g[k].t;
                let off = len(sub(g[i].t, [-m[0], m[1], m[2]]));
                if off > 0.01 {
                    skew.push(format!("{} by {:.1} cm", j.name, off * 100.));
                }
            }
            _ => {}
        }
    }
    if !lone.is_empty() {
        say("sides", Warning, format!("bones of one side with no twin: {}", some(&lone)), "check the names' sides, so mirroring and moving clips to another body pair them");
    }
    if !skew.is_empty() && f.mesh.faces() > 0 {
        say("sides", Warning, format!("left and right are not mirror images: {}", some(&skew)), "build one side and mirror it, unless it is meant");
    }
    if f.mesh.faces() == 0 {
        return out;
    }
    if f.loose > 0 {
        say("weights", Error, format!("{} points hang on no bone; they stay behind when the body moves", f.loose), "add them again in a recipe with bone=\"auto\", or weights() of a body like it");
    }
    // Not those of a garment: `cloth.wear` gives it up to eight itself, for it would tear at an elbow or a fork with four.
    let mut own = vec![true; f.skin.len()];
    if let Some(w) = f.mesh.u32s("worn") { for t in (0..f.mesh.faces()).filter(|t| w[*t] > 0) { f.mesh.face_verts(t).iter().for_each(|v| own[*v as usize] = false) } }
    let over = |n: usize| f.skin.iter().zip(&own).filter(|(h, own)| **own && h.iter().filter(|(_, w)| *w > 0.001).count() > n).count();
    if over(4) > 0 {
        say("weights", Warning, format!("{} points hang on more than four bones", over(4)), "fine for UE5 on a PC; phones and Godot's usual skin take four");
    }
    // A point much nearer other bones than those that hold it: a hand's skin on a hip.
    let size = f.mesh.bounds().map_or(1., |(a, b)| len(sub(b, a)));
    let mut far = 0;
    let mut first = None;
    // A cape hung from one bone was hung so: what is all of one bone is no skin that went astray.
    let mut whole = vec![None; f.skin.len()];
    if let Some(mat) = f.mesh.u32s("mat") {
        let mut one: Vec<Option<Option<u16>>> = vec![None; f.mats.len()];
        for (t, m) in f.mesh.corner_verts.as_chunks::<3>().0.iter().zip(mat) {
            for v in t {
                let h = &f.skin[*v as usize];
                let bone = h.iter().find(|(_, w)| *w > 0.99).map(|(j, _)| *j);
                if let Some(o) = one.get_mut(*m as usize) { *o = Some(match *o { None => bone, Some(b) => b.filter(|b| Some(*b) == bone) }) }
            }
        }
        for (t, m) in f.mesh.corner_verts.as_chunks::<3>().0.iter().zip(mat) {
            t.iter().for_each(|v| whole[*v as usize] = one.get(*m as usize).copied().flatten().flatten());
        }
    }
    // A bone that holds nothing, as a root on the floor, is no nearer one.
    let mut holds = vec![false; f.joints.len()];
    f.skin.iter().flatten().filter(|(_, w)| *w > 0.2).for_each(|(j, _)| holds[*j as usize] = true);
    for (v, h) in f.skin.iter().enumerate().filter(|(v, _)| whole[*v].is_none()) {
        let p = f.mesh.positions[v];
        let held = h.iter().filter(|(_, w)| *w > 0.2).map(|(j, _)| near_bone(f, &g, *j as usize, p)).fold(f32::MAX, f32::min);
        // Far alone is no fault (the top of a head): some other bone must be much the nearer.
        if held < f32::MAX && held > size * 0.18 && (0..f.joints.len()).any(|j| holds[j] && near_bone(f, &g, j, p) < held * 0.3) {
            far += 1;
            first.get_or_insert((v, h[0].0));
        }
    }
    if let Some((v, j)) = first.filter(|_| far > f.skin.len() / 200) {
        say("weights", Warning, format!("{far} points are held by bones far from them; one at {:?} by {}", f.mesh.positions[v].map(|x| (x * 100.).round() / 100.), f.joints[j as usize].name), "look at art_film with paint=\"weights\", or name the bone of what is added");
    }
    let Some((lo, hi)) = f.mesh.bounds() else { return out };
    let tall = hi[2] - lo[2];
    if !(0.05..=30.).contains(&tall) {
        say("size", Warning, format!("it is {tall:.2} m tall"), "check the units it was exported in; a person is about 1.8 m");
    }
    // What a hand holds has its middle where that is.
    let held = f.joints.iter().any(|j| j.name == "gun" || j.name == "trigger");
    if f.joints.len() > 1 && !held && lo[2].abs() > 0.05 * tall.max(0.2) && lo[2] > -0.5 * tall {
        say("ground", Warning, format!("its lowest point is at z = {:.2} m", lo[2]), "stand it on z = 0, unless it flies or is only arms");
    }
    // It faces the way its toes, or the skin of its feet, point from its ankles.
    if super::moved::ahead(f).is_some_and(|a| a[1] > 0.7) {
        say("facing", Error, "it faces +Y; relay-art and glTF want a body to face -Y".into(), "turn it half round before it is rigged (art_convert turn=180)");
    }
    if super::moved::swapped(f) {
        say("sides", Warning, "its bones named left are on its right".into(), "swap the names, or mirror the body; clips moved with use() allow for it");
    }
    for c in f.cloth.iter().flat_map(|c| &c.findings) {
        say("cloth", if c.bad { Error } else { Warning }, c.message.clone(), &c.fix);
    }
    for m in &f.notes {
        if m == crate::hide::UNPAINTED { say("skin", Warning, m.clone(), "f.texture(tex.body(f)) for a human(), f.texture({\"its skin material\": tex.like(\"skin\")}) for another"); continue }
        say("file", Warning, m.clone(), "see to it where the file was made, if it matters");
    }
    crate::accept::sort(&mut out);
    out
}

/// How far a point is from a bone, a bone being the lines to those that hang on it.
pub fn near_bone(f: &Figure, g: &[super::math::Trs], j: usize, p: [f32; 3]) -> f32 {
    let mut best = len(sub(p, g[j].t));
    for (k, c) in f.joints.iter().enumerate().skip(j + 1) {
        if c.parent == Some(j) {
            best = best.min(to_segment(p, g[j].t, g[k].t).0);
        }
    }
    best
}

/// The distance from `p` to the line from `a` to `b`, and how far along the nearest place is.
pub fn to_segment(p: [f32; 3], a: [f32; 3], b: [f32; 3]) -> (f32, f32) {
    use relay_mesh::math::{add, dot, mul};
    let ab = sub(b, a);
    let l = dot(ab, ab);
    let t = if l < 1e-12 { 0. } else { (dot(sub(p, a), ab) / l).clamp(0., 1.) };
    (len(sub(p, add(a, mul(ab, t)))), t)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn sides() {
        for (a, b) in [("hand_l", "hand_r"), ("Hand.R", "Hand.L"), ("LeftFoot", "RightFoot"), ("index_01_l", "index_01_r"), ("toe_l_02", "toe_r_02")] {
            assert_eq!(twin(a).as_deref(), Some(b));
        }
        assert_eq!(twin("spine_01"), None);
        assert_eq!(twin("pelvis"), None);
        assert!(is_left("hand_l") && !is_left("hand_r") && is_left("LeftHand") && !is_left("RightHand") && is_left("Hand.L") && !is_left("Hand.R"));
    }
}

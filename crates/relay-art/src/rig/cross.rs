//! What a cloth hung from a line of places goes through. It holds to its line and lies on what is under it as it was made:
//! a sleeve that comes down beside the body in a clip comes through it, and nothing else asks after that ([`super::poke`]
//! looks at what is worn).

use super::Figure;
use crate::cloth::{Finding, Said};
use crate::recipe::Hang;
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{cross, len, sub};

/// Poses of a clip that are looked at.
const TIMES: usize = 6;
/// As long as this, metres, a line where two things meet is seen; and so long it is a fault in a shawl. A cape's side may brush an arm.
const SEEN: [f32; 2] = [0.03, 0.10];

/// The worst of them: how long the line is where the two meet, which face of the other it is, the clip and its second.
struct Cut { long: f32, face: usize, clip: Option<(String, f32)> }

fn worst(f: &Figure, part: &[u32], k: u32) -> Option<Cut> {
    let worn = f.mesh.u32s("worn");
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let own: Vec<usize> = (0..tris.len()).filter(|t| part[*t] == k).collect();
    let others: Vec<usize> = (0..tris.len()).filter(|t| part[*t] != k && worn.map_or(part[*t] == 0, |w| w[*t] > 0 && w[*t] % 2 == 0 || w[*t] == 0 && part[*t] == 0)).collect();
    if own.is_empty() || others.is_empty() { return None }
    let look = |at: &[[f32; 3]]| -> Option<(f32, usize)> {
        let tree = Bvh::new(others.iter().map(|t| tris[*t].map(|v| at[v as usize])).collect());
        let met: Vec<(f32, usize)> = own.par_iter().with_min_len(128).filter_map(|t| {
            let [a, b, c] = tris[*t].map(|v| at[v as usize]);
            let h = [(a, b), (b, c), (c, a)].iter().find_map(|(a, b)| tree.segment_hits(*a, *b))?;
            // About as much of the line as is in a face; and the cloth has two sides.
            Some((len(cross(sub(b, a), sub(c, a))).sqrt() / 2., others[h.tri as usize]))
        }).collect();
        // What it goes through most, by part.
        let mut by = std::collections::BTreeMap::<u32, (f32, usize)>::new();
        met.iter().for_each(|(l, t)| { let e = by.entry(part[*t]).or_insert((0., *t)); e.0 += l });
        by.into_values().max_by(|a, b| a.0.total_cmp(&b.0))
    };
    let mut out = look(&f.mesh.positions).map(|(long, face)| Cut { long, face, clip: None });
    for c in &f.clips {
        for i in (0..c.frames.len()).step_by(c.frames.len().div_ceil(TIMES).max(1)) {
            let Some((long, face)) = look(&f.posed(&c.frames[i], c.morphs.get(i).map_or(&[], |m| m))) else { continue };
            if out.as_ref().is_none_or(|o| long > o.long) { out = Some(Cut { long, face, clip: Some((c.name.clone(), i as f32 / c.fps)) }) }
        }
    }
    out
}

/// Whether a line of places is that of a shawl: round behind the neck, from the one arm to the other.
pub(crate) fn shawl(along: &[String], long: f64) -> bool {
    let of = |s: &String, all: &[&str]| all.iter().any(|a| s.to_lowercase().starts_with(a));
    let arm = ["upperarm", "lowerarm", "hand", "clavicle"];
    along.len() > 2 && long < 0.8 && along.first().is_some_and(|s| of(s, &arm)) && along.last().is_some_and(|s| of(s, &arm)) && along[1..along.len() - 1].iter().any(|s| of(s, &["neck", "spine", "head"]))
}

/// What is wrong with each cloth of a figure that was hung: `hung` has its part and its line.
pub fn hung(f: &Figure, hung: &[(usize, &Hang)]) -> Option<Said> {
    let part = f.mesh.u32s("part")?;
    let mut findings = Vec::new();
    for (k, h) in hung {
        let name = f.parts.get(*k).filter(|n| !n.is_empty()).map_or("a hung cloth", String::as_str);
        let (round, size) = (shawl(&h.along, h.h), super::poke::size(f));
        let instead = if round { "cloth.wear(\"shawl\", on=f): it lies round the shoulders, crosses in front and goes with the arms" } else { "hang it clear of the arms: along= places further in or with an offset out; for what is worn there are cloth.wear(\"shawl\") and cloth.wear(\"apron\")" };
        if let Some(c) = worst(f, part, *k as u32).filter(|c| c.long > SEEN[0] * size) {
            let v = f.mesh.face_verts(c.face)[0] as usize;
            let what = f.parts.get(part[c.face] as usize).filter(|n| !n.is_empty()).cloned().or_else(|| f.mesh.u32s("mat").and_then(|m| f.mats.get(m[c.face] as usize)).cloned()).unwrap_or_else(|| "the body".into());
            let when = c.clip.map_or("at rest".into(), |(n, s)| format!("in {n} at {s:.2} s"));
            findings.push(Finding { bad: round && c.long > SEEN[1] * size, message: format!("{name}, a cloth.hang(), goes through {what} along {:.0} cm {when}, near {}", c.long * 100., f.joints[f.skin[v][0].0 as usize].name), fix: instead.into() });
        } else if round {
            findings.push(Finding { bad: false, message: format!("{name}, a cloth.hang() from one arm behind the neck to the other, ends behind the back: nothing of it closes in front"), fix: instead.into() });
        }
    }
    (!findings.is_empty()).then_some(Said { points: 0, seconds: 0., ms: 0., settled: true, speed_mm: 0., stretch: 0., inside_mm: 0., crossings: 0, findings })
}

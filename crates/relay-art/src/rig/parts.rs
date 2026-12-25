//! What of a body can rest on something: its feet, knees and shins, hands, elbows, seat, back and
//! head, each as the skin it is, since that and not a bone is what touches.

use super::moved::plain;
use super::{blend, globals, Figure, Hang};
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, Xf, V3};

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Kind {
    Foot,
    Knee,
    Hand,
    Elbow,
    Seat,
    Back,
    Head,
}

/// Some of a body's skin that may come to rest.
pub struct Part {
    pub name: String,
    pub kind: Kind,
    /// Its own bone: the foot, the shin, the hand, the forearm, the pelvis.
    pub bone: usize,
    /// Its points at rest and what holds them, few enough to be looked at often.
    pub skin: Vec<(V3, Hang)>,
    /// How many of those, the first, it can rest on: a shin's lower end is by the floor as its foot stands.
    pub can: usize,
    /// All it can rest on, for the last millimetre.
    pub all: Vec<(V3, Hang)>,
    /// A hand's own way: where its palm looks at rest.
    pub palm: Option<V3>,
}

/// The most points of one part that are looked at each time.
const MOST: usize = 170;

/// `all` thinned to `most` points that lie as far from each other as they can: its outermost are among them.
fn spread(all: &[(V3, Hang)], most: usize) -> Vec<(V3, Hang)> {
    if all.len() <= most {
        return all.to_vec();
    }
    let mut far = vec![f32::MAX; all.len()];
    let mut at = 0;
    (0..most).map(|_| {
        let p = all[at].0;
        let mut next = (0, -1f32);
        for (i, (f, q)) in far.iter_mut().zip(all).enumerate() {
            let d = sub(q.0, p);
            *f = f.min(dot(d, d));
            if *f > next.1 { next = (i, *f) }
        }
        std::mem::replace(&mut at, next.0)
    }).map(|i| all[i]).collect()
}

/// Where a palm looks at rest: across its fingers and its thumb's side, whichever way it is held.
pub fn palm(f: &Figure, rest: &[super::math::Trs], hand: usize) -> Option<V3> {
    let side = if super::check::is_left(&f.joints[hand].name) { "_l" } else { "_r" };
    let at = |n: &str| f.joints.iter().position(|j| plain(&j.name) == format!("{n}_01{side}")).map(|j| rest[j].t);
    let (a, b) = (at("index")?, at("pinky").or_else(|| at("ring")).or_else(|| at("middle"))?);
    let (ahead, thumb) = (sub(mul(add(a, b), 0.5), rest[hand].t), sub(a, b));
    let n = if side == "_l" { cross(ahead, thumb) } else { cross(thumb, ahead) };
    (len(n) > 1e-8).then(|| unit(n))
}

/// What part of a body the skin on each bone is; none for what is held or worn on a bone of its own.
fn regions(f: &Figure) -> Vec<Option<String>> {
    let names: Vec<String> = f.joints.iter().map(|j| plain(&j.name)).collect();
    (0..names.len()).map(|j| {
        // A plate over a knee or an elbow is what that comes to rest on.
        if let Some(s) = f.slides.iter().find(|s| s.joint == j) {
            return [("calf", "knee"), ("lowerarm", "elbow")].iter().find_map(|(bone, part)| names[s.of[1]].strip_prefix(bone).map(|side| format!("{part}{side}")));
        }
        let mut k = Some(j);
        while let Some(i) = k {
            let n = names[i].as_str();
            let side = if n.ends_with("_l") { "_l" } else if n.ends_with("_r") { "_r" } else { "" };
            let of = |name: &str| Some(format!("{name}{side}"));
            // What is held in a hand hangs on a bone of its own and is no part of it.
            if j != i && !["thumb", "index", "middle", "ring", "pinky", "ball", "toe"].iter().any(|t| names[j].starts_with(t)) && !names[j].contains("half") && !names[j].contains("twist") && !names[j].contains("metacarpal") {
                return None;
            }
            if n.starts_with("foot") || n.starts_with("ball") && f.joints[i].parent.is_none_or(|p| !names[p].starts_with("foot")) { return of("foot") }
            if n.starts_with("calf") { return of("knee") }
            if n.starts_with("thigh") { return of("thigh") }
            if n.starts_with("hand") { return of("hand") }
            if n.starts_with("lowerarm") { return of("elbow") }
            if n.starts_with("upperarm") { return of("upperarm") }
            if n.starts_with("clavicle") || n.starts_with("spine") { return of("back") }
            if n.starts_with("neck") || n == "head" { return of("head") }
            if n == "pelvis" { return of("seat") }
            k = f.joints[i].parent;
        }
        None
    }).collect()
}

/// Every part of a body that can touch something. A garment that swings is none of it, unless there is no other skin there.
pub fn of(f: &Figure) -> Vec<Part> {
    let rest = globals(&f.joints, &f.rest());
    let size = super::motion::scale_of(&rest);
    let region = regions(f);
    let find = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n);
    let mut swings = vec![false; f.mesh.vertices()];
    if let Some(s) = f.mesh.u32s("swing") {
        (0..f.mesh.faces()).filter(|t| s[*t] > 0).for_each(|t| f.mesh.face_verts(t).iter().for_each(|v| swings[*v as usize] = true));
    }
    // How far down its thigh, or its upper arm, a point is.
    let along = |p: V3, a: &str, b: &str, side: &str| -> f32 {
        let (Some(a), Some(b)) = (find(&format!("{a}{side}")), find(&format!("{b}{side}"))) else { return 0. };
        super::check::to_segment(p, rest[a].t, rest[b].t).1
    };
    let mut parts: Vec<Part> = Vec::new();
    for (name, kind, bone) in [("foot", Kind::Foot, "foot"), ("knee", Kind::Knee, "calf"), ("hand", Kind::Hand, "hand"), ("elbow", Kind::Elbow, "lowerarm")].into_iter().flat_map(|(n, k, b)| ["_l", "_r"].map(|s| (format!("{n}{s}"), k, format!("{b}{s}")))).chain([("seat", Kind::Seat, "pelvis"), ("back", Kind::Back, "spine_01"), ("head", Kind::Head, "head")].map(|(n, k, b)| (n.to_string(), k, b.to_string()))) {
        let Some(bone) = find(&bone) else { continue };
        let palm = (kind == Kind::Hand).then(|| palm(f, &rest, bone)).flatten();
        parts.push(Part { name, kind, bone, skin: Vec::new(), can: 0, all: Vec::new(), palm });
    }
    let mut spare: Vec<Vec<(V3, Hang)>> = vec![Vec::new(); parts.len()];
    let mut more = spare.clone();
    // What is thicker than a body is on it, not of it: a bag on a back, a ring behind a head.
    let most = |k: Kind| size * match k { Kind::Foot => 0.24, Kind::Knee | Kind::Elbow => 0.1, Kind::Hand => 0.24, Kind::Seat | Kind::Back => 0.24, Kind::Head => 0.2 };
    let kids: Vec<Vec<usize>> = (0..f.joints.len()).map(|j| (0..f.joints.len()).filter(|k| f.joints[*k].parent == Some(j)).collect()).collect();
    let hung = super::swing::added(f);
    for ((h, p), swings) in f.skin.iter().zip(f.mesh.positions.iter()).zip(&swings) {
        let j = h[0].0 as usize;
        // A lantern on a chain is no part of the hand.
        if hung[j] { continue }
        let Some(name) = &region[j] else { continue };
        let side = if name.ends_with("_l") { "_l" } else if name.ends_with("_r") { "_r" } else { "" };
        let name = match name.trim_end_matches(side) {
            "thigh" => { let x = along(*p, "thigh", "calf", side); if x > 0.8 { format!("knee{side}") } else if x < 0.45 { "seat".to_string() } else { continue } }
            "upperarm" => if along(*p, "upperarm", "lowerarm", side) > 0.85 { format!("elbow{side}") } else { "back".to_string() },
            // The shin as far as the ankle, whose skin the foot has.
            _ => name.clone(),
        };
        let Some(i) = parts.iter().position(|x| x.name == name) else { continue };
        let near = kids[j].iter().map(|k| super::check::to_segment(*p, rest[j].t, rest[*k].t).0).fold(len(sub(*p, rest[j].t)), f32::min);
        // All of a plate over a joint is where that rests, its boss first, however far out it stands.
        if near > most(parts[i].kind) && !f.slides.iter().any(|s| s.joint == j) { continue }
        let low = parts[i].kind == Kind::Knee && along(*p, "calf", "foot", side) > 0.6 || parts[i].kind == Kind::Elbow && along(*p, "lowerarm", "hand", side) > 0.6;
        if *swings { spare[i].push((*p, *h)) } else if low { more[i].push((*p, *h)) } else { parts[i].all.push((*p, *h)) }
    }
    for (p, (spare, more)) in parts.iter_mut().zip(spare.into_iter().zip(more)) {
        if p.all.len() < 12 { p.all.extend(spare) }
        p.skin = spread(&p.all, MOST);
        p.can = p.skin.len();
        p.skin.extend(spread(&more, MOST / 4));
    }
    if f.mesh.faces() == 0 {
        // Bones alone: each stands for a little of the skin that is not there.
        for p in &mut parts {
            let ends: Vec<usize> = std::iter::once(p.bone).chain((0..f.joints.len()).filter(|k| *k != p.bone && region[*k].as_ref().is_some_and(|r| *r == p.name))).collect();
            let thick = size * match p.kind { Kind::Foot | Kind::Hand => 0.02, Kind::Knee | Kind::Elbow => 0.05, _ => 0.1 };
            for j in ends {
                for d in [[1., 0., 0.], [-1., 0., 0.], [0., 1., 0.], [0., -1., 0.], [0., 0., 1.], [0., 0., -1.]] {
                    let q = add(rest[j].t, mul(d, if p.kind == Kind::Foot { rest[j].t[2].clamp(0.001, thick * 4.) } else { thick }));
                    p.all.push((q, super::hang(vec![(j as u16, 1.)])));
                }
            }
            p.skin = p.all.clone();
            p.can = p.skin.len();
        }
    }
    parts.retain(|p| p.all.len() >= 6);
    parts
}

impl Part {
    pub fn at(skin: &[(V3, Hang)], by: &[Xf]) -> Vec<V3> {
        skin.iter().map(|(p, h)| blend(by, h).point(*p)).collect()
    }

    /// Whether `word` means it: its name, its name without a side, or that in the plural.
    pub fn is(&self, word: &str) -> bool {
        let w = word.to_lowercase();
        let own = self.name.trim_end_matches("_l").trim_end_matches("_r");
        w == self.name || w == own || w == format!("{own}s") || own == "foot" && w == "feet" || own == "knee" && ["shin", "shins", "calf", &format!("shin{}", &self.name[own.len()..]), &format!("calf{}", &self.name[own.len()..])].contains(&w.as_str()) || own == "elbow" && ["forearms", "forearm", &format!("lowerarm{}", &self.name[own.len()..])].contains(&w.as_str())
    }
}

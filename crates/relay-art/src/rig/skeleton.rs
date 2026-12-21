//! Skeletons ready to use, in the places a body of that height has them: a person's with the
//! names of Unreal's mannequin, and a four-legged animal's. Bones stand unturned, so a key's
//! turn is about the model's own axes.

use super::math::Trs;
use super::Joint;
use relay_mesh::math::{sub, V3};

/// What a body is built like: 1 is as the template has it.
#[derive(Debug, Clone, Copy)]
pub struct Build {
    pub height: f64,
    pub legs: f64,
    pub arms: f64,
    pub width: f64,
    pub head: f64,
    pub neck: f64,
    /// A four-legged body's back, front to rear.
    pub length: f64,
    pub fingers: bool,
    pub tail: u32,
}

pub type Bone = (String, Option<String>, V3);

/// Bones as where they are in the model, hung on names.
pub fn hang(bones: &[Bone]) -> Result<Vec<Joint>, String> {
    let mut out: Vec<Joint> = Vec::with_capacity(bones.len());
    let mut at: Vec<V3> = Vec::new();
    for (name, parent, p) in bones {
        if out.iter().any(|j| j.name == *name) {
            return Err(format!("two bones are named {name}"));
        }
        let up = match parent {
            Some(q) => Some(out.iter().position(|j| j.name == *q).ok_or_else(|| {
                let names: Vec<&str> = out.iter().map(|j| j.name.as_str()).collect();
                format!("{name} hangs on {q}, which is not a bone yet{}", crate::nearest(q, &names).map(|n| format!("; did you mean {n}?")).unwrap_or_default())
            })?),
            None => None,
        };
        out.push(Joint { name: name.clone(), parent: up, rest: Trs::at(up.map_or(*p, |u| sub(*p, at[u]))) });
        at.push(*p);
    }
    Ok(out)
}

/// A template's bones by its name.
pub fn template(kind: &str, b: &Build) -> Result<Vec<Bone>, String> {
    match kind {
        "biped" | "human" => Ok(biped(b)),
        // The same bones, so a person's clips move onto it by name: broad, long-armed, small-headed.
        "giant" => Ok(biped(&Build { legs: b.legs * 0.9, arms: b.arms * 1.15, width: b.width * 1.5, head: b.head * 0.72, neck: b.neck * 0.75, ..*b })),
        "quadruped" => Ok(quadruped(b)),
        _ => Err(format!("no skeleton named {kind:?}{}: it is {}, or make bones with bone()", crate::nearest(kind, &KINDS).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default(), KINDS.map(|k| format!("{k:?}")).join(", "))),
    }
}

pub const KINDS: [&str; 4] = ["biped", "human", "giant", "quadruped"];

/// How tall a template is when a recipe does not say.
pub fn tall(kind: &str) -> f64 {
    match kind { "giant" => 3.6, "quadruped" => 0.7, _ => 1.8 }
}

struct Maker {
    out: Vec<Bone>,
    k: f64,
}

impl Maker {
    fn add(&mut self, name: &str, parent: &str, p: [f64; 3]) {
        self.out.push((name.into(), (!parent.is_empty()).then(|| parent.into()), p.map(|x| (x * self.k) as f32)));
    }

    /// Both sides: `*` in the names is l or r, the left on +x.
    fn pair(&mut self, name: &str, parent: &str, p: [f64; 3]) {
        for (side, s) in [("l", 1.), ("r", -1.)] {
            self.add(&name.replace('*', side), &parent.replace('*', side), [p[0] * s, p[1], p[2]]);
        }
    }
}

/// A person of 1.8 m, arms out and down (A-pose), made to `b`.
fn biped(b: &Build) -> Vec<Bone> {
    let leg = 0.96 * b.legs;
    let trunk = 0.50;
    let (neck, head) = (0.085 * b.neck, 0.235 * b.head);
    // The template is of whatever height its parts add up to; the whole is then scaled to size.
    let tall = leg + trunk + neck + head;
    let mut m = Maker { out: Vec::new(), k: b.height / tall };
    let w = b.width;
    m.add("root", "", [0., 0., 0.]);
    m.add("pelvis", "root", [0., 0.01, leg]);
    let mut last = "pelvis".to_string();
    for (i, (y, z)) in [(0.005, 0.05), (-0.002, 0.13), (0.0, 0.21), (0.015, 0.30), (0.03, 0.39)].into_iter().enumerate() {
        let n = format!("spine_{:02}", i + 1);
        m.add(&n, &last, [0., y, leg + z]);
        last = n;
    }
    m.add("neck_01", &last, [0., 0.02, leg + trunk]);
    m.add("neck_02", "neck_01", [0., 0.005, leg + trunk + neck * 0.5]);
    m.add("head", "neck_02", [0., -0.01, leg + trunk + neck]);
    let s = leg + trunk - 0.055;
    let a = b.arms;
    m.pair("clavicle_*", &last, [0.02 * w, 0.0, s]);
    let (sx, sz) = (0.175 * w, s + 0.005);
    // Down from the shoulder at 45 degrees, the forearm a little forward.
    let el = [sx + 0.19 * a, 0.035, sz - 0.19 * a];
    let wr = [el[0] + 0.165 * a, -0.005, el[2] - 0.165 * a];
    m.pair("upperarm_*", "clavicle_*", [sx, 0.025, sz]);
    m.pair("lowerarm_*", "upperarm_*", el);
    m.pair("hand_*", "lowerarm_*", wr);
    if b.fingers {
        let d = std::f64::consts::FRAC_1_SQRT_2;
        let h = 0.085 * a.sqrt();
        for (f, y, long) in [("index", -0.03, 0.95), ("middle", -0.008, 1.), ("ring", 0.013, 0.94), ("pinky", 0.032, 0.78)] {
            let mut p = [wr[0] + h * d, wr[1] + y, wr[2] - h * d];
            let mut up = "hand_*".to_string();
            for (i, l) in [0.042, 0.026, 0.02].into_iter().enumerate() {
                let n = format!("{f}_{:02}_*", i + 1);
                m.pair(&n, &up, p);
                up = n;
                p = [p[0] + l * long * d, p[1], p[2] - l * long * d];
            }
        }
        for (i, p) in [[0.02, -0.03, -0.012], [0.042, -0.052, -0.03], [0.058, -0.066, -0.046]].into_iter().enumerate() {
            let up = if i == 0 { "hand_*".into() } else { format!("thumb_{:02}_*", i) };
            m.pair(&format!("thumb_{:02}_*", i + 1), &up, [wr[0] + p[0], wr[1] + p[1], wr[2] + p[2]]);
        }
    }
    m.pair("thigh_*", "pelvis", [0.095 * w, 0.01, leg - 0.035]);
    m.pair("calf_*", "thigh_*", [0.105 * w, 0.0, leg * 0.525]);
    m.pair("foot_*", "calf_*", [0.11 * w, 0.03, 0.085]);
    m.pair("ball_*", "foot_*", [0.115 * w, -0.10, 0.022]);
    tail(&mut m, b.tail, [0., 0.10, leg + 0.02], [0., 0.12, -0.03]);
    m.out
}

/// A four-legged animal 0.7 m at the shoulder, the size of a big dog; its `height` is to the shoulder.
fn quadruped(b: &Build) -> Vec<Bone> {
    let leg = 0.62 * b.legs;
    let mut m = Maker { out: Vec::new(), k: b.height / (leg + 0.08) };
    let (w, l) = (b.width, b.length);
    let back = 0.30 * l;
    m.add("root", "", [0., 0., 0.]);
    m.add("pelvis", "root", [0., back, leg]);
    m.add("spine_01", "pelvis", [0., back - 0.13 * l, leg + 0.02]);
    m.add("spine_02", "spine_01", [0., back - 0.29 * l, leg + 0.02]);
    m.add("spine_03", "spine_02", [0., back - 0.45 * l, leg + 0.01]);
    let front = back - 0.60 * l;
    m.add("neck_01", "spine_03", [0., front - 0.03, leg + 0.03]);
    m.add("neck_02", "neck_01", [0., front - 0.03 - 0.09 * b.neck, leg + 0.03 + 0.09 * b.neck]);
    let h = [0., front - 0.03 - 0.17 * b.neck, leg + 0.03 + 0.17 * b.neck];
    m.add("head", "neck_02", h);
    m.add("jaw", "head", [0., h[1] - 0.04 * b.head, h[2] - 0.035 * b.head]);
    m.pair("scapula_*", "spine_03", [0.055 * w, front + 0.05, leg + 0.03]);
    m.pair("foreleg_upper_*", "scapula_*", [0.085 * w, front - 0.02, leg - 0.12]);
    m.pair("foreleg_lower_*", "foreleg_upper_*", [0.085 * w, front + 0.045, leg * 0.53]);
    m.pair("forefoot_*", "foreleg_lower_*", [0.085 * w, front + 0.01, 0.085]);
    m.pair("foretoe_*", "forefoot_*", [0.085 * w, front - 0.03, 0.02]);
    m.pair("thigh_*", "pelvis", [0.075 * w, back + 0.02, leg - 0.05]);
    m.pair("calf_*", "thigh_*", [0.085 * w, back - 0.045, leg * 0.56]);
    m.pair("foot_*", "calf_*", [0.085 * w, back + 0.10, 0.165]);
    m.pair("ball_*", "foot_*", [0.085 * w, back + 0.055, 0.02]);
    tail(&mut m, b.tail, [0., back + 0.09, leg + 0.01], [0., 0.09, -0.02]);
    m.out
}

fn tail(m: &mut Maker, n: u32, from: [f64; 3], step: [f64; 3]) {
    let mut up = "pelvis".to_string();
    for i in 0..n {
        let name = format!("tail_{:02}", i + 1);
        m.add(&name, &up, std::array::from_fn(|k| from[k] + step[k] * i as f64));
        up = name;
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn templates_stand_as_asked() {
        let b = Build { height: 1.8, legs: 1., arms: 1., width: 1., head: 1., neck: 1., length: 1., fingers: true, tail: 0 };
        let j = hang(&template("biped", &b).unwrap()).unwrap();
        let f = super::super::Figure { joints: j, ..Default::default() };
        assert!(super::super::check::check(&f).is_empty(), "{:?}", super::super::check::check(&f));
        assert_eq!(f.joints.len(), 56);
        assert!(f.joint("middle_03_r").is_some() && f.joint("ball_l").is_some());
        let q = hang(&template("quadruped", &Build { tail: 4, height: 1., ..b }).unwrap()).unwrap();
        assert_eq!(super::super::motion::feet(&super::super::Figure { joints: q, ..Default::default() }).len(), 4);
        assert!(hang(&[("a".into(), None, [0.; 3]), ("b".into(), Some("aa".into()), [0.; 3])]).unwrap_err().contains("did you mean a?"));
    }
}

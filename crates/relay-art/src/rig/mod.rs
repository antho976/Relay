//! Things that move: a skeleton, the skin on it, and its clips (docs/ART.md, "Characters").
//!
//! A [`Figure`] is in the recipes' space: metres, Z up, facing -Y (glTF's +Z). Its bones stand as
//! they stood when the skin was made, so no bind matrices are kept beside them. A clip is a whole
//! pose a frame: every op on one is then a plain loop, and what a file keyed in its own way comes
//! out the same whoever wrote it.

/// What stands after the `^` of a place such as `hand_r^0,0,.15`: how far off, in the world's axes.
pub fn upright(off: &str) -> Option<relay_mesh::math::V3> {
    let v: Vec<f32> = off.split(',').map(|x| x.trim().parse().ok()).collect::<Option<_>>()?;
    v.try_into().ok()
}

pub mod advice;
pub mod act;
pub mod calls;
pub mod broken;
pub mod check;
pub mod clean;
pub mod crease;
pub mod cross;
pub mod dress;
pub mod fbx;
pub mod feet;
mod elbow;
pub mod film;
pub mod fit;
pub mod flex;
pub mod follow;
pub mod face;
pub mod gaits;
pub mod glb;
mod cinch;
pub mod girth;
pub mod go;
pub mod acting;
pub mod grab;
pub mod graft;
pub mod grip;
pub mod grow;
pub mod hand;
pub mod harness;
pub mod strap;
pub mod helpers;
pub mod holds;
pub mod beast;
pub mod human;
pub mod loose;
pub mod lap;
pub mod make;
pub mod manner;
pub mod mend;
pub mod math;
pub mod moved;
pub mod panel;
pub mod plate;
pub mod palm;
pub mod parts;
pub mod pieces;
pub mod set;
pub mod settle;
pub mod stage;
pub mod touch;
pub mod motion;
pub mod names;
pub mod plates;
mod cover;
pub mod mount;
pub mod neck;
pub mod sense;
pub mod pend;
pub mod poke;
pub mod polish;
pub mod range;
pub mod roam;
pub mod fitted;
pub mod glove;
pub mod shoe;
pub mod skeleton;
pub mod rings;
pub mod slip;
pub mod stride;
pub mod taken;
pub mod turning;
pub mod swing;
pub mod watch;
pub mod tear;
pub mod hide;
pub mod lining;
pub mod look;
pub mod press;
pub mod veil;
pub mod wear;
pub mod whole;

use math::Trs;
use rayon::prelude::*;
use relay_mesh::math::{add, Xf, V3};
use relay_mesh::Mesh;
use serde_json::Value;

#[derive(Debug, Clone, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Joint {
    pub name: String,
    /// Always before it in the list.
    pub parent: Option<usize>,
    pub rest: Trs,
}

/// Most bones one point hangs on; UE5 takes 8 with 16-bit indices, a phone wants 4.
pub const HANGS: usize = 8;
/// The bones that move a point and how much, most first; unused ones weigh 0.
pub type Hang = [(u16, f32); HANGS];

/// Points moved from where they are, by an amount a clip or the game sets: a smile, a blink.
#[derive(Debug, Clone, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Morph {
    pub name: String,
    pub moves: Vec<(u32, V3)>,
}

#[derive(Debug, Clone, Default, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Clip {
    pub name: String,
    pub fps: f32,
    pub looped: bool,
    /// Each joint, a frame.
    pub frames: Vec<Vec<Trs>>,
    /// The frame before its first, where it was cut out of a loop: what was under way there goes on in it. Empty for any other.
    pub before: Vec<Trs>,
    /// Each morph's amount, a frame; empty when none moves.
    pub morphs: Vec<Vec<f32>>,
    /// What did not come out as the recipe asked: a place a hand cannot reach.
    pub notes: Vec<String>,
    /// What was done to it that is worth a number: how far a body leaned to reach, what was cleaned.
    #[serde(with = "crate::shelf::as_json")] pub did: Vec<Value>,
    /// Its keys were thinned: a file leaves out those that lie on the line between their neighbours.
    pub thin: bool,
    /// What the recipe said must be true of it (`expect()`), checked when it is measured.
    #[serde(with = "crate::shelf::as_json")] pub expects: Vec<crate::recipe::Expect>,
    /// What stands round the body in it (`scene()`); no file has it.
    pub stage: stage::Stage,
    /// When bodies with weight move it instead of keys, and what struck what.
    pub physics: crate::physics::bake::Baked,
    /// How much each hand does something of the clip's own and lets go what the figure has it hold: a side, a frame.
    pub free: Vec<(usize, Vec<f32>)>,
    /// How much each hand lies on a thigh, a side, a frame, for it to be laid there once more on the cloth as that fell ([`lap::swung`]).
    /// Not as long as the clip where that was cut or stretched since: then it is left.
    #[serde(default)] pub lap: Vec<[f32; 2]>,
    /// What of note happens in it, and when: feet that land, blows, cues.
    #[serde(with = "crate::shelf::as_json")] pub events: Vec<acting::Event>,
    /// Seconds from and to in which it is not on its feet by intent: it rolls, or falls.
    pub tossed: Vec<[f32; 2]>,
    /// What its hands take, and where that is each frame (`grip()`).
    pub props: Vec<grab::Prop>,
    /// The ground it goes over where that is no flat floor, and what bears it where that is not its feet.
    pub roam: roam::Roamed,
}

impl Clip {
    pub fn length(&self) -> f32 {
        self.frames.len().saturating_sub(1) as f32 / self.fps
    }

    /// Whether it rolls or falls at a frame.
    pub fn is_tossed(&self, i: usize) -> bool {
        let t = i as f32 / self.fps;
        self.tossed.iter().any(|w| (w[0]..=w[1]).contains(&t))
    }

    /// What bears it at a frame where that is not its feet.
    pub fn borne(&self, i: usize) -> Option<roam::Borne> {
        let t = i as f32 / self.fps;
        self.roam.borne.iter().find(|(w, _)| (w[0] - 1e-3..=w[1] + 0.6 / self.fps).contains(&t)).map(|(_, b)| *b)
    }

    /// The clip with its root where the game has it, for one that stays on its spot among things.
    pub fn travelled(&self) -> std::borrow::Cow<'_, Clip> {
        if self.stage.things.is_empty() { return std::borrow::Cow::Borrowed(self) }
        if self.roam.goes == [0.; 3] {
            // One whose own root goes on past things is a round of it in the file, and none among them.
            let on = self.looped && self.roam.under == Some(roam::ground::Under::Scene) && self.frames.first().zip(self.frames.last()).is_some_and(|(a, b)| relay_mesh::math::len(relay_mesh::math::sub(a[0].t, b[0].t)) > 1e-3);
            return if on { std::borrow::Cow::Owned(Clip { looped: false, ..self.clone() }) } else { std::borrow::Cow::Borrowed(self) };
        }
        let mut c = self.clone();
        let last = c.frames.len().saturating_sub(1).max(1) as f32;
        for (i, p) in c.frames.iter_mut().enumerate() { p[0].t = add(p[0].t, self.roam.goes.map(|x| x * i as f32 / last)) }
        // What goes on goes round no more.
        (c.looped, c.roam.goes) = (false, [0.; 3]);
        std::borrow::Cow::Owned(c)
    }

    /// Whether it leans on something it pushes or pulls at a frame.
    pub fn leans(&self, i: usize) -> bool {
        let t = i as f32 / self.fps;
        self.events.iter().any(|e| matches!(e.name.as_str(), "push" | "pull") && (e.t - 0.3..=e.t + e.long.unwrap_or(0.) + 0.3).contains(&t))
    }

    /// The pose at a time, held past either end.
    pub fn at(&self, time: f32) -> Vec<Trs> {
        let f = (time * self.fps).clamp(0., self.frames.len().saturating_sub(1) as f32);
        let i = f.floor() as usize;
        let j = (i + 1).min(self.frames.len() - 1);
        self.frames[i].iter().zip(&self.frames[j]).map(|(a, b)| a.mix(b, f - i as f32)).collect()
    }

    /// Whether it ends as it began; files do not say which of theirs do.
    pub fn round_again(&self) -> bool {
        let (Some(a), Some(b)) = (self.frames.first(), self.frames.last()) else { return false };
        self.looped || self.frames.len() > 2 && a.iter().zip(b).all(|(a, b)| {
            let same: f32 = a.r.iter().zip(&b.r).map(|(a, b)| a * b).sum();
            relay_mesh::math::len(relay_mesh::math::sub(a.t, b.t)) < 2e-3 && same.abs() > 0.9998
        })
    }

    /// The pose `off` seconds before or after a time in it, and what time of it that is: what a lens open for a while
    /// sees. A loop goes on past its ends from where it is, however far a round took it; what is none stands still there.
    pub fn near(&self, time: f32, off: f32) -> (Vec<Trs>, f32) {
        let (t, long) = (time + off, self.length());
        let laps = if off != 0. && long > 0. && self.round_again() { if t > long { (t / long).ceil() as i32 - 1 } else { (t / long).floor().min(0.) as i32 } } else { 0 };
        let t = (t - laps as f32 * long).clamp(0., long);
        let mut pose = self.at(t);
        if let (true, Some(first), Some(last)) = (laps != 0, self.frames.first(), self.frames.last()) {
            let (from, to) = if laps > 0 { (first, last) } else { (last, first) };
            for ((p, from), to) in pose.iter_mut().zip(from).zip(to) {
                (0..laps.abs()).for_each(|_| *p = to.then(&p.from(from)));
            }
        }
        (pose, t)
    }
}

/// Materials and pictures as the file they came from has them, written back as they were.
#[derive(Debug, Clone, Default, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Look {
    #[serde(with = "crate::shelf::as_json")] pub materials: Vec<Value>,
    #[serde(with = "crate::shelf::as_json")] pub textures: Vec<Value>,
    #[serde(with = "crate::shelf::as_json")] pub samplers: Vec<Value>,
    /// Kind, name, bytes.
    pub images: Vec<(String, String, Vec<u8>)>,
}

#[derive(Debug, Clone, Default, serde::Serialize, serde::Deserialize)]
pub struct Figure {
    pub name: String,
    pub joints: Vec<Joint>,
    /// Triangles, with corner `normal` and `uv`, and `color` where it has any; face `mat`.
    #[serde(with = "crate::shelf::as_mesh")] pub mesh: Mesh,
    /// One a point of the mesh.
    pub skin: Vec<Hang>,
    pub mats: Vec<String>,
    pub morphs: Vec<Morph>,
    /// Not written down with it: see [`Figure::whole_on_disk`].
    #[serde(skip)] pub clips: Vec<Clip>,
    pub look: Look,
    /// Points the file hung on no bone; they are held by the first.
    pub loose: usize,
    /// Said when the file held something that was left out or put right.
    pub notes: Vec<String>,
    /// Its pictures, when the recipe paints it.
    pub maps: Option<std::sync::Arc<crate::tex::Maps>>,
    /// How each of its garments fell.
    #[serde(with = "crate::shelf::as_json")] pub cloth: Vec<crate::cloth::Said>,
    /// Bones other bones move (`twist()`).
    pub driven: Vec<helpers::Driven>,
    /// Bones of armour: lames that go with two bones by a share, and plates that hang (`armor()`).
    pub slides: Vec<harness::Slide>,
    pub hung: Vec<harness::Hung>,
    /// What was put on it, by its `part` layer: the material the recipe named, which a painted one no longer has.
    pub parts: Vec<String>,
    /// The materials the recipe gave a figure that is painted, by the `named` face layer.
    pub named: Vec<String>,
    /// What is worn that swings, before a clip moves it; then the bones put in for it.
    pub sways: Vec<swing::Sway>,
    pub chains: Vec<swing::Chain>,
    #[serde(with = "crate::shelf::as_json")] pub swung: Vec<swing::Said>,
    /// What its hands hold in every clip (`grip()`), those that go along with another's last.
    pub holds: Vec<std::sync::Arc<holds::Hold>>,
    /// How much higher than barefoot it stands in its shoes, once it is [`raised`](Figure::raised).
    pub lift: f32,
    /// How its feet stand in high heels, until it is raised, and by how many degrees they are turned down in them.
    pub arches: Vec<shoe::Arch>,
    pub pitch: f32,
    /// How much of its height is its high heels, once it stands in them; a file of it keeps both.
    pub high: f32,
    /// How much of what its skin holds is its coat, cubic metres: a beast's lies in its hair, and that weighs nothing.
    pub fluff: f32,
    /// Where the clips of each `locomotion()` lie in a blend space.
    pub blend: Vec<(String, Vec<set::Sample>)>,
    /// Parts there is a finer make of, for its pictures: by the `part` layer, with the slot of its material.
    #[serde(with = "crate::shelf::as_meshes")] pub fine: Vec<(u32, u32, std::sync::Arc<Mesh>)>,
    /// The garments, by their `worn` layer, that leave what is under them whole (`hide=False`).
    pub keeps: Vec<u32>,
    /// Its hair, as strands (`groom()`).
    #[serde(skip)] pub grooms: Vec<std::sync::Arc<crate::groom::Groom>>,
    /// The materials of the strips that stand for them in a game: their faces are left out where strands are drawn.
    pub hairy: Vec<String>,
    /// Its mesh before those strips were put on it.
    #[serde(skip)] pub bald: Option<std::sync::Arc<crate::groom::cards::Bald>>,
    /// Its skin whole, with what clothes hide of it, for hair to grow from: with its weights and materials alone.
    pub bare: Option<std::sync::Arc<Figure>>,
    /// The number of the first garment's part (`wear()`); the rest follow it, then the panels.
    pub dress: u32,
    /// How many there are of both: they are cut from the skin, and what comes after them is not.
    pub cut: u32,
    /// The first part that is sewn cloth or laid on; of what is worn, shoes and gloves come between those cut from the skin and this.
    pub sewn: u32,
    /// How wide its flesh is, for arms to hang beside (`fat()`).
    pub girth: Option<std::sync::Arc<girth::Girth>>,
    /// How far a person is bent by age, 0 until fifty, 1 at eighty: a stand of its own shows it.
    pub stoop: f32,
}

impl Figure {
    /// Whether all of it is in what is written of it: its clips and its hair are kept by themselves.
    pub fn whole_on_disk(&self) -> bool {
        self.clips.is_empty() && self.grooms.is_empty() && self.bald.is_none() && self.bare.iter().all(|b| b.whole_on_disk())
            && self.sways.iter().all(|s| s.wall.whole_on_disk() && match &s.kind { swing::Kind::Sheet { sheet, .. } => sheet.whole_on_disk(), _ => true })
    }
}

/// Marks a body's hands and feet on its mesh as what is looked at closest: more of the pictures goes to them, and less to
/// what a beast's long hair hides.
pub fn close(f: &Figure, m: &mut Mesh, coat: Option<&beast::coat::Hide>) {
    let near: Vec<bool> = f.joints.iter().map(|j| {
        let n = moved::plain(&j.name);
        ["hand", "foot", "ball"].iter().chain(&hand::DIGITS).any(|w| n.strip_prefix(w).is_some_and(|r| r.starts_with('_')))
    }).collect();
    if !near.contains(&true) || f.skin.len() != m.vertices() { return }
    let part = m.u32s("part").unwrap_or_default();
    let held: Vec<bool> = f.skin.iter().map(|w| w.iter().map(|(j, w)| if near[*j as usize] { *w } else { 0. }).sum::<f32>() > 0.5).collect();
    let on = (0..m.faces()).map(|t| {
        let v = m.face_verts(t);
        if part.get(t).is_some_and(|p| *p != 0) { return 0 }
        if v.iter().all(|v| held[*v as usize]) { return 1 }
        let Some(h) = coat else { return 0 };
        if v.iter().all(|v| h.long(m.positions[*v as usize]) > 0.045 * h.size) { 2 } else { u32::from(v.iter().all(|v| m.positions[*v as usize][2] < 0.52 * h.size)) * 3 }
    }).collect();
    m.set_layer(crate::tex::uv::CLOSE, relay_mesh::Domain::Face, relay_mesh::Data::U32(std::sync::Arc::new(on)));
}

/// In armour half of all there is lies under a plate: skin, mail, gloves, the insides of the plates themselves. Those are laid coarser, by
/// how little of them is open to the outside, and what is drawn on the steel has the pixels they leave.
pub fn seen(f: &Figure, m: &mut Mesh) {
    use rayon::prelude::*;
    use relay_mesh::math::{add, cross, mul, sub, unit};
    let Some(plate) = m.u32s("plate").filter(|p| p.iter().any(|p| *p > 0)) else { return };
    let tris: Vec<[relay_mesh::math::V3; 3]> = m.triangulate().tris().map(|t| t.map(|v| m.positions[v as usize])).collect();
    let tree = relay_mesh::bvh::Bvh::new(tris);
    // A face in a helmet is there still when its visor goes up.
    let head = f.joints.iter().position(|j| moved::plain(&j.name) == "head").map(|j| j as u16);
    let faced: Vec<bool> = if f.skin.len() == m.vertices() { f.skin.iter().map(|w| w.iter().any(|(j, w)| Some(*j) == head && *w > 0.5)).collect() } else { Vec::new() };
    // Evenly over half a ball, more of them straight out.
    let ways: Vec<[f32; 3]> = (0..24).map(|i| { let (r, a) = (((i as f32 + 0.5) / 24.).sqrt(), i as f32 * 2.399_963); [r * a.cos(), r * a.sin(), (1. - r * r).sqrt()] }).collect();
    // A finger's scale is looked at from as near as a breastplate, and has as much drawn on it.
    let (part, leaf) = (m.u32s("part").unwrap_or_default(), m.u32s(crate::tex::bake::LEAF).unwrap_or_default());
    let lame = |t: usize| (part.get(t).copied().unwrap_or(0), leaf.get(t).copied().unwrap_or(0));
    let mut large: std::collections::HashMap<(u32, u32), f32> = Default::default();
    (0..m.faces()).filter(|t| plate[*t] > 0).for_each(|t| *large.entry(lame(t)).or_default() += m.face_area(t));
    let on: Vec<f32> = (0..m.faces()).into_par_iter().map(|t| {
        let v = m.face_verts(t);
        let n = m.face_normal(t);
        let c = mul(v.iter().fold([0.; 3], |s, v| add(s, m.positions[*v as usize])), 1. / v.len() as f32);
        let e = unit(sub(m.positions[v[0] as usize], c));
        let b = cross(n, e);
        let from = add(c, mul(n, 0.0004));
        let open = ways.iter().filter(|w| tree.ray(from, add(add(mul(e, w[0]), mul(b, w[1])), mul(n, w[2])), 0.12).is_none()).count() as f32 / ways.len() as f32;
        let least = if plate[t] == 0 && v.iter().all(|v| faced.get(*v as usize).copied().unwrap_or(false)) { 0.6 } else { 0.3 };
        let x = (open / 0.4).min(1.);
        (least + (1. - least) * x * x * (3. - 2. * x)) * if plate[t] > 0 { (0.024 / large[&lame(t)].max(1e-5)).powf(0.25).clamp(1.2, 2.) } else { 1. }
    }).collect();
    m.set_layer(crate::tex::uv::SEEN, relay_mesh::Domain::Face, relay_mesh::Data::F32(std::sync::Arc::new(on)));
}

/// Every joint in the figure's own space.
pub fn globals(joints: &[Joint], pose: &[Trs]) -> Vec<Trs> {
    let mut out: Vec<Trs> = Vec::with_capacity(joints.len());
    for (j, p) in joints.iter().zip(pose) {
        out.push(match j.parent {
            Some(k) => out[k].then(p),
            None => *p,
        });
    }
    out
}

/// The pose that puts every joint where `g` says.
pub fn locals(joints: &[Joint], g: &[Trs]) -> Vec<Trs> {
    joints.iter().enumerate().map(|(i, j)| j.parent.map_or(g[i], |p| g[i].from(&g[p]))).collect()
}

/// `w` cut to the eight that weigh most, adding up to 1; on joint 0 when nothing holds it.
pub fn hang(w: Vec<(u16, f32)>) -> Hang {
    hang_on(w, HANGS)
}

/// The same with at most `most` bones: a body made here hangs on four, as every engine takes.
pub fn hang_on(mut w: Vec<(u16, f32)>, most: usize) -> Hang {
    w.retain(|(_, x)| *x > 0. && x.is_finite());
    w.sort_by(|a, b| b.1.total_cmp(&a.1).then(a.0.cmp(&b.0)));
    w.truncate(most.min(HANGS));
    let sum: f32 = w.iter().map(|(_, x)| x).sum();
    let mut out = [(0u16, 0f32); HANGS];
    if sum <= 0. {
        out[0].1 = 1.;
        return out;
    }
    for (o, (j, x)) in out.iter_mut().zip(w) {
        *o = (j, x / sum);
    }
    out
}

impl Figure {
    pub fn rest(&self) -> Vec<Trs> {
        self.joints.iter().map(|j| j.rest).collect()
    }

    /// How high its heels are: 0 barefoot and in what is flat, 1 in heels of about ten centimetres.
    pub fn heels(&self) -> f64 { (self.pitch as f64 / 35.).min(1.5) }

    pub fn joint(&self, name: &str) -> Option<usize> {
        self.joints.iter().position(|j| j.name == name)
    }

    pub fn clip(&self, name: &str) -> Option<&Clip> {
        self.clips.iter().find(|c| c.name == name)
    }

    /// Each joint's move of what hangs on it, from rest to `pose`.
    pub fn moves(&self, pose: &[Trs]) -> Vec<Xf> {
        let rest = globals(&self.joints, &self.rest());
        globals(&self.joints, pose).iter().zip(&rest).map(|(g, r)| g.xf().then_after(&math::invert(&r.xf()))).collect()
    }

    /// Where one point of the skin is in a pose: where an eye or a camera finds it then.
    pub fn there(&self, pose: &[Trs], v: usize) -> V3 {
        blend(&self.moves(pose), &self.skin[v]).point(self.mesh.positions[v])
    }

    /// Where the skin's points are in a pose, with the morphs at `amounts`.
    pub fn posed(&self, pose: &[Trs], amounts: &[f32]) -> Vec<V3> {
        let mut at = self.mesh.positions.to_vec();
        for (m, a) in self.morphs.iter().zip(amounts) {
            if a.abs() > 1e-6 {
                for (v, d) in &m.moves {
                    at[*v as usize] = relay_mesh::math::add(at[*v as usize], relay_mesh::math::mul(*d, *a));
                }
            }
        }
        let by = self.moves(pose);
        at.par_iter_mut().zip(&self.skin).for_each(|(p, h)| {
            let m = blend(&by, h);
            *p = m.point(*p);
        });
        at
    }

    /// How the faces round its points come to look another way as some of them move: which way each looked, and which way it does
    /// then. Without it a shape moves the points and the light falls on them as if they had stayed.
    pub fn leans(&self, moved: &std::collections::HashMap<u32, V3>) -> std::collections::HashMap<u32, [V3; 2]> {
        use relay_mesh::math::{add, cross, sub, unit};
        if moved.is_empty() { return Default::default() }
        let at = &self.mesh.positions;
        // The points of two pieces sewn together lie in one place, and look one way.
        let key = |v: u32| at[v as usize].map(f32::to_bits);
        let mut sum: std::collections::HashMap<[u32; 3], [V3; 2]> = Default::default();
        let go = |v: u32| moved.get(&v).map_or(at[v as usize], |d| add(at[v as usize], *d));
        let touched: std::collections::HashSet<[u32; 3]> = self.mesh.tris().filter(|t| t.iter().any(|v| moved.contains_key(v))).flatten().map(key).collect();
        for t in self.mesh.tris().filter(|t| t.iter().any(|v| touched.contains(&key(*v)))) {
            let of = |p: [V3; 3]| cross(sub(p[1], p[0]), sub(p[2], p[0]));
            let (was, is) = (of(t.map(|v| at[v as usize])), of(t.map(go)));
            for v in t { let e = sum.entry(key(v)).or_insert([[0.; 3]; 2]); *e = [add(e[0], was), add(e[1], is)] }
        }
        self.mesh.corner_verts.iter().filter_map(|v| { let k = key(*v); touched.contains(&k).then(|| (*v, sum[&k].map(unit))) }).filter(|(_, [a, b])| relay_mesh::math::dot(*a, *b) < 0.99999).collect()
    }

    /// The mesh standing in a pose, its normals turned with it.
    pub fn posed_mesh(&self, pose: &[Trs], amounts: &[f32]) -> Mesh {
        let mut m = self.mesh.clone();
        let by = self.moves(pose);
        if let Some(n) = self.mesh.v3s("normal") {
            let mut moved: std::collections::HashMap<u32, V3> = Default::default();
            for (m, a) in self.morphs.iter().zip(amounts).filter(|x| x.1.abs() > 1e-6) { for (v, d) in &m.moves { let e = moved.entry(*v).or_insert([0.; 3]); *e = relay_mesh::math::add(*e, relay_mesh::math::mul(*d, *a)) } }
            let leans = self.leans(&moved);
            let n: Vec<V3> = n.par_iter().zip(self.mesh.corner_verts.par_iter()).map(|(n, v)| {
                let n = &leans.get(v).map_or(*n, |l| math::leant(*l, *n));
                let m = blend(&by, &self.skin[*v as usize]).normal_matrix();
                relay_mesh::math::unit(std::array::from_fn(|r| (0..3).map(|c| m[r][c] * n[c] as f64).sum::<f64>() as f32))
            }).collect();
            m.set_layer("normal", relay_mesh::Domain::Corner, relay_mesh::Data::V3(std::sync::Arc::new(n)));
        }
        m.positions = std::sync::Arc::new(self.posed(pose, amounts));
        m
    }

    /// Where some of its points are in a pose, faces as at rest.
    pub fn points(&self, pose: &[Trs], some: &[u32]) -> Vec<V3> {
        let by = self.moves(pose);
        some.iter().map(|v| blend(&by, &self.skin[*v as usize]).point(self.mesh.positions[*v as usize])).collect()
    }

    /// Reads a `.glb` or an `.fbx` by what it starts with.
    pub fn read(bytes: &[u8], name: &str) -> Result<Figure, String> {
        if bytes.starts_with(b"glTF") { glb::read(bytes, name) } else { fbx::read(bytes, name) }
    }
}

pub(crate) fn blend(by: &[Xf], h: &Hang) -> Xf {
    if h[0].1 > 0.9999 {
        return by[h[0].0 as usize];
    }
    let mut o = [[0.; 4]; 3];
    for (j, w) in h.iter().take_while(|(_, w)| *w > 0.) {
        for (r, row) in o.iter_mut().enumerate() {
            for (c, x) in row.iter_mut().enumerate() {
                *x += by[*j as usize].0[r][c] * *w as f64;
            }
        }
    }
    Xf(o)
}

// ------------------------------------------------------------------ from a file

/// What both readers fill in, all in the figure's space; [`Raw::figure`] makes the figure of it.
#[derive(Default)]
pub(crate) struct Raw {
    pub nodes: Vec<RawNode>,
    pub meshes: Vec<RawMesh>,
    pub mats: Vec<String>,
    pub clips: Vec<RawClip>,
    pub look: Look,
    pub notes: Vec<String>,
}

pub(crate) struct RawNode {
    pub name: String,
    pub parent: Option<usize>,
    pub world: Xf,
    /// Where it was when a skin was made.
    pub bind: Option<Xf>,
    pub joint: bool,
}

#[derive(Default)]
pub(crate) struct RawMesh {
    /// What it hangs on when it has no skin.
    pub node: usize,
    pub at: Vec<V3>,
    pub skin: Option<Vec<Vec<(usize, f32)>>>,
    pub tris: Vec<[u32; 3]>,
    pub mat: Vec<u32>,
    /// One a corner of `tris`.
    pub normal: Vec<V3>,
    pub uv: Vec<[f32; 2]>,
    pub color: Vec<[u8; 4]>,
    pub morphs: Vec<Morph>,
}

pub(crate) struct RawClip {
    pub name: String,
    pub fps: f32,
    /// Every node in the figure's space, a frame.
    pub worlds: Vec<Vec<Xf>>,
    pub morphs: Vec<(String, Vec<f32>)>,
}

impl Raw {
    pub fn figure(mut self, name: &str) -> Result<Figure, String> {
        let n = self.nodes.len();
        let skinned = self.meshes.iter().any(|m| m.skin.is_some());
        // A thing with no skin moves by its nodes: each that holds a mesh or is moved is a bone.
        if !skinned && !self.nodes.iter().any(|x| x.joint) {
            for m in &self.meshes {
                self.nodes[m.node].joint = true;
            }
        }
        // What stands between two joints is one too, or the lower would lose its place.
        for i in 0..n {
            if self.nodes[i].joint {
                let mut up = self.nodes[i].parent;
                let mut path = Vec::new();
                while let Some(p) = up {
                    if self.nodes[p].joint {
                        path.iter().for_each(|&q: &usize| self.nodes[q].joint = true);
                        break;
                    }
                    path.push(p);
                    up = self.nodes[p].parent;
                }
            }
        }
        let depth = |mut i: usize| {
            let mut d = 0;
            while let Some(p) = self.nodes[i].parent {
                d += 1;
                i = p;
            }
            d
        };
        let mut order: Vec<usize> = (0..n).filter(|&i| self.nodes[i].joint).collect();
        order.sort_by_key(|&i| (depth(i), i));
        let mut roots = 0;
        let above = |i: usize| {
            let mut up = self.nodes[i].parent;
            while let Some(p) = up {
                if self.nodes[p].joint {
                    return Some(p);
                }
                up = self.nodes[p].parent;
            }
            None
        };
        let mut place = vec![usize::MAX; n];
        let mut joints: Vec<Joint> = Vec::with_capacity(order.len() + 1);
        let mut used = std::collections::HashSet::new();
        for (k, &i) in order.iter().enumerate() {
            place[i] = k;
            let mut name = self.nodes[i].name.clone();
            let mut n = 1;
            while !used.insert(name.clone()) {
                n += 1;
                name = format!("{}_{n}", self.nodes[i].name);
                self.notes.push(format!("two bones are named {}; one is now {name}", self.nodes[i].name));
            }
            let parent = above(i).map(|p| place[p]);
            roots += usize::from(parent.is_none());
            joints.push(Joint { name, parent, rest: Trs::HERE });
        }
        if joints.is_empty() {
            joints.push(Joint { name: "root".into(), parent: None, rest: Trs::HERE });
        }
        if roots > 1 {
            self.notes.push(format!("{roots} bones hang on nothing; a game wants one root"));
        }
        // How it stood when the skin was made. A bone no skin holds keeps its place on the one above.
        let still: Vec<Trs> = order.iter().map(|&i| Trs::of(&self.nodes[i].world)).collect();
        let mut stood: Vec<Trs> = Vec::with_capacity(order.len());
        for (k, &i) in order.iter().enumerate() {
            let g = match (&self.nodes[i].bind, joints[k].parent) {
                (Some(b), _) => Trs::of(b),
                (None, Some(p)) => stood[p].then(&still[k].from(&still[p])),
                (None, None) => still[k],
            };
            stood.push(g);
        }
        // Sizes that were only units (an armature at 0.01) go: a bone at rest is of size 1.
        let whole = |g: &Trs, base: &Trs| Trs { t: g.t, r: g.r, s: std::array::from_fn(|k| if base.s[k].abs() > 1e-9 { let s = g.s[k] / base.s[k]; if (s - 1.).abs() < 1e-3 { 1. } else { s } } else { 1. }) };
        let rest_g: Vec<Trs> = stood.iter().map(|g| whole(g, g)).collect();
        if !order.is_empty() {
            for (j, r) in locals(&joints, &rest_g).into_iter().enumerate() {
                joints[j].rest = r;
            }
        }
        let clips = self.clips.iter().map(|c| {
            let frames = c.worlds.par_iter().map(|w| {
                let g: Vec<Trs> = order.iter().zip(&stood).map(|(&i, s)| whole(&Trs::of(&w[i]), s)).collect();
                if g.is_empty() { vec![Trs::HERE] } else { locals(&joints, &g) }
            }).collect();
            Clip { name: c.name.clone(), fps: c.fps, looped: false, frames, morphs: Vec::new(), ..Clip::default() }
        }).collect::<Vec<_>>();
        // The meshes as one; points at one place with one set of weights are one point.
        let mut fig = Figure { name: name.to_string(), joints, mats: self.mats.clone(), clips, look: self.look.clone(), notes: std::mem::take(&mut self.notes), ..Figure::default() };
        let mut at: Vec<V3> = Vec::new();
        let (mut tris, mut mat, mut normal, mut uv, mut color) = (Vec::new(), Vec::new(), Vec::new(), Vec::new(), Vec::new());
        let any_color = self.meshes.iter().any(|m| !m.color.is_empty());
        let mut morphs: Vec<Morph> = Vec::new();
        if !skinned && self.clips.is_empty() && roots > 1 {
            // A still thing in pieces is one thing.
            fig.joints = vec![Joint { name: "root".into(), parent: None, rest: Trs::HERE }];
            fig.notes.clear();
            place.iter_mut().filter(|p| **p != usize::MAX).for_each(|p| *p = 0);
        }
        let holder = |mut i: usize| loop {
            if place[i] != usize::MAX {
                return place[i] as u16;
            }
            match self.nodes[i].parent {
                Some(p) => i = p,
                None => return 0,
            }
        };
        for m in &self.meshes {
            fig.loose += m.skin.iter().flatten().filter(|w| w.iter().all(|(_, w)| *w <= 0.)).count();
            let rigid = holder(m.node);
            let mut seen = std::collections::HashMap::new();
            // Points a morph pulls apart stay apart.
            let mut moved = vec![0u64; m.at.len()];
            for (k, f) in m.morphs.iter().enumerate() {
                for (v, d) in &f.moves {
                    for x in d {
                        moved[*v as usize] = (moved[*v as usize] ^ x.to_bits() as u64 ^ ((k as u64) << 32)).wrapping_mul(0x0100_0000_01b3);
                    }
                }
            }
            let of: Vec<u32> = m.at.iter().enumerate().map(|(v, p)| {
                let h = match &m.skin {
                    Some(s) => hang(s[v].iter().map(|(i, w)| (holder(*i), *w)).collect()),
                    None => hang(vec![(rigid, 1.)]),
                };
                let key = (p.map(f32::to_bits), h.map(|(j, w)| (j, w.to_bits())), moved[v]);
                *seen.entry(key).or_insert_with(|| {
                    at.push(*p);
                    fig.skin.push(h);
                    at.len() as u32 - 1
                })
            }).collect();
            for f in &m.morphs {
                let i = morphs.iter().position(|x| x.name == f.name).unwrap_or_else(|| {
                    morphs.push(Morph { name: f.name.clone(), moves: Vec::new() });
                    morphs.len() - 1
                });
                let mut moves: Vec<(u32, V3)> = f.moves.iter().map(|(v, d)| (of[*v as usize], *d)).collect();
                moves.sort_by_key(|(v, _)| *v);
                moves.dedup_by_key(|(v, _)| *v);
                morphs[i].moves.extend(moves);
            }
            for (t, tri) in m.tris.iter().enumerate() {
                let tri = tri.map(|v| of[v as usize]);
                if tri[0] == tri[1] || tri[1] == tri[2] || tri[0] == tri[2] {
                    continue;
                }
                tris.push(tri);
                mat.push(m.mat.get(t).copied().unwrap_or(0));
                for c in t * 3..t * 3 + 3 {
                    normal.push(m.normal.get(c).copied().unwrap_or([0.; 3]));
                    uv.push(m.uv.get(c).copied().unwrap_or([0.; 2]));
                    if any_color {
                        color.push(m.color.get(c).copied().unwrap_or([255; 4]));
                    }
                }
            }
        }
        for c in &mut fig.clips {
            let raw = self.clips.iter().find(|r| r.name == c.name).map(|r| &r.morphs);
            if let Some(raw) = raw.filter(|r| !r.is_empty()) {
                c.morphs = (0..c.frames.len()).map(|f| morphs.iter().map(|m| raw.iter().find(|(n, _)| *n == m.name).map_or(0., |(_, w)| w[f])).collect()).collect();
            }
        }
        use relay_mesh::{Data, Domain};
        use std::sync::Arc;
        fig.mesh = Mesh::from_triangles(at, &tris);
        fig.mesh.set_layer("mat", Domain::Face, Data::U32(Arc::new(mat)));
        fig.mesh.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
        if any_color {
            fig.mesh.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(color)));
        }
        if normal.contains(&[0.; 3]) {
            let smooth = smooth_normals(&fig.mesh);
            for (c, n) in normal.iter_mut().enumerate() {
                if *n == [0.; 3] {
                    *n = smooth[fig.mesh.corner_verts[c] as usize];
                }
            }
        }
        fig.mesh.set_layer("normal", Domain::Corner, Data::V3(Arc::new(normal)));
        fig.morphs = morphs;
        if fig.mats.is_empty() {
            fig.mats.push("Default".into());
        }
        Ok(fig)
    }
}

/// A point's normal from the faces round it, the larger counting more.
pub fn smooth_normals(m: &Mesh) -> Vec<V3> {
    let mut n = vec![[0f32; 3]; m.vertices()];
    for f in 0..m.faces() {
        let d = m.face_normal_raw(f);
        for &v in m.face_verts(f) {
            n[v as usize] = relay_mesh::math::add(n[v as usize], d);
        }
    }
    n.into_iter().map(relay_mesh::math::unit).collect()
}

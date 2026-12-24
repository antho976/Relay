//! A person, or something built like one, made whole in one call: a skeleton, a skin over an
//! anatomy with a face that opens its eyes and mouth, weights that suit each joint, and shapes
//! for its face. `build.rs` says what it may be told, `body.rs` and `head.rs` what it is made
//! of, `skin.rs` how that becomes triangles.

pub mod body;
pub mod build;
pub mod fat;
pub mod field;
pub mod figure;
pub mod foot;
pub mod hair;
pub mod hand;
pub mod hang;
pub mod head;
pub mod roll;
pub mod strand;
pub mod muscle;
pub mod skin;

use body::{Bones, Make};
use build::HumanRecipe;
use field::{Field, Part, Piece, Shape, What};
use head::Face;
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};
use skin::{Room, Skin};
use std::collections::HashMap;
use std::sync::{Arc, Mutex};

/// Something the recipe adds to the body, melted into its skin.
#[derive(Debug, Clone, serde::Serialize)]
pub struct More {
    pub bar: Option<[V3; 2]>,
    pub at: V3,
    pub r: V3,
    pub turn: [V3; 3],
    pub bone: String,
    pub melt: f32,
    pub mat: Option<String>,
    pub hollow: bool,
}

/// One body, as triangles in groups that are not joined to each other, the skin first.
#[derive(Debug, Clone, Default)]
pub struct Human {
    pub parts: Vec<Group>,
    pub names: Vec<String>,
}

#[derive(Debug, Clone, Default)]
pub struct Group {
    pub at: Vec<V3>,
    pub tris: Vec<[u32; 3]>,
    /// A material a triangle.
    pub mats: Vec<String>,
    /// Bones a point, each a place in the body's `names`.
    pub hang: Vec<Vec<(u16, f32)>>,
    /// For each ready shape asked for, how far each point moves.
    pub moves: Vec<(String, Vec<V3>)>,
    /// How each point faces, off the skin before it was made of few triangles.
    pub up: Vec<V3>,
}

/// The last few made: clothes ask for the same body again and again.
static KEPT: Mutex<Vec<(String, Arc<Human>)>> = Mutex::new(Vec::new());

pub fn human(h: &HumanRecipe, more: &[More]) -> Result<Arc<Human>, String> {
    let key = serde_json::to_string(&(h, more)).map_err(|e| e.to_string())?;
    if let Some((_, h)) = KEPT.lock().unwrap_or_else(|e| e.into_inner()).iter().find(|k| k.0 == key) {
        return Ok(h.clone());
    }
    let made = Arc::new(make(h, more)?);
    let mut kept = KEPT.lock().unwrap_or_else(|e| e.into_inner());
    kept.retain(|k| k.0 != key);
    kept.insert(0, (key, made.clone()));
    kept.truncate(6);
    Ok(made)
}

/// Where the parts of a face are, without making the body.
pub fn face(h: &HumanRecipe) -> Result<Face, String> {
    let bones = h.bones()?;
    Ok(head::pieces(h, &Bones(&bones), &mut Make { pieces: Vec::new(), part: Part::Head }))
}

/// How long an edge of the skin should be at a place, before it is made to suit a number of triangles.
struct Sizes {
    s: f32,
    /// The size away from all of them.
    most: f32,
    /// A middle, how far round it, and the size there; larger further off.
    spots: Vec<(V3, f32, f32)>,
    /// It has rolls of flesh, with creases between them.
    folds: bool,
}

impl Sizes {
    fn at(&self, f: &Field, p: V3) -> f32 {
        let q = [p[0].abs(), p[1], p[2]];
        let mut h = self.most * self.s;
        for (at, r, size) in &self.spots {
            h = h.min(size + 0.22 * (len(sub(q, *at)) - r).max(0.));
        }
        // Fingers and what the recipe added are thinner than their place says.
        let thin = f.from_part(q, |x| matches!(x, Part::Own(_)));
        let h = h.min(0.010 * self.s + 0.3 * thin.max(0.));
        if self.folds { h.min(0.0060 * self.s + 0.30 * f.crease(q)) } else { h }
    }
}

fn largest(s: &mut Skin, near: V3) {
    // The piece that has the point nearest `near`.
    let mut up: Vec<u32> = (0..s.at.len() as u32).collect();
    fn root(p: &mut [u32], mut x: u32) -> u32 {
        while p[x as usize] != x {
            p[x as usize] = p[p[x as usize] as usize];
            x = p[x as usize];
        }
        x
    }
    for t in &s.tris {
        for k in 1..3 {
            let (a, b) = (root(&mut up, t[0]), root(&mut up, t[k]));
            up[a.max(b) as usize] = a.min(b);
        }
    }
    let Some(v) = (0..s.at.len()).min_by(|a, b| len(sub(s.at[*a], near)).total_cmp(&len(sub(s.at[*b], near)))) else { return };
    let r = root(&mut up, v as u32);
    let own: Vec<bool> = s.tris.iter().map(|t| root(&mut up, t[0]) == r).collect();
    let mut k = 0;
    s.tris.retain(|_| { k += 1; own[k - 1] });
    s.compact();
}

fn make(h: &HumanRecipe, more: &[More]) -> Result<Human, String> {
    let bones = h.bones()?;
    let b = Bones(&bones);
    let s = body::scale(&b);
    let mut names: Vec<String> = bones.iter().map(|b| b.0.clone()).collect();
    let mut m = Make { pieces: body::pieces(h, &b), part: Part::Head };
    let face = head::pieces(h, &b, &mut m);
    m.pieces = fat::lay(h, &b, &face, m.pieces);
    let (headed, armed) = (h.has("head"), h.has("arms"));
    if !headed || !armed {
        m.pieces.retain(|p| !(!headed && p.part == Part::Head || !armed && matches!(p.part, Part::Arm | Part::Finger(_))));
        // What it ends in is smooth, whether something is put there or not.
        m.part = Part::Trunk;
        let end = |m: &mut Make, z: f32, wide: f32| m.put(Shape::Lump(crate::rig::grow::Form::Egg { at: [0., b.at("neck_01")[1], z + 0.5 * s], r: [wide * s, wide * s, 0.5 * s], turn: crate::rig::grow::rows([0.; 3]) }), What::Take(0.05 * s), false);
        if h.without.iter().any(|w| w == "trunk") { end(&mut m, b.at("pelvis")[2] + 0.07 * s, 0.6) } else if !headed { end(&mut m, b.at("neck_01")[2] + 0.015 * s, 0.13) }
    }
    // The legs stand apart however heavy they are.
    let thigh = b.at("thigh_l");
    m.part = Part::Leg;
    m.put(Shape::Lump(crate::rig::grow::Form::Egg { at: [0., thigh[1], thigh[2] - 0.40 * s], r: [0.006 * s, 0.25 * s, 0.31 * s], turn: crate::rig::grow::rows([0.; 3]) }), What::Take(0.012 * s), false);
    if h.weight > 1. || !h.fat.is_empty() {
        // Fat ones all the way down: a slit from the fork to the feet.
        let ring = |at: f32| field::Ring { at, r: [0.007 * s, 0.007 * s, 0.22 * s, 0.22 * s], off: [0.; 2], square: 2. };
        let fork = thigh[2] - 0.075 * s;
        m.put(Shape::Limb(Box::new(field::Limb::new([0., thigh[1], fork], [0., 0., -1.], [1., 0., 0.], &[ring(0.), ring(fork)], [0.004 * s; 2]))), What::Take(0.008 * s), false);
    }
    let mut stuff: Vec<(usize, String)> = Vec::new();
    for x in more {
        let bone = names.iter().position(|n| *n == x.bone).unwrap_or_else(|| { names.push(x.bone.clone()); names.len() - 1 });
        let form = match x.bar {
            Some([a, b]) => crate::rig::grow::Form::Bar { a, b, ra: x.r[0], rb: x.r[1] },
            None => crate::rig::grow::Form::Egg { at: x.at, r: x.r, turn: x.turn },
        };
        if let Some(mat) = &x.mat {
            stuff.push((m.pieces.len(), mat.clone()));
        }
        m.pieces.push(Piece::new(Shape::Lump(form), if x.hollow { What::Take(x.melt) } else { What::Join(x.melt) }, Part::Own(bone as u16)));
    }
    // Each has its mirror among them, itself when it is in the middle.
    let over = |p: V3| [-p[0], p[1], p[2]];
    let same = |a: V3, b: V3| len(sub(a, b)) < 1e-4;
    let even = more.iter().all(|x| more.iter().any(|y| y.r == x.r && match (x.bar, y.bar) { (Some(a), Some(b)) => same(over(a[0]), b[0]) && same(over(a[1]), b[1]), (None, None) => same(over(x.at), y.at), _ => false }));
    if !even {
        return Err("what is added to a human body has to be on both sides (both=True), or in the middle at x = 0: the skin is made of one half and its mirror. Add one-sided things as solids, f.add(...)".into());
    }
    let f = Field::new(m.pieces);
    // ---- each part of the left half in its own grid
    let cm = face.cm;
    let (wrist, elbow, ankle) = (b.at("hand_l"), b.at("lowerarm_l"), b.at("foot_l"));
    let long = unit(sub(wrist, elbow));
    let k = len(sub(b.at("middle_01_l"), wrist)) / 0.0855;
    let neck_z = b.at("neck_01")[2] + (b.at("head")[2] - b.at("neck_01")[2]) * 0.42;
    let hand_at = add(wrist, mul(long, -0.014 * k));
    let foot_z = ankle[2] + 0.012 * s;
    let (lo, hi) = f.bounds();
    let cell = if h.tris > 120_000 { 0.0043 } else { 0.0052 } * s;
    let std = [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]];
    let room = |lo: V3, hi: V3, cell: f32| Room { at: [-2. * cell, lo[1], lo[2]], axes: std, size: [hi[0] + 2. * cell, hi[1] - lo[1], hi[2] - lo[2]], cell };
    let (hlo, hhi) = f.round(|p| p == Part::Head || matches!(p, Part::Own(_)));
    let fat = h.weight > 1. || !h.fat.is_empty();
    let drop = if fat { 0.14 * s } else { 0. };
    let (hc, fc, nc) = (0.155 * cm, 0.0017 * k, 0.0019 * k.max(s * 0.7));
    let side = [0., -1., 0.];
    let side = unit(sub(side, mul(long, dot(side, long))));
    let ahead = relay_mesh::math::cross(long, side);
    let rooms = [
        room([0., lo[1], foot_z - 4. * cell], [hi[0], hi[1], if headed { (neck_z + 0.16 * s).min(hi[2]) } else { hi[2] + 2. * cell }], cell),
        room([0., if fat { lo[1] } else { hlo[1] - 2. * hc }, neck_z - 4. * hc - drop], [hhi[0].max(0.) + 3. * hc, hhi[1] + 2. * hc, hhi[2] + 3. * hc], hc),
        Room { at: add(hand_at, add(mul(long, -4. * fc), add(mul(side, -0.075 * k), mul(ahead, -0.05 * k)))), axes: [long, side, ahead], size: [0.25 * k, 0.17 * k, 0.12 * k], cell: fc },
        room([0., ankle[1] - 0.26 * s * h.feet as f32, -0.01 * s], [ankle[0] + 0.12 * s * h.feet as f32, ankle[1] + 0.16 * s * h.feet as f32, foot_z + 4. * nc], nc),
    ];
    use rayon::prelude::*;
    let there = [true, headed, armed, true];
    let mut skins: Vec<Skin> = rooms.par_iter().zip(there).map(|(r, t)| if t { Skin::of(&f, r) } else { Skin::default() }).collect();
    let arm = |p: V3| f.from_part(p, |x| matches!(x, Part::Arm | Part::Finger(_))) < f.from_part(p, |x| !matches!(x, Part::Arm | Part::Finger(_)));
    // It rises away from the neck, so that a neck's slope down to the shoulder is the body's however thick it is.
    let slope_from = 0.05 * s;
    let throat = b.at("neck_01")[1] - 0.045 * s;
    // And it falls in front of a fat one, under all its chins.
    let at_neck = |p: V3| p[2] - neck_z - 1.1 * (p[0].abs() - slope_from).max(0.) + if fat { (1.5 * (throat - p[1])).clamp(0., drop) } else { 0. };
    let at_hand = |p: V3| dot(sub(p, hand_at), long);
    let at_foot = |p: V3| foot_z - p[2];
    let (body_cut, others) = skins.split_at_mut(1);
    let body = &mut body_cut[0];
    let [top, hand, foot] = others else { return Err("a part of the body was not made".into()) };
    rayon::join(|| {
        body.keep(&|p| p[0], cell * 0.3);
        if headed { body.keep(&|p| -at_neck(p) - cell * 0.6, cell * 0.25) }
        body.keep(&|p| -at_foot(p) - cell * 0.5, cell * 0.25);
        // The plane at the wrist cuts the arm alone, not the leg it would pass.
        if armed { body.keep(&|p| if arm(p) { -at_hand(p) - cell * 0.5 } else { s }, cell * 0.25) }
        largest(body, b.at("pelvis"));
    }, || {
        [(top, 0), (hand, 1), (foot, 2)].into_par_iter().filter(|(_, i)| there[i + 1]).for_each(|(x, i)| match i {
            0 => {
                x.keep(&|p| p[0], hc * 0.3);
                x.keep(&|p| at_neck(p) - hc * 0.6, hc * 0.25);
                largest(x, face.nose);
            }
            1 => {
                x.keep(&|p| at_hand(p) - fc * 0.6, fc * 0.25);
                largest(x, b.at("middle_02_l"));
            }
            _ => {
                x.keep(&|p| p[0], nc * 0.3);
                x.keep(&|p| at_foot(p) - nc * 0.6, nc * 0.25);
                largest(x, b.at("ball_l"));
            }
        });
    });
    let mut skin = std::mem::take(body);
    let [top, hand, foot] = others else { return Err("a part of the body was not made".into()) };
    if headed { skin.sew(top, &at_neck, cell * 1.5).map_err(|e| format!("neck: {e}"))? }
    if armed { skin.sew(hand, &at_hand, cell * 1.5).map_err(|e| format!("wrist: {e}"))? }
    skin.sew(foot, &at_foot, cell * 1.5).map_err(|e| format!("ankle: {e}"))?;
    // ---- even triangles, as many as were asked for
    let e = face.eye;
    let mut spots = vec![
        (add(e, [0., -face.lid * 0.8, 0.]), face.lid * 1.0, 0.21 * cm),
        (face.mouth[1], 1.3 * cm, 0.19 * cm),
        (face.mouth[0], 0.8 * cm, 0.19 * cm),
        (add(face.nose, [0.5 * cm, 0.7 * cm, -0.3 * cm]), 1.3 * cm, 0.32 * cm),
        (face.p(3.0, -7.5, -3.), 6.0 * cm, 0.62 * cm),
        (face.p(0., 0.5, 2.), 12. * cm, 1.15 * cm),
        (add(wrist, mul(long, 0.045 * k)), 0.045 * k, 0.0066 * k),
        (wrist, 0.03 * k, 0.0085 * k),
        (add(b.at("ball_l"), [0., -0.01 * s, 0.]), 0.055 * s, 0.0085 * s),
        (ankle, 0.08 * s, 0.0115 * s),
        (elbow, 0.03 * s, 0.0125 * s),
        (b.at("calf_l"), 0.04 * s, 0.015 * s),
        (b.at("upperarm_l"), 0.05 * s, 0.017 * s),
    ];
    for t in [0., 0.35, 0.7, 1.] {
        spots.push((face.p(face.cm_of(face.ear)[0] + 0.9, 2.2, (-2.6 + 5.4 * t) * face.ear_size), 0.9 * cm * face.ear_size, 0.34 * cm));
    }
    for n in ["thumb", "index", "middle", "ring", "pinky"] {
        for i in 1..=3 {
            spots.push((b.at(&format!("{n}_0{i}_l")), 0.016 * k, 0.0048 * k));
        }
    }
    // The ends of digits are the roundest there is of a body, and between two toes the narrowest.
    for d in hand::digits(h, &b) { spots.push((add(d.at[3], mul(unit(sub(d.at[2], d.at[3])), 0.005 * k)), 0.006 * k, 0.0034 * k)) }
    let toes = foot::Frame::new(h, &b, s);
    for (i, t) in toes.toes().enumerate() {
        for p in &t[1..] { spots.push((*p, 0.013 * toes.k(), if i == 0 { 0.0052 } else { 0.0040 } * toes.k())) }
    }
    let ends: Vec<[V3; 4]> = toes.toes().collect();
    for w in ends.windows(2) {
        for j in 1..4 { spots.push((mul(add(w[0][j], w[1][j]), 0.5), 0.005 * toes.k(), 0.0030 * toes.k())) }
    }
    // A body of few triangles is one seen from afar: its fingers and toes do not take what its back needs.
    let far = (22_000. / h.tris as f32).sqrt().clamp(1., 1.3);
    let (wrist, ankle) = (b.at("hand_l"), b.at("foot_l"));
    for x in spots.iter_mut().filter(|x| x.0[2] < ankle[2] + 0.03 * s || h.has("arms") && x.0[0] > wrist[0] - 0.04 * s) { x.2 *= far }
    // One of very many is made to be baked: the muscles of its back are to be in it, and its fingers have enough.
    let fine = ((h.tris as f32 - 60_000.) / 140_000.).clamp(0., 1.);
    let sizes = Sizes { s, most: 0.021 - 0.0135 * fine, spots, folds: f.pieces.iter().any(|p| matches!(p.what, What::Hang)) };
    // Eyes, teeth and lashes have their own triangles, whatever the skin is asked for.
    let aside = 1500.;
    let want = (h.tris as f32 - aside).max(2500.) / 2.;
    let by = (skin.count(&|p| sizes.at(&f, p)) / want).sqrt();
    let size = |p: V3| sizes.at(&f, p) * by;
    skin.even(&f, &size, 9);
    // Head and body part along edges.
    if headed { skin.score(&|p| if p[0] < 0.13 * s { at_neck(p) } else { f32::NAN }, 0.35 * size([0., 0., neck_z])); }
    skin.unfold(&f, 0.0006 * s, &|a, b| headed && a[0] < 0.13 * s && b[0] < 0.13 * s && at_neck(a).abs() < 1e-4 && at_neck(b).abs() < 1e-4);
    skin.compact();
    // The sole lies on the floor.
    skin.at.iter_mut().for_each(|p| if p[2] < 0.0015 * s { p[2] = p[2].max(0.) });
    let marks = if headed { head::open(&mut skin, &face) } else { let n = skin.at.len(); head::Marks { lip: vec![0; n], lid: vec![None; n], inside: vec![None; n], wet: vec![false; skin.tris.len()] } };
    // ---- what it hangs on, how it faces, and what moves it
    let up: Vec<V3> = skin.at.par_iter().map(|p| unit(f.slope(*p, 0.0006 * s))).collect();
    let mut marks = marks;
    let rim: Vec<V3> = marks.lid.iter().flatten().copied().collect();
    let half = skin.tris.len();
    let wet = std::mem::take(&mut marks.wet);
    let twin = skin.mirror();
    let hang_at: Vec<V3> = skin.at.clone();
    let mut hang = hang::hang(&f, h, &b, &names, &hang_at);
    hang::even(&mut hang, &skin.tris, &names, &hang::HAND, 4);
    if f.pieces.iter().any(|p| p.part == Part::Flesh) { hang::even(&mut hang, &skin.tris, &names, &["upperarm_"], 14) }
    let head_bone = names.iter().position(|n| n == "head").unwrap_or(0) as u16;
    let n = marks.lip.len();
    let of = |v: usize| if v < n { v } else { twin[v] as usize };
    for (v, w) in hang.iter_mut().enumerate() {
        if marks.inside[of(v)].is_some() || marks.lid[of(v)].is_some() {
            *w = vec![(head_bone, 1.)];
        }
    }
    let is_wet = |t: usize| wet.get(t % half).copied().unwrap_or(false);
    let mut mats: Vec<String> = skin.tris.iter().enumerate().map(|(t, v)| {
        let p = mul(v.iter().fold([0.; 3], |s, v| add(s, skin.at[*v as usize])), 1. / 3.);
        if is_wet(t) { return "Mouth".to_string() }
        let own = stuff.iter().filter_map(|(i, mat)| match &f.pieces[*i].shape { Shape::Lump(x) => Some((x.far(p).abs(), mat)), _ => None }).min_by(|a, b| a.0.total_cmp(&b.0));
        if let Some((d, mat)) = own.filter(|(d, _)| *d < 0.004 * s) {
            if d < f.from_part(p, |x| !matches!(x, Part::Own(_))).abs() { return mat.clone() }
        }
        if headed && at_neck(p) > 0. { "Head".into() } else { "Skin".into() }
    }).collect();
    let moves = |at: &[V3], lip: &dyn Fn(usize) -> i8, inside: &dyn Fn(usize) -> Option<f32>, lid: &dyn Fn(usize) -> Option<V3>| -> Vec<(String, Vec<V3>)> {
        h.shapes.iter().map(|n| (n.clone(), at.iter().enumerate().map(|(v, p)| head::moved(&face, n, *p, lip(v), inside(v), lid(v))).collect())).collect()
    };
    let mirrored = |v: usize, p: V3| if v >= n { [-p[0], p[1], p[2]] } else { p };
    let on_head: Vec<V3> = skin.at.iter().map(|p| if p[2] > neck_z - 0.06 * s { *p } else { [0., 1e3, 0.] }).collect();
    let skin_moves = moves(&on_head, &|v| marks.lip[of(v)], &|v| marks.inside[of(v)], &|v| marks.lid[of(v)].map(|l| mirrored(v, l)));
    let up: Vec<V3> = (0..skin.at.len()).map(|v| { let u = up[of(v)]; if marks.lip[of(v)] != 0 || marks.inside[of(v)].is_some() || marks.lid[of(v)].is_some() { [0.; 3] } else { mirrored(v, u) } }).collect();
    mats.shrink_to_fit();
    let scalp = if h.hair.is_some() { let mut s = Skin { at: skin.at.clone(), tris: skin.tris.iter().zip(&mats).filter(|(_, m)| *m == "Head").map(|(t, _)| *t).collect() }; s.compact(); s } else { Skin::default() };
    let mut out = Human { parts: vec![Group { at: skin.at, tris: skin.tris, mats, hang, moves: skin_moves, up }], names: names.clone() };
    // ---- what is not skin
    let mut aside = |s: Skin, mat: &str, both: bool, down: Option<f32>, with: Option<Vec<V3>>| {
        let mut s = s;
        let n = s.at.len();
        let twin = if both { mirror_apart(&mut s) } else { s.mirror() };
        let of = |v: usize| if v < n { v } else { twin[v] as usize };
        let lid = |v: usize| with.as_ref().map(|w| { let l = w[of(v)]; if v >= n { [-l[0], l[1], l[2]] } else { l } });
        let moves = moves(&s.at, &|_| 0, &|_| down, &lid);
        
        out.parts.push(Group { mats: vec![mat.into(); s.tris.len()], hang: vec![vec![(head_bone, 1.)]; s.at.len()], moves: moves.into_iter().map(|(n, m)| { let l = m.len(); // Eyes stay; teeth and tongue go with the jaw alone.
            let still = mat == "Eye" || down.is_some() && n != "jaw_open";
            (n, if still { vec![[0.; 3]; l] } else { m }) }).collect(), up: vec![[0.; 3]; s.at.len()], at: s.at, tris: s.tris });
    };
    if !headed { return Ok(kept(out, h)) }
    aside(head::eye(&face), "Eye", true, None, None);
    let (upper, lower, tongue) = head::teeth(&face);
    aside(upper, "Teeth", false, Some(0.), None);
    aside(lower, "Teeth", false, Some(1.), None);
    aside(tongue, "Mouth", false, Some(0.85), None);
    let (brow, lash, with) = head::brow_and_lash(&face, &f, h.masc as f32, &rim);
    if h.brows {
        if !h.bare_brow { aside(brow, "Hair", true, None, None) }
        if !h.bare_lid { aside(lash, "Hair", true, None, Some(with)) }
    }
    if let Some(x) = &h.hair {
        let on = ["head", "neck_02", "neck_01", "spine_05"];
        let (at, ids) = (on.map(|n| b.at(n)), on.map(|n| names.iter().position(|x| x == n).unwrap_or(0) as u16));
        // Each lock a group of its own: its grain is then painted along it.
        for (s, face_too) in hair::hair(x, &face, &f, &scalp) {
            let own = if face_too { moves(&s.at, &|_| 0, &|_| None, &|_| None) } else { h.shapes.iter().map(|n| (n.clone(), vec![[0.; 3]; s.at.len()])).collect() };
            let hang = s.at.iter().map(|p| hair::hang(*p, at).iter().zip(ids).filter(|w| *w.0 > 0.).map(|(w, b)| (b, *w)).collect()).collect();
            out.parts.push(Group { mats: vec![x.mat.clone(); s.tris.len()], hang, moves: own, up: vec![[0.; 3]; s.at.len()], at: s.at, tris: s.tris });
        }
    }
    Ok(kept(out, h))
}

/// A body whose skin hangs on the bones it has: what a bone it is made without held, the next one toward its middle holds.
fn kept(mut out: Human, h: &HumanRecipe) -> Human {
    if h.without.is_empty() { return out }
    let Ok(bones) = h.bones() else { return out };
    let to: Vec<u16> = (0..out.names.len()).map(|mut i| {
        while let Some((name, Some(up), _)) = bones.get(i).filter(|b| !h.keeps(&b.0)).map(|b| (&b.0, b.1.as_ref(), b.2)) {
            let Some(k) = out.names.iter().position(|n| n == up).filter(|k| *k != i && name != up) else { break };
            i = k;
        }
        i as u16
    }).collect();
    for hang in out.parts.iter_mut().flat_map(|g| &mut g.hang) {
        let mut own: Vec<(u16, f32)> = Vec::with_capacity(hang.len());
        for (b, w) in hang.iter() { let b = to[*b as usize]; match own.iter_mut().find(|x| x.0 == b) { Some(x) => x.1 += w, None => own.push((b, *w)) } }
        *hang = own;
    }
    // Names it has no bone for are of none of its points; the first stands in for them.
    let first = out.names[0].clone();
    out.names.iter_mut().for_each(|n| if !h.keeps(n) { *n = first.clone() });
    out
}

/// The mirror of a thing that is on one side alone.
fn mirror_apart(s: &mut Skin) -> Vec<u32> {
    let n = s.at.len() as u32;
    let more: Vec<V3> = s.at.iter().map(|p| [-p[0], p[1], p[2]]).collect();
    s.at.extend(more);
    let tris: Vec<[u32; 3]> = s.tris.iter().map(|t| [t[0] + n, t[2] + n, t[1] + n]).collect();
    s.tris.extend(tris);
    (0..2 * n).map(|v| if v < n { v + n } else { v - n }).collect()
}

/// Where each point of `at` was in a group, by its very place: what a weld or a cut left where it was.
pub fn found(parts: &[Group]) -> HashMap<[u32; 3], (u32, u32)> {
    let mut out = HashMap::new();
    for (k, g) in parts.iter().enumerate() {
        for (v, p) in g.at.iter().enumerate() {
            out.entry(p.map(f32::to_bits)).or_insert((k as u32, v as u32));
        }
    }
    out
}

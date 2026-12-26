//! A person, or something built like one, made whole in one call: a skeleton, a skin over an
//! anatomy with a face that opens its eyes and mouth, weights that suit each joint, and shapes
//! for its face. `build.rs` says what it may be told, `body.rs` and `head.rs` what it is made
//! of, `skin.rs` how that becomes triangles.

pub mod bend;
pub mod body;
pub mod brute;
pub mod build;
pub mod bust;
pub mod cage;
pub mod cast;
pub mod chins;
pub mod fat;
pub mod field;
pub mod figure;
pub mod foot;
pub mod growth;
pub mod hair;
pub mod hand;
pub mod hang;
pub mod head;
pub mod lump;
pub mod mould;
pub mod roll;
pub mod scan;
pub mod sinew;
pub mod strand;
pub mod muscle;
pub mod skin;
pub mod stand;
pub mod uneven;
pub mod unfold;
pub mod words;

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
#[derive(Debug, Clone, Default, serde::Serialize, serde::Deserialize)]
pub struct Human {
    pub parts: Vec<Group>,
    pub names: Vec<String>,
}

#[derive(Debug, Clone, Default, serde::Serialize, serde::Deserialize)]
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
    /// On a head made from the cage, what each point is on the usual one, as [`crate::tex::visage::MARKS`] has them; empty for the rest.
    pub still: Vec<[f32; 6]>,
}

/// The last few made: clothes ask for the same body again and again.
static KEPT: Mutex<Vec<(String, Arc<Human>)>> = Mutex::new(Vec::new());

/// What a neck that does not close says: what hangs over it is what the recipe can change.
fn neck_fault(h: &HumanRecipe, e: String) -> String {
    let over: Vec<&fat::Fat> = h.fat.iter().filter(|f| matches!(f.at.as_str(), "chins" | "jowls" | "neck" | "cheeks" | "all")).collect();
    match over.last() {
        Some(f) => format!("neck: {e}: what fat() at line {} hangs there runs over where head and body join: leave out {}", f.span.line, over.iter().map(|f| format!("{:?}", f.at)).collect::<Vec<_>>().join(" and ")),
        None => format!("neck: {e}: this body's neck=, head=, shoulders= or weight= is too far from its kind's usual"),
    }
}

pub fn human(h: &HumanRecipe, more: &[More]) -> Result<Arc<Human>, String> {
    kept(serde_json::to_string(&(h, more)).map_err(|e| e.to_string())?, || make(h, more))
}

/// The body made for `key` before, or now.
pub fn kept(key: String, make: impl FnOnce() -> Result<Human, String>) -> Result<Arc<Human>, String> {
    if let Some((_, h)) = KEPT.lock().unwrap_or_else(|e| e.into_inner()).iter().find(|k| k.0 == key) {
        return Ok(h.clone());
    }
    // On the disk too: every call with no daemon makes the body its clothes are cut on, and then the one that wears them.
    let disk = crate::tex::shelf::disk().map(|d| (d, *blake3::Hasher::new().update(crate::cache::ENGINE_VERSION.as_bytes()).update(key.as_bytes()).finalize().as_bytes()));
    let made = match disk.as_ref().and_then(|(d, k)| crate::shelf::thing::<Human>(d, "human", k)) {
        Some(h) => Arc::new(h),
        None => {
            let from = std::time::Instant::now();
            let h = Arc::new(make()?);
            if let Some((d, k)) = disk.filter(|_| crate::shelf::long(from)) { let h = h.clone(); crate::shelf::later(move || crate::shelf::put_thing(&d, "human", &k, &*h)) }
            h
        }
    };
    let mut kept = KEPT.lock().unwrap_or_else(|e| e.into_inner());
    kept.retain(|k| k.0 != key);
    kept.insert(0, (key, made.clone()));
    kept.truncate(6);
    Ok(made)
}

/// Where the parts of a face are, without making the body.
pub fn face(h: &HumanRecipe) -> Result<Face, String> {
    let bones = h.bones()?;
    if cast::caged(h) { return Ok(cast::face(h, &Bones(&bones))) }
    Ok(head::pieces(h, &Bones(&bones), &mut Make { pieces: Vec::new(), part: Part::Head }))
}

/// How long an edge of the skin should be at a place, before it is made to suit a number of triangles.
struct Sizes {
    s: f32,
    /// The size away from all of them.
    most: f32,
    /// A middle, how far round it, and the size there; larger further off.
    spots: Vec<(V3, f32, f32)>,
    /// How round it is at each place, in a body with the triangles to be round.
    bend: Option<bend::Bend>,
    /// It has rolls of flesh, with creases between them.
    folds: bool,
    /// How far apart the points of the head's rim are, which the skin's next to it begin with.
    rim: f32,
}

impl Sizes {
    /// `off`: how far from the head's rim.
    fn at(&self, f: &Field, p: V3, off: f32) -> f32 {
        let q = [p[0].abs(), p[1], p[2]];
        let mut h = self.most * self.s;
        for (at, r, size) in &self.spots {
            h = h.min(size + 0.22 * (len(sub(q, *at)) - r).max(0.));
        }
        // Fingers and what the recipe added are thinner than their place says.
        let thin = f.from_part(q, |x| matches!(x, Part::Own(_)));
        let h = h.min(0.010 * self.s + 0.3 * thin.max(0.));
        // What turns fast has short edges, or its outline has corners; not so short that a crease takes what a finger needs.
        let h = match &self.bend { Some(b) => h.min(b.long(q).max(0.0013 * self.s)), None => h };
        let h = if self.rim > 0. { h.min(1.2 * self.rim + 0.4 * off) } else { h };
        if self.folds { h.min(0.0060 * self.s + 0.30 * f.crease(q)) } else { h }
    }
}

/// Only the piece that has the point nearest `near`.
pub fn largest(s: &mut Skin, near: V3) {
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

/// Whether each thing added to a body has its mirror among them, or is its own in the middle.
pub fn twinned(more: &[More], whose: &str) -> Result<(), String> {
    let over = |p: V3| [-p[0], p[1], p[2]];
    let same = |a: V3, b: V3| len(sub(a, b)) < 1e-4;
    let even = more.iter().all(|x| more.iter().any(|y| y.r == x.r && match (x.bar, y.bar) { (Some(a), Some(b)) => same(over(a[0]), b[0]) && same(over(a[1]), b[1]), (None, None) => same(over(x.at), y.at), _ => false }));
    if !even {
        return Err(format!("what is added to {whose} body has to be on both sides (both=True), or in the middle at x = 0: the skin is made of one half and its mirror. Add one-sided things as solids, f.add(...)"));
    }
    Ok(())
}

/// About how many triangles the brow and the lashes of a head made of the field have on one side.
const FIELD_BROWS: usize = 150;

/// How far a place is over a cut.
type Cut<'a> = dyn Fn(V3) -> f32 + Sync + 'a;

/// What of a body's triangles is whose: of all the head's, and of the rest the hands' and the feet's.
struct Shares {
    head: f32,
    hand: f32,
    foot: f32,
}

impl Shares {
    fn of(tris: u32, folds: bool) -> Shares {
        // By how large the parts of a usual body are where each has triangles as large as its place asks for.
        const AT: [(f32, [f32; 3]); 10] = [(4e3, [0.443, 0.266, 0.218]), (6e3, [0.40, 0.266, 0.218]), (8e3, [0.417, 0.266, 0.218]), (12e3, [0.47, 0.266, 0.217]), (16e3, [0.474, 0.292, 0.235]), (25e3, [0.476, 0.332, 0.261]), (40e3, [0.36, 0.33, 0.244]), (60e3, [0.335, 0.33, 0.244]), (120e3, [0.30, 0.310, 0.170]), (160e3, [0.30, 0.290, 0.160])];
        let x = (tris as f32).clamp(AT[0].0, AT[AT.len() - 1].0);
        let i = (1..AT.len() - 1).find(|i| x < AT[*i].0).unwrap_or(AT.len() - 1);
        let (a, b) = (AT[i - 1], AT[i]);
        let t = (x / a.0).ln() / (b.0 / a.0).ln();
        let [head, hand, foot] = std::array::from_fn(|k| a.1[k] + (b.1[k] - a.1[k]) * t);
        // Rolls of flesh with creases between them take more than a smooth trunk.
        let k = if folds { 0.62 } else { 1. };
        Shares { head, hand: hand * k, foot: foot * k }
    }
}

/// More triangles than this, and a body is made to be looked at from near: they go where its skin turns.
pub const ROUND: u32 = 50_000;

/// How much a figure of so many triangles spends on what is small: 0 in the smallest, 1 where they are plenty.
fn plenty(tris: u32) -> f32 { ((tris as f32 - 5e3) / 9e3).clamp(0., 1.) }

/// Triangles for the strips its brows are in a game, and as many for its lashes.
pub fn fringe(tris: u32) -> u32 { 130 + (470. * plenty(tris) + 430. * ((tris as f32 - 14e3) / 2e4).clamp(0., 1.)) as u32 }

fn make(h: &HumanRecipe, more: &[More]) -> Result<Human, String> {
    let bones = h.bones()?;
    let b = Bones(&bones);
    let s = body::scale(&b);
    let mut names: Vec<String> = bones.iter().map(|b| b.0.clone()).collect();
    let mut m = Make { pieces: body::pieces(h, &b), part: Part::Head };
    let (headed, armed) = (h.has("head"), h.has("arms"));
    let fat = h.weight > 1. || !h.fat.is_empty();
    // A head from the cage takes the neck's upper half with it: its rim runs round it nearly level, clear of the shoulders.
    let caged = headed && cast::caged(h);
    let (neck, skull, neck_y) = (b.at("neck_01"), b.at("head"), b.at("neck_02")[1]);
    let (slope_from, throat) = (0.05 * s, neck[1] - 0.045 * s);
    let brute = brute::plane(h, &b, neck_y);
    let lean = brute.map_or(0.2, |p| p[0]);
    // One made of the field is cut lower. That cut rises away from the neck, so that a neck's slope down to the shoulder is the body's however thick it is.
    // And it falls in front of a fat one, under all its chins.
    let cut = |z: f32, low: bool, drop: f32| move |p: V3| p[2] - z - if low { 1.1 * (p[0].abs() - slope_from).max(0.) } else { lean * (p[1] - neck_y) + if brute.is_some() { 1.1 * (p[0].abs() - 0.15 * s).max(0.) } else { 0. } } + if drop > 0. { (1.5 * (throat - p[1])).clamp(0., drop) } else { 0. };
    let up_neck = |t: f32| neck[2] + (skull[2] - neck[2]) * t;
    let parting = |pieces: &[Piece]| if let Some([_, z]) = brute { z } else { up_neck(if caged { cast::parting(&b, &Field::new(pieces.to_vec()), cast::place(h, &b).1) } else { 0.42 }) };
    let drop = if fat { 0.14 * s } else { 0. };
    let mut at_neck = cut(parting(&m.pieces), !caged, if caged { 0. } else { drop });
    let mut cast = caged.then(|| cast::cast(h, &b, &Field::new(m.pieces.clone()), &at_neck, &Default::default()));
    let face = if caged { cast::face(h, &b) } else { head::pieces(h, &b, &mut m) };
    let shown = |c: &cast::Cast| Piece::new(c.shape(), What::Join(0.001 * s), Part::Head);
    if fat {
        // Flesh is laid over the head there is; then the head goes on the neck that then is, with its own chins.
        m.pieces.extend(cast.as_ref().map(shown));
        m.pieces = fat::lay(h, &b, &face, m.pieces);
        if caged {
            m.pieces.retain(|p| !matches!(p.shape, Shape::Cast(_)));
            // Low, so that there is a neck for its chins and rolls, and up at the sides, clear of its shoulders.
            // One whose head hangs before its shoulders keeps the slanting parting it has.
            if brute.is_none() { at_neck = cut(up_neck(0.42), true, 0.) }
            cast = Some(cast::cast(h, &b, &Field::new(m.pieces.clone()), &at_neck, &fat::heavy(h)));
        }
    }
    m.pieces.extend(cast.as_ref().map(shown));
    let at_neck = at_neck;
    let neck_z = -at_neck([0., neck_y, 0.]);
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
    m.put(Shape::Lump(crate::rig::grow::Form::Egg { at: [0., thigh[1], thigh[2] - 0.40 * s], r: [if brute.is_some() { 0.016 } else { 0.006 } * s, 0.25 * s, 0.31 * s], turn: crate::rig::grow::rows([0.; 3]) }), What::Take(0.012 * s), false);
    if h.weight > 1. || !h.fat.is_empty() {
        // Fat ones all the way down: a slit from the fork to the feet.
        let ring = |at: f32| field::Ring { at, r: [if brute.is_some() { 0.015 } else { 0.007 } * s, if brute.is_some() { 0.015 } else { 0.007 } * s, 0.22 * s, 0.22 * s], off: [0.; 2], square: 2. };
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
    twinned(more, "a human")?;
    let f = Field::new(m.pieces);
    if let Some(c) = cast.as_mut().filter(|_| !more.is_empty()) { c.sink(&f) }
    let cast = cast;
    // The body's skin is made without the head on it, whose cut end would stand out all round the neck.
    let bare = cast.as_ref().map(|_| Field::new(f.pieces.iter().filter(|p| !matches!(p.shape, Shape::Cast(_))).cloned().collect()));
    let bare = bare.as_ref().unwrap_or(&f);
    // ---- each part of the left half in its own grid
    let cm = face.cm;
    let (wrist, elbow, ankle) = (b.at("hand_l"), b.at("lowerarm_l"), b.at("foot_l"));
    let long = unit(sub(wrist, elbow));
    let k = len(sub(b.at("middle_01_l"), wrist)) / 0.0855;
    let hand_at = add(wrist, mul(long, -0.014 * k));
    let foot_z = ankle[2] + 0.012 * s;
    let (lo, hi) = bare.bounds();
    let cell = if h.tris > 120_000 { 0.0043 } else { 0.0052 } * s;
    let std = [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]];
    let room = |lo: V3, hi: V3, cell: f32| Room { at: [-2. * cell, lo[1], lo[2]], axes: std, size: [hi[0] + 2. * cell, hi[1] - lo[1], hi[2] - lo[2]], cell };
    let (hlo, hhi) = f.round(|p| p == Part::Head || matches!(p, Part::Own(_)));
    let (hc, fc, nc) = (0.155 * cm, 0.0017 * k, 0.0019 * k.max(s * 0.7));
    let side = [0., -1., 0.];
    let side = unit(sub(side, mul(long, dot(side, long))));
    let ahead = relay_mesh::math::cross(long, side);
    // As far under the floor as the feet go: great ones melt deeper than a person's. By whole cells, so that his are as they were.
    let under = -0.01 * s - ((-0.01 * s - lo[2]) / nc + 3.).ceil().clamp(0., 60.) * nc;
    let rooms = [
        room([0., lo[1], foot_z - 4. * cell], [hi[0], hi[1], if headed { (neck_z + if brute.is_some() { 0.30 } else { 0.16 } * s).min(hi[2]) } else { hi[2] + 2. * cell }], cell),
        room([0., if fat { lo[1] } else { hlo[1] - 2. * hc }, neck_z - 4. * hc - drop], [hhi[0].max(0.) + 3. * hc, hhi[1] + 2. * hc, hhi[2] + 3. * hc], hc),
        Room { at: add(hand_at, add(mul(long, -4. * fc), add(mul(side, -0.075 * k), mul(ahead, -0.05 * k)))), axes: [long, side, ahead], size: [0.25 * k, 0.17 * k, 0.12 * k], cell: fc },
        room([0., ankle[1] - 0.26 * s * h.feet as f32, under], [ankle[0] + 0.12 * s * h.feet as f32, ankle[1] + 0.16 * s * h.feet as f32, foot_z + 4. * nc], nc),
    ];
    use rayon::prelude::*;
    let there = [true, headed && !caged, armed, true];
    let mut skins: Vec<Skin> = rooms.par_iter().zip(there).map(|(r, t)| if t { Skin::of(bare, r) } else { Skin::default() }).collect();
    let arm = |p: V3| f.from_part(p, |x| matches!(x, Part::Arm | Part::Finger(_))) < f.from_part(p, |x| !matches!(x, Part::Arm | Part::Finger(_) | Part::Whole));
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
    let [field_top, hand, foot] = others else { return Err("a part of the body was not made".into()) };
    // Its rim is looked for about the wrist alone: under a long arm the same plane goes on through the ankle's.
    let at_wrist = |p: V3| if armed && len(sub(p, wrist)) < 0.16 * k.max(s) { at_hand(p) } else { -1. };
    // ---- even triangles, as many as were asked for
    let e = face.eye;
    let mut spots = if caged { Vec::new() } else { vec![
        (add(e, [0., -face.lid * 0.8, 0.]), face.lid * 1.0, 0.21 * cm),
        (face.mouth[1], 1.3 * cm, 0.19 * cm),
        (face.mouth[0], 0.8 * cm, 0.19 * cm),
        (add(face.nose, [0.5 * cm, 0.7 * cm, -0.3 * cm]), 1.3 * cm, 0.32 * cm),
        (face.p(3.0, -7.5, -3.), 6.0 * cm, 0.62 * cm),
        (face.p(0., 0.5, 2.), 12. * cm, 1.15 * cm),
    ] };
    spots.extend([
        (add(wrist, mul(long, 0.045 * k)), 0.045 * k, 0.0066 * k),
        (wrist, 0.03 * k, 0.0085 * k),
        (add(b.at("ball_l"), [0., -0.01 * s, 0.]), 0.055 * s, 0.0085 * s),
        (ankle, 0.08 * s, 0.0115 * s),
        // An elbow bends as far as a knee and is half as thick: its outline has corners unless its loops are close.
        if h.tris > 25_000 { (elbow, 0.045 * s, 0.0088 * s) } else { (elbow, 0.03 * s, 0.0125 * s) },
        (b.at("calf_l"), 0.04 * s, 0.015 * s),
        (b.at("upperarm_l"), 0.05 * s, 0.017 * s),
    ]);
    if !caged { for t in [0., 0.35, 0.7, 1.] {
        spots.push((face.p(face.cm_of(face.ear)[0] + 0.9, 2.2, (-2.6 + 5.4 * t) * face.ear_size), 0.9 * cm * face.ear_size, 0.34 * cm));
    } }
    for n in ["thumb", "index", "middle", "ring", "pinky"] {
        for i in 1..=3 {
            spots.push((b.at(&format!("{n}_0{i}_l")), 0.016 * k, 0.0048 * k));
        }
    }
    // The ends of digits are the roundest there is of a body, and between two toes the narrowest.
    for d in hand::digits(h, &b) { spots.push((add(d.at[3], mul(unit(sub(d.at[2], d.at[3])), 0.005 * k)), 0.006 * k, if h.tris > 25_000 { 0.0028 } else { 0.0034 } * k)) }
    let toes = foot::Frame::new(h, &b, s);
    for (i, t) in toes.toes().enumerate() {
        for p in &t[1..] { spots.push((*p, 0.013 * toes.k(), if i == 0 { if h.tris > 60_000 { 0.0044 } else { 0.0052 } } else { 0.0040 } * toes.k())) }
    }
    // The two sides of the ball, which are its outline from above; and in a body made to be baked, the cords on its back.
    for (p, r, size, fine) in [([-0.040, -0.094, 0.018], 0.014, 0.0068, false), ([0.042, -0.068, 0.014], 0.012, 0.0068, false), ([0.001, 0.074, 0.026], 0.018, 0.0105, false), ([0.002, -0.052, 0.045], 0.045, 0.0055, true), ([0.001, 0.080, 0.028], 0.022, 0.0075, true)] {
        if !fine || h.tris > 60_000 { spots.push((toes.at(p), r * toes.k(), size * toes.k())) }
    }
    let ends: Vec<[V3; 4]> = toes.toes().collect();
    for w in ends.windows(2) {
        for j in 1..4 { spots.push((mul(add(w[0][j], w[1][j]), 0.5), 0.005 * toes.k(), 0.0030 * toes.k())) }
    }
    if h.tris > ROUND && h.has("arms") {
        // The cords and hollows of a hand's back, and the fold round each nail.
        for (x, y) in [(0.030, 0.), (0.052, 0.004), (0.070, 0.006)] { spots.push((hand::Frame::new(&b).at([x, y, 0.012]), 0.020 * k, 0.0027 * k)) }
        if body::moulded(h) { for n in hand::nails(h, &b) { spots.push((add(n.at, mul(n.up, 0.005 * k)), 1.15 * n.wide, 0.0011 * k)) } }
    }
    // A body of few triangles is one seen from afar: its fingers and toes do not take what its back needs.
    let far = (22_000. / h.tris as f32).sqrt().clamp(1., 1.3);
    for x in spots.iter_mut().filter(|x| x.0[2] < ankle[2] + 0.03 * s || h.has("arms") && x.0[0] > wrist[0] - 0.04 * s) { x.2 *= far }
    // One of very many is made to be baked: the muscles of its back are to be in it, and its fingers have enough.
    let baked = ((h.tris as f32 - 60_000.) / 140_000.).clamp(0., 1.);
    let mut sizes = Sizes { s, most: 0.021 - 0.0135 * baked, spots, bend: None, folds: f.pieces.iter().any(|p| matches!(p.what, What::Hang)), rim: 0. };
    if h.tris > ROUND && body::moulded(h) { sizes.bend = Some(bend::Bend::of(bare, &[&skin, &*hand, &*foot], s)) }
    // Eyes, teeth and lashes have their own triangles, fewer in a small figure, and the skin has what they leave.
    let fine = plenty(h.tris);
    let maw = brute.is_some();
    let scanned = caged && scan::scanned(h);
    let eye = head::eye(&face, fine);
    // A great mouth has teeth of its own.
    let people = scanned && !maw;
    let ((upper, lower, tongue), own_gum) = if people {
        let [a, b, c, d] = cast::mouth(h, &b, h.tris);
        ((a, b, d), c)
    } else { (head::teeth(&face, fine, maw), Skin::default()) };
    let gums = if people { [own_gum, Skin::default()] } else if maw { let (a, b) = head::gums(&face, fine); [a, b] } else { Default::default() };
    let grown = cast.as_ref().map(|c| {
        let [up, low] = c.lids();
        (growth::caruncle(c.corner(), face.eye, cm, fine), growth::lashes(&up, &low, face.eye, cm, h.masc as f32, h.seed + 5, fine))
    });
    let aside = if !headed { 0 } else {
        // Brows and lashes that are strips lie on it later, and are paid for here: one of the two on each half.
        let strips = [h.bare_brow, h.bare_lid].into_iter().filter(|x| *x && h.brows).count() * fringe(h.tris) as usize / 2;
        let lashed = h.brows && !h.bare_lid;
        [&eye, &upper, &lower, &tongue, &gums[0], &gums[1]].iter().map(|s| s.tris.len()).sum::<usize>() + strips + grown.as_ref().map_or(if lashed { FIELD_BROWS } else { 0 }, |(c, l)| c.tris.len() + if lashed { l.0.tris.len() } else { 0 })
    };
    let share = Shares::of(h.tris, h.weight > 1. || h.fat.iter().any(|f| !matches!(f.at.as_str(), "chins" | "jowls" | "cheeks")));
    let half = h.tris as f32 / 2.;
    // A head made of the cage has its triangles before the body has, and of what is the head's alone.
    let top = cast.as_ref().map(|c| cast::Top::of(c, (half * share.head - aside as f32).max(480.) as usize));
    // Each part of the body is made even by itself, out of triangles of its own: what one of them is changes nothing of the
    // others. What lies along its cuts is left as fine as it was cut, for the next step.
    let along: [&Cut; 3] = [&at_neck, &at_wrist, &at_foot];
    let wide = [0.045 * s, 0.024 * k, 0.030 * s];
    let is = [true, there[2], true, there[1]];
    let full = there[2] && headed && h.without.is_empty();
    let count = [&skin, &*hand, &*foot, &*field_top].map(|x| x.count(&|p| sizes.at(bare, p, 0.)));
    let given = if !full || brute.is_some() {
        // What lacks a part, or is of other measures than a person's, shares out as its parts are large.
        let left = half * if !headed || !caged { 1. } else { 1. - share.head } - if caged { 0. } else { aside as f32 };
        let all = (0..4).map(|i| if is[i] { count[i] } else { 0. }).sum::<f32>();
        count.map(|c| left.max(1000.) * c / all)
    } else {
        let left = half * (1. - share.head);
        [left * (1. - share.hand - share.foot), left * share.hand, left * share.foot, (half * share.head - aside as f32).max(480.)]
    };
    // Evened out it has some more than its area says.
    let by: [f32; 4] = std::array::from_fn(|i| (1.08 * count[i] / given[i]).sqrt());
    let quick = h.tris > 120_000 || sizes.folds;
    let mut parts = [(&mut skin, 0usize), (hand, 1), (foot, 2), (field_top, 3)];
    parts.par_iter_mut().filter(|(_, i)| is[*i]).for_each(|(x, i)| {
        let raw = x.at.iter().filter(|p| (0..3).any(|k| (k > 0 || headed) && along[k](**p).abs() < 0.3 * wide[k])).map(|p| p.map(f32::to_bits)).collect();
        x.even(bare, &|p| sizes.at(bare, p, 0.) * by[*i], 9, &raw, quick);
    });
    // Then they are sewn together, and only the skin along the seams is made even again, its size running from the one's to the other's.
    if headed && !caged { skin.sew(field_top, &at_neck, cell * 1.5).map_err(|e| neck_fault(h, e))? }
    if armed { skin.sew(hand, &at_wrist, cell * 1.5).map_err(|e| format!("wrist: {e}: does its hand touch something of it? arms= or hands= nearer to 1, or another weight=, parts them"))? }
    skin.sew(foot, &at_foot, cell * 1.5).map_err(|e| format!("ankle: {e}"))?;
    sizes.rim = top.as_ref().map_or(0., |t| t.apart(&at_neck));
    let size = |p: V3| {
        let mut to = by[0];
        for (k, i) in [(0, 3), (1, 1), (2, 2)] { if is[i] { to += (by[i] - to) * bust::ease(along[k](p).min(1.) / wide[k] * 0.5 + 0.5) } }
        sizes.at(bare, p, if headed { at_neck(p).abs() } else { 0. }) * to
    };
    let stay = match &top { Some(t) => t.sew(&mut skin, &at_neck, cell * 1.8).map_err(|e| neck_fault(h, e))?, None => Default::default() };
    let mut held: std::collections::HashSet<[u32; 3]> = skin.at.iter().filter(|p| (0..3).all(|k| along[k](**p).abs() > wide[k])).map(|p| p.map(f32::to_bits)).collect();
    held.extend(&stay);
    skin.even(bare, &size, 9, &held, quick);
    // Head and body part along edges.
    if headed && !caged { skin.score(&|p| if p[0] < 0.13 * s { at_neck(p) } else { f32::NAN }, 0.35 * size([0., 0., neck_z])); }
    // A head from the cage has every point of its rim, so none of them goes, not even into the next one.
    skin.unfold(bare, 0.0006 * s, &|a, b| if caged { a == b && stay.contains(&a.map(f32::to_bits)) } else { headed && a[0] < 0.13 * s && b[0] < 0.13 * s && at_neck(a).abs() < 1e-4 && at_neck(b).abs() < 1e-4 });
    skin.compact();
    // The sole lies on the floor.
    skin.at.iter_mut().for_each(|p| if p[2] < 0.0015 * s { p[2] = p[2].max(0.) });
    let (mut own, mut is) = top.as_ref().map(|t| t.put(&mut skin)).unwrap_or_default();
    // What the recipe melts into the head stands on it.
    let lumps = skin.at.len();
    if let Some(c) = cast.as_ref().filter(|_| !more.is_empty()) {
        let x = lump::out(&f, &|p| c.off(p), &at_neck, cm, &size);
        own.resize(lumps + x.at.len(), None);
        is.resize(is.len() + x.tris.len(), cast::Side::Head);
        skin.at.extend(x.at);
        skin.tris.extend(x.tris.iter().map(|t| t.map(|v| v + lumps as u32)));
    }
    let marks = if headed && !caged { head::open(&mut skin, &face) } else { let n = skin.at.len(); head::Marks { lip: vec![0; n], lid: vec![None; n], inside: vec![None; n], wet: if caged { is.iter().map(|i| *i == cast::Side::Mouth).collect() } else { vec![false; skin.tris.len()] } } };
    // ---- what it hangs on, how it faces, and what moves it
    let near = cast.as_ref().map(|c| cast::Near::new(c, &h.shapes));
    let on_lump: Vec<_> = near.as_ref().map(|x| skin.at[lumps..].iter().map(|p| x.within(*p, 100. * cm)).collect()).unwrap_or_default();
    let up: Vec<V3> = skin.at.par_iter().enumerate().map(|(v, p)| {
        let own = cast.as_ref().zip(own.get(v).copied().flatten()).map(|(c, k)| (c.up[k as usize], c.is[k as usize][1]));
        // Measured over about half of its triangles: finer than they are, a cord's side faces one way at one point and another at the next.
        let slope = || unit(if v < lumps { bare } else { &f }.slope(*p, if sizes.bend.is_some() { (0.42 * size(*p)).clamp(0.0006 * s, 0.004 * s) } else { 0.0006 * s }));
        // A lump's rim faces as the skin it comes out of, so that the light runs on over it.
        if let Some((c, (x, _))) = cast.as_ref().zip(v.checked_sub(lumps).and_then(|w| on_lump.get(w).copied().flatten().map(|on| (on, w)))) {
            let off = bust::ease((c.off(*p) / cm + 0.05) / 0.45);
            if off < 1. { return unit(relay_mesh::math::lerp((0..3).fold([0.; 3], |s, k| add(s, mul(c.up[x.0[k] as usize], x.1[k]))), slope(), off)) }
        }
        match own { Some((u, neck)) if neck < 0.02 => u, Some((u, neck)) => unit(relay_mesh::math::lerp(u, slope(), bust::ease(neck))), None => slope() }
    }).collect();
    let mut marks = marks;
    let rim: Vec<V3> = marks.lid.iter().flatten().copied().collect();
    let half = skin.tris.len();
    let wet = std::mem::take(&mut marks.wet);
    let twin = skin.mirror();
    let hang_at: Vec<V3> = skin.at.clone();
    let mut hang = hang::hang(&f, h, &b, &names, &hang_at);
    hang::even(&mut hang, &skin.tris, &names, &hang::HAND, 4);
    let round: Vec<_> = [("upperarm_l", 0.14, 0.034), ("thigh_l", 0.16, 0.028)].into_iter().filter(|x| h.has("arms") || x.0 != "upperarm_l")
        .flat_map(|(n, r, wide)| { let p = b.at(n); [1f32, -1.].map(|k| ([p[0] * k, p[1], p[2]], r * s, wide * s)) }).collect();
    hang::run_over(&mut hang, &hang_at, &skin.tris, &round);
    if f.pieces.iter().any(|p| p.part == Part::Flesh) { hang::even(&mut hang, &skin.tris, &names, &["upperarm_"], 14) }
    let head_bone = names.iter().position(|n| n == "head").unwrap_or(0) as u16;
    let n = marks.lip.len();
    let of = |v: usize| if v < n { v } else { twin[v] as usize };
    for (v, w) in hang.iter_mut().enumerate() {
        let dark = cast.as_ref().zip(own.get(of(v)).copied().flatten()).is_some_and(|(c, k)| c.is[k as usize][2] > 0.02);
        if marks.inside[of(v)].is_some() || marks.lid[of(v)].is_some() || dark {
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
        let head = if is.is_empty() { headed && at_neck(p) > 0. } else { is[t % half] == cast::Side::Head };
        if head { "Head".into() } else { "Skin".into() }
    }).collect();
    let moves = |at: &[V3], lip: &dyn Fn(usize) -> i8, inside: &dyn Fn(usize) -> Option<f32>, lid: &dyn Fn(usize) -> Option<V3>| -> Vec<(String, Vec<V3>)> {
        h.shapes.iter().map(|n| (n.clone(), at.iter().enumerate().map(|(v, p)| head::moved(&face, n, *p, lip(v), inside(v), lid(v))).collect())).collect()
    };
    let mirrored = |v: usize, p: V3| if v >= n { [-p[0], p[1], p[2]] } else { p };
    let on_head: Vec<V3> = skin.at.iter().map(|p| if p[2] > neck_z - 0.06 * s { *p } else { [0., 1e3, 0.] }).collect();
    let mut skin_moves: Vec<(String, Vec<V3>)> = match &near {
        Some(x) => h.shapes.iter().map(|name| {
            let by = x.of(name);
            let one = |(v, p): (usize, &V3)| -> V3 {
                if of(v) >= lumps { return x.moved(name, &on_lump[of(v) - lumps], p[0]) }
                let Some(d) = own.get(of(v)).copied().flatten().and_then(|k| by.get(k as usize)) else { return [0.; 3] };
                let d = mul(if v >= n { [-d[0], d[1], d[2]] } else { *d }, cast::sided(name, p[0], cm));
                if len(d) < 2e-6 { [0.; 3] } else { d }
            };
            (name.clone(), skin.at.iter().enumerate().map(one).collect())
        }).collect(),
        None => moves(&on_head, &|v| marks.lip[of(v)], &|v| marks.inside[of(v)], &|v| marks.lid[of(v)].map(|l| mirrored(v, l))),
    };
    if !scanned { skin_moves.iter_mut().filter(|m| m.0 == "jaw_open").for_each(|m| unfold::unfold(&skin.at, &skin.tris, |t| mats[t] != "Mouth", &mut m.1)); }
    let up: Vec<V3> = (0..skin.at.len()).map(|v| { let u = up[of(v)]; if marks.lip[of(v)] != 0 || marks.inside[of(v)].is_some() || marks.lid[of(v)].is_some() { [0.; 3] } else { mirrored(v, u) } }).collect();
    mats.shrink_to_fit();
    let on_ear = |v: usize| own.get(of(v)).copied().flatten().is_some_and(|k| scan::base_of(h).over[k as usize][2] > 0.5);
    let scalp = if h.hair.is_some() { let mut s = Skin { at: skin.at.clone(), tris: skin.tris.iter().zip(&mats).filter(|(t, m)| *m == "Head" && !t.iter().any(|v| on_ear(*v as usize))).map(|(t, _)| *t).collect() }; s.compact(); s } else { Skin::default() };
    let usual = scan::base_of(h);
    let still: Vec<[f32; 6]> = match &cast {
        None => Vec::new(),
        Some(c) => (0..skin.at.len()).map(|v| {
            let w = of(v);
            let mut q = if let Some(k) = own.get(w).copied().flatten() {
                let (p, o) = (usual.still[k as usize], usual.over[k as usize]);
                [p[0], p[1], p[2], o[0], o[1], o[2]]
            } else if let Some((at, by)) = w.checked_sub(lumps).and_then(|w| on_lump[w]) {
                // Painted as the skin it grows from, but for lips and lids.
                let mix = |l: &[V3], k: usize| (0..3).map(|i| l[at[i] as usize][k] * by[i]).sum::<f32>();
                let off = bust::ease((c.off(skin.at[w]) / cm - 0.05) / 0.4);
                let bare = |x: f32| x + (3. - x) * off;
                // As far off the usual head as off this one, so that a red nose fades along a snout.
                let p = skin.at[w];
                let from = |i: usize| (p[i] - (0..3).map(|j| c.at[at[j] as usize][i] * by[j]).sum::<f32>()) / cm;
                [mix(&usual.still, 0) + from(0), mix(&usual.still, 1) + from(1), mix(&usual.still, 2) + from(2), bare(mix(&usual.over, 0)), bare(mix(&usual.over, 1)), mix(&usual.over, 2) * (1. - off)]
            } else { [0., 0., -20., 3., 3., 0.] };
            if v >= n { q[0] = -q[0] }
            q
        }).collect(),
    };
    // The two sides of a face are not quite alike.
    let uneven = cast.as_ref().and_then(|_| uneven::Uneven::of(h, &face));
    let nudge = |at: &mut Vec<V3>| if let Some(u) = &uneven { at.par_iter_mut().for_each(|p| *p = u.on(*p)) };
    let up: Vec<V3> = match &uneven { Some(u) => up.par_iter().zip(&skin.at).map(|(n, p)| u.up(*p, *n)).collect(), None => up };
    nudge(&mut skin.at);
    let mut out = Human { parts: vec![Group { at: skin.at, tris: skin.tris, mats, hang, moves: skin_moves, up, still }], names: names.clone() };
    // ---- what is not skin
    let mut aside = |s: Skin, mat: &str, both: bool, down: Option<f32>, with: Option<Vec<V3>>| {
        let mut s = s;
        let n = s.at.len();
        let twin = if both { mirror_apart(&mut s) } else { s.mirror() };
        let of = |v: usize| if v < n { v } else { twin[v] as usize };
        let lid = |v: usize| with.as_ref().map(|w| { let l = w[of(v)]; if v >= n { [-l[0], l[1], l[2]] } else { l } });
        let moves = match &near {
            // What lies on the skin goes with it, a lash with the lid it grows from, turned as the lid turns.
            Some(x) if mat == "Hair" || mat == "Mouth" && down.is_none() => {
                let held: Vec<_> = s.at.iter().enumerate().map(|(v, p)| x.held(lid(v).unwrap_or(*p))).collect();
                h.shapes.iter().map(|name| (name.clone(), s.at.iter().enumerate().map(|(v, p)| {
                    let d = x.moved(name, &held[v], p[0]);
                    let Some(l) = lid(v).filter(|_| matches!(cast::whole(name), "blink" | "squint")) else { return d };
                    let (sn, cs) = (-(d[2] / face.lid).clamp(-1.2, 1.2)).sin_cos();
                    let o = sub(*p, l);
                    add(d, sub([o[0], o[1] * cs + o[2] * sn, o[2] * cs - o[1] * sn], o))
                }).collect())).collect()
            }
            _ => moves(&s.at, &|_| 0, &|_| down, &lid),
        };
        if s.tris.is_empty() { return }
        if mat != "Eye" { nudge(&mut s.at) }
        out.parts.push(Group { mats: vec![mat.into(); s.tris.len()], hang: vec![vec![(head_bone, 1.)]; s.at.len()], moves: moves.into_iter().map(|(n, m)| { let l = m.len(); // Eyes stay; teeth and tongue go with the jaw alone.
            let still = mat == "Eye" || down.is_some() && n != "jaw_open";
            (n, if still { vec![[0.; 3]; l] } else { m }) }).collect(), up: vec![[0.; 3]; s.at.len()], at: s.at, tris: s.tris, still: Vec::new() });
    };
    if !headed { return Ok(pared(out, h)) }
    aside(eye, "Eye", true, None, None);
    aside(upper, "Teeth", false, Some(0.), None);
    aside(lower, "Teeth", false, Some(1.), None);
    aside(tongue, "Mouth", false, Some(if people { 1. } else { 0.85 }), None);
    let [over, under] = gums;
    if maw || scanned {
        aside(over, "Mouth", false, Some(0.), None);
        aside(under, "Mouth", false, Some(1.), None);
    }
    if let Some(t) = cast.as_ref().and_then(|c| brute::tusk(h, c, cm)) { aside(t, "Tusk", true, Some(1.), None) }
    if let Some(t) = cast.as_ref().and_then(|c| brute::socket(h, c, cm)) { aside(t, "Mouth", true, Some(1.), None) }
    // The brows of a head from the cage are drawn on it, hair by hair; one made of the field wears them.
    let (brow, lash, with) = match grown {
        Some((wet, (s, with))) => {
            aside(wet, "Mouth", true, None, None);
            (None, s, with)
        }
        None => { let (a, b, c) = head::brow_and_lash(&face, &f, h.masc as f32, &rim); (Some(a), b, c) }
    };
    if h.brows {
        if let Some(brow) = brow.filter(|_| !h.bare_brow) { aside(brow, "Hair", true, None, None) }
        if !h.bare_lid { aside(lash, "Hair", true, None, Some(with)) }
    }
    if let Some(x) = &h.hair {
        let on = ["head", "neck_02", "neck_01", "spine_05"];
        let (at, ids) = (on.map(|n| b.at(n)), on.map(|n| names.iter().position(|x| x == n).unwrap_or(0) as u16));
        // Each lock a group of its own: its grain is then painted along it.
        for (mut s, face_too) in hair::hair(x, &face, &f, &scalp) {
            let own = if let (true, Some(x)) = (face_too, &near) {
                let held: Vec<_> = s.at.iter().map(|p| x.held(*p)).collect();
                h.shapes.iter().map(|n| (n.clone(), s.at.iter().zip(&held).map(|(p, k)| x.moved(n, k, p[0])).collect())).collect()
            } else if face_too { moves(&s.at, &|_| 0, &|_| None, &|_| None) } else { h.shapes.iter().map(|n| (n.clone(), vec![[0.; 3]; s.at.len()])).collect() };
            let hang = s.at.iter().map(|p| hair::hang(*p, at).iter().zip(ids).filter(|w| *w.0 > 0.).map(|(w, b)| (b, *w)).collect()).collect();
            nudge(&mut s.at);
            out.parts.push(Group { mats: vec![x.mat.clone(); s.tris.len()], hang, moves: own, up: vec![[0.; 3]; s.at.len()], at: s.at, tris: s.tris, still: Vec::new() });
        }
    }
    Ok(pared(out, h))
}

/// A body whose skin hangs on the bones it has: what a bone it is made without held, the next one toward its middle holds.
fn pared(mut out: Human, h: &HumanRecipe) -> Human {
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
pub fn mirror_apart(s: &mut Skin) -> Vec<u32> {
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

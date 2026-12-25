//! Lines on a body: seams by name, lines through places, and metal let into what wears them.

use relay_art::engine::Engine;
use relay_art::rig::Figure;
use relay_art::tex::paint::pixels;
use relay_art::tex::Kind;
use relay_mesh::math::V3;
use std::sync::Arc;

fn made(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().next().unwrap().figure
}

fn fault(text: &str) -> String {
    let e = Engine::default();
    e.recipe("t.star", text).and_then(|r| e.figures(None, &r, &[])).err().unwrap_or_else(|| panic!("should fail: {text}")).to_string()
}

/// Where the figure is metal: every triangle's middle and corners looked up in its picture.
fn gold(f: &Figure) -> Vec<V3> {
    let (side, orm) = pixels(f.maps.as_ref().unwrap().get(Kind::Orm).unwrap()).unwrap();
    let uv = f.mesh.v2s("uv").unwrap();
    let mat = f.mesh.u32s("mat").unwrap();
    let mut out = Vec::new();
    // What wears no picture keeps its own corners.
    for t in (0..f.mesh.faces()).filter(|t| f.mats[mat[*t] as usize].starts_with("M_")) {
        let v = f.mesh.face_verts(t);
        let many = ((f.mesh.face_area(t).sqrt() / 0.002) as usize).clamp(2, 60);
        for i in 0..many {
            for j in 0..many - i {
                let k = [(i as f32 + 0.33) / many as f32, (j as f32 + 0.33) / many as f32];
                let k = [1. - k[0] - k[1], k[0], k[1]];
                let u: [f32; 2] = std::array::from_fn(|a| (0..3).map(|c| uv[t * 3 + c][a] * k[c]).sum());
                if orm[((1. - u[1]) * side as f32) as usize * side + (u[0] * side as f32) as usize][2] > 128 {
                    out.push(std::array::from_fn(|a| (0..3).map(|c| f.mesh.positions[v[c] as usize][a] * k[c]).sum()));
                }
            }
        }
    }
    out
}

const BODY: &str = r##"
f = Figure("SK_T")
f.human(brows=False)
f.wear("Suit", ["spine", "pelvis", "clavicle", "upperarm", "lowerarm", "thigh", "calf", "neck"], out=.004)
"##;

fn worn(lines: &str, more: &str) -> String {
    format!("{BODY}{more}\nf.texture({{\"Suit\": tex.mat(tex.layer(color=\"#eee8dc\", rough=.3, metal=0)).add(tex.inlay({lines}, wide=.008))}}, size=1024)\nf.done()\n")
}

#[test]
fn a_waist_goes_right_round_and_stays_at_its_height() {
    let g = gold(&made(&worn("f.ring(\"spine_02\")", "")));
    assert!(g.len() > 200, "{}", g.len());
    let (lo, hi) = g.iter().fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(p[2]), b.max(p[2])));
    assert!(hi - lo < 0.03, "from {lo} to {hi}");
    // In each eighth of the way round.
    let mut round = [0; 8];
    g.iter().for_each(|p| round[((p[1].atan2(p[0]) + std::f32::consts::PI) / std::f32::consts::TAU * 7.999) as usize] += 1);
    assert!(round.iter().all(|n| *n > 5), "{round:?}");
}

#[test]
fn a_line_is_on_the_suit_under_a_cape() {
    let cape = "f.add(cloth.cape(1.0, on=f), \"Cape\", bone=\"spine_05\")";
    let (bare, under) = (gold(&made(&worn("f.seams(\"centre_back\")", ""))), gold(&made(&worn("f.seams(\"centre_back\")", cape))));
    assert!(bare.len() > 100 && under.len() * 10 > bare.len() * 8, "{} bare, {} under a cape", bare.len(), under.len());
    assert!(under.iter().all(|p| p[0].abs() < 0.02 && p[1] > 0.), "off the middle of the back");
}

#[test]
fn both_sides_are_alike_and_an_armhole_stays_on_the_arm() {
    let g = gold(&made(&worn("f.seams(\"armhole\")", "")));
    let (l, r): (Vec<&V3>, Vec<&V3>) = g.iter().partition(|p| p[0] > 0.);
    assert!(l.len() > 60 && l.len() * 4 > r.len() * 3 && r.len() * 4 > l.len() * 3, "{} left, {} right", l.len(), r.len());
    assert!(g.iter().all(|p| p[0].abs() > 0.12), "it went on over the chest");
}

#[test]
fn lines_join_and_the_rest_of_the_painter_takes_them() {
    let m = made(&format!("{BODY}
way = f.line([\"spine_05@50\", \"spine_02@34\", \"pelvis+0,0,-.05@10\"], both=True) + f.seams(\"neck\")
f.texture({{\"Suit\": tex.mat(tex.layer(color=\"#222222\", rough=.6)).add(tex.seam(way)).add(tex.engrave(along=f.ring(\"thigh_l:.4\"), border=[\"line\", \"beads\"], line=.003, wide=.02))}}, size=1024)
f.done()"));
    assert!(gold(&m).iter().all(|p| p[0] > 0. && (0.6..0.85).contains(&p[2])), "the band is round the left thigh");
}

/// How far each point of a part is from the skin and what is worn, less than 0 inside.
fn off(f: &Figure, mat: &str) -> Vec<(V3, f32)> {
    let k = f.parts.iter().position(|p| p == mat).unwrap() as u32;
    let part = f.mesh.u32s("part").unwrap();
    let of = |own: bool| (0..f.mesh.faces()).filter(|t| (part[*t] == k) == own).map(|t| { let v = f.mesh.face_verts(t); [0, 1, 2].map(|c| f.mesh.positions[v[c] as usize]) }).collect::<Vec<[V3; 3]>>();
    let (tree, whole) = (relay_mesh::bvh::Bvh::new(of(false)), relay_mesh::Winding::new(of(false)));
    of(true).into_iter().flatten().map(|p| { let d = tree.nearest(p, 1.).map_or(1., |x| x.0); (p, if whole.inside(p) { -d } else { d }) }).collect()
}

fn mounted(more: &str) -> Arc<Figure> {
    made(&format!("{BODY}medal = solid.cyl(.05, .004, seg=48)\n{more}\nf.done()"))
}

#[test]
fn a_medal_lies_on_the_chest_whatever_is_worn_there() {
    for plate in ["", "f.armor([\"breastplate\"], \"Steel\")\n"] {
        let f = mounted(&format!("{plate}f.add(medal, \"Medal\", at=\"spine_04:.5@0\")"));
        let at = off(&f, "Medal");
        let (deep, high) = at.iter().fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(p.1), b.max(p.1)));
        // Ten centimetres across and flat, its rim stands over the hollow of the chest by as much as that is deep.
        assert!(deep > -0.003 && deep < 0.004 && high < 0.034, "{plate}: from {deep} to {high} off what it is on");
        let mid = at.iter().fold([0.; 3], |s: V3, p| std::array::from_fn(|k| s[k] + p.0[k] / at.len() as f32));
        assert!(mid[0].abs() < 0.002 && mid[1] < -0.05, "{mid:?}");
    }
}

#[test]
fn what_is_bent_lies_closer_and_the_other_side_has_its_own() {
    let wide = "wide = solid.box((.2, .05, .003)).remesh(.006)\n";
    let far = |bend: &str| off(&mounted(&format!("{wide}f.add(wide, \"Medal\", at=\"spine_04:.2@0\"{bend})")), "Medal").iter().map(|p| p.1).fold(f32::MIN, f32::max);
    let (flat, bent) = (far(""), far(", bend=True"));
    assert!(bent < 0.014 && bent < flat * 0.6, "{flat} flat, {bent} bent");
    let f = mounted("f.add(medal, \"Medal\", at=\"upperarm_l:.4@90\", both=True)");
    let x: Vec<f32> = f.parts.iter().enumerate().filter(|(_, p)| *p == "Medal").map(|(k, _)| {
        let own: Vec<usize> = (0..f.mesh.faces()).filter(|t| f.mesh.u32s("part").unwrap()[*t] == k as u32).collect();
        own.iter().map(|t| f.mesh.positions[f.mesh.face_verts(*t)[0] as usize][0]).sum::<f32>() / own.len() as f32
    }).collect();
    assert!(x.len() == 2 && (x[0] + x[1]).abs() < 0.004 && x[0].abs() > 0.2, "{x:?}");
}

#[test]
fn what_is_wrong_is_said() {
    assert!(fault(&format!("{BODY}f.add(solid.ball(.01), \"M\", at=\"spine_04\", bend=True)\nf.done()")).contains("degrees round its bone"));
    assert!(fault(&format!("{BODY}f.add(solid.ball(.01), \"M\", at=\"spine_04@front\")\nf.done()")).contains("0 in front"));
    assert!(fault(&worn("f.seams(\"princes\")", "")).contains("did you mean \"princess\""));
    assert!(fault(&worn("f.seams()", "")).contains("centre_front"));
    assert!(fault(&worn("f.line([\"spine_05@x\", \"pelvis\"])", "")).contains("degrees round the bone"));
    assert!(fault(&worn("f.line([\"spine_5@10\", \"pelvis\"])", "")).contains("did you mean spine_05"));
    assert!(fault(&worn("f.line([(0, 0, 1), (0, 0, 2)])", "")).contains("give them as they are"));
    let off = made(&worn("f.seams(\"hood\")", ""));
    let said = off.maps.as_ref().unwrap().said.notes.join(" ");
    assert!(said.contains("little of its material under it"), "{said}");
}

/// From one bone to another a line goes straight over the skin between: from the arm to the chest it has no step in it.
#[test]
fn a_line_from_an_arm_to_the_chest_has_no_kink() {
    let of = |cord: &str| made(&format!("f = Figure('SK_A')\nf.human(tris=12000)\nf.wear('Suit', ['spine', 'clavicle', 'upperarm'], out=.003)\n{cord}f.done()\n"));
    let f = of("f.cord('Gold', f.line(['upperarm_l:.02@14', 'spine_05:.30@40', 'spine_05:.12@18']), wide=.005)\n");
    let gold = f.mats.iter().position(|m| m == "Gold").unwrap() as u32;
    let mat = f.mesh.u32s("mat").unwrap();
    // Its middle, from her side to the front, in steps of a centimetre across.
    let mut at: std::collections::BTreeMap<i32, (V3, f32)> = Default::default();
    for t in (0..f.mesh.faces()).filter(|t| mat[*t] == gold) {
        for v in f.mesh.face_verts(t) {
            let p = f.mesh.positions[*v as usize];
            let e = at.entry((p[0] * 100.).floor() as i32).or_default();
            (0..3).for_each(|k| e.0[k] += p[k]);
            e.1 += 1.;
        }
    }
    let mid: Vec<V3> = at.values().map(|(p, n)| p.map(|x| x / n)).collect();
    assert!(mid.len() > 6, "it goes from the arm to the chest: {mid:?}");
    let mut all: Vec<i32> = at.keys().copied().collect();
    all.dedup();
    assert_eq!(all.len() as i32, all[all.len() - 1] - all[0] + 1, "with no gap: {all:?}");
    for w in mid.windows(3) {
        let bend = (w[0][2] + w[2][2]) / 2. - w[1][2];
        assert!(bend.abs() < 0.006, "it steps {:.1} mm at {:?}", bend * 1e3, w[1]);
    }
}

/// A short cord has two ends, and a hook whose end comes back near its start is not a ring.
#[test]
fn a_short_cord_and_a_hook_are_not_rings() {
    let of = |line: &str| {
        let f = made(&format!("f = Figure('SK_A')\nf.human(tris=12000)\nf.wear('Suit', ['spine'], out=.003)\nf.cord('Gold', {line}, wide=.003)\nf.done()\n"));
        let gold = f.mats.iter().position(|m| m == "Gold").unwrap() as u32;
        let mat = f.mesh.u32s("mat").unwrap();
        // Corners less edges plus faces: 0 for what goes round, more for what has ends. How much gold there is says
        // little, as a hook's own ends make up for the gap.
        let (mut corners, mut edges, mut faces) = (std::collections::HashSet::new(), std::collections::HashSet::new(), 0);
        for t in (0..f.mesh.faces()).filter(|t| mat[*t] == gold) {
            let c = f.mesh.face_verts(t).iter().map(|v| f.mesh.positions[*v as usize].map(|x| (x * 1e6).round() as i64)).collect::<Vec<_>>();
            edges.extend((0..c.len()).map(|i| (c[i], c[(i + 1) % c.len()])).map(|(a, b)| (a.min(b), a.max(b))));
            corners.extend(c);
            faces += 1;
        }
        assert!(faces > 0, "it is there: {line}");
        corners.len() as i64 - edges.len() as i64 + faces
    };
    assert!(of("['spine_04:.50@0', 'spine_04:.60@0']") > 0, "a short one has two ends");
    // Round three sides of a square and most of the fourth.
    let (open, ring) = (of("['spine_04:.3@-6', 'spine_04:.6@-6', 'spine_04:.6@6', 'spine_04:.3@6', 'spine_04:.3@-3']"), of("['spine_04:.3@-6', 'spine_04:.6@-6', 'spine_04:.6@6', 'spine_04:.3@6', 'spine_04:.3@-6']"));
    // Where two corners of one bend fall on one place both count one less: it is the two ends that tell them apart.
    assert_eq!(open - ring, 2, "{open} {ring}");
}

#[test]
fn a_cord_as_fine_as_a_word_is_refused() {
    assert!(fault("f = Figure('SK_A')\nf.human(tris=6000)\nf.cord('Gold', ['spine_04:.2@0', 'spine_04:.8@0'], fine='x')\nf.done()\n").contains("fine"));
}

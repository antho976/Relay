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
f.human()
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

#[test]
fn what_is_wrong_is_said() {
    assert!(fault(&worn("f.seams(\"princes\")", "")).contains("did you mean \"princess\""));
    assert!(fault(&worn("f.seams()", "")).contains("centre_front"));
    assert!(fault(&worn("f.line([\"spine_05@x\", \"pelvis\"])", "")).contains("degrees round the bone"));
    assert!(fault(&worn("f.line([\"spine_5@10\", \"pelvis\"])", "")).contains("did you mean spine_05"));
    assert!(fault(&worn("f.line([(0, 0, 1), (0, 0, 2)])", "")).contains("give them as they are"));
    let off = made(&worn("f.seams(\"hood\")", ""));
    let said = off.maps.as_ref().unwrap().said.notes.join(" ");
    assert!(said.contains("little of its material under it"), "{said}");
}

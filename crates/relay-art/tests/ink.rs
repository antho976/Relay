//! Drawings on a skin: they lie where they are told and as large as told, whole round a limb.

use relay_art::engine::Engine;
use relay_art::hide::{ink, marks::Marks};
use relay_art::rig::Figure;
use relay_mesh::math::{len, sub, V3};
use std::sync::Arc;

const BODY: &str = "f = Figure('SK_A')\nf.human(height=1.8, masc=1, tris=14000)\nf.done()\n";

fn made(text: &str) -> Result<Arc<Figure>, String> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).map_err(|e| e.to_string())?;
    Ok(e.figures(None, &r, &[]).map_err(|e| e.to_string())?.remove(0).figure)
}

/// What one call draws on the plain body: the middles and areas of its skin's faces, those that are of the drawing.
fn drawn(f: &Figure, call: &str) -> Vec<(V3, f32)> {
    let r = Engine::default().recipe("t.star", &format!("{BODY}{call}\n")).unwrap_or_else(|e| panic!("{e}"));
    let r = &r.figures[0];
    // On skin alone, as the engine lays it: a mouth's lining and its teeth are behind a face, and take none.
    let own = f.mesh.u32s("mat").unwrap();
    let m: Marks = ink::made(f, &f.mesh, &f.skin, r.human.as_deref(), &r.inks[0], [0; 32], |t| ["Skin", "Head"].contains(&f.mats[own[t] as usize].as_str())).unwrap_or_else(|e| panic!("{}", e.1));
    let n = 6;
    (0..f.mesh.faces()).flat_map(|t| {
        let v: [u32; 3] = f.mesh.face_verts(t).try_into().unwrap();
        let (p, a, m) = (v.map(|v| f.mesh.positions[v as usize]), f.mesh.face_area(t) / 36., &m);
        // Each face in small ones, as a picture has it.
        (0..n).flat_map(move |i| (0..n - i).flat_map(move |j| [0.334, 0.667].into_iter().filter(move |s| *s < 0.5 || i + j + 1 < n).map(move |s| { let (x, y) = ((i as f32 + s) / n as f32, (j as f32 + s) / n as f32); [x, y, 1. - x - y] })))
            .filter(move |w| m.charts.iter().any(|c| c.within(&v, w) > 0.)).map(move |w| (std::array::from_fn(|k| (0..3).map(|i| p[i][k] * w[i]).sum()), a))
    }).collect()
}

fn middle(l: &[(V3, f32)]) -> (V3, f32) {
    let a = l.iter().map(|x| x.1).sum::<f32>().max(1e-9);
    (std::array::from_fn(|k| l.iter().map(|x| x.0[k] * x.1).sum::<f32>() / a), a)
}

#[test]
fn a_drawing_lies_where_it_is_told_at_its_size() {
    let f = made(BODY).unwrap();
    let sun = drawn(&f, "f.ink('sun', at='spine_05:.3@0', size=.16)");
    let (at, area) = middle(&sun);
    assert!(at[0].abs() < 0.006 && at[1] < -0.06, "{at:?}");
    // As much ink as the drawing holds, laid on skin that is not flat.
    let flat = relay_art::hide::motifs::flat("sun").unwrap().loops.iter().map(|l| relay_mesh::tri::signed_area2(l)).sum::<f64>() as f32 / 2. * 0.16 * 0.16;
    assert!((area / flat - 1.).abs() < 0.2, "{area} of {flat}");
    assert!(sun.iter().all(|p| len(sub(p.0, at)) < 0.11), "it is in one place");
    // A square, turned: its corner is up.
    let square = drawn(&f, "f.ink('M0 0L10 0L10 10L0 10Z', at='spine_05:.3@0', size=.1, turn=45)");
    let (lo, hi) = square.iter().fold((f32::MAX, f32::MIN), |b, p| (b.0.min(p.0[2]), b.1.max(p.0[2])));
    assert!(hi - lo > 0.115 && (middle(&square).1 / 0.01 - 1.).abs() < 0.12, "{} {}", hi - lo, middle(&square).1);
    // On both sides, each the other's image.
    let both = drawn(&f, "f.ink('moon', at='upperarm_l:.5@90', both=True)");
    let (l, r): (Vec<_>, Vec<_>) = both.into_iter().partition(|p| p.0[0] > 0.);
    let (l, r) = (middle(&l), middle(&r));
    assert!((l.1 / r.1 - 1.).abs() < 0.02 && (l.0[0] + r.0[0]).abs() < 0.002 && (l.0[1] - r.0[1]).abs() < 0.002, "{l:?} {r:?}");
}

#[test]
fn a_band_closes_round_its_limb_and_paint_finds_the_face() {
    let f = made(BODY).unwrap();
    let ring = drawn(&f, "f.ink('rings', at='lowerarm_l:.5@90', size=.06)");
    let (mid, _) = middle(&ring);
    let g = relay_art::rig::globals(&f.joints, &f.rest());
    let j = |n: &str| g[f.joint(n).unwrap()].t;
    let axis = relay_mesh::math::unit(sub(j("hand_l"), j("lowerarm_l")));
    let side = relay_mesh::math::unit(relay_mesh::math::cross(axis, [0., 1., 0.]));
    let up = relay_mesh::math::cross(axis, side);
    let mut seen = [false; 24];
    ring.iter().for_each(|p| { let d = sub(p.0, mid); let a = relay_mesh::math::dot(d, up).atan2(relay_mesh::math::dot(d, side)); seen[((a / std::f32::consts::TAU + 0.5) * 24.) as usize % 24] = true });
    assert!(seen.iter().all(|s| *s) && ring.iter().all(|p| p.0[0] > 0. && len(sub(p.0, mid)) < 0.09));
    let half = drawn(&f, "f.ink('half')");
    let (at, area) = middle(&half);
    assert!(at[0] > 0.02 && at[2] > j("head")[2] && (0.01..0.06).contains(&area), "{at:?} {area}");
}

#[test]
fn ink_is_in_the_pictures_and_says_what_is_wrong() {
    let of = |more: &str| made(&format!("f = Figure('SK_A')\nf.human(tris=6000)\nf.done()\n{more}f.texture(tex.body(f), size=512)\n"));
    let bytes = |f: Arc<Figure>| f.maps.as_ref().unwrap().all().flat_map(|m| m.files.iter().map(|x| x.1.clone()).collect::<Vec<_>>()).collect::<Vec<_>>();
    let ink = "f.ink('sun', at='lowerarm_l:.5@90')\n";
    let (a, b, c) = (bytes(of("").unwrap()), bytes(of(ink).unwrap()), bytes(of(ink).unwrap()));
    assert!(a != b && b == c, "it shows, and the same recipe has the same bytes");
    let e = |t: &str| of(t).err().unwrap_or_else(|| panic!("nothing wrong with {t}"));
    assert!(e("f.ink('sum', at='back')\n").contains("did you mean \"sun\""));
    assert!(e("f.ink('sun')\n").contains("needs a place"));
    assert!(e("f.ink('sun', at='bakc')\n").contains("did you mean \"back\""));
    assert!(e("f.ink('sun', at='back', size=9)\n").contains("in metres"));
    assert!(e("f.ink('M0 0L10 0', at='back')\n").contains("no outline of three points"));
    assert!(e("f.ink(text='漢', at='back')\n").contains("font has no"));
    assert!(e("f.ink('sun', at='back', on='Silk')\n").contains("nothing of the figure is made of that"));
    assert!(e(&format!("f.ink(text='{}', at='back')\n", "a".repeat(500))).contains("400"));
}

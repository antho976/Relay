//! Ornament by code: drawn to fit its panel, engraved into a material, and cut right through as openwork.

use relay_art::engine::{Built, Engine};
use relay_art::tex::paint::pixels;
use relay_art::tex::Kind;
use relay_mesh::math::V3;
use std::collections::HashMap;
use std::sync::Arc;

fn built(source: &str) -> Arc<Built> {
    let (r, o, _) = Engine::default().build("t.star", source, &[]).unwrap_or_else(|e| panic!("{e}"));
    assert!(r.warnings.is_empty(), "{:?}", r.warnings);
    o[0].built.clone()
}

fn fault(text: &str) -> String {
    Engine::default().build("t.star", text, &[]).err().unwrap_or_else(|| panic!("should fail: {text}")).to_string()
}

/// How much metal there is at places all over the model: where, which way its face looks, and 0 to 1.
fn metal(b: &Built) -> Vec<(V3, V3, f32)> {
    let f = &b.finished;
    let m = &f.mesh;
    let (side, orm) = pixels(f.maps.as_ref().unwrap().get(Kind::Orm).unwrap()).unwrap();
    let uv = m.v2s("uv").unwrap();
    let mut out = Vec::new();
    for t in 0..m.faces() {
        let v = m.face_verts(t);
        let many = ((m.face_area(t).sqrt() / 0.0015) as usize).clamp(2, 300);
        for i in 0..many {
            for j in 0..many - i {
                let k = [(i as f32 + 0.33) / many as f32, (j as f32 + 0.33) / many as f32];
                let k = [1. - k[0] - k[1], k[0], k[1]];
                let u: [f32; 2] = std::array::from_fn(|a| (0..3).map(|c| uv[t * 3 + c][a] * k[c]).sum());
                let px = orm[((1. - u[1]) * side as f32) as usize * side + (u[0] * side as f32) as usize][2];
                out.push((std::array::from_fn(|a| (0..3).map(|c| m.positions[v[c] as usize][a] * k[c]).sum()), m.face_normal(t), f32::from(px) / 255.));
            }
        }
    }
    out
}

const PANEL: &str = r##"
a = Asset("P")
a.add(solid.box((.3, .02, .4), at=(0, 0, .2), bev=.003), "White")
a.texture({"White": tex.mat(tex.layer(color="#eeeeee", rough=.4)).add(tex.engrave(border=["line", "beads"], centre="sun", size=.05, line=.002, wide=.012))}, size=1024)
a.done("mesh")
"##;

#[test]
fn gold_is_laid_into_a_panel_the_same_on_both_sides() {
    let b = built(PANEL);
    let front: Vec<_> = metal(&b).into_iter().filter(|(_, n, _)| n[1] < -0.99).collect();
    let gold = |x: &dyn Fn(V3) -> bool| { let of: Vec<f32> = front.iter().filter(|p| x(p.0)).map(|p| p.2).collect(); of.iter().filter(|m| **m > 0.5).count() as f32 / of.len().max(1) as f32 };
    let all = gold(&|_| true);
    assert!((0.12..0.6).contains(&all), "{all} of it is gold");
    // In small squares left and right of its middle.
    let mut worst = 0f32;
    for i in 0..4 {
        for j in 0..10 {
            let (x, z) = (0.01 + i as f32 * 0.034, 0.02 + j as f32 * 0.036);
            let of = |s: f32| gold(&|p| (p[0] * s - x).clamp(0., 0.034) == p[0] * s - x && (p[2] - z).clamp(0., 0.036) == p[2] - z);
            worst = worst.max((of(1.) - of(-1.)).abs());
        }
    }
    assert!(worst < 0.12, "a square has {worst} more gold than the one across from it");
}

#[test]
fn openwork_is_closed_wires_that_say_how_they_lie() {
    let b = built(r##"
h = Asset("H")
h.add(solid.openwork(.5, .006, hole=.36, border=["line"], size=.05, line=.003, rot=(90, 0, 0), at=(0, 0, .3), tris=20000), "Gold")
h.texture({"Gold": tex.like("gold")}, size=1024)
h.done("mesh")
"##);
    let m = b.finished.mesh.weld(1e-6);
    assert!((4000..20_000).contains(&m.faces()), "{} faces", m.faces());
    let mut open: HashMap<(u32, u32), i32> = HashMap::new();
    for t in m.tris() {
        for k in 0..3 { let (a, b) = (t[k], t[(k + 1) % 3]); *open.entry((a.min(b), a.max(b))).or_default() += if a < b { 1 } else { -1 } }
    }
    assert_eq!(open.values().filter(|n| **n != 0).count(), 0, "edges open");
    for p in m.positions.iter() {
        let r = p[0].hypot(p[2] - 0.3);
        assert!((0.176..0.254).contains(&r) && p[1].abs() < 0.012, "{p:?} is off the ring");
    }
    let said = &b.finished.maps.as_ref().unwrap().said;
    assert!(said.coverage > 0.3 && said.worst_stretch < 1.5 && said.overlaps == 0, "{said:?}");
}

#[test]
fn an_ornament_goes_where_it_is_put() {
    let b = built(r##"
a = Asset("P")
a.add(solid.box((.4, .02, .4), at=(0, 0, .2)), "White")
a.texture({"White": tex.mat(tex.layer(color="#eeeeee", rough=.4)).add(tex.engrave("plain", centre="star", at=(.1, -.01, .3), across=.08, line=.003)).add(tex.engrave(border=["line"], along=[(-.15, -.01, .1), (.15, -.01, .1)], wide=.02, line=.003))}, size=1024)
a.done("mesh")
"##);
    let at = metal(&b);
    let share = |lo: [f32; 2], hi: [f32; 2]| { let of: Vec<f32> = at.iter().filter(|(p, n, _)| n[1] < -0.9 && (lo[0]..hi[0]).contains(&p[0]) && (lo[1]..hi[1]).contains(&p[2])).map(|p| p.2).collect(); of.iter().sum::<f32>() / of.len().max(1) as f32 };
    assert!(share([0.06, 0.26], [0.14, 0.34]) > 0.1, "the star");
    assert!(share([-0.14, 0.088], [0.14, 0.112]) > 0.1, "the line");
    assert!(share([-0.19, 0.15], [0.04, 0.39]) < 0.01, "and nothing beside them");
}

#[test]
fn what_cannot_be_drawn_is_said() {
    let one = |of: &str| fault(&format!("a = Asset(\"P\")\na.add(solid.box((.3, .3, .3)), \"M\")\na.texture({{\"M\": tex.mat(tex.layer(color=\"#eeeeee\")).add({of})}})\na.done(\"mesh\")"));
    let e = one("tex.engrave(\"filligree\")");
    assert!(e.contains("filigree"), "{e}");
    let e = one("tex.engrave(border=[\"bead\"])");
    assert!(e.contains("beads"), "{e}");
    let e = fault("a = Asset(\"P\")\na.add(solid.openwork(2, .01, line=.0004), \"M\")\na.done(\"mesh\")");
    assert!(e.contains("too fine"), "{e}");
}

/// A pattern named for a blade stays by its guard and runs out to a point: from end to end it is a ribbon, and no steel is seen.
#[test]
fn a_fill_on_a_blade_stays_by_the_guard() {
    use relay_art::ornament::rank::{of, Is};
    use relay_art::ornament::{draw, Design, Panel};
    let l = [[0.0225f32, 0.], [0.014, 0.78], [0., 0.85], [-0.014, 0.78], [-0.0225, 0.]].to_vec();
    let p = Panel::outline(&[l]).unwrap();
    let d = Design { fill: Some("vine".into()), border: vec!["line".into()], line: 0.0011, size: 0.045, ..Default::default() };
    let inked = |d: &Design, a: f32, b: f32| {
        let drawn = draw(&of(d, &p, 1., 1., Is::Main).unwrap(), &p, 0.0003);
        (0..4000).filter(|i| drawn.off([(i % 40) as f32 / 39. * 0.02 - 0.01, a + (b - a) * (i / 40) as f32 / 99.]) < 0.).count() as f32 / 4000.
    };
    assert!(inked(&d, 0.03, 0.2) > 0.1 && inked(&d, 0.4, 0.75) == 0., "{} by the guard, {} above", inked(&d, 0.03, 0.2), inked(&d, 0.4, 0.75));
    let all = Design { every: true, ..d };
    assert!(inked(&all, 0.4, 0.75) > 0.05, "all of it when that is asked for");
}

/// The colour of its picture at places on the front of a panel.
fn colours(b: &Built) -> Vec<[f32; 3]> {
    let f = &b.finished;
    let m = &f.mesh;
    let (side, px) = pixels(f.maps.as_ref().unwrap().get(Kind::Color).unwrap()).unwrap();
    let uv = m.v2s("uv").unwrap();
    let mut out = Vec::new();
    for t in (0..m.faces()).filter(|t| m.face_normal(*t)[1] < -0.99 && m.face_area(*t) > 1e-4) {
        for i in 0..90 { for j in 0..90 - i {
            let k = [(i as f32 + 0.33) / 90., (j as f32 + 0.33) / 90.];
            let k = [1. - k[0] - k[1], k[0], k[1]];
            let u: [f32; 2] = std::array::from_fn(|a| (0..3).map(|c| uv[t * 3 + c][a] * k[c]).sum());
            out.push(px[((1. - u[1]) * side as f32) as usize * side + (u[0] * side as f32) as usize].map(|x| f32::from(x) / 255.));
        } }
    }
    out
}

/// Engraving cut in, with no metal said, is the thing's own metal with black grooves; inlaid is gold.
#[test]
fn what_is_cut_in_is_black_and_not_gold() {
    let of = |how: &str| colours(&built(&format!("a = Asset(\"P\")\na.add(solid.box((.3, .02, .4), at=(0, 0, .2), bev=.003), \"Steel\")\na.texture({{\"Steel\": tex.mat(tex.layer(color=\"#c9ccd0\", rough=.3, metal=1)).add(tex.engrave(border=[\"line\", \"beads\"], centre=\"sun\", size=.05, line=.003, wide=.016, how=\"{how}\"))}}, size=1024)\na.done(\"mesh\")")));
    let share = |c: &[[f32; 3]], is: &dyn Fn(&[f32; 3]) -> bool| c.iter().filter(|x| is(x)).count() as f32 / c.len() as f32;
    let yellow = |c: &[f32; 3]| c[0] - c[2] > 0.15;
    let black = |c: &[f32; 3]| c[0] < 0.4;
    let (cut, laid) = (of("cut"), of("inlaid"));
    assert!(share(&cut, &yellow) < 0.01 && share(&laid, &yellow) > 0.1, "{} of the cut one is yellow, {} of the inlaid", share(&cut, &yellow), share(&laid, &yellow));
    assert!(share(&cut, &black) > 0.04, "its grooves are not dark: {}", share(&cut, &black));
}

/// Where paint is gone from steel, bright metal shows with a rim of red primer round it.
#[test]
fn paint_chips_to_its_primer_and_to_metal() {
    let b = built("a = Asset(\"P\")\na.add(solid.box((.3, .02, .4), at=(0, 0, .2), bev=.003), \"Paint\")\na.texture({\"Paint\": tex.like(\"paint\", color=\"#5b6b4a\", wear=.8)}, size=1024)\na.done(\"mesh\")");
    let c = colours(&b);
    let share = |is: &dyn Fn(&[f32; 3]) -> bool| c.iter().filter(|x| is(x)).count() as f32 / c.len() as f32;
    let (green, red, bare) = (share(&|x| x[1] > x[0] + 0.02 && x[1] > x[2] + 0.02), share(&|x| x[0] > x[1] + 0.10 && x[0] > x[2] + 0.12), metal(&b).iter().filter(|p| p.2 > 0.8).count());
    assert!(green > 0.5, "{green} of it is still painted");
    assert!(red > 0.002 && red < 0.25, "{red} of it is primer");
    assert!(bare > 50, "no bare metal in its chips");
}

//! Cloth sewn in folds: pleats, gathers, ruffles, tiers and puffs, on a body and in its clips.

use relay_art::cloth::{crossings, fall_of, sew};
use relay_art::engine::Engine;
use relay_art::recipe::{Cut, Shape};
use relay_art::rig::Figure;
use relay_mesh::math::{len, sub, V3};
use std::sync::Arc;

const MAN: &str = "f = Figure('SK_Man')\nf.human(masc=.1, height=1.75, tris=9000)\n";

fn made(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().next().unwrap().figure
}

fn fault(text: &str) -> String {
    let e = Engine::default();
    e.recipe("t.star", text).and_then(|r| e.figures(None, &r, &[])).err().unwrap_or_else(|| panic!("should fail: {text}")).to_string()
}

/// The parts a recipe puts on, before anything is made of them.
fn parts(text: &str) -> Vec<Shape> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    r.figures[0].parts.iter().map(|p| p.part.shape.clone()).collect()
}

fn laid(s: &Shape) -> relay_art::cloth::pattern::Pattern {
    let f = sew::sewn(fall_of(s).expect("cloth"), &Default::default()).unwrap_or_else(|e| panic!("{e}"));
    let Cut::Sewn(own) = &fall_of(s).unwrap().cut else { panic!("sewn") };
    let at = relay_art::cloth::crossed(&f.pattern.at, &f.pattern.tris, 0.05);
    assert_eq!(f.said.crossings, 0, "{:?} {} {} m: {:.3?}", own.along, own.folds, own.h, &at[..at.len().min(12)]);
    f.pattern
}

fn line(p: &relay_art::cloth::pattern::Pattern, name: &str) -> f64 {
    let (_, l, closed) = p.lines.iter().find(|l| l.0 == name).unwrap_or_else(|| panic!("no {name}"));
    let at = |i: usize| p.at[l[i % l.len()] as usize];
    (0..l.len() - usize::from(!closed)).map(|i| (0..3).map(|k| (at(i + 1)[k] - at(i)[k]).powi(2)).sum::<f64>().sqrt()).sum()
}

#[test]
fn every_kind_of_fold_lies_in_layers_that_do_not_cross() {
    for folds in ["knife", "box", "inverted", "accordion", "gathered", "flounce", "draped", "flat"] {
        for on in ["cloth.skirt(.45, on=f", "cloth.frill('neck', h=.05, on=f", "cloth.frill('wrist', h=.05, on=f"] {
            let p = &parts(&format!("{MAN}f.add({on}, folds='{folds}'), 'Red')\nf.done()"))[0];
            let p = laid(p);
            // As much cloth goes round its hem as was cut, whatever way it is folded there.
            let (_, hem, _) = p.lines.iter().find(|l| l.0 == "hem").unwrap();
            assert!(hem.len() > 40, "{on} {folds}: {} points", hem.len());
            if folds == "gathered" && on.contains("skirt") { assert!(line(&p, "hem") > 1.35, "{} m", line(&p, "hem")) }
        }
    }
}

/// Past the end of a shoulder folds run far to the side from one row to the next, and there the rows lie closer.
#[test]
fn a_gathered_collar_that_reaches_the_shoulders_does_not_cross_itself() {
    for (body, h) in [("masc=.9, height=1.8", 0.06), ("masc=.1, height=1.75", 0.05)] {
        laid(&parts(&format!("f = Figure('SK_Man')\nf.human({body}, tris=9000)\nf.add(cloth.frill('neck', h={h}, on=f, folds='gathered'), 'Red')\nf.done()"))[0]);
    }
}

#[test]
fn tiers_lie_one_over_the_other_and_come_out_the_same_each_time() {
    let text = format!("{MAN}f.add(cloth.drape('waist', 1., on=f, tiers=4), 'Veil')\nf.add(cloth.puff(on=f), 'White')\nf.done()");
    let (a, b) = (parts(&text), parts(&text));
    for (a, b) in a.iter().zip(&b) {
        let (a, b) = (laid(a), laid(b));
        assert_eq!((a.at, a.tris, a.flat), (b.at, b.tris, b.flat));
    }
    let hems = laid(&a[0]).lines.iter().filter(|l| l.0 == "hem").count();
    assert_eq!(hems, 4);
}

#[test]
fn a_ruffle_sits_on_the_edge_it_is_sewn_to_on_both_sides() {
    let p = parts(&format!("{MAN}s = cloth.wear('tshirt', on=f)\nf.add(s, 'Red')\nf.add(s.frill('cuff', h=.04), 'White')\nf.done()"));
    let p = laid(&p[1]);
    let out = |side: f64| p.at.iter().filter(|v| v[0] * side > 0.).count();
    assert!(out(1.) > 500 && out(-1.) > 500, "one on each arm: {} and {}", out(1.), out(-1.));
}

#[test]
fn pleats_stay_beside_each_other_as_she_walks() {
    let f = made(&format!("{MAN}f.add(cloth.skirt(.45, on=f), 'Red', swing=1)\nf.done()\nf.clip('Walk', loop=True).walk(1.4)"));
    assert_eq!(f.cloth[0].crossings, 0);
    let m = &f.mesh;
    let part = m.u32s("swing").expect("it swings");
    let tris: Vec<[u32; 3]> = m.tris().zip(part).filter(|(_, p)| **p > 0).map(|(t, _)| t).collect();
    let seen = |at: &[V3]| crossings(&at.iter().map(|p| p.map(f64::from)).collect::<Vec<_>>(), &tris, 0.05);
    let rest = seen(&m.positions);
    let c = &f.clips[0];
    let mut moved = 0f32;
    for p in c.frames.iter().step_by(6) {
        let at = f.posed(p, &[]);
        let n = seen(&at);
        assert!(n <= rest + tris.len() / 200, "{n} of {} cross in stride, {rest} at rest", tris.len());
        moved = tris.iter().flatten().map(|v| len(sub(at[*v as usize], m.positions[*v as usize]))).fold(moved, f32::max);
    }
    assert!(moved > 0.05, "it swings: {moved} m");
}

#[test]
fn what_is_wrong_is_said_in_words_and_where() {
    let e = fault(&format!("{MAN}f.add(cloth.skirt(.45, on=f, folds='nife'), 'Red')\nf.done()"));
    assert!(e.contains("knife") && e.contains('3'), "{e}");
    let e = fault(&format!("{MAN}f.add(cloth.frill('waste', on=f), 'Red')\nf.done()"));
    assert!(e.contains("waist"), "{e}");
    // A number that would ask for millions of points asks for none.
    let e = fault(&format!("{MAN}f.add(cloth.skirt(1., on=f, wide=.0004, full=5), 'Red')\nf.done()"));
    assert!(e.contains("wide"), "{e}");
    let e = fault(&format!("{MAN}f.add(cloth.skirt(40, on=f), 'Red')\nf.done()"));
    assert!(e.contains("from 0.004 to 4"), "{e}");
}

#[test]
fn stars_go_one_to_a_pleat_and_a_ribbon_follows_the_folds() {
    let text = |more: &str| format!("{MAN}s = cloth.skirt(.42, on=f, wide=.04)\nf.add(s, 'Red', swing=1)\n{more}f.done()\nf.clip('Walk', loop=True).walk(1.4)");
    let f = made(&text("f.add(s.row('star4', size=.03, up=.03), 'White')\nf.add(s.ribbon('hem', w=.008, up=.01), 'Gold')\nf.add(s.row(solid.ball(.004), 'band', every=.05, up=.012), 'Stud')\n"));
    let of = |name: &str| { let k = f.parts.iter().position(|p| p == name).unwrap_or_else(|| panic!("{:?}", f.parts)) as u32; let p = f.mesh.u32s("part").unwrap(); f.mesh.tris().enumerate().filter(|(t, _)| p[*t] == k).map(|(_, v)| v).collect::<Vec<_>>() };
    let (red, white, gold) = (of("Red"), of("White"), of("Gold"));
    let folds = laid(&parts(&text(""))[0]).faces.len();
    assert!(folds > 10, "{folds} pleats");
    // Each star is one piece: its top shares its outline with its wall.
    let mut up: std::collections::HashMap<[i32; 3], [i32; 3]> = Default::default();
    let key = |v: u32| f.mesh.positions[v as usize].map(|x| (x * 2e4).round() as i32);
    fn root(up: &mut std::collections::HashMap<[i32; 3], [i32; 3]>, mut k: [i32; 3]) -> [i32; 3] { while let Some(n) = up.get(&k).filter(|n| **n != k) { k = *n } up.entry(k).or_insert(k); k }
    for t in &white { let a = root(&mut up, key(t[0])); for v in &t[1..] { let b = root(&mut up, key(*v)); if b != a { up.insert(b, a); } } }
    let pieces = up.iter().filter(|(k, v)| k == v).count();
    assert_eq!(pieces, folds, "one on each pleat");
    // They stay on the cloth in stride, each point as near to it as at rest.
    let c = &f.clips[0];
    for p in c.frames.iter().step_by(9) {
        let at = f.posed(p, &[]);
        let tree = relay_mesh::bvh::Bvh::new(red.iter().map(|t| t.map(|v| at[v as usize])).collect());
        for v in white.iter().chain(&gold).flatten() {
            let d = tree.nearest(at[*v as usize], 1.).unwrap().0;
            assert!(d < 0.004, "{d} m off the cloth");
        }
    }
    let e = fault(&text("f.add(s.row('star5'), 'White')\n"));
    assert!(e.contains("star4") || e.contains("did you mean"), "{e}");
}

/// On a grid wider than cloth hangs off the body, the outside went through a shirt into the air under it, and the skirt over it had no waist.
#[test]
fn a_skirt_goes_over_a_shirt_that_stands_off_the_belly() {
    let f = made("f = Figure('SK_A')\nf.human(tris=4000, masc=.6, muscle=.5)\nf.twist()\nf.add(cloth.wear('tshirt', on=f, sleeve=.5, step=.03), 'Top')\nf.add(cloth.wear('skirt', on=f, step=.03), 'Wool')\nf.done()\n");
    assert!(f.mats.iter().any(|m| m == "Wool"));
}

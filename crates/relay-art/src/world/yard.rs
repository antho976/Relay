//! What stands about where people work: sacks, a hand cart; and goods, a heap of such things put together as somebody
//! puts them down against a wall: what is large at the back, small things before it and on top.

use super::kit::{Cut, Works, BOARD};
use super::prop::Prop;
use crate::model::Dice;
use crate::tex::noise;
use relay_mesh::math::{Xf, D3};
use std::f64::consts::TAU;

/// A sack of something, tied at its neck: it stands, and its weight has gone to its foot.
pub(super) fn sack(w: &mut Works, s: &Prop) {
    let [x, y, h] = s.size;
    let (seg, rows) = ([96, 28, 14, 8][w.level.min(3) as usize], [72, 15, 8, 5][w.level.min(3) as usize]);
    let seed = s.seed as u32;
    let n = |p: [f64; 3], k: u32| noise::smooth(p.map(|v| v as f32), seed ^ k, [0; 3]) as f64;
    let lean = [w.d.from(-0.10, 0.10) * h, w.d.from(-0.10, 0.10) * h];
    let tie = 0.88;
    // Out from its middle at a share of its height: a belly, a neck drawn together, and the cloth that stands over the string.
    let prof = |t: f64| if t < tie { let u = t / tie; (1. - (2. * u - 0.62).abs().powf(2.6) * 0.30).max(0.) * (1. - ((u - 0.70).max(0.) / 0.30).powi(2) * 0.72) } else { 0.17 + ((t - tie) / (1. - tie)).sqrt() * 0.26 };
    let mut line: Vec<[f64; 2]> = vec![[0., 0.012 * h]];
    line.extend((0..=rows).map(|j| { let t = j as f64 / rows as f64; [prof(t).max(0.05), t * h] }));
    line.push([0., h * 0.95]);
    let map = move |p: D3| {
        let t = (p[2] / h).clamp(0., 1.);
        [p[0] * x / 2. + lean[0] * t * t, p[1] * y / 2. + lean[1] * t * t, p[2]]
    };
    w.parts[0].soft = true;
    w.turned(0, &line, seg << w.level, &|a, i| {
        let t = line[i][1] / h;
        // Folds run down from the string and die out in the belly; what is in it pushes out here and there.
        // Cloth drawn together by a string lies in sharp pleats, deep at the string and each as far down as it likes; over it they stand open.
        let ways = a * 11. + 2.6 * n([a.cos() * 1.3, a.sin() * 1.3, 0.], 1) + 0.8 * n([a.cos() * 2., a.sin() * 2., t * 3.], 8);
        let down = 0.42 + 0.30 * n([a.cos() * 1.7, a.sin() * 1.7, 3.], 9);
        let fold = if t < tie { (1. - (tie - t) / down).clamp(0., 1.).powf(1.4) * 0.24 } else { 0.30 } * (1. - 2. * (ways * 0.5).sin().abs().powf(0.6));
        // And it is creased all over, finer than it is folded.
        let crease = 0.045 * (0.35 - (n([a.cos() * 5., a.sin() * 5., t * 7.], 11) * 2.4).abs()) + 0.022 * (0.35 - (n([a.cos() * 11., a.sin() * 11., t * 15.], 12) * 2.4).abs());
        // It has sat down on itself: rolls of slack cloth go part of the way round it, sharp above and round below, most of them low.
        let round = [a.cos() * 1.1, a.sin() * 1.1, 0.];
        let q = (t * 5.2 + 1.5 * n(round, 5)).rem_euclid(1.);
        let slack = (0.55 + 0.9 * n([a.cos() * 1.9, a.sin() * 1.9, t * 2.], 6)).clamp(0., 1.) * (1. - (t / tie).powi(2)).max(0.) * (t * 9.).min(1.);
        let roll = 0.075 * slack * (if q < 0.72 { (q / 0.72 * std::f64::consts::PI * 0.5).sin() } else { 1. - (q - 0.72) / 0.28 } - 0.5);
        1. + fold + roll + crease * (t * 12.).min(1.) + 0.15 * n([a.cos() * 1.5, a.sin() * 1.5, t * 2.4], 2) + 0.05 * n([a.cos() * 4., a.sin() * 4., t * 6.], 3)
    }, &map);
    w.parts[0].soft = false;
    let r = 0.215;
    w.turned(1, &[[r - 0.02, h * tie - 0.012], [r + 0.03, h * tie - 0.010], [r + 0.03, h * tie + 0.010], [r - 0.02, h * tie + 0.012]], 16, &|_, _| 1., &map);
}

/// A hand cart with two wheels, let down on its shafts.
pub(super) fn cart(w: &mut Works, s: &Prop) {
    let [wide, long, high] = s.size;
    let old = Cut { knock: 0.05 + 0.2 * s.age, ..BOARD };
    let run = Cut { grain: 1, ..old };
    let bar = Cut { bevel: 0.003, rough: 0.001, bulge: 0., grain: 0, knock: 0. };
    let r = high * 0.46;
    let bed = long * 0.56;
    // It lies on its shafts' ends: turned about its axle till they touch the ground.
    let front = long - bed * 0.45;
    let tilt = ((r + 0.06) / front).atan();
    let (sn, cs) = tilt.sin_cos();
    let map = move |p: D3| [p[0], p[1] * cs + p[2] * sn, r - -p[1] * sn + p[2] * cs];
    let n = (bed / 0.16).round().max(3.) as usize;
    let half = wide / 2. - 0.12;
    // Along -y are its shafts. The boards of its bed lie across two beams that go on as shafts.
    for x in [-half + 0.07, half - 0.07] { w.block(0, [x - 0.032, -front, 0.02], [x + 0.032, bed * 0.55, 0.085], &Cut { grain: 1, ..old }, &map) }
    for i in 0..n { let (a, b) = (-bed * 0.45 + bed * i as f64 / n as f64, -bed * 0.45 + bed * (i + 1) as f64 / n as f64); let up = w.d.from(0., 0.004); w.block(0, [-half, a + 0.003, 0.085], [half, b - 0.003, 0.108 + up], &old, &map) }
    for e in [-1., 1.] {
        for z in [0.17, 0.31] { w.block(0, [e * half - 0.012, -bed * 0.45, z], [e * half + 0.012, bed * 0.55, z + 0.10], &run, &map) }
        for k in 0..4 { let y = -bed * 0.42 + bed * 0.94 * k as f64 / 3.; w.block(0, [e * (half - 0.032) - 0.018, y - 0.022, 0.09], [e * (half - 0.032) + 0.018, y + 0.022, 0.43], &Cut { grain: 2, ..old }, &map) }
    }
    for z in [0.17, 0.31] { w.block(0, [-half, bed * 0.55 - 0.024, z], [half, bed * 0.55, z + 0.10], &old, &map) }
    w.block(1, [-wide / 2. + 0.01, -0.016, -0.016], [wide / 2. - 0.01, 0.016, 0.016], &bar, &map);
    for e in [-1., 1.] {
        let x = e * (wide / 2. - 0.06);
        let turn = w.d.from(0., TAU);
        // Its wheel, round the axle: a rim in an iron tyre, spokes into a hub.
        let side = move |p: D3| { let (s, c) = turn.sin_cos(); [x + p[2], p[0] * c - p[1] * s, r + p[0] * s + p[1] * c] };
        let seg = 40;
        w.turned(0, &[[r - 0.085, -0.024], [r - 0.012, -0.027], [r - 0.012, 0.027], [r - 0.085, 0.024], [r - 0.085, -0.024]], seg, &|_, _| 1., &side);
        w.turned(1, &[[r - 0.013, -0.029], [r - 0.001, -0.029], [r - 0.001, 0.029], [r - 0.013, 0.029]], seg, &|_, _| 1., &side);
        w.turned(0, &[[0., -0.085], [0.045, -0.085], [0.066, -0.03], [0.066, 0.03], [0.045, 0.085], [0., 0.085]], 14, &|_, _| 1., &side);
        w.turned(1, &[[0.050, -0.070], [0.056, -0.068], [0.056, -0.050], [0.050, -0.048]], 14, &|_, _| 1., &side);
        let k = 10;
        for i in 0..k {
            let (s, c) = (TAU * i as f64 / k as f64).sin_cos();
            let spoke = move |p: D3| side([p[2] * c - p[0] * s, p[2] * s + p[0] * c, p[1]]);
            w.block(0, [-0.017, -0.013, 0.05], [0.017, 0.013, r - 0.07], &Cut { grain: 2, ..old }, &spoke);
        }
    }
}

/// Things put down against a wall that is y = 0, from x = -width/2 on: each with where it stands. What is large comes
/// first, at the back; before it and on top of it what is small.
pub fn goods([wide, deep, high]: D3, seed: u64) -> Vec<(Prop, Xf)> {
    let mut d = Dice::new(seed, 0x600D);
    let mut out: Vec<(Prop, Xf)> = Vec::new();
    let thing = |d: &mut Dice, what: &str| -> Prop {
        let (kind, size) = match what {
            "barrel" => { let r = d.about(0.58, 0.12); ("", [r, r, r * d.from(1.4, 1.55)]) }
            "keg" => { let r = d.about(0.36, 0.10); ("", [r, r, r * 1.4]) }
            "crate" => ("", [d.about(0.72, 0.15), d.about(0.55, 0.10), d.about(0.50, 0.15)]),
            "box" => ("", [d.about(0.46, 0.12), d.about(0.36, 0.10), d.about(0.28, 0.15)]),
            "sack" => ("", [d.about(0.46, 0.10), d.about(0.40, 0.10), d.about(0.62, 0.12)]),
            "bucket" => { let r = d.about(0.30, 0.08); ("", [r, r, r * 1.1]) }
            _ => { let r = d.about(0.32, 0.15); ("jar", [r, r, r * 1.2]) }
        };
        let what = match what { "keg" => "barrel", "box" => "crate", "jar" => "pot", w => w };
        Prop { what: what.into(), kind: kind.into(), size, seed: (d.next() * 1e9) as u64, age: d.from(0.15, 0.4) }
    };
    let pick = |d: &mut Dice, of: &[&'static str]| of[(d.next() * of.len() as f64) as usize % of.len()];
    let mut x = -wide / 2.;
    let mut before: Vec<[f64; 3]> = Vec::new();
    // The back row. A gap now and then, so it is a heap and no shelf.
    let mut last = "";
    while x < wide / 2. - 0.3 {
        let mut what = pick(&mut d, &["barrel", "crate", "sack", "crate", "barrel", "sack", "jar"]);
        if what == last && d.next() < 0.6 { what = if what == "crate" { "barrel" } else { "crate" } }
        last = what;
        let p = thing(&mut d, what);
        let [w, l, h] = p.size;
        if x + w > wide / 2. + 0.05 { break }
        let (cx, cy) = (x + w / 2., -l / 2. - d.from(0.03, 0.10));
        let turn = if what == "crate" { d.from(-7., 7.) } else { d.from(0., 360.) };
        if what == "crate" {
            // One on another, if there is room for it, or a small thing.
            let top = pick(&mut d, &["box", "crate", "jar", "sack", "", ""]);
            if !top.is_empty() {
                let q = thing(&mut d, top);
                if h + q.size[2] < high { let at = [cx + d.from(-0.08, 0.08), cy + d.from(-0.03, 0.03), h - 0.004]; let a = if matches!(top, "crate" | "box") { d.from(-16., 16.) } else { d.from(0., 360.) }; out.push((q, Xf::at_rot(at, [0., 0., a]))) }
            }
        }
        out.push((p, Xf::at_rot([cx, cy, 0.], [0., 0., turn])));
        before.push([cx, cy - l / 2., w]);
        x += w + d.from(0.015, 0.09) + if d.next() < 0.18 { d.from(0.2, 0.5) } else { 0. };
    }
    // Before it, here and there.
    for [cx, y, w] in before {
        if d.next() > 0.55 { continue }
        let what = pick(&mut d, &["sack", "bucket", "keg", "jar", "box", "sack"]);
        let p = thing(&mut d, what);
        if -y + p.size[1] > deep || p.size[0] > w * 1.35 { continue }
        let at = [cx + d.from(-0.10, 0.10), y - p.size[1] / 2. - d.from(0.04, 0.14), 0.];
        out.push((p, Xf::at_rot(at, [0., 0., d.from(0., 360.)])));
    }
    out
}

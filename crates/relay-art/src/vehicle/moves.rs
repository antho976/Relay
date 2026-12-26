//! What a vehicle does by itself: ready clips that turn its wheels, open what opens, steer, row, brace the yards.

use super::rig::Rig;
use super::shell::{cross, dot, sub, Frame, P};
use crate::recipe::{Act, ClipRecipe, Ease, FaceShape, KeyAt, NoSpan, Span, Spot};

struct Clips<'a> { rig: &'a Rig, out: Vec<ClipRecipe>, span: Span }

/// A turn by degrees about a line, as turns about x, then y, then z.
fn about(a: P, deg: f64) -> P {
    let f = Frame::along([0.; 3], a, [0.31, 0.92, 0.23]);
    let g = f.turn(2, deg);
    // The columns of what brings `f` to `g`.
    let m = |v: P| { let k = [f.x, f.y, f.z].map(|x| x[0] * v[0] + x[1] * v[1] + x[2] * v[2]); g.dir(k) };
    let (x, y, z) = (m([1., 0., 0.]), m([0., 1., 0.]), m([0., 0., 1.]));
    [y[2].atan2(z[2]), (-x[2]).clamp(-1., 1.).asin(), x[1].atan2(x[0])].map(f64::to_degrees)
}

impl Clips<'_> {
    fn clip(&mut self, name: &str, seconds: f64, looped: bool) { self.out.push(ClipRecipe { name: name.into(), seconds: Some(seconds), fps: 30., looped, acts: vec![], span: self.span.clone() }) }
    fn keys(&mut self, bone: &str, keys: Vec<KeyAt>) {
        if !self.rig.bones.iter().any(|b| b.name == bone) { return }
        self.out.last_mut().expect("a clip").acts.push((Act::Key { bone: bone.into(), keys, add: false }, NoSpan(self.span.clone())));
    }
    /// Turned about its own hinge: (seconds, degrees).
    fn turn(&mut self, bone: &str, at: &[(f64, f64)], ease: Ease) {
        let Some(b) = self.rig.bones.iter().find(|b| b.name == bone) else { return };
        let a = b.about;
        self.keys(bone, at.iter().map(|(t, d)| KeyAt { t: *t, rot: Some(about(a, *d)), at: None, ease }).collect());
    }
    /// The same on both sides, mirrored.
    fn both(&mut self, bone: &str, at: &[(f64, f64)], ease: Ease) {
        self.turn(&format!("{bone}_l"), at, ease);
        // Its hinge is the mirror image already, so that the same number opens it.
        self.turn(&format!("{bone}_r"), at, ease);
    }
    fn spin(&mut self, bone: &str, seconds: f64, times: f64) {
        let n = (times.abs() * 4.).ceil() as usize;
        self.turn(bone, &(0..=n).map(|i| (seconds * i as f64 / n as f64, 360. * times * i as f64 / n as f64)).collect::<Vec<_>>(), Ease::Linear);
    }
    fn shift(&mut self, bone: &str, at: &[(f64, P)]) { self.keys(bone, at.iter().map(|(t, p)| KeyAt { t: *t, rot: None, at: Some(*p), ease: Ease::Smooth }).collect()) }
    fn rock(&mut self, bone: &str, at: &[(f64, P, P)]) { self.keys(bone, at.iter().map(|(t, r, p)| KeyAt { t: *t, rot: Some(*r), at: Some(*p), ease: Ease::Smooth }).collect()) }
    fn face(&mut self, name: &str, at: &[(f64, f64)]) {
        if !self.rig.pulls.iter().any(|p| p.0 == name) { return }
        self.out.last_mut().expect("a clip").acts.push((Act::Face { name: name.into(), keys: at.to_vec() }, NoSpan(self.span.clone())));
    }
    fn wheels(&self) -> Vec<String> { self.rig.bones.iter().filter(|b| b.name.starts_with("wheel_")).map(|b| b.name.clone()).collect() }
    fn hubs(&self) -> Vec<String> { self.rig.bones.iter().filter(|b| b.name.starts_with("hub_")).map(|b| b.name.clone()).collect() }

    fn rolls(&mut self, body: f64) {
        self.clip("drive", 2., true);
        for w in self.wheels() { self.spin(&w, 2., 3.) }
        // Each wheel goes over its own bumps, and the body answers late and less.
        for (i, h) in self.hubs().into_iter().enumerate() {
            let (a, k) = ((i * 7 % 5) as f64 * 0.21, 0.016 * body);
            let at = |t: f64| k * ((t + a) * std::f64::consts::TAU).sin() * 0.6 + k * 0.4 * ((t * 2. + a * 3.) * std::f64::consts::TAU).sin();
            self.shift(&h, &(0..=10).map(|j| { let t = j as f64 / 5.; (t, [0., 0., at(t)]) }).collect::<Vec<_>>());
        }
        self.rock("chassis", &[(0., [0., 0., 0.], [0., 0., 0.]), (0.5, [0.25 * body, 0.35 * body, 0.], [0., 0., 0.006 * body]), (1., [-0.15 * body, 0.1, 0.], [0., 0., -0.004 * body]), (1.5, [0.1, -0.35 * body, 0.], [0., 0., 0.005 * body]), (2., [0., 0., 0.], [0., 0., 0.])]);
        // Pressed down on its springs and up again, its wheels staying on the ground.
        self.clip("suspension", 2., true);
        let deep = 0.065 * body.min(1.2);
        let at: Vec<(f64, f64)> = vec![(0., 0.), (0.5, deep), (1., 0.), (1.5, -0.8 * deep), (2., 0.)];
        self.rock("chassis", &at.iter().map(|(t, z)| (*t, [0.; 3], [0., 0., -z])).collect::<Vec<_>>());
        for h in self.hubs() { self.shift(&h, &at.iter().map(|(t, z)| (*t, [0., 0., *z])).collect::<Vec<_>>()) }
        for a in ["front_l", "front_r", "rear_l", "rear_r"] { self.push(&format!("arm_{a}"), &at.iter().map(|(t, z)| (*t, -(z / 0.355).asin().to_degrees())).collect::<Vec<_>>()) }
        self.clip("steer", 3., true);
        let steer = [(0., 0.), (0.7, 30.), (1.0, 30.), (2.1, -30.), (2.4, -30.), (3., 0.)];
        self.both("hub_front", &steer, Ease::Smooth);
        if self.rig.bones.iter().any(|b| b.name == "hub_middle_l") { self.both("hub_middle", &steer.map(|(t, d)| (t, d * 0.55)), Ease::Smooth) }
        self.turn("steering", &steer.map(|(t, d)| (t, -d * 9.)), Ease::Smooth);
    }
    /// Something that rams push, and the rams with it: each barrel aimed at where its rod's eye is, each rod at its barrel's.
    fn rams(&mut self, bone: &str, at: &[(f64, f64)]) -> bool {
        let find = |n: &str| self.rig.bones.iter().find(|b| b.name == n).cloned();
        let Some(m) = find(bone) else { return false };
        let all: Vec<_> = self.rig.bones.iter().filter_map(|b| { let tag = b.name.strip_prefix(&format!("ram_{bone}_"))?; Some((b.clone(), find(&format!("rod_{bone}_{tag}"))?)) }).collect();
        if all.is_empty() { return false }
        let hinge = Frame::along(m.at, m.about, [0.31, 0.92, 0.23]);
        let turned = |p: P, d: f64| { let g = hinge.turn(2, d); let o = sub(p, hinge.o); g.of([dot(o, hinge.x), dot(o, hinge.y), dot(o, hinge.z)]) };
        let angle = |a: P, b: P| dot(cross(a, b), hinge.z).atan2(dot(a, b)).to_degrees();
        // As the eased turn goes, in steps small enough that all three stay in one line.
        let times: Vec<(f64, f64)> = at.windows(2).flat_map(|w| (0..10).map(move |i| { let t = i as f64 / 10.; (w[0].0 + (w[1].0 - w[0].0) * t, w[0].1 + (w[1].1 - w[0].1) * t * t * (3. - 2. * t)) })).chain([at[at.len() - 1]]).collect();
        self.turn(bone, &times, Ease::Linear);
        for (barrel, rod) in all {
            let (from, to) = (barrel.at, sub(rod.at, barrel.at));
            let up: Vec<(f64, f64)> = times.iter().map(|(t, d)| (*t, angle(to, sub(turned(rod.at, *d), from)))).collect();
            self.turn(&barrel.name, &up, Ease::Linear);
            self.turn(&rod.name, &up.iter().zip(&times).map(|(u, d)| (u.0, u.1 - d.1)).collect::<Vec<_>>(), Ease::Linear);
        }
        true
    }
    fn push(&mut self, bone: &str, at: &[(f64, f64)]) { if !self.rams(bone, at) { self.turn(bone, at, Ease::Smooth) } }
    fn opens(&mut self, name: &str, seconds: f64, what: &[(&str, f64)]) {
        self.clip(name, seconds, false);
        for (b, d) in what { self.push(b, &[(0., 0.), (seconds * 0.75, d * 1.04), (seconds, *d)]) }
    }
}

pub fn clips(rig: &Rig, kind: &str, span: Span) -> Vec<ClipRecipe> {
    let mut k = Clips { rig, out: vec![], span };
    match kind {
        "car" | "pickup" => {
            k.rolls(1.);
            k.opens("open_doors", 1.2, &[("door_front_l", -62.), ("door_front_r", -62.), ("door_rear_l", -60.), ("door_rear_r", -60.)]);
            k.opens("open_bonnet", 1.4, &[("bonnet", -52.)]);
            k.opens("open_tailgate", 1.4, &[("tailgate", if kind == "car" { 78. } else { -92. })]);
        }
        "truck" => {
            k.rolls(1.3);
            k.opens("open_doors", 1.3, &[("door_l", -66.), ("door_r", -66.)]);
            k.opens("open_cargo", 2.4, &[("cargo_door_l", 178.), ("cargo_door_r", 178.)]);
            k.opens("tip_cab", 3., &[("cab", 48.)]);
        }
        "armoured" => {
            k.rolls(0.8);
            k.clip("aim", 4., true);
            k.turn("turret", &[(0., 0.), (1.2, 48.), (2., 48.), (3.2, -35.), (4., 0.)], Ease::Smooth);
            k.turn("gun", &[(0., 0.), (1.2, -14.), (2., -14.), (3.2, 6.), (4., 0.)], Ease::Smooth);
            k.opens("open_hatches", 1.6, &[("hatch_commander", -112.), ("hatch_driver", -112.), ("hatch_front", -112.), ("hatch_rear_l", 104.), ("hatch_rear_r", -104.)]);
            k.opens("lower_ramp", 2.6, &[("ramp", -135.)]);
        }
        "motorbike" => {
            k.clip("drive", 2., true);
            k.spin("wheel_front", 2., 3.);
            k.spin("wheel_rear", 2., 3.);
            k.shift("slider", &[(0., [0., 0., 0.]), (0.5, [0., 0.008, 0.022]), (1., [0., 0., -0.004]), (1.5, [0., 0.005, 0.014]), (2., [0., 0., 0.])]);
            k.push("swingarm", &[(0., 0.), (0.6, 1.6), (1.1, -0.6), (1.6, 1.1), (2., 0.)]);
            k.turn("stand", &[(0., -72.), (2., -72.)], Ease::Hold);
            // Both ends of it pressed down as far as they go, and up.
            k.clip("suspension", 2., true);
            k.shift("slider", &[(0., [0., 0., 0.]), (0.5, [0., 0.029, 0.072]), (1., [0., 0., 0.]), (1.5, [0., -0.012, -0.030]), (2., [0., 0., 0.])]);
            k.push("swingarm", &[(0., 0.), (0.5, 8.7), (1., 0.), (1.5, -3.6), (2., 0.)]);
            k.turn("stand", &[(0., -72.), (2., -72.)], Ease::Hold);
            k.rock("chassis", &[(0., [0.; 3], [0.; 3]), (0.5, [0.; 3], [0., 0., -0.072]), (1., [0.; 3], [0.; 3]), (1.5, [0.; 3], [0., 0., 0.030]), (2., [0.; 3], [0.; 3])]);
            k.clip("steer", 3., true);
            k.turn("fork", &[(0., 0.), (0.8, 24.), (2.2, -24.), (3., 0.)], Ease::Smooth);
            k.opens("raise_stand", 0.7, &[("stand", -72.)]);
        }
        "rowboat" => {
            k.clip("row", 2.4, true);
            // Out of the water and forward, in, a long pull, out again. The lock turns about z and the oar about y.
            for (s, m) in [("l", 1.), ("r", -1.)] {
                k.keys(&format!("rowlock_{s}"), [(0., 34.), (0.7, 34.), (1.6, -30.), (1.85, -32.), (2.4, 34.)].map(|(t, d): (f64, f64)| KeyAt { t, rot: Some([0., 0., -d * m]), at: None, ease: Ease::Smooth }).to_vec());
                k.keys(&format!("oar_{s}"), [(0., -6.), (0.45, 6.), (0.75, 9.), (1.5, 9.), (1.75, -6.), (2.4, -6.)].map(|(t, d): (f64, f64)| KeyAt { t, rot: Some([0., d * m, 0.]), at: None, ease: Ease::Smooth }).to_vec());
            }
            k.rock("hull", &[(0., [0.8, 0., 0.], [0., 0., 0.]), (0.8, [-0.6, 0.4, 0.], [0., -0.02, 0.008]), (1.6, [0.4, -0.4, 0.], [0., 0.02, 0.]), (2.4, [0.8, 0., 0.], [0., 0., 0.])]);
            k.clip("steer", 3., true);
            k.turn("rudder", &[(0., 0.), (0.8, 32.), (2.2, -32.), (3., 0.)], Ease::Smooth);
        }
        "ship" => {
            k.clip("sail", 6., true);
            // Over a swell: her bow up and down again, over and back; the cloth slackens as she rights herself, and fills.
            k.rock("hull", &[(0., [0., 2., 0.], [0., 0., 0.]), (1.5, [2.8, 6.5, 0.], [0., 0., 0.45]), (3., [0., 10., 0.], [0., 0., 0.]), (4.5, [-2.8, 5.5, 0.], [0., 0., -0.45]), (6., [0., 2., 0.], [0., 0., 0.])]);
            k.face("sails_slack", &[(0., 0.9), (0.8, 1.), (3., 0.), (3.6, 0.1), (5.2, 0.55), (6., 0.9)]);
            for (n, o) in [("flags_1", 0.), ("flags_2", 0.25)] { k.face(n, &(0..=48).map(|i| { let t = i as f64 / 8.; (t, 0.5 + 0.5 * ((t + o) * std::f64::consts::TAU).sin()) }).collect::<Vec<_>>()) }
            for (i, m) in ["fore", "main", "mizzen"].iter().enumerate() { for (j, y) in ["lower", "top", "topgallant"].iter().enumerate() { let d = 2. + 0.8 * j as f64; let late = 0.2 * i as f64; k.turn(&format!("yard_{m}_{y}"), &[(0., -d), (1.2 + late, 0.), (3. + late, d), (6., -d)], Ease::Smooth) } }
            for i in 1..=3 { let d = i as f64; k.turn(&format!("jib_{i}"), &[(0., 0.), (1.5, 2. + d), (3., 0.), (4.5, -2.), (6., 0.)], Ease::Smooth) }
            k.turn("spanker", &[(0., 6.), (3., 11.), (6., 6.)], Ease::Smooth);
            k.turn("helm", &[(0., 0.), (1.5, 25.), (3., 0.), (4.5, -25.), (6., 0.)], Ease::Smooth);
            k.turn("rudder", &[(0., 0.), (1.5, 4.), (3., 0.), (4.5, -4.), (6., 0.)], Ease::Smooth);
            k.clip("brace_yards", 6., true);
            for (i, m) in ["fore", "main", "mizzen"].iter().enumerate() { for y in ["lower", "top", "topgallant"] {
                let late = 0.3 * i as f64;
                k.turn(&format!("yard_{m}_{y}"), &[(0., 0.), (1.4 + late, 32.), (2.2 + late, 32.), (4.2 + late, -32.), (6., 0.)], Ease::Smooth);
            } }
            k.turn("spanker", &[(0., 0.), (1.8, -28.), (4.5, 28.), (6., 0.)], Ease::Smooth);
            k.clip("steer", 4., true);
            k.turn("helm", &[(0., 0.), (1., 200.), (2., 0.), (3., -200.), (4., 0.)], Ease::Linear);
            k.turn("rudder", &[(0., 0.), (1., 30.), (2., 0.), (3., -30.), (4., 0.)], Ease::Smooth);
            // The lids go up one after another, and behind each its gun is run out.
            k.clip("open_ports", 3.6, false);
            for i in 1..=7 {
                let t = 0.12 * i as f64;
                k.both(&format!("port_{i}"), &[(0., 0.), (t, 0.), (t + 0.8, -96.), (2., -92.), (3.6, -92.)], Ease::Smooth);
                for (s, m) in [("l", 1.), ("r", -1.)] { k.shift(&format!("gun_{i}_{s}"), &[(0., [0.; 3]), (t + 0.9, [0.; 3]), (t + 2.1, [0.82 * m, 0., 0.]), (t + 2.4, [0.78 * m, 0., 0.]), (3.6, [0.78 * m, 0., 0.])]) }
            }
            k.opens("open_doors", 1.4, &[("cabin_door_l", 85.), ("cabin_door_r", 85.), ("fore_door_l", -85.), ("fore_door_r", -85.)]);
        }
        "hovercraft" => {
            k.clip("drive", 2., true);
            k.spin("propeller_l", 2., 6.);
            k.spin("propeller_r", 2., 6.);
            k.spin("radar", 2., 1.);
            k.rock("hull", &[(0., [0., 0., 0.], [0., 0., 0.]), (0.6, [0.4, 0.5, 0.], [0., 0., 0.02]), (1.3, [-0.3, -0.4, 0.], [0., 0., -0.01]), (2., [0., 0., 0.], [0., 0., 0.])]);
            k.clip("steer", 3., true);
            for s in ["l", "r"] { for i in 1..=3 { k.keys(&format!("vane_{i}_{s}"), [(0., 0.), (0.8, 30.), (2.2, -30.), (3., 0.)].map(|(t, d): (f64, f64)| KeyAt { t, rot: Some([0., 0., d]), at: None, ease: Ease::Smooth }).to_vec()) } }
            k.turn("steering", &[(0., 0.), (0.8, 80.), (2.2, -80.), (3., 0.)], Ease::Smooth);
            k.clip("open_doors", 1.4, false);
            for (n, m) in [("door_l", 1.), ("door_r", -1.)] { k.shift(n, &[(0., [0., 0., 0.]), (0.35, [0.03 * m, 0.02, 0.]), (1.4, [0.03 * m, 0.98, 0.])]) }
        }
        "spaceship" => {
            k.opens("open_canopy", 1.8, &[("canopy", -58.)]);
            k.clip("raise_gear", 2.2, false);
            // Each leg folds back and is drawn up, so that its foot lies inside the skin.
            for n in ["gear_l", "gear_r", "gear_front"] { k.rock(n, &[(0., [0.; 3], [0.; 3]), (1.2, [80., 0., 0.], [0., 0., 0.14]), (1.6, [90., 0., 0.], [0., 0., 0.34])]) }
            for (n, d) in [("gear_door_l", 107.), ("gear_door_r", 107.), ("gear_front_door", 107.)] { k.turn(n, &[(0., 0.), (1.5, 0.), (2.2, d)], Ease::Smooth) }
            k.clip("steer", 4., true);
            for (n, a, c) in [("flap_l", 18., 14.), ("flap_r", -18., 14.)] { k.turn(n, &[(0., 0.), (0.8, a), (1.6, 0.), (2.4, c), (3.2, -c), (4., 0.)], Ease::Smooth) }
            for (n, m) in [("rudder_l", 1.), ("rudder_r", -1.)] { k.turn(n, &[(0., 0.), (0.8, 16. * m), (1.6, 0.), (2.4, 0.), (3.2, -16. * m), (4., 0.)], Ease::Smooth) }
            for n in ["nozzle_l", "nozzle_r"] { k.turn(n, &[(0., 0.), (1.6, 0.), (2.4, 14.), (3.2, -14.), (4., 0.)], Ease::Smooth) }
            k.turn("stick", &[(0., 0.), (1.6, 0.), (2.4, 12.), (3.2, -12.), (4., 0.)], Ease::Smooth);
        }
        _ => {}
    }
    k.out
}

/// The shapes its cloth takes in the wind.
pub fn shapes(rig: &Rig, span: Span) -> Vec<FaceShape> {
    let mut all: Vec<FaceShape> = Vec::new();
    for (n, at, r, by) in &rig.pulls {
        let i = all.iter().position(|s| s.name == *n).unwrap_or_else(|| { all.push(FaceShape { name: n.clone(), pulls: vec![], span: span.clone() }); all.len() - 1 });
        all[i].pulls.push((Spot::At(*at), *r, *by));
    }
    all
}

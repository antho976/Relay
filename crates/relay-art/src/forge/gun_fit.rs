//! What goes on a gun, and where.

use super::gun::Gun;
use super::gun_bench::*;
use crate::recipe::Shape;

/// Where things go on: each with the joint it goes with.
pub struct Mounts {
    /// Where the hand closes on the grip: the model's origin.
    pub hold: Q,
    /// From where to where along the top there is room, and how high (and aside) that is.
    pub sight: Option<(&'static str, [P; 2])>,
    /// The mouth: how far ahead, how high, how thick the barrel is.
    pub muzzle: (&'static str, P, f64),
    pub under: Option<(&'static str, P)>,
    pub side: Option<(&'static str, Q)>,
    /// Ahead and behind.
    pub sling: Option<[Q; 2]>,
}

/// What can be put on each kind.
pub fn takes(kind: &str) -> &'static [&'static str] {
    match kind {
        "pistol" => &["reddot", "silencer", "torch", "longmag"],
        "revolver" => &["scope", "reddot"],
        "rifle" => &["scope", "reddot", "silencer", "foregrip", "torch", "sling", "longmag", "bipod"],
        "shotgun" => &["reddot", "sling"],
        "pump" => &["reddot", "sling", "longmag"],
        "smg" => &["scope", "reddot", "silencer", "torch", "sling", "longmag"],
        "sniper" => &["scope", "reddot", "silencer", "foregrip", "torch", "sling", "longmag", "bipod"],
        "scifi" => &["scope", "reddot", "foregrip", "torch", "sling", "longmag"],
        _ => &[],
    }
}

/// Where a thing can go on is there with or without it, so a game can put its own there.
pub fn points(m: &Mounts, b: &mut Bench) {
    if let Some((bone, [x, [z, y]])) = m.sight { b.point("mount_sight", bone, [(x[0] + x[1]) / 2., y, z]) }
    b.point("mount_muzzle", m.muzzle.0, [m.muzzle.1[0], 0., m.muzzle.1[1]]);
    if let Some((bone, [x, z])) = m.under { b.point("mount_under", bone, [x, 0., z]) }
    if let Some((bone, at)) = m.side { b.point("mount_side", bone, at) }
    if let Some([a, c]) = m.sling { b.point("sling_front", "gun", a); b.point("sling_back", "gun", c) }
}

pub fn fit(g: &Gun, m: &Mounts, b: &mut Bench) {
    if let Some((bone, [x, [z, _]])) = m.sight {
        if g.has("scope") { b.scope(bone, x, z, g.kind == "sniper") } else if g.has("reddot") { b.reddot(bone, x, z, matches!(g.kind.as_str(), "pistol" | "revolver")) }
    }
    if g.has("silencer") {
        let (bone, [x, z], r) = m.muzzle;
        let e = b.silencer(bone, x, z, r, if g.kind == "pistol" { 128. } else { 172. });
        if let Some(p) = b.points.iter_mut().find(|p| p.name == "muzzle") { p.at[0] = e }
    }
    if let (true, Some((bone, [x, z]))) = (g.has("foregrip"), m.under) { b.foregrip(g, bone, x, z) }
    if let (true, Some((bone, at))) = (g.has("torch"), m.side) { b.torch(bone, at) }
    if g.has("bipod") && g.kind == "rifle" { if let Some((_, [x, z])) = m.under { b.bipod([x + 40., 0., z]) } }
    if let (true, Some(at)) = (g.has("sling"), m.sling) { b.sling(at) }
}

impl Bench {
    /// Two rings on the rail, a tube with a bell at each end, drums to set it by, glass one looks into.
    fn scope(&mut self, bone: &'static str, x: P, z: f64, large: bool) {
        let k = if large { 1.16 } else { 1. };
        let mid = (x[0] + x[1]) / 2. - if large { 6. } else { 0. };
        let room = (x[1] - x[0]).min(150.) * 0.36;
        let r = 12.7 * k;
        let bell: f64 = if large { 27. } else { 20. };
        let up = z + bell.max(18. * k) + if large { 3. } else { 5. };
        let (a, e) = (mid - 98. * k, mid + if large { 150. } else { 96. });
        let at = [0., 0., up];
        let tube = [[0., a + 5.], [15.4 * k, a + 5.], [15.8 * k, a + 0.8], [16.4 * k, a], [18.4 * k, a + 0.6], [18.6 * k, a + 8.], [17.6 * k, a + 10.], [17.6 * k, a + 32.], [18.2 * k, a + 34.], [18.2 * k, a + 46.], [r + 1., a + 56.], [r, a + 58.], [r, mid - 21. * k], [r + 2.4, mid - 19. * k], [r + 2.4, mid + 19. * k], [r, mid + 21. * k], [r, e - 62.], [bell - 1.4, e - 34.], [bell, e - 30.], [bell, e - 7.], [bell + 0.9, e - 6.], [bell + 0.9, e - 0.8], [bell, e], [bell - 2.4, e], [bell - 3., e - 10.], [0., e - 10.]];
        let body = self.turned_by(&tube, at, To::Ahead, self.sides(bell).min(if self.fine.seg > 1 { 72 } else { 26 }));
        self.rubbed(bone, "Gear", 0.35, body);
        // The ring one turns to come closer, ridged.
        let grip = shift(self.knurl([0.; 3], To::Ahead, 19.2 * k, 9.6, if self.fine.seg > 1 { 36 } else { 18 }, 1.1), [a + 35.2, 0., up]);
        self.rubbed(bone, "Gear", 0.5, grip);
        let around = if self.fine.seg > 1 { 64 } else { 20 };
        let back = self.turned_by(&[[0., a + 2.6], [8. * k, a + 3.], [15.5 * k, a + 4.6], [15.5 * k, a + 5.6], [0., a + 5.6]], at, To::Ahead, around);
        self.add(bone, "Glass", back);
        let front = self.turned_by(&[[0., e - 10.4], [bell - 2.9, e - 10.4], [bell - 2.9, e - 8.], [bell * 0.5, e - 5.6], [0., e - 5.]], at, To::Ahead, around);
        self.add(bone, "Glass", front);
        // Drums above and on the right, with their caps; one on the left for the depth.
        for (to, h) in [(To::Up, 17.), (To::Right, 15.), (To::Left, 11.)] {
            let base = self.turned(&[[0., 3.], [9.6 * k, 3.], [9.6 * k, r + 3.4], [8.8 * k, r + 4.], [8.8 * k, r + 5.6], [0., r + 5.6]], [mid, 0., up], to);
            self.rubbed(bone, "Gear", 0.4, base);
            let out = |d: f64| match to { To::Up => [mid, 0., up + d], To::Right => [mid, -d, up], _ => [mid, d, up] };
            let teeth = self.knurl(out(r + 5.2), to, 9.6 * k, h - 6.6, if self.fine.seg > 1 { 28 } else { 16 }, 0.8);
            self.rubbed(bone, "Gear", 0.5, teeth);
            let cap = self.turned(&[[0., 0.], [8.9 * k, 0.], [8.2 * k, 1.2], [0., 1.2]], out(r + h - 1.6), to);
            self.rubbed(bone, "Gear", 0.5, cap);
        }
        for s in [-1., 1.] { self.clamp(bone, mid + s * room.max(30.), z, up, r) }
        self.point("aim", bone, [a - 60., 0., up]);
    }

    /// A ring that holds a tube over the rail: a split band, screws at its split, a foot with a nut.
    fn clamp(&mut self, bone: &'static str, x: f64, z: f64, up: f64, r: f64) {
        let o = r + 3.4;
        let w = 8.;
        let band = [[-o, up, 3.], [-o * 0.72, up + o * 0.72, 5.], [0., up + o, 6.], [o * 0.72, up + o * 0.72, 5.], [o, up, 3.], [o * 0.8, up - o * 0.7, 5.], [10.6, z + 5., 2.], [12.6, z + 2., 1.], [12.6, z - 4.6, 1.], [9.4, z - 6.4, 1.], [9.4, z + 0.2, 0.], [-9.4, z + 0.2, 0.], [-9.4, z - 6.4, 1.], [-12.6, z - 4.6, 1.], [-12.6, z + 2., 1.], [-10.6, z + 5., 2.], [-o * 0.8, up - o * 0.7, 5.]];
        // From afar its small corners are the easing alone.
        let band = band.map(|[y, z, r]| [y, z, if self.fine.seg > 1 || r > 2. { r } else { 0. }]);
        let hold = self.drawn(&band, &[], [x - w, x + w], 0.8);
        let ears = [1., -1.].iter().map(|s| self.block([x - w, s * r, up - 3.6], [x + w, s * (o + 5.), up + 3.6], 0.)).collect();
        let split = [1., -1.].iter().map(|s| self.block([x - 20., s * (r - 0.2), up - 0.4], [x + 20., s * 60., up + 0.4], 0.)).collect();
        let bore = self.turned_by(&[[0., x - 20.], [r - 0.05, x - 20.], [r - 0.05, x + 20.], [0., x + 20.]], [0., 0., up], To::Ahead, if self.fine.seg > 1 { 48 } else { 16 });
        self.rubbed(bone, "Gear", 0.3, cut(cut(join(hold, ears), vec![bore]), split));
        for s in [1., -1.] { self.screw(bone, [x, s * (o + 2.2), up + 3.6], To::Up, 2.3, true, 0.) }
        let nut = self.prism([x, -12.4, z - 1.6], To::Right, 4.2, 4., 6);
        self.rubbed(bone, "Bright", 0.5, nut);
    }

    /// A frame with a pane and a lit dot in it; `small`: one that sits on a slide.
    fn reddot(&mut self, bone: &'static str, x: P, z: f64, small: bool) {
        let mid = if small { x[0] + (x[1] - x[0]) * 0.36 } else { (x[0] + x[1]) / 2. };
        let (w, h, base, back) = if small { (13., 25., 5., 21.) } else { (17., 35., 9., 26.) };
        let foot = self.mill(&[[mid - back, z - 0.6, 0.], [mid + 17., z - 0.6, 0.], [mid + 17., z + base - 1., 2.], [mid + 14., z + base, 2.], [mid - back + 4., z + base, 2.4], [mid - back, z + base * 0.55, 0.8]], &[], [-w, w], 1.4);
        self.rubbed(bone, "Gear", 0.4, foot);
        let top = z + base + h;
        // The frame round the lens, an arch with thin walls; seen from the side it is drawn in from behind and undercut ahead.
        let (a, e) = (mid - 2., mid + if small { 11. } else { 15. });
        let wall = if small { 1.7 } else { 2.3 };
        let arch = |o: f64, r: f64| vec![[-w + o, z + base - 3. + if o > 0. { 4.4 } else { 0. }, if o > 0. { 2. } else { 0. }], [w - o, z + base - 3. + if o > 0. { 4.4 } else { 0. }, if o > 0. { 2. } else { 0. }], [w - o, top - o, r], [-w + o, top - o, r]];
        let hood = self.drawn(&arch(0., w * 0.62), &[arch(wall, w * 0.62 - wall)], [a, e], if small { 0.5 } else { 0.8 });
        let behind = self.mill(&[[a - 2., z + base + h * 0.30, 0.], [a + 5., top + 2., 0.], [a - 2., top + 2., 0.]], &[], [-60., 60.], 0.);
        let ahead = self.mill(&[[e + 2., z + base + 1., 0.], [e - 4., z + base + 3., 4.], [e + 2., top - h * 0.24, 0.]], &[], [-60., 60.], 0.);
        self.rubbed(bone, "Gear", 0.5, cut(hood, vec![behind, ahead]));
        // A wing each side carries it down to the foot.
        for s in [1., -1.] {
            let wing = self.mill(&[[a - 13., z + base - 2., 0.], [a + 4., z + base - 2., 0.], [a + 4., z + base + h * 0.62, 0.], [a + 1.6, z + base + h * 0.62, 1.], [a - 3., z + base + h * 0.22, 6.], [a - 13., z + base + 0.6, 3.]], &[], if s > 0. { [w - wall, w - 0.1] } else { [-w + 0.1, -w + wall] }, 0.5);
            self.rubbed(bone, "Gear", 0.4, wing);
        }
        // The lens, tilted a little so that it throws the lamp's light back to the eye and nothing else.
        let lens = arch(wall - 0.3, w * 0.62 - wall + 0.3);
        let pane = self.drawn(&lens, &[], [mid + 5.6, mid + 7.4], 0.25);
        self.add(bone, "Glass", pane);
        let eye = z + base + h * 0.50;
        let dot_ = self.turned_by(&[[0., 0.], [0.75, 0.], [0.75, 0.3], [0., 0.3]], [mid + 5.5, 0., eye], To::Back, 12);
        self.add(bone, "Dot", dot_);
        // What the light comes out of: a hump with a dark slot that looks at the lens.
        let lamp = self.mill(&[[mid - back + 6., z + base - 1., 0.], [mid - back + 17., z + base - 1., 0.], [mid - back + 17., z + base + 3.4, 0.8], [mid - back + 13., z + base + 3.8, 1.6], [mid - back + 6., z + base + 0.8, 0.6]], &[], [-4.4, 4.4], 0.5);
        self.rubbed(bone, "Gear", 0.4, lamp);
        let slot = self.block([mid - back + 16.6, -2.4, z + base + 0.6], [mid - back + 17.1, 2.4, z + base + 2.4], 0.);
        self.add(bone, "Dark", slot);
        // Where it is set: a slotted screw above, one on the right.
        let screw = self.turned(&[[0., -0.5], [2.4, -0.5], [2.4, 0.2], [2., 0.5], [0., 0.5]], [mid - back + 10., w - 5., z + base], To::Up);
        self.rubbed(bone, "Bright", 0.4, cut(screw, vec![self.block([mid - back + 6., w - 5.3, z + base + 0.1], [mid - back + 14., w - 4.7, z + base + 2.], 0.)]));
        for s in [1., -1.] {
            let key = self.turned(&[[0., 0.], [3.2, 0.], [3.2, 1.2], [2.6, 1.7], [0., 1.7]], [mid - back * 0.42, s * (w - 0.2), z + base * 0.5], if s > 0. { To::Left } else { To::Right });
            self.rubbed(bone, "Rubber", 0.6, key);
        }
        if !small {
            let jaw = self.drawn(&[[-12.6, z + 1., 1.], [-12.6, z - 4.6, 1.], [-9.6, z - 6., 0.6], [-9.6, z + 1., 0.]], &[], [mid - 18., mid + 12.], 0.6);
            let twin = other(jaw.clone());
            self.rubbed(bone, "Gear", 0.4, jaw);
            self.rubbed(bone, "Gear", 0.4, twin);
            for d in [-12., 6.] { let nut = self.prism([mid + d, -12., z - 1.8], To::Right, 4., 4.4, 6); self.rubbed(bone, "Bright", 0.5, nut) }
        }
        self.point("aim", bone, [mid - 160., 0., eye]);
    }

    /// A long can on the mouth, ridged where it is screwed on. Says how far ahead it ends.
    fn silencer(&mut self, bone: &'static str, x: f64, z: f64, r: f64, long: f64) -> f64 {
        let o = (r * 1.75).clamp(14., 20.);
        let (a, e) = (x - 9., x + long);
        let can = self.turned(&[[0., a], [r + 2.2, a], [r + 3., a + 0.8], [r + 3., a + 5.], [o - 1.2, a + 7.], [o, a + 8.2], [o, a + 34.], [o - 0.9, a + 34.8], [o - 0.9, a + 37.2], [o, a + 38.], [o, e - 9.], [o - 0.9, e - 8.2], [o - 0.9, e - 6.8], [o, e - 6.], [o, e - 1.6], [o - 1.6, e], [7.4, e], [6., e - 1.6], [6., e - 26.], [0., e - 26.]], [0., 0., z], To::Ahead);
        self.rubbed(bone, "Gear", 0.35, can);
        let teeth = self.knurl([a + 11., 0., z], To::Ahead, o + 0.7, 20., if self.fine.seg > 1 { 40 } else { 22 }, 0.9);
        self.rubbed(bone, "Gear", 0.5, teeth);
        let dark = self.turned(&[[0., e - 26.4], [5.95, e - 26.4], [5.95, e - 25.6], [0., e - 25.6]], [0., 0., z], To::Ahead);
        self.add(bone, "Dark", dark);
        e
    }

    /// A short grip that stands under the fore-end on a piece of rail.
    fn foregrip(&mut self, g: &Gun, bone: &'static str, x: f64, z: f64) {
        self.rail(bone, "Gear", [x - 26., x + 26.], [0., z + 1.], To::Down);
        let z = z - 6.6;
        let shoe = self.mill(&[[x - 19., z + 4., 1.], [x + 19., z + 4., 1.], [x + 18.4, z - 1.6, 2.4], [x + 14.4, z - 10., 7.], [x - 14.4, z - 10., 7.], [x - 18.4, z - 1.6, 2.4]], &[], [-13., 13.], 1.8);
        let slot = self.drawn(&[[-10.7, z + 0.6, 0.], [10.7, z + 0.6, 0.], [10.7, z + 9., 0.], [-10.7, z + 9., 0.]], &[], [x - 60., x + 60.], 0.);
        self.rubbed(bone, "Polymer", 0.5, cut(shoe, vec![slot]));
        let k = [ring([x, z - 6.], 14.6, 12.6, 2.4, 0.), ring([x + 1., z - 22.], 13., 12.6, 2.3, 0.), ring([x + 1.4, z - 46.], 14.8, 14., 2.3, 0.), ring([x + 1., z - 68.], 14., 13.2, 2.3, 0.), ring([x, z - 80.], 15., 14., 2.3, 0.)];
        // Grooved right round, six times, for the fingers.
        let smooth = through(&k, 6);
        let at = |d: f64| -> Ring { let i = smooth.iter().position(|r| r.at[2] <= d).unwrap_or(smooth.len() - 1).max(1); let (p, q) = (smooth[i - 1], smooth[i]); let t = (p.at[2] - d) / (p.at[2] - q.at[2]); let m = |a: f64, b: f64| a + (b - a) * t; Ring { at: [m(p.at[0], q.at[0]), 0., d], long: m(p.long, q.long), wide: m(p.wide, q.wide), square: m(p.square, q.square), lean: 0., egg: 0. } };
        let mut rings = vec![k[0], at(z - 15.), at(z - 22.)];
        for i in 0..6 { let d = z - 24. - i as f64 * 8.4; rings.extend([at(d), at(d - 0.5).out(-1.1), at(d - 1.9).out(-1.1), at(d - 2.4)]) }
        rings.push(k[4]);
        let body = self.loft(&rings, [0., 3.]);
        self.rubbed(bone, if g.grip == "wood" { "Wood" } else { "Rubber" }, 0.8, body);
        self.points.retain(|p| p.name != "grip_off");
        self.point("grip_off", bone, [x + 1., 0., z - 46.]);
    }

    /// A light in a clamp: on the side, or under a pistol's nose.
    fn torch(&mut self, bone: &'static str, at: Q) {
        let under = at[1] == 0.;
        let (r, long) = (10.4, 74.);
        let c = if under { [at[0], 0., at[2] - r - 3.4] } else { [at[0], at[1] + r + 4., at[2]] };
        let a = c[0] - long * 0.5;
        let e = c[0] + long * 0.5;
        let o = [0., c[1], c[2]];
        let mut prof = vec![[0., a], [r - 2.2, a], [r - 1.2, a + 1.], [r - 1.2, a + 9.], [r, a + 10.]];
        for i in 0..3 { let x = a + 15. + i as f64 * 5.; prof.extend([[r, x], [r - 0.9, x + 0.4], [r - 0.9, x + 1.8], [r, x + 2.2]]) }
        prof.extend([[r, e - 22.], [r + 3.4, e - 14.], [r + 3.4, e - 1.2], [r + 2.4, e], [r + 1.2, e], [r * 0.5, e - 9.], [0., e - 9.]]);
        let body = self.turned(&prof, o, To::Ahead);
        let t = (0..6).map(|i| swung(self.block([e - 9., c[1] - 2., c[2] + r + 2.4], [e + 1., c[1] + 2., c[2] + r + 6.], 0.), o, 0, i as f64 * 60.)).collect();
        self.rubbed(bone, "Gear", 0.4, cut(body, t));
        let glass = self.turned(&[[0., e - 3.4], [r + 1.6, e - 3.4], [r + 1.6, e - 2.2], [r * 0.6, e - 1.4], [0., e - 1.1]], o, To::Ahead);
        self.add(bone, "Glass", glass);
        let lamp = self.turned(&[[0., e - 9.4], [2.6, e - 9.4], [2.4, e - 7.4], [0., e - 6.6]], o, To::Ahead);
        self.add(bone, "Mark", lamp);
        let press = self.turned(&[[0., a + 0.4], [5., a + 0.4], [5., a - 1.6], [4., a - 2.6], [0., a - 2.6]], o, To::Ahead);
        self.rubbed(bone, "Rubber", 0.6, press);
        // Its clamp.
        let m = c[0] - 6.;
        let band = if under { self.drawn(&[[-r - 2.4, c[2] - 3., 4.], [r + 2.4, c[2] - 3., 4.], [r + 2.4, at[2] + 6., 1.], [-r - 2.4, at[2] + 6., 1.]], &[], [m - 13., m + 13.], 1.) } else { self.drawn(&[[at[1] - 1.5, c[2] - 9., 1.], [c[1] + 2., c[2] - r - 2.6, 4.], [c[1] + 2., c[2] + r + 2.6, 4.], [at[1] - 1.5, c[2] + 9., 1.]], &[], [m - 10., m + 10.], 1.) };
        let hole = self.turned(&[[0., m - 40.], [r - 0.05, m - 40.], [r - 0.05, m + 40.], [0., m + 40.]], o, To::Ahead);
        let mut t = vec![hole];
        if under { t.push(self.block([m - 40., -11.7, at[2] - 0.2], [m + 40., 11.7, at[2] + 20.], 0.)) }
        self.rubbed(bone, "Polymer", 0.4, cut(band, t));
        for d in [-6., 6.] { if under { self.screw(bone, [m + d, r + 2.3, at[2] + 2.], To::Left, 2.2, true, 0.) } else { self.screw(bone, [m + d, c[1] - 3., c[2] + r + 2.], To::Up, 2.2, true, 0.) } }
    }

    /// Two legs on a yoke, let down.
    pub fn bipod(&mut self, at: Q) {
        self.joint("bipod", "gun", at);
        let [x, _, z] = at;
        let yoke = self.mill(&[[x - 15., z + 3., 2.], [x + 15., z + 3., 2.], [x + 15., z - 7., 3.], [x + 8., z - 15., 4.], [x - 8., z - 15., 4.], [x - 15., z - 7., 3.]], &[], [-17., 17.], 1.8);
        self.rubbed("bipod", "Gear", 0.4, yoke);
        for s in [1., -1.] {
            let set = |b: Shape| swung(b, [x, s * 14., z - 8.], 0, s * 22.);
            let hub = self.rod([x - 8., s * 14., z - 8.], To::Ahead, 6.4, 16., 1.2);
            self.rubbed("bipod", "Gear", 0.4, hub);
            let leg = self.turned(&[[0., 0.], [6.2, 0.], [6.2, 88.], [7.2, 89.], [7.2, 99.], [6.4, 100.], [4.2, 100.], [4.2, 168.], [0., 168.]], [x, s * 14., z - 8.], To::Down);
            let long = (0..2).map(|i| self.block([x - 1.4, s * 14. - 12. + i as f64 * 17.4, z - 84.], [x + 1.4, s * 14. - 5.4 + i as f64 * 17.4, z - 24.], 0.)).collect();
            self.rubbed("bipod", "Gear", 0.4, set(cut(leg, long)));
            let foot = self.turned(&[[0., 163.], [5.4, 163.], [7.4, 172.], [7.4, 178.], [5.6, 181.], [0., 181.]], [x, s * 14., z - 8.], To::Down);
            self.rubbed("bipod", "Rubber", 0.6, set(foot));
        }
    }

    /// A strap that hangs from a loop ahead to one behind, on the left of what stands under the gun.
    fn sling(&mut self, [a, c]: [Q; 2]) {
        let long = (a[0] - c[0]).abs();
        let n = if self.fine.seg > 1 { 40 } else { 18 };
        let sag = long * 0.20;
        for p in [a, c] {
            let loop_ = self.wire(&[[p[0], p[1] - 14., p[2] - 11.], [p[0], p[1] + 14., p[2] - 11.], [p[0], p[1] + 11., p[2] - 3.], [p[0], p[1] + 3., p[2] + 2.], [p[0], p[1] - 3., p[2] + 2.], [p[0], p[1] - 11., p[2] - 3.]], 1.5, true);
            self.rubbed("gun", "Gear", 0.5, loop_);
        }
        let line: Vec<Q> = (0..=n).map(|i| { let t = i as f64 / n as f64; let u = 4. * t * (1. - t); [a[0] + (c[0] - a[0]) * t, a[1] + (c[1] - a[1]) * t + (44. - a[1] * 0.6) * u.powf(0.45), a[2] - 11. + (c[2] - a[2]) * t - sag * u] }).collect();
        let loops: Vec<Vec<Q>> = (0..=n).map(|i: usize| {
            let (p, q) = (line[i.saturating_sub(1)], line[(i + 1).min(n)]);
            let d = [q[0] - p[0], q[2] - p[2]];
            let k = d[0].hypot(d[1]).max(1e-9);
            let o = [-d[1] / k, d[0] / k];
            let c = line[i];
            let turn = (i as f64 / n as f64 * std::f64::consts::TAU).sin() * 0.16;
            [[-12.4, 0.], [-11.6, 0.9], [11.6, 0.9], [12.4, 0.], [11.6, -0.9], [-11.6, -0.9]].iter().map(|[y, h]| { let (h, y) = (h + y * turn, *y); [(c[0] + o[0] * h) * 0.001, (c[1] + y) * 0.001, (c[2] + o[1] * h) * 0.001] }).collect()
        }).collect();
        self.add("gun", "Strap", Shape::Loft { loops, cap: [true, true], wear: Vec::new() });
        // Where it is let out: a buckle, a third of the way down.
        let i = n / 3;
        let (p, q) = (line[i], line[i + 1]);
        let tilt = (q[2] - p[2]).atan2(q[0] - p[0]).to_degrees();
        let b = self.flat(&rect(-9., -15.4, 9., 15.4, 3.), &[rect(-6., -12.6, -1.4, 12.6, 1.), rect(1.4, -12.6, 6., 12.6, 1.)], [-1.9, 1.9], 0.7);
        self.rubbed("gun", "Gear", 0.6, shift(swung(b, [0.; 3], 1, -tilt), p));
    }
}

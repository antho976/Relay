//! The last: the smooth foot a shoe is made on, as a shoemaker has it. It is measured from the body
//! (how long, how wide at the heel and the ball, how high the instep, how thick the leg all the way
//! up), and shaped as shoes are: one toe box, a rounded heel, an instep that runs into the leg.
//! Where its surface is follows from one number at each place ([`Last::f`]), below zero inside.

use super::Design;
use crate::rig::fitted::{ease, least, Limb, ROWS};
use crate::rig::math::Trs;
use crate::rig::Figure;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};

/// Along the foot, from the heel to the toes.
const TAB: usize = 49;

/// A number along the foot, without corners.
#[derive(Clone)]
struct Tab([f32; TAB]);

impl Tab {
    /// Through some (share of the length, value), its corners eased `soft` times.
    fn new(p: &[(f32, f32)], soft: usize) -> Tab {
        let mut t: [f32; TAB] = std::array::from_fn(|i| {
            let x = i as f32 / (TAB - 1) as f32;
            let k = p.iter().position(|q| q.0 >= x).unwrap_or(p.len() - 1);
            if k == 0 { return p[0].1 }
            let (a, b) = (p[k - 1], p[k]);
            a.1 + (b.1 - a.1) * ((x - a.0) / (b.0 - a.0).max(1e-6)).clamp(0., 1.)
        });
        for _ in 0..soft {
            let was = t;
            for i in 1..TAB - 1 { t[i] = (was[i - 1] + 2. * was[i] + was[i + 1]) / 4. }
        }
        Tab(t)
    }

    fn at(&self, x: f32) -> f32 {
        let x = x.clamp(0., 1.) * (TAB - 1) as f32;
        let (i, f) = (x.floor(), x - x.floor());
        let g = 1. - f;
        let w = [g * g * g / 6., (3. * f * f * f - 6. * f * f + 4.) / 6., (3. * g * g * g - 6. * g * g + 4.) / 6., f * f * f / 6.];
        w.iter().enumerate().map(|(k, w)| w * self.0[(i as i32 + k as i32 - 1).clamp(0, TAB as i32 - 1) as usize]).sum()
    }
}

/// A foot and its leg as they are on the body, in axes of their own: x out to its side, y ahead from
/// the back of the heel, z up from the floor.
#[derive(Clone)]
pub struct Foot {
    o: V3,
    out: V3,
    ahead: V3,
    /// Its size against a foot of 26.5 cm, and how long it is.
    pub k: f32,
    pub long: f32,
    pub ankle: V3,
    pub ball: V3,
    pub knee: V3,
    /// Half as wide as it is, at the heel and at the ball.
    wide: [f32; 2],
    /// How high its upper side is, by the share of its length.
    top: Vec<(f32, f32)>,
    /// The leg: how far its skin is from the line up it, from `low` to the knee.
    leg: Limb,
    low: f32,
    /// The leg over the knee, where a boot goes that high: its hip, and how far its skin is from the line up it.
    over: Option<(V3, Limb)>,
}

impl Foot {
    /// The foot under the bone `foot`, whose toes hang on `ball` and leg on `calf`; `on`: the bones of that leg.
    pub fn new(f: &Figure, g: &[Trs], [calf, foot, ball]: [Option<usize>; 3], on: &[bool], skins: &[&Figure]) -> Result<Foot, String> {
        let (calf, foot) = (calf.ok_or("it has no calf")?, foot.ok_or("it has no foot")?);
        let of_foot: Vec<bool> = (0..f.joints.len()).map(|j| crate::rig::motion::under(f, j, foot)).collect();
        let bare = skins.first().ok_or("it has no skin")?;
        let most = |h: &crate::rig::Hang| h[0].0 as usize;
        let pts: Vec<V3> = bare.skin.iter().zip(bare.mesh.positions.iter()).filter(|(h, _)| of_foot[most(h)]).map(|x| *x.1).collect();
        if pts.len() < 20 { return Err(format!("no skin hangs on {}", f.joints[foot].name)) }
        let floor = pts.iter().map(|p| p[2]).fold(f32::MAX, f32::min);
        let a = g[foot].t;
        let flat = |v: V3| unit([v[0], v[1], 0.]);
        let mut ahead = ball.map(|b| flat(sub(g[b].t, a))).unwrap_or_else(|| flat(sub(mul(pts.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / pts.len() as f32), a)));
        let side = if a[0] >= 0. { 1. } else { -1. };
        let mut o = [a[0], a[1], floor];
        // Out is away from the other foot.
        let aside = |ahead: V3| { let v = cross(ahead, [0., 0., 1.]); mul(v, if v[0] * side < 0. { -1. } else { 1. }) };
        let mut out = aside(ahead);
        let mut long = 0.;
        // Its own line: from the middle of the heel through the middle of the ball.
        for _ in 0..3 {
            let y = |p: &V3| dot(sub(*p, o), ahead);
            let (lo, hi) = pts.iter().map(y).fold((f32::MAX, f32::MIN), |(l, h), y| (l.min(y), h.max(y)));
            long = hi - lo;
            let mid = |a: f32, b: f32| -> V3 {
                let (l, h) = pts.iter().filter(|p| (a..b).contains(&((y(p) - lo) / long))).map(|p| dot(sub(*p, o), out)).fold((f32::MAX, f32::MIN), |(l, h), x| (l.min(x), h.max(x)));
                add(add(o, mul(ahead, lo + long * (a + b) / 2.)), mul(out, if l < h { (l + h) / 2. } else { 0. }))
            };
            let (heel, toes) = (mid(0.05, 0.22), mid(0.6, 0.78));
            ahead = flat(sub(toes, heel));
            out = aside(ahead);
            o = add(heel, mul(ahead, -long * 0.135));
        }
        let mut s = Foot { o, out, ahead, k: long / 0.265, long, ankle: [0.; 3], ball: [0.; 3], knee: [0.; 3], wide: [0.; 2], top: Vec::new(), leg: Limb { r: Vec::new(), from: 0., to: 1. }, low: 0., over: None };
        (s.ankle, s.knee) = (s.local(a), s.local(g[calf].t));
        s.ball = ball.map_or([0., long * 0.7, s.ankle[2] * 0.3], |b| s.local(g[b].t));
        if s.knee[2] < s.ankle[2] + 0.5 * long { return Err("its leg does not stand up from its foot: shoes are put on a body that stands, so have its bones at rest upright, feet down along -z, and lay it down in a clip".into()) }
        let own: Vec<V3> = pts.iter().map(|p| s.local(*p)).collect();
        let half = |a: f32, b: f32| own.iter().filter(|p| (a..b).contains(&(p[1] / long)) && p[2] < s.ankle[2]).map(|p| p[0].abs()).fold(0., f32::max);
        s.wide = [half(0.05, 0.25), half(0.55, 0.85)];
        s.top = (0..16).filter_map(|i| {
            let t = 0.3 + 0.7 * i as f32 / 16.;
            let z = own.iter().filter(|p| (t..t + 0.7 / 16.).contains(&(p[1] / long)) && p[0].abs() < s.wide[1] * 0.7).map(|p| p[2]).fold(f32::MIN, f32::max);
            (z > 0.).then_some((t + 0.35 / 16., z))
        }).collect();
        // ---- the leg, by what a hand round it would feel
        let tree = s.skin(on, skins);
        s.low = s.ankle[2] - 0.004 * s.k;
        let reach = 0.16 * s.k.max((s.knee[2] - s.ankle[2]) / 0.41);
        let feel = |z: f32, a: f32| {
            let (c, d) = (s.axis(z), [a.sin(), a.cos(), 0.]);
            tree.ray(add(c, mul(d, reach)), mul(d, -1.), reach).map(|h| reach - h.t)
        };
        // The instep, where the lowest rows meet it, is no leg.
        let usual = |z: f32| { let mut l: Vec<f32> = (0..16).filter_map(|i| feel(z, i as f32 / 16. * std::f32::consts::TAU)).collect(); l.sort_unstable_by(f32::total_cmp); l.get(l.len() / 2).copied().unwrap_or(0.04 * s.k) };
        let most: Vec<f32> = (0..ROWS).map(|i| usual(s.low + (s.knee[2] - s.low) * i as f32 / (ROWS - 1) as f32) * 1.5).collect();
        let row = |z: f32| ((z - s.low) / (s.knee[2] - s.low) * (ROWS - 1) as f32).round() as usize;
        let leg = Limb::new(s.low, s.knee[2], 0.04 * s.k, 5, |z, a| feel(z, a).map(|r| r.min(most[row(z).min(ROWS - 1)])));
        s.leg = leg;
        Ok(s)
    }

    fn skin(&self, on: &[bool], skins: &[&Figure]) -> Bvh {
        let mut tris: Vec<[V3; 3]> = Vec::new();
        for u in skins {
            tris.extend(u.mesh.tris().filter(|t| t.iter().all(|v| on[u.skin[*v as usize][0].0 as usize])).map(|t| t.map(|v| self.local(u.mesh.positions[v as usize]))));
        }
        Bvh::new(tris)
    }

    /// The leg on up from the knee, to `share` of the way to its joint at `hip`.
    pub fn up(&mut self, hip: V3, share: f32, on: &[bool], skins: &[&Figure]) {
        let hip = self.local(hip);
        if hip[2] < self.knee[2] + 0.2 * self.long { return }
        let tree = self.skin(on, skins);
        self.over = Some((hip, Limb { r: vec![0.; 1], from: 0., to: 1. }));
        let (from, to) = (self.knee[2] - 0.04 * self.k, self.knee[2] + (hip[2] - self.knee[2]) * (share + 0.12).min(0.95));
        let reach = 0.62 * (hip[2] - self.knee[2]);
        let usual = 0.09 * self.k;
        let limb = Limb::new(from, to, usual, 4, |z, a| {
            let (c, d) = (self.axis(z), [a.sin(), a.cos(), 0.]);
            tree.ray(add(c, mul(d, reach)), mul(d, -1.), reach).map(|h| reach - h.t)
        });
        self.over = Some((hip, limb));
    }

    /// Further out than this from its line there is no leg at that height: `usual` up to the knee, of a foot of 26.5 cm.
    pub fn reach(&self, z: f32, usual: f32) -> f32 {
        let own = usual * self.k;
        match &self.over { Some((_, l)) if z > self.knee[2] - 0.04 * self.k => own.max(l.r.iter().copied().fold(0., f32::max) + 0.05 * self.k), _ => own }
    }

    pub fn local(&self, p: V3) -> V3 {
        let d = sub(p, self.o);
        [dot(d, self.out), dot(d, self.ahead), d[2]]
    }

    pub fn world(&self, p: V3) -> V3 {
        add(self.o, add(mul(self.out, p[0]), add(mul(self.ahead, p[1]), [0., 0., p[2]])))
    }

    /// A direction in its axes, on the body.
    pub fn way(&self, d: V3) -> V3 {
        add(mul(self.out, d[0]), add(mul(self.ahead, d[1]), [0., 0., d[2]]))
    }

    /// Whether its axes are turned the other way round, as a right foot's are: faces then turn over.
    pub fn flipped(&self) -> bool {
        cross(self.out, self.ahead)[2] < 0.
    }

    /// The same foot on the other side.
    pub fn over(&self) -> Foot {
        let mut f = self.clone();
        for v in [&mut f.o, &mut f.out, &mut f.ahead] { v[0] = -v[0] }
        f
    }

    /// Whether `o` is this one turned over.
    pub fn twin(&self, o: &Foot) -> bool {
        self.leg == o.leg && self.long == o.long && self.ankle == o.ankle
    }

    /// The floor is `by` lower: a sole goes under it.
    pub fn raise(&mut self, by: f32) {
        self.o[2] -= by;
        for z in [&mut self.ankle[2], &mut self.ball[2], &mut self.knee[2], &mut self.low, &mut self.leg.from, &mut self.leg.to] { *z += by }
        self.top.iter_mut().for_each(|t| t.1 += by);
        if let Some((hip, l)) = &mut self.over { for z in [&mut hip[2], &mut l.from, &mut l.to] { *z += by } }
    }

    /// How high a place on the leg is: 0 at the ankle, 1 at the knee, 2 at the hip.
    pub fn height(&self, high: f32) -> f32 {
        match &self.over { Some((hip, _)) if high > 1. => self.knee[2] + (high - 1.) * (hip[2] - self.knee[2]), _ => self.ankle[2] + high * (self.knee[2] - self.ankle[2]) }
    }

    /// The line up the leg, at a height.
    pub fn axis(&self, z: f32) -> V3 {
        let k = (z - self.ankle[2]) / (self.knee[2] - self.ankle[2]);
        if let Some((hip, _)) = self.over.as_ref().filter(|_| k > 1.) {
            let p = lerp(self.knee, *hip, ((z - self.knee[2]) / (hip[2] - self.knee[2])).min(1.));
            return [p[0], p[1], z];
        }
        let p = lerp(self.ankle, self.knee, k.clamp(-0.05, 1.2));
        [p[0], p[1], z]
    }

    /// How thick the leg is there, seen from its line `a` radians round from the front to its outer side.
    pub fn leg(&self, z: f32, a: f32) -> f32 {
        let own = self.leg.at(z, a);
        match &self.over {
            Some((_, l)) => { let up = ease((z - self.knee[2]) / (0.04 * self.k) + 0.7); if up > 0. { own + (l.at(z, a) - own) * up } else { own } }
            None => own,
        }
    }
}

pub struct Last {
    pub foot: Foot,
    /// From the back of the heel to the tip of the toes, the shoe's own.
    pub y0: f32,
    pub y1: f32,
    out: Tab,
    inn: Tab,
    /// The middle of it, which goes over to the big toe's side.
    mid: Tab,
    high: Tab,
    /// Where the upper meets the sole.
    seat: Tab,
    /// Where the toe's rounding begins, and how round it is.
    toe: [f32; 3],
    /// The leg's own room, by height: at the ankle, at the calf.
    room: [f32; 2],
    loose: f32,
    slouch: f32,
    slim: f32,
}

impl Last {
    pub fn new(foot: Foot, d: &Design) -> Last {
        let k = foot.k;
        let (y0, y1) = (-0.0045 * k, foot.long + d.ahead);
        let ll = y1 - y0;
        let share = |y: f32| (y - y0) / ll;
        let (wh, wb) = ((foot.wide[0] + (0.0035 - 0.0020 * d.slim) * k).max((0.030 - 0.004 * d.slim) * k), (foot.wide[1] + (0.0025 - 0.0025 * d.slim) * k).max((0.044 - 0.006 * d.slim) * k));
        // Where the ball is, of the shoe's own length.
        let b = share(foot.long * 0.70);
        let ends = |x: f32| b + (1. - b) * x;
        let [side, inner] = d.taper;
        let out = Tab::new(&[(0., wh), (0.24, wh * 1.01), (0.42, (wh + wb) * 0.49), (b * 0.88, wb * 1.0), (b, wb * 0.985), (ends(0.45), wb * (1. - side * 0.45)), (1., wb * (1. - side))], 5);
        let inn = Tab::new(&[(0., wh), (0.2, wh), (0.42, wb * 0.76), (b * 0.86, wb * 0.92), (b, wb * 0.99), (ends(0.45), wb * (1. - inner * 0.45)), (1., wb * (1. - inner))], 5);
        let mid = Tab::new(&[(0., 0.), (b * 0.9, 0.), (1., -wb * d.lean)], 5);
        let seat = |t: f32| d.sole + (d.heel - d.sole) * (1. - ease((t - 0.25) / 0.36)) + d.spring * ((t - 0.74) / 0.26).max(0.).powi(2);
        // How high it is over where it meets the sole: over the foot that is in it, and never less than a toe box is.
        let room = (0.0045 - 0.0020 * d.slim) * k;
        let least = |t: f32| Tab::new(&[(0., 0.080), (0.32, 0.080), (0.45, 0.066), (0.56, 0.052), (0.68, 0.040), (0.80, 0.032), (1., 0.029)], 1).at(t) * k * (1. - d.slim * (0.22 + 0.38 * ease((t - 0.74) / 0.26)));
        let mut high: Vec<(f32, f32)> = (0..TAB).map(|i| {
            let t = i as f32 / (TAB - 1) as f32;
            let y = y0 + t * ll;
            let skin = foot.top.iter().filter(|p| (p.0 * foot.long - y).abs() < 0.022 * k).map(|p| p.1).fold(f32::MIN, f32::max);
            (t, least(t).max(skin + room - seat(t)))
        }).collect();
        // It only rises, from the toes back.
        for i in (0..TAB - 1).rev() { high[i].1 = high[i].1.max(high[i + 1].1 - 0.0002 * k) }
        let high = Tab::new(&high, 14);
        let seat = Tab::new(&(0..TAB).map(|i| { let t = i as f32 / (TAB - 1) as f32; (t, seat(t)) }).collect::<Vec<_>>(), 1);
        Last { y0, y1, out, inn, mid, high, seat, toe: [ends(d.toe[0]), d.toe[1], d.toe[2]], room: d.room, loose: d.loose, slouch: d.slouch, slim: d.slim, foot }
    }

    pub fn share(&self, y: f32) -> f32 {
        (y - self.y0) / (self.y1 - self.y0)
    }

    /// How high the sole's upper side is there.
    pub fn seat(&self, y: f32) -> f32 {
        self.seat.at(self.share(y))
    }

    /// The middle of the foot's upper side, and higher up of the leg's front.
    pub fn middle(&self, y: f32, z: f32) -> f32 {
        let up = ease((z - self.foot.ankle[2]) / (0.05 * self.foot.k));
        self.mid.at(self.share(y)) * (1. - up) + self.foot.axis(z)[0] * up
    }

    /// How far out to a side it is at most there.
    pub fn half(&self, y: f32, side: f32) -> f32 {
        if side > 0. { self.out.at(self.share(y)) } else { self.inn.at(self.share(y)) }
    }

    fn body(&self, [x, y, z]: V3) -> f32 {
        let k = self.foot.k;
        let t = self.share(y);
        let up = z - self.seat.at(t);
        // The heel is fullest a little over the sole and draws in above, to the tendon.
        let full = 0.021 * k;
        let back = if up < full { 0.0040 * k * ((full - up) / full).min(1.3).powi(2) } else { (0.0085 + 0.0045 * self.slim) * k * ((up - full) / (0.045 * k)).min(1.6).powf(1.5) };
        let t = t - back * ease((0.42 - t) / 0.24) / (self.y1 - self.y0);
        let high = self.high.at(t);
        let belly = high.min(0.046 * k) * 0.40;
        let x = x - self.mid.at(t);
        let side = (x.abs() / if x > 0. { self.out.at(t) } else { self.inn.at(t) }).powf(2.2);
        let end = if t > self.toe[0] { ((t - self.toe[0]) / (1. - self.toe[0])).powf(self.toe[1]) } else if t < 0.2 { ((0.2 - t) / 0.2).powf(2.3) } else { 0. };
        let plan = (side + end).powf(1. / 2.2);
        // Round over the instep, fuller over the toes.
        let p = 2.05 + self.toe[2] * ease((t - 0.5) / 0.35);
        // Drawn in a little to where it meets the sole, less at the tip, which would stand out over it.
        let inn = 0.945 + 0.04 * ease((t - 0.72) / 0.2);
        let rise = if up > belly { (up - belly) / (high - belly) } else { (belly - up) / belly * (1. - inn.powf(p)).powf(1. / p) };
        ((plan.powf(p) + rise.powf(p)).powf(1. / p) - 1.) * 0.042 * k
    }

    /// The room between the leg and the shaft, folds of a soft one with it.
    fn shaft(&self, z: f32, a: f32) -> f32 {
        let f = &self.foot;
        let (k, h) = (f.k, (z - f.ankle[2]) / (f.knee[2] - f.ankle[2]));
        // A shaft stands straight where a leg goes in under the calf: a boot has to let a foot through.
        let own = f.leg(z, a);
        let long = f.knee[2] - f.low;
        let hull = (0..7).map(|i| { let y = f.low + long * i as f32 / 7.; f.leg(y, a) - (y - z).abs() * 0.2 }).fold(own, f32::max);
        let straight = (0.25 + self.loose / (0.012 * k)).min(0.92);
        let room = self.room[0] + (self.room[1] - self.room[0]) * ease(h / 0.5);
        let mut r = own + (hull - own) * straight + room + self.loose * (0.45 + 0.55 * ease(h / 0.7));
        if self.slouch > 0. {
            // Folds lie deepest over the ankle and die away up the shaft, each a little aslant.
            let up = (z - f.ankle[2]) / k;
            let long = 0.07 + 0.17 * self.slouch;
            let near = ease((up + 0.012) / 0.03) * (1. - ease((up - long * 0.45) / (long * 0.75)));
            let s = up / (0.027 + 0.010 * self.slouch) + 0.42 * (a - 0.5).sin() + 0.22 * (2. * a + 1.1).sin() + 0.10 * (3. * a - 0.7).sin();
            let fold = (s * std::f32::consts::PI).sin().abs().powf(0.75) - 0.62;
            r += near * fold * (0.0012 + 0.0078 * self.slouch) * k * (0.75 + 0.25 * (a + 0.9 * s).cos());
        }
        r
    }

    /// How far a place is outside its surface, about; below zero inside.
    pub fn f(&self, p: V3) -> f32 {
        let foot = &self.foot;
        let body = self.body(p);
        let c = foot.axis(p[2]);
        let (x, y) = (p[0] - c[0], p[1] - c[1]);
        let d = x.hypot(y);
        let far = d - 0.14 * foot.k;
        // Far from the leg it does not matter how thick that is.
        let leg = if far > body + 0.05 { far } else { d - self.shaft(p[2].max(foot.low), x.atan2(y)) + (foot.low - p[2]).max(0.) * 0.9 };
        least(body, leg, foot.k * (0.010 + 0.016 * self.slim + (0.034 - 0.010 * self.slim) * ease((p[1] - foot.ankle[1] + 0.02 * foot.k) / (0.06 * foot.k))))
    }

    fn slope(&self, p: V3) -> V3 {
        let e = 0.0012 * self.foot.k;
        std::array::from_fn(|i| { let (mut a, mut b) = (p, p); a[i] += e; b[i] -= e; (self.f(a) - self.f(b)) / (2. * e) })
    }

    /// The place on its surface near `p`, and the way out there.
    pub fn on(&self, mut p: V3) -> (V3, V3) {
        let mut n = [0., 0., 1.];
        for _ in 0..5 {
            let g = self.slope(p);
            let l = len(g).max(0.2);
            n = mul(g, 1. / l);
            let d = (self.f(p) / l).clamp(-0.02, 0.02);
            p = sub(p, mul(n, d));
            if d.abs() < 1e-5 { break }
        }
        (p, unit(n))
    }

    /// The outermost of its surface on a way from a place inside it.
    pub fn meet(&self, o: V3, way: impl Fn(f32) -> V3, most: f32) -> V3 {
        let step = 0.007 * self.foot.k;
        let mut r = most;
        while r > step && self.f(way(r)) > 0. { r -= step }
        let (mut a, mut b) = (r.max(0.), r + step);
        for _ in 0..12 { let m = (a + b) / 2.; if self.f(way(m)) > 0. { b = m } else { a = m } }
        if r <= 0. { o } else { way((a + b) / 2.) }
    }

    /// Its outline from the side, up from the sole: over the toes, or `back` up the heel, as far as `top`.
    pub fn profile(&self, back: bool, top: f32) -> Vec<V3> {
        let k = self.foot.k;
        let step = 0.003 * k;
        let at = |y: f32, z: f32| [self.middle(y, z), y, z];
        let z = self.seat(if back { self.y0 } else { self.y1 });
        // In from outside.
        let (mut y, way) = if back { (self.y0 - 0.04 * k, 1.) } else { (self.y1 + 0.04 * k, -1.) };
        while self.f(at(y, z)) > 0. && (y - self.y0) * way < self.y1 { y += way * 0.001 * k }
        let mut p = [y, z];
        let mut out = Vec::new();
        for _ in 0..900 {
            let e = 0.001 * k;
            let f = |y: f32, z: f32| self.f(at(y, z));
            let mut g = [0.; 2];
            for _ in 0..3 {
                g = [(f(p[0] + e, p[1]) - f(p[0] - e, p[1])) / (2. * e), (f(p[0], p[1] + e) - f(p[0], p[1] - e)) / (2. * e)];
                let l = (g[0] * g[0] + g[1] * g[1]).max(0.04);
                let d = f(p[0], p[1]) / l;
                p = [p[0] - g[0] * d, p[1] - g[1] * d];
            }
            out.push(at(p[0], p[1]));
            if p[1] >= top { break }
            let l = g[0].hypot(g[1]).max(1e-3);
            let t = if back { [g[1] / l, -g[0] / l] } else { [-g[1] / l, g[0] / l] };
            p = [p[0] + t[0] * step, p[1] + t[1] * step];
        }
        out
    }
}

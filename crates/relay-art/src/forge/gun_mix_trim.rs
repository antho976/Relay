//! What finishes a gun that comes apart (`gun_mix.rs`): sights on a foot of their own, the plate in a revolver's side, the
//! brass that ends a flintlock's wood, a flask, a lit window, a shoulder on a narrow magazine.

use super::gun_bench::*;

fn side(s: f64) -> To { if s > 0. { To::Left } else { To::Right } }

impl Bench {
    /// A bench whose rounds one sees up close: more points round a loft.
    fn round(&self, n: usize) -> Bench { Bench { fine: Fine { loft: if self.fine.off > 0.2 { n / 3 } else { n }, ..self.fine }, ..Bench::new("game") } }

    /// A bar bent through places with enough sides to look round, which no edge is then found on.
    pub(super) fn bar(&self, pts: &[Q], r: f64) -> crate::recipe::Shape {
        crate::recipe::Shape::Tube { pts: pts.iter().map(|p| p.map(|x| x * MM)).collect(), radii: vec![r * MM; pts.len()], seg: if self.fine.off > 0.2 { 6 } else { 9 }, cap: true, closed: false }
    }

    /// A notch between two wings and a post between two ears, each on a foot that is screwed down.
    pub(super) fn footed(&mut self, bone: &'static str, back: Q, front: Q, wide: f64, spots: bool) {
        let [x, z, h] = back;
        let w = wide * 0.40;
        let foot = self.plain().mill(&[[x - 1.5, z - 1.4, 0.], [x + 21., z - 1.4, 0.], [x + 21., z + 1.6, 0.8], [x + 9., z + 3., 2.], [x - 1.5, z + 3., 0.6]], &[], [-wide * 0.36, wide * 0.36], 0.6);
        self.rubbed(bone, "Gear", 0.4, foot);
        let bolt = self.prism([x + 15.6, 0., z + 1.2], To::Up, 2.7, 2., 6);
        self.rubbed(bone, "Bright", 0.4, bolt);
        // Seen from behind: its wings drawn in above, the notch square.
        let leaf = self.plain().drawn(&[[-w, z + 1.8, 0.], [w, z + 1.8, 0.], [w, z + h * 0.68, 1.6], [w * 0.74, z + h, 1.2], [1.9, z + h, 0.], [1.9, z + h * 0.58, 0.], [-1.9, z + h * 0.58, 0.], [-1.9, z + h, 0.], [-w * 0.74, z + h, 1.2], [-w, z + h * 0.68, 1.6]], &[], [x, x + 6.], 0.5);
        self.rubbed(bone, "Gear", 0.6, leaf);
        let prop = self.mill(&[[x + 5., z + 1.8, 0.], [x + 11.5, z + 1.8, 0.], [x + 5., z + h * 0.55, 0.]], &[], [-w * 0.62, w * 0.62], 0.);
        self.add(bone, "Gear", prop);
        // What sets it to a side.
        let knob = self.prism([x + 3., -w + 0.4, z + h * 0.34], To::Right, 2.5, 2.6, 10);
        self.rubbed(bone, "Gear", 0.4, knob);
        self.post(bone, front, spots);
        if spots {
            for y in [-w * 0.56, w * 0.56] { self.spot(bone, [x, y, z + h * 0.74]) }
        }
    }

    fn spot(&mut self, bone: &'static str, at: Q) {
        let d = self.prism([at[0] + 0.5, at[1], at[2]], To::Back, 1., 0.7, 10);
        self.add(bone, "Mark", d);
    }

    /// A post between two ears.
    pub(super) fn post(&mut self, bone: &'static str, [x1, z1, h1]: Q, spot: bool) {
        let foot = self.plain().mill(&[[x1 - 1., z1 - 1.4, 0.], [x1 + 14., z1 - 1.4, 0.], [x1 + 14., z1 + 1.4, 0.8], [x1 + 11., z1 + 3., 1.], [x1 - 1., z1 + 3., 0.6]], &[], [-6.2, 6.2], 0.6);
        self.rubbed(bone, "Gear", 0.4, foot);
        let post = self.mill(&[[x1 + 1.5, z1 + 1.8, 0.], [x1 + 11., z1 + 1.8, 0.], [x1 + 7.5, z1 + h1 * 0.6, 2.], [x1 + 5., z1 + h1, 0.4], [x1 + 2.4, z1 + h1, 0.4]], &[], [-1.25, 1.25], 0.3);
        self.rubbed(bone, "Gear", 0.6, post);
        for s in [1., -1.] {
            let ear = self.plain().mill(&[[x1 + 0.5, z1 + 1.8, 0.], [x1 + 12., z1 + 1.8, 0.], [x1 + 9., z1 + h1 * 0.94, 1.6], [x1 + 3., z1 + h1 * 0.94, 1.6]], &[], if s > 0. { [4., 5.6] } else { [-5.6, -4.] }, 0.4);
            self.rubbed(bone, "Gear", 0.5, ear);
        }
        if spot { self.spot(bone, [x1 + 2.2, 0., z1 + h1 * 0.78]) }
    }

    /// A disc to look through on a stem, on the wood behind a flintlock's lock, clear of all that swings there; `top`: how
    /// high its hole is.
    pub(super) fn peep(&mut self, x: f64, z: f64, top: f64) {
        let foot = self.flat(&[[x - 16., -3.4, 3.], [x - 6., -5.4, 3.], [x + 6., -5.4, 3.], [x + 16., -3.4, 3.], [x + 16., 3.4, 3.], [x + 6., 5.4, 3.], [x - 6., 5.4, 3.], [x - 16., 3.4, 3.]], &[], [z - 3., z + 2.2], 0.6);
        self.rubbed("gun", "Brass", 0.5, foot);
        for d in [-11., 11.] { self.screw("gun", [x + d, 0., z + 2.], To::Up, 2.2, false, 70. + d) }
        let stem = self.drawn(&[[-4., z + 1., 0.], [4., z + 1., 0.], [2.6, z + 7., 5.], [2.4, top - 5., 0.], [-2.4, top - 5., 0.], [-2.6, z + 7., 5.]], &[], [x - 1.4, x + 1.4], 0.5);
        self.rubbed("gun", "Steel", 0.5, stem);
        let disc = self.turned(&[[1.5, -1.4], [2.6, -2.2], [6.2, -2.2], [6.9, -1.6], [6.9, 1.6], [6.2, 2.2], [2.6, 2.2], [1.5, 1.4], [1.5, -1.4]], [x, 0., top], To::Ahead);
        self.rubbed("gun", "Steel", 0.6, disc);
    }

    /// The wood of a flintlock ends in brass that goes all round it and shuts its end; what a grip goes on is let into its
    /// belly as a plate with a tongue.
    pub(super) fn shod(&mut self, wood: &'static str, [x, z]: P) {
        let at = |x: f64, o: f64| ring([x, -12.4], 14.5 + o, 14.3 + o, 2.8, 90.);
        let cap = cut(self.loft(&[at(97., 0.6), at(108.6, 0.7)], [0.5, 1.4]), vec![self.block([60., -40., 0.2], [140., 40., 40.], 0.), self.turned(&[[0., 60.], [12.1, 60.], [12.1, 140.], [0., 140.]], [0., 0., 0.4], To::Ahead)]);
        self.rubbed("gun", "Brass", 0.5, cap);
        let line = cut(self.loft(&[at(92.4, 0.5), at(94.4, 0.5)], [0.3, 0.3]), vec![self.block([60., -40., 0.2], [140., 40., 40.], 0.)]);
        self.rubbed("gun", "Brass", 0.5, line);
        let boss = self.loft(&[ring([x, z + 1.6], 21., 13.2, 3.2, 0.), ring([x, z + 9.], 21., 13., 3.2, 0.), ring([x, z + 14.], 19., 11., 3., 0.)], [0., 0.]);
        self.rubbed("gun", wood, 0.3, boss);
        let tongue = self.flat(&[[x - 14., -7., 0.], [x - 14., 7., 0.], [x - 30., 5.4, 6.], [x - 42., 4., 4.], [x - 42., -4., 4.], [x - 30., -5.4, 6.]], &[], [z + 0.05, z + 5.], 0.6);
        self.rubbed("gun", "Brass", 0.4, tongue);
        self.screw("gun", [x - 34., 0., z + 1.3], To::Down, 2.6, false, 60.);
    }

    /// The body of a shotgun that takes a magazine: one section from end to end, drawn in behind to where the stock goes on,
    /// its two ends eased alike.
    pub(super) fn hull(&self) -> crate::recipe::Shape {
        const HALF: f64 = 24.8;
        const TOP: f64 = 10.6;
        const LOW: f64 = -37.5;
        let fine = Bench { fine: Fine { turn: self.fine.turn.min(if self.fine.off > 0.2 { 34. } else { 11. }), arc: self.fine.arc.min(if self.fine.off > 0.2 { 0.3 } else { 0.05 }), ..self.fine }, ..Bench::new("game") };
        let side = fine.trace(&[[-HALF, TOP, 7.], [-HALF, -22., 11.], [-13.6, LOW, 9.], [13.6, LOW, 9.], [HALF, -22., 11.], [HALF, TOP, 7.]]);
        // How far it is drawn in behind: nothing ahead of `from`, all of `by` at its end.
        let end = -88.;
        let ease = |x: f64, from: f64, by: f64| { let t = ((from - x) / (from - end)).clamp(0., 1.); by * t.powf(1.6) };
        let at = |x: f64, o: f64| -> Vec<Q> {
            let (w, top, low) = (HALF - ease(x, -26., 7.6) - o, TOP - ease(x, -34., 6.) - o, LOW + ease(x, -50., 7.6) + o);
            side.iter().map(|[y, z]| [x * MM, y / HALF * w * MM, (low + (z - LOW) / (TOP - LOW) * (top - low)) * MM]).collect()
        };
        let ends = |x: f64, s: f64| [(0.3, 0.9), (1.4, 0.)].map(|(d, o)| at(x + s * d, o)).to_vec();
        let mut loops = vec![at(end, 1.6)];
        loops.extend(ends(end, 1.));
        loops.extend((0..6).map(|i| at(-79. + i as f64 * 10.6, 0.)));
        loops.extend(ends(94., -1.).into_iter().rev());
        loops.push(at(94., 1.6));
        crate::recipe::Shape::Loft { loops, cap: [true, true], wear: Vec::new() }
    }

    /// Bright plates let into both sides of a revolver's frame, screwed down.
    pub(super) fn plated(&mut self) {
        for s in [1., -1.] {
            let y = |a: f64, e: f64| if s > 0. { [a, e] } else { [-e, -a] };
            let line = [[-7., 6., 7.], [3., 13.4, 4.], [48., 13.4, 3.], [48., -27., 7.], [40., -35., 5.], [10., -35., 9.], [1., -25., 9.], [-2., -8., 9.]];
            // A dark seam all round it, then the plate, its middle a little lower than its rim.
            let seam = self.mill(&line, &[], y(8.8, 9.7), 0.);
            self.add("gun", "Gear", seam);
            let inner = line.map(|[x, z, r]| [24. + (x - 24.) * 0.965, -11. + (z + 11.) * 0.96, r]);
            let deep = line.map(|[x, z, r]| [24. + (x - 24.) * 0.84, -11. + (z + 11.) * 0.80, r]);
            let plate = self.mill(&inner, &[], y(8.8, 11.), 0.7);
            self.rubbed("gun", "Bright", 0.3, cut(plate, vec![self.mill(&deep, &[], y(10.5, 14.), 0.)]));
            for (x, z, t) in [(5.4, 8.6, 20.), (43.6, 8.8, 75.), (40., -29.6, 130.), (9., -30., 160.)] { self.screw("gun", [x, s * 10.8, z], side(s), 2.3, false, t) }
        }
    }

    /// From the plate on top of a magazine down to one that is narrower: as wide as the plate, then as `to` is.
    pub(super) fn funnel(&mut self, mat: &'static str, to: &[Ring]) {
        let (a, e) = (ring([0., -3.6], 32.6, 13., 6., 0.), to[to.len() - 1]);
        let mut k = vec![a, Ring { at: [0., 0., -6.4], ..a }];
        k.extend_from_slice(to);
        let body = self.loft(&k, [0., 0.4]);
        self.rubbed("magazine", mat, 0.4, body);
        // A bead where it ends.
        let on = |d: f64, o: f64| Ring { at: [e.at[0], 0., e.at[2] + d], ..e.out(o) };
        let bead = self.loft(&[on(1.6, 0.1), on(0.8, 0.8), on(-0.8, 0.8), on(-1.6, 0.1)], [0., 0.]);
        self.rubbed("magazine", mat, 0.5, bead);
    }

    /// A powder flask of two halves under a shoulder, ribs beaten out of it between a ring above and one below.
    pub(super) fn flask(&mut self) {
        let fine = self.round(24);
        self.funnel("Brass", &[ring([0., -10.], 25., 11.6, 4., 0.), ring([0., -15.], 16., 10., 2.8, 0.), ring([0., -20.], 11.6, 9.2, 2.3, 0.)]);
        let k = [ring([0., -19.], 10.6, 8.6, 2.1, 0.), ring([0., -27.], 10.8, 8.8, 2.1, 0.), ring([0., -38.], 18.4, 11.4, 2.1, 0.), ring([0., -54.], 26., 14., 2.1, 0.), ring([0., -71.], 28.2, 14.6, 2.1, 0.), ring([0., -87.], 22.4, 12.4, 2.1, 0.), ring([0., -96.], 13., 8.4, 2.1, 0.), ring([0., -99.], 8., 5.4, 2.1, 0.)];
        let rings = through(&k, if self.fine.seg > 1 { 6 } else if self.fine.off > 0.2 { 2 } else { 3 });
        let body = fine.loft(&rings, [0., 0.6]);
        self.rubbed("magazine", "Brass", 0.6, body);
        let near = |z: f64| *rings.iter().min_by(|a, b| (a.at[2] - z).abs().total_cmp(&(b.at[2] - z).abs())).expect("rings");
        for (z, o) in [(-28., 1.5), (-93., 1.3)] {
            let r = near(z);
            let on = |d: f64, o: f64| Ring { at: [0., 0., r.at[2] + d], ..r.out(o) };
            let hoop = fine.loft(&[on(2.2, 0.2), on(0., o), on(-2.2, 0.2)], [0., 0.]);
            self.rubbed("magazine", "Brass", 0.7, hoop);
        }
        // Where its halves are joined.
        let rim: Vec<Ring> = rings.iter().filter(|r| r.at[2] < -30.).map(|r| Ring { long: r.long + 1.1, wide: 1.3, square: 3., ..*r }).collect();
        let rim = self.round(if self.fine.seg > 1 { 20 } else { 12 }).loft(&rim, [0., 0.6]);
        self.rubbed("magazine", "Brass", 0.7, rim);
        for (k, s) in [-0.66, 0.66].into_iter().flat_map(|k: f64| [(k, 1.), (k, -1.)]) {
            let on: Vec<(Q, f64)> = rings.iter().filter(|r| (-94. ..-27.).contains(&r.at[2])).map(|r| ([r.long * k, s * (r.wide * (1. - k * k).sqrt() - 0.5), r.at[2]], (0.5 + r.long * 0.052).min(1.9))).collect();
            let rib = crate::recipe::Shape::Tube { pts: on.iter().map(|p| p.0.map(|x| x * MM)).collect(), radii: on.iter().map(|p| p.1 * MM).collect(), seg: 5, cap: true, closed: false };
            self.rubbed("magazine", "Brass", 0.6, rib);
        }
        // What the powder comes out by, shut.
        let spout = self.turned_by(&[[0., 98.], [4.6, 98.], [4.6, 100.6], [3.4, 101.4], [3.4, 104.], [0., 104.6]], [0.; 3], To::Down, 12);
        self.rubbed("magazine", "Steel", 0.6, spout);
    }

    /// Cells one sees into behind a frame, on both sides of a magazine that leans by `lean` for each millimetre down.
    /// `c`: the middle, `k` half as high.
    pub(super) fn window(&mut self, c: Q, k: f64, lean: f64) {
        const N: usize = 4;
        let at = |x: f64, z: f64, r: f64| [c[0] + x + lean * z, c[2] + z, r];
        let four = |w: f64, a: f64, e: f64, r: f64| vec![at(-w, a, r), at(w, a, r), at(w, e, r), at(-w, e, r)];
        let each = 2. * k / N as f64;
        let cell = |i: usize, w: f64, gap: f64, r: f64| { let a = -k + i as f64 * each; four(w, a + gap, a + each - gap, r) };
        for s in [1., -1.] {
            let y = |a: f64, e: f64| if s > 0. { [a, e] } else { [-e, -a] };
            let holes: Vec<Vec<Q>> = (0..N).map(|i| cell(i, 11., 1.2, 1.4)).collect();
            let frame = self.mill(&four(14.8, -k - 3.7, k + 3.7, 3.2), &holes, y(9.4, 13.), 0.5);
            self.rubbed("magazine", "Gear", 0.5, frame);
            let bed = self.mill(&four(12.6, -k - 1., k + 1., 0.), &[], y(9.6, 11.15), 0.);
            self.add("magazine", "Dark", bed);
            // The one on top is spent.
            for i in 0..N - 1 { let lit = self.mill(&cell(i, 9.4, 2.7, 1.2), &[], y(10.6, 11.6), 0.3); self.add("magazine", "Glow", lit) }
        }
    }
}

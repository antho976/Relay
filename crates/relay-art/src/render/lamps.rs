//! Many lamps: every lantern of a street, each window of a castle, and those of each copy. A place looks at them as at
//! branches of a tree, those near it one by one and what is far as one light, and goes down the branch it picked; so
//! hundreds cost it what a dozen do, and none that counts there is left to be met by luck.

use super::light::{Lit, MOST};
use relay_mesh::math::{add, dot, mul, sub, V3};

/// How many branches a place looks at.
const LOOKS: usize = 14;
/// The most lamps there may be; past them what is there many times is left to luck.
pub const ROOM: usize = 1 << 17;
const NONE: u32 = u32::MAX;

/// A lamp or a branch: where its middle is, how far it reaches from there, all the light it gives.
#[derive(Clone, Copy)]
struct Node { mid: V3, reach: f32, power: f32, kids: [u32; 2], up: u32 }

impl Node {
    fn worth(&self, p: V3, n: Option<V3>) -> f32 {
        let to = sub(self.mid, p);
        if n.is_some_and(|n| dot(to, n) < -self.reach) { return 0. }
        // A quarter of it is seen from any side, more or less.
        self.power * 0.25 / (dot(to, to) + self.reach * self.reach * 0.25).max(1e-12)
    }
}

/// The flames in what burns, each by itself: the middle of a ball round it, how large that is, and as how much surface it is seen from a side.
pub fn flames(lit: &[Lit]) -> Vec<(V3, f32, f32)> {
    let mut at: std::collections::HashMap<[i32; 3], u32> = std::collections::HashMap::new();
    let mut up: Vec<u32> = Vec::new();
    fn root(p: &mut [u32], mut x: u32) -> u32 { while p[x as usize] != x { p[x as usize] = p[p[x as usize] as usize]; x = p[x as usize] } x }
    let of: Vec<u32> = lit.iter().map(|l| {
        let [a, b, c] = l.corners.map(|p| *at.entry(p.map(|x| (x * 2e4).round() as i32)).or_insert_with(|| { up.push(up.len() as u32); up.len() as u32 - 1 }));
        for q in [b, c] { let (i, j) = (root(&mut up, a), root(&mut up, q)); up[i.max(j) as usize] = i.min(j) }
        a
    }).collect();
    let mut all: std::collections::BTreeMap<u32, ([V3; 2], f32)> = std::collections::BTreeMap::new();
    for (l, k) in lit.iter().zip(of) {
        let f = all.entry(root(&mut up, k)).or_insert(([[f32::MAX; 3], [f32::MIN; 3]], 0.));
        l.corners.iter().for_each(|p| for k in 0..3 { f.0[0][k] = f.0[0][k].min(p[k]); f.0[1][k] = f.0[1][k].max(p[k]) });
        f.1 += l.area;
    }
    all.into_values().filter(|f| f.1 > 0.).map(|([lo, hi], area)| (mul(add(lo, hi), 0.5), (0..3).map(|k| hi[k] - lo[k]).fold(0., f32::max) * 0.53, area / 4.)).collect()
}

#[derive(Default)]
pub struct Tree { all: Vec<Node>, root: u32 }

/// What a place looks at: the lamps or branches, as many as are said.
pub type Cut = ([u32; MOST], usize);

impl Tree {
    /// Of lamps, each its middle, reach and power.
    pub fn new(lamps: &[(V3, f32, f32)]) -> Tree {
        let mut all: Vec<Node> = lamps.iter().map(|l| Node { mid: l.0, reach: l.1, power: l.2, kids: [NONE; 2], up: NONE }).collect();
        if lamps.len() < 2 { return Tree { all, root: 0 } }
        let mut ids: Vec<u32> = (0..lamps.len() as u32).collect();
        let root = Self::grow(&mut all, &mut ids);
        Tree { all, root }
    }

    fn grow(all: &mut Vec<Node>, ids: &mut [u32]) -> u32 {
        if let [one] = ids { return *one }
        let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
        for i in ids.iter() { for k in 0..3 { let x = all[*i as usize].mid[k]; (lo[k], hi[k]) = (lo[k].min(x), hi[k].max(x)) } }
        let k = (0..3).max_by(|a, b| (hi[*a] - lo[*a]).total_cmp(&(hi[*b] - lo[*b]))).unwrap_or(0);
        ids.sort_by(|a, b| all[*a as usize].mid[k].total_cmp(&all[*b as usize].mid[k]).then(a.cmp(b)));
        let (a, b) = ids.split_at_mut(ids.len() / 2);
        let kids = [Self::grow(all, a), Self::grow(all, b)];
        let of = kids.map(|i| all[i as usize]);
        let power = of[0].power + of[1].power;
        let mid = if power > 0. { mul(add(mul(of[0].mid, of[0].power), mul(of[1].mid, of[1].power)), 1. / power) } else { of[0].mid };
        let reach = of.iter().map(|n| { let d = sub(n.mid, mid); dot(d, d).sqrt() + n.reach }).fold(0., f32::max);
        let i = all.len() as u32;
        for k in kids { all[k as usize].up = i }
        all.push(Node { mid, reach, power, kids, up: NONE });
        i
    }

    /// What a place looks at when `count` lamps are too many for it: the branches that count most there are opened first.
    /// `worth` is filled beside them.
    pub fn cut(&self, p: V3, n: Option<V3>, worth: &mut [f32]) -> Cut {
        let mut cut = ([NONE; MOST], 1);
        let most = LOOKS.min(worth.len());
        cut.0[0] = self.root;
        worth[0] = self.all[self.root as usize].worth(p, n);
        while cut.1 < most {
            let mut best = (0., NONE);
            for (i, (id, w)) in cut.0.iter().zip(worth.iter()).take(cut.1).enumerate() {
                let node = &self.all[*id as usize];
                if node.kids[0] == NONE || *w <= best.0 { continue }
                let to = sub(node.mid, p);
                // Small for how far off it is: as good as one lamp.
                if node.reach * node.reach > 0.05 * dot(to, to) { best = (*w, i as u32) }
            }
            if best.1 == NONE { break }
            let i = best.1 as usize;
            let [a, b] = self.all[cut.0[i] as usize].kids;
            (cut.0[i], worth[i]) = (a, self.all[a as usize].worth(p, n));
            (cut.0[cut.1], worth[cut.1]) = (b, self.all[b as usize].worth(p, n));
            cut.1 += 1;
        }
        cut
    }

    pub fn worth(&self, i: usize, p: V3, n: Option<V3>) -> f32 { self.all[i].worth(p, n) }

    /// How often the way down a branch goes to its first side.
    fn first(&self, i: u32, p: V3, n: Option<V3>) -> f32 {
        let [a, b] = self.all[i as usize].kids.map(|k| self.all[k as usize].worth(p, n));
        if a > 0. && b > 0. { (a / (a + b)).clamp(0.05, 0.95) } else if a + b > 0. { a / (a + b) } else { 0.5 }
    }

    /// Down a branch to one lamp by a number of 0 to 1, and how likely that one was.
    pub fn down(&self, mut i: u32, p: V3, n: Option<V3>, mut u: f32) -> (usize, f32) {
        let mut by = 1.;
        while self.all[i as usize].kids[0] != NONE {
            let k = self.first(i, p, n);
            let [a, b] = self.all[i as usize].kids;
            if u < k { (i, by, u) = (a, by * k, u / k) } else { (i, by, u) = (b, by * (1. - k), ((u - k) / (1. - k).max(1e-9)).min(0.999_999)) }
        }
        (i as usize, by)
    }

    /// Which of what a place looked at a lamp is under, and how likely it was from there.
    pub fn up(&self, lamp: usize, cut: &Cut, p: V3, n: Option<V3>) -> Option<(usize, f32)> {
        let (mut i, mut by) = (lamp as u32, 1.);
        loop {
            if let Some(k) = cut.0[..cut.1].iter().position(|c| *c == i) { return Some((k, by)) }
            let up = self.all[i as usize].up;
            if up == NONE { return None }
            let k = self.first(up, p, n);
            by *= if self.all[up as usize].kids[0] == i { k } else { 1. - k };
            i = up;
        }
    }

    pub fn bytes(&self) -> usize { self.all.len() * std::mem::size_of::<Node>() }
}

/// What glows on one thing, apart where it lies apart: each lamp of a street, each window of a wall by itself.
pub fn apart(tris: Vec<Lit>, most: usize) -> Vec<Vec<Lit>> {
    let mid = |t: &Lit| -> V3 { std::array::from_fn(|k| (t.corners[0][k] + t.corners[1][k] + t.corners[2][k]) / 3.) };
    // How much emptier than a lamp the ball round it is, and along which way it is longest.
    let loose = |ts: &[Lit]| -> (f32, usize) {
        let (mut lo, mut hi, mut area) = ([f32::MAX; 3], [f32::MIN; 3], 0.);
        for t in ts { area += t.area; for c in &t.corners { for k in 0..3 { (lo[k], hi[k]) = (lo[k].min(c[k]), hi[k].max(c[k])) } } }
        let size: V3 = std::array::from_fn(|k| hi[k] - lo[k]);
        let k = (0..3).max_by(|a, b| size[*a].total_cmp(&size[*b])).unwrap_or(0);
        (if ts.len() < 2 { 0. } else { dot(size, size) * 0.25 * 0.15 - area }, k)
    };
    let first = loose(&tris);
    let mut out = vec![(tris, first)];
    while out.len() < most {
        let Some(i) = (0..out.len()).filter(|i| out[*i].1 .0 > 0.).max_by(|a, b| out[*a].1 .0.total_cmp(&out[*b].1 .0).then(b.cmp(a))) else { break };
        let (mut ts, (_, k)) = std::mem::take(&mut out[i]);
        ts.sort_by(|a, b| mid(a)[k].total_cmp(&mid(b)[k]).then(a.tri.cmp(&b.tri)));
        let at: Vec<f32> = ts.iter().map(|t| mid(t)[k]).collect();
        let whole = at[at.len() - 1] - at[0];
        // Where nothing is between them; else in the middle.
        let gap = at.windows(2).enumerate().map(|(i, w)| (w[1] - w[0], i + 1)).max_by(|a, b| a.0.total_cmp(&b.0).then(b.1.cmp(&a.1))).unwrap_or((0., ts.len() / 2));
        let cut = if gap.0 > whole * 0.12 { gap.1 } else { ts.len() / 2 };
        let rest = ts.split_off(cut);
        let (a, b) = (loose(&ts), loose(&rest));
        out[i] = (ts, a);
        out.push((rest, b));
    }
    out.into_iter().map(|o| o.0).collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    use relay_mesh::math::len;

    fn row(n: usize) -> Vec<Lit> {
        (0..n * 2).map(|i| { let x = (i / 2) as f32 * 3.; let s = if i % 2 == 0 { 0.05 } else { -0.05 }; Lit { tri: i as u32, corners: [[x - s, 0., -s], [x + s, 0., -s], [x + s, 0., s]], area: 0.005 } }).collect()
    }

    #[test]
    fn lamps_that_lie_apart_are_lamps_of_their_own() {
        let of = apart(row(9), 256);
        assert_eq!(of.len(), 9);
        assert!(of.iter().all(|l| l.len() == 2 && l[0].tri / 2 == l[1].tri / 2));
        assert_eq!(apart(row(9), 4).len(), 4, "no more than there is room for");
        let ball: Vec<Lit> = (0..64).map(|i| { let a = i as f32 * 0.7; Lit { tri: i, corners: [[a.cos(), a.sin(), 0.], [a.cos(), a.sin(), 0.4], [0.9 * a.cos(), a.sin(), 0.2]], area: 0.2 } }).collect();
        assert_eq!(apart(ball, 256).len(), 1, "one lamp is not taken to pieces");
    }

    #[test]
    fn flames_that_lie_apart_are_a_ball_each_where_they_are() {
        let mut of = flames(&row(3));
        of.sort_by(|a, b| a.0[0].total_cmp(&b.0[0]));
        assert_eq!(of.len(), 3);
        assert!(of.iter().enumerate().all(|(i, f)| (f.0[0] - i as f32 * 3.).abs() < 0.03 && f.1 > 0. && f.1 < 0.2 && f.2 > 0.), "{of:?}");
    }

    #[test]
    fn the_way_down_and_the_way_up_agree_and_go_to_what_is_near() {
        let lamps: Vec<(V3, f32, f32)> = (0..500).map(|i| ([(i % 25) as f32 * 4., (i / 25) as f32 * 7., (i % 3) as f32], 0.05, 1. + (i % 7) as f32)).collect();
        let t = Tree::new(&lamps);
        let (p, n) = ([42., 30., 0.5], Some([0., 0., 1.]));
        let mut worth = [0f32; 20];
        let cut = t.cut(p, n, &mut worth);
        let sum: f32 = worth[..cut.1].iter().sum();
        let mut all = 0.;
        let mut near = 0.;
        for (i, lamp) in lamps.iter().enumerate() {
            let Some((k, by)) = t.up(i, &cut, p, n) else { panic!("{i} is under nothing it looks at") };
            let c = worth[k] / sum * by;
            all += c;
            if len(sub(lamp.0, p)) < 9. { near += c }
        }
        assert!((all - 1.).abs() < 1e-3, "all of it goes somewhere: {all}");
        assert!(near > 0.45, "most of it to those near: {near}");
        for u in [0.01, 0.3, 0.77, 0.999] {
            for k in 0..cut.1 {
                let (i, by) = t.down(cut.0[k], p, n, u);
                let (kk, up) = t.up(i, &cut, p, n).unwrap();
                assert!(k == kk && (by / up - 1.).abs() < 1e-3, "{by} {up}");
            }
        }
    }
}

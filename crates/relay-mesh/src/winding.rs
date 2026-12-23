//! Inside or outside, decided by how often the surface goes round a point (its generalised winding
//! number) and not by which way the nearest triangle faces, which is wrong beside sharp edges, thin
//! walls and shells that lap each other. A closed skin gives 1 inside and 0 outside, two that lap
//! give 2 where both are, a skin with a hole in it goes smoothly from one to the other across the
//! hole: over a half is inside.
//!
//! Far clusters of triangles count as one small magnet each (Barill and others, "Fast Winding
//! Numbers for Soups and Clouds", 2018), near ones exactly, so a question costs about a microsecond
//! on a body of 20,000 triangles.

use crate::math::{add, cross, dot, len, mul, sub, V3};

/// A cluster: where it is, how far it reaches, and its first two moments.
#[derive(Debug, Clone, Copy)]
struct Node {
    at: V3,
    /// Farther than this from `at` its moments stand for it, squared.
    far2: f32,
    /// The sum of its triangles' normals, each as long as the triangle is large.
    way: V3,
    /// The sum over its triangles of (centre - `at`) times normal, row by row.
    turn: [V3; 3],
    /// A leaf's first triangle; an inner node's right child (its left comes next).
    first: u32,
    /// Triangles in a leaf, 0 for an inner node.
    count: u32,
}

/// A tree of clusters over triangles. Holds its own copy of their corners.
#[derive(Debug, Clone)]
pub struct Winding {
    nodes: Vec<Node>,
    tris: Vec<[V3; 3]>,
}

const LEAF: usize = 8;
/// A cluster counts as a magnet from this many times its own reach: answers within 0.02.
const FAR: f32 = 2.5;
/// Below this many triangles a subtree is built on one thread.
const ALONE: usize = 8_192;

fn centre(t: &[V3; 3]) -> V3 {
    mul(add(add(t[0], t[1]), t[2]), 1. / 3.)
}

impl Winding {
    /// Triangles with a corner that is no number are left out.
    pub fn new(mut tris: Vec<[V3; 3]>) -> Winding {
        tris.retain(|t| t.iter().flatten().all(|x| x.is_finite()));
        let mut nodes = Vec::new();
        if !tris.is_empty() {
            nodes = build(&mut tris, 0, 0);
        }
        Winding { nodes, tris }
    }

    /// Of a mesh; faces of more than three corners are cut into triangles first.
    pub fn of(mesh: &crate::Mesh) -> Winding {
        let p = &mesh.positions;
        let cut = |m: &crate::Mesh| m.tris().map(|t| t.map(|v| p[v as usize])).collect();
        Winding::new(if mesh.corners() == mesh.faces() * 3 { cut(mesh) } else { cut(&mesh.triangulate()) })
    }

    /// How often the surface goes round `p`: over 0.5 is inside, below 0 means inside out.
    pub fn at(&self, p: V3) -> f32 {
        let mut sum = 0f32;
        let mut stack = [0u32; 64];
        let mut sp = usize::from(!self.nodes.is_empty());
        while sp > 0 {
            sp -= 1;
            let i = stack[sp];
            let n = &self.nodes[i as usize];
            let r = sub(n.at, p);
            let d2 = dot(r, r);
            if d2 > n.far2 {
                let k = 1. / (d2 * d2.sqrt());
                let [a, b, c] = n.turn;
                let along = r[0] * dot(a, r) + r[1] * dot(b, r) + r[2] * dot(c, r);
                sum += k * (dot(n.way, r) + a[0] + b[1] + c[2] - 3. * along / d2);
            } else if n.count > 0 {
                sum += self.tris[n.first as usize..(n.first + n.count) as usize].iter().map(|t| 2. * half_angle(t, p)).sum::<f32>();
            } else {
                stack[sp] = n.first;
                stack[sp + 1] = i + 1;
                sp += 2;
            }
        }
        sum / (4. * std::f32::consts::PI)
    }

    pub fn inside(&self, p: V3) -> bool {
        self.at(p) > 0.5
    }

    /// Bytes held.
    pub fn bytes(&self) -> usize {
        self.nodes.len() * std::mem::size_of::<Node>() + self.tris.len() * 36
    }
}

/// Half the solid angle a triangle fills as seen from `p` (Van Oosterom and Strackee), 0 on its plane.
fn half_angle(t: &[V3; 3], p: V3) -> f32 {
    let [a, b, c] = t.map(|x| sub(x, p));
    let (la, lb, lc) = (len(a), len(b), len(c));
    let up = dot(a, cross(b, c));
    if up.abs() <= 1e-7 * la * lb * lc {
        return 0.;
    }
    up.atan2(la * lb * lc + dot(a, b) * lc + dot(b, c) * la + dot(c, a) * lb)
}

/// The subtree over `tris` (whose first is number `base`), sorted in place; children's places are within the nodes returned.
fn build(tris: &mut [[V3; 3]], base: usize, depth: usize) -> Vec<Node> {
    let mut out = Vec::with_capacity(tris.len() / (LEAF / 2) + 1);
    if tris.len() > ALONE {
        let node = cluster(tris);
        let mid = halve(tris);
        let (a, b) = tris.split_at_mut(mid);
        let (l, r) = rayon::join(|| build(a, base, depth + 1), || build(b, base + mid, depth + 1));
        out.push(Node { first: 1 + l.len() as u32, count: 0, ..node });
        for (part, by) in [(&l, 1), (&r, 1 + l.len() as u32)] {
            out.extend(part.iter().map(|n| if n.count > 0 { *n } else { Node { first: n.first + by, ..*n } }));
        }
    } else {
        build_into(tris, base, depth, &mut out);
    }
    out
}

fn build_into(tris: &mut [[V3; 3]], base: usize, depth: usize, out: &mut Vec<Node>) {
    let (node, at) = (cluster(tris), out.len());
    // Halves of the count, so 50 levels hold any mesh and the stack of 64 never runs out.
    if tris.len() <= LEAF || depth >= 50 {
        out.push(Node { first: base as u32, count: tris.len() as u32, ..node });
        return;
    }
    out.push(node);
    let mid = halve(tris);
    let (a, b) = tris.split_at_mut(mid);
    build_into(a, base, depth + 1, out);
    out[at].first = out.len() as u32;
    build_into(b, base + mid, depth + 1, out);
}

/// Sorted into two halves along the axis their centres spread most on.
fn halve(tris: &mut [[V3; 3]]) -> usize {
    let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
    for t in tris.iter() {
        let c = centre(t);
        (0..3).for_each(|k| (lo[k], hi[k]) = (lo[k].min(c[k]), hi[k].max(c[k])));
    }
    let d = sub(hi, lo);
    let axis = if d[0] >= d[1] && d[0] >= d[2] { 0 } else if d[1] >= d[2] { 1 } else { 2 };
    let mid = tris.len() / 2;
    tris.select_nth_unstable_by(mid, |a, b| centre(a)[axis].total_cmp(&centre(b)[axis]));
    mid
}

fn cluster(tris: &[[V3; 3]]) -> Node {
    let (mut at, mut all) = ([0f64; 3], 0f64);
    let way_of = |t: &[V3; 3]| mul(cross(sub(t[1], t[0]), sub(t[2], t[0])), 0.5);
    for t in tris {
        // A hair more than nothing, so that a cluster of slivers has a middle too.
        let (c, a) = (centre(t), len(way_of(t)) as f64 + 1e-20);
        (0..3).for_each(|k| at[k] += c[k] as f64 * a);
        all += a;
    }
    let at: V3 = at.map(|x| (x / all) as f32);
    let (mut way, mut turn, mut reach2) = ([0f32; 3], [[0f32; 3]; 3], 0f32);
    for t in tris {
        let (n, c) = (way_of(t), sub(centre(t), at));
        way = add(way, n);
        (0..3).for_each(|k| turn[k] = add(turn[k], mul(n, c[k])));
        reach2 = t.iter().map(|p| { let d = sub(*p, at); dot(d, d) }).fold(reach2, f32::max);
    }
    Node { at, far2: reach2 * FAR * FAR, way, turn, first: 0, count: 0 }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::report::tests::{cube, grid, torus};
    use crate::Mesh;

    /// Every triangle exactly, with no tree.
    fn slow(m: &Mesh, p: V3) -> f32 {
        m.triangulate().tris().map(|t| 2. * half_angle(&t.map(|v| m.positions[v as usize]), p)).sum::<f32>() / (4. * std::f32::consts::PI)
    }

    /// Points spread over a box, the same each time.
    fn spread(n: u32, by: f32) -> impl Iterator<Item = V3> {
        (0..n).map(move |i| [0.7548777, 0.5698403, 0.324_718].map(|k: f32| ((i as f32 * k + 0.37).fract() - 0.5) * 2. * by))
    }

    #[test]
    fn a_ring_knows_its_inside_and_agrees_with_the_slow_sum() {
        let m = torus(1., 0.3, 96, 48);
        let w = Winding::of(&m);
        let mut inside = 0;
        for p in spread(2000, 1.6) {
            let (fast, exact) = (w.at(p), slow(&m, p));
            assert!((fast - exact).abs() < 0.02, "{p:?}: {fast} for {exact}");
            // How far from the middle of the tube, leaving out what lies in the facets' own thickness.
            let d = ((p[0].hypot(p[1]) - 1.).powi(2) + p[2] * p[2]).sqrt();
            if (d - 0.3).abs() > 0.003 {
                assert_eq!(w.inside(p), d < 0.3, "{p:?}: {fast}");
                inside += usize::from(d < 0.3);
            }
        }
        assert!(inside > 50, "{inside}");
    }

    #[test]
    fn laps_holes_and_shells_turned_over() {
        let mut two = cube([0.; 3], [1.; 3]);
        two.append(&cube([0.5, 0., 0.], [1.5, 1., 1.]));
        let w = Winding::of(&two);
        for (x, want) in [(0.25, 1.), (0.75, 2.), (1.25, 1.), (1.75, 0.)] {
            assert!((w.at([x, 0.4, 0.6]) - want).abs() < 1e-3, "{x}");
        }
        let mut over = cube([0.; 3], [1.; 3]);
        over.flip();
        assert!((Winding::of(&over).at([0.5; 3]) + 1.).abs() < 1e-3);
        // A box with no lid: well in is in, well out is out, and the lid's middle is between.
        let open = cube([0.; 3], [1.; 3]).select_faces(|f| f != 1);
        let w = Winding::of(&open);
        assert!(w.inside([0.5, 0.5, 0.3]) && !w.inside([0.5, 0.5, 1.4]) && !w.inside([-0.2, 0.5, 0.5]));
        // Beside a sharp edge, where the nearest triangle's side says nothing.
        let spike = Mesh::from_triangles(vec![[0., 0., 1.], [-0.01, 0., 0.], [0.01, 0.01, 0.], [0.01, -0.01, 0.]], &[[0, 1, 3], [0, 3, 2], [0, 2, 1], [1, 2, 3]]);
        let w = Winding::of(&spike);
        assert!(!w.inside([0., 0., 1.001]) && w.inside([0.003, 0., 0.3]), "{} {}", w.at([0., 0., 1.001]), w.at([0.003, 0., 0.3]));
    }

    #[test]
    fn odd_input_is_answered() {
        assert_eq!(Winding::new(Vec::new()).at([0.; 3]), 0.);
        assert_eq!(Winding::new(vec![[[f32::NAN; 3]; 3], [[0.; 3], [f32::INFINITY, 0., 0.], [0., 1., 0.]]]).at([0.; 3]), 0.);
        let dot = Winding::new(vec![[[1.; 3]; 3]; 40]);
        assert!(dot.at([1.; 3]).abs() < 1e-6 && dot.at([0.; 3]).abs() < 1e-6);
        // On a face, an edge and a corner: a number, between out and in.
        let c = Winding::of(&cube([0.; 3], [1.; 3]));
        for p in [[0.5, 0.5, 1.], [0.5, 0., 0.], [0.; 3]] {
            assert!((-0.01..=1.01).contains(&c.at(p)), "{p:?}: {}", c.at(p));
        }
    }

    #[test]
    #[ignore = "a reading, not a check"]
    fn how_fast() {
        let m = torus(1., 0.3, 200, 50);
        let t = std::time::Instant::now();
        let w = Winding::of(&m);
        let built = t.elapsed();
        let ps: Vec<V3> = spread(200_000, 1.4).collect();
        let t = std::time::Instant::now();
        let s: f32 = ps.iter().map(|p| w.at(*p)).sum();
        let each = t.elapsed().as_secs_f64() / ps.len() as f64;
        let worst = ps[..3000].iter().map(|p| (w.at(*p) - slow(&m, *p)).abs()).fold(0f32, f32::max);
        println!("{} triangles: built in {built:?}, {:.2} us a question, off by {worst} at most ({s})", m.triangulate().faces(), each * 1e6);
    }

    #[test]
    fn it_is_the_same_on_any_number_of_threads() {
        let m = grid(90);
        let one = rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap().install(|| Winding::of(&m));
        let many = Winding::of(&m);
        assert!(spread(50, 60.).all(|p| one.at(p).to_bits() == many.at(p).to_bits()));
    }
}

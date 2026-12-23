//! Bodies against what is known of them: falls, slides, swings, stacks, and what is kept in a blow.

use relay_art::physics::m::*;
use relay_art::physics::shape::*;
use relay_art::physics::world::*;
use serde_json::{json, Value};

/// A folder of its own to build recipes in.
struct Recipes { s: relay_art::service::Service, root: std::path::PathBuf }

impl Recipes {
    fn new(name: &str) -> Recipes {
        let root = std::env::temp_dir().join(format!("relay-art-physics-{name}-{}", std::process::id()));
        std::fs::create_dir_all(&root).unwrap();
        Recipes { s: relay_art::service::Service::new(Default::default()), root }
    }
    fn ask(&self, op: &str, code: &str, more: Value) -> Value {
        std::fs::write(self.root.join("a.star"), code).unwrap();
        let mut q = json!({"op": op, "recipe": "a.star", "root": self.root});
        more.as_object().unwrap().iter().for_each(|(k, v)| q[k] = v.clone());
        self.s.handle(&q)
    }
    fn build(&self, code: &str) -> Value {
        let v = self.ask("build", code, json!({}));
        assert_eq!(v["ok"], true, "{v}");
        v
    }
}

impl Drop for Recipes { fn drop(&mut self) { std::fs::remove_dir_all(&self.root).ok(); } }

/// A world that is so and so.
macro_rules! world { ($($f:ident: $v:expr),*) => {{ let mut w = World::default(); $(w.$f = $v;)* w }} }

fn block(size: V, density: f64) -> (Vec<Convex>, Heft) {
    let h = size.map(|x| x / 2.);
    let mass = size[0] * size[1] * size[2] * density;
    let i = |a: f64, b: f64| mass / 12. * (a * a + b * b);
    (vec![Convex::block(h.map(|x| -x), h)], Heft { mass, at: O, inertia: [[i(size[1], size[2]), 0., 0.], [0., i(size[0], size[2]), 0.], [0., 0., i(size[0], size[1])]] })
}

fn ball(r: f64, density: f64) -> (Vec<Convex>, Heft) {
    let s = Convex::ball(O, r);
    let mass = s.volume() * density;
    let i = 0.4 * mass * r * r;
    (vec![s], Heft { mass, at: O, inertia: [[i, 0., 0.], [0., i, 0.], [0., 0., i]] })
}

fn put(w: &mut World, (s, h): (Vec<Convex>, Heft), at: V, rot: V) -> usize {
    let mut b = Body::new("b", s, &h, Pose::new(at, euler(rot)));
    b.wide = 0.;
    b.damp = 0.;
    w.add(b)
}

fn run(w: &mut World, t: f64) { for _ in 0..(t / w.dt).round() as usize { w.step() } }

#[test]
fn what_falls_falls_as_far_as_it_should() {
    let mut w = world!(floor: None);
    let b = put(&mut w, block([0.2; 3], 500.), [0., 0., 50.], [0.; 3]);
    run(&mut w, 2.);
    let far = 50. - w.bodies[b].at.x[2];
    assert!((far - 0.5 * 9.81 * 4.).abs() < 0.03, "{far}");
    assert!((w.bodies[b].v[2] + 9.81 * 2.).abs() < 1e-6);
}

#[test]
fn a_box_slides_down_a_slope_only_when_it_is_steeper_than_its_grip() {
    let grip: f64 = 0.5;
    for (more, slides) in [(-2., false), (2., true)] {
        let a = grip.atan().to_degrees() + more;
        let mut w = world!(floor: None);
        let (s, _) = block([20., 4., 1.], 1.);
        let mut g = Body::fixed("slope", s, Pose::new(O, euler([0., a, 0.])));
        g.friction = grip;
        w.add(g);
        let up = turn(euler([0., a, 0.]), [0., 0., 0.5 + 0.1 + SKIN]);
        let b = put(&mut w, block([0.4, 0.4, 0.2], 700.), up, [0., a, 0.]);
        w.bodies[b].friction = grip;
        run(&mut w, 1.);
        let d = len(sub(w.bodies[b].at.x, up));
        let r = a.to_radians();
        let want = 0.5 * 9.81 * (r.sin() - grip * r.cos());
        if slides { assert!((d - want).abs() < want * 0.05, "slid {d}, {want} it should") } else { assert!(d < 0.001, "crept {d}") }
    }
}

#[test]
fn a_pendulum_keeps_time() {
    let mut w = world!(floor: None, sleeps: false);
    let hook = w.add(Body::fixed("hook", vec![], Pose::HERE));
    let l = 1.;
    let a: f64 = 0.1;
    let b = put(&mut w, ball(0.02, 8000.), [l * a.sin(), 0., -l * a.cos()], [0.; 3]);
    let j = Joint::at(&w, hook, b, Pose::HERE);
    w.joints.push(j);
    let (mut was, mut turns) = (w.bodies[b].at.x[0], Vec::new());
    for _ in 0..(10. / w.dt) as usize {
        w.step();
        let x = w.bodies[b].at.x[0];
        if was > 0. && x <= 0. { turns.push(w.time - w.dt * x / (x - was)) }
        was = x;
        assert!((len(w.bodies[b].at.x) - l).abs() < 0.002);
    }
    let period = (turns[turns.len() - 1] - turns[0]) / (turns.len() - 1) as f64;
    let want = std::f64::consts::TAU * (l / 9.81f64).sqrt() * (1. + a * a / 16.);
    assert!((period - want).abs() < want * 0.01, "{period} s, {want} it should");
}

#[test]
fn ten_boxes_stand_on_each_other_and_come_to_rest() {
    let mut w = World::default();
    let b: Vec<usize> = (0..10).map(|i| put(&mut w, block([0.4; 3], 600.), [0.01 * (i % 3) as f64, 0., 0.2 + 0.401 * i as f64], [0.; 3])).collect();
    let was: Vec<V> = b.iter().map(|i| w.bodies[*i].at.x).collect();
    assert!(w.settle(6.), "still moving after 6 s");
    for (i, p) in b.iter().zip(was) {
        let d = sub(w.bodies[*i].at.x, p);
        assert!(d[0].hypot(d[1]) < 0.004 && d[2].abs() < 0.012, "{i} went {d:?}");
    }
    assert!(w.deepest() < 0.001, "{}", w.deepest());
}

#[test]
fn a_blow_keeps_what_goes_in() {
    for (bounce, first, second) in [(1., 0., 2.), (0., 1., 1.), (0.5, 0.5, 1.5)] {
        let mut w = world!(floor: None, gravity: O, sleeps: false);
        let a = put(&mut w, ball(0.1, 1000.), [-0.5, 0., 0.], [0.; 3]);
        let b = put(&mut w, ball(0.1, 1000.), [0.1, 0., 0.], [0.; 3]);
        for i in [a, b] { w.bodies[i].bounce = bounce; w.bodies[i].friction = 0. }
        w.bodies[a].v = [2., 0., 0.];
        run(&mut w, 1.);
        let (va, vb) = (w.bodies[a].v[0], w.bodies[b].v[0]);
        assert!((va + vb - 2.).abs() < 1e-6, "{va} and {vb} are not 2");
        assert!((va - first).abs() < 0.02 && (vb - second).abs() < 0.02, "bounce {bounce}: {va} {vb}");
        assert_eq!(w.hits.len(), 1);
        assert!((w.hits[0].speed - 2.).abs() < 1e-6, "{:?}", w.hits);
    }
    // Off its middle: what it turns with is kept too.
    let mut w = world!(floor: None, gravity: O, sleeps: false);
    let a = put(&mut w, block([0.2, 0.2, 0.2], 1000.), [-0.5, 0.12, 0.], [10., 20., 30.]);
    let b = put(&mut w, block([0.2, 0.9, 0.2], 1000.), [0.1, 0., 0.], [0.; 3]);
    w.bodies[a].v = [6., 0., 0.];
    let all = |w: &World| [a, b].iter().fold((O, O), |(p, l), i| {
        let b = &w.bodies[*i];
        let r = mat(b.at.q);
        let spin = on(&r, on(&b.inertia, back(&r, b.w)));
        (mad(p, b.v, b.mass), add(l, add(cross(b.at.x, mul(b.v, b.mass)), spin)))
    });
    let was = all(&w);
    let e: f64 = w.bodies.iter().map(Body::energy).sum();
    run(&mut w, 0.5);
    let is = all(&w);
    assert!(len(sub(was.0, is.0)) < 1e-6 * len(was.0) && len(sub(was.1, is.1)) < 0.03 * len(was.1), "{was:?} {is:?}");
    let f: f64 = w.bodies.iter().map(Body::energy).sum();
    assert!(f < e && f > 0.2 * e && w.bodies[b].w[2].abs() > 0.2, "{e} J, then {f}");
}

#[test]
fn a_spinning_plate_neither_gains_nor_stops() {
    let mut w = world!(floor: None, gravity: O, sleeps: false);
    let b = put(&mut w, block([0.6, 0.3, 0.04], 1000.), O, [0.; 3]);
    // About its middle axis, which does not last: it turns over and back.
    w.bodies[b].w = [0.02, 8., 0.02];
    let e = w.bodies[b].energy();
    let mut over = false;
    for _ in 0..600 { w.step(); over |= turn(w.bodies[b].at.q, [0., 1., 0.])[1] < -0.5; assert!(w.bodies[b].energy() < e * 1.02) }
    assert!(w.bodies[b].energy() > e * 0.85 && over, "{e} J, then {}", w.bodies[b].energy());
}

#[test]
fn a_fast_ball_does_not_pass_a_thin_wall() {
    let mut w = world!(gravity: O);
    let (s, _) = block([0.01, 2., 2.], 1.);
    w.add(Body::fixed("wall", s, Pose::new([0., 0., 1.], STILL)));
    let tris: Vec<[V; 3]> = Convex::block([2., -1., 0.], [2.01, 1., 2.]).fans().collect();
    w.ground.push((std::sync::Arc::new(Ground::new(&tris)), 0.5, 0.));
    for (x, z) in [(-3., 1.), (1., 1.4)] {
        let b = put(&mut w, ball(0.03, 8000.), [x, 0., z], [0.; 3]);
        w.bodies[b].v = [120., 3., 0.];
    }
    run(&mut w, 0.5);
    assert!(w.bodies[1].at.x[0] < 0. && w.bodies[2].at.x[0] < 2., "{:?} {:?}", w.bodies[1].at, w.bodies[2].at);
}

#[test]
fn things_lie_still_on_a_models_own_triangles() {
    let mut w = world!(floor: None);
    // A bowl of many flat sides, and a flat table beside it made of a grid.
    let mut t: Vec<[V; 3]> = Vec::new();
    let p = |i: usize, j: usize| { let (a, r) = (i as f64 / 24. * std::f64::consts::TAU, j as f64 / 8.); [r * a.cos(), r * a.sin(), 0.6 * r * r] };
    for i in 0..24 { for j in 0..8 { t.push([p(i, j), p(i, j + 1), p(i + 1, j + 1)]); if j > 0 { t.push([p(i, j), p(i + 1, j + 1), p(i + 1, j)]) } } }
    let q = |i: usize, j: usize| [3. + i as f64 * 0.13, j as f64 * 0.13 - 0.5, 0.];
    for i in 0..8 { for j in 0..8 { t.push([q(i, j), q(i + 1, j), q(i + 1, j + 1)]); t.push([q(i, j), q(i + 1, j + 1), q(i, j + 1)]) } }
    w.ground.push((std::sync::Arc::new(Ground::new(&t)), 0.6, 0.1));
    let a = put(&mut w, ball(0.1, 1000.), [0.5, 0.1, 1.], [0.; 3]);
    w.bodies[a].roll = 0.004;
    let b = put(&mut w, block([0.2, 0.2, 0.2], 700.), [0.02, -0.35, 1.], [20., 10., 0.]);
    let c = put(&mut w, block([0.3, 0.3, 0.1], 700.), [3.35, 0., 0.05 + SKIN], [0., 0., 10.]);
    w.bodies[c].v = [0.8, 0., 0.];
    assert!(w.settle(12.), "{:?}", w.bodies.iter().map(|b| (len(b.v), len(b.w))).collect::<Vec<_>>());
    assert!(w.bodies[a].at.x[2] > 0.05 && w.bodies[a].at.x[2] < 0.4 && w.bodies[b].at.x[2] > 0.05, "{:?}", w.bodies[a].at);
    // It slid over the grid's edges without one catching it.
    let x = w.bodies[c].at.x;
    let want = 0.8 * 0.8 / (2. * 9.81 * 0.55);
    assert!((x[0] - 3.35 - want).abs() < 0.015 && (x[2] - 0.05).abs() < 0.002, "{x:?}, {want} m it should");
}

#[test]
fn wood_floats_with_as_much_of_it_under_as_it_weighs() {
    let mut w = world!(floor: Some(-5.), water: Some(0.));
    let b = put(&mut w, block([0.4, 0.4, 0.4], 600.), [0., 0., 0.5], [0., 4., 0.]);
    run(&mut w, 12.);
    let z = w.bodies[b].at.x[2];
    // A cube of this weight lies on its side or its edge, never higher than its share of water lets it.
    assert!((-0.09..0.03).contains(&z) && len(w.bodies[b].v) < 0.05, "{z} {:?}", w.bodies[b].v);
    let s = put(&mut w, block([0.1; 3], 7850.), [2., 0., 0.5], [0.; 3]);
    run(&mut w, 6.);
    assert!(w.bodies[s].at.x[2] < -4.9, "{:?}", w.bodies[s].at);
}

#[test]
fn a_heavy_weight_hangs_from_a_light_chain() {
    let mut w = world!(floor: None, sleeps: false);
    let mut last = w.add(Body::fixed("hook", vec![], Pose::HERE));
    for i in 0..12 {
        let mass = 0.02;
        let k = mass * 0.05 * 0.05 / 12.;
        let b = Body::new("link", vec![Convex::capsule([0., 0., -0.02], [0., 0., 0.02], 0.004)], &Heft { mass, at: O, inertia: [[k, 0., 0.], [0., k, 0.], [0., 0., k]] }, Pose::new([0., 0., -0.025 - 0.05 * i as f64], STILL));
        let b = w.add(b);
        let j = Joint::at(&w, last, b, Pose::new([0., 0., -0.05 * i as f64], STILL));
        w.pass(last, b);
        w.joints.push(j);
        last = b;
    }
    let load = put(&mut w, ball(0.08, 1000.), [0., 0., -0.68], [0.; 3]);
    let j = Joint::at(&w, last, load, Pose::new([0., 0., -0.6], STILL));
    w.pass(last, load);
    w.joints.push(j);
    // No farther from the hook than the chain is long, however light its links.
    let mut j = Joint::at(&w, 0, load, Pose::HERE).rope(0., 0.6);
    j.fb = w.bodies[load].at.undo().then(&Pose::new([0., 0., -0.6], STILL));
    w.joints.push(j);
    w.bodies[load].v = [1., 0., 0.];
    for _ in 0..600 {
        w.step();
        let l = len(w.bodies[load].at.x);
        assert!(l < 0.68 * 1.005, "{} s: {l} m long", w.time);
    }
}

#[test]
fn a_door_turns_on_its_hinge_as_far_as_it_may() {
    let mut w = world!(floor: None);
    let post = w.add(Body::fixed("post", vec![], Pose::HERE));
    let door = put(&mut w, block([0.9, 0.04, 2.], 600.), [0.45, 0., 1.], [0.; 3]);
    let j = Joint::at(&w, post, door, Pose::new([0., 0., 1.], STILL)).ang([LOCK, LOCK, [0., 1.5]]);
    w.joints.push(j);
    w.kick(door, [0., 60., 0.], [0.8, 0., 1.]);
    let mut most = 0f64;
    for _ in 0..360 {
        w.step();
        let v = log(w.bodies[door].at.q);
        assert!(v[0].abs() < 0.02 && v[1].abs() < 0.02 && len(sub(w.bodies[door].at.point([-0.45, 0., 0.]), [0., 0., 1.])) < 0.01, "{v:?}");
        most = most.max(v[2]);
    }
    assert!(most > 1.45 && most < 1.55, "{most}");
}

#[test]
fn the_same_world_moves_the_same_way_on_any_number_of_threads() {
    let go = |n: usize| rayon::ThreadPoolBuilder::new().num_threads(n).build().unwrap().install(|| {
        let mut w = World::default();
        let mut d = Dice(3);
        for i in 0..40 { put(&mut w, block([0.2, 0.15, 0.1], 700.), [d.from(-0.3, 0.3), d.from(-0.3, 0.3), 0.3 + i as f64 * 0.12], [d.from(0., 360.), 0., d.from(0., 360.)]); }
        run(&mut w, 2.);
        w.bodies.iter().map(|b| (b.at.x.map(f64::to_bits), b.at.q.map(f64::to_bits))).collect::<Vec<_>>()
    });
    assert_eq!(go(1), go(7));
}

#[test]
fn a_heap_that_falls_hard_gains_next_to_nothing_and_comes_to_rest() {
    // Thirty boxes from up to 18 m, onto each other at 15 m/s: squeezed out of each other they
    // are given a little back, never as much as one would see.
    for seed in 3..8 {
        let mut w = World::default();
        let mut d = Dice(seed);
        for i in 0..30 {
            let s = [d.from(0.2, 0.5), d.from(0.1, 0.4), d.from(0.05, 0.4)];
            let b = put(&mut w, block(s, d.from(200., 2000.)), [d.from(-0.4, 0.4), d.from(-0.4, 0.4), 0.4 + i as f64 * 0.62], [d.from(0., 360.), d.from(-80., 80.), 0.]);
            w.bodies[b].bounce = 0.2;
        }
        let all = |w: &World| w.bodies.iter().map(|b| b.energy() + b.mass * 9.81 * b.at.x[2]).sum::<f64>();
        let first = all(&w);
        let (mut was, mut gained) = (first, 0.);
        for _ in 0..1200 {
            w.step();
            let e = all(&w);
            gained += (e - was).max(0.);
            was = e;
        }
        assert!(gained < first * 0.02, "seed {seed}: gained {gained:.0} J of {first:.0}");
        assert!(was < first * 0.12 && w.bodies.iter().all(|b| len(b.v) < 0.05), "seed {seed}: {was:.0} J of {first:.0} left");
    }
}

#[test]
fn a_chain_let_go_of_hangs_still() {
    let mut w = world!(floor: None);
    let hook = w.add(Body::fixed("hook", Vec::new(), Pose::HERE));
    let (n, step, thick, mass) = (14, 0.07, 0.017, 0.12);
    let long = mass * step * step / 12.;
    let own = mass * 0.017f64 * 0.017 * 0.5;
    let links: Vec<usize> = (0..n).map(|i| {
        let mut b = Body::new("link", vec![Convex::capsule([0., 0., -0.018], [0., 0., 0.018], thick)], &Heft { mass, at: O, inertia: [[long, 0., 0.], [0., long, 0.], [0., 0., own]] }, Pose::new([0., 0., -step * (i as f64 + 0.5)], STILL));
        (b.damp, b.group) = (0.3, 1);
        w.add(b)
    }).collect();
    let load = put(&mut w, ball(0.1, 4000.), [0., 0., -step * n as f64 - 0.1], O);
    w.bodies[load].v = [1.2, 0.3, 0.];
    let hold = |w: &World, a: usize, b: usize, pa: V, pb: V| { let mut j = Joint::at(w, a, b, Pose::HERE); (j.fa, j.fb) = (Pose::new(pa, STILL), Pose::new(pb, STILL)); j };
    let half = [0., 0., step / 2.];
    let j = hold(&w, hook, links[0], O, half);
    w.joints.push(j);
    for k in links.windows(2) { let j = hold(&w, k[0], k[1], mul(half, -1.), half).ang([[-1.4, 1.4], [-1.4, 1.4], [-0.6, 0.6]]); w.joints.push(j) }
    let j = hold(&w, links[n - 1], load, mul(half, -1.), [0., 0., 0.1]);
    w.joints.push(j);
    w.pass(links[n - 1], load);
    for _ in 0..120 { w.step() }
    w.joints[n].on = false;
    // Stretched by a load two hundred times a link's, it springs back as that drops off. From then
    // on it never drives itself: what it has left to lose only gets less.
    for _ in 0..40 { w.step() }
    let low: f64 = (0..n).map(|i| -mass * 9.81 * step * (i as f64 + 0.5)).sum();
    let left = |w: &World| links.iter().map(|l| w.bodies[*l].energy() + mass * 9.81 * w.bodies[*l].at.x[2]).sum::<f64>() - low;
    let first = left(&w);
    for _ in 0..560 { w.step(); assert!(left(&w) < first * 1.05, "{} J, and {first} before", left(&w)) }
    assert!(left(&w) < first * 0.3, "{} J left of {first}", left(&w));
    // In a little more air it hangs still.
    for l in &links { w.bodies[*l].damp = 3. }
    for _ in 0..600 { w.step() }
    let spin = links.iter().map(|l| len(w.bodies[*l].w)).fold(0., f64::max);
    assert!(spin < 0.3, "it still turns {spin:.2} radians a second");
}

const CRATE: &str = "c = Asset('SM_Crate')\nfor z in (.02, .38):\n    for i in range(4):\n        c.box((.4, .096, .02), at=(0, -.15 + i * .1, z), mat='PinePlanks')\nfor k in (-.19, .19):\n    c.box((.02, .4, .34), at=(k, 0, .2), mat='PinePlanks')\n    c.box((.36, .02, .34), at=(0, k, .2), mat='PinePlanks')\nc.done()\n";
const MAN: &str = "f = Figure('SK_Man')\nf.human(tris=4000)\nf.done()\nw = f.clip('Walk', loop=True)\nw.walk(speed=1.3)\n";

/// Built by an engine of its own, to look at what came out.
fn figures(code: &str) -> Vec<std::sync::Arc<relay_art::rig::Figure>> {
    let e = relay_art::engine::Engine::default();
    let r = e.recipe("t.star", code).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().map(|m| m.figure).collect()
}

fn rest_turn(f: &relay_art::rig::Figure, bone: &str) -> Q { relay_art::rig::globals(&f.joints, &f.rest())[f.joints.iter().position(|j| j.name == bone).unwrap()].r.map(f64::from) }
fn lowest(f: &relay_art::rig::Figure, pose: &[relay_art::rig::math::Trs]) -> f32 { f.posed(pose, &[]).iter().map(|p| p[2]).fold(f32::MAX, f32::min) }

#[test]
fn what_is_dropped_in_heaps_lies_on_and_in_nothing() {
    let t = Recipes::new("heap");
    let code = format!("{CRATE}t = Asset('SM_Table')\nt.box((1.2, .8, .05), at=(0, 0, .7), mat='Oak')\nfor x in (-.5, .5):\n    for y in (-.3, .3):\n        t.box((.08, .08, .675), at=(x, y, .3375), mat='Oak')\nt.done()\nb = Asset('SM_Book')\nb.box((.16, .22, .04), at=(0, 0, .02), mat='Leather')\nb.done()\nput(t, (0, 0, 0))\nphysics.scatter(b, n=6, on=t)\nphysics.pile(c, n=8, at=(3, 0, 0))\nput(c, (0, 3, 0))\nput(c, (0.1, 3, .4))\nphysics.settle(c)\nphysics.drop(b, at=(0, 3, 1.5), rot=(40, 10, 0))\n");
    let v = t.ask("query", &code, json!({"q": {"layout": true}}));
    assert_eq!((v["ok"].as_bool(), v["placed"].as_u64()), (Some(true), Some(18)), "{v}");
    assert_eq!(v["findings"].as_array().map(Vec::len), Some(0), "{v}");
    let v = t.ask("query", &code, json!({"q": {"physics": true}}));
    assert_eq!(v["physics"]["holds"], true, "{v}");
    // Again, by another engine that remembers nothing: to the last digit the same.
    let placed = |t: &Recipes| { let v = t.ask("export", &code, json!({"dir": "out"})); assert_eq!(v["ok"], true, "{v}"); serde_json::from_slice::<Value>(&std::fs::read(t.root.join("out/manifest.json")).unwrap()).unwrap()["placed"].clone() };
    let one = placed(&t);
    assert_eq!(one.as_array().map(Vec::len), Some(18));
    assert_eq!(one, placed(&Recipes::new("heap2")));
    // What lies on the table lies on the table.
    assert_eq!(one.as_array().unwrap().iter().filter(|p| p["asset"] == "SM_Book" && p["at"][1].as_f64().unwrap() < 1. && (p["at"][2].as_f64().unwrap() - 0.72).abs() < 0.15).count(), 6, "{one}");
}

#[test]
fn a_crate_that_falls_breaks_and_says_when_it_struck() {
    let t = Recipes::new("crate");
    let code = format!("{CRATE}s = physics.sim('Falls')\ns.add(c, at=(0, 0, 2), rot=(20, 10, 0), breaks=4)\n");
    let v = t.ask("export", &code, json!({"dir": "out"}));
    assert_eq!(v["ok"], true, "{v}");
    let m: Value = serde_json::from_slice(&std::fs::read(t.root.join("out/manifest.json")).unwrap()).unwrap();
    let c = &m["figures"][0]["clips"][0];
    // From where its lowest corner is, near two metres: 0.6 s.
    let at = c["hits"][0]["t"].as_f64().unwrap();
    assert!((0.55..0.64).contains(&at) && c["hits"][0]["on"] == "floor" && c["hits"][0]["stuff"][0] == "wood", "{c}");
    assert!(c["broke"][0]["into"].as_u64().unwrap() > 2, "{c}");
    // As many as there are sounds, each on a bone the figure has.
    let bones: Vec<String> = figures(&code)[0].joints.iter().map(|j| j.name.clone()).collect();
    let hits = c["hits"].as_array().unwrap();
    assert!((3..40).contains(&hits.len()) && hits.iter().all(|h| bones.iter().any(|b| h["bone"] == *b)), "{} {hits:?}", hits.len());
    let f = &figures(&code)[0];
    let last = f.clips[0].frames.last().unwrap();
    assert!(f.joints.len() > 6 && lowest(f, last) > -0.003, "{} bones, lowest {}", f.joints.len(), lowest(f, last));
    // It ends lying still.
    let before = &f.clips[0].frames[f.clips[0].frames.len() - 4];
    assert!(last.iter().zip(before).all(|(a, b)| (0..3).all(|k| (a.t[k] - b.t[k]).abs() < 2e-3)));
}

#[test]
fn a_rope_that_is_cut_lets_go_and_one_that_is_seen_has_links() {
    let f = &figures(&format!("{CRATE}s = physics.sim('Cut')\ns.add(c, at=(0, 0, 1.5))\ns.rope('Crate', (0, 0, 1.9), (0, 0, 2.9), link=.06, until=.5)\n"))[0];
    let c = &f.clips[0];
    let crate_ = f.joints.iter().position(|j| j.name == "Crate").unwrap();
    assert!(f.joints.iter().filter(|j| j.name.starts_with("rope1_")).count() > 8);
    let z = |t: f32| c.at(t)[crate_].t[2];
    assert!((z(0.45) - 1.5).abs() < 0.02 && z(2.) < 0.02, "{} then {}", z(0.45), z(2.));
}

#[test]
fn a_lamp_hangs_from_a_hand_and_a_loop_closes() {
    let f = &figures(&format!("l = Asset('SM_Lamp')\nl.box((.1, .1, .16), at=(0, 0, .08), mat='Iron')\nl.done()\n{MAN}f.chain('hand_l', holds=l, long=.3, name='lamp')\nf.necklace()\n"))[0];
    let find = |n: &str| f.joints.iter().position(|j| j.name == n).unwrap_or_else(|| panic!("{n} of {:?}", f.joints.iter().map(|j| &j.name).collect::<Vec<_>>()));
    let (hand, load) = (find("hand_l"), f.joints.len() - 1);
    assert!(f.chains.len() == 2 && f.joints[load].name.starts_with("necklace"));
    let lamp = f.joints.iter().rposition(|j| j.name.starts_with("lamp")).unwrap();
    let rest = relay_art::rig::globals(&f.joints, &f.rest());
    let d = sub(wide(rest[lamp].t), wide(rest[hand].t));
    // Its own height above where its bone is, and the chain.
    assert!(d[0].hypot(d[1]) < 0.02 && (-0.5..-0.4).contains(&d[2]), "it hangs {d:?} from the hand");
    let c = &f.clips[0];
    let (first, last) = (relay_art::rig::globals(&f.joints, &c.frames[0]), relay_art::rig::globals(&f.joints, c.frames.last().unwrap()));
    assert!(first.iter().zip(&last).all(|(a, b)| len(sub(wide(a.t), wide(b.t))) < 1e-3), "the loop does not close");
    // Never longer than it is, never through the floor, and it does swing.
    let far: Vec<f64> = c.frames.iter().map(|p| { let g = relay_art::rig::globals(&f.joints, p); len(sub(wide(g[lamp].t), wide(g[hand].t))) }).collect();
    assert!(far.iter().all(|x| *x < 0.5) && c.frames.iter().map(|p| relay_art::rig::globals(&f.joints, p)[lamp].t[1]).fold((f32::MAX, f32::MIN), |(a, b), y| (a.min(y), b.max(y))) != (0., 0.));
    // The necklace stays round the neck.
    let neck = find("neck_01");
    for p in &c.frames { let g = relay_art::rig::globals(&f.joints, p); for j in 0..f.joints.len() { if f.joints[j].name.starts_with("necklace") { assert!(len(sub(wide(g[j].t), wide(g[neck].t))) < 0.4, "{} left the neck", f.joints[j].name) } } }
}

#[test]
fn a_body_let_go_falls_on_from_the_clip_and_lies_on_the_floor() {
    let f = &figures(&format!("{MAN}d = f.clip('Death')\nd.use(clip='Walk')\nd.ragdoll(start=.5, push=(.3, 2, 0))\nh = f.clip('Hit')\nh.use(clip='Walk')\nh.ragdoll(start=.2, push=(0, 1.4, 0), only='spine_01', back=.5)\n"))[0];
    let (walk, dead, hit) = (&f.clips[0], &f.clips[1], &f.clips[2]);
    let find = |n: &str| f.joints.iter().position(|j| j.name == n).unwrap();
    // Until then it is the walk, to the bit.
    assert_eq!(walk.frames[..15], dead.frames[..15]);
    let last = dead.frames.last().unwrap();
    let g = relay_art::rig::globals(&f.joints, last);
    assert!(g[find("pelvis")].t[2] < 0.3 && g[find("head")].t[2] < 0.35, "pelvis {:?} head {:?}", g[find("pelvis")].t, g[find("head")].t);
    assert!((0..dead.frames.len()).all(|i| lowest(f, &dead.frames[i]) > -0.035), "through the floor: {:?}", dead.frames.iter().map(|p| lowest(f, p)).fold(f32::MAX, f32::min));
    // Thrown back, back is where it lies; and it is as long as it was, limb by limb.
    assert!(g[find("head")].t[1] > 0.2, "{:?}", g[find("head")].t);
    for (j, t) in last.iter().enumerate() { if ["calf_l", "foot_l", "lowerarm_r", "hand_r"].contains(&f.joints[j].name.as_str()) { assert!((relay_mesh::math::len(t.t) - relay_mesh::math::len(f.joints[j].rest.t)).abs() < 1e-3) } }
    assert!(!dead.physics.hits.is_empty() && dead.physics.hits.iter().all(|h| h.t >= 0.5));
    // A knee bends back, and as far as knees do: where the shin points, seen from the thigh.
    for p in &dead.frames {
        let g = relay_art::rig::globals(&f.joints, p);
        for s in ["l", "r"] {
            let at = |n: &str| wide(g[find(&format!("{n}_{s}"))].t);
            let ahead = turn(g[find(&format!("thigh_{s}"))].r.map(f64::from), turn(qinv(rest_turn(f, &format!("thigh_{s}"))), [0., -1., 0.]));
            let shin = unit(sub(at("foot"), at("calf")));
            assert!(dot(shin, ahead) < 0.25, "a knee bent forward: {}", dot(shin, ahead));
        }
    }
    // Hit, only what is above the hips gives, and it is back in the walk after.
    assert_eq!(walk.frames[10][find("thigh_l")], hit.frames[10][find("thigh_l")]);
    assert_ne!(walk.frames[10][find("head")], hit.frames[10][find("head")]);
    let (a, b) = (walk.frames.last().unwrap(), hit.frames.last().unwrap());
    assert!(a.iter().zip(b).all(|(a, b)| (0..3).all(|k| (a.t[k] - b.t[k]).abs() < 1e-4) && (0..4).all(|k| (a.r[k] - b.r[k]).abs() < 1e-3)));
}

#[test]
fn an_engine_is_told_the_bodies_and_the_blows() {
    let t = Recipes::new("told");
    let v = t.ask("export", &format!("{MAN}d = f.clip('Death')\nd.use(clip='Walk')\nd.ragdoll(start=.5, push=(.3, 2, 0))\n"), json!({"dir": "out"}));
    assert_eq!(v["ok"], true, "{v}");
    let m: Value = serde_json::from_slice(&std::fs::read(t.root.join("out/manifest.json")).unwrap()).unwrap();
    let f = &m["figures"][0];
    let bodies = f["ragdoll"]["bodies"].as_array().unwrap();
    let mass: f64 = bodies.iter().map(|b| b["mass_kg"].as_f64().unwrap()).sum();
    assert!((12..24).contains(&bodies.len()) && (50. ..100.).contains(&mass), "{} bodies, {mass} kg", bodies.len());
    // What passes through what: named by bones that are bodies, never two of a joint, which always do.
    let (named, joints) = (|b: &Value| bodies.iter().any(|o| o["bone"] == *b), f["ragdoll"]["constraints"].as_array().unwrap());
    let pass: Vec<(&str, &str)> = f["ragdoll"]["pass"].as_array().unwrap().iter().map(|p| { assert!(named(&p[0]) && named(&p[1]), "{p}"); (p[0].as_str().unwrap(), p[1].as_str().unwrap()) }).collect();
    assert!(pass.contains(&("neck_01", "upperarm_l")) && !pass.iter().any(|p| ["hand_l", "foot_l"].contains(&p.1) || joints.iter().any(|j| (&j["on"], &j["bone"]) == (&json!(p.0), &json!(p.1)))), "{pass:?}");
    let death = f["clips"].as_array().unwrap().iter().find(|c| c["name"] == "Death").unwrap();
    assert!(!death["hits"].as_array().unwrap().is_empty() && death["hits"].as_array().unwrap().iter().all(|h| h["stuff"][0] == "flesh"), "{death}");
}

#[test]
fn what_it_is_asked_it_knows() {
    let t = Recipes::new("asked");
    let ask = |code: &str, q: Value| { let v = t.ask("query", code, json!({"q": q})); assert_eq!(v["ok"], true, "{v}"); v["physics"].clone() };
    let v = ask("a = Asset('SM_Cube')\na.box((.1, .1, .1), at=(0, 0, .05), mat='Steel')\na.done()\n", json!({"physics": "SM_Cube"}));
    assert!((v["mass_kg"].as_f64().unwrap() - 7.85).abs() < 0.1 && (v["tips_at_deg"].as_f64().unwrap() - 45.).abs() < 1., "{v}");
    let v = ask("a = Asset('SM_Post')\na.box((.1, .1, 1), at=(0, 0, .5), mat='Oak')\na.done()\nput(a, (0, 0, 0))\nput(a, (.099, 0, 1), rot=(0, 0, 0))\n", json!({"physics": true}));
    assert_eq!(v["holds"], false, "{v}");
}

#[test]
fn odd_words_are_answered_and_nothing_panics() {
    let e = relay_art::engine::Engine::default();
    let fault = |code: &str| -> String {
        match e.recipe("t.star", code) {
            Err(e) => e.to_string(),
            Ok(r) => match e.figures(None, &r, &[]) { Err(e) => e.to_string(), Ok(_) => e.level(None, &r).err().map_or_else(|| panic!("should fail: {code}"), |e| e.to_string()) },
        }
    };
    let a = "a = Asset('SM_A')\na.box((.2, .2, .2), mat='Oak')\na.done()\n";
    for (code, says) in [
        ("physics.pile('SM_No')\n".to_string(), "SM_No"),
        (format!("{a}physics.pile(a, n=0)\n"), "n"),
        (format!("{a}physics.drop(a, at=(float('nan'), 0, 0))\n"), "is not a number"),
        (format!("{a}physics.scatter(a, on='SM_B')\n"), "not placed"),
        (format!("{a}physics.drop(a, made_of='cheeze')\n"), "cheeze"),
        (format!("{a}physics.drop(a, mass=-1)\n"), "kilograms"),
        ("physics.sim('S')\n".to_string(), "nothing that moves"),
        (format!("{a}s = physics.sim('S')\ns.add(a)\ns.hinge('B', at=(0, 0, 0))\n"), "\"B\""),
        (format!("{a}s = physics.sim('S')\ns.add(a, breaks=3)\n"), "breaks into nothing"),
        (format!("{a}s = physics.sim('S')\ns.add(a)\ns.rope('A', (0, 0, .1), (0, 0, 3), long=1)\n"), "apart"),
        (format!("{MAN}f.chain('hand_x')\n"), "hand_x"),
        (format!("{MAN}f.chain('hand_l', holds='SM_No')\n"), "SM_No"),
        (format!("{MAN}f.chain('hand_l', long=30, link=.004)\n"), "links"),
        (format!("{MAN}f.necklace(long=.1)\n"), "neck"),
        (format!("{MAN}w.ragdoll()\n"), "loop"),
        (format!("{MAN}d = f.clip('D', 1)\nd.ragdoll(only='hans_l')\n"), "hand_l"),
        (format!("{MAN}d = f.clip('D', 1)\nd.ragdoll(start=4)\n"), "long"),
        (format!("{MAN}d = f.clip('D', 1)\nd.ragdoll(push=(400, 0, 0))\n"), "metres a second"),
    ] {
        let e = fault(&code);
        assert!(e.contains(says) && e.contains("t.star:"), "{e}\nwanted: {says}");
    }
    // Tiny, huge, flat, far apart: all of it falls and ends somewhere.
    for size in ["(.001, .001, .001)", "(300, 300, 40)", "(.5, .5, .0004)", "(9, .002, .002)"] {
        let f = &figures(&format!("a = Asset('SM_A')\na.box({size}, mat='Oak')\na.done()\ns = physics.sim('S', seconds=1)\ns.add(a, at=(0, 0, 30))\ns.add(a, at=(500, 0, 30), rot=(10, 20, 30))\n"))[0];
        assert!(f.clips[0].frames.iter().flatten().all(|t| t.t.iter().chain(&t.r).all(|x| x.is_finite())), "{size}");
    }
}

/// Readings, not a check: `cargo test --release --test physics how_fast -- --ignored --nocapture`.
#[test]
#[ignore]
fn how_fast() {
    let best = |name: &str, go: &dyn Fn()| {
        let ms = (0..5).map(|_| { let t = std::time::Instant::now(); go(); t.elapsed().as_secs_f64() * 1e3 }).fold(f64::MAX, f64::min);
        println!("{name}: {ms:.0} ms");
    };
    best("200 boxes falling in a heap, 3 s", &|| {
        let mut w = World::default();
        let mut d = Dice(5);
        for i in 0..200 { put(&mut w, block([d.from(0.2, 0.4), d.from(0.1, 0.4), d.from(0.1, 0.4)], 600.), [d.from(-1., 1.), d.from(-1., 1.), 0.4 + (i / 8) as f64 * 0.5], [d.from(0., 360.), d.from(-80., 80.), 0.]); }
        run(&mut w, 3.);
    });
    best("a wall of 200 bricks standing, 3 s", &|| {
        let mut w = World::default();
        for i in 0..200 { put(&mut w, block([0.24, 0.12, 0.115], 1900.), [(i % 10) as f64 * 0.25 + if i / 10 % 2 == 0 { 0. } else { 0.12 }, 0., 0.0575 + (i / 10) as f64 * 0.116], O); }
        run(&mut w, 3.);
    });
    // A body made once, and only what is asked of it anew each time.
    let t = Recipes::new("fast");
    let man = "f = Figure('SK_Man')\nf.human(tris=8000)\nf.done()\nw = f.clip('Walk', loop=True)\nw.walk(speed=1.3)\n";
    t.build(man);
    let n = std::cell::Cell::new(0);
    let next = || { n.set(n.get() + 1); n.get() };
    let own = |name: &str, more: &dyn Fn(usize) -> String| best(name, &|| { t.build(&format!("{man}{}", more(next()))); });
    own("a body and its walk, nothing new", &|_| String::new());
    own("and a new clip of a few keys, to compare", &|n| format!("d = f.clip('Death', 1.6)\nd.key(0, 'spine_01', rot=({}, 0, 0))\n", 2. + n as f64 * 0.01));
    own("and a ragdoll out of the walk", &|n| format!("d = f.clip('Death')\nd.use(clip='Walk')\nd.ragdoll(start=.5, push=(.4, {}, 0))\n", 2. + n as f64 * 0.01));
    let e = relay_art::engine::Engine::default();
    let r = e.recipe("t.star", &format!("{man}d = f.clip('Death')\nd.use(clip='Walk')\n")).unwrap();
    let f = e.figures(None, &r, &[]).unwrap()[0].figure.clone();
    let want = relay_art::physics::ragdoll::Ragdoll { start: 0.5, push: [0.4, 2., 0.], at: None, fade: 0.45, only: None, back: None, seconds: None, strong: 1. };
    best("the ragdoll alone", &|| { let mut c = f.clips[1].clone(); relay_art::physics::ragdoll::fall(&f, &mut c, &want).unwrap(); });
    own("and a lamp on a chain through the walk", &|n| format!("a = Asset('SM_L')\na.box((.1, .1, .15), mat='Iron')\na.done()\nf.chain('hand_l', holds=a, long={})\n", 0.3 + n as f64 * 0.001));
    own("and a necklace through the walk", &|n| format!("f.necklace(long={})\n", 0.55 + n as f64 * 0.001));
}

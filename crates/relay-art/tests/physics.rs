//! Bodies against what is known of them: falls, slides, swings, stacks, and what is kept in a blow.

use relay_art::physics::m::*;
use relay_art::physics::shape::*;
use relay_art::physics::world::*;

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

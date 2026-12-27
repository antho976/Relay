//! Things with weight in C (`c/physics`) beside `src/physics`, bit for bit and step by step: turns, pieces, meetings, worlds of every kind,
//! and the things a recipe makes of its assets. PHYS=.. only worlds and recipes with that in their name.

#[path = "c_mesh/both.rs"]
#[allow(dead_code)]
mod mesh;
#[path = "c_rig/both.rs"]
#[allow(dead_code)]
mod rig;
#[path = "c_physics/both.rs"]
mod both;

use both::*;
use mesh::c::{List, Mem};
use rayon::prelude::*;
use relay_art::engine::{Built, Engine};
use relay_art::physics::contact::{self, Hint};
use relay_art::physics::m::*;
use relay_art::physics::shape::*;
use relay_art::physics::stuff;
use relay_art::physics::thing::{Made, Thing};
use relay_art::physics::world::*;
use rig::Keep;
use std::sync::{Arc, OnceLock};

fn wanted(name: &str) -> bool { std::env::var("PHYS").map_or(true, |w| name.contains(&w)) }
fn bits(v: &[f64]) -> Vec<u64> { v.iter().map(|x| mesh::d(*x)).collect() }
fn any(d: &mut Dice, k: f64) -> V { [d.from(-k, k), d.from(-k, k), d.from(-k, k)] }

#[test]
fn turns() {
    let mut d = Dice(3);
    let odd = [0., -0., 1., -1., 1e-9, -1e-9, 1e-160, 1e30, f64::INFINITY, f64::NAN, 0.5, std::f64::consts::PI, std::f64::consts::TAU];
    let mut n = 0;
    let mut one = |v: V, u: V, q: Q, p: Q, t: f64| unsafe {
        let m = mat(q);
        let r = |x: f64| format!("{v:?} {u:?} {q:?} {p:?} {t}: {x}");
        assert_eq!(bits(&exp(v)), bits(&dq_exp(D3(v)).0), "exp {}", r(0.));
        assert_eq!(bits(&log(q)), bits(&dq_log(Dq(q)).0), "log {}", r(0.));
        assert_eq!(bits(&slerp(q, p, t)), bits(&dq_slerp(Dq(q), Dq(p), t).0), "slerp {}", r(0.));
        assert_eq!(bits(&quat(&m)), bits(&dq_of(&D33(m)).0), "quat {}", r(0.));
        assert_eq!(bits(&between(v, u)), bits(&dq_between(D3(v), D3(u)).0), "between {}", r(0.));
        assert_eq!(bits(&euler(v)), bits(&dq_euler(D3(v)).0), "euler {}", r(0.));
        assert_eq!(bits(&degrees(q)), bits(&dq_degrees(Dq(q)).0), "degrees {}", r(0.));
        assert_eq!(bits(inverse(&m).as_flattened()), bits(d33_inverse(&D33(m)).0.as_flattened()), "inverse {}", r(0.));
        let x = Pose::new(v, q);
        assert_eq!(bits(x.xf().0.as_flattened()), bits(dpose_xf(&pose(&x)).0.as_flattened()), "xf");
        n += 9;
    };
    for _ in 0..20000 {
        let k = [1., 1e-4, 200., 3.][d.roll() as usize % 4];
        let (v, u, q, p) = (any(&mut d, k), any(&mut d, k), d.turn(), d.turn());
        let t = d.one();
        one(v, u, q, p, t);
        one(unit(v), unit(mul(v, -1.)), qnorm([v[0], 0., 0., u[0]]), q, d.one());
    }
    for a in odd { for b in odd { for c in odd { one([a, b, c], [b, c, a], [a, b, c, 0.5], [c, a, 0., b], a); one([a, 0., 0.], [b, 0., 0.], qnorm([a, b, c, b]), STILL, c) } } }
    let (mut a, mut b) = (Dice(99), 99u64);
    for _ in 0..5000 { assert_eq!(bits(&a.turn()), bits(&unsafe { phdice_turn(&mut b) }.0)); assert_eq!(a.0, b); n += 1 }
    println!("{n} turns");
}

#[test]
fn stuffs() {
    let (mut m, mut n) = (Mem::new(), 0);
    let mut names: Vec<String> = stuff::names().into_iter().map(String::from).collect();
    names.extend(["", "?", "M_OakPlanks", "oakPlanks2", "WroughtIron", "Ironwood", "GoldenRod", "GOLD", "blockade", "Clogged", "CATALOG", "log_01", "Étain", "ÉtainGold", "écorce wood", "wood\u{130}", "ǅgold", "ßwood", "Σιδερο", "Goldİ", "M_Steel_Iron", "ash", "Ashlar", "dash", "crash barrier", "Book7Page", "x1y2rope3", "RUBBERtyre", "HTMLGlass", "glassHTML", "mud-brick", "a", "9", "_", "__wood__", "木wood木", "wood木", "\u{1F600}Gold"].map(String::from));
    let mut d = Dice(8);
    let bits_ = ["Oak", "iron", "GOLD", "log", "ash", "_", "-", "7", "e", "S", "É", "ß", "木", " ", "Leaf", "tin", "plate", "ice", "Spice", "horn", "thorn", "fur", "Fur", "nace"];
    for _ in 0..20000 { let k = 1 + d.roll() as usize % 5; names.push((0..k).map(|_| bits_[d.roll() as usize % bits_.len()]).collect()) }
    for s in &names {
        let mut k = Keep::default();
        let c = k.text(s);
        for (r, c) in [(stuff::named(s), unsafe { phys_stuff_named(c).as_ref() }), (stuff::of(s), unsafe { phys_stuff_of(&mut *m, c).as_ref() })] {
            let (mut x, mut y) = (Bits::default(), Bits::default());
            both::stuff(&mut x, r.as_ref()); cstuff(&mut y, c);
            same(&format!("stuff of {s:?}"), &x, &y);
            n += !x.0.is_empty() as usize;
        }
    }
    println!("{n} of {} names say a stuff", names.len() * 2);
}

/// Pieces of every kind: round ones, hulls of few points and of many, flat, tiny, far off, long.
fn shapes(d: &mut Dice) -> Vec<Convex> {
    let mut out = vec![Convex::ball(O, 0.3), Convex::ball([5., 0., 1.], 1e-4), Convex::capsule([0., 0., -0.4], [0., 0.1, 0.5], 0.1), Convex::capsule(O, O, 0.2), Convex::block([-0.5; 3], [0.5; 3]), Convex::block([-3., -0.001, -0.4], [2., 0.001, 0.4]), Convex::block([0.; 3], [0.; 3]), Convex::triangle([[0.; 3], [1., 0., 0.], [0., 1., 0.2]]), Convex::triangle([[0.; 3], [1., 0., 0.], [2., 0., 0.]])];
    for (n, size, at) in [(4, [1., 1., 1.], O), (5, [1., 1., 0.01], O), (8, [0.2, 2., 0.1], O), (12, [1.; 3], [40., -20., 3.]), (18, [1., 1., 0.], O), (30, [0.4, 0.3, 0.9], O), (60, [1.; 3], O), (200, [0.01; 3], O), (400, [1., 1., 0.3], O), (700, [2., 1., 1.], O), (6, [1., 0., 0.], O), (7, [0.; 3], O), (1, [1.; 3], O), (2, [1.; 3], O), (3, [1.; 3], O)] {
        // Within a block, and on a ball: there every point is a corner.
        for round in [false, true] {
            let p: Vec<V> = (0..n).map(|_| { let v = any(d, 0.5); let v = if round { mul(unit(v), 0.5) } else { v }; add(at, [v[0] * size[0], v[1] * size[1], v[2] * size[2]]) }).collect();
            out.extend(Convex::hull(&p));
        }
    }
    out
}

#[test]
fn pieces_themselves() {
    let mut d = Dice(21);
    let (mut m, mut k) = (Mem::new(), Keep::default());
    let mp: Mp = &mut *m;
    let mut n = 0;
    let mut one = |what: &str, r: Option<Convex>, c: Option<CConvex>| {
        let (mut x, mut y) = (Bits::default(), Bits::default());
        if let Some(r) = &r { convex(&mut x, r) }
        if let Some(c) = &c { cconvex(&mut y, c) }
        same(what, &x, &y);
        n += 1;
    };
    unsafe {
        for _ in 0..200 {
            let (a, b, r, by) = (any(&mut d, 2.), any(&mut d, 0.1), d.one(), Pose::new(any(&mut d, 3.), d.turn()));
            one("ball", Some(Convex::ball(a, r)), Some(convex_ball(mp, D3(a), r)));
            one("capsule", Some(Convex::capsule(a, b, r)), Some(convex_capsule(mp, D3(a), D3(b), r)));
            one("block", Some(Convex::block(a, add(a, b.map(f64::abs)))), Some(convex_block(mp, D3(a), D3(add(a, b.map(f64::abs))))));
            one("triangle", Some(Convex::triangle([a, b, by.x])), Some(convex_triangle(mp, &[a, b, by.x])));
        }
        let round: [(usize, f64, V, bool); 17] = [(0, 1., [1.; 3], false), (1, 1., [1.; 3], false), (2, 1., [1.; 3], false), (3, 1., [1.; 3], false), (4, 1., [1.; 3], false), (9, 1., [1.; 3], false), (50, 1., [1.; 3], false), (50, 1., [1.; 3], true), (300, 1., [1., 1., 0.2], true), (900, 1., [1.; 3], true), (1500, 1., [1.; 3], false), (40, 1., [1., 1., 0.], false), (40, 1., [1., 1., 1e-7], false), (40, 1e-5, [1.; 3], false), (40, 1e4, [1.; 3], true), (30, 1., [1., 0., 0.], false), (30, 0., [1.; 3], false)];
        for (many, size, by, ball) in round { for _ in 0..(if many > 200 { 2 } else { 12 }) {
            let how = if d.one() < 0.3 { 100. } else { 0.1 };
            let off = any(&mut d, how);
            let p: Vec<V> = (0..many).map(|_| { let v = any(&mut d, 1.); let v = if ball { unit(v) } else { v }; add(off, std::array::from_fn(|i| v[i] * by[i] * size)) }).collect();
            // On a grid many lie in one plane and many are twice there.
            let grid: Vec<V> = p.iter().map(|q| q.map(|x| (x * 3.).round() / 3.)).collect();
            for p in [p, grid] {
                let mut c = std::mem::zeroed();
                let got = convex_hull(mp, k.list(p.clone()), &mut c);
                one(&format!("hull of {many}, {size}, {by:?}"), Convex::hull(&p), got.then_some(c));
            }
        } }
        let mut asked = 0;
        for (i, s) in shapes(&mut d).iter().enumerate() {
            let c = give(&mut k, s);
            let by = Pose::new(any(&mut d, 3.), d.turn());
            one("moved", Some(s.moved(&by)), Some(convex_moved(mp, &c, &pose(&by))));
            assert_eq!(s.volume().to_bits(), convex_volume(&c).to_bits(), "volume of {i}");
            let mut fans = rig::none();
            convex_fans(mp, &c, &mut fans);
            assert_eq!(s.fans().map(|t| bits(t.as_flattened())).collect::<Vec<_>>(), fans.get().iter().map(|t| bits(t.as_flattened())).collect::<Vec<_>>(), "fans of {i}");
            for j in 0..400 {
                let (v, p) = (if j < 6 { std::array::from_fn(|k| if k == j % 3 { [1., -1.][j / 3] } else { 0. }) } else { any(&mut d, 1.) }, add(s.middle, any(&mut d, s.reach)));
                let from = d.roll() as usize % s.p.len();
                assert_eq!(s.far(v, from), convex_far(&c, D3(v), from), "far of {i}");
                assert_eq!(s.side(v).map(|s| bits(&s.n)), convex_side(&c, D3(v)).as_ref().map(|s| bits(&s.n)), "side of {i}");
                assert_eq!(s.holds(p, 0.01), convex_holds(&c, D3(p), 0.01), "holds, {i}");
                asked += 3;
            }
            for _ in 0..60 {
                let (t, x, z, mut at) = (mat(d.turn()), any(&mut d, 0.3), d.from(-1., 1.) * s.reach + s.middle[2], D3::default());
                let (r, c) = (s.under(&t, x, z), convex_under(&c, &D33(t), D3(x), z, &mut at));
                assert_eq!((r.0.to_bits(), bits(&r.1)), (c.to_bits(), bits(&at.0)), "{i} under {z}");
                asked += 1;
            }
        }
        println!("{n} pieces made, {asked} asked of them");
    }
}

#[test]
fn meetings() {
    let mut d = Dice(5);
    let all = shapes(&mut d);
    let (mut m, mut k) = (Mem::new(), Keep::default());
    let mp: Mp = &mut *m;
    let c: Vec<CConvex> = all.iter().map(|s| give(&mut k, s)).collect();
    let (mut asked, mut met, mut sides) = (0, 0, 0);
    let mut room = room();
    for i in 0..all.len() { for j in 0..all.len() { 
        let (a, b) = (&all[i], &all[j]);
        for n in 0..6 {
            // Square on each other as often as any way; near, touching and deep; each looked at again as it goes by.
            let q = if n % 3 == 0 { STILL } else if n % 3 == 1 { euler([90. * (n as f64), 0., 45.]) } else { d.turn() };
            let t = mat(q);
            let far = (a.reach + b.reach) * d.from(0., 1.05);
            let way = if n % 2 == 0 { [0., 0., 1.] } else { unit(any(&mut d, 1.)) };
            let mut x = sub(add(a.middle, mul(way, far)), on(&t, b.middle));
            let (mut h, most) = (Hint::default(), [0.01, 0.3, 0., 0.002][n % 4]);
            let step = mul(unit(any(&mut d, 1.)), 0.01 * a.reach);
            for s in 0..5 {
                let mut ch = hint(&h);
                let mut out = CMeeting::default();
                let r = contact::meet(a, b, &t, x, &mut h, most);
                let is = unsafe { phmeet_pieces(mp, &mut room, &c[i], &c[j], &D33(t), D3(x), &mut ch, most, &mut out) };
                same(&format!("{i} meets {j} the way {n}, look {s}"), &meeting(r.as_ref()), &cmeeting(is, &out));
                let hh = hint(&h);
                assert_eq!((bits(&hh.n), hh.a, hh.b), (bits(&ch.n), ch.a, ch.b), "{i} meets {j} the way {n}, look {s}: what it keeps");
                asked += 1; met += is as usize;
                x = add(x, step);
            }
        }
        if a.p.len() == 3 { for _ in 0..40 {
            let (t, x, most) = (mat(d.turn()), sub(add(a.middle, any(&mut d, a.reach + b.reach)), b.middle), d.from(0., 0.2));
            let mut out = CMeeting::default();
            let r = contact::meet_side(a, b, &t, x, most);
            let is = unsafe { phmeet_side(mp, &mut room, &c[i], &c[j], &D33(t), D3(x), most, &mut out) };
            same(&format!("side {i} meets {j}"), &meeting(r.as_ref()), &cmeeting(is, &out));
            asked += 1; sides += is as usize;
        } }
    } }
    assert!(met * 5 > asked, "{met} of {asked}");
    println!("{asked} pairs, {met} met, {sides} on a side of the ground");
}

/// The assets of the recipes that have weight in them, and some of no use to anyone.
fn built() -> &'static Vec<Arc<Built>> {
    static ALL: OnceLock<Vec<Arc<Built>>> = OnceLock::new();
    ALL.get_or_init(|| {
        let e = Engine::default();
        let mut out: Vec<Arc<Built>> = Vec::new();
        let own = "a = Asset('SM_Sheet')\na.add(solid.box((1, 1, .4)), 'Linen')\na.done()\na = Asset('SM_Vase')\na.lathe([(0, 0), (.1, 0), (.2, .2), (.08, .4), (.1, .45), (.08, .45), (0, .1)], 'ClayPot', seg=24)\na.done(shatter=shatter(9))\n\
            a = Asset('SM_Pot')\na.lathe([(.05, 0), (.1, 0), (.2, .2)], 'ClayPot', seg=24)\na.box((.02, .02, .1), at=(.2, 0, .2), mat='Copper')\na.done()\na = Asset('SM_Odd')\na.box((1, .2, .2), mat='Zorp')\na.box((.2, .2, 1), at=(.4, 0, .6), mat='Blorp')\na.add(solid.ball(.02, at=(3, 0, 0), seg=8), 'Zorp')\na.done()\n\
            a = Asset('SM_Ring')\na.lathe([(.5, 0), (.6, 0), (.6, .1), (.5, .1), (.5, 0)], 'BrassRing', seg=32)\na.done()\na = Asset('SM_Tiny')\na.box((.002, .001, .0005), mat='Gold')\na.done()\n";
        for (name, code) in [("physics", std::fs::read_to_string(concat!(env!("CARGO_MANIFEST_DIR"), "/recipes/physics.star")).unwrap()), ("own", own.to_string())] {
            out.extend(e.build(name, &code, &[]).unwrap_or_else(|e| panic!("{name}: {e}")).1.into_iter().map(|o| o.built))
        }
        out
    })
}
fn asset(n: &str) -> &'static Arc<Built> { built().iter().find(|b| b.finished.name == n).unwrap_or_else(|| panic!("no {n}")) }

#[test]
fn things() {
    let ways = [Made::default(), Made { mass: Some(3.5), of: None }, Made { mass: None, of: Some("lead".into()) }, Made { mass: Some(-1.), of: Some("nothing".into()) }];
    let all: Vec<[usize; 3]> = built().par_iter().flat_map(|b| ways.par_iter().enumerate().map(move |(i, w)| {
        let [t, p] = made(&format!("{} {w:?}", b.finished.name), b, w, 1 + i as u32 % 2);
        [t.shapes.len(), p.looks.len(), p.shapes.len()]
    })).collect();
    let s = |i: usize| all.iter().map(|a| a[i]).sum::<usize>();
    println!("{} things: {} pieces for contacts; {} pieces they break in, of {}", all.len() * 2, s(0), s(1), s(2));
    assert!(s(1) > 100);
}

#[test]
fn grounds() {
    let (mut m, mut k, mut d) = (Mem::new(), Keep::default(), Dice(4));
    let mp: Mp = &mut *m;
    let mut soups: Vec<(String, Vec<[V; 3]>)> = built().iter().map(|b| { let m = &b.finished.mesh; (b.finished.name.clone(), m.tris().map(|t| t.map(|v| wide(m.positions[v as usize]))).collect()) }).collect();
    soups.push(("none".into(), vec![]));
    soups.push(("spoilt".into(), vec![[[f64::NAN; 3], O, O], [O, O, O], [O, [1., 0., 0.], [0., 1., 0.]], [[1., 0., 0.], [1., 1., 0.], [0., 1., 0.]], [[1., 0., 0.], [f64::INFINITY, 1., 0.], [0., 1., 0.]]]));
    let (mut near, mut meets) = (0, 0);
    for (name, t) in &soups {
        let (g, c) = (Ground::new(t), unsafe { terrain_new(mp, k.list(t.clone())) });
        let (mut x, mut y) = (Bits::default(), Bits::default());
        x.n(g.tris.len()); g.tris.iter().for_each(|t| convex(&mut x, t)); g.over.iter().flatten().for_each(|o| o.iter().for_each(|o| x.fs(o))); g.nodes.iter().for_each(|n| { x.fs(&n.lo); x.fs(&n.hi); x.n(n.from as usize); x.n(n.count as usize) }); g.order.iter().for_each(|o| x.n(*o as usize)); x.fs(&g.lo); x.fs(&g.hi);
        y.n(c.tris.n); c.tris.get().iter().for_each(|t| cconvex(&mut y, t)); c.over.get().iter().for_each(|o| (0..3).filter(|i| o.is[*i]).for_each(|i| y.fs(&o.way[i]))); c.nodes.get().iter().for_each(|n| { y.fs(&n.lo); y.fs(&n.hi); y.n(n.from as usize); y.n(n.count as usize) }); c.order.get().iter().for_each(|o| y.n(*o as usize)); y.fs(&c.lo); y.fs(&c.hi);
        same(&format!("ground of {name}"), &x, &y);
        for _ in 0..200 {
            let p: V = std::array::from_fn(|i| if g.lo[i] < g.hi[i] { d.from(g.lo[i], g.hi[i]) } else { 0. });
            let r = d.one() * 0.2;
            let (mut a, mut b): (Vec<u64>, List<u64>) = (Vec::new(), rig::none());
            g.near(p.map(|x| x - r), p.map(|x| x + r), |t| a.push(t as u64));
            unsafe { terrain_near(mp, &c, D3(p.map(|x| x - r)), D3(p.map(|x| x + r)), &mut b) };
            assert_eq!(a, b.get(), "near, {name}");
            near += a.len();
            for t in a.iter().take(8) {
                let (t, n) = (*t as usize, unit(any(&mut d, 1.)));
                let tri = &g.tris[t];
                let on_edge = lerp(tri.p[0], tri.p[1], d.one());
                assert_eq!(g.meets(t, on_edge, n), unsafe { terrain_meets(&c, t, D3(on_edge), D3(n)) }, "meets, {name}");
                meets += g.meets(t, on_edge, n) as usize;
            }
        }
    }
    println!("{} grounds, {near} near, {meets} met at an edge", soups.len());
}

// ---- figures
fn figures() -> &'static Vec<(String, relay_art::rig::Figure)> {
    static ALL: OnceLock<Vec<(String, relay_art::rig::Figure)>> = OnceLock::new();
    ALL.get_or_init(|| {
        let e = Engine::default();
        let walk = "w = f.clip('Walk', loop=True)\nw.walk(speed=1.4)\n";
        [
            ("man", format!("f.human(kind='human', age=34, tris=6000)\nf.face('smile')\n{walk}s = f.clip('Still', 1.)\ns.key(0, 'head', (0, 0, 0))\ns.key(1, 'head', (30, 0, 0))\ns.key(0, 'upperarm_l', (0, 0, 0))\ns.key(.6, 'upperarm_l', (0, -80, 0))\n")),
            ("ogre", format!("f.human(kind='ogre', tris=5000)\n{walk}")),
            ("wolf", format!("f.beast('wolf', tris=6000)\nw = f.clip('Walk', loop=True)\nw.walk(speed=1.4)\n")),
            ("post", "f.bone('root', at=[0,0,0])\nf.bone('arm', 'root', at=[0,0,.6])\nf.bone('tip', 'arm', at=[0,.1,1.3])\nf.add(solid.box((.6, .6, .5), at=(0, 0, .25)), 'Hide', bone='root')\nf.add(solid.box((.3, .3, .8), at=(0, 0, 1)), 'Hide', bone='arm')\nf.add(solid.ball(.2, at=(0, .1, 1.5), seg=12), 'Hide', bone='tip')\nc = f.clip('Bend', 1.)\nc.key(0, 'arm', (0, 0, 0))\nc.key(.5, 'arm', (40, 0, 0))\nc.key(1, 'arm', (0, 20, 0))\n".to_string()),
        ].into_iter().filter(|(n, _)| wanted(n)).map(|(n, body)| {
            let r = e.recipe("t.star", &format!("f = Figure('SK_X')\n{body}f.done()")).unwrap_or_else(|e| panic!("{n}: {e}"));
            let mut f = (*e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{n}: {e}"))[0].figure).clone();
            f.clips.iter_mut().for_each(|c| c.did.clear());
            (n.to_string(), f)
        }).collect()
    })
}

#[test]
fn bodies_of_figures() {
    for (n, f) in figures() {
        let mut odd = f.clone();
        odd.name = "bare".into();
        // Names nobody knows: by its size alone.
        odd.joints.iter_mut().enumerate().for_each(|(i, j)| j.name = format!("b{i}"));
        for f in [f, &odd] {
            let (mut m, mut k) = (Mem::new(), Keep::default());
            let c = k.figure(&f.unhaired());
            let r = relay_art::physics::flesh::limbs(f);
            same(&format!("{n}: limbs"), &limbs(&r), &climbs(&unsafe { flop_limbs(&mut *m, &c) }));
            let (r2, mut s) = (relay_art::physics::flesh::said(f), CSaid { bodies: rig::none(), joints: rig::none(), pass: rig::none() });
            let is = unsafe { flop_said(&mut *m, &c, &mut s) };
            same(&format!("{n}: said"), &r2.as_ref().map(said).unwrap_or_default(), &if is { csaid(&s) } else { Bits::default() });
            println!("{n}, {}: {} limbs, {} pairs pass", f.name, r.len(), s.pass.n);
            assert!(r.len() > 1);
        }
    }
}

#[test]
fn clips_let_go() {
    use relay_art::physics::ragdoll::Ragdoll;
    let base = Ragdoll { start: 0., push: O, at: None, fade: 0.45, only: None, back: None, seconds: None, strong: 1. };
    let asks: Vec<(&str, Ragdoll)> = vec![
        ("falls", Ragdoll { start: 0.5, push: [0.4, 2.2, 0.2], ..base.clone() }), ("sinks", base.clone()), ("braces", Ragdoll { start: 0.2, push: [0., -3., 0.], fade: 1.5, ..base.clone() }),
        ("staggers", Ragdoll { start: 0.1, push: [0., 1.2, 0.], back: Some(0.7), ..base.clone() }), ("upper body", Ragdoll { start: 0.1, push: [0., 1.5, 0.], only: Some("spine_01".into()), back: Some(0.6), ..base.clone() }),
        ("arm alone", Ragdoll { start: 0.2, only: Some("clavicle_l".into()), ..base.clone() }), ("head hit", Ragdoll { push: [5., 0., 3.], at: Some("head".into()), seconds: Some(0.8), strong: 3., ..base.clone() }),
        ("kicked", Ragdoll { push: [30., 20., 9.], seconds: Some(1.5), ..base.clone() }), ("no bone", Ragdoll { only: Some("hans_l".into()), ..base.clone() }), ("no place", Ragdoll { push: [1., 0., 0.], at: Some("spine_99".into()), ..base.clone() }),
        ("too late", Ragdoll { start: 400.25, ..base.clone() }), ("only tip", Ragdoll { only: Some("tip".into()), seconds: Some(1.), ..base.clone() }),
    ];
    let all: Vec<_> = figures().iter().flat_map(|f| f.1.clips.iter().map(move |c| (f, c))).flat_map(|x| asks.iter().map(move |a| (x, a))).collect();
    let got: Vec<[usize; 3]> = all.par_iter().enumerate().map(|(i, (((n, f), c), (how, want)))| {
        let mut c = (*c).clone();
        if c.looped && how != &"too late" { c.looped = false }
        // One of three falls on something, one where there is no floor.
        if i % 3 == 1 { c.stage.put("SM_Table".into(), { let mut m = (asset("SM_Table").finished.mesh).clone(); m.transform(&Pose::new([0., 0.9, 0.], STILL).xf()); m }) }
        if i % 7 == 3 && want.seconds.is_some() { c.stage.floor = None }
        match let_go(&format!("{n}, {}, {how}", c.name), f, &c, want, 1 + i as u32 % 2) { Ok(r) => [r.frames.len(), r.physics.hits.len(), 0], Err(_) => [0, 0, 1] }
    }).collect();
    let s = |i: usize| got.iter().map(|g| g[i]).sum::<usize>();
    println!("{} clips let go: {} frames, {} blows; {} refused in the same words", got.len() - s(2), s(0), s(1), s(2));
    assert!(s(1) > 50 || std::env::var("PHYS").is_ok());
}

// ---- what hangs, what is simulated, what is let go of in a level
const THINGS: &str = "l = Asset('SM_Lamp')\nl.box((.1, .1, .16), at=(0, 0, .08), mat='Iron')\nl.add(solid.ball(.03, at=(0, 0, .2), seg=10), 'Glass')\nl.done()\nr = Asset('SM_Censer')\nr.lathe([(0, 0), (.03, 0), (.055, .032), (.07, .06), (.058, .08), (0, .07)], 'Gold', seg=16)\nr.done()\nb = Asset('SM_Bead')\nb.add(solid.ball(.008, seg=8), 'Zorp')\nb.done()\nc = Asset('SM_Crate')\nfor z in (.02, .38):\n    for i in range(4):\n        c.box((.4, .096, .02), at=(0, -.15 + i * .1, z), mat='PinePlanks')\nfor k in (-.19, .19):\n    c.box((.02, .4, .34), at=(k, 0, .2), mat='PinePlanks')\n    c.box((.36, .02, .34), at=(0, k, .2), mat='PinePlanks')\nc.done()\nt = Asset('SM_Table')\nt.box((1.2, .8, .05), at=(0, 0, .7), mat='Oak')\nfor x in (-.5, .5):\n    for y in (-.3, .3):\n        t.box((.08, .08, .675), at=(x, y, .3375), mat='Oak')\nt.done()\nk = Asset('SM_Book')\nk.box((.16, .22, .04), at=(0, 0, .02), mat='Leather')\nk.done()\nv = Asset('SM_Vase')\nv.lathe([(0, 0), (.1, 0), (.2, .2), (.08, .4), (.1, .45), (.08, .45), (0, .1)], 'ClayPot', seg=16)\nv.done(shatter=shatter(7))\ng = Asset('SM_Floor')\ng.box((6, 6, .1), at=(0, 0, -.05), mat='Stone')\ng.box((1, 6, .3), at=(2, 0, .15), rot=(0, 12, 0), mat='Stone')\ng.done(collide='mesh')\nd = Asset('SM_Door')\nd.box((.9, .04, 2), at=(0, 0, 1), mat='OakPlanks')\nd.done()\np = Asset('SM_Painted')\np.box((.2, .2, .2), at=(0, 0, .1), mat='Iron')\np.texture({'Iron': tex.like('stone')}, size=64)\np.done()\n";
fn all_of(e: &Engine, r: &relay_art::recipe::Recipe) -> std::collections::HashMap<String, Arc<Built>> {
    let names: Vec<&String> = r.assets.iter().map(|a| &a.name).collect();
    e.some(None, r, &names).unwrap_or_else(|e| panic!("{e}"))
}

#[test]
fn what_hangs() {
    let e = Engine::default();
    let asks = [
        ("a lamp", "f.chain('hand_l', holds=l, long=.3, name='lamp')\n"), ("a necklace", "f.necklace()\n"), ("a pendant", "f.necklace(holds=b, long=.6)\nf.necklace(long=.75, link=.012, mat='Gold')\n"),
        ("a censer", "f.chain('hand_l+0,0,-.03', holds=r, strands=3, long=.42, link=.018, mat='Gold', name='censer')\n"), ("two strands", "f.chain('hand_r', holds=c, strands=2, long=.5, rope=.004, spread=.1, swing=2)\n"),
        ("at both ends", "f.chain('pelvis', to='thigh_l', long=.4, link=.02)\nf.chain('pelvis', to='thigh_r', rope=.004, holds=l, long=.5, holds_at=(0, 0, .16))\n"), ("beads", "f.chain('hand_r', link=b, long=.2, bones=5)\n"),
        ("a place", "f.chain((.2, -.1, 1.2), rope=.006, long=.3, holds=k, mass=2, swing=.2)\n"), ("painted", "f.chain('hand_l', holds=p, long=.25)\nf.chain('hand_r', holds=l, long=.25)\n"),
        ("too many links", "f.chain('hand_l', long=8, link=.004)\n"), ("no bone", "f.chain('hand_x', long=.3)\n"), ("too far", "f.chain('hand_l', to='hand_r', long=.2)\n"), ("too wide", "f.chain('hand_l', holds=c, strands=3, long=.1)\n"), ("too tight", "f.necklace(long=.2)\n"),
    ];
    let clips = "w = f.clip('Walk', loop=True)\nw.walk(speed=1.3)\ns = f.clip('Swing', .8)\ns.key(0, 'upperarm_l', (0, 0, 0))\ns.key(.3, 'upperarm_l', (0, -110, 30))\ns.key(.8, 'spine_02', (50, 0, 0))\nd = f.clip('Death')\nd.use(clip='Walk')\nd.ragdoll(start=.2, push=(.3, 2, 0), seconds=1)\n";
    let done: Vec<Option<usize>> = asks.par_iter().enumerate().filter(|(_, a)| wanted(a.0)).map(|(i, (n, ask))| {
        let r = match e.recipe("t.star", &format!("{THINGS}f = Figure('SK_Man')\nf.human(tris=4000)\nf.done()\n{ask}{clips}")) { Ok(r) => r, Err(e) => { println!("{n}: refused before: {}", e.message); return None } };
        let mut bare = (*r).clone();
        bare.figures[0].hung.clear();
        let mut f = (*e.figures(None, &bare, &[]).unwrap_or_else(|e| panic!("{n}: {e}"))[0].figure).clone();
        f.look = Default::default();
        f.maps = None;
        if i % 3 == 0 { f.clips[1].stage.put("SM_Table".into(), asset("SM_Table").finished.mesh.clone()) }
        let files = e.files(None, &r).unwrap();
        hung(n, &f, &r.figures[0].hung, &|a| Ok(e.asset(a, &files)?.built), &all_of(&e, &r), 1 + i as u32 % 2).map(|a| a.joints.len() - f.joints.len())
    }).collect();
    println!("{} hung, {} bones; {} refused in the same words", done.iter().flatten().count(), done.iter().flatten().sum::<usize>(), done.iter().filter(|d| d.is_none()).count());
}

#[test]
fn what_is_simulated() {
    let e = Engine::default();
    let own = [
        ("falls", "s.add(c, at=(0, 0, 2), rot=(20, 10, 0), breaks=4)\n"), ("cut", "s.add(c, at=(0, 0, 1.5))\ns.rope('Crate', (0, 0, 1.9), (0, 0, 2.9), link=.06, until=.5)\n"),
        ("vases", "for i in range(4):\n    s.add(v, at=(i * .3, 0, .6 + i * .5), rot=(i * 30, 0, 0), breaks=2.5, start=i * .1)\ns.ground(t, at=(.4, 0, 0))\ns.push('Vase', (1, .5, 0), start=.2)\n"),
        ("door", "s.add(d)\ns.hinge('Door', at=(-.45, 0, .3), limits=(-10, 100), snaps=900)\ns.hinge('Door', at=(-.45, 0, 1.7), snaps=900)\ns.push('Door', (0, 4.5, 0), at=(.2, 0, 1.1), start=.2)\n"),
        ("engines", "s.add(l, at=(0, 0, 1))\ns.thrust('Lamp', (0, 0, 400), own=True, at=(0, .01, .1), start=.1, end=.5)\ns.add(c, at=(1, 0, .1))\ns.blast((.5, 0, 0), speed=6, reach=2, start=.4)\ns.add(k, at=(-1, 0, 1))\ns.slide('Book', at=(-1, 0, 1), axis='x', limits=(-.2, .6), motor=(1, 40))\n"),
        ("held", "a1 = s.add(l, at=(0, 0, 1))\na2 = s.add(c, at=(0, 0, 1.3))\ns.weld(a1, at=(0, 0, 1.2), to=a2)\ns.ball(a2, at=(0, 0, 1.7), limits=(-40, 40))\na3 = s.add(k, at=(.6, 0, 1))\ns.rope(a3, (.6, 0, 1.04), (.2, 0, 1.5), on=a2, rope=.01, mat='Hemp', long=.8)\ns.add(p, at=(2, 0, .5))\ns.rope('Painted', (2, 0, .7), (2, 0, 1.4), link=b)\n"),
        ("begins deep", "s.add(c, at=(0, 0, -.1))\ns.add(b, at=(0, 0, 1), spin=(0, 400, 0))\n"), ("only ground", "s.ground(c)\n"), ("one part", "s.add(d, breaks=3)\n"), ("nobody", "s.add(c)\ns.push('Crat', (0, 1, 0))\n"), ("too short", "s.add(c, at=(0, 0, 1))\ns.rope('Crate', (0, 0, 1.4), (0, 0, 3), long=.3)\n"),
        ("whom", "s.add(c)\ns.hinge('Crate', at=(0, 0, 1), to='Lamp')\n"),
    ];
    let mut asks: Vec<(String, String)> = own.iter().map(|(n, s)| (n.to_string(), format!("{THINGS}s = physics.sim('AN_S'{})\n{s}", if n.len() % 2 == 0 { ", seconds=1.2, water=.3, wind=(4, 0, 0), fps=24" } else { "" }))).collect();
    asks.push(("recipes/physics.star".into(), std::fs::read_to_string(concat!(env!("CARGO_MANIFEST_DIR"), "/recipes/physics.star")).unwrap()));
    let done: Vec<Vec<Option<[usize; 4]>>> = asks.par_iter().filter(|a| wanted(&a.0)).map(|(n, code)| {
        let r = match e.recipe("t.star", code) { Ok(r) => r, Err(e) => { println!("{n}: refused before: {}", e.message); return vec![] } };
        let (built, files) = (all_of(&e, &r), e.files(None, &r).unwrap());
        r.figures.par_iter().enumerate().filter(|(_, f)| f.sim.is_some()).map(|(i, f)| simmed(&format!("{n}, {}", f.name), f, &|a| Ok(e.asset(a, &files)?.built), &built, 1 + i as u32 % 2)
            .map(|f| [f.joints.len(), f.clips[0].frames.len(), f.clips[0].physics.hits.len(), f.clips[0].physics.broke.len()])).collect()
    }).collect();
    let all: Vec<_> = done.iter().flatten().collect();
    let s = |i: usize| all.iter().filter_map(|d| d.map(|d| d[i])).sum::<usize>();
    println!("{} sims: {} bones, {} frames, {} blows, {} broke; {} refused in the same words", all.iter().filter(|d| d.is_some()).count(), s(0), s(1), s(2), s(3), all.iter().filter(|d| d.is_none()).count());
}

#[test]
fn levels() {
    let e = Engine::default();
    let own = [
        ("heap", "put(t, (0, 0, 0))\nphysics.scatter(k, n=6, on=t)\nphysics.pile(c, n=8, at=(3, 0, 0))\nput(c, (0, 3, 0))\nput(c, (0.1, 3, .4))\nphysics.settle(c)\nphysics.drop(k, at=(0, 3, 1.5), rot=(40, 10, 0))\n"),
        ("on ground", "put(g, (0, 0, 0))\nput(c, (0, 0, .5), rot=(0, 0, 20))\nput(c, (0, 0, .7))\nput(l, (.05, 0, 1.2))\nphysics.settle(push={c: (3, 0, 0)})\nphysics.scatter([k, b, l], n=9, wide=(3, 1), tumble=True, seed=4, floor=None)\n"),
        ("few", "physics.pile([k, v], n=2)\nphysics.drop([l, k], n=5, at=(3, 0, 1), push=(1, 0, 0), made_of='lead')\n"), ("lost", "put(t, (0, 0, 0))\nphysics.drop(b, n=3, at=(0, 0, 1), push=(4, 0, 0), floor=None)\n"),
        ("deep", "put(g, (0, 0, 0))\nput(c, (0, 0, -.1))\nput(c, (.1, 0, .1))\nput(l, (1, 1, 0))\nphysics.settle()\nphysics.settle(l)\n"), ("nothing let go", "put(g, (0, 0, 0))\nphysics.settle()\n"), ("not there", "physics.drop(b, on=t)\n"), ("no falls", "put(c, (0, 0, 1), sound='creak', weight=3, of=[1, 2])\nput(g, (0, 0, 0))\n"),
        ("pushed wrong", "put(c, (0, 0, 0))\nput(l, (1, 0, 0))\nphysics.settle(c, push={l: (1, 0, 0)})\n"),
    ];
    let mut asks: Vec<(String, String)> = own.iter().map(|(n, s)| (n.to_string(), format!("{THINGS}{s}"))).collect();
    asks.push(("recipes/physics.star".into(), std::fs::read_to_string(concat!(env!("CARGO_MANIFEST_DIR"), "/recipes/physics.star")).unwrap()));
    let done: Vec<Option<usize>> = asks.par_iter().enumerate().filter(|(_, a)| wanted(&a.0)).filter_map(|(i, (n, code))| {
        let r = match e.recipe("t.star", code) { Ok(r) => r, Err(e) => { println!("{n}: refused before: {}", e.message); return None } };
        Some(levelled(n, &r, &all_of(&e, &r), 1 + i as u32 % 2).map(|l| { if std::env::var("SAY").is_ok() { println!("{n}: {:?}", l.said.iter().map(|v| v.to_string()).collect::<Vec<_>>()) } l.placed.len() }))
    }).collect();
    println!("{} levels, {} things placed; {} refused in the same words", done.iter().flatten().count(), done.iter().flatten().sum::<usize>(), done.iter().filter(|d| d.is_none()).count());
}

#[test]
fn asked_of_a_thing() {
    let (mut m, mut d) = (Mem::new(), Dice(31));
    let mp: Mp = &mut *m;
    let ways = [Made::default(), Made { mass: Some(0.4), of: None }, Made { mass: None, of: Some("rubber".into()) }];
    let n: usize = built().iter().map(|b| ways.iter().map(|w| {
        let mut k = Keep::default();
        let (a, c) = (give_asset(&mut k, b), give_made(&mut k, w));
        assert_eq!(relay_art::physics::ask::thing(b, w).to_string(), json_text(&unsafe { phys_thing(mp, a, &c, 1) }), "{} {w:?}", b.finished.name);
    }).count()).sum();
    for i in 0..2000 {
        let p: Vec<[f64; 2]> = (0..d.roll() as usize % 20).map(|_| { let p = [d.from(-1., 1.), d.from(-1., 1.)]; if i % 3 == 0 { p.map(|x| (x * 3.).round() / 3.) } else { p } }).collect();
        let mut k = Keep::default();
        let c = unsafe { phys_round_floor(mp, k.list(p.clone())) };
        assert_eq!(bits(relay_art::physics::ask::round(&p).as_flattened()), bits(c.get().as_flattened()), "{p:?}");
    }
    assert_eq!(relay_art::physics::SPEC, unsafe { std::ffi::CStr::from_ptr((&raw const phys_SPEC).cast()) }.to_str().unwrap());
    println!("{n} things asked");
}

// ---- worlds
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
fn put(w: &mut World, (s, h): (Vec<Convex>, Heft), at: V, rot: V) -> usize { w.add(Body::new("b", s, &h, Pose::new(at, euler(rot)))) }
struct Scene { name: &'static str, w: World, steps: usize, does: Vec<(usize, Do)> }

fn scenes() -> Vec<Scene> {
    let mut out: Vec<Scene> = Vec::new();
    let mut d = Dice(77);
    let mut scene = |name: &'static str, steps: usize, make: &mut dyn FnMut(&mut World, &mut Dice) -> Vec<(usize, Do)>| {
        if !wanted(name) { return }
        let mut w = World::default();
        let does = make(&mut w, &mut d);
        out.push(Scene { name, w, steps, does });
    };
    let thing = |n: &str, m: Option<f64>| Thing::of(asset(n), &Made { mass: m, of: None });
    scene("stack", 300, &mut |w, _| { for i in 0..10 { put(w, block([0.4; 3], 600.), [0.01 * (i % 3) as f64, 0., 0.2 + 0.401 * i as f64], [0.; 3]); } vec![(200, Do::Kick(4, [30., 5., 0.], [0., 0., 1.9]))] });
    scene("wild pile", 260, &mut |w, d| {
        for i in 0..70 {
            let s = [d.from(0.03, 0.4), d.from(0.03, 0.3), d.from(0.02, 0.3)];
            let b = match i % 4 { 0 => block(s, 700.), 1 => ball(s[0] / 2., 2000.), 2 => (vec![Convex::capsule([0., 0., -s[0]], [0., 0., s[0]], s[2] / 3.)], Heft { mass: 1.4, at: O, inertia: [[0.02, 0., 0.], [0., 0.02, 0.], [0., 0., 0.004]] }), _ => { let p: Vec<V> = (0..40).map(|_| any(d, s[0] / 2.)).collect(); (vec![Convex::hull(&p).unwrap()], Heft { mass: 2., at: [0.01, 0., 0.], inertia: [[0.02, 0.001, 0.], [0.001, 0.02, 0.], [0., 0., 0.03]] }) } };
            let b = put(w, b, [d.from(-0.5, 0.5), d.from(-0.5, 0.5), 0.3 + i as f64 * 0.12], [d.from(0., 360.), d.from(0., 360.), 0.]);
            (w.bodies[b].roll, w.bodies[b].bounce, w.bodies[b].friction) = (d.from(0., 0.02), d.from(0., 0.7), d.from(0.1, 0.9));
        }
        vec![(150, Do::Blast([0.1, 0., 0.], 6., 2.)), (180, Do::Wake(3)), (200, Do::Gravity([1., 0., -5.])), (220, Do::Gone(5))]
    });
    scene("chain", 260, &mut |w, _| {
        let hook = w.add(Body::fixed("hook", vec![], Pose::new([0., 0., 3.], STILL)));
        let mut was = hook;
        for i in 0..14 {
            let b = put(w, block([0.1, 0.03, 0.03], 7000.), [0.05 + 0.1 * i as f64, 0., 3.], [0.; 3]);
            let mut j = Joint::at(w, was, b, Pose::new([0.1 * i as f64, 0., 3.], STILL));
            if i % 3 == 1 { j = j.ang([[-1., 1.], [-0.4, 0.4], [-0.1, 0.1]]) }
            if i == 9 { j.snaps = 90. }
            w.pass(was, b);
            w.joints.push(j);
            was = b;
        }
        let load = put(w, ball(0.12, 3000.), [1.6, 0., 3.], [0.; 3]);
        let mut j = Joint::at(w, was, load, Pose::HERE).rope(0.05, 0.3);
        (j.fa, j.fb) = (Pose::new([0.05, 0., 0.], STILL), Pose::HERE);
        w.joints.push(j);
        (w.wind, w.water) = ([3., 1., 0.], Some(1.9));
        vec![(200, Do::Off(3)), (201, Do::Wake(5))]
    });
    scene("joints of every kind", 260, &mut |w, _| {
        for k in 0..12 {
            let x = k as f64 * 1.5;
            let a = if k % 2 == 0 { w.add(Body::fixed("post", vec![Convex::block([-0.05, -0.05, 0.], [0.05, 0.05, 1.])], Pose::new([x, 0., 0.], euler([0., 0., 30. * k as f64])))) } else { put(w, block([0.6, 0.6, 0.4], 900.), [x, 0., 0.2], [0., 0., 10.]) };
            let b = put(w, block([0.7, 0.1, 0.1], 500.), [x + 0.45, 0., 0.9], [0., 0., 0.]);
            let mut j = Joint::at(w, a, b, Pose::new([x + 0.08, 0., 0.9], euler([15. * k as f64, 0., 0.])));
            match k {
                0 => j.ang = [LOCK; 3], 1 => j.ang = [LOCK, LOCK, FREE], 2 => j.ang = [[-0.5, 0.2], [0., 0.7], [-0.1, 0.1]],
                3 => { j.lin = [LOCK, LOCK, [-0.3, 0.4]]; j.ang = [LOCK; 3] } 4 => { j.lin = [FREE, [-0.1, 0.1], LOCK]; j.ang = [FREE, LOCK, [-0.2, 0.2]] }
                5 => { j.ang = [LOCK, LOCK, FREE]; j.motor = Some(Motor { axis: 2, speed: 3., most: 40. }) } 6 => { j.motor = Some(Motor { axis: 0, speed: -8., most: 4. }); j.ang = [[-2.9, 2.9], LOCK, LOCK] }
                7 => j.drive = Some(Drive { to: euler([0., 40., 0.]), hertz: 3., damp: 1., most: 60. }), 8 => { j.drive = Some(Drive { to: euler([70., 0., 20.]), hertz: 0., damp: 1., most: 60. }); j.ang = [[-0.4, 0.4]; 3] }
                9 => j.rope = Some([0.2, 0.2]), 10 => j.rope = Some([0.1, 0.5]), _ => { j.lin = [[0.1, 0.1], [-0.2, 0.], [0., 0.3]]; j.snaps = 25. }
            }
            w.pass(a, b);
            w.joints.push(j);
        }
        vec![(60, Do::Drive(7, Drive { to: euler([0., -40., 90.]), hertz: 6., damp: 0.4, most: 300. })), (90, Do::Kick(1, [0., 9., 2.], [0.8, 0., 0.9])), (120, Do::Force(3, [0., 0., 80.], [1., 0., 4.])), (121, Do::Force(3, [0., 40., 80.], [1., 0., 4.])), (121, Do::Force(5, [10., 0., 0.], [0.; 3]))]
    });
    scene("water and wind", 240, &mut |w, d| {
        (w.water, w.wind) = (Some(1.), [6., -2., 0.5]);
        for i in 0..14 { let s = d.from(0.1, 0.5); let b = if i % 3 == 0 { ball(s / 2., 300.) } else { block([s, s * 0.6, s * 0.3], [200., 700., 1500.][i % 3]) }; let b = put(w, b, [i as f64 * 0.6 % 2., (i / 4) as f64 * 0.7, 0.5 + 0.2 * i as f64], [d.from(0., 90.); 3]); w.bodies[b].w = any(d, 5.) }
        vec![]
    });
    scene("awkward", 200, &mut |w, _| {
        w.steps = 3;
        put(w, block([1e-4, 1e-4, 1e-4], 1000.), [0., 0., 0.01], [10.; 3]);
        put(w, block([3., 3., 1e-3], 1000.), [0., 0., 0.5], [3., 0., 0.]);
        put(w, block([0.2; 3], 1e-6), [0., 0., 0.8], [0.; 3]);
        put(w, block([0.3; 3], 1e6), [0., 0.1, 1.5], [0.; 3]);
        let far = put(w, block([0.3; 3], 500.), [2e6, -1e6, 0.4], [0.; 3]);
        w.bodies[far].w = [90., 200., -500.];
        let fast = put(w, block([0.4, 0.1, 0.05], 500.), [5., 0., 1.], [0.; 3]);
        (w.bodies[fast].v, w.bodies[fast].w) = ([-900., 3., 0.], [0., 110., 20.]);
        for k in 0..4 { put(w, ball(0.1, 100.), [8., 0., 0.1], [0.; 3]); put(w, block([0.2; 3], 100.), [9., 0., 0.05], [k as f64; 3]); }
        let lost = put(w, ball(0.1, 100.), [12., 0., 1.], [0.; 3]);
        w.bodies[lost].v = [f64::NAN, 0., 0.];
        let g = w.add(Body::fixed("pushed", vec![Convex::block([-0.5, -0.5, 0.], [0.5, 0.5, 0.2])], Pose::new([15., 0., 0.], STILL)));
        (w.bodies[g].v, w.bodies[g].w) = ([0., 0., 0.3], [0., 0., 1.]);
        put(w, block([0.3; 3], 500.), [15., 0., 0.4], [0.; 3]);
        w.bodies[g].group = 4; w.bodies[far].group = 4;
        vec![(40, Do::Force(3, [f64::NAN, 0., 0.], O)), (100, Do::Hold(g, Pose::new([15., 0., 0.5], STILL), [0.; 3], [0., 0., -2.]))]
    });
    scene("level", 330, &mut |w, d| {
        w.floor = None;
        for (n, at) in [("SM_Table", O), ("SM_Ring", [0.3, 0., 0.9]), ("SM_Crate", [-1.2, 0., 0.])] {
            let m = &asset(n).finished.mesh;
            w.ground.push((Arc::new(Ground::new(&m.tris().map(|t| t.map(|v| add(at, wide(m.positions[v as usize])))).collect::<Vec<_>>())), 0.6, 0.1));
        }
        w.ground.push((Arc::new(Ground::new(&[[[-4., -4., 0.], [4., -4., 0.], [4., 4., 0.3]], [[-4., -4., 0.], [4., 4., 0.3], [-4., 4., 0.3]]])), 0.8, 0.3));
        for i in 0..24 { let t = thing(["SM_Book1", "SM_Goblet", "SM_Book3", "SM_Skull", "SM_Vase", "SM_Tiny"][i % 6], None); w.add(t.body(&format!("t{i}"), Pose::new([d.from(-1.4, 0.8), d.from(-0.4, 0.4), 1.1 + 0.14 * i as f64], d.turn()))); }
        vec![(250, Do::Sleeps(false)), (290, Do::Sleeps(true))]
    });
    scene("skulls", 220, &mut |w, d| { let t = thing("SM_Skull", Some(0.8)); for i in 0..45 { let b = w.add(t.body("skull", Pose::new([d.from(-0.2, 0.2), d.from(-0.2, 0.2), 0.2 + 0.09 * i as f64], d.turn()))); w.bodies[b].damp = 0.5 } vec![(100, Do::Damp(3, 25.))] });
    scene("crates", 260, &mut |w, _| {
        let t = Thing::broken(asset("SM_Crate"), &Made::default());
        for (i, z) in [2.2, 3.1, 0.02].iter().enumerate() { w.add(t.breakable(["one", "two", "three"][i], Pose::new([0.1 * i as f64, 0., *z], euler([24. * i as f64, 12., 0.])), 5.)); }
        vec![(150, Do::Kick(2, [60., 0., 200.], [0., 0., 0.3]))]
    });
    scene("wall", 170, &mut |w, _| {
        let t = Thing::broken(asset("SM_Wall"), &Made::default());
        w.add(t.breakable("Wall", Pose::HERE, 5.));
        vec![(5, Do::Blast([0., -0.9, 0.6], 11., 2.4))]
    });
    scene("vases", 200, &mut |w, d| { for i in 0..6 { let t = Thing::broken(asset("SM_Vase"), &Made::default()); let b = w.add(t.breakable("v", Pose::new([i as f64 * 0.3, 0., 0.5 + 0.4 * i as f64], d.turn()), 2.5)); let k = w.add(Body::fixed("hook", vec![], Pose::new([i as f64 * 0.3, 0., 5.], STILL))); let j = Joint::at(w, k, b, Pose::new([i as f64 * 0.3, 0., 0.6 + 0.4 * i as f64], STILL)).rope(0., 4.45 - 0.35 * i as f64); w.joints.push(j) } vec![] });
    scene("held then let go", 200, &mut |w, _| {
        let a = put(w, block([0.4; 3], 500.), [0., 0., 1.], [0.; 3]);
        let mass = w.bodies[a].mass;
        w.bodies[a].mass = 0.;
        put(w, block([0.3; 3], 500.), [0., 0., 1.4], [0.; 3]);
        vec![(80, Do::Mass(a, mass, [0., 1., 0.], [2., 0., 0.]))]
    });
    out
}

#[test]
fn worlds_step_by_step() {
    let all: Vec<String> = scenes().par_iter().map(|s| {
        let n = stepped(s.name, &s.w, s.steps, &s.does, &[1, 3]);
        format!("{}: {} steps, {} touches, {} hits, {} broke, {} joints gave way, {} asleep at the end", s.name, n.steps, n.touches, n.hits, n.broke, n.snapped, n.asleep)
    }).collect();
    all.iter().for_each(|s| println!("{s}"));
    assert!(!all.is_empty() || std::env::var("PHYS").is_ok(), "nothing stepped");
}

/// How long the C takes beside the Rust, on one thread and on eight: `c/against.sh physics speed --ignored --nocapture`. PHYS names scenes.
#[test]
#[ignore]
fn speed() {
    let pool = |n: usize| rayon::ThreadPoolBuilder::new().num_threads(n).build().expect("threads");
    for s in scenes() {
        let mut said = format!("{:18}", s.name);
        for th in [1u32, 8] {
            let (mut rust, mut c, pool) = (f64::MAX, f64::MAX, pool(th as usize));
            for _ in 0..3 {
                let mut w = s.w.clone();
                let t = std::time::Instant::now();
                pool.install(|| for _ in 0..s.steps.min(120) { w.step() });
                rust = rust.min(t.elapsed().as_secs_f64() * 1e3);
                let (mut m, mut k) = (Mem::new(), Keep::default());
                let mut w = give_world(&mut *m, &mut k, &s.w, th);
                let t = std::time::Instant::now();
                for _ in 0..s.steps.min(120) { unsafe { phworld_step(&mut w) } }
                c = c.min(t.elapsed().as_secs_f64() * 1e3);
            }
            said += &format!("  {th} threads: Rust {rust:7.1} ms, C {c:7.1}, {:3.0} %", c / rust * 100.);
        }
        println!("{said}");
    }
}

//! What clothes need once a body's clips are there in C (`c/flex`) beside src/rig's hide.rs and flex.rs: the faces nobody ever sees, and the shapes
//! they take where hips and knees bend, number for number and bit for bit. ONLY=word for the bodies with that word, TIMES=n for how many frames.

#[path = "c_mesh/both.rs"]
#[allow(dead_code)]
mod mesh;
#[path = "c_rig/both.rs"]
#[allow(dead_code)]
mod rig;
#[path = "c_motion/both.rs"]
#[allow(dead_code)]
mod motion;
#[allow(unused_imports)]
use rig as rigs;
#[path = "c_dress/both.rs"]
#[allow(dead_code)]
mod both;
#[path = "c_dress/swings.rs"]
#[allow(dead_code)]
mod swings;
#[path = "c_dress/armour.rs"]
#[allow(dead_code)]
mod armour;

use mesh::c::{List, Mem};
use motion::Rng;
use rig::{none, text, CClip, CFigure, CMorph, Keep};
use relay_art::engine::Engine;
use relay_art::rig::{flex, follow::Sim, hide, swing, Figure, Morph};
use swings::CSim;

type M = *mut Mem;
#[repr(C)] struct With { sims: List<CSim>, threads: u32 }
#[repr(C)] struct Ask { of: *mut std::ffi::c_void, flexed: *const std::ffi::c_void, never: *const std::ffi::c_void }
#[repr(C)] struct Mended { shapes: List<CMorph>, lods: List<List<CMorph>>, amounts: List<List<List<f32>>>, gone: List<List<u32>> }
extern "C" {
    fn flex_never(m: M, f: *const CFigure, clips: List<CClip>, threads: u32) -> List<u32>;
    fn flex_ask(out: *mut Ask, with: *mut With) -> *mut Ask;
    fn mend_of(m: M, f: *const CFigure, lods: *const CFigure, n: usize, ask: *const Ask) -> Mended;
    fn flex_shapes(m: M, f: *const CFigure, sims: List<CSim>, threads: u32, shapes: *mut List<CMorph>, amounts: *mut List<List<List<f32>>>);
}
fn times(n: usize) -> usize { std::env::var("TIMES").map_or(n, |t| t.parse().unwrap()) }
/// Bodies in clothes as they are before anything is mended for their clips, with the clips and what swings gone through them.
fn bodies() -> &'static Vec<(String, Figure, Vec<Option<Sim>>)> {
    static ALL: std::sync::OnceLock<Vec<(String, Figure, Vec<Option<Sim>>)>> = std::sync::OnceLock::new();
    ALL.get_or_init(|| {
        const WALKS: &str = "f.clip('Walk', loop=True).walk(1.4)\nf.clip('Cut').strike('slash')\nf.clip('Kneel').go('heels')";
        const SIT: &str = "c = f.clip('Sit', 1.2)\nc.key(0, 'thigh_l', rot=(-70, 0, 0))\nc.key(0, 'thigh_r', rot=(-60, 0, 30))\nc.key(1, 'pelvis', rot=(10, 0, 30))\nc.key(1, 'calf_l', rot=(120, 0, 0))\nf.clip('Run', loop=True).walk(4)";
        let all = [
            ("shirt", "f.human(masc=.9, weight=1.3, tris=8000)\nf.add(cloth.wear('shirt', on=f, step=.025), 'Cotton')\nf.add(cloth.wear('trousers', on=f, step=.025), 'Wool')\nf.shoes('boot', 'Leather')", WALKS),
            ("dress", "f.human(masc=0, height=1.65, tris=6000)\nf.add(cloth.wear('dress', on=f, step=.026), 'Cotton')\nf.gloves('fitted', 'Glove')", WALKS),
            ("coat", "f.human(masc=.9, height=1.8, tris=6000)\nf.add(cloth.wear('trousers', on=f, step=.03), 'Wool')\nf.add(cloth.wear('coat', on=f, step=.03, open=.12), 'Wool')", SIT),
            ("plates", "f.human(masc=.9, height=1.8, tris=6000)\nf.wear('Suit', ['spine', 'pelvis', 'clavicle', 'upperarm', 'lowerarm', 'thigh'], out=.006)\nf.armor(['pauldron', 'poleyn', 'gauntlet', 'cuisse'], 'Steel')", SIT),
            // Plates that hang, and things from a belt: with 60 in a hundred of what goes with them left out of the bend.
            ("hung", "f.human(masc=.9, height=1.8, tris=6000)\nf.add(cloth.wear('trousers', on=f, step=.03), 'Wool')\nf.wear('Suit', ['spine', 'pelvis', 'thigh'], out=.006)\nf.armor(['faulds', 'tasset', 'cuisse', 'belt'], 'Steel')\nf.add(forge.scabbard(forge.sword()), at='pelvis@95')\nf.add(forge.pouch(), at='pelvis@-60')", SIT),
            ("small", "f.human(masc=.6, height=1.1, tris=5000)\nf.add(cloth.wear('shorts', on=f, step=.026), 'Wool')\nf.wear('Suit', ['spine', 'pelvis'], out=.004)", WALKS),
        ];
        let e = Engine::new(relay_art::cache::Cache::new(256 << 20, Some(concat!(env!("CARGO_MANIFEST_DIR"), "/target/against/over-figures").into())));
        let one = |src: String| {
            let mut r = (*e.recipe("t.star", &src).unwrap_or_else(|x| panic!("{src}: {x}"))).clone();
            r.figures.iter_mut().for_each(|f| f.texture = None);
            (*e.figures(None, &r, &[]).unwrap_or_else(|x| panic!("{src}: {x}")).remove(0).figure).clone()
        };
        let mut out = Vec::new();
        for (name, worn, clips) in all {
            if std::env::var("ONLY").is_ok_and(|o| !name.contains(&o)) { continue }
            let mut f = one(format!("f = Figure('SK_One')\n{worn}\nf.done()"));
            // The clips are those of the body alone, which has no bones of cloth.
            f.clips = one(format!("f = Figure('SK_One')\n{}\nf.done()\n{clips}", worn.lines().next().unwrap())).clips;
            let bones = f.joints.len();
            for c in &mut f.clips {
                c.frames.truncate(times(24));
                c.morphs.clear();
                for p in &mut c.frames { let from = p.len().min(bones); p.truncate(from); p.extend(f.joints[from..].iter().map(|j| j.rest)) }
            }
            let mut sims = Vec::new();
            if !f.sways.is_empty() { let s = swing::swung(&f, &f.sways, &f.clips, &swing::Kept::default(), true); s.onto(&mut f); sims = s.sims }
            println!("{name}: {} points, {} faces, {} bones, {} plates and things hang, {} of it swings", f.skin.len(), f.mesh.faces(), f.joints.len(), f.hung.len(), sims.iter().flatten().count());
            out.push((name.to_string(), f, sims));
        }
        out
    })
}
fn sim(k: &mut Keep, s: &Option<Sim>) -> CSim {
    let mut o: CSim = unsafe { std::mem::zeroed() };
    let Some(s) = s else { return o };
    let at = s.at.iter().map(|c| { let l = c.iter().map(|x| k.list(x.clone())).collect(); k.list(l) }).collect();
    let with = s.with.iter().map(|w| k.list(w.clone())).collect();
    o.is = true;
    o.rest = k.list(s.rest.clone());
    o.tris = k.list(s.tris.clone());
    o.at = k.list(at);
    o.whole = k.mesh(&s.whole);
    o.with = k.list(with);
    o.new = k.list(s.new.clone());
    o.thick = s.thick;
    o
}
/// A body with things of it awry: weights on other bones, garments that are kept, points moved, no `swing` or `part` told.
fn spoilt(f: &Figure, r: &mut Rng, i: usize) -> Figure {
    let mut f = f.clone();
    if i == 0 { return f }
    let bones = f.joints.len();
    for _ in 0..r.below(60) { let v = r.below(f.skin.len()); f.skin[v][0].0 = r.below(bones) as u16 }
    // What lies under a plate that hangs goes with it a little, more of it than any recipe has.
    let hang: Vec<usize> = (0..bones).filter(|j| f.hung.iter().any(|h| h.gives(*j))).collect();
    if !hang.is_empty() { for v in 0..f.skin.len() { if r.below(5) == 0 { let h = &mut f.skin[v]; h[1] = (hang[r.below(hang.len())] as u16, h[0].1 * 0.4); h[0].1 *= 0.6 } } }
    if r.below(3) == 0 { f.keeps.push(1 + r.below(3) as u32) }
    if r.below(3) == 0 { f.mesh.layers.retain(|l| l.name != "part") }
    if r.below(4) == 0 { f.mesh.layers.retain(|l| l.name != "swing") }
    let mut at = f.mesh.positions.to_vec();
    for _ in 0..r.below(80) { let v = r.below(at.len()); for x in &mut at[v] { *x += (r.f() - 0.5) * 0.04 } }
    f.mesh.positions = at.into();
    if r.below(4) == 0 { let n = f.clips.len(); f.clips.truncate(r.below(n)) }
    f
}
#[test]
fn never() {
    let (mut r, mut n, mut took) = (Rng(81), 0, [0.; 2]);
    for (what, f, _) in bodies() { for i in 0..3 {
        let f = spoilt(f, &mut r, i);
        let (mut k, mut mem) = (Keep::default(), Mem::new());
        let mut cf = armour::armed(&mut k, &f);
        cf.sways.n = f.sways.len();                          // (whether anything swings is all that is asked of them)
        let t = std::time::Instant::now();
        let a = relay_art::threads::apart(2, || hide::never(&f, &f.clips)).unwrap();
        took[0] += t.elapsed().as_secs_f64();
        let t = std::time::Instant::now();
        let c = unsafe { flex_never(&mut *mem, &cf, cf.clips, 2) };
        took[1] += t.elapsed().as_secs_f64();
        let c: Vec<usize> = c.get().iter().map(|t| *t as usize).collect();
        assert!(a == c, "{what} {i}: {} and {} faces, only the Rust's {:?}, only the C's {:?}", a.len(), c.len(), a.iter().filter(|t| !c.contains(t)).take(9).collect::<Vec<_>>(), c.iter().filter(|t| !a.contains(t)).take(9).collect::<Vec<_>>());
        println!("{what} {i}: {} of {} faces go", a.len(), f.mesh.faces());
        n += a.len();
    } }
    println!("never: {n} faces the same; seconds, Rust and C: {took:.1?}");
    assert!(n > 50);
}
#[test]
fn shapes() {
    let (mut r, mut n, mut took) = (Rng(82), 0, [0.; 2]);
    for (what, f, sims) in bodies() { for i in 0..if what == "hung" { 4 } else { 2 } {
        let f = spoilt(f, &mut r, i);
        let (mut k, mut mem) = (Keep::default(), Mem::new());
        let cf = armour::armed(&mut k, &f);
        let cs = sims.iter().map(|s| sim(&mut k, s)).collect();
        let cs = k.list(cs);
        let t = std::time::Instant::now();
        let (a, much): (Vec<Morph>, _) = relay_art::threads::apart(2, || flex::flexed(&f, sims)).unwrap();
        took[0] += t.elapsed().as_secs_f64();
        let (mut c, mut cm) = (none(), none());
        let t = std::time::Instant::now();
        unsafe { flex_shapes(&mut *mem, &cf, cs, 2, &mut c, &mut cm) };
        took[1] += t.elapsed().as_secs_f64();
        assert_eq!(a.iter().map(|m| m.name.clone()).collect::<Vec<_>>(), c.get().iter().map(|m| text(m.name)).collect::<Vec<_>>(), "{what} {i}");
        for (a, c) in a.iter().zip(c.get()) {
            let x: Vec<(u32, [u32; 3])> = a.moves.iter().map(|m| (m.0, m.1.map(f32::to_bits))).collect();
            let y: Vec<(u32, [u32; 3])> = c.moves.get().iter().map(|m| (m.v, m.by.map(f32::to_bits))).collect();
            let at = x.iter().zip(&y).position(|(x, y)| x != y);
            assert!(x == y, "{what} {i}: {}: {} and {} moves, first apart {at:?}: {:?} {:?}", a.name, x.len(), y.len(), at.map(|i| a.moves[i]), at.map(|i| (c.moves.get()[i].v, c.moves.get()[i].by)));
            n += x.len();
        }
        assert_eq!(much.len(), cm.n);
        for (j, (a, c)) in much.iter().zip(cm.get()).enumerate() {
            assert_eq!(a.iter().map(|x| x.iter().map(|x| x.to_bits()).collect::<Vec<_>>()).collect::<Vec<_>>(), c.get().iter().map(|x| x.get().iter().map(|x| x.to_bits()).collect::<Vec<_>>()).collect::<Vec<_>>(), "{what} {i}: clip {j}");
        }
        println!("{what} {i}: {} shapes: {}", a.len(), a.iter().map(|m| m.name.as_str()).collect::<Vec<_>>().join(" "));
    } }
    println!("shapes: {n} moves the same; seconds, Rust and C: {took:.1?}");
    assert!(n > 1000);
}
/// All that clothes need, as mend.rs puts it together: which faces go once the shapes are on, and those of a sparser version.
#[test]
fn mended() {
    let mut n = 0;
    for (what, f, sims) in bodies() {
        if what == "plates" || what == "shirt" { continue }
        let less: Vec<Figure> = f.fewer(f.mesh.faces() / 3).into_iter().collect();
        let (mut a, mut al) = (f.clone(), less.clone());
        let d = relay_art::rig::mend::mend(f, sims, &less);
        d.onto(&mut a, &mut al);
        let (mut k, mut mem) = (Keep::default(), Mem::new());
        let m: M = &mut *mem;
        let mut cf = armour::armed(&mut k, f);
        let mut cl: Vec<CFigure> = less.iter().map(|l| armour::armed(&mut k, l)).collect();
        cf.sways.n = f.sways.len();
        cl.iter_mut().zip(&less).for_each(|(c, l)| c.sways.n = l.sways.len());
        let cs = sims.iter().map(|s| sim(&mut k, s)).collect();
        let mut with = With { sims: k.list(cs), threads: 2 };
        let mut ask: Ask = unsafe { std::mem::zeroed() };
        let c = unsafe { flex_ask(&mut ask, &mut with); mend_of(m, &cf, cl.as_ptr(), cl.len(), &ask) };
        for (i, (a, was)) in std::iter::once((&a, f)).chain(al.iter().zip(&less)).enumerate() {
            assert_eq!(was.mesh.faces() - a.mesh.faces(), c.gone.get().get(i).map_or(0, |g| g.n), "{what} {i}: how many faces go");
            n += was.mesh.faces() - a.mesh.faces();
        }
        let new: Vec<_> = a.morphs[f.morphs.len()..].iter().map(|m| m.name.clone()).collect();
        assert_eq!(new, c.shapes.get().iter().map(|m| text(m.name)).collect::<Vec<_>>(), "{what}");
        println!("{what}: {} shapes, {n} faces go so far", new.len());
    }
    assert!(n > 100);
}

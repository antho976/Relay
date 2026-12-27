//! The time hair takes and the most memory it has over what there was, of one after the other: `KIND` the hair, a list; RAYON_NUM_THREADS how many threads.

use super::grown::lore;
use super::hair::{into_c, recipe_way_RGroomRecipe, Body, CGroom, CPosed, CStrands, M};
use super::mesh::c::{List, Mem};
use super::rig::{none, text, CFigure, Keep, Text};
use relay_art::groom::{abc, cards, make, GroomRecipe};
use relay_art::rig::Figure;
use std::ffi::c_void;
use std::ptr::{null, null_mut};
use std::sync::{Arc, Mutex};
use std::time::Instant;

extern "C" {
    fn groom_grow(m: M, r: *const c_void, f: *const CFigure, bare: *const CFigure, human: *const c_void, with: *const super::grown::GroomWith, out: *mut *mut CGroom, why: *mut Text) -> bool;
    fn groom_cards_all(m: M, figure: Text, on: *const CFigure, g: List<*const CGroom>, lods: List<f64>, most: super::hair::May<u32>, with: *const super::strips::With) -> List<[u64; 0]>;
    fn groom_written(m: M, f: *const CFigure, threads: u32, file: *mut List<u8>, said: *mut [u64; 3]) -> bool;
    fn malloc_trim(pad: usize) -> i32;
    fn clock_gettime(which: i32, to: *mut [i64; 2]) -> i32;
}
fn status(what: &str) -> f64 { std::fs::read_to_string("/proc/self/status").unwrap().lines().find(|l| l.starts_with(what)).unwrap().split_whitespace().nth(1).unwrap().parse::<f64>().unwrap() / 1024. }
/// Seconds of all processors this program had: 2 is the clock of the process.
fn work() -> f64 { let mut t = [0; 2]; unsafe { clock_gettime(2, &mut t) }; t[0] as f64 + t[1] as f64 * 1e-9 }
/// What `f` takes, and the most it had over what there was before.
fn spent<T>(said: &mut String, what: &str, f: impl FnOnce() -> T) -> T {
    unsafe { malloc_trim(0) };
    std::fs::write("/proc/self/clear_refs", "5").unwrap();
    let (was, did, at) = (status("VmRSS"), work(), Instant::now());
    let out = f();
    *said += &format!(" | {what} {:.3} s ({:.2} of work), {:.0} MB", at.elapsed().as_secs_f64(), work() - did, status("VmHWM") - was);
    out
}
pub fn one(body: &Body, g: &GroomRecipe, who: &str) {
    let threads: u32 = std::env::var("RAYON_NUM_THREADS").ok().and_then(|x| x.parse().ok()).unwrap_or(6);
    let mut said = format!("{} on {threads}, {who}", g.kind);
    let human = body.recipe.figures[0].human.as_deref();
    if who == "rust" {
        make::grow(&GroomRecipe { kind: "brows".into(), ..g.clone() }, &body.f, &body.bare, human, None).unwrap();       // the ground is made once
        let a = Arc::new(spent(&mut said, "grown", || make::grow(g, &body.f, &body.bare, human, None)).unwrap());
        let n = spent(&mut said, "strands", || { let p = a.posed(None, a.points()); a.strands(&p, 1).at.len() });
        let mut f = (*body.f).clone();
        f.grooms = vec![a.clone()];
        spent(&mut said, "strips", || cards::all(&f.name, &body.f, &f.grooms, &[0.4], None).len());
        spent(&mut said, "file", || abc::written(&f).map(|x| x.0.len()));
        println!("SPENT {said} | {} strands, {n} points", a.roots.len());
        return;
    }
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let (cr, cf, cb) = (into_c(m, unsafe { recipe_way_RGroomRecipe() }, g), keep.figure(&body.f), keep.figure(&body.bare));
    let ch = super::both::recipe(&mut keep, human.unwrap());
    let l = lore();
    let with = super::grown::GroomWith { lore: l, ground: unsafe { (*l).ground }, hide: null(), threads };
    let (mut out, mut why) = (null_mut(), null());
    assert!(spent(&mut said, "grown", || unsafe { groom_grow(m, cr, &cf, &cb, std::ptr::from_ref(&ch).cast(), &with, &mut out, &mut why) }), "{}", text(why));
    let n = spent(&mut said, "strands", || unsafe {
        let mut own = Mem::new();
        let m: M = &mut *own;
        let p: CPosed = super::hair::groom_posed(m, out, none(), none(), super::hair::groom_points(out), threads);
        let s: CStrands = super::hair::groom_strands(m, out, &p, 1, threads);
        s.at.n
    });
    let list = keep.list(vec![out.cast_const()]);
    let of: (Arc<Figure>, Mutex<Keep>) = (body.f.clone(), Mutex::default());
    let (name, shares) = (keep.text(&body.f.name), keep.list(vec![0.4]));
    spent(&mut said, "strips", || unsafe { let mut own = Mem::new(); groom_cards_all(&mut *own, name, &cf, list, shares, super::hair::may(None), &super::strips::With { of: std::ptr::from_ref(&of).cast(), fewer: super::strips::fewer, threads }).n });
    let mut whole = cf;
    whole.grooms = List { p: list.p.cast(), n: 1, cap: 1 };
    spent(&mut said, "file", || unsafe { let mut own = Mem::new(); let (mut b, mut s) = (none(), [0; 3]); groom_written(&mut *own, &whole, threads, &mut b, &mut s); b.n });
    println!("SPENT {said} | {} strands, {n} points", unsafe { (*out).roots.n });
}

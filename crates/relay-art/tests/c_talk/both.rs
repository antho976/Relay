use super::motion::*;
use super::rig::NearAsk;
use relay_art::recipe::Spot;
use relay_art::rig::face::{self, Face, How};

pub type Said = std::collections::BTreeMap<String, usize>;
extern "C" {
    fn recipe_way_RFaceAct() -> *const c_void;
    fn recipe_way_RPlay() -> *const c_void;
    fn talk_act(of: *const NearAsk, m: M, f: *const CFigure, c: *mut CClip, a: *const c_void, why: *mut Text) -> bool;
    fn talk_lives(of: *const NearAsk, m: M, f: *const CFigure, c: *mut CClip, plays: *const [u64; 26], n: usize, did: List<CJson>, begin: f64);
    fn talk_seconds(m: M, t: RText) -> f64;
    fn talk_sound(m: M, t: RText) -> Text;
    fn talk_shapes(m: M, f: *const CFigure, name: Text) -> List<usize>;
    fn talk_eyes(m: M, f: *mut CFigure, mat: Text, why: *mut Text) -> bool;
}
const WORDS: [&str; 30] = ["Hold", "the", "GATE!", "nobody", "gets", "through.", "shoe", "mama,", "été", "ΣΑΣ", "ΌΣΟΣ", "İstanbul", "ẞ", "straße —", "…", "quick–", "4027", "OUGH", "thigh", "schön", "\u{2003}", "\n", "a", "I", "eye", "whistle;", "ação", "漢字", "x\u{301}Σ", "K\u{212a}"];
fn any_text(r: &mut Rng) -> String {
    (0..r.below(9)).map(|_| if r.below(6) == 0 { (0..r.below(5)).filter_map(|_| char::from_u32([r.below(0x250), r.below(0x3000), r.below(0x1f000), 0x370 + r.below(0x90), 97 + r.below(26)][r.below(5)] as u32)).collect() } else { WORDS[r.below(WORDS.len())].to_string() }).collect::<Vec<String>>().join([" ", " ", "", "-"][r.below(4)])
}
pub fn sounds(r: &mut Rng, times: usize) -> usize {
    let some = ["AA1", "m", "??", "sil", "", "  HH0 ", "zh", "NG", "rest", "MBP", "\u{212a}", "k12", "tion", "abcdefghij", "é", "_", "x\u{0}", "TDN "];
    for i in 0..times {
        let mut keep = Keep::default();
        let mut mem = Mem::new();
        let m = &mut *mem as M;
        let give = |t: &str| RText { p: t.as_ptr().cast(), n: t.len() };
        let t = any_text(r);
        assert_eq!(d(face::seconds(&t)), d(unsafe { talk_seconds(m, give(&t)) }), "{t:?}");
        let s = if i < some.len() { some[i].to_string() } else { any_text(r) };
        let c = unsafe { talk_sound(m, give(&s)) };
        assert_eq!(face::sound(&s).map(str::to_string), (!c.is_null()).then(|| text(c)), "{s:?}");
        let _ = keep.text("");
    }
    times
}
fn floats(v: &[f32]) -> Vec<u32> { v.iter().map(|x| b(*x)).collect() }
fn same_face(label: &str, a: &Clip, c: &CClip) {
    same_clip(label, a, c);
    same_did(label, a, c);
    assert_eq!(a.notes, c.notes.get().iter().map(|n| text(*n)).collect::<Vec<_>>(), "{label}: notes");
    let m = List::<List<f32>> { p: c.morphs.p.cast(), n: c.morphs.n, cap: c.morphs.cap };
    assert_eq!(a.morphs.len(), m.n, "{label}: shapes");
    for (i, (a, c)) in a.morphs.iter().zip(m.get()).enumerate() { assert_eq!(floats(a), floats(c.get()), "{label}: shapes of frame {i}") }
}
fn a_clip(f: &Figure, r: &mut Rng) -> Clip {
    let mut c = any_clip(f, r);
    if r.below(3) == 0 { let long = 60 + r.below(200); let own = c.frames.clone(); c.frames = (0..long).map(|i| own[i % own.len()].clone()).collect() }
    if r.below(2) == 0 { c.morphs = c.frames.iter().map(|_| f.morphs.iter().map(|_| if r.below(4) == 0 { r.f() } else { 0. }).collect()).collect() }
    if r.below(4) == 0 { let a = r.f(); c.tossed.push([a, a + r.f()]) }
    for _ in 0..r.below(3) { c.events.push(relay_art::rig::acting::Event { name: "hit".into(), t: r.f() * c.length(), long: None, bone: None }) }
    c
}
pub fn acts(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    let mut n = 0;
    for i in 0..times {
        let mut c = a_clip(f, r);
        let whole = c.length() as f64;
        let x = |r: &mut Rng, a: f64, z: f64| a + (z - a) * r.f() as f64;
        let how = [How::Express, How::Say, How::Say, How::Blink, How::Eyes, How::Eyes][r.below(6)];
        let start = if r.below(3) == 0 { 0. } else { x(r, -0.1, whole * 1.05) };
        let a = Face {
            how, start, end: (r.below(2) == 0).then(|| start + x(r, 0., whole + 0.4)), fade: [0., 0.2, x(r, 0., 1.)][r.below(3)], much: [1., x(r, 0., 1.6)][r.below(2)], seed: r.below(5000) as u64,
            text: if how == How::Express { if r.below(20) == 0 { "glee".into() } else { face::FEELINGS[r.below(12)].0.into() } } else if how == How::Say { any_text(r) } else { String::new() },
            at: match r.below(3) { 0 => Some(Spot::At([x(r, -2., 2.), x(r, -3., 1.), x(r, 0., 2.)])), 1 => Some(Spot::On(["hand_r", "head^0,-1,0", "hand_l+0,0,.1", "nowhere", "head^x"][r.below(5)].into())), _ => None },
            sounds: if how == How::Say && r.below(3) == 0 { (0..1 + r.below(8)).map(|k| (k as f64 * 0.2, ["AA1", "M", "sh", "F", "OW2", "t", if r.below(20) == 0 { "??" } else { "IY" }][r.below(7)].to_string())).collect() } else { Vec::new() },
        };
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cf = body(&mut keep, f);
        let mut k = said_full(m, &mut keep, &c);
        let ca = read(m, &mut keep, unsafe { recipe_way_RFaceAct() }, &a);
        let mut asks = Keep::default();
        let near = NearAsk { of: (&mut asks as *mut Keep).cast(), near: Some(super::rig::near) };
        let mut why = null();
        let label = format!("{what}: {i}: {a:?}");
        let (e, ok) = (face::act(f, &mut c, &a), unsafe { talk_act(&near, m, &cf, &mut k, ca, &mut why) });
        match e {
            Ok(()) => { assert!(ok, "{label}: {}", text(why)); same_face(&label, &c, &k); n += 1; *said.entry(format!("{how:?}")).or_default() += 1 }
            Err(e) => { assert!(!ok, "{label}: it went, {e}"); assert_eq!(e, text(why), "{label}"); *said.entry(format!("no: {}", e.split_whitespace().take(3).collect::<Vec<_>>().join(" "))).or_default() += 1 }
        }
        for s in ["blink", "smile", "jaw_open", "nothing"] { assert_eq!(face::shapes(f, s), unsafe { talk_shapes(m, &cf, keep.text(s)) }.get()) }
    }
    n
}
pub fn lives(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    for i in 0..times {
        let mut c = a_clip(f, r);
        let plays: Vec<rig::acting::Play> = (0..1 + r.below(4)).map(|_| super::act::any_play(f, r)).collect();
        let whole = c.length() as f64;
        let mut t = 0.;
        let did: Vec<serde_json::Value> = plays.iter().map(|_| { let a = t; t += r.f() as f64 * whole; if r.below(8) == 0 { serde_json::json!({"from": 0}) } else { serde_json::json!({"from": a, "to": t}) } }).collect();
        let begin = if r.below(2) == 0 { 0. } else { r.f() as f64 * 0.5 };
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let cf = body(&mut keep, f);
        let mut k = said_full(m, &mut keep, &c);
        let given: Vec<[u64; 26]> = plays.iter().map(|p| unsafe { *read(m, &mut keep, recipe_way_RPlay(), p).cast::<[u64; 26]>() }).collect();
        let cd = did.iter().map(|v| json_give(&mut keep, v)).collect();
        face::lives(f, &mut c, &plays, &did, begin);
        unsafe { talk_lives(null(), m, &cf, &mut k, given.as_ptr(), given.len(), keep.list(cd), begin) }
        same_face(&format!("{what}: {i}: {plays:?} {did:?} {begin}"), &c, &k);
        for p in &plays { *said.entry(format!("{:?}", p.what)).or_default() += 1 }
    }
    times
}
/// Eyes found in balls of points of a material, whole ones, halves, flat ones and none.
pub fn eyes(what: &str, f: &Figure, r: &mut Rng, times: usize, said: &mut Said) -> usize {
    for i in 0..times {
        let mut f = f.clone();
        if r.below(8) > 0 { for j in &mut f.joints { if j.name.contains("eye") { j.name = j.name.replace("eye", "orb") } } }
        let mats = f.mesh.u32s("mat").unwrap().to_vec();
        let slot = f.mats.len() as u32;
        f.mats.push("Eyeball".into());
        // Two balls among its points, in place of some faces.
        let (mut at, mut own) = (f.mesh.positions.to_vec(), mats);
        let flat = r.below(5) == 0;
        let some = r.below(40);
        let start = r.below(own.len() - 80);
        for t in start..start + some { own[t] = slot; for c in t * 3..t * 3 + 3 { let v = f.mesh.corner_verts[c] as usize; let s = if r.below(2) == 0 { 0.03 } else { -0.03 }; let w = unit(r.v()); at[v] = add([s, -0.08, 1.65], mul(if flat { [w[0], 0., w[2]] } else { w }, 0.012)) } }
        f.mesh.positions = at.into();
        f.mesh.set_layer("mat", relay_mesh::Domain::Face, relay_mesh::Data::U32(own.into()));
        let mat = if r.below(10) == 0 { "Glass" } else { "Eyeball" };
        let (mut keep, mut mem) = (Keep::default(), Mem::new());
        let m = &mut *mem as M;
        let mut cf = body(&mut keep, &f);
        let mut why = null();
        let ok = unsafe { talk_eyes(m, &mut cf, keep.text(mat), &mut why) };
        let label = format!("{what}: {i}");
        match face::add_eyes(&mut f, mat) {
            Ok(()) => {
                assert!(ok, "{label}: {}", text(why));
                assert_eq!(f.joints.iter().map(|j| (j.name.clone(), j.parent.unwrap_or(usize::MAX), bits(&trs(&j.rest)))).collect::<Vec<_>>(), cf.joints.get().iter().map(|j| (text(j.name), j.parent, bits(&j.rest))).collect::<Vec<_>>(), "{label}");
                assert!(f.skin.iter().zip(cf.skin.get()).all(|(a, c)| hang_bits(&hang(a)) == hang_bits(c)), "{label}: skin");
                *said.entry("made".into()).or_default() += 1;
            }
            Err(e) => { assert!(!ok); assert_eq!(e, text(why), "{label}"); *said.entry(e.split(';').next().unwrap().into()).or_default() += 1 }
        }
    }
    times
}

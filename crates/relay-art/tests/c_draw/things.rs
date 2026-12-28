//! Things out of their .glb: `viewed_read` beside `Figure::read`.
use crate::c::{List, Mem, V3_};
use crate::convert::{Name, Text};
use crate::held::{CModel, Pose, P, S};
use crate::parts::{Keep, Luck};
use relay_art::rig::Figure;
use relay_mesh::{Data, Mesh};
use serde_json::{json, Value};
use std::ffi::CStr;
use std::sync::atomic::{AtomicUsize, Ordering::Relaxed};
static PLACED: AtomicUsize = AtomicUsize::new(0);
#[repr(C)] struct Look { materials: P, textures: P, images: List<(*const u8, usize)> }
extern "C" {
    fn viewed_read(m: S, file: *const u8, n: usize, name: Name, out: *mut CModel, look: *mut Look, notes: *mut List<Name>, why: *mut Name) -> bool;
    fn viewed_named(m: S, a: *mut CModel, own: *const crate::c::CMesh, of: List<u32>, names: List<Name>);
}
fn said<'a>(n: Name) -> &'a str { unsafe { CStr::from_ptr(n) }.to_str().unwrap() }
fn says(l: &List<Name>) -> Vec<&str> { l.get().iter().map(|n| said(*n)).collect() }
fn bits(d: &Data) -> Vec<u32> { match d { Data::V3(v) => v.iter().flatten().map(|x| x.to_bits()).collect(), Data::V2(v) => v.iter().flatten().map(|x| x.to_bits()).collect(), Data::U32(v) => v.to_vec(), Data::Rgba8(v) => v.iter().map(|c| u32::from_le_bytes(*c)).collect(), Data::F32(v) => v.iter().map(|x| x.to_bits()).collect() } }
fn alike(what: &str, a: &Mesh, m: &crate::c::CMesh) -> usize {
    assert_eq!(a.positions.iter().flatten().map(|x| x.to_bits()).collect::<Vec<_>>(), m.at.get().iter().flatten().map(|x| x.to_bits()).collect::<Vec<_>>(), "{what}: its points");
    assert_eq!(a.corner_verts.as_slice(), m.corners.get(), "{what}: its corners");
    assert_eq!(a.layers.len(), m.layers.n, "{what}: its layers");
    let mut n = a.positions.len() * 3 + a.corner_verts.len();
    for l in a.layers.iter() {
        let o = m.layers.get().iter().find(|o| said(o.name) == l.name).unwrap_or_else(|| panic!("{what}: no {}", l.name));
        assert_eq!((l.domain as u32, match &l.data { Data::F32(_) => 0, Data::V2(_) => 1, Data::V3(_) => 2, Data::Rgba8(_) => 3, Data::U32(_) => 4 }), (o.by, o.data.kind));
        let (x, y) = (bits(&l.data), unsafe { std::slice::from_raw_parts(o.data.list.p, o.data.list.n * [1, 2, 3, 1, 1][o.data.kind as usize]) });
        assert_eq!(x.len(), y.len(), "{what}: {}", l.name);
        if let Some(i) = x.iter().zip(y).position(|p| p.0 != p.1) { panic!("{what}: {} at {i}: {:?} {:?}", l.name, f32::from_bits(x[i]), f32::from_bits(y[i])) }
        n += x.len();
    }
    n
}
/// How many numbers were alike; `None` where both would not read it.
fn both(what: &str, glb: &[u8]) -> Option<usize> {
    let r = std::panic::catch_unwind(|| relay_art::rig::glb::read(glb, "SM_It"));
    let mut mem = Mem::new();
    let mm: S = &mut *mem;
    let mut out: CModel = unsafe { std::mem::zeroed() };
    let mut look = Look { materials: std::ptr::null(), textures: std::ptr::null(), images: List::default() };
    let (mut notes, mut why) = (List::default(), std::ptr::null());
    let good = unsafe { viewed_read(mm, glb.as_ptr(), glb.len(), c"SM_It".as_ptr(), &mut out, &mut look, &mut notes, &mut why) };
    let a = match r {
        // Where the Rust stops altogether the C has to say no.
        Err(_) => { assert!(!good, "{what}: the Rust stops at it"); return None }
        Ok(Err(e)) => { assert!(!good, "{what}: only the Rust says {e}"); let w = said(why); assert!(w == e || w.contains("so it is a body"), "{what}: {e} / {w}"); return None }
        Ok(Ok(a)) => a,
    };
    if !good && said(why).contains("so it is a body") { return None }
    assert!(good, "{what}: only the C says {}", said(why));
    assert_eq!(a.mats, says(&out.mats), "{what}");
    assert_eq!(a.joints.iter().map(|j| j.name.as_str()).collect::<Vec<_>>(), says(&out.joints), "{what}");
    assert_eq!((a.skin.is_empty() || a.joints.len() < 3, a.look.images.len()), (out.thing, look.images.n), "{what}");
    for (x, y) in a.look.images.iter().zip(look.images.get()) { assert_eq!(x.2, unsafe { std::slice::from_raw_parts(y.0, y.1) }, "{what}: a picture") }
    // Two bones of one name are told of by the Rust alone: nobody who draws hears it.
    let heard: Vec<&str> = a.notes.iter().map(String::as_str).filter(|n| !n.starts_with("two bones") && !n.contains("bones hang on nothing")).collect();
    let told = says(&notes);
    assert!(heard == told || told.starts_with(&heard) || heard.is_empty(), "{what}: {heard:?} {told:?}");
    let at = Pose { clip: -1, time: 0., off: 0. };
    let body = unsafe { &*out.body };
    let g = relay_art::rig::globals(&a.joints, &a.rest());
    for (i, j) in a.joints.iter().enumerate() {
        let mut k = 0;
        assert!((body.joint)(out.of, Text { p: j.name.as_ptr(), n: j.name.len() }, &mut k) && k as usize == i, "{what}: {}", j.name);
        let V3_(p) = (body.bone)(out.of, at, k);
        assert_eq!(p.map(f32::to_bits), g[i].t.map(f32::to_bits), "{what}: where {} is: {p:?} {:?}", j.name, g[i].t);
    }
    // And places on them as a recipe says one.
    for (i, j) in a.joints.iter().enumerate().take(4).filter(|j| !j.1.name.contains(['+', ':', '@'])) {
        for more in ["+0,.1,.12", ":.5", "@30", "+0,0,.05@-70"] {
            let n = format!("{}{more}", j.name);
            let (mut p, mut why) = (V3_::default().0, std::ptr::null());
            let good = (body.mount)(out.of, at, Text { p: n.as_ptr(), n: n.len() }, i as u32, &mut p, mm, &mut why);
            match crate::held::placed(&a, &n) {
                Ok(q) => { assert!(good, "{what}: only the C has no {n}: {}", said(why)); assert_eq!(p.map(f32::to_bits), q.map(f32::to_bits), "{what}: {n}: {p:?} {q:?}"); PLACED.fetch_add(1, Relaxed); }
                Err(e) => assert!(!good && said(why) == e, "{what}: {n}: {e} / {}", if good { "it is there" } else { said(why) }),
            }
        }
    }
    for (v, h) in a.skin.iter().enumerate() { assert_eq!(h[0].0 as u32, (body.holds)(out.of, v as u32), "{what}: what holds {v}") }
    let mut n = alike(what, &a.mesh, &out.mesh);
    // And the names of what it was made of, by where its faces are.
    let mut b = a.clone();
    let mut own = a.mesh.clone();
    if own.faces() > 0 {
        own.positions = std::sync::Arc::new(own.positions.iter().map(|p| p.map(|x| x + 1e-6)).collect());
        let of: Vec<u32> = (0..own.faces() as u32).map(|t| t % 3).collect();
        relay_art::render::calls::named_as(&mut b, &own, &of, vec!["Wick".into(), "Wax".into(), "Tin".into()]);
        let mut k = Keep::default();
        unsafe { viewed_named(mm, &mut out, crate::scenes::mesh(&own, &mut k), List::of(&of), crate::convert::list(["Wick", "Wax", "Tin"].map(crate::convert::name).to_vec())) };
        assert_eq!(b.named, says(&out.named));
        n += alike(what, &b.mesh, &out.mesh);
    }
    Some(n)
}
/// Those the recipes make that are soon made, and the same with things wrong in them.
pub fn files() {
    let e = relay_art::engine::Engine::default();
    let (mut n, mut good, mut bad) = (0, 0, 0);
    let mut luck = Luck(5);
    for r in ["a", "modelling", "physics", "validate", "rooms"] {
        let Ok(text) = std::fs::read_to_string(format!("recipes/{r}.star")).or_else(|e| if r == "a" { Ok(crate::asked::THINGS.to_string()) } else { Err(e) }) else { continue };
        let Ok(recipe) = e.recipe(&format!("{r}.star"), &text) else { continue };
        let only: Vec<String> = recipe.assets.iter().filter(|a| a.done.is_some()).take(4).map(|a| a.name.clone()).collect();
        if only.is_empty() { continue }
        for o in e.make(Some(Path::new("recipes")), &recipe, &only).unwrap() {
            n += both(&format!("{} of {r}", o.name), &o.built.glb).unwrap_or(0);
            good += 1;
            for i in 0..40 {
                let mut b = o.built.glb.clone();
                let long = 20 + u32::from_le_bytes(b[12..16].try_into().unwrap()) as usize;
                if i % 4 == 0 { b.truncate(luck.of(b.len())) } else { for _ in 0..1 + i % 3 { let at = if i % 2 == 0 { luck.of(long) } else { luck.of(b.len()) }; b[at] = luck.of(256) as u8 } }
                if both(&format!("{} of {r} spoilt, {i}", o.name), &b).is_none() { bad += 1 }
            }
        }
    }
    println!("{good} things read alike, {bad} of {} spoilt ones refused, {n} numbers", good * 40);
    assert!(good > 1);
}
use std::path::Path;
/// Files with all that a file may have: nodes in any order that hang on each other, turned, stretched and mirrored; every kind of number.
pub fn made_up() {
    std::panic::set_hook(Box::new(|_| ()));
    let (mut n, mut good) = (0, 0);
    let mut worst = None;
    for seed in 0..3000u64 {
        let mut l = Luck(seed + 1);
        let glb = file(&mut l);
        match std::panic::catch_unwind(|| both(&format!("made up {seed}"), &glb)) { Ok(Some(k)) => { n += k; good += 1 } Ok(None) => {} Err(e) => { worst = Some(e); break } }
    }
    let _ = std::panic::take_hook();
    if let Some(e) = worst { println!("{:?}", e.downcast_ref::<String>()); std::panic::resume_unwind(e) }
    println!("{good} of 3000 made up files read alike, {n} numbers; {} places on their bones", PLACED.load(Relaxed));
    assert!(PLACED.load(Relaxed) > 100);
    assert!(good > 1500);
}
fn file(l: &mut Luck) -> Vec<u8> {
    let mut bin: Vec<u8> = Vec::new();
    let (mut views, mut acc) = (Vec::new(), Vec::new());
    let mut put = |l: &mut Luck, kind: u64, each: usize, count: usize, most: usize, norm: bool| -> Value {
        while bin.len() % 4 > 0 { bin.push(0) }
        let from = bin.len();
        let w = match kind { 5120 | 5121 => 1, 5122 | 5123 => 2, _ => 4 };
        let stride = if l.of(4) == 0 { each * w + 4 } else { 0 };
        for _ in 0..count {
            for _ in 0..each { match kind {
                5126 => bin.extend((if most > 0 { l.of(most) as f32 } else { l.of(9) as f32 / 4. - 1. + if l.of(3) == 0 { l.one() } else { 0. } }).to_le_bytes()),
                5125 => bin.extend((l.of(most.max(1)) as u32).to_le_bytes()),
                5122 | 5123 => bin.extend((if most > 0 { l.of(most) } else { l.of(65536) } as u16).to_le_bytes()),
                _ => bin.push(if most > 0 { l.of(most) } else { l.of(256) } as u8),
            } }
            if stride > 0 { bin.extend([7u8; 4]) }
        }
        let mut v = json!({"buffer": 0, "byteOffset": from, "byteLength": bin.len() - from});
        if stride > 0 { v["byteStride"] = json!(stride) }
        views.push(v);
        let mut a = json!({"bufferView": views.len() - 1, "componentType": kind, "count": count, "type": (["", "SCALAR", "VEC2", "VEC3", "VEC4"][each])});
        if norm { a["normalized"] = json!(true) }
        if l.of(40) == 0 { a.as_object_mut().unwrap().remove("bufferView"); }
        if kind == 5126 && l.of(12) == 0 && count > 1 {
            while bin.len() % 4 > 0 { bin.push(0) }
            let at = bin.len();
            for _ in 0..2 { bin.push(l.of(count) as u8) }
            while bin.len() % 4 > 0 { bin.push(0) }
            let to = bin.len();
            for _ in 0..2 * each { bin.extend(l.one().to_le_bytes()) }
            views.push(json!({"buffer": 0, "byteOffset": at, "byteLength": to - at}));
            views.push(json!({"buffer": 0, "byteOffset": to, "byteLength": bin.len() - to}));
            a["sparse"] = json!({"count": 2, "indices": {"bufferView": views.len() - 2, "componentType": 5121}, "values": {"bufferView": views.len() - 1}});
        }
        acc.push(a);
        json!(acc.len() - 1)
    };
    let meshes: Vec<Value> = (0..1 + l.of(3)).map(|i| {
        let prims: Vec<Value> = (0..1 + l.of(2)).map(|_| {
            let n = 3 + l.of(30);
            let mut at = json!({"POSITION": put(l, 5126, 3, n, 0, false)});
            if l.of(3) > 0 { let (k, z) = (if l.of(4) == 0 { 5120 } else { 5126 }, (l.of(5) == 0) as usize); at["NORMAL"] = put(l, k, 3, n, z, true) }
            if l.of(3) > 0 { let k = [5126, 5123, 5121][l.of(3)]; at["TEXCOORD_0"] = put(l, k, 2, n, 0, true) }
            if l.of(2) > 0 { let w = 3 + l.of(2); let k = [5126, 5123, 5121][l.of(3)]; at["COLOR_0"] = put(l, k, w, n, 0, true) }
            else if l.of(2) > 0 { at["TEXCOORD_1"] = put(l, 5126, 2, n, 0, false); at["TEXCOORD_2"] = put(l, 5126, 2, n, 0, false) }
            let mut p = json!({"attributes": at});
            if l.of(4) > 0 { let c = l.of(20) * 3; let k = [5125, 5123, 5121, 5126][l.of(4)]; let n = n + (l.of(200) == 0) as usize; p["indices"] = put(l, k, 1, c, n, false) }
            if l.of(3) > 0 { p["material"] = json!(l.of(3)) }
            if l.of(12) == 0 { p["mode"] = json!(1 + l.of(4)) }
            p
        }).collect();
        let mut m = json!({"primitives": prims});
        if l.of(2) == 0 { m["name"] = json!(format!("{}mesh{i}", if l.of(6) == 0 { "UCX_" } else { "" })) }
        m
    }).collect();
    let n = 1 + l.of(6);
    // Each hangs on one that came before it, in an order of its own.
    let mut order: Vec<usize> = (0..n).collect();
    for i in (1..n).rev() { order.swap(i, l.of(i + 1)) }
    let mut nodes: Vec<Value> = (0..n).map(|i| {
        let mut o = json!({});
        if l.of(5) > 0 { o["name"] = json!(format!("n{}", l.of(4))) }
        if l.of(3) > 0 || i == 0 { o["mesh"] = json!(l.of(meshes.len())) }
        if l.of(4) == 0 { o["matrix"] = json!((0..16).map(|k| if k % 5 == 0 { 1. } else if k % 4 == 3 { 0. } else { l.one() as f64 }).collect::<Vec<f64>>()) } else {
            if l.of(2) > 0 { o["translation"] = json!([l.one(), l.one(), 2]) }
            if l.of(2) > 0 { o["rotation"] = json!([l.one(), l.one(), l.one(), 0.7]) }
            if l.of(3) == 0 { o["scale"] = json!([l.one() * 2. - 1., 0.01, 1]) }
        }
        o
    }).collect();
    for i in 1..n { if l.of(4) > 0 { let up = order[l.of(i)]; let c = nodes[up].as_object_mut().unwrap().entry("children").or_insert(json!([])); c.as_array_mut().unwrap().push(json!(order[i])) } }
    let doc = json!({"asset": {"version": "2.0", "generator": "x"}, "nodes": nodes, "meshes": meshes, "accessors": acc, "bufferViews": views, "buffers": [{"byteLength": bin.len()}],
        "materials": [{"name": "Red", "extras": {"relay": {"marks": true}}}, {}, {"name": "Blue"}]});
    let mut text = serde_json::to_vec(&doc).unwrap();
    while text.len() % 4 > 0 { text.push(b' ') }
    let mut out = b"glTF\x02\0\0\0\0\0\0\0".to_vec();
    out.extend((text.len() as u32).to_le_bytes());
    out.extend(b"JSON");
    out.extend(&text);
    out.extend((bin.len() as u32).to_le_bytes());
    out.extend(b"BIN\0");
    out.extend(&bin);
    out
}

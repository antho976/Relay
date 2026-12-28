//! Figures in and out of files in C (`c/fig`) beside `src/rig/glb.rs` and `fbx.rs`: every byte that is written, every bit of what is read, and
//! the same words for a file that is not one.

#[path = "c_mesh/both.rs"]
mod mesh;
#[path = "c_rig/both.rs"]
mod both;

use both::{c_bits, fs, hang_bits, pose_bits, text, CFigure, Keep, Rng, Text};
use mesh::c::{List, Mem};
use relay_art::engine::Engine;
use relay_art::rig::{self, Figure};
use serde_json::{json, Value};
use std::panic::{catch_unwind, AssertUnwindSafe};
use std::ptr::null;

type M = *mut Mem;
#[repr(C)] #[derive(Clone, Copy)] struct CJson { kind: u8, log: u8, n: usize, p: *const u8 }
#[repr(C)] #[derive(Clone, Copy)] struct CImage { kind: Text, name: Text, bytes: List<u8> }      // c: FileImage
#[repr(C)] #[derive(Clone, Copy)] struct CMap { material: Text, size: u32, within: bool, file: [List<u8>; 5], grained: bool, metres: f32, strength: f32, beside: List<[usize; 4]>, made: *const u8, drawings: usize }
extern "C" {
    fn json_read(m: M, text: *const u8, n: usize, out: *mut CJson, wrong: *mut [u8; 176]) -> bool;
    fn fig_write(m: M, f: *const CFigure, maps: *const List<CMap>, skinned: bool) -> List<u8>;
    fn fig_read(m: M, p: *const u8, n: usize, name: Text, threads: u32, out: *mut CFigure, why: *mut Text) -> bool;
}
fn none<T>() -> List<T> { List { p: std::ptr::null_mut(), n: 0, cap: 0 } }
fn as_list<T, U>(l: List<T>) -> List<U> { List { p: l.p.cast(), n: l.n, cap: l.cap } }
fn jsons(m: M, keep: &mut Keep, v: &[Value]) -> List<u8> {
    let all = v.iter().map(|v| {
        let t = keep.list(serde_json::to_vec(v).unwrap());
        let mut o = CJson { kind: 0, log: 0, n: 0, p: null() };
        assert!(unsafe { json_read(m, t.p, t.n, &mut o, &mut [0; 176]) });
        o
    }).collect();
    as_list(keep.list(all))
}
/// A figure in C with all a file says of it: its looks, and what was done to its clips.
fn given(m: M, keep: &mut Keep, f: &Figure) -> CFigure {
    let mut c = keep.figure(f);
    let images = f.look.images.iter().map(|(k, n, b)| CImage { kind: keep.text(k), name: keep.text(n), bytes: keep.list(b.clone()) }).collect();
    c.look = [jsons(m, keep, &f.look.materials), jsons(m, keep, &f.look.textures), jsons(m, keep, &f.look.samplers), as_list(keep.list(images))];
    for (i, k) in f.clips.iter().enumerate() {
        let did: Vec<Value> = k.did.iter().map(|d| serde_json::to_value(d).unwrap()).collect();
        unsafe { (*c.clips.p.add(i)).did = as_list(jsons(m, keep, &did)) }
    }
    c
}
fn maps(keep: &mut Keep, f: &Figure) -> List<CMap> {
    use relay_art::tex::{Kind, Out};
    let all = f.maps.iter().flat_map(|x| x.all()).map(|x| CMap {
        material: keep.text(&x.material), size: x.size, within: matches!(x.out, Out::Glb | Out::Both),
        file: [Kind::Color, Kind::Normal, Kind::Orm, Kind::Glow, Kind::Grain].map(|k| x.get(k).map_or(none(), |b| keep.list(b.to_vec()))),
        grained: x.grain.is_some(), metres: x.grain.map_or(0., |g| g[0]), strength: x.grain.map_or(0., |g| g[1]), beside: none(), made: null(), drawings: 0,
    }).collect();
    keep.list(all)
}
/// The same bytes, but for which of the many things that are no number one of a spoilt file is.
fn alike(a: &[u8], b: &[u8]) -> bool {
    let nan = |x: &[u8]| f32::from_le_bytes([x[0], x[1], x[2], x[3]]).is_nan();
    a.len() == b.len() && a.chunks(4).zip(b.chunks(4)).all(|(x, y)| x == y || nan(x) && nan(y))
}
/// Where two files part, in words.
fn apart(a: &[u8], b: &[u8]) -> String {
    let at = a.iter().zip(b).position(|(x, y)| x != y).unwrap_or(a.len().min(b.len()));
    let near = |x: &[u8]| String::from_utf8_lossy(&x[at.saturating_sub(120).min(x.len())..(at + 80).min(x.len())]).into_owned();
    format!("{} and {} bytes, apart at {at}:\n  {}\n  {}", a.len(), b.len(), near(a), near(b))
}
fn written(what: &str, f: &Figure) -> usize {
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m = &mut *mem as M;
    let (c, x) = (given(m, &mut keep, f), maps(&mut keep, f));
    for skinned in [true, false] {
        let (a, b) = (rig::glb::write_with(f, skinned), unsafe { fig_write(m, &c, &x, skinned) });
        assert!(a == b.get(), "{what}, skinned {skinned}: {}", apart(&a, b.get()));
    }
    2
}
fn same(what: &str, f: &Figure, c: &CFigure) -> usize {
    let words = |l: &List<Text>| l.get().iter().map(|t| text(*t)).collect::<Vec<_>>();
    assert_eq!(f.name, text(c.name));
    let joints: Vec<_> = f.joints.iter().map(|j| (j.name.clone(), j.parent.unwrap_or(usize::MAX), both::bits(&both::trs(&j.rest)))).collect();
    assert_eq!(joints, c.joints.get().iter().map(|j| (text(j.name), j.parent, both::bits(&j.rest))).collect::<Vec<_>>(), "{what}: joints");
    mesh::same(what, &f.mesh, &mesh::take(&c.mesh));
    assert!(f.skin.iter().map(|h| hang_bits(&both::hang(h))).eq(c.skin.get().iter().map(hang_bits)), "{what}: skin");
    assert_eq!((&f.mats, &f.notes, &f.hairy, f.loose), (&words(&c.mats), &words(&c.notes), &words(&c.hairy), c.loose), "{what}");
    assert_eq!([f.pitch.to_bits(), f.high.to_bits()], [c.pitch.to_bits(), c.high.to_bits()], "{what}: heels");
    let morphs: Vec<_> = f.morphs.iter().map(|x| (x.name.clone(), x.moves.iter().map(|(v, d)| (*v, d.map(f32::to_bits))).collect::<Vec<_>>())).collect();
    assert_eq!(morphs, c.morphs.get().iter().map(|x| (text(x.name), x.moves.get().iter().map(|v| (v.v, v.by.map(f32::to_bits))).collect::<Vec<_>>())).collect::<Vec<_>>(), "{what}: morphs");
    assert_eq!(f.clips.len(), c.clips.n, "{what}: clips");
    let mut n = 6 + f.joints.len() + f.skin.len() + f.morphs.len();
    for (a, b) in f.clips.iter().zip(c.clips.get()) {
        assert_eq!((&a.name, a.fps.to_bits(), a.looped, a.thin, a.frames.len(), a.morphs.len()), (&text(b.name), b.fps.to_bits(), b.looped, b.thin, b.frames.n, b.morphs.n), "{what}: clip");
        for (i, (p, q)) in a.frames.iter().zip(b.frames.get()).enumerate() { let (p, q) = (pose_bits(p), c_bits(q)); if p != q { let j = p.iter().zip(&q).position(|(x, y)| x != y).unwrap(); panic!("{what}: {} frame {i}, bone {j}: {:?} {:?}", a.name, p[j].map(f32::from_bits), q[j].map(f32::from_bits)) } }
        for (p, q) in a.morphs.iter().zip(b.morphs.get()) { assert_eq!(fs(p), fs(q.get()), "{what}: {}", a.name) }
        let events: Vec<_> = a.events.iter().map(|e| (e.name.clone(), e.t.to_bits(), e.long.map_or(-1f32, |l| l.max(0.)).to_bits(), e.bone.clone())).collect();
        assert_eq!(events, b.events.get().iter().map(|e| (text(e.name), e.t.to_bits(), e.long.to_bits(), (!e.bone.is_null()).then(|| text(e.bone)))).collect::<Vec<_>>(), "{what}: events");
        n += 1 + a.frames.len();
    }
    n
}
#[derive(Default, Debug)]
struct Tally { read: usize, refused: usize, stopped: usize, things: usize }
/// Read by both; what comes of it is written again by both, which holds its looks too.
fn read(what: &str, bytes: &[u8], t: &mut Tally) {
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m = &mut *mem as M;
    let own = keep.list(bytes.to_vec());
    let (name, mut c, mut why) = (keep.text("SK_It"), keep.figure(&Figure::default()), null());
    let ok = unsafe { fig_read(m, own.p, own.n, name, 1 + t.read as u32 % 2, &mut c, &mut why) };
    match catch_unwind(AssertUnwindSafe(|| Figure::read(bytes, "SK_It"))) {
        Err(_) => { assert!(!ok, "{what}: the Rust stops at it and the C takes it"); t.stopped += 1 }
        Ok(Err(e)) => { assert!(!ok, "{what}: {e}"); assert_eq!(e, text(why), "{what}"); t.refused += 1 }
        Ok(Ok(f)) => {
            assert!(ok, "{what}: {}", text(why));
            t.things += same(what, &f, &c);
            t.read += 1;
            // Written by the Rust only if all its points are ones it has.
            let (a, x) = (catch_unwind(AssertUnwindSafe(|| rig::glb::write(&f))), none());
            if let Ok(a) = a { let b = unsafe { fig_write(m, &c, &x, true) }; assert!(alike(&a, b.get()), "{what}, again: {}", apart(&a, b.get())); }
        }
    }
}

// ---- files made here
fn arm() -> Figure {
    use relay_art::rig::{hang, math::{euler, Trs}, Clip, Joint, Morph};
    let joint = |name: &str, parent, t| Joint { name: name.into(), parent, rest: Trs { t, r: euler([5., 20., -30.]), s: [1.; 3] } };
    let mut f = Figure { name: "SK_Arm".into(), joints: vec![joint("root", None, [0.; 3]), joint("upper", Some(0), [0., 0.1, 1.]), joint("lower", Some(1), [0.3, 0., 0.])], mats: vec!["Skin".into(), "Hair".into()], ..Default::default() };
    f.mesh = relay_mesh::Mesh::from_triangles(vec![[0., 0., 1.], [0.5, 0., 1.], [0.5, 0.3, 1.2], [0.1, 0.2, 0.4]], &[[0, 1, 2], [0, 2, 3]]);
    use relay_mesh::{Data, Domain};
    f.mesh.set_layer("mat", Domain::Face, Data::U32(std::sync::Arc::new(vec![0, 1])));
    f.mesh.set_layer("color", Domain::Corner, Data::Rgba8(std::sync::Arc::new((0..6).map(|i| [i * 40, 7, 200, 255 - i]).collect())));
    f.mesh.set_layer("uv", Domain::Corner, Data::V2(std::sync::Arc::new((0..6).map(|i| [i as f32 * 0.1, 0.3]).collect())));
    f.skin = vec![hang(vec![(1, 1.)]), hang(vec![(1, 0.3), (2, 0.7)]), hang(vec![(2, 1.)]), hang((0..3).map(|j| (j, 1. + j as f32)).collect())];
    f.morphs = vec![Morph { name: "Flex".into(), moves: vec![(2, [0., 0.1, 0.05])] }, Morph { name: "Bend".into(), moves: vec![(0, [0.01, 0., 0.]), (3, [0., 0., -0.2])] }];
    f.look.materials = vec![json!({"name": "Skin", "extras": {"relay": {"marks": true}}, "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "roughnessFactor": 0.5}, "normalTexture": {"index": 0}}), json!({"name": "Hair", "extras": {"relay": {"hair": {"open": true}}}, "extensions": {"KHR_materials_sheen": {}}})];
    f.look.textures = vec![json!({"source": 0, "sampler": 0})];
    f.look.samplers = vec![json!({"wrapS": 10497})];
    f.look.images = vec![("image/png".into(), "T_A".into(), vec![1, 2, 3, 4, 5])];
    (f.pitch, f.high) = (31.5, 0.071);
    for (k, thin) in [false, true].into_iter().enumerate() {
        let frames = (0..12).map(|i| { let mut p = f.rest(); p[1].r = euler([i as f64 * 6., 10., 0.]); p[2].t[0] += (i * (k + 1)) as f32 * 0.01; if k == 1 { p[2].s = [1. + i as f32 * 0.1, 1., 1.] } p }).collect();
        let events = vec![serde_json::from_value(json!({"name": "hit", "t": 0.2, "long": 0.05, "bone": "lower"})).unwrap(), serde_json::from_value(json!({"name": "cue", "t": 0.1})).unwrap()];
        f.clips.push(Clip { name: format!("Wave{k}"), fps: [30., 24.][k], thin, events, morphs: (0..12).map(|i| vec![i as f32 / 11., 0.5]).collect(), frames, ..Clip::default() });
    }
    f
}
fn packed(doc: &Value, bin: &[u8]) -> Vec<u8> {
    let mut t = serde_json::to_vec(doc).unwrap();
    while t.len() % 4 > 0 { t.push(b' ') }
    let mut o = b"glTF".to_vec();
    o.extend(2u32.to_le_bytes());
    o.extend(((28 + t.len() + bin.len()) as u32).to_le_bytes());
    o.extend((t.len() as u32).to_le_bytes());
    o.extend(b"JSON");
    o.extend(&t);
    o.extend((bin.len() as u32).to_le_bytes());
    o.extend(b"BIN\0");
    o.extend(bin);
    o
}
fn unpacked(b: &[u8]) -> (Value, Vec<u8>) { let n = u32::from_le_bytes([b[12], b[13], b[14], b[15]]) as usize; (serde_json::from_slice(&b[20..20 + n]).unwrap(), b[28 + n..].to_vec()) }
/// What other tools write: numbers of every kind, some told as few changes, curves, steps, matrices, a mirrored one, one mesh twice, strips.
fn other(skin: bool) -> Vec<u8> {
    let (mut bin, mut views, mut says) = (Vec::<u8>::new(), Vec::new(), Vec::new());
    let mut put = |b: Vec<u8>, kind: u32, n: usize, ty: &str, norm: bool, stride: usize| {
        while bin.len() % 4 > 0 { bin.push(0) }
        let mut v = json!({"buffer": 0, "byteOffset": bin.len(), "byteLength": b.len()});
        if stride > 0 { v["byteStride"] = json!(stride) }
        bin.extend(b);
        views.push(v);
        let mut a = json!({"bufferView": views.len() - 1, "componentType": kind, "count": n, "type": ty});
        if norm { a["normalized"] = json!(true) }
        says.push(a);
        says.len() - 1
    };
    let f = |v: &[f32]| v.iter().flat_map(|x| x.to_le_bytes()).collect::<Vec<u8>>();
    let s = |v: &[i16]| v.iter().flat_map(|x| x.to_le_bytes()).collect::<Vec<u8>>();
    let pos = put(f(&[0., 0., 0., 1., 0., 0., 1., 1., 0., 0., 1., 0.2, 0., 0., 0.]), 5126, 5, "VEC3", false, 0);
    let few_at = put(vec![1, 4], 5121, 2, "SCALAR", false, 0);
    let few = put(f(&[1.5, 0., 0.1, 0.3, 0.3, 2.]), 5126, 2, "VEC3", false, 0);
    let nrm = put(s(&[0, 0, 32767, 0, 0, 32767, 0, 0, 0, 32767, 0, 0, 0, -32768, 0, 0, 100, 100, 100, 0]), 5122, 5, "VEC3", true, 8);
    let uv = put(s(&[0, 0, -1, 0, -1, -1, 0, 77, 5, 5]), 5123, 5, "VEC2", true, 0);
    let col = put((0..15).map(|i| i * 17).collect(), 5121, 5, "VEC3", true, 0);
    let on = put(vec![0, 1, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 2, 1, 0, 0], 5121, 5, "VEC4", false, 0);
    let by = put(vec![200, 55, 0, 0, 255, 0, 0, 0, 0, 0, 0, 0, 255, 0, 0, 0, 100, 100, 55, 0], 5121, 5, "VEC4", true, 0);
    let idx = put([0u32, 1, 2, 0, 2, 3, 4, 1, 1, 3, 4, 0].iter().flat_map(|x| x.to_le_bytes()).collect(), 5125, 12, "SCALAR", false, 0);
    let small = put(vec![0, 1, 2, 3, 2, 1, 4], 5121, 7, "SCALAR", false, 0);
    let bend = put(f(&[0., 0., 0., 0.1, 0., 0., 0., 0., 0., 0., 0.2, 0., 0., 0., 0.]), 5126, 5, "VEC3", false, 0);
    let time = put(f(&[0., 0.25, 1.]), 5126, 3, "SCALAR", false, 0);
    let even = put(f(&[0.04, 0.08, 0.12, 0.16]), 5126, 4, "SCALAR", false, 0);
    let curve = put(f(&(0..27).map(|i| (i * 7 % 11) as f32 * 0.1).collect::<Vec<_>>()), 5126, 9, "VEC3", false, 0);
    let turns = put(s(&[0, 0, 0, 32767, 0, 23170, 0, 23170, 0, 0, 32767, 0]), 5122, 3, "VEC4", true, 0);
    let steps = put(f(&[1., 1., 1., 2., 2., 2., 1., 3., 1., 1., 1., 0.5]), 5126, 4, "VEC3", false, 0);
    let w = put(f(&[0., 0.5, 1., 0., 0.3, 0.3]), 5126, 6, "SCALAR", false, 0);
    let back = put(f(&[1., 0., 0., 0., 0., 1., 0., 0., 0., 0., 1., 0., 0., 0., 0., 1., 0.01, 0., 0., 0., 0., 0.01, 0., 0., 0., 0., 0.01, 0., -0.3, -1., 0., 1., 1., 0., 0., 0., 0., 0., 1., 0., 0., -1., 0., 0., 0., 0.5, 0., 1.]), 5126, 3, "MAT4", false, 0);
    says[pos]["sparse"] = json!({"count": 2, "indices": {"bufferView": few_at, "componentType": 5121}, "values": {"bufferView": few}});
    let mut body = json!({"name": "Body", "mesh": 0, "scale": [-1, 1, 1]});
    if skin { body["skin"] = json!(0) }
    let mut doc = json!({
        "asset": {"version": "2.0"}, "accessors": says, "bufferViews": views, "buffers": [{"byteLength": bin.len()}],
        "nodes": [body, {"name": "Hips", "children": [2, 3], "matrix": [0, 1, 0, 0, -1, 0, 0, 0, 0, 0, 1, 0, 0.1, 0.9, 0, 1]}, {"name": "Leg", "translation": [0.1, -0.4, 0], "scale": [0.01, 0.01, 0.01]}, {"name": "Leg", "rotation": [0, 0.6, 0, 0.8], "children": [5]},
            {"name": "Armature", "children": [1, 0], "scale": [100, 100, 100]}, {"mesh": 1, "translation": [0, 0, 1]}, {"name": "UCX_Box", "mesh": 1}, {"mesh": 1}],
        "meshes": [
            {"name": "Body", "extras": {"targetNames": ["Smile"]}, "primitives": [
                {"attributes": {"POSITION": pos, "NORMAL": nrm, "TEXCOORD_0": uv, "COLOR_0": col, "JOINTS_0": on, "WEIGHTS_0": by}, "indices": idx, "targets": [{"POSITION": bend}, {}], "material": 1},
                {"attributes": {"POSITION": pos, "JOINTS_0": on, "WEIGHTS_0": by}, "mode": 4, "indices": small, "targets": [{"POSITION": bend}, {"POSITION": bend}]}, {"attributes": {"POSITION": pos}, "mode": 5}]},
            {"primitives": [{"attributes": {"POSITION": bend, "TEXCOORD_1": uv, "TEXCOORD_2": uv}, "material": 0}, {"attributes": {"POSITION": pos, "TEXCOORD_1": uv, "TEXCOORD_2": uv}, "material": 2}]}],
        "materials": [{"name": "A"}, {}, {"name": "A", "extras": {"relay": {"marks": true, "fur": {}}}}],
        "animations": [
            {"name": "Walk", "samplers": [{"input": time, "output": curve, "interpolation": "CUBICSPLINE"}, {"input": time, "output": turns}, {"input": even, "output": steps, "interpolation": "STEP"}, {"input": time, "output": w}],
                "channels": [{"sampler": 0, "target": {"node": 1, "path": "translation"}}, {"sampler": 1, "target": {"node": 3, "path": "rotation"}}, {"sampler": 2, "target": {"node": 2, "path": "scale"}}, {"sampler": 3, "target": {"node": 0, "path": "weights"}}, {"sampler": 3, "target": {"node": 0, "path": "pointer"}}],
                "extras": {"events": [{"name": "step", "t": 0.25, "bone": "Leg"}, ["cue", 1, 0.5]]}},
            {"samplers": [{"input": even, "output": steps}], "channels": [{"sampler": 0, "target": {"node": 5, "path": "translation"}}]}],
    });
    if skin { doc["skins"] = json!([{"joints": [1, 2, 3], "inverseBindMatrices": back}]) }
    packed(&doc, &bin)
}

/// A place in a document, any with the same chance.
fn somewhere<'a>(v: &'a mut Value, r: &mut Rng) -> &'a mut Value {
    fn count(v: &Value) -> usize { 1 + match v { Value::Array(a) => a.iter().map(count).sum(), Value::Object(o) => o.values().map(count).sum(), _ => 0usize } }
    fn at(v: &mut Value, mut i: usize) -> &mut Value {
        if i == 0 { return v }
        i -= 1;
        let kids: Vec<&mut Value> = match v { Value::Array(a) => a.iter_mut().collect(), Value::Object(o) => o.values_mut().collect(), _ => unreachable!() };
        for k in kids { let n = count(k); if i < n { return at(k, i) } i -= n }
        unreachable!()
    }
    let n = count(v);
    at(v, r.below(n))
}
fn spoil(doc: &mut Value, r: &mut Rng) {
    for _ in 0..1 + r.below(2) {
        let other = somewhere(doc, r).clone();
        let v = somewhere(doc, r);
        match r.below(12) {
            0 => *v = other,
            1 => *v = Value::Null,
            2 => *v = json!([0, 1, 2, 3, 4, 5, 7, 12, 100, 5120, 5121, 5122, 5123, 5125, 5126, 65536, 4000000000u32][r.below(17)]),
            3 => *v = json!([-1., 0.5, 1e-9, 1e30, 24., 0.01][r.below(6)]),
            4 => *v = json!(["SCALAR", "VEC2", "VEC3", "VEC4", "MAT4", "STEP", "rotation", "weights", "UCX_", "Leg", "x"][r.below(11)]),
            5 => *v = json!(r.below(2) == 0),
            _ => match v {
                Value::Array(a) if !a.is_empty() => { let (i, k) = (r.below(a.len()), r.below(a.len())); match r.below(3) { 0 => { a.remove(i); } 1 => a.swap(i, k), _ => { let x = a[i].clone(); a.insert(k, x) } } }
                Value::Object(o) if !o.is_empty() => { let k = o.keys().nth(r.below(o.len())).unwrap().clone(); o.remove(&k); }
                Value::Number(n) => { let x = n.as_f64().unwrap_or(0.); *v = if x.fract() == 0. { json!((x + [1., -1., 2., 4.][r.below(4)]).max(0.) as u64) } else { json!(x * -1.3) } }
                _ => {}
            },
        }
    }
}
fn quiet() { std::panic::set_hook(Box::new(|i| if std::env::var("LOUD").is_ok() || i.location().is_some_and(|l| l.file().contains("c_fig") || l.file().contains("both")) { eprintln!("{i}") })) }

#[test]
fn files_made_here() {
    quiet();
    let (mut t, mut r) = (Tally::default(), Rng(11));
    let f = arm();
    assert_eq!(written("the arm", &f), 2);
    for (what, b) in [("the arm", rig::glb::write(&f)), ("its bones", rig::glb::write_with(&f, false)), ("another's", other(true)), ("another's without a skin", other(false))] {
        let before = t.read;
        read(what, &b, &mut t);
        assert_eq!(t.read, before + 1, "{what} is a good one");
        for _ in 0..60 { read(what, &b[..r.below(b.len())], &mut t) }
        let (doc, bin) = unpacked(&b);
        let times = std::env::var("TIMES").ok().and_then(|x| x.parse().ok()).unwrap_or(3000);
        for i in 0..times {
            let (mut d, mut bin) = (doc.clone(), bin.clone());
            if i % 4 > 0 { spoil(&mut d, &mut r) }
            if i % 4 == 0 { for _ in 0..1 + r.below(3) { let k = r.below(bin.len()); bin[k] = [0, 1, 255, 128, 63][r.below(5)] } }
            let b = packed(&d, &bin);
            if let Ok(p) = std::env::var("LAST") { std::fs::write(p, &b).unwrap() }
            read(&format!("{what}, spoilt {i}"), &b, &mut t);
        }
        println!("{what}: {t:?}");
    }
    assert!(t.read > 1000 && t.refused > 1000 && t.stopped > 0 && t.things > 10_000, "{t:?}");
}

/// `.fbx` files, as text: whole, cut short, and with words and numbers that are others.
#[test]
fn files_of_others() {
    quiet();
    let (mut t, mut r) = (Tally::default(), Rng(12));
    let whole = include_str!("c_fig/body.fbx");
    read("the body", whole.as_bytes(), &mut t);
    assert_eq!(t.read, 1, "a good one");
    let f = Figure::read(whole.as_bytes(), "x").unwrap();
    println!("the body: {} joints, {} points, {} morphs, {} clips of {} frames, {:?}", f.joints.len(), f.skin.len(), f.morphs.len(), f.clips.len(), f.clips[0].frames.len(), f.notes);
    assert!(f.joints.len() > 1 && f.morphs.len() == 1 && f.clips.len() == 1 && f.clips[0].morphs.len() > 5);
    let lines: Vec<&str> = whole.lines().collect();
    for i in 0..std::env::var("TIMES").ok().and_then(|x| x.parse().ok()).unwrap_or(4000) {
        let mut l: Vec<String> = lines.iter().map(|s| s.to_string()).collect();
        for _ in 0..1 + r.below(3) {
            let k = r.below(l.len());
            match r.below(6) {
                0 => { l.remove(k); }
                1 => { let x = lines[r.below(lines.len())].to_string(); l.insert(k, x) }
                2 if i % 8 == 0 => l.truncate(k),
                _ => {
                    // One of its numbers.
                    let mut p: Vec<String> = l[k].split(',').map(str::to_string).collect();
                    let n = r.below(p.len());
                    if p[n].trim().trim_start_matches("a: ").parse::<f64>().is_ok() || p.len() > 1 { p[n] = ["0", "1", "-1", "2.5", "3", "-7", "100", "1e30", "201", "202", "400", "x"][r.below(12)].into() }
                    l[k] = p.join(",");
                }
            }
        }
        let b = l.join("\n");
        if let Ok(p) = std::env::var("LAST") { std::fs::write(p, &b).unwrap() }
        read(&format!("the body, spoilt {i}"), b.as_bytes(), &mut t);
    }
    println!("{t:?}");
    assert!(t.read > 1000 && t.refused > 100 && t.things > 10_000, "{t:?}");
}

/// Of the recipes' figures, their pictures and all: `FIG=acting.star,home.star` for others than these.
#[test]
fn what_the_recipes_make() {
    quiet();
    let (e, mut n, mut painted, mut t) = (Engine::default(), 0, 0, Tally::default());
    for file in std::env::var("FIG").unwrap_or("modelling.star,physics.star".into()).split(',') {
        let source = std::fs::read_to_string(format!("recipes/{file}")).expect("a recipe");
        let recipe = (*e.recipe(file, &source).unwrap_or_else(|e| panic!("{file}: {e}"))).clone();
        for made in e.figures(None, &recipe, &[]).unwrap_or_else(|e| panic!("{file}: {e}")) {
            let f = &made.figure;
            let what = format!("{file}, {}", f.name);
            n += written(&what, f);
            painted += usize::from(f.maps.is_some());
            read(&what, &rig::glb::write(f), &mut t);
            println!("{what}: {} faces, {} clips, painted {}", f.mesh.faces(), f.clips.len(), f.maps.is_some());
        }
    }
    println!("{n} files, {painted} painted figures, read back {t:?}");
    assert!(n > 2 && t.read * 2 == n);
}

//! Heads made from the cage: joined to their bodies without a gap, lids that slide over the eye,
//! sliders that do what they say, paint that lies where the face's parts are, the same each time.

use relay_art::engine::Engine;
use relay_art::rig::human::{build::HumanRecipe, bust, face, scan};
use relay_art::rig::Figure;
use relay_art::tex::{paint::pixels, visage::LAYERS, Kind};
use relay_mesh::math::{add, cross, dot, len, mul, sub, V3};
use std::collections::HashMap;
use std::sync::Arc;

fn made(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).remove(0).figure.clone()
}

fn mat(f: &Figure, n: &str) -> u32 {
    f.mats.iter().position(|m| m == n).unwrap_or_else(|| panic!("no {n} among {:?}", f.mats)) as u32
}

/// The cage is whole: open only where the eye, the mouth's bag and the neck are, all of it smooth.
#[test]
fn the_cage_is_whole() {
    let b = bust::base();
    assert!(b.on.len() > 600 && b.on.len() == b.of.len() && b.still.len() == b.over.len());
    // The smooth surface goes through the points that were written.
    let most = b.on.iter().zip(&b.still).map(|(a, b)| len(sub(*a, *b))).fold(0f32, f32::max);
    assert!(most < 0.05, "{most}");
    // Points in the middle stay there.
    assert!(b.nets.0.last().unwrap().mid.iter().zip(&b.still).all(|(m, p)| !m || p[0] == 0.));
}

/// Head and body are one skin: no edge round the neck is one triangle's alone.
#[test]
fn head_and_body_are_one_skin() {
    for (kind, more, flesh) in [("human", "", ""), ("dwarf", "", ""), ("goblin", "", ""), ("giant", "", ""), ("elf", "", ""), ("child", "", ""), ("human", ", weight=1.6, age=50", ""), ("human", ", masc=.1", "f.fat(['chins', 'jowls', 'neck'], much=.8)\n")] {
        let f = made(&format!("f = Figure('SK_A')\nf.human('{kind}', tris=12000{more})\n{flesh}"));
        let (head, skin) = (mat(&f, "Head"), mat(&f, "Skin"));
        // Points that lie at the same place are one, whatever the pictures cut apart.
        let mut at: HashMap<[u32; 3], u32> = HashMap::new();
        let id: Vec<u32> = f.mesh.positions.iter().map(|p| { let n = at.len() as u32; *at.entry(p.map(|x| (x + 0.).to_bits())).or_insert(n) }).collect();
        let mut edges: HashMap<(u32, u32), (u32, V3)> = HashMap::new();
        for (t, m) in f.mesh.tris().zip(f.mesh.u32s("mat").unwrap()).filter(|x| *x.1 == head || *x.1 == skin) {
            let _ = m;
            for k in 0..3 {
                let (a, b) = (t[k], t[(k + 1) % 3]);
                let (i, j) = (id[a as usize], id[b as usize]);
                let e = edges.entry((i.min(j), i.max(j))).or_insert((0, mul(add(f.mesh.positions[a as usize], f.mesh.positions[b as usize]), 0.5)));
                e.0 += 1;
            }
        }
        let neck = f.joint("neck_01").map(|j| relay_art::rig::globals(&f.joints, &f.rest())[j].t[2]).unwrap();
        let chin = face(&HumanRecipe::of(kind).unwrap()).unwrap().chin[2];
        let mut open: Vec<V3> = edges.values().filter(|(n, p)| *n == 1 && p[2] > neck - 0.05 && p[2] < chin).map(|e| e.1).collect();
        open.sort_by(|a, b| a.partial_cmp(b).unwrap());
        assert!(open.is_empty(), "{kind}{more}: the neck has {} open edges, neck {neck}, chin {chin}: {:?}", open.len(), &open[..open.len().min(12)]);
    }
}

/// A closing lid goes round the ball, half way too, and the eye is shut at the end.
#[test]
fn lids_slide_over_the_eye() {
    let f = made("f = Figure('SK_A')\nf.human(tris=16000, face={'eye_size': .5})\nf.face('blink')\n");
    let mut r = HumanRecipe::of("human").unwrap();
    r.face[relay_art::rig::human::build::FACE.iter().position(|n| *n == "eye_size").unwrap()] = 0.5;
    let e = face(&r).unwrap();
    let head = mat(&f, "Head");
    let own: std::collections::BTreeSet<u32> = f.mesh.tris().zip(f.mesh.u32s("mat").unwrap()).filter(|x| *x.1 == head).flat_map(|x| x.0).collect();
    let off = |p: V3| len(sub([p[0].abs(), p[1], p[2]], e.eye)) / e.ball;
    // Its outer skin never lets the ball through, half way too.
    let lid = f.mesh.f32s(LAYERS[4]).expect("a head says how far each point is over its lids");
    for by in [0.25, 0.5, 0.75, 1.] {
        let at = f.posed(&f.rest(), &[by]);
        let (worst, v) = own.iter().filter(|v| (0.3..2.).contains(&(lid[**v as usize] % 10.))).map(|v| (off(at[*v as usize]), *v)).min_by(|a, b| a.0.total_cmp(&b.0)).unwrap();
        assert!(worst > 0.985, "at {by} the lid is {worst} balls from the eye's middle where it is {} over the lid", lid[v as usize]);
    }
    // The opening over the pupil, by the lids' own edges.
    let gap = |at: &[V3]| {
        let near: Vec<f32> = own.iter().filter(|v| (0.2..0.45).contains(&lid[**v as usize])).map(|v| at[*v as usize]).filter(|p| (p[0].abs() - e.eye[0]).abs() < 0.35 * e.ball).map(|p| p[2] - e.eye[2]).collect();
        let (up, low) = (near.iter().copied().filter(|z| *z > -0.3 * e.ball).fold(f32::MIN, f32::max), near.iter().copied().fold(f32::MAX, f32::min));
        up - low
    };
    let (open, shut) = (gap(&f.mesh.positions), gap(&f.posed(&f.rest(), &[1.])));
    assert!(open > 0.5 * e.ball && shut < 0.3 * open, "{open} open, {shut} shut");
}

/// Sliders do to a face what their names say.
#[test]
fn sliders_do_what_they_say() {
    let at = |n: &str, v: f64| { let mut r = HumanRecipe::of("human").unwrap(); r.face[relay_art::rig::human::build::FACE.iter().position(|x| *x == n).unwrap()] = v; let f = face(&r).unwrap(); let cm = f.cm; (f, cm) };
    let more = |n: &str, of: &dyn Fn(&relay_art::rig::human::head::Face) -> f32| { let ((a, cm), (b, _)) = (at(n, -1.), at(n, 1.)); (of(&b) - of(&a)) / cm };
    assert!(more("eye_size", &|f| f.ball) > 0.5);
    assert!(more("eye_wide", &|f| f.eye[0]) > 0.4);
    assert!(more("mouth_wide", &|f| f.mouth[0][0]) > 0.6);
    assert!(more("lips", &|f| (f.lips[0] + f.lips[1]) * f.cm) > 0.6);
    assert!(more("nose_long", &|f| -f.nose[1]) > 0.8);
    assert!(more("nose_wide", &|f| f.nose_wide * f.cm) > 0.3);
    assert!(more("eye_open", &|f| (f.open[0] + f.open[1]) * f.lid) > 0.3);
    assert!(more("ears", &|f| f.ear_size * f.cm) > 0.4);
    assert!(more("chin", &|f| -f.chin[1]) > 0.5);
}

/// A slider moves its own part and folds nothing: big eyes leave the brow where its bone is.
#[test]
fn a_slider_moves_its_own_part() {
    let b = bust::base();
    let of = |n: &'static str, v: f32| { let f = move |x: &str| if x == n { v } else { 0. }; bust::head(b, &bust::Like { face: &f, masc: 0.5, old: 0., young: 0., heavy: 0., lean: 0. }).on };
    let brow = b.point("Eg3");
    let out = |n: &'static str| of(n, -1.)[brow][1] - of(n, 1.)[brow][1];
    assert!(out("brow") > 0.5, "the brow stands out by {}", out("brow"));
    assert!(out("eye_size").abs() < 0.2, "big eyes push the brow out by {}", out("eye_size"));
    let net = b.nets.0.last().unwrap();
    let normal = |p: &[V3], f: &[u32]| (1..f.len() - 1).fold([0f32; 3], |s, k| add(s, cross(sub(p[f[k] as usize], p[f[0] as usize]), sub(p[f[k + 1] as usize], p[f[0] as usize]))));
    let fine = |on: &[V3]| b.nets.smooth(&b.nets.through(on, 12));
    let usual = fine(&of("", 0.));
    for n in ["eye_size", "eye_open", "eye_wide", "eye_tilt", "eye_deep", "brow", "forehead", "face_wide", "profile", "nose_bridge", "cheekbones", "skull_long", "crown", "temples", "brow_high", "jaw_angle", "chin_wide", "chin_long", "nose_root", "nose_ridge", "nose_ball", "nostrils", "lip_upper", "mouth_curve", "philtrum"] {
        for v in [-1., 1.] {
            let p = fine(&of(n, v));
            // Outside the lids' own edges, which turn in behind the ball.
            let turned = net.faces.iter().filter(|f| b.over[f[0] as usize][1] > 1.2 && dot(normal(&usual, f), normal(&p, f)) < 0.).count();
            assert!(turned == 0, "{n} {v} turns {turned} faces inside out");
        }
    }
}

/// Ten seeds are ten skulls, not one in other paint: their widths and profiles lie as far apart as people's do.
#[test]
fn ten_seeds_are_ten_skulls() {
    let b = bust::base();
    let all: Vec<[f32; 5]> = (1..=10).map(|seed| {
        let mut h = HumanRecipe::of("human").unwrap();
        relay_art::rig::human::words::someone(&mut h, seed);
        let on = bust::head(b, &bust::Like { face: &|n| h.face(n), masc: 0.5, old: 0., young: 0., heavy: 0., lean: 0. }).on;
        let p = |n: &str| on[b.names.iter().position(|x| x == n).unwrap_or_else(|| panic!("no point {n}"))];
        // Half the width at the cheekbones and at the jaw's corner, nose, chin and the eyes' distance.
        [p("Ei9")[0], p("Jc8")[0], -p("N7m")[1], -p("Jb3")[1], p("Ed8")[0]]
    }).collect();
    for k in 0..5 {
        let (lo, hi) = all.iter().fold((f32::MAX, f32::MIN), |(l, h), x| (l.min(x[k]), h.max(x[k])));
        let apart = (hi - lo) / ((hi + lo) / 2.);
        assert!((0.04..0.35).contains(&apart), "reading {k} is {apart} apart: {lo} to {hi}");
    }
}

/// The plainest lines anybody writes make people told apart in grey clay: no two heads are the same but for a millimetre.
#[test]
fn twelve_plain_lines_are_twelve_people() {
    let lines = [
        (1.78, 0.95, 70., 0.3, "gaunt", 0), (1.86, 1., 44., 0.8, "broad", 0), (1.62, 0.05, 22., 0.5, "delicate", 0), (1.70, 0.1, 34., 0.5, "african", 0),
        (1.72, 0.9, 30., 0.5, "east asian", 0), (1.60, 0.1, 56., 0.95, "", 0), (1.74, 0.8, 17., 0.4, "", 0), (1.70, 0.9, 50., 0.5, "south asian", 0),
        (1.68, 0.1, 30., 0.5, "", 7), (1.80, 0.9, 36., 0.5, "", 12), (1.88, 1., 28., 0.75, "polynesian", 0), (1.66, 0.1, 41., 0.5, "middle eastern, hooked nose", 0),
    ];
    let heads: Vec<Vec<V3>> = lines.iter().map(|(height, masc, age, weight, words, seed)| {
        let mut h = HumanRecipe::of("human").unwrap();
        (h.height, h.masc, h.age, h.weight) = (*height, *masc, *age, *weight);
        if *seed > 0 { relay_art::rig::human::words::someone(&mut h, *seed) }
        relay_art::rig::human::words::say(&mut h, words).unwrap();
        relay_art::rig::human::cast::blocked(&h).on
    }).collect();
    let b = scan::base_of(&HumanRecipe::of("human").unwrap());
    // The face and the skull; the neck is the body's.
    let on: Vec<usize> = (0..b.on.len()).filter(|i| b.on[*i][2] > -12. && !matches!(b.of[*i], bust::Of::Bag(..) | bust::Of::Neck(_))).collect();
    for (i, x) in heads.iter().enumerate() {
        for (j, y) in heads[..i].iter().enumerate() {
            let far = (on.iter().map(|k| { let d = sub(x[*k], y[*k]); dot(d, d) }).sum::<f32>() / on.len() as f32).sqrt();
            assert!(far > 0.22, "{:?} and {:?} are {far} cm apart", lines[i], lines[j]);
        }
    }
}

/// Whoever it is, the skin between nose and upper lip is as high as people's: a long face has its length in the chin, a short nose
/// takes the mouth up with it.
#[test]
fn a_lip_is_never_an_apes() {
    let b = bust::base();
    for seed in 1..=60 {
        let mut h = HumanRecipe::of("human").unwrap();
        relay_art::rig::human::words::someone(&mut h, seed);
        for (masc, mm) in [(1., 10.), (0., 9.45)] {
            let on = bust::head(b, &bust::Like { face: &|n| h.face(n), masc, old: 0., young: 0., heavy: 0., lean: 0. }).on;
            let high = (on[b.point("Q0")][2] - on[b.point("Ld0")][2]) * mm;
            assert!((10.0..19.0).contains(&high), "seed {seed}, masc {masc}: {high} mm");
        }
    }
}

/// The skin runs on from head to body: beside their seam no triangle is folded over the next or drawn out to a splinter.
#[test]
fn a_neck_has_no_fold_at_its_seam() {
    for (who, tris) in [("masc=1, muscle=.6", 60000), ("masc=0", 60000), ("masc=1", 12000)] {
        let f = made(&format!("f = Figure('SK_A')\nf.human({who}, tris={tris}, brows=False)"));
        let (head, skin) = (mat(&f, "Head"), mat(&f, "Skin"));
        let p = &f.mesh.positions;
        let key = |v: u32| p[v as usize].map(|x| (x + 0.).to_bits());
        let all: Vec<([u32; 3], u32)> = f.mesh.tris().zip(f.mesh.u32s("mat").unwrap()).map(|(t, m)| (t, *m)).filter(|x| x.1 == head || x.1 == skin).collect();
        let of = |m: u32| all.iter().filter(|x| x.1 == m).flat_map(|x| x.0.map(key)).collect::<std::collections::HashSet<_>>();
        let (of_head, of_skin) = (of(head), of(skin));
        let rim: Vec<V3> = of_head.intersection(&of_skin).map(|k| k.map(f32::from_bits)).collect();
        assert!(rim.len() > 20, "{who}: {} points on the seam", rim.len());
        // None of the head's own edges along it is long beside the rest.
        let on = |v: u32| of_head.contains(&key(v)) && of_skin.contains(&key(v));
        let mut along: Vec<f32> = all.iter().filter(|x| x.1 == head).flat_map(|x| (0..3).map(move |k| (x.0[k], x.0[(k + 1) % 3]))).filter(|e| on(e.0) && on(e.1)).map(|e| len(sub(p[e.0 as usize], p[e.1 as usize]))).collect();
        along.sort_by(f32::total_cmp);
        assert!(along[along.len() - 1] < 3.2 * along[along.len() / 2], "{who}, {tris}: an edge of {} on the seam, where they are {}", along[along.len() - 1], along[along.len() / 2]);
        let near = |v: u32| rim.iter().any(|r| len(sub(*r, p[v as usize])) < 0.012);
        let mut sides: HashMap<[[u32; 3]; 2], Vec<V3>> = HashMap::new();
        for (t, _) in all.iter().filter(|x| x.0.iter().any(|v| near(*v))) {
            let q = t.map(|v| p[v as usize]);
            let n = cross(sub(q[1], q[0]), sub(q[2], q[0]));
            let long = (0..3).map(|k| len(sub(q[(k + 1) % 3], q[k]))).fold(0f32, f32::max);
            assert!(long * long < 40. * len(n), "{who}, {tris}: a splinter at {:?}", q[0]);
            for k in 0..3 { let mut e = [key(t[k]), key(t[(k + 1) % 3])]; e.sort_unstable(); sides.entry(e).or_default().push(mul(n, 1. / len(n))) }
        }
        let folded = sides.values().filter(|n| n.len() == 2 && dot(n[0], n[1]) < 0.3).count();
        assert!(folded == 0, "{who}, {tris}: {folded} edges beside the seam are folded");
    }
}

/// The lips lie round the teeth's arch, and a woman's cheek has no hollow unless she is lean.
#[test]
fn lips_are_an_arch_and_her_cheek_is_full() {
    let b = bust::base();
    let of = |masc: f32, lean: f32| bust::head(b, &bust::Like { face: &|_| 0., masc, old: 0., young: 0., heavy: 0., lean }).on;
    for masc in [0., 1.] {
        let on = of(masc, 0.);
        let back = on[b.point("Lc5")][1] - on[b.point("Lc0")][1];
        assert!((0.7..1.2).contains(&back), "the corners of the mouth lie {back} cm behind its middle");
    }
    let cheek = |on: &[V3]| on[b.point("Ei11")][0] - on[b.point("Ei11")][1];
    let (she, he, thin) = (cheek(&of(0., 0.)), cheek(&of(1., 0.)), cheek(&of(0., 1.)));
    assert!(she > he + 0.5 && she > thin + 0.5, "her cheek {she}, his {he}, lean {thin}");
}

/// What tells a man's head from a woman's is measured, in mm on people 1.75 m and 1.65 m tall, against what is published for grown people.
#[test]
fn a_man_and_a_woman_are_measured_apart() {
    let b = bust::base();
    let of = |masc: f32| bust::head(b, &bust::Like { face: &|_| 0., masc, old: 0., young: 0., heavy: 0., lean: 0. }).on;
    let (he, she) = (of(1.), of(0.));
    let at = |on: &[V3], n: &str| on[b.point(n)];
    type Read<'a> = &'a dyn Fn(&[V3]) -> f32;
    let tall = |on: &[V3], a: &str, z: &str| at(on, a)[2] - at(on, z)[2];
    let far = |on: &[V3], i: usize| ["H", "T"].map(|r| at(on, &format!("{r}{i}"))[2]);
    let list: [(&str, Read, f32, f32, f32); 6] = [
        ("mouth, wide", &|on| 2. * at(on, "Lc5")[0], 54., 50., 2.),
        ("jaw, wide at its corner", &|on| 2. * at(on, "Jb8")[0], 114., 101., 3.),
        ("red of both lips", &|on| tall(on, "Ld1", "Ld10"), 17.5, 18.5, 2.),
        ("eye, open", &|on| tall(on, "Eb4", "Eb12"), 10., 11., 0.6),
        ("ear, high", &|on| (0..16).flat_map(|i| far(on, i)).fold(f32::MIN, f32::max) - (0..16).flat_map(|i| far(on, i)).fold(f32::MAX, f32::min), 63., 59., 2.),
        ("nose, foot under the eye", &|on| -at(on, "Q0")[2], 49., 46., 3.),
    ];
    for (what, read, his, hers, by) in list {
        let (m, f) = (10. * read(&he), 9.45 * read(&she));
        assert!((m - his).abs() < by && (f - hers).abs() < by, "{what}: his {m:.1} for {his}, hers {f:.1} for {hers}");
    }
}

/// From a metre off an ear shows its rolled rim, the groove, the fold that forks round a hollow, the bowl, the flap and the notch under it.
#[test]
fn an_ear_has_its_parts() {
    let b = bust::base();
    // How far out from the ear's own plane.
    let out = |n: &str| { let p = b.on[b.point(n)]; p[0] - 7.05 - 0.38 * (p[1] + 1.) };
    for (what, high, low, by) in [("the rim over the groove", "T6", "U6", 0.4), ("the fold over the groove", "W6", "U6", 0.3), ("the fold over the bowl", "W6", "X6", 0.8), ("the fork's upper leg over the hollow", "U3", "U2", 0.15),
        ("its lower leg over the hollow", "W2", "U2", 0.2), ("the flap over the canal", "U14", "X14", 1.), ("what faces the flap over the notch", "W10", "W12", 0.35), ("the rim's root over the bowl", "X0", "X2", 0.3)] {
        let is = out(high) - out(low);
        assert!(is > by, "{what} by {is} cm");
    }
}

/// Lips, brows and lids are painted where they are on whoever's face it is.
#[test]
fn a_face_is_painted_where_its_parts_are() {
    // Enough triangles that some have their middle in a brow, which is three millimetres of the usual head here.
    let f = made("f = Figure('SK_A')\nf.human(tris=16000, masc=.9, age=30, face={'mouth_wide': .8, 'eye_wide': .6})\nf.texture(tex.body(f, skin='#d8a88a', lips='#a01020', brows='#100804', stubble=0, scalp=0), size=1024)\n");
    let uv = f.mesh.v2s("uv").unwrap();
    let (side, png) = pixels(f.maps.as_ref().unwrap().get(Kind::Color).unwrap()).unwrap();
    let marks = LAYERS.map(|n| f.mesh.f32s(n).unwrap());
    // The mean colour of the triangles whose middle is somewhere on the usual head.
    let mean = |is: &dyn Fn([f32; 6]) -> bool| -> [f32; 3] {
        let (mut sum, mut n) = ([0f32; 3], 0f32);
        for (t, v) in f.mesh.tris().enumerate() {
            if !is(marks.map(|m| v.iter().map(|v| m[*v as usize]).sum::<f32>() / 3.)) { continue }
            let q = [0, 1].map(|k| (0..3).map(|c| uv[t * 3 + c][k]).sum::<f32>() / 3.);
            let i = (((1. - q[1]) * side as f32) as usize).min(side - 1) * side + ((q[0] * side as f32) as usize).min(side - 1);
            (0..3).for_each(|k| sum[k] += png[i][k] as f32 / 255.);
            n += 1.;
        }
        assert!(n > 3., "{n}");
        sum.map(|x| x / n)
    };
    let lip = mean(&|q| q[3] > 0.2 && q[3] < 0.75);
    let cheek = mean(&|q| (q[0].abs() - 4.5).abs() < 1.2 && (q[2] + 4.5).abs() < 1.2 && q[1] < -5.);
    let brow = mean(&|q| (q[0].abs() - 3.).abs() < 0.9 && (q[2] - 1.95).abs() < 0.16 && q[1] < -7.);
    assert!(lip[0] - lip[1] > cheek[0] - cheek[1] + 0.1, "lips {lip:?}, cheek {cheek:?}");
    // The skin is shaded under a brow, and its hairs are strands of their own, rooted there.
    assert!(brow[0] < cheek[0] * 0.97, "brow {brow:?}, cheek {cheek:?}");
    assert!(f.grooms.iter().any(|g| g.kind == "brows" && g.roots.len() > 100), "it has brows");
}

/// The same recipe is the same head, to the last bit.
#[test]
fn a_head_is_the_same_each_time() {
    let text = "f = Figure('SK_A')\nf.human(tris=9000, age=61, face={'lips': .4})\nf.face('smile')\nf.texture(tex.body(f, stubble=.5), size=512)\n";
    let (a, b) = (made(text), made(text));
    assert_eq!(a.mesh.positions, b.mesh.positions);
    assert_eq!(a.morphs[0].moves, b.morphs[0].moves);
    let of = |f: &Figure| f.maps.as_ref().unwrap().get(Kind::Color).map(|m| pixels(m).unwrap());
    assert!(of(&a) == of(&b));
}

/// What a recipe melts into a head stands on it, lies on its skin all round, and moves with it.
#[test]
fn horns_stand_on_a_head() {
    let of = |more: &str| made(&format!("f = Figure('SK_A')\nf.human(tris=12000)\n{more}f.face('brow_up')\n"));
    let bare = of("");
    let horned = of("f.cap('head+.055,-.055,.17', 'head+.09,-.07,.27', .014, .003, melt=.012, both=True)\n");
    let top = |f: &Figure| f.mesh.bounds().unwrap().1[2];
    assert!(top(&horned) > top(&bare) + 0.03, "{} {}", top(&horned), top(&bare));
    // No more than it has to be, and nothing on the rest of it.
    let more = horned.mesh.faces() as i64 - bare.mesh.faces() as i64;
    assert!((20..4000).contains(&more), "{more}");
    let r = HumanRecipe::of("human").unwrap();
    let f = face(&r).unwrap();
    let brow = |f2: &Figure| f2.mesh.positions.iter().filter(|p| len(sub(**p, f.p(0., -9., -9.))) < 3. * f.cm).count();
    assert_eq!(brow(&bare), brow(&horned));
    // Taken out of it, there is a hollow.
    let hollow = of("f.egg('head+0,-.10,.20', .018, melt=.004, hollow=True)\n");
    let front = |f2: &Figure| f2.mesh.positions.iter().filter(|p| p[0].abs() < 0.006 && (p[2] - f.p(0., 0., 7.4)[2]).abs() < 0.02).map(|p| p[1]).fold(f32::MAX, f32::min);
    assert!(front(&hollow) >= front(&bare) - 1e-3);
}

/// Words and numbers of a recipe make somebody else of a body, and a wrong word is told.
#[test]
fn a_face_by_words_and_by_number() {
    let shape = |more: &str| made(&format!("f = Figure('SK_A')\nf.human(tris=8000{more})\n"));
    let far = |a: &Figure, b: &Figure| { let (p, q) = (a.mesh.bounds().unwrap(), b.mesh.bounds().unwrap()); len(sub(p.0, q.0)) + len(sub(p.1, q.1)) + (a.mesh.positions.len() as f32 - b.mesh.positions.len() as f32).abs() * 1e-3 };
    let plain = shape("");
    assert!(far(&plain, &shape(", face='old, gaunt, broken nose'")) > 1e-3 && far(&shape(", seed=1"), &shape(", seed=2")) > 1e-3);
    // Numbers have the last say.
    let e = Engine::default();
    let one = |t: &str| serde_json::to_value(e.recipe("t.star", &format!("f = Figure('SK_A')\nf.human({t})\n")).unwrap().figures[0].human.as_ref().unwrap()).unwrap();
    let at = |n: &str| relay_art::rig::human::build::FACE.iter().position(|x| *x == n).unwrap();
    let h = one("face={'words': 'old, big nose', 'nose_long': -.5}, age=50");
    assert_eq!((h["age"].as_f64(), h["face"][at("nose_long")].as_f64()), (Some(50.), Some(-0.5)));
    assert!(h["face"][at("nose_wide")].as_f64().unwrap() > 0.4);
    let wrong = |t: &str| e.recipe("t.star", &format!("f = Figure('SK_A')\nf.human({t})\n")).unwrap_err().to_string();
    let said = wrong("face='gaunnt'");
    assert!(said.contains("did you mean \"gaunt\"") && said.contains("t.star:2"), "{said}");
    assert!(wrong("face=3").contains("a few words"));
}

/// A lash stands on its own lid, as a hair and in the strips of a game, in a large figure and in a small one.
#[test]
fn lashes_stay_at_their_own_eye() {
    for (kind, tris) in [("human", 40000), ("human", 6000), ("dwarf", 12000), ("child", 9000)] {
        let f = made(&format!("f = Figure('SK_A')\nf.human('{kind}', tris={tris}, masc=1)\nf.done()\n"));
        let g = f.grooms.iter().find(|g| g.kind == "lashes").expect("it has lashes");
        let s = g.strands(&g.posed(None, g.points()), 1);
        assert!(s.which.len() > 300, "{kind} {tris}: {}", s.which.len());
        let out = s.at.chunks_exact(s.n).map(|p| p.iter().map(|q| len(sub(*q, p[0]))).fold(0f32, f32::max) / g.cm).fold(0f32, f32::max);
        assert!(out < 1.6, "{kind} {tris}: a lash goes {out} cm from where it grows");
        assert!(s.at.chunks_exact(s.n).all(|p| p.iter().all(|q| (q[0] > 0.) == (p[0][0] > 0.))), "{kind} {tris}: a lash goes over to the other eye");
        // Its strips and those of its brows.
        let hair = f.mats.iter().position(|m| m.starts_with("M_") && m.ends_with("_Hair")).expect("strips") as u32;
        let of = f.mesh.u32s("mat").unwrap();
        let strips: Vec<[V3; 3]> = f.mesh.tris().enumerate().filter(|(t, _)| of[*t] == hair).map(|(_, v)| v.map(|v| f.mesh.positions[v as usize])).collect();
        assert!(strips.len() > 100, "{kind} {tris}: {}", strips.len());
        let long = strips.iter().map(|t| (0..3).map(|k| len(sub(t[k], t[(k + 1) % 3]))).fold(0f32, f32::max) / g.cm).fold(0f32, f32::max);
        assert!(long < 2., "{kind} {tris}: a strip of brow or lash is {long} cm long");
        assert!(strips.iter().all(|t| t.iter().all(|p| p[0] > 0.) || t.iter().all(|p| p[0] < 0.)), "{kind} {tris}: a strip goes over the nose");
        // A brow is a band, not spots over the forehead.
        let b = f.grooms.iter().find(|g| g.kind == "brows").expect("it has brows");
        let (lo, hi) = b.roots.iter().fold((f32::MAX, f32::MIN), |(l, h), r| (l.min(r.at[2]), h.max(r.at[2])));
        eprintln!("{kind} {tris}: brow {:.2} cm high, longest strip {long:.2}", (hi - lo) / b.cm);
        assert!(hi - lo < 4. * b.cm, "{kind} {tris}: its brows are strewn over {} cm", (hi - lo) / b.cm);
    }
}

/// A scanned head is whole: open round the neck and behind the lids alone, its lines run where they are named, its lips meet.
#[test]
fn a_scanned_head_is_whole() {
    let b = &scan::scan().base;
    assert!(b.on.len() > 5000 && b.on.len() == b.of.len() && b.still.len() == b.over.len());
    assert!(b.nets.0.last().unwrap().mid.iter().zip(&b.still).all(|(m, p)| !m || p[0] == 0.));
    let c = b.chains.as_ref().unwrap();
    for l in c.lid.iter().chain(&c.edge).chain(&c.line).chain(&c.red) {
        assert!((12..40).contains(&l.len()), "a line of {} points", l.len());
        let far = l.windows(2).map(|w| len(sub(b.on[w[0] as usize], b.on[w[1] as usize]))).fold(0f32, f32::max);
        assert!(far < 0.6, "a step of {far} cm in a line");
    }
    for (up, low) in [(&c.lid[0], &c.lid[1]), (&c.red[0], &c.red[1])] {
        let mid = |l: &Vec<u32>| b.on[l[l.len() / 2] as usize][2];
        assert!(mid(up) > mid(low) + 0.5, "{} over {}", mid(up), mid(low));
    }
    for seed in 0..20 {
        let mut h = HumanRecipe::of("human").unwrap();
        if seed > 0 { relay_art::rig::human::words::someone(&mut h, seed) }
        let on = relay_art::rig::human::cast::blocked(&h).on;
        let line = |l: &[u32]| l[..12].iter().map(|v| [on[*v as usize][0], on[*v as usize][2]]).collect::<Vec<_>>();
        let low = line(&c.line[1]);
        let gap = line(&c.line[0]).iter().map(|q| q[1] - relay_art::rig::human::cast::read(&low, q[0])).fold(f32::MIN, f32::max);
        assert!(gap < 0.09, "seed {seed}: its lips are {gap} cm apart");
    }
}

/// What tells men's heads from women's among those scanned, in cm of the template: his jaw and nose are larger, her lips fuller for her mouth.
#[test]
fn a_scanned_man_and_woman_are_told_apart() {
    let of = |masc: f64| { let mut h = HumanRecipe::of("human").unwrap(); h.masc = masc; let f = face(&h).unwrap(); (f.lips[0] + f.lips[1], f.nose_wide, relay_art::rig::human::cast::blocked(&h)) };
    let ((his, nose, he), (hers, small, she)) = (of(1.), of(0.));
    assert!(his < hers && nose > small, "lips {his} and {hers}, nose {nose} and {small}");
    let b = scan::base_of(&HumanRecipe::of("human").unwrap());
    let wide = |on: &[V3]| b.on.iter().zip(on).filter(|(p, _)| (-10.5..-8.5).contains(&p[2]) && p[1] < 0.).map(|x| x.1[0]).fold(0f32, f32::max);
    assert!(wide(&he.on) > wide(&she.on) + 0.25, "jaws {} and {}", wide(&he.on), wide(&she.on));
}

/// What `assets/scan/make.py` lays the scanned head by: the usual head of the cage, and how far each slider moves it.
/// `CAGE_OUT=<file> cargo test --test heads -- --ignored the_cage_for_make_py`
#[test]
#[ignore]
fn the_cage_for_make_py() {
    use std::io::Write;
    let b = bust::base();
    let mut out = std::io::BufWriter::new(std::fs::File::create(std::env::var("CAGE_OUT").unwrap()).unwrap());
    for (n, p) in b.names.iter().zip(&b.on) { writeln!(out, "v {n} {} {} {}", p[0], p[1], p[2]).unwrap() }
    for (p, o) in b.still.iter().zip(&b.over) { writeln!(out, "s {} {} {} {} {} {}", p[0], p[1], p[2], o[0], o[1], o[2]).unwrap() }
    let bag = |f: u32| b.nets.0[0].faces[f as usize].iter().any(|v| matches!(b.of[*v as usize], bust::Of::Bag(..)));
    for (t, f) in b.nets.tris(&b.still, &|_| 2) { if !bag(f) { writeln!(out, "t {} {} {}", t[0], t[1], t[2]).unwrap() } }
    for m in [0f32, 1.] { for i in 0..=8 { let p = relay_art::rig::human::growth::brow_at(i as f32 / 8., m); writeln!(out, "b {m} {} {} {}", p[0], p[1], p[2]).unwrap() } }
    // Only what a triangle of the second net has.
    let n = b.nets.0[2].points();
    let of = |face: &dyn Fn(&str) -> f32, [masc, old, young, heavy, lean]: [f32; 5]| b.nets.smooth(&b.nets.through(&bust::head(b, &bust::Like { face, masc, old, young, heavy, lean }).on, 6));
    let mut put = |name: &str, x: Vec<V3>, y: Vec<V3>, by: f32| {
        write!(out, "d {name}").unwrap();
        for (p, q) in x.iter().zip(&y).take(n) { let d = mul(sub(*p, *q), by); write!(out, " {:.4} {:.4} {:.4}", d[0], d[1], d[2]).unwrap() }
        writeln!(out).unwrap();
    };
    for n in relay_art::rig::human::build::FACE { let to = |v: f32| of(&move |x: &str| if x == n { v } else { 0. }, [0.5, 0., 0., 0., 0.]); put(n, to(1.), to(-1.), 0.5) }
    put("masc", of(&|_| 0., [1., 0., 0., 0., 0.]), of(&|_| 0., [0., 0., 0., 0., 0.]), 0.5);
    let usual = || of(&|_| 0., [0.5, 0., 0., 0., 0.]);
    for (n, l) in [("old", [0.5, 1., 0., 0., 0.]), ("young", [0.5, 0., 1., 0., 0.]), ("heavy", [0.5, 0., 0., 1., 0.]), ("lean", [0.5, 0., 0., 0., 1.])] { put(n, of(&|_| 0., l), usual(), 1.) }
}

//! Guns for one hand: the pistol, the revolver, the flintlock.

use super::gun::Gun;
use super::gun_bench::*;
use super::gun_fit::Mounts;
use super::gun_parts::Barrel;
use crate::recipe::Shape;

/// A slide on a frame, a magazine in the grip. The barrel's line is z = 0, the slide's back x = 0.
pub fn pistol(g: &Gun, b: &mut Bench) -> Mounts {
    // Where it takes another barrel its slide is as long as one.
    let l = if b.apart { 170. } else { 64. + 122. * g.length };
    let hand = g.grip != "polymer";
    // A frame of steel with scales, or all of one moulding.
    let frame = if hand { "Steel" } else { "Polymer" };
    b.joint("slide", "gun", [92., 0., 4.]);
    // ---- the slide
    let side = [[-12.8, -10.6, 0.7], [12.8, -10.6, 0.7], [12.8, 5.2, 1.5], [9.9, 11.6, 2.], [7.4, 13.6, 1.5], [-7.4, 13.6, 1.5], [-9.9, 11.6, 2.], [-12.8, 5.2, 1.5]];
    let whole = b.drawn(&side, &[], [0., l], 0.9);
    let mut tools = vec![
        // Its nose drawn in short from both sides and from above.
        b.flat(&[[l - 7., 13.4, 0.], [l + 2., 13.4, 0.], [l + 2., 7.4, 0.]], &[], [-20., 20.], 0.),
        b.flat(&[[l - 7., -13.4, 0.], [l + 2., -7.4, 0.], [l + 2., -13.4, 0.]], &[], [-20., 20.], 0.),
        b.mill(&[[l - 13., 14.4, 0.], [l + 2., 14.4, 0.], [l + 2., 7.5, 0.]], &[], [-20., 20.], 0.),
        // The port on the right, open above.
        b.mill(&[[92., 1.6, 2.2], [128., 1.6, 2.2], [128., 20., 0.], [92., 20., 0.]], &[], [-20., 4.2], 0.),
        // Where the hammer lies.
        b.block([-2., -4.6, -12.], [8., 4.6, 7.], 0.),
        // Room for the barrel and what is under it.
        b.turned(&[[0., l - 4.], [8.6, l - 4.], [8.6, l + 2.], [0., l + 2.]], [0.; 3], To::Ahead),
    ];
    for s in [1., -1.] {
        // A long relief along its foot, stepped up at the front.
        tools.push(b.mill(&[[50., -7.2, 0.8], [l - 40., -7.2, 0.8], [l - 32., -3.6, 0.8], [l + 2., -3.6, 0.], [l + 2., -12., 0.], [50., -12., 0.]], &[], [if s > 0. { 12.0 } else { -14.5 }, if s > 0. { 14.5 } else { -12.0 }], 0.));
    }
    tools.extend(b.ridges([8., 42.], [-8.2, 9.8], 12.8, 4.2, 4.6, 0.9));
    tools.extend(b.ridges([l - 58., l - 40.], [-6., 9.8], 12.8, 4.2, 4.6, 0.8));
    b.rubbed("slide", "Steel", 0.35, cut(whole, tools));
    // Over another's barrel one looks from higher up.
    if b.apart { if !g.has("reddot") { b.sights("slide", [9., 13.4, 15.], [l - 19., 13.2, 15.], 20., true) } } else { b.sights("slide", [9., 13.4, 5.4], [l - 19., 13.2, 5.0], 20., true) }
    // The extractor beside the port, let in.
    let e = b.mill(&[[66., 2.6, 0.8], [91., 2.6, 0.4], [91., 6.4, 0.4], [66., 6.4, 0.8]], &[], [-13.1, -11.], 0.4);
    b.rubbed("slide", "Bright", 0.4, e);
    // ---- the barrel, which shows in the port and at the nose
    b.of = if b.apart { "" } else { "body" };
    b.joint("barrel", "gun", [100., 0., 0.]);
    // The slide's own lines, a hair under them all round.
    let hood = b.drawn(&[[-11.6, -6., 0.5], [9., -6., 0.5], [9., 12.7, 0.8], [-7.0, 12.7, 1.2], [-9.2, 10.9, 1.8], [-11.6, 4.8, 1.4]], &[], [92.6, 127.4], 0.7);
    b.rubbed("barrel", "Bright", 0.6, hood);
    let look = if g.has("silencer") { "plain" } else { g.barrel.as_str() };
    b.barrel("barrel", &Barrel { from: 120., to: l + if look == "plain" { 2.6 } else { 17. }, r: 7.4, bore: 4.6, y: 0., z: 0. }, if look == "heavy" { "plain" } else { look });
    if look == "heavy" {
        // A weight on its end that carries the slide's lines on.
        let w = b.drawn(&[[-10.2, -10., 1.5], [10.2, -10., 1.5], [10.2, 4., 2.], [7., 9., 2.], [-7., 9., 2.], [-10.2, 4., 2.]], &[], [l + 0.6, l + 26.], 1.2);
        let cuts: Vec<_> = (0..3).map(|i| b.mill(&rect(l + 6. + i as f64 * 6., 1., l + 9.4 + i as f64 * 6., 12., 0.), &[], [-20., 20.], 0.)).chain([b.turned(&[[0., l - 2.], [6., l - 2.], [6., l + 30.], [0., l + 30.]], [0.; 3], To::Ahead)]).collect();
        b.add("barrel", "Barrel", cut(w, cuts));
    }
    b.of = "body";
    if b.apart {
        for (mat, shape) in [("Bright", b.drawn(&[[-11.6, -6., 0.5], [9., -6., 0.5], [9., 12.7, 0.8], [-7.0, 12.7, 1.2], [-9.2, 10.9, 1.8], [-11.6, 4.8, 1.4]], &[], [92.6, 127.4], 0.7)), ("Barrel", b.rod([124., 0., 0.], To::Ahead, 7.4, 52., 0.4))] { b.rubbed("gun", mat, 0.6, shape) }
    }
    // ---- the frame
    let rings = b.grip_rings([34., -15.], 17.5, 101., [25.5, 14.2], 2.8);
    let grip = b.loft(&rings, [0., 0.]);
    let flat = [[-10., -10.9, 1.8], [184., -10.9, 1.], [184., -20., 3.], [178., -27., 4.], [66., -28., 4.], [60., -33., 6.], [14., -33., 6.], [4., -30., 8.], [-6., -23.6, 9.], [-13.6, -18.4, 2.6], [-13., -15., 1.6]];
    let top = b.mill(&if b.apart { flat.to_vec() } else { vec![[-10., -10.9, 1.8], [l - 3., -10.9, 1.], [l - 3., -21., 3.], [l - 9., -26., 3.], [106., -26., 4.], [98., -29., 4.], [66., -29., 4.], [53., -34., 6.], [10., -46., 3.], [4., -33., 14.], [-6., -23.6, 9.], [-13.6, -18.4, 2.6], [-13., -15., 1.6]] }, &[], [-11.6, 11.6], 1.6);
    let mut tools: Vec<_> = Vec::new();
    // A rail for a light under the nose, short: a groove each side and slots across.
    if !b.apart { for s in [-1., 1.] { tools.push(b.mill(&[[126., -21.6, 0.6], [l + 2., -21.6, 0.], [l + 2., -18.4, 0.], [126., -18.4, 0.6]], &[], if s > 0. { [9., 14.] } else { [-14., -9.] }, 0.)) } }
    for i in 0..if b.apart { 0 } else { ((l - 136.) / 11.).floor().max(1.) as usize } { let x = 133. + i as f64 * 11.; tools.push(b.block([x, -20., -30.], [x + 5.2, 20., -23.2], 0.)) }
    for s in [-1., 1.] {
        let y = |d: f64| if s > 0. { [11.6 - d, 30.] } else { [-30., -11.6 + d] };
        // A hollow over the finger's place, where it rests along the frame, with a few lines to feel; seams of the moulding.
        tools.push(b.mill(&[[78., -20.4, 2.], [107., -20.4, 2.], [105., -25., 2.], [85., -26.2, 3.]], &[], y(0.8), 0.));
        for i in 0..4 { let x = 89. + i as f64 * 3.6; tools.push(b.mill(&[[x, -21.2, 0.], [x + 1.4, -21.2, 0.], [x + 0.6, -24.4, 0.], [x - 0.8, -24.4, 0.]], &[], y(1.5), 0.)) }
    }
    // Its back is a piece of its own, let in, for a hand of another size.
    let strap = keep(b.loft(&rings.iter().map(|r| r.out(0.3)).collect::<Vec<_>>(), [0., 0.]), b.mill(&[[-11., -38., 0.], [7.6, -44., 6.], [0., -66., 40.], [-9.6, -107., 0.], [-53., -107., 0.], [-53., -38., 0.]], &[], [-40., 40.], 0.));
    // Ribs across it, that do not slip.
    let ribs = (0..11).map(|i| { let (s, c) = 17.5f64.to_radians().sin_cos(); let d = 38. + i as f64 * 4.4; let x = 34. - s * d - 25.5; swung(b.block([x - 9., -9.5, -15. - c * d - 0.8], [x + 0.75, 9.5, -15. - c * d + 0.8], 0.), [x, 0., -15. - c * d], 1, 17.5) }).collect();
    b.of = "";
    b.rubbed("gun", if hand { "Steel" } else { "Polymer" }, 0.7, cut(strap, ribs));
    // A lip round the well that leads a magazine in.
    if !hand {
        let lip = |k: f64, o: f64| Ring { at: { let (s, c) = 17.5f64.to_radians().sin_cos(); let f = rings[rings.len() - 1]; [f.at[0] + s * k, 0., f.at[2] + c * k] }, ..rings[rings.len() - 1].out(o) };
        let hole = |k: f64| Ring { long: 20.4, wide: 11.6, square: 5., lean: -17.5, ..lip(k, 0.) };
        let round = cut(b.loft(&[lip(-0.6, 0.7), lip(3.4, 0.9), lip(6.2, 0.1)], [0.6, 0.]), vec![b.loft(&[hole(-4.), hole(9.)], [0., 0.])]);
        b.rubbed("gun", "Polymer", 0.6, round);
    }
    // A well for the magazine, and the way it goes up.
    let foot = rings[rings.len() - 1];
    let well = |k: f64, o: f64| Ring { at: { let (s, c) = 17.5f64.to_radians().sin_cos(); [foot.at[0] + s * k, 0., foot.at[2] + c * k] }, long: 18.4 + o, wide: 9.6 + o, square: 5., lean: -17.5, egg: 0. };
    if !b.apart { tools.push(b.loft(&[well(-2., 2.2), well(0.6, 1.6), well(2.6, 0.), well(34., 0.)], [0., 0.])) }
    b.of = "body";
    let body = cut(if b.apart { top } else { join(top, vec![grip]) }, tools);
    b.rubbed("gun", frame, 0.45, body);
    b.of = "";
    let floor = b.loft(&[well(33.4, 0.2), well(34.2, 0.2)], [0., 0.]);
    b.add("gun", "Dark", floor);
    b.guard("gun", frame, &[[109., -22., 2.], [108.5, -40., 14.], [103., -58., 9.], [88., -63.5, 14.], [60., -62., 10.], [45., -52., 4.], [45., -22., 2.]], &[[101., -28.6, 5.], [101., -42., 12.], [95.5, -54.5, 8.], [84., -58.2, 14.], [66., -57.5, 10.], [56.5, -46., 12.], [59., -28.6, 6.]], 5.6);
    if hand {
        b.scales("gun", g, &rings, 1.7, &[[17., -36., 5.], [44., -33., 6.], [49.5, -48., 8.], [34., -108., 5.], [-7., -106., 5.], [-8.5, -96., 8.], [6., -58., 14.]]);
        for s in [1., -1.] { b.screw("gun", [18., 16.4 * s, -74.], if s > 0. { To::Left } else { To::Right }, 3.2, false, 25.) }
    } else {
        // Raised pads the hand has hold of, one over each side and one down the front and the back.
        // One pad of it that goes round the front from side to side.
        let pad = keep(b.loft(&rings.iter().map(|r| r.out(0.4)).collect::<Vec<_>>(), [0., 0.]), b.mill(&[[17., -39., 5.], [72., -36., 0.], [72., -70., 0.], [50., -105., 0.], [-6., -105., 4.], [-8., -94., 6.], [6., -60., 12.]], &[], [-40., 40.], 0.));
        b.rubbed("gun", g.hand(), 0.8, pad);
    }
    b.of = "body";
    // ---- what a thumb finds, on either side: the slide's stop, a safety, the button that lets the magazine go, a turning lever
    for s in [1., -1.] {
        let y = |a: f64, e: f64| if s > 0. { [a, e] } else { [-e, -a] };
        let stop = b.mill(&[[44., -12.6, 1.6], [71., -12.6, 1.6], [79., -16.4, 1.5], [79., -19.2, 1.], [58., -18.8, 2.], [44., -17.4, 1.6]], &[], y(11., 14.4), 0.7);
        b.rubbed("gun", "Gear", 0.7, cut(stop, (0..5).map(|i| b.block([45.6 + i as f64 * 2.6, if s > 0. { 13.7 } else { -15. }, -20.], [46.9 + i as f64 * 2.6, if s > 0. { 15. } else { -13.7 }, -10.], 0.)).collect()));
        let safe = b.mill(&[[0., -13.4, 3.], [18., -11.6, 1.4], [19.4, -15.6, 1.4], [7., -20.6, 3.4], [-1., -19.4, 3.]], &[], y(11., 15.2), 0.8);
        b.rubbed("gun", "Gear", 0.7, cut(safe, (0..3).map(|i| b.block([11.4 + i as f64 * 2.4, if s > 0. { 14.4 } else { -16. }, -20.], [12.5 + i as f64 * 2.4, if s > 0. { 16. } else { -14.4 }, -9.], 0.)).collect()));
        // Clear of the seat of another's grip it is by the well.
        let apart = b.apart;
        let knob = |s: f64| if apart { [129., s * 11.4, -19.6] } else { [48.4, s * 11.4, -28.4] };
        let ring_ = b.turned(&[[4.7, 0.], [6.2, 0.], [6.2, 0.9], [5.5, 1.5], [4.7, 1.5], [4.7, 0.]], knob(s), if s > 0. { To::Left } else { To::Right });
        b.add("gun", frame, ring_);
        let press = b.turned(&[[0., 0.], [4.4, 0.], [4.4, 3.2], [3.6, 3.9], [2.4, 3.4], [0., 3.2]], knob(s), if s > 0. { To::Left } else { To::Right });
        b.rubbed("gun", "Bright", 0.8, press);
        let lever = b.mill(&[[86., -13.4, 1.8], [99., -13.4, 1.8], [99., -18.2, 1.8], [86., -18.2, 1.8]], &[], y(11., 13.2), 0.5);
        b.add("gun", "Gear", lever);
        b.screw("gun", [95.6, s * 13.1, -15.8], if s > 0. { To::Left } else { To::Right }, 1.8, false, 0.);
    }
    b.pins("gun", 11.6, &[[74., -23., 1.9], [28., -19., 1.6]]);
    b.trigger("gun", [80., -28.], 22., false);
    b.joint("hammer", "gun", [5., 0., -15.]);
    let h = b.mill(&[[1., -19., 3.], [10., -18., 3.], [7., -8., 3.], [-2.5, 0.8, 2.5], [-10., 3.2, 1.2], [-12.4, 1., 1.2], [-6., -5., 4.], [-1., -11., 4.]], &[], [-3.6, 3.6], 0.8);
    b.rubbed("hammer", "Steel", 0.8, cut(h, (0..3).map(|i| b.block([-13. + i as f64 * 1.9, -5., 1.4 + i as f64 * 0.1], [-12.2 + i as f64 * 1.9, 5., 5.], 0.)).collect()));
    // ---- the magazine
    b.of = "";
    let long = if g.has("longmag") { 158. } else { 94.4 };
    let (s, c) = 17.5f64.to_radians().sin_cos();
    let head = [foot.at[0] + s * 94., foot.at[2] + c * 94.];
    let m = |d: f64| ring([head[0] - s * d, head[1] - c * d], 17.8, 9.1, 5., -17.5);
    let rings: Vec<Ring> = [0., 6., long * 0.5, long - 8., long - 1.].map(m).to_vec();
    b.magazine("gun", &rings, [4.6, 29.], [6.5, 5.4, 2.6], "Steel", true);
    // ---- its places
    let grip = [17., 0., -62.];
    b.point("grip_main", "gun", grip);
    b.point("grip_off", "gun", [19., 12., -68.]);
    b.point("thumb", "gun", [33., 14.6, -13.]);
    b.point("thumb_off", "gun", [66., 13.6, -26.]);
    b.point("muzzle", "barrel", [l + 2.6, 0., 0.]);
    b.of = "body";
    b.point("eject", "gun", [110., -13., 8.]);
    b.of = "";
    b.bump([-10., -13., -28.], [l, 13., 14.], 0.);
    b.bump([-3., -14., -122.], [47., 14., -26.], -17.5);
    Mounts { hold: grip, sight: Some(("slide", [[24., 74.], [13.6, 0.]])), muzzle: ("barrel", [l + 2.6, 0.], 7.4), under: None, side: Some(("gun", [l - 34., 0., -27.])), sling: None }
}

/// A cylinder that swings out to the left on its arm. Its back is x = 0, the barrel's line z = 0.
pub fn revolver(g: &Gun, b: &mut Bench) -> Mounts {
    let l = 50. + 104. * g.length;
    const AXIS: f64 = -14.6;
    let side = |s: f64| if s > 0. { To::Left } else { To::Right };
    // ---- the frame round its window
    let outline = [[53., 8., 2.], [53., -27., 4.], [47., -40.5, 5.], [4., -41., 6.], [-9., -47., 8.], [-24., -50., 6.], [-37., -34., 10.], [-36., -21., 4.], [-23., -10., 10.], [-14., 6., 5.], [-6., 11.8, 3.], [48., 11.8, 3.]];
    let frame = if b.apart {
        // Its window is ahead of the guard and open below: what comes up into that is a part of its own.
        b.mill(&[[132., 18.5, 2.], [132., -20., 2.], [123.4, -20., 1.], [123.4, 14., 0.], [54.6, 14., 0.], [54.6, -35., 4.], [50., -41., 5.], [-44., -41., 5.], [-54., -43., 6.], [-74., -43., 4.], [-74., -17., 4.], [-50., -17., 8.], [-36., -15., 8.], [-23., -8., 10.], [-14., 8., 5.], [-6., 18.5, 3.]], &[], [-9.4, 9.4], 1.7)
    } else { b.mill(&outline, &[vec![[0.6, 6.4, 1.5], [45., 6.4, 1.5], [45., -36.4, 3.], [0.6, -36.4, 3.]]], [-9.4, 9.4], 1.7) };
    // A round shield behind the shells, its back drawn off into the frame like a bowl's.
    let shield = b.turned_by(&[[0., -10.], [9., -10.], [14.6, -7.0], [18.6, -3.0], [20.0, -1.4], [20.3, -0.6], [20.3, 0.], [0., 0.]], [if b.apart { 54.6 } else { 0. }, 0., AXIS], To::Ahead, b.sides(20.5).max(40));
    let slot = b.mill(&[[-2.8, -19., 0.], [-2.8, 30., 0.], [-40., 30., 0.], [-20.5, 0., 0.], [-19.5, -19., 0.]], &[], [-4.7, 4.7], 0.);
    let line = if b.apart { b.block([-7., -1.4, 17.4], [140., 1.4, 24.], 0.) } else { b.block([-7., -1.4, 9.8], [60., 1.4, 14.], 0.) };
    // The line of the plate let into its right side, and what holds that.
    let plate = [[-1., -12., 5.], [-1., -38., 5.], [-8., -44., 6.], [-22., -46., 5.], [-32., -33., 8.], [-30., -23., 4.], [-16., -12., 6.]];
    let within = plate.map(|[x, z, r]| [-16. + (x + 16.) * 0.945, -29.5 + (z + 29.5) * 0.95, r * 0.95]);
    let frame = if b.apart { frame } else { cut(frame, vec![cut(b.mill(&plate, &[], [-20., -8.8], 0.), vec![b.mill(&within, &[], [-30., 0.], 0.)])]) };
    b.rubbed("gun", "Steel", 0.3, cut(if b.apart { frame } else { join(frame, vec![shield]) }, vec![slot, line]));
    for (x, z, t) in [(-26., -31., 20.), (-6., -17.5, 75.), (-10., -40., 130.)] { if b.apart { break } b.screw("gun", [x, -9.2, z], To::Right, 2.4, false, t) }
    let latch = b.mill(&[[-19., -14., 2.], [-5., -13., 2.5], [-5., -20.5, 2.5], [-16., -22., 3.]], &[], [9., 13.4], 0.9);
    b.rubbed("gun", "Steel", 0.8, cut(latch, (0..4).map(|i| b.block([-16.6 + i as f64 * 2.4, 12.7, -30.], [-15.4 + i as f64 * 2.4, 15., -5.], 0.)).collect()));
    // ---- the barrel: its rib with slots under it, a lug below that the rod lies in
    let look = g.barrel.as_str();
    b.of = "barrel";
    b.barrel("gun", &Barrel { from: 45.4, to: l, r: 8.6, bore: 4.7, y: 0., z: 0. }, look);
    let n = ((l - 72.) / 21.).floor().max(1.);
    let each = (l - 68.) / n;
    let slots: Vec<Vec<Q>> = (0..n as usize).map(|i| { let x = 62. + i as f64 * each; vec![[x, 7.4, 1.], [x + each - 5., 7.4, 1.], [x + each - 5., 9.2, 1.], [x, 9.2, 1.]] }).collect();
    let rib = b.mill(&[[48., 5., 0.], [l - 1.5, 5., 0.], [l - 2.5, 12.4, 1.2], [48., 12.4, 0.]], &slots, [-3.7, 3.7], 0.5);
    b.rubbed("gun", "Steel", 0.2, rib);
    let lug = b.drawn(&[[-5.6, -4., 0.], [-6.2, -14., 3.], [-3.6, -21.6, 3.], [3.6, -21.6, 3.], [6.2, -14., 3.], [5.6, -4., 0.]], &[], [50., l - 3.], 1.2);
    let nose = b.mill(&[[l - 14., -23., 0.], [l + 3., -23., 0.], [l + 3., -6., 0.]], &[], [-20., 20.], 0.);
    // As long as it takes to push them all out, and no longer.
    let rod = (l - 14.).min(88.);
    let bed = b.loft(&[Ring { at: [48., 3., AXIS], long: 4.6, wide: 7.5, square: 4., lean: 90., egg: 0. }, Ring { at: [rod + 3., 3., AXIS], long: 4.6, wide: 7.5, square: 4., lean: 90., egg: 0. }], [0., 2.]);
    b.rubbed("gun", "Steel", 0.3, cut(lug, if b.apart { vec![nose] } else { vec![nose, bed] }));
    // ---- sights
    let ramp = b.mill(&[[l - 32., 11.6, 0.], [l - 5., 11.6, 0.], [l - 6., 19.2, 0.8], [l - 12., 19.6, 0.8]], &[], [-1.7, 1.7], 0.35);
    b.rubbed("gun", "Steel", 0.6, ramp);
    let dot_ = b.mill(&[[l - 19., 16.6, 0.], [l - 12.6, 18.9, 0.], [l - 11.8, 17.9, 0.], [l - 18.2, 15.4, 0.]], &[], [-1.2, 1.2], 0.);
    b.add("gun", "Mark", shift(dot_, [-0.35, 0., 0.7]));
    b.of = if b.apart { "" } else { "body" };
    let leaf = cut(b.mill(&[[-8., 10.5, 0.], [22., 10.5, 0.], [20., 12.8, 1.], [-0.5, 14., 1.], [-1., 18., 0.6], [-5., 18., 0.6], [-8., 13., 2.]], &[], [-6.4, 6.4], 0.5), vec![b.block([-10., -1.6, 14.4], [3., 1.6, 22.], 0.), b.block([4., -1.9, 11.], [30., 1.9, 20.], 0.)]);
    b.rubbed("gun", "Steel", 0.4, leaf);
    // ---- what swings out, and turns
    b.of = "";
    b.joint("crane", "gun", [48., 3.5, -33.]);
    // An eye round the rod, an eye on the pin it turns about, and a waist from the one to the other.
    let arm = b.drawn(&[[-6.8, -8.4, 5.5], [6.8, -8.4, 5.5], [7.4, -20., 5.], [5.6, -26., 8.], [9.0, -31., 4.], [8.6, -38.4, 4.6], [-1.6, -38.4, 4.6], [-2.6, -30., 5.], [-3.4, -25., 8.], [-7.2, -19.6, 5.]], &[], [45.2, 50.8], 0.8);
    b.rubbed("crane", "Steel", 0.3, arm);
    let sleeve = b.rod([44.2, 0., AXIS], To::Ahead, 5.2, 9.2, 0.5);
    b.add("crane", "Steel", sleeve);
    let hinge = b.rod([44., 3.5, -33.], To::Ahead, 3.2, 9.4, 0.5);
    b.add("crane", "Bright", hinge);
    b.joint("cylinder", "crane", [22., 0., AXIS]);
    let round = |i: usize, r: f64, off: f64| { let (s, c) = (60. * i as f64 + off).to_radians().sin_cos(); [0., s * r, AXIS + c * r] };
    let drum = b.turned_by(&[[0., 1.], [19.6, 1.], [20.5, 1.9], [20.5, 42.4], [19.7, 43.6], [0., 43.6]], [0., 0., AXIS], To::Ahead, b.sides(20.5).max(36).next_multiple_of(12));
    let mut tools: Vec<_> = (0..6).map(|i| b.turned(&[[0., -2.], [4.5, -2.], [4.5, 46.], [0., 46.]], round(i, 13.6, 0.), To::Ahead)).collect();
    tools.extend((0..6).map(|i| b.turned(&[[0., 15.], [2.6, 15.6], [4.6, 17.6], [5.6, 20.6], [5.6, 50.], [0., 50.]], round(i, 23.0, 30.), To::Ahead)));
    tools.extend((0..6).map(|i| swung(b.block([6., -2., AXIS + 19.5], [11.5, 2., AXIS + 24.], 0.), [0., 0., AXIS], 0, 60. * i as f64 + 14.)));
    b.rubbed("cylinder", "Steel", 0.5, cut(drum, tools));
    b.joint("shells", "cylinder", [2., 0., AXIS]);
    for i in 0..6 {
        let at = round(i, 13.6, 0.);
        let case = b.turned(&[[0., 0.35], [1.9, 0.35], [2.1, 0.1], [5.3, 0.1], [5.6, 0.4], [5.6, 1.3], [4.4, 1.5], [4.4, 33.], [4.2, 35.5], [2.9, 38.6], [0., 39.8]], at, To::Ahead);
        b.add("shells", "Brass", case);
    }
    // The rod one pushes and the star on its end that throws them all out.
    b.joint("ejector", "crane", [0., 0., AXIS]);
    let push = b.turned(&[[0., 4.], [2.3, 4.], [2.3, rod - 12.], [1.8, rod - 11.5], [1.8, rod - 10.5], [2.9, rod - 10.], [2.9, rod - 1.], [2.2, rod], [0., rod]], [0., 0., AXIS], To::Ahead);
    b.rubbed("ejector", "Bright", 0.6, push);
    let star = cut(b.turned_by(&[[0., 0.45], [15.6, 0.45], [15.6, 2.3], [0., 2.3]], [0., 0., AXIS], To::Ahead, 36), (0..6).map(|i| b.turned_by(&[[0., -3.], [4.9, -3.], [4.9, 6.], [0., 6.]], round(i, 13.6, 0.), To::Ahead, 16)).collect());
    b.rubbed("ejector", "Bright", 0.4, star);
    // ---- grip, on a steel strap that shows along its back and its front
    let k = [ring([-21., -34.], 15.6, 11.2, 2.4, -30.), ring([-26., -49.], 15.8, 13.4, 2.3, -24.), ring([-33.6, -68.], 18.8, 16.8, 2.2, -19.), ring([-41.6, -90.], 21., 17.4, 2.2, -17.), ring([-50., -110.], 24., 16.4, 2.3, -14.)];
    let rings = through(&k, if b.fine.seg > 1 { 6 } else { 3 });
    let wood = b.loft(&rings, [0., 2.6]);
    let clear = b.mill(&[[60., 60., 0.], [-14., 60., 0.], [-17., -26., 0.], [-3., -44., 0.], [60., -44., 0.]], &[], [-9.2, 9.2], 0.);
    // Its upper edge runs in one bow under the frame's screws.
    let above = b.mill(&[[60., 60., 0.], [-80., 60., 0.], [-80., -30., 0.], [-46., -33., 10.], [-28., -39., 30.], [-13., -44.5, 8.], [-4., -58., 0.], [60., -58., 0.]], &[], [-40., 40.], 0.);
    b.rubbed("gun", g.hand(), 0.8, cut(wood, vec![clear, above]));
    let strap: Vec<Ring> = rings.iter().map(|r| Ring { wide: 4.6, long: r.long + 0.7, square: 5., ..*r }).collect();
    let strap = b.loft(&strap, [0., 2.6]);
    b.rubbed("gun", "Steel", 0.7, strap);
    for s in [1., -1.] {
        b.screw("gun", [-38.5, s * 16.7, -80.], side(s), 2.8, false, 35.);
    }
    b.guard("gun", "Steel", &[[47., -36., 2.], [46., -56., 14.], [35., -69.5, 14.], [12., -69., 16.], [-9., -52., 5.], [-12., -38., 2.]], &[[38.5, -43., 5.], [38., -54., 11.], [29., -63.6, 10.], [13., -63., 14.], [0.5, -50., 6.], [3., -43., 3.]], 4.8);
    b.of = "body";
    b.trigger("gun", [20., -40.], 22., false);
    b.joint("hammer", "gun", [-12., 0., -24.]);
    let h = b.mill(&[[-19., -26., 4.], [-5., -27., 4.], [-3.4, -8., 6.], [-3.2, 3.4, 0.8], [-7., 8.6, 2.], [-16., 11.4, 4.], [-26., 16.4, 1.6], [-28.6, 13.6, 1.6], [-21.6, 6.4, 5.], [-19.9, -4., 6.]], &[], [-4., 4.], 0.8);
    b.rubbed("hammer", "Steel", 0.8, cut(h, (0..4).map(|i| swung(b.block([-26. + i as f64 * 2.2, -6., 14.6], [-25. + i as f64 * 2.2, 6., 20.], 0.), [-24., 0., 15.], 1, 26.)).collect()));
    // ---- its places
    let hold = [-31., 0., -64.];
    b.of = "";
    b.point("grip_main", "gun", hold);
    b.point("grip_off", "gun", [-24., 14., -70.]);
    b.point("thumb", "gun", [-13., 10.5, -27.]);
    b.point("thumb_off", "gun", [10., 10., -42.]);
    b.of = "barrel";
    b.point("muzzle", "gun", [l, 0., 0.]);
    b.of = "";
    b.point("eject", "cylinder", [0., 0., AXIS]);
    b.bump([-30., -20., -40.], [54., 20., 12.], 0.);
    b.of = "barrel";
    b.bump([50., -9., -22.], [l, 9., 14.], 0.);
    b.of = "";
    b.bump([-56., -15., -116.], [-20., 15., -34.], -17.);
    Mounts { hold, sight: Some(("gun", [[-2., 58.], [12.4, 0.]])), muzzle: ("gun", [l, 0.], 8.6), under: None, side: None, sling: None }
}

/// A pistol that is lit by a flint: a stock drawn out along a bow, its lock on the right side. The barrel's line is z = 0,
/// its closed end x = 0.
pub fn flintlock(g: &Gun, b: &mut Bench) -> Mounts {
    let l = 40. + 190. * g.length;
    let wood = if g.grip == "polymer" { "Wood" } else { g.hand() };
    // ---- the stock: under the barrel to near its end, round over the wrist and down to a bulb
    let fore = l - 20.;
    let k = [ring([fore, -9.5], 6.4, 10.4, 2.6, 90.), ring([fore * 0.55, -10.5], 8.4, 11.6, 2.6, 90.), ring([40., -11.5], 11.5, 13.6, 2.7, 91.), ring([4., -12.5], 14.6, 14.2, 2.8, 95.), ring([-26., -16.5], 14.6, 12.8, 2.5, 108.), ring([-50., -28.], 14.4, 12., 2.3, 128.), ring([-67., -46.], 14.4, 12.4, 2.2, 146.), ring([-78., -68.], 15.4, 13.2, 2.2, 158.), ring([-86., -90.], 18.4, 15.2, 2.2, 164.), ring([-90., -104.], 20.8, 17., 2.2, 167.)];
    let rings = through(&k, if b.fine.seg > 1 { 7 } else { 4 });
    let body = b.loft(&rings, [3., 1.]);
    let bed = b.turned(&[[0., -7.], [12.1, -7.], [9.6, l], [0., l]], [0., 0., 0.4], To::Ahead);
    let flat = b.mill(&[[-19., -6., 4.], [-13., -17., 7.], [40., -20., 6.], [53., -12., 4.], [44., -4.4, 4.], [-12., -3., 4.]], &[], [-40., -11.6], 0.);
    let open = b.block([-16., -30., 0.2], [l, 30., 40.], 0.);
    if b.apart {
        // One piece round the lock, another under the barrel ahead of it.
        let at = |x: f64, z: f64, long: f64, wide: f64| ring([x, z], long, wide, 2.8, 90.);
        let round = b.loft(&through(&[at(106., -12.4, 14.5, 14.3), at(40., -12.4, 14.6, 14.2), at(4., -12.5, 14.6, 14.2), at(-30., -13.6, 14.6, 13.8), at(-62., -15., 14.6, 14.), at(-90., -16.8, 13.6, 12.4)], if b.fine.seg > 1 { 7 } else { 3 }), [0., 0.]);
        b.rubbed("gun", wood, 0.55, cut(round, vec![bed.clone(), flat, b.block([-6., -30., 0.2], [l, 30., 40.], 0.)]));
        b.of = "barrel";
        b.rubbed("gun", wood, 0.55, cut(body, vec![bed, open, b.block([-200., -60., -200.], [38., 60., 60.], 0.)]));
        b.of = "";
    } else { b.rubbed("gun", wood, 0.55, cut(body, vec![bed, flat, open])) }
    // ---- the barrel: eight-sided for its first third, a ring, then round and thinner to its mouth
    let oct = |b: &Bench, x: P, a: f64, e: f64| { let k = a * (std::f64::consts::PI / 8.).tan(); b.drawn(&[[a, -k, 0.3], [a, k, 0.3], [k, a, 0.3], [-k, a, 0.3], [-a, k, 0.3], [-a, -k, 0.3], [-k, -a, 0.3], [k, -a, 0.3]], &[], x, e) };
    let third = l * 0.36;
    let first = oct(b, [-6., third], 11.4, 0.7);
    // Its tang is let into the wood behind it.
    let tang = keep(b.loft(&rings.iter().map(|r| r.out(0.7)).collect::<Vec<_>>(), [0., 0.]), b.flat(&[[2., -5.6, 0.], [2., 5.6, 0.], [-44., 4.4, 3.5], [-51., 0., 1.], [-44., -4.4, 3.5]], &[], [-24., 30.], 0.));
    if b.apart {
        for (of, x) in [("body", [-6., 108.]), ("barrel", [36., third])] { b.of = of; let first = oct(b, x, 11.4, 0.7); b.rubbed("gun", "Steel", 0.3, first) }
        b.of = "";
    } else { b.rubbed("gun", "Steel", 0.3, first) }
    b.rubbed("gun", "Steel", 0.4, tang);
    b.screw("gun", [-32., 0., -3.2], To::Up, 2.6, false, 90.);
    if b.apart { b.of = "barrel" }
    let bore = 6.6;
    if g.barrel == "octagon" {
        let rest = cut(oct(b, [third + 3., l], 10.2, 0.8), vec![b.turned(&[[0., l - 46.], [bore, l - 46.], [bore, l - 1.], [bore + 1.4, l + 0.6], [0., l + 0.6]], [0.; 3], To::Ahead)]);
        b.rubbed("gun", "Steel", 0.3, rest);
    } else {
        let tube = b.turned(&[[0., third - 2.], [10.8, third - 2.], [10.6, third + 6.], [9.0, l - 24.], [9.05, l - 19.], [9.25, l - 15.], [9.65, l - 11.5], [10.15, l - 8.5], [10.5, l - 5.5], [10.6, l - 2.6], [10.2, l - 0.9], [9.2, l], [bore + 1., l - 0.4], [bore, l - 1.6], [bore, l - 46.], [0., l - 46.]], [0.; 3], To::Ahead);
        b.rubbed("gun", "Steel", 0.3, tube);
    }
    let dark = b.turned(&[[0., l - 46.4], [bore - 0.05, l - 46.4], [bore - 0.05, l - 45.6], [0., l - 45.6]], [0.; 3], To::Ahead);
    b.add("gun", "Dark", dark);
    let band = b.turned(&[[10., third + 3.2], [10., third - 2.], [12.2, third - 1.4], [12.6, third + 0.6], [12.2, third + 2.6], [10., third + 3.2]], [0.; 3], To::Ahead);
    b.rubbed("gun", "Brass", 0.4, band);
    let bead = b.mill(&[[l - 25., 8., 0.], [l - 14., 8., 0.], [l - 16., 13., 1.5], [l - 21., 12.4, 3.]], &[], [-1.3, 1.3], 0.5);
    b.rubbed("gun", "Brass", 0.6, bead);
    if b.apart { b.of = "" }
    // ---- brass: the cap over the bulb, the bow, the pipes of the rod, a nose, a shield over the wrist
    let end = rings[rings.len() - 1];
    // Round under, as deep as it takes to look cast.
    let mut under = vec![Ring { at: [end.at[0] + 1.2, 0., end.at[2] + 6.], ..end.out(0.6) }];
    let n = if b.fine.seg > 1 { 12 } else { 6 };
    for i in 0..n { let (s, c) = (i as f64 / n as f64 * 80f64.to_radians()).sin_cos(); let e = end.out(1.3); under.push(Ring { at: [end.at[0] - 0.4 - 2. * s, 0., end.at[2] - 0.5 - 10. * s], long: e.long * c, wide: e.wide * c, ..e }) }
    let cap = b.loft(&under, [0.7, 0.4]);
    b.rubbed("gun", "Brass", 0.8, cap);
    if b.apart { b.of = "barrel" }
    let nose = b.loft(&[ring([fore - 7., -9.3], 7., 11., 2.6, 90.), ring([fore + 2., -9.3], 6.8, 10.8, 2.6, 90.)], [0.5, 2.]);
    b.rubbed("gun", "Brass", 0.6, cut(nose, vec![b.turned(&[[0., 0.], [9.9, 0.], [9.9, l], [0., l]], [0., 0., 0.4], To::Ahead), b.block([0., -30., 0.4], [l, 30., 30.], 0.)]));
    b.rod_under(l, fore);
    b.of = "";
    b.guard("gun", "Brass", &[[58., -20., 0.], [66., -21.6, 1.], [66., -26.6, 1.], [40., -29.5, 10.], [34., -50., 16.], [10., -56., 18.], [-12., -46., 14.], [-24., -32., 8.], [-44., -40., 3.], [-46., -36., 2.], [-28., -22., 12.]], &[[31., -26.5, 5.], [29., -44., 13.], [9., -51.6, 15.], [-8., -43., 11.], [-13., -28., 6.]], 5.2);
    b.of = "body";
    b.trigger("gun", [6., -24.], 19., true);
    // ---- the lock on the right side
    let r = -12.2;
    let plate = b.mill(&[[-24., -9.5, 5.], [-14., -17.6, 7.], [38., -20.6, 6.], [55., -12.4, 3.], [44., -3.6, 5.], [30., -2., 4.], [-12., -2.2, 4.]], &[], [r - 3.2, r], 0.8);
    b.rubbed("gun", "Steel", 0.3, plate);
    for (x, z, t) in [(-15., -9.6, 10.), (46., -11.6, 100.)] { b.screw("gun", [x, r - 3.0, z], To::Right, 2.7, false, t) }
    // The pan, its bridle, the spring below.
    let pan = cut(b.mill(&[[22., -1., 1.], [41., -1., 1.], [38., -8., 3.], [27., -9., 3.]], &[], [r - 10., r - 2.], 1.), vec![b.turned(&[[0., -3.], [3.4, -3.], [4.6, 1.], [0., 1.]], [31., r - 6., -1.], To::Up)]);
    b.rubbed("gun", "Brass", 0.4, pan);
    // One leaf of steel bent back on itself, held by a screw at its lower end.
    let spring = b.mill(&[[46., -6.2, 0.6], [44., -8.2, 0.6], [22., -13.0, 4.], [18.4, -14.4, 1.2], [22., -15.8, 4.], [33., -15.2, 1.], [40., -13.4, 3.], [43., -16.4, 3.], [39., -19.2, 3.], [32., -17.4, 1.], [21., -18.0, 5.], [14., -14.4, 3.], [21., -10.8, 5.]], &[], [r - 7., r - 3.], 0.5);
    b.rubbed("gun", "Bright", 0.3, spring);
    b.screw("gun", [39.2, r - 7., -16.4], To::Right, 1.7, false, 20.);
    // The steel the flint strikes, on its own screw; it also covers the pan.
    b.joint("frizzen", "gun", [45., r - 5., -2.6]);
    let steel = b.mill(&[[47., -5.6, 2.], [41., -5., 1.], [40., -1.2, 0.], [22.6, -0.8, 0.], [22.6, 1.8, 0.8], [28.4, 2.6, 5.], [28.6, 9., 20.], [26.6, 17., 20.], [20.6, 26., 1.4], [24.4, 27.6, 1.4], [30.8, 18.6, 20.], [33.2, 10., 20.], [34.6, 3.4, 5.], [48., 1., 2.5]], &[], [r - 9.6, r - 2.6], 0.6);
    b.rubbed("frizzen", "Bright", 0.7, steel);
    b.screw("frizzen", [45.2, r - 9.4, -2.4], To::Right, 2.2, false, 60.);
    // The cock with a flint in its jaws, wrapped in leather.
    b.joint("hammer", "gun", [2., r - 4., -9.]);
    let neck = b.mill(&[[-6., -13., 5.], [6., -15., 5.], [9., -6., 5.], [4., 3., 8.], [-3., 9., 8.], [2., 15.4, 4.], [13., 16.4, 1.], [13., 19.4, 1.], [-1., 19.8, 5.], [-10.6, 12., 8.], [-5., 2., 9.], [-8., -5., 6.]], &[], [r - 9., r - 3.4], 1.3);
    b.rubbed("hammer", "Steel", 0.7, neck);
    let post = b.mill(&[[-4., 18., 0.], [1.4, 18., 0.], [1.0, 31., 1.], [-4.6, 35., 2.4], [-9.4, 33., 1.4], [-5., 29., 3.]], &[], [r - 8., r - 4.4], 0.8);
    b.rubbed("hammer", "Steel", 0.8, post);
    let jaw = b.mill(&[[-1.6, 25.6, 0.8], [13., 25.0, 1.], [12.4, 28.2, 1.4], [-1.6, 28.8, 0.8]], &[], [r - 9.6, r - 2.8], 0.8);
    b.rubbed("hammer", "Steel", 0.5, jaw);
    let vice = b.turned(&[[0., 16.], [1.7, 16.], [1.7, 28.], [3.2, 28.4], [3.4, 30.4], [2., 31.6], [2.6, 33.4], [1.8, 35.2], [0., 35.8]], [6.2, r - 6.2, 0.], To::Up);
    b.rubbed("hammer", "Bright", 0.7, vice);
    let hide = b.block([2.6, r - 9.9, 19.0], [13.8, r - 2.5, 25.7], 1.2);
    b.add("hammer", "Strap", hide);
    // A wedge knapped out of stone: broad where the leather has it, chipped to an edge that is nowhere straight.
    let y = |k: f64| r - 6.2 + 3.7 * k;
    let chip = |l: [[f64; 3]; 8]| -> Vec<Q> { l.iter().map(|p| [p[0] * MM, y(p[1]) * MM, p[2] * MM]).collect() };
    let flint = Shape::Loft { loops: vec![
        chip([[5., -1., 20.2], [5., -0.3, 19.9], [5., 0.4, 20.3], [5., 1., 20.], [5., 1., 24.8], [5., 0.3, 25.2], [5., -0.4, 24.7], [5., -1., 25.]]),
        chip([[13.6, -1.02, 20.4], [14.2, -0.35, 19.7], [13.4, 0.3, 20.5], [14., 0.98, 20.1], [14.4, 1., 24.9], [13.2, 0.42, 25.4], [14.6, -0.28, 24.6], [13.8, -1., 25.1]]),
        chip([[17.6, -0.98, 21.4], [18.4, -0.3, 20.6], [17.2, 0.26, 21.3], [18., 0.94, 20.9], [17.4, 0.95, 24.1], [18.2, 0.3, 24.7], [17.2, -0.36, 23.8], [18., -0.96, 24.4]]),
        chip([[20.8, -0.9, 22.5], [21.6, -0.4, 22.2], [20.7, 0.2, 22.5], [21.3, 0.84, 22.1], [21.1, 0.86, 22.9], [20.5, 0.22, 23.1], [21.4, -0.38, 22.8], [20.6, -0.9, 23.1]]),
    ], cap: [true, true], wear: Vec::new() };
    b.rubbed("hammer", "Stone", 0.4, flint);
    b.screw("hammer", [1.6, r - 8.8, -7.6], To::Right, 3.6, false, 35.);
    // ---- the plate on the other side, with the two screws that go through
    let back = b.mill(&[[-16., -9.6, 4.], [-8., -15., 5.], [10., -12., 9.], [28., -15.4, 5.], [36., -9.6, 4.], [28., -4.6, 5.], [10., -8., 9.], [-8., -4.4, 5.]], &[], [12.4, 14.8], 0.8);
    b.rubbed("gun", "Brass", 0.4, back);
    for (x, t) in [(-6., 15.), (27., 70.)] { b.screw("gun", [x, 14.6, -9.8], To::Left, 2.8, false, t) }
    b.lean = 50.;
    let hold = [-60., 0., -40.];
    b.of = "";
    b.point("grip_main", "gun", hold);
    b.point("grip_off", "gun", [40., 10., -16.]);
    b.of = "barrel";
    b.point("muzzle", "gun", [l, 0., 0.]);
    b.of = "body";
    b.point("eject", "gun", [31., r - 6., 2.]);
    b.of = "";
    b.bump([-10., -22., -22.], [l, 14., 12.], 0.);
    b.bump([-92., -15., -112.], [-46., 15., -14.], -30.);
    Mounts { hold, sight: None, muzzle: ("gun", [l, 0.], 10.), under: None, side: None, sling: None }
}

impl Bench {
    /// The rod that rams a ball home, in its pipes under the barrel.
    fn rod_under(&mut self, l: f64, fore: f64) {
        self.joint("rod", "gun", [l, 0., -15.5]);
        let rod = self.turned(&[[0., 40.], [2.3, 40.], [2.5, l - 14.], [3.4, l - 12.], [4., l - 5.], [3.2, l - 3.], [0., l - 3.]], [0., 0., -16.8], To::Ahead);
        self.rubbed("rod", "Wood", 0.4, rod);
        let tip = self.turned(&[[0., l - 5.4], [4.2, l - 5.4], [4.4, l - 1.], [3.6, l], [0., l]], [0., 0., -16.8], To::Ahead);
        self.rubbed("rod", "Brass", 0.5, tip);
        for x in [fore * 0.42, fore * 0.80, fore + 5.] {
            let pipe = self.turned(&[[2.7, x - 7.], [4.3, x - 7.], [4.8, x - 6.], [4.2, x - 4.6], [4.2, x + 4.6], [4.8, x + 6.], [4.3, x + 7.], [2.7, x + 7.], [2.7, x - 7.]], [0., 0., -16.8], To::Ahead);
            self.add("gun", "Brass", pipe);
        }
    }
}

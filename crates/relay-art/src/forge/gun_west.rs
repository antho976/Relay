//! The old single-action revolver of a western: a round barrel with the ejector's housing beside it, a frame that is shut all
//! round its cylinder, a gate on the right to load by, and a grip that curves away behind it.

use super::gun::Gun;
use super::gun_bench::*;
use super::gun_fit::Mounts;
use super::gun_parts::{dome, Barrel};

/// The cylinder's back is x = 0, the barrel's line z = 0.
pub fn western(g: &Gun, b: &mut Bench) -> Mounts {
    let l = 56. + 132. * g.length;
    const AXIS: f64 = -13.4;
    const HALF: f64 = 8.6;
    // ---- the frame, down to the line the grip meets it at
    let seam = [[-8., -44.5, 0.8], [-20., -33.5, 14.], [-33., -27.5, 0.8]];
    let outline = [&[[58., 12.8, 7.], [58., -41., 19.], [-1., -41., 5.]][..], &seam, &[[-21.5, -12., 16.], [-12., 5., 16.], [-5., 12.8, 6.]]].concat();
    let frame = b.mill(&outline, &[vec![[-0.4, 8.4, 1.6], [42.9, 8.2, 1.6], [42.9, -34.9, 3.], [-0.4, -34.9, 3.]]], [-HALF, HALF], 1.7);
    let dome = |o: f64| dome(20.9 + o, 15. + o, -0.4);
    // The gate is a piece of the round shield behind the cylinder, on the right; it swings out and down.
    let room = |b: &Bench, o: f64| b.mill(&[[-30., AXIS - 9. - o, 0.], [8., AXIS - 9. - o, 0.], [8., AXIS + 11. + o, 4.], [-10., AXIS + 11. + o, 7.], [-30., AXIS + 4. + o, 0.]], &[], [-40., -7.6 + o], 0.);
    let shield = cut(b.turned(&dome(0.), [0., 0., AXIS], To::Ahead), vec![b.block([-20., -30., 3.4], [5., 30., 20.], 0.), room(b, 0.22)]);
    let slot = b.block([-60., -4.3, -17.], [-2.2, 4.3, 40.], 0.);
    let line = b.block([-12., -1.1, 11.9], [62., 1.1, 15.], 0.);
    b.rubbed("gun", "Alloy", 0.3, cut(join(frame, vec![shield]), vec![slot, line, room(b, 0.22)]));
    for (x, z, t) in [(8., -38.4, 25.), (32., -38.4, 100.), (-15., -28., 60.)] { for (s, to) in [(1., To::Left), (-1., To::Right)] { b.screw("gun", [x, HALF * s, z], to, 2.3, false, t * s) } }
    // What holds the pin the cylinder turns on.
    for (s, to) in [(1., To::Left), (-1., To::Right)] { let p = b.turned(&[[0., -0.5], [2.6, -0.5], [2.6, 0.5], [2., 1.1], [0., 1.1]], [51.5, HALF * s, AXIS], to); b.rubbed("gun", "Bright", 0.4, p) }
    let pin = b.turned(&[[0., 40.], [3., 40.], [3., 62.6], [3.3, 62.9], [3.3, 64.], [3., 64.4], [3.8, 65.], [3.8, 69.4], [3., 70.4], [0., 70.4]], [0., 0., AXIS], To::Ahead);
    b.rubbed("gun", "Bright", 0.5, pin);
    b.joint("gate", "gun", [-7., -13.5, AXIS - 9.]);
    let gate = keep(b.turned(&dome(0.5), [0., 0., AXIS], To::Ahead), room(b, 0.));
    b.rubbed("gate", "Alloy", 0.6, gate);
    let lip = b.block([-13., -20.4, AXIS + 0.6], [-8.6, -14., AXIS + 8.], 1.6);
    b.rubbed("gate", "Alloy", 0.8, swung(lip, [-10., -15., AXIS + 4.], 0, -14.));
    // ---- the barrel, a thin blade on it, and beside it below the tube the ejector runs in
    b.barrel("gun", &Barrel { from: 50., to: l, r: 8.1, bore: 5., y: 0., z: 0. }, &g.barrel);
    let blade = b.mill(&[[l - 19., 6.4, 0.], [l - 4., 6.4, 0.], [l - 4.6, 12.4, 2.4], [l - 8., 15.4, 4.], [l - 14., 12., 8.]], &[], [-1.1, 1.1], 0.35);
    b.rubbed("gun", "Barrel", 0.7, blade);
    let e = 56. + (l - 78.).min(92.);
    let (y, z) = (-8.6, -8.6);
    let tube = b.turned(&[[0., 54.4], [3.6, 54.4], [4.9, 55.8], [4.9, e - 3.6], [4.3, e - 1.4], [2.8, e], [0., e]], [0., y, z], To::Ahead);
    // The slot looks out and a little down.
    let way = swung(b.flat(&[[68., -1.35, 1.3], [e - 6., -1.35, 1.3], [e - 6., 1.35, 1.3], [68., 1.35, 1.3]], &[], [1.2, 20.], 0.), [0.; 3], 0, 112.);
    b.rubbed("gun", "Barrel", 0.45, cut(tube, vec![shift(way, [0., y, z])]));
    b.screw("gun", [e - 3.6, y - 3.9, z], To::Right, 1.7, false, 40.);
    b.joint("rod", "gun", [e - 9., y, z]);
    let button = b.turned(&[[0., e - 11.], [4.3, e - 11.], [4.8, e - 10.4], [4.8, e - 8.4], [4.3, e - 7.8], [0., e - 7.8]], [0., y - 4.5, z - 1.8], To::Ahead);
    b.rubbed("rod", "Bright", 0.7, button);
    // ---- the cylinder and what is in it
    b.joint("cylinder", "gun", [21., 0., AXIS]);
    let round = |i: usize, r: f64, off: f64| { let (s, c) = (60. * i as f64 + off).to_radians().sin_cos(); [0., s * r, AXIS + c * r] };
    let drum = b.turned_by(&[[0., 1.], [19.6, 1.], [20.6, 2.], [20.6, 37.6], [19.4, 40.4], [18., 41.4], [6.4, 41.4], [6.4, 42.6], [0., 42.6]], [0., 0., AXIS], To::Ahead, b.sides(20.6).max(36).next_multiple_of(12));
    let mut tools: Vec<_> = (0..6).map(|i| b.turned(&[[0., -2.], [5., -2.], [5., 46.], [0., 46.]], round(i, 13.4, 0.), To::Ahead)).collect();
    tools.extend((0..6).map(|i| b.turned(&[[0., 14.6], [2.4, 15.2], [4.8, 17.6], [5.8, 21.], [5.8, 50.], [0., 50.]], round(i, 23.8, 30.), To::Ahead)));
    tools.extend((0..6).map(|i| swung(b.block([5.6, -1.7, AXIS + 19.4], [10.4, 1.7, AXIS + 24.], 0.), [0., 0., AXIS], 0, 60. * i as f64 + 12.)));
    b.rubbed("cylinder", "Steel", 0.5, cut(drum, tools));
    for i in 0..6 {
        let case = b.turned(&[[0., 0.35], [1.9, 0.35], [2.1, 0.1], [5.5, 0.1], [5.8, 0.4], [5.8, 1.3], [4.9, 1.5], [4.9, 31.], [4.6, 34.], [3.2, 37.], [0., 38.2]], round(i, 13.4, 0.), To::Ahead);
        b.add("cylinder", "Brass", case);
    }
    // ---- brass: the bow with the plate it is screwed on by, the straps; wood let in between them
    let foot = b.mill(&[[45., -40.6, 0.], [46.5, -43.4, 1.2], [1., -43.4, 6.], [-9., -47., 1.], [-7.4, -40.6, 0.]], &[], [-HALF + 0.2, HALF - 0.2], 0.8);
    b.rubbed("gun", "Brass", 0.35, foot);
    b.guard("gun", "Brass", &[[46., -37., 0.], [46.4, -53., 9.], [39., -65., 14.], [20., -69.6, 17.], [0., -64., 15.], [-9., -52., 7.], [-13., -40., 0.]], &[[41., -44., 0.], [41.6, -53., 8.], [35.6, -62., 12.], [20., -66.2, 15.], [3.4, -61., 13.], [-4., -51., 7.], [-5., -44., 0.]], 4.2);
    let k = [ring([-13., -25.], 13.4, 8.8, 2.5, -42.), ring([-21.5, -36.], 13.4, 9.8, 2.4, -40.), ring([-28.5, -47.5], 13., 11.8, 2.4, -37.), ring([-38., -64.], 13.4, 14., 2.4, -30.), ring([-45.5, -81.], 15., 15.4, 2.4, -17.), ring([-47.6, -96.], 18.2, 15.8, 2.4, -3.), ring([-45.6, -105.], 21.4, 14.8, 2.4, 5.)];
    let rings = through(&k, if b.fine.seg > 1 { 7 } else { 3 });
    b.inlet("gun", g.hand(), "Brass", 0.75, &rings, &seam, 4.8);
    for (s, to) in [(1., To::Left), (-1., To::Right)] { b.screw("gun", [-44.5, s * 15.1, -80.], to, 2.6, false, 20.) }
    b.trigger("gun", [17., -41.], 20., "thin");
    b.joint("hammer", "gun", [-9., 0., -26.]);
    let h = b.mill(&[[-15., -29., 4.], [-5., -29., 4.], [-3., -12., 6.], [-1.6, -2., 0.8], [-1.6, 4.4, 0.8], [-6., 7.5, 3.], [-13., 10.4, 6.], [-19., 17., 7.], [-25., 21.6, 5.], [-31.4, 21., 1.3], [-31., 18.4, 1.2], [-24.6, 17.4, 4.], [-21.6, 11., 6.], [-17.6, 3., 9.], [-17., -12., 9.]], &[], [-3.9, 3.9], 0.9);
    b.rubbed("hammer", "Bright", 0.6, cut(h, (0..5).map(|i| swung(b.block([-30.6 + i as f64 * 1.6, -6., 20.7], [-29.9 + i as f64 * 1.6, 6., 26.], 0.), [-27., 0., 21.], 1, 6.)).collect()));
    b.stamp("gun", "Mark", "41873", [27., -39.7], HALF, 2.);
    // ---- its places
    let hold = [-38., 0., -70.];
    b.point("grip_main", "gun", hold);
    b.point("grip_off", "gun", [-30., 14., -76.]);
    b.point("muzzle", "gun", [l, 0., 0.]);
    b.point("eject", "gun", [-2., -14., AXIS]);
    b.bump([-22., -20., -42.], [58., 20., 12.], 0.);
    b.bump([58., -13., -14.], [l, 9., 14.], 0.);
    b.bump([-62., -15., -116.], [-24., 15., -34.], -14.);
    Mounts { hold, sight: None, muzzle: ("gun", [l, 0.], 8.1), under: None, side: None, sling: None }
}

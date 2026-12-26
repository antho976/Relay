//! The shotgun one works by hand: a barrel over the tube its shells lie in, a round-topped body with a port on the right and
//! a loading port below, and a fore-end that slides back and takes the bolt with it.

use super::gun::Gun;
use super::gun_bench::*;
use super::gun_fit::Mounts;
use super::gun_parts::Barrel;
use crate::recipe::Shape;

/// How far the fore-end goes back.
pub const STROKE: f64 = 78.;
/// Half as broad as the body, and how far the tube lies under the barrel.
const HALF: f64 = 16.4;
const LOW: f64 = -27.5;

/// A shell with its base at `x`, on a line `z` high.
fn shell(b: &mut Bench, joint: &'static str, x: f64, z: f64) {
    let base = b.turned(&[[0., x + 0.6], [2.8, x + 0.6], [3., x], [10.2, x], [10.7, x + 0.5], [10.7, x + 1.4], [9.75, x + 1.6], [9.75, x + 16.], [0., x + 16.]], [0., 0., z], To::Ahead);
    b.add(joint, "Brass", base);
    let hull = b.turned(&[[0., x + 15.], [9.6, x + 15.], [9.6, x + 55.], [8.6, x + 57.], [5., x + 57.], [4.4, x + 55.8], [0., x + 55.8]], [0., 0., z], To::Ahead);
    b.add(joint, "Shell", hull);
}

/// The body's back is x = 0, the barrel's line z = 0.
pub fn pump(g: &Gun, b: &mut Bench) -> Mounts {
    let l = 130. + 540. * g.length;
    let m = if g.has("longmag") { l - 46. } else { 488f64.min(l - 46.) };
    let wood = if g.grip == "polymer" { "Polymer" } else { g.hand() };
    // ---- the body: flat sides, a round back that falls to the wood, one sweep below
    let side = b.mill(&[[212., 16.6, 3.], [212., -40.6, 5.], [14., -40.6, 12.], [0., -35.4, 2.], [0., 1.4, 2.], [20., 9.6, 40.], [62., 16.6, 60.]], &[], [-HALF, HALF], 0.);
    let over = b.drawn(&[[-HALF, 16.6, 10.5], [-HALF, -40.6, 5.], [HALF, -40.6, 5.], [HALF, 16.6, 10.5]], &[], [-0.5, 212.], 1.1);
    let mut t = vec![
        // The port on the right, the pocket the bolt goes back into, and the bevel the cases leave over.
        b.mill(&rect(106., -8.6, 180., 9.4, 4.2), &[], [-30., 9.], 0.),
        b.mill(&[[98., -5., 3.], [110., -5., 3.], [110., 6., 3.], [98., 6., 3.]], &[], [-30., -HALF + 1.1], 0.),
        // The loading port, below, with its edges broken.
        b.flat(&rect(92., -11.4, 190., 11.4, 5.), &[], [-60., -29.], 0.),
        // Where the bars of the fore-end go in, and room round the barrel's foot.
        b.block([204., 12.3, LOW - 4.6], [230., 15.1, LOW + 4.6], 0.), b.block([204., -15.1, LOW - 4.6], [230., -12.3, LOW + 4.6], 0.),
        b.turned(&[[0., 209.], [12.4, 209.], [12.4, 214.], [0., 214.]], [0., 0., LOW], To::Ahead),
    ];
    // A fine step along the foot of both sides, where it was milled last; the back matted against the light.
    for y in [[HALF - 0.45, 30.], [-30., -HALF + 0.45]] { t.push(b.mill(&[[24., -36., 1.], [206., -36., 1.], [206., -45., 0.], [24., -45., 0.]], &[], y, 0.)) }
    // Two fine lines follow each side round, as the makers roll them, and the end of what lets the bolt go stands by the bow.
    if b.fine.seg > 1 { for (d, w) in [(0., 0.55), (1.5, 0.28)] {
        let o = |e: f64| vec![[200.7 - e, 5.3 - e, 3.], [200.7 - e, -31.7 + e, 3.], [18.3 + e, -31.7 + e, 5.], [9. + e, -27. + e, 3.], [9. + e, -4. - e, 4.], [28. + e, 3.4 - e, 20.], [58. + e, 5.4 - e, 20.]];
        for y in [[HALF - 0.28, 30.], [-30., -HALF + 0.28]] { t.push(cut(b.mill(&o(d), &[], y, 0.), vec![b.mill(&o(d + w), &[], [-40., 40.], 0.)])) }
    } }
    let n = if b.fine.seg > 1 { 7 } else { 0 };
    t.extend((0..n).map(|i| { let y = (i as f64 - (n - 1) as f64 / 2.) * 1.5; b.block([70., y - 0.35, 16.1], [204., y + 0.35, 20.], 0.) }));
    b.rubbed("gun", "Steel", 0.45, cut(keep(side, over), t));
    b.pins("gun", HALF, &[[40., -33., 2.9], [96., -33., 2.4]]);
    b.stamp("gun", "Mark", "12 GA.", [128., -24.6], -HALF, 2.6);
    b.stamp("gun", "Mark", "P 604 118", [74., -22.4], HALF, 2.6);
    // ---- the bolt in its port, with the claw that draws the case
    b.joint("bolt", "gun", [140., 0., 0.]);
    let bolt = b.turned(&[[0., 86.], [11.6, 86.], [12.6, 87.], [12.6, 176.4], [12., 177.], [0., 177.]], [0., 0., 0.6], To::Ahead);
    let claw = b.block([140., -30., -1.2], [178., -10.4, 4.2], 0.);
    let bolt = cut(bolt, vec![b.block([80., -30., -20.], [180., -11.9, 20.], 0.), claw, b.mill(&rect(112., 6.4, 134., 8.2, 0.8), &[], [-30., -9.], 0.)]);
    b.rubbed("bolt", "Bright", 0.55, bolt);
    let claw = b.mill(&[[141., -0.6, 1.4], [177.4, -0.6, 0.6], [177.4, 3.6, 0.6], [141., 3.6, 1.4]], &[], [-12.4, -9.], 0.5);
    b.rubbed("bolt", "Steel", 0.5, claw);
    let pin = b.turned(&[[0., -1.], [1.3, -1.], [1.3, 0.2], [0., 0.2]], [146., -12.4, 1.5], To::Right);
    b.add("bolt", "Bright", pin);
    b.joint("shell", "bolt", [178., 0., 0.]);
    shell(b, "shell", 177.4, 0.);
    // What lifts a shell out of the tube, seen in the loading port.
    let lift = b.mill(&[[92.6, -39., 2.], [170., -38., 3.], [189., -33.4, 1.], [189., -31.6, 1.], [168., -35., 3.], [92.6, -35.6, 1.]], &[], [-10.6, 10.6], 0.6);
    b.rubbed("gun", "Bright", 0.4, cut(lift, vec![b.flat(&rect(160., -4.6, 196., 4.6, 4.), &[], [-60., 0.], 0.)]));
    // ---- the plate with the trigger in it, held by the two pins, and its bow
    let plate = b.mill(&[[17., -39., 0.], [90., -39., 0.], [89., -45.4, 3.], [27., -45.4, 5.], [18., -43., 3.]], &[], [-11., 11.], 1.2);
    b.rubbed("gun", "Alloy", 0.4, plate);
    b.guard("gun", "Alloy", &[[90., -40.6, 1.], [89., -58., 12.], [76., -69.6, 16.], [52., -70.6, 18.], [30., -62., 16.], [21., -46., 8.], [19., -40.6, 1.]], &[[84.6, -45., 3.], [84., -56.6, 10.], [73., -65.4, 14.], [52., -66.4, 15.], [34.4, -58.6, 13.], [29.6, -45., 4.]], 5.6);
    b.trigger("gun", [60., -44.], 21., "curved");
    // The bolt one pushes across to make it safe, its red ring on the left.
    let safe = b.turned(&[[0., -12.], [3.4, -12.], [3.4, 12.2], [2.8, 12.8], [0., 12.8]], [80., 0., -42.2], To::Left);
    b.rubbed("gun", "Bright", 0.6, safe);
    // ---- the barrel, thin at the mouth; the tube under it, its cap, and the ring that holds the one to the other
    if matches!(g.barrel.as_str(), "plain" | "heavy") {
        let k = if g.barrel == "heavy" { 1.12 } else { 1. };
        let tube = b.turned(&[[0., 200.], [14.2, 200.], [14.2, 217.], [13.6, 218.], [13. * k, 222.], [11.9 * k, 300.], [11.2 * k, 420.], [10.9 * k, l - 0.8], [10.3 * k, l], [9.7, l - 0.2], [9.25, l - 1.], [9.25, l - 70.], [0., l - 70.]], [0.; 3], To::Ahead);
        b.rubbed("gun", "Barrel", 0.35, tube);
        let dark = b.turned(&[[0., l - 70.4], [9.2, l - 70.4], [9.2, l - 69.6], [0., l - 69.6]], [0.; 3], To::Ahead);
        b.add("gun", "Dark", dark);
    } else {
        b.barrel("gun", &Barrel { from: 200., to: l, r: 11.3, bore: 9.2, y: 0., z: 0. }, &g.barrel);
        let foot = b.turned(&[[0., 200.], [14.2, 200.], [14.2, 217.], [13.2, 219.], [0., 219.]], [0.; 3], To::Ahead);
        b.rubbed("gun", "Barrel", 0.35, foot);
    }
    let bead = b.turned(&[[0., 0.], [1.3, 0.], [1.3, 0.8], [2.1, 1.5], [2.4, 2.6], [1.9, 3.9], [0., 4.7]], [l - 7., 0., 10.4], To::Up);
    b.rubbed("gun", "Brass", 0.6, bead);
    let tube = b.turned(&[[0., 205.], [12.2, 205.], [12.2, m], [0., m]], [0., 0., LOW], To::Ahead);
    b.rubbed("gun", "Barrel", 0.5, tube);
    let ring_ = b.turned(&[[0., m - 13.], [14.2, m - 13.], [14.8, m - 12.4], [14.8, m - 0.8], [14.2, m - 0.2], [0., m - 0.2]], [0., 0., LOW], To::Ahead);
    let web = b.mill(&[[m - 13., LOW + 6., 0.], [m - 0.2, LOW + 6., 0.], [m - 0.2, -4., 0.], [m - 26., -4., 0.], [m - 26., -9., 4.], [m - 13., LOW + 15., 6.]], &[], [-5.4, 5.4], 0.9);
    b.rubbed("gun", "Barrel", 0.4, join(ring_, vec![web]));
    // Its teeth stand round the cap between two plain bands.
    let cap = b.turned(&[[0., m], [14.6, m], [15., m + 0.5], [15., m + 4.], [14.3, m + 4.6], [14.3, m + 17.], [14.7, m + 17.5], [14.4, m + 20.], [12.6, m + 23.2], [9., m + 25.4], [4.6, m + 26.4], [0., m + 26.6]], [0., 0., LOW], To::Ahead);
    b.rubbed("gun", "Steel", 0.55, cap);
    let teeth = b.knurl([m + 4.4, 0., LOW], To::Ahead, 15., 12.8, if b.fine.seg > 1 { 48 } else { 20 }, 0.6);
    b.rubbed("gun", "Steel", 0.6, teeth);
    // The next shell lies in the tube until it is one that is put in.
    b.joint("round", "gun", [250., 0., LOW]);
    shell(b, "round", 222., LOW);
    // ---- the fore-end, ribbed for the fingers, on two bars that go into the body
    b.joint("pump", "gun", [380., 0., LOW]);
    let (a, e) = (296., 462.);
    let r = |x: f64, k: f64| ring([x, LOW], 20.4 * k, 21.8 * k, 2.15, 90.);
    let body = b.loft(&through(&[r(a, 0.86), r(a + 12., 0.97), r(a + 34., 1.), r(e - 34., 1.), r(e - 12., 0.96), r(e, 0.84)], if b.fine.seg > 1 { 4 } else { 2 }), [1.6, 1.6]);
    let mut t: Vec<Shape> = vec![b.turned(&[[0., a - 20.], [12.7, a - 20.], [12.7, e + 20.], [0., e + 20.]], [0., 0., LOW], To::Ahead), b.turned(&[[0., a - 20.], [13.9, a - 20.], [13.9, e + 20.], [0., e + 20.]], [0.; 3], To::Ahead), b.block([a - 20., -40., -9.4], [e + 20., 40., 40.], 0.)];
    let n = 13;
    for i in 0..n { let x = a + 25. + i as f64 * (e - a - 50.) / (n - 1) as f64; t.push(b.turned(&[[19.3, x - 0.9], [19.3, x + 0.9], [20.4, x + 2.4], [26., x + 3.6], [26., x - 3.6], [20.4, x - 2.4], [19.3, x - 0.9]], [0., 0., LOW], To::Ahead)) }
    b.rubbed("pump", wood, 0.7, cut(body, t));
    let nut = b.turned(&[[12.4, e - 6.], [15.6, e - 6.], [15.6, e + 3.4], [15., e + 4.], [12.4, e + 4.], [12.4, e - 6.]], [0., 0., LOW], To::Ahead);
    b.rubbed("pump", "Steel", 0.4, nut);
    for s in [1., -1.] { let bar = b.block([124., s * 12.7, LOW - 4.], [a + 20., s * 14.7, LOW + 4.], 0.5); b.rubbed("pump", "Bright", 0.5, bar) }
    // ---- the stock: a wrist one closes the hand on, a comb, a butt with a pad
    let shoulder = matches!(g.stock.as_str(), "classic" | "fixed");
    let back = if shoulder {
        let k = [(1.2, 1.9, -36.4, 16.9, 5.2), (-24., -2.4, -38., 15.6, 2.7), (-54., -11.4, -47., 14.6, 2.3), (-82., -17., -60.4, 15.4, 2.2), (-108., -17.6, -65., 16.4, 2.2), (-138., -15.4, -66.6, 17.8, 2.3), (-190., -17., -79., 19.6, 2.3), (-270., -21.6, -102., 20.8, 2.4), (-344., -26., -124., 20.2, 2.5)];
        let rings = through(&k.map(|(x, hi, lo, w, s)| ring([x, (hi + lo) / 2.], (hi - lo) / 2., w, s, 90.)), if b.fine.seg > 1 { 6 } else { 3 });
        let body = b.loft(&rings, [0., 0.]);
        b.rubbed("gun", if g.grip == "polymer" { "Polymer" } else { g.hand() }, 0.6, body);
        b.butt(rings[rings.len() - 1])
    } else {
        b.handle(g, [22., -36.], 17., 98.);
        b.stock(g, 1., -16., 17., 240., 1.)
    };
    let hold = if shoulder { [-70., 0., -36.] } else { [8., 0., -76.] };
    b.point("grip_main", "gun", hold);
    b.point("grip_off", "pump", [(a + e) / 2., 0., LOW - 21.]);
    b.point("muzzle", "gun", [l, 0., 0.]);
    b.point("eject", "gun", [142., -17., 2.]);
    b.bump([0., -17., -46.], [212., 17., 17.], 0.);
    b.bump([212., -15., -43.], [m, 15., 14.], 0.);
    b.bump([a, -22., -48.], [e, 22., -8.], 0.);
    b.bump([m, -12., -12.], [l, 12., 15.], 0.);
    if g.stock != "none" { b.bump([-360., -20., -122.], [0., 20., -4.], -6.) }
    Mounts { hold, sight: Some(("gun", [[60., 190.], [16.6, 0.]])), muzzle: ("gun", [l, 0.], 11.), under: None, side: None, sling: Some([[m - 6., 0., LOW - 15.], back]) }
}

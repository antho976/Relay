//! What things are kept in: shelves with their books, wardrobes, cabinets, chests of drawers, lockers and chests,
//! with doors that turn on their hinges and drawers that come out.

use super::seat::{fielded, shaped};
use super::shop::{at, cut8, rr, turned, Mover, Pad, Shop};
use super::table::{drawer, pull};
use super::{case, Piece};
use crate::world::kit::Cut;
use relay_mesh::math::D3;
use std::f64::consts::{PI, TAU};

pub const SHELVES: [&str; 3] = ["bookcase", "wall", "rack"];
pub const CUPBOARDS: [&str; 5] = ["wardrobe", "cabinet", "drawers", "locker", "chest"];

pub fn usual(what: &str, kind: &str, style: &str) -> D3 {
    match (what, kind, style) {
        ("shelf", "wall", _) => [1.10, 0.24, 0.40],
        ("shelf", "rack", _) => [1.20, 0.45, 1.80],
        ("shelf", _, "medieval") => [1.20, 0.36, 2.00],
        ("shelf", ..) => [1.10, 0.34, 1.95],
        (_, "wardrobe", _) => [1.20, 0.60, 2.05],
        (_, "cabinet", "medieval") => [1.40, 0.52, 1.50],
        (_, "cabinet", _) => [1.60, 0.45, 0.78],
        (_, "drawers", _) => [0.95, 0.48, 0.92],
        (_, "locker", _) => [0.80, 0.50, 1.85],
        _ => [1.05, 0.52, 0.58],
    }
}

pub fn store(s: &mut Shop, p: &Piece) {
    match (p.what.as_str(), p.kind.as_str()) {
        ("shelf", "wall") => { let back = -p.size[1] / 2.; s.on(at([0., back, 0.]), |s| wall_shelf(s, p)) }
        ("shelf", "rack") => rack(s, p),
        ("shelf", _) => bookcase(s, p),
        (_, "wardrobe") => wardrobe(s, p),
        (_, "drawers") => drawers(s, p),
        (_, "locker") => locker(s, p),
        (_, "chest") => chest(s, p),
        _ => cabinet(s, p),
    }
}

fn stuff(style: &str) -> &'static str { match style { "worn" => "Painted", "scifi" => "Panel", _ => "Wood" } }

/// What stands on a shelf besides books: a jar, a box, a bowl or a lying pile.
fn things(s: &mut Shop, x: f64, y: f64, z: f64, most: f64, style: &str) {
    if s.level() > 1 { return }
    if style == "scifi" { case::stores(s, x, y, z, most); return }
    let which = s.w.d.below(4);
    let k = s.w.d.from(0.85, 1.15) * (most / 0.30).min(1.);
    s.on(at([x, y, z + 0.0004]), |s| match (style, which) {
        (_, 0) => { s.turned("Clay", &[[0.034 * k, 0.], [0.040 * k, 0.006], [0.062 * k, 0.05 * k], [0.068 * k, 0.09 * k], [0.058 * k, 0.135 * k], [0.036 * k, 0.165 * k], [0.034 * k, 0.178 * k], [0.044 * k, 0.190 * k], [0.043 * k, 0.194 * k], [0.032 * k, 0.186 * k], [0.028 * k, 0.17 * k], [0., 0.165 * k]], 32) }
        (_, 1) => { let (w, d, h) = (0.20 * k, 0.14 * k, 0.10 * k); s.board("Trim", [-w / 2., -d / 2., 0.], [w / 2., d / 2., h * 0.68]); s.board("Trim", [-w / 2. - 0.003, -d / 2. - 0.003, h * 0.69], [w / 2. + 0.003, d / 2. + 0.003, h]); s.soft_box("Brass", [-0.012, -d / 2. - 0.006, h * 0.52], [0.012, -d / 2., h * 0.82], 0.003, 0.0015) }
        (_, 2) => { s.turned("Clay", &[[0.030 * k, 0.], [0.033 * k, 0.008], [0.030 * k, 0.012], [0.060 * k, 0.035 * k], [0.090 * k, 0.075 * k], [0.092 * k, 0.078 * k], [0.086 * k, 0.076 * k], [0.055 * k, 0.040 * k], [0., 0.026 * k]], 36) }
        _ => { let mut z = 0.; for i in 0..3 { let (t, d, h) = (s.w.d.from(0.020, 0.036), 0.15 + 0.01 * (2 - i) as f64, 0.20 + 0.014 * (2 - i) as f64); let a = s.w.d.from(-14., 14.); s.on(turned([0., 0., z], [0., 0., a]), |s| s.on(turned([0., 0., 0.], [0., 90., 0.]), |s| s.on(at([-t, -d / 2., 0.]), |s| s.on(at([0., 0., -h / 2.]), |s| s.book(t, d, h))))); z += t + 0.0006 } }
    });
}

/// Fills a shelf: runs of books with a gap or a thing here and there.
#[allow(clippy::too_many_arguments)]
fn fill(s: &mut Shop, x0: f64, x1: f64, y: f64, z: f64, most: f64, deep: f64, p: &Piece) {
    if p.fill <= 0. { return }
    let books = p.style != "scifi" && p.kind != "rack";
    let mut x = x0 + 0.004;
    while x < x1 - 0.10 {
        let run = s.w.d.from(0.22, 0.46).min(x1 - x);
        let neat = p.style == "modern";
        let roll = s.w.d.next();
        if roll > p.fill { x += run * 0.6; continue }
        if books && s.w.d.next() < 0.74 { let full = if neat || x + run >= x1 - 0.12 && p.fill > 0.85 { 1. } else { s.w.d.from(0.80, 0.99) }; s.books(x, x + run, y, z, most, deep, full); x += run + 0.006; if neat && x < x1 - 0.12 { bookend(s, x - 0.004, y, z, deep); x += 0.012 } } else { if x + 0.235 > x1 { break; }
                if most > 0.12 { things(s, x + 0.11, y + deep * 0.45, z, most, &p.style) } x += 0.23 }
    }
}

/// A bent plate that keeps a row of books up, its foot under them.
fn bookend(s: &mut Shop, x: f64, y: f64, z: f64, deep: f64) {
    if s.level() > 1 { return }
    let o = rr(0.11, 0.15, 0.012, 4);
    s.on(turned([x, y + deep * 0.42, z + 0.0755], [90., 0., 90.]), |s| s.plate("Dark", &o, 0., 0.0026, 0.0006, 0.0006));
    s.board("Dark", [x + 0.001, y + deep * 0.42 - 0.050, z + 0.0002], [x + 0.055, y + deep * 0.42 + 0.050, z + 0.0020]);
}

fn bookcase(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    let m = stuff(&p.style);
    let n = if p.n > 0 { p.n as usize } else { ((h - 0.1) / 0.36).round().max(1.) as usize };
    match p.style.as_str() {
        "medieval" => {
            let t = 0.036;
            for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-x, -x + t) } else { (x - t, x) }; s.boards(m, [a, -y, 0.], [b, y, h - 0.05], 1, 2, 0.002, 0.) }
            s.boards(m, [-x + t, y - 0.018, 0.08], [x - t, y - 0.004, h - 0.05], 0, 6, 0.004, 0.);
            s.board(m, [-x + t, y - 0.0045, 0.08], [x - t, y - 0.001, h - 0.05]);
            // A cornice in three steps.
            for (k, (o, z0, z1)) in [(0.010, h - 0.066, h - 0.045), (0.026, h - 0.045, h - 0.022), (0.042, h - 0.022, h)].into_iter().enumerate() { let _ = k; s.soft_box(m, [-x - o, -y - o, z0], [x + o, y, z1], 0.002, 0.005) }
            shaped(s, m, -x + t, x - t, -y + 0.004, 0.020, &|q| 0.055 * (PI * q).sin().powf(0.4) - 0.0 , &|_| 0.095);
            shaped(s, m, -x + t, x - t, -y + 0.004, 0.018, &|q| h - 0.12 + 0.045 * ((3. * PI * q).sin().abs()).powf(0.7), &|_| h - 0.064);
            for k in 0..n {
                let z = 0.095 + (h - 0.17) * k as f64 / n as f64;
                s.boards(m, [-x + t - 0.001, -y + 0.008, z], [x - t + 0.001, y - 0.018, z + 0.028], 1, 2, 0.002, 0.);
                // Its tenons come through the sides, with a peg in each.
                for sx in [-1., 1.] { for yy in [-y * 0.5, y * 0.4] { s.board("Trim", [sx * (x + 0.006) - 0.009, yy - 0.028, z + 0.002], [sx * (x + 0.006) + 0.009, yy + 0.028, z + 0.026]) } }
                fill(s, -x + t + 0.004, x - t - 0.004, -y + 0.045, z + 0.028, (h - 0.17) / n as f64 - 0.05, d - 0.10, p);
            }
        }
        "modern" => {
            // A steel ladder at each side, thick shelves let in, a bay here and there closed.
            let r = 0.020;
            for sx in [-1., 1.] { for sy in [-1., 1.] { s.soft_box("Steel", [sx * (x - r / 2.) - r / 2., sy * (y - r / 2.) - r / 2., 0.], [sx * (x - r / 2.) + r / 2., sy * (y - r / 2.) + r / 2., h], 0.002, 0.0015) } for k in 0..=n { let z = 0.06 + (h - 0.08) * k as f64 / n as f64; s.soft_box("Steel", [sx * (x - r / 2.) - r / 2., -y + r, z - 0.026], [sx * (x - r / 2.) + r / 2., y - r, z - 0.006], 0.001, 0.001) } }
            for k in 0..=n {
                let z = 0.06 + (h - 0.08) * k as f64 / n as f64;
                s.soft_box(m, [-x + r + 0.001, -y + 0.004, z - 0.028], [x - r - 0.001, y - 0.004, z], 0.002, 0.0015);
                if k == n { break }
                let up = (h - 0.08) / n as f64;
                let (mut a, mut b) = (-x + r + 0.004, x - r - 0.004);
                if k % 2 == 1 { let u = x * 0.18; s.soft_box(m, [u, -y + 0.014, z], [u + 0.018, y - 0.004, z + up - 0.028], 0.001, 0.001); if k == 1 { s.board(m, [u + 0.018, y - 0.014, z], [b, y - 0.006, z + up - 0.028]); let (q, e) = (u + 0.019, b - 0.001); door(s, "Door".into(), m, [q, e], [z + 0.002, z + up - 0.030], -y + 0.014, 1., "modern"); b = u } } else if k > 0 { let u = -x * 0.30; s.soft_box(m, [u - 0.018, -y + 0.014, z], [u, y - 0.004, z + up - 0.028], 0.001, 0.001); fill(s, a, u - 0.02, -y + 0.05, z, up - 0.05, d - 0.09, p); a = u + 0.004 }
                fill(s, a, b, -y + 0.05, z, up - 0.05, d - 0.09, p);
            }
            for sx in [-1., 1.] { s.bar("Steel", &[[-sx * (x - r), y - 0.006, 0.07], [0., y - 0.006, h * 0.5], [sx * (x - r), y - 0.006, h - 0.06]], 0.003, 8) }
        }
        "worn" => {
            // Painted deal, a shelf down at one end.
            let t = 0.022;
            for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-x, -x + t) } else { (x - t, x) }; s.board(m, [a, -y, 0.], [b, y, h - t]) }
            s.soft_box(m, [-x - 0.014, -y - 0.014, h - t], [x + 0.014, y, h], 0.003, 0.005);
            s.board(m, [-x + t, -y + 0.004, 0.], [x - t, -y + 0.022, 0.085]);
            for k in 0..7 { if k == 4 { continue } let (a, b) = (-x + t + (w - 2. * t) * k as f64 / 7., -x + t + (w - 2. * t) * (k + 1) as f64 / 7.); let o = if k % 2 == 0 { 0.006 } else { 0. }; s.board(m, [a + 0.0015 - o, y - 0.014 + o, 0.05], [b - 0.0015 + o, y - 0.008 + o, h - t]) }
            for k in 0..n {
                let z = 0.085 + (h - 0.12) * k as f64 / n as f64;
                let up = (h - 0.12) / n as f64;
                let down = k == n - 2 && n > 2;
                let tip = if down { 7.5 } else { 0. };
                s.on(turned([-x + t, 0., z], [0., tip, 0.]), |s| { s.board(m, [0.001, -y + 0.004, 0.], [w - 2. * t - 0.001 - if down { 0.012 } else { 0. }, y - 0.012, 0.020]) });
                for sx in [-1., 1.] { if !(down && sx > 0.) { let u = sx * (x - t - 0.009); s.board(m, [u - 0.009, -y + 0.02, z - 0.020], [u + 0.009, y - 0.02, z - 0.0005]) } }
                if n > 2 && k + 3 == n {
                    // Under the one that fell: books as far as they had room, and what slid down lies in a pile.
                    let mid = -0.02;
                    fill(s, -x + t + 0.004, mid, -y + 0.05, z + 0.020, up - 0.05 - (mid + x - t) * 7.5f64.to_radians().tan(), d - 0.09, p);
                    if p.fill > 0. && s.level() < 2 { let mut q = z + 0.0204; for i in 0..2 { let (t, d, h) = (s.w.d.from(0.024, 0.034), 0.155, 0.21); let a = s.w.d.from(-16., 16.); s.on(turned([x * 0.52 + 0.012 * f64::from(i), -0.01, q], [0., 0., a]), |s| s.on(turned([0., 0., 0.], [0., 90., 0.]), |s| s.on(at([-t, -d / 2., -h / 2.]), |s| s.book(t, d, h)))); q += t + 0.0006 } }
                } else if !down { fill(s, -x + t + 0.004, x - t - 0.004, -y + 0.05, z + 0.020, up - 0.05, d - 0.09, p) }
            }
        }
        _ => {
            // Bays let into a shell, lit from above.
            let t = 0.05;
            let o = cut8(w, h, 0.07);
            let back: Vec<[f64; 2]> = o.iter().map(|q| [q[0], q[1] + h / 2.]).collect();
            s.on(turned([0., y - 0.02, 0.], [90., 0., 0.]), |s| s.plate("Panel2", &back, -0.02, 0.012, 0.002, 0.002));
            for sx in [-1., 1.] { let side: Vec<[f64; 2]> = vec![[-y + 0.03, 0.], [y - 0.02, 0.], [y - 0.02, h], [-y + 0.05, h], [-y, h - 0.05], [-y, 0.08]]; s.on(turned([if sx < 0. { -x } else { x - t }, 0., 0.], [90., 0., 90.]), |s| s.plate(m, &side, 0., t, 0.008, 0.008)); for z in [0.13, h - 0.13] { s.on(turned([sx * (x - t / 2.), -y, z], [90., 0., 0.]), |s| s.turned("Steel", &[[0.009, 0.], [0.009, 0.003], [0.0075, 0.0045], [0.0045, 0.0045], [0.0045, 0.0015]], 6)) } }
            for k in 0..=n {
                let z = 0.075 + (h - 0.13) * k as f64 / n as f64;
                s.soft_box(m, [-x + t - 0.001, -y + 0.012, z - 0.022], [x - t + 0.001, y - 0.020, z], 0.002, 0.004);
                if k > 0 { s.soft_box("Glow", [-x + t + 0.05, -y + 0.040, z - 0.0255], [x - t - 0.05, -y + 0.052, z - 0.0215], 0., 0.) }
                if k < n { fill(s, -x + t + 0.03, x - t - 0.03, -y + 0.07, z, (h - 0.13) / n as f64 - 0.06, d - 0.13, p) }
            }
            s.board("Dark", [-x + t, -y + 0.05, 0.], [x - t, y - 0.02, 0.055]);
        }
    }
}

fn wall_shelf(s: &mut Shop, p: &Piece) {
    // It hangs on a wall at y = 0 with its foot at z = 0.
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    let m = stuff(&p.style);
    let t = if p.style == "medieval" { 0.036 } else { 0.026 };
    let z = h * 0.45;
    if p.style == "scifi" {
        s.plate("Panel", &cut8(w, d, 0.03), z, z + t, 0.005, 0.005);
        s.soft_box("Glow", [-x + 0.06, y - 0.020, z - 0.003], [x - 0.06, y - 0.010, z + 0.001], 0., 0.);
    } else { s.boards(m, [-x, -y, z], [x, y, z + t], 1, if p.style == "medieval" { 2 } else { 1 }, 0.002, 0.) }
    for sx in [-1., 1.] {
        let u = sx * (x - 0.15);
        match p.style.as_str() {
            "medieval" => { let o: Vec<[f64; 2]> = vec![[y, z], [y, 0.], [y - 0.034, 0.012], [y - 0.05, z * 0.38], [y - 0.09, z * 0.62], [-y + 0.045, z - 0.036], [-y + 0.03, z]]; s.on(turned([u - 0.018, 0., 0.], [90., 0., 90.]), |s| s.plate(m, &o, 0., 0.036, 0.004, 0.004)) }
            "worn" => { s.limb("Iron", &[[u, y - 0.003, 0.02], [u, y - 0.003, z - 0.002]], &[[0.024, 0.005]; 2], 0.2, [0., 1., 0.]); s.limb("Iron", &[[u, y - 0.004, z - 0.003], [u, -y + 0.03, z - 0.003]], &[[0.024, 0.005]; 2], 0.2, [0., 0., 1.]); s.limb("Iron", &[[u, y - 0.008, 0.045], [u, 0.01, 0.055], [u, -y + 0.055, z - 0.010]], &[[0.012, 0.006]; 3], 0.4, [1., 0., 0.]) }
            "scifi" => s.soft_box("Dark", [u - 0.02, -y + 0.05, z - 0.035], [u + 0.02, y, z + 0.001], 0.004, 0.004),
            _ => { s.bar("Brass", &[[u, y - 0.004, z - 0.10], [u, y - 0.02, z - 0.11], [u, -y + 0.05, z - 0.03], [u, -y + 0.035, z - 0.004]], 0.005, 12) }
        }
    }
    fill(s, -x + 0.02, x - 0.02, -y + 0.035, z + t, h - z - t, d - 0.05, p);
}

fn rack(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    let n = if p.n > 0 { p.n as usize } else { 4 };
    if p.style == "medieval" {
        let l = 0.055;
        for sx in [-1., 1.] { for sy in [-1., 1.] { s.block("Wood", [sx * (x - l / 2.) - l / 2., sy * (y - l / 2.) - l / 2., 0.], [sx * (x - l / 2.) + l / 2., sy * (y - l / 2.) + l / 2., h], &Cut { bevel: 0.006, rough: 0.002, ..s.cut }) } }
        for k in 0..n { let z = 0.18 + (h - 0.30) * k as f64 / (n - 1).max(1) as f64; for sx in [-1., 1.] { s.board("Wood", [sx * (x - l / 2.) - 0.016, -y + l, z - 0.07], [sx * (x - l / 2.) + 0.016, y - l, z]) } for sy in [-1., 1.] { s.board("Wood", [-x + l, sy * (y - l / 2.) - 0.014, z - 0.06], [x - l, sy * (y - l / 2.) + 0.014, z]) } s.boards("Wood", [-x + 0.01, -y + 0.004, z], [x - 0.01, y - 0.004, z + 0.026], 1, 3, 0.006, 0.004); fill(s, -x + l + 0.03, x - l - 0.03, -y + 0.09, z + 0.026, 0.30, d - 0.16, p) }
        return;
    }
    // Slotted angle and pressed shelves, bolted.
    let m = if p.style == "worn" { "Iron" } else { "Steel" };
    for sx in [-1., 1.] { for sy in [-1., 1.] { let (a, b) = (sx * x, sy * y); let t = 0.0026; s.board(m, [a.min(a - sx * 0.036), b.min(b - sy * t), 0.], [a.max(a - sx * 0.036), b.max(b - sy * t), h]); s.board(m, [a.min(a - sx * t), b.min(b - sy * 0.036), 0.], [a.max(a - sx * t), b.max(b - sy * 0.036), h]) } }
    for k in 0..n {
        let z = 0.12 + (h - 0.16) * k as f64 / (n - 1).max(1) as f64;
        let f = 0.0035;
        s.soft_box(m, [-x + f, -y + f, z - 0.002], [x - f, y - f, z], 0.001, 0.0006);
        for sy in [-1., 1.] { s.board(m, [-x + f, sy * (y - f - 0.001) - 0.001, z - 0.032], [x - f, sy * (y - f - 0.001) + 0.001, z - 0.001]); for sx in [-1., 1.] { s.on(turned([sx * (x - 0.019), sy * y, z - 0.016], [if sy < 0. { 90. } else { -90. }, 0., 0.]), |s| s.turned("Steel", &[[0.0085, 0.], [0.0085, 0.004], [0.007, 0.0055]], 6)) } }
        for sx in [-1., 1.] { s.board(m, [sx * (x - f - 0.001) - 0.001, -y + f, z - 0.032], [sx * (x - f - 0.001) + 0.001, y - f, z - 0.001]) }
        if k + 1 < n { fill(s, -x + 0.05, x - 0.05, -y + 0.05, z, (h - 0.16) / (n - 1) as f64 - 0.07, d - 0.10, p) }
    }
}

/// A panel let into a frame whose front is at `y`: a bead round it, a step, then its field raised.
fn panel(s: &mut Shop, mat: &'static str, lo: [f64; 2], hi: [f64; 2], y: f64) {
    if s.level() > 0 { fielded(s, mat, lo, hi, y + 0.010, 0.010); return }
    let r = 0.009;
    let ring = |by: f64, y: f64| -> Vec<D3> { vec![[lo[0] + by, y, lo[1] + by], [hi[0] - by, y, lo[1] + by], [hi[0] - by, y, hi[1] - by], [lo[0] + by, y, hi[1] - by]] };
    let e = ((hi[0] - lo[0]).min(hi[1] - lo[1]) * 0.15).min(0.042);
    s.shell(mat, &[ring(-0.002, y + 0.021), ring(-0.002, y + 0.004), ring(r * 0.4, y + 0.003), ring(r, y + 0.007), ring(r + 0.001, y + 0.0165), ring(r + e, y + 0.0095), ring(r + e + 0.0012, y + 0.0045), ring(r + e + 0.006, y + 0.0040)]);
}

/// A door over x and z whose front is at `y`, hinged at its left (`side` 1: its right).
#[allow(clippy::too_many_arguments)]
pub fn door(s: &mut Shop, name: String, mat: &'static str, x: [f64; 2], z: [f64; 2], y: f64, side: f64, how: &str) {
    let hinge = if side < 0. { x[0] } else { x[1] };
    let m = Mover { name, at: [hinge, y, z[0]], axis: [0., 0., -side.signum() * -1.], slides: false, most: 105. };
    let (w, h) = (x[1] - x[0], z[1] - z[0]);
    let (c, zc) = ((x[0] + x[1]) / 2., (z[0] + z[1]) / 2.);
    let far = if side < 0. { x[1] } else { x[0] };
    let toward = if side < 0. { -1. } else { 1. };
    s.moves(m, |s| match how {
        "old" => {
            let r = (w * 0.17).clamp(0.045, 0.085);
            let t = 0.026;
            s.framed(mat, [x[0], z[0]], [x[1], z[1]], y, t, r);
            let n = if h > 1.3 { 2 } else { 1 };
            if n == 2 { let zz = z[0] + h * 0.46; s.board(mat, [x[0] + r, y + 0.001, zz - r / 2.], [x[1] - r, y + t - 0.001, zz + r / 2.]); panel(s, mat, [x[0] + r, z[0] + r], [x[1] - r, zz - r / 2.], y); panel(s, mat, [x[0] + r, zz + r / 2.], [x[1] - r, z[1] - r], y) } else { panel(s, mat, [x[0] + r, z[0] + r], [x[1] - r, z[1] - r], y) }
            // Straps of iron with a point at their end, nailed on.
            for zz in [z[0] + r * 0.5, z[1] - r * 0.5] {
                let l = w * 0.52;
                let q = |a: f64, b: f64| -> [f64; 2] { [hinge - toward * a, b] };
                let mut o: Vec<[f64; 2]> = vec![q(0., -0.017), q(l * 0.70, -0.010), q(l * 0.78, -0.020), q(l * 0.86, -0.014), q(l, 0.), q(l * 0.86, 0.014), q(l * 0.78, 0.020), q(l * 0.70, 0.010), q(0., 0.017)];
                if toward > 0. { o.reverse() }
                s.on(turned([0., y, zz], [90., 0., 0.]), |s| s.plate("Iron", &o, 0., 0.0035, 0.001, 0.));
                for a in [0.10, 0.38, 0.62, 0.84] { s.stud("Iron", [hinge - toward * l * a, y - 0.0035, zz], [0., -1., 0.], 0.0055, 0.004) }
                s.on(at([hinge, y - 0.004, zz - 0.022]), |s| s.turned("Iron", &[[0.0075, 0.], [0.0082, 0.002], [0.0082, 0.042], [0.0075, 0.044]], 12));
            }
            s.on(at([far + toward * r * 0.5, 0., 0.]), |s| pull(s, "old", 0., y, zc, 0.1));
        }
        "worn" => {
            let r = 0.060;
            s.framed(mat, [x[0], z[0]], [x[1], z[1]], y, 0.020, r);
            s.board(mat, [x[0] + r - 0.002, y + 0.009, z[0] + r - 0.002], [x[1] - r + 0.002, y + 0.016, z[1] - r + 0.002]);
            s.on(turned([far + toward * 0.030, y, zc], [90., 0., 0.]), |s| s.turned("Iron", &[[0.009, 0.], [0.0065, 0.004], [0.0065, 0.012], [0.015, 0.018], [0.0165, 0.024], [0.012, 0.029], [0., 0.031]], 18));
            for zz in [z[0] + 0.09, z[1] - 0.09] { s.on(at([hinge, y - 0.002, zz - 0.03]), |s| s.turned("Iron", &[[0.0045, 0.], [0.005, 0.002], [0.005, 0.058], [0.0045, 0.060]], 10)) }
        }
        "scifi" if h > 1.2 => {
            s.on(turned([c, y, zc], [90., 0., 0.]), |s| case::locker_door(s, mat, w, h, toward));
            s.on(turned([far + toward * 0.045, y, zc], [90., 0., 0.]), |s| { s.plate("Dark", &cut8(0.034, 0.26, 0.01), 0., 0.006, 0.0015, 0.); s.plate("Glow", &rr(0.004, 0.18, 0.0015, 2), 0.006, 0.0072, 0., 0.) });
            for zz in [z[0] + 0.16, zc, z[1] - 0.16] { s.on(at([hinge - toward * 0.004, y - 0.006, zz - 0.035]), |s| s.turned("Steel", &[[0.0080, 0.], [0.0090, 0.002], [0.0090, 0.068], [0.0080, 0.070]], 14)) }
        }
        "reeded" => {
            case::reeded(s, mat, x, z, y);
            // A long bar to take hold of, on two short feet.
            let u = far + toward * 0.015;
            s.bar("Brass", &[[u, y - 0.026, zc - 0.21], [u, y - 0.026, zc], [u, y - 0.026, zc + 0.21]], 0.0055, 12);
            for q in [-0.17, 0.17] { s.on(turned([u, y, zc + q], [90., 0., 0.]), |s| s.turned("Brass", &[[0.0070, 0.], [0.0070, 0.0012], [0.0042, 0.003], [0.0042, 0.024]], 12)) }
        }
        "scifi" => {
            let o = cut8(w, h, (w * 0.10).min(0.045));
            s.on(turned([c, y, zc], [90., 0., 0.]), |s| { s.plate("Panel2", &rr(w, h, 0.001, 1), -0.026, -0.0125, 0.001, 0.); s.plate(mat, &o, -0.0125, 0., 0.006, 0.); let q = cut8(w - 0.07, h - 0.09, (w * 0.08).min(0.035)); s.plate(mat, &q, -0.004, 0.0045, 0.002, 0.); });
            s.on(turned([far + toward * 0.075, y - 0.0045, zc], [90., 0., 0.]), |s| { s.plate("Dark", &cut8(0.034, 0.17, 0.01), 0., 0.004, 0.0015, 0.); s.plate("Glow", &rr(0.004, 0.10, 0.0015, 2), 0.004, 0.0052, 0., 0.) });
        }
        _ => {
            let o = rr(w, h, 0.0015, 1);
            s.on(turned([c, y, zc], [90., 0., 0.]), |s| s.plate(mat, &o, -0.019, 0., 0.0014, 0.001));
            if h > 0.75 {
                let u = far + toward * 0.045;
                let (a, b) = (zc - 0.19, zc + 0.19);
                s.bar("Brass", &[[u, y - 0.030, a], [u, y - 0.030, zc], [u, y - 0.030, b]], 0.0060, 14);
                for q in [a + 0.035, b - 0.035] { s.on(turned([u, y, q], [90., 0., 0.]), |s| s.turned("Brass", &[[0.0075, 0.], [0.0075, 0.0012], [0.0045, 0.003], [0.0045, 0.028]], 14)) }
            } else { s.on(turned([far + toward * 0.030, y, zc], [90., 0., 0.]), |s| s.turned("Brass", &[[0.0085, 0.], [0.0085, 0.0015], [0.005, 0.003], [0.005, 0.014], [0.0105, 0.018], [0.0115, 0.022], [0.0085, 0.0255], [0., 0.026]], 20)) }
        }
    });
}

fn how(style: &str) -> &str { if style == "medieval" { "old" } else { style } }

fn wardrobe(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    let m = stuff(&p.style);
    let h0 = how(&p.style).to_string();
    let t = match p.style.as_str() { "medieval" => 0.030, "scifi" => 0.030, _ => 0.020 };
    let (z0, z1) = match p.style.as_str() { "medieval" => (0.13, h - 0.085), "modern" => (0.085, h - 0.022), "worn" => (0.10, h - 0.05), _ => (0.075, h - 0.03) };
    // The case: sides, floor, back, a shelf for hats and a rail for hangers.
    for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-x, -x + t) } else { (x - t, x) }; if p.style == "medieval" { s.boards(m, [a, -y + 0.03, z0], [b, y, z1], 1, 2, 0.002, 0.) } else { s.board(m, [a, -y + 0.022, z0], [b, y, z1]) } }
    s.board(m, [-x + t, -y + 0.024, z0], [x - t, y - 0.012, z0 + t]);
    s.boards(m, [-x + t, y - 0.014, z0], [x - t, y - 0.004, z1], 0, if p.style == "medieval" { 7 } else { 1 }, 0.003, 0.);
    s.board(m, [-x + t, y - 0.0045, z0], [x - t, y - 0.001, z1]);
    s.board(m, [-x + t, -y + 0.05, z1 - 0.30], [x - t, y - 0.014, z1 - 0.28]);
    s.bar(if p.style == "medieval" { "Wood" } else { "Steel" }, &[[-x + t, 0.02, z1 - 0.36], [0., 0.02, z1 - 0.36], [x - t, 0.02, z1 - 0.36]], 0.0125, 14);
    let mut doors = [z0 + 0.004, z1 - 0.004];
    match p.style.as_str() {
        "medieval" => {
            for (o, a, b) in [(0.012, z1, z1 + 0.022), (0.030, z1 + 0.022, z1 + 0.052), (0.048, z1 + 0.052, h)] { s.soft_box(m, [-x - o, -y - o, a], [x + o, y, b], 0.002, 0.006) }
            s.soft_box(m, [-x - 0.016, -y - 0.010, z0 - 0.045], [x + 0.016, y, z0], 0.002, 0.006);
            for sx in [-1., 1.] { for sy in [-1., 1.] { s.on(at([sx * (x - 0.05), sy * (y - 0.055), 0.]), |s| s.turned(m, &[[0.028, 0.], [0.040, 0.012], [0.044, 0.035], [0.036, 0.058], [0.026, 0.068], [0.036, 0.075], [0.036, z0 - 0.044]], 24)) } }
            for u in [-x + 0.02, 0., x - 0.02] { s.block(m, [u - 0.024, -y - 0.004, z0], [u + 0.024, -y + 0.030, z1], &Cut { bevel: 0.004, ..s.cut }) }
            for (k, (a, b, side)) in [(-x + 0.046, -0.026, -1.), (0.026, x - 0.046, 1.)].into_iter().enumerate() { door(s, format!("Door{}", ["L", "R"][k]), m, [a, b], [z0 + 0.004, z1 - 0.004], -y, side, &h0) }
            return;
        }
        "modern" => {
            // The case stands proud round its doors, on a plinth set back.
            s.soft_box("Dark", [-x + 0.03, -y + 0.055, 0.], [x - 0.03, y - 0.02, z0 + 0.001], 0.002, 0.001);
            s.soft_box(m, [-x, -y - 0.006, z1], [x, y, h], 0.002, 0.002);
            s.soft_box(m, [-x, -y - 0.006, z0 - 0.022], [x, y, z0], 0.002, 0.002);
            for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-x, -x + t) } else { (x - t, x) }; s.board(m, [a, -y - 0.006, z0], [b, -y + 0.023, z1]) }
        }
        "worn" => {
            s.soft_box(m, [-x - 0.020, -y - 0.012, z1], [x + 0.020, y, z1 + 0.022], 0.002, 0.006);
            shaped(s, m, -x - 0.006, x + 0.006, -y + 0.004, 0.020, &|_| z1 + 0.022, &|q| z1 + 0.030 + 0.045 * (PI * q).sin().powi(3));
            s.board(m, [-x + 0.02, -y + 0.026, 0.], [x - 0.02, -y + 0.044, z0]);
            for sx in [-1., 1.] { s.board(m, [sx * (x - 0.011) - 0.010, -y + 0.026, 0.], [sx * (x - 0.011) + 0.010, y, z0]) }
            // A deep drawer under its doors.
            doors[0] = z0 + 0.25;
            s.board(m, [-x + t, -y + 0.024, z0 + 0.226], [x - t, y - 0.02, z0 + 0.244]);
            drawer(s, "Drawer".into(), m, [-x + 0.004, x - 0.004], [z0 + 0.012, z0 + 0.236], -y + 0.022, d - 0.10, "worn");
        }
        _ => {
            s.soft_box("Dark", [-x + 0.03, -y + 0.05, 0.], [x - 0.03, y - 0.03, z0], 0.004, 0.002);
            s.soft_box(m, [-x, -y + 0.015, z1], [x, y, h], 0.004, 0.006);
            s.soft_box("Glow", [-x + 0.08, -y + 0.012, z1 + 0.012], [x - 0.08, -y + 0.016, z1 + 0.018], 0., 0.);
            s.soft_box("Glow", [-x + t + 0.05, -y + 0.06, z1 - 0.004], [x - t - 0.05, -y + 0.075, z1], 0., 0.);
        }
    }
    let gap = 0.002;
    let y0 = if p.style == "scifi" { -y } else { -y + 0.002 };
    let inn = if p.style == "modern" { t } else { 0. };
    for (k, (a, b, side)) in [(-x + gap + inn, -gap, -1.), (gap, x - gap - inn, 1.)].into_iter().enumerate() { door(s, format!("Door{}", ["L", "R"][k]), m, [a, b], doors, y0, side, if p.style == "modern" { "reeded" } else { &h0 }) }
}

fn cabinet(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    let m = stuff(&p.style);
    if p.style == "medieval" {
        // A dresser: doors below, plates on a rack above.
        let l = 0.055;
        let deck = 0.86f64.min(h * 0.6);
        for sx in [-1., 1.] { for sy in [-1., 1.] { let top = if sy > 0. { h - 0.03 } else { deck - 0.032 }; s.block(m, [sx * (x - l / 2.) - l / 2., sy * (y - l / 2.) - l / 2., 0.], [sx * (x - l / 2.) + l / 2., sy * (y - l / 2.) + l / 2., top], &Cut { bevel: 0.005, ..s.cut }) } }
        s.boards(m, [-x - 0.02, -y - 0.022, deck - 0.032], [x + 0.02, y, deck], 1, 3, 0.002, 0.002);
        for (z0, z1) in [(0.10, 0.16), (deck - 0.195, deck - 0.165), (deck - 0.045, deck - 0.032)] { s.board(m, [-x + l, -y + 0.006, z0], [x - l, -y + 0.040, z1]) }
        for sx in [-1., 1.] { s.board(m, [sx * (x - l / 2.) - 0.010, -y + l, 0.12], [sx * (x - l / 2.) + 0.010, y - l, deck - 0.032]) }
        s.boards(m, [-x + l, y - 0.032, 0.12], [x - l, y - 0.018, deck - 0.03], 0, 8, 0.003, 0.);
        s.boards(m, [-x + l * 0.5, -y + 0.03, 0.135], [x - l * 0.5, y - 0.03, 0.158], 1, 3, 0.002, 0.);
        s.board(m, [-0.024, -y + 0.004, 0.158], [0.024, -y + 0.040, deck - 0.044]);
        for (k, (a, b, side)) in [(-x + l + 0.003, -0.027, -1.), (0.027, x - l - 0.003, 1.)].into_iter().enumerate() {
            door(s, format!("Door{}", ["L", "R"][k]), m, [a, b], [0.163, deck - 0.198], -y + 0.004, side, "old");
            drawer(s, format!("Drawer{}", ["L", "R"][k]), m, [a, b], [deck - 0.163, deck - 0.047], -y + 0.006, d - 0.12, "old");
        }
        let n = 2;
        for k in 0..n { let z = deck + 0.25 + (h - deck - 0.30) * k as f64 / n as f64; s.board(m, [-x + l, y - 0.20, z], [x - l, y - 0.022, z + 0.022]); s.board(m, [-x + l, y - 0.196, z + 0.022], [x - l, y - 0.186, z + 0.038]) }
        for sx in [-1., 1.] { let o: Vec<[f64; 2]> = vec![[y - l, deck], [y - 0.22, deck], [y - 0.21, deck + 0.10], [y - 0.16, deck + 0.17], [y - 0.205, deck + 0.24], [y - 0.205, h - 0.03], [y - l, h - 0.03]]; let o: Vec<[f64; 2]> = o.into_iter().rev().collect(); s.on(turned([sx * (x - l * 0.62) - 0.011, 0., 0.], [90., 0., 90.]), |s| s.plate(m, &o, 0., 0.022, 0.003, 0.003)) }
        s.soft_box(m, [-x - 0.025, y - 0.235, h - 0.034], [x + 0.025, y, h], 0.002, 0.008);
        s.boards(m, [-x + l, y - 0.022, deck], [x - l, y - 0.010, h - 0.034], 0, 9, 0.003, 0.);
        if p.fill > 0. { for k in 0..n { let z = deck + 0.25 + (h - deck - 0.30) * k as f64 / n as f64 + 0.0222; let c = 6; for i in 0..c { if s.w.d.next() > p.fill { continue } let u = -x + l + 0.12 + (w - 2. * l - 0.24) * i as f64 / (c - 1) as f64; let r = s.w.d.from(0.082, 0.10).min((h - deck - 0.34) / n as f64 * 0.55); plate_up(s, u, y - 0.075, z, r) } } }
        return;
    }
    let (z0, z1) = match p.style.as_str() { "modern" => (0.20, h), "worn" => (0.09, h), _ => (0.08, h) };
    let t = 0.022;
    match p.style.as_str() {
        "modern" => { for sx in [-1., 1.] { for sy in [-1., 1.] { let q = [sx * (x - 0.10), sy * (y - 0.08)]; s.limb(m, &[[q[0] + sx * 0.045, q[1] + sy * 0.03, 0.], [q[0], q[1], z0 + 0.002]], &[[0.018, 0.018], [0.036, 0.036]], 1., [0., 1., 0.]); s.on(at([q[0] + sx * 0.0445, q[1] + sy * 0.0295, 0.]), |s| s.turned("Brass", &[[0.0095, 0.], [0.0102, 0.002], [0.0118, 0.034], [0.0112, 0.035]], 18)) } } }
        "worn" => s.board(m, [-x + 0.02, -y + 0.05, 0.], [x - 0.02, y - 0.02, z0]),
        _ => { s.soft_box("Dark", [-x + 0.05, -y + 0.06, 0.], [x - 0.05, y - 0.03, z0], 0.003, 0.002) }
    }
    s.soft_box(m, [-x, -y + 0.002, z0], [x, y, z0 + t], 0.003, 0.002);
    s.soft_box(m, [-x - if p.style == "worn" { 0.012 } else { 0. }, -y + 0.002 - if p.style == "worn" { 0.014 } else { 0. }, z1 - t], [x + if p.style == "worn" { 0.012 } else { 0. }, y, z1], 0.003, 0.003);
    for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-x, -x + t) } else { (x - t, x) }; s.board(m, [a, -y + 0.002, z0 + t], [b, y, z1 - t]) }
    s.board(m, [-x + t, y - 0.012, z0 + t], [x - t, y - 0.004, z1 - t]);
    let n = ((w / 0.52).round() as usize).max(2);
    let hh = how(&p.style).to_string();
    for k in 0..n {
        let (a, b) = (-x + t + (w - 2. * t) * k as f64 / n as f64, -x + t + (w - 2. * t) * (k + 1) as f64 / n as f64);
        if k > 0 { s.board(m, [a - 0.009, -y + 0.024, z0 + t], [a + 0.009, y - 0.012, z1 - t]) }
        s.board(m, [a + if k > 0 { 0.009 } else { 0. }, -y + 0.05, (z0 + z1) / 2. - 0.008], [b - if k + 1 < n { 0.009 } else { 0. }, y - 0.012, (z0 + z1) / 2. + 0.008]);
        let (u, v) = ([a + 0.0015, b - 0.0015], [z0 + t + 0.0015, z1 - t - 0.0015]);
        if k == n / 2 && n > 2 { let q = 3; for i in 0..q { let (c, e) = (v[0] + (v[1] - v[0]) * i as f64 / q as f64 + if i > 0 { 0.001 } else { 0. }, v[0] + (v[1] - v[0]) * (i + 1) as f64 / q as f64 - if i + 1 < q { 0.001 } else { 0. }); drawer(s, format!("Drawer{}", i + 1), m, u, [c, e], -y + 0.004, d - 0.06, &hh) } } else { door(s, format!("Door{}", k + 1), m, u, v, -y + 0.003, if k * 2 < n { -1. } else { 1. }, &hh) }
    }
}

/// A plate that leans on the back of its rack.
fn plate_up(s: &mut Shop, x: f64, y: f64, z: f64, r: f64) {
    s.on(turned([x, y, z + 0.001], [90. - 14., 0., 0.]), |s| s.on(at([0., r, 0.]), |s| s.turned("Pewter", &[[r * 0.55, 0.], [r * 0.60, 0.0015], [r * 0.72, 0.008], [r * 0.99, 0.013], [r, 0.0145], [r * 0.985, 0.0155], [r * 0.72, 0.0105], [r * 0.60, 0.004], [0., 0.0032]], 36)));
}

fn drawers(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    let m = stuff(&p.style);
    let t = 0.022;
    let hh = how(&p.style).to_string();
    let z0 = match p.style.as_str() { "medieval" | "worn" => 0.11, "modern" => 0.15, _ => 0.07 };
    match p.style.as_str() {
        "medieval" => for sx in [-1., 1.] { for sy in [-1., 1.] { s.on(at([sx * (x - 0.045), sy * (y - 0.045), 0.]), |s| s.turned(m, &[[0.026, 0.], [0.036, 0.010], [0.040, 0.034], [0.032, 0.058], [0.024, 0.066], [0.034, 0.074], [0.034, z0 + 0.002]], 22)) } },
        "worn" => { for sx in [-1., 1.] { s.board(m, [sx * (x - 0.012) - 0.011, -y + 0.01, 0.], [sx * (x - 0.012) + 0.011, y, z0]) } shaped(s, m, -x + 0.024, x - 0.024, -y + 0.014, 0.018, &|q| 0.075 * (PI * q).sin().powf(0.35), &|_| z0) }
        "modern" => for sx in [-1., 1.] { for sy in [-1., 1.] { s.limb(m, &[[sx * (x - 0.03), sy * (y - 0.03), 0.], [sx * (x - 0.07), sy * (y - 0.07), z0 + 0.002]], &[[0.018, 0.018], [0.036, 0.036]], 1., [0., 1., 0.]) } },
        _ => s.soft_box("Dark", [-x + 0.04, -y + 0.05, 0.], [x - 0.04, y - 0.03, z0], 0.003, 0.002),
    }
    for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-x, -x + t) } else { (x - t, x) }; s.board(m, [a, -y + 0.004, z0], [b, y, h - t]) }
    s.board(m, [-x + t, -y + 0.006, z0], [x - t, y - 0.01, z0 + t]);
    s.board(m, [-x + t, y - 0.012, z0 + t], [x - t, y - 0.002, h - t]);
    let o = if matches!(p.style.as_str(), "medieval" | "worn") { 0.018 } else { 0. };
    if p.style == "medieval" { s.boards(m, [-x - o, -y - o, h - 0.030], [x + o, y, h], 1, 3, 0.002, 0.) } else { s.soft_box(m, [-x - o, -y - o + 0.002, h - t], [x + o, y, h], 0.003, 0.004) }
    let n = if p.n > 0 { p.n as usize } else { 4 };
    let share: Vec<f64> = (0..n).map(|k| 1.25 - 0.5 * k as f64 / n.max(2) as f64).collect();
    let all: f64 = share.iter().sum();
    let (mut z, whole) = (z0 + t, h - t - if p.style == "medieval" { 0.010 } else { 0. } - z0 - t);
    for (k, part) in share.iter().enumerate() {
        let up = whole * part / all;
        if k > 0 { s.board(m, [-x + t, -y + 0.010, z - 0.006], [x - t, y - 0.012, z + 0.006]) }
        let v = [z + if k > 0 { 0.007 } else { 0.001 }, z + up - if k + 1 < n { 0.007 } else { 0.001 }];
        let worn_out = p.style == "worn" && k == n - 2 && n > 2;
        if k == n - 1 && w > 0.7 { for (q, u) in [("L", [-x + t + 0.001, -0.007]), ("R", [0.007, x - t - 0.001])] { drawer(s, format!("Drawer{}{q}", k + 1), m, u, v, -y + 0.005, d - 0.07, &hh) } s.board(m, [-0.006, -y + 0.010, z + 0.006], [0.006, y - 0.012, z + up]) } else if worn_out {
            // One that no longer shuts.
            s.on(at([0., -0.055, 0.]), |s| s.on(turned([0., 0., 0.], [0., 0., 1.6]), |s| drawer(s, format!("Drawer{}", k + 1), m, [-x + t + 0.004, x - t - 0.004], v, -y + 0.005, d - 0.12, &hh)));
        } else { drawer(s, format!("Drawer{}", k + 1), m, [-x + t + 0.001, x - t - 0.001], v, -y + 0.005, d - 0.07, &hh) }
        z += up;
    }
}

/// What hangs and stands in a crew's locker between two walls: a lamp, a rail with hooks, a helmet or folded cloths on
/// its shelf, a case or canisters under it.
fn kit_in(s: &mut Shop, k: usize, [a, b]: [f64; 2], [front, back]: [f64; 2], [low, shelf]: [f64; 2]) {
    let (c, top) = ((a + b) / 2., shelf + 0.008);
    s.soft_box("Dark", [a, front + 0.004, shelf - 0.014], [b, front + 0.030, shelf + 0.001], 0.003, 0.002);
    s.soft_box("Glow", [a + 0.02, front + 0.010, shelf - 0.0160], [b - 0.02, front + 0.024, shelf - 0.0135], 0., 0.);
    s.shines([c, front + 0.04, shelf - 0.05], 6., false);
    s.soft_box("Dark", [a, back - 0.014, shelf - 0.15], [b, back + 0.002, shelf - 0.10], 0.003, 0.003);
    if s.level() > 1 { return }
    for u in [-0.28, 0.28] { let u = c + u * (b - a); s.bar("Steel", &crate::model::curve::spline(&[[u, back - 0.012, shelf - 0.120], [u, back - 0.040, shelf - 0.132], [u, back - 0.052, shelf - 0.120], [u, back - 0.052, shelf - 0.104]], false, 5), 0.0045, 8) }
    let mid = (front + back) / 2.;
    if k.is_multiple_of(2) {
        for (i, m) in ["Cloth", "Accent", "Cloth"].into_iter().enumerate() { let z = top - 0.001 + 0.044 * i as f64; let o = s.w.d.from(-0.008, 0.008); s.pad(m, [a + 0.05 + o, mid - 0.13, z], [b - 0.05 + o, mid + 0.13, z + 0.047], &Pad { r: 0.021, crown: 0.003, bulge: 0.002, folds: 0.002, ..Pad::default() }) }
        for (u, q) in [(-0.22, 1.15), (0.24, 0.95)] { s.on(at([c + u * (b - a), mid + 0.02, low - 0.001]), |s| case::canister(s, q)) }
    } else {
        // A helmet, its visor toward the door.
        s.on(at([c, mid + 0.02, top - 0.001]), |s| {
            s.turned("Dark", &[[0.092, 0.], [0.098, 0.004], [0.098, 0.020], [0.090, 0.026]], 32);
            s.turned("Panel", &[[0.094, 0.020], [0.112, 0.050], [0.122, 0.090], [0.120, 0.130], [0.104, 0.172], [0.074, 0.204], [0.038, 0.222], [0., 0.228]], 36);
            let n = 14;
            let line = |z: f64, r: f64| -> Vec<D3> { (0..=n).map(|i| { let g = std::f64::consts::PI * (1.14 + 0.72 * i as f64 / n as f64); [r * g.cos(), r * g.sin(), z] }).collect() };
            s.sheet_of("Gloss", &[line(0.062, 0.118), line(0.085, 0.1245), line(0.125, 0.1245), line(0.156, 0.1155)]);
        });
        let (x0, x1) = (a + 0.045, b - 0.045);
        s.soft_box("Lacquer", [x0, mid - 0.13, low - 0.001], [x1, mid + 0.13, low + 0.20], 0.016, 0.016);
        s.soft_box("Dark", [x0 - 0.002, mid - 0.132, low + 0.118], [x1 + 0.002, mid + 0.132, low + 0.128], 0.002, 0.002);
        for u in [-0.055, 0.055] { s.soft_box("Steel", [c + u - 0.012, mid - 0.136, low + 0.100], [c + u + 0.012, mid - 0.128, low + 0.146], 0.002, 0.002) }
        s.bar("Dark", &[[c - 0.06, mid, low + 0.196], [c - 0.054, mid, low + 0.222], [c, mid, low + 0.226], [c + 0.054, mid, low + 0.222], [c + 0.06, mid, low + 0.196]], 0.0075, 10);
    }
}

fn locker(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    if p.style == "medieval" { return wardrobe(s, &Piece { kind: "wardrobe".into(), ..p.clone() }) }
    let m = if p.style == "scifi" { "Panel" } else { "Tin" };
    let n = if p.n > 0 { p.n as usize } else { ((w / 0.40).round() as usize).max(1) };
    let (z0, t) = (if p.style == "scifi" { 0.06 } else { 0.12 }, 0.012);
    if p.style == "scifi" { s.soft_box("Dark", [-x + 0.02, -y + 0.05, 0.], [x - 0.02, y - 0.02, z0], 0.003, 0.002) } else { for sx in [-1., 1.] { for sy in [-1., 1.] { s.board(m, [sx * (x - 0.018) - 0.016, sy * (y - 0.018) - 0.016, 0.], [sx * (x - 0.018) + 0.016, sy * (y - 0.018) + 0.016, z0]) } } }
    s.soft_box(m, [-x, -y + 0.022, z0], [x, y, z0 + t], 0.002, 0.002);
    s.soft_box(m, [-x, -y + 0.002, h - 0.018], [x, y, h], 0.004, 0.004);
    s.board(m, [-x + 0.002, y - 0.008, z0], [x - 0.002, y - 0.002, h - 0.018]);
    for k in 0..=n { let u = -x + t / 2. + (w - t) * k as f64 / n as f64; s.board(m, [u - t / 2., -y + 0.022, z0 + t], [u + t / 2., y - 0.004, h - 0.018]) }
    if p.style == "scifi" {
        // Each side in three plates with a joint between them; the lowest is of the second tone and breathes.
        for sx in [-1., 1.] { s.on(turned([sx * x, 0., 0.], [0., 0., sx * 90.]), |s| {
            let e = y - 0.045;
            let cuts = [z0 + 0.020, h * 0.32, h * 0.74, h - 0.034];
            for i in 0..3 { s.front(if i == 0 { "Panel2" } else { m }, [-e, cuts[i] + 0.004], [e, cuts[i + 1] - 0.004], -0.0045, 0.006, 0.014, 0.0018) }
            s.front("Lacquer", [-e, h * 0.32 + 0.022], [e, h * 0.32 + 0.036], -0.0052, 0.002, 0., 0.);
            if s.level() < 2 { for i in 0..7 { let z = z0 + 0.12 + 0.030 * f64::from(i); s.front("Dark", [-e * 0.62, z], [e * 0.62, z + 0.011], -0.0050, 0.002, 0.005, 0.) } }
            if s.level() == 0 { super::case::printed(s, "Panel2", "Panel", [-e + 0.030, h * 0.74 - 0.075], 0.040, -0.0050); for (a, b) in [(-1., cuts[1] + 0.055), (1., cuts[1] + 0.055), (-1., cuts[2] - 0.022), (1., cuts[2] - 0.022), (-1., cuts[2] + 0.022), (1., cuts[2] + 0.022)] { s.stud("Steel", [a * (e - 0.018), -0.0045, b], [0., -1., 0.], 0.0045, 0.0016) } }
        }) }
    }
    for k in 0..n {
        let (a, b) = (-x + t / 2. + (w - t) * k as f64 / n as f64, -x + t / 2. + (w - t) * (k + 1) as f64 / n as f64);
        s.board(m, [a + t / 2., -y + 0.05, h - 0.30], [b - t / 2., y - 0.01, h - 0.292]);
        if p.style == "scifi" && p.open > 0.02 { kit_in(s, k, [a + t / 2., b - t / 2.], [-y + 0.05, y - 0.008], [z0 + t, h - 0.30]) }
        if p.style == "scifi" { door(s, format!("Door{}", k + 1), m, [a + 0.003, b - 0.003], [z0 + 0.004, h - 0.022], -y, -1., "scifi"); continue }
        let c = (a + b) / 2.;
        let hinge = a + 0.003;
        let ajar = p.style == "worn" && k + 1 == n && n > 1;
        let f = |s: &mut Shop| {
            let o = rr(b - a - 0.006, h - 0.022 - z0 - 0.004, 0.004, 2);
            s.on(turned([c, -y, (z0 + h - 0.018) / 2.], [90., 0., 0.]), |s| s.plate(m, &o, -0.0205, 0., 0.003, 0.002));
            // Louvres pressed out at its head and foot.
            for (z, up) in [(h - 0.13, 1.), (z0 + 0.16, 1.)] { for i in 0..5 { let zz = z - 0.022 * i as f64 * up; let q: Vec<[f64; 2]> = vec![[-y + 0.001, zz], [-y - 0.0085, zz - 0.003], [-y - 0.0085, zz - 0.0045], [-y + 0.001, zz - 0.013]]; s.on(turned([c - (b - a) * 0.27, 0., 0.], [90., 0., 90.]), |s| s.plate(m, &q.iter().rev().copied().collect::<Vec<_>>(), 0., (b - a) * 0.54, 0.0006, 0.0006)) } }
            // A lever in a cup, a number, hinges.
            let u = b - 0.055;
            s.on(turned([u, -y - 0.0005, h * 0.55], [90., 0., 0.]), |s| { s.plate("Dark", &rr(0.036, 0.135, 0.012, 5), 0., 0.0025, 0.001, 0.); });
            s.limb("Steel", &[[u, -y - 0.0055, h * 0.55 + 0.045], [u, -y - 0.016, h * 0.55], [u, -y - 0.0055, h * 0.55 - 0.045]], &[[0.013, 0.007], [0.016, 0.008], [0.013, 0.007]], 0.6, [0., 1., 0.]);
            s.on(turned([c, -y - 0.0002, h - 0.285], [90., 0., 0.]), |s| s.plate("Brass", &rr(0.058, 0.030, 0.004, 3), 0., 0.0018, 0.0006, 0.));
            for sx in [-0.022, 0.022] { s.stud("Steel", [c + sx, -y - 0.002, h - 0.285], [0., -1., 0.], 0.0022, 0.0012) }
            for z in [z0 + 0.20, h * 0.52, h - 0.22] { s.on(at([hinge, -y - 0.001, z - 0.03]), |s| s.turned(m, &[[0.0048, 0.], [0.0052, 0.002], [0.0052, 0.058], [0.0048, 0.06]], 10)) }
        };
        let mv = Mover { name: format!("Door{}", k + 1), at: [hinge, -y, z0], axis: [0., 0., -1.], slides: false, most: 110. };
        if ajar { let turn = super::shop::about([hinge, -y, 0.], [0., 0., -1.], 17.); s.on(turn, |s| s.moves(mv, f)) } else { s.moves(mv, f) }
    }
}

fn chest(s: &mut Shop, p: &Piece) {
    let [w, d, h] = p.size;
    let (x, y) = (w / 2., d / 2.);
    let lid = h - 0.10;
    let mv = Mover { name: "Lid".into(), at: [0., y - 0.004, lid], axis: [-1., 0., 0.], slides: false, most: 78. };
    match p.style.as_str() {
        "scifi" => case::sealed(s, p),
        "modern" => case::blanket_box(s, p),
        "worn" => case::trunk(s, p),
        st => {
            let m = if st == "worn" { "Painted" } else { "Wood" };
            let t = if st == "modern" { 0.020 } else { 0.026 };
            let iron = if st == "modern" { "Brass" } else { "Iron" };
            let n = if st == "modern" { 1 } else { 3 };
            for sy in [-1., 1.] { let (a, b) = if sy < 0. { (-y, -y + t) } else { (y - t, y) }; s.boards(m, [-x, a, 0.045], [x, b, lid - if sy > 0. { 0.0003 } else { 0.002 }], 2, n, 0.0025, 0.) }
            // No light gets between its boards.
            for sy in [-1., 1.] { let b = sy * (y - t - 0.0015); s.board("Trim", [-x + t, b - 0.0020, 0.066], [x - t, b + 0.0020, lid - 0.006]) }
            for sx in [-1., 1.] { let (a, b) = if sx < 0. { (-x + 0.002, -x + t) } else { (x - t, x - 0.002) }; s.boards(m, [a, -y + t, 0.045], [b, y - t, lid - 0.002], 2, n, 0.0025, 0.) }
            s.board(m, [-x + t, -y + t, 0.05], [x - t, y - t, 0.068]);
            s.soft_box(m, [-x - 0.014, -y - 0.014, 0.012], [x + 0.014, y + 0.002, 0.070], 0.003, 0.008);
            for sx in [-1., 1.] { for sy in [-1., 1.] { s.board(m, [sx * (x - 0.05) - 0.045, sy * (y - 0.045) - 0.04, 0.], [sx * (x - 0.05) + 0.045, sy * (y - 0.045) + 0.04, 0.014]) } }
            let e = 0.0035;
            let band = [-x + 0.13, x - 0.13];
            for u in band { let k = Cut { bevel: 0.001, rough: 0., bulge: 0., grain: 2, knock: 0. }; s.block(iron, [u - 0.021, -y - e, 0.072], [u + 0.021, -y, lid - 0.004], &k); s.block(iron, [u - 0.021, y, 0.072], [u + 0.021, y + e, lid - 0.004], &k); for z in [0.13, lid * 0.55, lid - 0.06] { s.stud(iron, [u, -y - e, z], [0., -1., 0.], 0.0072, 0.005) } }
            for sx in [-1., 1.] { for sy in [-1., 1.] { let k = Cut { bevel: 0.001, rough: 0., bulge: 0., grain: 2, knock: 0. }; let a = sx * (x + e); let b = sy * (y + e); s.block(iron, [a.min(a - sx * 0.05), b.min(b - sy * e), 0.072], [a.max(a - sx * 0.05), b.max(b - sy * e), lid - 0.004], &k); s.block(iron, [a.min(a - sx * e), b.min(b - sy * 0.05), 0.072], [a.max(a - sx * e), b.max(b - sy * 0.05), lid - 0.004], &k); for z in [0.11, lid * 0.5, lid - 0.045] { if sy < 0. { s.stud(iron, [a - sx * 0.028, b, z], [0., -1., 0.], 0.006, 0.004) } s.stud(iron, [a, b - sy * 0.028, z], [sx, 0., 0.], 0.006, 0.004) } } }
            for sx in [-1., 1.] { let n = 16; s.on(turned([sx * (x + e), 0., lid * 0.60], [0., 0., 0.]), |s| { s.taper(iron, &(0..=n).map(|i| { let a = PI * i as f64 / n as f64; [sx * (0.010 + 0.016 * a.sin()), 0.062 * a.cos(), -0.045 * a.sin()] }).collect::<Vec<D3>>(), &|q| 0.0050 + 0.003 * (PI * q).sin(), 12); for sy in [-1., 1.] { s.soft_box(iron, [if sx > 0. { -0.002 } else { -0.014 }, sy * 0.062 - 0.010, -0.014], [if sx > 0. { 0.014 } else { 0.002 }, sy * 0.062 + 0.010, 0.014], 0.004, 0.003) } }) }
            // A lock plate with its keyhole.
            let q: Vec<[f64; 2]> = vec![[-0.042, 0.050], [-0.046, 0.0], [-0.026, -0.038], [0., -0.056], [0.026, -0.038], [0.046, 0.], [0.042, 0.050]];
            s.on(turned([0., -y, lid - 0.066], [90., 0., 0.]), |s| { s.plate(iron, &q, 0., 0.0040, 0.0012, 0.); s.turned("Dark", &[[0.0058, 0.0041], [0.0058, 0.0046]], 14); s.plate("Dark", &[[-0.0024, -0.020], [0.0024, -0.020], [0.0020, -0.002], [-0.0020, -0.002]], 0.0041, 0.0046, 0., 0.); for c in [[-0.033, 0.040], [0.033, 0.040], [-0.034, -0.008], [0.034, -0.008], [0., -0.045]] { s.on(at([c[0], c[1], 0.004]), |s| s.turned(iron, &[[0.0045, 0.], [0.004, 0.002], [0.002, 0.003]], 8)) } });
            s.moves(mv, |s| {
                s.boards(m, [-x - 0.012, -y - 0.012, lid], [x + 0.012, y + 0.002, h - 0.006], 1, n.max(2), 0.002, 0.);
                let k = Cut { bevel: 0.001, rough: 0., bulge: 0., grain: 1, knock: 0. };
                for u in [-x + 0.013, band[0], band[1], x - 0.013] { s.block(iron, [u - 0.021, -y - 0.012 - e, h - 0.006], [u + 0.021, y + 0.002, h - 0.006 + e], &k); s.block(iron, [u - 0.021, -y - 0.012 - e, lid + 0.002], [u + 0.021, -y - 0.012, h - 0.006], &k); for yy in [-y + 0.05, 0., y - 0.06] { s.stud(iron, [u, yy, h - 0.006 + e], [0., 0., 1.], 0.0072, 0.005) } s.on(turned([u - 0.026, y + 0.002, lid - 0.002], [0., 90., 0.]), |s| s.turned(iron, &[[0.0075, 0.], [0.008, 0.002], [0.008, 0.050], [0.0075, 0.052]], 12)) }
                s.soft_box(iron, [-0.018, -y - 0.012 - 2.2 * e, lid - 0.062], [0.018, -y - 0.011, h - 0.010], 0.005, 0.002);
            });
        }
    }
    let _ = TAU;
}

//! Things that lie over one another in rows, as a fish's scales do, laid out by two fields: how
//! many of them round a body a place is, and how many rows along it. The row before lies on top.

use super::noise;
use serde::Serialize;

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Is {
    /// 0 where it goes under the row before, 1 at its free edge.
    Along,
    /// 0 down its middle, 1 at its sides.
    Side,
    /// A number of its own, 0 to 1.
    Own,
}

/// How many rows long one is.
const LONG: f32 = 2.;

/// The one on top at a place: how far along it, how far to its side, which it is.
pub fn at(u: f32, v: f32) -> (f32, f32, [i32; 2]) {
    let row = v.floor() as i32;
    for r in [row - 1, row] {
        let off = 0.5 * (r & 1) as f32;
        let col = (u - off).round();
        let side = (u - off - col) * 2.;
        let long = LONG * (1. - side * side).max(0.).powf(0.5);
        let along = v - r as f32;
        if along < long || r == row { return ((along / long.max(0.05)).min(1.), side.abs(), [col as i32, r]) }
    }
    (0., 0., [0, 0])
}

pub fn run(is: Is, u: &[f32], v: &[f32], out: &mut [f32]) {
    for ((o, u), v) in out.iter_mut().zip(u).zip(v) {
        let (along, side, who) = at(*u, *v);
        *o = match is { Is::Along => along, Is::Side => side, Is::Own => noise::unit(noise::hash(who[0], who[1], 11, 5)) };
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn each_lies_under_the_one_before() {
        for i in 0..400 {
            let (u, v) = (i as f32 * 0.137 - 9., i as f32 * 0.071);
            let (along, side, who) = at(u, v);
            assert!((0. ..=1.).contains(&along) && (0. ..=1.).contains(&side) && who[1] <= v.floor() as i32);
        }
        // Down its middle one is seen from where the one before it ends to its own end.
        assert_eq!(at(0., 0.9).2, at(0., 1.5).2);
        assert_ne!(at(0., 1.5).2, at(0., 2.1).2);
    }
}

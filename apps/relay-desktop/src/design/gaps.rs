//! How far apart things are: with Alt held, the gaps between what is picked and the layer under
//! the pointer, as lines with their length in the design's own points.
use relay_client::design::geom::Rect;

/// A line that measures, and what it measures; `reach` runs on along the other's side to where
/// the line meets it, when that is beside it.
#[derive(Debug, PartialEq)]
pub(super) struct Gap {
    pub(super) line: [(f64, f64); 2],
    pub(super) reach: Option<[(f64, f64); 2]>,
    pub(super) long: f64,
}

/// The gaps from `a`, what is picked, to `b`: beside each other, the room between them, across
/// and down; one in the other or over it, how far each side is from the other's. Sides that meet
/// say nothing.
pub(super) fn gaps(a: &Rect, b: &Rect) -> Vec<Gap> {
    // An axis at a time: `lo` and `hi` of each, and where the other axis puts the line.
    let apart = |a: (f64, f64), b: (f64, f64)| if b.0 >= a.1 { Some((a.1, b.0)) } else if b.1 <= a.0 { Some((a.0, b.1)) } else { None };
    let (ax, ay, bx, by) = ((a.x, a.right()), (a.y, a.bottom()), (b.x, b.right()), (b.y, b.bottom()));
    let (across, down) = (apart(ax, bx), apart(ay, by));
    let middle = |a: (f64, f64), b: (f64, f64)| (a.0.max(b.0) + a.1.min(b.1)) / 2.;
    // Lined up on the other axis, the line runs where both are; else from the middle of `a`, and
    // the side of `b` is reached out to it.
    let aside = |mine: (f64, f64), theirs: (f64, f64)| match apart(mine, theirs) {
        None => (middle(mine, theirs), None),
        Some((_, near)) => ((mine.0 + mine.1) / 2., Some(near)),
    };
    let mut gaps = Vec::new();
    let mut put = |from: f64, to: f64, at: f64, reach: Option<f64>, flat: bool| {
        let point = |along: f64, at: f64| if flat { (along, at) } else { (at, along) };
        if (to - from).abs() >= 0.05 {
            gaps.push(Gap { line: [point(from, at), point(to, at)], reach: reach.map(|near| [point(to, near), point(to, at)]), long: (to - from).abs() });
        }
    };
    if across.is_none() && down.is_none() {
        let (x, y) = (middle(ax, bx), middle(ay, by));
        put(ax.0, bx.0, y, None, true);
        put(ax.1, bx.1, y, None, true);
        put(ay.0, by.0, x, None, false);
        put(ay.1, by.1, x, None, false);
        return gaps;
    }
    if let Some((from, to)) = across {
        let (at, reach) = aside(ay, by);
        put(from, to, at, reach, true);
    }
    if let Some((from, to)) = down {
        let (at, reach) = aside(ax, bx);
        put(from, to, at, reach, false);
    }
    gaps
}

#[cfg(test)]
mod tests {
    use super::*;

    fn long(a: Rect, b: Rect) -> Vec<f64> {
        gaps(&a, &b).iter().map(|gap| gap.long).collect()
    }

    #[test]
    fn the_room_between_two_is_measured_where_both_are() {
        let a = Rect::new(0., 0., 100., 40.);
        assert_eq!(gaps(&a, &Rect::new(124., 20., 50., 60.)), vec![Gap { line: [(100., 30.), (124., 30.)], reach: None, long: 24. }]);
        assert_eq!(gaps(&a, &Rect::new(20., -50., 20., 34.)), vec![Gap { line: [(30., 0.), (30., -16.)], reach: None, long: 16. }]);
        // Meeting, there is no gap.
        assert!(gaps(&a, &Rect::new(100., 0., 10., 40.)).is_empty());
    }

    #[test]
    fn corner_to_corner_both_ways_are_and_the_sides_reach_out() {
        let found = gaps(&Rect::new(0., 0., 100., 40.), &Rect::new(130., 60., 50., 50.));
        assert_eq!(found, vec![
            Gap { line: [(100., 20.), (130., 20.)], reach: Some([(130., 60.), (130., 20.)]), long: 30. },
            Gap { line: [(50., 40.), (50., 60.)], reach: Some([(130., 60.), (50., 60.)]), long: 20. },
        ]);
    }

    #[test]
    fn inside_another_each_side_is_measured() {
        let (inner, outer) = (Rect::new(16., 20., 60., 30.), Rect::new(0., 0., 100., 50.));
        assert_eq!((long(inner, outer), long(outer, inner)), (vec![16., 24., 20.], vec![16., 24., 20.]));
        assert_eq!(gaps(&inner, &outer)[0].line, [(16., 35.), (0., 35.)]);
    }
}

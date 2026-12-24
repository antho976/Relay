//! Ornament in ranks. A smith does not cover everything alike: the breast has the piece one looks at, the long plates a
//! band down their ridge, the small ones a border, and between them the metal is left plain. All of it from one family.

use super::ink::*;
use super::{Design, Panel};

/// What goes together: its name, the medallion, what grows round that, the band of the great plates, the quiet one, the shape of the field.
pub struct Family { pub name: &'static str, pub centre: &'static str, fill: &'static str, band: &'static str, quiet: &'static str, field: &'static str }

const fn f(name: &'static str, centre: &'static str, fill: &'static str, band: &'static str, quiet: &'static str, field: &'static str) -> Family { Family { name, centre, fill, band, quiet, field } }

pub const FAMILIES: [Family; 8] = [
    f("acanthus", "rose", "filigree", "vine", "beads", "drop"),
    f("sun", "sun", "filigree", "arches", "beads", "round"),
    f("lily", "lily", "filigree", "leaves", "dots", "ogee"),
    f("rose", "rose", "vine", "leaves", "beads", "four"),
    f("knot", "knot", "knot", "knot", "rope", "lozenge"),
    f("star", "star", "lattice", "chevron", "dots", "round"),
    f("moon", "moon", "vine", "wave", "beads", "round"),
    f("cross", "cross", "vine", "lozenge", "rope", "four"),
];

pub fn names() -> Vec<&'static str> { FAMILIES.iter().map(|f| f.name).collect() }

pub fn family(name: &str) -> Option<&'static Family> { FAMILIES.iter().find(|f| f.name == name) }

/// The field an ornament is kept in, one across and one up from its middle: counter-clockwise, from its lowest point.
pub fn field(kind: &str, at: P, w: f32, h: f32) -> Vec<P> {
    use std::f32::consts::{PI, TAU};
    const N: usize = 160;
    (0..N).map(|i| {
        let t = i as f32 / N as f32;
        let a = t * TAU - PI / 2.;
        let (s, c) = a.sin_cos();
        let p = match kind {
            // Broad above, drawn to a point below.
            "drop" => { let y = s; let k = if y < 0. { (1. + y).max(0.).powf(0.72) } else { (1. - (y * 0.98).powi(2)).max(0.).sqrt() }; [c.signum() * k * if c.abs() < 1e-6 { 0. } else { 1. }, y] }
            // Points above and below, its sides swung out.
            "ogee" => { let y = s; let k = (1. - y.abs()).powf(0.60) * (1. + 0.22 * (y.abs() * PI).sin()); [c.signum() * k.min(1.), y] }
            "lozenge" => { let k = c.abs() + s.abs(); [c / k, s / k] }
            // Four lobes.
            "four" => { let k = 0.80 + 0.20 * (4. * a).cos().abs().powf(0.6) * if (4. * a).cos() > 0. { 1. } else { -0.35 }; [c * k, s * k] }
            _ => [c, s],
        };
        add(at, [p[0] * w, p[1] * h])
    }).collect()
}

/// What a panel gets that is `share` of the greatest one of its stuff, and as deep as `room` of the deepest.
pub fn of(d: &Design, panel: &Panel, share: f32, room: f32) -> Design {
    let Some(f) = d.family.as_deref().and_then(family) else { return d.clone() };
    let (_, deep) = panel.heart();
    let size = sub(panel.hi, panel.lo);
    // Smaller on a smaller plate, but not as much smaller as that is.
    let k = room.clamp(0., 1.).sqrt().clamp(0.55, 1.);
    let mut o = Design { line: (d.line * f64::from(k.max(0.75))).max(d.line * 0.6), size: d.size * f64::from(k), wide: d.wide * f64::from(k), gap: d.gap * f64::from(k), fill: None, centre: None, ..d.clone() };
    let (line, wide) = (o.line as f32, o.wide as f32);
    let own = !d.border.is_empty() && d.border != ["line"];
    let banded = |b: &str| if own { d.border.clone() } else { vec!["line".to_string(), b.into(), "line".into()] };
    let rim = |border: &[String]| o.gap as f32 + border.iter().map(|b| if b == "line" { line } else { wide } + (line * 0.65).max(1e-4)).sum::<f32>();
    let great = share > 0.45 && room > 0.55;
    if great && deep > wide * 2.4 {
        o.border = banded(f.band);
        let left = deep - rim(&o.border);
        if left > line * 14. {
            // Its field: two thirds of what is left, half as tall again where there is room for that.
            let w = (left * 0.72).max(line * 12.);
            let h = (w * if f.field == "drop" || f.field == "ogee" { 1.45 } else { 1.0 }).min(size[1] * 0.36);
            o.field = Some((f.field.into(), f64::from(w), f64::from(h)));
            o.fill = Some(f.fill.into());
            o.centre = Some(f.centre.into());
            o.round = f64::from(w * 0.40);
            o.size = f64::from(w * 0.55).max(o.line * 8.);
        }
    } else if deep > wide * 1.7 {
        o.border = banded(f.quiet);
        let left = deep - rim(&o.border);
        if size[1] > size[0] * 1.5 && left > wide * 1.3 {
            // A long one has a band down its middle.
            o.spine = Some((f.band.into(), f64::from((wide * 1.25).min(left * 0.8))));
        } else if left > wide * 1.1 {
            o.centre = Some(f.centre.into());
            o.round = f64::from((left * 0.55).min(wide * 1.8));
        }
    } else if deep > wide * 0.85 {
        o.border = if own { vec![d.border.iter().find(|b| *b != "line").unwrap_or(&d.border[0]).clone()] } else { vec!["line".into(), f.quiet.into()] };
        o.wide = f64::from((deep * 0.55).min(wide * 0.62)).max(o.line * 3.5);
    } else {
        o.border = vec!["line".into()];
    }
    o.family = None;
    o
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_small_plate_has_less_on_it_than_a_great_one() {
        let d = Design { family: Some("acanthus".into()), fill: None, centre: None, ..Default::default() };
        let (chest, shin, lame) = (Panel::rect(0.34, 0.40), Panel::rect(0.12, 0.34), Panel::rect(0.24, 0.022));
        let a = of(&d, &chest, 1., 1.);
        assert!(a.field.is_some() && a.centre.as_deref() == Some("rose") && a.border.len() == 3, "{a:?}");
        let b = of(&d, &shin, 0.25, 0.35);
        assert!(b.field.is_none() && b.spine.is_some() && b.border.contains(&"beads".to_string()), "{b:?}");
        let c = of(&d, &lame, 0.05, 0.06);
        assert!(c.spine.is_none() && c.centre.is_none() && c.border.len() < 3, "{c:?}");
        // Metal is left plain between the field and the border.
        let drawn = super::super::draw(&a, &chest, 0.0005);
        let bare = (0..200).filter(|i| drawn.off([0.13, -0.15 + *i as f32 * 0.0015]) > 0.004).count();
        assert!(bare > 100, "{bare} of 200 places beside the field are plain");
    }

    #[test]
    fn a_field_goes_round_once() {
        for f in &FAMILIES {
            let l = field(f.field, [0., 0.], 0.1, 0.12);
            let area: f32 = (0..l.len()).map(|i| { let (a, b) = (l[i], l[(i + 1) % l.len()]); a[0] * b[1] - b[0] * a[1] }).sum::<f32>() / 2.;
            assert!((0.012..0.045).contains(&area), "{}: {area}", f.name);
        }
    }
}

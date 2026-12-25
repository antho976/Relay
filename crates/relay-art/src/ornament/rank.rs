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

/// The middle of a panel at one height, and how far it is from there to its edge.
fn row(panel: &Panel, y: f32) -> (f32, f32) {
    (0..=64).map(|i| panel.lo[0] + (panel.hi[0] - panel.lo[0]) * i as f32 / 64.).map(|x| (x, panel.deep([x, y]))).fold((panel.mid(), 0.), |m, x| if x.1 > m.1 + 1e-6 { x } else { m })
}

/// Whether it is long and draws in to one end, as a blade does and what it is kept in: whether its broad end is the lower one.
fn tapers(panel: &Panel) -> Option<bool> {
    let size = sub(panel.hi, panel.lo);
    if size[1] < size[0] * 7. { return None }
    let wide = |k: f32| row(panel, panel.lo[1] + size[1] * k).1;
    let (a, b) = (wide(0.12), wide(0.86));
    if a > b * 1.12 { Some(true) } else if b > a * 1.12 { Some(false) } else { None }
}

/// The field of such a panel: from close by its broad end over `share` of its length, `gap` in from its edges, run out to a point.
/// Counter-clockwise, and where its point is and how wide it was.
pub fn blade(panel: &Panel, gap: f32, share: f32) -> Option<(Vec<P>, P, f32)> {
    let low = tapers(panel)?;
    let size = sub(panel.hi, panel.lo);
    let at = |d: f32| if low { panel.lo[1] + d } else { panel.hi[1] - d };
    let (from, to) = (size[0] * 0.42, size[1] * share);
    // Its point is some widths long.
    let tip = (size[0] * 2.6).min((to - from) * 0.4);
    const N: usize = 140;
    let sides: Vec<(P, f32)> = (0..=N).map(|i| {
        let d = from + (to - from) * i as f32 / N as f32;
        let (x, wide) = row(panel, at(d.max(size[0] * 0.62)));
        let u = ((d - (to - tip)) / tip).max(0.);
        // Drawn in, swung out once more and then to its point; its corners by the guard taken off.
        let k = (1. - u).max(0.).powf(0.75) * (1. - 0.30 * (u * std::f32::consts::PI * 2.).sin().max(0.) + 0.26 * (u * std::f32::consts::PI * 2.).sin().min(0.).abs());
        let c = size[0] * 0.10;
        let off = { let x = (1. - (d - from) / c).max(0.); c * (1. - (1. - x * x).max(0.).sqrt()) };
        ([x, at(d)], ((wide - gap) * k - off).max(0.))
    }).collect();
    let most = sides.iter().map(|s| s.1).fold(0., f32::max);
    if most < gap * 0.6 { return None }
    let mut l: Vec<P> = sides.iter().map(|(p, k)| [p[0] + k, p[1]]).chain(sides.iter().rev().skip(1).map(|(p, k)| [p[0] - k, p[1]])).collect();
    if !low { l.reverse() }
    Some((l, sides[N].0, most))
}

/// Which panel of the piece it belongs to one is: of a pauldron the great plate, the lame at its edge, or one between.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Is { Main, Edge, Lame }

/// Of the panels of one piece, each told by its lame and how large it is, what each is.
pub fn which(all: &[(u32, f32)]) -> Vec<Is> {
    let last = all.iter().map(|x| x.0).max().unwrap_or(0);
    let lames = all.iter().any(|x| x.0 != last);
    let main = (0..all.len()).max_by(|a, b| all[*a].1.total_cmp(&all[*b].1).then(b.cmp(a)));
    (0..all.len()).map(|i| if !lames || Some(i) == main { Is::Main } else if all[i].0 == last { Is::Edge } else { Is::Lame }).collect()
}

/// A plate is small whose area is less than this much of the greatest one of its stuff.
const SMALL: f32 = 0.2;

/// What a panel gets that is `share` of the greatest one of its stuff, and as deep as `room` of the deepest. No border on a lame between
/// others, no medallion on two panels of a piece: where every plate has one, none is looked at. A fill that was asked for goes on all,
/// but on a blade keeps to the field by its guard: from end to end it is a ribbon, and no steel is seen.
pub fn of(d: &Design, panel: &Panel, share: f32, room: f32, is: Is) -> Option<Design> {
    let ranks = d.family.is_some();
    let mut o = if ranks { ranked(d, panel, share, room) } else { d.clone() };
    if is != Is::Main { (o.centre, o.field) = (None, None); if ranks { o.fill = None } }
    if is == Is::Lame && !d.every { (o.border, o.spine) = (Vec::new(), None) }
    // Of a border of several bands a small plate has the lines alone: beads round every lame and finger, and it all looks stamped.
    if !ranks && !d.every && share < SMALL && o.border.iter().any(|b| b == "line") { o.border.retain(|b| b == "line"); o.border.truncate(1) }
    let (_, deep) = panel.heart();
    if !ranks && !d.every && d.field.is_none() && d.fill.as_deref().is_some_and(|f| f != "plain") && tapers(panel).is_some() && deep > d.line as f32 * 5. {
        if d.border == ["line"] { o.border = Vec::new() }
        o.field = Some(by_the_guard(deep, d.line as f32));
    }
    (!o.border.is_empty() || o.fill.is_some() || o.centre.is_some() || o.spine.is_some()).then_some(o)
}

/// A blade's field: how far in from its edges, and over how much of its length.
fn by_the_guard(deep: f32, line: f32) -> (String, f64, f64) { ("blade".into(), f64::from((deep * 0.24).max(line * 2.5)), 0.36) }

fn ranked(d: &Design, panel: &Panel, share: f32, room: f32) -> Design {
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
    if !own && tapers(panel).is_some() && deep > line * 5. {
        // A blade has its work by the guard, and is plain steel from there on.
        o.border = Vec::new();
        o.field = Some(by_the_guard(deep, line));
        o.fill = Some(f.fill.into());
        o.centre = Some(f.centre.into());
        o.size = f64::from(deep * 1.5).max(o.line * 8.);
        o.family = None;
        return o;
    }
    if !own && size[1] > size[0] * 20. && deep > line * 3. && deep <= wide * 1.7 {
        // The groove of a blade: one band runs down it, finer than on a plate, and its walls are the border.
        o.border = Vec::new();
        o.line = f64::from(line.min(deep * 0.11));
        o.gap = f64::from(deep * 0.05);
        o.spine = Some((f.band.into(), f64::from(deep * 1.66)));
        o.family = None;
        return o;
    }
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
    } else if !own && size[1] > size[0] * 5. && deep > line * 5. {
        // Narrow and long, as a guard's face is: its band, small, between two lines. Beads or a line alone are no engraving.
        o.border = vec!["line".into()];
        let left = deep - rim(&o.border);
        o.line = f64::from(line.min(left * 0.16));
        o.spine = Some((f.band.into(), f64::from(left * 1.7)));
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
        let a = of(&d, &chest, 1., 1., Is::Main).unwrap();
        assert!(a.field.is_some() && a.centre.as_deref() == Some("rose") && a.border.len() == 3, "{a:?}");
        let b = of(&d, &shin, 0.25, 0.35, Is::Main).unwrap();
        assert!(b.field.is_none() && b.spine.is_some() && b.border.contains(&"beads".to_string()), "{b:?}");
        let c = of(&d, &lame, 0.05, 0.06, Is::Main).unwrap();
        assert!(c.spine.is_none() && c.centre.is_none() && c.border.len() < 3, "{c:?}");
        // Metal is left plain between the field and the border.
        let drawn = super::super::draw(&a, &chest, 0.0005);
        let bare = (0..200).filter(|i| drawn.off([0.13, -0.15 + *i as f32 * 0.0015]) > 0.004).count();
        assert!(bare > 100, "{bare} of 200 places beside the field are plain");
    }

    #[test]
    fn a_piece_in_lames_is_looked_at_in_one_place() {
        // A pauldron: its cap, the great plate, two lames and the one at its edge; and a greave of one plate.
        assert_eq!(which(&[(1, 0.02), (2, 0.05), (3, 0.03), (4, 0.03), (5, 0.02)]), [Is::Lame, Is::Main, Is::Lame, Is::Lame, Is::Edge]);
        assert_eq!(which(&[(1, 0.05)]), [Is::Main]);
        let d = Design { family: Some("lily".into()), fill: None, centre: None, ..Default::default() };
        let p = Panel::rect(0.12, 0.09);
        let on = |d: &Design, is| of(d, &p, 0.2, 0.4, is);
        assert!(on(&d, Is::Main).unwrap().centre.is_some());
        let edge = on(&d, Is::Edge).unwrap();
        assert!(edge.centre.is_none() && !edge.border.is_empty(), "{edge:?}");
        assert!(on(&d, Is::Lame).is_none());
        let every = on(&Design { every: true, ..d }, Is::Lame).unwrap();
        assert!(every.centre.is_none() && !every.border.is_empty(), "{every:?}");
        // What is said goes the same way, but a fill is on all of them.
        let said = Design { fill: None, centre: Some("rose".into()), border: vec!["vine".into()], ..Default::default() };
        assert!(on(&said, Is::Main).unwrap() == said && on(&said, Is::Lame).is_none() && on(&said, Is::Edge).unwrap().centre.is_none());
        // Beads stay on the great plates.
        let both = Design { border: vec!["line".into(), "beads".into()], centre: None, ..said.clone() };
        assert_eq!(of(&both, &p, 0.1, 0.4, Is::Main).unwrap().border, ["line"]);
        assert_eq!(of(&both, &p, 0.5, 0.4, Is::Main).unwrap().border, ["line", "beads"]);
        assert_eq!(of(&Design { every: true, ..both }, &p, 0.1, 0.4, Is::Main).unwrap().border, ["line", "beads"]);
        let filled = on(&Design { fill: Some("damask".into()), ..said }, Is::Lame).unwrap();
        assert!(filled.fill.is_some() && filled.border.is_empty());
    }

    #[test]
    fn a_blade_has_its_work_by_the_guard() {
        let d = Design { family: Some("lily".into()), fill: None, centre: None, line: 0.0007, ..Default::default() };
        // 45 mm by the guard, 28 before its point; and the same upside down.
        for up in [1f32, -1.] {
            let l: Vec<P> = [[0.0225, 0.], [0.014, 0.78], [0., 0.85], [-0.014, 0.78], [-0.0225, 0.]].map(|p| [p[0], p[1] * up]).to_vec();
            let p = Panel::outline(&[l]).unwrap();
            let o = of(&d, &p, 1., 1., Is::Main).unwrap();
            assert!(o.field.as_ref().is_some_and(|f| f.0 == "blade") && o.border.is_empty(), "{o:?}");
            let drawn = super::super::draw(&o, &p, 0.0003);
            let inked = |a: f32, b: f32| { let n = 4000; (0..n).filter(|i| { let (x, y) = ((i % 40) as f32 / 39. * 0.03 - 0.015, a + (b - a) * (i / 40) as f32 / 99.); drawn.off([x, y * up]) < 0. }).count() as f32 / n as f32 };
            assert!(inked(0.03, 0.22) > 0.12 && inked(0.36, 0.8) == 0., "{} of it by the guard and {} above", inked(0.03, 0.22), inked(0.36, 0.8));
        }
    }

    #[test]
    fn a_guards_face_has_a_band() {
        let d = Design { family: Some("acanthus".into()), fill: None, centre: None, line: 0.0008, ..Default::default() };
        let o = of(&d, &Panel::rect(0.014, 0.2), 0.3, 0.3, Is::Main).unwrap();
        assert!(o.spine.as_ref().is_some_and(|s| s.0 == "vine" && s.1 > 0.004), "{o:?}");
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

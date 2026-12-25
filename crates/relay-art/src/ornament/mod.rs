//! Ornament (docs/ART.md, "Ornament"): engraving that fits what it is on. A panel (an armour plate,
//! a cape, one flat piece of a chest) is found flat with its edge; bands run along that edge and
//! meet themselves, a medallion stands in its heart, and filigree grows over what is left. The same
//! lines are painted as gold in relief ([`crate::tex`]) or made as openwork one can hold.

pub mod ink;
pub mod motif;
pub mod open;
pub mod panel;
pub mod rank;
pub mod vine;

use ink::*;
pub use panel::Panel;
use rayon::prelude::*;
use serde::Serialize;

/// The layers of a mesh whose points know where on their panel they are: metres across, metres up,
/// and the panel's number in its part (a quarter more on one that goes all the way round), 0 for none.
pub const LAID: [&str; 3] = ["mark:lay.u", "mark:lay.v", "mark:lay.n"];
/// The same by corner: metres across, metres up, and a number: above nothing for a strip that is laid
/// out as it says and has nothing drawn on it (a wire, a rim), below for a panel an ornament fits.
pub const STRIP: &str = "strip";
/// What is more on the number of a panel sewn to others: only where it is sewn to none has it an edge.
pub const SEWN: f32 = 0.25;

/// What to draw on a panel.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Design {
    /// Over the whole of it: one of [`motif::FILLS`].
    pub fill: Option<String>,
    /// Bands along its edge, from the edge in: of [`motif::BANDS`].
    pub border: Vec<String>,
    /// In its middle: one of [`motif::ROUNDS`].
    pub centre: Option<String>,
    /// Metres: a line's width, the largest curl or a repeat, a band's width, bare edge.
    pub line: f64,
    pub size: f64,
    pub wide: f64,
    pub gap: f64,
    /// The medallion's radius, 0 for what fits, and where it is up the panel, 0 to 1; below 0 for its heart.
    pub round: f64,
    pub high: f64,
    pub seed: u32,
    /// Of [`rank::FAMILIES`]: each panel gets what its size calls for.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub family: Option<String>,
    /// Its fill and its middle are kept in a field of this shape, so wide and high from its middle, and the rest is plain. A "blade"'s is
    /// so far in from its edges, and goes over so much of its length.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub field: Option<(String, f64, f64)>,
    /// A band down the middle of it, and how wide.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub spine: Option<(String, f64)>,
    /// Of a piece in lames each has its border, not only the great one and the outermost.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub every: bool,
}

impl Default for Design {
    fn default() -> Design {
        Design { fill: Some("filigree".into()), border: vec!["line".into()], centre: None, line: 0.0016, size: 0.05, wide: 0.012, gap: 0.004, round: 0., high: -1., seed: 1, family: None, field: None, spine: None, every: false }
    }
}

/// Strokes and leaves for a panel, drawn into a picture whose places are `cell` apart.
pub fn draw(d: &Design, panel: &Panel, cell: f32) -> Drawn {
    lines(d, panel, cell).0
}

/// The same, with its strokes when none of them goes over the edge.
fn lines(d: &Design, panel: &Panel, cell: f32) -> (Drawn, Option<Vec<Stroke>>) {
    let half = d.line as f32 / 2.;
    let gap = (half * 1.3).max(cell * 1.5);
    let size = sub(panel.hi, panel.lo);
    // No more than a picture of 3000 by 3000 holds.
    let cell = cell.max(size[0].max(size[1]) / 3000.);
    let reach = (half * 8.).max(cell * 4.);
    let mut out = Drawn::new(sub(panel.lo, [cell * 2.; 2]), add(panel.hi, [cell * 2.; 2]), cell, reach);
    let mut strokes: Vec<Stroke> = Vec::new();
    // ---- along the edge
    let (mut heart, deep) = panel.heart();
    let mut rim = (d.gap as f32).min(deep * 0.16);
    let first = rim;
    // On a narrow lame a border keeps to its edges: a quarter of its width, and none that would be under 6 mm, but the line along it.
    let ruled = d.border.iter().filter(|b| *b == "line").count();
    // With its lines and what is between them it leaves a tenth of the way to the middle bare, as far as those 6 mm let it.
    let beside = rim + ruled as f32 * half * 2. + d.border.len().saturating_sub(1) as f32 * gap;
    // A finger's scale is small every way, and has the line alone.
    let small = size[0].max(size[1]) < 0.062 || deep < 0.022 && size[0].max(size[1]) < 0.13 && size[0].min(size[1]) < 0.05;
    let band = if small { 0. } else if deep * 2. >= d.wide as f32 * 4. { d.wide as f32 } else if deep >= 0.0145 { (deep / 2.).min(deep * 0.9 - beside).max(0.006) } else { 0. };
    let border: Vec<&String> = d.border.iter().enumerate().filter(|(k, b)| if *b == "line" { band > 0. || *k == 0 || ruled == d.border.len() } else { band > 0. }).map(|x| x.1).collect();
    let bands = border.iter().any(|b| *b != "line");
    for (k, kind) in border.iter().enumerate() {
        let wide = if *kind == "line" { half * 2. } else { band };
        // As far in as there is a line to follow.
        for (l, shut) in panel.along(rim + wide / 2.) {
            strokes.extend(motif::band(kind, &l, shut, wide, half, d.seed.wrapping_add(k as u32)));
        }
        rim += wide + gap;
    }
    if border.is_empty() { rim = d.gap as f32 }
    let last = rim - gap;
    // ---- in the middle
    if d.high >= 0. {
        heart = [panel.mid(), panel.lo[1] + size[1] * d.high.min(1.) as f32];
    }
    let room = (if d.high >= 0. { panel.deep(heart) } else { deep }) - rim;
    // A blade's field is by its guard, and what stands in the middle of others stands on the point of that.
    let blade = d.field.as_ref().filter(|f| f.0 == "blade").and_then(|f| rank::blade(panel, f.1 as f32, f.2 as f32));
    let round = match &d.centre {
        Some(_) if blade.is_some() => 0.,
        Some(_) if room > half * 6. => if d.round > 0. { (d.round as f32).min(room) } else if d.fill.is_some() { (room * 0.42).max(half * 12.).min(room) } else { room * 0.9 },
        _ => 0.,
    };
    if let (Some(kind), true) = (&d.centre, round > 0.) {
        strokes.extend(motif::round(kind, heart, round * if d.fill.is_some() { 0.86 } else { 1. }, half));
        if d.fill.is_some() {
            let n = 72;
            strokes.push(Stroke::even((0..=n).map(|i| add(heart, mul(way(i as f32 / n as f32 * std::f32::consts::TAU), round - half))), half));
        }
    }
    let free = (round > 0.).then_some((heart, round + gap));
    // ---- a band down its middle, from border to border
    if let Some((kind, wide)) = &d.spine {
        let wide = *wide as f32;
        let x = panel.mid();
        let n = 240;
        let at = |i: usize| [x, panel.lo[1] + size[1] * i as f32 / n as f32];
        let inside: Vec<usize> = (0..=n).filter(|i| panel.deep(at(*i)) > rim + gap).collect();
        if let (Some(a), Some(b)) = (inside.first(), inside.last()) {
            let (a, b) = (at(*a), at(*b));
            for s in [-1f32, 1.] { strokes.extend(motif::band("line", &[[x + s * (wide / 2. - half), a[1]], [x + s * (wide / 2. - half), b[1]]], false, half * 2., half, d.seed)) }
            strokes.extend(motif::band(kind, &[a, b], false, wide - half * 7., half, d.seed.wrapping_add(7)));
        }
    }
    // ---- what it is all kept in
    let crown = blade.as_ref().zip(d.centre.as_ref()).map(|((_, tip, wide), kind)| {
        let r = wide * 0.62;
        let c = [tip[0], tip[1] + r * 1.2 * if tip[1] > (panel.lo[1] + panel.hi[1]) / 2. { -1. } else { 1. }];
        strokes.extend(motif::round(kind, c, r, half));
        (c, r * 1.14)
    });
    let kept = d.field.as_ref().and_then(|(kind, w, h)| {
        let l = if kind == "blade" { blade.as_ref()?.0.clone() } else { rank::field(kind, heart, *w as f32, *h as f32) };
        let p = Panel::outline(std::slice::from_ref(&l))?;
        let mut shut = l;
        shut.push(shut[0]);
        strokes.push(Stroke::even(shut, half * 1.25));
        Some(p)
    });
    // Where the ground is cut down: the bands, the field, or all of it.
    let spine = d.spine.as_ref().map(|s| s.1 as f32 / 2.);
    let (w, lo, c) = (out.n[0], out.lo, out.cell);
    let full = d.field.is_none() && d.fill.as_deref().is_some_and(|f| f != "plain");
    out.ground.par_iter_mut().enumerate().for_each(|(i, g)| {
        let p = add(lo, [(i % w) as f32 * c, (i / w) as f32 * c]);
        let deep = panel.deep(p);
        let mut v = -reach;
        if full { v = v.max(deep - first) } else if bands { v = v.max((deep - first).min(last - deep)) }
        if let Some(s) = spine { v = v.max((s - (p[0] - panel.mid()).abs()).min(deep - last)) }
        if let Some((c, r)) = crown { v = v.max(r - len(sub(p, c))) }
        if let Some(k) = &kept { v = v.max(k.deep(p)) } else if round > 0. { v = v.max(round - len(sub(p, heart))) }
        *g = v.clamp(-reach, reach);
    });
    // What grows, grows in the field if there is one.
    let (room, inner) = match &kept { Some(p) => (p, half * 1.25 + gap), None => (panel, rim) };
    match d.fill.as_deref() {
        None | Some("plain") => out.draw(&strokes, half, gap),
        Some(k @ ("filigree" | "vine")) => {
            let most = (d.size as f32 / 2.).max(half * 5.);
            let g = vine::Grow { half: if k == "vine" { half * 0.8 } else { half }, gap, most: if k == "vine" { most * 0.7 } else { most }, rim: inner, leaves: k == "filigree", free, seed: d.seed };
            let grown = vine::vines(room, &g);
            out.draw(&grown, half, gap);
            out.draw(&strokes, half, gap);
            strokes.splice(0..0, grown);
            strokes.extend(vine::filled(&mut out, room, &g));
        }
        Some(k) => {
            out.draw(&motif::over(k, room, (d.size as f32).max(half * 8.), half, heart), half, gap);
            // Only within the bands, and clear of the medallion.
            let (w, lo, c) = (out.n[0], out.lo, out.cell);
            for (i, (off, crest)) in out.off.iter_mut().zip(&mut out.crest).enumerate() {
                let p = add(lo, [(i % w) as f32 * c, (i / w) as f32 * c]);
                let mut over = inner - room.deep(p);
                if let Some((h, r)) = free { over = over.max(r - len(sub(p, h))) }
                if over > *off {
                    *off = over.min(reach);
                    if over > 0. { *crest = 0. }
                }
            }
            out.draw(&strokes, half, gap);
            return (out, None);
        }
    }
    (out, Some(strokes))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn write(name: &str, d: &Drawn) {
        let Ok(dir) = std::env::var("RELAY_ART_ORNAMENT") else { return };
        let (w, h) = (d.n[0], d.n[1]);
        let mut img = vec![0u8; w * h];
        for y in 0..h { for x in 0..w { img[(h - 1 - y) * w + x] = (d.crest[y * w + x] * 255.) as u8 } }
        let mut head = format!("P5\n{w} {h}\n255\n").into_bytes();
        head.extend(img);
        std::fs::write(format!("{dir}/{name}.pgm"), head).unwrap();
    }

    /// How much of the panel has a line on it.
    fn ink(d: &Drawn, p: &Panel) -> f32 {
        let (mut on, mut all) = (0, 0);
        for (i, o) in d.off.iter().enumerate() {
            if p.deep(add(d.lo, [(i % d.n[0]) as f32 * d.cell, (i / d.n[0]) as f32 * d.cell])) > 0. { all += 1; on += usize::from(*o < 0.) }
        }
        on as f32 / all as f32
    }

    #[test]
    fn filigree_fills_its_panel_and_stays_on_it() {
        for (name, p) in [("rect", Panel::rect(0.24, 0.32)), ("round", Panel::round(0.2, 0.2))] {
            let t = std::time::Instant::now();
            let d = draw(&Design { border: vec!["line".into(), "beads".into(), "line".into()], centre: Some("sun".into()), ..Default::default() }, &p, 0.0004);
            println!("{name}: {:?}, {} of it inked", t.elapsed(), ink(&d, &p));
            write(name, &d);
            assert!((0.2..0.7).contains(&ink(&d, &p)), "{}", ink(&d, &p));
            for (i, o) in d.off.iter().enumerate() {
                let q = add(d.lo, [(i % d.n[0]) as f32 * d.cell, (i / d.n[0]) as f32 * d.cell]);
                assert!(*o > 0. || p.deep(q) > 0.002, "ink {o} at {q:?}, {} in", p.deep(q));
                // No bare places wider than two curls' lines.
                assert!(*o < 0.0065 || p.deep(q) < 0.012, "nothing within {o} of {q:?}");
            }
            // The same on its left as on its right.
            let odd = (0..60).map(|i| [0.003 + (i % 10) as f32 * 0.009, (i / 10) as f32 * 0.02 - 0.05]).filter(|q| (d.crest(*q) - d.crest([-q[0], q[1]])).abs() > 0.35).count();
            assert!(odd < 6, "{odd} of 60 places have no twin");
        }
    }

    #[test]
    fn every_kind_draws_something_where_it_may() {
        let p = Panel::rect(0.2, 0.12);
        for b in motif::BANDS {
            let d = draw(&Design { fill: None, border: vec!["line".into(), b.into(), "line".into()], wide: 0.014, ..Default::default() }, &p, 0.0004);
            write(&format!("band_{b}"), &d);
            assert!(ink(&d, &p) > 0.04, "{b}");
            assert!(d.off(p.heart().0) > 0.004, "{b} is only at the edge");
        }
        for c in motif::ROUNDS {
            let d = draw(&Design { fill: None, border: vec![], centre: Some(c.into()), ..Default::default() }, &p, 0.0004);
            write(&format!("round_{c}"), &d);
            assert!(ink(&d, &p) > 0.04, "{c}");
        }
        for f in motif::FILLS {
            let d = draw(&Design { fill: Some(f.into()), size: 0.03, ..Default::default() }, &p, 0.0004);
            write(&format!("fill_{f}"), &d);
            assert!(f == "plain" || ink(&d, &p) > 0.06, "{f}: {}", ink(&d, &p));
        }
    }

    #[test]
    fn a_border_leaves_a_narrow_lame_its_steel() {
        // How far in from the edge there is still a line, on lames so wide.
        let deep = |wide: f32| {
            let p = Panel::rect(0.2, wide);
            let d = draw(&Design { fill: None, border: vec!["line".into(), "beads".into(), "line".into()], ..Default::default() }, &p, 0.0004);
            (0..400).map(|i| i as f32 / 400. * wide / 2.).filter(|y| (0..200).any(|k| d.off([(k as f32 / 200. - 0.5) * 0.15, y - wide / 2.]) < 0.)).fold(0f32, f32::max)
        };
        let [open, narrow, thin] = [0.10, 0.032, 0.020].map(deep);
        assert!(open > 0.015, "{open}");
        assert!(narrow > 0.008 && narrow < 0.0155, "{narrow} of {}", 0.016);
        assert!(thin < 0.007, "nothing but the line along its edge: {thin}");
    }

    #[test]
    fn the_same_design_is_the_same_picture() {
        let p = Panel::rect(0.1, 0.1);
        let one = rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap().install(|| draw(&Design::default(), &p, 0.0005));
        let many = draw(&Design::default(), &p, 0.0005);
        assert!(one.off.iter().zip(&many.off).all(|(a, b)| a.to_bits() == b.to_bits()));
    }
}

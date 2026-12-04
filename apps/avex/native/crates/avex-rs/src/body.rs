//! The body map (Kotlin `BodyHeatmap`): the front and back figures side by side, every region drawn
//! faint and each trained muscle lit toward the accent by its set count against the busiest one,
//! then "less ⟶ more sets" under them. The figures are `anatomy.rs`, Kotlin's path data.

use relay_gym::library::MuscleGroup;

use crate::anatomy::{self, Part};
use crate::draw::{Rgba, Text, Weight};
use crate::kit::Ctx;
use crate::theme as t;

/// Kotlin's `figureHeight` default.
pub const FIGURE_H: f32 = 300.0;

/// The colour of a region of `group` given each muscle's sets: faint for none, toward the accent
/// with its share of the busiest muscle's sets (Kotlin: `lerp(faint, accent, sets / maxSets)`).
pub fn heat(group: Option<MuscleGroup>, sets: &[(MuscleGroup, u32)]) -> Rgba {
    let max = sets.iter().map(|x| x.1).max().unwrap_or(0).max(1);
    let n = group.and_then(|g| sets.iter().find(|x| x.0 == g)).map_or(0, |x| x.1);
    let faint = t::outline().a(0.35);
    if n == 0 {
        faint
    } else {
        faint.mix(t::accent(), (n as f32 / max as f32).clamp(0.0, 1.0))
    }
}

fn label(c: Rgba) -> Text {
    Text::new(10.0, c)
        .face(Weight::Mono)
        .line(1.2)
        .track(0.5)
}

/// The two figures and the scale, `w` wide from (`x`, `y`). Returns the height drawn.
pub fn map(cx: &mut Ctx, x: f32, y: f32, w: f32, sets: &[(MuscleGroup, u32)]) -> f32 {
    let col = w / 2.0;
    let ls = label(t::MUTED).center();
    let silhouette = t::outline().a(0.25);
    let edge = t::outline().a(0.6);
    for (k, (title, parts, outline, ox)) in [
        ("FRONT", anatomy::FRONT, anatomy::FRONT_OUTLINE, 0.0),
        ("BACK", anatomy::BACK, anatomy::BACK_OUTLINE, anatomy::BACK_ORIGIN_X),
    ]
    .into_iter()
    .enumerate()
    {
        let cx0 = x + k as f32 * col;
        cx.c.text(title, cx0 + col / 2.0, y, ls);
        let fy = y + ls.lh() + 6.0;
        let s = (col / anatomy::VB_W).min(FIGURE_H / anatomy::VB_H);
        let dx = (col - anatomy::VB_W * s) / 2.0;
        let dy = (FIGURE_H - anatomy::VB_H * s) / 2.0;
        let (fx, fy) = (cx0 + dx, fy + dy);
        // The faint body behind everything, so no gap shows between regions.
        cx.c.fill_paths(&format!("{title}:outline"), &[outline], ox, s, fx, fy, None, silhouette);
        figure(cx, title, parts, ox, s, fx, fy, sets);
        // The crisp contour on top (2.5 path units, as Kotlin's stroke inside its scaled canvas).
        cx.c.fill_paths(&format!("{title}:edge"), &[outline], ox, s, fx, fy, Some(2.5 * s), edge);
        cx.mark(format!("figure:{title}"), cx0, y, col, FIGURE_H);
    }
    let mut h = ls.lh() + 6.0 + FIGURE_H + 10.0;
    // "less ⟶ more sets": 24 steps from faint to the accent.
    let ss = label(t::MUTED);
    let less_w = cx.c.measure("less", ss);
    let more_w = cx.c.measure("more sets", ss);
    let bar_x = x + less_w + 8.0;
    let bar_w = w - less_w - more_w - 16.0;
    let by = y + h;
    let lh = ss.lh();
    cx.c.text("less", x, by, ss);
    cx.c.text("more sets", x + w, by, ss.right());
    // Kotlin draws 24 steps of the same straight blend, clipped round: one gradient here.
    let faint = t::outline().a(0.35);
    cx.c.rect_hgrad(bar_x, by + (lh - 8.0) / 2.0, bar_w, 8.0, 4.0, faint, t::accent());
    h += lh;
    h
}

/// The figures shrunk for a workout's page header (Kotlin `CompactBodyMap`): `w` wide, each figure
/// `h` tall, no titles and no scale.
pub fn compact(cx: &mut Ctx, x: f32, y: f32, w: f32, h: f32, sets: &[(MuscleGroup, u32)]) {
    let col = w / 2.0;
    let silhouette = t::outline().a(0.25);
    let edge = t::outline().a(0.6);
    for (k, (title, parts, outline, ox)) in [
        ("SMALL-FRONT", anatomy::FRONT, anatomy::FRONT_OUTLINE, 0.0),
        ("SMALL-BACK", anatomy::BACK, anatomy::BACK_OUTLINE, anatomy::BACK_ORIGIN_X),
    ]
    .into_iter()
    .enumerate()
    {
        let cx0 = x + k as f32 * col;
        let s = (col / anatomy::VB_W).min(h / anatomy::VB_H);
        let (fx, fy) = (cx0 + (col - anatomy::VB_W * s) / 2.0, y + (h - anatomy::VB_H * s) / 2.0);
        cx.c.fill_paths(&format!("{title}:outline"), &[outline], ox, s, fx, fy, None, silhouette);
        figure(cx, title, parts, ox, s, fx, fy, sets);
        cx.c.fill_paths(&format!("{title}:edge"), &[outline], ox, s, fx, fy, Some(2.5 * s), edge);
    }
    cx.mark("body-map", x, y, w, h);
}

/// Each region of one figure in its colour. Regions of one colour are drawn as one mask.
#[allow(clippy::too_many_arguments)]
fn figure(
    cx: &mut Ctx,
    title: &str,
    parts: &[Part],
    ox: f32,
    s: f32,
    fx: f32,
    fy: f32,
    sets: &[(MuscleGroup, u32)],
) {
    let mut groups: Vec<Option<MuscleGroup>> = Vec::new();
    for p in parts {
        if !groups.contains(&p.group) {
            groups.push(p.group);
        }
    }
    for g in groups {
        let paths: Vec<&str> = parts
            .iter()
            .filter(|p| p.group == g)
            .flat_map(|p| p.paths.iter().copied())
            .collect();
        let key = format!("{title}:{}", g.map_or("none", |g| g.code()));
        cx.c.fill_paths(&key, &paths, ox, s, fx, fy, None, heat(g, sets));
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn more_sets_are_brighter_and_none_is_faint() {
        let sets = [(MuscleGroup::Chest, 6), (MuscleGroup::Back, 3)];
        let faint = t::outline().a(0.35);
        assert_eq!(heat(Some(MuscleGroup::Quads), &sets), faint);
        assert_eq!(heat(None, &sets), faint);
        assert_eq!(heat(Some(MuscleGroup::Chest), &sets), t::accent());
        let back = heat(Some(MuscleGroup::Back), &sets);
        assert_eq!(back, faint.mix(t::accent(), 0.5));
        assert!(back.0[3] > faint.0[3] && back.0[3] < 255);
    }

    #[test]
    fn every_muscle_has_a_region_and_every_path_parses() {
        for g in MuscleGroup::ALL {
            assert!(
                anatomy::FRONT.iter().chain(anatomy::BACK).any(|p| p.group == Some(g)),
                "{g:?} has no region"
            );
        }
        let n: usize = anatomy::FRONT.iter().chain(anatomy::BACK).map(|p| p.paths.len()).sum();
        assert_eq!(n, 155, "Kotlin's 155 region paths");
        for d in anatomy::FRONT
            .iter()
            .chain(anatomy::BACK)
            .flat_map(|p| p.paths.iter())
            .chain([&anatomy::FRONT_OUTLINE, &anatomy::BACK_OUTLINE])
        {
            let segs: Vec<_> = svgtypes::SimplifyingPathParser::from(*d).collect();
            assert!(!segs.is_empty() && segs.iter().all(|s| s.is_ok()), "{}", &d[..40.min(d.len())]);
        }
    }
}

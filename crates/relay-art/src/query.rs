//! Spatial questions an agent asks instead of looking (finding 14 of the 3D tool report): sizes,
//! the gap between two things and whether they cross, a slice at a height, a ray, what is at a
//! point and which recipe line made it; and the same over a whole `put` layout, for things that
//! float, pass through each other or stand outside the room.

use crate::engine::Built;
use crate::recipe::{AssetRecipe, Placed, Span};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{sub, Xf, V3};
use relay_mesh::Mesh;
use serde::Serialize;
use std::sync::Arc;

/// An asset where it stands: its triangles in world space, a tree over them, and for each
/// triangle the recipe line of the part that made it.
pub struct Item {
    pub label: String,
    pub asset: String,
    pub world: Mesh,
    pub bvh: Bvh,
    part: Vec<u32>,
    spans: Vec<Span>,
    pub put: Option<Span>,
}

fn r4(x: f32) -> f32 {
    (x * 1e4).round() / 1e4
}

fn r4v(v: V3) -> V3 {
    v.map(r4)
}

impl Item {
    pub fn new(label: &str, built: &Arc<Built>, recipe: Option<&AssetRecipe>, xf: &Xf, put: Option<Span>) -> Item {
        let mut world = built.finished.mesh.clone();
        world.transform(xf);
        let bvh = Bvh::of(&world);
        let part = world.u32s("part").map(<[u32]>::to_vec).unwrap_or_else(|| vec![0; world.faces()]);
        let spans = recipe.map(|r| r.parts.iter().map(|p| p.span.clone()).collect()).unwrap_or_default();
        Item { label: label.to_string(), asset: built.finished.name.clone(), world, bvh, part, spans, put }
    }

    pub fn bounds(&self) -> (V3, V3) {
        self.world.bounds().unwrap_or(([0.; 3], [0.; 3]))
    }

    /// The recipe line that made triangle `t`.
    pub fn line_of(&self, t: u32) -> Option<Span> {
        self.spans.get(*self.part.get(t as usize)? as usize).cloned()
    }

    /// The asset as placed by `put`.
    pub fn placed(p: &Placed, built: &Arc<Built>, recipe: Option<&AssetRecipe>) -> Item {
        let label = format!("{}@{},{},{}", p.mesh, p.at[0], p.at[1], p.at[2]);
        Item::new(&label, built, recipe, &Xf::at_rot(p.at, p.rot), Some(p.span.clone()))
    }
}

#[derive(Debug, Clone, Serialize)]
pub struct Bbox {
    pub min: V3,
    pub max: V3,
    pub size: V3,
    pub center: V3,
}

pub fn bbox(i: &Item) -> Bbox {
    let (lo, hi) = i.bounds();
    Bbox { min: r4v(lo), max: r4v(hi), size: r4v(sub(hi, lo)), center: r4v(std::array::from_fn(|k| (lo[k] + hi[k]) / 2.)) }
}

/// How two things meet.
#[derive(Debug, Clone, Serialize)]
pub struct Contact {
    /// "intersecting", "touching" (within 0.5 mm), "near" (within `near`), or "apart".
    pub kind: &'static str,
    /// The smallest gap in metres; 0 when they cross.
    pub distance: f32,
    /// How far one goes into the other where they cross, in metres: a foot that stands on a rough floor
    /// goes into it by a hair. Left out where two bars cross without an end of either in the other.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub deep: Option<f32>,
    /// Where they come closest or cross.
    pub at: V3,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub a_line: Option<Span>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub b_line: Option<Span>,
}

const TOUCH: f32 = 0.0005;

/// Whether an edge of `a` passes through a face of `b`: the first such crossing.
fn crossing(a: &Item, b: &Item) -> Option<(V3, u32, u32)> {
    let (blo, bhi) = b.bounds();
    let inside = |p: V3| (0..3).all(|k| p[k] >= blo[k] - 1e-4 && p[k] <= bhi[k] + 1e-4);
    let m = &a.world;
    (0..m.faces()).into_par_iter().find_map_first(|t| {
        let vs = &m.corner_verts[t * 3..t * 3 + 3];
        for k in 0..3 {
            let (p, q) = (m.positions[vs[k] as usize], m.positions[vs[(k + 1) % 3] as usize]);
            if !inside(p) && !inside(q) {
                continue;
            }
            if let Some(h) = b.bvh.segment_hits(p, q) {
                // Ends that merely rest on the other surface do not count as crossing.
                if h.t > 1e-3 && h.t < 1. - 1e-3 {
                    return Some((relay_mesh::math::lerp(p, q, h.t), t as u32, h.tri));
                }
            }
        }
        None
    })
}

/// How far the corners of `a` that are in `b` are from its outside, at most.
fn deepest(a: &Item, b: &Item) -> Option<f32> {
    let (lo, hi) = b.bounds();
    let within: Vec<V3> = a.world.positions.iter().filter(|p| (0..3).all(|k| p[k] >= lo[k] && p[k] <= hi[k])).copied().collect();
    if within.is_empty() { return None }
    let whole = relay_mesh::Winding::of(&b.world);
    within.par_iter().filter(|p| whole.inside(**p)).filter_map(|p| b.bvh.nearest(*p, 1e3)).map(|n| n.0).max_by(f32::total_cmp)
}

/// The gap between two things, or where they cross.
pub fn clearance(a: &Item, b: &Item, near: f32) -> Contact {
    if let Some((at, ta, tb)) = crossing(a, b).or_else(|| crossing(b, a).map(|(p, tb, ta)| (p, ta, tb))) {
        let deep = deepest(a, b).into_iter().chain(deepest(b, a)).reduce(f32::max);
        return Contact { kind: if deep.is_some_and(|d| d <= TOUCH) { "touching" } else { "intersecting" }, distance: 0., deep: deep.map(|d| (d * 1e5).round() / 1e5), at: r4v(at), a_line: a.line_of(ta), b_line: b.line_of(tb) };
    }
    let reach = near.max(TOUCH) * 4. + 1.;
    let closest = |x: &Item, y: &Item| -> Option<(f32, V3, u32, u32)> {
        let (ylo, yhi) = y.bounds();
        x.world.positions.par_iter().enumerate().filter_map(|(v, &p)| {
            let d2: f32 = (0..3).map(|k| (ylo[k] - p[k]).max(0.).max(p[k] - yhi[k]).powi(2)).sum();
            if d2.sqrt() > reach {
                return None;
            }
            y.bvh.nearest(p, reach).map(|(d, q, t)| (d, q, v as u32, t))
        }).min_by(|a, b| a.0.total_cmp(&b.0))
    };
    let ab = closest(a, b);
    let ba = closest(b, a);
    let best = match (ab, ba) {
        (Some(x), Some(y)) => if x.0 <= y.0 { Some((x, true)) } else { Some((y, false)) },
        (Some(x), None) => Some((x, true)),
        (None, Some(y)) => Some((y, false)),
        (None, None) => None,
    };
    let Some(((d, q, _, tri), a_side)) = best else {
        // Far apart: the gap between their boxes is enough to say so.
        let (alo, ahi) = a.bounds();
        let (blo, bhi) = b.bounds();
        let gap = (0..3).map(|k| (blo[k] - ahi[k]).max(alo[k] - bhi[k]).max(0.).powi(2)).sum::<f32>().sqrt();
        return Contact { kind: "apart", distance: r4(gap), deep: None, at: [0.; 3], a_line: None, b_line: None };
    };
    let kind = if d <= TOUCH { "touching" } else if d <= near { "near" } else { "apart" };
    let (a_line, b_line) = if a_side { (None, b.line_of(tri)) } else { (a.line_of(tri), None) };
    Contact { kind, distance: r4(d), deep: None, at: r4v(q), a_line, b_line }
}

/// A horizontal slice: how many edges the plane makes, their length and their extent.
#[derive(Debug, Clone, Serialize)]
pub struct Section {
    pub z: f32,
    pub segments: usize,
    pub length: f32,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub min: Option<[f32; 2]>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub max: Option<[f32; 2]>,
}

pub fn section(i: &Item, z: f32) -> Section {
    let m = &i.world;
    let mut segs = 0;
    let mut length = 0f32;
    let (mut lo, mut hi) = ([f32::MAX; 2], [f32::MIN; 2]);
    for t in 0..m.faces() {
        let p: [V3; 3] = std::array::from_fn(|k| m.positions[m.corner_verts[t * 3 + k] as usize]);
        let mut cut: Vec<[f32; 2]> = Vec::with_capacity(2);
        for k in 0..3 {
            let (a, b) = (p[k], p[(k + 1) % 3]);
            if (a[2] - z) * (b[2] - z) < 0. {
                let s = (z - a[2]) / (b[2] - a[2]);
                cut.push([a[0] + (b[0] - a[0]) * s, a[1] + (b[1] - a[1]) * s]);
            }
        }
        if cut.len() == 2 {
            segs += 1;
            length += (cut[0][0] - cut[1][0]).hypot(cut[0][1] - cut[1][1]);
            for c in cut {
                lo = [lo[0].min(c[0]), lo[1].min(c[1])];
                hi = [hi[0].max(c[0]), hi[1].max(c[1])];
            }
        }
    }
    let some = segs > 0;
    Section { z, segments: segs, length: r4(length), min: some.then(|| lo.map(r4)), max: some.then(|| hi.map(r4)) }
}

/// What a ray meets first.
#[derive(Debug, Clone, Serialize)]
pub struct RayHit {
    pub asset: String,
    pub item: String,
    pub distance: f32,
    pub point: V3,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub line: Option<Span>,
}

pub fn ray(items: &[Item], from: V3, dir: V3, max: f32) -> Option<RayHit> {
    let d = relay_mesh::math::unit(dir);
    items
        .iter()
        .filter_map(|i| i.bvh.ray(from, d, max).map(|h| (h, i)))
        .min_by(|a, b| a.0.t.total_cmp(&b.0.t))
        .map(|(h, i)| RayHit { asset: i.asset.clone(), item: i.label.clone(), distance: r4(h.t), point: r4v(relay_mesh::math::add(from, relay_mesh::math::mul(d, h.t))), line: i.line_of(h.tri) })
}

/// As far as the farthest corner of all there is.
pub fn across(items: &[Item], from: V3) -> f32 {
    items.iter().map(|i| { let (lo, hi) = i.bounds(); let d: V3 = std::array::from_fn(|k| (lo[k] - from[k]).abs().max((hi[k] - from[k]).abs())); relay_mesh::math::len(d) }).fold(1f32, f32::max) * 1.01
}

/// Why a question found nothing.
pub fn missed(items: &[Item], r: &crate::recipe::Recipe, max: Option<f32>) -> String {
    let body = r.figures.first().map(|f| format!("{} is a figure, and these questions are of assets: a clip's `track`, or a picture of it, says where its parts are", f.name));
    if items.is_empty() { return body.unwrap_or_else(|| "the recipe has no asset with a done()".into()) }
    let (lo, hi) = items.iter().map(Item::bounds).fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), (lo, hi)| (std::array::from_fn(|k| a[k].min(lo[k])), std::array::from_fn(|k| b[k].max(hi[k]))));
    let far = max.map_or(String::new(), |m| format!(" within max={m} metres"));
    format!("nothing lies that way{far}: all there is goes from {:?} to {:?}{}", r4v(lo), r4v(hi), body.map_or(String::new(), |b| format!("; {b}")))
}

/// What lies at a place, or in words how far off the nearest thing is.
pub fn nearest(items: &[Item], r: &crate::recipe::Recipe, name: &str, p: V3, max: Option<f32>) -> serde_json::Value {
    let far = max.unwrap_or(0.25);
    if let Some(w) = at(items, p, far) { return serde_json::json!({name: w}) }
    let why = match at(items, p, across(items, p)) {
        Some(w) => format!("nothing within {far} metres; the nearest is {}, {} metres off at {:?}: max={} finds it", w.item, w.distance, w.point, (w.distance * 10.).ceil() / 10. + 0.1),
        None => missed(items, r, None),
    };
    serde_json::json!({name: null, "why": why})
}

/// The surface nearest a point, and the recipe line that made it.
#[derive(Debug, Clone, Serialize)]
pub struct Where {
    pub asset: String,
    pub item: String,
    pub distance: f32,
    pub point: V3,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub line: Option<Span>,
}

pub fn at(items: &[Item], p: V3, max: f32) -> Option<Where> {
    items
        .iter()
        .filter_map(|i| i.bvh.nearest(p, max).map(|h| (h, i)))
        .min_by(|a, b| a.0 .0.total_cmp(&b.0 .0))
        .map(|((d, q, t), i)| Where { asset: i.asset.clone(), item: i.label.clone(), distance: r4(d), point: r4v(q), line: i.line_of(t) })
}

/// A fault in a layout.
#[derive(Debug, Clone, Serialize)]
pub struct LayoutFinding {
    /// "floating", "intersecting" or "outside".
    pub kind: &'static str,
    pub items: Vec<String>,
    pub message: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub put: Option<Span>,
}

/// Things that float more than `float_gap` above or beside anything (and the floor at z = 0),
/// pairs that pass through each other, and things outside `room` (min, max).
pub fn layout(items: &[Item], room: Option<(V3, V3)>, float_gap: f32, embedded: &dyn Fn(&str) -> bool) -> Vec<LayoutFinding> {
    let mut out = Vec::new();
    let boxes: Vec<(V3, V3)> = items.iter().map(Item::bounds).collect();
    let overlap = |a: &(V3, V3), b: &(V3, V3), pad: f32| (0..3).all(|k| a.0[k] <= b.1[k] + pad && b.0[k] <= a.1[k] + pad);
    for (i, it) in items.iter().enumerate() {
        let (lo, hi) = boxes[i];
        if let Some((rlo, rhi)) = room {
            if (0..3).any(|k| lo[k] < rlo[k] - 1e-3 || hi[k] > rhi[k] + 1e-3) {
                out.push(LayoutFinding { kind: "outside", items: vec![it.label.clone()], message: format!("{} reaches {:?} to {:?}, outside the room", it.label, r4v(lo), r4v(hi)), put: it.put.clone() });
            }
        }
        // Supported: on the floor, or within the gap of something else.
        if lo[2].abs() <= float_gap {
            continue;
        }
        // Within a hand's width, to say how far the nearest thing is.
        let near: Vec<&Item> = items.iter().enumerate().filter(|(j, _)| *j != i && overlap(&boxes[i], &boxes[*j], 0.1)).map(|(_, o)| o).collect();
        let gap = near.iter().map(|o| clearance(it, o, 0.1)).filter(|c| c.kind != "apart" || c.distance > 0.).map(|c| c.distance).fold(f32::MAX, f32::min);
        if gap > float_gap {
            let below = if gap == f32::MAX { "nothing within reach".to_string() } else { format!("{} mm from the nearest thing", r4(gap * 1000.)) };
            out.push(LayoutFinding { kind: "floating", items: vec![it.label.clone()], message: format!("{} touches nothing: {below}, bottom at z = {}", it.label, r4(lo[2])), put: it.put.clone() });
        }
    }
    for i in 0..items.len() {
        for j in i + 1..items.len() {
            if !overlap(&boxes[i], &boxes[j], -1e-3) || embedded(&items[i].asset) || embedded(&items[j].asset) {
                continue;
            }
            if let Some((p, _, _)) = crossing(&items[i], &items[j]).or_else(|| crossing(&items[j], &items[i])) {
                out.push(LayoutFinding { kind: "intersecting", items: vec![items[i].label.clone(), items[j].label.clone()], message: format!("{} and {} pass through each other at {:?}", items[i].label, items[j].label, r4v(p)), put: items[j].put.clone() });
            }
        }
    }
    out
}

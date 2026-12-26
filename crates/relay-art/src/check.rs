//! Game checks (brief U of the 3D tool report): budgets, slots, UVs, colours, faces turned
//! over, holes where an asset class must be closed, size, pivot, names and collision, each from
//! numbers. Rules come per asset class from a project's `art.toml`, defaulting to what the kits
//! make today. A passing asset is one line; a failing one says what, where (the recipe line of
//! the part, when one part is to blame) and what to change.

use crate::engine::Built;
use crate::recipe::{AssetRecipe, Shape, Span};
use serde::{Deserialize, Serialize};

/// Rules for one class of asset. Every field may be left out of art.toml.
#[derive(Debug, Clone, Deserialize, Serialize)]
#[serde(default, deny_unknown_fields)]
pub struct Rules {
    /// Asset names this class covers: exact, or with `*` anywhere. Unused in [defaults].
    #[serde(rename = "match")]
    pub matches: Vec<String>,
    pub name: String,
    /// Most triangles.
    pub budget: usize,
    pub max_materials: usize,
    /// Most corners a collision hull may have (PhysX takes 255).
    pub max_hull_verts: usize,
    /// Every edge must have two faces (props seen from all sides).
    pub closed: bool,
    /// Smallest and largest size on each axis, in metres.
    pub size_min: [f32; 3],
    pub size_max: [f32; 3],
    /// "base" (bottom at z = 0), "center" (centred on the origin) or "any".
    pub pivot: String,
    pub name_prefix: String,
    /// "required", "optional" or "none".
    pub collision: String,
    /// UV metres per metre of surface; textures are laid at 1.
    pub texel: f32,
    /// Pixels a metre a painted asset's pictures should have, from and to; their largest side;
    /// and the most they may take on the graphics card, in megabytes.
    pub texels: [f32; 2],
    pub texture_max: u32,
    pub texture_mb: f32,
    /// It is looked at from arm's length: what is painted or sculpted is, unless this says no.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub close: Option<bool>,
}

/// The most triangles of a cliff, a land or a great tree.
const OUTDOORS: usize = 1_500_000;
/// Those of a tree or a plant that world.* grew.
const GROWN: usize = 400_000;

impl Default for Rules {
    fn default() -> Rules {
        Rules {
            matches: Vec::new(),
            name: "default".into(),
            budget: 120_000,
            max_materials: 12,
            max_hull_verts: 255,
            closed: false,
            size_min: [0.0005; 3],
            size_max: [50., 50., 20.],
            pivot: "any".into(),
            name_prefix: "SM_".into(),
            collision: "optional".into(),
            texel: 1.,
            texels: [150., 40_000.],
            texture_max: 4096,
            texture_mb: 90.,
            close: None,
        }
    }
}

/// A project's art.toml: `[defaults]` and any number of `[[class]]`.
#[derive(Debug, Clone, Default, Deserialize, Serialize)]
#[serde(default, deny_unknown_fields)]
pub struct Config {
    pub defaults: Rules,
    pub class: Vec<Rules>,
    pub room: Option<Room>,
    pub layout: LayoutRules,
}

/// `[layout]`: how the layout checks read the level.
#[derive(Debug, Clone, Default, Deserialize, Serialize)]
#[serde(default, deny_unknown_fields)]
pub struct LayoutRules {
    /// Assets other things are let into on purpose (walls, floors): crossing them is not a fault,
    /// and touching them holds a thing up. Names or `*` patterns.
    pub embed: Vec<String>,
    /// How far above or beside anything a thing may be before it floats, in metres.
    pub gap: Option<f32>,
}

impl LayoutRules {
    pub fn embeds(&self, name: &str) -> bool {
        self.embed.iter().any(|m| glob(m, name))
    }
}

/// The level's bounds, for the layout checks.
#[derive(Debug, Clone, Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
pub struct Room {
    pub min: [f32; 3],
    pub max: [f32; 3],
}

impl Config {
    pub fn parse(text: &str) -> Result<Config, String> {
        let mut c: Config = toml::from_str(text).map_err(|e| format!("art.toml: {e}"))?;
        // A class starts from [defaults] for what it leaves out.
        let base = toml::Value::try_from(&c.defaults).map_err(|e| e.to_string())?;
        let raw: toml::Value = toml::from_str(text).map_err(|e| e.to_string())?;
        if let Some(classes) = raw.get("class").and_then(|v| v.as_array()) {
            c.class = classes
                .iter()
                .map(|cl| {
                    let mut merged = base.clone();
                    if let (Some(m), Some(o)) = (merged.as_table_mut(), cl.as_table()) {
                        for (k, v) in o {
                            m.insert(k.clone(), v.clone());
                        }
                    }
                    merged.try_into::<Rules>().map_err(|e| format!("art.toml class: {e}"))
                })
                .collect::<Result<_, _>>()?;
        }
        Ok(c)
    }

    /// The rules for an asset: the first class that matches its name, or the defaults.
    pub fn rules_for(&self, name: &str) -> &Rules {
        self.class.iter().find(|c| c.matches.iter().any(|m| glob(m, name))).unwrap_or(&self.defaults)
    }
}

fn glob(pattern: &str, text: &str) -> bool {
    let parts: Vec<&str> = pattern.split('*').collect();
    if parts.len() == 1 {
        return pattern == text;
    }
    let mut rest = text;
    for (i, p) in parts.iter().enumerate() {
        if i == 0 {
            match rest.strip_prefix(p) {
                Some(r) => rest = r,
                None => return false,
            }
        } else if i == parts.len() - 1 {
            return rest.ends_with(p);
        } else {
            match rest.find(p) {
                Some(at) => rest = &rest[at + p.len()..],
                None => return false,
            }
        }
    }
    true
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Severity {
    Error,
    Warning,
}

#[derive(Debug, Clone, Serialize)]
pub struct Finding {
    pub check: &'static str,
    pub severity: Severity,
    pub message: String,
    pub fix: String,
    /// What it is about, for `accept` and the film: the garment, what came through it, the bone.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub of: Vec<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub at: Option<Span>,
}

#[derive(Debug, Clone, Serialize)]
pub struct AssetCheck {
    pub asset: String,
    pub class: String,
    pub ok: bool,
    pub triangles: usize,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub findings: Vec<Finding>,
}

fn round(x: f32) -> f32 {
    (x * 1e4).round() / 1e4
}

/// The checks on one built asset. `recipe` lets a finding name the line of the part to blame.
/// What a model's shape says of it that a picture would show: a part that floats clear of the
/// rest. Worked out once a build, and kept with it.
#[derive(Debug, Clone)]
pub struct Look {
    pub check: &'static str,
    pub message: String,
    pub fix: &'static str,
    /// A face of it, for the part of the recipe it is.
    pub face: Option<usize>,
}

pub fn looks(m: &relay_mesh::Mesh) -> Vec<Look> {
    let mut out = Vec::new();
    let Some((lo, hi)) = m.bounds() else { return out };
    let size = (0..3).map(|k| hi[k] - lo[k]).fold(0f32, f32::max);
    if size <= 0. {
        return out;
    }
    let cm = |x: f32| (x * 1000.).round() / 10.;
    // ---- parts that touch nothing: each part's box, grown a little, against the others and the floor.
    if let Some(part) = m.u32s("part") {
        let n = part.iter().copied().max().map_or(0, |x| x as usize + 1);
        let mut boxes = vec![([f32::MAX; 3], [f32::MIN; 3], usize::MAX); n];
        for t in 0..m.faces() {
            let b = &mut boxes[part[t] as usize];
            b.2 = b.2.min(t);
            for &v in m.face_verts(t) {
                let p = m.positions[v as usize];
                (0..3).for_each(|k| { b.0[k] = b.0[k].min(p[k]); b.1[k] = b.1[k].max(p[k]) });
            }
        }
        let used: Vec<usize> = (0..n).filter(|&p| boxes[p].2 != usize::MAX).collect();
        if used.len() >= 2 {
            let tol = (size * 0.002).max(0.001);
            let gap = |a: usize, b: usize| (0..3).map(|k| (boxes[b].0[k] - boxes[a].1[k]).max(boxes[a].0[k] - boxes[b].1[k]).max(0.)).fold(0f32, f32::max);
            let mut real = crate::rig::pieces::Parts::new(m, part, n);
            // Parts that touch, gathered: a group that neither stands on the floor nor holds the largest part floats.
            let mut group: Vec<usize> = (0..n).collect();
            let root = |g: &mut Vec<usize>, mut x: usize| { while g[x] != x { g[x] = g[g[x]]; x = g[x] } x };
            for (i, &a) in used.iter().enumerate() {
                for &b in &used[i + 1..] {
                    let (ra, rb) = (root(&mut group, a), root(&mut group, b));
                    if ra != rb && gap(a, b) <= tol && real.gap(a, b, tol) <= tol {
                        group[ra] = rb;
                    }
                }
            }
            let vol = |p: usize| (0..3).map(|k| (boxes[p].1[k] - boxes[p].0[k]).max(1e-4)).product::<f32>();
            let big = used.iter().copied().max_by(|a, b| vol(*a).total_cmp(&vol(*b))).unwrap_or(0);
            let big = root(&mut group, big);
            let mut held = vec![false; n];
            for &p in &used {
                let r = root(&mut group, p);
                if r == big || boxes[p].0[2] <= lo[2] + tol {
                    held[r] = true;
                }
            }
            let (mut said, mut first) = (vec![false; n], None);
            for &p in &used {
                let r = root(&mut group, p);
                if held[r] || said[r] {
                    continue;
                }
                said[r] = true;
                // All of what hangs together, to all else: the nearest by their boxes first.
                let own: Vec<usize> = used.iter().copied().filter(|&q| root(&mut group, q) == r).collect();
                let mut near: Vec<(f32, usize, usize)> = own.iter().flat_map(|&o| used.iter().filter(|q| !own.contains(q)).map(move |&q| (o, q))).map(|(o, q)| (gap(o, q), o, q)).collect();
                near.sort_by(|a, b| a.0.total_cmp(&b.0));
                let mut d = own.iter().map(|&o| boxes[o].0[2] - lo[2]).fold(f32::MAX, f32::min);
                for (least, o, q) in near.into_iter().take(12) { if least >= d { break } d = d.min(real.gap(o, q, 0.)) }
                // A hair's gap is a seam, not a float: only what stands clear of the rest.
                if d > (size * 0.003).max(0.0015) {
                    first = first.or(Some((p, d)));
                } else {
                    said[r] = false;
                }
            }
            let count = said.iter().filter(|s| **s).count();
            if let Some((p, d)) = first {
                let more = if count > 1 { format!(" ({count} such)") } else { String::new() };
                out.push(Look { check: "floats", message: format!("a part floats {} cm from everything else{more}", cm(d)), fix: "move it onto what holds it, or join it to it", face: Some(boxes[p].2) });
            }
        }
    }
    out
}

/// A lathe with sides enough and a profile that goes round in no half turn of a few steps: the corners it has are meant.
fn turned(s: &Shape) -> bool {
    match s {
        Shape::Lathe { prof, seg, .. } => {
            let ways: Vec<f64> = prof.windows(2).filter(|w| w[0] != w[1]).map(|w| (w[1][1] - w[0][1]).atan2(w[1][0] - w[0][0])).collect();
            let (mut run, mut most) = (0f64, 0f64);
            for w in ways.windows(2) {
                let turn = (w[1] - w[0] + std::f64::consts::PI).rem_euclid(std::f64::consts::TAU) - std::f64::consts::PI;
                run = if !(0.26..1.).contains(&turn.abs()) { 0. } else if run * turn >= 0. { run + turn } else { turn };
                most = most.max(run.abs());
            }
            *seg >= 32 && most < 2.97
        }
        Shape::Solid(s) => match &**s { crate::recipe::Solid::Moved { of, .. } => turned(of), _ => false },
        _ => false,
    }
}

/// Of the first closed piece that faces inward: its middle, a face of it, and whether it is a hollow within another.
fn inward(m: &relay_mesh::Mesh) -> ([f32; 3], Option<usize>, bool) {
    let mut up: Vec<u32> = (0..m.positions.len() as u32).collect();
    let root = |o: &mut Vec<u32>, mut x: u32| { while o[x as usize] != x { o[x as usize] = o[o[x as usize] as usize]; x = o[x as usize] } x };
    for t in 0..m.faces() { let c = m.face_verts(t).to_vec(); for v in &c[1..] { let (a, b) = (root(&mut up, c[0]), root(&mut up, *v)); up[a.max(b) as usize] = a.min(b) } }
    // Of each piece: its volume, a face, its bounds.
    let mut all: std::collections::BTreeMap<u32, (f64, usize, [f32; 3], [f32; 3])> = Default::default();
    for t in 0..m.faces() {
        let c = m.face_verts(t);
        let (p, n) = (m.positions[c[0] as usize], m.face_normal_raw(t));
        let e = all.entry(root(&mut up, c[0])).or_insert((0., t, p, p));
        e.0 += (0..3).map(|k| p[k] as f64 * n[k] as f64).sum::<f64>();
        for v in m.face_verts(t) { let q = m.positions[*v as usize]; for k in 0..3 { e.2[k] = e.2[k].min(q[k]); e.3[k] = e.3[k].max(q[k]) } }
    }
    let Some(o) = all.values().find(|o| o.0 < 0.) else { return ([0.; 3], None, false) };
    let hidden = all.values().any(|w| w.0 > 0. && (0..3).all(|k| w.2[k] < o.2[k] && w.3[k] > o.3[k]));
    (std::array::from_fn(|k| (o.2[k] + o.3[k]) / 2.), Some(o.1), hidden)
}

/// What gives a prop away close to: corners on what should be round, and sides nobody touched.
/// `pixel`: how large one of its pictures is on it, metres, where it has some.
fn unfinished(m: &relay_mesh::Mesh, sculpted: bool, own: &[bool], pixel: Option<f32>) -> Vec<Look> {
    let mut out = Vec::new();
    let Some(n) = m.v3s("normal") else { return out };
    let (lo, hi) = m.bounds().unwrap_or_default();
    let size = (0..3).map(|k| hi[k] - lo[k]).fold(0f32, f32::max);
    let m = &m.weld(1e-6);
    if m.corners() != n.len() {
        return out;
    }
    let e = relay_mesh::Edges::new(m);
    let ways: Vec<[f32; 3]> = (0..m.faces()).map(|f| m.face_normal(f)).collect();
    let area: Vec<f32> = (0..m.faces()).map(|f| m.face_area(f)).collect();
    let part = m.u32s("part");
    // An edge the light runs over as if it were round, whose corner stands out by more than half a
    // millimetre: at arm's length that is most of a pixel. What has finer pictures is made to be seen
    // from nearer, where a pixel of them is one of the screen's.
    let shows = pixel.map_or(5e-4, |p| (p * 0.6).clamp(1.2e-4, 5e-4));
    let (mut long, mut worst, mut at, mut most) = (0f32, 0f32, None, 0f32);
    let mut side: Vec<u32> = (0..m.faces() as u32).collect();
    fn root(o: &mut [u32], mut x: u32) -> u32 {
        while o[x as usize] != x {
            o[x as usize] = o[o[x as usize] as usize];
            x = o[x as usize];
        }
        x
    }
    for i in 0..e.len() {
        let Some((a, b)) = e.twin_faces(i) else { continue };
        let turn = relay_mesh::math::dot(ways[a as usize], ways[b as usize]).clamp(-1., 1.).acos();
        if turn < 0.01 {
            let (a, b) = (root(&mut side, a), root(&mut side, b));
            side[a.max(b) as usize] = a.min(b);
            continue;
        }
        let c = e.corners_of(i);
        let smooth = relay_mesh::math::dot(n[c[0] as usize], ways[a as usize]) < 0.9995;
        // What a generator made has as many sides as it gives it.
        if sculpted || !smooth || !(0.26..1.).contains(&turn) || part.is_some_and(|p| own.get(p[a as usize] as usize) == Some(&true)) {
            continue;
        }
        let [p, q] = e.verts[i].map(|v| m.positions[v as usize]);
        let l = relay_mesh::math::len(relay_mesh::math::sub(q, p));
        // The faces' width across it.
        let wide = (area[a as usize].min(area[b as usize]) * 2. / l.max(1e-6)).min(l * 40.);
        let out_by = wide / 2. * (turn / 4.).tan();
        if out_by > shows {
            long += l;
            most = most.max(out_by);
            if turn > worst {
                (worst, at) = (turn, Some(a as usize));
            }
        }
    }
    if long > size * if pixel.is_some() { 0.25 } else { 1. } {
        let sides = (std::f32::consts::TAU / worst).round();
        let place = at.map_or([0.; 3], |t| { let c = m.face_verts(t); std::array::from_fn(|k| c.iter().map(|v| m.positions[*v as usize][k]).sum::<f32>() / c.len() as f32) });
        out.push(Look { check: "coarse", message: format!("a surface shaded round turns by a corner of {:.0} degrees, at ({:.2}, {:.2}, {:.2}), as something of {sides} sides does, and stands out by {:.1} mm there: seen close, it shows", worst.to_degrees(), place[0], place[1], place[2], (most * 1000.).max(0.1)), fix: "round: seg=48 to 96 on the lathe, tube or cylinder it is; meant square: .bevel(.001) on its edges", face: at });
    }
    if !sculpted {
        let mut sums = std::collections::HashMap::new();
        for f in 0..m.faces() as u32 {
            *sums.entry(root(&mut side, f)).or_insert(0f32) += area[f as usize];
        }
        let all: f32 = area.iter().sum();
        if let Some((f, a)) = sums.into_iter().max_by(|a, b| a.1.total_cmp(&b.1).then(b.0.cmp(&a.0))).filter(|(_, a)| *a > 0.02 && *a > all * 0.12) {
            out.push(Look { check: "untouched", message: format!("a side of {:.2} m2 is dead flat, its edges as they were cut: seen close, it looks unfinished", a), fix: "sculpt it: solid.box(..).weather(\"stone\" | \"wood\" | \"metal\" | \"clay\"), art_spec(\"sculpt\")", face: Some(f as usize) });
        }
    }
    out
}

/// What to do about too many triangles: which parts have most of them, and what makes each of those fewer.
fn heavy(m: &relay_mesh::Mesh, recipe: Option<&AssetRecipe>, budget: usize) -> String {
    let mut sum: std::collections::BTreeMap<u32, usize> = Default::default();
    for p in m.u32s("part").into_iter().flatten() { *sum.entry(*p).or_default() += 1 }
    let mut most: Vec<(u32, usize)> = sum.into_iter().collect();
    most.sort_by_key(|(p, n)| (std::cmp::Reverse(*n), *p));
    let parts = recipe.map_or(&[][..], |r| &r.parts);
    let sculpted = parts.iter().any(|p| crate::sculpt::fine(&p.shape).is_some());
    let named: Vec<String> = most.iter().take(3).filter_map(|(p, n)| {
        let part = parts.get(*p as usize)?;
        let how = match &part.shape {
            s if crate::sculpt::fine(s).is_some() => "done(tris=)".to_string(),
            Shape::Lathe { seg, .. } => format!("seg={}, not {seg}", (seg / 2).max(8)),
            Shape::Tube { .. } => "smaller n=, or fewer points".into(),
            Shape::Box { .. } | Shape::Sheet { .. } => "bev=0".into(),
            _ => format!(".fewer(tris={})", (n * budget / m.faces().max(1)).max(100)),
        };
        Some(format!("{} at line {}, {n} ({how})", part.shape.name(), part.span.line))
    }).collect();
    let first = if named.is_empty() { String::new() } else { format!("most are in: {}; ", named.join("; ")) };
    format!("{first}{}or a larger budget for its class in art.toml: Nanite takes 200,000 as easily", if sculpted { "" } else { "nothing here is sculpted, so done(tris=) has no say; " })
}

pub fn check(built: &Built, recipe: Option<&AssetRecipe>, rules: &Rules) -> AssetCheck {
    let f = &built.finished;
    let m = &f.mesh;
    let r = &built.report;
    let mut out: Vec<Finding> = Vec::new();
    let mut push = |check: &'static str, severity: Severity, message: String, fix: String, at: Option<Span>| out.push(Finding { check, severity, message, fix, of: Vec::new(), at });
    let part_span = |face: usize| -> Option<Span> {
        let p = m.u32s("part")?[face] as usize;
        recipe?.parts.get(p).map(|p| p.span.clone())
    };
    // What lies out of doors is as large as it is, and Nanite draws it.
    let scenic = recipe.is_some_and(|r| r.scenic);
    // A tree is as many leaves as it has, and is given coarser ones to be far away.
    let budget = rules.budget.max(if scenic { OUTDOORS } else if recipe.is_some_and(|r| !r.parts.is_empty() && r.parts.iter().all(|p| crate::world::grown(&p.shape).is_some())) { GROWN } else { 0 });
    if r.triangles > budget {
        push("budget", Severity::Error, format!("{} triangles, over the {} budget of class {}", r.triangles, budget, rules.name), heavy(m, recipe, budget), None);
    }
    // A house has its walls, its roof, its panes, and what is behind them.
    let most = if scenic { rules.max_materials.max(16) } else { rules.max_materials };
    if f.mats.len() > most {
        push("materials", Severity::Error, format!("{} material slots, most is {most}", f.mats.len()), "merge materials that look alike".into(), None);
    }
    if f.mats.iter().any(String::is_empty) {
        push("materials", Severity::Warning, "a part has no material name".into(), "give every shape a mat".into(), None);
    }
    if !f.name.starts_with(&rules.name_prefix) {
        push("name", Severity::Error, format!("{} does not start with {}", f.name, rules.name_prefix), format!("rename it {}{}", rules.name_prefix, f.name), None);
    }
    // UVs: finite, in reach, and at the class's density.
    if let Some(uv) = m.v2s("uv") {
        if let Some(bad) = uv.iter().position(|u| !u[0].is_finite() || !u[1].is_finite() || u[0].abs() > 1e4 || u[1].abs() > 1e4) {
            push("uv", Severity::Error, "a UV is out of range".into(), "check uvscale".into(), part_span(bad / 3));
        }
        let mut per: Vec<(f64, f64)> = vec![(0., 0.); f.mats.len().max(1)];
        let mats = m.u32s("mat");
        // A leaf holds the whole of its picture, however small it is.
        let wind = m.f32s(crate::model::WIND);
        for t in 0..m.faces() {
            if wind.is_some() && (0..3).all(|k| uv[t * 3 + k].iter().all(|x| (0. ..=1.).contains(x))) { continue }
            let [a, b, c] = [uv[t * 3], uv[t * 3 + 1], uv[t * 3 + 2]];
            let uv_area = (((b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])) as f64).abs() / 2.;
            let s = mats.map_or(0, |x| x[t]) as usize;
            if let Some(e) = per.get_mut(s) {
                e.0 += uv_area;
                e.1 += m.face_area(t) as f64;
            }
        }
        // What is painted has its own picture, and is measured in pixels.
        let painted = |s: usize| f.mats.get(s).is_some_and(|m| f.worn.contains(m) || f.maps.as_ref().is_some_and(|x| x.of(m).is_some()));
        // Water's places are metres of the way it runs, and seconds of its fall; goods are measured by the tool, and what shines has no picture.
        let runs = |s: usize| recipe.is_some_and(|r| r.parts.iter().any(|p| f.mats.get(s) == Some(&p.mat) && (crate::world::watery(&p.shape).is_some() || crate::world::stony(&p.shape).is_some() || crate::world::goods(&p.shape) || crate::world::shines(&p.shape))));
        for (s, (ua, wa)) in per.iter().enumerate() {
            if *wa > 1e-6 && !painted(s) && !runs(s) {
                let density = (ua / wa).sqrt() as f32;
                if density > rules.texel * 2. || density < rules.texel / 2. {
                    push("texel", Severity::Warning, format!("{} has {:.2} UV metres per metre, the class wants about {}", f.mats.get(s).map_or("?", |s| s.as_str()), density, rules.texel), "set uvscale on its parts".into(), None);
                }
            }
        }
    } else {
        push("uv", Severity::Error, "no UVs".into(), "build it from a recipe, or unwrap it".into(), None);
    }
    // What is painted has its wear in its pictures, and so has no colour at its corners.
    if m.rgba8s("color").is_none() && (f.mats.is_empty() || f.mats.iter().any(|m| !f.worn.contains(m))) {
        push("color", Severity::Error, "no vertex colour".into(), "finish it with done()".into(), None);
    }
    // Faces: degenerate, flipped, inside out, open where it must be closed.
    let p = &m.positions;
    if let Some(t) = (0..m.faces()).find(|&t| m.face_area(t) < 1e-10) {
        let n = (0..m.faces()).filter(|&t| m.face_area(t) < 1e-10).count();
        let v = p[m.corner_verts[t * 3] as usize];
        // Two among a hundred thousand of a portal's are no fault of a line, and cost nothing.
        if !scenic || n * 1000 > m.faces() { push("degenerate", Severity::Warning, format!("{n} triangles have no area, the first at {:?}", v.map(round)), "look for a lathe point on the axis repeated, or a zero-length span".into(), part_span(t)); }
    }
    if r.flipped_edges > 0 {
        push("flipped", Severity::Error, format!("{} edges have faces turned over against each other", r.flipped_edges), "a shape is mirrored or a loft runs backwards; check its rot and point order".into(), None);
    }
    if r.inside_out_shells > 0 {
        let (at, of, hidden) = inward(m);
        let fix = if hidden { "a cut ends inside the solid and leaves a hollow nobody sees: let the cutter reach out of its face, or leave that cut out" } else { "turn the part over (inside=False on a lathe)" };
        push("inside_out", Severity::Error, format!("{} closed pieces face inward, the first at {:?}{}", r.inside_out_shells, at.map(round), if hidden { ", a hollow shut in a solid" } else { "" }), fix.into(), of.and_then(&part_span));
    }
    // Blocks of a house the tool built touch along an edge here and there: each is closed, and no line of a recipe could move one.
    let whole = recipe.is_some_and(|r| !r.parts.is_empty() && r.parts.iter().all(|p| crate::world::whole(&p.shape)));
    if r.non_manifold_edges > 0 && !(whole && r.non_manifold_edges * 200 < m.faces()) {
        push("non_manifold", Severity::Warning, format!("{} edges have three faces or more", r.non_manifold_edges), "two parts share an edge exactly; move one by 0.1 mm".into(), None);
    }
    if rules.closed && r.open_edges > 0 {
        push("open", Severity::Error, format!("{} open edges; class {} must be closed, the first at {:?}", r.open_edges, rules.name, r.first_leak.map(|p| p.map(round))), "cap the tube or loft there (cap=True)".into(), None);
    }
    // Size and pivot.
    let size: [f32; 3] = std::array::from_fn(|k| r.bbox_max[k] - r.bbox_min[k]);
    // Land is as large as it is, and a tree as tall.
    let grown = m.layer(&format!("{}high", crate::sculpt::net::MARK)).is_some() || (m.layer(crate::model::WIND).is_some() && size[2] < 120.) || scenic;
    for k in (0..3).filter(|_| !grown) {
        if size[k] < rules.size_min[k] || size[k] > rules.size_max[k] {
            push("size", Severity::Error, format!("{} is {} m on {}, class {} allows {} to {}", f.name, round(size[k]), ["x", "y", "z"][k], rules.name, rules.size_min[k], rules.size_max[k]), if size[k] > rules.size_max[k] { "recipes are in metres; something as large as a building is of a class of its own in art.toml, with a larger size_max: spec checks" } else { "check the units: recipes are in metres" }.into(), None);
            break;
        }
    }
    match rules.pivot.as_str() {
        "base" if r.bbox_min[2].abs() > 0.001 => push("pivot", Severity::Error, format!("bottom is at z = {}, the class wants it at 0", round(r.bbox_min[2])), format!("move every part by {} on z", round(-r.bbox_min[2])), None),
        "center" => {
            let c: [f32; 3] = std::array::from_fn(|k| (r.bbox_min[k] + r.bbox_max[k]) / 2.);
            if c.iter().any(|x| x.abs() > 0.001) {
                push("pivot", Severity::Error, format!("centre is at {:?}, the class wants the origin", c.map(round)), "build it round the origin".into(), None);
            }
        }
        _ => {}
    }
    // Collision.
    if rules.collision == "required" && f.collision.is_empty() {
        push("collision", Severity::Error, "no collision".into(), "done(collide=\"hull\") or add hull() boxes".into(), None);
    }
    if rules.collision == "none" && !f.collision.is_empty() {
        push("collision", Severity::Warning, format!("{} collision meshes on a class that has none", f.collision.len()), "give it a class that wants collision, or set that class's collision to \"optional\"".into(), None);
    }
    // One hull round something a body could go into or through (a room, a doorway) fills it.
    if let [hull] = &f.collision[..] {
        let h = hull.report();
        let ext: Vec<f32> = (0..3).map(|k| h.bbox_max[k] - h.bbox_min[k]).collect();
        if ext[0] >= 0.7 && ext[1] >= 0.7 && ext[2] >= 1.8 && r.closed && h.volume > 0. && r.volume < 0.3 * h.volume {
            push("collision", Severity::Error, format!("its one hull is solid through the {:.0}% of it that is open: a body can't go into it or through it", (1. - r.volume / h.volume) * 100.), "done(\"mesh\") collides with its own shape, in pieces".into(), None);
        }
    }
    for (i, c) in f.collision.iter().enumerate() {
        if c.vertices() > rules.max_hull_verts {
            push("hull", Severity::Error, format!("UCX_{}_{i:02} has {} corners, most is {}", f.name, c.vertices(), rules.max_hull_verts), "use collide=\"boxes\" with a few hull() boxes".into(), None);
        }
        let cr = c.report();
        if !cr.closed {
            push("hull", Severity::Error, format!("UCX_{}_{i:02} is not closed", f.name), "give the hull box a size above zero on every axis".into(), None);
        }
    }
    for (part, said) in &built.cloth {
        for f in &said.findings {
            push("cloth", if f.bad { Severity::Error } else { Severity::Warning }, f.message.clone(), f.fix.clone(), recipe.and_then(|r| r.parts.get(*part)).map(|p| p.span.clone()));
        }
    }
    // What came by itself is not the recipe's to mend: only what an engine would refuse is said of it.
    let itself = f.name.starts_with(crate::place::near::NAME);
    for l in built.looks.iter().filter(|_| !itself) {
        push(l.check, Severity::Warning, l.message.clone(), l.fix.into(), l.face.and_then(part_span));
    }
    let sculpted = crate::sculpt::net::marked(m);
    let close = rules.close.unwrap_or(!scenic && (sculpted || f.maps.is_some()));
    // Not of a broken piece or a file from elsewhere, which no line of a recipe can mend.
    if let (true, Some(r)) = (rules.close != Some(false), recipe) {
        let own: Vec<bool> = r.parts.iter().map(|p| crate::model::own_sides(&p.shape) || turned(&p.shape)).collect();
        for l in unfinished(m, sculpted, &own, f.maps.as_ref().map(|x| 1. / x.said.px_per_m.max(1.))).into_iter().filter(|l| !itself && (l.check != "coarse" || !whole) && (close || l.check == "coarse" && !scenic)) {
            push(l.check, Severity::Warning, l.message, l.fix.into(), l.face.and_then(part_span));
        }
        if close {
            for l in crate::forge::loose::loose(m, &r.parts) { push(l.check, Severity::Warning, l.message, l.fix.into(), l.face.and_then(part_span)) }
        }
        if close && f.maps.is_none() && f.worn.is_empty() {
            let (what, fix) = if sculpted { ("it is sculpted but not painted: its pits, grain and marks are lost, and a tile repeats over it", "a.texture({\"Mat\": tex.like(..)}) bakes them") } else { ("only repeating tiles are on it: seen close, nothing on it is its own", "a.texture({\"Mat\": tex.like(..)}) paints it") };
            push("unbaked", Severity::Warning, what.into(), fix.into(), None);
        }
    }
    for note in &f.notes {
        push("collision", Severity::Warning, note.clone(), "use collide=\"boxes\" or \"mesh\"".into(), None);
    }
    if let Some(maps) = &f.maps {
        out.extend(crate::tex::check::check(maps, rules, false, &|n| built.stuffs.iter().any(|t| t.name == n)));
    }
    let ok = !out.iter().any(|f| f.severity == Severity::Error);
    crate::accept::sort(&mut out);
    AssetCheck { asset: f.name.clone(), class: rules.name.clone(), ok, triangles: r.triangles, findings: out }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn classes_inherit_the_defaults() {
        let c = Config::parse("[defaults]\nbudget = 1000\n[[class]]\nname = \"prop\"\nmatch = [\"SM_Knob\", \"SM_Tap*\"]\nclosed = true\n").unwrap();
        let r = c.rules_for("SM_TapLever");
        assert_eq!((r.name.as_str(), r.budget, r.closed), ("prop", 1000, true));
        assert_eq!(c.rules_for("SM_Shell").name, "default");
        assert!(Config::parse("[defaults]\nbudgit = 3\n").unwrap_err().contains("budgit"));
    }

    #[test]
    fn globs() {
        assert!(glob("SM_*", "SM_Knob") && glob("*Door*", "SM_KDoor") && !glob("SM_K*r", "SM_Knob") && glob("SM_K*b", "SM_Knob"));
    }
}

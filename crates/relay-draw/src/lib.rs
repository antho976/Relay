//! A design's page drawn with no window (docs/V5.md, step 7).
//!
//! `design.render` was answered by v4's window alone, so an agent in a chat of v5, on the phone
//! or under a headless engine could not look at what it drew. This draws the same answer from
//! the code every canvas shares (`relay_client::design`: the scene, the layout, the boxes and
//! the issues), with words measured by [`fonts::Fonts`] and the picture rasterized by
//! [`paint`]. The fonts, pictures and models a render read are kept for the next one until
//! [`let_go`] ([`keep`]), so a design drawn twice reads its files once.
//!
//! Short of v4's renderer: a picture of some nodes shows the page's area they cover with
//! whatever else stands there, where v4 draws them alone on the nearest ground, and a picture
//! that animates itself (a GIF) is its first frame at every time. What the painter itself
//! leaves out is at the head of `paint.rs`.

pub mod cut;
mod faces;
pub mod fonts;
mod keep;
pub mod paint;

pub use keep::{holds, let_go};

use base64::Engine as _;
use relay_bus::design::{Node, NodeKind, Styles, TextAlign};
use relay_bus::ops::design::{GetOut, MotionChecks, RenderDrawn, RenderFailure, RenderIssue, RenderRect, RenderRequest, RenderTimings};
use relay_client::design::color::{fill_of, luminance, CANVAS};
use relay_client::design::motion::{sheet_times, Clocks};
use relay_client::design::sheet::{posed_area, sheet_fit, time_label, Sheet, SHEET_LABEL_PX};
use relay_client::design::{boxes, layout, Rect, Scene};
use std::collections::HashMap;
use std::path::Path;
use std::time::Instant;

/// Most bytes of a PNG the engine takes (its `picture::UPLOAD_MAX`).
const PNG_MAX: usize = 4 << 20;
const MAX_WARNINGS: usize = 20;
const ISSUE_IDS: usize = 8;
const NOTE_CHARS: usize = 300;

fn ms(since: Instant) -> f64 {
    since.elapsed().as_secs_f64() * 1000.0
}

fn cut(text: String) -> String {
    if text.chars().count() <= NOTE_CHARS {
        return text;
    }
    let mut short: String = text.chars().take(NOTE_CHARS - 1).collect();
    short.push('…');
    short
}

fn failed(message: String) -> RenderFailure {
    RenderFailure { code: "design.render.failed".into(), message }
}

/// The answer to `req` for the design as `got` holds it (`design.get` of the page asked for).
/// `read_ms` is what that read took, for the timings.
pub fn render(got: GetOut, req: &RenderRequest, read_ms: f64) -> Result<RenderDrawn, RenderFailure> {
    let (rev, assets) = (got.design.rev, got.assets_dir);
    let scene = Scene::new(got.nodes).with_styles(Styles { colors: got.colors, styles: got.styles });
    let page = req.page.as_str();
    let ids = req.nodes.clone().unwrap_or_default();
    if let Some(id) = ids.iter().find(|id| scene.node(id).is_none()) {
        return Err(RenderFailure { code: "design.node_not_found".into(), message: format!("node {id} is not in the design any more") });
    }
    let mut warnings = Vec::new();
    let fonts = fonts::Fonts::new(&scene);
    warnings.extend(fonts.missing().into_iter().map(|family| format!("font {family:?} is not on this machine: its words are drawn in another face")));
    let t = Instant::now();
    let placed = layout::place(&scene, page, &fonts);
    let mut timings = RenderTimings { read: read_ms, layout: ms(t), paint: 0.0, encode: 0.0 };
    let boxes = boxes::boxes(&scene, &placed, page, &ids, req.boxes_limit as usize);
    let (mut issues, mut issue_count) = boxes::issues(&scene, &placed, &fonts, page, &ids);
    warnings.extend(boxes::more_boxes(&boxes));
    // The motion asked for: the clocks of the page's movers and the times pictured (none: at
    // rest), with what the motion brings at those times that the still does not have.
    let moving = (req.at_ms.is_some() || req.frames.is_some()).then(|| Clocks::new(&scene, page));
    let mut times = Vec::new();
    if let Some(clocks) = &moving {
        let roots = if ids.is_empty() { vec![page.to_string()] } else { ids.clone() };
        let span = clocks.span_of(&scene, &roots).0.max(clips(&scene, &roots, Path::new(&assets), 0));
        match (req.at_ms, req.frames) {
            (Some(at), _) => {
                times.push(at);
                warnings.extend((span <= 0.0).then(|| "nothing in scope moves, so at_ms shows it at rest; give it motion first".to_string()));
            }
            (None, Some(_)) if span <= 0.0 => warnings.push("nothing in scope moves, so this is one picture at rest, not a contact sheet; give it motion first".to_string()),
            (None, Some(frames)) => times = sheet_times(span, frames),
            (None, None) => {}
        }
        let (checked, held) = match req.motion_checks.unwrap_or(MotionChecks::Frames) {
            MotionChecks::Frames => (times.clone(), false),
            MotionChecks::End if span > 0.0 => (vec![span], true),
            MotionChecks::End | MotionChecks::Off => (Vec::new(), false),
        };
        let (more, count) = boxes::motion_issues(&scene, &placed, &fonts, page, &ids, clocks, &checked, held);
        issues.extend(more.into_iter().take(boxes::MAX_ISSUES.saturating_sub(issues.len())));
        issue_count = issue_count.saturating_add(count);
    }
    let sheet = req.frames.is_some() && !times.is_empty();
    let times_ms = if sheet { times.clone() } else { Vec::new() };
    let shaped = |area: RenderRect, scale: f64, png_b64: Option<String>, warnings: Vec<String>, timings_ms: RenderTimings| RenderDrawn {
        rev, area, scale, png_b64, boxes: boxes.clone(),
        issues: issues.iter().take(boxes::MAX_ISSUES).map(|i| RenderIssue { code: i.code.clone(), ids: i.ids.iter().take(ISSUE_IDS).cloned().collect(), message: cut(i.message.clone()), at_ms: i.at_ms }).collect(),
        issue_count, warnings: warnings.into_iter().take(MAX_WARNINGS).map(cut).collect(), timings_ms, times_ms: times_ms.clone(),
    };
    // The area holds the movers wherever they are at the times pictured.
    let area = match &moving {
        Some(clocks) => posed_area(&fonts, &scene, &placed, page, &ids, clocks, &times),
        None => boxes::area(&scene, &placed, &fonts, page, &ids),
    };
    let Some(area) = area else {
        warnings.push(if ids.is_empty() { "the page has no visible layers" } else { "nothing in nodes is visible: they are hidden, wholly clear or empty" }.to_string());
        return Ok(shaped(RenderRect { x: 0.0, y: 0.0, w: 0.0, h: 0.0 }, req.scale, None, warnings, timings));
    };
    // A sheet's scale covers the whole sheet, its gutters and labels with it.
    let fit = |want: f64| match sheet {
        true => sheet_fit(&area, times.len(), want, req.max_side, boxes::MAX_AREA_PX).1,
        false => boxes::fit_scale(&area, want, req.max_side, boxes::MAX_AREA_PX),
    };
    let mut scale = fit(req.scale);
    if scale < req.scale - 1e-9 {
        warnings.push(format!("drawn at {scale:.2}×, to fit max_side {} and 4 megapixels", req.max_side));
    }
    let mut png_b64 = None;
    if req.png {
        // A picture over the cap is drawn once more, its pixels cut in proportion.
        for retry in [false, true] {
            let t = Instant::now();
            let mut poses = HashMap::new();
            let mut at = |time: Option<f64>| -> Result<paint::Drawn, RenderFailure> {
                if let (Some(clocks), Some(time)) = (&moving, time) {
                    clocks.poses(&scene, time, &mut poses);
                }
                let shot = paint::Shot { scene: &scene, placed: &placed, fonts: &fonts, page, area, scale, assets: Path::new(&assets), poses: time.map(|_| &poses), at_ms: time };
                paint::picture(&shot, boxes::picture_size(&area, scale)).map_err(failed)
            };
            let drawn = if sheet {
                let layout = sheet_fit(&area, times.len(), scale, req.max_side, boxes::MAX_AREA_PX).0;
                let ground = scene.node(page).and_then(fill_of).unwrap_or_else(|| CANVAS.into());
                let mut whole = sheet_ground(&layout, &times, &ground).map_err(failed)?;
                for (i, time) in times.iter().enumerate() {
                    let cell = at(Some(*time))?;
                    let (x, y) = layout.origin(i);
                    whole.pixmap.draw_pixmap(x as i32, y as i32, cell.pixmap.as_ref(), &tiny_skia::PixmapPaint::default(), tiny_skia::Transform::identity(), None);
                    whole.placeholders = whole.placeholders.max(cell.placeholders);
                }
                whole
            } else {
                at(times.first().copied())?
            };
            timings.paint += ms(t);
            let placeholders = drawn.placeholders;
            let t = Instant::now();
            let png = drawn.png().map_err(failed)?;
            timings.encode += ms(t);
            if png.len() > PNG_MAX && !retry {
                // A sheet's gutters and labels do not shrink with it: fit it again at the lower scale.
                scale = fit(scale * (PNG_MAX as f64 / png.len() as f64).sqrt().min(1.0) * 0.9);
                continue;
            }
            if png.len() > PNG_MAX {
                return Err(failed(format!("the picture is {} bytes as a PNG, over the {PNG_MAX} the engine takes: ask for a smaller scale or fewer nodes", png.len())));
            }
            if placeholders > 0 {
                let (what, are) = if placeholders == 1 { ("picture", "is") } else { ("pictures", "are") };
                warnings.push(format!("{} {what} {are} drawn as a grey placeholder: not on this machine, or not a picture this renderer reads", placeholders));
            }
            warnings.extend(fonts.short());
            png_b64 = Some(base64::engine::general_purpose::STANDARD.encode(png));
            break;
        }
    }
    Ok(shaped(boxes::render_rect(&area), scale, png_b64, warnings, timings))
}

/// A small picture of a design, for a tile or a card of `fit` px: `node` of `page` (the whole page
/// without one) at the scale that fills the box, at most twice its own size. One taller than it is wide is cut
/// to its top at the box's shape, where it can be read, and only that is painted; a wider one is
/// whole, and so is a 3D model, which half shown is no picture of it. `None`: nothing in it is
/// visible.
pub fn thumb(got: GetOut, page: &str, node: Option<&str>, fit: (u32, u32)) -> Result<Option<Thumb>, String> {
    let assets = got.assets_dir;
    let scene = Scene::new(got.nodes).with_styles(Styles { colors: got.colors, styles: got.styles });
    let fonts = fonts::Fonts::new(&scene);
    let placed = layout::place(&scene, page, &fonts);
    let ids: Vec<String> = node.map(str::to_string).into_iter().collect();
    let Some(mut area) = boxes::area(&scene, &placed, &fonts, page, &ids) else { return Ok(None) };
    let (across, down) = (f64::from(fit.0.max(1)), f64::from(fit.1.max(1)));
    let whole = area.h <= area.w || node.and_then(|id| scene.node(id)).is_some_and(|node| node.model.is_some());
    let want = if whole { (across / area.w).min(down / area.h) } else { across / area.w }.clamp(THUMB_SCALE.0, THUMB_SCALE.1);
    if !whole {
        area.h = area.h.min((area.w * down / across).ceil());
    }
    let scale = boxes::fit_scale(&area, want, THUMB_SIDE, boxes::MAX_AREA_PX);
    let shot = paint::Shot { scene: &scene, placed: &placed, fonts: &fonts, page, area, scale, assets: Path::new(&assets), poses: None, at_ms: None };
    let drawn = paint::picture(&shot, boxes::picture_size(&area, scale))?;
    let (w, h) = (drawn.pixmap.width(), drawn.pixmap.height());
    let mut pixels = image::RgbaImage::from_raw(w, h, drawn.pixmap.take_demultiplied()).ok_or("the picture has no size")?;
    // One drawn at the smallest scale words still hold at is made smaller to fit.
    if w > fit.0 || h > fit.1 {
        pixels = image::DynamicImage::ImageRgba8(pixels).thumbnail(fit.0, fit.1).into_rgba8();
    }
    let (w, h) = pixels.dimensions();
    Ok(Some(Thumb { png: paint::quick_png(w, h, pixels.into_raw())?, w, h }))
}

/// A small picture made: its PNG and its size.
pub struct Thumb {
    pub png: Vec<u8>,
    pub w: u32,
    pub h: u32,
}

/// The least and the most a thumb is scaled when it is painted, and its longest side then.
const THUMB_SCALE: (f64, f64) = (0.25, 2.);
const THUMB_SIDE: u32 = 2560;

/// How long, ms, the longest clip is that a model in `roots` is seen in; 0 when none is. As
/// deep as layout places (`depth` levels in already), and each model read as painting reads it.
fn clips(scene: &Scene, roots: &[String], assets: &Path, depth: usize) -> f64 {
    let own = |model: &relay_bus::design::model::Model| {
        let (clip, _) = (model.clip.as_ref()?, model.src.as_ref()?);
        keep::model(assets, model).0.clips().iter().find(|has| has.name == *clip).map(|has| f64::from(has.length) * 1e3)
    };
    if depth > layout::WALK {
        return 0.;
    }
    roots.iter().map(|id| {
        let here = scene.node(id).and_then(|node| node.model.as_deref()).and_then(own).unwrap_or(0.);
        here.max(clips(scene, scene.children(id), assets, depth + 1))
    }).fold(0., f64::max)
}

/// A contact sheet before its cells are laid on it: the page's ground, a hairline round each
/// cell's place and its time under it in Geist Mono, drawn as a small design of its own.
fn sheet_ground(sheet: &Sheet, times: &[f64], ground: &str) -> Result<paint::Drawn, String> {
    let (w, h) = sheet.size();
    let ink = if luminance(ground) > 0.35 { "1A1A1A" } else { "EDE8E3" };
    let (cw, ch) = (f64::from(sheet.cell.0), f64::from(sheet.cell.1));
    let part = |kind: NodeKind, id: String, rect: [f64; 4]| {
        let mut n = Node::new(kind);
        (n.id, n.parent) = (id, (kind != NodeKind::Page).then(|| "sheet".to_string()));
        [n.x, n.y, n.w, n.h] = rect;
        n
    };
    let mut page = part(NodeKind::Page, "sheet".into(), [0.0; 4]);
    page.fill = Some(ground.to_string());
    let mut nodes = vec![page];
    for (i, time) in times.iter().enumerate() {
        let (x, y) = sheet.origin(i);
        let (x, y) = (f64::from(x), f64::from(y));
        if sheet.gutter > 0 {
            let mut edge = part(NodeKind::Rect, format!("edge-{i}"), [x - 0.5, y - 0.5, cw + 1.0, ch + 1.0]);
            (edge.fill, edge.stroke, edge.stroke_width) = (Some("#00000000".into()), Some(format!("#{ink}40")), Some(1.0));
            nodes.push(edge);
        }
        if sheet.label > 0 {
            let band = (f64::from(sheet.label) - SHEET_LABEL_PX * 1.3) / 2.0;
            let mut label = part(NodeKind::Text, format!("time-{i}"), [x, y + ch + band, cw, 0.0]);
            (label.text, label.font, label.font_size) = (Some(time_label(*time)), Some("Geist Mono".into()), Some(SHEET_LABEL_PX));
            (label.color, label.align) = (Some(format!("#{ink}CC")), Some(TextAlign::Center));
            nodes.push(label);
        }
    }
    let scene = Scene::new(nodes);
    let fonts = fonts::Fonts::new(&scene);
    let placed = layout::place(&scene, "sheet", &fonts);
    let shot = paint::Shot { scene: &scene, placed: &placed, fonts: &fonts, page: "sheet", area: Rect::new(0.0, 0.0, f64::from(w), f64::from(h)), scale: 1.0, assets: Path::new(""), poses: None, at_ms: None };
    paint::picture(&shot, (w, h))
}

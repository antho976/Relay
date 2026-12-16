//! A design's page drawn with no window (docs/V5.md, step 7).
//!
//! `design.render` was answered by v4's window alone, so an agent in a chat of v5, on the phone
//! or under a headless engine could not look at what it drew. This draws the same answer from
//! the code every canvas shares (`relay_client::design`: the scene, the layout, the boxes and
//! the issues), with words measured by [`fonts::Fonts`] and the picture rasterized by
//! [`paint`]. Nothing is kept between two renders: fonts are read when one starts and let go
//! when it ends.
//!
//! Short of v4's renderer: a picture is at rest (`at_ms` and `frames` are answered with the
//! still and a warning), and a picture of some nodes shows the page's area they cover with
//! whatever else stands there, where v4 draws them alone on the nearest ground. What the
//! painter itself leaves out is at the head of `paint.rs`.

pub mod fonts;
pub mod paint;

use base64::Engine as _;
use relay_bus::design::Styles;
use relay_bus::ops::design::{GetOut, RenderDrawn, RenderFailure, RenderIssue, RenderRect, RenderRequest, RenderTimings};
use relay_client::design::{boxes, layout, Scene};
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
    if req.at_ms.is_some() || req.frames.is_some() {
        warnings.push("drawn at rest: no desktop app is open, and only it pictures motion (at_ms, frames)".to_string());
    }
    let fonts = fonts::Fonts::new(&scene);
    warnings.extend(fonts.missing().into_iter().map(|family| format!("font {family:?} is not on this machine: its words are drawn in another face")));
    let t = Instant::now();
    let placed = layout::place(&scene, page, &fonts);
    let mut timings = RenderTimings { read: read_ms, layout: ms(t), paint: 0.0, encode: 0.0 };
    let boxes = boxes::boxes(&scene, &placed, page, &ids, req.boxes_limit as usize);
    let (issues, issue_count) = boxes::issues(&scene, &placed, &fonts, page, &ids);
    warnings.extend(boxes::more_boxes(&boxes));
    let shaped = |area: RenderRect, scale: f64, png_b64: Option<String>, warnings: Vec<String>, timings_ms: RenderTimings| RenderDrawn {
        rev, area, scale, png_b64, boxes: boxes.clone(),
        issues: issues.iter().take(boxes::MAX_ISSUES).map(|i| RenderIssue { code: i.code.clone(), ids: i.ids.iter().take(ISSUE_IDS).cloned().collect(), message: cut(i.message.clone()), at_ms: i.at_ms }).collect(),
        issue_count, warnings: warnings.into_iter().take(MAX_WARNINGS).map(cut).collect(), timings_ms, times_ms: Vec::new(),
    };
    let Some(area) = boxes::area(&scene, &placed, &fonts, page, &ids) else {
        warnings.push(if ids.is_empty() { "the page has no visible layers" } else { "nothing in nodes is visible: they are hidden, wholly clear or empty" }.to_string());
        return Ok(shaped(RenderRect { x: 0.0, y: 0.0, w: 0.0, h: 0.0 }, req.scale, None, warnings, timings));
    };
    let mut scale = boxes::fit_scale(&area, req.scale, req.max_side, boxes::MAX_AREA_PX);
    if scale < req.scale - 1e-9 {
        warnings.push(format!("drawn at {scale:.2}×, to fit max_side {} and 4 megapixels", req.max_side));
    }
    let mut png_b64 = None;
    if req.png {
        // A picture over the cap is drawn once more, its pixels cut in proportion.
        for retry in [false, true] {
            let t = Instant::now();
            let shot = paint::Shot { scene: &scene, placed: &placed, fonts: &fonts, page, area, scale, assets: Path::new(&assets) };
            let drawn = paint::picture(&shot, boxes::picture_size(&area, scale)).map_err(failed)?;
            timings.paint += ms(t);
            let t = Instant::now();
            let png = drawn.png().map_err(failed)?;
            timings.encode += ms(t);
            if png.len() > PNG_MAX && !retry {
                scale *= (PNG_MAX as f64 / png.len() as f64).sqrt().min(1.0) * 0.9;
                continue;
            }
            if png.len() > PNG_MAX {
                return Err(failed(format!("the picture is {} bytes as a PNG, over the {PNG_MAX} the engine takes: ask for a smaller scale or fewer nodes", png.len())));
            }
            if drawn.placeholders > 0 {
                let (what, are) = if drawn.placeholders == 1 { ("picture", "is") } else { ("pictures", "are") };
                warnings.push(format!("{} {what} {are} drawn as a grey placeholder: not on this machine, or of a kind this renderer does not read (SVG)", drawn.placeholders));
            }
            png_b64 = Some(base64::engine::general_purpose::STANDARD.encode(png));
            break;
        }
    }
    Ok(shaped(boxes::render_rect(&area), scale, png_b64, warnings, timings))
}

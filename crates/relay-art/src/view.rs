//! Pictures for agents (brief Y of the 3D tool report, drawn on the processor): one sheet of four
//! views (front, side, top and three-quarter) at one scale, coloured by material, wear, dirt or
//! part, with what each view measures returned beside it as numbers. Drawn by relay-solid, the
//! same drawing the v5 window uses, so no graphics card or window is needed.

use crate::finish::Finished;
use crate::gltf::{write_preview, Overlay};
use rayon::prelude::*;
use relay_solid::{draw, panes, Camera, Shot, Sight};
use serde::Serialize;

#[derive(Debug, Clone, Copy, PartialEq, Eq, serde::Deserialize, Serialize, Default)]
#[serde(rename_all = "lowercase")]
pub enum Views {
    /// Front, side, top and three-quarter, two by two.
    #[default]
    Sheet,
    Front,
    Side,
    Top,
    /// Three-quarter, in depth.
    Solid,
}

#[derive(Debug, Clone, Serialize)]
pub struct PaneInfo {
    pub view: String,
    /// What the view shows across and up, in metres.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub across: Option<f32>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub up: Option<f32>,
    /// Left, top, width and height in the picture, in pixels.
    pub area: [u32; 4],
}

pub struct Sheet {
    pub width: u32,
    pub height: u32,
    pub rgba: Vec<u8>,
    pub panes: Vec<PaneInfo>,
}

/// The grey a picture is drawn on, and the lines between its views.
pub(crate) const GROUND: [u8; 4] = [46, 48, 52, 255];
const RULE: [u8; 4] = [90, 94, 100, 255];

fn solid_mesh(f: &Finished, overlay: Overlay) -> relay_solid::Mesh {
    let glb = write_preview(f, overlay);
    let file = relay_solid::read(&glb, &|_| None).expect("a preview this crate wrote reads back");
    relay_solid::Mesh::new(&Default::default(), Some(file))
}

pub(crate) fn blit(dst: &mut [u8], dw: u32, src: &[u8], sw: u32, sh: u32, x: u32, y: u32) {
    for row in 0..sh {
        for col in 0..sw {
            let s = ((row * sw + col) * 4) as usize;
            if src[s + 3] == 0 {
                continue;
            }
            let d = (((y + row) * dw + x + col) * 4) as usize;
            let a = src[s + 3] as u32;
            for k in 0..3 {
                dst[d + k] = ((src[s + k] as u32 * a + dst[d + k] as u32 * (255 - a)) / 255) as u8;
            }
            dst[d + 3] = 255;
        }
    }
}

/// One view or the sheet of four, `size` pixels on its longer side.
pub fn picture(f: &Finished, overlay: Overlay, views: Views, size: u32, camera: Option<(f32, f32)>) -> Sheet {
    let size = size.clamp(64, 4096);
    let mesh = solid_mesh(f, overlay);
    let solid = Sight::Solid(camera.map_or(Camera { turn: 35., tilt: 25. }, |(turn, tilt)| Camera { turn, tilt }));
    let one = |sight: Sight, w: u32, h: u32| {
        let shot = Shot { size: [w as f32, h as f32], part: [0, 0, w, h], sight, lit: None, bgra: false };
        let pane = panes(&mesh, [w as f32, h as f32], sight);
        (draw(&mesh, &shot), pane)
    };
    let name = |s: Sight| match s { Sight::Front => "front", Sight::Side => "side", Sight::Top => "top", _ => "three-quarter" }.to_string();
    let layout: Vec<(Sight, u32, u32)> = match views {
        Views::Sheet => vec![(Sight::Front, 0, 0), (Sight::Side, 1, 0), (Sight::Top, 0, 1), (solid, 1, 1)],
        Views::Front => vec![(Sight::Front, 0, 0)],
        Views::Side => vec![(Sight::Side, 0, 0)],
        Views::Top => vec![(Sight::Top, 0, 0)],
        Views::Solid => vec![(solid, 0, 0)],
    };
    let cells = if views == Views::Sheet { 2 } else { 1 };
    let cell = size / cells;
    let (width, height) = (cell * cells, cell * cells);
    let mut rgba: Vec<u8> = GROUND.iter().copied().cycle().take((width * height * 4) as usize).collect();
    let mut info = Vec::new();
    // The views drawn side by side, one a thread, then laid out in order.
    let drawn: Vec<_> = layout.par_iter().map(|&(sight, _, _)| one(sight, cell, cell)).collect();
    for ((sight, cx, cy), (pic, pane)) in layout.into_iter().zip(drawn) {
        blit(&mut rgba, width, &pic.pixels, pic.width, pic.height, cx * cell, cy * cell);
        let p = pane.first();
        let flat = !matches!(sight, Sight::Solid(_));
        info.push(PaneInfo {
            view: name(sight),
            across: p.filter(|_| flat).map(|p| (p.across * 1e4).round() / 1e4),
            up: p.filter(|_| flat).map(|p| (p.up * 1e4).round() / 1e4),
            area: [cx * cell, cy * cell, cell, cell],
        });
    }
    if cells == 2 {
        for i in 0..width {
            for (x, y) in [(i, cell), (cell, i)] {
                let d = ((y.min(height - 1) * width + x.min(width - 1)) * 4) as usize;
                rgba[d..d + 4].copy_from_slice(&RULE);
            }
        }
    }
    Sheet { width, height, rgba, panes: info }
}

/// Two versions side by side, pixels that differ marked in magenta on the right one, and the
/// share of drawn pixels that differ.
pub fn compare(a: &Sheet, b: &Sheet) -> (Sheet, f32) {
    let (w, h) = (a.width.min(b.width), a.height.min(b.height));
    let mut rgba = vec![0u8; (w * 2 * h * 4) as usize];
    let mut differ = 0usize;
    let mut drawn = 0usize;
    for y in 0..h {
        for x in 0..w {
            let ia = ((y * a.width + x) * 4) as usize;
            let ib = ((y * b.width + x) * 4) as usize;
            let (pa, pb) = (&a.rgba[ia..ia + 4], &b.rgba[ib..ib + 4]);
            let left = ((y * w * 2 + x) * 4) as usize;
            let right = ((y * w * 2 + w + x) * 4) as usize;
            rgba[left..left + 4].copy_from_slice(pa);
            let changed = (0..3).any(|k| (pa[k] as i32 - pb[k] as i32).abs() > 24);
            if pa != GROUND || pb != GROUND {
                drawn += 1;
            }
            if changed {
                differ += 1;
                rgba[right..right + 4].copy_from_slice(&[255, 0, 200, 255]);
            } else {
                rgba[right..right + 4].copy_from_slice(pb);
            }
        }
    }
    let share = if drawn == 0 { 0. } else { differ as f32 / drawn as f32 };
    (Sheet { width: w * 2, height: h, rgba, panes: Vec::new() }, share)
}

pub fn png(s: &Sheet) -> Vec<u8> {
    let mut out = Vec::new();
    {
        let mut enc = png::Encoder::new(&mut out, s.width, s.height);
        enc.set_color(png::ColorType::Rgba);
        enc.set_depth(png::BitDepth::Eight);
        enc.set_compression(png::Compression::Fast);
        let mut w = enc.write_header().expect("png header");
        w.write_image_data(&s.rgba).expect("png data");
    }
    out
}

/// Claude's price of a picture, in tokens: about one per 750 pixels.
pub fn tokens(s: &Sheet) -> u32 {
    (s.width * s.height).div_ceil(750)
}

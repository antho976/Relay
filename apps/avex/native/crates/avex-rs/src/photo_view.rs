//! A progress photo full screen (its date, pose and weight, Delete with Undo), and "then and now"
//! with a slider: the later photo over the earlier one, cut where the finger holds the handle.
//! Nothing here shares or sends a photo.

use crate::draw::{Rgba, WIDTH};
use crate::kit::{self, Ctx};
use crate::open;
use crate::profile::photo_date;
use crate::theme::{self as t, ty, upper};
use relay_gym::stats::{Photo, ThenAndNow};

const X: f32 = t::PAD;
const W: f32 = WIDTH - 2.0 * t::PAD;

#[derive(Default, Debug)]
pub struct Out {
    pub back: bool,
    pub delete: Option<i64>,
}

/// Where the slider stands, 0 (all then) to 1 (all now).
#[derive(Debug, Clone, Copy)]
pub struct Compare {
    pub split: f32,
}

impl Default for Compare {
    fn default() -> Self {
        Compare { split: 0.5 }
    }
}

/// A picture fitted whole in the box (letterboxed), or the dark tile while it loads.
fn fitted(cx: &mut Ctx, photos: &mut crate::photos::Loader, p: &Photo, x: f32, y: f32, w: f32, h: f32) {
    cx.c.rect(x, y, w, h, 8.0, t::tile());
    if photos.want(cx.c, &p.file_name) {
        cx.c.image_cover(&crate::photos::key(&p.file_name), x, y, w, h, 8.0, Rgba::WHITE);
    } else {
        cx.c.icon("person", x + w / 2.0, y + h / 2.0, 64.0, t::DIM);
    }
}

pub fn photo(cx: &mut Ctx, p: Option<&Photo>, photos: &mut crate::photos::Loader, bottom: f32, out: &mut Out) -> f32 {
    let mut y = cx.c.inset_top + 4.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, y + open::BAR_H / 2.0) {
        out.back = true;
    }
    y += open::BAR_H + 12.0;
    let Some(p) = p else {
        cx.c.text("This photo is gone.", X, y, ty::b_m().color(t::MUTED));
        return y + 40.0;
    };
    let h = (bottom - y - 150.0).clamp(240.0, W * 4.0 / 3.0);
    fitted(cx, photos, p, X, y, W, h);
    cx.mark("photo-full", X, y, W, h);
    y += h + 20.0;
    let s = ty::lab_m();
    let pose = if p.pose.is_empty() { "No pose".to_string() } else { p.pose.clone() };
    let weight = p.weight_lb.map(|w| format!(" · {w:.1} lb")).unwrap_or_default();
    cx.c.text(&upper(&format!("{} · {pose}{weight}", photo_date(p.date))), X, y, s);
    y += s.lh() + 22.0;
    let (kh, del) = kit::outlined(cx, X, y, W, "Delete");
    cx.mark("delete-photo", X, y, W, kh);
    if del {
        out.delete = Some(p.id);
    }
    y + kh + 32.0
}

pub fn compare(cx: &mut Ctx, tn: Option<&ThenAndNow>, c: &mut Compare, photos: &mut crate::photos::Loader, bottom: f32, out: &mut Out) -> f32 {
    let mut y = cx.c.inset_top + 4.0;
    if open::bar_icon(cx, "arrow-left", "back", open::ICON_IN, y + open::BAR_H / 2.0) {
        out.back = true;
    }
    y += open::BAR_H + 12.0;
    let Some(tn) = tn else {
        cx.c.text("Two photos of one pose make a comparison.", X, y, ty::b_m().color(t::MUTED));
        return y + 40.0;
    };
    let ts = open::ty::title().size_to(40.0);
    cx.c.text("Then and now", X, y, ts);
    y += ts.lh() + 6.0;
    let s = ty::lab_m();
    let pose = tn.pose.map(|p| format!("{p} · ")).unwrap_or_default();
    cx.c.text(&upper(&format!("{pose}{}", tn.apart)), X, y, s);
    y += s.lh() + 18.0;
    let h = (bottom - y - 90.0).clamp(240.0, W * 4.0 / 3.0);
    // The finger moves the cut; a tap puts it there.
    let band = [X - 12.0, y, W + 24.0, h];
    cx.mark("compare-slider", band[0], band[1], band[2], band[3]);
    if cx.ui.swiping_in(band[0], band[1], band[2], band[3])
        && let Some((px, _)) = cx.ui.finger()
    {
        c.split = ((px - X) / W).clamp(0.0, 1.0);
    }
    if let Some((px, _)) = cx.ui.tap_here()
        && cx.tap(band[0], band[1], band[2], band[3])
    {
        c.split = ((px - X) / W).clamp(0.0, 1.0);
    }
    cx.ui.claim_h(band);
    fitted(cx, photos, &tn.then, X, y, W, h);
    let cut = X + W * c.split;
    cx.c.push_clip(cut, y + cx.c.dy, X + W - cut, h);
    fitted(cx, photos, &tn.now, X, y, W, h);
    cx.c.pop_clip();
    cx.c.rect(cut - 1.0, y, 2.0, h, 0.0, t::INK);
    cx.c.circle(cut, y + h / 2.0, 14.0, t::INK);
    cx.c.icon("swap", cut, y + h / 2.0, 16.0, t::ground());
    y += h + 14.0;
    let then = format!("Then · {}", photo_date(tn.then.date));
    let now = format!("Now · {}", photo_date(tn.now.date));
    cx.c.text(&upper(&then), X, y, s);
    cx.c.text(&upper(&now), X + W, y, s.right());
    y += s.lh() + 6.0;
    let w = |p: &Photo| p.weight_lb.map(|w| upper(&format!("{w:.1} lb"))).unwrap_or_default();
    cx.c.text(&w(&tn.then), X, y, s.color(t::INK));
    cx.c.text(&w(&tn.now), X + W, y, s.color(t::INK).right());
    y + s.lh() + 32.0
}
